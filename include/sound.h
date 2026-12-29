// SquachWatch-CYD — the speaker, on the boards that have one.
//
// The speaker/audio output, on boards that have one.
//
// Freenove S3 boards use an ES8311 codec and I2S.
// The M5Stack Tab5 uses an ES8388 and I2S, both reached through M5GFX's I2C.
// E32R28T uses the ESP32 cosine generator on DAC2 (GPIO26), amp active LOW on GPIO4.
// ZLX-ESP32-2 uses PWM audio on GPIO8 and active-HIGH AMP_EN on GPIO24.
//
// Boards without an audio output receive no-op implementations.
//
// Every sound is made on the fly from a short recipe (sound_kit.h): no
// recordings in flash. Settings > SOUND has the lot: DEVICE SOUNDS is OFF (the
// default), ALERTS or ALL, with its volume, the set they come from, a pick for
// each one and how often new devices may speak; the movies and bumpers have a
// switch and a volume of their own. The rules for when a sound may play are
// the CrowPanel buzzer's: never with the screen dimmed, never at night (except
// a watch-list hit, which is what a watch list is for), never at boot, never
// through the security wipe. The alert sounds also follow the alert gate in
// main.cpp (alertMayInterrupt): a device the log never held.
#pragma once
#include <stdint.h>

// SQUACHSIM: the browser emulator's builds have no speaker to drive.
#if (defined(FREENOVE_S3) || defined(E32R28T) || defined(FREENOVE_S3_35) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(STICKS3) || defined(CARDPUTER_ADV) || (defined(TAB5) && !defined(CROWPANEL_P4)) || defined(WS_C5_35) || defined(ZLX_ESP32_2) || defined(SQW_PDM_SPEAKER)) && !defined(SQUACHSIM) || defined(CORES3) || defined(WAVESHARE_C5) || defined(M5TOUGH) || defined(NMTECH28)
#define SQW_SPEAKER 1
#else
#define SQW_SPEAKER 0
#endif

// The Freenove boards' power switch, which grew up around their speaker:
// BOOT held three seconds is POWER OFF (deep sleep, BOOT wakes it), the one
// restart its wake needs, and the power diary (POWERLOG) that follows a board
// through it. A separate list from the speaker's, because a board can have a
// speaker and no BOOT button to hold (the Core2), or a BOOT pin that is
// something else (the Waveshare C5s). Add a board here only once POWER OFF
// and its wake have been proven on it.
// Not in the emulator (SQUACHSIM): a browser tab has no power to switch off.
#if (defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)) && !defined(SQUACHSIM)
#define SQW_BOOT_POWEROFF 1
#else
#define SQW_BOOT_POWEROFF 0
#endif

namespace Sound {
    enum class Id : uint8_t {
        NEW_DEVICE = 0,   // ALERTS: three climbing blips
        WATCH_HIT,        // ALERTS: the Bigfoot whoop, twice, with an echo
        LOW_BATTERY,      // ALERTS: a toy winding down, once per dip under 10%
        MESSAGE,          // ALL: two glass chimes, a squad message
        VISITOR,          // ALL: knock knock, a visitor walks in
        THROW,            // ALL: wheee, Squachy or a pet in the air
        LAND,             // ALL: splat, the first bounce off the floor
        CLIPPY,           // ALL: a doorstop spring, when C1iPPY speaks
        TOAST_POP,        // ALL: ptoing, a slice pops
        PLUG_IN,          // ALL: a warm swoop up, the lamp sees the cable
        UNPLUG,           // ALL: a warm fall, the cable comes out
        LAND_TOASTER,     // ALL: T0@$TY's landing, a tin clank and a rattle
        LAND_YETI,        // ALL: the yeti's landing, a grumpy "OOF"
        HEADS_UP,         // ALERTS: one Bigfoot whoop, a squadmate's serious catch
        WD_FIX,           // WARDRIVE SOUND: two rising beeps, the GPS has a fix
        WD_LOST,          // WARDRIVE SOUND: a falling slide, the fix is gone
        WD_TICK,          // WARDRIVE SOUND: a soft tick, new rows written
        SHOW_STING,       // ALL: SIGNAL MODE's news sting, as the logo lands
        SHOW_JINGLE,      // ALL: a commercial's jingle
        SHOW_SIREN,       // ALL: two-tone sirens under BREAKING NEWS
        SHOW_OUTRO,       // ALL: the band plays the show out
        DRONE,            // the Waveshare C5 2.8": a drone swooshes past
        OINK,             // the Waveshare C5 2.8": an Axon body camera
        COUNT
    };

#if SQW_SPEAKER
    // Once in setup(), after the touch controller has started the I2C bus.
    // Finds the codec, sets it up for 16 kHz playback and parks the amplifier
    // off. Boots silent: nothing plays until something asks.
    void begin();
    // Ask for a sound. Returns at once; a small task renders and plays it.
    // Honours the SOUND setting, night and the hush below unless `sample` is
    // set, which is how the Settings rows let the owner hear each level.
    void play(Id id, bool sample = false);
    // A device the log never held (DetectionType). HOW OFTEN decides whether
    // it speaks, unless it is a must-hear catch (must_hear.h).
    void newDevice(uint8_t type, bool mustHear);
    // The Settings rows: what an event (SoundKit::Event) sounds like now.
    void sampleEvent(uint8_t ev);
    // The screen is dimmed by the saver: whoever let it dim wanted the board
    // quiet. Nothing plays while this is set.
    void hush(bool on);
    // HUNT's tick: a click every `everyMs`, at `hz`, until told 0. Call it as
    // often as you like with the newest numbers. Its own switch decides it
    // (Settings::huntTick), not SOUND: somebody on that screen asked for it.
    void ticking(uint16_t everyMs, uint16_t hz);
    uint8_t tickCount();                 // goes up by one as each click sounds
    // The security wipe: the amplifier off and the queue dropped, now.
    void quiet();
    // Whether the codec answered at begin(); the SYSTEM page reads it.
    bool present();
    // The bench: flip the amplifier enable's polarity if the schematic lied.
    void ampLow(bool activeLow);
    // Whether the show may make a sound nobody asked for, a bumper's (BUMPERS
    // on, not dimmed, not night), and waking the task for a soundtrack.
    bool showMay();
    void filmWake();
#else
    inline void begin() {}
    inline void play(Id, bool = false) {}
    inline void newDevice(uint8_t, bool) {}
    inline void sampleEvent(uint8_t) {}
    inline void hush(bool) {}
    inline void quiet() {}
    inline void ticking(uint16_t, uint16_t) {}
    inline uint8_t tickCount() { return 0; }
    inline bool present() { return false; }
    inline void ampLow(bool) {}
#endif
}
