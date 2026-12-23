"""Proposed back panel with the jacks on the PCB: test strips to print, a clearance check and a layout picture.
The steel files (build_case.py) are NOT changed by this: they follow once the strips have been tried with the real parts.
Usage: python3 cad/build_back_panel.py out_dir
x is across from the rear left (seen from the player's side), y is from the rear, z is up from the underside of the base."""
import sys, math, cadquery as cq
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, FancyBboxPatch
out = sys.argv[1]

T = 1.5                       # rear wall
Z = 22.0                      # centre height of every opening (was 31). ESTIMATE until the jacks are measured
JACK_AXIS = 9.0               # jack centre above the board's top face. ESTIMATE: measure the real Neutrik jack
JACK_W, JACK_D, JACK_H = 18.3, 20.5, 18.0   # body: width and depth from the KiCad footprint, height is an ESTIMATE
JACKS = [(40, "GUITAR IN"), (80, "FOOT PEDAL"), (120, "AMP OUT")]
JACK_HOLE = 11.6              # Neutrik gives 11.4 mm for the NMJ chassis shape; 0.2 mm added for the print
DATA = (200, 15.0)            # the screw-cap USB panel cable
SWITCH = (262, 6.5)           # miniature toggle with a 6 mm or 1/4 inch bush
USB = (300, 13.2, 7.4)        # opening for the cable's plug body (12.35 x 6.5 at most in the USB-C standard)
BRACKET = 15.0                # M3 screws either side of the USB socket, for the brackets that hold the power board
MAIN = (30, 130, 3.0, 103.0)  # x0, x1, y0, y1: 100 x 100
POWER = (278, 322, 3.0, 40.0)  # stops short of the preset switch above
BATTERY = (152, 238, 27, 88, 21)
PCB = 1.6
top = Z - JACK_AXIS           # top face of the main board

# ---------- clearance under the lid (screen stack from build_screen_mount.py: retainer bar to 13.0, screw heads about 2 more) ----------
S = 30 / 160; C = math.cos(math.atan(S))
def lid(y, depth): return 60 - y * S - depth / C
SCREEN_Y = (11, 89); STACK = 15.0
def room(y): return lid(y, STACK if SCREEN_Y[0] <= y <= SCREEN_Y[1] else 1.5) - top
print(f"main board: top face at z {top:.1f}, underside {top-PCB:.1f}")
for name, y, need in (("jack bodies", JACK_D + 1.5, JACK_H), ("board at the screen's front edge", 89, 14), ("mid board", 50, 14)):
    print(f"  {name}: {room(y):.1f} mm above the board, {need} needed")
    assert room(y) > need
print(f"battery pack: {lid(BATTERY[3], STACK) - 1.0:.1f} mm high space at its front edge, {BATTERY[4]} needed")
assert lid(BATTERY[3], STACK) - 1.0 > BATTERY[4]
under_switch = lid(50, 1.5) - 30.0 - top               # preset switches at x 26 and 324, taken as 30 mm deep. ESTIMATE
print(f"left preset switch: {under_switch:.1f} mm between its lugs and the main board's left edge (keep that corner bare)")
assert under_switch > 5
assert MAIN[1] <= 140 - 8 and POWER[1] < 349          # support post at x 140, side wall
for (a, _), (b, _) in zip(JACKS, JACKS[1:]): assert b - a >= 30     # room for fat plugs and fingers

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
    for x, t in JACKS: hole(x, JACK_HOLE); label(x, t)
    hole(*DATA); label(DATA[0], "UPDATE")
    hole(*SWITCH); label(SWITCH[0], "POWER")
    for d in (-BRACKET, BRACKET): hole(USB[0] + d, 3.4)
    if x0 < USB[0] < x1:
        s = s.cut(cq.Workplane("XY", origin=(0, 0, -1)).center(*P(USB[0], Z)).slot2D(USB[1], USB[2]).extrude(T + 2))
        label(USB[0], "5V USB-C")
    return s
for name, a, b in (("Back_panel_jacks", 20, 140), ("Back_panel_power", 180, 325)):
    s = strip(a, b); v = s.val(); bb = v.BoundingBox()
    assert v.isValid() and len(s.solids().vals()) == 1
    cq.exporters.export(s, f"{out}/{name}_test_print.stl")
    print(f"{name}: {bb.xlen:.0f} x {bb.ylen:.0f} x {bb.zlen:.1f} mm")

