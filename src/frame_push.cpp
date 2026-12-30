#include <algorithm>
#include "serious.h"
#include "frame_push.h"
#if defined(MEOWKIT)
#include "meowkit_board.h"   // panelResync(): its CS is an expander pin, held low
#endif
#if !defined(SQW_PUSH_PANEL_TEST)   // test/push_panel_test.cpp brings a panel of its own
#include <TFT_eSPI.h>
#endif
#if defined(NM_CYD_C5)
#include <soc/pcr_reg.h>
#include <esp_memory_utils.h>
#endif
#if defined(NM_CYD_C5) || SQW_PUSH_DMA_ONLY
#include <esp_heap_caps.h>
#if !defined(SQW_PUSH_PANEL_TEST)
#include <driver/spi_master.h>
#endif
#include <string.h>
#endif
#if SQW_TILE_DMA && !defined(SQW_PUSH_PANEL_TEST)
#include <esp_timer.h>
#endif
#if SQW_PUSH_QSPI
#if defined(WS_S3_AMOLED175)
// The round 1.75C's CO5300, on the same QSPI route (co5300_qspi.h).
#include "co5300_qspi.h"
#include "ws_s3_amoled175_board.h"
namespace QspiPanel = Co5300;
#else
#include "qspi_display.h"
#endif
#elif defined(NM_CYD_C5) || SQW_PUSH_DMA_ONLY
// The driver's device handle: a global in the processor port the library
// compiles in, outside any namespace.
extern spi_device_handle_t dmaHAL;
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
#if SQW_PUSH_TILES
// One per 16 x 8 tile instead of one per row, 600 on a 320x240 and 1200 on the
// 3.5", and sixteen bits each, two to a word: the pool is 3.5 KB in all, shared
// with the colour table and NEWSROOM's words, and full-width ones filled it. A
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
#else
static const int32_t HASHES = MAX_ROWS;
#endif
// -DSQW_C5_FLIP_DIAG=1: the frame before last's hashes too, for the C5's
// two-buffer push. A row whose hash goes A, B, A is a screen drawing on top
// of the frame before instead of its own, which the two buffers would turn
// into a flicker. Every screen checked clean by eye on 2026-10-02 (the
// counter's 40-120 rows per 300 frames were the aura's own blink), so this
// is off; turn it on when a new screen shows a flicker on the C5.
#ifndef SQW_C5_FLIP_DIAG
#define SQW_C5_FLIP_DIAG 0
#endif
#if defined(NM_CYD_C5) && SQW_C5_FLIP_DIAG
static uint32_t s_rowHash2[MAX_ROWS];
static uint32_t s_flipRows = 0, s_flipFrames = 0;
#endif
#if SQW_PUSH_TILES
static int32_t  s_validW  = 0;
#else
static bool     s_valid   = false;
static int32_t  s_validW  = 0, s_validH = 0;
#endif

#if SQW_FILM16
// The film the theater handed over for the next push, and the one the push in
// flight is sending, with its row and column maps (frame -> picture).
static Film16  s_filmNext = {}, s_film = {};
static bool    s_filmSet = false;
static int16_t s_filmRow[MAX_ROWS];
static int16_t s_filmCol[640];
void setFilm(const Film16& f) { s_filmNext = f; s_filmSet = true; }
static void filmTake() {
    s_film = s_filmSet ? s_filmNext : Film16{};
    s_filmSet = false;
    if (!s_film.pix || s_film.sw <= 0 || s_film.sh <= 0 || s_film.dw <= 0 || s_film.dh <= 0 ||
        s_film.dw > 640 || s_film.dh > MAX_ROWS) { s_film = Film16{}; return; }
    for (int32_t i = 0; i < s_film.dh; i++) s_filmRow[i] = (int16_t)(i * s_film.sh / s_film.dh);
    for (int32_t i = 0; i < s_film.dw; i++) s_filmCol[i] = (int16_t)(i * s_film.sw / s_film.dw);
}
static inline bool filmRow(int32_t ly) { return s_film.pix && ly >= s_film.y0 && ly < s_film.y0 + s_film.dh; }
// Rows [ly, ly + n) of a w-wide frame, converted into b: the film's pixels
// where the frame holds the key. Or `across` columns of them from lx on, p and
// b then starting there too.
static void filmPatchRows(uint16_t* b, const uint8_t* p, int32_t w, int32_t ly, int32_t n, int32_t lx = 0, int32_t across = 0) {
    const Film16& f = s_film;
    if (!f.pix) return;
    if (!across) across = w;
    const int32_t xa = std::max<int32_t>(f.x0 - lx, 0), xb = std::min<int32_t>(f.x0 + f.dw - lx, across);
    if (xb <= xa) return;
    for (int32_t i = 0; i < n; i++) {
        const int32_t fy = ly + i - f.y0;
        if (fy < 0 || fy >= f.dh) continue;
        const uint16_t* srow = f.pix + (size_t)s_filmRow[fy] * f.sw;
        const uint8_t* s = p + (size_t)i * w;
        uint16_t* d = b + (size_t)i * across;
        for (int32_t x = xa; x < xb; x++) if (s[x] == FILM_KEY) d[x] = srow[s_filmCol[x + lx - f.x0]];
    }
}
#if SQW_TILE_DMA
// The tiles it covers of a block of eight rows, a bit each.
static uint32_t filmTiles(int32_t block) {
    const Film16& f = s_film;
    if (!f.pix || (block + 1) * TILE_H <= f.y0 || block * TILE_H >= f.y0 + f.dh || f.x0 + f.dw <= 0) return 0;
    const int32_t a = std::max<int32_t>(f.x0, 0) / TILE_W, e = std::min<int32_t>((f.x0 + f.dw + TILE_W - 1) / TILE_W, 31);
    return a < e ? (1u << e) - (1u << a) : 0;
}
#endif
#else
static inline uint32_t filmTiles(int32_t) { return 0; }
void setFilm(const Film16&) {}
static inline void filmTake() {}
static inline bool filmRow(int32_t) { return false; }
static inline void filmPatchRows(uint16_t*, const uint8_t*, int32_t, int32_t, int32_t, int32_t = 0, int32_t = 0) {}
#endif
#if !SQW_PUSH_TILES
static uint32_t s_frameNo = 0;
#endif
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

// The table again, as SERIOUS MODE's picked look shows each colour: night red
// and daylight reach every screen here, and cost no frame time.
void relook() {
#if defined(CONFIG_IDF_TARGET_ESP32)
    if (!s_lut) return;   // before begin(): it is built there
#endif
    for (int i = 0; i < 256; i++) {
        uint16_t w = rgb332Wire((uint8_t)i);
#if SQW_SERIOUS
        const uint16_t c = Serious::look((uint16_t)(w >> 8 | w << 8)); w = (uint16_t)(c >> 8 | c << 8);
#endif
        s_lut[i] = w;
    }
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
    relook();
    s_ready = true;
    Serial.println(SQW_PUSH_TILES ? "[push] overlapped frame push on, unchanged tiles skipped"
                                  : "[push] overlapped frame push on, unchanged rows skipped");
#if defined(SQW_PUSH_PROBE) && !SQW_PUSH_DMA_ONLY
    // Bring-up probe: is the frame push slow because of the wire or the CPU?
    Serial.printf("[probe] cpu %u MHz, apb %u Hz, SPI_CLOCK_REG=0x%08X SPI_USER_REG=0x%08X\n",
                  (unsigned)ESP.getCpuFreqMHz(), (unsigned)getApbFrequency(),
                  (unsigned)READ_PERI_REG(SPI_CLOCK_REG(SPI_PORT)),
                  (unsigned)READ_PERI_REG(SPI_USER_REG(SPI_PORT)));
#endif
    return true;
}

bool available() { return s_ready; }
void setEnabled(bool on) { s_enabled = on; }
bool enabled() { return s_ready && s_enabled; }
#if SQW_PUSH_TILES
void invalidate() { s_stale = ~0ull; }
#else
void invalidate() { s_valid = false; }
#endif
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

#if !SQW_PUSH_TILES
// A row, a word at a time. Rows are a multiple of four bytes on
// every board this is built for, and the sprite buffer is word-aligned.
static inline uint32_t rowHash(const uint8_t* row, int32_t w) {
    const uint32_t* p = (const uint32_t*)row;
    uint32_t h = 2166136261u;
    for (int32_t n = w >> 2; n > 0; n--) h = hashStep(h, *p++);
    return h;
}
#endif

