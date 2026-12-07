/*
 * Bootloader-Hook: POWER_HOLD (IO15) so früh wie möglich auf HIGH setzen.
 *
 * Ohne gesteckten Jumper JP3 hält nur C16 die Versorgung nach dem Loslassen des
 * Haupttasters ca. 1,2 s. Bootloader + App-Start dauern mit PSRAM-Init knapp
 * so lange – deshalb wird die Selbsthaltung schon hier, vor der eigentlichen
 * Bootloader-Initialisierung, eingeschaltet. Die App übernimmt den Pin danach.
 */
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "soc/reset_reasons.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/soc.h"

#define PIN_POWER_HOLD 15

/* Zwingt den Linker, diese Datei einzubinden (die Hooks sind weak). */
void bootloader_hooks_include(void)
{
}

void bootloader_before_init(void)
{
    /* Konzept 9.3: Nach einem Brownout NICHT halten. Beim Ausschalten sinkt
     * SYS_SW langsam; setzt der Brownout-Detektor den ESP dabei zurück, würde
     * ein sofortiges HIGH das Gerät wieder einschalten (Neustart statt Aus).
     * Ist der Taster gedrückt oder hält USB über JP3, bleibt es trotzdem an. */
    if (esp_rom_get_reset_reason(0) == RESET_REASON_SYS_BROWN_OUT) return;

    esp_rom_gpio_pad_select_gpio(PIN_POWER_HOLD);
    esp_rom_gpio_connect_out_signal(PIN_POWER_HOLD, SIG_GPIO_OUT_IDX, false, false);
    REG_WRITE(GPIO_OUT_W1TS_REG, 1u << PIN_POWER_HOLD);
    REG_WRITE(GPIO_ENABLE_W1TS_REG, 1u << PIN_POWER_HOLD);
}
