// SquachWatch-CYD -- is it on the cable, and is it full?
//
// For the boards that read their cell through a divider and have no wire from
// the charger to say so (the T-Deck, the Freenoves, the ZLX). All there is to
// go on is one voltage, so the two answers are guesses, and these are the
// rules they go by. Plain code, no Arduino: test/cable_guess_test.cpp holds it.
//
//   on    three readings in a row, all 40 mV over the MOST the last minute
//         read. Over the least was the old rule, and anything that let go of
//         the battery passed for a cable: a screen going dark, a radio going
//         quiet. When the load is changed by us the minute starts again.
//   off   three in a row 40 mV under the most the last minute read; or 25 mV
//         under the most since the cable went in, for three minutes. A full
//         cell hardly drops when it is unplugged, and the old rule went on
//         saying "charging" for hours.
//   full  only asked for while CHARGE MODE is up, where the cable is a given:
//         it has stopped climbing for an hour, or climbed, stopped and eased
//         back off, which is the charger letting go.
#pragma once
#include <stdint.h>

struct CableGuess {
    static constexpr uint8_t N = 30;             // a minute of readings two seconds apart
    uint16_t hist[N];
    uint8_t  n = 0, at = 0, ups = 0, downs = 0;
    uint16_t top = 0, load = 0;
    uint32_t lowAt = 0;
    bool     cable = false, low = false;

    void clear() { n = at = ups = downs = 0; low = false; }
    // One reading. `host`: a computer is talking to us down the USB, which is a
    // cable and no guess. `what`: anything that changes when our own load does.
    void sample(uint32_t ms, uint16_t mv, uint16_t what, bool host) {
        if (what != load) { load = what; clear(); if (cable) top = mv; }
        uint16_t most = 0;
        for (uint8_t i = 0; i < n; i++) if (hist[i] > most) most = hist[i];
        const bool enough = n >= 5;
        ups   = enough && mv >= most + 40 ? ups + 1 : 0;
        downs = enough && mv + 40 <= most ? downs + 1 : 0;
        if (host || (!cable && ups >= 3)) { if (!cable) { cable = true; top = mv; } if (ups >= 3) clear(); }
        else if (cable) {
            if (mv > top) top = mv;
            if (mv + 25 > top) low = false;
            else if (!low) { low = true; lowAt = ms; }
            if (downs >= 3 || (low && ms - lowAt >= 180000UL)) { cable = false; clear(); }
        }
        // A reading that may be the start of either waits outside until it is settled.
        if (ups || downs) return;
        hist[at] = mv; at = (uint8_t)((at + 1) % N); if (n < N) n++;
    }
};

struct FullGuess {
    uint16_t first = 0, top = 0;
    uint32_t topAt = 0, fullAt = 0;
    bool     full = false;
    void begin(uint32_t ms) { first = top = 0; topAt = ms; full = false; }
    void sample(uint32_t ms, uint16_t mv) {
        if (full || mv < 2500) return;
        if (!first) { first = top = mv; topAt = ms; return; }
        if (mv > top + 4) { top = mv; topAt = ms; return; }
        if (top < 4120) return;                  // nowhere near: a cable that gives nothing, not a full cell
        const uint32_t flat = ms - topAt;
        if ((flat >= 3600000UL && mv + 15 > top) || (flat >= 600000UL && mv + 15 <= top && mv >= 4060 && top >= first + 20)) { full = true; fullAt = ms; }
    }
};
