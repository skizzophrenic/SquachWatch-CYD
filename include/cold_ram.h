// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// The classic ESP32 has 8 KB of RTC slow memory that nothing else was using.
// Either core can read and write it a byte at a time, but slowly, and nothing
// can DMA from it: right for a list that is looked at now and then, wrong for
// anything touched per pixel or per packet. Every byte here is a byte of the
// ordinary kind the radios and the SD card get back (2026-12-24).
//
//     COLD_RAM Item s_items[MAX];
//     COLD_CLEAR(s_items);
//
// This memory is not cleared at a restart, so COLD_CLEAR does it before setup():
// the data starts at zero, as it would anywhere else. Only for plain types whose
// blank state is all zeros. On every other chip this is an ordinary variable.
#pragma once
#include <string.h>
#include <type_traits>
#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif
#if defined(CONFIG_IDF_TARGET_ESP32)
#include <esp_attr.h>
#define COLD_RAM RTC_NOINIT_ATTR
#define COLD_CLEAR(v)                                                                        \
    static_assert(std::is_trivially_default_constructible<decltype(v)>::value,               \
                  #v " sets itself up: not for COLD_RAM");                                   \
    static const struct ColdClear_##v { ColdClear_##v() { memset((void*)&v, 0, sizeof v); } } s_coldClear_##v
#else
#define COLD_RAM
#define COLD_CLEAR(v) static_assert(sizeof(v) > 0, "")
#endif
