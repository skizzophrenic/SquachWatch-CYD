// SquachWatch-CYD — the BATTERY page. See include/ui_battery.h.
#include "ui_battery.h"
#if SQW_BATTERY
#include "settings.h"
#include "theme.h"
#include "ui_clear.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {
BattLog::Log s_log;
BattLog::Use s_use = { 40, 38, 22, 0 };

struct Rect { int x, y, w, h; };
Rect button(int i, int w, int h) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(w, h);
    const int gap = 8, bw = (w - 3 * gap) / 2;
    return { gap + i * (bw + gap), g.y, bw, g.h };
}
void leftWords(char* out, size_t n, uint32_t now) {
    const int32_t m = uiBatteryMinutes(now);
    if (!s_log.any)        snprintf(out, n, "No battery plugged in");
    else if (s_log.cable && s_log.now >= 100) snprintf(out, n, "On the cable, full");
    else if (s_log.cable && m < 0)  snprintf(out, n, "On the cable, charging");
    else if (s_log.cable && m < 90) snprintf(out, n, "Full in about %ld minutes", (long)((m + 5) / 10 * 10));
    else if (s_log.cable)  snprintf(out, n, "Full in about %ld hours", (long)((m + 30) / 60));
    else if (m < 0)        snprintf(out, n, "Working out how long");
    else if (m < 90)       snprintf(out, n, "About %ld minutes left", (long)((m + 5) / 10 * 10));
    else                   snprintf(out, n, "About %ld hours left", (long)((m + 30) / 60));
}
void runWords(char* out, size_t n, const char* what, uint32_t min, bool soFar) {
    if (min >= 60) snprintf(out, n, "%s  %lu h %02lu min%s", what, (unsigned long)(min / 60), (unsigned long)(min % 60), soFar ? " so far" : "");
    else           snprintf(out, n, "%s  %lu min%s", what, (unsigned long)min, soFar ? " so far" : "");
}
}  // namespace

#if !defined(ARDUINO)
int32_t uiBatteryPretend = -1;
#endif
int32_t uiBatteryMinutes(uint32_t now) {
#if !defined(ARDUINO)
    if (uiBatteryPretend >= 0) return uiBatteryPretend;
#endif
    return s_log.cable ? BattLog::minutesToFull(s_log, now) : BattLog::minutesLeft(s_log, now);
}
void uiBatterySetUse(const BattLog::Use& u) { s_use = u; }
void uiBatteryNote(uint32_t now) {
    static uint32_t at = 0;
    if (at && now - at < 5000) return;
    at = now ? now : 1;
    uint8_t pct = 0; bool chg = false;
    if (uiClearBatteryNow(pct, chg)) BattLog::note(s_log, now, pct, chg);
    else { s_log.any = false; s_log.n = 0; }
}

void uiBatteryTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    const bool big = Theme::large();
    const Rect b0 = button(0, w, h), b1 = button(1, w, h);
    const uint16_t dim = Theme::blend(Theme::BG, Theme::WHITE, 150), track = Theme::blend(Theme::BG, Theme::WHITE, 34);
    const uint16_t col = !s_log.any ? dim : s_log.now <= 15 && !s_log.cable ? Theme::RED : s_log.now <= 35 && !s_log.cable ? Theme::AMBER : Theme::GREEN;
    t.fillRect(0, 0, w, h, Theme::BG);
    t.setTextWrap(false);
    Theme::bodyFontOn(t);
    const int fh = t.fontHeight(), m = 10;
    t.setTextColor(Theme::CYAN);
    t.setCursor(m, 6);
    t.print("BATTERY");
    Theme::bodyFontOff(t);

    // The cell, seven bars of it, the percent beside it and the guess under that.
    const int cy = 6 + fh + 8, ch = big ? 52 : 38, cw = big ? 104 : 74;
    t.drawRect(m, cy, cw, ch, Theme::WHITE);
    t.fillRect(m + cw, cy + ch / 3, big ? 6 : 4, ch / 3, Theme::WHITE);
    const int bw = (cw - 6) / 7;
    for (int k = 0; k < 7; k++)
        t.fillRect(m + 4 + k * bw, cy + 4, bw - 2, ch - 8, s_log.any && k * 100 < s_log.now * 7 ? col : track);
    char b[48];
    const int tx = m + cw + (big ? 18 : 14);
    t.setTextFont(1);
    t.setTextSize(big ? 4 : 3);
    t.setTextColor(Theme::WHITE);
    snprintf(b, sizeof b, s_log.any ? "%u%%" : "--", (unsigned)s_log.now);
    t.setCursor(tx, cy);
    t.print(b);
    Theme::bodyFontOn(t);
    leftWords(b, sizeof b, now);
    t.setTextColor(col);
    const bool under = t.textWidth(b) > w - tx - 4;             // upright: a line of its own
    t.setCursor(under ? m : tx, under ? cy + ch + 6 : cy + ch - fh);
    t.print(b);

    // The runs go at the foot, the charge line above them where there is room.
    const int rh = 2 * fh + 14, ry = b0.y - 6 - rh;
    int y = cy + ch + (under ? fh + 14 : 12);
    const struct { const char* n; uint8_t v; uint16_t c; } U[4] = {
        { "SCREEN", s_use.screen, Theme::AMBER }, { w < 300 ? "RADIOS" : "WIFI + BLUETOOTH", s_use.radio, Theme::CYAN },
        { Settings::serious() ? "DRAWING" : "SQUACHY MOVING", s_use.draw, Theme::VAPOR_PINK }, { "SOUND", s_use.sound, Theme::VAPOR_PURPLE } };
    int lw = 0;
    for (const auto& u : U) if (t.textWidth(u.n) > lw) lw = t.textWidth(u.n);
    const int bx = m + lw + 10, full = w - bx - 34 - m;
    int step = (ry - 6 - fh - 4 - y) / 4;
    if (step > fh + 12) step = fh + 12;
    for (const auto& u : U) {
        if (step < fh) break;
        if (!u.v) continue;
        t.setTextColor(Theme::WHITE);
        t.setCursor(m, y); t.print(u.n);
        t.fillRect(bx, y + 1, full, fh - 3, track);
        t.fillRect(bx, y + 1, full * u.v / 100, fh - 3, u.c);
        snprintf(b, sizeof b, "%u%%", (unsigned)u.v);
        t.setCursor(bx + full + 6, y); t.print(b);
        y += step;
    }
    t.setTextColor(dim);
    t.setCursor(m, y);
    if (step >= fh) t.print(w < 300 ? "A guess, not a reading" : "Where it goes. A guess, not a reading.");
    y += fh + 10;
    const int gh = ry - 8 - y;
    if (gh >= 40 && s_log.n > 1) {                             // since the cable came out
        const int gw = w - 2 * m;
        t.drawRect(m, y, gw, gh, track);
        for (int x = 1; x < gw - 1; x++) {
            const int i = (x - 1) * (s_log.n - 1) / (gw - 3), v = s_log.pct[i] * (gh - 4) / 100;
            t.drawFastVLine(m + x, y + gh - 2 - v, v, Theme::blend(Theme::BG, col, 90));
            t.drawFastVLine(m + x, y + gh - 3 - v, 2, col);
        }
    }

    t.drawRect(m - 4, ry, w - 2 * (m - 4), rh, Theme::GREEN);
    uint16_t bn[2], mn[2];
    const uint8_t n = Settings::runHistory(bn, mn, 2);
    if (n > 1) runWords(b, sizeof b, "LAST RUN", mn[1], false); else snprintf(b, sizeof b, "LAST RUN  --");
    t.setTextColor(Theme::WHITE);
    t.setCursor(m + 2, ry + 5); t.print(b);
    runWords(b, sizeof b, "THIS RUN", now / 60000UL, true);
    t.setTextColor(Theme::GREEN);
    t.setCursor(m + 2, ry + fh + 9); t.print(b);
    Theme::bodyFontOff(t);
    Theme::drawButton(t, b0.x, b0.y, b0.w, b0.h, "BACK", false);
    Theme::drawButton(t, b1.x, b1.y, b1.w, b1.h, "SAVE MORE", true);
}

int uiBatteryHit(int x, int y, int w, int h) {
    for (int i = 0; i < 2; i++) {
        const Rect b = button(i, w, h);
        if (x >= b.x - 3 && x < b.x + b.w + 3 && y >= b.y - 3) return i + 1;
    }
    return 0;
}
#endif
