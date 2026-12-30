// SquachWatch-CYD -- the updater: a separate, small program that only installs
// updates, for boards on the updater layout (partitions_updater.csv).
//
// Built from this file and ota_core.cpp alone, with the same environment as
// the SquachWatch it serves (SQW_UPDATER=1 in the build's environment; see
// extra_script.py), so it has that board's screen and signs-for name. In every
// ordinary build this file compiles to nothing.
//
// WHAT IT DOES. SquachWatch leaves a request in the "sqwupd" namespace --
// the network, its password, the version it was running and the one it wants
// -- points the bootloader here and restarts. This joins that network,
// downloads <env>-firmware.sig and <env>-firmware.bin from squachwatch.com,
// writes the image into app0 through OtaCore (the same signature check and
// the same "never a step backwards" rule as a two-slot board), and restarts
// into it. SquachWatch clears the request once the new image confirms itself.
//
// WHEN IT GOES WRONG. Every failure is retried, with a pause, for as long as
// the board stays on: a router that comes back later still gets its update.
// But if the download never started -- the old SquachWatch is still whole in
// app0 -- the second failure puts that SquachWatch back with a note saying
// why, rather than leaving somebody looking at this screen. A new image that
// does not confirm itself rolls back to here (the bootloader's rollback, with
// no second slot to go to), and it is downloaded again.
//
// No request at all and a SquachWatch in app0 that will boot: it is started.
// That covers a board whose otadata was erased some other way.
#if defined(SQW_UPDATER)

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include "panel_colors.h"
#include "serial_flush.h"
#include <TFT_eSPI.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "ota_core.h"
#include "updater_screen.h"
#include "art_shelf.h"

#ifndef OTA_WIFI_BASE
#define OTA_WIFI_BASE "http://squachwatch.com/"
#endif
#ifndef SERIAL_BAUD
#define SERIAL_BAUD 115200
#endif

using OtaCore::Fail;

namespace {

const char* NS = "sqwupd";
TFT_eSPI tft;
// Once a request is in hand the Signal Intrusion screen (updater_screen.cpp)
// owns the panel on its own task; the plain text below is only drawn before.
bool s_fancy = false;
using UpdScreen::Moment;

// ---- the screen ---------------------------------------------------------------

const uint16_t BG    = 0x0000;
const uint16_t CYAN  = 0x07FF;
const uint16_t PINK  = 0xF81F;
const uint16_t AMBER = 0xFD20;
const uint16_t DIM   = 0x8410;
const uint16_t GREEN = 0x07E0;

int W = 320, H = 240;
const int BAR_H = 14;
int barY() { return H / 2 + 22; }

void centre(const char* s, int y, uint8_t size, uint16_t c) {
    if (s_fancy) return;
    tft.setTextSize(size);
    tft.setTextColor(c, BG);
    const int w = (int)strlen(s) * 6 * size;
    tft.fillRect(0, y, W, 8 * size, BG);
    tft.setCursor((W - w) / 2 > 0 ? (W - w) / 2 : 0, y);
    tft.print(s);
}

void frame() {
    tft.fillScreen(BG);
    centre("SQUACHWATCH", 18, 3, CYAN);
    centre("UPDATER", 18 + 28, 1, DIM);
    tft.drawFastHLine(W / 6, 18 + 42, W - W / 3, PINK);
    centre("Keep it plugged in", H - 22, 1, DIM);
}

void headline(const char* s, uint16_t c) { centre(s, H / 2 - 22, 2, c); }
void detail(const char* s)               { centre(s, H / 2 + 2, 1, 0xFFFF); }

void bar(uint32_t got, uint32_t of) {
    UpdScreen::progress(got, of);
    if (s_fancy) return;
    const int x = 24, w = W - 48, y = barY();
    tft.drawRect(x, y, w, BAR_H, CYAN);
    const int fill = of ? (int)((uint64_t)(w - 4) * got / of) : 0;
    tft.fillRect(x + 2, y + 2, fill, BAR_H - 4, PINK);
    char pct[8];
    snprintf(pct, sizeof pct, "%u%%", of ? (unsigned)((uint64_t)100 * got / of) : 0u);
    centre(pct, y + BAR_H + 6, 1, 0xFFFF);
}
void noBar() { if (!s_fancy) tft.fillRect(0, barY(), W, BAR_H + 16, BG); }

// ---- talking to squachwatch.com ---------------------------------------------
//
// A trimmed copy of the GET in ota_wifi.cpp: one request on a bare
// WiFiClient, plain HTTP (the image is signed, so the channel need not be),
// the site's fixed GitHub Pages addresses when the name lookup fails, and a
// redirect back to the site followed once. The firmware's version keeps the
// fuller reporting; this only needs to know whether a file came.

const uint8_t PAGES_IP[4][4] = { {185, 199, 108, 153}, {185, 199, 109, 153},
                                 {185, 199, 110, 153}, {185, 199, 111, 153} };
char     s_host[48]   = "";
uint16_t s_port       = 80;
char     s_prefix[48] = "/";

void parseBase() {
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
    if (slash) snprintf(s_prefix, sizeof s_prefix, "%s", slash);
}

bool connectSite(WiFiClient& c) {
    IPAddress ip;
    if (ip.fromString(s_host) || WiFi.hostByName(s_host, ip)) {
        if (c.connect(ip, s_port, 8000)) return true;
    }
    if (strcmp(s_host, "squachwatch.com") != 0) return false;
    for (const auto& a : PAGES_IP)
        if (c.connect(IPAddress(a[0], a[1], a[2], a[3]), s_port, 4000)) return true;
    return false;
}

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
        } else if (millis() - t0 > timeoutMs) {
            return false;
        } else {
            delay(5);
        }
    }
}

