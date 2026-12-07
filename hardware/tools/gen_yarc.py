"""YARC 2.0 Hauptplatine - Schaltplan-Definition, Rev 2.

Aufruf:  python3 tools/gen_yarc.py
Erzeugt kicad/yarc-board.kicad_sch (Root) plus drei Teilschaltplaene.

Rev 2 gegenueber Rev 1 (Stand von Rev 1: rev1/), Begruendung in docs/Rev2-Aenderungen.md:
  - Akku 14500 im AA-Halter statt 18650, Verpolschutz Q11, Ladestrom 360 mA (R3 3,3k)
  - Laden abschaltbar (CE ueber Q12), CHRG/STDBY lesbar, VBAT direkt messbar (Q13/Q14, 0 uA im Aus)
  - Lade-LEDs SMD 0603, zwei Status-LEDs
  - N20-Getriebemotor an DRV8837 statt Servo: 5-V-Boost und Servo-Anschluss entfallen
  - Endschalter "zu"/"offen"
  - GPS Quectel L76K auf der Platine, passive Patch-Antenne
  - Display-Buchse 7-polig: 1,3" SH1106 (4-polig) oder 2,42" SSD1309 (mit RES)
"""
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
from schgen import Project

OUT = os.path.join(os.path.dirname(__file__), "..", "kicad")
ROOT_UUID = "d29ce7da-48e2-4301-8ae2-371c908ce43b"   # aus dem leeren Projekt uebernommen

# Rev 2: kompakte Platine -> Widerstaende und kleine C in 0603, C >= 4,7 uF in 0805 (Standard-Pads, JLC bestueckt)
FP_R = "Resistor_SMD:R_0603_1608Metric"
FP_C = "Capacitor_SMD:C_0805_2012Metric"
FP_C0603 = "Capacitor_SMD:C_0603_1608Metric"
C_0603_WERTE = {"100n", "1u", "1n", "470n"}
FP_C1206 = "Capacitor_SMD:C_1206_3216Metric_Pad1.33x1.80mm_HandSolder"
FP_LED = "LED_SMD:LED_0603_1608Metric"
FP_LED_SEITE = "LED_SMD:LED_Kingbright_APA1606_1.6x0.6mm_Horizontal"   # seitlich abstrahlend, Licht durch die Gehaeusewand
FP_R0402 = "Resistor_SMD:R_0402_1005Metric"
FP_C0402 = "Capacitor_SMD:C_0402_1005Metric"
LED_RT = {"MPN": "LED 0603 rot (z. B. Hubei KENTO KT-0603R)", "Bezug": "JLC/LCSC"}
LED_GN = {"MPN": "KENTO KT-0603YG gelbgruen (Vf ca. 2 V)", "Bezug": "JLC/LCSC"}
FP_SOT23 = "Package_TO_SOT_SMD:SOT-23"
FP_TP = "TestPoint:TestPoint_Pad_D1.0mm"   # Rev 2: kleiner (kompakte Platine)

prj = Project("yarc-board", ROOT_UUID, OUT)
pw = prj.sheet("Stromversorgung", "power.kicad_sch", "YARC 2.0 - Stromversorgung")
mc = prj.sheet("MCU", "mcu.kicad_sch", "YARC 2.0 - ESP32-S3")
pe = prj.sheet("Peripherie", "periph.kicad_sch", "YARC 2.0 - Motor, Piezo, Display, GPS, Taster")


def R(sh, ref, val, x, y, a, b, r=0, mpn=None):
    f = {"Bezug": "DigiKey"}
    if mpn: f["MPN"] = mpn
    return sh.add("Device:R", ref, val, x, y, r=r, nets={"1": a, "2": b}, fp=FP_R, fields=f)


def C(sh, ref, val, x, y, a, b, r=0, fp=None, mpn=None):
    if fp is None:
        fp = FP_C0603 if val in C_0603_WERTE else FP_C
    f = {"Bezug": "DigiKey"}
    if mpn: f["MPN"] = mpn
    return sh.add("Device:C", ref, val, x, y, r=r, nets={"1": a, "2": b}, fp=fp, fields=f)


def NMOS(sh, ref, x, y, g, d, s, val="2N7002", lib="Transistor_FET:2N7002"):
    return sh.add(lib, ref, val, x, y, nets={"1": g, "2": s, "3": d}, fp=FP_SOT23,
                  fields={"Bezug": "DigiKey", "MPN": val})


def PMOS(sh, ref, x, y, g, d, s):
    # AO3401A: Rds(on) ~60 mOhm bei Vgs = -2.5 V (DMG2301L ~120 mOhm) -> weniger Spannungseinbruch beim Servo
    return sh.add("Transistor_FET:AO3401A", ref, "AO3401A", x, y, nets={"1": g, "2": s, "3": d}, fp=FP_SOT23,
                  fields={"Bezug": "DigiKey (Alpha & Omega)", "MPN": "AO3401A"})


def TP(sh, ref, net, x, y):
    return sh.add("Connector:TestPoint", ref, net, x, y, nets={"1": net}, fp=FP_TP)


def FLAG(sh, ref, net, x, y):
    return sh.add("power:PWR_FLAG", ref, "PWR_FLAG", x, y, nets={"1": net}, in_bom=False)


