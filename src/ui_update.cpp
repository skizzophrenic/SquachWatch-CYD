// SquachWatch-CYD — the UPDATE FIRMWARE screen. See include/ui_update.h.
#include "ui_update.h"
#include "ota_core.h"
#include "ota_ble.h"
#include "ota_wifi.h"
#include "ota_move.h"
#include "theme.h"
#include "privacy.h"
#include "mesh_ui.h"
#include "ui_ask.h"
#include "ui_wifinets.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

// This board's own flasher link, squachwatch.com/?board=<env>, as a QR code
// made by tools/boards.py qr. The emulator has no SQW_ENV: it shows the link
// for the board it is pretending to be.
#if defined(SQW_ENV)
#define SQW_QR_ENV SQW_ENV
#elif defined(TDECK_PLUS)
#define SQW_QR_ENV "tdeck-plus"
#elif defined(TWATCH_S3)
#define SQW_QR_ENV "twatch-s3"
#else
#define SQW_QR_ENV "cyd-fast"
#endif
#include "board_qr.h"

namespace {
using MeshUi::Rect;

bool s_askSwitch = false;
bool s_showQr    = false;
int  s_pickTop   = 0;      // the first network drawn

int lineH(TFT_eSPI& t) { return t.fontHeight() + 2; }

void centred(TFT_eSPI& t, int y, uint16_t c, const char* s) {
    t.setTextColor(c, Theme::BG);
    t.setCursor((t.width() - t.textWidth(s)) / 2, y);
    t.print(s);
}

// The buttons along the bottom: drawn and hit from the one list of them.
struct Btns { const char* s[3]; UpdateHit hit[3]; uint8_t n; };
void drawBtns(TFT_eSPI& t, const Btns& b) {
    for (uint8_t i = 0; i < b.n; i++) MeshUi::button(t, MeshUi::bar(t, i, b.n), b.s[i]);
}
UpdateHit btnAt(TFT_eSPI& t, const Btns& b, int x, int y) {
    for (uint8_t i = 0; i < b.n; i++) if (MeshUi::bar(t, i, b.n).has(x, y)) return b.hit[i];
    return UpdateHit::NONE;
}
const Btns ONLY_CANCEL = { { "CANCEL" }, { UpdateHit::CANCEL }, 1 };

// What is happening, across the top of a page that has one thing to say.
// Returns the y under it.
int headline(TFT_eSPI& t, const char* s, uint16_t col) {
    const int y = MeshUi::headH() + (Theme::compact() ? 2 : 5), h = Theme::compact() ? 14 : Theme::large() ? 36 : 26;
    MeshUi::key(t, 4, y, t.width() - 8, h, s, false, col, 2);
    return y + h + (Theme::compact() ? 3 : 8);
}
// Centred words, a size down if they would not end above `end`. Returns the
// y under them.
int say(TFT_eSPI& t, int y, int end, const char* s, uint16_t col, int w = 0) {
    char r[6][48];
    if (!w) w = t.width() - 20;
    MeshUi::textOn(t);
    if (y + Theme::wrapText(t, s, std::min(w, 47 * (int)t.textWidth("M")), r, 6) * t.fontHeight() > end) t.setTextFont(1);
    y = MeshUi::words(t, t.width() / 2, y, w, s, col, 6);
    t.setTextFont(1);
    return y + (Theme::compact() ? 2 : 5);
}
int footOf(TFT_eSPI& t) { return MeshUi::bar(t, 0, 1).y - 3; }

// ---- the menu -----------------------------------------------------------------

struct Item { UpdateHit hit; const char* title; const char* sub; uint8_t pic; uint16_t col; };
uint8_t items(Item* it) {
    static char go[32];
    uint8_t n = 0;
#if !defined(STICKS3)   // the StickS3 has no way to type a WiFi password: Bluetooth only
    it[n++] = { UpdateHit::WIFI_START, "UPDATE OVER WIFI", "Gets the latest by itself", Theme::BI_WIFI, Theme::CYAN };
#endif
    if (OtaBle::available())
        it[n++] = { UpdateHit::BT_START, "UPDATE OVER BLUETOOTH", "From a browser close by", Theme::BI_BLE, Theme::CYAN };
#if SQUACH_MESH
    it[n++] = { UpdateHit::SQUAD_START, "UPDATE SQUAD", "Nudge every board in range", Theme::BI_SQUAD, Theme::VAPOR_PINK };
#endif
    if (OtaCore::otherVersion()) {
        snprintf(go, sizeof go, "GO BACK TO %.20s", OtaCore::otherVersion());
        it[n++] = { UpdateHit::SWITCH, go, "Still on board. No download", Theme::BI_BACK, Theme::VAPOR_YELLOW };
    }
    return n;
}
MeshUi::List menuList(TFT_eSPI& t, uint8_t n) { int top = 0; return MeshUi::list(t, n, top, !Theme::compact()); }
Btns menuBtns() {
    Btns b = { { "< BACK", "USB LINK" }, { UpdateHit::BACK, UpdateHit::QR_SHOW }, 2 };
    if (!boardQr().n) b.n = 1;
    return b;
}

void drawMenu(TFT_eSPI& t) {
    Item it[4];
    const uint8_t n = items(it);
    const MeshUi::List l = menuList(t, n);
    for (uint8_t i = 0; i < n; i++)
        MeshUi::card(t, MeshUi::rowOf(l, i), it[i].title, Theme::compact() ? nullptr : it[i].sub, Theme::W95_LIGHT, it[i].pic, it[i].col);
    drawBtns(t, menuBtns());
}

// USB LINK: the code, as big as the screen allows, on a white card with the
// quiet zone a phone needs, and the link spelled out under it for anyone
// typing it instead. A tap anywhere closes it.
void drawQrPanel(TFT_eSPI& t) {
    const BoardQr q = boardQr();
    if (!q.n) return;
    const int w = t.width(), h = t.height();
    t.fillRect(0, 0, w, h, Theme::BG);
    const int lh = lineH(t);
    const int top = 4 + lh + 4, bottom = h - 2 * lh - 8;
    const int quiet = 3;
    int sc = (bottom - top) / (q.n + 2 * quiet);
    const int scw = (w - 16) / (q.n + 2 * quiet);
    if (scw < sc) sc = scw;
    if (sc < 1) sc = 1;
    const int side = (q.n + 2 * quiet) * sc;
    const int x0 = (w - side) / 2, y0 = top + (bottom - top - side) / 2;
    centred(t, 4, Theme::VAPOR_PINK, "INSTALL OVER USB");
    t.fillRect(x0, y0, side, side, 0xFFFF);
    const int rowBytes = (q.n + 7) / 8;
    for (int yy = 0; yy < q.n; yy++) {
        const uint8_t* row = q.bits + yy * rowBytes;
        for (int xx = 0; xx < q.n; xx++)
            if (row[xx >> 3] & (0x80 >> (xx & 7)))
                t.fillRect(x0 + (quiet + xx) * sc, y0 + (quiet + yy) * sc, sc, sc, 0x0000);
    }
    const char* link = q.url;
    if (!strncmp(link, "https://", 8)) link += 8;
    if (t.textWidth(link) > w - 8) link = strchr(link, '=') ? strchr(link, '=') + 1 : link;
    centred(t, h - 2 * lh - 4, Theme::WHITE, link);
    centred(t, h - lh - 2, Theme::CYAN, "TAP TO CLOSE");
}

Ask::Q switchQ() {
    static char head[40];
    snprintf(head, sizeof head, "GO BACK TO %.20s?", OtaCore::otherVersion() ? OtaCore::otherVersion() : "");
    return { head, "+restart into the other version\n-change your settings", "SWITCH", "STAY HERE", false };
}

// ---- shared progress screens --------------------------------------------------

struct Prog { Rect box; int barH, size; };
Prog progAt(TFT_eSPI& t) {
    Prog p;
    p.barH = Theme::compact() ? 10 : Theme::large() ? 22 : 16;
    p.size = Theme::compact() ? 1 : Theme::large() ? 4 : 3;
    const int y = MeshUi::headH() + (Theme::compact() ? 2 + 14 + 3 : Theme::large() ? 5 + 36 + 8 : 5 + 26 + 8);
    p.box = { 4, (int16_t)y, (int16_t)(t.width() - 8), (int16_t)(p.barH + 8 * p.size + (Theme::compact() ? 10 : 22)) };
    return p;
}
// The bar and the numbers under it, painted over whatever is there: each on
// its own background, and the end of a longer number wiped after a shorter
// one, so nothing has to be cleared first.
void progressLive(TFT_eSPI& t, uint32_t got, uint32_t total, uint8_t pct) {
    const Prog p = progAt(t);
    const uint16_t bg = MeshUi::face();
    const int m = Theme::compact() ? 4 : 8, x = p.box.x + m, w = p.box.w - 2 * m, y = p.box.y + m, fill = (w - 4) * pct / 100;
    t.fillRect(x + 2, y + 2, fill, p.barH - 4, Theme::CYAN);
    t.fillRect(x + 2 + fill, y + 2, w - 4 - fill, p.barH - 4, Theme::BG);
    char b[40];
    const int ny = y + p.barH + (Theme::compact() ? 3 : 7);
    t.setTextWrap(false);
    t.setTextFont(1); t.setTextSize(p.size);
    snprintf(b, sizeof b, "%3u%%", (unsigned)pct);
    t.setTextColor(Theme::WHITE, bg);
    t.setCursor(x, ny); t.print(b);
    const int kx = x + 4 * 6 * p.size + 10;
    t.setTextSize(1);
    MeshUi::textOn(t, 8 * p.size);
    snprintf(b, sizeof b, "%lu of %lu KB", (unsigned long)(got / 1024), (unsigned long)(total / 1024));
    const int ky = ny + (8 * p.size - t.fontHeight()) / 2;
    t.setTextColor(Theme::W95_LIGHT, bg);
    t.setCursor(kx, ky); t.print(b);
    const int ex = kx + t.textWidth(b);
    if (ex < x + w) t.fillRect(ex, ky, x + w - ex, t.fontHeight(), bg);
    t.setTextFont(1);
}

void drawProgress(TFT_eSPI& t, const char* head, uint32_t got, uint32_t total, uint8_t pct, const char* note) {
    headline(t, head, Theme::CYAN);
    const Prog p = progAt(t);
    const int m = Theme::compact() ? 4 : 8;
    t.fillRoundRect(p.box.x, p.box.y, p.box.w, p.box.h, 6, MeshUi::face());
    t.fillRoundRect(p.box.x + m, p.box.y + m, p.box.w - 2 * m, p.barH, 3, Theme::BG);
    progressLive(t, got, total, pct);
    say(t, p.box.y + p.box.h + (Theme::compact() ? 3 : 8), footOf(t), note, Theme::WHITE);
    drawBtns(t, ONLY_CANCEL);
}

void drawFinishing(TFT_eSPI& t, const char* head, uint16_t c, bool restarting) {
    int y = headline(t, head, c);
    if (!restarting) { say(t, y, t.height(), "Nearly there. Leave it plugged in.", Theme::WHITE); return; }
    y = say(t, y, t.height(), "Restarting now.", Theme::WHITE);
    say(t, y, t.height(), "When it comes back, leave it on for 30 seconds so it can confirm the new version.", Theme::AMBER);
}

// ---- Bluetooth ----------------------------------------------------------------

void drawBtWaiting(TFT_eSPI& t, bool connected) {
    int y = headline(t, !connected ? "WAITING FOR A BROWSER" : OtaBle::codeAccepted() ? "GETTING READY" : "TYPE THE CODE",
                     connected ? Theme::GREEN : Theme::AMBER);
    char code[16];
    const uint32_t c = OtaBle::pairingCode();
    snprintf(code, sizeof code, "%03lu %03lu", (unsigned long)(c / 1000), (unsigned long)(c % 1000));
    const int foot = footOf(t), kh = Theme::compact() ? 22 : Theme::large() ? 60 : 42, ky = foot - kh - 2;
    y = say(t, y, ky, "On a computer or Android phone, open", Theme::WHITE) - (Theme::compact() ? 2 : 5);
    y = say(t, y, ky, "squachwatch.com/update", Theme::CYAN);
    char pick[64];
    snprintf(pick, sizeof pick, "Press CONNECT, pick %.24s and type this code:", OtaBle::deviceName());
    say(t, y, ky, pick, Theme::WHITE);
    MeshUi::key(t, 4, ky, t.width() - 8, kh, code, false, Theme::VAPOR_PINK, 5);
    drawBtns(t, ONLY_CANCEL);
}

const Btns FAILED_AGAIN = { { "DONE", "TRY AGAIN" }, { UpdateHit::OK, UpdateHit::TRY_AGAIN }, 2 };
const Btns FAILED_OK    = { { "OK" }, { UpdateHit::OK }, 1 };
void drawFailed(TFT_eSPI& t, const char* words, bool canRetry) {
    say(t, headline(t, "UPDATE STOPPED", Theme::VAPOR_PINK), footOf(t), words, Theme::WHITE);
    drawBtns(t, canRetry ? FAILED_AGAIN : FAILED_OK);
}

void drawBt(TFT_eSPI& t) {
    switch (OtaBle::state()) {
        case OtaBle::State::WAITING:   drawBtWaiting(t, false); break;
        case OtaBle::State::CONNECTED: drawBtWaiting(t, true);  break;
        case OtaBle::State::RECEIVING:
            drawProgress(t, "INSTALLING UPDATE", OtaBle::bytesReceived(), OtaBle::bytesExpected(),
                         OtaBle::percent(), "Keep it plugged in and close by, and leave the browser tab open. Alerts pause until it restarts.");
            break;
        case OtaBle::State::VERIFYING: drawFinishing(t, "CHECKING SIGNATURE", Theme::AMBER, false); break;
        case OtaBle::State::DONE:      drawFinishing(t, "UPDATE INSTALLED", Theme::GREEN, true); break;
        case OtaBle::State::FAILED:    drawFailed(t, OtaBle::failureText(), false); break;
        default: break;
    }
}

// ---- WiFi ---------------------------------------------------------------------

MeshUi::List pickList(TFT_eSPI& t) { return MeshUi::list(t, OtaWifi::netCount(), s_pickTop, false); }
Btns pickBtns(const MeshUi::List& l) {
    Btns b = { { "CANCEL", "RESCAN", "MORE" }, { UpdateHit::CANCEL, UpdateHit::RESCAN, UpdateHit::MORE }, 3 };
    if (l.n <= l.fit) b.n = 2;
    return b;
}
void drawPick(TFT_eSPI& t) {
    const MeshUi::List l = pickList(t);
    if (!l.n) say(t, headline(t, "NOTHING FOUND", Theme::AMBER), footOf(t), "Move closer to the router and press RESCAN.", Theme::WHITE);
    for (int i = l.first; i < l.n && i < l.first + l.fit; i++)
        if (const OtaWifi::Net* net = OtaWifi::net((uint8_t)i)) uiWifiCard(t, MeshUi::rowOf(l, i), net->ssid, net->open, net->rssi);
    MeshUi::scrollbar(t, l);
    drawBtns(t, pickBtns(l));
}

// The WiFi move's warnings (ota_move.h). Before: what is about to happen and
// the one moment not to pull the plug. During that moment: the whole screen.
void drawMoveReady(TFT_eSPI& t) {
    char head[40];
    snprintf(head, sizeof head, "%.16s + MORE ROOM", OtaWifi::latestVersion());
    const int foot = footOf(t);
    int y = headline(t, head, Theme::VAPOR_PINK);
    y = say(t, y, y + (foot - y) * 2 / 5, OtaMove::downloadsAfter()
        ? "This moves the board to a roomier layout. About 3 minutes. Settings stay."
        : "This moves the board to a roomier layout. About a minute. Settings stay.", Theme::WHITE);
    t.fillRoundRect(4, y, t.width() - 8, foot - y, 6, Theme::BG);
    t.drawRoundRect(4, y, t.width() - 8, foot - y, 6, Theme::RED);
    say(t, y + 5, foot - 3, "KEEP IT PLUGGED IN. For a tenth of a second it rewrites its storage map. "
                            "Losing power at that exact moment means a USB reinstall at squachwatch.com.", Theme::AMBER, t.width() - 28);
}

void drawMoveMap(TFT_eSPI& t) {
    const int w = t.width(), h = t.height(), sz = w >= 480 ? 3 : 2;
    t.fillScreen(Theme::RED);
    t.setTextColor(Theme::WHITE, Theme::RED);
    // centred by hand: 6 px a character at size 1, as everywhere else here
    auto centre = [&](const char* s, int size, int y) {
        t.setTextSize(size);
        t.setCursor(w / 2 - (int)strlen(s) * 6 * size / 2, y);
        t.print(s);
    };
    centre("DO NOT UNPLUG", sz + 1, h / 2 - 12 * (sz + 1));
    centre("Rewriting the storage map", sz - 1 > 0 ? sz - 1 : 1, h / 2 + 12 * sz);
    t.setTextSize(1);
}

Btns readyBtns() {
    return { { "CANCEL", OtaWifi::moving() ? "MOVE + UPDATE" : OtaWifi::upToDate() ? "REINSTALL" : "INSTALL" },
             { UpdateHit::CANCEL, UpdateHit::INSTALL }, 2 };
}
void drawReady(TFT_eSPI& t) {
    if (OtaWifi::moving()) drawMoveReady(t);
    else {
        const bool same = OtaWifi::upToDate();
        int y = headline(t, same ? "YOU'RE UP TO DATE" : "UPDATE AVAILABLE", same ? Theme::GREEN : Theme::VAPOR_YELLOW);
        const int w = (t.width() - 12) / 2, h = Theme::compact() ? 24 : Theme::large() ? 62 : 44;
        MeshUi::tile(t, { 4, (int16_t)y, (int16_t)w, (int16_t)h }, OtaWifi::latestVersion(), "LATEST", same ? Theme::GREEN : Theme::VAPOR_YELLOW);
        MeshUi::tile(t, { (int16_t)(8 + w), (int16_t)y, (int16_t)w, (int16_t)h }, OtaCore::runningVersion(), "RUNNING", Theme::WHITE);
        y += h + (Theme::compact() ? 3 : 8);
        // What the art packs did on the way here (art_packs.h), on boards that have them.
        if (OtaWifi::packsNote()[0]) {
            char b[56];
            snprintf(b, sizeof b, "Art packs: %s", OtaWifi::packsNote());
            y = say(t, y, footOf(t), b, Theme::CYAN);
        }
        say(t, y, footOf(t), "Alerts and Bluetooth stay off until the board restarts.", Theme::WHITE);
    }
    drawBtns(t, readyBtns());
}

void drawWifi(TFT_eSPI& t) {
    char b[48];
    auto wait = [&](const char* head, const char* note) {
        say(t, headline(t, head, Theme::AMBER), footOf(t), note, Theme::WHITE);
        drawBtns(t, ONLY_CANCEL);
    };
    switch (OtaWifi::state()) {
        case OtaWifi::State::SCANNING: wait("LOOKING FOR WIFI", "A few seconds."); break;
        case OtaWifi::State::PICK:     drawPick(t); break;
        case OtaWifi::State::CONNECTING: {
            char pv[40];
            snprintf(b, sizeof b, "JOINING %.32s", Privacy::name(OtaWifi::network(), pv, sizeof pv));
            wait(b, "Alerts and Bluetooth are off until the board restarts, to make room for the download.");
            break;
        }
        case OtaWifi::State::CHECKING: wait("CHECKING FOR UPDATES", "Asking what the latest one is."); break;
        case OtaWifi::State::PACKS:
            if (!OtaWifi::bytesExpected()) wait("CHECKING ART PACKS", "The art on the SD card.");
            else {
                snprintf(b, sizeof b, "GETTING %.24s", OtaWifi::packsName());
                drawProgress(t, b, OtaWifi::bytesReceived(), OtaWifi::bytesExpected(),
                             OtaWifi::percent(), "Art for the SD card. Nothing on the board changes until it is all in.");
            }
            break;
        case OtaWifi::State::READY:
            drawReady(t);
            break;
        case OtaWifi::State::DOWNLOADING:
            drawProgress(t, OtaWifi::moving() ? "GETTING THE UPDATER" : "DOWNLOADING UPDATE",
                         OtaWifi::bytesReceived(), OtaWifi::bytesExpected(), OtaWifi::percent(),
                         OtaWifi::refreshing() ? "The updater first, once. SquachWatch itself is not touched."
                         : OtaWifi::moving() ? "Keep it plugged in. Nothing on the board has changed yet."
                                             : "Keep it plugged in and near your WiFi. Alerts pause until it restarts.");
            break;
        case OtaWifi::State::VERIFYING:
            if (OtaMove::phase() == OtaMove::Phase::MAP) drawMoveMap(t);
            else drawFinishing(t, "CHECKING SIGNATURE", Theme::AMBER, false);
            break;
        case OtaWifi::State::DONE:      drawFinishing(t, OtaWifi::moving() ? "MOVED. RESTARTING"
                                                      : OtaCore::updaterLayout() ? "RESTARTING TO UPDATE" : "UPDATE INSTALLED",
                                                      Theme::GREEN, true); break;
        case OtaWifi::State::FAILED:    drawFailed(t, OtaWifi::failureText(), OtaWifi::canTryAgain()); break;
        default: break;
    }
}

}  // namespace

