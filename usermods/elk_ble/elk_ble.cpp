#include "wled.h"
#include <NimBLEDevice.h>
#include "elk_light.h"
#include "elk_presets.h"

/*
 * Shows WLED on an ELK/MELK Bluetooth light.
 *
 * WLED draws its effects on a strip that doesn't have to exist. This usermod turns the result into
 * commands for the light, which takes one color for the whole string or one of its own effects.
 * All Bluetooth work happens in a task of its own, because connecting can take many seconds.
 */

#ifndef WLED_BLE_COEX
  #error "elk_ble needs -D WLED_BLE_COEX: the chip restarts if WiFi sleep is off while Bluetooth is on."
#endif

// ---------- The light's own effects as a WLED effect ----------

static uint8_t builtInMode = 255; // set in setup()

// Only an impression for the preview in the browser. The light plays the real one.
static void mode_elk_built_in() {
  const unsigned number = min<unsigned>(SEGMENT.intensity, Elk::EFFECT_COUNT - 1);
  const Elk::OwnEffect own = Elk::describe(number);
  const char* tones = *own.tones ? own.tones : "rygcbp";
  const unsigned count = strlen(tones);
  const unsigned shift = (strip.now * (SEGMENT.speed + 16)) >> 12;
  for (unsigned i = 0; i < SEGLEN; i++) {
    const unsigned at = own.back ? i + shift : i + (0xFFFFFF - shift);
    const Elk::Color c = Elk::toneColor(tones[(at / 5) % count]);
    SEGMENT.setPixelColor(i, RGBW32(c.r, c.g, c.b, 0));
  }
}
static const char _data_FX_MODE_ELK_BUILT_IN[] PROGMEM = "Bluetooth Light@Speed,Effect number;;;1;sx=128,ix=3";

// ---------- Usermod ----------

class ElkBleUsermod : public Usermod {
  private:
    static constexpr uint32_t PACKET_GAP = 100;        // ms, about as fast as the light takes them
    static constexpr uint32_t SCAN_TIME = 5000;        // ms
    static constexpr uint32_t CONNECT_TIMEOUT = 10000; // ms
    static constexpr uint32_t MAX_RETRY_DELAY = 15000; // ms
    static constexpr uint32_t START_WITHOUT_WIFI = 120000; // ms
    static constexpr unsigned MAX_FAILED_WRITES = 10;
    static constexpr unsigned MAX_FOUND = 5;
    static constexpr uint16_t LOWEST_COUNT = 10, HIGHEST_COUNT = 1000; // limits of the light

    enum class State : uint8_t { Waiting, Released, Searching, NotFound, Connecting, Connected, Failed };

    struct Found {
      char name[24];
      char address[18];
      int8_t rssi;
    };

    // Used by both tasks, only while holding _lock
    struct Shared {
      Elk::Wanted wanted;
      char address[18] = "";     // light to connect to, empty: the nearest one
      char connectedTo[18] = "";
      char name[24] = "";
      bool enabled = true;
      bool updating = false;     // a firmware update needs the radio
      bool setupMessage = false;
      Found found[MAX_FOUND];
      uint8_t foundCount = 0;
    } _shared;
    SemaphoreHandle_t _lock = nullptr;
    volatile State _state = State::Waiting;
    volatile uint32_t _drops = 0;
    TaskHandle_t _task = nullptr;

    struct Guard {
      SemaphoreHandle_t lock;
      explicit Guard(SemaphoreHandle_t l) : lock(l) { xSemaphoreTake(lock, portMAX_DELAY); }
      ~Guard() { xSemaphoreGive(lock); }
      Guard(const Guard&) = delete;
      Guard& operator=(const Guard&) = delete;
    };

    // Settings, main task only
    bool _enabled = true;
    bool _ownEffects = true;
    bool _setupMessage = false;
    uint16_t _ledCount = 0; // 0: leave the light as it is
    char _address[18] = "";

