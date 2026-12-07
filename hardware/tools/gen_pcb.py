"""YARC 2.0 - Platine erzeugen (Platzierung, Netze, Umriss, Masseflaechen).

Aufruf mit dem KiCad-Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 tools/gen_pcb.py [--route]
"""
import os, sys, json, subprocess
import pcbnew
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, find, findall

HERE = os.path.dirname(os.path.abspath(__file__))
PRJ = os.path.join(HERE, "..", "kicad")
PCB = os.path.join(PRJ, "yarc-board.kicad_pcb")
NET = os.path.join(HERE, "yarc.net")
FPDIR = "/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints/"
KC = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
OX, OY = 100.0, 100.0          # Platinenursprung (links oben) im KiCad-Blatt
W, H = 80.0, 65.0               # Rev 2: Platinengroesse in mm (Rev 1: 100 x 70)
MM = pcbnew.FromMM
PRJ_FP = os.path.join(PRJ, "lib")   # Projekt-Footprints (YARC.pretty)

# ---------------------------------------------------------------------------
# Rev 2 (06.12.2026): Seite F zeigt ins Gehaeuse (Bestueckung JLC), Seite B liegt am Deckel.
# Lage im Deckel (Draufsicht, Gehaeuse-Koordinaten): X = 146 - x, Y = 96,5 - y.
#   x = 0 (linke Kante in dieser Ansicht) liegt an der rechten Gehaeusewand: USB-C und Lade-LEDs.
#   y = 0 (Oberkante) liegt zum Scharnier.
# B: Display steckt direkt in J4 und liegt ueber dem Feld x 0-60, y 0-37,5. Patch AE1 unten rechts.
# F: Akku unter dem Display, ESP unten links (Antenne zur freien vorderen rechten Gehaeuseecke),
#    Stecker J6/J3 oben rechts (im Gehaeuse oben links, zur Mechanik hin frei).
# Feste Lage: Ref -> (x, y, Rotation, Seite)   Koordinaten relativ zur Platine (links oben, Blick auf F)
# ---------------------------------------------------------------------------
FIX = {
    "H1": (64.0, 3.5, 0, "F"), "H2": (64.0, 34.5, 0, "F"), "H3": (26.0, 61.5, 0, "F"), "H4": (50.0, 61.5, 0, "F"),
    "BT1": (4.0, 17.0, 0, "F"),                   # 14500 im AA-Halter unter dem Display, Pad 1 = + links
    "J4": (37.62, 3.0, 90, "B"),                  # Display-Buchse, Pin 1 rechts, Pins nach links; Display liegt ueber der Platine
    "AE1": (66.5, 51.5, 0, "B"),                  # Patch 25 x 25 auf der Deckelseite, unten rechts
    "J1": (2.2, 31.4, 270, "F"),                  # USB-C an der linken Kante (Gehaeuse: rechte Wand)
    "D1": (1.25, 2.5, 90, "F"), "D2": (1.25, 5.8, 90, "F"),   # Lade-LEDs seitlich abstrahlend, zur Gehaeusewand
    "U5": (12.0, 52.05, 180, "F"),                # ESP32, Antenne an der Unterkante
    "U9": (70.8, 44.3, 270, "F"),                 # L76K neben dem Speisestift
    "R56": (69.1, 51.5, 180, "F"), "C38": (71.1, 51.5, 0, "F"), "C39": (68.1, 53.2, 0, "F"),  # Pi-Glied am Speisestift
    "SW2": (34.0, 61.0, 0, "F"), "SW1": (42.0, 61.0, 0, "F"),   # BOOT/RESET unten, nahe am ESP
    "U8": (71.0, 6.5, 180, "F"),                  # DRV8837: Ausgaenge (Pins 1-4) zeigen zu J6
    "J6": (77.0, 3.0, 270, "F"),                  # Motor + Endschalter, JST XH 5-polig, rechte Kante oben
    "J3": (77.0, 19.0, 270, "F"),                 # Taster, JST XH 4-polig, darunter
    "J7": (77.0, 31.35, 0, "F"),                   # Servo, Stiftleiste 3-polig RM 2,54, darunter
}
# Kleinteile: Bereich (x0, y0, x1, y1) -> Teile in Reihenfolge, werden zeilenweise gepackt
ZONEN = [
    ((2.4, 0.3, 21.0, 8.0), ["F1", "Q11", "R36", "TP2", "R4", "R5"]),                 # Verpolschutz am Akku-Plus, LED-Vorwiderstaende
    ((21.2, 4.5, 38.8, 8.0), ["D8", "R46", "D9", "R47"]),                            # Status-LEDs (bei offener Box sichtbar)
    ((39.0, 0.3, 60.3, 8.0), ["JP1", "JP2", "R54", "R55", "C31", "C32", "C33", "C34", "C35"]),   # Display an J4 Pin 1/2
    ((8.0, 26.1, 30.0, 38.9), ["U1", "R1", "R2", "TP3", "U2", "D7", "C1", "C2", "C3", "R3", "TH1", "R35",
                               "R44", "R45", "R37"]),                                 # USB und Lader
    ((30.2, 26.1, 60.3, 38.9), ["D3", "JP3", "Q3", "Q10", "C17", "C25", "R8", "R33", "R34", "C5", "R17",
                                "Q12", "R38", "TP1", "TP6", "R28", "R23", "D6"]),   # Strompfad
    ((60.3, 8.4, 72.9, 30.8), ["U3", "Q1", "Q2", "C4", "R6", "R7", "TP7", "C26", "C27", "C28", "R48", "R49",
                               "R50", "R51", "R52", "R53", "C29", "C30", "Q9", "R25", "R26", "TP4"]),   # Schutz Akku-Minus, Motor, Endschalter, Taster-LED
    ((21.8, 39.3, 53.0, 57.8), ["U4", "C7", "C8", "TP5", "C10", "C11", "R16", "C12", "Q5", "Q4", "D4", "C16", "R14",
                                "R15", "R12", "R13", "R10", "C9", "R11", "C6", "R30", "R9"]),   # LDO, ESP-Abblockung, Ein/Aus-Logik
    ((53.2, 39.3, 65.4, 54.2), ["U7", "C19", "C20", "C36", "C37", "TP9", "Q13", "Q14", "R39", "R40", "R41",
                                "C24", "TP8"]),                                       # GPS-Versorgung, VBAT-Messung
    ((53.6, 54.6, 79.6, 64.7), ["BZ1", "Q8", "R24", "R27"]),
    ((67.6, 30.9, 75.15, 38.24), ["Q15", "R57", "Q16", "R58"]),                    # Servo-Schalter an J7
    ((76.0, 38.4, 79.6, 50.0), ["R59", "C40"]),                                    # Servo: Signal-R, Elko unter J7                       # Summer
]
LUECKE = 0.35   # Abstand zwischen Courtyards beim Packen
# Kupferfreie Zone unter der ESP-Antenne (beide Lagen) und Leitungsverbot auf B unter dem Patch
ANT_KEEPOUT = (2.0, 58.4, 22.0, 65.0)
PATCH_KEEPOUT = (53.5, 38.5, 79.6, 64.6)
DISPLAY_FELD = (0.0, 0.0, 60.0, 37.5)   # B-Seite unter dem Displaymodul (2,42"): nur J4, keine Bauteile
ESP_GND = (6.0, 43.5, 18.0, 57.0)       # B: kein Leiterbahn/Via unter dem ESP-Massepad

