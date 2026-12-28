"""Exploded 3D view of the whole pedal: turns the CAD files and both board layouts into one web page with sliders, and checks that nothing collides.
Usage: python3 cad/build_exploded.py boards_dir out_dir     (boards_dir holds MainBoard.json and PowerBoard.json, see export_board_outlines.py)
World axes as the player sees them: X right (0 = middle), Y up (0 = underside of the base), Z towards the player (-80 = back, 80 = front)."""
import sys, json, math, base64, numpy as np, cadquery as cq
boards, out = sys.argv[1], sys.argv[2]
sys.path.insert(0, "cad")
import build_screen_support
from build_board_mounts import REAR
S = 30 / 160; TH = math.atan(S); C, SN = math.cos(TH), math.sin(TH)
PLAYER = lambda x: x - 175                          # x from the player's left -> world X
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def cyl(p, d, r, l): return cq.Workplane(cq.Plane(origin=p, normal=d)).circle(r).extrude(l)
def step(f): return cq.importers.importStep(f)
def case(w): return w.rotate((0, 0, 0), (1, 0, 0), -90).rotate((0, 0, 0), (0, 1, 0), 180).translate((175, 0, -80))    # STEP axes -> world
LID = lambda x, s, up=0: cq.Vector(PLAYER(x), REAR - SN * s + C * up, -80 + C * s + SN * up)                            # a point on the lid, s mm down the slope
N = (0, C, SN)
def onlid(w): return w.val().moved(cq.Location(cq.Plane(origin=LID(175, 50), xDir=(1, 0, 0), normal=N)))             # screen mount axes -> world
def lid(w): return cq.Workplane(obj=onlid(w))
P = []
def add(name, group, colour, w, note="", ghost=False, tol=0.12):
    P.append(dict(name=name, group=group, colour=colour, w=w, note=note, ghost=ghost, tol=tol))
BLACK, STEEL, GREEN, WHITE, GOLD, ORANGE, RED, TODO = "#26282c", "#c9ced6", "#1f7a4d", "#eeebe0", "#d9b04c", "#e8843c", "#e02b2b", "#b05cd6"

# ---------- lid, with what is fixed to it ----------
wrap = case(step("step/Pedal_Sheet2_wrap_1p5mm.step")); base = case(step("step/Pedal_Sheet1_base_and_walls_1mm.step"))
add("Lid", "lid", BLACK, wrap, "1.5 mm steel: front, sloped top and back in one piece.")
bez = step("printed/Screen_bezel_as_fitted.step"); left = step("printed/Screen_retainer_as_fitted.step").rotate((0, 0, 0), (0, 0, 1), 180); right = step("printed/Screen_retainer_right_as_fitted.step")
add("Bezel", "bezel", "#3b4048", lid(bez), "Printed. Drops in from the outside.")
foam = box(-105, 105, -35, 35, -2.5, -1.8).cut(box(-98.5, 98.5, -32.2, 32.2, -5, 5))
add("Foam", "foam", ORANGE, lid(foam), "0.8 mm foam, stuck to the back of the bezel.")
pcb = box(-110.9, 110.9, -35.9, 35.9, -11.95, -10.35)
for x in (-107.9, 107.9):
    for y in (-32.9, 32.9): pcb = pcb.cut(cyl((x, y, -13), (0, 0, 1), 1.5, 4))
add("Screen", "screen", "#0d1722", lid(box(-105, 105, -35, 35, -4.05, -2.5)), "Goes in from underneath, glass against the foam.")
add("Screen", "screen", "#59616c", lid(box(-102.9, 102.9, -33.9, 33.9, -10.35, -4.05)))
add("Screen", "screen", "#17304a", lid(pcb))
add("Screen socket", "screen", "#111111", lid(box(105.1, 110.2, -25.4, 25.4, -14.45, -11.95).union(box(106, 109.3, -24.5, 24.5, -20, -14.45))), "The 40-pin ribbon plugs in here, through the right support.")
add("Left support", "support", ORANGE, lid(left), "Printed. Holds the left end of the screen.")
add("Right support", "support", ORANGE, lid(right), "Printed. Has the slot for the ribbon plug.")
scr = cq.Workplane()
for x in (-107.9, 108.4):
    for y in (-32.9, 32.9): scr = scr.union(cyl((x, y, -16.2), (0, 0, 1), 2.4, 1.75)).union(cyl((x, y, -14.45), (0, 0, 1), 1.25, 10))
