/**
 * @file    ble_service.cpp
 * @brief   Bluetooth LE der Box (NimBLE), siehe ble_service.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 *
 * Aufbau nach dem ESP-IDF-Beispiel bleprph, mit diesen Abweichungen:
 * - Die Box zeigt eine zufällige PIN (nicht fest), Secure Connections mit MITM.
 * - Besitzerregel: Gibt es eine Kopplung, wird jede neue abgelehnt.
 * - Alle Charakteristiken nur verschlüsselt und authentifiziert.
 */
#include "ble_service.hpp"

#include <cstdio>
#include <cstring>

#include "cbor.hpp"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_store.h"
#include "host/util/util.h"
#include "nvs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

extern "C" void ble_store_config_init(void); // ohne eigenen Header in ESP-IDF

namespace yarc {

namespace {
constexpr const char *TAG = "ble";
BleService *g_self = nullptr; // NimBLE-Rückrufe haben keinen Kontextzeiger für GAP/Sync

/** UUID 5941xxxx-5243-4232-8f00-7961726332de (little-endian für NimBLE). */
constexpr ble_uuid128_t uuid(uint16_t n)
{
    ble_uuid128_t u{};
    u.u.type = BLE_UUID_TYPE_128;
    const uint8_t base[16] = {0xde, 0x32, 0x63, 0x72, 0x61, 0x79, 0x00, 0x8f,
                              0x32, 0x42, 0x43, 0x52, 0x00, 0x00, 0x41, 0x59};
    for (int i = 0; i < 16; i++) u.value[i] = base[i];
    u.value[12] = static_cast<uint8_t>(n & 0xFF);
    u.value[13] = static_cast<uint8_t>(n >> 8);
    return u;
}

const ble_uuid128_t kServiceUuid = uuid(0x0000);
const ble_uuid128_t kRequestUuid = uuid(0x0001);
const ble_uuid128_t kEventUuid = uuid(0x0002);
const ble_uuid128_t kBulkUuid = uuid(0x0003);

uint16_t g_eventHandle = 0; // Attribut-Handle von „event“ (für Notify)

int accessCb(uint16_t conn, uint16_t attr, ble_gatt_access_ctxt *ctxt, void *)
{
    return g_self ? g_self->onAccess(conn, attr, ctxt) : BLE_ATT_ERR_UNLIKELY;
}

int gapCb(ble_gap_event *event, void *) { return g_self ? g_self->onGapEvent(event) : 0; }

void onSyncCb() { if (g_self) g_self->onSync(); }
void onResetCb(int reason) { ESP_LOGW(TAG, "NimBLE-Reset, Grund %d", reason); }

void hostTask(void *)
{
    nimble_port_run(); // kehrt erst bei nimble_port_stop() zurück
    nimble_port_freertos_deinit();
}

// GATT-Tabelle: muss die ganze Laufzeit bestehen. Zugriff nur verschlüsselt
// und authentifiziert (MITM), sonst lehnt NimBLE mit „Insufficient Authentication“ ab.
ble_gatt_chr_def g_chrs[4];
ble_gatt_svc_def g_svcs[2];

void buildTable()
{
    std::memset(g_chrs, 0, sizeof g_chrs);
    std::memset(g_svcs, 0, sizeof g_svcs);
    g_chrs[0].uuid = &kRequestUuid.u;
    g_chrs[0].access_cb = accessCb;
    g_chrs[0].flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC | BLE_GATT_CHR_F_WRITE_AUTHEN;
    g_chrs[1].uuid = &kEventUuid.u;
    g_chrs[1].access_cb = accessCb;
    g_chrs[1].flags = BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC |
                      BLE_GATT_CHR_F_READ_AUTHEN;
    g_chrs[1].val_handle = &g_eventHandle;
    g_chrs[2].uuid = &kBulkUuid.u;
    g_chrs[2].access_cb = accessCb;
    g_chrs[2].flags = BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC | BLE_GATT_CHR_F_WRITE_AUTHEN;
    // g_chrs[3] bleibt leer: Ende der Liste
    g_svcs[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
    g_svcs[0].uuid = &kServiceUuid.u;
    g_svcs[0].characteristics = g_chrs;
}

/**
 * Alle Adresszuordnungen löschen (wechselnde Handy-Adresse → Identität, NVS
 * „nimble_bond/rpa_rec_N“). ble_store_clear() erfasst sie nicht: Der leere
 * Schlüssel passt auf keinen Eintrag. Ohne Aufräumen ist der Speicher nach drei
 * Handys voll. Danach die Kopplungsdaten neu aus dem NVS laden.
 */
void clearRpaRecords()
{
    nvs_handle_t h;
    if (nvs_open("nimble_bond", NVS_READWRITE, &h) != ESP_OK) return;
    int n = 0;
    char key[16];
    for (int i = 0; i <= 16; i++) {
        std::snprintf(key, sizeof key, "rpa_rec_%d", i);
        if (nvs_erase_key(h, key) == ESP_OK) n++;
    }
    nvs_commit(h);
    nvs_close(h);
    if (n) {
        ble_store_config_init(); // Zähler zurücksetzen, Rest neu aus dem NVS
        ESP_LOGI(TAG, "%d alte Adresszuordnung(en) gelöscht", n);
    }
}

/**
 * Speicher voll: Bei den Adresszuordnungen alte Einträge löschen und das
 * Schreiben wiederholen. Die Standardregel (ble_store_util_status_rr)
 * entkoppelt sonst das älteste Handy – oft gerade das, das koppelt, und die
 * Verbindung bricht ab (Android-Test 30.11.2026: „write_rpa_rec rc=27“).
 */
int onStoreStatus(ble_store_status_event *event, void *arg)
{
    if (event->event_code == BLE_STORE_EVENT_OVERFLOW && event->overflow.obj_type == BLE_STORE_OBJ_TYPE_PEER_ADDR) {
        clearRpaRecords();
        return 0;
    }
    return ble_store_util_status_rr(event, arg);
}

} // namespace

void BleService::init(EventQueue &queue)
{
    queue_ = &queue;
    g_self = this;
    lock_ = xSemaphoreCreateMutex();

    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_BT);
    std::snprintf(defaultName_, sizeof defaultName_, "YARC-%02X%02X", mac[4], mac[5]);
    if (name_[0] == '\0' || std::strcmp(name_, "YARC") == 0) std::strcpy(name_, defaultName_);
    std::snprintf(mac_, sizeof mac_, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
                  mac[5]);

