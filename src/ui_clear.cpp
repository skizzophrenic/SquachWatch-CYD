// DSQWatch — the home screen
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_clear.h"
#include "draw_band.h"
#include "frame_prof.h"
#include "theme.h"
#include "serious.h"
#include "detection.h"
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
// drawTitleBar() paints the gear (x 0..28) and throws its title argument away, so the rest of it is genuinely empty -- and it is drawn BEFORE this,
// which is what makes the placement safe rather than merely available.
//
static bool    s_watchPillOn = false;
static int16_t s_wpX = 0, s_wpY = 0, s_wpW = 0, s_wpH = 0;

static void drawWatchPill(TFT_eSPI& t, int screenW, bool watching, bool hunting) {
    // HUNT wins the label when both are set: it is the active, look-at-me mode.
    // The two are independent slots (see DetectionEngine), so both can be on.
    const char* txt = hunting ? "HUNT" : "WATCH";
    const uint16_t accent = hunting ? Theme::AMBER : Theme::CYAN;
    t.setTextSize(1);
    // 16 in a 20px bar: two rows of clearance top and bottom.
    const int bh = 16;
    const int bw = 16 + t.textWidth(txt) + 7;
    // Past the gear, and as much kept clear on the right: in the middle.
    const int spanL = 32;
    const int spanR = screenW - 32;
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

// The busiest second of each of the last sixty minutes, for the summary's graph.
static uint8_t  s_air[60];
static uint8_t  s_airHead = 0;
static uint32_t s_airMinute = 0xFFFFFFFF;
#if !defined(ESP_PLATFORM)
void uiClearAirSim(int i, uint8_t v) { s_air[i % 60] = v; }   // the emulator's made-up hour
#endif
static void airTick(uint32_t now) {
    const uint32_t minute = now / 60000;
    if (minute != s_airMinute) {
        if (s_airMinute != 0xFFFFFFFF) { s_airHead = (uint8_t)((s_airHead + 1) % 60); s_air[s_airHead] = 0; }
        s_airMinute = minute;
    }
    const uint32_t rate = advertRate();
    if (rate > s_air[s_airHead]) s_air[s_airHead] = (uint8_t)(rate > 255 ? 255 : rate);
}

void uiClearTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool scanMenu) {
    const int w = t.width();
    const int h = t.height();
    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    const int titleBottom = 16;

    FrameProf::lap(FrameProf::CHROME);
    airTick(now);
    Serious::home(t, now, eng, s_air, s_airHead, titleBottom + 2, bar.y - 2);
    FrameProf::lap(FrameProf::BG);

    // Title bar at the top
    if (DrawBand::has(0, titleBottom)) Theme::drawTitleBar(t, ">> DSQWATCH <<  SCANNING");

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
            if (watching || hunting) drawWatchPill(t, w, watching, hunting);
        }
    }


    if (DrawBand::has(bar.y, bar.y + bar.h))
        Theme::drawButtonBar(t, ButtonId::NONE,
                             scanMenu ? Theme::ButtonBarMode::SCAN_PICKER : Theme::ButtonBarMode::MAIN);
    FrameProf::lap(FrameProf::CHROME);
}
