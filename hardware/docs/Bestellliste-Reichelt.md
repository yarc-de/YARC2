# Bestellliste Reichelt – 3 Boxen + Reserve

Stand 25.11.2026, Grundlage `YARC2.0_BOM.csv` (Rev 1) und Konzept 4/4b. Alles, was JLCPCB bestückt, fehlt hier (siehe `rev1/fertigung/jlc/BESTELLUNG.md`).
Reichelt-Bestellnummern in `Code` sind aus der Stückliste übernommen; Angaben „Suchbegriff“ vor dem Bestellen im Shop prüfen.

## Steckverbinder

| Teil | je Box | Bestellen | Reichelt | Hinweis |
|---|---|---|---|---|
| JST-PH Stiftwanne 4-pol., 2,0 mm, stehend (B4B-PH-K-S) – J3 Taster | 1 | 5 | Suchbegriff „PH 4-pol stehend“ / B4B-PH-K-S | Platinenseite |
| JST-PH Stiftwanne 6-pol., 2,0 mm, stehend (B6B-PH-K-S) – J5 GPS | 1 | 5 | Suchbegriff „PH 6-pol stehend“ / B6B-PH-K-S | Platinenseite |
| JST-PH Buchsengehäuse 4-pol. (PHR-4) | 1 | 5 | Suchbegriff „PHR-4“ | Kabelseite Taster |
| JST-PH Buchsengehäuse 6-pol. (PHR-6) | 1 | 5 | Suchbegriff „PHR-6“ | Kabelseite GPS |
| JST-PH Crimpkontakte (SPH-002T-P0.5S) | 10 | 50 | Suchbegriff „SPH-002T“ | nur mit PH-Crimpzange; sonst stattdessen: |
| *Alternative:* fertig gecrimptes JST-PH-Kabel 4-pol. / 6-pol., ca. 15–20 cm | je 1 | je 5 | Suchbegriff „JST PH Kabel“ | ersetzt Gehäuse + Kontakte |
| Stiftleiste 1×40, gerade, RM 2,54 – J2 Servo (3), JP3 (2) | 5 Pins | 1 | `SL 1X40G 2,54` (prüfen) | abbrechen |
| Buchsenleiste 1×20, gerade, RM 2,54 – J4 OLED (4) | 4 Pins | 1 | `BL 1X20G 2,54` (prüfen) | statt Stiftleiste: OLED steckt direkt |
| Kurzschlussbrücke (Jumper) RM 2,54 – JP3 | 1 | 5 | Suchbegriff „Jumper 2,54“ | |

Servo MG90S: Gegenstück nicht nötig (Originalstecker passt auf J2).

## Schalter, Halter, Akku

| Teil | je Box | Bestellen | Reichelt | Hinweis |
|---|---|---|---|---|
| Taster mit LED-Ring, Schließer, Einbau Ø 12 mm | 1 | 4 | nicht bei Reichelt: [Amazon B09Q8F5JR3](https://www.amazon.de/dp/B09Q8F5JR3) | R25 (100 Ω) an die LED-Spannung der gekauften Ausführung anpassen |
| 18650-Halter MPD BH-18650-PC | 1 | 4 | `HALTER MPD6` | |
| Akku 18650 Li-Ion, ungeschützt, ≥ 3000 mAh (z. B. Samsung 35E) | 1 | 4 | Suchbegriff „18650 35E“ | ungeschützt, Schutz sitzt auf der Platine |

## Weitere Reichelt-Teile laut Stückliste (falls noch nicht bestellt)

| Teil | je Box | Bestellen | Reichelt |
|---|---|---|---|
| OLED 1,3" SH1106 I²C, weiß | 1 | 4 | `DEBO OLED2 1.3` |
| GPS Quectel L86-M33 | 1 | 4 | `QTL L86-M33` |
| LED 3 mm rot, Kingbright WP7104SRD – D1 | 1 | 5 | Suchbegriff „WP7104SRD“ |
| LED 3 mm grün, Kingbright WP7104SGD – D2 | 1 | 5 | Suchbegriff „WP7104SGD“ |

ESP32-S3-WROOM-1-N16R8 wird inzwischen von JLCPCB bestückt (Extended), nicht separat bestellen.
