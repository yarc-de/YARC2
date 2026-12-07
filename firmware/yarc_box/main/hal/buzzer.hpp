/**
 * @file    buzzer.hpp
 * @brief   Piezo BZ1 (IO14): Töne als feste Tonfolgen, ohne den Aufrufer zu
 *          blockieren.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Der Piezo (Murata PKMCS0909E4000) ist auf 4 kHz abgestimmt und dort am
 * lautesten, unter ca. 2 kHz wird er sehr leise. Die Lautstärke wird über das
 * Tastverhältnis eingestellt (50 % = laut).
 * Töne für Bedienung, Ausschalten und Spiel (Firmware-Konzept 6.5).
 */
#pragma once
#include <cstdint>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "volume.hpp"

namespace yarc {

/** Vordefinierte Tonfolgen. */
enum class Sound : uint8_t {
    Click,     ///< Tastendruck
    LongPress, ///< Taster lang gehalten („Loslassen = Aus“)
    Warning,   ///< Auto-Aus kommt gleich (zwei Töne)
    PowerOff,  ///< Ausschalten (absteigend)
    Far,       ///< Entfernung ≥ 500 m: ein tiefer Ton
    Near,      ///< Entfernung < 500 m: zwei aufsteigende Töne
    Reached,   ///< Wegpunkt erreicht: kurze aufsteigende Melodie
    Error,     ///< Fehler (GPS, zu früh/spät, gesperrt): absteigende Töne
    Fanfare,   ///< Box öffnet
    Tick,      ///< Verriegel-Countdown, je Sekunde
    LockDone,  ///< Verriegeln: deutliches Doppelsignal
};


class Buzzer {
public:
    /**
     * @brief LEDC-Timer 1/Kanal 1 einrichten und den Ton-Task starten.
     *        (Timer 0/Kanal 0 sind für den Servo reserviert.)
     */
    void init();

    /**
     * @brief Tonfolge einreihen, kehrt sofort zurück.
     * Thread: beliebig. Bei voller Warteschlange wird der Ton verworfen.
     */
    void play(Sound sound);

    /** @brief Lautstärke setzen, gilt ab dem nächsten Ton. */
    void setVolume(Volume volume) { volume_ = volume; }

    /** @brief Laufenden Ton abbrechen und Warteschlange leeren. */
    void stop();

    /**
     * @brief Warten, bis alle eingereihten Töne gespielt sind.
     * @param timeoutMs höchstens so lange warten
     * @return true, wenn der Buzzer still ist
     * Für das Ausschalten: erst Abschaltton, dann Versorgung weg.
     */
    bool waitIdle(uint32_t timeoutMs);

private:
    static void taskEntry(void *self); ///< FreeRTOS-Task, spielt die Queue ab
    void playNow(Sound sound);         ///< Tonfolge spielen (blockiert, nur im Ton-Task)
    void tone(uint32_t hz, uint32_t ms); ///< ein Ton, hz = 0 = Pause
    void silence();                      ///< Ausgang aus (Tastverhältnis 0)

    QueueHandle_t queue_ = nullptr;   ///< Warteschlange der Tonfolgen
    SemaphoreHandle_t idle_ = nullptr; ///< frei, solange nichts spielt
    volatile Volume volume_ = Volume::Loud;
    volatile bool abort_ = false;     ///< stop() angefordert
};

} // namespace yarc
