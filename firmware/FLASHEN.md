# Firmware aufspielen / Flashing the firmware

[Deutsch](#deutsch) · [English](#english)

## Deutsch

Jedes [Release](../../../releases) enthält zwei fertige Firmware-Dateien für Platine Rev 1 (ESP32-S3, 16 MB Flash):

| Datei | Wofür | Adresse |
|---|---|---|
| `yarc_box-<version>-rev1.bin` | Box-Firmware (Spiel, GPS, Schloss, Bluetooth) | `0x0` |
| `yarc_testapp-rev1.bin` | Test-App für die Inbetriebnahme einer neuen Platine | `0x0` |

Beide Dateien sind vollständige Abbilder (Bootloader, Partitionstabelle, Programm) und werden immer an Adresse **0x0** geschrieben. `SHA256SUMS.txt` enthält die Prüfsummen. Die Einzeldateien für eigene Werkzeuge liegen in `einzeln/` mit `flash_args`.

### Vorbereitung

1. **Jumper JP3 („USB-Halt“) stecken.** Dann hält USB die Platine eingeschaltet, auch beim Flashen. Ohne JP3 den Haupttaster während des ganzen Vorgangs gedrückt halten.
2. Platine per USB-C anschließen (Kabel mit Datenleitungen). Der ESP32-S3 meldet sich als `/dev/cu.usbmodem…` (macOS), `/dev/ttyACM0` (Linux) oder `COMx` (Windows).
3. Erscheint kein Port: **BOOT (SW2)** halten, **RESET (SW1)** kurz drücken, BOOT loslassen. Nach dem Flashen einmal RESET drücken.

### Variante A: im Browser (Chrome oder Edge)

1. [ESP Tool von Espressif](https://espressif.github.io/esptool-js/) öffnen, Baudrate 921600, **Connect**, Port wählen.
2. Bei einer neuen Platine oder einem Wechsel zwischen Test-App und Box-Firmware: **Erase Flash**.
3. Flash Address `0x0`, Datei wählen, **Program**.
4. **Disconnect**, RESET drücken oder USB neu stecken.

### Variante B: esptool (Kommandozeile)

```bash
pip install esptool
```

Erstinstallation oder Wechsel von der Test-App (löscht Einstellungen, Abenteuer und Protokoll):

```bash
esptool --chip esp32s3 -p /dev/cu.usbmodem101 erase-flash
```

```bash
esptool --chip esp32s3 -p /dev/cu.usbmodem101 -b 921600 write-flash 0x0 yarc_box-0.5.6-rev1.bin
```

**Update** der Box-Firmware: nur den zweiten Befehl ausführen. Einstellungen, Kopplungen, Abenteuer und Protokoll bleiben erhalten.

Ältere esptool-Versionen (v4) schreiben die Befehle mit Unterstrich und heißen `esptool.py`: `erase_flash`, `write_flash`.

### Variante C: selbst bauen

ESP-IDF v6.0.2, siehe [`yarc_box/README.md`](yarc_box/README.md) und [`yarc_testapp/README.md`](yarc_testapp/README.md).

### Danach

Die Box startet mit „Kein Abenteuer geladen“ und ist per Bluetooth als `YARC-xxxx` sichtbar. Das Protokoll für eigene Apps steht in [`docs/BLE-Protokoll.md`](../docs/BLE-Protokoll.md).

## English

Each [release](../../../releases) contains two ready-made images for board rev 1 (ESP32-S3, 16 MB flash): `yarc_box-<version>-rev1.bin` (box firmware) and `yarc_testapp-rev1.bin` (bring-up test app). Both are complete images (bootloader, partition table, application) and are always written to address **0x0**. Checksums are in `SHA256SUMS.txt`; the individual files with `flash_args` are in `einzeln/`.

**Preparation:** fit jumper JP3 ("USB-Halt") so USB keeps the board powered, or hold the main button during the whole process. Connect USB-C (data cable). If no port appears: hold BOOT (SW2), press RESET (SW1), release BOOT; press RESET after flashing.

**Browser (Chrome/Edge):** open [Espressif's ESP Tool](https://espressif.github.io/esptool-js/), baud 921600, Connect. For a new board or when switching between test app and box firmware, click Erase Flash. Address `0x0`, choose the file, Program, then reset.

**esptool:**

```bash
esptool --chip esp32s3 -p /dev/ttyACM0 erase-flash
```

```bash
esptool --chip esp32s3 -p /dev/ttyACM0 -b 921600 write-flash 0x0 yarc_box-0.5.6-rev1.bin
```

Erasing deletes settings, pairings, adventures and the log; for a firmware **update** run only the second command. With esptool v4 the tool is `esptool.py` and the commands are `erase_flash` / `write_flash`.

After flashing, the box shows "Kein Abenteuer geladen" (no adventure loaded) and advertises as `YARC-xxxx` via Bluetooth. The protocol for your own app: [`docs/BLE-Protokoll.md`](../docs/BLE-Protokoll.md).
