// SquachWatch-CYD PC emulator — render harness.
//
// Builds the project's real UI code (theme.cpp, squachy.cpp, ui_*.cpp)
// natively and renders a chosen screen to a PNG, so layout and sizing
// work doesn't need a 45-second build + flash + squint-at-the-device
// cycle.
//
//   ./squachsim clear out.png
//   ./squachsim alert out.png --portrait
//   ./squachsim clear out.png --bg 8 --frames 120
//   ./squachsim clear out.png --onboard
//
// What this is NOT: the detection engine behind it is a stand-in with
// no radios (see detection_sim.cpp), so this shows how screens render,
// not whether the real matching logic works.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <TFT_eSPI.h>
#include "theme.h"
#include "december.h"
#include "serious.h"
#include "sd_save.h"
#include "store_room.h"
#include "settings.h"
#include "squachy.h"
#include "pet.h"
#include "detection.h"
#include "detection_info.h"
#include "info_card.h"
#include "ui_clear.h"
#include "encounters.h"
#include "../src/alley/alley_mode.h"
#include "ui_log.h"
#include "ui_alert.h"
#include "ui_settings.h"
#include "sim_detections.h"
#include "sim_remote_id.h"
#include "trail.h"
#include "places.h"   // simMakeDetection(), for --alert on a kind the seeds lack
#include "ui_diary.h"
#include "ui_spectrum.h"
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "ui_hunt.h"
extern bool g_simHuntFeed;   // detection_sim.cpp
extern float g_simHuntAt, g_simHuntRate;
#include "ui_rawscan.h"
#include "squachmesh.h"
#include "ui_phone.h"
#include "qwerty.h"
#include "ui_meshmenu.h"
#include "mesh_ui.h"
#include "ui_bingo.h"
#include "ui_dex.h"
#include "dex.h"
#include "regulars.h"
#include "bingo.h"
#include "blackbox.h"
#include "ui_meshwarn.h"
#include "ui_meshphrase.h"
#include "ui_meshcompose.h"
#include "meshtalk.h"
#include "meshmsg.h"
#include "meshcrypto.h"
#include "ui_watchalert.h"
#include "ignore_list.h"
#include "ui_colorcheck.h"
#include "ui_diagnostics.h"
#include "gnss.h"
#include "ui_desk.h"
#include "ui_signal.h"
#include "ui_outfit.h"
#include "ui_zone.h"
#include "clock.h"
#include "ui_boot.h"
#include "ui_detfilter.h"
#include "ui_power.h"
#include "ui_security.h"
#include "ui_ignorelist.h"
#include "ui_watchlist.h"
#include "ui_notice.h"
#include "ui_busy.h"
#include "ui_battery.h"
#include "ui_sayhi.h"
#include "ui_light.h"
#include "ui_nudge.h"
#include "ui_squadupdate.h"
#include "ui_squad.h"
#include "ui_invite.h"
#include "ota_wifi.h"
#include "ota_ble.h"
#include "ui_update.h"
#include "ui_wifipass.h"
#include "daily_recap.h"
#include "guide.h"
#include "ui_outfit_unlock.h"
#include "ui_sysprops.h"
#include "ota_core.h"
#include "ui_wifinets.h"
#include "ui_logshare.h"
#include "log_share.h"
#include "ui_myalerts.h"
#include "ui_cryptid_guide.h"
#include "my_alerts.h"
#include "png_writer.h"
#include "touch_cal.h"
#include "ui_lorahome.h"
// HUMAN SENSING's screen, built with SENSE_CYD_APP on its own objects (see the
// Makefile); its header is read with the flag so the calls are declared.
#define SENSE_CYD_APP 1
#include "ui_sensing_cyd.h"
#undef SENSE_CYD_APP
void simSenseBegin(uint32_t now);   // sim/sense_cyd_sim.cpp
void simSenseStep(uint32_t now);
#include "ui_lorasettings.h"
#include "ui_lorachat.h"
#include "lora_channels.h"
#include "draw_band.h"
#include "lora_sim.h"           // the made-up band the LORA page reads
#include "news_feed.h"          // SQUACHSIM_NEWS: NEWSROOM's headlines from a file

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
        d.active = A[i].last < 0; d.hits = (uint16_t)(3 + i * 7); d.stops = A[i].stops;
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
// SQUACHSIM_DAY=n for the DAILY RECAP: n more, met through the 24 hours before
// now, as somebody who drives to work and back meets them.
static void seedToday(uint32_t epoch, int n) {
    static const uint8_t WHEN[24] = { 1, 1, 0, 0, 0, 0, 1, 2, 9, 16, 5, 4, 5, 11, 7, 4, 5, 9, 22, 14, 6, 4, 3, 2 };   // oldest hour first
    static const struct { DetectionType t; uint8_t in; } W[] = { { DetectionType::RING, 30 }, { DetectionType::CAMERA, 22 }, { DetectionType::IBEACON, 16 },
        { DetectionType::AIRTAG, 9 }, { DetectionType::FLOCK, 8 }, { DetectionType::TILE, 6 }, { DetectionType::SAMSUNG_TAG, 4 }, { DetectionType::META, 3 }, { DetectionType::DRONE, 2 } };
    int sum = 0; for (uint8_t v : WHEN) sum += v;
    for (int k = 0; k < n; k++) {
        int at = (int)((long)k * sum / n), h = 0; while (at >= WHEN[h]) at -= WHEN[h++];
        Clock::setEpoch(epoch - (uint32_t)(23 - h) * 3600u - 1800u + (uint32_t)(at * 1700 / WHEN[h]));
        int w = (k * 37 + k / 7) % 100, i = 0; while (w >= W[i].in) w -= W[i++].in;
        Detection d{};
        d.mac[0] = 0xC0; d.mac[4] = (uint8_t)(k >> 8); d.mac[5] = (uint8_t)k; d.type = W[i].t; d.rssi = -70; d.hits = 3;
        BlackBox::noteDetection(d, false);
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
        // The last half minute: one coming closer, one moving off, one holding.
        for (int k = 0; k < Detection::SPARK_N; k++) d.spark[k] = (int8_t)(d.rssi - (k < 9 ? (i % 3 == 0 ? 9 : i % 3 == 1 ? -9 : 1) : 0));
        d.sparkCount = Detection::SPARK_N;
        eng.postBle(d);
        // The Ring is a regular: seen on three days, so the LOG names it.
        if (seeds[i].type == DetectionType::RING)
            for (uint32_t k = 0, day = getenv("SQUACHSIM_EPOCH") ? (uint32_t)(strtoul(getenv("SQUACHSIM_EPOCH"), nullptr, 10) / 86400) - 3 : 20000; k < 3; k++) Regulars::noteOnDay(d.mac, d.type, day + k);
    }

    // Give the drone an actual Remote ID broadcast to have decoded, through
    // the REAL decoder (sim/sim_remote_id.h, shared with the web emulator), so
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
#if SQW_SERIOUS
        v = Serious::look(v);   // what the frame push's colour table does on a board
#endif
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

// One fix burst from sim/gps_sample.nmea, for --gps: satellites in view, a
// GGA with a fix and an RMC with the date.
static void gpsFeed(uint32_t nowMs) {
    // SQUACHSIM_GPSHUNT=n: no fix yet, n satellites heard. n:ms: that many
    // after ms, one at a time, and then the fix.
    static uint32_t from = 0;
    if (!from) from = nowMs;
    const char* hunt = getenv("SQUACHSIM_GPSHUNT");
    const char* till = hunt ? strchr(hunt, ':') : nullptr;
    if (hunt && (!till || nowMs - from < (uint32_t)atoi(till + 1))) {
        const int n = till ? (int)((uint64_t)atoi(hunt) * (nowMs - from) / (uint32_t)atoi(till + 1)) : atoi(hunt);
        auto send = [nowMs](std::string s) {
            uint8_t sum = 0;
            for (char c : s) sum ^= (uint8_t)c;
            char end[8]; snprintf(end, sizeof end, "*%02X", sum);
            Gnss::sentence(("$" + s + end).c_str(), nowMs);
        };
        const int pages = n > 4 ? (n + 3) / 4 : 1;
        for (int p = 0; p < pages; p++) {
            std::string s = "GNGSV," + std::to_string(pages) + "," + std::to_string(p + 1) + "," + std::to_string(n > 4 ? n : 4);
            for (int i = p * 4; i < p * 4 + 4 && i < (n > 4 ? n : 4); i++) s += "," + std::to_string(i + 1) + ",45,120," + (i < n ? "24" : "");
            send(s);
        }
        send("GNGGA,120000.000,,,,,0,00,99.9,,M,,M,,");
        return;
    }
    static const char* const BURST[] = {
        "$GNGSV,1,1,04,02,45,120,24,05,30,210,29,12,60,045,34,15,20,300,39*67",
        "$GNGGA,120000.000,3351.4000,S,15112.9000,E,1,08,1.2,25.3,M,22.1,M,,*6D",
        "$GNRMC,120000.000,A,3351.4000,S,15112.9000,E,0.12,85.3,061026,,,A*6F",
    };
    for (const char* line : BURST) Gnss::sentence(line, nowMs);
}

// SQUACHSIM_LORACH: the channel chip's pick for network `net` (0 Meshtastic,
// 1 MeshCore), set the way a tap leaves it -- by name in the settings store --
// and both picks cleared first, because the NVS shim may remember a run.
static void simLoraPick(uint8_t net) {
    Settings::setLoraTxChan(false, "");
    Settings::setLoraTxChan(true, "");
    if (const char* ch = getenv("SQUACHSIM_LORACH")) Settings::setLoraTxChan(net != 0, ch);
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
        "  screens: clear log alert settings detfilter power diary hunt rawscan watchalert colorcheck boot phone meshmenu meshwarn bingo dex touchcal icons lora\n"
        "  lora              the T-Deck's LORA page on a made-up band (sim/lora_sim.cpp), at\n"
        "                    Bluff Creek; render it --size 320x240. --tab 1 opens MESHCORE.\n"
        "                    SQUACHSIM_LORAQUIET=s: no packets for s seconds before the capture\n"
        "                    SQUACHSIM_LORATYPE=TEXT: typed from the capture, then Enter\n"
        "                    SQUACHSIM_LORATX=1: LORA TX on; SQUACHSIM_LORANEW=n: the NEW badge\n"
        "                    SQUACHSIM_LORACH=name: the channel chip picks that channel of the\n"
        "                    open tab's network (Yowie, #sasquatch, RidgeCrew); unset = default\n"
        "  lorachat          the T-Deck's LORA CHATS with its compose line (--size 320x240);\n"
        "                    --tab, SQUACHSIM_LORATYPE, SQUACHSIM_LORATX and SQUACHSIM_LORACH as lora\n"
        "  lorasettings      the T-Deck's LORA SETTINGS page (--size 320x240): --scroll n moves it n rows,\n"
        "                    --tap f:x:y taps it, SQUACHSIM_LORATYPE types into an open edit line\n"
        "                    ('|' is Enter), SQUACHSIM_LORAREST=1 says the radios are resting\n"
        "  dex               --pose N opens entry N\'s card (1-17); 0 is the index\n"
        "  myalerts          MY ALERTS with three patterns (SQUACHSIM_MYALERTS_EMPTY=1: none)\n"
        "  fieldguide        the CRYPTID FIELD GUIDE, nobody found yet; --pet 7 renders it with\n"
        "                    Mothman found (--pet 7 on clear puts him out; --outfit 20/21 his two)\n"
        "  alertkbd          ...and its keyboard, typing a pattern\n"
        "  touchcal          the touch calibration, played by a scripted finger:\n"
        "                    --frames skips that many 66 ms frames, --sequence films\n"
        "  --portrait        render 240x320 instead of 320x240\n"
        "  --size WxH        render at another panel size, e.g. 480x320 for the 3.5in\n"
        "  --qwerty          phone screen: the QWERTY board, not the keypad\n"
        "  --msgs            messages on, with a phrase set\n"
        "  --inbox N         ...and canned line N just arrived from the visitor\n"
        "  --inboxtext TEXT  ...or this typed message did (A-Z 0-9 .,?!'-, up to 48)\n"
        "  --phrase-mode N   phrase screen: 0 show, 1 rolled, 2 picking a word, 3 picking a letter\n"
        "  --bg N            background style 0..9 (see Settings::Background)\n"
        "  --theme N         palette index\n"
        "  --skin N          the alert card's window: 0 TRAIL, 1-11 the skins (alert_skin.h)\n"
        "  --motion N        the alert card's opening: 0 animated, 2 none\n"
        "  SQUACHSIM_BROWSE=1  the alert card as ALERT CARD > STYLE shows it: the browser strip\n"
        "  --plain           a plain desk behind the alert card's window\n"
        "  --alert N         DetectionType the ALERT screen fires on\n"
        "  --first / --night / --lastfree   the ALERT card's banners\n"
        "                    SQUACHSIM_SNOOZE=1: SNOOZE tapped, the four time chips up\n"
        "                    SQUACHSIM_QUEUE=N: N catches waiting, the last arriving 1 s in\n"
        "                    SQUACHSIM_TOAST=\"HEAD|sub\": a toast over CLEAR\n"
        "  --noseed          no detections at all -- CLEAR's idle state\n"
        "  --gps             a fresh GPS fix: CLEAR's GPS label, DIAGNOSTICS' GPS lines,\n"
        "                    the ALERT card's place\n"
        "  --pet N           companion: 0 off, 1 VAPOR SHAGGY, 2 the yeti, 3 C1iPPY, 4 T0@$TY, 5 the ball, 6 MEATY\n"
        "  --peer N          draw a visiting SquachMesh peer in outfit N\n"
        "  --peername NAME   give that visitor a custom name\n"
        "  --crowd N         clear screen: N squad members in range, roaming with ours\n"
        "  --ondesk          desk screen: the squad under the clock (DESK MODE > SQUAD ON DESK)\n"
        "  --beacons         turn IBEACON on, which gives it a counter column\n"
        "  --from NAME       sysprops screen: heard from that squad member, not the site\n"
        "  --frames N        animation warm-up frames before capture (default 90)\n"
        "  --onboard         let Squachy's first-boot walkthrough run\n"
        "  --sequence N      capture N consecutive frames instead of one\n"
        "  --tap F:X:Y       tap x,y on frame F: Squachy if he is there, else the background\n"
        "  --raw PATH        write raw RGB888 frames to PATH instead of PNGs --\n"
        "                    what the GUI consumes, no encode/decode on either side\n");
}

