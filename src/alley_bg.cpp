// ALLEY CAT background -- see include/alley_bg.h. Pixel art by Alley Cat.
#include "alley_bg.h"
#include "pack_shelf.h"

#if SQW_ART_PACK

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "settings.h"
#include "theme.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <fcntl.h>
#include <esp_heap_caps.h>
#include <unistd.h>
#include "frame_push.h"
// g_frameSprite: the screen buffer, so a draw can tell it was handed that and
// not the panel. Only then is writing its bytes the same as drawing.
#include "fast_sprite.h"
extern bool frameBufferOk;
#else
#include <cstdio>
#include <cstdlib>
#include <vector>
#endif

#if defined(TAB5) && !defined(CROWPANEL_P4)
extern const uint8_t s_builtIn_start[] asm("_binary_packs_alleycat_ALLEYCAT_PAK_start");
extern const uint8_t s_builtIn_end[]   asm("_binary_packs_alleycat_ALLEYCAT_PAK_end");
#endif

namespace AlleyBg {
namespace {

// ---- the file ----------------------------------------------------------
// Laid out by tools/make_pack.py; that file's docstring is the reference.
const uint16_t HEAD = 128;
const uint16_t BG_W = 320, BG_H = 192;
const uint16_t FR = 48;
const uint16_t FR_BYTES = FR * FR;
const uint16_t MIN_FRAMES = 64;        // every pose below is in the first 64
const uint8_t  KIND_ALLEY = 1;

bool     s_ready = false;
uint32_t s_bgOff = 0, s_frOff = 0;
uint32_t s_txOff = 0, s_txLen = 0;     // her words; 0 long in a pack from before them
uint8_t  s_key = 0xE3;

#if defined(ARDUINO_ARCH_ESP32)
// Through the VFS, not the Arduino File: that puts a 4 KB stdio buffer on
// the heap (see SdLog::logEvent), and a big read goes straight from the
// card into the destination this way. The file is opened and closed every
// frame, so the pack never holds one of the card's two file slots.
char s_path[32] = {0};
int  s_fd = -1;
// On a board with PSRAM the whole pack lives there from the mount on (see
// ramLoad), and every read below is a copy out of it.
uint8_t* s_ram = nullptr;
uint32_t s_ramLen = 0;
bool srcOpen() {
    if (s_ram || s_fd >= 0) return true;
    s_fd = ::open(s_path, O_RDONLY);
    return s_fd >= 0;
}
void srcClose() { if (s_fd >= 0) { ::close(s_fd); s_fd = -1; } }
bool srcRead(uint32_t off, void* dst, size_t n) {
    if (s_ram) {
        if ((uint64_t)off + n > s_ramLen) return false;
        memcpy(dst, s_ram + off, n);
        return true;
    }
    if (s_fd < 0 || ::lseek(s_fd, (off_t)off, SEEK_SET) != (off_t)off) return false;
    uint8_t* p = (uint8_t*)dst;
    while (n) {
        const ssize_t r = ::read(s_fd, p, n);
        if (r <= 0) return false;
        p += r; n -= (size_t)r;
    }
    return true;
}
uint32_t srcSize() {
    if (s_ram) return s_ramLen;
    const off_t end = s_fd >= 0 ? ::lseek(s_fd, 0, SEEK_END) : -1;
    return end > 0 ? (uint32_t)end : 0;
}
#if defined(TAB5) && !defined(CROWPANEL_P4)
// The Tab5 carries the pack in its firmware (platformio.ini embed_files): 209 KB
// of its flash, read in place, so ALLEY CAT needs no card and no shelf.
bool s_builtIn = false;
#endif
void ramFree() {
#if defined(TAB5) && !defined(CROWPANEL_P4)
    if (s_ram && !s_builtIn) heap_caps_free(s_ram);
    s_builtIn = false;
#else
    if (s_ram) heap_caps_free(s_ram);
#endif
    s_ram = nullptr;
    s_ramLen = 0;
}
// The open file, whole, into PSRAM. The T-Deck's card shares a 4 MHz bus with
// its screen and the C5s' cards are no quicker: 61 KB off the card every
// frame would cost ~140 ms and hold the screen's bus for all of it. From
// PSRAM the same picture is a ~1 ms copy. False (and nothing changed) on a
// board without PSRAM, or when it is too full: the card is read as before.
bool ramLoad() {
    if (!psramFound()) return false;
    const uint32_t n = srcSize();
    if (n < HEAD || n > 1024u * 1024u) return false;
    uint8_t* b = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!b) return false;
    if (!srcRead(0, b, n)) { heap_caps_free(b); return false; }
    s_ram = b;
    s_ramLen = n;
    return true;
}
#if SQW_PACK_SHELF
// Loaded from the board's own flash rather than the card: pulling the card
// then leaves it where it is.
bool s_fromShelf = false;
// The shelf's copy (include/pack_shelf.h), whole, into PSRAM.
bool shelfLoad() {
    int slot;
    const uint32_t n = PackShelf::find("ALLEYCAT", slot);
    if (!n || !psramFound() || n < HEAD || n > 1024u * 1024u) return false;
    uint8_t* b = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!b) return false;
    if (!PackShelf::read(slot, 0, b, n)) { heap_caps_free(b); return false; }
    s_ram = b;
    s_ramLen = n;
    return true;
}
#endif
#else
std::vector<uint8_t> s_mem;
bool srcOpen() { return !s_mem.empty(); }
void srcClose() {}
bool srcRead(uint32_t off, void* dst, size_t n) {
    if ((size_t)off + n > s_mem.size()) return false;
    memcpy(dst, s_mem.data() + off, n);
    return true;
}
uint32_t srcSize() { return (uint32_t)s_mem.size(); }
#endif

