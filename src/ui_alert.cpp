// DSQWatch — ALERT screen (see ui_alert.h).
//
// What the card knows (buildCard) and what its buttons do. The drawing is
// in ui_serious.cpp; the layout below places the buttons, the queue chip and
// the snooze chips for it.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_alert.h"
#include "theme.h"
#include "signatures.h"
#include "detection.h"
#include "ignore_list.h"
#include "trail.h"
#include "places.h"
#include "regulars.h"
#include "clock.h"
#include "settings.h"
#include "serious.h"
#include "alert_skin.h"
#include "plain_words.h"
#include "detection_info.h"
#include <Arduino.h>

// ---- state ------------------------------------------------------------
static Detection s_last;
static bool s_touched = false;
static bool s_watching = false;
static bool s_first = false;
static const char* s_news = nullptr;   // a watched device: what happened, in place of the verdict
static char s_newsWho[WatchList::LABEL_MAX + 1] = "";
static bool s_spam = false;
static bool s_ignored = false;      // IGNORE was tapped: the UNDO panel is up
static uint8_t  s_queue = 0;
static bool     s_picking = false;
static char     s_chip[24] = "";
static int      s_chipX = 0, s_chipY = 0, s_chipW = 0;   // as last drawn; 0 wide = not up

void uiAlertSetWatching(bool on)      { s_watching = on; }
void uiAlertSetFirst(bool first)      { s_first = first; }
void uiAlertSetSpam(bool spam)        { s_spam = spam; }
void uiAlertSetWatchNews(const char* word, const char* name) { s_news = word; snprintf(s_newsWho, sizeof s_newsWho, "%s", name); }
void uiAlertSetQueue(uint8_t n)       { s_queue = n; }
void uiAlertSetChip(const char* s)    { snprintf(s_chip, sizeof s_chip, "%s", s); }
void uiAlertSetSnoozePicking(bool on) { s_picking = on; }
bool uiAlertSnoozePicking()           { return s_picking; }
bool uiAlertTouched()   { return s_touched; }
void uiAlertNoteTouch() { s_touched = true; }

