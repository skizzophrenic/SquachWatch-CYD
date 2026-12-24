// SquachWatch-CYD — WHILE YOU WERE BUSY, and the proof that it is listening
#include "ui_busy.h"
#include "cold_ram.h"
#include "ignore_list.h"
#include "must_hear.h"
#include "plain_words.h"
#include "settings.h"
#include "squachy.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint8_t ROWS = 5;
COLD_RAM Detection s_row[ROWS];
COLD_CLEAR(s_row);
uint8_t   s_n = 0, s_total = 0;

struct Rect { int x, y, w, h; };
Rect button(int i, int w, int h) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(w, h);
    const int gap = 8, bw = (w - 3 * gap) / 2;
    return { gap + i * (bw + gap), g.y, bw, g.h };
}
void ago(char* out, size_t n, uint32_t ms) {
    const uint32_t s = ms / 1000;
    if (s < 60)        snprintf(out, n, "%lu s ago", (unsigned long)s);
    else if (s < 3600) snprintf(out, n, "%lu min ago", (unsigned long)(s / 60));
    else               snprintf(out, n, "%lu h ago", (unsigned long)(s / 3600));
}
}  // namespace

uint8_t uiBusyCollect(const DetectionEngine& eng, uint32_t since, uint32_t now) {
    s_n = s_total = 0;
    for (uint8_t i = 0; i < eng.logCount(); i++) {          // newest first
        const Detection* d = eng.logAt(i);
        if (!d || d->restored || (int32_t)(d->firstSeen - since) < 0 || (int32_t)(now - d->firstSeen) < 0) continue;
        if (d->conf < Settings::minConfidence() || IgnoreList::silenced(d->mac)) continue;
        s_total++;
        uint8_t at = s_n;
        while (at > 0 && MustHear::rank(s_row[at - 1]) < MustHear::rank(*d)) at--;
        if (at >= ROWS) continue;
        for (uint8_t k = s_n < ROWS ? s_n : ROWS - 1; k > at; k--) s_row[k] = s_row[k - 1];
        s_row[at] = *d;
        if (s_n < ROWS) s_n++;
    }
    return s_total;
}

void uiBusyTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height();
    const bool small = Theme::compact() || w < 200, big = Theme::large() && !small;
    const Rect b0 = button(0, w, h);
    t.fillRect(0, 0, w, h, Theme::BG);
    // Him on the left where the panel is wide enough to have a left.
    int x = small ? 2 : 6;
    if (w >= 300 && !small && !Settings::serious()) {
        const int cw = w * 26 / 100;
        Squachy::drawWaving(t, cw / 2 + 2, b0.y - 10, now, (float)cw / 78.0f, nullptr, false, 0, false);
        x = cw + 6;
    }
    const int pw = w - x - (small ? 2 : 6), py = small ? 2 : 6, ph = b0.y - 5 - py;
    t.drawRect(x, py, pw, ph, Theme::CYAN);
    t.setTextWrap(false);
    Theme::bodyFontOn(t);
    const int fh = t.fontHeight();
    t.setTextColor(Theme::CYAN);
    t.setCursor(x + 7, py + (small ? 4 : 7));
    t.print(small ? "WHILE YOU WERE BUSY" : "WHILE YOU WERE BUSY");
    const int top = py + fh + (small ? 7 : 13), ih = small ? 8 : big ? 17 : 13;
    int rowH = 2 * fh + (small ? 5 : 12), fit = (ph - (top - py) - 3) / rowH;
    const bool more = s_total > (fit < s_n ? fit : s_n);
    if (more && fit * rowH + fh > ph - (top - py) - 3) fit--;
    for (int i = 0; i < s_n && i < fit; i++) {
        const Detection& d = s_row[i];
        const int y = top + i * rowH, cy = y + rowH / 2;
        Theme::drawDetectionIcon(t, d, x + 6 + ih * 3 / 2, cy, ih);   // some reach half as wide again
        Theme::bodyFontOn(t);
        const int tx = x + 3 * ih + 12, tw = x + pw - 4 - tx;
        const char* nm = Plain::name(d);
        if (t.textWidth(nm) > tw) nm = Plain::shortName(d);
        t.setTextColor(MustHear::rank(d) == 2 ? Theme::RED : Theme::colorFor(d.type));
        t.setCursor(tx, cy - fh - 1);
        t.print(nm);
        char a[20], s[36];
        ago(a, sizeof a, now - d.firstSeen);
        snprintf(s, sizeof s, "%s%s", a, now - d.lastSeen < 30000 ? ", still here" : "");
        if (t.textWidth(s) > tw) snprintf(s, sizeof s, "%s", a);
        t.setTextColor(Theme::WHITE);
        t.setCursor(tx, cy + 1);
        t.print(s);
    }
    if (more) {
        char s[24];
        snprintf(s, sizeof s, "+%u in the LOG", (unsigned)(s_total - (fit < s_n ? fit : s_n)));
        t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 150));
        t.setCursor(x + pw - 6 - t.textWidth(s), py + ph - fh - 3);
        t.print(s);
    }
    Theme::bodyFontOff(t);
    Theme::drawButton(t, b0.x, b0.y, b0.w, b0.h, "GOT IT", true);
    const Rect b1 = button(1, w, h);
    Theme::drawButton(t, b1.x, b1.y, b1.w, b1.h, "LOG", false);
}

