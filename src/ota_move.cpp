// The WiFi move onto the updater layout. See include/ota_move.h.
#include "ota_move.h"
#include "serial_flush.h"

#if SQW_MOVE
#include <Preferences.h>
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
#include <esp_heap_caps.h>
#include <esp_flash.h>
#include "mbedtls/sha256.h"
#include "mbedtls_compat.h"
#include "move_tables.h"

#ifndef SQW_ENV
#define SQW_ENV "unknown"
#endif

using OtaCore::Fail;

namespace OtaMove {
namespace {

const uint32_t TABLE_AT = 0x8000, TABLE_LEN = 0xC00;   // 3 KB, in a 4 KB sector

volatile Phase s_phase = Phase::IDLE;
bool     s_mapA   = false;        // running from app1: the updater goes first
const esp_partition_t* s_old = nullptr;   // the two-slot partition the updater lands in
uint32_t s_off    = 0;            // ...at this offset inside it
uint32_t s_at     = 0;            // absolute flash address of the updater
uint32_t s_size   = 0, s_written = 0;
uint8_t  s_sig[80];
uint8_t  s_sigLen = 0;
bool     s_ready  = false;        // finish() passed
mbedtls_sha256_context s_sha;
bool     s_shaOpen = false;

// Which half SquachWatch runs from decides the map. Anything else (an
// updater layout, a board with a table of its own) cannot move.
bool plan() {
    const esp_partition_t* run  = esp_ota_get_running_partition();
    const esp_partition_t* app0 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    const esp_partition_t* app1 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
    if (!run || !app0 || !app1) return false;
    // Only the classic map: app0 0x10000 and app1 0x1F0000, 1.875 MB each.
    if (app0->address != 0x10000 || app1->address != 0x1F0000 || app0->size != 0x1E0000 || app1->size != 0x1E0000) return false;
    if (run == app1) { s_mapA = true;  s_old = app0; s_at = MoveTables::UPDATER_AT_A; }
    else if (run == app0) { s_mapA = false; s_old = app1; s_at = MoveTables::UPDATER_AT_B; }
    else return false;
    s_off = s_at - s_old->address;
    return s_off + MoveTables::UPDATER_SIZE <= s_old->size;
}

// The dangerous part. The framework's own flash driver does the erase and the
// write (it parks the other core, suspends the cache and knows this chip),
// with one thing changed for the two calls: its guard that refuses anything
// below the first app, which is there to stop exactly this. Swapped in and
// out around the calls; every other hook stays the driver's own.
//
// (The first try used the chip's ROM routines with the cache off by hand.
// Those wait on the flash's busy bit in a way the newer driver no longer
// sets up, spun past the interrupt watchdog and reset the board, before the
// erase began: the old map was untouched both times. Measured on an ILI
// board, 2026-12-14.)
int writeMap(const uint8_t* tbl) {
    esp_flash_t* ch = esp_flash_default_chip;
    if (!ch || !ch->os_func) return 99;
    static esp_flash_os_functions_t open;
    open = *ch->os_func;
    open.region_protected = nullptr;
    const esp_flash_os_functions_t* keep = ch->os_func;
    ch->os_func = &open;
    int rc = esp_flash_erase_region(ch, TABLE_AT, 4096);
    if (rc == ESP_OK) {
        for (int i = 0; i < 3; i++) {
            rc = esp_flash_write(ch, tbl, TABLE_AT, TABLE_LEN);
            if (rc == ESP_OK) break;
        }
    } else {
        rc = 100 + (rc & 0xFF);   // the erase failed: the old map may still be there
    }
    ch->os_func = keep;
    return rc;
}

}  // namespace

bool can() {
    static int8_t ok = -1;
    if (ok < 0) ok = (!OtaCore::updaterLayout() && plan()) ? 1 : 0;
    return ok == 1;
}
const char* target() { return SQW_MOVE_TO; }
Phase phase() { return s_phase; }
bool downloadsAfter() { return can() && s_mapA; }

Fail begin(uint32_t size, const uint8_t* sig, uint8_t sigLen) {
    abort();
    if (!can()) return Fail::WRITE_ERROR;
    if (size < 1024 || size > MoveTables::UPDATER_SIZE) return Fail::TOO_BIG;
    if (!sig || !sigLen || sigLen > sizeof s_sig) return Fail::BAD_SIGNATURE;
    s_phase = Phase::DOWNLOADING;
    // The whole room first, 64 KB at a time with a breath between blocks
    // (no watchdog sees a long hold), then plain writes.
    const uint32_t BLK = 64 * 1024, room = (size + BLK - 1) / BLK * BLK;
    for (uint32_t a = 0; a < room; a += BLK) {
        if (esp_partition_erase_range(s_old, s_off + a, BLK) != ESP_OK) { s_phase = Phase::IDLE; return Fail::WRITE_ERROR; }
        vTaskDelay(1);
    }
    memcpy(s_sig, sig, sigLen);
    s_sigLen = sigLen;
    s_size = size;
    s_written = 0;
    mbedtls_sha256_init(&s_sha);
    sqw_sha256_starts(&s_sha, 0);
    s_shaOpen = true;
    // Signed for "<env>:updater", never mistakable for a SquachWatch image.
    static const char PREFIX[] = "SQWOTA1\n";
    sqw_sha256_update(&s_sha, (const uint8_t*)PREFIX, sizeof PREFIX - 1);
    sqw_sha256_update(&s_sha, (const uint8_t*)SQW_MOVE_TO, strlen(SQW_MOVE_TO));
    sqw_sha256_update(&s_sha, (const uint8_t*)":updater\n", 9);
    Serial.printf("[move] the updater, %lu bytes, into %s +0x%lx (0x%lx), map %c\n", (unsigned long)size,
                  s_old->label, (unsigned long)s_off, (unsigned long)s_at, s_mapA ? 'A' : 'B');
    return Fail::NONE;
}

bool write(const uint8_t* data, size_t len) {
    if (s_phase != Phase::DOWNLOADING || s_written + len > s_size) return false;
    if (s_written == 0 && len && data[0] != 0xE9) return false;   // not an ESP32 image
    if (esp_partition_write(s_old, s_off + s_written, data, len) != ESP_OK) return false;
    sqw_sha256_update(&s_sha, data, len);
    s_written += len;
    return true;
}

Fail finish() {
    if (s_phase != Phase::DOWNLOADING || s_written != s_size) { abort(); return Fail::DAMAGED; }
    s_phase = Phase::CHECKING;
    uint8_t hash[32];
    sqw_sha256_finish(&s_sha, hash);
    mbedtls_sha256_free(&s_sha);
    s_shaOpen = false;
#if defined(SQW_BENCH_UNSIGNED)
#warning "SQW_BENCH_UNSIGNED: the WiFi move skips the updater's signature. Bench builds only."
    Serial.println("[move] BENCH BUILD: signature not checked");
#else
    const int rc = OtaCore::checkSig(hash, s_sig, s_sigLen);
    if (rc != 0) {
        Serial.printf("[move] the updater's signature failed (-0x%04x)\n", (unsigned)-rc);
        abort();
        return Fail::BAD_SIGNATURE;
    }
#endif
    // The image itself: its segments and its own checksum and hash.
    esp_partition_pos_t pos = { s_at, MoveTables::UPDATER_SIZE };
    esp_image_metadata_t md = {};
    if (esp_image_verify(ESP_IMAGE_VERIFY, &pos, &md) != ESP_OK || md.image_len > MoveTables::UPDATER_SIZE) {
        Serial.println("[move] the updater image does not verify");
        abort();
        return Fail::DAMAGED;
    }
    Serial.printf("[move] the updater checks out (%lu bytes)\n", (unsigned long)md.image_len);
    s_ready = true;
    return Fail::NONE;
}

void abort() {
    if (s_shaOpen) { mbedtls_sha256_free(&s_sha); s_shaOpen = false; }
    s_ready = false;
    s_written = 0;
    if (s_phase != Phase::DONE) s_phase = Phase::IDLE;
}

Fail commit(const char* ssid, const char* pass, const char* version) {
    if (!s_ready) return Fail::DAMAGED;
    // The new map, in internal RAM and 4-byte aligned for the ROM writer.
    uint32_t* tbl = (uint32_t*)heap_caps_malloc(TABLE_LEN, MALLOC_CAP_INTERNAL | MALLOC_CAP_32BIT);
    if (!tbl) return Fail::LOW_MEMORY;
    memset(tbl, 0xFF, TABLE_LEN);
    if (s_mapA) memcpy(tbl, MoveTables::A, sizeof MoveTables::A);
    else        memcpy(tbl, MoveTables::B, sizeof MoveTables::B);

    // Map A: the updater must find its orders the first time it runs.
    if (s_mapA && !OtaCore::writeUpdaterRequest(ssid, pass, version)) { free(tbl); return Fail::WRITE_ERROR; }
    // Map B: SquachWatch stays in app0, but under the new map a blank boot
    // record means "start the factory program", the updater. A board that
    // has only ever been installed over USB has a blank one. So point it at
    // app0 now, while the old map is still the one in place: app0 is ota_0
    // in both maps, and a power cut here leaves a board that boots app0
    // under either.
    if (!s_mapA) {
        const esp_partition_t* run = esp_ota_get_running_partition();
        if (!run || esp_ota_set_boot_partition(run) != ESP_OK) { free(tbl); return Fail::WRITE_ERROR; }
    }

    s_phase = Phase::MAP;
    delay(400);   // the DO NOT UNPLUG screen is up before anything happens
    Serial.println("[move] rewriting the storage map");
    serialFlush();
    const uint32_t t0 = micros();
    const int rc = writeMap((const uint8_t*)tbl);
    const uint32_t us = micros() - t0;

    // Read it back: the bytes as written, every one.
    uint8_t* back = (uint8_t*)malloc(TABLE_LEN);
    const bool same = back && esp_flash_read(nullptr, back, TABLE_AT, TABLE_LEN) == ESP_OK && memcmp(back, tbl, TABLE_LEN) == 0;
    free(back);
    free(tbl);
    Serial.printf("[move] map written in %lu us: rc %d, read back %s\n", (unsigned long)us, rc, same ? "identical" : "DIFFERENT");
    if (rc != 0 || !same) {
        // rc >= 100: the erase itself failed and the old map is probably
        // intact. Otherwise there is nothing this program can safely do:
        // say so, and leave the screen up for a USB install.
        s_phase = Phase::IDLE;
        return Fail::WRITE_ERROR;
    }
    if (s_mapA) {
        // Blank otadata: the bootloader then starts the factory app, the updater.
        const esp_partition_t* od = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, nullptr);
        if (od) esp_partition_erase_range(od, 0, od->size);
    }
    s_phase = Phase::DONE;
    Serial.printf("[move] done: %s\n", s_mapA ? "restarting into the updater" : "restarting on the new layout");
    OtaCore::restartSoon(2500);
    return Fail::NONE;
}

}  // namespace OtaMove
#endif  // SQW_MOVE
