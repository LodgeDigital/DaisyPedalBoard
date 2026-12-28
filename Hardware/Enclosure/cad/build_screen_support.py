"""Support behind the middle of the screen (2026-12-27: not printed or test-fitted yet, all sizes estimates).
Usage: python3 cad/build_screen_support.py printed/screen_support     (the bar; the recesses it snaps into are cut by build_screen_mount.py)
A one-piece bar crosses the back of the screen board and touches it only on two foam pads. Its rear end hooks into a recess in the outside of the bezel's
rear wall, then its springy front end is pressed down until it clicks into a recess in the front wall (Anthony's idea). Nothing sticks out of the bezel,
so it still drops in through the lid from outside. Feet on the bar rest on the bezel's rim, so that it can't press too hard on the board.
Axes are those of build_screen_mount.py. u = mm from the header end of the board as seen from behind (X = 110.9 - u), v = mm from the board's rear edge."""
import sys, cadquery as cq
BACK, FOAM, SQUEEZE = -11.95, 0.8, 0.2                    # back of the screen board, level with the bezel's rim; foam tape, and how much of it is squeezed
TOP, THICK, DEEP, BOTTOM = -14.6, 3.5, 5.5, -18.8         # the bar's upper face, its thickness, the same over its rear part, and the underside of its two ends
SLIM = (30, 54, 3.0)                                      # v, v, thickness: thinner where the plug of the screw-cap USB lead passes under it (38 x 12.4 x 8.6 mm, 1.7 mm clear at 60 mm case height)
PAD_REAR, PAD_FRONT = (98.5, 111.5, 4, 14), (118.5, 131.5, 59.5, 67.3)      # u, u, v, v: clear of parts, vias and the tracks (photos 2026-12-21 and -27)
REAR, FRONT = (98.5, 112.5), (98.5, 132)                  # u range of each end
WALL = 38.8                                               # outside of the bezel's long walls, which are 2.6 thick
SLOT, SLOT_Z, SLOT_SIDE, REAR_DOWN = 2.2, (-6.1, -4.0), 0.4, -3.4       # recesses: depth (1.4 until 2026-12-28, Anthony wanted more grip; 1.3 of wall is left), z range at the bottom, room at each side; the rear one is nearer the rim, so the bar needs less room behind
REACH, HOLD, CLEAR = 1.8, -6.0, 0.2                       # how far the hooks reach in (was 1.1), the z of the face that holds, and the gap between the arms and the wall
ARM_REAR, ARM_FRONT, ARM_TIP, TAB = 2.4, 1.5, 0.9, 3.0    # (the springy arm has a window, WINDOW, so that it takes half the force) thickness of the stiff rear arm, and of the springy front one at its root and at the hook (tapered, so that it bends further without breaking); finger tab to release it
WINDOW = (107, 123.5, -16.3, -8.0)                         # u, u, z, z
def b(u0, u1, y0, y1, z0, z1): return cq.Workplane("XY").box(u1 - u0, y1 - y0, z1 - z0, centered=False).translate((110.9 - u1, y0, z0))
Y = lambda v: 35.9 - v
def recesses():                                           # the roof slopes up to the outside at 45 degrees, so that it prints without supports
    s = SLOT_SIDE; z0, z1 = SLOT_Z; i = WALL - SLOT; o = WALL + 1
    cut = lambda side, rng, d: cq.Workplane("YZ", origin=(110.9 - rng[1] - s, 0, 0)).polyline([(side * y, z + d) for y, z in ((i, z0), (o, z0), (o, z1 + o - i), (i, z1))]).close().extrude(rng[1] - rng[0] + 2 * s)
    return cut(1, REAR, REAR_DOWN).union(cut(-1, FRONT, 0))
def arm(side, thick, rng, d, tip=None, tab=0):            # side: 1 rear, -1 front
    i = WALL + CLEAR; o = i + thick; e = i + (tip or thick); end, face = -2.6 + d, HOLD + d
    outer = [(o, BOTTOM + 1.8), (e, face), (e + tab, face + 1.0), (e + tab, end)] if tab else [(o, end)]
    p = [(i, BOTTOM), (o, BOTTOM)] + outer + [(i, end), (i, face + 2.9), (WALL - REACH, face + 1.0), (WALL - REACH, face + (0 if tab else 0.25)), (i, face)]        # the rear hook's face slopes a little, so that it goes in while the bar is tilted
    return cq.Workplane("YZ", origin=(110.9 - rng[1], 0, 0)).polyline([(side * y, z) for y, z in p]).close().extrude(rng[1] - rng[0])
