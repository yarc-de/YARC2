/**
 * @file    params.hpp
 * @brief   Parameter der Box (per App einstellbar) mit Standardwerten aus
 *          Firmware-Konzept 6 und BLE-Protokoll 4.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Es gibt genau ein Params-Objekt (main.cpp). BoxController und
 * LockController halten Verweise darauf, damit Änderungen per App überall
 * sofort gelten. Gespeichert wird es von Storage im NVS (als Datenblock:
 * nur einfache Felder, keine Zeiger).
 */
#pragma once
#include <cstdint>

#include "lang.hpp"
#include "volume.hpp"

namespace yarc {

struct Params {
    uint16_t servoClosedUs = 1000; ///< Endlage „zu“ (6.3), erlaubt 500–2500 µs
    uint16_t servoOpenUs = 2000;   ///< Endlage „auf“ (6.3), erlaubt 500–2500 µs
    uint8_t minSatellites = 5;     ///< Mindestzahl Satelliten für eine gültige Position (6.2)
    float maxHdop = 2.5f;          ///< höchstes HDOP für eine gültige Position (6.2)
    uint16_t autoOffS = 30;        ///< Auto-Aus ohne Bedienung, nur am Akku (3.4)
    Volume volume = Volume::Loud;  ///< Lautstärke der Töne (6.5)
    bool ledEnabled = true;        ///< LED-Ring an/aus (6.4)
    uint8_t brightness = 0x80;     ///< Display-Helligkeit 0–255 (6.8)
    bool rotated = false;          ///< Display um 180° gedreht (6.8)
    Lang boxLanguage = Lang::De;   ///< Sprache der Systemtexte (5.1), beim ersten Koppeln von der App gesetzt
    bool yards = false;            ///< imperial unter 0,6 mi in Yards statt Fuß (Großbritannien)
    char bleName[13] = "";         ///< eigener Bluetooth-Name, leer = „YARC-“ + MAC (6.8)
    bool gpsSimulated = false;     ///< GPS simulieren statt Modul an J5 (Entwicklung, Box ohne GPS)
};

} // namespace yarc
