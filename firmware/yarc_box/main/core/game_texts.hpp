/**
 * @file    game_texts.hpp
 * @brief   Display-Zeilen zu Spielstand und Auswertung (wie idleLines/press in der App).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Spieltexte erscheinen in der Sprache des Abenteuers (Firmware-Konzept 5.1).
 * Eine Zeile kann länger als 16 Zeichen sein (Zeitpunkte mit Datum). Das
 * Umbrechen beim Zeichnen erledigen die Screens (Schritt 4).
 */
#pragma once
#include <array>
#include <string>
#include <string_view>

#include "game_engine.hpp"

namespace yarc {

/** Zeichen je Zeile der großen Schrift (8 px auf 128 px). */
constexpr int kDisplayChars = 16;

/** Zeilen für den Bildschirm, höchstens kMax. */
struct DisplayLines {
    static constexpr int kMax = 8;
    std::array<std::string, kMax> line;
    int count = 0;

    /** @brief Zeile anhängen. Ist kein Platz mehr, wird sie verworfen. */
    void add(std::string s)
    {
        if (count < kMax) line[count++] = std::move(s);
    }
    /** @brief Alle Zeilen einer anderen Liste anhängen. */
    void add(const DisplayLines &o)
    {
        for (int i = 0; i < o.count; i++) add(o.line[i]);
    }
};

class GameTexts {
public:
    /**
     * @brief Ruhebild nach dem Einschalten: „Wegpunkt n/N“ und Startnachricht,
     *        bzw. „Box ist offen“ nach dem letzten Wegpunkt.
     * @param e Engine mit geladenem Abenteuer
     */
    static DisplayLines idle(const GameEngine &e);

    /**
     * @brief Zeilen zu einem Ergebnis von GameEngine::evaluate.
     *
     * NoAdventure liefert keine Zeilen: Der Text dazu ist ein Systemtext in der
     * Box-Sprache, den der Aufrufer zeigt.
     * @param e   Engine nach der Auswertung
     * @param r   Ergebnis
     * @param now aktuelle Zeit (für „heute“ bei Zeitpunkten)
     * @param yards imperial unter 0,6 mi in Yards (Großbritannien)
     */
    static DisplayLines result(const GameEngine &e, const EvalResult &r, UtcTime now, bool yards = false);

    /**
     * @brief Nachricht des Abenteuers in Zeilen: an '\n' trennen, zu lange
     *        Zeilen an Wortgrenzen umbrechen, zu lange Wörter hart teilen.
     * @param text  UTF-8
     * @param width Zeichen je Zeile
     */
    static DisplayLines wrap(std::string_view text, int width = kDisplayChars);
};

} // namespace yarc