#if !SQW_PUSH_DMA_ONLY
// Latching the transfer registers, which is not free on every ESP32.
//
// On the original ESP32 and the S3, writing SPI_USR is enough: the length in
// SPI_MOSI_DLEN_REG and the words in SPI_W0.. are read straight out by the
// transfer that bit starts. The ESP32-C5's GPSPI2 does not work that way. Its
// configuration registers are staged, and SPI_UPDATE has to be raised (and
// seen to clear) to commit them before SPI_USR starts anything -- otherwise the
// transfer runs on whatever the peripheral last latched.
//
// The symptom is not a blank screen, which is what makes it worth this comment.
// The panel initialises, answers its ID registers, reports display-on and 16
// bits per pixel, and the firmware happily reports 70 fps -- while the glass
// shows dashed, torn runs of pixels with most rows missing, because some bursts
// go out with a stale length and some do not go out at all.
//
// RockBase's TFT_eSPI C5 port does exactly this in its own TFT_WRITE_BITS, and
// that is why plain TFT_eSPI drawing works on this board while this file, which
// deliberately bypasses the library to overlap conversion with the wire, did
// not. Cost is one register write and one poll per 32-pixel burst, on the one
// chip that needs it; every other board compiles this away to nothing.
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    #define SQW_SPI_LATCH()                                            \
        do {                                                           \
            WRITE_PERI_REG(SPI_CMD_REG(SPI_PORT), SPI_UPDATE);         \
            while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_UPDATE) {} \
        } while (0)
#else
    #define SQW_SPI_LATCH() do { } while (0)
#endif

#if SQW_TILE_DMA      // by DMA: rectOut(), further down
#elif SQW_PUSH_TILES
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
// Tiles of the frame at `src`, which stands at x, y: `across` by `down` from tx, ty.
static void rectOut(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t across, int32_t down) {
    tft.setAddrWindow(x + tx * TILE_W, y + ty * TILE_H, across * TILE_W, down * TILE_H);
    WRITE_PERI_REG(SPI_MOSI_DLEN_REG(SPI_PORT), 511);
    pushTiles(src + (size_t)ty * TILE_H * w + tx * TILE_W, w, (uint32_t)across, (uint32_t)(down * TILE_H));
}
static inline uint32_t wireAt() { return micros(); }      // when the wire is free: this push waits for it
#else
// 32 pixels into 16 words, in the order the FIFO sends them: two pixels per
// word, the first pixel in the low half.
static inline void convertBurst(const uint8_t* p, uint32_t* words) {
    const auto* const lut = s_lut;
    for (uint32_t i = 0; i < PX_PER_BURST / 2; i++) {
        words[i] = (uint32_t)lut[p[0]] | ((uint32_t)lut[p[1]] << 16);
        p += 2;
    }
}

// `total` pixels from `p`, already inside a window, in bursts -- the next
// burst converts while the previous one is on the wire.
static void pushPixels(const uint8_t* p, uint32_t total) {
    uint32_t words[PX_PER_BURST / 2];
    const uint8_t* end = p + total;
    convertBurst(p, words);
    p += PX_PER_BURST;
    for (;;) {
        while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_USR) {}
        for (uint32_t i = 0; i < PX_PER_BURST / 2; i++)
            WRITE_PERI_REG(SPI_W0_REG(SPI_PORT) + (i << 2), words[i]);
        SET_PERI_REG_MASK(SPI_CMD_REG(SPI_PORT), SPI_USR);
        if (p >= end) break;
        convertBurst(p, words);
        p += PX_PER_BURST;
    }
    while (READ_PERI_REG(SPI_CMD_REG(SPI_PORT)) & SPI_USR) {}
}
#endif  // SQW_PUSH_TILES
#endif  // !SQW_PUSH_DMA_ONLY

// The ESP32-C5's SPI clock, raised from inside the transaction.
//
// WHAT THE DEFAULT COSTS. Measured on an NM-CYD-C5: a full 320x240 push takes
// 82.2 ms, which is 0.343 ms per row and an effective 14.9 Mbit/s. Splitting
// that budget showed the CPU is barely in it -- the LUT conversion is 0.011 ms
// per row and all sixteen SPI_W register writes together are 0.012 ms (75 ns
// each) -- so 93% of the time is spent waiting for the wire.
//
// WHY IT IS SLOW, from the C5 TRM rather than by experiment. Ch.33.7 gives
// f_SPI = f_clk_spi_mst / ((SPI_CLKCNT_N + 1)(SPI_CLKDIV_PRE + 1)), and
// PCR_SPI2_CLKM_SEL (ch.9) defaults to XTAL_CLK, which is 48 MHz on this chip.
// The bus comes up at N=2: 48/3 = 16 MHz, which is exactly the 14.9 Mbit/s
// measured. Setting SPI_CLK_EQU_SYSCLK instead takes the module clock
// undivided.
//
// WHY IT HAS TO BE HERE, rather than in the board's user setup. SPI_FREQUENCY
// genuinely does nothing on this path: TFT_eSPI's begin_tft_write() calls
// spi.beginTransaction(SPISettings(SPI_FREQUENCY, ..)), which REWRITES
// SPI_CLOCK_REG -- so a divisor set before tft.startWrite() is overwritten
// before a single pixel moves. Built at 20, 40 and 80 MHz the register came
// back 0x00002001 every time. Set inside the transaction, it holds, and the
// next beginTransaction anywhere else (touch, SD) restores its own setting, so
// nothing outside this push is affected.
//
// MEASURED, same board, same frame, divisor set here:
//     N=3  12 MHz  107.9 ms   9.3 fps
//     N=2  16 MHz   82.2 ms  12.2 fps   <- the default
//     N=1  24 MHz   56.6 ms  17.7 fps
//     N=0  48 MHz   30.9 ms  32.4 fps   <- this
// Linear in the divisor, which is the proof that the wire was the ceiling.
//
// If a panel ever turns out not to like 48 MHz -- the symptom is torn or
// speckled rows, not a blank screen -- build with -DSQW_C5_SPI_DIV=1 for
// 24 MHz. Do not raise it further: 0 is already the undivided module clock.
// GOING FURTHER THAN THE DIVIDER: the module clock's SOURCE.
// PCR_SPI2_CLKM_CONF_REG (soc/pcr_reg.h, TRM ch.9) selects it at bits [21:20]
// -- 0 = XTAL_CLK, which is the 48 MHz default and the ceiling everything
// above runs into, 1 = PLL_F160M_CLK -- with an 8-bit divider at [19:12].
// PLL_F160M over two is an 80 MHz module clock, and undivided that is 80 MHz
// on the wire. Measured on the same frame: 20.5 ms, 48.8 fps, 60.0 Mbit/s,
// against 82.2 ms and 12.2 fps as shipped. Two different routes to 80 MHz
// (PLL/2 with N=0, and PLL/1 with N=1) gave identical times, which is the
// cross-check that the number is real.
//
// THE SOURCE IS RESTORED BEFORE THIS FUNCTION RETURNS, and that is not
// tidiness. PCR_SPI2_CLKM_SEL is global to SPI2, and on this board the
// XPT2046 touch controller and the SD card are on that same peripheral.
// Arduino's beginTransaction() works out its divisors believing the source is
// the crystal, so leaving the PLL selected would silently run every later
// transaction at 3.3x its requested frequency -- touch at 8 MHz against a
// rated 2.5 MHz, and an SD card at 13 MHz instead of 4. Nothing would report
// an error; touch would just start missing presses. Raised here, restored
// here, and only ever while this file owns the bus.

// ---- the wire by DMA: step one of overlapping the push with the drawing --
// On this chip the push is 20 ms of a 50 ms frame, and the register push
// above spends it SPINNING: 93% of the time is the wire (quietradio's
// measurement), and the one core this chip has stands and watches it. The
// plan is to hand the wire to the DMA engine and draw the next frame while it
// runs. This is the first step, and it changes the frame rate by nothing: the
// same rows go out, by DMA, with the CPU still waiting on each chunk -- so
// that the only question it answers is "does the driver's DMA path put the
// right picture on this panel". Eight rows at a time through two bounce
// buffers in internal RAM (DMA cannot read the frame, which is in PSRAM):
// one converts while the other is on the wire. Then the push moves to a
// task of its own and the waiting goes to the drawing (step two).
//
// -DSQW_C5_DMA=0 is the register push, unchanged.
//
// The Freenove S3 takes this same route, and only this route: the S3 has no
// register push to fall back on (frame_push.h), so a driver that will not
// start hands the frame back to pushSprite().
#ifndef SQW_C5_DMA
#define SQW_C5_DMA 1
#endif
#if (defined(NM_CYD_C5) && SQW_C5_DMA) || SQW_PUSH_DMA_ONLY
#define SQW_PUSH_DMA 1
#else
#define SQW_PUSH_DMA 0
#endif
#if SQW_PUSH_DMA
// Set by busWant(), cleared when the waiter takes the lock; read by the SPI
// push (pushRowsDma) to step aside mid-frame. Here, not beside that push,
// because the QSPI board has no such push and still defines busWant().
static volatile bool s_busWanted = false;
// Whether the panel's device holds the IDF driver's bus (a frame in flight;
// on the T-Deck and the Freenove S3, always, once the first frame has gone).
// Same reason as above.
static volatile bool s_pushHolds = false;   // the panel's device holds the driver's bus (a frame in flight)
static uint16_t* s_bounce[2] = { nullptr, nullptr };
static int32_t   s_bounceW  = 0;
static int8_t    s_dmaState = 0;             // 0 untried, 1 on, -1 not available
#if defined(NM_CYD_C5)
// Four on the C5 boards: the two buffers then take 5 KB of internal memory, not
// 10, and those boards have the least to spare (the radio library that fixed the
// beacon crash took 4.4 KB of it, 2026-12-29).
static const int32_t CHUNK_ROWS = 4;
#else
static const int32_t CHUNK_ROWS = 8;
#endif

