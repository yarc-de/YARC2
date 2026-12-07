/**
 * @file    adventure_id.hpp
 * @brief   Kennung eines Abenteuers (CRC32), um gespeicherten Spielstand und
 *          Abenteuer zusammenzuhalten.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Gehört ein gespeicherter Spielstand zu einem anderen Abenteuer (neu
 * übertragen oder Firmware mit anderem Test-Abenteuer), beginnt das Spiel
 * von vorn, statt mit fremden Wegpunkt-Nummern weiterzumachen.
 */
#pragma once
#include <cstddef>
#include <cstdint>

#include "adventure.hpp"

namespace yarc {

class AdventureId {
public:
    /**
     * @brief Kennung über alle Felder, die das Spiel beeinflussen
     *        (Titel, Einstellungen, Wegpunkte mit Texten).
     * @return CRC32, 0 für „kein Abenteuer“
     */
    static uint32_t of(const Adventure &a);

    /**
     * @brief CRC32 (IEEE 802.3, wie zlib) fortsetzen.
     * @param crc bisheriger Wert, 0 zum Start
     */
    static uint32_t crc32(uint32_t crc, const void *data, size_t len);
};

} // namespace yarc
