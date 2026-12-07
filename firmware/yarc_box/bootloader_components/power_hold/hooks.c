/**
 * @file    hooks.c
 * @brief   Bootloader-Hook: setzt POWER_HOLD (IO15) so früh wie möglich auf
 *          HIGH, damit die Box nach dem Loslassen des Haupttasters an bleibt.
 * @layer   drivers (Bootloader, läuft vor der App)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Ohne gesteckten Jumper JP3 hält nur C16 die Versorgung nach dem Loslassen
 * des Haupttasters ca. 1,2 s. Bootloader und App-Start dauern mit PSRAM-Init
 * knapp so lange. Deshalb wird die Selbsthaltung schon hier eingeschaltet,
 * vor der eigentlichen Bootloader-Initialisierung. Die App übernimmt den Pin
 * danach in PowerHw::init().
 *
 * Unverändert aus der Test-App übernommen (dort auf der Platine geprüft).
 */
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/reset_reasons.h"
#include "soc/soc.h"

/** POWER_HOLD-Pin. Muss zu hal/board.hpp passen (dort nicht einbindbar). */
#define PIN_POWER_HOLD 15

/**
 * @brief Zwingt den Linker, diese Datei einzubinden. Die Hooks sind im
 *        Bootloader als `weak` deklariert und würden sonst verworfen.
 */
void bootloader_hooks_include(void)
{
}

/**
 * @brief Läuft im Bootloader vor dessen Initialisierung.
 *
 * Setzt POWER_HOLD auf HIGH, außer nach einem Brownout.
 * Nebenwirkung: IO15 wird Ausgang mit Pegel HIGH.
 */
void bootloader_before_init(void)
{
    /* Konzept 9.3: Nach einem Brownout NICHT halten. Beim Ausschalten sinkt
     * SYS_SW langsam. Setzt der Brownout-Detektor den ESP dabei zurück, würde
     * ein sofortiges HIGH das Gerät wieder einschalten (Neustart statt Aus).
     * Ist der Taster gedrückt oder hält USB über JP3, bleibt es trotzdem an. */
    if (esp_rom_get_reset_reason(0) == RESET_REASON_SYS_BROWN_OUT) return;

    esp_rom_gpio_pad_select_gpio(PIN_POWER_HOLD);
    esp_rom_gpio_connect_out_signal(PIN_POWER_HOLD, SIG_GPIO_OUT_IDX, false, false);
    REG_WRITE(GPIO_OUT_W1TS_REG, 1u << PIN_POWER_HOLD);    /* erst Pegel HIGH ... */
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1u << PIN_POWER_HOLD); /* ... dann Ausgang: kein LOW-Puls */
}