POWER_NETS = {"VBUS", "VBAT", "/Stromversorgung/SYS", "SYS_SW", "GND", "+3V3",
              "/Stromversorgung/CELL_P", "/Stromversorgung/CELL_N", "/Stromversorgung/CELL_RAW",
              "/Stromversorgung/PROT_MID", "/Peripherie/SERVO_V"}
KLEINTEILE = {"R", "C", "Q", "D", "F", "TH", "JP", "BZ", "L"}

# GND als Leiterbahnen mitrouten statt als Ebene: die B-Flaeche zerfaellt auf 2 Lagen sonst in Inseln
GND_ROUTEN = os.environ.get("GND_ROUTEN", "1") == "1"
if GND_ROUTEN:
    POWER_NETS.discard("GND")
MOTOR_NETS = {"/Peripherie/MOT_A", "/Peripherie/MOT_B"}   # 0,3 mm: passt zwischen die 0,5-mm-Pads des DRV8837


def load_netlist():
    d = parse(open(NET).read())[0]
    comps = {}
    for c in findall(find(d, "components"), "comp"):
        ref = str(find(c, "ref")[1])
        sp = find(c, "sheetpath")
        comps[ref] = dict(value=str(find(c, "value")[1]), fp=str(find(c, "footprint")[1]),
                          path=str(find(sp, "tstamps")[1]) + str(find(c, "tstamps")[1]))
    pinnet = {}
    nets = []
    for n in findall(find(d, "nets"), "net"):
        name = str(find(n, "name")[1])
        nets.append(name)
        for x in findall(n, "node"):
            pinnet[(str(find(x, "ref")[1]), str(find(x, "pin")[1]))] = name
    return comps, nets, pinnet


def write_project():
    """Netzklassen/Regeln in die .kicad_pro schreiben (Freerouting uebernimmt sie ueber die DSN)."""
    path = os.path.join(PRJ, "yarc-board.kicad_pro")
    try:
        pro = json.load(open(path))
    except Exception:
        pro = {}
    pro.setdefault("meta", {"filename": "yarc-board.kicad_pro", "version": 3})
    ns = pro.setdefault("net_settings", {})
    ns["meta"] = {"version": 4}
    ns["classes"] = [
        {"name": "Default", "clearance": 0.15, "track_width": 0.2, "via_diameter": 0.6, "via_drill": 0.3,
         "microvia_diameter": 0.3, "microvia_drill": 0.1, "diff_pair_width": 0.2, "diff_pair_gap": 0.25,
         "diff_pair_via_gap": 0.25, "wire_width": 6, "bus_width": 12, "line_style": 0, "pcb_color": "rgba(0, 0, 0, 0.000)",
         "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": 2147483647},
        {"name": "Power", "clearance": 0.15, "track_width": 0.5, "via_diameter": 0.7, "via_drill": 0.4,
         "microvia_diameter": 0.3, "microvia_drill": 0.1, "diff_pair_width": 0.2, "diff_pair_gap": 0.25,
         "diff_pair_via_gap": 0.25, "wire_width": 6, "bus_width": 12, "line_style": 0, "pcb_color": "rgba(0, 0, 0, 0.000)",
         "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": 0},
    ]
    ns["classes"].append(dict(ns["classes"][1], name="Motor", track_width=0.3, via_diameter=0.6, via_drill=0.3, priority=1))
    ns["netclass_patterns"] = ([{"netclass": "Power", "pattern": n} for n in sorted(POWER_NETS)]
                               + [{"netclass": "Motor", "pattern": n} for n in sorted(MOTOR_NETS | ({"GND"} if GND_ROUTEN else set()))])
    ns.setdefault("netclass_assignments", None)
    rules = pro.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {})
    rules.update({"min_clearance": 0.15, "min_track_width": 0.15, "min_hole_clearance": 0.18,
                  "min_hole_to_hole": 0.25, "min_through_hole_diameter": 0.3, "min_via_diameter": 0.5,
                  "min_via_annular_width": 0.1, "min_copper_edge_clearance": 0.3, "min_resolved_spokes": 1,
                  "min_text_height": 0.6})
    json.dump(pro, open(path, "w"), indent=2)


MODEL_OVERRIDE = {
    "F1": "${KICAD10_3DMODEL_DIR}/Resistor_SMD.3dshapes/R_1812_4532Metric.step",   # gleiches Gehaeuse 4,5 x 3,2 mm
}


