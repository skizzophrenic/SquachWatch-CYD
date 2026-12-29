// SquachWatch-CYD — the home screen
#include "ui_clear.h"
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
#include "ui_lorachat.h"
#endif
#include "clock.h"      // the watch's corner clock
#include "draw_band.h"
#include "frame_prof.h"
#include "theme.h"
#include "security.h"
#include "serious.h"
#include "settings.h"
#include "detection.h"
#include "ignore_list.h"
#include "my_alerts.h"     // MY ALERTS takes the twelfth counter while its list is in use
#if defined(CYD_GPS)
#include "gnss.h"       // the GPS label in the top bar
#include "wardrive.h"   // the Cardputer's wardrive tag in the same spot
#endif
#include <Arduino.h>

// ---- the watch/hunt indicator ------------------------------------------------
// Until this existed, a watch was invisible: its label was drawn in exactly one
// place, the alert screen, which only appears when the target comes back into
// range AND the 30s cooldown has passed. Set one and walk away and there was no
// way to learn it was still running -- or that you had set one at all.
//
// In the TITLE BAR's empty middle, not down by the counters. The bottom-left
// corner looked free and is not: the landscape counter row is 312px wide on a
// 320px screen, so it starts at x=4 -- exactly where this sat -- and
// drawCounterLine() runs later in the same tick and painted over it. Portrait
// is worse: that row overflows the screen. The renders showed no pill at all.
//
// drawTitleBar() paints the gear (x 0..28), the rotate icon (right 28px) and
// the lock (26px inside that right group) and throws its title argument away,
// so the span between them is genuinely empty -- and it is drawn BEFORE this,
// which is what makes the placement safe rather than merely available.
//
static bool    s_watchPillOn = false;

// The watch's corner clock: 12-hour, cyan on a black tile like the icons, just
// left of whichever right-hand icons are showing (the corner itself when
// rotation is locked, the default). Only once the time is real -- a guessed or
// unset clock draws nothing. Returns where the WATCH pill's free span must end, or -1.
static int16_t s_cornerClockPillR = -1;

// ---- the battery: whoever can read it registers here ---------------------------
static BatterySource s_battSrc = nullptr;
void uiClearSetBatterySource(BatterySource fn) { s_battSrc = fn; }
bool uiClearBatteryNow(uint8_t& pct, bool& charging) { return s_battSrc && s_battSrc(pct, charging); }
// The battery as last read: once a second at most. False with no cell to show.
static bool battRead(uint32_t now, uint8_t& pctOut, bool& chgOut) {
    if (!s_battSrc) return false;
    static uint32_t at = 0;
    static bool     has = false, chg = false;
    static uint8_t  pct = 0;
    if (!at || now - at >= 1000) {
        at = now ? now : 1;
        has = s_battSrc(pct, chg);
        if (pct > 100) pct = 100;
    }
    pctOut = pct; chgOut = chg;
    return has;
}


