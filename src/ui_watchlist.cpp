// SquachWatch-CYD — WATCH LIST. See include/ui_watchlist.h.
#include "ui_watchlist.h"
#include "plain_words.h"
#include "watch_list.h"
#include "regulars.h"
#include "theme.h"
#include "privacy.h"
#include "settings.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {

int  s_pick  = 0;       // a row: the watched ones first, then the regulars
int  s_first = 0;       // the top row on screen
bool s_when  = false;   // the three switches, for s_pick

int watched() { return WatchList::count(); }
int rowsAll() { return watched() + (Settings::serious() ? 0 : Regulars::count()); }

struct Rect { int x, y, w, h; };
// btnY is the top of the buttons, two rows of them on a panel under 200 wide.
struct Geom { int w, h, top, rowH, fit, btnY, btnH, btnW; Rect btn[4]; };
// The upright stick is as narrow as 240x135 is short: the same small layout.
bool tight(TFT_eSPI& t) { return Theme::compact() || t.width() < 200; }

Geom geom(TFT_eSPI& t) {
    Geom g;
    g.w = t.width(); g.h = t.height();
    const bool small = tight(t), big = Theme::large() && !small;
    g.top  = small ? 18 : big ? 26 : 22;
    g.rowH = small ? 32 : big ? 62 : 46;
    g.btnH = small ? 18 : Theme::dialogBtnH(28);
    const int gap = small ? 3 : 6;
    const int per = g.w < 200 ? 2 : 4, lines = 4 / per;
    g.btnW = (g.w - (per + 1) * gap) / per;
    g.btnY = g.h - lines * (g.btnH + gap) + gap - (small ? 2 : 4);
    for (int i = 0; i < 4; i++)
        g.btn[i] = { gap + (i % per) * (g.btnW + gap), g.btnY + (i / per) * (g.btnH + gap), g.btnW, g.btnH };
    g.fit  = (g.btnY - 3 - g.top) / g.rowH;
    if (g.fit < 1) g.fit = 1;
    return g;
}
void clamp(const Geom& g) {
    const int n = rowsAll();
    if (s_pick >= n) s_pick = n - 1;
    if (s_pick < 0) s_pick = 0;
    if (s_first > n - g.fit) s_first = n - g.fit;
    if (s_first < 0) s_first = 0;
}
bool in(const Rect& r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

// The count at the right of the heading: a button when there is more to see.
Rect pageRect(const Geom& g) { return { g.w - (Theme::compact() ? 52 : 74), 0, Theme::compact() ? 52 : 74, g.top }; }

Rect whenRect(const Geom& g, int i) {
    const int top = Theme::compact() || g.w < 200 ? 50 : g.h >= 200 ? 90 : 66;
    const int gap = 4;
    int h = (g.btnY - 6 - top) / 3 - gap;
    const int most = Theme::large() ? 44 : 32;
    if (h > most) h = most;
    const int x = g.w >= 300 ? g.w / 5 : 8;
    return { x, top + i * (h + gap), g.w - x - 8, h };
}

// Text cut to `w`, ".." where it was cut.
void fit(TFT_eSPI& t, int x, int y, const char* s, int w, uint16_t c) {
    char b[40];
    snprintf(b, sizeof b, "%s", s);
    size_t n = strlen(b);
    if (t.textWidth(b) > w) {
        while (n > 1 && t.textWidth(b) > w) {
            b[--n] = 0;
            if (n >= 2) b[n - 1] = b[n - 2] = '.';
        }
    }
    t.setTextColor(c);
    t.setCursor(x, y);
    t.print(b);
}

// HERE NOW / GONE 12 MIN / GONE 3 H / GONE 2 D
uint16_t seenText(uint8_t i, uint32_t now, char* out, size_t cap) {
    uint32_t n = 0;
    switch (WatchList::seen(i, now, n)) {
        case WatchList::Seen::HERE:      snprintf(out, cap, "HERE NOW"); return Theme::GREEN;
        case WatchList::Seen::GONE_SECS:
            if (n < 3600) snprintf(out, cap, "GONE %lu MIN", (unsigned long)(n < 60 ? 1 : n / 60));
            else          snprintf(out, cap, "GONE %lu H", (unsigned long)(n / 3600));
            return Theme::AMBER;
        case WatchList::Seen::GONE_DAYS: snprintf(out, cap, "GONE %lu D", (unsigned long)n); return Theme::AMBER;
        default:                         snprintf(out, cap, "NOT HEARD YET"); return Theme::AMBER;
    }
}

// Fourteen squares, today on the right: lit on the days it was about.
void days(TFT_eSPI& t, int x, int y, int d, uint16_t bits, uint16_t c) {
    for (int i = 0; i < 14; i++)
        t.fillRect(x + i * (d + 2), y, d, d, (bits >> (13 - i)) & 1 ? c : Theme::blend(Theme::BG, Theme::WHITE, 50));
}

void row(TFT_eSPI& t, const Geom& g, int r, int y, uint32_t now) {
    const bool small = tight(t), big = Theme::large() && !small;
    const bool mine = r < watched();
    const uint8_t i = (uint8_t)(mine ? r : r - watched());
    const int h = g.rowH - 3;
    char nm[24], stat[20];
    char pv[40];
    DetectionType ty = DetectionType::UNKNOWN;
    uint16_t bits = 0, col;
    if (mine) {
        snprintf(nm, sizeof nm, "%s", Privacy::name(WatchList::name(i), pv, sizeof pv));
        ty = WatchList::type(i);
        bits = WatchList::days(i);
        col = seenText(i, now, stat, sizeof stat);
    } else {
        const char* n = ""; uint8_t dn = 0;
        Regulars::at(i, n, dn, ty);
        snprintf(nm, sizeof nm, "%s", n);
        snprintf(stat, sizeof stat, "%u DAYS", (unsigned)dn);
        bits = Regulars::bitsAt(i);
        col = Theme::VAPOR_PINK;
    }
    const bool picked = r == s_pick;
    t.fillRect(4, y, g.w - 8, h, Theme::blend(Theme::BG, col, picked ? 40 : 14));
    t.drawRect(4, y, g.w - 8, h, picked ? col : Theme::PURPLE);
    if (picked) t.drawRect(5, y + 1, g.w - 10, h - 2, col);
    const int is = small ? 8 : big ? 17 : 13;
    const int ix = 8 + is + (small ? 0 : 4);
    Theme::drawTypeIcon(t, ty, ix, y + h / 2, is);
    const int x = ix + is + (small ? 5 : 9), rx = g.w - 10;
    // The name, then the type and how it stands, then the two weeks.
    t.setTextFont(1);
    t.setTextSize(small ? 1 : big ? 3 : 2);
    const int ny = y + (small ? 4 : big ? 6 : 5);
    fit(t, x, ny, nm, rx - x, Theme::WHITE);
    const int ly = ny + t.fontHeight() + (small || big ? 2 : 4);
    t.setTextSize(1);
    const char* tn = mine && WatchList::moved(i) ? "New address, same tag" : ty == DetectionType::UNKNOWN ? "Any device" : Plain::name(ty);
    Theme::bodyFontOn(t);
    const int sw = t.textWidth(stat);
    const int d = small ? 3 : big ? 6 : 4;
    if (!small) {
        fit(t, x, ly, tn, rx - x - sw - 8, Theme::blend(Theme::BG, Theme::WHITE, 170));
        t.setTextColor(col); t.setCursor(rx - sw, ly); t.print(stat);
        days(t, x, y + h - d - (big ? 3 : 4), d, bits, col);
    } else {
        // 240x135 and its upright twin: no room for the type's name as well as the rest.
        t.setTextColor(col); t.setCursor(x, ly); t.print(stat);
        const int dx = rx - 14 * (d + 2);
        if (dx > x + sw + 4) days(t, dx, ly + 2, d, bits, col);
    }
    Theme::bodyFontOff(t);
}

void para(TFT_eSPI& t, int x, int y, int w, const char* s, uint16_t c) {
    char line[72] = "";
    t.setTextColor(c);
    while (*s) {
        const char* e = s;
        while (*e && *e != ' ') e++;
        char trial[72];
        snprintf(trial, sizeof trial, "%s%s%.*s", line, line[0] ? " " : "", (int)(e - s), s);
        if (line[0] && t.textWidth(trial) > w) {
            t.setCursor(x, y); t.print(line); y += t.fontHeight() + 3;
            snprintf(line, sizeof line, "%.*s", (int)(e - s), s);
        } else snprintf(line, sizeof line, "%s", trial);
        s = *e ? e + 1 : e;
    }
    if (line[0]) { t.setCursor(x, y); t.print(line); }
}

void whenPage(TFT_eSPI& t, const Geom& g) {
    const uint8_t i = (uint8_t)s_pick;
    char pv[40];
    const bool small = tight(t);
    const int is = small ? 8 : 16;
    Theme::drawTypeIcon(t, WatchList::type(i), 10 + is, g.top + (small ? 12 : 24), is);
    t.setTextSize(small ? 1 : 2);
    const int x = 20 + 2 * is;
    fit(t, x, g.top + (small ? 4 : 10), Privacy::name(WatchList::name(i), pv, sizeof pv), g.w - x - 6, Theme::WHITE);
    t.setTextSize(1);
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::CYAN);
    t.setCursor(x, g.top + (small ? 16 : 32));
    t.print("Tell me when it");
    static const char* const L[3] = { "COMES BACK", "LEAVES", "MOVES CLOSER" };
    for (int k = 0; k < 3; k++) {
        const Rect r = whenRect(g, k);
        const bool on = (WatchList::when(i) >> k) & 1;
        const uint16_t c = on ? Theme::GREEN : Theme::blend(Theme::BG, Theme::WHITE, 110);
        t.fillRect(r.x, r.y, r.w, r.h, Theme::blend(Theme::BG, c, 30));
        t.drawRect(r.x, r.y, r.w, r.h, c);
        const int ty = r.y + (r.h - t.fontHeight()) / 2;
        t.setTextColor(Theme::WHITE); t.setCursor(r.x + 8, ty); t.print(L[k]);
        const char* v = on ? "ON" : "OFF";
        t.setTextColor(c); t.setCursor(r.x + r.w - 8 - t.textWidth(v), ty); t.print(v);
    }
    Theme::bodyFontOff(t);
}

}  // namespace

