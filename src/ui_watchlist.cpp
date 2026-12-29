// SquachWatch-CYD — WATCH LIST. See include/ui_watchlist.h.
#include "ui_watchlist.h"
#include "mesh_ui.h"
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
using MeshUi::Rect;

int  s_pick  = 0;       // a row: the watched ones first, then the regulars
int  s_first = 0;       // the top row on screen
bool s_open  = false;   // s_pick has the page to itself

int watched() { return WatchList::count(); }
int rowsAll() { return watched() + (Settings::serious() ? 0 : Regulars::count()); }
// The upright stick is as narrow as 240x135 is short: the same small layout.
bool tight(TFT_eSPI& t) { return Theme::compact() || t.width() < 200; }

// One row's facts, whichever list it is from.
struct Who { char name[24], stat[20]; const char* kind; DetectionType type; uint16_t days, col; };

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

Who who(int r, uint32_t now) {
    Who a;
    a.type = DetectionType::UNKNOWN;
    a.kind = nullptr;
    char pv[40];
    if (r < watched()) {
        const uint8_t i = (uint8_t)r;
        snprintf(a.name, sizeof a.name, "%s", Privacy::name(WatchList::name(i), pv, sizeof pv));
        a.type = WatchList::type(i);
        a.days = WatchList::days(i);
        a.col  = seenText(i, now, a.stat, sizeof a.stat);
        if (WatchList::moved(i)) a.kind = "New address, same tag";
        else if (a.type == DetectionType::UNKNOWN) {      // nothing better to call it, and what was typed can be checked
            static char addr[18];                         // rows are drawn one at a time
            Privacy::mac(addr, sizeof addr, WatchList::mac(i));
            a.kind = addr;
        }
    } else {
        const uint8_t i = (uint8_t)(r - watched());
        const char* n = ""; uint8_t dn = 0;
        Regulars::at(i, n, dn, a.type);
        snprintf(a.name, sizeof a.name, "%s", n);
        snprintf(a.stat, sizeof a.stat, "%u DAYS", (unsigned)dn);
        a.days = Regulars::bitsAt(i);
        a.col  = Theme::VAPOR_PINK;
    }
    if (!a.kind) a.kind = a.type == DetectionType::UNKNOWN ? "Any device" : Plain::name(a.type);
    return a;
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

// Fourteen squares, today on the right: lit on the days it was about.
void days(TFT_eSPI& t, int x, int y, int d, int gap, uint16_t bits, uint16_t c) {
    for (int i = 0; i < 14; i++)
        t.fillRect(x + i * (d + gap), y, d, d, (bits >> (13 - i)) & 1 ? c : MeshUi::face(150));
}

void row(TFT_eSPI& t, const Rect& r, const Who& a) {
    const bool small = tight(t);
    const int is = small ? 7 : Theme::large() ? 16 : 12, lead = small ? 26 : is * 3 + 6;
    t.fillRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, MeshUi::face());
    Theme::drawTypeIcon(t, a.type, r.x + lead / 2, r.y + r.h / 2, is);
    const int x = r.x + lead + 2, right = r.x + r.w - 6;
    const int d = small ? 3 : Theme::large() ? 6 : 4, wide = 14 * (d + 2);
    t.setTextWrap(false);
    if (small) {
        t.setTextFont(1); t.setTextSize(1);
        const int y = r.y + (r.h - 18) / 2 + 1;
        fit(t, x, y, a.name, right - x, Theme::WHITE);
        t.setTextColor(a.col); t.setCursor(x, y + 10); t.print(a.stat);
        if (x + t.textWidth(a.stat) + 6 < right - wide) days(t, right - wide, y + 12, d, 2, a.days, a.col);
        return;
    }
    // How it stands over its two weeks, on the right; the name and what it is get the rest.
    const int tw = MeshUi::tag(t, right, r.y + r.h / 4 + 2, a.stat, a.col);
    days(t, right - wide + 2, r.y + r.h * 3 / 4 - d / 2, d, 2, a.days, a.col);
    MeshUi::textOn(t, r.h / 2);
    const int lh = t.fontHeight(), gap = lh < 12 ? 3 : 0, y = r.y + (r.h - 2 * lh - gap) / 2 + (lh < 12 ? 1 : 0);
    fit(t, x, y, a.name, right - tw - 8 - x, Theme::WHITE);
    const int room = right - wide - 6 - x;
    const char* k = a.kind;
    if (t.textWidth(k) > room) t.setTextFont(1);
    if (t.textWidth(k) > room && a.type != DetectionType::UNKNOWN && strcmp(k, "New address, same tag")) k = Plain::shortName(a.type);
    fit(t, x, y + lh + gap + (lh - t.fontHeight()) / 2, k, room, Theme::W95_LIGHT);
    t.setTextFont(1); t.setTextSize(1);
}

