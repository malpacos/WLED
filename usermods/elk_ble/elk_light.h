#pragma once
/*
 * Everything about ELK/MELK lights that needs neither WLED nor Bluetooth: building packets,
 * deciding which packet comes next, reducing a strip to one color, and choosing the light's own
 * effect that is nearest to a WLED effect. Tested on a computer, see test/.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "elk_tables.h"

namespace Elk {

struct Color {
  uint8_t r, g, b;
  constexpr Color() : r(0), g(0), b(0) {}
  constexpr Color(uint8_t red, uint8_t green, uint8_t blue) : r(red), g(green), b(blue) {}
  bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b; }
  bool operator!=(const Color& o) const { return !(*this == o); }
  uint8_t top() const { return r > g ? (r > b ? r : b) : (g > b ? g : b); }
  bool isDark() const { return top() < 24; }
};

// ---------- Packets ----------

struct Packet {
  uint8_t size;     // 0: nothing to send
  uint8_t data[9];
};

constexpr Packet NO_PACKET = {0, {}};

inline Packet packet9(uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5, uint8_t b6, uint8_t b7) {
  return {9, {0x7E, b1, b2, b3, b4, b5, b6, b7, 0xEF}};
}
inline Packet powerPacket(bool on)               { return packet9(4, 4, on, 0, on, 0xFF, 0); }
inline Packet colorPacket(Color c)               { return packet9(7, 5, 3, c.r, c.g, c.b, 0x10); }
inline Packet brightnessPacket(uint8_t percent)  { return packet9(4, 1, percent, 0xFF, 0xFF, 0xFF, 0); }
inline Packet effectPacket(uint8_t effect)       { return packet9(5, 3, effect, 6, 0xFF, 0xFF, 0); }
inline Packet speedPacket(uint8_t percent)       { return packet9(4, 2, percent, 0xFF, 0xFF, 0xFF, 0); }
// The light stores this value.
inline Packet ledCountPacket(uint16_t count)     { return packet9(7, 0x21, count & 0xFF, count >> 8, 0, 0xFF, 0); }

// Some MELK lights ignore commands until they get these two, a second apart.
static const Packet SETUP_PACKETS[] = {{3, {0x7E, 0x07, 0x83}}, {3, {0x7E, 0x04, 0x04}}};

// ---------- What the light should do, and what it was told ----------

struct Wanted {
  bool on = false;
  uint8_t brightness = 100;  // percent, 1-100
  bool ownEffect = false;    // play "effect" at "speed" instead of showing "color"
  bool repeat = false;       // send an unchanged color again once a second, in case one got lost
  uint8_t effect = 0;
  uint8_t speed = 50;        // percent
  Color color;
  uint16_t ledCount = 0;     // 0: leave as it is
};

// Compares the wanted state with what was sent and returns one packet at a time. Values that
// change faster than the light takes them are skipped, so nothing ever queues up.
class Sender {
  public:
    // After a new connection nothing is known about the light.
    void forget() {
      const uint16_t count = _ledCount;
      *this = Sender();
      _ledCount = count;
    }

    // The next packet, or one of size 0 if the light is up to date. Call sent() once it is written.
    Packet next(const Wanted& w, uint32_t now) {
      _pending = Kind::None;
      if (w.ledCount && w.ledCount != _ledCount)          return prepare(Kind::LedCount, ledCountPacket(w.ledCount), w);
      if (!_powerKnown || _on != w.on)                    return prepare(Kind::Power, powerPacket(w.on), w);
      if (!w.on)                                          return NO_PACKET;
      if (_brightness != w.brightness)                    return prepare(Kind::Brightness, brightnessPacket(w.brightness), w);
      if (w.ownEffect) {
        if (_look != Look::Effect || _effect != w.effect) return prepare(Kind::Effect, effectPacket(w.effect), w);
        if (_speed != w.speed)                            return prepare(Kind::Speed, speedPacket(w.speed), w);
        return NO_PACKET;
      }
      if (_look != Look::Color || _color != w.color || (w.repeat && now - _colorAt >= 1000))
        return prepare(Kind::Color, colorPacket(w.color), w);
      return NO_PACKET;
    }

    void sent(uint32_t now) {
      switch (_pending) {
        case Kind::LedCount:   _ledCount = _prepared.ledCount; break;
        case Kind::Power:      _powerKnown = true; _on = _prepared.on; _look = Look::Unknown; _brightness = 0; break;
        case Kind::Brightness: _brightness = _prepared.brightness; break;
        case Kind::Effect:     _look = Look::Effect; _effect = _prepared.effect; _speed = 255; break;
        case Kind::Speed:      _speed = _prepared.speed; break;
        case Kind::Color:      _look = Look::Color; _color = _prepared.color; _colorAt = now; break;
        case Kind::None:       break;
      }
      _pending = Kind::None;
    }

  private:
    enum class Kind : uint8_t { None, LedCount, Power, Brightness, Effect, Speed, Color };
    enum class Look : uint8_t { Unknown, Effect, Color };

    Packet prepare(Kind kind, Packet packet, const Wanted& w) {
      _pending = kind;
      _prepared = w;
      return packet;
    }

    Kind _pending = Kind::None;
    Wanted _prepared;
    bool _powerKnown = false;
    bool _on = false;
    uint8_t _brightness = 0; // never wanted, so 0 means unknown
    Look _look = Look::Unknown;
    uint8_t _effect = 0;
    uint8_t _speed = 255;    // above 100 means unknown
    Color _color;
    uint32_t _colorAt = 0;
    uint16_t _ledCount = 0;
};

// ---------- One color for the whole strip ----------

// Root mean square per channel: exact if all LEDs are alike, and a few bright LEDs still show.
class Mixer {
  public:
    void add(Color c) {
      _r += c.r * c.r;
      _g += c.g * c.g;
      _b += c.b * c.b;
      _count++;
    }
    Color result() const {
      if (!_count) return Color();
      return {root(_r), root(_g), root(_b)};
    }
  private:
    uint8_t root(uint32_t sum) const { return (uint8_t)lroundf(sqrtf((float)sum / _count)); }
    uint32_t _r = 0, _g = 0, _b = 0, _count = 0; // enough for 66000 LEDs
};

// Turns the frames of an effect into colors for the light, which takes about ten a second. Short
// flashes are kept, but the whole string never flashes more than twice a second, for people with
// photosensitive epilepsy.
class FlashGuard {
  public:
    static constexpr uint32_t FLASH_INTERVAL = 500; // ms
    static constexpr int JUMP = 100;                // smaller steps are part of a fade

    void add(Color c) {
      _last = c;
      if (!_any || brightness(c) > brightness(_peak)) _peak = c;
      _any = true;
    }

    // The color to send now. Call at the pace of the light.
    Color take(uint32_t now) {
      if (!_any) return _shown;
      // A flash between two calls would be missed without the peak.
      const Color goal = isRise(_shown, _peak) ? _peak : _last;
      if (isRise(_shown, goal)) {
        if (_flashed && now - _flashAt < FLASH_INTERVAL) {
          _peak = _last;
          return _shown;
        }
        _flashed = true;
        _flashAt = now;
      }
      _shown = goal;
      _peak = _last;
      return _shown;
    }

  private:
    static int brightness(Color c) { return c.r + c.g + c.b; }
    // A jump to a brighter color, or to another one of about the same brightness
    static bool isRise(Color from, Color to) {
      const int dr = to.r - from.r, dg = to.g - from.g, db = to.b - from.b;
      const int most = dr > dg ? (dr > db ? dr : db) : (dg > db ? dg : db);
      return most > JUMP && dr + dg + db > -JUMP;
    }

    Color _last, _peak, _shown;
    bool _any = false;
    bool _flashed = false;
    uint32_t _flashAt = 0;
};

// ---------- The light's own effects ----------

struct OwnEffect {
  Family family = Family::None;
  bool back = false;
  const char* tones = "";  // one letter per color
  char ground = 0;         // background color, 0 for dark
};

inline Color toneColor(char tone) {
  switch (tone) {
    case 'r': return {255, 0, 0};
    case 'g': return {0, 255, 0};
    case 'b': return {0, 0, 255};
    case 'y': return {255, 255, 0};
    case 'c': return {0, 255, 255};
    case 'p': return {190, 0, 255};
    default:  return {255, 255, 255};
  }
}

// Reads the first word of an effect name, such as "7-Color", "R-G-B", "Red" or "Red-Dot".
inline const char* readTones(const char* word, size_t length) {
  static const struct { const char* word; const char* tones; } WORDS[] = {
    {"7-Color", "rygcbpw"}, {"R-G-B", "rgb"}, {"Y-C-P", "ycp"}, {"B-P-C-Y", "bpcy"}, {"B-G-C-Y", "bgcy"},
    {"Red", "r"}, {"Green", "g"}, {"Blue", "b"}, {"Yellow", "y"}, {"Cyan", "c"}, {"Purple", "p"}, {"White", "w"},
  };
  for (const auto& w : WORDS) if (strlen(w.word) == length && !strncmp(w.word, word, length)) return w.tones;
  return nullptr;
}

// The name says what an effect looks like. Those of no known family keep Family::None.
inline OwnEffect describe(uint8_t id) {
  OwnEffect effect;
  if (id >= EFFECT_COUNT) return effect;
  const char* name = EFFECT_NAMES[id];
  const char* rest = strchr(name, ' ');
  if (!rest) return effect;
  const size_t first = rest - name;
  rest++;
  effect.back = strstr(rest, "Back") || !strcmp(rest, "Close");

  if (!strncmp(rest, "in ", 3)) { // "Red-Dot in White Running" or "7-Color in Red Running"
    rest += 3;
    const char* end = strchr(rest, ' ');
    if (!end) return effect;
    const char* ground = readTones(rest, end - rest);
    const bool dot = first > 4 && !strncmp(name + first - 4, "-Dot", 4);
    const char* tones = readTones(name, dot ? first - 4 : first);
    if (!ground || !tones) return effect;
    effect.tones = tones;
    effect.ground = ground[0];
    effect.family = dot ? Family::Dot : Family::In;
    return effect;
  }

  if (!strncmp(rest, "Flow", 4)) { // "W-R-W Flow" is red on white
    static const char SINGLE[][2] = {"r", "y", "g", "c", "b", "p", "w"};
    for (const char* tone : SINGLE) if (*tone == name[2] - 'A' + 'a') effect.tones = tone;
    effect.ground = name[0] - 'A' + 'a';
    effect.family = Family::Flow;
    return effect;
  }

  static const struct { const char* word; Family family; } KINDS[] = {
    {"Open", Family::Open}, {"Close", Family::Open}, {"Tail", Family::Tail}, {"Tail Back", Family::Tail},
    {"Trans", Family::Trans}, {"Trans Back", Family::Trans}, {"Marquee", Family::Marquee},
    {"Running", Family::Run}, {"Run Back", Family::Run}, {"Race", Family::Race}, {"Race Back", Family::Race},
    {"Wave", Family::Wave}, {"Wave Back", Family::Wave}, {"Flush", Family::Flush}, {"Flush Back", Family::Flush},
  };
  const char* tones = readTones(name, first);
  if (!tones) return effect;
  effect.tones = tones;
  for (const auto& k : KINDS) if (!strcmp(k.word, rest)) effect.family = k.family;
  return effect;
}

// Distance between two hues. Brightness doesn't count.
inline float hueDistance(Color a, Color b) {
  const float ta = a.top() ? a.top() : 1, tb = b.top() ? b.top() : 1;
  const float r = a.r / ta - b.r / tb, g = a.g / ta - b.g / tb, bl = a.b / ta - b.b / tb;
  return sqrtf(r * r + g * g + bl * bl);
}

// The light's effect of one family whose colors are nearest to the wanted ones.
inline uint8_t pickEffect(Family family, const Color* colors, size_t count, Color ground, bool reverse) {
  constexpr size_t MAX_COLORS = 16;
  Color wanted[MAX_COLORS];
  size_t wantedCount = 0;
  for (size_t i = 0; i < count && wantedCount < MAX_COLORS; i++) if (!colors[i].isDark()) wanted[wantedCount++] = colors[i];
  if (!wantedCount) wanted[wantedCount++] = {255, 255, 255};
  // Without a background color, effects that need one give way to plain running lights.
  if (ground.isDark() && (family == Family::Dot || family == Family::Flow || family == Family::In)) family = Family::Run;

  int best = -1;
  float bestScore = 0;
  for (unsigned id = 0; id < EFFECT_COUNT; id++) {
    const OwnEffect own = describe(id);
    if (own.family != family) continue;
    if (own.back != reverse && family != Family::Marquee) continue; // marquees run one way only

    const size_t ownCount = strlen(own.tones);
    float missing = 0, extra = 0;
    for (size_t i = 0; i < wantedCount; i++) {
      float nearest = 9;
      for (size_t k = 0; k < ownCount; k++) nearest = fminf(nearest, hueDistance(wanted[i], toneColor(own.tones[k])));
      missing += nearest;
    }
    for (size_t k = 0; k < ownCount; k++) {
      float nearest = 9;
      for (size_t i = 0; i < wantedCount; i++) nearest = fminf(nearest, hueDistance(toneColor(own.tones[k]), wanted[i]));
      extra += nearest;
    }
    float score = missing / wantedCount + extra / ownCount;
    if (own.ground) score += 2 * hueDistance(ground, toneColor(own.ground));
    if (best < 0 || score < bestScore - 1e-5f) {
      best = id;
      bestScore = score;
    }
  }
  return best < 0 ? 0 : best;
}

inline const Replacement* findReplacement(uint8_t mode) {
  for (const Replacement& r : REPLACEMENTS) if (r.mode == mode) return &r;
  return nullptr;
}

inline bool usesMiddleLed(uint8_t mode) {
  for (uint8_t m : MIDDLE_LED_MODES) if (m == mode) return true;
  return false;
}

// ---------- Names and addresses ----------

// Whether a Bluetooth name belongs to a light that this code can control. Models with "ELK-*" in
// the name encrypt some commands.
inline bool isLightName(const char* name) {
  if (strstr(name, "ELK-*")) return false;
  return !strncmp(name, "MELK-", 5) || !strncmp(name, "ELK-", 4);
}

// Lower-cases "BE:69:..." in place. False if it is no Bluetooth address.
inline bool normalizeAddress(char* text) {
  if (strnlen(text, 18) != 17) return false;
  for (int i = 0; i < 17; i++) {
    char& c = text[i];
    if (i % 3 == 2) {
      if (c != ':') return false;
    } else {
      if (c >= 'A' && c <= 'F') c += 'a' - 'A';
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
  }
  return true;
}

} // namespace Elk
