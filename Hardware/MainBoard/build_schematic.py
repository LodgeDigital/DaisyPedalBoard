#!/usr/bin/env python3
"""Draws the main board's circuit diagram (MainBoard.kicad_sch, KiCad 7 or later).

    python3 build_schematic.py          # writes the KiCad files next to this script

Needs KiCad's own symbol library (Debian/Ubuntu: apt install kicad-symbols). Positions are in units of 2.54 mm.
The connections are checked by check_schematic.py. Once someone edits the drawing by hand in KiCad, that file is
the master and this script should not be run again."""
import math, os, re, uuid

HERE = os.path.dirname(os.path.abspath(__file__))
SYMS = os.environ.get("KICAD_SYMBOLS", "/usr/share/kicad/symbols")
G = 2.54
NAME = "MainBoard"
uid = lambda key: str(uuid.uuid5(uuid.NAMESPACE_URL, "mainboard/" + key))
ROOT = uid("root")

# ------------------------------------------------------------------ symbols
def block(text, start):
    """The bracketed expression that starts at text[start]."""
    depth, quoted, i = 0, False, start
    while True:
        c = text[i]
        if quoted:
            if c == "\\":
                i += 1
            elif c == '"':
                quoted = False
        elif c == '"':
            quoted = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
        i += 1

def library_symbol(lib, name):
    text = open(f"{SYMS}/{lib}.kicad_sym").read()
    body = block(text, text.index(f'(symbol "{name}"'))
    parent = re.search(r'\(extends "([^"]+)"\)', body)
    if parent:  # a variant: take the parent's drawing under this name
        p = parent.group(1)
        body = block(text, text.index(f'(symbol "{p}"')).replace(f'(symbol "{p}', f'(symbol "{name}')
    return body.replace(f'(symbol "{name}"', f'(symbol "{lib}:{name}"', 1)

def box_symbol(name, left, right, half_w, ref="U"):
    """A plain box with named pins. left/right: (number, name, type) or None for a gap, from the top down."""
    rows = max(len(left), len(right))
    top = (rows - 1) / 2 * G
    top = round(top / G) * G
    s = [f'(symbol "Pedal:{name}" (pin_names (offset 1.016)) (in_bom yes) (on_board yes)',
         f'(property "Reference" "{ref}" (at 0 {top + 5.08:.2f} 0) (effects (font (size 1.27 1.27))))',
         f'(property "Value" "{name}" (at 0 {top + 3.81:.2f} 0) (effects (font (size 1.27 1.27))))',
         '(property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))',
         '(property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))',
         f'(symbol "{name}_0_1" (rectangle (start {-half_w} {top + G:.2f}) (end {half_w} {top - rows * G:.2f}) '
         '(stroke (width 0.254) (type default)) (fill (type background))))', f'(symbol "{name}_1_1"']
    for side, pins in ((-1, left), (1, right)):
        for i, p in enumerate(pins):
            if p:
                x = side * (half_w + G)
                s.append(f'(pin {p[2]} line (at {x:.2f} {top - i * G:.2f} {0 if side < 0 else 180}) (length {G}) '
                         f'(name "{p[1]}" (effects (font (size 1.27 1.27)))) '
                         f'(number "{p[0]}" (effects (font (size 1.27 1.27)))))')
    s.append("))")
    return "\n".join(s)

io, pw, po, inp, out, ps = "bidirectional", "power_in", "power_out", "input", "output", "passive"
SEED_LEFT = [(i + 1, f"D{i}", io) for i in range(15)] + [
    (16, "AUDIO IN L", inp), (17, "AUDIO IN R", inp), (18, "AUDIO OUT L", out), (19, "AUDIO OUT R", out), (20, "AGND", pw)]
SEED_RIGHT = [(40, "DGND", pw), (39, "VIN", pw), (38, "3V3 D", po), (37, "D30", io), (36, "D29", io)] + [
    (35 - i, f"D{28 - i}", io) for i in range(14)] + [(21, "3V3 A", po)]
