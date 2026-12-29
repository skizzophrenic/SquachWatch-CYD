// DSQWatch PC emulator — render harness.
//
// Builds the project's real UI code (theme.cpp, ui_*.cpp)
// natively and renders a chosen screen to a PNG, so layout and sizing
// work doesn't need a 45-second build + flash + squint-at-the-device
// cycle.
//
//   ./squachsim clear out.png
//   ./squachsim alert out.png
//   ./squachsim clear out.png --frames 120
//
// What this is NOT: the detection engine behind it is a stand-in with
// no radios (see detection_sim.cpp), so this shows how screens render,
// not whether the real matching logic works.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <TFT_eSPI.h>
#include "theme.h"
#include "serious.h"
#include "sd_save.h"
#include "settings.h"
#include "detection.h"
#include "detection_info.h"
#include "info_card.h"
#include "ui_clear.h"
#include "ui_log.h"
#include "ui_alert.h"
#include "ui_settings.h"
#include "sim_detections.h"
#include "sim_remote_id.h"
#include "trail.h"
#include "places.h"   // simMakeDetection(), for --alert on a kind the seeds lack
#include "ui_hunt.h"
extern bool g_simHuntFeed;   // detection_sim.cpp
extern float g_simHuntAt, g_simHuntRate;
#include "ui_rawscan.h"
#include "page_ui.h"
#include "regulars.h"
#include "blackbox.h"
#include "ignore_list.h"
#include "ui_colorcheck.h"
#include "ui_diagnostics.h"
#include "ui_zone.h"
#include "clock.h"
#include "ui_boot.h"
#include "ui_detfilter.h"
#include "ui_ignorelist.h"
#include "ui_watchlist.h"
#include "ui_notice.h"
#include "ui_busy.h"
#include "ui_light.h"
#include "ui_keyboard.h"
#include "ui_myalerts.h"
#include "my_alerts.h"
#include "png_writer.h"
#include "touch_cal.h"