    // Main task only
    uint16_t _newLedCount = 0;
    Elk::FlashGuard _flashGuard;
    Elk::Wanted _wanted;
    uint32_t _lastTick = 0;
    uint32_t _lookHash = 0;
    uint32_t _lookChangedAt = 0;
    bool _picked = false; // _pick belongs to the current look
    uint8_t _pick = 0;

    static const char _name[];

    // ---------- Choosing what to show (main task) ----------

    // The segment, if the light can play its own effect for it
    const Segment* ownEffectSegment() const {
      if (realtimeMode != REALTIME_MODE_INACTIVE || strip.getActiveSegmentsNum() != 1) return nullptr;
      const Segment& seg = strip.getMainSegment();
      if (!seg.isActive()) return nullptr;
      if (seg.mode == builtInMode) return &seg;
      return _ownEffects && Elk::findReplacement(seg.mode) ? &seg : nullptr;
    }

    static Elk::Color toColor(uint32_t c) {
      const unsigned w = W(c); // the light has no white LEDs
      return {(uint8_t)min(255U, R(c) + w), (uint8_t)min(255U, G(c) + w), (uint8_t)min(255U, B(c) + w)};
    }

    static uint8_t pickFor(const Segment& seg) {
      const Elk::Replacement& how = *Elk::findReplacement(seg.mode);
      const Elk::Color slots[3] = {toColor(seg.colors[0]), toColor(seg.colors[1]), toColor(seg.colors[2])};
      const bool swapped = how.flags & Elk::Swapped;
      const Elk::Color ground = how.flags & Elk::ThreeSlots ? Elk::Color() : slots[swapped ? 0 : 1];

      Elk::Color colors[16];
      size_t count = 0;
      if (seg.palette > 2 || seg.palette == 1) {
        if (!(how.flags & Elk::NoPalette)) {
          const CRGBPalette16& palette = Segment::getCurrentPalette();
          for (const CRGB& c : palette.entries) colors[count++] = {c.r, c.g, c.b};
        }
      }
      if (!count && how.flags & Elk::Rainbow) {
        for (const char* tone = "rygcbp"; *tone; tone++) colors[count++] = Elk::toneColor(*tone);
      }
      if (!count && how.flags & Elk::ThreeSlots) {
        for (const Elk::Color& c : slots) colors[count++] = c;
      }
      if (!count) colors[count++] = slots[swapped ? 1 : 0];
      return Elk::pickEffect(how.family, colors, count, ground, seg.reverse);
    }

    static uint32_t hashLook(const Segment& seg) {
      uint32_t hash = 2166136261U; // FNV-1a
      const uint32_t values[] = {seg.mode, seg.palette, seg.reverse, seg.colors[0], seg.colors[1], seg.colors[2]};
      for (uint32_t v : values) hash = (hash ^ v) * 16777619U;
      return hash;
    }

    void updateWanted(uint32_t now) {
      const Segment* own = ownEffectSegment();
      const Segment& main = strip.getMainSegment();
      const Elk::Color color = _flashGuard.take(now);
      unsigned level = bri;

      if (own) {
        level = level * own->opacity / 255; // for colors this is already in the pixels
        if (own->mode == builtInMode) {
          _wanted.effect = min<unsigned>(own->intensity, Elk::EFFECT_COUNT - 1);
          _wanted.ownEffect = true;
        } else if (_picked) {
          _wanted.effect = _pick;
          _wanted.ownEffect = true;
        } // else keep the previous look until the new colors are settled
        _wanted.speed = (own->speed * 100 + 127) / 255;
      } else {
        _wanted.ownEffect = false;
        _wanted.color = color;
        _wanted.repeat = main.mode != FX_MODE_STATIC || realtimeMode != REALTIME_MODE_INACTIVE;
      }
      _wanted.on = bri > 0 && !(own && !own->on);
      _wanted.brightness = max(1U, (level * 100 + 127) / 255);
      _wanted.ledCount = _newLedCount;

      Guard guard(_lock);
      _shared.wanted = _wanted;
    }

