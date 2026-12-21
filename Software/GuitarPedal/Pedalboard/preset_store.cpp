#include "preset_store.h"
#include "effect_menu.h"
#include "daisy_seed.h"
#include <stdio.h>
#include <string.h>

namespace bkshepherd {
namespace preset_store {
namespace {

constexpr uint32_t kMagic = 0x50525354; // "PRST"
constexpr uint32_t kFormat = 1;         // bump when Preset changes; keep reading older formats
constexpr uint32_t kBase = 0x7C0000;    // last 256 KB of the 8 MB chip (pictures end at 0x7B0000)
constexpr uint32_t kSector = 4096;
static_assert(sizeof(Preset) <= kSector, "a preset must fit in one sector");
static_assert(kBase + kMaxPresets * kSector <= 0x800000, "presets must fit in the chip");

daisy::QSPIHandle *s_flash = nullptr;
Preset s_buffer; // what gets written (not on the stack: it is ~450 bytes)

const Preset *At(int index) {
    if (s_flash == nullptr || index < 0 || index >= kMaxPresets) {
        return nullptr;
    }
    const Preset *p = (const Preset *)s_flash->GetData(kBase + (uint32_t)index * kSector);
    return p->magic == kMagic && p->format >= 1 && p->format <= kFormat ? p : nullptr;
}

// Put s_buffer in preset slot `index`.
void Write(int index) {
    const uint32_t address = kBase + (uint32_t)index * kSector;
    s_flash->Erase(address, address + kSector);
    s_flash->Write(address, sizeof(s_buffer), (uint8_t *)&s_buffer);
    SCB_InvalidateDCache_by_Addr((uint32_t *)s_flash->GetData(address), kSector);
}

} // namespace

void Init(daisy::QSPIHandle *flash) { s_flash = flash; }

int Count() {
    int n = 0;
    while (n < kMaxPresets && At(n) != nullptr) {
        n++;
    }
    return n;
}

const Preset *Get(int index) { return index < Count() ? At(index) : nullptr; }

int Save(int index, const SlotBoard &board, const char *name) {
    const int count = Count();
    if (s_flash == nullptr || index < 0 || index > count || index >= kMaxPresets) {
        return -1;
    }
    memset(&s_buffer, 0, sizeof(s_buffer));
    s_buffer.magic = kMagic;
    s_buffer.format = kFormat;
    snprintf(s_buffer.name, sizeof(s_buffer.name), "%s", name);
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        BaseEffectModule *effect = board.GetEffectAt(i);
        if (effect == nullptr) {
            continue;
        }
        snprintf(s_buffer.effect[i], sizeof(s_buffer.effect[i]), "%s", effect->GetName());
        if (board.IsEnabled(i)) {
            s_buffer.enabledMask |= 1 << i;
        }
        const int params = effect->GetParameterCount() < kMaxParams ? effect->GetParameterCount() : kMaxParams;
        s_buffer.paramCount[i] = (uint8_t)params;
        for (int k = 0; k < params; k++) {
            s_buffer.raw[i][k] = effect->GetParameterRaw(k);
        }
    }
    Write(index);
    return index;
}

bool Rename(int index, const char *name) {
    const Preset *old = Get(index);
    if (old == nullptr) {
        return false;
    }
    memcpy(&s_buffer, old, sizeof(s_buffer)); // copy out first: the erase wipes what `old` points at
    snprintf(s_buffer.name, sizeof(s_buffer.name), "%s", name);
    Write(index);
    return true;
}

void Lineup(const Preset &preset, BaseEffectModule *out[SlotBoard::kSlotCount]) {
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        out[i] = preset.effect[i][0] != 0 ? effect_menu::Find(preset.effect[i]) : nullptr;
    }
}

} // namespace preset_store
} // namespace bkshepherd
