// SquachWatch-CYD — wall-clock time. See clock.h.
#include "fastmem.h"
#include "serial_hello.h"
#include "serial_drain.h"
#include "sdr_radio.h"
#include "clock.h"
#include "sd_save.h"
#include "scan_num.h"
#ifndef SQW_ENV
#define SQW_ENV "unknown"   // the emulator; extra_script.py sets it for a board
#endif
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
#include "december.h"
#if defined(MEOWKIT)
#include "meowkit_board.h"   // MEOW: the board's expander and power chip, read back
#endif
#include "serial_flush.h"
#include "security.h"   // a locked device takes no console commands
#include "ota_wifi.h"    // the WIFI command lists the saved networks
#if defined(TAB5)
#include "tab5_radio.h"   // C6UPDATE, for the bench
#endif
#if defined(SENSE_CYD_APP)
#include "sense_cyd.h"      // SENSE <cmd>
void consoleFrameShot();     // main.cpp: SENSE SHOT
#endif
#include "detection.h"   // WINDOW N, for the bench; RADIO
#if defined(ARDUINO_ARCH_ESP32) && !defined(SQW_NO_RADIO)
#include <esp_phy_init.h> // RADIO FULLCAL (not on the Tab5: the P4 has no radio of its own)
#endif
#include "flood_bench.h" // FLOOD N, for the bench (a no-op outside FLOOD_BENCH builds)
#include "settings.h"
#include "wigle_up.h"      // WIGLEKEY, from the flasher page
#include "encounters.h"    // ENCOUNTER <n>, for the bench
#include "crowd_bench.h"
#include "blackbox.h"    // BLACKBOX dumps it
#include "pet.h"         // YETI DISCO / YETI FLOSS
#include "ota_core.h"    // VERTEST, on bench builds
#include "frame_push.h"  // PUSH, the frame-push switch
#include "fast_sprite.h" // FAST, the sprite fast-path switch
#include "ui_clear.h"    // PACE, the mascot step clock
#include "draw_band.h"   // BAND, the 3.5in row gate
#include "squachy.h"     // TEMPO, his durations
#if defined(BENCH_TOOLS) && SQUACH_MESH
#include "meshtalk.h"    // SQUAD JOIN / SAY / TEXT / EMOTE, for testing the phone app
#endif
#include "lora_sniffer.h" // LORA ..., the radio (a no-op on a board without one)
#include "tag_ring.h"     // RING NAME <text>, for the bench
#include "art_packs.h"    // PACK LS / PACK PUT, from the flasher page
bool consoleCardAway() __attribute__((weak));   // main.cpp: HUMAN SENSING has the card unmounted (a board short of memory)
// THEATER PLAY / PICK: the show's (ui_signal.cpp), where a build has it
__attribute__((weak)) void uiSignalConsoleFilm(const char*);
__attribute__((weak)) void uiSignalConsolePick(int);

// RUNTIME: main.cpp lists how long the last few boots ran.
volatile bool g_consoleRuntime = false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(TWATCH_S3)
extern volatile bool g_consoleCharge;   // main.cpp: CHARGE, the CYDs' charge mode
#endif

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
#if defined(ARDUINO_ARCH_ESP32)
#include <WiFi.h>
#include <WiFiUdp.h>
#endif

#ifdef BENCH_TOOLS
// Set by UPDATE NOW below, acted on by main.cpp's loop, which owns it.
extern volatile bool g_benchUpdateNow;
extern volatile bool g_benchUpdateStop;
#endif
// INVERT and ROT: the colour-check toggles and the corner rotate button,
// from the console, for bringing up a panel nobody can read yet.
extern volatile bool g_consoleInvert;
extern volatile bool g_consoleAdc;
extern volatile bool g_consoleXyzzy;
#if defined(BOOT_SIGNAL)
extern volatile uint8_t g_consoleIntro;
#endif
extern volatile bool g_consoleSignal;   // SIGNAL: the show, on every board
extern volatile bool g_consoleLegend;
extern volatile uint8_t g_consoleHeadsUp;
extern volatile bool g_consoleClippy;
extern volatile bool g_consoleToaster;
extern volatile bool g_consoleBall;
extern volatile bool g_consoleRing;
extern volatile bool g_consoleMeaty;
extern volatile bool g_consoleAlley;
extern volatile bool g_consolePet;
extern volatile bool g_consoleJail;
extern volatile bool g_consoleFree;
extern volatile uint8_t g_consoleHello;
#if SQW_TRACKBALL
// TBALL: the T-Deck trackball's edges on the console, on or off; TBALL n:
// how many edges make one step (main.cpp, smallKeysRead).
extern volatile uint8_t g_ballEdgesPerStep;
extern volatile bool    g_ballTrace;
void tdeckBallStatus();   // the counts and the lines' levels, after either
#endif
#if SQW_DEVTOOLS
#include "shake.h"
extern volatile uint8_t  g_devKey;
extern volatile uint16_t g_devKeyMs;
extern char g_devSdPath[48];
extern volatile bool g_devGpsLogRearm;
extern volatile bool     g_devShot;
extern volatile bool g_devShotExt;
extern volatile bool     g_devQuiet;
extern volatile uint8_t  g_devImu;
extern char              g_devType[48];
extern volatile uint8_t  g_devTypeAt, g_devTypeN;
#endif
#if defined(CARDPUTER_ADV)
extern volatile int8_t g_consoleExt;
#endif
extern volatile bool g_consoleOutfitSet;
extern volatile bool g_consoleAura;
extern volatile bool g_consoleStar;
extern volatile int8_t g_consoleOutfit;
extern volatile bool g_consolePins;
extern volatile bool g_consoleI2c;
extern volatile bool g_consoleWatchTest;
extern volatile bool g_consoleRotate;
extern volatile bool g_consoleBatt;
extern volatile bool g_consoleBattLog;
extern volatile int8_t g_consoleSound;
extern volatile bool g_consoleScreen;
extern volatile int8_t g_consoleLoraSet;   // main.cpp: LORASET, the T-Deck's LORA SETTINGS from the bench
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)
extern volatile bool g_consolePowerOff;   // main.cpp: POWER OFF, the Freenove boards' deep sleep
extern volatile bool g_consoleNapTest;       // main.cpp: NAPTEST, POWER OFF that wakes itself 3 s later
extern volatile bool g_consolePowerLog;   // main.cpp: POWERLOG, the power diary
#endif
extern volatile bool g_consoleRadioTest;
extern volatile bool g_consolePmu;
extern volatile uint8_t g_consoleGps;
extern volatile int32_t g_consoleFakeLat7, g_consoleFakeLon7;
extern volatile bool g_consoleRtc;
extern volatile bool g_consoleBuzz;
extern volatile bool g_consoleMotion;
extern volatile bool g_consoleXtal;
extern volatile bool g_consoleHeal;

