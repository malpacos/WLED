#pragma once
#include <stdint.h>

/*
 * Presets for a new device. WLED itself comes without any. Written once, while presets.json is
 * still empty, and ordinary presets from then on.
 */
struct ElkPreset {
  const char* label;    // shown as a quick-load button
  const char* name;
  uint8_t mode;         // WLED effect ID, or ELK_BUILT_IN
  uint8_t speed;
  uint8_t intensity;    // for ELK_BUILT_IN the number of the light's effect
  uint8_t palette;
  uint32_t colors[3];
};

constexpr uint8_t ELK_BUILT_IN = 255; // replaced by the ID that the effect gets at startup

static const ElkPreset ELK_PRESETS[] = {
  {"☀️", "Warm white",         0, 128, 128,  0, {0xFFC880, 0, 0}},
  {"🕯️", "Candlelight",       88,  96, 224,  0, {0xFF8020, 0, 0}},
  {"🔥", "Fireplace",         66,  64, 160, 35, {0xFF5000, 0, 0}},               // Fire 2012
  {"🌈", "Rainbow loop",       8,  60, 128,  0, {0xFFA000, 0, 0}},               // Colorloop
  {"🌌", "Aurora",            38,  24, 128, 50, {0x00FF60, 0x0060FF, 0x8000FF}},
  {"🌊", "Pacific",          101, 128, 128, 51, {0x0060FF, 0, 0}},               // Pacifica
  {"🌇", "Sunset",            65,  60, 128, 13, {0xFF6000, 0, 0}},               // Palette
  {"❤️", "Red heartbeat",    100, 128, 128,  0, {0xFF0010, 0x100000, 0}},
  {"🎄", "Red, green, white", 56,  60, 128,  0, {0xFF0000, 0x00FF00, 0xFFFFFF}}, // Tri Fade
  {"☄️", "Blue comet",        76, 128, 128,  0, {0x0000FF, 0, 0}},               // Meteor
  {"📺", "Television",       116, 128, 128,  0, {0xFFFFFF, 0, 0}},
  {"🏁", "Color race",        39, 128, 128,  0, {0xFFA000, 0, 0}},               // Stream
  {"👋", "Rainbow wave",      63, 128, 128,  0, {0xFFA000, 0, 0}},               // Pride 2015
  {"⚡", "Color energy", ELK_BUILT_IN, 128, 212, 0, {0xFFA000, 0, 0}},
  {"🎲", "Light's auto play", ELK_BUILT_IN, 128, 0, 0, {0xFFA000, 0, 0}},
};
constexpr unsigned ELK_PRESET_COUNT = sizeof(ELK_PRESETS) / sizeof(ELK_PRESETS[0]);
