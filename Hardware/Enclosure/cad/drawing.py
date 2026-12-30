import sys, numpy as np, cadquery as cq
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, Arc, Polygon
out = sys.argv[1]             # folder with the STEP files; the drawing is saved there too
COLLAR = len(sys.argv) > 2    # "collar": the version for the steel shop to review, with the raised collars drawn (see build_collar_review.py)
ORDER = COLLAR and sys.argv[2] == "order"     # "order": the same drawing, worded for the real order (2026-12-29)
NAME = "Pedal_lid_1p5mm" if ORDER else "FOR_REVIEW_lid_with_collars" if COLLAR else "Pedal_Sheet2_threaded_holes_drawing"
D = 160.0

# real section outline of the wrap at x = 16 (clear of holes and of the flanges' cut-back ends; 20 cut through a preset switch hole), taken from the STEP model
wrap = cq.importers.importStep(out + "/Pedal_Sheet2_wrap_1p5mm.step").val()
slab = cq.Solid.makeBox(0.02, 200, 100, pnt=cq.Vector(16, -20, -10))
sec = wrap.intersect(slab)
face = [f for f in sec.Faces() if abs(f.normalAt().x) > 0.99 and abs(f.Center().x - 16) < 0.02][0]
pts = []
for e in face.outerWire().Edges():
    pts += [(p.y, p.z) for p in e.positions([i / 24 for i in range(25)])]
prof = np.array(pts)

W_MM, H_MM = 420, 297
fig = plt.figure(figsize=(W_MM / 25.4, H_MM / 25.4))
ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, W_MM); ax.set_ylim(0, H_MM); ax.axis('off')
INK = '#111111'; BLUE = '#1f4fa3'
def line(p, q, lw=0.8, c=INK, ls='-'): ax.plot([p[0], q[0]], [p[1], q[1]], color=c, lw=lw, ls=ls, solid_capstyle='butt')
def txt(x, y, s, size=8, ha='left', va='center', c=INK, weight='normal', rot=0): ax.text(x, y, s, fontsize=size, ha=ha, va=va, color=c, weight=weight, rotation=rot, linespacing=1.35)
def arrow(p, q, c=INK): ax.annotate('', xy=q, xytext=p, arrowprops=dict(arrowstyle='<|-|>', color=c, lw=0.7, shrinkA=0, shrinkB=0, mutation_scale=6))
def dim_h(x0, x1, y, label): arrow((x0, y), (x1, y)); txt((x0 + x1) / 2, y + 2.4, label, 8, 'center')
def dim_v(y0, y1, x, label): arrow((x, y0), (x, y1)); txt(x - 1.4, (y0 + y1) / 2, label, 8, 'right', rot=90)

ax.add_patch(Rectangle((8, 8), W_MM - 16, H_MM - 16, fill=False, lw=1.4, ec=INK))
txt(20, 283.5, ('FOR REVIEW, NOT FOR PRODUCTION  -  ' if COLLAR and not ORDER else '') + 'PEDAL CASE  -  SHEET 2: WRAP  (front face, sloped top, rear face)', 12.5, weight='bold')
txt(20, 277, 'Drawing to show the threaded holes. All dimensions in mm. Views are not to scale; the dimensions govern.', 8.5, c='#333')

# ===================== VIEW A: seen from underneath =====================
k = 0.72; ox, oy = 34, 255
P = lambda x, y: (ox + k * x, oy - k * y)
txt(ox - 6, 270.5, 'VIEW A  -  seen from underneath  (rear edge at the top; the part is symmetrical left to right)', 9, weight='bold')
ax.add_patch(Rectangle(P(0, D), k * 350, k * D, fill=False, lw=1.4, ec=INK))
for (ya, yb) in [(0, 15), (D - 15, D)]:
    ax.add_patch(Polygon([P(12, ya), P(338, ya), P(338, yb), P(12, yb)], closed=True, fc='#e6edf7', ec=INK, lw=0.9))
