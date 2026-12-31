// SERIOUS MODE's screens. See serious.h.
#include "ui_cards.h"
#include "plain_words.h"
#include "serious.h"
#if SQW_SERIOUS
#include "clock.h"
#include "detection.h"
#include "detection_info.h"
#include "privacy.h"
#include "regulars.h"
#include "squachy.h"
#include "theme.h"
#include "trail.h"
#include "ui_clear.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
#if (defined(BOOT_SIGNAL) || !defined(ESP_PLATFORM)) && !defined(SQW_STEPPING_STONE)
const char* const* uiSignalSteps(DetectionType t, const char* title);   // ui_signal.cpp: WHAT TO DO, three lines
#endif

namespace {
// r and g in eighths, b in quarters: what an 8-bit frame can hold.
constexpr uint16_t q(int r, int g, int b) { return (uint16_t)(((r << 2) | (r >> 1)) << 11 | ((g << 3) | g) << 5 | ((b << 3) | (b << 1) | (b >> 1))); }
constexpr uint16_t INK = q(0,0,0), PAN = q(1,1,0), KEY = q(2,2,0), LIN = q(3,3,1), DIM = q(4,4,1), MID = q(5,5,2), TXT = q(7,7,2),
                   AMB = q(7,5,0), RED = q(7,1,0), OKG = q(3,6,1), COOL = q(4,5,1);

void tx(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c) { t.setTextFont(1); t.setTextSize(z); t.setTextWrap(false); t.setTextColor(c); t.setCursor(x, y); t.print(s); }
int  tw(const char* s, int z) { return (int)strlen(s) * 6 * z - z; }
void txr(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c) { tx(t, s, x - tw(s, z), y, z, c); }
void txc(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c) { tx(t, s, x - tw(s, z) / 2, y, z, c); }
void txw(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c, int w) {      // cut to fit
    char b[64]; int n = (w + z) / (6 * z); if (n < 1) return; if (n > 63) n = 63; snprintf(b, (size_t)n + 1, "%s", s); tx(t, b, x, y, z, c);
}
void bold(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c) { tx(t, s, x, y, z, c); tx(t, s, x + 1, y, z, c); }
// A meter's own numerals: seven bars, and only the lit ones: a faint unlit bar
// turns a 5 into an 8.
void seg1(TFT_eSPI& t, int on, int x, int y, int w, int h, int k, uint16_t c) {
    const int m = y + (h - k) / 2; auto bar = [&](int i, int X, int Y, int bw, int bh) { if (on >> i & 1) t.fillRect(X, Y, bw, bh, c); };
    bar(0, x, y, w, k); bar(3, x, m, w, k); bar(6, x, y + h - k, w, k);
    bar(1, x, y, k, m - y + k); bar(2, x + w - k, y, k, m - y + k); bar(4, x, m, k, y + h - m); bar(5, x + w - k, m, k, y + h - m);
}
const uint8_t SEG[] = { 119, 36, 93, 109, 46, 107, 123, 37, 127, 111 };
int segK(int h) { return h * 14 / 100 < 2 ? 2 : h * 14 / 100; }
int segs(TFT_eSPI& t, int v, int x, int y, int h, uint16_t c) {       // -58, or -- for nothing heard; returns the width
    const int w = h * 54 / 100, k = segK(h), x0 = x; const bool none = v <= -100; int n = v < 0 ? -v : v; if (n > 99) n = 99;
    t.fillRect(x, y + (h - k) / 2, w * 6 / 10, k, c); x += w * 6 / 10 + k;
    for (int d = 0; d < 2; d++, x += w + k) seg1(t, none ? 8 : SEG[d ? n % 10 : n / 10], x, y, w, h, k, c);
    return x - k - x0;
}
void clockSegs(TFT_eSPI& t, int a, int b, int cx, int y, int h, uint16_t c, bool lead0) {      // 18:42, centred on what is lit
    const int w = h * 54 / 100, k = segK(h), all = 4 * w + 6 * k; const bool ten = a > 9 || lead0; const int air = !ten ? (a == 1 ? 2 * w : w + k) : a / 10 == 1 ? w - k : 0; int x = cx - (all + air) / 2;
    if (ten) seg1(t, SEG[a / 10 % 10], x, y, w, h, k, c);
    x += w + k; seg1(t, SEG[a % 10], x, y, w, h, k, c); x += w + k;
    t.fillRect(x, y + h * 28 / 100, k, k, c); t.fillRect(x, y + h * 62 / 100, k, k, c); x += 2 * k;
    seg1(t, SEG[b / 10 % 10], x, y, w, h, k, c); x += w + k; seg1(t, SEG[b % 10], x, y, w, h, k, c);
}
int segW(int h) { const int w = h * 54 / 100, k = h * 14 / 100 < 2 ? 2 : h * 14 / 100; return w * 6 / 10 + k + 2 * w + k; }
int fitZ(const char* s, int w, int most) { int z = most; while (z > 1 && tw(s, z) > w) z--; return z; }
void pan(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c = PAN) { t.fillRect(x, y, w, h, c); }
int zOf(TFT_eSPI& t) { const int w = t.width(), h = t.height(), s = w < h ? w : h; return s >= 700 ? 4 : s >= 460 ? 3 : s >= 300 ? 2 : 1; }
uint16_t heat(int dbm) { return dbm >= -60 ? RED : dbm >= -75 ? AMB : COOL; }
// Signal as bars: -95 is none, -35 is full.
void meter(TFT_eSPI& t, int x, int y, int w, int h, int dbm, int step) {
    const int n = w / step, on = (dbm + 95) * n / 60;
    for (int i = 0; i < n; i++) t.fillRect(x + i * step, y, step - 2, h, i < on ? heat(-95 + i * 60 / n + 4) : KEY);
}
// Words into lines `w` wide; the first `skip` are counted, not drawn. Returns
// how many lines there are up to `most` drawn ones, or all of them for most < 0.
int wrap(TFT_eSPI& t, const char* s, int x, int y, int z, uint16_t c, int w, int lh, int most, int skip = 0) {
    const int n = (w + z) / (6 * z); int lines = 0; char b[64];
    while (*s && (most < 0 || lines < most + skip)) {
        int k = (int)strlen(s);
        if (k > n) { k = n; while (k > 0 && s[k] != ' ') k--; if (!k) k = n; }
        if (k > 63) k = 63;
        memcpy(b, s, k); b[k] = 0;
        if (lines >= skip && most > 0) tx(t, b, x, y + (lines - skip) * lh, z, c);
        lines++; s += k;
        while (*s == ' ') s++;
    }
    return lines;
}
struct Group { const char* name; uint32_t types; };
constexpr uint32_t T(DetectionType d) { return 1u << (uint8_t)d; }
using D = DetectionType;
// Worst first: the order of the list, and which one the headline names.
const Group GROUPS[] = {
    { "POLICE GEAR",   T(D::AXON) },
    { "PLATE READERS", T(D::FLOCK) | T(D::ALPR) },
    { "TRACKERS",      T(D::AIRTAG) | T(D::SAMSUNG_TAG) | T(D::GOOGLE_TAG) | T(D::TILE) | T(D::IBEACON) },
    { "HACKING GEAR",  T(D::HACKER) | T(D::DEAUTH) | T(D::EVILTWIN) | T(D::SKIMMER) },
    { "SMART GLASSES", T(D::META) },
    { "DRONES",        T(D::DRONE) },
    { "CAMERAS, MICS", T(D::CAMERA) | T(D::RING) | T(D::LISTENER) | T(D::RAVEN) },
    { "MY ALERTS",     T(D::MINE) | T(D::LORAWAN) },
};
const char* const SHORT[] = { "POLICE", "PLATES", "TRACKERS", "HACKING", "GLASSES", "DRONES", "CAMERAS", "MINE" };
constexpr int GN = sizeof GROUPS / sizeof GROUPS[0];
void ago(uint32_t ms, char* o, size_t n) {
    const uint32_t m = ms / 60000; if (!m) snprintf(o, n, "NOW"); else if (m < 60) snprintf(o, n, "%uM", (unsigned)m); else snprintf(o, n, "%uH", (unsigned)(m / 60));
}
}  // namespace

