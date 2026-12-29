// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// The rules for the faster memory (include/fastmem.h): when a board may read
// its program at 80 MHz, and when it must never try again.
#include "fastmem.h"
#include <cstdio>
using namespace FastMem;
static int bad = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); bad++; } } while (0)

int main() {
    // A board that has never tried is left alone, crash or not.
    CHECK(atStart(NEW, false, false) == NEW);
    CHECK(atStart(NEW, true, false) == NEW);

    // The note goes up before the first switch; a crash with it up is final.
    uint8_t s = beforeTry(NEW);
    CHECK((s & 0xF0) == TRY && !proven(s) && !failed(s));
    CHECK(atStart(s, true, true) == BAD_CRASH);
    CHECK(atStart(s, true, false) == BAD_CRASH);   // the RTC note can be lost; the saved one is enough

    // A freeze somebody pulls the plug on looks like a plain power cut: a few
    // goes, then no more. Never endless.
    s = NEW;
    int goes = 0;
    for (int i = 0; i < 20 && !failed(s); i++) { s = atStart(s, false, false); if (failed(s)) break; s = beforeTry(s); goes++; }
    CHECK(s == BAD_CRASH && goes == TRIES);

    // Passed: stays passed through restarts, power cuts and crashes at 40.
    CHECK(atStart(OK, false, true) == OK);
    CHECK(atStart(OK, true, false) == OK);
    // Three crashes at 80 with no clean spell between: done.
    s = OK; goes = 0;
    while (!failed(s) && goes < 20) { CHECK(proven(s)); s = atStart(s, true, true); goes++; }
    CHECK(s == BAD_CRASH && goes == CRASHES);

    // Failed is for good, whatever happens next.
    for (int c = 0; c < 2; c++) for (int f = 0; f < 2; f++) {
        CHECK(atStart(BAD_CRASH, c, f) == BAD_CRASH);
        CHECK(atStart(BAD_READ, c, f) == BAD_READ);
    }
    // Every byte there is leads somewhere sensible, and a failed one never
    // turns into a proven one.
    for (int v = 0; v < 256; v++) for (int k = 0; k < 4; k++) {
        const uint8_t r = atStart((uint8_t)v, k & 1, k & 2);
        CHECK(failed(r) || proven(r) || r == NEW || (r & 0xF0) == TRY);
        if (failed((uint8_t)v)) CHECK(!proven(r));
        if (r == OK) CHECK(v == OK);
    }
    std::printf(bad ? "fastmem: %d FAILED\n" : "fastmem: ok\n", bad);
    return bad ? 1 : 0;
}
