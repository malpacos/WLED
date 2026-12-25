// Tests for elk_light.h. Runs on a computer:
//   g++ -std=c++11 -Wall -Wextra -o /tmp/test_elk_light usermods/elk_ble/test/test_elk_light.cpp && /tmp/test_elk_light
#include <stdio.h>
#include "../elk_light.h"
using namespace Elk;

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { printf("line %d failed: %s\n", __LINE__, #condition); failures++; } } while (0)

static bool same(const Packet& p, const char* hex) {
  char text[40] = "";
  for (int i = 0; i < p.size; i++) sprintf(text + strlen(text), "%s%02x", i ? " " : "", p.data[i]);
  if (!strcmp(text, hex)) return true;
  printf("  got %s, expected %s\n", text, hex);
  return false;
}

static void testPackets() {
  // Color, effects and the LED count are confirmed on a real MELK-OA10.
  CHECK(same(powerPacket(true),        "7e 04 04 01 00 01 ff 00 ef"));
  CHECK(same(powerPacket(false),       "7e 04 04 00 00 00 ff 00 ef"));
  CHECK(same(colorPacket({1, 2, 255}), "7e 07 05 03 01 02 ff 10 ef"));
  CHECK(same(brightnessPacket(50),     "7e 04 01 32 ff ff ff 00 ef"));
  CHECK(same(effectPacket(212),        "7e 05 03 d4 06 ff ff 00 ef"));
  CHECK(same(speedPacket(80),          "7e 04 02 50 ff ff ff 00 ef"));
  CHECK(same(ledCountPacket(300),      "7e 07 21 2c 01 00 ff 00 ef"));
}

// Sends until the light is up to date and returns the number of packets.
static int drain(Sender& sender, const Wanted& w, uint32_t now, char* order) {
  int count = 0;
  *order = 0;
  for (; count < 20; count++) {
    const Packet p = sender.next(w, now);
    if (!p.size) break;
    sprintf(order + strlen(order), "%02x ", p.data[2]);
    sender.sent(now);
  }
  return count;
}

static void testSender() {
  Sender sender;
  Wanted w;
  char order[100];
  w.on = true;
  w.color = {255, 0, 0};
  drain(sender, w, 0, order);
  CHECK(!strcmp(order, "04 01 05 ")); // power, brightness, color
  CHECK(drain(sender, w, 5000, order) == 0);

  w.repeat = true;
  CHECK(drain(sender, w, 6000, order) == 1);
  CHECK(drain(sender, w, 6500, order) == 0);
  CHECK(drain(sender, w, 7000, order) == 1);
  w.repeat = false;

  // An effect, then only its speed, so that it doesn't start over
  w.ownEffect = true;
  w.effect = 77;
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "03 02 "));
  w.speed = 90;
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "02 "));

  // A packet that failed is prepared again
  w.brightness = 20;
  CHECK(sender.next(w, 7000).data[2] == 1);
  CHECK(sender.next(w, 7000).data[2] == 1);
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "01 "));

  // Nothing but the power goes out while the light is off, and all of it comes back
  w.on = false;
  w.color = {0, 0, 9};
  w.brightness = 30;
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "04 "));
  w.on = true;
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "04 01 03 02 "));

  // The LED count goes out once, even after a new connection
  w.ledCount = 100;
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "21 "));
  sender.forget();
  drain(sender, w, 7000, order);
  CHECK(!strcmp(order, "04 01 03 02 "));
}

static void testMixer() {
  Mixer alike;
  for (int i = 0; i < 1000; i++) alike.add({255, 160, 3});
  CHECK(alike.result() == Color(255, 160, 3));
  Mixer sparse;
  for (int i = 0; i < 100; i++) sparse.add(i < 4 ? Color(255, 255, 255) : Color());
  CHECK(sparse.result() == Color(51, 51, 51)); // an average would give 10
  CHECK(Mixer().result() == Color());
}

