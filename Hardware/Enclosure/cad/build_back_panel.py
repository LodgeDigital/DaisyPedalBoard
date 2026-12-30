"""Proposed back panel with the jacks on the PCB: test strips to print, a clearance check and a layout picture.
build_case.py has a copy of these holes (since 2026-12-25), so change both. Nothing goes to the steel shop until the real parts have been tried.
Usage: python3 cad/build_back_panel.py out_dir
x is across from the rear left (seen from the player's side), y is from the rear, z is up from the underside of the base."""
import sys, math, cadquery as cq
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch
out = sys.argv[1]

T = 1.5                       # rear wall
Z = 21.0                      # centre height of every opening (was 31)
JACK_AXIS = 8.14              # jack centre above the board's top face (Neutrik drawing ST-NMJ6HCD2)
JACK_W, JACK_D, JACK_H = 18.2, 23.5, 15.7   # body, same drawing
# Guitar in is the jack furthest from the screen's ribbon cable (x about 282)
JACKS = [(238, "GUITAR IN"), (268, "FOOT PEDAL"), (304, "AMP OUT")]   # 30 and 36 apart, to clear the ribbon plug; Anthony has pedals with 21 to 22
JACK_HOLE = 12.0              # Neutrik's drawing gives 11.4 mm; 0.6 mm more lets three jacks on one rigid board line up. The nut covers it
DATA = (150, 12.2)            # the screw-cap USB panel cable: its thread measures 11.5, but it needs 12.2 (Anthony, 2026-12-28)
SWITCH = (99, 14.0, 9.0)      # snap-in rocker: x, width, height. The real one fits the printed 14 x 9 trial hole (Anthony, 2026-12-27)
USB = (60, 13.2, 7.4)         # opening for the cable's plug body (12.35 x 6.5 at most in the USB-C standard)
LIGHT = (60, 33.0, 5.0)       # charge light above the USB socket: x, z, hole for a 5 mm LED pushed in from behind and glued, no holder. ESTIMATE
LED_TRIAL = [(112, 4.7), (123, 4.8), (134, 5.0)]   # on the printed power strip only: which hole suits the real LEDs?
ROCKER_TRIAL = [(198, 13.0, 8.0), (217, 14.0, 9.0)]   # on the printed strips only, the first guesses; 14 x 9 was the one that fitted
JOINT = 180.0                 # the strips clip together here with a flat dovetail
from build_board_mounts import BLOCKS, BLOCK_Z, REAR      # M3 screws above the USB socket, into the printed blocks that hold the power board
MAIN = (220, 314, 3.0, 103.0)  # x0, x1, y0, y1: 94 x 100. Stops clear of the right preset switch
POWER = (37, 87, 2.0, 49.0)   # 50 x 47, from PowerBoard/build_board.py. Clear of the left preset switch (x 26) and the toggle
BATTERY = (112, 198, 27, 88, 21)
PCB = 1.6
JP1_X = 175 + 107.6           # the screen's 2 x 20 header, midway between its rows (datasheet p. 9)
PLUG = 15.0                   # ribbon plug with its cable, behind the screen's own board. ESTIMATE
# The main board's 2 x 20 box header lies on its side and opens to the right (y 33 to 91). The side walls come off with the base, so the
# plug can be reached by hand from there. The slack of a 10 to 15 cm ribbon bulges to the right, under the preset switch.
BOX_X0, BOX_X1 = 290, 299     # header body. ESTIMATE
PLUG_X1 = 311                 # end of the plug with the ribbon folded over. ESTIMATE
BOX_H = 10.0                  # height of the header lying down. ESTIMATE
SWITCH_DEPTH = 23.1           # preset switch below the lid's underside, set as low as it goes (measured from Anthony's photos, 2026-12-25; tags come off the side)
top = Z - JACK_AXIS           # top face of the main board

