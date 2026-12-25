// SquachWatch-CYD — the 4B's frame mover, behind the Tab5Blit interface.
//
// The app's 8-bit frame lands on the glass through ws_p4_4b_board.h's
// picture mapping: 360x360 doubled to all of it, or (WS4B_WIDE) 640x360
// 9/8 bigger (720x405) in the middle of
// the 720x720 ST7703. No rotation: the glass is square and the DPI
// framebuffer is row-major as you look at it, so a LOGICAL ROW becomes one or
// two NATIVE ROWS. One hash per logical row; an unchanged row costs its hash
// and nothing else, a changed one is expanded once and copied to its rows.
#if defined(WS_P4_4B)
#include "tab5_blit.h"
#include "tab5_panel.h"
#include "serious.h"
#include "tab5_board.h"
#include "ws_p4_4b_board.h"
#include "frame_push.h"
#include <Arduino.h>
#include <string.h>

namespace Ws4bMap { uint16_t x0(int32_t lx); uint16_t y0(int32_t ly); }

namespace Tab5Blit {
namespace {

uint16_t s_lut[256];
bool     s_lutReady = false;
uint32_t s_rowHash[TAB5_LOGICAL_H];
bool     s_valid = false;
const uint8_t* s_lastSrc = nullptr;
int32_t  s_lastW = 0, s_lastH = 0, s_lastX = 0;
uint32_t s_pushCount = 0;
int32_t  s_lastRows = 0;
uint16_t s_line[WS4B_NATIVE_W];   // one native row, internal RAM

inline uint32_t rowHash(const uint8_t* p, int32_t w) {
    uint32_t h = 2166136261u;
    int32_t i = 0;
    for (; i + 4 <= w; i += 4) { uint32_t v; memcpy(&v, p + i, 4); h ^= v; h *= 16777619u; }
    for (; i < w; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

}  // namespace

void begin() {
    for (int i = 0; i < 256; i++) {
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

void invalidate() { s_valid = false; }
int32_t lastRows() { return s_lastRows; }

bool push(const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y) {
    if (!Tab5Panel::up() || !src || !s_lutReady) return false;
    if (w <= 0 || h <= 0 || h > TAB5_LOGICAL_H) return false;
    // A row's hash only means something for the same frame at the same x.
    if (src != s_lastSrc || w != s_lastW || h != s_lastH || x != s_lastX) {
        s_valid = false;
        s_lastSrc = src; s_lastW = w; s_lastH = h; s_lastX = x;
    }
    const bool full = !s_valid || (s_pushCount % 64) == 0;   // a hash collision cannot stick
    const bool flip = Tab5Panel::flipped();
    s_pushCount++;

    // The frame's columns, clipped to the picture, and their native span.
    const int32_t c0 = x < 0 ? -x : 0;
    const int32_t c1 = (x + w > TAB5_LOGICAL_W) ? TAB5_LOGICAL_W - x : w;
    if (c1 <= c0) { s_lastRows = 0; return true; }
    const int32_t nx0 = Ws4bMap::x0(x + c0), nx1 = Ws4bMap::x0(x + c1);

    uint16_t* const fb = Tab5Panel::frameBuffer();
    int32_t rows = 0;
    for (int32_t r = 0; r < h; r++) {
        const int32_t ly = y + r;
        if (ly < 0 || ly >= TAB5_LOGICAL_H) continue;
        const uint8_t* row = src + (size_t)r * w;
        const uint32_t hsh = rowHash(row, w);
        if (!full && s_rowHash[ly] == hsh) continue;
        s_rowHash[ly] = hsh;

        // Expand this logical row across its native columns.
        for (int32_t c = c0; c < c1; c++) {
            const uint16_t px = s_lut[row[c]];
            const int32_t a = Ws4bMap::x0(x + c), b = Ws4bMap::x0(x + c + 1);
            for (int32_t n = a; n < b; n++) s_line[n] = px;
        }
        const int32_t ny0 = Ws4bMap::y0(ly), ny1 = Ws4bMap::y0(ly + 1);
        for (int32_t ny = ny0; ny < ny1; ny++) {
            if (!flip) {
                uint16_t* dst = fb + (size_t)ny * WS4B_NATIVE_W + nx0;
                memcpy(dst, s_line + nx0, (size_t)(nx1 - nx0) * 2);
                Tab5Panel::sync(dst, (uint32_t)(nx1 - nx0) * 2);
            } else {
                // Half a turn: native (n, ny) shows at (719 - n, 719 - ny).
                uint16_t* dstRow = fb + (size_t)(WS4B_NATIVE_H - 1 - ny) * WS4B_NATIVE_W;
                for (int32_t n = nx0; n < nx1; n++) dstRow[WS4B_NATIVE_W - 1 - n] = s_line[n];
                Tab5Panel::sync(dstRow + (WS4B_NATIVE_W - nx1), (uint32_t)(nx1 - nx0) * 2);
            }
            rows++;
        }
    }
    s_valid = true;
    s_lastRows = rows;
    return true;
}

}  // namespace Tab5Blit
// SERIOUS MODE or its colours changed: the table again, and the whole picture.
namespace FramePush { void relook() { Tab5Blit::begin(); } }
#endif  // WS_P4_4B