def bar():
    f = -WALL + 0.9                                       # front face of the bar's body: the springy arm stands clear of it
    w = b(*REAR, f, WALL - 0.4, TOP - THICK, TOP).union(b(*FRONT, f, Y(54), TOP - THICK, TOP)).union(b(*REAR, Y(50), WALL - 0.4, TOP - DEEP, TOP))
    w = w.edges("|Z").fillet(0.8)
    v0, v1, t = SLIM; w = w.cut(b(REAR[0] - 1, REAR[1] + 1, Y(v1), Y(v0), -25, TOP - t))
    w = w.union(b(*REAR, 36.5, WALL - 0.4, TOP - 2, BACK - 0.1)).union(b(*FRONT, f, -36.5, TOP - 2, BACK - 0.1))        # feet on the rim
    w = w.union(arm(1, ARM_REAR, REAR, REAR_DOWN)).union(b(*REAR, WALL - 3, WALL + CLEAR + ARM_REAR, BOTTOM, TOP - 1))
    w = w.union(arm(-1, ARM_FRONT, FRONT, 0, ARM_TIP, TAB)).union(b(*FRONT, -WALL - CLEAR - ARM_FRONT, -WALL + 4, BOTTOM, BOTTOM + 1.8))
    i, z = WALL + CLEAR, BOTTOM + 1.8                     # slope in the corner where the springy arm starts, where it would crack first
    w = w.union(cq.Workplane("YZ", origin=(110.9 - FRONT[1], 0, 0)).polyline([(-i - 0.3, z - 0.3), (-i + 0.7, z - 0.3), (-i + 0.7, z), (-i, z + 0.7), (-i - 0.3, z + 0.7)]).close().extrude(FRONT[1] - FRONT[0]))
    u0, u1, z0, z1 = WINDOW; w = w.cut(b(u0, u1, -WALL - CLEAR - ARM_FRONT - 1, -WALL - CLEAR + 0.01, z0, z1))
    face = BACK - FOAM + SQUEEZE
    for u0, u1, v0, v1 in (PAD_REAR, PAD_FRONT): w = w.union(b(u0, u1, Y(v1), Y(v0), TOP - 1, face))
    u0, _, v0, v1 = PAD_FRONT; h = face - TOP             # slope beside the front pad, so the bar prints on its edge without supports
    return w.union(cq.Workplane("XZ").workplane(offset=-Y(v0)).polyline([(110.9 - u0, TOP), (110.9 - u0 + h, TOP), (110.9 - u0, TOP + h)]).close().extrude(v1 - v0))
def pads():
    p = [b(u0, u1, Y(v1), Y(v0), BACK - FOAM + SQUEEZE, BACK) for u0, u1, v0, v1 in (PAD_REAR, PAD_FRONT)]
    return p[0].union(p[1])
# parts on the back of the board that lie under or beside the bar: name, u, u, v, v, height (heights: the maker's 3D model and drawing, 4.5 at most; rest typical)
PARTS = [("X2", 113.8, 119.2, 32, 48, 4.5), ("U8", 102.7, 110.3, 53.4, 63.3, 1.9), ("C36", 111.6, 114.6, 55, 61.3, 1.9), ("C37", 114.8, 116.6, 56.3, 59.8, 1),
         ("L4", 110.8, 115.8, 50.8, 53.3, 1.3), ("C29", 100.5, 102.2, 24, 27, 1), ("C30", 105, 109, 24, 27, 1), ("C35", 103, 105, 44, 47, 1),
         ("L3", 123.3, 131.7, 2, 7.5, 3), ("C38", 121.8, 128.8, 8.5, 11.5, 2.2), ("C32", 111.9, 113.6, 36.3, 42.8, 1), ("U9", 125, 134.5, 34, 44, 1.6),
         ("CON3", 156, 163, 28, 56, 2.6), ("SD", 147, 162, 2, 19, 2)]
def parts(): return [(n, b(u0, u1, Y(v1), Y(v0), BACK - h, BACK)) for n, u0, u1, v0, v1, h in PARTS]

if __name__ == "__main__":
    import os
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    w = bar(); assert w.solids().size() == 1
    cq.exporters.export(w, f"{out}/Screen_support_bar_as_fitted.step")
    w = w.rotate((0, 0, 0), (0, 1, 0), 90); q = w.val().BoundingBox()      # on its long straight edge, so that the arms bend along the layers and not across them
    cq.exporters.export(w.translate((-q.xmin, -q.ymin, -q.zmin)), f"{out}/Screen_support_bar_print.stl", tolerance=0.03, angularTolerance=0.15)
    print("bar", [round(v, 1) for v in (q.xlen, q.ylen, q.zlen)])
