"""JLCPCB-Fertigungsdaten: BOM (Comment, Designator, Footprint, LCSC) und CPL (Designator, Mid X, Mid Y, Layer, Rotation).

Nur Bauteile mit LCSC-Nummer werden aufgenommen (THT-Teile, Testpunkte, Loetbruecken fehlen bewusst).
Drehkorrekturen nach den ueblichen JLC-Abweichungen der KiCad-Footprints; Teile mit unsicherer
Orientierung werden markiert und muessen in der JLC-Bestueckungsvorschau kontrolliert werden.
"""
import csv, io, os, re, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
KC = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
SCH = os.path.join(ROOT, "kicad", "yarc-board.kicad_sch")
PCB = os.path.join(ROOT, "kicad", "yarc-board.kicad_pcb")
OUT = os.path.join(ROOT, "fertigung", "rev2", "jlc")
os.makedirs(OUT, exist_ok=True)

# (Regex auf Footprint-Name, Korrektur in Grad)
ROT = [(r"^SOT-223", 180), (r"^SOT-23", 180), (r"^SOIC-", 270), (r"^D_SMA", 180)]
# Versatz des JLC-Bezugspunkts gegenueber dem KiCad-Footprint-Ursprung (Footprint-Koordinaten, KiCad: y nach unten)
# ESP32-S3-WROOM-1: JLC nutzt die Mitte des Pad-Feldes (Pads 1-40), KiCad die Gehaeusemitte inkl. Antenne.
OFFSET = {r"^ESP32-S3-WROOM-1": (0.0, 3.62),
          # HRO TYPE-C-31-M-12: JLC nutzt die Mitte des Pad-Feldes (1,46 mm Richtung Steckerrueckseite)
          r"^USB_C_Receptacle_HRO_TYPE-C-31-M-12": (0.0, -1.46)}
PRUEFEN = [r"^ESP32", r"^USB_C", r"^Buzzer", r"^D_SOD-123", r"^SW_Push", r"^L_"]

tmp_bom = os.path.join(OUT, "_bom.csv")
subprocess.run([KC, "sch", "export", "bom", "--fields", "Reference,Value,Footprint,LCSC",
                "--labels", "Ref,Value,Footprint,LCSC", "--group-by", "", "-o", tmp_bom, SCH],
               check=True, capture_output=True)
parts = {}
for row in csv.DictReader(open(tmp_bom, encoding="utf-8")):
    for ref in re.split(r"[ ,]+", row["Ref"].strip()):
        if ref:
            parts[ref] = row
os.remove(tmp_bom)

tmp_pos = os.path.join(OUT, "_pos.csv")
subprocess.run([KC, "pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both",
                "-o", tmp_pos, PCB], check=True, capture_output=True)
pos = {r["Ref"]: r for r in csv.DictReader(open(tmp_pos, encoding="utf-8"))}
os.remove(tmp_pos)

groups = {}
cpl = []
check = []
for ref, r in sorted(parts.items(), key=lambda kv: (kv[0].rstrip("0123456789"), int(re.sub(r"\D", "", kv[0]) or 0))):
    code = (r.get("LCSC") or "").strip()
    if not code:
        continue
    fp = r["Footprint"].split(":")[-1]
    g = groups.setdefault(code, {"Comment": r["Value"], "Footprint": fp, "refs": [], "vals": []})
    g["refs"].append(ref)
    if r["Value"] not in g["vals"]:
        g["vals"].append(r["Value"])
    g["Comment"] = "/".join(g["vals"])
    p = pos[ref]
    rot = float(p["Rot"])
    px, py = float(p["PosX"]), float(p["PosY"])
    for rx, (ox, oy) in OFFSET.items():
        if re.search(rx, fp):
            import math
            a_ = math.radians(rot)
            # Footprint-Versatz drehen (KiCad-Drehung gegen den Uhrzeigersinn) und ins Positionsdatei-System (y nach oben)
            dx = ox * math.cos(a_) + oy * math.sin(a_)
            dy = -ox * math.sin(a_) + oy * math.cos(a_)
            px, py = px + dx, py - dy
    for rx, corr in ROT:
        if re.search(rx, fp):
            rot = (rot + corr) % 360
            break
    if any(re.search(rx, fp) for rx in PRUEFEN):
        check.append(f"{ref} ({fp})")
    cpl.append({"Designator": ref, "Mid X": f'{px:.3f}mm', "Mid Y": f'{py:.3f}mm',
                "Layer": "Top" if p["Side"] == "top" else "Bottom", "Rotation": f"{rot:.0f}"})

with open(os.path.join(OUT, "yarc-board_BOM_JLC.csv"), "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
    for code, g in groups.items():
        w.writerow([g["Comment"], ",".join(g["refs"]), g["Footprint"], code])
with open(os.path.join(OUT, "yarc-board_CPL_JLC.csv"), "w", newline="", encoding="utf-8") as f:
    w = csv.DictWriter(f, fieldnames=["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    w.writeheader(); w.writerows(cpl)
print(f"BOM: {len(groups)} Positionen, {len(cpl)} Bauteile bestueckt")
print("In der JLC-Vorschau besonders pruefen:", ", ".join(check))
