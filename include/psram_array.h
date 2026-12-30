// SquachWatch-CYD -- a table kept in PSRAM on the boards that have it.
//
//   static SQW_PSRAM_ARRAY(Node, s_nodes, CAP);
//
// [i], range-for and wipe() (zeroes it all) work as on an array; sizeof does not.
// On an ESP32 with PSRAM it is made the first time it is touched, zeroed as a
// static one would be, so a board that never uses it never has it. Everywhere
// else it is the plain static array it was, which the linker drops when nothing
// uses it. For plain-data types only: no constructor runs.
//
// Not at start-up: static things are made before the Arduino core wakes the
// PSRAM, so a table made there lands in internal RAM after all, on every board.
// (23 KB of it, on a Marauder V8 with no LoRa radio: no room for the picture's
// own buffers and 8 frames a second, 2026-12-30.) Two tasks use these: wipe()
// one from the module's begin(), before the second task runs.
#pragma once
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(ESP32) && defined(BOARD_HAS_PSRAM) && !defined(SQUACHSIM)
#include <esp_heap_caps.h>
template <typename T, size_t N> struct PsramTable {
    T* p = nullptr;
    T* begin() {
        if (!p) p = (T*)heap_caps_calloc(N, sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!p) p = (T*)calloc(N, sizeof(T));
        if (!p) abort();
        return p;
    }
#else
template <typename T, size_t N> struct PsramTable {
    T p[N];
    T* begin() { return p; }
#endif
    T* end() { return begin() + N; }
    T& operator[](size_t i) { return begin()[i]; }
    void wipe() { memset((void*)begin(), 0, N * sizeof(T)); }
};
#define SQW_PSRAM_ARRAY(T, name, N) PsramTable<T, N> name
