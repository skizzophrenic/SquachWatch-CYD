// SquachWatch-CYD — pushing the frame buffer without waiting on the wire.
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
// Gated to the 2.8" CYDs to start with, by agreement, not by mechanism: there
// is nothing here the other boards' bus could not do, and it can be widened
// once it has proven itself on the two boards it can be measured on.
#pragma once
#include <Arduino.h>

class TFT_eSPI;

// Every board, now. The gate started narrow on purpose -- one board at a
// time, each one measured before the next was let in -- and they have all
// been through it: the 2.8" CYDs in v1.15.0, the RL Phantom and the 3.5"
// after that, and AWOK on 2026-09-20, which turned out to be spending two
// thirds of its frame on the wire. Nothing board-specific is left in here,
// so the condition is simply "a board", and a new one inherits it: the push
// is the library's own transaction with the waiting put to use, and it
// declines any frame whose shape it does not recognise rather than guessing.
// The ESP32-S3 boards do not get the register push: it talks to the ESP32's
// SPI registers, and the S3 lays them out differently -- the first frame
// through it came out white. The Freenove S3 takes the C5's other route
// instead (SQW_PUSH_DMA_ONLY): the same row hashing and spans, but every
// span goes out by the IDF driver's DMA from bounce buffers, in a task of
// its own while the loop draws the next frame, and no register is touched
// by hand -- the library's own end-of-transfer callback puts the engine
// back the way its register writes expect. The T-Watch, StickS3 and
// Cardputer stay on pushSprite() until each has been measured on that
// route. And not the CrowPanel 7, which has no SPI display at all: CrowBlit
// writes rows into its RGB framebuffer (crowpanel7_blit.h).
#if defined(ARDUINO_ARCH_ESP32) && (defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO) || defined(WS_S3_AMOLED175))
  // The Waveshare 1.75C takes the Freenove 3.5"'s route to a CO5300 instead
  // (co5300_qspi.h), with the 240x240 canvas scaled onto the round panel as
  // each chunk converts (ws_s3_amoled175_board.h).
  // The Freenove 3.5": no SPI panel at all. The same hashing, spans and
  // push task, but every span goes to the ST77922 over its four-lane QSPI
  // bus, with the rotation done as each chunk converts (st77922_qspi.h).
  #define SQW_FRAME_PUSH    1
  #define SQW_PUSH_DMA_ONLY 1
  #define SQW_PUSH_QSPI     1
#elif defined(ARDUINO_ARCH_ESP32) && (defined(FREENOVE_S3) || defined(TDECK_PLUS) || defined(MEOWKIT) || defined(NMTECH28))
  // The T-Deck Plus takes the Freenove S3's route: the same chip, an SPI
  // panel, and pushSprite() cost it 40 of every 48 ms (measured 2026-10-12).
  // The MeowKit too (2026-11-29: push 24 ms -> 2 ms, 30 -> 40 fps). Its
  // first tries here went black because on SPI2 the library's initDMA()
  // rewired the panel's MOSI pin; it is on SPI3 now (meowkit_user_setup.h).
  // The NMTech 2.8 too, on SPI3 for the same reason (its first DMA tries
  // went black on SPI2, 2026-10-20). Its chip select is tied low, so there
  // is no CS to resync it with: main.cpp starts DMA at boot, before the
  // panel's hardware reset and the init it actually hears.
  #define SQW_FRAME_PUSH    1
  #define SQW_PUSH_DMA_ONLY 1
  #define SQW_PUSH_QSPI     0
#elif defined(ARDUINO_ARCH_ESP32) && !defined(SQW_S3) && !defined(CROWPANEL7) && !defined(TAB5)
  #define SQW_FRAME_PUSH    1
  #define SQW_PUSH_DMA_ONLY 0
  #define SQW_PUSH_QSPI     0
#else
  #define SQW_FRAME_PUSH    0
  #define SQW_PUSH_DMA_ONLY 0
  #define SQW_PUSH_QSPI     0
#endif
// The push in a task of its own, reading one frame while the loop draws
// into another: main.cpp's second buffer and asyncSubmit() below.
// SquachWatch Theater HD in full colour, on the S3 boards whose push this
// file does: the theater fills the film's place in the 8-bit frame with
// FILM_KEY and hands its 16-bit picture over (setFilm, every frame it shows
// one), and the push sends the picture's pixel wherever the frame still holds
// the key. Anything drawn over the film afterwards -- the heads, a riff, the
// remote, breaking news -- is not the key, so it shows as drawn. 0xE3 is full
// magenta, which nothing in the show draws over the film.
#if (SQW_PUSH_DMA_ONLY && defined(SQW_S3)) || (defined(TAB5) && !defined(CROWPANEL_P4))   // the Tab5: Tab5Blit puts the picture on the glass
  #define SQW_FILM16 1
#else
  #define SQW_FILM16 0
#endif
// The classic ESP32 boards compare and send the frame in tiles of 16 x 8
// pixels instead of whole rows. A row that changed in one place used to go out
// all 320 pixels wide; measured on real frames, a third to two thirds of what
// the home screens sent was pixels the panel already had.
// The 2.8" Freenove S3 and the Marauder V8 do the same by DMA, from the push
// task (-DSQW_TILE_DMA=1 in platformio.ini).
#ifndef SQW_TILE_DMA
#define SQW_TILE_DMA 0
#endif
#if SQW_FRAME_PUSH && (SQW_TILE_DMA || (!SQW_PUSH_DMA_ONLY && !defined(NM_CYD_C5) && defined(CONFIG_IDF_TARGET_ESP32)))
  #define SQW_PUSH_TILES 1
