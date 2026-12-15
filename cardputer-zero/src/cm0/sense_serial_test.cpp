// sense_serial_test -- the HUMAN SENSING radio's line protocol
// (sense_serial.cpp): the resyncing line splitter and the feed's
// NoDevice/Live/Stale/Lost state machine, driven by
// cm0::senseFeedTestInject() + cm0::senseFeedTick() on a virtual now. No device: this
// never calls senseFeedPreopen() (the bench's radio is live on
// /dev/ttyACM0, and opening it here would race the real feed), and the page
// functions live in main_linux.cpp -- so this links only sense_serial.o.
//
//   make test
//
// The corpus lines come from a live AtomS3 capture (sense-s3/, 10 Hz on USB
// CDC) and the expected values are derived by hand from the contract's
// resync rules: a record that fails to parse is retried from its next '$'
// (a resync), a '$'-less remainder is counted bad, an accepted or recognized
// record ($S, $T, $I, $V, '#' note) beats the heartbeat, and a blank line
// does not.
//
//   ./build/sense_serial_test --replay capture.txt
//
// feeds the captured bytes through the same intake the live feed uses
// (one '\n'-terminated line per tick, 100 ms apart), then asserts at least one
// report parsed, that the feed accepted exactly the records an independent
// oracle (the firmware's own senseParseLine/senseParseTarget re-run over the
// raw bytes) accepts, that the final live report is the file's last complete
// $S (no stuck partial line shadowing it), and that a sentinel $S fed right
// after parses cleanly. Prints
//
//   reports=N targets=N ignored=N bad=N resync=N
//
// for the whole stream. The QA gate replays a fresh live capture here.

#include "sense_serial.h"

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static int g_checks = 0, g_failures = 0;
#define CHECK(cond, what) do { g_checks++; if (cond) std::printf("ok  : %s\n", what); \
    else { g_failures++; std::printf("FAIL: %s\n", what); } } while (0)

// ------------------------------------------------------------------ the corpus
//
// Newline-terminated, exactly as the capture carries them.

static const char* L_S17        = "$S,1898597,33,4,72,4,2,-39,87,100,4,2,21,19,22,121,0,1\n";
static const char* L_RECOVER    = "$S,1905000,25,2,71,4,2,-38,88,100,4,2,18,20,23,110,0,1\n";
static const char* L_S16_STILL  = "$S,1898700,12,2,65,4,2,-41,80,100,4,2,15,17,20,95,0\n";
static const char* L_S16_MOTION = "$S,1898800,88,4,70,4,2,-40,90,100,4,2,30,22,25,200,0\n";
static const char* L_T          = "$T,0,7CD449,-39,12,79,100,90\n";
static const char* L_TRUNC      = "$S,1903439,43,4,66,4,2,-39,87,100,4,2,3\n";
static const char* L_CONCAT     = "$S,1903439,43,4,66,4,2,-39,87,100,4,2,3$S,1903540,43,4,66,4,2,-39,87,100,4,2,32,50,40,290,0,1\n";
static const char* L_TCONCAT    = "$T,0,7CD4,$S,1901522,32,3,78,4,2,-39,87,100,4,2,16,21,12,250,0,1\n";
static const char* L_V          = "$V,1900100,1234,-567,40,55\n";
static const char* L_I          = "$I,2.0.1,AA:BB:CC:DD:EE:FF,2,4,MyNet,123456\n";
static const char* L_NOTE       = "# s3 heapI (1900125) sense: ok\n";
static const char* L_BLANK      = "\n";
static const char* L_GARBAGE    = "2,16,21,12,64,0,1\n";
static const char* L_BADDOLLAR    = "$# s3 the ap 2578922 (min 2)\n";
static const char* L_BADDOLLAR_GLUE = "$#xx$S,1903640,43,4,66,4,2,-39,87,100,4,2,32,50,40,290,0,1\n";

static void feedLine(const char* line, uint32_t now) {
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(line), std::strlen(line));
    cm0::senseFeedTick(now);
}

static bool reportEq(const SenseReport& a, const SenseReport& b) {
    return a.upMs == b.upMs && a.score == b.score && a.state == b.state &&
           a.rate == b.rate && a.chan == b.chan && a.band == b.band &&
           a.rssi == b.rssi && a.rel == b.rel && a.cal == b.cal &&
           a.targets == b.targets && a.mode == b.mode && a.amp == b.amp &&
           a.phase == b.phase && a.corr == b.corr && a.live == b.live &&
           a.drop == b.drop && a.presence == b.presence;
}

