/**
 * @file    test_adventure.hpp
 * @brief   Fest eingebautes Test-Abenteuer und Ablauf für das simulierte GPS.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Bis Abenteuer per App übertragen werden (Schritt 5), spielt die Box dieses
 * Abenteuer. Das Skript liefert je Messung eine simulierte Position (und
 * Uhrzeit), sodass ein ganzer Durchlauf am Schreibtisch geht:
 * Entfernung „ca.“, Entfernung, 50-m-Regel, Erreichen mit autoNext,
 * zu früh, Zeitfenster und Versuche, Schluss.
 */
#pragma once
#include <atomic>
#include <cstdint>

#include "adventure.hpp"
#include "geo.hpp"
#include "utc_time.hpp"

namespace yarc {

/** Ein Schritt des Simulationsskripts. */
struct SimStep {
    int8_t waypoint;     ///< Wegpunkt, auf den sich die Position bezieht (0-basiert)
    float northM;        ///< Abstand nach Norden in m (negativ = Süden)
    int16_t localMinute; ///< Ortszeit als Minuten nach Mitternacht, -1 = Uhr läuft weiter
};

class TestAdventure {
public:
    /** UTC-Offset der Testzeiten (+01:00, wie bei einer Planung im Winter in Deutschland). */
    static constexpr int16_t kOffsetMin = 60;

    /** @brief Abenteuer füllen: 3 Wegpunkte ab Kölner Dom je 1 km nach Norden. */
    static void build(Adventure &a);

    /** @brief Startzeit der Simulation: 24.12.2026 15:00 Ortszeit. */
    static UtcTime simStartTime();

    /** @brief UTC zu einer Ortszeit am selben Tag wie ref. */
    static UtcTime atLocalMinute(UtcTime ref, int minute);

    /** @brief Punkt m Meter nördlich von p. */
    static GeoPoint north(const GeoPoint &p, double m);
};

/**
 * @brief Ablauf der simulierten Positionen, ein Schritt je Messung.
 * Thread: next() nur Ablauf-Task, setEnabled()/reset() auch aus der Konsole.
 */
class SimScript {
public:
    /** @brief Nächsten Schritt holen. Am Ende bleibt der letzte stehen. */
    SimStep next();

    /**
     * @brief Schritte für schon erreichte Wegpunkte überspringen (nach einem
     *        Neustart mit gespeichertem Spielstand).
     * @param waypoint aktiver Wegpunkt, 0-basiert
     */
    void syncTo(int waypoint);

    /** @brief Wieder bei Schritt 1 beginnen. */
    void reset() { index_ = 0; }

    void setEnabled(bool on) { enabled_ = on; }
    bool enabled() const { return enabled_; }

    /** @brief Nummer des nächsten Schritts (0-basiert) und Gesamtzahl. */
    int index() const { return index_; }
    static int count();

private:
    std::atomic<int> index_{0};
    std::atomic<bool> enabled_{true};
};

} // namespace yarc
