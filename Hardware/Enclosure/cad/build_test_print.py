"""Test-fit print pieces of the whole case (plastic stand-in for the steel). Splits each sheet at X = CUT so every piece
fits a 256 x 256 mm bed. The wrap is turned so its sloped top lies flat on the bed, outer face down.
Glue-on lap tabs (printed pieces only, not part of the steel design) are added on the inside faces across the cut:
each tab is fused to one half and overhangs the other by HALF mm, alternating between halves.
Usage: python3 cad/build_test_print.py plastic_step_dir out_dir     (STEP files from build_case.py's "plastic" option, without the powder coat allowance)"""
import sys, math, cadquery as cq
step, out = sys.argv[1], sys.argv[2]
def flip(w): return w.mirror("YZ", basePointVector=(175, 0, 0))   # the STEP files count x from the player's right; the sums here count from the left, so flip on the way in and back on the way out
CUT, HALF, TH = 124.0, 6.0, 2.0        # cut line (between the on/off switch and the screw-cap USB hole, clear of the posts and switch nuts), overlap each side, tab thickness
THETA = math.degrees(math.atan(30/160)); ROT = 180 + THETA
PEN = 0.2                      # how far the owner's part of a tab dips into its own sheet, so the tab fuses to it
def box(r):                    # r = {'x':(lo,hi),'y':(lo,hi),'z':(lo,hi)}
    return cq.Workplane("XY").box(r['x'][1]-r['x'][0], r['y'][1]-r['y'][0], r['z'][1]-r['z'][0], centered=False).translate((r['x'][0], r['y'][0], r['z'][0]))
def lap(owner_left, axis, face, d, **spans):
    """Tab on the inner face (coordinate `face` along `axis`, tab grows in direction d) across the cut. The part on the owner's side
    dips PEN into the owner's sheet; the part over the other half sits flush on it."""
    def thick(pen): return (face - pen, face + TH) if d > 0 else (face - TH, face + pen)
    own = dict(spans); oth = dict(spans)
    own['x'] = (CUT-HALF, CUT) if owner_left else (CUT, CUT+HALF)
    oth['x'] = (CUT, CUT+HALF) if owner_left else (CUT-HALF, CUT)
    own[axis] = thick(PEN); oth[axis] = thick(0)
    return box(own).union(box(oth))
def half(shape, left):
    b = shape.val().BoundingBox()
    x0, x1 = (b.xmin-1, CUT) if left else (CUT, b.xmax+1)
    return shape.intersect(cq.Workplane("XY").box(x1-x0, b.ylen+2, b.zlen+2, centered=False).translate((x0, b.ymin-1, b.zmin-1)))
def y_runs(shape, x, z, lo, hi, step=0.5):
    res, inside = [], False; v = lo
    while v <= hi:
        m = cq.Workplane("XY").box(0.1, 0.1, 0.1).translate((x, v, z)).intersect(shape).vals()
        hit = bool(m) and m[0].Volume() > 5e-4
        if hit and not inside: s0 = v; inside = True
        if not hit and inside: res.append((s0, v-step)); inside = False
        v += step
    if inside: res.append((s0, hi))
    return res
def export(w, name, report):
    w = flip(w); b = w.val().BoundingBox(); w = w.translate((-b.xmin, 0, 0)); b = w.val().BoundingBox()
    cq.exporters.export(w, f"{out}/{name}.stl")
    print(f"{name}: {b.xlen:.0f} x {b.ylen:.0f} x {b.zlen:.0f} mm, solids {len(w.solids().vals())}, volume {w.val().Volume()/1000:.1f} cm3")

# ---------- base ----------
base = flip(cq.importers.importStep(f"{step}/Pedal_Sheet1_base_and_walls_1mm.step"))
bl, br = half(base, True), half(base, False)
BASE_TABS = ((18, 40), (69, 91), (120, 142))          # the lid's lips reach in to y 15 and 145: 3 mm clear (they ran 2 mm under them until 2026-12-29; Anthony had to trim them)
for i, y in enumerate(BASE_TABS):               # on the inner (upper) face of the 1 mm base plate
    t = lap(i % 2 == 0, 'z', 1.0, +1, y=y)
    if i % 2 == 0: bl = bl.union(t)
    else: br = br.union(t)
