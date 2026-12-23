"""Shared by the circuit diagrams of the pedal's boards: places KiCad symbols, joins them, writes the .kicad_sch file.

Needs KiCad's own symbol library (Debian/Ubuntu: apt install kicad-symbols). Positions are in units of 2.54 mm."""
import math, os, re, uuid

SYMS = os.environ.get("KICAD_SYMBOLS", "/usr/share/kicad/symbols")
G = 2.54
NAME = [""]  # the board being drawn: start() sets it
uid = lambda key: str(uuid.uuid5(uuid.NAMESPACE_URL, NAME[0].lower() + "/" + key))

def start(name):
    NAME[0] = name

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

# ------------------------------------------------------------------ drawing
io, pw, po, inp, out, ps = "bidirectional", "power_in", "power_out", "input", "output", "passive"
CUSTOM = {  # symbols that KiCad doesn't have; each board adds its own
    "TPS22918": box_symbol("TPS22918", [(1, "VIN", pw), (3, "ON", inp), (4, "CT", ps)],
                           [(6, "VOUT", po), (5, "QOD", ps), (2, "GND", pw)], 7.62),
}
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
        f'(instances (project "{NAME[0]}" (path "/{uid("root")}" (reference "{ref}") (unit {unit})))))']))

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

def finish(folder, title, paper="A3"):
    s = ["(kicad_sch (version 20230121) (generator eeschema)", f"(uuid {uid('root')})", f'(paper "{paper}")',
         f'(title_block (title "{title}") (date "2026-12-23") (rev "0.1 draft")',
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
    open(f"{folder}/{NAME[0]}.kicad_sch", "w").write("\n".join(x for x in s if x) + "\n")
    lib = '(kicad_symbol_lib (version 20220914) (generator build_schematic)\n' + "\n".join(CUSTOM.values()).replace('"Pedal:', '"') + "\n)\n"
    open(f"{folder}/Pedal.kicad_sym", "w").write(lib)
    open(f"{folder}/sym-lib-table", "w").write('(sym_lib_table\n  (version 7)\n  (lib (name "Pedal")(type "KiCad")(uri "${KIPRJMOD}/Pedal.kicad_sym")(options "")(descr ""))\n)\n')

