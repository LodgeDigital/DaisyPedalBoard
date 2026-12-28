"""Printed dummies of both circuit boards, the jacks and the rocker switch, to try the case before the real parts arrive.
Only for the test case. The outlines, screw holes and part positions come from the ordered board layouts; part heights are as in build_exploded.py.
Usage: python3 cad/build_board_dummies.py boards_dir out_dir     (boards_dir: see export_board_outlines.py)
Axes: x from the board's left, y = MINUS the distance from its rear edge (so the parts aren't mirrored), z up from the underside of the board."""
import sys, json, cadquery as cq
from build_board_mounts import PCB, MAIN_AT, POWER_AT, MAIN_POSTS, POWER_POSTS, BLOCKS, MAIN_TOP, POWER_TOP
STEEL_IN, JACK_X, USB_X = 1.5, (238, 268, 304), 60.05       # inside face of the back panel, and the centres of the openings
JACK_W, JACK_D, JACK_H, JACK_AXIS, NECK_R, NECK = 18.2, 23.5, 15.67, 8.14, 5.7, 9.5      # Neutrik NMJ6HCD2, as in build_exploded.py
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, -y1, z0))   # y counted from the rear
def alongy(x, y0, y1, z, r): return cq.Workplane("XZ", origin=(x, -y0, z)).circle(r).extrude(y1 - y0)
STEM, STEM_LEN = 4.0, 12.0                                  # the jack's neck is a separate peg, glued into the body, so that it prints upright and round
def ribbon_socket():                                        # XKB X9555WR-2x20, from its drawing (LCSC C2682225): 58.4 long, 9.0 deep, 8.82 high, opening 56.1 x 6.5, key slot 4.45.
    x0, mid = 70.4, 59.61                                   # flat on the board, open to the right, so the ribbon's real plug pushes in, key bump up. How deep the opening goes isn't on the drawing: ESTIMATE
    s = box(65.7, x0 + 0.2, 34.85, 84.4, PCB - 0.2, PCB + 6.1).union(box(x0, x0 + 9, mid - 29.2, mid + 29.2, PCB - 0.2, PCB + 8.8))        # a low step for the bent pins
    s = s.cut(box(x0 + 2, x0 + 10, mid - 27.85, mid + 27.85, PCB + 1.4, PCB + 7.6))      # snug on the real plug, 6.0 x 55.4 (Anthony, 2026-12-27), held where the pins would: their middle is 4.41 up, so 1.4 mm under the plug
    return s.cut(box(x0 + 2, x0 + 10, mid - 2.3, mid + 2.3, PCB + 5, PCB + 10))
def jack_necks():                                           # part of the board (Anthony, 2026-12-27). A cap and an M3 x 6 self-tapper hold each one
    f, w = STEEL_IN - MAIN_AT[1], cq.Workplane()
    for x in JACK_X: w = w.union(alongy(x - MAIN_AT[0], f - NECK, f + STEM_LEN + 0.6, PCB + JACK_AXIS, 5.6).cut(alongy(x - MAIN_AT[0], f - NECK - 1, f - NECK + 8, PCB + JACK_AXIS, 1.25)))
    return w
def ribbon_test():                                          # just the right-hand 32 mm of the main board, with the amp jack and the ribbon socket, to try the ribbon's route in the lid
    x, y = JACK_X[2] - MAIN_AT[0], STEEL_IN - MAIN_AT[1]
    b = box(62, 94, 0, 100, 0, PCB).union(ribbon_socket()).union(box(x - JACK_W / 2, x + JACK_W / 2, y, y + JACK_D, PCB, PCB + JACK_H).edges("<Z and >Y").chamfer(1.45))
    b = b.union(box(x - JACK_W / 2, x + JACK_W / 2, 0, y + JACK_D, PCB - 0.2, PCB + 0.2)).cut(alongy(x, y - 1, y + STEM_LEN + 0.5, PCB + JACK_AXIS, STEM + 0.1))
    return drill(b, [(MAIN_POSTS[1][0] - MAIN_AT[0], MAIN_POSTS[1][1] - MAIN_AT[1]), (86, 95.3)])      # the second hole is only on this piece: a post there holds the front edge level
def board(boards, name, w, d, at, holes):
    b = box(0, w, 0, d, 0, PCB)
    for ref, lib, val, flip, xa, xb, ya, yb in json.load(open(f"{boards}/{name}.json")):
        h = 12.5 if "Seed" in lib else 9 if "IDC" in lib else 8.5 if "JST_VH" in lib else 7 if "JST_XH" in lib else 7.7 if "CP_Elec" in lib else 0
        if "IDC" in lib: b = b.union(ribbon_socket()); continue
        if h: b = b.union(box(xa + 0.5, xb - 0.5, max(ya + 0.5, 0), min(yb - 0.5, d), PCB - 0.2, PCB + h))
    return b, [(x - at[0], y - at[1]) for x, y in holes]