namespace Squachy { extern uint32_t t3DejaEvery; }

int main(int argc, char** argv) {
    if (argc < 2) { usage(); return 2; }
    std::string screen  = argv[1];
    std::string outPath = (argc > 2 && argv[2][0] != '-') ? argv[2] : "squachsim.png";

    bool portrait = false, onboard = false, showoff = false, qwerty = false;
    // Messages: --msgs switches them on with a phrase set; --inbox N also
    // delivers canned line N from the visitor, through the real receive path.
    bool msgs = false;
    int inboxLine = -1, phraseMode = -1;
    std::string sizeArg;   // --size WxH: render at another panel size
    int confirmRow = -1;   // settings screen: put a confirm panel up
    int scrollBy = 0;      // settings screen: scroll down N rows first
    int bg = -1, themeIdx = -1, frames = 90, sequence = 1, outfitIdx = -1, poseIdx = -1, petIdx = -1;
    int skinIdx = -1, motionIdx = -1; bool plainDesk = false;
    // Background taps to inject during the warm-up, as frame:x:y. Every egg
    // (the lodge, the moon, the gold toaster, the starfield eye, the aquarium
    // shark) is reached through Theme::backgroundTap(), and until this flag
    // none of them could be exercised without a finger on glass.
    struct TapAt { int f, x, y; };
    TapAt taps[6]; int tapN = 0;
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
    bool alertFirst = false, alertNight = false, alertLastFree = false;
    // --noseed leaves the engine empty. The CLEAR screen has two states
    // now -- the headline only draws when something is actually live --
    // and with detections always seeded the emulator could not render
    // the idle one at all. Same gap --alert filled from the other side.
    bool noSeed = false;
    // --gps: a fresh fix from the sample file's sentences, fed just before
    // each captured frame, so CLEAR, DIAGNOSTICS and ALERT show it.
    bool gps = false;
    // SPIKE: --peer N draws a visiting Squachy in outfit N beside our own,
    // both at SMALL. No radio involved -- the point is to find out whether
    // two of him fit and whether the renderer survives being called twice.
    int peerOutfit = -1;
    // A custom name for the visitor, so the nameplate under his feet shows
    // the thing custom names exist for: a name that travelled here from
    // somebody else's device.
    std::string peerName;
    int crowdN = 0;
    int tabIdx = 0;
    bool beacons = false;
    bool onDesk  = false;
    std::string heardFrom;
    std::string inboxText;
    // --type feeds the payphone a tap sequence: digits are key presses,
    // "." waits past the multi-tap window. Typing is the feature; a screen
    // that only renders proves nothing about it.
    std::string typeSeq;
    std::string rawPath;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--portrait") portrait = true;
        else if (a == "--qwerty") qwerty = true;
        else if (a == "--msgs") msgs = true;
        else if (a == "--inbox" && i + 1 < argc) inboxLine = atoi(argv[++i]);
        else if (a == "--phrase-mode" && i + 1 < argc) phraseMode = atoi(argv[++i]);
        else if (a == "--onboard") onboard = true;
        else if (a == "--bg" && i + 1 < argc) bg = atoi(argv[++i]);
        else if (a == "--theme" && i + 1 < argc) themeIdx = atoi(argv[++i]);
        else if (a == "--skin" && i + 1 < argc) skinIdx = atoi(argv[++i]);
        else if (a == "--motion" && i + 1 < argc) motionIdx = atoi(argv[++i]);
        else if (a == "--plain") plainDesk = true;
        else if (a == "--outfit" && i + 1 < argc) outfitIdx = atoi(argv[++i]);
        else if (a == "--pet" && i + 1 < argc) petIdx = atoi(argv[++i]);
        else if (a == "--pose" && i + 1 < argc) poseIdx = atoi(argv[++i]);
        else if (a == "--frames" && i + 1 < argc) frames = atoi(argv[++i]);
        else if (a == "--sequence" && i + 1 < argc) sequence = atoi(argv[++i]);
        else if (a == "--raw" && i + 1 < argc) rawPath = argv[++i];
        else if (a == "--showoff") showoff = true;
        else if (a == "--confirm" && i + 1 < argc) confirmRow = atoi(argv[++i]);
        else if (a == "--info" && i + 1 < argc) infoType = atoi(argv[++i]);
        else if (a == "--alert" && i + 1 < argc) alertType = atoi(argv[++i]);
        else if (a == "--first") alertFirst = true;
        else if (a == "--night") alertNight = true;
        else if (a == "--lastfree") alertLastFree = true;
        else if (a == "--noseed") noSeed = true;
        else if (a == "--gps") gps = true;
        else if (a == "--peer" && i + 1 < argc) peerOutfit = atoi(argv[++i]);
        else if (a == "--peername" && i + 1 < argc) peerName = argv[++i];
        else if (a == "--crowd" && i + 1 < argc) crowdN = atoi(argv[++i]);
        else if (a == "--tab" && i + 1 < argc) tabIdx = atoi(argv[++i]);
        else if (a == "--beacons") beacons = true;
        else if (a == "--ondesk") onDesk = true;
        else if (a == "--from" && i + 1 < argc) heardFrom = argv[++i];
        else if (a == "--inboxtext" && i + 1 < argc) inboxText = argv[++i];
        else if (a == "--type" && i + 1 < argc) typeSeq = argv[++i];
        else if (a == "--scroll" && i + 1 < argc) scrollBy = atoi(argv[++i]);
        else if (a == "--tap" && i + 1 < argc && tapN < 6) {
            int tf = 0, tx = 0, ty = 0;
            if (sscanf(argv[++i], "%d:%d:%d", &tf, &tx, &ty) == 3) taps[tapN++] = { tf, tx, ty };
            else fprintf(stderr, "--tap wants frame:x:y" "\n");
        }
        else if (a == "--size" && i + 1 < argc) sizeArg = argv[++i];
    }
    if (sequence < 1) sequence = 1;
    // SQUACHSIM_XMAS=1 shows the December look whatever the date (december.h).
    if (const char* xm = getenv("SQUACHSIM_XMAS")) December::setForce((uint8_t)atoi(xm));

    // --size WxH renders at another panel's dimensions. Every screen already
    // composes itself against t.width()/t.height(), so this shows the 3.5"'s
    // 480x320 here -- and catches text running off the end of a row -- without
    // flashing a board and squinting at it.
    int W = portrait ? 240 : 320;
    int H = portrait ? 320 : 240;
    if (!sizeArg.empty()) {
        int sw = 0, sh = 0;
        if (sscanf(sizeArg.c_str(), "%dx%d", &sw, &sh) == 2 && sw > 63 && sh > 63) { W = sw; H = sh; Theme::setCompact(H < 200); Theme::setLarge((W < H ? W : H) >= 320); Theme::setStillBackdrop(getenv("SQUACHSIM_STILL") != nullptr); }
        else { fprintf(stderr, "--size wants WxH, e.g. 480x320" "\n"); return 2; }
    }

    TFT_eSPI tft(W, H);
    tft.init();
    tft.setRotation(portrait ? 0 : 1);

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
    // Settings' own cycle* mutators are the only public way in, so walk
    // them to the requested index rather than reaching past the API.
    if (themeIdx >= 0) while ((int)Settings::paletteIndex() != themeIdx % (int)Theme::PALETTE_COUNT) Settings::cyclePalette();
    // The alert card's window (Settings > APPEARANCE > ALERT CARD): --skin N
    // (0 TRAIL, 1..11 the skins), --motion N (0 FULL, 1 OPENING ONLY, 2 OFF),
    // --plain for a plain desk behind it.
    if (skinIdx >= 0) Settings::setAlertSkin((uint8_t)skinIdx);
    if (motionIdx >= 0 && (motionIdx != 2) != Settings::alertAnimate()) Settings::toggleAlertAnimate();
    if (plainDesk == Settings::alertSunset()) Settings::toggleAlertSunset();
    // SQUACHSIM_BORING=1: BORING MODE on -- the backdrop with nobody on it.
    if (getenv("SQUACHSIM_BORING") && !Settings::boringMode()) Settings::toggleBoringMode();
    if (bg >= 0) {
        const int want = bg % (int)Settings::BACKGROUND_COUNT;
        // BLACK only exists while BORING MODE is on, so asking for it here
        // means asking for that mode too -- which is also the honest render,
        // since it is the only way a real device can show this screen.
        if (want == (int)Settings::Background::BLACK && !Settings::boringMode())
            Settings::toggleBoringMode();
        // Bounded. This used to spin until it matched, which was fine while
        // every index was reachable and became an infinite loop the moment
        // one was not.
        for (int i = 0; i < (int)Settings::BACKGROUND_COUNT; i++) {
            if ((int)Settings::background() == want) break;
            Settings::cycleBackground();
        }
        // A retired slot is still a valid number but no longer in the ring,
        // so the loop above runs out and leaves you looking at whatever it
        // stopped on. Silently rendering a different background than the one
        // asked for is how a screenshot ends up mislabelled.
        if ((int)Settings::background() != want)
            fprintf(stderr, "--bg %d is not selectable (retired?) -- rendered %s instead\n",
                    want, Settings::backgroundName(Settings::background()));
    }

    // Outfits are gated behind lifetime-detection thresholds, so unlock
    // the lot before walking to the one asked for -- same "use the
    // public mutators rather than reach past the API" approach the
    // theme/background options above take.
    if (outfitIdx >= 0) {
        Squachy::unlockAllOutfits();
        Squachy::wearOutfit((uint8_t)outfitIdx);
        // The master unlock lights the aura too. A render of an outfit is a
        // render of the outfit -- the gallery, the demo clips -- so put it
        // out unless SQUACHSIM_LEGEND asked for it.
        if (!getenv("SQUACHSIM_LEGEND") && Settings::auraShown()) Settings::toggleAura();
    }
    // --pet N picks the companion: 0 off, 1 VAPOR SHAGGY, 2 the yeti. The
    // unlock comes with it, the same way --outfit unlocks what it selects.
    if (petIdx >= 0) {
        Squachy::unlockPet();
        if (petIdx == (int)Squachy::PetId::CLIPPY) Squachy::unlockClippy(nullptr);
        if (petIdx == (int)Squachy::PetId::TOASTER) Squachy::unlockToaster(nullptr);
        if (petIdx == (int)Squachy::PetId::BALL) Squachy::unlockBall();
        if (petIdx == (int)Squachy::PetId::MEATY) Squachy::unlockMeaty(nullptr);
        if (petIdx == (int)Squachy::PetId::MOTHMAN) Squachy::unlockMothman();
        // Saved as the choice, card or not, as a board that restarts has her:
        // with no pack (SQUACH_PACK=/nowhere) the stock pet stands in.
        if (petIdx == (int)Squachy::PetId::ALLEY_CAT) Squachy::chooseAlleyCat();
        else for (int k = 0; k < (int)Squachy::PetId::COUNT && (int)Squachy::petChoice() != petIdx; k++) Squachy::cyclePet();
    }

    SquachMesh::Peer guest{};
    if (peerOutfit >= 0) {
        guest.nick = 4; guest.outfit = (uint8_t)peerOutfit; guest.shade = 1;
        guest.custom = !peerName.empty();
        // SQUACHSIM_PEERAURA=1: the visitor is a Legend with his aura lit.
        guest.aura = getenv("SQUACHSIM_PEERAURA") != nullptr;
        // SQUACHSIM_PEERPHONE=1: the visitor is a phone, and wears the headset.
        guest.phone = getenv("SQUACHSIM_PEERPHONE") != nullptr;
        snprintf(guest.name, sizeof(guest.name), "%s", peerName.c_str());
        uiClearSetGuest(&guest);
    }
    // SQUACHSIM_GOBLIN=Name[,level,hue,hat,hoard]: a Network Goblin Scout
    // goblin visits instead (goblin.h). "Mock,12,200,0,0" is issue #37's.
    static Goblin::Visitor goblin{};
    if (const char* gs = getenv("SQUACHSIM_GOBLIN")) {
        unsigned lv = 12, hue = 85, hat = 3, hoard = 4;
        char nm[16] = "";
        sscanf(gs, "%15[^,],%u,%u,%u,%u", nm, &lv, &hue, &hat, &hoard);
        goblin.id = 0x12345678u; goblin.level = (uint16_t)lv; goblin.hue = (uint8_t)hue;
        goblin.hat = (uint8_t)(hat & 31); goblin.hoard = (uint8_t)(hoard & 7);
        snprintf(goblin.name, sizeof goblin.name, "%s", nm);
        uiClearSetGoblin(&goblin);
    }

    // Messages go through the real runtime and the real receive path; only
    // the cipher is a stand-in (sim/meshcrypto_sim.cpp). Set, not toggled,
    // because the NVS shim may remember a previous run.
    MeshTalk::begin();
    {
        const bool want = msgs || inboxLine >= 0 || !inboxText.empty();
        if (Settings::messagesOn() != want) Settings::toggleMessages();
        if (want) MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
        if (want && getenv("SQUACHSIM_TX")) {           // and able to answer
            const uint8_t own[6] = { 0x24, 0x0A, 0xC4, 0x09, 0x09, 0x09 };
            MeshTalk::setOwnMac(own);
            Settings::setMeshConsent(true);
            if (!Settings::meshTransmit()) Settings::cycleMeshTransmit();
        }
    }
    if (inboxLine >= 0) {
        const uint8_t from[6] = { 0x24, 0x0A, 0xC4, 0xBF, 0x00, 0x7E };
        uint8_t f[MeshMsg::CANNED_FRAME_LEN];
        const size_t n = MeshMsg::sealCanned(MeshCrypto::impl(), from, 1,
                                             (uint8_t)inboxLine, f, sizeof f);
        MeshTalk::onFrame(from, f, n, peerName.empty() ? "BIGFOOT" : peerName.c_str());
        MeshTalk::tick(millis());
    }
    if (!inboxText.empty()) {
        // Every part, through the same receive path a board's scan feeds.
        const uint8_t from[6] = { 0x24, 0x0A, 0xC4, 0xBF, 0x00, 0x7E };
        const uint8_t total = MeshMsg::textParts(inboxText.c_str());
        if (!total) fprintf(stderr, "--inboxtext: not a message\n");
        for (uint8_t p = 0; p < total; p++) {
            uint8_t f[MeshMsg::TEXT_FRAME_LEN];
            const size_t n = MeshMsg::sealTextPart(MeshCrypto::impl(), from, 10 + p,
                                                   inboxText.c_str(), p, total, f, sizeof f);
            MeshTalk::onFrame(from, f, n, peerName.empty() ? "BIGFOOT" : peerName.c_str());
        }
        MeshTalk::tick(millis());
    }

    if (crowdN > 0) {
        // The same seeding the roster uses: an advert so Mesh knows the look,
        // a HELLO so the board counts them as squad, all heard just now so
        // every one of them is in range. CROWD is raised until they all fit.
        if (!Settings::meshDetect()) Settings::cycleMeshDetect();
        if (!Settings::messagesOn()) Settings::toggleMessages();
        MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
        for (int g = 0; g < 10 && (Settings::meshCrowd() < crowdN + 1); g++) Settings::cycleMeshCrowd();
        static const char* const NAMES[7] = { "BIGFOOT", nullptr, "YETI", "MOTHMAN", nullptr, "NESSIE", "WENDIGO" };
        uint32_t ctr = 100;
        for (int k = 0; k < crowdN && k < 7; k++) {
            const uint8_t mac[6] = { 0x24, 0x0A, 0xC4, (uint8_t)(k + 1), 0x00, (uint8_t)(k + 1) };
            SquachMesh::Peer p{};
            p.nick = (uint8_t)(3 + k * 2); p.outfit = (uint8_t)((k * 5 + 1) % Squachy::outfitCount()); p.shade = (uint8_t)(k % 4);
            if (NAMES[k]) { p.custom = true; snprintf(p.name, sizeof p.name, "%s", NAMES[k]); }
            p.aura = k == 0 && getenv("SQUACHSIM_PEERAURA") != nullptr;   // the first of them, the Legend
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, mac, millis());
            uint8_t f[MeshMsg::FRAME_MAX];
            const uint8_t hv[3] = { 1, 7, 9 };
            const size_t n = MeshMsg::sealHello(MeshCrypto::impl(), mac, ctr++, hv, f, sizeof f);
            MeshTalk::onFrame(mac, f, n, NAMES[k] ? NAMES[k] : "");
        }
        MeshTalk::tick(millis());
    }

    // Set rather than toggled: the NVS shim may remember a previous run.
    if (onDesk != Settings::deskSquad()) Settings::toggleDeskSquad();
    // The desk's HOW MANY follows --crowd, the way the main screen's does.
    for (int g = 0; g < 10 && Settings::deskCrowd() != Settings::meshCrowd(); g++) Settings::cycleDeskCrowd();
    if (getenv("SQUACHSIM_FULLVISIT") && !Settings::deskFullVisit()) Settings::toggleDeskFullVisit();
    // SQUACHSIM_LEGEND=1: the Legend look, aura and all, without the catches.
    if (getenv("SQUACHSIM_LEGEND")) Squachy::previewLegend(true);
    // SQUACHSIM_DEJA=ms brings TH3 0N3's deja vu cat round that often.
    if (const char* dj = getenv("SQUACHSIM_DEJA")) Squachy::t3DejaEvery = (uint32_t)atoi(dj);
    // SQUACHSIM_BATT=54 (or 54c, on the cable): a battery for the lava lamp,
    // the way the CBDs and the watch report theirs. Unset: no battery, as on
    // the CYDs, and the screen is unchanged.
    if (getenv("SQUACHSIM_BATT")) uiClearSetBatterySource([](uint8_t& pct, bool& chg) {
        const char* b = getenv("SQUACHSIM_BATT");
        pct = (uint8_t)atoi(b);
        chg = strchr(b, 'c') != nullptr;
        return true;
    });
    // SQUACHSIM_BATTMIN=140: and this long left (or until full), instead of ten
    // minutes of watching it.
    if (const char* bm = getenv("SQUACHSIM_BATTMIN")) uiBatteryPretend = atoi(bm);
    // SQUACHSIM_PRIVACY=1: PRIVACY MODE on, for shots of the masked screens.
    if (getenv("SQUACHSIM_PRIVACY") && !Settings::privacyMode()) Settings::togglePrivacyMode();
    // SQUACHSIM_TERMINAL=1: TERMINAL MODE on (the dashboard in Squachy's place).
    // Set either way, since the NVS shim may remember a previous run.