void uiWatchListInit(TFT_eSPI& t) {
    s_when = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}
bool uiWatchListInWhen()    { return s_when; }
void uiWatchListCloseWhen() { s_when = false; }
int  uiWatchListPicked()    { return s_pick < watched() ? s_pick : -1; }
void uiWatchListScroll(int d) { s_first += d; }   // clamped where the geometry is
void uiWatchListTap(int r) {
    if (r == s_pick && r < watched()) s_when = true;
    s_pick = r;
}
static int s_lastFit = 3;
void uiWatchListPage() {
    s_first = s_first + s_lastFit >= rowsAll() ? 0 : s_first + s_lastFit;
    s_pick = s_first;
}

void uiWatchListTick(TFT_eSPI& t, uint32_t now) {
    const Geom g = geom(t);
    s_lastFit = g.fit;
    clamp(g);
    if (s_when && uiWatchListPicked() < 0) s_when = false;
    t.fillRect(0, 0, g.w, g.h, Theme::BG);
    t.setTextFont(1); t.setTextSize(1); t.setTextWrap(false);
    const int n = rowsAll();
    char cnt[16];
    if (n > g.fit) snprintf(cnt, sizeof cnt, "%d-%d OF %d >", s_first + 1, s_first + g.fit < n ? s_first + g.fit : n, n);
    else           snprintf(cnt, sizeof cnt, "%d OF %d", watched(), (int)WatchList::MAX);
    const char* head = n > watched() ? "WATCHING AND REGULARS" : "WATCH LIST";
    if (8 + t.textWidth(head) + 8 + t.textWidth(cnt) > g.w - 6) head = "WATCHING";
    t.setTextColor(Theme::VAPOR_PINK); t.setCursor(8, (g.top - 8) / 2); t.print(head);
    t.setTextColor(n > g.fit ? Theme::CYAN : Theme::VAPOR_PURPLE);
    t.setCursor(g.w - 6 - t.textWidth(cnt), (g.top - 8) / 2); t.print(cnt);
    if (s_when) {
        whenPage(t, g);
        Theme::drawButton(t, (g.w - g.btnW) / 2, g.btnY, g.btnW, g.btnH, "DONE", false);
        return;
    }
    if (!n) {
        Theme::bodyFontOn(t);
        para(t, 10, g.top + 12, g.w - 20,
#if defined(SQW_SMALL)
             "Nobody yet. Pick WATCH on an alert, or on a device in the LOG or a SCAN.", Theme::WHITE);
#else
             "Nobody yet. Tap WATCH on an alert, or on a device in the LOG or a SCAN, "
             "and you hear when it comes back, leaves or moves closer. Room for eight.", Theme::WHITE);
#endif
        Theme::bodyFontOff(t);
    }
    for (int r = s_first; r < n && r < s_first + g.fit; r++) row(t, g, r, g.top + (r - s_first) * g.rowH, now);
    static const char* const B[4] = { "BACK", "HUNT", "NAME", "REMOVE" };
    const bool can = uiWatchListPicked() >= 0;
    // Under a regular, or an empty list, there is only the way back.
    for (int i = 0; i < (can ? 4 : 1); i++) Theme::drawButton(t, g.btn[i].x, g.btn[i].y, g.btn[i].w, g.btn[i].h, B[i], false);
    // What a second tap does, where there is room under the last row.
    const int used = g.top + (n < g.fit ? n : g.fit) * g.rowH;
    Theme::bodyFontOn(t);
    if (can && g.btnY - used >= t.fontHeight() + 6) {
#if defined(SQW_SMALL)
        const char* m = "Pick it again for its alerts";
#else
        const char* m = "Tap it again to choose its alerts";
#endif
        if (t.textWidth(m) > g.w - 8) m = "Again: its alerts";
        t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 150));
        t.setCursor((g.w - t.textWidth(m)) / 2, used + 3);
        t.print(m);
    }
    Theme::bodyFontOff(t);
}

