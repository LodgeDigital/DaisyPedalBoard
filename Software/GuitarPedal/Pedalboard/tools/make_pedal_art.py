"""Shaded compact-pedal artwork for the pedal screen.

Usage: python3 make_pedal_art.py OUT_DIR [all]
Writes board_mockup.png (five pedals as the board shows them) and one PNG per pedal; with `all`,
every menu effect (pedals/NN_name.png) and a contact sheet all_pedals.png.

How it is drawn: every part (painted body, recessed name plate, metal footplate, rubber pad,
screws, knobs) is described as a height map plus a surface colour and shine. The height map gives
surface normals, which are lit by one light from the top left (diffuse plus a glossy highlight),
with soft ambient occlusion in the corners and cast shadows under raised parts. Text is printed on
afterwards. Rendered 3x larger and scaled down for smooth edges.

Layout matches pedal_view.cpp: card 236 x 297, LED at y 20, knobs at y 62 (r 22), labels at y 99,
name plate y 117-171, footplate y 180-288 (relative to the card's top-left).
Generic compact-pedal styling of our own: no brand names or logos.
"""
import os
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

S = 3  # supersampling
W, H = 236, 297
MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
SANS = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
LIGHT = np.array([-0.45, -0.65, 0.62])
LIGHT = LIGHT / np.linalg.norm(LIGHT)


def rrect_mask(x0, y0, x1, y1, r):
    m = Image.new("L", (W * S, H * S), 0)
    ImageDraw.Draw(m).rounded_rectangle((x0 * S, y0 * S, x1 * S, y1 * S), radius=r * S, fill=255)
    return np.asarray(m) > 127


def ellipse_mask(cx, cy, r):
    m = Image.new("L", (W * S, H * S), 0)
    ImageDraw.Draw(m).ellipse(((cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S), fill=255)
    return np.asarray(m) > 127


def bevel(mask, width):
    """0 at the edge of the mask rising smoothly to 1 at `width` pixels (unscaled) inside."""
    d = ndimage.distance_transform_edt(mask) / (width * S)
    t = np.clip(d, 0, 1)
    return t * t * (3 - 2 * t)


class Surface:
    def __init__(self):
        self.h = np.zeros((H * S, W * S))
        self.albedo = np.zeros((H * S, W * S, 3))
        self.spec = np.zeros((H * S, W * S))
        self.shine = np.full((H * S, W * S), 30.0)

    def paint(self, mask, color, spec, shine):
        c = np.array(color, dtype=float) / 255.0
        self.albedo[mask] = c if np.ndim(color) == 1 else color[mask]
        self.spec[mask] = spec
        self.shine[mask] = shine

    def shadow(self, mask, dx, dy, blur, strength):
        """Soft shadow cast by a raised part onto what is around it."""
        m = ndimage.shift(mask.astype(float), (dy * S, dx * S), order=0)
        m = ndimage.gaussian_filter(m, blur * S)
        self.albedo *= (1 - strength * m * (~mask))[:, :, None]

    def render(self):
        gy, gx = np.gradient(self.h)
        n = np.dstack((-gx, -gy, np.ones_like(self.h)))
        n /= np.linalg.norm(n, axis=2, keepdims=True)
        diff = np.clip(n @ LIGHT, 0, 1)
        half = LIGHT + np.array([0, 0, 1.0])
        half /= np.linalg.norm(half)
        spec = np.clip(n @ half, 0, 1) ** self.shine * self.spec
        # Ambient occlusion: darker where the surface sits below its surroundings.
        ao = np.clip(1 - (ndimage.gaussian_filter(self.h, 6 * S) - self.h) * 0.06 / S, 0.55, 1)
        rgb = self.albedo * (0.45 + 0.9 * diff)[:, :, None] * ao[:, :, None] + spec[:, :, None]
        return Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8), "RGB")


