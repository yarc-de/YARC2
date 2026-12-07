/**
 * @file    adventure_store.cpp
 * @brief   Aktives Abenteuer auf LittleFS, siehe adventure_store.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "adventure_store.hpp"

#include <cstdio>
#include <unistd.h>

#include "adventure_codec.hpp"
#include "esp_log.h"

namespace yarc {

namespace {
constexpr const char *TAG = "adv";
constexpr const char *kFile = "/data/adv.cbor";
constexpr const char *kTemp = "/data/adv.tmp";
} // namespace

std::string AdventureStore::read()
{
    std::string data;
    FILE *f = std::fopen(kFile, "rb");
    if (!f) return data;
    char buf[512];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0 && data.size() <= AdventureCodec::kMaxBytes) data.append(buf, n);
    std::fclose(f);
    return data;
}

bool AdventureStore::load(Adventure &out)
{
    const std::string data = read();
    if (data.empty()) {
        ESP_LOGI(TAG, "Kein Abenteuer gespeichert");
        return false;
    }
    std::string err;
    if (!AdventureCodec::decode(data, out, err)) {
        ESP_LOGE(TAG, "Gespeichertes Abenteuer unbrauchbar (%s)", err.c_str());
        out.clear();
        return false;
    }
    ESP_LOGI(TAG, "Abenteuer „%s“ mit %d Wegpunkten geladen (%u Byte)", out.title.c_str(), out.count,
             static_cast<unsigned>(data.size()));
    return true;
}

bool AdventureStore::save(const std::string &cbor)
{
    FILE *f = std::fopen(kTemp, "wb");
    if (!f) {
        ESP_LOGE(TAG, "%s nicht beschreibbar", kTemp);
        return false;
    }
    bool ok = std::fwrite(cbor.data(), 1, cbor.size(), f) == cbor.size();
    ok = std::fflush(f) == 0 && ok;
    ok = fsync(fileno(f)) == 0 && ok;
    ok = std::fclose(f) == 0 && ok;
    // Erst wenn die neue Datei vollständig ist, ersetzt sie die alte.
    if (ok) {
        std::remove(kFile);
        ok = std::rename(kTemp, kFile) == 0;
    }
    if (!ok) ESP_LOGE(TAG, "Abenteuer speichern fehlgeschlagen");
    return ok;
}

void AdventureStore::remove()
{
    std::remove(kFile);
    std::remove(kTemp);
}

} // namespace yarc