    if (nimble_port_init() != ESP_OK) {
        ESP_LOGE(TAG, "NimBLE nicht gestartet");
        return;
    }
    ble_hs_cfg.reset_cb = onResetCb;
    ble_hs_cfg.sync_cb = onSyncCb;
    ble_hs_cfg.store_status_cb = onStoreStatus;
    // Box hat nur ein Display: Sie zeigt die PIN, das Handy gibt sie ein.
    ble_hs_cfg.sm_io_cap = BLE_HS_IO_DISPLAY_ONLY;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 1;
    ble_hs_cfg.sm_sc = 1; // LE Secure Connections
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID; // IRK: Handy mit wechselnder Adresse wiedererkennen

    ble_svc_gap_init();
    ble_svc_gatt_init();
    buildTable();
    int rc = ble_gatts_count_cfg(g_svcs);
    if (rc == 0) rc = ble_gatts_add_svcs(g_svcs);
    if (rc != 0) ESP_LOGE(TAG, "GATT-Tabelle: %d", rc);
    ble_svc_gap_device_name_set(name_);
    ble_store_config_init(); // Kopplungen im NVS (CONFIG_BT_NIMBLE_NVS_PERSIST)
    if (!hasOwner()) clearRpaRecords(); // Reste früherer Kopplungen (vor Firmware 0.5.3 nicht gelöscht)
    nimble_port_freertos_init(hostTask);
    ESP_LOGI(TAG, "%s (%s), Besitzer: %s", name_, mac_, hasOwner() ? "ja" : "nein");
}

void BleService::onSync()
{
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &ownAddrType_);
    synced_ = true;
    if (wanted_) advertise(); // enable() kam vor dem Start des Hosts
}

void BleService::setName(const char *name)
{
    std::snprintf(name_, sizeof name_, "%s", (name && *name) ? name : defaultName_);
    if (synced_) ble_svc_gap_device_name_set(name_);
}

bool BleService::hasOwner() const
{
    int n = 0;
    ble_store_util_count(BLE_STORE_OBJ_TYPE_OUR_SEC, &n);
    return n > 0;
}

