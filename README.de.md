# YARC 2.0 – Reverse-Geocaching-Box

[English](README.md) · **Deutsch**

**YARC** (Yet Another Reverse Cache) ist eine Reverse-Geocaching-Box: Die Kiste ist verschlossen und öffnet sich erst, wenn sie an einen bestimmten Ort gebracht wurde. Das Display zeigt nur die Entfernung zum Ziel, der Taster löst eine Prüfung aus, ein Antrieb entriegelt den Deckel. Abenteuer werden per Bluetooth von einer App übertragen.

Dieses Repository enthält alles für den Nachbau: Schaltung und Platine, Fertigungsdaten, Gehäuse zum Drucken und Firmware.

**Website:** [www.yarc.de](https://www.yarc.de) · [Die Box](https://www.yarc.de/box/) · [Die App](https://www.yarc.de/app/)

**App YARC:** kostenlos im [App Store](https://apps.apple.com/app/id6836803064) für iPhone und iPad und bei [Google Play](https://play.google.com/store/apps/details?id=de.yarc.yarc) für Android.

![YARC-Box](docs/fotos/box-1-schraeg-vorn.jpg)

| | | |
|---|---|---|
| ![Deckel von oben](docs/fotos/box-2-oben.jpg) | ![Scharnier](docs/fotos/box-3-scharnier.jpg) | ![Geöffnet](docs/fotos/box-4-offen.jpg) |
| Deckel mit Display und Taster | Scharnier hinten | geöffnet: Abdeckplatte, Servo und Riegel |

## Stand

| Teil | Stand |
|---|---|
| **Platine Rev 1** | gefertigt, alle Funktionen getestet. Eingefroren in [`hardware/rev1/`](hardware/rev1) mit Nacharbeitsliste |
| **Gehäuse Rev 1** | gedruckt und getestet: [`enclosure/rev1/`](enclosure/rev1) |
| **Box-Firmware** | läuft auf Rev 1: Spielablauf, GPS, Schloss, Bluetooth. Fertige Binärdateien unter [Releases](../../releases) |
| **Platine Rev 2** | in Arbeit, nicht gefertigt: [`hardware/kicad/`](hardware/kicad), Änderungen in [`Rev2-Aenderungen.md`](hardware/docs/Rev2-Aenderungen.md) |

## Inhalt

| Ordner | Inhalt |
|---|---|
| [`hardware/rev1/`](hardware/rev1) | Rev 1: KiCad-Projekt, Gerber, Bohrdaten, Stückliste, JLCPCB-Paket |
| [`hardware/kicad/`](hardware/kicad) | Rev 2 (in Arbeit), KiCad 10 |
| [`hardware/docs/`](hardware/docs) | Schaltpläne als PDF, Stücklisten, Bestellliste, Änderungen für Rev 2 |
| [`hardware/tools/`](hardware/tools) | Skripte zur Erzeugung von Schaltplan, Layout und Fertigungsdaten (aus `hardware/` aufrufen) |
| [`enclosure/rev1/`](enclosure/rev1) | Gehäuse für Rev 1: STL-Druckdateien, Zukaufteile, Montage |
| [`firmware/yarc_box/`](firmware/yarc_box) | Box-Firmware (ESP-IDF, C++) |
| [`firmware/yarc_testapp/`](firmware/yarc_testapp) | Test-App für die Inbetriebnahme der Platine |
| [`docs/`](docs) | [Hardware-Konzept](docs/Konzept.md), [Firmware-Konzept](docs/Firmware-Konzept.md), [Architektur](docs/Architektur.md), [BLE-Protokoll](docs/BLE-Protokoll.md), [Pinbelegung](docs/Pinbelegung.md) |

## Hardware Rev 1 auf einen Blick

![Platine](docs/YARC2.0_3D_iso.png)

- **ESP32-S3-WROOM-1-N16R8** (16 MB Flash, 8 MB PSRAM), USB-C zum Laden und Flashen
- **18650-Akku** mit Laderegler (TP4056) und Schutzschaltung (DW01A)
- **Selbsthaltung:** Einschalten über den Haupttaster, Ausschalten per Firmware, Ruhestrom im Aus < 10 µA
- **1,3"-OLED** (SH1106, I²C), **Taster mit LED-Ring**, **Piezo**
- **Servo SG90** über einen eigenen 5-V-Wandler, nur während der Bewegung eingeschaltet
- **GPS** extern (z. B. NEO-6M) über UART
- Platine 100 × 70 mm, 2 Lagen, bestückt bei JLCPCB

## Ausblick Rev 2

Kleinere Platine (80 × 65 mm), 14500-Akku im AA-Halter, GPS Quectel L76K mit Patch-Antenne auf der Platine, N20-Getriebemotor mit Endschaltern oder Servo direkt am Akku (kein 5-V-Wandler mehr), Display 1,3" oder 2,42" direkt aufgesteckt, alle LEDs SMD. Einzelheiten in [`hardware/docs/Rev2-Aenderungen.md`](hardware/docs/Rev2-Aenderungen.md).

## Firmware aufspielen

**Fertige Firmware:** Unter [Releases](../../releases) liegen die Binärdateien mit Anleitung (esptool).

**Selbst bauen** mit ESP-IDF v6.0.2, Ziel `esp32s3`:

```bash
cd firmware/yarc_box
idf.py set-target esp32s3
idf.py -p /dev/cu.usbmodem101 flash monitor
```

Für eine neue Platine zuerst die [Test-App](firmware/yarc_testapp/README.md) aufspielen; dort stehen auch Jumper und Nacharbeit.

## Eigene Hardware

Die Firmware läuft theoretisch auf jedem passenden ESP32-S3 mit der entsprechenden Peripherie, zum Beispiel auf einem Entwicklungsboard ESP32-S3-DevKitC-1-N16R8. Welcher Pin welche Aufgabe hat und welche Zusatzbeschaltung nötig ist, steht in [`docs/Pinbelegung.md`](docs/Pinbelegung.md).

## Eigene App

Die Box wird über Bluetooth Low Energy gesteuert, im Alltag mit der App [YARC](https://www.yarc.de/app/). Das Protokoll ist vollständig beschrieben: [`docs/BLE-Protokoll.md`](docs/BLE-Protokoll.md). Damit lässt sich eine eigene App oder ein eigenes Werkzeug schreiben.

## Werkzeuge

Schaltplan und Layout werden teilweise per Skript erzeugt (`hardware/tools/gen_yarc.py`, `hardware/tools/gen_pcb.py`). Für das automatische Routing wird [Freerouting](https://github.com/freerouting/freerouting) 2.5.0 unter `hardware/tools/freerouting/freerouting-2.5.0.jar` erwartet; es ist nicht enthalten.

## Lizenz

Nachbau und Weiterentwicklung sind ausdrücklich erwünscht, aber **nur nicht kommerziell**:

- **Software** (`firmware/`, `hardware/tools/`): [PolyForm Noncommercial 1.0.0](LICENSES/PolyForm-Noncommercial-1.0.0.md)
- **Hardware, Gehäuse, Doku und Fotos** (`hardware/`, `enclosure/`, `docs/`): [CC BY-NC-SA 4.0](LICENSES/CC-BY-NC-SA-4.0.txt)

Erlaubt ist zum Beispiel: eine Box für sich selbst bauen, verschenken, in Schulen, Vereinen und anderen gemeinnützigen Einrichtungen einsetzen, verändern und die Änderungen unter denselben Bedingungen weitergeben. Nicht erlaubt ist ohne eigene Vereinbarung: Boxen, Platinen, Bausätze, Gehäuse oder Firmware zu verkaufen oder das Projekt in einem kommerziellen Produkt oder Angebot zu nutzen.

**Kommerzielle Nutzung auf Anfrage:** Eine kommerzielle Lizenz ist möglich, Kontakt über [www.yarc.de](https://www.yarc.de).

Bibliotheken und Schriften von anderen behalten ihre eigenen Lizenzen. © 2026 yarc.de. Einzelheiten in [LICENSE](LICENSE).