#if SQW_SERIOUS
    // SQUACHSIM_STAR=1: the 3D Squachy.
    if (getenv("SQUACHSIM_STAR") && !Settings::starLook()) Settings::toggleStarLook();
    // SQUACHSIM_SERIOUS=0..2: SERIOUS MODE on, in that look.
    { extern void uiTerminalAirSim(int, uint8_t); for (int i = 0; i < 60; i++) uiTerminalAirSim(i, (uint8_t)(14 + i * 13 % 11 + (i > 22 && i < 34 ? 30 + i * 7 % 13 : 0))); }
    Settings::setSerious(false);
    // SQUACHSIM_BTNLOOK=N: BUTTON STYLE. SQUACHSIM_FINGER="x,y": a finger resting there.
    if (const char* bl = getenv("SQUACHSIM_BTNLOOK")) for (int n = atoi(bl); Settings::buttonLook() != n && n < Theme::LOOK_COUNT; ) Settings::cycleButtonLook();
    if (const char* fg = getenv("SQUACHSIM_FINGER")) { int fx = -1, fy = -1; if (sscanf(fg, "%d,%d", &fx, &fy) == 2) Theme::setFinger(fx, fy); }
    if (const char* sr = getenv("SQUACHSIM_SERIOUS")) { Settings::setSerious(true); while (Settings::seriousLook() != atoi(sr) % 3) Settings::stepSeriousLook(); Settings::setSeriousLog(getenv("SQUACHSIM_SERLOG") != nullptr); }
    else
