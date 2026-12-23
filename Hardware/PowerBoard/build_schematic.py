#!/usr/bin/env python3
"""Draws the power board's circuit diagram (PowerBoard.kicad_sch, KiCad 7 or later).

    python3 build_schematic.py          # writes the KiCad files next to this script

Checked by check_schematic.py. Once someone edits the drawing by hand in KiCad, that file is the master and this
script should not be run again."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_drawing import *

start("PowerBoard")
# Pin numbers: TI SLUSCK6C (BQ25606, RGE package) and SLVSDX7D (TPS61022)
CUSTOM["BQ25606"] = box_symbol("BQ25606",
    [(24, "VBUS", pw), (1, "VAC", ps), None, (3, "D+", io), (4, "D-", io), None, (8, "ILIM", ps), (10, "ICHG", ps), (12, "VSET", ps), None,
     (9, "~{CE}", inp), (6, "OTG", inp), (5, "STAT", out), (7, "~{PG}", out), (2, "NC", ps)],
    [(23, "PMID", ps), None, (21, "BTST", ps), (19, "SW", ps), (20, "SW", ps), None, (15, "SYS", po), (16, "SYS", ps), None,
     (13, "BAT", ps), (14, "BAT", ps), None, (22, "REGN", ps), (11, "TS", ps), (17, "GND", pw), (18, "GND", pw), (25, "PAD", pw)], 12.7)
CUSTOM["TPS61022"] = box_symbol("TPS61022", [(7, "VIN", pw), (5, "EN", inp), (6, "MODE", inp), (1, "GND", pw)],
                                [(2, "SW", ps), None, (3, "VOUT", po), (4, "FB", inp)], 7.62)
L_FP = "Inductor_SMD:L_Sunlord_MWSA0503S"
def L(ref, v, x, y, rot=90, **k): place("Device", "L", ref, v, x, y, rot, **k)
XH = "Connector_JST:JST_XH_B%dB-XH-A_1x%02d_P2.50mm_Vertical"

# ------------------------------------------------------------------ 1. USB-C
frame("1. USB-C, FOR CHARGING AND PLAYING", 5, 5, 48, 44)
place("Connector", "USB_C_Receptacle_USB2.0_16P", "J1", "TYPE-C-31-M-12", 15, 23, ref_at=(0, -9), val_at=(0, -7.8),
      fp="Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12", note="JLCPCB part C165948")
place("Device", "Polyfuse", "F1", "3A hold 1812", 35, 17, 90, fp="Fuse:Fuse_1812_4532Metric", note="Resets itself")
wire(pin("J1", "A4"), pin("F1", 1)); wire(pin("F1", 2), (43, 17)); tag("VBUS", 43, 17, "r")
wire(pin("J1", "A5"), (31, 19)); R("R1", "5.1k", 31, 23.5); wire((31, 19), pin("R1", 1)); power("GND", *pin("R1", 2))
wire(pin("J1", "B5"), (26, 20)); R("R2", "5.1k", 26, 23.5); wire((26, 20), pin("R2", 1)); power("GND", *pin("R2", 2))
place("Device", "D_Zener", "D1", "SMAJ5.0A", 40, 20.5, 270, fp="Diode_SMD:D_SMA", ref_at=(-1.4, -1), val_at=(-2.6, 1.2))
wire((40, 17), pin("D1", 1)); power("GND", *pin("D1", 2))
wire(pin("J1", "A7"), (22, 22), (22, 23), pin("J1", "B7")); wire((22, 23), (22, 30)); tag("USB_DM", 22, 30, "d")
wire(pin("J1", "A6"), (23.5, 24), (23.5, 25), pin("J1", "B6")); wire((23.5, 25), (23.5, 30)); tag("USB_DP", 23.5, 30, "d")
power("GND", *pin("J1", "A1")); wire(pin("J1", "S1"), (12, 34)); power("GND", 12, 34)
unused("J1", "A8", "B8")
text("R1, R2: ask a USB-C charger for up to 3 A.  D+ D-: tell the charger chip which kind of charger it is.", 6, 42, 1.27)

# ------------------------------------------------------------------ 2. charger
frame("2. CHARGER, AND CHOOSING USB OR BATTERY", 50, 5, 118, 56)
place("Pedal", "BQ25606", "U1", "BQ25606RGER", 82, 28, ref_at=(-4, -10), val_at=(1, -10), note="JLCPCB part C374063",
      fp="Package_DFN_QFN:Texas_RGE0024H_VQFN-24-1EP_4x4mm_P0.5mm_EP2.7x2.7mm_ThermalVias")
wire(pin("U1", 24), (55, 20)); tag("VBUS", 55, 20, "l"); wire(pin("U1", 1), (75, 21), (75, 20))
C("C1", "1uF 25V", 60, 23.5); wire((60, 20), pin("C1", 1)); power("GND", *pin("C1", 2))
wire(pin("U1", 3), (73, 23)); tag("USB_DP", 73, 23, "l"); wire(pin("U1", 4), (73, 24)); tag("USB_DM", 73, 24, "l")
R("R3", "470R 1%", 68, 31.5); wire(pin("U1", 8), (68, 26), pin("R3", 1)); power("GND", *pin("R3", 2))
R("R17", "470R 1%", 64.5, 31.5); wire((68, 26), (64.5, 26), pin("R17", 1)); power("GND", *pin("R17", 2))
R("R4", "330R 1%", 71.5, 31.5); wire(pin("U1", 10), (71.5, 27), pin("R4", 1)); power("GND", *pin("R4", 2))
unused("U1", 12, 7, 2)
wire(pin("U1", 9), (75.5, 30), (75.5, 31), pin("U1", 6)); wire((75.5, 31), (75.5, 36)); power("GND", 75.5, 36)
wire(pin("U1", 5), (74.5, 32), (74.5, 40)); tag("CHARGING", 74.5, 40, "d")
C("C2", "10uF 25V", 93, 22.5, fp=C12); wire(pin("U1", 23), (93, 20), pin("C2", 1)); power("GND", *pin("C2", 2))
L("L1", "1uH", 103, 23, fp=L_FP, note="Sunlord MWSA0503S-1R0MT, JLCPCB part C408355")
wire(pin("U1", 19), (90, 23), pin("L1", 1)); wire(pin("U1", 20), (90, 24), (90, 23))
C("C3", "47nF", 98, 20.5, 0, ref_at=(1, -0.4), val_at=(1, 0.6)); wire(pin("C3", 2), (98, 23)); wire(pin("U1", 21), (91, 22), (91, 18), (98, 18), pin("C3", 1))
wire(pin("L1", 2), (106, 23), (106, 26)); wire(pin("U1", 15), (114, 26)); wire(pin("U1", 16), (90, 27), (90, 26)); tag("SYS", 114, 26, "d")
C("C4", "22uF 25V", 108.5, 22.5, fp=C12); wire(pin("C4", 2), (108.5, 26)); power("GND", *pin("C4", 1), 180)
C("C5", "22uF 25V", 114, 22.5, fp=C12); wire(pin("C5", 2), (114, 26)); power("GND", *pin("C5", 1), 180)
wire(pin("U1", 13), (113, 29)); wire(pin("U1", 14), (90, 30), (90, 29)); tag("BAT", 113, 29, "r")
C("C6", "10uF 25V", 109, 32.5, fp=C12); wire((109, 29), pin("C6", 1)); power("GND", *pin("C6", 2))
wire(pin("U1", 22), (101, 32)); R("R5", "5.1k 1%", 101, 34.5); wire((101, 32), pin("R5", 1))
C("C7", "4.7uF 16V", 96, 34.5); wire((96, 32), pin("C7", 1)); power("GND", *pin("C7", 2))
wire(pin("U1", 11), (92, 33), (92, 39), (105, 39)); wire(pin("R5", 2), (101, 39)); tag("PACK_TEMP", 105, 39, "r")
R("R6", "30k 1%", 101, 42.5); wire((101, 39), pin("R6", 1)); power("GND", *pin("R6", 2))
wire(pin("U1", 17), (89, 34)); wire(pin("U1", 18), (89, 35), (89, 34)); wire(pin("U1", 25), (89, 36), (89, 35)); wire((89, 36), (89, 38)); power("GND", 89, 38)
text("R3, R17: take at most 2 A from an unknown charger.  R4: charges at 2 A.  VSET left open: stops at 4.2 V.\\n"
     "R5, R6: no charging if the pack is too hot, too cold, or has no temperature sensor.", 52, 53, 1.27)

# ------------------------------------------------------------------ 3. battery
frame("3. BATTERY PACK (one cell voltage, 3.7 V)", 120, 5, 160.4, 34)
place("Connector_Generic", "Conn_01x02", "J2", "BATTERY  JST B2P-VH", 126, 18, 180, ref_at=(0, -2.8), val_at=(2, -4), fp="Connector_JST:JST_VH_B2P-VH_1x02_P3.96mm_Vertical",
      note="1 battery +, 2 battery -. A bigger plug than any other")
place("Device", "Fuse", "F2", "5A 1206", 133, 18, 90, fp="Fuse:Fuse_1206_3216Metric")
wire(pin("J2", 1), pin("F2", 1)); wire(pin("J2", 2), (130, 17)); power("GND", 130, 17, 90)
place("Connector_Generic", "Conn_01x02", "J6", "TEMPERATURE SENSOR", 126, 27, 180, ref_at=(0, -2.6), val_at=(2, 2), fp=XH % (2, 2),
      note="JST B2B-XH-A. A 10k NTC (103AT type) taped to the pack, either way round")
wire(pin("J6", 1), (130, 27)); tag("PACK_TEMP", 130, 27, "r"); wire(pin("J6", 2), (130, 26)); power("GND", 130, 26, 90)
place("Transistor_FET", "AO3401A", "Q1", "AO3401A", 142, 19, 90, fp="Package_TO_SOT_SMD:SOT-23", ref_at=(0, -3.2), val_at=(0, -4.4), note="Blocks a battery wired backwards")
wire(pin("F2", 2), pin("Q1", "3")); wire(pin("Q1", "2"), (152, 18)); tag("BAT", 152, 18, "r")
R("R7", "10k", 142, 24.5); wire(pin("Q1", "1"), pin("R7", 1)); power("GND", *pin("R7", 2))

# ------------------------------------------------------------------ 4. boost
frame("4. STEADY 5 V FOR THE PEDAL", 5, 58, 118, 90)
tag("SYS", 9, 68, "l"); C("C8", "10uF 25V", 14, 71.5, fp=C12); wire((9, 68), (42, 68)); wire((14, 68), pin("C8", 1)); power("GND", *pin("C8", 2))
C("C9", "10uF 25V", 20, 71.5, fp=C12); wire((20, 68), pin("C9", 1)); power("GND", *pin("C9", 2))
place("Pedal", "TPS61022", "U2", "TPS61022RWUR", 46, 70, ref_at=(-2, 3), val_at=(2.6, 3), note="JLCPCB part C915088", fp="Package_DFN_QFN:Texas_RWU0007A_VQFN-7_2x2mm_P0.5mm")
wire((42, 68), pin("U2", 7)); wire(pin("U2", 6), (40, 70), (40, 68)); wire(pin("U2", 1), (41, 71), (41, 73)); power("GND", 41, 73)
L("L2", "1uH", 40, 64, fp=L_FP, note="Sunlord MWSA0503S-1R0MT, JLCPCB part C408355")
wire((30, 68), (30, 64), pin("L2", 1)); wire(pin("L2", 2), (50, 64), pin("U2", 2))
place("Connector_Generic", "Conn_01x02", "J3", "ON/OFF TOGGLE", 18, 80, 180, ref_at=(0, -2.6), val_at=(0, 2), fp=XH % (2, 2),
      note="JST B2B-XH-A. Only carries a signal, so thin wire is fine")
wire(pin("J3", 2), (24, 79), (24, 68)); R("R8", "1k", 30, 80, 90); wire(pin("J3", 1), pin("R8", 1))
wire(pin("R8", 2), (33, 80))
wire((25.5, 80), (25.5, 77)); R("R14", "15k 1%", 28, 77, 90); wire((25.5, 77), pin("R14", 1)); wire(pin("R14", 2), (33, 77), (33, 69), pin("U2", 5))
R("R15", "10k 1%", 37, 80.5); wire((33, 77), (37, 77), pin("R15", 1)); power("GND", *pin("R15", 2))
R("R9", "100k 1%", 33, 82.5); wire((33, 80), pin("R9", 1)); R("R10", "100k 1%", 33, 86.5); wire(pin("R9", 2), pin("R10", 1)); power("GND", *pin("R10", 2))
wire((33, 84.5), (37, 84.5)); tag("BATT_LEVEL", 37, 84.5, "r")
wire(pin("U2", 3), (80 - 3.5, 70)); wire(pin("U2", 4), (51, 71), (51, 76), (60, 76))
R("R11", "30k 1%", 55, 73.5); wire((55, 70), pin("R11", 1)); wire(pin("R11", 2), (55, 76))
R("R12", "3.9k 1%", 55, 79); wire((55, 76), pin("R12", 1)); power("GND", *pin("R12", 2))
C("C10", "not fitted", 60, 73.5, note="Only if the 5 V turns out to need it"); wire((60, 70), pin("C10", 1)); wire(pin("C10", 2), (60, 76))
for i in range(3):
    c = f"C{11 + i}"; C(c, "22uF 25V", 66 + 5 * i, 75.5, fp=C12); wire((66 + 5 * i, 70), pin(c, 1)); power("GND", *pin(c, 2))
place("Device", "FerriteBead", "FB1", "600R 3A", 80, 70, 90, fp="Inductor_SMD:L_1206_3216Metric", ref_at=(0, -1.8), val_at=(0, 1.8))
wire((76.5, 70), pin("FB1", 1)); wire(pin("FB1", 2), (93, 70))
# A gentle start: fills the main board's big capacitors over about 13 ms, so the pack never sees a surge
place("Pedal", "TPS22918", "U3", "TPS22918DBV", 97, 71, ref_at=(-2, -2.9), val_at=(2, -2.9), fp="Package_TO_SOT_SMD:SOT-23-6")
wire(pin("U3", 3), (91, 71), (91, 70)); wire(pin("U3", 4), (93, 74)); C("C15", "4.7nF 50V", 93, 75.5, val_at=(1, 1.2)); power("GND", *pin("C15", 2))
wire(pin("U3", 2), (101, 75)); power("GND", 101, 75)
R("R16", "100R", 102.5, 71, 90, ref_at=(0, 0.9), val_at=(0.6, 1.7)); wire(pin("U3", 6), (104, 70), (104, 71), (104, 73)); tag("5V_OUT", 104, 70, "u")
C("C14", "22uF 25V", 87, 75.5, fp=C12); wire((87, 70), pin("C14", 1)); power("GND", *pin("C14", 2))
place("Connector_Generic", "Conn_01x05", "J4", "TO MAIN BOARD", 110, 72, ref_at=(0, -3.2), val_at=(0, 3.4), fp=XH % (5, 5),
      note="JST B5B-XH-A. GND, 5V, battery level, 5V, GND: the same either way round")
wire((104, 71), pin("J4", 2)); wire((104, 73), pin("J4", 4)); wire(pin("J4", 3), (105.5, 72), (105.5, 78)); tag("BATT_LEVEL", 105.5, 78, "d")
wire(pin("J4", 1), (106.5, 70)); power("GND", 106.5, 70, 270); wire(pin("J4", 5), (107, 74), (107, 76)); power("GND", 107, 76)
text("R11, R12 set 5.2 V, to allow for small losses on the way.  With the toggle off the booster cuts the pedal off, but the pack still charges.\n"
     "R14, R15 make the booster wait for 3 V, so that a flat battery and a power bank can start the pedal.", 44, 88.5, 1.27)

# ------------------------------------------------------------------ 5, 6
frame("5. CHARGE LIGHT", 120, 36, 160.4, 56)
tag("SYS", 128, 45, "l"); R("R13", "470R", 133, 45, 90); wire((128, 45), pin("R13", 1))
place("Connector_Generic", "Conn_01x02", "J5", "CHARGE LED", 142, 45, ref_at=(0, -1.6), val_at=(0, 2.8), fp=XH % (2, 2), note="JST B2B-XH-A, pin 1 is +")
wire(pin("R13", 2), pin("J5", 1)); wire(pin("J5", 2), (138, 46), (138, 48)); tag("CHARGING", 138, 48, "d")
text("On: charging.  Off: full, or no charger.\\nFlashing: a fault, such as a hot pack.", 144, 54, 1.27)
frame("6. TEST POINTS", 120, 58, 160.4, 74)
for i, net in enumerate(("VBUS", "SYS", "BAT", "5V_OUT", "GND")):
    x = 125 + 7 * i
    place("Connector", "TestPoint", f"TP{i + 1}", net, x, 64, ref_at=(0, -2.6), val_at=(0, -1.6), hide_value=True,
          fp="TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm", in_bom=False)
    power("GND", x, 64) if net == "GND" else tag(net, x, 64, "d")
for i, (net, x) in enumerate((("VBUS", 7), ("GND", 14), ("BAT", 21))):  # tells KiCad's checker where power comes from
    place("power", "PWR_FLAG", f"#FLG{i + 1}", "PWR_FLAG", x, 98, val_at=(0, -1.8), ref_at=(0, 0), in_bom=False)
    power("GND", x, 98) if net == "GND" else tag(net, x, 98, "d")

finish(HERE, "Multi Borker 5000: power board, rechargeable")
