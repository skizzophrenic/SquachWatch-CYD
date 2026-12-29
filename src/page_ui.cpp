// DSQWatch — the pages' shared parts: title strip, keys, cards. See page_ui.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "page_ui.h"
#include "settings.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace PageUi {
uint16_t face(uint8_t much) { return Theme::blend(Theme::BG, Theme::PURPLE, much); }
int headH() { return Theme::large() ? 38 : 28; }
int header(TFT_eSPI& t, const char* title, const char* sub, uint8_t pic, int to) {
    const int w = t.width(), h = headH();
    int x = 8;
    t.fillRect(0, 0, w, h - 2, face(100));
    for (int i = 0; i < 8; i++)                       // pink into cyan
        t.fillRect(i * w / 8, h - 2, w / 8 + 1, 2, Theme::blend(Theme::VAPOR_PINK, Theme::CYAN, i * 36));
    if (pic != Theme::BI_NONE && h > 20) { Theme::picture(t, pic, x - 1, (h - 15) / 2, 1, Theme::VAPOR_PINK); x += 20; }
    t.setTextWrap(false);
    t.setTextFont(1);
    t.setTextSize(h < 20 ? 1 : 2);
    t.setTextColor(Theme::WHITE);
    t.setCursor(x, (h - t.fontHeight()) / 2);
    t.print(title);
    x += t.textWidth(title) + 8;
    if (sub) {
        textOn(t, h);
        if (x + t.textWidth(sub) > (to ? to : w) - 4) { t.setTextFont(1); }
        if (x + t.textWidth(sub) <= (to ? to : w) - 4) {
            t.setTextColor(Theme::CYAN);
            t.setCursor(x, (h - t.fontHeight()) / 2 + (h > 20 ? 1 : 0));
            t.print(sub);
        }
    }
    t.setTextFont(1); t.setTextSize(1);
    return h;
}
void page(TFT_eSPI& t, int y0) {
    const int w = t.width(), h = t.height(), d = h - y0;
    t.fillRect(0, y0, w, d, Theme::BG);
}

// Is a step's face on, at most `room` rows of it.
static bool step(TFT_eSPI& t, uint8_t lvl, int room) {
    const bool two = lvl == 1 && room >= 17 && Theme::fontDelta(Settings::FontKind::TEXT) >= 0;
    t.setTextFont(two ? 2 : 1);
    t.setTextSize(lvl > 1 ? lvl : 1);
    return lvl != 1 || two;
}
void textOn(TFT_eSPI& t, int room) { if (!step(t, 1, room)) step(t, 0, room); }
// How many rows it takes at that step, or 0 if it will not go.
static uint8_t lay(TFT_eSPI& t, const char* s, int in, int h, uint8_t lvl, char (*rows)[48]) {
    if (!step(t, lvl, h)) return 0;
    const int lh = t.fontHeight();
    if (lh > h) return 0;
    if (t.textWidth(s) <= in) { snprintf(rows[0], 48, "%s", s); return 1; }
    if (!strchr(s, ' ') || 2 * lh + 2 > h) return 0;
    const uint8_t n = Theme::wrapText(t, s, in, rows, 2);
    size_t got = 0;
    for (uint8_t i = 0; i < n; i++) { if (t.textWidth(rows[i]) > in) return 0; got += strlen(rows[i]) + 1; }
    return got > strlen(s) ? n : 0;
}
uint8_t fit(TFT_eSPI& t, const char* s, int w, int h, uint8_t size) {
    char rows[2][48];
    while (size && !lay(t, s, w - 4, h, size, rows)) size--;
    return size;
}
void key(TFT_eSPI& t, int x, int y, int w, int h, const char* s, bool lit, uint16_t col, uint8_t size, int inset) {
    const uint16_t fill = lit ? (col ? col : Theme::CYAN) : face();
    t.fillRoundRect(x, y, w, h, h < 16 ? 3 : 6, fill);
    if (!s || !*s) return;
    const int in = w - 4 - inset;
    char rows[2][48];
    uint8_t n = 0;
    for (;; size--) { n = lay(t, s, in, h, size, rows); if (n || !size) break; }     // the biggest letters that fit
    const int lh = t.fontHeight();
    if (!n) {                                          // nothing fits: a word to a row, squeezed
        const char* sp = strchr(s, ' ');
        n = sp && 2 * lh + 2 <= h ? 2 : 1;
        if (n == 2) { snprintf(rows[0], sizeof rows[0], "%.*s", (int)(sp - s), s); snprintf(rows[1], sizeof rows[1], "%s", sp + 1); }
        else snprintf(rows[0], sizeof rows[0], "%s", s);
    }
    t.setTextColor(lit ? Theme::labelOn(fill) : col ? col : Theme::WHITE);
    for (uint8_t i = 0; i < n; i++) {
        const char* r = rows[i];
        const int tw = t.textWidth(r), ry = y + (h - n * lh + (size > 1 ? size : 1)) / 2 + i * lh;
        int rx = x + inset + (w - inset - tw) / 2;
        if (tw <= in) { t.setCursor(rx, ry); t.print(r); continue; }
        rx = x + inset + 3 + std::max(0, (in - 5 * (int)strlen(r)) / 2);   // letters touching
        for (const char* k = r; *k; k++, rx += 5) { const char one[2] = { *k, 0 }; t.setCursor(rx, ry); t.print(one); }
    }
    t.setTextFont(1); t.setTextSize(1);
}
int bubble(TFT_eSPI& t, int x, int yb, int maxW, const char* text, bool mine, uint16_t fill, uint8_t rows) {
    char r[7][48];
    const int fh = t.fontHeight(), lh = fh < 12 ? fh + 1 : fh;
    int in = maxW - 12;
    if (in > 47 * t.textWidth("M")) in = 47 * t.textWidth("M");
    const uint8_t n = Theme::wrapText(t, text, in, r, rows);
    int bw = 0;
    for (uint8_t k = 0; k < n; k++) if (t.textWidth(r[k]) > bw) bw = t.textWidth(r[k]);
    bw += 12;
    const int bh = n * lh + 5, bx = mine ? x - bw : x;
    if (yb < 0) yb = bh - yb;
    const int top = yb - bh;
    t.fillRoundRect(bx, top, bw, bh, 6, fill);
    if (mine) t.fillTriangle(bx + bw - 12, yb - 1, bx + bw - 5, yb - 1, bx + bw + 2, yb + 3, fill);
    else      t.fillTriangle(bx + 12, yb - 1, bx + 5, yb - 1, bx - 2, yb + 3, fill);
    t.setTextColor(Theme::labelOn(fill));
    for (uint8_t k = 0; k < n; k++) { t.setCursor(bx + 6, top + 3 + k * lh); t.print(r[k]); }
    return top;
}