# =====================================================================
# Blatt 1: Stromversorgung
# =====================================================================
pw.box(12.7, 15.24, 134.62, 132.08, "USB-C Eingang (Laden + nativer USB des ESP32-S3)")
pw.add("Connector:USB_C_Receptacle_USB2.0_16P", "J1", "USB-C", 40.64, 73.66,
       nets={"A4": "VBUS", "A5": "CC1", "B5": "CC2", "A6": "USB_DP", "B6": "USB_DP", "A7": "USB_DN", "B7": "USB_DN",
             "A1": "GND", "SH": "GND"},
       fp="Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12",
       fields={"MPN": "HRO TYPE-C-31-M-12", "Bezug": "JLC/LCSC"})
R(pw, "R1", "5.1k", 91.44, 99.06, "CC1", "GND")
R(pw, "R2", "5.1k", 101.6, 99.06, "CC2", "GND")
pw.add("Power_Protection:USBLC6-2SC6", "U1", "USBLC6-2SC6", 104.14, 50.8,
       nets={"1": "USB_DP", "6": "USB_DP", "3": "USB_DN", "4": "USB_DN", "2": "GND", "5": "VBUS"},
       fields={"MPN": "ST USBLC6-2SC6", "Bezug": "JLC/LCSC"})
C(pw, "C1", "10u", 121.92, 99.06, "VBUS", "GND")
pw.add("Diode:SMAJ5.0A", "D7", "SMAJ5.0A", 76.2, 106.68, r=90, nets={"1": "VBUS", "2": "GND"},
       fp="Diode_SMD:D_SMA", fields={"MPN": "SMAJ5.0A", "Bezug": "JLC/LCSC"})
pw.text("CC1/CC2 je 5,1k: USB-C-Senke, Quelle liefert 5 V", 17.78, 125.73, size=1.27, bold=False)

pw.box(142.24, 15.24, 288.29, 132.08, "Laderegler TP4056 (360 mA, abschaltbar)")
pw.add("YARC:TP4056", "U2", "TP4056", 205.74, 66.04,
       nets={"4": "VBUS", "8": "CHG_CE", "7": "CHG_STAT1", "6": "CHG_STAT2", "3": "GND", "9": "GND",
             "2": "CHG_PROG", "1": "CHG_THERM", "5": "VBAT"},
       fields={"MPN": "TOPPOWER TP4056-42-ESOP8", "Bezug": "JLC/LCSC"})
C(pw, "C2", "4.7u", 160.02, 101.6, "VBUS", "GND")
C(pw, "C3", "4.7u", 254.0, 101.6, "VBAT", "GND")
R(pw, "R3", "3.3k", 241.3, 101.6, "CHG_PROG", "GND")
# CE: Laden ist ohne Firmware freigegeben (R37). Die Firmware sperrt ueber CHG_OFF/Q12, z. B. wenn
# VBAT beim Einlegen unter ~2,5 V liegt (Alkaline- oder NiMH-Zelle im AA-Halter).
R(pw, "R37", "10k", 157.48, 35.56, "VBUS", "CHG_CE")
NMOS(pw, "Q12", 175.26, 40.64, "CHG_OFF", "CHG_CE", "GND")
R(pw, "R38", "100k", 190.5, 40.64, "CHG_OFF", "GND")
# CHRG/STDBY zum ESP: 100k in Reihe begrenzt den Strom in den ESP-Pin, wenn die LED-Strecke den Pin
# auf ~VBUS - Vf zieht oder der ESP aus ist. Ohne USB sind beide Leitungen bedeutungslos.
R(pw, "R44", "100k", 241.3, 30.48, "CHG_STAT1", "CHG_CHRG_IO", r=90)
R(pw, "R45", "100k", 241.3, 43.18, "CHG_STAT2", "CHG_STDBY_IO", r=90)
R(pw, "R35", "6.8k", 280.67, 101.6, "VBUS", "CHG_THERM")
pw.add("Device:Thermistor_NTC", "TH1", "10k B3435", 267.97, 116.84, nets={"1": "CHG_THERM", "2": "GND"},
       fp="Resistor_SMD:R_0603_1608Metric",
       fields={"MPN": "Murata NCP18XH103F03RB", "Bezug": "DigiKey", "Hinweis": "Nahe an der Zelle platzieren"})
R(pw, "R4", "1k", 172.72, 91.44, "VBUS", "LED_RT_A")
pw.add("Device:LED", "D1", "rot / laedt", 187.96, 119.38, nets={"2": "LED_RT_A", "1": "CHG_STAT1"}, fp=FP_LED_SEITE,
       fields=dict(MPN="Kingbright APA1606SURCK (seitlich, rot, Vf 1,95 V)", Bezug="JLC/LCSC",
                   Hinweis="Seitlich abstrahlend an der Platinenkante neben USB-C, Loch in der Gehaeusewand"))
R(pw, "R5", "1k", 210.82, 91.44, "VBUS", "LED_GN_A")
pw.add("Device:LED", "D2", "gruen / voll", 226.06, 119.38, nets={"2": "LED_GN_A", "1": "CHG_STAT2"}, fp=FP_LED_SEITE,
       fields=dict(MPN="Kingbright APA1606SGC (seitlich, gruen)", Bezug="JLC/LCSC",
                   Hinweis="Seitlich abstrahlend an der Platinenkante neben USB-C, Loch in der Gehaeusewand"))
