// SquachWatch-CYD — the LoRa address book in flash. See include/lora_book.h.
#include "lora_book.h"
#if SQW_LORA_BOOK
#include <Arduino.h>
#include <string.h>
#include <stddef.h>
#include <esp_flash.h>
#include <esp_partition.h>

namespace Lora {
namespace Book {

namespace {

const uint32_t BASE    = 0x840000;   // after the coredump; the chats start at 0x880000
const uint32_t SLOT    = 0x2000;     // 8 kB: the header and ~5.7 kB of lists
const uint8_t  SLOTS   = 16;
const uint32_t HEAD    = 64;
const uint32_t MAGIC   = 0x4B4F4F42u;   // "BOOK"
const uint16_t VERSION = 1;

struct Head {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t seq;
    uint32_t len;
    uint32_t crc;
    uint32_t headCrc;
};

int8_t   s_ok = -1;
uint32_t s_seq = 0;
int8_t   s_last = -1;

uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

uint32_t slotAddr(uint8_t s) { return BASE + (uint32_t)s * SLOT; }

// Through a stack buffer: the caller's data may be in PSRAM, which goes
// through the same cache a flash operation switches off.
bool readTo(uint32_t addr, uint8_t* out, size_t n) {
    uint8_t b[256];
    while (n) {
        const size_t k = n < sizeof b ? n : sizeof b;
        if (esp_flash_read(esp_flash_default_chip, b, addr, k) != ESP_OK) return false;
        memcpy(out, b, k);
        out += k; addr += k; n -= k;
    }
    return true;
}
bool writeFrom(uint32_t addr, const uint8_t* in, size_t n) {
    uint8_t b[256];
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
    uint8_t b[256];
    for (uint32_t off = 0; off < SLOT; off += sizeof b) {
        if (esp_flash_read(esp_flash_default_chip, b, slotAddr(s) + off, sizeof b) != ESP_OK) return false;
        for (uint8_t v : b) if (v != 0xFF) return false;
    }
    return true;
}

// The black box's rule: ours only while the chip reaches past it and no
// partition claims any of it.
bool regionFree() {
    const uint32_t end = BASE + SLOTS * SLOT;
    uint32_t chip = 0;
    if (esp_flash_get_size(esp_flash_default_chip, &chip) != ESP_OK || chip < end) {
        Serial.printf("[book] kept in NVS: the flash ends at 0x%06lx\n", (unsigned long)chip);
        return false;
    }
    bool clear = true;
    esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
    for (; it; it = esp_partition_next(it)) {
        const esp_partition_t* p = esp_partition_get(it);
        if (p->flash_chip != esp_flash_default_chip) continue;
        if (p->address < end && p->address + p->size > BASE) {
            Serial.printf("[book] kept in NVS: partition %s covers 0x%06lx\n", p->label, (unsigned long)p->address);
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

size_t capacity() { return SLOT - HEAD; }

size_t restore(uint8_t* buf, size_t cap) {
    if (!available() || !buf) return 0;
    Head hs[SLOTS];
    bool good[SLOTS];
    for (uint8_t s = 0; s < SLOTS; s++) good[s] = headOf(s, hs[s]);
    // Newest first; one whose data fails its checksum gives way to the one before.
    for (uint8_t tries = 0; tries < SLOTS; tries++) {
        int8_t best = -1;
        for (uint8_t s = 0; s < SLOTS; s++)
            if (good[s] && (best < 0 || hs[s].seq > hs[best].seq)) best = (int8_t)s;
        if (best < 0) return 0;
        const Head& h = hs[best];
        if (h.len <= cap && readTo(slotAddr(best) + HEAD, buf, h.len) && crc32(buf, h.len) == h.crc) return h.len;
        Serial.printf("[book] slot %d failed its checksum; trying the one before\n", best);
        good[best] = false;
    }
    return 0;
}

bool save(const uint8_t* data, size_t len) {
    if (!available() || !data || !len || len > SLOT - HEAD) return false;
    const uint8_t s = (uint8_t)((s_last + 1) % SLOTS);
    const uint32_t a = slotAddr(s);
    if (esp_flash_erase_region(esp_flash_default_chip, a, SLOT) != ESP_OK) return false;
    if (!writeFrom(a + HEAD, data, len)) return false;
    Head h;
    memset(&h, 0, sizeof h);
    h.magic = MAGIC; h.version = VERSION; h.size = sizeof(Head);
    h.seq = s_seq + 1; h.len = (uint32_t)len; h.crc = crc32(data, len);
    h.headCrc = crc32((const uint8_t*)&h, offsetof(Head, headCrc));
    if (esp_flash_write(esp_flash_default_chip, &h, a, sizeof h) != ESP_OK) return false;
    // Read the header back: a write that did not take is not a save.
    Head back;
    if (!headOf(s, back) || back.seq != h.seq) return false;
    s_seq = h.seq; s_last = (int8_t)s;
    return true;
}

void wipe() {
    if (!available()) return;
    for (uint8_t s = 0; s < SLOTS; s++)
        if (!blank(s)) esp_flash_erase_region(esp_flash_default_chip, slotAddr(s), SLOT);
    s_seq = 0; s_last = -1;
    Serial.println("[book] LoRa address book erased");
}

}  // namespace Book
}  // namespace Lora
#endif
