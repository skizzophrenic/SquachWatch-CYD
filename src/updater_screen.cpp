// SquachWatch-CYD -- the updater's screen, "Signal Intrusion" (see updater_screen.h).
//
// The whole picture is worked out again for every frame, sixteen rows at a
// time, into a small buffer that is pushed to the panel: the ribbed panel,
// Squachy (unpacked a row at a time from the run-length pictures in
// updater_art.h, scaled, leaned, flipped, torn, with pink and cyan fringes and
// a ghost), the subtitles, the strip along the bottom, the tape damage and the
// tape machine's stamps. Every random choice comes from rnd() of the time, so
// a "shot" holds still for its 900 ms the way it does in the lab.
#if defined(SQW_UPDATER) || defined(BOOT_SIGNAL)

#include "updater_screen.h"
#include <Arduino.h>
#include <math.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "updater_art.h"
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
#include <esp_partition.h>
#include <esp_idf_version.h>
#include <Preferences.h>
#endif

void sdBusRestore() __attribute__((weak));   // sd_log.cpp; absent from the updater app
namespace UpdScreen {
namespace {

using UpdArt::Pic;
Pic PICS[UpdArt::PIC_COUNT];   // the close-ups, pointed at their block by bindHeads()
bool s_headsBound = false;

#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
// SquachWatch on the updater layout carries no close-ups of its own: the
// updater has the same block in its flash (about 80 KB), so this finds it
// there, checks it is byte for byte the block this build was made with, and
// reads it in place. Its place is remembered, so the search is a one-off
// after each new updater. Not found, or a different updater: no intro and no
// broadcast, and the board starts the plain way.
uint32_t rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
bool headerOk(const uint8_t* h) {
    return !memcmp(h, "SQWHEADS", 8) && rd32(h + 8) == UpdArt::HEADS_HASH && rd32(h + 12) == UpdArt::HEADS_SIZE;
}
const uint8_t* findShared() {
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "updater");
    if (!part) { Serial.println("[upd] art: no updater partition"); return nullptr; }
    uint32_t at = UINT32_MAX;
    Preferences pr;
    pr.begin("sqwart", true); const uint32_t cached = pr.getUInt("at", UINT32_MAX); pr.end();
    uint8_t h[16];
    if (cached != UINT32_MAX && cached + UpdArt::HEADS_SIZE <= part->size &&
        esp_partition_read(part, cached, h, sizeof h) == ESP_OK && headerOk(h)) at = cached;
    if (at == UINT32_MAX) {
        const uint32_t t0 = millis();
        uint8_t* buf = (uint8_t*)malloc(4096);
        if (!buf) return nullptr;
        for (uint32_t off = 0; off + 4096 <= part->size && at == UINT32_MAX; off += 4096) {
            if (esp_partition_read(part, off, buf, 4096) != ESP_OK) break;
            for (uint32_t k = 0; k < 4096; k += 16)
                if (buf[k] == 'S' && headerOk(buf + k)) { at = off + k; break; }
        }
        free(buf);
        Serial.printf("[upd] art: %s the updater's copy (%u ms)\n", at == UINT32_MAX ? "did not find" : "found", (unsigned)(millis() - t0));
        if (at == UINT32_MAX) return nullptr;
        pr.begin("sqwart", false); pr.putUInt("at", at); pr.end();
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
    if (esp_partition_mmap(part, base, at - base + UpdArt::HEADS_SIZE, MAP_DATA, &ptr, &mh) != ESP_OK) {
        Serial.println("[upd] art: could not map the updater's copy"); return nullptr;
    }
    const uint8_t* b = (const uint8_t*)ptr + (at - base);
    uint32_t x = 0x811C9DC5;
    for (uint32_t i = 16; i < UpdArt::HEADS_SIZE; i++) x = (x ^ b[i]) * 0x01000193u;
    if (x != UpdArt::HEADS_HASH) {
        UNMAP(mh);
        pr.begin("sqwart", false); pr.remove("at"); pr.end();
        Serial.println("[upd] art: the updater's copy does not match");
        return nullptr;
    }
    return b;   // mapped for good: two flash pages, no RAM
}
#endif

bool bindHeads() {
    if (s_headsBound) return true;
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
    const uint8_t* b = findShared();
    if (!b) return false;
#else
    const uint8_t* b = UpdArt::HEADS_BLOB;
#endif
    UpdArt::bindHeads(b, PICS);
    s_headsBound = true;
    return true;
}

TFT_eSPI* s_tft = nullptr;
// The picture is composed W x H and placed at OX, OY on a PW x PH panel. It is
// the whole panel on everything from 240x135 up to 480x320; wider panels (the
// CrowPanel 7, the Tab5) cap W at UPD_MAXW, and a portrait panel draws a
// landscape band across its middle. K scales every distance: 1 on 320x240,
// 1.5 on 480x320, under 1 on the watches and sticks.
#ifndef UPD_MAXW
#if defined(TAB5)
#define UPD_MAXW 1280
#elif defined(CROWPANEL7)
#define UPD_MAXW 800
#else
#define UPD_MAXW 480
#endif
#endif
int W = 320, H = 240, PW = 320, PH = 240, OX = 0, OY = 0;
float K = 1.0f;
int s_big = 1;                        // the 6x8 font's scale for the tape machine's bits
void fit(int pw, int ph) {
    PW = pw; PH = ph;
    W = pw > UPD_MAXW ? UPD_MAXW : pw;
    H = ph;
    if (H > W) H = W * 3 / 4;                              // portrait: a landscape band
    OX = (PW - W) / 2; OY = (PH - H) / 2;
    K = W / 320.0f < H / 213.0f ? W / 320.0f : H / 213.0f;
    s_big = K >= 3.2f ? 4 : K >= 2.2f ? 3 : K > 1.0f ? 2 : 1;
}
// Where a finished strip goes. Most boards: TFT_eSPI's DMA push. The boards
// that draw through a framebuffer of their own (setPusher) give a function.
PushFn s_push = nullptr;
WaitFn s_wait = nullptr;
// Frame mode (setFrameTarget): strips go into the app's own 8-bit frame
// (RRRGGGBB, TFT_eSPI's 8-bit sprite) and the board's usual push sends it.
uint8_t* s_fb = nullptr;
int      s_fbW = 0, s_fbH = 0;
void toFrame(int x, int y, int w, int h, uint16_t* p) {
    for (int r = 0; r < h; r++) {
        const int yy = y + r;
        if (yy < 0 || yy >= s_fbH) continue;
        const uint16_t* s = p + (size_t)r * w;
#if defined(SQUACHSIM_PSRAM)
        // the emulator's sprites keep 16-bit pixels whatever their depth:
        // the same RGB332 rounding, stored the emulator's way
        uint16_t* d = (uint16_t*)s_fb + (size_t)yy * s_fbW + x;
        for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < s_fbW) d[i] = s[i] & 0xE71C;
#else
        uint8_t* d = s_fb + (size_t)yy * s_fbW + x;
        for (int i = 0; i < w; i++) {
            if (x + i < 0 || x + i >= s_fbW) continue;
            const uint16_t c = s[i];
            d[i] = (uint8_t)(((c >> 8) & 0xE0) | ((c >> 6) & 0x1C) | ((c >> 3) & 0x03));
        }
#endif
    }
}

volatile Moment   s_m      = Moment::JOIN;
volatile uint32_t s_got    = 0, s_total = 0, s_retryAt = 0;
char s_why[40] = "";
char s_from[24] = "", s_to[24] = "";

// The ESP32-P4 boards' TFT_eSPI has no DMA, and their panels never take the
// direct path anyway (the Tab5 draws into the frame): plain pushes there.
// Plain pushes too on an ESP32-S3 whose panel has no MISO and sits on the
// default SPI2 port: there TFT_eSPI's initDMA() hands the IDF driver the MOSI
// pin as MISO as well, the pin is rewired, and every push after it goes
// nowhere. The Cardputer ADV (no PSRAM, so the intro took this direct path)
// showed a solid purple screen from 1.54.0, when the intro arrived (#224).
// The boards that want DMA there move the panel to SPI3 with USE_HSPI_PORT.
// (By here TFT_eSPI has already turned the -1 into the MOSI pin, so that is
// what is tested.)
#if defined(CONFIG_IDF_TARGET_ESP32S3) && defined(TFT_MISO) && defined(TFT_MOSI) && !defined(USE_HSPI_PORT)
#if TFT_MISO < 0 || TFT_MISO == TFT_MOSI
#define SQW_INTRO_NO_DMA 1
#endif
#endif
#if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(SQW_INTRO_NO_DMA)
#define DMA_PUSH(x, y, w, h, p) s_tft->pushImage(x, y, w, h, p)
#define DMA_WAIT()              do {} while (0)
#define DMA_INIT(t)             do {} while (0)
#else
#define DMA_PUSH(x, y, w, h, p) s_tft->pushImageDMA(x, y, w, h, p)
#define DMA_WAIT()              s_tft->dmaWait()
#define DMA_INIT(t)             (t).initDMA()
#endif
constexpr int SH = 16;                // rows per strip
// Two strips: one is sent to the panel while the other is drawn. The updater
// gets them from the heap; the boot intro borrows them, and the bake, out of the
// main screen's frame buffer, which has nothing to do while this is up.
uint16_t* s_bufs[2] = { nullptr, nullptr };
uint16_t* s_buf = nullptr;
uint8_t*  s_scratch = nullptr;   // the boot intro: what is left of the lent buffer
size_t    s_scratchLen = 0;
bool      s_live = false;
char      s_liveLine[48] = "";
int       s_liveBig = 0, s_liveB = 0, s_liveW = 0;
// One unpacked picture row and its mouth row, the panel's row and a baked
// row's middle: about 2.4 KB, cut from the end of the lent buffer while the
// intro runs (workFrom) rather than kept for good -- a plain CYD needs that
// heap for its SD card (2026-12-18).
uint8_t*  s_row = nullptr; uint8_t* s_mrow = nullptr;

// ---- colours -------------------------------------------------------------------

constexpr uint16_t c565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
const uint16_t BLACK = 0x0000, WHITE = 0xFFFF;
const uint16_t YELLOW = c565(0xff, 0xfb, 0x96), CYAN = c565(0x00, 0xff, 0xf5), PINK = c565(0xff, 0x2d, 0x78);
const uint16_t VPINK = c565(0xff, 0x71, 0xce), VPURPLE = c565(0xb9, 0x67, 0xff), GREY = c565(0x8c, 0x82, 0x96);
const uint16_t DGREY = c565(0x2a, 0x22, 0x33), RED = c565(0xff, 0x30, 0x30), GREEN = c565(0x00, 0xff, 0x88);
const uint16_t PAL[3][4] = {
    { c565(190, 240, 255), c565(0, 150, 200), c565(80, 20, 140), c565(28, 6, 50) },
    { c565(255, 220, 240), c565(255, 90, 170), c565(150, 20, 110), c565(50, 0, 40) },
    { c565(255, 250, 200), c565(255, 170, 0), c565(170, 60, 0), c565(50, 15, 0) },
};

inline uint16_t mix565(uint16_t a, uint16_t b, int t256) {   // t of b over a
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((ar + (br - ar) * t256 / 256) << 11) | ((ag + (bg - ag) * t256 / 256) << 5) | (ab + (bb - ab) * t256 / 256));
}
inline uint16_t dim565(uint16_t a, int t256) { return mix565(a, 0, 256 - t256); }

