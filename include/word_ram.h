// A classic ESP32 has a few KB of instruction RAM left over that takes only
// whole 32-bit words, so no ordinary buffer can use it. With a card in and
// NEWSROOM up a CYD has under 5 KB of ordinary heap free (2026-12-21), so
// what can be read and written a word at a time goes there instead.
//
// Every access must be a volatile uint32_t: a read the compiler narrows to a
// byte faults on this memory.
#pragma once
#include <stddef.h>
#include <stdint.h>
#if defined(ESP_PLATFORM)
#include <sdkconfig.h>
#endif
#if defined(ESP_PLATFORM) && defined(CONFIG_IDF_TARGET_ESP32) && !defined(BOARD_HAS_PSRAM)
#include <esp_heap_caps.h>
#define SQW_WORD_RAM 1
// nullptr when there is no room; free with heap_caps_free() or free().
inline void* wordRam(size_t n) {
    void* p = heap_caps_malloc(n, MALLOC_CAP_EXEC | MALLOC_CAP_32BIT);
    // 0x400A0000 and up is ordinary memory by its other address: not that
    if (p && (uintptr_t)p >= 0x400A0000u) { heap_caps_free(p); p = nullptr; }
    return p;
}
#else
#define SQW_WORD_RAM 0
inline void* wordRam(size_t) { return nullptr; }
#endif
