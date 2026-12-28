"""The lid with raised collars round its six M3 holes, for the steel shop to review (JLCCNC asked for the collars in the STEP file, 2026-12-28). Not for production.
Usage: python3 cad/build_collar_review.py STEP_DIR     (writes FOR_REVIEW_lid_with_collars.step beside the lid; then python3 cad/drawing.py STEP_DIR collar)
Collar sizes are ESTIMATES from a general table for M3 in 1.5 mm steel (outside 3.5, total height 2.4, hole punched first 1.7); 2.5 total is what we ask for."""
import sys
OD, BORE, T, TOTAL = 3.5, 2.5, 1.5, 2.5            # outside of the collar, tap drill, sheet, height of sheet and collar together
XS, YS, Z0 = (60, 175, 290), (9, 151), 1.0         # hole centres, and the underside of the lid's flanges, as in build_case.py
if __name__ == "__main__":
    import cadquery as cq
    d = sys.argv[1]
    lid = cq.importers.importStep(f"{d}/Pedal_Sheet2_wrap_1p5mm.step")
    at = lambda z: cq.Workplane("XY", origin=(0, 0, z)).pushPoints([(x, y) for x in XS for y in YS])
    w = lid.union(at(Z0).circle(OD / 2).extrude(TOTAL)).cut(at(Z0 - 1).circle(BORE / 2).extrude(TOTAL + 2))      # filled, then bored through in one go
    assert w.solids().size() == 1 and w.val().isValid()
    added = w.val().Volume() - lid.val().Volume()
    print("collars added", round(added, 2), "mm3, expected", round(6 * 3.14159 / 4 * (OD ** 2 - BORE ** 2) * (TOTAL - T), 2))
    cq.exporters.export(w, f"{d}/FOR_REVIEW_lid_with_collars.step")
