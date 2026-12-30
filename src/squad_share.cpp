// SquachWatch-CYD -- SQUAD MAP's squad words. See squad_share.h.
#include "squad_share.h"
#include "watch_list.h"
#include "theme.h"
#include <Arduino.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>

#if SQUACH_MESH
#include "meshtalk.h"
#endif
#if defined(CYD_GPS)
#include "gnss.h"
#endif

namespace SquadShare {

static Pin s_pins[PIN_N];
static uint8_t s_pinHead = 0;

// Devices this board shared: a SEEN! for one is news here.
static uint8_t s_mine[8][6];
static uint8_t s_mineN = 0;
// Watched devices a squad mate shared, and who: they hear when this one sees it.
struct From { bool used; uint8_t mac[6]; uint32_t toldMs; };
static From s_from[8];

// A share that came in on a radio task, applied in loop().
struct Pending { volatile bool have; uint8_t mac[6]; bool ble; char who[13]; char name[28]; };
static Pending s_inShare;
struct Toast { volatile bool have; char head[32]; char sub[40]; };
static Toast s_toast;

void begin() {}

const Pin* pins(uint8_t& n) { n = PIN_N; return s_pins; }

static void pinAdd(const char* who, const char* what, int32_t lat7, int32_t lon7, bool mine, uint32_t now) {
    // One pin per person and thing: a newer report replaces it.
    Pin* slot = nullptr;
    for (auto& p : s_pins) if (p.used && !strcmp(p.who, who) && !strcmp(p.what, what)) { slot = &p; break; }
    if (!slot) { slot = &s_pins[s_pinHead]; s_pinHead = (uint8_t)((s_pinHead + 1) % PIN_N); }
    *slot = Pin();
    slot->used = true; slot->mine = mine;
    snprintf(slot->who, sizeof slot->who, "%s", who);
    snprintf(slot->what, sizeof slot->what, "%s", what);
    slot->lat7 = lat7; slot->lon7 = lon7; slot->at = now | 1u;
}

// "-33.86543" -> -338654300. Up to seven decimals; false on anything else.
bool parseCoord(const char* s, int32_t& out7) {
    bool neg = false;
    if (*s == '-') { neg = true; s++; }
    if (!isdigit((unsigned char)*s)) return false;
    long whole = 0;
    while (isdigit((unsigned char)*s)) { whole = whole * 10 + (*s - '0'); s++; if (whole > 180) return false; }
    long frac = 0; int digits = 0;
    if (*s == '.') {
        s++;
        while (isdigit((unsigned char)*s)) { if (digits < 7) { frac = frac * 10 + (*s - '0'); digits++; } s++; }
    }
    if (*s && *s != ' ') return false;
    while (digits < 7) { frac *= 10; digits++; }
    const long v = whole * 10000000L + frac;
    out7 = (int32_t)(neg ? -v : v);
    return true;
}
void formatCoord(int32_t v7, char* out, size_t n) {
    const long a = labs((long)v7);
    snprintf(out, n, "%s%ld.%05ld", v7 < 0 ? "-" : "", a / 10000000L, (a % 10000000L) / 100);
}

static bool hex12(const char* s, uint8_t mac[6]) {
    for (int i = 0; i < 6; i++) {
        char b[3] = { s[i * 2], s[i * 2 + 1], 0 };
        if (!isxdigit((unsigned char)b[0]) || !isxdigit((unsigned char)b[1])) return false;
        mac[i] = (uint8_t)strtol(b, nullptr, 16);
    }
    return true;
}
static bool isMine(const uint8_t* m) {
    for (uint8_t i = 0; i < s_mineN; i++) if (!memcmp(s_mine[i], m, 6)) return true;
    return false;
}
static void toast(const char* head, const char* sub) {
    snprintf(s_toast.head, sizeof s_toast.head, "%s", head);
    snprintf(s_toast.sub, sizeof s_toast.sub, "%s", sub ? sub : "");
    s_toast.have = true;
}

bool onText(const uint8_t[6], const char* from, char* body, size_t cap, uint32_t now) {
    const char* who = (from && from[0]) ? from : "SQUAD";
    uint8_t mac[6];
    if (!strncmp(body, "WATCH! ", 7) && strlen(body) >= 7 + 12 + 2 && hex12(body + 7, mac) &&
        body[19] == ' ' && (body[20] == 'B' || body[20] == 'W')) {
        const char* name = body[21] == ' ' ? body + 22 : "DEVICE";
        if (!s_inShare.have) {
            memcpy(s_inShare.mac, mac, 6);
            s_inShare.ble = body[20] == 'B';
            snprintf(s_inShare.who, sizeof s_inShare.who, "%s", who);
            snprintf(s_inShare.name, sizeof s_inShare.name, "%s", name);
            s_inShare.have = true;
        }
        char words[64];
        snprintf(words, sizeof words, "SHARED A WATCH: %s", name);
        snprintf(body, cap, "%s", words);
        return true;
    }
    if (!strncmp(body, "SEEN! ", 6) && strlen(body) >= 6 + 12 && hex12(body + 6, mac)) {
        int32_t la = 0, lo = 0;
        const char* p = body + 18;
        bool pos = false;
        if (*p == ' ' && parseCoord(p + 1, la)) {
            const char* q = strchr(p + 1, ' ');
            pos = q && parseCoord(q + 1, lo);
        }
        const bool mine = isMine(mac);
        const int wi = WatchList::find(mac, true) >= 0 ? WatchList::find(mac, true) : WatchList::find(mac, false);
        const char* nm = wi >= 0 ? WatchList::name((uint8_t)wi) : "A DEVICE";
        if (pos) pinAdd(who, nm, la, lo, mine, now);
        char words[64];
        snprintf(words, sizeof words, "SAW %s%s", mine ? "YOUR " : "", nm);
        snprintf(body, cap, "%s", words);
        if (mine) { char h[32]; snprintf(h, sizeof h, "%s SAW IT", who); toast(h, nm); }
        return true;
    }
    if (!strncmp(body, "AT! ", 4)) {
        int32_t la = 0, lo = 0;
        const char* q = strchr(body + 4, ' ');
        if (parseCoord(body + 4, la) && q && parseCoord(q + 1, lo)) {
            pinAdd(who, "HERE", la, lo, false, now);
            snprintf(body, cap, "%s", "SHARED THEIR SPOT. SEE SQUAD MAP");
            return true;
        }
    }
    return false;
}

void tick(uint32_t now) {
    if (s_inShare.have) {
        char label[32];
        snprintf(label, sizeof label, "%s %s", s_inShare.who, s_inShare.name);
        const int i = WatchList::add(s_inShare.mac, s_inShare.ble, label, DetectionType::UNKNOWN, now);
        if (i >= 0) {
            for (auto& f : s_from) if (!f.used) { f.used = true; memcpy(f.mac, s_inShare.mac, 6); f.toldMs = 0; break; }
            char h[32]; snprintf(h, sizeof h, "WATCHING FOR %s", s_inShare.who);
            Theme::showToast(h, s_inShare.name, Theme::CYAN, 3000);
        } else {
            Theme::showToast("WATCH LIST FULL", "A squad share did not fit", Theme::AMBER, 3000);
        }
        s_inShare.have = false;
    }
    if (s_toast.have) {
        Theme::showToast(s_toast.head, s_toast.sub, Theme::GREEN, 3500);
        s_toast.have = false;
    }
}

static void cleanName(const char* in, char* out, size_t n) {
    size_t k = 0;
    for (; *in && k + 1 < n; in++) {
        const char c = (char)toupper((unsigned char)*in);
        out[k++] = (isalnum((unsigned char)c) || c == ' ' || c == '.' || c == '-') ? c : ' ';
    }
    out[k] = 0;
}

bool shareWatch(uint8_t i, uint32_t now) {
#if SQUACH_MESH
    const uint8_t* m = WatchList::mac(i);
    if (!m) return false;
    char nm[27]; cleanName(WatchList::name(i), nm, sizeof nm);
    char msg[49];
    snprintf(msg, sizeof msg, "WATCH! %02X%02X%02X%02X%02X%02X %c %s", m[0], m[1], m[2], m[3], m[4], m[5],
             WatchList::ble(i) ? 'B' : 'W', nm);
    if (MeshTalk::sendText(msg, now) != MeshTalk::Send::OK) return false;
    if (!isMine(m) && s_mineN < 8) memcpy(s_mine[s_mineN++], m, 6);
    return true;
#else
    (void)i; (void)now; return false;
#endif
}

void watchSeen(uint8_t i, uint32_t now) {
#if SQUACH_MESH
    const uint8_t* m = WatchList::mac(i);
    if (!m) return;
    for (auto& f : s_from) {
        if (!f.used || memcmp(f.mac, m, 6)) continue;
        if (f.toldMs && now - f.toldMs < 600000) return;   // once in ten minutes
        char msg[49];
        int len = snprintf(msg, sizeof msg, "SEEN! %02X%02X%02X%02X%02X%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
#if defined(CYD_GPS)
        if (Gnss::fresh(now) && Gnss::fix().valid) {
            char la[14], lo[14];
            formatCoord(Gnss::fix().lat7, la, sizeof la); formatCoord(Gnss::fix().lon7, lo, sizeof lo);
            snprintf(msg + len, sizeof msg - len, " %s %s", la, lo);
        }
#endif
        (void)len;
        if (MeshTalk::sendText(msg, now) == MeshTalk::Send::OK) f.toldMs = now | 1u;
        return;
    }
#else
    (void)i; (void)now;
#endif
}

bool shareSpot(uint32_t now) {
#if SQUACH_MESH && defined(CYD_GPS)
    if (!Gnss::fresh(now) || !Gnss::fix().valid) return false;
    char la[14], lo[14], msg[49];
    formatCoord(Gnss::fix().lat7, la, sizeof la); formatCoord(Gnss::fix().lon7, lo, sizeof lo);
    snprintf(msg, sizeof msg, "AT! %s %s", la, lo);
    return MeshTalk::sendText(msg, now) == MeshTalk::Send::OK;
#else
    (void)now; return false;
#endif
}

}  // namespace SquadShare
