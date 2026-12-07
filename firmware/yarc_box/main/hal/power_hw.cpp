/**
 * @file    power_hw.cpp
 * @brief   Hardware der Stromversorgung, siehe power_hw.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Logik aus der Test-App (power.c), dort auf Rev 1 geprüft.
 */
#include "power_hw.hpp"

#include "board.hpp"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"

namespace yarc {

namespace {
constexpr const char *TAG = "power_hw";

// IO1 = ADC1 Kanal 0, IO2 = ADC1 Kanal 1 (ESP32-S3)
constexpr adc_channel_t kChVsys = ADC_CHANNEL_0;
constexpr adc_channel_t kChVbus = ADC_CHANNEL_1;
constexpr int kUsbThresholdMv = 4000; // VBUS darüber = USB steckt

adc_oneshot_unit_handle_t s_adc;
adc_cali_handle_t s_cali; // nullptr, wenn der Chip keine eFuse-Kalibrierung hat

/** Gibt einen Ausgang mit festem Pegel aus, ohne kurzen Puls beim Umschalten. */
void outputLevel(gpio_num_t pin, int level)
{
    gpio_set_level(pin, level); // Pegel vor dem Umschalten auf Ausgang setzen
    gpio_config_t cfg{};
    cfg.pin_bit_mask = 1ULL << pin;
    cfg.mode = GPIO_MODE_OUTPUT;
    gpio_config(&cfg);
    gpio_set_level(pin, level);
}
} // namespace

const char *toString(ResetReason r)
{
    switch (r) {
    case ResetReason::PowerOn:   return "Einschalten";
    case ResetReason::Software:  return "Software";
    case ResetReason::Panic:     return "Absturz";
    case ResetReason::Watchdog:  return "Watchdog";
    case ResetReason::Brownout:  return "Brownout";
    case ResetReason::DeepSleep: return "Deep Sleep";
    case ResetReason::Usb:       return "USB";
    default:                     return "unbekannt";
    }
}

void PowerHw::init()
{
    // Als Allererstes: Selbsthaltung übernehmen (Bootloader-Hook hat schon HIGH gesetzt).
    outputLevel(board::kPowerHold, 1);

    // Servo-Zweig sicher aus: 5 V aus, PWM-Leitung LOW (keine Rückspeisung in den Servo).
    outputLevel(board::kServoEn, 0);
    outputLevel(board::kServoPwm, 0);
    outputLevel(board::kButtonLed, 0);

    adc_oneshot_unit_init_cfg_t unit{};
    unit.unit_id = ADC_UNIT_1;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &s_adc));
    adc_oneshot_chan_cfg_t ch{};
    ch.atten = ADC_ATTEN_DB_12; // Messbereich bis ca. 3,1 V am Pin
    ch.bitwidth = ADC_BITWIDTH_DEFAULT;
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, kChVsys, &ch));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, kChVbus, &ch));

    adc_cali_curve_fitting_config_t cal{};
    cal.unit_id = ADC_UNIT_1;
    cal.atten = ADC_ATTEN_DB_12;
    cal.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_cali_create_scheme_curve_fitting(&cal, &s_cali) != ESP_OK) {
        s_cali = nullptr;
        ESP_LOGW(TAG, "Keine ADC-Kalibrierung im eFuse, Spannungen ungenau");
    }

    ESP_LOGI(TAG, "POWER_HOLD = HIGH, Reset-Grund: %s, VSYS %d mV, VBUS %d mV",
             toString(resetReason()), vsysMv(), vbusMv());

    // Konzept 9.3: Nach einem Brownout hat der Bootloader-Hook POWER_HOLD nicht
    // gesetzt. Läuft die App trotzdem (Taster gedrückt oder JP3 + USB), bleibt
    // POWER_HOLD LOW: Das Gerät geht nach dem Loslassen aus.
    if (resetReason() == ResetReason::Brownout) {
        ESP_LOGW(TAG, "Start nach Brownout: Selbsthaltung bleibt aus");
        hold(false);
    }
}

void PowerHw::hold(bool on)
{
    gpio_set_level(board::kPowerHold, on ? 1 : 0);
}

int PowerHw::pinMv(int channel)
{
    int sum = 0;
    for (int i = 0; i < 8; i++) {
        int raw = 0, mv = 0;
        adc_oneshot_read(s_adc, static_cast<adc_channel_t>(channel), &raw);
        if (s_cali) adc_cali_raw_to_voltage(s_cali, raw, &mv);
        else mv = raw * 3100 / 4095; // grobe Näherung ohne Kalibrierung
        sum += mv;
    }
    return sum / 8;
}

int PowerHw::vsysMv() { return pinMv(kChVsys) * 2; }                // Teiler 1M/1M
int PowerHw::vbusMv() { return pinMv(kChVbus) * (100 + 47) / 47; }  // Teiler 100k/47k
bool PowerHw::usbPresent() { return vbusMv() > kUsbThresholdMv; }

void PowerHw::deepSleepUntilButton()
{
    // Haupttaster als einzige Weckquelle (IO16 ist ein RTC-GPIO). Der interne
    // Pull-up muss im Schlaf aktiv bleiben, dafür bleibt RTC_PERIPH an (~µA).
    rtc_gpio_pullup_en(board::kMainButton);
    rtc_gpio_pulldown_dis(board::kMainButton);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_sleep_enable_ext1_wakeup_io(1ULL << board::kMainButton, ESP_EXT1_WAKEUP_ANY_LOW);
    ESP_LOGW(TAG, "Deep Sleep bis Haupttaster, Versorgung fällt ab");
    esp_deep_sleep_start(); // kehrt nicht zurück, Wecken = Neustart
}

ResetReason PowerHw::resetReason() const
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return ResetReason::PowerOn;
    case ESP_RST_SW:        return ResetReason::Software;
    case ESP_RST_PANIC:     return ResetReason::Panic;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:       return ResetReason::Watchdog;
    case ESP_RST_BROWNOUT:  return ResetReason::Brownout;
    case ESP_RST_DEEPSLEEP: return ResetReason::DeepSleep;
    case ESP_RST_USB:       return ResetReason::Usb;
    default:                return ResetReason::Other;
    }
}

} // namespace yarc
