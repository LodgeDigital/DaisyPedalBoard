"""Printed dummies of both circuit boards with an open socket at every plug, so the real leads can be plugged in, routed and cut to length (Anthony, 2026-12-29).
Same boards as build_board_dummies.py. Socket places come straight from the board files; socket shapes from JST's XH and VH data sheets.
Usage: python3 cad/build_plug_dummies.py out_dir [gap battery_gap [part ...]]     Gaps are the play on each side of the plug, in mm. Both are test-fitted (Anthony, 2026-12-30): 0.0 is 6 on the second fit test (2-pin; the 5-pin follows it untried), 0.1 for the battery is A on the first.
Axes as in build_board_dummies.py. Inside a socket: origin at pin 1 on top of the board, x along the pins, y as in KiCad (down the page)."""
import sys, re, json, math, tempfile, cadquery as cq
import numpy as np, trimesh
import build_board_dummies as d, build_board_mounts as m
PCB = d.PCB
LABEL = dict(J6="SW1", J7="SW2", J8="SW3", J9="SW4", J10="SW5", J13="LED1", J14="LED2", J15="LED3", J16="LED4", J17="LED5", J11="BACK", J12="NEXT", J4="5V IN")
POWER_LABEL = dict(J2="BATT", J3="ON/OFF", J4="MAIN", J5="LED", J6="TEMP")
SEAT, XH_TOP, VH_BASE, VH_TOP, VH_LOCK = 2.0, 7.0, 3.2, 9.0, 9.4       # plug's underside, socket heights
VH_W = 8.3                                                  # his battery plugs, measured (JST's own: 7.86)
def parse(s):
    st = [[]]
    for t in re.findall(r'"(?:[^"\\]|\\.)*"|[()]|[^\s()]+', s):
        if t == "(": st.append([])
        elif t == ")": e = st.pop(); st[-1].append(e)
        else: st[-1].append(t.strip('"'))
    return st[0][0]
def sub(e, k): return [x for x in e if isinstance(x, list) and x and x[0] == k]
def read_board(name):                                       # the other parts' outlines (for build_board_dummies.py), and the plugs. Both boards have their corner at 0, 0
    rows, plugs = [], []
    for f in sub(parse(open(f"../{name}/{name}.kicad_pcb").read()), "footprint"):
        x0, y0, a = ([float(v) for v in sub(f, "at")[0][1:]] + [0])[:3]
        ref, lib = next(t[2] for t in sub(f, "fp_text") if t[1] == "reference"), f[1].split(":")[-1]
        if "JST" in lib: plugs.append((ref, "VH" if "_VH_" in lib else "XH", int(lib.split("_1x")[1][:2]), x0, y0, a)); continue
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        P = [[float(v) for v in q[1:3]] for g in f if isinstance(g, list) and g[0].startswith("fp_") and sub(g, "layer") and sub(g, "layer")[0][1] == "F.CrtYd" for k in ("start", "end") for q in sub(g, k)]
        P = [(x0 + x * c + y * s, y0 - x * s + y * c) for x, y in P] or [(x0, y0)]
        rows.append([ref, lib, "", False] + [f(q[i] for q in P) for i in (0, 1) for f in (min, max)])
    return rows, plugs
def box(x0, x1, y0, y1, z0, z1): return d.box(x0, x1, y0, y1, z0, z1)
def pocket(x0, x1, y0, y1, z0, z1):                         # a hole with a sloped mouth, so the plug finds its way in
    m = 0.4
    lead = cq.Workplane("XY", origin=((x0 + x1) / 2, -(y0 + y1) / 2, z1 - m)).rect(x1 - x0, y1 - y0).workplane(offset=m + 0.01).rect(x1 - x0 + 2 * m, y1 - y0 + 2 * m).loft()
    return box(x0, x1, y0, y1, z0, z1 + 5).union(lead)
