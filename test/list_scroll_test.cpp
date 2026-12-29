// DSQWatch — the list under LOG and SCAN: pages, drags and taps.
//
// What this guards: the page buttons are how somebody with a poor touch panel
// reads the log, so every row has to come up whole on some page, no page may
// skip one, and next then back has to land where it started. A drag from a panel
// that shakes must not shake the list, and the wild last reading as a finger
// comes away must not throw it.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "test_util.h"
#include "list_scroll.h"
#include <initializer_list>

static ListScroll list(uint16_t rows, int rh, int hh, int body, const uint16_t* at = nullptr, uint8_t secs = 0) {
    ListScroll l; l.rows = rows; l.rh = rh; l.hh = hh; l.body = body; l.secs = secs;
    for (uint8_t i = 0; i < secs; i++) l.at[i] = at[i];
    return l;
}
// Every row is whole on some page, turning from the top; and the count is right.
static bool everyRow(ListScroll l) {
    bool seen[2100] = { false }; int now, n, turns = 1;
    l.top = 0; l.pages(now, n);
    if (now != 1) return false;
    for (;;) {
        for (uint16_t i = 0; i < l.rows; i++) if (l.rowY(i) >= l.top && l.rowY(i) + l.rh <= l.top + l.body) seen[i] = true;
        int k, m; l.pages(k, m);
        if (k != turns || m != n) { printf("    turn %d says %d/%d of %d\n", turns, k, m, n); return false; }
        l.page(1);
        if (l.top == 0) break;
        if (++turns > 5000) return false;
    }
    for (uint16_t i = 0; i < l.rows; i++) if (!seen[i]) { printf("    row %u never whole\n", i); return false; }
    return turns == n;
}

