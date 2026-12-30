// SquachWatch-CYD — the M5Stack Tab5's panel, touch and backlight, through M5GFX.
//
// M5GFX (>= 0.2.30) knows this board: it probes the expanders, reads the
// touch controller's firmware version to tell an ST7123 from an ST7121 or an
// ILI9881C, brings up the DSI bus and the panel, and hands out a 720x1280
// RGB565 framebuffer in PSRAM that the DSI peripheral scans out on its own.
// This module owns the one M5GFX object and exposes the three things the
// rest of the board layer needs: the framebuffer (for tab5_blit), the
// touch (in panel pixels, rotated) and the backlight.
#pragma once
#include <stdint.h>

namespace m5gfx { class M5GFX; }

namespace Tab5Panel {
    // Brings the panel up at TAB5_ROTATION. False if M5GFX did not find it.
    bool begin();
    bool up();
    m5gfx::M5GFX& gfx();
    bool hasTouch();

    // The DSI framebuffer: TAB5_NATIVE_H rows of TAB5_NATIVE_W RGB565 pixels,
    // lineBytes() apart. nullptr until begin() succeeded.
    uint16_t* frameBuffer();
    uint32_t  lineBytes();

    // There are two of them, and the glass shows one: a picture is written into
    // the other, hidden(), and show() trades them between two refreshes, so half
    // a picture is never seen. `which` says which of the two it is, 0 or 1: what
    // it still holds is the picture before the one showing. hidden() waits, a
    // refresh at most, until the glass has let go of it.
    // (On a panel driver that will not say when it refreshes there is only the
    // first, and the picture shows while it is written, as it did before.)
    uint16_t* hidden(int& which);
    void show();
    // Before anything draws straight to the glass through gfx(), which knows
    // only the first of the two: that one, with what is showing in it.
    void direct();

    // Write the cache back for `bytes` from `p` so the DSI engine sees it.
    void sync(const void* p, uint32_t bytes);

    // 0..255, 255 brightest -- the firmware's own convention.
    void backlight(uint8_t duty);

    // The picture half a turn round (SCREEN CHECK, Settings::tab5Flip()).
    // Some Tab5s show our picture upside down where M5Stack's own firmware is
    // upright (a report from a user's unit, 2026-11-28). The blit, the
    // fallback drawing and the touch all follow it, so the touch stays lined
    // up with the picture either way.
    void setFlip(bool on);
    bool flipped();

    // What M5GFX found, for the SCREEN CHECK and the boot log: "ST7123",
    // "ST7121" or "ILI9881C" (the older units, GT911 touch), and the P4's
    // silicon revision as "v1.0".
    const char* panelName();
    const char* touchName();
    const char* chipRev();

    // The power chip: the battery pack's mV, and the mA going into it (minus
    // is coming out). False when it does not answer.
    bool readPower(uint16_t& mv, int16_t& ma);
}

namespace Tab5Touch {
    // One finger, in panel pixels of the rotated panel (0..1279, 0..719 in
    // landscape), half a turn round when the picture is. False when nothing
    // is touching. Not clipped: a touch chip that reports in another frame
    // than M5GFX expects gives numbers outside that range, and the touch
    // calibration can still fit them (it used to drop them, so on such a
    // unit most of the glass did nothing at all).
    bool read(int16_t& x, int16_t& y);
}
