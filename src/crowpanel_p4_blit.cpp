#if defined(TAB5) && defined(CROWPANEL_P4)
#include "tab5_blit.h"
#include "tab5_panel.h"
#include "tab5_board.h"
#include "serious.h"
#include "frame_push.h"
#include <Arduino.h>
#include <string.h>

namespace Tab5Blit {
namespace {

uint16_t s_lut[256];
bool     s_lutReady = false;
uint32_t s_rowHash[TAB5_LOGICAL_H];
bool     s_valid = false;
const uint8_t* s_lastSrc = nullptr;
int32_t  s_lastW = 0, s_lastH = 0;
uint32_t s_pushCount = 0;
int32_t  s_lastRows = 0;
uint16_t s_stage[TAB5_NATIVE_W];

inline uint32_t rowHash(const uint8_t* p, int32_t n) {
    uint32_t h = 2166136261u;
    const int32_t words = n >> 2;
    for (int32_t i = 0; i < words; i++) { uint32_t v; memcpy(&v, p + i * 4, 4); h = FramePush::hashStep(h, v); }
    for (int32_t i = words << 2; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

inline int32_t nat(int32_t l) { return l * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN; }

inline void expandRow(const uint8_t* srow, int32_t w, int32_t x, bool flip) {
    memset(s_stage, 0, sizeof s_stage);
    for (int32_t i = 0; i < w; i++) {
        const int32_t lx = x + i;
        if (lx < 0 || lx >= TAB5_LOGICAL_W) continue;
        const uint16_t c = s_lut[srow[i]];
        const int32_t px = flip ? (TAB5_LOGICAL_W - 1 - lx) : lx;
        for (int32_t n = nat(px), e = nat(px + 1); n < e; n++) s_stage[n] = c;
    }
}

}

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
    if (src != s_lastSrc || w != s_lastW || h != s_lastH) {
        s_valid = false;
        s_lastSrc = src; s_lastW = w; s_lastH = h;
    }
    const bool full = !s_valid || (s_pushCount % 64) == 0;
    const bool flip = Tab5Panel::flipped();
    s_pushCount++;

    uint8_t* const fb = reinterpret_cast<uint8_t*>(Tab5Panel::frameBuffer());
    const uint32_t lineBytes = Tab5Panel::lineBytes();
    int32_t rows = 0;
    int32_t runStart = -1, runRows = 0;
    auto flush = [&]() {
        if (runRows > 0) Tab5Panel::sync(fb + (size_t)runStart * lineBytes, (uint32_t)runRows * lineBytes);
        runStart = -1; runRows = 0;
    };
    for (int32_t r = 0; r < h; r++) {
        const int32_t ly = y + r;
        if (ly < 0 || ly >= TAB5_LOGICAL_H) continue;
        const uint8_t* srow = src + (size_t)r * w;
        const uint32_t hsh = rowHash(srow, w);
        const bool changed = full || hsh != s_rowHash[ly];
        s_rowHash[ly] = hsh;
        if (!changed) { flush(); continue; }
        expandRow(srow, w, x, flip);
        const int32_t py = flip ? (TAB5_LOGICAL_H - 1 - ly) : ly;
        const int32_t ny0 = CROWPANEL_P4_TOP + nat(py);
        const int32_t nh = nat(py + 1) - nat(py);
        if (runRows && (flip ? ny0 + nh != runStart : runStart + runRows != ny0)) flush();
        if (runRows == 0 || flip) runStart = ny0;
        for (int32_t s = 0; s < nh; s++)
            memcpy(fb + (size_t)(ny0 + s) * lineBytes, s_stage, TAB5_NATIVE_W * 2);
        runRows += nh;
        rows += nh;
    }
    flush();
    s_valid = true;
    s_lastRows = rows;
    return true;
}

}
// SERIOUS MODE or its colours changed: the table again, and the whole picture.
namespace FramePush { void relook() { Tab5Blit::begin(); } }
#endif
