// DSQWatch — wall-clock time. See clock.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "version.h"
#include "fastmem.h"
#include "serial_hello.h"
#include "serial_drain.h"
#include "clock.h"
#include "clock_text.h"
#include "sd_save.h"
#include "scan_num.h"
#ifndef SQW_ENV
#define SQW_ENV "unknown"   // the emulator; extra_script.py sets it for a board
#endif
#include "serial_flush.h"
#include "detection.h"   // WINDOW N, for the bench; RADIO
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_phy_init.h> // RADIO FULLCAL
#endif
#include "flood_bench.h" // FLOOD N, for the bench (a no-op outside FLOOD_BENCH builds)
#include "settings.h"
#include "blackbox.h"    // BLACKBOX dumps it
#include "frame_push.h"  // PUSH, the frame-push switch
#include "fast_sprite.h" // FAST, the sprite fast-path switch
#include "draw_band.h"   // BAND, the 3.5in row gate

#if defined(PRIM_BENCH)
// PRIM, developer builds only: main.cpp runs the primitive benchmark on its next pass.
extern volatile bool g_benchPrimNow;
#endif
#if defined(ARDUINO_ARCH_ESP32)
// MEM reads the board itself: FreeRTOS for the stacks, NVS for the store.
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <esp_heap_caps.h>
#endif
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>
#include <sys/time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>   // strncasecmp

// INVERT: the colour-check toggle, from the console, for bringing up a panel nobody can read yet.
extern volatile bool g_consoleInvert;
extern volatile bool g_consoleAdc;
extern volatile uint8_t g_consoleHello;
extern volatile bool g_consolePins;
extern volatile bool g_consoleI2c;
extern volatile bool g_consoleWatchTest;
extern volatile bool g_consoleScreen;

namespace Clock {

// 2025-01-01. An ESP32 that has never been told the time reports 1970, and
// a mistyped command is usually either tiny or enormous, so one threshold
// screens out both the unset case and the fat-fingered one.
static const uint32_t kPlausible = 1735689600u;

static Preferences s_prefs;
static bool        s_begun    = false;
static uint32_t    s_born     = 0;
static bool        s_guess    = false;   // running from the note to self
static uint32_t    s_lastNote = 0;       // millis() of the last note written
#if defined(ARDUINO_ARCH_ESP32)
// The guess outlives a restart the same way the time it guessed does. It did
// not: the note's time stayed in the system clock across the next restart or
// POWER OFF wake, and that boot, finding a clock already set, took it as a
// real one -- the 3.5" ran ten and a half hours slow, trusted, after a flash
// (2026-10-12). RTC RAM keeps the flag next to the time it describes.
static const uint32_t GUESS_MAGIC = 0x6E55E550u;
RTC_NOINIT_ATTR static uint32_t s_guessWord;
#endif
static void setGuess(bool g) {
    s_guess = g;
#if defined(ARDUINO_ARCH_ESP32)
    s_guessWord = g ? GUESS_MAGIC : 0u;
#endif
}
static const uint32_t NOTE_EVERY_MS = 10u * 60u * 1000u;

#if !defined(ARDUINO_ARCH_ESP32)
// The emulator: SQUACH_EPOCH in the environment pins the clock to a moment
// (moving forward with millis() from there), so a one-shot screen renders
// the same at any hour. Without it the host's real clock is used.
static uint32_t s_simEpoch = 0, s_simMs0 = 0;
static bool     s_simInit  = false;
static void simInit() {
    if (s_simInit) return;
    s_simInit = true;
    const char* e = getenv("SQUACH_EPOCH");
    if (e && *e) { s_simEpoch = (uint32_t)strtoul(e, nullptr, 10); s_simMs0 = millis(); }
}
#endif

static uint32_t rawNow() {
#if !defined(ARDUINO_ARCH_ESP32)
    simInit();
    if (s_simEpoch) return s_simEpoch + (millis() - s_simMs0) / 1000u;
#endif
    return (uint32_t)time(nullptr);
}

// Deliberately backed by the system clock rather than by a variable of our
// own. settimeofday puts it in the RTC domain, which keeps counting across
// a software reset -- so a watchdog reboot, a panic, or the SD-card boot
// loop does not take the time with it. A private static would.
// A clock this far past the build is not set, it is stale: the
// chip keeps its system time across resets while it stays powered, and
// other firmware can leave anything in the RTC. Trusted, that would have blocked every real
// time offer. Six
// years past the build date is the line.
static uint32_t farFuture() {
    static uint32_t limit = 0;
    if (!limit) {
        const char* d = __DATE__;          // "Sep 22 2026"
        const int year = atoi(d + 7);
        limit = (uint32_t)((year - 1970 + 6) * 365.25 * 86400.0);
    }
    return limit;
}
bool isSet() {
    const uint32_t t = rawNow();
    return t > kPlausible && t < farFuture();
}
bool trusted() { return isSet() && !s_guess; }

uint32_t nowEpoch() {
    const uint32_t t = rawNow();
    return (t > kPlausible && t < farFuture()) ? t : 0u;
}

// The first time this board knows the date, that date is kept.
static void noteKnown() {
    if (!s_begun || s_born) return;
    s_born = nowEpoch();
    if (s_born) s_prefs.putUInt("born", s_born);
}

static void writeSystemClock(uint32_t epoch) {
#if defined(ARDUINO_ARCH_ESP32)
    struct timeval tv;
    tv.tv_sec  = (time_t)epoch;
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);
#else
    // The emulator keeps its own epoch (see rawNow): the host's clock is not
    // ours to set.
    simInit();
    s_simEpoch = epoch; s_simMs0 = millis();
#endif
}

