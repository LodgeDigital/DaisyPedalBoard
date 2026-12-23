#pragma once
#include "slot_board.h"
#include <stdint.h>

namespace daisy {
class QSPIHandle;
}

namespace bkshepherd {

// Presets: up to five pedals in order, their on/off states and every knob value, with a name.
// Kept in their own area of the Seed's flash chip (one 4 KB sector each), apart
// from the program and the pedal pictures, so reflashing the firmware leaves them alone. Each
// starts with a format number so newer firmware can still read older presets. Main loop only.
namespace preset_store {

constexpr int kMaxPresets = 256;
constexpr int kNameLength = 20; // letters
constexpr int kMaxParams = 16;  // knob values kept per pedal (Delay has 12)

struct Preset {
    uint32_t magic, format; // filled in when it is saved
    char name[kNameLength + 4];
    char effect[SlotBoard::kSlotCount][16]; // effect names (GetName()), "" = empty
    uint8_t enabledMask;                    // bit i = position i on
    uint8_t paramCount[SlotBoard::kSlotCount];
    uint32_t raw[SlotBoard::kSlotCount][kMaxParams]; // GetParameterRaw values
};

/** Where presets are kept. Call once at start-up. */
void Init(daisy::QSPIHandle *flash);

/** Number of saved presets. */
int Count();

/** Saved preset i (0..Count()-1, in the order they sit in flash), or nullptr. */
const Preset *Get(int index);

/** A number that stays with preset i for good (its place in the list can change), or -1. */
int IdOf(int index);
/** Where the preset with this id is in the list, or -1 if it is gone. */
int IndexOf(int id);

/** Save the board as a new preset. Returns its index, or -1 if all kMaxPresets are used. */
int Add(const SlotBoard &board, const char *name);

/** Save the board over preset `index`, keeping its name. False if there is no such preset. */
bool Replace(int index, const SlotBoard &board);

/** Give preset `index` a new name, keeping everything else. False if there is no such preset. */
bool Rename(int index, const char *name);

/** Remove preset `index`; the ones after it move up a number. False if there is no such preset. */
bool Delete(int index);

/** The preset that is on the board when the pedal is switched on. It is always there: made at the first start, and it
    can be replaced but not renamed or deleted. Known by its name. */
constexpr const char *kStartupName = "STANDARD";
bool IsStartupName(const char *name);
/** Its index, or -1 if it isn't there yet. */
int Startup();

/** The pedals of a preset (nullptr where a slot is empty or the effect no longer exists). */
void Lineup(const Preset &preset, BaseEffectModule *out[SlotBoard::kSlotCount]);

} // namespace preset_store
} // namespace bkshepherd
