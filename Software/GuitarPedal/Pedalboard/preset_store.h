#pragma once
#include "slot_board.h"
#include <stdint.h>

namespace daisy {
class QSPIHandle;
}

namespace bkshepherd {

// Presets: up to five pedals in order, their on/off states and every knob value, with a name.
// Kept in their own area of the Seed's flash chip (the last 256 KB, one 4 KB sector each), apart
// from the program and the pedal pictures, so reflashing the firmware leaves them alone. Each
// starts with a format number so newer firmware can still read older presets. Main loop only.
namespace preset_store {

constexpr int kMaxPresets = 64;
constexpr int kNameLength = 20; // letters
constexpr int kMaxParams = 16;  // knob values kept per pedal (Delay has 12)

struct Preset {
    uint32_t magic;  // kMagic when the sector holds a preset
    uint32_t format; // kFormat it was saved with
    char name[kNameLength + 4];
    char effect[SlotBoard::kSlotCount][16]; // effect names (GetName()), "" = empty
    uint8_t enabledMask;                    // bit i = position i on
    uint8_t paramCount[SlotBoard::kSlotCount];
    uint32_t raw[SlotBoard::kSlotCount][kMaxParams]; // GetParameterRaw values
};

/** Where presets are kept. Call once at start-up. */
void Init(daisy::QSPIHandle *flash);

/** Number of saved presets (they are kept in a row, 0..Count()-1). */
int Count();

/** Saved preset i, or nullptr. */
const Preset *Get(int index);

/** Save the board as preset `index` (Count() adds a new one). Returns the index, or -1 if full. */
int Save(int index, const SlotBoard &board, const char *name);

/** Give preset `index` a new name, keeping everything else. False if there is no such preset. */
bool Rename(int index, const char *name);

/** The pedals of a preset (nullptr where a slot is empty or the effect no longer exists). */
void Lineup(const Preset &preset, BaseEffectModule *out[SlotBoard::kSlotCount]);

} // namespace preset_store
} // namespace bkshepherd
