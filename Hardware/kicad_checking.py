"""Shared by the boards' connection checks: exports a .kicad_sch to a list of connections and tests it."""
import os, re, subprocess, sys, tempfile

FPS = os.environ.get("KICAD_FOOTPRINTS", "/usr/share/kicad/footprints")
bad = []
def check(ok, what):
    print(("ok    " if ok else "WRONG ") + what)
    if not ok:
        bad.append(what)

nets, where, parts = {}, {}, {}
source = [""]
def load(path):
    source[0] = path
    tmp = tempfile.mktemp(suffix=".net")
    subprocess.run(["kicad-cli", "sch", "export", "netlist", f"{path}", "-o", tmp], check=True, stdout=subprocess.DEVNULL)
    text = open(tmp).read()
    for chunk in text[text.index("(nets"):].split("(net (code")[1:]:
        name = re.search(r'\(name "([^"]*)"', chunk).group(1).lstrip("/")
        nodes = re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"', chunk)
        nets[name] = set(nodes)
        for n in nodes:
            where[n] = name
    for chunk in text[text.index("(components"):text.index("(libparts")].split("(comp (ref ")[1:]:
        fp = re.search(r'\(footprint "([^"]*)"', chunk)
        parts[chunk.split('"')[1]] = (re.search(r'\(value "([^"]*)"', chunk).group(1), fp.group(1) if fp else "")

def through(node, only="R"):
    """What a pin reaches on the other side of its two-legged parts."""
    out = set()
    for ref, p in nets[where[node]]:
        if ref[0] == only and p in "12":
            out.add(where[(ref, "2" if p == "1" else "1")])
    return out

def finish():
    print("-- parts")
    missing = [r for r, (v, f) in parts.items() if not f and r[0] != "#"]
    check(not missing, f"every part has a footprint {missing}")
    for r, (v, f) in sorted(parts.items()):
        lib, name = f.split(":")
        if lib == "Pedal":
            print(f"note  {r}: footprint {name} is drawn with the board layout")
            continue
        path = f"{FPS}/{lib}.pretty/{name}.kicad_mod"
        if not os.path.exists(path):
            check(False, f"{r}: no footprint {f}"); continue
        pads = set(re.findall(r'\(pad "?([^" ]+)"?', open(path).read()))
        want = {p for (ref, p) in where if ref == r}
        if not want <= pads:
            check(False, f"{r}: pins {want - pads} are not on {name}")
    sch = open(source[0]).read()
    for r in parts:  # a wire drawn straight through a part would show up as both its legs joined
        legs = [where[n] for n in where if n[0] == r]
        if len(legs) == 2 and legs[0] == legs[1]:
            check(False, f"{r}: both legs are joined together")
    lonely = [x for x in nets.values() if len(x) < 2]
    check(len(lonely) == sch.count("(no_connect"), f"the only unconnected pins are the {len(lonely)} marked with a cross")
    print(f"\n{len(parts)} parts, {len(nets)} connections, {len(bad)} wrong")
    sys.exit(bool(bad))
