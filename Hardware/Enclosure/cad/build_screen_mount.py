"""Printable screen mount parts: bezel + Z-shaped retainer (print 2 of the retainer).
Plate-local coordinates (mm): X across the pedal, Y along the slope, Z normal to the steel, top surface of the steel = Z 0, steel = Z -1.5..0.
Outputs STEP (as fitted) and STL (print orientation) to the folder given as argv[1].
Module: 221.8 x 71.8 PCB, holes 3 mm in from the edges (spacing 215.8 x 65.8), touch glass 210 x 70 x 1.55."""
import sys, cadquery as cq
out = sys.argv[1] if len(sys.argv) > 1 else "."

def rect_wp(hx, hy, z):
    return cq.Workplane("XY").workplane(offset=z).rect(2*hx, 2*hy)

# ---------- bezel ----------
FL_X, FL_Y = 123, 43          # flange half sizes (8 mm lip at the ends, 4 mm on the long sides, 0.0 -> steel cut-out is 115 x 39)
flange = cq.Workplane("XY").box(2*FL_X, 2*FL_Y, 2.5, centered=(True, True, False)).edges(">Z").chamfer(0.8)
body = (cq.Workplane("XY").workplane(offset=-10.5).rect(229.6, 77.6).extrude(10.5)
        .edges("|Z").fillet(2.0))
bez = flange.union(body)
# pockets (glass pocket, then the wider board pocket behind it)
bez = bez.cut(cq.Workplane("XY").workplane(offset=-8.9).rect(210.6, 70.6).extrude(6.9))      # Z -8.9..-2
bez = bez.cut(cq.Workplane("XY").workplane(offset=-10.5).rect(222.4, 72.4).extrude(1.6))     # Z -10.5..-8.9
# window: 193 x 62 at Z 0 widening to 200 x 69 at the rim (Z 2.5), straight through the roof
win = (cq.Workplane("XY").workplane(offset=0).rect(193, 62)
       .workplane(offset=2.5).rect(200, 69).loft(combine=True))
bez = bez.cut(win)
bez = bez.cut(cq.Workplane("XY").workplane(offset=-2.2).rect(193, 62).extrude(2.3))
# four pilot holes for the M2.5 self-tapping screws, 2.1 mm, 6 mm deep up from the ledge
pts = [(sx*107.9, sy*32.9) for sx in (-1, 1) for sy in (-1, 1)]
bez = bez.cut(cq.Workplane("XY").workplane(offset=-8.9).pushPoints(pts).circle(1.05).extrude(6.0))

# ---------- retainer (+X end; the -X end is the same part turned 180 degrees about Z) ----------
LEN = 74
bar  = cq.Workplane("XY").box(16.5, LEN, 2.5, centered=False).translate((101.9, -LEN/2, -13.0))
arm  = cq.Workplane("XY").box(3.0, LEN, 11.3, centered=False).translate((115.4, -LEN/2, -13.0))
hook = cq.Workplane("XY").box(10.0, LEN, 3.0, centered=False).translate((115.4, -LEN/2, -4.7))
ret = bar.union(arm).union(hook)
ret = ret.cut(cq.Workplane("XY").workplane(offset=-14).pushPoints([(107.9, 32.9), (107.9, -32.9)]).circle(1.4).extrude(5))   # 2.8 mm clearance for M2.5

def export(shape, name):
    cq.exporters.export(shape, f"{out}/{name}.step")

bez_step = bez
ret_step = ret
cq.exporters.export(bez_step, f"{out}/Screen_bezel_as_fitted.step")
cq.exporters.export(ret_step, f"{out}/Screen_retainer_as_fitted.step")
# print orientations: bezel upside down (rim on the bed), retainer standing on its 74 mm end so every layer is the full Z profile
bez_print = bez.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, 2.5))
cq.exporters.export(bez_print, f"{out}/Screen_bezel_print.stl")
ret_print = ret.rotate((0, 0, 0), (1, 0, 0), 90)
bb = ret_print.val().BoundingBox()
ret_print = ret_print.translate((-bb.xmin, -bb.ymin, -bb.zmin))
cq.exporters.export(ret_print, f"{out}/Screen_retainer_print.stl")
for n, s in (("bezel", bez), ("retainer", ret)):
    v = s.val(); b = v.BoundingBox()
    print(n, "valid", v.isValid(), "solids", len(s.solids().vals()), "vol cm3 %.1f" % (v.Volume()/1000),
          "bbox %.1f x %.1f x %.1f" % (b.xlen, b.ylen, b.zlen))
