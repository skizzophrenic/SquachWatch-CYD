// DSQWatch — pushing the frame buffer without waiting on the wire.
//
// Every screen is drawn into an 8-bit sprite and shipped to the panel by
// TFT_eSPI's own 8-bit push: convert one line of 8-bit colour into the 16-bit
// words the panel wants, hand it to the SPI hardware 64 bytes at a time,
// and SPIN while each 64 bytes goes out. Then the next line. The wire idles
// while a line converts, and the CPU idles while a line transmits -- about
// 7 ms a frame of each waiting on the other, on top of the 15.4 ms (80 MHz)
// or 30.7 ms (40 MHz) the bytes themselves cost.
//
// This reorders that loop and nothing else: kick 64 bytes, and convert the
// NEXT 64 bytes while they go out instead of spinning. Same registers, same
// bus, same chip select and transaction the library's push already holds --
// it is the library's loop with the wait put to use, not a second driver.
// (A second driver is what the DMA attempt was, and the engine never
// completed a single transfer under it. That path is closed; this is the
// other way round to the same 7 ms.)
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <Arduino.h>

class TFT_eSPI;

// Every board. The push is the library's own transaction with the waiting put
// to use, and it declines any frame whose shape it does not recognise rather
// than guessing. The emulator has no SPI registers, so there it is built out.
#if defined(ARDUINO_ARCH_ESP32)
  #define SQW_FRAME_PUSH    1
#else
  #define SQW_FRAME_PUSH    0
#endif
// The frame is compared and sent in tiles of 16 x 8
// pixels instead of whole rows. A row that changed in one place used to go out
// all 320 pixels wide; measured on real frames, a third to two thirds of what
// the home screens sent was pixels the panel already had.
namespace FramePush {

// One pixel of 8-bit colour as the 16 bits that go on the wire, in WIRE
// order: the panel wants the high byte first, and the SPI hardware sends a
// word's bytes lowest address first, so the high byte sits in the low half.
// This is TFT_eSPI's own 8-bit arithmetic, character for character, and it
// lives out here so a host test can check all 256 of them -- a version that
// differs by one bit shifts every colour on the device slightly and nothing
// would look obviously wrong.
//
// Blue has four levels, not eight: two bits in an 8-bit colour. That is why
// the near-neutrals on this device are the handful they are, and the table
// is the library's own rather than derived, so the two can never drift.
inline uint16_t rgb332Wire(uint8_t c) {
    static const uint8_t BLUE4[4] = { 0, 11, 21, 31 };
    //                        --- green ---     ------------ red ------------
    const uint8_t hi = (uint8_t)((c & 0x1C) >> 2 | (c & 0xC0) >> 3 | (c & 0xE0));
    //                        --- green ---    --- blue ---
    const uint8_t lo = (uint8_t)((c & 0x1C) << 3 | BLUE4[c & 0x03]);
    return (uint16_t)(hi | (lo << 8));
}

// One more word into the record of what the panel shows. FNV-1a with a turn in
// it. Without the turn a change in a word's TOP byte -- every fourth pixel --
// only ever reached the top byte of the result, so a thin line moving down
// those columns could cancel itself out one time in 256 and leave a stale mark
// on the glass (found 2026-12-28 by test/push_panel_test.cpp, and in the push
// since it began). Each step can still be undone, so one changed word always
// changes the record.
inline uint32_t hashStep(uint32_t h, uint32_t w) {
    h ^= w;
    return ((h << 13) | (h >> 19)) * 16777619u;
}

// ---- the tiles ----
// 16 x 8 because a tile is then two whole 64-byte bursts a pair of rows in
// either rotation (240 is fifteen of them, 320 twenty, 480 thirty), and one
// block of rows' tiles fit a 32-bit mask, one bit each.
constexpr int32_t TILE_W = 16, TILE_H = 8;
struct TileRect { uint8_t x0, x1, y0, y1; };   // in tiles, the ends not included

// Takes the next rectangle to send out of the masks (mask[y] bit x: that tile
// changed) and clears its bits; false once nothing is left. A run of changed
// tiles goes out as one window, and carries on down for as long as the block
// below has the very same run: growing into a wider one would split it, and a
// window costs more than it saves there. Runs are never joined over a gap: one
// tile of gap is 25-50 us on the wire, a window about 10.
inline bool nextTileRect(uint32_t* mask, int32_t blocks, int32_t& y, TileRect& r) {
    while (y < blocks && !mask[y]) y++;
    if (y >= blocks) return false;
    const uint32_t m = mask[y], low = m & (0u - m), run = m & ~(m + low);
    const uint32_t round = run | (run << 1) | (run >> 1);
    int32_t e = y;
    do { mask[e] &= ~run; e++; } while (e < blocks && (mask[e] & round) == run);
    r.x0 = (uint8_t)__builtin_ctz(run); r.x1 = (uint8_t)(32 - __builtin_clz(run));
    r.y0 = (uint8_t)y; r.y1 = (uint8_t)e;
    return true;
}

// Builds the lookup table. Once, in setup(), any time after the display is
// up. Returns false on a board this is not built for, and push() then
// declines every frame and the ordinary push carries on.
bool begin();

// True once begin() has succeeded: this build can do it at all.
bool available();

// The switch. Separate from available(), so a board that draws strangely can
// be put back on the ordinary push over the console without reflashing.
void setEnabled(bool on);
bool enabled();

// Forget what the panel shows, so the next push sends every row. Call it
// after anything that could have drawn on the panel without going through
// push(): a rotation, a fall-back to the ordinary push.
void invalidate();

// Rows actually sent, and where the time went, since the last newFrame().
// Accumulated rather than replaced: the 3.5" pushes twice a frame, and a
// figure that only ever showed the second band made a 150-row frame read as
// 74 and the push look twice as slow per row as it is.
void    newFrame();
int32_t lastRows();
uint32_t hashUs();
uint32_t wireUs();

// Ships `h` rows of `w` 8-bit pixels from `src` to the panel at x,y.
//
// It takes the buffer rather than the sprite on purpose. A sprite's
// width()/height() report the VIEWPORT when one is set with a datum, not the
// buffer, and the 3.5" pushes its main screen through a full-screen viewport
// laid over a half-height buffer -- asking the sprite gave twice the rows
// that exist and read straight off the end of it. The caller knows the real
// size (FastSprite::bufW()/bufH()) and passes it.
//
// Returns false if it declined -- wrong board, switched off, no buffer (a
// rotate can lose it), a size that does not divide into the hardware's
// 64-byte bursts -- and the caller must then push it the ordinary way. Never
// partially draws: it either does the whole thing or touches nothing.
bool push(TFT_eSPI& tft, const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y);

}  // namespace FramePush
