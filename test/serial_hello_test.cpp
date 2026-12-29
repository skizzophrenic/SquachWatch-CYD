// DSQWatch — the serial greeting shows up right in any terminal: the
// one printed at a start is plain keyboard characters and fits 80 columns.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "test_util.h"
#include "serial_hello.h"
#include <string>
#include <vector>

static std::vector<std::string> take(const SerialHello::Info& i) {
    std::vector<std::string> v;
    SerialHello::print([&](const char* s) { v.push_back(s); }, i);
    return v;
}
int main() {
    const char* const BOARDS[]   = { "tab5", "cyd-ili9341-fast-next", "a-board-name-far-longer-than-any-real-one" };
    const char* const VERSIONS[] = { "v1.57.0", "v1.56.0-113-g6e3cb4f-dirty", "unknown" };
    const char* const STARTS[]   = { "switched on", "after a crash", "after losing power for a bit" };
    bool plain = true, fits = true;
    for (auto b : BOARDS) for (auto v : VERSIONS) for (auto st : STARTS) for (int crashed = 0; crashed < 2; crashed++)
        for (auto& l : take({ b, v, st, crashed != 0 })) { for (unsigned char c : l) if (c < 0x20 || c > 0x7E) plain = false; if (l.size() > 78) fits = false; }
    ck("keyboard characters only, whatever the board", plain);
    ck("fits 78 columns", fits);
    const auto a = take({ "tab5", "v1.57.0", "switched on", false }), c = take({ "tab5", "v1.57.0", "after a crash", true });
    ck("the version first", a[0] == "DSQWATCH  v1.57.0");
    ck("the board, and how it started", a[2] == "BOARD    tab5" && a[3] == "STARTED  switched on");
    ck("then what to type", a[4].substr(0, 4) == "HELP" && c[4].substr(0, 5) == "CRASH");
    int lines = 0; bool ok = true;
    SerialHello::help([&](const char* s) { lines++; for (; *s; s++) if (*s < 0x20 || *s > 0x7E) ok = false; });
    ck("help is plain as well", ok && lines == 5);
    return report();
}