# ---------- clearance under the lid (screen stack from build_screen_mount.py: retainer bar to 14.45, screw heads about 2 more) ----------
S = 30 / 160; C = math.cos(math.atan(S))
def lid(y, depth): return REAR - y * S - depth / C
SCREEN_Y = (11, 89); SCREEN_BACK = 11.95; STACK = 16.45
def room(y): return lid(y, STACK if SCREEN_Y[0] <= y <= SCREEN_Y[1] else 1.5) - top
print(f"main board: top face at z {top:.1f}, underside {top-PCB:.1f}")
for name, y, need in (("jack bodies", JACK_D + 1.5, JACK_H), ("the Seed on its sockets, front edge", 68, 14), ("capacitors at the screen's front edge", 89, 7.7 + 2)):
    print(f"  {name}: {room(y):.1f} mm above the board, {need} needed")
    assert room(y) > need
print(f"battery pack: {lid(BATTERY[3], STACK) - 1.0:.1f} mm high space at its front edge, {BATTERY[4]} needed")
assert lid(BATTERY[3], STACK) - 1.0 > BATTERY[4]
DATA_DEEP, DATA_BODY = 17.3, 16.0      # screw-cap USB behind the steel: depth measured by Anthony, 2026-12-25; width read off the photo, ESTIMATE
gap = BATTERY[2] - (T + DATA_DEEP)
over = lid(BATTERY[2], STACK) - (1.0 + BATTERY[4])
print(f"behind the screw-cap USB: {gap:.1f} mm to the battery, then {over:.1f} mm above the battery for its 4 mm cable")
assert gap >= 5 and over > 8 and lid(T + DATA_DEEP, STACK) > Z + DATA_BODY / 2
assert MAIN[1] <= 324 - 10                             # right preset switch, taken as 20 mm across. ESTIMATE
assert all(abs(x - JP1_X) >= JACK_W / 2 + 3 for x, _ in JACKS)
for y in (25, 50, 75): print(f"under the screen's ribbon plug, y {y}: {lid(y, SCREEN_BACK + PLUG) - top:.1f} mm above the main board")
assert lid(75, SCREEN_BACK + PLUG) - top > 5
print(f"over the main board's box header, y 89: {lid(89, STACK) - top:.1f} mm, {BOX_H} needed")
assert lid(89, STACK) - top > BOX_H and PLUG_X1 < 324 - 10
bulge = lid(59, 1.5 + SWITCH_DEPTH) - 1.0
print(f"for the ribbon's bulge between the preset switch and the base: {bulge:.1f} mm high, {349 - PLUG_X1} mm wide")
assert bulge > 10
assert MAIN[0] >= 210 + 8 # support post at x 210
assert POWER[0] >= 26 + 10 and POWER[1] <= SWITCH[0] - 10 and POWER[1] < BATTERY[0]   # preset switch and toggle, taken as 20 mm across. ESTIMATE
print(f"power board, front edge: {lid(POWER[3], STACK) - (Z - 1.6):.1f} mm above it under the screen, 12 needed for its plugs")
assert lid(POWER[3], STACK) - (Z - 1.6) > 12
for (a, _), (b, _) in zip(JACKS, JACKS[1:]): assert b - a >= 22     # room for fat plugs and fingers

# ---------- the strips, lying on the bed with the outside face up; seen from behind, so x runs right to left ----------
def strip(x0, x1, z0=3.0, z1=52.0):
    s = cq.Workplane("XY").box(x1 - x0, z1 - z0, T, centered=False)
    P = lambda x, z: (x1 - x, z - z0)
    def hole(x, d, z=Z):
        nonlocal s
        if x0 < x < x1: s = s.cut(cq.Workplane("XY", origin=(0, 0, -1)).center(*P(x, z)).circle(d / 2).extrude(T + 2))
    def label(x, text, z=43.0):
        nonlocal s
        if x0 < x < x1:
            s = s.cut(cq.Workplane("XY", origin=(0, 0, T - 0.5)).center(*P(x, z)).text(text, 5, 1.0, combine=False, kind="bold"))
    for x, t in JACKS: hole(x, JACK_HOLE); label(x, t.split()[0] if t != "AMP OUT" else "AMP")
    hole(*DATA); label(DATA[0], "UPDATE")
    if x0 < SWITCH[0] < x1:
        s = s.cut(cq.Workplane("XY", origin=(0, 0, -1)).center(*P(SWITCH[0], Z)).rect(SWITCH[1], SWITCH[2]).extrude(T + 2)); label(SWITCH[0], "POWER")
    for x, _ in BLOCKS: hole(x, 3.4, BLOCK_Z)
    hole(LIGHT[0], LIGHT[2], LIGHT[1])
    for x, d in LED_TRIAL: hole(x, d, 12.0); label(x, str(d), 19.5)
    if x0 < USB[0] < x1:
        s = s.cut(cq.Workplane("XY", origin=(0, 0, -1)).center(*P(USB[0], Z)).slot2D(USB[1], USB[2]).extrude(T + 2))
        label(USB[0], "5V USB-C")
    return s
