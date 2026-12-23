#include "preset_store.h"
#include "effect_menu.h"
#include "flash_list.h"
#include <stdio.h>
#include <string.h>

namespace bkshepherd {
namespace preset_store {
namespace {

// The first 64 are in the last 256 KB of the 8 MB chip, the rest in 768 KB between the program and the
// pedal pictures (0x100000 to 0x1C0000). Raise the format when Preset changes, and keep reading older ones.
FlashList<Preset, 0x7C0000, kMaxPresets, 0x50525354 /* "PRST" */, 1, 64, 0x100000> s_list;
Preset s_buffer; // what gets written (not on the stack: it is ~450 bytes)

// Fill s_buffer from the board.
void Capture(const SlotBoard &board, const char *name) {
    memset(&s_buffer, 0, sizeof(s_buffer));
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
}

} // namespace

void Init(daisy::QSPIHandle *flash) {
    s_list.Init(flash);
    if (Startup() >= 0) {
        return;
    }
    for (int i = 0; i < Count(); i++) {
        if (strcmp(Get(i)->name, "STARTUP") == 0) { // what v0.14 called it
            Rename(i, kStartupName);
            return;
        }
    }
}

int Count() { return s_list.Count(); }
const Preset *Get(int index) { return s_list.Get(index); }
int IdOf(int index) { return s_list.IdOf(index); }
int IndexOf(int id) { return s_list.IndexOf(id); }

int Add(const SlotBoard &board, const char *name) {
    Capture(board, name);
    return s_list.Add(s_buffer);
}

bool Replace(int index, const SlotBoard &board) {
    const Preset *old = Get(index);
    if (old == nullptr) {
        return false;
    }
    char name[sizeof(old->name)];
    snprintf(name, sizeof(name), "%s", old->name);
    Capture(board, name);
    return s_list.Replace(index, s_buffer);
}

bool Rename(int index, const char *name) {
    const Preset *old = Get(index);
    if (old == nullptr) {
        return false;
    }
    memcpy(&s_buffer, old, sizeof(s_buffer));
    snprintf(s_buffer.name, sizeof(s_buffer.name), "%s", name);
    return s_list.Replace(index, s_buffer);
}

bool IsStartupName(const char *name) { return strcmp(name, kStartupName) == 0; }

int Startup() {
    for (int i = 0; i < Count(); i++) {
        if (IsStartupName(Get(i)->name)) {
            return i;
        }
    }
    return -1;
}

bool Delete(int index) { return s_list.Delete(index); }

void Lineup(const Preset &preset, BaseEffectModule *out[SlotBoard::kSlotCount]) {
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        out[i] = preset.effect[i][0] != 0 ? effect_menu::Find(preset.effect[i]) : nullptr;
    }
}

} // namespace preset_store
} // namespace bkshepherd