add("Centre support", "bar", ORANGE, lid(build_screen_support.bar()), "Printed. Clips into the bezel and stops the middle of the screen bowing.")
add("Screen screws", "screenscrew", STEEL, lid(scr), "Four M2.5 x 10 mm, from underneath.")
def lidcyl(x, s, a, b, r): return cyl(LID(x, s, a).toTuple(), N, r, b - a)
SLOT = (35, 105, 175, 245, 315)
# The real footswitch (Anthony's photos, 2026-12-25). Measured: body 13.6 deep and 12.7 wide, 29.5 long with its two solder tags.
# Read off the photos, within about 0.5 mm: body 23 long, not centred on the thread (9 mm one way, 14 the other, 20.4 to the tips of the tags),
# thread 12 across and 15 long, button top 24.8 above the body, washer 16 across.
# LOW = thread left above the lid's outer face, for the washer and top nut: the lowest the button can sit. A second nut under the lid holds the depth.
SW_BODY, SW_WIDE, SW_SHORT, SW_LONG, SW_TAG, SW_THREAD, SW_TOP, LOW = 13.6, 12.7, 9.1, 14.0, 20.4, 15.0, 24.8, 4.0
def footswitch(x, s, turn, low=0):         # turn: which way the tags point, in degrees from right; -90 is towards the player. low: inner nut lowered, to clamp the earth tag
    top = LOW - SW_THREAD
    b = box(-SW_SHORT, SW_LONG, -SW_WIDE / 2, SW_WIDE / 2, top - SW_BODY, top).edges("|Z").fillet(3)
    b = b.union(cyl((0, 0, top), (0, 0, 1), 5.95, SW_THREAD)).union(cyl((0, 0, -4.5 - low), (0, 0, 1), 7.6, 3))
    tags = box(SW_LONG, SW_TAG, -4.5, -3, top - 8, top - 3).union(box(SW_LONG, SW_TAG, 3, 4.5, top - 8, top - 3))
    knob = cyl((0, 0, LOW), (0, 0, 1), 4, SW_TOP - SW_THREAD)
    pl = cq.Location(cq.Plane(origin=LID(x, s), xDir=(1, 0, 0), normal=N))
    put = lambda w: cq.Workplane(obj=cq.Compound.makeCompound(w.rotate((0, 0, 0), (0, 0, 1), turn).vals()).moved(pl))
    return put(b), put(tags), put(knob)
for x, s, n, turn in [(x, 127, f"Slot switch {i + 1}", 0) for i, x in enumerate(SLOT)] + [(26, 50, "Preset back switch", -90), (324, 50, "Preset next switch", -90)]:
    b, tags, knob = footswitch(x, s, turn, 1.0 if x == 315 else 0)
    add(n, "switch", "#33373d", b, "Your real switch, set as low as it goes: 23 mm deep inside, button 13.8 mm above the lid.")
    add(n, "switch", GOLD, tags); add(n, "switch", "#e6e9ee", knob)
    add(n, "nut", STEEL, lidcyl(x, s, 0, 3, 8).cut(lidcyl(x, s, -1, 4, 6)))
# One earth wire: a ring tag (M12, 13 mm hole, 19.2 across, 1 mm thick, 29 mm from the centre to its end) under the lid, clamped by the inner nut of the slot 5 switch
tag = cyl((0, 0, -2.5), (0, 0, 1), 9.6, 1).union(box(-29, -8, -3.4, 3.4, -2.5, -1.5)).cut(cyl((0, 0, -3), (0, 0, 1), 6.5, 3))
add("Earth tag", "switch", GOLD, cq.Workplane(obj=tag.val().moved(cq.Location(cq.Plane(origin=LID(315, 127), xDir=(1, 0, 0), normal=N)))), "Joins the lid to the circuit's ground, through the slot 5 switch's own ground wire.")
for i, x in enumerate(SLOT): add(f"Slot light {i + 1}", "led", RED, lidcyl(x, 105.5, -7, 0.3, 2.35).union(lidcyl(x, 105.5, -8, -7, 2.9)), "5 mm red LED, glued from inside.")