txt(ox + k * 117, oy - k * 7.5, 'REAR FLANGE  (rests on the base plate)', 7, 'center', c='#444')
txt(ox + k * 117, oy - k * (D - 7.5), 'FRONT FLANGE  (rests on the base plate)', 7, 'center', c='#444')
txt(ox + k * 175, oy - k * 80, 'underside of the sloped top\n(screen, switch and jack openings not shown)', 7.5, 'center', c='#777')
XS = [60, 175, 290]; YS = [9, D - 9]
for x in XS:
    for y in YS:
        cx, cy = P(x, y)
        ax.add_patch(Circle((cx, cy), k * 1.25 + 0.3, fill=False, lw=1.0, ec=INK))
        ax.add_patch(Arc((cx, cy), 2 * (k * 1.5 + 0.7), 2 * (k * 1.5 + 0.7), theta1=0, theta2=270, lw=0.7, ec=INK))
        line((cx - 4, cy), (cx + 4, cy), 0.4, BLUE, '-.'); line((cx, cy - 4), (cx, cy + 4), 0.4, BLUE, '-.')
cx, cy = P(290, 9)
ax.annotate('6 x  M3 x 0.5 - 6H  THREADED\n(3 in the rear flange, 3 in the front flange)', xy=(cx + 1.8, cy + 1.2), xytext=(ox + k * 235, oy - k * 50),
            fontsize=8.5, weight='bold', color=BLUE, ha='center', va='center', arrowprops=dict(arrowstyle='-', color=BLUE, lw=0.8))
# dimensions across the top
ydim = oy + 7
xs = [0, 60, 175, 290, 350]
for x in xs:
    y0 = P(x, 9)[1] if x in XS else P(x, 0)[1]
    line((P(x, 0)[0], y0 + (0.8 if x in XS else 0)), (P(x, 0)[0], ydim + 1.5), 0.35, '#555')
for a, b in zip(xs[:-1], xs[1:]): dim_h(P(a, 0)[0], P(b, 0)[0], ydim, str(b - a))
# dimensions down the left
xdim = ox - 8
for y in (0, 9, D - 9, D): line((P(0, y)[0] if y in (0, D) else P(60, y)[0] - 1.8, P(0, y)[1]), (xdim - 1.5, P(0, y)[1]), 0.35, '#555')
ys = [0, 9, D - 9, D]
for a, b in zip(ys[:-1], ys[1:]): dim_v(P(0, a)[1], P(0, b)[1], xdim, str(int(b - a)))
txt(ox + k * 175, P(0, D)[1] - 5, 'Hole positions are measured from the outer face of the rear and front panels, and from the left edge.', 7.5, 'center', c='#555')

# ===================== VIEW B: section through the part =====================
sx, sz = 34, 68
S = lambda y, z: (sx + k * y, sz + k * z)
txt(sx - 6, 126, 'VIEW B  -  side section (taken at x = 16 mm, clear of the holes)', 9, weight='bold')
poly = np.array([S(y, z) for y, z in prof])
ax.add_patch(Polygon(poly, closed=True, fc='#dfe6f0', ec=INK, lw=1.0))
for y in (9, D - 9):
    for dy in (-1.25, 1.25):
        line(S(y + dy, 1.0), S(y + dy, 2.5), 0.6, BLUE, '--')
    ax.annotate('M3', xy=S(y, 2.9), xytext=(S(y, 0)[0] + (4 if y < 80 else -4), S(y, 0)[1] - 8), fontsize=8, color=BLUE, weight='bold',
                ha='center', arrowprops=dict(arrowstyle='-', color=BLUE, lw=0.7))
txt(S(0, 0)[0] - 1, S(0, 30)[1], 'REAR', 8, 'right', c='#555'); txt(S(D, 0)[0] + 1, S(0, 15)[1], 'FRONT', 8, 'left', c='#555')
txt(S(80, 0)[0], S(0, 58)[1] + 5, 'sloped top', 7.5, 'center', c='#777')
line(S(-6, 1.0), S(166, 1.0), 0.5, '#999', '-.'); txt(S(166, 1.0)[0] + 1, S(166, 1.0)[1], 'top of the base plate (1 mm)', 6.5, c='#777')
txt(172, 100, 'Sheet thickness 1.5 mm.\nThe two flanges are 15 mm deep and rest on the base plate.\nEach threaded hole is in the flat part of its flange.', 7.8)

