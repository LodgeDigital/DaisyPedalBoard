#!/usr/bin/env python3
"""Draws the main board's circuit diagram (MainBoard.kicad_sch, KiCad 7 or later).

    python3 build_schematic.py          # writes the KiCad files next to this script

The connections are checked by check_schematic.py. Once someone edits the drawing by hand in KiCad, that file is
the master and this script should not be run again."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_drawing import *

start("MainBoard")
SEED_LEFT = [(i + 1, f"D{i}", io) for i in range(15)] + [
    (16, "AUDIO IN L", inp), (17, "AUDIO IN R", inp), (18, "AUDIO OUT L", out), (19, "AUDIO OUT R", out), (20, "AGND", pw)]
SEED_RIGHT = [(40, "DGND", pw), (39, "VIN", pw), (38, "3V3 D", po), (37, "D30", io), (36, "D29", io)] + [
    (35 - i, f"D{28 - i}", io) for i in range(14)] + [(21, "3V3 A", po)]
SCREEN = {1: "GND", 2: "GND", 3: "5V", 4: "5V", 5: "LT CS", 6: "LT MISO", 7: "LT MOSI", 8: "LT SCLK", 9: "WAIT", 10: "INT",
          11: "LT RESET", 12: "NC", 13: "GND", 14: "BACKLIGHT", 31: "SSD CS", 32: "SSD RESET", 33: "SSD SDO", 34: "SSD SDI",
          35: "SSD SCLK", 36: "SSD DC", 37: "TOUCH RESET", 38: "TOUCH SDA", 39: "TOUCH SCL", 40: "TOUCH INT"}
SCREEN.update({n: f"DB{n - 15}" for n in range(15, 31)})
def screen_side(first):
    """Odd or even pins from the top down, with a gap after each pin that is used so that its resistor has room."""
    rows = []
    for n in range(first, 41, 2):
        rows.append((n, SCREEN[n], ps))
        if not 15 <= n <= 30:
            rows.append(None)
    return rows[:-1]

CUSTOM.update({
    "SEED3": box_symbol("SEED3", SEED_LEFT, SEED_RIGHT, 15.24),
    "SCREEN_40": box_symbol("SCREEN_40", screen_side(1), screen_side(2), 12.7, "J"),
})

# ------------------------------------------------------------------ 1. guitar in
frame("1. GUITAR IN", 5, 5, 63, 32)
# All three jacks are the stereo type, because the board maker can fit that one. The guitar and the amp use a mono plug, so the ring joins ground there
place("Connector_Audio", "AudioJack3_Switch", "J1", "GUITAR IN  Neutrik NMJ6HCD2", 8, 14, ref_at=(0, -4.2), val_at=(3.5, -3.2),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal")
wire(pin("J1", "R"), (12, 14), (12, 12)); wire(pin("J1", "S"), (12, 12)); power("GND", 12, 14, 90)
wire(pin("J1", "TN"), (12, 17), (12, 19)); power("GND", 12, 19)
unused("J1", "SN", "RN")
R("R1", "1k", 17.5, 16, 90)
wire(pin("J1", "T"), pin("R1", 1))
wire(pin("R1", 2), (28.5, 16))
C("C1", "100pF", 21, 19.5); wire((21, 16), pin("C1", 1)); power("GND", *pin("C1", 2))
R("R2", "2.2M", 26, 19.5); wire((26, 16), pin("R2", 1)); power("GND", *pin("R2", 2))
C("C2", "22nF C0G", 30, 16, 90, fp=C12)
wire(pin("C2", 2), (45, 16))
R("R3", "2.2M", 34, 19.5); wire((34, 16), pin("R3", 1)); wire(pin("R3", 2), (34, 23)); tag("VBIAS", 34, 23, "d")
place("Diode", "BAT54S", "D1", "BAV199", 40, 18, 180, fp="Package_TO_SOT_SMD:SOT-23", ref_at=(-2.2, 1.4), val_at=(0.6, 1.6),
      note="BAV199, not BAT54S: same pins, but it leaks far less, which matters at 1 Mohm")
wire(pin("D1", 1), (43, 20)); power("GND", 43, 20)
wire(pin("D1", 2), (37, 23)); tag("AUDIO_3V3", 37, 23, "d")
OPA = dict(fp="Package_SO:SOIC-8_3.9x4.9mm_P1.27mm")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 49, 17, unit=1, ref_at=(0, -3), val_at=(3, 3), **OPA)
wire((45, 16), pin("U1", 3))
wire(pin("U1", 1), (52, 22), (45, 22), (45, 18), pin("U1", 2))
C("C3", "10uF", 55, 17, 90, fp=C12); wire(pin("U1", 1), pin("C3", 1)); wire(pin("C3", 2), (58, 17)); tag("GUITAR_TO_SEED", 58, 17, "d")

# ------------------------------------------------------------------ 2. clean supply for the op-amp
frame("2. CLEAN SUPPLY AND MID-POINT FOR THE GUITAR INPUT", 66, 5, 114, 32)
tag("3V3", 70, 13, "l"); R("R4", "10R", 73.5, 13, 90); wire((70, 13), pin("R4", 1)); wire(pin("R4", 2), (101, 13))
CP_X = 78
C("C4", "10uF", CP_X, 16.5, fp=C12); wire((CP_X, 13), pin("C4", 1)); power("GND", *pin("C4", 2))
C("C5", "100nF", 83, 16.5); wire((83, 13), pin("C5", 1)); power("GND", *pin("C5", 2))
R("R5", "10k", 88, 16.5); wire((88, 13), pin("R5", 1)); wire(pin("R5", 2), (88, 21))
R("R6", "10k", 88, 23.5); wire((88, 21), pin("R6", 1)); power("GND", *pin("R6", 2))
C("C6", "10uF", 93, 23.5, fp=C12); wire((88, 21), (95, 21)); wire((93, 21), pin("C6", 1)); power("GND", *pin("C6", 2))
tag("VBIAS", 95, 21, "r")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 102, 17, unit=3, ref_at=(1.5, -0.5), val_at=(4, 0.7), **OPA)
wire((101, 13), pin("U1", 8)); power("GND", *pin("U1", 4)); tag("AUDIO_3V3", 101, 13, "r")
place("Amplifier_Operational", "MCP6022", "U1", "MCP6022-I/SN", 107, 25, unit=2, ref_at=(0, -2.6), val_at=(1, 4.4), hide_value=True, **OPA)
wire(pin("U1", 7), (110, 28), (104, 28), pin("U1", 6)); wire(pin("U1", 5), (103, 24)); tag("VBIAS", 103, 24, "l")
text("Spare half, parked", 104, 31, 1.27)

# ------------------------------------------------------------------ 3. to the amp
frame("3. OUT TO THE AMP", 5, 34, 62, 50)
place("Connector_Audio", "AudioJack3_Switch", "J2", "TO AMP  Neutrik NMJ6HCD2", 56, 45, 180, ref_at=(0, -5), val_at=(-2, -6.2),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal")
tag("SEED_TO_AMP", 13, 43, "l"); C("C7", "10uF", 18, 43, 90, fp=C12); wire((13, 43), pin("C7", 1))
# D4 stops anything plugged in by mistake (or static) at about 7 to 10 V either way; R7 and R42 on each side of it keep the current small
R("R42", "100R", 25, 43, 90); wire(pin("C7", 2), pin("R42", 1))
place("Device", "D_TVS", "D4", "PESD5V0S1BA", 30, 46.5, 90, fp="Diode_SMD:D_SOD-323", ref_at=(1.2, -0.6), val_at=(3.6, 0.8))
wire((30, 43), pin("D4", 2)); power("GND", *pin("D4", 1))
R("R7", "470R", 35.5, 43, 90); wire(pin("R42", 2), pin("R7", 1)); wire(pin("R7", 2), pin("J2", "T"))
C("C8", "4.7nF 50V", 40, 46); wire((40, 43), pin("C8", 1)); power("GND", *pin("C8", 2))
R("R8", "100k", 46, 46); wire((46, 43), pin("R8", 1)); power("GND", *pin("R8", 2))
wire(pin("J2", "R"), (52, 45), (52, 47)); wire(pin("J2", "S"), (52, 47)); power("GND", 52, 47)
unused("J2", "SN", "RN", "TN")

# ------------------------------------------------------------------ 4. foot pedal
frame("4. FOOT PEDAL (EXPRESSION)", 5, 52, 62, 70)
place("Connector_Audio", "AudioJack3_Switch", "J3", "FOOT PEDAL  Neutrik NMJ6HCD2", 56, 62, 180, ref_at=(0, -4.2), val_at=(-2, -5.4),
      fp="Connector_Audio:Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal")
R("R9", "1k", 46, 62, 90); wire(pin("R9", 2), pin("J3", "R")); wire(pin("R9", 1), (42, 62)); tag("3V3", 42, 62, "l")
R("R10", "1k", 32, 60, 90); wire(pin("R10", 2), pin("J3", "T")); wire(pin("R10", 1), (13, 60)); tag("FOOT_PEDAL", 13, 60, "l")
R("R11", "100k", 27, 64); wire((27, 60), pin("R11", 1)); power("GND", *pin("R11", 2))
C("C9", "100nF", 21, 64); wire((21, 60), pin("C9", 1)); power("GND", *pin("C9", 2))
place("Diode", "BAT54S", "D2", "BAT54S", 16, 62, 180, fp="Package_TO_SOT_SMD:SOT-23", ref_at=(-0.6, 1.4), val_at=(0, 2.6))
wire(pin("D2", 1), (19, 64)); power("GND", 19, 64); wire(pin("D2", 2), (13, 64)); tag("3V3", 13, 64, "d")
wire(pin("J3", "S"), (52, 64), (52, 66)); power("GND", 52, 66)
unused("J3", "SN", "RN", "TN")

# ------------------------------------------------------------------ 5. Seed
frame("5. DAISY SEED 3 (in two 20-way sockets)", 66, 34, 114, 70)
place("Pedal", "SEED3", "U2", "Daisy Seed 3", 90, 51, ref_at=(0, -12.6), val_at=(0, 11.6), fp="Pedal:Daisy_Seed_sockets_2x20",
      note="Two 1x20 2.54 mm sockets, rows 15.24 mm apart. USB-C end is at pins 1 and 40")
SEED_NETS = {1: "SW_NEXT", 2: "SSD_SDI", 3: "TOUCH_RESET", 4: "TOUCH_INT", 5: "SCREEN_ON", 6: "LT_RESET", 7: "SSD_CS", 8: "LT_CS",
             9: "LT_SCLK", 10: "LT_MISO", 11: "LT_MOSI", 12: "TOUCH_SCL", 13: "TOUCH_SDA", 14: "SSD_RESET", 15: "BACKLIGHT",
             16: "GUITAR_TO_SEED", 18: "SEED_TO_AMP",
             22: "SW5", 23: "SW4", 24: "SW3", 25: "SW2", 26: "SW1", 27: "SSD_SCLK", 28: "FOOT_PEDAL", 29: "BATTERY", 30: "SW_BACK",
             31: "LED5", 32: "LED4", 33: "LED3", 34: "LED2", 35: "LED1", 38: "3V3", 39: "SEED_5V"}
for n, net in SEED_NETS.items():
    to("U2", n, net, 1)
for n, dx in ((20, -1), (40, 1)):
    x, y = pin("U2", n)
    wire((x, y), (x + dx, y)); power("GND", x + dx, y, 270 if dx < 0 else 90)
unused("U2", 17, 19, 21, 36, 37)

# ------------------------------------------------------------------ 6. 5 V
frame("6. 5 V IN, AND THE SCREEN'S POWER SWITCH", 118, 5, 160.4, 32)
place("Connector_Generic", "Conn_01x05", "J4", "FROM POWER BOARD  JST B5B-XH-A", 122, 13, 180, ref_at=(0, -3.2), val_at=(3, -4.4),
      fp="Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical", note="GND, 5V, battery level, 5V, GND: the same either way round")
wire(pin("J4", 5), (125, 11)); power("GND", 125, 11, 90); wire(pin("J4", 1), (124, 17)); power("GND", 124, 17)
wire(pin("J4", 4), (127, 12), (127, 14), pin("J4", 2)); wire((127, 13), (144.5, 13))
wire(pin("J4", 3), (125.5, 13), (125.5, 18)); tag("BATT_LEVEL", 125.5, 18, "d")
place("Device", "D_Zener", "D3", "SMAJ5.0A", 130, 16.5, 270, fp="Diode_SMD:D_SMA", ref_at=(-1.2, -1), val_at=(-2.8, 1))
wire((130, 13), pin("D3", 1)); power("GND", *pin("D3", 2))
CP("C10", "220uF 16V", 135, 16.5); wire((135, 13), pin("C10", 1)); power("GND", *pin("C10", 2))
tag("5V", 138.5, 13, "u")
R("R13", "1R 1206", 146, 13, 90, fp="Resistor_SMD:R_1206_3216Metric");
wire(pin("R13", 2), (155, 13))
CP("C13", "220uF 16V", 150, 16.5); wire((150, 13), pin("C13", 1)); power("GND", *pin("C13", 2))
tag("SEED_5V", 155, 13, "r")
place("Pedal", "TPS22918", "U3", "TPS22918DBV", 137, 25, ref_at=(-2, -2.9), val_at=(2, -2.9), fp="Package_TO_SOT_SMD:SOT-23-6")
wire(pin("U3", 1), (131, 24)); tag("5V", 131, 24, "l")
wire(pin("U3", 3), (127, 25)); tag("SCREEN_ON", 127, 25, "l")
R("R12", "100k", 129, 28); wire((129, 25), pin("R12", 1)); power("GND", *pin("R12", 2))
wire(pin("U3", 4), (133, 26.5)); C("C12", "4.7nF 50V", 133, 28); power("GND", *pin("C12", 2))
wire(pin("U3", 2), (141, 27)); power("GND", 141, 27)
R("R14", "47R", 144.5, 25, 90); wire(pin("U3", 5), pin("R14", 1)); wire(pin("R14", 2), (147, 25), (147, 24))
wire(pin("U3", 6), (155, 24)); tag("5V_SCREEN", 155, 24, "r")
CP("C14", "220uF 16V", 149, 27.5); wire((149, 24), pin("C14", 1)); power("GND", *pin("C14", 2))
C("C15", "100nF", 154.5, 27.5); wire((154.5, 24), pin("C15", 1)); power("GND", *pin("C15", 2))
C("C11", "1uF", 121, 28); wire(pin("C11", 1), (121, 24)); tag("5V", 121, 24, "u"); power("GND", *pin("C11", 2))

# ------------------------------------------------------------------ 7. screen
frame("7. SCREEN (40-way ribbon)", 118, 34, 160.4, 71)
place("Pedal", "SCREEN_40", "J5", "SCREEN  2x20 box header, right angle", 139, 54, ref_at=(-12, -17), val_at=(3, -17),
      fp="Connector_IDC:IDC-Header_2x20_P2.54mm_Horizontal", note="Same pin numbers as JP1 on the screen (ER-TFTM0784-2)")
SCREEN_NETS = {5: ("LT_CS", "33R"), 6: ("LT_MISO", "33R"), 7: ("LT_MOSI", "33R"), 8: ("LT_SCLK", "33R"), 11: ("LT_RESET", "220R"),
               14: ("BACKLIGHT", "33R"), 31: ("SSD_CS", "33R"), 32: ("SSD_RESET", "220R"), 34: ("SSD_SDI", "33R"),
               35: ("SSD_SCLK", "33R"), 37: ("TOUCH_RESET", "220R"), 38: ("TOUCH_SDA", "33R"), 39: ("TOUCH_SCL", "33R"),
               40: ("TOUCH_INT", "33R")}
for k, (n, (net, v)) in enumerate(SCREEN_NETS.items()):
    x, y, d, _ = placed["J5"][str(n)]
    ref = f"R{15 + k}"
    cx = x + d * 2.5
    R(ref, v, cx, y, 90, ref_at=(-0.9, -0.75), val_at=(1.2, -0.75))
    near, far = (1, 2) if d > 0 else (2, 1)
    wire((x, y), pin(ref, near)); e = pin(ref, far); wire(e, (e[0] + d * 0.5, y)); tag(net, e[0] + d * 0.5, y, "r" if d > 0 else "l")
for n in (1, 2, 13):
    x, y, d, _ = placed["J5"][str(n)]
    wire((x, y), (x + d, y)); power("GND", x + d, y, 270 if d < 0 else 90)
to("J5", 3, "5V_SCREEN", 1); to("J5", 4, "5V_SCREEN", 1)
unused("J5", 9, 10, 12, *range(15, 31), 33, 36)

# ------------------------------------------------------------------ 8. switches
frame("8. SEVEN FOOTSWITCHES (each on its own 2-pin plug)", 5, 72, 82, 103)
XH2 = "Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical"
SWITCHES = [("SW1", "SLOT 1"), ("SW2", "SLOT 2"), ("SW3", "SLOT 3"), ("SW4", "SLOT 4"), ("SW5", "SLOT 5"),
            ("SW_BACK", "PRESET BACK (left)"), ("SW_NEXT", "PRESET NEXT (right)")]
for i, (net, label) in enumerate(SWITCHES):
    x, y = 4 + 19.5 * (i % 4), 80 + 13 * (i // 4)
    tag(net, x + 6, y, "l"); R(f"R{29 + i}", "1k", x + 12, y, 90)
    wire((x + 6, y), pin(f"R{29 + i}", 1))
    C(f"C{16 + i}", "100nF", x + 7.5, y + 3); wire((x + 7.5, y), pin(f"C{16 + i}", 1)); power("GND", *pin(f"C{16 + i}", 2))
    place("Connector_Generic", "Conn_01x02", f"J{6 + i}", label, x + 17, y, ref_at=(0, -1.6), val_at=(-2, -2.8), fp=XH2)
    wire(pin(f"R{29 + i}", 2), pin(f"J{6 + i}", 1))
    wire(pin(f"J{6 + i}", 2), (x + 15, y + 2)); power("GND", x + 15, y + 2)

# ------------------------------------------------------------------ 9. LEDs
frame("9. FIVE LEDS (each on its own 2-pin plug, pin 1 is +)", 84, 72, 160.4, 86)
for i in range(5):
    x, y = 84.5 + 15.3 * i, 80
    tag(f"LED{i + 1}", x + 5, y, "l"); R(f"R{36 + i}", "330R", x + 7.5, y, 90); wire((x + 5, y), pin(f"R{36 + i}", 1))
    place("Connector_Generic", "Conn_01x02", f"J{13 + i}", f"LED {i + 1}", x + 13, y, ref_at=(0, -1.6), val_at=(0, -2.8), fp=XH2)
    wire(pin(f"R{36 + i}", 2), pin(f"J{13 + i}", 1)); wire(pin(f"J{13 + i}", 2), (x + 11, y + 2)); power("GND", x + 11, y + 2)

# ------------------------------------------------------------------ 10. test points
frame("10. TEST POINTS, AND THE BATTERY LEVEL", 84, 88, 116, 109)
for i, net in enumerate(("5V", "SEED_5V", "5V_SCREEN", "3V3", "GND")):
    x = 88 + 5.5 * i
    place("Connector", "TestPoint", f"TP{i + 1}", net, x, 94, ref_at=(0, -2.6), val_at=(0, -1.6), hide_value=True,
          fp="TestPoint:TestPoint_THTPad_D2.0mm_Drill1.0mm", in_bom=False)
    if net == "GND":
        power("GND", x, 94)
    else:
        tag(net, x, 94, "d")
tag("BATT_LEVEL", 92, 102, "l"); R("R41", "1k", 97, 102, 90); wire((92, 102), pin("R41", 1))
wire(pin("R41", 2), (106, 102)); tag("BATTERY", 106, 102, "r")
C("C23", "100nF", 102, 105); wire((102, 102), pin("C23", 1)); power("GND", *pin("C23", 2))
for i, (net, x) in enumerate((("5V", 6), ("GND", 14), ("SEED_5V", 22))):  # tells KiCad's checker where power comes from
    place("power", "PWR_FLAG", f"#FLG{i + 1}", "PWR_FLAG", x, 106.5, val_at=(0, -1.8), ref_at=(0, 0), in_bom=False)
    power("GND", x, 106.5) if net == "GND" else tag(net, x, 106.5, "d")

finish(HERE, "Multi Borker 5000: main board")