// The body's length on success, the body waiting in `c`; -1 on anything else.
int32_t get(WiFiClient& c, const char* file) {
    char path[96];
    snprintf(path, sizeof path, "%s%s", s_prefix, file);
    for (int hop = 0; hop < 2; hop++) {
        c.stop();
        if (!connectSite(c)) { Serial.printf("[upd] %s: no connection\n", file); return -1; }
        c.printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: SquachWatch-updater/%s\r\nConnection: close\r\n\r\n",
                 path, s_host, FIRMWARE_VERSION);
        char line[128];
        if (!readLine(c, line, sizeof line, 15000)) { Serial.printf("[upd] %s: no reply\n", file); return -1; }
        int code = 0;
        if (strncmp(line, "HTTP/", 5) == 0) {
            const char* sp = strchr(line, ' ');
            if (sp) code = atoi(sp + 1);
        }
        int32_t len = -1;
        bool html = false;
        char loc[96] = "";
        while (readLine(c, line, sizeof line, 15000) && line[0]) {
            if (strncasecmp(line, "Content-Length:", 15) == 0)    len  = atol(line + 15);
            else if (strncasecmp(line, "Content-Type:", 13) == 0) html = strstr(line + 13, "html") != nullptr;
            else if (strncasecmp(line, "Location:", 9) == 0) {
                const char* v = line + 9;
                while (*v == ' ') v++;
                snprintf(loc, sizeof loc, "%s", v);
            }
        }
        if (code == 200 && !html && len > 0) return len;
        if (code >= 300 && code < 400 && loc[0]) {
            const char* p = loc;
            if (strncasecmp(p, "http://", 7) == 0) { p = strchr(p + 7, '/'); if (!p) p = "/"; }
            if (*p == '/') { snprintf(path, sizeof path, "%s", p); continue; }
        }
        Serial.printf("[upd] %s: HTTP %d%s\n", file, code, html ? ", a web page" : "");
        return -1;
    }
    return -1;
}

// ---- one attempt --------------------------------------------------------------