// ---- one of them ----
int factsH(TFT_eSPI& t) { return tight(t) ? 34 : Theme::large() ? 92 : 64; }
Rect whenRect(TFT_eSPI& t, int i) {
    const bool small = tight(t);
    const int w = t.width() - 8, gap = small ? 3 : 6;
    const int top = MeshUi::headH() + (small ? 2 : 5) + factsH(t) + (small ? 12 : Theme::large() ? 28 : 24);
    int h = MeshUi::bar(t, 0, 1).y - (small ? 3 : 6) - top;
    if (h > (Theme::large() ? 96 : 64)) h = Theme::large() ? 96 : 64;
    const int a = 4 + i * (w + gap) / 3, e = 4 + (i + 1) * (w + gap) / 3 - gap;
    return { (int16_t)a, (int16_t)top, (int16_t)(e - a), (int16_t)h };
}
struct Btn { const char* label; WatchListHit hit; };
const Btn ONE[] = { { "< BACK", WatchListHit::DONE }, { "HUNT", WatchListHit::HUNT }, { "NAME", WatchListHit::NAME }, { "REMOVE", WatchListHit::REMOVE } };
// Under the list: BACK, ADD while there is room for another, MORE when it does not all fit.
uint8_t listButtons(const MeshUi::List& l, WatchListHit k[3]) {
    uint8_t b = 0;
    k[b++] = WatchListHit::BACK;
    if (watched() < WatchList::MAX) k[b++] = WatchListHit::ADD;
    if (l.n > l.fit) k[b++] = WatchListHit::PAGE;
    return b;
}
uint8_t oneButtons() { return s_pick < watched() ? 4 : 1; }     // a regular is not ours to hunt or drop

void one(TFT_eSPI& t, uint32_t now) {
    const bool small = tight(t), big = Theme::large() && !small, mine = s_pick < watched();
    const Who a = who(s_pick, now);
    const int w = t.width();
    MeshUi::page(t, now, MeshUi::headH());
    const Rect c = { 4, (int16_t)(MeshUi::headH() + (small ? 2 : 5)), (int16_t)(w - 8), (int16_t)factsH(t) };
    if (!mine) {
        MeshUi::List l = MeshUi::list(t, 0, s_first, false);
        l.top = (int16_t)(c.y + c.h + 6);
        MeshUi::empty(t, now, l, "One of the regulars. It is around so often that he gave it a name. Tap WATCH on it in the LOG to hear when it comes and goes.",
                                 "He named this one: it is always around.");
    }
    MeshUi::header(t, a.name, a.kind, Theme::BI_HUNT);
    t.fillRoundRect(c.x, c.y, c.w, c.h, 6, MeshUi::face());
    const int is = small ? 10 : big ? 26 : 18, lead = is * 3 + (small ? 6 : 12);
    Theme::drawTypeIcon(t, a.type, c.x + lead / 2, c.y + c.h / 2, is);
    // How it stands, then the two weeks as wide as there is room for.
    const int x = c.x + lead + 2, room = c.x + c.w - 8 - x, gap = small ? 2 : 3;
    int d = room / 14 - gap;
    if (d > (big ? 18 : small ? 7 : 12)) d = big ? 18 : small ? 7 : 12;
    MeshUi::textOn(t);
    if (small) t.setTextFont(1);
    const int fh = t.fontHeight();
    int y = c.y + (c.h - fh - d - 8 - (small ? 4 : 12)) / 2;
    fit(t, x, y, a.stat, room, a.col);
    y += fh + (small ? 2 : 6);
    days(t, x, y, d, gap, a.days, a.col);
    t.setTextFont(1);
    y += d + (small ? 2 : 6);
    t.setTextColor(Theme::W95_LIGHT);
    if (w >= 200) { t.setCursor(x, y); t.print(w < 300 ? "14 DAYS" : "THE LAST TWO WEEKS"); }
    t.setCursor(x + 14 * (d + gap) - gap - t.textWidth("TODAY"), y); t.print("TODAY");
    if (mine) {
        const Rect r0 = whenRect(t, 0);
        MeshUi::textOn(t);
        if (small) t.setTextFont(1);
        t.setTextColor(Theme::CYAN);
        t.setCursor(8, r0.y - t.fontHeight() - (small ? 1 : 2));
        t.print("Tell me when it");
        const char* const L[3] = { w < 200 ? "BACK" : "COMES BACK", "LEAVES", w < 200 ? "CLOSER" : w < 300 ? "GETS CLOSE" : "MOVES CLOSER" };
        for (int k = 0; k < 3; k++) {
            const Rect r = whenRect(t, k);
            const bool on = (WatchList::when((uint8_t)s_pick) >> k) & 1;
            MeshUi::tile(t, r, on ? "ON" : "OFF", L[k], on ? Theme::GREEN : Theme::W95_SHADOW);
            if (on) t.drawRoundRect(r.x, r.y, r.w, r.h, r.h < 26 ? 3 : 6, Theme::GREEN);
        }
    }
    const uint8_t n = oneButtons();
    for (uint8_t i = 0; i < n; i++) MeshUi::button(t, MeshUi::bar(t, i, n), w < 200 && n > 1 && !i ? "<" : w < 200 && i == 3 ? "DEL" : ONE[i].label);
}
}  // namespace

