// SquachWatch-CYD — a mechanical key with a debounce window.
//
// The cube/zhengchen/STICK keys are active-LOW INPUT_PULLUP: idle is HIGH,
// a press is LOW. A bouncing contact flickers inside a few milliseconds;
// without a window each flicker is a cursor step, a press or a long-press.
// update() adopts a new level only after it has held for WINDOW_MS, and
// reports the adoption frame (the press/release edge the caller acts on).
// Pure arithmetic, no millis() of its own: the board loop and the host test
// both feed it the clock. Per-key state, so one bouncing key cannot delay
// or swallow another key's edge.
#pragma once
#include <stdint.h>

struct DebouncedKey {
    static constexpr uint32_t WINDOW_MS = 25;

    bool     down      = false;   // adopted level: true while pressed
    bool     rawWas    = false;   // level seen at the previous sample
    uint32_t rawSince  = 0;       // when the candidate level first appeared

    // Feed one raw sample (`pressed`: the button reads LOW). Returns true
    // only on the frame the adopted level flips.
    bool update(bool pressed, uint32_t now) {
        if (pressed != rawWas) {
            rawWas   = pressed;
            rawSince = now;
        }
        if (pressed == down) return false;                 // nothing pending
        if ((uint32_t)(now - rawSince) < WINDOW_MS) return false;
        down = pressed;
        return true;
    }
};