uint32_t crc32(uint32_t c, const uint8_t* p, size_t n) {
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

// The header, the sizes, and a CRC over all of it: a pack copied half-way,
// or a different file with the same name, is turned away once here rather
// than drawn as noise every frame.
const char* validate() {
    uint8_t h[HEAD];
    if (!srcRead(0, h, HEAD)) return "too short";
    auto u16 = [&](int o) { return (uint16_t)(h[o] | (h[o + 1] << 8)); };
    auto u32 = [&](int o) { return (uint32_t)u16(o) | ((uint32_t)u16(o + 2) << 16); };
    if (memcmp(h, "SQPK", 4) != 0)                  return "not a SquachWatch pack";
    if (u16(4) != 1 || u16(6) != HEAD)              return "a newer pack version";
    if (h[23] != KIND_ALLEY)                        return "not the ALLEY CAT pack";
    if (u16(8) != BG_W || u16(10) != BG_H)          return "picture is the wrong size";
    if (u16(16) != FR || u16(18) != FR)             return "cat frames are the wrong size";
    const uint16_t frames = u16(20);
    if (frames < MIN_FRAMES)                        return "too few cat frames";
    const uint32_t bgOff = u32(12), frOff = u32(24);
    if (bgOff < HEAD || bgOff + (uint32_t)BG_W * BG_H > frOff) return "bad layout";
    const uint32_t artEnd = frOff + (uint32_t)frames * FR_BYTES;
    const uint32_t txOff = u32(96), txLen = u32(100);
    if (txLen && (txOff < artEnd || txLen > 0xFFFF)) return "bad layout";
    const uint32_t size = txLen ? txOff + txLen : artEnd;
    if (srcSize() != size)                          return "wrong length (copied part-way?)";
    uint32_t crc = 0;
    uint8_t buf[512];
    for (uint32_t off = HEAD; off < size; off += sizeof buf) {
        const size_t n = (size - off) < sizeof buf ? (size_t)(size - off) : sizeof buf;
        if (!srcRead(off, buf, n)) return "read failed";
        crc = crc32(crc, buf, n);
    }
    if (crc != u32(28))                             return "damaged (checksum)";
    s_bgOff = bgOff; s_frOff = frOff; s_key = h[22];
    s_txOff = txLen ? txOff : 0; s_txLen = txLen;
    return nullptr;
}

// ---- colour ------------------------------------------------------------
// The panel's own 8 -> 16 bit expansion (TFT_eSPI's, and sim/TFT_eSPI.h's).
uint16_t c565(uint8_t v) {
    const uint8_t r3 = (v >> 5) & 7, g3 = (v >> 2) & 7, b2 = v & 3;
    const uint8_t r5 = (uint8_t)((r3 << 2) | (r3 >> 1));
    const uint8_t g6 = (uint8_t)((g3 << 3) | g3);
    const uint8_t b5 = (uint8_t)((b2 << 3) | (b2 << 1) | (b2 >> 1));
    return (uint16_t)((r5 << 11) | (g6 << 5) | b5);
}
uint8_t c332(uint16_t c) {
    return (uint8_t)(((c >> 8) & 0xE0) | ((c >> 6) & 0x1C) | ((c >> 3) & 0x03));
}

// Behind a menu every other background fades toward BG (dimPaletteForOverlay);
// a picture has no palette to fade, so its bytes go through this instead.
uint8_t  s_lut[256];
uint16_t s_lutDim = 0, s_lutBg = 0;
const uint8_t* dimLut() {
    const uint16_t dim = Theme::overlayDim();
    if (!dim) return nullptr;
    if (dim != s_lutDim || Theme::BG != s_lutBg) {
        for (int v = 0; v < 256; v++) s_lut[v] = c332(Theme::blend(c565((uint8_t)v), Theme::BG, dim));
        s_lutDim = dim; s_lutBg = Theme::BG;
    }
    return s_lut;
}

// ---- drawing -------------------------------------------------------------
// One destination for both routes: the screen buffer's bytes on a board, or
// drawPixel() in the emulator (whose sprite keeps 16 bits a pixel).
struct Dst {
    TFT_eSPI* t = nullptr;
    uint8_t*  fb = nullptr;
    int w = 0;
    inline void put(int x, int y, uint8_t v) {
        if (fb) fb[(size_t)y * w + x] = v;
        else    t->drawPixel(x, y, c565(v));
    }
};

#if SQW_ALLEY_BIG
// Her space to the screen's: 1:1 on 320x240, 3:2 on 480x320 (see fits()).
int s_num = 1, s_den = 1;      // down (and sizes)
int s_numX = 1, s_denX = 1;    // across: the same, but 2:1 on the Tab5's 640x360
#endif

// Where to draw: the 320x240 screen this pack was made for, or the 480x320
// one at 1.5x.
bool target(TFT_eSPI& t, Dst& d) {
    if (!s_ready || !fits(t.width(), t.height())) return false;
#if SQW_ALLEY_BIG
    s_num = t.width() == BG_W ? 1 : 3;
    s_den = t.width() == BG_W ? 1 : 2;
    s_numX = t.width() == BG_W ? 1 : t.width() == 640 ? 2 : 3;
    s_denX = t.width() == 640 || t.width() == BG_W ? 1 : 2;
#endif
    d.t = &t;
    d.w = t.width();
#if defined(ARDUINO_ARCH_ESP32)
    // Bytes straight into the buffer only when this IS the 8-bit screen
    // buffer; anything else (the panel itself, after a failed allocation)
    // is not drawn at all. Pixel by pixel to the panel would be far too slow.
    FastSprite* s = g_frameSprite;
    if (!s || (TFT_eSPI*)s != &t || !frameBufferOk || s->getColorDepth() != 8 || !s->buf() ||
        s->bufW() != t.width() || s->bufH() != t.height()) return false;
    d.fb = s->buf();
    d.w  = s->bufW();
#endif
    return true;
}

// A card pulled out mid-run reads as failures from here on. A few in a row
// and the pack is treated as gone until the next mount.
void failed(bool ok) {
    static uint8_t fails = 0;
    if (ok) { fails = 0; return; }
    if (++fails >= 8) {
        fails = 0;
        Serial.println("[pack] no card: ALLEY CAT is off until it is back");
        cardGone();
    }
}

// Each frame's opaque box in art pixels (x0, y0, x1, y1), read the first time
// the frame is painted. Her paint() stands the lowest visible row on the feet,
// so it needs these before it draws a pixel.
uint8_t  s_box[MIN_FRAMES][4];
uint64_t s_boxKnown = 0;

bool frameBox(uint8_t f, uint8_t b[4]) {
    if (!(s_boxKnown >> f & 1u)) {
        uint8_t rows[12 * FR];
        int x0 = FR, y0 = FR, x1 = 0, y1 = 0;
        const uint32_t base = s_frOff + (uint32_t)f * FR_BYTES;
        for (int r0 = 0; r0 < FR; r0 += 12) {
            if (!srcRead(base + (uint32_t)r0 * FR, rows, sizeof rows)) return false;
            for (int j = 0; j < 12; j++)
                for (int i = 0; i < FR; i++) {
                    if (rows[j * FR + i] == s_key) continue;
                    if (i < x0) x0 = i;
                    if (i + 1 > x1) x1 = i + 1;
                    if (r0 + j < y0) y0 = r0 + j;
                    y1 = r0 + j + 1;
                }
        }
        if (x1 <= x0) x0 = x1 = y0 = y1 = 0;
        s_box[f][0] = (uint8_t)x0; s_box[f][1] = (uint8_t)y0;
        s_box[f][2] = (uint8_t)x1; s_box[f][3] = (uint8_t)y1;
        s_boxKnown |= (uint64_t)1 << f;
    }
    memcpy(b, s_box[f], 4);
    return true;
}

}  // namespace