static bool targetEq(const SenseTarget& a, const SenseTarget& b) {
    return a.idx == b.idx && a.tag == b.tag && a.rssi == b.rssi &&
           a.rate == b.rate && a.score == b.score && a.cal == b.cal && a.rel == b.rel;
}

static void runCorpus() {
    // Boot: no device, never heard.
    cm0::senseFeedTick(0);
    CHECK(cm0::senseScreenState(0) == cm0::SenseScreenState::NoDevice, "boot: NoDevice");
    CHECK(cm0::senseFeedAgeMs(0) == UINT32_MAX, "boot: never heard (age UINT32_MAX)");
    CHECK(cm0::senseFeedPath()[0] == '\0' && !cm0::senseFeedPresent(), "boot: no port");
    const SenseReport zero = {};
    CHECK(reportEq(cm0::senseFeedReport(), zero), "boot: report zeroed");

    // NoDevice -> Live: the 17-field $S, all fields exact.
    feedLine(L_S17, 100);
    const SenseReport& r = cm0::senseFeedReport();
    CHECK(r.upMs == 1898597 && r.score == 33 && r.state == SENSE_STATE_MOTION &&
          r.rate == 72 && r.chan == 4 && r.band == 2 && r.rssi == -39 &&
          r.rel == 87 && r.cal == 100 && r.targets == 4 && r.mode == SENSE_MODE_STA &&
          r.amp == 21 && r.phase == 19 && r.corr == 22 && r.live == 121 &&
          r.drop == 0 && r.presence, "17-field $S: all 17 fields exact");
    CHECK(cm0::senseScreenState(100) == cm0::SenseScreenState::Live, "first line: Live");
    CHECK(cm0::senseFeedFresh(100) && cm0::senseFeedAgeMs(100) == 0, "first line: fresh, age 0");

    // Live -> Stale after 2.2 s of silence, -> Lost after 5.2 s.
    cm0::senseFeedTick(2300);
    CHECK(cm0::senseFeedAgeMs(2300) == 2200, "silence 2.2 s: age 2200");
    CHECK(cm0::senseScreenState(2300) == cm0::SenseScreenState::Stale, "silence 2.2 s: Stale");
    CHECK(!cm0::senseFeedFresh(2300), "silence 2.2 s: not fresh");
    cm0::senseFeedTick(5300);
    CHECK(cm0::senseFeedAgeMs(5300) == 5200, "silence 5.2 s: age 5200");
    CHECK(cm0::senseScreenState(5300) == cm0::SenseScreenState::Lost, "silence 5.2 s: Lost");

    // Lost -> Live: a line again.
    feedLine(L_RECOVER, 5400);
    CHECK(cm0::senseFeedAgeMs(5400) == 0, "line again: age 0");
    CHECK(cm0::senseScreenState(5400) == cm0::SenseScreenState::Live, "line again: Live");
    const SenseReport& rec = cm0::senseFeedReport();
    CHECK(rec.upMs == 1905000 && rec.score == 25 && rec.state == SENSE_STATE_STILL &&
          rec.rate == 71 && rec.live == 110 && rec.presence, "recovery $S: fields exact");

    // The 16-field $S (pres absent on radios before 2026-11-07): pres is derived from state.
    feedLine(L_S16_STILL, 5500);
    CHECK(cm0::senseFeedAgeMs(5500) == 0, "16-field $S (STILL): accepted, heartbeat");
    CHECK(cm0::senseFeedReport().state == SENSE_STATE_STILL &&
          cm0::senseFeedReport().upMs == 1898700 && !cm0::senseFeedReport().presence,
          "16-field $S (STILL): pres derived false");
    feedLine(L_S16_MOTION, 5600);
    CHECK(cm0::senseFeedReport().state == SENSE_STATE_MOTION &&
          cm0::senseFeedReport().upMs == 1898800 && cm0::senseFeedReport().presence,
          "16-field $S (MOTION): pres derived true");

    // $T with a 6-hex-digit tag: truncated to the low 16 bits (spec).
    feedLine(L_T, 5700);
    SenseTarget t0;
    CHECK(cm0::senseFeedTarget(0, t0) && t0.idx == 0 && t0.tag == 0xD449 &&
          t0.rssi == -39 && t0.rate == 12 && t0.score == 79 && t0.cal == 100 &&
          t0.rel == 90, "$T: idx 0, tag 0x7CD449 truncated to 0xD449, rest exact");
    CHECK(cm0::senseFeedReport().upMs == 1898800, "$T: the report is untouched");

    cm0::senseFeedTick(5800);
    CHECK(cm0::senseFeedAgeMs(5800) == 100, "idle tick: age 100");

    // Truncated $S: parses 12 fields, fails, no '$' to resync to -> bad.
    // Observable consequence: no heartbeat, no state change.
    feedLine(L_TRUNC, 5900);
    CHECK(cm0::senseFeedAgeMs(5900) == 200, "truncated $S: no heartbeat (age stays 200)");
    CHECK(cm0::senseFeedReport().upMs == 1898800, "truncated $S: not a report");
    CHECK(cm0::senseScreenState(5900) == cm0::SenseScreenState::Live, "truncated $S: state unchanged (Live)");

    // Records glued without their newline (the CDC replug glitch): the
    // first half fails, the splitter resyncs to the next '$'.
    feedLine(L_CONCAT, 6100);
    CHECK(cm0::senseFeedAgeMs(6100) == 0, "glued $S+$S: heartbeat from the good record");
    const SenseReport& cc = cm0::senseFeedReport();
    CHECK(cc.upMs == 1903540 && cc.score == 43 && cc.state == SENSE_STATE_MOTION &&
          cc.rate == 66 && cc.chan == 4 && cc.band == 2 && cc.rssi == -39 &&
          cc.rel == 87 && cc.cal == 100 && cc.targets == 4 && cc.mode == SENSE_MODE_STA &&
          cc.amp == 32 && cc.phase == 50 && cc.corr == 40 && cc.live == 290 &&
          cc.drop == 0 && cc.presence, "glued $S+$S: resynced, the full record parsed");

    // A failed $T glued to a $S: resync to the $S; the slot keeps its value.
    feedLine(L_TCONCAT, 6200);
    CHECK(cm0::senseFeedAgeMs(6200) == 0, "glued $T+$S: heartbeat");
    const SenseReport& tc = cm0::senseFeedReport();
    CHECK(tc.upMs == 1901522 && tc.score == 32 && tc.state == SENSE_STATE_POSSIBLE &&
          tc.rate == 78 && tc.live == 250 && tc.presence, "glued $T+$S: resynced to the $S");
    SenseTarget t0b;
    CHECK(cm0::senseFeedTarget(0, t0b) && targetEq(t0b, t0), "glued $T+$S: slot 0 unchanged");

    // $V / $I / '#' note: recognized and ignored -- a heartbeat, no report.
    feedLine(L_V, 6300);
    CHECK(cm0::senseFeedAgeMs(6300) == 0 && cm0::senseFeedReport().upMs == 1901522,
          "$V: ignored, heartbeat");
    feedLine(L_I, 6400);
    CHECK(cm0::senseFeedAgeMs(6400) == 0 && cm0::senseFeedReport().upMs == 1901522,
          "$I: ignored, heartbeat");
    feedLine(L_NOTE, 6500);
    CHECK(cm0::senseFeedAgeMs(6500) == 0 && cm0::senseFeedReport().upMs == 1901522,
          "# note: ignored, heartbeat");

    // Blank line: ignored, and (per the grammar) no heartbeat.
    feedLine(L_BLANK, 6600);
    CHECK(cm0::senseFeedAgeMs(6600) == 100, "blank line: no heartbeat (age 100)");

    // Pure garbage: bad, no heartbeat, no state change.
    feedLine(L_GARBAGE, 6700);
    CHECK(cm0::senseFeedAgeMs(6700) == 200, "garbage: no heartbeat (age 200)");
    CHECK(cm0::senseFeedReport().upMs == 1901522, "garbage: report unchanged");
    CHECK(cm0::senseScreenState(6700) == cm0::SenseScreenState::Live, "garbage: state unchanged (Live)");

    // A record starting with a bare '$' (the 2026-11-30 live freeze: an
    // interleaved '$' + '# note' burst): the resync skips the bad '$' -- the
    // next '$', never the same pointer. No heartbeat, no state change.
    feedLine(L_BADDOLLAR, 6800);
    CHECK(cm0::senseFeedAgeMs(6800) == 300, "bad-$ record: no heartbeat (age 300)");
    CHECK(cm0::senseFeedReport().upMs == 1901522, "bad-$ record: report unchanged");
    CHECK(cm0::senseScreenState(6800) == cm0::SenseScreenState::Live,
          "bad-$ record: state unchanged (Live)");

    // A bad '$' glued in front of a good record: resync lands on the good one.
    feedLine(L_BADDOLLAR_GLUE, 6900);
    CHECK(cm0::senseFeedAgeMs(6900) == 0 && cm0::senseFeedReport().upMs == 1903640,
          "bad-$ + $S glued: resynced to the good record");

    // The slots never heard are empty, and sending with no port is a no-op.
    SenseTarget none;
    CHECK(!cm0::senseFeedTarget(1, none) && !cm0::senseFeedTarget(2, none) &&
          !cm0::senseFeedTarget(3, none), "targets: slots 1-3 empty");
    cm0::senseFeedSend("cal\n");
    CHECK(!cm0::senseFeedPresent() && cm0::senseFeedPath()[0] == '\0',
          "senseFeedSend with no port: no-op, still no port");
}

