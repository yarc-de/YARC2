/**
 * @file    storage.hpp
 * @brief   Parameter und Spielstand im NVS (Firmware-Konzept 7.2).
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Namensraum „yarc“, je ein Blob für Parameter und Spielstand. Jeder Blob
 * beginnt mit einer Formatversion: Passt sie nicht (neue Firmware mit
 * geändertem Format), gelten die Standardwerte. Ein NVS-Commit ist atomar,
 * auch bei plötzlichem Stromausfall bleibt der alte oder der neue Stand.
 * Thread: nur Ablauf-Task.
 */
#pragma once
#include <cstdint>

#include "game_state.hpp"
#include "params.hpp"

namespace yarc {

class Storage {
public:
    /**
     * @brief NVS starten. Ist die Partition voll oder von einer neueren
     *        NVS-Version, wird sie gelöscht (Standardwerte).
     * @return false, wenn kein Speicher nutzbar ist (Box läuft dann ohne Speichern)
     */
    bool init();

    /**
     * @brief Parameter laden.
     * @param out bleibt unverändert (Standardwerte), wenn nichts Passendes gespeichert ist
     * @return true, wenn gespeicherte Werte geladen wurden
     */
    bool loadParams(Params &out);

    /** @brief Parameter speichern (schreibt NVS). */
    bool saveParams(const Params &p);

    /**
     * @brief Spielstand laden, nur wenn er zum Abenteuer passt.
     * @param adventureId Kennung des aktiven Abenteuers (AdventureId::of)
     * @param out         bleibt unverändert, wenn nichts Passendes gespeichert ist
     * @return true, wenn geladen
     */
    bool loadGameState(uint32_t adventureId, GameState &out);

    /** @brief Spielstand mit Abenteuer-Kennung speichern (schreibt NVS, ca. 10–20 ms). */
    bool saveGameState(uint32_t adventureId, const GameState &s);

    /**
     * @brief Schlossstatus laden.
     * @return 0 = offen, 1 = verriegelt, -1 = unbekannt (noch nie bewegt)
     */
    int loadLockState();

    /** @brief Schlossstatus speichern (true = verriegelt). */
    bool saveLockState(bool locked);

    /**
     * @brief Werksreset: ganze NVS-Partition löschen (Parameter, Spielstand,
     *        Schlossstatus, Bluetooth-Kopplungen). Danach ist kein Speichern
     *        mehr möglich, der Aufrufer startet neu.
     */
    void eraseAll();

    /** @brief Gespeicherten Spielstand löschen. */
    bool eraseGameState();

private:
    /** Blob lesen. @return true, wenn vorhanden und genau size Byte groß */
    bool readBlob(const char *key, void *data, size_t size);
    /** Blob schreiben und committen. */
    bool writeBlob(const char *key, const void *data, size_t size);

    bool ok_ = false;
    uint32_t handle_ = 0; ///< nvs_handle_t
};

} // namespace yarc