struct Req {
    char ssid[33];
    char pass[65];
    char from[24];
    char to[24];
};

// Short words for the note SquachWatch shows when this gives up.
const char* shortWhy(Fail f) {
    switch (f) {
        case Fail::WIFI_NOT_FOUND: return "WiFi network not found";
        case Fail::WIFI_PASSWORD:  return "WiFi wouldn't connect";
        case Fail::NO_SITE:        return "Couldn't reach the site";
        case Fail::TIMEOUT:        return "The download stopped";
        case Fail::BAD_SIGNATURE:  return "Not signed by SquachWatch";
        case Fail::TOO_OLD:        return "That version is older";
        case Fail::TOO_BIG:        return "The update is too big";
        default:                   return "The update didn't install";
    }
}

bool joinWifi(const Req& r) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(r.ssid, r.pass[0] ? r.pass : nullptr);
    const uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
        if (WiFi.status() == WL_CONNECT_FAILED) break;
        delay(100);
    }
    return WiFi.status() == WL_CONNECTED;
}

// NONE when the new image is in app0 and the bootloader points at it.
// `wrote` says whether app0 was touched at all.
Fail attempt(const Req& r, bool& wrote) {
    wrote = false;
    UpdScreen::set(Moment::JOIN);
    headline("JOINING WIFI", AMBER);
    detail("");
    noBar();
    if (!joinWifi(r)) {
        const bool gone = WiFi.status() == WL_NO_SSID_AVAIL;
        WiFi.disconnect(true);
        return gone ? Fail::WIFI_NOT_FOUND : Fail::WIFI_PASSWORD;
    }
    Serial.printf("[upd] joined, %s\n", WiFi.localIP().toString().c_str());

    UpdScreen::progress(0, 0);
    UpdScreen::set(Moment::DOWN);
    headline("DOWNLOADING", CYAN);
    detail(r.to[0] ? r.to : "the latest version");
    WiFiClient c;
    char file[48];

    snprintf(file, sizeof file, "%s-firmware.sig", SQW_ENV);
    uint8_t sig[80];
    int32_t n = get(c, file);
    if (n <= 0 || n >= (int32_t)sizeof sig) { c.stop(); WiFi.disconnect(true); return n < 0 ? Fail::NO_SITE : Fail::NOT_SIGNED; }
    int32_t got = 0;
    const uint32_t ts = millis();
    while (got < n && millis() - ts < 15000) {
        const int a = c.read(sig + got, (size_t)(n - got));
        if (a > 0) got += a; else delay(5);
    }
    c.stop();
    if (got != n) { WiFi.disconnect(true); return Fail::NO_SITE; }

    snprintf(file, sizeof file, "%s-firmware.bin", SQW_ENV);
    static uint8_t buf[4096];

    // Look before erasing. begin() wipes app0, so an image that finish()
    // would refuse as a step backwards used to leave the board with nothing
    // to go back to: stuck here until a USB reinstall. Read the download
    // only as far as its version marker (about 15% in), hang up, and refuse
    // an older one while the SquachWatch in app0 is still whole.
    {
        const int32_t psize = get(c, file);
        if (psize <= 0) { c.stop(); WiFi.disconnect(true); return Fail::NO_SITE; }
        OtaCore::peekReset();
        uint32_t prx = 0, plast = millis();
        bool found = false;
        while (prx < (uint32_t)psize && !found) {
            const int a = c.available();
            if (a <= 0) {
                if (!c.connected() || millis() - plast > 15000) break;
                delay(5);
                continue;
            }
            const int k = c.read(buf, a > (int)sizeof buf ? sizeof buf : (size_t)a);
            if (k <= 0) continue;
            found = OtaCore::peekFeed(buf, (size_t)k);
            prx += (uint32_t)k;
            plast = millis();
        }
        c.stop();
        if (!found && prx < (uint32_t)psize) { WiFi.disconnect(true); return Fail::TIMEOUT; }
        const Fail v = OtaCore::peekVerdict();
        Serial.printf("[upd] looked first: \"%s\" after %lu KB, running %s\n",
                      OtaCore::peekVersion(), (unsigned long)(prx / 1024), r.from);
        if (v != Fail::NONE) { WiFi.disconnect(true); return v; }
    }

    const int32_t size = get(c, file);
    if (size <= 0) { c.stop(); WiFi.disconnect(true); return Fail::NO_SITE; }
    Fail f = OtaCore::begin((uint32_t)size, sig, (uint8_t)n);
    if (f != Fail::NONE) { c.stop(); WiFi.disconnect(true); return f; }
    wrote = true;
    Serial.printf("[upd] %ld bytes into app0\n", (long)size);

    uint32_t rx = 0, last = millis(), drawn = 0;
    const uint32_t t0dl = millis();
    bar(0, (uint32_t)size);
    while (rx < (uint32_t)size) {
        const int a = c.available();
        if (a <= 0) {
            if (!c.connected() || millis() - last > 15000) break;
            delay(5);
            continue;
        }
        size_t want = (size_t)a;
        if (want > sizeof buf) want = sizeof buf;
        if (want > (uint32_t)size - rx) want = (uint32_t)size - rx;
        const int k = c.read(buf, want);
        if (k <= 0) continue;
        if (!OtaCore::write(buf, (size_t)k)) { c.stop(); WiFi.disconnect(true); OtaCore::abort(); return Fail::WRITE_ERROR; }
        rx += (uint32_t)k;
        last = millis();
        if (rx - drawn >= (uint32_t)size / 100 || rx == (uint32_t)size) { bar(rx, (uint32_t)size); drawn = rx; }
    }
    Serial.printf("[upd] download took %lu ms\n", (unsigned long)(millis() - t0dl));
    c.stop();
    WiFi.disconnect(true);
    if (rx != (uint32_t)size) {
        Serial.printf("[upd] download stopped at %lu of %ld\n", (unsigned long)rx, (long)size);
        OtaCore::abort();
        return Fail::TIMEOUT;
    }
    UpdScreen::set(Moment::CHECK);
    headline("CHECKING", AMBER);
    detail("signature and version");
    return OtaCore::finish();
}