# ---------- back panel parts ----------
ZB = -80
add("Rocker switch", "panel", "#17181a", box(PLAYER(99) - 7.5, PLAYER(99) + 7.5, 15.5, 26.5, ZB - 2, ZB).union(box(PLAYER(99) - 6.9, PLAYER(99) + 6.9, 16.6, 25.4, ZB, ZB + 16)), "Your real switch: snaps in from outside. Its hole, 14 x 9 mm, is tried; its depth is the seller's.")
add("Rocker switch", "panel", RED, box(PLAYER(99) - 5.5, PLAYER(99) + 5.5, 18, 24, ZB - 3.2, ZB - 2))
back = lambda x, z, a, b, r: cyl((PLAYER(x), z, ZB + a), (0, 0, 1), r, b - a)
usb = back(150, 21, -18, 0, 8.5).union(back(150, 21, 0, 8, 8)).union(back(150, 21, 8, 17.3 + 1.5, 5))
usb = usb.cut(wrap)
add("Screw-cap USB", "panel", "#1b1c1f", usb, "For firmware updates. Reaches 17.3 mm inside, as you measured.")
add("Charge light", "chargeled", RED, back(60, 33, -0.3, 7, 2.35), "Same red LED, glued from inside.")

# ---------- the boards ----------
def board(name, x0, y0, w, d, top, group, holes, note):
    b = box(PLAYER(x0), PLAYER(x0) + w, top - 1.6, top, y0 - 80, y0 - 80 + d)
    for hx, hy in holes: b = b.cut(cyl((PLAYER(x0) + hx, top - 3, y0 - 80 + hy), (0, 1, 0), 1.6, 5))
    add(name, group, GREEN, b, note)
    parts = json.load(open(f"{boards}/{name.split()[0]}Board.json"))
    small = []
    for ref, lib, val, flip, xa, xb, ya, yb in parts:
        at = lambda m, h0, h1, col, nm, nt="", g=group: add(nm, g, col, box(PLAYER(x0) + xa + m, PLAYER(x0) + xb - m, top + h0, top + h1, y0 - 80 + ya + m, y0 - 80 + yb - m), nt)
        if lib.startswith("Jack_6.35"):
            cx = PLAYER(x0) + (xa + xb) / 2 - 0 ; title = {"J1": "Guitar in", "J3": "Foot pedal", "J2": "Amp out"}[ref]
            cx = {"J1": 238, "J3": 268, "J2": 304}[ref] - 175
            add(title, group, "#2f3238", box(cx - 9.1, cx + 9.1, top, top + 15.67, -78.5, -78.5 + 23.5), "Neutrik jack, soldered to the main board.")
            add(title, group, STEEL, cyl((cx, top + 8.14, -78.5), (0, 0, -1), 5.7, 9.5).cut(cyl((cx, top + 8.14, -70), (0, 0, -1), 3.3, 30)))
            add("Jack nuts", "jacknut", STEEL, cyl((cx, top + 8.14, ZB), (0, 0, -1), 7.5, 2.4).cut(cyl((cx, top + 8.14, ZB + 1), (0, 0, -1), 5.8, 9)), "Three nuts on the outside. They hold the back of the main board.")
        elif "Seed" in lib:
            at(0.6, 0, 8.5, "#101114", "Daisy Seed"); at(0.6, 8.5, 10.1, "#1b1d22", "Daisy Seed", "The brain. Plugs into two rows of sockets."); at(4.5, 10.1, 12.5, "#aab0b8", "Daisy Seed")
        elif "IDC" in lib: at(0.5, 0, 9, "#33363c", "Ribbon socket", "Opens to the right. The screen's ribbon plugs in here.")
        elif "JST_XH" in lib or "JST_VH" in lib: at(0.5, 0, 7 if "XH" in lib else 8.5, WHITE, "Battery socket" if "VH" in lib else "Lead sockets", "Leads to the switches, LEDs and the other board plug in here.")
        elif "CP_Elec" in lib: at(0.4, 0, 7.7, "#b9bfc7", "Capacitor")
        elif "USB_C" in lib: add("USB-C power", group, STEEL, box(PLAYER(x0) + 23.05 - 4.5, PLAYER(x0) + 23.05 + 4.5, top, top + 3.2, y0 - 80 - 0.0, y0 - 80 + 7.3), "Charges and powers the pedal. Lines up with the slot in the back.")
        elif lib.startswith(("TestPoint", "Mounting")): pass
        else: small.append(box(PLAYER(x0) + xa + 0.5, PLAYER(x0) + xb - 0.5, top, top + (3 if lib.startswith("L_Sun") else 1.1), y0 - 80 + ya + 0.4, y0 - 80 + yb - 0.4))
    add(name, group, "#2a2d33", cq.Workplane(obj=cq.Compound.makeCompound([s.val() for s in small])))
