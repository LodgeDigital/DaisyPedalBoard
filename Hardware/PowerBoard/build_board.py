#!/usr/bin/env python3
"""Lays out the power board (PowerBoard.kicad_pcb): 50 x 47 mm, four copper layers, parts on top.

    python3 build_board.py

Every track is laid by hand here: the router got stuck on this board. The board's corner (0, 0) is x 37, y 2 in the case drawing (Enclosure/cad/build_back_panel.py), so the
USB socket's centre is at case x 60. Heavy currents run in wide areas, with the fast loops round each coil kept short as TI's datasheets
ask. Once someone edits the board by hand in KiCad, that file is the master:
don't run this again."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_board import *

W, H = 50, 47
CHG_SW, BOOST_SW, BOOST_OUT, PMID = "Net-(C3-Pad2)", "Net-(U2-SW)", "Net-(U2-VOUT)", "Net-(U1-PMID)"
USB_IN, SW_IN, FUSED, PACK = "Net-(F1-Pad1)", "Net-(U3-ON)", "Net-(Q1-D)", "Net-(J2-Pin_1)"
BTST, REGN = "Net-(U1-BTST)", "Net-(U1-REGN)"
HEAVY = ["VBUS", "SYS", "BAT", "5V_OUT", CHG_SW, BOOST_SW, BOOST_OUT, PMID, USB_IN, SW_IN, FUSED, PACK]

board = Board(HERE, "PowerBoard", {
    "Default": (0.2, 0.16, 0.6, 0.3, []),
    "Heavy": (0.3, 0.16, 0.6, 0.3, HEAVY),
})
P = board.place
board.outline(W, H)

# ---- USB in: the socket's mouth is level with the board's back edge
P("J1", 23, 3.68, 180); P("F1", 15.5, 11.5, 180); P("D1", 8.0, 11.5, 180)
P("R1", 26.9, 11.5); P("R2", 21.0, 12.6, -90)
# ---- charger: U1 with its coil and capacitors
charger = P("U1", 17, 23)
for q in charger.Pads():  # KiCad draws the heat holes under the chip at 0.2 mm; JLCPCB charges about $10 more for any hole below 0.3
    if 0 < q.GetDrillSize().x < mm(0.3):
        q.SetDrillSize(pcbnew.VECTOR2I(mm(0.3), mm(0.3)))
P("C1", 12.2, 18.5, 90); P("C2", 14.9, 17.4, 90); P("C3", 18.6, 18.7); P("C7", 17.9, 16.0)
P("L1", 24.0, 19.0); P("C4", 24.0, 25.4, 90); P("C5", 26.6, 25.4, 90); P("C6", 21.3, 27.6, -90)
P("R3", 14.0, 27.6, 180); P("R17", 10.3, 27.6, 180); P("R4", 14.0, 29.8, 180); P("R6", 17.2, 29.3, -90); P("R5", 14.0, 32.0)
P("R13", 31.5, 11.5)
# ---- battery in
P("J2", 9.5, 42.6, 180); P("F2", 12.5, 36.0); P("Q1", 18.5, 34.0, -90); P("R7", 22.6, 31.9)
# ---- the 5 V boost: U2 with its coil and capacitors
P("L2", 32.38, 21.4); P("U2", 39.5, 22.0); P("C8", 43.4, 20.4); P("C9", 43.4, 17.9)
P("C12", 38.75, 25.6); P("C13", 38.75, 28.0)
P("C11", 36.83, 22.0, 90)  # stands right beside U2 with the coil's track running under it: the shortest loop from VOUT back to GND
P("R12", 43.0, 24.7, 180); P("R11", 43.0, 26.8); P("C10", 43.0, 28.9)
P("R15", 47.6, 24.0, 90); P("R14", 47.6, 28.0, 90)
# ---- the gentle start, and out to the main board
P("FB1", 33.2, 29.0, 180); P("C14", 28.8, 31.0, -90); P("U3", 33.3, 34.2); P("R16", 38.5, 34.2); P("C15", 38.5, 36.4)
P("R9", 43.6, 33.4, 180); P("R10", 43.6, 36.0, 180); P("R8", 47.6, 33.8, 90)
# ---- plugs
P("J6", 15.6, 42.9); P("J4", 28.4, 42.9); P("J3", 44.4, 42.9); P("J5", 4.0, 4.0)
for name, x, y in (("BATTERY", 7.5, 36.3), ("TEMP", 16.85, 39.4), ("MAIN BOARD", 32.6, 39.5), ("ON/OFF", 45.6, 39.4), ("LIGHT", 5.25, 8.6)):
    board.text(name, x, y, 0.9)
board.text("+", 13.0, 38.6, 1.2);
for ref, x, y, name in (("TP1", 5.5, 17.0, "USB"), ("TP2", 31.5, 15.0, "SYS"), ("TP3", 9.6, 32.0, "BAT"), ("TP4", 29.0, 37.0, "5V"), ("TP5", 34.0, 37.5, "GND")):
    P(ref, x, y); board.text(name, *((x - 2.9, y) if name != "GND" else (x + 3.2, y + 1.0)), 0.8)
# ---- screws: two brackets on the back panel, two posts at the front
for x, y in ((13.8, 5), (38, 5), (4.2, 26.5), (23.6, 37.0)):
    board.hole(x, y)

# ---- heavy currents on the top layer
def area(name, *pts, layer=F, priority=5, gap=0.16):
    board.zone(layer, name, pts, priority, gap, solid=True)
area(USB_IN, (16.7, 9.6), (19.9, 9.2), (19.9, 7.0), (21.0, 7.0), (21.0, 9.4), (19.5, 11.0), (19.5, 13.4), (16.7, 13.4))
area("VBUS", (8.7, 10.3), (14.2, 9.6), (14.2, 13.4), (11.3, 13.6), (11.3, 18.7), (13.4, 18.7), (13.4, 20.0), (14.4, 20.4), (15.95, 20.4), (15.95, 21.3),
     (15.4, 21.9), (10.4, 21.9), (8.7, 17.5))
area(CHG_SW, (17.62, 21.35), (17.62, 19.65), (18.9, 19.5), (18.9, 17.9), (22.9, 17.7), (22.9, 20.3), (20.3, 20.9), (18.4, 21.0), (18.4, 21.35), priority=6)
area("SYS", (18.5, 22.62), (20.4, 22.62), (22.0, 21.0), (25.0, 20.9), (25.0, 17.7), (27.0, 17.7), (29.0, 16.3), (44.0, 16.3), (44.0, 16.9), (42.6, 17.0), (42.6, 21.35), (41.2, 21.95),
     (40.2, 21.95), (40.2, 21.0), (40.9, 20.0), (40.9, 18.4), (32.5, 18.4), (32.5, 22.6), (28.0, 24.8), (22.8, 24.8), (22.4, 23.4), (18.5, 23.4))
area("BAT", (18.5, 23.6), (22.0, 23.6), (22.2, 25.4), (22.2, 26.8), (20.2, 26.8), (20.2, 31.0), (18.4, 33.5), (16.8, 33.5), (16.8, 32.4), (18.5, 30.9))
area(FUSED, (13.2, 35.1), (17.6, 34.4), (19.3, 34.4), (19.3, 35.7), (15.0, 36.9), (13.2, 36.9))
area(PACK, (10.4, 35.1), (11.8, 35.1), (11.8, 38.0), (10.9, 41.5), (10.9, 44.0), (8.1, 44.0), (8.1, 41.2), (10.4, 38.0))
area(BOOST_SW, (33.5, 20.1), (35.3, 20.1), (35.7, 21.4), (37.8, 21.4), (38.1, 21.86), (39.7, 21.88), (39.7, 22.12), (38.1, 22.14), (37.8, 22.6), (35.7, 22.6), (35.3, 22.8), (33.5, 22.8), priority=7)
area(BOOST_OUT, (38.3, 22.4), (39.4, 22.4), (39.4, 23.2), (38.2, 24.1), (38.0, 24.5), (38.0, 29.1), (36.8, 30.4), (33.9, 30.4), (33.9, 28.0), (36.4, 27.0), (35.9, 24.2), (35.9, 22.95), (38.1, 22.85))
area(SW_IN, (27.8, 28.8), (32.3, 27.9), (32.3, 30.0), (32.9, 32.9), (32.9, 33.5), (31.5, 33.5), (29.9, 30.2), (27.8, 30.2))
area("5V_OUT", (33.8, 32.9), (35.2, 32.9), (36.6, 31.8), (41.5, 31.8), (41.5, 32.4), (37.0, 32.6), (35.2, 33.55), (33.8, 33.55))
# ---- the same currents again on inner layer 2, and solid ground on inner layer 1
board.ground((IN1, IN2))
board.zone(IN2, "BAT", [(16, 23.6), (22.6, 23.6), (22.6, 34), (8, 34), (8, 30.6), (16, 30.6)], 3, solid=True)
board.zone(IN2, "5V_OUT", [(27.2, 31.2), (42, 31.2), (42, 39), (40, 46), (29.9, 46), (29.9, 40), (27.2, 40)], 3)
board.zone(IN2, "SYS", [(24.5, 14), (46, 14), (46, 22), (41, 22), (37, 19), (33, 19), (33, 22.8), (28.5, 25.2), (22.8, 25.2), (22.8, 22), (24.5, 22)], 3, solid=True)

at = board.at
# the USB socket's two pairs of power pads, joined underneath
for x in (20.55, 25.45):
    for y in (9.35, 10.15):
        board.via(USB_IN, x if x < 23 else 25.45, y if x < 23 else y - 0.1, 0.6, 0.3)
    board.track(USB_IN, [(x, 7.72), (x, 10.1)], 0.5)
board.track(USB_IN, [(20.55, 9.7), (25.45, 9.7)], 1.6, B)
# the charger's input capacitor and its two short control loops
board.track(PMID, [at("U1", 23), (16.25, 20.5), (15.9, 20.1)], 0.22); board.track(PMID, [(15.9, 20.1), (15.3, 19.6), (15.2, 18.9)], 0.4)
board.track(BTST, [at("U1", 21), (17.25, 19.3), at("C3", 1)], 0.2)
board.track(REGN, [at("U1", 22), (16.75, 17.0), at("C7", 1)], 0.2)
# the charger's data lines from the USB socket, side by side underneath
board.track("USB_DP", [(23.25, 7.72), (23.25, 6.7), (22.25, 6.7), (22.25, 11.0), (22.75, 11.5)], 0.2); board.via("USB_DP", 22.75, 11.5)
board.track("USB_DM", [(22.75, 7.72), (22.75, 8.75), (23.75, 8.75)], 0.2); board.track("USB_DM", [(23.75, 7.72), (23.75, 11.5)], 0.2); board.via("USB_DM", 23.75, 11.5)
board.track("USB_DP", [(22.75, 11.5), (18.6, 11.5), (17.9, 12.2), (17.9, 17.9), (13.3, 22.5)], 0.2, B); board.via("USB_DP", 13.3, 22.5)
board.track("USB_DM", [(23.75, 11.5), (23.05, 12.2), (19.2, 12.2), (18.6, 12.8), (18.6, 18.2), (14.0, 22.8), (14.0, 23.3)], 0.2, B); board.via("USB_DM", 14.0, 23.3)
board.track("USB_DP", [(13.3, 22.5), (14.4, 22.65), at("U1", 3)], 0.2); board.track("USB_DM", [(14.0, 23.3), at("U1", 4)], 0.2)
# the charge light
board.track("CHARGING", [at("U1", 5), (14.5, 23.75), (14.1, 24.15), (13.2, 24.15)], 0.2); board.via("CHARGING", 13.2, 24.15)
board.track("CHARGING", [(13.2, 24.15), (10.6, 21.55), (10.6, 8.1), at("J5", 2)], 0.2, B)
LIGHT = "Net-(J5-Pin_1)"
board.track(LIGHT, [at("R13", 2), (34.0, 11.5)], 0.25); board.via(LIGHT, 34.0, 11.5)
board.track(LIGHT, [(34.0, 11.5), (34.0, 1.9), (33.1, 1.0), (4.9, 1.0), (4.0, 1.9), at("J5", 1)], 0.25, B)
# the temperature sensor and its supply; the supply is the one thin track on inner layer 2
board.track(REGN, [at("C7", 1), (16.6, 14.6)], 0.2); board.via(REGN, 16.6, 14.6)
board.track(REGN, [(16.6, 14.6), (16.6, 16.2), (11.3, 21.5), (11.3, 30.9)], 0.2, IN2); board.via(REGN, 11.3, 30.9)
board.track(REGN, [(11.3, 30.9), (12.4, 32.0), at("R5", 1)], 0.2)
board.track("PACK_TEMP", [at("R5", 2), (15.4, 33.0)], 0.2); board.via("PACK_TEMP", 15.4, 33.0)
board.track("PACK_TEMP", [(15.4, 33.0), (15.6, 33.2), at("J6", 1)], 0.2, B)
# where the boost measures its own output: between two capacitors
board.track(BOOST_OUT, [(37.6, 26.8), at("R11", 1), at("C10", 1)], 0.2)
# everything else that's thin
def thin(name, *pts, layer=F, width=0.2):
    board.track(name, [at(*q) if isinstance(q[0], str) else q for q in pts], width, layer)
thin("VBUS", ("TP1", 1), (9.5, 17.0), width=0.4)
thin("Net-(J1-CC1)", ("J1", "A5"), (24.25, 9.8), (25.8, 11.35)); thin("Net-(J1-CC2)", ("J1", "B5"), (21.25, 11.4), ("R2", 1))
thin("SYS", ("R13", 1), (30.59, 14.1), ("TP2", 1), width=0.3)
board.via("SYS", 45.4, 15.0); thin("SYS", (45.4, 15.0), (49.0, 18.6), (49.0, 40.8), ("J3", 2), layer=B)
thin("Net-(U2-EN)", ("U2", 5), (40.9, 22.25), (41.0, 22.35), (45.0, 22.35), ("R15", 1), ("R14", 2))
thin("Net-(U2-FB)", ("U2", 4), (41.96, 22.75), ("R12", 1), ("R11", 2), ("C10", 2))
TOGGLE = "Net-(J3-Pin_1)"
thin(TOGGLE, ("J3", 1), (47.6, 39.7), ("R8", 1)); thin(TOGGLE, ("R8", 1), (48.65, 33.7), (48.65, 29.95), ("R14", 1))
thin("Net-(R8-Pad2)", ("R8", 2), (47.1, 33.4), ("R9", 1))
thin("BATT_LEVEL", ("R9", 2), (42.69, 34.2), ("R10", 1), (44.51, 37.0), (40.4, 41.1), (35.2, 41.1), ("J4", 3))
thin("Net-(U3-CT)", ("U3", 4), (36.3, 35.15), ("C15", 1)); thin("Net-(U3-QOD)", ("U3", 5), ("R16", 1))
thin(SW_IN, (30.3, 30.0), (30.3, 34.3), (31.15, 35.15), ("U3", 3))
thin("Net-(Q1-G)", ("Q1", 1), (20.53, 33.06), ("R7", 1))
thin("Net-(U1-ILIM)", ("U1", 8), (16.25, 26.26), ("R3", 1)); thin("Net-(U1-ILIM)", (16.25, 26.2), (11.6, 26.2), (11.21, 26.6), ("R17", 1))
thin("Net-(U1-ICHG)", ("U1", 10), (17.25, 26.2), (15.9, 27.55), (15.9, 28.8), ("R4", 1))
thin("PACK_TEMP", ("U1", 11), (17.75, 27.85), ("R6", 1), (16.9, 28.39), (16.15, 29.14), (16.15, 30.77), ("R5", 2))
# ground straight down beside the chips' ground pins
board.track("GND", [at("U1", 18), (19.9, 21.75)], 0.25); board.track("GND", [at("U1", 17), at("U1", 18)], 0.25); board.track("GND", [at("U1", 17), (17.8, 22.25)], 0.25); board.track("GND", [at("U1", 18), (17.8, 21.75)], 0.25); board.via("GND", 20.1, 21.75, 0.5, 0.3)
board.track("GND", [at("U1", 6), (16.3, 24.25)], 0.25); board.track("GND", [at("U1", 9), (16.75, 23.7)], 0.25)
board.track("GND", [(38.6, 21.42), (38.2, 21.0), at("C11", 2)], 0.5)
for x in (36.3, 37.4):  # none under C11, where the coil's track runs
    board.via("GND", x, 19.45); board.track("GND", [(x, 19.45), (x, 20.4)], 0.6)
for x in (38.9, 39.6):
    board.via("GND", x, 20.75, 0.5, 0.3); board.track("GND", [(x, 20.75), (x, 21.45)], 0.35)
left = []
BIG = {"C4", "C5", "C6", "C8", "C9", "C12", "C13", "C14", "C2", "D1"}
every = {r for r in net.parts}
left += board.drop("GND", 0.6, 0.3, 0.6, 3, 0.2, skip=every - BIG)
left += board.drop("GND", 0.6, 0.3, 0.5, 1, 0.2, skip=BIG | {"U1", "U2", "J1", "C11"})
left += board.drop("GND", 0.6, 0.3, 0.5, 1, 0.2, skip=every - {"J1"})
left += board.drop("BAT", 0.6, 0.3, 0.6, 3, 0.2, skip=every - {"C6", "Q1"})
left += board.drop("SYS", 0.6, 0.3, 0.6, 3, 0.2, skip=every - {"C4", "C5", "C8", "C9", "L1", "L2"})
left += board.drop("5V_OUT", 0.6, 0.3, 0.5, 3, 0.2, skip=every - {"U3"})
left += board.drop("5V_OUT", 0.6, 0.3, 0.4, 1, 0.2, skip=every - {"R16"})
print("no room for a hole:", left)
for f in board.b.GetFootprints():
    if f.GetReference() in ("U1", "U2", "U3"):
        for q in f.Pads():
            if q.GetNetname() == "GND":
                q.SetZoneConnection(pcbnew.ZONE_CONNECTION_FULL)

print("overlaps:", board.overlaps())
print("extra ground holes:", board.stitch(4.0))
board.ground((F, B))
board.save()
print(board.check()[0])
