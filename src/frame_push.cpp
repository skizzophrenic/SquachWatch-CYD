// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

#include "frame_push.h"
#if !defined(SQW_PUSH_PANEL_TEST)   // test/push_panel_test.cpp brings a panel of its own
#include <TFT_eSPI.h>
#endif

namespace FramePush {

#if SQW_FRAME_PUSH

// 8-bit colour in, the 16 bits that go on the wire out. 512 bytes, built once
// from rgb332Wire() so the table and the tested arithmetic are the same thing.
// On the classic ESP32 it stands in the part of the heap that only takes
// whole words, which nothing else wants: 512 bytes of the ordinary kind back.
// Read as whole words always (volatile), or the chip faults.
#if defined(CONFIG_IDF_TARGET_ESP32)
static volatile uint32_t* s_lut = nullptr;
#else
static uint16_t s_lut[256];
#endif

// The SPI hardware takes 64 bytes at a time: 32 pixels, 16 words. This is
// the library's own burst size, fixed by the FIFO, not a tuning knob.
static const uint32_t PX_PER_BURST = 32;

// ---- what the panel already shows ----
//
// One hash per row of the last frame that went out. A row whose hash has not
// changed is not sent: the panel keeps what it has. On a menu that is every
// row, and the push costs nothing; on the main screen it is the title bar,
// the counters and the buttons -- about a third -- repainted identically
// every frame by code that does not know they did not change.
//
// Rows are remembered by their PANEL row, not their row within the sprite.
// The 3.5" draws its main screen in two bands -- one half-height sprite
// pushed twice, at the top of the screen and then halfway down -- and a
// record indexed within the sprite would have the second band reading the
// first band's rows and skipping whatever happened to match. Indexing by
// (y + row) gives each band its own half of the record and costs nothing.
//
// The record is only as good as its last full push, so it is thrown away
// (invalidate()) whenever anything else could have touched the panel -- a
// rotation, a fall-back to the ordinary push -- and every 64th frame is a
// full one regardless, so nothing that slips past that can stay on screen
// for more than three seconds.
//
// Stretching that to one in 192 was tried and put back. It is worth about a
// third of a millisecond a frame on the 3.5" -- one percent -- and it costs
// every board a stale-row window three times longer: six seconds on a 2.8"
// running at thirty frames a second, where today it is two. That is a bad
// trade to make on five boards for one percent on the sixth.
// The longest side of this board's panel: the most rows a frame can have in
// either rotation (480 on the 3.5" and 4", 320 on every other board that pushes
// this way, which saves 800 bytes there). A frame taller than this is declined
// below and the ordinary push carries on, so a wrong guess can never draw wrong.
#if defined(TFT_WIDTH) && defined(TFT_HEIGHT)
static const int32_t MAX_ROWS = TFT_WIDTH > TFT_HEIGHT ? TFT_WIDTH : TFT_HEIGHT;
#else
static const int32_t MAX_ROWS = 480;   // the 3.5" in portrait, the tallest there is
#endif
// Words only ever read and written whole, so they live in the heap's 32-bit-only pool
// (the classic ESP32 has ~8 KB of it that no byte buffer can use) instead of 1.3-1.9 KB
// of fixed RAM (2026-12-21). Zeroed a word at a time in begin(): that pool faults on
// byte stores, which is what a memset would do.
static uint32_t* s_rowHash = nullptr;
// One per 16 x 8 tile instead of one per row, 600 on a 320x240 and 1200 on the
// 3.5", and sixteen bits each, two to a word: the pool is 3.5 KB in all, shared
// with the colour table, and full-width ones filled it. A
// changed tile then looks unchanged one time in 65536, and is put right by the
// next change or the safety net in pushNow(), whichever comes first.
#if defined(TFT_WIDTH) && defined(TFT_HEIGHT)
static const int32_t TILES = (int32_t)TFT_WIDTH * TFT_HEIGHT / (TILE_W * TILE_H);
#else
static const int32_t TILES = 1200;
#endif
static const int32_t HASHES = (TILES + 1) / 2;
// Blocks of eight rows the panel may not be showing what the record says, a bit
// each: every one after invalidate(). By block, not one flag for the frame, so
// the 3.5"'s second band is resent too, not only the first one to come along.
static uint64_t s_stale = ~0ull;
static int32_t  s_validW  = 0;

static int32_t  s_lastRows = 0;
#if defined(CYD35)
static uint32_t s_hashUs = 0, s_wireUs = 0;
#define SQW_PUSH_CLOCK(v) const uint32_t v = micros()
#define SQW_PUSH_CHARGE(acc, v) acc += micros() - (v)
#else
#define SQW_PUSH_CLOCK(v) ((void)0)
#define SQW_PUSH_CHARGE(acc, v) ((void)0)
#endif

static bool s_ready   = false;
static bool s_enabled = true;

static void buildTable() {
    for (int i = 0; i < 256; i++) s_lut[i] = rgb332Wire((uint8_t)i);
}
bool begin() {
    if (s_ready) return true;
    if (!s_rowHash) {
        s_rowHash = (uint32_t*)heap_caps_malloc(sizeof(uint32_t) * HASHES, MALLOC_CAP_32BIT | MALLOC_CAP_INTERNAL);
        if (!s_rowHash) s_rowHash = (uint32_t*)malloc(sizeof(uint32_t) * HASHES);
        if (!s_rowHash) { Serial.println("[push] no room for the row hashes; ordinary push"); return false; }
        volatile uint32_t* z = s_rowHash;
        for (int32_t i = 0; i < HASHES; i++) z[i] = 0;
    }
#if defined(CONFIG_IDF_TARGET_ESP32)
    if (!s_lut) {
        s_lut = (volatile uint32_t*)heap_caps_malloc(256 * sizeof(uint32_t), MALLOC_CAP_32BIT | MALLOC_CAP_INTERNAL);
        if (!s_lut) { Serial.println("[push] no room for the colour table; ordinary push"); return false; }
    }
#endif
    buildTable();
    s_ready = true;
    Serial.println("[push] overlapped frame push on, unchanged tiles skipped");
    return true;
}

bool available() { return s_ready; }
void setEnabled(bool on) { s_enabled = on; }
bool enabled() { return s_ready && s_enabled; }
void invalidate() { s_stale = ~0ull; }
#if defined(CYD35)
void newFrame() { s_lastRows = 0; s_hashUs = 0; s_wireUs = 0; }
uint32_t hashUs() { return s_hashUs; }
uint32_t wireUs() { return s_wireUs; }
#else
void newFrame() { s_lastRows = 0; }
uint32_t hashUs() { return 0; }
uint32_t wireUs() { return 0; }
#endif
int32_t lastRows() { return s_lastRows; }


// A rectangle of the frame, already inside its window: `across` tiles wide,
// `lines` rows (a multiple of eight), the frame `stride` pixels wide. In bursts
// of two tile widths, the next converting while the one before is on the wire;
// a burst may end one row and start the next.
static void pushTiles(const uint8_t* line, int32_t stride, uint32_t across, uint32_t lines) {
    const auto* const lut = s_lut;
    uint32_t words[PX_PER_BURST / 2];
    uint32_t bursts = across * lines / 2, left = across;
    const uint8_t* p = line;
    const auto fill = [&]() {
        uint32_t* w = words;
        for (int k = 0; k < 2; k++) {
            for (int i = 0; i < 8; i++) { *w++ = (uint32_t)lut[p[0]] | ((uint32_t)lut[p[1]] << 16); p += 2; }
            if (--left == 0) { left = across; line += stride; p = line; }
        }
    };
    fill();
    for (;;) {
        while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_USR) {}
        for (uint32_t i = 0; i < PX_PER_BURST / 2; i++)
            WRITE_PERI_REG(SPI_W0_REG(SPI_PORT) + (i << 2), words[i]);
        SET_PERI_REG_MASK(SPI_CMD_REG(SPI_PORT), SPI_USR);
        if (--bursts == 0) break;
        fill();
    }
    while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_USR) {}
}

