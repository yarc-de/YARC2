/**
 * @file    debug_console.hpp
 * @brief   Befehle über die USB-Konsole (idf.py monitor) zum Testen ohne
 *          Hinausgehen: simulierte Position, Uhrzeit, GPS-Qualität, Taster.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Nur für die Entwicklung. Die Befehle laufen im Konsolen-Task und greifen
 * nur über thread-sichere Wege zu: Gps::sim*(), SimScript und Events in die
 * Queue. Den Spielstand ändert nur der Ablauf-Task.
 */
#pragma once

#include "adventure.hpp"
#include "event_queue.hpp"
#include "gps.hpp"
#include "test_adventure.hpp"

namespace yarc {

class DebugConsole {
public:
    /**
     * @brief Konsole starten (REPL über USB-Serial-JTAG) und Befehle anmelden.
     * Alle Verweise müssen die ganze Laufzeit gültig bleiben.
     */
    static void start(Gps &gps, SimScript &script, EventQueue &queue, const Adventure &adventure);
};

} // namespace yarc
