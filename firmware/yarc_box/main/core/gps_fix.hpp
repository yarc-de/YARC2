/**
 * @file    gps_fix.hpp
 * @brief   Eine GPS-Position mit Qualitätsangaben (Ergebnis je Sekunde).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstdint>

#include "geo.hpp"
#include "utc_time.hpp"

namespace yarc {

struct GpsFix {
    bool valid = false;     ///< Position vorhanden (GGA-Qualität > 0)
    GeoPoint pos;           ///< nur gültig mit valid
    bool hasTime = false;   ///< Datum und Uhrzeit aus RMC bekannt
    UtcTime time = 0;       ///< UTC, nur gültig mit hasTime
    uint8_t satellites = 0; ///< für die Position genutzte Satelliten
    float hdop = 99.9f;     ///< horizontale Genauigkeitsminderung, klein = gut
    bool fix3d = false;     ///< 3D-Fix laut GSA
};

/** Mindestqualität für eine gültige Position (Parameter, Firmware-Konzept 6.2). */
struct GpsQuality {
    uint8_t minSatellites = 5;
    float maxHdop = 2.5f;

    /** @brief true, wenn der Fix für eine Messung taugt (inklusive Uhrzeit für Zeitfenster). */
    bool good(const GpsFix &f) const
    {
        return f.valid && f.fix3d && f.hasTime && f.satellites >= minSatellites && f.hdop <= maxHdop;
    }
};

} // namespace yarc
