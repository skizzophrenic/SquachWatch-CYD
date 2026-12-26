// SquachWatch-CYD — the newsroom's WHAT TO DO and what Kittens says about each
// device (ui_signal_todo.h) keep up with the devices the board knows.
//
// Every breaking story used to end on one of five sets of steps that fitted
// anything, which is to say nothing. They are per device now, so a device
// added without its words has to fail here instead of quietly borrowing
// somebody else's.
#include "test_util.h"
#include "device_info.h"
#include "../src/ui_signal_todo.h"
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
        const Todo::Card& c = Todo::card((DetectionType)t, "NO SUCH DEVICE");
        CHECK(c.type == (DetectionType)t); CHECK(!c.dev);
    }
    CHECK(Todo::CARDS[Todo::CARDS_N - 1].type == DetectionType::UNKNOWN);

    TEST("every device the board can name has its own line from Kittens");
    for (uint8_t i = 0; i < DeviceInfo::kDeviceCount; i++) {
        const char* n = DeviceInfo::kDevices[i].title;
        if (!Todo::kittensOn(n)) printf("    Kittens has nothing on %s\n", n);
        CHECK(Todo::kittensOn(n) != nullptr);
    }
    TEST("and none for a device the board has never heard of");
    for (const Todo::KitDev& k : Todo::KIT_DEV) {
        bool known = false;
        for (uint8_t i = 0; i < DeviceInfo::kDeviceCount; i++) if (!strcmp(DeviceInfo::kDevices[i].title, k.dev)) known = true;
        if (!known) printf("    no such device: %s\n", k.dev);
        CHECK(known);
    }

    TEST("no two devices get the same line");
    const char* all[256]; int n = 0;
    for (const Todo::KitDev& k : Todo::KIT_DEV) all[n++] = k.line;
    for (const auto& k : Todo::KIT_KIND) for (const char* s : k) all[n++] = s;
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) CHECK(strcmp(all[i], all[j]) != 0);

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

    TEST("the words fit the room they have, in letters the show can draw");
    for (const Todo::Card& c : Todo::CARDS) { for (const char* s : c.step) { CHECK(strlen(s) <= 50); CHECK(plain(s)); } CHECK(strlen(c.fact) <= 58); CHECK(plain(c.fact)); }
    for (int i = 0; i < n; i++) { CHECK(strlen(all[i]) <= 66); CHECK(plain(all[i])); }
    for (const Todo::Talk& t : Todo::TALK) {
        CHECK(strlen(t.strap) <= 30); CHECK(plain(t.strap)); CHECK(strlen(t.field) <= 72);
        for (int i = 0; i < 2; i++) { CHECK(strlen(t.in[i]) <= 60); CHECK(strlen(t.out[i]) <= 60); CHECK(plain(t.in[i])); CHECK(plain(t.out[i])); }
    }

    TEST("Kittens says the device's own line first, then goes through the kind's");
    CHECK(!strcmp(Todo::kittens(DetectionType::HACKER, "FLIPPER ZERO", 0), Todo::kittensOn("FLIPPER ZERO")));
    for (uint32_t i = 0; i < 8; i++) CHECK(strcmp(Todo::kittens(DetectionType::HACKER, "FLIPPER ZERO", i), Todo::kittens(DetectionType::HACKER, "FLIPPER ZERO", i + 1)) != 0);
    flush();
    return report();
}
