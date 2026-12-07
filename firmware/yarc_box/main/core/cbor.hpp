/**
 * @file    cbor.hpp
 * @brief   Kleines CBOR (RFC 8949) zum Schreiben und Lesen der Bluetooth-
 *          Nachrichten und des Abenteuers (BLE-Protokoll.md).
 * @layer   core (ohne ESP-IDF, auf dem Mac testbar)
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Unterstützt: Ganzzahlen, Byte-Strings, Texte, Arrays, Maps, false/true/null,
 * Kommazahlen (lesen: Half, Single, Double; schreiben: Double). Nur Elemente
 * mit fester Länge, keine Tags. Mehr braucht das Protokoll nicht.
 * Der Leser arbeitet direkt auf den Bytes, ohne Kopie und ohne Heap.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace yarc {

/** Schreibt CBOR in einen wachsenden Puffer. */
class CborWriter {
public:
    void map(size_t pairs) { head(5, pairs); }   ///< Map mit pairs Schlüssel/Wert-Paaren beginnen
    void array(size_t items) { head(4, items); } ///< Array mit items Einträgen beginnen
    void text(std::string_view s);               ///< UTF-8-Text
    void key(std::string_view k) { text(k); }    ///< Schlüssel einer Map (Text)
    void uint(uint64_t v) { head(0, v); }        ///< Ganzzahl ≥ 0
    void sint(int64_t v);                        ///< Ganzzahl mit Vorzeichen
    void boolean(bool v) { buf_ += static_cast<char>(v ? 0xF5 : 0xF4); }
    void null() { buf_ += static_cast<char>(0xF6); }
    void real(double v);                         ///< Kommazahl (Double, 9 Byte)
    void bytes(const void *data, size_t len);    ///< Byte-String
    /** @brief Fertig kodiertes CBOR-Element unverändert anhängen (z. B. ein ganzes Abenteuer). */
    void raw(std::string_view cbor) { buf_.append(cbor.data(), cbor.size()); }

    const std::string &data() const { return buf_; }
    void clear() { buf_.clear(); }

private:
    void head(int major, uint64_t arg); ///< Kopfbyte mit Längen-/Wertangabe

    std::string buf_;
};

/** Art eines CBOR-Elements. */
enum class CborType : uint8_t { Invalid, Uint, Nint, Bytes, Text, Array, Map, False, True, Null, Real };

/**
 * @brief Sicht auf ein einzelnes CBOR-Element in einem Puffer.
 *
 * Alle Zugriffe prüfen die Grenzen. Ein ungültiges Element (kaputte Daten,
 * fehlender Schlüssel) liefert bei as…() den Ersatzwert.
 */
class CborReader {
public:
    CborReader() = default;
    /** @brief Erstes Element der Daten. */
    CborReader(const void *data, size_t len);
    explicit CborReader(std::string_view s) : CborReader(s.data(), s.size()) {}

    bool valid() const { return type_ != CborType::Invalid; }
    CborType type() const { return type_; }
    /** @brief Anzahl Einträge (Array) bzw. Paare (Map), Länge (Text/Bytes). */
    size_t size() const { return valid() ? static_cast<size_t>(arg_) : 0; }

    /** @brief Wert zu einem Text-Schlüssel einer Map. Ungültig, wenn es ihn nicht gibt. */
    CborReader find(std::string_view key) const;
    /** @brief i-ter Eintrag eines Arrays. */
    CborReader at(size_t i) const;
    /** @brief i-tes Paar einer Map. */
    bool entry(size_t i, CborReader &key, CborReader &value) const;

    /** @brief Byte-Länge des ganzen Elements (mit Inhalt). 0, wenn ungültig. */
    size_t encodedSize() const;

    int64_t asInt(int64_t fallback = 0) const;
    double asReal(double fallback = 0) const; ///< nimmt auch Ganzzahlen
    bool asBool(bool fallback = false) const;
    std::string_view asText(std::string_view fallback = {}) const;
    std::string_view asBytes() const;
    bool isNull() const { return type_ == CborType::Null; }

private:
    CborReader(const uint8_t *p, const uint8_t *end);
    /** Ende dieses Elements bestimmen. nullptr bei Fehler. */
    static const uint8_t *skip(const uint8_t *p, const uint8_t *end, int depth);
    /** Kopf lesen. nullptr bei Fehler, sonst Zeiger hinter den Kopf. */
    static const uint8_t *readHead(const uint8_t *p, const uint8_t *end, int &major, int &info, uint64_t &arg);

    const uint8_t *p_ = nullptr;    ///< Anfang des Elements
    const uint8_t *body_ = nullptr; ///< hinter dem Kopf
    const uint8_t *end_ = nullptr;  ///< Ende des Puffers
    CborType type_ = CborType::Invalid;
    int info_ = 0;
    uint64_t arg_ = 0;
};

} // namespace yarc
