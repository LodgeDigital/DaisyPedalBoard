#include "pedal_view.h"
#include "screen.h"
#include "effect_menu.h"
#include "pedal_art.h"
#include "preset_store.h"
#include "set_store.h"
#include "daisy_seed.h"
#include <math.h>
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
    {"Flanger", Rgb(150, 90, 200), false},   {"Distortion", Rgb(255, 140, 0), true},
    {"Crusher", Rgb(200, 60, 160), false},   {"Noise Gate", Rgb(70, 70, 90), false},
    {"GraphicEQ", Rgb(210, 210, 210), true}, {"ParaEQ", Rgb(180, 180, 200), true},
    {"IR", Rgb(120, 80, 40), false},         {"Tremolo", Rgb(60, 90, 200), false},
    {"Harm Trem", Rgb(90, 120, 220), false}, {"AutoPan", Rgb(225, 89, 174), false},
    {"Chopper", Rgb(200, 200, 60), true},    {"Multi Delay", Rgb(200, 200, 255), true},
    {"Tape Delay", Rgb(150, 110, 70), false}, {"Dual Echo", Rgb(100, 200, 220), true},
    {"GranDelay", Rgb(130, 100, 200), false}, {"SpctDelay", Rgb(0, 160, 200), false},
    {"CloudSeed", Rgb(180, 220, 255), true}, {"Pitch", Rgb(60, 60, 180), false},
    {"PolyOctave", Rgb(120, 0, 160), false}, {"SciFi", Rgb(0, 200, 150), true},
    {"Looper", Rgb(255, 90, 90), true},      {"Tuner", Rgb(80, 80, 80), false},
    {"Metronome", Rgb(200, 160, 90), true},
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


constexpr uint16_t kLedOn = Rgb(255, 30, 20);
constexpr uint16_t kLedGlow = Rgb(255, 140, 120);
constexpr uint16_t kLedHot = Rgb(255, 235, 225);
constexpr uint16_t kLedOff = Rgb(80, 0, 0);
constexpr uint16_t kKnobBlack = Rgb(20, 20, 20);
constexpr uint16_t kKnobRim = Rgb(70, 70, 70);
constexpr uint16_t kPlate = Rgb(150, 150, 150);
constexpr uint16_t kPlateGroove = Rgb(95, 95, 95);
constexpr uint16_t kPanel = Rgb(35, 35, 35);
constexpr uint16_t kButton = Rgb(70, 70, 70);
constexpr uint16_t kGreyedName = Rgb(85, 85, 85); // picker: a pedal already in another slot

// Card layout (landscape pixels)
constexpr int kMargin = 16;
constexpr int kGap = 16;
constexpr int kSlotW = (screen::kWidth - 2 * kMargin - 4 * kGap) / 5; // 236
constexpr int kTop = 76;
constexpr int kBottom = 372;
constexpr int kLedY = 96;
constexpr int kKnobY = 138;
constexpr int kKnobR = 22;
constexpr int kKnobSpacing = 58;
constexpr int kLabelY = 166;
constexpr int kBandTop = 194;
constexpr int kBandBottom = 246;
constexpr int kPlateTop = 258;
constexpr int kPlateBottom = 362;

// Slider bar (over the title row)
constexpr int kBarBottom = 62;
constexpr int kChangeY0 = 10, kChangeY1 = 56; // CHOOSE PEDALS button in the top bar
constexpr int kChooseX0 = 1010, kChooseX1 = 1264;
constexpr int kPresetsX0 = 770, kPresetsX1 = 990; // PRESETS button in the top bar
constexpr int kSetInfoX = 512; // set list and song number, between the name and the buttons
constexpr int kMinusX0 = 360, kMinusX1 = 420;
constexpr int kTrackX0 = 440, kTrackX1 = 980;
constexpr int kPlusX0 = 1000, kPlusX1 = 1060;
constexpr int kValueCx = 1116;
constexpr int kDoneX0 = 1172, kDoneX1 = 1268;

int SlotX(int position) { return kMargin + position * (kSlotW + kGap); }

int KnobCount(BaseEffectModule *effect) {
    if (effect == nullptr) {
        return 0;
    }
    const int n = effect->GetParameterCount();
    return n < PedalView::kKnobsPerCard ? n : PedalView::kKnobsPerCard;
}

int KnobX(int position, int knob, int count) {
    const int cx = SlotX(position) + kSlotW / 2;
    return cx + (int)((knob - (count - 1) * 0.5f) * kKnobSpacing);
}

void Upper(char *dst, size_t size, const char *src) {
    snprintf(dst, size, "%s", src);
    for (char *p = dst; *p; p++) {
        if (*p >= 'a' && *p <= 'z') {
            *p -= 32;
        }
    }
}

// Short knob label, at most 6 characters, so it fits under a knob in the label font (9 px wide,
// knobs 58 px apart).
void KnobLabel(char *dst, size_t size, const char *name) {
    static const char *const kShort[][2] = {
        {"Delay Time", "Time"},  {"D Feedback", "Fdbk"},   {"Delay Mix", "Mix"},    {"Delay Mode", "Mode"},
        {"Delay L ms", "Left"},  {"Delay R ms", "Right"},  {"Dist Type", "Type"},   {"Pitch Tracking", "Track"},
        {"Threshold", "Thresh"}, {"Atk [ms]", "Attack"},   {"Rel [ms]", "Rel"},     {"Hold [ms]", "Hold"},
        {"Low Freq", "Low Hz"},  {"Mid Freq", "Mid Hz"},   {"High Freq", "Hi Hz"},  {"Low Gain", "Low dB"},
        {"LFO Freq", "Rate"},    {"LFO Depth", "Depth"},   {"Feedback", "Fdbk"},    {"Osc Wave", "Shape"},
        {"Osc Freq", "Rate"},    {"Pattern", "Patt"},      {"Wet %", "Wet"},        {"Repeats", "Repeat"},
        {"Size(ms)", "Size"},    {"Semitone", "Semi"},     {"Crossfade", "XFade"},  {"Direction", "Dir"},
    };
    for (const auto &pair : kShort) {
        if (strcmp(name, pair[0]) == 0) {
            name = pair[1];
            break;
        }
    }
    snprintf(dst, size < 7 ? size : 7, "%s", name);
}

float Clamp01(float v);

// ---- Pedal pictures (pedal_art) ----
// Each effect's picture is drawn once on the Seed, sent to the screen controller's spare memory
// and kept there: five pictures side by side per page, pages 5..9. Showing a pedal is then an
// on-chip copy. Only knob pointers, the lit LED and the slot number are drawn live on top.
constexpr int kArtFirstPage = 5;
constexpr int kArtPerPage = 5;
constexpr int kArtPitch = 240;  // picture spacing across a page
constexpr int kArtMax = kArtPerPage * 5;
constexpr uint16_t kPointer = Rgb(245, 245, 245);
constexpr uint16_t kSlotNumber = Rgb(30, 30, 34);
static uint16_t DSY_SDRAM_BSS s_artPixels[pedal_art::kW * pedal_art::kH];
static float DSY_SDRAM_BSS s_artScratch[pedal_art::kScratchFloats];
static bool s_artReady[kArtMax];
static bool s_artMissing[kArtMax]; // no artwork for this effect: drawn the old flat way
static uint32_t s_artDrawMs = 0, s_artSendMs = 0;

// Finished pictures are also saved in the Seed's 8 MB flash chip, so each one is only ever drawn
// once (after a firmware update that changes the artwork, they are drawn again). The program
// itself sits at the start of that chip (from 256 KB, about 0.4 MB); pictures use 4 MB..7.7 MB.
// Each picture has a slot of 36 x 4 KB sectors: the pixels, then an 8-byte tag saying what it is.
constexpr uint32_t kArtVersion = 2;               // bump when pedal_art's look changes
constexpr uint32_t kFlashArtBase = 0x400000;      // offset into the flash chip
constexpr uint32_t kFlashArtSlot = 36 * 4096;     // bytes per picture slot
constexpr uint32_t kArtBytes = pedal_art::kW * pedal_art::kH * 2;
constexpr uint32_t kArtMagic = 0x50454441;        // "PEDA"
static_assert(kArtBytes + 8 <= kFlashArtSlot, "picture slot too small");
static daisy::QSPIHandle *s_flash = nullptr;

// What the picture for an effect looks like, as a number: name, knob count, labels and version.
uint32_t ArtKey(const char *name, int count, const char *const *labels) {
    uint32_t h = 2166136261u ^ kArtVersion;
    auto mix = [&h](const char *t) {
        for (; *t; t++) {
            h = (h ^ (uint8_t)*t) * 16777619u;
        }
        h = (h ^ 0xFF) * 16777619u;
    };
    mix(name);
    for (int k = 0; k < count; k++) {
        mix(labels[k]);
    }
    return h ^ (uint32_t)count;
}

int ArtPage(int index) { return kArtFirstPage + index / kArtPerPage; }
int ArtX(int index) { return (index % kArtPerPage) * kArtPitch; }

// Menu index of an effect whose picture is on the screen controller, or -1.
int ArtSlot(BaseEffectModule *effect) {
    const int index = effect_menu::IndexOf(effect);
    return index >= 0 && index < kArtMax && s_artReady[index] ? index : -1;
}

