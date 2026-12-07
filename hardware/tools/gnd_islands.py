"""Findet GND-Gruppen, die nicht mit der Hauptmasse verbunden sind (Union-Find ueber Fuellungen, Pads, Vias, Bahnen)."""
import pcbnew
b = pcbnew.LoadBoard("kicad/yarc-board.kicad_pcb")
F, B = pcbnew.F_Cu, pcbnew.B_Cu
frag = {}
for z in b.Zones():
    if z.GetNetname() != "GND": continue
    L = z.GetLayer(); fp = z.GetFilledPolysList(L)
    for i in range(fp.OutlineCount()): frag[(L, i)] = fp.Outline(i)
parent = {k: k for k in frag}
def find(x):
    while parent[x] != x: parent[x] = parent[parent[x]]; x = parent[x]
    return x
def union(a, c): parent.setdefault(a, a); parent.setdefault(c, c); parent[find(a)] = find(c)
items = []
for p in b.GetPads():
    if p.GetNetname() != "GND": continue
    n = ("pad", p.GetParentFootprint().GetReference() + "." + p.GetNumber()); parent.setdefault(n, n)
    r = int(max(p.GetSize().x, p.GetSize().y) / 2 + pcbnew.FromMM(0.5))
    for k, ol in frag.items():
        if p.IsOnLayer(k[0]) and ol.Collide(p.GetPosition(), r): union(n, k)
    items.append((p.GetPosition(), n))
for t in b.GetTracks():
    if t.GetNetname() != "GND": continue
    n = ("t", t.m_Uuid.AsString()); parent.setdefault(n, n)
    if t.GetClass() == "PCB_VIA":
        for k, ol in frag.items():
            if ol.Collide(t.GetPosition(), int(t.GetWidth(k[0]) / 2 + pcbnew.FromMM(0.5))): union(n, k)
        items.append((t.GetPosition(), n))
    else:
        for q in (t.GetStart(), t.GetEnd()):
            for k, ol in frag.items():
                if k[0] == t.GetLayer() and ol.Collide(q, int(t.GetWidth() / 2 + pcbnew.FromMM(0.5))): union(n, k)
            items.append((q, n))
for i, (q, n) in enumerate(items):
    for q2, n2 in items[i + 1:]:
        if abs(q.x - q2.x) < pcbnew.FromMM(0.05) and abs(q.y - q2.y) < pcbnew.FromMM(0.05): union(n, n2)
groups = {}
for k in list(parent): groups.setdefault(find(k), []).append(k)
gs = sorted(groups.values(), key=len)
print("GND-Gruppen:", len(gs))
for g in gs[:-1]:
    pads = [k[1] for k in g if k[0] == "pad"]
    fr = [(b.GetLayerName(k[0]),) + tuple(round(pcbnew.ToMM(v) - 100, 1) for v in (frag[k].BBox().GetLeft(), frag[k].BBox().GetTop(), frag[k].BBox().GetRight(), frag[k].BBox().GetBottom())) for k in g if k in frag]
    print("  isoliert: Pads", pads, "Flaechen", fr)
