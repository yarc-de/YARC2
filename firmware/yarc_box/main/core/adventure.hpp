/**
 * @file    adventure.hpp
 * @brief   Das Abenteuer auf der Box: Einstellungen und Wegpunkte.
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Entspricht dem JSON-Schema der App (model.dart), aber nur mit den Feldern,
 * die die Box braucht. Karten, Medien und Finale bleiben in der App.
 * Feste Größen: höchstens kMaxWaypoints Wegpunkte, Texte in FixedString.
 */
#pragma once
#include <array>
#include <cstdint>

#include "fixed_string.hpp"
#include "geo.hpp"
#include "lang.hpp"
#include "utc_time.hpp"

namespace yarc {

/** Höchstzahl der Wegpunkte (App: maxWaypoints). */
constexpr int kMaxWaypoints = 10;

/** Standardradius eines Wegpunkts in Metern (App: defaultRadius). */
constexpr float kDefaultRadiusM = 50;

/** Platz für eine Nachricht: bis 4 Zeilen à 16 Zeichen, UTF-8 bis 3 Byte je Zeichen. */
using MessageText = FixedString<200>;

/** Maßeinheiten der Entfernung. */
enum class Units : uint8_t { Metric, Imperial };

/** Uhrzeit: 24 Stunden oder 12 Stunden mit AM/PM. */
enum class TimeFmt : uint8_t { H24, H12 };

/** Datum: 24.12. · 12/24 · 12-24. */
enum class DateFmt : uint8_t { Dmy, Mdy, Ymd };

/** Zeitfenster eines Wegpunkts. */
struct TimeWindow {
    UtcTime from = 0;      ///< frühester Zeitpunkt (einschließlich)
    UtcTime to = 0;        ///< spätester Zeitpunkt (einschließlich)
    int16_t offsetMin = 0; ///< UTC-Offset der Planung, nur für die Anzeige
};

/** Display-Nachrichten eines Wegpunkts, Zeilen durch '\n' getrennt. Leer = Standardtext. */
struct Messages {
    MessageText start;    ///< nach dem Einschalten
    MessageText reached;  ///< beim Erreichen
    MessageText tooEarly; ///< am Ort, aber zu früh
    MessageText tooLate;  ///< Zeitfenster vorbei
};

/** Ein Wegpunkt. */
struct Waypoint {
    FixedString<64> title;           ///< nur für Protokoll und Service
    GeoPoint target;                 ///< Ziel
    float radiusM = kDefaultRadiusM; ///< Radius „erreicht“
    uint16_t maxAttempts = 0;        ///< Versuche an diesem Wegpunkt, 0 = unbegrenzt
    bool hasWindow = false;          ///< Zeitfenster vorhanden
    TimeWindow window;               ///< nur gültig mit hasWindow
    Messages messages;
};

/** Einstellungen des Abenteuers (App: Settings). */
struct Settings {
    Lang language = Lang::De;          ///< Sprache der Spieltexte
    Units units = Units::Metric;
    bool hasTimeFmt = false;           ///< false = passend zur Sprache
    TimeFmt timeFmt = TimeFmt::H24;
    bool hasDateFmt = false;           ///< false = passend zur Sprache
    DateFmt dateFmt = DateFmt::Dmy;
    uint16_t maxAttemptsTotal = 0;     ///< Versuche im ganzen Spiel, 0 = unbegrenzt
    FixedString<17> rescueCode;        ///< leer = kein Rettungscode
    bool autoNext = false;             ///< nach „erreicht“ gleich weiter messen

    /** @brief Uhrzeitformat, Standard wie in der App: Englisch 12 h, sonst 24 h. */
    TimeFmt time() const { return hasTimeFmt ? timeFmt : (language == Lang::En ? TimeFmt::H12 : TimeFmt::H24); }

    /** @brief Datumsformat, Standard wie in der App: Englisch M/T, sonst T.M. */
    DateFmt date() const { return hasDateFmt ? dateFmt : (language == Lang::En ? DateFmt::Mdy : DateFmt::Dmy); }
};

/** Das aktive Abenteuer. count = 0 heißt „kein Abenteuer geladen“. */
struct Adventure {
    FixedString<64> title;
    Settings settings;
    std::array<Waypoint, kMaxWaypoints> waypoints{};
    uint8_t count = 0; ///< Anzahl gültiger Einträge in waypoints

    /**
     * @brief Alles zurücksetzen, ohne eine Kopie anzulegen.
     *
     * Wichtig: `a = Adventure{}` baut ein ca. 9,5 KB großes Objekt auf dem
     * Stack. Das hat den Ablauf-Task (8 KB) überlaufen lassen und Speicher
     * daneben zerstört (Absturz beim Speichern, 29.11.2026). Hier wird jeder
     * Wegpunkt einzeln zurückgesetzt (je unter 1 KB).
     */
    void clear()
    {
        title.assign("");
        settings = Settings{};
        for (Waypoint &w : waypoints) w = Waypoint{};
        count = 0;
    }

    int waypointCount() const { return count; }
    bool empty() const { return count == 0; }
    bool isLast(int index) const { return index == count - 1; }
};

} // namespace yarc
