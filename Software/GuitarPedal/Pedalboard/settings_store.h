#pragma once
#include <stdint.h>

namespace daisy {
class QSPIHandle;
}

namespace bkshepherd {

/** Settings of the pedal itself, not of a preset. Kept in their own sector of the flash chip, like the presets, so
    they outlast new firmware. Main loop only. */
namespace settings_store {

struct Settings {
    uint32_t magic, format;           // filled in when it is saved
    float footHeel = 0, footToe = 0;  // foot pedal readings at each end; the same = not set up
};

/** Call once at start-up. */
void Init(daisy::QSPIHandle *flash);
const Settings &Get();
void Save(const Settings &settings);

} // namespace settings_store
} // namespace bkshepherd
