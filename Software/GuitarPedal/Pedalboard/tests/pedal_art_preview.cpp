// Host preview of pedal_art: draws every pedal the Seed draws, as one PPM contact sheet, to compare
// with the approved mockups from tools/make_pedal_art.py.
// Build: g++ -O2 -std=gnu++20 tests/pedal_art_preview.cpp pedal_art.cpp -o /tmp/pedal_art_preview
#include "../pedal_art.h"
#include "../pedal_art_text.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char **argv) {
    using namespace pedal_art;
    const char *out = argc > 1 ? argv[1] : "/tmp/pedal_art.ppm";
    // Knob labels as the firmware shortens them (same list as the mockup generator).
    static const char *const kLabels[kBodyCount][4] = {
        {"Gain"}, {"Drive", "Level"}, {"Level", "Gain", "Tone", "Type"}, {"Gain", "Level", "Low", "Mid"},
        {"Level", "Bits", "Rate", "Track"}, {"Level", "Ratio", "Thresh", "Attack"}, {"Thresh", "Attack", "Rel", "Hold"},
        {"100", "200", "400", "800"}, {"Low Hz", "Mid Hz", "Hi Hz", "Low dB"}, {"Pos", "Q", "Range", "Mode"},
        {"Wet", "Delay", "Rate", "Depth"},
        {"Mix", "Rate", "Depth", "Fdbk"}, {"Mix", "Manual", "Rate", "Depth"}, {"Wave", "Depth", "Freq", "Shape"},
        {"Speed", "Depth"}, {"Wet", "Shape", "Rate", "Stereo"}, {"Wet", "Tempo", "Duty", "Patt"},
        {"Time", "Fdbk", "Mix", "Mode"}, {"Wet", "Left", "Right", "Fdbk"}, {"Time", "Mix", "Repeat", "Mode"},
        {"Time", "Fdbk", "Level", "Depth"}, {"Size", "Mix", "Pitch", "Spread"}, {"Time", "Damp", "Mix"},
        {"Semi", "XFade", "Dir", "Mode"},
    };
    const int cols = 6, rows = (kBodyCount + cols - 1) / cols, gap = 8;
    const int sw = cols * (kW + gap), sh = rows * (kH + gap);
    std::vector<unsigned char> sheet(sw * sh * 3, 0);
    std::vector<float> scratch(kScratchFloats);
    std::vector<uint16_t> px(kW * kH);
    long long total = 0;
    for (int i = 0; i < kBodyCount; i++) {
        int knobs = 0;
        while (knobs < 4 && kLabels[i][knobs] != nullptr) {
            knobs++;
        }
        // These three have exactly four knobs; every other pedal showing four has more.
        const bool expand = knobs == 4 && strcmp(kBodies[i].name, "Phaser") != 0 && strcmp(kBodies[i].name, "AutoPan") != 0 &&
                            strcmp(kBodies[i].name, "Chopper") != 0;
        const auto t0 = std::chrono::steady_clock::now();
        Card(kBodies[i].name, knobs, kLabels[i], expand, px.data(), scratch.data());
        total += std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        const int ox = (i % cols) * (kW + gap), oy = (i / cols) * (kH + gap);
        for (int y = 0; y < kH; y++) {
            for (int x = 0; x < kW; x++) {
                const uint16_t p = px[y * kW + x];
                unsigned char *d = &sheet[((oy + y) * sw + ox + x) * 3];
                d[0] = (p >> 11) << 3;
                d[1] = ((p >> 5) & 63) << 2;
                d[2] = (p & 31) << 3;
            }
        }
    }
    FILE *f = std::fopen(out, "wb");
    std::fprintf(f, "P6 %d %d 255\n", sw, sh);
    std::fwrite(sheet.data(), 1, sheet.size(), f);
    std::fclose(f);
    std::printf("%d pedals in %lld ms on this PC\n", kBodyCount, total);
}