bool ready() { return s_ready; }

#if SQW_ALLEY_BIG
bool fits(int w, int h) { return (w == BG_W && h == 240) || (w == 480 && h == 320) || (w == 640 && h == 360); }

// Rounded down for negatives too, so a spot just off the left edge stays off it.
int toScreen(int v)  { const int n = v * s_num; return n >= 0 ? n / s_den : -((-n + s_den - 1) / s_den); }
int toLogical(int v) { const int n = v * s_den; return n >= 0 ? n / s_num : -((-n + s_num - 1) / s_num); }
int toScreenY(int v)  { return toScreen(v); }
int toLogicalY(int v) { return toLogical(v); }
int toScreenX(int v)  { const int n = v * s_numX; return n >= 0 ? n / s_denX : -((-n + s_denX - 1) / s_denX); }
int toLogicalX(int v) { const int n = v * s_denX; return n >= 0 ? n / s_numX : -((-n + s_numX - 1) / s_numX); }
#endif

void endFrame() { srcClose(); }

namespace {
// One of her words' small reads, inside the words block. A touch asks for a
// line between frames, with the file shut, so it is opened for the read and
// shut again unless a frame was already holding it.
bool wordsRead(uint32_t off, void* dst, size_t n) {
    if (!s_ready || !s_txLen || off + n > s_txLen) return false;
#if defined(ARDUINO_ARCH_ESP32)
    const bool wasOpen = s_fd >= 0 || s_ram;
#else
    const bool wasOpen = true;
#endif
    if (!srcOpen()) return false;
    const bool ok = srcRead(s_txOff + off, dst, n);
    if (!wasOpen) srcClose();
    return ok;
}
// Group g's entry: its line count and the index of its first line.
bool group(uint8_t g, uint8_t& count, uint16_t& first) {
    uint8_t e[3];
    if (!wordsRead(0, e, 1) || g >= e[0] || !wordsRead(1 + 3u * g, e, 3)) return false;
    count = e[0];
    first = (uint16_t)(e[1] | (e[2] << 8));
    return true;
}
}  // namespace