pw.text("PROG: I = 1200 V / R3 = 360 mA (0,4 C bei 14500). TEMP: Teiler R35/TH1, Laden nur ca. 0..42 C", 147.32, 128.27, size=1.27, bold=False)

pw.box(12.7, 139.7, 134.62, 281.94, "14500-Zelle + Verpolschutz + Schutzschaltung")
pw.add("Device:Battery_Cell", "BT1", "14500 Li-Ion", 22.86, 190.5, nets={"1": "CELL_RAW", "2": "CELL_N"},
       fp="Battery:BatteryHolder_Keystone_2460_1xAA",
       fields={"MPN": "Keystone 2460 (AA-Halter, Leiterplatte)", "Bezug": "Reichelt / DigiKey",
               "Hinweis": "Nur Li-Ion 14500 (3,7 V)! Aufdruck am Halter"})
# Verpolschutz: P-FET mit Gate an Zellen-Minus. Richtig eingelegt leitet Q11 in beide Richtungen
# (Laden und Entladen), falsch herum sperren Kanal und Body-Diode.
PMOS(pw, "Q11", 38.1, 160.02, "REV_G", "CELL_RAW", "CELL_P")
R(pw, "R36", "10k", 38.1, 177.8, "REV_G", "CELL_N")
pw.add("Device:Polyfuse", "F1", "2A hold", 55.88, 165.1, nets={"1": "CELL_P", "2": "VBAT"},
       fp="Fuse:Fuse_1812_4532Metric_Pad1.30x3.40mm_HandSolder", fields={"MPN": "Bourns MF-MSMF200-2", "Bezug": "DigiKey"})
pw.add("Battery_Management:DW01A", "U3", "DW01A", 81.28, 215.9,
       nets={"5": "PROT_VDD", "6": "CELL_N", "2": "PROT_VM", "1": "PROT_DO", "3": "PROT_CO"},
       fields={"MPN": "Fortune DW01A", "Bezug": "JLC/LCSC"})
R(pw, "R6", "100", 55.88, 199.39, "CELL_P", "PROT_VDD")
C(pw, "C4", "100n", 106.68, 190.5, "PROT_VDD", "CELL_N")
R(pw, "R7", "1k", 55.88, 232.41, "PROT_VM", "GND")
NMOS(pw, "Q1", 81.28, 254.0, "PROT_DO", "PROT_MID", "CELL_N", val="AO3400A", lib="Transistor_FET:AO3400A")
NMOS(pw, "Q2", 111.76, 254.0, "PROT_CO", "PROT_MID", "GND", val="AO3400A", lib="Transistor_FET:AO3400A")
pw.text("Q1 = Entlade-FET, Q2 = Lade-FET (Common Drain). Zellen-Minus -> CELL_N, Pack-Minus = GND", 17.78, 278.13, size=1.27, bold=False)

pw.box(142.24, 139.7, 284.48, 281.94, "Lastaufteilung + Ein/Aus-Selbsthaltung")
pw.add("Diode:SS14", "D3", "SS14", 165.1, 162.56, nets={"2": "VBUS", "1": "SYS"}, fp="Diode_SMD:D_SMA_Handsoldering",
       fields={"MPN": "SS14", "Bezug": "DigiKey"})
PMOS(pw, "Q3", 205.74, 162.56, "VBUS", "VBAT", "SYS")
R(pw, "R8", "10k", 228.6, 167.64, "VBUS", "GND")
C(pw, "C5", "10u", 254.0, 167.64, "SYS", "GND")
pw.text("USB da: SYS aus VBUS ueber D3, Q3 sperrt. Ohne USB: Q3 leitet, SYS = VBAT", 147.32, 185.42, size=1.27, bold=False)
PMOS(pw, "Q4", 172.72, 213.36, "PWR_GATE", "SYS_SW", "SYS")
R(pw, "R9", "100k", 152.4, 205.74, "SYS", "PWR_GATE")
pw.add("Diode:BAT54C", "D4", "BAT54C", 205.74, 233.68, nets={"1": "PWR_GATE_D", "2": "BTN_SENSE", "3": "BTN"},
       fp=FP_SOT23, fields={"MPN": "BAT54C", "Bezug": "DigiKey"})
NMOS(pw, "Q5", 172.72, 254.0, "PWR_HOLD", "PWR_GATE", "GND")
R(pw, "R10", "100k", 152.4, 248.92, "PWR_HOLD", "GND")
R(pw, "R11", "10k", 238.76, 220.98, "+3V3", "BTN_SENSE")
R(pw, "R30", "10k", 205.74, 208.28, "PWR_GATE", "PWR_GATE_D")
C(pw, "C16", "10u", 190.5, 196.85, "SYS", "PWR_GATE")
C(pw, "C6", "100n", 254.0, 241.3, "BTN_SENSE", "GND")
pw.text("Taster (BTN) zieht Gate von Q4 ueber D4/R30 nach GND -> Ein (Softstart ~50 ms). C16 haelt Q4 ~1,2 s nach Loslassen.", 147.32, 270.51, size=1.27, bold=False)
pw.text("In dieser Zeit muss die Firmware PWR_HOLD setzen (Q5).", 147.32, 274.32, size=1.27, bold=False)
pw.text("ESP liest Taster ueber BTN_SENSE, Aus = PWR_HOLD low. Ruhestrom aus < 1 uA.", 147.32, 278.13, size=1.27, bold=False)