def set_3d_model(fp, ref):
    path = MODEL_OVERRIDE.get(ref)
    if not path:
        return
    if path.startswith("${KIPRJMOD}") and not os.path.exists(path.replace("${KIPRJMOD}", PRJ)):
        return
    models = fp.Models()
    if len(models):
        m = models[0]
    else:
        m = pcbnew.FP_3DMODEL()
        models.append(m)
        m = fp.Models()[0]
    m.m_Filename = path


def kicad_running():
    r = subprocess.run(["pgrep", "-f", "KiCad.app/Contents/MacOS/(kicad|pcbnew|eeschema)$"], capture_output=True, text=True)
    return r.stdout.strip() != ""


def build():
    if kicad_running():
        raise SystemExit("KiCad ist geoeffnet - bitte schliessen, sonst ueberschreibt es die Projektdatei.")
    comps, nets, pinnet = load_netlist()
    gezont = [r for _, refs in ZONEN for r in refs]
    doppelt = {r for r in gezont if gezont.count(r) > 1} | (set(gezont) & set(FIX))
    missing = set(comps) - set(FIX) - set(gezont)
    extra = (set(FIX) | set(gezont)) - set(comps)
    if missing or extra or doppelt:
        raise SystemExit(f"Platzierung unvollstaendig. Fehlt: {sorted(missing)}  Unbekannt: {sorted(extra)}  Doppelt: {sorted(doppelt)}")
    write_project()
    open(PCB, "w").write('(kicad_pcb (version 20260206) (generator "pcbnew") (generator_version "10.0"))\n')
    board = pcbnew.LoadBoard(PCB)
    ds = board.GetDesignSettings()
    ds.m_MinClearance = MM(0.15)
    ds.m_MinThroughDrill = MM(0.3)
    ds.m_HoleClearance = MM(0.18)
    ds.m_HoleToHoleMin = MM(0.25)
    ds.m_CopperEdgeClearance = MM(0.3)
    board.SetCopperLayerCount(2)
    netinfo = {}
    for n in nets:
        ni = pcbnew.NETINFO_ITEM(board, n)
        board.Add(ni)
        netinfo[n] = ni
    fps = {}
    for ref, c in sorted(comps.items()):
        lib, name = c["fp"].split(":")
        fp = pcbnew.FootprintLoad((PRJ_FP if lib == "YARC" else FPDIR) + "/" * (lib == "YARC") + lib + ".pretty", name)
        fp.SetReference(ref)
        fp.SetValue(c["value"])
        rf = fp.Reference()
        rf.SetTextSize(pcbnew.VECTOR2I(MM(0.6), MM(0.6)))
        rf.SetTextThickness(MM(0.1))
        if ref.startswith(("H", "TP")) or ref in ("J3", "J4", "J6", "J7", "SW1", "SW2", "JP3", "AE1"):
            rf.SetVisible(False)   # ersetzt durch Klartext-Beschriftung
        elif ref.rstrip("0123456789") in KLEINTEILE | {"U"}:
            rf.SetLayer(pcbnew.F_Fab)   # 0603 zu dicht fuer Bestueckungsdruck: Name nur in der Bestueckungszeichnung
        fp.SetPath(pcbnew.KIID_PATH(c["path"]))
        if ref == "U5":
            # Espressif-Sperrflaeche (+-15 mm) passt nicht aufs Board; eigene Flaeche ANT_KEEPOUT ersetzt sie
            for z in list(fp.Zones()):
                fp.Remove(z)
        board.Add(fp)
        fps[ref] = fp
        set_3d_model(fp, ref)
        for pad in fp.Pads():
            if pad.GetDrillSize().x and pad.GetDrillSize().x < MM(0.3):
                # Thermal-Vias (ESP-Massepad, TP4056-EP) auf JLC-Standardbohrung anheben
                d_ = 0.4 if ref == "U5" else 0.3
                pad.SetDrillSize(pcbnew.VECTOR2I(MM(d_), MM(d_)))
                if pad.GetSize().x < MM(d_ + 0.3):
                    pad.SetSize(pcbnew.VECTOR2I(MM(d_ + 0.3), MM(d_ + 0.3)))
            n = pinnet.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(netinfo[n])
    for ref, (x, y, rot, side) in FIX.items():
        place(fps[ref], x, y, rot, side)
    # Bibliotheks-Courtyards zu gross (U5 mit Antennen-Freiraum, U9 Handloet-Pads): Koerper bzw. Pads + 0,25 mm
    ux, uy = FIX["U5"][0], FIX["U5"][1]
    set_courtyard(fps["U5"], ux - 9.25, uy - 13.0, ux + 9.25, uy + 13.0)
    kanten = []
    for pad in fps["U9"].Pads():
        b_ = pad.GetBoundingBox()
        kanten.append([pcbnew.ToMM(v) for v in (b_.GetLeft(), b_.GetTop(), b_.GetRight(), b_.GetBottom())])
    set_courtyard(fps["U9"], min(k[0] for k in kanten) - OX - 0.25, min(k[1] for k in kanten) - OY - 0.25,
                  max(k[2] for k in kanten) - OX + 0.25, max(k[3] for k in kanten) - OY + 0.25)
    ueberlauf = []
    for (x0, y0, x1, y1), refs in ZONEN:
        ueberlauf += pack(fps, refs, x0, y0, x1, y1)
    if ueberlauf:
        print("UEBERLAUF (passt nicht in seine Zone):", " ".join(ueberlauf))
    # R39 drehen: VBATM_G-Pad zeigt dann zu Q14 (sonst findet Freerouting keinen Weg)
    fps["R39"].SetOrientationDegrees(180)
    for g in list(fps["J1"].GraphicalItems()):   # Footprint-eigene Edge.Cuts entfernen
        if g.GetLayer() == pcbnew.Edge_Cuts:
            fps["J1"].Remove(g)
    pts = [(0, 0), (W, 0), (W, H), (0, H)]
    for (ax, ay), (bx, by) in zip(pts, pts[1:] + pts[:1]):
        seg = pcbnew.PCB_SHAPE(board)
        seg.SetShape(pcbnew.SHAPE_T_SEGMENT)
        seg.SetStart(pcbnew.VECTOR2I(MM(OX + ax), MM(OY + ay)))
        seg.SetEnd(pcbnew.VECTOR2I(MM(OX + bx), MM(OY + by)))
        seg.SetLayer(pcbnew.Edge_Cuts)
        seg.SetWidth(MM(0.1))
        board.Add(seg)
    if not GND_ROUTEN:
        add_gnd_zone(board, netinfo["GND"], pcbnew.B_Cu)   # Ebene fuer Freerouting (GND ueber Vias angebunden)
    # Regelflaechen: kein Kupfer unter der ESP-Antenne, keine Leitungen auf B unter dem Patch und dem ESP-Massepad
    rule_area(board, "Antenne_ESP", ANT_KEEPOUT, [pcbnew.F_Cu, pcbnew.B_Cu], tracks=True, vias=True, fill=True)
    rule_area(board, "GND_unter_Patch", PATCH_KEEPOUT, [pcbnew.B_Cu], tracks=True, vias=False, fill=False)
    rule_area(board, "GND_unter_ESP", ESP_GND, [pcbnew.B_Cu], tracks=True, vias=True, fill=False)
    add_silk_info(board, fps)
    silk_cleanup(fps)
    tb = board.GetTitleBlock()
    tb.SetTitle("YARC 2.0 - Hauptplatine")
    tb.SetRevision("2")
    tb.SetDate("2026-12-06")
    ds.m_TrackMinWidth = MM(0.15)
    board.Save(PCB)
    return board


