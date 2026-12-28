"""A 30 mm slice off the player's right-hand end of the case, lid and base, to try the end joint without printing the whole case.
Usage: python3 cad/build_end_test.py step_dir out_dir     (step_dir holds the two sheets from build_case.py)
Different from the real parts: the openings in the lid's slope are left out, as the cut would run through them, and two of the closing screws are
copied to x = SCREW from the end, so the slices can be screwed together (M3 self-tappers up through the base, as on the test case).
Both print standing up with no supports: the lid on its cut edge, the base on the outside of its end wall."""
import sys, cadquery as cq
step, out = sys.argv[1], sys.argv[2]
LEN, SCREW, PLAIN = 30.0, 22.0, 14.0       # PLAIN: the lid's section is the same from here on, apart from the holes (the lip starts at 12, the first hole at 19.75)
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def volume(w): return sum(s.Volume() for s in w.solids().vals()) if w.vals() else 0
base = cq.importers.importStep(f"{step}/Pedal_Sheet1_base_and_walls_1mm.step")       # in these files x = 0 is the player's right-hand end
lid = cq.importers.importStep(f"{step}/Pedal_Sheet2_wrap_1p5mm.step")
base = base.intersect(box(-1, LEN, -1, 161, -1, 90))
end = lid.intersect(box(-1, PLAIN, -1, 161, -1, 90))
cut = [f for f in end.faces(">X").vals()]
rest = cq.Workplane(obj=cq.Solid.extrudeLinear(cut[0], cq.Vector(LEN - PLAIN, 0, 0)))
assert len(cut) == 1
lid = end.union(rest)
for y in (9, 151):
    base = base.cut(cq.Workplane(origin=(SCREW, y, -1)).circle(2.25).extrude(3)); lid = lid.cut(cq.Workplane(origin=(SCREW, y, 0)).circle(1.25).extrude(4))
print("solids", base.solids().size(), lid.solids().size(), "| overlap when closed", round(volume(base.intersect(lid)), 3), "mm3")
hits = [(u / 2, round(volume(base.intersect(lid.translate((0, 0, u / 2)))), 2)) for u in range(0, 140)]
print("lid lifted straight off in 0.5 mm steps, touches at:", [h for h in hits if h[1] > 0.01] or "nowhere")
for name, w, turn in (("End_test_lid", lid, 90), ("End_test_base", base, -90)):
    w = w.rotate((0, 0, 0), (0, 1, 0), turn); b = w.val().BoundingBox(); w = w.translate((-b.xmin, -b.ymin, -b.zmin)); b = w.val().BoundingBox()
    cq.exporters.export(w, f"{out}/{name}.stl", tolerance=0.02, angularTolerance=0.1)
    print(f"{name}: {b.xlen:.1f} x {b.ylen:.1f} x {b.zlen:.1f} mm")
    globals()[name] = w
plate = cq.Compound.makeCompound([End_test_lid.val(), End_test_base.translate((End_test_lid.val().BoundingBox().xmax + 14, 0, 0)).val()])
cq.exporters.export(cq.Workplane(obj=plate), f"{out}/End_test_both.stl", tolerance=0.02, angularTolerance=0.1)
