// SquachWatch-CYD — manual raw BLE/WiFi scanner screen implementation
//
// One press of SCAN listens to Bluetooth, then WiFi, on a radar with him in
// the middle of it, and then lists what it heard by how near it is.
// SERIOUS MODE keeps its own: one radio at a time, in the two plain windows
// further down (SCAN.LOG while it listens, RESULTS.LOG after).
#include "ui_rawscan.h"
#include "extra_backgrounds.h"   // WATERFALL, SERVER ROOM, ARCADE, PIPES
#include "list_ui.h"
#include "theme.h"
#include "privacy.h"
#include "squachy.h"
#include "serious.h"
#include "settings.h"
#include "ignore_list.h"
#include "card_text.h"
#include <Arduino.h>

// Shared by every layout here, so none can drift apart.
static const int RS_TITLE_BOTTOM = 16;
static int g_foot = 0;            // rows the caller keeps for a strip over the buttons (SERIOUS MODE)
void uiRawScanSetFoot(int px) { g_foot = px; }

// The list, and where it was drawn: what the finger and the keys go by.
static ListScroll s_list;
static ListTouch  s_touch;
static int        s_listY = 0, s_listX0 = 0, s_listX1 = 0;
static bool       s_listUp = false;      // the list is what is on the screen

// The bottom buttons, as last drawn.
enum : uint8_t { B_BACK, B_PREV, B_NEXT, B_MAP, B_AGAIN, B_SWITCH };
static uint8_t s_act[5], s_barN = 0;
static void drawBar(TFT_eSPI& t, uint8_t third, const char* thirdWord, bool again) {
    const char* lab[5]; char pg[14]; uint8_t n = 0;
    s_act[n] = B_BACK; lab[n++] = "BACK";
    if (s_listUp) {
        const uint8_t at = n;
        n = listPageButtons(s_list, t.width(), lab, n, (uint8_t)(2 + again), pg, sizeof pg, !again || t.width() >= 300);
        for (uint8_t i = at; i < n; i++) s_act[i] = i + 1 < n ? B_PREV : B_NEXT;
    }
    if (again)     { s_act[n] = B_AGAIN; lab[n++] = "AGAIN"; }
    if (thirdWord) { s_act[n] = third; lab[n++] = thirdWord; }   // last: LIST comes up under the finger that pressed MAP
    s_barN = n;
    Theme::drawStrip(t, lab, n);
}
uint8_t uiRawScanButtons() { return s_barN; }

// Tracked across ticks so uiRawScanTick can fire Squachy's reactions
// on the actual moment they happen (a new BLE device appearing, the
// scan finishing) instead of every single frame.
static uint8_t g_lastBleCount = 0;
static bool    g_reportedDone = false;

static void feedReset();   // the scan's clock and arrivals, further down

void uiRawScanInit(TFT_eSPI& t, bool isBle) {
    (void)isBle;
    s_list = ListScroll();
    s_touch.forget();
    s_listUp = false;
    g_lastBleCount = 0;
    g_reportedDone = false;
    feedReset();
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    Squachy::scanReaction(Squachy::ScanMoment::STARTED);
}

void uiRawScanResume(TFT_eSPI& t) {
    s_touch.forget();
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiRawScanScroll(int delta) { s_list.step(delta); }

int uiRawScanRowAt(int x, int y) {
    return s_listUp && x >= s_listX0 && x < s_listX1 ? s_list.rowAt(y - s_listY) : -1;
}

// ---- The wait: SCAN.LOG ------------------------------------------------------
// SERIOUS MODE's screen while a scan listens: a log window that prints each
// device as it is heard. The colors and the icons are the new screens' too. Picked
// from the Live Feed lab as pass C5 (2026-11-22): a green screen with
// scanlines, a status strip, each address unscrambling before its name types
// in, kind icons, TRACKER / HUNT / WATCH flags, a side panel (the loudest
// three and how many came in each second; for WiFi, the 13 channels), and a
// SCAN COMPLETE card held for a moment before the list opens.
//
// BLE: devices arrive live (rawBleCount grows). WiFi: the radio listens
// 150 ms per channel in order and names nothing until the end, so the
// channel shown while it runs is reckoned from the clock, and the networks
// are typed in one after another once it is done.
namespace feed {
// The phosphor, as RGB565 that lands on a green level on the 8-bit frames.
static uint16_t STRIPE = 0x0943;   // #0b2a1b, every other row of the window
static uint16_t STRIP  = 0x09C4;   // #0f3a25, the status strip and rules
static uint16_t TEXT   = 0xCFFB;   // #c8ffd9
static uint16_t ON     = 0x37F3;   // #33ff99
static uint16_t LABEL  = 0x1CEB;   // #1f9e5f
static uint16_t DIM    = 0x1348;   // #146b40
static uint16_t HOT    = 0xFD80;   // #ffb000, loud, and trackers
static uint16_t BLUE   = 0x7EBF;   // #7fd4ff, phones, WATCH
static uint16_t ROSE   = 0xFC5B;   // #ff8adf, audio

#if SQW_SERIOUS
// SERIOUS MODE wears the theme's plain colours; green otherwise.
static void ink() {
    static const uint16_t G[9] = { 0x0943, 0x09C4, 0xCFFB, 0x37F3, 0x1CEB, 0x1348, 0xFD80, 0x7EBF, 0xFC5B };
    const bool s = Settings::serious();
    STRIPE = s ? Theme::BG : G[0];          STRIP = s ? Theme::TASKBAR : G[1];     TEXT = s ? Theme::CYAN : G[2];
    ON     = s ? Theme::AMBER : G[3];       LABEL = s ? Theme::VAPOR_PINK : G[4];  DIM  = s ? Theme::PURPLE : G[5];
    HOT    = s ? Theme::RED : G[6];         BLUE  = s ? Theme::AMBER : G[7];       ROSE = s ? Theme::CYAN : G[8];
}
#endif

const uint32_t BLE_MS = 8000;     // RAW_BLE_SCAN_MS in detection.cpp
const uint32_t CH_MS  = 150;      // startRawWifiScan's dwell per channel
const uint32_t HOLD_MS = 1300;    // the SCAN COMPLETE card
const uint32_t NAME_AT = 750;     // a new line: 0.45 s of scramble, the address, then its name
const uint8_t  CAP = 32;

uint32_t startAt = 0, doneAt = 0, rxAt = 0;
uint8_t  known = 0;
uint32_t arrive[CAP];
int32_t  rssiSum = 0;

// 7x7 icons, a row a byte, bit 6 the left column.
const uint8_t I_AUD[7] = { 0x1C, 0x22, 0x41, 0x41, 0x63, 0x63, 0x00 };
const uint8_t I_PH[7]  = { 0x3E, 0x22, 0x22, 0x22, 0x22, 0x36, 0x3E };
const uint8_t I_TAG[7] = { 0x1C, 0x22, 0x49, 0x5D, 0x49, 0x22, 0x1C };
const uint8_t I_BT[7]  = { 0x08, 0x0C, 0x2A, 0x1C, 0x2A, 0x0C, 0x08 };
const uint8_t I_APL[7] = { 0x08, 0x10, 0x36, 0x7F, 0x7E, 0x7F, 0x36 };
const uint8_t I_NET[7] = { 0x3E, 0x41, 0x1C, 0x22, 0x08, 0x00, 0x08 };
const uint8_t I_UNK[7] = { 0x1C, 0x22, 0x04, 0x08, 0x08, 0x00, 0x08 };

void icon(TFT_eSPI& t, int x, int y, const uint8_t* rows, uint16_t c) {
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++)
            if (rows[j] & (0x40 >> i)) t.drawPixel(x + i, y + j, c);
}
void txt(TFT_eSPI& t, const char* s, int x, int y, uint16_t c) {
    t.setTextColor(c);
    t.setCursor(x, y);
    t.print(s);
}
void txtR(TFT_eSPI& t, const char* s, int xr, int y, uint16_t c) { txt(t, s, xr - t.textWidth(s), y, c); }
void txtC(TFT_eSPI& t, const char* s, int xc, int y, uint16_t c) { txt(t, s, xc - t.textWidth(s) / 2, y, c); }
// Cut to fit maxW pixels, in place.
void fit(TFT_eSPI& t, char* s, int maxW) {
    size_t n = strlen(s);
    while (n > 1 && t.textWidth(s) > maxW) s[--n] = 0;
}

bool isTracker(const DetectionEngine& eng, const uint8_t* mac) {
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        if (!d || d->channel != 0 || memcmp(d->mac, mac, 6)) continue;
        if (d->type == DetectionType::AIRTAG || d->type == DetectionType::SAMSUNG_TAG ||
            d->type == DetectionType::GOOGLE_TAG || d->type == DetectionType::TILE) return true;
    }
    return false;
}
const uint8_t* bleIcon(const RawBleResult* r, bool tracker, uint16_t& c) {
    if (tracker)                      { c = HOT;   return I_TAG; }
    if (r->kind == RAW_KIND_AIRPODS)  { c = ROSE;  return I_AUD; }
    if (r->kind == RAW_KIND_IPHONE || r->kind == RAW_KIND_ANDROID || r->kind == RAW_KIND_SAMSUNG) { c = BLUE; return I_PH; }
    if (r->kind == RAW_KIND_APPLE)    { c = TEXT;  return I_APL; }
    if (r->name[0])                   { c = ON;    return I_BT; }
    c = LABEL; return I_UNK;
}

