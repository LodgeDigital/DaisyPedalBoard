"""Sizes and places of the parts on both boards, for build_exploded.py. Needs KiCad 7's Python (pcbnew). Usage: python3 cad/export_board_outlines.py out_dir"""
import json, sys, pcbnew
mm = pcbnew.ToMM
for name in ("MainBoard", "PowerBoard"):
    b = pcbnew.LoadBoard(f"../{name}/{name}.kicad_pcb"); e = b.GetBoardEdgesBoundingBox(); rows = []
    for f in b.GetFootprints():
        yard = f.GetCourtyard(pcbnew.F_CrtYd); q = yard.BBox() if yard.OutlineCount() else f.GetBoundingBox(False, False)
        rows.append([f.GetReference(), str(f.GetFPID().GetLibItemName()), f.GetValue(), f.IsFlipped()] +
                    [round(mm(v - o), 2) for v, o in ((q.GetLeft(), e.GetX()), (q.GetRight(), e.GetX()), (q.GetTop(), e.GetY()), (q.GetBottom(), e.GetY()))])
    json.dump(rows, open(f"{sys.argv[1]}/{name}.json", "w"))
