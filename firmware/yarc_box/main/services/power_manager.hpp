/**
 * @file    power_manager.hpp
 * @brief   Abschaltautomatik und Akku-Zustand: Auto-Aus ohne Bedienung,
 *          Akku-Schwellen mit Hysterese, Ausschalten über die Selbsthaltung.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Entscheidet nur. Was beim Ausschalten angezeigt oder gespielt wird, macht
 * der BoxController, bevor er shutdown() aufruft. Regeln aus
 * Firmware-Konzept 3.4 und 4.
 */
#pragma once
#include <cstdint>

#include "power_hw.hpp"

namespace yarc {

/** Akku-Stufe (Firmware-Konzept 4.2). Am USB ist der Akku nicht messbar (4.4). */
enum class BatteryLevel : uint8_t {
    Usb,    ///< USB versorgt die Box, Akkustand unbekannt
    Normal, ///< ≥ 3,60 V
    Low,    ///< < 3,60 V: Hinweis „Akku schwach“
    NoLock, ///< < 3,50 V: Verriegeln wird verweigert
    Empty,  ///< < 3,40 V: „Akku leer“, danach Aus
};

/** Warum ausgeschaltet wird. */
enum class ShutdownReason : uint8_t {
    Button,       ///< Haupttaster lang
    Timeout,      ///< keine Bedienung (nur am Akku)
    BatteryEmpty, ///< Akku leer (nur am Akku)
    StepDone,     ///< Wegpunkt erreicht, Abenteuer ohne autoNext (Firmware-Konzept 3.2)
};

/** Ergebnis von PowerManager::tick(). */
enum class PowerAction : uint8_t {
    None,        ///< nichts zu tun
    WarnAutoOff, ///< Auto-Aus in kWarnBeforeMs: Warnton spielen
    Shutdown,    ///< ausschalten, Grund in shutdownReason()
};

/** @brief Kurzer deutscher Text zur Akku-Stufe (Service-Anzeige). */
const char *toString(BatteryLevel level);

class PowerManager {
public:
    static constexpr uint32_t kWarnBeforeMs = 10 * 1000; ///< Warnung vor dem Auto-Aus
    static constexpr int kLowMv = 3600;    ///< Schwelle „Akku schwach“
    static constexpr int kNoLockMv = 3500; ///< Schwelle „nicht verriegeln“
    static constexpr int kEmptyMv = 3400;  ///< Schwelle „Akku leer“
    static constexpr int kHysteresisMv = 50; ///< Rückkehr erst 50 mV über der Schwelle
    static constexpr int kEmptySeconds = 10; ///< so lange am Stück „leer“, dann Aus
    static constexpr uint32_t kUsbHoldWaitMs = 3000; ///< siehe shutdown()

    explicit PowerManager(PowerHw &hw) : hw_(hw) {}

    /**
     * @brief Startwerte setzen und die erste Messung machen.
     * @param autoOffS Auto-Aus in s ohne Bedienung (Parameter)
     */
    void begin(uint16_t autoOffS);

    /** @brief Auto-Aus-Zeit ändern (Parameter per App). */
    void setAutoOff(uint16_t autoOffS) { autoOffMs_ = autoOffS * 1000u; }

    /** @brief Bedienung melden: setzt die Zeit bis zum Auto-Aus zurück. */
    void activity();

    /**
     * @brief Regelmäßig aufrufen (alle 100 ms, Event Tick).
     *
     * Prüft USB alle 500 ms und misst VSYS jede Sekunde (nur am Akku, in Ruhe:
     * während einer Servo-Bewegung nicht aufrufen).
     * @param nowMs aktuelle Zeit in ms
     * @return Was der Aufrufer tun soll
     * Thread: Ablauf-Task.
     */
    PowerAction tick(uint32_t nowMs);

    /** @brief Grund, wenn tick() PowerAction::Shutdown geliefert hat. */
    ShutdownReason shutdownReason() const { return reason_; }

    /** @brief Akku-Stufe mit Hysterese. */
    BatteryLevel batteryLevel() const { return level_; }

    /** @brief Gemittelte VSYS in mV (am USB ca. 4,7 V, Rev 1). */
    int vsysMv() const { return vsysAvgMv_; }

    /** @brief Verriegeln erlaubt? (nicht unter 3,50 V, Firmware-Konzept 4.2) */
    bool canLock() const { return level_ != BatteryLevel::NoLock && level_ != BatteryLevel::Empty; }

    /** @brief Sekunden bis zum Auto-Aus, -1 wenn keins läuft (USB oder OTA). */
    int secondsUntilAutoOff() const;

    /** @brief Während eines Firmware-Updates gibt es kein Auto-Aus. */
    void setOtaActive(bool active) { otaActive_ = active; }

    /**
     * @brief Ausschalten: POWER_HOLD LOW, am Akku Deep Sleep.
     *
     * Kehrt nur zurück, wenn USB das Gerät über JP3 hält. Dann wird nach
     * kUsbHoldWaitMs die Selbsthaltung wieder übernommen und die Box läuft
     * weiter. Blockiert in diesem Fall 3 s.
     * @param reason Grund (für das Log)
     */
    void shutdown(ShutdownReason reason);

private:
    void measure();                  ///< VSYS messen, Mittel und Stufe aktualisieren
    BatteryLevel levelFor(int mv) const; ///< Stufe zu einer Spannung, mit Hysterese

    PowerHw &hw_;
    uint32_t autoOffMs_ = 30 * 1000;
    uint32_t lastActivityMs_ = 0;
    uint32_t lastUsbCheckMs_ = 0;
    uint32_t lastMeasureMs_ = 0;
    bool usb_ = false;
    bool warned_ = false;
    bool otaActive_ = false;
    int vsysAvgMv_ = 0;             ///< gleitender Mittelwert über ca. 4 s
    int emptyCount_ = 0;            ///< Sekunden am Stück unter kEmptyMv
    BatteryLevel level_ = BatteryLevel::Normal;
    ShutdownReason reason_ = ShutdownReason::Button;
};

} // namespace yarc