uint32_t wifiCascadeMs(uint8_t nets) { return 60 + (uint32_t)(nets < 7 ? nets : 7) * 90 + 250; }
uint32_t holdMs(bool isBle, const DetectionEngine& eng) {
    return isBle ? HOLD_MS : wifiCascadeMs(eng.rawWifiCount()) + HOLD_MS;
}

// The address, still settling: hex digits left of the settled point churn.
void scramble(char* s, uint32_t age, uint32_t seed) {
    const size_t n = strlen(s);
    static const char HEXC[] = "0123456789ABCDEF";
    for (size_t k = 0; k < n; k++) {
        if (s[k] == ':' || s[k] == 'X') continue;
        if (age >= 450u * (uint32_t)(k + 1) / (uint32_t)n) continue;
        const uint32_t v = (seed * 2654435761u) ^ ((uint32_t)k * 40503u) ^ ((age / 40) * 2246822519u);
        s[k] = HEXC[(v >> 13) & 15];
    }
}

// One line's colours by how far up the log it is: the newest three full,
// the next two dimmer, the rest dim -- the old lines fade like phosphor.
uint16_t fade(uint16_t full, int rank) { return rank <= 2 ? full : rank <= 4 ? LABEL : DIM; }

void bar(TFT_eSPI& t, int x, int y, int w, int h, uint32_t num, uint32_t den) {
    t.drawRect(x, y, w, h, LABEL);
    const int n = (w - 4) / 4;
    const int on = den ? (int)((uint64_t)n * (num > den ? den : num) / den) : n;
    for (int i = 0; i < n; i++) t.fillRect(x + 2 + i * 4, y + 2, 3, h - 4, i < on ? ON : STRIP);
}
}  // namespace feed

