"""A flat printed base with windows, for looking at how things fit in the closed printed lid. A test tool only: not part of the steel case.
Its inside face is at the steel base's height (z 1), so everything stands where it will in steel. No end walls: you look in through the ends.
It prints inside face down with the ribs up, so no supports. Two halves with dovetails, plus four loose tabs glued across the join underneath.
Usage: python3 cad/build_inspection_base.py out_dir
Coordinates as in build_case.py: x from the player's left, y from the rear, z up from the underside of the steel base. ESTIMATES until tried."""
import sys, math, cadquery as cq
from build_board_mounts import BASE_HOLES
W, D, TOP, THICK, RIB = 350.0, 160.0, 1.0, 2.0, 6.5     # the ribs are deeper than a screw head with its washer, so the plate stands on them
CUT, EDGE = 160.0, 2.3
LOW = TOP - THICK
LID = [(x, y) for x in (60, 175, 290) for y in (9, 151)]
POSTS = [(x, 109) for x in (140, 210)]; PEGS = [(x, 131) for x in (140, 210)]; FEET = [(x, y) for x in (20, 330) for y in (30, 130)]
HOLES = [(p, 4.5) for p in LID + POSTS + BASE_HOLES] + [(p, 4.2) for p in PEGS] + [(p, 3.4) for p in FEET]
WINDOWS = {1: (8, 34, 42, 94), 2: (38, 86, 49, 94), 3: (68, 86, 14, 43), 4: (92, 139, 17, 24), 5: (99, 137, 34, 84), 6: (180, 214, 22, 98), 7: (232, 302, 40, 83),
           8: (308, 343, 42, 108), 9: (27, 78, 100, 142), 10: (84, 128, 100, 142), 11: (168, 198, 121, 142), 12: (222, 300, 100, 142), 13: (306, 322, 114, 142)}
TABS, TAB, POCKET = (20, 44, 78, 110), (26.0, 12.0, 4.0), 0.6      # centres of the four glued tabs along the join; each drops into a shallow pocket
TAILS = (61, 131)
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def tail(y, gap): return (cq.Workplane("XY", origin=(0, 0, LOW - 9)).polyline([(CUT + 1, y - 5 - gap), (CUT, y - 5 - gap), (CUT - 8 - gap, y - 8 - gap), (CUT - 8 - gap, y + 8 + gap), (CUT, y + 5 + gap), (CUT + 1, y + 5 + gap)]).close().extrude(20))
def plate():
    p = box(0, W, EDGE, D - EDGE, LOW, TOP)
    rib = box(0, W, EDGE, D - EDGE, LOW - RIB, LOW).cut(box(2.5, W - 2.5, EDGE + 2.5, D - EDGE - 2.5, LOW - RIB - 1, LOW + 1))
    for x0, x1, y0, y1 in WINDOWS.values(): rib = rib.union(box(x0 - 2, x1 + 2, y0 - 2, y1 + 2, LOW - RIB, LOW).edges("|Z").fillet(4))
    p = p.union(rib)
    for x0, x1, y0, y1 in WINDOWS.values(): p = p.cut(box(x0, x1, y0, y1, LOW - RIB - 1, TOP + 1).edges("|Z").fillet(2.5))
    for (x, y), d in HOLES: p = p.cut(cq.Workplane("XY", origin=(x, y, LOW - 1)).circle(d / 2).extrude(THICK + 2))
    for y in TABS: p = p.cut(box(CUT - TAB[0] / 2 - .2, CUT + TAB[0] / 2 + .2, y - TAB[1] / 2 - .2, y + TAB[1] / 2 + .2, LOW - .01, LOW + POCKET))
    return p
def gap_to(win, p):
    x0, x1, y0, y1 = win; return math.hypot(max(x0 - p[0], 0, p[0] - x1), max(y0 - p[1], 0, p[1] - y1))
def real(s): return s.mirror("YZ", basePointVector=(W / 2, 0, 0))     # as in build_case.py: the sums above are left-handed
def mark(s, t, x, y, size=7):                                          # letters cut 0.5 mm into the underside, readable from below with the back at the top
    w = cq.Workplane(cq.Plane(origin=(W - x, y, LOW), xDir=(1, 0, 0), normal=(0, 0, -1))).text(t, size, -0.5, combine=False, kind="bold")
    return s.cut(w)
if __name__ == "__main__":
    out = sys.argv[1]
    for n, w in WINDOWS.items():
        for q, d in HOLES: assert gap_to(w, q) >= 6.95, (n, q, gap_to(w, q))        # 2 mm rib, then 5 mm for the washer and screwdriver
        for y in TABS: assert w[1] + 2 <= CUT - 13.2 or w[0] - 2 >= CUT + 13.2 or w[3] + 2 <= y - 6.2 or w[2] - 2 >= y + 6.2, (n, y)
    for y in TABS:
        for (x, v), d in HOLES: assert math.hypot(max(abs(x - CUT) - 13, 0), max(abs(v - y) - 6, 0)) >= 3.6, (y, x, v)     # clear of the washers
    p = plate(); left = p.intersect(box(-1, CUT, -1, D + 1, -20, 5)); right = p.intersect(box(CUT, W + 1, -1, D + 1, -20, 5))
    for y in TAILS:
        left = left.cut(tail(y, 0.15)); right = right.union(p.intersect(tail(y, 0.0)).intersect(box(CUT - 9, CUT + 1, -1, D + 1, LOW, TOP)))
    halves = dict(left=real(left), right=real(right))
    halves["left"] = mark(mark(halves["left"], "BACK", 115, 10.5, 6), "FRONT", 115, 150, 6)
    halves["right"] = mark(mark(halves["right"], "BACK", 235, 12, 6), "FRONT", 235, 151, 6)
    if "step" in sys.argv: cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound([h.val() for h in halves.values()])), f"{out}/Inspection_base_in_place.step")
    print("halves overlap", round(sum(s.Volume() for s in halves["left"].intersect(halves["right"]).solids().vals()), 3), "mm3")
    for n, h in halves.items():
        assert h.val().isValid() and h.solids().size() == 1, n
        f = h.rotate((0, 0, 0), (1, 0, 0), 180); b = f.val().BoundingBox(); f = f.translate((-b.xmin, -b.ymin, -b.zmin))
        cq.exporters.export(f, f"{out}/Inspection_base_{n}_print.stl"); print(n, f"{b.xlen:.0f} x {b.ylen:.0f} x {b.zlen:.1f} mm")
    t = cq.Workplane()
    for i in range(4): t = t.add(box(i * 18, i * 18 + TAB[1], 0, TAB[0], 0, TAB[2]).edges(">Z").chamfer(0.5).val())
    cq.exporters.export(cq.Workplane(obj=cq.Compound.makeCompound(t.vals())), f"{out}/Inspection_base_four_tabs_print.stl")