pw.box(292.1, 15.24, 408.94, 132.08, "3,3 V LDO + Spannungsmessung")
pw.add("Regulator_Linear:AP7361C-33E", "U4", "AP7361C-33E", 340.36, 50.8,
       nets={"1": "SYS_SW", "2": "GND", "3": "+3V3"}, fields={"MPN": "AP7361C-33E-13", "Bezug": "DigiKey"})
C(pw, "C7", "10u", 309.88, 76.2, "SYS_SW", "GND")
C(pw, "C17", "100u", 391.16, 76.2, "SYS_SW", "GND", fp=FP_C1206)
C(pw, "C8", "22u", 370.84, 76.2, "+3V3", "GND", fp=FP_C1206)
R(pw, "R12", "1M", 309.88, 106.68, "SYS_SW", "VSYS_ADC")
R(pw, "R13", "1M", 325.12, 106.68, "VSYS_ADC", "GND")
C(pw, "C9", "100n", 340.36, 106.68, "VSYS_ADC", "GND")
R(pw, "R14", "100k", 360.68, 106.68, "VBUS", "VBUS_ADC")
R(pw, "R15", "47k", 375.92, 106.68, "VBUS_ADC", "GND")
pw.text("VSYS_ADC = SYS_SW/2 (Akku bzw. USB), VBUS_ADC = VBUS x 0,32", 297.18, 128.27, size=1.27, bold=False)

# Rev 1 nachgeruestet: zusaetzliche Glaettung am LDO-Ausgang (DC-Bias: 1206, nicht 6,3 V)
C(pw, "C25", "22u", 391.16, 101.6, "+3V3", "GND", fp=FP_C1206)

pw.box(292.1, 139.7, 408.94, 281.94, "VBAT-Messung, Testpunkte, Power-Flags")
for i, (n, xx) in enumerate([("VBUS", 304.8), ("VBAT", 320.04), ("SYS", 335.28), ("SYS_SW", 350.52), ("+3V3", 365.76), ("GND", 381.0)]):
    TP(pw, f"TP{i+1}", n, xx, 152.4)

# VBAT direkt messen, auch am USB. Q13 schaltet den Teiler nur bei eingeschaltetem Geraet zu
# (Q14 am SYS_SW): im Aus fliesst kein Strom, und der ESP wird nicht ueber den ADC-Pin rueckgespeist.
pw.text("VBAT-Messung (nur bei Ein, 0 uA im Aus): VBAT_ADC = VBAT / 2", 297.18, 172.72, size=1.27, bold=False)
R(pw, "R39", "1M", 304.8, 190.5, "VBAT", "VBATM_G")
NMOS(pw, "Q14", 330.2, 190.5, "SYS_SW", "VBATM_G", "GND")
PMOS(pw, "Q13", 355.6, 190.5, "VBATM_G", "VBAT_DIV", "VBAT")
R(pw, "R40", "1M", 370.84, 190.5, "VBAT_DIV", "VBAT_ADC")
R(pw, "R41", "1M", 386.08, 190.5, "VBAT_ADC", "GND")
C(pw, "C24", "100n", 398.78, 190.5, "VBAT_ADC", "GND")
pw.text("USB haelt Geraet an (fuer Flashen/Reset): Jumper JP3 stecken", 297.18, 238.76, size=1.27, bold=False)
pw.add("Jumper:Jumper_2_Open", "JP3", "USB-Halt", 312.42, 248.92, nets={"1": "VBUS", "2": "USB_HOLD_JP"},
       fp="Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical",
       fields={"MPN": "Stiftleiste 1x2 RM 2,54 + Kurzschlussbruecke (Jumper)", "Bezug": "Reichelt"})
R(pw, "R33", "47k", 335.28, 248.92, "USB_HOLD_JP", "USB_HOLD_G", r=90)
R(pw, "R34", "100k", 350.52, 264.16, "USB_HOLD_G", "GND")
NMOS(pw, "Q10", 375.92, 254.0, "USB_HOLD_G", "PWR_GATE", "GND")
for i, (n, xx) in enumerate([("VBUS", 304.8), ("GND", 320.04), ("SYS", 335.28), ("SYS_SW", 350.52), ("CELL_N", 365.76), ("PROT_VDD", 381.0), ("CELL_P", 396.24)]):
    FLAG(pw, f"#FLG{i+1:02d}", n, xx, 220.98)

# =====================================================================
# Blatt 2: MCU
# =====================================================================
mc.box(12.7, 15.24, 408.94, 281.94, "ESP32-S3-WROOM-1-N16R8")
mc.add("RF_Module:ESP32-S3-WROOM-1", "U5", "ESP32-S3-WROOM-1-N16R8", 203.2, 132.08,
       nets={"1": "GND", "2": "+3V3", "3": "ESP_EN", "27": "BOOT",
             "39": "VSYS_ADC", "38": "VBUS_ADC", "12": "I2C_SDA", "17": "I2C_SCL", "18": "GPS_PPS",
             "20": "MOT_IN1", "21": "MOT_IN2", "22": "PIEZO", "8": "PWR_HOLD", "9": "BTN_SENSE",
             "10": "GPS_RX", "11": "GPS_TX", "23": "BTN_LED", "13": "USB_DN", "14": "USB_DP",
             "37": "U0TXD", "36": "U0RXD",
             # neu in Rev 2
             "4": "VBAT_ADC", "5": "END_ZU", "6": "END_AUF", "7": "CHG_CHRG_IO", "19": "DISP_RES",
             "31": "CHG_STDBY_IO", "32": "CHG_OFF", "24": "LED_AKTIV", "25": "LED_STOER",
             "33": "SERVO_EN", "34": "SERVO_PWM"},
       fields={"MPN": "ESP32-S3-WROOM-1-N16R8", "Bezug": "Reichelt ESP32S3WRM1N16R8",
               "Hinweis": "Antenne ueber Platinenrand, Keepout beachten"})
