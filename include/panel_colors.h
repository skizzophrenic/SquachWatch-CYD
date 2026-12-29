#pragma once
// Each panel's own colour baseline (inversion, and the RGB/BGR bit in
// MADCTL), shared by SquachWatch (main.cpp) and the updater
// (updater_main.cpp) so the two programs draw the same colours on the same
// board. Both XOR the user's INVERT and colour-swap settings over it.
#include <stdint.h>

// invertDisplay() sets an ABSOLUTE panel state -- it doesn't toggle
// relative to whatever TFT_INVERSION_ON/OFF a board's user-setup header
// set at compile time, it just overwrites it. That header define is
// therefore dead code for actually choosing a board's polarity -- a
// real bug found on real hardware (AWOK), several rounds of flipping
// the header setting with zero visible effect, before finding this is
// the actual control point. Settings::inverted() is a cosmetic
// per-user theme toggle, unrelated to a given panel's actual required
// polarity, so every invertDisplay() call XORs the two: this constant
// is the panel's own baseline, and the user's cosmetic toggle flips
// relative to it. File-scope (not local to setup()) so the Settings >
// INVERT row handler in loop() can use the same XOR instead of
// clobbering this baseline with an absolute call.
#if defined(WAVESHARE_C5)
// Waveshare's own ST7789 init sends INVON (0x21). UNCONFIRMED by eye until
// the board is looked at; INVERT in Settings flips it if wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(RLPHANTOM_R_ALT)
// The S024R batch that wants ILI9341_2 also wants inversion on: confirmed on
// the reporter's board (#88), washed-out colours without it.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(TWATCH_S3)
// Confirmed on the watch 2026-09-22: the ST7789 wants inversion on (as
// LilyGo's own setup says); false showed every colour inverted.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(SQW_SMALL)
// M5GFX sets invert for the StickS3's ST7789P3 and the Cardputer's ST7789V2.
// Confirmed on the stick 2026-10-04.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(WIO_TRACKER_L2_PRO)
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(FREENOVE_S3_35)
// Freenove's init for the 3.5" ST77922 turns inversion on (0x21), which is
// what QspiTFT::invertDisplay(true) sends. UNCONFIRMED by eye until the
// board is looked at; INVERT in Settings flips it if wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(FREENOVE_S3)
// Freenove's own setup for the S3 2.8" (FNK0104AB) turns inversion on, and
// confirmed on an FNK0104B 2026-09-25: colours right with INVERT untouched.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(MEOWKIT)
// The maker's own panel setup for the MeowKit's IPS ST7789 turns inversion on.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(TDECK_PLUS)
// LilyGo's T-Deck setup turns inversion on for its ST7789. UNCONFIRMED by
// eye until the board is looked at; INVERT in Settings flips it if wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(CYD32C)
// The same IPS ST7789 as the Freenove 3.2". UNCONFIRMED until looked at;
// INVERT in Settings flips it if wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(FREENOVE32)
// Freenove's own setup for the 3.2" turns inversion on. UNCONFIRMED here
// until the board is looked at; INVERT in Settings flips it if wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(CYD35)
// UNCONFIRMED on real hardware post-fix: the original port's "true"
// guess predates discovering the override bug above, so whatever
// testing produced that value was toggling a header define that does
// nothing -- not a real confirmation. Trying false first, same as
// AWOK's ILI9341 (this panel's ST7796 may differ; adjust from live
// observation).
constexpr bool PANEL_NEEDS_INVERSION = false;
#elif defined(AWOK)
// Confirmed on real hardware: true visibly changed something (proving
// this, not the dead awok_user_setup.h define, is the actual control
// point) but looked inverted/wrong. false is the ILI9341's normal
// (non-inverted) polarity, matching the original CYD board this panel
// shares a driver with.
constexpr bool PANEL_NEEDS_INVERSION = false;
#elif defined(CROWPANEL7)
// An RGB panel has no inversion register at all; Panel_RGB's invertDisplay()
// is a no-op and CrowPanelTFT hides it. False keeps the XOR in the Settings
// handler meaningful rather than pretending a control exists.
constexpr bool PANEL_NEEDS_INVERSION = false;
#elif defined(TAB5)
// A DSI video panel behind M5GFX; the app's INVERT setting has nothing to
// send, so false keeps the Settings handler's XOR honest.
constexpr bool PANEL_NEEDS_INVERSION = false;
#elif defined(WS_C5_35)
// The Waveshare C5 3.5" ST7796 wants inversion on (Waveshare's own init sends
// 0x21), validated on this board. As everywhere, the live control point is this
// constant, not the header's TFT_INVERSION_ON; INVERT in Settings flips it.
constexpr bool PANEL_NEEDS_INVERSION = true;
#elif defined(M5CORE2)
// M5GFX -- the library behind every retail Core2's picture -- turns inversion
// on for the ILI9342C; M5Core2's own TFT_eSPI fork does not, so this follows
// M5GFX. UNCONFIRMED by eye until this board is looked at; INVERT in Settings
// flips it if the colours come up wrong.
constexpr bool PANEL_NEEDS_INVERSION = true;
#else
constexpr bool PANEL_NEEDS_INVERSION = false;
#endif

constexpr uint8_t MADCTL_CMD = 0x36;
constexpr uint8_t MADCTL_MY  = 0x80;
constexpr uint8_t MADCTL_MX  = 0x40;
constexpr uint8_t MADCTL_MV  = 0x20;
constexpr uint8_t MADCTL_BGR = 0x08;

// Per-rotation MX/MY/MV bits (color-order bit excluded, ORed in
// separately below) -- copied verbatim from this project's vendored
// TFT_Drivers/<X>_Rotation.h for whichever driver this board actually
// uses, not re-derived, so a transcription slip can't quietly rotate
// or mirror the image on some rotation instead of just its color.
// ILI9341 and ST7796's tables happen to be identical; ST7789's is its
// own.
inline uint8_t madctlRotationBits(uint8_t rotation) {
#if defined(M5CORE2)
    // The Core2's ILI9342C is LANDSCAPE-native (320x240 RAM): the panel's own
    // orientation is the Core2's built-in landscape, so the portrait tables
    // below -- written for the CYD's portrait ILI9341 -- put the top of the
    // picture along the LEFT edge of the glass, mirrored, and drive 320
    // addresses down the panel's 240-row axis so the last 80 columns of the
    // frame fall off the glass entirely (seen on hardware, 2026-12-28). These
    // four are M5Stack's own values for this exact panel (their vendored
    // ILI9341_Rotation.h, the #ifdef M5STACK branches), paired with stock
    // TFT_eSPI address-window maths -- the pairing their retail firmware
    // ships with. applyColorOrder() reissues MADCTL after every
    // setRotation(), so this table reaches the glass in every rotation.
    constexpr uint8_t BITS[4] = {
        MADCTL_MY | MADCTL_MV, 0, MADCTL_MV | MADCTL_MX, MADCTL_MY | MADCTL_MX
    };
#elif defined(ST7789_DRIVER)
    constexpr uint8_t BITS[4] = {
        0, MADCTL_MX | MADCTL_MV, MADCTL_MX | MADCTL_MY, MADCTL_MV | MADCTL_MY
    };
#else  // ILI9341_DRIVER or ST7796_DRIVER -- identical rotation table
    constexpr uint8_t BITS[4] = {
        MADCTL_MX, MADCTL_MV, MADCTL_MY, MADCTL_MX | MADCTL_MY | MADCTL_MV
    };
#endif
    return BITS[rotation % 4];
}
