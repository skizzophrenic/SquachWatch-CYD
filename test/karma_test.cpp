// KARMA: one radio going by four names in two minutes, and nothing else.
#include "karma.h"
#include <cstdio>
#include <string>

static int bad = 0;
static void ck(const char* what, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad++; }
static void mac(uint8_t* m, uint32_t i) { m[0] = 0x02; m[1] = 0x13; m[2] = 0x37; m[3] = (uint8_t)(i >> 16); m[4] = (uint8_t)(i >> 8); m[5] = (uint8_t)i; }

int main() {
    uint8_t pine[6], home[6], m[6];
    mac(pine, 1); mac(home, 2);
    {
        Karma k;
        ck("three names are not enough", !k.note(pine, "A", 1000) && !k.note(pine, "B", 2000) && !k.note(pine, "C", 3000));
        ck("a name said again is not a new one", !k.note(pine, "A", 4000) && !k.note(pine, "B", 5000));
        ck("the fourth name trips it", k.note(pine, "D", 6000));
        ck("and every frame after it", k.note(pine, "A", 90000) && k.note(pine, "Z", 180000));
        ck("until it has been quiet for the whole window", !k.note(pine, "A", 301001));
    }
    {
        Karma k; bool any = false;
        for (uint32_t t = 0; t < 3600000; t += 1000) any |= k.note(home, "HomeNet", t);
        ck("a router with one name never trips it, in an hour", !any);
        any = false;
        for (uint32_t i = 0; i < 40; i++) { char n[12]; snprintf(n, sizeof n, "Net%u", (unsigned)i); any |= k.note(home, n, 4000000 + i * 60000); }
        ck("a name a minute is too slow", !any);
    }
    {
        // A mall: 200 routers with a name each, and the box among them.
        Karma k; bool wrong = false, got = false;
        const char* names[] = { "Airport", "Hotel", "Cafe", "Library" };
        for (uint32_t t = 0, n = 0; t < 80000; t += 100) {
            mac(m, 100 + (t / 100) % 200);
            wrong |= k.note(m, "Shop", t);
            if (t % 500 == 0 && t < 2000) got |= k.note(pine, names[n++ % 4], t + 1);
            if (t % 20000 == 0 && t) got |= k.note(pine, names[(t / 20000) % 4], t + 1);
        }
        ck("a crowd of one-name routers never trips it", !wrong);
        ck("and does not push out the box among them", got);
    }
    ck("small enough for a CYD", sizeof(Karma) <= 800);
    {
        Karma k; mac(m, 9);
        const uint32_t late = 0xFFFFFF00u;
        ck("the clock going round does not matter", !k.note(m, "A", late) && !k.note(m, "B", late + 0x80) && !k.note(m, "C", late + 0x100) && k.note(m, "D", late + 0x200));
    }
    printf("%d failed\n", bad);
    return bad ? 1 : 0;
}