void uiAlertInit(TFT_eSPI& t, const Detection& d) {
    s_last = d;
    s_first = s_spam = false;
    s_news = nullptr;
    s_ignored = false;
    s_queue = 0;
    s_chip[0] = 0; s_chipW = 0;
    s_picking = false;
    s_watching = false;
    s_touched = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// ---- layout -------------------------------------------------------------
// Design-space numbers (320x240) and the map onto the panel.
struct Lay {
    int  w, h;
    bool compact;   // 240x135: its own cut
    bool narrow;    // w < 300: trail at full width, chips on their own row
    bool tall;      // w < 200, the 135x240 boards: words instead of a trail, buttons in two rows
    float kx, ky;   // design -> panel
    int  ts;        // the 5x7 text size for the small print: 1, or 2 on the large panels
    int  tabsH;     // the header's height (panel px)
    int  btnY, btnH, btnGap, btnW;   // the five buttons (panel px)
};
static Lay layoutFor(int w, int h) {
    Lay L;
    L.w = w; L.h = h;
    L.compact = h < 200;
    L.tall    = w < 200;
    L.narrow  = !L.compact && w < 300;
    L.kx = L.compact ? 1.0f : (float)w / 320.0f;
    L.ky = L.compact ? 1.0f : (float)h / 240.0f;
    if (L.narrow) { L.ky = (float)h / 240.0f; L.kx = 1.0f; }
    const float k = L.kx < L.ky ? L.kx : L.ky;
    L.ts   = (!L.compact && (k >= 1.5f || L.w >= 480 || L.ky >= 1.8f)) ? 2 : 1;
    L.tabsH = L.compact ? 20 : (int)(30 * L.ky + 0.5f);
    if (L.tabsH < 30 && !L.compact) L.tabsH = 30;
    L.btnH  = L.compact ? 22 : (int)(36 * L.ky + 0.5f);
    L.btnGap = L.compact ? 2 : 3;
    L.btnY  = h - L.btnH - (L.compact ? 2 : 4);
    L.btnW  = (w - L.btnGap * 6) / 5;
    if (L.tall) { L.btnH = 22; L.btnGap = 2; L.btnY = h - 2 * (L.btnH + L.btnGap); }
    return L;
}
static inline int X(const Lay& L, int x) { return (int)(x * L.kx + 0.5f); }
static inline int Y(const Lay& L, int y) { return (int)(y * L.ky + 0.5f); }

static void btnRect(const Lay& L, int i, int& bx, int& by, int& bw, int& bh) {
    by = L.btnY; bh = L.btnH;
    if (L.tall) {   // three, then two
        const int n = i < 3 ? 3 : 2, k = i < 3 ? i : i - 3;
        bw = (L.w - L.btnGap * (n + 1)) / n;
        bx = L.btnGap + k * (bw + L.btnGap);
        if (i >= 3) by += L.btnH + L.btnGap;
        return;
    }
    bx = L.btnGap + i * (L.btnW + L.btnGap);
    bw = L.btnW;
}
static bool inRect(int x, int y, int bx, int by, int bw, int bh, int slop = 0) {
    return x >= bx - slop && x <= bx + bw + slop && y >= by - slop && y <= by + bh + slop;
}
static bool hitSlot(int x, int y, int w, int h, int i) {
    const Lay L = layoutFor(w, h);
    int bx, by, bw, bh; btnRect(L, i, bx, by, bw, bh);
    return inRect(x, y, bx, by, bw, bh, 2);
}

bool uiAlertHitHunt(int x, int y, int w, int h)     { return hitSlot(x, y, w, h, 0); }
bool uiAlertHitWatch(int x, int y, int w, int h)    { return hitSlot(x, y, w, h, 1); }
bool uiAlertHitSnooze(int x, int y, int w, int h)   { return hitSlot(x, y, w, h, 2); }
bool uiAlertHitIgnore(int x, int y, int w, int h)   { return hitSlot(x, y, w, h, 3); }
bool uiAlertHitMoreInfo(int x, int y, int w, int h) { return hitSlot(x, y, w, h, 4); }

// The SKIP +N chip (skips every waiting card): top right of the header (its own row when narrow).
static void queueRect(const Lay& L, int& bx, int& by, int& bw, int& bh) {
    if (L.tall) {   // in the verdict's own bar
        bw = 46; bh = 12; bx = L.w - bw - 2; by = 5;
        return;
    }
    bw = L.compact ? 44 : X(L, 52); bh = L.compact ? 12 : Y(L, 14);
    bx = L.w - bw - 3;
    by = L.narrow ? L.tabsH + 3 : (L.compact ? 4 : Y(L, 3));
}
static const int CHIP_H = 16;
// Right over the last button.
static void drawChip(TFT_eSPI& t) {
    s_chipW = 0;
    if (s_queue || !s_chip[0] || s_picking) return;
    int bx, by, bw, bh;
    btnRect(layoutFor(t.width(), t.height()), 4, bx, by, bw, bh);
    t.setTextFont(1);
    t.setTextSize(1);
    s_chipW = t.textWidth(s_chip) + 12;
    s_chipX = t.width() - s_chipW - 3;
    s_chipY = by - CHIP_H - 2;
    t.fillRect(s_chipX, s_chipY, s_chipW, CHIP_H, Theme::BLACK);
    t.drawRect(s_chipX, s_chipY, s_chipW, CHIP_H, Theme::AMBER);
    t.setTextColor(Theme::AMBER);
    t.setCursor(s_chipX + 6, s_chipY + 4);
    t.print(s_chip);
}
bool uiAlertHitQueue(int x, int y, int w, int h) {
    if (s_chipW && inRect(x, y, s_chipX, s_chipY, s_chipW, CHIP_H, 2)) return true;
    if (!s_queue) return false;
    const Lay L = layoutFor(w, h);
    int bx, by, bw, bh; queueRect(L, bx, by, bw, bh);
    return inRect(x, y, bx, by, bw, bh, 6);
}

// The snooze chips, over the facts block.
static void chipRect(const Lay& L, int i, int& bx, int& by, int& bw, int& bh) {
    const int gap = L.compact ? 2 : 4;
    if (L.tall) {   // two by two
        bw = (L.w - gap * 3) / 2; bh = 20;
        bx = gap + (i & 1) * (bw + gap);
        by = L.btnY - (2 - i / 2) * (bh + gap);
        return;
    }
    bw = (L.w - gap * 5) / 4;
    bh = L.compact ? 18 : Y(L, 30);
    bx = gap + i * (bw + gap);
    by = L.compact ? L.btnY - bh - 4 : Y(L, 134);
}
int uiAlertHitSnoozeChip(int x, int y, int w, int h) {
    if (!s_picking) return -1;
    const Lay L = layoutFor(w, h);
    for (int i = 0; i < 4; i++) {
        int bx, by, bw, bh; chipRect(L, i, bx, by, bw, bh);
        if (inRect(x, y, bx, by, bw, bh, 3)) return i;
    }
    return -1;
}

// IGNORE's answer: a panel over the card saying what happened, with a way
// back. It goes by itself; the timer is main.cpp's.
static void undoBox(int w, int h, int& x, int& y, int& bw, int& bh, int& z) {
    z = w >= 480 && h >= 300 ? 2 : 1;
    bw = 210 * z; if (bw > w - 8) bw = w - 8;
    bh = 74 * z; x = (w - bw) / 2; y = (h - bh) / 2;
}
static void undoRect(int w, int h, int i, int& bx, int& by, int& bw, int& bh) {
    int x, y, W, H, z; undoBox(w, h, x, y, W, H, z);
    bw = (W - 24 * z) / 2; bh = 24 * z;
    bx = x + 8 * z + i * (bw + 8 * z); by = y + H - bh - 7 * z;
}
void uiAlertSetIgnored(bool on) { s_ignored = on; }
bool uiAlertIgnoredUp()         { return s_ignored; }
bool uiAlertHitUndo(int x, int y, int w, int h) {
    int bx, by, bw, bh; undoRect(w, h, 0, bx, by, bw, bh);
    return s_ignored && inRect(x, y, bx, by, bw, bh, 4);
}
static void drawIgnored(TFT_eSPI& t) {
    if (!s_ignored) return;
    const int w = t.width(), h = t.height();
    int x, y, bw, bh, z; undoBox(w, h, x, y, bw, bh, z);
    t.fillRect(x - 2, y - 2, bw + 4, bh + 4, Theme::BLACK);
    t.fillRect(x, y, bw, bh, Theme::BG);
    t.drawRect(x, y, bw, bh, Theme::CYAN);
    t.setTextFont(1); t.setTextWrap(false);
    t.setTextSize(2 * z); t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(x + (bw - t.textWidth("IGNORED")) / 2, y + 7 * z); t.print("IGNORED");
    const char* s = "This one stays quiet now.";
    t.setTextSize(z);
    if (t.textWidth(s) > bw - 6) s = "It stays quiet now.";
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(x + (bw - t.textWidth(s)) / 2, y + 28 * z); t.print(s);
    for (int i = 0; i < 2; i++) {
        int rx, ry, rw, rh; undoRect(w, h, i, rx, ry, rw, rh);
        Theme::drawButton(t, rx, ry, rw, rh, i ? "OK" : "UNDO", i == 0, z);
    }
}


// ---- the verdict ---------------------------------------------------------
enum class Verdict : uint8_t { NEW, MET, FOLLOWING, SPAM };
static Verdict verdictOf(const Detection& d) {
    if (s_news) return Verdict::NEW;      // the words are s_news
    if (s_spam) return Verdict::SPAM;
    if (Trail::following(d)) return Verdict::FOLLOWING;
    if (Regulars::nameFor(d.mac)) return Verdict::MET;
    return Verdict::NEW;
}
static const char* verdictWord(Verdict v) {
    switch (v) {
        case Verdict::FOLLOWING: return "FOLLOWING";
        case Verdict::MET:       return "MET BEFORE";
        case Verdict::SPAM:      return "SPAM FLOOD";
        default:                 return s_first ? "FIRST EVER" : "NEW";
    }
}
static void stampOf(uint16_t minOfUptime, char* out, size_t n) {
    Clock::formatStamp((uint32_t)minOfUptime * 60000u, out, n);
}

// The row this card is about, re-read from the engine so the signal and the
// trail keep moving while it is up.
static void refresh(const DetectionEngine& eng) {
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        if (d && memcmp(d->mac, s_last.mac, 6) == 0 && d->type == s_last.type) { s_last = *d; return; }
    }
}


