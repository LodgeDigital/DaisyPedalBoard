import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_board_mounts import BASE_HOLES, BLOCKS, BLOCK_Z, REAR, FRONT
import numpy as np
import cadquery as cq

T1, RIN1 = 1.0, 0.8     # sheet 1 (base + walls): 1 mm, inner R 0.8 -> outer R 1.8 mm (JLCCNC standard)
T2, RIN2 = 1.5, 1.25    # sheet 2 (wrap): 1.5 mm, inner R 1.25 -> outer R 2.75 mm (JLCCNC standard)
W, D = 350.0, 160.0
COAT = 0.0 if "plastic" in sys.argv else 0.2       # "plastic" as 2nd argument: for the test prints. Powder coat makes an opening about 0.16 mm smaller (JLCCNC), so every opening is cut this much bigger and ends up at the size given
                        # below (Anthony, 2026-12-27). Not the six M3 threads, which are kept free of powder. The screen opening gets twice as much: the bezel is a close fit
LED = 5.0               # 5 mm LEDs pushed up from behind and glued, no holders. The printed 5.0 hole held one snugly, the 4.7 and 4.8 were too tight (Anthony, 2026-12-25); the LED body measures 4.7, so 5.0 suits the steel too, with paint
HR, HF = REAR, FRONT           # body height rear / front (feet not modelled)
th = math.atan2(HR - HF, D)    # top slope angle
c, s = math.cos(th), math.sin(th)
n_up = np.array([0.0, s, c])   # normal of the sloped top (up/out)
d_dn = np.array([0.0, c, -s])  # direction along slope, rear to front

def z_outer(y):  return HR - y * (HR - HF) / D
def z_under(y):  return z_outer(y) - T2 / c

def strip_profile(wp, pts, t, rin):
    """closed outline (lines + true arcs) of a bent strip of thickness t, from its centreline."""
    pts = [np.array(p, float) for p in pts]
    rc = rin + t / 2
    L = lambda d: np.array([-d[1], d[0]])
    segs = []
    for a, b in zip(pts[:-1], pts[1:]):
        v = b - a; segs.append(v / np.linalg.norm(v))
    n = len(pts)
    arcs = {}
    for i in range(1, n - 1):
        d0, d1 = segs[i - 1], segs[i]
        cr = d0[0] * d1[1] - d0[1] * d1[0]
        phi = math.atan2(abs(cr), float(np.dot(d0, d1)))
        sg = 1.0 if cr > 0 else -1.0
        Tl = rc * math.tan(phi / 2)
        A = pts[i] - d0 * Tl; B = pts[i] + d1 * Tl
        C = A + sg * L(d0) * rc
        u = (A - C) / rc + (B - C) / rc; u = u / np.linalg.norm(u)
        arcs[i] = (A, B, C, u, sg)
    def side(sigma):
        out = []   # list of ('L', end) / ('A', mid, end)
        start = pts[0] + sigma * t / 2 * L(segs[0])
        for i in range(n - 1):
            if i + 1 in arcs:
                A, B, C, u, sg = arcs[i + 1]
                out.append(('L', A + sigma * t / 2 * L(segs[i])))
                r_side = rc - sg * sigma * t / 2
                mid = C + u * r_side
                end = B + sigma * t / 2 * L(segs[i + 1])
                out.append(('A', mid, end))
            else:
                out.append(('L', pts[-1] + sigma * t / 2 * L(segs[i])))
        return start, out
    s_l, left = side(+1)
    s_r, right = side(-1)
    # walk left side forward
    w = wp.moveTo(*s_l)
    for seg in left:
        w = w.lineTo(*seg[1]) if seg[0] == 'L' else w.threePointArc(tuple(seg[1]), tuple(seg[2]))
    # cross to right end, then walk right side backwards
    w = w.lineTo(*(right[-1][-1]))
    pts_r = [s_r] + [seg[-1] for seg in right]
    for k in range(len(right) - 1, -1, -1):
        seg = right[k]; prev = pts_r[k]
        w = w.lineTo(*prev) if seg[0] == 'L' else w.threePointArc(tuple(seg[1]), tuple(prev))
    return w.close()

def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))

