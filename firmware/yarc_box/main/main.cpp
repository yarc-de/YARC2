/**
 * @file    main.cpp
 * @brief   Einstieg der YARC-Box-Firmware: Selbsthaltung übernehmen, Teile
 *          anlegen und starten, dann den Ablauf-Task (BoxController) laufen
 *          lassen.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Startreihenfolge ist wichtig: PowerHw::init() muss zuerst laufen, damit die
 * Box nach dem Loslassen des Haupttasters an bleibt (der Bootloader-Hook hat
 * POWER_HOLD schon gesetzt, die App übernimmt den Pin).
 */
#include "box_controller.hpp"
#include "debug_console.hpp"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_psram.h"

namespace {
constexpr const char *TAG = "yarc";

/** Kopfzeilen im Log: Version, Chip, Speicher, laufende Partition. */
void logBanner()
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash = 0;
    esp_flash_get_size(nullptr, &flash);
    const esp_partition_t *running = esp_ota_get_running_partition();
    ESP_LOGI(TAG, "════════════════════════════════════════");
    ESP_LOGI(TAG, " YARC 2.0 Box-Firmware %s", esp_app_get_description()->version);
    ESP_LOGI(TAG, " ESP32-S3 Rev %d.%d, Flash %lu MB, PSRAM %u MB, Partition %s",
             chip.revision / 100, chip.revision % 100, static_cast<unsigned long>(flash >> 20),
             static_cast<unsigned>(esp_psram_get_size() >> 20), running ? running->label : "?");
    ESP_LOGI(TAG, "════════════════════════════════════════");
}

} // namespace

extern "C" void app_main(void)
{
    using namespace yarc;

    // Objekte als lokale statics: Sie entstehen erst hier, nach dem Start von
    // FreeRTOS, und leben bis zum Ausschalten.
    static PowerHw powerHw;
    powerHw.init(); // als Erstes: Selbsthaltung übernehmen, Servo sicher aus

    logBanner();

    // Speicher zuerst: Parameter bestimmen Display, Töne und Auto-Aus.
    static Storage storage;
    static ActivityLog log;
    static Params params;
    storage.init();
    if (!storage.loadParams(params)) storage.saveParams(params); // erster Start: Standardwerte ablegen
    log.init();
    // Aktives Abenteuer von LittleFS (per App übertragen, Schritt 5c). Ohne Datei:
    // „Kein Abenteuer geladen“. Das Test-Abenteuer installiert der Konsolenbefehl „testadv“.
    static Adventure adventure;
    static AdventureStore advStore;
    if (!advStore.load(adventure)) adventure.clear();
    static EventQueue queue;
    static Display display;
    static Buzzer buzzer;
    static MainButton mainButton;
    static BootButton bootButton;
    static PowerManager power(powerHw);
    static Gps gps;
    static LedRing led;
    static SimScript simScript;
    static Servo servo(powerHw);
    static LockController lock(servo, power, storage, params);
    static BleService ble;

    if (!display.init()) ESP_LOGE(TAG, "Ohne Display weiter (nur Log)");
    display.setBrightness(params.brightness);
    display.setRotated(params.rotated);

    buzzer.init();
    buzzer.setVolume(params.volume);

    led.init();
    servo.init(); // fährt nicht: Der Servo bewegt sich nur beim Öffnen/Verriegeln (6.3)
    lock.init();
    ble.setName(params.bleName);
    ble.init(queue); // nach storage.init(): Kopplungen liegen im NVS
    led.setEnabled(params.ledEnabled);

    power.begin(params.autoOffS);
    // GPS-Quelle aus den Parametern (App: Box-Einstellungen, Konsole: „gps sim|real“).
    // Simuliert startet die Zeit am 24.12.2026 15:00.
    gps.simSetTime(TestAdventure::simStartTime());
    gps.setSimulated(params.gpsSimulated);
    gps.start(queue);
    mainButton.start(queue);
    bootButton.start(queue);

    DebugConsole::start(gps, simScript, queue, adventure);

    static BoxController controller(
        {queue, powerHw, power, display, buzzer, mainButton, bootButton, gps, led, simScript, storage, log, lock, ble, servo, advStore}, params, adventure);
    controller.run(); // kehrt nicht zurück
}
