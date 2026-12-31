// SquachWatch-CYD — places and the trail.
//
// What this guards: a place begins with the first network heard and ends
// only when its fingerprint is gone for two checks and there is something new
// to fingerprint; a GPS fix 300 m away is a new place on its own; a device
// heard at every one of three stops over a quarter of an hour is FOLLOWING,
// one heard at two of five is not; the signal ring keeps the last minute;
// AirPods are not AirTags; the status byte reads out of the right slot.
#include "test_util.h"
#include "places.h"
#include "trail.h"
#include "signatures.h"
#include <cstring>

static void bssid(uint8_t* m, uint8_t n) { memset(m, 0, 6); m[0] = 0x02; m[5] = n; }
// Eight networks of a room, heard at once.
static void room(uint8_t base, uint32_t now) {
    for (uint8_t i = 0; i < 8; i++) { uint8_t m[6]; bssid(m, (uint8_t)(base + i)); Places::noteBssid(m, (int8_t)(-50 - i), "", now); }
}
static bool homeNet(const char* s) { return strcmp(s, "HomeNet") == 0; }

int main() {
    Places::begin();
    Places::setHomeCheck(homeNet);
    uint32_t now = 1000;

    suite("The first network starts the first place");
    room(0x10, now);
    ck("place 1", Places::current() == 1);
    ck("not home yet", !Places::isHome(1));
    { uint8_t m[6]; bssid(m, 0x10); Places::noteBssid(m, -40, "HomeNet", now); }
    ck("the saved network makes it home", Places::isHome(1));

    suite("The same room, checked for an hour, stays one place");
    for (int k = 0; k < 240; k++) { now += 15000; room(0x10, now); Places::tick(now); }
    ck("still place 1", Places::current() == 1);

    suite("A new set of networks is a new place, after two checks");
    int checks = 0;
    for (; checks < 6 && Places::current() == 1; checks++) { now += 15000; room(0x40, now); Places::tick(now); }
    ck("not on the first check", checks > 1);
    ck("place 2 within a minute", Places::current() == 2 && checks <= 4);
    ck("place 2 is not home", !Places::isHome(2));

    suite("A lift with nothing to hear does not end a place");
    now += 15000; Places::tick(now); now += 15000; Places::tick(now); now += 15000; Places::tick(now);
    ck("no networks: still place 2", Places::current() == 2);

    suite("GPS: 300 m away is a new place");
    Places::noteFix(400000000, -740000000, now);
    ck("first fix stays put", Places::current() == 2 && Places::hasPos(2));
    Places::noteFix(400010000, -740000000, now);          // ~111 m north
    ck("111 m: same place", Places::current() == 2);
    Places::noteFix(400040000, -740000000, now);          // ~444 m
    ck("444 m: place 3", Places::current() == 3 && Places::hasPos(3));
    const uint16_t d = Places::distanceM(2, 3);
    ck("about 444 m apart", d > 430 && d < 460);
    ck("no position, no distance", Places::distanceM(1, 2) == 0);

    suite("The trail: a tag heard at every stop is FOLLOWING");
    Places::reset(); Places::setHomeCheck(homeNet);
    Detection tag; memset(&tag, 0, sizeof tag);
    now = 60000;                                   // minute 1
    Places::forceNew(now, true);                   // home
    Trail::noteSighting(tag, -60, now);
    ck("one stop", tag.stops == 1 && tag.stopPlace[0] == 1);
    ck("not following on one stop", !Trail::following(tag));
    now += 8 * 60000; Places::forceNew(now);       // minute 9: place 2
    Trail::noteSighting(tag, -62, now);
    now += 9 * 60000; Places::forceNew(now);       // minute 18: place 3
    Trail::noteSighting(tag, -58, now);
    ck("three stops", tag.stops == 3);
    ck("span is 17 min", Trail::spanMin(tag) == 17);
    ck("at every stop", Trail::atEveryStop(tag));
    ck("FOLLOWING", Trail::following(tag));

    suite("A tag heard at two of five stops is not");
    Detection bystander; memset(&bystander, 0, sizeof bystander);
    Places::reset();
    now = 60000; Places::forceNew(now); Trail::noteSighting(bystander, -70, now);
    now += 5 * 60000; Places::forceNew(now);       // not heard here
    now += 5 * 60000; Places::forceNew(now);       // nor here
    now += 5 * 60000; Places::forceNew(now);       // nor here
    now += 5 * 60000; Places::forceNew(now); Trail::noteSighting(bystander, -66, now);
    ck("two stops", bystander.stops == 2);
    ck("five places passed", Places::countBetweenMin(1, 21) == 5);
    ck("not at every stop", !Trail::atEveryStop(bystander));
    ck("not following", !Trail::following(bystander));

    suite("Three stops too quickly is not following either");
    Detection quick; memset(&quick, 0, sizeof quick);
    Places::reset();
    now = 60000; Places::forceNew(now); Trail::noteSighting(quick, -60, now);
    now += 60000; Places::forceNew(now); Trail::noteSighting(quick, -60, now);
    now += 60000; Places::forceNew(now); Trail::noteSighting(quick, -60, now);
    ck("three stops in two minutes: no", quick.stops == 3 && !Trail::following(quick));

    suite("The signal ring keeps the last readings, four seconds apart");
    Detection r; memset(&r, 0, sizeof r);
    now = 100000;
    for (int i = 0; i < 20; i++) { Trail::noteSighting(r, (int8_t)(-80 + 2 * i), now); now += 4100; }
    ck("full", r.sparkCount == Detection::SPARK_N);
    ck("newest is the last reading", Trail::sparkAt(r, 0) == -42);
    ck("oldest is SPARK_N back", Trail::sparkAt(r, Detection::SPARK_N - 1) == -42 - 2 * (Detection::SPARK_N - 1));
    ck("getting closer", Trail::trend(r) == 1);
    Detection same; memset(&same, 0, sizeof same);
    Trail::noteSighting(same, -60, 200000); Trail::noteSighting(same, -59, 200500);
    ck("two readings in one second are one sample", same.sparkCount == 1);

    suite("Nobody moved: real signals off a board left on a desk");
    // Bluetooth from across the room, a neighbour's, and two boards right beside it.
    static const int8_t DESK[4][24] = {
        { -57, -60, -60, -60, -57, -60, -67, -60, -61, -60, -74, -57, -60, -61, -59, -59, -60, -57, -61, -58, -57, -61, -55, -60 },
        { -69, -72, -76, -76, -69, -70, -76, -71, -75, -69, -76, -77, -70, -72, -71, -76, -75, -69, -70, -74, -76, -71, -69, -73 },
        { -17, -23, -22, -22, -23, -22, -17, -14, -14, -14, -13, -14, -14, -22, -17, -17, -17, -13, -71, -22, -22, -22, -14, -13 },
        { -13, -13, -13, -13, -22, -22, -22, -23, -22, -20, -13, -14, -13, -14, -13, -13, -20, -64, -20, -20, -23, -22, -23, -23 } };
    int moved = 0;
    for (auto& s : DESK) {
        Detection d; memset(&d, 0, sizeof d); now = 500000;
        for (int8_t v : s) { Trail::noteSighting(d, v, now); now += 4096; moved += Trail::trend(d) != 0; }
    }
    ck("never says closer or further", moved == 0);
    Detection hop; memset(&hop, 0, sizeof hop); now = 0; moved = 0;
    for (int i = 0; i < 200; i++) { Trail::noteSighting(hop, (int8_t)(i % 3 == 0 ? -60 : i % 3 == 1 ? -66 : -74), now); now += 700; moved += Trail::trend(hop) != 0; }
    ck("three channels, one of them deaf: the strongest is kept", moved == 0 && Trail::sparkAt(hop, 1) == -60);

    suite("Somebody did: walking up, and walking off");
    Detection walk; memset(&walk, 0, sizeof walk); now = 900000; int at = -1;
    for (int i = 0; i < 12; i++) { Trail::noteSighting(walk, (int8_t)(i & 1 ? -78 : -81), now); now += 4096; }
    ck("standing", Trail::trend(walk) == 0);
    for (int i = 1; i <= 10; i++) { Trail::noteSighting(walk, (int8_t)(-80 + i * 5 / 2 + (i & 1)), now); now += 4096; if (at < 0 && Trail::trend(walk) == 1) at = i; }
    ck("closer, inside twenty seconds", at > 0 && at <= 5);
    for (int i = 1; i <= 8; i++) { Trail::noteSighting(walk, (int8_t)(-54 - i * 4), now); now += 4096; }
    ck("and off again", Trail::trend(walk) == -1);

    suite("The router talking to a camera is not the camera");
    Detection cam; memset(&cam, 0, sizeof cam); now = 2000000; moved = 0; bool own = true;
    for (int i = 0; i < 90; i++) {
        Trail::noteSighting(cam, i % 3 == 2 ? -70 : -45, now, i % 3 == 2); now += 1500;
        if (i > 2) { own = own && cam.rssi == -70; moved += Trail::trend(cam) != 0; }
    }
    ck("its own strength is the one kept", own);
    ck("and it never moved", moved == 0);
    for (int i = 0; i < 60; i++) { Trail::noteSighting(cam, -45, now, false); now += 1500; }
    ck("a minute of silence: the router's will do", cam.rssi == -45 && cam.borrowed);
    ck("but says nothing about moving", Trail::trend(cam) == 0);
    Trail::noteSighting(cam, -71, now);
    ck("it speaks: its own again, from the start", cam.rssi == -71 && !cam.borrowed && cam.sparkCount == 1 && Trail::trend(cam) == 0);
    Detection first; memset(&first, 0, sizeof first); Trail::noteSighting(first, -50, 77000, false);
    ck("only ever spoken to: still seen, with a strength", first.rssi == -50 && first.sparkCount == 1);

    suite("A fourth stop drops the oldest");
    Detection four; memset(&four, 0, sizeof four);
    Places::reset(); now = 60000;
    for (int i = 0; i < 4; i++) { Places::forceNew(now); Trail::noteSighting(four, -60, now); now += 6 * 60000; }
    ck("three kept", four.stops == 3);
    ck("they are places 2, 3, 4", four.stopPlace[0] == 2 && four.stopPlace[2] == 4);

    suite("Phones, Macs and AirPods are not AirTags");
    #define TAG(a) appleTag(a, sizeof a, &fr, &st)
    uint8_t fr = 0, st = 0;
    static const uint8_t AIRTAG[]  = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22 };
    ck("an AirTag away from its owner", TAG(AIRTAG) == AppleTag::AIRTAG && fr == 0x19 && st == 0x10);
    static const uint8_t LOWBATT[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0xD4, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22 };
    ck("...whatever its battery and the other bits say", TAG(LOWBATT) == AppleTag::AIRTAG);
    static const uint8_t NEARBY[] = { 0x02, 0x01, 0x1A, 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x10, 0x07 };
    ck("an AirTag beside its owner's phone", TAG(NEARBY) == AppleTag::AIRTAG && fr == 0x02 && st == 0x10);
    static const uint8_t OTHER[]  = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x20, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22 };
    ck("another brand's Find My tag, or a newer AirTag", TAG(OTHER) == AppleTag::FIND_MY && fr == 0x19);
    static const uint8_t OTHER_NEAR[] = { 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x24, 0x02 };
    ck("...beside its owner", TAG(OTHER_NEAR) == AppleTag::FIND_MY && fr == 0x02);

    // What iPhones, iPads and Macs send all day: 12 02 00 with a hint after it
    // (our own bench logs, and other people's captures of the same frame).
    static const uint8_t PHONE0[] = { 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x00, 0x00 };
    static const uint8_t PHONE1[] = { 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x00, 0x01 };
    static const uint8_t PHONE3[] = { 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x00, 0x03 };
    ck("an iPhone is not a tag", TAG(PHONE0) == AppleTag::NONE && TAG(PHONE1) == AppleTag::NONE && TAG(PHONE3) == AppleTag::NONE);
    ck("...and leaves no frame behind", fr == 0);
    static const uint8_t PHONE_OFF[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x00, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22 };
    ck("nor is one that is switched off or offline", TAG(PHONE_OFF) == AppleTag::NONE);
    static const uint8_t PODS_LOST[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x30, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22 };
    static const uint8_t PODS_NEAR[] = { 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x34, 0x01 };
    ck("nor AirPods, lost or with their owner", TAG(PODS_LOST) == AppleTag::NONE && TAG(PODS_NEAR) == AppleTag::NONE);
    static const uint8_t HEADPHONES[] = { 0x1A, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x64, 0x02, 0x07, 0x11, 0x06, 0x33, 0x60, 0x34 };
    ck("nor headphones that say Find My and then what they are", TAG(HEADPHONES) == AppleTag::NONE);
    static const uint8_t LOOSE[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x44, 0x11, 0x22, 0x0C, 0x0E, 0x00, 0x55 };
    ck("nor any Apple block that only has a tag's length (#167)", TAG(LOOSE) == AppleTag::NONE);
    static const uint8_t SHORT[] = { 0x05, 0xFF, 0x4C, 0x00, 0x12, 0x19 };
    ck("a frame cut off before it says what it is, is not one", TAG(SHORT) == AppleTag::NONE);
    static const uint8_t AIRPODS[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x01, 0x0E, 0x20, 0x2B, 0xB8, 0x8F, 0x00, 0x00, 0x00, 0x00 };
    ck("AirPods pairing are not", TAG(AIRPODS) == AppleTag::NONE);
    static const uint8_t PODS2[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x01, 0x0F, 0x20, 0x55, 0x00, 0x00 };
    ck("AirPods with the model where a tag's would be are still not", TAG(PODS2) == AppleTag::NONE);

    suite("An AirTag nobody has set up is still caught");
    // The bench capture (2026-11-20, and again 2026-12-29).
    static const uint8_t UNPAIRED[] = { 0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x05, 0x00, 0x55, 0x10, 0x00, 0x00, 0x01, 0x17, 0x17, 0xCC, 0x48 };
    ck("out of the box, or reset", TAG(UNPAIRED) == AppleTag::NOT_SET_UP && fr == 0x07 && st == 0x05);
    ck("...and the plain question says yes too", isAirTagPayload(UNPAIRED, sizeof UNPAIRED));

    return report();
}
