// SquachWatch-CYD — Squachy's diary screen implementation
#include "plain_words.h"
#include "ui_diary.h"
#include "mesh_ui.h"
#include "settings.h"
#include "theme.h"
#include "squachy.h"
#include <Arduino.h>
#include <algorithm>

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

bool uiDiaryTodayHit(int x, int y, int w, int h) { return MeshUi::bar(w, h, 1, 3).has(x, y); }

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

void uiDiaryTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    const int w = t.width(), h = t.height(), top = MeshUi::headH();
    const bool tiny = Theme::compact(), port = h > w;
    const MeshUi::Rect back = MeshUi::bar(t, 0, 3);
    const int gap = tiny ? 2 : 4, y0 = top + (tiny ? 2 : 5), foot = back.y - (tiny ? 2 : 5);
    MeshUi::page(t, now, top);

    // Him to one side (under the numbers, held upright), and the numbers. A
    // square watch has only room for the numbers.
    const bool him = !tiny && !Settings::serious() && (port || w >= 300);
    const int side = him && !port ? w * 32 / 100 : 0;
    int rowH = (foot - y0 + gap) / 4 - gap;
    if (port) rowH = std::min(rowH, Theme::large() ? 62 : 40);
    const int gx = side + 4, tw = (w - 4 - gx - gap) / 2;
    // Drawn first: a cape or a glow goes behind the numbers, not over them.
    if (him) {
        const int sy = port ? y0 + 4 * (rowH + gap) : y0, room = foot - sy, sw = port ? w : side;
        MeshUi::textOn(t);
        const int bh = t.fontHeight() + 14;
        if (room > bh + 44) {
            MeshUi::stand(t, nullptr, sw / 2, foot, now, std::min((room - bh) / 66.0f, sw / 54.0f));
            MeshUi::textOn(t);
            MeshUi::bubble(t, sw / 2 - t.textWidth("Dear diary,") / 2 - 6, -(foot - (int)(std::min((room - bh) / 66.0f, sw / 54.0f) * 66) - bh + 4), sw, "Dear diary,", false, Theme::VAPOR_PINK, 1);
        } else if (room > 44) MeshUi::stand(t, nullptr, sw / 2, foot, now, room / 66.0f);
    }

    MeshUi::header(t, "DIARY", Squachy::nickname(), Theme::BI_PEN);
    uint8_t k = 0;
    auto stat = [&](const char* label, const char* value, uint16_t col, bool big = true) {
        MeshUi::tile(t, { (int16_t)(gx + k % 2 * (tw + gap)), (int16_t)(y0 + k / 2 * (rowH + gap)), (int16_t)tw, (int16_t)rowH }, value, label, col, big);
        k++;
    };
    char b[24];
    auto num = [&](uint32_t v) { snprintf(b, sizeof b, "%lu", (unsigned long)v); return (const char*)b; };
    auto span = [&](uint32_t ms) { formatDuration(ms, b, sizeof b); return (const char*)b; };
    stat("CATCHES EVER",  num(eng.lifetimeTotal()), Theme::VAPOR_YELLOW);
    stat("BEST SESSION",  num(Squachy::bestSessionCount()), Theme::VAPOR_YELLOW);
    // The per-type counters outlive the live counts, so this says what you
    // keep running into rather than what is around now.
    DetectionType best = DetectionType::UNKNOWN;
    uint32_t bestN = 0;
    for (uint8_t i = 1; i < (uint8_t)DetectionType::COUNT; i++) {
        const uint32_t n = eng.lifetimeTypeCount((DetectionType)i);
        if (n > bestN) { bestN = n; best = (DetectionType)i; }
    }
    if (bestN) snprintf(b, sizeof b, "MOST CAUGHT: %lu", (unsigned long)bestN);
    char most[24];
    snprintf(most, sizeof most, "%s", bestN ? b : "MOST CAUGHT");
    stat(most, bestN ? Plain::shortName(best) : "none yet", Theme::CYAN, false);
    const DetectionType ft = Squachy::firstDetectionType();
    stat("FIRST CATCH",   ft == DetectionType::UNKNOWN ? "none yet" : Plain::shortName(ft), Theme::CYAN, false);
    stat("ALL CLEAR FOR", span(Squachy::currentClearStreakMs()), Theme::GREEN);
    stat("LONGEST CLEAR", span(Squachy::bestClearStreakMs()), Theme::GREEN);
    stat("TIMES PETTED",  num(Squachy::petCount()), Theme::VAPOR_PINK);
    stat("BOOTS",         num(Squachy::bootCount()), Theme::VAPOR_PINK);

    MeshUi::button(t, back, "< BACK");
    MeshUi::button(t, MeshUi::bar(t, 1, 3), "TODAY");
    const MeshUi::Rect v = MeshUi::bar(t, 2, 3);
    MeshUi::textOn(t);
    MeshUi::words(t, v.x + v.w / 2, v.y + (v.h - t.fontHeight()) / 2, v.w, FIRMWARE_VERSION, Theme::W95_LIGHT, 1);
    t.setTextFont(1);
}
