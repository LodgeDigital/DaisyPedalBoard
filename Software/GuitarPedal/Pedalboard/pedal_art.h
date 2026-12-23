#pragma once
#include <stdint.h>

// Shaded compact-pedal pictures, drawn on the Seed itself (no picture files to store or flash).
// This is the C++ port of tools/make_pedal_art.py, the approved look (2026-12-21): every part is a
// height map with a surface colour and shine, lit from the top left, with ambient occlusion and
// cast shadows. Plain C++ with no Daisy code, so it also builds and runs on a PC for checking
// (tests/pedal_art_preview.cpp).
//
// The picture has everything except what changes while playing: knob pointers and the LED light
// are drawn live on top (knob caps and the LED lens are left plain). Lettering (name, knob labels,
// slot number) is added by the caller.
namespace pedal_art {

constexpr int kW = 236; // card size, as in pedal_view.cpp
constexpr int kH = 297;
constexpr int kKnobY = 62;    // knob centres, from the card's top
constexpr int kKnobR = 22;    // knob skirt radius
constexpr int kKnobCapR = 16; // domed cap (where the pointer goes)
constexpr int kLedX = kW / 2, kLedY = 20, kLedLensR = 8;

constexpr int kExpandX = kW - 26, kExpandY = 20, kExpandR = 11; // the button that opens the page of all the knobs

/** Working memory Render() needs, in floats. Put it in SDRAM on the Seed (about 10 MB). */
constexpr int kSuper = 2; // drawn 2x larger and scaled down for smooth edges
constexpr int kScratchFloats = (kW * kSuper) * (kH * kSuper) * 9;

/** x position of knob k (0..count-1) on a card with `count` knobs (1..4). */
int KnobX(int k, int count);

/** Draw a pedal body in colour (r, g, b) with `knobs` knobs (0..4) into out (kW x kH RGB565,
    row by row), with the expand button if `expand`. scratch must hold kScratchFloats floats. Takes a few hundred ms on the Seed. */
void Render(uint8_t r, uint8_t g, uint8_t b, int knobs, bool expand, uint16_t *out, float *scratch);

/** Letter a pedal's name on its plate (white, anti-aliased). False if there is no lettering for it. */
bool DrawName(uint16_t *card, const char *effectName);

/** Letter a knob label centred at (cx, cy) on the card in colour ink (RGB565). False if unknown. */
bool DrawLabel(uint16_t *card, const char *label, int cx, int cy, uint16_t ink);

constexpr int kLabelY = 99; // knob labels' centre line

/** Colours for a pedal by name. False if the effect has no artwork. */
bool BodyFor(const char *effectName, uint8_t *r, uint8_t *g, uint8_t *b, bool *darkText);

/** Picture of a whole pedal: body, name and knob labels (labels[k] for each knob, already shortened), and
    the expand button if it has more knobs than fit. False if the effect has no artwork. */
bool Card(const char *effectName, int knobs, const char *const *labels, bool expand, uint16_t *out, float *scratch);

} // namespace pedal_art