    // ---------- Bluetooth (own task) ----------

    void setState(State state) { _state = state; }

    bool mayConnect() {
      Guard guard(_lock);
      return _shared.enabled && !_shared.updating;
    }

    // Keeps only the lights, because a busy building can have hundreds of Bluetooth devices.
    struct ScanCallbacks : public NimBLEScanCallbacks {
      SemaphoreHandle_t lock = nullptr;
      std::string wanted; // address, empty: the strongest signal
      bool any = false;   // the fields below are set
      NimBLEAddress address;
      std::string name;
      int rssi = 0;
      Found found[MAX_FOUND];
      uint8_t foundCount = 0;

      void onResult(const NimBLEAdvertisedDevice* device) override {
        const std::string deviceName = device->getName();
        const std::string deviceAddress = device->getAddress().toString();
        const bool isLight = Elk::isLightName(deviceName.c_str());
        Guard guard(lock);
        if (isLight) {
          unsigned i = 0;
          while (i < foundCount && strcmp(found[i].address, deviceAddress.c_str())) i++;
          if (i < MAX_FOUND) {
            strlcpy(found[i].name, deviceName.c_str(), sizeof(found[i].name));
            strlcpy(found[i].address, deviceAddress.c_str(), sizeof(found[i].address));
            found[i].rssi = device->getRSSI();
            if (i == foundCount) foundCount++;
          }
        }
        if (wanted.empty() ? isLight && (!any || device->getRSSI() > rssi) : deviceAddress == wanted) {
          any = true;
          address = device->getAddress();
          name = deviceName;
          rssi = device->getRSSI();
        }
      }
    } _scan;

    // Searches for the chosen light, or for the one with the strongest signal.
    bool findLight(NimBLEAddress& address, std::string& name) {
      setState(State::Searching);
      {
        Guard guard(_lock);
        _scan.lock = _lock;
        _scan.wanted = _shared.address;
        _scan.any = false;
        _scan.foundCount = 0;
      }
      NimBLEScan* scan = NimBLEDevice::getScan();
      scan->setScanCallbacks(&_scan);
      scan->setMaxResults(0);    // only report them to _scan
      scan->setActiveScan(true); // names often come in the scan response
      scan->setInterval(100);
      scan->setWindow(50);       // leave half of the time to WiFi
      if (!scan->start(SCAN_TIME)) return false;
      while (scan->isScanning()) {
        vTaskDelay(pdMS_TO_TICKS(50));
        Guard guard(_lock);
        if (_scan.any && !_scan.wanted.empty()) break;
      }
      // Not from the callback: that would delete the device it was called for.
      if (scan->isScanning()) scan->stop();

      Guard guard(_lock);
      memcpy(_shared.found, _scan.found, sizeof(_shared.found));
      _shared.foundCount = _scan.foundCount;
      if (_scan.any) {
        address = _scan.address;
        name = _scan.name;
      }
      return _scan.any;
    }

    NimBLERemoteCharacteristic* connect(NimBLEClient* client) {
      NimBLEAddress address;
      std::string name;
      if (!findLight(address, name)) {
        setState(State::NotFound);
        return nullptr;
      }
      if (!mayConnect()) return nullptr;
      setState(State::Connecting);
      NimBLERemoteCharacteristic* writer = nullptr;
      if (client->connect(address, true, false, false)) {
        NimBLERemoteService* service = client->getService("fff0");
        if (service) writer = service->getCharacteristic("fff3");
        if (writer && !writer->canWrite() && !writer->canWriteNoResponse()) writer = nullptr;
      }
      if (!writer) {
        client->disconnect();
        setState(State::Failed);
        return nullptr;
      }
      Guard guard(_lock);
      strlcpy(_shared.connectedTo, address.toString().c_str(), sizeof(_shared.connectedTo));
      strlcpy(_shared.name, name.c_str(), sizeof(_shared.name));
      setState(State::Connected);
      return writer;
    }