X0, X1 = 4.0, 346.0
whole = strip(X0, X1)
for x, w, h in ROCKER_TRIAL:
    whole = whole.cut(cq.Workplane("XY", origin=(0, 0, -1)).center(X1 - x, Z - 3.0).rect(w, h).extrude(T + 2))
    whole = whole.cut(cq.Workplane("XY", origin=(0, 0, T - 0.5)).center(X1 - x, Z + 6.5).text(f"{w:g}x{h:g}", 4, 1.0, combine=False, kind="bold"))
J = X1 - JOINT
def tongue(gap):                       # dovetail pointing at the jacks half
    return (cq.Workplane("XY", origin=(0, 0, -1)).polyline([(J + 1, 24.5 - 5 - gap), (J - 8 - gap, 24.5 - 8 - gap), (J - 8 - gap, 24.5 + 8 + gap), (J + 1, 24.5 + 5 + gap)])
            .close().extrude(T + 2))
side = lambda a, b: cq.Workplane("XY").box(b - a, 100, 20, centered=False).translate((a, -20, -5))
jacks = whole.intersect(side(-5, J)).cut(tongue(0.15))
power = whole.intersect(side(J, 400)).union(whole.intersect(tongue(0.0)))
for name, s in (("Back_panel_jacks", jacks), ("Back_panel_power", power)):
    v = s.val(); bb = v.BoundingBox()
    assert v.isValid() and len(s.solids().vals()) == 1
    cq.exporters.export(s, f"{out}/{name}_test_print.stl")
    print(f"{name}: {bb.xlen:.0f} x {bb.ylen:.0f} x {bb.zlen:.1f} mm")
print("the two strips overlap by", round(jacks.intersect(power).val().Volume(), 3) if jacks.intersect(power).vals() else 0, "mm3")

# ---------- the picture ----------
fig, (a, b) = plt.subplots(2, 1, figsize=(13, 10.4), gridspec_kw={"height_ratios": [60, 160]}, facecolor="white")
R = lambda x: 350 - x
a.set_title("The back, seen from behind", loc="left", fontsize=15, weight="bold")
a.add_patch(Rectangle((0, 1), 350, 59, fc="#d9dde1", ec="#333", lw=1.5))
for x, t in JACKS:
    a.add_patch(Circle((R(x), Z), 8, fc="#333")); a.add_patch(Circle((R(x), Z), 3.3, fc="black", ec="#aaa")); a.text(R(x), 40, t, ha="center", fontsize=11, weight="bold")
a.add_patch(Circle((R(DATA[0]), Z), 11, fc="#555", ec="#222")); a.text(R(DATA[0]), 40, "UPDATE\n(screw cap)", ha="center", fontsize=11, weight="bold")
a.add_patch(Rectangle((R(SWITCH[0]) - 7.5, Z - 4.5), 15, 9, fc="#222", ec="#000")); a.text(R(SWITCH[0]), 40, "ON / OFF", ha="center", fontsize=11, weight="bold")
a.add_patch(FancyBboxPatch((R(USB[0]) - 4, Z - 1), 8, 2, boxstyle="round,pad=2.7", fc="black"))
for x, _ in BLOCKS: a.add_patch(Circle((R(x), BLOCK_Z), 2.6, fc="#999", ec="#333"))
a.add_patch(Circle((R(LIGHT[0]), LIGHT[1]), 2.4, fc="#d22", ec="#333")); a.text(R(LIGHT[0]) + 8, LIGHT[1], "charge light", va="center", fontsize=9)
a.text(R(USB[0]), 43, "5V USB-C", ha="center", fontsize=11, weight="bold")
b.set_title("Inside, seen from above with the lid off (back of the pedal at the top)", loc="left", fontsize=15, weight="bold")
b.add_patch(Rectangle((0, 0), 350, 160, fc="#f3f4f6", ec="#333", lw=1.5))
b.add_patch(Rectangle((52, 11), 246, 78, fill=False, ec="#4477aa", ls="--", lw=1.5)); 
b.text(55, 97, "dashed: the screen above", color="#4477aa", fontsize=11, ha="left")
def board(r, c, t, ty):
    b.add_patch(Rectangle((r[0], r[2]), r[1] - r[0], r[3] - r[2], fc=c, ec="#222", alpha=.9)); b.text((r[0] + r[1]) / 2 - (12 if r is MAIN else 0), ty, t, ha="center", va="center", fontsize=12, weight="bold", color="white")
