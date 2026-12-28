"""Printed lid support post (print 2). Slot shape 34 (front to back) x 16 mm, top cut to the lid slope (tan = 30/160),
40.1 mm tall at the rear end, 33.7 mm at the front, which leaves 1.4 mm under the lid for two layers of 0.8 mm foam tape (it follows the case height). Self-tapping M3 pilot hole 2.5 mm x 10 mm deep at the rear end,
4 mm locating peg 0.9 mm long at the front end, 22 mm apart. Local axes: X across, Y front(+) to rear(-), Z up from the base plate.
Usage: python3 cad/build_support_post.py out_dir"""
import sys, os, math, cadquery as cq
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_board_mounts import REAR
out = sys.argv[1] if len(sys.argv) > 1 else "."
L, Wd, H_REAR, T = 34.0, 16.0, REAR - 24.9, 30/160
THETA = math.degrees(math.atan(T))
post = cq.Workplane("XY").slot2D(L, Wd, 90).extrude(H_REAR + 2)          # long axis along Y
# cut the top to the lid slope: plane through (y=-17, z=H_REAR) falling towards the front (+Y)
# plane z = H_REAR - (y+17)*T
cutter = (cq.Workplane("YZ").polyline([(-60, H_REAR - (-60+17)*T), (60, H_REAR - (60+17)*T), (60, 100), (-60, 100)]).close()
          .extrude(20, both=True))
post = post.cut(cutter)
post = post.cut(cq.Workplane("XY").center(0, -11).circle(1.25).extrude(10))   # pilot hole, rear
post = post.union(cq.Workplane("XY").workplane(offset=-0.9).center(0, 11).circle(2.0).extrude(0.9))  # peg, front
cq.exporters.export(post, f"{out}/Support_post_as_fitted.step")
pr = post.rotate((0,0,0),(1,0,0),180+THETA)       # sloped top face flat on the bed, base face (with the peg) up
b = pr.val().BoundingBox(); pr = pr.translate((-b.xmin, -b.ymin, -b.zmin))
cq.exporters.export(pr, f"{out}/Support_post_print.stl")
b = pr.val().BoundingBox()
slab = pr.intersect(cq.Workplane("XY").box(b.xlen+2, b.ylen+2, 0.1, centered=False).translate((-1,-1,0)))
v = post.val(); bb = v.BoundingBox()
print("valid", v.isValid(), "solids", len(post.solids().vals()), "height rear/front check:",
      "bbox z %.1f..%.1f" % (bb.zmin, bb.zmax), "print bbox %.1f x %.1f x %.1f" % (b.xlen, b.ylen, b.zlen),
      "bed contact %.0f mm2 (stadium area %.0f)" % (slab.val().Volume()/0.1, Wd*(L-Wd)+math.pi*(Wd/2)**2))
for y in (-16, 0, 16):
    pt = cq.Workplane("XY").box(0.2, 0.2, 80, centered=(True, True, False)).translate((0, y, 0)).intersect(post)
    print("height at y=%+.0f: %.2f mm" % (y, pt.val().BoundingBox().zmax))