void uiUpdateInit(TFT_eSPI& t) {
    OtaCore::refreshOther();
    s_askSwitch = false;
    s_showQr = false;
    s_pickTop = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiUpdateAskSwitch(bool ask) { s_askSwitch = ask; }
void uiUpdateShowQr(bool show)   { s_showQr = show && boardQr().n; }
void uiUpdateMore(TFT_eSPI& t)   { MeshUi::more(pickList(t), s_pickTop); }
uint8_t uiUpdatePanels()         { return (uint8_t)((s_askSwitch ? 1 : 0) | (s_showQr ? 2 : 0) | (s_pickTop << 2)); }

void uiUpdateTick(TFT_eSPI& t, uint32_t now, bool full) {
    t.setTextWrap(false);
    if (!full) {
        if (OtaWifi::state() == OtaWifi::State::DOWNLOADING ||
            (OtaWifi::state() == OtaWifi::State::PACKS && OtaWifi::bytesExpected()))
            progressLive(t, OtaWifi::bytesReceived(), OtaWifi::bytesExpected(), OtaWifi::percent());
        else if (OtaBle::state() == OtaBle::State::RECEIVING)
            progressLive(t, OtaBle::bytesReceived(), OtaBle::bytesExpected(), OtaBle::percent());
        return;
    }
    const bool wifiOn = OtaWifi::state() != OtaWifi::State::OFF;
    const bool btOn   = OtaBle::state()  != OtaBle::State::OFF;
    if (!wifiOn && !btOn && !OtaCore::restartPending() && s_showQr) {
        Theme::bodyFontOn(t);
        drawQrPanel(t);
        Theme::bodyFontOff(t);
        return;
    }
    // The floor moves for the menu alone: once a radio is up for the
    // download, every byte and every frame belongs to that.
    MeshUi::page(t, wifiOn || btOn ? 0 : now, MeshUi::headH());
    const bool pick = OtaWifi::state() == OtaWifi::State::PICK;
    MeshUi::header(t, pick ? "PICK YOUR WIFI" : "UPDATE", pick ? nullptr : OtaCore::runningVersion(), btOn ? Theme::BI_BLE : Theme::BI_WIFI);

    const bool busyInstalling = (wifiOn && OtaWifi::state() >= OtaWifi::State::VERIFYING &&
                                 OtaWifi::state() != OtaWifi::State::FAILED) ||
                                (btOn && OtaBle::state() == OtaBle::State::DONE);
    if (OtaCore::restartPending() && !busyInstalling)
        say(t, headline(t, "RESTARTING", Theme::GREEN), t.height(),
            OtaCore::otherVersion() && !wifiOn && !btOn
                ? "Switching to the other version. Leave it on for 30 seconds after it comes back."
                : "Alerts and Bluetooth come back after the restart.", Theme::WHITE);
    else if (wifiOn) drawWifi(t);
    else if (btOn)   drawBt(t);
    else {
        drawMenu(t);
        if (s_askSwitch) {
            Theme::dimRegion(t, 0, 0, t.width(), t.height(), 140);
            Ask::draw(t, switchQ());
        }
    }
    t.setTextFont(1); t.setTextSize(1);
}

UpdateHit uiUpdateHitTest(TFT_eSPI& t, int x, int y, int* netIndex) {
    if (OtaCore::restartPending()) return UpdateHit::NONE;
    switch (OtaWifi::state()) {
        case OtaWifi::State::OFF: break;
        case OtaWifi::State::PICK: {
            const MeshUi::List l = pickList(t);
            const int i = MeshUi::rowAt(l, x, y);
            if (i >= 0) { if (netIndex) *netIndex = i; return UpdateHit::NETWORK; }
            return btnAt(t, pickBtns(l), x, y);
        }
        case OtaWifi::State::READY:  return btnAt(t, readyBtns(), x, y);
        case OtaWifi::State::FAILED: return btnAt(t, OtaWifi::canTryAgain() ? FAILED_AGAIN : FAILED_OK, x, y);
        case OtaWifi::State::SCANNING:
        case OtaWifi::State::CONNECTING:
        case OtaWifi::State::CHECKING:
        case OtaWifi::State::PACKS:
        case OtaWifi::State::DOWNLOADING: return btnAt(t, ONLY_CANCEL, x, y);
        default: return UpdateHit::NONE;
    }
    switch (OtaBle::state()) {
        case OtaBle::State::OFF: {
            if (s_showQr) return UpdateHit::QR_CLOSE;
            if (s_askSwitch) {
                const Ask::Tap a = Ask::hit(x, y, true);
                return a == Ask::Tap::YES ? UpdateHit::SWITCH_CONFIRM : a == Ask::Tap::NO ? UpdateHit::SWITCH_CANCEL : UpdateHit::NONE;
            }
            Item it[4];
            const int i = MeshUi::rowAt(menuList(t, items(it)), x, y);
            return i >= 0 ? it[i].hit : btnAt(t, menuBtns(), x, y);
        }
        case OtaBle::State::WAITING:
        case OtaBle::State::CONNECTED:
        case OtaBle::State::RECEIVING: return btnAt(t, ONLY_CANCEL, x, y);
        case OtaBle::State::FAILED:    return btnAt(t, FAILED_OK, x, y);
        default: return UpdateHit::NONE;
    }
}
