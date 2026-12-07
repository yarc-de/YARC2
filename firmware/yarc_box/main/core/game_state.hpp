/**
 * @file    game_state.hpp
 * @brief   Spielstand, der über das Ausschalten erhalten bleibt (Firmware-Konzept 3.1, 7.2).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Wird nach jedem gezählten Versuch und jedem Ereignis im NVS gespeichert
 * (Storage, Schritt 4). Nur einfache Felder, damit das Speichern als ein
 * Datenblock geht. „Gesperrt“ wird nicht gespeichert, sondern aus den
 * Versuchen abgeleitet (wie in der App).
 */
#pragma once
#include <cstdint>

#include "geo.hpp"

namespace yarc {

struct GameState {
    uint8_t waypoint = 0;          ///< aktiver Wegpunkt, 0-basiert
    uint16_t attemptsWaypoint = 0; ///< gezählte Versuche am aktiven Wegpunkt
    uint16_t attemptsTotal = 0;    ///< gezählte Versuche im ganzen Spiel
    bool hasLast = false;          ///< lastCounted gültig
    GeoPoint lastCounted;          ///< Position des letzten gezählten Versuchs am aktiven Wegpunkt
    bool finished = false;         ///< letzter Wegpunkt erreicht, Box offen
    bool ownerOpened = false;      ///< vom Besitzer per App geöffnet (Firmware-Konzept 3.4)
    bool started = false;          ///< schon einmal eingeschaltet (Startbild mit Titel nur beim ersten Mal)

    /** Feldweiser Vergleich (Speichern nur bei Änderung). */
    bool operator==(const GameState &) const = default;
};

} // namespace yarc
