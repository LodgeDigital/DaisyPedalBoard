#!/usr/bin/env python3
"""Packs assets/splash.png into splash_data.h for the pedal's program.

Run from the Pedalboard folder: python3 tools/make_splash.py   (needs pillow and numpy)

The background is a plain round glow, so only its colours and radii are stored and the pedal draws
it as circles. The lettering and the logo are stored as four rectangles, one after the other,
RGB565 with 0 meaning "background here", squeezed with raw deflate (splash.cpp unpacks it).
"""
import math
import zlib

import numpy as np
from PIL import Image

CX, CY = 1050, 200  # centre of the glow, as in splash_source.html
RADIUS = math.hypot(CX, CY)
STOPS = [(0.0, (0x1C, 0x20, 0x27)), (0.32, (0x0B, 0x0C, 0x0F)), (0.70, (0x05, 0x06, 0x07)), (1.0, (0x05, 0x06, 0x07))]
# The logo (the last box) and the glow behind it sit this much lower on the pedal than in the picture, centred in
# the space under the line of writing at the top right.
LOGO_DOWN = 12
BOXES = [(82, 84, 822, 172), (82, 172, 340, 258), (80, 286, 646, 336), (884, 50, 1216, 368)]  # x0, y0, x1, y1


def glow(t):
    for (t0, c0), (t1, c1) in zip(STOPS, STOPS[1:]):
        if t <= t1:
            f = (t - t0) / (t1 - t0)
            return [a + (b - a) * f for a, b in zip(c0, c1)]
    return list(STOPS[-1][1])


def rgb565(rgb):
    r, g, b = [np.minimum(np.asarray(v), 255) for v in rgb]
    return (np.round(r * 31 / 255).astype(int) << 11) | (np.round(g * 63 / 255).astype(int) << 5) | np.round(b * 31 / 255).astype(int)


image = np.array(Image.open("assets/splash.png").convert("RGB")).astype(int)
assert image.shape == (400, 1280, 3)
yy, xx = np.mgrid[0:400, 0:1280]
radius = np.hypot(xx - CX, yy - CY)
table = np.array([glow(min(1.0, r / RADIUS)) for r in range(int(RADIUS) + 2)])
background = table[np.minimum(np.round(radius).astype(int), len(table) - 1)]
difference = np.abs(image - background).max(axis=2)
drawn = difference > 3

inside = np.zeros((400, 1280), bool)
for x0, y0, x1, y1 in BOXES:
    inside[y0:y1, x0:x1] = True
assert difference[~inside].max() < 8, "something in the picture lies outside the boxes"  # (a trace of shadow is fine)

# Rings from the outside in: each colour's outer radius.
bands = []
for r in range(len(table) - 1, -1, -1):
    c = int(rgb565(table[r]))
    if not bands or bands[-1][1] != c:
        bands.append((r, c))

pixels = rgb565(image.transpose(2, 0, 1))
pixels = np.where(drawn, np.maximum(pixels, 1), 0).astype("<u2")
raw = b"".join(pixels[y0:y1, x0:x1].tobytes() for x0, y0, x1, y1 in BOXES)
packer = zlib.compressobj(9, zlib.DEFLATED, -15)
data = packer.compress(raw) + packer.flush()

with open("splash_data.h", "w") as f:
    f.write("// Made by tools/make_splash.py from assets/splash.png. Do not edit.\n#pragma once\n#include <stdint.h>\n\n")
    f.write("namespace splash_data {\n\n")
    f.write(f"constexpr int kCx = {CX}, kCy = {CY + LOGO_DOWN}; // centre of the glow\n")
    f.write("struct Band {\n    int16_t radius;\n    uint16_t color;\n};\n")
    f.write("constexpr Band kBands[] = {" + ", ".join(f"{{{r}, 0x{c:04X}}}" for r, c in bands) + "}; // outside in\n")
    f.write("struct Box {\n    int16_t x, y, w, h;\n};\n")
    f.write("constexpr Box kBoxes[] = {" + ", ".join(f"{{{x0}, {y0 + (LOGO_DOWN if i == len(BOXES) - 1 else 0)}, {x1 - x0}, {y1 - y0}}}" for i, (x0, y0, x1, y1) in enumerate(BOXES)) + "};\n")
    f.write(f"constexpr uint32_t kUnpackedBytes = {len(raw)};\n")
    f.write(f"constexpr uint8_t kPacked[{len(data)}] = {{\n")
    for i in range(0, len(data), 24):
        f.write("    " + ", ".join(str(b) for b in data[i : i + 24]) + ",\n")
    f.write("};\n\n} // namespace splash_data\n")
print(len(bands), "rings,", len(data), "bytes")
