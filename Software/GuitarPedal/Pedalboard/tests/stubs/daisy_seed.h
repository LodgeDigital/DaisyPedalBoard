// Minimal stand-in for libDaisy's daisy_seed.h so the slot chain logic can be
// compiled and tested on a normal computer. It supplies only what
// base_effect_module.h/.cpp touch (the default DrawUI draws with a small slice of
// libDaisy's display API), plus the standard headers libDaisy normally pulls in.
// None of these do anything; the tests never draw.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#define FLT_FMT(n) "%d"
#define FLT_VAR3(x) static_cast<int>(x)

namespace daisy {
struct FontDef {};
static const FontDef Font_11x18 = {};
enum class Alignment { centered, bottomCentered };

struct Rectangle {
    int GetHeight() const { return 0; }
    int GetX() const { return 0; }
    int GetY() const { return 0; }
    int GetRight() const { return 0; }
    int GetBottom() const { return 0; }
    bool IsEmpty() const { return true; }
    Rectangle RemoveFromTop(int) { return *this; }
    Rectangle RemoveFromLeft(int) { return *this; }
    Rectangle RemoveFromRight(int) { return *this; }
    Rectangle WithSizeKeepingCenter(int, int) const { return *this; }
    Rectangle Translated(int, int) const { return *this; }
    Rectangle Reduced(int, int) const { return *this; }
};

struct OneBitGraphicsDisplay {
    void DrawLine(int, int, int, int, bool) {}
    void WriteStringAligned(const char *, const FontDef &, Rectangle, Alignment, bool) {}
};
} // namespace daisy
