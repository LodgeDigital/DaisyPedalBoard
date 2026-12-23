#include "settings_store.h"
#include "flash_list.h"

namespace bkshepherd {
namespace settings_store {
namespace {
// Between the set lists (which end at 0x7AC000) and the presets (from 0x7C0000).
FlashList<Settings, 0x7B0000, 1, 0x434F4E46 /* "CONF" */, 1> s_list;
Settings s_settings;
} // namespace

void Init(daisy::QSPIHandle *flash) {
    s_list.Init(flash);
    s_settings = s_list.Count() > 0 ? *s_list.Get(0) : Settings();
}

const Settings &Get() { return s_settings; }

void Save(const Settings &settings) {
    s_settings = settings;
    if (s_list.Count() > 0) {
        s_list.Replace(0, s_settings);
    } else {
        s_list.Add(s_settings);
    }
}

} // namespace settings_store
} // namespace bkshepherd