namespace Serious {
void palette() {
    Theme::BG = INK; Theme::TASKBAR = PAN; Theme::PURPLE = LIN; Theme::CYAN = TXT; Theme::PINK = AMB; Theme::VAPOR_PINK = MID;
    Theme::VAPOR_PURPLE = TXT; Theme::VAPOR_BLUE = COOL; Theme::VAPOR_YELLOW = AMB; Theme::GREEN = OKG; Theme::AMBER = AMB; Theme::RED = RED;
}
static bool s_plain = false;
void plain(bool on) { s_plain = on; }
uint16_t look(uint16_t c) {
    const uint8_t k = Settings::seriousLook(); if (!k || s_plain) return c;
    const int r = (c >> 11) * 255 / 31, g = (c >> 5 & 63) * 255 / 63, b = (c & 31) * 255 / 31, l = (r * 77 + g * 150 + b * 29) >> 8;
    const bool hi0 = r > 200 && g < 60;      // the red of a warning, which has little light of its own
    if (k == 1) { const int v = l < 80 ? l * 7 / 10 : 100 + (l - 80) * 155 / 160 + (hi0 ? 120 : 0); return (uint16_t)((v > 255 ? 31 : v < 0 ? 0 : v >> 3) << 11); }      // night red: brightness only
    const int hi = r > g ? (r > b ? r : b) : (g > b ? g : b), lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
    if (hi - lo > 150) return (uint16_t)((r * 5 / 8) >> 3 << 11 | (g * 5 / 8) >> 2 << 5 | (b * 5 / 8) >> 3);      // a warning stays a strong colour on white
    auto f = [&](int v) { const int o = 255 - l + (v - l) / 2; return o < 0 ? 0 : o > 255 ? 255 : o; };               // daylight: light turned over, colour kept
    return (uint16_t)(f(r) >> 3 << 11 | f(g) >> 2 << 5 | f(b) >> 3);
}
void button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed) {
    char b[24]; const char* s = label; size_t n = strlen(s);
    if (n > 4 && s[0] == '[' && s[n - 1] == ']') { s += 2; n -= 4; }
    if (n > 23) n = 23; memcpy(b, s, n); b[n] = 0;
    pan(t, x, y, w, h, pressed ? AMB : KEY);
    if (tw(b, 1) > w - 4) { static const char* const SH[][2] = { { "WATCH", "WTCH" }, { "SNOOZE", "SNZ" }, { "IGNORE", "IGN" }, { "GOT IT", "OK" } }; for (auto& p : SH) if (!strcmp(b, p[0])) strcpy(b, p[1]); }
    const int z = w >= 66 && h >= 22 ? fitZ(strlen(b) > 5 ? b : "CLEAR", w - 6, h >= 60 && w >= 200 ? 4 : h >= 40 && w >= 130 ? 3 : 2) : 1, tx0 = x + (w - tw(b, z)) / 2;   // a row of narrow ones all match
    (tw(b, z) + 4 <= w ? bold : tx)(t, b, tx0, y + (h - 7 * z) / 2, z, pressed ? INK : TXT);
}

