// The point-and-click engine (src/adventure_core.h) against the browser version
// of DO NOT DISTURB. Usage: adventure_test GAME.sqa TRACE.txt, where the trace is
// what the browser did, move by move. With no arguments it checks a small story
// built here.
#include "../src/adventure_core.h"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>

static std::vector<uint8_t> F; static long reads = 0;
static bool rd(uint32_t o, void* p, uint32_t n) { reads++; if (o >= F.size()) return false; const uint32_t k = o + n > F.size() ? (uint32_t)F.size() - o : n; memset(p, 0, n); memcpy(p, &F[o], k); return true; }
static uint32_t H; static size_t longest = 0;
static void heard(uint8_t w, const char* s) { std::string t = std::to_string(w) + ":" + s + "\n"; longest = std::max(longest, strlen(s)); for (char c : t) H = (H ^ (uint8_t)c) * 16777619u; }
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::string state(Adv::Core& a) {
    std::ostringstream o; o << (int)a.s.room << ' ' << a.s.x << ' ';
    if (!a.s.invN) o << '-';
    for (int i = 0; i < a.s.invN; i++) o << (i ? "." : "") << (int)a.s.inv[i];
    o << ' '; char b[3]; for (int i = 0; i < 16; i++) { snprintf(b, 3, "%02x", a.s.f[i]); o << b; }
    o << ' ' << a.s.hints << ' ' << a.s.hk << ' ' << (int)a.s.hn << ' ' << (a.wait == Adv::OVER ? (int)a.endN : 0) << ' ' << H;
    return o.str();
}

// A story made here: a room, two things, a door that asks. Enough to walk every wait.
static void small() {
    std::vector<uint8_t> b(256, 0); auto p8 = [&](int v) { b.push_back((uint8_t)v); }; auto p16 = [&](int v) { p8(v & 255); p8(v >> 8 & 255); };
    auto at = [&] { return (int)b.size(); }; auto str = [&](const char* s) { const int o = at(); for (; *s; s++) p8(*s); p8(0); return o; };
    auto put = [&](int o, int v) { b[o] = v & 255; b[o + 1] = v >> 8 & 255; };
    const int sHi = str("HI %c"), sNo = str("NO"), sDoor = str("DOOR"), sA = str("GO"), sB = str("STAY"), sT0 = str("T0@ST"), sSq = str("SQUACHY"), sH = str("HINT %h");
    const int cond = at(); p8(1); p8(0); p8(5);                       // flag 5
    const int cNot = at(); p8(1); p8(0x80); p8(5);
    const int go = at(); p8(18); p8(3);                              // end 3
    const int stay = at(); p8(2); p8(5); p8(0);
    const int door = at(); p8(13); p8(2); p16(sA); p16(0); p16(go); p16(sB); p16(cNot); p16(stay);
    const int start = at(); p8(1); p8(0); p16(sHi); p8(4); p8(1); p8(11); p8(0); p8(1); p8(12); p8(9); p16(50); p8(0);
    const int rules = at(); p8(0); p8(0); p8(0); p8(0); p8(0); p8(0); p16(0); p16(door);
    const int spots = at(); p16(sDoor); p16(10); p16(10); p16(40); p16(40); p16(200); p16(0); p16(rules); p8(1); p8(0);
    const int rooms = at(); p16(sDoor); p16(0); p16(0); p8(0); p8(1); p16(spots);
    const int items = at(); for (int i = 0; i < 2; i++) { p16(sDoor); p16(sNo); p8(0); p8(0); }
    const int whos = at(); p16(sSq); p16(0xFFFF); p16(sT0); p16(0x07E0);
    const int nos = at(); p16(sNo);
    const int hints = at(); p16(cond); p16(sNo); p16(sNo); p16(sNo); p16(0); p16(sH); p16(sH); p16(sH);
    while (b.size() & 255) p8(0);
    b[0] = 'S'; b[1] = 'Q'; b[2] = 'A'; b[3] = '1';
    const int h[12] = { at(), 1, 2, 2, 0, 1, 3, 2, 0, 1, 8, sDoor }, o[10] = { rooms, items, whos, 0, nos, 0, hints, 0, start, 0 };
    for (int i = 0; i < 12; i++) put(4 + 2 * i, h[i]);
    for (int i = 0; i < 10; i++) put(28 + 2 * i, o[i]);
    b[56] = 5;
    F = b;
    static Adv::Core a; uint32_t t = 1000;
    CHECK(a.open(rd, nullptr)); a.begin(t);
    CHECK(a.wait == Adv::SAY && !strcmp(a.line, "HI 0")); a.lineDone(); a.tick(t);
    CHECK(a.wait == Adv::BOOT && a.has(1)); a.bootDone(500, t); a.tick(t); CHECK(a.wait == Adv::SAY); a.lineDone(); a.tick(t); CHECK(a.wait == Adv::BOOT);
    a.bootDone(2100, t); a.tick(t); CHECK(a.wait == Adv::PINS);
    for (int n = 0; a.wait == Adv::PINS && n < 100000; n++) { t += 5; const int v = a.pinAt(t); if (v > a.pinLo() + 2 && v < a.pinHi() - 2) { a.pinTap(t); a.tick(t); } }
    CHECK(a.wait == Adv::TIME); t += 60; a.tick(t); CHECK(a.wait == Adv::IDLE && !a.busy() && a.saveDue);
    a.startAct(0, -1, t); CHECK(a.wait == Adv::WALK); for (int i = 0; i < 40 && a.wait == Adv::WALK; i++) { t += 40; a.tick(t); }
    CHECK(a.s.x == 200 && a.wait == Adv::PICK && a.pickN == 2); a.choose(1); a.tick(t); CHECK(a.wait == Adv::IDLE && a.fl(5) && a.crewN() == 1);
    a.startHint(t); CHECK(a.wait == Adv::SAY && !strcmp(a.line, "NO") && a.who == 1); a.lineDone(); a.tick(t); CHECK(!a.busy());
    a.startAct(0, 1, t); CHECK(a.wait == Adv::SAY && !strcmp(a.line, "NO")); a.lineDone(); a.tick(t); CHECK(!a.busy());
    a.startAct(0, -1, t); CHECK(a.pickN == 1); a.choose(0); a.tick(t); CHECK(a.wait == Adv::TIME); t += 500; a.tick(t); CHECK(a.wait == Adv::OVER && a.endN == 3 && a.endDue);
    F.resize(300); if (a.open(rd, nullptr)) { a.begin(t); for (int i = 0; i < 50; i++) { t += 100; a.tick(t); a.lineDone(); a.choose(0); } }   // a cut-off file: no hang, nothing read past the end
    F[0] = 'X'; CHECK(!a.open(rd, nullptr));
}

