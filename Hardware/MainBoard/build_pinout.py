"""Draws seed_pinout.svg and .png: what every Daisy Seed 3 pin does in this pedal. Checks each pin against the main board first.
Usage: python3 build_pinout.py   (needs KiCad's pcbnew for the check and rsvg-convert, cairosvg or Inkscape for the PNG)"""
import os, sys
here = os.path.dirname(os.path.abspath(__file__))
# kind: fill, line, text, name in the key
K = {"gnd": ("#D1D1D1", "#5E5E5E", "#2C2C2C", "Ground"), "pwr": ("#F7C1C1", "#A32D2D", "#501313", "Power"),
     "aud": ("#CECBF6", "#534AB7", "#26215C", "Audio"), "slot": ("#F5C4B3", "#993C1D", "#4A1B0C", "Slot footswitch"),
     "led": ("#FAC775", "#854F0B", "#412402", "Slot LED (all red)"), "pre": ("#F3B6D6", "#99286A", "#4B0F31", "Preset footswitch"),
     "foot": ("#9FE1CB", "#0F6E56", "#04342C", "Foot pedal"), "scr": ("#B5D4F4", "#185FA5", "#042C53", "Screen and touch"),
     "new": ("#D5EBA9", "#4F7A12", "#22380A", "New circuit board only"), "free": ("#EFEFEF", "#878787", "#444444", "Not used"),
     "bad": ("#FFFFFF", "#A32D2D", "#A32D2D", "Avoid (did not drive an LED)")}
# pin: (name, line 1, line 2, kind, net on the main board; None = not connected)
P = {1: ("D0", "Preset", "forward", "pre", "SW_NEXT"), 2: ("D1", "SSD2828", "SDI", "scr", "SSD_SDI"), 3: ("D2", "Touch", "RESET", "scr", "TOUCH_RESET"),
     4: ("D3", "Touch", "INT", "scr", "TOUCH_INT"), 5: ("D4", "Screen", "power on", "new", "SCREEN_ON"), 6: ("D5", "LT7683", "RESET", "scr", "LT_RESET"),
     7: ("D6", "SSD2828", "CS", "scr", "SSD_CS"), 8: ("D7", "LT7683", "CS", "scr", "LT_CS"), 9: ("D8", "LT7683", "SCLK", "scr", "LT_SCLK"),
     10: ("D9", "LT7683", "MISO", "scr", "LT_MISO"), 11: ("D10", "LT7683", "MOSI", "scr", "LT_MOSI"), 12: ("D11", "Touch", "SCL", "scr", "TOUCH_SCL"),
     13: ("D12", "Touch", "SDA", "scr", "TOUCH_SDA"), 14: ("D13", "SSD2828", "RESET", "scr", "SSD_RESET"), 15: ("D14", "Back-", "light", "scr", "BACKLIGHT"),
     16: ("IN L", "Guitar in", "(buffered)", "aud", "GUITAR_TO_SEED"), 17: ("IN R", "Not", "used", "free", None), 18: ("OUT L", "Amp", "out", "aud", "SEED_TO_AMP"),
     19: ("OUT R", "Not", "used", "free", None), 20: ("AGND", "Analog", "ground", "gnd", "GND"), 21: ("3V3A", "Not", "used", "free", None),
     22: ("D15", "Switch 5", "", "slot", "SW5"), 23: ("D16", "Switch 4", "", "slot", "SW4"), 24: ("D17", "Switch 3", "", "slot", "SW3"),
     25: ("D18", "Switch 2", "", "slot", "SW2"), 26: ("D19", "Switch 1", "", "slot", "SW1"), 27: ("D20", "SSD2828", "SCLK", "scr", "SSD_SCLK"),
     28: ("D21", "Foot", "pedal", "foot", "FOOT_PEDAL"), 29: ("D22", "Battery", "level", "new", "BATTERY"), 30: ("D23", "Preset", "back", "pre", "SW_BACK"),
     31: ("D24", "LED 5", "", "led", "LED5"), 32: ("D25", "LED 4", "", "led", "LED4"), 33: ("D26", "LED 3", "", "led", "LED3"),
     34: ("D27", "LED 2", "", "led", "LED2"), 35: ("D28", "LED 1", "", "led", "LED1"), 36: ("D29", "Avoid", "(no LED)", "bad", None),
     37: ("D30", "Avoid", "(no LED)", "bad", None), 38: ("3V3D", "3.3 V", "out", "pwr", "3V3"), 39: ("VIN", "5 V in", "(new board)", "new", "SEED_5V"),
     40: ("DGND", "Digital", "ground", "gnd", "GND")}
NOT_5V = (24, 25, 28, 29, 30)          # datasheet: 3.3 V only

