#!/usr/bin/env python3
"""Checks the power board's connections: python3 check_schematic.py (needs kicad-cli and KiCad's footprint library)."""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from kicad_checking import *

load(f"{HERE}/PowerBoard.kicad_sch")
at = lambda ref, *pins: {where[(ref, str(p))] for p in pins}
value = lambda r: float(re.match(r"[\d.]+", parts[r][0]).group(0)) * (1000 if "k" in parts[r][0] else 1)

print("-- power path")
check(where[("F1", "1")] in at("J1", "A4", "B4", "A9", "B9") and at("F1", 2) == {"VBUS"}, "USB power goes through the fuse")
check(at("D1", 1) == {"VBUS"} and at("D1", 2) == {"GND"}, "spike protector (one-way) has its marked end on USB power")
check(at("U1", 24, 1) == {"VBUS"}, "fused USB power reaches the charger")
check(len(at("U1", 19, 20) | at("L1", 1)) == 1 and at("L1", 2) == at("U1", 15, 16) == {"SYS"}, "charger's coil runs from SW to SYS")
check(where[("F2", "1")] == where[("J2", "1")] and where[("Q1", "3")] == where[("F2", "2")], "battery + goes through its fuse to the transistor's drain")
check(at("Q1", 2) == at("U1", 13, 14) == {"BAT"} and "GND" in through(("Q1", "1")), "transistor's source feeds the charger; gate held to ground")
check(at("J2", 2) == {"GND"}, "battery - is ground")
check(at("U2", 7, 6) == {"SYS"} and at("L2", 1) == {"SYS"} and at("L2", 2) == at("U2", 2), "booster runs from SYS, at a steady frequency (MODE high)")
check(at("J3", 2) == {"SYS"} and where[("U2", "5")] in through(("J3", "1")), "the toggle turns the booster on")
check([where[("J4", str(n))] for n in range(1, 6)] == ["GND", "5V_OUT", "BATT_LEVEL", "5V_OUT", "GND"], "cable to the main board is the same either way round")

ratio = value("R15") / (value("R14") + value("R15"))
check(at("U2", 5) == at("R14", 2) == at("R15", 1) and at("R15", 2) == {"GND"}, "booster's start has its own divider, apart from the battery level wire")
check(1.2 / ratio <= 3.05, f"booster is sure to be on from {1.2 / ratio:.2f} V (the charger holds SYS at 3.5 V or more with a flat battery)")
check(0.45 / ratio < 2.0, f"and stays on down to {0.45 / ratio:.2f} V")
check(at("FB1", 2) == at("U3", 1, 3) and at("U3", 6) == {"5V_OUT"} and where[("C15", "1")] == where[("U3", "4")], "gentle-start switch sits between the booster and the main board")
print("-- settings, from the datasheets' formulas")
r = lambda ref, pin: next(value(x) for x, p in nets[where[(ref, str(pin))]] if x[0] == "R")
out = 0.6 * (1 + value("R11") / value("R12"))
check(where[("R11", "1")] == where[("U2", "3")] and where[("R11", "2")] == where[("R12", "1")] == where[("U2", "4")], "output voltage divider")
div = value("R11") / value("R12")
low, high = 0.585 * (1 + div * 0.99 / 1.01), 0.615 * (1 + div * 1.01 / 0.99)
check(4.9 < low and high < 5.5, f"output {out:.2f} V, worst case {low:.2f} to {high:.2f} (the screen allows 4.8 to 5.5)")
check(1.9 < 677 / r("U1", 10) < 2.1, f"charging current {677 / r('U1', 10):.2f} A")
ilim = [x for x, p in nets[where[("U1", "8")]] if x[0] == "R"]
both = 1 / sum(1 / value(x) for x in ilim)
check(sorted(ilim) == ["R17", "R3"] and all(at(x, 2) == {"GND"} for x in ilim) and 1.9 < 478 / both < 2.1, f"most it takes from an unknown charger {478 / both:.2f} A")
check(where[("U1", "12")].startswith("unconnected"), "VSET open: stops at 4.208 V, the safe choice for 4.2 V cells")
rt1, rt2 = value("R5"), value("R6")
share = lambda ntc: 100 / (1 + rt1 * (1 / rt2 + 1 / ntc))
check(at("R5", 1) == at("U1", 22) and at("R5", 2) == at("U1", 11) == at("J6", 1) == {"PACK_TEMP"} and at("J6", 2) == {"GND"} and at("R6", 2) == {"GND"}, "temperature sensor network")
check(40 < share(10000) < 70, f"sensor at 25 C reads {share(10000):.0f}% (charging allowed between about 34% and 73%)")
def cut_off(percent):
    """The sensor's resistance at which the TS pin reaches this share, then its temperature (103AT: 27.28k at 0 C, 10k at 25 C, 4.16k at 50 C, 3.02k at 60 C, 2.23k at 70 C)."""
    import math
    par = rt1 / (100 / percent - 1); ntc = 1 / (1 / par - 1 / rt2)
    table = [(0, 27280), (10, 17960), (25, 10000), (40, 5827), (50, 4160), (60, 3020), (70, 2228)]
    for (t0, r0), (t1, r1) in zip(table, table[1:]):
        if ntc >= r1 or t1 == 70:
            return t0 + (t1 - t0) * math.log(r0 / ntc) / math.log(r0 / r1)
cold, warm, hot = cut_off(73.3), cut_off(44.7), cut_off(34.2)
check(-1 < cold < 3 and 42 < warm < 48 and 57 < hot < 63, f"charging stops below {cold:.0f} C and above {hot:.0f} C, and stops at a lower voltage above {warm:.0f} C")
check(share(1e12) > 74, f"no sensor reads {share(1e12):.0f}%, so no charging")
check(at("U1", 9, 6) == {"GND"}, "charging allowed, and the pedal never feeds power back out of USB")
check(at("U1", 3) == at("J1", "A6", "B6") and at("U1", 4) == at("J1", "A7", "B7"), "USB data pins reach the charger, not swapped")
check(value("R1") == value("R2") == 5100 and where[("J1", "A5")] != where[("J1", "B5")], "each CC pin has its own 5.1k")
half = value("R10") / (value("R9") + value("R10")) * value("R9") / value("R9")
check(at("R9", 2) == at("R10", 1) == {"BATT_LEVEL"} and half * 4.35 < 3.3, f"battery level wire is at most {half * 4.35:.2f} V, safe for the Seed's D22")
rise = 5.2 * (0.55 * 4700 + 30) / 1000  # ms, TPS22918 datasheet
check(560e-6 * 5.2 / (rise / 1000) < 0.5, f"5 V rises over {rise:.0f} ms, so filling the main board's capacitors takes {560e-6 * 5.2 / (rise / 1000):.2f} A")
pack = 0.8 * 5.2 / 0.88 / 3.0
check(pack < 3, f"most the pack has to give is about {pack:.1f} A (0.8 A at 5 V, pack nearly flat); the Ansmann pack allows 3 A")
check(677 / r("U1", 10) < 3, "charging current is under the Ansmann pack's 3 A")
finish()