// Draw and send one effect's picture if it isn't there yet (about a second; blocks the main loop
// but never the audio). Leaves the screen drawing on page 0.
bool EnsureArt(BaseEffectModule *effect) {
    const int index = effect_menu::IndexOf(effect);
    if (index < 0 || index >= kArtMax || s_artMissing[index]) {
        return false;
    }
    if (s_artReady[index]) {
        return true;
    }
    const int count = KnobCount(effect);
    char labels[PedalView::kKnobsPerCard][8];
    const char *labelPtrs[PedalView::kKnobsPerCard];
    for (int k = 0; k < count; k++) {
        KnobLabel(labels[k], sizeof(labels[k]), effect->GetParameterName(k));
        labelPtrs[k] = labels[k];
    }
    uint8_t r, g, b;
    bool dark;
    if (!pedal_art::BodyFor(effect->GetName(), &r, &g, &b, &dark)) {
        s_artMissing[index] = true;
        return false;
    }
    const uint32_t t0 = daisy::System::GetNow();
    const uint32_t key = ArtKey(effect->GetName(), count, labelPtrs);
    const uint32_t offset = kFlashArtBase + (uint32_t)index * kFlashArtSlot;
    const uint16_t *pixels = s_artPixels;
    const uint32_t *tag = s_flash != nullptr ? (const uint32_t *)s_flash->GetData(offset + kArtBytes) : nullptr;
    if (tag != nullptr && tag[0] == kArtMagic && tag[1] == key) {
        pixels = (const uint16_t *)s_flash->GetData(offset); // read straight from the flash chip
    } else {
        pedal_art::Card(effect->GetName(), count, labelPtrs, s_artPixels, s_artScratch);
        if (s_flash != nullptr) {
            // Save it for next time: erase the slot, write the pixels, then the tag (last, so a
            // power cut part way leaves no tag and the picture is simply drawn again).
            uint32_t newTag[2] = {kArtMagic, key};
            s_flash->Erase(offset, offset + kFlashArtSlot);
            s_flash->Write(offset, kArtBytes, (uint8_t *)s_artPixels);
            s_flash->Write(offset + kArtBytes, sizeof(newTag), (uint8_t *)newTag);
            SCB_InvalidateDCache_by_Addr((uint32_t *)s_flash->GetData(offset), kFlashArtSlot);
        }
    }
    const uint32_t t1 = daisy::System::GetNow();
    screen::DrawToPage(ArtPage(index));
    screen::WritePixels(ArtX(index), 0, pedal_art::kW, pedal_art::kH, pixels);
    screen::DrawToPage(0);
    s_artDrawMs = t1 - t0;
    s_artSendMs = daisy::System::GetNow() - t1;
    s_artReady[index] = true;
    return true;
}

// Pointer (a short white bar from near the centre to near the rim, 7 o'clock to 5 o'clock as on
// a real pot) and, for the knob being adjusted, a white ring. Drawn as small dots.
void DrawArtKnobTop(int x, int y, bool ring, float value) {
    const float angle = (-135.0f + 270.0f * Clamp01(value)) * 3.14159265f / 180.0f;
    const float sx = sinf(angle), sy = -cosf(angle);
    for (int t = 4; t <= 14; t += 2) {
        screen::FillCircle(x + (int)lroundf(sx * t), y + (int)lroundf(sy * t), 2, kPointer);
    }
    if (ring) {
        for (int i = 0; i < 48; i++) {
            const float a = i * (6.2831853f / 48);
            screen::FillCircle(x + (int)lroundf(sinf(a) * (pedal_art::kKnobR + 3)),
                               y + (int)lroundf(cosf(a) * (pedal_art::kKnobR + 3)), 2, screen::kWhite);
        }
    }
}

void ValueText(char *dst, size_t size, BaseEffectModule *effect, int param, float value) {
    switch (effect->GetParameterType(param)) {
    case ParameterValueType::Bool:
        snprintf(dst, size, "%s", value >= 0.5f ? "ON" : "OFF");
        break;
    case ParameterValueType::Binned: {
        const int count = effect->GetParameterBinCount(param);
        int bin = (int)(value * count + 1);
        if (bin > count) {
            bin = count;
        }
        if (bin < 1) {
            bin = 1;
        }
        const char **names = effect->GetParameterBinNames(param);
        if (names != nullptr && names[bin - 1] != nullptr) {
            snprintf(dst, size < 8 ? size : 8, "%s", names[bin - 1]);
        } else {
            snprintf(dst, size, "%d", bin);
        }
        break;
    }
    default: {
        const int tenths = (int)(value * 100.0f + 0.5f); // 0.0 .. 10.0, like a pedal's dial
        snprintf(dst, size, "%d.%d", tenths / 10, tenths % 10);
        break;
    }
    }
}

float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

} // namespace

float ParameterMagnitude(BaseEffectModule *effect, int param) {
    switch (effect->GetParameterType(param)) {
    case ParameterValueType::Bool:
        return effect->GetParameterAsBool(param) ? 1.0f : 0.0f;
    case ParameterValueType::Binned: {
        const int count = effect->GetParameterBinCount(param);
        return count > 0 ? (effect->GetParameterAsBinnedValue(param) - 0.5f) / count : 0.0f;
    }
    case ParameterValueType::Float: {
        const float v = effect->GetParameterAsFloat(param);
        const float min = (float)effect->GetParameterMin(param);
        const float max = (float)effect->GetParameterMax(param);
        if (max <= min) {
            return 0.0f;
        }
        switch (effect->GetParameterValueCurve(param)) {
        case ParameterValueCurve::Log:
        case ParameterValueCurve::InverseLog: {
            const float lo = log10f(min > 0.01f ? min : 0.01f);
            const float m = Clamp01((log10f(v > 0.0001f ? v : 0.0001f) - lo) / (log10f(max) - lo));
            return effect->GetParameterValueCurve(param) == ParameterValueCurve::Log ? m : 1.0f - m;
        }
        default:
            return Clamp01((v - min) / (max - min));
        }
    }
    default:
        return 0.0f;
    }
}

// ---------------------------------------------------------------- drawing

void PedalView::DrawTitle() {
    // The top bar: the name, and CHOOSE PEDALS, which opens the pedal picker.
    // (The CPU readout sits under the pedals.)
    screen::Fill(0, 0, screen::kWidth - 1, kBarBottom, screen::kBlack);
    // The preset last loaded, as big as fits, so it's easy to check from standing height
    // (Anthony 2026-12-21: no pedal name up here, the preset name instead).
    if (m_presetName[0] != 0) {
        char upper[sizeof(m_presetName)];
        Upper(upper, sizeof(upper), m_presetName);
        screen::Text(kMargin, 11, upper, 2, screen::kWhite, screen::kBlack);
    }
    if (const set_store::SetList *set = set_store::Get(set_store::Running())) {
        // Which song of which set list, beside it.
        char line[32];
        Upper(line, sizeof(line), set->name);
        screen::Text(kSetInfoX, 14, line, 1, screen::kGrey, screen::kBlack);
        snprintf(line, sizeof(line), "SONG %d OF %d", set_store::Song() + 1, set->count);
        screen::Text(kSetInfoX, 36, line, 1, screen::kGrey, screen::kBlack);
    }
    screen::Fill(kPresetsX0, kChangeY0, kPresetsX1, kChangeY1, kButton);
    screen::TextCentered((kPresetsX0 + kPresetsX1) / 2, kChangeY0 + 14, "PRESETS", 1, screen::kWhite, kButton);
    screen::Fill(kChooseX0, kChangeY0, kChooseX1, kChangeY1, kButton);
    const int cx = (kChooseX0 + kChooseX1) / 2;
    screen::Text(cx - 98, kChangeY0 + 14, "CHOOSE PEDALS", 1, screen::kWhite, kButton);
    // Down arrow: a small triangle of shrinking rows.
    const int ax = cx + 86, ay = kChangeY0 + 19;
    for (int row = 0; row < 8; row++) {
        screen::Fill(ax - 7 + row, ay + row, ax + 7 - row, ay + row, screen::kWhite);
    }
}

void PedalView::DrawKnob(int position, BaseEffectModule *effect, bool enabled, int knob, bool ring, float value) {
    if (ArtSlot(effect) >= 0) {
        // Put the plain knob back from the stored picture, then the pointer (and ring) on top.
        const int count = KnobCount(effect);
        const int kx = SlotX(position) + pedal_art::KnobX(knob, count), r = pedal_art::kKnobR + 6;
        const int src = ArtSlot(effect);
        const int sx = ArtX(src) + pedal_art::KnobX(knob, count);
        screen::CopyRect(ArtPage(src), sx - r, pedal_art::kKnobY - r, sx + r, pedal_art::kKnobY + r, 0, kx - r, kKnobY - r);
        DrawArtKnobTop(kx, kKnobY, ring, value);
        return;
    }
    const int count = KnobCount(effect);
    const int x = KnobX(position, knob, count);
    const Look &look = LookFor(effect);
    const uint16_t body = look.color; // on or off, a pedal looks the same; only its LED shows the state
    // Clear the knob's square first so an old pointer or ring does not linger.
    screen::Fill(x - kKnobR - 5, kKnobY - kKnobR - 5, x + kKnobR + 5, kKnobY + kKnobR + 5, body);
    screen::FillCircle(x, kKnobY, kKnobR + 4, ring ? screen::kWhite : kKnobRim);
    screen::FillCircle(x, kKnobY, kKnobR, kKnobBlack);
    // Pointer: a dot near the rim, swept over 270 degrees like a real pot (7 o'clock to 5 o'clock).
    const float angle = (-135.0f + 270.0f * Clamp01(value)) * 3.14159265f / 180.0f;
    const int px = x + (int)(sinf(angle) * (kKnobR - 8));
    const int py = kKnobY - (int)(cosf(angle) * (kKnobR - 8));
    screen::FillCircle(px, py, 4, screen::kWhite);
}

