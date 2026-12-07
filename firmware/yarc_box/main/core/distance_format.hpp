/**
 * @file    distance_format.hpp
 * @brief   Entfernungsstufen und Zahlenformat der Anzeige (App-Konzept 3.1).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Gleiche Stufen wie die App (distance.dart):
 * - metrisch: ab 2 km ganze km (ca.), 1–2 km mit einer Nachkommastelle (ca.), darunter m
 * - imperial: ab 1,25 mi ganze mi (ca.), 0,6–1,25 mi mit einer Nachkommastelle (ca.), darunter ft bzw. yd
 */
#pragma once
#include <string>

#include "adventure.hpp"
#include "lang.hpp"

namespace yarc {

/** Formatierte Entfernung. */
struct DistanceText {
    bool approx = false; ///< „ca.“-Stufe (Text distApprox statt dist)
    std::string value;   ///< z. B. „12,4 km“
};

class DistanceFormat {
public:
    /** Grenze „nah“ für den Ton (Firmware-Konzept 6.5). */
    static constexpr float kNearM = 500;

    /**
     * @brief Entfernung in der Stufe und Einheit der Anzeige.
     * @param meters Entfernung
     * @param units  metrisch oder imperial
     * @param lang   Sprache (Dezimal- und Tausendertrennzeichen)
     * @param yards  imperial unter 0,6 mi in Yards statt Fuß (Großbritannien)
     */
    static DistanceText format(double meters, Units units, Lang lang, bool yards = false);

    /**
     * @brief Ganzer Satz fürs Display, z. B. „Noch ca. 12,4 km“ (Texte dist/distApprox).
     */
    static std::string sentence(const DistanceText &d, Lang lang);

    /**
     * @brief Zahl mit Trennzeichen der Sprache.
     *
     * Englisch: 1,234.5 · Deutsch/Italienisch/Spanisch: 1.234,5 · Französisch:
     * 1 234,5 mit geschütztem Leerzeichen U+00A0. Die App nimmt dort U+202F,
     * das die Schrift der Box nicht hat.
     * @param decimals Nachkommastellen (0 oder 1)
     */
    static std::string formatNumber(double v, int decimals, Lang lang);

    /** @brief true unter 500 m (zwei aufsteigende Töne statt einem tiefen). */
    static bool isNear(double meters) { return meters < kNearM; }
};

} // namespace yarc
