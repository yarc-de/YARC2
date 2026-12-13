# Pinbelegung und Zusatzbeschaltung / Pin assignment and extra circuitry

[Deutsch](#deutsch) · [English](#english)

## Deutsch

Die Box-Firmware läuft nicht nur auf der YARC-Platine. Theoretisch läuft sie auf jedem passenden ESP32-S3, wenn die Peripherie an den richtigen Pins hängt. Diese Seite beschreibt, welcher Pin welche Aufgabe hat und was an Beschaltung nötig ist.

**Stand:** Firmware 0.5.x, Pinbelegung der Platine **Rev 1**. Rev 2 (N20-Motor mit Endschaltern, GPS auf der Platine) belegt einige Pins anders, siehe [`hardware/docs/Rev2-Aenderungen.md`](../hardware/docs/Rev2-Aenderungen.md).

### Welcher ESP32?

| | |
|---|---|
| **Passt direkt** | ESP32-S3 mit **16 MB Flash und 8 MB Octal-PSRAM** (N16R8), z. B. ESP32-S3-WROOM-1-N16R8 oder ein Entwicklungsboard wie ESP32-S3-DevKitC-1-N16R8. Die fertigen Dateien aus den [Releases](../../../releases) laufen darauf unverändert, solange die Pins wie unten belegt sind. |
| **Mit Anpassung** | Andere ESP32-S3 (weniger Flash, kein PSRAM): Partitionstabelle `partitions.csv` und `sdkconfig.defaults` anpassen und selbst bauen. |
| **Nicht getestet** | Andere ESP32-Familien (klassischer ESP32, C3, C6). Das wäre eine Portierung: anderes Ziel, andere Pins, kein nativer USB-Port auf jedem Modell. |

Alle Pins stehen an einer einzigen Stelle: [`firmware/yarc_box/main/hal/board.hpp`](../firmware/yarc_box/main/hal/board.hpp). Wer andere Pins braucht, ändert sie dort und baut die Firmware selbst (siehe [README](../README.de.md#firmware-aufspielen)). `POWER_HOLD` steht zusätzlich als Zahl im Bootloader-Hook `bootloader_components/power_hold`.

### Belegung

| GPIO | Signal | Richtung | Aufgabe | Zusatzbeschaltung auf Rev 1 | Für einen Eigenbau |
|---|---|---|---|---|---|
| 0 | BOOT | Ein | Service-Taster: Reset-Menü bei offener Box, Download-Modus | Taster nach GND | Auf Entwicklungsboards vorhanden. Strapping-Pin, nichts anderes anschließen |
| EN | RESET | Ein | Neustart | RC 10 kΩ / 1 µF, Taster nach GND | Auf Entwicklungsboards vorhanden |
| 1 | VSYS_ADC | ADC | Akkuspannung messen | Teiler 1 MΩ / 1 MΩ von der geschalteten Versorgung nach GND | **Nötig.** Ohne Teiler misst die Firmware 0 V, hält den Akku für leer und verriegelt nicht. Vom Akku oder von 5 V abgreifen, nicht von 3,3 V (das gälte schon als leer). Max. 3,1 V am Pin |
| 2 | VBUS_ADC | ADC | USB-Spannung erkennen | Teiler 100 kΩ / 47 kΩ von VBUS nach GND | Empfohlen. Ohne Teiler gilt USB als nicht angeschlossen |
| 8 | I²C SDA | Ein/Aus | Display | 4,7 kΩ Pull-up auf 3,3 V | Viele OLED-Module haben die Pull-ups schon |
| 9 | I²C SCL | Aus | Display | 4,7 kΩ Pull-up auf 3,3 V | wie SDA |
| 10 | GPS PPS | Ein | Sekundenimpuls | – | Optional, kann offen bleiben |
| 12 | SERVO_PWM | Aus | Servo-Signal, 50 Hz | 1 kΩ in Reihe, 100 kΩ nach GND | Empfohlen: verhindert Zucken beim Start und Rückspeisung bei abgeschaltetem Servo |
| 13 | SERVO_EN | Aus | 5-V-Versorgung des Servos einschalten | Enable des Aufwärtswandlers, 100 kΩ Pull-down | Servo über einen eigenen 5-V-Regler oder Lastschalter versorgen, der hiermit geschaltet wird. IO12 darf nie HIGH sein, solange die 5 V aus sind |
| 14 | PIEZO | Aus (PWM) | Töne | N-FET (2N7002) nach GND | Passiver Piezo über N-FET. Für einen magnetischen Summer zusätzlich eine Freilaufdiode |
| 15 | POWER_HOLD | Aus | Selbsthaltung: HIGH hält das Gerät an | P-FET-Lastschalter, 100 kΩ Pull-down | Optional. Ohne Selbsthaltung bleibt das Gerät an, bis die Versorgung getrennt wird. Ausschalten und Selbstabschaltung wirken dann nicht |
| 16 | BUTTON | Ein | Haupttaster | Über Diode, RC 10 kΩ / 100 nF, Pull-up | Taster nach GND genügt, die Firmware schaltet den internen Pull-up ein. Bei Rev 1 schaltet derselbe Taster über die Selbsthaltung auch ein |
| 17 | GPS RX (ESP TX) | Aus | UART1 zum GPS | – | Direkt an RX des GPS-Moduls (3,3-V-Pegel) |
| 18 | GPS TX (ESP RX) | Ein | UART1 vom GPS | – | Direkt an TX des GPS-Moduls. 9600 Baud, NMEA (z. B. NEO-6M) |
| 19 / 20 | USB D− / D+ | – | Flashen, serielle Konsole, Laden | USB-C mit ESD-Schutz | Auf Entwicklungsboards vorhanden |
| 21 | BUTTON_LED | Aus (PWM) | LED-Ring des Tasters | N-FET (2N7002) nach GND, Vorwiderstand | LED über N-FET schalten, Vorwiderstand passend zur Tasterspannung |
| 43 / 44 | UART0 TX / RX | – | Testpunkte | – | Nicht nötig |

GPIO 35–37 sind beim N16R8 durch das PSRAM belegt. Die Strapping-Pins 0, 3, 45 und 46 bitte frei lassen.

### Peripherie

- **Display:** OLED 1,3″, SH1106, 128 × 64, I²C, Adresse 0x3C oder 0x3D (die Firmware sucht beide), 100 kHz.
- **GPS:** Modul mit UART und NMEA, 9600 Baud, 3,3-V-Pegel, z. B. NEO-6M.
- **Schloss:** Micro-Servo an 5 V (SG90, besser MG90S). Spitzenstrom beim Anlaufen ca. 0,7–1 A, die 5-V-Versorgung muss das schaffen.
- **Akku:** Rev 1 nutzt eine 18650-Zelle mit Laderegler und Schutzschaltung. Für einen Eigenbau genügt jede 1-Zellen-Li-Ion-Versorgung mit Ladeelektronik und Schutz. Die Schwellen der Firmware: „Akku leer“ unter 3,4 V, Verriegeln bricht unter 3,2 V ab.

### Eigenbau auf einem Entwicklungsboard

1. ESP32-S3-DevKitC-1-N16R8 (oder vergleichbar) nehmen.
2. Display an IO8/IO9, GPS an IO17/IO18, Taster von IO16 nach GND.
3. Spannungsteiler 1 MΩ / 1 MΩ vom Akku oder von 5 V an IO1, nicht von 3,3 V. Ohne ihn verriegelt die Box nicht.
4. Servo mit eigener 5-V-Versorgung, geschaltet über IO13, Signal an IO12 mit 1 kΩ in Reihe.
5. Piezo und Taster-LED jeweils über einen N-FET an IO14 und IO21.
6. Firmware wie in [`firmware/FLASHEN.md`](../firmware/FLASHEN.md) aufspielen. Ein Jumper JP3 ist auf Entwicklungsboards nicht nötig.

Den genauen Aufbau der Rev-1-Platine zeigt der Schaltplan in [`hardware/docs/`](../hardware/docs). Die Abläufe beim Ein- und Ausschalten und beim Bewegen des Servos stehen im [Hardware-Konzept](Konzept.md), Abschnitte 6 und 9.

## English

The box firmware doesn't only run on the YARC board. In theory it runs on any suitable ESP32-S3, as long as the peripherals are on the right pins. This page lists what each pin does and what extra circuitry is needed.

**Applies to:** firmware 0.5.x, pin assignment of board **Rev 1**. Rev 2 (N20 motor with end switches, GPS on the board) assigns some pins differently, see [`hardware/docs/Rev2-Aenderungen.md`](../hardware/docs/Rev2-Aenderungen.md).

### Which ESP32?

| | |
|---|---|
| **Works as is** | ESP32-S3 with **16 MB flash and 8 MB octal PSRAM** (N16R8), e.g. ESP32-S3-WROOM-1-N16R8 or a dev board such as ESP32-S3-DevKitC-1-N16R8. The ready-made files from the [releases](../../../releases) run unchanged, as long as the pins are wired as below. |
| **With changes** | Other ESP32-S3 (less flash, no PSRAM): adapt `partitions.csv` and `sdkconfig.defaults` and build it yourself. |
| **Not tested** | Other ESP32 families (classic ESP32, C3, C6). That would be a port: different target, different pins, no native USB on every model. |

All pins are defined in one place: [`firmware/yarc_box/main/hal/board.hpp`](../firmware/yarc_box/main/hal/board.hpp). If you need other pins, change them there and build the firmware yourself (see the [README](../README.md)). `POWER_HOLD` also appears as a number in the bootloader hook `bootloader_components/power_hold`.

### Assignment

| GPIO | Signal | Direction | Purpose | Extra circuitry on Rev 1 | For your own build |
|---|---|---|---|---|---|
| 0 | BOOT | In | Service button: reset menu with the box open, download mode | Button to GND | Present on dev boards. Strapping pin, don't connect anything else |
| EN | RESET | In | Restart | RC 10 kΩ / 1 µF, button to GND | Present on dev boards |
| 1 | VSYS_ADC | ADC | Measure battery voltage | Divider 1 MΩ / 1 MΩ from the switched supply to GND | **Required.** Without it the firmware reads 0 V, treats the battery as empty and won't lock. Take it from the battery or from 5 V, not from 3.3 V (that would already count as empty). Max. 3.1 V at the pin |
| 2 | VBUS_ADC | ADC | Detect USB voltage | Divider 100 kΩ / 47 kΩ from VBUS to GND | Recommended. Without it, USB counts as not connected |
| 8 | I²C SDA | In/Out | Display | 4.7 kΩ pull-up to 3.3 V | Many OLED modules already have the pull-ups |
| 9 | I²C SCL | Out | Display | 4.7 kΩ pull-up to 3.3 V | like SDA |
| 10 | GPS PPS | In | Pulse per second | – | Optional, can stay open |
| 12 | SERVO_PWM | Out | Servo signal, 50 Hz | 1 kΩ in series, 100 kΩ to GND | Recommended: prevents twitching at boot and back-feeding while the servo is off |
| 13 | SERVO_EN | Out | Switch on the servo's 5 V supply | Enable of the boost converter, 100 kΩ pull-down | Power the servo from its own 5 V regulator or load switch, switched by this pin. IO12 must never be HIGH while the 5 V is off |
| 14 | PIEZO | Out (PWM) | Sounds | N-FET (2N7002) to GND | Passive piezo via an N-FET. For a magnetic buzzer add a flyback diode |
| 15 | POWER_HOLD | Out | Self-hold: HIGH keeps the device on | P-FET load switch, 100 kΩ pull-down | Optional. Without self-hold the device stays on until power is removed. Switching off and auto power-off then have no effect |
| 16 | BUTTON | In | Main button | Via diode, RC 10 kΩ / 100 nF, pull-up | A button to GND is enough, the firmware enables the internal pull-up. On Rev 1 the same button also powers the device on via the self-hold |
| 17 | GPS RX (ESP TX) | Out | UART1 to the GPS | – | Straight to RX of the GPS module (3.3 V levels) |
| 18 | GPS TX (ESP RX) | In | UART1 from the GPS | – | Straight to TX of the GPS module. 9600 baud, NMEA (e.g. NEO-6M) |
| 19 / 20 | USB D− / D+ | – | Flashing, serial console, charging | USB-C with ESD protection | Present on dev boards |
| 21 | BUTTON_LED | Out (PWM) | LED ring of the button | N-FET (2N7002) to GND, series resistor | Switch the LED via an N-FET, series resistor to suit the button's voltage |
| 43 / 44 | UART0 TX / RX | – | Test points | – | Not needed |

On the N16R8, GPIO 35–37 are used by the PSRAM. Please leave the strapping pins 0, 3, 45 and 46 free.

### Peripherals

- **Display:** 1.3″ OLED, SH1106, 128 × 64, I²C, address 0x3C or 0x3D (the firmware tries both), 100 kHz.
- **GPS:** module with UART and NMEA, 9600 baud, 3.3 V levels, e.g. NEO-6M.
- **Lock:** micro servo on 5 V (SG90, better MG90S). Peak current when starting about 0.7–1 A, the 5 V supply has to handle that.
- **Battery:** Rev 1 uses an 18650 cell with charger and protection. For your own build, any single-cell Li-ion supply with charging and protection will do. Firmware thresholds: "battery empty" below 3.4 V, locking aborts below 3.2 V.

### Building it on a dev board

1. Take an ESP32-S3-DevKitC-1-N16R8 (or similar).
2. Display on IO8/IO9, GPS on IO17/IO18, button from IO16 to GND.
3. Voltage divider 1 MΩ / 1 MΩ from the battery or from 5 V to IO1, not from 3.3 V. Without it the box won't lock.
4. Servo with its own 5 V supply, switched via IO13, signal on IO12 with 1 kΩ in series.
5. Piezo and button LED each via an N-FET on IO14 and IO21.
6. Flash the firmware as described in [`firmware/FLASHEN.md`](../firmware/FLASHEN.md). Dev boards don't need jumper JP3.

The schematic in [`hardware/docs/`](../hardware/docs) shows exactly how the Rev 1 board is built. Power-on, power-off and servo movement are described in the [hardware concept](Konzept.md), sections 6 and 9.