static void drawFeed(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool isBle, bool done,
                     int top, int bottom, int w) {
    using namespace feed;
#if SQW_SERIOUS
    ink();
#endif
    const uint8_t nBle = isBle ? eng.rawBleCount() : 0;
    for (uint8_t i = known; i < nBle && i < CAP; i++) arrive[i] = now;
    if (nBle > known) known = nBle;
    // The RX lamp: lit whenever any reading changed, which is a packet heard.
    if (isBle) {
        int32_t sum = 0;
        for (uint8_t i = 0; i < nBle; i++) { const RawBleResult* r = eng.rawBleAt(i); if (r) sum += (int32_t)r->rssi * (i + 3); }
        if (sum != rssiSum) { rssiSum = sum; rxAt = now; }
    }
    const uint32_t el = now - startAt;
    const uint8_t nNet = (!isBle && done) ? eng.rawWifiCount() : 0;
    const uint32_t sinceDone = done && doneAt ? now - doneAt : 0;
    const uint8_t chNow = done ? 13 : (uint8_t)(el / CH_MS + 1 > 13 ? 13 : el / CH_MS + 1);

    // The window: shadow, black body striped every other row, purple frame
    // and title bar.
    const int x0 = 4, y0 = top + 3, ww = w - 8, wh = bottom - top - 4;
    if (wh < 40) return;
    t.fillRect(x0 + 2, y0 + 2, ww, wh, Theme::BLACK);
    t.fillRect(x0, y0, ww, wh, Theme::BLACK);
    for (int y = y0 + 12; y < y0 + wh - 1; y += 2) t.drawFastHLine(x0 + 1, y, ww - 2, STRIPE);
    t.drawRect(x0, y0, ww, wh, Theme::PURPLE);
    t.fillRect(x0 + 1, y0 + 1, ww - 2, 11, Theme::PURPLE);
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextWrap(false);
    txt(t, "SCAN.LOG", x0 + 4, y0 + 3, Theme::BG);
    int tx = x0 + 4 + t.textWidth("SCAN.LOG") + 6;
    if (!done) { const char sp[2] = { "|/-\\"[(now / 100) % 4], 0 }; txt(t, sp, tx, y0 + 3, Theme::BG); }
    tx += 10;
    const bool rx = isBle ? (now - rxAt < 120) : (!done && (el % CH_MS) < 40);
    t.drawRect(tx, y0 + 2, 7, 7, Theme::BG);
    t.fillRect(tx + 1, y0 + 3, 5, 5, rx ? ON : Theme::PURPLE);
    txt(t, "RX", tx + 10, y0 + 3, Theme::BG);
    const char* rt = isBle ? "BLE 8000MS" : "WIFI 150MS/CH";
    if (x0 + ww - 4 - t.textWidth(rt) > tx + 26) txtR(t, rt, x0 + ww - 4, y0 + 3, Theme::BG);

    const int ix0 = x0 + 3, ix1 = x0 + ww - 3;
    const bool side = ww >= 290;
    const int px = ix1 - 84;
    const int fx0 = ix0 + 1, fx1 = side ? px - 5 : ix1;
    const int footY = y0 + wh - 13;
    char b[40];

    // The status strip.
    int y = y0 + 14;
    t.fillRect(fx0 - 1, y, fx1 - fx0 + 1, 10, STRIP);
    {
        int loud = -127; uint8_t trackers = 0;
        for (uint8_t i = 0; i < nBle; i++) {
            const RawBleResult* r = eng.rawBleAt(i);
            if (!r) continue;
            if (r->rssi > loud) loud = r->rssi;
            if (isTracker(eng, r->mac)) trackers++;
        }
        char p[4][16]; uint16_t pc[4];
        const uint32_t shown = isBle ? (el < BLE_MS ? el : BLE_MS) : (done ? doneAt - startAt : el);
        snprintf(p[0], 16, "%lu.%luS", (unsigned long)(shown / 1000), (unsigned long)(shown / 100 % 10)); pc[0] = TEXT;
        if (isBle) {
            snprintf(p[1], 16, "FOUND %u", (unsigned)nBle);                       pc[1] = ON;
            if (nBle) snprintf(p[2], 16, "LOUD %d", loud); else snprintf(p[2], 16, "LOUD --"); pc[2] = ON;
            snprintf(p[3], 16, "TRACKERS %u", (unsigned)trackers);                pc[3] = trackers ? HOT : LABEL;
        } else {
            if (done) snprintf(p[1], 16, "CH ALL"); else snprintf(p[1], 16, "CH %u", (unsigned)chNow); pc[1] = ON;
            if (done) snprintf(p[2], 16, "13 HEARD"); else snprintf(p[2], 16, "%u MHZ", 2407u + 5u * chNow); pc[2] = LABEL;
            if (done) snprintf(p[3], 16, "NETS %u", (unsigned)nNet); else snprintf(p[3], 16, "NETS --"); pc[3] = ON;
        }
        int x = fx0 + 3;
        for (int k = 0; k < 4; k++) {
            if (x + t.textWidth(p[k]) > fx1 - 2) break;
            txt(t, p[k], x, y + 1, pc[k]);
            x += t.textWidth(p[k]) + 9;
        }
    }
    y += 12;

    // The log itself.
    const int lh = 10;
    const int maxRows = (footY - 2 - y) / lh;
    if (maxRows > 0) {
        // Everything the log has to say, oldest first; it shows the newest maxRows.
        // BLE: one line per device. WiFi: a line per channel listened to,
        // then a line per network as they are typed in, loudest first.
        uint8_t ord[CAP];
        uint8_t nOrd = 0;
        if (!isBle && done) {
            for (uint8_t i = 0; i < nNet && nOrd < CAP; i++) ord[nOrd++] = i;
            for (uint8_t i = 1; i < nOrd; i++)
                for (uint8_t j = i; j > 0 && eng.rawWifiRssi(ord[j]) > eng.rawWifiRssi(ord[j - 1]); j--) {
                    const uint8_t s = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = s;
                }
        }
        int total = 0;
        if (isBle) total = nBle < CAP ? nBle : CAP;
        else {
            total = chNow;
            for (uint8_t k = 0; k < nOrd; k++) if (sinceDone >= 60 + (uint32_t)k * 90) total++;
        }
        const int first = total > maxRows ? total - maxRows : 0;
        for (int li = first; li < total; li++) {
            const int ry = y + (li - first) * lh;
            const int rank = total - 1 - li;
            uint32_t age;
            if (isBle) age = now - arrive[li];
            else if (li < 13) age = done ? 100000 : el - (uint32_t)li * CH_MS;
            else age = sinceDone - (60 + (uint32_t)(li - 13) * 90);
            if (!isBle && li < 13 && li == chNow - 1 && !done) age = 0;
            if (age < 200)      t.fillRect(fx0 - 1, ry - 1, fx1 - fx0 + 1, lh, DIM);
            else if (age < 600) t.fillRect(fx0 - 1, ry - 1, fx1 - fx0 + 1, lh, STRIP);

            if (!isBle && li < 13) {
                const bool live = !done && li == chNow - 1;
                snprintf(b, sizeof b, "CH %2u  %u", (unsigned)(li + 1), 2412u + 5u * li);
                txt(t, b, fx0 + 2, ry, live ? TEXT : fade(LABEL, rank));
                if (live) { const int d = 1 + (int)(now / 125) % 3; snprintf(b, sizeof b, "%.*s", d, "..."); txtR(t, b, fx1 - 2, ry, ON); }
                else txtR(t, "HEARD", fx1 - 2, ry, fade(DIM, rank));
                continue;
            }
            // A device or a network: icon, address-then-name, flag, dBm.
            const uint8_t* ic; uint16_t icC; int rssi; const uint8_t* addr; bool tracker = false;
            char label[40];
            if (isBle) {
                const RawBleResult* r = eng.rawBleAt((uint8_t)li);
                if (!r) continue;
                tracker = isTracker(eng, r->mac);
                ic = bleIcon(r, tracker, icC);
                rssi = r->rssi; addr = r->mac;
                if (age < NAME_AT) {
                    Privacy::mac(label, sizeof label, r->mac);
                    if (age < 450) scramble(label, age, (uint32_t)li * 977u + r->mac[5]);
                } else {
                    char pv[40];
                    const char* nm = r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : rawBleKindLabel(r->kind);
                    const uint32_t chars = (age - NAME_AT) * 42 / 1000;
                    snprintf(label, sizeof label, "%.*s", (int)(chars < 39 ? chars : 39), nm);
                }
            } else {
                const uint8_t i = ord[li - 13];
                ic = I_NET; icC = ON;
                rssi = eng.rawWifiRssi(i); addr = eng.rawWifiBssid(i);
                char pv[40];
                const char* nm = Privacy::name(eng.rawWifiSsid(i), pv, sizeof pv);
                const uint32_t chars = age * 42 / 1000;
                snprintf(label, sizeof label, "%.*s", (int)(chars < 39 ? chars : 39), nm[0] ? nm : "(hidden)");
            }
            icon(t, fx0 + 2, ry, ic, rank <= 4 ? icC : DIM);
            snprintf(b, sizeof b, "%d", rssi);
            const int rxR = fx1 - 2, rw = t.textWidth("-100");
            txtR(t, b, rxR, ry, fade(TEXT, rank));
            const char* flag = nullptr; uint16_t flagC = 0;
            if (tracker)                                                 { flag = "TRACKER"; flagC = HOT; }
            else if (addr && eng.isHunted(addr, isBle))                  { flag = "HUNT";    flagC = Theme::VAPOR_PINK; }
            else if (addr && eng.isWatched(addr, isBle))                 { flag = "WATCH";   flagC = BLUE; }
            else if (!isBle) { snprintf(b, sizeof b, "CH%u", (unsigned)eng.rawWifiChannel(ord[li - 13])); flag = b; flagC = LABEL; }
            int nameR = rxR - rw - 4;
            if (flag) { txtR(t, flag, nameR, ry, rank <= 4 ? flagC : DIM); nameR -= t.textWidth(flag) + 5; }
            fit(t, label, nameR - (fx0 + 12));
            const bool settling = isBle && age < NAME_AT;
            txt(t, label, fx0 + 12, ry, settling ? LABEL : fade(rssi > -60 ? HOT : ON, rank));
        }
        // The cursor, under the last line while it listens.
        const int shown = total - first;
        if (!done && shown < maxRows && (now / 400) % 2 == 0) t.fillRect(fx0 + 2, y + shown * lh, 5, 7, ON);
    }

    // The side panel.
    if (side) {
        const int py = y0 + 14, base = footY - 3;
        t.drawFastVLine(px - 3, py - 1, base - py + 2, STRIP);
        if (isBle) {
            txt(t, "LOUDEST", px, py, LABEL);
            int8_t taken[3] = { -1, -1, -1 };
            for (int k = 0; k < 3; k++) {
                int best = -1;
                for (uint8_t i = 0; i < nBle; i++) {
                    if (i == taken[0] || i == taken[1]) continue;
                    const RawBleResult* r = eng.rawBleAt(i);
                    if (r && (best < 0 || r->rssi > eng.rawBleAt((uint8_t)best)->rssi)) best = i;
                }
                if (best < 0) break;
                taken[k] = (int8_t)best;
                const RawBleResult* r = eng.rawBleAt((uint8_t)best);
                const int yy = py + 11 + k * 15;
                char pv[40], nm[24];
                snprintf(nm, sizeof nm, "%s", r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : rawBleKindLabel(r->kind));
                fit(t, nm, 82);
                txt(t, nm, px, yy, TEXT);
                int cells = (r->rssi + 95) * 12 / 45;
                cells = cells < 1 ? 1 : cells > 12 ? 12 : cells;
                for (int c = 0; c < 12; c++) t.fillRect(px + c * 7, yy + 9, 6, 3, c < cells ? (c > 8 ? HOT : ON) : STRIP);
            }
            if (base - 34 > py + 11 + 3 * 15) {
                txt(t, "PER SECOND", px, base - 34, LABEL);
                const uint32_t secNow = el / 1000;
                for (uint32_t s = 0; s < 8; s++) {
                    int n = 0;
                    for (uint8_t i = 0; i < nBle && i < CAP; i++) if ((arrive[i] - startAt) / 1000 == s) n++;
                    int bh = 2 + n * 6;
                    if (bh > 23) bh = 23;
                    const bool cur = !done && s == secNow;
                    t.fillRect(px + (int)s * 10, base - bh, 8, bh, s <= secNow ? (cur ? HOT : ON) : STRIP);
                }
            }
        } else {
            txt(t, "CHANNELS", px, py, LABEL);
            for (uint8_t ch = 1; ch <= 13; ch++) {
                const int cx = px + ((ch - 1) % 2) * 42, cy = py + 11 + ((ch - 1) / 2) * 10;
                if (cy + 8 > base) break;
                const bool now_ = !done && ch == chNow, heard = done || ch < chNow;
                snprintf(b, sizeof b, "%2u", (unsigned)ch);
                txt(t, b, cx, cy, now_ ? HOT : heard ? TEXT : DIM);
                uint8_t nets = 0;
                if (done) for (uint8_t i = 0; i < nNet; i++) if (eng.rawWifiChannel(i) == ch) nets++;
                const int bw = done ? (nets ? (nets * 7 > 22 ? 22 : nets * 7) : 2) : 22;
                t.fillRect(cx + 15, cy + 1, 22, 6, STRIP);
                if (now_)       t.fillRect(cx + 15, cy + 1, 22, 6, (now / 100) % 2 ? HOT : ON);
                else if (heard) t.fillRect(cx + 15, cy + 1, bw, 6, done ? (nets ? ON : DIM) : DIM);
            }
        }
    }

    // The footer: elapsed against the whole scan, and the count.
    t.drawFastHLine(ix0, footY - 2, ix1 - ix0, STRIP);
    const int bw = (fx1 - fx0) / 2 > 150 ? 150 : (fx1 - fx0) / 2;
    bar(t, fx0, footY, bw, 9, done ? 1 : el, done ? 1 : (isBle ? BLE_MS : 13 * CH_MS + 250));
    if (done) snprintf(b, sizeof b, "DONE");
    else { const uint32_t s = isBle && el > BLE_MS ? BLE_MS : el; snprintf(b, sizeof b, "%lu.%lu S", (unsigned long)(s / 1000), (unsigned long)(s / 100 % 10)); }
    txt(t, b, fx0 + bw + 8, footY + 1, TEXT);
    if (isBle || done) snprintf(b, sizeof b, "%u FOUND", (unsigned)(isBle ? nBle : nNet));
    else snprintf(b, sizeof b, "CH %u", (unsigned)chNow);
    txtR(t, b, ix1 - 2, footY + 1, ON);

    // SCAN COMPLETE, once the WiFi names are in.
    if (done && (isBle || sinceDone >= wifiCascadeMs(nNet))) {
        const int bw2 = ww - 20 < 200 ? ww - 20 : 200, bh = 52;
        const int bx = x0 + (ww - bw2) / 2, by = y0 + (wh - bh) / 2 + 4;
        t.fillRect(bx + 3, by + 3, bw2, bh, Theme::BLACK);
        t.fillRect(bx, by, bw2, bh, Theme::BLACK);
        t.drawRect(bx, by, bw2, bh, ON);
        t.drawRect(bx + 2, by + 2, bw2 - 4, bh - 4, DIM);
        txtC(t, "SCAN COMPLETE", bx + bw2 / 2, by + 8, TEXT);
        snprintf(b, sizeof b, "%u %s", (unsigned)(isBle ? nBle : nNet), isBle ? "DEVICES" : "NETWORKS");
        t.setTextSize(2);
        if (t.textWidth(b) > bw2 - 8) t.setTextSize(1);
        txtC(t, b, bx + bw2 / 2, by + 20, ON);
        t.setTextSize(1);
        txtC(t, (now / 330) % 2 ? "OPENING LIST_" : "OPENING LIST ", bx + bw2 / 2, by + 39, LABEL);
    }
}

// True while a finished scan still shows the feed: the WiFi names typing in,
// then the SCAN COMPLETE card.
static bool feedHolding(uint32_t now, bool isBle, bool done, const DetectionEngine& eng) {
    if (!done) { feed::doneAt = 0; return false; }
    if (!feed::doneAt) feed::doneAt = now ? now : 1;
    return now - feed::doneAt < feed::holdMs(isBle, eng);
}