def xh(n, g, grip=0):                                             # plug: 4.1 deep, 3.2 + pitch wide, with two ribs on one side, so it goes in only one way round
    a = 2.5 * (n - 1); mid, w, t = a / 2, (a + 3.2) / 2 + g, a / 2 + 3.05            # neighbours are 8.55 apart: their walls join up
    body = box(mid - t, mid + t, -1.475 - g - 1.2, 2.625 + g + 1.2, -0.2, XH_TOP)
    hole = pocket(mid - w, mid + w, -1.475 - g, 2.625 + g, SEAT, XH_TOP).union(box(-0.9, a + 0.9, -9 + 5, 0, 3.2, 20))       # room for the ribs
    if grip:                                                # narrow upright ribs that squeeze the plug by "grip" on each side, with sloped tops
        def rib(h): return cq.Workplane("XZ").polyline([(-0.5, 1), (h, 1), (h, 5.4), (0, 6.2), (-0.5, 6.2)]).close().extrude(0.4, both=True)      # grows towards +x from a wall at x 0
        yc, h, back = 0.575, g + grip, 2 * (g + grip)
        R = [rib(h).translate((mid - w, -yc, 0)), rib(h).rotate((0, 0, 0), (0, 0, 1), 180).translate((mid + w, -yc, 0))]
        R += [rib(back).rotate((0, 0, 0), (0, 0, 1), 90).translate((x, -(2.625 + g), 0)) for x in (-1.1, a + 1.1)]      # opposite the two front corners
        for q in R: hole = hole.cut(q)
    return body, hole
def vh(g):                                                  # the real one holds the plug by its pins and one wall with a catch. Here a pocket does the pins' work
    mid, w = 1.98, VH_W / 2 + g
    body = box(mid - w - 1.2, mid + w + 1.2, -3.5, 3.7 + g + 1.2, -0.2, VH_TOP)
    hole = pocket(mid - w, mid + w, -2 - g, 3.7 + g, VH_BASE, VH_TOP).union(box(mid - w, mid + w, -9, 0, VH_BASE, 20))
    y = -2 - g                                              # the wall that the latch hooks over, with a small sloped catch
    wall = cq.Workplane("YZ", origin=(mid - 2.3, 0, 0)).polyline([(-y, 0), (-y + 1.2, 0), (-y + 1.2, 7.4), (-y + 1.5, 7.7), (-y + 1.5, 8.5), (-y + 0.6, VH_LOCK), (-y, VH_LOCK)]).close().extrude(4.6)
    return body, hole, wall
def place(w, x, y, a): return w.rotate((0, 0, 0), (0, 0, 1), a).translate((x, -y, PCB))
def at(x0, y0, a, x, y):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); return x0 + x * c + y * s, y0 - x * s + y * c
def text(s, x, y, size=3.0, turn=0): return cq.Workplane().text(s, size, 0.8, kind="bold", font="DejaVu Sans").rotate((0, 0, 0), (0, 0, 1), turn).translate((x, -y, PCB - 0.2))
def add_sockets(b, plugs, g, gv, labels):
    bodies, holes, walls = [], [], []
    for ref, kind, n, x, y, a in plugs:
        q = xh(n, g) if kind == "XH" else vh(gv)
        for l, w in zip((bodies, holes, walls), q): l.append(place(w, x, y, a))
    for w in bodies: b = b.union(w)
    for w in holes: b = b.cut(w)                            # after all the walls, so that no wall fills a neighbour's hole
    for w in walls: b = b.union(w)
    for w in labels: b = b.union(w)
    return b
def main_board(g, gv):
    rows, plugs = read_board("MainBoard")
    with tempfile.TemporaryDirectory() as t:
        json.dump(rows, open(f"{t}/MainBoard.json", "w")); b = d.main_board(t)
    L = []
    for ref, kind, n, x, y, a in plugs:
        s = LABEL[ref]
        if ref in ("J11", "J4"): L.append(text(s, 10.6, y - 1.25 * (n - 1), 3.0, 90))
        elif ref == "J12": L.append(text(s, 89, 87.6, 2.8))
        else:
            L.append(text(s, x + 1.25, 89.8, 2.7))
            if s[0] == "L": L.append(text("+", x, 87.2, 3.4))                          # pin 1 is the LED's +
    return add_sockets(b, plugs, g, gv, L), plugs
