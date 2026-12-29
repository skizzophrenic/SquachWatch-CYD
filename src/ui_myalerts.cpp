// SquachWatch-CYD -- MY ALERTS. See include/ui_myalerts.h.
#include "ui_myalerts.h"
#include "mesh_ui.h"
#include "my_alerts.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>

namespace {
using MeshUi::Rect;

int  s_selected = -1;   // a slot, not a row
int  s_top = 0;
bool s_seek = false;    // bring the selected one onto the screen

MeshUi::List rows(TFT_eSPI& t) {
    const int n = MyAlerts::count();
    MeshUi::List l = MeshUi::list(t, n, s_top, false);
    if (s_seek) {
        s_seek = false;
        for (int r = 0; r < n; r++) if (MyAlerts::nth((uint8_t)r) == s_selected && (r < l.first || r >= l.first + l.fit)) {
            s_top = r < l.first ? r : r - l.fit + 1;
            l = MeshUi::list(t, n, s_top, false);
            break;
        }
    }
    return l;
}

bool picked() { return s_selected >= 0 && MyAlerts::used((uint8_t)s_selected); }

struct Btn { const char* label; MyAlertsHit hit; };
uint8_t buttons(Btn* b, const MeshUi::List& l) {
    uint8_t n = 0;
    b[n++] = { "< BACK", MyAlertsHit::BACK };
    if (l.n > l.fit) b[n++] = { "MORE", MyAlertsHit::MORE };
    if (l.n < MyAlerts::MAX) b[n++] = { "ADD", MyAlertsHit::ADD };
    if (picked()) { b[n++] = { "LABEL", MyAlertsHit::LABEL }; b[n++] = { "REMOVE", MyAlertsHit::REMOVE }; }
    return n;
}
}  // namespace

void uiMyAlertsInit(TFT_eSPI& t) {
    MyAlerts::begin();
    if (!picked()) s_selected = MyAlerts::nth(0);
    s_seek = true;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiMyAlertsSelect(int slot) { s_selected = slot; s_seek = true; }
int  uiMyAlertsSelected()       { return s_selected; }
void uiMyAlertsScroll(int delta) { s_top += delta; }
void uiMyAlertsMore(TFT_eSPI& t) { MeshUi::more(rows(t), s_top); }

void uiMyAlertsTick(TFT_eSPI& t, uint32_t now) {
    const MeshUi::List l = rows(t);
    char sub[16];
    snprintf(sub, sizeof sub, "%d OF %u", l.n, (unsigned)MyAlerts::MAX);
    MeshUi::page(t, now, MeshUi::headH());
    if (!l.n) MeshUi::empty(t, now, l, "Tell me a WiFi name and I'll shout when I see it. * is anything, ? is one letter: veh* catches veh912. Up to eight.",
                               "Give me a WiFi name to shout about. veh* catches veh912.");
    MeshUi::header(t, "MY ALERTS", sub, Theme::BI_WARN);
    for (int i = l.first; i < l.n && i < l.first + l.fit; i++) {
        const int slot = MyAlerts::nth((uint8_t)i);
        const Rect r = MeshUi::rowOf(l, i);
        const bool sel = slot == s_selected;
        char pv[40], pv2[40];
        const char* lab = Privacy::name(MyAlerts::label((uint8_t)slot), pv, sizeof pv);
        // The label first, to know how much of the row it leaves the pattern.
        MeshUi::textOn(t, Theme::large() ? 99 : 12);
        const int keep = lab[0] ? t.textWidth(lab) + 18 : 0;
        MeshUi::card(t, r, Privacy::name(MyAlerts::pattern((uint8_t)slot), pv2, sizeof pv2), nullptr, 0, Theme::BI_WIFI, Theme::AMBER, sel, keep);
        MeshUi::tag(t, r.x + r.w - 7, r.y + r.h / 2, lab, sel ? Theme::BLACK : Theme::AMBER);
    }
    MeshUi::scrollbar(t, l);
    Btn b[5];
    const uint8_t n = buttons(b, l);
    for (uint8_t i = 0; i < n; i++) MeshUi::button(t, MeshUi::bar(t, i, n), b[i].label);
    Theme::drawToast(t, now);
}

MyAlertsHit uiMyAlertsHit(TFT_eSPI& t, int x, int y, int* slot) {
    const MeshUi::List l = rows(t);
    const int i = MeshUi::rowAt(l, x, y);
    if (i >= 0) { if (slot) *slot = MyAlerts::nth((uint8_t)i); return MyAlertsHit::ROW; }
    Btn b[5];
    const uint8_t n = buttons(b, l);
    for (uint8_t k = 0; k < n; k++) if (MeshUi::bar(t, k, n).has(x, y)) return b[k].hit;
    return MyAlertsHit::NONE;
}
