// DSQWatch — SET CLOCK's text, include/clock_text.h.
//
// The clock is only ever set by hand, so this is the one place a wrong time
// gets in. A slip of the finger must be refused, not turned into some other
// day; and the same words mean a different moment in summer and in winter.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "clock_text.h"
#include "test_util.h"
#include <cstdlib>

static void zone(const char* rule) { setenv("TZ", rule, 1); tzset(); }

int main() {
    using ClockText::epochOf;

    suite("A date and time, in UTC");
    zone("UTC0");
    ck("as the field shows it", epochOf("2026-12-29 14:32") == 1798554720u);
    ck("with only spaces", epochOf("2026 12 29 14 32") == 1798554720u);
    ck("single digits, and space round it", epochOf(" 2026 1 2 3 4 ") == 1767323040u);
    ck("midnight", epochOf("2026-12-29 0:00") == 1798502400u);

    suite("In a zone with summer time");
    zone("CET-1CEST,M3.5.0,M10.5.0/3");
    ck("winter is an hour ahead", epochOf("2026-12-29 14:32") == 1798554720u - 3600u);
    ck("summer is two", epochOf("2026-07-01 12:00") == 1782900000u);
    zone("UTC0");

    suite("Not a time: refused");
    ck("nothing", epochOf("") == 0 && epochOf(nullptr) == 0);
    ck("words", epochOf("tomorrow") == 0);
    ck("a number short", epochOf("2026-12-29 14") == 0);
    ck("a number over", epochOf("2026-12-29 14:32:10") == 0);
    ck("month 13, month 0", epochOf("2026-13-01 10:00") == 0 && epochOf("2026-00-01 10:00") == 0);
    ck("February 31", epochOf("2026-02-31 10:00") == 0);
    ck("February 29 only in a leap year", epochOf("2027-02-29 10:00") == 0 && epochOf("2028-02-29 10:00") != 0);
    ck("hour 24, minute 60", epochOf("2026-12-29 24:00") == 0 && epochOf("2026-12-29 10:60") == 0);
    ck("a year before the board was made, or far off", epochOf("1970-01-01 10:00") == 0 && epochOf("20266-12-29 10:00") == 0);

    return report();
}