void boot(TFT_eSPI& t, uint32_t now, uint32_t startedAt) {
    const int W = t.width(), H = t.height(), z = zOf(t), m = 10 * z, rz = H >= 200 && W >= 200 ? 2 * z : z; const uint32_t up = now - startedAt;
    pan(t, 0, 0, W, H, INK);
    const int bz = fitZ("SQUACHWATCH", W - 2 * m, 4 * z); int y = H < 200 ? 6 : 12 * z;
    bold(t, "SQUACHWATCH", m, y, bz, TXT); y += 7 * bz + 5 * z; tx(t, FIRMWARE_VERSION, m, y, z, DIM); y += 11 * z; pan(t, m, y, W - 2 * m, z, LIN); y += 9 * z;
    char v[28]; int i = 0; const int step = (H - 14 * z - y) / 6 < 22 * z ? (H - 14 * z - y) / 6 : 22 * z;
    const int kz = rz > 1 && step < 7 * rz + 5 ? rz - 1 : rz;
    auto row = [&](const char* a, const char* b, uint16_t c) { if (up >= (uint32_t)(i * 350)) { tx(t, a, m, y, kz, MID); bold(t, b, W - m - tw(b, kz) - 1, y, kz, c); } y += step; i++; };
    const bool wifi = wifiFramesSeen() > 0, bt = DetectionEngine::bleUp();
    row("WIFI", wifi ? "RUNNING" : "STARTING", wifi ? OKG : AMB); row("BLUETOOTH", bt ? "RUNNING" : "OFF", bt ? OKG : AMB);
    row("SQUAD RADIO", Settings::meshTransmit() ? "ON" : "OFF", Settings::meshTransmit() ? AMB : OKG); row("ALERTS", Settings::minConfidence() == Confidence::LOW_CONF ? "ALL" : "FILTERED", Settings::minConfidence() == Confidence::LOW_CONF ? OKG : AMB);
    if (Clock::isSet()) snprintf(v, sizeof v, "%02u:%02u", Clock::hour(), Clock::minute()); row("CLOCK", Clock::isSet() ? v : "NOT SET", Clock::isSet() ? OKG : AMB);
    uint8_t pct = 0; bool chg = false; if (uiClearBatteryNow(pct, chg)) { snprintf(v, sizeof v, "%u%%", pct); row("BATTERY", v, pct > 25 ? OKG : AMB); }
    const int f = (int)(up * (W - 2 * m) / 3000); pan(t, m, H - 12 * z, W - 2 * m, 4 * z, KEY); pan(t, m, H - 12 * z, f > W - 2 * m ? W - 2 * m : f, 4 * z, AMB);
}

