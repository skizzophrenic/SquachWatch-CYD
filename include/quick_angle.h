// DSQWatch
//
// Taken from SquachWatch-CYD by TalkingSasquach and contributors:
// https://github.com/skizzophrenic/SquachWatch-CYD
// Header modified for DSQWatch, December 2026. The third-party material below
// keeps its own licence.

// How many quarter turns are in x, and what is left over, as two floats. See slim_link.cpp.
// After reduce_large() in Arm's optimized-routines (math/sincosf.h):
// Copyright (c) 2018-2024, Arm Limited. SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
// 2/pi, a byte further along each time.
static const uint32_t TWO_OVER_PI[24] = {
    0xa2,       0xa2f9,     0xa2f983,   0xa2f9836e, 0xf9836e4e, 0x836e4e44, 0x6e4e4415, 0x4e441529, 0x441529fc, 0x1529fc27, 0x29fc2757, 0xfc2757d1,
    0x2757d1f5, 0x57d1f534, 0xd1f534dd, 0xf534ddc0, 0x34ddc0db, 0xddc0db62, 0xc0db6295, 0xdb629599, 0x6295993c, 0x95993c43, 0x993c4390, 0x3c439041 };
extern "C" int32_t __ieee754_rem_pio2f(float x, float* y) {
    union { float f; uint32_t u; } v = { x };
    const uint32_t neg = v.u >> 31, ix = v.u & 0x7fffffff;
    if (ix <= 0x3f490fd8) { y[0] = x; y[1] = 0; return 0; }              // within pi/4 already
    if (ix >= 0x7f800000) { y[0] = y[1] = x - x; return 0; }             // no such angle
    float a, b; int32_t n;
    if (ix < 0x4016cbe4) {                                               // under 3 pi/4: one quarter turn
        const float z = (neg ? -x : x) - 1.5707855225e+00f, w = 1.0804334124e-05f;
        a = z - w; b = (z - a) - w; n = 1;
    } else {
        const uint32_t* p = &TWO_OVER_PI[(ix >> 26) & 15];
        const uint32_t m = ((ix & 0xffffff) | 0x800000) << ((ix >> 23) & 7);
        uint64_t r = (uint64_t)(m * p[0]) << 32 | (uint32_t)((uint64_t)m * p[8] >> 32);
        r += (uint64_t)m * p[4];                                         // quarter turns, 62 bits after the point
        n = (int32_t)((r + (1ull << 61)) >> 62);
        r -= (uint64_t)(uint32_t)n << 62;
        const bool under = (int64_t)r < 0;
        if (under) r = 0 - r;
        if (!r) { a = b = 0; }
        else {
            const int lz = __builtin_clzll(r); r <<= lz;
            const uint32_t h = (uint32_t)(r >> 32), l = (uint32_t)r;
            const uint64_t q = (uint64_t)h * 0xc90fdaa2u + ((uint64_t)h * 0x2168c235u >> 32) + ((uint64_t)l * 0xc90fdaa2u >> 32);   // times pi/2
            union { uint32_t u; float f; } s = { (uint32_t)(127 - 21 - lz) << 23 };
            const float hi = (float)(int32_t)(q >> 40) * s.f, lo = (float)(uint32_t)(q >> 8) * s.f * 2.3283064365386963e-10f;
            a = hi + lo; b = (hi - a) + lo;
            if (under) { a = -a; b = -b; }
        }
        n &= 3;
    }
    if (neg) { a = -a; b = -b; n = -n; }
    y[0] = a; y[1] = b;
    return n;
}
