// SquachWatch-CYD -- is there a battery in the socket at all?
//
// On the Freenove boards the charger feeds its own empty socket: with nothing
// plugged in the pin reads 4.16 V, which is a nearly full battery to anybody
// who only looks once. But a charger with nothing to charge fills a small
// capacitor, stops, lets it fall and starts again, 35 times a second, and a
// battery sits still. Measured on the 2.8" S3, 2026-12-29: a saw of 45 mV.
//
// So: 64 readings, two milliseconds apart, and is there a BEAT in them? Not
// "do they move", which a radio can do to a tired battery. Plain code, no
// Arduino: test/cell_guess_test.cpp holds it.
//
// One look is not an answer. On the same S3 with no battery, 2027-01-01, 69
// looks of 120 heard no beat, because a slow drift lay over it; one of those
// used to put the lamp on for five minutes. What none of the 120 did was sit
// still. So a still look means a battery, a beat means none, and a look that
// moves without a beat is only a small vote, which the next beat outweighs.
#pragma once
#include <stdint.h>

struct CellGuess {
    enum Is : uint8_t { ASKING, CELL, EMPTY };
    static constexpr uint8_t  N = 64;
    static constexpr uint16_t LOW_MV = 3980, HIGH_MV = 4340;   // where a charger holds an empty socket, give or take
    static constexpr uint8_t  STILL = 0, MOVES = 1;           // what beat() says when there is none
    static constexpr int8_t   SURE = 8, MOST = 16;            // votes: to answer at all, and to change the answer
    Is       is = ASKING;
    int8_t   votes = 0;                                       // over 0: nothing plugged in
    uint8_t  seen = STILL, last = 0, still = 0, out = 0;
    uint32_t at = 0;
    bool     looked = false;

    // How many readings one beat takes, or STILL or MOVES: how alike the
    // readings are to themselves a little later. Unlike at half a beat, alike
    // again at a whole one.
    static uint8_t beat(const uint16_t* v, uint8_t n) {
        uint32_t sum = 0;
        for (uint8_t i = 0; i < n; i++) sum += v[i];
        const int32_t mean = (int32_t)(sum / n);
        auto like = [&](uint8_t k) {
            int64_t s = 0;
            for (uint8_t i = 0; i + k < n; i++) s += (int32_t)(v[i] - mean) * (int32_t)(v[i + k] - mean);
            return s * n / (n - k);
        };
        const int64_t all = like(0);
        if (all < 81LL * n) return STILL;              // under 9 mV either way
        bool dip = false;
        int64_t best = 0;
        uint8_t where = 0;
        for (uint8_t k = 2; k <= n / 2; k++) {
            const int64_t c = like(k);
            if (!dip) dip = c * 100 < -30 * all;
            else if (c > best) { best = c; where = k; }
        }
        return best * 2 >= all ? where : MOVES;
    }

    // The same beat: as long, twice as long or half, give or take. A look can
    // hear every second one.
    static bool alike(uint8_t a, uint8_t b) {
        auto near = [](int x, int y) { return x - y <= 3 && y - x <= 3; };
        return near(a, b) || near(a, 2 * b) || near(2 * a, b);
    }

    void plugged() { is = CELL; votes = -MOST; still = out = 0; }

    // Every plain reading (two seconds apart). True: take a look and give
    // what beat() says of it to heard().
    bool sample(uint32_t ms, uint16_t mv) {
        if (mv < 2500) { is = EMPTY; votes = MOST; still = out = 0; return false; }   // the pin just floats
        if (mv < LOW_MV || mv > HIGH_MV) {                               // no charger holds it there
            if (is != EMPTY || ++out >= 3) plugged();
            return false;
        }
        out = 0;
        // Again at once while there is any doubt.
        const bool soon = is == ASKING || seen > MOVES || still || (is == EMPTY ? votes < SURE : votes > -SURE);
        const uint32_t wait = soon ? 0 : is == CELL && seen == STILL ? 300000UL : 20000UL;
        return !looked || ms - at >= wait;
    }
    void heard(uint32_t ms, uint8_t b) {
        at = ms; looked = true; seen = b;
        if (b == STILL) {
            if (is != EMPTY || ++still >= 2) plugged();
            return;
        }
        still = 0;
        const bool same = b > MOVES && last && alike(b, last);
        if (b > MOVES) last = b;
        votes = (int8_t)(votes + (same ? 4 : -1));
        if (votes > MOST) votes = MOST;
        if (votes < -MOST) votes = -MOST;
        if (votes >= (is == CELL ? MOST : SURE)) is = EMPTY;
        else if (votes <= (is == EMPTY ? -MOST : -SURE)) is = CELL;
    }
};
