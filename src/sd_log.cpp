// DSQWatch — SD log implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include <fcntl.h>
#include <unistd.h>
#include "sd_log.h"
#include <SPI.h>
#include "sd_row.h"
#include "clock.h"
#include <SD.h>
#define CARD SD
#include <stdio.h>
#if !defined(CYD)
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>
extern TFT_eSPI tft;
#endif

// CYD SD card CS -- see docs/PINOUT.md. The slot is wired to 18/19/23 with
// CS 5 on the 2.8", the 3.2" and the 3.5" alike, never on the display's bus.
#define SD_CS_PIN 5

// Room for two open files, not the library's default five. The FAT driver
// reserves a 4 KB sector buffer per file slot up front, so five slots want a
// 25 KB block -- more than is left once both radios are up (largest block
// measured at 18 KB). This log has one file open at a time,
// plus a directory handle while it prunes old days (directories are not slots).
static const uint8_t SD_MAX_FILES = 2;

bool SdLog::begin(bool early) {
    if (_ready) return true;
    Serial.printf("[sd] mounting: heap %lu, largest block %lu\n", (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
#if defined(CYD35)
    // The slot is not on the display's pins: it is wired to 18/19/23 with CS 5,
    // and the display's SPI engine (VSPI, routed to 14/13/12) never clocks those.
    // So the card gets the other engine, HSPI, routed to its own pins. Nothing
    // is added to VSPI, so the display and the touch on it are untouched.
    // Its own instance, never the global `SPI`: that one is VSPI too.
    // CYD35C lands here too: the same board with I2C touch, the same slot.
    static SPIClass sdSpi(HSPI);
    sdSpi.begin(18, 19, 23, SD_CS_PIN);  // SCK, MISO, MOSI, CS
    if (!SD.begin(SD_CS_PIN, sdSpi, 4000000, "/sd", SD_MAX_FILES)) {
#else
    // Original board only: a genuinely separate, dedicated SD bus (not
    // shared with the display), so it does need its own explicit begin()
    // -- SD.begin()'s internal default-pin fallback happens to match
    // this board's real wiring too, but stay explicit for clarity.
    SPI.begin(18, 19, 23, SD_CS_PIN);  // SCK, MISO, MOSI, CS
#if defined(CYD)
    // 20 MHz where the card has this bus to itself: 61,440 bytes took 139 ms
    // at 4 MHz and 38 ms at 20 (soak board, 2026-12-05; asking for more than
    // 20 changed nothing). A card that will not start that fast gets the old
    // 4 MHz, and the log says which it got.
    bool mounted = SD.begin(SD_CS_PIN, SPI, 20000000, "/sd", SD_MAX_FILES);
    if (!mounted) {
        SD.end();
        mounted = SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES);
        if (mounted) Serial.println("[sd] the card would not run at 20 MHz; mounted at 4");
    }
    if (!mounted) {
#else
    if (!SD.begin(SD_CS_PIN, SPI, 4000000, "/sd", SD_MAX_FILES)) {
#endif
#endif
        // Said out loud either way: a board with no card, or a card on the
        // wrong pins, ran exactly like one that was logging, and the only
        // way to tell was to pull the card and look.
        Serial.println("[sd] no card, or it did not answer: nothing will be logged");
        Serial.printf("[sd] after: heap %u, largest block %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        _ready = false;
        if (early) return false;
        return false;
    }
    Serial.printf("[sd] card mounted: %llu MB (heap %u, largest %u)\n", (unsigned long long)(CARD.cardSize() >> 20),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    _ready = true;
    if (early) return true;
    openDaily();
    Serial.printf("[sd] after the log file: heap %u, largest %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return true;
}

void SdLog::openDaily() {
    if (!_ready) return;
    // Named for the local date once the clock is trusted. A guessed clock
    // gets the nodate file, because its date can be days behind.
    _day = Clock::trusted() ? Clock::localDay() : 0;
    SdRow::fileName(_filename, sizeof(_filename), _day);
}

void SdLog::logEvent(const Detection& d) {
    if (!_ready) return;
    char line[SdRow::ROW_MAX];
    SdRow::line(line, sizeof(line), d,
                Clock::trusted() ? Clock::nowEpoch() : 0, millis());
    // Straight to the file through the VFS (every board mounts the card at
    // "/sd"), not through CARD.open(): the Arduino File puts a 4 KB stdio
    // buffer on the heap at the first write and frees it at close, so every
    // logged detection needed 4 KB in one piece on a board with ~25 KB of
    // largest block, while WiFi's receive buffers came and went around it.
    // The FAT file slot this uses was set aside at mount (SD_MAX_FILES).
    char path[48];
    snprintf(path, sizeof path, "/sd%s", _filename);
    const int fd = ::open(path, O_WRONLY | O_APPEND | O_CREAT, 0644);
    if (fd < 0) {
        return;
    }
    const size_t n = strlen(line);
    const ssize_t w = ::write(fd, line, n);
    ::close(fd);
    (void)w;
}

void SdLog::end() {
    if (!_ready) return;
    CARD.end();
    _ready = false;
}

void SdLog::tick() {
    if (!_ready) return;
    uint32_t now = millis();
    if (now - _lastFlush > 5000) {
        _lastFlush = now;
        // A new file at local midnight, and the moment the clock is first
        // trusted (nodate to the real date).
        uint32_t day = Clock::trusted() ? Clock::localDay() : 0;
        if (day != _day || _filename[0] == '\0') openDaily();
    }
}
