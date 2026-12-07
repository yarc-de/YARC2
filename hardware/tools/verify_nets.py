"""Vergleicht die von KiCad exportierte Netzliste mit tools/intended_nets.json.
Gestapelte (versteckte) Pins derselben Bauteile werden toleriert."""
import json, os, subprocess, sys
sys.path.insert(0, os.path.dirname(__file__))
from sexp import parse, findall, find
KC = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
here = os.path.dirname(os.path.abspath(__file__))
sch = os.path.join(here, "..", "kicad", "yarc-board.kicad_sch")
net = "/tmp/yarc_verify.net"
subprocess.run([KC, "sch", "export", "netlist", "--format", "kicadsexpr", "-o", net, sch], capture_output=True, check=True)
d = parse(open(net).read())[0]
actual = []
for n in findall(find(d, "nets"), "net"):
    nodes = frozenset((str(find(x, "ref")[1]), str(find(x, "pin")[1])) for x in findall(n, "node"))
    actual.append((str(find(n, "name")[1]), nodes))
want = {k: frozenset(map(tuple, v)) for k, v in json.load(open(os.path.join(here, "intended_nets.json"))).items()}
bad = 0
for k, v in want.items():
    hits = [(nm, a) for nm, a in actual if a & v]
    if len(hits) != 1:
        bad += 1; print("GETEILT/VERBUNDEN:", k, [h[0] for h in hits]); continue
    extra = hits[0][1] - v
    stacked = {(r, p) for r, p in extra if r in {x[0] for x in v}}
    if extra - stacked:
        bad += 1; print("ZUSAETZLICH in", k, sorted(extra - stacked))
print("OK" if bad == 0 else f"{bad} Abweichungen", f"- {len(want)} Netze geprueft")