// Start the SquachWatch in app0, if the bootloader agrees it is whole.
// set_boot_partition() verifies the image first and refuses a broken one.
bool startApp(const char* why) {
    const esp_partition_t* app =
        esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    if (!app || esp_ota_set_boot_partition(app) != ESP_OK) return false;
    Serial.printf("[upd] starting SquachWatch: %s\n", why);
    if (s_fancy) UpdScreen::set(Moment::BACK, why);
    headline("STARTING", GREEN);
    detail("SquachWatch");
    noBar();
    serialFlush();
    delay(s_fancy ? 5000 : 1200);   // long enough to read why
    ESP.restart();
    return true;
}

void park(const char* head, const char* sub) {
    headline(head, PINK);
    detail(sub);
    noBar();
    for (;;) delay(1000);
}

// The same colours SquachWatch draws on this board: the panel's own
// inversion and RGB/BGR baseline (panel_colors.h), with the owner's INVERT
// and colour-swap settings over it, read from SquachWatch's settings.
void applyPanelColours() {
    bool inv = false, swap = false;
    Preferences p;
    if (p.begin("settings", true)) {
        inv  = p.getBool("inv", false);
        swap = p.getBool("rgbswap", false);
        p.end();
    }
    tft.invertDisplay(PANEL_NEEDS_INVERSION != inv);
#ifdef TFT_RGB_ORDER
    const bool baselineBgr = (TFT_RGB_ORDER != TFT_RGB);
#else
    const bool baselineBgr = true;
#endif
    const bool bgr = baselineBgr != swap;
    tft.writecommand(MADCTL_CMD);
    tft.writedata(madctlRotationBits(1) | (bgr ? MADCTL_BGR : 0));
    Serial.printf("[upd] colours: invert %d (panel %d, setting %d), %s\n", PANEL_NEEDS_INVERSION != inv,
                  PANEL_NEEDS_INVERSION, inv, bgr ? "BGR" : "RGB");
}

}  // namespace

