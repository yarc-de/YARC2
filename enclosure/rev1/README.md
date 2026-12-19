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
| `stl/YARC2.0_Unterteil.stl` | Unterteil mit Riegelzunge, Schriftzug „www.yarc.de“ unten |
| `stl/YARC2.0_Deckel.stl` | Deckel mit Displayfenster, Taster, Platinendomen, Servorahmen, Riegelführung und Jochführung, Schriftzug „YARC 2.0“ |
| `stl/YARC2.0_Abdeckplatte.stl` | Abdeckplatte über Platine und Akku |
| `stl/YARC2.0_Riegelstange.stl` | Riegelstange |
| `stl/YARC2.0_Joch.stl` | Joch, verbindet Kurbel und Riegelstange, mit Haken für die Jochführung |
| `stl/YARC2.0_Halteleiste.stl` | Halteleiste, schließt die Jochführung von unten |
| `stl/YARC2.0_Displayriegel.stl` | Displayriegel, hält das Display ohne Kleber |
| `stl/YARC2.0_Kurbel.stl` | Kurbel unter dem Servohorn |
| `stl/YARC2.0_Stiftkappe.stl` | Presskappe für den Scharnierstift |
| `stl/YARC2.0_Tasterschutzring.stl` | Schutzring um den Taster, wird in die Nut im Deckel geklebt |

Alle STL liegen in **Einbaulage** und müssen im Slicer zum Drucken gedreht werden.

**Druck:** PLA oder PETG, 3–4 Wandlinien. Der aktuelle Stand (17.12.2026) ist in PETG gedruckt und getestet. Empfohlen ist PETG, wenn die Box draußen in der Sonne oder im heißen Auto liegt: PLA wird ab etwa 55 °C weich. Unterteil mit dem Boden nach unten, Deckel mit der Deckelplatte nach unten. Die Scharnierösen von Unterteil und Deckel sind mit 45°-Keilen unterbaut und brauchen keine Stütze. Stütze nur unter der Schließzunge; in Orca am besten Support „manuell“ und dort aufmalen. PETG: 245/250 °C, Lüfter 10–40 %, Flussrate 0,95, Abstand der Stütze oben 0,3 mm.

**Zukaufteile:**
- Servo SG90 (Kunststoffgetriebe reicht, der Riegel trägt die Last)
- Stahlstift Ø 3 × 120 mm (Silberstahl oder Edelstahl) als Scharnierachse, läuft locker in Ø-3,5-Bohrungen
- 4 × Einschmelzmutter M3 (Ruthex) mit M3-Schrauben für die Platine
- 6 × M2-Blechschraube für die Abdeckplatte, 1 × M2 für das Joch, 2 × M2 × 6–8 für die Halteleiste, 1 × M2 × 6 für den Displayriegel, 2 kleine Blechschrauben für das Servohorn
- 4 × M2-Blechschraube für das GPS-Modul
- Display 1,3" SH1106 (I²C), Taster mit LED-Ring Ø 12 mm Einbau

**Montage des Riegels:** Servo mit Kurbel einbauen, Kurbel auf 90° stellen (Zapfen nach hinten), das Servokabel hinten durch den Durchbruch der Jochführung führen. Riegelstange von rechts durch beide Führungen schieben, Joch von unten aufsetzen (der Zapfen taucht in den Schlitz, der Haken in die Tasche der Jochführung), mit M2 verschrauben. Zuletzt die Halteleiste von unten mit 2 × M2 an die Wandenden schrauben.

**Montage des Displays:** Display schräg mit der Oberkante (Anschlussseite) unter die beiden Lippen an den oberen Eckwinkeln schieben und einklappen. Displayriegel leicht schräg mit der Zunge in die Wandtasche links schieben, rechts herunterklappen und mit M2 verschrauben. Am besten vor der Hauptplatine.

Einzelheiten und Maße: [`docs/Konzept.md`](../../docs/Konzept.md), Abschnitte 7a und 7b.

## English

Print files for the enclosure of board rev 1 (18650 cell, SG90 servo, external GPS module). Printed and tested with rev 1.

Outer size 150 × 100 × 70 mm, hinged lid. The servo drives a crank that slides a bolt through a tongue in the base.

Parts: base (`Unterteil`), lid (`Deckel`), cover plate (`Abdeckplatte`), bolt (`Riegelstange`), yoke (`Joch`), yoke retainer (`Halteleiste`), display clamp (`Displayriegel`), crank (`Kurbel`), hinge pin cap (`Stiftkappe`), button guard ring (`Tasterschutzring`). All STL files are in **assembly position**; rotate them in the slicer.

**Printing:** PLA or PETG, 3–4 walls. The current version (17 Dec 2026) is printed and tested in PETG. PETG is recommended if the box sits outdoors in the sun or in a hot car: PLA softens at around 55 °C. Base bottom-down, lid top-plate-down. The hinge knuckles of base and lid sit on 45° wedges and need no support; support only under the locking tongue.

**Hardware:** SG90 servo, steel pin Ø 3 × 120 mm for the hinge, 4 × M3 heat-set inserts (Ruthex) with M3 screws for the board, 6 × M2 self-tapping screws for the cover plate, 1 × M2 for the yoke, 2 × M2 × 6–8 for the yoke retainer, 1 × M2 × 6 for the display clamp, 2 small self-tapping screws for the servo horn, 4 × M2 self-tapping screws for the GPS module, 1.3" SH1106 I²C display, push button with LED ring (Ø 12 mm panel cut-out).

**Bolt assembly:** mount servo and crank, turn the crank to 90° (pin towards the back), slide the bolt in from the right through both guides, fit the yoke from below so the pin enters its slot and the hook enters the guide pocket, fix with an M2 screw, then screw the retainer to the guide from below. Display: slide its top edge under the two lips, fold it in, hook the clamp into the left wall pocket and screw it down on the right.

Details (German): [`docs/Konzept.md`](../../docs/Konzept.md), sections 7a and 7b.
