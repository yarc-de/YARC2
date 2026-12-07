/**
 * @file    servo.hpp
 * @brief   Servo des Schlosses an J2 (MG90S o. ä.): 5-V-Boost schalten, Puls
 *          gleichmäßig verfahren, Spannung überwachen.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Ablauf je Bewegung (Firmware-Konzept 6.3, angepasst 04.12.2026):
 * 5 V ein → 100 ms warten (Rev 1: der Boost braucht ca. 50 ms bis 5 V) →
 * Pulse ab einem frischen Timer-Takt (Startlage halten: einstellbar, Standard 0) → in 0,6 s
 * gleichmäßig nach „to“ → PWM aus, Signal LOW → 5 V aus → 400 ms warten.
 * Mit nur 20 ms Vorlauf und ohne Halten zuckte ein Micro-Servo bei jeder
 * Bewegung kurz in die Gegenrichtung. Erst danach darf wieder jemand auf
 * den I²C-Bus (Rev 1: der Boost U6 stört das Display, siehe Rev2-Aenderungen.md).
 * Der Servo ist zwischen den Bewegungen stromlos.
 * Thread: nur Ablauf-Task. moveTo() blockiert ca. 1 s.
 */
#pragma once
#include <cstdint>

#include "esp_timer.h"

namespace yarc {

class PowerHw;

/** Ergebnis einer Bewegung. */
struct MoveResult {
    bool aborted = false;  ///< wegen Unterspannung abgebrochen
    int vsysBeforeMv = 0;  ///< VSYS vor der Bewegung
    int vsysMinMv = 0;     ///< tiefster Wert während der Bewegung
};

class Servo {
public:
    static constexpr uint32_t kMoveMs = 600;      ///< Dauer einer Bewegung
    static constexpr uint32_t kSoftStartMs = 100; ///< 5 V stabil vor dem ersten Puls (Rev 1: Anstieg ca. 50 ms)
    static constexpr uint32_t kHoldStartMs = 0;   ///< Startlage halten vor der Bewegung (Test 04.12.2026: 0 am ruhigsten)
    static constexpr uint32_t kLivePulseMs = 800; ///< Einstellen: so lange Pulse nach jeder Änderung, dann Pause
    static constexpr uint32_t kSettleMs = 400;    ///< nach 5 V aus: Boost sicher aus, dann I²C
    static constexpr int kAbortMv = 3200;         ///< Abbruchschwelle beim Verriegeln (4.3)
    static constexpr uint16_t kMinUs = 500;       ///< erlaubter Pulsbereich (6.3)
    static constexpr uint16_t kMaxUs = 2500;

    explicit Servo(PowerHw &hw) : hw_(hw) {}

    /** @brief LEDC einrichten, Ausgang aus. */
    void init();

    /**
     * @brief Von fromUs nach toUs fahren (gleichmäßig über kMoveMs).
     * @param fromUs Startpuls, 0 = unbekannt: toUs direkt anfahren
     * @param toUs   Zielpuls (wird auf kMinUs…kMaxUs begrenzt)
     * @param abortOnLowVoltage true: unter kAbortMv abbrechen (Verriegeln)
     * @return Spannungen und ob abgebrochen wurde
     * Blockiert ca. kSoftStartMs + kMoveMs + kSettleMs.
     */
    MoveResult moveTo(uint16_t fromUs, uint16_t toUs, bool abortOnLowVoltage);

    /**
     * @brief Einstellen beginnen: 5 V an, Puls auf us. Der Servo bleibt
     *        bestromt und folgt setLive(), bis endLive() kommt.
     * Solange 5 V an sind, darf niemand auf den I²C-Bus (Rev 1).
     */
    void beginLive(uint16_t us);
    /**
     * @brief Im Einstellen: Puls sofort setzen (begrenzt auf kMinUs…kMaxUs).
     *        Nach kLivePulseMs pausiert das Signal (LOW, 5 V bleiben an): Der
     *        Servo bleibt stehen und regelt nicht dauernd nach (kein Zittern).
     */
    void setLive(uint16_t us);
    /** @brief Einstellen beenden: PWM aus, 5 V aus, kSettleMs warten. */
    void endLive();
    bool live() const { return live_; }

    /**
     * @brief Zeiten beim Anfahren ändern (nur Entwicklung, BLE-Befehl servoTiming).
     * @param leadMs 5 V an bis zum ersten Puls (0–200)
     * @param holdMs Startlage halten vor der Bewegung (0–500)
     * @param moveMs Dauer der Bewegung (300–3000)
     */
    void setTiming(uint32_t leadMs, uint32_t holdMs, uint32_t moveMs)
    {
        leadMs_ = leadMs;
        holdMs_ = holdMs;
        moveMs_ = moveMs;
    }
    uint32_t moveMs() const { return moveMs_; }
    uint32_t leadMs() const { return leadMs_; }
    uint32_t holdMs() const { return holdMs_; }

private:
    void setPulse(uint32_t us); ///< Tastverhältnis für einen Puls setzen
    void startPulses(uint32_t us); ///< Pulse beginnen bzw. ändern, ohne einen Puls zu verkürzen
    void quietPulses();            ///< Pulse zum Periodenende beenden (Tastverhältnis 0, kein abgeschnittener Puls)
    static void onLivePause(void *self); ///< esp_timer: Signal im Einstellen pausieren
    void off();                 ///< PWM aus, Signal LOW, dann 5 V aus

    PowerHw &hw_;
    bool live_ = false; ///< Einstellen läuft, 5 V an
    volatile bool pulsing_ = false; ///< es laufen gerade Pulse
    uint32_t leadMs_ = kSoftStartMs; ///< 5 V an bis zum ersten Puls
    uint32_t holdMs_ = kHoldStartMs; ///< Startlage halten
    uint32_t moveMs_ = kMoveMs;      ///< Dauer der Bewegung
    esp_timer_handle_t liveTimer_ = nullptr; ///< pausiert das Signal kLivePulseMs nach setLive
};

} // namespace yarc
