/**
 * @file    ble_service.hpp
 * @brief   Bluetooth LE der Box (NimBLE): Werbung, Koppeln mit PIN, Besitzer,
 *          GATT-Service mit request/event/bulk (BLE-Protokoll.md 1–2).
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Threads: NimBLE ruft seine Rückrufe im eigenen Host-Task auf. Dort wird
 * nichts ausgeführt: Eine Anfrage landet in einem Fach (höchstens eine), dazu
 * ein Event in die Queue. Der Ablauf-Task holt sie mit takeRequest() ab und
 * antwortet mit send(). Zustand und PIN sind atomar lesbar.
 */
#pragma once
#include <atomic>
#include <cstdint>
#include <string>

#include "event_queue.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// NimBLE-Typen (C, globaler Namensraum), nur als Zeiger in den Rückrufen
struct ble_gap_event;
struct ble_gatt_access_ctxt;

namespace yarc {

/** Zustand der Bluetooth-Verbindung. */
enum class BleState : uint8_t {
    Off,         ///< keine Werbung, keine Verbindung
    Advertising, ///< sichtbar, wartet auf das Handy
    Pairing,     ///< Handy verbunden, Kopplung läuft (PIN angezeigt)
    Connected,   ///< Besitzer verbunden und authentifiziert
};

class BleService {
public:
    /** Größte Anfrage, die angenommen wird (passt in eine ATT-Schreibaktion mit MTU 512). */
    static constexpr size_t kMaxRequest = 512;

    /**
     * @brief NimBLE starten (Host-Task, GATT, Bond-Speicher im NVS). Danach ist
     *        Bluetooth aus, bis enable() kommt. NVS muss schon laufen (Storage::init).
     * @param queue Ziel für BlePasskey/BleConnected/BleDisconnected/BleRequest
     */
    void init(EventQueue &queue);

    /** @brief Werbung starten (sichtbar werden). */
    void enable();
    /** @brief Werbung beenden, bestehende Verbindung trennen. */
    void disable();

    BleState state() const { return state_; }
    /** @brief PIN der laufenden Kopplung (6 Ziffern), 0 = keine. */
    uint32_t passkey() const { return passkey_; }
    /** @brief Es gibt einen Besitzer (mindestens eine gespeicherte Kopplung). */
    bool hasOwner() const;
    /** @brief Name in der Werbung, z. B. „YARC-3F2A“. */
    const char *name() const { return name_; }
    /**
     * @brief Eigenen Namen setzen (Parameter bleName), leer = „YARC-“ + MAC.
     *        Gilt ab der nächsten Werbung.
     */
    void setName(const char *name);

    /** @brief MAC-Adresse als Text „AA:BB:…“. */
    const char *mac() const { return mac_; }

    /**
     * @brief Wartende Anfrage abholen. Thread: Ablauf-Task.
     * @return false, wenn keine da ist
     */
    bool takeRequest(std::string &out);

    /**
     * @brief Antwort oder Ereignis an die App senden (Notify auf „event“).
     *        Zu Großes wird in Teile zerlegt (BLE-Protokoll 2.1).
     * @param msg CBOR
     * @param id  id der Anfrage, -1 = Ereignis (wird nie geteilt)
     * Thread: Ablauf-Task.
     */
    void send(const std::string &msg, int id = -1);

    /**
     * @brief Empfang über „bulk“ vorbereiten: Puffer mit size Byte anlegen.
     *        Jeder Block: 4 Byte Offset (little-endian) + Daten (BLE-Protokoll 5).
     */
    void beginBulk(size_t size);

    /**
     * @brief Empfangene Daten abholen und den Puffer freigeben.
     * @param out      alle Daten
     * @param received empfangene Bytes (= size, wenn vollständig)
     * @return false, wenn keine Übertragung lief
     */
    bool takeBulk(std::string &out, size_t &received);

    /** @brief Besitzer und alle Kopplungen löschen, Verbindung trennen („Box freigeben“). */
    void releaseOwner();

    // ── Nur für die NimBLE-Rückrufe (C-Schnittstelle) ──
    int onGapEvent(::ble_gap_event *event);
    int onAccess(uint16_t connHandle, uint16_t attrHandle, ::ble_gatt_access_ctxt *ctxt);
    void onSync();

private:
    void advertise();                         ///< Werbung mit aktuellem Namen und Besitzer-Bit
    void markConnected(bool bonded);          ///< sichere Verbindung: Zustand setzen, BleConnected einmal melden
    bool notifyRaw(const std::string &bytes); ///< ein Notify, mit kurzem Warten bei vollem Puffer

    EventQueue *queue_ = nullptr;
    std::atomic<BleState> state_{BleState::Off};
    std::atomic<uint32_t> passkey_{0};
    std::atomic<bool> wanted_{false};    ///< enable() aktiv
    std::atomic<bool> synced_{false};    ///< NimBLE-Host bereit
    std::atomic<uint16_t> conn_{0xFFFF}; ///< Verbindung, 0xFFFF = keine
    std::atomic<uint16_t> mtu_{23};
    uint8_t ownAddrType_ = 0;
    char name_[16] = "YARC";
    char defaultName_[16] = "YARC"; ///< „YARC-“ + 4 Hex-Ziffern der MAC
    char mac_[18] = "";

    SemaphoreHandle_t lock_ = nullptr; ///< schützt das Anfrage-Fach
    std::string request_;              ///< wartende Anfrage
    bool requestFull_ = false;
    bool bulkActive_ = false;          ///< beginBulk() lief, Blöcke werden angenommen
    std::string bulk_;                 ///< Puffer der Übertragung (PSRAM über malloc)
    size_t bulkReceived_ = 0;          ///< empfangene Bytes (Summe der Blöcke)
};

} // namespace yarc