C(mc, "C10", "10u", 243.84, 50.8, "+3V3", "GND")
C(mc, "C11", "100n", 256.54, 50.8, "+3V3", "GND")
R(mc, "R16", "10k", 101.6, 76.2, "+3V3", "ESP_EN")
C(mc, "C12", "1u", 114.3, 106.68, "ESP_EN", "GND")
mc.add("Switch:SW_Push", "SW1", "RESET", 149.86, 106.68, nets={"1": "ESP_EN", "2": "GND"},
       fp="Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A", fields={"MPN": "XKB TS-1187A-B-A-B", "Bezug": "JLC/LCSC"})
R(mc, "R17", "10k", 78.74, 76.2, "+3V3", "BOOT")
mc.add("Switch:SW_Push", "SW2", "BOOT", 76.2, 106.68, nets={"1": "BOOT", "2": "GND"},
       fp="Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A", fields={"MPN": "XKB TS-1187A-B-A-B", "Bezug": "JLC/LCSC"})
TP(mc, "TP7", "U0TXD", 297.18, 106.68)
TP(mc, "TP8", "U0RXD", 312.42, 106.68)

# Status-LEDs (Rev 2): Lebenszeichen und Stoerung, ca. 1-3 mA
R(mc, "R46", "1k", 330.2, 172.72, "LED_AKTIV", "LED_AKT_A", r=90)
mc.add("Device:LED", "D8", "gruen / aktiv", 370.84, 172.72, r=180, nets={"2": "LED_AKT_A", "1": "GND"}, fp=FP_LED,
       fields=dict(LED_GN, Hinweis="Am Rand, bei geoeffneter Box sichtbar"))
R(mc, "R47", "1k", 330.2, 190.5, "LED_STOER", "LED_STOER_A", r=90)
mc.add("Device:LED", "D9", "rot / Stoerung", 370.84, 190.5, r=180, nets={"2": "LED_STOER_A", "1": "GND"}, fp=FP_LED,
       fields=dict(LED_RT, Hinweis="Am Rand, bei geoeffneter Box sichtbar"))
mc.text("Pinbelegung: IO1 VSYS_ADC | IO2 VBUS_ADC | IO4 VBAT_ADC | IO5/6 Endschalter zu/offen | IO7 CHRG | IO8/9 I2C", 25.4, 250.19, size=1.27, bold=False)
mc.text("IO10 GPS_PPS | IO11 DISP_RES | IO12/13 Motor IN1/IN2 | IO40/41 Servo EN/PWM | IO14 Piezo | IO15 PWR_HOLD | IO16 BTN_SENSE", 25.4, 254.0, size=1.27, bold=False)
mc.text("IO17 GPS_RX (ESP TX) | IO18 GPS_TX (ESP RX) | IO21 Taster-LED | IO38 STDBY | IO39 CHG_OFF | IO47/48 LED aktiv/Stoerung", 25.4, 257.81, size=1.27, bold=False)
mc.text("IO19/20 USB nativ. IO35-37 Octal-PSRAM. IO0/3/45/46 Strapping - frei. Reserve: IO42", 25.4, 261.62, size=1.27, bold=False)

# =====================================================================
# Blatt 3: Peripherie
# =====================================================================
pe.box(12.7, 15.24, 200.66, 132.08, "Riegelantrieb: N20-Getriebemotor + Endschalter oder Servo")
# DRV8837: Motor direkt an SYS_SW (3,0-4,2 V bzw. ~4,7 V am USB), kein 5-V-Boost mehr.
# IN1/IN2: 00 Leerlauf, 10/01 Richtung, 11 Bremse. SYS_SW ist im Aus stromlos, nSLEEP daher fest an 3V3.
pe.add("Driver_Motor:DRV8837", "U8", "DRV8837", 76.2, 66.04,
       nets={"1": "SYS_SW", "2": "MOT_A", "3": "MOT_B", "4": "GND", "9": "GND",
             "5": "MOT_IN2", "6": "MOT_IN1", "7": "+3V3", "8": "+3V3"},
       fields={"MPN": "TI DRV8837DSGR", "Bezug": "JLC/LCSC"})
C(pe, "C26", "10u", 27.94, 50.8, "SYS_SW", "GND")
C(pe, "C27", "100n", 40.64, 50.8, "SYS_SW", "GND")
C(pe, "C28", "100n", 27.94, 86.36, "+3V3", "GND")
R(pe, "R48", "100k", 40.64, 109.22, "MOT_IN1", "GND")
R(pe, "R49", "100k", 53.34, 109.22, "MOT_IN2", "GND")
pe.add("Connector_Generic:Conn_01x05", "J6", "Motor + Endschalter", 167.64, 50.8,
       nets={"1": "MOT_A", "2": "MOT_B", "3": "END_ZU_C", "4": "END_AUF_C", "5": "GND"},
       fp="Connector_JST:JST_XH_B5B-XH-A_1x05_P2.50mm_Vertical",
       fields={"Hinweis": "1/2=Motor (100n direkt am Motor) 3=Schalter zu 4=Schalter offen 5=GND (Schliesser)",
               "Bezug": "Reichelt"})
