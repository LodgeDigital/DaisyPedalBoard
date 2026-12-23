#!/usr/bin/env python3
"""Checks the main board's connections against the firmware and the bench wiring.

    python3 check_schematic.py      # needs kicad-cli and KiCad's footprint library

The drawing is exported to a list of connections, which is then compared with the pins in the firmware's own source
and with the wiring table in PROJECT_NOTES.md (the wiring that works on the bench)."""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
PB = os.path.join(HERE, "../../Software/GuitarPedal/Pedalboard")
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_checking import *

load(f"{HERE}/MainBoard.kicad_sch")
seed = lambda n: ("U2", str(n))
phys = lambda d: d + 1 if d <= 14 else d + 7  # Dn to its numbered pin (Seed 3 datasheet, table 2)

print("-- firmware pins")
board = open(f"{PB}/../Hardware-Modules/guitar_pedal_board.cpp").read()
main = open(f"{PB}/pedalboard_main.cpp").read()
screen = open(f"{PB}/screen.cpp").read()
dn = lambda s: [int(x) for x in re.findall(r"seed::D(\d+)", s)]
switches = dn(re.search(r"switchPins\[.*?\{(.*?)\}", board).group(1)) + [
    dn(re.search(r"backSwitch\.Init\([^,]+", main).group(0))[0], dn(re.search(r"forwardSwitch\.Init\([^,]+", main).group(0))[0]]
for i, d in enumerate(switches):
    j = f"J{6 + i}"
    check(where[seed(phys(d))] in through((j, "1")) and where[(j, "2")] == "GND", f"switch socket {j} ({parts[j][0]}) reaches D{d}, other leg to ground")
for i, d in enumerate(dn(re.search(r"ledPins\[.*?\{(.*?)\}", board).group(1))):
    j = f"J{13 + i}"
    check(where[seed(phys(d))] in through((j, "1")) and where[(j, "2")] == "GND", f"LED socket {j} ({parts[j][0]}) reaches D{d}, other leg to ground")
d = dn(re.search(r"footConfig\.InitSingle\([^)]+", main).group(0))[0]
check(where[seed(phys(d))] in through(("J3", "T")), f"foot pedal tip reaches D{d}")
check("3V3" in through(("J3", "R")) and where[("J3", "S")] == "GND", "foot pedal ring is fed 3.3 V through a resistor, sleeve to ground")

print("-- screen, against the bench wiring table")
notes = open(f"{PB}/PROJECT_NOTES.md").read()
table = notes[notes.index("Wiring, screen header JP1"):]
table = table[:table.index("- **Power:**")]
used = set()
for a, b in re.findall(r"^\| ([\d, ]+) \| [^|]+ \| ([\d, ]+) \|$", table, re.M):
    for sp, dp in zip(a.split(", "), b.split(", ")):
        used.add(int(sp))
        check(where[seed(dp)] in through(("J5", sp)), f"screen pin {sp} reaches Seed pin {dp}")
check(len(used) == 14, "all 14 screen signals are in the table")
code = {n: int(v) for n, v in re.findall(r"OutInit\((\w+), D(\d+)", screen)}
for n, sp in dict(ltRst=11, ltCs=5, ssdCs=31, ssdRst=32, ssdSdi=34, ssdSclk=35, tpRst=37, backlight=14).items():
    check(where[seed(phys(code[n]))] in through(("J5", str(sp))), f"screen.cpp's {n} (D{code[n]}) goes to screen pin {sp}")
check(all(where[("J5", p)] == "GND" for p in ("1", "2", "13")), "screen grounds 1, 2, 13")
check(all(where[("J5", p)] == "5V_SCREEN" for p in ("3", "4")), "screen power 3, 4 comes from the switched 5 V")

print("-- power")
check([where[("J4", str(n))] for n in (1, 2, 3, 4, 5)] == ["GND", "5V", "BATT_LEVEL", "5V", "GND"], "power plug is the same either way round")
check(where[("D3", "1")] == "5V" and where[("D3", "2")] == "GND", "spike protector (one-way) has its marked end on 5 V")
check(where[("U3", "1")] == "5V" and where[("U3", "6")] == "5V_SCREEN" and where[("U3", "2")] == "GND", "screen switch: 5 V in, screen out")
check(where[("U3", "3")] == where[seed(phys(4))] and "GND" in through(("U3", "3")), "screen switch is worked by D4, and off until the Seed asks")
check("5V" in through(seed(39)), "Seed VIN is fed from 5 V through its filter")
check(where[seed(20)] == where[seed(40)] == "GND", "both Seed grounds joined")
check(through(seed(29)) == {"BATT_LEVEL"}, "D22 reads the battery level through a resistor")
fives = {n for net in ("5V", "5V_SCREEN") for n in nets[net] if n[0] == "U2"}
check(not fives, "no Seed signal pin sits on 5 V")

print("-- audio")
check("GUITAR_TO_SEED" == where[seed(16)] and where[("U1", "1")] in through(seed(16), "C"), "guitar buffer reaches the Seed's left input through a capacitor")
check(where[("U1", "1")] == where[("U1", "2")], "buffer has a gain of one")
check(where[("U1", "8")] == "AUDIO_3V3" and where[("U1", "4")] == "GND", "op-amp supply")
check(where[("D1", "1")] == "GND" and where[("D1", "2")] == "AUDIO_3V3" and where[("D1", "3")] == where[("U1", "3")], "protection diodes the right way round")
check(where[("D2", "1")] == "GND" and where[("D2", "2")] == "3V3" and where[("D2", "3")] == "FOOT_PEDAL", "foot pedal diodes the right way round")
check(where[seed(18)] == "SEED_TO_AMP", "amp out comes from the Seed's left output")
middle = where[("D4", "2")]
check(where[("D4", "1")] == "GND" and middle in (where[("R7", "1")], where[("R7", "2")]) and middle in (where[("R42", "1")], where[("R42", "2")]), "amp out clamp sits between its two resistors")
check(all(where[(j, p)] == "GND" for j in ("J1", "J2") for p in "RS"), "guitar and amp jacks: ring and sleeve on ground")
check(where[("J1", "TN")] == "GND", "guitar input is silenced when nothing is plugged in")

finish()