uint8_t lineCount(uint8_t g) {
    uint8_t count = 0;
    uint16_t first = 0;
    return group(g, count, first) ? count : 0;
}

bool line(uint8_t g, uint8_t i, char* out, size_t n) {
    if (!out || n < 2) return false;
    out[0] = 0;
    uint8_t count = 0, groups = 0;
    uint16_t first = 0;
    if (!group(g, count, first) || i >= count || !wordsRead(0, &groups, 1)) return false;
    uint8_t o[2];
    if (!wordsRead(1 + 3u * groups + 2u * (first + i), o, 2)) return false;
    const uint32_t at = (uint32_t)(o[0] | (o[1] << 8));
    if (at >= s_txLen) return false;
    size_t take = n - 1;
    if (take > s_txLen - at) take = s_txLen - at;
    if (!wordsRead(at, out, take)) { out[0] = 0; return false; }
    out[take] = 0;   // the NUL in the file ends it sooner
    return out[0] != 0;
}

bool paint(TFT_eSPI& t, uint8_t f, int feetX, int feetY, int size, bool mirror,
           int yTop, int yBottom, int& left, int& top, int& right, int& bottom) {
    left = top = right = bottom = 0;
    Dst d;
    if (f >= MIN_FRAMES || size <= 0 || !target(t, d)) return false;
    if (!srcOpen()) { failed(false); return false; }
#if SQW_ALLEY_BIG
    // On the 480x320 her feet and size are in her 320-wide alley.
    const bool scaled = s_num != s_den || s_numX != s_denX;
    if (scaled) { feetX = toScreenX(feetX); feetY = toScreenY(feetY); size = toScreenY(size); }   // the cat keeps her proportions: her size is the down scale
#endif
    uint8_t b[4];
    if (!frameBox(f, b)) { failed(false); return false; }
    if (b[2] <= b[0]) return true;                     // an empty frame: nothing to show
    auto sc = [size](int v) { return v * size / FR; };
    // Mirrored, column i lands where column 47-i would.
    const int ax0 = mirror ? FR - b[2] : b[0], ax1 = mirror ? FR - b[0] : b[2];
    const int sx0 = sc(ax0), sx1 = sc(ax1), sy0 = sc(b[1]), sy1 = sc(b[3]);
    if (sx1 <= sx0 || sy1 <= sy0) return true;
    const int l = feetX - size / 2, tp = feetY - sy1;
    left = l + sx0; top = tp + sy0; right = l + sx1; bottom = feetY;
#if SQW_ALLEY_BIG
    if (scaled) {   // the box goes back to her code, in her numbers
        left = toLogicalX(left); top = toLogicalY(top);
        right = toLogicalX(right + s_numX - 1); bottom = toLogicalY(bottom + s_num - 1);
    }
#endif
    const uint8_t* lut = dimLut();
#if defined(ARDUINO_ARCH_ESP32)
    const bool card = !s_ram;      // out of memory it needs no bus, and the last frame may still be going out on it
    if (card) FramePush::busLock();
#endif
    uint8_t rows[12 * FR];
    const uint32_t base = s_frOff + (uint32_t)f * FR_BYTES;
    bool ok = true;
    for (int r0 = b[1] / 12 * 12; r0 < b[3] && ok; r0 += 12) {
        if (tp + sc(r0) >= yBottom) break;
        if (tp + sc(r0 + 12) <= yTop) continue;
        if (!srcRead(base + (uint32_t)r0 * FR, rows, sizeof rows)) { ok = false; break; }
        for (int j = 0; j < 12; j++) {
            const int r = r0 + j;
            const int y0 = tp + sc(r), y1 = tp + sc(r + 1);
            if (y1 <= y0) continue;
            const uint8_t* row = rows + j * FR;
            for (int i = b[0]; i < b[2]; i++) {
                const uint8_t v = row[i];
                if (v == s_key) continue;
                const int pos = mirror ? FR - 1 - i : i;
                int x0 = l + sc(pos), x1 = l + sc(pos + 1);
                if (x1 <= x0) continue;
                if (x0 < 0) x0 = 0;
                if (x1 > d.w) x1 = d.w;
                const uint8_t c = lut ? lut[v] : v;
                for (int y = y0 < yTop ? yTop : y0; y < y1 && y < yBottom; y++)
                    for (int x = x0; x < x1; x++) d.put(x, y, c);
            }
        }
    }
#if defined(ARDUINO_ARCH_ESP32)
    if (card) FramePush::busUnlock();
#endif
    failed(ok);
    return ok;
}

