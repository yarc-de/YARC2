/*
 * Bedienung über den BOOT-Taster (SW2), solange der Haupttaster noch nicht angeschlossen ist.
 *   kurz drücken  -> UI_SHORT (weiter / nächster Eintrag)
 *   lang (≥ 0,8 s) -> UI_LONG  (starten / zurück ins Menü)
 */
#pragma once

typedef enum { UI_NONE = 0, UI_SHORT, UI_LONG } ui_event_t;

void ui_init(void);

/** Nicht blockierend: UI_NONE, wenn nicht gedrückt; sonst wird der Druck ausgemessen. */
ui_event_t ui_poll(void);

/** Wartet bis zu timeout_ms auf einen Tastendruck (timeout_ms < 0: unbegrenzt). */
ui_event_t ui_wait(int timeout_ms);
