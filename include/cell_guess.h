// Is a battery plugged in? On boards with no pin from the charger to say so
// (the Freenove S3s, the 4.0" CYD) the charger itself drives the empty socket,
// to 4.1 or 4.2 V, which reads as a full battery.
//
// It often hunts there, charging the socket's own capacitor, letting go and
// starting again, some thirty times a second: 64 readings two milliseconds
// apart have a BEAT in them that no battery has. Hearing it a few times over
// means nothing is plugged in. NOT hearing it means nothing at all: with no
// battery the 2.8" S3 held steady for half an hour (2027-01-01), exactly as a
// full battery does, and twice a rule that took stillness for a battery put a
// lamp on the home screen of a board without one.
//
// So a battery has to prove itself, with a voltage no charger ever holds: under
// 3.9 V for half a minute, which is what running off it comes to. main.cpp
// remembers that, so once is enough, until the beat is heard again. Plain
// code, no Arduino: test/cell_guess_test.cpp holds it.
#pragma once
#include <stdint.h>

struct CellGuess {
    enum Is : uint8_t { ASKING, CELL, EMPTY };
    static constexpr uint8_t  N = 64;
    static constexpr uint16_t FLOATS_MV = 2500, PROOF_MV = 3900, CHARGER_MV = 4050;   // under this nothing drives the pin; under that only a battery does; a charger holds it over the last
    static constexpr uint8_t  PROOF = 15;                     // readings in a row, two seconds apart
    static constexpr uint8_t  STILL = 0, MOVES = 1;           // what beat() says when there is none
    static constexpr int8_t   NONE = -12, GONE = -24;         // the count that says nothing is plugged in, and that a proven one is gone
    Is       is = ASKING;
    int8_t   count = 0;                                       // the same beat again -4, a still look +1, never over 0
    uint8_t  last = 0, low = 0, looks = 0;
    uint32_t at = 0;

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

    // Every plain reading (two seconds apart). True: take a look and give
    // what beat() says of it to heard().
    bool sample(uint32_t ms, uint16_t mv) {
        if (mv < FLOATS_MV) { is = EMPTY; count = 0; low = 0; return false; }
        if (mv < PROOF_MV) {
            if (low < PROOF) low++;
            if (low == PROOF) { is = CELL; count = 0; }
            return false;
        }
        low = 0;
        if (is == EMPTY || mv < CHARGER_MV) return false;     // only proof changes the first, and a load makes a battery's own voltage jump about in the second
        return !looks || ms - at >= (count < 0 || looks < 15 ? 0UL : 20000UL);
    }
    void heard(uint32_t ms, uint8_t b) {
        at = ms; if (looks < 15) looks++;
        int c = count;
        if (b == STILL) c++;
        else if (b > MOVES) {
            if (last && alike(b, last)) c -= 4;
            last = b;
        }
        count = (int8_t)(c > 0 ? 0 : c);
        if (count <= (is == CELL ? GONE : NONE)) { is = EMPTY; count = 0; looks = 0; }
    }
};
