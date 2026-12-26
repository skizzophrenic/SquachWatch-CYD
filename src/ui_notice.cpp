// SquachWatch-CYD — the strips and the panel that say what alerts are doing
#include "ui_notice.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace Notice {
namespace {
Kind          s_kind = Kind::NONE;
DetectionType s_icon = DetectionType::UNKNOWN;
char          s_head[32], s_line[72], s_btn[12];
uint16_t      s_col = 0;
uint32_t      s_at = 0, s_ms = 0;
int           s_px = 0, s_py = 0, s_pw = 0, s_ph = 0;      // the panel, as last drawn
int           s_bx = 0, s_by = 0, s_bw = 0, s_bh = 0;      // and its button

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

void pausedRow(TFT_eSPI& t, int x, int y, int w, const char* until) {
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextWrap(false);
    t.fillRect(x, y, w, 12, Theme::AMBER);
    t.setTextColor(Theme::BLACK);
    const char* a = "ALERTS PAUSED";
    t.setCursor(x + 5, y + 2);
    t.print(a);
    if (until && t.textWidth(a) + t.textWidth(until) + 20 <= w) {
        t.setCursor(x + w - 5 - t.textWidth(until), y + 2);
        t.print(until);
    }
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
    s_px = m; s_py = y; s_pw = w; s_ph = h;
    s_bw = 0;
    if (bw) {
        s_bw = under ? w - 2 * pad : bw;
        s_bh = bh;
        s_bx = under ? m + pad : m + w - pad - bw;
        s_by = under ? y + h - pad - bh : y + (h - bh) / 2;
        Theme::drawButton(t, s_bx, s_by, s_bw, s_bh, btn, true);
    }
}

void show(Kind k, DetectionType icon, const char* head, const char* line, const char* btn, uint16_t col, uint32_t ms) {
    s_kind = k;
    s_icon = icon;
    s_col = col;
    s_at = millis();
    s_ms = ms;
    snprintf(s_head, sizeof s_head, "%s", head);
    snprintf(s_line, sizeof s_line, "%s", line);
    snprintf(s_btn, sizeof s_btn, "%s", btn);
}
void clear() { s_kind = Kind::NONE; }
Kind up(uint32_t now) {
    if (s_kind != Kind::NONE && s_ms && now - s_at >= s_ms) s_kind = Kind::NONE;
    return s_kind;
}
void draw(TFT_eSPI& t, uint32_t now, int bottom) {
    if (up(now) == Kind::NONE) return;
    // The border blinks for its first two seconds.
    const bool lit = now - s_at > 2000 || ((now / 250) & 1);
    panel(t, bottom, s_icon, s_head, s_line, lit ? s_col : Theme::W95_SHADOW, s_btn);
}
int hit(int x, int y, uint32_t now) {
    if (up(now) == Kind::NONE) return 0;
    if (s_bw && x >= s_bx - 4 && x < s_bx + s_bw + 4 && y >= s_by - 4 && y < s_by + s_bh + 4) return 2;
    return x >= s_px && x < s_px + s_pw && y >= s_py && y < s_py + s_ph ? 1 : 0;
}
bool centre(int& x, int& y) {
    if (s_kind == Kind::NONE || !s_bw) return false;
    x = s_bx + s_bw / 2; y = s_by + s_bh / 2;
    return true;
}

}  // namespace Notice
