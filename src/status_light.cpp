// DSQWatch — status light implementation. See status_light.h for the
// rules; this file is the rules, in order, plus the PWM underneath them.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "status_light.h"
#include "settings.h"
#include "theme.h"
#include <Arduino.h>

// The 2.8" and 3.2" CYD's LED. The 3.5" is unverified and gets nothing -- see
// the header for why that is a rule and not a shortcut.
#if defined(ESP32) && !defined(CYD35)
#define STATUS_LIGHT_HW 1
#else
#define STATUS_LIGHT_HW 0
#endif

namespace StatusLight {

static const int     PIN_R = 4, PIN_G = 16, PIN_B = 17;
static const uint8_t CH_R  = 3, CH_G  = 4,  CH_B  = 5;

static const uint32_t TICK_MS        = 20;
static const uint32_t BOOT_SWEEP_MS  = 600;
static const uint32_t ALERT_FLASH_MS = 600;    // three 100 ms flashes
static const uint32_t FADE_MS        = 1000;

// The seven BRIGHTNESS steps, as a duty cap out of 4095. Perceptual, not
// linear: the LED is far brighter than a status light needs to be, and 4 of
// 7 is a bedside glow, not a flashlight. The bottom two were added for a
// dark bedroom, where even the old lowest step lit the ceiling; at 1 a solid
// idle is 4 counts in 4095, and a breathe there steps rather than glides.
//
// Twelve-bit PWM, not eight. At eight bits a purple at brightness 2 came out
// as (0, 0, 1): the red and green rounded to nothing and only the blue was
// left, which is what "blue, not purple" on the first flash was.
static const uint16_t CAP[7] = { 16, 48, 160, 512, 1280, 2560, 4095 };
static const uint8_t  PWM_BITS = 12;
static const uint16_t PWM_MAX  = 4095;

static uint32_t s_lastTick  = 0;
static uint32_t s_bootAt    = 0;   static bool s_booting = false;
static uint32_t s_testAt    = 0;   static bool s_testing = false;
static bool     s_prevAlert    = false;
static uint32_t s_alertSince   = 0;
static uint32_t s_fadeAt    = 0;   static bool s_fading  = false;
static uint8_t  s_fadeR = 0, s_fadeG = 0, s_fadeB = 0;
#if STATUS_LIGHT_HW
static uint16_t s_outR = PWM_MAX, s_outG = PWM_MAX, s_outB = PWM_MAX;   // last duties written (inverted)
#endif

bool available() { return STATUS_LIGHT_HW != 0; }


static void write(uint16_t r, uint16_t g, uint16_t b) {
#if STATUS_LIGHT_HW
    // Common anode: full duty is off. Only touch the peripheral when a value
    // actually changes, which during a steady alert is never.
    const uint16_t ir = PWM_MAX - r, ig = PWM_MAX - g, ib = PWM_MAX - b;
    if (ir != s_outR) { ledcWrite(CH_R, ir); s_outR = ir; }
    if (ig != s_outG) { ledcWrite(CH_G, ig); s_outG = ig; }
    if (ib != s_outB) { ledcWrite(CH_B, ib); s_outB = ib; }
#else
    (void)r; (void)g; (void)b;
#endif
}

void begin() {
#if STATUS_LIGHT_HW
    ledcSetup(CH_R, 5000, PWM_BITS); ledcAttachPin(PIN_R, CH_R);
    ledcSetup(CH_G, 5000, PWM_BITS); ledcAttachPin(PIN_G, CH_G);
    ledcSetup(CH_B, 5000, PWM_BITS); ledcAttachPin(PIN_B, CH_B);
    s_outR = s_outG = s_outB = 0;   // force the first write through
    write(0, 0, 0);
#endif
}

// Armed here, started on the first tick: setup() goes on for a couple of
// seconds after this (the radios), and a sweep timed from here was over
// before the loop ever ran.
void boot(uint32_t now) { (void)now; s_bootAt = 0; s_booting = true; }
void test(uint32_t now) { s_testAt = now; s_testing = true; }

// A colour and a level, 0..255, before the brightness cap and the gamma.
struct Want { uint8_t r, g, b; uint16_t level; };

static Want white(uint16_t level) { Want w = { 255, 255, 255, level }; return w; }


static Want evaluate(uint32_t now, const Context& c) {
    if (!Settings::lightOn()) return white(0);

    if (s_booting) {
        if (s_bootAt == 0) s_bootAt = now;
        const uint32_t dt = now - s_bootAt;
        if (dt < BOOT_SWEEP_MS) {
            const uint8_t step = (uint8_t)(dt / (BOOT_SWEEP_MS / 3));
            Want w = { (uint8_t)(step == 0 ? 255 : 0), (uint8_t)(step == 1 ? 255 : 0),
                       (uint8_t)(step >= 2 ? 255 : 0), 255 };
            return w;
        }
        s_booting = false;
    }


    if (c.alert && Settings::lightAlerts()) {
        const uint32_t dt = now - s_alertSince;
        if (dt < ALERT_FLASH_MS) return white(((dt / 100) & 1) ? 0 : 255);
        return white(255);
    }

    if (s_fading) {
        const uint32_t dt = now - s_fadeAt;
        if (dt < FADE_MS) {
            const uint32_t k = dt * 256 / FADE_MS;   // 0..255
            Want w = { s_fadeR, s_fadeG, s_fadeB, 0 };
            w.r = (uint8_t)((w.r * (256 - k) + 255 * k) >> 8);
            w.g = (uint8_t)((w.g * (256 - k) + 255 * k) >> 8);
            w.b = (uint8_t)((w.b * (256 - k) + 255 * k) >> 8);
            w.level = (uint16_t)((255u * (256 - k)) >> 8);
            return w;
        }
        s_fading = false;
    }
    return white(0);
}

void tick(uint32_t now, const Context& cIn) {
    if (!available()) return;
    if (now - s_lastTick < TICK_MS) return;
    s_lastTick = now;

    Context c = cIn;

    // The TEST row: an alert over the real context, then its fade.
    if (s_testing) {
        const uint32_t dt = now - s_testAt;
        if (dt < 2000) c.alert = true;
        else           c.alert = false;
        if (dt >= 4000) s_testing = false;
    }

    // Edges the rules need: when an alert went up (for the flashes) and when it
    // came down (for the fade).
    if (c.alert && !s_prevAlert) s_alertSince = now;
    if (!c.alert && s_prevAlert && Settings::lightAlerts()) {
        Want last = white(255);
        s_fadeR = last.r; s_fadeG = last.g; s_fadeB = last.b;
        s_fadeAt = now; s_fading = true;
    }
    s_prevAlert = c.alert;

    Want w = evaluate(now, c);

    // Per channel: level, then gamma (squaring is close enough to the eye's
    // curve and costs nothing), then the brightness cap, in twelve bits so
    // the small channels of a dim colour survive.
    uint8_t bi = Settings::lightBrightness();
    if (bi < 1) bi = 1; else if (bi > 7) bi = 7;
    const uint32_t cap = CAP[bi - 1];
    auto chan = [&](uint8_t c) -> uint16_t {
        uint32_t v = (uint32_t)c * w.level / 255;      // 0..255
        v = (v * v) / 255;                              // gamma
        uint32_t d = v * cap / 255;                     // 0..cap
        if (v > 0 && d == 0) d = 1;
        return (uint16_t)d;
    };
    write(chan(w.r), chan(w.g), chan(w.b));
}

} // namespace StatusLight