#endif
    if ((getenv("SQUACHSIM_TERMINAL") != nullptr) != Settings::boringMode()) Settings::toggleBoringMode();
    // SQUACHSIM_TMSORT=3 (or 3-): the terminal LOG sorted by that heading, 0 TIME .. 3 dBm; '-' flips it.
    if (const char* ts = getenv("SQUACHSIM_TMSORT")) uiTerminalSetSort((uint8_t)atoi(ts), strchr(ts, '-') ? -1 : 1);
    // SQUACHSIM_CLASSIC=1: DETECTIONS set to CLASSIC (NEARBY and the full counter rows).
    if (getenv("SQUACHSIM_CLASSIC")) while (Settings::detXp()) Settings::cycleDetStyle();
    if (getenv("SQUACHSIM_WORDS")) while (!Settings::pillWords()) Settings::cycleDetStyle();     // TOP BOXES: WORDS
    // SQUACHSIM_FONTS=mtbs: the FONTS page's four sliders, one digit each for
    // MENUS, TEXT, BUTTONS, BUBBLES -- 0..4 for -2..+2, 2 as built.
    // SQUACHSIM_FONTPREVIEW=k: which kind the page's preview box shows.
    if (const char* fp = getenv("SQUACHSIM_FONTPREVIEW")) uiSettingsSetFontPreview((uint8_t)atoi(fp));
    // SQUACHSIM_FONTFACES=mtbsx: a face per kind, 0 as built, 1 PIXEL, 2 SMOOTH.
    if (const char* ff = getenv("SQUACHSIM_FONTFACES"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && ff[i]; i++)
            Settings::setFontFace((Settings::FontKind)i, (uint8_t)(ff[i] - '0'));
    if (const char* f = getenv("SQUACHSIM_FONTS"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && f[i]; i++)
            Settings::setFontStep((Settings::FontKind)i, (uint8_t)(f[i] - '0'));
    // SQUACHSIM_HEADSUP=TYPE|NAME: a squad heads-up arriving, the way
    // main.cpp shows one (banner plus Squachy's line), e.g. 1|NESSIE for a
    // Flock. The banner is drawn on CLEAR only while this is set.
    static char huSub[40], huLine[40];
    const bool headsUp = getenv("SQUACHSIM_HEADSUP") != nullptr;
    if (headsUp) {
        int ty = 0; char who[16] = "NESSIE";
        sscanf(getenv("SQUACHSIM_HEADSUP"), "%d|%15s", &ty, who);
        const char* what = detectionTypeName((DetectionType)ty);
        snprintf(huSub, sizeof huSub, "%s near %s", what, who);
        snprintf(huLine, sizeof huLine, "%s says: %s!", who, what);
        Theme::showToast("HEADS-UP", huSub, Theme::AMBER, 8000);
        Squachy::announce(huLine);
    }
    // SQUACHSIM_POWEROFF=1: the note the Freenove S3 boards show while BOOT
    // is held toward POWER OFF, for the release clip.
    if (getenv("SQUACHSIM_POWEROFF")) Theme::showToast("POWER OFF", "KEEP HOLDING BOOT", Theme::AMBER, 8000);
    // SQUACHSIM_TOAST="HEAD|sub": any toast over CLEAR, for a release clip
    // (the SNOOZED one the alert card leaves behind).
    static char toastHead[24], toastSub[40];
    const bool simToast = getenv("SQUACHSIM_TOAST") != nullptr;
    if (simToast) {
        sscanf(getenv("SQUACHSIM_TOAST"), "%23[^|]|%39[^\n]", toastHead, toastSub);
        Theme::showToast(toastHead, toastSub, Theme::AMBER, 8000);
    }
    // SQUACHSIM_SAY="LINE": a line in his bubble as the screen opens, for
    // comparing bubble sizes across panels.
    // SQUACHSIM_SQSIZE=n: n presses of the SQUACHY SIZE button first.
    if (const char* z = getenv("SQUACHSIM_SQSIZE")) for (int i = atoi(z); i > 0; i--) Settings::cycleSquachySize();
    if (const char* say = getenv("SQUACHSIM_SAY")) Squachy::announce(say);
    // SQUACHSIM_ENCOUNTER=n: random encounter n (encounters.h's order) starts
    // with the capture, as if the dice had just picked it.
    if (const char* en = getenv("SQUACHSIM_ENCOUNTER")) Encounters::force((Encounters::Kind)atoi(en));
    // SQUACHSIM_FREEROLL=1 puts the free roll's die on the floor, 0 takes it
    // away. Unset, it is as the last run left it (a fresh one has it waiting).
    if (const char* fr = getenv("SQUACHSIM_FREEROLL")) Encounters::setFree(atoi(fr) != 0);
    // SQUACHSIM_HUSH=1: he stands still and keeps quiet, as during a visit
    // (Squachy::setHush), so a lab clip can put its own scene around him.
    if (getenv("SQUACHSIM_HUSH")) Squachy::setHush(true);
    // SQUACHSIM_CLIPCATCH=TYPE: C1iPPY has just seen a catch of that type and
    // has his expert opinion ready.
    if (const char* cc = getenv("SQUACHSIM_CLIPCATCH")) Pet::noteCatch((uint8_t)atoi(cc));
    // SQUACHSIM_YETI=0 or 1: the yeti pet (--pet 2) comes straight on and
    // dances the disco (0) or the floss (1).
    if (const char* yd = getenv("SQUACHSIM_YETI")) Pet::yetiDance((int8_t)atoi(yd));
    // SQUACHSIM_VAPOR=0..7: VAPOR SHAGGY (--pet 1) comes on doing that job.
    if (const char* vj = getenv("SQUACHSIM_VAPOR")) Pet::vaporJob((int8_t)atoi(vj));
    // SQUACHSIM_MEATY=0..3: MEATY (--pet 6) does the igloo, the hot dog,
    // Shake it, or splits into three.
    if (const char* mw = getenv("SQUACHSIM_MEATY")) Pet::meatyAct((int8_t)atoi(mw));
    // SQUACHSIM_JAIL=1: arrested as the screen opens, sirens and all; =2 is
    // already serving, the ball in place.
    if (const char* jl = getenv("SQUACHSIM_JAIL")) {
        if (atoi(jl) == 2) Squachy::jailStart();
        else Pet::arrest(SimClock::nowMs ? SimClock::nowMs : 1);
    }
    // SQUACHSIM_LTBRIGHT=N: the STATUS LIGHT's BRIGHTNESS step, 1..7.
    if (const char* lb = getenv("SQUACHSIM_LTBRIGHT"))
        for (int g = 0; g < 8 && Settings::lightBrightness() != atoi(lb); g++) Settings::cycleLightBrightness();
    // SQUACHSIM_CLOCK="font,size,backdrop", e.g. "1,2,3" for large Bangers over toasters.
    if (const char* ck = getenv("SQUACHSIM_CLOCK")) {
        int f = 0, z = 1, b = 0;
        sscanf(ck, "%d,%d,%d", &f, &z, &b);
        for (int g = 0; g < 4 && Settings::clockFont() != f; g++)     Settings::cycleClockFont();
        for (int g = 0; g < 4 && Settings::clockSize() != z; g++)     Settings::cycleClockSize();
        for (int g = 0; g < 8 && Settings::clockBackdrop() != b; g++) Settings::cycleClockBackdrop();
    }
    // SQUACHSIM_DESKALERT=0|1|2: DESK ALERT as CARD, BIG CARD or FULL SCREEN.
    if (const char* da = getenv("SQUACHSIM_DESKALERT")) {
        const int want = atoi(da);
        for (int g = 0; g < 3; g++) {
            const int now = Settings::deskAlertFull() ? 2 : Settings::deskAlertBig() ? 1 : 0;
            if (now == want) break;
            Settings::cycleDeskAlert();
        }
    }
    // Off by default on the board, so the counter column only exists when
    // somebody has asked for the type.
    if (beacons && !Settings::typeEnabled(DetectionType::IBEACON))
        Settings::toggleType(DetectionType::IBEACON);

    DetectionEngine engine;
    Theme::pageEngine(&engine);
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

    if (onboard) Squachy::trigger(Squachy::Event::BOOTED);
    if (getenv("SQUACHSIM_NEWSTIP")) Squachy::armNewsTip();   // he brings up NEWSROOM, 20 s in
    // Runs every pose he has back to back, which is the only way to see
    // the whole set -- most are gated behind random idle rolls.
    if (showoff) Squachy::startShowOff();

    // Backgrounds (matrix rain, starfield, aquarium, fire...) and
    // Squachy's idle animation all build state across frames -- a single
    // tick renders a half-empty scene that looks nothing like the real
    // device. Warm up by ticking with advancing time, then capture the
    // last frame.
    const uint32_t STEP_MS = 33;   // ~30fps, close to the device's real loop rate
    uint32_t now = millis();
    // SQUACHSIM_T0 pins the first frame's time as well, so two renders of the
    // same screen are byte-identical: with the wall clock here, a background
    // or a blink lands a few milliseconds apart from run to run, and a
    // comparison meant to prove a change left a board alone is all noise.
    if (const char* t0 = getenv("SQUACHSIM_T0")) now = (uint32_t)strtoul(t0, nullptr, 10);
    // The LORA page's band has a history -- chats from half an hour ago, the
    // last 80 seconds of packets -- and all of it is millis(), which starts at
    // zero here. An hour after boot, unless pinned, so none of it is "before
    // the board was on".
    else if (screen == "lora" || screen == "lorasettings" || screen == "lorachat") now = 3600000u;

    // Virtual time, in the ONE-SHOT renderer too, not just the interactive
    // emulator.
    //
    // This screen is ticked with a synthetic `now` that runs at 33 ms a
    // frame while millis() was still answering with wall-clock -- and the
    // firmware reads both. Anything that stamped a deadline with millis()
    // and was then tested against `now` compared two different clocks that
    // were seconds apart within a few frames: Squachy::say() sets
    // bubbleUntil = millis() + ms, and tick() shows the bubble while
    // now < bubbleUntil, so by frame 100 the host's speech bubble could not
    // render at all here. That is not a rendering difference, it is the
    // emulator disagreeing with the device about what time it is, and it is
    // the sixth fidelity bug found in this shim.
    //
    // Pinning millis() to the frame's own timestamp makes the two clocks the
    // same clock, which is what they are on the device.
    SimClock::virtualTime = true;
    SimClock::nowMs       = now;
    // SQUACHSIM_EPOCH on the home screen: what he says at a given hour.
    if (screen == "clear") if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));

    // The LORA page's compose line, typed: one key every two frames from the
    // capture (SQUACHSIM_LORATYPE), then Enter.
    // SQUACHSIM_LORALOOK: the LoRa page's LOOK (0 FANCY, 1 CALM, 2 PLAIN,
    // 3 CHATS), stepped the way the LOOK row steps it.
    if (const char* lk = getenv("SQUACHSIM_LORALOOK")) {
        for (int i = 0; i < 4 && Settings::loraLook() != (uint8_t)atoi(lk); i++) Settings::cycleLoraLook();
    }
    const char* loraType = (screen == "lora" || screen == "lorasettings" || screen == "lorachat") ? getenv("SQUACHSIM_LORATYPE") : nullptr;
    const bool loraRest = getenv("SQUACHSIM_LORAREST") != nullptr;
    // LORA SETTINGS types from frame 30 of the warm-up, after the --tap that
    // opens an edit line, so the capture shows the line typed.
    // LORA CHATS from frame 10, so the capture shows forty keys of it typed.
    const uint32_t loraTypeAt = now + (uint32_t)(screen == "lorasettings" ? 30 : screen == "lorachat" ? 10 : frames) * STEP_MS;
    size_t loraTyped = 0;
    // SQUACHSIM_HALF=1: draw the bottom half the way the 3.5" CYD does, through
    // the top of the frame with row 0 moved up. The top half of the picture is
    // then the bottom half of the usual one, to the pixel (sim/halves_check.sh).
    const bool bottomHalf = getenv("SQUACHSIM_HALF") != nullptr;
    auto tick = [&](uint32_t t) {
        if (bottomHalf) { DrawBand::set(H / 2, H); frame.setViewport(0, -H / 2, W, H, true); }
        SimClock::nowMs = t;
        if      (screen == "clear")    { Theme::setRedGlyph(!Squachy::th3Unlocked()); uiClearEmoteTick(t); uiClearTick(frame, t, engine, true, false); if (getenv("SQUACHSIM_LISTEN")) uiListenRow(frame, t, t - 2300, t - 200, Theme::computeButtonBar(frame.width(), frame.height()).y - 4);
                                         if (headsUp || simToast || getenv("SQUACHSIM_POWEROFF")) Theme::drawToast(frame, t); }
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
            if (getenv("SQUACHSIM_BROWSE")) uiAlertSetPreview(true);
            if (getenv("SQUACHSIM_ARRIVE")) uiAlertSetArrive(true);   // Squachy brings it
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
            uiClearTick(frame, t, engine, true, false);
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
        else if (screen == "power")    uiPowerTick(frame, t, engine);
        else if (screen == "security") uiSecurityTick(frame, t, engine);
#if SQW_SERIOUS
        else if (screen == "serioustour") Serious::tour(frame);
#endif
        else if (screen == "ignorelist") uiIgnoreListTick(frame, t);
        else if (screen == "light")    uiLightTick(frame, t, engine);
#if SQW_SD_SAVE
        else if (screen == "saveask")  { frame.fillRect(0, 0, frame.width(), frame.height(), Theme::BG); Ask::draw(frame, SdSave::question(false)); }
        else if (screen == "storefull") { frame.fillRect(0, 0, frame.width(), frame.height(), Theme::BG); Ask::draw(frame, StoreRoom::question()); }
#endif
#if SQW_LOG_SHARE
        else if (screen == "logshare") { LogShare::tick(now); uiLogShareTick(frame, now); }
#endif
        else if (screen == "diary")    uiDiaryTick(frame, t, engine);
        else if (screen == "desk")     {
            // SQUACHSIM_WAIT: a serious card up with this many behind it. SQUACHSIM_NOTE: the watch panel.
            if (const char* e = getenv("SQUACHSIM_WAIT")) {
                static Detection wd; static bool put = false;
                if (!put) { put = true; simMakeDetection(wd, DetectionType::AXON, t); uiDeskAlert(wd, t); }
                uiDeskSetWaiting((uint8_t)atoi(e), DetectionType::ALPR);
            }
            uiDeskTick(frame, t, engine);
            if (getenv("SQUACHSIM_NOTE")) {
                if (Notice::up(t) == Notice::Kind::NONE)
                    Notice::show(Notice::Kind::WATCH, DetectionType::AIRTAG, "MY KEYS ARE BACK", "Last seen 3 hours ago.", "HUNT IT", Theme::GREEN, 0);
                Notice::draw(frame, t, Theme::computeButtonBar(frame.width(), frame.height()).y - 4);
            }
        }
        else if (screen == "busy")     uiBusyTick(frame, t);
#if SQW_BATTERY
        else if (screen == "battery")  uiBatteryTick(frame, t + 42 * 600000u);
        else if (screen == "sayhi")    uiSayHiTick(frame, t);
#endif
        else if (screen == "signal")   {
            // SQUACHSIM_MAILAT="ms:NAME:TEXT;ms:NAME:#6": squad messages arriving
            // at those show times ("#6" is canned line 6). Needs --msgs.
            if (const char* mails = getenv("SQUACHSIM_MAILAT")) {
                static uint32_t m0 = t, lastM = t; static uint32_t ctr = 100;
                if (!Settings::meshTransmit() && getenv("SQUACHSIM_TX")) { const uint8_t own[6] = { 0x24, 0x0A, 0xC4, 0x01, 0x02, 0x03 }; MeshTalk::setOwnMac(own); Settings::setMeshConsent(true); if (!Settings::meshTransmit()) Settings::cycleMeshTransmit(); }   // answers can go out
                for (const char* p = mails; p && *p; ) {
                    unsigned ms = 0; char who[13] = "", txt[60] = "";
                    if (sscanf(p, "%u:%12[^:]:%59[^;]", &ms, who, txt) == 3 && t - m0 >= ms && (lastM - m0 < ms || (t == m0 && !ms))) {
                        const uint8_t from[6] = { 0x24, 0x0A, 0xC4, 0xBF, (uint8_t)who[0], (uint8_t)who[1] };
                        if (txt[0] == '#') {
                            uint8_t f[MeshMsg::CANNED_FRAME_LEN];
                            MeshTalk::onFrame(from, f, MeshMsg::sealCanned(MeshCrypto::impl(), from, ctr++, (uint8_t)atoi(txt + 1), f, sizeof f), who);
                        } else {
                            const uint8_t total = MeshMsg::textParts(txt);
                            if (!total) fprintf(stderr, "MAILAT: not a message: %s\n", txt);
                            for (uint8_t q = 0; q < total; q++) { uint8_t f[MeshMsg::TEXT_FRAME_LEN]; MeshTalk::onFrame(from, f, MeshMsg::sealTextPart(MeshCrypto::impl(), from, ctr + q, txt, q, total, f, sizeof f), who); }
                            ctr += total;
                        }
                        MeshTalk::tick(millis());
                    }
                    p = strchr(p, ';'); if (p) p++;
                }
                lastM = t;
            }
            // SQUACHSIM_SIGTAPS="ms:x:y;ms:x:y": taps at those show times, for
            // filming the remote and the call-in line.
            static uint32_t t0 = t;
            if (const char* taps = getenv("SQUACHSIM_SIGTAPS")) {
                static uint32_t lastT = t;
                for (const char* p = taps; p && *p; ) {
                    unsigned ms = 0; int x = 0, y = 0;
                    if (sscanf(p, "%u:%d:%d", &ms, &x, &y) == 3 && t - t0 >= ms && lastT - t0 < ms) uiSignalTap(x, y, t);
                    p = strchr(p, ';'); if (p) p++;
                }
                lastT = t;
            }
            if (uiSignalTakeMenu()) fprintf(stderr, "[sim] remote MENU: the board opens Settings here\n");
            if (uiSignalTakeMode()) fprintf(stderr, "[sim] remote MODE: the board steps to TERMINAL MODE here\n");
            uiSignalTick(frame, t, engine);
        }
        else if (screen == "zonecard") { uiClearTick(frame, t, engine, true, false); uiZoneCardDraw(frame, t); }
        else if (screen == "holidaycard") { December::setForce(1); uiClearTick(frame, t, engine, true, false); December::cardDraw(frame, t); }
        else if (screen == "spectrum") {
            // SQUACHSIM_SPECTRUM=quiet|wifi|camera|jammer: a made-up band.
            // SQUACHSIM_SPECMARK=MHz puts the marker on.
            // SQUACHSIM_BEAM=1 sends a page in the parts the 3.5" CYD does, in columns when it lies down; 2 from the far end.
            static bool started = false;
            const char* sc = getenv("SQUACHSIM_SPECTRUM"); if (!sc) sc = "wifi";
            static TFT_eSprite* glass = &frame;
            auto out = [](int x0, int y, int w, int n, uint16_t* px) { for (int j = 0; j < n; j++) for (int x = 0; x < w; x++) glass->drawPixel(x0 + x, y + j, px[j * w + x]); };
            static const char* const bm = getenv("SQUACHSIM_BEAM");
            static const SpectrumBeam BM = { [](int) { return 0; }, [](int) { return *bm == '2'; }, []() {} };
            const SpectrumBeam* const beam = bm ? &BM : nullptr;
            const bool first = !started;
            if (!started) { SpectrumModel::reset(); SpectrumSigs::reset(); uiSpectrumInit(&frame, frame.width(), frame.height()); frame.setColorDepth(16); started = true; }
            static uint32_t rs = 7; auto rnd = [&](int n) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 16) % (uint32_t)n); };
            static uint32_t n = 0; n++;
            static int bt[6];
            for (int& b : bt) b = rnd(SpectrumModel::BINS);
            const bool ovOn = rnd(100) < 55; const int ovAt = 2450 + rnd(16);
            const bool ap1 = rnd(100) < 22, ap6 = rnd(100) < 9, ap11 = rnd(100) < 55;
            for (int h = 0; h < SpectrumModel::HOPS; h++) {
                uint8_t lv[SpectrumModel::HOP_MAX], hit[SpectrumModel::HOP_MAX];
                for (int i = 0; i < SpectrumModel::hopBins(h); i++) {
                    const int b = SpectrumModel::HOP_AT[h] + i;
                    int v = rnd(5), pct = 0;
                    auto hump = [&](int mhz, int half, int top, int duty) {
                        const int d = abs(b - SpectrumModel::mhzBin(mhz)), e = half * 64 / 10;
                        if (d < e + 14) { const int x = d < e ? top : top - (d - e) * 6; if (x + rnd(7) > v) v = x + rnd(9) - 4; if (d < e && pct < duty) pct = duty; }
                    };
                    if (strcmp(sc, "quiet")) {
                        if (ap1) hump(2412, 8, 34, 40); if (ap6) hump(2437, 8, 26, 30); if (ap11) hump(2462, 8, 70, 60);
                        for (int k = 0; k < 6; k++) if (abs(b - bt[k]) < 4) { v = 40 + rnd(20); pct = 60; }
                    }
                    if (!strcmp(sc, "camera")) hump(2432, 4, 62, 100);
                    if (!strcmp(sc, "oven") && ovOn) hump(ovAt, 6, 58, 80);
                    if (!strcmp(sc, "jammer")) { v = 52 + rnd(26); pct = 100; }
                    lv[i] = (uint8_t)(v < 0 ? 0 : v); hit[i] = (uint8_t)(pct * 16 / 100);
                }
                SpectrumModel::feed(h, lv, hit, 16);
            }
            SpectrumModel::endSweep(n * 60);
            SpectrumSigs::endSweep(n * 60);
            uiSpectrumPushRow(n * 60);
            // SQUACHSIM_SPECKEYS: uiSpectrumKey()'s letters, pressed 40 frames before the end.
            // SQUACHSIM_SPECTAP=x,y: a tap 10 frames before it.
            const char* tapAt = getenv("SQUACHSIM_SPECTAP"); int tx = 0, ty = 0;
            if (first && getenv("SQUACHSIM_SPECMARK")) { uiSpectrumDraw(out, n * 60, false, beam); const int mx = (int)((atof(getenv("SQUACHSIM_SPECMARK")) - 2402) / 80 * frame.width()); uiSpectrumTouch(true, mx, frame.height() / 4, 0); uiSpectrumTouch(false, 0, 0, 60); }
            if (n == 460) for (const char* k = getenv("SQUACHSIM_SPECKEYS"); k && *k; k++) uiSpectrumKey(*k);
            if (tapAt && sscanf(tapAt, "%d,%d", &tx, &ty) == 2 && (n == 490 || n == 491)) uiSpectrumTouch(n == 490, tx, ty, n * 60);
            uiSpectrumDraw(out, n * 60, false, beam);
        }
        else if (screen == "hunt")     { if (poseIdx == 12) huntFilm(engine, t); engine.loop(); if (getenv("SQUACHSIM_OFFER")) { static Detection od; simMakeDetection(od, (DetectionType)atoi(getenv("SQUACHSIM_OFFER")), t); uiHuntSetOffer(&od); } uiHuntTick(frame, t, engine); }
        // SQUACHSIM_SCANMS=ms: each half of the sweep, from its start (none: over at
        // once). SQUACHSIM_SCANNING=1: never over; =wifi: in its WiFi half.
        else if (screen == "rawscan")  {
            const char* never = getenv("SQUACHSIM_SCANNING");
            static bool ble = !(never && !strcmp(never, "wifi")); static uint32_t overAt = 0;
            const bool ser = Settings::serious();
            static bool begun = false;
            if (!begun) { begun = true; engine.startRawBleScan(); if (!ble) engine.startRawWifiScan(); }
            if (!never && !overAt) {
                if (ble && !ser && engine.rawBleScanDone()) { ble = false; engine.startRawWifiScan(); }
                if (ble ? ser && engine.rawBleScanDone() : engine.rawWifiScanDone()) { engine.finishRawScan(); overAt = t ? t : 1; }
            }
            const bool done = overAt != 0, back = done && t - overAt < 6000;
            const uint32_t left = never ? 5400 : engine.rawScanLeftMs() + (ble && !ser ? 2500 : 0);
            simHand(frame, engine, true, ble, t);
            uiRawScanSetFoot(ser && (!done || back) ? Notice::stripH() + 2 : 0);
            uiRawScanTick(frame, t, engine, ble, done, left, back);
            const int nb = Theme::computeButtonBar(frame.width(), frame.height()).y - 4;
            if (ser && !done)     Notice::paused(frame, nb, left, 8000);
            else if (ser && back) Notice::strip(frame, nb, "LISTENING AGAIN", "Sweep done. Alerts are back on.", Theme::GREEN);
        }
        else if (screen == "phone")    uiPhoneTick(frame, t, engine);
        else if (screen == "bingo")    uiBingoTick(frame, t, engine);
        else if (screen == "dex")      uiDexTick(frame, t, engine);
        else if (screen == "outfit")   uiOutfitTick(frame, t, engine);
        else if (screen == "meshmenu") uiMeshMenuTick(frame, t, engine);
        else if (screen == "roster" || screen == "squad") uiSquadTick(frame, t, engine);
        else if (screen == "meshwarn") uiMeshWarnTick(frame, t, engine);
        else if (screen == "phrase")   uiMeshPhraseTick(frame, t, engine);
        else if (screen == "compose")  uiMeshComposeTick(frame, t, engine);
        else if (screen == "watchalert") uiWatchAlertTick(frame, t, engine, true);
        else if (screen == "colorcheck") uiColorCheckTick(frame, t);