TOPM, TOPP = 12.86, 19.4
board("Main board", 220, 3, 94, 100, TOPM, "main", [(4.05, 30.05), (90.25, 26.85)], "Carries the Seed and the three jacks.")
board("Power board", 37, 2, 50, 47, TOPP, "power", [(13.85, 5.05), (38.05, 5.05), (4.25, 26.55), (23.65, 37.05)], "Charges the battery and makes the 5 V.")
# the printed mounts, screwed to the boards before they go in, and the seat that stays on the base
import build_board_mounts as M
assert (TOPM, TOPP) == (M.MAIN_TOP, M.POWER_TOP)
def stand(w, x, y, z): return w.mirror("XZ").rotate((0, 0, 0), (1, 0, 0), -90).translate((PLAYER(x), z, y - 80))       # part axes -> world, foot at x, y, z
def m3(p, d, l=6, nm="Board screws", g="main", nt="M3 x 6 mm self-tappers."):                                       # p = under the head, d = the way it points
    add(nm, g, STEEL, cyl(p, d, 1.25, l).union(cyl(p, tuple(-v for v in d), 2.8, 2.2)), nt)
for g, n, top, pts in (("main", "Main board posts", TOPM, M.MAIN_POSTS), ("power", "Power board posts", TOPP, M.POWER_POSTS)):
    for x, y in pts:
        add(n, g, ORANGE, stand(M.post(top), x, y, 1), "Printed. Screwed to the board from above before it goes in. The base then screws into them from below.")
        m3((PLAYER(x), top, y - 80), (0, -1, 0), g=g)
for x, y in M.BLOCKS:
    add("Power board blocks", "power", ORANGE, stand(M.block(), x, y, TOPP), "Printed. Screwed to the power board from below, and through the back panel from outside.")
    m3((PLAYER(x), TOPP - 1.6, y - 80), (0, 1, 0), g="power")
    m3((PLAYER(x), M.BLOCK_Z, -80), (0, 0, 1), nm="Back panel screws", g="blockscrew", nt="Two M3 x 6 mm self-tappers, through the back into the printed blocks.")
add("Main board seat", "base", ORANGE, stand(M.seat(), M.SEAT_X[0], M.SEAT_Y[0], 1), "Printed. Screwed to the base, with two layers of foam tape on top. The front of the main board rests on it.")
add("Foam tape", "base", "#3f4449", box(PLAYER(M.SEAT_X[0]), PLAYER(M.SEAT_X[1]), TOPM - 1.6 - M.SEAT_FOAM, TOPM - 1.6, M.SEAT_Y[0] - 80, M.SEAT_Y[1] - 80), "Two layers of the 0.8 mm tape, lightly squeezed.")

# ---------- the base ----------
add("Base", "base", "#3a3d43", base, "1 mm steel: the floor and both side walls.")
add("Battery", "base", "#2f6fd0", cq.Workplane("XY", origin=(PLAYER(118), 11.5, 25 - 80)).slot2D(56, 19).extrude(68), "The seller's size, 68 x 56 x 19 mm. Its place isn't settled: this is the suggested one, beside the power board.")
for i, x in enumerate((140, 210)):
    add("Support posts", "base", ORANGE, case(step("printed/Support_post_as_fitted.step").translate((350 - x, 120, 1))), "Printed. They hold the lid up between the switches, with two layers of foam tape on top.")
for x in (20, 330):
    for y in (30, 130): add("Rubber feet", "foot", "#141517", cyl((PLAYER(x), 0, y - 80), (0, -1, 0), 7, 5), "5 mm tall, held by an M3 bolt and nut. Width to be measured.")
scr = cq.Workplane()
for x in (60, 175, 290):
    for y in (9, 151): scr = scr.union(cyl((PLAYER(x), -1.8, y - 80), (0, 1, 0), 2.8, 1.8)).union(cyl((PLAYER(x), 0, y - 80), (0, 1, 0), 1.25, 6))