board(MAIN, "#2e7d4f", "MAIN BOARD\n94 x 100 mm", 86); board(POWER, "#b3541e", "POWER\nBOARD\n50 x 47 mm", 26)
for x, t in JACKS: b.add_patch(Rectangle((x - JACK_W / 2, 1.5), JACK_W, JACK_D, fc="#222")); b.text(x, 12, t.replace(" ", "\n"), color="white", ha="center", va="center", fontsize=8.5)
b.add_patch(Rectangle((220, 48), 51, 18, fc="#111")); b.text(245, 57, "Seed", color="white", ha="center", va="center", fontsize=11)
b.plot([220, 206, 206, 150, 150], [57, 57, 21, 21, 8], color="#777", lw=5, solid_joinstyle="round", zorder=5); b.text(180, 17, "USB lead", fontsize=10, color="#555", ha="center")
b.add_patch(Rectangle((142, 0), 16, 16, fc="#555", zorder=6)); b.add_patch(Rectangle((SWITCH[0] - 5, 0), 10, 16, fc="#888"))
b.plot([94, 87], [14, 40], color="#a33", lw=2)
b.plot([224, 212, 212, 104, 104, 72], [86, 86, 93, 93, 45, 45], color="#a33", lw=3, zorder=1); b.text(101, 70, "5 V cable", fontsize=10, color="#a33", ha="right")
b.add_patch(Rectangle((BATTERY[0], BATTERY[2]), BATTERY[1] - BATTERY[0], BATTERY[3] - BATTERY[2], fill=False, ec="#a33", ls=":", lw=2)); b.text(155, 50, "battery pack\n(space 86 x 61)", ha="center", va="center", fontsize=11, color="#a33")
b.add_patch(FancyBboxPatch((JP1_X, 34), 340 - JP1_X, 46, boxstyle="round,pad=2", fc="#7a8aa0", ec="#456", alpha=.75, zorder=7))
b.add_patch(Rectangle((JP1_X - 3, 21), 6, 58, fc="#223", zorder=8)); b.add_patch(Rectangle((BOX_X0, 33), PLUG_X1 - 4 - BOX_X0, 58, fc="#223", zorder=8))
b.text(JP1_X, 50, "screen plug", color="white", rotation=90, ha="center", va="center", fontsize=8.5, zorder=9)
b.text((BOX_X0 + PLUG_X1 - 4) / 2, 62, "board plug", color="white", rotation=90, ha="center", va="center", fontsize=9, zorder=9)
b.text(326, 71, "ribbon\nslack", ha="center", va="center", fontsize=9.5, zorder=9, weight="bold")
for x in (140, 210): b.add_patch(FancyBboxPatch((x - 4, 97), 8, 24, boxstyle="round,pad=4", fc="#ddd", ec="#888"))
for x in (35, 105, 175, 245, 315): b.add_patch(Circle((x, 127 * C), 9, fc="#ccc", ec="#555"))
for x in (26, 324): b.add_patch(Circle((x, 50 * C), 9, fc="#ccc", ec="#555", alpha=.85))
b.text(175, 146, "seven footswitches, on plug-in leads", ha="center", fontsize=11, color="#444")
for ax, h in ((a, 62), (b, 162)): ax.set_xlim(-3, 353); ax.set_aspect("equal"); ax.axis("off")
a.set_ylim(-2, 63); b.set_ylim(163, -3)
fig.tight_layout(); fig.savefig(f"{out}/back_panel_layout.png", dpi=130)
