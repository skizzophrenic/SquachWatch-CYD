// DSQWatch — the WHAT TO DO steps on an alert card (what_to_do.h) keep
// up with the devices the board knows: a kind added without its words has to
// fail here instead of quietly borrowing somebody else's.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "test_util.h"
#include "device_info.h"
#include "../src/what_to_do.h"
#include <stdio.h>
#include <string.h>

// One named check for a whole group: it fails if any of them did.
static const char* s_what = nullptr; static bool s_ok = true;
static void flush() { if (s_what) ck(s_what, s_ok); s_what = nullptr; s_ok = true; }
#define TEST(w) (flush(), s_what = (w))
#define CHECK(c) do { if (!(c)) { s_ok = false; printf("    line %d: %s\n", __LINE__, #c); } } while (0)

static bool plain(const char* s) { for (; *s; s++) if (*s < 32 || *s > 126 || (*s >= 'a' && *s <= 'z')) return false; return true; }

int main() {
    TEST("every kind of device has its own card, and UNKNOWN's is last");
    for (uint8_t t = 0; t < (uint8_t)DetectionType::COUNT; t++) {
        if (t == 18) continue;      // a kind this build no longer has
        const Todo::Card& c = Todo::card((DetectionType)t, "NO SUCH DEVICE");
        CHECK(c.type == (DetectionType)t); CHECK(!c.dev);
    }
    CHECK(Todo::CARDS[Todo::CARDS_N - 1].type == DetectionType::UNKNOWN);

    TEST("a card made for some devices names real ones, of its own kind");
    for (const Todo::Card& c : Todo::CARDS) {
        if (!c.dev) continue;
        char b[256]; snprintf(b, sizeof b, "%s", c.dev);
        for (char* p = strtok(b, "|"); p; p = strtok(nullptr, "|")) {
            bool ok = false;
            for (uint8_t i = 0; i < DeviceInfo::kDeviceCount; i++) if (DeviceInfo::kDevices[i].type == c.type && !strcmp(DeviceInfo::kDevices[i].title, p)) ok = true;
            if (!ok) printf("    %s is not one of those\n", p);
            CHECK(ok); CHECK(&Todo::card(c.type, p) == &c);
        }
    }

    TEST("the words fit the room they have, in letters the card can draw");
    for (const Todo::Card& c : Todo::CARDS) for (const char* s : c.step) { CHECK(strlen(s) <= 50); CHECK(plain(s)); }
    flush();
    return report();
}
