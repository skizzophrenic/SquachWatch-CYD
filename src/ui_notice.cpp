// DSQWatch — the strips and the panel that say what alerts are doing
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_notice.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace Notice {
namespace {
void print(TFT_eSPI& t, const char* s, int x, int y, int w, uint16_t c) {
    char b[72];
    snprintf(b, sizeof b, "%s", s);
    for (size_t n = strlen(b); n > 1 && t.textWidth(b) > w; ) b[--n] = 0;
    t.setTextColor(c);
    t.setCursor(x, y);
    t.print(b);
}
}  // namespace

int stripH() { return Theme::compact() ? 14 : Theme::large() ? 42 : 28; }

int strip(TFT_eSPI& t, int bottom, const char* head, const char* line, uint16_t col, int frac) {
    const int h = stripH(), m = Theme::compact() ? 2 : 4, w = t.width() - 2 * m, y = bottom - h;
    t.fillRect(m, y, w, h, Theme::BG);
    t.drawRect(m, y, w, h, col);
    t.setTextWrap(false);
    Theme::bodyFontOn(t);
    const int fh = t.fontHeight();
    if (Theme::compact()) print(t, head, m + 5, y + 3, w - 10, col);
    else {
        print(t, head, m + 6, y + 4, w - 12, col);
        print(t, line, m + 6, y + 4 + fh + 2, w - 12, Theme::WHITE);
    }
    Theme::bodyFontOff(t);
    if (frac >= 0) t.fillRect(m + 1, y + h - 3, (w - 2) * (frac > 256 ? 256 : frac) / 256, 2, col);
    return y;
}

int paused(TFT_eSPI& t, int bottom, uint32_t leftMs, uint32_t wholeMs) {
    char head[32], line[40];
    const unsigned s = (unsigned)((leftMs + 999) / 1000);
    if (Theme::compact()) snprintf(head, sizeof head, "ALERTS PAUSED, BACK IN %u S", s);
    else                  snprintf(head, sizeof head, t.width() < 200 ? "ALERTS PAUSED" : "ALERTS PAUSED FOR THE SWEEP");
    snprintf(line, sizeof line, "Back on in %u second%s.", s, s == 1 ? "" : "s");
    return strip(t, bottom, head, line, Theme::AMBER, wholeMs ? 256 - (int)(leftMs * 256 / wholeMs) : -1);
}

void panel(TFT_eSPI& t, int bottom, DetectionType icon, const char* head, const char* line, uint16_t col, const char* btn) {
    const bool small = Theme::compact() || t.width() < 200, big = Theme::large() && !small;
    const int m = small ? 2 : 6, w = t.width() - 2 * m, pad = small ? 4 : 7;
    const int ih = small ? 9 : big ? 18 : 13;                 // the icon's half-size
    t.setTextWrap(false);
    Theme::bodyFontOn(t);
    const int lh = t.fontHeight() + 2;
    const int bw = btn && btn[0] ? t.textWidth(btn) + (small ? 10 : 20) : 0, bh = small ? 16 : big ? 34 : 26;
    // Upright and narrow: the button goes under the words, not beside them.
    const bool under = bw && t.width() < 260;
    const int tx = m + pad + 2 * ih + pad, tw = m + w - pad - tx - (bw && !under ? bw + pad : 0);
    char rows[3][48];
    const uint8_t n = line && line[0] ? Theme::wrapText(t, line, tw, rows, small && !under ? 2 : 3) : 0;
    int h = pad * 2 + lh * (1 + n) - 2;
    if (h < 2 * ih + 2 * pad) h = 2 * ih + 2 * pad;
    if (under) h += bh + pad;
    const int y = bottom - h;
    t.fillRect(m, y, w, h, Theme::BG);
    t.drawRect(m, y, w, h, col);
    if (!small) t.drawRect(m + 1, y + 1, w - 2, h - 2, Theme::blend(col, Theme::BG, 150));
    Detection d{};
    d.type = icon;
    Theme::drawDetectionIcon(t, d, m + pad + ih, y + pad + ih, ih);
    Theme::bodyFontOn(t);
    print(t, head, tx, y + pad, tw, col);
    for (uint8_t i = 0; i < n; i++) print(t, rows[i], tx, y + pad + lh * (i + 1), tw + 2, Theme::WHITE);
    Theme::bodyFontOff(t);
    if (!bw) return;
    if (under) Theme::drawButton(t, m + pad, y + h - pad - bh, w - 2 * pad, bh, btn, true);
    else       Theme::drawButton(t, m + w - pad - bw, y + (h - bh) / 2, bw, bh, btn, true);
}

}  // namespace Notice
