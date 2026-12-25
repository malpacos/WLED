#pragma once
/*
 * Tables for ELK/MELK lights: the names of the light's own effects, and which of them
 * replaces which WLED effect.
 */
#include <stdint.h>

namespace Elk {

// The index is the effect number that the light expects.
static const char* const EFFECT_NAMES[] = {
  "Auto Play",
  "Magic Forward",
  "Magic Back",
  "7-Color Trans",
  "7-Color Trans Back",
  "R-G-B Trans",
  "R-G-B Trans Back",
  "Y-C-P Trans",
  "Y-C-P Trans Back",
  "6-Color to Red",
  "6-Color to Red Back",
  "6-Color to Green",
  "6-Color to Green Back",
  "6-Color to Blue",
  "6-Color to Blue Back",
  "6-Color to Cyan",
  "6-Color to Cyan Back",
  "6-Color to Yellow",
  "6-Color to Yellow Back",
  "6-Color to Purple",
  "6-Color to Purple Back",
  "6-Color to White",
  "6-Color to White Back",
  "7-Color Tail",
  "7-Color Tail Back",
  "Red Tail",
  "Red Tail Back",
  "Green Tail",
  "Green Tail Back",
  "Blue Tail",
  "Blue Tail Back",
  "Yellow Tail",
  "Yellow Tail Back",
  "Cyan Tail",
  "Cyan Tail Back",
  "Purple Tail",
  "Purple Tail Back",
  "White Tail",
  "White Tail Back",
  "7-Color Water",
  "7-Color Water Back",
  "R-G-B Water",
  "R-G-B Water Back",
  "Y-C-P Water",
  "Y-C-P Water Back",
  "R-G Water",
  "R-G Water Back",
  "G-B Water",
  "G-B Water Back",
  "Y-B Water",
  "Y-B Water Back",
  "Y-C Water",
  "Y-C Water Back",
  "C-P Water",
  "C-P Water Back",
  "White Water",
  "White Water Back",
  "7-Color Close",
  "7-Color Open",
  "R-G-B Close",
  "R-G-B Open",
  "Y-C-P Close",
  "Y-C-P Open",
  "Red Close",
  "Red Open",
  "Green Close",
  "Green Open",
  "Blue Close",
  "Blue Open",
  "Yellow Close",
  "Yellow Open",
  "Cyan Close",
  "Cyan Open",
  "Purple Close",
  "Purple Open",
  "White Close",
  "White Open",
  "7-Color Race",
  "7-Color Race Back",
  "R-G-B Race",
  "R-G-B Race Back",
  "Y-C-P Race",
  "Y-C-P Race Back",
  "7-Color Wave",
  "7-Color Wave Back",
  "R-G-B Wave",
  "R-G-B Wave Back",
  "Y-C-P Wave",
  "Y-C-P Wave Back",
  "Red Running",
  "Red Run Back",
  "Green Running",
  "Green Run Back",
  "Blue Running",
  "Blue Run Back",
  "Yellow Running",
  "Yellow Run Back",
  "Cyan Running",
  "Cyan Run Back",
  "Purple Running",
  "Purple Run Back",
  "White Running",
  "White Run Back",
  "7-Color Running",
  "7-Color Run Back",
  "R-G-B Running",
  "R-G-B Run Back",
  "Y-C-P Running",
  "Y-C-P Run Back",
  "B-P-C-Y Running",
  "B-P-C-Y Run Back",
  "B-G-C-Y Running",
  "B-G-C-Y Run Back",
  "Red-Dot in White Running",
  "Red-Dot in White Run Back",
  "Green-Dot in Red Running",
  "Green-Dot in Red Run Back",
  "Blue-Dot in Green Running",
  "Blue-Dot in Green Run Back",
  "Yellow-Dot in Blue Running",
  "Yellow-Dot in Blue Run Back",
  "Cyan-Dot in Yellow Running",
  "Cyan-Dot in Yellow Run Back",
  "Purple-Dot in Cyan Running",
  "Purple-Dot in Cyan Run Back",
  "White-Dot in Purple Running",
  "White-Dot in Purple Run Back",
  "White-Dot in Red Running",
  "White-Dot in Red Run Back",
  "7-Color in Red Running",
  "7-Color in Red Run Back",
  "7-Color in Green Running",
  "7-Color in Green Run Back",
  "7-Color in Blue Running",
  "7-Color in Blue Run Back",
  "7-Color in Yellow Running",
  "7-Color in Yellow Run Back",
  "7-Color in Cyan Running",
  "7-Color in Cyan Run Back",
  "7-Color in Purple Running",
  "7-Color in Purple Run Back",
  "7-Color in White Running",
  "7-Color in White Run Back",
  "W-R-W Flow",
  "W-R-W Flow Back",
  "W-G-W Flow",
  "W-G-W Flow Back",
  "W-B-W Flow",
  "W-B-W Flow Back",
  "W-Y-W Flow",
  "W-Y-W Flow Back",
  "W-C-W Flow",
  "W-C-W Flow Back",
  "W-P-W Flow",
  "W-P-W Flow Back",
  "R-W-R Flow",
  "R-W-R Flow Back",
  "G-W-G Flow",
  "G-W-G Flow Back",
  "B-W-B Flow",
  "B-W-B Flow Back",
  "Y-W-Y Flow",
  "Y-W-Y Flow Back",
  "C-W-C Flow",
  "C-W-C Flow Back",
  "P-W-P Flow",
  "P-W-P Flow Back",
  "Green-Dot in Blue Running",
  "Green-Dot in Blue Run Back",
  "Green-Dot in Red Running",
  "Green-Dot in Red Run Back",
  "Red-Dot in Blue Running",
  "Red-Dot in Blue Run Back",
  "Cyan-Dot in Yellow Running",
  "Cyan-Dot in Yellow Run Back",
  "Yellow-Dot in Purple Running",
  "Yellow-Dot in Purple Run Back",
  "White-Dot in Yellow Running",
  "White-Dot in Yellow Run Back",
  "Yellow-Dot in White Running",
  "Yellow-Dot in White Run Back",
  "7-Color Flush",
  "7-Color Flush Back",
  "R-G-B Flush",
  "R-G-B Flush Back",
  "Y-C-P Flush",
  "Y-C-P Flush Back",
  "7-Color Flush Close",
  "7-Color Flush Open",
  "R-G-B Flush Close",
  "R-G-B Flush Open",
  "Y-C-P Flush Close",
  "Y-C-P Flush Open",
  "7-Color Jump",
  "R-G-B Jump",
  "Y-C-P Jump",
  "7-Color Strobe",
  "R-G-B Strobe",
  "Y-C-P Strobe",
  "7-Color Gradual",
  "R-Y Gradual",
  "R-P Gradual",
  "G-C Gradual",
  "G-Y Gradual",
  "B-P Gradual",
  "Red Marquee",
  "Green Marquee",
  "Blue Marquee",
  "Yellow Marquee",
  "Cyan Marquee",
  "Purple Marquee",
  "White Marquee",
  "7-Color Energy",
};
constexpr unsigned EFFECT_COUNT = sizeof(EFFECT_NAMES) / sizeof(EFFECT_NAMES[0]);

enum class Family : uint8_t { None, Open, Tail, Trans, Marquee, Run, Race, Wave, Flush, Flow, Dot, In };

// How a WLED effect uses its colors
constexpr uint8_t Plain      = 0;
constexpr uint8_t Rainbow    = 1; // shows a rainbow with the default palette
constexpr uint8_t NoPalette  = 2; // ignores the palette
constexpr uint8_t Swapped    = 4; // the first color is the background
constexpr uint8_t ThreeSlots = 8; // shows all three colors side by side

struct Replacement {
  uint8_t mode; // WLED effect ID
  Family family;
  uint8_t flags;
};

// Sorted by effect ID. Effects that are not listed are sent as one color for the whole string.
static const Replacement REPLACEMENTS[] = {
  {  3, Family::Open, Plain}, // Wipe
  {  4, Family::Open, Rainbow}, // Wipe Random
  {  6, Family::Open, Plain}, // Sweep
  {  9, Family::Trans, Rainbow}, // Rainbow
  { 10, Family::Tail, Plain}, // Scan
  { 11, Family::Tail, Plain}, // Scan Dual
  { 13, Family::Marquee, Plain}, // Theater
  { 14, Family::Run, Rainbow | NoPalette}, // Theater Rainbow
  { 15, Family::Run, Plain}, // Running
  { 16, Family::Run, Plain}, // Saw
  { 28, Family::Dot, Plain}, // Chase
  { 29, Family::In, Rainbow}, // Chase Random
  { 30, Family::In, Rainbow}, // Chase Rainbow
  { 31, Family::Dot, Swapped}, // Chase Flash
  { 32, Family::In, Rainbow}, // Chase Flash Rnd
  { 33, Family::In, Rainbow}, // Rainbow Runner
  { 34, Family::Run, ThreeSlots}, // Colorful
  { 36, Family::Open, Rainbow}, // Sweep Random
  { 37, Family::Flow, Plain}, // Chase 2
  { 39, Family::Race, Rainbow}, // Stream
  { 40, Family::Tail, Plain}, // Scanner
  { 41, Family::Tail, Plain}, // Lighthouse
  { 47, Family::Open, Plain}, // Loading
  { 52, Family::Run, Plain}, // Running Dual
  { 54, Family::Run, ThreeSlots}, // Chase 3
  { 55, Family::Open, ThreeSlots}, // Tri Wipe
  { 59, Family::Tail, Plain}, // Multi Comet
  { 60, Family::Tail, Plain}, // Scanner Dual
  { 61, Family::Race, Rainbow | NoPalette}, // Stream 2
  { 62, Family::Wave, ThreeSlots}, // Oscillate
  { 63, Family::Wave, Rainbow | NoPalette}, // Pride 2015
  { 64, Family::Tail, Rainbow}, // Juggle
  { 67, Family::Wave, Plain}, // Colorwaves
  { 76, Family::Tail, Plain}, // Meteor
  { 78, Family::Flow, Plain}, // Railway
  { 92, Family::Tail, Plain}, // Sinelon
  { 93, Family::Tail, Plain}, // Sinelon Dual
  { 94, Family::Tail, Rainbow}, // Sinelon Rainbow
  {105, Family::Wave, Plain}, // Phased
  {108, Family::Wave, Plain}, // Sine
  {110, Family::Flush, Rainbow}, // Flow
  {111, Family::Tail, Plain}, // Chunchun
  {179, Family::Race, Plain}, // Flow Stripe
  {184, Family::Wave, Plain}, // Wavesins
  {210, Family::Run, Plain}, // PS Chase
};

// Effects that fill the string with a moving palette. Averaging one gives a dull gray, so the
// color of the middle LED is sent instead.
static const uint8_t MIDDLE_LED_MODES[] = {
  38, // Aurora
  46, // Gradient
  65, // Palette
  68, // Bpm
  69, // Fill Noise
  70, // Noise 1
  71, // Noise 2
  72, // Noise 3
  73, // Noise 4
  75, // Lake
  97, // Plasma
  101, // Pacifica
  107, // Noise Pal
  109, // Phased Noise
  113, // Washing Machine
  115, // Blends
  117, // Dynamic Smooth
  218, // Color Clouds
};

} // namespace Elk