// ---- The results: RESULTS.LOG ------------------------------------------------
// Once the scan is done the same green window stays up and becomes the list
// (asked for 2026-11-22: "make the list view look as good"). Two lines a
// device: its icon, name, dBm and bars, then its address (or channel and
// lock) with its flags. Rows are where rowLayout() says, which is what the
// taps and the cursor use. On a wide enough screen the side panel sums the
// scan up: how many of each kind, or how many open and locked networks.
namespace feed {
void frame(TFT_eSPI& t, int x0, int y0, int ww, int wh, const char* title, const char* right) {
    t.fillRect(x0 + 2, y0 + 2, ww, wh, Theme::BLACK);
    t.fillRect(x0, y0, ww, wh, Theme::BLACK);
    for (int y = y0 + 12; y < y0 + wh - 1; y += 2) t.drawFastHLine(x0 + 1, y, ww - 2, STRIPE);
    t.drawRect(x0, y0, ww, wh, Theme::PURPLE);
    t.fillRect(x0 + 1, y0 + 1, ww - 2, 11, Theme::PURPLE);
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextWrap(false);
    txt(t, title, x0 + 4, y0 + 3, Theme::BG);
    if (right && x0 + ww - 4 - t.textWidth(right) > x0 + 8 + t.textWidth(title)) txtR(t, right, x0 + ww - 4, y0 + 3, Theme::BG);
}
void bars3(TFT_eSPI& t, int x, int base, int rssi) {
    const int lv = rssi > -62 ? 3 : rssi > -74 ? 2 : 1;
    for (int k = 0; k < 3; k++) { const int hh = 2 + k * 2; t.fillRect(x + k * 3, base - hh, 2, hh, k < lv ? ON : STRIP); }
}
// One line of the summary: an icon (or none), a word, a number on the right.
void sumRow(TFT_eSPI& t, int x, int xr, int y, const uint8_t* ic, uint16_t icC, const char* what, unsigned n, uint16_t c) {
    if (ic) icon(t, x, y, ic, n ? icC : DIM);
    txt(t, what, x + (ic ? 10 : 0), y, n ? c : DIM);
    char b[8];
    snprintf(b, sizeof b, "%u", n);
    txtR(t, b, xr, y, n ? TEXT : DIM);
}
}  // namespace feed

static void drawList(TFT_eSPI& t, const DetectionEngine& eng, bool isBle,
                     int w, int h, int listTop, int listBottom, int rowH) {
    using namespace feed;
    const uint8_t count = isBle ? eng.rawBleCount() : eng.rawWifiCount();
    const int barY = Theme::computeButtonBar(w, h).y;
    const int x0 = 4, y0 = listTop - 13, ww = w - 8, wh = (barY - 5) - y0;
    char b[40];
    if (isBle) snprintf(b, sizeof b, "BLE  %u FOUND", (unsigned)count);
    else       snprintf(b, sizeof b, "WIFI  %u NETS", (unsigned)count);
    frame(t, x0, y0, ww, wh, "RESULTS.LOG", b);

    const int ix0 = x0 + 3, ix1 = x0 + ww - 3;
    const bool side = ww >= 290;
    const int px = ix1 - 84;
    const int fx0 = ix0 + 1, fx1 = side ? px - 5 : ix1;
    const bool footer = listBottom < barY - 10;

    if (count == 0) {
        t.setTextSize(2);
        txtC(t, "NOTHING HEARD", (fx0 + fx1) / 2, listTop + (listBottom - listTop) / 2 - 12, ON);
        t.setTextSize(1);
        txtC(t, isBle ? "TRY AGAIN, OR TRY WIFI" : "TRY AGAIN, OR TRY BLE", (fx0 + fx1) / 2, listTop + (listBottom - listTop) / 2 + 8, LABEL);
    }

    // The rows.
    const int bodyH = listBottom - listTop;
    s_list.rh = rowH; s_list.hh = 0; s_list.secs = 0; s_list.rows = count; s_list.body = bodyH;
    s_list.clamp();
    s_listY = listTop; s_listX0 = fx0; s_listX1 = fx1;
    const bool scrolls = s_list.most() > 0;
    int firstWhole = -1, lastWhole = 0;
    const int rr = fx1 - (scrolls ? 6 : 2);           // the rows' right edge, clear of the scrollbar
    { ClipTo clip(t, fx0, listTop, fx1 - fx0, bodyH);
    for (int idx = s_list.firstAt(s_list.top); idx < count; idx++) {
        const int at = listTop + (int)(s_list.rowY((uint16_t)idx) - s_list.top), ry = at + clip.y, l2 = ry + 10;
        if (at >= listBottom) break;
        if (at >= listTop && at + rowH <= listBottom) { if (firstWhole < 0) firstWhole = idx; lastWhole = idx; }
        if (idx + 1 < count) t.drawFastHLine(fx0, ry + rowH - 2, rr - fx0, STRIP);
        const uint8_t* ic; uint16_t icC; int rssi; const uint8_t* addr; bool tracker = false;
        char name[40], line2[28];
        char pv[40];
        int arrow = 0;
        if (isBle) {
            const RawBleResult* r = eng.rawBleAt((uint8_t)idx);
            if (!r) break;
            tracker = isTracker(eng, r->mac);
            ic = bleIcon(r, tracker, icC);
            rssi = r->rssi; addr = r->mac;
            snprintf(name, sizeof name, "%s", r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : rawBleKindLabel(r->kind));
            Privacy::mac(line2, sizeof line2, r->mac);
            const int d = (int)r->rssi - (int)r->prev;
            arrow = d >= 4 ? 1 : d <= -4 ? -1 : 0;
        } else {
            ic = I_NET; icC = ON;
            rssi = eng.rawWifiRssi((uint8_t)idx); addr = eng.rawWifiBssid((uint8_t)idx);
            const char* nm = Privacy::name(eng.rawWifiSsid((uint8_t)idx), pv, sizeof pv);
            snprintf(name, sizeof name, "%s", nm[0] ? nm : "(hidden)");
            const unsigned ch = eng.rawWifiChannel((uint8_t)idx);
            snprintf(line2, sizeof line2, "%sCH%u  %s", ch > 14 ? "5G " : "", ch, eng.rawWifiOpen((uint8_t)idx) ? "OPEN" : "LOCKED");
        }
        // Line one: icon, name, dBm and bars.
        icon(t, fx0 + 2, ry + 1, ic, icC);
        bars3(t, rr - 9, ry + 8, rssi);
        snprintf(b, sizeof b, "%d", rssi);
        txtR(t, b, rr - 13, ry + 1, TEXT);
        fit(t, name, rr - 13 - t.textWidth("-100") - 4 - (fx0 + 12));
        txt(t, name, fx0 + 12, ry + 1, rssi > -60 ? HOT : ON);
        // Line two: the address or channel, the flags, nearer or further.
        txt(t, line2, fx0 + 12, l2, LABEL);
        int fx = fx0 + 12 + t.textWidth(line2) + 6;
        auto flag = [&](const char* s, uint16_t c) {
            if (fx + t.textWidth(s) > rr - 10) return;
            txt(t, s, fx, l2, c);
            fx += t.textWidth(s) + 5;
        };
        if (tracker) flag("TRACKER", HOT);
        if (addr && eng.isHunted(addr, isBle))  flag("HUNT", Theme::VAPOR_PINK);
        if (addr && eng.isWatched(addr, isBle)) flag("WATCH", BLUE);
        if (addr && IgnoreList::contains(addr)) flag("IGNORE", Theme::AMBER);
        if (arrow) {
            const int ax = rr - 7, ay = l2 + 1;
            if (arrow > 0) t.fillTriangle(ax, ay + 6, ax + 6, ay + 6, ax + 3, ay, ON);
            else           t.fillTriangle(ax, ay, ax + 6, ay, ax + 3, ay + 6, Theme::RED);
        }
    }
    }
    // The scrollbar, in the list's own colours.
    listBar(t, s_list, fx1 - 3, listTop, 2, STRIP, ON);

    // The summary.
    if (side) {
        const int py = listTop - 1, base = barY - 8;
        t.drawFastVLine(px - 3, py - 1, base - py + 2, STRIP);
        int yy = py;
        if (isBle) {
            unsigned phones = 0, audio = 0, apple = 0, named = 0, unknown = 0, trackers = 0;
            int loud = 0; int8_t loudR = -128;
            for (uint8_t i = 0; i < count; i++) {
                const RawBleResult* r = eng.rawBleAt(i);
                if (!r) continue;
                if (r->rssi > loudR) { loudR = r->rssi; loud = i; }
                if (isTracker(eng, r->mac)) { trackers++; continue; }
                if (r->kind == RAW_KIND_AIRPODS) audio++;
                else if (r->kind == RAW_KIND_IPHONE || r->kind == RAW_KIND_ANDROID || r->kind == RAW_KIND_SAMSUNG) phones++;
                else if (r->kind == RAW_KIND_APPLE) apple++;
                else if (r->name[0]) named++;
                else unknown++;
            }
            txt(t, "BY KIND", px, yy, LABEL); yy += 11;
            sumRow(t, px, ix1 - 2, yy, I_PH,  BLUE,  "PHONES",   phones,   TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, I_AUD, ROSE,  "AUDIO",    audio,    TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, I_APL, TEXT,  "APPLE",    apple,    TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, I_BT,  ON,    "NAMED",    named,    TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, I_UNK, LABEL, "UNKNOWN",  unknown,  TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, I_TAG, HOT,   "TRACKERS", trackers, HOT);  yy += 13;
            if (count && yy + 18 <= base) {
                const RawBleResult* r = eng.rawBleAt((uint8_t)loud);
                char pv[40], nm[24];
                txt(t, "LOUDEST", px, yy, LABEL);
                snprintf(b, sizeof b, "%d", r->rssi); txtR(t, b, ix1 - 2, yy, HOT);
                snprintf(nm, sizeof nm, "%s", r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : rawBleKindLabel(r->kind));
                fit(t, nm, 82);
                txt(t, nm, px, yy + 10, TEXT);
            }
        } else {
            unsigned open = 0, g24 = 0, g5 = 0;
            uint8_t perCh[15] = { 0 };
            int loud = 0; int8_t loudR = -128;
            for (uint8_t i = 0; i < count; i++) {
                if (eng.rawWifiOpen(i)) open++;
                const uint8_t ch = eng.rawWifiChannel(i);
                if (ch > 14) g5++; else { g24++; if (ch) perCh[ch]++; }
                if (eng.rawWifiRssi(i) > loudR) { loudR = eng.rawWifiRssi(i); loud = i; }
            }
            uint8_t busy = 0;
            for (uint8_t ch = 1; ch <= 14; ch++) if (perCh[ch] > perCh[busy]) busy = ch;
            txt(t, "SUMMARY", px, yy, LABEL); yy += 11;
            sumRow(t, px, ix1 - 2, yy, nullptr, 0, "OPEN",    open,         HOT);  yy += 10;
            sumRow(t, px, ix1 - 2, yy, nullptr, 0, "LOCKED",  count - open, TEXT); yy += 10;
            sumRow(t, px, ix1 - 2, yy, nullptr, 0, "2.4 GHZ", g24,          TEXT); yy += 10;
#if SQW_WIFI_5G
            sumRow(t, px, ix1 - 2, yy, nullptr, 0, "5 GHZ",   g5,           TEXT); yy += 10;
#else
            (void)g5;
#endif
            if (busy) {
                txt(t, "BUSIEST", px, yy, TEXT);
                snprintf(b, sizeof b, "CH %u", (unsigned)busy); txtR(t, b, ix1 - 2, yy, ON);
                yy += 10;
            }
            yy += 3;
            if (count && yy + 18 <= base) {
                char pv[40], nm[24];
                txt(t, "LOUDEST", px, yy, LABEL);
                snprintf(b, sizeof b, "%d", eng.rawWifiRssi((uint8_t)loud)); txtR(t, b, ix1 - 2, yy, HOT);
                const char* s = Privacy::name(eng.rawWifiSsid((uint8_t)loud), pv, sizeof pv);
                snprintf(nm, sizeof nm, "%s", s[0] ? s : "(hidden)");
                fit(t, nm, 82);
                txt(t, nm, px, yy + 10, TEXT);
            }
        }
    }

    // The footer: how to pick one, and where the list is.
    if (footer && count) {
        const int fy = listBottom + 3;
        t.drawFastHLine(ix0, fy - 2, ix1 - ix0, STRIP);
        txt(t, "TAP A ROW TO OPEN IT", fx0 + 2, fy + 1, LABEL);
        snprintf(b, sizeof b, "%d-%d OF %u", firstWhole + 1, lastWhole + 1, (unsigned)count);
        if (fx0 + 2 + t.textWidth("TAP A ROW TO OPEN IT") + 8 + t.textWidth(b) < ix1 - 2) txtR(t, b, ix1 - 2, fy + 1, ON);
    }
}