// The danger a row's kind is: red to act on, amber to know about, khaki for the rest.
static uint16_t danger(DetectionType d) {
    for (int g = 0; g < GN; g++) if (GROUPS[g].types & T(d)) return g < 1 ? RED : g < 4 ? AMB : COOL;
    return COOL;
}
void home(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const uint8_t* air, uint8_t head, int top, int bottom) {
    const int W = t.width(), z = zOf(t), m = 4; const bool wide = W / z >= 300;
    pan(t, 0, 0, W, t.height(), INK);
    uint8_t n[GN] = {}; int best[GN]; int near = 0, follow = 0; const Detection* last = nullptr; const Detection* fol = nullptr; for (int& v : best) v = -127;
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i); if (!d || d->restored) continue;
        if (!last || d->lastSeen > last->lastSeen) last = d;
        for (int g = 0; g < GN; g++) if (GROUPS[g].types & T(d->type)) if (d->active) { n[g]++; if (d->rssi > best[g]) best[g] = d->rssi; }
        if (d->active) { near++; if (Trail::following(*d)) { follow++; if (!fol || Trail::spanMin(*d) > Trail::spanMin(*fol)) fol = d; } }
    }
    char b[48], a[8];
    if (Clock::isSet()) snprintf(b, sizeof b, "%02u:%02u", Clock::hour(), Clock::minute()); else strcpy(b, "CLOCK NOT SET");
    { const int k = z > 2 ? 2 : z; bold(t, b, (W - tw(b, k)) / 2, (top - 7 * k) / 2 - 1, k, MID); }
    const bool low = t.height() < 200, slim = W < 200, few = W / z < 200; int y = top; const int hA = low ? 28 : z == 1 ? 40 : 34 * z; int g0 = 0; while (g0 < GN && !n[g0]) g0++;
    const uint16_t bc = follow ? RED : near ? KEY : PAN, ec = g0 < 1 ? RED : g0 < 4 ? AMB : COOL; pan(t, m, y, W - 2 * m, hA, bc); if (near && !follow) pan(t, m, y, 4 * z, hA, ec);
    if (follow) snprintf(b, sizeof b, "%d FOLLOWING YOU", follow); else if (near) snprintf(b, sizeof b, "%d DETECTED", near); else strcpy(b, "NOTHING DETECTED");
    if (slim && near && !follow) snprintf(b, sizeof b, "%d NEAR", near); if (slim && follow) snprintf(b, sizeof b, follow > 9 ? "FOLLOWED" : "%d TAILING", follow); if (slim && !near) strcpy(b, "NOTHING"); const int hz = fitZ(b, W - (slim ? 14 : 14 + 14 * z), low ? 2 : z == 1 ? 3 : 2 * z + 1); tx(t, b, m + 4 + 4 * z, low ? y + 7 : y + (hA - 11 * z - 7 * hz) / 2 + 1, hz, follow ? INK : TXT);
    if (fol) {                                    // which one, and for how long
        const unsigned mn = (unsigned)Trail::spanMin(*fol);
        if (low) { snprintf(b, sizeof b, "%u MIN", mn); txr(t, b, W - m - 8, y + 11, 1, INK); }
        else { snprintf(b, sizeof b, few ? "%s, %u MIN" : "%s, WITH YOU %u MIN", Plain::shortName(*fol), mn); bold(t, b, m + 4 + 4 * z, y + hA - 10 * z, z, INK); }
    }
    else if (low) { if (last) { ago(now - last->lastSeen, a, sizeof a); snprintf(b, sizeof b, "%s, %s", Plain::shortName(*last), a); txr(t, b, W - m - 8, y + 11, 1, follow ? INK : MID); } }
    else if (last) { ago(now - last->lastSeen, a, sizeof a); snprintf(b, sizeof b, few ? "%s, %s" : "LAST: %s, %s", Plain::shortName(*last), a); tx(t, b, m + 4 + 4 * z, y + hA - 10 * z, z, follow ? INK : MID); }
    else tx(t, "NONE SINCE START", m + 8, y + hA - 10 * z, z, MID);
    y += hA + 3;
    // What is here now, one big line a kind, worst first; the kinds that are
    // not here share the last line. Nothing here: the last things heard.
    const int zz = low || slim ? 1 : z == 1 ? 2 : 2 * z - 1, hC = low ? 0 : 18 * z + 8, hS = low ? 0 : 10 * z + 3, rh = low ? 16 : slim ? 22 : 7 * zz + 8, end = low ? bottom : bottom - hC - 3 - hS; int shown = 0, left = 0; for (int g = 0; g < GN; g++) if (n[g]) left++;
    const int fits = (end - y) / rh;
    if (near) for (int g = 0; g < GN; g++) if (n[g]) {
        if (shown == fits - 1 && left > 1) { snprintf(b, sizeof b, "AND %d MORE KINDS", left); pan(t, m, y, W - 2 * m, rh - 3); tx(t, b, m + 11 * z, y + (rh - 3 - 7 * z) / 2, z, TXT); y += rh; break; }
        const uint16_t c = g < 1 ? RED : g < 4 ? AMB : COOL; pan(t, m, y, W - 2 * m, rh - 3); pan(t, m, y, 4 * z, rh - 3, c);
        snprintf(b, sizeof b, "%u", n[g]); const char* gn = low || tw(GROUPS[g].name, zz) + 100 * zz / 2 < W - 12 * z ? GROUPS[g].name : SHORT[g]; const int ty = y + (rh - 3 - 7 * zz) / 2; tx(t, b, m + 11 * z, ty, zz, c); tx(t, gn, m + 11 * z + 16 * zz, ty, zz, TXT);
        snprintf(b, sizeof b, "%d", best[g]); tx(t, b, W - m - 8 - tw(b, zz), ty, zz, heat(best[g])); y += rh; shown++; left--;
    }
    if (!near) {
        const Detection* seenD[4] = {}; int k = 0;
        for (uint8_t i = 0; i < eng.logCount() && k < 4 && k < fits - 1; i++) { const Detection* d = eng.logAt(i); if (d) seenD[k++] = d; }
        if (k) { tx(t, "LAST HEARD", m + 8, y + 5 * z, z, DIM); y += 15 * z; }
        else {                                    // nothing yet: say what it is listening for
            tx(t, "LISTENING FOR", m + 8, y + (low ? 2 : 5 * z), z, DIM); y += low ? 13 : 17 * z; const int rr = (end - y) / (GN / 2) < 10 * zz ? (end - y) / (GN / 2) : 10 * zz;
            const int lz = 9 * zz <= rr ? zz : rr >= 18 ? rr / 9 : 1;
            for (int g = 0; g < GN; g++) tx(t, SHORT[g], m + 8 + (g & 1) * ((W - 2 * m) / 2), y + (g / 2) * rr, lz, MID);
        }
        for (int i = 0; i < k; i++) { const Detection& d = *seenD[i]; char ts[12]; if (d.restored) Clock::formatEpochStamp(d.firstSeen, ts, sizeof ts); else Clock::formatStamp(d.lastSeen, ts, sizeof ts);
            tx(t, Plain::shortName(d), m + 8, y + 2, zz, MID); tx(t, ts, W - m - 8 - tw(ts, zz), y + 2, zz, DIM); y += 9 * zz + 1; }
    }
    if (low) return;
    // One line of state: what this board itself is doing.
    y = bottom - hC - 3 - hS; char v[16]; Clock::formatUptime(v, sizeof v); uint8_t pct = 0; bool chg = false; const bool bat = uiClearBatteryNow(pct, chg);
    snprintf(b, sizeof b, few ? "SQUAD %s" : "SQUAD RADIO %s", Settings::meshTransmit() ? "ON" : "OFF"); tx(t, b, m + 8, y + 3 * z, z, Settings::meshTransmit() ? AMB : MID);
    if (bat) snprintf(b, sizeof b, few ? "BAT %u%%" : "BATTERY %u%%", pct); else if (slim) b[0] = 0; else snprintf(b, sizeof b, "UP %s", v); txr(t, b, W - m - 8, y + 3 * z, z, bat && pct <= 25 ? AMB : MID);
    y += hS; pan(t, m, y, W - 2 * m, hC); int mx = 8; for (int i = 0; i < 60; i++) if (air[i] > mx) mx = air[i];
    for (int i = 0; i < 60; i++) { const int v = air[(head + 1 + i) % 60], h = v * (hC - 12 * z) / mx, x0 = m + 6 + i * (W - 2 * m - 12) / 60, x1 = m + 6 + (i + 1) * (W - 2 * m - 12) / 60; t.fillRect(x0, y + hC - 3 - h, x1 - x0 - 1, h + 1, COOL); }
    tx(t, few ? "TRAFFIC, 1 HOUR" : "BLUETOOTH TRAFFIC, LAST HOUR", m + 8, y + 2 * z, z, DIM);
}