SCREEN = {1: "GND", 2: "GND", 3: "5V", 4: "5V", 5: "LT CS", 6: "LT MISO", 7: "LT MOSI", 8: "LT SCLK", 9: "WAIT", 10: "INT",
          11: "LT RESET", 12: "NC", 13: "GND", 14: "BACKLIGHT", 31: "SSD CS", 32: "SSD RESET", 33: "SSD SDO", 34: "SSD SDI",
          35: "SSD SCLK", 36: "SSD DC", 37: "TOUCH RESET", 38: "TOUCH SDA", 39: "TOUCH SCL", 40: "TOUCH INT"}
SCREEN.update({n: f"DB{n - 15}" for n in range(15, 31)})
def screen_side(first):
    """Odd or even pins from the top down, with a gap after each pin that is used so that its resistor has room."""
    rows = []
    for n in range(first, 41, 2):
        rows.append((n, SCREEN[n], ps))
        if not 15 <= n <= 30:
            rows.append(None)
    return rows[:-1]

CUSTOM = {
    "SEED3": box_symbol("SEED3", SEED_LEFT, SEED_RIGHT, 15.24),
    "SCREEN_40": box_symbol("SCREEN_40", screen_side(1), screen_side(2), 12.7, "J"),
    "TPS22918": box_symbol("TPS22918", [(1, "VIN", pw), (3, "ON", inp), (4, "CT", ps)],
                           [(6, "VOUT", po), (5, "QOD", ps), (2, "GND", pw)], 7.62),
}

# ------------------------------------------------------------------ drawing
symbols, items, wires, pins_at = {}, [], [], []
placed, counters = {}, {}

def pins_of(body, unit):
    found = {}
    for m in re.finditer(r'\(symbol "[^":]+_(\d+)_(\d+)"', body):
        if int(m.group(1)) not in (0, unit):
            continue
        sub = block(body, m.start())
        for p in re.finditer(r"\(pin \w+ \w+", sub):
            b = block(sub, p.start())
            x, y, a = map(float, re.search(r"\(at ([-\d.]+) ([-\d.]+) ([-\d.]+)\)", b).groups())
            found[re.search(r'\(number "([^"]+)"', b).group(1)] = (x, y, a)
    return found

def place(lib, name, ref, value, x, y, rot=0, unit=1, fp="", ref_at=None, val_at=None, note="", hide_value=False, in_bom=True):
    lid = f"{lib}:{name}"
    if lid not in symbols:
        symbols[lid] = CUSTOM[name] if lib == "Pedal" else library_symbol(lib, name)
    body, X, Y = symbols[lid], x * G, y * G
    r = math.radians(rot)
    where = {}
    for num, (px, py, pa) in pins_of(body, unit).items():
        sx = px * math.cos(r) - py * math.sin(r)
        sy = px * math.sin(r) + py * math.cos(r)
        # outward direction on the sheet (a pin's angle points from its end into the body)
        o = math.radians(pa + rot + 180)
        where[num] = (round((X + sx) / G, 3), round((Y - sy) / G, 3), round(math.cos(o)), -round(math.sin(o)))
        pins_at.append(where[num][:2])
    placed.setdefault(ref, {}).update(where)
    ra = ref_at or ((0, -1.5) if rot % 180 else (1, -0.4))
    va = val_at or ((0, 1.5) if rot % 180 else (1, 0.6))
    def prop(key, val, at, hide=False):
        just = "" if (rot % 180 or ref_at) else " (justify left)"
        ang = 90 if rot % 180 else 0  # text angles turn with the symbol: this keeps the text level
        return (f'(property "{key}" "{val}" (at {X + at[0] * G:.2f} {Y + at[1] * G:.2f} {ang}) '
                f'(effects (font (size 1.27 1.27)){just}{" hide" if hide else ""}))')
    key = f"{ref}/{unit}"
    items.append("\n".join([
        f'(symbol (lib_id "{lid}") (at {X:.2f} {Y:.2f} {rot}) (unit {unit}) (in_bom {"yes" if in_bom else "no"}) (on_board yes) (dnp no) (uuid {uid(key)})',
        prop("Reference", ref, ra, ref.startswith("#")), prop("Value", value, va, hide_value),
        prop("Footprint", fp, (0, 0), True), prop("Datasheet", "~", (0, 0), True),
        prop("Note", note, (0, 0), True) if note else "",
        "\n".join(f'(pin "{n}" (uuid {uid(key + "/" + n)}))' for n in where),
        f'(instances (project "{NAME}" (path "/{ROOT}" (reference "{ref}") (unit {unit})))))']))

