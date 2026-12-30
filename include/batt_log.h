// SquachWatch-CYD — how long the battery has left
//
// The boards that can read their cell only read a percent. This keeps that
// percent every ten minutes since the cable came out, twelve hours of it, and
// works out from its own fall how long is left: no table of milliamps, so a
// bigger cell or a dimmer screen is counted by itself. Plain code, no
// Arduino, so test/battlog_test.cpp can hold it.
#pragma once
#include <stdint.h>

// The boards with a cell and a way to read it (uiClearSetBatterySource).
#if defined(TWATCH_S3) || defined(CORES3) || (defined(CARDPUTER_ADV) && !defined(SQUACHSIM)) || defined(WS_S3_AMOLED175) || defined(M5TOUGH) || defined(WAVESHARE_C5) || defined(E32R28T) || defined(WS_C5_35) || defined(MEOWKIT) || defined(NMTECH28) || defined(WIO_TRACKER_L2_PRO) || \
    defined(TDECK_PLUS) || defined(FREENOVE_S3_35) || defined(FREENOVE_S3) || defined(ZLX_ESP32_2) || defined(MARAUDER_V8) || defined(CYD40) || \
    (defined(TAB5) && !defined(CROWPANEL_P4))
#define SQW_BATTERY 1
#elif !defined(SQW_BATTERY)
#define SQW_BATTERY 0
#endif

namespace BattLog {

constexpr uint8_t  CAP     = 72;
constexpr uint32_t STEP_MS = 600000UL;

// A resting LiPo cell's charge from its voltage: rough, but a percent that
// moves the right way.
inline uint8_t cellPct(uint16_t mv) {
    static const uint16_t MV[]  = { 3300, 3500, 3600, 3700, 3750, 3800, 3850, 3900, 4000, 4100, 4200 };
    static const uint8_t  PCT[] = {    0,    5,   10,   20,   30,   40,   50,   60,   75,   90,  100 };
    if (mv <= MV[0]) return 0;
    for (uint8_t i = 1; i < sizeof MV / sizeof MV[0]; i++)
        if (mv <= MV[i]) return (uint8_t)(PCT[i-1] + (uint32_t)(PCT[i] - PCT[i-1]) * (mv - MV[i-1]) / (MV[i] - MV[i-1]));
    return 100;
}

struct Log {
    uint8_t  pct[CAP];           // oldest first once full
    uint8_t  n = 0;
    uint8_t  now = 0;            // the last reading
    uint32_t at = 0;             // when the newest kept one was taken
    bool     cable = false, any = false;
    uint32_t onAt = 0, upAt = 0; // on the cable: since when, and the first step up seen after that
    uint8_t  upPct = 0;
};

inline void note(Log& l, uint32_t ms, uint8_t pct, bool charging) {
    if (charging && !(l.any && l.cable)) { l.onAt = ms; l.upAt = 0; l.upPct = pct; }
    l.any = true; l.now = pct; l.cable = charging;
    if (charging) {
        // The voltage jumps when the cable goes in: two minutes to settle,
        // then count from a step, not from somewhere in the middle of one.
        if (!l.upAt && ms - l.onAt < 120000UL) l.upPct = pct;
        else if (!l.upAt && pct > l.upPct) { l.upPct = pct; l.upAt = ms ? ms : 1; }
        l.n = 0;
        return;
    }
    if (l.n && ms - l.at < STEP_MS) return;
    if (l.n == CAP) { for (uint8_t i = 1; i < CAP; i++) l.pct[i - 1] = l.pct[i]; l.n--; }
    l.pct[l.n++] = pct;
    l.at = ms;
}

// Minutes left, or -1 while there is not enough of a fall to go by. Looks
// back only as far as it takes to see five percent go, so a screen turned
// down half an hour ago counts soon; never on less than ten minutes.
inline int32_t minutesLeft(const Log& l, uint32_t ms) {
    if (!l.any || l.cable || !l.n) return -1;
    int32_t drop = 0; uint32_t mins = 0;
    for (int i = l.n - 1; i >= 0; i--) {
        const uint32_t m = (ms - l.at) / 60000UL + (uint32_t)(l.n - 1 - i) * 10;
        const int32_t  d = (int32_t)l.pct[i] - l.now;
        if (m >= 10 && d >= 2) { drop = d; mins = m; if (d >= 5) break; }
    }
    if (!drop) return -1;
    const int32_t left = (int32_t)((uint32_t)l.now * mins / (uint32_t)drop);
    return left > 99 * 60 ? 99 * 60 : left;
}

// Minutes until it is full, or -1: not on the cable, there already, or too
// soon to say (ten minutes and two percent, like the way down).
inline int32_t minutesToFull(const Log& l, uint32_t ms) {
    if (!l.any || !l.cable || !l.upAt || l.now >= 100 || l.now < l.upPct + 2) return -1;
    const uint32_t mins = (ms - l.upAt) / 60000UL;
    if (mins < 10) return -1;
    const uint32_t left = (100u - l.now) * mins / (uint32_t)(l.now - l.upPct);
    return left > 99 * 60 ? 99 * 60 : (int32_t)left;
}

// What the current goes to, in percent of the whole. A model, not a reading:
// nothing on these boards measures it, and the page says so.
struct Use { uint8_t screen, radio, draw, sound; };
inline Use use(uint8_t duty, bool bigPanel, uint16_t mhz, bool resting, bool speaker) {
    uint32_t s = duty ? 10 + 90u * duty / 255 : 0;
    if (bigPanel) s = s * 3 / 2;
    const uint32_t r = 95, d = 60u * mhz / 240 / (resting ? 3 : 1), a = speaker ? 5 : 0, all = s + r + d + a;
    Use u;
    u.screen = (uint8_t)(s * 100 / all); u.draw = (uint8_t)(d * 100 / all); u.sound = (uint8_t)(a * 100 / all);
    u.radio  = (uint8_t)(100 - u.screen - u.draw - u.sound);
    return u;
}

}  // namespace BattLog