# ------------------------------------------------------------------ SHEET 1: base + walls
U = strip_profile(cq.Workplane("XZ"), [(T1/2, 70), (T1/2, T1/2), (W - T1/2, T1/2), (W - T1/2, 70)], T1, RIN1).extrude(-D)
# cut the walls to just below the flange bend
CLEAR = 0.5                    # room between the walls' top flanges and the underside of the wrap, for bend tolerance (0.3) and paint (was 0; Anthony, 2026-12-27)
zc = lambda y: z_under(y) - CLEAR - (RIN1 + T1) / c
cutter = (cq.Workplane("YZ", origin=(-1, 0, 0))
          .polyline([(-1, zc(-1)), (D + 1, zc(D + 1)), (D + 1, 120), (-1, 120)]).close().extrude(W + 2))
U = U.cut(cutter)
# wall flange (bent inwards along the sloping top edge) as an extruded L, trimmed to the wall length
GAP = 0.8                      # between each end wall and the inside of the wrap's front and rear (was 2.0; Anthony, 2026-12-27). Bends vary by about 0.4, and there is paint
Y0, Y1 = T2 + GAP, D - T2 - GAP
F0, F1 = 3.8, D - 3.5          # where the walls' inward flanges start and stop, on their top face; a little shorter than the walls, to stay clear of the wrap's inside bends
org = (0, -20, z_under(-20) - CLEAR)
pl = cq.Plane(origin=org, xDir=(1, 0, 0), normal=tuple(d_dn))
L1 = strip_profile(cq.Workplane(pl), [(T1/2, 10), (T1/2, T1/2), (10, T1/2)], T1, RIN1).extrude(220)
L1 = L1.intersect(box(-1, W + 1, Y0, Y1, 0, 100))
# Every end cut has to go straight through the sheet. The flange and its bend end square to the slope; the wall below loses a small corner to meet them.
# (Until 2026-12-30 a 2 mm rounding, meant for the wall only, also ran across the flange and left a groove part of the way through it. JLC refused it.)
END = lambda y: (y + 20) / c   # distance along the slope from org to y
for s0, s1 in ((0, END(F0)), (END(F1), 230)):
    L1 = L1.cut(cq.Workplane(cq.Plane(origin=tuple(np.array(org) + s0 * d_dn), xDir=(1, 0, 0), normal=tuple(d_dn))).center(10, (RIN1 + T1) / 2 - 5).rect(24, RIN1 + T1 + 10).extrude(s1 - s0))
L2 = L1.mirror("YZ", basePointVector=(W / 2, 0, 0))
sheet1 = U.union(L1).union(L2)
# end notches: remove side-wall bend material above the base plate at both ends
sheet1 = sheet1.cut(box(-1, W + 1, -1, Y0, T1, 100)).cut(box(-1, W + 1, Y1, D + 1, T1, 100))
for y, d, f in ((Y0, -1, F0), (Y1, 1, F1)):
    yt = f - (RIN1 + T1) * s       # where the flange's end meets the bend line, on the wall
    tri = cq.Workplane("YZ", origin=(-1, 0, 0)).polyline([(y + d, zc(y) - 1.5), (y, zc(y) - 1.5), (yt, zc(yt)), (y + d, zc(y + d))]).close().extrude(W + 2)
    sheet1 = sheet1.cut(tri)
# the base plate stops 2.3 mm in from the front and rear, where the wrap's bottom bend comes down onto it (Anthony, 2026-12-27: it stuck out like a ledge)
INSET = Y0                     # 2.3: one straight edge with the walls (2.0 until 2026-12-30, which left a 0.3 mm step at each corner)
for xa, xb in ((-1, 2), (W - 2, W + 1)):       # at the wall bends the edge is one straight cut, level with the wall
    sheet1 = sheet1.cut(box(xa, xb, -1, Y0, -1, 100)).cut(box(xa, xb, Y1, D + 1, -1, 100))
sheet1 = sheet1.cut(box(-1, W + 1, -1, INSET, -1, T1 + 0.01)).cut(box(-1, W + 1, D - INSET, D + 1, -1, T1 + 0.01))
# holes in the base: feet (M3 bolts and nuts, 3.4 clearance; Anthony, 2026-12-28, was M4) and the six M3 screws up into the wrap flanges
FOOT = [(20, 30), (330, 30), (20, 130), (330, 130)]      # moved out from x 35 and 315, to clear the board posts (2026-12-25)
SCREW_X = [60, 175, 290]; SCREW_Y = [9, D - 9]
base_h = cq.Workplane("XY", origin=(0, 0, -1)).pushPoints(FOOT).circle((3.4 + COAT) / 2).extrude(4)
base_h = base_h.union(cq.Workplane("XY", origin=(0, 0, -1)).pushPoints([(x, y) for x in SCREW_X for y in SCREW_Y]).circle((4.5 + COAT) / 2).extrude(4))
# printed support posts: self-tapping screw hole 4.5 (rear) and locating peg hole 4.2 (front), 22 mm apart, y from the rear
POST_X = [140, 210]; POST_SCREW_Y = 109; POST_PEG_Y = 131
base_h = base_h.union(cq.Workplane("XY", origin=(0, 0, -1)).pushPoints([(x, POST_SCREW_Y) for x in POST_X]).circle((4.5 + COAT) / 2).extrude(4))
base_h = base_h.union(cq.Workplane("XY", origin=(0, 0, -1)).pushPoints([(x, POST_PEG_Y) for x in POST_X]).circle((4.2 + COAT) / 2).extrude(4))
base_h = base_h.union(cq.Workplane("XY", origin=(0, 0, -1)).pushPoints(BASE_HOLES).circle((4.5 + COAT) / 2).extrude(4))      # board posts and seat
sheet1 = sheet1.cut(base_h)