// The classic boards' push: hash every tile, send the ones that changed.
static bool pushNow(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!s_ready || !s_enabled || !src) return false;
    const int32_t tw = w / TILE_W, blocks = h / TILE_H, first = y / TILE_H;
    if (w <= 0 || h <= 0 || y < 0 || tw > 31 || (w % TILE_W) || (h % TILE_H) || (y % TILE_H) ||
        first + blocks > 64 || (first + blocks) * tw > TILES) return false;
    if (s_validW != w) { s_validW = w; s_stale = ~0ull; }   // a rotation: the tiles are other tiles now

    SQW_PUSH_CLOCK(tHash);
    static uint32_t mask[MAX_ROWS / TILE_H];
    const uint32_t all = (1u << tw) - 1;
    volatile uint32_t* const rec = s_rowHash;               // whole words only: see begin()
    uint32_t k = (uint32_t)(first * tw);
    const uint32_t* p = (const uint32_t*)src;
    int32_t tiles = 0;
    for (int32_t b = 0; b < blocks; b++) {
        uint32_t hv[31];
        for (int32_t t = 0; t < tw; t++) hv[t] = 2166136261u;
        for (int32_t r = 0; r < TILE_H; r++)
            for (int32_t t = 0; t < tw; t++, p += 4) {
                hv[t] = hashStep(hashStep(hashStep(hashStep(hv[t], p[0]), p[1]), p[2]), p[3]);
            }
        uint32_t m = 0;
        for (int32_t t = 0; t < tw; t++, k++) {
            const uint32_t v = (hv[t] ^ (hv[t] >> 16)) & 0xffffu, sh = (k & 1) * 16, was = rec[k >> 1];
            if (((was >> sh) & 0xffffu) == v) continue;
            rec[k >> 1] = (was & ~(0xffffu << sh)) | (v << sh);
            m |= 1u << t;
        }
        // Mostly changed is all changed: one window for the lot, and a new
        // screen goes out whole.
        const bool most = __builtin_popcount(m) * 4 > tw * 3;
        mask[b] = most || (s_stale >> (first + b) & 1) ? all : m;
    }
    s_stale &= ~((blocks >= 64 ? ~0ull : (1ull << blocks) - 1) << first);
    // The safety net the 64th full frame used to be, without its 30 ms hitch:
    // half a block is sent again every push, down the panel and round, so
    // anything a missed invalidate() left behind is gone within three seconds.
    static int16_t next = 0;
    static uint8_t missed = 0;
    const int32_t nb = (next >> 1) - first;
    if (nb >= 0 && nb < blocks) {
        const uint32_t low = all >> (tw / 2);
        mask[nb] |= (next & 1) ? all & ~low : low;
        if (++next >= 2 * (TILES / tw)) next = 0;
        missed = 0;
    } else if (++missed > 3) { next = (int16_t)(2 * first); missed = 0; }   // its band is not being drawn
    SQW_PUSH_CHARGE(s_hashUs, tHash);

    // Exactly what pushSprite() -> pushImage() does around its own loop: one
    // transaction, chip select held low, data/command left on data after each
    // window. The burst length is set after the window, whose commands use it.
    SQW_PUSH_CLOCK(tWire);
    tft.startWrite();
    TileRect r;
    for (int32_t at = 0; nextTileRect(mask, blocks, at, r);) {
        const int32_t across = r.x1 - r.x0, lines = (r.y1 - r.y0) * TILE_H;
        tft.setAddrWindow(x + r.x0 * TILE_W, y + r.y0 * TILE_H, across * TILE_W, lines);
        WRITE_PERI_REG(SPI_MOSI_DLEN_REG(SPI_PORT), 511);
        pushTiles(src + (size_t)r.y0 * TILE_H * w + r.x0 * TILE_W, w, (uint32_t)across, (uint32_t)lines);
        tiles += across * (r.y1 - r.y0);
    }
    tft.endWrite();
    SQW_PUSH_CHARGE(s_wireUs, tWire);
    s_lastRows += (tiles * TILE_W * TILE_H + w - 1) / w;   // as whole rows' worth, for the [frame] line
    return true;
}

bool push(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    return pushNow(tft, src, w, h, x, y);
}


#else  // every other board, and the emulator: built out, not switched off

bool begin() { return false; }
bool available() { return false; }
void setEnabled(bool) {}
bool enabled() { return false; }
void invalidate() {}
void newFrame() {}
int32_t lastRows() { return 0; }
uint32_t hashUs() { return 0; }
uint32_t wireUs() { return 0; }
bool push(TFT_eSPI&, const uint8_t*, int32_t, int32_t, int32_t, int32_t) { return false; }

#endif

}  // namespace FramePush
