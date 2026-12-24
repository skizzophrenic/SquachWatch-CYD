// SquachWatch-CYD — Squachy's diary screen implementation
#include "plain_words.h"
#include "ui_diary.h"
#include "theme.h"
#include "squachy.h"
#include <Arduino.h>

// Stamped in by extra_script.py from `git describe` at build time — see
// platformio.ini. Falls back if that step is somehow skipped.
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif

void uiDiaryInit(TFT_eSPI& t) {
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants of whatever screen was drawn before when t is a sprite.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

static void formatDuration(uint32_t ms, char* buf, size_t n) {
    uint32_t sec  = ms / 1000;
    uint32_t days = sec / 86400; sec %= 86400;
    uint32_t hrs  = sec / 3600;  sec %= 3600;
    uint32_t mins = sec / 60;
    if (days > 0)      snprintf(buf, n, "%lud %luh", (unsigned long)days, (unsigned long)hrs);
    else if (hrs > 0)  snprintf(buf, n, "%luh %lum", (unsigned long)hrs, (unsigned long)mins);
    else if (mins > 0) snprintf(buf, n, "%lum", (unsigned long)mins);
    else               snprintf(buf, n, "<1m");
}

static void drawStat(TFT_eSPI& t, int w, int y, int h, const char* label, const char* value) {
    if (Theme::compact()) t.fillRect(0, y, w, h, Theme::BG);
    else Theme::drawListRowPanel(t, w + 4, y, h + 2);
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(8, y + (h - t.fontHeight()) / 2);
    t.print(label);
    t.setTextColor(Theme::WHITE, Theme::BG);
    int vw = t.textWidth(value);
    t.setCursor(w - 8 - vw, y + (h - t.fontHeight()) / 2);
    t.print(value);
    Theme::bodyFontOff(t);
    if (Theme::compact()) t.drawFastHLine(4, y + h - 1, w - 8, Theme::PURPLE);
}

void uiDiaryTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    int w = t.width();

    char title[32];
    snprintf(title, sizeof(title), "%s'S DIARY", Squachy::nickname());
    Theme::pageBackdrop(t, now);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, title);

    const int top  = Theme::titleBarH();
    // 22 rather than 24: nine rows plus the hint is 226px, which fits a
    // 240px panel. At 24 the ninth row pushed the hint off the bottom.
    // Thirteen rows a stat on a compact screen (240x135): all nine fit, with
    // no room for the hint, which the cursor makes unneeded there.
    // 30 on the large panels, whose rows are the 16-row body font.
    const int rowH = Theme::compact() ? 13 : Theme::large() ? 30 : 22;
    char buf[24];

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)eng.lifetimeTotal());
    drawStat(t, w, top + 0 * rowH, rowH, "LIFETIME CATCHES", buf);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)Squachy::bootCount());
    drawStat(t, w, top + 1 * rowH, rowH, "BOOTS", buf);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)Squachy::petCount());
    drawStat(t, w, top + 2 * rowH, rowH, "TIMES PETTED", buf);

    formatDuration(Squachy::currentClearStreakMs(), buf, sizeof(buf));
    drawStat(t, w, top + 3 * rowH, rowH, "CURRENT CLEAR STREAK", buf);

    formatDuration(Squachy::bestClearStreakMs(), buf, sizeof(buf));
    drawStat(t, w, top + 4 * rowH, rowH, "BEST CLEAR STREAK", buf);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)Squachy::bestSessionCount());
    drawStat(t, w, top + 5 * rowH, rowH, "BEST SESSION CATCH", buf);

    DetectionType ft = Squachy::firstDetectionType();
    drawStat(t, w, top + 6 * rowH, rowH, "FIRST EVER CATCH",
             ft == DetectionType::UNKNOWN ? "none yet" : Plain::shortName(ft));

    // Whichever type you have logged most, ever. The per-type lifetime
    // counters behind this persist independently of the live counts, which
    // decay as detections go stale -- so this answers "what do I actually
    // keep running into", which a session counter never could.
    {
        DetectionType best = DetectionType::UNKNOWN;
        uint32_t bestN = 0;
        for (uint8_t i = 1; i < (uint8_t)DetectionType::COUNT; i++) {
            const uint32_t n = eng.lifetimeTypeCount((DetectionType)i);
            if (n > bestN) { bestN = n; best = (DetectionType)i; }
        }
        if (bestN == 0) {
            drawStat(t, w, top + 7 * rowH, rowH, "MOST CAUGHT", "none yet");
        } else {
            snprintf(buf, sizeof(buf), "%s %lu", Plain::shortName(best),
                     (unsigned long)bestN);
            drawStat(t, w, top + 7 * rowH, rowH, "MOST CAUGHT", buf);
        }
    }

    drawStat(t, w, top + 8 * rowH, rowH, "FIRMWARE", FIRMWARE_VERSION);

    // Hint, pulsing gently so it doesn't just look like inert label text.
    // Between 65% and 100% of CYAN: the old 10-70% of VAPOR_BLUE rounded to
    // nearly nothing in the frame buffer, in every theme.
    if (Theme::compact()) return;
    float pulse = 0.825f + 0.175f * sinf((float)(now % 1600) / 1600.0f * 6.2831853f);
    uint16_t col = Theme::blend(Theme::BG, Theme::CYAN, (uint16_t)(pulse * 255.0f));
    Theme::bodyFontOn(t);
    t.setTextColor(col, Theme::BG);
#if defined(SQW_SMALL)
    const char* hint = "press any button to go back";
#else
    const char* hint = "tap anywhere to go back";
#endif
    int hw = t.textWidth(hint);
    t.setCursor((w - hw) / 2, top + 9 * rowH + (Theme::large() ? 4 : 8));
    t.print(hint);
    Theme::bodyFontOff(t);
}