// A cheap, repeatable "random" in [0,1) from a number: the same number always
// gives the same answer, so a shot holds still for its whole 900 ms.
IRAM_ATTR double rnd(double n) {
    uint32_t h = (uint32_t)(int64_t)(n * 4096.0);
    h ^= h >> 16; h *= 0x7feb352dU; h ^= h >> 15; h *= 0x846ca68bU; h ^= h >> 16;
    return (h >> 8) * (1.0 / 16777216.0);
}

// ---- drawing into the strip --------------------------------------------------------

int s_y0 = 0;   // the strip's first row on the panel
void pushRows(int y, int rows) {
    if (s_push) s_push(OX, OY + y, W, rows, s_buf);
    else        DMA_PUSH(OX, OY + y, W, rows, s_buf);
}
void waitPush() {
    if (!s_push)     DMA_WAIT();
    else if (s_wait) s_wait();
}
// Black around a picture smaller than its panel, once: strips of zeros.
void clearBorders(uint16_t* z) {
    if (OX == 0 && OY == 0) return;
    memset(z, 0, (size_t)W * SH * 2);
    if (!s_push) s_tft->startWrite();
    for (int y = 0; y < PH; y += SH) {
        const int rows = PH - y < SH ? PH - y : SH;
        for (int x = 0; x < PW; x += W) {
            const int w = PW - x < W ? PW - x : W;
            if (y >= OY && y + rows <= OY + H && x == OX) continue;   // the picture's own rows
            if (s_push) s_push(x, y, w, rows, z);
            else { DMA_PUSH(x, y, w, rows, z); DMA_WAIT(); }
        }
    }
    if (!s_push) s_tft->endWrite();
}
uint32_t s_tBg, s_tSq, s_tTxt, s_tTape, s_tWait;   // where a frame's time goes (us)
IRAM_ATTR void px(int x, int y, uint16_t c) {
    if (x < 0 || x >= W || y < s_y0 || y >= s_y0 + SH || y >= H) return;
    s_buf[(y - s_y0) * W + x] = c;
}
IRAM_ATTR void fill(int x, int y, int w, int h, uint16_t c) {
    int y1 = y < s_y0 ? s_y0 : y, y2 = y + h > s_y0 + SH ? s_y0 + SH : y + h;
    int x1 = x < 0 ? 0 : x, x2 = x + w > W ? W : x + w;
    for (int yy = y1; yy < y2; yy++) for (int xx = x1; xx < x2; xx++) s_buf[(yy - s_y0) * W + xx] = c;
}
IRAM_ATTR int tw(const char* s, int size) { return (int)strlen(s) * 6 * size; }
#if defined(SQW_UPDATER)
uint8_t s_glcdRam[1280];   // the updater copies the 6x8 font into RAM (flash stalls while it writes)
const uint8_t* s_glcd = s_glcdRam;
#else
const uint8_t* s_glcd = UpdArt::GLCD;   // SquachWatch is not writing flash: read it where it is
#endif
IRAM_ATTR void text(int x, int y, const char* s, uint16_t c, int size) {
    if (y + 8 * size <= s_y0 || y >= s_y0 + SH) return;
    for (; *s; s++, x += 6 * size) {
        const uint8_t ch = (uint8_t)*s;
        for (int col = 0; col < 5; col++) {
            const uint8_t bits = s_glcd[ch * 5 + col];
            for (int row = 0; row < 8; row++) if (bits & (1 << row)) fill(x + col * size, y + row * size, size, size, c);
        }
    }
}
IRAM_ATTR void textC(int cx, int y, const char* s, uint16_t c, int size) { text(cx - tw(s, size) / 2, y, s, c, size); }
IRAM_ATTR void textR(int rx, int y, const char* s, uint16_t c, int size) { text(rx - tw(s, size), y, s, c, size); }
void circ(int cx, int cy, int r, uint16_t c) {
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (dx * dx + dy * dy <= r * r) px(cx + dx, cy + dy, c);
}

// Bangers digits (and a drawn %), the way the lab draws them
const UpdArt::Glyph* bang(bool lg) { return lg ? UpdArt::BANG_LG : UpdArt::BANG_MD; }
int bw(const char* s, bool lg) {
    int w = 0;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') w += bang(lg)[*s - '0'].adv;
        else if (*s == '%') { const auto& g0 = bang(lg)[0]; w += (int)lroundf(g0.h * 0.9f) + 3; }
    }
    return w;
}
void bangers(int x, int y, const char* s, bool lg, uint16_t c) {
    for (; *s; s++) {
        if (*s == '%') {
            const auto& g0 = bang(lg)[0];
            const int top = y + g0.yo, hh = g0.h, ww = (int)lroundf(hh * 0.9f), bs = max(5, (int)lroundf(hh * 0.36f)), th = max(2, (int)lroundf(hh / 10.0f));
            auto ring = [&](int rx, int ry) { fill(rx, ry, bs, th, c); fill(rx, ry + bs - th, bs, th, c); fill(rx, ry, th, bs, c); fill(rx + bs - th, ry, th, bs, c); };
            ring(x, top); ring(x + ww - bs, top + hh - bs);
            for (int i = 0; i < hh; i++) fill(x + (int)lroundf((ww - th - 1) * (1.0f - (float)i / hh)), top + i, th + 1, 1, c);
            x += ww + 3;
            continue;
        }
        if (*s < '0' || *s > '9') continue;
        const auto& g = bang(lg)[*s - '0'];
        for (int r = 0; r < g.h; r++) {
            const uint32_t bits = g.rows[r];
            for (int col = 0; col < g.w; col++) if (bits & (1u << col)) px(x + g.xo + col, y + g.yo + r, c);
        }
        x += g.adv;
    }
}
void bangersFX(int cx, int y, const char* s, bool lg, uint16_t face, uint16_t shadow, uint16_t outline) {
    const int x = cx - bw(s, lg) / 2;
    const int D[8][2] = { {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, 1}, {1, -1}, {-1, 1} };
    for (auto& d : D) bangers(x + d[0], y + d[1], s, lg, outline);
    bangers(x + 3, y + 3, s, lg, shadow);
    bangers(x, y, s, lg, face);
}

// wrap words into rows no wider than maxW; calls row(i, text) for each
template <typename F> int wrapRows(const char* s, int maxW, int size, F row) {
    char cur[96] = "", word[48];
    int n = 0;
    while (*s) {
        while (*s == ' ') s++;
        int L = 0;
        while (*s && *s != ' ' && L < 47) word[L++] = *s++;
        word[L] = 0;
        if (!L) break;
        char t2[144];
        snprintf(t2, sizeof t2, "%s%s%s", cur, cur[0] ? " " : "", word);
        if (tw(t2, size) > maxW && cur[0]) { row(n++, cur); snprintf(cur, sizeof cur, "%s", word); }
        else snprintf(cur, sizeof cur, "%s", t2);
    }
    if (cur[0]) row(n++, cur);
    return n;
}

// ---- Squachy baked for the current shot ------------------------------------------
//
// One picture at one zoom and facing, with his pink and cyan fringes and the
// ghost worked out, as one palette index a screen pixel: 1-PAL_N his colours,
// FR_CYAN / FR_PINK / GHOST the copies, 0 nothing. Baked again only when the
// picture, the zoom or the flip changes; a frame just copies rows of it. The
// mouth-open rows for talking are baked beside it. Kept in RAM so drawing it
// does not touch flash while the download is writing there.
constexpr uint8_t FR_CYAN = 250, FR_PINK = 251, GHOST = 252;
constexpr int BPAD = 24;                       // room either side for the copies
uint8_t* s_bake = nullptr;                     // s_bw x s_bh
uint8_t* s_bakeM = nullptr;                    // the mouth-open rows, s_bw x s_mRows
int s_bw = 0, s_bh = 0, s_bCap = 0, s_mY0 = 0, s_mRows = 0, s_mCap = 0;
int s_kPid = -1, s_kGhost = 0; float s_kS = 0; bool s_kMirror = false;
uint16_t s_pal[32];                            // his colours, copied into RAM
constexpr int RIB_N = UPD_MAXW + 128;          // one row of the panel, long enough to slide
constexpr int MAIN_N = UPD_MAXW + 2 * BPAD;
constexpr size_t WORK_BYTES = (size_t)RIB_N * 2 + 640 + MAIN_N;
uint16_t* s_rib = nullptr;
uint8_t*  s_main = nullptr;
void workFrom(uint8_t* p) {
    if (!p) { s_rib = nullptr; s_row = s_mrow = s_main = nullptr; return; }
    s_rib = (uint16_t*)p; s_row = p + RIB_N * 2; s_mrow = s_row + 320; s_main = s_mrow + 320;
}

// ---- unpacking a picture row ----------------------------------------------------------

void unpack(const Pic& p, int y, uint8_t* out) {
    const uint8_t* d = p.rle + p.offs[y];
    const uint8_t* e = p.rle + p.offs[y + 1];
    int x = 0;
    while (d < e && x < p.w) { int r = *d++; const uint8_t c = *d++; while (r-- && x < p.w) out[x++] = c; }
}

