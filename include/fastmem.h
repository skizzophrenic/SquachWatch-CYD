// Faster memory: the classic ESP32's program chip read at 80 MHz, not 40.
//
// Every classic board is built, and starts, at 40: a memory chip that cannot
// keep up at 80 would otherwise never start again without a cable. So the
// speed is never part of the image. The board starts at 40, and once it is up
// it reads its own program at both speeds and compares. The same all through:
// it stays at 80. One difference: back to 40 on the spot, for good.
//
// A chip can also pass the reading and still fail later (warm, or on a poor
// supply), so three more things watch it:
//   - a note is saved BEFORE the first switch. A board that crashes with the
//     note still up starts at 40 next time and stays there.
//   - every start reads a few pieces at both speeds before going fast.
//   - one small piece is read again every minute, against its sum at 40.
//
// Nothing here runs while a new version is on probation (ota_core.cpp): a
// crash then would undo the update and blame the wrong thing.
//
// Classic ESP32 without PSRAM only. Every other board already reads at 80, or
// has its own timing; there the calls do nothing.
#pragma once
#include <stdint.h>

namespace FastMem {

// ---- the rules, with no hardware in them (test/fastmem_test.cpp) -------------

// What is saved, one byte. TRY counts starts that went fast and never got as
// far as OK; CRASH counts crashes at 80 after OK, with no clean spell between.
enum : uint8_t { NEW = 0, OK = 1, BAD_READ = 2, BAD_CRASH = 3, TRY = 0x10, CRASH = 0x20 };
constexpr uint8_t TRIES = 3, CRASHES = 3;

inline bool failed(uint8_t s) { return s == BAD_READ || s == BAD_CRASH; }
inline bool proven(uint8_t s) { return s == OK || (s & 0xF0) == CRASH; }

// At start-up: the byte this start goes by. `crashed`: the last life ended in a
// panic or a watchdog. `wasFast`: it was reading at 80 when it did.
inline uint8_t atStart(uint8_t s, bool crashed, bool wasFast) {
    if (failed(s) || s == NEW) return s;
    if ((s & 0xF0) == TRY) {
        if (crashed) return BAD_CRASH;
        // Not a crash we know of: a pulled plug, or a freeze somebody pulled
        // the plug on. Both look the same, so it gets a few goes, not endless.
        return (s & 0x0F) >= TRIES ? (uint8_t)BAD_CRASH : s;
    }
    if (proven(s)) {
        if (!crashed || !wasFast) return s;
        const uint8_t n = (uint8_t)((s == OK ? 0 : (s & 0x0F)) + 1);
        return n >= CRASHES ? (uint8_t)BAD_CRASH : (uint8_t)(CRASH | n);
    }
    return NEW;   // a byte from nowhere: start over
}

// About to go fast without a pass on record.
inline uint8_t beforeTry(uint8_t s) {
    return (uint8_t)(TRY | ((s & 0xF0) == TRY ? (s & 0x0F) + 1 : 1));
}

// ---- the board ---------------------------------------------------------------

void begin();                 // setup(), early: at 40, before anything is drawn
void tick(uint32_t now);      // every loop
bool on();                    // reading at 80 now
const char* status();         // one line, for the console
bool console(const char* arg);   // FASTMEM, FASTMEM OFF, FASTMEM RETRY

}  // namespace FastMem