#if SQW_PUSH_QSPI
// Panel rows a chunk: 32 x 320 x 2 bytes, 20 KB a buffer. Wider than the SPI
// boards' eight because in landscape a chunk of panel rows is a run of 32
// logical COLUMNS, and 32 bytes of a logical row is one cache line of the
// frame in PSRAM -- one fetch per logical row per chunk instead of one per
// pixel, which is the difference between a push and a crawl.
static const int32_t QSPI_CHUNK_ROWS = 32;

static bool pushDma(TFT_eSPI&, int32_t) {
    if (s_dmaState) return s_dmaState > 0;
    s_dmaState = -1;
    if (!QspiPanel::ready()) { Serial.println("[push] QSPI: the panel never came up"); return false; }
    for (int k = 0; k < 2; k++)
        s_bounce[k] = (uint16_t*)heap_caps_malloc((size_t)QspiPanel::PANEL_W * QSPI_CHUNK_ROWS * sizeof(uint16_t),
                                                  MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_bounce[0] || !s_bounce[1]) { Serial.println("[push] QSPI: no room for the bounce buffers"); return false; }
    s_dmaState = 1;
    Serial.printf("[push] QSPI on: %d-row chunks of %u bytes, heap %lu\n",
                  (int)QSPI_CHUNK_ROWS, (unsigned)(QspiPanel::PANEL_W * QSPI_CHUNK_ROWS * 2), (unsigned long)ESP.getFreeHeap());
    return true;
}

#if defined(WS_S3_AMOLED175)
// Logical rows [r0, r1) of the 240x240 frame, scaled up by NUM/DEN and centred
// on the round panel (ws_s3_amoled175_board.h). Rotation is not a thing here:
// a square canvas in a round panel stays as it is. The span is whole physical
// rows, ROW_ALIGN logical rows at a time, so the window starts and ends on
// even coordinates; each physical row takes the logical row it falls in (and
// each column likewise through xmap), nearest neighbour, through the same
// RGB332 -> wire colour table as every other board.
static void pushSpanQspi(const uint8_t* src, int32_t w, int32_t h, uint8_t rot, int32_t r0, int32_t r1) {
    (void)h; (void)rot;
    using namespace WsAmoled;
    static uint8_t xmap[PHYS];
    static bool    xmapOk = false;
    if (!xmapOk) {
        for (int i = 0; i < PHYS; i++) xmap[i] = (uint8_t)(i * DEN / NUM);
        xmapOk = true;
    }
    const int32_t py0 = logicalToPhys((int)r0), py1 = logicalToPhys((int)r1) - 1;
    QspiPanel::setWindow((int16_t)ORIGIN, (int16_t)py0, (int16_t)(ORIGIN + PHYS - 1), (int16_t)py1);
    bool first = true;
    int  k = 0;
    for (int32_t py = py0; py <= py1; py += QSPI_CHUNK_ROWS, k++) {
        const int32_t left = py1 - py + 1;
        const int32_t n = left < QSPI_CHUNK_ROWS ? left : QSPI_CHUNK_ROWS;
        uint16_t* b = s_bounce[k & 1];
        for (int32_t i = 0; i < n; i++) {
            const int32_t ly = (py + i - ORIGIN) * DEN / NUM;
            const uint8_t* s = src + (size_t)ly * (size_t)w;
            uint16_t* d = b + i * PHYS;
            for (int32_t x = 0; x < PHYS; x++) d[x] = s_lut[s[xmap[x]]];
        }
        QspiPanel::queuePixels(b, (size_t)n * (size_t)PHYS, first);
        first = false;
    }
    QspiPanel::wait();
}
#else
// Logical rows [r0, r1) of a w x h frame in rotation `rot`, to the panel.
// The panel is addressed in its own portrait frame, so a span of logical
// rows is a band of panel rows in portrait and a band of panel COLUMNS in
// landscape; the window is set once and the band streams out in chunks of
// panel rows, each converted from the 8-bit frame as it goes. The mapping is
// touch_fit.h's screenToNative, the same one QspiTFT::toPanel() uses for
// rectangles, so a tap lands where the pixel went in all four rotations.
// The film into a chunk pushSpanQspi has just converted: panel rows
// [py, py + n), panel columns from px0, for logical rows [r0, r1).
static void filmPatchQspi(uint16_t* b, const uint8_t* src, int32_t w, uint8_t rot, int32_t r0, int32_t r1,
                          int32_t py, int32_t n, int32_t px0, int32_t wOut) {
#if SQW_FILM16
    const Film16& f = s_film;
    if (!f.pix) return;
    const int32_t PW = QspiPanel::PANEL_W, PH = QspiPanel::PANEL_H;
    const uint8_t r = rot & 3;
    for (int32_t i = 0; i < n; i++) {
        const int32_t pr = py + i;
        uint16_t* d = b + (size_t)i * wOut;
        if (r == 0 || r == 2) {
            const int32_t ly = r == 0 ? pr : PH - 1 - pr;
            const int32_t fy = ly - f.y0;
            if (fy < 0 || fy >= f.dh) continue;
            const uint8_t* s = src + (size_t)ly * w;
            const uint16_t* srow = f.pix + (size_t)s_filmRow[fy] * f.sw;
            for (int32_t fx = 0; fx < f.dw; fx++) {
                const int32_t lx = f.x0 + fx;
                if (lx < 0 || lx >= w || s[lx] != FILM_KEY) continue;
                d[r == 0 ? lx : w - 1 - lx] = srow[s_filmCol[fx]];
            }
        } else {
            const int32_t lx = r == 1 ? pr : w - 1 - pr;
            const int32_t fx = lx - f.x0;
            if (fx < 0 || fx >= f.dw) continue;
            const int16_t sc = s_filmCol[fx];
            const int32_t a = r0 > f.y0 ? r0 : f.y0, e = r1 < f.y0 + f.dh ? r1 : f.y0 + f.dh;
            for (int32_t ly = a; ly < e; ly++) {
                if (src[(size_t)ly * w + lx] != FILM_KEY) continue;
                d[(r == 1 ? PW - 1 - ly : ly) - px0] = f.pix[(size_t)s_filmRow[ly - f.y0] * f.sw + sc];
            }
        }
    }
#else
    (void)b; (void)src; (void)w; (void)rot; (void)r0; (void)r1; (void)py; (void)n; (void)px0; (void)wOut;
#endif
}
static void pushSpanQspi(const uint8_t* src, int32_t w, int32_t h, uint8_t rot, int32_t r0, int32_t r1) {
#if defined(WS_S3_35B)
    // The AXS15231B takes no windows over QSPI: it ignores column and row
    // addresses and treats memory write as one running stream, so a band, or
    // in landscape a strip of columns, lands on the wrong rows (the top half
    // refreshing slowly and echoed into the bottom half, seen on a real
    // 3.5B). Espressif's driver for it: "continuous full-frame transfers,
    // one bitmap or consecutive full-width strips, top to bottom". So every
    // push is the whole frame, whatever span was asked for.
    r0 = 0; r1 = h;
#else
    (void)h;
#endif
    const int32_t W = QspiPanel::PANEL_W, H = QspiPanel::PANEL_H;
    int32_t px0, py0, px1, py1;
    switch (rot & 3) {
        case 0:  px0 = 0;      px1 = w - 1;      py0 = r0;     py1 = r1 - 1;     break;
        case 1:  px0 = W - r1; px1 = W - 1 - r0; py0 = 0;      py1 = w - 1;      break;
        case 2:  px0 = 0;      px1 = w - 1;      py0 = H - r1; py1 = H - 1 - r0; break;
        default: px0 = r0;     px1 = r1 - 1;     py0 = 0;      py1 = w - 1;      break;
    }
    QspiPanel::setWindow((int16_t)px0, (int16_t)py0, (int16_t)px1, (int16_t)py1);
    const int32_t wOut = px1 - px0 + 1;
    bool first = true;
    int  k = 0;
    for (int32_t py = py0; py <= py1; py += QSPI_CHUNK_ROWS, k++) {
        const int32_t left = py1 - py + 1;
        const int32_t n = left < QSPI_CHUNK_ROWS ? left : QSPI_CHUNK_ROWS;
        uint16_t* b = s_bounce[k & 1];
        switch (rot & 3) {
            case 0:
                for (int32_t i = 0; i < n; i++) {
                    const uint8_t* s = src + (size_t)(py + i) * (size_t)w;
                    uint16_t* d = b + i * wOut;
                    for (int32_t x = 0; x < wOut; x++) d[x] = s_lut[s[x]];
                }
                break;
            case 2:
                for (int32_t i = 0; i < n; i++) {
                    const uint8_t* s = src + (size_t)(H - 1 - (py + i)) * (size_t)w;
                    uint16_t* d = b + i * wOut;
                    for (int32_t x = 0; x < wOut; x++) d[x] = s_lut[s[w - 1 - x]];
                }
                break;
            case 1:
                // Panel row py+i is logical column py+i; panel column px is
                // logical row W-1-px. One cache line of each logical row.
                for (int32_t ly = r0; ly < r1; ly++) {
                    const uint8_t* s = src + (size_t)ly * (size_t)w + py;
                    uint16_t* d = b + ((W - 1 - ly) - px0);
                    for (int32_t i = 0; i < n; i++) d[i * wOut] = s_lut[s[i]];
                }
                break;
            default:
                // Panel row py+i is logical column w-1-(py+i); panel column
                // px is logical row px.
                for (int32_t ly = r0; ly < r1; ly++) {
                    const uint8_t* s = src + (size_t)ly * (size_t)w + (w - 1 - py);
                    uint16_t* d = b + (ly - px0);
                    for (int32_t i = 0; i < n; i++) d[i * wOut] = s_lut[s[-i]];
                }
                break;
        }
        filmPatchQspi(b, src, w, rot, r0, r1, py, n, px0, wOut);
        QspiPanel::queuePixels(b, (size_t)n * (size_t)wOut, first);
        first = false;
    }
    QspiPanel::wait();
}
#endif  // WS_S3_AMOLED175
#else

