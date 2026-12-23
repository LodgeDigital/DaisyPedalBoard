#pragma once
#include <stdint.h>

namespace daisy {
class QSPIHandle;
}

namespace bkshepherd {

/** Remembers which preset was used last, through a power-off. The pedal gets no warning before the power goes, so each
    change is written down at once: one small entry after another in its own sector of the flash chip, which is
    only erased when it is full (every 1024 changes), as erasing is slow and wears the chip. Main loop only. */
namespace last_preset {

/** Call once at start-up. */
void Init(daisy::QSPIHandle *flash);
/** The preset's lasting id (preset_store::IdOf), or -1 if none has been used yet. It may have been deleted since. */
int Id();
/** Does nothing if it is the same as before. */
void Remember(int id);

} // namespace last_preset
} // namespace bkshepherd
