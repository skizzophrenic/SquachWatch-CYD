#include "store_room.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#include "nvs_walk.h"
#endif

namespace StoreRoom {

static const uint16_t PAGE  = 126;   // entries a page holds; one page is always kept empty for tidying up
static const uint16_t TIGHT = 40;    // fewer than this left: the bigger lists cannot be saved again
static const uint16_t WORTH = 24;    // other firmware has less than this: clearing it would not help

bool ours(const char* g) {
    if (!g || !*g) return true;
    static const char* const MINE[] = {
        "settings", "squachy", "squachwatch", "sqwboard", "security", "clock", "ota", "otawifi", "linked",
        "dex", "bingo", "enc", "bootintro", "ignore", "myalerts", "watch", "regulars", "htpshow", "theater",
        "wardrive", "wigle", "meshtalk", "loradm", "loranames", "pwrdiary", "mem", "tab5c6", "cp4c6", "recap",
        "touchcal", "touchfit", "fn32cal", "fn32fit", "cyd35touch", "awoktouch", "guide",
        // Launcher's, and the chip's own.
        "touch_cal", "uiflow", "phy", "misc",
    };
    for (const char* m : MINE) if (!strcmp(g, m)) return true;
    static const char* const STARTS[] = { "sq", "launcher", "l_", "nvs.", "nimble", "bt_", "dhcp", "esp_", "wifi" };
    for (const char* s : STARTS) if (!strncmp(g, s, strlen(s))) return true;
    return false;
}

static uint8_t s_others = 0;
static char    s_body[170];
static Ask::Q  s_q;

const Ask::Q& question() {
    char whose[24] = "another firmware";
    if (s_others != 1) snprintf(whose, sizeof whose, "%u other apps", (unsigned)s_others);
    snprintf(s_body, sizeof s_body,
             "This board has no room left to save in, so changes are lost when it's turned off.\n"
             "+clear what %s left behind\n-touch your settings or Launcher", whose);
    s_q.title = "SETTINGS WON'T SAVE";
    s_q.body  = s_body;
    s_q.yes   = "MAKE ROOM";
    s_q.no    = "NOT NOW";
    s_q.red   = false;
    return s_q;
}

#if defined(ARDUINO_ARCH_ESP32)

bool room(Room& r) {
    nvs_stats_t st;
    if (nvs_get_stats(nullptr, &st) != ESP_OK || st.total_entries <= PAGE) return false;
    r.used  = (uint16_t)st.used_entries;
    r.total = (uint16_t)(st.total_entries - PAGE);
    return true;
}

// Every group in the store that is not ours, once each.
template <typename F> static void eachOther(F fn) {
    static const uint8_t MAX = 48;
    typedef char Name[16];
    Name* seen = (Name*)calloc(MAX, sizeof(Name));
    if (!seen) return;
    uint8_t n = 0;
    nvs_iterator_t it = sqwNvsEntryFind(NVS_DEFAULT_PART_NAME, nullptr, NVS_TYPE_ANY);
    while (it) {
        nvs_entry_info_t in;
        nvs_entry_info(it, &in);
        bool known = ours(in.namespace_name);
        for (uint8_t i = 0; i < n && !known; i++) known = !strcmp(seen[i], in.namespace_name);
        if (!known && n < MAX) strncpy(seen[n++], in.namespace_name, sizeof(Name) - 1);
        it = sqwNvsEntryNext(it);
    }
    nvs_release_iterator(it);
    for (uint8_t i = 0; i < n; i++) fn(seen[i]);
    free(seen);
}

bool wantAsk() {
    Room r;
    if (!room(r) || r.used + TIGHT <= r.total) return false;
    uint32_t theirs = 0;
    s_others = 0;
    eachOther([&](const char* g) {
        nvs_handle_t h;
        size_t k = 0;
        if (nvs_open(g, NVS_READONLY, &h) != ESP_OK) return;
        if (nvs_get_used_entry_count(h, &k) == ESP_OK) { theirs += k; s_others++; }
        nvs_close(h);
    });
    Serial.printf("[store] settings space: %u of %u used, %lu of it by %u other apps\n",
                  (unsigned)r.used, (unsigned)r.total, (unsigned long)theirs, (unsigned)s_others);
    return theirs >= WORTH;
}

uint16_t clearOthers() {
    uint16_t n = 0;
    eachOther([&](const char* g) {
        nvs_handle_t h;
        if (nvs_open(g, NVS_READWRITE, &h) != ESP_OK) return;
        if (nvs_erase_all(h) == ESP_OK && nvs_commit(h) == ESP_OK) n++;
        nvs_close(h);
    });
    Room r;
    if (room(r)) Serial.printf("[store] cleared %u apps: %u of %u used now\n", (unsigned)n, (unsigned)r.used, (unsigned)r.total);
    return n;
}

#else   // the emulator: SQUACHSIM_FULL=how many other apps

bool room(Room& r) { r.used = 325; r.total = 504; return true; }   // a typical CYD
bool wantAsk() {
    const char* v = getenv("SQUACHSIM_FULL");
    s_others = v ? (uint8_t)atoi(v) : 0;
    return s_others > 0;
}
uint16_t clearOthers() { return s_others; }

#endif

}  // namespace StoreRoom
