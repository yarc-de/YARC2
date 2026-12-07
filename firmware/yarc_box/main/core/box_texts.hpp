/**
 * @file    box_texts.hpp
 * @brief   Display-Texte der Box in 5 Sprachen. ERZEUGT von tools/gen_texts.py
 *          aus texts/box_texts.tsv – nicht von Hand ändern.
 * @layer   core (ohne ESP-IDF)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#pragma once
#include <cstdint>

#include "lang.hpp"

namespace yarc {

/** Schlüssel der Texte. Kommentar = deutscher Text. */
enum class TextId : uint8_t {
    BoxOpen, ///< game: Box ist offen
    Waypoint, ///< game: Wegpunkt {0}/{1}
    NoAttempts1, ///< game: Keine Versuche
    NoAttempts2, ///< game: mehr übrig
    GpsBad, ///< game: GPS zu ungenau
    GoOutside, ///< game: Bitte ins Freie
    NoAttempt, ///< game: kein Versuch
    TooLate, ///< game: Zu spät!
    TimeWasUntil, ///< game: Zeit war bis
    RightPlace, ///< game: Richtiger Ort!
    TooEarly, ///< game: Aber zu früh.
    From, ///< game: ab {0}
    Until, ///< game: bis {0}
    WellDone, ///< game: ** Geschafft! **
    Reached, ///< game: ** Erreicht! **
    Next, ///< game: Weiter: WP {0}/{1}
    Attempts, ///< game: Versuche: {0}
    DistApprox, ///< game: Noch ca. {0}
    Dist, ///< game: Noch {0}
    Oclock, ///< game: {0} Uhr
    Searching1, ///< game: Suche
    Searching2, ///< game: Satelliten ...
    NewHint, ///< game: Neuer Hinweis!
    NoGps, ///< game: Kein GPS
    NoAdventure1, ///< system: Kein Abenteuer
    NoAdventure2, ///< system: geladen
    Locked, ///< system: Gesperrt
    RescueCode, ///< system: Rettungscode
    WrongCode, ///< system: Falscher Code
    OwnerOpened1, ///< system: Vom Besitzer
    OwnerOpened2, ///< system: geöffnet
    LockIn1, ///< system: Box verriegelt
    LockIn2, ///< system: in {0} s
    LockCancelled1, ///< system: Verriegeln
    LockCancelled2, ///< system: abgebrochen
    ChargeFirst, ///< system: Erst laden
    BatteryLow, ///< system: Akku schwach
    BatteryEmpty, ///< system: Akku leer
    ChargeUsb, ///< system: Über USB laden
    Off, ///< system: Aus
    IdleOff, ///< system: keine Bedienung
    HoldToOff1, ///< system: Halten ...
    HoldToOff2, ///< system: zum Ausschalten
    ReleaseToOff1, ///< system: Loslassen
    ReleaseToOff2, ///< system: = Ausschalten
    BleOn, ///< system: Bluetooth an
    Connected, ///< system: Verbunden
    NoOwner, ///< system: Kein Besitzer
    Pin, ///< system: PIN {0}
    Simulation, ///< system: SIMULATION
    ServoAdjust, ///< system: Servo einstellen
    Language, ///< system: Deutsch
    ResetOwner, ///< system: Besitzer löschen
    ResetAll, ///< system: Alles löschen
    ResetCancel, ///< system: Abbrechen
    ResetDone, ///< system: Gelöscht
    MenuNext, ///< system: BOOT = weiter
    MenuOk, ///< system: Taster = OK
    Count
};

