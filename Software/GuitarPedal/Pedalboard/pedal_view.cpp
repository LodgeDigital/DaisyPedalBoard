#include "pedal_view.h"
#include "screen.h"
#include <stdio.h>
#include <string.h>

namespace bkshepherd {

namespace {

constexpr uint16_t Rgb(int r, int g, int b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }

struct Look {
    const char *name;
    uint16_t color;
    bool darkText; // black text reads better on this colour
};

// Classic compact-pedal colours (our own choice, no brand names on screen).
const Look kLooks[] = {
    {"Comp", Rgb(70, 170, 230), true},       {"Overdrive", Rgb(240, 200, 0), true},
    {"Chorus", Rgb(23, 142, 148), false},    {"Delay", Rgb(225, 225, 225), true},
    {"Reverb", Rgb(73, 187, 91), true},      {"Boost", Rgb(235, 36, 41), false},
    {"Metal", Rgb(110, 110, 110), false},    {"Phaser", Rgb(239, 101, 29), true},
    {"Flanger", Rgb(150, 90, 200), false},
};
const Look kDefaultLook = {"", Rgb(160, 160, 160), true};

const Look &LookFor(BaseEffectModule *effect) {
    if (effect != nullptr) {
        const char *name = effect->GetName();
        for (const Look &look : kLooks) {
            if (strcmp(look.name, name) == 0) {
                return look;
            }
        }
    }
    return kDefaultLook;
}

uint16_t Dim(uint16_t c) { // about a third as bright
    int r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
    return (uint16_t)(((r / 3) << 11) | ((g / 3) << 5) | (b / 3));
}

// Layout (landscape pixels)
constexpr int kMargin = 16;
constexpr int kGap = 16;
constexpr int kSlotW = (screen::kWidth - 2 * kMargin - 4 * kGap) / 5; // 236
constexpr int kTop = 76;
constexpr int kBottom = 372;
constexpr int kStripH = 56;

int SlotX(int position) { return kMargin + position * (kSlotW + kGap); }

} // namespace

void PedalView::DrawSlot(int position, BaseEffectModule *effect, bool enabled, bool selected) {
    const int x0 = SlotX(position), x1 = x0 + kSlotW - 1, cx = (x0 + x1) / 2;
    const Look &look = LookFor(effect);

    // Selection outline sits in the gap around the box.
    screen::Frame(x0 - 6, kTop - 6, x1 + 6, kBottom + 6, 4, selected ? screen::kWhite : screen::kBlack);

    const uint16_t body = enabled ? look.color : Dim(look.color);
    const uint16_t ink = enabled ? (look.darkText ? screen::kBlack : screen::kWhite) : screen::kGrey;
    screen::Fill(x0, kTop, x1, kBottom, body);

    // Number strip along the top, always in the pedal's colour.
    screen::Fill(x0, kTop, x1, kTop + kStripH - 1, look.color);
    char num[2] = {(char)('1' + position), 0};
    screen::TextCentered(cx, kTop + 8, num, 2, look.darkText ? screen::kBlack : screen::kWhite);

    // Effect name, upper case, shrunk if it would not fit.
    char name[24] = "EMPTY";
    if (effect != nullptr) {
        snprintf(name, sizeof(name), "%s", effect->GetName());
        for (char *p = name; *p; p++) {
            if (*p >= 'a' && *p <= 'z') {
                *p -= 32;
            }
        }
    }
    const int scale = screen::TextWidth(name, 2) <= kSlotW - 12 ? 2 : 1;
    screen::TextCentered(cx, scale == 2 ? 170 : 180, name, scale, ink);

    screen::TextCentered(cx, 270, enabled ? "ON" : "OFF", 2, ink);
}

int PedalView::SlotAt(int x, int y) {
    if (y < kTop - 6 || y > kBottom + 6) {
        return -1;
    }
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        // Count half of each gap as part of the box, so a finger near the edge still lands.
        if (x >= SlotX(i) - kGap / 2 && x < SlotX(i) + kSlotW + kGap / 2) {
            return i;
        }
    }
    return -1;
}

void PedalView::DrawCpu(float cpuAvg) {
    // Whole percent only, and only when it changes: every redraw is a burst of SPI traffic,
    // which the breadboard wiring couples into the audio as a faint tick.
    const int percent = (int)(cpuAvg * 100.0f + 0.5f);
    if (percent == m_cpuShown) {
        return;
    }
    m_cpuShown = percent;
    char text[16];
    snprintf(text, sizeof(text), "CPU %d%%", percent);
    const int x1 = screen::kWidth - kMargin;
    screen::Fill(x1 - 8 * 12, 18, x1, 18 + 20 - 1, screen::kBlack);
    screen::Text(x1 - screen::TextWidth(text, 1), 18, text, 1, screen::kGrey);
}

void PedalView::DrawAll(SlotBoard &board, int selected, float cpuAvg) {
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    screen::Text(kMargin, 8, "MULTI BORKER 5000", 2, screen::kWhite);
    m_cpuShown = -1;
    DrawCpu(cpuAvg);
    for (Drawn &d : m_drawn) {
        d.valid = false;
    }
    Update(board, selected);
}

void PedalView::Update(SlotBoard &board, int selected) {
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        BaseEffectModule *effect = board.GetEffectAt(i);
        const bool enabled = board.IsEnabled(i);
        const bool isSelected = (i == selected);
        Drawn &d = m_drawn[i];
        if (d.valid && d.effect == effect && d.enabled == enabled && d.selected == isSelected) {
            continue;
        }
        DrawSlot(i, effect, enabled, isSelected);
        d.effect = effect;
        d.enabled = enabled;
        d.selected = isSelected;
        d.valid = true;
    }
}

} // namespace bkshepherd