void PedalView::DrawCard(int position, BaseEffectModule *effect, bool enabled, bool selected, int ringKnob) {
    const int x0 = SlotX(position), x1 = x0 + kSlotW - 1, cx = (x0 + x1) / 2;
    const Look &look = LookFor(effect);
    // Real pedals don't dim when they're off (Anthony, 2026-12-21): only the LED shows on/off.
    const uint16_t body = look.color;
    const uint16_t ink = look.darkText ? screen::kBlack : screen::kWhite;

    EnsureArt(effect); // first time this pedal is shown: draw its picture
    // Drawn off-screen and copied over in one go, so the change appears at once.
    screen::BeginOffscreen();
    screen::Fill(x0 - 6, kTop - 6, x1 + 6, kBottom + 6, screen::kBlack);
    // Jog wheel selection outline, in the gap around the card, only while the wheel is in use.
    if (selected) {
        screen::Frame(x0 - 6, kTop - 6, x1 + 6, kBottom + 6, 4, screen::kWhite);
    }
    if (DrawArtCard(position, effect, enabled, ringKnob)) {
        screen::EndOffscreen(x0 - 6, kTop - 6, x1 + 6, kBottom + 6);
        return;
    }
    // An empty slot is left as bare board: nothing drawn (Anthony, 2026-12-21).
    if (effect != nullptr) {
        screen::Fill(x0, kTop, x1, kBottom, body);
        DrawCardFace(position, effect, enabled, ringKnob, x0, x1, cx, &look, ink);
    }
    screen::EndOffscreen(x0 - 6, kTop - 6, x1 + 6, kBottom + 6);
}

bool PedalView::DrawArtCard(int position, BaseEffectModule *effect, bool enabled, int ringKnob) {
    const int index = ArtSlot(effect);
    if (index < 0) {
        return false;
    }
    const int x0 = SlotX(position), cx = x0 + kSlotW / 2;
    // The stored picture onto the off-screen page, then the live parts on top.
    screen::CopyRect(ArtPage(index), ArtX(index), 0, ArtX(index) + pedal_art::kW - 1, pedal_art::kH - 1, 1, x0, kTop);
    screen::DrawToPage(1);
    if (enabled) { // lit LED inside the picture's chrome ring, as bright as the screen goes
        screen::FillCircle(cx, kLedY, 8, kLedOn);
        screen::FillCircle(cx - 1, kLedY - 1, 4, kLedHot);
    }
    const int count = KnobCount(effect);
    for (int k = 0; k < count; k++) {
        const float value = ParameterMagnitude(effect, k);
        DrawArtKnobTop(x0 + pedal_art::KnobX(k, count), kKnobY, k == ringKnob, value);
        m_drawn[position].knobValue[k] = value;
    }
    char number[12];
    snprintf(number, sizeof(number), "%d", position + 1);
    screen::TextSmallOnPicture(cx, kTop + 275 - 6, number, kSlotNumber);
    return true;
}

bool PedalView::PrepareArtStep() {
    for (int i = 0; i < effect_menu::Count() && i < kArtMax; i++) {
        if (!s_artReady[i] && !s_artMissing[i]) {
            EnsureArt(effect_menu::Get(i));
            return true;
        }
    }
    return false;
}

void PedalView::SetPictureStore(daisy::QSPIHandle *flash) { s_flash = flash; }

void PedalView::ForgetArt() {
    for (int i = 0; i < kArtMax; i++) {
        s_artReady[i] = false;
    }
}

void PedalView::ArtTimes(uint32_t *drawMs, uint32_t *sendMs) const {
    *drawMs = s_artDrawMs;
    *sendMs = s_artSendMs;
}

void PedalView::DrawCardFace(int position, BaseEffectModule *effect, bool enabled, int ringKnob, int x0, int x1, int cx,
                             const void *lookPtr, uint16_t ink) {
    const Look &look = *static_cast<const Look *>(lookPtr);
    (void)look;

    // LED
    if (enabled) {
        // As bright as the screen goes: a wide glow, a full red dome and a white-hot centre.
        screen::FillCircle(cx, kLedY, 14, kLedGlow);
        screen::FillCircle(cx, kLedY, 9, kLedOn);
        screen::FillCircle(cx - 1, kLedY - 1, 4, kLedHot);
    } else {
        screen::FillCircle(cx, kLedY, 7, kLedOff);
    }

    // Knobs and their labels
    const int count = KnobCount(effect);
    for (int k = 0; k < count; k++) {
        const float value = ParameterMagnitude(effect, k);
        DrawKnob(position, effect, enabled, k, k == ringKnob, value);
        m_drawn[position].knobValue[k] = value;
        char label[12];
        KnobLabel(label, sizeof(label), effect->GetParameterName(k));
        screen::TextLabelCentered(KnobX(position, k, count), kLabelY, label, ink, look.color);
    }

    // Name band
    screen::Fill(x0, kBandTop, x1, kBandBottom, screen::kBlack);
    char name[24];
    Upper(name, sizeof(name), effect->GetName());
    const bool big = screen::TextWidth(name, 2) <= kSlotW - 12;
    screen::TextCentered(cx, big ? kBandTop + 6 : kBandTop + 16, name, big ? 2 : 1, screen::kWhite, screen::kBlack);

    // Footplate with grooves, and the slot number
    const uint16_t plate = kPlate;
    const uint16_t groove = kPlateGroove;
    screen::Fill(x0 + 12, kPlateTop, x1 - 12, kPlateBottom, plate);
    for (int y = kPlateTop + 10; y < kPlateBottom - 6; y += 12) {
        screen::Fill(x0 + 20, y, x1 - 20, y + 2, groove);
    }
    char num[2] = {(char)('1' + position), 0};
    screen::Fill(cx - 18, kPlateBottom - 34, cx + 18, kPlateBottom - 8, plate);
    screen::TextCentered(cx, kPlateBottom - 31, num, 1, screen::kBlack, plate);
}

void PedalView::DrawCpu(float cpuAvg) {
    // Whole percent only, and only when it changes: every redraw is a burst of SPI traffic,
    // which the breadboard wiring couples into the audio as a faint tick.
    m_cpuLast = cpuAvg;
    if (m_picker.open || m_presets.open || m_overlay) {
        return;
    }
    const int percent = (int)(cpuAvg * 100.0f + 0.5f);
    if (percent == m_cpuShown) {
        return;
    }
    m_cpuShown = percent;
    char text[16];
    snprintf(text, sizeof(text), "CPU %d%%", percent);
    // Small, under the last pedal (the top bar holds the CHANGE buttons).
    const int x1 = screen::kWidth - kMargin, y = kBottom + 8;
    screen::Fill(x1 - 9 * 7, y, x1, y + 13 - 1, screen::kBlack);
    screen::Text(x1 - screen::TextWidth(text, 1, true), y, text, 1, screen::kGrey, screen::kBlack, true);
}

void PedalView::DrawSliderBar() {
    BaseEffectModule *effect = m_slider.effect;
    screen::Fill(0, 0, screen::kWidth - 1, kBarBottom, screen::kBlack);
    screen::Fill(0, 0, screen::kWidth - 1, kBarBottom - 4, kPanel);

    char effectName[24], paramName[24], label[48];
    Upper(effectName, sizeof(effectName), effect->GetName());
    Upper(paramName, sizeof(paramName), effect->GetParameterName(m_slider.param));
    snprintf(label, sizeof(label), "%s %s", effectName, paramName);
    screen::Text(12, 19, label, 1, screen::kWhite, kPanel);

    screen::Fill(kMinusX0, 8, kMinusX1, 50, kButton);
    screen::TextCentered((kMinusX0 + kMinusX1) / 2, 9, "-", 2, screen::kWhite, kButton);
    screen::Fill(kPlusX0, 8, kPlusX1, 50, kButton);
    screen::TextCentered((kPlusX0 + kPlusX1) / 2, 9, "+", 2, screen::kWhite, kButton);
    screen::Fill(kDoneX0, 8, kDoneX1, 50, kButton);
    screen::TextCentered((kDoneX0 + kDoneX1) / 2, 19, "DONE", 1, screen::kWhite, kButton);

    m_slider.drawnValue = -1.0f;
    m_slider.barDrawn = true;
    DrawSliderValue();
}

void PedalView::DrawSliderValue() {
    if (fabsf(m_slider.value - m_slider.drawnValue) < 0.001f) {
        return;
    }
    const uint16_t color = LookFor(m_slider.effect).color;
    const int split = kTrackX0 + (int)(m_slider.value * (kTrackX1 - kTrackX0));
    const int oldSplit = m_slider.drawnValue < 0.0f ? -1 : kTrackX0 + (int)(m_slider.drawnValue * (kTrackX1 - kTrackX0));

    if (oldSplit < 0) {
        screen::Fill(kTrackX0, 22, kTrackX1, 38, screen::kDarkGrey);
        screen::Fill(kTrackX0, 22, split, 38, color);
    } else {
        // Only repaint the part of the track that changed, plus the handle.
        screen::Fill(oldSplit - 4, 12, oldSplit + 4, 48, kPanel);
        if (split > oldSplit) {
            screen::Fill(oldSplit - 4, 22, split, 38, color);
        } else {
            screen::Fill(split, 22, oldSplit + 4, 38, screen::kDarkGrey);
            screen::Fill(oldSplit - 4, 22, split, 38, color);
        }
        screen::Fill(kTrackX0 - 4, 22, kTrackX0 - 1, 38, kPanel);
        screen::Fill(kTrackX1 + 1, 22, kTrackX1 + 4, 38, kPanel);
    }
    screen::Fill(split - 3, 12, split + 3, 48, screen::kWhite);

    char text[16];
    ValueText(text, sizeof(text), m_slider.effect, m_slider.param, m_slider.value);
    screen::Fill(kPlusX1 + 4, 12, kDoneX0 - 4, 48, kPanel);
    screen::TextCentered(kValueCx, 19, text, 1, screen::kWhite, kPanel);
    m_slider.drawnValue = m_slider.value;
}

