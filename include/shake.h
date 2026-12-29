// SquachWatch-CYD: shake and tap, on the small boards' BMI270 (StickS3,
// Cardputer ADV), and the NMTech 2.8's QMI8658, where it also says which
// way up the board is held (gravity(), for turning the screen).
//
// No touch panel on these boards, so the case itself is the finger: a SHAKE
// (several hard swings) wakes a dimmed screen, and a TAP on the case (one
// sharp knock, on its own) pokes Squachy. The accelerometer's own FIFO is
// read from loop(), so a knock a few milliseconds long is never missed
// between frames. Nothing here sleeps or takes an interrupt.
#pragma once
#include <stdint.h>

#if defined(SQUACHSIM)
// The browser emulator has no IMU: nothing here ever happens.
namespace Shake {
    enum class Event : uint8_t { NONE, SHAKE, TAP, WIGGLE };
    inline bool begin() { return false; }
    inline bool present() { return false; }
    inline Event poll(uint32_t) { return Event::NONE; }
    inline void setTrace(bool) {}
}
#else
namespace Shake {
    // WIGGLE is a lighter shake, only for waking a dimmed screen: someone
    // picking the fob up and jiggling it to see it. SHAKE is a real one.
    enum class Event : uint8_t { NONE, SHAKE, TAP, WIGGLE };
    // Finds the chip on Wire (already begun by the board's own setup),
    // uploads its configuration and starts the accelerometer. False if there
    // is no BMI270 answering; poll() then always says NONE.
    bool begin();
    bool present();
    // Call every loop. At most one event per call.
    Event poll(uint32_t now);
    // IMU on the console: every excursion from 1 g, for tuning.
    void setTrace(bool on);
}
#if defined(NMTECH28)
// Its own block: the Cardputer Zero keeps the one above word for word
// (cardputer-zero/scripts/shake_sync_check.sh).
namespace Shake {
    // Gravity on the chip's own axes, in mg, smoothed over about a quarter
    // of a second. False until the chip has given a sample.
    bool gravity(int16_t& x, int16_t& y, int16_t& z);
}
#endif
#endif