// ---- both radios at once -----------------------------------------------------
namespace feed {
// Everything heard, strongest first. A network with several boxes is one of
// these, for its strongest.
enum : uint8_t { F_WIFI = 1, F_OPEN = 2, F_PLACED = 4, F_DOT = 8 };
struct Ent { uint8_t idx; int8_t rssi; uint8_t n, f; int16_t x, y; };   // x, y: its spot on the radar
const uint8_t ENTS = 60;                  // twenty from Bluetooth at most (RAW_BLE_CAP)
Ent      s_ent[ENTS];
uint8_t  s_entN = 0, s_row[ENTS];         // s_row: which of them the list shows, in order
uint8_t  s_cntB = 0, s_cntW = 0, s_tab = 0;   // tab: 0 all, 1 Bluetooth, 2 WiFi
uint8_t  s_perCh[14];                     // WiFi boxes on each channel
bool     s_map = false, s_netsIn = false;
uint32_t s_openAt = 0;                    // when the list came up

const char* const DIST[3] = { "VERY CLOSE", "NEAR", "FAR" };
int distOf(int r) { return r >= -55 ? 0 : r >= -74 ? 1 : 2; }

const char* kindWords(const RawBleResult* r, bool tracker) {
    if (tracker) return "Tracker";
    switch (r->kind) {
        case RAW_KIND_IPHONE:  return "iPhone";
        case RAW_KIND_ANDROID: return "Android phone";
        case RAW_KIND_AIRPODS: return "AirPods";
        case RAW_KIND_SAMSUNG: return "Samsung";
        case RAW_KIND_APPLE:   return "Apple device";
        default:               return "No name";
    }
}

void listRows() {
    s_list.rows = 0; s_list.secs = 0;
    int g = -1;
    for (uint8_t i = 0; i < s_entN; i++) {
        if (s_tab && (s_tab == 2) != ((s_ent[i].f & F_WIFI) != 0)) continue;
        if (distOf(s_ent[i].rssi) != g) { g = distOf(s_ent[i].rssi); s_list.at[s_list.secs++] = s_list.rows; }
        s_row[s_list.rows++] = i;
    }
}
void put(uint8_t idx, int8_t rssi, uint8_t n, uint8_t f) {
    if (s_entN == ENTS) { if (s_ent[ENTS - 1].rssi >= rssi) return; s_entN--; }
    s_ent[s_entN++] = Ent{ idx, rssi, n, f, 0, 0 };
}
// What the engine has heard since last time.
void sync(const DetectionEngine& eng, uint32_t now, bool done) {
    const uint8_t nb = eng.rawBleCount();
    for (uint8_t i = known; i < nb && i < CAP; i++) arrive[i] = now;
    if (nb > known) known = nb;
    bool moved = false;
    for (uint8_t i = 0; i < nb; i++) {
        const RawBleResult* r = eng.rawBleAt(i);
        if (!r) continue;
        uint8_t k = 0;
        while (k < s_entN && (s_ent[k].idx != i || (s_ent[k].f & F_WIFI))) k++;
        if (k == s_entN) { put(i, r->rssi, 1, 0); moved = true; }
        else if (s_ent[k].rssi != r->rssi) {
            if (distOf(r->rssi) != distOf(s_ent[k].rssi)) s_ent[k].f &= (uint8_t)~(F_PLACED | F_DOT);
            s_ent[k].rssi = r->rssi; moved = true;
        }
    }
    s_cntB = nb;
    if (done && !s_netsIn) {
        s_netsIn = moved = true;
        // rawWifiSsid() answers in a buffer of its own, over and over, so the
        // names are told apart by a number made from each.
        uint32_t name[64]; uint8_t nw = eng.rawWifiCount();
        if (nw > 64) nw = 64;
        for (uint8_t i = 0; i < nw; i++) {
            uint32_t v = 2166136261u;
            for (const char* p = eng.rawWifiSsid(i); *p; p++) v = (v ^ (uint8_t)*p) * 16777619u;
            name[i] = v;
            const uint8_t c = eng.rawWifiChannel(i); if (c && c < 14) s_perCh[c]++;
        }
        for (uint8_t i = 0; i < nw; i++) {
            const int8_t r = eng.rawWifiRssi(i); uint8_t same = 0; bool first = true;
            for (uint8_t j = 0; j < nw; j++) if (name[j] == name[i]) { const int8_t q = eng.rawWifiRssi(j); same++; if (q > r || (q == r && j < i)) first = false; }
            if (!first) continue;
            put(i, r, same, (uint8_t)(F_WIFI | (eng.rawWifiOpen(i) ? F_OPEN : 0))); s_cntW++;
        }
    }
    if (!moved) return;
    for (uint8_t i = 1; i < s_entN; i++) {
        const Ent e = s_ent[i]; uint8_t j = i;
        while (j && s_ent[j - 1].rssi < e.rssi) { s_ent[j] = s_ent[j - 1]; j--; }
        s_ent[j] = e;
    }
    listRows();
}

void iconBig(TFT_eSPI& t, int x, int y, const uint8_t* rows, uint16_t c, int z) {
    for (int j = 0; j < 7; j++) for (int i = 0; i < 7; ) {
        if (!(rows[j] & (0x40 >> i))) { i++; continue; }
        int n = 1; while (i + n < 7 && rows[j] & (0x40 >> (i + n))) n++;
        t.fillRect(x + i * z, y + j * z, n * z, z, c); i += n;
    }
}
void bars4(TFT_eSPI& t, int xr, int y, int rssi, int hh, uint16_t on) {
    const int n = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -77 ? 2 : 1, bw = hh > 18 ? 5 : 3, p = bw + 2;
    for (int i = 0; i < 4; i++) { const int b = hh * (i + 1) / 4; t.fillRect(xr - (4 - i) * p + 2, y + hh - b, bw, b, i < n ? on : DIM); }
}
void lockAt(TFT_eSPI& t, int x, int y, uint16_t c, bool open) {
    t.drawRoundRect(x + 2, y, 7, 8, 3, c); if (open) t.fillRect(x + 7, y + 3, 3, 3, Theme::BLACK);
    t.fillRect(x, y + 5, 11, 8, c); t.fillRect(x + 5, y + 7, 1, 3, Theme::BLACK);
}
struct SG { int x0, y0, ww, wh, top, bot, rh, hh, chips, side; bool big; };
SG sgeo(int w, int h) {
    SG g; const int s = w < h ? w : h; g.big = s >= 320; const bool small = s < 200;
    g.x0 = small ? 2 : 4; g.y0 = RS_TITLE_BOTTOM + 1; g.ww = w - 2 * g.x0; g.wh = Theme::computeButtonBar(w, h).y - 4 - g.y0;
    g.rh = small ? 14 : g.big ? 38 : 26; g.hh = small ? 11 : g.big ? 18 : 13;
    g.chips = small ? 0 : g.big ? 32 : 24;
    g.side = w >= 440 ? 124 : 0;
    g.top = g.y0 + 13 + (g.chips ? g.chips + 4 : 0); g.bot = g.y0 + g.wh - (small ? 1 : g.big ? 20 : 13);
    return g;
}
void foot(TFT_eSPI& t, const SG& g, bool back, const char* left, const char* right) {
    if (g.y0 + g.wh - g.bot < 9) return;                       // no room on the smallest
    Theme::bodyFontOn(t); const int fh = t.fontHeight(), y = g.bot + (g.y0 + g.wh - g.bot - fh) / 2;
    if (back) { t.fillRect(g.x0 + 1, g.bot, g.ww - 2, g.y0 + g.wh - g.bot - 1, ON); txt(t, g.ww < 260 ? "SCAN DONE. ALERTS BACK ON" : "SCAN DONE. ALERTS ARE BACK ON", g.x0 + 5, y, Theme::BLACK); }
    else { t.drawFastHLine(g.x0 + 3, g.bot, g.ww - 6, STRIP); txt(t, left, g.x0 + 5, y, LABEL); }
    if (right) txtR(t, right, g.x0 + g.ww - 5, y, back ? Theme::BLACK : ON);
    Theme::bodyFontOff(t);
}
// Him, standing in it. TERMINAL MODE has nobody.
void himAt(TFT_eSPI& t, int cx, int top, int sh, uint32_t now, bool advance) {
    if (Settings::boringMode()) return;
    Squachy::holdBubble(true); Squachy::standHere(); Squachy::tick(t, cx, top, sh, now, advance, 0.3f, false, 0); Squachy::holdBubble(false);
}

void drawRow2(TFT_eSPI& t, const DetectionEngine& eng, const Ent& e, const SG& g, int lx, int rr, int y, bool pressed, int slide) {
    const uint8_t* ic; uint16_t icC; const uint8_t* addr; bool tracker = false; char pv[40], name[40], b[8];
    const bool wifi = e.f & F_WIFI, open = e.f & F_OPEN, close = distOf(e.rssi) == 0;
    if (!wifi) {
        const RawBleResult* r = eng.rawBleAt(e.idx); if (!r) return;
        tracker = isTracker(eng, r->mac); ic = bleIcon(r, tracker, icC); addr = r->mac;
        snprintf(name, sizeof name, "%s", r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : kindWords(r, tracker));
    } else {
        ic = I_NET; icC = ON; addr = eng.rawWifiBssid(e.idx); const char* nm = Privacy::name(eng.rawWifiSsid(e.idx), pv, sizeof pv);
        snprintf(name, sizeof name, "%s", nm[0] ? nm : "Hidden network");
    }
    const int in = g.rh - 2, z = g.rh < 22 ? 1 : 3, isz = 7 * z;
    t.fillRect(lx, y, rr - lx, in, pressed ? DIM : STRIP);
    iconBig(t, lx + 4 + slide, y + (in - isz) / 2 + 1, ic, icC, z);
    int xr = rr - 5; const int bh = g.rh < 22 ? 10 : 14; bars4(t, xr, y + (in - bh) / 2, e.rssi, bh, close ? HOT : ON); xr -= 24;
    Theme::bodyFontOn(t); const int fh = t.fontHeight(), fy = y + (in - fh - 3) / 2;
    auto flag = [&](const char* s, uint16_t c) { const int tw = t.textWidth(s) + 6; xr -= tw; t.fillRect(xr, fy, tw, fh + 3, c); txt(t, s, xr + 3, fy + 2, Theme::BLACK); xr -= 4; };
    if (wifi) {
        if (g.rh >= 22) { lockAt(t, xr - 11, y + (in - 13) / 2, open ? HOT : LABEL, open); xr -= 16; }
        if (open) flag("OPEN", HOT);
        if (e.n > 1) { snprintf(b, sizeof b, "x%u", e.n); flag(b, LABEL); }
    }
    if (tracker) flag("TRACKER", HOT);
    if (addr && eng.isHunted(addr, !wifi)) flag("HUNT", Theme::VAPOR_PINK); else if (addr && eng.isWatched(addr, !wifi)) flag("WATCHING", BLUE);
    if (addr && IgnoreList::contains(addr)) flag("IGNORED", LABEL);
    Theme::bodyFontOff(t);
    t.setTextSize(g.rh < 22 ? 1 : 2); const int nx = lx + 4 + isz + 7; if (t.textWidth(name) > xr - nx) t.setTextSize(1);
    fit(t, name, xr - nx); txt(t, name, nx + slide, y + (in - t.fontHeight()) / 2 + 1, close ? HOT : TEXT); t.setTextSize(1);
}

void drawTabs(TFT_eSPI& t, const SG& g) {
    static const char* const TAB[3] = { "ALL", "BLUETOOTH", "WIFI" }; const unsigned nn[3] = { (unsigned)(s_cntB + s_cntW), s_cntB, s_cntW };
    const int cw = (g.ww - 6 - 6) / 3, y = g.y0 + 13; char b[8];
    t.setTextSize(2); const int two = t.textWidth("00"); Theme::bodyFontOn(t); const bool stack = two + 5 + t.textWidth(TAB[1]) > cw - 4; Theme::bodyFontOff(t);
    for (int i = 0; i < 3; i++) {
        const int x = g.x0 + 3 + i * (cw + 3); const bool on = s_tab == i; const uint16_t c1 = on ? Theme::BLACK : TEXT, c2 = on ? Theme::BLACK : ON;
        t.fillRect(x, y, cw, g.chips, on ? ON : STRIP); snprintf(b, sizeof b, "%u", nn[i]);
        t.setTextSize(stack ? 1 : 2); const int nw = t.textWidth(b);
        if (stack) { txt(t, b, x + (cw - nw) / 2, y + 3, c1); txtC(t, TAB[i], x + cw / 2, y + g.chips - 11, c2); continue; }
        Theme::bodyFontOn(t); const int lw = t.textWidth(TAB[i]), fh = t.fontHeight(); Theme::bodyFontOff(t);
        const int sx = x + (cw - nw - 5 - lw) / 2; t.setTextSize(2); txt(t, b, sx, y + (g.chips - 16) / 2, c1);
        Theme::bodyFontOn(t); txt(t, TAB[i], sx + nw + 5, y + (g.chips - fh) / 2, c2); Theme::bodyFontOff(t);
    }
    t.setTextSize(1);
}

void list2(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool back, int w, int h, bool advance) {
    const SG g = sgeo(w, h); char b[40];
    snprintf(b, sizeof b, "%u FOUND", (unsigned)(s_cntB + s_cntW));
    frame(t, g.x0, g.y0, g.ww, g.wh, "RESULTS.LOG", b);
    const int lx = g.x0 + 3, lr = g.x0 + g.ww - 3 - g.side, body = g.bot - g.top;
    if (g.chips) drawTabs(t, g);
    s_list.rh = g.rh; s_list.hh = g.hh; s_list.body = body;
    s_list.tick(now); s_list.clamp();
    s_listY = g.top; s_listX0 = lx; s_listX1 = lr; s_listUp = true;
    const int slide = now - s_openAt < 240 ? (int)(240 - (now - s_openAt)) * 40 / 240 : 0, rr = lr - (s_list.most() ? 8 : 2);
    const int press = s_touch.down() ? s_list.rowAt(s_touch.y - g.top) : -1;
    int first = -1, last = 0;                                  // the ones all there
    {
        ClipTo clip(t, lx, g.top, lr - lx, body);
        for (uint8_t k = 0; k < s_list.secs; k++) {
            const int y = g.top + (int)(s_list.headY(k) - s_list.top);
            if (y + g.hh <= g.top || y >= g.bot) continue;
            const int gd = distOf(s_ent[s_row[s_list.at[k]]].rssi), Y = y + clip.y;
            Theme::bodyFontOn(t); const int fh = t.fontHeight(), ty = Y + (g.hh - fh) / 2;
            txt(t, DIST[gd], lx + 2, ty, gd == 0 ? HOT : gd == 1 ? ON : LABEL); int x = lx + 2 + t.textWidth(DIST[gd]) + 6;
            snprintf(b, sizeof b, "%u", (unsigned)((k + 1 < s_list.secs ? s_list.at[k + 1] : s_list.rows) - s_list.at[k])); txt(t, b, x, ty, TEXT); x += t.textWidth(b) + 6;
            t.drawFastHLine(x, Y + g.hh / 2, rr - x, DIM); Theme::bodyFontOff(t);
        }
        for (uint16_t i = s_list.firstAt(s_list.top); i < s_list.rows; i++) {
            const int y = g.top + (int)(s_list.rowY(i) - s_list.top);
            if (y >= g.bot) break;
            if (y >= g.top && y + g.rh <= g.bot + 1) { if (first < 0) first = i; last = i; }
            drawRow2(t, eng, s_ent[s_row[i]], g, lx, rr, y + clip.y, press == (int)i, slide);
        }
    }
    if (!s_list.rows) { t.setTextSize(2); txtC(t, "NOTHING HEARD", (lx + lr) / 2, (g.top + g.bot) / 2 - 8, ON); t.setTextSize(1); }
    listBar(t, s_list, lr - 5, g.top, 4, STRIP, ON);
    if (g.side) {
        const int px = lr + 4, pw = g.side - 6; t.drawFastVLine(lr, g.top, body, STRIP);
        int sh = body - 82; if (sh > 116) sh = 116;
        static const uint8_t PICK[3] = { 1, 6, 11 }; int best = 1, bl = 999;
        for (int k = 0; k < 3; k++) { int l = 0; for (int c = PICK[k] - 2; c <= PICK[k] + 2; c++) if (c > 0 && c < 14) l += s_perCh[c]; if (l < bl) { bl = l; best = PICK[k]; } }
        Theme::bodyFontOn(t); txt(t, "QUIETEST", px + 2, g.top, LABEL); snprintf(b, sizeof b, "CHANNEL %d", best); txt(t, b, px + 2, g.top + t.fontHeight() + 1, TEXT); const int gy = g.top + 2 * t.fontHeight() + 6; Theme::bodyFontOff(t);
        for (int c = 1; c < 14; c++) { const int bh = 3 + (s_perCh[c] > 5 ? 5 : s_perCh[c]) * 6; t.fillRect(px + 2 + (c - 1) * 9, gy + 34 - bh, 7, bh, c == best ? HOT : s_perCh[c] ? ON : DIM); }
        himAt(t, px + pw / 2, g.bot - 2 - sh, sh, now, advance);
    }
    if (s_list.rows) snprintf(b, sizeof b, "%d-%d OF %u", first + 1, last + 1, (unsigned)s_list.rows); else b[0] = 0;
    foot(t, g, back, "TAP ONE TO OPEN IT", b);
}

// ---- the radar ----
// Three bands for how near. Which way a thing is, the board cannot tell, so
// each gets a spot of its own on its band, and keeps it.
const uint8_t BAND[3] = { 52, 73, 92 };
int s_rcx = 0, s_rcy = 0, s_rR = 0, s_rRad = 0;                // the radar as last drawn
bool s_radarUp = false;
void place(int clear) {
    for (uint8_t i = 0; i < s_entN; i++) {
        Ent& e = s_ent[i];
        if (e.f & F_PLACED) continue;
        const int r = s_rR * BAND[distOf(e.rssi)] / 100, seed = e.idx + (e.f & F_WIFI ? 20 : 0);
        e.f |= F_PLACED | F_DOT;                               // no room: a dot on its band
        for (int k = 0; k < 14 && (e.f & F_DOT); k++) {
            const float a = 0.5f + (seed + k * 5) * 2.39996f, sx = cosf(a), sy = sinf(a);
            if (sy > 0.955f) continue;                         // the band's name is there
            e.x = (int16_t)(s_rcx + sx * r); e.y = (int16_t)(s_rcy + sy * r); bool ok = true;
            for (uint8_t j = 0; j < s_entN && ok; j++) {
                const Ent& o = s_ent[j]; const int dx = o.x - e.x, dy = o.y - e.y;
                if (j != i && (o.f & (F_PLACED | F_DOT)) == F_PLACED && dx * dx + dy * dy < clear * clear) ok = false;
            }
            if (ok) e.f &= (uint8_t)~F_DOT;
        }
    }
}
// Which one a tap is on: the nearest spot, if any is near enough.
int spotAt(int x, int y) {
    int best = -1, bd = (s_rRad + 8) * (s_rRad + 8);
    for (uint8_t i = 0; i < s_entN; i++) {
        const int dx = s_ent[i].x - x, dy = s_ent[i].y - y, d = dx * dx + dy * dy;
        if ((s_ent[i].f & F_PLACED) && d < bd) { bd = d; best = i; }
    }
    return best;
}
void radar(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool scanning, bool back, uint32_t leftMs, int w, int h, bool advance) {
    SG g = sgeo(w, h); char b[24]; if (g.y0 + g.wh - g.bot < 9) g.bot = g.y0 + g.wh - 11;
    s_listUp = false; s_radarUp = true;
    const unsigned total = s_cntB + s_cntW;
    t.fillRect(g.x0, g.y0, g.ww, g.wh, Theme::BLACK); t.drawRect(g.x0, g.y0, g.ww, g.wh, Theme::PURPLE);
    const int top = g.y0 + 2, bot = g.bot, cx = g.x0 + g.ww / 2, cy = (top + bot) / 2; int R = (bot - top) / 2 - 1; if (R > g.ww / 2 - 4) R = g.ww / 2 - 4;
    // Three flat bands, darkest outside.
    t.fillCircle(cx, cy, R, STRIPE); t.fillCircle(cx, cy, R * 83 / 100, STRIP); t.fillCircle(cx, cy, R * 62 / 100, Theme::blend(STRIP, DIM, 150));
    // The sweep: a wedge that fades behind its edge.
    if (scanning) {
        const float a = (now % 5984u) * 0.0021f;               // twice round, near enough, and never a big number
        for (int k = 5; k >= 0; k--) {
            const float a0 = a - k * 0.11f, a1 = a0 - 0.12f; const uint16_t c = k > 3 ? Theme::blend(STRIP, DIM, 200) : k > 1 ? DIM : LABEL;
            t.fillTriangle(cx, cy, cx + (int)(cosf(a0) * R), cy + (int)(sinf(a0) * R), cx + (int)(cosf(a1) * R), cy + (int)(sinf(a1) * R), c);
        }
        t.drawLine(cx, cy, cx + (int)(cosf(a) * R), cy + (int)(sinf(a) * R), ON);
    }
    t.fillCircle(cx, cy, R * 41 / 100, Theme::BLACK); for (int f = 0; f < 4; f++) { static const uint8_t RING[4] = { 100, 83, 62, 41 }; t.drawCircle(cx, cy, R * RING[f] / 100, LABEL); }
    Theme::bodyFontOn(t); const int fh = t.fontHeight();
    if (R > 60) { txtC(t, "CLOSE", cx + 1, cy + R * 52 / 100 - fh / 2, HOT); txtC(t, "NEAR", cx + 1, cy + R * 73 / 100 - fh / 2, ON); txtC(t, "FAR", cx + 1, cy + R * 92 / 100 - fh / 2, LABEL); }
    if (Settings::boringMode()) txtC(t, "YOU", cx + 1, cy - fh / 2, TEXT);
    Theme::bodyFontOff(t);
    { const int sh = R * 72 / 100; himAt(t, cx, cy - sh / 2 - 14, sh + 16, now, advance); }
    // Everything heard so far.
    const int z = R < 60 ? 1 : g.big ? 3 : 2, rad = 7 * z / 2 + 3; int newest = -1; uint32_t na = 0;
    if (cx != s_rcx || cy != s_rcy || R != s_rR) { s_rcx = cx; s_rcy = cy; s_rR = R; for (uint8_t i = 0; i < s_entN; i++) s_ent[i].f &= (uint8_t)~(F_PLACED | F_DOT); }
    s_rRad = rad;
    place(rad * 2 + 1);
    {
        ClipTo clip(t, g.x0 + 1, g.y0 + 1, g.ww - 2, g.bot - g.y0 - 1);
        for (int k = s_entN - 1; k >= 0; k--) {
            const Ent& e = s_ent[k]; const int x = e.x + clip.x, y = e.y + clip.y; uint32_t age = 9999; const uint8_t* ic; uint16_t c;
            if (e.f & F_WIFI) { ic = I_NET; c = ON; }
            else {
                const RawBleResult* r = eng.rawBleAt(e.idx); if (!r) continue;
                if (e.idx < CAP) age = now - arrive[e.idx];
                ic = bleIcon(r, isTracker(eng, r->mac), c);
                if (age < 1500 && (newest < 0 || age < na)) { newest = e.idx; na = age; }
            }
            if (scanning && age < 500) t.drawCircle(x, y, 8 + (int)age / 22, TEXT);
            if (e.f & F_DOT) { t.fillCircle(x, y, 2, c); continue; }
            t.fillCircle(x, y, rad, Theme::BLACK); t.drawCircle(x, y, rad, scanning && age < 900 ? TEXT : c); iconBig(t, x - 7 * z / 2, y - 7 * z / 2, ic, c, z);
        }
    }
    // How many, on the left; how long, on the right.
    Theme::bodyFontOn(t);
    snprintf(b, sizeof b, "%u", total); const int cap = g.big ? 40 : 26; const unsigned left = (unsigned)((leftMs + 999) / 1000);
    CardText::big(t, g.x0 + 6, top + 4, b, cap, 60, TEXT); txt(t, "FOUND", g.x0 + 7, top + 8 + cap, LABEL);
    if (scanning) { snprintf(b, sizeof b, "%u", left); const int bw = CardText::bigW(b, cap, 60); CardText::big(t, g.x0 + g.ww - 6 - bw, top + 4, b, cap, 60, HOT); txtR(t, left == 1 ? "SECOND" : "SECONDS", g.x0 + g.ww - 6, top + 8 + cap, LABEL); }
    if (newest >= 0 && scanning) {
        const RawBleResult* r = eng.rawBleAt((uint8_t)newest); char pv[40]; const int gd = distOf(r->rssi);
        snprintf(b, sizeof b, "%s", r->name[0] ? Privacy::name(r->name, pv, sizeof pv) : kindWords(r, isTracker(eng, r->mac)));
        fit(t, b, g.ww - 20); txt(t, b, g.x0 + 6, bot - fh - 3, TEXT); txtR(t, gd == 0 ? "very close" : gd == 1 ? "near" : "far", g.x0 + g.ww - 6, bot - fh - 3, gd ? ON : HOT);
    }
    if (scanning) {
        const int fy = g.bot, fhh = g.y0 + g.wh - g.bot - 1; t.fillRect(g.x0 + 1, fy, g.ww - 2, fhh, Theme::AMBER); snprintf(b, sizeof b, "BACK IN %u S", left);
        txt(t, "ALERTS PAUSED", g.x0 + 5, fy + (fhh - fh) / 2 + 1, Theme::BLACK); txtR(t, b, g.x0 + g.ww - 5, fy + (fhh - fh) / 2 + 1, Theme::BLACK);
    }
    Theme::bodyFontOff(t);
    if (!scanning) foot(t, g, back, "TAP ONE TO OPEN IT", nullptr);
}
}  // namespace feed

