/*
 * Selbsthaltung der Versorgung (POWER_HOLD, IO15).
 *
 * Für die Test-App wird immer gehalten, unabhängig vom Reset-Grund. Die
 * Bedingung „nur bei ESP_RST_POWERON oder USB halten“ (Konzept Abschnitt 9)
 * kommt mit dem Test für Taster und Abschaltautomatik.
 */
#include "power.h"
#include "board.h"
#include "esp_log.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

static const char *TAG = "power";

/* IO1 = ADC1 Kanal 0, IO2 = ADC1 Kanal 1 (ESP32-S3) */
#define CH_VSYS ADC_CHANNEL_0
#define CH_VBUS ADC_CHANNEL_1

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;

static void adc_init(void)
{
    adc_oneshot_unit_init_cfg_t unit = { .unit_id = ADC_UNIT_1 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &s_adc));
    adc_oneshot_chan_cfg_t ch = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, CH_VSYS, &ch));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, CH_VBUS, &ch));
    adc_cali_curve_fitting_config_t cal = {
        .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cal, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "Keine ADC-Kalibrierung im eFuse, Spannungen ungenau");
    }
}

/* Spannung am ADC-Pin in mV, Mittel aus 8 Messungen. */
static int pin_mv(adc_channel_t ch)
{
    int sum = 0;
    for (int i = 0; i < 8; i++) {
        int raw = 0, mv = 0;
        adc_oneshot_read(s_adc, ch, &raw);
        if (s_cali) adc_cali_raw_to_voltage(s_cali, raw, &mv);
        else mv = raw * 3100 / 4095;
        sum += mv;
    }
    return sum / 8;
}

int power_vsys_mv(void) { return pin_mv(CH_VSYS) * 2; }                 /* 1M/1M */
int power_vbus_mv(void) { return pin_mv(CH_VBUS) * (100 + 47) / 47; }   /* 100k/47k */

const char *power_reset_reason_str(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "Einschalten";
    case ESP_RST_SW:        return "Software";
    case ESP_RST_PANIC:     return "Absturz";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:       return "Watchdog";
    case ESP_RST_BROWNOUT:  return "Brownout";
    case ESP_RST_DEEPSLEEP: return "Deep Sleep";
    case ESP_RST_USB:       return "USB";
    case ESP_RST_JTAG:      return "JTAG";
    case ESP_RST_EXT:       return "Extern";
    default:                return "unbekannt";
    }
}

void power_init(void)
{
    /* Erst Pegel setzen, dann als Ausgang schalten: kein kurzer LOW-Puls. */
    gpio_set_level(PIN_POWER_HOLD, 1);
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PIN_POWER_HOLD,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&cfg);
    gpio_set_level(PIN_POWER_HOLD, 1);

    /* Servo-Zweig sicher aus: 5 V aus, PWM-Leitung LOW (keine Rückspeisung). */
    gpio_config_t safe = {
        .pin_bit_mask = (1ULL << PIN_SERVO_EN) | (1ULL << PIN_SERVO_PWM),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&safe);
    gpio_set_level(PIN_SERVO_EN, 0);
    gpio_set_level(PIN_SERVO_PWM, 0);

    adc_init();
    ESP_LOGI(TAG, "POWER_HOLD (IO%d) = HIGH, Reset-Grund: %s", PIN_POWER_HOLD, power_reset_reason_str());
    ESP_LOGI(TAG, "VSYS %d mV, VBUS %d mV", power_vsys_mv(), power_vbus_mv());

    /* Konzept 9.3: Nach einem Brownout hat der Bootloader-Hook POWER_HOLD
     * nicht gesetzt. Läuft die App trotzdem (Taster gedrückt, JP3 + USB),
     * bleibt POWER_HOLD LOW: Das Gerät geht nach dem Loslassen aus. */
    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        ESP_LOGW(TAG, "Start nach Brownout: Selbsthaltung bleibt aus");
        gpio_set_level(PIN_POWER_HOLD, 0);
    }
}