void uiWatchListInit(TFT_eSPI& t) {
    s_open = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}
bool uiWatchListInWhen()      { return s_open; }
void uiWatchListCloseWhen()   { s_open = false; }
int  uiWatchListPicked()      { return s_open && s_pick < watched() ? s_pick : -1; }
void uiWatchListScroll(int d) { if (!s_open) s_first += d; }   // brought back in range where the list is laid out
void uiWatchListTap(int r)    { s_pick = r; s_open = true; }
void uiWatchListPage(TFT_eSPI& t) { MeshUi::more(MeshUi::list(t, rowsAll(), s_first, true), s_first); }

void uiWatchListTick(TFT_eSPI& t, uint32_t now) {
    const int n = rowsAll();
    if (s_pick >= n) s_open = false;
    if (s_open) { one(t, now); return; }
    const MeshUi::List l = MeshUi::list(t, n, s_first, true);
    MeshUi::page(t, now, MeshUi::headH());
    if (!n) MeshUi::empty(t, now, l,
#if defined(SQW_SMALL)
        "Nobody yet. Pick WATCH on an alert, or on a device in the LOG or a SCAN.",
#else
        "Nobody yet. Tap WATCH on an alert, or on a device in the LOG or a SCAN, and I'll say when it comes back, leaves or moves closer. ADD takes an address.",
#endif
        "Nobody yet. Tap WATCH on an alert, or on a device in the LOG.");
    char sub[32];
    const int more = n - watched();
    if (more && t.width() >= 300) snprintf(sub, sizeof sub, "%d OF %d, %d REGULAR%s", watched(), (int)WatchList::MAX, more, more == 1 ? "" : "S");
    else      snprintf(sub, sizeof sub, "%d OF %d", watched(), (int)WatchList::MAX);
    MeshUi::header(t, "WATCH LIST", sub, Theme::BI_HUNT);
    for (int i = l.first; i < n && i < l.first + l.fit; i++) row(t, MeshUi::rowOf(l, i), who(i, now));
    MeshUi::scrollbar(t, l);
    WatchListHit k[3];
    const uint8_t b = listButtons(l, k);
    for (uint8_t i = 0; i < b; i++)
        MeshUi::button(t, MeshUi::bar(t, i, b), k[i] == WatchListHit::BACK ? "< BACK" : k[i] == WatchListHit::ADD ? "ADD" : "MORE");
}

WatchListHit uiWatchListHit(TFT_eSPI& t, int x, int y, int* out) {
    if (s_open) {
        for (int k = 0; k < 3 && s_pick < watched(); k++)
            if (whenRect(t, k).has(x, y)) { if (out) *out = 1 << k; return WatchListHit::WHEN; }
        const uint8_t n = oneButtons();
        for (uint8_t i = 0; i < n; i++) if (MeshUi::bar(t, i, n).has(x, y)) return ONE[i].hit;
        return WatchListHit::NONE;
    }
    const MeshUi::List l = MeshUi::list(t, rowsAll(), s_first, true);
    const int r = MeshUi::rowAt(l, x, y);
    if (r >= 0) { if (out) *out = r; return WatchListHit::ROW; }
    WatchListHit k[3];
    const uint8_t b = listButtons(l, k);
    for (uint8_t i = 0; i < b; i++) if (MeshUi::bar(t, i, b).has(x, y)) return k[i];
    return WatchListHit::NONE;
}
