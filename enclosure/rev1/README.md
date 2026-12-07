# Gehäuse für Platine Rev 1 / Enclosure for board rev 1

[Deutsch](#deutsch) · [English](#english)

| | |
|---|---|
| ![Gedruckt / printed](../../docs/fotos/box-3-scharnier.jpg) | ![Geöffnet / open](../../docs/fotos/box-4-offen.jpg) |

## Deutsch

Druckdateien für das Gehäuse der Platine Rev 1 (18650-Akku, Servo SG90, externes GPS-Modul). Gedruckt und mit Rev 1 getestet.

Außenmaße 150 × 100 × 70 mm, Deckel mit Scharnier. Der Servo schiebt über eine Kurbel einen Riegel durch eine Zunge im Unterteil.

| Datei | Teil |
|---|---|
| `stl/YARC2.0_Unterteil.stl` | Unterteil mit Riegelzunge |
| `stl/YARC2.0_Deckel.stl` | Deckel mit Displayfenster, Taster, Platinendomen, Servorahmen und Riegelführung |
| `stl/YARC2.0_Abdeckplatte.stl` | Abdeckplatte über Platine und Akku |
| `stl/YARC2.0_Riegelstange.stl` | Riegelstange |
| `stl/YARC2.0_Joch.stl` | Joch, verbindet Kurbel und Riegelstange |
| `stl/YARC2.0_Kurbel.stl` | Kurbel unter dem Servohorn |
| `stl/YARC2.0_Stiftkappe.stl` | Presskappe für den Scharnierstift |
| `stl/YARC2.0_Tasterschutzring.stl` | Schutzring um den Taster (aufkleben) |

Alle STL liegen in **Einbaulage** und müssen im Slicer zum Drucken gedreht werden.

**Druck:** PETG, 3–4 Wandlinien. Unterteil mit dem Boden nach unten, Deckel mit der Deckelplatte nach unten, Stütze nur unter den Scharnierösen.

**Zukaufteile:**
- Servo SG90 (Kunststoffgetriebe reicht, der Riegel trägt die Last)
- Stahlstift Ø 3 × 120 mm (Silberstahl oder Edelstahl) als Scharnierachse
- 4 × Einschmelzmutter M3 (Ruthex) mit M3-Schrauben für die Platine
- 6 × M2-Blechschraube für die Abdeckplatte, 1 × M2 für das Joch, 2 kleine Blechschrauben für das Servohorn
- 4 × M2-Blechschraube für das GPS-Modul
- Display 1,3" SH1106 (I²C), Taster mit LED-Ring Ø 12 mm Einbau

**Montage des Riegels:** Servo mit Kurbel einbauen, Kurbel auf 90° stellen (Zapfen nach hinten), Riegelstange von rechts durch beide Führungen schieben, Joch von unten aufsetzen (der Zapfen taucht in den Schlitz), mit M2 verschrauben.

**Notöffnung:** Büroklammer ins Notloch rechts am Scharnier, Stift nach links herausdrücken (die Kappe springt ab), Deckel an der Scharnierseite abheben.

Einzelheiten und Maße: [`docs/Konzept.md`](../../docs/Konzept.md), Abschnitte 7a und 7b.

## English

Print files for the enclosure of board rev 1 (18650 cell, SG90 servo, external GPS module). Printed and tested with rev 1.

Outer size 150 × 100 × 70 mm, hinged lid. The servo drives a crank that slides a bolt through a tongue in the base.

Parts: base (`Unterteil`), lid (`Deckel`), cover plate (`Abdeckplatte`), bolt (`Riegelstange`), yoke (`Joch`), crank (`Kurbel`), hinge pin cap (`Stiftkappe`), button guard ring (`Tasterschutzring`). All STL files are in **assembly position**; rotate them in the slicer.

**Printing:** PETG, 3–4 walls. Base bottom-down, lid top-plate-down, supports only under the hinge knuckles.

**Hardware:** SG90 servo, steel pin Ø 3 × 120 mm for the hinge, 4 × M3 heat-set inserts (Ruthex) with M3 screws for the board, 6 × M2 self-tapping screws for the cover plate, 1 × M2 for the yoke, 2 small self-tapping screws for the servo horn, 4 × M2 self-tapping screws for the GPS module, 1.3" SH1106 I²C display, push button with LED ring (Ø 12 mm panel cut-out).

**Bolt assembly:** mount servo and crank, turn the crank to 90° (pin towards the back), slide the bolt in from the right through both guides, fit the yoke from below so the pin enters its slot, fix with an M2 screw.

**Emergency opening:** push a paper clip into the small hole at the right end of the hinge, push the pin out to the left (the cap pops off), lift the lid at the hinge side.

Details (German): [`docs/Konzept.md`](../../docs/Konzept.md), sections 7a and 7b.
