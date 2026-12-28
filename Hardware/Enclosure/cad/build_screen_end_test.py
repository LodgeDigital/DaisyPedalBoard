"""Flat 1.5 mm test piece: the right-hand (cable) end of the screen opening, to try the bezel, lid and retainer sandwich.
It pairs with the bezel's cable-end test piece (the last 35 mm of the bezel) and the right retainer, M2.5 x 10 screws, no screen needed.
Usage: python3 cad/build_screen_end_test.py out_dir plastic_step_dir   (the lid built with build_case.py's "plastic" option; reads the mount parts from printed/)
Plate coordinates as in build_screen_mount.py: X across, Y along the slope, Z 0 = outside face of the lid, opening centred on 0, 0."""
import sys, math, cadquery as cq
out = sys.argv[1]
T, HX, HY = 1.5, 115.0, 39.0            # lid thickness, half size of the opening
PIECE = 35.0                            # length of the bezel test piece, X 88 to 123
X0, X1, Y = 76.0, 133.0, 49.0           # outline of this piece
BAR = 84.0                              # X 76 to 84 closes the frame, only to keep it stiff: the real lid has nothing there

box = lambda a, b, c, d, e, f: cq.Workplane("XY").box(b - a, d - c, f - e, centered=False).translate((a, c, e))
frame = box(X0, X1, -Y, Y, -T, 0).cut(box(BAR, HX, -HY, HY, -5, 5))
label = cq.Workplane("XY").text("CABLE END", 6, 1.0, combine=False, kind="bold").rotate((0, 0, 0), (0, 0, 1), 90).translate((128.5, 0, -0.5))
print_piece = frame.cut(label)

# ---------- checks ----------
# same opening as the lid itself? Lay the sloped top flat and compare, clear of the folds and of the extra bar
th = math.atan(30 / 160)
sys.path.insert(0, "cad"); from build_board_mounts import REAR
lid = (cq.importers.importStep(f"{sys.argv[2]}/Pedal_Sheet2_wrap_1p5mm.step").translate((-175, 0, -REAR)).rotate((0, 0, 0), (1, 0, 0), math.degrees(th))
       .rotate((0, 0, 0), (0, 0, 1), 0).translate((0, -50, 0)))
zone = box(BAR + 1, X1, -44, 44, -T, 0)
a, b = lid.intersect(zone), frame.intersect(zone)
vol = lambda w: sum(s.Volume() for s in w.solids().vals())
print("differs from the lid by mm3:", round(vol(a.cut(b)) + vol(b.cut(a)), 3))
assert vol(a) > 1000 and vol(a.cut(b)) + vol(b.cut(a)) < 1.0
bezel = cq.importers.importStep("printed/Screen_bezel_as_fitted.step").intersect(box(123 - PIECE, 130, -60, 60, -20, 10))
ret = cq.importers.importStep("printed/Screen_retainer_right_as_fitted.step")
for n, p, q in (("bezel and lid", bezel, frame), ("retainer and lid", ret, frame), ("bezel and retainer", bezel, ret)):
    v = vol(p.intersect(q)); print(f"{n} clash: {v:.3f} mm3"); assert v < 0.01
bz, rb = bezel.val().BoundingBox(), ret.val().BoundingBox()
hook = ret.intersect(box(116, 126, -40, 40, -6, 5)).val().BoundingBox()
print(f"play between lid and retainer hook {-T - hook.zmax:.2f} mm; bezel piece from X {bz.xmin:.1f} to {bz.xmax:.1f}, clear of the bar by {bz.xmin - BAR:.1f}")
v = print_piece.val(); bb = v.BoundingBox()
assert v.isValid() and len(print_piece.solids().vals()) == 1
print(f"print: {bb.xlen:.0f} x {bb.ylen:.0f} x {bb.zlen:.1f} mm")
cq.exporters.export(print_piece.translate((-X0, Y, T)), f"{out}/Screen_opening_end_test_print.stl")
if len(sys.argv) > 3:                    # parts for a picture
    for n, s in (("p_bezel", bezel), ("p_lid", print_piece), ("p_ret", ret)): cq.exporters.export(s, f"{sys.argv[3]}/{n}.stl")
