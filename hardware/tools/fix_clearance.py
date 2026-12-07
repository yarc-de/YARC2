"""
fix_clearance.py - Nacharbeit nach dem Autorouting

Freerouting rundet an 45-Grad-Ecken gelegentlich knapp unter den Mindestabstand
(z. B. 0,134 statt 0,150 mm). Dieses Skript liest den DRC-Bericht (JSON) und
verschmaelert die betroffenen Leiterbahn-Segmente auf das Fertigungsminimum
von 0,15 mm. Vias, die nur auf einer Lage angeschlossen sind, und Stummel mit offenem
Ende werden entfernt.
Danach werden die Zonen neu gefuellt und die Platine gespeichert.

Aufruf (KiCad-Python):  python3 fix_clearance.py <board.kicad_pcb> <drc.json>
"""
import json
import sys

import pcbnew

MIN_BREITE = pcbnew.FromMM(0.15)


def main(pcb_path, drc_path):
    board = pcbnew.LoadBoard(pcb_path)
    drc = json.load(open(drc_path))
    # UUIDs aller Leiterbahnen, die an einer Abstandsverletzung beteiligt sind
    ziele = {it["uuid"] for v in drc.get("violations", []) if v["type"] == "clearance"
             for it in v["items"] if it["description"].startswith("Track")}
    # Vias, die nur auf einer Lage angeschlossen sind (Reste aus Freerouting): entfernen
    lose = {it["uuid"] for v in drc.get("violations", []) if v["type"] == "via_dangling"
            for it in v["items"] if it["description"].startswith("Via")}
    # Leiterbahn-Stummel mit offenem Ende (Freerouting-Rest): entfernen
    lose |= {it["uuid"] for v in drc.get("violations", []) if v["type"] == "track_dangling"
             for it in v["items"] if it["description"].startswith("Track")}
    geaendert = 0
    entfernt = 0
    for t in list(board.GetTracks()):
        if t.GetClass() == "PCB_TRACK" and t.m_Uuid.AsString() in ziele and t.GetWidth() > MIN_BREITE:
            t.SetWidth(MIN_BREITE)
            geaendert += 1
        elif t.m_Uuid.AsString() in lose:
            board.Remove(t)
            entfernt += 1
    print("Lose Vias/Stummel entfernt:", entfernt)
    if geaendert or entfernt:
        pcbnew.ZONE_FILLER(board).Fill(board.Zones())
        board.Save(pcb_path)
    print("Abstand nachgebessert:", geaendert, "Segmente")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
