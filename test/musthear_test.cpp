// DSQWatch — the catches that must never be missed (must_hear.h).
//
// What this guards: police gear heard at a bad moment -- an AirTag a
// millisecond later, a menu open, the board still booting, a full log, a busy
// Wi-Fi channel -- used to be logged at best and announced never. Each rule
// here is one of those moments.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "test_util.h"
#include "detection.h"
#include <Arduino.h>
#include <cstring>
// The watch list asks the day; these tests have no clock.
namespace Clock { bool trusted() { return false; } uint32_t localDay() { return 0; } }


static DetectionEngine eng;

static Detection make(DetectionType t, uint8_t id, Confidence c = Confidence::HIGH_CONF) {
    Detection d{};
    d.mac[0] = 0x02; d.mac[4] = (uint8_t)t; d.mac[5] = id;
    d.type = t; d.conf = c; d.active = true; d.rssi = -60;
    d.firstSeen = d.lastSeen = millis();
    return d;
}
static bool isRow(const Detection* d, DetectionType t, uint8_t id) { return d && d->type == t && d->mac[5] == id; }
static bool inLog(DetectionType t, uint8_t id) {
    for (uint8_t i = 0; i < eng.logCount(); i++) if (isRow(eng.logAt(i), t, id)) return true;
    return false;
}

