// The on-screen keyboard's arithmetic: where the keys are, which one a finger
// meant, what word is on its way, and the touch filter.
//
// Two of these cases are regressions with names. The first mockup drew
// backspace on top of M. Its successor drew them apart and then gave wide
// keys a head start in the hit test that reached back into M anyway -- a key
// you could see you were pressing, resolving to the one beside it. Both are
// pinned below on every size of screen, and the second is checked the only way
// that proves it: every pixel inside every key.
//
// The last ones type. They miss the way a real finger was measured to on a
// 2.8" board (2026-09-10, 34 letters: 9.1 pixels off across, 6.6 down, leaning
// 3 left and 3 low), and hold the keyboard to how many letters still come out
// right. A change that makes typing worse fails here.
#include "qwerty.h"
#include "test_util.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <random>
#include <string>

using namespace Qwerty;

struct Screen { int w, h, top; };
static const Screen SCREENS[] = {
    {320, 240, 56}, {240, 320, 120}, {240, 240, 56}, {480, 320, 78}, {320, 480, 200}, {800, 480, 90}, {480, 800, 300}, {1280, 720, 100}, {720, 1280, 500},
};

static int find(const Key* k, uint8_t n, char ch) {
    for (uint8_t i = 0; i < n; i++) if (k[i].ch == ch) return i;
    return -1;
}
static bool overlap(const Key& a, const Key& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

struct Board { Kind kind; bool shift, sym; const char* name; uint8_t keys; const char* has; };
static const Board BOARDS[] = {
    { Kind::NAME,    false, false, "name",     30, "ABCDEFGHIJKLMNOPQRSTUVWXYZ \b\x19\n" },
    { Kind::MESSAGE, false, false, "message",  45, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,.?!-' \b\n" },
    { Kind::TEXT,    false, false, "password", 43, "abcdefghijklmnopqrstuvwxyz0123456789,. \x01\x02\b\n" },
    { Kind::TEXT,    true,  false, "capitals", 43, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,. \x01\x02\b\n" },
    { Kind::TEXT,    false, true,  "marks",    43, "!@#$%^&*()-_=+[]{}\\|;:'\"<>/~`?., \x02\b\n" },
};

// --- typing -----------------------------------------------------------------
static const char* const SAID[] = {
    "WHERE ARE YOU AT RIGHT NOW", "FOUND A CAMERA BY THE BANK", "MEET ME AT THE FOOD TRUCK", "HOW MANY DID YOU FIND TODAY",
    "MINE JUST RESTARTED AGAIN", "I SEE YOU ON THE MAP", "TWO MORE BEHIND THE SCHOOL", "YOUR SQUACHY LOOKS GREAT",
    "BATTERY IS ALMOST DEAD", "GOING HOME SEE YOU LATER", "DID YOU HEAR THAT NOISE", "LOOK UP THERE IS A DRONE",
    "WHAT VERSION ARE YOU RUNNING", "GRAB ME A COFFEE PLEASE", "PARKING LOT IS FULL OF THEM", "DAD SAYS DINNER IS READY",
    "THIS LINE IS SO LONG", "TURN LEFT AT THE LIGHT", "WAIT FOR ME OUTSIDE", "HA THAT WAS HILARIOUS",
    "MY LEGS HURT LETS SIT DOWN", "WHICH HALL IS THE TALK IN", "BRING THE OTHER CABLE", "SOMEONE IS FOLLOWING US",
    "OK ON MY WAY", "DONT FORGET THE CHARGER", "THE WIZARD HAT IS AWESOME", "NOTHING HERE LETS MOVE ON",
    "CALL MOM WHEN YOU CAN", "HAPPY NEW YEAR EVERYBODY",
};
static bool letter(char c) { return c >= 'A' && c <= 'Z'; }

struct Typed { double letters, words, taps; };
// `help` 0: the nearest key and nothing else. 1: Aim. 2: and Words. 3: and the
// guesses, taken as soon as the right one is up.
static Typed type(const Screen& s, Kind kind, int help, double sx = 9.1, double sy = 6.6) {
    std::mt19937 rng(7);
    std::normal_distribution<double> nx(0, sx), ny(0, sy);
    Key k[KEY_N];
    const uint8_t n = layout(kind, s.w, s.top, s.h - 2, k);
    Aim aim;
    long hit = 0, bad = 0, words = 0, wrong = 0, taps = 0, chars = 0;
    for (int rep = 0; rep < 20; rep++)
        for (const char* line : SAID) {
            chars += (long)strlen(line);
            for (const char* p = line; *p; p += strcspn(p, " "), p += *p == ' ') {
                const std::string want(p, strcspn(p, " "));
                Words w;
                std::string got;
                bool done = false;
                w.think(k, n, "");
                for (char c : want) {
                    const Key& key = k[find(k, n, c)];
                    int x = (int)std::lround(key.x + key.w / 2 - 3.5 + nx(rng)), y = (int)std::lround(key.y + key.h / 2 + 2.7 + ny(rng));
                    const int rx = x, ry = y;
                    if (help > 0) aim.fix(x, y);
                    const int at = help > 1 ? meant(k, n, x, y, 14, w) : keyAt(k, n, x, y, 14);
                    const char g = at < 0 ? 0 : k[at].ch;
                    hit++; taps++;
                    if (g != c) bad++;
                    if (letter(g)) aim.learn(k[at], rx, ry);
                    got += letter(g) ? g : c;           // anything else you would see, and take back
                    if (w.len < Words::LEN) { w.at[w.len][0] = (int16_t)x; w.at[w.len][1] = (int16_t)y; w.len++; }
                    w.think(k, n, got.c_str());
                    for (uint8_t i = 0; help > 2 && i < w.guesses; i++) {
                        std::string q; for (const char* r = w.guess[i]; *r; r++) if (*r != '\'') q += *r;
                        if (q == want) { taps++; done = true; got = want; break; }
                    }
                    if (done) break;
                }
                words++;
                if (!done) taps++;                      // the space
                if (got != want) wrong++;
            }
        }
    return { 100.0 * bad / hit, 100.0 * wrong / words, (double)taps / chars };
}

int main() {
    Key k[KEY_N];
    char msg[96];

    for (const Board& b : BOARDS)
    for (const Screen& s : SCREENS) {
        const uint8_t n = layout(b.kind, s.w, s.top, s.h - 2, k, b.shift, b.sym);
        const int bi = find(k, n, BKSP), mi = bi - 1;

        snprintf(msg, sizeof msg, "The board is complete (%dx%d, %s)", s.w, s.h, b.name); suite(msg);
        {
            ck("as many keys as it should have", n == b.keys && n <= KEY_N);
            bool all = true;
            for (const char* c = b.has; *c; c++) if (find(k, n, *c) < 0) all = false;
            ck("every one of them on it", all);
            bool inside = true, sane = true, clean = true;
            for (uint8_t i = 0; i < n; i++) {
                if (k[i].x < 0 || k[i].x + k[i].w > s.w || k[i].y < s.top || k[i].y + k[i].h > s.h) inside = false;
                if (k[i].w < 18 || k[i].h < 18) sane = false;
                for (uint8_t j = i + 1; j < n; j++) if (overlap(k[i], k[j])) clean = false;
            }
            ck("inside the screen and inside the band", inside);
            ck("no key under 18px in either direction", sane);
            ck("every pair of keys is disjoint", clean);
        }

        snprintf(msg, sizeof msg, "What you see is what you press (%dx%d, %s)", s.w, s.h, b.name); suite(msg);
        {
            long wrong = 0, dead = 0;
            for (uint8_t i = 0; i < n; i++)
                for (int y = k[i].y; k[i].ch != NONE && y < k[i].y + k[i].h; y += s.w > 400 ? 3 : 1)
                    for (int x = k[i].x; x < k[i].x + k[i].w; x += s.w > 400 ? 3 : 1)
                        if (keyAt(k, n, x, y, 8) != i) wrong++;
            ck("every pixel inside a key resolves to that key", wrong == 0);
            ck("backspace is clear of the key before it", mi >= 0 && k[mi].y == k[bi].y && k[bi].x - (k[mi].x + k[mi].w) >= 4);
            const Key& m = k[mi];
            ck("one pixel into the gutter is still that key", keyAt(k, n, m.x + m.w, m.y + m.h / 2, 8) == mi);
            for (int y = k[0].y; !b.sym && y < k[n - 1].y + k[n - 1].h; y++)
                for (int x = 2; x < s.w - 2; x++) if (keyAt(k, n, x, y, 6) < 0) dead++;
            ck("no dead pixel inside the keyboard's outline", dead == 0);
            ck("a press well clear of it resolves to nothing", keyAt(k, n, s.w / 2, k[0].y - 30, 14) < 0);
        }
    }

    suite("The middle of a key is that key, whatever would make a word");
    for (const Screen& s : SCREENS) {
        const uint8_t n = layout(Kind::MESSAGE, s.w, s.top, s.h - 2, k);
        Words w;
        memset(w.unlikely, 255, sizeof w.unlikely);
        bool ok = true;
        for (uint8_t i = 0; i < n; i++) if (meant(k, n, k[i].x + k[i].w / 2, k[i].y + k[i].h / 2, 14, w) != i) ok = false;
        ck("each of them", ok);
    }

    suite("The words");
    {
        const uint8_t n = layout(Kind::MESSAGE, 320, 56, 238, k);
        auto say = [&](Words& w, const char* t, int off = 0) {
            w.len = 0;
            for (const char* c = t; *c; c++, w.len++) {
                const Key& q = k[find(k, n, *c)];
                w.at[w.len][0] = (int16_t)(q.x + q.w / 2 + off); w.at[w.len][1] = (int16_t)(q.y + q.h / 2);
            }
            w.think(k, n, t);
        };
        auto offers = [&](const Words& w, const char* s) { for (uint8_t i = 0; i < w.guesses; i++) if (!strcmp(w.guess[i], s)) return true; return false; };
        Words w;
        say(w, "WHE");   ck("WHE offers WHERE and WHEN", offers(w, "WHERE") && offers(w, "WHEN"));
        say(w, "CAM");   ck("CAM offers CAMERA", offers(w, "CAMERA"));
        say(w, "DONT");  ck("DONT offers DON'T", offers(w, "DON'T"));
        say(w, "WHETE", -10); ck("WHETE, landing toward the R, offers WHERE", offers(w, "WHERE"));
        say(w, "YOU");   ck("YOU is a word: itself first, then YOUR", w.guesses > 1 && !strcmp(w.guess[0], "YOU") && offers(w, "YOUR"));
        say(w, "T");     ck("H is likelier than G after T", w.unlikely['H' - 'A'] < w.unlikely['G' - 'A']);
        say(w, "QZXQZXQZXQZX"); ck("nonsense is no trouble", w.guesses == 0);
        say(w, "");      ck("nothing typed, nothing offered", w.guesses == 0);
    }

    suite("Typing, with the misses of a real finger");
    {
        const Screen& s = SCREENS[0];
        const Typed bare = type(s, Kind::MESSAGE, 0), aim = type(s, Kind::MESSAGE, 1), lean = type(s, Kind::MESSAGE, 2), all = type(s, Kind::MESSAGE, 3);
        const Typed up = type(SCREENS[1], Kind::MESSAGE, 2), upAll = type(SCREENS[1], Kind::MESSAGE, 3), big = type(SCREENS[3], Kind::MESSAGE, 3, 10.7, 7.8);
        const struct { const char* n; const Typed& t; } R[] = { { "nearest key", bare }, { "+ Aim", aim }, { "+ Words", lean }, { "+ guesses", all },
            { "240x320 + Words", up }, { "240x320 + guesses", upAll }, { "480x320, all", big } };
        for (const auto& r : R) printf("      %-18s %4.1f%% of letters wrong, %4.1f%% of words, %.2f taps a letter\n", r.n, r.t.letters, r.t.words, r.t.taps);
        ck("Aim helps", aim.letters < bare.letters);
        ck("Words helps more: under one letter in 25", lean.letters < 4.0);
        ck("upright, under one in 9", up.letters < 11.0);
        ck("with the guesses, under one word in 40", all.words < 2.5 && upAll.words < 4.0);
        ck("and a quarter fewer taps", all.taps < 0.78);
    }

    suite("A single wild sample on release is ignored");
    {
        TouchFilter f;
        f.down(100, 100);
        f.move(102, 101);
        ck("an ordinary slide is followed", f.x == 102 && f.y == 101);
        f.move(260, 20);                          // pressure dropping
        ck("one wild sample does not move it", f.x == 102 && f.y == 101);
    }

    suite("A bad press sample does not lock the anchor");
    {
        // The press itself lied: the finger is really at 200,150.
        TouchFilter f;
        f.down(20, 20);
        f.move(200, 150);
        f.move(201, 151);
        ck("two agreeing samples are not enough yet", f.x == 20 && f.y == 20);
        f.move(202, 150);
        ck("the third moves the anchor to the finger", f.x == 202 && f.y == 150);
        f.move(205, 152);
        ck("and from there it follows normally", f.x == 205 && f.y == 152);
    }

    suite("Wild samples that disagree never add up");
    {
        TouchFilter f;
        f.down(100, 100);
        f.move(300, 10);
        f.move(10, 230);
        f.move(300, 200);
        f.move(20, 20);
        ck("scattered garbage leaves the anchor alone", f.x == 100 && f.y == 100);
    }

    return report();
}