namespace Clock {

// 2025-01-01. An ESP32 that has never been told the time reports 1970, and
// a mistyped command is usually either tiny or enormous, so one threshold
// screens out both the unset case and the fat-fingered one.
static const uint32_t kPlausible = 1735689600u;

static Preferences s_prefs;
static bool        s_begun    = false;
static bool        s_synced   = false;
static uint32_t    s_born     = 0;
static uint32_t    s_greeted  = 0;
static uint32_t    s_mileSaid = 0;
static bool        s_guess    = false;   // running from the note to self
static uint32_t    s_lastNote = 0;       // millis() of the last note written
static uint8_t     s_guessBoots = 0;     // cold boots from the note since the last real time ("gboots")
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
// A clock this far past the build is not set, it is stale: an ESP32-S3
// keeps its system time across resets while the battery keeps it powered,
// and the T-Watch arrived believing it was 2064 from whatever the factory
// firmware left in the RTC. Trusted, that would have blocked every real
// time offer (the mesh only corrects a clock that is NOT trusted). Six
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
bool guessed() { return isSet() && s_guess; }
uint8_t guessBoots() { return s_guessBoots; }

uint32_t nowEpoch() {
    const uint32_t t = rawNow();
    return (t > kPlausible && t < farFuture()) ? t : 0u;
}

// The first time this board knows the date, that date is kept: it is the
// day Squachy counts from.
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
    // ours to set, and the browser build has no settimeofday to link at all.
    simInit();
    s_simEpoch = epoch; s_simMs0 = millis();
#endif
}

static void (*s_onSet)(uint32_t) = nullptr;
void onSet(void (*fn)(uint32_t)) { s_onSet = fn; }

