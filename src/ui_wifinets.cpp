// SquachWatch-CYD -- WIFI NETWORKS. See include/ui_wifinets.h.
#include "ui_wifinets.h"
#include "ota_wifi.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {

// 240x135 is tighter: four buttons in one low row, so that three rows fit
// above them instead of one. No finger to drag with there either, so a list
// that is longer gives its last row to MORE.
int rowY0()  { return Theme::compact() ? 18 : 36; }
int rowGap() { return Theme::compact() ? 2 : 3; }
// A size up on the large panels, where rows carry the 16-row body font.
int btnH() { return Theme::compact() ? 20 : Theme::dialogBtnH(28); }
int rowH() { return Theme::large() ? 40 : Theme::compact() ? 24 : 26; }

int s_selected = -1;
int s_netsTop = 0, s_addTop = 0;    // the first row drawn of each list

bool in(int x, int y, int bx, int by, int bw, int bh) {
    const int slop = 6;
    return x >= bx - slop && x < bx + bw + slop && y >= by - slop && y < by + bh + slop;
}

// The button bar: one row of four on a wide screen, two rows of two on a
// tall one. Returns the y the rows above must stay clear of.
struct Bar { int rows, w, x[4], y[4]; };
Bar bar(TFT_eSPI& t, int n) {
    Bar b;
    const int gap = 8;
    const bool wide = t.width() >= 300 || Theme::compact();
    const int perRow = wide ? n : 2;
    b.rows = (n + perRow - 1) / perRow;
    b.w = (t.width() - 16 - (perRow - 1) * gap) / perRow;
    if (b.w > (Theme::large() ? 140 : 110)) b.w = Theme::large() ? 140 : 110;
    for (int i = 0; i < n; i++) {
        const int r = i / perRow, c = i % perRow;
        const int span = perRow * b.w + (perRow - 1) * gap;
        b.x[i] = (t.width() - span) / 2 + c * (b.w + gap);
        b.y[i] = t.height() - 6 - (b.rows - r) * btnH() - (b.rows - 1 - r) * 6;
    }
    return b;
}

int rowsThatFit(TFT_eSPI& t, int barTop) {
    const int n = (barTop - 6 - rowY0()) / (rowH() + rowGap());
    return n < 1 ? 1 : n;
}

// The first row to draw, kept so the list never scrolls past its own end.
int topOf(int& top, int n, int& fit) {
    if (Theme::compact() && n > fit) { if (fit > 1) fit--; if (top >= n) top = 0; }   // pages, the last maybe short
    else if (top > n - fit) top = n - fit;
    if (top < 0) top = 0;
    return top;
}
void listBar(TFT_eSPI& t, int n, int fit, int top) {
    if (n <= fit) return;
    if (Theme::compact()) {
        const int y = rowY0() + fit * (rowH() + rowGap()), last = top + fit < n ? top + fit : n;
        char s[28];
        snprintf(s, sizeof s, "MORE  (%d-%d of %d)", top + 1, last, n);
        t.fillRect(8, y, t.width() - 16, rowH(), Theme::BG);
        t.drawRect(8, y, t.width() - 16, rowH(), Theme::CYAN);
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor((t.width() - t.textWidth(s)) / 2, y + (rowH() - t.fontHeight()) / 2);
        t.print(s);
        return;
    }
    Theme::drawScrollbar(t, t.width() - 5, rowY0(), fit * (rowH() + rowGap()) - rowGap(), n, fit, top);
}

bool moreHit(TFT_eSPI& t, int x, int y, int n, int fit) {
    const int ry = rowY0() + fit * (rowH() + rowGap());
    return Theme::compact() && n > fit && y >= ry && y < ry + rowH() && x >= 8 && x <= t.width() - 8;
}
int s_fitNets = 1, s_fitAdd = 1;     // rows a page, from the last draw