void alert(TFT_eSPI& t, const AlertSkin::Card& c, const Detection& d, const Box* btn, const Box* chips, Box queue) {
    const int W = t.width(), z = zOf(t), m = 4, bottom = btn[0].y - 4; const bool small = t.height() < 200, slim = W < 200;
    pan(t, 0, 0, W, t.height(), INK);
    const uint16_t vc = c.verdict == AlertSkin::Verdict::FOLLOWING ? RED : c.verdict == AlertSkin::Verdict::SPAM ? AMB : KEY, vt = vc == KEY ? TXT : INK;
    const int hV = z == 1 ? 22 : 18 * z; pan(t, 0, 0, W, hV, vc); char b[48];
    { const char* vw = c.verdict != AlertSkin::Verdict::FOLLOWING ? c.verdictWord : W / z >= 230 ? "FOLLOWING YOU" : slim ? "WITH YOU" : "FOLLOWING"; const int vz = fitZ(vw, W - 20 - (c.queue ? 60 : 30 * (slim ? 1 : 2 * z)), 2 * z); bold(t, vw, 8, (hV - 7 * vz) / 2, vz, vt); }
    if (Clock::isSet()) { snprintf(b, sizeof b, "%02u:%02u", Clock::hour(), Clock::minute()); if (!c.queue) { const int cz = slim ? 1 : 2 * z; bold(t, b, W - 6 - tw(b, cz), (hV - 7 * cz) / 2, cz, vt); } }
    int y = hV + 3; const char* nm = tw(c.typeLabel, 2) <= W - 90 ? c.typeLabel : c.typeShort; const int hA = small ? 34 : z == 1 ? 44 : 36 * z, sh = small ? 16 : z == 1 ? 24 : 22 * z; pan(t, m, y, W - 2 * m, hA);
    tx(t, nm, m + 8, y + 6, fitZ(nm, W - 28 - segW(sh), small ? 2 : 3 * z), TXT); txw(t, c.who, m + 8, y + hA - 11 * z, z, MID, W - 28 - tw(c.trend, z));
    { segs(t, c.rssi, W - m - 8 - segW(sh), y + 5, sh, heat(c.rssi)); } txr(t, c.trend, W - m - 8, y + hA - 11 * z, z, c.trendUp ? AMB : MID);
    y += hA + 3; if (small) {                             // two lines: how long it has been with you or when, then the first step
        pan(t, m, y, W - 2 * m, bottom - y); if (c.nStops > 1) snprintf(b, sizeof b, "WITH YOU %u MIN, %u PLACES", (unsigned)Trail::spanMin(d), c.nStops); else txw(t, c.seen, m + 8, y + 4, 1, MID, W - 24);
        if (c.nStops > 1) bold(t, b, m + 8, y + 4, 1, AMB);
#if (defined(BOOT_SIGNAL) || !defined(ESP_PLATFORM)) && !defined(SQW_STEPPING_STONE)
        wrap(t, uiSignalSteps(d.type, DetectionInfo::titleFor(d.type, d.vendor, d.name))[0], m + 8, y + 16, 1, TXT, W - 24, 10, (bottom - y - 14) / 10);
#endif
    }
    else {
        const bool tight = z > 1 && W > t.height(); const int hB = z == 1 ? 60 : tight ? 46 * z : 57 * z; pan(t, m, y, W - 2 * m, hB);
        if (c.nStops > 1) {                       // the places it has been with you, oldest first
            const int most = slim ? 2 : 3, k = c.nStops > most ? most : c.nStops, first = c.nStops - k, cw = (W - 2 * m - 16) / k; int cy = y + 7 * z;
            for (int i = 0; i < k; i++) {
                const AlertSkin::Stop& s = c.stops[first + i]; const int x = m + 8 + i * cw; const bool here = i == k - 1;
                pan(t, x, cy, i < k - 1 ? cw : 7 * z, 2 * z, here ? RED : MID); pan(t, x, cy - 3 * z, 7 * z, 8 * z, here ? RED : MID);
                bold(t, s.time, x, cy + 9 * z, z, TXT); txw(t, s.place, x, cy + 19 * z, z, here ? TXT : MID, cw - 4); if (!tight) txw(t, s.dwell, x, cy + 28 * z, z, DIM, cw - 4);
            }
            snprintf(b, sizeof b, slim ? "%u MIN, %u PLACES" : "WITH YOU %u MIN, %u PLACES", (unsigned)Trail::spanMin(d), c.nStops); tx(t, b, m + 8, y + hB - 10 * z, z, AMB);
        } else { int yy = y + 6 * z; auto row = [&](const char* a, const char* v, uint16_t col) { tx(t, a, m + 8, yy, z, DIM); { const int lx = slim ? 54 : 66 * z; txw(t, v, m + 8 + lx, yy, z, col, W - 2 * m - 12 - lx); } yy += 13 * z; };
        snprintf(b, sizeof b, "%u MIN", (unsigned)Trail::spanMin(d)); row("WITH YOU", b, TXT); snprintf(b, sizeof b, "%u", c.nStops); row("PLACES", b, TXT); row("SEEN", c.seen, TXT); if (!tight) row("MATCH", c.conf, c.confLevel == 2 ? OKG : AMB);
        }
        y += hB + 3; pan(t, m, y, W - 2 * m, bottom - y, KEY); bold(t, "WHAT TO DO", m + 8, y + 5 * z, z, AMB);
#if (defined(BOOT_SIGNAL) || !defined(ESP_PLATFORM)) && !defined(SQW_STEPPING_STONE)
        const char* const* s = uiSignalSteps(d.type, DetectionInfo::titleFor(d.type, d.vendor, d.name)); int ly = y + 16 * z;
        for (int i = 0; i < 3; i++) {                 // a step that would be cut short is left for INFO
            const int need = wrap(t, s[i], 0, 0, z, TXT, W - 2 * m - 16, 0, -1); if (ly + need * 11 * z - 2 * z > bottom) break;
            wrap(t, s[i], m + 8, ly, z, TXT, W - 2 * m - 16, 11 * z, need); ly += need * 11 * z + z;
        }
#endif
    }
    for (int i = 0; i < 5; i++) button(t, btn[i].x, btn[i].y, btn[i].w, btn[i].h, c.btn[i], c.sunk[i] || i == 0);
    if (c.queue) { snprintf(b, sizeof b, "SKIP +%u", c.queue); pan(t, queue.x, queue.y, queue.w, queue.h, AMB); txc(t, b, queue.x + queue.w / 2, queue.y + (queue.h - 7) / 2, 1, INK); }
    if (c.picking) { static const char* const S[] = { "10 MIN", "30 MIN", "1 HOUR", "4 HOURS" }; for (int i = 0; i < 4; i++) { pan(t, chips[i].x - 1, chips[i].y - 1, chips[i].w + 2, chips[i].h + 2, INK); button(t, chips[i].x, chips[i].y, chips[i].w, chips[i].h, S[i], true); } }
}