void PedalView::DrawAll(SlotBoard &board, int selected, float cpuAvg) {
    m_cpuLast = cpuAvg;
    m_cpuShown = -1;
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    if (m_slider.open) {
        DrawSliderBar();
    } else {
        DrawTitle();
    }
    for (Drawn &d : m_drawn) {
        d.valid = false;
    }
    Update(board, selected);
    DrawCpu(cpuAvg);
}

void PedalView::Update(SlotBoard &board, int selected) {
    if (m_picker.open || m_presets.open || m_overlay) {
        return; // the picker, presets page or a preset name covers the board; closing it redraws it
    }
    // A slider whose effect has left the board closes itself.
    if (m_slider.open && board.FindEffect(m_slider.effect) < 0) {
        CloseSlider();
    }
    if (m_slider.open && !m_slider.barDrawn) {
        DrawSliderBar();
    } else if (!m_slider.open && m_slider.barDrawn) {
        m_slider.barDrawn = false;
        DrawTitle();
    }
    if (m_slider.open) {
        DrawSliderValue();
    }

    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        BaseEffectModule *effect = board.GetEffectAt(i);
        const bool enabled = board.IsEnabled(i);
        const bool isSelected = (i == selected);
        const int ringKnob = (m_slider.open && m_slider.effect == effect && effect != nullptr) ? m_slider.param : -1;
        Drawn &d = m_drawn[i];
        if (!d.valid || d.effect != effect || d.enabled != enabled || d.selected != isSelected) {
            DrawCard(i, effect, enabled, isSelected, ringKnob);
            d.effect = effect;
            d.enabled = enabled;
            d.selected = isSelected;
            d.ringKnob = ringKnob;
            d.valid = true;
            continue;
        }
        // Same card: only redraw knobs that moved or gained/lost the white ring.
        const int count = KnobCount(effect);
        for (int k = 0; k < count; k++) {
            const float value = ParameterMagnitude(effect, k);
            const bool ringChanged = (d.ringKnob == k) != (ringKnob == k);
            if (ringChanged || fabsf(value - d.knobValue[k]) > 0.004f) {
                DrawKnob(i, effect, enabled, k, ringKnob == k, value);
                d.knobValue[k] = value;
            }
        }
        d.ringKnob = ringKnob;
    }
}

// ---------------------------------------------------------------- pedal picker (full screen)

namespace {
constexpr int kCancelX0 = 770, kCancelX1 = 920, kResetX0 = 937, kResetX1 = 1087, kDoneBtnX0 = 1104, kDoneBtnX1 = 1264;
constexpr int kPickBtnY0 = 8, kPickBtnY1 = 52;
constexpr int kPickCols = 6, kPickRows = 4;
constexpr int kPickX0 = 16, kPickY0 = 66, kPickX1 = 1264, kPickY1 = 392, kPickGap = 8;
constexpr int kTileW = (kPickX1 - kPickX0 - (kPickCols - 1) * kPickGap) / kPickCols; // 201
constexpr int kTileH = (kPickY1 - kPickY0 - (kPickRows - 1) * kPickGap) / kPickRows; // 75
int TileX(int tile) { return kPickX0 + (tile % kPickCols) * (kTileW + kPickGap); }
int TileY(int tile) { return kPickY0 + (tile / kPickCols) * (kTileH + kPickGap); }
// Tiles: every menu effect in menu order.
int TileCount() {
    const int n = effect_menu::Count();
    return n < kPickCols * kPickRows ? n : kPickCols * kPickRows;
}
int TileEntry(int tile) { return tile; } // menu index
int TileOf(int entry) { return entry; }

// The picker is slow to draw (a lot of letters to send over SPI), so it is drawn once,
// a tile at a time while nothing else is happening, into a spare page of the screen's memory
// (page 2). Opening it then only copies pages on the controller, and a chosen tile is that tile
// copied back with its frame and number on top. Page 4 keeps the board underneath.
constexpr int kPickerPage = 2;
constexpr int kBoardSavePage = 4;
constexpr int kTitleY = 14;

void DrawTileFace(int tile) {
    const int entry = TileEntry(tile);
    BaseEffectModule *effect = effect_menu::Get(entry);
    const Look &look = LookFor(effect);
    const int x0 = TileX(tile), y0 = TileY(tile), x1 = x0 + kTileW - 1, y1 = y0 + kTileH - 1;
    const int tcx = (x0 + x1) / 2 + 6;
    screen::Fill(x0, y0, x1, y1, kPanel);
    screen::Fill(x0 + 3, y0 + 3, x0 + 12, y1 - 3, look.color);
    char name[24], group[16];
    Upper(name, sizeof(name), effect->GetName());
    Upper(group, sizeof(group), effect_menu::Group(entry));
    screen::TextCentered(tcx, y0 + 8, group, 1, screen::kGrey, kPanel, true);
    screen::TextLargeCentered(tcx, y0 + 30, name, screen::kWhite, kPanel);
}
} // namespace

bool PedalView::PreparePickerStep() {
    const int tiles = TileCount();
    const int step = m_pickerPrepared;
    if (step > tiles) {
        return false; // all done
    }
    screen::DrawToPage(kPickerPage);
    if (step == 0) {
        // Background, title and the two buttons.
        screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
        screen::Text(kMargin, kTitleY, "CHOOSE UP TO 5 PEDALS", 2, screen::kWhite, screen::kBlack);
        screen::Fill(kCancelX0, kPickBtnY0, kCancelX1, kPickBtnY1, kButton);
        screen::TextCentered((kCancelX0 + kCancelX1) / 2, kPickBtnY0 + 12, "CANCEL", 1, screen::kWhite, kButton);
        screen::Fill(kResetX0, kPickBtnY0, kResetX1, kPickBtnY1, kButton);
        screen::TextCentered((kResetX0 + kResetX1) / 2, kPickBtnY0 + 12, "RESET", 1, screen::kWhite, kButton);
        screen::Fill(kDoneBtnX0, kPickBtnY0, kDoneBtnX1, kPickBtnY1, screen::kWhite);
        screen::TextCentered((kDoneBtnX0 + kDoneBtnX1) / 2, kPickBtnY0 + 12, "DONE", 1, screen::kBlack, screen::kWhite);
    } else {
        DrawTileFace(step - 1);
    }
    screen::DrawToPage(0);
    m_pickerPrepared++;
    return true;
}

// One tile as it should look now: the pre-drawn face, plus a white frame and its number if chosen.
void PedalView::DrawPickerTile(int tile) {
    const int x0 = TileX(tile), y0 = TileY(tile), x1 = x0 + kTileW - 1, y1 = y0 + kTileH - 1;
    const int entry = TileEntry(tile);
    int number = 0;
    for (int i = 0; i < m_picker.count; i++) {
        if (m_picker.chosen[i] == entry) {
            number = i + 1;
        }
    }
    screen::CopyRect(kPickerPage, x0, y0, x1, y1, 1, x0, y0);
    screen::DrawToPage(1);
    if (number > 0) {
        screen::Frame(x0, y0, x1, y1, 4, screen::kWhite);
        const int bx = x1 - 18, by = y0 + 18; // number badge, top right, clear of the name
        screen::FillCircle(bx, by, 13, screen::kWhite);
        char digit[4] = {(char)('0' + number), 0, 0, 0};
        screen::TextCentered(bx + 1, by - 10, digit, 1, screen::kBlack, screen::kWhite);
    }
    screen::DrawToPage(0);
    screen::CopyRect(1, x0, y0, x1, y1, 0, x0, y0);
}

void PedalView::OpenPicker(SlotBoard &board) {
    if (m_slider.open) {
        CloseSlider();
        Update(board, -1); // put the top bar back before the board is saved
    }
    while (PreparePickerStep()) {
        // Only right after start-up: finish the picture first (slow, once).
    }
    m_picker.open = true;
    m_picker.count = 0;
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        const int entry = effect_menu::IndexOf(board.GetEffectAt(i));
        if (entry >= 0) {
            m_picker.chosen[m_picker.count++] = entry;
        }
    }
    screen::CopyRect(0, 0, 0, screen::kWidth - 1, screen::kHeight - 1, kBoardSavePage, 0, 0);
    screen::CopyRect(kPickerPage, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
    for (int i = 0; i < m_picker.count; i++) {
        DrawPickerTile(TileOf(m_picker.chosen[i]));
    }
}

void PedalView::PickerToggle(int entry) {
    if (!m_picker.open || entry < 0 || entry >= effect_menu::Count()) {
        return;
    }
    for (int i = 0; i < m_picker.count; i++) {
        if (m_picker.chosen[i] == entry) {
            // Drop it; the ones chosen after it move up a number.
            for (int j = i; j < m_picker.count - 1; j++) {
                m_picker.chosen[j] = m_picker.chosen[j + 1];
            }
            m_picker.count--;
            DrawPickerTile(TileOf(entry));
            for (int j = i; j < m_picker.count; j++) {
                DrawPickerTile(TileOf(m_picker.chosen[j]));
            }
            return;
        }
    }
    if (m_picker.count < SlotBoard::kSlotCount) {
        m_picker.chosen[m_picker.count++] = entry;
        DrawPickerTile(TileOf(entry));
    }
}

void PedalView::PickerClear() {
    const int count = m_picker.count;
    int old[SlotBoard::kSlotCount];
    for (int i = 0; i < count; i++) {
        old[i] = m_picker.chosen[i];
    }
    m_picker.count = 0;
    for (int i = 0; i < count; i++) {
        DrawPickerTile(TileOf(old[i]));
    }
}

