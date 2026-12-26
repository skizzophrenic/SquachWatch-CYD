// The 3D outfits' art pack -- see include/outfit_pack.h.
#include "outfit_pack.h"

#if SQW_WEAR

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include "tiny_inflate.h"
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#include <fcntl.h>
#include <unistd.h>
#include "frame_push.h"
#include "pack_shelf.h"
#if defined(TAB5) && !defined(CROWPANEL_P4)
extern const uint8_t s_wearBuiltIn[]    asm("_binary_packs_outfits_OUTFITS_PAK_start");
extern const uint8_t s_wearBuiltInEnd[] asm("_binary_packs_outfits_OUTFITS_PAK_end");
#endif
#else
#include <stdio.h>
#include <vector>
#endif

namespace Wear {
namespace {

constexpr uint32_t HEAD = 128, ENTRY = 96;
constexpr uint8_t  KIND = 2, MOST = 40, HELD = 3;

enum class From : uint8_t { NONE, SHELF, CARD, MEMORY };
From           s_from = From::NONE;
const uint8_t* s_mem  = nullptr;
uint32_t       s_size = 0, s_table = 0;
uint8_t        s_count = 0;
uint8_t        s_ask = 0;              // the outfit somebody wants, 0 for none
uint64_t       s_bad = 0;              // ones that would not unpack: not tried again

struct Slot { Suit suit; uint8_t* buf; uint32_t used; };
Slot     s_held[HELD];                 // his, and up to two visitors'
uint32_t s_clock = 0;

#if defined(ARDUINO_ARCH_ESP32)
#if SQW_PACK_SHELF
int s_slot = -1;
#endif
int s_fd = -1;
void* big(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
void  letGo(void* p) { heap_caps_free(p); }
#else
void* big(size_t n) { return malloc(n); }
void  letGo(void* p) { free(p); }
#endif

bool readAt(uint32_t off, void* dst, size_t n) {
    if ((uint64_t)off + n > s_size) return false;
    if (s_from == From::MEMORY) { memcpy(dst, s_mem + off, n); return true; }
#if defined(ARDUINO_ARCH_ESP32)
#if SQW_PACK_SHELF
    if (s_from == From::SHELF) return PackShelf::read(s_slot, off, dst, n);
#endif
    if (s_fd < 0 || ::lseek(s_fd, (off_t)off, SEEK_SET) != (off_t)off) return false;
    for (uint8_t* p = (uint8_t*)dst; n;) { const ssize_t r = ::read(s_fd, p, n); if (r <= 0) return false; p += r; n -= (size_t)r; }
    return true;
#else
    return false;
#endif
}

uint16_t u16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
uint32_t u32(const uint8_t* p) { return u16(p) | (uint32_t)u16(p + 2) << 16; }

// The header and that the table fits. The bytes themselves were checked when
// the pack was put there, and unpacking checks every length again.
bool open() {
    uint8_t h[HEAD];
    if (!readAt(0, h, HEAD) || memcmp(h, "SQPK", 4) != 0 || u16(h + 4) != 1 || u16(h + 6) != HEAD || h[23] != KIND) return false;
    const uint16_t n = u16(h + 20);
    s_table = u32(h + 24);
    if (!n || n > MOST || s_table < HEAD || (uint64_t)s_table + n * ENTRY > s_size) return false;
    s_count = (uint8_t)n;
    return true;
}

bool unpack(uint8_t id) {
    uint8_t e[ENTRY];
    uint8_t i = 0;
    for (;; i++) {
        if (i >= s_count || !readAt(s_table + i * ENTRY, e, ENTRY)) return false;
        if (e[0] == id) break;
    }
    const uint32_t w = u16(e + 2), h = u16(e + 4), off = u32(e + 8), len = u32(e + 12), one = w * h, all = one * FRAMES;
    if (!w || !h || w > 240 || h > 255 || !len || (uint64_t)off + len > s_size) return false;
    Slot* s = &s_held[0];                                 // a free place, or whoever was seen longest ago
    for (Slot& q : s_held) { if (!q.buf) { s = &q; break; } if (q.used < s->used) s = &q; }
    if (s->buf) { letGo(s->buf); s->buf = nullptr; }
    uint8_t* out = (uint8_t*)big(all);
    uint8_t* in  = (uint8_t*)big(len);
    TinyInflate::Work* work = (TinyInflate::Work*)malloc(sizeof(TinyInflate::Work));
    bool ok = out && in && work && readAt(off, in, len) && TinyInflate::run(in, len, out, all, *work);
    free(work);
    if (in) letGo(in);
    for (uint8_t f = 0; ok && f < FRAMES; f++) {          // stored as what changed from an earlier one
        const uint8_t like = e[61 + f];
        if (e[74 + f] >= h) ok = false;
        if (like == 255) continue;
        if (like >= f) { ok = false; break; }
        uint8_t* p = out + f * one; const uint8_t* q = out + like * one;
        for (uint32_t k = 0; k < one; k++) p[k] ^= q[k];
    }
    for (uint32_t k = 0; ok && k < all; k++) if (out[k] > 31) ok = false;
    if (!ok) { if (out) letGo(out); return false; }
    s->buf = out; s->used = ++s_clock;
    s->suit.id = id; s->suit.w = (uint16_t)w; s->suit.h = (uint16_t)h; s->suit.pix = out;
    memcpy(s->suit.pal, e + 16, 32); memcpy(s->suit.top, e + 48, FRAMES); memcpy(s->suit.foot, e + 74, FRAMES);
    return true;
}

void drop() {
    for (Slot& q : s_held) if (q.buf) { letGo(q.buf); q.buf = nullptr; }
    s_bad = 0; s_ask = 0; s_count = 0; s_from = From::NONE; s_size = 0;
}

}  // namespace

bool ready() { return s_from != From::NONE; }

const Suit* get(uint8_t id) {
    if (!id) return nullptr;
    for (Slot& q : s_held) if (q.buf && q.suit.id == id) { q.used = ++s_clock; return &q.suit; }
    if (!ready() || id >= 64 || (s_bad >> id & 1u)) return nullptr;
    s_ask = id;
#if !defined(ARDUINO_ARCH_ESP32)
    tick();
    for (Slot& q : s_held) if (q.buf && q.suit.id == id) return &q.suit;
#endif
    return nullptr;
}

void tick() {
    if (!s_ask) return;
    const uint8_t id = s_ask;
    s_ask = 0;
    if (!ready()) return;
    const uint32_t t0 = millis();
#if defined(ARDUINO_ARCH_ESP32)
    if (s_from == From::CARD) {
        FramePush::busLock();
        s_fd = ::open("/sd/packs/OUTFITS.PAK", O_RDONLY);
        const bool ok = s_fd >= 0 && unpack(id);
        if (s_fd >= 0) { ::close(s_fd); s_fd = -1; }
        FramePush::busUnlock();
        if (!ok) s_bad |= 1ull << id;
    } else
#endif
    if (!unpack(id)) s_bad |= 1ull << id;
    if (s_bad >> id & 1u) Serial.printf("[pack] 3D outfit %u would not unpack: he is drawn in it\n", (unsigned)id);
    else                  Serial.printf("[pack] 3D outfit %u unpacked in %lu ms\n", (unsigned)id, (unsigned long)(millis() - t0));
}

void cardGone() {
    if (s_from == From::CARD) { s_from = From::NONE; s_ask = 0; }   // what he has on stays on
}

void look() {
#if defined(ARDUINO_ARCH_ESP32)
    drop();
    if (!psramFound()) return;
#if defined(TAB5) && !defined(CROWPANEL_P4)
    s_mem = s_wearBuiltIn; s_size = (uint32_t)(s_wearBuiltInEnd - s_wearBuiltIn); s_from = From::MEMORY;
    if (!open()) drop();
#else
#if SQW_PACK_SHELF
    s_size = PackShelf::find("OUTFITS", s_slot);
    if (s_size) { s_from = From::SHELF; if (!open()) drop(); }
#endif
    if (!ready()) {
        FramePush::busLock();
        s_fd = ::open("/sd/packs/OUTFITS.PAK", O_RDONLY);
        if (s_fd >= 0) {
            const off_t end = ::lseek(s_fd, 0, SEEK_END);
            s_size = end > 0 ? (uint32_t)end : 0; s_from = From::CARD;
            if (!open()) drop();
            ::close(s_fd); s_fd = -1;
        }
        FramePush::busUnlock();
    }
#endif
    if (ready()) Serial.printf("[pack] 3D OUTFITS found (%s): %u outfits\n", s_from == From::SHELF ? "in the board's flash" : s_from == From::CARD ? "on the card" : "built in", (unsigned)s_count);
#endif
}

bool loadFromMemory(const uint8_t* data, size_t len) {
    drop();
    s_mem = data; s_size = (uint32_t)len; s_from = From::MEMORY;
    if (!open()) drop();
    return ready();
}

}  // namespace Wear

#if !defined(ARDUINO_ARCH_ESP32)
// The emulator: packs/outfits/OUTFITS.PAK next to the sim folder, or
// SQUACH_OUTFITS (empty to run without it).
namespace {
struct SimWear {
    std::vector<uint8_t> b;
    SimWear() {
        const char* p = getenv("SQUACH_OUTFITS");
        if (!p) p = "../packs/outfits/OUTFITS.PAK";
        FILE* f = *p ? fopen(p, "rb") : nullptr;
        if (!f) return;
        uint8_t buf[4096]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
        fclose(f);
        Wear::loadFromMemory(b.data(), b.size());
    }
} s_simWear;
}  // namespace
#endif

#endif  // SQW_WEAR
