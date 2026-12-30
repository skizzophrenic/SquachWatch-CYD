// SquachWatch-CYD -- the squad words: WATCH!, SEEN! and AT!
// in squad messages, and the coordinates they carry.
#include "test_util.h"
#include "squad_share.h"
#include "watch_list.h"
#include "theme.h"
#include <cstring>
#include <cstdio>

// What squad_share.cpp and watch_list.cpp reach for outside themselves.
namespace Theme {
uint16_t CYAN = 1, AMBER = 2, GREEN = 3;
void showToast(const char*, const char*, uint16_t, uint32_t) {}
}
namespace Clock { bool trusted() { return true; } uint32_t localDay() { return 1; } }

using namespace SquadShare;

int main() {
    suite("Squad words");
    int32_t v = 0;
    ck("a coordinate", parseCoord("-33.86543", v) && v == -338654300);
    ck("whole degrees", parseCoord("151", v) && v == 1510000000);
    ck("not a number", !parseCoord("N33.1", v));
    char b[16];
    formatCoord(-338654321, b, sizeof b);
    ck("five decimals back", !strcmp(b, "-33.86543"));
    formatCoord(-5000000, b, sizeof b);
    ck("a sign under one degree", !strcmp(b, "-0.50000"));

    const uint8_t m[6] = {0};
    char body[49];
    snprintf(body, sizeof body, "WATCH! 02AABBCCDDEE B AIRTAG");
    ck("WATCH! is ours", onText(m, "RIDGE", body, sizeof body, 1000));
    ck("...and reads in words", !strcmp(body, "SHARED A WATCH: AIRTAG"));
    WatchList::clear();
    tick(2000);
    ck("the share lands on the watch list", WatchList::count() == 1 && WatchList::ble(0) &&
       WatchList::mac(0)[1] == 0xAA && strstr(WatchList::name(0), "RIDGE"));

    snprintf(body, sizeof body, "AT! 40.71280 -74.00600");
    ck("AT! is ours", onText(m, "PINE", body, sizeof body, 3000));
    uint8_t n = 0; const Pin* p = pins(n);
    bool found = false;
    for (uint8_t i = 0; i < n; i++) if (p[i].used && !strcmp(p[i].who, "PINE") && p[i].lat7 == 407128000 && p[i].lon7 == -740060000) found = true;
    ck("...and pins the spot", found);

    snprintf(body, sizeof body, "SEEN! 02AABBCCDDEE 40.7 -74.0");
    ck("SEEN! is ours", onText(m, "OAK", body, sizeof body, 4000) && strstr(body, "SAW "));

    snprintf(body, sizeof body, "HELLO THERE");
    ck("anything else is left alone", !onText(m, "OAK", body, sizeof body, 5000) && !strcmp(body, "HELLO THERE"));
    snprintf(body, sizeof body, "WATCH! NOTHEX B X");
    ck("a malformed share is left alone", !onText(m, "OAK", body, sizeof body, 5000));
    return report();
}
