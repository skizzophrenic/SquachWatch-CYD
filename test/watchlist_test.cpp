// SquachWatch-CYD — the watch list.
//
// What this guards: watching something beside you does not alert; it alerts
// when it was really gone; the list survives a restart; a ninth is refused
// and says so; a tag that changes address is still the same tag; old news is
// dropped; and the two-week row of days moves along.
#include "test_util.h"
#include "watch_list.h"
#include "clock.h"
#include <cstring>

static uint32_t g_day = 20000;
namespace Clock {
bool     trusted()  { return true; }
uint32_t localDay() { return g_day; }
}
using namespace WatchList;

static void mk(uint8_t* m, uint8_t n) { memset(m, 0, 6); m[0] = 0xC2; m[5] = n; }

int main() {
    uint8_t keys[6], cam[6], other[6], at = 99;
    mk(keys, 1); mk(cam, 2); mk(other, 3);
    begin();
    uint32_t t = 100000;

    suite("Watching something that is right here");
    ck("goes on the list", add(keys, true, "AirTag", DetectionType::AIRTAG, t) == 0 && count() == 1);
    for (int k = 0; k < 200; k++) { t += 2000; heard(keys, true, -50, t); tick(t); }
    ck("400 seconds beside you: not a word", take(at, t) == Event::NONE);
    ck("the same address over WiFi is something else", find(keys, false) < 0);

    suite("Really gone, really back");
    t += 59000; heard(keys, true, -50, t);
    ck("59 seconds quiet is not gone", take(at, t) == Event::NONE);
    t += 61000; tick(t); heard(keys, true, -50, t);
    ck("61 seconds is: BACK, once", take(at, t) == Event::BACK && at == 0 && take(at, t) == Event::NONE);
    ck("and says how long it was gone", away(0) >= 60 && away(0) <= 62);
    t += 200000; tick(t);
    ck("LEFT is off until asked for", take(at, t) == Event::NONE);
    setWhen(0, WHEN_BACK | WHEN_LEFT);
    heard(keys, true, -60, t); take(at, t);
    t += 121000; tick(t);
    ck("asked for: LEFT after two minutes", take(at, t) == Event::LEFT);
    t += 60000; tick(t);
    ck("and said once", take(at, t) == Event::NONE);

    suite("The radio was busy");
    heard(keys, true, -60, t); take(at, t);
    t += 180000; paused(180000, t); tick(t); heard(keys, true, -60, t);
    ck("three minutes of SCAN is not three minutes gone", take(at, t) == Event::NONE);

    suite("Closer");
    setWhen(0, WHEN_CLOSER);
    for (int k = 0; k < 40; k++) { t += 2000; heard(keys, true, (int8_t)(-80 + (k & 1) * 6), t); }
    ck("six decibels of wobble is nothing", take(at, t) == Event::NONE);
    for (int k = 0; k < 40; k++) { t += 2000; heard(keys, true, -60, t); }
    ck("twenty closer says so once", take(at, t) == Event::CLOSER && take(at, t) == Event::NONE);

    for (int k = 0; k < 60; k++) { t += 2000; heard(keys, true, -80, t); }
    take(at, t); t += 700000;
    for (int k = 0; k < 40; k++) { t += 2000; heard(keys, true, -80, t); tick(t); }
    while (take(at, t) != Event::NONE) {}
    for (int k = 0; k < 90; k++) { t += 2000; heard(keys, true, k % 3 ? -45 : -80, t, k % 3 == 0); }
    ck("a loud router talking to it is not it coming closer", take(at, t) == Event::NONE);

    suite("Old news");
    setWhen(0, WHEN_BACK);
    t += 70000; heard(keys, true, -60, t);
    t += 130000;
    ck("nobody looked for two minutes: dropped", take(at, t) == Event::NONE);

    suite("Names, and a new address");
    WatchList::rename(0, "MY KEYS");
    ck("named", named(0) && !strcmp(name(0), "MY KEYS"));
    WatchList::rename(0, "a name far too long for the row");
    ck("cut to fit", strlen(name(0)) == LABEL_MAX);
    WatchList::rename(0, "MY KEYS");
    ck("follows the tag to its new address", follow(keys, other) && find(other, true) == 0 && find(keys, true) < 0);
    ck("and back again", follow(other, keys) && find(keys, true) == 0);
    ck("an address nobody watches goes nowhere", !follow(cam, other));

    suite("Eight, and no more");
    for (uint8_t k = 0; k < 7; k++) { uint8_t m[6]; mk(m, (uint8_t)(20 + k)); add(m, k & 1, "x", DetectionType::RING, t); }
    ck("eight", count() == 8);
    ck("a ninth is refused", add(cam, false, "cam", DetectionType::ALPR, t) == -1 && count() == 8);
    ck("one already there keeps its place", add(keys, true, "again", DetectionType::AIRTAG, t) == 0 && !strcmp(name(0), "MY KEYS"));
    removeAt(1);
    ck("room again", add(cam, false, "cam", DetectionType::ALPR, t) == 7);

    suite("Two weeks of days");
    ck("yesterday moves along one", daysAt(1, 100, 101) == 2);
    ck("the fourteenth day falls off", daysAt(0x2001, 100, 101) == 2);
    ck("a month away is an empty row", daysAt(0x3FFF, 100, 130) == 0);
    ck("a clock set back changes nothing", daysAt(5, 100, 99) == 5);
    heard(keys, true, -60, t); tick(t);
    ck("today is marked", (days(0) & 1) == 1);
    g_day += 3;
    ck("three days on, it is three back", (days(0) & 8) && !(days(0) & 1));
    uint32_t n = 0;
    ck("here now", seen(0, t + 1000, n) == Seen::HERE);
    ck("gone, in seconds", seen(0, t + 90000, n) == Seen::GONE_SECS && n == 90);

    suite("A wipe");
    clear();
    ck("empty", count() == 0 && find(keys, true) < 0);
    suite("Taken off, and put back");
    {
        WatchList::clear();
        const uint8_t a[6] = { 2, 2, 2, 2, 2, 1 }, b[6] = { 2, 2, 2, 2, 2, 2 };
        WatchList::add(a, true, "Tag", DetectionType::AIRTAG, 1000);
        WatchList::rename(0, "MY KEYS");
        WatchList::setWhen(0, WHEN_LEFT | WHEN_CLOSER);
        WatchList::removeAt(0);
        ck("gone", WatchList::count() == 0);
        ck("put back", WatchList::putBack() && WatchList::count() == 1);
        ck("with its name", !strcmp(WatchList::name(0), "MY KEYS") && WatchList::named(0));
        ck("and its alerts", WatchList::when(0) == (WHEN_LEFT | WHEN_CLOSER));
        ck("once", !WatchList::putBack());
        ck("not moved yet", !WatchList::moved(0));
        WatchList::follow(a, b);
        ck("moved", WatchList::moved(0));
    }
    suite("An address typed in");
    {
        uint8_t m[6];
        const uint8_t want[6] = { 0xA4, 0xC1, 0x38, 0x11, 0x22, 0x33 };
        ck("colons", parseMac("A4:C1:38:11:22:33", m) && !memcmp(m, want, 6));
        ck("small letters and dashes", parseMac("a4-c1-38-11-22-33", m) && !memcmp(m, want, 6));
        ck("nothing between", parseMac("A4C138112233", m) && !memcmp(m, want, 6));
        ck("too short", !parseMac("A4:C1:38:11:22", m));
        ck("too long", !parseMac("A4:C1:38:11:22:33:4", m));
        ck("not hex", !parseMac("A4:C1:38:11:22:3G", m));
        ck("all zeros, all Fs", !parseMac("000000000000", m) && !parseMac("FF:FF:FF:FF:FF:FF", m));
        ck("empty, null", !parseMac("", m) && !parseMac(nullptr, m));

        clear();
        uint32_t n = 0, T = t + 900000;
        while (take(at, T) != Event::NONE) {}
        ck("goes on", addTyped(want, "Device 22:33") == 0 && count() == 1);
        ck("not here, never heard", seen(0, T, n) == Seen::UNKNOWN && rssi(0) == 0);
        tick(T);
        ck("no news yet", take(at, T) == Event::NONE);
        ck("twice is once", addTyped(want, "Again") == 0 && count() == 1);
        ck("either radio finds it", find(want, true) == 0 && find(want, false) == 0);
        heard(want, false, -70, T + 1000);
        ck("the first time it is heard, it says so", take(at, T + 1000) == Event::BACK && at == 0 && first(0));
        ck("known for WiFi before anything is written down", !ble(0));
        tick(T + 1000);
        ck("and it was WiFi", !ble(0) && find(want, false) == 0 && find(want, true) < 0);
        tick(T + 200000);
        heard(want, false, -70, T + 200000);
        ck("the next time it is only back", take(at, T + 200000) == Event::BACK && !first(0));
        clear();
        ck("a Bluetooth one", addTyped(want, "Tag") == 0);
        heard(want, true, -70, T + 300000); tick(T + 300000);
        ck("is Bluetooth", ble(0) && find(want, false) < 0);
        clear();
        for (uint8_t k = 1; k <= MAX; k++) { uint8_t q[6]; mk(q, k); addTyped(q, "x"); }
        ck("eight, and a ninth is refused", count() == MAX && addTyped(want, "y") < 0);
        clear();
    }
    return report();
}