void BleService::enable()
{
    wanted_ = true;
    if (synced_ && conn_ == 0xFFFF) advertise();
}

void BleService::disable()
{
    wanted_ = false;
    if (ble_gap_adv_active()) ble_gap_adv_stop();
    if (conn_ != 0xFFFF) ble_gap_terminate(conn_, BLE_ERR_REM_USER_CONN_TERM);
    state_ = BleState::Off;
    passkey_ = 0;
}

void BleService::advertise()
{
    // Werbung: Flags + 128-Bit-Service-UUID (passt in 31 Byte).
    ble_hs_adv_fields adv{};
    adv.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv.uuids128 = &kServiceUuid;
    adv.num_uuids128 = 1;
    adv.uuids128_is_complete = 1;
    int rc = ble_gap_adv_set_fields(&adv);

    // Scan-Antwort: Name und Herstellerfeld (Firma 0xFFFF = Test/ohne ID, Bit 0 = hat Besitzer).
    static uint8_t mfg[3];
    mfg[0] = 0xFF;
    mfg[1] = 0xFF;
    mfg[2] = hasOwner() ? 0x01 : 0x00;
    ble_hs_adv_fields rsp{};
    rsp.name = reinterpret_cast<const uint8_t *>(name_);
    rsp.name_len = static_cast<uint8_t>(std::strlen(name_));
    rsp.name_is_complete = 1;
    rsp.mfg_data = mfg;
    rsp.mfg_data_len = sizeof mfg;
    if (rc == 0) rc = ble_gap_adv_rsp_set_fields(&rsp);

    ble_gap_adv_params p{};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    if (rc == 0) rc = ble_gap_adv_start(ownAddrType_, nullptr, BLE_HS_FOREVER, &p, gapCb, nullptr);
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "Werbung: %d", rc);
        return;
    }
    state_ = BleState::Advertising;
    ESP_LOGI(TAG, "Werbung als %s", name_);
}

