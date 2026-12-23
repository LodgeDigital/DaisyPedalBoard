#!/usr/bin/env python3
"""Writes the order list for each board (parts_list.csv, in the form JLCPCB takes) and counts the parts that carry a loading fee:
python3 build_parts_list.py. Stops if any part has no JLCPCB number. Numbers and fee types are from jlcpcb.com on 2026-12-23: check again when ordering."""
import csv, os, re, sys
from collections import defaultdict
import kicad_checking as sch

HERE = os.path.dirname(os.path.abspath(__file__))
SEED = "Daisy_Seed_sockets_2x20"                                     # one part in the drawing, but two 20-way sockets to buy: U2A and U2B
FREE = {  # "basic" parts, no loading fee: value -> number
    "1R 1206": "C17928", "10R": "C17415", "33R": "C17634", "47R": "C17714", "100R": "C17408", "220R": "C17557", "330R": "C17630", "470R": "C17710",
    "1k": "C17513", "3.9k": "C17614", "5.1k": "C27834", "10k": "C17414", "15k": "C17475", "30k": "C17621", "100k": "C149504",
    "100pF": "C1790", "4.7nF": "C1744", "47nF": "C53134", "100nF": "C49678", "1uF": "C28323", "4.7uF": "C1779", "10uF": "C13585", "22uF": "C12891",
    "AO3401A": "C15127"}
FEE = {  # "extended" parts, one fee for each kind on each board: value or footprint -> number
    "2.2M": "C26113", "22nF C0G": "C105982", "220uF": "C3342", "SMAJ5.0A": "C113952", "BAV199": "C40919", "BAT54S": "C47546", "PESD5V0S1BA": "C2827694", "MCP6022-I/SN": "C57639",
    "TPS22918DBV": "C131941", "BQ25606RGER": "C374063", "TPS61022RWUR": "C915088", "1uH": "C408355", "600R 3A": "C357023", "3A hold 1812": "C2892380",
    "5A 1206": "C163128", "TYPE-C-31-M-12": "C165948", "IDC-Header_2x20_P2.54mm_Horizontal": "C2682225", "JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical": "C158012",
    "JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical": "C157991", "JST_VH_B2P-VH_1x02_P3.96mm_Vertical": "C160315",
    SEED: "C2905423", "Jack_6.35mm_Neutrik_NMJ6HCD2_Horizontal": "C368502"}

total = 0
for board in ("MainBoard", "PowerBoard"):
    sch.nets.clear(); sch.where.clear(); sch.parts.clear()
    sch.load(f"{HERE}/{board}/{board}.kicad_sch")
    rows, missing = defaultdict(list), []
    for ref, (value, fp) in sch.parts.items():
        fp = fp.split(":")[-1]
        if ref.startswith("TP") or value == "not fitted":
            continue
        plain = re.sub(r" (1%|\d+V)$", "", value)     # every chosen part is 1 % and at least the voltage asked for
        number = next((d[k] for d in (FEE, FREE) for k in (value, plain, fp) if k in d), None)
        if number is None:
            missing.append(f"{ref} {value}")
        else:
            rows[number, fp if number == FEE.get(fp) else plain, fp] += [ref + "A", ref + "B"] if fp == SEED else [ref]
    if missing:
        sys.exit(f"{board}: no JLCPCB number for {missing}")
    with open(f"{HERE}/{board}/parts_list.csv", "w", newline="") as f:
        out = csv.writer(f, lineterminator="\n")
        out.writerow(["Comment", "Designator", "Footprint", "JLCPCB Part #"])
        for (number, name, fp), refs in sorted(rows.items(), key=lambda r: r[1][0]):
            out.writerow([name, ",".join(sorted(refs, key=lambda r: (r[0], int(re.sub(r"\D", "", r))))), fp, number])
    fees = {n for n, _, _ in rows if n in FEE.values()}
    total += len(fees)
    print(f"{board}: {sum(map(len, rows.values()))} parts of {len({n for n, _, _ in rows})} kinds, {len(fees)} kinds with a loading fee")
print(f"{total} loading fees, {total * 3.07:.2f} USD")
