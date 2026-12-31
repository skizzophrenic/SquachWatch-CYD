// SquachWatch-CYD — firmware updates over WiFi. See include/ota_wifi.h.
#include "ota_wifi.h"
#include "cold_ram.h"
#if defined(CROWPANEL7)
#include "crowpanel7_backlight.h"
#include "settings.h"
#endif
#include "security.h"
#include "clock.h"
#include "alley_bg.h"     // SQW_ART_PACK
#include "art_packs.h"
#include "outfit_pack.h"  // SQW_WEAR
#include "pack_shelf.h"   // SQW_PACK_SHELF: packs in the board's own flash
#include "ota_move.h"     // SQW_MOVE: the WiFi move onto the updater layout
#include "news_feed.h"    // NEWS FEED: headlines while the boot check is joined
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
#include "updater_screen.h"
#include "art_shelf.h"   // the updater refresh: are its close-ups this build's?
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
#include "mbedtls/sha256.h"
#include "mbedtls_compat.h"
#endif
#include <ctype.h>
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <string.h>

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
#ifndef OTA_WIFI_BASE
#define OTA_WIFI_BASE "http://squachwatch.com/"
#endif

using OtaCore::Fail;

namespace OtaWifi {
namespace {

const char* NVS_NS = "otawifi";
const uint32_t JOIN_TIMEOUT_MS  = 20000;
const uint32_t STALL_TIMEOUT_MS = 15000;
const uint32_t TASK_STACK       = 8192;    // measured 3.2 KB used over a whole plain-HTTP update (was 12 KB, sized for TLS)

volatile State s_state   = State::OFF;
volatile Fail  s_fail    = Fail::NONE;
volatile bool  s_install = false;
volatile bool  s_cancel  = false;
volatile bool  s_downloadStarted = false;
volatile uint32_t s_rx   = 0;
volatile uint32_t s_size = 0;

COLD_RAM Net     s_nets[NET_MAX];
COLD_CLEAR(s_nets);
uint8_t s_netN = 0;

char    s_ssid[33]  = "";
char    s_pass[65]  = "";
bool    s_save      = false;
bool    s_savedRead = false;
bool    s_autoJoin  = false;    // begin() with networks saved: join the best one after the scan
struct Saved { char ssid[33]; SavedResult result; };
COLD_RAM Saved   s_list[SAVED_MAX];
COLD_CLEAR(s_list);
uint8_t s_n = 0, s_use = 0;
char    s_latest[24] = "";
uint8_t s_sig[80];
uint8_t s_sigLen = 0;
#if SQW_MOVE
bool    s_move = false;          // this update moves the board onto the updater layout
uint8_t s_moveSig[80];
uint8_t s_moveSigLen = 0;
#endif

TaskHandle_t s_task       = nullptr;
// What the last fetch from the site ran into, in a few words: shown after the
// failure's own sentence and printed to the log, so a person reporting "it
// won't update" can say which of the ways it was.
char    s_why[28]   = "";

void key(char* out, const char* k, uint8_t i) { snprintf(out, 4, "%s%u", k, (unsigned)i); }

// Keys: n, use, s0..s5 (names), p0..p5 (passwords), r0..r5 (how the last try
// went). A board from before the list had one network under ssid/pass; it
// becomes slot 0 the first time this runs.
void readSaved() {
    if (s_savedRead) return;
    s_savedRead = true;
    Preferences p;
    if (!p.begin(NVS_NS, false)) return;
    if (p.isKey("n")) {
        s_n   = p.getUChar("n", 0);   if (s_n > SAVED_MAX) s_n = SAVED_MAX;
        s_use = p.getUChar("use", 0); if (s_use >= s_n)    s_use = 0;
        for (uint8_t i = 0; i < s_n; i++) {
            char k[4];
            key(k, "s", i);
            strncpy(s_list[i].ssid, p.getString(k, "").c_str(), 32);
            s_list[i].ssid[32] = '\0';
            key(k, "r", i);
            s_list[i].result = (SavedResult)p.getUChar(k, 0);
        }
    } else if (p.isKey("ssid")) {
        strncpy(s_list[0].ssid, p.getString("ssid", "").c_str(), 32);
        s_list[0].ssid[32] = '\0';
        s_list[0].result = SavedResult::UNTRIED;
        if (s_list[0].ssid[0]) {
            s_n = 1; s_use = 0;
            p.putString("s0", s_list[0].ssid);
            p.putString("p0", p.getString("pass", ""));
            p.putUChar("n", 1);
            p.putUChar("use", 0);
            Serial.printf("[ota] wifi: %s moved to the network list\n", s_list[0].ssid);
        }
        p.remove("ssid");
        p.remove("pass");
    }
    p.end();
}

void writeList() {
    Preferences p;
    if (p.begin(NVS_NS, false)) {
        p.putUChar("n", s_n);
        p.putUChar("use", s_use);
        for (uint8_t i = 0; i < s_n; i++) {
            char k[4];
            key(k, "s", i); p.putString(k, s_list[i].ssid);
            key(k, "r", i); p.putUChar(k, (uint8_t)s_list[i].result);
        }
        p.end();
    }
}

bool passAt(uint8_t i, char* out, size_t cap) {
    if (!out || !cap) return false;
    out[0] = '\0';
    if (i >= s_n) return false;
    Preferences p;
    if (!p.begin(NVS_NS, true)) return false;
    char k[4];
    key(k, "p", i);
    strncpy(out, p.getString(k, "").c_str(), cap - 1);
    out[cap - 1] = '\0';
    p.end();
    return true;
}

void setResult(int8_t i, SavedResult r) {
    if (i < 0 || i >= (int8_t)s_n || s_list[i].result == r) return;
    s_list[i].result = r;
    Preferences p;
    if (p.begin(NVS_NS, false)) {
        char k[4];
        key(k, "r", (uint8_t)i);
        p.putUChar(k, (uint8_t)r);
        p.end();
    }
}

void fail(Fail f) {
    if (s_state == State::FAILED) return;
    // A cancel wins. The task can be several seconds inside an HTTP request
    // when end() is called, and whatever it decides on its way out must not
    // put update mode back on a screen the board has already left.
    if (s_cancel) return;
    s_fail  = f;
    s_state = State::FAILED;
    Serial.printf("[ota] wifi update stopped: %s%s%s%s\n", OtaCore::failWords(f),
                  s_why[0] ? " (" : "", s_why, s_why[0] ? ")" : "");
}

void startScan() {
    s_netN = 0;
    WiFi.scanDelete();
    // Passive, for the same reason startRawWifiScan() is: the default is an
    // active scan that probes on every channel. Every AP you could join
    // beacons, and hidden ones were already excluded, so nothing is lost.
    WiFi.scanNetworks(true /* async */, false /* no hidden */, true /* passive */, 150);
    s_state = State::SCANNING;
}

void collectScan(int n) {
    s_netN = 0;
    for (int i = 0; i < n; i++) {
        String name = WiFi.SSID(i);
        if (!name.length()) continue;
        const int8_t rssi = (int8_t)WiFi.RSSI(i);
        const bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
        // One row per name: the same network from two access points is one
        // choice, shown at its strongest.
        int found = -1;
        for (uint8_t k = 0; k < s_netN; k++) if (name == s_nets[k].ssid) { found = k; break; }
        if (found >= 0) {
            if (rssi > s_nets[found].rssi) s_nets[found].rssi = rssi;
            continue;
        }
        Net cand;
        strncpy(cand.ssid, name.c_str(), sizeof cand.ssid - 1);
        cand.ssid[sizeof cand.ssid - 1] = '\0';
        cand.rssi = rssi;
        cand.open = open;
        if (s_netN < NET_MAX) {
            s_nets[s_netN++] = cand;
        } else {
            // Full: replace the weakest if this one is stronger.
            uint8_t weakest = 0;
            for (uint8_t k = 1; k < s_netN; k++) if (s_nets[k].rssi < s_nets[weakest].rssi) weakest = k;
            if (rssi > s_nets[weakest].rssi) s_nets[weakest] = cand;
        }
    }
    // Strongest first.
    for (uint8_t i = 1; i < s_netN; i++)
        for (uint8_t j = i; j > 0 && s_nets[j].rssi > s_nets[j - 1].rssi; j--) {
            Net t = s_nets[j]; s_nets[j] = s_nets[j - 1]; s_nets[j - 1] = t;
        }
    WiFi.scanDelete();
}

// Plain HTTP, on purpose, for the firmware as well as the manifest.
//
// What made this safe was already here: every image is signed, and the board
// refuses one that is not ours or that is older than the one running (see
// OtaCore::finish). TLS was buying secrecy about WHICH public file was being
// downloaded, and charging about 45 KB of flash and a 40 KB contiguous heap
// block for it -- the block that forced the screen buffer to be freed before
// an update could start, on a board whose largest block is 34 KB.
//
// The cost is that somebody on the same network can see which release is
// being fetched, and a network that blocks plain HTTP now blocks updates too.
static WiFiClient* s_plain = nullptr;
WiFiClient* client() {
    if (!s_plain) s_plain = new WiFiClient();
    return s_plain;
}

// ---- Talking to the site ----------------------------------------------------
//
// One GET on a bare WiFiClient, written here (2026-10-06). Arduino's
// HTTPClient did this before, and every way a fetch could go wrong reached
// the screen as the same "couldn't reach squachwatch.com": a hotel's sign-in
// page, a router's filter, a name lookup that failed and a slow minute all
// looked alike, and people who hit one had nothing to go on. This one tells
// them apart, knocks again when the trouble might pass, and reaches the site
// by its fixed addresses when the router cannot look the name up. It is also
// about 9 KB smaller than HTTPClient was.
//
// It understands what GitHub Pages sends: a status line, headers with a
// Content-Length, then the body, and the connection closed when asked.

enum class Got : uint8_t { OK, NO_CONNECT, NO_ANSWER, SIGN_IN, HTTPS_ONLY, BLOCKED, MISSING, SITE_TROUBLE };

struct Reply {
    Got     got    = Got::NO_CONNECT;
    int     code   = 0;     // the HTTP status, 0 when none came back
    int32_t length = -1;    // Content-Length, -1 when the reply had none
};

// squachwatch.com is served by GitHub Pages, whose four addresses are
// published and have not changed since 2018. Used only when the router's name
// lookup fails -- broken, filtered or very slow -- and only for the real site.
const uint8_t PAGES_IP[4][4] = { {185, 199, 108, 153}, {185, 199, 109, 153},
                                 {185, 199, 110, 153}, {185, 199, 111, 153} };
const char*   SITE_HOST = "squachwatch.com";

// OTA_WIFI_BASE taken apart once: "http://host[:port]/prefix/".
char     s_host[48]   = "";
uint16_t s_port       = 80;
char     s_prefix[48] = "/";
bool     s_noName     = false;   // the name lookup failed this session: go straight to the fixed addresses
// The manual check's patience (#85). Some boards -- the 3.2in capacitive
// Sunton above all -- join, and then for several seconds nothing unicast
// reaches them for up to a minute: the name lookup times out, the fixed
// addresses do not connect, or a connection is made and no reply comes.
// Three knocks gave up inside that gap. Until this moment the first contact
// keeps knocking, on a shorter fuse, and asks the name again each time.
uint32_t s_patientUntil = 0;
uint32_t s_joinedAt     = 0;
const uint32_t PATIENCE_MS = 90000;
const uint32_t PATIENT_REPLY_MS = 6000;   // a knock's wait for a reply while patient

void parseBase() {
    if (s_host[0]) return;
    const char* b = OTA_WIFI_BASE;
    if (strncmp(b, "http://", 7) == 0) b += 7;
    const char* slash = strchr(b, '/');
    const char* end   = slash ? slash : b + strlen(b);
    const char* colon = (const char*)memchr(b, ':', (size_t)(end - b));
    size_t n = (size_t)((colon ? colon : end) - b);
    if (n >= sizeof s_host) n = sizeof s_host - 1;
    memcpy(s_host, b, n);
    s_host[n] = '\0';
    if (colon) s_port = (uint16_t)strtoul(colon + 1, nullptr, 10);
    if (slash) { strncpy(s_prefix, slash, sizeof s_prefix - 1); s_prefix[sizeof s_prefix - 1] = '\0'; }
}

// The site itself, with or without "www.".
bool ourHost(const char* h, size_t n) {
    if (n > 4 && strncasecmp(h, "www.", 4) == 0) { h += 4; n -= 4; }
    return n == strlen(s_host) && strncasecmp(h, s_host, n) == 0;
}

// Everything inside `budgetMs`, apart from the name lookup itself, which
// lwIP gives up to 15 s of its own. The boot check passes what is left of
// its few seconds, so a bad network never holds the boot screen longer than
// it did before.
bool connectSite(WiFiClient& c, uint32_t budgetMs) {
    const uint32_t t0 = millis();
    IPAddress ip;
    const bool literal = ip.fromString(s_host);
#ifdef OTA_TEST_NO_DNS
    if (!literal) s_noName = true;   // bench: pretend the router cannot look names up
#endif
    if (literal || !s_noName) {
        if (literal || WiFi.hostByName(s_host, ip)) {
            const uint32_t used = millis() - t0;
            const uint32_t left = used + 1000 < budgetMs ? budgetMs - used : 1000;
            if (c.connect(ip, s_port, (int32_t)(left > 8000 ? 8000 : left))) return true;
            Serial.printf("[ota] %s (%s): no connection\n", s_host, ip.toString().c_str());
            return false;
        }
        Serial.printf("[ota] name lookup for %s failed (asked %s, %s); trying its fixed addresses\n", s_host,
                      WiFi.dnsIP(0).toString().c_str(), WiFi.dnsIP(1).toString().c_str());
        s_noName = true;
    }
    if (strcmp(s_host, SITE_HOST) != 0) return false;
    for (const auto& a : PAGES_IP) {
        const uint32_t used = millis() - t0;
        if (s_cancel || used + 1000 > budgetMs) return false;
        const uint32_t left = budgetMs - used;
        if (c.connect(IPAddress(a[0], a[1], a[2], a[3]), s_port, (int32_t)(left > 4000 ? 4000 : left))) {
            Serial.printf("[ota] connected to %u.%u.%u.%u by fixed address\n", a[0], a[1], a[2], a[3]);
            return true;
        }
    }
    return false;
}

// One line of the reply without its CR LF; anything past `cap` is dropped.
// False when nothing more came in time.
bool readLine(WiFiClient& c, char* out, size_t cap, uint32_t timeoutMs) {
    size_t n = 0;
    uint32_t t0 = millis();
    for (;;) {
        if (c.available() > 0) {
            const int ch = c.read();
            if (ch < 0) continue;
            t0 = millis();
            if (ch == '\n') {
                if (n && out[n - 1] == '\r') n--;
                out[n] = '\0';
                return true;
            }
            if (n < cap - 1) out[n++] = (char)ch;
        } else if (!c.connected()) {
            out[n] = '\0';
            return n > 0;
        } else if (millis() - t0 > timeoutMs || s_cancel) {
            return false;
        } else {
            delay(5);
        }
    }
}

void noteWhy(const Reply& r) {
    switch (r.got) {
        case Got::OK:         s_why[0] = '\0'; return;
        case Got::NO_CONNECT: snprintf(s_why, sizeof s_why, s_noName ? "name lookup failed" : "no connection"); return;
        case Got::NO_ANSWER:  snprintf(s_why, sizeof s_why, r.code ? "reply cut short" : "no reply"); return;
        default:
            if (r.code) snprintf(s_why, sizeof s_why, "HTTP %d", r.code);
            else        snprintf(s_why, sizeof s_why, "not a web reply");
            return;
    }
}

// Connects, asks for `file` and reads the status and headers; on OK the body
// is waiting in `c`. A redirect back to the site itself is followed once.
Reply get(WiFiClient& c, const char* file, uint32_t timeoutMs) {
    parseBase();
    Reply r;
    char path[96];
    snprintf(path, sizeof path, "%s%s", s_prefix, file);
    for (int hop = 0; hop < 2; hop++) {
        c.stop();
        r = Reply();
        if (!connectSite(c, timeoutMs > 20000 ? 20000 : timeoutMs)) { noteWhy(r); return r; }
        const size_t sent = c.printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: SquachWatch/%s\r\nConnection: close\r\n\r\n",
                                     path, s_host, FIRMWARE_VERSION);
        char line[128];
        const uint32_t tw = millis();
        if (!readLine(c, line, sizeof line, timeoutMs)) {
            Serial.printf("[ota] %s: asked (%u bytes sent), nothing back in %lu ms, connected %d\n", file,
                          (unsigned)sent, (unsigned long)(millis() - tw), c.connected() ? 1 : 0);
            r.got = Got::NO_ANSWER; noteWhy(r); return r;
        }
        Serial.printf("[ota] %s: \"%s\" after %lu ms (+%lu ms after the join)\n", file, line,
                      (unsigned long)(millis() - tw), (unsigned long)(millis() - s_joinedAt));
        if (strncmp(line, "HTTP/", 5) == 0) {
            const char* sp = strchr(line, ' ');
            if (sp) r.code = atoi(sp + 1);
        }
        bool html = false, chunked = false;
        char loc[96] = "";
        while (readLine(c, line, sizeof line, timeoutMs) && line[0]) {
            if (strncasecmp(line, "Content-Length:", 15) == 0)          r.length = atol(line + 15);
            else if (strncasecmp(line, "Content-Type:", 13) == 0)       html = strstr(line + 13, "html") != nullptr;
            else if (strncasecmp(line, "Transfer-Encoding:", 18) == 0)  chunked = strstr(line + 18, "chunked") != nullptr;
            else if (strncasecmp(line, "Location:", 9) == 0) {
                const char* v = line + 9;
                while (*v == ' ') v++;
                strncpy(loc, v, sizeof loc - 1);
                loc[sizeof loc - 1] = '\0';
            }
        }
        const int code = r.code;
        if (code == 0)            r.got = Got::BLOCKED;      // something answered, but not a web server
        else if (code == 200)     r.got = html ? Got::SIGN_IN : (chunked ? Got::BLOCKED : Got::OK);
        else if (code >= 300 && code < 400 && loc[0]) {
            // Back to the site (www -> bare name, an old path) is followed;
            // anywhere else is a network putting its own page in the way.
            const char* p = loc;
            bool https = false;
            if (strncasecmp(p, "https://", 8) == 0)     { https = true; p += 8; }
            else if (strncasecmp(p, "http://", 7) == 0) { p += 7; }
            else if (*p == '/')                         { strncpy(path, p, sizeof path - 1); path[sizeof path - 1] = '\0'; continue; }
            const size_t hn = strcspn(p, "/:");
            if (!ourHost(p, hn))  r.got = Got::SIGN_IN;
            else if (https)       r.got = Got::HTTPS_ONLY;
            else {
                const char* rest = strchr(p, '/');
                strncpy(path, rest ? rest : "/", sizeof path - 1);
                path[sizeof path - 1] = '\0';
                Serial.printf("[ota] HTTP %d, following to %s\n", code, path);
                continue;
            }
        }
        else if (code == 401 || code == 407 || code == 511 || (code >= 300 && code < 400)) r.got = Got::SIGN_IN;
        else if (code == 404)     r.got = Got::MISSING;
        else if (code >= 500)     r.got = Got::SITE_TROUBLE;
        else                      r.got = Got::BLOCKED;
        if (r.got != Got::OK) Serial.printf("[ota] %s: HTTP %d%s%s%s\n", file, code, html ? ", a web page" : "",
                                            loc[0] ? ", to " : "", loc);
        noteWhy(r);
        return r;
    }
    r.got = Got::BLOCKED;    // redirected round in a circle
    noteWhy(r);
    return r;
}

// get(), knocking again when the trouble might pass: no connection, no reply,
// or the site's own server error. Not a sign-in page or a refusal -- those
// will say the same thing a second later.
Reply getTries(WiFiClient& c, const char* file, uint32_t timeoutMs, uint8_t tries) {
    Reply r;
    for (uint8_t i = 0;; i++) {
        const bool waiting = (int32_t)(s_patientUntil - millis()) > 0;
        r = get(c, file, waiting && timeoutMs > PATIENT_REPLY_MS ? PATIENT_REPLY_MS : timeoutMs);
        const bool again = r.got == Got::NO_CONNECT || r.got == Got::NO_ANSWER || r.got == Got::SITE_TROUBLE;
        // Past the usual three only while a manual check is still waiting
        // for the network to carry anything at all.
        const bool patient = (r.got == Got::NO_CONNECT || r.got == Got::NO_ANSWER) &&
                             (int32_t)(s_patientUntil - millis()) > 0;
        if (!again || s_cancel || (i + 1 >= tries && !patient) || i >= 30) break;
        Serial.printf("[ota] %s: %s at +%lu ms after the join, trying again\n", file, s_why,
                      (unsigned long)(millis() - s_joinedAt));
        c.stop();
        if (patient) s_noName = false;   // the router may answer names by now
        delay(i < 2 ? 2000u * (i + 1) : 5000u);
    }
    if (r.got == Got::OK) s_patientUntil = 0;   // the network works: later files get the usual three
    return r;
}

Fail failFor(Got g) {
    switch (g) {
        case Got::SIGN_IN:      return Fail::SIGN_IN;
        case Got::HTTPS_ONLY:   return Fail::HTTPS_ONLY;
        case Got::BLOCKED:      return Fail::NET_BLOCKED;
        case Got::NO_ANSWER:    return Fail::SITE_SLOW;
        case Got::SITE_TROUBLE: return Fail::SITE_DOWN;
        case Got::MISSING:      return Fail::NOT_SIGNED;
        default:                return Fail::NO_SITE;
    }
}

// A small file into `out`; OK only when all of it arrived.
Reply getSmall(const char* file, uint8_t* out, size_t cap, size_t& len) {
    len = 0;
    WiFiClient& c = *client();
    Reply r = getTries(c, file, STALL_TIMEOUT_MS, 3);
    if (r.got == Got::OK) {
        uint32_t t0 = millis();
        while (len < cap && (r.length < 0 || (int32_t)len < r.length) && millis() - t0 < STALL_TIMEOUT_MS) {
            const int a = c.available();
            if (a > 0) {
                const int n = c.read(out + len, (size_t)a < cap - len ? (size_t)a : cap - len);
                if (n > 0) { len += (size_t)n; t0 = millis(); }
            } else if (!c.connected()) {
                break;
            } else {
                delay(5);
            }
        }
        if (r.length >= 0 && (int32_t)len < r.length && len < cap) { r.got = Got::NO_ANSWER; noteWhy(r); }
    }
    c.stop();
    return r;
}

// Pulls "version": "1.7.2" out of a flasher manifest without a JSON library.
bool parseVersion(const char* body, char* out, size_t cap) {
    const char* k = strstr(body, "\"version\"");
    if (!k) return false;
    const char* q = strchr(k + 9, '"');
    if (!q) return false;
    const char* e = strchr(q + 1, '"');
    if (!e || e == q + 1) return false;
    size_t n = (size_t)(e - (q + 1));
    const bool addV = q[1] != 'v';
    if (n + (addV ? 1 : 0) >= cap) return false;
    size_t o = 0;
    if (addV) out[o++] = 'v';
    memcpy(out + o, q + 1, n);
    out[o + n] = '\0';
    return true;
}

// The two fields the flasher's manifest carries for the board itself, both
// optional: "release_name", and "whats_new" as an array of short strings.
// Everything else in that file is for the browser flasher, which ignores
// what it does not know, exactly as this does.
// One JSON string, from its opening quote. Escapes are read, not copied: the
// workflow writes these with json.dump, which turns a quote into \" and
// anything past ASCII into \uXXXX -- taken raw, a quote ended the line early
// and scrambled every line after it. The board's fonts are ASCII, so an
// escaped character past it comes out as '?'. Copies what fits into `out`
// and returns the character after the closing quote, or nullptr.
static const char* jsonString(const char* q, char* out, size_t cap) {
    if (!q || *q != '"' || !cap) return nullptr;
    size_t o = 0;
    for (const char* p = q + 1; *p; p++) {
        char c = *p;
        if (c == '"') { out[o] = '\0'; return p + 1; }
        if (c == '\\') {
            const char e = *++p;
            if (!e) break;
            if (e == 'u') {
                int v = 0, d = 0;
                for (; d < 4 && isxdigit((unsigned char)p[1]); d++, p++)
                    v = v * 16 + (isdigit((unsigned char)p[1]) ? p[1] - '0' : (tolower((unsigned char)p[1]) - 'a' + 10));
                c = (d == 4 && v >= 0x20 && v < 0x7F) ? (char)v : '?';
            } else {
                c = (e == 'n' || e == 't' || e == 'r') ? ' ' : e;   // \" \\ \/ are the character itself
            }
        }
        if (o + 1 < cap) out[o++] = c;
    }
    out[o] = '\0';
    return nullptr;
}

void parseRelease(const char* body) {
    char name[20] = "";
    if (const char* k = strstr(body, "\"release_name\"")) {
        const char* p = k + 14;
        while (*p == ' ' || *p == ':') p++;
        jsonString(p, name, sizeof name);
    }
    char lines[OtaCore::NEWS_MAX][40];
    const char* ptr[OtaCore::NEWS_MAX];
    uint8_t n = 0;
    if (const char* a = strstr(body, "\"whats_new\"")) {
        const char* p = strchr(a + 11, '[');
        // String by string, not "everything before the first ]": a bracket
        // inside a line of the notes is part of the line.
        while (p && n < OtaCore::NEWS_MAX) {
            p++;
            while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t') p++;
            if (*p != '"') break;
            p = jsonString(p, lines[n], sizeof lines[0]);
            ptr[n] = lines[n];
            n++;
            if (p) p--;                   // the loop steps over it
        }
    }
    if (name[0] || n) OtaCore::noteRelease(name, ptr, n);
}

bool join() {
    s_state = State::CONNECTING;
    Serial.printf("[ota] joining %s\n", s_ssid);
    WiFi.begin(s_ssid, s_pass[0] ? s_pass : nullptr);
    const uint32_t t0 = millis();
    wl_status_t st = WiFi.status();
    while (st != WL_CONNECTED && millis() - t0 < JOIN_TIMEOUT_MS && !s_cancel) {
        if (st == WL_CONNECT_FAILED) break;
        delay(100);
        st = WiFi.status();
    }
    if (s_cancel) return false;
    if (st != WL_CONNECTED) {
        setResult(savedIndexOf(s_ssid), st == WL_NO_SSID_AVAIL ? SavedResult::NOT_FOUND : SavedResult::BAD_PASSWORD);
        fail(st == WL_NO_SSID_AVAIL ? Fail::WIFI_NOT_FOUND : Fail::WIFI_PASSWORD);
        return false;
    }
    Serial.printf("[ota] joined %s as %s, signal %d dBm\n", s_ssid, WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
    s_joinedAt     = millis();
    s_patientUntil = s_joinedAt + PATIENCE_MS;
    // The clock rides along: one NTP round trip while the radio is up anyway.
    Clock::syncWait(1500);
    if (s_save && !saveNetwork(s_ssid, s_pass))
        Serial.println("[ota] wifi: the network list is full, not saved");
    setResult(savedIndexOf(s_ssid), SavedResult::JOINED);
    return true;
}

#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
// ---- The updater refresh ----------------------------------------------------
//
// SquachWatch on the updater layout borrows the Max Headroom close-ups from
// the updater's flash (updater_screen.cpp, findShared), and the updater only
// ever came by USB or the one-time WiFi move. So SquachWatch now keeps it in
// step itself, writing the site's <env>-updater.bin (signed for
// "<env>:updater", like the move's) into the updater's slot:
//   - before every WiFi update, when the updater here is not the release
//     being installed (download(): the new updater then installs it), and
//   - at the boot check and on the UPDATE screen, when this release is the
//     site's latest and the updater here lacks its close-ups (a board that
//     took this release from an older updater).
//
// Safe to cut at any point: SquachWatch runs from app0, never from the slot
// it writes, so it always starts again. A slot left half-written, or one
// that fails a check, has its first sector erased so it can never start, and
// SquachWatch will not hand over to it (handToUpdater: set_boot_partition
// checks the whole image first); the next try writes it again. Never while
// this SquachWatch is on trial: a rollback then would land on the updater.
bool s_refreshing = false;
bool s_freshUpdater = false;   // written this session: the site's latest, already in place
void (*s_noteHook)(const char*) = nullptr;
void note(const char* m) { if (s_noteHook) s_noteHook(m); }

const esp_partition_t* updaterSlot() {
    return esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, "updater");
}
bool updaterVerifies(const esp_partition_t* p) {
    esp_partition_pos_t pos = { p->address, p->size };
    esp_image_metadata_t md = {};
    return esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &md) == ESP_OK;
}
void spoil(const esp_partition_t* p) { esp_partition_erase_range(p, 0, 4096); }
const char* bare(const char* v) { return (v && (*v == 'v' || *v == 'V')) ? v + 1 : (v ? v : ""); }
bool onTrial() {
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
}
// The release the updater here was built for.
bool updaterIs(const esp_partition_t* up, const char* version) {
    esp_app_desc_t d;
    return esp_ota_get_partition_description(up, &d) == ESP_OK && strcmp(bare(d.version), bare(version)) == 0;
}