R(pe, "R50", "10k", 116.84, 91.44, "+3V3", "END_ZU_C")
R(pe, "R51", "10k", 129.54, 91.44, "+3V3", "END_AUF_C")
R(pe, "R52", "1k", 157.48, 99.06, "END_ZU_C", "END_ZU", r=90)
R(pe, "R53", "1k", 157.48, 114.3, "END_AUF_C", "END_AUF", r=90)
C(pe, "C29", "100n", 180.34, 106.68, "END_ZU", "GND")
C(pe, "C30", "100n", 193.04, 106.68, "END_AUF", "GND")
pe.text("Endschalter D2F schliessen nach GND (aktiv low). 1k/100n: Entprellung + ESD-Schutz am Kabel", 17.78, 124.46, size=1.27, bold=False)
# Servo-Variante (Rev 2): Servo direkt an SYS_SW (3,0-4,2 V, am USB ~4,7 V), kein 5-V-Boost.
# Empfohlen: Feetech FT90B (3,0-4,8 V). Q15 schaltet die Servo-Versorgung ab (Ruhestrom), Q16 als Pegelwandler,
# weil 3,3 V am Gate eines P-FETs an 4,2 V nicht sicher sperren bzw. leiten. R59 schuetzt IO41 am Kabel.
pe.add("Connector_Generic:Conn_01x03", "J7", "Servo", 185.42, 27.94,
       nets={"1": "GND", "2": "SERVO_V", "3": "SERVO_SIG"},
       fp="Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
       fields={"Hinweis": "1=GND (braun) 2=V+ (rot) 3=Signal (orange). Servo 3-4,8 V, z. B. Feetech FT90B",
               "Bezug": "Reichelt"})
PMOS(pe, "Q15", 132.08, 33.02, "SERVO_G", "SERVO_V", "SYS_SW")
R(pe, "R57", "100k", 101.6, 25.4, "SYS_SW", "SERVO_G", r=90)
NMOS(pe, "Q16", 106.68, 43.18, "SERVO_EN", "SERVO_G", "GND")
R(pe, "R58", "100k", 88.9, 50.8, "SERVO_EN", "GND", r=270)
R(pe, "R59", "1k", 132.08, 55.88, "SERVO_PWM", "SERVO_SIG", r=90)
C(pe, "C40", "22u", 157.48, 33.02, "SERVO_V", "GND", fp=FP_C1206)
pe.text("Motor N20 6 V, 100-150 U/min (an 3,7 V ca. 60-90 U/min), Laufstrom ~0,1 A, Blockierstrom < 1 A", 17.78, 128.27, size=1.27, bold=False)

pe.box(208.28, 15.24, 408.94, 132.08, "Piezo")
pe.add("Device:Buzzer", "BZ1", "Piezo SMD 9mm", 337.82, 91.44, nets={"1": "SYS_SW", "2": "PIEZO_D"},
       fp="Buzzer_Beeper:Buzzer_Murata_PKMCS0909E", fields={"MPN": "Murata PKMCS0909E4000-R1", "Bezug": "DigiKey"})
pe.add("Diode:1N4148W", "D6", "1N4148W", 370.84, 71.12, r=270, nets={"2": "PIEZO_D", "1": "SYS_SW"},
       fp="Diode_SMD:D_SOD-123", fields={"MPN": "1N4148W", "Bezug": "DigiKey"})
R(pe, "R23", "1k", 386.08, 71.12, "SYS_SW", "PIEZO_D")
NMOS(pe, "Q8", 337.82, 116.84, "PIEZO", "PIEZO_D", "GND")
R(pe, "R24", "100k", 312.42, 116.84, "PIEZO", "GND")

pe.box(12.7, 139.7, 200.66, 281.94, "Taster (16 mm, LED-Ring) + Display")
pe.add("Connector_Generic:Conn_01x04", "J3", "Taster", 40.64, 175.26,
       nets={"1": "BTN", "2": "GND", "3": "BTN_LED_A", "4": "BTN_LED_K"},
       fp="Connector_JST:JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical",
       fields={"Hinweis": "1=Taster 2=GND 3=LED+ 4=LED-", "Bezug": "Reichelt VS GQ16F-GN"})
R(pe, "R25", "100", 78.74, 165.1, "SYS_SW", "BTN_LED_A",
  mpn="Wert an LED-Spannung des Tasters anpassen")
