#!/usr/bin/env python3
"""Lays out the main board (MainBoard.kicad_pcb): 94 x 100 mm, four copper layers, parts on top.

    FREEROUTING=/path/to/freerouting-2.2.4-executable.jar python3 build_board.py [place]

"place" stops before the tracks. The board's corner (0, 0) is x 220, y 3 in the case drawing (Enclosure/cad/build_back_panel.py),
so case x = 220 + board x. Once someone edits the board by hand in KiCad, that file is the master: don't run this again."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_board import *

W, H = 94, 100

# The Seed's two 20-way sockets as one part: USB end to the left, pin 1 bottom left, pin 40 top left (seen from above)
os.makedirs(f"{HERE}/Pedal.pretty", exist_ok=True)
pads = "".join(f'(pad "{n}" thru_hole {"rect" if n == 1 else "circle"} (at {(n - 1 if n <= 20 else 40 - n) * 2.54:.2f} {0 if n <= 20 else -15.24}) '
               f'(size 1.7 1.7) (drill 1) (layers "*.Cu" "*.Mask"))\n' for n in range(1, 41))
box = lambda x0, y0, x1, y1, l, w: f'(fp_rect (start {x0} {y0}) (end {x1} {y1}) (stroke (width {w}) (type solid)) (fill none) (layer "{l}"))\n'
open(f"{HERE}/Pedal.pretty/Daisy_Seed_sockets_2x20.kicad_mod", "w").write(
    '(footprint "Daisy_Seed_sockets_2x20" (version 20221018) (generator build_board) (layer "F.Cu") (attr through_hole)\n'
    '(descr "Daisy Seed in two 1x20 2.54 mm sockets, rows 15.24 mm apart; Seed outline 51 x 18 mm")\n'
    '(fp_text reference "REF**" (at 24 -7.62) (layer "F.SilkS") (effects (font (size 1 1) (thickness 0.15))))\n'
    '(fp_text value "Daisy_Seed" (at 24 -5) (layer "F.Fab") (effects (font (size 1 1) (thickness 0.15))))\n'
    + box(-1.37, -16.62, 49.63, 1.38, "F.SilkS", 0.15) + box(-1.37, -16.62, 49.63, 1.38, "F.Fab", 0.1) + box(-1.9, -17.1, 50.1, 1.9, "F.CrtYd", 0.05)
    + box(-2.9, -12.1, 1, -3.1, "F.SilkS", 0.15) + pads + ")\n")
open(f"{HERE}/fp-lib-table", "w").write('(fp_lib_table\n  (version 7)\n  (lib (name "Pedal")(type "KiCad")(uri "${KIPRJMOD}/Pedal.pretty")(options "")(descr ""))\n)\n')

board = Board(HERE, "MainBoard", {
    "Default": (0.25, 0.2, 0.6, 0.3, []),
    "Power": (1.0, 0.25, 0.8, 0.4, ["5V", "5V_SCREEN", "SEED_5V"]),
    "Supply": (0.5, 0.2, 0.6, 0.3, ["3V3", "AUDIO_3V3", "GND"]),
})
P = board.place
board.outline(W, H)

# ---- back edge: the jacks. Their front faces sit on the inside of the back panel, 1.5 mm behind the board's edge
for ref, x, name in (("J1", 238, "GUITAR IN"), ("J3", 268, "FOOT PEDAL"), ("J2", 304, "AMP OUT")):
    P(ref, x - 220 + 8.115, 1.5 + 3.91 - 3, -90)
    board.text(name, x - 220, 23.2, 1.0)

# ---- the Seed and the screen's ribbon header
SEED = (4.5, 61.6)
P("U2", *SEED)
board.text("< USB          DAISY SEED 3", SEED[0] + 20, SEED[1] - 7.6, 1.4)
J5 = (66, 35.4)
P("J5", *J5)
board.text("SCREEN", 81.5, 60, 1.6, 90)

# ---- front edge: a pair of plugs for each slot, left to right, as on the pedal; then the right preset switch
for i in range(5):
    for k, ref, name in ((0, f"J{6 + i}", f"SW{i + 1}"), (1, f"J{13 + i}", f"LED{i + 1}")):
        cx = 4.5 + 8.55 * (2 * i + k)
        P(ref, cx - 1.25, 94.5)
        board.text(name, cx, 91.2, 1.0)
        if k:
            board.text("+", cx - 3.0, 90.6, 1.2)
P("J12", 90.0, 94.6 + 1.25, 90); board.text("NEXT", 90.0, 89.6, 1.0)
# ---- left edge: the left preset switch, and 5 V from the power board
P("J11", 4.4, 67.8 + 1.25, 90); board.text("BACK", 9.2, 67.4, 1.0, 90)
P("J4", 4.4, 80.1 + 5, 90); board.text("5V IN", 9.2, 80, 1.0, 90)

# ---- guitar input: the delicate part, close to its jack and far from the ribbon
P("R1", 26.1, 25.5, 90); P("C1", 22.6, 27.4); P("R2", 19.0, 27.4, 180); P("C2", 25.0, 30.5, 180)
P("R3", 19.0, 31.0, 90); P("D1", 23.0, 33.8, 0); P("U1", 22.5, 39.2); P("C3", 30.0, 37.3)
P("C5", 17.2, 40.0, 90); P("C4", 14.4, 40.4, 90); P("R4", 10.6, 42.6)
P("R5", 14.5, 31.0, 90); P("R6", 14.5, 35.0, 90); P("C6", 10.5, 33.0, 90)

# ---- foot pedal
P("R9", 52.6, 25.6, 90); P("R10", 49.0, 25.6, 90); P("R11", 45.4, 25.6, 90); P("D2", 41.6, 26.0, 0); P("C9", 38.0, 26.0, 90)

# ---- out to the amp
P("C7", 54.0, 33.0); P("R7", 84.0, 25.6, 90); P("C8", 80.6, 25.6, 90); P("R8", 77.4, 25.6, 90)
P("R42", 81.2, 28.6); P("D4", 84.0, 30.2, 90)

# ---- 5 V, and the screen's power switch
P("D3", 12.3, 79.0, -90); P("C10", 20.2, 82.0); P("R13", 28.0, 76.5, 90); P("C13", 20.2, 70.2)
P("C11", 32.4, 76.5, 90); P("U3", 37.4, 78.0); P("R12", 34.2, 82.6, 0); P("C12", 38.6, 82.6, 0); P("R14", 42.0, 78.0, 90)
P("C14", 49.4, 82.0); P("C15", 45.6, 75.8, 0)

# ---- one small resistor in each screen signal, in line with its pin (low parts: the screen's own plug is just above)
used = [("R15", 5), ("R16", 6), ("R17", 7), ("R18", 8), ("R19", 11), ("R20", 14), ("R21", 31), ("R22", 32), ("R23", 34), ("R24", 35),
        ("R25", 37), ("R26", 38), ("R27", 39), ("R28", 40)]
for ref, n in used:
    y = J5[1] + 2.54 * ((n - 1) // 2)
    near_first = net.where[(ref, "1")] == net.where[("J5", str(n))]  # which of its legs faces the header
    P(ref, 61.8 if n % 2 else 57.6, y, 180 if near_first else 0)

# ---- each LED's resistor and each switch's 1k behind the plugs; the switches' capacitors by the Seed's pins
for k, ref in enumerate(("R29", "R36", "R30", "R37", "R31", "R38", "R32", "R39", "R33", "R40", "R35", "C22")):
    P(ref, 12.6 + 3.95 * k, 88.6, 180 if ref in ("R36", "R37", "R38", "R39", "R40") else 0)
for i in range(5):
    P(f"C{16 + i}", SEED[0] + 2.54 * (40 - (26 - i)), 42.6, 90)
P("R34", 11.6, 67.4, 90); P("C21", SEED[0] + 2.54 * 10, 42.6, 90)

# ---- the battery level, and somewhere to touch a meter
P("C23", SEED[0] + 2.54 * 11 + 0.3, 42.6, 90); P("R41", 36.0, 42.6, 90)
for ref, x, y, name in (("TP1", 28.0, 82.0, "5V"), ("TP2", 28.5, 68.0, "SEED 5V"), ("TP3", 50.5, 74.8, "SCREEN 5V"), ("TP4", 6.0, 42.0, "3V3"), ("TP5", 36.0, 68.0, "GND")):
    P(ref, x, y); board.text(name, x, y + 2.0, 0.8)

# ---- two holes that sit on pegs of the printed seat
board.hole(4.0, 30.0); board.hole(90.2, 26.8)

# ---- copper areas. Inner layer 1 is solid ground; inner layer 2 carries the 5 V feeds in a sea of ground.
# The outer layers get their ground after the tracks
board.ground((IN1, IN2))
board.zone(IN2, "5V", [(1, 64.5), (31, 64.5), (31, 74), (37, 74), (37, 80), (33.5, 80), (33.5, 90), (1, 90)], 2)
board.zone(IN2, "5V_SCREEN", [(38.2, 74), (69.8, 74), (69.8, 41.5), (63.8, 41.5), (63.8, 36.6), (77.5, 36.6), (77.5, 90), (38.2, 90)], 2)

# ---- laid by hand before the router starts. The two sound tracks take the short way, away from the screen's fast signals,
# and every part that uses 5 V or ground gets its own hole down to the inner layers
at = board.at
board.track("GUITAR_TO_SEED", [at("C3", 2), (34.4, 40.2), (34.4, 44.0), (33.71, 44.7), (33.71, 50.0), (at("U2", 16)[0], 58.89), at("U2", 16)], 0.25)
x18, y18 = at("U2", 18)
board.track("SEED_TO_AMP", [(x18, y18), (x18, 58.0), (51.49, 58.0 - (51.49 - x18)), (51.49, at("C7", 1)[1] + 1.0), at("C7", 1)], 0.25)
x7, y7 = at("R42", 1)
board.track("Net-(C7-Pad2)", [at("C7", 2), (78.0, at("C7", 2)[1]), (x7, at("C7", 2)[1] - (x7 - 78.0)), (x7, y7)], 0.25)
board.track("Net-(D4-A2)", [at("R42", 2), (at("R7", 1)[0], 28.6), at("R7", 1)], 0.25)
board.track("Net-(D4-A2)", [(at("R7", 1)[0], 28.6), at("D4", 2)], 0.25)
print("no room for a hole:", board.drop("5V", 0.8, 0.4, 0.95, 2, skip=("C11", "R12", "U3")), board.drop("5V", 0.6, 0.3, 0.6, 1, skip=("C10", "D3", "R13")),
      board.drop("5V_SCREEN", 0.8, 0.4, 0.95, 2, skip=("U3", "R14")), board.drop("5V_SCREEN", 0.6, 0.3, 0.6, 1, skip=("C14", "C15")), board.drop("GND"))
for ref, n in (("U3", 2), ("U1", 4)):
    board.pad(ref, n).SetZoneConnection(pcbnew.ZONE_CONNECTION_FULL)

print("overlaps:", board.overlaps())
board.save()
if "place" not in sys.argv:
    board.route()
    print("extra ground holes:", board.stitch())
    board.ground((F, B))
    kinds, text = board.check()
    print(kinds)
