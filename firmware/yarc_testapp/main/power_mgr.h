#pragma once
#include <stdbool.h>

/** Abschaltautomatik starten (eigene Task): Haupttaster lang = Aus,
 *  Zeitüberschreitung und Akku leer (nur am Akku). */
void power_mgr_start(void);

/** Bedienung melden (setzt die Zeit bis zur Selbstabschaltung zurück). */
void power_mgr_activity(void);

/** Ausschalten wie im Gerät. Kehrt nur zurück, wenn USB das Gerät hält. */
void power_mgr_shutdown(const char *reason);

/** Haupttaster entprellt gedrückt (Druck vom Einschalten ausgenommen). */
bool power_mgr_button_pressed(void);

/** Haupttaster ≥ 2 s gedrückt: Loslassen schaltet aus. */
bool power_mgr_button_long(void);

/** Sekunden bis zur Selbstabschaltung, -1 am USB. */
int power_mgr_auto_off_left_s(void);