def drill(b, holes):
    for x, y in holes: b = b.cut(cq.Workplane(origin=(x, -y, -1)).circle(1.7).extrude(30)).cut(cq.Workplane(origin=(x, -y, PCB)).circle(3.2).extrude(30))      # and room for the screw head
    return b
def main_board(boards):
    b, holes = board(boards, "MainBoard", 94, 100, MAIN_AT, MAIN_POSTS)
    f = STEEL_IN - MAIN_AT[1]                               # the jacks' faces touch the inside of the steel, 1.5 mm behind the board's edge
    for x in JACK_X:
        x -= MAIN_AT[0]
        j = box(x - JACK_W / 2, x + JACK_W / 2, f, f + JACK_D, PCB, PCB + JACK_H).edges("<Z and >Y").chamfer(1.45)     # slope under the overhang, so it prints without support
        b = b.union(j).union(box(x - JACK_W / 2, x + JACK_W / 2, 0, f + JACK_D, PCB - 0.2, PCB + 0.2)).cut(alongy(x, f - 1, f + STEM_LEN + 0.5, PCB + JACK_AXIS, STEM + 0.1))
    return drill(b.union(jack_necks()), holes)
def neck():                                                 # upright: stem up, outer end on the bed, with a pilot hole for an M3 x 6 self-tapper
    return cq.Workplane().circle(NECK_R).extrude(NECK).faces("<Z").chamfer(0.4).union(cq.Workplane(origin=(0, 0, NECK)).circle(STEM).extrude(STEM_LEN)).cut(cq.Workplane().circle(1.25).extrude(7))
CAP_IN = NECK - 1.5 + 0.5                                   # the neck stands 8 mm out of the steel
def cap():                                                  # stands in for the nut: slips over the neck, one screw pulls it against the steel
    return cq.Workplane().circle(7.5).extrude(CAP_IN + 1.6).cut(cq.Workplane(origin=(0, 0, 1.6)).circle(NECK_R + 0.25).extrude(20)).cut(cq.Workplane().circle(1.7).extrude(5))
def power_board(boards):
    b, holes = board(boards, "PowerBoard", 50, 47, POWER_AT, POWER_POSTS + BLOCKS)
    x, z = USB_X - POWER_AT[0], PCB + 1.6                   # a real USB-C plug tip (8.25 x 2.4, 6.65 long) goes into the pocket
    b = b.union(box(x - 5.2, x + 5.2, 0, 8.6, PCB - 0.2, z + 1.4 + 1.2)).cut(box(x - 4.3, x + 4.3, -1, 7.2, z - 1.4, z + 1.4))
    return drill(b, holes)
def rocker(): return box(0, 15, 0, 11, 0, 2).union(box(0.6, 14.4, 1.1, 9.9, 2, 18)).cut(box(7.2, 7.8, 1, 10, -1, 0.4))     # face down on the bed. For the 14 x 9 hole; not needed now the real one is here
if __name__ == "__main__":
    boards, out = sys.argv[1:3]
    for n, w, q in (("Main_board_dummy", main_board(boards), 1), ("Power_board_dummy", power_board(boards), 1), ("Ribbon_test", ribbon_test(), 1), ("Jack_neck", neck(), 3), ("Jack_cap", cap(), 3), ("Rocker_dummy", rocker(), 1)):
        assert w.val().isValid() and len(w.solids().vals()) == 1, n
        b = w.val().BoundingBox(); print(f"{n} x{q}: {b.xlen:.1f} x {b.ylen:.1f} x {b.zlen:.1f} mm")
        cq.exporters.export(w, f"{out}/{n}_print.stl")
    kit = [ribbon_test().val(), neck().translate((112, -20, 0)).val(), cap().translate((112, -45, 0)).val()]      # with its own neck and cap
    cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound(kit)), f"{out}/Ribbon_test_print.stl")
    small = [neck()] * 3 + [cap()] * 3 + [rocker()]; x, S = 0, []
    for w in small: b = w.val().BoundingBox(); S.append(w.translate((x - b.xmin, -b.ymin, -b.zmin)).val()); x += b.xlen + 12
    cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound(S)), f"{out}/Jack_necks_caps_and_rocker_print.stl")
