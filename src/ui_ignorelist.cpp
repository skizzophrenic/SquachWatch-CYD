// SquachWatch-CYD — ignored-devices screen implementation
#include "plain_words.h"
#include "ui_ignorelist.h"
#include "mesh_ui.h"
#include "theme.h"
#include "privacy.h"
#include "ignore_list.h"
#include <Arduino.h>
#include <stdio.h>

using MeshUi::Rect;

static int s_top = 0;

// The ignored ones first, then whatever is snoozed: both are why a device
// says nothing, and this is the one place that answers it.
static int rowCount() { return IgnoreList::count() + IgnoreList::snoozeCount(); }
static MeshUi::List rows(TFT_eSPI& t) { return MeshUi::list(t, rowCount(), s_top, true); }

void uiIgnoreListInit(TFT_eSPI& t) {
    s_top = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}
void uiIgnoreListScroll(int delta)  { s_top += delta; }
void uiIgnoreListMore(TFT_eSPI& t)  { MeshUi::more(rows(t), s_top); }

// The button at the right end of a row: the one thing on it to press.
static Rect rowButton(const Rect& r) {
    const int w = Theme::large() ? 112 : Theme::compact() ? 48 : 76, m = Theme::compact() ? 2 : 4;
    return { (int16_t)(r.x + r.w - w - m), (int16_t)(r.y + m), (int16_t)w, (int16_t)(r.h - 2 * m) };
}

static void drawRow(TFT_eSPI& t, const Rect& r, uint8_t idx) {
    const uint8_t* mac = IgnoreList::macAt(idx);
    uint8_t sm[6];
    uint32_t left = 0;
    bool always = false;
    const uint8_t si = (uint8_t)(idx - IgnoreList::count());
    const bool snoozed = !mac;
    if (snoozed && !IgnoreList::snoozeInfo(si, sm, left, always)) return;

    // What it is, and under that which one -- or, for a snoozed one, how long
    // it has left: that is the question here, and there is not room for both.
    const DetectionType ty = snoozed ? IgnoreList::snoozeType(si) : IgnoreList::typeAt(idx);
    char sub[24];
    if (!snoozed) Privacy::mac(sub, sizeof sub, mac);
    else {
        const uint32_t m = (left + 59999UL) / 60000UL;
        if (always)      snprintf(sub, sizeof sub, "snoozed");
        else if (m < 60) snprintf(sub, sizeof sub, "snoozed, %um left", (unsigned)m);
        else             snprintf(sub, sizeof sub, "snoozed, %uh %02um left", (unsigned)(m / 60), (unsigned)(m % 60));
    }
    const Rect b = rowButton(r);
    MeshUi::card(t, r, Plain::shortName(ty), sub, snoozed ? Theme::AMBER : Theme::W95_LIGHT, Theme::BI_NONE, 0, false, r.x + r.w - b.x);
    t.fillRoundRect(r.x, r.y + 3, 4, r.h - 6, 2, Theme::colorFor(ty));      // its color, down the edge
    MeshUi::button(t, b, snoozed ? "WAKE" : "REMOVE");
}

void uiIgnoreListTick(TFT_eSPI& t, uint32_t now) {
    const MeshUi::List l = rows(t);
    char sub[24];
    const unsigned zz = IgnoreList::snoozeCount();
    if (zz) snprintf(sub, sizeof sub, "%u + %u SNOOZED", (unsigned)IgnoreList::count(), zz);
    else    snprintf(sub, sizeof sub, "%d OF %u", l.n, (unsigned)IgnoreList::MAX);
    MeshUi::page(t, now, MeshUi::headH());
#if defined(SQW_SMALL)
#define SQW_PICK "Pick"
#else
#define SQW_PICK "Tap"
#endif
    if (!l.n) MeshUi::empty(t, now, l, "Nothing ignored. " SQW_PICK " IGNORE on an alert for something that's yours, and it stays quiet from then on.",
                               "Nothing ignored. " SQW_PICK " IGNORE on an alert to mute it.");
    MeshUi::header(t, "IGNORED", sub, Theme::BI_CROSS);
    for (int i = l.first; i < l.n && i < l.first + l.fit; i++) drawRow(t, MeshUi::rowOf(l, i), (uint8_t)i);
    MeshUi::scrollbar(t, l);
    const int n = l.n > l.fit ? 2 : 1;
    MeshUi::button(t, MeshUi::bar(t, 0, n), "< BACK");
    if (n > 1) MeshUi::button(t, MeshUi::bar(t, 1, n), "MORE");
    Theme::drawToast(t, now);
}

IgnoreHit uiIgnoreListHit(TFT_eSPI& t, int x, int y, int* row) {
    const MeshUi::List l = rows(t);
    const int i = MeshUi::rowAt(l, x, y);
    if (i >= 0 && x >= rowButton(MeshUi::rowOf(l, i)).x) { if (row) *row = i; return IgnoreHit::ROW; }
    const int n = l.n > l.fit ? 2 : 1;
    if (MeshUi::bar(t, 0, n).has(x, y)) return IgnoreHit::BACK;
    return n > 1 && MeshUi::bar(t, 1, n).has(x, y) ? IgnoreHit::MORE : IgnoreHit::NONE;
}
