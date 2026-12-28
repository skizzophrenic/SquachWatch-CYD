// How long the battery has left (batt_log.h).
#include "test_util.h"
#include "batt_log.h"
#include "due.h"
#include "tab5_battery.h"
using namespace BattLog;
int main() {
    suite("The fall of the percent");
    Log l; uint32_t t = 1000;
    ck("nothing read yet: no guess", minutesLeft(l, t) == -1);
    note(l, t, 90, false);
    ck("one reading: no guess", minutesLeft(l, t) == -1);
    for (int i = 1; i <= 12; i++) { t += STEP_MS; note(l, t, (uint8_t)(90 - i * 2), false); }   // 12% an hour
    ck("66% at 12% an hour is 5 and a half hours", minutesLeft(l, t) >= 300 && minutesLeft(l, t) <= 345);
    for (int i = 0; i < 6; i++) { t += STEP_MS; note(l, t, (uint8_t)(66 - i - 1), false); }      // now half as fast
    ck("slower for an hour: it says longer", minutesLeft(l, t) > 500);
    note(l, t, 60, true);
    ck("on the cable: no guess", minutesLeft(l, t) == -1 && l.n == 0);
    note(l, t, 100, false); t += 5 * 60000; note(l, t, 97, false);
    ck("five minutes is too soon", minutesLeft(l, t) == -1);
    suite("The way up");
    Log c; t = 5000;
    note(c, t, 38, true);
    ck("just plugged in: no guess", minutesToFull(c, t) == -1);
    t += 60000; note(c, t, 45, true);                                        // the voltage jumped
    t += 120000; note(c, t, 45, true); t += 60000; note(c, t, 46, true);     // the first real step
    ck("one step: no guess", minutesToFull(c, t) == -1);
    for (int i = 1; i <= 20; i++) { t += 90000; note(c, t, (uint8_t)(46 + i), true); }   // 1% every 90 s
    ck("66% at 40% an hour is 51 minutes", minutesToFull(c, t) >= 48 && minutesToFull(c, t) <= 54);
    ck("and not the time left", minutesLeft(c, t) == -1);
    note(c, t, 100, true);
    ck("full: nothing to count", minutesToFull(c, t) == -1);
    note(c, t, 99, false);
    ck("off the cable: nothing to count", minutesToFull(c, t) == -1);
    t += 60000; note(c, t, 99, true);
    ck("back on: it starts over", c.upAt == 0 && c.upPct == 99);
    suite("Twelve hours and no more");
    Log m; t = 0xFFFFFFFF - 3 * STEP_MS;                                      // across the clock's wrap
    for (int i = 0; i < 100; i++) { note(m, t, (uint8_t)(100 - i / 2), false); t += STEP_MS; }
    ck("the log is full and in order", m.n == CAP && m.pct[0] == 86 && m.pct[CAP - 1] == 51);
    ck("and still answers", minutesLeft(m, t) > 900 && minutesLeft(m, t) < 1200);
    suite("What it goes to");
    const Use a = use(255, false, 240, false, true), b = use(0, false, 80, true, false);
    ck("adds up to a hundred", a.screen + a.radio + a.draw + a.sound == 100 && b.radio + b.draw == 100);
    ck("a dark screen costs nothing", b.screen == 0 && b.sound == 0 && a.screen > 30);
    suite("One cell's voltage");
    ck("empty, half and full", cellPct(3000) == 0 && cellPct(3850) == 50 && cellPct(4300) == 100);
    ck("between two marks", cellPct(3950) > 60 && cellPct(3950) < 75);
    suite("The Tab5's two cells");
    {
        using namespace Tab5Battery;
        ck("8 V and 500 mA out of the chip", mvFromRaw(6400) == 8000 && maFromRaw(1000) == -500 && maFromRaw(-2000) == 1000);
        State s;
        Tab5Battery::note(s, 0, 0);
        ck("no pack: nothing to show", !s.any);
        Tab5Battery::note(s, 7700, -600);
        const uint8_t p0 = s.pct;
        ck("running on it", s.any && !s.cable && p0 > 50 && p0 < 65);
        ck("the sag is given back", p0 > cellPct(3850));
        Tab5Battery::note(s, 7740, -600);
        ck("a wobble up holds still", s.pct == p0);
        for (int i = 0; i < 60; i++) Tab5Battery::note(s, 7500, -600);
        ck("down it goes", s.pct < p0 && !s.cable);
        const uint8_t p1 = s.pct;
        Tab5Battery::note(s, 7750, 900);
        ck("the cable goes in", s.cable && s.pct + 8 > p1 && s.pct < p1 + 8);
        for (int i = 0; i < 90; i++) Tab5Battery::note(s, 8400, 0);
        ck("full, and still on the cable", s.cable && s.pct == 100);
        State c;
        for (int i = 0; i < 90; i++) Tab5Battery::note(c, 8400, 400);
        ck("still taking current: not full yet", c.cable && c.pct > 90 && c.pct < 100);
        for (int i = 0; i < 20; i++) Tab5Battery::note(c, 8240, 5);
        ck("the charger stops: full", c.pct == 100);
        Tab5Battery::note(s, 1200, 0);
        ck("the pack comes off", !s.any);
    }
    suite("Is it time yet, across the 49 days");
    ck("before, at and after", pending(1000, 2000) && due(2000, 2000) && due(2001, 2000));
    ck("set before the wrap, due after it", pending(0xFFFFFF00u, 0x100u) && due(0x100u, 0x100u) && due(0x200u, 0xFFFFFF00u));
    ck("never set is due, even near the wrap", due(5, 0) && due(0xFFFFFF00u, 0));
    ck("a month overdue is still due", due(3000000000u, 1000));
    return report();
}