def wire(*pts):
    for a, b in zip(pts, pts[1:]):
        if a != b:
            assert a[0] == b[0] or a[1] == b[1], (a, b)
            wires.append((a, b))

def pin(ref, n):
    return placed[ref][str(n)][:2]

def tag(net, x, y, side):
    """A net name: everything with the same name is joined. side: which way the flag points."""
    ang = {"r": 0, "u": 90, "l": 180, "d": 270}[side]
    just = "left" if ang in (0, 90) else "right"
    items.append(f'(global_label "{net}" (shape passive) (at {x * G:.2f} {y * G:.2f} {ang}) (fields_autoplaced) '
                 f'(effects (font (size 1.27 1.27)) (justify {just})) (uuid {uid(f"tag{net}{x}{y}")}))')
    pins_at.append((x, y))

def power(kind, x, y, rot=0):
    counters["pwr"] = counters.get("pwr", 0) + 1
    down = kind == "GND"
    place("power", kind, f"#PWR{counters['pwr']:03d}", kind, x, y, rot, val_at=(0, 1.6 if down else -1.6), ref_at=(0, 0), hide_value=bool(rot))

def to(ref, n, net, length=2):
    """A short wire from a pin to a net name (or a power symbol)."""
    x, y, dx, dy = placed[ref][str(n)]
    e = (round(x + dx * length, 3), round(y + dy * length, 3))
    wire((x, y), e)
    if net == "GND":
        power("GND", *e)
    else:
        tag(net, *e, {(1, 0): "r", (-1, 0): "l", (0, -1): "u", (0, 1): "d"}[(dx, dy)])

def unused(ref, *nums):
    for n in nums:
        x, y = pin(ref, n)
        items.append(f'(no_connect (at {x * G:.2f} {y * G:.2f}) (uuid {uid(f"nc{ref}{n}")}))')

def text(s, x, y, size=1.5, bold=False):
    s = s.replace("\n", "\\n")
    items.append(f'(text "{s}" (at {x * G:.2f} {y * G:.2f} 0) (effects (font (size {size} {size}){" bold" if bold else ""}) '
                 f'(justify left bottom)) (uuid {uid("text" + s[:40] + str(x) + str(y))}))')

def frame(title, x0, y0, x1, y1):
    items.append(f'(rectangle (start {x0 * G:.2f} {y0 * G:.2f}) (end {x1 * G:.2f} {y1 * G:.2f}) '
                 f'(stroke (width 0.2) (type dash) (color 120 120 120 1)) (fill (type none)) (uuid {uid("frame" + title)}))')
    text(title, x0 + 1, y0 + 2, 2.2, True)

R_FP, C_FP = "Resistor_SMD:R_0805_2012Metric", "Capacitor_SMD:C_0805_2012Metric"
C12 = "Capacitor_SMD:C_1206_3216Metric"
CE = "Capacitor_SMD:CP_Elec_6.3x7.7"
def R(ref, v, x, y, rot=0, fp=R_FP, **k): place("Device", "R", ref, v, x, y, rot, fp=fp, **k)
def C(ref, v, x, y, rot=0, fp=C_FP, **k): place("Device", "C", ref, v, x, y, rot, fp=fp, **k)
def CP(ref, v, x, y, rot=0, fp=CE, **k): place("Device", "C_Polarized", ref, v, x, y, rot, fp=fp, **k)

