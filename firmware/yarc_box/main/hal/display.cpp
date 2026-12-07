/**
 * @file    display.cpp
 * @brief   OLED-Display der Box, siehe display.hpp.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "display.hpp"

#include <algorithm>

#include "board.hpp"
#include "esp_log.h"
#include "pixel_font.h"
#include "sh1106.h"
#include "utf8.hpp"

namespace yarc {

namespace {
constexpr const char *TAG = "display";

// 100 kHz statt 400 kHz: mehr Störabstand auf dem Kabel zum Modul (Rev 1,
// Störungen durch den 5-V-Wandler). 400 kHz liefen, sind aber empfindlicher.
constexpr uint32_t kI2cHz = 100000;

/** Tabelle zur Schriftgröße. */
const pixel_font_t &fontOf(Font f) { return f == Font::Large ? font_large : font_small; }
} // namespace

bool Display::createBus()
{
    i2c_master_bus_config_t cfg{};
    cfg.i2c_port = I2C_NUM_0;
    cfg.sda_io_num = board::kI2cSda;
    cfg.scl_io_num = board::kI2cScl;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.glitch_ignore_cnt = 7;
    cfg.flags.enable_internal_pullup = false; // externe 4,7k auf der Platine
    const esp_err_t err = i2c_new_master_bus(&cfg, &bus_);
    if (err != ESP_OK) ESP_LOGE(TAG, "I2C-Bus: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

uint8_t Display::findAddress()
{
    for (uint8_t a : {uint8_t{0x3C}, uint8_t{0x3D}}) {
        if (i2c_master_probe(bus_, a, 20) == ESP_OK) return a;
    }
    return 0;
}

void Display::applySettings()
{
    sh1106_set_contrast(brightness_);
    sh1106_set_rotated(rotated_);
}

bool Display::init()
{
    if (!createBus()) return false;
    addr_ = findAddress();
    if (!addr_) {
        // Häufigste Ursachen: Lötbrücken JP1/JP2 falsch (VCC/GND vertauscht), Kabel J4.
        ESP_LOGE(TAG, "Kein Display auf 0x3C/0x3D gefunden");
        return false;
    }
    if (sh1106_init(bus_, addr_, kI2cHz) != ESP_OK) {
        addr_ = 0;
        return false;
    }
    applySettings();
    ESP_LOGI(TAG, "SH1106 auf 0x%02X", addr_);
    return true;
}

bool Display::restart()
{
    // Reihenfolge wichtig: erst das Gerät abmelden, dann den Bus löschen.
    sh1106_deinit();
    if (bus_) i2c_del_master_bus(bus_);
    bus_ = nullptr;
    addr_ = 0;
    if (!createBus()) return false;
    addr_ = findAddress();
    if (!addr_) return false;
    // sh1106_init löscht das Display, der Framebuffer wird danach neu gesendet.
    if (sh1106_init(bus_, addr_, kI2cHz) != ESP_OK) return false;
    applySettings();
    return flush();
}

void Display::clear() { sh1106_clear(); }

int Display::lineHeight(Font font) { return fontOf(font).height; }

int Display::text(int x, int y, const char *utf8, Font font)
{
    const pixel_font_t &f = fontOf(font);
    while (const uint32_t cp = utf8::next(utf8)) {
        if (x >= kWidth) break; // Rest liegt rechts außerhalb
        const uint8_t *g = pixel_font_glyph(&f, cp);
        for (int row = 0; row < f.height; row++) {
            const uint8_t bits = g[row]; // Bit 7 = linkes Pixel
            if (!bits) continue;
            for (int col = 0; col < f.width; col++) {
                if (bits & (0x80 >> col)) sh1106_pixel(x + col, y + row, true);
            }
        }
        x += f.width;
    }
    return x;
}

void Display::textCentered(int y, const char *utf8, Font font)
{
    // Zu breiter Text: links bündig, damit nur das Ende abgeschnitten wird
    // und der Anfang lesbar bleibt (statt beidseitig beschnitten).
    const int w = textWidth(utf8, font);
    text(w > kWidth ? 0 : (kWidth - w) / 2, y, utf8, font);
}

int Display::textWidth(const char *utf8, Font font) const
{
    return static_cast<int>(utf8::length(utf8)) * fontOf(font).width;
}

void Display::separator(int y) { sh1106_hline(0, y, kWidth, true); }

void Display::progressBar(int x, int y, int w, int h, int permille)
{
    permille = std::clamp(permille, 0, 1000);
    sh1106_rect(x, y, w, h, true);
    const int inner = (w - 4) * permille / 1000; // 1 px Rahmen + 1 px Abstand je Seite
    if (inner > 0) sh1106_fill_rect(x + 2, y + 2, inner, h - 4, true);
}

bool Display::flush()
{
    if (!addr_) return false;
    return sh1106_flush() == ESP_OK;
}

void Display::setOn(bool on)
{
    if (addr_) sh1106_set_on(on);
}

void Display::setBrightness(uint8_t value)
{
    brightness_ = value;
    if (addr_) sh1106_set_contrast(value);
}

void Display::setRotated(bool rotated)
{
    rotated_ = rotated;
    if (addr_) sh1106_set_rotated(rotated);
}

} // namespace yarc
