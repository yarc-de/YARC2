/**
 * @file    utc_time.hpp
 * @brief   Zeitpunkte in UTC (Sekunden seit 1970) und Umrechnung in Datum/Uhrzeit.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Die Box hat keine gepufferte Uhr, die Zeit kommt als UTC aus dem GPS
 * (Firmware-Konzept 3.5). Für die Anzeige rechnet die Box mit dem UTC-Offset,
 * den das Abenteuer im Zeitfenster mitbringt (ISO 8601, z. B. „+01:00“).
 * Ohne Zeitzonen-Datenbank: Bei Zeitumstellung zwischen Planung und Spiel
 * zeigt die Box die Uhrzeit mit dem Offset der Planung.
 */
#pragma once
#include <cstdint>

namespace yarc {

/** Zeitpunkt in Sekunden seit 1970-01-01 00:00 UTC. */
using UtcTime = int64_t;

/** Datum und Uhrzeit zerlegt (ohne Zeitzone). */
struct CivilTime {
    int year;
    int month;  ///< 1–12
    int day;    ///< 1–31
    int hour;   ///< 0–23
    int minute; ///< 0–59
    int second; ///< 0–59
};

/**
 * @brief Datum und Uhrzeit → Sekunden seit 1970 (proleptischer gregorianischer Kalender).
 * @param offsetMin UTC-Offset der Angabe in Minuten (z. B. 60 für „+01:00“)
 */
UtcTime toUtc(const CivilTime &c, int offsetMin = 0);

/**
 * @brief Sekunden seit 1970 → Datum und Uhrzeit mit Offset.
 * @param offsetMin UTC-Offset in Minuten, um den die Ortszeit verschoben ist
 */
CivilTime toCivil(UtcTime t, int offsetMin = 0);

} // namespace yarc
