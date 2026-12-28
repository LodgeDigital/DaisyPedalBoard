"""A light stand-in for the battery pack, for checking clearances. Usage: python3 cad/build_battery_dummy.py out_dir
Ansmann 1S3P pack (2447-3034-01): 68 x 56 x 19 mm on the seller's page, shape from its photo. ESTIMATE until the real pack is measured.
Three 18650 cells side by side in shrink wrap: the long sides follow the outer cells, flat between them (Anthony, 2026-12-28), and a small bump on one end for the protection circuit.
Print it standing on its plain end, as it loads: 0.28 mm layers, 1 wall, 2 bottom and 3 top layers, 5 % infill, 3 mm brim, no supports."""
import os, sys, cadquery as cq
LONG, WIDE, THICK = 68.0, 56.0, 19.0       # over everything: three 18.4 mm cells and the wrap; LONG runs front to back in the case
CELLS, INSET = 65.6, 2.0                   # length of the part with the cells (65.2 and wrap); the bump makes up the rest and is this much smaller all round. Both guesses
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
w = cq.Workplane().slot2D(WIDE, THICK).extrude(CELLS).union(cq.Workplane("XY", origin=(0, 0, CELLS)).slot2D(WIDE - 2 * INSET, THICK - 2 * INSET).extrude(LONG - CELLS))
assert w.solids().size() == 1
cq.exporters.export(w, f"{out}/Battery_dummy.stl", tolerance=0.02, angularTolerance=0.1)