static bool pushDma(TFT_eSPI& tft, int32_t w) {
    if (s_dmaState) return s_dmaState > 0 && s_bounceW == w;
    s_dmaState = -1;
    for (int k = 0; k < 2; k++)
        s_bounce[k] = (uint16_t*)heap_caps_malloc((size_t)w * CHUNK_ROWS * sizeof(uint16_t),
                                                  MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_bounce[0] || !s_bounce[1]) {
        Serial.println("[push] DMA: no room for the bounce buffers; the plain push stays");
        return false;
    }
    // initDMA() says no when it has already been done -- which it has on the
    // T-Deck, whose LoRa radio shares this bus and set it up first.
    if (!tft.initDMA(false) && !tft.DMA_Enabled) {
        Serial.println("[push] DMA: the driver would not start; the plain push stays");
        return false;
    }
    tft.setSwapBytes(false);                 // the table is already in wire order
#if defined(MEOWKIT)
    // initDMA() set the bus up again, and the MeowKit's panel is selected for
    // good, so any edge that cost it went straight in as a stray bit: every
    // frame after it arrived out of step, a black screen behind a working
    // backlight (seen 2026-11-29). A CS high-low resets the panel's serial
    // input, as every transfer does on the boards whose CS is a GPIO.
    MeowKit::panelResync();
#endif
    s_bounceW  = w;
    s_dmaState = 1;
    Serial.printf("[push] DMA on: %d-row chunks of %u bytes, heap %lu\n",
                  (int)CHUNK_ROWS, (unsigned)(w * CHUNK_ROWS * 2), (unsigned long)ESP.getFreeHeap());
    return true;
}

// `rows` rows of `w` pixels from p, the window already set.
//
// DIAG: the first attempt, through the library's pushPixelsDMA (queued,
// interrupt-driven), hung in its wait on the very first chunk, nothing
// printed. This pass goes through the driver's POLLING transmit instead --
// no interrupt, the driver spins on the hardware itself -- and says where it
// is, to tell "the transfer never starts" from "the interrupt never comes".
// Returns the rows sent. Fewer than asked when something else asked for the
// bus (busWant()): the chunk in flight finishes, the rest waits -- the caller
// steps aside and sets the window again for what is left. A LoRa radio on
// this bus has a preamble to catch, and the ~30 ms of a whole frame was too
// long to wait (the T-Deck heard MeshCore's preambles and missed every
// header, 2026-10-12); a chunk is about a millisecond.
#if defined(NM_CYD_C5)
static void dmaLetGo() {
    CLEAR_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), SPI_DMA_TX_ENA | SPI_DMA_RX_ENA);
    SET_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), SPI_BUF_AFIFO_RST | SPI_DMA_AFIFO_RST);
    CLEAR_PERI_REG_MASK(SPI_DMA_CONF_REG(SPI_PORT), SPI_BUF_AFIFO_RST | SPI_DMA_AFIFO_RST);
    SQW_SPI_LATCH();
}
#endif
#if SQW_TILE_DMA
// ---- tiles by DMA ----
// The next piece is made ready while the one before is on the wire, also from
// one rectangle to the next; only the window has to wait for it.
#if defined(SQW_C5_DMA_HZ)
static const uint32_t WIRE_MHZ = SQW_C5_DMA_HZ / 1000000;
#else
static const uint32_t WIRE_MHZ = SPI_FREQUENCY / 1000000;
#endif
static spi_transaction_t s_tileTr[2];
static uint8_t  s_tileK = 0;
static bool     s_tileOut = false;                        // one is on the wire
static uint32_t s_tileEnds = 0;                           // and will be off it then
static void tileIn(bool registers) {
    if (s_tileOut) {
        spi_transaction_t* done = nullptr;
        spi_device_get_trans_result(dmaHAL, &done, portMAX_DELAY);
        s_tileOut = false;
    }
#if defined(NM_CYD_C5)
    if (registers) dmaLetGo();                            // before the library writes one again
#else
    (void)registers;
#endif
}
static inline uint32_t wireAt() {
    const uint32_t t = micros();
    return s_tileOut && (int32_t)(s_tileEnds - t) > 0 ? s_tileEnds : t;
}
static void rectOut(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t across, int32_t down) {
    const int32_t px = tx * TILE_W, pw = across * TILE_W, most = s_bounceW * CHUNK_ROWS / pw;
    int32_t py = ty * TILE_H, rows = down * TILE_H;
    const uint8_t* p = src + (size_t)py * w + px;
    for (bool first = true; rows > 0 && s_dmaState > 0; first = false) {
        const int32_t n = rows < most ? rows : most;
        uint16_t* const b = s_bounce[s_tileK & 1];
        uint32_t* b4 = (uint32_t*)b;
        for (int32_t r = 0; r < n; r++) {
            const uint32_t* p4 = (const uint32_t*)(p + (size_t)r * w);
            for (int32_t i = 0; i < pw; i += 4) {
                const uint32_t v = *p4++;
                b4[0] = (uint32_t)s_lut[v & 0xff]         | ((uint32_t)s_lut[(v >> 8) & 0xff] << 16);
                b4[1] = (uint32_t)s_lut[(v >> 16) & 0xff] | ((uint32_t)s_lut[v >> 24] << 16);
                b4 += 2;
            }
        }
        filmPatchRows(b, p, w, py, n, px, pw);
        tileIn(first);
        if (first) tft.setAddrWindow(x + px, y + py, pw, rows);
        spi_transaction_t& t = s_tileTr[s_tileK & 1];
        memset(&t, 0, sizeof t);
        t.tx_buffer = b;
        t.length    = (size_t)n * pw * 16;
        s_tileEnds  = micros() + (uint32_t)t.length / WIRE_MHZ;
        if (spi_device_queue_trans(dmaHAL, &t, portMAX_DELAY) != ESP_OK) {
            Serial.println("[push] DMA queue failed; the plain push takes over");
            s_dmaState = -1;
            return;
        }
        s_tileOut = true; s_tileK++;
        p += (size_t)n * w; py += n; rows -= n;
    }
}
#else
static void busStepAside();   // below, with the bus mutex it hands over
static int32_t pushRowsDma(TFT_eSPI& tft, const uint8_t* p, int32_t w, int32_t rows, int32_t ly) {
    (void)tft;
    int32_t pushed = 0;
    // Queued, interrupt-driven, and pipelined: this chunk converts into one
    // bounce buffer while the one before is on the wire from the other, and
    // the wait for each is a block, not a spin -- the task sleeping here is
    // what gives the drawing the core.
    static spi_transaction_t tr[2];
    int k = 0;
    bool inFlight = false;
    while (rows > 0) {
        const int32_t n  = rows < CHUNK_ROWS ? rows : CHUNK_ROWS;
        const uint32_t px = (uint32_t)n * (uint32_t)w;
        uint16_t* b = s_bounce[k & 1];
        // Four pixels per read: the source is PSRAM, where a byte costs the
        // same as a word, and this task shares the one core with the
        // drawing, so every cycle here is a cycle the frame does not get.
        // Rows are a multiple of four pixels and word-aligned (rowHash
        // relies on the same), so px is too.
        {
            const uint32_t* p4 = (const uint32_t*)p;
            uint32_t*       b4 = (uint32_t*)b;
            for (uint32_t i = 0; i < px; i += 4) {
                const uint32_t v = *p4++;
                b4[0] = (uint32_t)s_lut[v & 0xff]         | ((uint32_t)s_lut[(v >> 8) & 0xff] << 16);
                b4[1] = (uint32_t)s_lut[(v >> 16) & 0xff] | ((uint32_t)s_lut[v >> 24] << 16);
                b4 += 2;
            }
        }
        filmPatchRows(b, p, w, ly, n);
        if (inFlight) {
            spi_transaction_t* done = nullptr;
            spi_device_get_trans_result(dmaHAL, &done, portMAX_DELAY);
        }
        spi_transaction_t& t = tr[k & 1];
        memset(&t, 0, sizeof t);
        t.tx_buffer = b;
        t.length    = px * 16;
        const esp_err_t r = spi_device_queue_trans(dmaHAL, &t, portMAX_DELAY);
        if (r != ESP_OK) {
            Serial.printf("[push] DMA queue failed: %d; the register push takes over\n", (int)r);
            s_dmaState = -1;
            inFlight = false;
            break;
        }
        inFlight = true;
        p += px;
        rows -= n;
        pushed += n;
        ly += n;
        k++;
        if (s_busWanted && rows > 0) break;   // the radio is waiting: let it in after this chunk
    }
    if (inFlight) { spi_transaction_t* done = nullptr; spi_device_get_trans_result(dmaHAL, &done, portMAX_DELAY); }
#if defined(NM_CYD_C5)
    // Back to CPU mode before the library writes a register again. The
    // driver leaves the engine's DMA enables set, and a register-fed
    // transfer with DMA_TX_ENA on waits for descriptors that never come:
    // that was the hang after the first chunk (2026-10-02).
    dmaLetGo();
#endif
    // On the S3 the library's own post-transfer callback (dma_end_callback in
    // its S3 processor port) clears SPI_DMA_CONF_REG after every transaction,
    // so its register-fed writes work again without any help from here.
    return pushed;
}
#endif  // SQW_TILE_DMA
#endif  // !SQW_PUSH_QSPI
#endif  // SQW_PUSH_DMA

