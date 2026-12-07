/**
 * @file    adventure_store.hpp
 * @brief   Das aktive Abenteuer als CBOR-Datei auf LittleFS (Firmware-Konzept 7.2).
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Datei /data/adv.cbor. Schreiben erst in /data/adv.tmp, dann umbenennen:
 * Bricht der Strom ab, bleibt das alte Abenteuer vollständig erhalten.
 * LittleFS hängt ActivityLog::init() ein. Thread: nur Ablauf-Task.
 */
#pragma once
#include <string>

#include "adventure.hpp"

namespace yarc {

class AdventureStore {
public:
    /**
     * @brief Gespeichertes Abenteuer laden und prüfen.
     * @param out Ziel (nicht auf dem Stack, ca. 9,5 KB)
     * @return false, wenn keins da ist oder die Datei nicht passt
     */
    bool load(Adventure &out);

    /** @brief CBOR-Bytes sicher speichern (temporäre Datei, dann umbenennen). */
    bool save(const std::string &cbor);

    /** @brief Rohdaten der Datei lesen (adventureRead), leer wenn keine. */
    std::string read();

    /** @brief Abenteuer löschen (Werksreset). */
    void remove();
};

} // namespace yarc
