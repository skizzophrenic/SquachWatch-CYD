// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// Faster memory, and the board's own test for it. See fastmem.h.
#include "fastmem.h"

#if defined(ARDUINO)
#include <sdkconfig.h>   // the CONFIG_ names below: without it this file is quietly empty
#endif
#if defined(ARDUINO) && defined(CONFIG_IDF_TARGET_ESP32)

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <esp_ota_ops.h>
#include <esp_spi_flash.h>
#include <esp_image_format.h>
#include <bootloader_flash_config.h>
#include <esp32/rom/cache.h>
#include <soc/dport_access.h>
#include <soc/dport_reg.h>
#include <soc/spi_reg.h>

extern "C" {
void spi_flash_disable_cache(uint32_t cpu, uint32_t* saved);   // spi_flash, in IRAM
extern int _rodata_start, _rodata_end, _text_start, _text_end;
}

namespace FastMem {
namespace {

constexpr uint32_t PIECE   = 16 * 1024;    // one read-and-compare: about 3 ms
constexpr uint32_t SMALL   = 4 * 1024;     // the ones on a start and every minute
constexpr uint8_t  SPOTS   = 8;
constexpr uint32_t PROVE_MS = 90000;       // this long at 80 and it has passed
constexpr uint32_t CLEAN_MS = 600000;      // this long and old crashes are forgotten
constexpr uint32_t WAIT_MS  = 20000;       // let the start-up finish first

RTC_NOINIT_ATTR uint32_t s_wasFast;        // MAGIC while at 80: survives a crash
constexpr uint32_t MAGIC = 0x80F1A580;

uint8_t  s_state = NEW;
bool     s_can = false, s_on = false, s_off = false;
uint32_t s_at = 0;                         // how far the full read has got
uint8_t  s_pass = 0;
uint32_t s_fastSince = 0, s_nextSpot = 0;
uint8_t  s_spot = 0;
uint32_t s_sum[SPOTS];
uint32_t s_pieces = 0, s_diff = 0, s_worstUs = 0;
#ifdef FASTMEM_BENCH
// FASTMEM BREAK n, on a bench build: 1 a chip that reads wrong at 80; 2 one
// that passes the reading and then does; 3 one that starts to right now; 4 one
// piece that reads differently later on.
volatile uint8_t s_break = 0;
#endif

// ---- in RAM: nothing below may touch the program chip by itself --------------

uint32_t IRAM_ATTR sum(const volatile uint32_t* p, uint32_t words) {
    uint32_t h = 0x811C9DC5u;
    while (words--) h = ((h << 5) | (h >> 27)) ^ *p++;
    return h;
}

// The same three calls start-up makes (cpu_start.c), with the other speed.
void IRAM_ATTR speed(bool fast) {
    esp_image_header_t h;
    h.spi_speed = fast ? ESP_IMAGE_SPI_SPEED_80M : ESP_IMAGE_SPI_SPEED_40M;
    bootloader_flash_clock_config(&h);
    bootloader_flash_gpio_config(&h);
    bootloader_flash_dummy_config(&h);
#ifdef FASTMEM_BENCH
    if (fast && s_break == 1) SET_PERI_REG_BITS(SPI_USER1_REG(0), SPI_USR_DUMMY_CYCLELEN_V, 0, SPI_USR_DUMMY_CYCLELEN_S);
#endif
}

void IRAM_ATTR cacheOn(uint32_t cpu) {
    Cache_Flush(cpu);
    if (cpu == 0) DPORT_SET_PERI_REG_BITS(DPORT_PRO_CACHE_CTRL_REG, 1, 1, DPORT_PRO_CACHE_ENABLE_S);
    else          DPORT_SET_PERI_REG_BITS(DPORT_APP_CACHE_CTRL_REG, 1, 1, DPORT_APP_CACHE_ENABLE_S);
}

// Both caches are off and the other core is parked (the guard's work). Read
// one stretch at 40 and, if asked, at 80; leave at `stay`.
void IRAM_ATTR both(const volatile uint32_t* p, uint32_t words, uint32_t* slow, uint32_t* quick, bool stay) {
    const uint32_t cpu = xPortGetCoreID();
    uint32_t mask;
    if (slow) {
        speed(false);
        cacheOn(cpu);
        *slow = sum(p, words);
        spi_flash_disable_cache(cpu, &mask);
    }
    if (quick) {
        speed(true);
        cacheOn(cpu);
        *quick = sum(p, words);
        spi_flash_disable_cache(cpu, &mask);
    }
    speed(stay);
    Cache_Flush(0);
    Cache_Flush(1);
}

void IRAM_ATTR guarded(const volatile uint32_t* p, uint32_t words, uint32_t* slow, uint32_t* quick, bool stay) {
    const spi_flash_guard_funcs_t* g = spi_flash_guard_get();
    g->start();
    both(p, words, slow, quick, stay);
    g->end();
}

// ---- in the program chip again -----------------------------------------------

// The program as this board has it mapped: its art and words, then its code.
uint32_t artLen()  { return ((uint32_t)&_rodata_end - (uint32_t)&_rodata_start) & ~3u; }
uint32_t codeLen() { return ((uint32_t)&_text_end - (uint32_t)&_text_start) & ~3u; }
uint32_t total()   { return artLen() + codeLen(); }

const volatile uint32_t* where(uint32_t at, uint32_t want, uint32_t* got) {
    const uint32_t a = artLen();
    const uint32_t base = at < a ? (uint32_t)&_rodata_start + at : (uint32_t)&_text_start + (at - a);
    const uint32_t left = at < a ? a - at : total() - at;
    *got = want < left ? want : left;
    return (const volatile uint32_t*)base;
}

// True when the two speeds read the same.
bool same(uint32_t at, uint32_t want, uint32_t* got) {
    uint32_t slow = 0, quick = 1;
    const volatile uint32_t* p = where(at, want, got);
    const uint32_t t0 = micros();
    guarded(p, *got / 4, &slow, &quick, s_on);
    const uint32_t us = micros() - t0;
    if (us > s_worstUs) s_worstUs = us;
    s_pieces++;
    if (slow != quick) s_diff++;
    return slow == quick;
}

uint32_t spotAt(uint8_t i) { return (uint32_t)((uint64_t)(total() - SMALL) * i / (SPOTS - 1)) & ~3u; }

void save(uint8_t s) {
    if (s == s_state) return;
    s_state = s;
    Preferences p;
    if (p.begin("settings", false)) { p.putUChar("fmem", s); p.end(); }
}

void go(bool fast) {
    if (fast == s_on) return;
    s_wasFast = fast ? MAGIC : 0;
    guarded(nullptr, 0, nullptr, nullptr, fast);
    s_on = fast;
    s_fastSince = millis();
    s_nextSpot = s_fastSince + 60000;
}

void fail(const char* why) {
    go(false);
    save(BAD_READ);
    Serial.printf("[fastmem] %s: this board stays at the normal speed\n", why);
}

// A few pieces from end to end. Their sums at 40 are kept for later.
bool spots() {
    for (uint8_t i = 0; i < SPOTS; i++) {
        uint32_t n, quick = 1;
        const volatile uint32_t* p = where(spotAt(i), SMALL, &n);
        guarded(p, n / 4, &s_sum[i], &quick, s_on);
        if (quick != s_sum[i]) { s_diff++; return false; }
    }
    return true;
}

// Only a version that started on probation can still be on it, so the chip is
// asked once at the start and then once a second until it is confirmed.
bool onProbation() {
    static bool s_yes = true;
    static uint32_t s_asked = 0;
    if (s_yes && (!s_asked || millis() - s_asked > 1000)) {
        s_asked = millis() | 1;
        esp_ota_img_states_t st;
        s_yes = esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
    }
    return s_yes;
}

}  // namespace

bool on() { return s_on; }

void begin() {
    // Built for 80 already (a hand-made copy): nothing for us to do.
    s_can = !(REG_READ(SPI_CLOCK_REG(0)) & SPI_CLK_EQU_SYSCLK);
    const bool wasFast = s_wasFast == MAGIC;
    s_wasFast = 0;
    if (!s_can) return;
    Preferences p;
    uint8_t saved = NEW;
    if (p.begin("settings", true)) { saved = p.getUChar("fmem", NEW); s_off = p.getBool("fmemoff", false); p.end(); }
    const esp_reset_reason_t r = esp_reset_reason();
    const bool crashed = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
    s_state = saved;
    save(atStart(saved, crashed, wasFast));
    if (s_state != saved && failed(s_state)) Serial.println("[fastmem] crashed at the faster speed: this board stays at the normal one");
    if (s_off || !proven(s_state) || onProbation()) return;
    const uint32_t t0 = micros();
    if (!spots()) { fail("a piece read differently"); return; }
    go(true);
    Serial.printf("[fastmem] on: %u pieces read the same at both speeds, %lu us\n", SPOTS, (unsigned long)(micros() - t0));
}

void tick(uint32_t now) {
    if (!s_can || s_off || failed(s_state)) return;
    if (!s_on) {
        if (now < WAIT_MS || onProbation()) return;
        uint32_t got;
        if (!same(s_at, PIECE, &got)) { fail("a piece read differently"); return; }
        s_at += got;
        if (s_at < total()) return;
        s_at = 0;
        if (++s_pass < 2) return;          // the whole program, twice
        s_pass = 0;
        if (!spots()) { fail("a piece read differently"); return; }
        Serial.printf("[fastmem] %lu KB read the same at both speeds, twice; worst piece %lu us\n",
                      (unsigned long)(total() / 1024), (unsigned long)s_worstUs);
#ifdef FASTMEM_BENCH
        if (s_break == 2) s_break = 1;
#endif
        if (!proven(s_state)) save(beforeTry(s_state));   // saved first: if this ends in a crash, the next start knows
        go(true);
        return;
    }
    const uint32_t up = now - s_fastSince;
    if ((s_state & 0xF0) == TRY && up > PROVE_MS) { save(OK); Serial.println("[fastmem] passed: on from the start from now on"); }
    if ((s_state & 0xF0) == CRASH && up > CLEAN_MS) save(OK);
    if ((int32_t)(now - s_nextSpot) >= 0) {
        s_nextSpot = now + 60000;
        uint32_t n, quick = 0;
        const volatile uint32_t* p = where(spotAt(s_spot), SMALL, &n);
        guarded(p, n / 4, nullptr, &quick, true);
        if (quick != s_sum[s_spot]) fail("a piece read differently while running");
        s_spot = (uint8_t)((s_spot + 1) % SPOTS);
    }
}

const char* status() {
    static char b[120];
    const char* w = !s_can ? "built in" : s_off ? "off, by hand" : s_on ? "on" : s_state == BAD_READ ? "not on this board: it read differently"
                  : s_state == BAD_CRASH ? "not on this board: it crashed" : onProbation() ? "waiting for the update to be confirmed" : "testing";
    snprintf(b, sizeof b, "%s; saved 0x%02x, %lu pieces compared, %lu different, worst %lu us", w, s_state,
             (unsigned long)s_pieces, (unsigned long)s_diff, (unsigned long)s_worstUs);
    return b;
}

bool console(const char* a) {
    while (*a == ' ') a++;
    if (strcasecmp(a, "OFF") == 0 || strcasecmp(a, "RETRY") == 0) {
        const bool off = strcasecmp(a, "OFF") == 0;
        go(false);
        s_off = off;
        s_at = 0; s_pass = 0; s_pieces = 0; s_diff = 0;
        Preferences p;
        if (p.begin("settings", false)) { if (off) p.putBool("fmemoff", true); else p.remove("fmemoff"); p.end(); }
        if (!off) save(NEW);
#ifdef FASTMEM_BENCH
    } else if (strncasecmp(a, "BREAK ", 6) == 0) { s_break = (uint8_t)atoi(a + 6);
        if (s_break == 3) { Serial.println("[fastmem] breaking it now"); Serial.flush(); s_break = 1; guarded(nullptr, 0, nullptr, nullptr, true); }
        if (s_break == 4) { s_break = 0; s_sum[s_spot] ^= 1; s_nextSpot = millis() + 2000; }
#endif
    } else if (*a) return false;
    Serial.printf("[fastmem] %s\n", status());
    return true;
}

}  // namespace FastMem

#else

namespace FastMem {
void begin() {}
void tick(uint32_t) {}
bool on() { return false; }
const char* status() { return "not needed on this board"; }
bool console(const char*) { return false; }
}

#endif