baseL, baseR = bl, br

# ---------- wrap ----------
wrap = flip(cq.importers.importStep(f"{step}/Pedal_Sheet2_wrap_1p5mm.step"))
wr = wrap.rotate((0, 0, 0), (1, 0, 0), ROT)
bb = wr.val().BoundingBox(); off = (0, -bb.ymin, -bb.zmin)
wr = wr.translate(off)
wl, wrr = half(wr, True), half(wr, False)
# top plate: outer face is on the bed (z 0), inner face at z = 1.5; tabs go on the front band (the rear band is too narrow)
runs = y_runs(wl, CUT-1.0, 0.75, 0, 200)
front = max(runs, key=lambda r: r[1]-r[0])
a, e = front
plate_tabs = [(a+8, a+28), (e-28, e-8)]
for i, (y0, y1) in enumerate(plate_tabs):
    t = lap(i == 0, 'z', 1.5, +1, y=(y0, y1))
    if i == 0: wl = wl.union(t)
    else: wrr = wrr.union(t)
# walls: built in the case frame (inner faces: rear y = 1.5, front y = 158.5), then moved with the same turn
def moved(t): return t.rotate((0, 0, 0), (1, 0, 0), ROT).translate(off)
wrr = wrr.union(moved(lap(False, 'y', 1.5, +1, z=(20, 44))))          # rear wall, owned by the right half
wl = wl.union(moved(lap(True, 'y', 158.5, -1, z=(8, 24))))         # front wall, owned by the left half

# ---------- are the tabs on solid sheet? (host material under each tab footprint / footprint volume) ----------
def cover(host, **r):
    r.setdefault('x', (CUT-HALF, CUT+HALF)); b = box(r)
    try: v = host.intersect(b).val().Volume()
    except Exception: v = 0.0
    return v / b.val().Volume()
cov = [("base tab y=%d-%d" % y, cover(base, y=y, z=(0, 1.0))) for y in BASE_TABS]
cov += [("top plate tab %d" % i, cover(wr, y=yy, z=(0, 1.5))) for i, yy in enumerate(plate_tabs)]
cov += [("rear wall tab", cover(wrap, y=(0, 1.5), z=(20, 44))), ("front wall tab", cover(wrap, y=(158.5, 160), z=(8, 24)))]
print("tab footprint on solid sheet:", ", ".join("%s %.0f%%" % (c[0], 100*c[1]) for c in cov))

# ---------- checks: the two halves, put back together in the same frame, must not collide ----------
def vol(a, b):
    try: return a.intersect(b).val().Volume()
    except Exception: return 0.0
print("base halves overlap volume: %.3f mm3" % vol(baseL, baseR))
print("wrap halves overlap volume: %.3f mm3" % vol(wl, wrr))
print("plate tab y-ranges (print frame):", [(round(p, 1), round(q, 1)) for p, q in plate_tabs], "front band", tuple(round(v, 1) for v in front))
# the real order of assembly: lid halves joined, base halves joined, then the base goes up into the lid from below
back = lambda w: w.translate(tuple(-v for v in off)).rotate((0, 0, 0), (1, 0, 0), -ROT)
lids, bases = [back(wl), back(wrr)], [baseL, baseR]
for d in (0, 0.5, 1, 2, 3, 5, 8, 12, 20, 30, 40, 50, 60):
    v = sum(vol(b.translate((0, 0, -d)), l) for b in bases for l in lids)
    print("base %g mm below its place: %.3f mm3 overlap with the lid" % (d, v)); assert v < 0.01
export(baseL, "Test_base_left", True); export(baseR, "Test_base_right", True)
export(wl, "Test_wrap_left", True); export(wrr, "Test_wrap_right", True)