void hunt(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const Hunt& h, int top, int bottom) {
    const int W = t.width(), z = zOf(t), m = 4; pan(t, 0, 0, W, t.height(), INK); char b[80];
    { const int k = z > 2 ? 2 : fitZ(h.label, W - 80, z); bold(t, h.label, (W - tw(h.label, k)) / 2, (top - 7 * k) / 2 - 1, k, MID); }
    const HuntMeter& hm = eng.huntMeter(); const HuntMeter::State st = hm.state(now); const int n = st == HuntMeter::State::WAITING ? 0 : hm.histCount(), v = st == HuntMeter::State::WAITING ? -100 : hm.level(); const bool small = t.height() < 200, live = st == HuntMeter::State::LIVE;
    int back = 0; for (int i = n > 6 ? n - 6 : 0; i < n && !back; i++) back = hm.histAt(i);   // about five seconds ago; 0 is a second nobody heard it
    if (h.swap) { pan(t, m, top, W - 2 * m, bottom - top, KEY); snprintf(b, sizeof b, "IT WENT QUIET. ONE LIKE IT JUST SHOWED UP AT %d dBm. FOLLOW THAT ONE?", h.swapRssi); { const int k = small || W < 200 ? 1 : 2 * z; wrap(t, b, m + 10, top + 12, k, TXT, W - 28, 10 * k, 9); } }
    else {
        const bool up = t.height() > W; const int dl = live && back ? v - back : 0; const HuntMeter::Trend way = live ? hm.trend() : HuntMeter::Trend::NONE;
        const char* tr = st == HuntMeter::State::WAITING ? "WAITING" : !live ? "NO SIGNAL" : h.caught ? "IN REACH" : way == HuntMeter::Trend::WARMER ? "CLOSER" : way == HuntMeter::Trend::COLDER ? "FARTHER" : "STEADY"; const uint16_t tc = !live ? DIM : h.caught ? RED : way == HuntMeter::Trend::WARMER ? AMB : TXT;
        // Upright: the number, then the word under it. Sideways: side by side.
        const int sh = small ? 28 : up ? (W - 24) * 46 / 100 : (bottom - top) * 48 / 100 - 16 - 11 * z, tz = up ? fitZ("NO SIGNAL", W - 24, 4 * z) : fitZ("NO SIGNAL", W - 34 - segW(sh), 4 * z);
        const int hA = up ? sh + 7 * tz + 11 * z + 28 : sh + 16 + 11 * z - (small ? 3 : 0); pan(t, m, top, W - 2 * m, hA);
        segs(t, v, m + 8, top + 8, sh, live ? heat(v) : DIM);
        if (up) bold(t, tr, m + 8, top + 16 + sh, tz, tc);
        else { const int tx0 = m + 22 + segW(sh); bold(t, tr, tx0, small ? top + 11 : top + 8, tz, tc); if (!small) { snprintf(b, sizeof b, "%+d dB", dl); tx(t, b, tx0, top + 8 + sh - 7 * z, z, MID); } }
        meter(t, m + 8, top + hA - 11 * z, W - 2 * m - 16, 7 * z, v, 8 * z);
        const int y = top + hA + 3, hB = bottom - y; pan(t, m, y, W - 2 * m, hB); if (hB > 30) tx(t, "SIGNAL OVER TIME", m + 8, y + 5, z, DIM);
        const int N = HuntMeter::HIST, bw = W - 2 * m - 16;   // the last minute, a bar a second, now at the right
        for (int i = 0; i < n; i++) { const int r = hm.histAt(i), bh = r ? (r + 100) * (hB - (hB > 40 ? 20 : 6)) / 70 : 0, s = N - n + i, x0 = m + 8 + s * bw / N, x1 = m + 8 + (s + 1) * bw / N; if (bh > 0) t.fillRect(x0, y + hB - 4 - bh, x1 - x0 > 2 ? x1 - x0 - 1 : 1, bh, heat(r)); }
    }
    button(t, h.back.x, h.back.y, h.back.w, h.back.h, h.swap ? "NO" : "BACK", false); button(t, h.stop.x, h.stop.y, h.stop.w, h.stop.h, h.swap ? "YES" : "STOP", false);
}