#if SQW_SERIOUS
        else if (screen == "ask") Serious::ask(frame, t);
#endif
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
#if defined(CYD_GPS)
            if (gps) {
                const Gnss::Fix& f = Gnss::fix();
                const Gnss::Sky k = Gnss::sky();
                info.gpsShown = true;
                info.gpsGood = Gnss::good(); info.gpsBad = Gnss::bad();
                info.view = k.view; info.heard = k.heard; info.used = f.used;
                info.accM = f.accM; info.lat7 = f.lat7; info.lon7 = f.lon7;
                info.fixAgeMs = f.atMs ? t - f.atMs : UINT32_MAX;
                info.fresh = Gnss::fresh(t); info.faked = Gnss::faked();
                // A drive in progress, so the render shows the wardrive lines.
                info.wdOn = true; info.wdState = 4;   // LOGGING
                info.wdWritten = 42; info.wdSkipped = 310; info.wdDropped = 0;
                info.wdFile = "/wigle-20261006-1200.csv";
            }
#endif
            uiDiagnosticsTick(frame, t, engine, info);
        }
        else if (screen == "boot")     uiBootTick(frame, t);
        else if (screen == "update") {
            // SQUACHSIM_UPDATE=wifi|list|bt|ask: how far into it to go, with
            // --frames for how long; wifi goes on into the download.
            OtaWifi::tick(t); OtaBle::tick(t);
            if (OtaWifi::state() == OtaWifi::State::READY && getenv("SQUACHSIM_INSTALL")) OtaWifi::install();
            uiUpdateTick(frame, t);
        }
        else if (screen == "nudge")    uiNudgeTick(frame, t, engine);
        else if (screen == "squadupdate") uiSquadUpdateTick(frame, t, engine);
        else if (screen == "invite")   uiInviteTick(frame, t, engine);
        else if (screen == "wifipass") uiWifiPassTick(frame, t);
        else if (screen == "petunlock" || screen == "unlock") uiOutfitUnlockTick(frame, t, engine);
        else if (screen == "sysprops") uiSysPropsTick(frame, t);
        else if (screen == "guide")    Guide::tick(frame, t);
        else if (screen == "wifinets") uiWifiNetsTick(frame, t);
        else if (screen == "myalerts") uiMyAlertsTick(frame, t);
        else if (screen == "recap")    uiRecapTick(frame, t);
        else if (screen == "watchlist") {
            for (int i = 0; i < 2 && i < WatchList::count(); i++) { const uint8_t m[6] = { 0x02, 0xAA, 0, 0, 0, (uint8_t)(i + 1) }; WatchList::heard(m, true, -50, t); }
            WatchList::tick(t);
            uiWatchListTick(frame, t);
        }
        else if (screen == "fieldguide") uiCryptidGuideDraw(frame, t);
        else if (screen == "alertkbd") uiWifiPassTick(frame, t);
        else if (screen == "wifiadd")  uiWifiAddTick(frame, t, engine);
        else if (screen == "lora") {
            SimLora::step(t);
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped <= len; loraTyped++)
                    uiLoraChatKey(loraTyped < len ? loraType[loraTyped] : '\n', t);
            }
            uiLoraHomeTick(frame, t);
        }
        else if (screen == "lorachat") {
            SimLora::step(t);
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped < len; loraTyped++)
                    uiLoraChatKey(loraType[loraTyped] == '|' ? '\n' : loraType[loraTyped], t);
            }
            // SQUACHSIM_LORASCROLL=n: looking back n messages (once the list is in).
            static bool scrolled = false;
            if (!scrolled && t >= now + 2 * STEP_MS) {
                scrolled = true;
                if (const char* sc = getenv("SQUACHSIM_LORASCROLL"))
                    for (int k = atoi(sc); k > 0; k--) { uiLoraChatTick(frame, t); uiLoraChatScroll(-1); }
            }
            uiLoraChatTick(frame, t);
        }
        else if (screen == "sensing") {
            // HUMAN SENSING at this panel's size; SQUACHSIM_SENSE picks the room.
            simSenseStep(t);
            uiSensingTick(frame, t);
        }
        else if (screen == "lorasettings") {
            SimLora::step(t);
            // Typed into whatever edit line a --tap opened, from the capture
            // on; a '|' in the text is Enter.
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped < len; loraTyped++)
                    uiLoraSettingsKey(loraType[loraTyped] == '|' ? '\n' : loraType[loraTyped], t);
            }
            uiLoraSettingsTick(frame, t, loraRest);
        }
        else if (screen == "poses") {
            // Every arm movement he has, for the costume test in
            // sim/test_outfit_poses.py: IDLE, WAVE, then each VisitPose, each at
            // POSE_PHASES moments 125 ms apart, one per captured frame, on a flat
            // key colour so the script can separate him from the backdrop. Run
            // with --frames 0 and --sequence POSE_N * POSE_PHASES.
            using VP = Squachy::VisitPose;
            static const VP kPoses[] = {
                VP::NONE, VP::NONE, VP::HIGH_FIVE, VP::LOW_FIVE, VP::FIST, VP::STARTLED,
                VP::DANCE, VP::PUMP, VP::SLEEPY, VP::STRETCH, VP::LAUGH, VP::SALUTE,
                VP::BOW, VP::HUG, VP::SAD, VP::GRR, VP::CROUCH, VP::PULL, VP::WIGGLE,
                VP::CHEER, VP::SELFIE, VP::HOWL, VP::POINT, VP::STRAIN, VP::COVER,
                VP::LOOK_AROUND, VP::HANDS_UP,
            };
            const uint32_t POSE_N = sizeof kPoses / sizeof kPoses[0];
            const uint32_t POSE_PHASES = 8;
            const uint32_t k = ((t - now) / STEP_MS) % (POSE_N * POSE_PHASES);
            const uint32_t pi = (poseIdx >= 0) ? (uint32_t)poseIdx : k / POSE_PHASES;
            const uint32_t tt = 100000u + (k % POSE_PHASES) * 125u;
            SimClock::nowMs = tt;
            frame.fillRect(0, 0, W, H, 0x024A);   // dark teal: no costume uses it
            Squachy::drawWaving(frame, W / 2, H - 12, tt, 2.0f, nullptr, false, 0,
                                /*waving*/ pi == 1, 34, false, false, false, kPoses[pi]);
        }
        else if (screen == "solo") {
            // Him alone on the key colour at the main screen's scale, on the
            // real clock, in one pose picked by --pose: for looking at a
            // costume, and with SQUACHSIM_BENCH=1 for weighing one -- he is
            // drawn 4000 times on a moving clock and the pixels written per
            // frame are printed. That count is what a costume costs a board;
            // host time is not (see the costume notes in squachy.cpp).
            using VP = Squachy::VisitPose;
            static const VP kP[] = { VP::NONE, VP::NONE, VP::HANDS_UP, VP::CHEER, VP::DANCE,
                                     VP::BOW, VP::STARTLED, VP::CROUCH, VP::COVER, VP::HIGH_FIVE };
            const int pi = poseIdx < 0 ? 0 : poseIdx % 10;
            frame.fillRect(0, 0, W, H, 0x024A);
            if (getenv("SQUACHSIM_BENCH")) {
                static bool done = false;
                if (!done) {
                    done = true;
                    const int N = 4000;
                    g_simPix = 0;
                    for (int i = 0; i < N; i++)
                        Squachy::drawWaving(frame, W / 2, H - 14, t + 7000u + (uint32_t)i * 33u, 2.2f, nullptr, false, 0,
                                            pi == 1, 34, false, false, false, kP[pi]);
                    printf("BENCH pix %.0f\n", (double)g_simPix / N);
                }
            }
            // SQUACHSIM_SOLOSCALE / SQUACHSIM_SOLOFEET: another size and floor,
            // e.g. the main screen's, for a costume lab drawn over him.
            const float sc = getenv("SQUACHSIM_SOLOSCALE") ? (float)atof(getenv("SQUACHSIM_SOLOSCALE")) : 2.2f;
            const int   fy = getenv("SQUACHSIM_SOLOFEET") ? atoi(getenv("SQUACHSIM_SOLOFEET")) : H - 14;
            Squachy::drawWaving(frame, W / 2, fy, t, sc, nullptr, false, 0,
                                /*waving*/ pi == 1, 34, false, false, false, kP[pi]);
        }
        else return false;
        return true;
    };
    // Letters typed on the on-screen keyboard as real taps, press then release, in
    // the middle of the keys it laid out. '^' holds the next one down, so a frame
    // can show it going down; '`' is DEL, '|' SHIFT, '~' the page of marks.
    auto simType = [&](const std::string& seq, uint32_t t, bool pass) {
        bool hold = false;
        for (char c : seq) {
            if (c == '^') { hold = true; continue; }
            const char want = c == '`' ? Qwerty::BKSP : c == '|' ? Qwerty::SHIFT : c == '~' ? Qwerty::SYM : c;
            const Qwerty::Key* k = Qwerty::keyStore();
            for (uint8_t i = 0; i < Qwerty::KEY_N; i++, k++) {
                if (k->ch != want && !(want >= 'a' && want <= 'z' && k->ch == want - 32) && !(want >= 'A' && want <= 'Z' && k->ch == want + 32)) continue;
                const int x = k->x + k->w / 2, y = k->y + k->h / 2;
                if (pass) uiWifiPassTouch(x, y, t, WifiPassTouch::DOWN); else uiPhoneTouch(x, y, t, PhoneTouch::DOWN);
                if (!hold) { if (pass) uiWifiPassTouch(x, y, t + 60, WifiPassTouch::UP); else uiPhoneTouch(x, y, t + 60, PhoneTouch::UP); }
                break;
            }
            tick(t + 80);
            hold = false;
            t += 120;
        }
    };

    // Per-screen init, where the screen has one.
    if      (screen == "clear" || screen == "zonecard" || screen == "holidaycard") {
        // SQUACHSIM_FOLLOWED=1: the seeded AirTag has been with you across three places.
        if (getenv("SQUACHSIM_FOLLOWED")) for (uint8_t i = 0; i < engine.logCount(); i++) {
            Detection& r = *const_cast<Detection*>(engine.logAt(i));
            if (r.type != DetectionType::AIRTAG || !r.active) continue;
            const uint32_t t0 = 60000u, mn = 60000u;
            Places::reset(); Places::forceNewAt(t0, 407128000, -740060000, true); Trail::noteSighting(r, -78, t0); Trail::noteSighting(r, -74, t0 + 4 * mn);
            Places::forceNewAt(t0 + 17 * mn, 407210000, -739960000, false); Trail::noteSighting(r, -72, t0 + 17 * mn); Trail::noteSighting(r, -70, t0 + 22 * mn);
            Places::forceNewAt(t0 + 34 * mn, 407260000, -739900000, false); for (int n = 0; n < 12; n++) Trail::noteSighting(r, -58, t0 + 41 * mn - (11 - n) * 4100u);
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
        // SQUACHSIM_FROM=1 desk, 2 NEWSROOM: the mode it was opened from.
        // SQUACHSIM_ALL=1: with SHOW ALL on.
        if (const char* fr = getenv("SQUACHSIM_FROM")) uiSettingsFrom((SettingsFrom)atoi(fr));
        uiSettingsInit(frame);
        if (getenv("SQUACHSIM_ALL")) uiSettingsToggleShowAll();
        // SQUACHSIM_PAGE=N opens a sub-page: 1 appearance, 2 system, 3 desk.
        if (const char* pg = getenv("SQUACHSIM_PAGE")) uiSettingsOpenPage((SettingsPage)atoi(pg));
        // SQUACHSIM_ROW=N: the row last tapped; _PEEK=N: the row held; _ASK=N: the row asking.
        // SQUACHSIM_OFFTYPES=n,n: kinds switched off first.
#if SQW_GRID
        // The pages of buttons. SQUACHSIM_BIGBTN=1: BIGGER BUTTONS on. SQUACHSIM_MODES=1:
        // MODE's menu. SQUACHSIM_TAPS="x,y;x,y": pressed there first, one after
        // the other. SQUACHSIM_HOLD="x,y": a finger resting there.
        if (getenv("SQUACHSIM_BIGBTN") && !Settings::bigButtons()) Settings::toggleBigButtons();
        Guide::look();
        if (getenv("SQUACHSIM_MODES")) uiSettingsGridModes(Settings::serious() ? GridMode::SERIOUS : Settings::boringMode() ? GridMode::TERM : GridMode::HOME);
        for (const char* p = getenv("SQUACHSIM_TAPS"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
            int tx = 0, ty = 0; bool out = false;
            if (sscanf(p, "%d,%d", &tx, &ty) != 2) break;
            uiSettingsTick(frame, 1000, engine);
            const SettingsRow r = uiSettingsGridTap(frame, tx, ty, out);
            switch (r) {
                case SettingsRow::DESK_MODE:       uiSettingsOpenPage(SettingsPage::DESK); break;
                case SettingsRow::JOURNAL:         uiSettingsOpenPage(SettingsPage::JOURNAL); break;
                case SettingsRow::ALERT_CARD:      uiSettingsOpenPage(SettingsPage::ALERT_CARD); break;
                case SettingsRow::WARDRIVE_PAGE:   uiSettingsOpenPage(SettingsPage::WARDRIVE); break;
                case SettingsRow::WATCH_SETTINGS:  uiSettingsOpenPage(SettingsPage::WATCH); break;
                case SettingsRow::FONTS:           uiSettingsOpenPage(SettingsPage::FONTS); break;
#if SQW_SOUND_ROWS
                case SettingsRow::SOUND:           uiSettingsOpenPage(SettingsPage::SOUND); break;
                case SettingsRow::SOUND_EACH:      uiSettingsOpenPage(SettingsPage::SOUND_EACH); break;
#endif
                case SettingsRow::SHOW_ALL:        uiSettingsToggleShowAll(); break;
                case SettingsRow::SEASONAL:        Settings::toggleSeasonal(); break;
                case SettingsRow::PRIVACY:         Settings::togglePrivacyMode(); break;
                case SettingsRow::BACKGROUND_LOCK: Settings::toggleBackgroundLocked(); break;
                case SettingsRow::BIG_BUTTONS:     Settings::toggleBigButtons(); break;
                case SettingsRow::BUTTON_LOOK:     Settings::cycleButtonLook(); break;
                case SettingsRow::DET_STYLE:       Settings::cycleDetStyle(); break;
                case SettingsRow::RESET_STATS: case SettingsRow::RESTORE_DEFAULTS: uiSettingsSetConfirm(r); break;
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
#endif
        if (const char* v = getenv("SQUACHSIM_ROW"))  uiSettingsNoteChanged((SettingsRow)atoi(v), 1);
        if (const char* v = getenv("SQUACHSIM_PEEK")) uiSettingsPeek((SettingsRow)atoi(v), 200);
        if (const char* v = getenv("SQUACHSIM_ASK"))  uiSettingsSetConfirm((SettingsRow)atoi(v));
        if (const char* v = getenv("SQUACHSIM_OFFTYPES")) for (const char* p = v; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) Settings::toggleType((DetectionType)atoi(p));
    }
    else if (screen == "security" && getenv("SQUACHSIM_ASK")) { uiSecurityInit(frame); uiSecurityAsk((SecurityRow)atoi(getenv("SQUACHSIM_ASK"))); }
#if SQW_SERIOUS
    else if (screen == "serioustour") { Settings::setSerious(true); }
#endif
    else if (screen == "detfilter")  { uiDetFilterInit(frame); if (getenv("SQUACHSIM_ASK")) uiDetFilterTap((DetectionType)atoi(getenv("SQUACHSIM_ASK"))); }
#if SQW_SD_SAVE
    else if (screen == "saveask")    { SdSave::look(); }
    else if (screen == "storefull")  { setenv("SQUACHSIM_FULL", "7", 0); StoreRoom::wantAsk(); }
#endif
#if SQW_LOG_SHARE
    else if (screen == "logshare")   { LogShare::begin(0); if (!getenv("SQUACHSIM_JOINING")) LogShare::tick(3000); }
#endif
    else if (screen == "diary")      uiDiaryInit(frame);
    else if (screen == "signal")     {
        if (const char* lk = getenv("SQUACHSIM_SIGLOOK")) uiSignalSetLook((uint8_t)atoi(lk));
        if (getenv("SQUACHSIM_SIGDEMO")) uiSignalSetDemo(true);
        if (const char* an = getenv("SQUACHSIM_SIGANCHOR")) uiSignalSetAnchor(atoi(an));   // tonight's anchor: 0 Squachy ... 10 Meaty
        // SQUACHSIM_NEWS=file: a saved /feed reply, as the boot check would have fetched it.
        if (const char* nf = getenv("SQUACHSIM_NEWS")) {
            if (!Settings::newsFeed()) Settings::toggleNewsFeed();   // the file stands for a board with the switch on
            if (FILE* f = fopen(nf, "rb")) { char b[2048]; const size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
                fprintf(stderr, "news: %s, %u headlines\n", NewsFeed::parse(b, n, 0) ? "read" : "not a feed", (unsigned)NewsFeed::count()); }
        }
        // SQUACHSIM_SIGFORCE=slot,holiday,rare (see ui_signal.cpp; -1 = the clock decides).
        if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));
        // SQUACHSIM_REGULARS=1: the first three on the log have been around for days.
        if (getenv("SQUACHSIM_REGULARS")) for (uint8_t i = 0; i < 3 && i < engine.logCount(); i++) { const Detection* d = engine.logAt(i); if (d) for (uint32_t day = 100; day < 103 + i * 4; day++) Regulars::noteOnDay(d->mac, d->type, day); }
        if (const char* f = getenv("SQUACHSIM_SIGFORCE")) { int a = -1, b = -1, c = -1; sscanf(f, "%d,%d,%d", &a, &b, &c); uiSignalForce(a, b, c); }
        // SQUACHSIM_SIGSOLO=kind,arg: one segment over and over (the Seg number in ui_signal.cpp; for an ad, arg is the ad).
#if defined(SQW_AD_LAB)
        if (const char* f = getenv("SQUACHSIM_SIGSOLO")) { int a = -1, b = 0; sscanf(f, "%d,%d", &a, &b); uiSignalSolo(a, b); }
#endif
        // The board's frame is 8 bits; the emulator's is 565. The tape works
        // on an 8-bit copy, filled before and put back after.
#if defined(CYD35)
        uiSignalSetBuffer(nullptr, 0, 0);       // half a frame at a time: no tape look, as on the board
#else
        static std::vector<uint8_t> shadow; static uint16_t* px = nullptr; static size_t npx = 0;
        npx = (size_t)W * H; shadow.assign(npx, 0); px = (uint16_t*)frame.getPointer();
        uiSignalSetBuffer(shadow.data(), W, H);
        uiSignalSetBufferHooks(
            [] { for (size_t i = 0; i < npx; i++) { const uint16_t c = px[i]; shadow[i] = (uint8_t)(((c >> 13) << 5) | (((c >> 8) & 7) << 2) | ((c >> 3) & 3)); } },
            [] { static const uint8_t blue[] = {0, 11, 21, 31};
                 for (size_t i = 0; i < npx; i++) { const uint8_t c = shadow[i];
                     px[i] = (uint16_t)(((c & 0xE0) << 8) | ((c & 0xC0) << 5) | ((c & 0x1C) << 6) | ((c & 0x1C) << 3) | blue[c & 3]); } });
#endif
        uiSignalInit(frame);
    }
    else if (screen == "desk")       {
        uiDeskInit(frame);
        if (getenv("SQUACH_TIMER")) uiDeskTapTimer(now);
        // SQUACHSIM_EPOCH=<unix seconds> sets the clock, for rendering a
        // particular time (a two-digit hour, a PM).
        if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));
        if (getenv("SQUACH_ALERT") && engine.logAt(0)) uiDeskAlert(*engine.logAt(0), now);
    }
    else if (screen == "rawscan")    { engine.startRawBleScan(); uiRawScanInit(frame, true); }
    else if (screen == "watchalert") {
        // Watching the seeded AirTag, with a signal that has been climbing for
        // the last twenty seconds -- so the screen has a name, a type and a
        // trend to show.
        const uint8_t tile[6] = { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15 };
        engine.watchBle(tile, "AirTag", DetectionType::AIRTAG);
        engine.watchLookAt(0);
        static const int8_t R[] = { -89, -86, -87, -83, -80, -81, -76, -73, -70, -67, -64, -61 };
        for (int8_t r : R) engine.checkWatchBle(tile, r);
        uiWatchAlertInit(frame);
    }
    else if (screen == "diagnostics") uiDiagnosticsInit(frame);
    else if (screen == "colorcheck") { Serious::plain(true); uiColorCheckInit(frame); }   // as main.cpp does
    else if (screen == "ask")        {}
    else if (screen == "icons")      {}
    else if (screen == "boot")       uiBootInit(frame);
    else if (screen == "update")     { uiUpdateInit(frame); if (getenv("SQUACHSIM_UPDATEQR")) uiUpdateShowQr(true);
        const char* u = getenv("SQUACHSIM_UPDATE");
        if (u && !strcmp(u, "wifi")) OtaWifi::begin();
        if (u && !strcmp(u, "list")) OtaWifi::rescan();
        if (u && !strcmp(u, "bt"))   OtaBle::begin();
        if (u && !strcmp(u, "ask"))  uiUpdateAskSwitch(true); }   // USB LINK open
    else if (screen == "nudge")      { const uint8_t v[3] = { 1, 7, 6 }; uiNudgeInit(frame, "BIGFOOT", v, 30, 0); }
    else if (screen == "squadupdate") uiSquadUpdateInit(frame);
    else if (screen == "invite") {
        // --pose N picks the page: 0 offering, 1 asked, 2 code, 3 sending, 4 joined,
        // 5 failed, 6 waiting, 7 done. Even poses after 5 are the inviter's side.
        uiInviteInit(frame);
        static const MeshTalk::InviteState PAGES[] = { MeshTalk::InviteState::OFFERING, MeshTalk::InviteState::ASKED,
            MeshTalk::InviteState::CODE, MeshTalk::InviteState::SENDING, MeshTalk::InviteState::JOINED, MeshTalk::InviteState::FAILED,
            MeshTalk::InviteState::WAITING, MeshTalk::InviteState::DONE };
        const int p = (poseIdx >= 0 && poseIdx < 8) ? poseIdx : 2;
        uiInviteDemo(PAGES[p], 4821, p == 1 || p == 4 || p == 6 ? "BIGFOOT" : "YETI", p == 0 || p == 3 || p == 5 || p == 7);
    }
    else if (screen == "wifipass")   { uiWifiPassInit(frame, "SquachNet"); simType(typeSeq, now, true); }
    else if (screen == "petunlock")  uiPetUnlockInit(frame);
    else if (screen == "recap") {
        BlackBox::begin();
        const char* ep = getenv("SQUACHSIM_EPOCH"); const char* day = getenv("SQUACHSIM_DAY");
        if (day) seedToday(ep ? (uint32_t)strtoul(ep, nullptr, 10) : 1797447600u, atoi(day));
        uiRecapInit(frame, engine, now);
    }
    else if (screen == "unlock")     uiOutfitUnlockInit(frame, (uint8_t)(outfitIdx < 0 ? 2 : outfitIdx));
    else if (screen == "guide") {
        // SQUACHSIM_GUIDE is the card's file. SQUACHSIM_GUIDE_ALL=FILE: every
        // screen in it, one after another, as the frame's own bytes (or only
        // the ones in SQUACHSIM_GUIDE_ONLY, "PAGE:MENU PAGE:MENU ...").
        if (!Guide::open(now)) { fprintf(stderr, "no guide\n"); return 1; }
        if (const char* all = getenv("SQUACHSIM_GUIDE_ALL")) {
            FILE* f = fopen(all, "wb"); const char* only = getenv("SQUACHSIM_GUIDE_ONLY"); int bad = 0, n = 0;
            auto one = [&](int p, int m) {
                const bool ok = Guide::jump((uint16_t)p, (uint8_t)m);
                Guide::tick(frame, 100); n++;
                if (!ok || Guide::touch(false, 0, 0, 100)) { bad++; fprintf(stderr, "screen %d would not read\n", p); Guide::open(now); }
                for (int i = 0; i < 320 * 240; i++) { const uint16_t c = frame.readPixel(i % 320, i / 320); const uint8_t b = (uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3); fputc(b, f); }
            };
            if (only) { char* q = nullptr; for (const char* p = only; *p; p = q) { const int id = (int)strtol(p, &q, 10); int m = 255; if (*q == ':') m = (int)strtol(q + 1, &q, 10); one(id, m); while (*q == ' ') q++; } }
            else for (int p = 0; p < Guide::pages(); p++) one(p, p % 9);
            fclose(f); printf("%d screens, %d bad\n", n, bad); return bad ? 1 : 0;
        }
        if (tabIdx >= 0) Guide::jump((uint16_t)tabIdx, 0);
        // SQUACHSIM_GUIDE_TAPS: "X,Y" a tap, "wMS" a wait, "s" a picture of it
        // onto the end of SQUACHSIM_GUIDE_SHOTS, "h" the finger stays down,
        // "X,Y>X,Y" a drag.
        if (const char* q = getenv("SQUACHSIM_GUIDE_TAPS")) {
            FILE* f = fopen(getenv("SQUACHSIM_GUIDE_SHOTS"), "wb"); uint32_t at = 1000; char* e;
            auto run = [&](uint32_t ms) { for (const uint32_t to = at + ms; at < to; at += 20) { if (Guide::touch(false, 0, 0, at)) { printf("left the guide\n"); Guide::open(at); } Guide::tick(frame, at); } };
            run(60);
            for (; *q; ) {
                if (*q == ' ') q++;
                else if (*q == 'w') { run((uint32_t)strtol(q + 1, &e, 10)); q = e; }
                else if (*q == 's') { q++; for (int i = 0; i < 320 * 240; i++) { const uint16_t c = frame.readPixel(i % 320, i / 320); fputc((uint8_t)((c & 0xE000) >> 8 | (c & 0x0700) >> 6 | (c & 0x0018) >> 3), f); } }
                else { const bool hold = *q == 'h'; if (hold) q++; int x = (int)strtol(q, &e, 10), y = (int)strtol(e + 1, &e, 10); q = e;
                       if (*q == '>') {
                           const int X = (int)strtol(q + 1, &e, 10), Y = (int)strtol(e + 1, &e, 10); q = e;
                           for (int k = 0; k < 12; k++, at += 20) { Guide::touch(true, x + (X - x) * k / 12, y + (Y - y) * k / 12, at); Guide::tick(frame, at); }
                           x = X; y = Y;
                       }
                       for (int k = 0; k < 4; k++, at += 20) { Guide::touch(true, x, y, at); Guide::tick(frame, at); } if (!hold) run(140); }
            }
            fclose(f);
        }
    }
    else if (screen == "sysprops") {
        // The real path: a version arrives, then the release's own lines if
        // it came from the site. --from makes it a squad member's hello,
        // which carries a number and no notes.
        OtaCore::noteAvailable("2.0.0", heardFrom.c_str());
        if (heardFrom.empty()) {
            static const char* const NEWS[4] = {
                "SPECTRUM: live airwaves", "A redrawn Squachy", "Settings as big buttons", "Twelve new movies",
            };
            OtaCore::noteRelease(getenv("SQUACHSIM_RELNAME") ? getenv("SQUACHSIM_RELNAME") : "Say Cheese", NEWS, 4);
        }
        uiSysPropsInit(frame);
    }
