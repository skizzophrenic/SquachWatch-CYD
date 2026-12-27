// SquachWatch-CYD — what Squachy notices, and what he has just said.
//
// What this guards: yesterday is yesterday on New Year's Day too; a first
// catch is remembered on its day and once; a neighbour is missed only in the
// evening; and no line comes back while a fresh one is left.
#include "test_util.h"
#include "notices.h"
#include "dex.h"
#include "clock.h"
#include "blackbox.h"
#include "detection.h"
#include "regulars.h"
#include "pick_line.h"
#include <cstring>
#include <ctime>
#include <map>
#include <set>
#include <string>

static uint32_t g_epoch = 0;
static bool g_missing = false;
static uint32_t g_cat[4]; static int g_cats = 0;

namespace Clock {
bool     trusted()  { return true; }
uint32_t nowEpoch() { return g_epoch; }
uint32_t localDayOf(uint32_t e) { return e / 86400; }
uint32_t localDay() { return g_epoch / 86400; }
uint8_t  hour()     { return (uint8_t)(g_epoch / 3600 % 24); }
bool     night()    { return hour() >= 23 || hour() < 5; }
}
namespace Regulars {
const char* missing(uint8_t& d) { d = 40; return g_missing ? "Gary" : nullptr; }
void note(const uint8_t*, DetectionType) {}
}
namespace BlackBox {
void forEachDetection(bool (*fn)(const DetRecord&, void*), void* c) {
    for (int i = 0; i < g_cats; i++) { DetRecord r; memset(&r, 0, sizeof r); r.epoch = g_cat[i]; if (!fn(r, c)) break; }
}
}

static uint32_t at(int y, int m, int d, int h) {
    struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = h;
    return (uint32_t)timegm(&t);
}
// Everything he comes up with in a good many asks.
static std::set<std::string> ask(const DetectionEngine& e, int n = 400) {
    std::set<std::string> s;
    for (int i = 0; i < n; i++) if (const char* l = Notices::idleLine(e)) s.insert(l);
    return s;
}
static bool any(const std::set<std::string>& s, const char* part) {
    for (auto& l : s) if (l.find(part) != std::string::npos) return true;
    return false;
}

int main() {
    setenv("TZ", "UTC0", 1); tzset();
    static DetectionEngine eng;
    Dex::begin();

    suite("New Year's Day");
    g_epoch = at(2027, 1, 1, 10);
    g_cat[0] = at(2027, 1, 1, 9); g_cat[1] = at(2026, 12, 31, 20); g_cat[2] = at(2026, 12, 31, 19); g_cat[3] = at(2026, 12, 30, 9); g_cats = 4;
    auto s = ask(eng);
    ck("New Year's Eve was yesterday", any(s, "1 today, 2 yesterday"));
    ck("so yesterday was not nothing", !any(s, "Yesterday: nothing"));

    suite("The day of a first catch");
    g_epoch = at(2026, 5, 20, 12);
    Dex::note(DetectionType::FLOCK, -60);
    s = ask(eng);
    ck("nothing said on the day itself", !any(s, "since our first"));
    g_epoch = at(2026, 8, 28, 12);
    s = ask(eng);
    ck("a hundred days on, he says so", any(s, "A hundred days since our first FLOCK CAMERA"));
    s = ask(eng);
    ck("once that day", !any(s, "since our first"));
    g_epoch = at(2027, 5, 20, 12);
    s = ask(eng);
    ck("a year on", any(s, "One year since our first FLOCK CAMERA"));
    g_epoch = at(2027, 5, 21, 12);
    ck("and not the day after", !any(ask(eng), "since our first"));

    suite("Somebody who did not turn up");
    g_missing = true;
    g_epoch = at(2027, 5, 22, 9);
    ck("not in the morning: only late", !any(ask(eng), "No Gary today"));
    g_epoch = at(2027, 5, 22, 19);
    ck("in the evening, by name", any(ask(eng), "No Gary today"));
    ck("once", !any(ask(eng), "No Gary today"));

    suite("A line he has not just said");
    static const char* const POOL[] = { "a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p" };
    PickLine::Memory m;
    bool repeat = false; const char* last[12] = {}; std::set<std::string> seen;
    for (int i = 0; i < 5000; i++) {
        const char* l = PickLine::from(m, POOL, 16, (uint32_t)rand());
        for (const char* p : last) if (p == l) repeat = true;
        memmove(last, last + 1, sizeof last - sizeof last[0]); last[11] = l; seen.insert(l);
    }
    ck("never one of the last twelve", !repeat);
    ck("and all of them come up", seen.size() == 16);
    static char many[300]; const char* big[150]; for (int i = 0; i < 150; i++) big[i] = many + i * 2;
    PickLine::Memory m3; int soonest = 9999; std::map<const char*, int> when;
    for (int i = 0; i < 5000; i++) { const char* l = PickLine::from(m3, big, 150, (uint32_t)rand()); if (when.count(l) && i - when[l] < soonest) soonest = i - when[l]; when[l] = i; }
    ck("a hundred and twenty others first", soonest > PickLine::KEEP);
    PickLine::Memory m2; bool twice = false; const char* was = nullptr;
    for (int i = 0; i < 500; i++) { const char* l = PickLine::from(m2, POOL, 3, (uint32_t)rand()); if (l == was) twice = true; was = l; }
    ck("three lines: still never the same one twice running", !twice);
    ck("one line is all there is", !strcmp(PickLine::from(m2, POOL, 1, 7), "a"));
    ck("eighty letters stay up six seconds", PickLine::readMs("12345678901234567890123456789012345678901234567890123456789012345678901234567890") >= 6000);
    return report();
}
