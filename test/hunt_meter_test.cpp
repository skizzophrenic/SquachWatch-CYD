// SquachWatch-CYD -- HUNT's meter and its channel choice (include/hunt_meter.h).
//
// What this guards: the old gauge took one raw reading every two seconds,
// compared it with ten seconds ago, and froze on the last one when the target
// went away. This walks made-up targets past the new one.
#include "test_util.h"
#include "hunt_meter.h"
#include <cstdlib>

typedef HuntMeter::State S;
typedef HuntMeter::Trend T;

// Hear it every `every` ms for `ms`, going from a to b dBm, +-noise.
static uint32_t walk(HuntMeter& m, uint32_t t, uint32_t ms, uint32_t every, float a, float b, int noise) {
    for (uint32_t e = 0; e < ms; e += 50) {
        if (e % every == 0) {
            const int n = noise ? rand() % (2 * noise + 1) - noise : 0;
            m.push((int8_t)(a + (b - a) * e / ms + n), t + e);
        }
        m.update(t + e);
    }
    return t + ms;
}

int main() {
    srand(7);
    HuntMeter m;

    suite("Nothing heard yet");
    m.reset(false, 1000);
    m.update(5000);
    ck("waiting", m.state(5000) == S::WAITING);
    ck("no trend, no catch, no history", m.trend() == T::NONE && !m.caught() && m.histCount() == 0 && m.best() == 0);

    suite("The first reading");
    m.push(-80, 5100); m.update(5110);
    ck("shows at once", m.state(5110) == S::LIVE && m.level() == -80);

    suite("Standing still with a jumpy signal");
    uint32_t t = 6000; int flips = 0; T last = T::STEADY; int lo = 0, hi = -120;
    m.reset(false, t);
    t = walk(m, t, 3000, 300, -70, -70, 6);
    for (int i = 0; i < 200; i++) {
        t = walk(m, t, 300, 300, -70, -70, 6);
        if (m.level() < lo) lo = m.level();
        if (m.level() > hi) hi = m.level();
        if (m.trend() != T::STEADY && m.trend() != last) flips++;
        last = m.trend();
    }
    printf("    %d..%d, claimed a direction %d times\n", lo, hi, flips);
    ck("the level stays within 6 of the truth", lo >= -76 && hi <= -64);
    ck("it seldom claims a direction (under 10 in a minute)", flips < 10);

    suite("Walking towards it, 20 dB in ten seconds");
    m.reset(false, t);
    t = walk(m, t, 3000, 300, -80, -80, 2);
    uint32_t told = 0;
    for (uint32_t e = 0; e < 10000; e += 250) {
        walk(m, t + e, 250, 250, -80 + e * 0.002f, -80 + (e + 250) * 0.002f, 2);
        if (!told && m.trend() == T::WARMER) told = e + 250;
    }
    t += 10000;
    printf("    says WARMER after %u ms\n", (unsigned)told);
    ck("says so within four seconds", told && told <= 4000);
    ck("and has kept up, within 4", m.level() >= -64);

    suite("Then past it and away");
    told = 0;
    for (uint32_t e = 0; e < 8000; e += 250) {
        walk(m, t + e, 250, 250, -60 - e * 0.003f, -60 - (e + 250) * 0.003f, 2);
        if (!told && m.trend() == T::COLDER) told = e + 250;
    }
    t += 8000;
    printf("    says COLDER after %u ms\n", (unsigned)told);
    ck("says so within four seconds", told && told <= 4000);
    ck("remembers the strongest it was", m.best() >= -65 && m.best() <= -57);

    suite("It goes silent");
    const uint32_t gone = t;
    for (; t < gone + 6000; t += 50) m.update(t);
    ck("six seconds is not yet quiet", m.state(t) == S::LIVE);
    for (; t < gone + 8000; t += 50) m.update(t);
    ck("eight is", m.state(t) == S::QUIET && m.trend() == T::NONE);
    ck("and it knows how long", m.quietMs(t) >= 7500 && m.quietMs(t) <= 8500);
    for (; t < gone + 31000; t += 50) m.update(t);
    ck("half a minute is lost", m.state(t) == S::LOST);
    ck("the chart shows the gap", m.histAt(m.histCount() - 1) == 0);
    m.push(-55, t); m.update(t + 10);
    ck("heard again: straight to where it is now", m.state(t + 10) == S::LIVE && m.level() == -55);

    suite("Caught");
    m.reset(false, t);
    m.push(-40, t); m.update(t);
    ck("one strong reading is not a catch", !m.caught());
    m.push(-41, t + 300); m.update(t + 300);
    ck("two are", m.caught());
    t = walk(m, t + 600, 3000, 300, -52, -52, 0);
    ck("a small dip keeps it", m.caught());
    t = walk(m, t, 4000, 300, -70, -70, 0);
    ck("walking off lets go", !m.caught());
    m.reset(true, t);
    t = walk(m, t, 3000, 300, -44, -44, 0);
    ck("a router across the room is not caught", !m.caught());
    t = walk(m, t, 3000, 300, -34, -34, 0);
    ck("a router in reach is", m.caught());

    suite("A minute and more");
    m.reset(false, t);
    t = walk(m, t, 90000, 500, -90, -50, 1);
    ck("the chart is full", m.histCount() == HuntMeter::HIST);
    ck("oldest first", m.histAt(0) < m.histAt(HuntMeter::HIST - 1) - 15);
    m.update(t + 600000);
    ck("ten minutes on another screen: no old chart", m.histCount() == 0 && m.state(t + 600000) == S::LOST);

    suite("The clock wrapping round");
    HuntMeter w; uint32_t z = 0xFFFFF000u;
    w.reset(false, z);
    z = walk(w, z, 9000, 300, -60, -60, 1);
    ck("still live, still steady", w.state(z) == S::LIVE && w.trend() == T::STEADY && w.histCount() >= 7);

    suite("Turning on the spot");
    {
        // A tag at `deg`, `shadow` dB weaker behind you, heard every `gap` ms.
        // Returns how far out the answer is, or -1 for no answer.
        auto turn = [&](int deg, float shadow, int gap, int noise, HuntSweep::Result* res) {
            HuntMeter q; uint32_t s = 50000; q.reset(false, s);
            for (int i = 0; i < 8; i++) { s += gap; q.push(-70, s); q.update(s); }
            q.startTurn(s);
            const uint32_t t0 = s, len = q.sweep().leftMs(s);
            uint32_t next = s + rand() % gap;
            while (q.turning() && s < t0 + 40000) {
                s += 20; if (s < next) { q.update(s); continue; }
                next += gap;
                const float th = ((s - t0) * 360.0f / len - deg) / 57.29578f;
                q.push((int8_t)(-70 - (1 - cosf(th)) / 2 * shadow + (noise ? rand() % (2 * noise + 1) - noise : 0)), s);
                q.update(s);
            }
            *res = q.turnResult(s);
            if (*res != HuntSweep::Result::FOUND) return -1;
            int d = abs((int)q.sweep().angle() - deg) % 360;
            return d > 180 ? 360 - d : d;
        };
        HuntSweep::Result r;
        ck("clean signal: within 10 degrees", turn(235, 12, 300, 0, &r) >= 0 && turn(235, 12, 300, 0, &r) <= 10);
        int good = 0, wrong = 0, none = 0;
        for (int i = 0; i < 400; i++) { const int d = turn(rand() % 360, 12, 2000, 4, &r); if (d < 0) none++; else if (d <= 45) good++; else wrong++; }
        printf("    a lone tag (every 2 s, +-4 dB): %d right, %d wrong, %d no answer of 400\n", good, wrong, none);
        ck("a lone tag: right at least 8 times in 10", good >= 320);
        ck("...and wrong hardly ever", wrong <= 12);
        good = wrong = none = 0;
        for (int i = 0; i < 400; i++) { const int d = turn(rand() % 360, 10, 300, 6, &r); if (d < 0) none++; else if (d <= 45) good++; else wrong++; }
        printf("    a chatty one (3 a second, +-6 dB): %d right, %d wrong, %d no answer\n", good, wrong, none);
        ck("a chatty one: nearly always", good >= 380 && wrong <= 4);
        int made = 0;
        for (int i = 0; i < 400; i++) made += turn(0, 0, 2000, 5, &r) >= 0;
        printf("    no side to it at all: made one up %d times of 400\n", made);
        ck("no difference, no arrow (9 in 10)", made <= 40);
        turn(90, 12, 6500, 0, &r);
        ck("heard three times in a turn: says too few", r == HuntSweep::Result::TOO_FEW);

        HuntMeter q; q.reset(false, 1000);
        q.startTurn(2000); q.update(2000);
        ck("nothing heard yet: no turn, and it says why", !q.turning() && q.turnResult(2000) == HuntSweep::Result::TOO_FEW);
        ck("...for a few seconds", q.turnResult(2000 + HuntMeter::ARROW_MS + 1) == HuntSweep::Result::NONE);
        uint32_t s = walk(q, 3000, 6000, 100, -60, -60, 1);
        q.startTurn(s);
        ck("a router's turn is the short one", q.turning() && q.sweep().leftMs(s) == HuntSweep::MIN_MS);
        s = walk(q, s, 9000, 100, -60, -60, 0);
        ck("it is counted", !q.turning() && q.turns() == 1);
        q.startTurn(s); q.stopTurn();
        ck("one called off is not", !q.turning() && q.turns() == 1 && q.turnResult(s) == HuntSweep::Result::NONE);
    }

    suite("Where it was best, and the ending");
    {
        HuntMeter q; q.reset(false, 1000);
        uint32_t s = walk(q, 1000, 10000, 300, -80, -55, 0);
        s = walk(q, s, 10000, 300, -55, -80, 0);
        const uint32_t ago = q.bestAgoMs(s);
        printf("    best was %u ms ago\n", (unsigned)ago);
        ck("ten seconds back, give or take two", ago >= 7500 && ago <= 12000);
        for (uint32_t e = s + 100000; s < e; s += 100) q.update(s);
        ck("still known a minute and a half after it went", q.bestAgoMs(s) >= 107000 && q.bestAgoMs(s) <= 112500);
        ck("the coldest it was and the clock are kept", q.coldest() <= -79 && q.coldest() >= -83 && q.huntedMs(s) >= 119000 && q.huntedMs(s) <= 121000);
        s = walk(q, s, 3000, 300, -50, -50, 0);
        q.again(s);
        ck("AGAIN starts both over", q.huntedMs(s) == 0 && q.coldest() >= -52 && q.turns() == 0);
    }

    suite("Holding a WiFi channel");
    HuntTuner u; uint8_t ch = 0; uint16_t ms = 0;
    u.reset();
    u.spokenTo(3, 500);
    ck("spoken to on 3: go and listen there", u.home() == 3 && u.next(600, ch, ms) && ch == 3);
    ck("its own voice elsewhere wins", u.heard(9, -80, 700) && u.home() == 9);
    u.reset();
    ck("no channel known: sweep", !u.next(1000, ch, ms));
    ck("heard on 6", u.heard(6, -60, 1000) && u.home() == 6);
    uint32_t home = 0, away = 0, now = 1000; bool seen[14] = {}; 
    for (int i = 0; i < 48; i++) {
        ck("holds", u.next(now, ch, ms));
        if (ch == 6) { home += ms; u.heard(6, -60, now); } else { away += ms; seen[ch] = true; }
        now += ms;
    }
    int visited = 0; for (int c = 1; c <= 13; c++) visited += seen[c];
    printf("    %u%% of the time on it\n", (unsigned)(home * 100 / (home + away)));
    ck("nine tenths of the time on it", home >= away * 9);
    ck("and every other channel still gets a look", visited == 12 && !seen[6]);
    ck("a weak echo next door is not used", !u.heard(7, -72, now) && u.home() == 6);
    ck("much stronger elsewhere: it moved", u.heard(11, -45, now) && u.home() == 11);
    ck("quiet for six seconds: back to the sweep", !u.next(now + 6100, ch, ms) && u.home() == 0);
    ck("a 5 GHz channel can be held too", u.heard(149, -60, now) && u.next(now, ch, ms) && ch == 149);

    return report();
}
