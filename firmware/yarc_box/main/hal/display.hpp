/**
 * @file    display.hpp
 * @brief   OLED-Display der Box (SH1106, 128 × 64) als C++-Klasse über dem
 *          C-Treiber sh1106: I²C-Bus, Text, Fortschrittsbalken, Einstellungen.
 * @layer   hal
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Thread: nur Ablauf-Task (BoxController/Screens). Gezeichnet wird in einen
 * Framebuffer, sichtbar wird er erst mit flush().
 */
#pragma once
#include <cstdint>

#include "driver/i2c_master.h"

namespace yarc {

/**
 * Schriftgröße (Firmware-Konzept 5.2, Schriften in components/drivers/pixel_fonts.c).
 */
enum class Font : uint8_t {
    Small, ///< misc-fixed 5×8: 25 Zeichen × 8 Zeilen, für Service und Status
    Large, ///< Spleen 8×16: 16 Zeichen × 4 Zeilen, für Abenteuer-, Spiel- und Systemtexte
};

class Display {
public:
    static constexpr int kWidth = 128;  ///< Breite in Pixeln
    static constexpr int kHeight = 64;  ///< Höhe in Pixeln

    /**
     * @brief I²C-Bus anlegen, Display suchen (0x3C/0x3D) und initialisieren.
     * @return false, wenn kein Display antwortet (Box läuft trotzdem weiter,
     *         alle Zeichenaufrufe sind dann wirkungslos). Blockiert ca. 50 ms.
     */
    bool init();

    /**
     * @brief I²C-Bus und Display komplett neu aufsetzen, wie nach einem Reset.
     *
     * Für Rev 1 nach Servo-Bewegungen (der 5-V-Wandler stört I²C) und nach
     * Fehlern. Der Framebuffer bleibt erhalten, Helligkeit und Drehung werden
     * neu gesetzt.
     * @return true, wenn das Display wieder antwortet
     */
    bool restart();

    /** @brief Framebuffer löschen. */
    void clear();

    /**
     * @brief Text (UTF-8) zeichnen. Zeichen außerhalb des Zeichenvorrats
     *        erscheinen als „?“, Pixel außerhalb des Bildes werden abgeschnitten.
     * @param x, y obere linke Ecke der ersten Zeichenzelle in Pixeln
     * @return x-Position hinter dem Text
     */
    int text(int x, int y, const char *utf8, Font font = Font::Small);

    /** @brief Text waagerecht zentriert zeichnen. */
    void textCentered(int y, const char *utf8, Font font = Font::Small);

    /** @brief Breite eines Texts in Pixeln (Zeichen × Zellbreite). */
    int textWidth(const char *utf8, Font font = Font::Small) const;

    /** @brief Zeilenhöhe einer Schrift in Pixeln (8 bzw. 16). */
    static int lineHeight(Font font);

    /** @brief Waagerechte Linie über die ganze Breite (Trennlinie). */
    void separator(int y);

    /**
     * @brief Fortschrittsbalken mit Rahmen.
     * @param permille Füllstand 0–1000 (Werte außerhalb werden begrenzt)
     */
    void progressBar(int x, int y, int w, int h, int permille);

    /** @brief Framebuffer übertragen. @return false bei I²C-Fehler. Blockiert ca. 10–40 ms. */
    bool flush();

    /** @brief Panel ein/aus. Aus spart Strom, der Bildinhalt bleibt erhalten. */
    void setOn(bool on);

    /** @brief Helligkeit 0–255 (Parameter, Firmware-Konzept 6.8). */
    void setBrightness(uint8_t value);

    /** @brief Anzeige um 180° drehen (Parameter, Firmware-Konzept 6.8). */
    void setRotated(bool rotated);

    /** @brief true, wenn bei init()/restart() ein Display gefunden wurde. */
    bool present() const { return addr_ != 0; }

private:
    bool createBus();        ///< I²C-Master auf IO8/IO9 anlegen
    uint8_t findAddress();   ///< Bus nach 0x3C/0x3D absuchen, 0 = nichts gefunden
    void applySettings();    ///< Helligkeit und Drehung an das Display senden

    i2c_master_bus_handle_t bus_ = nullptr; ///< I²C-Master
    uint8_t addr_ = 0;                      ///< gefundene Adresse, 0 = kein Display
    uint8_t brightness_ = 0x80;             ///< letzter gesetzter Kontrast
    bool rotated_ = false;                  ///< letzte gesetzte Drehung
};

} // namespace yarc
