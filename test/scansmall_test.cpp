// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// scan_small.h against the C library's own sscanf: every zone rule in
// clock.cpp, from every place in it, with every pattern tzset() uses.
#include "test_util.h"
#include "scan_small.h"
#include <fstream>
#include <regex>
#include <string.h>
#include <string>
#include <vector>

static int mine(const char* s, const char* f, ...) { va_list a; va_start(a, f); const int r = scanSmall(s, f, a); va_end(a); return r; }

struct Out { int r; char txt[16]; unsigned short v[3]; int n[4]; unsigned long u[4]; int d[7]; };
static bool same(const Out& a, const Out& b) { return a.r == b.r && !strcmp(a.txt, b.txt) && !memcmp(a.v, b.v, sizeof a.v) && !memcmp(a.n, b.n, sizeof a.n) && !memcmp(a.u, b.u, sizeof a.u) && !memcmp(a.d, b.d, sizeof a.d); }
template <class S> static Out one(S scan, int k, const char* s) {
    Out o; memset(&o, 0, sizeof o);
    switch (k) {
        case 0: o.r = scan(s, "%10[-+0-9A-Za-z]%n", o.txt, &o.n[0]); break;
        case 1: o.r = scan(s, "%10[A-Za-z]%n", o.txt, &o.n[0]); break;
        case 2: o.r = scan(s, "%hu%n:%hu%n:%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 3: o.r = scan(s, "/%hu%n:%hu%n:%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 4: o.r = scan(s, "M%hu%n.%hu%n.%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 5: o.r = scan(s, "%hu%n", &o.v[0], &o.n[0]); break;
        // the card's games (theater.cpp): a clip, a hold, a spot to tap, a choice, a pair
        case 7: o.r = scan(s, "%lu %lu %lu %lu", &o.u[0], &o.u[1], &o.u[2], &o.u[3]); break;
        case 8: o.r = scan(s, "%lu %lu %d", &o.u[0], &o.u[1], &o.d[0]); break;
        case 9: o.r = scan(s, "%lu %lu %d %d %d %d %d %d %n", &o.u[0], &o.u[1], &o.d[0], &o.d[1], &o.d[2], &o.d[3], &o.d[4], &o.d[5], &o.n[0]); break;
        case 10: o.r = scan(s, "%d %lu %d %d %n", &o.d[0], &o.u[0], &o.d[1], &o.d[2], &o.n[0]); break;
        case 11: o.r = scan(s, "%d %d", &o.d[0], &o.d[1]); break;
        default: { int d[3] = { 0, 0, 0 }; o.r = scan(s, "%d.%d.%d", &d[0], &d[1], &d[2]); for (int i = 0; i < 3; i++) o.n[i] = d[i]; }
    }
    return o;
}
static int differs(const std::string& s) {
    int bad = 0;
    for (int k = 0; k < 12; k++)
        if (!same(one([](auto... a) { return mine(a...); }, k, s.c_str()), one([](auto... a) { return sscanf(a...); }, k, s.c_str()))) {
            if (!bad) printf("  differs: pattern %d on \"%s\"\n", k, s.c_str());
            bad++;
        }
    return bad;
}
int main() {
    suite("Every zone the board offers");
    std::ifstream in("../src/clock.cpp"); if (!in) in.open("src/clock.cpp");
    std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::regex row("\\{ \"[A-Z ]+\", *\"([^\"]+)\" \\}");
    int zones = 0, bad = 0;
    for (std::sregex_iterator i(all.begin(), all.end(), row), e; i != e; ++i, zones++)
        for (size_t at = 0; at <= (*i)[1].str().size(); at++) bad += differs((*i)[1].str().substr(at));
    ck("all the rules were found", zones >= 39);
    ck("read the same from every place in them", bad == 0);
    suite("The card's games");
    unsigned long a = 0, b = 0, f = 0, o = 0;
    ck("a clip's four numbers", mine("120 480 33554432 4000000000", "%lu %lu %lu %lu", &a, &b, &f, &o) == 4 && a == 120 && b == 480 && f == 33554432ul && o == 4000000000ul);
    int to = 0, give = 0, heat = 0, used = 0; unsigned long need = 0;
    ck("a choice, and where its words start", mine("-1 6 2 -1 OPEN THE DOOR", "%d %lu %d %d %n", &to, &need, &give, &heat, &used) == 4 && to == -1 && need == 6 && give == 2 && heat == -1 && used == 10);
    ck("the same as the C library", !differs("120 480 33554432 40000000") && !differs("0 90 12 40 60 30 3 -1 THE LAMP") && !differs("-1 6 2 -1 OPEN THE DOOR") && !differs("12 7") && !differs("  3 4  5"));
    suite("The version string, and nonsense");
    ck("1.4.1", one([](auto... a) { return mine(a...); }, 6, "1.4.1").r == 3 && differs("1.4.1") == 0 && differs("2.0") == 0 && differs("") == 0);
    const char A[] = "0123456789MJ/:.,<>+- AZaz";
    unsigned x = 12345; bad = 0;
    for (int n = 0; n < 200000; n++) {
        std::string s;
        x = x * 1103515245u + 12345u;
        for (unsigned l = (x >> 16) % 12; l; l--) { x = x * 1103515245u + 12345u; s += A[(x >> 16) % (sizeof A - 1)]; }
        // Nine digits and more overflow; the C library is free to differ there.
        int run = 0; bool big = false;
        for (char c : s) { run = c >= '0' && c <= '9' ? run + 1 : 0; if (run > 8) big = true; }
        if (!big) bad += differs(s);
    }
    ck("200,000 random strings", bad == 0);
    return report();
}
