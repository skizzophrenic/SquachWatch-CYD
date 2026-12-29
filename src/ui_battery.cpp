// SquachWatch-CYD — the BATTERY page. See include/ui_battery.h.
#include "ui_battery.h"
#if SQW_BATTERY
#include "settings.h"
#include "theme.h"
#include "ui_clear.h"
#include "mesh_ui.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {
BattLog::Log s_log;
BattLog::Use s_use = { 40, 38, 22, 0 };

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
void runWords(char* out, size_t n, uint32_t min, bool tight) {
    if (min >= 60) snprintf(out, n, tight ? "%luh %02lum" : "%lu h %02lu min", (unsigned long)(min / 60), (unsigned long)(min % 60));
    else           snprintf(out, n, "%lu min", (unsigned long)min);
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
    const int w = t.width(), m = 4;
    const bool big = Theme::large(), slim = w < 200;
    const int in = slim ? 9 : 12;
    const uint16_t dim = Theme::W95_LIGHT, track = MeshUi::face(150);
    const uint16_t col = !s_log.any ? dim : s_log.now <= 15 && !s_log.cable ? Theme::RED : s_log.now <= 35 && !s_log.cable ? Theme::AMBER : Theme::GREEN;
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, "BATTERY", s_log.any && s_log.cable ? "ON THE CABLE" : nullptr, Theme::BI_BATTERY);
    t.setTextWrap(false);
    char b[48], words[40];
    Theme::bodyFontOn(t);
    const int fh = t.fontHeight();
    leftWords(words, sizeof words, now);

    // The cell, seven bars of it, the percent beside it and the guess under that.
    const int top = MeshUi::headH() + 5, cy = top + 7, ch = big ? 52 : 38, cw = big ? 104 : slim ? 48 : 74, tx = in + cw + (big ? 18 : slim ? 9 : 14);
    const bool under = t.textWidth(words) > w - tx - 8;         // upright: a line of its own
    const int ah = ch + 14 + (under ? fh + 6 : 0);
    t.fillRoundRect(m, top, w - 2 * m, ah, 6, MeshUi::face());
    t.drawRoundRect(in, cy, cw, ch, 3, Theme::WHITE);
    t.fillRect(in + cw, cy + ch / 3, big ? 6 : 4, ch / 3, Theme::WHITE);
    const int bw = (cw - 6) / 7;
    for (int k = 0; k < 7; k++)
        t.fillRect(in + 4 + k * bw, cy + 4, bw - 2, ch - 8, s_log.any && k * 100 < s_log.now * 7 ? col : track);
    t.setTextColor(col);
    t.setCursor(under ? in : tx, under ? cy + ch + 6 : cy + ch - fh);
    t.print(words);
    t.setTextFont(1);
    t.setTextSize(big ? 4 : 3);
    t.setTextColor(Theme::WHITE);
    snprintf(b, sizeof b, s_log.any ? "%u%%" : "--", (unsigned)s_log.now);
    t.setCursor(tx, cy);
    t.print(b);
    t.setTextSize(1);

    // The last run and this one at the foot; where it all goes in between.
    const int rh = big ? 46 : 32, ry = MeshUi::bar(t, 0, 1).y - 5 - rh, rw = (w - 2 * m - 4) / 2;
    uint16_t bn[2], mn[2];
    if (Settings::runHistory(bn, mn, 2) > 1) runWords(b, sizeof b, mn[1], slim); else snprintf(b, sizeof b, "--");
    MeshUi::tile(t, { (int16_t)m, (int16_t)ry, (int16_t)rw, (int16_t)rh }, b, "LAST RUN", Theme::WHITE, false);
    runWords(b, sizeof b, now / 60000UL, slim);
    MeshUi::tile(t, { (int16_t)(m + rw + 4), (int16_t)ry, (int16_t)rw, (int16_t)rh }, b, slim ? "THIS RUN" : "THIS RUN SO FAR", Theme::GREEN, false);

    const int py = top + ah + 4, ph = ry - 4 - py;
    t.fillRoundRect(m, py, w - 2 * m, ph, 6, MeshUi::face());
    Theme::bodyFontOn(t);
    const struct { const char* n; uint8_t v; uint16_t c; } U[4] = {
        { "SCREEN", s_use.screen, Theme::AMBER }, { w < 300 ? "RADIOS" : "WIFI + BLUETOOTH", s_use.radio, Theme::CYAN },
        { Settings::serious() ? "DRAWING" : slim ? "SQUACHY" : "SQUACHY MOVING", s_use.draw, Theme::VAPOR_PINK }, { "SOUND", s_use.sound, Theme::VAPOR_PURPLE } };
    int lw = 0;
    for (const auto& u : U) if (t.textWidth(u.n) > lw) lw = t.textWidth(u.n);
    const int bx = in + lw + (slim ? 5 : 10), full = w - bx - (slim ? 26 : 34) - in;
    int y = py + 6, step = (ph - 10 - fh) / 4;
    if (step > fh + 8) step = fh + 8;
    for (const auto& u : U) {
        if (step < fh) break;
        if (!u.v) continue;
        t.setTextColor(Theme::WHITE);
        t.setCursor(in, y); t.print(u.n);
        t.fillRect(bx, y + 1, full, fh - 3, track);
        t.fillRect(bx, y + 1, full * u.v / 100, fh - 3, u.c);
        snprintf(b, sizeof b, "%u%%", (unsigned)u.v);
        t.setCursor(bx + full + 6, y); t.print(b);
        y += step;
    }
    t.setTextColor(dim);
    t.setCursor(in, y);
    if (step >= fh) t.print(slim ? "Only a guess" : w < 300 ? "A guess, not a reading" : "Where it goes. A guess, not a reading.");
    y += fh + 7;
    const int gh = py + ph - 7 - y;
    if (gh >= 34 && s_log.n > 1) {                             // since the cable came out
        const int gw = w - 2 * in;
        t.drawRect(in, y, gw, gh, track);
        for (int x = 1; x < gw - 1; x++) {
            const int i = (x - 1) * (s_log.n - 1) / (gw - 3), v = s_log.pct[i] * (gh - 4) / 100;
            t.drawFastVLine(in + x, y + gh - 2 - v, v, Theme::blend(MeshUi::face(), col, 90));
            t.drawFastVLine(in + x, y + gh - 3 - v, 2, col);
        }
    }
    Theme::bodyFontOff(t);
    MeshUi::button(t, MeshUi::bar(t, 0, 2), "< BACK");
    MeshUi::button(t, MeshUi::bar(t, 1, 2), "SAVE MORE");
}

int uiBatteryHit(int x, int y, int w, int h) {
    for (uint8_t i = 0; i < 2; i++) if (MeshUi::bar(w, h, i, 2).has(x, y)) return i + 1;
    return 0;
}
#endif