def power_board(g, gv):
    rows, plugs = read_board("PowerBoard")
    with tempfile.TemporaryDirectory() as t:
        json.dump(rows, open(f"{t}/PowerBoard.json", "w")); b = d.power_board(t)
    L = []
    for ref, kind, n, x, y, a in plugs:
        cx = at(x, y, a, 1.25 * (n - 1) if kind == "XH" else 1.98, 0)[0]
        L.append(text(POWER_LABEL[ref], cx + (-0.5 if ref == "J3" else 0), {"J5": 10.6, "J2": 35.4}.get(ref, 37.7), {"J3": 2.2, "J6": 2.3}.get(ref, 2.7)))
        if ref == "J5": L.append(text("+", x, 13.2, 3.4))
        if ref == "J2": L += [text("+", x, 32.6, 3.4), text("-", x - 3.96, 32.6, 3.4)]
    b = add_sockets(b, plugs, g, gv, L)
    for x, y in m.BLOCKS:                                   # the two back panel blocks, built in (Anthony, 2026-12-30). Their holes in the board are filled: only the back panel screws are left
        x, y = x - m.POWER_AT[0], y - m.POWER_AT[1]
        fill = cq.Workplane(origin=(x, -y, 0)).circle(1.8).extrude(PCB + m.BITE + 0.5)
        b = b.union(m.block().rotate((0, 0, 0), (0, 0, 1), 180).translate((x, -y, PCB - 0.01))).union(fill)
    return b, plugs
# Threaded necks on the main board, and nuts (Anthony, 2026-12-30). Right-handed, made as meshes. Tried on the neck test: the 0.2 nut (1 dot) goes on easily and tightens up (Anthony, 2026-12-30).
NECK_R, DEPTH, PITCH, FLAT, NECK, NUT_T, NUT_GAP = d.NECK_R - 0.1, 0.9, 3.0, 3.9, d.NECK, 6.0, 0.2       # 11.2 mm over the threads, for the 12 mm holes
def screw(z0, z1, grow=0.0, tip=False, mouths=False):       # along z. Crest and root 0.6 wide, sides at 45 degrees
    Z, T = np.linspace(z0, z1, int((z1 - z0) / 0.1) + 1), np.linspace(0, 2 * np.pi, 120, endpoint=False)
    z, t = np.meshgrid(Z, T, indexing="ij")
    u = np.abs((z / PITCH - t / (2 * np.pi)) % 1 - 0.5) * PITCH                     # 0 = middle of the crest
    R = NECK_R + grow - np.clip(u - 0.3, 0, DEPTH)
    if tip: R = np.minimum(R, NECK_R - 1.3 + (z1 - z))
    if mouths: R = np.maximum(R, NECK_R + grow + 0.4 - np.minimum(z - z0, z1 - z))
    n, k = len(T), len(Z); i, j = np.meshgrid(np.arange(k - 1), np.arange(n), indexing="ij"); j2 = (j + 1) % n
    a, b, c, e = (i * n + j).ravel(), (i * n + j2).ravel(), ((i + 1) * n + j2).ravel(), ((i + 1) * n + j).ravel()
    V = np.vstack([np.c_[(R * np.cos(t)).ravel(), (R * np.sin(t)).ravel(), z.ravel()], [[0, 0, z0], [0, 0, z1]]]); q = np.arange(n); q2 = (q + 1) % n
    F = np.vstack([np.c_[a, b, c], np.c_[a, c, e], np.c_[np.full(n, k * n), q2, q], np.c_[np.full(n, k * n + 1), (k - 1) * n + q, (k - 1) * n + q2]])
    return trimesh.Trimesh(V, F, process=False)
def mesh(w):
    with tempfile.TemporaryDirectory() as t:
        cq.exporters.export(w, f"{t}/a.stl", tolerance=0.02, angularTolerance=0.2); return trimesh.load(f"{t}/a.stl")
def neck(x, shoulder, z):                                   # sticks out towards +y from the jack's face, flat underneath so that supports never touch the thread
    s = screw(-3, NECK, tip=True)
    s.apply_transform([[1, 0, 0, x], [0, 0, 1, shoulder], [0, -1, 0, z], [0, 0, 0, 1]])
    return trimesh.boolean.intersection([s, trimesh.creation.box([40, 60, 40], trimesh.transformations.translation_matrix([x, shoulder, z - FLAT + 20]))])
def threaded_main_board(g, gv):
    b, plugs = main_board(g, gv); f = d.STEEL_IN - m.MAIN_AT[1]
    b = b.cut(box(-5, 99, f - 30, f, -5, 40))                                       # the old plain necks off
    return trimesh.boolean.union([mesh(b)] + [neck(x - m.MAIN_AT[0], -f, PCB + d.JACK_AXIS) for x in d.JACK_X]), plugs