static void (*s_onSet)(uint32_t) = nullptr;

bool setEpoch(uint32_t epoch) {
    if (epoch <= kPlausible) return false;
    // A real answer, from wherever: the guess is over, and the note is
    // brought up to date at once rather than ten minutes from now.
    setGuess(false);
    writeSystemClock(epoch);
    noteKnown();
    if (s_begun) { s_prefs.putUInt("last", epoch); s_lastNote = millis(); }
    if (s_onSet && isSet()) s_onSet(epoch);
    return true;
}

uint32_t uptimeSec() { return millis() / 1000u; }

void formatUptime(char* out, size_t n) {
    const uint32_t s = uptimeSec();
    const uint32_t d = s / 86400u;
    const uint32_t h = (s % 86400u) / 3600u;
    const uint32_t m = (s % 3600u) / 60u;
    const uint32_t sec = s % 60u;
    if (d) snprintf(out, n, "%lud %02lu:%02lu:%02lu",
                    (unsigned long)d, (unsigned long)h,
                    (unsigned long)m, (unsigned long)sec);
    else   snprintf(out, n, "%02lu:%02lu:%02lu",
                    (unsigned long)h, (unsigned long)m, (unsigned long)sec);
}

static bool localNow(struct tm& tmv, uint32_t epoch = 0) {
    if (!isSet()) return false;
    const time_t t = (time_t)(epoch ? epoch : nowEpoch());
    localtime_r(&t, &tmv);
    return true;
}

void formatClock(char* out, size_t n) {
    struct tm tmv;
    if (!localNow(tmv)) { snprintf(out, n, "not set"); return; }
    snprintf(out, n, "%04d-%02d-%02d %02d:%02d%s",
             tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
             tmv.tm_hour, tmv.tm_min, s_guess ? " at least" : "");
}

void formatStamp(uint32_t ms, char* out, size_t n) {
    if (trusted()) {
        // Wind the wall clock back by however long ago the stamp was
        // taken. The stamp itself is a millis() value, so the arithmetic
        // has to happen in uptime and only then convert.
        const uint32_t nowMs  = millis();
        const uint32_t agoSec = (nowMs > ms) ? (nowMs - ms) / 1000u : 0u;
        struct tm then, today;
        localNow(then, nowEpoch() - agoSec);
        localNow(today);
        if (then.tm_yday == today.tm_yday && then.tm_year == today.tm_year)
            snprintf(out, n, "%02d:%02d", then.tm_hour, then.tm_min);
        else
            // Another day: the date says more than the hour would.
            snprintf(out, n, "%d/%d", then.tm_mon + 1, then.tm_mday);
        return;
    }
    // Unchanged from before the clock existed: minutes and seconds since
    // boot. Not useful for telling the time, but it still orders events,
    // which is all it ever did.
    const uint32_t sec = ms / 1000u;
    snprintf(out, n, "%02lu:%02lu",
             (unsigned long)(sec / 60u), (unsigned long)(sec % 60u));
}