#if defined(NM_CYD_C5)

// 0 selects the undivided module clock; 1..63 divide it by N+1.
#ifndef SQW_C5_SPI_DIV
#define SQW_C5_SPI_DIV 0
#endif
// 1 sources the module clock from PLL_F160M/2 (80 MHz) instead of the 48 MHz
// crystal. Set to 0 to stay on the crystal: still 3x stock, and the fallback
// if a panel turns out not to like 80 MHz. The symptom of too fast is torn or
// speckled rows, never a blank screen.
#ifndef SQW_C5_SPI_PLL
#define SQW_C5_SPI_PLL 1
#endif

static inline uint32_t sqwC5SpiClockRaise() {
    const uint32_t pcr = READ_PERI_REG(PCR_SPI2_CLKM_CONF_REG);
#if SQW_C5_SPI_PLL
    WRITE_PERI_REG(PCR_SPI2_CLKM_CONF_REG,
                   (pcr & ~(0x3u << 20) & ~(0xFFu << 12)) | (1u << 20) | (1u << 12));
#endif
#if SQW_C5_SPI_DIV == 0
    WRITE_PERI_REG(SPI_CLOCK_REG(SPI_PORT), 1u << 31);   // SPI_CLK_EQU_SYSCLK
#else
    WRITE_PERI_REG(SPI_CLOCK_REG(SPI_PORT),
                   (((uint32_t)SQW_C5_SPI_DIV & 0x3F) << 12) |
                   ((((uint32_t)SQW_C5_SPI_DIV / 2) & 0x3F) << 6) |
                   ((uint32_t)SQW_C5_SPI_DIV & 0x3F));
#endif
    SQW_SPI_LATCH();
    return pcr;
}

static inline void sqwC5SpiClockRestore(uint32_t pcr) {
#if SQW_C5_SPI_PLL
    WRITE_PERI_REG(PCR_SPI2_CLKM_CONF_REG, pcr);
#else
    (void)pcr;
#endif
}

#if SQW_PUSH_DMA
// ---- a strip at a time (SPECTRUM) ----
static bool     s_stripBus = false, s_stripOut = false;      // the bus is ours; a strip is on the wire
static uint32_t s_stripPcr = 0;
static void stripIn() {
    if (!s_stripOut) return;
    spi_transaction_t* done = nullptr;
    spi_device_get_trans_result(dmaHAL, &done, portMAX_DELAY);
    dmaLetGo();
    s_stripOut = false;
}
bool stripSend(TFT_eSPI& tft, int32_t x, int32_t y, int32_t w, int32_t n, const uint16_t* px) {
    // Out of the chip's own memory only: the driver would copy anything else,
    // and has nowhere to put it.
    if (!esp_ptr_dma_capable(px) || (!tft.DMA_Enabled && !tft.initDMA(false))) { stripWait(tft); return false; }
    stripIn();
    if (!s_stripBus) {
        // In the order a frame does it: see pushNow() for the why of each.
        tft.startWrite();
        s_stripPcr = sqwC5SpiClockRaise();
        spi_device_acquire_bus(dmaHAL, portMAX_DELAY);
        s_stripBus = true;
    }
    tft.setAddrWindow(x, y, w, n);
    static spi_transaction_t t;
    memset(&t, 0, sizeof t);
    t.tx_buffer = px;
    t.length    = (size_t)w * n * 16;
    s_stripOut = spi_device_queue_trans(dmaHAL, &t, portMAX_DELAY) == ESP_OK;
    if (!s_stripOut) stripWait(tft);
    return s_stripOut;
}
void stripWait(TFT_eSPI& tft) {
    stripIn();
    if (!s_stripBus) return;
    s_stripBus = false;
    spi_device_release_bus(dmaHAL);
    sqwC5SpiClockRestore(s_stripPcr);
    tft.endWrite();
}
#endif

#endif

#if SQW_PUSH_BEAM
// ---- round the refresh ----
// The panel redraws the glass line by line, along its long side, about 58 times
// a second. What is sent while that line goes through it shows half of the old
// picture and half of the new: a tear. There is no memory here for a picture of
// the whole screen, and none is needed. The changed squares are taken as
// things, squares that touch, and a thing goes out when the refresh is not in
// it: at once when the refresh is far enough off, or else from the line just
// passed, close behind it. Things apart from each other need not agree; nobody
// can see that one star moved a sixtieth of a second before another.
//
// Counted on films of NEWSROOM, 2026-12-29, a frame sent top to bottom had 5 to
// 59 torn dots, and nearly every frame of the ads and movies a tear to be seen.
// This way it is 0 to 1, for one to four milliseconds of standing and waiting.
static int    (*s_line)() = nullptr;
static uint32_t s_lap = 0;                               // us from one refresh to the next
static uint32_t s_patience = SQW_TILE_DMA ? 14000 : 9000;   // us a push may stand and wait, all told (in a task of its own it costs little)
static const int32_t BEAM_LINES = MAX_ROWS + 4, BEAM_LEAD = 16;   // four are not seen; how far off is off
#if SQW_TILE_DMA
static const uint32_t TILE_US = 2048 / WIRE_MHZ + 1, WINDOW_US =   // both measured on the boards
#if defined(NM_CYD_C5)
    60;
#else
    40;
#endif
#elif defined(SPI_FREQUENCY)
static const uint32_t TILE_US = 2048 / (SPI_FREQUENCY / 1000000) + 1, WINDOW_US = 10;
#else
static const uint32_t TILE_US = 27, WINDOW_US = 10;
#endif
// The most slices there are across the refresh's way: the 2.8" ones upright have forty blocks.
static const int32_t SLICES = SQW_TILE_DMA ? 40 : 32;

bool beamBegin(int (*line)()) {
    uint32_t sum = 0;
    for (int i = 0; i < 3; i++) {
        const int a = line(); const uint32_t t = micros(); delay(6);
        const int b = line(); const uint32_t us = micros() - t;
        const int went = (b - a + BEAM_LINES) % BEAM_LINES;
        const uint32_t lap = went ? us * BEAM_LINES / went : 0;
        if (a >= BEAM_LINES || b >= BEAM_LINES || lap < 7500 || lap > 25000) { Serial.println("[push] the panel does not say where its refresh is"); return false; }
        sum += lap;
    }
    s_lap = sum / 3; s_line = line;
    Serial.printf("[push] no tearing: the panel refreshes every %u us\n", (unsigned)s_lap);
    return true;
}

namespace {
struct Beam {
    TFT_eSPI& tft; const uint8_t* src; int32_t w, x, y;
    bool lie, back; int32_t n, per, base;                // slices across the refresh's way, `per` lines each
    uint32_t since, at;                                  // when it was asked, and where it was (us into the refresh)
    uint32_t left[SLICES], thing[SLICES], best[SLICES];  // a bit for each square of a slice
    uint32_t patience;

    uint32_t now() const { return (at + (wireAt() - since)) % s_lap; }
    int32_t  comes(int32_t i) const { return (base + i * per) * (int32_t)s_lap / BEAM_LINES; }          // the refresh reaches slice i
    int32_t  gone(int32_t i) const { return comes(i + 1) + BEAM_LEAD * (int32_t)s_lap / BEAM_LINES; }   // and is well past it
    static uint32_t cost(uint32_t m) { return __builtin_popcount(m) * TILE_US + __builtin_popcount(m & ~(m << 1)) * WINDOW_US; }