try:
    import pcbnew
    pads = {int(p.GetNumber()): p.GetNetname() for f in pcbnew.LoadBoard(here + "/MainBoard.kicad_pcb").GetFootprints() if f.GetReference() == "U2" for p in f.Pads()}
    bad = [n for n in P if (pads[n] != P[n][4]) and not (P[n][4] is None and pads[n].startswith("unconnected"))]
    if bad: sys.exit("differs from the main board: %s" % [(n, P[n][4], pads[n]) for n in bad])
    print("all 40 pins agree with the main board")
except ImportError:
    print("pcbnew not found: NOT checked against the main board")

o = []
def text(x, y, s, size, fill, bold=False, mid=True):
    o.append(f'<text x="{x}" y="{y}" font-size="{size}"{" font-weight=" + chr(34) + "bold" + chr(34) if bold else ""} fill="{fill}"{" text-anchor=" + chr(34) + "middle" + chr(34) if mid else ""}>{s}</text>')
def box(x, y, w, h, r, kind): o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{K[kind][0]}" stroke="{K[kind][1]}" stroke-width="2"/>')
def mark(x, y):
    o.append(f'<circle cx="{x}" cy="{y}" r="11" fill="#FAC775" stroke="#854F0B" stroke-width="2"/>'); text(x, y + 6, "!", 17, "#412402", True)
text(60, 64, "Daisy Seed 3 pin reference", 40, "#222", True, False)
text(1900, 64, "Multi Borker 5000, 23 December 2026", 20, "#555", False, True); o[-1] = o[-1].replace("middle", "end")
text(60, 104, "USB end on the left. Top row: pins 40 to 21, left to right. Bottom row: pins 1 to 20, left to right.", 22, "#444", False, False)
o.append('<rect x="36" y="372" width="70" height="78" rx="6" fill="#B3B3B3" stroke="#5E5E5E" stroke-width="2"/>'); text(71, 418, "USB", 20, "#2C2C2C", True)
o.append('<rect x="100" y="302" width="1810" height="216" rx="14" fill="#2C2C2C"/>'); text(1005, 376, "Daisy Seed 3", 30, "#D1D1D1")
text(1005, 448, "Number in the middle = column counted from the USB end (the breadboard hole you count to)", 16, "#B3B3B3")
for col in range(20):
    x = 160 + 90 * col; text(x, 418, col + 1, 22, "#FFF")
    for n, top in ((40 - col, True), (col + 1, False)):
        name, a, b, kind, _ = P[n]; y = 150 if top else 530; c = K[kind][2]
        o.append(f'<line x1="{x}" y1="{290 if top else 506}" x2="{x}" y2="{314 if top else 530}" stroke="{K[kind][1]}" stroke-width="3"/>')
        box(x - 42, y, 84, 140, 8, kind); text(x, y + 36, name, 26 if len(name) < 4 else 21, c, True); text(x, y + 68, a, 15, c); text(x, y + 89, b, 13.5 if len(b) > 9 else 15, c)
        cy = 330 if top else 490
        o.append(f'<circle cx="{x}" cy="{cy}" r="16" fill="#E8C65A" stroke="#8A6D10" stroke-width="2"/>'); text(x, cy + 6, n, 17, "#2C2C2C", True)
        if n in NOT_5V: mark(x, y + 122)
text(60, 740, "Key", 22, "#222", True, False)
for i, kind in enumerate(("slot", "led", "pre", "foot", "scr", "aud", "pwr", "gnd", "new", "free", "bad")):
    x, y = 60 + 460 * (i % 4), 760 + 44 * (i // 4); box(x, y, 40, 28, 5, kind); text(x + 52, y + 21, K[kind][3], 20, "#222", False, False)
mark(1451, 862); text(1492, 869, "3.3 V only: never connect 5 V", 20, "#222", False, False)
for i, s in enumerate(("Lime green pins (D4, D22, VIN) are wired on the new circuit board only. On the breadboard leave them empty: there the Seed gets its power from its own USB socket.",
                       "Slot switches and LEDs read 1 to 5 from left to right. Preset back is left of the screen, preset forward is right of it. Every switch joins its pin to ground.",
                       "The jog wheel has gone: its pins (D21, D22 and D23) are now the foot pedal, the battery level and the preset back switch.")):
    text(60, 926 + 30 * i, s, 18, "#444", False, False)
svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="1960" height="1010" viewBox="0 0 1960 1010" font-family="DejaVu Sans, Arial, sans-serif">\n<rect width="1960" height="1010" fill="#FFF"/>\n' + "\n".join(o) + "\n</svg>\n"
open(here + "/seed_pinout.svg", "w").write(svg)
try:
    import cairosvg; cairosvg.svg2png(bytestring=svg.encode(), write_to=here + "/seed_pinout.png", output_width=1960)
except ImportError:
    if os.system(f'rsvg-convert -w 1960 "{here}/seed_pinout.svg" -o "{here}/seed_pinout.png"') != 0: print("PNG not made: open the SVG in a browser instead")
