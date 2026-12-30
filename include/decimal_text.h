#pragma once
// "-33.857" as a whole number of its last places: with 3 places, -33857.
// Exact, and it is instead of atof(): three calls to that were all that kept
// the C library's 6 KB of decimal reading in a CYD's build.
#include <stdint.h>

static inline int32_t decimalText(const char* s, uint8_t places) {
    while (*s == ' ') s++;
    const bool neg = *s == '-';
    if (neg || *s == '+') s++;
    int32_t v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if (*s == '.') s++; else s = "";
    for (; places; places--) { v *= 10; if (*s >= '0' && *s <= '9') v += *s++ - '0'; else s = ""; }
    return neg ? -v : v;
}
