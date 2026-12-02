#pragma once
// HUMAN SENSING's borrowed memory.
//
// On the 2.8" CYD (no PSRAM) the Bluetooth stack and HUMAN SENSING do not fit
// in the heap together (issue #175), and the board used to restart without
// Bluetooth to sense. While the sensing screen is up it is drawn in two
// half-height bands through the top half of the frame buffer (main.cpp's
// drawTwoBand), so the bottom half, 38 KB on a 320x240 screen, sits unused.
// main.cpp lends it here for the length of a visit, and the sensing buffers
// (the CSI queue, the motion model, the spectrum, the history) are carved out
// of it instead of the heap. Nothing draws there meanwhile: the sprite's
// viewport and window are capped above it (fast_sprite.h, setRowCap), and the
// queue is let go only after csiStop() has taken the WiFi task's callback away.
//
// Off (no base set) everything falls through to malloc()/free(), which is
// every other board, the web emulator, and a 2.8" whose frame buffer is not
// the plain 8-bit full-screen one.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace SenseArena {

inline uint8_t* g_base = nullptr;
inline size_t   g_size = 0, g_used = 0;

// Lends [base, base + size). nullptr takes it back: whatever was carved out
// of it must already be done with.
inline void set(void* base, size_t size) {
    g_base = (uint8_t*)base;
    g_size = base ? size : 0;
    g_used = 0;
}
inline bool on() { return g_base != nullptr; }
inline bool owns(const void* p) {
    return g_base && (const uint8_t*)p >= g_base && (const uint8_t*)p < g_base + g_size;
}
// 8-byte aligned. Past the end of what was lent it goes to the heap, as before.
inline void* alloc(size_t n) {
    if (!g_base) return malloc(n);
    const size_t at = (g_used + 7) & ~(size_t)7;
    if (at + n > g_size) return malloc(n);
    g_used = at + n;
    return g_base + at;
}
inline void* zalloc(size_t n) {
    void* p = alloc(n);
    if (p) memset(p, 0, n);
    return p;
}
// Heap memory is freed; the arena's comes back all at once with set(nullptr).
inline void release(void* p) {
    if (p && !owns(p)) free(p);
}

}  // namespace SenseArena
