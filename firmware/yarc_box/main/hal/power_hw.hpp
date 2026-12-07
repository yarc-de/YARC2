/**
 * @file    power_hw.hpp
 * @brief   Hardware der Stromversorgung: Selbsthaltung, Spannungsmessung
 *          (VSYS, VBUS), Deep Sleep, Reset-Grund.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Keine Entscheidungen: Wann ausgeschaltet wird und welche Akku-Schwellen
 * gelten, legt der PowerManager (services) fest.
 */
#pragma once
#include <cstdint>

namespace yarc {

/** Grund des letzten Neustarts, vereinfacht aus esp_reset_reason(). */
enum class ResetReason : uint8_t {
    PowerOn,   ///< Einschalten über den Haupttaster oder USB
    Software,  ///< esp_restart(), z. B. nach Firmware-Update
    Panic,     ///< Absturz (Coredump vorhanden)
    Watchdog,  ///< Task-, Interrupt- oder RTC-Watchdog
    Brownout,  ///< Unterspannung
    DeepSleep, ///< Aufwachen aus dem Deep Sleep
    Usb,       ///< Reset über USB-Serial/JTAG (z. B. idf.py flash)
    Other,     ///< alles andere
};

/** @brief Kurzer deutscher Text zum Reset-Grund (für Log und Service-Anzeige). */
const char *toString(ResetReason reason);

/**
 * @brief Zugriff auf die Stromversorgungs-Hardware.
 *
 * Thread: init() einmal beim Start, danach alle Methoden aus dem Ablauf-Task.
 */
class PowerHw {
public:
    /**
     * @brief Selbsthaltung übernehmen, gefährliche Ausgänge sicher setzen, ADC
     *        einrichten. Muss als Erstes in app_main laufen.
     *
     * Nebenwirkungen: POWER_HOLD HIGH (nach Brownout LOW, siehe Bootloader-Hook),
     * SERVO_EN und SERVO_PWM LOW, LED-Ring aus.
     */
    void init();

    /** @brief POWER_HOLD setzen. false = Gerät geht aus, sobald der Taster
     *         losgelassen ist (außer USB hält über JP3). */
    void hold(bool on);

    /** @brief Systemspannung SYS_SW in mV (Mittel aus 8 Messungen, ca. 0,5 ms).
     *         Am Akku = Akkuspannung, am USB ca. 4,7 V (Rev 1). */
    int vsysMv();

    /** @brief USB-Spannung VBUS in mV. Unter 1000 mV: kein USB. */
    int vbusMv();

    /** @brief USB-Versorgung erkannt (VBUS > 4,0 V). */
    bool usbPresent();

    /**
     * @brief Deep Sleep, Weckquelle ist nur der Haupttaster (IO16 LOW). Kehrt nicht zurück.
     *
     * Nur nach hold(false) sinnvoll: Der ESP zieht dann fast nichts, Q4 sperrt
     * über C16/R9 sauber und es gibt keinen Brownout-Neustart.
     * Warum der Taster wecken muss: Im Deep Sleep entladen sich die
     * Kondensatoren an SYS_SW nur sehr langsam. Solange die Spannung nicht
     * ganz zusammengebrochen ist, gibt es beim nächsten Tastendruck keinen
     * Power-on-Reset, der ESP würde weiterschlafen. Das Wecken startet ihn
     * neu wie ein Einschalten (Reset-Grund DeepSleep).
     */
    [[noreturn]] void deepSleepUntilButton();

    /** @brief Grund des letzten Neustarts. */
    ResetReason resetReason() const;

private:
    int pinMv(int channel); ///< Spannung am ADC-Pin in mV (Mittel aus 8)
};

} // namespace yarc