// Scale one source row to screen columns, then lay the copies around it.
void bakeRow(const Pic& p, const uint8_t* src, int span, float inv, bool mirror, int fr, int gdx, uint8_t* out) {
    uint8_t* const main_ = s_main;
    memset(main_, 0, s_bw);
    const int32_t step = (int32_t)(inv * 65536);
    int32_t acc = 0;
    for (int i = 0; i < span; i++, acc += step) {
        int sx = acc >> 16;
        if (sx >= p.w) break;
        if (mirror) sx = p.w - 1 - sx;
        main_[BPAD + i] = src[sx];
    }
    for (int i = 0; i < s_bw; i++) {
        uint8_t v = main_[i];
        if (!v) {
            if (i - fr >= 0 && main_[i - fr]) v = FR_CYAN;
            else if (i + fr < s_bw && main_[i + fr]) v = FR_PINK;
            else if (i - gdx >= 0 && i - gdx < s_bw && main_[i - gdx]) v = GHOST;
        }
        out[i] = v;
    }
}

bool bake(const Pic& p, int pid, float S, bool mirror, int fr, int gdx, int maxRows, int mouthH) {
    if (pid == s_kPid && S == s_kS && mirror == s_kMirror && gdx == s_kGhost) return s_bake != nullptr;
    const float inv = 1.0f / S;
    const int span = (int)ceilf(p.w * S);
    s_bw = span + 2 * BPAD;
    s_bh = min((int)ceilf(p.h * S), maxRows);
    // the mouth's rows sit right after his, in the same block
    s_mRows = 0;
    if (p.mx >= 0 && mouthH > 0) {
        s_mY0 = (int)(p.my * S);
        s_mRows = max(0, min(s_bh, (int)ceilf((p.my + mouthH) * S) + 1) - s_mY0);
    }
    if (s_scratch) {                       // the boot intro: the lent buffer, no more
        const int fit = (int)(s_scratchLen / s_bw);
        if (s_bh + s_mRows > fit) { s_bh = max(0, fit - s_mRows); if (s_bh < s_mY0 + s_mRows) s_mRows = 0, s_bh = fit; }
        s_bake = s_scratch;
        s_bCap = (int)s_scratchLen;
    } else {
        const int need = s_bw * (s_bh + s_mRows);
        if (need > s_bCap) {
            free(s_bake);
            s_bake = (uint8_t*)heap_caps_malloc(need, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
            s_bCap = s_bake ? need : 0;
            if (!s_bake) { s_kPid = -1; return false; }
        }
    }
    s_bakeM = s_bake + s_bw * s_bh;
    int last = -1;
    for (int r = 0; r < s_bh; r++) {
        const int sy = (int)(r * inv);
        if (sy >= p.h) { memset(s_bake + r * s_bw, 0, s_bw); continue; }
        if (sy == last) { memcpy(s_bake + r * s_bw, s_bake + (r - 1) * s_bw, s_bw); continue; }
        last = sy;
        unpack(p, sy, s_row);
        bakeRow(p, s_row, span, inv, mirror, fr, gdx, s_bake + r * s_bw);
    }
    // the mouth, opened: its rows only
    if (s_mRows > 0) {
        for (int r = 0; r < s_mRows; r++) {
            const int sy = (int)((s_mY0 + r) * inv);
            unpack(p, min(sy, p.h - 1), s_row);
            if (sy >= p.my && sy < p.my + mouthH) {
                unpack(p, p.my + (int)((sy - p.my) / 1.8f), s_mrow);
                const int a0 = max(0, p.mx - 1), a1 = min((int)p.w - 1, p.mx + p.mw);
                for (int i = a0; i <= a1; i++) s_row[i] = s_mrow[i];
            }
            bakeRow(p, s_row, span, inv, mirror, fr, gdx, s_bakeM + r * s_bw);
        }
    }
    s_kPid = pid; s_kS = S; s_kMirror = mirror; s_kGhost = gdx;
    return true;
}

// One screen row of him, from a baked row placed at screen x `off`.
IRAM_ATTR void himRow(uint16_t* o, const uint8_t* src, int off, uint16_t cyan, uint16_t pink) {
    int a = off < 0 ? -off : 0, b = s_bw;
    if (off + b > W) b = W - off;
    for (int i = a; i < b; i++) {
        const uint8_t v = src[i];
        if (!v) continue;
        uint16_t& d = o[off + i];
        if (v < FR_CYAN) d = s_pal[v];
        else if (v == FR_CYAN) d = cyan;
        else if (v == FR_PINK) d = pink;
        else d = (uint16_t)(((d >> 1) & 0x7BEF) + ((VPURPLE >> 2) & 0x39E7));   // half the panel, a quarter purple
    }
}
// Every other row a little darker: three quarters, with shifts and masks.
IRAM_ATTR void scanRow(uint16_t* o, int n) {
    for (int x = 0; x < n; x++) { const uint16_t c = o[x]; o[x] = (uint16_t)(((c >> 1) & 0x7BEF) + ((c >> 2) & 0x39E7)); }
}

// ---- what he says ---------------------------------------------------------------------

const char* const SAY_JOIN[]  = { "G-g-good evening, SquachWatch owners.", "D-don't adjust your set.", "I'm in your WiFi. P-politely.", "Is this thing on? It's on." };
const char* const SAY_DOWN[]  = { "This is a s-s-scheduled interruption.", "{p} percent and f-f-feeling fresh.", "Bytes! B-b-bytes everywhere!", "Don't touch that dial. Or that c-c-cable.",
                                  "Nobody panic. Especially y-you.", "{mb} megs of pure squatch, coming in.", "Catch me if you c-c-can, Bluetooth.", "New me loading. Old me w-w-waving." };
const char* const SAY_CHECK[] = { "Checking the s-s-signature. Looks like mine.", "Is it really me? Let me ch-check." };
const char* const SAY_DONE[]  = { "We now return you to your r-r-regularly scheduled squatch.", "S-s-see you on the other side!" };
const char* const SAY_RETRY[] = { "T-t-technical difficulties. Not my fault.", "Hold please. Holding. H-h-holding." };
const char* const SAY_LIVE[]  = { "G-g-good evening. {n} gadgets in the room.", "{b} Bluetooth things. I s-s-see you.", "{w} WiFi networks. None of them are m-m-mine.",
                                  "We interrupt your r-r-regularly scheduled scrolling.", "This is SquachWatch. Stay w-w-weird.", "I'm watching the w-w-watchers.",
                                  "No trackers on you. Y-y-yet.", "Don't touch that dial. It's l-l-load bearing." };
const char* const SAY_BACK[]  = { "Signal lost. Going back to the old m-m-me.", "The old me says h-h-hi." };

void lineFor(Moment m, uint32_t slot, int pct, char* out, size_t cap) {
    const char* const* pool; int n;
    switch (m) {
        case Moment::JOIN:  pool = SAY_JOIN;  n = 4; break;
        case Moment::CHECK: pool = SAY_CHECK; n = 2; break;
        case Moment::DONE:  pool = SAY_DONE;  n = 2; break;
        case Moment::RETRY: pool = SAY_RETRY; n = 2; break;
        case Moment::BACK:  pool = SAY_BACK;  n = 2; break;
        case Moment::LIVE:  pool = SAY_LIVE;  n = 8; break;
        default:            pool = SAY_DOWN;  n = 8; break;
    }
    const char* ln = pool[(int)floor(rnd(slot * 1.37) * n) % n];
    size_t o = 0;
    for (const char* s = ln; *s && o + 12 < cap; s++) {
        if (strncmp(s, "{p}", 3) == 0) { o += snprintf(out + o, cap - o, "%d", pct); s += 2; }
        else if (strncmp(s, "{n}", 3) == 0) { o += snprintf(out + o, cap - o, "%d", s_liveBig); s += 2; }
        else if (strncmp(s, "{b}", 3) == 0) { o += snprintf(out + o, cap - o, "%d", s_liveB); s += 2; }
        else if (strncmp(s, "{w}", 3) == 0) { o += snprintf(out + o, cap - o, "%d", s_liveW); s += 2; }
        else if (strncmp(s, "{mb}", 4) == 0) { o += snprintf(out + o, cap - o, "%.2f", s_total / 1048576.0); s += 3; }
        else out[o++] = *s;
    }
    out[o] = 0;
}

// ---- one frame ------------------------------------------------------------------------

struct Head {               // where and how Squachy is drawn this frame
    const Pic* p = nullptr;
    float S = 1, shear = 0, inv = 1;
    int span = 0, lastSy = -1, mouthH = 0;
    int X = 0, Y = 0, fy = 0, ghostDx = 0, fr = 3;
    bool mirror = false, talk = false, ghost = false, tears = true;
    double tearSeed = 0;
};

// the colour of picture index `i` of layer, or -1 where it is see-through
inline int at(const Head& h, int sx, int sy, const uint8_t* row, const uint8_t* mrow) {
    if (sx < 0 || sx >= h.p->w) return 0;
    if (h.mirror) sx = h.p->w - 1 - sx;
    if (mrow && sx >= h.p->mx - 1 && sx <= h.p->mx + h.p->mw) return mrow[sx];
    return row[sx];
}

void frame(uint32_t ms) {
    const int k1 = (int)K;
    const Moment m = s_m;
    const int pct = s_total ? (int)((uint64_t)100 * s_got / s_total) : 0;
    double tm = ms;
    const uint32_t shot = (uint32_t)(tm / 900), intoShot = (uint32_t)tm % 900;
    const bool paused = rnd(shot * 2.11) > 0.97, rew = !paused && rnd(shot * 3.7) > 0.97, flip = rnd(shot * 1.3) > 0.92 && intoShot < 220;
    if (paused) tm = shot * 900.0;
    const uint32_t ptm = (uint32_t)tm;
    const int lowerH = (int)lroundf(44 * K), ly = H - lowerH;
    const int retrySecs = s_retryAt > millis() ? (int)((s_retryAt - millis() + 999) / 1000) : 0;

    // the panel
    const uint16_t* tones = PAL[rnd((ptm / 5400) + 0.7) > 0.55 ? 1 + ((ptm / 5400) % 2) : 0];
    const double rt = rew ? -tm * 4 : tm, rw = 30 * K, slope = sin(rt / 1700) * 0.9, off = rt / 14;

    // which face, and what he is saying
    const char* pose = m == Moment::JOIN ? "look" : m == Moment::CHECK ? "point" : m == Moment::DONE ? "cheer" : m == Moment::RETRY ? "sleepy" : m == Moment::BACK ? "sad" : "idle";
    if (m == Moment::DOWN || m == Moment::LIVE) { const uint32_t b = ptm / 1400; if (rnd(b) > 0.72) pose = rnd(b + 0.5) > 0.5 ? "look" : "point"; }
    const uint32_t slot = ptm / 4200, inSlot = ptm % 4200;
    const bool speaking = inSlot < 3100;
    char line[96];
    lineFor(m, slot, pct, line, sizeof line);
    const int shown = speaking ? min((int)strlen(line), (int)(inSlot / 55)) : 0;
    const int frameNo = (ptm / 450) % 2;
    int pid = strcmp(pose, "look") == 0 ? UpdArt::LOOK0 : strcmp(pose, "point") == 0 ? UpdArt::POINT0 : strcmp(pose, "cheer") == 0 ? UpdArt::CHEER0
            : strcmp(pose, "sleepy") == 0 ? UpdArt::SLEEPY0 : strcmp(pose, "sad") == 0 ? UpdArt::SAD0 : (frameNo ? UpdArt::IDLE1 : UpdArt::IDLE0);
    if (speaking && PICS[pid].mx < 0) pid = frameNo ? UpdArt::IDLE1 : UpdArt::IDLE0;

    Head h;
    h.p = &PICS[pid];
    h.talk = speaking && shown < (int)strlen(line) && line[shown] != ' ' && ((ptm / 120) % 2 == 0) && h.p->mx >= 0;
    {   // the camera
        const double r = rnd(shot * 0.77);
        const float z = r > 0.86 ? 1.15f : r > 0.7 ? 1.08f : r > 0.55 ? 0.86f : r > 0.45 ? 0.74f : 1.0f;
        const int side = rnd(shot * 1.9) > 0.7 ? (rnd(shot * 2.3) > 0.5 ? 1 : -1) : 0;
        h.shear = rnd(shot * 4.1) > 0.6 ? (float)((rnd(shot * 5.3) - 0.5) * 0.3) : 0.0f;
        h.mirror = rnd((ptm / 2700) * 1.1) > 0.7;
        const uint32_t blk = ptm / 110;
        const int jx = (int)lround((rnd(blk) - 0.5) * 6 * K), jy = (int)lround((rnd(blk + 0.3) - 0.5) * 3 * K);
        h.fy = h.p->fy;
        const int margin = (int)lroundf(6 * K);
        const float lean = fabsf(h.shear) * h.fy;
        float S = z * (H / 240.0f);
        S = min(S, (W - 2 * margin - 2 * lean - 8 * K) / h.p->w);
        h.S = S;
        h.Y = margin + 2 + jy;
        const float room = max(0.0f, (W - 2 * margin - h.p->w * S) / 2 - lean - 4 * K);
        h.X = (int)lroundf(W / 2.0f - h.p->w * S / 2 + side * room + max(-room, min(room, (float)jx)));
        h.ghost = true;
        h.ghostDx = (h.X + h.p->w * S / 2 > W / 2 ? -1 : 1) * (int)min(10 * K, room);
        h.fr = (int)lroundf(3 * K);
        h.tearSeed = blk * 1.7;
        h.tears = false;   // the user found the torn slices too much: off
        h.inv = 1.0f / h.S;
        h.span = (int)ceilf(h.p->w * h.S);
    }
    h.mouthH = h.p->mx >= 0 ? (int)lroundf(h.p->mh * 1.8f) : 0;

    // the panel's row, once: every screen row is this, slid along
    const int rwi = max(4, (int)lround(rw));
    for (int i = 0; i < W + rwi && i < RIB_N; i++) {
        const int u = (i % rwi) * 100 / rwi;
        s_rib[i] = tones[u < 12 ? 0 : u < 45 ? 1 : u < 80 ? 2 : 3];
    }
    const bool baked = bake(*h.p, pid, h.S, h.mirror, h.fr, h.ghostDx, H - lowerH - max(0, h.Y) + 4, h.mouthH);   // the strip covers the rest

    // the static for a channel flip or a lost signal, made once per frame
    const bool staticBg = flip || m == Moment::BACK;
    const int nStatic = (int)((flip ? 2600 : 1400) * K * K);

    // the subtitle, wrapped once for the whole frame
    char subRows[4][72];
    int nSub = 0;
    const int subSz = K > 1 ? 2 : 1;
    if (shown > 0) {
        char part[96];
        snprintf(part, sizeof part, "%.*s", shown, line);
        wrapRows(part, W - (int)(24 * K), subSz, [&](int i, const char* r) { if (nSub < 4) snprintf(subRows[nSub++], 72, "%s", r); });
    }

    if (!s_push) s_tft->startWrite();
    int which = 0;
    for (s_y0 = 0; s_y0 < H; s_y0 += SH) {
        const int rows = min(SH, H - s_y0);
        s_buf = s_bufs[which];
        if (!s_buf) break;
        uint32_t tq = micros();
        // 1. the background
        for (int yy = 0; yy < rows; yy++) {
            const int y = s_y0 + yy;
            uint16_t* o = s_buf + yy * W;
            if (staticBg) { for (int x = 0; x < W; x++) o[x] = c565(20, 20, 24); continue; }
            if (m == Moment::RETRY) {   // colour bars
                static const uint16_t TOP[7] = { c565(192, 192, 192), c565(192, 192, 0), c565(0, 192, 192), c565(0, 192, 0), c565(192, 0, 192), c565(192, 0, 0), c565(0, 0, 192) };
                static const uint16_t MID[7] = { c565(0, 0, 192), c565(19, 19, 19), c565(192, 0, 192), c565(19, 19, 19), c565(0, 192, 192), c565(19, 19, 19), c565(192, 192, 192) };
                for (int x = 0; x < W; x++) { const int band = x * 7 / W; o[x] = y < H * 0.67 ? TOP[band] : y < H * 0.75 ? MID[band] : c565(16, 16, 16); }
                continue;
            }
            // the ribs: the panel's row, slid along for this height
            int pos = (int)fmod(y * slope + off, (double)rwi);
            if (pos < 0) pos += rwi;
            memcpy(o, s_rib + pos, W * 2);
        }
        if (staticBg) for (int i = 0; i < nStatic; i++) {
            if ((i & 7) == 0 && rnd(i * 0.37 + s_y0) > 0.5) { i += 7; continue; }
            const int v = 60 + (int)(rnd(i + (flip ? tm : (ptm / 90) * 7.3)) * (flip ? 190 : 180));
            const int x = (int)(rnd(i * 3.1 + (flip ? tm : tm / 70)) * W), y = (int)(rnd(i * 7.7 + (flip ? tm : tm / 50)) * H);
            px(x, y, c565(v, v, v)); px(x + 1, y, c565(v, v, v));
        }
        if (flip) { text((int)(14 * K), (int)(12 * K), "CH 4", GREEN, 3 * k1); goto push; }

        s_tBg += micros() - tq; tq = micros();
        // 2. Squachy, from the bake: leaned and torn a row at a time
        if (baked) for (int yy = 0; yy < rows; yy++) {
            const int r = s_y0 + yy - h.Y;
            if (r < 0 || r >= s_bh) continue;
            const int sy = (int)(r * h.inv);
            const int blockY = sy / 3 * 3;
            const int lean = (int)lroundf(h.shear * (blockY - h.fy) * h.S);
            const int tear = h.tears && rnd((blockY >> 3) + h.tearSeed) > 0.985 ? (int)lround((rnd(blockY + h.tearSeed) - 0.5) * 10) : 0;
            const uint8_t* src = (h.talk && r >= s_mY0 && r < s_mY0 + s_mRows) ? s_bakeM + (r - s_mY0) * s_bw : s_bake + r * s_bw;
            himRow(s_buf + yy * W, src, h.X - BPAD + lean + tear, CYAN, PINK);
        }

        s_tSq += micros() - tq; tq = micros();
        // 3. subtitles, up top
        {
            const int lh = 10 * subSz, by = (int)lroundf(22 * K);
            for (int i = 0; i < nSub; i++) {
                const int w = tw(subRows[i], subSz) + 10;
                fill(W / 2 - w / 2, by + i * lh - 1, w, lh + 2, BLACK);
                textC(W / 2, by + i * lh + 1, subRows[i], YELLOW, subSz);
            }
        }

        // 4. the strip along the bottom
        {
            const int big = s_big;
            fill(0, ly, W, lowerH, BLACK);
            fill(0, ly, W, (int)(2 * K), VPINK);
            const char* L1 = m == Moment::JOIN ? "WE INTERRUPT THIS SQUACHWATCH" : m == Moment::CHECK ? "VERIFYING TRANSMISSION" : m == Moment::DONE ? "WE NOW RETURN YOU TO"
                           : m == Moment::RETRY ? "PLEASE STAND BY" : m == Moment::BACK ? "SIGNAL LOST"
                           : m == Moment::LIVE ? "SQUACHWATCH LIVE" : "UPDATE IN PROGRESS";
            const int sm = big > 1 ? big - 1 : 1;          // the small lines grow with the panel too
            const bool lgN = K >= 2.2f;                      // and the number takes the big Bangers
            text((int)(8 * K), ly + (int)(7 * K), L1, YELLOW, big);
            if (m == Moment::LIVE) {
                text((int)(8 * K), ly + (int)(21 * K), s_liveLine, GREY, sm);
                text((int)(8 * K), ly + (int)(33 * K), "DON'T TOUCH THAT DIAL", (ptm / 600) % 2 ? GREY : WHITE, sm);
                char nb[8]; snprintf(nb, sizeof nb, "%d", s_liveBig);
                bangers(W - (int)(12 * K) - bw(nb, lgN), ly + (int)(10 * K), nb, lgN, VPINK);
            } else if (m == Moment::DOWN) {
                // the bar stops short of where "100%" would start, on every panel
                const int bx = (int)(8 * K), bwid = W - bx - (int)(12 * K) - bw("100%", lgN) - (int)(8 * K),
                          by = ly + (int)(21 * K), bh = (int)(9 * K), n = 20, lit = n * pct / 100;
                const float cw = (bwid - (n - 1) * 2) / (float)n;
                for (int i = 0; i < n; i++) fill((int)lroundf(bx + i * (cw + 2)), by, (int)ceilf(cw), bh, i < lit ? CYAN : DGREY);
                char p[8]; snprintf(p, sizeof p, "%d%%", pct);
                bangers(W - (int)(12 * K) - bw(p, lgN), ly + (int)(10 * K), p, lgN, VPINK);
                text((int)(8 * K), ly + (int)(33 * K), "DON'T TOUCH THAT DIAL", (ptm / 600) % 2 ? GREY : WHITE, sm);
            } else {
                char L2[96];
                if (m == Moment::JOIN) snprintf(L2, sizeof L2, "joining wifi...");
                else if (m == Moment::CHECK) snprintf(L2, sizeof L2, "signature and version");
                else if (m == Moment::DONE) snprintf(L2, sizeof L2, "YOUR REGULARLY SCHEDULED SQUACHWATCH");
                else if (m == Moment::RETRY) snprintf(L2, sizeof L2, "%s - again in %d s", s_why, retrySecs);
                else snprintf(L2, sizeof L2, "%s. %s is coming back", s_why, s_from);
                wrapRows(L2, W - (int)(16 * K), sm, [&](int i, const char* r) { text((int)(8 * K), ly + (int)(21 * K) + i * 10 * sm, r, GREY, sm); });
            }
            if (m == Moment::RETRY) { char c[6]; snprintf(c, sizeof c, "%d", retrySecs); bangersFX(W - (int)(34 * K), (int)(H * 0.22), c, true, WHITE, BLACK, BLACK); }
        }

        s_tTxt += micros() - tq; tq = micros();
        // 5. tape damage: scanlines, the tracking band, the freeze-frame lines
        for (int yy = s_y0 & 1; yy < rows; yy += 2) scanRow(s_buf + yy * W, W);
        {
            // the tracking band rolls through a third of the time, thinly
            const int band = (int)fmod(tm / 9, 3 * (H + 60)) - 30;
            if (band < H && band + (int)(11 * K) >= s_y0 && band < s_y0 + rows) for (int i = 0; i < (int)(40 * K); i++) {
                const int v = 150 + (int)(rnd(i + tm) * 105);
                fill((int)(rnd(i * 1.3 + tm / 40) * W), band + (int)(rnd(i * 2.9) * 10 * K), 3, 1, c565(v, v, v));
            }
            if (paused || rew) fill(0, (int)(rnd(ms / 60) * H), W, (int)(2 * K), c565(230, 230, 230));
        }

        // 6. the tape machine's own bits
        {
            const int big = s_big;
            text(8, 6, paused ? "PAUSE ||" : rew ? "<< REW" : "CH 1337", WHITE, big);
            if ((ms / 500) % 2 == 0) circ(W - 8 - tw("REC", big) - (int)(8 * K), (int)(9 * K), (int)(3 * K), RED);
            textR(W - 8, 6, "REC", WHITE, big);
            textR(W - 8, ly - (int)(12 * K), "NOV.22 1987", WHITE, big);
            char pl[20]; snprintf(pl, sizeof pl, "PLAY 0:00:%02d", (int)lround((m == Moment::DOWN ? pct : 100) * 0.42));
            text(8, ly - (int)(12 * K), pl, WHITE, big);
        }
        s_tTape += micros() - tq;
    push:
        { const uint32_t tw0 = micros(); waitPush(); s_tWait += micros() - tw0; }                          // the other buffer is free again
        pushRows(s_y0, rows);
        which ^= 1;
    }
    waitPush();
    if (!s_push) s_tft->endWrite();
}

void task(void*) {
    const uint32_t t0 = millis();
    uint32_t frames = 0, slow = 0;
    for (;;) {
        const uint32_t a = millis();
        frame(a - t0);
        const uint32_t dt = millis() - a;
        slow += dt;
        if (++frames % 20 == 0) {
            Serial.printf("[upd] screen: %lu ms a frame (bg %lu, him %lu, text %lu, tape %lu, wait %lu)\n", (unsigned long)(slow / 20),
                          (unsigned long)(s_tBg / 20000), (unsigned long)(s_tSq / 20000), (unsigned long)(s_tTxt / 20000), (unsigned long)(s_tTape / 20000), (unsigned long)(s_tWait / 20000));
            slow = 0; s_tBg = s_tSq = s_tTxt = s_tTape = s_tWait = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(dt < 50 ? 50 - dt : 1));   // up to ~20 frames a second, and a breath for the download
    }
}

}  // namespace

