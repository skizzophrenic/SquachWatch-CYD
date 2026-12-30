#if defined(TAB5) && !defined(CROWPANEL_P4)
#include "tab5_blit.h"
#include "tab5_panel.h"
#include "tab5_board.h"
#include "serious.h"
#include "frame_push.h"
#include <Arduino.h>
#include <string.h>

// THE MAPPING. M5GFX at rotation 1 puts logical landscape pixel (X, Y) of the
// 1280x720 picture at native (nx, ny) = (719 - Y, X) in the 720x1280
// framebuffer (Panel_FrameBufferBase::drawPixelPreclipped: for r=1, y is
// flipped then x and y swap). Checked on the board against M5GFX's own
// drawPixel/readPixel before the app was flashed (tab5_paneltest.cpp's self
// test). So a logical column becomes a native ROW, read top-down and laid
// right-to-left, which is exactly the direction a PSRAM framebuffer likes to
// be written in.

// The film in full colour (SQW_FILM16, see frame_push.h): the show fills the
// film's place in its 8-bit frame with FILM_KEY and hands its RGB565 picture
// over for the NEXT push only; wherever the frame still holds the key when the
// columns are written, the picture's pixel goes instead of the table's colour.
namespace FramePush {
static Film16 s_filmNext = {};
static bool   s_filmSet = false;
void setFilm(const Film16& f) { s_filmNext = f; s_filmSet = true; }
bool filmTakeForTab5(Film16& out) { out = s_filmSet ? s_filmNext : Film16{}; s_filmSet = false; return out.pix != nullptr; }
}  // namespace FramePush

