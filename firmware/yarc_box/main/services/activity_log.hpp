/**
 * @file    activity_log.hpp
 * @brief   Protokoll der Messungen: Ringpuffer mit 200 Einträgen in einer Datei
 *          auf LittleFS (Firmware-Konzept 6.6, 7.2).
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Datei /data/log.bin: 16 Byte Kopf (Kennung, Version, Anfang, Anzahl), dann
 * 200 Plätze à 32 Byte. Je Eintrag wird der Platz und danach der Kopf
 * geschrieben. Bricht der Strom dazwischen ab, fehlt höchstens der neueste
 * Eintrag. Thread: nur Ablauf-Task (Konsole liest nur über Events/Logs).
 */
#pragma once

#include "log_entry.hpp"

namespace yarc {

class ActivityLog {
public:
    /** Einhängepunkt von LittleFS. */
    static constexpr const char *kBasePath = "/data";

    /**
     * @brief LittleFS auf der Partition „storage“ einhängen (bei Bedarf
     *        formatieren) und den Kopf der Protokolldatei lesen.
     * @return false, wenn das Dateisystem fehlt (Box läuft ohne Protokoll)
     */
    bool init();

    /** @brief Eintrag anhängen, der älteste fällt bei vollem Puffer weg. */
    bool append(const LogEntry &e);

    /** @brief Anzahl Einträge. */
    int count() const { return ring_.count(); }

    /**
     * @brief Eintrag lesen.
     * @param index 0 = ältester, count() - 1 = neuester
     */
    bool read(int index, LogEntry &out) const;

    /** @brief Protokoll leeren (neues Spiel). */
    bool clear();

private:
    bool writeHeader(); ///< Kopf mit Anfang und Anzahl schreiben

    bool ok_ = false;
    LogRing ring_;
};

} // namespace yarc
