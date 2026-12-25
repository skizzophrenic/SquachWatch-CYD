// The shelf: see art_shelf.h.
#include "art_shelf.h"
#include <stdlib.h>
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
#include <Arduino.h>
#include <esp_partition.h>
#include <esp_idf_version.h>
#include <Preferences.h>
#endif

namespace Shelf {

#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
const uint8_t* g_base = nullptr;

namespace {
uint32_t rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
bool headerOk(const char* magic, uint32_t hash, uint32_t size, const uint8_t* h) {
    return !memcmp(h, magic, 8) && rd32(h + 8) == hash && rd32(h + 12) == size;
}
}  // namespace

const uint8_t* findInUpdater(const char* magic, uint32_t hash, uint32_t size, const char* key) {
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "updater");
    if (!part) { Serial.println("[upd] art: no updater partition"); return nullptr; }
    uint32_t at = UINT32_MAX;
    Preferences pr;
    pr.begin("sqwart", true); const uint32_t cached = pr.getUInt(key, UINT32_MAX); pr.end();
    uint8_t h[16];
    if (cached != UINT32_MAX && cached + size <= part->size &&
        esp_partition_read(part, cached, h, sizeof h) == ESP_OK && headerOk(magic, hash, size, h)) at = cached;
    if (at == UINT32_MAX) {
        const uint32_t t0 = millis();
        uint8_t* buf = (uint8_t*)malloc(4096);
        if (!buf) return nullptr;
        for (uint32_t off = 0; off + 4096 <= part->size && at == UINT32_MAX; off += 4096) {
            if (esp_partition_read(part, off, buf, 4096) != ESP_OK) break;
            for (uint32_t k = 0; k < 4096; k += 16)
                if (buf[k] == (uint8_t)magic[0] && headerOk(magic, hash, size, buf + k)) { at = off + k; break; }
        }
        free(buf);
        Serial.printf("[upd] %s: %s the updater's copy (%u ms)\n", magic, at == UINT32_MAX ? "did not find" : "found", (unsigned)(millis() - t0));
        if (at == UINT32_MAX) return nullptr;
        pr.begin("sqwart", false); pr.putUInt(key, at); pr.end();
    }
    const uint32_t base = at & ~0xFFFFu;
    const void* ptr = nullptr;
#if ESP_IDF_VERSION_MAJOR >= 5
    esp_partition_mmap_handle_t mh;
#define MAP_DATA ESP_PARTITION_MMAP_DATA
#define UNMAP esp_partition_munmap
#else
    spi_flash_mmap_handle_t mh;
#define MAP_DATA SPI_FLASH_MMAP_DATA
#define UNMAP spi_flash_munmap
#endif
    if (esp_partition_mmap(part, base, at - base + size, MAP_DATA, &ptr, &mh) != ESP_OK) {
        Serial.printf("[upd] %s: could not map the updater's copy\n", magic); return nullptr;
    }
    const uint8_t* b = (const uint8_t*)ptr + (at - base);
    uint32_t x = 0x811C9DC5;
    for (uint32_t i = 16; i < size; i++) x = (x ^ b[i]) * 0x01000193u;
    if (x != hash) {
        UNMAP(mh);
        pr.begin("sqwart", false); pr.remove(key); pr.end();
        Serial.printf("[upd] %s: the updater's copy does not match\n", magic);
        return nullptr;
    }
    return b;   // mapped for good: two flash pages, no RAM
}

// The writer is the WiFi task, the reader the loop.
static volatile bool s_writing = false;
static volatile uint8_t s_gen = 0;
static uint8_t s_seen = 0;
bool ready() {
    if (s_writing) return false;
    static bool looked = false;
    static uint32_t at = 0;
    if (g_base) return true;
    // Not there: a new updater can only arrive through forget(), and the
    // search reads the whole slot, so not again for a while.
    if (looked && s_gen == s_seen && millis() - at < 60000) return false;
    looked = true; s_seen = s_gen; at = millis();
    g_base = findInUpdater("SQWSHELF", HASH, SIZE, "shelf");
    return g_base != nullptr;
}
// The mapping itself stays: a word being drawn this instant ends safely.
void forget(bool writing) { s_writing = writing; g_base = nullptr; s_gen++; }
#else
#include "art_shelf_data.h"
#if defined(ARDUINO_ARCH_ESP32)
const uint8_t* const g_base = SHELF;
bool ready() { return true; }
#else
const uint8_t* g_base = SHELF;
bool ready() { if (getenv("SQUACHSIM_NOSHELF")) g_base = nullptr; return g_base != nullptr; }
#endif
void forget(bool) {}
#endif

}  // namespace Shelf
