/**
 * @file    screens.hpp
 * @brief   Bildschirme der Box: setzt Inhalte in Display-Aufrufe um.
 * @layer   app
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Systemtexte kommen aus dem TextCatalog in der Box-Sprache (setLang).
 * Service- und Status-Texte bleiben Deutsch, sie sind für Besitzer und
 * Entwicklung gedacht. Spieltexte (Sprache des Abenteuers) kommen fertig als
 * DisplayLines aus GameTexts.
 * Thread: nur Ablauf-Task.
 */
#pragma once
#include <cstdint>

#include "box_texts.hpp"
#include "display.hpp"
#include "game_texts.hpp"
#include "lang.hpp"
#include "power_hw.hpp"
#include "power_manager.hpp"

namespace yarc {

/** Inhalt des Service-Bildschirms (Betriebszustand der Box). */
struct ServiceInfo {
    const char *version;      ///< Firmware-Version (PROJECT_VER)
    int vsysMv;               ///< gemittelte VSYS
    BatteryLevel battery;     ///< Akku-Stufe
    ResetReason resetReason;  ///< Grund des letzten Neustarts
    int autoOffS;             ///< Sekunden bis Auto-Aus, -1 = keins
    uint32_t shortPresses;    ///< Haupttaster kurz, seit dem Start
    uint32_t bootPresses;     ///< BOOT kurz, seit dem Start
    const char *lastEvent;    ///< letztes Ereignis als Text
    uint32_t uptimeS;         ///< Laufzeit in s
};

class Screens {
public:
    explicit Screens(Display &display) : d_(display) {}

    /** @brief Sprache der Systemtexte (Parameter boxLanguage). */
    void setLang(Lang lang) { lang_ = lang; }
    Lang lang() const { return lang_; }

    /** @brief Startbild „YARC 2.0“ mit Version. */
    void splash(const char *version);

    /** @brief Service-Status (kleine Schrift, 6 Zeilen unter der Kopfzeile). */
    void service(const ServiceInfo &info);

    /**
     * @brief Hinweis, solange der Haupttaster lang gehalten wird.
     * @param heldMs bisherige Dauer, für den Fortschrittsbalken bis 2 s
     */
    void holdToPowerOff(uint32_t heldMs);

    /** @brief „Aus“ mit Grund, kurz vor dem Ausschalten. */
    void poweringOff(ShutdownReason reason);

    /**
     * @brief Reset-Menü nach BOOT 10 s (Firmware-Konzept 2.3).
     * @param choice 0 = Besitzer löschen, 1 = Alles löschen, 2 = Abbrechen
     */
    void resetMenu(int choice);

    /**
     * @brief Startbild beim ersten Einschalten: „YARC 2.0“ und Titel des Abenteuers.
     * @param title Titel (UTF-8), auf höchstens 3 Zeilen umbrochen
     */
    void title(const char *title);

    /**
     * @brief Textzeilen in großer Schrift, senkrecht zentriert.
     *
     * Zeilen über 16 Zeichen werden umbrochen (z. B. Zeitpunkte mit Datum).
     * Es passen 4 Zeilen, der Rest entfällt (Blättern folgt in Schritt 7).
     */
    void lines(const DisplayLines &lines);

    /**
     * @brief GPS-Suche: „Suche Satelliten …“ und darunter der Stand.
     * @param lang       Sprache des Abenteuers
     * @param sats       Satelliten im letzten Fix
     * @param hdop       HDOP im letzten Fix
     * @param samples    gesammelte Positionen (0 = noch suchen)
     * @param secondsLeft Sekunden bis „Kein GPS“
     * @param simulated  „SIM“ anzeigen
     */
    void searching(Lang lang, int sats, float hdop, int samples, int secondsLeft, bool simulated);

    /**
     * @brief Eingabe des Rettungscodes (Firmware-Konzept 3.4).
     * @param digits  fertige Ziffern
     * @param pending Drücke der Ziffer in Arbeit (0 = keine)
     */
    void rescue(const char *digits, int pending);

    /**
     * @brief Bluetooth sichtbar: „Bluetooth an“, Name, ggf. „Kein Besitzer“.
     * @param name     Name in der Werbung
     * @param hasOwner false: „Kein Besitzer“ (Koppeln möglich)
     * @param secondsLeft Sekunden bis Bluetooth wieder aus
     */
    void bleWaiting(const char *name, bool hasOwner, int secondsLeft);

    /** @brief Kopplung: „PIN 123456“ groß. */
    void blePin(uint32_t pin);

    /**
     * @brief Besitzer verbunden: „Verbunden“ und Name.
     * @param simulation true: „SIMULATION“ als Kopfzeile (Firmware-Konzept 6.7)
     */
    void bleConnected(const char *name, bool simulation = false);

    /** @brief Ergebnis in der Simulation: „SIMULATION“ oben, darunter bis zu 3 Zeilen. */
    void simResult(const DisplayLines &lines);

private:
    /** Text aus dem Katalog in der Box-Sprache, zentriert in großer Schrift. */
    void line(int y, TextId id);

    Display &d_;
    Lang lang_ = Lang::De;
};

} // namespace yarc