#if SQW_BATTERY
    else if (screen == "sayhi") {
        // SQUACHSIM_HI=line,seconds in,face: sending it (nothing: choosing).
        // The face is one of faces.py's, or 0 for one not heard again yet.
        static const char* const FC[] = { "", "(\xe2\x97\x95\xe2\x80\xbf\xe2\x80\xbf\xe2\x97\x95)", "(\xe2\x99\xa5\xe2\x80\xbf\xe2\x80\xbf\xe2\x99\xa5)", "(\xe2\x8c\x90\xe2\x96\xa0_\xe2\x96\xa0)", "(-__-)" };
        const uint8_t mac[6] = { 0xa2, 0xb2, 0xc3, 0xd4, 0xe5, 0xf6 };
        SayHi::target(mac, getenv("SQUACHSIM_HACKER") ? getenv("SQUACHSIM_HACKER") : "PWNIMUS");
        uiSayHiOpen();
        int ln = 0, in = 0, fc = 0;
        if (const char* e = getenv("SQUACHSIM_HI")) {
            sscanf(e, "%d,%d,%d", &ln, &in, &fc);
            SayHi::start(ln < 0 ? "WWWWWWWWWWWW WWWWWWWWWWW" : SayHi::line((uint8_t)ln), now - (uint32_t)in * 1000u);
            if (in >= 60) { SayHi::start(SayHi::line((uint8_t)ln), now - 59990u); SayHi::sent(now); }
            if (fc) SayHi::heard(mac, SayHi::faceKey(FC[fc % 5]));
        }
    }
    else if (screen == "battery") {
        // SQUACHSIM_BATT: the percent now, after seven hours off the cable. 0 = on it.
        static int pct; static bool chg;
        const int want = getenv("SQUACHSIM_BATT") ? atoi(getenv("SQUACHSIM_BATT")) : 72;
        chg = want == 0;
        uiClearSetBatterySource([](uint8_t& p, bool& c) { p = (uint8_t)pct; c = chg; return true; });
        for (int i = 42; i >= 0; i--) { pct = chg ? 64 : want + i * (100 - want) / 42; uiBatteryNote(now + (42 - i) * 600000u); }
        Settings::noteRunMinutes(1, 350); Settings::noteRunMinutes(2, 430);
        uiBatterySetUse(BattLog::use(200, Theme::large(), 240, false, true));
    }