bool artReady() { return bindHeads(); }
void forgetArt() { s_headsBound = false; }

void begin(TFT_eSPI& tft, const char* from, const char* to) {
    s_tft = &tft;
    bindHeads();
    fit(tft.width(), tft.height());
    snprintf(s_from, sizeof s_from, "%s", from ? from : "");
    snprintf(s_to, sizeof s_to, "%s", to ? to : "");
#if defined(SQW_UPDATER)
    memcpy(s_glcdRam, UpdArt::GLCD, sizeof s_glcdRam);
#endif
    for (int i = 0; i < 32; i++) s_pal[i] = i < (int)(sizeof UpdArt::PAL / 2) ? UpdArt::PAL[i] : 0;
    // DMA-capable for TFT_eSPI's push; anywhere for a board's own pusher.
    for (auto& b : s_bufs) b = (uint16_t*)heap_caps_malloc(W * SH * 2, s_push ? MALLOC_CAP_8BIT : (MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
    if (!s_rib) workFrom((uint8_t*)malloc(WORK_BYTES));   // the updater has the heap; kept
    tft.setSwapBytes(true);
    if (!s_push) DMA_INIT(tft);
    clearBorders(s_bufs[0]);
    // Core 1: core 0 carries the WiFi, and the download must not wait on pictures.
    xTaskCreatePinnedToCore(task, "updscreen", 6144, nullptr, 1, nullptr, 1);
}
void set(Moment m, const char* why) {
    if (why) snprintf(s_why, sizeof s_why, "%s", why);
    s_m = m;
}
void progress(uint32_t got, uint32_t total) { s_total = total; s_got = got; }
void setPusher(PushFn push, WaitFn wait) { s_push = push; s_wait = wait; s_fb = nullptr; }
#if defined(BOOT_SIGNAL) && !defined(SQW_UPDATER)
void setFrameTarget(uint8_t* fb, int fw, int fh) {
    s_fb = fb; s_fbW = fw; s_fbH = fh;
    s_push = fb ? toFrame : nullptr; s_wait = nullptr;
}
// The same broadcast inside SquachWatch, for the boards whose own update is
// downloaded by SquachWatch itself (everything but the updater-layout CYDs):
// drawn from the loop into the frame (setFrameTarget first), no task.
bool beginInApp(TFT_eSPI& tft, uint8_t* lend, size_t len, const char* from, const char* to) {
    if (!bindHeads()) return false;
    s_tft = &tft;
    fit(s_fb ? s_fbW : tft.width(), s_fb ? s_fbH : tft.height());
    const size_t strip = (size_t)W * SH * 2;
    if (!lend || len < 2 * strip + 16 * 1024) return false;
    s_bufs[0] = (uint16_t*)lend;
    s_bufs[1] = (uint16_t*)(lend + strip);
    s_scratch = lend + 2 * strip;
    s_scratchLen = len - 2 * strip - WORK_BYTES;   // the check above leaves 16 KB
    workFrom(s_scratch + s_scratchLen);
    s_kPid = -1;
    snprintf(s_from, sizeof s_from, "%s", from ? from : "");
    snprintf(s_to, sizeof s_to, "%s", to ? to : "");
    for (int i = 0; i < 32; i++) s_pal[i] = i < (int)(sizeof UpdArt::PAL / 2) ? UpdArt::PAL[i] : 0;
    s_m = Moment::JOIN; s_got = s_total = 0;
    if (!s_push) { tft.setSwapBytes(true); DMA_INIT(tft); }
    clearBorders(s_bufs[0]);
    return true;
}
void drawInApp(uint32_t ms) { if (s_bufs[0]) frame(ms); }
void endInApp() {
    if (s_tft && !s_push) waitPush();
    if (sdBusRestore) sdBusRestore();   // the DMA set-up took the card's MISO (sd_log.h)
    s_bufs[0] = s_bufs[1] = nullptr;
    s_scratch = nullptr; s_scratchLen = 0; s_bake = nullptr; s_kPid = -1;
    workFrom(nullptr);
}
#endif
void retryAt(uint32_t when) { s_retryAt = when; }

#if defined(BOOT_SIGNAL) && !defined(SQW_UPDATER)   // the boot intro: SquachWatch only, never the updater
// ==== The boot intro, "Cold Open" ==========================================================
//
// Built from the recipe the owner made in the Boot Intro Lab's builder: a list
// of scenes, each with its length and its own little settings. It draws from
// the loop into the main screen's frame buffer, lent for the purpose, with the
// same strips, bake and tape effects as the updater's screen above.
namespace {

enum class SK : uint8_t { STATIC, NEWSFLASH, SHOT, CARD, BARS, HOME };   // NEWSFLASH: the WE INTERRUPT card (INTERRUPT is a chip register name)
enum class Say : uint8_t { MORE, BOOT, SIGNOFF, QUIP, NONE };
enum class Act : uint8_t { NONE, DASH_R, DASH_L, CUT, PUNCH };
struct Scene { SK k; uint16_t ms; uint8_t pose; uint8_t zoom; bool punch; int8_t side; bool flip; bool pink; Say say; Act act; };

// The owner's recipe, 2026-12-14 (6.55 s): switching on, and the first boot of a new version.
const Scene FULL[] = {
    { SK::STATIC,    350, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::NEWSFLASH, 600, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::SHOT,      750, UpdArt::IDLE0,     100, true,   0, false, false, Say::BOOT,    Act::NONE },
    { SK::SHOT,      500, UpdArt::IDLE0,     100, false,  1, false, false, Say::MORE,    Act::NONE },
    { SK::SHOT,      500, UpdArt::IDLE0,     100, false, -1, true,  false, Say::MORE,    Act::NONE },
    { SK::SHOT,      400, UpdArt::IDLE0,     115, false,  0, true,  false, Say::SIGNOFF, Act::NONE },
    { SK::SHOT,      810, UpdArt::LOOK0,      86, true,   0, false, true,  Say::MORE,    Act::NONE },
    { SK::CARD,      380, 0,                 100, false,  0, false, false, Say::MORE,    Act::DASH_R },
    { SK::CARD,       50, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::CARD,      350, 0,                 100, false,  0, false, false, Say::MORE,    Act::DASH_L },
    { SK::CARD,       40, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::CARD,     1110, 0,                 100, false,  0, false, false, Say::QUIP,    Act::PUNCH },
    { SK::CARD,       40, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::STATIC,    160, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::BARS,      300, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::STATIC,    210, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    // no white switch-on: the static cuts straight to the home screen (owner, 2026-12-14)
};
// The short version, for when the board restarts itself: just the second
// the same static and WE INTERRUPT card as the long one, then straight to
// the second half: the big SQUACHWATCH banner with him running under it,
// the face punch-in and the sign-off static (owner, 2026-12-14). About 3.6 s.
const Scene SHORT[] = {
    { SK::STATIC,    350, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::NEWSFLASH, 600, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::CARD,      380, 0,                 100, false,  0, false, false, Say::MORE,    Act::DASH_R },
    { SK::CARD,       50, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::CARD,      350, 0,                 100, false,  0, false, false, Say::MORE,    Act::DASH_L },
    { SK::CARD,       40, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::CARD,     1110, 0,                 100, false,  0, false, false, Say::QUIP,    Act::PUNCH },
    { SK::CARD,       40, 0,                 100, false,  0, false, false, Say::MORE,    Act::CUT },
    { SK::STATIC,    160, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::BARS,      300, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
    { SK::STATIC,    210, 0,                 100, false,  0, false, false, Say::MORE,    Act::NONE },
};

// the boot lines (ui_boot.cpp's own), said with his stutter
const char* const BOOT_LINES[] = {
    "Surveillance state? Not on my watch.", "Smile! I'm watching the watchers.", "No cameras were harmed. Yet.",
    "Privacy is dead. I'm the eulogy.", "Big Brother's ugly cousin, actually.", "I collect MAC addresses, not friends.",
    "They see everything. I see them too.", "Somewhere, a camera just got nervous.", "Not paranoid. Just well-informed.",
    "Trust no lens.", "Detecting nonsense since day one." };
const char* const SIGNOFF[] = { "S-s-stay paranoid.", "W-w-we're watching back.", "Eyes open. M-m-mine are.", "Back to the show." };
const char* const QUIPS[] = { "C-c-close enough for you?", "I see you s-s-seeing me.", "Personal space is a m-m-myth.",
                              "Boop. Y-y-you've been scanned.", "Adjust your t-t-tinfoil.", "Smile. You're on S-s-SquachWatch." };
const char* const STEPS[] = { "SCREEN", "SETTINGS", "WIFI RADIO", "BLUETOOTH", "SD CARD", "READY" };

const Scene* s_rec = nullptr;
int s_recN = 0;
uint32_t s_recTotal = 0, s_recHome = 0;
bool s_bootOn = false;
bool s_showCut = false;   // the show's cut: no STARTING bar
char s_bootLine[64] = "", s_ver[16] = "";
const char* s_signoff = SIGNOFF[0];
const char* s_quip = QUIPS[0];
int s_mdTop = 0, s_mdBot = 0, s_lgTop = 0, s_lgBot = 0;   // the extents of SQUACHWATCH in each Bangers size

// ---- drawing helpers for the intro ----
const UpdArt::Glyph* letter(char c, bool lg) {
    const char* p = strchr(UpdArt::BANGL_CHARS, c);
    if (!p) return nullptr;
    return &(lg ? UpdArt::BANGL_LG : UpdArt::BANGL_MD)[p - UpdArt::BANGL_CHARS];
}
int wordW(const char* s, bool lg) { int w = 0; for (; *s; s++) if (const auto* g = letter(*s, lg)) w += g->adv; return w; }
void wordExtent(const char* s, bool lg, int& top, int& bot) {
    top = 99; bot = 0;
    for (; *s; s++) if (const auto* g = letter(*s, lg)) { top = min(top, (int)g->yo); bot = max(bot, g->yo + g->h); }
}
// a Bangers word at scale sc, each source pixel a whole block; dx, dy move it by source pixels (the outline)
void word(float x, int y, const char* s, bool lg, float sc, uint16_t c, int dx = 0, int dy = 0) {
    int adv = 0;
    for (; *s; s++) {
        const auto* g = letter(*s, lg);
        if (!g) continue;
        for (int r = 0; r < g->h; r++) {
            const int sy = g->yo + r + dy;
            const int y0 = y + (int)floorf(sy * sc), y1 = y + (int)floorf((sy + 1) * sc);
            if (y1 <= s_y0 || y0 >= s_y0 + SH) continue;
            const uint32_t bits = g->rows[r];
            for (int col = 0; col < g->w; col++) if (bits & (1u << col)) {
                const int sx = adv + g->xo + col + dx;
                const int x0 = (int)floorf(x + sx * sc), x1 = (int)floorf(x + (sx + 1) * sc);
                fill(x0, y0, x1 - x0, y1 - y0, c);
            }
        }
        adv += g->adv;
    }
}
void roundBox(int x, int y, int w, int h, int r, uint16_t c) {
    fill(x + r, y, w - 2 * r, h, c);
    for (int i = 0; i < r; i++) {   // the corners, a row at a time
        const int d = r - (int)lroundf(sqrtf((float)(r * r - (r - i) * (r - i))));
        fill(x + d, y + i, w - 2 * d, 1, c);
        fill(x + d, y + h - 1 - i, w - 2 * d, 1, c);
    }
    fill(x, y + r, r, h - 2 * r, c); fill(x + w - r, y + r, r, h - 2 * r, c);
}
void tri(float ax, float ay, float bx, float by, float cx, float cy, uint16_t col) {
    const int y0 = (int)floorf(min(ay, min(by, cy))), y1 = (int)ceilf(max(ay, max(by, cy)));
    for (int y = max(y0, s_y0); y <= min(y1, s_y0 + SH - 1); y++) {
        float lo = 1e9f, hi = -1e9f;
        const float P[3][2] = { { ax, ay }, { bx, by }, { cx, cy } };
        for (int e = 0; e < 3; e++) {
            const float* a = P[e]; const float* b = P[(e + 1) % 3];
            if ((y < a[1] && y < b[1]) || (y > a[1] && y > b[1]) || a[1] == b[1]) continue;
            const float x = a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]);
            lo = min(lo, x); hi = max(hi, x);
        }
        if (hi >= lo) fill((int)lo, y, (int)(hi - lo) + 1, 1, col);
    }
}
// static: dots scattered a row at a time
void snowRows(uint32_t q, int rows) {
    const int per = max(4, (int)(2200 * K * K / H));
    for (int yy = 0; yy < rows; yy++) {
        uint16_t* o = s_buf + yy * W;
        for (int x = 0; x < W; x++) o[x] = c565(20, 20, 24);
        uint32_t h = (uint32_t)(s_y0 + yy) * 2654435761u ^ q * 40503u;
        for (int i = 0; i < per; i++) {
            h = h * 1664525u + 1013904223u;
            const int x = (int)((h >> 8) % (uint32_t)(W - 1));
            const int v = 60 + (int)((h >> 20) % 190);
            o[x] = o[x + 1] = c565(v, v, v);
        }
    }
}
void ribsRows(int rows, const uint16_t* tones, uint32_t ms) {
    const double rw = 30 * K, slope = sin(ms / 1700.0) * 0.9, off = ms / 14.0;
    const int rwi = max(4, (int)lround(rw));
    for (int i = 0; i < W + rwi && i < RIB_N; i++) { const int u = (i % rwi) * 100 / rwi; s_rib[i] = tones[u < 12 ? 0 : u < 45 ? 1 : u < 80 ? 2 : 3]; }
    for (int yy = 0; yy < rows; yy++) {
        int pos = (int)fmod((s_y0 + yy) * slope + off, (double)rwi);
        if (pos < 0) pos += rwi;
        memcpy(s_buf + yy * W, s_rib + pos, W * 2);
    }
}
void barsRows(int rows) {
    static const uint16_t TOP[7] = { c565(192, 192, 192), c565(192, 192, 0), c565(0, 192, 192), c565(0, 192, 0), c565(192, 0, 192), c565(192, 0, 0), c565(0, 0, 192) };
    static const uint16_t MID[7] = { c565(0, 0, 192), c565(19, 19, 19), c565(192, 0, 192), c565(19, 19, 19), c565(0, 192, 192), c565(19, 19, 19), c565(192, 192, 192) };
    for (int yy = 0; yy < rows; yy++) {
        const int y = s_y0 + yy; uint16_t* o = s_buf + yy * W;
        for (int x = 0; x < W; x++) { const int b = x * 7 / W; o[x] = y < H * 0.67 ? TOP[b] : y < H * 0.75 ? MID[b] : c565(16, 16, 16); }
    }
}
// Squachy's baked rows into this strip, his top-left at (X, Y)
void himRows(int rows, int X, int Y, bool talk) {
    for (int yy = 0; yy < rows; yy++) {
        const int r = s_y0 + yy - Y;
        if (r < 0 || r >= s_bh) continue;
        const uint8_t* src = (talk && r >= s_mY0 && r < s_mY0 + s_mRows) ? s_bakeM + (r - s_mY0) * s_bw : s_bake + r * s_bw;
        himRow(s_buf + yy * W, src, X - BPAD, CYAN, PINK);
    }
}

void bootFrame(uint32_t ms) {
    const float k = K;
    const int big = s_big;
    // which scene, and how far into it
    uint32_t at = ms, st = 0; int si = 0;
    for (; si < s_recN; si++) { if (at < s_rec[si].ms) break; at -= s_rec[si].ms; st += s_rec[si].ms; }
    if (si >= s_recN) { si = s_recN - 1; at = s_rec[si].ms; }
    const Scene& sc = s_rec[si];
    const float prog = min(1.0f, ms / (float)max((uint32_t)1, (uint32_t)(s_recTotal - s_recHome)));
    // what he is saying, from when; where the run of card scenes began
    const char* line = nullptr; uint32_t lineAt = 0, cardAt = st;
    { uint32_t s0 = 0;
      for (int j = 0; j <= si; s0 += s_rec[j].ms, j++) {
          const Scene& sj = s_rec[j];
          if (sj.k == SK::SHOT) {
              if (sj.say == Say::BOOT) { line = s_bootLine; lineAt = s0 + 150; }
              else if (sj.say == Say::SIGNOFF) { line = s_signoff; lineAt = s0 + 80; }
              else if (sj.say == Say::NONE) line = nullptr;
          }
          if (sj.k == SK::CARD && (j == 0 || s_rec[j - 1].k != SK::CARD)) cardAt = s0;
      } }

    // the strip's layout: the title on the left, the version, steps and status stacked right
    const int pad = (int)lroundf(4 * k);
    const int rightH = 8 * big + pad + 8 * big;
    // the show's cut has no strip: its room goes to him, so the face punch-in fills the screen
    const int lowerH = s_showCut ? (int)lroundf(4 * k) : (int)(2 * k) + pad + max(s_mdBot - s_mdTop, rightH) + pad, ly = H - lowerH;
    const int titleY = ly + (int)(2 * k) + pad - s_mdTop, row1 = ly + (int)(2 * k) + pad, row2 = row1 + 8 * big + pad;
    const int step = min(5, (int)(prog * 6));

    // ---- the work done once a frame ----
    bool drawHim = false, talk = false; int hx = 0, hy = 0;
    char subRows[4][72]; int nSub = 0;
    // the banner (card scenes)
    const int szB = K > 1 ? 3 : 2; const float scl = K > 1 ? 2.0f : 1.5f;
    const int gap = (int)lroundf(4 * k), bandY = (int)lroundf(18 * k);
    const int thisY = bandY + (int)(2 * k) + gap, bTitleY = thisY + 8 * szB + gap - (int)lroundf((2 + s_lgTop) * scl);
    const int subY = bTitleY + (int)lroundf((2 + s_lgBot) * scl) + gap, bandH = subY + 8 * szB + gap + (int)(2 * k) - bandY;
    const int areaTop = bandY + bandH;
    const uint32_t q = ms - cardAt;   // into the card run
    // the speech bubble (the face punch-in)
    bool bubble = false; int bbx = 0, bby = 0, bbw = 0, bbh = 0, bLh = 0, bPad = 0; float tipX = 0, tipY = 0;
    char bRows[4][40]; int nB = 0;
    // speed lines (the dashes)
    int dashDir = 0, dashX0 = 0, dashTop = 0;

    if (sc.k == SK::SHOT) {
        int pid = sc.pose;
        if (pid == UpdArt::IDLE0) pid = (ms / 450) % 2 ? UpdArt::IDLE1 : UpdArt::IDLE0;
        const Pic& P = PICS[pid];
        float z = sc.zoom / 100.0f;
        if (sc.punch && at < 200) z *= 1.25f - at / 200.0f * 0.25f;
        const int margin = (int)lroundf(6 * k);
        float S = z * (H / 240.0f);
        S = min(S, (W - 2 * margin - 8 * k) / P.w);
        const uint32_t blk = ms / 110;
        const int jx = (int)lround((rnd(blk) - 0.5) * 6 * k), jy = (int)lround((rnd(blk + 0.3) - 0.5) * 3 * k);
        const float room = max(0.0f, (W - 2 * margin - P.w * S) / 2 - 4 * k);
        hx = (int)lroundf(W / 2.0f - P.w * S / 2 + sc.side * room + max(-room, min(room, (float)jx)));
        hy = margin + 2 + jy;
        const int n = line ? max(0, min((int)strlen(line), (int)((int32_t)(ms - lineAt) / 32))) : 0;
        talk = sc.say != Say::NONE && line && ms > lineAt && n < (int)strlen(line) && line[n] != ' ' && pid != UpdArt::LOOK0 && (ms / 120) % 2 == 0 && P.mx >= 0;
        drawHim = bake(P, pid, S, sc.flip, (int)lroundf(3 * k), 0, ly - hy + 4, P.mx >= 0 ? (int)lroundf(P.mh * 1.8f) : 0);
        if (sc.say != Say::NONE && line && n > 0) {
            char part[96]; snprintf(part, sizeof part, "%.*s", n, line);
            wrapRows(part, W - (int)(24 * k), big, [&](int i, const char* r) { if (nSub < 4) snprintf(subRows[nSub++], 72, "%s", r); });
        }
    } else if (sc.k == SK::CARD && (sc.act == Act::DASH_R || sc.act == Act::DASH_L)) {
        const bool right = sc.act == Act::DASH_R;
        const float u = min(1.0f, at / (float)sc.ms);
        const float x = right ? -40 + u * (W * 0.7f + 40) : W + 40 - u * (W * 0.7f + 40);
        const int f = (ms / 120) % 2;
        const bool alt = (ms / 90) % 2;
        const int bid = right ? (alt ? UpdArt::PULL0 : UpdArt::STRAIN0) + f : (alt ? UpdArt::DANCE0 : UpdArt::PULL0) + f;
        const Pic& P = UpdArt::BODY_PICS[bid];
        const float hop = fabsf(sinf(ms / 55.0f)) * 9 * k;
        const int foot = ly + 6;
        hx = (int)lroundf(right ? x - P.fx : x - (P.w - P.fx));
        hy = (int)lroundf(foot - hop - (P.fy + 2));
        drawHim = bake(P, 100 + bid, 1.0f, !right, (int)lroundf(3 * k), 0, H, 0);
        dashDir = right ? 1 : -1; dashX0 = (int)lroundf(x - 65); dashTop = (int)lroundf(foot - 110 - hop);
    } else if (sc.k == SK::CARD && sc.act == Act::PUNCH && at >= 50) {
        const Pic& P = PICS[UpdArt::CHEER0];
        // the boot crops in on his face; the show's cut keeps his whole head, hair to chin
        const float faceTop = s_showCut ? 0.0f : P.fy - 48, faceBot = P.mx >= 0 ? P.my + P.mh + 14 : P.fy + 52;
        const float S = (ly - areaTop) * (s_showCut ? 0.94f : 1.05f) / (faceBot - faceTop);
        const int shake = at < 260 ? (int)lround((rnd(ms / 30) - 0.5) * 8 * k) : 0;
        hx = (int)lroundf(W / 2.0f - P.fx * S) + shake;
        hy = (int)lroundf(areaTop + (ly - areaTop) / 2.0f - (faceTop + faceBot) / 2 * S) + shake / 2;
        const char* say = sc.say == Say::NONE ? "" : s_quip;
        const int L = (int)strlen(say);
        const int n = L ? max(0, min(L, (int)((int32_t)(at - 140) / 24))) : 0;
        talk = L ? (n < L && say[n] != ' ' && (ms / 110) % 2 == 0) : (ms / 110) % 2 == 0;
        drawHim = bake(P, UpdArt::CHEER0, S, false, (int)lroundf(4 * k), 0, ly - hy + 4, (int)lroundf(P.mh * 1.8f));
        if (n > 0) {
            bubble = true;
            bPad = (int)lroundf(5 * k); bLh = 10 * big;
            const float faceL = W / 2.0f - 50 * S;
            bbx = (int)lroundf(6 * k); bbw = max((int)(70 * k), (int)lroundf(faceL - 2 * k - bbx));
            const int maxC = max(6, (bbw - 2 * bPad) / (6 * big));
            // wrap the whole line, then show only what has been said
            char cur[40] = ""; const char* s = say;
            while (*s && nB < 4) {
                while (*s == ' ') s++;
                char w[32]; int wl = 0; while (*s && *s != ' ' && wl < 31) w[wl++] = *s++; w[wl] = 0;
                if (!wl) break;
                if (cur[0] && (int)(strlen(cur) + 1 + wl) > maxC) { snprintf(bRows[nB++], 40, "%s", cur); snprintf(cur, sizeof cur, "%s", w); }
                else { char t2[48]; snprintf(t2, sizeof t2, "%s%s%s", cur, cur[0] ? " " : "", w); snprintf(cur, sizeof cur, "%s", t2); }
            }
            if (cur[0] && nB < 4) snprintf(bRows[nB++], 40, "%s", cur);
            int left = n;
            for (int i = 0; i < nB; i++) { const int rl = (int)strlen(bRows[i]); if (left < rl) bRows[i][max(0, left)] = 0; left -= rl + 1; }
            bbh = nB * bLh + 2 * bPad - 2; bby = (int)lroundf(areaTop + 4 * k);
            tipX = hx + (P.mx + P.mw / 2.0f) * S - 8 * S; tipY = hy + (P.my + P.mh / 2.0f) * S;
        }
    }

    if (!s_push) s_tft->startWrite();
    int which = 0;
    for (s_y0 = 0; s_y0 < H; s_y0 += SH) {
        const int rows = min(SH, H - s_y0);
        s_buf = s_bufs[which];
        if (!s_buf) break;
        bool tape = true, osd = false, strip = false;
        switch (sc.k) {
            case SK::STATIC: snowRows(ms / 40, rows); text(8, 6, "CH 1337", WHITE, big); tape = false; break;
            case SK::BARS: barsRows(rows); text(8, 6, "CH 1337", WHITE, big); break;
            case SK::NEWSFLASH: {
                for (int yy = 0; yy < rows; yy++) memset(s_buf + yy * W, 0, W * 2);
                const int y = (int)(H * 0.3f), sz = K > 1 ? 3 : 2;
                if ((ms / 260) % 4 != 3) textC(W / 2, y, "WE INTERRUPT", WHITE, sz);
                textC(W / 2, y + (int)(26 * k), "YOUR REGULARLY SCHEDULED", WHITE, sz - 1);
                textC(W / 2, y + (int)(40 * k), "PROGRAMMING", WHITE, sz - 1);
                break;
            }
            case SK::HOME: {   // the set warming up: a line, then the picture opening from it
                for (int yy = 0; yy < rows; yy++) memset(s_buf + yy * W, 0, W * 2);
                const float pp = at / (float)sc.ms;
                if (pp < 0.25f) { const int w = (int)(W * pp * 4); fill((W - w) / 2, H / 2 - 1, w, 2, WHITE); }
                else { const int h = max(2, (int)(H * min(1.0f, pp * pp * 1.4f))); fill(0, (H - h) / 2, W, h, WHITE); }
                tape = false;
                break;
            }
            case SK::SHOT:
                ribsRows(rows, PAL[sc.pink ? 1 : 0], ms);
                if (drawHim) himRows(rows, hx, hy, talk);
                {   // subtitles, up top
                    const int lh = 10 * big, by = (int)lroundf(22 * k);
                    for (int i = 0; i < nSub; i++) { const int w = tw(subRows[i], big) + 10; fill(W / 2 - w / 2, by + i * lh - 1, w, lh + 2, BLACK); textC(W / 2, by + i * lh + 1, subRows[i], YELLOW, big); }
                }
                osd = strip = true;
                break;
            case SK::CARD:
                ribsRows(rows, PAL[1], ms);
                if (sc.act == Act::CUT) {
                    for (int y = max(areaTop, s_y0); y < min(ly, s_y0 + rows); y++) if ((y & 1) == 0) { const int v = 80 + (int)(rnd(y + ms) * 170); fill(0, y, W, 1, c565(v, v, v)); }
                } else if (sc.act == Act::PUNCH && at < 50) {
                    fill(0, areaTop, W, ly - areaTop, WHITE);
                } else {
                    if (dashDir) for (int i = 0; i < 7; i++) {
                        const int len = (int)((18 + rnd(i + ms / 60) * 40) * k);
                        fill(dashDir > 0 ? dashX0 + 30 - len : dashX0 + 100, dashTop + 30 + i * 11, len, 2, i % 2 ? CYAN : YELLOW);
                    }
                    if (drawHim) himRows(rows, hx, hy, talk);
                    if (bubble) {
                        const int r = (int)lroundf(4 * k);
                        tri(bbx + bbw - 2, bby + bbh * 0.35f - 1, tipX + 1, tipY, bbx + bbw - 2, bby + bbh * 0.75f + 1, BLACK);
                        roundBox(bbx - 1, bby - 1, bbw + 2, bbh + 2, r, BLACK);
                        roundBox(bbx, bby, bbw, bbh, r, WHITE);
                        tri(bbx + bbw - 3, bby + bbh * 0.35f, tipX, tipY, bbx + bbw - 3, bby + bbh * 0.75f, WHITE);
                        for (int i = 0; i < nB; i++) text(bbx + bPad, bby + bPad + i * bLh, bRows[i], BLACK, big);
                    }
                }
                // the banner over him
                fill(0, bandY, W, bandH, BLACK); fill(0, bandY, W, (int)(2 * k), VPINK); fill(0, bandY + bandH - (int)(2 * k), W, (int)(2 * k), CYAN);
                if (q > 60) textC(W / 2, thisY, "THIS IS", WHITE, szB);
                if (q > 200) {
                    const int jx = q < 360 ? (int)lround((rnd(q / 40) - 0.5) * 16 * k) : 0;
                    const float wW = (wordW("SQUACHWATCH", true) + 4) * scl;
                    const float x0 = W / 2.0f + jx - wW / 2 + 2 * scl;
                    const int y0 = bTitleY + (int)lroundf(2 * scl);
                    word(x0 - 3 * k, y0, "SQUACHWATCH", true, scl, CYAN);
                    word(x0 + 3 * k, y0, "SQUACHWATCH", true, scl, PINK);
                    const int O[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                    for (auto& o : O) word(x0, y0, "SQUACHWATCH", true, scl, BLACK, o[0], o[1]);
                    word(x0, y0, "SQUACHWATCH", true, scl, YELLOW);
                }
                if (q > 380) {
                    static const char BRAND[] = "TALKING SASQUACH";
                    const int shown = min((int)sizeof BRAND - 1, (int)((q - 380) / 28));
                    char part[20]; snprintf(part, sizeof part, "%.*s", shown, BRAND);
                    const int x = W / 2 - tw(BRAND, szB) / 2;
                    text(x - (int)k, subY, part, CYAN, szB); text(x + (int)k, subY, part, PINK, szB);
                    text(x, subY, part, WHITE, szB); text(x + 1, subY, part, WHITE, szB);
                    if (shown < (int)sizeof BRAND - 1 && (q / 90) % 2) fill(x + tw(part, szB), subY, 5 * szB, 8 * szB, WHITE);
                }
                osd = strip = true;
                break;
        }
        if (strip && !s_showCut) {   // the strip along the bottom (not in the show's cut)
            fill(0, ly, W, lowerH, BLACK); fill(0, ly, W, (int)(2 * k), VPINK);
            word(8 * k, titleY, "SQUACHWATCH", false, 1.0f, VPINK);
            textR(W - (int)(8 * k), row1, s_ver, GREY, big);
            const int vx = W - (int)(8 * k) - tw(s_ver, big), bw_ = (int)(7 * k), g2 = (int)(2 * k), x0 = vx - (int)(8 * k) - 6 * bw_ - 5 * g2;
            const bool ready = step >= 5;
            for (int i = 0; i < 6; i++) fill(x0 + i * (bw_ + g2), row1, bw_, 7 * big, i <= step ? (ready ? GREEN : CYAN) : DGREY);
            char st2[32]; snprintf(st2, sizeof st2, ready ? "READY" : "STARTING %s...", STEPS[step]);
            textR(W - (int)(8 * k), row2, st2, ready ? GREEN : CYAN, big);
        }
        if (tape) {   // scanlines and the tracking band
            for (int yy = s_y0 & 1; yy < rows; yy += 2) scanRow(s_buf + yy * W, W);
            const int band = (int)fmod(ms / 9.0, (double)(H + 60)) - 30;
            const int nb = (int)((sc.k == SK::NEWSFLASH ? 60 : 40) * k);
            if (band + (int)(11 * k) >= s_y0 && band < s_y0 + rows) for (int i = 0; i < nb; i++) {
                const int v = 150 + (int)(rnd(i + ms) * 105);
                fill((int)(rnd(i * 1.3 + ms / 40.0) * W), band + (int)(rnd(i * 2.9) * 10 * k), 3, 1, c565(v, v, v));
            }
        }
        if (osd) {   // the tape machine's own bits
            text(8, 6, "CH 1337", WHITE, big);
            if ((ms / 500) % 2 == 0) circ(W - 8 - tw("REC", big) - (int)(8 * k), (int)(9 * k), (int)(3 * k), RED);
            textR(W - 8, 6, "REC", WHITE, big);
            const int y = ly - (int)(12 * k), h = 8 * big + 4;
            char pl[20]; snprintf(pl, sizeof pl, "PLAY 0:00:%02d", (int)(ms / 1000));
            fill(5, y - 2, tw(pl, big) + 6, h, BLACK); text(8, y, pl, WHITE, big);
            const char* dt = "NOV.22 1987";
            fill(W - 11 - tw(dt, big), y - 2, tw(dt, big) + 6, h, BLACK); textR(W - 8, y, dt, WHITE, big);
        }
        waitPush();
        pushRows(s_y0, rows);
        which ^= 1;
    }
    waitPush();
    if (!s_push) s_tft->endWrite();
}

void stutter(const char* s, char* out, size_t cap) {
    const char c = s[0];
    if (isalpha((unsigned char)c)) { const char l = (char)tolower(c); snprintf(out, cap, "%c-%c-%c%s", c, l, l, s + 1); }
    else snprintf(out, cap, "%s", s);
}

}  // namespace

void setShowCut(bool on) { s_showCut = on; }
bool beginBoot(TFT_eSPI& tft, uint8_t* lend, size_t len, bool full, const char* version) {
    if (!bindHeads()) return false;
    s_tft = &tft;
    fit(tft.width(), tft.height());
    const size_t strip = (size_t)W * SH * 2;
    if (!lend || len < 2 * strip + 16 * 1024) return false;
    s_bufs[0] = (uint16_t*)lend;
    s_bufs[1] = (uint16_t*)(lend + strip);
    s_scratch = lend + 2 * strip;
    s_scratchLen = len - 2 * strip - WORK_BYTES;   // the check above leaves 16 KB
    workFrom(s_scratch + s_scratchLen);
    s_kPid = -1;
    for (int i = 0; i < 32; i++) s_pal[i] = i < (int)(sizeof UpdArt::PAL / 2) ? UpdArt::PAL[i] : 0;
    s_rec = full ? FULL : SHORT;
    s_recN = full ? (int)(sizeof FULL / sizeof FULL[0]) : (int)(sizeof SHORT / sizeof SHORT[0]);
    s_recTotal = s_recHome = 0;
    for (int i = 0; i < s_recN; i++) { s_recTotal += s_rec[i].ms; if (s_rec[i].k == SK::HOME) s_recHome += s_rec[i].ms; }
    const uint32_t r = esp_random();
    stutter(BOOT_LINES[r % (sizeof BOOT_LINES / sizeof BOOT_LINES[0])], s_bootLine, sizeof s_bootLine);
    s_signoff = SIGNOFF[(r >> 8) % (sizeof SIGNOFF / sizeof SIGNOFF[0])];
    s_quip = QUIPS[(r >> 16) % (sizeof QUIPS / sizeof QUIPS[0])];
    // "v1.54.0", without the build's git suffix
    snprintf(s_ver, sizeof s_ver, "%s%s", (version && version[0] == 'v') ? "" : "v", version ? version : "");
    if (char* d = strchr(s_ver, '-')) *d = 0;
    wordExtent("SQUACHWATCH", false, s_mdTop, s_mdBot);
    wordExtent("SQUACHWATCH", true, s_lgTop, s_lgBot);
    s_bootOn = true;
    if (!s_push) DMA_INIT(tft);
    {   // black around the picture, with the panel's own byte order
        const bool swap = tft.getSwapBytes();
        tft.setSwapBytes(true);
        clearBorders(s_bufs[0]);
        tft.setSwapBytes(swap);
    }
    return true;
}
bool drawBoot(uint32_t ms) {
    if (!s_bootOn || ms >= s_recTotal) return false;
    const bool swap = s_tft->getSwapBytes();
    s_tft->setSwapBytes(true);
    bootFrame(ms);
    s_tft->setSwapBytes(swap);
    return true;
}
void endBoot() {
    if (s_tft) waitPush();
    if (sdBusRestore) sdBusRestore();   // the DMA set-up took the card's MISO (sd_log.h)
    s_bootOn = false;
    s_bufs[0] = s_bufs[1] = nullptr;
    s_scratch = nullptr; s_scratchLen = 0; s_bake = nullptr; s_kPid = -1;
    workFrom(nullptr);
}
#endif  // BOOT_SIGNAL

}  // namespace UpdScreen

#endif  // SQW_UPDATER || BOOT_SIGNAL