int BleService::onGapEvent(ble_gap_event *e)
{
    switch (e->type) {
    case BLE_GAP_EVENT_CONNECT: {
        if (e->connect.status != 0) {
            if (wanted_) advertise();
            return 0;
        }
        conn_ = e->connect.conn_handle;
        ble_gap_conn_desc d{};
        const bool secure = ble_gap_conn_find(conn_, &d) == 0 && d.sec_state.encrypted && d.sec_state.authenticated;
        if (secure) {
            // Ein gekoppeltes Handy (macOS, iOS) verschlüsselt oft selbst, schneller
            // als dieser Rückruf läuft. Dann nichts mehr anstoßen (Log 29.11.2026).
            markConnected(d.sec_state.bonded);
        } else if (state_ != BleState::Connected) {
            state_ = BleState::Pairing;
            ESP_LOGI(TAG, "Handy verbunden, Sicherheit wird geprüft");
            // Die Box verlangt Verschlüsselung: Ein gekoppeltes Handy nutzt seinen
            // Schlüssel, ein neues muss koppeln (PIN).
            ble_gap_security_initiate(conn_);
        }
        return 0;
    }

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "getrennt, Grund 0x%x", e->disconnect.reason);
        {
            const bool wasConnected = state_ == BleState::Connected;
            conn_ = 0xFFFF;
            passkey_ = 0;
            mtu_ = 23;
            state_ = BleState::Off;
            if (wasConnected) queue_->post(EventType::BleDisconnected);
            else if (wanted_) advertise(); // abgewiesenes Handy: weiter sichtbar bleiben
        }
        return 0;

    case BLE_GAP_EVENT_PASSKEY_ACTION:
        if (hasOwner()) {
            // Besitzerregel: Die Box hat schon einen Besitzer, neue Kopplung ablehnen.
            ESP_LOGW(TAG, "Kopplung abgelehnt: Box hat einen Besitzer");
            ble_gap_terminate(e->passkey.conn_handle, BLE_ERR_AUTH_FAIL);
            return 0;
        }
        if (e->passkey.params.action == BLE_SM_IOACT_DISP) {
            ble_sm_io io{};
            io.action = BLE_SM_IOACT_DISP;
            io.passkey = 100000 + esp_random() % 900000; // immer 6 Ziffern
            passkey_ = io.passkey;
            ble_sm_inject_io(e->passkey.conn_handle, &io);
            ESP_LOGI(TAG, "Kopplung: PIN %06lu", static_cast<unsigned long>(io.passkey));
            queue_->post(EventType::BlePasskey);
        } else {
            ble_gap_terminate(e->passkey.conn_handle, BLE_ERR_AUTH_FAIL); // nur Passkey-Anzeige erlaubt
        }
        return 0;

    case BLE_GAP_EVENT_ENC_CHANGE: {
        ble_gap_conn_desc d{};
        const bool found = ble_gap_conn_find(e->enc_change.conn_handle, &d) == 0;
        if (found && d.sec_state.encrypted && d.sec_state.authenticated) {
            conn_ = e->enc_change.conn_handle;
            markConnected(d.sec_state.bonded);
        } else if (state_ == BleState::Connected && e->enc_change.status != 0) {
            // Ein überzähliger zweiter Sicherheitsablauf ist gescheitert, die
            // Verbindung selbst ist aber sicher: nichts tun.
            ESP_LOGW(TAG, "zweiter Sicherheitsablauf gescheitert (Status %d), Verbindung bleibt", e->enc_change.status);
        } else {
            ESP_LOGW(TAG, "Verschlüsselung fehlgeschlagen (Status %d, verschlüsselt %d, authentifiziert %d), trennen",
                     e->enc_change.status, d.sec_state.encrypted, d.sec_state.authenticated);
            ble_gap_terminate(e->enc_change.conn_handle, BLE_ERR_AUTH_FAIL);
        }
        return 0;
    }

    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        // Das gekoppelte Handy hat die Box vergessen und koppelt neu: alte
        // Kopplung löschen und neu zulassen (gleiche Identität, also derselbe Besitzer).
        ble_gap_conn_desc d{};
        if (ble_gap_conn_find(e->repeat_pairing.conn_handle, &d) == 0) ble_store_util_delete_peer(&d.peer_id_addr);
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }

    case BLE_GAP_EVENT_MTU:
        mtu_ = e->mtu.value;
        ESP_LOGI(TAG, "MTU %u", e->mtu.value);
        return 0;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        if (wanted_ && conn_ == 0xFFFF) advertise();
        return 0;

    default:
        return 0;
    }
}

int BleService::onAccess(uint16_t conn, uint16_t attr, ble_gatt_access_ctxt *ctxt)
{
    (void)conn;
    (void)attr;
    if (ctxt->op == BLE_GATT_ACCESS_OP_READ_CHR) return 0; // „event“ lesen: leer
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    const ble_uuid_t *u = ctxt->chr->uuid;
    if (ble_uuid_cmp(u, &kRequestUuid.u) == 0) {
        const uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len == 0 || len > kMaxRequest) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        std::string buf(len, '\0');
        uint16_t got = 0;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf.data(), len, &got) != 0) return BLE_ATT_ERR_UNLIKELY;
        xSemaphoreTake(lock_, portMAX_DELAY);
        const bool busy = requestFull_;
        if (!busy) {
            request_ = std::move(buf);
            requestFull_ = true;
        }
        xSemaphoreGive(lock_);
        if (busy) return 0x80; // Anwendungsfehler „busy“: vorige Anfrage läuft noch
        ESP_LOGI(TAG, "Anfrage empfangen (%u Byte)", len);
        queue_->post(EventType::BleRequest);
        return 0;
    }
    if (ble_uuid_cmp(u, &kBulkUuid.u) == 0) {
        // Block: 4 Byte Offset (little-endian) + Daten. Schreiben ohne Antwort,
        // Fehler fallen deshalb erst beim Abschluss auf (Länge, CRC).
        const uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
        if (len < 5) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        uint8_t buf[520];
        uint16_t got = 0;
        if (len > sizeof buf || ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof buf, &got) != 0) return BLE_ATT_ERR_UNLIKELY;
        const uint32_t off = buf[0] | (buf[1] << 8) | (buf[2] << 16) | (static_cast<uint32_t>(buf[3]) << 24);
        const size_t n = got - 4;
        xSemaphoreTake(lock_, portMAX_DELAY);
        if (bulkActive_ && off + n <= bulk_.size()) {
            std::memcpy(bulk_.data() + off, buf + 4, n);
            bulkReceived_ += n;
        }
        xSemaphoreGive(lock_);
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