static void buildCard(AlertSkin::Card& c, Verdict v) {
    memset(&c, 0, sizeof c);
    c.verdict = (AlertSkin::Verdict)v;
    c.verdictWord = s_news ? s_news : verdictWord(v);
    c.typeLabel = Plain::name(s_last);
    c.typeShort = Plain::shortName(s_last);
    // the stops
    const uint8_t n = s_last.stops;
    c.nStops = n;
    for (uint8_t i = 0; i < n; i++) {
        AlertSkin::Stop& st = c.stops[i];
        stampOf(s_last.stopFirstMin[i], st.time, sizeof st.time);
        const bool here = i == n - 1 && s_last.stopPlace[i] == Places::current();
        if (here) snprintf(st.place, sizeof st.place, "HERE");
        else snprintf(st.place, sizeof st.place, "PLACE %u", (unsigned)(i + 1));
        const uint16_t stay = (uint16_t)(s_last.stopLastMin[i] - s_last.stopFirstMin[i]);
        snprintf(st.dwell, sizeof st.dwell, here ? "%u MIN+" : "%u MIN", (unsigned)stay);
    }
    const int8_t tr = Trail::trend(s_last);
    c.rssi = s_last.rssi;
    c.trend = Plain::trendWord(tr);
    c.trendUp = tr > 0;
    // the facts
    char up[20];
    const char* src = vendorText(s_last);
    size_t i = 0; for (; src[i] && i + 1 < sizeof up; i++) up[i] = (src[i] >= 'a' && src[i] <= 'z') ? (char)(src[i] - 32) : src[i]; up[i] = 0;
    const char* nm = s_last.name;
    if (s_news) snprintf(c.who, sizeof c.who, "%s", s_newsWho);      // the name on the watch list
    else snprintf(c.who, sizeof c.who, "%s %s", up, nm);
    char first[12], last[12];
    const uint32_t now = millis();
    if (s_last.restored) Clock::formatEpochStamp(s_last.firstSeen, first, sizeof first);
    else                 Clock::formatStamp(s_last.firstSeen, first, sizeof first);
    if (s_last.active && now - s_last.lastSeen < 5000) snprintf(last, sizeof last, "NOW");
    else Clock::formatStamp(s_last.lastSeen, last, sizeof last);
    snprintf(c.seen, sizeof c.seen, "FIRST %s  LAST %s  x%u", first, last, (unsigned)s_last.hits);
    c.conf = Plain::sureWord(s_last.conf);
    c.confLevel = s_last.conf == Confidence::HIGH_CONF ? 2 : s_last.conf == Confidence::MED_CONF ? 1 : 0;
    // the buttons
    const bool already = IgnoreList::contains(s_last.mac);
    c.queue = s_queue;
    c.btn[0] = "HUNT";
    c.btn[1] = s_watching ? "STOP WATCH" : "WATCH";      // what a tap does: WATCHING did not say how to stop
    c.btn[2] = "SNOOZE";
    c.btn[3] = already ? "MUTED" : "IGNORE";
    c.btn[4] = "INFO";
    c.sunk[1] = s_watching; c.sunk[3] = already;
    c.picking = s_picking;
}

// ---- the card -------------------------------------------------------------------
void uiAlertTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng,
                 bool infoPending, const char* infoTypeName, const char* infoText) {
    const int w = t.width(), h = t.height();
    const Lay L = layoutFor(w, h);
    refresh(eng);

    const Verdict v = verdictOf(s_last);
    AlertSkin::Card c; buildCard(c, v);
    Serious::Box b[5], sn[4], qb;
    for (int i = 0; i < 5; i++) btnRect(L, i, b[i].x, b[i].y, b[i].w, b[i].h);
    for (int i = 0; i < 4; i++) chipRect(L, i, sn[i].x, sn[i].y, sn[i].w, sn[i].h);
    queueRect(L, qb.x, qb.y, qb.w, qb.h);
    Serious::alert(t, c, s_last, b, sn, qb);
    drawChip(t);
    drawIgnored(t);
    if (infoPending) Theme::drawInfoPanel(t, w, h, now, infoTypeName, infoText);
}
