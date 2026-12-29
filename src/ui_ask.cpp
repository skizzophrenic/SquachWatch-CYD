// DSQWatch -- the question panel. See include/ui_ask.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_ask.h"
#include "theme.h"
#include <TFT_eSPI.h>
#include <string.h>

namespace Ask {
namespace {
struct Rect { int16_t x, y, w, h; bool in(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; } };
Rect s_box, s_yes, s_no;

// One body, a line at a time: counts the rows it takes, or draws them.
int body(TFT_eSPI& t, const char* s, int x, int y, int w, int lh, bool draw) {
    const int col = t.textWidth("WON'T") + 7;
    int rows = 0;
    char line[160];
    while (*s) {
        const char* e = strchr(s, '\n');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        const bool will = *s == '+', wont = *s == '-';
        const char* from = s + (will || wont ? 1 : 0);
        size_t k = n - (will || wont ? 1 : 0);
        if (k >= sizeof line) k = sizeof line - 1;
        memcpy(line, from, k); line[k] = 0;
        const int in = will || wont ? col : 0;
        if (draw && in) {
            t.setTextColor(will ? Theme::RED : Theme::GREEN, Theme::BG);
            t.setCursor(x, y + rows * lh); t.print(will ? "WILL" : "WON'T");
        }
        if (draw) t.setTextColor(Theme::WHITE, Theme::BG);
        rows += words(t, line, x + in, y + rows * lh, w - in, lh, 12, draw);
        s += n + (e ? 1 : 0);
    }
    return rows;
}
}  // namespace

int words(TFT_eSPI& t, const char* s, int x, int y, int maxW, int lineH, int maxLines, bool draw) {
    char row[84];
    int rows = 0;
    while (*s && rows < maxLines) {
        while (*s == ' ') s++;
        // As many whole words as fit; a word wider than the row goes over it.
        size_t good = 0;
        for (size_t i = 0; ; i++) {
            if (s[i] == ' ' || !s[i]) {
                if (i >= sizeof row) break;
                memcpy(row, s, i); row[i] = 0;
                if (good && t.textWidth(row) > maxW) break;
                good = i;
                if (!s[i]) break;
            }
        }
        if (!good) break;
        if (draw) {
            memcpy(row, s, good); row[good] = 0;
            t.setCursor(x, y + rows * lineH); t.print(row);
        }
        rows++;
        s += good;
    }
    return rows;
}

void button(bool yes, int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    const Rect& r = yes ? s_yes : s_no;
    x = r.x; y = r.y; w = r.w; h = r.h;
}

void draw(TFT_eSPI& t, const Q& q) {
    const int w = t.width(), h = t.height();
    const bool big = Theme::large(), slim = w < 200, low = h < 200;
    int pw = w - (slim ? 6 : 16);
    if (pw > (big ? 440 : 304)) pw = big ? 440 : 304;
    const int m = slim ? 6 : 10, btnH = slim ? 22 : Theme::dialogBtnH(low ? 20 : 26);
    const uint16_t edge = q.red ? Theme::RED : Theme::CYAN;

    t.setTextWrap(false);
    t.setTextFont(1);
    int ts = big ? 3 : 2;
    while (ts > 1 && (int)strlen(q.title) * 6 * ts > pw - 2 * m) ts--;
    const int th = 8 * ts;
    Theme::bodyFontOn(t);
    const int btns = slim ? 2 * btnH + 4 : btnH;
    int lh = t.fontHeight() + (low || slim ? 2 : 5);
    int rows = body(t, q.body, 0, 0, pw - 2 * m, lh, false);
    const int fixed = m + th + 7 + 5 + btns + (low ? 5 : m);
    while (fixed + rows * lh > h - 4 && lh > t.fontHeight()) lh--;
    int ph = fixed + rows * lh;
    if (ph > h) ph = h;
    s_box = { (int16_t)((w - pw) / 2), (int16_t)((h - ph) / 2), (int16_t)pw, (int16_t)ph };
    const int x = s_box.x + m;
    int y = s_box.y + m;
    t.fillRoundRect(s_box.x, s_box.y, pw, ph, 8, Theme::BG);
    t.drawRoundRect(s_box.x, s_box.y, pw, ph, 8, edge);
    t.drawRoundRect(s_box.x + 1, s_box.y + 1, pw - 2, ph - 2, 7, Theme::blend(Theme::BG, edge, 96));

    t.setTextFont(1); t.setTextSize(ts);
    t.setTextColor(edge, Theme::BG);
    t.setCursor(x, y); t.print(q.title);
    y += th + 7;
    Theme::bodyFontOn(t);
    body(t, q.body, x, y, pw - 2 * m, lh, true);
    Theme::bodyFontOff(t);

    const int by = s_box.y + ph - (low ? 5 : m) - btns;
    if (slim) {
        s_yes = { (int16_t)x, (int16_t)by, (int16_t)(pw - 2 * m), (int16_t)btnH };
        s_no  = { (int16_t)x, (int16_t)(by + btnH + 4), s_yes.w, (int16_t)btnH };
    } else {
        const int bw = (pw - 2 * m - 10) / 2;
        s_yes = { (int16_t)x, (int16_t)by, (int16_t)bw, (int16_t)btnH };
        s_no  = { (int16_t)(x + bw + 10), (int16_t)by, (int16_t)bw, (int16_t)btnH };
    }
    Theme::drawButton(t, s_yes.x, s_yes.y, s_yes.w, s_yes.h, q.yes, false);
    Theme::drawButton(t, s_no.x, s_no.y, s_no.w, s_no.h, q.no, true);
    t.setTextFont(1); t.setTextSize(1);
}

Tap hit(int x, int y, bool buttonsOnly) {
    if (s_yes.in(x, y)) return Tap::YES;
    if (s_no.in(x, y))  return Tap::NO;
    return buttonsOnly || s_box.in(x, y) ? Tap::NONE : Tap::NO;
}
}  // namespace Ask
