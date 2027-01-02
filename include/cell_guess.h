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
// One look is not an answer. On the same S3 with no battery, 2027-01-01, 820
// looks: a slow drift hid the beat in two of three, and one in eight sat still
// (the charger had let go for a moment). Either used to put the lamp on for
// five minutes. So they are counted, two seconds apart: a still one is +1, the
// same beat again -4, one that only moves says nothing. That socket never got
// past 6. A battery is +40, and it takes a minute and a half to be sure of one
// the charger has filled; any voltage no charger holds says so at once.
#pragma once
#include <stdint.h>

struct CellGuess {
    enum Is : uint8_t { ASKING, CELL, EMPTY };
    static constexpr uint8_t  N = 64;
    static constexpr uint16_t LOW_MV = 3980, HIGH_MV = 4340;   // where a charger holds an empty socket, give or take
    static constexpr uint8_t  STILL = 0, MOVES = 1;           // what beat() says when there is none
    static constexpr int8_t   FULL = 40, NONE = -12, MOST = 60, LEAST = -24;   // the count: a battery from here, nothing plugged in from there, and how far it goes
    Is       is = ASKING;
    int8_t   count = 0;
    uint8_t  seen = MOVES, last = 0, out = 0;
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
        if (all < 144LL * n) return STILL;             // under 12 mV either way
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

    void plugged() { is = CELL;  count = MOST;  out = 0; }
    void nothing() { is = EMPTY; count = LEAST; out = 0; }

    // Every plain reading (two seconds apart). True: take a look and give
    // what beat() says of it to heard().
    bool sample(uint32_t ms, uint16_t mv) {
        if (mv < 2500) { nothing(); return false; }                     // the pin just floats
        if (mv < LOW_MV || mv > HIGH_MV) {                               // no charger holds it there
            if (is != EMPTY || ++out >= 3) plugged();
            return false;
        }
        out = 0;
        // Again at once while there is any doubt.
        const bool sure = is == CELL ? count == MOST && seen == STILL : is == EMPTY && count <= NONE && seen != STILL;
        const uint32_t wait = !sure ? 0 : is == CELL ? 300000UL : 20000UL;
        return !looked || ms - at >= wait;
    }
    void heard(uint32_t ms, uint8_t b) {
        at = ms; looked = true; seen = b;
        int c = count;
        if (b == STILL) c++;
        else if (b > MOVES) {
            if (last && alike(b, last)) c -= 4;
            last = b;
        }
        count = (int8_t)(c > MOST ? MOST : c < LEAST ? LEAST : c);
        if (count >= FULL) is = CELL;
        else if (count <= NONE) is = EMPTY;
    }
};
