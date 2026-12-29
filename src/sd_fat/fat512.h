// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// FatFs with buffers the size an SD card really uses.
//
// The FatFs that comes ready-built with the Arduino core keeps 4096 bytes for
// the volume and 4096 more for every open file, because it also has to serve
// flash filesystems with 4 KB sectors. An SD card's sectors are 512 bytes, so
// 3.5 KB of each is never touched: on a CYD that is 7 KB of the few it has
// left once WiFi and Bluetooth are up (2026-12-24).
//
// ff.c and vfs_fat.c here are esp-idf v4.4.6's, the version the core was built
// from, compiled for 512. The linker takes these over the ready-built ones.
// FF_MIN_SS stays below FF_MAX_SS so that FATFS keeps its `ssize` field: the
// core's own SD library was compiled against that layout, and everything it
// reads comes before the buffer.
//
// Classic ESP32 only. The other chips either have PSRAM or a different core.
#pragma once
// The core was built with a 32-bit time_t; left alone the compiler's is 64-bit,
// and `struct stat` is 88 bytes instead of 60. Every stat() then wrote 28 bytes
// past the caller's: a crash on opening any file that exists. Before everything.
#define _USE_LONG_TIME_T 1
#include <sys/stat.h>
#include "sdkconfig.h"
#include "esp_idf_version.h"
#if defined(CONFIG_IDF_TARGET_ESP32) && ESP_IDF_VERSION_MAJOR == 4 && ESP_IDF_VERSION_MINOR == 4
#define SQW_FAT512 1
// ffconf.h takes the larger of an SD card's 512 and this one, and has no guard
// of its own (ff.h reads it again), so the setting it reads is what changes.
#undef CONFIG_WL_SECTOR_SIZE
#define CONFIG_WL_SECTOR_SIZE 256
#include "ff.h"
_Static_assert(FF_MAX_SS == 512 && FF_MIN_SS == 256, "FatFs is not at 512 bytes");
_Static_assert(sizeof(time_t) == 4 && sizeof(struct stat) == 60, "struct stat is not the core's");
_Static_assert(sizeof(FATFS) < 700 && sizeof(FIL) < 700, "FatFs still has 4 KB buffers");
#else
#define SQW_FAT512 0
#endif