// The site's updater into the slot. NONE only once it is written, signed
// and whole.
Fail writeUpdater(const esp_partition_t* up) {
    s_refreshing = true;
    s_rx = s_size = 0;
    note("UPDATING THE UPDATER (ONCE)");
    char file[48];
    uint8_t sig[80];
    size_t sigLen = 0;
    snprintf(file, sizeof file, "%s-updater.sig", OtaCore::buildName());
    Reply r = getSmall(file, sig, sizeof sig, sigLen);
    if (r.got != Got::OK) { s_refreshing = false; Serial.printf("[ota] updater refresh: no signature (%s)\n", s_why); return failFor(r.got); }
    if (sigLen < 8 || sigLen >= sizeof sig) { s_refreshing = false; return Fail::NOT_SIGNED; }
    WiFiClient& c = *client();
    snprintf(file, sizeof file, "%s-updater.bin", OtaCore::buildName());
    r = getTries(c, file, STALL_TIMEOUT_MS, 3);
    if (r.got != Got::OK || r.length < 1024 || (uint32_t)r.length > up->size) {
        c.stop();
        s_refreshing = false;
        Serial.printf("[ota] updater refresh: no updater file (%s, %ld bytes)\n", s_why, (long)r.length);
        return r.got != Got::OK ? failFor(r.got) : Fail::TOO_BIG;
    }
    const uint32_t size = (uint32_t)r.length, t0 = millis();
    uint8_t* buf = (uint8_t*)malloc(4096);
    if (!buf) { c.stop(); s_refreshing = false; return Fail::LOW_MEMORY; }
    s_size = size;
    Serial.printf("[ota] updater refresh: %lu bytes into the updater's slot\n", (unsigned long)size);
    // From here the slot is incomplete until every check below has passed.
    Shelf::forget(true);   // the show reads its letters out of this slot
    // Erased a block ahead of the writing, not all of it first: that is two and a half seconds of
    // nothing on the bar while the site is already sending.
    const uint32_t BLK = 64 * 1024;
    uint32_t erased = 0;
    Fail f = Fail::NONE;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    sqw_sha256_starts(&sha, 0);
    static const char PREFIX[] = "SQWOTA1\n";
    sqw_sha256_update(&sha, (const uint8_t*)PREFIX, sizeof PREFIX - 1);
    sqw_sha256_update(&sha, (const uint8_t*)OtaCore::buildName(), strlen(OtaCore::buildName()));
    sqw_sha256_update(&sha, (const uint8_t*)":updater\n", 9);
    uint32_t got = 0, last = millis();
    uint8_t shown = 0;
    while (f == Fail::NONE && got < size) {
        if (s_cancel) { f = Fail::CANCELLED; break; }
        const int a = c.available();
        if (a <= 0) {
            if (!c.connected()) { f = Fail::LOST_CONNECTION; break; }
            if (millis() - last > STALL_TIMEOUT_MS) { f = Fail::TIMEOUT; break; }
            delay(2);
            continue;
        }
        size_t want = (size_t)a < 4096 ? (size_t)a : 4096;
        if (want > size - got) want = size - got;
        const int n = c.read(buf, want);
        if (n <= 0) continue;
        if (got == 0 && buf[0] != 0xE9) { f = Fail::NOT_FIRMWARE; break; }   // not an ESP32 program
        while (f == Fail::NONE && erased < got + (uint32_t)n) {
            if (esp_partition_erase_range(up, erased, BLK) != ESP_OK) f = Fail::WRITE_ERROR;
            erased += BLK;
        }
        if (f != Fail::NONE) break;
        if (esp_partition_write(up, got, buf, (size_t)n) != ESP_OK) { f = Fail::WRITE_ERROR; break; }
        sqw_sha256_update(&sha, buf, (size_t)n);
        got += (uint32_t)n;
        s_rx = got;
        last = millis();
        const uint8_t q = (uint8_t)(got * 4 / size);
        if (q != shown) {
            shown = q;
            char m[40];
            snprintf(m, sizeof m, "UPDATING THE UPDATER %u%%", (unsigned)(got * 100 / size));
            note(m);
        }
    }
    c.stop();
    free(buf);
    uint8_t hash[32];
    sqw_sha256_finish(&sha, hash);
    mbedtls_sha256_free(&sha);
    if (f == Fail::NONE && got != size) f = Fail::LOST_CONNECTION;
#if defined(SQW_BENCH_UNSIGNED)
    if (f == Fail::NONE) Serial.println("[ota] BENCH BUILD: updater refresh signature not checked");
#else
    if (f == Fail::NONE) {
        const int rc = OtaCore::checkSig(hash, sig, sigLen);
        if (rc != 0) { Serial.printf("[ota] updater refresh: the signature failed (-0x%04x)\n", (unsigned)-rc); f = Fail::BAD_SIGNATURE; }
    }
#endif
    if (f == Fail::NONE && !updaterVerifies(up)) f = Fail::DAMAGED;
    if (f != Fail::NONE) {
        spoil(up);
        Shelf::forget();
        Serial.printf("[ota] updater refresh: stopped at %lu of %lu bytes (fail %u); next try starts over\n",
                      (unsigned long)got, (unsigned long)size, (unsigned)f);
    } else {
        UpdScreen::forgetArt();
        s_freshUpdater = true;
        Serial.printf("[ota] updater refresh: done, %lu bytes in %lu ms; close-ups %s\n", (unsigned long)size,
                      (unsigned long)(millis() - t0), UpdScreen::artReady() ? "found" : "not this build's");
    }
    s_refreshing = false;
    return f;
}