void setup() {
    Serial.begin(SERIAL_BAUD);
    // Carried for SquachWatch, which reads it out of this program's flash.
    // Naming it here also keeps the linker from dropping it.
    Serial.printf("[upd] the shelf: %.8s, %lu bytes\n", (const char*)Shelf::g_base, (unsigned long)Shelf::SIZE);
    delay(30);
    Serial.printf("\n[upd] SquachWatch updater %s for %s\n", FIRMWARE_VERSION, SQW_ENV);
    tft.init();
    tft.setRotation(1);
    applyPanelColours();
    W = tft.width();
    H = tft.height();
    frame();
    parseBase();

    Req r{};
    bool have = false, done = false;
    uint8_t tries = 0;
    {
        Preferences p;
        if (p.begin(NS, false)) {
            have = p.isKey("ssid");
            snprintf(r.ssid, sizeof r.ssid, "%s", p.getString("ssid", "").c_str());
            snprintf(r.pass, sizeof r.pass, "%s", p.getString("pass", "").c_str());
            snprintf(r.from, sizeof r.from, "%s", p.getString("from", "").c_str());
            snprintf(r.to,   sizeof r.to,   "%s", p.getString("to", "").c_str());
            done  = p.getBool("done", false);
            tries = p.getUChar("n", 0);
            p.end();
        }
    }
    if (!have || !r.ssid[0]) {
        if (!startApp("nothing was asked for")) park("CAN'T START", "Reinstall at squachwatch.com");
        return;
    }

    // Back here after a new image was installed: it did not confirm itself.
    if (done) Serial.println("[upd] the new version didn't start; downloading it again");
    OtaCore::setRunningVersion(r.from);
    UpdScreen::set(Moment::JOIN);
    UpdScreen::begin(tft, r.from, r.to);
    s_fancy = true;

    for (uint8_t round = 0;; round++) {
        {
            Preferences p;
            if (p.begin(NS, false)) { p.putUChar("n", (uint8_t)(tries + round + 1)); p.end(); }
        }
        bool wrote = false;
        const Fail f = attempt(r, wrote);
        if (f == Fail::NONE) {
            Preferences p;
            if (p.begin(NS, false)) { p.putBool("done", true); p.end(); }
            Serial.println("[upd] installed; restarting into it");
            UpdScreen::set(Moment::DONE);
            headline("INSTALLED", GREEN);
            detail(r.to[0] ? r.to : "");
            noBar();
            serialFlush();
            delay(s_fancy ? 5000 : 1500);   // "we now return you..."
            ESP.restart();
        }
        Serial.printf("[upd] attempt %u: %s\n", (unsigned)(round + 1), OtaCore::failWords(f));

        // Nothing written and nothing installed before: the old version is
        // still there. Give it back after two tries, with the reason -- at
        // once for an older image, which another try won't change.
        if (!wrote && !done && (round >= 1 || f == Fail::TOO_OLD)) {
            Preferences p;
            if (p.begin(NS, false)) { p.putString("res", shortWhy(f)); p.end(); }
            if (startApp(shortWhy(f))) return;
        }
        const uint32_t wait = round < 3 ? 10000u : 60000u;
        UpdScreen::retryAt(millis() + wait);
        UpdScreen::set(Moment::RETRY, shortWhy(f));
        headline("TRYING AGAIN", AMBER);
        detail(shortWhy(f));
        noBar();
        Serial.printf("[upd] next try in %lu s\n", (unsigned long)(wait / 1000));
        delay(wait);
    }
}

void loop() { delay(1000); }

#endif  // SQW_UPDATER