def set_courtyard(fp, x0, y0, x1, y1):
    """Courtyard eines platzierten F-Footprints durch ein Rechteck (Board-Koordinaten) ersetzen."""
    for g in list(fp.GraphicalItems()):
        if g.GetLayer() == pcbnew.F_CrtYd:
            fp.Remove(g)
    r = pcbnew.PCB_SHAPE(fp, pcbnew.SHAPE_T_RECT)
    r.SetLayer(pcbnew.F_CrtYd)
    r.SetWidth(MM(0.05))
    r.SetStart(pcbnew.VECTOR2I(MM(OX + x0), MM(OY + y0)))
    r.SetEnd(pcbnew.VECTOR2I(MM(OX + x1), MM(OY + y1)))
    fp.Add(r)
    fp.BuildCourtyardCaches()


def place(fp, x, y, rot, side="F"):
    fp.SetPosition(pcbnew.VECTOR2I(MM(OX + x), MM(OY + y)))
    if side == "B" and not fp.IsFlipped():
        fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT if hasattr(pcbnew, "FLIP_DIRECTION_LEFT_RIGHT") else False)
    fp.SetOrientationDegrees(rot)


def crt_bbox(fp):
    layer = pcbnew.B_CrtYd if fp.IsFlipped() else pcbnew.F_CrtYd
    cy = fp.GetCourtyard(layer)
    bb = cy.BBox() if cy.OutlineCount() else fp.GetBoundingBox(False)
    return (pcbnew.ToMM(bb.GetLeft()) - OX, pcbnew.ToMM(bb.GetTop()) - OY,
            pcbnew.ToMM(bb.GetRight()) - OX, pcbnew.ToMM(bb.GetBottom()) - OY)


def pack(fps, refs, x0, y0, x1, y1):
    """Teile zeilenweise in den Bereich packen (links -> rechts, oben -> unten). Gibt nicht passende Refs zurueck."""
    cx, cy, row = x0, y0, 0.0
    rest = []
    for ref in refs:
        fp = fps[ref]
        opts = []
        for rot in (0, 90):
            place(fp, 0, 0, rot)
            l, t, r, b = crt_bbox(fp)
            opts.append((rot, l, t, r, b, r - l, b - t))
        # Querformat bevorzugen (spart Zeilenhoehe), sofern es in die Breite passt
        opts.sort(key=lambda o: (o[5] > x1 - x0 + 1e-6, o[6]))
        rot, l, t, r, b, w, h = opts[0]
        place(fp, 0, 0, rot)
        if cx + w > x1 + 1e-6:
            cx, cy, row = x0, cy + row + LUECKE, 0.0
        if cy + h > y1 + 1e-6:
            rest.append(ref)
            place(fp, x1 + 5, y1, rot)
            continue
        place(fp, cx - l, cy - t, rot)
        cx += w + LUECKE
        row = max(row, h)
    return rest


def rule_area(board, name, rect, layers, tracks, vias, fill):
    ra = pcbnew.ZONE(board)
    ra.SetIsRuleArea(True)
    ls = pcbnew.LSET()
    for L in layers:
        ls.AddLayer(L)
    ra.SetLayerSet(ls)
    ra.SetDoNotAllowTracks(tracks)
    ra.SetDoNotAllowVias(vias)
    ra.SetDoNotAllowPads(False)
    ra.SetDoNotAllowZoneFills(fill)
    ra.SetDoNotAllowFootprints(False)
    ra.SetZoneName(name)
    x0, y0, x1, y1 = rect
    ol = ra.Outline(); ol.NewOutline()
    for px, py in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
        ol.Append(MM(OX + px), MM(OY + py))
    board.Add(ra)


