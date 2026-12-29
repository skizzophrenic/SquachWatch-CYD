// Clearing a full settings store (store_room.cpp) must never take anything of
// ours: every group name the firmware saves under is read out of the source
// and has to be on the list. A new feature with a new group fails here until
// it is.
#include "store_room.h"
#include "test_util.h"
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <regex>
#include <set>
#include <string>

namespace {
std::string slurp(const std::string& p) {
    std::string s;
    if (FILE* f = fopen(p.c_str(), "rb")) {
        char b[65536]; size_t n;
        while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
        fclose(f);
    }
    return s;
}

void collect(const char* dir, std::set<std::string>& out) {
    // prefs.begin("x", ...), nvs_open("x", ...), and const char* ..NS = "x"
    static const std::regex use("(?:\\.begin|nvs_open)\\(\\s*\"([A-Za-z0-9_.]{1,15})\"\\s*,\\s*(?:true|false|NVS_)");
    static const std::regex name("\\b[A-Z0-9_]*NS(?:\\[\\])?\\s*=\\s*\"([A-Za-z0-9_.]{1,15})\"");
    DIR* d = opendir(dir);
    if (!d) return;
    while (dirent* e = readdir(d)) {
        const std::string f = e->d_name;
        const size_t dot = f.rfind('.');
        if (dot == std::string::npos) continue;
        const std::string ext = f.substr(dot);
        if (ext != ".cpp" && ext != ".h" && ext != ".inc") continue;
        const std::string s = slurp(std::string(dir) + "/" + f);
        if (s.find("Preferences") == std::string::npos && s.find("nvs_") == std::string::npos && s.find("NS") == std::string::npos) continue;
        for (const std::regex* r : { &use, &name })
            for (std::sregex_iterator it(s.begin(), s.end(), *r), end; it != end; ++it) out.insert((*it)[1]);
    }
    closedir(d);
}
}

int main() {
    suite("Nothing of ours is ever cleared");
    std::set<std::string> found;
    collect("../src", found);
    collect("../include", found);
    ck("the source was read", found.size() > 25 && found.count("settings") && found.count("otawifi") && found.count("wigle"));
    for (const std::string& g : found) ck(g.c_str(), StoreRoom::ours(g.c_str()));

    suite("Nor the chip's or Launcher's");
    for (const char* g : { "phy", "nvs.net80211", "nimble_bond", "launcher", "l_wifi", "touch_cal", "uiflow" }) ck(g, StoreRoom::ours(g));

    suite("Other firmware's is");
    for (const char* g : { "bruce", "porkchop", "marauder", "meshtastic", "app", "config", "Evil", "set", "clocks" }) ck(g, !StoreRoom::ours(g));

    suite("The question fits its panel");
    const Ask::Q& q = StoreRoom::question();
    ck("it says what is wrong", strstr(q.title, "WON'T SAVE") != nullptr);
    ck("the answer that changes nothing is the lit one", !strcmp(q.no, "NOT NOW"));
    ck("the text was not cut", strstr(q.body, "or Launcher") != nullptr);
    return report();
}