# ------------------------------------------------------------------ SHEET 2: the wrap
zf = T1 + T2 / 2                      # flange centre height (sits on the 1.5 mm base)
# centreline of the top = outer slope shifted down by T/2
# exact: centreline passes through (0 - T/2*s, HR - T/2*c) with direction (c,-s)
def zcl(y): return (HR - (T2/2)*c) - (y + (T2/2)*s) * math.tan(th)
yr, yf = T2/2, D - T2/2
pts = [(15, zf), (yr, zf), (yr, zcl(yr)), (yf, zcl(yf)), (yf, zf), (D - 15, zf)]
wrap = strip_profile(cq.Workplane("YZ"), pts, T2, RIN2).extrude(W)
# The wrap's flanges start LIP mm in from each end, so that the base's walls and their inward flanges pass them when the one-piece base goes in from below.
# (Until 2026-12-27 they caught each other by 6 mm at all four corners; the printed halves slide on from the sides, so they never showed it.)
LIP = 12.0
def corner(x0, x1, y0, y1, z0, z1):     # the same box at all four corners, given for the rear left one
    xs, ys = ((x0, x1), (W - x1, W - x0)), ((y0, y1), (D - y1, D - y0))
    return [box(*x, *y, z0, z1) for x in xs for y in ys]
def round4(x, y, r, dx, dy):         # what a rounded corner of radius r takes away, or fills, at (x, y); dx, dy point into the curve
    out = []
    for fx in (lambda v: v, lambda v: W - v):
        for fy in (lambda v: v, lambda v: D - v):
            q = box(min(fx(x), fx(x + dx * r)), max(fx(x), fx(x + dx * r)), min(fy(y), fy(y + dy * r)), max(fy(y), fy(y + dy * r)), T1 - 0.1, T1 + T2 + 0.1)
            out.append(q.cut(cq.Workplane("XY", origin=(fx(x + dx * r), fy(y + dy * r), T1 - 0.2)).circle(r).extrude(T2 + 0.4)))
    return out
# JLCCNC needs 6 mm of sheet past a bend in 1.5 mm steel, so the ends can't be bent without a lip. They stay straight down to the base plate instead,
# parted from the bent lip by a relief slit (Anthony agreed by picture, 2026-12-27).
SLIT, ZR = 1.5, T1 + T2 + RIN2 + 0.75          # slit width, and its top: 0.75 mm above the start of the bend
for q in corner(-1, LIP, -1, 17, 0, ZR): wrap = wrap.cut(q)
for q in corner(0, LIP - SLIT, 0, T2, T1, ZR): wrap = wrap.union(q)
for q in round4(LIP, 15.0, 2.0, 1, -1): wrap = wrap.cut(q)                        # outside corner of the lip, radius 2
# M3 tap-drill holes in the flanges (drilled to 2.5 mm; tap or clinch nut by the fabricator)
fl = cq.Workplane("XY", origin=(0, 0, 0)).pushPoints([(x, y) for x in SCREW_X for y in SCREW_Y]).circle(2.5 / 2).extrude(5)
wrap = wrap.cut(fl)
# rear face holes (normal to Y)
ZJ = 21.0          # centre height of every opening, same as Z in build_back_panel.py: the layout there is copied here
def ycyl(x, z, dia):  return cq.Workplane("XZ", origin=(0, -2, 0)).center(x, z).circle((dia + COAT) / 2).extrude(-6)
def ycut(x, z, w, h, slot=False):
    p = cq.Workplane("XZ", origin=(0, -2, 0)).center(x, z)
    return (p.slot2D(w + COAT, h + COAT) if slot else p.rect(w + COAT, h + COAT)).extrude(-6)
