// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// The quick way to bring an angle down to within an eighth of a turn
// (include/quick_angle.h), against the long way in 64-bit-mantissa arithmetic.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "../include/quick_angle.h"
#include "test_util.h"

static uint32_t s_seed = 1;
static uint32_t rnd() { s_seed = s_seed * 1664525u + 1013904223u; return s_seed >> 8 ^ s_seed << 13; }

int main() {
    const long double quarter = 1.570796326794896619231321691639751442L;
    long wrong = 0, coarse = 0, turned = 0;
    for (long i = 0; i < 2000000; i++) {
        float x = i % 3 == 0 ? (rnd() % 100000000u) * 0.0017f : i % 3 == 1 ? (rnd() % 400000u) * 0.001f : (rnd() % 4000000u) * 0.0061f;
        if (i & 1) x = -x;
        float y[2]; const int32_t n = __ieee754_rem_pio2f(x, y);
        const long double got = (long double)y[0] + y[1];
        // whichever quarter it says, what is left over has to be the rest of the way there
        long double q = roundl((long double)x / quarter), rest = (long double)x - q * quarter;
        const long off = (((long)n - (long)fmodl(q, 4)) % 4 + 4) % 4;
        if (off) { turned++; if (off == 1) rest -= quarter; else if (off == 3) rest += quarter; else { wrong++; continue; } }
        if (fabsl(got) > 0.7855L) wrong++;                                          // an eighth of a turn, and a hair
        if (fabsl(got - rest) > 2e-7L * fabsl(rest) + 1e-11L) coarse++;
    }
    suite("the quick angle step");
    ck("never past an eighth of a turn", wrong == 0);
    ck("what is left over, to a float's worth", coarse == 0);
    ck("the other quarter only right on the line between two", turned < 50);
    float y[2];
    ck("small angles come back as they are", __ieee754_rem_pio2f(0.5f, y) == 0 && y[0] == 0.5f && y[1] == 0 && __ieee754_rem_pio2f(-0.78f, y) == 0 && y[0] == -0.78f);
    ck("one quarter, either way", __ieee754_rem_pio2f(1.5f, y) == 1 && __ieee754_rem_pio2f(-1.5f, y) == -1);
    __ieee754_rem_pio2f(INFINITY, y); ck("no such angle", std::isnan(y[0]));
    __ieee754_rem_pio2f(4.2e9f, y); ck("49 days of milliseconds", fabsf(y[0]) <= 0.7854f);
    return report();
}