void logRow(TFT_eSPI& t, const Detection& d, int y, int h, int w) {
    pan(t, 3, y + 1, w - 10, h - 3); const bool old = d.restored; pan(t, 3, y + 1, 4, h - 3, old ? LIN : danger(d.type)); char ts[12], b[40], pv[40]; if (old) Clock::formatEpochStamp(d.firstSeen, ts, sizeof ts); else Clock::formatStamp(d.firstSeen, ts, sizeof ts);
    const char* reg = Regulars::nameFor(d.mac); if (reg) snprintf(b, sizeof b, "%s", reg); else if (d.name[0]) snprintf(b, sizeof b, "%s", Privacy::name(d.name, pv, sizeof pv)); else Privacy::mac(b, sizeof b, d.mac);
    const int cy = y + (h - 1) / 2; const uint16_t c1 = old ? DIM : TXT, c2 = old ? DIM : MID, c3 = old ? DIM : heat(d.rssi); char rs[6]; snprintf(rs, sizeof rs, "%d", d.rssi);
    if (h < 20) { tx(t, Plain::shortName(d), 11, cy - 3, 1, c1); txw(t, b, 72, cy - 3, 1, c2, w - 150); txr(t, rs, w - 14, cy - 3, 1, c3); txr(t, ts, w - 40, cy - 3, 1, c2); return; }
    const int k = h >= 36 ? 2 : 1, y2 = y + h - 4 - 7 * k;
    tx(t, Plain::shortName(d), 12, y + 3, 2, c1); txw(t, b, 12, y2, k, c2, w - 60 * k); txr(t, rs, w - 14, y2, k, c3); txr(t, ts, w - 14, y + (k > 1 ? 3 : 5), k, c2);
}
void desk(TFT_eSPI& t, const DetectionEngine& eng, int32_t leftMs, bool resting, int bottom) {
    const bool H24 = Settings::clock24Hour(); const int W = t.width(), z = zOf(t), m = 4; const bool run = leftMs >= 0, low = t.height() < 200; pan(t, 0, 0, W, t.height(), INK); char b[48];
    int near = 0, follow = 0; for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && !d->restored && d->active) { near++; if (Trail::following(*d)) follow++; } }
    const int hP = low ? 18 : 24 * z, top = 24, room = bottom - hP - 4 - top - (low ? 0 : 22 * z); int h = room, most = (W - 24) * 100 / 300; if (h > most) h = most;      // the digits: as big as the panel takes
    const int y = top + (room - h) / 2, s = run ? leftMs / 1000 : 0; const uint16_t c = !run ? TXT : resting ? OKG : AMB;
    if (run) clockSegs(t, s / 60, s % 60, W / 2, y, h, c, true); else if (Clock::isSet()) clockSegs(t, H24 ? Clock::hour() : (Clock::hour() + 11) % 12 + 1, Clock::minute(), W / 2, y, h, c, H24); else txc(t, "CLOCK NOT SET", W / 2, y + h / 2 - 7, fitZ("CLOCK NOT SET", W - 20, 3 * z), AMB);
    if (run && Clock::isSet()) { snprintf(b, sizeof b, "%s, %02u:%02u", resting ? "BREAK" : "FOCUS", Clock::hour(), Clock::minute()); } else { Clock::formatDate(b, sizeof b); const size_t n = strlen(b); if (!H24 && Clock::isSet()) snprintf(b + n, sizeof b - n, "  %s", Clock::hour() > 11 ? "PM" : "AM"); }
    if (!low) txc(t, b, W / 2, y + h + 8 * z, fitZ(b, W - 8, 2 * z), MID); else txc(t, b, W / 2, 6, 1, MID);
    if (follow) snprintf(b, sizeof b, "%d FOLLOWING YOU", follow); else if (near) snprintf(b, sizeof b, "%d DETECTED", near); else strcpy(b, "NOTHING DETECTED");
    const int Y = bottom - hP, k = fitZ(b, W - 24, low ? 1 : 2 * z); pan(t, m, Y, W - 2 * m, hP, follow ? RED : near ? KEY : PAN); bold(t, b, (W - tw(b, k)) / 2, Y + (hP - 7 * k) / 2, k, follow ? INK : TXT);
}
void logTop(TFT_eSPI& t, const DetectionEngine& eng, int top) {
    int near = 0, follow = 0; for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && !d->restored && d->active) { near++; if (Trail::following(*d)) follow++; } }
    char b[24]; const int W = t.width(), room = W - 76;      // between the menu lines and the moon
    if (follow) { snprintf(b, sizeof b, "%d FOLLOWING YOU", follow); if (tw(b, 1) > room) snprintf(b, sizeof b, follow > 9 ? "FOLLOWED" : "%d TAILING", follow); }
    else if (near) snprintf(b, sizeof b, "%d DETECTED", near); else strcpy(b, room < 120 ? "NOTHING" : "NOTHING DETECTED");
    const int k = fitZ(b, room, 2); if (follow) pan(t, 36, 0, W - 72, top - 2, RED);
    bold(t, b, (W - tw(b, k)) / 2, (top - 2 - 7 * k) / 2, k, follow ? INK : near ? TXT : MID);
}
void logColors(uint16_t o[9]) { const uint16_t c[9] = { LIN, LIN, DIM, KEY, PAN, PAN, TXT, MID, DIM }; memcpy(o, c, sizeof c); }
void logEmpty(TFT_eSPI& t, int top, int bottom) { txc(t, "NO DETECTIONS YET", t.width() / 2, (top + bottom) / 2 - 8, fitZ("NO DETECTIONS YET", t.width() - 20, 2), MID); }

