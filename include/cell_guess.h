// SquachWatch-CYD -- is there a battery in the socket at all?
//
// On the Freenove boards the charger feeds its own empty socket: with nothing
// plugged in the pin reads 4.16 V, which is a nearly full battery to anybody
// who only looks once. But a charger with nothing to charge fills a small
// capacitor, stops, lets it fall and starts again, 35 times a second, and a
// battery sits still. Measured on the 2.8" S3, 2026-12-29: a saw of 45 mV.
//
// So: 64 readings, two milliseconds apart, and is there a BEAT in them? Not
// "do they move", which a radio can do to a tired battery. Three looks that
// hear the same beat are an empty socket. Plain code, no Arduino:
// test/cell_guess_test.cpp holds it.
#pragma once
#include <stdint.h>

struct CellGuess {
    enum Is : uint8_t { ASKING, CELL, EMPTY };
    static constexpr uint8_t  N = 64;
    static constexpr uint16_t LOW_MV = 3980, HIGH_MV = 4340;   // where a charger holds an empty socket, give or take
    Is       is = ASKING;
    uint8_t  same = 0, last = 0, out = 0;
    uint32_t at = 0;
    bool     looked = false;

    // How many readings one beat takes, or 0 if they have none: how alike the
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
        if (all < 81LL * n) return 0;                  // under 9 mV either way: sitting still
        bool dip = false;
        int64_t best = 0;
        uint8_t where = 0;
        for (uint8_t k = 2; k <= n / 2; k++) {
            const int64_t c = like(k);
            if (!dip) dip = c * 100 < -30 * all;
            else if (c > best) { best = c; where = k; }
        }
        return best * 2 >= all ? where : 0;
    }

    // Every plain reading (two seconds apart). True: take a look and give
    // what beat() says of it to heard().
    bool sample(uint32_t ms, uint16_t mv) {
        if (mv < 2500) { is = EMPTY; same = 0; return false; }          // the pin just floats
        if (mv < LOW_MV || mv > HIGH_MV) {                               // no charger holds it there
            if (is != EMPTY || ++out >= 3) { is = CELL; same = out = 0; }
            return false;
        }
        out = 0;
        const uint32_t wait = is == ASKING || same ? 0 : is == EMPTY ? 20000UL : 300000UL;
        return !looked || ms - at >= wait;
    }
    void heard(uint32_t ms, uint8_t b) {
        at = ms; looked = true;
        if (!b) { is = CELL; same = 0; return; }
        const bool alike = same && b + 2 >= last && b <= last + 2;
        same = alike ? (uint8_t)(same + 1) : 1; last = b;
        if (same >= (is == CELL ? 5 : 3)) { is = EMPTY; same = 0; }
    }
};
