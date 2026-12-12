// Art packs in the board's own flash -- see include/pack_shelf.h.
#include "pack_shelf.h"

#if SQW_PACK_SHELF

#include <Arduino.h>
#include <ctype.h>
#include <esp_flash.h>
#include <esp_partition.h>
#include <string.h>

namespace PackShelf {
namespace {

// MARAUDER_V8 builds also define NM_CYD_C5, so it is asked first.
#if defined(MARAUDER_V8) || defined(ZLX_ESP32_2)   // the ZLX is an NM_CYD_C5 build on the 8 MB table
const uint32_t BASE  = 0x730000;   // after the black box (0x710000, 128 KB), up to the coredump at 0x7F0000
const uint32_t SLOT  = 0xC0000;
const uint8_t  SLOTS = 1;
#elif defined(NM_CYD_C5)
const uint32_t BASE  = 0xC40000;   // after the black box (0xC20000, 128 KB); 0xF40000 on stays free
const uint32_t SLOT  = 0x100000;
const uint8_t  SLOTS = 3;
#else
const uint32_t BASE  = 0x900000;   // after the black box (0x810000) and the T-Deck's chats (0x880000-0x8D0000)
const uint32_t SLOT  = 0x100000;
const uint8_t  SLOTS = 3;          // 0xC00000 to the end is left for a wardrive log
#endif
const uint32_t SECTOR = 4096;
const uint32_t DATA   = SECTOR;        // the label has the slot's first sector to itself
const uint32_t MAGIC  = 0x48535153u;   // "SQSH"

struct Label {
    uint32_t magic;
    uint32_t seq;        // higher is newer
    char     name[12];   // NAME without .PAK, 0-terminated
    uint32_t size;
    uint32_t crc;        // CRC-32 of the whole file
    uint32_t check;      // a label written half-way does not add up
};

uint32_t sum(const Label& l) { return ~(l.magic ^ l.seq ^ l.size ^ l.crc); }

uint32_t crc32(uint32_t c, const uint8_t* p, size_t n) {
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

uint32_t at(int slot) { return BASE + (uint32_t)slot * SLOT; }

bool flashRead(uint32_t a, void* out, uint32_t n)       { return esp_flash_read(esp_flash_default_chip, out, a, n) == ESP_OK; }
bool flashWrite(uint32_t a, const void* in, uint32_t n) { return esp_flash_write(esp_flash_default_chip, in, a, n) == ESP_OK; }
bool flashErase(uint32_t a, uint32_t n)                 { return esp_flash_erase_region(esp_flash_default_chip, a, n) == ESP_OK; }

bool label(int slot, Label& l) {
    if (!flashRead(at(slot), &l, sizeof l)) return false;
    if (l.magic != MAGIC || l.check != sum(l)) return false;
    if (!l.size || l.size > SLOT - DATA) return false;
    if (memchr(l.name, 0, sizeof l.name) == nullptr || !l.name[0]) return false;
    return true;
}

int8_t   s_ok = -1;
int      s_w = -1;          // the slot being written, -1 for none
char     s_wName[12];
uint32_t s_wLen = 0, s_wErased = 0, s_wCrc = 0;

}  // namespace

bool ok() {
    if (s_ok >= 0) return s_ok;
    uint32_t chip = 0;
    bool clear = esp_flash_get_size(esp_flash_default_chip, &chip) == ESP_OK && chip >= BASE + SLOTS * SLOT;
    if (clear) {
        esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
        for (; it; it = esp_partition_next(it)) {
            const esp_partition_t* p = esp_partition_get(it);
            if (p->flash_chip == esp_flash_default_chip && p->address < BASE + SLOTS * SLOT && p->address + p->size > BASE) {
                Serial.printf("[pack] no pack space in flash: partition %s covers 0x%06lx\n", p->label, (unsigned long)p->address);
                clear = false;
            }
        }
        esp_partition_iterator_release(it);
    } else {
        Serial.printf("[pack] no pack space in flash: the chip is %lu bytes\n", (unsigned long)chip);
    }
    s_ok = clear ? 1 : 0;
    return clear;
}

uint32_t maxSize() { return SLOT - DATA; }

uint32_t find(const char* name, int& slot) {
    slot = -1;
    if (!ok()) return 0;
    uint32_t best = 0, size = 0;
    for (int i = 0; i < SLOTS; i++) {
        Label l;
        if (!label(i, l) || strcmp(l.name, name) != 0) continue;
        if (slot < 0 || l.seq > best) { slot = i; best = l.seq; size = l.size; }
    }
    return slot >= 0 ? size : 0;
}

bool read(int slot, uint32_t off, void* dst, size_t n) {
    if (slot < 0 || slot >= SLOTS || (uint64_t)off + n > SLOT - DATA) return false;
    // Through a stack buffer: straight into PSRAM, the driver wants a 16 kB
    // internal bounce buffer per chunk, and a fragmented heap has none, so
    // the pack quietly failed to load (lora_chat_store.cpp reads the same way).
    uint8_t b[512];
    uint8_t* out = (uint8_t*)dst;
    uint32_t a = at(slot) + DATA + off;
    while (n) {
        const size_t k = n < sizeof b ? n : sizeof b;
        if (!flashRead(a, b, (uint32_t)k)) return false;
        memcpy(out, b, k);
        out += k; a += (uint32_t)k; n -= k;
    }
    return true;
}

void list() {
    if (!ok()) return;
    for (int i = 0; i < SLOTS; i++) {
        Label l;
        if (!label(i, l)) continue;
        int newest;
        if (find(l.name, newest) == 0 || newest != i) continue;   // an older copy, about to go
        // The CRC in the pack's own header covers its body; the flasher page
        // compares it with its copy's to tell whether this one is current.
        uint8_t h[32] = {0};
        read(i, 0, h, sizeof h);
        const uint32_t body = (uint32_t)h[28] | ((uint32_t)h[29] << 8) | ((uint32_t)h[30] << 16) | ((uint32_t)h[31] << 24);
        Serial.printf("[pack] has %s.PAK %u %08x\n", l.name, (unsigned)l.size, (unsigned)body);
    }
}

bool begin(const char* name) {
    if (!ok() || s_w >= 0 || strlen(name) >= sizeof s_wName) return false;
    // A slot with no label first; failing that, write over this pack's own
    // oldest copy. Another pack is never written over.
    int pick = -1, mine = -1;
    uint32_t mineSeq = 0;
    for (int i = 0; i < SLOTS; i++) {
        Label l;
        if (!label(i, l)) { if (pick < 0) pick = i; continue; }
        if (strcmp(l.name, name) == 0 && (mine < 0 || l.seq < mineSeq)) { mine = i; mineSeq = l.seq; }
    }
    if (pick < 0) pick = mine;
    if (pick < 0) return false;
    if (!flashErase(at(pick), SECTOR)) return false;
    s_w = pick;
    strncpy(s_wName, name, sizeof s_wName - 1);
    s_wName[sizeof s_wName - 1] = 0;
    s_wLen = 0;
    s_wErased = DATA;
    s_wCrc = 0;
    return true;
}

bool write(const uint8_t* p, size_t n) {
    if (s_w < 0 || (uint64_t)s_wLen + n > SLOT - DATA) return false;
    while (s_wErased < DATA + s_wLen + n) {
        if (!flashErase(at(s_w) + s_wErased, SECTOR)) return false;
        s_wErased += SECTOR;
    }
    if (!flashWrite(at(s_w) + DATA + s_wLen, p, n)) return false;
    s_wCrc = crc32(s_wCrc, p, n);
    s_wLen += n;
    return true;
}

uint32_t crc() { return s_wCrc; }

bool commit() {
    if (s_w < 0 || !s_wLen) { abort(); return false; }
    // What the flash holds, not what was sent to it.
    uint32_t c = 0;
    uint8_t buf[512];
    for (uint32_t off = 0; off < s_wLen; off += sizeof buf) {
        const uint32_t n = (s_wLen - off) < sizeof buf ? s_wLen - off : sizeof buf;
        if (!read(s_w, off, buf, n)) { abort(); return false; }
        c = crc32(c, buf, n);
    }
    if (c != s_wCrc) { abort(); return false; }

    uint32_t seq = 0;
    for (int i = 0; i < SLOTS; i++) { Label l; if (label(i, l) && l.seq > seq) seq = l.seq; }
    Label l{};
    l.magic = MAGIC;
    l.seq = seq + 1;
    strncpy(l.name, s_wName, sizeof l.name - 1);
    l.size = s_wLen;
    l.crc = s_wCrc;
    l.check = sum(l);
    Label back;
    if (!flashWrite(at(s_w), &l, sizeof l) || !label(s_w, back) || back.seq != l.seq) { abort(); return false; }

    // The new copy is in; the old one's label goes.
    for (int i = 0; i < SLOTS; i++) {
        Label o;
        if (i != s_w && label(i, o) && strcmp(o.name, s_wName) == 0) flashErase(at(i), SECTOR);
    }
    s_w = -1;
    return true;
}

void abort() {
    // The slot never got its label, so it already reads as free.
    s_w = -1;
    s_wLen = 0;
}

}  // namespace PackShelf

#endif  // SQW_PACK_SHELF
