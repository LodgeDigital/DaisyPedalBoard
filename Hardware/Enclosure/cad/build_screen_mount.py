"""Printable screen mount parts: bezel + Z-shaped retainer (print 2 of the retainer).
Plate-local coordinates (mm): X across the pedal, Y along the slope, Z normal to the steel, top surface of the steel = Z 0, steel = Z -1.5..0.
Outputs STEP (as fitted) and STL (print orientation) to the folder given as argv[1].
Module: 221.8 x 71.8 PCB, holes 3 mm in from the edges (spacing 215.8 x 65.8), touch glass 210 x 70 x 1.55."""
import sys, os, cadquery as cq
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_screen_support
out = sys.argv[1] if len(sys.argv) > 1 else "."

# How thick the screen really is. Anthony measured 9.4 to 9.5 mm from the front of the glass to the back of the bare board (2026-12-25); the first
# version used 8.0, so the glass touched the bezel and left no room for the foam. (The datasheet's 6.65 +/- 0.3 plus a 1.6 board gives 8.25.)
# The board, its ledge, the bottom of the bezel and the retainers' bars all sit DROP lower than the figures written below; the lip and the foam seat don't move.
SCREEN = 9.45
DROP = SCREEN - 8.0
RIM, LEDGE = -10.5 - DROP, -8.9 - DROP        # bottom of the bezel (level with the back of the board), and the ledge that the board's front rests on

def rect_wp(hx, hy, z):
    return cq.Workplane("XY").workplane(offset=z).rect(2*hx, 2*hy)

# ---------- bezel ----------
FL_X, FL_Y = 123, 43          # flange half sizes (8 mm lip at the ends, 4 mm on the long sides, 0.0 -> steel cut-out is 115 x 39)
flange = cq.Workplane("XY").box(2*FL_X, 2*FL_Y, 2.5, centered=(True, True, False)).edges(">Z").chamfer(0.8)
body = (cq.Workplane("XY").workplane(offset=RIM).rect(229.6, 77.6).extrude(-RIM)
        .edges("|Z").fillet(2.0))
bez = flange.union(body)
# pockets (glass pocket, then the wider board pocket behind it)
# The foam on the glass is 0.8 mm closed-cell PE (Anthony, 2026-12-23), squeezed into a 0.7 mm gap: glass top at Z -2.5, foam seat at -1.8 (was -2.0)
FOAM_SEAT = -1.8
bez = bez.cut(cq.Workplane("XY").workplane(offset=LEDGE).rect(210.6, 70.6).extrude(FOAM_SEAT - LEDGE))      # ledge up to the foam seat
bez = bez.cut(cq.Workplane("XY").workplane(offset=RIM).rect(222.4, 72.4).extrude(1.6))     # the board
# window: 193 x 62 at Z 0 widening to 200 x 69 at the rim (Z 2.5), straight through the roof
win = (cq.Workplane("XY").workplane(offset=0).rect(193, 62)
       .workplane(offset=2.5).rect(200, 69).loft(combine=True))
bez = bez.cut(win)
bez = bez.cut(cq.Workplane("XY").workplane(offset=-2.2).rect(193, 62).extrude(2.3))
# four pilot holes for the M2.5 self-tapping screws, 2.1 mm, 6 mm deep up from the ledge
# measured on the first test print (Anthony, 2026-12-25): the two at the header end (+X) sit 0.5 mm further out than the drawing
HOLE_X, HOLE_X_HEADER = 107.9, 108.4
pts = [(x, sy*32.9) for x in (-HOLE_X, HOLE_X_HEADER) for sy in (-1, 1)]
bez = bez.cut(cq.Workplane("XY").workplane(offset=LEDGE).pushPoints(pts).circle(1.05).extrude(6.0))

# The +X end (header end): the solder pins of the 2 x 20 header stick out of the front of the board, about 1.6 mm (Anthony, first test print,
# 2026-12-24), and hit the ledge. Rows at X 106.4 and 108.9, Y -24.1..24.1. Recess 2.0 mm deep, right across the ledge, clear of the screw holes.
PIN_Y, PIN_DEEP = 27.5, 2.0
assert PIN_Y + 1.5 <= 32.9 - 1.05            # plastic left beside the pilot holes
bez = bez.cut(cq.Workplane("XY").box(111.2 - 105.0, 2 * PIN_Y, PIN_DEEP, centered=(False, True, False)).translate((105.0, 0, LEDGE)))

# The -X end: the display's flat flex folds over at the end of the glass and bulges past it, through the slot in the board, and the bezel pinched it
# (Anthony, 2026-12-25). From his photo it reaches about X -106.7 (its tape -108.2) and Y -22..18, so within about 1 mm. The glass pocket is let out
# there, right up past the back of the touch glass (Z -4.05), clear of the screw holes.
FLEX_X, FLEX_Y, FLEX_TOP = 109.5, 25.0, -3.5
assert FLEX_Y + 1.5 <= 32.9 - 1.05
bez = bez.cut(cq.Workplane("XY").box(FLEX_X - 105.0, 2 * FLEX_Y, FLEX_TOP - LEDGE, centered=(False, True, False)).translate((-FLEX_X, 0, LEDGE)))

# two shallow recesses in the outside of the long walls, for the bar behind the middle of the screen (build_screen_support.py)
bez = bez.cut(build_screen_support.recesses())