// The boot check and the UPDATE screen: this release is the site's latest,
// so its updater is there, and the one here lacks its close-ups (or does not
// verify at all). A working updater gets three tries a release; a broken one
// is mended every time, since updates wait on it.
void refreshUpdater(const char* siteLatest) {
    const esp_partition_t* up = updaterSlot();
    if (!up) return;
    const bool works = updaterVerifies(up);
    if (works && UpdScreen::artReady()) return;
    if (strcmp(bare(siteLatest), bare(FIRMWARE_VERSION)) != 0) {
        Serial.printf("[ota] updater refresh: the site has %s, this is %s; not now\n", *bare(siteLatest) ? bare(siteLatest) : "nothing", bare(FIRMWARE_VERSION));
        return;
    }
    if (onTrial()) { Serial.println("[ota] updater refresh: SquachWatch is still on trial; next start"); return; }
    Preferences pr;
    if (works && pr.begin("sqwart", false)) {
        const uint8_t n = pr.getString("tryv", "") == bare(FIRMWARE_VERSION) ? pr.getUChar("tryn", 0) : 0;
        if (n >= 3) { pr.end(); Serial.println("[ota] updater refresh: three tries, no more"); return; }
        pr.putString("tryv", bare(FIRMWARE_VERSION));
        pr.putUChar("tryn", (uint8_t)(n + 1));
        pr.end();
    }
    Serial.printf("[ota] updater refresh: %s\n", works ? "the updater here is older" : "the updater here does not verify");
    if (writeUpdater(up) == Fail::NONE && UpdScreen::artReady() && pr.begin("sqwart", false)) {
        pr.remove("tryv"); pr.remove("tryn"); pr.end();
    }
}
#endif  // SQW_SHARE_HEADS