# ------------------------------------------------------------------ 1. guitar in
frame("1. GUITAR IN", 5, 5, 63, 32)
place("Connector_Audio", "AudioJack2_Switch", "J1", "GUITAR IN  Neutrik NMJ4HCD2", 8, 16, ref_at=(0, -4.2), val_at=(3.5, -3.2),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ4HCD2_Horizontal")
wire(pin("J1", "S"), (12, 14)); power("GND", 12, 14, 90)
wire(pin("J1", "TN"), (12, 17), (12, 19)); power("GND", 12, 19)
unused("J1", "SN")
R("R1", "1k", 17.5, 16, 90)
wire(pin("J1", "T"), pin("R1", 1))
wire(pin("R1", 2), (28.5, 16))
C("C1", "100pF", 21, 19.5); wire((21, 16), pin("C1", 1)); power("GND", *pin("C1", 2))
R("R2", "2.2M", 26, 19.5); wire((26, 16), pin("R2", 1)); power("GND", *pin("R2", 2))
C("C2", "22nF C0G", 30, 16, 90, fp=C12)
wire(pin("C2", 2), (45, 16))
R("R3", "2.2M", 34, 19.5); wire((34, 16), pin("R3", 1)); wire(pin("R3", 2), (34, 23)); tag("VBIAS", 34, 23, "d")
place("Diode", "BAT54S", "D1", "BAV199", 40, 18, 180, fp="Package_TO_SOT_SMD:SOT-23", ref_at=(-2.2, 1.4), val_at=(0.6, 1.6),
      note="BAV199, not BAT54S: same pins, but it leaks far less, which matters at 1 Mohm")
wire(pin("D1", 1), (43, 20)); power("GND", 43, 20)
wire(pin("D1", 2), (37, 23)); tag("AUDIO_3V3", 37, 23, "d")
OPA = dict(fp="Package_SO:SOIC-8_3.9x4.9mm_P1.27mm")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 49, 17, unit=1, ref_at=(0, -3), val_at=(3, 3), **OPA)
wire((45, 16), pin("U1", 3))
wire(pin("U1", 1), (52, 22), (45, 22), (45, 18), pin("U1", 2))
C("C3", "10uF", 55, 17, 90, fp=C12); wire(pin("U1", 1), pin("C3", 1)); wire(pin("C3", 2), (58, 17)); tag("GUITAR_TO_SEED", 58, 17, "d")

# ------------------------------------------------------------------ 2. clean supply for the op-amp
frame("2. CLEAN SUPPLY AND MID-POINT FOR THE GUITAR INPUT", 66, 5, 114, 32)
tag("3V3", 70, 13, "l"); R("R4", "10R", 73.5, 13, 90); wire((70, 13), pin("R4", 1)); wire(pin("R4", 2), (101, 13))
CP_X = 78
C("C4", "10uF", CP_X, 16.5, fp=C12); wire((CP_X, 13), pin("C4", 1)); power("GND", *pin("C4", 2))
C("C5", "100nF", 83, 16.5); wire((83, 13), pin("C5", 1)); power("GND", *pin("C5", 2))
R("R5", "10k", 88, 16.5); wire((88, 13), pin("R5", 1)); wire(pin("R5", 2), (88, 21))
R("R6", "10k", 88, 23.5); wire((88, 21), pin("R6", 1)); power("GND", *pin("R6", 2))
C("C6", "10uF", 93, 23.5, fp=C12); wire((88, 21), (95, 21)); wire((93, 21), pin("C6", 1)); power("GND", *pin("C6", 2))
tag("VBIAS", 95, 21, "r")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 102, 17, unit=3, ref_at=(1.5, -0.5), val_at=(4, 0.7), **OPA)
wire((101, 13), pin("U1", 8)); power("GND", *pin("U1", 4)); tag("AUDIO_3V3", 101, 13, "r")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 107, 25, unit=2, ref_at=(0, -2.6), val_at=(1, 4.4), hide_value=True, **OPA)
wire(pin("U1", 7), (110, 28), (104, 28), pin("U1", 6)); wire(pin("U1", 5), (103, 24)); tag("VBIAS", 103, 24, "l")
text("Spare half, parked", 104, 31, 1.27)

