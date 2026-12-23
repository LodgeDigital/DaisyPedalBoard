#!/usr/bin/env python3
"""Makes the files JLCPCB needs for both boards: python3 build_order_files.py OUTPUT_FOLDER (needs KiCad 7).

For each board: <board>_gerbers.zip (the board itself), <board>_bom.csv (which parts) and <board>_positions.csv (where they go).
JLCPCB counts some parts' turns from a different start than KiCad does. TURN corrects those, as read off JLCPCB's own preview of the power board
(2026-12-23): the published lists were wrong for these exact parts. SHIFT moves the USB socket, whose middle JLCPCB puts nearer its mouth.
SOIC and CP_Elec still come from https://github.com/matthewlai/JLCKicadTools. Look at every part in the preview before paying."""
import csv, glob, os, re, shutil, subprocess, sys, tempfile, zipfile
import pcbnew
import build_parts_list                                            # writes parts_list.csv, and stops if a part has no number

HERE = os.path.dirname(os.path.abspath(__file__))
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Mask,B.Mask,F.Paste,F.Silkscreen,B.Silkscreen,Edge.Cuts"
TURN = [(r"^SOT-23", 180), (r"^SOIC-", 270), (r"^CP_Elec_", 180), (r"^JST_XH_", 180)]
SHIFT = {"USB_C_Receptacle_HRO_TYPE-C-31-M-12": (0, 1.41)}             # mm, for the socket at a turn of 180, mouth at the back edge

out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
for board in ("MainBoard", "PowerBoard"):
    pcb = f"{HERE}/{board}/{board}.kicad_pcb"
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["kicad-cli", "pcb", "export", "gerbers", "-l", LAYERS, "--subtract-soldermask", "-o", tmp + "/", pcb], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(["kicad-cli", "pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "-u", "mm", "-o", tmp + "/", pcb], check=True, stdout=subprocess.DEVNULL)
        files = [f for f in sorted(glob.glob(tmp + "/*")) if not f.endswith(".gbrjob")]
        assert len(files) == len(LAYERS.split(",")) + 2, files
        with zipfile.ZipFile(f"{out}/{board}_gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
            for f in files:
                z.write(f, os.path.basename(f))
    shutil.copy(f"{HERE}/{board}/parts_list.csv", f"{out}/{board}_bom.csv")
    wanted = {r for row in csv.DictReader(open(f"{HERE}/{board}/parts_list.csv")) for r in row["Designator"].split(",")}
    rows = []
    for f in pcbnew.LoadBoard(pcb).GetFootprints():
        ref, name = f.GetReference(), str(f.GetFPID().GetLibItemName())
        if name == build_parts_list.SEED:                          # two 20-way sockets, one for each row of legs
            rows_of_legs = [("A", range(1, 21)), ("B", range(21, 41))]
        elif ref in wanted:
            rows_of_legs = [("", None)]
        else:
            continue
        assert not f.IsFlipped(), ref
        turn = next((t for pattern, t in TURN if re.search(pattern, name)), 0)
        for letter, legs in rows_of_legs:
            at = f.GetPosition()
            if not f.GetAttributes() & pcbnew.FP_SMD:              # legs through the board: KiCad counts from leg 1, JLCPCB from the middle
                xs, ys = zip(*((p.GetPosition().x, p.GetPosition().y) for p in f.Pads() if not legs or int(p.GetNumber()) in legs))
                at = pcbnew.VECTOR2I((min(xs) + max(xs)) // 2, (min(ys) + max(ys)) // 2)
            if name in SHIFT:
                assert f.GetOrientationDegrees() == 180, ref
                at = at + pcbnew.VECTOR2I(*(pcbnew.FromMM(v) for v in SHIFT[name]))
            wanted.remove(ref + letter)
            rows.append([ref + letter, f"{at.x / 1e6:.3f}mm", f"{-at.y / 1e6:.3f}mm", "Top", f"{(f.GetOrientationDegrees() + turn) % 360:g}"])
    assert not wanted, f"{board}: not on the board: {wanted}"
    with open(f"{out}/{board}_positions.csv", "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        w.writerows(sorted(rows, key=lambda r: (re.sub(r"\d", "", r[0]), int(re.sub(r"\D", "", r[0])))))
    print(f"{board}: {len(rows)} parts placed")
sys.stdout.flush()
os._exit(0)                                                        # KiCad's Python module can crash while closing