// ---------------------------------------------------- the replay's byte oracle
//
// A second, independent implementation of the contract's resync rules, run
// over the raw bytes with the firmware's own parsers for validity. The feed
//'s splitter is a separate implementation of the same rules; --replay feeds
// both and cross-checks the feed's observable behaviour (the live report, the
// target slots, the heartbeat time) against the oracle's counts.

struct ReplayCounts {
    int reports = 0, targets = 0, ignored = 0, bad = 0, resync = 0;
    bool lastReport = false;
    SenseReport finalReport{};
    bool targetSeen[4] = { false, false, false, false };
    SenseTarget finalTarget[4] = {};
    uint32_t lastHbNow = 0;       // 0: no heartbeat yet (now starts at 100)
};

static std::string oracleAcc;     // the oracle's line accumulator

static const char* findDollar(const char* p, size_t len) {
    for (size_t i = 0; i < len; i++)
        if (p[i] == '$') return p + i;
    return nullptr;
}

static void oracleRecord(const std::string& rec, uint32_t now, ReplayCounts& c) {
    const char* base = rec.data();
    const char* p = base;
    size_t len = rec.size();
    for (;;) {
        if (len >= 2 && p[0] == '$' && p[1] == 'S') {
            SenseReport r;
            if (senseParseLine(p, r)) {
                c.reports++;
                c.lastReport = true;
                c.finalReport = r;
                c.lastHbNow = now;
                return;
            }
            const char* nx = findDollar(p + 1, len - 1);
            if (!nx) { c.bad++; return; }
            c.resync++;
            p = nx; len = (size_t)(base + len - nx);
            continue;
        }
        if (len >= 2 && p[0] == '$' && p[1] == 'T') {
            SenseTarget t;
            if (senseParseTarget(p, t)) {
                c.targets++;
                c.targetSeen[t.idx] = true;
                c.finalTarget[t.idx] = t;
                c.lastHbNow = now;
                return;
            }
            const char* nx = findDollar(p + 1, len - 1);
            if (!nx) { c.bad++; return; }
            c.resync++;
            p = nx; len = (size_t)(base + len - nx);
            continue;
        }
        if (len >= 2 && p[0] == '$' && (p[1] == 'I' || p[1] == 'V')) {
            c.ignored++;
            c.lastHbNow = now;
            return;
        }
        if (len > 0 && p[0] == '#') {
            const char* nx = findDollar(p + 1, len - 1);
            if (nx) { p = nx; len = (size_t)(base + len - nx); continue; }
            c.ignored++;
            c.lastHbNow = now;
            return;
        }
        if (len == 0) return;      // empty record: ignored, no heartbeat
        const char* nx = findDollar(p + 1, len - 1);
        if (nx) { p = nx; len = (size_t)(base + len - nx); continue; }
        c.bad++;                   // pure garbage: counted, dropped
        return;
    }
}