uint8_t info(TFT_eSPI& t, const InfoCard::Card& c, uint8_t page, Box out[3]) {
    const int W = t.width(), H = t.height(), z = zOf(t), m = 4, bh = H >= 300 ? 44 : 36, by = H - bh - 4, hA = z == 1 ? 34 : 29 * z; pan(t, 0, 0, W, H, INK);
    static const char* const SURE[] = { "MAYBE", "LIKELY", "SURE" };
    pan(t, m, m, W - 2 * m, hA); tx(t, c.name, m + 8, m + 6, fitZ(c.name, W - 24 - tw("LIKELY", z), 2 * z), TXT); txw(t, c.head, m + 8, m + hA - 10 * z, z, MID, W - 24);
    const bool slim = W / z < 200; txr(t, SURE[c.conf > 2 ? 2 : c.conf], W - m - 8, m + 6, z, c.conf == 2 ? OKG : AMB);
    const int hT = c.history ? (z == 1 ? 26 : 22 * z) : 0, y1 = m + hA + 3, yT = by - 4 - hT, hD = (slim ? 44 : z == 1 ? 34 : 27) * z, yD = yT - 3 - hD;
    pan(t, m, y1, W - 2 * m, yD - 3 - y1); const int per = (yD - 3 - y1 - 10) / (10 * z), all = wrap(t, c.body, 0, 0, z, TXT, W - 24, 10 * z, -1);
    const uint8_t pages = (uint8_t)((all + per - 1) / (per > 0 ? per : 1)); wrap(t, c.body, m + 8, y1 + 6, z, TXT, W - 24, 10 * z, per, (page < pages ? page : 0) * per);
    pan(t, m, yD, W - 2 * m, hD, KEY); wrap(t, c.tip, m + 8, yD + 4 * z, z, TXT, W - 24, 10 * z, slim ? 4 : z == 1 ? 3 : 2);
    if (hT) { const int cw = (W - 2 * m - 6) / 3; const char* const L[] = { slim ? "SEEN" : "TIMES SEEN", "PLACES", slim ? "FIRST" : "FIRST SEEN" }; const char* const V[] = { c.seen, c.places, c.first };
        for (int i = 0; i < 3; i++) { const int x = m + i * (cw + 3); pan(t, x, yT, cw, hT, i == 1 && c.following ? RED : PAN); tx(t, L[i], x + 6, yT + 3 * z, z, MID); bold(t, V[i], x + 6, yT + 12 * z, z, TXT); } }
    const int nb = pages > 1 ? 3 : 2, bw = (W - 2 * m - (nb - 1) * 3) / nb; int x = m;
    for (int i = 0; i < 3; i++) { if (i == 1 && pages < 2) { out[1] = { 0, 0, 0, 0 }; continue; } static const char* const N[] = { "BACK", "MORE", "GOT IT" }; button(t, x, by, bw, bh, N[i], false); out[i] = { x, by, bw, bh }; x += bw + 3; }
    return pages ? pages : 1;
}
static Box half(int w, int h, int i) {
    const int z = (w < h ? w : h) >= 460 ? 3 : (w < h ? w : h) >= 300 ? 2 : 1, a = 26 * z, b = h - (w < 200 ? 6 : 30 * z);
    return w > h ? Box{ i ? w / 2 + 2 : 4, a, w / 2 - 6, b - a } : Box{ 4, a + i * ((b - a) / 2), w - 8, (b - a) / 2 - 4 };
}
static Box s_start = { 0, 0, 0, 0 };         // empty while the question is up
bool tourHit(int x, int y) { return x >= s_start.x && x < s_start.x + s_start.w && y >= s_start.y && y < s_start.y + s_start.h; }
void tour(TFT_eSPI& t) {
    const int W = t.width(), H = t.height(), z = zOf(t); const bool slim = W / z < 235, low = H < 200;
    pan(t, 0, 0, W, H, INK);
    const int m = 5 * z; int y = m;
    { const char* s = "SERIOUS MODE"; const int k = fitZ(s, W - 2 * m, 2 * z); bold(t, s, m, y, k, AMB); y += 9 * k; }
    if (!low) { tx(t, slim ? "Four things to know" : "Four things and you know it all", m, y + 2 * z, z, MID); y += 12 * z; }
    static const char* const K[][3] = {
        { "SCAN", "Look at everything near you right now", "All that is near you" },
        { "LOG",  "What it caught, newest first",          "What it caught" },
#if defined(STICKS3)
        { "HOLD THE SIDE BUTTON", "Back to this home screen, from anywhere", "Home, from anywhere" },
#elif SQW_GRID
        { "MODE", "Live log, desk clock, radio tools",     "Every other screen" },
#else
        { "MODE", "Summary, live log or desk clock",       "Changes the screen" },
#endif
        { "THE THREE LINES", "Top left: settings and help", "Top left: settings" },
    };
    const int bh = low ? 18 : 24 * z, by = H - bh - 4, step = (by - y - 4) / 4;
    for (int i = 0; i < 4; i++) {
        const int yy = y + 3 + i * step, rh = 19 * z < step - 1 ? 19 * z : step - 1;
        // The names a size up where there is height for it.
        const int k = step >= 34 * z ? fitZ(K[i][0], W - 2 * m - 6 * z, 2 * z) : z, bar = k > z ? rh + 8 * k - 8 * z : rh;
        t.fillRect(m, yy, 2 * z, bar, AMB);
        tx(t, K[i][0], m + 6 * z, yy, k, AMB);
        tx(t, K[i][slim ? 2 : 1], m + 6 * z, yy + 8 * k + 2 * z + (k > z ? z : 0), z, TXT);
    }
    button(t, m, by, W - 2 * m, bh, "START", false);
    s_start = { m, by, W - 2 * m, bh };
}
void ask(TFT_eSPI& t, uint32_t now) {
    s_start = { 0, 0, 0, 0 };
    const int W = t.width(), H = t.height(), z = zOf(t); const bool slim = W < 200; pan(t, 0, 0, W, H, INK);
    { const char* s = slim ? "PICK A LOOK" : "HOW SHOULD IT LOOK?"; const int k = fitZ(s, W - 8, 2 * z); bold(t, s, (W - tw(s, k)) / 2, (26 * z - 7 * k) / 2, k, q(7,7,3)); }
    const Box a = half(W, H, 0), s = half(W, H, 1); const int room = a.h - 40 * z;
    pan(t, a.x, a.y, a.w, a.h, q(3,0,2)); Squachy::drawWaving(t, a.x + a.w / 2, a.y + a.h - 18 * z, now, (float)room / 80.0f, nullptr);
    txc(t, "SQUACHY", a.x + a.w / 2, a.y + 5 * z, 2 * z, q(7,7,3)); txc(t, "JOKES AND ALL", a.x + a.w / 2, a.y + a.h - 11 * z, z, q(7,7,3));
    pan(t, s.x, s.y, s.w, s.h, KEY); txc(t, "SERIOUS", s.x + s.w / 2, s.y + 5 * z, 2 * z, TXT); { const int sh = room < 60 * z ? room - 6 : 60 * z; segs(t, -58, s.x + (s.w - segW(sh)) / 2, s.y + 22 * z + (s.h - 36 * z - sh) / 2, sh, AMB); }
    txc(t, "JUST THE TOOL", s.x + s.w / 2, s.y + s.h - 11 * z, z, TXT);
    if (!slim) { const bool few = W / z < 200; txc(t, few ? "Same alerts either way." : "Same detection. Same alerts.", W / 2, H - 25 * z, z, MID); txc(t, few ? "Change it in Settings." : "Change it any time in Settings.", W / 2, H - 12 * z, z, MID); }
}
int askHit(int x, int y, int w, int h) { for (int i = 0; i < 2; i++) { const Box b = half(w, h, i); if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return i; } return -1; }
}  // namespace Serious
#endif