static void feedReset() {
    feed::startAt = millis();
    feed::doneAt = feed::rxAt = 0;
    feed::known = 0;
    feed::rssiSum = 0;
    feed::s_entN = feed::s_cntB = feed::s_cntW = feed::s_tab = 0;
    feed::s_map = feed::s_netsIn = feed::s_radarUp = false;
    memset(feed::s_perCh, 0, sizeof feed::s_perCh);
}

void uiRawScanTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool isBle, bool done,
                    uint32_t leftMs, bool backOn, bool advance) {
    int w = t.width();
    int h = t.height();
    const bool ser = Settings::serious();
    const int bodyBottom = Theme::computeButtonBar(w, h).y - 4;

    // Fire Squachy's reactions on the actual moment they happen, not
    // every frame: a new BLE device appearing (WiFi's count only ever
    // jumps once, all at once, when the sweep finishes, so this is
    // BLE-only), and the scan finishing (latched via g_reportedDone so
    // it only fires once per scan, whichever mode).
    if (isBle && !done) {
        uint8_t n = eng.rawBleCount();
        if (n > g_lastBleCount) Squachy::scanReaction(Squachy::ScanMoment::HIT);
        g_lastBleCount = n;
    }
    if (!ser) feed::sync(eng, now, done);
    if (done && !g_reportedDone) {
        g_reportedDone = true;
        const uint8_t n = !ser ? feed::s_entN : isBle ? eng.rawBleCount() : eng.rawWifiCount();
        Squachy::scanReaction(n > 0 ? Squachy::ScanMoment::DONE_FOUND : Squachy::ScanMoment::DONE_EMPTY, 0);
    }

    // The background, dimmed, behind the windows. It starts at the TOP OF THE
    // SCREEN: nothing owns the old title bar's rows now but the corner icons.
    Theme::Palette saved = Theme::dimPaletteForOverlay(179);
    const int bgTop = 0;
if (!Theme::stillBackdrop(t)) switch (Settings::background()) {
        case Settings::Background::STARFIELD: Theme::drawStarfield(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TOASTERS:   Theme::drawFlyingToasters(t, now, bgTop, bodyBottom); break;
        case Settings::Background::AQUARIUM:   Theme::drawAquarium(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TERMINAL:   Theme::drawTerminalLog(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIREFLIES:  Theme::drawFireflies(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIRE:       Theme::drawFire(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SNOWFALL:   Theme::drawSnowfall(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SPECTRUM:   Theme::drawGibson(t, now, bgTop, bodyBottom, eng); break;
        case Settings::Background::SYNTHWAVE: Theme::drawSynthwave(t, now, bgTop, bodyBottom); break;
        case Settings::Background::ALLEY:     Theme::drawAlley(t, now, bgTop, bodyBottom); break;
        // Fills rather than skips -- see the note in drawActiveBackground.
        case Settings::Background::BLACK:      t.fillRect(0, bgTop, t.width(), bodyBottom - bgTop, Theme::BG); break;
        default:                               if (!Theme::drawExtraBackground(t, Settings::background(), now, bgTop, bodyBottom)) Theme::drawDigitalRain(t, now, bgTop, bodyBottom, true); break;
    }
    Theme::restorePalette(saved);
#if defined(SQW_SMALL)
    // The 4 px between the list and the buttons: no background reaches it,
    // and at 135 rows the TRACK panel draws there, so it stayed behind.
    t.fillRect(0, bodyBottom, w, Theme::computeButtonBar(w, h).y - bodyBottom, Theme::BG);
#endif
    char title[32];
    snprintf(title, sizeof(title), !ser ? ">> SCAN <<" : isBle ? ">> BLE SCAN <<" : ">> WIFI SCAN <<");
    Theme::drawTitleBar(t, title);
#if SQW_SERIOUS
    feed::ink();
#endif

    if (!ser) {
        // The radar while it listens and for a moment after, then the list,
        // with the radar a button away.
        using namespace feed;
        if (!done) { doneAt = 0; s_map = false; } else if (!doneAt) doneAt = now ? now : 1;
        if (!done || s_map || now - doneAt < HOLD_MS) {
            radar(t, now, eng, !done, backOn, leftMs, w, h, advance);
            s_openAt = now;
            drawBar(t, B_MAP, done ? "LIST" : nullptr, done);
        } else {
            s_radarUp = false;
            list2(t, now, eng, backOn, w, h, advance);
            drawBar(t, B_MAP, "MAP", true);
        }
        return;
    }

    // While it listens, and for a moment after: the SCAN.LOG window.
    const bool hold = feedHolding(now, isBle, done, eng);
    s_listUp = !(!done || hold);
    if (!s_listUp) {
        drawFeed(t, now, eng, isBle, done, RS_TITLE_BOTTOM - 2, bodyBottom - g_foot, w);
    } else {
        // Inside the RESULTS.LOG window: under its title bar, over its footer
        // (none on the small boards, where every row counts). Two lines of the
        // 8 px font a row.
#if defined(SQW_SMALL)
        const int bottom = bodyBottom - 3 - g_foot;
#else
        const int bottom = bodyBottom - 14 - g_foot;
#endif
        s_list.tick(now);
        drawList(t, eng, isBle, w, h, RS_TITLE_BOTTOM + 14, bottom, 21);
    }
    drawBar(t, B_SWITCH, isBle ? "WIFI" : "BLE", false);
}

// A card for one of the results: the log's own entry when it has one -- a
// tracker, a camera -- else what the scan heard.
static bool cardFor(const DetectionEngine& eng, bool ble, uint8_t idx, uint32_t now, Detection& d) {
    d = Detection();
    if (ble) {
        const RawBleResult* r = eng.rawBleAt(idx);
        if (!r) return false;
        memcpy(d.mac, r->mac, 6);
        d.rssi = r->rssi;
        d.channel = 0;
        snprintf(d.name, sizeof d.name, "%s", r->name);
        d.vendor = r->name[0] ? nullptr : rawBleKindLabel(r->kind);
    } else {
        const uint8_t* bssid = eng.rawWifiBssid(idx);
        if (!bssid) return false;
        memcpy(d.mac, bssid, 6);
        d.rssi = eng.rawWifiRssi(idx);
        d.channel = eng.rawWifiChannel(idx);
        const char* ssid = eng.rawWifiSsid(idx);
        snprintf(d.name, sizeof d.name, "%s", ssid[0] ? ssid : "(hidden)");
    }
    d.type = DetectionType::UNKNOWN;
    d.firstSeen = d.lastSeen = now;
    d.hits = 1;
    d.prevRssi = d.rssi;
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* l = eng.logAt(i);
        if (l && !memcmp(l->mac, d.mac, 6) && (l->channel == 0) == (d.channel == 0)) { d = *l; break; }
    }
    return true;
}

ScanTap uiRawScanTouch(const DetectionEngine& eng, bool isBle, int w, int h, int x, int y, bool valid, bool down, bool up, uint32_t now, Detection& card) {
    const int ly = down ? y : s_touch.y, lx = down ? x : s_touch.x;
    const bool inList = s_listUp && ly >= s_listY && ly < s_listY + s_list.body && lx < s_listX1;
    const ListTouch::Ev e = s_touch.feed(s_list, inList, x, y, valid, down, up, now);
    if (e == ListTouch::NONE) return ScanTap::NONE;
    const int b = Theme::hitStrip(s_touch.x, s_touch.y, w, h, s_barN);
    if (b >= 0) {
        const uint8_t act = s_act[b];
        if (act == B_PREV || act == B_NEXT) { s_list.page(act == B_NEXT ? 1 : -1); return ScanTap::NONE; }
        if (e == ListTouch::AGAIN) return ScanTap::NONE;   // only the page buttons repeat
        if (act == B_MAP) { feed::s_map = !feed::s_map; if (!feed::s_map) feed::doneAt = 1; }
        return act == B_BACK ? ScanTap::BACK : act == B_AGAIN ? ScanTap::AGAIN : act == B_SWITCH ? ScanTap::SWITCH : ScanTap::NONE;
    }
    if (e == ListTouch::AGAIN) return ScanTap::NONE;
    const bool ser = Settings::serious();
    if (inList) {
        const int i = s_list.rowAt(s_touch.y - s_listY);
        if (i < 0) return ScanTap::NONE;
        const feed::Ent& en = feed::s_ent[ser ? 0 : feed::s_row[i]];
        return cardFor(eng, ser ? isBle : !(en.f & feed::F_WIFI), ser ? (uint8_t)i : en.idx, now, card) ? ScanTap::OPEN : ScanTap::NONE;
    }
    if (ser) return ScanTap::NONE;
    if (s_listUp) {
        const feed::SG g = feed::sgeo(w, h);
        if (g.chips && s_touch.y >= g.y0 + 9 && s_touch.y < g.top) { feed::s_tab = (uint8_t)(s_touch.x * 3 / w); s_list.top = 0; feed::listRows(); }
    } else if (feed::s_radarUp && feed::doneAt) {
        const int i = feed::spotAt(s_touch.x, s_touch.y);
        if (i >= 0 && cardFor(eng, !(feed::s_ent[i].f & feed::F_WIFI), feed::s_ent[i].idx, now, card)) return ScanTap::OPEN;
    }
    return ScanTap::NONE;
}