int main(int argc, char** argv) {
    small();
    if (argc > 2) {
        { std::ifstream f(argv[1], std::ios::binary); F.assign(std::istreambuf_iterator<char>(f), {}); }
        static Adv::Core a; long moves = 0, games = 0, bad = 0, ends = 0; uint32_t t = 5000; reads = 0;
        const bool whole = argc > 3;
        if (!a.open(rd, whole ? F.data() : nullptr)) { printf("cannot open\n"); return 1; }
        a.autoPlay = true; a.onSay = heard;
        std::ifstream f(argv[2]); std::string ln;
        while (std::getline(f, ln)) {
            std::istringstream in(ln); std::string what, picks, want; int x, y;
            if (!(in >> what >> x >> y >> picks)) { printf("odd line: %s\n", ln.c_str()); bad++; continue; }
            std::getline(in, want); want = want.substr(1); if (!want.empty() && want.back() == '\r') want.pop_back();
            t += 100;
            if (what == "N" || what == "S") { games++; H = 2166136261u; a.noI = 0; a.fresh_(a.s); a.reset(); if (what == "S") a.startRun(a.start, t); }
            else if (what == "A") a.startAct(x, y, t);
            else if (what == "M") a.startMix(x, y, t);
            else if (what == "H") a.startHint(t);
            std::istringstream pk(picks); std::string one;
            for (int g = 0; a.busy() && g < 400; g++) { if (a.wait == Adv::PICK && picks != "-" && std::getline(pk, one, '.')) a.choose(atoi(one.c_str())); t += 10; a.tick(t); }
            moves++; const std::string got = state(a); if (a.wait == Adv::OVER) ends++;
            if (got != want || a.bad) { if (bad++ < 6) printf("move %ld (%s)\n  browser %s\n  board   %s%s\n", moves, ln.substr(0, 40).c_str(), want.c_str(), got.c_str(), a.bad ? " BAD" : ""); }
        }
        printf("%ld games, %ld moves, %ld endings, %ld different, longest line %zu, %ld block reads (%.1f a move)\n", games, moves, ends, bad, longest, reads, (double)reads / (moves ? moves : 1));
        fails += bad != 0 || moves < 100;
    }
    printf(fails ? "adventure: %d FAILED\n" : "adventure: ok\n", fails); return fails != 0;
}