static void oracleFeed(const uint8_t* data, size_t n, uint32_t now, ReplayCounts& c) {
    for (size_t i = 0; i < n; i++) {
        uint8_t b = data[i];
        if (b == '\r') continue;                       // dropped, never in a record
        if (b == '\n') {
            oracleRecord(oracleAcc, now, c);
            oracleAcc.clear();
        } else if (oracleAcc.size() < SENSE_BUF_MAX) {
            oracleAcc.push_back((char)b);
        } else {
            oracleAcc.clear();                          // full, no newline: discard
            c.bad++;
        }
    }
}

static void runReplay(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        g_failures++;
        std::printf("FAIL: cannot open replay file: %s\n", path);
        return;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)),
                              std::istreambuf_iterator<char>());
    std::printf("replay: %s (%zu bytes)\n", path, data.size());

    const uint32_t STEP = 100;       // virtual ms between intakes
    ReplayCounts c;
    uint32_t now = 100;              // now==0 means "never heard" in the feed
    uint32_t lastTickNow = 0;
    SenseReport lastLive{};          // zeroed: matches the feed's boot report
    int feedReports = 0;
    std::string chunk;

    // Feed one '\n'-terminated line per tick (a fixed per-line cadence), so
    // every accept is observed at a sample: a new accepted $S always changes
    // the report (upMs advances in a live capture), and the fingerprint
    // transitions count the feed's parses exactly.
    for (size_t i = 0; i <= data.size(); i++) {
        if (i < data.size()) chunk.push_back((char)data[i]);
        if (i == data.size() || data[i] == '\n') {
            if (chunk.empty()) continue;
            cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(chunk.data()), chunk.size());
            cm0::senseFeedTick(now);
            lastTickNow = now;
            oracleFeed(reinterpret_cast<const uint8_t*>(chunk.data()), chunk.size(), now, c);

            const SenseReport& r = cm0::senseFeedReport();
            if (!reportEq(r, lastLive)) { feedReports++; lastLive = r; }
            chunk.clear();
            now += STEP;
        }
    }
    const uint32_t finalNow = lastTickNow;

    CHECK(c.reports >= 1, "replay: at least one $S parsed");
    CHECK(feedReports == c.reports,
          "replay: the feed accepted exactly the oracle's $S records");
    if (c.lastReport)
        CHECK(reportEq(cm0::senseFeedReport(), c.finalReport),
              "replay: final report is the file's last complete $S");
    for (int s = 0; s < 4; s++) {
        char msg[64];
        SenseTarget t;
        std::snprintf(msg, sizeof msg, "replay: target slot %d present as the oracle saw it", s);
        CHECK(cm0::senseFeedTarget((uint8_t)s, t) == c.targetSeen[s], msg);
        if (c.targetSeen[s]) {
            std::snprintf(msg, sizeof msg, "replay: target slot %d holds the last $T", s);
            CHECK(targetEq(t, c.finalTarget[s]), msg);
        }
    }
    if (c.lastHbNow)
        CHECK(cm0::senseFeedAgeMs(finalNow) == finalNow - c.lastHbNow,
              "replay: last heartbeat time exact");

    // Buffer drain: a capture ending in '\n' must leave the accumulator
    // empty, and a sentinel fed right after must parse cleanly (a stuck
    // partial line would be flushed by the sentinel's leading newline and
    // could not shadow it).
    const size_t residual = oracleAcc.size();
    if (!data.empty() && data.back() == '\n')
        CHECK(residual == 0, "replay: capture ends with a newline, accumulator drained");
    static const char SENTINEL[] =
        "\n$S,4294900000,7,2,60,4,2,-44,84,100,4,2,24,21,27,150,0,1\n";
    cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(SENTINEL), std::strlen(SENTINEL));
    cm0::senseFeedTick(finalNow + 1000);
    const SenseReport& sen = cm0::senseFeedReport();
    CHECK(sen.upMs == 4294900000u && sen.score == 7 &&
          sen.state == SENSE_STATE_STILL && sen.live == 150 && sen.presence,
          "replay: sentinel $S parses after the drain");

    std::printf("reports=%d targets=%d ignored=%d bad=%d resync=%d\n",
                c.reports, c.targets, c.ignored, c.bad, c.resync);
    std::printf("feed: reports=%d residual=%zu bytes=%zu\n",
                feedReports, residual, data.size());
}

int main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "--replay") == 0) {
        runReplay(argv[2]);
    } else if (argc > 1) {
        std::printf("usage: sense_serial_test [--replay <capture-file>]\n");
        return 2;
    } else {
        runCorpus();
    }
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