void formatEpochStamp(uint32_t epoch, char* out, size_t n) {
    if (!epoch) { snprintf(out, n, "--:--"); return; }
    // The zone is applied at boot whether or not the clock is set, so a
    // stamp from a boot that knew the time still reads right in one that
    // does not; it just cannot say "today".
    struct tm then, today;
    const time_t t = (time_t)epoch;
    localtime_r(&t, &then);
    if (localNow(today) && then.tm_yday == today.tm_yday && then.tm_year == today.tm_year)
        snprintf(out, n, "%02d:%02d", then.tm_hour, then.tm_min);
    else
        snprintf(out, n, "%d/%d", then.tm_mon + 1, then.tm_mday);
}

// ---- the calendar ------------------------------------------------------
uint8_t  hour()    { struct tm t; return localNow(t) ? (uint8_t)t.tm_hour : 0; }
uint8_t  minute()  { struct tm t; return localNow(t) ? (uint8_t)t.tm_min  : 0; }

uint32_t localDayOf(uint32_t epoch) {
    // Days since the epoch in LOCAL time: the UTC day number shifted by the
    // zone, so midnight here is where the count ticks.
    const time_t e = (time_t)epoch;
    struct tm t, u;
    localtime_r(&e, &t); gmtime_r(&e, &u);
    int32_t day = (int32_t)(e / 86400);
    if (t.tm_yday != u.tm_yday || t.tm_year != u.tm_year) {
        // Local is on the other side of a UTC midnight, one way or the other.
        const bool ahead = (t.tm_year > u.tm_year) || (t.tm_year == u.tm_year && t.tm_yday > u.tm_yday);
        day += ahead ? 1 : -1;
    }
    return (uint32_t)day;
}
uint32_t localDay() {
    struct tm t;
    return localNow(t) ? localDayOf(nowEpoch()) : 0;
}

