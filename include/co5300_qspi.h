// SquachWatch-CYD -- the Waveshare ESP32-S3-Touch-AMOLED-1.75C's panel: a
// CO5300 AMOLED, 466x466 and round, on a four-lane QSPI bus.
//
// The same arrangement as the Freenove 3.5"'s ST77922 (st77922_qspi.h), and
// the same API, so FramePush can drive either through one alias: this module
// owns the bus and the panel, and two callers use it -- Co5300TFT
// (co5300_display.h) for the few things that draw straight at the panel, and
// FramePush's QSPI route (frame_push.cpp), which ships the frame a chunk at a
// time by DMA from the push task.
//
// Where each fact came from (2026-11-30):
//  - pins: Waveshare's schematic and the ESPHome config, as used by a working
//    bike-GPS firmware on this same board;
//  - the wire protocol: the CO5300 and the ST77922 share it. A register write
//    is command 0x02 on one lane with the register in the top byte of a
//    24-bit address; pixels are command 0x32 with 0x2C (memory write) or 0x3C
//    (continue) in that address, four lanes, RGB565 high byte first
//    (GFX Library for Arduino 1.6.9, Arduino_CO5300.cpp / Arduino_ESP32QSPI.cpp);
//  - the initialisation sequence: the same library's co5300_init_operations;
//  - the six-column offset: the visible area on this module starts at column
//    6 of the controller's 480-wide RAM, and the controller takes CASET/PASET
//    without rounding, so an odd start or width leaves coloured streaks on the
//    right edge. Callers hand in even x and even widths; the offset is added
//    here and is even, so it keeps them that way.
//
// There is no backlight pin: brightness is the panel's own command (0x51).
// Only ever called from one task at a time: the push task owns the bus while
// a frame goes out, and the direct draws take FramePush::busLock() first.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Co5300 {

static const int16_t PANEL_W = 466;
static const int16_t PANEL_H = 466;
static const int16_t COL_OFFSET = 6;

// These pins are not the S3's FSPI IO_MUX pins, so the bus runs through the
// GPIO matrix, which is good for 40 MHz. (IO_ rather than PIN_: TFT_eSPI's
// setup header owns PIN_D0 and friends.)
static const int IO_CS = 12, IO_SCLK = 38, IO_D0 = 4, IO_D1 = 5, IO_D2 = 6, IO_D3 = 7;
static const int IO_RST = 39;

// The largest single transfer, in pixels: under the driver's 64 KB DMA cap.
static const size_t MAX_PIXELS = 0x4000;

// The panel's reset, the bus, the initialisation sequence, and a black
// screen. False if the SPI driver would not start, in which case every call
// below does nothing and the screen stays dark.
bool begin();
bool ready();

// The initialisation sequence again (it does not pulse the reset line).
void reinit();

// A register write: `reg`, then `len` bytes (0 for none). At most 16 bytes.
void writeReg(uint8_t reg, const uint8_t* data, size_t len);

// The write window, in visible-frame pixels (0..465), inclusive corners.
void setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1);

// `count` pixels in wire order from a DMA-capable buffer, into the window.
// `first` starts the write at the window's origin; false carries on from
// where the last one stopped. Queued: returns at once, so the caller can
// convert the next chunk while this one is on the wire; the next call, or
// wait(), blocks until it has gone. At most one is ever in flight.
bool queuePixels(const uint16_t* dma, size_t count, bool first);
void wait();

// A solid rectangle in visible-frame pixels, synchronously: the direct draws.
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t rgb565);

// Display inversion on or off: 0x21 / 0x20. (The init sequence leaves it off.)
void invert(bool on);

// Panel brightness, 0..255: 0x51. An AMOLED dims by emitting less, so 0 is
// black and costs nothing.
void brightness(uint8_t level);

// Display off and sleep in, or sleep out and display on.
void sleep(bool on);

// One RGB565 colour as the panel wants it in memory: high byte first.
inline uint16_t wire(uint16_t rgb565) { return (uint16_t)((rgb565 << 8) | (rgb565 >> 8)); }

}  // namespace Co5300