bool drawScene(TFT_eSPI& t, int yTop, int yBottom, int floor) {
    Dst d;
    if (yBottom <= yTop || floor <= 0 || !target(t, d)) return false;
    // Her layout: the picture's 192 rows stretched over screen rows 0..floor,
    // the way her alley_scene.cpp draws it, so every spot she knows (the
    // crate, the dumpster, the door) is where her numbers say. Below the
    // floor the wet ground carries on, mirrored.
    auto artRow = [floor](int y) {
        if (y >= floor) y = 2 * floor - 1 - y;
        if (y < 0) y = 0;
        int r = y * BG_H / floor;
        return r >= BG_H ? BG_H - 1 : r;
    };
    if (yBottom > t.height()) yBottom = t.height();
    const uint8_t* lut = dimLut();
#if defined(ARDUINO_ARCH_ESP32)
    const bool card = !s_ram;      // out of memory it needs no bus, and the last frame may still be going out on it
    if (card) FramePush::busLock();
#endif
    bool ok = srcOpen();
#if SQW_ALLEY_BIG
    if (ok && d.w != BG_W) {
        // 480x320: every one of her pixels 1 or 2 columns wide (1.5x), each
        // row read once even when it covers two screen rows. Her rows are
        // still stretched over 0..floor as above, so this is 1.5x down too.
        static uint16_t s_col[640];
        static int s_colW = 0;
        if (s_colW != d.w) {
            for (int x = 0; x < d.w && x < 640; x++) s_col[x] = (uint16_t)(x * BG_W / d.w);
            s_colW = d.w;
        }
        uint8_t line[BG_W];
        int have = -1;
        for (int y = yTop; y < yBottom && ok; y++) {
            const int r = artRow(y);
            if (r != have) { ok = srcRead(s_bgOff + (uint32_t)r * BG_W, line, BG_W); have = r; }
            if (!ok) break;
            if (d.fb) {
                uint8_t* p = d.fb + (size_t)y * d.w;
                for (int x = 0; x < d.w; x++) { const uint8_t v = line[s_col[x]]; p[x] = lut ? lut[v] : v; }
            } else {
                for (int x = 0; x < d.w; x++) { const uint8_t v = line[s_col[x]]; d.put(x, y, lut ? lut[v] : v); }
            }
        }
    } else
#endif
#if defined(ARDUINO_ARCH_ESP32)
    if (ok && yTop == 0) {
        // The whole picture in one read into the top of the buffer, then
        // spread over the band in place: downward from the bottom when the
        // floor is lower than 192 (a source row is never above where it
        // goes), upward from the top when it is higher.
        uint8_t* fb = d.fb;
        ok = srcRead(s_bgOff, fb, (size_t)BG_W * BG_H);
        if (ok) {
            const int lim = floor < yBottom ? floor : yBottom;
            if (floor >= BG_H) {
                for (int y = lim - 1; y >= 0; y--) {
                    const int r = artRow(y);
                    if (r != y) memcpy(fb + (size_t)y * BG_W, fb + (size_t)r * BG_W, BG_W);
                }
            } else {
                for (int y = 0; y < lim; y++) {
                    const int r = artRow(y);
                    if (r != y) memcpy(fb + (size_t)y * BG_W, fb + (size_t)r * BG_W, BG_W);
                }
            }
            for (int y = floor; y < yBottom; y++)
                memcpy(fb + (size_t)y * BG_W, fb + (size_t)(2 * floor - 1 - y >= 0 ? 2 * floor - 1 - y : 0) * BG_W, BG_W);
            if (lut)
                for (int y = 0; y < yBottom; y++) {
                    uint8_t* p = fb + (size_t)y * BG_W;
                    for (int x = 0; x < BG_W; x++) p[x] = lut[p[x]];
                }
        }
    } else
#endif
    if (ok) {
        uint8_t line[BG_W];
        for (int y = yTop; y < yBottom && ok; y++) {
            ok = srcRead(s_bgOff + (uint32_t)artRow(y) * BG_W, line, BG_W);
            for (int x = 0; ok && x < BG_W; x++) d.put(x, y, lut ? lut[line[x]] : line[x]);
        }
    }
#if defined(ARDUINO_ARCH_ESP32)
    if (card) FramePush::busUnlock();
#endif
    failed(ok);
    return ok;
}

