#pragma once
#include "../Effect-Modules/base_effect_module.h"

namespace bkshepherd {

// Every effect the pedal can put in a slot, one instance each, in reel order (grouped by type).
// Several modules use fixed buffers and can only exist once, which one instance each respects.
// The list is the one chosen on 2026-12-21 (see PROJECT_NOTES.md "Decisions").
namespace effect_menu {

/** Create and Init() every effect. Call once before audio starts. */
void Init(float sampleRate);

/** Number of entries, not counting "Empty". */
int Count();

/** Entry i (0..Count()-1). */
BaseEffectModule *Get(int index);

/** Group name of entry i ("Drive", "Modulation", ...). */
const char *Group(int index);

/** Index of an effect in the menu, or -1 (also -1 for nullptr = Empty). */
int IndexOf(const BaseEffectModule *effect);

/** Effect with this name (as GetName() returns it), or nullptr. */
BaseEffectModule *Find(const char *name);

/** Effects too heavy to run alongside others (registered with SlotBoard::SetStandalone). */
bool IsStandalone(const BaseEffectModule *effect);

/** True for the echoes and the reverb, which should die away naturally when switched off. */
bool RingsOut(const BaseEffectModule *effect);

/** True for the wah: its page of knobs also has the button that sets the foot pedal up. */
bool UsesFootPedal(const BaseEffectModule *effect);

} // namespace effect_menu
} // namespace bkshepherd