    static bool write(NimBLERemoteCharacteristic* writer, const Elk::Packet& packet) {
      return writer->writeValue(packet.data, packet.size, !writer->canWriteNoResponse());
    }

    // Keeps the light up to date until the connection ends.
    void serve(NimBLEClient* client, NimBLERemoteCharacteristic* writer, Elk::Sender& sender) {
      sender.forget();
      bool setupMessage;
      {
        Guard guard(_lock);
        setupMessage = _shared.setupMessage;
      }
      if (setupMessage) for (const Elk::Packet& packet : Elk::SETUP_PACKETS) {
        write(writer, packet);
        vTaskDelay(pdMS_TO_TICKS(1000));
      }

      unsigned failed = 0;
      while (client->isConnected() && mayConnect() && failed < MAX_FAILED_WRITES) {
        Elk::Wanted wanted;
        {
          Guard guard(_lock);
          if (*_shared.address && strcmp(_shared.address, _shared.connectedTo)) break; // another light was chosen
          wanted = _shared.wanted;
        }
        const Elk::Packet packet = sender.next(wanted, millis());
        if (!packet.size) {
          vTaskDelay(pdMS_TO_TICKS(20));
          continue;
        }
        if (write(writer, packet)) {
          sender.sent(millis());
          failed = 0;
        } else {
          failed++;
        }
        vTaskDelay(pdMS_TO_TICKS(PACKET_GAP));
      }
      if (mayConnect()) _drops = _drops + 1;
      client->disconnect();
      for (int i = 0; i < 50 && client->isConnected(); i++) vTaskDelay(pdMS_TO_TICKS(20));
    }

    [[noreturn]] void run() {
      NimBLEDevice::init("");
      NimBLEClient* client = NimBLEDevice::createClient();
      client->setConnectTimeout(CONNECT_TIMEOUT);
      client->setConnectionParams(24, 48, 0, 400); // 30-60 ms between packets, lost after 4 s
      Elk::Sender sender;
      uint32_t retryDelay = 1000;
      for (;;) {
        if (!mayConnect()) {
          setState(State::Released);
          vTaskDelay(pdMS_TO_TICKS(200));
          continue;
        }
        NimBLERemoteCharacteristic* writer = connect(client);
        if (writer) {
          serve(client, writer, sender);
          retryDelay = 1000;
        }
        vTaskDelay(pdMS_TO_TICKS(retryDelay));
        if (!writer) retryDelay = min(retryDelay * 2, MAX_RETRY_DELAY);
      }
    }

    void startBluetooth() {
      if (_task || !_lock) return;
      // Same priority as WLED's own loop, so neither starves the other.
      if (xTaskCreate([](void* self) { static_cast<ElkBleUsermod*>(self)->run(); }, "elk_ble", 5120, this, 1, &_task) != pdPASS) {
        _task = nullptr;
        errorFlag = ERR_NORAM;
      }
    }

    // ---------- Presets ----------

    void writePresets() {
      File file = WLED_FS.open(F("/presets.json"), "r");
      const size_t size = file ? file.size() : 0;
      if (file) file.close();
      if (size > 10) return; // more than the empty {"0":{}}
      file = WLED_FS.open(F("/presets.json"), "w");
      if (!file) return;
      file.print(F("{\"0\":{}"));
      for (unsigned i = 0; i < ELK_PRESET_COUNT; i++) {
        const ElkPreset& p = ELK_PRESETS[i];
        file.printf(",\n\"%u\":{\"on\":true,\"mainseg\":0,\"seg\":[{\"id\":0,\"on\":true,\"bri\":255,\"col\":[", i + 1);
        for (int k = 0; k < 3; k++) {
          const uint32_t c = p.colors[k];
          file.printf("%s[%u,%u,%u]", k ? "," : "", R(c), G(c), B(c));
        }
        file.printf("],\"fx\":%u,\"sx\":%u,\"ix\":%u,\"pal\":%u,\"sel\":true,\"rev\":false}],\"n\":\"%s\",\"ql\":\"%s\"}",
          p.mode == ELK_BUILT_IN ? builtInMode : p.mode, p.speed, p.intensity, p.palette, p.name, p.label);
      }
      // A playlist with 20 seconds of each
      file.printf(",\n\"%u\":{\"on\":true,\"playlist\":{\"ps\":[", ELK_PRESET_COUNT + 1);
      for (unsigned i = 0; i < ELK_PRESET_COUNT; i++) file.printf("%s%u", i ? "," : "", i + 1);
      file.print(F("],\"dur\":200,\"transition\":7,\"repeat\":0,\"end\":0,\"r\":false},\"n\":\"Play all\",\"ql\":\"▶️\"}}"));
      file.close();
    }