namespace Tab5Blit {
namespace {

FramePush::Film16 s_film = {};
bool    s_filmOn = false;
int16_t s_filmRow[TAB5_LOGICAL_H];
int16_t s_filmCol[TAB5_LOGICAL_W];

uint16_t s_lut[256];
bool     s_lutReady = false;

// One hash per PAIR of logical columns: the frame is 8-bit and the two bytes
// at (row, x) and (row, x+1) are one aligned 16-bit load, so a pair costs the
// same strided walk as a column would. Columns outside the frame hash as 0.
const int32_t MAX_PAIRS = TAB5_LOGICAL_W / 2 + 1;
// One set for each of the two pictures (Tab5Panel::hidden()): what a column is
// compared with is what that picture holds, not what the glass shows.
uint32_t s_pairHash[2][MAX_PAIRS];
bool     s_valid[2] = { false, false };
const uint8_t* s_lastSrc = nullptr;
int32_t  s_lastW = 0, s_lastH = 0;
uint32_t s_pushCount = 0;
int32_t  s_lastRows = 0;

// One native row, 720 pixels: 360 words, each holding the same colour twice
// (the two native pixels one logical pixel covers across). Static: internal
// RAM, no allocation to fail.
uint32_t s_stage[TAB5_NATIVE_W / 2];

inline uint32_t pairHash(const uint8_t* p, int32_t stride, int32_t h, bool two) {
    uint32_t hsh = 2166136261u;
    if (two) {
        for (int32_t r = 0; r < h; r++) {
            uint16_t v; memcpy(&v, p + (size_t)r * stride, 2);
            hsh ^= v; hsh *= 16777619u;
        }
    } else {
        for (int32_t r = 0; r < h; r++) { hsh ^= p[(size_t)r * stride]; hsh *= 16777619u; }
    }
    return hsh;
}

// Logical column `fx` of the frame (h rows, placed at logical y) into the
// staging row. Panel row Y = (y + r) * SCALE + s for s in 0..SCALE-1 lands at
// native x = 719 - Y; the SCALE native pixels of one logical pixel are
// adjacent, so with SCALE 2 they are one word at index 359 - (y + r).
// Half a turn round (Tab5Panel::flipped()): logical (X, Y) is panel
// (1279 - X, 719 - Y), so native (Y, 1279 - X): the word index is ly itself
// and the column lands on native rows counted from the bottom.
inline void expandCol(const uint8_t* src, int32_t w, int32_t h, int32_t fx, int32_t y, bool flip) {
    memset(s_stage, 0, sizeof s_stage);
    const uint8_t* p = src + fx;
    // The film's column, when this column crosses it: the picture's own pixels where the frame holds the key.
    const uint16_t* fcol = nullptr;
    int32_t fr0 = 0, fr1 = 0;
    if (s_filmOn && fx >= s_film.x0 && fx < s_film.x0 + s_film.dw) {
        fcol = s_film.pix + s_filmCol[fx - s_film.x0];
        fr0 = s_film.y0; fr1 = s_film.y0 + s_film.dh;
    }
    for (int32_t r = 0; r < h; r++) {
        const int32_t ly = y + r;
        if (ly < 0 || ly >= TAB5_LOGICAL_H) continue;
        const uint8_t px = p[(size_t)r * w];
        uint32_t c;
        if (fcol && px == FramePush::FILM_KEY && r >= fr0 && r < fr1)
            c = __builtin_bswap16(fcol[(size_t)s_filmRow[r - fr0] * s_film.sw]);   // wire order -> a framebuffer word
        else c = s_lut[px];
        s_stage[flip ? ly : (TAB5_NATIVE_W / TAB5_SCALE - 1) - ly] = c | (c << 16);
    }
}

}  // namespace

void begin() {
    for (int i = 0; i < 256; i++) {
        // rgb332Wire() is SPI wire order (high byte first); a framebuffer
        // word wants the plain value.
        const uint16_t wire = FramePush::rgb332Wire((uint8_t)i);
        uint16_t c = (uint16_t)((wire >> 8) | (wire << 8));
#if SQW_SERIOUS
        c = Serious::look(c);        // night red and daylight, in SERIOUS MODE
#endif
        s_lut[i] = c;
    }
    s_lutReady = true;
    invalidate();
}

void invalidate() { s_valid[0] = s_valid[1] = false; }
int32_t lastRows() { return s_lastRows; }

bool push(const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!Tab5Panel::up() || !src || !s_lutReady) return false;
    if (w <= 0 || h <= 0 || h > TAB5_LOGICAL_H) return false;
    if (src != s_lastSrc || w != s_lastW || h != s_lastH) {
        invalidate();
        s_lastSrc = src; s_lastW = w; s_lastH = h;
    }
    int k = 0;
    uint8_t* const fb = reinterpret_cast<uint8_t*>(Tab5Panel::hidden(k));
    uint32_t* const rec = s_pairHash[k];
    const bool full = !s_valid[k];
    const bool flip = Tab5Panel::flipped();
    // A few columns go out whatever they hold, across the screen and round
    // again, so a hash collision cannot leave a wrong one there for the rest
    // of the session. (That was a whole picture every 64th push, and a hitch.)
    const int32_t AGAIN = 5, turn = (int32_t)(s_pushCount++ / 2 * AGAIN % MAX_PAIRS);
    // The film for this push, if the show handed one: its row and column maps (frame -> picture).
    s_filmOn = false;
    {
        FramePush::Film16 f;
        if (FramePush::filmTakeForTab5(f) && f.sw > 0 && f.sh > 0 && f.dw > 0 && f.dh > 0 &&
            f.dw <= TAB5_LOGICAL_W && f.dh <= TAB5_LOGICAL_H) {
            s_film = f; s_filmOn = true;
            for (int32_t i = 0; i < f.dh; i++) s_filmRow[i] = (int16_t)(i * f.sh / f.dh);
            for (int32_t i = 0; i < f.dw; i++) s_filmCol[i] = (int16_t)(i * f.sw / f.dw);
        }
    }

    const uint32_t lineBytes = Tab5Panel::lineBytes();
    int32_t rows = 0;
    int32_t runStart = -1, runRows = 0;   // the native rows written since the last sync
    auto flush = [&]() {
        if (runRows > 0) Tab5Panel::sync(fb + (size_t)runStart * lineBytes, (uint32_t)runRows * lineBytes);
        runStart = -1; runRows = 0;
    };
    for (int32_t fx = 0; fx < w; fx += 2) {
        const bool two = fx + 1 < w;
        const int32_t pi = fx >> 1;
        const uint32_t hsh = pairHash(src + fx, w, h, two);
        // A film plays over columns whose 8-bit frame never changes (the key stays the key), so they always go out.
        const bool inFilm = s_filmOn && fx + 1 >= s_film.x0 && fx < s_film.x0 + s_film.dw;
        const bool changed = full || inFilm || pi >= MAX_PAIRS || hsh != rec[pi] || (pi >= turn && pi < turn + AGAIN);
        if (pi < MAX_PAIRS) rec[pi] = hsh;
        if (!changed) { flush(); continue; }
        for (int32_t c = fx; c < fx + (two ? 2 : 1); c++) {
            const int32_t lx = x + c;
            if (lx < 0 || lx >= TAB5_LOGICAL_W) continue;
            expandCol(src, w, h, c, y, flip);
            const int32_t ny0 = (flip ? (TAB5_LOGICAL_W - 1 - lx) : lx) * TAB5_SCALE;
            // A run of written rows grows down the buffer, or (flipped) up it.
            if (runRows && (flip ? ny0 + TAB5_SCALE != runStart : runStart + runRows != ny0)) flush();
            if (runRows == 0 || flip) runStart = ny0;
            for (int s = 0; s < TAB5_SCALE; s++)
                memcpy(fb + (size_t)(ny0 + s) * lineBytes, s_stage, TAB5_NATIVE_W * 2);
            runRows += TAB5_SCALE;
            rows += TAB5_SCALE;
        }
    }
    flush();
    Tab5Panel::show();
    s_valid[k] = true;
    s_lastRows = rows;
    return true;
}