bool draw(TFT_eSPI& t, uint32_t, int yTop, int yBottom) {
    const bool ok = drawScene(t, yTop, yBottom, yBottom);
    endFrame();
    return ok;
}

void cardMounted() {
#if defined(ARDUINO_ARCH_ESP32)
    static const char* const PATHS[] = { "/sd/packs/ALLEYCAT.PAK", "/sd/ALLEYCAT.PAK" };
    s_ready = false;
    s_boxKnown = 0;
    ramFree();
#if defined(TAB5) && !defined(CROWPANEL_P4)
    {   // The pack built into the firmware: no card needed, and a card pulled changes nothing.
        s_ram = const_cast<uint8_t*>(s_builtIn_start);
        s_ramLen = (uint32_t)(s_builtIn_end - s_builtIn_start);
        s_builtIn = true;
        const char* why = validate();
        if (!why) {
            s_ready = true;
            Settings::setArtPackReady(true);
            Serial.println("[pack] ALLEY CAT found (built into the firmware). Pixel art by Alley Cat.");
            return;
        }
        ramFree();
        Serial.printf("[pack] the ALLEYCAT.PAK built into the firmware cannot be used: %s\n", why);
    }
#endif
#if SQW_PACK_SHELF
    // The board's own flash first; the card only when that has none.
    s_fromShelf = false;
    if (shelfLoad()) {
        const char* why = validate();
        if (!why) {
            s_ready = s_fromShelf = true;
            Settings::setArtPackReady(true);
            Serial.println("[pack] ALLEY CAT found (in the board's flash, held in PSRAM). Pixel art by Alley Cat.");
            return;
        }
        ramFree();
        Serial.printf("[pack] ALLEYCAT.PAK in the board's flash cannot be used: %s\n", why);
    }
#endif
    FramePush::busLock();
    for (const char* p : PATHS) {
        strncpy(s_path, p, sizeof s_path - 1);
        if (!srcOpen()) continue;
        ramLoad();       // PSRAM boards: the file is read once, here
        srcClose();
        const char* why = s_ram || srcOpen() ? validate() : "read failed";
        srcClose();
        if (!why) { s_ready = true; break; }
        ramFree();
        Serial.printf("[pack] %s is on the card but cannot be used: %s\n", p + 3, why);
    }
    FramePush::busUnlock();
    Settings::setArtPackReady(s_ready);
    if (s_ready) Serial.printf("[pack] ALLEY CAT found (%s%s). Pixel art by Alley Cat.\n", s_path + 3,
                               s_ram ? ", held in PSRAM" : "");
#endif
}

