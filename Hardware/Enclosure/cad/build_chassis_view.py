"""The two steel parts on their own, for the web page pages/Chassis3D (lid and base only, nothing fitted).
Usage: python3 cad/build_chassis_view.py step_dir pages/Chassis3D     (step_dir holds the two sheets from build_case.py)
World axes as in build_exploded.py: X right (0 = middle), Y up (0 = underside of the base), Z towards the player."""
import sys, json, base64, numpy as np, cadquery as cq
step, out = sys.argv[1], sys.argv[2]
parts = []
for name, file in (("Lid", "Pedal_Sheet2_wrap_1p5mm"), ("Base", "Pedal_Sheet1_base_and_walls_1mm")):
    w = cq.importers.importStep(f"{step}/{file}.step").rotate((0, 0, 0), (1, 0, 0), -90).rotate((0, 0, 0), (0, 1, 0), 180).translate((175, 0, -80)).val()
    v, t = w.tessellate(0.03, 0.15)
    a = np.array([p.toTuple() for p in v])[np.array(t)].reshape(-1)
    b = w.BoundingBox(); print(name, [round(q, 2) for q in (b.xmin, b.xmax, b.ymin, b.ymax, b.zmin, b.zmax)], len(t), "triangles")
    parts.append(dict(n=name, m=base64.b64encode(np.round(a * 100).astype("<i2").tobytes()).decode()))
json.dump(parts, open(f"{out}/parts.json", "w"), separators=(",", ":"))
