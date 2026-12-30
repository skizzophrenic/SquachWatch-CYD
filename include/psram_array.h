// SquachWatch-CYD -- a table kept in PSRAM on the boards that have it.
//
//   static SQW_PSRAM_ARRAY(Node, s_nodes, CAP);
//
// On an ESP32 with PSRAM this is a reference to an array made in PSRAM at
// start-up (zeroed, as a static one would be), so sizeof, range-for and [i]
// all still work. Everywhere else it is the plain static array it was.
// For plain-data types only: no constructor runs.
//
// Why: on the Freenove 3.5" with its radios up, internal RAM ran down to
// about 5 KB -- too little to mount the SD card. The LoRa tables alone held
// 23 KB of it, even on a board without the LoRa add-on, which never uses them.
#pragma once
#include <stddef.h>
#include <stdlib.h>

#if defined(ESP32) && defined(BOARD_HAS_PSRAM) && !defined(SQUACHSIM)
#include <esp_heap_caps.h>
template <typename T, size_t N>
T (&sqwPsramArray())[N] {
    void* p = heap_caps_calloc(N, sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p) p = calloc(N, sizeof(T));
    if (!p) abort();
    return *reinterpret_cast<T (*)[N]>(p);
}
#define SQW_PSRAM_ARRAY(T, name, N) T (&name)[N] = sqwPsramArray<T, N>()
#else
#define SQW_PSRAM_ARRAY(T, name, N) T name[N]
#endif
