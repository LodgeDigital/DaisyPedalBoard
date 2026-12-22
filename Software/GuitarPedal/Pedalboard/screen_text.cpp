// Smooth text for the pedal screen. The letters are drawn here from their outlines (screen_font.h):
// each pixel gets the share of it that the letter covers, so edges come out soft instead of jagged,
// at any size. Uses only screen::WritePixels and screen::Fill, so the host tests draw the same text.
#include "daisy_seed.h"
#include "screen.h"
#include "screen_font.h"
#include <math.h>
#include <string.h>

namespace screen {

namespace {

// A text size: the cell each letter sits in, the baseline's row in it, and the height of a capital.
// A whole number of rows for the capitals keeps their tops and bottoms sharp.
struct Size {
    int w, h, baseline, cap;
};
constexpr Size kNormal = {12, 20, 16, 13};
constexpr Size kSmall = {7, 13, 10, 8};
constexpr Size kLarge = {16, 32, 25, 19};
constexpr Size kLabel = {9, 18, 14, 11};

constexpr int kMaxScale = 5;
constexpr int kMaxW = 16 * kMaxScale, kMaxH = 32 * kMaxScale;

float DSY_SDRAM_BSS s_edge[kMaxH][kMaxW + 2]; // one letter: see AddLine
uint16_t DSY_SDRAM_BSS s_pixels[kWidth * kMaxH]; // the line of text, ready to send

// Adds one straight piece of outline to s_edge. Each cell holds how much the covered share changes
// from the pixel to its left, so a running total along the row gives every pixel's coverage.
void AddLine(float x0, float y0, float x1, float y1, int w, int h) {
    if (y0 == y1) {
        return;
    }
    const float direction = y0 < y1 ? 1.0f : -1.0f;
    if (y0 > y1) {
        float t = x0;
        x0 = x1;
        x1 = t;
        t = y0;
        y0 = y1;
        y1 = t;
    }
    const float slope = (x1 - x0) / (y1 - y0);
    const int first = y0 > 0.0f ? (int)y0 : 0;
    for (int row = first; row < h && (float)row < y1; row++) {
        const float top = y0 > (float)row ? y0 : (float)row, bottom = y1 < (float)(row + 1) ? y1 : (float)(row + 1);
        const float amount = (bottom - top) * direction;
        float a = x0 + (top - y0) * slope, b = x0 + (bottom - y0) * slope;
        if (a > b) {
            const float t = a;
            a = b;
            b = t;
        }
        a = a < 0.0f ? 0.0f : (a > (float)w ? (float)w : a);
        b = b < 0.0f ? 0.0f : (b > (float)w ? (float)w : b);
        float *cell = s_edge[row];
        const int ia = (int)a, ib = (int)b;
        if (ia == ib) { // within one pixel: covered from the middle of the line rightwards
            const float right = 1.0f - ((a + b) * 0.5f - (float)ia);
            cell[ia] += amount * right;
            cell[ia + 1] += amount * (1.0f - right);
            continue;
        }
        // Across several pixels: `covered` is the share of each pixel to the right of the line.
        const float perX = 1.0f / (b - a);
        float before = 0.0f;
        for (int x = ia; x <= ib; x++) {
            const float from = a > (float)x ? a : (float)x, to = b < (float)(x + 1) ? b : (float)(x + 1);
            const float passed = (from - a) * perX, step = (to - from) * perX;
            const float covered = passed + step * ((float)(x + 1) - (from + to) * 0.5f);
            cell[x] += amount * (covered - before);
            before = covered;
        }
        cell[ib + 1] += amount * (1.0f - before);
    }
}

void AddCurve(float x0, float y0, float cx, float cy, float x1, float y1, int w, int h) {
    // Short straight pieces, more of them the further the curve bows out.
    const float bow = fabsf(x0 - 2.0f * cx + x1) + fabsf(y0 - 2.0f * cy + y1);
    const int steps = 1 + (int)sqrtf(bow * 2.0f);
    float px = x0, py = y0;
    for (int i = 1; i <= steps; i++) {
        const float t = (float)i / (float)steps, u = 1.0f - t;
        const float x = u * u * x0 + 2.0f * u * t * cx + t * t * x1, y = u * u * y0 + 2.0f * u * t * cy + t * t * y1;
        AddLine(px, py, x, y, w, h);
        px = x;
        py = y;
    }
}

// Fills s_edge with one letter's outline in a w x h cell.
void AddGlyph(char c, const Size &size, int scale) {
    const int w = size.w * scale, h = size.h * scale;
    for (int row = 0; row < h; row++) {
        memset(s_edge[row], 0, (w + 2) * sizeof(float));
    }
    const float unit = (float)(size.cap * scale) / (float)kGlyphCapHeight;
    const float left = ((float)w - (float)kGlyphAdvance * unit) * 0.5f, base = (float)(size.baseline * scale);
    const int end = kGlyphStart[c - kGlyphFirst + 1];
    int i = kGlyphStart[c - kGlyphFirst];
    while (i < end) {
        // One contour. It starts on an on-curve point; two control points in a row have an unstored
        // on-curve point halfway between them.
        const float startX = left + (float)(kGlyphPoint[i][0] >> kGlyphXShift) * unit, startY = base - (float)kGlyphPoint[i][1] * unit;
        float x = startX, y = startY, cx = 0.0f, cy = 0.0f;
        bool control = false, last = (kGlyphPoint[i][0] & kGlyphEnd) != 0;
        while (!last) {
            i++;
            const int16_t *p = kGlyphPoint[i];
            last = (p[0] & kGlyphEnd) != 0;
            const float nx = left + (float)(p[0] >> kGlyphXShift) * unit, ny = base - (float)p[1] * unit;
            if (p[0] & kGlyphOn) {
                control ? AddCurve(x, y, cx, cy, nx, ny, w, h) : AddLine(x, y, nx, ny, w, h);
                x = nx;
                y = ny;
                control = false;
                continue;
            }
            if (control) {
                const float mx = (cx + nx) * 0.5f, my = (cy + ny) * 0.5f;
                AddCurve(x, y, cx, cy, mx, my, w, h);
                x = mx;
                y = my;
            }
            cx = nx;
            cy = ny;
            control = true;
        }
        control ? AddCurve(x, y, cx, cy, startX, startY, w, h) : AddLine(x, y, startX, startY, w, h);
        i++;
    }
}

bool HasGlyph(char c) { return c >= kGlyphFirst && c <= kGlyphLast; }

uint16_t Mix(uint16_t from, uint16_t to, int share, int whole) {
    const auto part = [&](int shift, int mask) {
        const int a = (from >> shift) & mask, b = (to >> shift) & mask;
        return (uint16_t)((a * (whole - share) + b * share + whole / 2) / whole << shift);
    };
    return part(11, 31) | part(5, 63) | part(0, 31);
}

// Draws text on a plain background. With `hard`, only the letters' own pixels are drawn (no soft
// edges), for text over a picture, where there is no one colour to blend with.
void DrawText(const Size &size, int x, int y, const char *text, int scale, uint16_t color, uint16_t background, bool hard) {
    if (!Ready() || scale < 1 || scale > kMaxScale) {
        return;
    }
    // The rows that are used by these letters, and the columns that are on the screen.
    const int w = size.w * scale, h = size.h * scale;
    int length = 0, lowest = 32767, highest = -32768;
    for (const char *t = text; *t; t++, length++) {
        for (int i = HasGlyph(*t) ? kGlyphStart[*t - kGlyphFirst] : 0; HasGlyph(*t) && i < kGlyphStart[*t - kGlyphFirst + 1]; i++) {
            lowest = kGlyphPoint[i][1] < lowest ? kGlyphPoint[i][1] : lowest;
            highest = kGlyphPoint[i][1] > highest ? kGlyphPoint[i][1] : highest;
        }
    }
    if (highest < lowest) {
        return; // nothing but spaces
    }
    const float unit = (float)(size.cap * scale) / (float)kGlyphCapHeight;
    int row0 = (int)floorf((float)(size.baseline * scale) - (float)highest * unit + 0.01f);
    int row1 = (int)ceilf((float)(size.baseline * scale) - (float)lowest * unit - 0.01f);
    row0 = row0 < 0 ? 0 : row0;
    row1 = row1 > h ? h : row1;
    row0 = y + row0 < 0 ? -y : row0;
    row1 = y + row1 > kHeight ? kHeight - y : row1;
    const int x0 = x < 0 ? 0 : x, x1 = x + length * w > kWidth ? kWidth : x + length * w;
    const int boxW = x1 - x0, boxH = row1 - row0;
    if (boxW <= 0 || boxH <= 0) {
        return;
    }
    constexpr int kLevels = 64;
    uint16_t blend[kLevels + 1];
    for (int i = 0; i <= kLevels; i++) {
        blend[i] = Mix(background, color, i, kLevels);
    }
    if (!hard) {
        for (int i = 0; i < boxW * boxH; i++) {
            s_pixels[i] = background;
        }
    }
    for (int n = 0; n < length; n++) {
        const int gx = x + n * w;
        if (!HasGlyph(text[n]) || gx + w <= 0 || gx >= kWidth) {
            continue;
        }
        AddGlyph(text[n], size, scale);
        for (int row = row0; row < row1; row++) {
            float total = 0.0f;
            int run = -1; // where the current run of the letter's pixels began (hard edges)
            for (int col = 0; col < w; col++) {
                total += s_edge[row][col];
                const float covered = fabsf(total);
                const int level = covered >= 1.0f ? kLevels : (int)(covered * kLevels + 0.5f);
                const int px = gx + col;
                if (hard) {
                    const bool lit = level * 2 >= kLevels;
                    if (lit && run < 0) {
                        run = px;
                    } else if (!lit && run >= 0) {
                        Fill(run, y + row, px - 1, y + row, color);
                        run = -1;
                    }
                } else if (level > 0 && px >= x0 && px < x1) {
                    s_pixels[(row - row0) * boxW + px - x0] = blend[level];
                }
            }
            if (run >= 0) {
                Fill(run, y + row, gx + w - 1, y + row, color);
            }
        }
    }
    if (!hard) {
        WritePixels(x0, y + row0, boxW, boxH, s_pixels);
    }
}

int Length(const char *text) { return (int)strlen(text); }

} // namespace

int TextWidth(const char *text, int scale, bool small) { return Length(text) * (small ? kSmall.w : kNormal.w) * scale; }

void Text(int x, int y, const char *text, int scale, uint16_t color, uint16_t background, bool small) {
    DrawText(small ? kSmall : kNormal, x, y, text, scale, color, background, false);
}

void TextCentered(int cx, int y, const char *text, int scale, uint16_t color, uint16_t background, bool small) {
    Text(cx - TextWidth(text, scale, small) / 2, y, text, scale, color, background, small);
}

int TextLargeWidth(const char *text) { return Length(text) * kLarge.w; }

void TextLargeScaledCentered(int cx, int y, const char *text, int scale, uint16_t color, uint16_t background) {
    DrawText(kLarge, cx - TextLargeWidth(text) * scale / 2, y, text, scale, color, background, false);
}

void TextLargeCentered(int cx, int y, const char *text, uint16_t color, uint16_t background) {
    TextLargeScaledCentered(cx, y, text, 1, color, background);
}

void TextLabelCentered(int cx, int y, const char *text, uint16_t color, uint16_t background) {
    DrawText(kLabel, cx - Length(text) * kLabel.w / 2, y, text, 1, color, background, false);
}

void TextSmallOnPicture(int cx, int y, const char *text, uint16_t color) {
    DrawText(kSmall, cx - TextWidth(text, 1, true) / 2, y, text, 1, color, 0, true);
}

} // namespace screen
