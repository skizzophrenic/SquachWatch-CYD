// SPECTRUM's verdicts, on made-up bands.
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "spectrum_fix.h"
#include "test_util.h"
#include <string.h>
#include <functional>
#include <string>
#include <stdlib.h>
using namespace SpectrumModel;
static uint32_t now;
static void run(int sweeps, std::function<int(int, int)> pct) {   // (bin, sweep) -> % of looks hit
    for (int s = 0; s < sweeps; s++, now += 60) {
        for (int h = 0; h < HOPS; h++) {
            uint8_t lv[HOP_MAX], hit[HOP_MAX];
            for (int i = 0; i < hopBins(h); i++) { const int p = pct(HOP_AT[h] + i, s); hit[i] = (uint8_t)(p * 16 / 100); lv[i] = p ? 60 : 0; }
            feed(h, lv, hit, 16);
        }
        endSweep(now);
    }
}
static void fresh() { reset(); now = 1000; }
static bool in(int b, int lo, int hi) { return binMhz(b) >= lo && binMhz(b) < hi; }

int main() {
    suite("Bins and channels line up");
    ck("the first bin is 2402", binMhz(0) == 2402);
    ck("the last is under 2482", binMhz(BINS - 1) == 2481);
    ck("2437 round trips", binMhz(mhzBin(2437)) >= 2436 && binMhz(mhzBin(2437)) <= 2437);

    suite("Quiet, and nothing said before it has listened");
    fresh();
    run(4, [](int, int) { return 0; });
    ck("still listening at four sweeps", verdict().kind == Kind::LISTENING);
    run(40, [](int, int) { return 0; });
    ck("then quiet", verdict().kind == Kind::QUIET);

    suite("One busy WiFi channel");
    fresh();
    run(120, [](int b, int s) { return in(b, 2453, 2471) && s % 2 ? 100 : 0; });
    ck("busy", verdict().kind == Kind::BUSY);
    ck("on channel 11", verdict().busyCh == 11);
    ck("about half the time", verdict().busyPct > 40 && verdict().busyPct < 60);
    ck("1 or 6 is the better pick", verdict().bestCh != 11);

    suite("Two level channels do not swap places");
    fresh();
    run(200, [](int b, int s) { return (in(b, 2403, 2421) && s % 8 == 0) || (in(b, 2453, 2471) && s % 8 == 4) ? 100 : 0; });
    { const int was = verdict().busyCh; int swaps = 0;
      for (int i = 0; i < 200; i++) { run(1, [i](int b, int) { return (in(b, 2403, 2421) && i % 8 == 0) || (in(b, 2453, 2471) && i % 8 == 4) ? 100 : 0; }); swaps += verdict().busyCh != was; }
      ck("the name holds still", swaps == 0); }
    ck("and it is 1 or 11", verdict().busyCh == 1 || verdict().busyCh == 11);

    suite("The hops cover the band once each");
    ck("edges", HOP_AT[0] == 0 && HOP_AT[HOPS] == BINS);
    for (int h = 0; h < HOPS; h++) ck("a hop fits its buffer, and its 25 MHz", hopBins(h) <= HOP_MAX &&
        HOP_AT[h] >= mhzBin(2407 + 5 * HOP_CHANNEL[h]) - 80 && HOP_AT[h + 1] <= (2407 + 5 * HOP_CHANNEL[h] - 2402) * 64 / 10 + 80);

    suite("Flat-out WiFi is still WiFi");
    fresh();
    run(400, [](int b, int) { return in(b, 2428, 2446) ? 88 : 0; });
    ck("88% is busy, not non-stop", verdict().kind == Kind::BUSY && verdict().busyCh == 6);

    suite("An analog camera never stops");
    fresh();
    run(60, [](int b, int) { return in(b, 2411, 2418) ? 100 : 0; });
    ck("not called in the first seconds", verdict().kind != Kind::STEADY);
    run(300, [](int b, int) { return in(b, 2411, 2418) ? 100 : 0; });
    ck("called after eight", verdict().kind == Kind::STEADY);
    ck("and placed", verdict().mhz >= 2413 && verdict().mhz <= 2416);
    run(200, [](int, int) { return 0; });
    ck("gone when it stops", verdict().kind == Kind::QUIET);

    suite("The board's own thin line is not a camera");
    fresh();
    run(500, [](int b, int) { return b >= mhzBin(2448) - 1 && b <= mhzBin(2448) + 2 ? 100 : 0; });
    ck("no alarm", verdict().kind != Kind::STEADY);

    suite("Bluetooth hopping is not an alarm");
    fresh();
    run(400, [](int b, int s) { const int at = (s * 137) % BINS; return b >= at && b < at + 8 ? 100 : 0; });
    ck("quiet or a little busy", verdict().kind == Kind::QUIET || (verdict().kind == Kind::BUSY && verdict().busyPct < 10));

    suite("A jammer across the band");
    fresh();
    run(200, [](int, int) { return 100; });
    ck("flooded", verdict().kind == Kind::FLOODED);

    suite("Who is on the band");
    struct { const char* what; const char* want; const char* never; } CASE[] = {
        { "a house",    "WIFI ON CH 1,WIFI ON CH 6,WIFI ON CH 11,BLUETOOTH", "ANALOG CAMERA,MICROWAVE,JAMMER,SMART HOME GEAR" },
        { "a camera",   "ANALOG CAMERA,WIFI ON CH 11,BLUETOOTH", "MICROWAVE,JAMMER,SMART HOME GEAR" },
        { "an oven",    "MICROWAVE,WIFI ON CH 1,WIFI ON CH 6,BLUETOOTH", "ANALOG CAMERA,JAMMER,WIFI ON CH 7,WIFI ON CH 8" },
        { "a jammer",   "JAMMER", "ANALOG CAMERA,MICROWAVE" },
        { "an empty room", "", "ANALOG CAMERA,MICROWAVE,JAMMER,BLUETOOTH,SMART HOME GEAR,WIFI ON CH 1,WIFI ON CH 6,WIFI ON CH 11" },
        { "a bulb",     "SMART HOME GEAR", "ANALOG CAMERA,MICROWAVE,JAMMER,BLUETOOTH" } };
    for (int c = 0; c < 6; c++) for (unsigned seed = 1; seed <= 12; seed++) {
        namespace SS = SpectrumSigs;
        fresh(); SS::reset(); srand(seed);
        static uint8_t L[BINS], H[BINS];
        auto P = [](int p) { return rand() % 100 < p; };
        auto hump = [&](int from10, int to10, int lv) { for (int b = (from10 - 24020) * 64 / 100; b <= (to10 - 24020) * 64 / 100; b++) if (b >= 0 && b < BINS) { const int v = lv + rand() % 9 - 4; if (v > L[b]) { L[b] = (uint8_t)v; H[b] = 16; } } };
        for (int i = 0; i < 700; i++, now += 60) {
            memset(L, 0, BINS); memset(H, 0, BINS);
            if (c < 4) {
                if (P(24)) hump(24040, 24200, 40);
                if (P(12)) hump(24290, 24450, 34);
                if (P(55)) hump(24540, 24700, 70);
                for (int k = 0; k < 3; k++) if (P(50)) { const int m = 24030 + 10 * (rand() % 77); hump(m - 5, m + 5, 44); }
            }
            if (c == 5 && P(6)) hump(24740, 24760, 40);
            if (c == 1) hump(24280, 24360, 70);
            if (c == 2 && P(55)) { const int m = 24500 + 10 * (rand() % 16); hump(m - 60, m + 60, 60); }
            if (c == 3) for (int b = 0; b < BINS; b++) { L[b] = 60; H[b] = 16; }
            for (int h = 0; h < HOPS; h++) feed(h, L + HOP_AT[h], H + HOP_AT[h], 16);
            endSweep(now); SS::endSweep(now);
        }
        std::string got;
        for (int i = 0; i < SS::count(); i++) { char n[24]; SS::name(SS::at(i), n, sizeof n); got += n; got += ","; }
        auto each = [&](const char* list, bool there) {
            std::string s = list; size_t p = 0;
            while (p < s.size()) { size_t e = s.find(',', p); if (e == std::string::npos) e = s.size(); const std::string w = s.substr(p, e - p) + ","; char say[160]; snprintf(say, sizeof say, "%s (%u): %s %s [%s]", CASE[c].what, seed, there ? "hears" : "no", w.c_str(), got.c_str()); ck(say, (("," + got).find("," + w) != std::string::npos) == there); p = e + 1; }
        };
        each(CASE[c].want, true); each(CASE[c].never, false);
        for (int i = 0; i < SS::count(); i++) for (int j = 0; j < i; j++) if (SS::at(i).kind == SS::Kind::WIFI && SS::at(j).kind == SS::Kind::WIFI && abs(SS::at(i).ch - SS::at(j).ch) < 4) ck("one name for one WiFi signal", false);
        for (int i = 0; i < SS::count(); i++) { const auto& q = SS::at(i); if (q.altPct[0] >= q.sure || SS::find(SS::key(q)) != i) ck("surer of its name than of any other, and found by its key", false); }
    }

    suite("The same signal, a little to one side");
    { SpectrumSigs::Sig a = {}, b = {}; a.kind = b.kind = SpectrumSigs::Kind::WIFI; a.ch = 6; b.ch = 7;
      ck("WiFi on 6 and 7 is one", SpectrumSigs::same(SpectrumSigs::key(a), SpectrumSigs::key(b)));
      b.ch = 11; ck("6 and 11 are two", !SpectrumSigs::same(SpectrumSigs::key(a), SpectrumSigs::key(b)));
      b = a; b.kind = SpectrumSigs::Kind::CAMERA; b.mhz = 2437; ck("a camera is not a WiFi", !SpectrumSigs::same(SpectrumSigs::key(a), SpectrumSigs::key(b))); }

    suite("The sums in whole numbers agree with the decimal ones");
    {
        static SpectrumFix::Tables t; SpectrumFix::prepare(t);
        const double PI2 = 6.283185307179586; const int N = SpectrumFix::N;
        double worst = 0, worstLoud = 0; srand(5);
        // Noise as quiet as the receiver's own, up to a signal that fills it.
        for (int round = 0; round < 48; round++) {
            const double loud = round < 16 ? 5 : round < 32 ? 60 : 505, f1 = rand() % 256 + (rand() % 100) / 100.0;
            int si[N], sq[N]; int32_t re[N], im[N];
            for (int i = 0; i < N; i++) {
                const double a = PI2 * f1 * i / N, n = round < 16 ? 1 : 0.02;
                si[i] = (int)lround(loud * (1 - n) * cos(a) * (round < 16 ? 0 : 1) + loud * n * (rand() % 2001 - 1000) / 1000.0);
                sq[i] = (int)lround(loud * (1 - n) * sin(a) * (round < 16 ? 0 : 1) + loud * n * (rand() % 2001 - 1000) / 1000.0);
                re[t.rev[i]] = SpectrumFix::point(t, i, si[i]); im[t.rev[i]] = SpectrumFix::point(t, i, sq[i]);
            }
            SpectrumFix::fft(t, re, im);
            for (int k = 0; k < N; k++) {
                double x = 0, y = 0;
                for (int i = 0; i < N; i++) { const double w = 0.5 - 0.5 * cos(PI2 * i / (N - 1)), c = cos(PI2 * k * i / N), s = -sin(PI2 * k * i / N); x += w * (si[i] * c - sq[i] * s); y += w * (si[i] * s + sq[i] * c); }
                const double want = 10 * log10(x * x + y * y + 1), got = SpectrumFix::db(t, SpectrumFix::power(re[k], im[k])) / 256.0;
                // From 11 dB under the quiet floor; beside something loud, to 55 dB under that.
                if (want > 27 && want > 20 * log10(loud * 128) - 55) worst = fmax(worst, fabs(got - want));
                if (want > 60) worstLoud = fmax(worstLoud, fabs(got - want));
            }
        }
        ck("within a tenth of a decibel from the floor up", worst < 0.1);
        ck("and closer still for anything loud", worstLoud < 0.03);
        bool round = true;
        for (int q = 20 * 256; q < 96 * 256; q += 7) if (abs(SpectrumFix::db(t, SpectrumFix::back(t, q)) - q) > (q < 27 * 256 ? 45 : q < 40 * 256 ? 9 : 2)) round = false;
        ck("there and back again", round);
        ck("nothing at all is no signal", SpectrumFix::back(t, 0) == 0 && SpectrumFix::db(t, 0) == SpectrumFix::QUARTER);
    }

    suite("Out of range input is ignored");
    uint8_t z[HOP_MAX] = { 0 };
    feed(-1, z, z, 16); feed(HOPS, z, z, 16); feed(0, z, z, 0);
    ck("channel 0 and 14", channelPct(0) == 0 && channelPct(14) == 0);
    ck("bin -1 and past the end", busyPct(-1) == 0 && busyPct(BINS) == 0);
    return report();
}