  public:
    void setup() override {
      builtInMode = strip.addEffect(255, &mode_elk_built_in, _data_FX_MODE_ELK_BUILT_IN);
      writePresets();
      _lock = xSemaphoreCreateMutex();
      shareSettings();
    }

    // Setting up WiFi through the access point works better without Bluetooth, so that comes later.
    void connected() override { startBluetooth(); }

    void handleOverlayDraw() override {
      const unsigned length = strip.getLengthTotal();
      if (!length) return;
      const Segment& main = strip.getMainSegment();
      if (realtimeMode == REALTIME_MODE_INACTIVE && strip.getActiveSegmentsNum() == 1 && Elk::usesMiddleLed(main.mode)) {
        _flashGuard.add(toColor(strip.getPixelColorNoMap((main.start + main.stop) / 2)));
      } else {
        Elk::Mixer mixer;
        for (unsigned i = 0; i < length; i++) mixer.add(toColor(strip.getPixelColorNoMap(i)));
        _flashGuard.add(mixer.result());
      }

      const Segment* own = ownEffectSegment();
      if (!own || own->mode == builtInMode) {
        _lookHash = 0;
        _picked = false;
        return;
      }
      const uint32_t hash = hashLook(*own);
      if (hash != _lookHash) {
        _lookHash = hash;
        _lookChangedAt = millis();
        _picked = false;
      } else if (!_picked && !own->isInTransition() && millis() - _lookChangedAt > 100) {
        // The palette of the segment that was drawn last is only complete after a transition.
        _pick = pickFor(*own);
        _picked = true;
      }
    }

    void loop() override {
      if (!_lock) return;
      const uint32_t now = millis();
      if (!_task && now > START_WITHOUT_WIFI) startBluetooth();
      if (now - _lastTick < PACKET_GAP) return;
      _lastTick = now;
      updateWanted(now);

      // Stay with the light that was found first, even if a neighbor's is nearer some day.
      if (!*_address && _state == State::Connected) {
        {
          Guard guard(_lock);
          strlcpy(_address, _shared.connectedTo, sizeof(_address));
          strlcpy(_shared.address, _address, sizeof(_shared.address));
        }
        configNeedsWrite = true;
      }
    }

    void onUpdateBegin(bool begin) override {
      if (!_lock) return;
      Guard guard(_lock);
      _shared.updating = begin;
    }