void paragraph(TFT_eSPI& t, int y, uint16_t c, const char* s) {
    // Wrapped at the screen width, on the small font, a word at a time.
    const int maxW = t.width() - 16;
    char line[72] = "";
    t.setTextColor(c, Theme::BG);
    while (*s) {
        while (*s == ' ') s++;
        const char* e = s;
        while (*e && *e != ' ') e++;
        char word[40];
        snprintf(word, sizeof word, "%.*s", (int)(e - s), s);
        char trial[72];
        snprintf(trial, sizeof trial, "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && t.textWidth(trial) > maxW) {
            t.setCursor(8, y); t.print(line); y += t.fontHeight() + 3;
            snprintf(line, sizeof line, "%s", word);
        } else {
            snprintf(line, sizeof line, "%s", trial);
        }
        s = e;
    }
    if (line[0]) { t.setCursor(8, y); t.print(line); }
}

const char* resultWords(OtaWifi::SavedResult r) {
    switch (r) {
        case OtaWifi::SavedResult::JOINED:       return "joined at the last boot";
        case OtaWifi::SavedResult::BAD_PASSWORD: return "wrong password";
        case OtaWifi::SavedResult::NOT_FOUND:    return "not found at the last boot";
        default:                                 return "not tried yet";
    }
}

uint16_t resultColour(OtaWifi::SavedResult r) {
    switch (r) {
        case OtaWifi::SavedResult::JOINED:       return Theme::GREEN;
        case OtaWifi::SavedResult::BAD_PASSWORD: return Theme::AMBER;
        case OtaWifi::SavedResult::NOT_FOUND:    return Theme::W95_SHADOW;
        default:                                 return Theme::CYAN;
    }
}

void signalBars(TFT_eSPI& t, int x, int yBottom, int8_t rssi) {
    const int bars = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        const int bh = 3 + i * 3;
        t.fillRect(x + i * 4, yBottom - bh, 3, bh, i < bars ? Theme::CYAN : Theme::W95_SHADOW);
    }
}

}  // namespace

// ---- the list ---------------------------------------------------------------