int main() {
    auto is = [](DetectionType t, Confidence c) { return MustHear::rank(t, c) != 0; };
    suite("Who is on the list");
    ck("Axon, any grade", is(DetectionType::AXON, Confidence::LOW_CONF));
    ck("ShotSpotter and Raven", is(DetectionType::RAVEN, Confidence::MED_CONF));
    ck("plate readers", is(DetectionType::ALPR, Confidence::MED_CONF));
    ck("the owner's own patterns", is(DetectionType::MINE, Confidence::HIGH_CONF));
    ck("Flock's own hardware", is(DetectionType::FLOCK, Confidence::MED_CONF));
    ck("not a module maker's prefix filed under Flock", !is(DetectionType::FLOCK, Confidence::LOW_CONF));
    ck("smart glasses, any grade", is(DetectionType::META, Confidence::LOW_CONF));
    ck("a Flipper", is(DetectionType::HACKER, Confidence::MED_CONF));
    ck("not an address anybody can type in", !is(DetectionType::HACKER, Confidence::LOW_CONF));
    ck("police gear goes ahead of both", MustHear::rank(DetectionType::AXON, Confidence::LOW_CONF) > MustHear::rank(DetectionType::HACKER, Confidence::HIGH_CONF) &&
                                         MustHear::rank(DetectionType::AXON, Confidence::LOW_CONF) > MustHear::rank(DetectionType::META, Confidence::HIGH_CONF));
    ck("not an AirTag, however sure", !is(DetectionType::AIRTAG, Confidence::HIGH_CONF));

    suite("What counts as police gear");
    ck("a body camera", MustHear::police(DetectionType::AXON, Confidence::HIGH_CONF) && MustHear::police(DetectionType::AXON, Confidence::MED_CONF));
    ck("not a prefix that is only a guess", !MustHear::police(DetectionType::AXON, Confidence::LOW_CONF));
    for (uint8_t i = 0; i < (uint8_t)DetectionType::COUNT; i++) if ((DetectionType)i != DetectionType::AXON)
        ck(detectionTypeName((DetectionType)i), !MustHear::police((DetectionType)i, Confidence::HIGH_CONF));

    suite("An AirTag right behind it does not hide it");
    eng.clearLog();
    eng.postBle(make(DetectionType::AXON, 1));
    eng.postBle(make(DetectionType::AIRTAG, 2));
    ck("the newest catch is the AirTag", isRow(eng.latest(), DetectionType::AIRTAG, 2));
    ck("the body camera is still owed its card", isRow(eng.owedAlert(), DetectionType::AXON, 1));
    ck("as a device never seen before", eng.owedAlert()->owed == MustHear::FRESH);

    suite("It stays owed until it is shown, however long that takes");
    delay(600000);
    ck("ten minutes in a menu later", isRow(eng.owedAlert(), DetectionType::AXON, 1));
    eng.owedSet(eng.owedAlert()->mac, DetectionType::AXON, MustHear::PAID);
    ck("shown: nothing is owed", eng.owedAlert() == nullptr);

    suite("Two of them: the oldest first, and both");
    eng.clearLog();
    eng.postBle(make(DetectionType::AXON, 1));
    eng.postBle(make(DetectionType::ALPR, 2));
    ck("first the first", isRow(eng.owedAlert(), DetectionType::AXON, 1));
    eng.owedSet(eng.owedAlert()->mac, DetectionType::AXON, MustHear::PAID);
    ck("then the second", isRow(eng.owedAlert(), DetectionType::ALPR, 2));

    suite("Flippers first, a body camera after: the camera's card is next");
    eng.clearLog();
    for (int i = 0; i < 6; i++) eng.postBle(make(DetectionType::HACKER, (uint8_t)i));
    eng.postBle(make(DetectionType::AXON, 9));
    ck("the camera", isRow(eng.owedAlert(), DetectionType::AXON, 9));
    eng.owedSet(eng.owedAlert()->mac, DetectionType::AXON, MustHear::PAID);
    ck("then the first Flipper", isRow(eng.owedAlert(), DetectionType::HACKER, 0));

    suite("A tag that comes along with you");
    {
        eng.clearLog();
        eng.postBle(make(DetectionType::AIRTAG, 1));
        Detection& row = *const_cast<Detection*>(eng.logAt(0));
        row.stops = 1; MustHear::noteAlong(row);
        ck("one place: an ordinary tag", eng.owedAlert() == nullptr);
        row.stops = 2; row.owner = OWNER_WITH; MustHear::noteAlong(row);
        ck("two places with its owner: still ordinary", eng.owedAlert() == nullptr);
        row.owner = OWNER_AWAY; MustHear::noteAlong(row);
        ck("two places without: owed, as serious as it gets", isRow(eng.owedAlert(), DetectionType::AIRTAG, 1) && MustHear::rank(row) == 2);
        ck("and past the flood rule", MustHear::skipsFlood(row));
        eng.owedSet(row.mac, row.type, MustHear::PAID);
        row.stops = 3; MustHear::noteAlong(row);
        ck("told once, not at every stop", eng.owedAlert() == nullptr);
    }
    ck("a flood of fake Flippers or glasses is still a flood", !MustHear::skipsFlood(make(DetectionType::HACKER, 1)) && !MustHear::skipsFlood(make(DetectionType::META, 1)));

    suite("Ordinary catches owe nothing");
    eng.clearLog();
    eng.postBle(make(DetectionType::AIRTAG, 1));
    eng.postBle(make(DetectionType::FLOCK, 2, Confidence::LOW_CONF));
    ck("no debt", eng.owedAlert() == nullptr);

    suite("A crowd does not push it out of the log");
    eng.clearLog();
    eng.postBle(make(DetectionType::AXON, 1));
    for (int i = 0; i < 200; i++) eng.postBle(make(DetectionType::AIRTAG, (uint8_t)i));
    ck("two hundred AirTags later it is still there", inLog(DetectionType::AXON, 1));
    ck("and still owed", isRow(eng.owedAlert(), DetectionType::AXON, 1));
    ck("the newest row is the newest catch", isRow(eng.logAt(0), DetectionType::AIRTAG, 199) && eng.latest() == eng.logAt(0));
    {
        bool order = true, once = true;
        int seen = 0;
        for (uint8_t i = 0; i + 1 < eng.logCount(); i++) {
            const Detection* a = eng.logAt(i); const Detection* b = eng.logAt(i + 1);
            if (a->type == DetectionType::AIRTAG && b->type == DetectionType::AIRTAG && a->mac[5] != (uint8_t)(b->mac[5] + 1)) order = false;
        }
        for (uint8_t i = 0; i < eng.logCount(); i++) if (eng.logAt(i)->type == DetectionType::AXON) seen++;
        once = seen == 1;
        ck("the rest are in order, none twice", order && once);
    }
    {
        Detection* d = const_cast<Detection*>(eng.owedAlert());
        d->owed = MustHear::PAID; d->active = false;
        for (int i = 0; i < 70; i++) eng.postBle(make(DetectionType::AIRTAG, (uint8_t)i));
        ck("shown and gone, it ages out like anything else", !inLog(DetectionType::AXON, 1));
    }

    suite("A log full of them still takes new ones");
    eng.clearLog();
    for (int i = 0; i < 100; i++) eng.postBle(make(DetectionType::AXON, (uint8_t)i));
    ck("the newest is in", isRow(eng.logAt(0), DetectionType::AXON, 99));
    ck("the oldest is not", !inLog(DetectionType::AXON, 0));

    suite("A log full of Flippers gives one up for the camera");
    eng.clearLog();
    eng.postBle(make(DetectionType::AXON, 1));
    for (int i = 0; i < 200; i++) eng.postBle(make(DetectionType::HACKER, (uint8_t)i));
    ck("the camera is still there", inLog(DetectionType::AXON, 1) && isRow(eng.logAt(0), DetectionType::HACKER, 199));

    suite("The line behind a card");
    {
        const uint8_t plain[4] = { 0, 0, 0, 0 };
        const uint8_t mixed[4] = { 2, 1, 1, 0 };
        const uint8_t geeks[4] = { 1, 1, 1, 1 };
        const uint8_t full[4]  = { 2, 2, 2, 2 };
        ck("an ordinary one goes to the back", MustHear::linePlace(plain, 2, 4, 0) == 2);
        ck("and is turned away from a full line", MustHear::linePlace(plain, 4, 4, 0) == -1);
        ck("a serious one goes to the front", MustHear::linePlace(plain, 4, 4, 2) == 0);
        ck("behind the serious one already there, ahead of the Flippers", MustHear::linePlace(mixed, 4, 4, 2) == 1);
        ck("a Flipper goes behind the other Flippers", MustHear::linePlace(mixed, 4, 4, 1) == 3);
        ck("a line of Flippers makes room for a camera", MustHear::linePlace(geeks, 4, 4, 2) == 0);
        ck("four of its own kind: it waits, still owed", MustHear::linePlace(full, 4, 4, 2) == -1);
    }

    suite("Squachy brings a device's first card, and not the ones after");
    eng.clearLog();
    {
        const Detection tag = make(DetectionType::AIRTAG, 1), other = make(DetectionType::AIRTAG, 2);
        eng.postBle(tag); eng.postBle(other);
        ck("the first card", eng.firstCard(tag.mac, tag.type, false));
        ck("not the second", !eng.firstCard(tag.mac, tag.type, false));
        ck("another tag has its own", eng.firstCard(other.mac, other.type, false));
        ck("again when it turns out to have come along", eng.firstCard(tag.mac, tag.type, true));
        ck("once", !eng.firstCard(tag.mac, tag.type, true) && !eng.firstCard(tag.mac, tag.type, false));
        ck("nothing for a device not on the log", !eng.firstCard(make(DetectionType::AIRTAG, 3).mac, tag.type, false));
        eng.surerSaid(tag.mac, tag.type);
        ck("NOW SURE being said does not make it new", !eng.firstCard(tag.mac, tag.type, false));
    }

    suite("The Wi-Fi queue keeps places for what a signature knows");
    ck("empty: anything", MustHear::queueTakes(0, 8, false));
    ck("five in: no more ordinary traffic", !MustHear::queueTakes(5, 8, false));
    ck("five and six in: a camera still fits", MustHear::queueTakes(5, 8, true) && MustHear::queueTakes(6, 8, true));
    ck("seven is full for everyone", !MustHear::queueTakes(7, 8, true));

    return report();
}