void PedalView::PickerLineup(BaseEffectModule *out[SlotBoard::kSlotCount]) const {
    // Fewer than five are spread out with gaps, in the order chosen (Anthony, 2026-12-21):
    // 1 -> slot 3; 2 -> slots 2, 4; 3 -> slots 1, 3, 5; 4 -> slots 1, 2, 4, 5; 5 -> all.
    static const int kSpread[SlotBoard::kSlotCount + 1][SlotBoard::kSlotCount] = {
        {}, {2}, {1, 3}, {0, 2, 4}, {0, 1, 3, 4}, {0, 1, 2, 3, 4},
    };
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        out[i] = nullptr;
    }
    for (int i = 0; i < m_picker.count; i++) {
        out[kSpread[m_picker.count][i]] = effect_menu::Get(m_picker.chosen[i]);
    }
}

void PedalView::ClosePicker(SlotBoard &board, int selected) {
    if (!m_picker.open) {
        return;
    }
    m_picker.open = false;
    // Put the saved board back; Update() then redraws only what changed.
    screen::CopyRect(kBoardSavePage, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
    Update(board, selected);
}

int PedalView::PickerHitAt(int x, int y) const {
    if (!m_picker.open) {
        return kPickNone;
    }
    if (y <= kPickBtnY1 + 6) {
        if (x >= kCancelX0 - 6 && x <= kCancelX1 + 8) {
            return kPickCancel;
        }
        if (x >= kResetX0 - 8 && x <= kResetX1 + 8) {
            return kPickReset;
        }
        if (x >= kDoneBtnX0 - 6) {
            return kPickDone;
        }
        return kPickNone;
    }
    for (int tile = 0; tile < TileCount(); tile++) {
        const int x0 = TileX(tile), y0 = TileY(tile);
        if (x >= x0 - kPickGap / 2 && x < x0 + kTileW + kPickGap / 2 && y >= y0 - kPickGap / 2 && y < y0 + kTileH + kPickGap / 2) {
            return TileEntry(tile);
        }
    }
    return kPickNone;
}

// ---------------------------------------------------------------- hit testing and slider

int PedalView::SlotAt(int x, int y) {
    if (y < kTop - 6 || y > kBottom + 6) {
        return -1;
    }
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        // Count half of each gap as part of the card, so a finger near the edge still lands.
        if (x >= SlotX(i) - kGap / 2 && x < SlotX(i) + kSlotW + kGap / 2) {
            return i;
        }
    }
    return -1;
}

bool PedalView::IsSwitchArea(int y) { return y >= kBandTop - 4 && y <= kBottom + 6; }

bool PedalView::ChooseButtonAt(int x, int y) const {
    return !m_slider.open && !m_picker.open && !m_presets.open && !m_overlay && y <= kBarBottom + 8 && x >= kChooseX0 - 10;
}

bool PedalView::PresetsButtonAt(int x, int y) const {
    return !m_slider.open && !m_picker.open && !m_presets.open && !m_overlay && y <= kBarBottom + 8 && x >= kPresetsX0 - 10 &&
           x <= kPresetsX1 + 8;
}

// ---------------------------------------------------------------- presets

namespace {
// The list of presets: wide tiles, 12 to a page. Most of a tile loads the preset; its EDIT button
// opens the edit page. Along the top: page (if more than one), save the board, BACK.
constexpr int kPresetCols = 3, kPresetRows = 4, kPresetsPerPage = kPresetCols * kPresetRows;
constexpr int kPresetTileW = (kPickX1 - kPickX0 - (kPresetCols - 1) * kPickGap) / kPresetCols; // 410
constexpr int kPresetTileH = (kPickY1 - kPickY0 - (kPresetRows - 1) * kPickGap) / kPresetRows; // 75
constexpr int kPresetEditW = 92; // right-hand part of a tile that belongs to EDIT
int PresetTileX(int tile) { return kPickX0 + (tile % kPresetCols) * (kPresetTileW + kPickGap); }
int PresetTileY(int tile) { return kPickY0 + (tile / kPresetCols) * (kPresetTileH + kPickGap); }
constexpr int kTabPresetsX0 = 16, kTabPresetsX1 = 176, kTabSetsX0 = 184, kTabSetsX1 = 364;
constexpr int kStopX0 = 380, kStopX1 = 600; // STOP SETLIST
constexpr int kPageX0 = 614, kPageX1 = 741, kSaveNewX0 = 757, kSaveNewX1 = 1087;
int PresetPages() {
    const int n = (preset_store::Count() + kPresetsPerPage - 1) / kPresetsPerPage;
    return n > 0 ? n : 1;
}

// The edit page: three big buttons.
constexpr int kEditY0 = 130, kEditY1 = 330;
constexpr uint16_t kConfirmRed = Rgb(190, 25, 25);
struct EditButton {
    int action;
    const char *label, *note, *confirmNote;
};
const EditButton kEditButtons[kPresetCols] = {
    {PedalView::kPresetRename, "RENAME", "Change its name", ""},
    {PedalView::kPresetReplace, "REPLACE", "Save the board over it", "to replace it"},
    {PedalView::kPresetDelete, "DELETE", "Remove this preset", "to delete it everywhere"},
};

// The page that builds a set list: two halves of 2 x 4 tiles. Left, the presets, reading across;
// right, the songs in playing order, reading down. Under each, a row of buttons.
constexpr int kSetRows = 4, kSetPerPage = 2 * kSetRows;
constexpr int kSetTileW = 304, kSetTileH = 54, kSetY0 = 88, kSetRightX0 = 648;
int SetTileX(int column) { return column * (kSetTileW + kPickGap); }
int SetTileY(int row) { return kSetY0 + row * (kSetTileH + kPickGap); }
constexpr int kSetButtonW = 148;
int SetButtonX(int b) { return kSetRightX0 + b * (kSetButtonW + kPickGap); }
// The end of a set list: two big buttons.
constexpr int kEndY0 = 210, kEndY1 = 370, kEndButtonW = 616;
constexpr int kEndRestartX0 = 16, kEndExitX0 = 648;
constexpr int kSetRenameX0 = 757, kSetRenameX1 = 917, kSetDeleteX0 = 930, kSetDeleteX1 = 1087;
int PagesOf(int count) { return count > 0 ? (count + kSetPerPage - 1) / kSetPerPage : 1; }

// Text centred in the large font if it fits the width, otherwise in the normal one.
void FitText(int cx, int cy, int width, const char *text, uint16_t color, uint16_t background) {
    if (screen::TextLargeWidth(text) <= width) {
        screen::TextLargeCentered(cx, cy - 16, text, color, background);
    } else {
        screen::TextCentered(cx, cy - 10, text, 1, color, background);
    }
}

// One entry of the presets or set lists tab.
void DrawListTile(int tile, int number, const char *name, bool framed) {
    const int x0 = PresetTileX(tile), y0 = PresetTileY(tile), x1 = x0 + kPresetTileW - 1, y1 = y0 + kPresetTileH - 1;
    screen::Fill(x0, y0, x1, y1, kPanel);
    char text[preset_store::kNameLength + 4];
    snprintf(text, sizeof(text), "%d", number);
    screen::Text(x0 + 10, y0 + 8, text, 1, screen::kGrey, kPanel, true);
    Upper(text, sizeof(text), name);
    FitText((x0 + x1 - kPresetEditW) / 2, y0 + 42, kPresetTileW - kPresetEditW - 20, text, screen::kWhite, kPanel);
    screen::Fill(x1 - kPresetEditW + 8, y0 + 10, x1 - 10, y1 - 10, kButton);
    screen::TextCentered(x1 - kPresetEditW / 2, y0 + 28, "EDIT", 1, screen::kWhite, kButton);
    if (framed) {
        screen::Frame(x0, y0, x1, y1, 4, screen::kWhite);
    }
}

void TopButton(int x0, int x1, const char *label, uint16_t fill, uint16_t ink) {
    screen::Fill(x0, kPickBtnY0, x1, kPickBtnY1, fill);
    screen::TextCentered((x0 + x1) / 2, kPickBtnY0 + 12, label, 1, ink, fill);
}

// Keyboard: the name being typed along the top with CANCEL and SAVE, then four rows of keys and a
// row with SPACE and DELETE. Capitals only (names are shown in capitals anyway).
constexpr int kKeyRows = 4;
const char *const kKeyRowText[kKeyRows] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
constexpr int kKeyW = 116, kKeyH = 56, kKeyGap = 8;
constexpr int kKeysY0 = 78;
int KeyRowX0(int row) {
    const int n = (int)strlen(kKeyRowText[row]);
    return (screen::kWidth - (n * kKeyW + (n - 1) * kKeyGap)) / 2;
}
int KeyRowY0(int row) { return kKeysY0 + row * (kKeyH + kKeyGap); }
constexpr int kSpaceY0 = kKeysY0 + kKeyRows * (kKeyH + kKeyGap);
constexpr int kSpaceX0 = 260, kSpaceX1 = 860, kDeleteX0 = 884, kDeleteX1 = 1124;
constexpr int kKbTextY = 14;
} // namespace

void PedalView::SetPresetName(int index, const char *name) {
    if (index < 0 || name == nullptr) {
        m_presetName[0] = 0;
    } else {
        snprintf(m_presetName, sizeof(m_presetName), "%s", name);
    }
    if (!m_slider.open && !m_picker.open && !m_presets.open && !m_overlay && screen::Ready()) {
        DrawTitle();
    }
}