def silk_text(board, text, x, y, size, layer, mirrored=False, thick=0.15, bold=False, just=None, angle=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(text)
    t.SetLayer(layer)
    t.SetPosition(pcbnew.VECTOR2I(MM(OX + x), MM(OY + y)))
    t.SetTextSize(pcbnew.VECTOR2I(MM(size), MM(size)))
    t.SetTextThickness(MM(thick))
    t.SetBold(bold)
    if mirrored:
        t.SetMirrored(True)
    if just == "L":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    elif just == "R":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    if angle:
        t.SetTextAngleDegrees(angle)
    board.Add(t)


def pad_xy(fp, num):
    for p in fp.Pads():
        if p.GetNumber() == num:
            return pcbnew.ToMM(p.GetPosition().x) - OX, pcbnew.ToMM(p.GetPosition().y) - OY
    raise KeyError(num)


def silk_cleanup(fps):
    """Footprint-Silk, der am Platinenrand klebt (U5, J1) oder kollidiert (Pin-Ziffern der Loetbruecken), entfernen."""
    for ref, fp in fps.items():
        for g in list(fp.GraphicalItems()):
            if g.GetLayer() not in (pcbnew.F_SilkS, pcbnew.B_SilkS):
                continue
            bb = g.GetBoundingBox()
            am_rand = (pcbnew.ToMM(bb.GetTop()) - OY < 0.5 or pcbnew.ToMM(bb.GetLeft()) - OX < 0.5
                       or pcbnew.ToMM(bb.GetRight()) - OX > W - 0.5 or pcbnew.ToMM(bb.GetBottom()) - OY > H - 0.5)
            if am_rand or (ref in ("JP1", "JP2") and g.GetClass() == "PCB_TEXT"):
                fp.Remove(g)


def add_silk_info(board, fps):
    """Projektinfo und Pinbelegung der Stecker."""
    B, F = pcbnew.B_SilkS, pcbnew.F_SilkS
    # Deckelseite: freie Flaeche rechts vom Patch
    silk_text(board, "YARC 2.0", 37.5, 42.5, 3.0, B, mirrored=True, thick=0.45, bold=True)
    silk_text(board, "Reverse GeoCache  Rev 2", 37.5, 46.5, 1.2, B, mirrored=True, thick=0.2)
    silk_text(board, "© 2026 yarc.de", 37.5, 48.8, 1.2, B, mirrored=True, thick=0.2)
    silk_text(board, "2026-12-06", 37.5, 51.0, 1.0, B, mirrored=True, thick=0.15)
    def pins(ref, names, dx, dy, layer, size=0.7, just=None):
        for i, n in enumerate(names):
            x, y = pad_xy(fps[ref], str(i + 1))
            silk_text(board, n, x + dx, y + dy, size, layer, mirrored=(layer == B), thick=0.12, just=just)
    pins("J4", ["P1", "P2", "SCL", "SDA", "RES", "DC", "CS"], 0, 2.4, B, size=0.6)
    silk_text(board, "OLED", pad_xy(fps["J4"], "1")[0] + 3.4, pad_xy(fps["J4"], "1")[1], 0.8, B, mirrored=True, thick=0.12)
    # J6/J3: Gehaeuse-Aufdruck der Stecker belegt die F-Seite, Belegung daher auf der Deckelseite neben den Pins
    pins("J6", ["M1", "M2", "ZU", "AUF", "GND"], -1.4, 0, B, size=0.6, just="L")
    silk_text(board, "MOTOR", pad_xy(fps["J6"], "1")[0] - 1.4, pad_xy(fps["J6"], "1")[1] - 1.8, 0.7, B,
              mirrored=True, thick=0.12, just="L")
    pins("J3", ["SW", "GND", "L+", "L-"], -1.4, 0, B, size=0.6, just="L")
    silk_text(board, "TASTER", pad_xy(fps["J3"], "1")[0] - 1.4, pad_xy(fps["J3"], "1")[1] - 1.8, 0.7, B,
              mirrored=True, thick=0.12, just="L")
    pins("J7", ["GND", "V+", "SIG"], -1.4, 0, B, size=0.6, just="L")
    silk_text(board, "SERVO", pad_xy(fps["J7"], "1")[0] - 1.4, pad_xy(fps["J7"], "1")[1] - 1.8, 0.7, B,
              mirrored=True, thick=0.12, just="L")
    # JP3 sitzt eng zwischen D3/Q3 und C5/R17: Beschriftung auf der Deckelseite unter den Pins
    l, t, r, b = crt_bbox(fps["JP3"])
    silk_text(board, "USB-HALT", (l + r) / 2, b + 0.4, 0.7, B, mirrored=True, thick=0.12)
    for ref, txt in (("SW1", "RESET"), ("SW2", "BOOT")):
        l, t, r, b = crt_bbox(fps[ref])
        silk_text(board, txt, (l + r) / 2, t - 0.6, 0.7, F, thick=0.12)


def add_gnd_zone(board, gnd, layer):
    if True:
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetLocalClearance(MM(0.3))
        z.SetMinThickness(MM(0.25))
        z.SetThermalReliefGap(MM(0.4))
        z.SetThermalReliefSpokeWidth(MM(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        ol = z.Outline()
        ol.NewOutline()
        for px, py in ((0.3, 0.3), (W - 0.3, 0.3), (W - 0.3, H - 0.3), (0.3, H - 0.3)):
            ol.Append(MM(OX + px), MM(OY + py))
        board.Add(z)


def courtyard_check(board):
    """Courtyard-Ueberlappungen und Lage innerhalb der Platine pruefen (pro Seite)."""
    items = []
    for fp in board.GetFootprints():
        for layer in (pcbnew.F_CrtYd, pcbnew.B_CrtYd):
            cy = fp.GetCourtyard(layer)
            if cy.OutlineCount():
                bb = cy.BBox()
                if fp.GetReference() == "U5":   # Courtyard enthaelt die Antennen-Sperrflaeche ausserhalb: Modulkoerper nehmen
                    items.append(("U5", layer, FIX["U5"][0] - 9.25, FIX["U5"][1] - 13.0, FIX["U5"][0] + 9.25, FIX["U5"][1] + 13.0))
                    continue
                if fp.GetReference() == "U9":   # Handloet-Courtyard sehr gross: Pads + 0,8 mm nehmen
                    x, y = FIX["U9"][0], FIX["U9"][1]
                    items.append(("U9", layer, x - 5.2, y - 5.7, x + 5.2, y + 5.7))
                    continue
                items.append((fp.GetReference(), layer, pcbnew.ToMM(bb.GetLeft()) - OX, pcbnew.ToMM(bb.GetTop()) - OY,
                              pcbnew.ToMM(bb.GetRight()) - OX, pcbnew.ToMM(bb.GetBottom()) - OY))
    problems = []
    for i, a in enumerate(items):
        if a[2] < -0.01 or a[3] < -0.01 or a[4] > W + 0.01 or a[5] > H + 0.01:
            if not a[0].startswith(("J1", "U5", "D1", "D2")):
                problems.append(f"{a[0]} ragt ueber den Rand: {a[2:]} ")
        for b in items[i + 1:]:
            if a[1] != b[1]:
                continue
            if {a[0], b[0]} & {"R56", "C38", "C39"} and {a[0], b[0]} & {"U9"}:
                continue   # HF-Anpassung sitzt bewusst im Handloet-Courtyard des L76K, ausserhalb der Pads
            if a[2] < b[4] and b[2] < a[4] and a[3] < b[5] and b[3] < a[5]:
                problems.append(f"Ueberlappung {a[0]} / {b[0]}")
    return problems


def route(board):
    """DSN exportieren, mit Freerouting entflechten, SES zurueck importieren, Zonen fuellen."""
    work = os.path.join(HERE, "route")
    os.makedirs(work, exist_ok=True)
    dsn, ses = os.path.join(work, "yarc.dsn"), os.path.join(work, "yarc.ses")
    if os.path.exists(ses):
        os.remove(ses)
    ok = pcbnew.ExportSpecctraDSN(board, dsn)
    print("DSN exportiert:", ok)
    jar = os.path.join(HERE, "freerouting", "freerouting-2.5.0.jar")
    cmd = ["java", "-jar", jar, "-de", dsn, "-do", ses, "-mp", os.environ.get("FR_PASSES", "40"), "-l", "en", "--gui.enabled=false"]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=1500)
    tail = [l for l in (r.stdout + r.stderr).splitlines() if "INFO" in l or "WARN" in l or "ERROR" in l][-12:]
    print("\n".join(tail))
    if not os.path.exists(ses):
        raise SystemExit("Freerouting hat keine SES-Datei erzeugt")
    ok = pcbnew.ImportSpecctraSES(board, ses)
    print("SES importiert:", ok)
    for t in board.GetTracks():
        if t.GetClass() == "PCB_TRACK" and t.GetWidth() < MM(0.15):
            t.SetWidth(MM(0.15))   # Freerouting-Engstellen auf Fertigungsminimum anheben
        if t.GetClass() == "PCB_VIA" and (t.GetWidth(pcbnew.F_Cu) - t.GetDrill()) < MM(0.3):
            t.SetDrill(t.GetWidth(pcbnew.F_Cu) - MM(0.3))   # Restring >= 0,15 mm (JLC-Empfehlung)
    if GND_ROUTEN:
        add_gnd_zone(board, board.FindNet("GND"), pcbnew.B_Cu)
    add_gnd_zone(board, board.FindNet("GND"), pcbnew.F_Cu)
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    n, vias = add_stitching(board)
    filler.Fill(board.Zones())
    extra = fix_islands(board, filler)
    print("Stitching-Vias:", n, "+ Insel-Vias:", extra, "+ Verbinder-Vias:", join_components(board, filler))
    board.Save(PCB)


def _via_fits(polys_here, polys_other, x, y, r):
    import math
    pts = [(x, y)] + [(x + r * math.cos(a), y + r * math.sin(a)) for a in [i * math.pi / 6 for i in range(12)]]
    vec = [pcbnew.VECTOR2I(MM(px), MM(py)) for px, py in pts]
    return all(polys_here.Contains(v) for v in vec) and all(polys_other.Contains(v) for v in vec)


def fix_islands(board, filler, via_d=0.6, drill=0.3, rounds=3):
    """Kleine Massefuellungs-Inseln (wenige Vias) mit einem zusaetzlichen Via an die Gegenseite anbinden."""
    from pcbnew import SHAPE_POLY_SET
    gnd = board.FindNet("GND")
    added = 0
    r = via_d / 2 + 0.15
    for _ in range(rounds):
        zones = {z.GetLayer(): z for z in board.Zones() if z.GetNetname() == "GND"}
        drills = [(t.GetPosition().x, t.GetPosition().y) for t in board.GetTracks() if t.GetClass() == "PCB_VIA"]
        drills += [(p.GetPosition().x, p.GetPosition().y) for p in board.GetPads() if p.GetDrillSize().x > 0]
        new = 0
        for L, z in zones.items():
            other = zones[pcbnew.B_Cu if L == pcbnew.F_Cu else pcbnew.F_Cu].GetFilledPolysList(
                pcbnew.B_Cu if L == pcbnew.F_Cu else pcbnew.F_Cu)
            fp = z.GetFilledPolysList(L)
            for i in range(fp.OutlineCount()):
                ol = fp.Outline(i)
                nvia = sum(1 for dx, dy in drills if ol.PointInside(pcbnew.VECTOR2I(dx, dy)))
                if nvia >= 3:
                    continue
                single = SHAPE_POLY_SET()
                single.AddOutline(ol)
                for h in range(fp.HoleCount(i)):
                    single.AddHole(fp.Hole(i, h))
                bb = ol.BBox()
                x0, y0, x1, y1 = (pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop()),
                                  pcbnew.ToMM(bb.GetRight()), pcbnew.ToMM(bb.GetBottom()))
                done = False
                yy = y0 + r
                while yy < y1 - r and not done:
                    xx = x0 + r
                    while xx < x1 - r and not done:
                        far = all((MM(xx) - dx) ** 2 + (MM(yy) - dy) ** 2 > MM(1.0) ** 2 for dx, dy in drills)
                        inko = any(z.Outline().Contains(pcbnew.VECTOR2I(MM(xx), MM(yy))) for z in board.Zones()
                                   if z.GetIsRuleArea() and z.GetDoNotAllowVias())
                        if far and not inko and _via_fits(single, other, xx, yy, r):
                            v = pcbnew.PCB_VIA(board)
                            v.SetPosition(pcbnew.VECTOR2I(MM(xx), MM(yy)))
                            v.SetWidth(MM(via_d))
                            v.SetDrill(MM(drill))
                            v.SetNet(gnd)
                            board.Add(v)
                            drills.append((MM(xx), MM(yy)))
                            new += 1
                            done = True
                        xx += 0.4
                    yy += 0.4
        added += new
        if not new:
            break
        filler.Fill(board.Zones())
    return added


def gnd_components(board):
    """Zusammenhaengende GND-Teile (Pads, Vias, Leiterbahnen, Fuellungsinseln) per Union-Find bestimmen.
    Liefert Liste von Komponenten, je Liste der Inseln (Lage, SHAPE_POLY_SET); groesste zuerst."""
    LAY = (pcbnew.F_Cu, pcbnew.B_Cu)
    par = {}

    def f(a):
        while par.setdefault(a, a) != a:
            a = par[a]
        return a

    def u(a, b):
        par[f(a)] = f(b)

    nodes = []   # (schluessel, lage, pruefpunkte, objekt)
    for t in board.GetTracks():
        if t.GetNetname() != "GND":
            continue
        if t.GetClass() == "PCB_VIA":
            for L in LAY:
                nodes.append((("v", id(t)), L, [t.GetPosition()], t))
        else:
            nodes.append((("t", id(t)), t.GetLayer(), [t.GetStart(), t.GetEnd()], t))
    for p in board.GetPads():
        if p.GetNetname() != "GND":
            continue
        for L in LAY:
            if p.IsOnLayer(L):
                c = p.GetPosition()
                sz = p.GetSize(L)
                r = max(sz.x, sz.y) // 2 + MM(0.75)   # hinter dem Thermal-Spalt
                ring = [c] + [pcbnew.VECTOR2I(int(c.x + dx * r), int(c.y + dy * r))
                              for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7))]
                nodes.append((("p", id(p)), L, ring, p))
    islands = []
    for z in board.Zones():
        if z.GetIsRuleArea() or z.GetNetname() != "GND":
            continue
        for L in LAY:
            if not z.IsOnLayer(L):
                continue
            ps = z.GetFilledPolysList(L)
            for i in range(ps.OutlineCount()):
                single = pcbnew.SHAPE_POLY_SET()
                single.AddOutline(ps.Outline(i))
                for h in range(ps.HoleCount(i)):
                    single.AddHole(ps.Hole(i, h))
                islands.append((("z", L, i, id(z)), L, single))
    for n in nodes:
        f(n[0])
    for a in nodes:
        for b in nodes:
            if a is not b and a[1] == b[1] and b[3].HitTest(a[2][0], 1000):
                u(a[0], b[0])
    for k, L, single in islands:
        f(k)
        for n in nodes:
            if n[1] == L and any(single.Contains(pt) for pt in n[2]):
                u(k, n[0])
    comp = {}
    for k, L, single in islands:
        comp.setdefault(f(k), {"inseln": [], "teile": 0})["inseln"].append((L, single))
    for n in nodes:
        comp.setdefault(f(n[0]), {"inseln": [], "teile": 0})["teile"] += 1
    # leere Inseln (ohne Pad/Via/Bahn) zaehlen nicht als abgetrennte Masse
    cs = [c for c in comp.values() if c["teile"]]
    return sorted(cs, key=lambda c: c["teile"], reverse=True)