static const char* const DAY_NAMES[]   = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
static const char* const MONTH_NAMES[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                           "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };

void formatDate(char* out, size_t n) {
    struct tm t;
    if (!localNow(t)) { snprintf(out, n, "NO DATE YET"); return; }
    snprintf(out, n, "%s %s %d", DAY_NAMES[t.tm_wday], MONTH_NAMES[t.tm_mon], t.tm_mday);
}

void shortDate(char* out, size_t n) {
    struct tm t;
    if (!localNow(t)) { out[0] = 0; return; }
    snprintf(out, n, "%s %d", MONTH_NAMES[t.tm_mon], t.tm_mday);
}

void formatTime(char* out, size_t n) {
    struct tm t;
    if (!localNow(t)) { snprintf(out, n, "--:--"); return; }
    snprintf(out, n, "%02d:%02d", t.tm_hour, t.tm_min);
}

// ---- set by hand ----------------------------------------------------------
void localText(char* out, size_t n) {
    struct tm t;
    if (!localNow(t)) { snprintf(out, n, "%s", ""); return; }
    snprintf(out, n, "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
}
bool setLocalText(const char* s) {
    const uint32_t e = ClockText::epochOf(s);      // in the zone Settings applied
    return e && e < farFuture() && setEpoch(e);
}

// ---- the zone ------------------------------------------------------------
// POSIX rules rather than fixed offsets so daylight saving takes care of
// itself. Names are what fits a settings row.
struct Zone { const char* name; const char* rule; };
static const Zone ZONES[] = {
    { "US EASTERN",  "EST5EDT,M3.2.0,M11.1.0" },
    { "US CENTRAL",  "CST6CDT,M3.2.0,M11.1.0" },
    { "US MOUNTAIN", "MST7MDT,M3.2.0,M11.1.0" },
    { "ARIZONA",     "MST7" },
    { "US PACIFIC",  "PST8PDT,M3.2.0,M11.1.0" },
    { "ALASKA",      "AKST9AKDT,M3.2.0,M11.1.0" },
    { "HAWAII",      "HST10" },
    { "ATLANTIC",    "AST4ADT,M3.2.0,M11.1.0" },
    { "NEWFOUNDLAND","NST3:30NDT,M3.2.0,M11.1.0" },
    { "BRAZIL",      "<-03>3" },
    { "UTC",         "UTC0" },
    { "UK",          "GMT0BST,M3.5.0/1,M10.5.0" },
    { "EU CENTRAL",  "CET-1CEST,M3.5.0,M10.5.0/3" },
    { "EU EASTERN",  "EET-2EEST,M3.5.0/3,M10.5.0/4" },
    { "MOSCOW",      "MSK-3" },
    { "INDIA",       "IST-5:30" },
    { "CHINA",       "CST-8" },
    { "JAPAN",       "JST-9" },
    { "AUS EASTERN", "AEST-10AEDT,M10.1.0,M4.1.0/3" },
    { "AUS WESTERN", "AWST-8" },
    { "NEW ZEALAND", "NZST-12NZDT,M9.5.0,M4.1.0/3" },
    // The rest came with issue #19. Appended, never inserted: a board keeps
    // its zone as an index in NVS, so a zone that moved would put every
    // board already set to it an hour or more out. ORDER below is where they show up.
    { "MEXICO",      "CST6" },                            // no daylight saving since 2022
    { "COLOMBIA",    "<-05>5" },                          // and Peru, Ecuador, Panama, Cancun
    { "CHILE",       "<-04>4<-03>,M9.1.6/24,M4.1.6/24" },
    { "ARGENTINA",   "<-03>3" },
    { "W AFRICA",    "WAT-1" },                           // Nigeria, Algeria, Tunisia: no summer time
    { "S AFRICA",    "SAST-2" },
    { "E AFRICA",    "EAT-3" },
    { "ISRAEL",      "IST-2IDT,M3.4.4/26,M10.5.0" },
    { "TURKEY",      "<+03>-3" },
    { "GULF",        "<+04>-4" },                         // Dubai, Oman, the Caucasus
    { "PAKISTAN",    "PKT-5" },
    { "BANGLADESH",  "<+06>-6" },
    { "SE ASIA",     "<+07>-7" },                         // Thailand, Vietnam, Jakarta
    { "SINGAPORE",   "<+08>-8" },                         // and Malaysia, the Philippines
    { "KOREA",       "KST-9" },
    { "QUEENSLAND",  "AEST-10" },                         // Brisbane: AUS EASTERN's hour, no summer time
    { "AUS CENTRAL", "ACST-9:30ACDT,M10.1.0,M4.1.0/3" },
    { "DARWIN",      "ACST-9:30" },
};
static const uint8_t ZONES_N = sizeof(ZONES) / sizeof(ZONES[0]);

// The order PREV/NEXT and the settings row walk them: west to east from the
// US, the way the list always started. Indexes into ZONES.
static const uint8_t ORDER[] = {
    0, 1, 2, 3, 4, 5, 6,                 // the US
    21, 22, 23, 7, 8, 9, 24,             // Mexico to Argentina
    10, 11, 25, 12, 26, 13, 28, 27,      // UTC, UK, Africa, Europe, Israel
    29, 14, 30, 31, 15, 32, 33,          // Turkey to SE Asia
    16, 34, 19, 35, 17,                  // China to Japan
    38, 37, 36, 18, 20,                  // Australia, New Zealand
};
static_assert(sizeof(ORDER) == ZONES_N, "every zone once in ORDER");

uint8_t     zoneCount()        { return ZONES_N; }
const char* zoneName(uint8_t i){ return ZONES[i < ZONES_N ? i : 0].name; }
uint8_t zoneStep(uint8_t i, int dir) {
    uint8_t at = 0;
    for (uint8_t k = 0; k < ZONES_N; k++) if (ORDER[k] == i) { at = k; break; }
    return ORDER[(at + ZONES_N + (dir < 0 ? -1 : 1)) % ZONES_N];
}
void applyZone(uint8_t i) {
    setenv("TZ", ZONES[i < ZONES_N ? i : 0].rule, 1);
    tzset();
}

// ---- the board's own history ----------------------------------------------
uint32_t bornEpoch() { return s_born; }

void begin() {
    if (s_begun) return;
    s_prefs.begin("clock", false);
    s_begun    = true;
    s_born     = s_prefs.getUInt("born", 0);
    // Carried across a soft reset with the date already known: the first
    // such boot is still the first day.
    if (isSet()) {
#if defined(ARDUINO_ARCH_ESP32)
        if (s_guessWord == GUESS_MAGIC) {
            s_guess = true;
            Serial.println("[clock] still the note's guess from before the restart");
            return;
        }
#endif
        noteKnown();
        return;
    }
    // A cold boot: the note to self, if there is one, as a floor.
    const uint32_t last = s_prefs.getUInt("last", 0);
    if (last > kPlausible) {
        writeSystemClock(last);
        setGuess(true);
        char buf[40];
        formatClock(buf, sizeof buf);
        Serial.printf("[clock] no clock; starting from the last note: %s\n", buf);
    }
}

void tick(uint32_t now) {
    // The note: only a real time is worth writing, and not too often --
    // flash has a life, and ten minutes of doubt is nothing next to a
    // night with the power off.
    if (!s_begun || !trusted()) return;
    if (now - s_lastNote < NOTE_EVERY_MS) return;
    s_lastNote = now;
    s_prefs.putUInt("last", nowEpoch());
}

void pollSerial() {
    // A line buffer rather than a parser. Anything that is not the one
    // command is answered and dropped -- this is a debug port, and silence
    // in response to a typo is worse than a line of help.
    static char line[128];
    static uint8_t len = 0;

    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\r') continue;
        if (c != '\n') {
            if (len < sizeof(line) - 1) line[len++] = (char)c;
            continue;   // keep reading; an over-long line is truncated, not split
        }
        line[len] = '\0';
        len = 0;
        if (line[0] == '\0') continue;
        // WHO: which build this is.
        if (strcasecmp(line, "WHO") == 0) {
            Serial.printf("[who] board=%s version=%s\n", SQW_ENV, FIRMWARE_VERSION);
            continue;
        }
        if (strncasecmp(line, "FASTMEM", 7) == 0) {   // the faster memory's own test (fastmem.h)
            if (!FastMem::console(line + 7)) serialSay(FastMem::status());
            continue;
        }
        if (strcasecmp(line, "HELP") == 0)  { SerialHello::help(serialSay); continue; }
        if (strcasecmp(line, "HELLO") == 0) { g_consoleHello = 1; continue; }
        if (strcasecmp(line, "CRASH") == 0) { g_consoleHello = 2; continue; }
        if (strncasecmp(line, "FLOOD ", 6) == 0) {
            // A thousand a second is five times the loudest room measured;
            // a typo like -1 would be sixty-five thousand in one burst.
            int n = atoi(line + 6);
            if (n < 0) n = 0;
            if (n > 1000) n = 1000;
            floodSet((uint16_t)n);
            continue;
        }
        if (strncasecmp(line, "SCAN ", 5) == 0) {
            const char* a = line + 5;
            while (*a == ' ') a++;
            if      (strcasecmp(a, "ACTIVE")  == 0) { setScanPin(1); Serial.println("[scan] pinned ACTIVE"); }
            else if (strcasecmp(a, "PASSIVE") == 0) { setScanPin(2); Serial.println("[scan] pinned PASSIVE"); }
            else if (strcasecmp(a, "AUTO")    == 0) { setScanPin(0); Serial.println("[scan] back to AUTO"); }
            else Serial.println("[scan] unknown. One of: ACTIVE, PASSIVE, AUTO");
            continue;
        }
        if (strncasecmp(line, "INTERVAL ", 9) == 0) {
            unsigned ms = 0, win = 0;
            unsigned mw[2]; if (ScanNum::uints(line + 9, mw, 2)) { ms = mw[0]; win = mw[1];
                setScanInterval((uint16_t)ms, (uint8_t)win);
                Serial.printf("[scan] interval %u ms, window %u ms from the next restart\n", ms, win);
            }
            continue;
        }
        if (strncasecmp(line, "WINDOW ", 7) == 0) {
            setScanWindow((uint8_t)atoi(line + 7));
            continue;
        }
        if (strcasecmp(line, "INVERT") == 0) { g_consoleInvert = true; continue; }
        if (strcasecmp(line, "ADC") == 0)    { g_consoleAdc = true; continue; }
        if (strcasecmp(line, "PINS") == 0)   { g_consolePins = true; continue; }
        if (strcasecmp(line, "I2C") == 0)    { g_consoleI2c = true; continue; }
        if (strcasecmp(line, "WATCHTEST") == 0) { g_consoleWatchTest = true; continue; }
        if (strcasecmp(line, "SCREEN") == 0) { g_consoleScreen = true; continue; }
#if defined(ARDUINO_ARCH_ESP32)   // the radios themselves: nothing to ask in the emulator
        if (strcasecmp(line, "RADIO FULLCAL") == 0) {
            // Throw away the radio's saved tuning and restart: the next boot
            // has nothing to load, so it calibrates from scratch.
            Serial.printf("[radio] erasing saved RF calibration: err %d; restarting\n", (int)esp_phy_erase_cal_data_in_nvs());
            delay(300);
            ESP.restart();
        }
        if (strncasecmp(line, "RADIO", 5) == 0) { radioReport(strcasestr(line, "SCAN") != nullptr); continue; }
#endif
        if (strncasecmp(line, "ZONE ", 5) == 0) {
            // ZONE US EASTERN, or ZONE 4.
            const char* arg = line + 5;
            while (*arg == ' ') arg++;
            int found = -1;
            if (*arg >= '0' && *arg <= '9') {
                const long i = strtol(arg, nullptr, 10);
                if (i >= 0 && i < (long)zoneCount()) found = (int)i;
            } else {
                for (uint8_t i = 0; i < zoneCount(); i++)
                    if (strcasecmp(arg, zoneName(i)) == 0) { found = i; break; }
            }
            if (found >= 0) {
                Settings::setTimeZone((uint8_t)found);
                char buf[32];
                formatClock(buf, sizeof buf);
                Serial.printf("[zone] %s (%s)\n", zoneName((uint8_t)found), buf);
            } else {
                Serial.print("[zone] unknown. One of:");
                for (uint8_t i = 0; i < zoneCount(); i++) Serial.printf(" %s,", zoneName(i));
                Serial.println();
            }
        } else if (strncasecmp(line, "TIME ", 5) == 0) {
            const uint32_t e = (uint32_t)strtoul(line + 5, nullptr, 10);
            if (setEpoch(e)) {
                char buf[32];
                formatClock(buf, sizeof(buf));
                Serial.printf("[clock] set to %s\n", buf);
            } else {
                Serial.printf("[clock] refused %lu -- expected seconds since "
                              "the epoch, e.g. TIME %lu\n",
                              (unsigned long)e, (unsigned long)kPlausible + 1u);
            }
#if defined(PRIM_BENCH)
        } else if (strncasecmp(line, "PRIM", 4) == 0) {
            // Times every drawing primitive on the real frame buffer; see
            // runPrimBench() in main.cpp. Runs on the next pass of loop().
            g_benchPrimNow = true;
            Serial.println("[prim] on the next frame");
#endif
        } else if (strncasecmp(line, "BAND", 4) == 0) {
            // BAND ON/OFF: the 3.5in's per-pass row gate. Nothing anywhere
            // else -- the other boards draw one pass over a whole frame, and
            // the gate is not compiled into them at all.
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (strncasecmp(arg, "ON", 2) == 0)       DrawBand::setEnabled(true);
            else if (strncasecmp(arg, "OFF", 3) == 0) DrawBand::setEnabled(false);
            Serial.printf("[band] row gate %s\n", DrawBand::enabled() ? "on" : "off (whole screen, both passes)");
        } else if (strncasecmp(line, "FAST", 4) == 0) {
            // FAST ON / FAST OFF: the sprite's fast primitives, or the library's.
#if defined(ARDUINO_ARCH_ESP32)
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (strncasecmp(arg, "OFF", 3) == 0) FastSprite::setFast(false);
            else if (strncasecmp(arg, "ON", 2) == 0) FastSprite::setFast(true);
            Serial.printf("[fast] %s\n", FastSprite::fast() ? "on" : "off -- the library's primitives");
#else
            Serial.println("[fast] not on this build");
#endif
        } else if (strncasecmp(line, "PUSH", 4) == 0) {
            // PUSH / PUSH ON / PUSH OFF. The switch for the overlapped frame
            // push. Not behind BENCH_TOOLS on purpose: its whole job is to
            // rule the new path out on a board that is drawing strangely,
            // which will not be happening at a bench.
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (!FramePush::available()) {
                Serial.println("[push] not on this board");
            } else if (strncasecmp(arg, "ON", 2) == 0) {
                FramePush::setEnabled(true);
                Serial.println("[push] overlapped push on");
            } else if (strncasecmp(arg, "OFF", 3) == 0) {
                FramePush::setEnabled(false);
                Serial.println("[push] off -- the ordinary push until the next boot");
            } else {
                Serial.printf("[push] %s. PUSH ON / PUSH OFF to change it\n",
                              FramePush::enabled() ? "on" : "off");
            }
        } else if (strncasecmp(line, "BLACKBOX", 8) == 0) {
            BlackBox::dump();
        } else if (strncasecmp(line, "LOG", 3) == 0) {
            logDump();
#if defined(ARDUINO_ARCH_ESP32)
#if SQW_SD_SAVE
        } else if (strncasecmp(line, "SAVE", 4) == 0) {
            SdSave::console(line[4] == ' ' ? line + 5 : "");
#endif
        } else if (strncasecmp(line, "MEM", 3) == 0) {
            // Where the RAM actually is: the heap, the spare room at the
            // bottom of every task's stack, and how full the settings store
            // is. The stacks are fixed sizes picked years ago and never
            // measured; a store that fills up stops saving settings quietly.
            Serial.printf("[mem] heap %lu free, %lu largest\n",
                          (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                          (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
            // MEM DUMP: every block of the heap, taken and free, with its size.
            // Where the room went, and in how many pieces what is left sits.
            if (strncasecmp(line + 3, " DUMP", 5) == 0) heap_caps_dump(MALLOC_CAP_8BIT);
            // uxTaskGetSystemState needs a trace facility this build does
            // not carry, so the tasks are asked for by name -- the ones with
            // a stack size somebody picked, which is the question here.
            static const char* TASKS[] = { "loopTask", "nimble_host", "btController",
                                           "wifi", "tiT", "esp_timer", "arduino_events",
                                           "sys_evt", "ping", "IDLE" };
            for (uint8_t i = 0; i < sizeof TASKS / sizeof TASKS[0]; i++) {
                TaskHandle_t th = xTaskGetHandle(TASKS[i]);
                if (!th) continue;
                Serial.printf("[mem] task %-16s spare %lu bytes\n", TASKS[i],
                              (unsigned long)uxTaskGetStackHighWaterMark(th));
            }
            nvs_stats_t ns;
            if (nvs_get_stats(nullptr, &ns) == ESP_OK)
                Serial.printf("[mem] settings store %u of %u entries used (%u free), %u namespaces\n",
                              (unsigned)ns.used_entries, (unsigned)ns.total_entries,
                              (unsigned)ns.free_entries, (unsigned)ns.namespace_count);
            else
                Serial.println("[mem] settings store: no stats");
#endif
#ifdef BENCH_TOOLS
        } else if (strncasecmp(line, "CRASH ME", 8) == 0) {
            // Bench builds only (-DBENCH_TOOLS=1): a deliberate panic, to
            // prove the crash history catches one.
            Serial.println("[bench] crashing on purpose");
            serialFlush();
            volatile int* p = nullptr;
            *p = 1;
#endif
        } else {
            Serial.printf("[clock] unknown command. TIME <epoch seconds> sets the clock, "
                          "ZONE <name> the zone.\n");
        }
    }
}

}  // namespace Clock