def nut(gap=NUT_GAP, dots=0):                               # 20 mm across with finger grips; the jacks are 30 and 36 mm apart
    w = cq.Workplane().circle(10).extrude(NUT_T).faces("<Z or >Z").chamfer(0.5)
    w = w.cut(cq.Workplane().polarArray(11.6, 0, 360, 8).circle(2.6).extrude(NUT_T))
    for i in range(dots): w = w.cut(cq.Workplane(origin=(0, 0, NUT_T - 0.6)).polarArray(7.9, 22.5 + 45 * i, 360, 1).circle(0.8).extrude(2))
    return trimesh.boolean.difference([mesh(w), screw(-0.01, NUT_T + 0.01, gap, mouths=True)])
def row(parts, step): return trimesh.util.concatenate([p.copy().apply_translation([i * step, 0, 0]) for i, p in enumerate(parts)])
def neck_test():                                            # one neck at the board's height, and nuts with 1, 2 and 3 dots: 0.2, 0.3 and 0.4 mm of play
    stub = trimesh.boolean.union([mesh(cq.Workplane().box(18, 9, 17.3, centered=False).translate((-9, -9, 0))), neck(0, 0, PCB + d.JACK_AXIS)])
    nuts = row([nut(c, i + 1) for i, c in enumerate((0.2, 0.3, 0.4))], 23); nuts.apply_translation([-23, -24, 0])
    return trimesh.util.concatenate([stub, nuts])
GAPS, VGAPS = (0.05, 0.10, 0.15, 0.20, 0.25), (0.1, 0.2, 0.3)
def fit_test():                                             # five 2-pin sockets and three battery ones, each with a different gap
    b = box(-1, 46, 0, 32, 0, PCB); L = []; S = []; H = []; W = []
    for i, g in enumerate(GAPS):
        q = xh(2, g); x = 3.5 + i * 9.2; S.append(place(q[0], x, 5, 0)); H.append(place(q[1], x, 5, 0)); L.append(text(str(i + 1), x + 1.25, 11.6, 4))
    for i, g in enumerate(VGAPS):
        q = vh(g); x = 6 + i * 14.5; [l.append(place(w, x, 21.5, 0)) for l, w in zip((S, H, W), q)]; L.append(text("ABC"[i], x + 1.98, 29.4, 4))
    for w in S: b = b.union(w)
    for w in H: b = b.cut(w)
    for w in W + L: b = b.union(w)
    return b
FIT2 = [(2, 0.0, 0), (2, -0.05, 0), (2, -0.10, 0), (2, 0.05, 0.05), (2, 0.05, 0.10), (5, 0.0, 0), (5, -0.05, 0), (5, 0.05, 0.05)]     # pins, gap, grip: sockets 6 to 13
def fit_test_2(five=True):                                           # socket 1 (0.05) was the closest but a little loose (Anthony, 2026-12-30). Walls joined up, as on the main board
    b, S, H, L = box(-1, 51, 0, 28, 0, PCB) if five else box(3, 46.7, 1.4, 13.9, 0, PCB), [], [], []
    for i, (n, g, grip) in enumerate(FIT2 if five else FIT2[:5]):
        x, y = (6.5 + 8.55 * i, 4.6) if n == 2 else (3.4 + 16.1 * (i - 5), 18.4)
        q = xh(n, g, grip); S.append(place(q[0], x, y, 0)); H.append(place(q[1], x, y, 0)); L.append(text(str(i + 6), x + 1.25 * (n - 1), y + 6.8, 3.8))
    for w in S: b = b.union(w)
    for w in H: b = b.cut(w)
    for w in L: b = b.union(w)
    return b
if __name__ == "__main__":
    out, what = sys.argv[1], sys.argv[4:]; g, gv = [float(v) for v in (sys.argv[2:4] + ["0.0", "0.1"][len(sys.argv[2:4]):])]
    make = dict(Plug_fit_test=fit_test, Plug_fit_test_2=fit_test_2, Plug_fit_test_2_two_pin_only=lambda: fit_test_2(False), Neck_and_nut_test=neck_test, **{f"Jack_nuts_x3_dots_{k}": lambda k=k: row([nut((0.2, 0.3, 0.4)[k - 1], k)] * 3, 23) for k in (1, 2, 3)},
                Main_board_dummy=lambda: threaded_main_board(g, gv)[0], Power_board_dummy=lambda: power_board(g, gv)[0])
    for n in what or make:
        w = make[n](); w = w if isinstance(w, trimesh.Trimesh) else mesh(w)
        assert w.is_watertight and w.volume > 0, n
        print(f"{n}: {w.extents.round(1)} mm, {w.volume / 1000:.1f} cm3, {len(w.split())} piece(s)"); w.export(f"{out}/{n}.stl")
