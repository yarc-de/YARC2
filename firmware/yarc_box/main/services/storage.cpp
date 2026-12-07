/**
 * @file    storage.cpp
 * @brief   Parameter und Spielstand im NVS, siehe storage.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "storage.hpp"

#include <cstring>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace yarc {

namespace {
constexpr const char *TAG = "storage";
constexpr const char *kNamespace = "yarc";
constexpr const char *kKeyParams = "params";
constexpr const char *kKeyGame = "game";
constexpr const char *kKeyLock = "lock";

// Formatversionen: erhöhen, wenn sich Params oder GameState ändern.
constexpr uint16_t kParamsVersion = 3; // 2: yards, bleName; 3: gpsSimulated (30.11.2026)
constexpr uint16_t kGameVersion = 1;

/** Gespeicherte Parameter: Version + Inhalt. */
struct ParamsBlob {
    uint16_t version;
    Params params;
};

/** Gespeicherter Spielstand: Version, Abenteuer-Kennung, Inhalt. */
struct GameBlob {
    uint16_t version;
    uint32_t adventureId;
    GameState state;
};
} // namespace

bool Storage::init()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS wird neu angelegt (%s)", esp_err_to_name(err));
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err == ESP_OK) {
        nvs_handle_t h;
        err = nvs_open(kNamespace, NVS_READWRITE, &h);
        handle_ = h;
    }
    ok_ = err == ESP_OK;
    if (!ok_) ESP_LOGE(TAG, "NVS nicht nutzbar: %s", esp_err_to_name(err));
    return ok_;
}

bool Storage::readBlob(const char *key, void *data, size_t size)
{
    if (!ok_) return false;
    size_t len = size;
    const esp_err_t err = nvs_get_blob(handle_, key, data, &len);
    // Andere Größe = anderes Format: nicht verwenden
    return err == ESP_OK && len == size;
}

bool Storage::writeBlob(const char *key, const void *data, size_t size)
{
    if (!ok_) return false;
    esp_err_t err = nvs_set_blob(handle_, key, data, size);
    if (err == ESP_OK) err = nvs_commit(handle_); // erst der Commit macht es dauerhaft
    if (err != ESP_OK) ESP_LOGE(TAG, "%s speichern: %s", key, esp_err_to_name(err));
    return err == ESP_OK;
}

bool Storage::loadParams(Params &out)
{
    ParamsBlob b{};
    b.params = Params{}; // Standardwerte für Felder, die eine ältere Version noch nicht kannte
    if (!ok_) return false;
    size_t len = sizeof b;
    if (nvs_get_blob(handle_, kKeyParams, &b, &len) != ESP_OK) return false;
    // Version 2 ist ein Präfix von Version 3 (gpsSimulated hinten angehängt): übernehmen,
    // neues Feld bleibt beim Standard (echtes GPS)
    if (b.version == 2 && len <= sizeof b) {
        b.params.gpsSimulated = Params{}.gpsSimulated;
    } else if (b.version != kParamsVersion || len != sizeof b) {
        return false;
    }
    out = b.params;
    return true;
}

bool Storage::saveParams(const Params &p)
{
    ParamsBlob b;
    std::memset(&b, 0, sizeof b); // Füllbytes definiert, damit gleiche Werte gleiche Blobs ergeben
    b.version = kParamsVersion;
    b.params = p;
    return writeBlob(kKeyParams, &b, sizeof b);
}

bool Storage::loadGameState(uint32_t adventureId, GameState &out)
{
    GameBlob b;
    if (!readBlob(kKeyGame, &b, sizeof b) || b.version != kGameVersion) return false;
    if (b.adventureId != adventureId) {
        ESP_LOGW(TAG, "Spielstand gehört zu einem anderen Abenteuer (%08lx statt %08lx)",
                 static_cast<unsigned long>(b.adventureId), static_cast<unsigned long>(adventureId));
        return false;
    }
    out = b.state;
    return true;
}

bool Storage::saveGameState(uint32_t adventureId, const GameState &s)
{
    GameBlob b;
    std::memset(&b, 0, sizeof b);
    b.version = kGameVersion;
    b.adventureId = adventureId;
    b.state = s;
    return writeBlob(kKeyGame, &b, sizeof b);
}

int Storage::loadLockState()
{
    if (!ok_) return -1;
    uint8_t v = 0;
    if (nvs_get_u8(handle_, kKeyLock, &v) != ESP_OK) return -1;
    return v ? 1 : 0;
}

bool Storage::saveLockState(bool locked)
{
    if (!ok_) return false;
    esp_err_t err = nvs_set_u8(handle_, kKeyLock, locked ? 1 : 0);
    if (err == ESP_OK) err = nvs_commit(handle_);
    if (err != ESP_OK) ESP_LOGE(TAG, "lock speichern: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

void Storage::eraseAll()
{
    if (ok_) nvs_close(handle_);
    ok_ = false;
    nvs_flash_deinit(); // schließt auch die Handles von NimBLE
    const esp_err_t err = nvs_flash_erase();
    ESP_LOGW(TAG, "NVS gelöscht: %s", esp_err_to_name(err));
}

bool Storage::eraseGameState()
{
    if (!ok_) return false;
    const esp_err_t err = nvs_erase_key(handle_, kKeyGame);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) return false;
    return nvs_commit(handle_) == ESP_OK;
}

} // namespace yarc
