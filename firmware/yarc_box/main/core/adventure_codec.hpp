/**
 * @file    adventure_codec.hpp
 * @brief   Abenteuer als CBOR (Schlüssel wie das JSON der App) lesen und
 *          schreiben, mit Prüfung (BLE-Protokoll 5).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Die App wandelt ihr Abenteuer-JSON (model.dart, Adventure.toJson) direkt
 * nach CBOR. Was nur die App braucht (Karten, Medien, Finale, Skin) wird
 * übergangen. Zeitpunkte sind ISO-8601-Texte mit Offset.
 */
#pragma once
#include <string>
#include <string_view>

#include "adventure.hpp"
#include "utc_time.hpp"

namespace yarc {

class AdventureCodec {
public:
    /** Größte Übertragung (Firmware-Konzept 6.1). */
    static constexpr size_t kMaxBytes = 32 * 1024;
    /** Höchste Schema-Version, die die Box versteht (App: adventureSchema). */
    static constexpr int kSchema = 1;

    /**
     * @brief CBOR → Abenteuer.
     * @param data  CBOR-Bytes
     * @param out   Ziel. Wird nur bei Erfolg vollständig geschrieben, sonst bleibt
     *              ein Teilstand (der Aufrufer nimmt dafür ein eigenes Objekt).
     * @param error bei Fehler: was nicht passt, z. B. „waypoints[2].radius“
     * Achtung Stack: Adventure ist ca. 9,5 KB, out darf nicht auf dem Stack liegen.
     */
    static bool decode(std::string_view data, Adventure &out, std::string &error);

    /** @brief Abenteuer → CBOR (für adventureRead und das Test-Abenteuer). */
    static std::string encode(const Adventure &a);

    /**
     * @brief ISO-8601-Zeitpunkt lesen: „2026-12-24T16:00:00+01:00“, „…Z“,
     *        Sekundenbruchteile erlaubt, Sekunden optional. Ohne Angabe gilt UTC.
     * @param offsetMin Offset des Textes in Minuten (für die Anzeige)
     */
    static bool parseIsoTime(std::string_view s, UtcTime &utc, int16_t &offsetMin);

    /** @brief Zeitpunkt als ISO-8601-Text mit Offset, z. B. „2026-12-24T16:00:00+01:00“. */
    static std::string formatIsoTime(UtcTime utc, int16_t offsetMin);
};

} // namespace yarc
