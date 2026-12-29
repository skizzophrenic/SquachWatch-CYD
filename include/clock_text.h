// DSQWatch — a date and time as somebody types it into SET CLOCK.
//
// Year, month, day, hour and minute, with anything between them: the
// keyboard's space is one tap, its - and : are a page away. Plain C, so the
// host tests can run it; the zone is whatever tzset() was last told.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include <string.h>
#include <time.h>

namespace ClockText {

// The moment `s` names in local time, or 0 when it does not name one.
inline uint32_t epochOf(const char* s) {
    int v[5];
    uint8_t k = 0;
    while (s && *s) {
        if (*s < '0' || *s > '9') { s++; continue; }
        if (k == 5) return 0;
        int x = 0;
        for (; *s >= '0' && *s <= '9'; s++) if (x < 100000) x = x * 10 + (*s - '0');
        v[k++] = x;
    }
    // Checked here, because mktime() makes a time out of anything: February 31
    // comes back as March 3.
    if (k != 5 || v[0] < 2025 || v[0] > 2099 || v[1] < 1 || v[1] > 12 || v[2] < 1 || v[3] > 23 || v[4] > 59) return 0;
    static const uint8_t DAYS[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (v[2] > DAYS[v[1] - 1] + (v[1] == 2 && v[0] % 4 == 0 ? 1 : 0)) return 0;
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = v[0] - 1900; t.tm_mon = v[1] - 1; t.tm_mday = v[2]; t.tm_hour = v[3]; t.tm_min = v[4];
    t.tm_isdst = -1;             // summer time or not: the zone's rule says
    const time_t e = mktime(&t);
    return e > 0 ? (uint32_t)e : 0;
}

}  // namespace ClockText
