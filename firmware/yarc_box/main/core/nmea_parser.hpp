/**
 * @file    nmea_parser.hpp
 * @brief   Auswertung der NMEA-Sätze des GPS-Moduls (NEO-6M o. ä.).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Zeichenweise füttern (UART-Bytes). Ausgewertet werden GGA (Position,
 * Satelliten, HDOP), RMC (Datum, Uhrzeit) und GSA (2D/3D). Talker beliebig
 * (GP, GN, GL …). Sätze mit falscher Prüfsumme werden verworfen.
 * Grundlage: Test-App (test_gps.c), hier ohne Anzeige und als Klasse.
 */
#pragma once
#include <cstdint>

#include "gps_fix.hpp"

namespace yarc {

class NmeaParser {
public:
    /** Längster NMEA-Satz laut Norm sind 82 Zeichen, etwas Reserve. */
    static constexpr int kMaxLine = 100;

    /**
     * @brief Ein Zeichen verarbeiten.
     * @return true, wenn gerade ein GGA-Satz fertig wurde: fix() ist neu (1 Hz)
     */
    bool feed(char c);

    /** @brief Stand nach dem letzten GGA-Satz, mit Uhrzeit aus dem letzten RMC-Satz. */
    const GpsFix &fix() const { return fix_; }

    uint32_t sentences() const { return sentences_; }           ///< gültige Sätze
    uint32_t checksumErrors() const { return checksumErrors_; } ///< verworfene Sätze

private:
    /** Fertige Zeile prüfen und auswerten. @return true bei GGA */
    bool line(char *s);

    char buf_[kMaxLine + 1] = {};
    int len_ = 0;
    GpsFix fix_;
    bool rmcValid_ = false; ///< letzter RMC-Satz mit Status „A“
    UtcTime rmcTime_ = 0;   ///< Zeit aus dem letzten RMC-Satz
    uint32_t sentences_ = 0;
    uint32_t checksumErrors_ = 0;
};

} // namespace yarc
