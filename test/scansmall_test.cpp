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

struct Out { int r; char txt[16]; unsigned short v[3]; int n[4]; };
static bool same(const Out& a, const Out& b) { return a.r == b.r && !strcmp(a.txt, b.txt) && !memcmp(a.v, b.v, sizeof a.v) && !memcmp(a.n, b.n, sizeof a.n); }
template <class S> static Out one(S scan, int k, const char* s) {
    Out o; memset(&o, 0, sizeof o);
    switch (k) {
        case 0: o.r = scan(s, "%10[-+0-9A-Za-z]%n", o.txt, &o.n[0]); break;
        case 1: o.r = scan(s, "%10[A-Za-z]%n", o.txt, &o.n[0]); break;
        case 2: o.r = scan(s, "%hu%n:%hu%n:%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 3: o.r = scan(s, "/%hu%n:%hu%n:%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 4: o.r = scan(s, "M%hu%n.%hu%n.%hu%n", &o.v[0], &o.n[0], &o.v[1], &o.n[1], &o.v[2], &o.n[2]); break;
        case 5: o.r = scan(s, "%hu%n", &o.v[0], &o.n[0]); break;
        default: { int d[3] = { 0, 0, 0 }; o.r = scan(s, "%d.%d.%d", &d[0], &d[1], &d[2]); for (int i = 0; i < 3; i++) o.n[i] = d[i]; }
    }
    return o;
}
static int differs(const std::string& s) {
    int bad = 0;
    for (int k = 0; k < 7; k++)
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
