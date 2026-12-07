/**
 * @file    log_entry.hpp
 * @brief   Protokolleintrag (32 Byte) und Ringpuffer-Rechnung für 200 Einträge
 *          (Firmware-Konzept 6.6).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Das Format ist fest, weil es so in der Datei steht und später per Bluetooth
 * an die App geht (Aktivierungskarte). Alles little-endian (ESP32 und Mac).
 */
#pragma once
#include <cstdint>

#include "game_engine.hpp"

namespace yarc {

/** Ergebnis eines Protokolleintrags. Werte nicht ändern (Dateiformat). */
enum class LogResult : uint8_t {
    Counted = 0,    ///< Entfernung, Versuch gezählt
    NotCounted = 1, ///< Entfernung, 50-m-Regel/Simulation/Besitzer: nicht gezählt
    Reached = 2,    ///< Wegpunkt erreicht
    Finished = 3,   ///< letzter Wegpunkt erreicht
    TooEarly = 4,   ///< richtiger Ort, zu früh
    TooLate = 5,    ///< Zeitfenster vorbei
    NoGps = 6,      ///< kein Fix bis zur Zeitgrenze
    BadGps = 7,     ///< Fix zu ungenau
    Locked = 8,     ///< gesperrt, nicht ausgewertet
};

/** Kennzeichen im Feld flags. */
enum LogFlag : uint8_t {
    kLogSimulated = 0x01, ///< Position aus der Simulation
    kLogLockedNow = 0x02, ///< mit diesem Versuch gesperrt
    kLogHasPos = 0x04,    ///< lat/lon gültig
};

#pragma pack(push, 1)
/** Ein Eintrag, genau 32 Byte. */
struct LogEntry {
    uint32_t utc = 0;        ///< Zeitpunkt (UTC, Sekunden seit 1970), 0 = unbekannt
    int32_t lat1e7 = 0;      ///< Breite × 10⁷
    int32_t lon1e7 = 0;      ///< Länge × 10⁷
    uint32_t distanceM = 0;  ///< Entfernung zum ausgewerteten Wegpunkt, gerundet
    uint8_t waypoint = 0;    ///< ausgewerteter Wegpunkt, 0-basiert
    LogResult result = LogResult::Counted;
    uint8_t satellites = 0;
    uint8_t hdop10 = 0;      ///< HDOP × 10, höchstens 255
    uint16_t vsysMv = 0;     ///< Akkuspannung, 0 = am USB
    uint8_t flags = 0;       ///< LogFlag
    uint8_t attemptsLeft = 0xFF; ///< danach übrige Versuche, 0xFF = unbegrenzt
    uint8_t reserved[8] = {};    ///< frei für später, 0

    /**
     * @brief Eintrag zu einer Auswertung.
     * @param r     Ergebnis von GameEngine::evaluate
     * @param pos   gemessene Position
     * @param utc   Zeit der Messung
     * @param sats  Satelliten, @param hdop HDOP
     * @param vsysMv Akkuspannung (0 = USB), @param simulated aus der Simulation
     */
    static LogEntry fromResult(const EvalResult &r, const GeoPoint &pos, UtcTime utc, int sats, float hdop,
                               int vsysMv, bool simulated);

    /** @brief Eintrag zu einer gescheiterten Messung (kein GPS, zu ungenau). */
    static LogEntry gpsFailure(bool noFix, uint8_t waypoint, UtcTime utc, int sats, float hdop, int vsysMv,
                               bool simulated);

    /** @brief Position zurück in Grad. */
    GeoPoint pos() const { return {lat1e7 / 1e7, lon1e7 / 1e7}; }
};
#pragma pack(pop)
static_assert(sizeof(LogEntry) == 32, "LogEntry muss 32 Byte haben (Dateiformat)");

/** @brief Kurzer deutscher Text zum Ergebnis (Konsole, Service). */
const char *toString(LogResult r);

/**
 * @brief Rechnung des Ringpuffers: welcher Platz als Nächstes, wo der i-te Eintrag steht.
 * Index 0 = ältester Eintrag.
 */
class LogRing {
public:
    static constexpr int kCapacity = 200;

    /** @brief Stand übernehmen (aus der Datei). Ungültige Werte → leer. */
    void restore(int head, int count);

    /** @brief Platz für einen neuen Eintrag. Ist der Puffer voll, fällt der älteste weg. */
    int push();

    /** @brief Platz des i-ten Eintrags (0 = ältester). -1, wenn es ihn nicht gibt. */
    int slotOf(int index) const;

    int head() const { return head_; }
    int count() const { return count_; }
    void clear() { head_ = count_ = 0; }

private:
    int head_ = 0;  ///< Platz des ältesten Eintrags
    int count_ = 0; ///< belegte Plätze
};

} // namespace yarc
