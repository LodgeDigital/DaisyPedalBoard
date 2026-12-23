#include "splash.h"
#include "build_date.h"
#include "daisy_seed.h"
#include "inflate.h"
#include "screen.h"
#include "splash_data.h"
#include <stdio.h>

namespace bkshepherd::splash {
namespace {

static uint16_t DSY_SDRAM_BSS s_pixels[splash_data::kUnpackedBytes / 2];
constexpr int kBandCount = sizeof(splash_data::kBands) / sizeof(splash_data::kBands[0]);

// The background colour at a point.
uint16_t Glow(int x, int y) {
    const int dx = x - splash_data::kCx, dy = y - splash_data::kCy, r2 = dx * dx + dy * dy;
    int band = 0;
    while (band + 1 < kBandCount && r2 <= splash_data::kBands[band + 1].radius * splash_data::kBands[band + 1].radius) {
        band++;
    }
    return splash_data::kBands[band].color;
}

// The big circles reach well past the edges of the screen, which the controller should cut off. Look at
// a few points to be sure it did.
bool GlowIsRight() {
    for (int y = 5; y < screen::kHeight; y += 130) {
        for (int x = 5; x < screen::kWidth; x += 127) {
            // Next to the edge of a ring the two may round differently: only look where they can't.
            const uint16_t c = Glow(x, y);
            if (Glow(x - 3, y) == c && Glow(x + 3, y) == c && Glow(x, y - 3) == c && Glow(x, y + 3) == c &&
                screen::ReadPixel(1, x, y) != c) {
                return false;
            }
        }
    }
    return true;
}

// The line at the top right, in line with the logo's edge.
constexpr int kLineRight = 1200, kLineY = 18, kLineGap = 28;
constexpr const char *kUpdate = "Update";

void DrawLine(bool glow) {
    char version[32];
    snprintf(version, sizeof(version), "Firmware v%s", kVersion);
    const int updateX = kLineRight - screen::TextWidth(kUpdate, 1), versionX = updateX - kLineGap - screen::TextWidth(version, 1);
    // The glow hardly changes over so small an area, so one colour does for each word.
    screen::Text(versionX, kLineY, version, 1, screen::kGrey, glow ? Glow((versionX + updateX - kLineGap) / 2, kLineY + 10) : screen::kBlack);
    screen::Text(updateX, kLineY, kUpdate, 1, screen::kWhite, glow ? Glow((updateX + kLineRight) / 2, kLineY + 10) : screen::kBlack);
}

} // namespace

bool UpdateAt(int x, int y) { return x >= kLineRight - screen::TextWidth(kUpdate, 1) - 60 && y < 70; }

void Show() {
    if (!Inflate(splash_data::kPacked, sizeof(splash_data::kPacked), (uint8_t *)s_pixels, sizeof(s_pixels))) {
        return;
    }
    screen::DrawToPage(1);
    screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, splash_data::kBands[0].color);
    for (int band = 1; band < kBandCount; band++) {
        screen::FillCircle(splash_data::kCx, splash_data::kCy, splash_data::kBands[band].radius, splash_data::kBands[band].color);
    }
    bool glow = GlowIsRight();
    if (!glow) {
        screen::DrawToPage(1);
        screen::Fill(0, 0, screen::kWidth - 1, screen::kHeight - 1, screen::kBlack); // plain black instead
    }
    screen::DrawToPage(1); // reading pixels leaves it on the screen itself
    uint16_t *pixels = s_pixels;
    for (const splash_data::Box &box : splash_data::kBoxes) {
        for (int i = 0; i < box.w * box.h; i++) {
            if (pixels[i] == 0 && glow) {
                pixels[i] = Glow(box.x + i % box.w, box.y + i / box.w);
            }
        }
        screen::WritePixels(box.x, box.y, box.w, box.h, pixels);
        pixels += box.w * box.h;
    }
    DrawLine(glow);
    screen::DrawToPage(0);
    screen::CopyRect(1, 0, 0, screen::kWidth - 1, screen::kHeight - 1, 0, 0, 0);
}

} // namespace bkshepherd::splash