def join_components(board, filler, via_d=0.6, drill=0.3, rounds=6):
    """Abgetrennte GND-Teile ueber ein Via an die Hauptmasse der Gegenlage anschliessen."""
    r = via_d / 2 + 0.15
    gnd = board.FindNet("GND")
    keep = [z.Outline() for z in board.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]
    added = 0
    for _ in range(rounds):
        cs = gnd_components(board)
        if len(cs) <= 1:
            break
        main = {L: [s for l2, s in cs[0]["inseln"] if l2 == L] for L in (pcbnew.F_Cu, pcbnew.B_Cu)}
        drills = [(t.GetPosition().x, t.GetPosition().y) for t in board.GetTracks() if t.GetClass() == "PCB_VIA"]
        drills += [(p.GetPosition().x, p.GetPosition().y) for p in board.GetPads() if p.GetDrillSize().x > 0]
        new = 0
        for c in cs[1:]:
            done = False
            for L, single in c["inseln"]:
                other = pcbnew.B_Cu if L == pcbnew.F_Cu else pcbnew.F_Cu
                for m in main[other]:
                    bb = single.BBox()
                    mb = m.BBox()
                    x0 = pcbnew.ToMM(max(bb.GetLeft(), mb.GetLeft())); x1 = pcbnew.ToMM(min(bb.GetRight(), mb.GetRight()))
                    y0 = pcbnew.ToMM(max(bb.GetTop(), mb.GetTop())); y1 = pcbnew.ToMM(min(bb.GetBottom(), mb.GetBottom()))
                    yy = y0 + r
                    while yy < y1 - r and not done:
                        xx = x0 + r
                        while xx < x1 - r and not done:
                            pt = pcbnew.VECTOR2I(MM(xx), MM(yy))
                            if (all((pt.x - dx) ** 2 + (pt.y - dy) ** 2 > MM(0.9) ** 2 for dx, dy in drills)
                                    and not any(k.Contains(pt) for k in keep) and _via_fits(single, m, xx, yy, r)):
                                v = pcbnew.PCB_VIA(board)
                                v.SetPosition(pt)
                                v.SetWidth(MM(via_d))
                                v.SetDrill(MM(drill))
                                v.SetNet(gnd)
                                board.Add(v)
                                drills.append((pt.x, pt.y))
                                new += 1
                                done = True
                            xx += 0.3
                        yy += 0.3
                    if done:
                        break
                if done:
                    break
        added += new
        if not new:
            break
        filler.Fill(board.Zones())
    rest = gnd_components(board)
    for c in rest[1:]:
        bb = c["inseln"][0][1].BBox() if c["inseln"] else None
        print("GND abgetrennt:", c["teile"], "Teile",
              [round(pcbnew.ToMM(v) - o, 1) for v, o in ((bb.GetLeft(), OX), (bb.GetTop(), OY), (bb.GetRight(), OX), (bb.GetBottom(), OY))] if bb else "")
    return added