    // The first thing left in `from`, into `thing`; its slices a to e.
    void pick(const uint32_t* from, int32_t& a, int32_t& e) {
        memset(thing, 0, sizeof thing);
        for (a = 0; !from[a]; a++) {}
        thing[a] = from[a] & (0u - from[a]); e = a;
        for (bool more = true; more;) {
            more = false;
            const auto grow = [&](int32_t i) {
                uint32_t m = thing[i] | (i > a ? thing[i - 1] : 0) | (i + 1 < n ? thing[i + 1] : 0), was;
                if (!m) return;
                do { was = m; m = (m | m << 1 | m >> 1) & from[i]; } while (m != (was & from[i]));
                if (m & ~thing[i]) { thing[i] |= m; more = true; if (i > e) e = i; }
            };
            for (int32_t i = a; i < n && i <= e + 1; i++) grow(i);
            for (int32_t i = e; i >= a; i--) grow(i);
        }
    }
    void send(int32_t i, uint32_t m) {
        const int32_t o = back ? n - 1 - i : i;
        while (m) {
            const int32_t r0 = __builtin_ctz(m), r1 = r0 + __builtin_ctz(~(m >> r0));
            m &= r1 > 31 ? 0u : ~0u << r1;
            rectOut(tft, src, w, x, y, lie ? o : r0, lie ? r0 : o, lie ? 1 : r1 - r0, lie ? r1 - r0 : 1);
        }
    }
    // One thing, begun when the refresh is at t0: how long it would have to stand and
    // wait (go = false; `late` if the next refresh would catch it all the same), or out it goes.
    int32_t run(const uint32_t* m, int32_t a, int32_t e, int32_t t0, bool go, bool wait, bool& late) {
        const uint32_t began = wireAt();
        int32_t all = 0; for (int32_t i = a; i <= e; i++) all += cost(m[i]);
        // Done before the refresh is there, this one or, once it is past, the next?
        const int32_t until = comes(a) > t0 ? comes(a) - t0 : t0 >= gone(e) ? (int32_t)s_lap - t0 + comes(a) : 0;
        const bool free = until > all + 60;
        late = false;
        if (!go && free) return 0;
        int32_t on = a; while (on <= e && gone(on) <= t0) on++;   // the first it has not passed
        int32_t before = a, stood = 0, t = 0; const int32_t passed = on;
        if (free) { before = passed; on = a; }
        while (on <= e || before < passed) {
            if (go) t = (int32_t)(wireAt() - began);
            int32_t i;
            if (on <= e && (free || t0 + t >= gone(on))) i = on++;
            else if (before < passed) i = before++;                // behind it there is time
            else {
                const int32_t more = gone(on) - t0 - t;
                stood += more; t += more;
                if (go && wait) stand(began, t);
                i = on++;
            }
            if (go) { send(i, m[i]); continue; }
            t += (int32_t)cost(m[i]);
            if (i < passed && !free && t > (int32_t)s_lap - t0 + comes(i)) late = true;
        }
        return stood;
    }
#if SQW_TILE_DMA
    // Asleep, the drawing has the core; the last stretch awake, to be on time.
    static void stand(uint32_t since, int32_t us) {
        static SemaphoreHandle_t up = nullptr; static esp_timer_handle_t clock = nullptr;
        if (!clock) {
            up = xSemaphoreCreateBinary();
            esp_timer_create_args_t a = {}; a.callback = [](void*) { xSemaphoreGive(up); }; a.name = "beam";
            if (!up || esp_timer_create(&a, &clock) != ESP_OK) clock = nullptr;
        }
        const int32_t more = us - (int32_t)(micros() - since) - 60;
        if (clock && more > 100 && esp_timer_start_once(clock, more) == ESP_OK) xSemaphoreTake(up, pdMS_TO_TICKS(40));
        while ((int32_t)(micros() - since) < us) {}
    }
#else
    static void stand(uint32_t since, int32_t us) {
        while ((int32_t)(micros() - since) < us - 1200) delay(1);
        while ((int32_t)(micros() - since) < us) {}
    }
#endif
    // So much of it that it has to begin with the refresh: how long until the next.
    int32_t next(int32_t a, int32_t t0) const { return (int32_t)s_lap - t0 + comes(a) + 100; }
    int32_t waits(int32_t a, int32_t e) {
        const int32_t t0 = (int32_t)now(); bool late;
        const int32_t w = run(thing, a, e, t0, false, false, late);
        return late ? next(a, t0) + run(thing, a, e, comes(a) + 100, false, false, late) : w;
    }
    void out(const uint32_t* m, int32_t a, int32_t e, bool wait) {
        int32_t t0 = (int32_t)now(); bool late = false;
        if (wait) run(m, a, e, t0, false, false, late);
        if (late) { stand(micros(), next(a, t0)); t0 = comes(a) + 100; }
        run(m, a, e, t0, true, wait, late);
        for (int32_t i = a; i <= e; i++) left[i] &= ~m[i];
    }
    void all() {
        for (;;) {
            uint32_t todo[SLICES]; bool any = false; int32_t least = 0x7fffffff, ba = 0, be = 0;
            memcpy(todo, left, sizeof todo);
            for (;;) {
                int32_t i = 0; while (i < n && !todo[i]) i++;
                if (i == n) break;
                int32_t a, e; pick(todo, a, e); any = true;
                for (i = a; i <= e; i++) todo[i] &= ~thing[i];
                const int32_t w = waits(a, e);
                if (w < 40) out(thing, a, e, true);
                else if (w < least) { least = w; ba = a; be = e; memcpy(best, thing, sizeof best); }
            }
            if (!any) return;
            if (least == 0x7fffffff) continue;
            const bool wait = (uint32_t)least <= patience;
            if (wait) patience -= least;
            out(best, ba, be, wait);
        }
    }
};
}
// The changed squares of a frame, `mask` as nextTileRect() has it.
static void pushRound(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t x, int32_t y, const uint32_t* mask, int32_t blocks, int32_t tw, int at) {
    Beam v = { tft, src, w, x, y, w == MAX_ROWS, tft.getRotation() >= 2, 0, 0, 0, micros(), (uint32_t)at * s_lap / BEAM_LINES, {}, {}, {}, s_patience };
    v.n = v.lie ? tw : blocks; v.per = v.lie ? TILE_W : TILE_H;
    v.base = v.lie ? x : y; if (v.back) v.base = MAX_ROWS - v.base - v.n * v.per;
    for (int32_t r = 0; r < blocks; r++) {
        if (!v.lie) { v.left[v.back ? blocks - 1 - r : r] = mask[r]; continue; }
        for (uint32_t m = mask[r]; m; m &= m - 1) { const int32_t t = __builtin_ctz(m); v.left[v.back ? tw - 1 - t : t] |= 1u << r; }
    }
    v.all();
}
#endif

#if SQW_PUSH_TILES
// The bus for a whole frame, and back.
#if SQW_TILE_DMA
#if defined(NM_CYD_C5)
static uint32_t s_tilePcr = 0;
#endif
static void wireOpen(TFT_eSPI& tft) {          // each step for the reason the other DMA push, below, gives
    tft.startWrite();
#if defined(NM_CYD_C5)
    s_tilePcr = sqwC5SpiClockRaise();
#endif
    if (!s_pushHolds) { spi_device_acquire_bus(dmaHAL, portMAX_DELAY); s_pushHolds = true; }
}
static void wireShut(TFT_eSPI& tft) {
    tileIn(true);
#if defined(NM_CYD_C5)
    s_pushHolds = false; spi_device_release_bus(dmaHAL);
    sqwC5SpiClockRestore(s_tilePcr);
#endif
    tft.endWrite();
}
#else
static inline void wireOpen(TFT_eSPI& tft) { tft.startWrite(); }
static inline void wireShut(TFT_eSPI& tft) { tft.endWrite(); }
#endif

// Hash every tile, send the ones that changed.
static bool pushNow(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!s_ready || !s_enabled || !src) return false;
    const int32_t tw = w / TILE_W, blocks = h / TILE_H, first = y / TILE_H;
    if (w <= 0 || h <= 0 || y < 0 || tw > 31 || (w % TILE_W) || (h % TILE_H) || (y % TILE_H) ||
        first + blocks > 64 || (first + blocks) * tw > TILES) return false;
#if SQW_TILE_DMA
    if (!pushDma(tft, MAX_ROWS)) return false;
#endif
    if (s_validW != w) { s_validW = w; s_stale = ~0ull; }   // a rotation: the tiles are other tiles now

    SQW_PUSH_CLOCK(tHash);
    static uint32_t mask[MAX_ROWS / TILE_H];
    const uint32_t all = (1u << tw) - 1;
#if SQW_PUSH_BEAM
    const bool round = s_line && blocks <= (w == MAX_ROWS ? 32 : SLICES);
#else
    const bool round = false;
#endif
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
        // (Round the refresh those come after the rest: they would only tie things together.)
        m |= filmTiles(first + b) & all;                    // it goes every frame: the key never changes
        const bool most = !round && __builtin_popcount(m) * 4 > tw * 3;
        mask[b] = most || (s_stale >> (first + b) & 1) ? all : m;
    }
    s_stale &= ~((blocks >= 64 ? ~0ull : (1ull << blocks) - 1) << first);
    // The safety net the 64th full frame used to be, without its 30 ms hitch:
    // half a block is sent again every push, down the panel and round, so
    // anything a missed invalidate() left behind is gone within three seconds.
    static int16_t next = 0;
    static uint8_t missed = 0;
    const int32_t nb = (next >> 1) - first;
    uint32_t again = 0;                                     // and those did not change: any time will do
    if (nb >= 0 && nb < blocks) {
        const uint32_t low = all >> (tw / 2);
        again = ((next & 1) ? all & ~low : low) & ~mask[nb];
        if (!round) mask[nb] |= again;
        if (++next >= 2 * (TILES / tw)) next = 0;
        missed = 0;
    } else if (++missed > 3) { next = (int16_t)(2 * first); missed = 0; }   // its band is not being drawn
    SQW_PUSH_CHARGE(s_hashUs, tHash);

    // Exactly what pushSprite() -> pushImage() does around its own loop: one
    // transaction, chip select held low, data/command left on data after each
    // window. The burst length is set after the window, whose commands use it.
    SQW_PUSH_CLOCK(tWire);
