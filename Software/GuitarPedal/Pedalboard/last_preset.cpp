#include "last_preset.h"
#include "daisy_seed.h"

namespace bkshepherd {
namespace last_preset {
namespace {

constexpr uint32_t kBase = 0x7B1000, kSector = 4096; // after the settings (0x7B0000), before the presets (0x7C0000)
constexpr int kEntries = kSector / sizeof(uint32_t);
constexpr uint32_t kMark = 0x4C505200, kErased = 0xFFFFFFFF; // "LPR", then the id in the last byte

daisy::QSPIHandle *s_flash = nullptr;
int s_next = 0; // the first entry not written yet
int s_id = -1;

} // namespace

void Init(daisy::QSPIHandle *flash) {
    s_flash = flash;
    s_id = -1;
    const uint32_t *entries = (const uint32_t *)flash->GetData(kBase);
    for (s_next = 0; s_next < kEntries && entries[s_next] != kErased; s_next++) {
        if ((entries[s_next] & 0xFFFFFF00) == kMark) { // anything else was cut short by the power going
            s_id = (int)(entries[s_next] & 0xFF);
        }
    }
}

int Id() { return s_id; }

void Remember(int id) {
    if (s_flash == nullptr || id < 0 || id > 0xFF || id == s_id) {
        return;
    }
    if (s_next >= kEntries) {
        s_flash->Erase(kBase, kBase + kSector);
        s_next = 0;
    }
    uint32_t entry = kMark | (uint32_t)id;
    s_flash->Write(kBase + (uint32_t)s_next * sizeof(entry), sizeof(entry), (uint8_t *)&entry);
    SCB_InvalidateDCache_by_Addr((uint32_t *)s_flash->GetData(kBase), kSector);
    s_next++;
    s_id = id;
}

} // namespace last_preset
} // namespace bkshepherd