def body_surface(color, knobs):
    s = Surface()
    yy, xx = np.mgrid[0:H * S, 0:W * S] / S
    body = rrect_mask(0, 0, W - 1, H - 1, 14)
    s.h += bevel(body, 7) * 6 * S
    # Painted metal: slightly lighter towards the top (sky light), a little grain.
    grad = (1.08 - 0.16 * yy / H)[:, :, None]
    grain = np.random.default_rng(2).normal(0, 0.012, (H * S, W * S, 1))
    paint = np.clip(np.array(color) / 255.0 * grad + grain, 0, 1)
    s.paint(body, paint, 0.55, 60)

    # Name plate: a black plate set into the body.
    plate = rrect_mask(10, 117, W - 11, 171, 6)
    s.h -= bevel(plate, 2.5) * 3 * S
    s.paint(plate, (14, 14, 17), 0.35, 25)
    for rx in (17, W - 18):
        for ry in (123, 165):
            r = ellipse_mask(rx, ry, 2.2)
            s.h += np.where(r, bevel(r, 2) * 1.5 * S, 0)
            s.paint(r, (120, 120, 126), 0.8, 40)

    # Footplate: raised brushed metal, with a recessed ribbed rubber pad.
    foot = rrect_mask(10, 180, W - 11, 288, 8)
    s.shadow(foot, 2, 3, 3, 0.55)
    s.h += np.where(foot, bevel(foot, 3) * 5 * S, 0)
    streaks = ndimage.gaussian_filter(np.random.default_rng(3).normal(0, 1, (H * S, W * S)), (0.4 * S, 18 * S))
    metal = np.clip(0.66 + streaks[:, :, None] * 0.25 - 0.10 * (yy[:, :, None] - 180) / 108, 0, 1) * np.array([1.0, 1.0, 1.03])
    s.paint(foot, metal, 0.9, 35)
    pad = rrect_mask(20, 190, W - 21, 254, 4)
    ribs = 0.5 + 0.5 * np.sin((yy - 190) / 9.0 * 2 * np.pi)
    s.h -= np.where(pad, bevel(pad, 2) * 2.5 * S - ribs * 1.6 * S, 0)
    s.paint(pad, (30, 30, 33), 0.25, 12)
    for sx in (19, W - 20):
        sc = ellipse_mask(sx, 275, 5)
        s.h += np.where(sc, bevel(sc, 3) * 2 * S, 0)
        s.paint(sc, (150, 150, 156), 0.9, 40)
        slot = sc & (np.abs(yy - 275) < 0.8) & (np.abs(xx - sx) < 3.5)
        s.h -= np.where(slot, 1.2 * S, 0)

    # LED bezel: a chrome ring
    ring = ellipse_mask(W // 2, 20, 11) & ~ellipse_mask(W // 2, 20, 8)
    s.shadow(ellipse_mask(W // 2, 20, 11), 1, 2, 1.5, 0.5)
    s.h += np.where(ring, 2 * S, 0)
    s.paint(ring, (170, 170, 176), 0.9, 50)
    lens = ellipse_mask(W // 2, 20, 8)
    s.paint(lens, (70, 8, 8), 0.0, 10)

    # Knobs (drawn live in the firmware; here for the mockup): knurled skirt, domed cap.
    for kx, value in knobs:
        outer = ellipse_mask(kx, 62, 22)
        s.shadow(outer, 3, 4, 3, 0.7)
        ang = np.arctan2(yy - 62, xx - kx)
        knurl = 0.5 + 0.5 * np.cos(ang * 36)
        skirt = outer & ~ellipse_mask(kx, 62, 16.5)
        s.h += np.where(outer, bevel(outer, 2) * 9 * S, 0) + np.where(skirt, knurl * 0.8 * S, 0)
        s.paint(outer, (24, 24, 26), 0.6, 30)
        cap = ellipse_mask(kx, 62, 16)
        rr = np.sqrt((xx - kx) ** 2 + (yy - 62) ** 2) / 16
        s.h += np.where(cap, (np.sqrt(np.clip(1 - rr ** 2, 0, 1)) * 3 + 1) * S, 0)
        s.paint(cap, (34, 34, 37), 0.9, 45)
        a = np.radians(-135 + 270 * value)
        px, py = np.sin(a), -np.cos(a)
        t = (xx - kx) * px + (yy - 62) * py
        perp = np.abs((xx - kx) * py - (yy - 62) * px)
        pointer = cap & (perp < 1.8) & (t > 3) & (t < 14.5)
        s.paint(pointer, (245, 245, 245), 0.4, 20)
    return s


def led(img, on):
    d = ImageDraw.Draw(img)
    cx, cy = W // 2 * S, 20 * S
    if on:
        glow = Image.new("L", img.size, 0)
        ImageDraw.Draw(glow).ellipse((cx - 20 * S, cy - 20 * S, cx + 20 * S, cy + 20 * S), fill=230)
        glow = Image.fromarray(ndimage.gaussian_filter(np.asarray(glow).astype(float), 6 * S).astype(np.uint8))
        img.paste(Image.new("RGB", img.size, (255, 70, 50)), (0, 0), glow)
        d = ImageDraw.Draw(img)
        d.ellipse((cx - 8 * S, cy - 8 * S, cx + 8 * S, cy + 8 * S), fill=(255, 30, 20))
        d.ellipse((cx - 5 * S, cy - 5 * S, cx + 3 * S, cy + 3 * S), fill=(255, 235, 225))
    else:
        d.ellipse((cx - 3 * S, cy - 5 * S, cx, cy - 2 * S), fill=(160, 70, 70))  # glint on the dark lens
    return img


def card(name, color, dark_text, knobs, on, slot):
    n = len(knobs)
    kx = [W // 2 + int((k - (n - 1) / 2) * 58) for k in range(n)]
    img = body_surface(color, [(x, v) for x, (_, v) in zip(kx, knobs)]).render()
    img = led(img, on)
    d = ImageDraw.Draw(img)
    ink = (20, 20, 20) if dark_text else (240, 240, 240)
    f = ImageFont.truetype(MONO, 15 * S)
    for x, (lab, _) in zip(kx, knobs):
        d.text((x * S, 99 * S), lab, font=f, fill=ink, anchor="mm")
    size = 34  # as big as fits inside the name plate
    while size > 16 and ImageFont.truetype(SANS, size * S).getlength(name.upper()) > (W - 44) * S:
        size -= 1
    d.text((W // 2 * S, 144 * S), name.upper(), font=ImageFont.truetype(SANS, size * S), fill=(245, 245, 245), anchor="mm")
    d.text((W // 2 * S, 275 * S), str(slot), font=ImageFont.truetype(MONO, 14 * S), fill=(30, 30, 34), anchor="mm")
    return img.resize((W, H), Image.LANCZOS)


PEDALS = [
    ("Comp", (70, 170, 230), True, [("Level", .6), ("Ratio", .4), ("Thresh", .5), ("Attack", .3)], False),
    ("Overdrive", (240, 200, 0), True, [("Drive", .7), ("Level", .5)], True),
    ("Chorus", (23, 142, 148), False, [("Wet", .5), ("Delay", .3), ("Rate", .4), ("Depth", .6)], False),
    ("Delay", (225, 225, 225), True, [("Time", .4), ("Fdbk", .35), ("Mix", .5), ("Mode", 0)], True),
    ("Reverb", (73, 187, 91), True, [("Time", .6), ("Damp", .5), ("Mix", .4)], True),
]

# Every effect in the menu, in menu order: name, colour and text colour as in pedal_view.cpp kLooks,
# first four knob labels as KnobLabel() shortens them.
ALL = [
    ("Boost", (235, 36, 41), False, ["Gain"]),
    ("Overdrive", (240, 200, 0), True, ["Drive", "Level"]),
    ("Distortion", (255, 140, 0), True, ["Level", "Gain", "Tone", "Type"]),
    ("Metal", (110, 110, 110), False, ["Gain", "Level", "Low", "Mid"]),
    ("Crusher", (200, 60, 160), False, ["Level", "Bits", "Rate", "Track"]),
    ("Comp", (70, 170, 230), True, ["Level", "Ratio", "Thresh", "Attack"]),
    ("Noise Gate", (70, 70, 90), False, ["Thresh", "Attack", "Rel", "Hold"]),
    ("GraphicEQ", (210, 210, 210), True, ["100", "200", "400", "800"]),
    ("ParaEQ", (180, 180, 200), True, ["Low Hz", "Mid Hz", "Hi Hz", "Low dB"]),
    ("Wah", (120, 30, 45), False, ["Pos", "Q", "Range", "Mode"]),
    ("Chorus", (23, 142, 148), False, ["Wet", "Delay", "Rate", "Depth"]),
    ("Phaser", (239, 101, 29), True, ["Mix", "Rate", "Depth", "Fdbk"]),
    ("Flanger", (150, 90, 200), False, ["Mix", "Manual", "Rate", "Depth"]),
    ("Tremolo", (60, 90, 200), False, ["Wave", "Depth", "Freq", "Shape"]),
    ("Harm Trem", (90, 120, 220), False, ["Speed", "Depth"]),
    ("AutoPan", (225, 89, 174), False, ["Wet", "Shape", "Rate", "Stereo"]),
    ("Chopper", (200, 200, 60), True, ["Wet", "Tempo", "Duty", "Patt"]),
    ("Delay", (225, 225, 225), True, ["Time", "Fdbk", "Mix", "Mode"]),
    ("Multi Delay", (200, 200, 255), True, ["Wet", "Left", "Right", "Fdbk"]),
    ("Tape Delay", (150, 110, 70), False, ["Time", "Mix", "Repeat", "Mode"]),
    ("Dual Echo", (100, 200, 220), True, ["Time", "Fdbk", "Level", "Depth"]),
    ("GranDelay", (130, 100, 200), False, ["Size", "Mix", "Pitch", "Spread"]),
    ("Reverb", (73, 187, 91), True, ["Time", "Damp", "Mix"]),
    ("Pitch", (60, 60, 180), False, ["Semi", "XFade", "Dir", "Mode"]),
]


def render_all(out):
    """Every effect, knobs at half way, LED off: one PNG each plus a contact sheet."""
    os.makedirs(os.path.join(out, "pedals"), exist_ok=True)
    cols = 6
    rows = (len(ALL) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (W + 12) + 12, rows * (H + 12) + 12), (0, 0, 0))
    for i, (name, color, dark, labels) in enumerate(ALL):
        c = card(name, color, dark, [(lab, 0.5) for lab in labels], False, (i % 5) + 1)
        c.save(os.path.join(out, "pedals", "%02d_%s.png" % (i, name.lower().replace(" ", "_"))))
        sheet.paste(c, (12 + (i % cols) * (W + 12), 12 + (i // cols) * (H + 12)))
    sheet.save(os.path.join(out, "all_pedals.png"))


def text_masks(path):
    """pedal_art_text.h: anti-aliased lettering for the Seed's pictures (pedal_art.cpp draws the
    bodies). Names in DejaVu Sans Bold, as big as fits on the plate; knob labels in DejaVu Sans Mono
    Bold 15. Each mask is 4-bit coverage, run-length coded: byte = (alpha << 4) | (run - 1)."""
    def rle(img):
        a = (np.asarray(img).astype(np.int32) * 15 + 127) // 255
        out, flat, i = [], a.flatten(), 0
        while i < len(flat):
            v, n = flat[i], 1
            while i + n < len(flat) and flat[i + n] == v and n < 16:
                n += 1
            out.append((v << 4) | (n - 1))
            i += n
        return out

    def mask(text, font):
        box = font.getbbox(text, anchor="mm")
        w, h = box[2] - box[0] + 2, box[3] - box[1] + 2
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((w / 2, h / 2), text, font=font, fill=255, anchor="mm")
        return im, w, h

    lines = ["// Generated by tools/make_pedal_art.py OUT_DIR text. Do not edit.", "#pragma once", "#include <stdint.h>", "",
             "namespace pedal_art {", "struct TextMask {", "    const char *text;", "    int16_t w, h;   // size; drawn centred on a point",
             "    const uint8_t *rle; // (alpha << 4) | (run - 1), alpha 0..15", "};", ""]
    names, labels = [], set()
    for name, _, _, labs in ALL:
        names.append(name)
        labels.update(labs)
    for kind, items in (("Name", names), ("Label", sorted(labels))):
        entries = []
        for idx, text in enumerate(items):
            if kind == "Name":
                size = 34
                while size > 16 and ImageFont.truetype(SANS, size).getlength(text.upper()) > W - 44:
                    size -= 1
                im, w, h = mask(text.upper(), ImageFont.truetype(SANS, size))
            else:
                im, w, h = mask(text, ImageFont.truetype(MONO, 15))
            data = rle(im)
            var = "k%sRle%d" % (kind, idx)
            lines.append("static const uint8_t %s[%d] = {%s};" % (var, len(data), ", ".join(str(v) for v in data)))
            entries.append('    {"%s", %d, %d, %s},' % (text, w, h, var))
        lines.append("static const TextMask k%ss[] = {" % kind)
        lines += entries
        lines.append("};")
        lines.append("static const int k%sCount = %d;" % (kind, len(items)))
        lines.append("")
    lines += ["struct Body {", "    const char *name; // as GetName() returns it", "    uint8_t r, g, b;", "    bool darkText; // knob labels in black, not white", "};", "static const Body kBodies[] = {"]
    for name, (r, g, b), dark, _ in ALL:
        lines.append('    {"%s", %d, %d, %d, %s},' % (name, r, g, b, "true" if dark else "false"))
    lines += ["};", "static const int kBodyCount = %d;" % len(ALL), ""]
    lines.append("} // namespace pedal_art")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    if len(sys.argv) > 2 and sys.argv[2] == "header":
        # Bench test: one pedal (Overdrive, knobs half way, LED off) as an RGB565 C array.
        img = card("Overdrive", (240, 200, 0), True, [("Drive", .5), ("Level", .5)], False, 2)
        a = np.asarray(img).astype(np.uint16)
        px = ((a[:, :, 0] >> 3) << 11) | ((a[:, :, 1] >> 2) << 5) | (a[:, :, 2] >> 3)
        with open(os.path.join(out, "art_test_overdrive.h"), "w") as f:
            f.write("// Generated by tools/make_pedal_art.py OUT header. Do not edit.\n#pragma once\n#include <stdint.h>\n")
            f.write("static const int kArtTestW = %d, kArtTestH = %d;\n" % (W, H))
            f.write("static const uint16_t kArtTestPixels[%d] = {\n" % (W * H))
            flat = px.flatten()
            for i in range(0, len(flat), 16):
                f.write("    " + ", ".join("0x%04X" % v for v in flat[i:i + 16]) + ",\n")
            f.write("};\n")
        sys.exit(0)
    if len(sys.argv) > 2 and sys.argv[2] == "text":
        text_masks(os.path.join(out, "pedal_art_text.h"))
        sys.exit(0)
    if len(sys.argv) > 2 and sys.argv[2] == "all":
        render_all(out)
        sys.exit(0)
    board = Image.new("RGB", (1280, 400), (0, 0, 0))
    d = ImageDraw.Draw(board)
    d.text((16, 14), "MULTI BORKER 5000", font=ImageFont.truetype(MONO, 36), fill="white")
    d.rectangle((1010, 10, 1264, 56), fill=(70, 70, 70))
    d.text((1120, 33), "CHOOSE PEDALS", font=ImageFont.truetype(MONO, 20), fill="white", anchor="mm")
    d.polygon([(1206, 29), (1220, 29), (1213, 37)], fill="white")
    for i, p in enumerate(PEDALS):
        c = card(*p, slot=i + 1)
        board.paste(c, (16 + i * 252, 76))
        c.save(os.path.join(out, "pedal_%s.png" % p[0].lower()))
    d.text((1264, 386), "CPU 21%", font=ImageFont.truetype(MONO, 11), fill=(120, 120, 120), anchor="ra")
    board.save(os.path.join(out, "board_mockup.png"))