# ===================== VIEW C: detail of one threaded hole, 5:1 =====================
ks = 5.0; dx0, dy0 = 312, 258
Q = lambda x, y: (dx0 + ks * (x - 52), dy0 - ks * y)
txt(dx0 - 8, 270.5, 'DETAIL C  -  one threaded hole (5 : 1)', 9, weight='bold')
ax.add_patch(Polygon([Q(52, 0), Q(68, 0), Q(68, 15), Q(52, 15)], closed=True, fc='#e6edf7', ec='none'))
line(Q(52, 0), Q(68, 0), 1.6); line(Q(52, 15), Q(68, 15), 1.0)
txt(Q(68, 0)[0], Q(68, 0)[1] + 3.2, 'outer face of the rear panel', 7, 'right', c='#444')
txt(Q(68, 15)[0], Q(68, 15)[1] - 3.2, 'end of the flange', 7, 'right', c='#444')
hx, hy = Q(60, 9)
ax.add_patch(Circle((hx, hy), ks * 1.25, fill=False, lw=1.1, ec=INK))
ax.add_patch(Arc((hx, hy), 2 * ks * 1.5, 2 * ks * 1.5, theta1=0, theta2=270, lw=0.8, ec=INK))
line((hx - 13, hy), (hx + 13, hy), 0.4, BLUE, '-.'); line((hx, hy - 13), (hx, hy + 13), 0.4, BLUE, '-.')
line(Q(50.6, 0), Q(52, 0), 0.35, '#555'); line((hx - 9, hy), (Q(50.6, 9)[0], hy), 0.35, '#555')
dim_v(Q(0, 0)[1], hy, Q(50.6, 0)[0], '9')
dim_v(Q(0, 0)[1], Q(0, 15)[1], Q(69.6, 0)[0], '15')
line(Q(68, 0), Q(70, 0), 0.35, '#555'); line(Q(68, 15), Q(70, 15), 0.35, '#555')
ax.annotate('M3 x 0.5 - 6H\n' + ('THROUGH SHEET AND COLLAR' if COLLAR else 'THROUGH  (1.5 mm sheet)'), xy=(hx + ks * 1.5 * 0.71, hy - ks * 1.5 * 0.71), xytext=(dx0 + 40, dy0 - 92),
            fontsize=9, weight='bold', color=BLUE, ha='center', va='top', arrowprops=dict(arrowstyle='-', color=BLUE, lw=0.8))
txt(dx0 + 40, dy0 - 105, 'tap drill  Ø2.5 mm  (as modelled)', 7.5, 'center', c='#333')

# ===================== DETAIL D: section through one collar, 10:1 =====================
if COLLAR:
    from build_collar_review import OD, TOTAL, BORE, T
    kd = 10.0; gx, gy = 345, 80
    G = lambda x, z: (gx + kd * x, gy + kd * z)
    txt(304, 132, 'DETAIL D  -  section through one raised collar (10 : 1)', 9, weight='bold')
    for s in (-1, 1):
        ax.add_patch(Polygon([G(s * a, b) for a, b in ((BORE / 2, 0), (3.6, 0), (3.6, T), (OD / 2, T), (OD / 2, TOTAL), (BORE / 2, TOTAL))], closed=True, fc='#dfe6f0', ec=INK, lw=1.0))
        line(G(s * 1.5, 0), G(s * 1.5, TOTAL), 0.6, BLUE, '--')
    line(G(0, -0.5), G(0, TOTAL + 0.5), 0.4, BLUE, '-.')
    for z in (0, T, TOTAL): line(G(-3.7 if z < TOTAL else -OD / 2, z), G(-5.0 if z in (0, TOTAL) else -4.3, z), 0.35, '#555')
    arrow(G(-4.1, 0), G(-4.1, T)); txt(G(-4.1, 0)[0] + 0.6, G(0, T / 2)[1], '1.5', 7)
    dim_v(G(0, 0)[1], G(0, TOTAL)[1], G(-4.8, 0)[0], f'{TOTAL} total*')
    for x in (-OD / 2, OD / 2): line(G(x, TOTAL), G(x, TOTAL + 0.75), 0.35, '#555')
    dim_h(G(-OD / 2, 0)[0], G(OD / 2, 0)[0], G(0, TOTAL + 0.6)[1], f'Ø{OD}*')
    txt(G(3.8, 0)[0], G(0, 2.3)[1], 'inside of the case', 7, c='#444'); txt(G(3.8, 0)[0], G(0, 0.75)[1], 'Ø2.5 bore,\ntapped M3 x 0.5', 7, c=BLUE)
    txt(gx, G(0, -0.75)[1], 'this face stays flat: it rests on the base plate      * = estimate, your standard tooling size is fine', 6.8, 'center', c='#444')

