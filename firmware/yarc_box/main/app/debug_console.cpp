/**
 * @file    debug_console.cpp
 * @brief   Entwickler-Befehle über USB, siehe debug_console.hpp.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "debug_console.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "esp_console.h"
#include "esp_log.h"

namespace yarc {

namespace {

constexpr const char *TAG = "console";

/** Verweise für die Befehle (esp_console kennt keinen Kontextzeiger). */
struct Context {
    Gps *gps;
    SimScript *script;
    EventQueue *queue;
    const Adventure *adventure;
};
Context ctx;

const char *qualityName(SimQuality q)
{
    switch (q) {
    case SimQuality::Good: return "gut";
    case SimQuality::Bad: return "ungenau";
    case SimQuality::None: return "kein Fix";
    }
    return "?";
}

/** sim: Stand der Simulation ausgeben. */
int cmdStatus(int, char **)
{
    const GpsFix f = ctx.gps->latest();
    const CivilTime t = toCivil(ctx.gps->simTime(), TestAdventure::kOffsetMin);
    std::printf("GPS: %s, Qualität %s\n", ctx.gps->simulated() ? "Simulation" : "Modul an J5",
                qualityName(ctx.gps->simQuality()));
    std::printf("Sim-Zeit: %02d.%02d.%04d %02d:%02d (UTC%+d)\n", t.day, t.month, t.year, t.hour, t.minute,
                TestAdventure::kOffsetMin / 60);
    std::printf("Letzter Fix: %s %.6f %.6f, %u Sat, HDOP %.1f\n", f.valid ? "gültig" : "ungültig", f.pos.lat,
                f.pos.lon, f.satellites, f.hdop);
    std::printf("Skript: %s, nächster Schritt %d/%d\n", ctx.script->enabled() ? "an" : "aus",
                ctx.script->index() + 1, SimScript::count());
    for (int i = 0; i < ctx.adventure->count; i++) {
        const GeoPoint &p = ctx.adventure->waypoints[i].target;
        std::printf("Wegpunkt %d: %.6f %.6f\n", i + 1, p.lat, p.lon);
    }
    return 0;
}

/** pos <wp> <m>: m Meter nördlich von Wegpunkt wp (1-basiert), schaltet das Skript aus. */
int cmdPos(int argc, char **argv)
{
    if (argc != 3) {
        std::printf("Aufruf: pos <Wegpunkt 1..%d> <Meter nach Norden>\n", ctx.adventure->count);
        return 1;
    }
    const int wp = std::atoi(argv[1]);
    if (wp < 1 || wp > ctx.adventure->count) {
        std::printf("Wegpunkt %d gibt es nicht\n", wp);
        return 1;
    }
    const double m = std::atof(argv[2]);
    ctx.gps->simSetPosition(TestAdventure::north(ctx.adventure->waypoints[wp - 1].target, m));
    ctx.script->setEnabled(false);
    std::printf("Position: %.0f m nördlich von Wegpunkt %d (Skript aus)\n", m, wp);
    return 0;
}

/** latlon <lat> <lon>: Position direkt setzen. */
int cmdLatLon(int argc, char **argv)
{
    if (argc != 3) {
        std::printf("Aufruf: latlon <Breite> <Länge>, z. B. latlon 50.9413 6.9583\n");
        return 1;
    }
    ctx.gps->simSetPosition({std::atof(argv[1]), std::atof(argv[2])});
    ctx.script->setEnabled(false);
    std::printf("Position gesetzt (Skript aus)\n");
    return 0;
}