bool setEpoch(uint32_t epoch) {
    if (epoch <= kPlausible) return false;
    // A real answer, from wherever: the guess is over, and the note is
    // brought up to date at once rather than ten minutes from now.
    setGuess(false);
    if (s_guessBoots && s_begun) { s_guessBoots = 0; s_prefs.putUChar("gboots", 0); }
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

void stampAsSet(char* s, size_t n) {
    if (Settings::clock24Hour() || !trusted() || strlen(s) != 5 || s[2] != ':') return;
    const int h = atoi(s), m = atoi(s + 3);
    snprintf(s, n, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "AM" : "PM");
}

// ---- the calendar ------------------------------------------------------
uint8_t  hour()    { struct tm t; return localNow(t) ? (uint8_t)t.tm_hour : 0; }
uint8_t  minute()  { struct tm t; return localNow(t) ? (uint8_t)t.tm_min  : 0; }
uint8_t  weekday() { struct tm t; return localNow(t) ? (uint8_t)t.tm_wday : 0; }
bool     weekend() { const uint8_t d = weekday(); return trusted() && (d == 0 || d == 6); }
bool     night()   { const uint8_t h = hour(); return trusted() && (h >= 23 || h < 5); }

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

void formatTime(char* out, size_t n, bool twelveHour, bool* pm) {
    struct tm t;
    if (!localNow(t)) { snprintf(out, n, "--:--"); if (pm) *pm = false; return; }
    int h = t.tm_hour;
    if (pm) *pm = h >= 12;
    if (twelveHour) { h %= 12; if (h == 0) h = 12; }
    snprintf(out, n, twelveHour ? "%d:%02d" : "%02d:%02d", h, t.tm_min);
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
    // its zone as an index in NVS and sends it to the squad as one, so a
    // zone that moved would put every board already set to it an hour or
    // more out. ORDER below is where they show up.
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
    { "TAIWAN",      "TST-8" },
};
static const uint8_t ZONES_N = sizeof(ZONES) / sizeof(ZONES[0]);

// The order PREV/NEXT and the settings row walk them: west to east from the
// US, the way the list always started. Indexes into ZONES.
static const uint8_t ORDER[] = {
    0, 1, 2, 3, 4, 5, 6,                 // the US
    21, 22, 23, 7, 8, 9, 24,             // Mexico to Argentina
    10, 11, 25, 12, 26, 13, 28, 27,      // UTC, UK, Africa, Europe, Israel
    29, 14, 30, 31, 15, 32, 33,          // Turkey to SE Asia
    16, 39, 34, 19, 35, 17,              // UTC+8 zones through Japan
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

// ---- network time ----------------------------------------------------------
// One NTP request, by hand, rather than LWIP's SNTP client. That client
// waits a random zero to five seconds before its first request (its
// SNTP_STARTUP_DELAY), which is longer than the whole boot check; measured
// as "no answer in 2500 ms" on the soak board. A single UDP packet gets
// an answer in the time a DNS lookup takes.
void syncStart() {}
void syncStop()  {}

#if defined(ARDUINO_ARCH_ESP32)
static bool ntpOnce(const char* host, uint32_t ms) {
    IPAddress ip;
    if (!WiFi.hostByName(host, ip)) return false;
    WiFiUDP udp;
    if (!udp.begin(2390)) return false;
    uint8_t pkt[48] = {0};
    pkt[0] = 0x1B;                       // LI 0, version 3, mode 3 (client)
    udp.beginPacket(ip, 123);
    udp.write(pkt, sizeof pkt);
    udp.endPacket();
    const uint32_t t0 = millis();
    bool got = false;
    while (millis() - t0 < ms) {
        if (udp.parsePacket() >= 48) {
            udp.read(pkt, sizeof pkt);
            // Transmit timestamp, seconds since 1900.
            const uint32_t secs1900 = ((uint32_t)pkt[40] << 24) | ((uint32_t)pkt[41] << 16) |
                                      ((uint32_t)pkt[42] << 8)  |  (uint32_t)pkt[43];
            const uint32_t epoch = secs1900 - 2208988800UL;
            got = setEpoch(epoch);
            break;
        }
        delay(10);
    }
    udp.stop();
    return got;
}
#endif

bool syncWait(uint32_t ms) {
#if defined(ARDUINO_ARCH_ESP32)
    const uint32_t t0 = millis();
    static const char* const HOSTS[] = { "pool.ntp.org", "time.google.com" };
    for (const char* h : HOSTS) {
        const uint32_t used = millis() - t0;
        if (used >= ms) break;
        if (ntpOnce(h, (ms - used) / 2 < 400 ? ms - used : (ms - used) / 2)) { s_synced = true; break; }
    }
    if (isSet()) noteKnown();
    return isSet();
#else
    (void)ms;
    return isSet();
#endif
}

bool synced() { return s_synced; }

// ---- the board's own history ----------------------------------------------
uint32_t bornEpoch() { return s_born; }
uint32_t daysTogether() {
    const uint32_t now = nowEpoch();
    if (!s_born || !now || now < s_born) return 0;
    return (now - s_born) / 86400u;
}
uint32_t greetedDay()               { return s_greeted; }
void     setGreetedDay(uint32_t d)  { s_greeted = d; if (s_begun) s_prefs.putUInt("greet", d); }
uint32_t milestoneSaid()            { return s_mileSaid; }
void     setMilestoneSaid(uint32_t d){ s_mileSaid = d; if (s_begun) s_prefs.putUInt("mile", d); }

void begin() {
    if (s_begun) return;
    s_prefs.begin("clock", false);
    s_begun    = true;
    s_born     = s_prefs.getUInt("born", 0);
    s_greeted  = s_prefs.getUInt("greet", 0);
    s_mileSaid = s_prefs.getUInt("mile", 0);
    s_guessBoots = s_prefs.getUChar("gboots", 0);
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
        if (s_guessBoots < 255) s_prefs.putUChar("gboots", ++s_guessBoots);
        char buf[40];
        formatClock(buf, sizeof buf);
        Serial.printf("[clock] no clock; starting from the last note: %s (power-on %u on a guess)\n", buf, (unsigned)s_guessBoots);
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
#if SQW_WIGLE_UPLOAD
    static char line[160];   // WIGLEKEY <WiGLE's Encoded for use value, up to about 120>
#else
    static char line[128];   // WIFISAVE <name><TAB><password> on the Tab5; LORA CHAN MT <name> <32-byte base64 key>
#endif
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
        // WHO: which build this is, for the flasher's FIND MY BOARD. Answered
        // even while locked: the board's model is printed on its back anyway,
        // and nothing else is said.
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
        // Locked means locked here too -- otherwise the lock screen is a door
        // with a USB cable propped against it.
        if (Security::locked()) {
            Serial.println("[security] locked -- unlock it on the screen first.");
            continue;
        }
#if defined(TAB5) && defined(SENSE_CYD_APP)
        // WIFISAVE <name><TAB><password>: the Tab5 has no WIFI NETWORKS screen
        // yet, so tools/tab5_wifi.py sends this (asking for the password
        // without showing it). Never echoed; the buffer is wiped after.
        if (strcasecmp(line, "C6UPDATE") == 0) { Tab5Radio::g_c6UpdateConsole = true; continue; }   // bench
        if (strcasecmp(line, "WIFI FORGET") == 0) {   // the USE network out of the list
            const uint8_t before = OtaWifi::savedCount();
            OtaWifi::forget();
            Serial.printf("[wifi] %s; %u saved now\n", OtaWifi::savedCount() < before ? "forgotten" : "nothing to forget", (unsigned)OtaWifi::savedCount());
            continue;
        }
        if (strncasecmp(line, "WIFISAVE ", 9) == 0) {
            char* name = line + 9;
            char* tab = strchr(name, '\t');
            if (tab) *tab = 0;
            const bool ok = tab && OtaWifi::saveNetwork(name, tab + 1);
            memset(line, 0, sizeof line);
            Serial.println(ok ? "[wifi] network saved; HUMAN SENSING joins it next time it opens"
                              : "[wifi] WIFISAVE: not saved (WIFISAVE <name><TAB><password>)");
            continue;
        }
#endif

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
        if (strncasecmp(line, "CLOCK ", 6) == 0) {
            // CLOCK <font 0-3> <size 0-3> <backdrop 0-6>: the desk clock's
            // look, set from the bench, so its frame time can be measured for
            // each without a finger on the glass.
            int f = -1, z = -1, b = -1;
            int fzb[3]; if (ScanNum::ints(line + 6, fzb, 3) && ((f = fzb[0]), (z = fzb[1]), (b = fzb[2]), true) && f >= 0 && f < 4 && z >= 0 && z < 4 && b >= 0 && b < 7) {
                for (int g = 0; g < 4 && Settings::clockFont() != f; g++)     Settings::cycleClockFont();
                for (int g = 0; g < 4 && Settings::clockSize() != z; g++)     Settings::cycleClockSize();
                for (int g = 0; g < 7 && Settings::clockBackdrop() != b; g++) Settings::cycleClockBackdrop();
                Serial.printf("[clock] look: %s, %s, %s\n", Settings::clockFontName(),
                              Settings::clockSizeName(), Settings::clockBackdropName());
            } else {
                Serial.println("[clock] CLOCK <font 0-3> <size 0-3> <backdrop 0-6>");
            }
            continue;
        }
        if (strcasecmp(line, "WIFI") == 0) {
            OtaWifi::printSaved();
            continue;
        }
#if defined(SENSE_CYD_APP)
        // SENSE SHOT: the frame on the console as hex rows (a PNG on the PC).
        // SENSE OPEN / SENSE CLOSE / SENSE OPEN NOWIFI: open or leave HUMAN SENSING (bench).
        // SENSE <cmd>: a command to the sensing engine (cal, rates, ...).
        if (strcasecmp(line, "SENSE SHOT") == 0) { ::consoleFrameShot(); continue; }
        if (strcasecmp(line, "SENSE OPEN") == 0) { g_senseConsole = 1; continue; }
        if (strcasecmp(line, "SENSE OPEN NOWIFI") == 0) { g_senseConsole = 3; continue; }   // as if none were saved
        if (strcasecmp(line, "SENSE CLOSE") == 0) { g_senseConsole = 2; continue; }
        if (strcasecmp(line, "SENSE NEXT") == 0)  { g_senseConsole = 4; continue; }   // the next page (SCOPE...)
        if (strcasecmp(line, "SENSE BACK") == 0)  { g_senseConsole = 5; continue; }
        if (strcasecmp(line, "SENSE SLEEP") == 0) { g_senseConsole = 6; continue; }   // the SLEEP button
        if (strcasecmp(line, "SENSE WAKE") == 0)  { g_senseConsole = 7; continue; }
        if (strcasecmp(line, "WIFI ADD") == 0)    { g_senseConsole = 8; continue; }   // the add-a-network screen (its scan), for the bench
        if (strncasecmp(line, "SENSE ", 6) == 0) { ::senseCydCommand(line + 6); continue; }
#endif
#if SQW_SPECTRUM
        if (strcasecmp(line, "SPECTRUM") == 0) { ::consoleSpectrum(); continue; }   // restarts into it; B there comes back
#endif
        // Art packs onto the card, from the flasher page (include/art_packs.h).
        // PUT takes over the port until the file is in, so it runs here and
        // not on a flag for later: the file's bytes are next in line.
        // HUMAN SENSING lets go of the card on a board short of memory, and
        // these then found no packs and could not write ("is one in?": #237).
        // It is left first, and the card is back a few seconds later; the
        // flasher page asks again every two seconds until it hears "ls end".
        if ((strncasecmp(line, "PACK ", 5) == 0 || strncasecmp(line, "THEATER ", 8) == 0) && ::consoleCardAway && ::consoleCardAway()) {
            Serial.println("[sd] the card is back in a moment: leaving HUMAN SENSING. Ask again");
            continue;
        }
        if (strcasecmp(line, "PACK LS") == 0) { ArtPacks::list(); continue; }
        if (strcasecmp(line, "THEATER LS") == 0) { ArtPacks::listTheater(); continue; }
        if (strcasecmp(line, "THEATER END") == 0) { ArtPacks::endTheater(); continue; }
        if (strncasecmp(line, "THEATER RM ", 11) == 0) { ArtPacks::rmTheater(line + 11); continue; }   // a film off the card
        if (strncasecmp(line, "THEATER PLAY ", 13) == 0) { if (uiSignalConsoleFilm) uiSignalConsoleFilm(line + 13); continue; }   // a film by name, as NOW SHOWING
        if (strncasecmp(line, "THEATER PICK ", 13) == 0) { if (uiSignalConsolePick) uiSignalConsolePick(atoi(line + 13)); continue; }   // a game's choice (0..3; 9 PLAY AGAIN)
        if (strncasecmp(line, "THEATER PUT ", 12) == 0) {   // a film onto the card (include/art_packs.h)
            char name[48] = {0};
            unsigned long size = 0, crc = 0;
            const char* p = ScanNum::token(line + 12, name, sizeof name);
            if (p) p = ScanNum::u(p, size);
            if (p) p = ScanNum::u(p, crc, 16);
            if (p) ArtPacks::putTheater(name, (uint32_t)size, (uint32_t)crc, strcasestr(p, "FAST") != nullptr);
            else Serial.println("[theater] put failed: THEATER PUT <name> <size> <crc hex>");
            continue;
        }
        if (strncasecmp(line, "PACK PUT ", 9) == 0) {
            char name[12] = {0};
            unsigned long size = 0, crc = 0;
            const char* p = ScanNum::token(line + 9, name, sizeof name);
            if (p) p = ScanNum::u(p, size);
            if (p) p = ScanNum::u(p, crc, 16);
            if (p) ArtPacks::put(name, (uint32_t)size, (uint32_t)crc);
            else Serial.println("[pack] put failed: PACK PUT <NAME> <size> <crc hex>");
            continue;
        }
        if (strcasecmp(line, "INVERT") == 0) { g_consoleInvert = true; continue; }
        if (strcasecmp(line, "ADC") == 0)    { g_consoleAdc = true; continue; }
        if (strcasecmp(line, "XYZZY") == 0)  { g_consoleXyzzy = true; continue; }
#if defined(BOOT_SIGNAL)
        if (strcasecmp(line, "INTRO") == 0)       { g_consoleIntro = 1; continue; }   // replay the boot intro, full
        if (strcasecmp(line, "INTRO SHORT") == 0) { g_consoleIntro = 2; continue; }   // ... or the 3 s cut
#endif
        if (strcasecmp(line, "SIGNAL") == 0 || strcasecmp(line, "NEWSROOM") == 0) { g_consoleSignal = true; continue; }   // the NEWSROOM, as MODE would
#if SQW_DEVTOOLS
        if (strcasecmp(line, "SHOT") == 0)      { g_devShot = true; continue; }
        if (strcasecmp(line, "SHOT EXT") == 0)  { g_devShotExt = true; continue; }
        if (strcasecmp(line, "POKE") == 0)      { g_devImu = 1; continue; }
        if (strncasecmp(line, "TYPE ", 5) == 0) {
            g_devTypeN = 0;
            strncpy(g_devType, line + 5, sizeof g_devType - 1);
            g_devType[sizeof g_devType - 1] = 0;
            g_devTypeAt = 0; g_devTypeN = (uint8_t)strlen(g_devType);
            continue;
        }
        if (strcasecmp(line, "TOSS") == 0)      { g_devImu = 2; continue; }
        if (strncasecmp(line, "SKIN ", 5) == 0) { Settings::setAlertSkin((uint8_t)atoi(line + 5));
                                                  Serial.printf("[dev] skin %u\n", Settings::alertSkin()); continue; }
        if (strcasecmp(line, "QUIET") == 0)     { g_devQuiet = !g_devQuiet;
                                                  Serial.printf("[dev] alerts %s\n", g_devQuiet ? "QUIET" : "on"); continue; }
        if (strcasecmp(line, "IMU") == 0)       { static bool on = false; on = !on; Shake::setTrace(on);
                                                  Serial.printf("[imu] trace %s\n", on ? "on" : "off"); continue; }
        if (strcasecmp(line, "KEY NEXT") == 0)  { g_devKey = 1; continue; }
        if (strcasecmp(line, "KEY PREV") == 0)  { g_devKey = 2; continue; }
        if (strcasecmp(line, "KEY HOME") == 0)  { g_devKey = 3; continue; }
        if (strcasecmp(line, "KEY BACK") == 0)  { g_devKey = 5; continue; }
        if (strcasecmp(line, "KEY SELECT") == 0) { g_devKey = 6; continue; }
        if (strcasecmp(line, "HOTS") == 0)      { g_devKey = 7; continue; }
        if (strcasecmp(line, "GPSPROBE") == 0)  { g_devKey = 8; continue; }
        if (strcasecmp(line, "EXTID") == 0)     { g_devKey = 9; continue; }
        if (strcasecmp(line, "SDTRY") == 0)     { g_devKey = 10; continue; }
        if (strcasecmp(line, "SD LS") == 0)     { g_devKey = 11; continue; }
        if (strncasecmp(line, "SD CAT ", 7) == 0) {
            snprintf(g_devSdPath, sizeof g_devSdPath, "%s%s", line[7] == '/' ? "" : "/", line + 7);
            g_devKey = 12; continue;
        }
        if (strncasecmp(line, "KEY PRESS", 9) == 0) {
            g_devKeyMs = (uint16_t)atoi(line + 9);
            g_devKey = 4;
            continue;
        }
#endif
        if (strcasecmp(line, "LEGEND") == 0) { g_consoleLegend = true; continue; }
#if defined(MEOWKIT)
        // MEOW: the MeowKit's expander and power chip, read back (bring-up).
        if (strcasecmp(line, "MEOW") == 0) { MeowKit::report(); continue; }
#endif
#if SQW_TRACKBALL
        if (strcasecmp(line, "TBALL") == 0) {
            g_ballTrace = !g_ballTrace;
            Serial.printf("[ball] trace %s, %u edges a step\n", g_ballTrace ? "on" : "off", (unsigned)g_ballEdgesPerStep);
            tdeckBallStatus();
            continue;
        }
        if (strncasecmp(line, "TBALL ", 6) == 0) {
            const int n = atoi(line + 6);
            if (n >= 1 && n <= 50) g_ballEdgesPerStep = (uint8_t)n;
            Serial.printf("[ball] %u edges a step\n", (unsigned)g_ballEdgesPerStep);
            tdeckBallStatus();
            continue;
        }
#endif
#if defined(CARDPUTER_ADV)
        if (strcasecmp(line, "EXT ON") == 0)  { g_consoleExt = 1; continue; }
        if (strcasecmp(line, "EXT OFF") == 0) { g_consoleExt = 0; continue; }
        if (strcasecmp(line, "EXT ROT") == 0) { g_consoleExt = 2; continue; }
#endif
        if (strcasecmp(line, "CLIPPY") == 0) { g_consoleClippy = true; continue; }
        // The yeti pet's dances, on demand: now if he is there, else he comes on.
        if (strcasecmp(line, "YETI DISCO") == 0) { Pet::yetiDance(0); Serial.println("[yeti] disco"); continue; }
        if (strcasecmp(line, "YETI FLOSS") == 0) { Pet::yetiDance(1); Serial.println("[yeti] floss"); continue; }
        if (strcasecmp(line, "TOASTER") == 0) { g_consoleToaster = true; continue; }
        // MOTHMAN LOCK: find him again, from the red eyes in the treeline.
        if (strcasecmp(line, "MOTHMAN LOCK") == 0) {
            Serial.println(Squachy::relockMothman()
                ? "[mothman] locked: tap the red eyes in Fireflies"
                : "[mothman] could not save discovery reset");
            continue;
        }
        // MEATY unlocks him; MEATY IGLOO / DOG / SHAKE / SPLIT / DANCE, his shapes on demand.
        if (strcasecmp(line, "MEATY") == 0) { g_consoleMeaty = true; continue; }
        if (strcasecmp(line, "ALLEY") == 0) { g_consoleAlley = true; continue; }
        if (strncasecmp(line, "MEATY ", 8) == 0) {
            const char* w = line + 8;
            // MEATY LOCK: take him back, so the igloo can be knocked on again.
            // A board with the master unlock gets him back at the next boot.
            if (strcasecmp(w, "LOCK") == 0) { Squachy::relockMeaty(); Serial.println("[meaty] locked: knock on the SNOWFALL igloo"); continue; }
            const int8_t k = strcasecmp(w, "IGLOO") == 0 ? 0 : strcasecmp(w, "DOG") == 0 ? 1 : strcasecmp(w, "SHAKE") == 0 ? 2 : strcasecmp(w, "SPLIT") == 0 ? 3 : strcasecmp(w, "DANCE") == 0 ? 4 :
                             strcasecmp(w, "WAVE") == 0 ? 5 : strcasecmp(w, "SHRUG") == 0 ? 6 : strcasecmp(w, "HIPS") == 0 ? 7 :
                             strcasecmp(w, "SCRATCH") == 0 ? 8 : strcasecmp(w, "POINT") == 0 ? 9 : -1;
            if (k >= 0) { Pet::meatyAct(k); Serial.printf("[meaty] %s (if he is the pet on screen)\n", w); }
            else Serial.println("[meaty] MEATY IGLOO, DOG, SHAKE, SPLIT, DANCE...");
            continue;
        }
        if (strcasecmp(line, "BALL") == 0)    { g_consoleBall = true; continue; }
        if (strcasecmp(line, "RING") == 0)    { g_consoleRing = true; continue; }
#if SQW_RING
        if (strncasecmp(line, "RING NAME ", 10) == 0) {
            TagRing::armFind(line + 10);
            Serial.printf("[ring] waiting for a device named *%s* that takes connections\n", line + 10);
            continue;
        }
#endif
        if (strcasecmp(line, "PET") == 0)     { g_consolePet = true; continue; }
        if (strcasecmp(line, "JAIL") == 0)    { g_consoleJail = true; continue; }
        if (strcasecmp(line, "FREE") == 0)    { g_consoleFree = true; continue; }
        if (strncasecmp(line, "HEADSUP ", 8) == 0) { g_consoleHeadsUp = (uint8_t)atoi(line + 8); continue; }
        if (strcasecmp(line, "AURA") == 0)   { g_consoleAura = true; continue; }
#if SQW_STAR
        if (strcasecmp(line, "SQUACHY 3D") == 0) { g_consoleStar = true; continue; }   // drawn or 3D, like the row in Settings
#endif
        if (strncasecmp(line, "OUTFIT ", 7) == 0) { g_consoleOutfit = (int8_t)atoi(line + 7); g_consoleOutfitSet = true; continue; }
        if (strcasecmp(line, "PINS") == 0)   { g_consolePins = true; continue; }
        if (strcasecmp(line, "I2C") == 0)    { g_consoleI2c = true; continue; }
        if (strcasecmp(line, "WATCHTEST") == 0) { g_consoleWatchTest = true; continue; }
        if (strcasecmp(line, "ROT") == 0)    { g_consoleRotate = true; continue; }
        if (strcasecmp(line, "BATT") == 0)    { g_consoleBatt = true; continue; }
        if (strcasecmp(line, "BATTLOG") == 0) { g_consoleBattLog = true; continue; }
        // SOUND 0..10 plays that sound on the Freenove S3 speaker (sound.h's
        // order: new device, watch hit, low battery, message, visitor, throw,
        // land, C1iPPY, toast pop, plug in, unplug); SOUND AMP HIGH / LOW
        // flips the amplifier enable's polarity for the bench.
        if (strncasecmp(line, "LIGHT ", 6) == 0) {   // the status light: LIGHT BLACKLIGHT, LIGHT RED ...
            Serial.println(Settings::lightShow(line + 6) ? "[light] on, solid, full brightness" : "[light] no such color");
            continue;
        }
        if (strcasecmp(line, "SOUND AMP HIGH") == 0) { g_consoleSound = 20; continue; }
        if (strcasecmp(line, "SOUND AMP LOW") == 0)  { g_consoleSound = 21; continue; }
        if (strncasecmp(line, "SOUND ", 6) == 0) { g_consoleSound = (int8_t)atoi(line + 6); continue; }
        if (strcasecmp(line, "SCREEN") == 0) { g_consoleScreen = true; continue; }
        // LORASET: open LORA SETTINGS (over the LORA page); LORASET DET: step
        // SQUACHWATCH DETECTIONS; LORASET PRESET: the next Meshtastic preset;
        // LORASET LOOK: the next LOOK, on the LORA page (its [frame] times);
        // LORASET HOME: back to the main screen. The
        // T-Deck's bench, where a finger is not always to hand. Before LORA's
        // own commands below, which take every line that starts LORA.
        if (strcasecmp(line, "LORASET") == 0)      { g_consoleLoraSet = 0; continue; }
        if (strcasecmp(line, "LORASET DET") == 0)  { g_consoleLoraSet = 1; continue; }
        if (strcasecmp(line, "LORASET HOME") == 0) { g_consoleLoraSet = 2; continue; }
        if (strcasecmp(line, "LORASET PRESET") == 0) { g_consoleLoraSet = 3; continue; }   // the next Meshtastic preset
        if (strcasecmp(line, "LORASET LOOK") == 0) { g_consoleLoraSet = 4; continue; }     // the next LOOK, on the LORA page
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(WIO_TRACKER_L2_PRO)
        if (strcasecmp(line, "POWER OFF") == 0) { g_consolePowerOff = true; continue; }
        if (strcasecmp(line, "NAPTEST") == 0)   { g_consoleNapTest = true; g_consolePowerOff = true; continue; }
        if (strcasecmp(line, "POWERLOG") == 0)  { g_consolePowerLog = true; continue; }
#endif
        if (strcasecmp(line, "RADIO TEST") == 0) { g_consoleRadioTest = !g_consoleRadioTest; Serial.printf("[radio] bench test %s\n", g_consoleRadioTest ? "ON: cycling on the cable, screen or not" : "OFF"); continue; }
        if (strcasecmp(line, "PMU") == 0)    { g_consolePmu = true; continue; }
        if (strcasecmp(line, "GPS") == 0)    { g_consoleGps = 1; continue; }
        if (strcasecmp(line, "GPS OFF") == 0) { g_consoleGps = 2; continue; }
        if (strcasecmp(line, "GPS STATUS") == 0) { g_consoleGps = 3; continue; }
        if (strcasecmp(line, "GPS RAW") == 0)    { g_consoleGps = 10; continue; }
        if (strncasecmp(line, "GPS FAKE ", 9) == 0) {
            // Decimal degrees, e.g. GPS FAKE 40.7128 -74.0060.
            const double la = atof(line + 9);
            const char* sp = strchr(line + 9, ' ');
            const double lo = sp ? atof(sp + 1) : 0;
            g_consoleFakeLat7 = (int32_t)(la * 10000000.0);
            g_consoleFakeLon7 = (int32_t)(lo * 10000000.0);
            g_consoleGps = 4;
            continue;
        }
        if (strcasecmp(line, "WARDRIVE ON") == 0)  { g_consoleGps = 5; continue; }
        if (strcasecmp(line, "WARDRIVE OFF") == 0) { g_consoleGps = 6; continue; }
        if (strcasecmp(line, "WIGLE") == 0)        { g_consoleGps = 7; continue; }
        if (strcasecmp(line, "WIGLE ALL") == 0)    { g_consoleGps = 8; continue; }
        if (strcasecmp(line, "WIGLE CLEAR") == 0)  { g_consoleGps = 9; continue; }
        // ENCOUNTER <0-8>, for the bench: that random encounter, now (the
        // order of Encounters::Kind: DRIFTER GOBLIN ICONS ZOOMIES KAIJU LOST
        // TWIN ABDUCT ELDER). ENCOUNTER <n> SHINY makes it a shiny.
        if (strncasecmp(line, "ENCOUNTER ", 10) == 0) {
            const int k = atoi(line + 10);
            // ENCOUNTER MISS [1-5]: the die drops and comes to nothing (a 1
            // bounces off his head). ENCOUNTER FREE puts a free roll's die on
            // the floor, ENCOUNTER ROLL throws it.
            if (strncasecmp(line + 10, "MISS", 4) == 0) Encounters::forceMiss((uint8_t)atoi(line + 14));
            else if (strncasecmp(line + 10, "FREE", 4) == 0) { Encounters::setFree(true); Serial.println("[encounter] a free roll is waiting"); }
            else if (strncasecmp(line + 10, "ROLL", 4) == 0) Serial.println(uiClearFreeRoll() ? "[encounter] rolling the free one" : "[encounter] no free roll waiting");
            else if (strncasecmp(line + 10, "PLAY", 4) == 0) uiClearDiePlayNow();   // the waiting die goes over to be booted
            else if (k >= 0 && k < (int)Encounters::Kind::COUNT) {
                Encounters::force((Encounters::Kind)k, strcasestr(line, "SHINY") != nullptr);
            } else Serial.println("[encounter] ENCOUNTER 0-9");
            continue;
        }
        // WIGLEKEY <WiGLE's "Encoded for use" value>, from the flasher page:
        // the key for UPLOAD NOW. WIGLEKEY CLEAR forgets it. Never echoed.
        if (strcasecmp(line, "WIGLE PING") == 0) {
#if SQW_WIGLE_UPLOAD
            if (!WigleUp::ping()) Serial.printf("[wigle] PING not started: %s\n", WigleUp::failText());
#else
            Serial.println("[wigle] no upload on this board");
#endif
            continue;
        }
        if (strncasecmp(line, "WIGLEKEY", 8) == 0) {
#if SQW_WIGLE_UPLOAD
            const char* v = line + 8;
            while (*v == ' ') v++;
            if (strcasecmp(v, "CLEAR") == 0) { WigleUp::clearKey(); Serial.println("[wigle] key cleared"); }
            else if (!*v) Serial.printf("[wigle] key %s\n", WigleUp::hasKey() ? "set" : "not set");
            else if (WigleUp::setKey(v)) Serial.printf("[wigle] key saved for %s\n", WigleUp::keyName());
            else Serial.println("[wigle] key refused: not WiGLE's Encoded for use value");
#else
            Serial.println("[wigle] not here: use the flasher page");
#endif
            continue;
        }
        if (strcasecmp(line, "RTC") == 0)    { g_consoleRtc = true; continue; }
        if (strcasecmp(line, "BUZZ") == 0)   { g_consoleBuzz = true; continue; }
        if (strcasecmp(line, "MOTION") == 0) { g_consoleMotion = true; continue; }
        if (strcasecmp(line, "XTAL") == 0)   { g_consoleXtal = true; continue; }
        if (strcasecmp(line, "RADIO DUTY") == 0) {
            Settings::cycleRadioDuty();
            Serial.printf("[radio] duty -> %s\n", Settings::radioDutyName(Settings::radioDutyRaw()));
            continue;
        }
        if (Lora::console(line)) continue;
        if (strcasecmp(line, "RUNTIME") == 0) { g_consoleRuntime = true; continue; }
#if defined(ARDUINO_ARCH_ESP32) && !defined(TWATCH_S3)
        if (strcasecmp(line, "CHARGE") == 0) { g_consoleCharge = true; continue; }
#endif
#if defined(ARDUINO_ARCH_ESP32)   // the radios themselves: nothing to ask in the emulator
        if (strcasecmp(line, "RADIO HEAL") == 0) { g_consoleHeal = true; continue; }
#if !defined(SQW_NO_RADIO)
        if (strcasecmp(line, "RADIO FULLCAL") == 0) {
            // Throw away the radio's saved tuning and restart: the next boot
            // has nothing to load, so it calibrates from scratch.
            Serial.printf("[radio] erasing saved RF calibration: err %d; restarting\n", (int)esp_phy_erase_cal_data_in_nvs());
            delay(300);
            ESP.restart();
        }
#endif
        if (strncasecmp(line, "RADIO", 5) == 0) { radioReport(strcasestr(line, "SCAN") != nullptr); continue; }
#if SQW_WIFI_5G
        // BAND: which WiFi bands the sniffer sweeps. BAND 2 is 2.4 GHz only,
        // as on every other board; BAND BOTH adds the 5 GHz slice. Saved.
        if (strncasecmp(line, "BAND", 4) == 0) {
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (strcasecmp(arg, "2") == 0 || strcasecmp(arg, "2.4") == 0) { Settings::setWifi5(false); setWifi5Enabled(false); }
            else if (strcasecmp(arg, "BOTH") == 0 || strcasecmp(arg, "5") == 0) { Settings::setWifi5(true); setWifi5Enabled(true); }
            else if (*arg) { Serial.println("[radio] BAND 2 (2.4 GHz only) or BAND BOTH"); continue; }
            Serial.printf("[radio] band: %s\n", Settings::wifi5() ? "2.4 + 5 GHz" : "2.4 GHz only");
            continue;
        }
#endif
#endif
        if (strncasecmp(line, "ZONE ", 5) == 0) {
            // ZONE US EASTERN, or ZONE 4: the flasher sends the name it
            // worked out from the browser's own zone.
            const char* arg = line + 5;
            while (*arg == ' ') arg++;
            int found = -1;
            if (*arg >= '0' && *arg <= '9') {
                const long i = strtol(arg, nullptr, 10);
                if (i >= 0 && i < (long)zoneCount()) found = (int)i;
            } else {
                for (uint8_t i = 0; i < zoneCount(); i++)
                    if (strcasecmp(arg, zoneName(i)) == 0 ||
                        (strcasecmp(arg, "Asia/Taipei") == 0 && strcmp(zoneName(i), "TAIWAN") == 0)) {
                        found = i;
                        break;
                    }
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
#if defined(SQW_DEVTOOLS)
        } else if (strcasecmp(line, "UNCHOOSE ZONE") == 0) {
            Settings::unmarkTimeZoneChosen();
            Serial.println("[zone] not chosen: the card will ask again");
        } else if (strcasecmp(line, "FORGET CLOCK") == 0) {
            // As after a power-off: the time stays, marked a guess, until a
            // real source sets it again.
            setGuess(true);
            g_devGpsLogRearm = true;
            Serial.println("[clock] marked a guess until a real source sets it");
#endif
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
        } else if (strncasecmp(line, "XMAS", 4) == 0) {
            // XMAS 0: the December look by the date (Dec 1-26); 1: always
            // on; 2: always off. Until the next boot. See december.h.
            December::setForce((uint8_t)atoi(line + 4));
            Serial.printf("[xmas] %u (0 by date, 1 on, 2 off)\n", December::force());
        } else if (strncasecmp(line, "BG ", 3) == 0) {
            // BG N: show background N until the next boot, without saving it.
            // For timing them one after another off the [frame] line.
            const long n = strtol(line + 3, nullptr, 10);
            if (n >= 0 && Settings::previewBackground((Settings::Background)n))
                Serial.printf("[bg] %ld %s\n", n, Settings::backgroundName((Settings::Background)n));
            else
                Serial.printf("[bg] no background %ld\n", n);
        } else if (strncasecmp(line, "BAND", 4) == 0) {
            // BAND ON/OFF: the 3.5in's per-pass row gate. Nothing anywhere
            // else -- the other boards draw one pass over a whole frame, and
            // the gate is not compiled into them at all.
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (strncasecmp(arg, "ON", 2) == 0)       DrawBand::setEnabled(true);
            else if (strncasecmp(arg, "OFF", 3) == 0) DrawBand::setEnabled(false);
            Serial.printf("[band] row gate %s\n", DrawBand::enabled() ? "on" : "off (whole screen, both passes)");
        } else if (strncasecmp(line, "TEMPO", 5) == 0) {
            // TEMPO P: every one of Squachy's durations at P percent, kept.
            const char* arg = line + 5;
            while (*arg == ' ') arg++;
            if (*arg >= '0' && *arg <= '9') {
                Settings::setMascotTempoPct((uint8_t)strtoul(arg, nullptr, 10));
                Squachy::setTempo(Settings::mascotTempoPct());
            }
            Serial.printf("[tempo] Squachy at %u%% -- a 2 s mood lasts %lu ms\n",
                          (unsigned)Settings::mascotTempoPct(), (unsigned long)(2000UL * Settings::mascotTempoPct() / 100));
        } else if (strncasecmp(line, "PACE", 4) == 0) {
            // PACE N: the mascot steps every N ms from now on (this boot).
            // PACE alone reports. For choosing the number by eye.
            const char* arg = line + 4;
            while (*arg == ' ') arg++;
            if (*arg >= '0' && *arg <= '9') uiMascotStepSet((uint32_t)strtoul(arg, nullptr, 10));
            Serial.printf("[pace] mascot steps every %lu ms (%lu a second)\n",
                          (unsigned long)uiMascotStepMs(), (unsigned long)(1000 / uiMascotStepMs()));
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
                                           "sys_evt", "otawifi", "ping", "IDLE" };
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
        } else if (strncasecmp(line, "VERTEST ", 8) == 0) {
            Serial.printf("[ota] %s\n", OtaCore::testVersionDecision(line + 8));
        } else if (strncasecmp(line, "SIGTEST", 7) == 0) {
            Serial.printf("[ota] %s\n", OtaCore::testSignature());
        } else if (strncasecmp(line, "UPDATE NOW", 10) == 0) {
            // A whole WiFi update, start to finish, with nobody at the board.
            // main.cpp picks this up on its next pass; see g_benchUpdateNow.
            g_benchUpdateNow = true;
            Serial.println("[bench] asking for a WiFi update");
        } else if (strncasecmp(line, "UPDATE STOP", 11) == 0) {
            g_benchUpdateStop = true;
            Serial.println("[bench] cancelling the update");
        } else if (strncasecmp(line, "REMOTE UPDATE", 13) == 0) {
            // SECURITY > REMOTE UPDATE, for a squad update sent to a board nobody is at.
            const char* a = line + 13;
            while (*a == ' ') a++;
            const bool want = strcasecmp(a, "OFF") != 0;
            if (Settings::remoteUpdate() != want) Settings::toggleRemoteUpdate();
            Serial.printf("[bench] remote update %s\n", Settings::remoteUpdate() ? "on" : "off");
#if SQUACH_MESH
        } else if (strncasecmp(line, "SQUAD JOIN ", 11) == 0) {
            // Everything the SQUACHMESH pages would switch on, and a phrase,
            // for a bench board nobody is standing at. The phrase is not echoed.
            Settings::setMeshConsent(true);
            if (!Settings::meshDetect())   Settings::cycleMeshDetect();
            if (!Settings::meshTransmit()) Settings::cycleMeshTransmit();
            if (!Settings::messagesOn())   Settings::toggleMessages();
            if (!Settings::meshHeadsUp())  Settings::toggleMeshHeadsUp();
            char ph[64]; size_t n = 0;
            for (const char* a = line + 11; *a && n < sizeof ph - 1; a++) ph[n++] = (char)toupper((unsigned char)*a);
            while (n && ph[n - 1] == ' ') n--;
            ph[n] = 0;
            const bool ok = MeshTalk::setPhrase(ph);
            Serial.printf("[squad] bench join: phrase %s, detect %d transmit %d messages %d heads-up %d\n",
                          ok ? "set" : "REFUSED", Settings::meshDetect(), Settings::meshTransmit(),
                          Settings::messagesOn(), Settings::meshHeadsUp());
        } else if (strncasecmp(line, "SAY ", 4) == 0) {
            const int r = (int)MeshTalk::send((uint8_t)atoi(line + 4), millis());
            Serial.printf("[squad] bench say %d -> %d (0 = sent)\n", atoi(line + 4), r);
        } else if (strncasecmp(line, "TEXT ", 5) == 0) {
            char t[52]; size_t n = 0;
            for (const char* a = line + 5; *a && n < sizeof t - 1; a++) t[n++] = (char)toupper((unsigned char)*a);
            t[n] = 0;
            Serial.printf("[squad] bench text -> %d (0 = sent)\n", (int)MeshTalk::sendText(t, millis()));
        } else if (strncasecmp(line, "EMOTE ", 6) == 0) {
            Serial.printf("[squad] bench emote -> %d (0 = sent)\n", (int)MeshTalk::sendEmote((uint8_t)atoi(line + 6), 0, millis()));
#endif
        } else if (strncasecmp(line, "CRASH ME", 8) == 0) {
            // Bench builds only (-DBENCH_TOOLS=1): a deliberate panic, to
            // prove the crash history catches one.
            Serial.println("[bench] crashing on purpose");
            serialFlush();
            volatile int* p = nullptr;
            *p = 1;
#endif
#if CROWD_BENCH
        } else if (strncasecmp(line, "CROWD", 5) == 0) {
            CrowdBench::command(line + 5);
#endif
        } else {
            Serial.printf("[clock] unknown command. TIME <epoch seconds> sets the clock, "
                          "ZONE <name> the zone.\n");
        }
    }
}

}  // namespace Clock