for x in (140, 210): scr = scr.union(cyl((PLAYER(x), -1.8, 109 - 80), (0, 1, 0), 2.8, 1.8)).union(cyl((PLAYER(x), 0, 109 - 80), (0, 1, 0), 1.25, 10))
for x, y in M.BASE_HOLES: scr = scr.union(cyl((PLAYER(x), -1.8, y - 80), (0, 1, 0), 2.8, 1.8)).union(cyl((PLAYER(x), 0, y - 80), (0, 1, 0), 1.25, 5.5))
add("Base screws", "basescrew", STEEL, scr, "Six hold the lid to the base, two hold the lid's support posts, four hold the board posts and two hold the seat.")

# ---------- does anything collide? ----------
def bb(w): return w.val().BoundingBox() if len(w.vals()) == 1 else cq.Compound.makeCompound(w.vals()).BoundingBox()
def near(a, b, d): return all(getattr(a, k + "min") + d[i] < getattr(b, k + "max") and getattr(b, k + "min") < getattr(a, k + "max") + d[i] for i, k in enumerate("xyz"))
B = [bb(p["w"]) for p in P]
def clash(i, j, d=(0, 0, 0)):
    if not near(B[i], B[j], d): return 0
    try: return sum(s.Volume() for s in P[i]["w"].translate(d).intersect(P[j]["w"]).solids().vals())
    except Exception as e: return -1
print("clashes with everything fitted (over 1 mm3):")
skip = {("lid", "basescrew"), ("bezel", "screenscrew"), ("base", "basescrew"), ("foot", "base"), ("support", "screenscrew"), ("screen", "screenscrew")}
mount = lambda p: "posts" in p["name"] or "blocks" in p["name"] or "seat" in p["name"] or "Board screws" == p["name"]
for i in range(len(P)):
    for j in range(i):
        a, b = P[i], P[j]
        if a["group"] == b["group"] and not (mount(a) or mount(b)) and a["group"] in ("main", "power", "screen", "switch", "panel") or a["name"] == b["name"] or (a["group"], b["group"]) in skip or (b["group"], a["group"]) in skip or a["ghost"] or b["ghost"]: continue
        v = clash(i, j)
        if abs(v) > 1: print(f"  {a['name']} / {b['name']}: {v:.0f} mm3")
# Taking the boards out through the open bottom, with the base off. The main board can't simply drop: the jacks' threads catch the lid's back flange.
# So it slides 10 mm forward and its front edge tips down. The page plays exactly these poses: angle, up/down, forward.
PIVOT = (12, -60)
PATH = dict(main=[(0, 0, 0), (0, 0, 10), (24, 0, 10), (42, 0, 10), (55, 0, 7), (70, -4, 10), (70, -30, 10), (70, -60, 10), (70, -100, 10)],
            power=[(0, 0, 0), (0, 0, 16), (0, -8, 16), (0, -16, 16), (0, -24, 16), (0, -32, 16), (0, -45, 16), (0, -60, 16)])
def group(*g): return cq.Compound.makeCompound([s for p in P if p["group"] in g and not p["ghost"] for s in p["w"].vals()])
stay = group("lid", "bezel", "screen", "support", "screenscrew", "switch", "led", "chargeled", "panel")
for g, poses in PATH.items():
    for ang, dy, dz in poses:
        m = group(g).rotate(cq.Vector(0, *PIVOT), cq.Vector(1, *PIVOT), ang).translate(cq.Vector(0, dy, dz))
        v = sum(s.Volume() for s in m.intersect(stay).Solids())
        print(f"  {g} board out, tipped {ang}, {-dy} down, {dz} forward: {'clear' if v < 1 else f'HITS, {v:.0f} mm3'}")
        assert v < 1

# ---------- meshes ----------
res = []
for p in P:
    tri = []
    for s in p["w"].vals():
        v, t = s.tessellate(p["tol"], 0.35)
        v = np.array([q.toTuple() for q in v]); tri.append(v[np.array(t)].reshape(-1))
    a = np.round(np.concatenate(tri) * 50).astype("<i2")
    res.append(dict(n=p["name"], g=p["group"], c=p["colour"], t=p["note"], q=int(p["ghost"]), m=base64.b64encode(a.tobytes()).decode()))
json.dump(dict(path=PATH, pivot=PIVOT, parts=res), open(f"{out}/parts.json", "w"), separators=(",", ":"))
print(len(res), "parts,", round(sum(len(r["m"]) for r in res) / 1e6, 2), "MB")