/** time <HH:MM>: Ortszeit am Tag der Simulation setzen. */
int cmdTime(int argc, char **argv)
{
    int h = 0, m = 0;
    if (argc != 2 || std::sscanf(argv[1], "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) {
        std::printf("Aufruf: time <HH:MM>, z. B. time 16:30\n");
        return 1;
    }
    ctx.gps->simSetTime(TestAdventure::atLocalMinute(ctx.gps->simTime(), h * 60 + m));
    std::printf("Sim-Zeit %02d:%02d\n", h, m);
    return 0;
}

/** gps sim|real|ok|bad|off */
int cmdGps(int argc, char **argv)
{
    const char *a = argc == 2 ? argv[1] : "";
    if (!std::strcmp(a, "sim")) ctx.gps->setSimulated(true);
    else if (!std::strcmp(a, "real")) ctx.gps->setSimulated(false);
    else if (!std::strcmp(a, "ok")) ctx.gps->simSetQuality(SimQuality::Good);
    else if (!std::strcmp(a, "bad")) ctx.gps->simSetQuality(SimQuality::Bad);
    else if (!std::strcmp(a, "off")) ctx.gps->simSetQuality(SimQuality::None);
    else {
        std::printf("Aufruf: gps sim|real|ok|bad|off\n");
        return 1;
    }
    std::printf("GPS: %s, Qualität %s\n", ctx.gps->simulated() ? "Simulation" : "Modul an J5",
                qualityName(ctx.gps->simQuality()));
    return 0;
}

/** script on|off|reset */
int cmdScript(int argc, char **argv)
{
    const char *a = argc == 2 ? argv[1] : "";
    if (!std::strcmp(a, "on")) ctx.script->setEnabled(true);
    else if (!std::strcmp(a, "off")) ctx.script->setEnabled(false);
    else if (!std::strcmp(a, "reset")) {
        ctx.script->reset();
        ctx.script->setEnabled(true);
    } else {
        std::printf("Aufruf: script on|off|reset\n");
        return 1;
    }
    std::printf("Skript %s, nächster Schritt %d/%d\n", ctx.script->enabled() ? "an" : "aus",
                ctx.script->index() + 1, SimScript::count());
    return 0;
}

/** press: wie ein kurzer Druck auf den Haupttaster. */
int cmdPress(int, char **)
{
    ctx.queue->post(EventType::ButtonShort);
    return 0;
}

/** reset: Spiel neu starten, Skript von vorn. */
int cmdReset(int, char **)
{
    ctx.script->reset();
    ctx.queue->post(EventType::ResetGame);
    std::printf("Spiel neu gestartet, Skript von vorn, Protokoll geleert\n");
    return 0;
}

/** state: Spielstand und Protokoll ins Log (der Ablauf-Task schreibt es). */
int cmdState(int, char **)
{
    ctx.queue->post(EventType::DebugDump);
    return 0;
}

/** lock: wie BOOT kurz (Verriegel-Countdown). */
int cmdLock(int, char **)
{
    ctx.queue->post(EventType::BootShort);
    return 0;
}

/** open: wie „Öffnen“ in der App (vom Besitzer geöffnet). */
int cmdOpen(int, char **)
{
    ctx.queue->post(EventType::OwnerOpen);
    return 0;
}

/** service: Service-Status ein/aus. */
int cmdService(int, char **)
{
    ctx.queue->post(EventType::ServiceToggle);
    return 0;
}

/** ble: Bluetooth an wie mit Langdruck beim Einschalten (Box bleibt am USB). */
int cmdBle(int, char **)
{
    ctx.queue->post(EventType::BleEnable);
    return 0;
}

/** testadv: eingebautes Test-Abenteuer wie eine Übertragung speichern. */
int cmdTestAdv(int, char **)
{
    ctx.queue->post(EventType::InstallTestAdventure);
    return 0;
}

/** Befehl anmelden. */
void add(const char *name, const char *help, esp_console_cmd_func_t fn)
{
    esp_console_cmd_t c{};
    c.command = name;
    c.help = help;
    c.func = fn;
    ESP_ERROR_CHECK(esp_console_cmd_register(&c));
}

} // namespace

void DebugConsole::start(Gps &gps, SimScript &script, EventQueue &queue, const Adventure &adventure)
{
    ctx = {&gps, &script, &queue, &adventure};

    esp_console_repl_t *repl = nullptr;
    esp_console_repl_config_t cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    cfg.prompt = "yarc>";
    esp_console_dev_usb_serial_jtag_config_t dev = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    if (esp_console_new_repl_usb_serial_jtag(&dev, &cfg, &repl) != ESP_OK) {
        ESP_LOGE(TAG, "Konsole nicht gestartet");
        return;
    }
    esp_console_register_help_command();
    add("sim", "Stand der Simulation und Koordinaten der Wegpunkte", &cmdStatus);
    add("pos", "pos <wp> <m>: Position m Meter nördlich von Wegpunkt wp (Skript aus)", &cmdPos);
    add("latlon", "latlon <lat> <lon>: Position setzen (Skript aus)", &cmdLatLon);
    add("time", "time <HH:MM>: Ortszeit der Simulation", &cmdTime);
    add("gps", "gps sim|real: Quelle, gps ok|bad|off: Qualität der Simulation", &cmdGps);
    add("script", "script on|off|reset: Positionen je Messung aus dem Testskript", &cmdScript);
    add("press", "wie ein kurzer Druck auf den Haupttaster", &cmdPress);
    add("reset", "Spiel neu starten (Wegpunkt 1, Skript von vorn, Protokoll leer)", &cmdReset);
    add("state", "Spielstand und die letzten 20 Protokolleinträge anzeigen", &cmdState);
    add("lock", "wie BOOT kurz: Verriegeln mit 10-s-Countdown", &cmdLock);
    add("open", "wie „Öffnen“ in der App: Servo auf, „vom Besitzer geöffnet“", &cmdOpen);
    add("service", "Service-Status ein/aus", &cmdService);
    add("ble", "Bluetooth einschalten (wie Langdruck beim Einschalten)", &cmdBle);
    add("testadv", "Test-Abenteuer (Kölner Dom) speichern und aktivieren, Spiel auf Anfang", &cmdTestAdv);
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    ESP_LOGI(TAG, "Konsole bereit: 'help' zeigt die Befehle");
}

} // namespace yarc