def prune_stitching(board, vias, filler):
    """Stitching-Vias entfernen, die in einer Massefuellungs-Insel ohne weitere GND-Verbindung sitzen."""
    removed = 0
    for _ in range(4):
        gnd_items = [(p.GetPosition(), p.IsOnLayer(pcbnew.F_Cu), p.IsOnLayer(pcbnew.B_Cu)) for p in board.GetPads()
                     if p.GetNetname() == "GND"]
        gnd_items += [(t.GetPosition(), True, True) for t in board.GetTracks()
                      if t.GetNetname() == "GND" and t.GetClass() == "PCB_VIA"]
        gnd_tracks = [t for t in board.GetTracks() if t.GetNetname() == "GND" and t.GetClass() == "PCB_TRACK"]
        kill = {}
        for z in board.Zones():
            if z.GetNetname() != "GND":
                continue
            L = z.GetLayer()
            fp = z.GetFilledPolysList(L)
            for i in range(fp.OutlineCount()):
                ol = fp.Outline(i)
                inside = [pos for pos, f, bk in gnd_items if (f if L == pcbnew.F_Cu else bk) and ol.PointInside(pos)]
                has_track = any(t.GetLayer() == L and (ol.PointInside(t.GetStart()) or ol.PointInside(t.GetEnd()))
                                for t in gnd_tracks)
                if len(inside) <= 1 and not has_track:
                    for v in vias:
                        if id(v) not in kill and ol.PointInside(v.GetPosition()):
                            kill[id(v)] = v
        if not kill:
            break
        for v in kill.values():
            board.Remove(v)
            vias[:] = [w for w in vias if w is not v]
            removed += 1
        filler.Fill(board.Zones())
    return removed


