// SquachWatch-CYD — the LoRa chats in flash. See include/lora_chat_store.h.
#include "lora_chat_store.h"
#if SQW_CHAT_SAVE
#include <Arduino.h>
#include <string.h>
#include <stddef.h>
#include <esp_flash.h>
#include <esp_partition.h>

namespace Lora {
namespace ChatStore {

namespace {

const uint32_t BASE    = 0x880000;   // after the coredump (ends 0x840000) and a 256 kB gap
const uint32_t SLOT    = 0x14000;    // 80 kB: the header's 64 bytes and 256 messages
const uint8_t  SLOTS   = 4;
const uint32_t SECTOR  = 4096;
const uint32_t HEAD    = 64;         // room for the header at the front of a slot
const uint32_t MAGIC   = 0x54414843u;   // "CHAT"
const uint16_t VERSION = 1;

struct Head {
    uint32_t magic;
    uint16_t version;
    uint16_t size;       // sizeof(Head), so a grown header is a different format
    uint32_t seq;        // one higher every save; the highest good one wins
    uint32_t len;        // bytes of data after HEAD
    uint32_t crc;        // of the data
    uint32_t headCrc;    // of every field above
};

int8_t         s_ok = -1;            // -1: not checked yet
uint32_t       s_seq = 0;            // the highest written
int8_t         s_last = -1;          // and its slot
// The save that is running.
const uint8_t* s_data = nullptr;
size_t         s_len = 0;
uint32_t       s_crc = 0;
uint8_t        s_slot = 0;
uint16_t       s_step = 0, s_steps = 0;

uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

uint32_t slotAddr(uint8_t s) { return BASE + (uint32_t)s * SLOT; }

// Through a small buffer on the stack: the data lives in PSRAM, which is
// reached through the same cache a flash operation switches off.
bool readTo(uint32_t addr, uint8_t* out, size_t n) {
    uint8_t b[512];
    while (n) {
        const size_t k = n < sizeof b ? n : sizeof b;
        if (esp_flash_read(esp_flash_default_chip, b, addr, k) != ESP_OK) return false;
        memcpy(out, b, k);
        out += k; addr += k; n -= k;
    }
    return true;
}
bool writeFrom(uint32_t addr, const uint8_t* in, size_t n) {
    uint8_t b[512];
    while (n) {
        const size_t k = n < sizeof b ? n : sizeof b;
        memcpy(b, in, k);
        if (esp_flash_write(esp_flash_default_chip, b, addr, k) != ESP_OK) return false;
        in += k; addr += k; n -= k;
    }
    return true;
}

bool headOf(uint8_t s, Head& h) {
    if (esp_flash_read(esp_flash_default_chip, &h, slotAddr(s), sizeof h) != ESP_OK) return false;
    return h.magic == MAGIC && h.version == VERSION && h.size == sizeof(Head) && h.len &&
           h.len <= SLOT - HEAD && h.headCrc == crc32((const uint8_t*)&h, offsetof(Head, headCrc));
}

bool blank(uint8_t s) {
    uint8_t b[512];
    for (uint32_t off = 0; off < SLOT; off += sizeof b) {
        if (esp_flash_read(esp_flash_default_chip, b, slotAddr(s) + off, sizeof b) != ESP_OK) return false;
        for (uint8_t v : b) if (v != 0xFF) return false;
    }
    return true;
}

// Ours only while the chip reaches past it and no partition claims any of
// it -- the black box's rule (blackbox.cpp). A table that one day grows into
// this space turns saving off instead of writing over it.
bool regionFree() {
    const uint32_t end = BASE + SLOTS * SLOT;
    uint32_t chip = 0;
    if (esp_flash_get_size(esp_flash_default_chip, &chip) != ESP_OK || chip < end) {
        Serial.printf("[chats] not saved: the flash ends at 0x%06lx\n", (unsigned long)chip);
        return false;
    }
    bool clear = true;
    esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
    for (; it; it = esp_partition_next(it)) {
        const esp_partition_t* p = esp_partition_get(it);
        if (p->flash_chip != esp_flash_default_chip) continue;
        if (p->address < end && p->address + p->size > BASE) {
            Serial.printf("[chats] not saved: partition %s covers 0x%06lx\n", p->label, (unsigned long)p->address);
            clear = false;
        }
    }
    esp_partition_iterator_release(it);
    return clear;
}

}  // namespace

bool available() {
    if (s_ok < 0) {
        s_ok = regionFree() ? 1 : 0;
        if (s_ok) {
            Head h;
            for (uint8_t s = 0; s < SLOTS; s++)
                if (headOf(s, h) && (s_last < 0 || h.seq > s_seq)) { s_seq = h.seq; s_last = (int8_t)s; }
        }
    }
    return s_ok == 1;
}

size_t restore(uint8_t* buf, size_t cap) {
    if (!available() || !buf) return 0;
    Head hs[SLOTS];
    bool good[SLOTS];
    for (uint8_t s = 0; s < SLOTS; s++) good[s] = headOf(s, hs[s]);
    // Newest first; a copy whose data fails its checksum gives way to the
    // one before it.
    for (uint8_t tries = 0; tries < SLOTS; tries++) {
        int8_t best = -1;
        for (uint8_t s = 0; s < SLOTS; s++)
            if (good[s] && (best < 0 || hs[s].seq > hs[best].seq)) best = (int8_t)s;
        if (best < 0) break;
        good[best] = false;
        const Head& h = hs[best];
        if (h.len > cap) continue;
        if (!readTo(slotAddr(best) + HEAD, buf, h.len)) continue;
        if (crc32(buf, h.len) != h.crc) {
            Serial.printf("[chats] slot %u (save %lu) fails its checksum\n", (unsigned)best, (unsigned long)h.seq);
            continue;
        }
        Serial.printf("[chats] read save %lu from slot %u: %lu bytes\n", (unsigned long)h.seq, (unsigned)best,
                      (unsigned long)h.len);
        return h.len;
    }
    return 0;
}

bool begin(const uint8_t* data, size_t len) {
    if (!available() || s_data || !data || !len || len > SLOT - HEAD) return false;
    s_data = data;
    s_len = len;
    s_crc = crc32(data, len);
    // Never the slot holding the newest good copy: until this one has its
    // header, that one is what a restart reads.
    s_slot = (uint8_t)((s_last + 1) % SLOTS);
    s_step = 0;
    s_steps = (uint16_t)((HEAD + len + SECTOR - 1) / SECTOR);
    return true;
}

bool busy() { return s_data != nullptr; }

void abort() { s_data = nullptr; }

bool step() {
    if (!s_data) return false;
    const uint32_t base = slotAddr(s_slot);
    if (s_step < s_steps) {
        // Sector 0 holds the header, so the first erase is also what takes
        // this slot's old copy out of the running.
        const uint32_t sec = (uint32_t)s_step * SECTOR;
        bool ok = esp_flash_erase_region(esp_flash_default_chip, base + sec, SECTOR) == ESP_OK;
        const uint32_t lo = sec < HEAD ? HEAD : sec;
        uint32_t hi = sec + SECTOR;
        if (hi > HEAD + s_len) hi = HEAD + (uint32_t)s_len;
        if (ok && hi > lo) ok = writeFrom(base + lo, s_data + (lo - HEAD), hi - lo);
        if (!ok) {
            Serial.printf("[chats] flash error in slot %u, save dropped\n", (unsigned)s_slot);
            s_data = nullptr;
            return false;
        }
        s_step++;
        return false;
    }
    Head h;
    memset(&h, 0, sizeof h);
    h.magic = MAGIC;
    h.version = VERSION;
    h.size = sizeof(Head);
    h.seq = s_seq + 1;
    h.len = (uint32_t)s_len;
    h.crc = s_crc;
    h.headCrc = crc32((const uint8_t*)&h, offsetof(Head, headCrc));
    const bool ok = esp_flash_write(esp_flash_default_chip, &h, base, sizeof h) == ESP_OK;
    s_data = nullptr;
    if (!ok) {
        Serial.printf("[chats] flash error writing slot %u's header, save dropped\n", (unsigned)s_slot);
        return false;
    }
    s_seq = h.seq;
    s_last = (int8_t)s_slot;
    return true;
}

void wipe() {
    s_data = nullptr;
    if (!available()) return;
    uint8_t n = 0;
    for (uint8_t s = 0; s < SLOTS; s++) {
        if (blank(s)) continue;
        esp_flash_erase_region(esp_flash_default_chip, slotAddr(s), SLOT);
        n++;
    }
    s_seq = 0;
    s_last = -1;
    Serial.printf("[chats] saved chats erased (%u slot%s)\n", (unsigned)n, n == 1 ? "" : "s");
}

}
}
#endif
