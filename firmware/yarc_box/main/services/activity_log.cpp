/**
 * @file    activity_log.cpp
 * @brief   Protokoll auf LittleFS, siehe activity_log.hpp.
 * @layer   services
 * @license PolyForm-Noncommercial-1.0.0, © 2026 yarc.de
 */
#include "activity_log.hpp"

#include <cstdio>
#include <unistd.h>

#include "esp_littlefs.h"
#include "esp_log.h"

namespace yarc {

namespace {
constexpr const char *TAG = "log";
constexpr const char *kFile = "/data/log.bin";
constexpr uint32_t kMagic = 0x474F4C59; // „YLOG“
constexpr uint16_t kVersion = 1;

/** Kopf der Datei, 16 Byte. */
struct Header {
    uint32_t magic;
    uint16_t version;
    uint16_t head;
    uint16_t count;
    uint8_t reserved[6];
};
static_assert(sizeof(Header) == 16, "Kopf muss 16 Byte haben");

/** Dateiposition eines Platzes. */
long offsetOf(int slot) { return static_cast<long>(sizeof(Header) + slot * sizeof(LogEntry)); }

/** Datei schließen und vorher auf den Flash bringen. */
bool closeSynced(FILE *f)
{
    bool ok = std::fflush(f) == 0;
    ok = fsync(fileno(f)) == 0 && ok;
    return std::fclose(f) == 0 && ok;
}
} // namespace

bool ActivityLog::init()
{
    esp_vfs_littlefs_conf_t conf{};
    conf.base_path = kBasePath;
    conf.partition_label = "storage";
    conf.format_if_mount_failed = true; // leere oder kaputte Partition: neu anlegen
    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LittleFS nicht eingehängt: %s", esp_err_to_name(err));
        return false;
    }
    ok_ = true;

    Header h{};
    FILE *f = std::fopen(kFile, "rb");
    if (f && std::fread(&h, sizeof h, 1, f) == 1 && h.magic == kMagic && h.version == kVersion) {
        ring_.restore(h.head, h.count);
    } else {
        ring_.clear(); // fehlt oder fremdes Format: neu anlegen
        if (!clear()) ok_ = false;
    }
    if (f) std::fclose(f);
    ESP_LOGI(TAG, "Protokoll: %d Einträge", ring_.count());
    return ok_;
}

bool ActivityLog::writeHeader()
{
    FILE *f = std::fopen(kFile, "r+b");
    if (!f) return false;
    Header h{};
    h.magic = kMagic;
    h.version = kVersion;
    h.head = static_cast<uint16_t>(ring_.head());
    h.count = static_cast<uint16_t>(ring_.count());
    const bool ok = std::fwrite(&h, sizeof h, 1, f) == 1;
    return closeSynced(f) && ok;
}

bool ActivityLog::append(const LogEntry &e)
{
    if (!ok_) return false;
    const int slot = ring_.push();
    FILE *f = std::fopen(kFile, "r+b");
    if (!f) return false;
    bool ok = std::fseek(f, offsetOf(slot), SEEK_SET) == 0 && std::fwrite(&e, sizeof e, 1, f) == 1;
    ok = closeSynced(f) && ok;
    // Kopf erst nach dem Eintrag: Ein Abbruch dazwischen verliert nur diesen Eintrag.
    return writeHeader() && ok;
}

bool ActivityLog::read(int index, LogEntry &out) const
{
    const int slot = ring_.slotOf(index);
    if (!ok_ || slot < 0) return false;
    FILE *f = std::fopen(kFile, "rb");
    if (!f) return false;
    const bool ok = std::fseek(f, offsetOf(slot), SEEK_SET) == 0 && std::fread(&out, sizeof out, 1, f) == 1;
    std::fclose(f);
    return ok;
}

bool ActivityLog::clear()
{
    if (!ok_) return false;
    ring_.clear();
    // Datei in voller Größe anlegen, damit spätere Schreibzugriffe nur überschreiben.
    FILE *f = std::fopen(kFile, "wb");
    if (!f) return false;
    Header h{};
    h.magic = kMagic;
    h.version = kVersion;
    bool ok = std::fwrite(&h, sizeof h, 1, f) == 1;
    const LogEntry empty{};
    for (int i = 0; i < LogRing::kCapacity && ok; i++) ok = std::fwrite(&empty, sizeof empty, 1, f) == 1;
    return closeSynced(f) && ok;
}

} // namespace yarc