    void addToJsonInfo(JsonObject& root) override {
      if (!_lock) return;
      JsonObject user = root["u"];
      if (user.isNull()) user = root.createNestedObject("u");

      static const char* const TEXTS[] = {"Waiting for WiFi", "Released", "Searching", "Not found", "Connecting", "Connected", "Connection failed"};
      const State state = _state;
      Shared shared;
      {
        Guard guard(_lock);
        shared = _shared;
      }

      JsonArray status = user.createNestedArray(F("Bluetooth light"));
      String text = TEXTS[(unsigned)state];
      text += F("<br><button class=\"btn btn-xs\" onclick=\"requestJson({elk:{connect:");
      text += _enabled ? F("false}})\">Release</button>") : F("true}})\">Connect</button>");
      status.add(text);

      if (state == State::Connected) {
        JsonArray playing = user.createNestedArray(F("Light shows"));
        const Elk::Wanted& w = shared.wanted;
        char line[64];
        if (!w.on) strcpy_P(line, PSTR("Off"));
        else if (w.ownEffect) snprintf_P(line, sizeof(line), PSTR("Own effect %u, %s"), w.effect, Elk::EFFECT_NAMES[w.effect]);
        else snprintf_P(line, sizeof(line), PSTR("Color #%02x%02x%02x"), w.color.r, w.color.g, w.color.b);
        playing.add(line);
        if (_drops) {
          JsonArray drops = user.createNestedArray(F("Connection lost"));
          drops.add((uint32_t)_drops);
          drops.add(F(" times"));
        }
      } else {
        // Names come from strangers' devices and WLED shows this as HTML, so only addresses are listed.
        for (unsigned i = 0; i < shared.foundCount; i++) {
          JsonArray found = user.createNestedArray(String(F("Light nearby ")) + (i + 1));
          found.add(String(shared.found[i].address));
          found.add(String(F(" (")) + shared.found[i].rssi + F(" dBm)"));
        }
      }
    }

    void addToJsonState(JsonObject& root) override {
      JsonObject elk = root.createNestedObject("elk");
      elk[F("connect")] = _enabled;
      elk[F("connected")] = _state == State::Connected;
    }

    void readFromJsonState(JsonObject& root) override {
      JsonVariant connect = root["elk"][F("connect")];
      if (!connect.is<bool>() || connect.as<bool>() == _enabled) return;
      _enabled = connect.as<bool>();
      shareSettings();
      configNeedsWrite = true;
    }

    void addToConfig(JsonObject& root) override {
      JsonObject top = root.createNestedObject(FPSTR(_name));
      top[F("connect")] = _enabled;
      top[F("address")] = _address;
      top[F("leds")] = _ledCount;
      top[F("own-effects")] = _ownEffects;
      top[F("setup-message")] = _setupMessage;
    }

    bool readFromConfig(JsonObject& root) override {
      JsonObject top = root[FPSTR(_name)];
      bool complete = !top.isNull();
      complete &= getJsonValue(top[F("connect")], _enabled, true);
      complete &= getJsonValue(top[F("own-effects")], _ownEffects, true);
      complete &= getJsonValue(top[F("setup-message")], _setupMessage, false);

      const char* address = top[F("address")] | "";
      strlcpy(_address, strnlen(address, sizeof(_address)) < sizeof(_address) ? address : "", sizeof(_address));
      if (!Elk::normalizeAddress(_address)) *_address = 0;

      int leds = _ledCount;
      complete &= getJsonValue(top[F("leds")], leds, 0);
      leds = leds <= 0 ? 0 : constrain(leds, LOWEST_COUNT, HIGHEST_COUNT);
      // The light remembers the number, so it's only sent after a change, not at every start.
      if (_lock && leds != _ledCount) _newLedCount = leds;
      _ledCount = leds;
      shareSettings();
      return complete;
    }

    void appendConfigData(Print& out) override {
      out.print(F("addInfo('ELK light:connect',1,'one app at a time can use the light');"));
      out.print(F("addInfo('ELK light:address',1,'empty: nearest light');"));
      out.print(F("addInfo('ELK light:leds',1,'on the string, 0: don\\'t change');"));
      out.print(F("addInfo('ELK light:own-effects',1,'use the light\\'s nearest effect where WLED moves single LEDs');"));
      out.print(F("addInfo('ELK light:setup-message',1,'only if it connects but ignores commands');"));
    }

    uint16_t getId() override { return USERMOD_ID_ELK_BLE; }

  private:
    void shareSettings() {
      if (!_lock) return; // settings are read before setup(), which calls this again
      Guard guard(_lock);
      _shared.enabled = _enabled;
      _shared.setupMessage = _setupMessage;
      strlcpy(_shared.address, _address, sizeof(_shared.address));
    }
};

const char ElkBleUsermod::_name[] PROGMEM = "ELK light";

static ElkBleUsermod elk_ble;
REGISTER_USERMOD(elk_ble);