#if defined(TWATCH_S3)
void twatchGpsBadge(TFT_eSPI& t);   // main.cpp: the GPS counter, top centre, while the GPS is on
#endif
#if SQUACH_LORA && (defined(TWATCH_S3) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
void twatchLoraBadge(TFT_eSPI& t);  // main.cpp: LORA n NEW, under it, while chats are unread
#endif
#if defined(TWATCH_S3)
static int16_t drawCornerClock(TFT_eSPI& t, int w) {
    if (!Clock::trusted()) return -1;
    char tm[8];
    Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour());
    t.setTextSize(2);
    const int icons = Theme::titleBarRightIconsX(w);
    const int right = icons - (icons < w ? 2 : 4);
    const int tw = t.textWidth(tm) - 2;   // no spacing column after the last glyph
    const int x = right - tw;
    t.fillRect(x - 3, 0, tw + 6, 20, TFT_BLACK);
    t.setTextColor(Theme::CYAN, TFT_BLACK);
    t.setCursor(x, 3);
    t.print(tm);
    return (int16_t)(x - 3 - 4);
}
#endif
#if defined(CYD_GPS)
// The GPS label, left of the right-hand icons in the top bar: there only
// while the GPS has a fresh fix (or a bench fix typed in on the console), and
// always red, whatever the theme or the rain colour (2026-10-18). Drawn
// straight after the background like the watch's corner clock. Returns where
// the WATCH pill's free span must end, or -1.
static const int GPS_LABEL_W_PLAIN = 22;
#if defined(CARDPUTER_ADV)
// With wardrive on, the label is a wardrive tag: green rows written, amber
// satellites heard while it waits, red when there is no GPS or no card.
// With it off, the label is the one every GPS board has.
static const int GPS_LABEL_W_WD = 52;
static int gpsLabelW() { return Wardrive::enabled() ? GPS_LABEL_W_WD : GPS_LABEL_W_PLAIN; }
static bool gpsLabelShown() { return Wardrive::enabled() || Gnss::fresh(millis()) || Gnss::faked(); }
static void wardriveTag(char* buf, size_t n, uint16_t& col) {
    const uint32_t now = millis();
    const bool talking = Gnss::lastGoodMs() && now - Gnss::lastGoodMs() < 5000;
    const Wardrive::SdState st = Wardrive::sdState(now);
    const uint32_t r = Wardrive::written();
    if (st == Wardrive::SdState::NO_CARD)         { snprintf(buf, n, "NO CARD"); col = Theme::RED; }
    else if (st == Wardrive::SdState::LOW_MEMORY) { snprintf(buf, n, "WD MEM"); col = Theme::RED; }
    else if (!talking)                            { snprintf(buf, n, "NO GPS"); col = Theme::RED; }
    else if (st == Wardrive::SdState::LOGGING) {
        if (r < 10000) snprintf(buf, n, "WD %lu", (unsigned long)r);
        else           snprintf(buf, n, "WD %lu.%luK", (unsigned long)(r / 1000), (unsigned long)(r / 100 % 10));
        col = Theme::GREEN;
    }
    else { snprintf(buf, n, "WD %u SAT", Gnss::sky().heard); col = Theme::AMBER; }
}
#else
static int gpsLabelW() { return GPS_LABEL_W_PLAIN; }
static bool gpsLabelShown() { return Gnss::fresh(millis()) || Gnss::faked(); }
#endif
static int16_t drawGpsLabel(TFT_eSPI& t, int w) {
    if (!gpsLabelShown()) return -1;
    uint16_t col = 0xF800;          // TFT_RED, not a theme colour
    char txt[12] = "GPS";
#if defined(CARDPUTER_ADV)
    if (Wardrive::enabled()) wardriveTag(txt, sizeof txt, col);
#endif
    const int lw = gpsLabelW();
    const int right = Theme::titleBarRightIconsX(w) - 2;
    const int x = right - lw;
    t.setTextSize(1);
    t.fillRect(x, 0, lw, 20, TFT_BLACK);
    t.setTextColor(col, TFT_BLACK);
    t.setCursor(x + (lw - (t.textWidth(txt) - 1)) / 2, 6);
    t.print(txt);
    return (int16_t)(x - 4);
}
#endif
static int16_t s_wpX = 0, s_wpY = 0, s_wpW = 0, s_wpH = 0;

// spanR: the right end of the free span. -1 keeps the old fixed reserve for
// the rotate button and the padlock; the watch passes the corner clock's
// left edge instead, which already sits left of both.
static void drawWatchPill(TFT_eSPI& t, int screenW, bool watching, bool hunting, int spanR = -1) {
    // HUNT wins the label when both are set: it is the active, look-at-me mode.
    // The two are independent slots (see DetectionEngine), so both can be on.
    const char* txt = hunting ? "HUNT" : "WATCH";
    const uint16_t accent = hunting ? Theme::AMBER : Theme::CYAN;
    t.setTextSize(1);
    // 16 in a 20px bar: two rows of clearance top and bottom.
    const int bh = 16;
    const int bw = 16 + t.textWidth(txt) + 7;
    // Left edge of the free span, past the gear. The right limit is the rotate
    // icon (28) plus the lock (26) -- reserve both whether or not either is
    // showing, so the pill cannot move when a PIN is set or rotation locked.
    const int spanL = 32;
    if (spanR < 0) spanR = screenW - 54;
    int x = spanL + ((spanR - spanL) - bw) / 2;
    if (x < spanL) x = spanL;
    const int y = (20 - bh) / 2;
    t.fillRoundRect(x, y, bw, bh, 4, Theme::BG);
    t.drawRoundRect(x, y, bw, bh, 4, accent);
    // An eye: open for a passive watch, with a line through it for a hunt.
    t.drawCircle(x + 9, y + bh / 2, 4, accent);
    t.fillCircle(x + 9, y + bh / 2, 1, accent);
    if (hunting) t.drawFastHLine(x + 3, y + bh / 2, 12, accent);
    t.setTextColor(accent, Theme::BG);
    t.setCursor(x + 16, y + (bh - 8) / 2);
    t.print(txt);
    // A finger-sized target: the bar is only 20px tall, so grow downward.
    s_wpX = (int16_t)(x - 4); s_wpY = (int16_t)0;
    s_wpW = (int16_t)(bw + 8); s_wpH = (int16_t)(bh + 14);
    s_watchPillOn = true;
}