void uiWifiNetsInit(TFT_eSPI& t) {
    s_selected = OtaWifi::savedCount() ? (int)OtaWifi::savedUse() : -1;
    s_netsTop = s_selected > 0 ? s_selected : 0;     // the one in use is on the screen
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiWifiNetsSelect(int row) { s_selected = row; }
void uiWifiNetsScroll(int delta) { s_netsTop += delta; }
void uiWifiAddScroll(int delta)  { s_addTop += delta; }
void uiWifiNetsMore() { s_netsTop += s_fitNets; }
void uiWifiAddMore()  { s_addTop += s_fitAdd; }
int  uiWifiNetsSelected()      { return s_selected; }

void uiWifiNetsTick(TFT_eSPI& t, uint32_t now) {
    Theme::pageBackdrop(t, now);
    Theme::drawTitleBar(t, ">> WIFI NETWORKS <<");
    Theme::titleStrip(t, "WIFI NETWORKS");
    Theme::bodyFontOn(t);
    t.setTextWrap(false);
    const int w = t.width();
    const uint8_t n = OtaWifi::savedCount();
    const Bar b = bar(t, 4);
    if (!n) Theme::emptyPage(t, now, rowY0(), b.y[0] - 6,
                             "No WiFi saved, so no updates and no news. ADD WIFI finds yours. It tries the password at the next start and tells you here.",
                             "No WiFi saved. ADD WIFI finds yours, for updates and news.");
    int fit = rowsThatFit(t, b.y[0]);
    const int top = topOf(s_netsTop, n, fit);
    for (int i = top; i < n && i < top + fit; i++) {
        const int y = rowY0() + (i - top) * (rowH() + rowGap());
        const bool sel = i == s_selected;
        const bool use = i == OtaWifi::savedUse();
        t.fillRect(8, y, w - 16, rowH(), Theme::BG);
        t.drawRect(8, y, w - 16, rowH(), sel ? Theme::VAPOR_PINK : Theme::PURPLE);
        const char* tag  = use ? "USE" : "";
        const int   tagW = tag[0] ? t.textWidth(tag) + 6 : 0;
        const int maxChars = (w - 16 - 12 - tagW) / t.textWidth("M");
        char name[40];
        char pv[40];
        snprintf(name, sizeof name, "%.*s", maxChars > 32 ? 32 : maxChars, Privacy::name(OtaWifi::savedSsidAt((uint8_t)i), pv, sizeof pv));
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(14, y + 4);
        t.print(name);
        if (tag[0]) {
            t.setTextColor(Theme::CYAN, Theme::BG);
            t.setCursor(w - 16 - tagW, y + 4);
            t.print(tag);
        }
        const OtaWifi::SavedResult r = OtaWifi::savedResult((uint8_t)i);
        t.setTextColor(resultColour(r), Theme::BG);
        t.setCursor(14, y + (Theme::large() ? 21 : 15));
        t.print(resultWords(r));
    }
    s_fitNets = fit;
    listBar(t, n, fit, top);
    const bool haveSel = s_selected >= 0 && s_selected < n;
    const bool full    = n >= OtaWifi::SAVED_MAX;
    if (!n) {   // nothing to use or remove: the two buttons that do something
        const Bar two = bar(t, 2);
        Theme::drawPageButton(t, two.x[0], two.y[0], two.w, btnH(), "BACK");
        Theme::drawPageButton(t, two.x[1], two.y[1], two.w, btnH(), "ADD WIFI");
        Theme::bodyFontOff(t);
        Theme::drawToast(t, now);
        return;
    }
    Theme::drawPageButton(t, b.x[0], b.y[0], b.w, btnH(), "USE",    !haveSel || s_selected == OtaWifi::savedUse());
    Theme::drawPageButton(t, b.x[1], b.y[1], b.w, btnH(), "REMOVE", !haveSel);
    Theme::drawPageButton(t, b.x[2], b.y[2], b.w, btnH(), full ? "FULL" : "ADD", full);
    Theme::drawPageButton(t, b.x[3], b.y[3], b.w, btnH(), "BACK",   false);
    Theme::bodyFontOff(t);
    Theme::drawToast(t, now);
}

WifiNetsHit uiWifiNetsHit(TFT_eSPI& t, int x, int y, int* row) {
    if (!OtaWifi::savedCount()) {
        const Bar two = bar(t, 2);
        return in(x, y, two.x[0], two.y[0], two.w, btnH()) ? WifiNetsHit::BACK
             : in(x, y, two.x[1], two.y[1], two.w, btnH()) ? WifiNetsHit::ADD : WifiNetsHit::NONE;
    }
    const Bar b = bar(t, 4);
    int fit = rowsThatFit(t, b.y[0]);
    const uint8_t n = OtaWifi::savedCount();
    const int top = topOf(s_netsTop, n, fit);
    for (int i = top; i < n && i < top + fit; i++) {
        const int ry = rowY0() + (i - top) * (rowH() + rowGap());
        if (y >= ry && y < ry + rowH() + rowGap() && x >= 8 && x <= t.width() - 8) {
            if (row) *row = i;
            return WifiNetsHit::ROW;
        }
    }
    if (moreHit(t, x, y, n, fit)) return WifiNetsHit::MORE;
    if (in(x, y, b.x[0], b.y[0], b.w, btnH())) return WifiNetsHit::USE;
    if (in(x, y, b.x[1], b.y[1], b.w, btnH())) return WifiNetsHit::REMOVE;
    if (in(x, y, b.x[2], b.y[2], b.w, btnH())) return WifiNetsHit::ADD;
    if (in(x, y, b.x[3], b.y[3], b.w, btnH())) return WifiNetsHit::BACK;
    return WifiNetsHit::NONE;
}

// ---- adding one: the scan -----------------------------------------------------

void uiWifiAddInit(TFT_eSPI& t) {
    s_addTop = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiWifiAddTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    Theme::pageBackdrop(t, now);
    Theme::drawTitleBar(t, ">> ADD A NETWORK <<");
    Theme::titleStrip(t, "ADD A NETWORK");
    Theme::bodyFontOn(t);
    t.setTextWrap(false);
    const int w = t.width();
    const Bar b = bar(t, 2);
    int fit = rowsThatFit(t, b.y[0]);
    if (!eng.rawWifiScanDone() || !eng.rawWifiCount()) Theme::textPanel(t, rowY0() - 2, 3 * t.fontHeight() + 14);
    if (!eng.rawWifiScanDone()) {
        const char* dots[] = { "SCANNING", "SCANNING.", "SCANNING..", "SCANNING..." };
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor(8, rowY0() + 4);
        t.print(dots[(now / 400) % 4]);
    } else if (!eng.rawWifiCount()) {
        paragraph(t, rowY0() + 4, Theme::WHITE, "No networks found. Move closer to the router and press RESCAN.");
    }
    const uint8_t n = eng.rawWifiCount();
    const int top = topOf(s_addTop, n, fit);
    for (int i = top; i < n && i < top + fit; i++) {
        const int y = rowY0() + (i - top) * (rowH() + rowGap());
        const char* ssid = eng.rawWifiSsid((uint8_t)i);
        const bool saved = OtaWifi::savedIndexOf(ssid) >= 0;
        const bool open  = eng.rawWifiOpen((uint8_t)i);
        t.fillRect(8, y, w - 16, rowH(), Theme::BG);
        t.drawRect(8, y, w - 16, rowH(), Theme::PURPLE);
        const char* tag  = saved ? "SAVED" : (open ? "OPEN" : "");
        const int   tagW = tag[0] ? t.textWidth(tag) + 6 : 0;
        const int maxChars = (w - 16 - 12 - 20 - tagW) / t.textWidth("M");
        char name[40];
        char pv[40];
        snprintf(name, sizeof name, "%.*s", maxChars > 32 ? 32 : maxChars, ssid[0] ? Privacy::name(ssid, pv, sizeof pv) : "(hidden)");
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(14, y + (rowH() - t.fontHeight()) / 2);
        t.print(name);
        if (tag[0]) {
            t.setTextColor(saved ? Theme::CYAN : Theme::AMBER, Theme::BG);
            t.setCursor(w - 16 - 20 - tagW, y + (rowH() - t.fontHeight()) / 2);
            t.print(tag);
        }
        signalBars(t, w - 16 - 16, y + rowH() - 5, eng.rawWifiRssi((uint8_t)i));
    }
    s_fitAdd = fit;
    listBar(t, n, fit, top);
    Theme::drawPageButton(t, b.x[0], b.y[0], b.w, btnH(), "RESCAN", false);
    Theme::drawPageButton(t, b.x[1], b.y[1], b.w, btnH(), "BACK",   false);
    Theme::bodyFontOff(t);
    Theme::drawToast(t, now);
}

WifiAddHit uiWifiAddHit(TFT_eSPI& t, int x, int y, const DetectionEngine& eng, int* row) {
    const Bar b = bar(t, 2);
    int fit = rowsThatFit(t, b.y[0]);
    const uint8_t n = eng.rawWifiScanDone() ? eng.rawWifiCount() : 0;
    const int top = topOf(s_addTop, n, fit);
    for (int i = top; i < n && i < top + fit; i++) {
        const int ry = rowY0() + (i - top) * (rowH() + rowGap());
        if (y >= ry && y < ry + rowH() + rowGap() && x >= 8 && x <= t.width() - 8) {
            if (row) *row = i;
            return WifiAddHit::ROW;
        }
    }
    if (moreHit(t, x, y, n, fit)) return WifiAddHit::MORE;
    if (in(x, y, b.x[0], b.y[0], b.w, btnH())) return WifiAddHit::RESCAN;
    if (in(x, y, b.x[1], b.y[1], b.w, btnH())) return WifiAddHit::BACK;
    return WifiAddHit::NONE;
}
