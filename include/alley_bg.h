#pragma once
// ALLEY CAT: Alley Cat's alley and her cat, from the SD card. The cat herself
// (src/alley/, her code from the MeowKit) is the ALLEY CAT pet; this file is
// the card side: finding the pack, the picture, and painting her frames.
//
// The picture (her rainy alley, 320x192) and the cat (64 poses, 48x48) come
// from ALLEYCAT.PAK on the card -- 209 KB that the firmware never carries.
// tools/make_pack.py builds the file from packs/alleycat/*.png. Pixel art by
// Alley Cat, used with her permission.
//
// A 2.8in CYD has no PSRAM and about 14 KB in its largest free block, so the
// picture is never held in memory: every frame reads it from the card straight
// into the screen buffer (61,440 bytes, 38 ms at 20 MHz, measured on the soak
// board 2026-12-05), then the cat is drawn over it and Squachy over both.
//
// A board with PSRAM reads the whole pack into it once, when the card is
// mounted, and draws from there: no card traffic per frame, so a card on a
// slow or shared bus (the T-Deck's 4 MHz, shared with its screen) is fine.
//
// Only where that works: a 320x240 8-bit frame, and either PSRAM or a card
// with a bus of its own (the #else branch of SdLog::begin()). So the classic
// CYDs, and the 320x240 boards with PSRAM and a card slot: the T-Deck Plus,
// the Wio Tracker L2 Pro (built as a T-Deck), the MeowKit, the Freenove S3
// 2.8in, and the C5 boards (NM-CYD-C5, Marauder V8). Not the bigger panels
// (her scene is laid out for 320x240), the boards with no slot in use (the
// watch, the CrowPanel), the StickS3 or the Cardputer (by choice), the
// 3.5in CYDs (no PSRAM, banded frame) or the AWOK (no PSRAM, 4 MHz card).
// The emulator has it too, reading the pack from packs/alleycat/ (or
// SQUACH_PACK) and in the browser from what the page hands it.
#include <stdint.h>
#include <stddef.h>

class TFT_eSPI;

#if !defined(ARDUINO_ARCH_ESP32)
  #if !defined(TWATCH_S3) && !defined(CARDPUTER_ADV) && !defined(SQW_SMALL) && !defined(TAB5)
    #define SQW_ART_PACK 1
  #endif
#elif defined(TAB5) && !defined(CROWPANEL_P4)   // the pack is built into the firmware (alley_bg.cpp)
  #define SQW_ART_PACK 1
#elif (defined(CYD) && !defined(CYD35) && !defined(WS_C5_35) && !defined(WAVESHARE_C5) && \
       !defined(CROWPANEL7) && !defined(AWOK)) || \
      defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(NMTECH28) || defined(CORES3) || defined(WS_S3_AMOLED175) || defined(M5TOUGH) || defined(FREENOVE_S3) || \
      defined(FREENOVE_S3_35)
  #define SQW_ART_PACK 1
#endif
#ifndef SQW_ART_PACK
  #define SQW_ART_PACK 0
#endif
// Her alley at 1.5x on a 480x320 (fits() below): only the Freenove 3.5in
// and the emulator carry that code; every other board is 320x240 and keeps
// the bytes.
#if !defined(ARDUINO_ARCH_ESP32) || defined(FREENOVE_S3_35) || (defined(TAB5) && !defined(CROWPANEL_P4))
  #define SQW_ALLEY_BIG 1
#else
  #define SQW_ALLEY_BIG 0
#endif

namespace AlleyBg {
    // The card was mounted: look for the pack and check it end to end.
    // SdLog::begin() calls it; it says what it found on the console.
    void cardMounted();
    // The card was let go (HUMAN SENSING borrows its memory) or is gone.
    void cardGone();
    // A good pack is on the card.
    bool ready();
    // The screens her alley is laid out for: 320x240 as she drew it, and
    // 480x320 (the Freenove 3.5in) at 1.5x. Upright is neither.
    // Her code thinks in her 320-wide alley. On a 480x320 everything she
    // places is 1.5x on the screen: toScreen() takes her numbers to screen
    // pixels and toLogical() brings a screen pixel (a touch, Squachy's box)
    // back. Both are 1:1 on a 320x240. Set by the last frame drawn.
    // The Tab5's 640x360 is stretched to fit: 2x across, 1.5x down, so
    // across and down have their own (toScreen/toLogical are the down scale,
    // which is also the one a size or a cat's proportions use). Every other
    // screen has one scale for both.
#if SQW_ALLEY_BIG
    bool fits(int w, int h);
    int toScreen(int v);
    int toLogical(int v);
    int toScreenX(int v);
    int toLogicalX(int v);
    int toScreenY(int v);
    int toLogicalY(int v);
#else
    inline bool fits(int w, int h) { return w == 320 && h == 240; }
    inline int toScreen(int v) { return v; }
    inline int toLogical(int v) { return v; }
    inline int toScreenX(int v) { return v; }
    inline int toLogicalX(int v) { return v; }
    inline int toScreenY(int v) { return v; }
    inline int toLogicalY(int v) { return v; }
#endif
    // Her alley alone into rows [yTop, yBottom) of t, stretched over rows
    // 0..yBottom (behind menus, and while the card is in but ALLEY CAT mode
    // is not drawing the main screen). False when it could not -- no pack, a
    // read that failed, a frame that is not 320x240 8-bit -- and the caller
    // draws another background instead.
    bool draw(TFT_eSPI& t, uint32_t now, int yTop, int yBottom);
    // Her scene the way her alley_scene.cpp lays it out: the picture's 192
    // rows stretched over screen rows 0..floor, so her anchors (the crate,
    // the dumpster, the door) land where her numbers say; below the floor
    // the ground carries on mirrored. Clipped to [yTop, yBottom).
    bool drawScene(TFT_eSPI& t, int yTop, int yBottom, int floor);
    // One of her frames (0-63, packs/alleycat/cat.png) scaled to `size`
    // pixels of 48, centred on feetX with its lowest visible row on feetY,
    // mirrored if asked -- her AlleyCat::paint(), reading the card instead
    // of flash. The painted box comes back in left/top/right/bottom.
    bool paint(TFT_eSPI& t, uint8_t frame, int feetX, int feetY, int size, bool mirror,
               int yTop, int yBottom, int& left, int& top, int& right, int& bottom);
    // Done reading for this frame: lets go of the file (the card has two
    // slots and the log needs one).
    void endFrame();
    // Her words (packs/alleycat/lines.txt, carried in the pack): how many
    // lines group `group` has (0 for a pack from before there were words),
    // and line `i` of it into out (NUL-ended, cut to fit). Read off the card
    // each time she speaks; nothing is kept in memory.
    uint8_t lineCount(uint8_t group);
    bool line(uint8_t group, uint8_t i, char* out, size_t n);
    // The emulator: the pack's bytes, from a file or from the web page.
    bool loadFromMemory(const uint8_t* data, size_t len);
}