#if SQW_PUSH_BEAM
    if (round) {
        int32_t moved = 0; for (int32_t b = 0; b < blocks; b++) moved += __builtin_popcount(mask[b]);
        const int at = moved ? s_line() : 0;
        wireOpen(tft);
        if (moved) pushRound(tft, src, w, x, y, mask, blocks, tw, at);
        tiles = moved;
        // A new screen goes out whole: the squares that look unchanged after all the others.
        for (int32_t b = 0; b < blocks; b++) mask[b] = moved * 4 > blocks * tw * 3 ? all & ~mask[b] : 0;
        if (again) mask[nb] |= again;
    } else
#endif
    wireOpen(tft);
    TileRect r;
    for (int32_t at = 0; nextTileRect(mask, blocks, at, r);) {
        const int32_t across = r.x1 - r.x0, down = r.y1 - r.y0;
        rectOut(tft, src, w, x, y, r.x0, r.y0, across, down);
        tiles += across * down;
    }
    wireShut(tft);
    SQW_PUSH_CHARGE(s_wireUs, tWire);
    s_lastRows += (tiles * TILE_W * TILE_H + w - 1) / w;   // as whole rows' worth, for the [frame] line
    return true;
}
#else
static uint32_t gcd32(uint32_t a, uint32_t b) { while (b) { uint32_t t = a % b; a = b; b = t; } return a; }

static bool pushNow(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!s_ready || !s_enabled) return false;
    // Null when the sprite was never created, or was lost to a failed
    // re-create after a rotate. The caller's fallback handles it -- and
    // handles it by doing nothing, same as pushSprite() would.
    if (!src) return false;
    if (w <= 0 || h <= 0 || y < 0 || y + h > MAX_ROWS || (w & 3)) return false;
    const uint32_t total = (uint32_t)w * (uint32_t)h;
    if (total % PX_PER_BURST != 0) return false;

    // A span has to be whole bursts: 320 wide, any row is; 240 wide, two.
#if SQW_PUSH_QSPI
    // On the ST77922 a span of logical rows is a band of panel COLUMNS in
    // landscape, and the panel keeps its pixels in pairs: a window one
    // column wide, or starting on an odd column, came out as a smear across
    // the top of the screen (the title bar's rows, changing every frame).
    // Four rows at a time keeps every window even on both edges.
#if defined(WS_S3_AMOLED175)
    // Whole physical rows, even on both edges (ws_s3_amoled175_board.h).
    const int32_t align = WsAmoled::ROW_ALIGN;
    if (w != WsAmoled::LOGICAL) return false;
#else
    const int32_t align = 4;
#endif
#else
    const int32_t align = (int32_t)(PX_PER_BURST / gcd32((uint32_t)w, PX_PER_BURST));
#endif

    // A frame is every band of it, so the periodic full refresh counts pushes
    // rather than frames: 64 pushes is 64 frames on one band and 32 on two.
    const bool full = !s_valid || s_validW != w || s_validH != h || (s_frameNo % 64) == 0;
    s_frameNo++;

    // Hash every row, and mark the ones to send. Full: all of them.
    static bool changed[MAX_ROWS];
    int32_t nChanged = 0;
    SQW_PUSH_CLOCK(tHash);
    for (int32_t r = 0; r < h; r++) {
        const uint32_t hv = rowHash(src + (size_t)r * (size_t)w, w);
        changed[r] = full || hv != s_rowHash[y + r] || filmRow(y + r);   // the film's rows go every frame: the key never changes
#if defined(NM_CYD_C5) && SQW_C5_FLIP_DIAG
        if (s_valid && hv != s_rowHash[y + r] && hv == s_rowHash2[y + r]) s_flipRows++;
        s_rowHash2[y + r] = s_rowHash[y + r];
#endif
        s_rowHash[y + r] = hv;
        if (changed[r]) nChanged++;
    }
#if defined(NM_CYD_C5) && SQW_C5_FLIP_DIAG
    if (++s_flipFrames == 300) {
        Serial.printf("[push] rows that went A,B,A in 300 frames: %lu%s\n", (unsigned long)s_flipRows,
                      s_flipRows ? "  <-- a screen may be drawing on the frame before" : "");
        s_flipRows = 0; s_flipFrames = 0;
    }
#endif
    SQW_PUSH_CHARGE(s_hashUs, tHash);
    if (nChanged) {
        SQW_PUSH_CLOCK(tWire);
        // Exactly what pushSprite() -> pushImage() does around its own loop:
        // one transaction, chip select held low, the data/command line left
        // on data after each window. 512 bits per kick, as the library does.
        static RowSpan spans[96];
        int n = frameSpans(changed, h, align, spans, 96);
        // Belt and braces: a span that is not whole bursts (it cannot be,
        // for the sizes this is built for) becomes a full push.
        for (int i = 0; i < n; i++)
            if (((uint32_t)(spans[i].r1 - spans[i].r0) * (uint32_t)w) % PX_PER_BURST) { spans[0].r0 = 0; spans[0].r1 = h; n = 1; break; }
#if defined(WS_S3_35B)
        if (n > 0) { spans[0].r0 = 0; spans[0].r1 = h; n = 1; }   // one whole frame, never several (see pushSpanQspi)
#endif
#if !SQW_PUSH_QSPI
        tft.startWrite();
#endif
#if SQW_PUSH_DMA
        // By DMA when the driver will have it; the register push, with its
        // raised clock, when not. The driver runs its own clock (see
        // SQW_C5_DMA_HZ), so the raise is only for the register path.
        const bool dma = pushDma(tft, w);
#if SQW_PUSH_QSPI
        if (!dma || x != 0 || y != 0) return false;   // whole frames only here
#elif SQW_PUSH_DMA_ONLY
        // No register push on this chip: the caller's pushSprite() instead.
        if (!dma) { tft.endWrite(); return false; }
#endif
#endif
#if defined(NM_CYD_C5)
        // The clock raise even by DMA: startWrite() has just set the SPI
        // clock register to the library's 20 MHz, and the driver programs
        // its own 80 MHz only when a different device last had the bus --
        // with one device it never does again, and its transfers ran at the
        // library's clock (28 Mbit/s measured, 1.45 ms per 2,560 pixels).
        // Inside the transaction, after beginTransaction has had its say.
        const uint32_t c5pcr = sqwC5SpiClockRaise();
#endif
#if SQW_PUSH_DMA && !SQW_PUSH_QSPI
        // The bus for the whole frame: the driver's per-transfer lock is a
        // scheduling point, and on one core that is where the radio tasks
        // get in between chunks.
        // On the T-Deck the hold is taken once and KEPT: its radio shares
        // this host and works in the gaps between chunks and frames, and the
        // driver's interrupt handler wakes "the device holding the bus" on
        // its way out of every transaction -- with that changing hands every
        // frame it dereferenced a stale one, LoadProhibited in
        // spi_bus_lock_bg_exit every 15 s to 6 min (the black box,
        // 2026-10-13). Nothing else on that board is a device of this driver.
        //
        // The Freenove S3 keeps it too, for a reason that has nothing to do
        // with a radio. The S3 has two cores and the pusher is not pinned to
        // either, so it can release the bus on one core while the interrupt
        // for the frame's last chunk is still on its way out on the other.
        // The IDF's bg_exit (4.4.6) reads the lock's acquiring device, checks
        // it, then reads it AGAIN to wake it -- and the release had cleared it
        // in between: LoadProhibited at address 0 in spi_bus_lock_bg_exit,
        // from spi_intr, every 10 to 40 minutes (core dump, 2026-10-15). With
        // the hold never let go, that field never goes back to null. Nothing
        // else on the Freenove is a device of this driver either. The C5 still
        // lets go each frame: one core, so the interrupt cannot be mid-exit
        // while the pusher runs.
        if (dma && !s_pushHolds) { spi_device_acquire_bus(dmaHAL, portMAX_DELAY); s_pushHolds = true; }
#endif
        for (int i = 0; i < n; i++) {
            const int32_t r0 = spans[i].r0, r1 = spans[i].r1;
#if SQW_PUSH_QSPI
            pushSpanQspi(src, w, h, tft.getRotation(), r0, r1);
            s_lastRows += r1 - r0;
            continue;
#else
            tft.setAddrWindow(x, y + r0, w, r1 - r0);
#endif
#if SQW_PUSH_DMA && !SQW_PUSH_QSPI
            if (dma) {
                int32_t at = r0;
                while (at < r1) {
                    const int32_t did = pushRowsDma(tft, src + (size_t)at * (size_t)w, w, r1 - at, y + at);
                    s_lastRows += did;
                    at += did;
                    if (did == 0 || at >= r1) break;
                    // Stepping aside: the bus and the panel's select released,
                    // the lock handed over for as long as the other side needs
                    // it, then everything taken back and the window set for
                    // the rows still to go. Only when this task holds the lock
                    // (the pusher); a caller pushing synchronously carries on.
                    // The device's hold on the driver is KEPT across the
                    // hand-over: the T-Deck's radio sends its bytes through
                    // the host's registers under that hold, the way the
                    // library's own window writes do. Giving the hold up and
                    // taking it back here, and the radio taking one of its own,
                    // hundreds of times a second, ended in the driver's
                    // interrupt handler on an empty device entry (2026-10-13).
                    tft.endWrite();
                    busStepAside();
                    tft.startWrite();
                    tft.setAddrWindow(x, y + at, w, r1 - at);
                }
                continue;
            }
#endif
#if !SQW_PUSH_DMA_ONLY
            WRITE_PERI_REG(SPI_MOSI_DLEN_REG(SPI_PORT), 511);
            // Once per span, not once per burst. Per the C5 TRM (ch.33, SPI
            // Controller): SPI_UPDATE "synchronize[s] SPI registers from APB
            // clock domain into SPI module clock domain", i.e. CONFIGURATION.
            // The only configuration changing here is the burst length just
            // written above -- setAddrWindow's own commands left it at 8, 16
            // or 32 bits, so it genuinely must be re-latched. The data buffer
            // SPI_W0..W15 is not configuration: the TRM has the SPI module
            // reading TX data straight out of it during the transfer, so the
            // per-burst refills below need no latch of their own.
            //
            // Measured: moving the latch here from inside the burst loop cost
            // and saved nothing -- 0.378 ms per 320-pixel row either way. It
            // stays here because it is the placement the TRM justifies, not
            // because it is faster. The row time is dominated by the wire:
            // 320 px x 16 bits at the 20 MHz this board's setup asks for is
            // 0.256 ms of pure SPI, so roughly two thirds of it is unavoidable
            // at that clock.
            SQW_SPI_LATCH();
            pushPixels(src + (size_t)r0 * (size_t)w, (uint32_t)(r1 - r0) * (uint32_t)w);
            s_lastRows += r1 - r0;
#endif  // !SQW_PUSH_DMA_ONLY
        }
#if SQW_PUSH_DMA && !SQW_PUSH_QSPI
#if !defined(TDECK_PLUS) && !defined(FREENOVE_S3) && !defined(MEOWKIT) && !defined(NMTECH28)   // the MeowKit and the NMTech: two cores, as the Freenove
        if (dma) { s_pushHolds = false; spi_device_release_bus(dmaHAL); }
#endif
#endif
#if defined(NM_CYD_C5)
        sqwC5SpiClockRestore(c5pcr);
#endif
#if !SQW_PUSH_QSPI
        tft.endWrite();
#endif
        SQW_PUSH_CHARGE(s_wireUs, tWire);
    }
    s_valid  = true;
    s_validW = w;
    s_validH = h;
    return true;
}
#endif  // SQW_PUSH_TILES