# ===================== notes =====================
notes = [
 "NOTES",
 "1.  Material: cold rolled sheet steel, 1.5 mm thick. One bent part; the folded 3D model is supplied as a STEP file.",
 "2.  THREADED HOLES: six only, in the two flanges, at the positions in View A.",
 "     Thread M3 x 0.5, class 6H, through the 1.5 mm sheet.",
 "3.  FIRST CHOICE: extruded (punched and pulled-up) holes, collar about 1 mm or more, then tapped M3.",
 "     Form the collar upwards, away from the face that rests on the base plate. If you can't, quote plain cut threads instead.",
 "4.  The screw enters from underneath through a 4.7 mm hole in the base plate (a separate part).",
 "5.  Every other hole on this part is plain, not threaded (switch, LED, screen, jack, rocker and USB openings).",
 "6.  General tolerances ISO 2768-m. Deburr and break sharp edges. If powder coated: keep the six M3 threads free of powder.",
]
if COLLAR:
    notes[3:6] = ["     Thread M3 x 0.5, class 6H, through the sheet and the collar.",
                  "3.  Extruded (punched and pulled-up) holes, then tapped: total thread depth 2.5 mm or more wanted, sheet included.",
                  "     Tell us the depth you can reach. If collars can't be made here, plain M3 tapped holes in the sheet are acceptable."]
if ORDER:
    notes[1] = "1.  Material: cold rolled sheet steel, 1.5 mm. One bent part, folded shape in the STEP file. General tolerances ISO 2768-m."
    notes[5] = "     If collars can't be made, make plain M3 tapped holes through the 1.5 mm sheet instead. That is acceptable."
    notes[7] = "5.  Every other hole on this part is plain, not threaded. Openings already include an allowance for the powder."
    notes[8] = "6.  FINISH: powder coat, smooth matte black, all surfaces inside and outside. Deburr and break sharp edges first."
    notes.append("     KEEP THE SIX M3 THREADS FREE OF POWDER (plug them, or tap them after coating).")
yy = 51.5
for i, n in enumerate(notes):
    txt(24, yy - i * (4.3 if ORDER else 4.9), n, 8.2 if i else 9, weight='bold' if i == 0 else 'normal')

# ===================== title block =====================
bx0, by0, bw, bh = 212, 14, 196, 48
ax.add_patch(Rectangle((bx0, by0), bw, bh, fill=False, lw=1.2, ec=INK))
rows = [by0 + bh * f for f in (0.25, 0.5, 0.75)]
for r in rows: line((bx0, r), (bx0 + bw, r), 0.8)
line((bx0 + 98, by0), (bx0 + 98, by0 + bh * 0.75), 0.8)
txt(bx0 + 3, by0 + bh * 0.875, 'PART:  Pedal case - Sheet 2, wrap (front, top and rear)', 10, weight='bold')
txt(bx0 + 3, by0 + bh * 0.625, 'MATERIAL:  cold rolled steel, 1.5 mm', 8.5)
txt(bx0 + 101, by0 + bh * 0.625, 'FILE:  ' + (NAME + '.step' if COLLAR else 'Pedal_Sheet2_wrap_1p5mm.step'), 8.5)
txt(bx0 + 3, by0 + bh * 0.375, 'TOLERANCE:  ISO 2768-m', 8.5)
txt(bx0 + 101, by0 + bh * 0.375, 'UNITS:  mm       SCALE:  not to scale', 8.5)
txt(bx0 + 3, by0 + bh * 0.125, 'DATE:  2026-12-29        REV:  B' if ORDER else 'DATE:  2026-12-28        REV:  FOR REVIEW' if COLLAR else 'DATE:  2026-12-11        REV:  A', 8.5)
txt(bx0 + 101, by0 + bh * 0.125, 'DRAWING:  threaded holes, sheet 1 of 1', 8.5)

fig.savefig(out + f"/{NAME}.pdf")
fig.savefig(out + f"/{NAME}.png", dpi=130)
print("saved")