int main() {
    const uint16_t AT[4] = { 0, 3, 4, 40 };
    suite("Where rows are");
    {
        ListScroll l = list(60, 35, 14, 160, AT, 4);
        bool ok = true;
        for (uint16_t i = 0; i < 60; i++) { l.top = 0; const int32_t y = l.rowY(i); ok &= l.firstAt(y) == i && l.firstAt(y + 34) == i; }
        ck("firstAt undoes rowY", ok);
        ck("the last row ends the list", l.rowY(59) + 35 == l.whole());
        l.top = 0;
        ck("a heading is not a row", l.rowAt(5) == -1 && l.rowAt(14) == 0);
        ck("nor is off the window", l.rowAt(160) == -1 && l.rowAt(-1) == -1);
        l.top = l.rowY(4) - 14;
        ck("a later heading neither", l.rowAt(3) == -1 && l.rowAt(14) == 4);
        ListScroll e = list(0, 35, 14, 160);
        ck("an empty list has no rows to tap", e.rowAt(20) == -1);
    }
    suite("Pages");
    {
        bool ok = true;
        for (int body : { 92, 159, 160, 235, 393, 700 })
            for (uint16_t rows : { 1, 4, 5, 6, 11, 41, 60, 2016 })
                for (int rh : { 21, 26, 35, 48, 60 }) {
                    ok &= everyRow(list(rows, rh, 0, body));
                    uint8_t s = 0; while (s < 4 && AT[s] < rows) s++;
                    ok &= everyRow(list(rows, rh, 14, body, AT, s));
                }
        ck("every row comes up whole, whatever the screen", ok);
        ListScroll l = list(60, 35, 14, 160, AT, 4);
        l.page(1); const int32_t two = l.top; l.page(1); l.page(-1);
        ck("on, on and back is page two", l.top == two);
        l.page(-1); ck("back again is the top", l.top == 0);
        l.page(-1); ck("back from the top is the end", l.top == l.most());
        l.page(1);  ck("on from the end is the top", l.top == 0);
        ListScroll s = list(3, 35, 14, 160, AT, 1); int now, n; s.pages(now, n);
        ck("a list that fits is one page", now == 1 && n == 1);
        s.page(1); ck("...and its button does nothing", s.top == 0);
        ListScroll t = list(9, 200, 0, 160);
        for (int i = 0; i < 40; i++) t.page(1);
        ck("rows taller than the window do not hang it", t.top >= 0 && t.top <= t.most());
    }
    suite("Keys, a row at a time");
    {
        ListScroll l = list(60, 35, 14, 160, AT, 4); bool ok = true; int32_t last = -1; int n = 0;
        while (l.top < l.most() && n++ < 200) { ok &= l.top > last; last = l.top; l.step(1); }
        ck("down always gets on, and gets there", ok && l.top == l.most());
        n = 0; ok = true; last = l.top + 1;
        while (l.top > 0 && n++ < 200) { ok &= l.top < last; last = l.top; l.step(-1); }
        ck("up too, to the very top", ok && l.top == 0);
        l.step(10000); ck("a jump to the end", l.top == l.most());
        l.step(-10000); ck("and to the start", l.top == 0);
    }
    suite("A finger");
    {
        ListScroll l = list(60, 35, 0, 160); ListTouch f; uint32_t t = 1000;
        auto put = [&](int y) { t += 33; return f.feed(l, true, 100, y, true, false, false, t); };
        auto down = [&](int y) { t += 33; return f.feed(l, true, 100, y, true, true, false, t); };
        auto lift = [&]() { t += 33; return f.feed(l, true, 0, 0, false, false, true, t); };
        l.top = 400; down(100); for (int i = 0; i < 10; i++) put(100 + (i & 1 ? 2 : -1));
        ck("a still finger that shakes moves nothing", l.top == 400);
        ck("...and is a tap", lift() == ListTouch::TAP);
        down(100); bool hold = false; for (int i = 0; i < 20; i++) hold |= put(101) == ListTouch::HOLD;
        ck("held, it says so once", hold); ck("...and lifting it adds nothing", lift() == ListTouch::NONE);
        l.top = 400; down(150); for (int y = 150; y >= 90; y -= 6) put(y);
        ck("a drag up moves on, about as far", l.top > 445 && l.top <= 460);
        for (int i = 0; i < 6; i++) put(90);
        ck("...is not a tap", lift() == ListTouch::NONE);
        const int32_t was = l.top; for (int i = 0; i < 20; i++) { t += 33; l.tick(t); }
        ck("stopped before letting go, it stays", l.top == was);
        l.top = 400; down(150); for (int y = 150; y >= 60; y -= 15) put(y); put(200); lift();
        const int32_t let = l.top; for (int i = 0; i < 60; i++) { t += 33; l.tick(t); }
        ck("a flick runs on the way it went, whatever the last reading said", l.top > let + 60);
        ck("...and comes to rest", !l.moving());
        l.top = 400; down(150); for (int y = 150; y >= 60; y -= 15) put(y); lift(); t += 33; l.tick(t);
        t += 300; down(100); const int32_t stopped = l.top; put(100);
        ck("a touch stops it", lift() == ListTouch::NONE && l.top == stopped && !l.moving());
        l.top = 400; down(150); for (int y = 150; y >= 100; y -= 10) put(y); lift(); down(98); const ListTouch::Ev e = lift();
        ck("a finger lost for a frame mid-drag does not open a row", e == ListTouch::NONE);
        l.top = 0; down(50); for (int y = 50; y < 150; y += 10) put(y);
        ck("never past the top", l.top == 0);
        lift(); l.top = l.most(); down(150); for (int y = 150; y > 20; y -= 10) put(y);
        ck("nor past the end", l.top == l.most());
        lift(); for (int i = 0; i < 9; i++) { t += 33; l.tick(t); }
        t += 500; l.top = 0; down(100); for (int i = 0; i < 16; i++) put(100); int again = 0; for (int i = 0; i < 31; i++) again += put(100) == ListTouch::AGAIN;
        ck("a page button held turns about four a second", again >= 3 && again <= 4); lift();
    }
    return report();
}