void PedalView::OpenPresets(SlotBoard &board, int current) {
    if (m_slider.open) {
        CloseSlider();
        Update(board, -1);
    }
    m_presets.open = true;
    m_presets.current = current;
    m_presets.editing = -1;
    m_presets.confirm = kPresetNone;
    m_presets.sets = set_store::Running() >= 0; // in the middle of a gig, that's what is wanted
    m_presets.page = current >= 0 ? current / kPresetsPerPage : 0;
    screen::CopyRect(0, 0, 0, screen::kWidth - 1, screen::kHeight - 1, kBoardSavePage, 0, 0);
    DrawPresets();
}

void PedalView::DrawPresets() {
    // Drawn off-screen, then shown in one go.
    screen::DrawToPage(1);
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    TopButton(kDoneBtnX0, kDoneBtnX1, "BACK", kButton, screen::kWhite);
    if (m_presets.editing >= 0) {
        m_presets.sets ? DrawSetEdit() : DrawPresetEdit();
    } else {
        DrawTabs();
        m_presets.sets ? DrawSetList() : DrawPresetList();
    }
    screen::DrawToPage(0);
    screen::CopyRect(1, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
}

void PedalView::DrawPresetList() {
    const int count = preset_store::Count(), pages = PresetPages();
    if (m_presets.page >= pages) {
        m_presets.page = pages - 1; // the last preset on the last page was deleted
    }
    const bool full = count >= preset_store::kMaxPresets;
    TopButton(kSaveNewX0, kSaveNewX1, full ? "ALL PRESETS USED" : "SAVE BOARD AS NEW", full ? kPanel : screen::kWhite,
              full ? kGreyedName : screen::kBlack);
    if (count == 0) {
        screen::TextCentered(screen::kWidth / 2, 180, "NO PRESETS YET", 2, screen::kWhite, screen::kBlack);
        screen::TextCentered(screen::kWidth / 2, 240, "Set up the pedals, then tap SAVE BOARD AS NEW.", 1, screen::kGrey, screen::kBlack);
        return;
    }
    screen::Text(380, kPickBtnY0 + 12, "Tap to load", 1, screen::kGrey, screen::kBlack);
    if (pages > 1) {
        char page[40];
        snprintf(page, sizeof(page), "PAGE %d/%d", m_presets.page + 1, pages);
        TopButton(kPageX0, kPageX1, page, kButton, screen::kWhite);
    }
    for (int tile = 0; tile < kPresetsPerPage; tile++) {
        const int i = m_presets.page * kPresetsPerPage + tile;
        const preset_store::Preset *p = preset_store::Get(i);
        if (p == nullptr) {
            break;
        }
        DrawListTile(tile, i + 1, p->name, i == m_presets.current);
    }
}

void PedalView::DrawTabs() {
    TopButton(kTabPresetsX0, kTabPresetsX1, "PRESETS", m_presets.sets ? kButton : screen::kWhite,
              m_presets.sets ? screen::kWhite : screen::kBlack);
    TopButton(kTabSetsX0, kTabSetsX1, "SETLISTS", m_presets.sets ? screen::kWhite : kButton,
              m_presets.sets ? screen::kBlack : screen::kWhite);
}

void PedalView::DrawSetList() {
    const int count = set_store::Count();
    const bool full = count >= set_store::kMaxSets;
    TopButton(kSaveNewX0, kSaveNewX1, full ? "ALL SETLISTS USED" : "NEW SETLIST", full ? kPanel : screen::kWhite,
              full ? kGreyedName : screen::kBlack);
    if (count == 0) {
        screen::TextCentered(screen::kWidth / 2, 180, "NO SETLISTS YET", 2, screen::kWhite, screen::kBlack);
        screen::TextCentered(screen::kWidth / 2, 240, "A setlist is your presets in playing order. Tap NEW SETLIST to make one.", 1,
                             screen::kGrey, screen::kBlack);
        return;
    }
    if (set_store::Running() >= 0) {
        TopButton(kStopX0, kStopX1, "STOP SETLIST", kConfirmRed, screen::kWhite);
    } else {
        screen::Text(kStopX0, kPickBtnY0 + 12, "Tap to start", 1, screen::kGrey, screen::kBlack);
    }
    for (int i = 0; i < count; i++) {
        DrawListTile(i, i + 1, set_store::Get(i)->name, i == set_store::Running());
        char songs[16];
        snprintf(songs, sizeof(songs), "%d SONG%s", set_store::Get(i)->count, set_store::Get(i)->count == 1 ? "" : "S");
        screen::Text(PresetTileX(i) + 40, PresetTileY(i) + 8, songs, 1, screen::kGrey, kPanel, true);
    }
}

void PedalView::DrawSetEdit() {
    const set_store::SetList *set = set_store::Get(m_presets.editing);
    if (set == nullptr) {
        return;
    }
    char text[48];
    Upper(text, sizeof(text), set->name);
    screen::Text(kMargin, kTitleY, text, 2, screen::kWhite, screen::kBlack);
    TopButton(kSetRenameX0, kSetRenameX1, "RENAME", kButton, screen::kWhite);
    const bool confirm = m_presets.confirm == kPresetDelete;
    TopButton(kSetDeleteX0, kSetDeleteX1, confirm ? "TAP AGAIN" : "DELETE", confirm ? kConfirmRed : kButton, screen::kWhite);
    const int presets = preset_store::Count();
    screen::Text(kMargin, 62, presets > 0 ? "TAP PRESETS TO ADD THEM" : "NO PRESETS SAVED YET", 1, screen::kGrey, screen::kBlack);
    for (int tile = 0; tile < kSetPerPage; tile++) {
        const preset_store::Preset *p = preset_store::Get(m_presets.addPage * kSetPerPage + tile);
        if (p == nullptr) {
            break;
        }
        const int x0 = kMargin + SetTileX(tile % 2), y0 = SetTileY(tile / 2);
        screen::Fill(x0, y0, x0 + kSetTileW - 1, y0 + kSetTileH - 1, kPanel);
        Upper(text, sizeof(text), p->name);
        FitText(x0 + kSetTileW / 2, y0 + kSetTileH / 2, kSetTileW - 16, text, screen::kWhite, kPanel);
    }
    if (PagesOf(presets) > 1) {
        const int y0 = SetTileY(kSetRows);
        screen::Fill(kMargin, y0, kMargin + kSetTileW - 1, y0 + kSetTileH - 1, kButton);
        snprintf(text, sizeof(text), "PRESETS PAGE %d/%d", m_presets.addPage + 1, PagesOf(presets));
        screen::TextCentered(kMargin + kSetTileW / 2, y0 + 17, text, 1, screen::kWhite, kButton);
    }
    DrawSetSongs(true);
}

// The right-hand half of the set page. Text is slow to draw over the screen's link, so unless
// `all` is set, only the parts that show something different from last time are drawn.
void PedalView::DrawSetSongs(bool all) {
    const set_store::SetList *set = set_store::Get(m_presets.editing);
    if (set == nullptr) {
        return;
    }
    const int pages = PagesOf(set->count);
    if (m_presets.songPage >= pages) {
        m_presets.songPage = pages - 1;
    }
    int part = 0;
    // True if this part needs drawing; `showing` is a number that stands for what it should show.
    auto changed = [&](uint32_t showing) {
        const bool draw = all || m_presets.shown[part] != showing;
        m_presets.shown[part++] = showing;
        return draw;
    };
    auto finish = [&](int x0, int y0, int x1, int y1) {
        if (!all) {
            screen::DrawToPage(0);
            screen::CopyRect(1, x0, y0, x1, y1, 0, x0, y0);
        }
    };
    char text[48];
    for (int tile = 0; tile < kSetPerPage; tile++) {
        const int song = m_presets.songPage * kSetPerPage + tile;
        const int preset = set_store::PresetOf(m_presets.editing, song);
        const bool chosen = song == m_presets.song;
        if (!changed(preset < 0 ? 0 : (uint32_t)((song + 1) << 16 | (preset + 1) << 1 | (chosen ? 1 : 0)))) {
            continue;
        }
        const int x0 = kSetRightX0 + SetTileX(tile / kSetRows), y0 = SetTileY(tile % kSetRows);
        const int x1 = x0 + kSetTileW - 1, y1 = y0 + kSetTileH - 1;
        screen::DrawToPage(1);
        screen::Fill(x0, y0, x1, y1, preset < 0 ? screen::kBlack : kButton);
        if (preset >= 0) {
            snprintf(text, sizeof(text), "%d", song + 1);
            screen::Text(x0 + 10, y0 + 17, text, 1, screen::kWhite, kButton);
            Upper(text, sizeof(text), preset_store::Get(preset)->name);
            FitText(x0 + 40 + (kSetTileW - 48) / 2, y0 + kSetTileH / 2, kSetTileW - 56, text, screen::kWhite, kButton);
            if (chosen) {
                screen::Frame(x0, y0, x1, y1, 4, screen::kWhite);
            }
        }
        finish(x0, y0, x1, y1);
    }
    const bool chosen = m_presets.song >= 0;
    const char *const label[4] = {"EARLIER", "LATER", "REMOVE", text};
    const bool lit[4] = {chosen && m_presets.song > 0, chosen && m_presets.song < set->count - 1, chosen, pages > 1};
    for (int b = 0; b < 4; b++) {
        const bool page = b == 3;
        if (!changed(page ? (uint32_t)(pages << 8 | m_presets.songPage) : (uint32_t)lit[b] + 1)) {
            continue;
        }
        snprintf(text, sizeof(text), "PAGE %d/%d", m_presets.songPage + 1, pages);
        const int x0 = SetButtonX(b), x1 = x0 + kSetButtonW - 1, y0 = SetTileY(kSetRows), y1 = y0 + kSetTileH - 1;
        screen::DrawToPage(1);
        screen::Fill(x0, y0, x1, y1, page && !lit[b] ? screen::kBlack : (lit[b] ? kButton : kPanel));
        if (!page || lit[b]) {
            screen::TextCentered((x0 + x1) / 2, y0 + 17, label[b], 1, lit[b] ? screen::kWhite : kGreyedName, lit[b] ? kButton : kPanel);
        }
        finish(x0, y0, x1, y1);
    }
    if (changed((uint32_t)set->count + 1)) {
        screen::DrawToPage(1);
        screen::Fill(kSetRightX0, 58, screen::kWidth - 1, kSetY0 - 1, screen::kBlack);
        if (set->count == 0) {
            snprintf(text, sizeof(text), "NO SONGS YET");
        } else if (set->count >= set_store::kMaxSongs) {
            snprintf(text, sizeof(text), "%d SONGS (FULL)", set->count);
        } else {
            snprintf(text, sizeof(text), "%d SONG%s, IN ORDER", set->count, set->count == 1 ? "" : "S");
        }
        screen::Text(kSetRightX0, 62, text, 1, screen::kGrey, screen::kBlack);
        finish(kSetRightX0, 58, screen::kWidth - 1, kSetY0 - 1);
    }
}

void PedalView::ShowSets(bool sets) {
    m_presets.sets = sets;
    m_presets.page = 0;
    EditPreset(-1);
}

void PedalView::ChooseSong(int song) {
    m_presets.song = song;
    SongsChanged(song);
}

void PedalView::SongsChanged(int show) {
    if (show >= 0) {
        m_presets.songPage = show / kSetPerPage;
    }
    DrawSetSongs(false);
}

void PedalView::NextSongPage() {
    const set_store::SetList *set = set_store::Get(m_presets.editing);
    m_presets.songPage = set != nullptr ? (m_presets.songPage + 1) % PagesOf(set->count) : 0;
    m_presets.song = -1;
    DrawSetSongs(false);
}

void PedalView::DrawPresetEdit() {
    const preset_store::Preset *p = preset_store::Get(m_presets.editing);
    if (p == nullptr) {
        return;
    }
    char text[96];
    Upper(text, preset_store::kNameLength + 4, p->name);
    screen::Text(kMargin, kTitleY, text, 2, screen::kWhite, screen::kBlack);
    // What is in it, so it's clear which one this is.
    int n = 0;
    text[0] = 0;
    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        if (p->effect[i][0] != 0) {
            n += snprintf(text + n, sizeof(text) - n, "%s%.15s", n > 0 ? " > " : "", p->effect[i]);
        }
    }
    screen::Text(kMargin, 80, text, 1, screen::kGrey, screen::kBlack);
    for (int b = 0; b < kPresetCols; b++) {
        const EditButton &button = kEditButtons[b];
        const bool confirm = m_presets.confirm == button.action;
        const int x0 = PresetTileX(b), x1 = x0 + kPresetTileW - 1, cx = (x0 + x1) / 2;
        screen::Fill(x0, kEditY0, x1, kEditY1, confirm ? kConfirmRed : kButton);
        screen::TextLargeCentered(cx, kEditY0 + 62, confirm ? "TAP AGAIN" : button.label, screen::kWhite, confirm ? kConfirmRed : kButton);
        screen::TextCentered(cx, kEditY0 + 112, confirm ? button.confirmNote : button.note, 1, screen::kWhite, confirm ? kConfirmRed : kButton);
    }
}