NMOS(pe, "Q9", 104.14, 190.5, "BTN_LED", "BTN_LED_K", "GND")
R(pe, "R26", "100k", 78.74, 200.66, "BTN_LED", "GND")
# Display-Buchse J4, 7-polig, auf der Deckelseite der Platine. Pins 1-4 = 4-poliges 1,3"-Modul (SH1106),
# alle 7 Pins = 2,42"-Modul (SSD1309, auf I2C umgeloetet). DC=SA0 auf High -> SSD1309 meldet sich unter 0x3D,
# SH1106 bleibt bei 0x3C: Die Firmware erkennt das Modul an der Adresse. CS liegt fest auf GND.
pe.add("Connector_Generic:Conn_01x07", "J4", "OLED 1,3 / 2,42", 170.18, 228.6,
       nets={"1": "DISP_P1", "2": "DISP_P2", "3": "I2C_SCL", "4": "I2C_SDA", "5": "DISP_RES", "6": "DISP_DC", "7": "GND"},
       fp="Connector_PinSocket_2.54mm:PinSocket_1x07_P2.54mm_Vertical",
       fields={"Hinweis": "1=GND/VCC 2=VCC/GND 3=SCL 4=SDA 5=RES 6=DC(SA0) 7=CS. Buchse flach, auf der Deckelseite",
               "Bezug": "Reichelt"})
pe.add("Jumper:SolderJumper_3_Open", "JP1", "Pin1 GND/VCC", 109.22, 228.6,
       nets={"1": "GND", "2": "DISP_P1", "3": "+3V3"},
       fp="Jumper:SolderJumper-3_P1.3mm_Open_RoundedPad1.0x1.5mm_NumberLabels")
pe.add("Jumper:SolderJumper_3_Open", "JP2", "Pin2 VCC/GND", 109.22, 254.0,
       nets={"1": "+3V3", "2": "DISP_P2", "3": "GND"},
       fp="Jumper:SolderJumper-3_P1.3mm_Open_RoundedPad1.0x1.5mm_NumberLabels")
R(pe, "R27", "4.7k", 35.56, 215.9, "+3V3", "I2C_SCL")
R(pe, "R28", "4.7k", 50.8, 215.9, "+3V3", "I2C_SDA")
R(pe, "R54", "10k", 137.16, 210.82, "+3V3", "DISP_RES")
R(pe, "R55", "10k", 149.86, 210.82, "+3V3", "DISP_DC")
C(pe, "C31", "10u", 63.5, 259.08, "+3V3", "GND")
C(pe, "C32", "100n", 76.2, 259.08, "+3V3", "GND")
C(pe, "C33", "22u", 88.9, 259.08, "+3V3", "GND", fp=FP_C1206)
# Optional (nicht bestueckt): 100 pF an SDA/SCL gegen Stoerspitzen
pe.add("Device:C", "C34", "100p NB", 35.56, 254.0, nets={"1": "I2C_SCL", "2": "GND"}, fp=FP_C,
       fields={"Hinweis": "nicht bestueckt"}, in_bom=False)
pe.add("Device:C", "C35", "100p NB", 50.8, 254.0, nets={"1": "I2C_SDA", "2": "GND"}, fp=FP_C,
       fields={"Hinweis": "nicht bestueckt"}, in_bom=False)
pe.text("JP1/JP2 nach Pinfolge des Moduls (GND-VCC-SCL-SDA: JP1 1-2, JP2 1-2). C31-C33 direkt an J4", 17.78, 274.32, size=1.27, bold=False)
pe.text("DC=High: SSD1309 unter 0x3D, SH1106 unter 0x3C -> automatische Erkennung. RES nur am 2,42\"", 17.78, 278.13, size=1.27, bold=False)

pe.box(208.28, 139.7, 408.94, 281.94, "GPS Quectel L76K + passive Patch-Antenne")
pe.add("YARC:L76K", "U9", "L76K", 276.86, 190.5,
       nets={"8": "+3V3", "6": "GPS_VBCKP", "3": "GPS_RX", "2": "GPS_TX", "4": "GPS_PPS", "11": "GPS_RF",
             "1": "GND", "10": "GND", "12": "GND"},
       fields={"MPN": "Quectel L76KB-A58", "Bezug": "JLC/LCSC",
               "Hinweis": "Footprint L76 gegen Land Pattern L76K pruefen"})
C(pe, "C36", "10u", 226.06, 172.72, "+3V3", "GND")
C(pe, "C37", "100n", 238.76, 172.72, "+3V3", "GND")
# Pi-Anpassung nach Quectel-Referenz: R56 0 Ohm, C38/C39 nicht bestueckt. 50-Ohm-Leitung, so kurz wie moeglich.
pe.add("Device:R", "R56", "0", 320.04, 180.34, r=90, nets={"1": "GPS_RF", "2": "ANT_FEED"}, fp=FP_R0402,
       fields={"Bezug": "JLC/LCSC"})
pe.add("Device:C", "C38", "NB", 309.88, 193.04, nets={"1": "GPS_RF", "2": "GND"}, fp=FP_C0402,
       fields={"Hinweis": "nicht bestueckt (Antennenanpassung)"}, in_bom=False)
pe.add("Device:C", "C39", "NB", 330.2, 193.04, nets={"1": "ANT_FEED", "2": "GND"}, fp=FP_C0402,
       fields={"Hinweis": "nicht bestueckt (Antennenanpassung)"}, in_bom=False)
pe.add("Device:Antenna", "AE1", "Patch 25x25", 345.44, 172.72, nets={"1": "ANT_FEED"},
       fields={"MPN": "Passive Keramik-Patch 1575 MHz, 25x25x4 mm, 1 Stift", "Bezug": "AliExpress / LCSC",
               "Hinweis": "Auf der Deckelseite (B), Platinen-GND als Masseflaeche. Lage des Speisestifts am Bauteil pruefen"},
       fp="YARC:Patch_25x25_1Pin")
