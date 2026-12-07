/**
 * @file    params_codec.hpp
 * @brief   Parameter ↔ CBOR für getConfig/setConfig (BLE-Protokoll 4), mit
 *          Prüfung der Wertebereiche.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <string>

#include "cbor.hpp"
#include "params.hpp"

namespace yarc {

class ParamsCodec {
public:
    /** Anzahl der Schlüssel, die write() schreibt (für den Map-Kopf des Aufrufers). */
    static constexpr int kKeys = 13;

    /** @brief Alle Parameter als Schlüssel/Wert-Paare schreiben (ohne Map-Kopf). */
    static void write(CborWriter &w, const Params &p);

    /**
     * @brief Teilmenge aus einer Map übernehmen. Alles oder nichts: Ist ein
     *        Wert ungültig oder ein Schlüssel unbekannt, bleibt p unverändert.
     * @param map   CBOR-Map, Schlüssel wie in write()
     * @param p     Parameter, werden bei Erfolg geändert
     * @param error bei Fehler der betroffene Schlüssel
     * @return true bei Erfolg
     */
    static bool apply(const CborReader &map, Params &p, std::string &error);
};

/** @brief Sprachkürzel „de“, „en“ … */
const char *langCode(Lang l);

} // namespace yarc
