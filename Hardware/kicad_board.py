"""Shared by the pedal's board layouts: puts the parts of a .kicad_sch on a board, runs the track router and the design checks.

Needs KiCad 7 with its Python module, Java 25 and freerouting 2.2.4 (Maven Central: app.freerouting:freerouting, the -executable jar;
its place goes in the FREEROUTING environment variable). All sizes are in mm; x goes right and y goes down, seen from above."""
import json, os, re, subprocess, sys
import pcbnew
import kicad_checking as net

FPS = net.FPS
mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(x), mm(y))
F, IN1, IN2, B = pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu

class Board:
    def __init__(self, folder, name, classes):
        """classes: {name: (track width, clearance, via size, via drill, [nets])}; the first is for everything else."""
        self.path = f"{folder}/{name}"
        self.folder = folder
        net.load(self.path + ".kicad_sch")
        out = []
        for c, (w, gap, via, drill, _) in classes.items():
            out.append(dict(name=c, track_width=w, clearance=gap, via_diameter=via, via_drill=drill, microvia_diameter=0.3, microvia_drill=0.1,
                            diff_pair_gap=0.25, diff_pair_width=0.2, diff_pair_via_gap=0.25, bus_width=12, line_style=0, wire_width=6,
                            pcb_color="rgba(0, 0, 0, 0.000)", schematic_color="rgba(0, 0, 0, 0.000)"))
        pats = [dict(netclass=c, pattern=n) for c, v in classes.items() for n in v[4]]
        out[0]["name"] = "Default"
        json.dump({"board": {"design_settings": {"rules": {"min_clearance": 0.15, "min_copper_edge_clearance": 0.3, "min_track_width": 0.15,
                   "min_via_diameter": 0.45, "min_through_hole_diameter": 0.2, "min_hole_to_hole": 0.25, "min_hole_clearance": 0.2}}},
                   "meta": {"filename": f"{name}.kicad_pro", "version": 1}, "net_settings": {"classes": out, "meta": {"version": 3},
                   "netclass_patterns": pats}, "schematic": {}, "sheets": []}, open(self.path + ".kicad_pro", "w"), indent=1)
        b = pcbnew.BOARD()
        b.SetCopperLayerCount(4)
        for l in (IN1, IN2):
            b.SetLayerType(l, pcbnew.LT_POWER)  # keeps the router's tracks off the ground and supply layers
        pcbnew.SaveBoard(self.path + ".kicad_pcb", b, True)
        self.b = pcbnew.LoadBoard(self.path + ".kicad_pcb")
        self.nets = {}
        for n in net.nets:
            item = pcbnew.NETINFO_ITEM(self.b, n)
            self.b.Add(item)
            self.nets[n] = item
        self.placed = set()

    def place(self, ref, x, y, rot=0, ref_at=None, label=None, size=0.8):
        """Position of the footprint's own origin. label: extra words printed on the board, with their place relative to the part."""
        value, fp = net.parts[ref]
        lib, name = fp.split(":")
        f = pcbnew.FootprintLoad(f"{self.folder}/Pedal.pretty" if lib == "Pedal" else f"{FPS}/{lib}.pretty", name)
        assert f, fp
        f.SetFPID(pcbnew.LIB_ID(lib, name))
        f.SetReference(ref); f.SetValue(value)
        self.b.Add(f)
        f.SetPosition(V(x, y)); f.SetOrientationDegrees(rot)
        for p in f.Pads():
            n = net.where.get((ref, p.GetNumber()))
            if n:
                p.SetNet(self.nets[n])
        f.Value().SetVisible(False)
        t = f.Reference()
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size))); t.SetTextThickness(mm(0.13))
        if ref_at:
            t.SetPosition(V(x + ref_at[0], y + ref_at[1])); t.SetTextAngleDegrees(0)
        else:
            t.SetVisible(False)  # the assembly drawing carries the rest; crowded letters can't be read anyway
        self.placed.add(ref)
        return f

    def text(self, s, x, y, size=1.2, rot=0, layer=pcbnew.F_SilkS):
        t = pcbnew.PCB_TEXT(self.b)
        t.SetText(s); t.SetPosition(V(x, y)); t.SetLayer(layer)
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size))); t.SetTextThickness(mm(size * 0.16)); t.SetTextAngleDegrees(rot)
        if layer == pcbnew.B_SilkS:
            t.SetMirrored(True)
        self.b.Add(t)

    def outline(self, w, h, r=2.0):
        def line(a, b_):
            s = pcbnew.PCB_SHAPE(self.b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(*a)); s.SetEnd(V(*b_))
            s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); self.b.Add(s)
        def arc(c, a, ang):
            s = pcbnew.PCB_SHAPE(self.b); s.SetShape(pcbnew.SHAPE_T_ARC); s.SetCenter(V(*c)); s.SetStart(V(*a))
            s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(ang, pcbnew.DEGREES_T), False)
            s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); self.b.Add(s)
        line((r, 0), (w - r, 0)); line((w, r), (w, h - r)); line((w - r, h), (r, h)); line((0, h - r), (0, r))
        arc((r, r), (0, r), 90); arc((w - r, r), (w - r, 0), 90); arc((w - r, h - r), (w, h - r), 90); arc((r, h - r), (r, h), 90)
        self.size = (w, h)

    def hole(self, x, y, d=3.2):
        f = pcbnew.FootprintLoad(f"{FPS}/MountingHole.pretty", "MountingHole_3.2mm_M3")
        self.holes = getattr(self, "holes", 0) + 1
        f.SetReference(f"H{self.holes}"); f.Reference().SetVisible(False); f.Value().SetVisible(False)
        self.b.Add(f); f.SetPosition(V(x, y))

    def zone(self, layer, netname, pts, priority=0, gap=0.25, solid=False):
        """solid: join pads with full copper, for heavy currents, instead of thin spokes that are easier to solder."""
        z = pcbnew.ZONE(self.b)
        z.SetLayer(layer); z.SetNet(self.nets[netname]); z.SetAssignedPriority(priority)
        o = z.Outline(); o.NewOutline()
        for x, y in pts:
            o.Append(mm(x), mm(y))
        z.SetLocalClearance(mm(gap)); z.SetMinThickness(mm(0.25)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL if solid else pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(mm(0.3)); z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        self.b.Add(z)
        return z

    def ground(self, layers):
        w, h = self.size
        for l in layers:
            self.zone(l, "GND", [(0.5, 0.5), (w - 0.5, 0.5), (w - 0.5, h - 0.5), (0.5, h - 0.5)])

    def track(self, netname, pts, width, layer=F):
        for a, c in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(self.b); t.SetStart(V(*a)); t.SetEnd(V(*c)); t.SetWidth(mm(width)); t.SetLayer(layer); t.SetNet(self.nets[netname])
            self.b.Add(t)

    def via(self, netname, x, y, d=0.6, drill=0.3):
        v = pcbnew.PCB_VIA(self.b); v.SetPosition(V(x, y)); v.SetWidth(mm(d)); v.SetDrill(mm(drill)); v.SetNet(self.nets[netname]); self.b.Add(v)

    def pad(self, ref, number):
        return next(p for f in self.b.GetFootprints() if f.GetReference() == ref for p in f.Pads() if p.GetNumber() == str(number))

    def at(self, ref, number):
        q = self.pad(ref, number).GetPosition()
        return pcbnew.ToMM(q.x), pcbnew.ToMM(q.y)

    def drop(self, netname, size=0.6, drill=0.3, width=0.5, each=1, gap=0.22, skip=()):
        """A hole down to the inner copper area beside every surface-mount pad of this net. Returns the pads with no room for one."""
        import math
        failed = []
        for f in self.b.GetFootprints():
            for p in f.Pads():
                if p.GetNetname() != netname or p.GetAttribute() != pcbnew.PAD_ATTRIB_SMD or f.GetReference() in skip:
                    continue
                cx, cy = pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)
                bb = p.GetBoundingBox()
                hw, hh = pcbnew.ToMM(bb.GetWidth()) / 2, pcbnew.ToMM(bb.GetHeight()) / 2
                w = min(width, 2 * min(hw, hh))
                spots = []
                for out in (0.45, 0.7, 1.0, 1.4, 1.9):
                    for k in range(24):
                        a = k * math.pi / 12
                        r = min((hw + out) / max(abs(math.cos(a)), 1e-6), (hh + out) / max(abs(math.sin(a)), 1e-6))
                        spots.append((r, cx + r * math.cos(a), cy + r * math.sin(a)))
                done = 0
                for r, x, y in sorted(spots):
                    if not (0.8 < x < self.size[0] - 0.8 and 0.8 < y < self.size[1] - 0.8):
                        continue
                    hole = pcbnew.SHAPE_CIRCLE(V(x, y), mm(size / 2))
                    lead = pcbnew.SHAPE_SEGMENT(V(cx, cy), V(x, y), mm(w))
                    ok = True
                    for q in self.b.GetPads():
                        if q.IsSame(p) if hasattr(q, "IsSame") else q.m_Uuid.AsString() == p.m_Uuid.AsString():
                            continue
                        same = q.GetNetname() == netname
                        shape = q.GetEffectiveShape()
                        if shape.Collide(hole, mm(0.1 if same else gap)) or (not same and q.IsOnLayer(F) and shape.Collide(lead, mm(gap))):
                            ok = False; break
                    for tr in self.b.GetTracks() if ok else ():
                        same = tr.GetNetname() == netname
                        shape = tr.GetEffectiveShape()
                        is_via = tr.Type() == pcbnew.PCB_VIA_T
                        if (is_via and shape.Collide(hole, mm(0.25))) or (not same and (shape.Collide(hole, mm(gap)) or ((is_via or tr.GetLayer() == F) and shape.Collide(lead, mm(gap))))):
                            ok = False; break
                    if ok:
                        self.track(netname, [(cx, cy), (x, y)], w); self.via(netname, x, y, size, drill)
                        done += 1
                        if done == each:
                            break
                if done < each:
                    failed.append((f.GetReference(), p.GetNumber(), done))
        return failed

    def overlaps(self):
        """Parts whose outlines (courtyards) touch, or that hang off the board."""
        fps = [f for f in self.b.GetFootprints()]
        for f in fps:
            f.BuildCourtyardCaches()
        bad = []
        for i, f in enumerate(fps):
            for g in fps[i + 1:]:
                a, c = f.GetCourtyard(F), g.GetCourtyard(F)
                if a.OutlineCount() and c.OutlineCount():
                    x = pcbnew.SHAPE_POLY_SET(a); x.BooleanIntersection(c, pcbnew.SHAPE_POLY_SET.PM_FAST)
                    if x.Area() > 0:
                        bad.append((f.GetReference(), g.GetReference()))
        return bad

    def save(self):
        missing = {r for r in net.parts if r[0] != "#"} - self.placed
        assert not missing, f"not placed: {missing}"
        pcbnew.ZONE_FILLER(self.b).Fill(self.b.Zones())
        pcbnew.SaveBoard(self.path + ".kicad_pcb", self.b)

    def route(self, passes=30, seconds=300):
        """Hands the board to freerouting and brings the tracks back."""
        dsn, ses = self.path + ".dsn", self.path + ".ses"
        if os.path.exists(ses):
            os.remove(ses)
        for tr in self.b.GetTracks():
            tr.SetLocked(True)  # what was laid by hand stays as it is
        assert pcbnew.ExportSpecctraDSN(self.b, dsn)
        java = os.environ.get("JAVA25", "/usr/lib/jvm/java-25-openjdk-amd64/bin/java")
        log = subprocess.run([java, "-Djava.awt.headless=true", "-jar", os.environ["FREEROUTING"], "--gui.enabled=false", "-da", "-de", dsn, "-do", ses,
                              "-mp", str(passes), "-mt", "1"], capture_output=True, text=True, timeout=seconds, cwd="/tmp")
        lines = [l for l in (log.stdout + log.stderr).splitlines() if re.search(r"unrouted|completed|ERROR", l)]
        print("\n".join(lines[-4:]))
        assert os.path.exists(ses), log.stdout[-2000:]
        self._bring_back(open(ses).read())
        os.remove(ses); os.remove(dsn)

    def _bring_back(self, text):
        """Reads the router's session file: KiCad 7 can only import one from its own window."""
        assert "(resolution um 10)" in text
        key = lambda v: (round(v.x / 5000), round(v.y / 5000))
        have = {frozenset((key(t.GetStart()), key(t.GetEnd()))) for t in self.b.GetTracks()}
        text = text[text.index("(network_out"):]
        per_mm = 10000.0  # the file's units: (resolution um 10)
        layers = {self.b.GetLayerName(l): l for l in (F, IN1, IN2, B)}
        for chunk in re.split(r"\(net ", text)[1:]:
            name = chunk.split("\n", 1)[0].strip().strip('"')
            for layer, width, pts in re.findall(r'\(path "?([\w.]+)"? ([\d.]+)\s+([-\d.\s]+)\)', chunk):
                v = [float(x) / per_mm for x in pts.split()]
                p = [(v[i], -v[i + 1]) for i in range(0, len(v), 2)]
                for a, c in zip(p, p[1:]):
                    if frozenset((key(V(*a)), key(V(*c)))) not in have:
                        self.track(name, [a, c], float(width) / per_mm, layers[layer])
            for size, drill, x, y in re.findall(r'\(via "?Via\[\d-\d\]_(\d+):(\d+)_um"? ([-\d.]+) ([-\d.]+)', chunk):
                x, y = float(x) / per_mm, -float(y) / per_mm
                if frozenset((key(V(x, y)),)) not in have:
                    self.via(name, x, y, float(size) / 1000, float(drill) / 1000)

    def stitch(self, step=5.0, size=0.6, drill=0.3, gap=0.25):
        """Extra holes that tie the ground areas on all layers together, wherever there is room."""
        w, h = self.size
        others = []
        for p in self.b.GetPads():
            others.append((p, True))
        for tr in self.b.GetTracks():
            others.append((tr, tr.GetNetname() != "GND"))
        count, y = 0, 2.0
        fps = [z for z in self.b.Zones() if z.GetNetname() != "GND" and not z.GetIsRuleArea()]
        while y < h - 1:
            x = 2.0
            while x < w - 1:
                shape = pcbnew.SHAPE_CIRCLE(V(x, y), mm(size / 2))
                clear = all(not o.GetEffectiveShape().Collide(shape, mm(gap if other else 0.1)) for o, other in others)
                clear = clear and not any(z.Outline().Collide(V(x, y), mm(size / 2 + 0.3)) for z in fps)
                clear = clear and all((pcbnew.ToMM(f.GetPosition().x) - x) ** 2 + (pcbnew.ToMM(f.GetPosition().y) - y) ** 2 > 2.4 ** 2
                                      for f in self.b.GetFootprints() if f.GetReference().startswith("H"))
                if clear:
                    self.via("GND", x, y, size, drill); count += 1
                x += step
            y += step
        return count

    def check(self):
        """KiCad's own design checks. Returns the report's faults, counted by kind."""
        pcbnew.ZONE_FILLER(self.b).Fill(self.b.Zones())
        pcbnew.SaveBoard(self.path + ".kicad_pcb", self.b)
        rpt = "/tmp/drc.txt"
        pcbnew.WriteDRCReport(self.b, rpt, pcbnew.EDA_UNITS_MILLIMETRES, True)
        text = open(rpt).read()
        kinds = {}
        for k in re.findall(r"^\[(\w+)\]", text, re.M):
            if k == "lib_footprint_issues":  # only says that this machine has no list of KiCad's own libraries
                continue
            kinds[k] = kinds.get(k, 0) + 1
        return kinds, text
