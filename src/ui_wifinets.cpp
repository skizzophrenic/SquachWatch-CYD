// SquachWatch-CYD -- WIFI NETWORKS. See include/ui_wifinets.h.
#include "ui_wifinets.h"
#include "ota_wifi.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>

namespace {
using MeshUi::Rect;

int s_selected = -1;
int s_netsTop = 0, s_addTop = 0;    // the first row drawn of each list

struct Btn { const char* label; uint8_t hit; };

// Only what would do something: a full list has no ADD, and the one tried
// first already has no USE. USE is last, so that what slides under the
// finger when it goes is ADD and never REMOVE.
uint8_t netButtons(Btn* b, const MeshUi::List& l) {
    uint8_t n = 0;
    const uint8_t have = OtaWifi::savedCount();
    const bool sel = s_selected >= 0 && s_selected < have;
    b[n++] = { "< BACK", (uint8_t)WifiNetsHit::BACK };
    if (sel) b[n++] = { "REMOVE", (uint8_t)WifiNetsHit::REMOVE };
    if (l.n > l.fit) b[n++] = { "MORE", (uint8_t)WifiNetsHit::MORE };
    if (have < OtaWifi::SAVED_MAX) b[n++] = { have ? "ADD" : "ADD WIFI", (uint8_t)WifiNetsHit::ADD };
    if (sel && s_selected != OtaWifi::savedUse()) b[n++] = { "USE", (uint8_t)WifiNetsHit::USE };
    return n;
}
uint8_t addButtons(Btn* b, const MeshUi::List& l) {
    uint8_t n = 0;
    b[n++] = { "< BACK", (uint8_t)WifiAddHit::BACK };
    b[n++] = { "RESCAN", (uint8_t)WifiAddHit::RESCAN };
    if (l.n > l.fit) b[n++] = { "MORE", (uint8_t)WifiAddHit::MORE };
    return n;
}
void drawButtons(TFT_eSPI& t, const Btn* b, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) MeshUi::button(t, MeshUi::bar(t, i, n), b[i].label);
}
uint8_t buttonAt(TFT_eSPI& t, const Btn* b, uint8_t n, int x, int y) {
    for (uint8_t i = 0; i < n; i++) if (MeshUi::bar(t, i, n).has(x, y)) return b[i].hit;
    return 0;                                              // NONE, in both lists
}

const char* resultWords(OtaWifi::SavedResult r) {
    switch (r) {
        case OtaWifi::SavedResult::JOINED:       return "joined last time";
        case OtaWifi::SavedResult::BAD_PASSWORD: return "wrong password";
        case OtaWifi::SavedResult::NOT_FOUND:    return "not around last time";
        default:                                 return "not tried yet";
    }
}

uint16_t resultColour(OtaWifi::SavedResult r) {
    switch (r) {
        case OtaWifi::SavedResult::JOINED:       return Theme::GREEN;
        case OtaWifi::SavedResult::BAD_PASSWORD: return Theme::AMBER;
        case OtaWifi::SavedResult::NOT_FOUND:    return Theme::W95_FACE;
        default:                                 return Theme::CYAN;
    }
}

}  // namespace

void uiWifiCard(TFT_eSPI& t, const Rect& r, const char* ssid, bool open, int8_t rssi) {
    const bool saved = OtaWifi::savedIndexOf(ssid) >= 0;
    const char* tag = saved ? "SAVED" : open ? "OPEN" : "";
    const int cy = r.y + r.h / 2, k = r.h >= 38 ? 2 : 1, bars = 15 * k;
    char pv[40];
    t.setTextFont(1);
    MeshUi::card(t, r, ssid[0] ? Privacy::name(ssid, pv, sizeof pv) : "(hidden)", nullptr, 0, Theme::BI_NONE, 0, false,
                 bars + 8 + (tag[0] ? (Theme::large() ? 56 : 46) : 0));
    MeshUi::tag(t, r.x + r.w - bars - 14, cy, tag, saved ? Theme::CYAN : Theme::AMBER);
    const int lit = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        const int bh = (4 + i * 3) * k;
        t.fillRect(r.x + r.w - 6 - bars + i * 4 * k, cy + 7 * k - bh, 3 * k, bh, i < lit ? Theme::CYAN : MeshUi::face(150));
    }
}

// ---- the list ---------------------------------------------------------------

