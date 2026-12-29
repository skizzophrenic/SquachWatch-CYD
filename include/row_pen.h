// DSQWatch — one row of the screen at a time, for anything that lays
// many short runs on each: a background, a line of words. On a
// board they go straight into the frame's own bytes, where a call a run costs
// more than the pixels do; anywhere else (the emulator, the bare panel) each
// is the drawFastHLine it stands for. The same pixels either way.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <Arduino.h>
#include "fast_sprite.h"

#if defined(ARDUINO_ARCH_ESP32)
// A run of one byte, or of none. Most of what is drawn is runs of a few pixels,
// and a byte at a time they took six cycles each. The ESP32 writes a
// word to any address, so it goes four at a time and the last four lap over the
// ones before them. A long one is worth a memset.
static inline __attribute__((always_inline)) void run8(uint8_t* p, int32_t n, uint8_t c) {
#if defined(__XTENSA__)
    if (n < 4) { if (n > 0) { p[0] = c; p[n >> 1] = c; p[n - 1] = c; } return; }
    if (n <= 40) {
        typedef uint32_t __attribute__((may_alias)) Four;
        const uint32_t w = c * 0x01010101u;
        uint8_t* const last = p + n - 4;
        do { *(Four*)p = w; p += 4; } while (p < last);
        *(Four*)last = w;
        return;
    }
#else
    if (n <= 12) { while (n-- > 0) *p++ = c; return; }
#endif
    memset(p, c, (size_t)n);
}
#endif

struct RowPen {
    TFT_eSPI& t;
    int       y = 0;
    uint8_t*  p = nullptr;
    int32_t   x0 = 0, x1 = 0;
#if defined(ARDUINO_ARCH_ESP32)
    FastSprite* const fs;
    explicit RowPen(TFT_eSPI& tt) : t(tt), fs(g_frameSprite && &tt == static_cast<TFT_eSPI*>(g_frameSprite) && g_frameSprite->rowsUsable() ? g_frameSprite : nullptr) {}
    // False when the row is out of view, and there is nothing to draw on it.
    bool row(int yy) { y = yy; if (!fs) return true; p = fs->rowForWrite(yy, x0, x1); return p != nullptr; }
#else
    explicit RowPen(TFT_eSPI& tt) : t(tt) {}
    bool row(int yy) { y = yy; return true; }
#endif
    inline void run(int x, int n, uint16_t c) {
        if (!p) { t.drawFastHLine(x, y, n, c); return; }
#if defined(ARDUINO_ARCH_ESP32)
        const int a = x < x0 ? (int)x0 : x, b = x + n > x1 ? (int)x1 : x + n;
        run8(p + a, b - a, c8(c));
#endif
    }
    // The two of them built into whoever calls, for the few loops that lay
    // thousands of short runs a picture: v is the colour as c8() gives it.
#if defined(ARDUINO_ARCH_ESP32)
    inline __attribute__((always_inline)) bool rowNow(int yy) { y = yy; if (!fs) return true; p = fs->rowForWrite(yy, x0, x1); return p != nullptr; }
    inline __attribute__((always_inline)) void runNow(int x, int n, uint16_t c, uint8_t v) {
        if (!p) { t.drawFastHLine(x, y, n, c); return; }
        const int a = x < x0 ? (int)x0 : x, b = x + n > x1 ? (int)x1 : x + n;
        run8(p + a, b - a, v);
    }
#else
    inline bool rowNow(int yy) { return row(yy); }
    inline void runNow(int x, int n, uint16_t c, uint8_t) { t.drawFastHLine(x, y, n, c); }
#endif
    // The colour as the frame holds it.
    static inline uint8_t c8(uint16_t c) { return (uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3); }
    // n of the frame's own pixels at x, from src. False (nothing drawn) where the frame can't be written straight to.
    bool copy(int x, int n, const uint8_t* src) {
        if (!p) return false;
        const int a = x < x0 ? (int)x0 : x, b = x + n > x1 ? (int)x1 : x + n;
        if (b > a) memcpy(p + a, src + (a - x), (size_t)(b - a));
        return true;
    }
};