# ---------- the picture ----------
fig, (a, b) = plt.subplots(2, 1, figsize=(13, 10.4), gridspec_kw={"height_ratios": [60, 160]}, facecolor="white")
R = lambda x: 350 - x
a.set_title("The back, seen from behind", loc="left", fontsize=15, weight="bold")
a.add_patch(Rectangle((0, 1), 350, 59, fc="#d9dde1", ec="#333", lw=1.5))
for x, t in JACKS:
    a.add_patch(Circle((R(x), Z), 8, fc="#333")); a.add_patch(Circle((R(x), Z), 3.3, fc="black", ec="#aaa")); a.text(R(x), 40, t, ha="center", fontsize=11, weight="bold")
a.add_patch(Circle((R(DATA[0]), Z), 11, fc="#555", ec="#222")); a.text(R(DATA[0]), 40, "UPDATE\n(screw cap)", ha="center", fontsize=11, weight="bold")
a.add_patch(Circle((R(SWITCH[0]), Z), 5, fc="#bbb", ec="#333")); a.add_patch(Rectangle((R(SWITCH[0]) - 1.5, Z), 3, 11, fc="#eee", ec="#333")); a.text(R(SWITCH[0]), 40, "ON / OFF", ha="center", fontsize=11, weight="bold")
a.add_patch(FancyBboxPatch((R(USB[0]) - 4, Z - 1), 8, 2, boxstyle="round,pad=2.7", fc="black"))
for d in (-BRACKET, BRACKET): a.add_patch(Circle((R(USB[0]) + d, Z), 2.6, fc="#999", ec="#333"))
a.text(R(USB[0]), 40, "5V USB-C", ha="center", fontsize=11, weight="bold")
b.set_title("Inside, seen from above with the lid off (back of the pedal at the top)", loc="left", fontsize=15, weight="bold")
b.add_patch(Rectangle((0, 0), 350, 160, fc="#f3f4f6", ec="#333", lw=1.5))
b.add_patch(Rectangle((52, 11), 246, 78, fill=False, ec="#4477aa", ls="--", lw=1.5)); 
b.text(245, 97, "dashed: the screen above", color="#4477aa", fontsize=11, ha="left")
def board(r, c, t, ty):
    b.add_patch(Rectangle((r[0], r[2]), r[1] - r[0], r[3] - r[2], fc=c, ec="#222", alpha=.9)); b.text((r[0] + r[1]) / 2, ty, t, ha="center", va="center", fontsize=12, weight="bold", color="white")
board(MAIN, "#2e7d4f", "MAIN BOARD\n100 x 100 mm", 86); board(POWER, "#b3541e", "POWER\nBOARD\n44 x 37", 26)
for x, t in JACKS: b.add_patch(Rectangle((x - JACK_W / 2, 1.5), JACK_W, JACK_D, fc="#222")); b.text(x, 12, t.replace(" ", "\n"), color="white", ha="center", va="center", fontsize=8.5)
b.add_patch(Rectangle((79, 48), 51, 18, fc="#111")); b.text(104, 57, "Seed", color="white", ha="center", va="center", fontsize=11)
b.plot([130, 144, 144, 200, 200], [57, 57, 21, 21, 8], color="#777", lw=5, solid_joinstyle="round", zorder=5); b.text(168, 17, "USB lead", fontsize=10, color="#555", ha="center")
b.add_patch(Rectangle((192, 0), 16, 16, fc="#555", zorder=6)); b.add_patch(Rectangle((257, 0), 10, 16, fc="#888"))
b.plot([267, 278], [14, 22], color="#a33", lw=2)
b.plot([130, 252, 252, 278], [92, 92, 34, 34], color="#a33", lw=3, zorder=1); b.text(256, 62, "5 V cable", fontsize=10, color="#a33")
b.add_patch(Rectangle((BATTERY[0], BATTERY[2]), BATTERY[1] - BATTERY[0], BATTERY[3] - BATTERY[2], fill=False, ec="#a33", ls=":", lw=2)); b.text(208, 40, "space for a battery\npack later", ha="center", va="center", fontsize=11, color="#a33")
for x in (140, 210): b.add_patch(FancyBboxPatch((x - 4, 97), 8, 24, boxstyle="round,pad=4", fc="#ddd", ec="#888"))
for x in (35, 105, 175, 245, 315): b.add_patch(Circle((x, 122 * C), 9, fc="#ccc", ec="#555"))
for x in (26, 324): b.add_patch(Circle((x, 50 * C), 9, fc="#ccc", ec="#555", alpha=.85))
b.text(175, 146, "seven footswitches, on plug-in leads", ha="center", fontsize=11, color="#444")
for ax, h in ((a, 62), (b, 162)): ax.set_xlim(-3, 353); ax.set_aspect("equal"); ax.axis("off")
a.set_ylim(-2, 63); b.set_ylim(163, -3)
fig.tight_layout(); fig.savefig(f"{out}/back_panel_layout.png", dpi=130)
