// SquachWatch-CYD — UPDATE SQUAD screen. See ui_squadupdate.h.
#if SQUACH_MESH
#include "ui_squadupdate.h"
#include "mesh_ui.h"
#include "ui_settings.h"
#include "theme.h"
#include "privacy.h"
#include "settings.h"
#include "ota_core.h"
#include "ota_wifi.h"
#include "meshtalk.h"
#include "detection.h"   // the scan behind SHARE WIFI
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {
int btnH() { return Theme::dialogBtnH(28); }
const int SLOP  = 6;
const uint8_t TALLY_N = 8;

bool     s_share   = false;
// The saved network the scan on this screen found in the room, and whether
// that scan has answered yet. Recomputed from the scan every frame: a board
// carried between rooms while this screen is open shares what is around it
// now, not what was around it when it opened.
int8_t   s_shareIdx  = -1;
bool     s_scanDone  = false;
bool     s_shareSet  = false;   // the person has said which way they want it
bool     s_sent    = false;
uint32_t s_sentAt  = 0;
char     s_tally[TALLY_N][13];
uint8_t  s_tallyN  = 0;

MeshUi::Rect s_row = { 0, 0, 0, 0 };   // SHARE WIFI
} // namespace

void uiSquadUpdateInit(TFT_eSPI& t) {
    s_sent   = false;
    s_tallyN = 0;
    // Sharing defaults to on once the scan finds something to share -- the
    // point of the row is the six boards on one desk, and they are on one
    // network. Off until then: there is nothing to be on about yet.
    s_share    = false;
    s_shareSet = false;
    s_shareIdx = -1;
    s_scanDone = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

bool uiSquadUpdateShareWifi() { return s_share && s_shareIdx >= 0; }
void uiSquadUpdateToggleShare() { if (s_shareIdx >= 0) { s_share = !s_share; s_shareSet = true; } }
int8_t uiSquadUpdateShareIndex() { return s_shareIdx; }

void uiSquadUpdateSent(bool ok, uint32_t now) {
    if (!ok) return;
    s_sent   = true;
    s_sentAt = now;
    s_tallyN = 0;
}

void uiSquadUpdateReported(const char* name) {
    if (!name || !name[0]) name = "SOMEONE";
    for (uint8_t i = 0; i < s_tallyN; i++)
        if (!strcmp(s_tally[i], name)) return;
    if (s_tallyN >= TALLY_N) return;
    snprintf(s_tally[s_tallyN], sizeof s_tally[0], "%s", name);
    s_tallyN++;
}

// The strongest saved network the scan can see, preferring the one marked
// USE when it is among them -- the same order the boot check joins in, so
// what a board shares is what a board would use.
static void pickShareNetwork(const DetectionEngine& eng) {
    s_scanDone = eng.rawWifiScanDone();
    if (!s_scanDone) { s_shareIdx = -1; return; }
    const uint8_t saved = OtaWifi::savedCount();
    const uint8_t use   = OtaWifi::savedUse();
    int8_t best = -1;
    int8_t bestRssi = -127;
    for (uint8_t i = 0; i < eng.rawWifiCount(); i++) {
        const char* ssid = eng.rawWifiSsid(i);
        if (!ssid || !ssid[0]) continue;
        for (uint8_t k = 0; k < saved; k++) {
            if (strcmp(OtaWifi::savedSsidAt(k), ssid) != 0) continue;
            if (k == use) { s_shareIdx = (int8_t)k; return; }
            const int8_t r = eng.rawWifiRssi(i);
            if (best < 0 || r > bestRssi) { best = (int8_t)k; bestRssi = r; }
        }
    }
    s_shareIdx = best;
}

void uiSquadUpdateTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    pickShareNetwork(eng);
    if (s_shareIdx < 0)        s_share = false;   // nothing to share: the row cannot be on
    else if (!s_shareSet)      s_share = true;    // the scan found one: on, until said otherwise
    const int w = t.width(), top = MeshUi::headH(), floor = MeshUi::bar(t, 0, 1).y - 5;
    const bool tiny = Theme::compact();
    MeshUi::page(t, now, top);
    MeshUi::header(t, "UPDATE SQUAD", nullptr, Theme::BI_SQUAD);
    char buf[80];
    int y = top + (tiny ? 3 : 7);
    s_row = { 0, 0, 0, 0 };
    MeshUi::textOn(t);

    if (!s_sent) {
        snprintf(buf, sizeof buf, "Asks every board in range that has your phrase to update to %s.", OtaCore::runningVersion());
        y = MeshUi::words(t, w / 2, y, w - 16, buf, Theme::WHITE, 3) + (tiny ? 2 : 6);
        // SHARE WIFI: one row, with the switch from Settings at the end of it.
        const bool can = s_shareIdx >= 0;
        const int rh = tiny ? 17 : Theme::large() ? 48 : 34;
        s_row = { 4, (int16_t)y, (int16_t)(w - 8), (int16_t)rh };
        MeshUi::key(t, 4, y, w - 8, rh, "");
        if (!tiny) Theme::picture(t, Theme::BI_WIFI, 14, y + (rh - 14) / 2, 1, can ? Theme::VAPOR_YELLOW : MeshUi::face(150));
        t.setTextFont(1); t.setTextSize(tiny ? 1 : 2);
        t.setTextColor(can ? Theme::WHITE : MeshUi::face(170));
        t.setCursor(tiny ? 10 : 36, y + (rh - t.fontHeight()) / 2 + 1);
        t.print("SHARE WIFI");
        if (can) uiSettingsSwitch(t, w - 12, y + rh / 2, s_share, Theme::GREEN, MeshUi::face());
        t.setTextSize(1);
        MeshUi::textOn(t);
        if (can) {
            char pv[40];
            snprintf(buf, sizeof buf, "%s, used once and forgotten.", Privacy::name(OtaWifi::savedSsidAt((uint8_t)s_shareIdx), pv, sizeof pv));
        } else
            // The whole point of the scan: a board away from home would
            // otherwise hand out the password to a network nobody here can
            // see, and the boards it told could never act on it.
            snprintf(buf, sizeof buf, "%s", !s_scanDone ? "Looking for a network to share..." : !OtaWifi::hasSaved() ? "No network saved here to share."
                                                                                              : "None of your networks are in range.");
        y = MeshUi::words(t, w / 2, y + rh + (tiny ? 2 : 5), w - 16, buf, Theme::CYAN, 2);
        if (!tiny) y = MeshUi::words(t, w / 2, y, w - 16, "Boards with their own WiFi use that.", Theme::W95_LIGHT, 2);
        const float k = std::min((floor - y - 4) / 66.0f, 2.4f);
        if (k > 0.6f && !Settings::serious()) MeshUi::stand(t, nullptr, w / 2, floor, now, k);
    } else {
        const uint32_t left = (now - s_sentAt < 60000u) ? (60000u - (now - s_sentAt)) / 1000u : 0;
        if (left) snprintf(buf, sizeof buf, "Sent. On the air for %lu s more.", (unsigned long)left);
        else      snprintf(buf, sizeof buf, "Sent. Boards report back here.");
        y = MeshUi::words(t, w / 2, y, w - 16, buf, Theme::WHITE, 2);
        y = MeshUi::words(t, w / 2, y, w - 16, "Each one updates and says so. A minute or two each.", Theme::CYAN, 2) + (tiny ? 2 : 6);
        if (!s_tallyN) MeshUi::words(t, w / 2, y + 4, w - 16, "Nobody yet.", Theme::VAPOR_YELLOW, 1);
        const int kh = tiny ? 14 : Theme::large() ? 38 : 26, kw = (w - 12) / 2;
        for (uint8_t i = 0; i < s_tallyN && y + i / 2 * (kh + 4) + kh <= floor; i++) {
            const int kx = 4 + (i & 1) * (kw + 4), ky = y + i / 2 * (kh + 4);
            MeshUi::key(t, kx, ky, kw, kh, s_tally[i], false, Theme::GREEN, 2, tiny ? 0 : 20);
            if (!tiny) Theme::picture(t, Theme::BI_CHECK, kx + 8, ky + (kh - 14) / 2, 1, Theme::GREEN);
        }
    }
    t.setTextFont(1);
    MeshUi::button(t, MeshUi::bar(t, 0, s_sent ? 1 : 2), "[ BACK ]");
    if (!s_sent) MeshUi::button(t, MeshUi::bar(t, 1, 2), "[ SEND ]");
}

SquadUpdateHit uiSquadUpdateHit(TFT_eSPI& t, int x, int y) {
    if (MeshUi::bar(t, 0, s_sent ? 1 : 2).has(x, y)) return SquadUpdateHit::BACK;
    if (s_sent) return SquadUpdateHit::NONE;
    if (s_row.has(x, y)) return SquadUpdateHit::SHARE;
    if (MeshUi::bar(t, 1, 2).has(x, y)) return SquadUpdateHit::SEND;
    return SquadUpdateHit::NONE;
}
#endif // SQUACH_MESH
