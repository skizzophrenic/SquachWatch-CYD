// SquachWatch-CYD -- what SIGNAL MODE remembers. See show_memory.h.
#include "show_memory.h"
#include <Preferences.h>
#include <string.h>
#include <stdio.h>

namespace ShowMem {
namespace {

struct Blob {
    uint8_t  ver;
    uint32_t episode;
    uint8_t  prevCounts[3];
    uint8_t  prevType;
    char     prevTitle[TITLE_N];
    uint32_t week;
    uint16_t wk[3], lastWk[3];
    Top      top[TOP_N];
    uint8_t  topN;
    uint32_t ads;
    uint8_t  picks[S_N];
    uint8_t  sound;
};
constexpr uint8_t VER = 1;

Blob        s_b;
uint8_t     s_sleep = 0;
uint8_t     s_speed = 2;     // kept under its own key, so older saves still load
uint8_t     s_lessons = 0;   // remote lessons shown, ever (own key too)
bool        s_began = false;
Preferences s_p;

void fresh() { memset(&s_b, 0, sizeof s_b); s_b.ver = VER; s_b.episode = 1; s_b.prevType = 255; s_b.sound = 1; }
void save() {
    if (!s_p.begin("htpshow", false)) return;
    s_p.putBytes("m", &s_b, sizeof s_b);
    s_p.end();
}
// The week turned over: this week's tally becomes last week's.
void roll(uint32_t localDay) {
    const uint32_t w = weekOf(localDay);
    if (!localDay || w == s_b.week) return;
    if (s_b.week && w == s_b.week + 1) memcpy(s_b.lastWk, s_b.wk, sizeof s_b.wk);
    else memset(s_b.lastWk, 0, sizeof s_b.lastWk);
    memset(s_b.wk, 0, sizeof s_b.wk);
    s_b.topN = 0;
    s_b.week = w;
}

}  // namespace

uint32_t weekOf(uint32_t localDay) {
    // Day 0 (1970-01-01) was a Thursday; +3 makes weeks start on Monday.
    return (localDay + 3) / 7;
}

void begin() {
    if (s_began) return;
    s_began = true;
    fresh();
    if (!s_p.begin("htpshow", true)) return;
    Blob b;
    if (s_p.getBytesLength("m") == sizeof b && s_p.getBytes("m", &b, sizeof b) == sizeof b && b.ver == VER) s_b = b;
    s_speed = s_p.getUChar("spd2", 2);
    if (s_speed < 1 || s_speed > 4) s_speed = 2;
    s_lessons = s_p.getUChar("rhow", 0);
    s_p.end();
    if (!s_b.episode) s_b.episode = 1;
}

uint32_t episode() { return s_b.episode; }
bool hasPrevious() { return s_b.episode > 1 && s_b.prevType != 255; }
void previous(uint8_t counts[3], uint8_t& type, const char*& title) {
    memcpy(counts, s_b.prevCounts, 3); type = s_b.prevType; title = s_b.prevTitle;
}

void endEpisode(const uint8_t counts[3], uint8_t bestType, const char* bestTitle, const uint8_t newCounts[3], uint32_t localDay) {
    roll(localDay);
    memcpy(s_b.prevCounts, counts, 3);
    s_b.prevType = bestType;
    snprintf(s_b.prevTitle, sizeof s_b.prevTitle, "%s", bestTitle ? bestTitle : "");
    for (int i = 0; i < 3; i++) { const uint32_t v = (uint32_t)s_b.wk[i] + newCounts[i]; s_b.wk[i] = v > 60000 ? 60000 : (uint16_t)v; }
    s_b.episode++;
    save();
}

void weekCounts(uint16_t thisWeek[3], uint16_t lastWeek[3]) { memcpy(thisWeek, s_b.wk, sizeof s_b.wk); memcpy(lastWeek, s_b.lastWk, sizeof s_b.lastWk); }
uint8_t topCount() { return s_b.topN; }
const Top& topAt(uint8_t i) { return s_b.top[i < TOP_N ? i : 0]; }

void offerTop(uint8_t type, const char* title, uint16_t score) {
    if (!title || !title[0]) return;
    int at = -1;
    for (uint8_t i = 0; i < s_b.topN; i++) if (s_b.top[i].type == type && !strncmp(s_b.top[i].title, title, TITLE_N - 1)) at = i;
    if (at >= 0) { if (score <= s_b.top[at].score) return; s_b.top[at].score = score; }
    else {
        if (s_b.topN < TOP_N) at = s_b.topN++;
        else { if (score <= s_b.top[TOP_N - 1].score) return; at = TOP_N - 1; }
        s_b.top[at].type = type; snprintf(s_b.top[at].title, TITLE_N, "%s", title); s_b.top[at].score = score;
    }
    // Keep it sorted, biggest first.
    for (int i = at; i > 0 && s_b.top[i].score > s_b.top[i - 1].score; i--) { const Top x = s_b.top[i]; s_b.top[i] = s_b.top[i - 1]; s_b.top[i - 1] = x; }
}

bool markAd(uint8_t i) {
    if (i >= ADS_N) return false;
    const uint32_t bit = 1u << i;
    if (s_b.ads & bit) return false;
    s_b.ads |= bit;
    return true;      // saved with the episode
}
bool adSeen(uint8_t i) { return i < ADS_N && (s_b.ads >> i) & 1; }
uint8_t adsSeen() { uint8_t n = 0; for (uint8_t i = 0; i < ADS_N; i++) n += (s_b.ads >> i) & 1; return n; }
bool secretUnlocked() { return adsSeen() >= ADS_N; }

Pick pick(Seg s) { return s < S_N && s_b.picks[s] <= P_OFF ? (Pick)s_b.picks[s] : P_ON; }
void setPick(Seg s, Pick p) { if (s < S_N) { s_b.picks[s] = p; save(); } }
bool sound() { return s_b.sound != 0; }
void setSound(bool on) { s_b.sound = on; save(); }
uint8_t sleepMin() { return s_sleep; }
void setSleepMin(uint8_t m) { s_sleep = m; }
uint8_t speed() { return s_speed; }
void setSpeed(uint8_t q) {
    s_speed = q;
    if (!s_p.begin("htpshow", false)) return;
    s_p.putUChar("spd2", q);
    s_p.end();
}

uint8_t remoteLessons() { return s_lessons; }
void markRemoteLesson() {
    if (s_lessons == 255) return;
    s_lessons++;
    if (!s_p.begin("htpshow", false)) return;
    s_p.putUChar("rhow", s_lessons);
    s_p.end();
}

void reset() {
    fresh(); save(); setSpeed(2);
    s_lessons = 0;
    if (s_p.begin("htpshow", false)) { s_p.remove("rhow"); s_p.end(); }
}

}  // namespace ShowMem