void BleService::markConnected(bool bonded)
{
    if (state_ == BleState::Connected) return; // nur einmal melden
    passkey_ = 0;
    state_ = BleState::Connected;
    ESP_LOGI(TAG, "Besitzer verbunden%s", bonded ? " (gekoppelt)" : "");
    queue_->post(EventType::BleConnected);
}

void BleService::beginBulk(size_t size)
{
    xSemaphoreTake(lock_, portMAX_DELAY);
    bulk_.assign(size, '\0');
    bulkReceived_ = 0;
    bulkActive_ = true;
    xSemaphoreGive(lock_);
}

bool BleService::takeBulk(std::string &out, size_t &received)
{
    xSemaphoreTake(lock_, portMAX_DELAY);
    const bool had = bulkActive_;
    if (had) {
        out = std::move(bulk_);
        received = bulkReceived_;
    }
    bulk_.clear();
    bulk_.shrink_to_fit(); // bis zu 32 KB freigeben
    bulkActive_ = false;
    xSemaphoreGive(lock_);
    return had;
}

bool BleService::takeRequest(std::string &out)
{
    xSemaphoreTake(lock_, portMAX_DELAY);
    const bool had = requestFull_;
    if (had) {
        out = std::move(request_);
        requestFull_ = false;
    }
    xSemaphoreGive(lock_);
    return had;
}

bool BleService::notifyRaw(const std::string &bytes)
{
    const uint16_t c = conn_;
    if (c == 0xFFFF || state_ != BleState::Connected) {
        ESP_LOGW(TAG, "Notify verworfen: %s", c == 0xFFFF ? "keine Verbindung" : "nicht authentifiziert");
        return false;
    }
    for (int attempt = 0; attempt < 20; attempt++) {
        os_mbuf *om = ble_hs_mbuf_from_flat(bytes.data(), static_cast<uint16_t>(bytes.size()));
        if (om) {
            const int rc = ble_gatts_notify_custom(c, g_eventHandle, om); // gibt om in jedem Fall frei
            if (rc == 0) return true;
            if (rc != BLE_HS_ENOMEM) {
                ESP_LOGW(TAG, "Notify: %d", rc);
                return false;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10)); // Sendepuffer voll: kurz warten
    }
    return false;
}

void BleService::send(const std::string &msg, int id)
{
    const size_t room = mtu_ - 3; // Nutzlast eines Notify (ATT-Kopf 3 Byte)
    if (msg.size() <= room || id < 0) {
        notifyRaw(msg);
        return;
    }
    // Teilen: {"id":…, "part":i, "parts":n, "data":h'…'}. Der Rahmen braucht
    // bis zu ca. 30 Byte (Schlüssel, Zahlen, Länge des Byte-Strings), dazu
    // Reserve. Ein zu großes Notify würde stillschweigend abgeschnitten.
    constexpr size_t kFrame = 40;
    const size_t chunk = room > kFrame + 16 ? room - kFrame : 16;
    const size_t parts = (msg.size() + chunk - 1) / chunk;
    for (size_t i = 0; i < parts; i++) {
        CborWriter w;
        w.map(4);
        w.key("id");
        w.uint(static_cast<uint64_t>(id));
        w.key("part");
        w.uint(i);
        w.key("parts");
        w.uint(parts);
        w.key("data");
        const size_t off = i * chunk;
        w.bytes(msg.data() + off, msg.size() - off < chunk ? msg.size() - off : chunk);
        if (w.data().size() > room) { // darf nicht vorkommen: lieber melden als Daten verlieren
            ESP_LOGE(TAG, "Teil %u zu groß (%u > %u Byte)", static_cast<unsigned>(i),
                     static_cast<unsigned>(w.data().size()), static_cast<unsigned>(room));
            return;
        }
        if (!notifyRaw(w.data())) return;
    }
}

void BleService::releaseOwner()
{
    ESP_LOGW(TAG, "Box freigegeben: alle Kopplungen gelöscht");
    ble_store_clear();
    clearRpaRecords();
    if (conn_ != 0xFFFF) ble_gap_terminate(conn_, BLE_ERR_REM_USER_CONN_TERM);
}

} // namespace yarc
