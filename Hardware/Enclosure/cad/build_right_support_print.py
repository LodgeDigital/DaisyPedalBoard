"""Print version of the right screen support, with two breakaway webs in its window (Anthony, 2026-12-29: the thin strip flapped about as it grew
and the bridge at the top failed). The support itself is unchanged; the webs are cut away after printing. Not printed yet.
Usage: python3 cad/build_right_support_print.py printed      (reads and writes in that folder)
The webs run the full height of the window and carry the bridge. They touch the strip and the body only at small ties, 0.4 mm high.
Axes as in build_screen_mount.py; it prints standing up, so Y + 37 is the height above the bed."""
import sys, cadquery as cq
out = sys.argv[1]
part = cq.importers.importStep(f"{out}/Screen_retainer_right_as_fitted.step")
STRIP, BODY = 104.05, 111.15               # X of the window's two long faces
FLOOR, CEILING, BED = -28.4, 28.4, -37.0   # Y of the window's ends, and of the end that stands on the bed
WEB = 0.9                                  # two lines of a 0.4 mm nozzle: a thinner web can be dropped by the slicer
GAP, TIE, STEP = 0.35, 0.4, 6.0            # room between web and part, height of a tie, and distance between ties
UNDER = 0.2                                # one empty layer below the bridge and above the window's floor, so that the webs come off them
FACE = -14.45                              # Z of the bar's outer face; the strip stands out past it
def web(x0, z0, x1, z1, y0, y1):           # upright sheet from (x0, z0) to (x1, z1), WEB thick measured along Z
    return cq.Workplane("XZ", origin=(0, y1, 0)).polyline([(x0, z0 - WEB / 2), (x1, z1 - WEB / 2), (x1, z1 + WEB / 2), (x0, z0 + WEB / 2)]).close().extrude(y1 - y0)
heights = [FLOOR + 3.0 + STEP * i for i in range(9)]
def pair(z_strip, z_body, y_start):
    at = lambda x: z_strip + (z_body - z_strip) * (x - STRIP) / (BODY - STRIP)
    w = web(STRIP + GAP, at(STRIP + GAP), BODY - GAP, at(BODY - GAP), y_start, CEILING - UNDER)
    for y in heights:
        w = w.union(web(STRIP, at(STRIP), STRIP + 1, at(STRIP + 1), y, y + TIE))
        if not -3.5 < y < 3.1: w = w.union(web(BODY - 1, at(BODY - 1), BODY, at(BODY), y, y + TIE))      # the slot for the plug's key is there
    return w
straight = pair(-12.5, -12.5, FLOOR + UNDER)                                          # stands on the window's floor
slanted = pair(-17.2, -13.85, BED)                                            # reaches out to the strip's outer half, so it stands on the bed
slanted = slanted.cut(cq.Workplane().box(60, 40, 30, centered=(True, False, False)).translate((108, FLOOR + UNDER - 40, FACE - GAP)))      # clear of the bar below the window
webs = straight.union(slanted)
overlap = sum(s.Volume() for s in webs.intersect(part).solids().vals())
w = part.union(webs)
assert overlap < 0.01 and w.solids().size() == 1 and w.val().isValid(), (overlap, w.solids().size())
print("webs %.2f cm3, part unchanged: %.4f mm3" % (webs.val().Volume() / 1000 if webs.solids().size() == 1 else sum(s.Volume() for s in webs.solids().vals()) / 1000, w.val().Volume() - part.val().Volume() - sum(s.Volume() for s in webs.solids().vals())))
p = w.rotate((0, 0, 0), (1, 0, 0), 90); bb = p.val().BoundingBox()
cq.exporters.export(p.translate((-bb.xmin, -bb.ymin, -bb.zmin)), f"{out}/Screen_retainer_right_with_webs_print.stl", tolerance=0.02, angularTolerance=0.1)
print("print %.1f x %.1f x %.1f mm" % (bb.xlen, bb.ylen, bb.zlen))