WatchListHit uiWatchListHit(TFT_eSPI& t, int x, int y, int* out) {
    const Geom g = geom(t);
    clamp(g);
    const int slop = Theme::compact() ? 1 : 3;
    if (s_when) {
        for (int k = 0; k < 3; k++)
            if (in(whenRect(g, k), x, y)) { if (out) *out = 1 << k; return WatchListHit::WHEN; }
        return y >= g.btnY - slop && x >= (g.w - g.btnW) / 2 - slop && x < (g.w + g.btnW) / 2 + slop ? WatchListHit::DONE : WatchListHit::NONE;
    }
    const int n = rowsAll();
    if (n > g.fit && in(pageRect(g), x, y)) return WatchListHit::PAGE;
    if (y >= g.btnY - slop) {
        for (int i = 0; i < 4; i++)
            if (in({ g.btn[i].x - slop, g.btn[i].y - slop, g.btnW + 2 * slop, g.btnH + 2 * slop }, x, y)) {
                if (i && uiWatchListPicked() < 0) return WatchListHit::NONE;
                return (WatchListHit)((int)WatchListHit::BACK + i);
            }
        return WatchListHit::NONE;
    }
    if (y >= g.top) {
        const int r = s_first + (y - g.top) / g.rowH;
        if (r < n && r < s_first + g.fit) { if (out) *out = r; return WatchListHit::ROW; }
    }
    return WatchListHit::NONE;
}