rear = ycyl(238, ZJ, 12.0).union(ycyl(268, ZJ, 12.0)).union(ycyl(304, ZJ, 12.0))      # guitar in, foot pedal, amp out (Neutrik, on the main board)
rear = rear.union(ycyl(150, ZJ, 12.2))                                                # screw-cap USB lead: its thread measures 11.5, but it needs 12.2 (Anthony, 2026-12-28)
rear = rear.union(ycut(99, ZJ, 14.0, 9.0))                                            # on/off rocker, snap-in: the real one fits a printed 14 x 9 hole (Anthony, 2026-12-27)
rear = rear.union(ycut(60, ZJ, 13.2, 7.4, slot=True)).union(ycyl(BLOCKS[0][0], BLOCK_Z, 3.4)).union(ycyl(BLOCKS[1][0], BLOCK_Z, 3.4))   # USB-C power, and its two M3 bracket screws
rear = rear.union(ycyl(60, 33.0, LED))     # charge light, above the USB power socket (same place as in build_back_panel.py)
wrap = wrap.cut(rear)
# holes in the sloped top, cut square to the sheet. (x, s): s = distance down the slope from the rear top fold
tp = cq.Plane(origin=(0, 0, HR), xDir=(1, 0, 0), normal=tuple(n_up))
def top_ws(): return cq.Workplane(tp).workplane(offset=-4)
top = top_ws().pushPoints([(x, 127) for x in (35, 105, 175, 245, 315)]).circle(6.25 + COAT / 2).extrude(8)       # stomp switches 12.5 mm
top = top.union(top_ws().pushPoints([(26, 50), (324, 50)]).circle(6.25 + COAT / 2).extrude(8))                      # preset switches: back, forward
top = top.union(top_ws().pushPoints([(x, 105.5) for x in (35, 105, 175, 245, 315)]).circle((LED + COAT) / 2).extrude(8))   # slot LEDs, midway between the bezel edge (93) and the switch nut (118, corner of an 18 mm nut)
top = top.union(top_ws().center(175, 50).rect(230, 78).extrude(8).edges("|Z").edges().fillet(0.01) if False else
                top_ws().center(175, 50).rect(230 + 2 * COAT, 78 + 2 * COAT).extrude(8))                                    # screen cut-out
wrap = wrap.cut(top)

# ------------------------------------------------------------------ checks and export
# Everything above counts x from the player's left, with y from the rear and z up. That is a left-handed set of axes, so the shape built so far is
# the mirror image of the real case (it only shows in the rear holes). Mirror both sheets, so that the exported files are the real thing:
# in the STEP files x runs from the player's right. (Found 2026-12-25: the first files with the new back holes had them the wrong way round.)
def real(shape): return shape.mirror("YZ", basePointVector=(W / 2, 0, 0))
sheet1, wrap = real(sheet1), real(wrap)
def open_at(x_player, z): return not wrap.val().isInside(cq.Vector(W - x_player, T2 / 2, z))
assert open_at(304, ZJ) and open_at(150, ZJ) and open_at(99, ZJ) and not open_at(W - 238, ZJ) and not open_at(W - 150, ZJ)
out = sys.argv[1]
for name, sh in (("Sheet1_base_and_walls", sheet1), ("Sheet2_wrap", wrap)):
    solid = sh.val()
    bb = solid.BoundingBox()
    print(f"{name}: solids={len(sh.solids().vals())} valid={solid.isValid()} vol={solid.Volume():.0f} mm3 "
          f"bbox x {bb.xmin:.2f}..{bb.xmax:.2f} y {bb.ymin:.2f}..{bb.ymax:.2f} z {bb.zmin:.2f}..{bb.zmax:.2f} "
          f"mass(steel)={solid.Volume()*7.85e-6:.2f} kg")
inter = sheet1.intersect(wrap)
print("interference volume between sheets:", round(inter.val().Volume(), 3) if inter.vals() else 0)
cq.exporters.export(sheet1, f"{out}/Pedal_Sheet1_base_and_walls_1mm.step")
cq.exporters.export(wrap, f"{out}/Pedal_Sheet2_wrap_1p5mm.step")
asm = cq.Workplane("XY").add(sheet1.val()).add(wrap.val())
cq.exporters.export(cq.Workplane("XY").newObject([cq.Compound.makeCompound([sheet1.val(), wrap.val()])]),
                    f"{out}/Pedal_case_assembly_reference.step")
import pickle
open(f"{out}/ok.txt", "w").write("done")