#else
  #define SQW_PUSH_TILES 0
#endif
// The 3.5" and 4" screens say which line they are refreshing, and so do the two
// above: the squares go out round it (beamBegin(), below).
#if SQW_PUSH_TILES && (defined(CYD35) || SQW_TILE_DMA || defined(SQW_PUSH_PANEL_TEST))
  #define SQW_PUSH_BEAM 1
#else
  #define SQW_PUSH_BEAM 0
#endif
#if defined(NM_CYD_C5) || SQW_PUSH_DMA_ONLY
  #define SQW_PUSH_ASYNC 1
#else
  #define SQW_PUSH_ASYNC 0
#endif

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

// Which rows to send, given which rows changed. Each run of changed rows
// becomes a span [r0, r1), widened to whole multiples of `align` rows (a
// span has to be whole 32-pixel bursts: 320 wide any row is, 240 wide two),
// clamped to the frame, and merged with the span before it if they touch.
// Pure arithmetic, out here so the host test can hammer it: a span that
// misses a row by one is a stale line on the panel that nothing else would
// ever catch. Returns the span count; past `maxOut` the last span simply
// runs to the end, which sends more than needed rather than less.
struct RowSpan { int16_t r0, r1; };   // 16 bits: no panel here has more than 480 rows (halves the span table)
inline int frameSpans(const bool* changed, int32_t h, int32_t align, RowSpan* out, int maxOut) {
    int n = 0;
    for (int32_t r = 0; r < h;) {
        if (!changed[r]) { r++; continue; }
        int32_t r0 = r;
        while (r < h && changed[r]) r++;
        int32_t r1 = r;
        r0 -= r0 % align;
        if (r1 % align) r1 += align - (r1 % align);
        if (r1 > h) r1 = h;
        if (n > 0 && out[n - 1].r1 >= r0) {
            if (r1 > out[n - 1].r1) out[n - 1].r1 = (int16_t)r1;
        } else if (n >= maxOut) {
            out[n - 1].r1 = (int16_t)h;
            return n;
        } else {
            out[n].r0 = (int16_t)r0; out[n].r1 = (int16_t)r1; n++;
        }
        r = r1;
    }
    return n;
}

// ---- the tiles (SQW_PUSH_TILES) ----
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
// The boards with a framebuffer of their own (CrowPanel 7, CrowPanel P4, Tab5)
// have the same table in their blit, and rebuild it there.
#if SQW_FRAME_PUSH || (defined(ARDUINO_ARCH_ESP32) && (defined(CROWPANEL7) || defined(TAB5)))
#define SQW_LOOK_TABLE 1
void relook();      // the colour table again, after SERIOUS MODE or its look changed
#else
#define SQW_LOOK_TABLE 0
inline void relook() {}    // no table here: these boards push the frame as it is
#endif

// True once begin() has succeeded: this build can do it at all.
bool available();

// The switch. Separate from available(), so a board that draws strangely can
// be put back on the ordinary push over the console without reflashing.
void setEnabled(bool on);
bool enabled();

#if SQW_PUSH_BEAM
// No tearing: from here on nothing that moves is sent while the refresh is
// going through it. `line` asks the panel which line it is on, along its
// long side. False, and nothing changes, if the answers make no sense: a
// panel that does not say, or whose data line back is not connected.
bool beamBegin(int (*line)());
#endif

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
// The film for the NEXT push only (see SQW_FILM16): pix is sw x sh pixels in
// wire order, shown blown up to dw x dh at (x0, y0) of the frame.
struct Film16 { const uint16_t* pix; int16_t x0, y0, dw, dh, sw, sh; };
constexpr uint8_t FILM_KEY = 0xE3;
void setFilm(const Film16& f);

// ---- the push in a task of its own (the ESP32-C5) --------------------------
// On the C5 the wire is 20 ms of every frame and the one core spent it
// waiting. With DMA on the wire the waiting can go to the drawing instead:
// the loop hands a finished frame to a pusher task and draws the next one
// into a second buffer while the first goes out. asyncBegin() is false on
// every other board and whenever the pieces are not there, and then the
// caller pushes the ordinary way.
//
// Everything else on the SPI bus -- touch, the SD card, a direct draw --
// takes busLock() first, which waits for a push in flight to finish and keeps
// the next one from starting. Short holds only, and never across a submit.
bool asyncBegin(TFT_eSPI& tft);
// Waits for the frame before, then takes this one. The buffer is the task's
// until the next asyncSubmit() or asyncWait() returns. False: push it yourself.
bool asyncSubmit(const uint8_t* src, int32_t w, int32_t h, int32_t x, int32_t y);
void asyncWait();                 // until the panel holds the last frame handed over
bool asyncOn();
// Before busLock() from something that cannot wait a whole frame (the LoRa
// radio): a push in flight finishes its current chunk and steps aside.
void busWant();
void busLock();
void busUnlock();
// Whether the panel's device holds the IDF driver's bus right now (a frame in
// flight, the radio let in between its chunks). A caller that needs that hold
// for a register-fed transfer takes one only when this is false.
bool pushHoldsBus();

#if defined(NM_CYD_C5)
// SPECTRUM's strips, which are not a frame: the strip is on its way when
// stripSend() returns, so leave it alone until the next one or stripWait().
// False: the driver would not start, send it some other way. stripWait() gives
// the bus back too, so call it before anything else uses that: touch, or the
// radio's capture, which takes the memory the strip is in.
bool stripSend(TFT_eSPI& tft, int32_t x, int32_t y, int32_t w, int32_t n, const uint16_t* px);
void stripWait(TFT_eSPI& tft);
#endif

}  // namespace FramePush