void empty(TFT_eSPI& t, const List& l, const char* says, const char* shorter) {
    const int w = t.width(), foot = bar(t, 0, 1).y - 6, room = foot - l.top;
    const char* s = room >= 110 ? says : shorter;
    textOn(t);
    bubble(t, 6, -(l.top + 2), w - 12, s, false, face(110), 7);
    t.setTextFont(1);
}

Rect bar(TFT_eSPI& t, uint8_t i, uint8_t n) { return bar(t.width(), t.height(), i, n); }
Rect bar(int sw, int sh, uint8_t i, uint8_t n) {
    const int bh = Theme::large() ? 44 : 34, y = sh - bh - 5;
    const int w = sw - 8, gap = 6, a = 4 + i * (w + gap) / n, e = 4 + (i + 1) * (w + gap) / n - gap;
    return { (int16_t)a, (int16_t)y, (int16_t)(e - a), (int16_t)bh };
}
void button(TFT_eSPI& t, const Rect& r, const char* label, bool lit) {
    Theme::drawButton(t, r.x, r.y, r.w, r.h, label, lit);
}

List list(TFT_eSPI& t, int n, int& scroll, bool tall) {
    const bool small = Theme::compact(), big = Theme::large();
    List l;
    l.gap = small ? 2 : 4;
    l.top = (int16_t)(headH() + (small ? 2 : 5));
    const int room = bar(t, 0, 1).y - (small ? 2 : 5) - l.top + l.gap;
    const int least = tall ? (small ? 22 : big ? 48 : 36) : small ? 16 : big ? 38 : 29;
    l.fit = room / (least + l.gap);
    if (l.fit < 1) l.fit = 1;
    l.rowH = (int16_t)(room / l.fit - l.gap);
    l.n = n;
    l.w = (int16_t)(t.width() - 8 - (n > l.fit ? 8 : 0));
    if (scroll > n - l.fit) scroll = n - l.fit;
    if (scroll < 0) scroll = 0;
    l.first = scroll;
    return l;
}
Rect rowOf(const List& l, int i) {
    return { 4, (int16_t)(l.top + (i - l.first) * (l.rowH + l.gap)), l.w, l.rowH };
}
int rowAt(const List& l, int x, int y) {
    if (y < l.top || x < 0 || x > l.w + 8) return -1;
    const int k = (y - l.top) / (l.rowH + l.gap);
    return k < l.fit && l.first + k < l.n ? l.first + k : -1;
}
void more(const List& l, int& scroll) { scroll = l.first + l.fit >= l.n ? 0 : l.first + l.fit; }
void scrollbar(TFT_eSPI& t, const List& l) {
    if (l.n > l.fit) Theme::drawScrollbar(t, t.width() - 5, l.top, l.fit * (l.rowH + l.gap) - l.gap, l.n, l.fit, l.first);
}
// As much of a line as there is room for.
static void cut(TFT_eSPI& t, int x, int y, const char* s, int w, uint16_t col) {
    char b[64];
    snprintf(b, sizeof b, "%s", s);
    for (size_t n = strlen(b); n && t.textWidth(b) > w; ) b[--n] = 0;
    t.setTextColor(col); t.setCursor(x, y); t.print(b);
}
void card(TFT_eSPI& t, const Rect& r, const char* title, const char* sub, uint16_t subCol,
          uint8_t pic, uint16_t picCol, bool lit, int keep, int lead) {
    const uint16_t fill = lit ? Theme::CYAN : face();
    const bool two = sub && *sub;
    t.fillRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, fill);
    int x = r.x + (lead ? lead : r.h < 26 ? 5 : 9);
    if (pic != Theme::BI_NONE && r.h >= 26) {
        const int k = r.h >= 44 ? 2 : 1;
        Theme::picture(t, pic, x, r.y + (r.h - 14 * k) / 2, k, lit ? Theme::BLACK : picCol);
        x += 14 * k + 9;
    }
    const int w = r.x + r.w - 6 - keep - x;
    t.setTextWrap(false);
    textOn(t, two ? r.h / 2 : r.h);
    const int lh = t.fontHeight(), gap = two && lh < 12 ? 2 : 0;
    int y = r.y + (r.h - lh * (two ? 2 : 1) - gap) / 2 + (lh < 12 ? 1 : 0);
    cut(t, x, y, title, w, lit ? Theme::labelOn(fill) : Theme::WHITE);
    if (two) {
        if (t.textWidth(sub) > w) t.setTextFont(1);        // smaller before shorter
        cut(t, x, y + lh + gap + (lh - t.fontHeight()) / 2, sub, w, lit ? Theme::labelOn(fill) : subCol);
    }
    t.setTextFont(1); t.setTextSize(1);
}
void device(TFT_eSPI& t, const Rect& r, const char* name, uint16_t col, bool on, bool lit) {
    const uint16_t fill = lit ? Theme::blend(face(), col, 110) : face(on ? 72 : 36);
    t.fillRoundRect(r.x, r.y, r.w, r.h, 5, fill);
    t.drawRoundRect(r.x, r.y, r.w, r.h, 5, on ? col : face());
    t.setTextWrap(false);
    textOn(t, r.h >= 58 ? 99 : 12);
    if (t.textWidth(name) > r.w - 4) t.setTextFont(1);
    const int fh = t.fontHeight(), both = 2 * fh + 4;
    const int y = r.y + (r.h - (r.h >= both + 4 ? both : fh)) / 2 + 1;
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(name), r.w - 4)) / 2, y, name, r.w - 4, on ? Theme::WHITE : Theme::W95_LIGHT);
    if (r.h >= both + 4) {
        const char* s = on ? "ON" : "OFF";
        cut(t, r.x + (r.w - t.textWidth(s)) / 2, y + fh + 4, s, r.w - 4, on ? col : Theme::W95_LIGHT);
    }
    t.setTextFont(1); t.setTextSize(1);
}
int tag(TFT_eSPI& t, int right, int cy, const char* s, uint16_t col) {
    if (!s || !*s) return 0;
    textOn(t, Theme::large() ? 99 : 12);
    const int fh = t.fontHeight(), h = fh + (fh < 12 ? 6 : 4), w = t.textWidth(s) + 10;
    t.fillRoundRect(right - w, cy - h / 2, w, h, 4, col);
    t.setTextColor(Theme::labelOn(col));
    t.setCursor(right - w + 5, cy - h / 2 + (h - fh) / 2 + (fh < 12 ? 1 : 0));
    t.print(s);
    t.setTextFont(1); t.setTextSize(1);
    return w;
}
void tile(TFT_eSPI& t, const Rect& r, const char* value, const char* label, uint16_t col, bool big) {
    t.fillRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, face());
    char rows[2][48];
    t.setTextWrap(false);
    t.setTextFont(1); t.setTextSize(1);
    if (Theme::large()) textOn(t);
    if (t.textWidth(label) > r.w - 4) t.setTextFont(1);
    const int sh = t.fontHeight(), top = r.y + r.h - sh - (r.h < 26 ? 2 : 4);
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(label), r.w - 4)) / 2, top, label, r.w - 4, Theme::W95_LIGHT);
    uint8_t size = !big ? 1 : Theme::large() ? 3 : 2;
    const int room = top - r.y - 1;
    while (size && lay(t, value, r.w - 6, room, size, rows) != 1) size--;
    if (!size) step(t, 0, room);
    const int y = r.y + 1 + (room - t.fontHeight() + (size > 1 ? size : 0)) / 2;
    cut(t, r.x + (r.w - std::min<int>(t.textWidth(value), r.w - 6)) / 2, y, value, r.w - 6, col);
    t.setTextFont(1); t.setTextSize(1);
}

}  // namespace PageUi