void cardGone() {
#if SQW_PACK_SHELF
    if (s_fromShelf) return;   // the card went; the pack was never on it
#endif
#if defined(TAB5) && !defined(CROWPANEL_P4)
    if (s_builtIn) return;     // the pack is the firmware's own
#endif
#if defined(ARDUINO_ARCH_ESP32)
    srcClose();
    ramFree();
#endif
    s_ready = false;
    Settings::setArtPackReady(false);
}

bool loadFromMemory(const uint8_t* data, size_t len) {
#if defined(ARDUINO_ARCH_ESP32)
    (void)data; (void)len;
    return false;
#else
    s_mem.assign(data, data + len);
    s_boxKnown = 0;
    const char* why = validate();
    s_ready = !why;
    if (!s_ready) s_mem.clear();
    Settings::setArtPackReady(s_ready);
    return s_ready;
#endif
}

}  // namespace AlleyBg

#if !defined(ARDUINO_ARCH_ESP32)
// The emulator's card: packs/alleycat/ALLEYCAT.PAK next to the sim folder, or
// SQUACH_PACK (empty to run without one). Read before main() so --bg can pick
// it; the browser build has no files and gets its copy from the page instead.
namespace {
struct SimCard {
    SimCard() {
        const char* p = getenv("SQUACH_PACK");
        if (!p) p = "../packs/alleycat/ALLEYCAT.PAK";
        if (!*p) return;
        FILE* f = fopen(p, "rb");
        if (!f) return;
        std::vector<uint8_t> b;
        uint8_t buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
        fclose(f);
        AlleyBg::loadFromMemory(b.data(), b.size());
    }
} s_simCard;
}  // namespace
#endif

#else  // no card pack on this board

namespace AlleyBg {
void cardMounted() {}
void cardGone() {}
bool ready() { return false; }
bool draw(TFT_eSPI&, uint32_t, int, int) { return false; }
bool drawScene(TFT_eSPI&, int, int, int) { return false; }
bool paint(TFT_eSPI&, uint8_t, int, int, int, bool, int, int, int& l, int& t, int& r, int& b) { l = t = r = b = 0; return false; }
void endFrame() {}
uint8_t lineCount(uint8_t) { return 0; }
bool line(uint8_t, uint8_t, char* out, size_t n) { if (out && n) out[0] = 0; return false; }
bool loadFromMemory(const uint8_t*, size_t) { return false; }
}

#endif