# ---------- retainer (+X end; the -X end is the same part turned 180 degrees about Z) ----------
LEN = 74
bar  = cq.Workplane("XY").box(16.5, LEN, 2.5, centered=False).translate((101.9, -LEN/2, -13.0 - DROP))
arm  = cq.Workplane("XY").box(3.0, LEN, 11.3 + DROP, centered=False).translate((115.4, -LEN/2, -13.0 - DROP))
hook = cq.Workplane("XY").box(10.0, LEN, 3.0, centered=False).translate((115.4, -LEN/2, -4.7))
ret = bar.union(arm).union(hook)
def screw_holes(x):                       # 2.8 mm clearance for M2.5
    return cq.Workplane("XY").workplane(offset=-14 - DROP).pushPoints([(x, 32.9), (x, -32.9)]).circle(1.4).extrude(5)

# The +X end (right-hand end in the case) has the screen's 2 x 20 pin header under the bar: rows at X 106.4 and 108.9, Y -25.4..25.4.
# This one has a window that a 40-way ribbon socket (IDC, 2.54 mm) passes through. The socket has a key bump on one long side, and only
# the outer side of the window has room for it, so the plug can't go in the wrong way round. Socket sizes are ESTIMATES: measure one first.
SOCK_L, SOCK_W, KEY_L, KEY_D, GAP = 55.8, 6.1, 4.5, 1.2, 0.5
XC = 107.6
RAIL = 7.0      # was 5.0 and only just longer than the window: it snapped off the first print (Anthony, 2026-12-25)
# Measured from Anthony's photos of the back of the board (2026-12-23), so within about 0.5 mm:
#  - header end: resistors R1 and R2 sit under a corner of the bar (X up to 103.9, Y 30.5 to 33.8), so it is hollowed there, at both
#    corners as they look the same; the white connector CON1 ends at X 101.3, so the bar starts at 102.3 instead of 101.9;
#  - the other end: the display's folded flex comes through the board up to X 103.3, Y -20 to 21, so that retainer's bar is cut back.
ret_h = (ret.union(cq.Workplane("XY").box(1.8, 70, RAIL, centered=False).translate((102.3, -35, RIM - RAIL)))   # a deeper inner rail, run on past the window at both ends
         .cut(cq.Workplane("XY").box(SOCK_W + 2*GAP, SOCK_L + 2*GAP, 20, centered=(True, True, False)).translate((XC, 0, -20 - DROP)))
         .cut(cq.Workplane("XY").box(SOCK_W/2 + GAP + KEY_D, KEY_L + 2*GAP, 9.4, centered=(False, True, False)).translate((XC, 0, -20 - DROP)))
         .cut(cq.Workplane("XY").box(1.0, 200, 30, centered=(False, True, False)).translate((101.3, 0, -20 - DROP))))
for side in (-1, 1):
    ret_h = ret_h.cut(cq.Workplane("XY").box(3.0, 8.0, 1.2, centered=(False, True, False)).translate((101.6, side * 33.6, -11.7 - DROP)))
ret_h = ret_h.cut(screw_holes(HOLE_X_HEADER))
ret = ret.cut(screw_holes(HOLE_X))
# cut-out for the flex: X up to 105, Y -24..24, with 45 degree ends so that it prints standing up without support (3.1 mm lip on the first print)
ret = ret.cut(cq.Workplane("XY").workplane(offset=-15 - DROP).polyline([(101.0, -24), (101.9, -24), (105.0, -20.9), (105.0, 20.9), (101.9, 24), (101.0, 24)]).close().extrude(10))
for side in (-1, 1):                   # slope the rail's ends off at 45 degrees, so that they print without support
    ret_h = ret_h.cut(cq.Workplane("YZ").workplane(offset=100).polyline([(side * 35.1, -13.0 - DROP), (side * 35.1, -18 - DROP), (side * 30.6, -18 - DROP), (side * 30.6, -17.5 - DROP)]).close().extrude(4.2))
assert SOCK_L / 2 + GAP + 1.5 <= 32.9 - 1.4            # wall left beside the screw holes

def export(shape, name):
    cq.exporters.export(shape, f"{out}/{name}.step")

bez_step = bez
ret_step = ret
cq.exporters.export(ret_h, f"{out}/Screen_retainer_right_as_fitted.step")
cq.exporters.export(bez_step, f"{out}/Screen_bezel_as_fitted.step")
cq.exporters.export(ret_step, f"{out}/Screen_retainer_as_fitted.step")
# print orientations: bezel upside down (rim on the bed), retainer standing on its 74 mm end so every layer is the full Z profile
bez_print = bez.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, 2.5))
cq.exporters.export(bez_print, f"{out}/Screen_bezel_print.stl")
ret_print = ret.rotate((0, 0, 0), (1, 0, 0), 90)
bb = ret_print.val().BoundingBox()
ret_print = ret_print.translate((-bb.xmin, -bb.ymin, -bb.zmin))
cq.exporters.export(ret_print, f"{out}/Screen_retainer_print.stl")
rh = ret_h.rotate((0, 0, 0), (1, 0, 0), 90); bb = rh.val().BoundingBox()
cq.exporters.export(rh.translate((-bb.xmin, -bb.ymin, -bb.zmin)), f"{out}/Screen_retainer_right_print.stl")
for n, s in (("bezel", bez), ("retainer", ret), ("right retainer", ret_h)):
    v = s.val(); b = v.BoundingBox()
    print(n, "valid", v.isValid(), "solids", len(s.solids().vals()), "vol cm3 %.1f" % (v.Volume()/1000),
          "bbox %.1f x %.1f x %.1f" % (b.xlen, b.ylen, b.zlen))