// A few plausible log entries so screens have something real to draw --
// counters, LOG rows, an ALERT target. Seeded through the engine's own
// public postBle() so it goes through the same pushLog() path the real
// firmware uses.
// SQUACHSIM_DAY=1: a day's worth, for pictures of the LOG. Set SQUACHSIM_T0 and
// SQUACHSIM_EPOCH with it, or none of it can be hours ago.
static void seedDay(DetectionEngine& eng) {
    struct S { DetectionType ty; const char* v; const char* n; int8_t r; int first, last; uint8_t stops; int8_t slope; };   // minutes ago; last < 0: here now
    static const S A[] = {
        { DetectionType::AIRTAG, "Apple", "AirTag", -52, 190, -1, 4, 6 }, { DetectionType::RING, "Amazon", "Ring Doorbell", -66, 540, -1, 0, 0 },
        { DetectionType::FLOCK, "Flock", "Flock Safety", -68, 6, -1, 0, 5 }, { DetectionType::HACKER, "nyanBOX", "nyanBOX LV 7", -59, 9, -1, 0, 4 },
        { DetectionType::META, "Meta", "Ray-Ban Meta", -73, 4, -1, 0, -5 }, { DetectionType::IBEACON, "iBeacon", "B9407F 10.42", -61, 125, -1, 0, 1 },
        { DetectionType::SAMSUNG_TAG, "Samsung", "SmartTag2", -58, 41, 22, 0, 0 }, { DetectionType::HACKER, "Flipper", "Flipper Ozzyx", -49, 75, 48, 0, 0 },
        { DetectionType::TILE, "Tile", "Tile Mate", -81, 160, 112, 0, 0 }, { DetectionType::DRONE, "DroneID", "SIMDRONE-0001", -71, 205, 186, 0, 0 },
        { DetectionType::AXON, "Axon", "Axon Body 4", -64, 338, 331, 0, 0 }, { DetectionType::FLOCK, "Flock", "Flock Safety", -77, 452, 446, 0, 0 } };
    const char* t0 = getenv("SQUACHSIM_T0");
    const uint32_t now = t0 ? (uint32_t)strtoul(t0, nullptr, 10) : millis();
    for (int i = (int)(sizeof A / sizeof *A) - 1; i >= 0; i--) {
        Detection d{};
        for (int b = 0; b < 6; b++) d.mac[b] = (uint8_t)(0x10 * (i + 1) + b);
        d.rssi = A[i].r; d.type = A[i].ty; d.conf = confidenceFor(A[i].ty); d.vendor = A[i].v; snprintf(d.name, sizeof d.name, "%s", A[i].n);
        d.firstSeen = now - A[i].first * 60000u; d.lastSeen = A[i].last < 0 ? now - 900 : now - A[i].last * 60000u;
        d.active = A[i].last < 0; d.hits = (uint16_t)(3 + i * 7); d.stops = A[i].stops; d.prevRssi = (int8_t)(d.rssi - A[i].slope);
        static const int8_t W[12] = { 0, 3, -2, 1, 4, -1, 2, -3, 1, 3, -1, 0 };
        for (int k = 0; k < Detection::SPARK_N; k++) d.spark[k] = (int8_t)(d.rssi - A[i].slope * (Detection::SPARK_N - 1 - k) / 3 + W[(k + i * 5) % 12]);
        d.sparkHead = 0; d.sparkCount = Detection::SPARK_N;
        eng.postBle(d);
        if (A[i].ty == DetectionType::RING) for (uint32_t q = 20000; q < 20009; q++) Regulars::noteOnDay(d.mac, d.type, q);
        if (A[i].ty == DetectionType::IBEACON) { IgnoreList::begin(); IgnoreList::add(d.mac, d.type); }
    }
}
// ...and the days before it, in the black box. _DAY=n: n more than the eight.
static void seedKept(uint32_t epoch, int more) {
    static const struct { DetectionType t; int8_t r; const char* n; int h; } O[] = {
        { DetectionType::META, -74, "Ray-Ban Meta", 24 * 9 + 2 }, { DetectionType::DRONE, -70, "", 24 * 3 + 5 }, { DetectionType::HACKER, -60, "Old Flipper", 24 * 2 + 3 },
        { DetectionType::AXON, -71, "Axon Body 4", 24 * 2 + 1 }, { DetectionType::TILE, -80, "Tile Mate", 30 }, { DetectionType::RING, -69, "Ring Doorbell", 27 },
        { DetectionType::AIRTAG, -77, "AirTag", 22 }, { DetectionType::FLOCK, -72, "Flock Safety", 20 } };
    const int all = (int)(sizeof O / sizeof *O);
    for (int k = 0; k < all + more; k++) {
        const auto& o = O[k < more ? k % all : k - more];
        Clock::setEpoch(epoch - (k < more ? 24 * 10 : o.h) * 3600u - (k < more ? (more - k) * 5400u : (uint32_t)k * 660u));
        Detection old{};
        for (int b = 0; b < 6; b++) old.mac[b] = (uint8_t)(0xA0 + (k + 1) * 8 + b);
        old.mac[0] = (uint8_t)(k >> 8); old.mac[1] = (uint8_t)k;
        old.type = o.t; old.rssi = o.r; old.hits = 4; snprintf(old.name, sizeof old.name, "%s", o.n);
        BlackBox::noteDetection(old, false);
    }
    Clock::setEpoch(epoch);
}
// SQUACHSIM_HAND="40:120,200;60:300,90-300,20,8": a finger on LOG or SCAN. At
// frame 40, a tap; at 60, a drag from one place to another over 8 frames.
// Whatever it opens or leaves for is printed, not done.
static void simHand(TFT_eSprite& f, DetectionEngine& eng, bool scan, bool ble, uint32_t t) {
    static int n = 0; static bool was = false; n++;
    bool on = false; int x = 0, y = 0;
    for (const char* p = getenv("SQUACHSIM_HAND"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
        int at = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0, len = 3;
        const int got = sscanf(p, "%d:%d,%d-%d,%d,%d", &at, &x0, &y0, &x1, &y1, &len);
        if (got < 3 || n < at || n >= at + len) continue;
        on = true; x = got == 6 ? x0 + (x1 - x0) * (n - at) / (len - 1) : x0; y = got == 6 ? y0 + (y1 - y0) * (n - at) / (len - 1) : y0;
    }
    const bool down = on && !was, up = was && !on; was = on;
    int row = -1; Detection d{};
    const char* say = nullptr;
    if (scan) {
        switch (uiRawScanTouch(eng, ble, f.width(), f.height(), x, y, on, down, up, t, d)) {
            case ScanTap::BACK: say = "back"; break;    case ScanTap::SWITCH: say = "switch"; break;
            case ScanTap::AGAIN: say = "again"; break;  case ScanTap::OPEN: say = "open"; break;
            default: break;
        }
    } else {
        switch (uiLogTouch(eng, f.width(), f.height(), x, y, on, down, up, t, row)) {
            case LogTap::BACK: say = "back"; break;     case LogTap::CLEAR: say = "clear"; break;
            case LogTap::OPEN: say = "open"; if (const Detection* r = uiLogRow(eng, row)) d = *r; break;
            default: break;
        }
    }
    if (say) printf("[hand] frame %d: %s %s \"%s\"\n", n, say, detectionTypeName(d.type), d.name);
}
static void seedDetections(DetectionEngine& eng) {
    if (getenv("SQUACHSIM_DAY")) { seedDay(eng); return; }
    struct Seed { DetectionType type; const char* vendor; const char* name; int8_t rssi; uint16_t hits; };
    static const Seed seeds[] = {
        { DetectionType::AIRTAG,  "Apple",   "AirTag",        -42, 7 },
        { DetectionType::FLOCK,   "Flock",   "Flock Safety",  -68, 3 },
        { DetectionType::RING,    "Amazon",  "Ring Doorbell", -55, 2 },
        { DetectionType::META,    "Meta",    "Ray-Ban Meta",  -73, 1 },
        { DetectionType::TILE,    "Tile",    "Tile Mate",     -81, 4 },
        // The name is what the detector writes for a real one: six hex of
        // the proximity UUID, then major.minor.
        { DetectionType::IBEACON, "iBeacon", "B9407F 10.42",  -59, 9 },
        { DetectionType::HACKER,  "Flipper", "Flipper Ozzyx", -49, 6 },
        // Named after the aircraft rather than after a service UUID, which
        // is what the decoder buys. See the Remote ID seed below.
        { DetectionType::DRONE,   "DroneID", "SIMDRONE-0001", -71, 2 },
        { DetectionType::AXON,    "Axon",    "Axon Body 3",   -58, 2 },   // only when SQUACHSIM_ONLY asks for it
    };
    uint32_t now = millis();
    // SQUACHSIM_ONLY=RING,DRONE (the LOG's names for them): nothing else is around.
    const char* only = getenv("SQUACHSIM_ONLY");
    for (size_t i = 0; i < sizeof(seeds) / sizeof(seeds[0]); i++) {
        if (only ? !strstr(only, detectionTypeName(seeds[i].type)) : seeds[i].type == DetectionType::AXON) continue;
        Detection d{};
        for (int b = 0; b < 6; b++) d.mac[b] = (uint8_t)(0x10 * (i + 1) + b);
        d.rssi      = seeds[i].rssi;
        d.channel   = (uint8_t)(1 + i);
        d.type      = seeds[i].type;
        d.conf      = confidenceFor(seeds[i].type);
        d.vendor = seeds[i].vendor;
        snprintf(d.name,   sizeof(d.name),   "%s", seeds[i].name);
        // SQUACHSIM_HACKER=Pwnagotchi (or Pineapple, Deauther, WardriveESP)
        // makes the hacker gadget that one, to check its own picture.
        if (seeds[i].type == DetectionType::HACKER && getenv("SQUACHSIM_HACKER")) {
            d.vendor = getenv("SQUACHSIM_HACKER"); snprintf(d.name, sizeof(d.name), "%s", d.vendor);
        }
        d.firstSeen = now - 30000 - (uint32_t)i * 5000;
        d.lastSeen  = now - (only ? 0 : (uint32_t)i * 1200);
        d.hits      = seeds[i].hits;
        d.active    = true;
        // Two of them stand in for rows the black box brought back from
        // an earlier boot: faded, with no closer/further arrow.
        // Not when SQUACHSIM_ONLY picked them: those are all here now.
        d.restored  = (i >= 4 && !only) ? 1 : 0;
        d.active    = (i >= 4 && !only) ? false : true;
        d.prevRssi  = (int8_t)(d.rssi - (i % 3 == 0 ? 7 : (i % 3 == 1 ? -8 : 1)));
        eng.postBle(d);
        // The Ring is a regular: seen on three days, so the LOG names it.
        if (seeds[i].type == DetectionType::RING)
            for (uint32_t k = 0, day = getenv("SQUACHSIM_EPOCH") ? (uint32_t)(strtoul(getenv("SQUACHSIM_EPOCH"), nullptr, 10) / 86400) - 3 : 20000; k < 3; k++) Regulars::noteOnDay(d.mac, d.type, day + k);
    }

    // Give the drone an actual Remote ID broadcast to have decoded, through
    // the REAL decoder (sim/sim_remote_id.h), so
    // the INFO page the emulator renders shows genuinely decoded values.
    {
        const uint8_t mac[6] = { 0x02, 0xFF, 0xFA, 0xA0, 0x01, 0x5D };
        simDroneRemoteId(eng, mac);
    }
}

// RGB565 -> RGB888, replicating each channel's high bits down into the
// low ones so full-scale stays full-scale (0x1F -> 0xFF, not 0xF8)
// instead of every render coming out slightly dim.
static std::vector<uint8_t> toRgb888(const std::vector<uint16_t>& src) {
    std::vector<uint8_t> out;
    out.reserve(src.size() * 3);
    for (uint16_t v : src) {
        uint8_t r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
        out.push_back((uint8_t)((r << 3) | (r >> 2)));
        out.push_back((uint8_t)((g << 2) | (g >> 4)));
        out.push_back((uint8_t)((b << 3) | (b >> 2)));
    }
    return out;
}

// ---- touchcal: the real calibration flow, with a scripted finger ----
// TouchCal::runInteractive() is blocking and reads touch through a
// RawReader, so this hands it one that plays a finger: tap to start, hold
// each of the five targets for a second and a bit, tap the dot a few pixels
// off. The finger's raw numbers come from the compiled-in 2.8" mapping, run
// backwards, so the flow is solving for a map it can actually find.
//
// Frames are filmed on virtual time, one every 66 ms, from inside the reader
// and after every delay() -- the two things the flow ever waits on.
namespace SimCal {
    TFT_eSPI*     t = nullptr;
    int           W = 0, H = 0;
    uint8_t       rot = 1;
    TouchFit::Fit fit;
    FILE*         raw = nullptr;
    int           skip = 0, want = 1, got = 0;
    uint32_t      nextSnap = 0;
    std::vector<uint8_t> lastRgb;
    int           tap = 0;
    bool          down = false;
    uint32_t      phaseStart = 0;

    void snap() {
        while (SimClock::nowMs >= nextSnap && got < skip + want) {
            if (got >= skip) {
                lastRgb = toRgb888(t->pixelsRGB565());
                if (raw) fwrite(lastRgb.data(), 1, lastRgb.size(), raw);
            }
            got++;
            nextSnap += 66;
        }
    }

    // Where tap N lands, on screen: 0 starts, 1-5 are the targets (a pixel
    // or so off, as a finger is), 6 is the check dot, a little off too.
    void tapPos(int n, float& sx, float& sy) {
        if (n == 0) { sx = W * 0.5f; sy = H * 0.4f; return; }
        if (n <= TouchFit::TARGETS) {
            float fx, fy;
            TouchFit::targetFrac(n - 1, fx, fy);
            sx = fx * W + ((n & 1) ? 1.5f : -1.0f);
            sy = fy * H + ((n & 2) ? -1.0f : 1.5f);
            return;
        }
        sx = 0.62f * W + 3; sy = 0.32f * H - 2;
    }

    bool reader(int16_t& a, int16_t& b) {
        snap();
        const uint32_t now = SimClock::nowMs;
        const uint32_t pause = tap == 0 ? 900 : 550;
        const uint32_t hold  = tap == 0 ? 150 : tap > TouchFit::TARGETS ? 350 : 1150;
        if (!down && tap <= TouchFit::TARGETS + 1 && now - phaseStart >= pause) { down = true; phaseStart = now; }
        else if (down && now - phaseStart >= hold) { down = false; phaseStart = now; tap++; }
        if (!down) return false;
        const int w0 = (rot & 1) ? H : W, h0 = (rot & 1) ? W : H;
        float sx, sy, nx, ny, ra = 0, rb = 0;
        tapPos(tap, sx, sy);
        TouchFit::screenToNative(sx, sy, rot, w0, h0, nx, ny);
        TouchFit::toRaw(fit, nx, ny, ra, rb);
        a = (int16_t)lroundf(ra);
        b = (int16_t)lroundf(rb);
        return true;
    }
}

static int renderTouchCal(TFT_eSPI& tft, int W, int H, int skip, int want,
                          const std::string& rawPath, const std::string& outPath) {
    using namespace SimCal;
    SimClock::virtualTime = true;
    SimClock::nowMs = 0;
    t = &tft; SimCal::W = W; SimCal::H = H;
    rot = W > H ? 1 : 0;
    const int w0 = (rot & 1) ? H : W, h0 = (rot & 1) ? W : H;
    fit = TouchFit::fromRanges(200, 3800, 200, 3800, w0, h0);
    SimCal::skip = skip; SimCal::want = want;
    if (!rawPath.empty()) {
        raw = fopen(rawPath.c_str(), "wb");
        if (!raw) { fprintf(stderr, "failed to open %s\n", rawPath.c_str()); return 1; }
    }
    SimClock::onDelay = snap;
    tft.fillScreen(Theme::BG);
    TouchFit::Fit out;
    // SKIP is offered, as it is to every board updating from older firmware.
    TouchCal::runInteractive(tft, reader, rot, &fit, 800, Theme::BG, Theme::WHITE, Theme::CYAN, out);
    while (got < skip + want) { SimClock::nowMs += 66; snap(); }
    SimClock::onDelay = nullptr;
    if (raw) {
        fclose(raw);
        printf("raw %dx%d rgb888 frames=%d -> %s\n", W, H, want, rawPath.c_str());
        return 0;
    }
    if (!PngWriter::write(outPath.c_str(), W, H, lastRgb.data())) return 1;
    printf("rendered 'touchcal' -> %s (%dx%d)\n", outPath.c_str(), W, H);
    return 0;
}



// --pose 12, filmed with --sequence: one whole hunt, from the first faint
// reading to FOUND IT!, with a turn in the middle. The tag is on the right.
static void huntFilm(DetectionEngine& engine, uint32_t t) {
    static uint32_t t0 = 0, at = 0, turnAt = 0, len = 0;
    if (!t0) { t0 = t; g_simHuntFeed = false; }
    const float s = (t - t0) / 1000.0f;
    if (s < 1.5f || t - at < 300) return;
    at = t;
    const uint8_t hm[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    if (!turnAt && s >= 17) { engine.huntTurn(t); turnAt = t; len = engine.huntMeter().sweep().leftMs(t); }
    static const float K[][2] = { {0,-91}, {4,-88}, {11,-70}, {16,-79}, {26,-79}, {33,-62}, {41,-36}, {99,-34} };
    float v = -91;
    for (int i = 0; i < 7; i++) if (s >= K[i][0] && s < K[i + 1][0]) v = K[i][1] + (K[i + 1][1] - K[i][1]) * (s - K[i][0]) / (K[i + 1][0] - K[i][0]);
    if (turnAt && t - turnAt < len) v = -70.0f - 7.0f * (1 - cosf((t - turnAt) * 6.2831853f / len - 1.5708f));
    engine.checkHuntBle(hm, (int8_t)(v + 2.0f * sinf(t / 210.0f) * sinf(t / 77.0f)));
}

static void usage() {
    fprintf(stderr,
        "usage: squachsim <screen> [out.png] [options]\n"
        "  screens: clear log alert settings detfilter hunt rawscan colorcheck boot alertkbd setclock touchcal icons\n"
        "  myalerts          MY ALERTS with three patterns (SQUACHSIM_MYALERTS_EMPTY=1: none)\n"
        "  alertkbd          ...and its keyboard, typing a pattern\n"
        "  touchcal          the touch calibration, played by a scripted finger:\n"
        "                    --frames skips that many 66 ms frames, --sequence films\n"
        "  --size WxH        render at another panel size, e.g. 480x320 for the 3.5in\n"
        "  --alert N         DetectionType the ALERT screen fires on\n"
        "  --first / --night / --lastfree   the ALERT card's banners\n"
        "                    SQUACHSIM_SNOOZE=1: SNOOZE tapped, the four time chips up\n"
        "                    SQUACHSIM_QUEUE=N: N catches waiting, the last arriving 1 s in\n"
        "                    SQUACHSIM_TOAST=\"HEAD|sub\": a toast over CLEAR\n"
        "  --noseed          no detections at all -- CLEAR's idle state\n"
        "  --tab N           watchlist screen: 1 opens the picked one's alerts\n"
        "  --beacons         turn IBEACON on, which gives it a counter column\n"
        "  --frames N        animation warm-up frames before capture (default 90)\n"
        "  --sequence N      capture N consecutive frames instead of one\n"
        "  --raw PATH        write raw RGB888 frames to PATH instead of PNGs --\n"
        "                    what the GUI consumes, no encode/decode on either side\n");
}

int main(int argc, char** argv) {
    if (argc < 2) { usage(); return 2; }
    std::string screen  = argv[1];
    std::string outPath = (argc > 2 && argv[2][0] != '-') ? argv[2] : "squachsim.png";

    std::string sizeArg;   // --size WxH: render at another panel size
    int confirmRow = -1;   // settings screen: put a confirm panel up
    int scrollBy = 0;      // settings screen: scroll down N rows first
    int frames = 90, sequence = 1, poseIdx = -1;
    // --info N renders LOG's MORE INFO panel for DetectionType N. The panel
    // is a real layout with real wrapped text and it was previously only
    // reachable on hardware, which is how two of its paragraphs went stale.
    int infoType = -1;
    // --alert N picks WHICH seeded detection the ALERT screen fires on,
    // by DetectionType. Without it the screen always alerted on logAt(0)
    // -- whatever was seeded last -- so every alert frame ever rendered
    // was a DRONE, and the other types' headlines, colours and
    // confidence rows were never looked at.
    int alertType = -1;
    bool alertFirst = false;
    // --noseed leaves the engine empty. The CLEAR screen has two states
    // now -- the headline only draws when something is actually live --
    // and with detections always seeded the emulator could not render
    // the idle one at all. Same gap --alert filled from the other side.
    bool noSeed = false;
    int tabIdx = 0;
    bool beacons = false;
    std::string rawPath;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--pose" && i + 1 < argc) poseIdx = atoi(argv[++i]);
        else if (a == "--frames" && i + 1 < argc) frames = atoi(argv[++i]);
        else if (a == "--sequence" && i + 1 < argc) sequence = atoi(argv[++i]);
        else if (a == "--raw" && i + 1 < argc) rawPath = argv[++i];
        else if (a == "--confirm" && i + 1 < argc) confirmRow = atoi(argv[++i]);
        else if (a == "--info" && i + 1 < argc) infoType = atoi(argv[++i]);
        else if (a == "--alert" && i + 1 < argc) alertType = atoi(argv[++i]);
        else if (a == "--first") alertFirst = true;
        else if (a == "--noseed") noSeed = true;
        else if (a == "--tab" && i + 1 < argc) tabIdx = atoi(argv[++i]);
        else if (a == "--beacons") beacons = true;
        else if (a == "--scroll" && i + 1 < argc) scrollBy = atoi(argv[++i]);
        else if (a == "--size" && i + 1 < argc) sizeArg = argv[++i];
    }
    if (sequence < 1) sequence = 1;

    // --size WxH renders at another panel's dimensions. Every screen already
    // composes itself against t.width()/t.height(), so this shows the 3.5"'s
    // 480x320 here -- and catches text running off the end of a row -- without
    // flashing a board and squinting at it.
    int W = 320;
    int H = 240;
    if (!sizeArg.empty()) {
        int sw = 0, sh = 0;
        if (sscanf(sizeArg.c_str(), "%dx%d", &sw, &sh) == 2 && sw > 63 && sh > 63) { W = sw; H = sh; Theme::setCompact(H < 200); Theme::setLarge((W < H ? W : H) >= 320); }
        else { fprintf(stderr, "--size wants WxH, e.g. 480x320" "\n"); return 2; }
    }

    TFT_eSPI tft(W, H);
    tft.init();
    tft.setRotation(1);

    if (screen == "touchcal") return renderTouchCal(tft, W, H, frames, sequence, rawPath, outPath);

    TFT_eSprite frame(&tft);
    // The firmware calls setColorDepth(8) before createSprite; match it
    // or the preview shows gradients the panel cannot produce.
    frame.setColorDepth(8);
    frame.createSprite(W, H);

    Settings::load();
    Clock::begin();
    Regulars::begin();
    WatchList::begin();


    { extern void uiClearAirSim(int, uint8_t); for (int i = 0; i < 60; i++) uiClearAirSim(i, (uint8_t)(14 + i * 13 % 11 + (i > 22 && i < 34 ? 30 + i * 7 % 13 : 0))); }
    // SQUACHSIM_FINGER="x,y": a finger resting there.
    if (const char* fg = getenv("SQUACHSIM_FINGER")) { int fx = -1, fy = -1; if (sscanf(fg, "%d,%d", &fx, &fy) == 2) Theme::setFinger(fx, fy); }
    // SQUACHSIM_FONTS=mtb: the FONTS page's three sliders, one digit each for
    // MENUS, TEXT, BUTTONS -- 0..4 for -2..+2, 2 as built.
    // SQUACHSIM_FONTFACES=mtb: a face per kind, 0 as built, 1 PIXEL, 2 SMOOTH.
    if (const char* ff = getenv("SQUACHSIM_FONTFACES"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && ff[i]; i++)
            Settings::setFontFace((Settings::FontKind)i, (uint8_t)(ff[i] - '0'));
    if (const char* f = getenv("SQUACHSIM_FONTS"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && f[i]; i++)
            Settings::setFontStep((Settings::FontKind)i, (uint8_t)(f[i] - '0'));
    // SQUACHSIM_TOAST="HEAD|sub": any toast over CLEAR, for a release clip
    // (the SNOOZED one the alert card leaves behind).
    static char toastHead[24], toastSub[40];
    const bool simToast = getenv("SQUACHSIM_TOAST") != nullptr;
    if (simToast) {
        sscanf(getenv("SQUACHSIM_TOAST"), "%23[^|]|%39[^\n]", toastHead, toastSub);
        Theme::showToast(toastHead, toastSub, Theme::AMBER, 8000);
    }
    // SQUACHSIM_LTBRIGHT=N: the STATUS LIGHT's BRIGHTNESS step, 1..7.
    if (const char* lb = getenv("SQUACHSIM_LTBRIGHT"))
        for (int g = 0; g < 8 && Settings::lightBrightness() != atoi(lb); g++) Settings::cycleLightBrightness();
    // Off by default on the board, so the counter column only exists when
    // somebody has asked for the type.
    if (beacons && !Settings::typeEnabled(DetectionType::IBEACON))
        Settings::toggleType(DetectionType::IBEACON);

    DetectionEngine engine;
    engine.init();
    if (!noSeed) seedDetections(engine);
    // SQUACHSIM_IGNOREALL=1: every seeded device goes on the IGNORE list, for
    // checking that the NEARBY headline leaves ignored devices out while the
    // counters still count them.
    // SQUACHSIM_SNOOZEALL=1 snoozes them instead, for the same check.
    if (getenv("SQUACHSIM_IGNOREALL") || getenv("SQUACHSIM_SNOOZEALL")) {
        IgnoreList::begin();
        const bool snooze = getenv("SQUACHSIM_SNOOZEALL") != nullptr;
        for (uint8_t i = 0; i < engine.logCount(); i++)
            if (const Detection* d = engine.logAt(i)) {
                if (getenv("SQUACHSIM_SNOOZEALL") && getenv("SQUACHSIM_IGNOREALL") && i < 2) { IgnoreList::add(d->mac, d->type); continue; }   // both: some of each
                if (snooze) IgnoreList::snooze(d->mac, i % 3 ? IgnoreList::SnoozeDuration::HOUR_4 : IgnoreList::SnoozeDuration::MIN_30, d->type);
                else        IgnoreList::add(d->mac, d->type);
            }
    }

    // Some screens build state across frames, so warm up by ticking with
    // advancing time, then capture the last frame.
    const uint32_t STEP_MS = 33;   // ~30fps, close to the device's real loop rate
    uint32_t now = millis();
    // SQUACHSIM_T0 pins the first frame's time as well, so two renders of the
    // same screen are byte-identical: with the wall clock here, a background
    // or a blink lands a few milliseconds apart from run to run, and a
    // comparison meant to prove a change left a board alone is all noise.
    if (const char* t0 = getenv("SQUACHSIM_T0")) now = (uint32_t)strtoul(t0, nullptr, 10);

    // Virtual time, in the ONE-SHOT renderer too, not just the interactive
    // emulator.
    //
    // This screen is ticked with a synthetic `now` that runs at 33 ms a
    // frame while millis() was still answering with wall-clock -- and the
    // firmware reads both. Anything that stamped a deadline with millis()
    // and was then tested against `now` compared two different clocks that
    // were seconds apart within a few frames. That is not a rendering
    // difference, it is the emulator disagreeing with the device about what
    // time it is.
    //
    // Pinning millis() to the frame's own timestamp makes the two clocks the
    // same clock, which is what they are on the device.
    SimClock::virtualTime = true;
    SimClock::nowMs       = now;
    // SQUACHSIM_EPOCH on the home screen: the time it shows.
    if (screen == "clear") if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));

    auto tick = [&](uint32_t t) {
        SimClock::nowMs = t;
        if      (screen == "clear")    { uiClearTick(frame, t, engine);
                                         if (simToast) Theme::drawToast(frame, t); }
        else if (screen == "log") {
            simHand(frame, engine, false, false, t);
            uiLogTick(frame, t, engine);
            // --info on this screen: the MORE INFO panel by itself, for the clips.
            if (infoType >= 0)
                Theme::drawInfoPanel(frame, frame.width(), frame.height(), t, detectionTypeName((DetectionType)infoType),
                                     DetectionInfo::explainLive((DetectionType)infoType, engine));
        }
        else if (screen == "alert")    {
            // SQUACHSIM_SNOOZE=1: SNOOZE tapped, its four time chips up.
            // SQUACHSIM_QUEUE=N: N catches waiting behind the card, the last
            // of them arriving a second into the capture.
            if (getenv("SQUACHSIM_SNOOZE")) uiAlertSetSnoozePicking(true);
            if (const char* q = getenv("SQUACHSIM_QUEUE")) {
                static bool queued = false;
                const uint32_t from = now + (uint32_t)frames * STEP_MS;
                if (!queued && t + 1000 >= from) { uiAlertSetQueue((uint8_t)atoi(q)); queued = true; }
            }
            if (const char* q = getenv("SQUACHSIM_CHIP")) uiAlertSetChip(q);
            uiAlertTick(frame, t, engine, false, nullptr, "");
        }
        // The MORE INFO panel over the main screen: SQUACHSIM_INFO_TYPE=<DetectionType
        // number>, and SQUACHSIM_INFO_VENDOR / _NAME pick a device page the way a
        // real row's vendor and name do. For checking the wording renders.
        else if (screen == "info") {
            uiClearTick(frame, t, engine);
            const DetectionType ty = (DetectionType)(getenv("SQUACHSIM_INFO_TYPE") ? atoi(getenv("SQUACHSIM_INFO_TYPE")) : 6);
            const char* ven = getenv("SQUACHSIM_INFO_VENDOR");
            const char* nm  = getenv("SQUACHSIM_INFO_NAME");
            // The new card, fed as main.cpp feeds it, with a made-up history:
            // SQUACHSIM_INFO_CONF=0..2 for the pill, SQUACHSIM_INFO_FOLLOW for
            // FOLLOWING, SQUACHSIM_INFO_OLD=1 for the old panel.
            if (!getenv("SQUACHSIM_INFO_OLD")) {
                const DetectionInfo::CardLines L = DetectionInfo::cardLines(ty, ven, nm);
                InfoCard::Card c{};
                c.name = DetectionInfo::titleFor(ty, ven, nm);
                c.head = L.head; c.why = L.why; c.tip = L.tip; c.kindA = L.kindA; c.kindB = L.kindB;
                c.body = DetectionInfo::explainFor(ty, ven, nm, engine);
                c.type = ty;
                c.conf = getenv("SQUACHSIM_INFO_CONF") ? (uint8_t)atoi(getenv("SQUACHSIM_INFO_CONF")) : 2;
                c.history = true;
                c.following = getenv("SQUACHSIM_INFO_FOLLOW") != nullptr;
                snprintf(c.seen, sizeof c.seen, "%s", c.following ? "41X" : "12X");
                snprintf(c.places, sizeof c.places, "%s", c.following ? "3" : "1");
                snprintf(c.first, sizeof c.first, "%s", "07:40");
                InfoCard::feed(c, t);
            }
            Theme::drawInfoPanel(frame, frame.width(), frame.height(), t,
                                 DetectionInfo::titleFor(ty, ven, nm), DetectionInfo::explainFor(ty, ven, nm, engine));
        }
        else if (screen == "settings") uiSettingsTick(frame, t, engine);
        else if (screen == "detfilter") uiDetFilterTick(frame, t, engine);
        else if (screen == "serioustour") Serious::tour(frame);
        else if (screen == "ignorelist") uiIgnoreListTick(frame, t);
        else if (screen == "light")    uiLightTick(frame, t, engine);
#if SQW_SD_SAVE
        else if (screen == "saveask")  { frame.fillRect(0, 0, frame.width(), frame.height(), Theme::BG); Ask::draw(frame, SdSave::question(false)); }
#endif
        else if (screen == "busy")     uiBusyTick(frame, t);
        else if (screen == "zonecard") { uiClearTick(frame, t, engine); uiZoneCardDraw(frame, t); }
        else if (screen == "hunt")     { if (poseIdx == 12) huntFilm(engine, t); engine.loop(); if (getenv("SQUACHSIM_OFFER")) { static Detection od; simMakeDetection(od, (DetectionType)atoi(getenv("SQUACHSIM_OFFER")), t); uiHuntSetOffer(&od); } uiHuntTick(frame, t, engine); }
        // SQUACHSIM_SCANMS=ms: each half of the sweep, from its start (none: over at
        // once). SQUACHSIM_SCANNING=1: never over; =wifi: in its WiFi half.
        else if (screen == "rawscan")  {
            const char* never = getenv("SQUACHSIM_SCANNING");
            static bool ble = !(never && !strcmp(never, "wifi")); static uint32_t overAt = 0;
            static bool begun = false;
            if (!begun) { begun = true; engine.startRawBleScan(); if (!ble) engine.startRawWifiScan(); }
            if (!never && !overAt) {
                if (ble ? engine.rawBleScanDone() : engine.rawWifiScanDone()) { engine.finishRawScan(); overAt = t ? t : 1; }
            }
            const bool done = overAt != 0, back = done && t - overAt < 6000;
            const uint32_t left = never ? 5400 : engine.rawScanLeftMs() + (0);
            simHand(frame, engine, true, ble, t);
            uiRawScanSetFoot((!done || back) ? Notice::stripH() + 2 : 0);
            uiRawScanTick(frame, t, engine, ble, done, left, back);
            const int nb = Theme::computeButtonBar(frame.width(), frame.height()).y - 4;
            if (!done)     Notice::paused(frame, nb, left, 8000);
            else if (back) Notice::strip(frame, nb, "LISTENING AGAIN", "Sweep done. Alerts are back on.", Theme::GREEN);
        }
        else if (screen == "colorcheck") uiColorCheckTick(frame, t);
        else if (screen == "icons") {
            // Every detection type's icon, large, on a black ground: an icon
            // sheet for mockups and docs. 6 across; --size sets the cell.
            frame.fillRect(0, 0, frame.width(), frame.height(), 0x0000);
            const int cols = 6, cw = frame.width() / cols, ch = frame.height() / 3;
            // A third, not a half: several icons draw wider than 2s.
            const int s = (cw < ch ? cw : ch) / 3;
            for (int i = 1; i < (int)DetectionType::COUNT; i++) {
                const int k = i - 1;
                Theme::drawTypeIcon(frame, (DetectionType)i, (k % cols) * cw + cw / 2, (k / cols) * ch + ch / 2, s);
            }
        }
        else if (screen == "diagnostics") {
            // main.cpp fills this from board-specific globals the sim
            // has no equivalent for, so these are plausible stand-ins.
            // The frame timings are the real 40MHz arithmetic: 153,600
            // bytes at 16bpp is ~30.7ms of SPI, which is what makes
            // this screen worth rendering here at all -- it's how the
            // layout gets checked before the numbers mean anything.
            DiagnosticsInfo info{};
            info.hasRaw = true;
            info.rawTouching = false;
            info.rawA = 1820; info.rawB = 2140;
            info.touchValid = false;
            info.mappedX = 0; info.mappedY = 0;
            info.usingSavedCal = false;
            info.calA0 = 200; info.calA1 = 3800;
            info.calB0 = 200; info.calB1 = 3800;
            info.pushUs = 30700;
            // A plausible last screen, so the LAST line is laid out at its longest.
            info.lastScreenName = "WATCH";
            info.lastScreenUs   = 123400;
            // The black box at its longest: a dozen crashes, the newest with
            // a date and a version.
            info.bbReady    = true;
            info.bbKept     = 1834;
            info.bbCrashes  = 12;
            info.bbHaveLast = true;
            info.bbLast.epoch = 1789560000u;
            strncpy(info.bbLast.version, "1.11.0", sizeof info.bbLast.version - 1);
            // SQUACHSIM_CRASH: the crash lines too, for the tallest layout.
            if (getenv("SQUACHSIM_CRASH")) {
                info.crash.valid = true;
                info.crash.uptimeMs = 2521000; info.crash.heapFree = 38112; info.crash.heapBlock = 24564;
                info.crash.haveDump = true;
                strncpy(info.crash.task, "nimble_host", sizeof info.crash.task - 1);
                info.crash.pc = 0x400D1234; info.crash.btN = 3;
                info.crash.bt[0] = 0x400D5678; info.crash.bt[1] = 0x400D9ABC; info.crash.bt[2] = 0x400E0123;
            }
            info.bgUs           = 12300;
            info.frameUs = 41200;
            info.freeHeap = 180000;
            info.largestBlock = 110000;
            info.resetReason = "POWERON_RESET";
            info.boardName = "cyd";
            info.usingCapTouch = false;
            uiDiagnosticsTick(frame, t, engine, info);
        }
        else if (screen == "boot")     uiBootTick(frame, t);
        else if (screen == "myalerts") uiMyAlertsTick(frame, t);
        else if (screen == "watchlist") {
            for (int i = 0; i < 2 && i < WatchList::count(); i++) { const uint8_t m[6] = { 0x02, 0xAA, 0, 0, 0, (uint8_t)(i + 1) }; WatchList::heard(m, true, -50, t); }
            WatchList::tick(t);
            uiWatchListTick(frame, t);
        }
        else if (screen == "alertkbd" || screen == "setclock") uiKeyboardTick(frame, t);
        else return false;
        return true;
    };

    // Per-screen init, where the screen has one.
    if      (screen == "clear" || screen == "zonecard") {
        // SQUACHSIM_FOLLOWED=1: the seeded AirTag has been with you across three places.
        if (getenv("SQUACHSIM_FOLLOWED")) for (uint8_t i = 0; i < engine.logCount(); i++) {
            Detection& r = *const_cast<Detection*>(engine.logAt(i));
            if (r.type != DetectionType::AIRTAG || !r.active) continue;
            const uint32_t t0 = 60000u, mn = 60000u;
            Places::reset(); Places::forceNew(t0); Trail::noteSighting(r, -78, t0); Trail::noteSighting(r, -74, t0 + 4 * mn);
            Places::forceNew(t0 + 17 * mn); Trail::noteSighting(r, -72, t0 + 17 * mn); Trail::noteSighting(r, -70, t0 + 22 * mn);
            Places::forceNew(t0 + 34 * mn); for (int n = 0; n < 12; n++) Trail::noteSighting(r, -58, t0 + 41 * mn - (11 - n) * 4100u);
            break;
        }
        uiClearInit(frame);
        // SQUACHSIM_ZONE=<index into Clock's table> shows the zone card on
        // that zone, for rendering one of them.
        if (const char* z = getenv("SQUACHSIM_ZONE")) Settings::setTimeZone((uint8_t)atoi(z));
    }
    else if (screen == "log" && getenv("SQUACHSIM_DAY")) {
        BlackBox::begin();
        const char* ep = getenv("SQUACHSIM_EPOCH");
        seedKept(ep ? (uint32_t)strtoul(ep, nullptr, 10) : 1797447600u, atoi(getenv("SQUACHSIM_DAY")) - 1);
        uiLogInit(frame);
    }
    else if (screen == "log") {
        // The second row ignored, so the screen shows its IGNORED tag. The
        // sim's NVS is in memory unless SQUACHSIM_NVS says otherwise, so
        // this does not follow any other render around.
        IgnoreList::begin();
        if (const Detection* d = engine.logAt(1)) IgnoreList::add(d->mac, d->type);
        // Three sightings in the black box, so the list shows the rows held
        // in RAM and then carries on into the ones kept in flash.
        BlackBox::begin();
        for (uint8_t i = 0; i < 3 && !noSeed; i++) {   // --noseed: an empty log
            Detection old{};
            for (int b2 = 0; b2 < 6; b2++) old.mac[b2] = (uint8_t)(0xA0 + i * 8 + b2);
            old.type = (DetectionType)(1 + i * 5);
            old.rssi = (int8_t)(-70 - i * 4);
            old.hits = (uint16_t)(2 + i);
            snprintf(old.name, sizeof old.name, "%s", i == 1 ? "Old Flipper" : "");
            BlackBox::noteDetection(old, false);
        }
        uiLogInit(frame);
    }
    else if (screen == "settings")   {
        // SQUACHSIM_ALL=1: with SHOW ALL on.
        uiSettingsInit(frame);
        // SQUACHSIM_PAGE=N opens a page: 5 text size.
        if (const char* pg = getenv("SQUACHSIM_PAGE")) uiSettingsOpenPage((SettingsPage)atoi(pg));
        // SQUACHSIM_ROW=N: the row last tapped; _ASK=N: the row asking.
        // SQUACHSIM_OFFTYPES=n,n: kinds switched off first.
        // The pages of buttons. SQUACHSIM_TAPS="x,y;x,y": pressed there first, one after
        // the other. SQUACHSIM_HOLD="x,y": a finger resting there.
        for (const char* p = getenv("SQUACHSIM_TAPS"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
            int tx = 0, ty = 0; bool out = false;
            if (sscanf(p, "%d,%d", &tx, &ty) != 2) break;
            uiSettingsTick(frame, 1000, engine);
            const SettingsRow r = uiSettingsGridTap(frame, tx, ty, out);
            switch (r) {
                case SettingsRow::FONTS:           uiSettingsOpenPage(SettingsPage::FONTS); break;
                case SettingsRow::RESTORE_DEFAULTS: uiSettingsSetConfirm(r); break;
#if SQW_SD_SAVE
                case SettingsRow::SD_SAVE:         Settings::toggleSdSave(); break;
                case SettingsRow::SD_LOAD:         SdSave::look(); uiSettingsSetConfirm(r); break;
#endif
                default: break;
            }
            if (out) fprintf(stderr, "settings: BACK, out\n");
            else if (r != SettingsRow::NONE) fprintf(stderr, "settings: row %d\n", (int)r);
        }
        if (const char* v = getenv("SQUACHSIM_HOLD")) {
            int tx = 0, ty = 0, ax, ay;
            if (sscanf(v, "%d,%d", &tx, &ty) == 2) { uiCardsPress(false, false, 0, 0, 1000, ax, ay); uiCardsPress(true, true, tx, ty, 1001, ax, ay); }
        }
        if (const char* v = getenv("SQUACHSIM_ROW"))  uiSettingsNoteChanged((SettingsRow)atoi(v), 1);
        if (const char* v = getenv("SQUACHSIM_ASK"))  uiSettingsSetConfirm((SettingsRow)atoi(v));
        if (const char* v = getenv("SQUACHSIM_OFFTYPES")) for (const char* p = v; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) Settings::toggleType((DetectionType)atoi(p));
    }
    else if (screen == "detfilter")  { uiDetFilterInit(frame); if (getenv("SQUACHSIM_ASK")) uiDetFilterTap((DetectionType)atoi(getenv("SQUACHSIM_ASK"))); }
#if SQW_SD_SAVE
    else if (screen == "saveask")    { SdSave::look(); }
#endif
    else if (screen == "rawscan")    { engine.startRawBleScan(); uiRawScanInit(frame, true); }
    else if (screen == "diagnostics") uiDiagnosticsInit(frame);
    else if (screen == "colorcheck") uiColorCheckInit(frame);
    else if (screen == "icons")      {}
    else if (screen == "boot")       uiBootInit(frame);
    else if (screen == "busy") {
        // The seeded log, as if it all came during a hunt.
        for (uint8_t i = 0; i < engine.logCount(); i++) {
            Detection* d = const_cast<Detection*>(engine.logAt(i));
            d->restored = false; d->firstSeen = now > 40000u * (i + 1) ? now - 40000u * (i + 1) : now;
        }
        uiBusyCollect(engine, 0, now);
    }
    else if (screen == "watchlist") {
        // SQUACHSIM_WATCH: how many are on it (default 3). tab 1: the picked one's alerts.
        const int want = getenv("SQUACHSIM_WATCH") ? atoi(getenv("SQUACHSIM_WATCH")) : 3;
        static const struct { DetectionType ty; const char* nm; bool ble; } W[8] = {
            { DetectionType::AIRTAG, "MY KEYS", true }, { DetectionType::SAMSUNG_TAG, "THE DOG", true },
            { DetectionType::CAMERA, "NEIGHBOR'S CAM", false }, { DetectionType::TILE, "BACKPACK", true },
            { DetectionType::RING, "FRONT DOOR", false }, { DetectionType::DRONE, "THAT DRONE", true },
            { DetectionType::META, "GLASSES GUY", true }, { DetectionType::UNKNOWN, "ODD SPEAKER", true } };
        WatchList::clear();
        for (int i = 0; i < want && i < 8; i++) {
            const uint8_t m[6] = { 0x02, 0xAA, 0, 0, 0, (uint8_t)(i + 1) };
            WatchList::add(m, W[i].ble, W[i].nm, W[i].ty, now);
            if (i < 3) WatchList::heard(m, W[i].ble, (int8_t)(-50 - i * 9), now);
        }
        if (const char* ep = getenv("SQUACHSIM_EPOCH"))        // some of the last two weeks each
            for (int d = 13; d >= 0; d--) {
                const uint32_t at = now - (uint32_t)d * 6000;
                Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10) - (uint32_t)d * 86400);
                static const uint16_t BITS[3] = { 0x3FFF, 0x0CDB, 0x2041 };
                for (int i = 0; i < want && i < 3; i++) if (BITS[i] >> d & 1) { const uint8_t m[6] = { 0x02, 0xAA, 0, 0, 0, (uint8_t)(i + 1) }; WatchList::heard(m, W[i].ble, (int8_t)(-50 - i * 9), at); }
                WatchList::tick(at);
            }
        WatchList::tick(now);
        uiWatchListInit(frame);
        if (tabIdx == 1) uiWatchListTap(0);
    }
    else if (screen == "myalerts" || screen == "alertkbd") {
        // A list like the one the feature was asked for: patrol cars by
        // their routers' names, the county's too, and one with no label.
        MyAlerts::begin();
        MyAlerts::clear();
        if (!getenv("SQUACHSIM_MYALERTS_EMPTY")) {
            MyAlerts::add("veh9*", "CITY PD");
            MyAlerts::add("cty??", "COUNTY");
            MyAlerts::add("*-pd-*", "");
        }
        if (screen == "myalerts") uiMyAlertsInit(frame);
        else uiKeyboardInit(frame, "WIFI NAME TO WATCH", "* = anything, ? = one", "veh9*", MyAlerts::PAT_MAX, false);
    }
    else if (screen == "setclock")   uiKeyboardInit(frame, "SET CLOCK", "YEAR MONTH DAY HOUR MINUTE", "2026-12-29 14:32", 16, false);
    else if (screen == "hunt")       {
        // A minute of walking about is played before the picture, so the chart
        // has something in it. --pose 1: in your hand, CAUGHT! 3: closing in.
        // 4: walking away. 5: gone quiet. 6: lost. 7: a WiFi target, steady.
        // 8: half way round a turn. 9: the turn's arrow. 10: a turn with no
        // answer. 11: caught, and with --frames 90 the ending.
        g_simHuntFeed = false;
        uint8_t hm[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        if (poseIdx == 11)                              // one of the log's own, so RING IT can be there
            for (uint16_t i = 0; i < engine.logCount(); i++)
                if (engine.logAt(i) && engine.logAt(i)->type == DetectionType::AIRTAG) memcpy(hm, engine.logAt(i)->mac, 6);
        if (poseIdx == 2) {
            // --pose 2: a hunted iPhone took a new ID, and the screen asks.
            static const uint8_t ADV[] = { 0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x03, 0x1C, 0x12, 0x34, 0x56 };
            const uint8_t nm[6] = { 0x6E, 0x22, 0x33, 0x44, 0x55, 0x77 };
            engine.huntBle(hm, "(iPhone?)", rawBleKindOf(ADV, sizeof ADV));
            engine.checkHuntBle(hm, -64); SimClock::nowMs += 2100;
            engine.checkHuntBle(hm, -62); SimClock::nowMs += 12000;
            engine.checkHuntSwap(nm, -63, ADV, sizeof ADV, millis());
        } else
        engine.huntBle(hm, poseIdx == 1 ? "BIGFOOT" : poseIdx == 7 ? "Living Room Camera 2.4" : "AirTag");
        if (poseIdx == 12) { uiHuntInit(frame); g_simHuntAt = 0; }   // huntFilm() plays the walk
        else if (poseIdx == 1 || poseIdx >= 3) {
            const float end = poseIdx == 1 || poseIdx == 11 ? -35.0f : poseIdx == 3 ? -52.0f : poseIdx == 4 ? -74.0f : -61.0f;
            uiHuntInit(frame);                          // the minute happens on this screen
            for (int i = 0; i < 180; i++) {
                const float u = i / 179.0f, wob = 3.0f * sinf(i * 1.7f) * sinf(i * 0.31f);
                float v = u < 0.7f ? -92.0f + 40.0f * sinf(u * 4.0f) : 0;
                if (u >= 0.7f) { const float a = -92.0f + 40.0f * sinf(2.8f), k = (u - 0.7f) / 0.3f; v = a + (end - a) * k; }
                if (i > 60 && i < 85) { SimClock::nowMs += 300; engine.loop(); continue; }   // round a corner
                engine.checkHuntBle(hm, (int8_t)(v + wob));
                SimClock::nowMs += 300;
                engine.loop();
            }
            if (poseIdx == 5 || poseIdx == 6)
                for (int i = 0; i < (poseIdx == 5 ? 30 : 140); i++) { SimClock::nowMs += 300; engine.loop(); }
            else {
                g_simHuntAt = end;
                g_simHuntRate = poseIdx == 3 ? 1.5f : poseIdx == 4 ? -1.5f : 0.0f;
            }
            if (poseIdx >= 8 && poseIdx <= 10) {
                engine.huntTurn(millis());
                const uint32_t t0 = SimClock::nowMs, len = engine.huntMeter().sweep().leftMs(t0);
                const uint32_t until = t0 + (poseIdx == 8 ? len * 6 / 10 : len + 200);
                for (int i = 0; SimClock::nowMs < until; i++) {
                    const float th = (SimClock::nowMs - t0) * 6.2831853f / len - 4.1f;        // it is at 235 degrees
                    const float v = poseIdx == 10 ? -61.0f + 5.0f * sinf(i * 1.9f) : -58.0f - 6.0f * (1 - cosf(th)) + 1.5f * sinf(i * 1.7f);
                    engine.checkHuntBle(hm, (int8_t)v);
                    SimClock::nowMs += 300;
                    engine.loop();
                }
                g_simHuntRate = 0;
            }
            now = SimClock::nowMs;                      // and the pictures carry on from there
        }
    }
    else if (screen == "alert")      {
        const Detection* d = nullptr;
        if (alertType >= 0) {
            for (uint16_t i = 0; i < engine.logCount(); i++) {
                const Detection* c = engine.logAt(i);
                if (c && (int)c->type == alertType) { d = c; break; }
            }
            // A kind the seed list does not carry (AXON, RAVEN, the trackers)
            // is made up on the spot from its emulator profile, the way the
            // live emulator's T command does -- so every kind can be alerted on.
            static Detection synth;
            if (!d && simMakeDetection(synth, (DetectionType)alertType, SimClock::nowMs)) d = &synth;
            if (!d) {
                fprintf(stderr, "no seeded detection or emulator profile of type %d\n",
                        alertType);
                return 1;
            }
        } else {
            d = engine.logAt(0);
        }
        if (!d) { fprintf(stderr, "no seeded detection to alert on\n"); return 1; }
        // The trail, the way a tag that has been with you for 41 minutes
        // would carry it: three stops (home, a place, here) 1.3 and 0.8 km
        // apart, away from its owner for two hours, a minute of signal
        // closing in. Written onto the engine's own row, which is what the
        // card re-reads each frame. SQUACHSIM_TRAIL=0 leaves the row bare.
        {
            const char* tr = getenv("SQUACHSIM_TRAIL");
            if (!tr || atoi(tr) != 0) {
                Detection& row = *const_cast<Detection*>(d);
                const uint32_t t0 = 60000u;                       // minute 1 of uptime
                Places::reset();
                Places::forceNew(t0);
                Trail::noteSighting(row, -78, t0);
                Trail::noteSighting(row, -74, t0 + 4u * 60000u);
                Places::forceNew(t0 + 17u * 60000u);
                Trail::noteSighting(row, -72, t0 + 17u * 60000u);
                Trail::noteSighting(row, -70, t0 + 22u * 60000u);
                Places::forceNew(t0 + 34u * 60000u);
                const uint32_t tEnd = t0 + 41u * 60000u;
                for (int i = 0; i < 12; i++) Trail::noteSighting(row, (int8_t)(-78 + i * 2), tEnd - (11 - i) * 4100u);
                row.rssi = -58;
                switch (row.type) {
                    case DetectionType::AIRTAG: case DetectionType::SAMSUNG_TAG:
                    case DetectionType::GOOGLE_TAG: case DetectionType::TILE:
                        row.owner = OWNER_AWAY;
                        row.ownerMin = (uint16_t)(tEnd / 60000u - 120u);   // apart from its owner for two hours
                        break;
                    default: break;
                }
                // SQUACHSIM_OWNER=1/2/3: the tag's owner state (1 with, 2 away, 3 never set up).
                if (const char* ow = getenv("SQUACHSIM_OWNER")) row.owner = (uint8_t)atoi(ow);
                if (row.type == DetectionType::AIRTAG && row.owner == OWNER_NONE) snprintf(row.name, sizeof row.name, "Not set up");
                row.hits = 7;
                row.firstSeen = t0;
                row.lastSeen  = tEnd;
                row.active = true;
                SimClock::nowMs = tEnd;
                now = SimClock::nowMs;
                // An afternoon, so the stops read as times of day.
                if (!getenv("SQUACHSIM_EPOCH")) Clock::setEpoch(1795185780u);
            }
        }
        // SQUACHSIM_SPARK=-84:-80:...: its last minute of signal, oldest first.
        if (const char* sp = getenv("SQUACHSIM_SPARK")) {
            Detection& row = *const_cast<Detection*>(d);
            row.sparkCount = row.sparkHead = 0;
            for (const char* q = sp; q && *q; q = strchr(q, ':') ? strchr(q, ':') + 1 : nullptr) {
                row.rssi = (int8_t)atoi(q); row.spark[row.sparkHead] = row.rssi;
                row.sparkHead = (uint8_t)((row.sparkHead + 1) % Detection::SPARK_N);
                if (row.sparkCount < Detection::SPARK_N) row.sparkCount++;
            }
        }
        uiAlertInit(frame, *d);
        // The banners, the way main.cpp sets them: after init, which clears them.
        // SQUACHSIM_NEWS="IT IS BACK": a watched device's card.
        if (const char* nw = getenv("SQUACHSIM_NEWS")) { uiAlertSetWatchNews(nw, "MY KEYS"); uiAlertSetWatching(true); }
        if (alertFirst)    uiAlertSetFirst(true);
    }

    // After uiSettingsInit(), which clears any pending question.
    if (confirmRow >= 0) uiSettingsSetConfirm((SettingsRow)confirmRow);
    // --scroll drives whichever list is on screen, not just SETTINGS. Every
    // one of them clamps at the bottom now, and a flag that could only reach
    // one of the eight could only ever test one of them.
    for (int k = 0; k < scrollBy; k++) {
        if      (screen == "log")        uiLogScroll(1);
        else if (screen == "rawscan")    uiRawScanScroll(1);
        else if (screen == "light")      uiLightScroll(1);
        else if (screen == "detfilter")  uiDetFilterScroll(1);
        else if (screen == "ignorelist") uiIgnoreListScroll(1);
    }

    for (int i = 0; i < frames; i++) {
        const uint32_t tNow = now + (uint32_t)i * STEP_MS;
        if (!tick(tNow)) { usage(); return 2; }
    }

    // Capture runs on from where the warm-up left off, so a sequence is
    // continuous motion rather than N restarts of the same instant. The
    // warm-up is the expensive part (~2ms/frame) and it's paid once, so
    // asking for 45 frames costs barely more than asking for one.
    FILE* rawOut = nullptr;
    if (!rawPath.empty()) {
        rawOut = fopen(rawPath.c_str(), "wb");
        if (!rawOut) { fprintf(stderr, "failed to open %s\n", rawPath.c_str()); return 1; }
    }

    for (int s = 0; s < sequence; s++) {
        const uint32_t sNow = now + (uint32_t)(frames + s) * STEP_MS;
        tick(sNow);
        frame.pushSprite(0, 0);
        std::vector<uint8_t> rgb = toRgb888(tft.pixelsRGB565());

        if (rawOut) {
            // SQUACHSIM_RAWEVERY=n keeps one frame in n: a long film in a small file.
            static const int every = getenv("SQUACHSIM_RAWEVERY") ? atoi(getenv("SQUACHSIM_RAWEVERY")) : 1;
            if (every <= 1 || s % every == 0) fwrite(rgb.data(), 1, rgb.size(), rawOut);
            continue;
        }
        // Multi-frame PNG output gets an index suffix; a single frame
        // keeps the exact path asked for.
        std::string path = outPath;
        if (sequence > 1) {
            std::string stem = outPath, ext = ".png";
            size_t dot = outPath.rfind('.');
            if (dot != std::string::npos) { stem = outPath.substr(0, dot); ext = outPath.substr(dot); }
            char buf[16];
            snprintf(buf, sizeof(buf), "_%04d", s);
            path = stem + buf + ext;
        }
        if (!PngWriter::write(path.c_str(), W, H, rgb.data())) {
            fprintf(stderr, "failed to write %s\n", path.c_str());
            if (rawOut) fclose(rawOut);
            return 1;
        }
    }

    if (rawOut) {
        fclose(rawOut);
        // The GUI reads geometry off this line rather than assuming.
        printf("raw %dx%d rgb888 frames=%d -> %s\n", W, H, sequence, rawPath.c_str());
    } else if (sequence > 1) {
        printf("rendered '%s' -> %d frames (%dx%d, %d warm-up frames)\n",
               screen.c_str(), sequence, W, H, frames);
    } else {
        printf("rendered '%s' -> %s (%dx%d, %d warm-up frames)\n",
               screen.c_str(), outPath.c_str(), W, H, frames);
    }
    return 0;
}