bool uiClearWatchPillHit(int x, int y) {
    return s_watchPillOn &&
           x >= s_wpX && x < s_wpX + s_wpW && y >= s_wpY && y < s_wpY + s_wpH;
}

void uiClearInit(TFT_eSPI& t) {
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants of whatever screen was drawn before when t is a sprite.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

static const char* counterLabel(DetectionType t) {
    switch (t) {
        case DetectionType::FLOCK:       return "FLOCK";
        case DetectionType::AXON:        return "AXON";
        // Not just Meta any more -- Snap Spectacles and Luxottica land here too.
        case DetectionType::META:        return "GLASS";
        case DetectionType::SKIMMER:     return "SKIM";
        // AIRTAG doubles as the combined "TRACKER" bucket here -- see
        // counterCount() below. GOOGLE_TAG/TILE/SAMSUNG_TAG keep their
        // own labels everywhere else (LOG screen, colors, vendor
        // names); this is just the compact main-screen row folding all
        // four BLE-tracker types into one column to save space. RING
        // folds into CAM the same way.
        case DetectionType::AIRTAG:      return "TRACKER";
        case DetectionType::DRONE:       return "DRONE";
        case DetectionType::RAVEN:       return "RAV";
        case DetectionType::ALPR:        return "ALPR";
        case DetectionType::CAMERA:      return "CAM";
        case DetectionType::SAMSUNG_TAG: case DetectionType::GOOGLE_TAG: return "TRACKER";   // its own picture, when it is the only kind there
        case DetectionType::TILE:        return "TILE";
        case DetectionType::RING:        return "RING";
        case DetectionType::LISTENER:    return "MIC";
        // Four letters, like HACK: this row is packed six-across.
        case DetectionType::IBEACON:     return "BCON";
        case DetectionType::DEAUTH:      return "DEAUTH";
        case DetectionType::EVILTWIN:    return "EVIL";
        // Four letters, not "HACKER": this row is packed six-across in
        // landscape and four-across on a 240px portrait panel. EVILTWIN
        // keeps its own label everywhere else -- it just does not get its
        // own column here, because its count is inside this one.
        case DetectionType::HACKER:      return "HACK";
        case DetectionType::LORAWAN:     return "LWAN";
        case DetectionType::MINE:        return "MINE";
        default:                         return "?";
    }
}

// GOOGLE_TAG, TILE and SAMSUNG_TAG's counts fold into AIRTAG's here
// (see counterLabel's "TRACKER" case above) -- they're still tracked
// and displayed as their own distinct types everywhere else (LOG
// screen, colors, vendor labels), just combined into one number/column
// on this compact row to free up space, especially under the 4-per-row
// portrait cap.
//
// SAMSUNG_TAG joined the fold when EVILTWIN was added: they're all
// "something is quietly tracking you" and read fine as one number,
// whereas a rogue AP is a different kind of problem and had nowhere to
// go. It has somewhere to go now -- HACKER, below. Row stays at 12
// columns either way, so the layout has never moved.
// MY ALERTS takes the twelfth column while its list has anything in it, and
// beacons (which otherwise have that column) fold into TRACKER for as long as
// it does -- they are filed with the trackers everywhere else already. Twelve
// columns either way, so the row never grows into Squachy's band.
static bool mineColumn()   { return MyAlerts::count() > 0; }
static bool beaconFolded() { return mineColumn() && Settings::typeEnabled(DetectionType::IBEACON); }

// The same folds, asked the other way round: which column a device lands in.
static bool uiClearColumnHolds(DetectionType column, DetectionType d) {
    if (d == column) return true;
    switch (column) {
        case DetectionType::AIRTAG:
            return d == DetectionType::GOOGLE_TAG || d == DetectionType::TILE || d == DetectionType::SAMSUNG_TAG ||
                   (d == DetectionType::IBEACON && beaconFolded());
        case DetectionType::CAMERA: return d == DetectionType::RING || d == DetectionType::LISTENER;
        case DetectionType::HACKER: return d == DetectionType::EVILTWIN;
        default:                    return false;
    }
}

// All types in one place, chunked into rows of at most MAX_PER_ROW at
// draw time (see uiClearTick()) instead of two hand-split arrays --
// the old 7-and-6 split ran wide enough on a narrow 240px portrait
// screen that FLOCK (first on the line) got clipped off the left edge
// entirely. A hard per-row cap fixes that on both boards, not just
// AWOK's narrower panel.
//
// THE RULE THIS ROW KEEPS: every type that can be detected is counted in
// one of these columns, whether or not it has one of its own. Three folds
// do that (see counterLabel/counterCount above) -- GOOGLE_TAG, TILE and
// SAMSUNG_TAG into TRACKER, EVILTWIN into HACK, RING into CAM -- which is
// what keeps the row at eleven fixed columns on a screen that has room for
// twelve.
static const DetectionType FIXED_COUNTER_TYPES[] = {
    DetectionType::FLOCK,   DetectionType::AXON,     DetectionType::META,   DetectionType::SKIMMER,
    DetectionType::RAVEN,   DetectionType::AIRTAG,   DetectionType::DRONE,  DetectionType::ALPR,
    DetectionType::CAMERA,  DetectionType::HACKER,   DetectionType::DEAUTH,
};
static const uint8_t FIXED_COUNTER_TYPES_N =
    sizeof(FIXED_COUNTER_TYPES) / sizeof(FIXED_COUNTER_TYPES[0]);
// ...and the twelfth column goes to beacons, but only while the type is
// switched on. It ships off (DEFAULT_OFF in settings.cpp) because one shop
// can put dozens of them in range, so most boards never see this column;
// the one that asked for the type gets it, and the rule above stays true
// without anybody having to remember it. Twelve is what this row has
// always drawn, so the layout never grows.
//
// A board with a LoRa radio has one more thing it can catch, a LoRaWAN
// operator's network, and the rule above gives it a column: LWAN, after the
// rest. Nothing folds it in -- it is neither a tracker, a camera nor an
// attack. A column with nothing in it is not drawn, so the row only grows
// while an operator is in earshot.
#if SQUACH_LORA
static const uint8_t LORA_COUNTER_TYPES = 1;
#else
static const uint8_t LORA_COUNTER_TYPES = 0;
#endif
static const uint8_t MAX_COUNTER_TYPES = FIXED_COUNTER_TYPES_N + 1 + LORA_COUNTER_TYPES;
static uint8_t activeCounterTypes(DetectionType* out) {
    uint8_t n = 0;
    for (; n < FIXED_COUNTER_TYPES_N; n++) out[n] = FIXED_COUNTER_TYPES[n];
    if (mineColumn())                                       out[n++] = DetectionType::MINE;
    else if (Settings::typeEnabled(DetectionType::IBEACON)) out[n++] = DetectionType::IBEACON;
#if SQUACH_LORA
    out[n++] = DetectionType::LORAWAN;
#endif
    return n;
}
#include "ui_terminal.inc"

static bool s_fob = false;
void uiClearSetFob(bool on) { s_fob = on; }
// The Cardputer ADV with the EXT screen on: the built-in screen is the main
// screen's buttons, tiles and menu with no scene, and in the middle the
// counts and the hotkeys.
static bool s_infoOnly = false;
void uiClearInfoOnly(bool on) { s_infoOnly = on; }


void uiClearTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool scanMenu) {
    const int w = t.width();
    const int h = t.height();
    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    // FOB MODE: no buttons, so the bar's rows belong to the page.
    if (s_fob) bar.y = h + 2;
    const int titleBottom = 16;

    FrameProf::lap(FrameProf::CHROME);
    // The Cardputer's built-in screen with the EXT screen on shows no page.
    if (s_infoOnly) t.fillRect(0, 0, w, h, Theme::BG);
    else            uiTerminalDraw(t, now, eng, titleBottom + 2, bar.y - 2);
    FrameProf::lap(FrameProf::BG);
#if defined(TWATCH_S3)
    if (DrawBand::has(0, titleBottom)) s_cornerClockPillR = drawCornerClock(t, w);
    twatchGpsBadge(t);
#if SQUACH_LORA
    twatchLoraBadge(t);
#endif
#endif
#if defined(CYD_GPS)
    if (DrawBand::has(0, titleBottom)) s_cornerClockPillR = drawGpsLabel(t, w);
#endif
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    twatchLoraBadge(t);   // LORA n NEW, under the GPS label
#endif

    // Title bar at the top
    if (DrawBand::has(0, titleBottom) && !s_fob) Theme::drawTitleBar(t, ">> SQUACHWATCH <<  SCANNING");

    // The watch/hunt indicator, in the title bar's empty middle. AFTER the bar
    // itself, which repaints that whole band -- see drawWatchPill()'s comment
    // for why the first attempt at this was invisible. Drawn in every mode,
    // whenever either target is set.
    {
        const bool watching = eng.watching();
        const bool hunting  = eng.huntKind()  != DetectionEngine::WatchKind::NONE;
        // The flag goes inside the guard with the drawing it describes. Left
        // outside it, the pass that cannot reach the title bar would clear a
        // pill the other pass had just drawn, and it would stop being tappable.
        if (DrawBand::has(0, titleBottom)) {
            s_watchPillOn = false;
            // Right of the pill: the watch's corner clock, drawn earlier (see
            // drawCornerClock()); -1 elsewhere, the old fixed reserve.
            if (watching || hunting) drawWatchPill(t, w, watching, hunting, s_cornerClockPillR);
        }
    }

    if (s_infoOnly) {
        // This boot's only: the rows the black box brought back were last boot's.
        unsigned seen = 0;
        for (uint8_t i = 0; i < eng.logCount(); i++) {
            const Detection* d = eng.logAt(i);
            if (d && !d->restored) seen++;
        }
        int y = 24;
        t.setTextFont(1); t.setTextSize(1); t.setTextWrap(false);
        t.setTextColor(Theme::AMBER, Theme::BG);
        t.setCursor(6, y); t.print("HOME IS ON THE BIG SCREEN"); y += 13;
        char line[48];
        snprintf(line, sizeof line, "Seen this boot: %u   In the log: %u",
                 seen, (unsigned)eng.logCount());
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(6, y); t.print(line); y += 13;
#if defined(CARDPUTER_ADV) && defined(CYD_GPS)
        if (Wardrive::enabled()) {
            char st[24];
            Gnss::status(now, st, sizeof st);
            const bool logging = Wardrive::sdState(now) == Wardrive::SdState::LOGGING;
            if (Wardrive::sdState(now) == Wardrive::SdState::NO_CARD) snprintf(st, sizeof st, "NO CARD");
            snprintf(line, sizeof line, "WARDRIVE %s  rows %lu", st, (unsigned long)Wardrive::written());
            t.setTextColor(logging ? Theme::GREEN : Theme::AMBER, Theme::BG);
            t.setCursor(6, y); t.print(line); y += 13;
        }
#endif
        y += 3;
        static const char* const KEYS[] = {
            "S scan   L log   D desk",
            "E turns the EXT screen off",
            "ESC back   arrows move   ENTER press",
        };
        t.setTextColor(Theme::CYAN, Theme::BG);
        for (const char* k : KEYS) {
            if (y + 8 > bar.y - 3) break;
            t.setCursor(6, y); t.print(k); y += 11;
        }
    }

    if (DrawBand::has(bar.y, bar.y + bar.h) && !s_fob)
        Theme::drawButtonBar(t, ButtonId::NONE,
                             scanMenu ? Theme::ButtonBarMode::SCAN_PICKER : Theme::ButtonBarMode::MAIN);
    FrameProf::lap(FrameProf::CHROME);
}