#endif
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
    else if (screen == "wifinets")   uiWifiNetsInit(frame);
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
        else if (getenv("SQUACHSIM_ADDR")) uiWifiPassInitText(frame, "ADDRESS, COLONS OPTIONAL", "LIKE A4C138112233", "", 17, false);   // ADD on the WATCH LIST
        else if (getenv("SQUACHSIM_LABEL")) uiWifiPassInitText(frame, "NAME FOR", "A4:C1:38:11:22:33", getenv("SQUACHSIM_LABEL"), WatchList::LABEL_MAX, true, false, true);
        else uiWifiPassInitText(frame, "WIFI NAME TO WATCH", "* = anything, ? = one", "veh9*", MyAlerts::PAT_MAX, false);
        simType(typeSeq, now, true);
    }
    else if (screen == "lora") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        lc.quietSecs = getenv("SQUACHSIM_LORAQUIET") ? (uint16_t)atoi(getenv("SQUACHSIM_LORAQUIET")) : 0;
        lc.net       = tabIdx ? 1 : 0;
        lc.unread    = getenv("SQUACHSIM_LORANEW") ? (uint16_t)atoi(getenv("SQUACHSIM_LORANEW")) : 0;
        // LORA TX set, not cycled blind: the NVS shim may remember a run.
        const bool tx = getenv("SQUACHSIM_LORATX") || getenv("SQUACHSIM_LORATYPE");
        for (int g = 0; g < 3 && (Settings::loraTxDbm() != 0) != tx; g++) Settings::cycleLoraTx();
        SimLora::begin(lc);
        simLoraPick(lc.net);
        uiLoraHomeInit(frame);
        uiLoraHomeSetTab(lc.net);
        if (tabIdx == 2) uiLoraHomeSetTab(2);     // --tab 2: the DMs tab
    }
    else if (screen == "lorachat") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        lc.net       = tabIdx ? 1 : 0;
        const bool tx = getenv("SQUACHSIM_LORATX") || getenv("SQUACHSIM_LORATYPE");
        for (int g = 0; g < 3 && (Settings::loraTxDbm() != 0) != tx; g++) Settings::cycleLoraTx();
        SimLora::begin(lc);
        simLoraPick(lc.net);
        uiLoraChatSelect(tabIdx == 2 ? 2 : lc.net);
        // --tab 2: the DMs list; SQUACHSIM_DMPEER=3b1c9a00 opens that conversation.
        // SQUACHSIM_DMNET=1: that conversation is on MeshCore (4e0a7f12 is JERSEY DVL).
        if (const char* dp = getenv("SQUACHSIM_DMPEER"))
            uiLoraChatOpenDm((uint32_t)strtoul(dp, nullptr, 16), getenv("SQUACHSIM_DMNET") ? Lora::Proto::MESHCORE : Lora::Proto::MESHTASTIC);
        uiLoraChatInit(frame);
    }
    else if (screen == "sensing") {
        simSenseBegin(now);
        uiSensingInit(frame);
    }
    else if (screen == "lorasettings") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        SimLora::begin(lc);
        simLoraPick(tabIdx ? 1 : 0);
        uiLoraSettingsInit(frame, true);
    }
    else if (screen == "wifiadd")    { uiWifiAddInit(frame); engine.startRawWifiScan(); }   // SQUACHSIM_SCANMS: how long it looks
    else if (screen == "dex") {
        // Eleven of the seventeen caught, through the engine's own door, with
        // a record for each so the cards have something to say. --pose N
        // opens straight on entry N (1-based); --pose 0 shows the index.
        Dex::begin();
        static const DetectionType got[] = {
            DetectionType::FLOCK, DetectionType::AXON, DetectionType::META, DetectionType::AIRTAG,
            DetectionType::DRONE, DetectionType::ALPR, DetectionType::CAMERA, DetectionType::SAMSUNG_TAG,
            DetectionType::TILE, DetectionType::RING, DetectionType::IBEACON };
        uint16_t serial = 900;
        for (DetectionType ty : got) {
            const int n = ty == DetectionType::AIRTAG ? 38 : ty == DetectionType::AXON ? 2 : 5;
            for (int k = 0; k < n; k++) {
                Detection d{};
                d.mac[0] = 0x02; d.mac[4] = (uint8_t)k; d.mac[5] = (uint8_t)serial++;
                d.type = ty;
                d.conf = confidenceFor(ty);
                d.rssi = (int8_t)(-70 + (k % 30));
                d.firstSeen = d.lastSeen = now;
                d.hits = 1;
                d.active = true;
                engine.postBle(d);
                Dex::note(ty, d.rssi);
            }
        }
        uiDexInit(frame);
        if (poseIdx > 0) uiDexOpenCard((uint8_t)(poseIdx - 1));
    }
    else if (screen == "bingo") {
        // A card part-way through, so the marked, the lined and the
        // still-missing all show at once.
        Bingo::begin(engine);
        for (int k = 0; k < 6; k++) Bingo::note(Bingo::typeAt((uint8_t)k));
        Bingo::tick(1000);
        uiBingoInit(frame);
        // --pose 1: the panel NEW asks first. Tapped through the real hit
        // test, at the middle of the last button.
        // Pose 2: STATS. Pose 3: a square's card.
        if (poseIdx >= 1) {
            const MeshUi::Rect b = MeshUi::bar(frame, poseIdx == 1 ? 2 : 1, 3);
            uiBingoHitTest(frame, b.x + b.w / 2, poseIdx == 3 ? 60 : b.y + b.h / 2, frame.width(), frame.height());
        }
    }
    else if (screen == "meshmenu")   uiMeshMenuInit(frame);
    else if (screen == "roster" || screen == "squad") {
        // Three members, through the real paths: an advert each so Mesh knows
        // their look, then a sealed HELLO each so MeshTalk puts them on the
        // roster. --pose 1 marks the first of them as still in range.
        // `squad` is the same seeding on the in-range page (SQUAD from the
        // main screen), which wants --pose 1 to have anybody in range.
        if (!Settings::meshDetect()) Settings::cycleMeshDetect();
        if (!Settings::messagesOn()) Settings::toggleMessages();
        MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
        struct Seed { uint8_t mac[6]; uint8_t nick, outfit, shade; const char* name; uint8_t met; };
        static const Seed SEEDS[] = {
            { { 0x24, 0x0A, 0xC4, 0x01, 0x00, 0x01 }, 4, 12, 2, "BIGFOOT", 7 },
            { { 0x24, 0x0A, 0xC4, 0x02, 0x00, 0x02 }, 6,  3, 1, nullptr,   2 },
            { { 0x24, 0x0A, 0xC4, 0x03, 0x00, 0x03 }, 9,  5, 0, "YETI",    1 },
        };
        // Seeded in the past, so that by render time only the one advertised
        // again below is still in range.
        const uint32_t renderNow = SimClock::nowMs;
        SimClock::nowMs = renderNow - 3u * 3600000u;
        uint32_t ctr = 100;
        for (const Seed& sd : SEEDS) {
            SquachMesh::Peer p{};
            p.nick = sd.nick; p.outfit = sd.outfit; p.shade = sd.shade;
            if (sd.name) { p.custom = true; snprintf(p.name, sizeof p.name, "%s", sd.name); }
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, sd.mac, millis());
            // met N times: N hellos, each after the six-minute freshness ran out.
            for (uint8_t k = 0; k < sd.met; k++) {
                uint8_t f[MeshMsg::FRAME_MAX];
                const uint8_t hv[3] = { 1, 7, 9 };
                const size_t n = MeshMsg::sealHello(MeshCrypto::impl(), sd.mac, ctr++, hv, f, sizeof f);
                MeshTalk::onFrame(sd.mac, f, n, sd.name ? sd.name : "");
                SimClock::nowMs += 7 * 60000;
                MeshTalk::tick(millis());
            }
        }
        SimClock::nowMs = renderNow;
        MeshTalk::tick(millis());
        // Only the first is still around: the others were heard long ago.
        if (poseIdx == 1) {
            SquachMesh::Peer p{}; p.nick = 4; p.outfit = 12; p.shade = 2; p.custom = true;
            snprintf(p.name, sizeof p.name, "%s", "BIGFOOT");
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, SEEDS[0].mac, millis());
        }
        // SQUACHSIM_CHAT="<ON MY WAY|>BRING SNACKS": a talk with the first of
        // them, '<' heard and '>' sent, twenty seconds apart.
        if (const char* c = getenv("SQUACHSIM_CHAT")) {
            const uint8_t own[6] = { 0x24, 0x0A, 0xC4, 0x09, 0x09, 0x09 };
            MeshTalk::setOwnMac(own);
            Settings::setMeshConsent(true);
            if (!Settings::meshTransmit()) Settings::cycleMeshTransmit();
            uint32_t n = 500;
            for (const char* q = c; *q; q++) if (*q == '<' || *q == '>') SimClock::nowMs -= 40000;
            for (const char* q = c; *q; n += 4) {
                char txt[MeshMsg::TEXT_MAX + 1] = ""; const char way = *q++; size_t k = 0;
                for (; *q && *q != '|'; q++) if (k < MeshMsg::TEXT_MAX) txt[k++] = *q;
                if (*q) q++;
                txt[k] = 0;
                SimClock::nowMs += 40000;
                if (way == '>') MeshTalk::sendText(txt, millis());
                else for (uint8_t i = 0, tot = MeshMsg::textParts(txt); i < tot; i++) {
                    uint8_t f[MeshMsg::TEXT_FRAME_LEN];
                    MeshTalk::onFrame(SEEDS[0].mac, f, MeshMsg::sealTextPart(MeshCrypto::impl(), SEEDS[0].mac, n + i, txt, i, tot, f, sizeof f), "BIGFOOT");
                }
                MeshTalk::tick(millis());
            }
        }
        uiSquadInit(frame, screen == "roster");
    }
    else if (screen == "phrase")     {
        uiMeshPhraseInit(frame);
        if (phraseMode >= 0) uiMeshPhraseDemo((uint8_t)phraseMode);
    }
    else if (screen == "compose")    {
        uiMeshComposeInit(frame);
        // SQUACHSIM_PRESS="8,3": which of the screen's own targets are tapped,
        // counted the way uiMeshComposeStopRects() lists them.
        for (const char* q = getenv("SQUACHSIM_PRESS"); q && *q; q = strchr(q, ',') ? strchr(q, ',') + 1 : nullptr) {
            uiMeshComposeTick(frame, millis(), engine, false);
            int16_t rx[40], ry[40], rw[40], rh[40];
            const int n = uiMeshComposeStopRects(rx, ry, rw, rh, 40), k = atoi(q) < 0 ? n + atoi(q) : atoi(q);
            if (k >= 0 && k < n) uiMeshComposeTouch(rx[k] + rw[k] / 2, ry[k] + rh[k] / 2, millis());
        }
        if (const char* ty = getenv("SQUACHSIM_TYPED")) uiMeshComposeSetTyped(ty);
    }
    else if (screen == "phone")      {
        // Set rather than toggled: the NVS shim may remember a previous run.
        if (Settings::phoneQwerty() != qwerty) Settings::togglePhoneQwerty();
        if (getenv("SQUACHSIM_MESSAGE")) uiPhoneInitMessage(frame, getenv("SQUACHSIM_MESSAGE"));
        else uiPhoneInit(frame);
        uint32_t tnow = now;
        if (!qwerty) {
            // Key centres, computed the same way ui_phone.cpp lays them out.
            for (size_t i = 0; i < typeSeq.size(); i++) {
                if (typeSeq[i] == '.') { tnow += 900; continue; }
                const int k = typeSeq[i] - '0';
                if (k < 0 || k > 11) continue;
                const int kx = 78 + (164 - (48 * 3 + 3 * 2)) / 2 + (k % 3) * 51 + 24;
                const int ky = 8 + 60 + (k / 3) * 33 + 15;
                uiPhoneTouch(kx, ky, tnow, PhoneTouch::DOWN);
                tnow += 120;
            }
        } else {
            tick(tnow);                  // the screen lays its keys out on draw
            simType(typeSeq, tnow, false);
        }
#if SQW_LETTER_WHEEL
        // SQUACHSIM_TYPE=BIG turns the wheel to each letter; _TURN=n steps it on.
        if (const char* ty = getenv("SQUACHSIM_TYPE")) for (; *ty; ty++) { for (int k = 0; k < *ty - 'A'; k++) uiPhoneWheel(1); uiPhoneWheelTake(); }
        if (const char* tn = getenv("SQUACHSIM_TURN")) for (int k = atoi(tn); k; k += k > 0 ? -1 : 1) uiPhoneWheel(k > 0 ? 1 : -1);
#endif
    }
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
                Places::forceNewAt(t0, 407128000, -740060000, true);
                Trail::noteSighting(row, -78, t0);
                Trail::noteSighting(row, -74, t0 + 4u * 60000u);
                Places::forceNewAt(t0 + 17u * 60000u, 407210000, -739960000, false);
                Trail::noteSighting(row, -72, t0 + 17u * 60000u);
                Trail::noteSighting(row, -70, t0 + 22u * 60000u);
                Places::forceNewAt(t0 + 34u * 60000u, 407260000, -739900000, false);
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
#if defined(CYD_GPS)
        if (gps) {
            gpsFeed(now);
            uiAlertSetPlace(true, Gnss::fix().lat7, Gnss::fix().lon7, false);
        }
