"""Printed mounts for the two circuit boards: posts, back panel blocks and a front seat. All screws are M3 self-tappers, 6 mm, into 2.5 mm pilot holes.
Usage: python3 cad/build_board_mounts.py out_dir
Case coordinates as in build_case.py: x from the player's left, y from the rear, z up from the underside of the base. Not test-fitted yet: ESTIMATES."""
import sys, cadquery as cq
REAR, FRONT = 60.0, 30.0                                   # height of the case, without feet. 65 and 35 was tried as a draft for the screen's ribbon and dropped (2026-12-28)
BASE, PCB = 1.0, 1.6
MAIN_TOP, POWER_TOP = 12.86, 19.4                          # top faces of the boards, from build_back_panel.py (jacks and USB socket centred 21 mm up)
MAIN_AT, POWER_AT = (220, 3), (37, 2)                      # rear left corners of the boards
MAIN_POSTS = [(224.05, 33.05), (310.25, 29.85)]            # H1 and H2 of the main board. The board has no holes near its front edge
POWER_POSTS = [(41.25, 28.55), (60.65, 39.05)]             # H3 and H4 of the power board
BLOCKS, BLOCK_Z = [(50.85, 7.05), (75.05, 7.05)], 27.5     # H1 and H2 of the power board; height of the screws through the back panel
SEAT_X, SEAT_Y, SEAT_SCREWS, SEAT_FOAM = (232, 304), (88.0, 95.0), (238, 298), 1.4     # between the rows of solder tails; two layers of 0.8 mm foam tape, lightly squeezed (Anthony, 2026-12-25)
PILOT, BITE = 1.25, 5.0
def post(top):                                             # stands on the base, z 0 = its foot
    h = top - PCB - BASE
    p = cq.Workplane().circle(4).extrude(h).faces("<Z or >Z").chamfer(0.4)
    assert h - 2 * BITE >= 0.2                             # screws come in from both ends and must not meet. 8 mm across: clear of the solder on the undersides
    return p.cut(cq.Workplane().circle(PILOT).extrude(h))
def block():                                               # stands on the power board, its back (y 0) against the steel. Origin: board hole, top of the board
    x, d0, d1, h = 3.6, 7.05 - 1.6, 4.0, 13.0
    b = cq.Workplane().box(2 * x, d0 + d1, h, centered=False).translate((-x, -d0, 0)).edges("|Z").fillet(0.8)
    b = b.cut(cq.Workplane().circle(PILOT).extrude(BITE))
    z = BLOCK_Z - POWER_TOP
    assert z - PILOT - BITE >= 1.5 and h - z - PILOT >= 2.5
    return b.cut(cq.Workplane("XZ", origin=(0, -d0, 0)).center(0, z).circle(PILOT).extrude(-7.0))
def seat():                                                # origin: its rear left corner, on the base
    h = MAIN_TOP - PCB - BASE - SEAT_FOAM
    s = cq.Workplane().box(SEAT_X[1] - SEAT_X[0], SEAT_Y[1] - SEAT_Y[0], h, centered=False).edges("|Z").fillet(2)
    for x in SEAT_SCREWS: s = s.cut(cq.Workplane(origin=(x - SEAT_X[0], 3.5, 0)).circle(PILOT).extrude(6))
    return s
BASE_HOLES = MAIN_POSTS + POWER_POSTS + [(x, SEAT_Y[0] + 3.5) for x in SEAT_SCREWS]
if __name__ == "__main__":
    out = sys.argv[1]
    parts = dict(Main_board_post=(post(MAIN_TOP), 2), Power_board_post=(post(POWER_TOP), 2), Power_board_block=(block(), 2), Main_board_seat=(seat(), 1))
    for n, (w, q) in parts.items():
        b = w.val().BoundingBox(); assert w.val().isValid() and len(w.solids().vals()) == 1
        cq.exporters.export(w, f"{out}/{n}_print.stl"); print(f"{n} x{q}: {b.xlen:.1f} x {b.ylen:.1f} x {b.zlen:.1f} mm")
    plate, x = cq.Workplane(), 0
    for w, q in parts.values():
        for i in range(q):
            b = w.val().BoundingBox(); plate = plate.add(w.translate((x - b.xmin, -b.ymin, -b.zmin)).val()); x += b.xlen + 8
    cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound(plate.vals())), f"{out}/Board_mounts_all_print.stl")
