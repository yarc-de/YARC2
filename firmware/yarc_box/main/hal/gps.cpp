/**
 * @file    gps.cpp
 * @brief   GPS-Modul oder Simulation, siehe gps.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "gps.hpp"

#include "board.hpp"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/task.h"

namespace yarc {

namespace {
constexpr const char *TAG = "gps";
constexpr uart_port_t kUart = UART_NUM_1;
constexpr int kRxBuf = 2048;
constexpr int kBaud = 9600; // NEO-6M ab Werk (Test-App: gefunden bei 9600)
} // namespace

void Gps::start(EventQueue &queue)
{
    queue_ = &queue;
    uart_config_t c{};
    c.baud_rate = kBaud;
    c.data_bits = UART_DATA_8_BITS;
    c.parity = UART_PARITY_DISABLE;
    c.stop_bits = UART_STOP_BITS_1;
    c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    c.source_clk = UART_SCLK_DEFAULT;
    ESP_ERROR_CHECK(uart_driver_install(kUart, kRxBuf, 0, 0, nullptr, 0));
    ESP_ERROR_CHECK(uart_param_config(kUart, &c));
    ESP_ERROR_CHECK(uart_set_pin(kUart, board::kGpsTx, board::kGpsRx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    simTimeSetMs_ = nowMs();
    simAcquireMs_ = nowMs();
    xTaskCreate(&Gps::taskEntry, "gps", 4096, this, 5, nullptr);
}

GpsFix Gps::latest() const
{
    portENTER_CRITICAL(&lock_);
    const GpsFix f = latest_;
    portEXIT_CRITICAL(&lock_);
    return f;
}

void Gps::setSimulated(bool on)
{
    simulated_ = on;
    ESP_LOGI(TAG, "GPS: %s", on ? "Simulation" : "Modul an J5");
}

void Gps::simSetPosition(const GeoPoint &pos)
{
    portENTER_CRITICAL(&lock_);
    simPos_ = pos;
    portEXIT_CRITICAL(&lock_);
}

void Gps::simSetQuality(SimQuality q) { simQuality_ = q; }

void Gps::simSetTime(UtcTime t)
{
    portENTER_CRITICAL(&lock_);
    simTimeBase_ = t;
    simTimeSetMs_ = nowMs();
    portEXIT_CRITICAL(&lock_);
}

UtcTime Gps::simTime() const
{
    portENTER_CRITICAL(&lock_);
    const UtcTime t = simTimeBase_ + (nowMs() - simTimeSetMs_) / 1000;
    portEXIT_CRITICAL(&lock_);
    return t;
}

void Gps::simRestartAcquisition()
{
    portENTER_CRITICAL(&lock_);
    simAcquireMs_ = nowMs();
    portEXIT_CRITICAL(&lock_);
}

void Gps::taskEntry(void *self)
{
    auto *g = static_cast<Gps *>(self);
    for (;;) {
        if (g->simulated_) {
            g->runSimulated();
            vTaskDelay(pdMS_TO_TICKS(1000)); // 1 Hz wie das Modul
        } else {
            g->runReal();
        }
    }
}

void Gps::runReal()
{
    uint8_t buf[128];
    // Kurzes Timeout, damit ein Umschalten auf Simulation schnell wirkt.
    const int n = uart_read_bytes(kUart, buf, sizeof buf, pdMS_TO_TICKS(100));
    for (int i = 0; i < n; i++) {
        if (parser_.feed(static_cast<char>(buf[i]))) publish(parser_.fix());
    }
}

void Gps::runSimulated()
{
    GpsFix f;
    portENTER_CRITICAL(&lock_);
    const uint32_t searching = nowMs() - simAcquireMs_;
    const GeoPoint pos = simPos_;
    portEXIT_CRITICAL(&lock_);

    // Kleine Schwankung von ±1,5 m wie beim echten Empfänger (einfacher LCG).
    auto jitter = [this] {
        noise_ = noise_ * 1103515245u + 12345u;
        return (static_cast<int>((noise_ >> 16) % 301) - 150) / 100.0 / 111195.0; // Grad
    };

    f.hasTime = true;
    f.time = simTime();
    if (simQuality_ == SimQuality::None || searching < kSimAcquireMs / 3) {
        f.satellites = 0; // Suche: noch nichts
        f.hasTime = searching >= kSimAcquireMs / 3 && simQuality_ != SimQuality::None;
    } else if (searching < kSimAcquireMs) {
        f.valid = true; // erster 2D-Fix, noch ungenau
        f.satellites = 3;
        f.hdop = 4.8f;
    } else if (simQuality_ == SimQuality::Bad) {
        f.valid = true;
        f.fix3d = true;
        f.satellites = 4;
        f.hdop = 3.5f;
    } else {
        f.valid = true;
        f.fix3d = true;
        f.satellites = 8;
        f.hdop = 1.0f;
    }
    if (f.valid) f.pos = {pos.lat + jitter(), pos.lon + jitter()};
    publish(f);
}

void Gps::publish(const GpsFix &fix)
{
    portENTER_CRITICAL(&lock_);
    latest_ = fix;
    portEXIT_CRITICAL(&lock_);
    if (queue_) queue_->post(EventType::GpsUpdate);
}

} // namespace yarc