/** Texte als UTF-8, Index [TextId][Lang] (Reihenfolge de, en, fr, it, es). */
inline constexpr const char *kBoxTexts[58][5] = {
    {"Box ist offen", "Box is open", "Bo\xC3""\xAE""te ouverte", "Box aperta", "Caja abierta"}, // boxOpen
    {"Wegpunkt {0}/{1}", "Waypoint {0}/{1}", "\xC3""\x89""tape {0}/{1}", "Tappa {0}/{1}", "Punto {0}/{1}"}, // waypoint
    {"Keine Versuche", "No attempts", "Plus d'essais", "Tentativi", "Sin intentos"}, // noAttempts1
    {"mehr \xC3""\xBC""brig", "left", "restants", "esauriti", "restantes"}, // noAttempts2
    {"GPS zu ungenau", "GPS inaccurate", "GPS impr\xC3""\xA9""cis", "GPS impreciso", "GPS impreciso"}, // gpsBad
    {"Bitte ins Freie", "Go outside", "Allez dehors", "Vai all'aperto", "Sal al exterior"}, // goOutside
    {"kein Versuch", "no attempt", "ne compte pas", "non conta", "no cuenta"}, // noAttempt
    {"Zu sp\xC3""\xA4""t!", "Too late!", "Trop tard !", "Troppo tardi!", "\xC2""\xA1""Muy tarde!"}, // tooLate
    {"Zeit war bis", "Time was until", "C'\xC3""\xA9""tait jusqu'\xC3""\xA0""", "Era fino alle", "Era hasta las"}, // timeWasUntil
    {"Richtiger Ort!", "Right place!", "Bon endroit !", "Posto giusto!", "\xC2""\xA1""Lugar correcto!"}, // rightPlace
    {"Aber zu fr\xC3""\xBC""h.", "But too early.", "Mais trop t\xC3""\xB4""t.", "Ma troppo presto", "Pero muy pronto."}, // tooEarly
    {"ab {0}", "from {0}", "d\xC3""\xA8""s {0}", "dalle {0}", "desde {0}"}, // from
    {"bis {0}", "until {0}", "jusqu'\xC3""\xA0"" {0}", "fino alle {0}", "hasta {0}"}, // until
    {"** Geschafft! **", "** Well done! **", "** Bravo ! **", "** Bravo! **", "** \xC2""\xA1""Bravo! **"}, // wellDone
    {"** Erreicht! **", "** Reached! **", "** Atteint ! **", "** Trovato! **", "** \xC2""\xA1""Logrado! **"}, // reached
    {"Weiter: WP {0}/{1}", "Next: WP {0}/{1}", "Suite : {0}/{1}", "Prossima: {0}/{1}", "Sigue: {0}/{1}"}, // next
    {"Versuche: {0}", "Attempts: {0}", "Essais : {0}", "Tentativi: {0}", "Intentos: {0}"}, // attempts
    {"Noch ca. {0}", "About {0}", "Env. {0}", "Circa {0}", "Aprox. {0}"}, // distApprox
    {"Noch {0}", "{0} to go", "Encore {0}", "Ancora {0}", "Faltan {0}"}, // dist
    {"{0} Uhr", "{0}", "{0}", "{0}", "{0}"}, // oclock
    {"Suche", "Searching", "Recherche", "Cerco", "Buscando"}, // searching1
    {"Satelliten ...", "satellites ...", "satellites ...", "satelliti ...", "sat\xC3""\xA9""lites ..."}, // searching2
    {"Neuer Hinweis!", "New clue!", "Nouvel indice !", "Nuovo indizio!", "\xC2""\xA1""Nueva pista!"}, // newHint
    {"Kein GPS", "No GPS", "Pas de GPS", "Nessun GPS", "Sin GPS"}, // noGps
    {"Kein Abenteuer", "No adventure", "Pas d'aventure", "Niente avventura", "Sin aventura"}, // noAdventure1
    {"geladen", "loaded", "charg\xC3""\xA9""e", "caricata", "cargada"}, // noAdventure2
    {"Gesperrt", "Locked", "Bloqu\xC3""\xA9""e", "Bloccata", "Bloqueada"}, // locked
    {"Rettungscode", "Rescue code", "Code de secours", "Codice soccorso", "C\xC3""\xB3""digo rescate"}, // rescueCode
    {"Falscher Code", "Wrong code", "Code incorrect", "Codice errato", "C\xC3""\xB3""digo err\xC3""\xB3""neo"}, // wrongCode
    {"Vom Besitzer", "Opened by", "Ouverte par", "Aperta dal", "Abierta por el"}, // ownerOpened1
    {"ge\xC3""\xB6""ffnet", "the owner", "le propri\xC3""\xA9""taire", "proprietario", "propietario"}, // ownerOpened2
    {"Box verriegelt", "Box locks", "Verrouillage", "Chiusura", "Cierre"}, // lockIn1
    {"in {0} s", "in {0} s", "dans {0} s", "tra {0} s", "en {0} s"}, // lockIn2
    {"Verriegeln", "Locking", "Verrouillage", "Chiusura", "Cierre"}, // lockCancelled1
    {"abgebrochen", "cancelled", "annul\xC3""\xA9""", "annullata", "cancelado"}, // lockCancelled2
    {"Erst laden", "Charge first", "Charger d'abord", "Prima caricare", "Cargar primero"}, // chargeFirst
    {"Akku schwach", "Battery low", "Batterie faible", "Batteria scarica", "Bater\xC3""\xAD""a baja"}, // batteryLow
    {"Akku leer", "Battery empty", "Batterie vide", "Batteria vuota", "Bater\xC3""\xAD""a vac\xC3""\xAD""a"}, // batteryEmpty
    {"\xC3""\x9C""ber USB laden", "Charge via USB", "Charger par USB", "Carica via USB", "Cargar por USB"}, // chargeUsb
    {"Aus", "Off", "Arr\xC3""\xAA""t", "Spento", "Apagado"}, // off
    {"keine Bedienung", "no activity", "inactivit\xC3""\xA9""", "inattivit\xC3""\xA0""", "inactividad"}, // idleOff
    {"Halten ...", "Hold ...", "Maintenir ...", "Tieni premuto", "Mantener ..."}, // holdToOff1
    {"zum Ausschalten", "to switch off", "pour \xC3""\xA9""teindre", "per spegnere", "para apagar"}, // holdToOff2
    {"Loslassen", "Release", "Rel\xC3""\xA2""cher", "Rilascia", "Suelta"}, // releaseToOff1
    {"= Ausschalten", "= switch off", "= \xC3""\xA9""teindre", "= spegnere", "= apagar"}, // releaseToOff2
    {"Bluetooth an", "Bluetooth on", "Bluetooth actif", "Bluetooth attivo", "Bluetooth activo"}, // bleOn
    {"Verbunden", "Connected", "Connect\xC3""\xA9""", "Connesso", "Conectado"}, // connected
    {"Kein Besitzer", "No owner", "Non appair\xC3""\xA9""e", "Non associata", "Sin propietario"}, // noOwner
    {"PIN {0}", "PIN {0}", "PIN {0}", "PIN {0}", "PIN {0}"}, // pin
    {"SIMULATION", "SIMULATION", "SIMULATION", "SIMULAZIONE", "SIMULACI\xC3""\x93""N"}, // simulation
    {"Servo einstellen", "Servo setup", "R\xC3""\xA9""glage servo", "Regola servo", "Ajuste servo"}, // servoAdjust
    {"Deutsch", "English", "Fran\xC3""\xA7""ais", "Italiano", "Espa\xC3""\xB1""ol"}, // language
    {"Besitzer l\xC3""\xB6""schen", "Remove owner", "Effacer proprio", "Rimuovi propr.", "Borrar due\xC3""\xB1""o"}, // resetOwner
    {"Alles l\xC3""\xB6""schen", "Factory reset", "Tout effacer", "Cancella tutto", "Borrar todo"}, // resetAll
    {"Abbrechen", "Cancel", "Annuler", "Annulla", "Cancelar"}, // resetCancel
    {"Gel\xC3""\xB6""scht", "Deleted", "Effac\xC3""\xA9""", "Cancellato", "Borrado"}, // resetDone
    {"BOOT = weiter", "BOOT = next", "BOOT = suivant", "BOOT = avanti", "BOOT = siguiente"}, // menuNext
    {"Taster = OK", "Button = OK", "Bouton = OK", "Tasto = OK", "Bot\xC3""\xB3""n = OK"}, // menuOk
};

} // namespace yarc