def add_stitching(board, pitch=4.0, via_d=0.6, drill=0.3):
    """GND-Vias im Raster dort setzen, wo oben UND unten Massefuellung liegt (mit Sicherheitsabstand)."""
    import math
    gnd = board.FindNet("GND")
    zones = {z.GetLayer(): z for z in board.Zones() if z.GetNetname() == "GND" and not z.GetIsRuleArea()}
    polys = {l: z.GetFilledPolysList(l) for l, z in zones.items()}
    existing = [(pcbnew.ToMM(t.GetPosition().x), pcbnew.ToMM(t.GetPosition().y)) for t in board.GetTracks()
                if t.GetClass() == "PCB_VIA"]
    # Bohrungen von Pads (z. B. Thermal-Vias unter dem ESP) ebenfalls meiden
    existing += [(pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)) for p in board.GetPads()
                 if p.GetDrillSize().x > 0]
    r = via_d / 2 + 0.2
    keepouts = [z.Outline() for z in board.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]
    count = 0
    added = []
    y = OY + 2.0
    while y < OY + H - 1.5:
        x = OX + 2.0
        while x < OX + W - 1.5:
            pts = [(x, y)] + [(x + r * math.cos(a), y + r * math.sin(a)) for a in [i * math.pi / 4 for i in range(8)]]
            ok = all(all(polys[l].Contains(pcbnew.VECTOR2I(MM(px), MM(py))) for px, py in pts) for l in polys)
            if ok and any(k.Contains(pcbnew.VECTOR2I(MM(px), MM(py))) for k in keepouts for px, py in pts):
                ok = False
            if ok and all((x - ex) ** 2 + (y - ey) ** 2 > 2.0 ** 2 for ex, ey in existing):
                v = pcbnew.PCB_VIA(board)
                v.SetPosition(pcbnew.VECTOR2I(MM(x), MM(y)))
                v.SetWidth(MM(via_d))
                v.SetDrill(MM(drill))
                v.SetNet(gnd)
                board.Add(v)
                added.append(v)
                existing.append((x, y))
                count += 1
            x += pitch
        y += pitch
    return count, added


def silk_neu(path):
    """Beschriftung einer bereits gerouteten Platine neu aufbauen (Kupfer bleibt unveraendert)."""
    import shutil
    write_project()   # Regeln stehen in der .kicad_pro neben der Platine: nur dort laden und speichern
    if os.path.abspath(path) != os.path.abspath(PCB):
        shutil.copyfile(path, PCB)
    board = pcbnew.LoadBoard(PCB)
    refs = [f.GetReference() for f in board.GetFootprints()]
    fps = {r: board.FindFootprintByReference(r) for r in refs}   # GetFootprints() liefert nur kurzlebige Proxys
    alt = {d.m_Uuid.AsString() for d in board.GetDrawings()
           if d.GetClass() == "PCB_TEXT" and d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS)}
    for ref, fp in fps.items():
        if fp.Reference().IsVisible() and ref.rstrip("0123456789") in KLEINTEILE | {"U"}:
            fp.Reference().SetLayer(pcbnew.B_Fab if fp.IsFlipped() else pcbnew.F_Fab)
    add_silk_info(board, fps)
    silk_cleanup(fps)
    # erst ganz am Ende entfernen: Board.Remove() macht die SWIG-Proxys der Footprints unbrauchbar
    for d in list(board.GetDrawings()):
        if d.m_Uuid.AsString() in alt:
            board.Remove(d)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(PCB)


if __name__ == "__main__" and "--silk-neu" in sys.argv:
    silk_neu(sys.argv[sys.argv.index("--silk-neu") + 1])
    sys.exit(0)

if __name__ == "__main__":
    b = build()
    if "--route" in sys.argv:
        route(b)
    probs = courtyard_check(b)
    print("\n".join(probs) if probs else "Keine Courtyard-Kollisionen (BBox-Pruefung)")