#endif
        // The banners, the way main.cpp sets them: after init, which clears them.
        if (alertFirst)    uiAlertSetFirst(true);
        if (alertNight)    uiAlertSetNight(true);
        if (alertLastFree) uiAlertSetLastFree(true);
    }

    // After uiSettingsInit(), which clears any pending question.
    if (confirmRow >= 0) uiSettingsSetConfirm((SettingsRow)confirmRow);
    // --scroll drives whichever list is on screen, not just SETTINGS. Every
    // one of them clamps at the bottom now, and a flag that could only reach
    // one of the eight could only ever test one of them.
    for (int k = 0; k < scrollBy; k++) {
        if      (screen == "log")        uiLogScroll(1);
        else if (screen == "rawscan")    uiRawScanScroll(1);
        else if (screen == "power")      uiPowerScroll(1);
        else if (screen == "security")   uiSecurityScroll(1);
        else if (screen == "light")      uiLightScroll(1);
        else if (screen == "detfilter")  uiDetFilterScroll(1);
        else if (screen == "ignorelist") uiIgnoreListScroll(1);
        else if (screen == "lorasettings") uiLoraSettingsScrollBy(26);
        else                             uiSettingsScroll(1);
    }

    // SQUACHSIM_XYZZY=1 keeps the magic word up on the TERMINAL background and
    // passes each tap on to Squachy, the way main.cpp does on a board -- so
    // three --tap flags can play the whole YZZERD unlock.
    const bool xyzzy = getenv("SQUACHSIM_XYZZY") != nullptr;
    // A tap that lands on Squachy is his, as main.cpp has it: noted where it
    // landed, then a pet (or, on his shades with the aura lit, a reading).
    // Anything else is the background's.
    auto tapAt = [&](int x, int y, uint32_t when) {
        if (screen == "lorasettings") { uiLoraSettingsTap(x, y, when); return; }
        // The pet first, as on the board: a still tap is a grab and a let-go.
        // ALLEY CAT first, as main.cpp has it: a still tap is a press and a lift.
        if (AlleyMode::captures(true, x, y, when)) AlleyMode::captures(false, x, y, when);
        else if (Pet::clippyHit(x, y)) { Pet::clippyGrab(x, y, when); Pet::clippyRelease(when); }
        else if (uiClearEncounterTap(x, y, when)) {}   // the Lost Signal, the Elder's photo
        else if (Squachy::hitTest(x, y)) { Squachy::noteTapAt(x, y); Squachy::trigger(Squachy::Event::PETTED); }
        // The screen edges, only for her alley here: --bg picks the scene otherwise.
        else if (Settings::alleyMode() && (x < W / 10 || x >= W - W / 10)) { if (!AlleyMode::edgeTap(when)) Settings::cycleBackground(); }
        else {
            Theme::backgroundTap(x, y, when);
            if (Theme::consumeOwlReek()) Squachy::unlockShambler();
            if (Theme::consumeRedGlyph()) Squachy::unlockTh3();
            if (Theme::consumeIglooKnock()) Squachy::unlockMeaty("Who's there? Oh. It's you. I'm comin' out.");
        }
        Theme::setOwlAsks(!Squachy::shamblerUnlocked());
        Theme::setRedGlyph(!Squachy::th3Unlocked());
    };
    Theme::setOwlAsks(!Squachy::shamblerUnlocked());
    Theme::setRedGlyph(!Squachy::th3Unlocked());
    auto xyzzyStep = [&]() {
        if (!xyzzy) return;
        Theme::summonXyzzy();
        if (const uint8_t said = Theme::consumeXyzzy()) Squachy::magicWord(said);
    };
    // SQUACHSIM_GRAB=x:y -- a finger holding him up there, from frame 20.
    int grabX = -1, grabY = -1;
    if (const char* g = getenv("SQUACHSIM_GRAB")) sscanf(g, "%d:%d", &grabX, &grabY);
    bool grabbed = false;
    auto grabStep = [&]() {
        if (grabX < 0) return;
        if (!grabbed) { grabbed = true; Squachy::trigger(Squachy::Event::HELD); }
        Squachy::grabTo(grabX, grabY);
    };
    // SQUACHSIM_WANDERAT=n starts the wander at warm-up frame n instead of
    // at the capture, so a clip can open partway through it.
    const int wanderAt = getenv("SQUACHSIM_WANDERAT") ? atoi(getenv("SQUACHSIM_WANDERAT")) : -1;
    const int8_t wanderDir = getenv("SQUACHSIM_WANDER") && atoi(getenv("SQUACHSIM_WANDER")) < 0 ? -1 : 1;
    for (int i = 0; i < frames; i++) {
        const uint32_t tNow = now + (uint32_t)i * STEP_MS;
        if (i == wanderAt) { SimClock::nowMs = tNow; Squachy::wanderNow(wanderDir); }
        if (i > 20) grabStep();
        if (!tick(tNow)) { usage(); return 2; }
        // After the frame, so the tap lands on something just drawn:
        // backgroundTap() hit-tests published positions and ignores anything
        // that has not been refreshed in the last few frames.
        for (int k = 0; k < tapN; k++)
            if (taps[k].f == i) tapAt(taps[k].x, taps[k].y, tNow);
        xyzzyStep();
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

    // SQUACHSIM_THROW=who:x0:y0:x1:y1 -- a throw at the start of the
    // capture. who is s (Squachy: held past the hold time, then flung) or c
    // (C1iPPY: grabbed, then flung; x0 -1 starts on him, x1,y1 relative). The finger goes from x0,y0 to x1,y1 over
    // four frames and lets go on the fifth.
    char thWho = 0;
    int thX0 = 0, thY0 = 0, thX1 = 0, thY1 = 0;
    if (const char* g = getenv("SQUACHSIM_THROW"))
        if (sscanf(g, "%c:%d:%d:%d:%d", &thWho, &thX0, &thY0, &thX1, &thY1) != 5) thWho = 0;
    auto throwStep = [&](int s, uint32_t t) {
        if (!thWho) return;
        const int hold = thWho == 's' ? 20 : 0;     // Squachy wants a hold first
        if (s > hold + 5) return;
        SimClock::nowMs = t;
        if (s <= hold) {
            if (thWho == 's') { if (s == 0) Squachy::trigger(Squachy::Event::HELD); Squachy::grabTo(thX0, thY0); }
            else if (s == 0) {
                // A negative x0 means "wherever he is", and x1,y1 is then how
                // far the finger goes from there.
                int px, py;
                if (thX0 < 0 && Pet::clippyCenter(px, py)) { thX1 += px; thY1 += py; thX0 = px; thY0 = py; }
                Pet::clippyGrab(thX0, thY0, t);
            }
            return;
        }
        const int k = s - hold;
        if (k <= 4) {
            const int x = thX0 + (thX1 - thX0) * k / 4, y = thY0 + (thY1 - thY0) * k / 4;
            if (thWho == 's') Squachy::grabTo(x, y); else Pet::clippyDrag(x, y, t);
        } else {
            if (thWho == 's') Squachy::release(); else Pet::clippyRelease(t);
        }
    };
    for (int s = 0; s < sequence; s++) {
        const uint32_t sNow = now + (uint32_t)(frames + s) * STEP_MS;
        grabStep();
        throwStep(s, sNow);
        // SQUACHSIM_WANDER=1 or -1: his edge-to-edge wander, starting with the capture.
        if (s == 0 && wanderAt < 0 && getenv("SQUACHSIM_WANDER")) { SimClock::nowMs = sNow; Squachy::wanderNow((int8_t)atoi(getenv("SQUACHSIM_WANDER"))); }
        if (gps) gpsFeed(sNow);
        // SQUACHSIM_SAYAT="F:line|F:line": he says each line at capture frame
        // F. "@UP" reaches up (the high five's arm), "@LAUGH" cracks up,
        // "@ENC n" starts random encounter n, "@MISS" drops the die for
        // nothing, "@POSE n ms" holds a VisitPose.
        if (const char* sa = getenv("SQUACHSIM_SAYAT")) {
            const char* p = sa;
            while (*p) {
                const int f = atoi(p);
                const char* c = strchr(p, ':'); if (!c) break;
                const char* e = strchr(c + 1, '|');
                std::string line(c + 1, e ? (size_t)(e - c - 1) : strlen(c + 1));
                if (f == s) {
                    SimClock::nowMs = sNow;
                    if (line == "@UP") Squachy::visitReach(sNow, 1400, Squachy::Reach::UP);
                    else if (line == "@LAUGH") Squachy::visitLaugh(sNow);
                    // "@ENC n": random encounter n starts at this frame, so a
                    // clip can show the screen before it.
                    // "@MISS n" is a miss showing n (a 1 bounces off his
                    // head), "@ENC n SHINY" a natural 20, "@FREE" earns the
                    // free roll and "@ROLL" throws it.
                    else if (line.rfind("@MISS", 0) == 0) Encounters::forceMiss((uint8_t)atoi(line.c_str() + 5));
                    else if (line.rfind("@ENC", 0) == 0) Encounters::force((Encounters::Kind)atoi(line.c_str() + 4), line.find("SHINY") != std::string::npos);
                    else if (line == "@FREE") Encounters::setFree(true);
                    else if (line == "@PEER") { static SquachMesh::Peer walkIn; walkIn.outfit = 3; uiClearSetGuest(&walkIn); }   // somebody real, at this frame
                    else if (line == "@ROLL") uiClearFreeRoll();
                    else if (line == "@PLAY") uiClearDiePlayNow();   // the waiting die goes over to be booted
                    // "@POSE n ms": he holds VisitPose n for ms milliseconds.
                    else if (line.rfind("@POSE", 0) == 0) {
                        int pn = 0, pms = 1000;
                        sscanf(line.c_str() + 5, "%d %d", &pn, &pms);
                        Squachy::visitPose(sNow, (uint32_t)pms, (Squachy::VisitPose)pn);
                    }
                    else {
                        // He keeps the pointer for as long as the bubble is up.
                        static std::string kept[16]; static int keptN = 0;
                        kept[keptN % 16] = line;
                        Squachy::announce(kept[keptN++ % 16].c_str());
                    }
                }
                if (!e) break;
                p = e + 1;
            }
        }
        tick(sNow);
        // --tap frame numbers run straight on through the capture, so a tap
        // can land on a frame you can actually look at afterwards.
        for (int k = 0; k < tapN; k++)
            if (taps[k].f == frames + s) tapAt(taps[k].x, taps[k].y, sNow);
        xyzzyStep();
        // SQUACHSIM_PETLOG=1: the pet's drawn position every captured frame,
        // and Squachy's, for checking that nothing teleports.
        if (getenv("SQUACHSIM_PETLOG")) {
            int px = -999, py = -999, cx = -999, hw = 0, tp = 0, bt = 0;
            Pet::drawnAt(px, py);
            Squachy::lastFootprint(cx, hw, tp, bt);
            printf("petlog %d %d %d %d\n", s, px, py, cx);
        }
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