bool check() {
    s_state = State::CHECKING;
    Serial.printf("[ota] checking %s, largest block %lu\n", OTA_WIFI_BASE,
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    uint8_t body[1024];
    size_t  len = 0;
    char file[48];
    snprintf(file, sizeof file, "manifest-%s.json", OtaCore::buildName());
    Reply r = getSmall(file, body, sizeof body - 1, len);
    if (r.got != Got::OK) { fail(failFor(r.got)); return false; }
    body[len] = '\0';
    if (!parseVersion((const char*)body, s_latest, sizeof s_latest)) {
        snprintf(s_why, sizeof s_why, "unreadable manifest");
        fail(Fail::NET_BLOCKED);
        return false;
    }

    snprintf(file, sizeof file, "%s-firmware.sig", OtaCore::buildName());
    r = getSmall(file, s_sig, sizeof s_sig, len);
    if (r.got != Got::OK) { fail(failFor(r.got)); return false; }
    if (len < 8 || len >= sizeof s_sig) {
        Serial.printf("[ota] signature: %u bytes\n", (unsigned)len);
        fail(Fail::NOT_SIGNED);
        return false;
    }
    s_sigLen = (uint8_t)len;
    Serial.printf("[ota] latest is %s, running %s\n", s_latest, FIRMWARE_VERSION);
#if SQW_MOVE
    // A two-slot board whose site offers the updater moves while it updates.
    s_move = false;
    if (OtaMove::can()) {
        snprintf(file, sizeof file, "%s-updater.sig", OtaMove::target());
        r = getSmall(file, s_moveSig, sizeof s_moveSig, len);
        if (r.got == Got::OK && len >= 8 && len < sizeof s_moveSig) {
            s_moveSigLen = (uint8_t)len;
            s_move = true;
            Serial.printf("[move] the site offers the updater: this update moves the board (%s)\n",
                          OtaMove::downloadsAfter() ? "map A, SquachWatch downloaded after" : "map B, SquachWatch stays");
        }
    }
#endif
    return true;
}

#if SQW_ART_PACK
// ---- Art packs, while the network is up anyway -----------------------------
//
// After the firmware check: packs/packs.json from the site (what
// tools/pack_index.py writes for the flasher page), and every pack the card
// lacks or holds an older copy of comes down into NAME.NEW, is checked
// against the list's CRC, and goes into place from the main loop
// (ArtPacks::finish). Nothing here fails the update: a site without the
// list, a board without a card, a pack that broke off half-way -- each is a
// few words on the READY screen and the firmware carries on as before.

const uint8_t PACK_MAX = 8;
struct PackInfo { char file[16]; char name[24]; uint32_t size, crc, bodyCrc; };

// "key": "value" or "key": number inside one object [b, e).
static bool jsonField(const char* b, const char* e, const char* key, char* out, size_t cap) {
    char k[16];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(b, k);
    if (!p || p >= e) return false;
    const char* v = p + strlen(k);
    while (v < e && (*v == ' ' || *v == ':')) v++;
    if (v >= e) return false;
    if (*v == '"') return jsonString(v, out, cap) != nullptr;
    size_t n = 0;
    while (v < e && n + 1 < cap && isdigit((unsigned char)*v)) out[n++] = *v++;
    out[n] = '\0';
    return n > 0;
}

uint8_t parsePacks(const char* body, PackInfo* out) {
    uint8_t n = 0;
    for (const char* b = strchr(body, '{'); b && n < PACK_MAX; b = strchr(b + 1, '{')) {
        const char* e = strchr(b, '}');
        if (!e) break;
        PackInfo& pk = out[n];
        char num[16];
        if (!jsonField(b, e, "file", pk.file, sizeof pk.file)) continue;
        if (!jsonField(b, e, "name", pk.name, sizeof pk.name)) strncpy(pk.name, pk.file, sizeof pk.name);
        pk.name[sizeof pk.name - 1] = '\0';
        pk.size    = jsonField(b, e, "size", num, sizeof num) ? strtoul(num, nullptr, 10) : 0;
        pk.crc     = jsonField(b, e, "crc", num, sizeof num) ? strtoul(num, nullptr, 16) : 0;
        pk.bodyCrc = jsonField(b, e, "body_crc", num, sizeof num) ? strtoul(num, nullptr, 16) : 0;
        // NAME.PAK and nothing else: the name is all the card ever sees.
        const size_t len = strlen(pk.file);
        if (len < 5 || len > 12 || strcasecmp(pk.file + len - 4, ".PAK") != 0 || !pk.size) continue;
        pk.file[len - 4] = '\0';
        for (char* c = pk.file; *c; c++) *c = (char)toupper((unsigned char)*c);
        n++;
        b = e;
    }
    return n;
}

char s_packsNote[40]  = "";
char s_packsName[24]  = "";

uint32_t packCrc32(uint32_t c, const uint8_t* p, size_t n) {
    c = ~c;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

// One pack from the site into the card. True once it is in place.
bool fetchPack(const PackInfo& pk, uint8_t* buf, size_t cap) {
    char file[32];
    snprintf(file, sizeof file, "packs/%s.PAK", pk.file);
    WiFiClient& c = *client();
    const Reply r = getTries(c, file, STALL_TIMEOUT_MS, 3);
    if (r.got != Got::OK || r.length != (int32_t)pk.size) {
        Serial.printf("[pack] %s: %s, size %ld of %lu\n", file, r.got == Got::OK ? "wrong size" : s_why,
                      (long)r.length, (unsigned long)pk.size);
        c.stop();
        return false;
    }
    const int fd = ArtPacks::newFile(pk.file);
    if (fd < 0) { c.stop(); Serial.printf("[pack] %s: nowhere to write it\n", pk.file); return false; }
    s_rx = 0;
    s_size = pk.size;
    uint32_t crc = 0, last = millis();
    const uint32_t t0 = millis();
    bool ok = true;
    while (s_rx < s_size && !s_cancel) {
        const int a = c.available();
        if (a <= 0) {
            if (!c.connected() || millis() - last > STALL_TIMEOUT_MS) { ok = false; break; }
            delay(5);
            continue;
        }
        size_t want = (size_t)a < cap ? (size_t)a : cap;
        if (want > s_size - s_rx) want = s_size - s_rx;
        const int n = c.read(buf, want);
        if (n <= 0) continue;
        if (!ArtPacks::write(fd, buf, (size_t)n)) { ok = false; snprintf(s_packsNote, sizeof s_packsNote, SQW_PACK_SHELF ? "NO ROOM FOR PACKS" : "SD CARD FULL?"); break; }
        crc = packCrc32(crc, buf, (size_t)n);
        s_rx += (uint32_t)n;
        last = millis();
    }
    c.stop();
    ok = ok && !s_cancel && s_rx == s_size && crc == pk.crc;
    Serial.printf("[pack] %s: %lu of %lu bytes in %lu ms, crc %08lx%s\n", pk.file, (unsigned long)s_rx,
                  (unsigned long)s_size, (unsigned long)(millis() - t0), (unsigned long)crc,
                  crc == pk.crc ? "" : " (wrong)");
    return ArtPacks::finish(fd, pk.file, ok);
}

void syncPacks() {
    s_packsNote[0] = s_packsName[0] = '\0';
    if (!ArtPacks::cardIn()) { snprintf(s_packsNote, sizeof s_packsNote, "NO SD CARD"); return; }
    s_state = State::PACKS;
    s_rx = s_size = 0;
    // The list, then the buffer the packs come through: one at a time, so
    // the board never holds more than a few KB of either.
    char* body = (char*)malloc(2048);
    if (!body) { snprintf(s_packsNote, sizeof s_packsNote, "NOT ENOUGH MEMORY"); return; }
    size_t len = 0;
    const Reply r = getSmall("packs/packs.json", (uint8_t*)body, 2047, len);
    PackInfo packs[PACK_MAX];
    uint8_t n = 0;
    if (r.got == Got::OK) { body[len] = '\0'; n = parsePacks(body, packs); }
#if SQW_WEAR
    if (r.got == Got::OK && n < PACK_MAX && !s_cancel) {       // his 3D outfits, listed apart (tools/pack_index.py)
        size_t len2 = 0;
        const Reply r2 = getSmall("packs/outfits.json", (uint8_t*)body, 2047, len2);
        PackInfo more[PACK_MAX];
        if (r2.got == Got::OK) {
            body[len2] = '\0';
            const uint8_t m = parsePacks(body, more);
            for (uint8_t i = 0; i < m && n < PACK_MAX; i++) packs[n++] = more[i];
        }
        s_why[0] = '\0';
    }
#endif
    free(body);
    if (r.got != Got::OK) {
        Serial.printf("[pack] packs.json: %s\n", s_why);
        snprintf(s_packsNote, sizeof s_packsNote, r.got == Got::MISSING ? "NONE ON THE SITE YET" : "COULD NOT GET THE LIST");
        s_why[0] = '\0';   // not the firmware's trouble
        return;
    }
    uint8_t* buf = (uint8_t*)malloc(2048);
    if (!buf) { snprintf(s_packsNote, sizeof s_packsNote, "NOT ENOUGH MEMORY"); return; }
    uint8_t added = 0, failed = 0, have = 0;
    char first[24] = "";
    for (uint8_t i = 0; i < n && !s_cancel; i++) {
        const uint32_t mine = ArtPacks::onCard(packs[i].file);
        if (mine && mine == packs[i].bodyCrc) { have++; continue; }
        strncpy(s_packsName, packs[i].name, sizeof s_packsName - 1);
        Serial.printf("[pack] %s: card has %08lx, site has %08lx; fetching\n", packs[i].file,
                      (unsigned long)mine, (unsigned long)packs[i].bodyCrc);
        if (fetchPack(packs[i], buf, 2048)) { if (!added++) strncpy(first, packs[i].name, sizeof first - 1); }
        else failed++;
    }
    free(buf);
    s_why[0] = '\0';
    s_packsName[0] = '\0';
    s_rx = s_size = 0;
    if (s_packsNote[0]) {}                                          // the card said why
    else if (failed)        snprintf(s_packsNote, sizeof s_packsNote, "%u COULD NOT BE ADDED", (unsigned)failed);
    else if (added == 1)    snprintf(s_packsNote, sizeof s_packsNote, "%.24s ADDED", first);
    else if (added)         snprintf(s_packsNote, sizeof s_packsNote, "%u ADDED", (unsigned)added);
    else if (have)          snprintf(s_packsNote, sizeof s_packsNote, "UP TO DATE");
    else                    snprintf(s_packsNote, sizeof s_packsNote, "NONE ON THE SITE YET");
    Serial.printf("[pack] over WiFi: %s (%u on the site, %u already here)\n", s_packsNote, (unsigned)n, (unsigned)have);
}
#endif  // SQW_ART_PACK

#if SQW_MOVE
// The WiFi move (ota_move.h): the updater into the spare half, checked, then
// the storage map. The password stays for map A, where the updater needs it.
void moveDownload() {
    s_state = State::DOWNLOADING;
    s_downloadStarted = true;
    s_rx = 0;
    WiFiClient& c = *client();
    char file[48];
    snprintf(file, sizeof file, "%s-updater.bin", OtaMove::target());
    const Reply r = getTries(c, file, STALL_TIMEOUT_MS, 3);
    if (r.got != Got::OK || (int)r.length <= 0) { c.stop(); fail(r.got == Got::OK ? Fail::NET_BLOCKED : failFor(r.got)); return; }
    Fail f = OtaMove::begin((uint32_t)r.length, s_moveSig, s_moveSigLen);
    if (f != Fail::NONE) { c.stop(); fail(f); return; }
    s_size = (uint32_t)r.length;
    uint8_t* buf = (uint8_t*)malloc(4096);
    if (!buf) { c.stop(); OtaMove::abort(); fail(Fail::LOW_MEMORY); return; }
    uint32_t last = millis();
    while (s_rx < s_size && !s_cancel && s_state == State::DOWNLOADING) {
        const int a = c.available();
        if (a <= 0) {
            if (!c.connected() || millis() - last > STALL_TIMEOUT_MS) break;
            delay(5);
            continue;
        }
        size_t want = (size_t)a > 4096 ? 4096 : (size_t)a;
        if (want > s_size - s_rx) want = s_size - s_rx;
        const int n = c.read(buf, want);
        if (n <= 0) continue;
        if (!OtaMove::write(buf, (size_t)n)) { fail(s_rx == 0 ? Fail::NOT_FIRMWARE : Fail::WRITE_ERROR); break; }
        s_rx += (uint32_t)n;
        last = millis();
    }
    free(buf);
    c.stop();
    if (s_cancel || s_state == State::FAILED) { OtaMove::abort(); return; }
    if (s_rx != s_size) { OtaMove::abort(); fail(Fail::TIMEOUT); return; }
    s_state = State::VERIFYING;
    f = OtaMove::finish();
    if (f != Fail::NONE) { fail(f); return; }
    f = OtaMove::commit(s_ssid, s_pass, s_latest);
    memset(s_pass, 0, sizeof s_pass);
    if (f != Fail::NONE) { fail(f); return; }
    s_state = State::DONE;
}
#endif

void download() {
#if SQW_MOVE
    if (s_move) { moveDownload(); return; }
#endif
    if (OtaCore::updaterLayout()) {
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
        // The updater that installs this release is this release's own: it
        // carries the close-ups the new SquachWatch will look for.
        if (const esp_partition_t* up = updaterSlot()) {
            if (!s_freshUpdater && !updaterIs(up, s_latest) && !onTrial()) {
                s_state = State::DOWNLOADING;
                s_downloadStarted = true;
                const Fail rf = writeUpdater(up);
                if (rf != Fail::NONE) { memset(s_pass, 0, sizeof s_pass); fail(rf); return; }
            }
        }
#endif
        // One SquachWatch slot: the updater does the download (ota_core.h).
        s_state = State::VERIFYING;
        const Fail f = OtaCore::handToUpdater(s_ssid, s_pass, s_latest);
        memset(s_pass, 0, sizeof s_pass);
        if (f != Fail::NONE) { fail(f); return; }
        s_state = State::DONE;
        return;
    }
#if defined(OTA_ONE_SLOT)
    // A 4 MB board's build is too big for any slot but the updater layout's
    // own, so there is no other way in, and the installer below is left out
    // of it. (The 8 MB boards keep it: some are still on their old layout.)
    fail(Fail::WRITE_ERROR);
#else
    s_state = State::DOWNLOADING;
    s_downloadStarted = true;
    s_rx = 0;
    WiFiClient& c = *client();
    char file[48];
    snprintf(file, sizeof file, "%s-firmware.bin", OtaCore::buildName());
        Serial.printf("[ota] heap before GET: %lu free, largest %lu\n", (unsigned long)ESP.getFreeHeap(), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    const Reply r = getTries(c, file, STALL_TIMEOUT_MS, 3);
    const int size = (int)r.length;
        Serial.printf("[ota] heap after GET: %lu free, largest %lu\n", (unsigned long)ESP.getFreeHeap(), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    if (r.got != Got::OK || size <= 0) {
        Serial.printf("[ota] firmware: HTTP %d, size %d\n", r.code, size);
        c.stop();
        if (r.got == Got::OK) snprintf(s_why, sizeof s_why, "no size given");
        fail(r.got == Got::OK ? Fail::NET_BLOCKED : failFor(r.got));
        return;
    }
    Fail f = OtaCore::begin((uint32_t)size, s_sig, s_sigLen);
    if (f != Fail::NONE) { c.stop(); fail(f); return; }
    s_size = (uint32_t)size;
        Serial.printf("[ota] heap after ota begin: %lu free, largest %lu\n", (unsigned long)ESP.getFreeHeap(), (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

    uint8_t* buf = (uint8_t*)malloc(4096);
    if (!buf) {
        Serial.printf("[ota] no room for the download buffer: heap %lu largest %lu\n",
                      (unsigned long)ESP.getFreeHeap(),
                      (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        c.stop(); OtaCore::abort(); fail(Fail::LOW_MEMORY); return;
    }
    WiFiClient* s = &c;
    uint32_t last = millis();
    // Every 256 KB, and at the end: how far, how fast, and how much room is
    // left. "The download stopped" on its own said nothing about which of
    // the two exits below took it, or how far it had got.
    const uint32_t t0 = millis();
    uint32_t nextMark = 262144;
    const char* why = "complete";
    while (s_rx < s_size && !s_cancel && s_state == State::DOWNLOADING) {
        const int a = s->available();
        if (a <= 0) {
            if (!c.connected())                    { why = "connection closed"; break; }
            if (millis() - last > STALL_TIMEOUT_MS) { why = "no data for 15 s";  break; }
            delay(5);
            continue;
        }
        size_t want = (size_t)a;
        if (want > 4096) want = 4096;
        if (want > s_size - s_rx) want = s_size - s_rx;
        const int r = s->read(buf, want);
        if (r <= 0) continue;
        if (!OtaCore::write(buf, (size_t)r)) {
            fail(s_rx == 0 ? Fail::NOT_FIRMWARE : Fail::WRITE_ERROR);
            break;
        }
        s_rx += (uint32_t)r;
        last = millis();
        if (s_rx >= nextMark) {
            nextMark += 262144;
            const uint32_t el = millis() - t0;
            Serial.printf("[ota] rx %lu/%lu  %lu KB/s  heap %lu largest %lu\n", (unsigned long)s_rx,
                          (unsigned long)s_size, (unsigned long)(el ? s_rx / el : 0),
                          (unsigned long)ESP.getFreeHeap(),
                          (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        }
    }
    if (s_rx < s_size) {
        const uint32_t el = millis() - t0;
        Serial.printf("[ota] download ended: %s at %lu/%lu after %lu ms (last data %lu ms ago), "
                      "connected %d, heap %lu largest %lu\n", why, (unsigned long)s_rx, (unsigned long)s_size,
                      (unsigned long)el, (unsigned long)(millis() - last), c.connected() ? 1 : 0,
                      (unsigned long)ESP.getFreeHeap(),
                      (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    }
    free(buf);
    c.stop();

    if (s_cancel || s_state == State::FAILED) { OtaCore::abort(); return; }
    if (s_rx != s_size) { OtaCore::abort(); snprintf(s_why, sizeof s_why, "%s", why); fail(Fail::TIMEOUT); return; }

    s_state = State::VERIFYING;
    f = OtaCore::finish();
    if (f != Fail::NONE) { fail(f); return; }
    s_state = State::DONE;
    OtaCore::restartSoon(4000);
#endif
}

void run(void*) {
    s_why[0] = '\0';
    s_noName = false;
    WiFi.scanDelete();
    Clock::syncStop();
    WiFi.disconnect(false, false);
    delay(100);
    // Bench diagnosis: a drop mid-update names its reason (200 beacon
    // timeout, 2 auth expired, 201 no AP found, 15 handshake).
    const wifi_event_id_t dropEv = WiFi.onEvent(
        [](arduino_event_id_t, arduino_event_info_t info) {
            Serial.printf("[ota] WiFi dropped mid-update, reason %u\n", (unsigned)info.wifi_sta_disconnected.reason);
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    if (join()) {
        // The password has done its job; it only lives on in NVS if saved.
        // The updater layout hands it on to the updater at INSTALL, so there
        // it is kept until then (and wiped below either way).
        if (!OtaCore::updaterLayout() && !OtaMove::can()) memset(s_pass, 0, sizeof s_pass);
        if (check()) {
#if SQW_ART_PACK
            syncPacks();
#endif
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
            refreshUpdater(s_latest);
#endif
            s_state = State::READY;
            while (!s_install && !s_cancel) delay(50);
            if (!s_cancel) download();
        }
    }
    memset(s_pass, 0, sizeof s_pass);
    // Same reason as fail()'s: a cancel that arrived mid-request leaves this
    // task holding a state nobody is watching any more. DONE is left alone --
    // that install happened, and the board is already on its way to a restart.
    if (s_cancel && s_state != State::DONE) s_state = State::OFF;
    // Hand the radio back the way it was found. Detection sniffs WiFi by
    // hopping channels, which an association would fight over, and the board
    // no longer restarts when update mode ends -- so the association goes
    // rather than the board.
    WiFi.removeEvent(dropEv);
    WiFi.disconnect(false, false);
    Serial.printf("[ota] update task stack: %u of %u bytes never used\n",
                  (unsigned)(uxTaskGetStackHighWaterMark(nullptr) * sizeof(StackType_t)), (unsigned)TASK_STACK);
    s_task = nullptr;
    vTaskDelete(nullptr);
}

}  // namespace

int8_t bestSavedInScan();   // below, with the rest of the list

bool begin() {
    if (s_state != State::OFF) return true;
    if (Security::locked() || !OtaCore::available()) return false;
    // A cancelled attempt's task can still be unwinding an HTTP request it is
    // waiting on. One at a time: it clears s_task on its way out.
    if (s_task) return false;
    readSaved();
    s_fail = Fail::NONE;
    s_cancel = s_install = s_downloadStarted = false;
    s_rx = s_size = 0;
    WiFi.mode(WIFI_STA);
#if defined(CROWPANEL7)
    // The join and the download at full backlight browned this board out
    // into a POWER ON reset (black box, 2026-09-23): a 7" backlight plus
    // WiFi at 20 dBm plus BLE is more than a USB port reliably gives. The
    // boot check already dims before its join (main.cpp); this is the flow
    // the screen starts. 8.5 dBm is plenty for a network in the same flat.
    CrowBL::set(24);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
#endif
    // A saved network is used straight away. The list only appears when there
    // is nothing saved, or through TRY AGAIN when the saved one cannot be
    // joined -- which is also how somebody who has moved picks a new one.
    // With networks saved, the scan comes first and the best of them is
    // joined from tick(); the list only appears when none is in range.
    s_autoJoin = s_n > 0;
    startScan();
    Serial.println("[ota] wifi update mode: scanning");
    return true;
}

bool end() {
    if (s_state == State::OFF) return false;
    s_cancel = true;
    WiFi.scanDelete();
    s_state = State::OFF;
#if defined(CROWPANEL7)
    CrowBL::set(Settings::brightness());   // the dim above, undone
#endif
    Serial.println("[ota] wifi update mode off");
    return false;
}

void tick(uint32_t) {
    ArtPacks::tick();   // a pack the update's task fetched, put in place from here
    if (s_state != State::SCANNING) return;
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    if (n > 0) collectScan(n);
    else       s_netN = 0;
    s_state = State::PICK;
    if (s_autoJoin) {
        s_autoJoin = false;
        const int8_t k = bestSavedInScan();
        if (k >= 0) {
            Serial.printf("[ota] wifi update mode: using saved network %s\n", s_list[k].ssid);
            connectSavedAt((uint8_t)k);
        } else {
            Serial.println("[ota] wifi update mode: no saved network in range, showing the list");
        }
    }
}

void rescan() {
    if (s_state == State::PICK || s_state == State::FAILED) startScan();
}

State      state()    { return s_state; }
uint8_t    netCount() { return s_netN; }
const Net* net(uint8_t i) { return i < s_netN ? &s_nets[i] : nullptr; }

bool hasSaved() { readSaved(); return s_n > 0; }
bool savedPassAt(uint8_t i, char* out, size_t cap) { readSaved(); return i < s_n && passAt(i, out, cap); }

void forget() {
    Preferences p;
    if (p.begin(NVS_NS, false)) { p.clear(); p.end(); }
    s_n = 0; s_use = 0;
    s_savedRead = true;
}

uint8_t     savedCount()          { readSaved(); return s_n; }
const char* savedSsidAt(uint8_t i){ readSaved(); return i < s_n ? s_list[i].ssid : ""; }
uint8_t     savedUse()            { readSaved(); return s_use; }
SavedResult savedResult(uint8_t i){ readSaved(); return i < s_n ? s_list[i].result : SavedResult::UNTRIED; }
int8_t savedIndexOf(const char* ssid) {
    readSaved();
    if (!ssid || !ssid[0]) return -1;
    for (uint8_t i = 0; i < s_n; i++) if (!strcmp(s_list[i].ssid, ssid)) return (int8_t)i;
    return -1;
}

bool saveNetwork(const char* ssid, const char* pass) {
    readSaved();
    if (!ssid || !ssid[0]) return false;
    int8_t k = savedIndexOf(ssid);
    if (k < 0) {
        if (s_n >= SAVED_MAX) return false;
        k = (int8_t)s_n++;
        strncpy(s_list[k].ssid, ssid, 32);
        s_list[k].ssid[32] = '\0';
        if (s_n == 1) s_use = 0;
    }
    s_list[k].result = SavedResult::UNTRIED;
    Preferences p;
    if (p.begin(NVS_NS, false)) {
        char key_[4];
        key(key_, "p", (uint8_t)k);
        p.putString(key_, pass ? pass : "");
        p.end();
    }
    writeList();
    Serial.printf("[ota] wifi: saved %s (%u of %u)\n", ssid, (unsigned)s_n, (unsigned)SAVED_MAX);
    return true;
}

void removeSaved(uint8_t i) {
    readSaved();
    if (i >= s_n) return;
    // Passwords move down with their names; the last slot's is dropped.
    Preferences p;
    const bool open = p.begin(NVS_NS, false);
    for (uint8_t j = i; j + 1 < s_n; j++) {
        s_list[j] = s_list[j + 1];
        if (open) {
            char from[4], to[4];
            key(from, "p", (uint8_t)(j + 1));
            key(to,   "p", j);
            p.putString(to, p.getString(from, ""));
        }
    }
    if (open) {
        char k[4];
        key(k, "p", (uint8_t)(s_n - 1)); p.remove(k);
        key(k, "s", (uint8_t)(s_n - 1)); p.remove(k);
        key(k, "r", (uint8_t)(s_n - 1)); p.remove(k);
        p.end();
    }
    s_n--;
    if (s_use == i) s_use = 0;
    else if (s_use > i) s_use--;
    writeList();
}

void printSaved() {
    readSaved();
    static const char* const R[] = { "not tried", "joined", "wrong password", "not found" };
    Serial.printf("[wifi] %u saved, USE is %u\n", (unsigned)s_n, (unsigned)s_use);
    for (uint8_t i = 0; i < s_n; i++)
        Serial.printf("[wifi]   %u: %s -- %s\n", (unsigned)i, s_list[i].ssid, R[(uint8_t)s_list[i].result & 3]);
}

void useSaved(uint8_t i) {
    readSaved();
    if (i >= s_n) return;
    s_use = i;
    writeList();
}

// The best saved network in the last scan: USE when it is there, else the
// strongest. -1 when none of them is.
int8_t bestSavedInScan() {
    readSaved();
    int8_t best = -1, bestRssi = -127;
    for (uint8_t j = 0; j < s_netN; j++) {
        const int8_t k = savedIndexOf(s_nets[j].ssid);
        if (k < 0) continue;
        if (k == (int8_t)s_use) return k;
        if (s_nets[j].rssi > bestRssi) { bestRssi = s_nets[j].rssi; best = k; }
    }
    return best;
}

void connect(const char* ssid, const char* pass, bool save) {
    if (s_task || (s_state != State::PICK && s_state != State::FAILED)) return;
    strncpy(s_ssid, ssid ? ssid : "", sizeof s_ssid - 1);
    s_ssid[sizeof s_ssid - 1] = '\0';
    strncpy(s_pass, pass ? pass : "", sizeof s_pass - 1);
    s_pass[sizeof s_pass - 1] = '\0';
    s_save    = save;
    s_fail    = Fail::NONE;
    s_cancel  = s_install = s_downloadStarted = false;
    s_state   = State::CONNECTING;
    // The second core where there is one. The ESP32-C5 has only core 0, and
    // asking for core 1 there is an assert, not a failure: every WiFi update
    // on the NM-CYD-C5 restarted the board (issue #121).
    if (xTaskCreatePinnedToCore(run, "otawifi", TASK_STACK, nullptr, 1, &s_task, portNUM_PROCESSORS > 1 ? 1 : 0) != pdPASS) {
        s_task = nullptr;
        memset(s_pass, 0, sizeof s_pass);
        Serial.printf("[ota] no room for the update task: %u wanted, heap %lu largest %lu\n", (unsigned)TASK_STACK,
                      (unsigned long)ESP.getFreeHeap(),
                      (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        fail(Fail::LOW_MEMORY);
    }
}

#ifndef NEWS_HOST
#define NEWS_HOST "news.squachwatch.com"
#endif
#ifndef NEWS_PORT
#define NEWS_PORT 80
#endif
bool s_bootUpdates = true;
bool s_bootNews    = false;

// NEWSROOM's headlines (news_feed.h): GET /feed from the news worker, plain
// HTTP like the manifest -- headlines are public, and a TLS handshake wants
// 40 KB in one piece (above). About 1 KB comes back. Chunked or not, as the
// worker's edge sends it. Never longer than `budgetMs`; a miss costs nothing
// but the headlines, and the show has its own news.
void fetchNews(uint32_t budgetMs) {
    const uint32_t t0 = millis();
    auto left = [&]() -> uint32_t { const uint32_t u = millis() - t0; return u < budgetMs ? budgetMs - u : 0; };
    IPAddress ip;
    if (!WiFi.hostByName(NEWS_HOST, ip)) { Serial.printf("[news] name lookup for %s failed\n", NEWS_HOST); return; }
    WiFiClient c;
    if (left() < 300 || !c.connect(ip, NEWS_PORT, (int32_t)left())) { Serial.println("[news] no connection"); return; }
    c.printf("GET /feed HTTP/1.1\r\nHost: %s\r\nUser-Agent: SquachWatch/%s\r\nConnection: close\r\n\r\n", NEWS_HOST, FIRMWARE_VERSION);
    char line[96];
    int code = 0;
    if (readLine(c, line, sizeof line, left()) && strncmp(line, "HTTP/", 5) == 0) {
        const char* sp = strchr(line, ' ');
        if (sp) code = atoi(sp + 1);
    }
    int32_t length = -1;
    bool chunked = false, text = false;
    while (code && readLine(c, line, sizeof line, left()) && line[0]) {
        if (strncasecmp(line, "Content-Length:", 15) == 0)          length = atol(line + 15);
        else if (strncasecmp(line, "Transfer-Encoding:", 18) == 0)  chunked = strstr(line + 18, "chunked") != nullptr;
        else if (strncasecmp(line, "Content-Type:", 13) == 0)       text = strstr(line + 13, "text/plain") != nullptr;
    }
    if (code != 200 || !text) {
        Serial.printf("[news] HTTP %d%s\n", code, code == 200 ? ", not the feed" : "");
        c.stop();
        return;
    }
    const size_t CAP = 2048;
    char* body = (char*)malloc(CAP);
    if (!body) { c.stop(); return; }
    size_t len = 0;
    // One byte at a time is fine for a kilobyte, and keeps chunked simple.
    auto byte = [&]() -> int {
        while (c.available() <= 0) {
            if (!c.connected() || !left()) return -1;
            delay(5);
        }
        return c.read();
    };
    if (chunked) {
        bool cut = false;
        while (!cut && readLine(c, line, sizeof line, left())) {
            const long n = strtol(line, nullptr, 16);
            if (n <= 0) break;
            for (long i = 0; i < n; i++) {
                const int ch = byte();
                if (ch < 0) { cut = true; break; }
                if (len < CAP - 1) body[len++] = (char)ch;
            }
            if (!cut) readLine(c, line, sizeof line, left());   // the CR LF after the chunk
        }
    } else {
        while (len < CAP - 1 && (length < 0 || (int32_t)len < length)) { const int ch = byte(); if (ch < 0) break; body[len++] = (char)ch; }
    }
    c.stop();
    body[len] = '\0';
    const bool ok = NewsFeed::parse(body, len, Clock::trusted() ? Clock::nowEpoch() : 0);
    free(body);
    Serial.printf("[news] %u bytes in %lu ms: %s, %u headlines\n", (unsigned)len, (unsigned long)(millis() - t0),
                  ok ? "read" : "not a feed", (unsigned)NewsFeed::count());
}

void setBootWants(bool updates, bool news) { s_bootUpdates = updates; s_bootNews = news; }

bool bootCheck(uint32_t budgetMs) {
    readSaved();
    if (!s_n) return false;
    const uint32_t t0 = millis();
    WiFi.mode(WIFI_STA);
#if defined(CROWPANEL7)
    WiFi.setTxPower(WIFI_POWER_8_5dBm);   // see begin(); the backlight is already down here
#endif
    // More than one network saved: a quick scan says which are here, and the
    // one marked USE wins when it is, else the strongest of the rest. One
    // network: join it blind, as before, and keep the scan's two seconds.
    uint8_t pick = s_use;
    if (s_n > 1) {
        // PASSIVE, 130 ms a channel: listen for beacons rather than ask.
        // The active scan asked for 110 ms a channel and took 5.6 seconds on
        // the soak board, twice in a row, so it was not a warm-up cost; it
        // was most of a boot check that ran to thirteen. A passive scan
        // keeps to the time it is given -- 1.5 s at 110 ms, measured -- and
        // an access point beacons about every 102 ms, so 130 ms on each
        // channel hears every network in range. Hidden networks were never
        // shown by this scan anyway.
        const uint32_t ts = millis();
        const int found = WiFi.scanNetworks(false, false, true, 130);
        int8_t best = -1, bestRssi = -127;
        bool   seen[SAVED_MAX] = { false, false, false, false, false, false };
        uint8_t inRange = 0;
        for (int j = 0; j < found; j++) {
            const int8_t k = savedIndexOf(WiFi.SSID(j).c_str());
            if (k < 0) continue;
            if (!seen[k]) inRange++;
            seen[k] = true;
            if (k == (int8_t)s_use) { best = k; bestRssi = 127; }
            else if (WiFi.RSSI(j) > bestRssi) { bestRssi = (int8_t)WiFi.RSSI(j); best = k; }
        }
        WiFi.scanDelete();
        Serial.printf("[ota] boot check: scan %lu ms, %d network(s), %u of %u saved in range\n",
                      (unsigned long)(millis() - ts), found, (unsigned)inRange, (unsigned)s_n);
        for (uint8_t i = 0; i < s_n; i++) if (!seen[i]) setResult((int8_t)i, SavedResult::NOT_FOUND);
        if (best < 0) {
            // The radio off on the way out, as the end of this does: the
            // station mode switched on above held the WiFi driver's heap
            // through the whole of the boot that followed.
            WiFi.mode(WIFI_OFF);
            return false;
        }
        pick = (uint8_t)best;
    }
    char pass[65] = "";
    passAt(pick, pass, sizeof pass);
    const char* ssid = s_list[pick].ssid;
    Serial.printf("[ota] boot check: joining %s (heap %lu, largest %lu)\n", ssid,
                  (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    // Why the access point let go, if it did. The status alone says only
    // "disconnected"; the driver's reason code says whether that was the
    // password (15, a handshake that never finished), the signal (2, auth
    // expired), or the network vanishing (201).
    static volatile uint8_t s_dropReason;
    s_dropReason = 0;
    const wifi_event_id_t dropEv = WiFi.onEvent(
        [](arduino_event_id_t, arduino_event_info_t info) {
            s_dropReason = info.wifi_sta_disconnected.reason;
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    // The budget starts HERE, after the scan, not at t0. It used to be one
    // clock for the lot, and on the soak board the scan alone took 5.7 of
    // the 6 seconds the join was allowed: the join got 0.3 s, gave up
    // before the router had answered, and a network three access points
    // strong went unjoined boot after boot. A board with one saved network
    // skips the scan, which is why it never showed there.
    const uint32_t tj = millis();
    WiFi.begin(ssid, pass[0] ? pass : nullptr);
    wl_status_t st = WiFi.status();
    // Two thirds of the budget for the join, the rest for the fetch.
    while (st != WL_CONNECTED && millis() - tj < budgetMs * 2 / 3) {
        if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) break;
        delay(50);
        st = WiFi.status();
    }
    WiFi.removeEvent(dropEv);
    if (st != WL_CONNECTED)
        Serial.printf("[ota] boot check: join gave up after %lu ms, status %d, last drop reason %u\n",
                      (unsigned long)(millis() - tj), (int)st, (unsigned)s_dropReason);
    memset(pass, 0, sizeof pass);
    // How it went, for the WIFI NETWORKS screen. A join that merely ran out
    // of time says nothing about the password, so it changes nothing.
    if (st == WL_CONNECTED)           setResult((int8_t)pick, SavedResult::JOINED);
    else if (st == WL_NO_SSID_AVAIL)  setResult((int8_t)pick, SavedResult::NOT_FOUND);
    else if (st == WL_CONNECT_FAILED) setResult((int8_t)pick, SavedResult::BAD_PASSWORD);
    bool found = false;
    char siteLatest[16] = "";
    if (st == WL_CONNECTED) {
        Serial.printf("[ota] boot check: joined in %lu ms, signal %d dBm\n", (unsigned long)(millis() - t0), (int)WiFi.RSSI());
        uint8_t body[1024];
        size_t  len = 0;
        // From the join, like the join's own wait, and never below a second:
        // this was an unsigned subtraction, and a join that ran past the
        // whole budget would have wrapped it round to about fifty days.
        const uint32_t usedJ = millis() - tj;
        const uint32_t left  = usedJ + 1000 < budgetMs ? budgetMs - usedJ : 1000;
        // Plain HTTP, on purpose. A TLS handshake wants 40 KB in one piece
        // and five to ten seconds, and one that timed out left a dead
        // connection in the middle of the heap that cost the frame buffer
        // its block -- measured, twice. Nothing rides on this answer but a
        // notice; an install checks the signature. One try only: the boot
        // is waiting, and the update screen knocks again with words.
        if (s_bootUpdates) {
        WiFiClient plain;
        char file[48];
        snprintf(file, sizeof file, "manifest-%s.json", OtaCore::buildName());
        const Reply rp = get(plain, file, left > 60000 ? 60000 : left);
        {
            if (rp.got == Got::OK) {
                const int total = (int)rp.length;
                const uint32_t t1 = millis();
                while (len < sizeof body - 1 && (total < 0 || (int)len < total) && millis() - t1 < left) {
                    const int a = plain.available();
                    if (a > 0) { const int r = plain.read(body + len, (size_t)a < sizeof body - 1 - len ? (size_t)a : sizeof body - 1 - len); if (r > 0) len += (size_t)r; }
                    else if (!plain.connected()) break;
                    else delay(5);
                }
                Serial.printf("[ota] boot check: manifest %u bytes in %lu ms\n", (unsigned)len, (unsigned long)(millis() - t1));
                body[len] = '\0';
                char latest[16];
                if (parseVersion((const char*)body, latest, sizeof latest)) {
                    snprintf(siteLatest, sizeof siteLatest, "%s", latest);
                    Serial.printf("[ota] boot check: site has %s, running %s\n", latest, FIRMWARE_VERSION);
                    OtaCore::noteAvailable(latest, "");
                    // Only once it is known to be newer: noteAvailable drops
                    // anything that is not, and notes without an update are
                    // notes about the version already running.
                    if (OtaCore::availableVersion()[0]) parseRelease((const char*)body);
                    found = true;
                }
            } else {
                Serial.printf("[ota] boot check: manifest: %s\n", s_why);
            }
            plain.stop();
        }
        }
        // The clock, asked AFTER the manifest rather than alongside it. The
        // two used to overlap to save a moment, and on two boots in three
        // the manifest's GET then took 2.8-3.0 s instead of 70 ms: two name
        // lookups at once, one of them waiting out a retry. Asked one after
        // the other, the clock costs its own couple of hundred ms and the
        // GET costs what it should.
        Clock::syncStart();
    } else {
        Serial.printf("[ota] boot check: no join (%d) in %lu ms\n", (int)st, (unsigned long)(millis() - t0));
    }
    if (st == WL_CONNECTED) {
        // A time server answers in well under a second; this is the cap on
        // a bad day, not the usual cost. Skipped once the clock is fresh.
        const uint32_t t2 = millis();
        const uint32_t used = t2 - tj;
        uint32_t left = used < budgetMs ? budgetMs - used : 0;
        if (left > 2500) left = 2500;
        const bool ok = Clock::syncWait(left);
        char clk[24];
        Clock::formatClock(clk, sizeof clk);
        Serial.printf("[clock] %s in %lu ms (%s)\n", ok ? "set" : "no answer",
                      (unsigned long)(millis() - t2), clk);
    }
    Clock::syncStop();
    // The headlines last: after the clock, so their age can be told.
    if (st == WL_CONNECTED && s_bootNews) fetchNews(3000);
#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
    if (st == WL_CONNECTED && s_bootUpdates) refreshUpdater(siteLatest);
#endif
    // Everything back the way it was: the driver torn down, so Bluetooth
    // starts into the heap it always had.
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    Serial.printf("[ota] boot check done in %lu ms (heap %lu, largest %lu)\n", (unsigned long)(millis() - t0),
                  (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return found;
}

#if defined(SQW_SHARE_HEADS) && !defined(SQW_UPDATER)
void setNoteHook(void (*fn)(const char*)) { s_noteHook = fn; }
bool refreshing() { return s_refreshing; }
#else
void setNoteHook(void (*)(const char*)) {}
bool refreshing() { return false; }
#endif

void connectSavedAt(uint8_t i) {
    readSaved();
    if (i >= s_n) return;
    char pass[65] = "";
    passAt(i, pass, sizeof pass);
    connect(s_list[i].ssid, pass, false);
    memset(pass, 0, sizeof pass);
}

void connectSaved() {
    readSaved();
    if (!s_n) return;
    const int8_t k = bestSavedInScan();
    connectSavedAt(k >= 0 ? (uint8_t)k : s_use);
}

const char* network()       { return s_ssid; }
const char* latestVersion() { return s_latest; }
bool        upToDate()      { return s_latest[0] && strcmp(s_latest, FIRMWARE_VERSION) == 0; }
#if SQW_MOVE
bool        moving()        { return s_move || refreshing(); }
#else
bool        moving()        { return refreshing(); }
#endif
void        install()       { if (s_state == State::READY) s_install = true; }

bool idle() { return s_state == State::OFF && !s_task; }
bool canTryAgain() { return s_state == State::FAILED && !s_downloadStarted && !s_task; }
void tryAgain() {
    if (!canTryAgain()) return;
    Clock::syncStop();
    WiFi.disconnect(false, false);
    startScan();
}

uint8_t     percent()       { return s_size ? (uint8_t)((uint64_t)s_rx * 100 / s_size) : 0; }
uint32_t    bytesReceived() { return s_rx; }
uint32_t    bytesExpected() { return s_size; }
// The failure's sentence, and what the fetch ran into after it in brackets
// when there is something: "(HTTP 403)", "(name lookup failed)".
#if SQW_ART_PACK
const char* packsNote() { return s_packsNote; }
const char* packsName() { return s_packsName; }
#else
const char* packsNote() { return ""; }
const char* packsName() { return ""; }
#endif

const char* failureText() {
    static char buf[144];
    const char* w = OtaCore::failWords(s_fail);
    if (!s_why[0]) return w;
    snprintf(buf, sizeof buf, "%s (%s)", w, s_why);
    return buf;
}

}  // namespace OtaWifi