// The picture goes out in tiles of 16 columns by one strip, and a tile that
// did not change is not written: most of a SPECTRUM page stands still, and the
// framebuffer is the slowest memory on the board.
void strip565(int32_t y, int32_t w, int32_t n, const uint16_t* px) {
    static const int32_t TILE = 16, TX = TAB5_LOGICAL_W / TILE, TY = 24;
    static uint32_t s_tile[2][TY][TX];                        // a set for each of the two pictures, as in push()
    static bool     s_dirty[TX];
    static uint32_t s_pic = 0;
    static int      k = 0;
    static uint8_t* fb = nullptr;
    if (y == 0) fb = reinterpret_cast<uint8_t*>(Tab5Panel::hidden(k));
    if (!fb || !px || y < 0 || n <= 0 || y + n > TAB5_LOGICAL_H || w != TAB5_LOGICAL_W) return;
    const uint32_t lineBytes = Tab5Panel::lineBytes();
    const bool flip = Tab5Panel::flipped();
    const int32_t row = y / n < TY ? y / n : TY - 1;
    if (y == 0) { memset(s_dirty, 0, sizeof s_dirty); s_pic++; }
    const bool full = y / n >= TY || (s_pic & 127) - 1u < 2;  // now and then the lot, both pictures
    // The same mapping as expandCol(): a logical column is two native rows,
    // and this strip is a run of n words in each.
    const int32_t at = flip ? y : TAB5_NATIVE_W / TAB5_SCALE - y - n;
    for (int32_t t = 0; t < TX; t++) {
        uint32_t h = 2166136261u;
        for (int32_t r = 0; r < n; r++) {
            const uint32_t* p = (const uint32_t*)(px + (size_t)r * w + t * TILE);
            for (int32_t k = 0; k < TILE / 2; k++) h = FramePush::hashStep(h, p[k]);
        }
        if (!full && h == s_tile[k][row][t]) continue;
        s_tile[k][row][t] = h; s_dirty[t] = true;
        for (int32_t x = t * TILE; x < (t + 1) * TILE; x++) {
            const uint16_t* s = px + x;
            for (int32_t r = 0; r < n; r++, s += w) {
                const uint32_t c = __builtin_bswap16(*s);
                s_stage[flip ? r : n - 1 - r] = c | (c << 16);
            }
            const int32_t ny = (flip ? TAB5_LOGICAL_W - 1 - x : x) * TAB5_SCALE;
            for (int k = 0; k < TAB5_SCALE; k++)
                memcpy(fb + (size_t)(ny + k) * lineBytes + (size_t)at * 4, s_stage, (size_t)n * 4);
        }
    }
    if (y + n < TAB5_LOGICAL_H) return;
    for (int32_t t = 0; t < TX; t++) {
        if (!s_dirty[t]) continue;
        const int32_t nx = (flip ? TX - 1 - t : t) * TILE * TAB5_SCALE;
        Tab5Panel::sync(fb + (size_t)nx * lineBytes, (uint32_t)(TILE * TAB5_SCALE) * lineBytes);
    }
    Tab5Panel::show();
    fb = nullptr;
    invalidate();
}

}  // namespace Tab5Blit
// SERIOUS MODE or its colours changed: the table again, and the whole picture.
namespace FramePush { void relook() { Tab5Blit::begin(); } }
#endif  // TAB5