// Plays a light that is on for "on" of every "period" ms, drawn every "frame" ms. Returns the
// number of flashes in ten seconds.
static int flashes(uint32_t period, uint32_t on, uint32_t frame, Color bright, Color dark) {
  FlashGuard guard;
  Color before;
  int count = 0;
  uint32_t last = 0;
  bool any = false;
  for (uint32_t t = 0; t < 10000; t += frame) {
    guard.add(t % period < on ? bright : dark);
    if (t % 100 >= frame) continue;
    const Color c = guard.take(t);
    if (t && c == bright && before != bright) {
      if (any) CHECK(t - last >= 500);
      any = true;
      last = t;
      count++;
    }
    before = c;
  }
  return count;
}

static void testFlashGuard() {
  const Color white(255, 255, 255), black, red(255, 0, 0), blue(0, 0, 255);
  CHECK(flashes(1000, 20, 20, white, black) >= 9);   // short flashes are not lost
  CHECK(flashes(1000, 500, 20, white, black) >= 9);
  for (uint32_t period = 40; period < 500; period += 20) {
    CHECK(flashes(period, 20, 20, white, black) <= 20);
    CHECK(flashes(period, period / 2, 20, white, black) <= 20);
    CHECK(flashes(period, period / 2, 20, red, blue) <= 20);
  }
  // Fades pass unchanged
  FlashGuard guard;
  for (int i = 0; i < 200; i++) {
    const uint8_t v = i % 20 < 10 ? i % 10 * 25 : 225 - i % 10 * 25;
    guard.add({v, 0, v});
    CHECK(guard.take(i * 100) == Color(v, 0, v));
  }
}

static uint8_t pick(Family family, Color color, Color ground = Color(), bool reverse = false) {
  return pickEffect(family, &color, 1, ground, reverse);
}

static void testEffects() {
  CHECK(EFFECT_COUNT == 213);
  int known = 0;
  for (unsigned i = 0; i < EFFECT_COUNT; i++) {
    const OwnEffect e = describe(i);
    if (e.family == Family::None) continue;
    known++;
    CHECK(*e.tones);
    CHECK((e.ground != 0) == (e.family == Family::Dot || e.family == Family::In || e.family == Family::Flow));
  }
  CHECK(known > 150);
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Tail, {0, 0, 255})], "Blue Tail"));
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Tail, {0, 0, 90}, {}, true)], "Blue Tail Back"));
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Marquee, {255, 0, 0}, {}, true)], "Red Marquee"));
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Flow, {255, 0, 0}, {255, 255, 255})], "W-R-W Flow"));
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Dot, {255, 0, 0}, {255, 255, 255})], "Red-Dot in White Running"));
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Dot, {255, 0, 0})], "Red Running")); // no background
  CHECK(!strcmp(EFFECT_NAMES[pick(Family::Open, {})], "White Open"));

  Color rainbow[6];
  for (int i = 0; i < 6; i++) rainbow[i] = toneColor("rygcbp"[i]);
  CHECK(!strcmp(EFFECT_NAMES[pickEffect(Family::Race, rainbow, 6, {}, false)], "7-Color Race"));

  for (const Replacement& r : REPLACEMENTS) {
    CHECK(describe(pick(r.family, {255, 0, 0}, {255, 255, 255})).family == r.family);
    CHECK(!usesMiddleLed(r.mode));
  }
  CHECK(findReplacement(39) && !findReplacement(0));
}

static void testNames() {
  CHECK(isLightName("MELK-OA10   2F") && isLightName("ELK-BLEDOM"));
  CHECK(!isLightName("ELK-*BLE") && !isLightName("LED TV") && !isLightName(""));
  char good[] = "AB:CD:EF:01:23:45", bad[] = "AB:CD:EF:01:23:4G", quoted[] = "AB:CD:EF:01:23\"45", empty[] = "";
  CHECK(normalizeAddress(good) && !strcmp(good, "ab:cd:ef:01:23:45"));
  CHECK(!normalizeAddress(bad) && !normalizeAddress(quoted) && !normalizeAddress(empty));
}

int main() {
  testPackets();
  testSender();
  testMixer();
  testFlashGuard();
  testEffects();
  testNames();
  printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
  return failures ? 1 : 0;
}
