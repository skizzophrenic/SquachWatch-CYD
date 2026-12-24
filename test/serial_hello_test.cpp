// SquachWatch-CYD — the serial greeting shows up right in any terminal: the
// one printed at a start is plain keyboard characters and fits 80 columns.
#include "test_util.h"
#include "serial_hello.h"
#include <cstdlib>
#include <string>
#include <vector>

static std::vector<std::string> take(const SerialHello::Info& i, bool color) {
    std::vector<std::string> v;
    SerialHello::print([&](const char* s) { v.push_back(s); }, i, color);
    return v;
}
// Columns on the glass: escapes take none, a UTF-8 character takes one.
static int columns(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\x1b') { while (i < s.size() && s[i] != 'm') i++; continue; }
        if (((unsigned char)s[i] & 0xC0) != 0x80) n++;
    }
    return n;
}

int main() {
    const char* const BOARDS[]   = { "tab5", "cyd-ili9341-fast-next", "a-board-name-far-longer-than-any-real-one" };
    const char* const VERSIONS[] = { "v1.57.0", "v1.56.0-113-g6e3cb4f-dirty", "unknown" };
    const char* const STARTS[]   = { "switched on", "after a crash", "after losing power for a bit" };
    bool plain = true, fits = true, colorFits = true, closed = true;
    for (auto b : BOARDS) for (auto v : VERSIONS) for (auto st : STARTS)
        for (int crashed = 0; crashed < 2; crashed++) for (int serious = 0; serious < 2; serious++) {
            const SerialHello::Info in = { b, v, st, crashed != 0, serious != 0 };
            for (auto& l : take(in, false)) { for (unsigned char c : l) if (c < 0x20 || c > 0x7E) plain = false; if (l.size() > 78) fits = false; }
            for (auto& l : take(in, true)) {
                if (columns(l) > 78) colorFits = false;
                const size_t esc = l.rfind("\x1b[38"), end = l.rfind("\x1b[0m");
                if (esc != std::string::npos && (end == std::string::npos || end < esc)) closed = false;
            }
        }
    ck("keyboard characters only, whatever the board", plain);
    ck("fits 78 columns", fits);
    ck("in color it fits too", colorFits);
    ck("no color left switched on", closed);
    const auto a = take({ "tab5", "v1.57.0", "switched on", false, false }, false);
    ck("the S's top", a[2].substr(0, 9) == "     ####");
    ck("the facts on one line", a[12] == "    BOARD tab5   VERSION v1.57.0   STARTED switched on");
    int lines = 0; bool ok = true;
    SerialHello::help([&](const char* s) { lines++; for (; *s; s++) if (*s < 0x20 || *s > 0x7E) ok = false; });
    ck("help is plain as well", ok && lines == 5);
    if (getenv("SHOW")) for (int c = 0; c < 2; c++) for (auto& l : take({ "tab5", "v1.57.0", c ? "after a crash" : "switched on", c != 0, false }, c != 0)) puts(l.c_str());
    return report();
}