void uiWifiNetsInit(TFT_eSPI& t) {
    s_selected = OtaWifi::savedCount() ? (int)OtaWifi::savedUse() : -1;
    s_netsTop = s_selected > 0 ? s_selected : 0;     // the one in use is on the screen
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiWifiNetsSelect(int row) { s_selected = row; }
void uiWifiNetsScroll(int delta) { s_netsTop += delta; }
void uiWifiAddScroll(int delta)  { s_addTop += delta; }
void uiWifiNetsMore(TFT_eSPI& t) { MeshUi::more(MeshUi::list(t, OtaWifi::savedCount(), s_netsTop, true), s_netsTop); }
void uiWifiAddMore(TFT_eSPI& t, const DetectionEngine& eng) { MeshUi::more(MeshUi::list(t, eng.rawWifiCount(), s_addTop, false), s_addTop); }
int  uiWifiNetsSelected()      { return s_selected; }

void uiWifiNetsTick(TFT_eSPI& t, uint32_t now) {
    const uint8_t n = OtaWifi::savedCount();
    const MeshUi::List l = MeshUi::list(t, n, s_netsTop, true);
    char sub[16];
    snprintf(sub, sizeof sub, "%u OF %u", (unsigned)n, (unsigned)OtaWifi::SAVED_MAX);
    MeshUi::page(t, now, MeshUi::headH());
    if (!n) MeshUi::empty(t, now, l, "No WiFi saved, so no updates and no news. ADD WIFI finds yours. It tries the password at the next start and tells you here.",
                             "No WiFi saved. ADD WIFI finds yours, for updates and news.");
    MeshUi::header(t, "WIFI NETWORKS", sub, Theme::BI_WIFI);
    for (int i = l.first; i < n && i < l.first + l.fit; i++) {
        const Rect r = MeshUi::rowOf(l, i);
        const bool sel = i == s_selected, use = i == OtaWifi::savedUse();
        const OtaWifi::SavedResult res = OtaWifi::savedResult((uint8_t)i);
        char pv[40];
        MeshUi::card(t, r, Privacy::name(OtaWifi::savedSsidAt((uint8_t)i), pv, sizeof pv), resultWords(res), resultColour(res),
                     Theme::BI_WIFI, resultColour(res), sel, use ? (Theme::large() ? 100 : 68) : 0);
        if (use) MeshUi::tag(t, r.x + r.w - 7, r.y + r.h / 2, "USED FIRST", sel ? Theme::BLACK : Theme::CYAN);
    }
    MeshUi::scrollbar(t, l);
    Btn b[5];
    drawButtons(t, b, netButtons(b, l));
    Theme::drawToast(t, now);
}

WifiNetsHit uiWifiNetsHit(TFT_eSPI& t, int x, int y, int* row) {
    const MeshUi::List l = MeshUi::list(t, OtaWifi::savedCount(), s_netsTop, true);
    const int i = MeshUi::rowAt(l, x, y);
    if (i >= 0) { if (row) *row = i; return WifiNetsHit::ROW; }
    Btn b[5];
    const uint8_t n = netButtons(b, l);
    return (WifiNetsHit)buttonAt(t, b, n, x, y);
}

// ---- adding one: the scan -----------------------------------------------------

void uiWifiAddInit(TFT_eSPI& t) {
    s_addTop = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiWifiAddTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    const bool done = eng.rawWifiScanDone();
    const uint8_t n = eng.rawWifiCount();
    const MeshUi::List l = MeshUi::list(t, n, s_addTop, false);
    char sub[16];
    // Detection rests while this page has the radio, and it says so.
    if (!done)                       snprintf(sub, sizeof sub, "LOOKING%.*s", (int)(now / 400 % 4), "...");
    else if (eng.detectionPaused())  snprintf(sub, sizeof sub, "ALERTS PAUSED");
    else                             snprintf(sub, sizeof sub, "%u FOUND", (unsigned)n);
    MeshUi::page(t, now, MeshUi::headH());
    if (!n) {
        const char* s = done ? "Nothing out there. Move closer to your router and press RESCAN." : "Looking for WiFi. Alerts are paused while this page is open.";
        MeshUi::empty(t, now, l, s, s);
    }
    MeshUi::header(t, "ADD A NETWORK", sub, Theme::BI_WIFI);
    for (int i = l.first; i < n && i < l.first + l.fit; i++)
        uiWifiCard(t, MeshUi::rowOf(l, i), eng.rawWifiSsid((uint8_t)i), eng.rawWifiOpen((uint8_t)i), eng.rawWifiRssi((uint8_t)i));
    MeshUi::scrollbar(t, l);
    Btn b[3];
    drawButtons(t, b, addButtons(b, l));
    Theme::drawToast(t, now);
}

WifiAddHit uiWifiAddHit(TFT_eSPI& t, int x, int y, const DetectionEngine& eng, int* row) {
    const MeshUi::List l = MeshUi::list(t, eng.rawWifiCount(), s_addTop, false);
    const int i = eng.rawWifiScanDone() ? MeshUi::rowAt(l, x, y) : -1;
    if (i >= 0) { if (row) *row = i; return WifiAddHit::ROW; }
    Btn b[3];
    const uint8_t n = addButtons(b, l);
    return (WifiAddHit)buttonAt(t, b, n, x, y);
}
