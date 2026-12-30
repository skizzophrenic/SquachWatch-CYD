// SquachWatch-CYD -- DAILY RECAP. See include/daily_recap.h.
#include "daily_recap.h"
#include "trail.h"
#include "theme.h"
#include "privacy.h"
#include "clock.h"
#include <Arduino.h>
#include <Preferences.h>
#include <stdio.h>

namespace DailyRecap {
static Preferences s_p;
static bool     s_open  = false;
static uint8_t  s_hour  = 0;      // off until picked
static uint32_t s_day   = 0;      // the local day the last recap was shown
static const uint8_t HOURS[] = { 0, 18, 19, 20, 21, 22 };

void begin() {
    s_open = s_p.begin("recap", false);
    if (!s_open) return;
    s_hour = s_p.getUChar("hour", 0);
    s_day  = s_p.getUInt("day", 0);
    bool ok = false;
    for (uint8_t h : HOURS) if (h == s_hour) ok = true;
    if (!ok) s_hour = 0;
}
uint8_t hour() { return s_hour; }
void cycleHour() {
    uint8_t i = 0;
    while (i < sizeof HOURS && HOURS[i] != s_hour) i++;
    s_hour = HOURS[(i + 1) % sizeof HOURS];
    if (s_open) s_p.putUChar("hour", s_hour);
}
const char* label() {
    static char b[8];
    if (!s_hour) return "OFF";
    const uint8_t h = s_hour > 12 ? s_hour - 12 : s_hour;
    snprintf(b, sizeof b, "%u %s", (unsigned)h, s_hour >= 12 ? "PM" : "AM");
    return b;
}
bool due() {
    if (!s_hour || !Clock::isSet()) return false;
    if (Clock::hour() != s_hour) return false;
    const uint32_t day = Clock::localDay();
    if (day == s_day) return false;
    s_day = day;
    if (s_open) s_p.putUInt("day", day);
    return true;
}
}  // namespace DailyRecap

// ---- shared bits ----------------------------------------------------------------
static void page(TFT_eSPI& t, const char* title, const char* strip) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, strip);
    t.setTextWrap(false);
}
// The bottom bar: one button here.
static void bar(TFT_eSPI& t, const char* a) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    Theme::drawButton(t, g.x[0], g.y, g.w[0], g.h, a, false);
}
static int barHit(TFT_eSPI& t, int x, int y) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    if (y < g.y) return -1;
    for (int k = 0; k < 3; k++) if (x >= g.x[k] && x < g.x[k] + g.w[k]) return k;
    return -1;
}
static int barTop(TFT_eSPI& t) { return Theme::computeButtonBar(t.width(), t.height()).y; }

// ---- RECAP ---------------------------------------------------------------------------
struct RecapLine { DetectionType type; uint16_t n; };
static RecapLine s_rc[16];
static uint8_t  s_rcN = 0;
static uint8_t  s_follow = 0;
static char     s_longName[24] = "";
static uint16_t s_longMin = 0;
static const int RC_TOP = 50;
static int rcRowH(TFT_eSPI& t) { t.setTextSize(2); const int h = t.fontHeight() + 12; t.setTextSize(1); return h; }

void uiRecapInit(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now) {
    s_rcN = 0; s_follow = 0; s_longMin = 0; s_longName[0] = 0;
    uint16_t by[(int)DetectionType::COUNT] = {0};
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        if (!d || d->restored) continue;
        if (now - d->lastSeen > 86400000u) continue;
        if ((uint8_t)d->type < (uint8_t)DetectionType::COUNT) by[(uint8_t)d->type]++;
        if (Trail::following(*d)) s_follow++;
        const uint16_t sp = Trail::spanMin(*d);
        if (sp > s_longMin) {
            s_longMin = sp;
            char pv[40];
            snprintf(s_longName, sizeof s_longName, "%s", Privacy::name(d->name[0] ? d->name : detectionTypeName(d->type), pv, sizeof pv));
        }
    }
    for (uint8_t k = 1; k < (uint8_t)DetectionType::COUNT && s_rcN < 16; k++)
        if (by[k]) s_rc[s_rcN++] = { (DetectionType)k, by[k] };
    // most first
    for (uint8_t a = 1; a < s_rcN; a++) {
        RecapLine x = s_rc[a]; int b = a;
        while (b > 0 && s_rc[b - 1].n < x.n) { s_rc[b] = s_rc[b - 1]; b--; }
        s_rc[b] = x;
    }
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}
void uiRecapTick(TFT_eSPI& t, uint32_t now) {
    (void)now;
    page(t, ">> DAILY RECAP <<", "RECAP");
    const int w = t.width();
    t.setTextSize(1);
    t.setTextColor(Theme::VAPOR_PURPLE, Theme::BG);
    t.setCursor(8, 28); t.print("THE LAST 24 HOURS. TAP A KIND FOR ITS LOG.");
    t.setTextColor(s_follow ? Theme::RED : Theme::GREEN, Theme::BG);
    t.setCursor(8, 39);
    if (s_follow) t.printf("FOLLOWING YOU: %u", (unsigned)s_follow); else t.print("NOTHING FOLLOWED YOU");
    if (s_longMin) { t.setTextColor(Theme::AMBER, Theme::BG); t.printf("   LONGEST WITH YOU: %s, %u MIN", s_longName, (unsigned)s_longMin); }
    const int rh = rcRowH(t), bottom = barTop(t) - 2;
    const int perCol = (bottom - RC_TOP) / rh;
    const int cols = s_rcN > perCol ? 2 : 1;
    const int cw = (w - 8) / cols;
    if (!s_rcN) {
        t.setTextColor(Theme::WHITE, Theme::BG); t.setTextSize(2);
        t.setCursor(8, RC_TOP + 8); t.print("A QUIET DAY");
        t.setTextSize(1);
    }
    for (uint8_t i = 0; i < s_rcN && i < perCol * cols; i++) {
        const int col = i / perCol, row = i % perCol;
        const int x = 4 + col * cw, y = RC_TOP + row * rh;
        t.drawRect(x + 2, y, cw - 6, rh - 3, Theme::PURPLE);
        t.setTextSize(2);
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(x + 7, y + 4); t.print(detectionTypeName(s_rc[i].type));
        char n[8]; snprintf(n, sizeof n, "%u", (unsigned)s_rc[i].n);
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor(x + cw - 10 - t.textWidth(n), y + 4); t.print(n);
        t.setTextSize(1);
    }
    bar(t, "BACK");
}
RecapHit uiRecapHit(TFT_eSPI& t, int x, int y, DetectionType& kind) {
    if (barHit(t, x, y) == 0) return RecapHit::BACK;
    if (y < RC_TOP || y >= barTop(t)) return RecapHit::NONE;
    const int rh = rcRowH(t), perCol = (barTop(t) - 2 - RC_TOP) / rh;
    const int cols = s_rcN > perCol ? 2 : 1, cw = (t.width() - 8) / cols;
    const int col = (x - 4) / cw, row = (y - RC_TOP) / rh;
    if (row >= perCol || col >= cols) return RecapHit::NONE;
    const int i = col * perCol + row;
    if (i >= s_rcN) return RecapHit::NONE;
    kind = s_rc[i].type;
    return RecapHit::KIND;
}