int uiBusyHit(int x, int y, int w, int h) {
    for (int i = 0; i < 2; i++) {
        const Rect b = button(i, w, h);
        if (x >= b.x - 3 && x < b.x + b.w + 3 && y >= b.y - 3) return i + 1;
    }
    return 0;
}

void uiBusySeen(DetectionEngine& eng) {
    for (uint8_t i = 0; i < s_n; i++)
        for (uint8_t k = 0; k < eng.logCount(); k++) {
            const Detection* d = eng.logAt(k);
            if (d && d->owed && !d->active && d->type == s_row[i].type && !memcmp(d->mac, s_row[i].mac, 6))
                eng.owedSet(d->mac, d->type, MustHear::PAID);
        }
}

void uiListenRow(TFT_eSPI& t, uint32_t now, uint32_t wifiAt, uint32_t bleAt, int bottom) {
    auto when = [&](char* out, size_t n, const char* what, uint32_t at) {
        const uint32_t s = (now - at) / 1000;
        if (!at)          snprintf(out, n, "%s NOTHING YET", what);
        else if ((int32_t)(now - at) < 1500) snprintf(out, n, "%s NOW", what);
        else if (s < 600) snprintf(out, n, "%s %luS AGO", what, (unsigned long)s);
        else              snprintf(out, n, "%s %luM AGO", what, (unsigned long)(s / 60));
    };
    char a[26], b[26];
    when(a, sizeof a, "WIFI", wifiAt);
    when(b, sizeof b, t.width() < 300 ? "BT" : "BLUETOOTH", bleAt);
    const bool two = t.width() < 260;                       // upright: the times under the word
    const int x = 6, w = t.width() - 12, h = two ? 28 : 18, y = bottom - h;
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextWrap(false);
    t.fillRect(x, y, w, h, Theme::BG);
    t.drawRect(x, y, w, h, Theme::GREEN);
    t.fillCircle(x + 9, y + 8, (now / 600) & 1 ? 4 : 2, Theme::GREEN);
    t.setTextColor(Theme::GREEN);
    t.setCursor(x + 18, y + 5);
    t.print("LISTENING");
    t.setTextColor(Theme::WHITE);
    const int bw = t.textWidth(a) + 12 + t.textWidth(b);
    const int tx = two ? x + 6 : x + w - 6 - bw, ty = two ? y + 16 : y + 5;
    t.setCursor(tx, ty); t.print(a);
    t.setCursor(tx + t.textWidth(a) + 12, ty); t.print(b);
}
