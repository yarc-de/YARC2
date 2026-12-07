/**
 * @file    game_engine.hpp
 * @brief   Spielregeln der YARC-Box: Auswertung einer Position gegen den
 *          aktiven Wegpunkt (Entfernung, Zeitfenster, Versuche).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Gleiche Regeln wie die App (game.dart, Game.press), damit App-Vorschau und
 * Box gleich entscheiden. Reihenfolge der Prüfungen: Architektur 2.2.
 * Die Engine kennt keine Hardware und keine Zeitgeber: Position und Uhrzeit
 * kommen als Parameter, Speichern und Anzeigen erledigt der Aufrufer.
 */
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

#include "adventure.hpp"
#include "game_state.hpp"

namespace yarc {

/** Abstand zum letzten gezählten Versuch, unter dem ein Druck nicht noch einmal zählt (m). */
constexpr double kRepeatRadiusM = 50;

/** Zustand des Spiels aus Sicht der Box (Firmware-Konzept 3.1). */
enum class Phase : uint8_t {
    Empty,    ///< kein Abenteuer geladen
    Ready,    ///< Spiel läuft
    Locked,   ///< Versuche aufgebraucht (nur Rettungscode oder Besitzer helfen)
    Finished, ///< letzter Wegpunkt erreicht, Box offen
};

/** Wie eine Auswertung wirkt. */
enum class EvalMode : uint8_t {
    Play,    ///< Tastendruck im Spiel: kann einen Versuch zählen
    Free,    ///< zählt nie als Versuch, der Spielstand läuft aber weiter (autoNext, Simulation „mit Spielstand“)
    Preview, ///< ändert nichts (Simulation „nur anzeigen“, „vom Besitzer geöffnet“)
};

/** Ergebnis einer Auswertung. */
enum class Outcome : uint8_t {
    NoAdventure,     ///< kein Abenteuer geladen
    AlreadyFinished, ///< Box schon geöffnet
    Locked,          ///< keine Versuche mehr
    TooLate,         ///< Zeitfenster vorbei, zählt nicht
    TooEarly,        ///< am richtigen Ort, aber zu früh, zählt nicht
    Distance,        ///< nicht im Radius: Entfernung
    Reached,         ///< Wegpunkt erreicht, nächster ist aktiv
    Finished,        ///< letzter Wegpunkt erreicht: Box öffnen
};

/** Welche Zeitfenster-Zeile zur Entfernung gehört. */
enum class WindowHint : uint8_t {
    None,  ///< kein Zeitfenster
    From,  ///< zu früh: „ab …“
    Until, ///< im Fenster: „bis …“
};

/** Alles, was Anzeige, Töne, Protokoll und Speichern über eine Auswertung wissen müssen. */
struct EvalResult {
    Outcome outcome = Outcome::NoAdventure;
    double distanceM = -1;              ///< Entfernung zum ausgewerteten Wegpunkt, -1 = keine
    bool counted = false;               ///< dieser Druck hat einen Versuch verbraucht
    bool stateChanged = false;          ///< Spielstand geändert → speichern
    int attemptsLeft = -1;              ///< verbleibende Versuche danach, -1 = unbegrenzt
    WindowHint window = WindowHint::None;
    uint8_t waypoint = 0;               ///< ausgewerteter Wegpunkt, 0-basiert
    bool lockedNow = false;             ///< mit diesem Versuch gesperrt
    bool openBox = false;               ///< Servo öffnen (Finished, nicht in Preview)
    bool continueNext = false;          ///< autoNext: gleich den neuen Wegpunkt messen (EvalMode::Free)
};

class GameEngine {
public:
    /**
     * @brief Engine für ein Abenteuer. Das Abenteuer muss länger leben als die Engine.
     * @param adventure aktives Abenteuer (count = 0: kein Abenteuer)
     */
    explicit GameEngine(const Adventure &adventure) : adv_(adventure) {}

    /** @brief Spielstand zum Speichern. */
    const GameState &state() const { return state_; }

    /**
     * @brief Gespeicherten Spielstand übernehmen. Ungültige Werte (Wegpunkt
     *        außerhalb des Abenteuers) setzen das Spiel auf Anfang.
     */
    void setState(const GameState &s);

    const Adventure &adventure() const { return adv_; }

    /** @brief Aktueller Zustand (Gesperrt abgeleitet aus den Versuchen). */
    Phase phase() const;

    /** @brief Verbleibende Versuche: Minimum aus Wegpunkt- und Gesamtgrenze, -1 = unbegrenzt. */
    int attemptsLeft() const;

    /** @brief Aktiver Wegpunkt. Nur gültig, wenn ein Abenteuer geladen ist. */
    const Waypoint &active() const { return adv_.waypoints[state_.waypoint]; }

    /**
     * @brief Position auswerten (Tastendruck mit gültiger, gemittelter GPS-Position).
     *
     * Ändert je nach Modus den Spielstand (Versuche, Wegpunkt, geöffnet).
     * Ist die Box „vom Besitzer geöffnet“, wirkt jeder Modus wie Preview.
     * @param pos  Position
     * @param now  aktuelle Zeit (UTC aus dem GPS)
     * @param mode Play, Free oder Preview
     * @return Ergebnis für Anzeige, Töne, Protokoll und Speichern
     */
    EvalResult evaluate(const GeoPoint &pos, UtcTime now, EvalMode mode = EvalMode::Play);

    /**
     * @brief Rettungscode prüfen. Richtig → Versuche zurückgesetzt (Gesperrt → Bereit).
     *
     * Vergleich wie in der App: ohne Groß-/Kleinschreibung und Leerzeichen, „O“ = „0“.
     * @return false bei falschem Code oder wenn das Abenteuer keinen hat
     */
    bool applyRescueCode(std::string_view code);

    /** @brief Versuche und letzte gezählte Position zurücksetzen (Besitzer per App). */
    void resetAttempts();

    /** @brief Spiel neu starten: Wegpunkt 1, keine Versuche, nicht geöffnet („Verriegeln und neu starten“). */
    void restart();

    /** @brief „Vom Besitzer geöffnet“ setzen (Öffnen per App) oder löschen (Verriegeln und fortsetzen). */
    void setOwnerOpened(bool opened) { state_.ownerOpened = opened; }

    /** @brief Startbild mit Titel gezeigt, ab jetzt nicht mehr. */
    void markStarted() { state_.started = true; }

private:
    /** Verbleibende Versuche für einen Spielstand (siehe attemptsLeft). */
    int attemptsLeftFor(const GameState &s) const;

    const Adventure &adv_;
    GameState state_;
};

/** @brief Code vereinheitlichen: Großbuchstaben, ohne Leerraum, „O“ → „0“ (App: normalizeCode). */
std::string normalizeCode(std::string_view s);

} // namespace yarc