pe.add("Regulator_Linear:XC6206PxxxMR", "U7", "XC6206P332MR", 248.92, 236.22,
       nets={"3": "VBAT", "2": "GPS_VBCKP", "1": "GND"}, fields={"MPN": "Torex XC6206P332MR-G", "Bezug": "JLC/LCSC"})
C(pe, "C19", "1u", 228.6, 254.0, "VBAT", "GND")
C(pe, "C20", "1u", 269.24, 254.0, "GPS_VBCKP", "GND")
TP(pe, "TP9", "GPS_PPS", 320.04, 210.82)
for i, xx in enumerate([345.44, 360.68, 375.92, 391.16]):
    pe.add("Mechanical:MountingHole", f"H{i+1}", "M3", xx, 254.0, fp="MountingHole:MountingHole_3.2mm_M3")
pe.text("L76K: VCC 2,7-3,4 V (29 mA), LNA + SAW intern. SET offen = GPS + BeiDou. RESET/WAKEUP intern hochgezogen", 213.36, 270.51, size=1.27, bold=False)
pe.text("V_BCKP 1,4-3,6 V: 3,3 V aus dem Akku ueber U7 (Iq 1 uA) -> Warmstart. UART 9600 Bd (NMEA)", 213.36, 274.32, size=1.27, bold=False)
pe.text("Unter der Patch-Antenne auf beiden Lagen durchgehende GND-Flaeche, keine Leitungen", 213.36, 278.13, size=1.27, bold=False)

# ---------------------------------------------------------------------------
# LCSC-Teilenummern fuer die JLCPCB-Bestueckung (geprueft im JLC-Katalog 12.11.2026)
# ---------------------------------------------------------------------------
LCSC_BY_VALUE = {  # (Symbol, Wert) -> LCSC
    # Rev 2: Widerstaende 0603 (UNI-ROYAL 0603WAF..., geprueft 05.12.2026), 0 Ohm 0402
    ("Device:R", "5.1k"): "C23186", ("Device:R", "1k"): "C21190", ("Device:R", "100"): "C22775",
    ("Device:R", "100k"): "C25803", ("Device:R", "10k"): "C25804", ("Device:R", "1M"): "C22935",
    ("Device:R", "4.7k"): "C23162", ("Device:R", "6.8k"): "C23212", ("Device:R", "3.3k"): "C22978",
    ("Device:R", "47k"): "C25819", ("Device:R", "0"): "C17168",
    # C: 100n/1u in 0603 (Rev 2), 4,7u/10u in 0805, 22u/100u in 1206
    ("Device:C", "10u"): "C15850", ("Device:C", "4.7u"): "C1779", ("Device:C", "100n"): "C14663",
    ("Device:C", "22u"): "C12891", ("Device:C", "1u"): "C15849",
    ("Device:C", "1n"): "C46653", ("Device:C", "100u"): "C15008",
}
LCSC_BY_REF = {
    "J1": "C165948", "U1": "C7519", "D7": "C2925443", "U2": "C16581", "TH1": "C13564", "F1": "C210837",
    "U3": "C351410", "Q1": "C20917", "Q2": "C20917", "D3": "C2480", "D4": "C37704",
    "Q3": "C15127", "Q4": "C15127", "Q6": "C15127", "Q5": "C8545", "Q7": "C8545", "Q8": "C8545", "Q9": "C8545",
    "Q10": "C8545", "U4": "C500795", "U5": "C2913202", "SW1": "C318884", "SW2": "C318884",
    "BZ1": "C910763", "D6": "C81598", "U7": "C5446",
    # neu Rev 2: DRV8837 und L76K geprueft 05.12.2026, LEDs im JLC-Katalog pruefen
    "Q11": "C15127", "Q13": "C15127", "Q12": "C8545", "Q14": "C8545", "Q15": "C15127", "Q16": "C8545",
    "U8": "C39159", "U9": "C2916234",
    "D9": "C2286", "D8": "C2289",
    "D1": "C3034753", "D2": "C5564475",   # Kingbright APA1606 seitlich (Extended), Lagerbestand vor Bestellung pruefen
}
# Bedrahtete Teile, Antenne, Testpunkte, Loetbruecken, nicht bestueckte Teile: nicht von JLC bestueckt
JLC_EXCLUDE = {"BT1", "AE1", "J3", "J4", "J6", "J7", "JP1", "JP2", "JP3", "C34", "C35", "C38", "C39"}
for _sh in prj.sheets:
    for _p in _sh.parts:
        if _p.ref.startswith(("#", "TP", "H")) or _p.ref in JLC_EXCLUDE:
            continue
        code = LCSC_BY_REF.get(_p.ref) or LCSC_BY_VALUE.get((_p.lib_id, _p.value))
        if not code:
            raise SystemExit(f"Keine LCSC-Nummer fuer {_p.ref} ({_p.lib_id} {_p.value})")
        _p.fields["LCSC"] = code

if __name__ == "__main__":
    prj.write()
    nets = prj.intended_nets()
    import json
    json.dump({k: sorted(map(list, v)) for k, v in nets.items()}, open(os.path.join(os.path.dirname(__file__), "intended_nets.json"), "w"), indent=1)
    print("Schaltplan geschrieben:", len(nets), "Netze,", sum(len(s.parts) for s in prj.sheets), "Bauteile")