void PedalView::NextPresetPage() {
    if (m_presets.sets) {
        m_presets.addPage = (m_presets.addPage + 1) % PagesOf(preset_store::Count());
        DrawPresets();
        return;
    }
    m_presets.page = (m_presets.page + 1) % PresetPages();
    DrawPresets();
}

void PedalView::EditPreset(int index) {
    m_keyboard.open = false;
    if (index != m_presets.editing) {
        m_presets.addPage = m_presets.songPage = 0;
        m_presets.song = -1;
    }
    m_presets.editing = index;
    m_presets.confirm = kPresetNone;
    DrawPresets();
}

bool PedalView::ConfirmPresetAction(int action) {
    if (m_presets.confirm == action) {
        return true;
    }
    m_presets.confirm = action;
    DrawPresets();
    return false;
}

void PedalView::ClosePresets(SlotBoard &board, int selected) {
    if (!m_presets.open) {
        return;
    }
    m_presets.open = false;
    m_keyboard.open = false;
    screen::CopyRect(kBoardSavePage, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
    DrawTitle(); // the preset name in the top bar may have changed
    Update(board, selected);
}

int PedalView::PresetsHitAt(int x, int y) const {
    if (!m_presets.open) {
        return kPresetNone;
    }
    const bool editing = m_presets.editing >= 0;
    if (y <= kPickBtnY1 + 6) {
        if (x >= kDoneBtnX0 - 8) {
            return kPresetBack;
        }
        if (!editing && x <= kTabPresetsX1 + 4) {
            return kTabPresets;
        }
        if (!editing && x <= kTabSetsX1 + 8) {
            return kTabSets;
        }
        if (m_presets.sets) {
            if (editing) {
                return x >= kSetDeleteX0 - 6 ? kPresetDelete : (x >= kSetRenameX0 - 8 ? kPresetRename : kPresetNone);
            }
            if (x >= kSaveNewX0 - 8) {
                return set_store::Count() < set_store::kMaxSets ? kPresetSaveNew : kPresetNone;
            }
            return set_store::Running() >= 0 && x >= kStopX0 - 6 && x <= kStopX1 + 8 ? kSetStop : kPresetNone;
        }
        if (!editing && x >= kSaveNewX0 - 8 && x <= kSaveNewX1 + 8) {
            return preset_store::Count() < preset_store::kMaxPresets ? kPresetSaveNew : kPresetNone;
        }
        if (!editing && PresetPages() > 1 && x >= kPageX0 - 8 && x <= kPageX1 + 8) {
            return kPresetNextPage;
        }
        return kPresetNone;
    }
    if (editing && m_presets.sets) {
        // Two halves of 2 x 4 tiles with a row of buttons under each; each owns half the gap around it.
        const bool right = x >= kSetRightX0 - kPickGap;
        const int dx = x - (right ? kSetRightX0 : kMargin) + kPickGap / 2, dy = y - kSetY0 + kPickGap / 2;
        if (dx < 0 || dy < 0 || dx >= 2 * (kSetTileW + kPickGap)) {
            return kPresetNone;
        }
        const int column = dx / (kSetTileW + kPickGap), row = dy / (kSetTileH + kPickGap);
        if (row >= kSetRows) {
            if (!right) {
                return column == 0 && PagesOf(preset_store::Count()) > 1 ? kSetPresetPage : kPresetNone;
            }
            static const int kButtons[4] = {kSetEarlier, kSetLater, kSetRemove, kSetSongPage};
            return kButtons[dx / (kSetButtonW + kPickGap)];
        }
        if (right) {
            const int song = m_presets.songPage * kSetPerPage + column * kSetRows + row;
            return song < set_store::Get(m_presets.editing)->count ? kSetSong + song : kPresetNone;
        }
        const int preset = m_presets.addPage * kSetPerPage + row * 2 + column;
        return preset < preset_store::Count() ? kSetAdd + preset : kPresetNone;
    }
    if (editing) {
        for (int b = 0; b < kPresetCols; b++) {
            const int x0 = PresetTileX(b);
            if (x >= x0 && x < x0 + kPresetTileW && y >= kEditY0 && y <= kEditY1) {
                return kEditButtons[b].action;
            }
        }
        return kPresetNone;
    }
    for (int tile = 0; tile < kPresetsPerPage; tile++) {
        const int i = m_presets.page * kPresetsPerPage + tile;
        const int x0 = PresetTileX(tile), y0 = PresetTileY(tile);
        if (i < (m_presets.sets ? set_store::Count() : preset_store::Count()) && x >= x0 - kPickGap / 2 && x < x0 + kPresetTileW + kPickGap / 2 && y >= y0 - kPickGap / 2 &&
            y < y0 + kPresetTileH + kPickGap / 2) {
            return x >= x0 + kPresetTileW - kPresetEditW ? kPresetEdit + i : i;
        }
    }
    return kPresetNone;
}

void PedalView::OpenKeyboard(const char *text) {
    m_keyboard.open = true;
    snprintf(m_keyboard.text, sizeof(m_keyboard.text), "%s", text);
    for (char *p = m_keyboard.text; *p; p++) {
        if (*p >= 'a' && *p <= 'z') {
            *p -= 32;
        }
    }
    screen::DrawToPage(1);
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    screen::Fill(kCancelX0, kPickBtnY0, kCancelX1, kPickBtnY1, kButton);
    screen::TextCentered((kCancelX0 + kCancelX1) / 2, kPickBtnY0 + 12, "CANCEL", 1, screen::kWhite, kButton);
    screen::Fill(kDoneBtnX0, kPickBtnY0, kDoneBtnX1, kPickBtnY1, screen::kWhite);
    screen::TextCentered((kDoneBtnX0 + kDoneBtnX1) / 2, kPickBtnY0 + 12, "SAVE", 1, screen::kBlack, screen::kWhite);
    for (int row = 0; row < kKeyRows; row++) {
        const int n = (int)strlen(kKeyRowText[row]);
        for (int k = 0; k < n; k++) {
            const int x0 = KeyRowX0(row) + k * (kKeyW + kKeyGap), y0 = KeyRowY0(row);
            screen::Fill(x0, y0, x0 + kKeyW - 1, y0 + kKeyH - 1, kButton);
            const char letter[2] = {kKeyRowText[row][k], 0};
            screen::TextLargeCentered(x0 + kKeyW / 2, y0 + (kKeyH - 32) / 2, letter, screen::kWhite, kButton);
        }
    }
    screen::Fill(kSpaceX0, kSpaceY0, kSpaceX1, kSpaceY0 + kKeyH - 1, kButton);
    screen::TextCentered((kSpaceX0 + kSpaceX1) / 2, kSpaceY0 + 19, "SPACE", 1, screen::kWhite, kButton);
    screen::Fill(kDeleteX0, kSpaceY0, kDeleteX1, kSpaceY0 + kKeyH - 1, kButton);
    screen::TextCentered((kDeleteX0 + kDeleteX1) / 2, kSpaceY0 + 19, "DELETE", 1, screen::kWhite, kButton);
    screen::DrawToPage(0);
    screen::CopyRect(1, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
    DrawKeyboardText();
}

void PedalView::DrawKeyboardText() {
    // The name so far, with a cursor bar, left of the buttons.
    screen::Fill(0, 0, kCancelX0 - 10, kPickBtnY1 + 10, screen::kBlack);
    char shown[32];
    if (m_keyboard.text[0] != 0) {
        snprintf(shown, sizeof(shown), "%s_", m_keyboard.text);
    } else {
        snprintf(shown, sizeof(shown), "TYPE A NAME");
    }
    screen::Text(kMargin, kKbTextY, shown, 2, m_keyboard.text[0] != 0 ? screen::kWhite : screen::kGrey, screen::kBlack);
}

int PedalView::KeyboardHitAt(int x, int y) const {
    if (!m_keyboard.open) {
        return kKeyNone;
    }
    if (y <= kPickBtnY1 + 6) {
        if (x >= kCancelX0 - 6 && x <= kCancelX1 + 8) {
            return kKeyCancel;
        }
        if (x >= kDoneBtnX0 - 6) {
            return kKeyDone;
        }
        return kKeyNone;
    }
    for (int row = 0; row < kKeyRows; row++) {
        const int y0 = KeyRowY0(row);
        if (y < y0 - kKeyGap / 2 || y >= y0 + kKeyH + kKeyGap / 2) {
            continue;
        }
        const int n = (int)strlen(kKeyRowText[row]);
        for (int k = 0; k < n; k++) {
            const int x0 = KeyRowX0(row) + k * (kKeyW + kKeyGap);
            if (x >= x0 - kKeyGap / 2 && x < x0 + kKeyW + kKeyGap / 2) {
                return kKeyRowText[row][k];
            }
        }
        return kKeyNone;
    }
    if (y >= kSpaceY0 - kKeyGap / 2) {
        if (x >= kSpaceX0 && x <= kSpaceX1) {
            return ' ';
        }
        if (x >= kDeleteX0 && x <= kDeleteX1) {
            return kKeyDelete;
        }
    }
    return kKeyNone;
}

void PedalView::KeyboardPress(int key) {
    const int n = (int)strlen(m_keyboard.text);
    if (key == kKeyDelete) {
        if (n > 0) {
            m_keyboard.text[n - 1] = 0;
        }
    } else if (key >= ' ' && key <= 'Z' && n < preset_store::kNameLength) {
        if (key == ' ' && n == 0) {
            return; // no leading spaces
        }
        m_keyboard.text[n] = (char)key;
        m_keyboard.text[n + 1] = 0;
    } else {
        return;
    }
    DrawKeyboardText();
}

void PedalView::CloseKeyboard() {
    m_keyboard.open = false;
    DrawPresets();
}

void PedalView::ShowPresetName(const char *heading, const char *name) {
    // Full screen, at once: big enough to read from standing height.
    m_overlay = true;
    m_setEnd = false;
    screen::DrawToPage(1);
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    if (heading != nullptr) {
        screen::TextCentered(screen::kWidth / 2, 60, heading, 2, screen::kGrey, screen::kBlack);
    }
    char upper[preset_store::kNameLength + 4];
    Upper(upper, sizeof(upper), name);
    // The name as big as fits across the screen: the large font (16 x 32) up to 5 times over.
    const int letters = (int)strlen(upper) > 0 ? (int)strlen(upper) : 1;
    int scale = (screen::kWidth - 40) / (letters * 16);
    scale = scale > 5 ? 5 : (scale < 1 ? 1 : scale);
    const int top = heading != nullptr ? 170 : 200 - 16 * scale;
    screen::TextLargeScaledCentered(screen::kWidth / 2, top + (5 - scale) * 12, upper, scale, screen::kWhite, screen::kBlack);
    screen::DrawToPage(0);
    screen::CopyRect(1, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
}

void PedalView::ShowSetEnd() {
    m_overlay = m_setEnd = true;
    screen::DrawToPage(1);
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack);
    if (const set_store::SetList *set = set_store::Get(set_store::Running())) {
        char name[set_store::kNameLength + 4];
        Upper(name, sizeof(name), set->name);
        screen::TextCentered(screen::kWidth / 2, 20, name, 2, screen::kGrey, screen::kBlack);
    }
    screen::TextLargeScaledCentered(screen::kWidth / 2, 80, "END OF SETLIST", 3, screen::kWhite, screen::kBlack);
    screen::Fill(kEndRestartX0, kEndY0, kEndRestartX0 + kEndButtonW - 1, kEndY1, kButton);
    screen::TextLargeScaledCentered(kEndRestartX0 + kEndButtonW / 2, kEndY0 + 26, "RESTART SETLIST", 2, screen::kWhite, kButton);
    screen::TextLargeCentered(kEndRestartX0 + kEndButtonW / 2, kEndY0 + 106, "Back to song 1", screen::kWhite, kButton);
    screen::Fill(kEndExitX0, kEndY0, kEndExitX0 + kEndButtonW - 1, kEndY1, screen::kWhite);
    screen::TextLargeScaledCentered(kEndExitX0 + kEndButtonW / 2, kEndY0 + 26, "EXIT SETLIST", 2, screen::kBlack, screen::kWhite);
    screen::TextLargeCentered(kEndExitX0 + kEndButtonW / 2, kEndY0 + 106, "Press the preset button", screen::kBlack, screen::kWhite);
    screen::DrawToPage(0);
    screen::CopyRect(1, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
}

int PedalView::SetEndHitAt(int x, int y) const {
    if (!SetEndShown() || y < kEndY0 - 10) {
        return kPresetNone;
    }
    return x < (kEndRestartX0 + kEndButtonW + kEndExitX0) / 2 ? kSetRestart : kSetExit;
}

void PedalView::HidePresetName(SlotBoard &board, int selected) {
    if (!m_overlay) {
        return;
    }
    m_overlay = false;
    DrawAll(board, selected, m_cpuLast);
}

int PedalView::KnobAt(SlotBoard &board, int slot, int x, int y) const {
    if (slot < 0 || y < kKnobY - kKnobR - 14 || y > kLabelY + 16) {
        return -1;
    }
    const int count = KnobCount(board.GetEffectAt(slot));
    for (int k = 0; k < count; k++) {
        const int kx = KnobX(slot, k, count);
        if (x >= kx - kKnobSpacing / 2 && x < kx + kKnobSpacing / 2) {
            return k;
        }
    }
    return -1;
}

void PedalView::OpenSlider(SlotBoard &board, int slot, int knob) {
    BaseEffectModule *effect = board.GetEffectAt(slot);
    if (effect == nullptr || knob < 0 || knob >= KnobCount(effect)) {
        return;
    }
    m_slider.open = true;
    m_slider.effect = effect;
    m_slider.param = knob;
    m_slider.value = ParameterMagnitude(effect, knob);
    m_slider.barDrawn = false; // drawn by the next Update()
}

void PedalView::CloseSlider() { m_slider.open = false; }

PedalView::SliderHit PedalView::SliderHitAt(int x, int y) const {
    if (!m_slider.open || y > kBarBottom + 8) {
        return SliderHit::None;
    }
    if (x >= kMinusX0 - 6 && x <= kMinusX1 + 6) {
        return SliderHit::Minus;
    }
    if (x >= kPlusX0 - 6 && x <= kPlusX1 + 6) {
        return SliderHit::Plus;
    }
    if (x >= kDoneX0 - 6) {
        return SliderHit::Done;
    }
    if (x >= kTrackX0 - 16 && x <= kTrackX1 + 16) {
        return SliderHit::Track;
    }
    return SliderHit::None;
}

float PedalView::TrackValueAt(int x) const { return Clamp01((float)(x - kTrackX0) / (float)(kTrackX1 - kTrackX0)); }

float PedalView::SetSliderValue(float value) {
    m_slider.value = Clamp01(value);
    return m_slider.value;
}

float PedalView::StepSlider(int direction, float fineStep) {
    BaseEffectModule *effect = m_slider.effect;
    if (!m_slider.open || effect == nullptr) {
        return m_slider.value;
    }
    switch (effect->GetParameterType(m_slider.param)) {
    case ParameterValueType::Bool:
        return SetSliderValue(direction > 0 ? 1.0f : 0.0f);
    case ParameterValueType::Binned: {
        const int count = effect->GetParameterBinCount(m_slider.param);
        if (count <= 0) {
            return m_slider.value;
        }
        int bin = (int)(m_slider.value * count) + direction; // 0-based
        bin = bin < 0 ? 0 : (bin >= count ? count - 1 : bin);
        return SetSliderValue((bin + 0.5f) / count);
    }
    default:
        return SetSliderValue(m_slider.value + direction * fineStep);
    }
}

} // namespace bkshepherd
