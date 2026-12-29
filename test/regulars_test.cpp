// DSQWatch — the regulars.
//
// What this guards: a device gets a name on its third DAY, not its third
// sighting; keeps that name; a full table drops the one not seen for
// longest; and "just became a regular" fires exactly once.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "test_util.h"
#include "regulars.h"
#include "clock.h"
#include <cstring>

namespace Clock {
bool     trusted()  { return true; }
uint32_t localDay() { return 20000; }
}

static void mac(uint8_t* m, uint16_t n) { memset(m, 0, 6); m[0] = 0x02; m[4] = (uint8_t)(n >> 8); m[5] = (uint8_t)n; }

int main() {
    Regulars::begin();
    uint8_t ring[6], tag[6];
    mac(ring, 1); mac(tag, 2);

    suite("Three days makes a regular");
    for (int k = 0; k < 5; k++) Regulars::noteOnDay(ring, DetectionType::RING, 100);
    ck("five sightings in one day is one day", Regulars::daysFor(ring) == 1 && !Regulars::nameFor(ring));
    Regulars::noteOnDay(ring, DetectionType::RING, 101);
    ck("two days, still no name", !Regulars::nameFor(ring));
    Regulars::noteOnDay(ring, DetectionType::RING, 102);
    const char* n = Regulars::nameFor(ring);
    ck("three days: named", n && *n);
    ck("it just became one, once", Regulars::takeNewRegular(ring) && !Regulars::takeNewRegular(ring));
    Regulars::noteOnDay(ring, DetectionType::RING, 103);
    ck("the name sticks", Regulars::nameFor(ring) == n);
    ck("count is one", Regulars::count() == 1);

    suite("Different devices, different names");
    for (uint32_t d = 100; d < 103; d++) Regulars::noteOnDay(tag, DetectionType::AIRTAG, d);
    ck("both named, differently", Regulars::nameFor(tag) && strcmp(Regulars::nameFor(tag), n) != 0);

    suite("A full table drops a stranger before a regular");
    uint8_t m[6];
    // Two regulars are in it, so this is two strangers more than fit.
    for (uint16_t k = 10; k < 10 + Regulars::CAP; k++) { mac(m, k); Regulars::noteOnDay(m, DetectionType::TILE, 200u + k); }
    ck("the ring, last seen day 103, kept its name", Regulars::nameFor(ring) == n);
    ck("the newest stranger is in", Regulars::daysFor(m) == 1);
    mac(m, 10);
    ck("the stranger not seen for longest is out", Regulars::daysFor(m) == 0);

    suite("All of them named: the one not seen for longest");
    Regulars::reset();
    for (uint16_t k = 0; k < Regulars::CAP; k++)
        for (uint32_t d = 0; d < 3; d++) { mac(m, (uint16_t)(300 + k)); Regulars::noteOnDay(m, DetectionType::TILE, 400u + k + d); }
    ck("a full house", Regulars::count() == Regulars::CAP);
    Regulars::noteOnDay(ring, DetectionType::RING, 500);
    mac(m, 300);
    ck("the oldest made room", Regulars::daysFor(m) == 0 && Regulars::daysFor(ring) == 1);

    suite("Two weeks of days, and who is missing");
    Regulars::reset();
    uint8_t gone = 0;
    for (uint32_t d = 19990; d < 20000; d++) Regulars::noteOnDay(ring, DetectionType::RING, d);
    ck("ten days running, not today", Regulars::bitsAt(0) == 0x7FE);
    ck("somebody is missing", Regulars::missing(gone) && gone == 10);
    Regulars::noteOnDay(ring, DetectionType::RING, 20000);
    ck("there he is", !Regulars::missing(gone) && Regulars::bitsAt(0) == 0x7FF);

    suite("A regular kept backwards (before v1.25.0) keeps its name");
    {
        Regulars::reset();
        const uint8_t old[6] = { 0xC4, 0x45, 0xCF, 0xC1, 0xC5, 0x5E };
        const uint8_t fwd[6] = { 0x5E, 0xC5, 0xC1, 0xCF, 0x45, 0xC4 };
        for (uint32_t d = 300; d < 310; d++) Regulars::noteOnDay(old, DetectionType::TILE, d);
        const char* was = Regulars::nameFor(old);
        ck("it had a name", was != nullptr);
        ck("the same name the new way round", was && Regulars::nameFor(fwd) == was);
        Regulars::noteOnDay(fwd, DetectionType::TILE, 310);
        ck("seen again: one more day, not a new regular", Regulars::daysFor(fwd) == 11 && Regulars::count() == 1);
    }

    suite("Reset");
    Regulars::reset();
    ck("empty", Regulars::count() == 0 && Regulars::daysFor(tag) == 0);
    return report();
}