# ------------------------------------------------------------------ 3. to the amp
frame("3. OUT TO THE AMP", 5, 34, 62, 50)
place("Connector_Audio", "AudioJack2_Switch", "J2", "TO AMP  Neutrik NMJ4HCD2", 56, 43, 180, ref_at=(0, -3), val_at=(-2, -4.2),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ4HCD2_Horizontal")
tag("SEED_TO_AMP", 13, 43, "l"); C("C7", "10uF", 18, 43, 90, fp=C12); wire((13, 43), pin("C7", 1))
R("R7", "470R", 26, 43, 90); wire(pin("C7", 2), pin("R7", 1)); wire(pin("R7", 2), pin("J2", "T"))
C("C8", "4.7nF C0G", 32, 46); wire((32, 43), pin("C8", 1)); power("GND", *pin("C8", 2))
R("R8", "100k", 42, 46); wire((42, 43), pin("R8", 1)); power("GND", *pin("R8", 2))
wire(pin("J2", "S"), (52, 45), (52, 47)); power("GND", 52, 47)
unused("J2", "SN", "TN")

# ------------------------------------------------------------------ 4. foot pedal
frame("4. FOOT PEDAL (EXPRESSION)", 5, 52, 62, 70)
place("Connector_Audio", "AudioJack3_Switch", "J3", "FOOT PEDAL  Neutrik NMJ6HCD2", 56, 62, 180, ref_at=(0, -4.2), val_at=(-2, -5.4),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal")
R("R9", "1k", 46, 62, 90); wire(pin("R9", 2), pin("J3", "R")); wire(pin("R9", 1), (42, 62)); tag("3V3", 42, 62, "l")
R("R10", "1k", 32, 60, 90); wire(pin("R10", 2), pin("J3", "T")); wire(pin("R10", 1), (13, 60)); tag("FOOT_PEDAL", 13, 60, "l")
R("R11", "100k", 27, 64); wire((27, 60), pin("R11", 1)); power("GND", *pin("R11", 2))
C("C9", "100nF", 21, 64); wire((21, 60), pin("C9", 1)); power("GND", *pin("C9", 2))
place("Diode", "BAT54S", "D2", "BAT54S", 16, 62, 180, fp="Package_TO_SOT_SMD:SOT-23", ref_at=(-0.6, 1.4), val_at=(0, 2.6))
wire(pin("D2", 1), (19, 64)); power("GND", 19, 64); wire(pin("D2", 2), (13, 64)); tag("3V3", 13, 64, "d")
wire(pin("J3", "S"), (52, 64), (52, 66)); power("GND", 52, 66)
unused("J3", "SN", "RN", "TN")

# ------------------------------------------------------------------ 5. Seed
frame("5. DAISY SEED 3 (in two 20-way sockets)", 66, 34, 114, 70)
place("Pedal", "SEED3", "U2", "Daisy Seed 3", 90, 51, ref_at=(0, -12.6), val_at=(0, 11.6), fp="Pedal:Daisy_Seed_sockets_2x20",
      note="Two 1x20 2.54 mm sockets, rows 15.24 mm apart. USB-C end is at pins 1 and 40")
SEED_NETS = {1: "SW_NEXT", 2: "SSD_SDI", 3: "TOUCH_RESET", 4: "TOUCH_INT", 5: "SCREEN_ON", 6: "LT_RESET", 7: "SSD_CS", 8: "LT_CS",
             9: "LT_SCLK", 10: "LT_MISO", 11: "LT_MOSI", 12: "TOUCH_SCL", 13: "TOUCH_SDA", 14: "SSD_RESET", 15: "BACKLIGHT",
             16: "GUITAR_TO_SEED", 18: "SEED_TO_AMP",
             22: "SW5", 23: "SW4", 24: "SW3", 25: "SW2", 26: "SW1", 27: "SSD_SCLK", 28: "FOOT_PEDAL", 29: "POWER_OK", 30: "SW_BACK",
             31: "LED5", 32: "LED4", 33: "LED3", 34: "LED2", 35: "LED1", 38: "3V3", 39: "SEED_5V"}
for n, net in SEED_NETS.items():
    to("U2", n, net, 1)
for n, dx in ((20, -1), (40, 1)):
    x, y = pin("U2", n)
    wire((x, y), (x + dx, y)); power("GND", x + dx, y, 270 if dx < 0 else 90)
unused("U2", 17, 19, 21, 36, 37)

# ------------------------------------------------------------------ 6. 5 V
frame("6. 5 V IN, AND THE SCREEN'S POWER SWITCH", 118, 5, 160.4, 32)
place("Connector_Generic", "Conn_01x04", "J4", "5V IN  JST B4B-XH-A", 122, 13, 180, ref_at=(0, -3.2), val_at=(2, -4.4),
      fp="Connector_JST:JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical", note="GND, 5V, 5V, GND: the same either way round")
wire(pin("J4", 4), (125, 11)); wire(pin("J4", 1), (125, 14), (125, 15.5)); power("GND", 125, 15.5); power("GND", 125, 11, 90)
wire(pin("J4", 3), (127, 12), (127, 13)); wire(pin("J4", 2), (144.5, 13))
place("Device", "D_TVS", "D3", "SMAJ5.0A", 130, 16.5, 90, fp="Diode_SMD:D_SMA", ref_at=(-1.2, -1), val_at=(-2.8, 1))
wire((130, 13), pin("D3", 2)); power("GND", *pin("D3", 1))
CP("C10", "220uF 16V", 135, 16.5, fp="Capacitor_SMD:CP_Elec_8x10"); wire((135, 13), pin("C10", 1)); power("GND", *pin("C10", 2))
tag("5V", 138.5, 13, "u")
R("R13", "1R 1206", 146, 13, 90, fp="Resistor_SMD:R_1206_3216Metric");
wire(pin("R13", 2), (155, 13))
CP("C13", "220uF 16V", 150, 16.5, fp="Capacitor_SMD:CP_Elec_8x10"); wire((150, 13), pin("C13", 1)); power("GND", *pin("C13", 2))
tag("SEED_5V", 155, 13, "r")
place("Pedal", "TPS22918", "U3", "TPS22918DBV", 137, 25, ref_at=(-2, -2.9), val_at=(2, -2.9), fp="Package_TO_SOT_SMD:SOT-23-6")
wire(pin("U3", 1), (131, 24)); tag("5V", 131, 24, "l")
wire(pin("U3", 3), (127, 25)); tag("SCREEN_ON", 127, 25, "l")
R("R12", "100k", 129, 28); wire((129, 25), pin("R12", 1)); power("GND", *pin("R12", 2))
wire(pin("U3", 4), (133, 26.5)); C("C12", "1nF", 133, 28); power("GND", *pin("C12", 2))
wire(pin("U3", 2), (141, 27)); power("GND", 141, 27)
R("R14", "47R", 144.5, 25, 90); wire(pin("U3", 5), pin("R14", 1)); wire(pin("R14", 2), (147, 25), (147, 24))
wire(pin("U3", 6), (155, 24)); tag("5V_SCREEN", 155, 24, "r")
CP("C14", "100uF 16V", 149, 27.5); wire((149, 24), pin("C14", 1)); power("GND", *pin("C14", 2))
C("C15", "100nF", 154.5, 27.5); wire((154.5, 24), pin("C15", 1)); power("GND", *pin("C15", 2))
C("C11", "1uF", 121, 28); wire(pin("C11", 1), (121, 24)); tag("5V", 121, 24, "u"); power("GND", *pin("C11", 2))

# ------------------------------------------------------------------ 7. screen
frame("7. SCREEN (40-way ribbon)", 118, 34, 160.4, 71)
place("Pedal", "SCREEN_40", "J5", "SCREEN  2x20 box header, right angle", 139, 54, ref_at=(-12, -17), val_at=(3, -17),
      fp="Connector_IDC:IDC-Header_2x20_P2.54mm_Horizontal", note="Same pin numbers as JP1 on the screen (ER-TFTM0784-2)")
SCREEN_NETS = {5: ("LT_CS", "33R"), 6: ("LT_MISO", "33R"), 7: ("LT_MOSI", "33R"), 8: ("LT_SCLK", "33R"), 11: ("LT_RESET", "220R"),
               14: ("BACKLIGHT", "33R"), 31: ("SSD_CS", "33R"), 32: ("SSD_RESET", "220R"), 34: ("SSD_SDI", "33R"),
               35: ("SSD_SCLK", "33R"), 37: ("TOUCH_RESET", "220R"), 38: ("TOUCH_SDA", "33R"), 39: ("TOUCH_SCL", "33R"),
               40: ("TOUCH_INT", "33R")}
for k, (n, (net, v)) in enumerate(SCREEN_NETS.items()):
    x, y, d, _ = placed["J5"][str(n)]
    ref = f"R{15 + k}"
    cx = x + d * 2.5
    R(ref, v, cx, y, 90, ref_at=(-0.9, -0.75), val_at=(1.2, -0.75))
    near, far = (1, 2) if d > 0 else (2, 1)
    wire((x, y), pin(ref, near)); e = pin(ref, far); wire(e, (e[0] + d * 0.5, y)); tag(net, e[0] + d * 0.5, y, "r" if d > 0 else "l")
for n in (1, 2, 13):
    x, y, d, _ = placed["J5"][str(n)]
    wire((x, y), (x + d, y)); power("GND", x + d, y, 270 if d < 0 else 90)
to("J5", 3, "5V_SCREEN", 1); to("J5", 4, "5V_SCREEN", 1)
unused("J5", 9, 10, 12, *range(15, 31), 33, 36)

# ------------------------------------------------------------------ 8. switches
frame("8. SEVEN FOOTSWITCHES (each on its own 2-pin plug)", 5, 72, 82, 103)
XH2 = "Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical"
SWITCHES = [("SW1", "SLOT 1"), ("SW2", "SLOT 2"), ("SW3", "SLOT 3"), ("SW4", "SLOT 4"), ("SW5", "SLOT 5"),
            ("SW_BACK", "PRESET BACK (left)"), ("SW_NEXT", "PRESET NEXT (right)")]
for i, (net, label) in enumerate(SWITCHES):
    x, y = 4 + 19.5 * (i % 4), 80 + 13 * (i // 4)
    tag(net, x + 6, y, "l"); R(f"R{29 + i}", "1k", x + 12, y, 90)
    wire((x + 6, y), pin(f"R{29 + i}", 1))
    C(f"C{16 + i}", "100nF", x + 7.5, y + 3); wire((x + 7.5, y), pin(f"C{16 + i}", 1)); power("GND", *pin(f"C{16 + i}", 2))
    place("Connector_Generic", "Conn_01x02", f"J{6 + i}", label, x + 17, y, ref_at=(0, -1.6), val_at=(-2, -2.8), fp=XH2)
    wire(pin(f"R{29 + i}", 2), pin(f"J{6 + i}", 1))
    wire(pin(f"J{6 + i}", 2), (x + 15, y + 2)); power("GND", x + 15, y + 2)

# ------------------------------------------------------------------ 9. LEDs
frame("9. FIVE LEDS (each on its own 2-pin plug, pin 1 is +)", 84, 72, 160.4, 86)
for i in range(5):
    x, y = 84.5 + 15.3 * i, 80
    tag(f"LED{i + 1}", x + 5, y, "l"); R(f"R{36 + i}", "330R", x + 7.5, y, 90); wire((x + 5, y), pin(f"R{36 + i}", 1))
    place("Connector_Generic", "Conn_01x02", f"J{13 + i}", f"LED {i + 1}", x + 13, y, ref_at=(0, -1.6), val_at=(0, -2.8), fp=XH2)
    wire(pin(f"R{36 + i}", 2), pin(f"J{13 + i}", 1)); wire(pin(f"J{13 + i}", 2), (x + 11, y + 2)); power("GND", x + 11, y + 2)

# ------------------------------------------------------------------ 10. test points
frame("10. TEST POINTS, AND 'IS THE CHARGER IN?'", 84, 88, 116, 109)
for i, net in enumerate(("5V", "SEED_5V", "5V_SCREEN", "3V3", "GND")):
    x = 88 + 5.5 * i
    place("Connector", "TestPoint", f"TP{i + 1}", net, x, 94, ref_at=(0, -2.6), val_at=(0, -1.6), hide_value=True,
          fp="TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm", in_bom=False)
    if net == "GND":
        power("GND", x, 94)
    else:
        tag(net, x, 94, "d")
tag("5V", 88, 102, "l"); R("R41", "100k", 92, 102, 90); wire((88, 102), pin("R41", 1))
wire(pin("R41", 2), (106, 102)); tag("POWER_OK", 106, 102, "r")
R("R42", "100k", 97, 105); wire((97, 102), pin("R42", 1)); power("GND", *pin("R42", 2))
C("C23", "100nF", 102, 105); wire((102, 102), pin("C23", 1)); power("GND", *pin("C23", 2))
for i, (net, x) in enumerate((("5V", 6), ("GND", 14), ("SEED_5V", 22))):  # tells KiCad's checker where power comes from
    place("power", "PWR_FLAG", f"#FLG{i + 1}", "PWR_FLAG", x, 106.5, val_at=(0, -1.8), ref_at=(0, 0), in_bom=False)
    power("GND", x, 106.5) if net == "GND" else tag(net, x, 106.5, "d")

# ------------------------------------------------------------------ write it out
def junctions():
    """Dots where three or more ends meet, or an end lands part-way along a wire."""
    ends = {}
    for a, b in wires:
        for p in (a, b):
            ends[p] = ends.get(p, 0) + 1
    for p in pins_at:
        ends[p] = ends.get(p, 0) + 1
    dots = []
    for p, n in ends.items():
        through = any(p not in (a, b) and min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])
                      for a, b in wires)
        if n >= 3 or (through and n >= 1):
            dots.append(p)
    return dots

def main():
    s = ["(kicad_sch (version 20230121) (generator eeschema)", f"(uuid {ROOT})", '(paper "A3")',
         '(title_block (title "Multi Borker 5000: main board") (date "2026-12-23") (rev "0.1 draft")',
         '(company "LodgeDigital/DaisyPedalBoard") (comment 1 "Names in flags: everything with the same name is joined."))',
         "(lib_symbols", *symbols.values(), ")", *items]
    # KiCad only joins wires at their ends, so cut each one wherever a dot sits on it
    dots, cut = junctions(), []
    for a, b in wires:
        on = [p for p in dots if min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])]
        stops = sorted({a, b, *on})
        cut += zip(stops, stops[1:])
    for i, (a, b) in enumerate(cut):
        s.append(f"(wire (pts (xy {a[0] * G:.2f} {a[1] * G:.2f}) (xy {b[0] * G:.2f} {b[1] * G:.2f})) "
                 f"(stroke (width 0) (type default)) (uuid {uid(f'wire{i}')}))")
    for p in dots:
        s.append(f"(junction (at {p[0] * G:.2f} {p[1] * G:.2f}) (diameter 0) (color 0 0 0 0) (uuid {uid(f'dot{p}')}))")
    s.append('(sheet_instances (path "/" (page "1"))))')
    open(f"{HERE}/{NAME}.kicad_sch", "w").write("\n".join(x for x in s if x) + "\n")
    lib = '(kicad_symbol_lib (version 20220914) (generator build_schematic)\n' + "\n".join(CUSTOM.values()).replace('"Pedal:', '"') + "\n)\n"
    open(f"{HERE}/Pedal.kicad_sym", "w").write(lib)
    open(f"{HERE}/sym-lib-table", "w").write('(sym_lib_table\n  (version 7)\n  (lib (name "Pedal")(type "KiCad")(uri "${KIPRJMOD}/Pedal.kicad_sym")(options "")(descr ""))\n)\n')

main()