bool push(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    filmTake();
    return pushNow(tft, src, w, h, x, y);
}

#if SQW_PUSH_DMA
// ---- step two: the push in a task of its own ----------------------------
// The loop hands over a finished frame (asyncSubmit) and goes on drawing
// the next into another buffer; this task hashes, converts and pushes it,
// sleeping on the DMA between chunks, which is when the drawing runs. Three
// semaphores: `go` (a frame is waiting), `done` (the panel has it), and the
// bus mutex that everything else on the SPI bus takes first.
static TaskHandle_t      s_task  = nullptr;
static SemaphoreHandle_t s_go    = nullptr;
static SemaphoreHandle_t s_done  = nullptr;
static SemaphoreHandle_t s_bus   = nullptr;
static TFT_eSPI*         s_tft   = nullptr;
static const uint8_t*    s_jobSrc = nullptr;
static int32_t           s_jobW = 0, s_jobH = 0, s_jobX = 0, s_jobY = 0;

static void pusherTask(void*) {
    for (;;) {
        xSemaphoreTake(s_go, portMAX_DELAY);
        xSemaphoreTakeRecursive(s_bus, portMAX_DELAY);
        if (!pushNow(*s_tft, s_jobSrc, s_jobW, s_jobH, s_jobX, s_jobY)) {
#if defined(WIO_TRACKER_L2_PRO)
            WioL2::pushFallback(s_jobSrc, s_jobW, s_jobH);
#elif !SQW_PUSH_QSPI
            // A shape it does not know, or the switch is off: the library's
            // own 8-bit image push, from here, so the frame still arrives.
            s_tft->pushImage(s_jobX, s_jobY, s_jobW, s_jobH, (uint8_t*)s_jobSrc, true, nullptr);
#endif
            invalidate();
        }
        xSemaphoreGiveRecursive(s_bus);
        xSemaphoreGive(s_done);
    }
}

bool asyncBegin(TFT_eSPI& tft) {
    if (s_task) return true;
    s_tft  = &tft;
    s_go   = xSemaphoreCreateBinary();
    s_done = xSemaphoreCreateBinary();
    // Recursive: on the QSPI board a direct draw takes it from inside a
    // busLock() the loop already holds (main.cpp's "straight to the panel").
    s_bus  = xSemaphoreCreateRecursiveMutex();
    if (!s_go || !s_done || !s_bus) return false;
    xSemaphoreGive(s_done);                  // nothing in flight yet
    // Above the loop task (1), below the radios: it wakes for a fifth of a
    // millisecond per chunk and sleeps the rest.
    if (xTaskCreate(pusherTask, "framePush", 4096, nullptr, 3, &s_task) != pdPASS) { s_task = nullptr; return false; }
    Serial.println("[push] the push runs in its own task; the loop draws while the wire works");
    return true;
}

bool asyncOn() { return s_task != nullptr; }

bool asyncSubmit(const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!s_task || !s_ready || !s_enabled) return false;
    xSemaphoreTake(s_done, portMAX_DELAY);   // the frame before is on the panel; its buffer is free
    filmTake();                              // (and the film it sent is done with)
    s_jobSrc = src; s_jobW = w; s_jobH = h; s_jobX = x; s_jobY = y;
    xSemaphoreGive(s_go);
    return true;
}

void asyncWait() {
    if (!s_task) return;
    xSemaphoreTake(s_done, portMAX_DELAY);
    xSemaphoreGive(s_done);
}

#if !SQW_TILE_DMA
// The pusher, mid-frame, letting a waiter in: the lock given up, a yield so
// the waiter (the same priority) gets the core, and the lock taken back,
// which blocks until the waiter is done. Only when this task holds it: a
// synchronous push from the loop carries on.
static void busStepAside() {
    if (!s_bus || xSemaphoreGetMutexHolder(s_bus) != xTaskGetCurrentTaskHandle()) return;
    xSemaphoreGiveRecursive(s_bus);
    taskYIELD();
    // The give only makes the waiter READY. The T-Deck's radio task is a
    // lower priority than this one, or on the other core, and either way
    // the take below won the race nearly every time: the radio got the bus
    // only between frames, 14-27 ms of waiting per turn (2026-10-13). So
    // sleep a tick at a time until it has the lock (busLock() clears the
    // flag once it does), a few ticks at most.
    for (int i = 0; i < 4 && s_busWanted; i++) vTaskDelay(1);
    if (xSemaphoreTakeRecursive(s_bus, pdMS_TO_TICKS(500)) != pdTRUE) {
        Serial.printf("[push] step-aside: the lock did not come back in 500 ms (holder %p)\n", (void*)xSemaphoreGetMutexHolder(s_bus));
        xSemaphoreTakeRecursive(s_bus, portMAX_DELAY);
    }
}
#endif
void busWant()   { s_busWanted = true; }
bool pushHoldsBus() { return s_pushHolds; }
void busLock()   { if (s_bus) xSemaphoreTakeRecursive(s_bus, portMAX_DELAY); s_busWanted = false; }
void busUnlock() { if (s_bus) xSemaphoreGiveRecursive(s_bus); }
#else
void busWant() {}
bool pushHoldsBus() { return false; }
bool asyncBegin(TFT_eSPI&) { return false; }
bool asyncOn() { return false; }
bool asyncSubmit(const uint8_t*, int32_t, int32_t, int32_t, int32_t) { return false; }
void asyncWait() {}
void busLock() {}
void busUnlock() {}
#endif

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
#if !(defined(TAB5) && !defined(CROWPANEL_P4))   // the Tab5 has its own, in tab5_blit.cpp
void setFilm(const Film16&) {}
#endif
bool asyncBegin(TFT_eSPI&) { return false; }
bool asyncOn() { return false; }
bool asyncSubmit(const uint8_t*, int32_t, int32_t, int32_t, int32_t) { return false; }
void asyncWait() {}
void busWant() {}
void busLock() {}
void busUnlock() {}

#endif

}  // namespace FramePush
