// SquachWatch-CYD — audio output implementations.
//
// Freenove S3 boards: ES8311 codec and I2S.
// E32R28T: hardware cosine generator on DAC2, active-low amplifier enable.
// ZLX-ESP32-2: PWM output and amplifier enable.
//
// The hardware, from Freenove's schematics and their Sketch_07.1_Music: an
// ES8311 codec at I2C 0x18 on the touch bus, fed over I2S, driving a small
// mono amplifier whose SHUTDOWN pin is GPIO1 on both boards (AUDIO_EN on the
// schematic; their sketch drives it LOW to play). The I2S pins differ:
//
//   2.8" (FNK0104B): MCK 4, BCK 5, WS 7, DOUT 8, DIN 6
//   3.5" (FNK0104N): MCK 17, BCK 18, WS 21, DOUT 15, DIN 16
//
// None of them is used by anything else on either board (the 3.5"'s 15-18
// and 21 are free; the 2.8"'s 4-8 are free), checked against PINOUT.md.
//
// The codec is set up once, at boot, over Wire -- the loop task owns Wire
// (the touch controller is polled on it), so the player never touches I2C.
// Loudness is done in the samples; silence is the amplifier's enable pin,
// which also means an idle board spends nothing on sound: the amp is in
// shutdown (under a microamp) and the I2S clocks are stopped.
//
// Playback is a small FreeRTOS task fed by a queue. It renders the whole
// sound into PSRAM, then streams it 256 frames at a time into the I2S
// driver's DMA buffers and blocks on the write, so a slow frame on the
// drawing side never puts a gap in a sound. Four 256-frame buffers is 64 ms
// of DMA, 4 KB of internal RAM.
#include "sound.h"
#if defined(WIO_TRACKER_L2_PRO)
#include "wio_l2.h"
#endif
#if SQW_SPEAKER
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#if defined(E32R28T)
#include <driver/dac.h>
#include <driver/gpio.h>
#elif defined(SQW_PDM_SPEAKER)
#include <driver/i2s_pdm.h>
#elif !defined(ZLX_ESP32_2)
#include <driver/i2s.h>
#endif
#include <esp_heap_caps.h>
#include "settings.h"
#include "clock.h"
#include "film_sound.h"
#include "sound_kit.h"
#if defined(MEOWKIT)
#include "meowkit_board.h"
#elif defined(CORES3)
#include "cores3_board.h"
#endif
#if defined(TAB5)
#include <M5GFX.h>
#include "tab5_board.h"
#endif
#if defined(M5TOUGH)
#include "m5tough_board.h"
#endif
#if defined(WAVESHARE_C5)
#include "waveshare_c5_board.h"
#endif

namespace Sound {

#if !defined(ZLX_ESP32_2) && !defined(E32R28T)
// Board pinout. The Freenove 2.8" and 3.5" wiring differs; the 3.5" pins
// come straight from Freenove's own 06.1_PlayMusic sketch. StickS3 has an
// ES8311 too, on its own pins and with no separate amp-enable line (the
// AW8737A speaker amp wakes automatically when the ES8311 starts clocking).
// Cardputer-Adv puts an ES8311 on G41/G42/G43 with no MCLK (the codec derives
// its clock from BCLK) and routes the amp enable through an AW9523B I2C
// expander at 0x58 (port 0 bit 2, active high — see es8311Init).
#if defined(SQW_PDM_SPEAKER)
// The NM-CYD-C5: an SC8002B amp straight on one pin (GPIO26), always awake,
// into the board's SPEAK socket. No codec and no clocks: the chip turns the
// samples into a fast stream of ones and zeros and the amp hears the average.
static const int PIN_AMP = -1;
#define SOUND_NO_CODEC 1
#elif defined(WS_S3_35)
// The Waveshare 3.5": ES8311 on the shared I2C bus (0x18), NS4150B amp whose
// enable is the expander's EXIO7, held high from ws35PowerUp(); no MCU pin.
// I2S per Waveshare's BSP: MCLK 12, BCLK 13, LRCK 15, data to the codec 16.
#if defined(WS_S3_35B)
// The 3.5B: GPIO12 is the display's chip select there, so the master clock
// moves to GPIO44 (Waveshare's 01_i2s_audio example); the rest is the same.
static const int PIN_MCK = 44, PIN_BCK = 13, PIN_WS = 15, PIN_DOUT = 16;
#else
static const int PIN_MCK = 12, PIN_BCK = 13, PIN_WS = 15, PIN_DOUT = 16;
#endif
static const int PIN_AMP = -1;
#elif defined(FREENOVE_S3_35)
static const int PIN_MCK = 17, PIN_BCK = 18, PIN_WS = 21, PIN_DOUT = 15;
static const int PIN_AMP = 1;
#elif defined(STICKS3)
// The StickS3: an ES8311 on the shared I2C bus (SDA 47 / SCL 48, 0x18) and an
// AW8737 amp whose enable is the M5PM1's GPIO3, not an ESP32 pin (see amp()).
// Pins from M5Stack's StickS3 page.
static const int PIN_MCK = 18, PIN_BCK = 17, PIN_WS = 15, PIN_DOUT = 14;
static const int PIN_AMP = -1;
#elif defined(CARDPUTER_ADV)
// The Cardputer ADV: an ES8311 on the keyboard's bus (SDA 8 / SCL 9, 0x18)
// with no master clock pin (it makes one from BCLK), and an NS4150B amp with
// no enable of its own (a headphone plug turns it off). Pins and the clock
// registers from M5Unified's Cardputer ADV setup. No PSRAM here, so the
// sounds are tones made on the fly (see playNow).
static const int PIN_MCK = -1, PIN_BCK = 41, PIN_WS = 43, PIN_DOUT = 42;
static const int PIN_AMP = -1;
#pragma GCC diagnostic ignored "-Wunused-function"
#elif defined(CORES3)
static const int PIN_MCK = -1, PIN_BCK = 34, PIN_WS = 33, PIN_DOUT = 13;
static const int PIN_AMP = -1;
#define SOUND_NO_CODEC 1   // AW88298 setup is part of amp enable
#elif defined(WIO_TRACKER_L2_PRO)
static const int PIN_MCK = 10, PIN_BCK = 11, PIN_WS = 12, PIN_DOUT = 16;
static const int PIN_AMP = -1;
#elif defined(NMTECH28)
// The NMTech 2.8: an ES8311 at 0x18 on the touch bus, I2S MCLK 12 / BCK 13 /
// WS 15 / DOUT 16 (the stock firmware's speaker test), and the amplifier's
// enable not a GPIO but P7 of the TCA9554 expander, HIGH to play -- set
// through main.cpp, which owns the expander (P1 of it is the panel's reset).
static const int PIN_MCK = 12, PIN_BCK = 13, PIN_WS = 15, PIN_DOUT = 16;
static const int PIN_AMP = -1;
#define SOUND_AMP_ON_EXPANDER 1
#elif defined(TDECK_PLUS)
// The T-Deck Plus: a MAX98357A class-D amp straight on I2S (LilyGo's
// BOARD_I2S_BCK 7 / WS 5 / DOUT 6). No codec to set up, no master clock, and
// no enable pin of its own -- it sleeps when the clocks stop.
static const int PIN_MCK = -1, PIN_BCK = 7, PIN_WS = 5, PIN_DOUT = 6;
static const int PIN_AMP = -1;
#define SOUND_NO_CODEC 1
#elif defined(MEOWKIT)
// The MeowKit-S3: an ES8311 at 0x18 on the shared I2C bus with a master
// clock, like the Freenove's, into an NS4150B amp whose enable is the PCA9557
// expander's IO3 (high to play), not a GPIO (see amp()). I2S from the
// maker's pin map: MCK 15, BCK 14, WS 13, DOUT 16.
static const int PIN_MCK = 15, PIN_BCK = 14, PIN_WS = 13, PIN_DOUT = 16;
static const int PIN_AMP = -1;
#elif defined(WS_C5_35)
// Waveshare C5 3.5": ESP32-C5 -> I2S -> ES8311 (0x18 on the shared touch bus)
// -> NS4150B amp -> onboard speaker. NO external MCLK net: the codec clocks off
// BCLK (see the board's own codecInit). The amp enable is not a GPIO: it is the
// 0x24 expander's EXIO5, which WsExio::begin() drives high at start-up. The
// amp quiets when the I2S clocks stop between sounds. Pins from the hardware
// ref: BCLK 23, LRCK 10, DOUT 25. (Mic/DIN 24 is unused: TX/DAC only.)
static const int PIN_MCK = -1, PIN_BCK = 23, PIN_WS = 10, PIN_DOUT = 25;
static const int PIN_AMP = -1;
#elif defined(TAB5)
// The M5Stack Tab5: an ES8388 at 0x10 with a master clock, into an NS4150B amp
// whose enable is the first expander's P1 (high to play). Both are on the bus
// M5GFX owns (its touch is there too), so they are written through M5GFX, which
// locks the bus for the length of a transfer. Pins from M5Unified.
static const int PIN_MCK = 30, PIN_BCK = 27, PIN_WS = 29, PIN_DOUT = 26;
static const int PIN_AMP = -1;
#elif defined(WAVESHARE_C5)
// Waveshare C5 2.8": ESP32-C5 -> I2S -> ES8311 (0x18 on the board I2C) ->
// NS4150B amp -> onboard speaker. No external MCLK net: the codec clocks off
// BCLK (see codecInit). DOUT is GPIO26 -- the BSP's 27 is silent here, 26
// plays, by ear. The amp enable is not a GPIO: it is the CH32 expander's
// EXIO3, driven through WsC5::setAmp (see amp()).
static const int PIN_MCK = -1, PIN_BCK = 24, PIN_WS = 25, PIN_DOUT = 26;
static const int PIN_AMP = -1;
#elif defined(M5TOUGH)
// The M5Stack Tough: an NS4168 class-D amp straight on I2S, no codec and no
// master clock (M5GFX's board setup: BCLK 12, LRCK 0, DATA 2). Its enable is
// the power chip's GPIO2, not a pin of ours: M5Tough::speaker(), switched on
// once in begin() and left on (see amp() below). GPIO0 and GPIO12 are strapping
// pins, which only matters at reset; the I2S driver takes them after boot.
static const int PIN_MCK = -1, PIN_BCK = 12, PIN_WS = 0, PIN_DOUT = 2;
static const int PIN_AMP = -1;
#define SOUND_NO_CODEC 1
#else
static const int PIN_MCK = 4,  PIN_BCK = 5,  PIN_WS = 7,  PIN_DOUT = 8;
static const int PIN_AMP = 1;
#endif
#ifndef SOUND_NO_CODEC
#define SOUND_NO_CODEC 0
#endif
// The clocks stop between sounds, except on the Waveshare C5 2.8": its ES8311
// clocks off BCK and does not survive losing it (tested on the board, PR 80).
#if defined(WAVESHARE_C5)
#define CLOCKS_OFF()
#else
#define CLOCKS_OFF() i2s_stop(PORT)
#endif
static const uint8_t    CODEC   = 0x18;
static const i2s_port_t PORT    = I2S_NUM_0;
static const int        CHUNK   = 256;        // frames per write, 16 ms

static bool          s_ok      = false;
#if defined(SOUND_AMP_ON_EXPANDER)
static bool          s_ampLow  = false;       // P7 HIGH plays
#else
static bool          s_ampLow  = true;        // the amp plays with the pin LOW
#endif
static volatile bool s_hush    = false;
static QueueHandle_t s_q       = nullptr;
static TaskHandle_t  s_task    = nullptr;
#endif  // I2S boards

// ---- the sounds ------------------------------------------------------------
// The recipes and the maths are in sound_kit.cpp. A request is one byte on the
// queue: an Id, or EVENT + an event of the kit's, which is looked up in the
// owner's picks when its turn comes.
using SoundKit::Part;
using SoundKit::Recipe;
using SoundKit::RATE;
static const uint8_t EVENT = 0x40, WAKE = 0xFF;

// What an Id plays: an event the owner can set, or one of the fixed extras.
static bool eventOf(uint8_t id, uint8_t& ev) {
    if (id >= EVENT && id < EVENT + SoundKit::EV_COUNT) { ev = (uint8_t)(id - EVENT); return true; }
    switch ((Id)id) {
        case Id::NEW_DEVICE:  ev = SoundKit::EV_TRACKER; return true;
        case Id::WATCH_HIT:   ev = SoundKit::EV_WATCH;   return true;
        case Id::LOW_BATTERY: ev = SoundKit::EV_LOW;     return true;
        case Id::HEADS_UP:    ev = SoundKit::EV_SQUAD;   return true;
        case Id::MESSAGE:     ev = SoundKit::EV_MSG;     return true;
        case Id::VISITOR:     ev = SoundKit::EV_VISIT;   return true;
        case Id::THROW:       ev = SoundKit::EV_THROW;   return true;
        // A pet that lands with its own noise still goes quiet with the row.
        case Id::LAND: case Id::LAND_TOASTER: case Id::LAND_YETI: ev = SoundKit::EV_LAND; return true;
        case Id::PLUG_IN:     ev = SoundKit::EV_PLUG;    return true;
        case Id::UNPLUG:      ev = SoundKit::EV_UNPLUG;  return true;
        case Id::WD_FIX:      ev = SoundKit::EV_FIX;     return true;
        case Id::WD_LOST:     ev = SoundKit::EV_LOST;    return true;
        default: return false;
    }
}
// nullptr: the owner wants this one silent. `mul` is the pitch to play it at:
// a set's sound has three and never plays the same one twice running.
static const Recipe* resolve(uint8_t id, float& mul) {
    mul = 1.0f;
    uint8_t ev = 0;
    if (eventOf(id, ev)) {
        const uint8_t set = Settings::soundPick(ev);
        if (set == SoundKit::PICK_OFF) return nullptr;
        if (id == (uint8_t)Id::LAND_TOASTER) return &SoundKit::extra(SoundKit::X_LAND_TOASTER);
        if (id == (uint8_t)Id::LAND_YETI)    return &SoundKit::extra(SoundKit::X_LAND_YETI);
        if (set != SoundKit::SET_CLASSIC) {
            static uint8_t last[SoundKit::EV_COUNT] = {};
            static const float M[3] = { 1.0f, 1.122f, 0.891f };
            last[ev] = (uint8_t)((last[ev] + 1 + (micros() & 1)) % 3);
            mul = M[last[ev]];
        }
        return &SoundKit::recipe(set, ev);
    }
    switch ((Id)id) {
        case Id::CLIPPY:      return &SoundKit::extra(SoundKit::X_CLIPPY);
        case Id::TOAST_POP:   return &SoundKit::extra(SoundKit::X_TOAST_POP);
        case Id::WD_TICK:     return &SoundKit::extra(SoundKit::X_WD_TICK);
        case Id::SHOW_STING:  return &SoundKit::extra(SoundKit::X_SHOW_STING);
        case Id::SHOW_JINGLE: return &SoundKit::extra(SoundKit::X_SHOW_JINGLE);
        case Id::SHOW_SIREN:  return &SoundKit::extra(SoundKit::X_SHOW_SIREN);
        case Id::SHOW_OUTRO:  return &SoundKit::extra(SoundKit::X_SHOW_OUTRO);
        case Id::DRONE:       return &SoundKit::extra(SoundKit::X_DRONE);
        case Id::OINK:        return &SoundKit::extra(SoundKit::X_OINK);
        default: return nullptr;
    }
}

#if defined(ZLX_ESP32_2) || defined(E32R28T)
// Both outputs are monophonic. Share the recipe timing, queue and hunt ticks.
static bool          s_ok     = false;
static volatile bool s_hush   = false;
static QueueHandle_t s_q      = nullptr;
static TaskHandle_t  s_task   = nullptr;

#if defined(E32R28T)
static const gpio_num_t PIN_AMP = GPIO_NUM_4;
static bool s_ampLow = true;
static void amp(bool on) { gpio_set_level(PIN_AMP, on != s_ampLow); }
static bool outputBegin() {
    // Set the latch before enabling the output to avoid a pop at startup.
    gpio_set_level(PIN_AMP, 1);
    gpio_config_t cfg = {};
    cfg.pin_bit_mask = 1ULL << PIN_AMP;
    cfg.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&cfg) != ESP_OK) return false;
    if (dac_output_enable(DAC_CHANNEL_2) != ESP_OK) return false;
    if (dac_output_voltage(DAC_CHANNEL_2, 128) == ESP_OK) return true;
    dac_output_disable(DAC_CHANNEL_2);
    return false;
}
static void stopTone() {
    dac_cw_generator_disable();
    dac_output_voltage(DAC_CHANNEL_2, 128);
}
static uint8_t toneLevel(uint8_t volume) { return volume; }
static void setTone(uint32_t hz, uint8_t volume) {
    if (!volume || !hz) { stopTone(); return; }
    dac_cw_config_t tone = {};
    tone.en_ch = DAC_CHANNEL_2;
    tone.phase = DAC_CW_PHASE_0;
    tone.freq = hz;
    // Four hardware attenuations, one for each nonzero volume step.
    tone.scale = volume <= 25 ? DAC_CW_SCALE_8 : volume <= 50 ? DAC_CW_SCALE_4 :
                 volume <= 75 ? DAC_CW_SCALE_2 : DAC_CW_SCALE_1;
    if (dac_cw_generator_config(&tone) != ESP_OK || dac_cw_generator_enable() != ESP_OK)
        stopTone();
}
#else
static const int PIN_PWM = 8;
static const int PIN_AMP = 24;
static bool s_ampLow = false;       // ZLX-ESP32-2 manual: HIGH-level enable
static void amp(bool on) {
    digitalWrite(PIN_AMP, (on == !s_ampLow) ? HIGH : LOW);
}
// ZLX PWM audio: 12-bit duty resolution gives good amplitude steps
// while still allowing the low frequencies used by the sound recipes.
static const uint8_t PWM_BITS = 12;
static const uint32_t PWM_COUNTS = (1UL << PWM_BITS);
// Convert the volume percentage into a PWM duty cycle.
//
// The sound recipes use a squared volume curve, like the I2S renderer.
// For an AC-coupled PWM waveform, its fundamental amplitude is proportional
// to sin(pi * duty). Inverting that relationship gives the duty needed for
// the requested amplitude.
//
// 100% volume = 50% duty (maximum fundamental amplitude).
static uint16_t toneLevel(uint8_t percent) {
    if (percent == 0) return 0;
    if (percent > 100) percent = 100;
    const float p = (float)percent / 100.0f;
    const float targetAmplitude = p * p;
    const float dutyFraction =
        asinf(targetAmplitude) * 0.31830988618f; // 1 / PI
    uint32_t duty =
        (uint32_t)(dutyFraction * (float)PWM_COUNTS + 0.5f);
    if (duty < 1) duty = 1;
    const uint32_t maxDuty = PWM_COUNTS / 2;
    if (duty > maxDuty) duty = maxDuty;
    return (uint16_t)duty;
}
static bool outputBegin() {
    pinMode(PIN_AMP, OUTPUT);
    amp(false);
    if (!ledcAttach(PIN_PWM, 1000, PWM_BITS)) {
        Serial.printf("[sound] PWM attach failed on GPIO%d\n", PIN_PWM);
        return false;
    }
    ledcWrite(PIN_PWM, 0);
    return true;
}
static void stopTone() { ledcWrite(PIN_PWM, 0); }
static void setTone(uint32_t hz, uint16_t duty) {
    ledcWrite(PIN_PWM, ledcChangeFrequency(PIN_PWM, hz, PWM_BITS) ? duty : 0);
}
#endif
// One voice only: the parts are played along the sound's own timeline, each one
// cut short when the next begins, so an arpeggio of overlapping notes is still
// heard as its notes. Parts that start together give way to the first.
static void playMono(uint8_t id) {
    float mul;
    const Recipe* snd = resolve(id, mul);
    const uint8_t vol = Settings::soundVolume();
    if (!snd || vol == 0) return;
    const auto level = toneLevel(vol);
    int start[SoundKit::PARTS_MAX];
    SoundKit::layOut(*snd, start);
    const uint8_t parts = snd->n < SoundKit::PARTS_MAX ? snd->n : SoundKit::PARTS_MAX;
    amp(true);
    delay(8);
    int t = 0;
    for (uint8_t i = 0; i < parts; i++) {
        const Part& st = snd->p[i];
        if (start[i] < t || !st.lv) continue;
        int end = start[i] + st.ms;
        for (uint8_t j = (uint8_t)(i + 1); j < parts; j++)
            if (start[j] > start[i]) { if (start[j] < end) end = start[j]; break; }
        if (start[i] > t) delay(start[i] - t);
        const int ms = end - start[i], steps = ms / 8 > 1 ? ms / 8 : 1;
        for (int k = 0; k < steps; k++) {
            float f = st.p[0] ? SoundKit::along(st.p, (float)(k * 8) / st.ms) : 1200.0f - 800.0f * k / steps;
            if (st.kind != SoundKit::AIR && st.kind != SoundKit::NOISE) f *= mul;
            setTone((uint32_t)f, level);
            delay(ms / steps > 0 ? ms / steps : 1);
        }
        stopTone();
        t = end;
    }
    amp(false);
}
static volatile uint16_t s_tickEvery = 0, s_tickHz = 0;
static volatile uint8_t  s_tickN = 0;
uint8_t tickCount() { return s_tickN; }
static void playTicks() {
    amp(true);
    while (uint16_t every = s_tickEvery) {
        if (uxQueueMessagesWaiting(s_q)) break;             // a real sound first, then back to it
        s_tickN = (uint8_t)(s_tickN + 1);
        setTone(s_tickHz, toneLevel(Settings::soundVolume()));
        delay(10);
        stopTone();
        for (uint16_t e = 10; e < every && s_tickEvery && !uxQueueMessagesWaiting(s_q); e += 15) { delay(15); every = s_tickEvery; }
    }
    stopTone();
    amp(false);
}
static void soundTask(void*) {
    uint8_t id;
    for (;;) {
        if (xQueueReceive(s_q, &id, portMAX_DELAY) != pdTRUE) continue;
        if (id != WAKE) playMono(id);
        if (s_tickEvery) playTicks();
    }
}
void begin() {
    if (!outputBegin()) {
        Serial.println("[sound] output setup failed");
        return;
    }
    s_q = xQueueCreate(4, sizeof(uint8_t));
    if (!s_q) {
        Serial.println("[sound] queue allocation failed");
        return;
    }
    if (xTaskCreatePinnedToCore(
            soundTask, "sound", 5120, nullptr, 2, &s_task, 0
        ) != pdPASS) {
        vQueueDelete(s_q);
        s_q = nullptr;
        s_task = nullptr;
        Serial.println("[sound] task creation failed");
        return;
    }
    s_ok = true;
#if defined(E32R28T)
    Serial.println("[sound] DAC2 GPIO26, AMP GPIO4 (LOW=on), ready");
#else
    Serial.printf(
        "[sound] PWM audio ready: PWM GPIO%d, AMP_EN GPIO%d\n",
        PIN_PWM, PIN_AMP
    );
#endif
}
void ticking(uint16_t everyMs, uint16_t hz) {
    if (!s_ok) return;
    const bool start = everyMs && !s_tickEvery;
    s_tickHz    = hz;
    s_tickEvery = everyMs;
    if (start) { const uint8_t b = WAKE; xQueueSend(s_q, &b, 0); }
}
void hush(bool on) { s_hush = on; }
void quiet() {
    if (!s_ok) return;
    s_tickEvery = 0;
    xQueueReset(s_q);
    stopTone();
    amp(false);
}
bool present() { return s_ok; }
void ampLow(bool activeLow) { s_ampLow = activeLow; amp(false); }
}  // namespace Sound
#else
// ---- the codec -------------------------------------------------------------
#if defined(TAB5)
// The ES8388's register list from M5Unified (MIT, M5Stack), with the clock ratio
// named: MCLK is 256 x 16 kHz here. The ADC stays asleep.
static bool wr(uint8_t r, uint8_t v) {
    return lgfx::i2c::writeRegister8(1, 0x10, r, v, 0, 400000).has_value();
}
static bool codecInit() {
    static const uint8_t INIT[][2] = {
        {  0, 0x80 }, {  0, 0x00 }, {  0, 0x00 }, {  0, 0x0E },   // reset, then the references on
        {  1, 0x00 }, {  2, 0x0A },             // the DAC's side of the chip up
        {  3, 0xFF },                           // the ADC down
        {  4, 0x3C },                           // both DACs and all four outputs on
        {  5, 0x00 }, {  6, 0x00 }, {  7, 0x7C },
        {  8, 0x00 },                           // I2S slave
        { 23, 0x18 }, { 24, 0x02 },             // 16-bit I2S, MCLK 256 x the rate
        { 25, 0x20 },                           // unmuted, with a soft ramp
        { 26, 0x00 }, { 27, 0x00 },             // DAC volume, 0 dB
        { 28, 0x08 }, { 29, 0x00 },             // no click on power up and down
        { 38, 0x00 }, { 39, 0xB8 }, { 42, 0xB8 }, { 43, 0x08 },   // each DAC to its own output
        { 45, 0x00 }, { 46, 0x21 }, { 47, 0x21 }, { 48, 0x21 }, { 49, 0x21 },
    };
    for (const auto& p : INIT) if (!wr(p[0], p[1])) return false;
    return true;
}
#else
static bool wr(uint8_t r, uint8_t v) {
    Wire.beginTransmission(CODEC); Wire.write(r); Wire.write(v);
    return Wire.endTransmission() == 0;
}
static uint8_t rd(uint8_t r) {
#if defined(WS_C5_35)
    // The ES8311 shares the FT6336 touch bus (SDA 27 / SCL 26) over a flex at
    // 100 kHz. A repeated-start read (endTransmission(false)) errors on the C5
    // and leaves the bus mid-transaction, which then breaks touch. Send a STOP
    // between the register-pointer write and the read; if it still errors,
    // reset the bus and retry once so a bad read never wedges touch.
    for (int attempt = 0; attempt < 2; attempt++) {
        Wire.beginTransmission(CODEC); Wire.write(r);
        if (Wire.endTransmission(true) == 0 && Wire.requestFrom(CODEC, (uint8_t)1) == 1)
            return (uint8_t)Wire.read();
        Wire.end(); Wire.begin(27, 26, 100000U);
    }
    return 0;
#else
    Wire.beginTransmission(CODEC); Wire.write(r);
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom(CODEC, (uint8_t)1) != 1) return 0;
    return (uint8_t)Wire.read();
#endif
}
// Espressif's es8311 driver boiled down to one case: slave on the bus, MCLK
// from its pin at 256 x 16 kHz, 16-bit I2S in, the DAC on, the ADC left
// asleep. The divider registers (02-08) only matter to the codec as a bus
// master, but they are set to the table's 4.096 MHz / 16 kHz row anyway, as
// the driver does. Volume register 32 sits at the driver's 85%.
#if defined(WS_C5_35)
// Waveshare C5 3.5": the register sequence of the ESP32-C5-BSP driver, which
// is the one heard on this board. No MCLK pin, so the codec clocks off SCLK
// (BCLK x8 = 256 x 16 kHz), which must already be running: begin() installs
// and starts I2S before this. The short sequence the other boards use left
// the speaker silent here: it never wrote the analog power registers (10, 11),
// the internal reference (44) or the DAC unmute (31).
static bool codecInit() {
    uint8_t v;
    if (rd(0x0D) != 0xFA) wr(0x0D, 0xFA);
    wr(0x44, 0x08); wr(0x44, 0x08);         // I2C noise immunity, twice as the vendor does
    wr(0x01, 0x30); wr(0x02, 0x00); wr(0x03, 0x10);
    wr(0x16, 0x24); wr(0x04, 0x10); wr(0x05, 0x00);
    wr(0x0B, 0x00); wr(0x0C, 0x00); wr(0x10, 0x1F);
    wr(0x11, 0x7F); wr(0x00, 0x80);
    v = rd(0x00); wr(0x00, (uint8_t)(v & 0xBF));           // serial port slave
    wr(0x01, 0xBF);                         // clock from SCLK, every clock on
    v = rd(0x06); wr(0x06, (uint8_t)(v & ~0x20));          // SCLK not inverted
    wr(0x13, 0x10); wr(0x1B, 0x0A); wr(0x1C, 0x6A);
    wr(0x44, 0x58);                         // internal reference
    v = rd(0x02); wr(0x02, (uint8_t)((v & 0x07) | (3 << 3)));   // SCLK x8
    wr(0x05, 0x00);                         // ADC and DAC dividers 1
    v = rd(0x03); wr(0x03, (uint8_t)((v & 0x80) | 0x10));  // single speed, ADC OSR
    v = rd(0x04); wr(0x04, (uint8_t)((v & 0x80) | 0x10));  // DAC OSR
    v = rd(0x07); wr(0x07, (uint8_t)(v & 0xC0));           // LRCK divider high
    wr(0x08, 0xFF);                         // LRCK divider low
    v = rd(0x06); wr(0x06, (uint8_t)((v & 0xE0) | 0x03));  // BCLK divider 4
    v = rd(0x09); wr(0x09, (uint8_t)((v | 0x0C) & 0xFC));  // SDP in: 16-bit I2S
    v = rd(0x0A); wr(0x0A, (uint8_t)((v | 0x0C) & 0xFC));  // SDP out: 16-bit I2S
    wr(0x00, 0x80); wr(0x01, 0xBF);
    v = rd(0x09); wr(0x09, (uint8_t)(v & ~0x40));          // DAC serial input on
    wr(0x17, 0xBF);
    wr(0x0E, 0x02);                         // PGA and ADC modulator
    wr(0x12, 0x00);                         // DAC up
    wr(0x14, 0x1A);
    v = rd(0x14); wr(0x14, (uint8_t)(v & ~0x40));          // no digital microphone
    wr(0x0D, 0x01);                         // analog circuitry up
    wr(0x15, 0x40);
    wr(0x37, 0x08);                         // DAC equalizer bypass
    wr(0x45, 0x00);
    const bool ok = wr(0x32, 0xD8);         // DAC volume, 85%
    v = rd(0x31); wr(0x31, (uint8_t)(v & 0x9F));           // DAC unmuted
    return ok;
}
#elif defined(WAVESHARE_C5)
// Waveshare C5 2.8": esp_codec_dev's own es8311 sequence, verbatim and in its
// order -- open(), set_fs() for 16 kHz 16-bit with use_mclk false, start() in
// DAC mode, unmute -- the sequence Waveshare's BSP runs. No MCLK line, so the
// codec clocks off SCLK (BCLK x8 = 256 x 16 kHz), which begin() has running
// before this. This is the 2.8"'s own sequence, not the 3.5"'s.
static bool codecInit() {
    if (!wr(0x44, 0x08)) return false;      // open()
    wr(0x01, 0x30);
    wr(0x02, 0x00);
    wr(0x03, 0x10);
    wr(0x16, 0x24);
    wr(0x04, 0x10);
    wr(0x05, 0x00);
    wr(0x0B, 0x00);
    wr(0x0C, 0x00);
    wr(0x10, 0x1F);
    wr(0x11, 0x7F);
    wr(0x00, 0x80);                         // slave
    wr(0x01, 0xBF);                         // clocks on, MCLK from SCLK (no MCLK line)
    wr(0x13, 0x10);
    wr(0x1B, 0x0A);
    wr(0x1C, 0x6A);
    wr(0x44, 0x58);
    // set_fs(): the 4.096 MHz / 16 kHz row, pre_multi forced to x8 for SCLK.
    wr(0x02, (uint8_t)((rd(0x02) & 0x07) | 0x18));
    wr(0x05, 0x00);
    wr(0x03, 0x10);
    wr(0x04, 0x20);
    wr(0x07, (uint8_t)(rd(0x07) & 0xC0));
    wr(0x08, 0xFF);
    wr(0x06, (uint8_t)((rd(0x06) & 0xE0) | 0x03));
    wr(0x09, (uint8_t)(((rd(0x09) & ~0x1C) | 0x0C) & 0xFC));   // 16-bit, I2S
    wr(0x0A, (uint8_t)(((rd(0x0A) & ~0x1C) | 0x0C) & 0xFC));
    // start(), DAC mode.
    wr(0x00, 0x80);
    wr(0x01, 0xBF);
    wr(0x09, (uint8_t)(rd(0x09) & ~0x40));  // SDP in un-muted
    wr(0x0A, (uint8_t)(rd(0x0A) | 0x40));   // SDP out muted: no ADC here
    wr(0x17, 0xBF);
    wr(0x0E, 0x02);
    wr(0x12, 0x00);
    wr(0x14, 0x1A);
    wr(0x0D, 0x01);
    wr(0x15, 0x40);
    wr(0x37, 0x08);
    wr(0x45, 0x00);
    wr(0x31, (uint8_t)(rd(0x31) & 0x9F));   // unmute
    wr(0x32, 0xD8);                         // volume: loudness is in the samples
    return true;
}
#else
static bool codecInit() {
#if defined(NMTECH28)
    // The stock firmware's speaker test, register for register (decompiled
    // from its flash): the same 16 kHz, MCLK 256x, slave, 16-bit I2S as below,
    // plus the analog reference and power registers (10, 11, 14, 17, 44) the
    // shorter sequence leaves at their reset values -- and with those, this
    // board's speaker stayed silent (2026-10-20).
    static const uint8_t seq[][2] = {
        {0x44, 0x08}, {0x44, 0x08}, {0x01, 0x30}, {0x02, 0x00}, {0x03, 0x10}, {0x16, 0x24},
        {0x04, 0x20}, {0x05, 0x00}, {0x0B, 0x00}, {0x0C, 0x00}, {0x10, 0x1F}, {0x11, 0x7F},
        {0x00, 0x80}, {0x01, 0x3F}, {0x07, 0x00}, {0x08, 0xFF}, {0x06, 0x03}, {0x09, 0x0C},
        {0x0A, 0x0C}, {0x13, 0x10}, {0x1B, 0x0A}, {0x1C, 0x6A}, {0x44, 0x58}, {0x17, 0xBF},
        {0x0E, 0x02}, {0x12, 0x00}, {0x14, 0x1A}, {0x0D, 0x01}, {0x15, 0x40}, {0x31, 0x00},
        {0x37, 0x08}, {0x45, 0x00}, {0x32, 0xD3},
    };
    for (const auto& r : seq)
        if (!wr(r[0], r[1])) return false;
    return true;
#endif
    if (!wr(0x00, 0x1F)) return false;      // reset everything
    delay(20);
    wr(0x00, 0x00);
    wr(0x00, 0x80);                         // power on
    wr(0x01, 0x3F);                         // MCLK from the MCLK pin, every clock on
    wr(0x02, (uint8_t)(rd(0x02) & 0x07));   // pre-divider 1, multiplier 1x
#if defined(CARDPUTER_ADV)
    wr(0x01, 0xBF);                         // MCLK made from BCLK, every clock on
    wr(0x02, 0x18);                         // BCLK x8 = 256 x 16 kHz
#endif
    wr(0x03, 0x10);                         // single speed, ADC OSR
    wr(0x04, 0x10);                         // DAC OSR
    wr(0x05, 0x00);                         // ADC and DAC dividers 1
    wr(0x06, (uint8_t)((rd(0x06) & 0xC0) | 0x03));   // BCLK not inverted, divider 4
    wr(0x07, (uint8_t)(rd(0x07) & 0xC0));   // LRCK divider high
    wr(0x08, 0xFF);                         // LRCK divider low
    wr(0x00, (uint8_t)(rd(0x00) & 0xBF));   // serial port slave
    wr(0x09, 0x0C);                         // SDP in: 16-bit I2S
    wr(0x0A, 0x0C);                         // SDP out: 16-bit I2S
    wr(0x0D, 0x01);                         // analog circuitry up
    wr(0x0E, 0x02);                         // PGA and ADC modulator
    wr(0x12, 0x00);                         // DAC up
    wr(0x13, 0x10);                         // output to the HP drive (the amp's input)
    wr(0x1C, 0x6A);                         // ADC equalizer bypass
    wr(0x37, 0x08);                         // DAC equalizer bypass
    wr(0x32, 0xD8);                         // DAC volume, 85%
    return true;
}
#endif
#endif  // TAB5

// ---- the amplifier ---------------------------------------------------------
#if defined(STICKS3)
// The amp's enable is the M5PM1's GPIO3 (output level, register 0x11), high
// to play. sticksPowerUp() made it a push-pull output and left it low.
static void amp(bool on) {
    Wire.beginTransmission(0x6E);
    Wire.write(0x11);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom((uint8_t)0x6E, (uint8_t)1) != 1) return;
    uint8_t v = Wire.read();
    v = on ? (uint8_t)(v | (1 << 3)) : (uint8_t)(v & ~(1 << 3));
    Wire.beginTransmission(0x6E);
    Wire.write(0x11); Wire.write(v);
    Wire.endTransmission();
}
#elif defined(CORES3)
static void amp(bool on) { CoreS3::speakerPower(on); }
#elif defined(MEOWKIT)
// The expander's IO3, over I2C (meowkit_board.cpp keeps its output byte).
static void amp(bool on) { MeowKit::amp(on); }
#elif defined(WIO_TRACKER_L2_PRO)
static void amp(bool on) { WioL2::amp(on); }
#elif defined(TAB5)
static void amp(bool on) {
    if (on) lgfx::i2c::bitOn(1, TAB5_PI4IOE1, 0x05, 1u << 1, 400000);
    else    lgfx::i2c::bitOff(1, TAB5_PI4IOE1, 0x05, 1u << 1, 400000);
}
#elif defined(WAVESHARE_C5)
// The amp enable is the CH32 expander's EXIO3, not a GPIO (WsC5::setAmp). Only
// ever driven on; the NS4150B quiets on its own while the samples are silence.
static void amp(bool on) { if (on) WsC5::setAmp(true); }
#elif defined(SOUND_AMP_ON_EXPANDER)
}  // namespace Sound
void nmtechExpanderSet(uint8_t mask, bool high);   // main.cpp
namespace Sound {
static void amp(bool on) { nmtechExpanderSet(0x80, on != s_ampLow); }
#else
#if defined(M5TOUGH)
// The Tough's enable lives on the power chip, over I2C -- and the loop task owns
// that bus (touch is polled on it), while this runs on the sound task. So begin()
// enables the amp once, from setup(), and it stays enabled; "off" is the I2S
// clocks stopping, which every other board here does as well.
static void amp(bool on) { (void)on; }
#else
static void amp(bool on) { if (PIN_AMP >= 0) digitalWrite(PIN_AMP, (on == s_ampLow) ? LOW : HIGH); }
#endif
#endif

// ---- rendering -------------------------------------------------------------
// The whole sound is rendered into a float buffer in PSRAM first (every board
// with a speaker has it; the longest sound, the whoop with its echo, is about
// 150 KB), parts added on top of each other, then the echo and a soft limiter,
// then it streams out 256 frames at a time, the same sample in both slots
// (the codec takes the left). Rendering the longest one takes a few ms.
#if defined(SQW_PDM_SPEAKER)
// The driver's four calls, for one bare pin. The stream rests at 0 V and plays
// around half the supply, and the amp never sleeps, so going from one to the
// other at once is a loud pop: it climbs there and back over 64 ms instead.
static i2s_chan_handle_t s_tx = nullptr;
static int16_t climb(int i) { const int k = 1024 - i; return (int16_t)-((32767LL * k * k * (3072 - 2 * k)) >> 30); }   // 0..1024: low to the middle
static void i2s_start(i2s_port_t) {
    int16_t b[CHUNK];
    size_t done;
    for (int at = 0; at < 1024; at += CHUNK) {
        for (int i = 0; i < CHUNK; i++) b[i] = climb(at + i);
        i2s_channel_preload_data(s_tx, b, sizeof(b), &done);
    }
    i2s_channel_enable(s_tx);
}
static void i2s_stop(i2s_port_t) {
    int16_t b[CHUNK];
    size_t done;
    for (int at = 0; at < 1024 * 2 + CHUNK; at += CHUNK) {   // down, then low until all four buffers are
        for (int i = 0; i < CHUNK; i++) b[i] = at < 1024 ? climb(1024 - at - i) : -32767;
        i2s_channel_write(s_tx, b, sizeof(b), &done, portMAX_DELAY);
    }
    i2s_channel_disable(s_tx);
}
static void i2s_zero_dma_buffer(i2s_port_t) {}
static void i2s_write(i2s_port_t, int16_t* buf, size_t bytes, size_t* done, uint32_t wait) {
    const int n = (int)(bytes / 4);
    for (int i = 0; i < n; i++) buf[i] = buf[i * 2];         // one voice: the left of each pair
    i2s_channel_write(s_tx, buf, (size_t)n * 2, done, wait);
}
static bool pdmBegin() {
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(PORT, I2S_ROLE_MASTER);
    cc.dma_desc_num  = 4;
    cc.dma_frame_num = CHUNK;
    cc.auto_clear    = true;
    if (i2s_new_channel(&cc, &s_tx, nullptr) != ESP_OK) return false;
    i2s_pdm_tx_config_t pc = {
        .clk_cfg  = I2S_PDM_TX_CLK_DAC_DEFAULT_CONFIG((uint32_t)RATE),
        .slot_cfg = I2S_PDM_TX_SLOT_PCM_FMT_DAC_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = { .clk = GPIO_NUM_NC, .dout = (gpio_num_t)SQW_PDM_SPEAKER, .dout2 = GPIO_NUM_NC, .invert_flags = { .clk_inv = false } },
    };
    pc.slot_cfg.hp_en = false;                               // it would flatten the climb
    return i2s_channel_init_pdm_tx_mode(s_tx, &pc) == ESP_OK;
}
#endif
static void writeFrames(int16_t* buf, int frames) {
    size_t done = 0;
    i2s_write(PORT, buf, (size_t)frames * 4, &done, portMAX_DELAY);
}

static void silence(int16_t* buf, int ms) {
    memset(buf, 0, CHUNK * 4);
    for (int left = ms * (int)RATE / 1000; left > 0; left -= CHUNK)
        writeFrames(buf, left < CHUNK ? left : CHUNK);
}

static void* bigAlloc(size_t bytes) {
    void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : malloc(bytes);
}

#if defined(CARDPUTER_ADV)
// Made as they play: no whole-sound buffer (no PSRAM here). Each part is on
// its own: a TONE as written, a VOICE as a triangle through the same pitches,
// a BELL or a plucked string as a ringing sine, AIR as noise through a simple
// resonance. The echo is left out. Parts that overlap are added.
static void playNow(uint8_t id) {
    using namespace SoundKit;
    static const float TAU_F = 6.2831853f;
    float mul;
    const Recipe* sp = resolve(id, mul);
    if (!sp) return;
    const Recipe& snd = *sp;
    const uint8_t parts = snd.n < PARTS_MAX ? snd.n : PARTS_MAX;
    int at[PARTS_MAX], len[PARTS_MAX];
    float ph[PARTS_MAX] = {}, lo[PARTS_MAX] = {}, bp[PARTS_MAX] = {};
    uint32_t seed = 4242;
    const int t = layOut(snd, at);
    for (uint8_t i = 0; i < parts; i++) {
        at[i]  = at[i] * (int)RATE / 1000;
        len[i] = snd.p[i].ms * (int)RATE / 1000;
    }
    const int total = (t + 30) * (int)RATE / 1000;
    const float pct = (float)Settings::soundVolume() / 100.0f;
    const float vol = pct * pct * 32000.0f, g = snd.gain > 0 ? snd.gain : 1.0f;
    int16_t buf[CHUNK * 2];

    i2s_start(PORT);
    silence(buf, 24);
    amp(true);
    silence(buf, 16);
    for (int s = 0; s < total; ) {
        const int n = (total - s) < CHUNK ? (total - s) : CHUNK;
        for (int k = 0; k < n; k++, s++) {
            float v = 0;
            for (uint8_t i = 0; i < parts; i++) {
                const int j = s - at[i], N = len[i];
                if (j < 0 || j >= N) continue;
                const Part& st = snd.p[i];
                const float tt = (float)j / RATE, lv = st.lv / 100.0f;
                float f, x;
                const float e = envelope(st, j, N);
                if (st.kind == AIR || st.kind == NOISE) {
                    seed = seed * 1664525u + 1013904223u;
                    const float r = (float)(seed >> 8) / 8388608.0f - 1.0f;
                    f = st.p[0] ? along(st.p, (float)j / N) : 900.0f;
                    const float w = f > 2600 ? 0.95f : TAU_F * f / RATE, q = st.k[0] > 0 ? 1.0f / st.k[0] : 1.0f;
                    lo[i] += w * bp[i];                       // a state-variable band-pass
                    bp[i] += w * (r - lo[i] - q * bp[i]);
                    x = bp[i] * q * 1.4f;
                    if (st.kind == AIR && st.k[1] > 0) x *= 0.5f + 0.5f * sinf(TAU_F * st.k[1] * tt);
                } else if (st.kind == BELL || st.kind == PLUCK || st.kind == KALIMBA) {
                    f = st.p[0];
                    x = sinf(ph[i] * TAU_F) * 0.55f;
                } else {
                    f = along(st.p, (float)j / N);
                    if (st.kind == VOICE) {
                        if (st.k[3] > 0) f *= 1 + st.k[3] * sinf(TAU_F * 6 * tt);
                        x = (ph[i] < 0.5f ? (ph[i] * 4.0f - 1.0f) : (3.0f - ph[i] * 4.0f)) * 0.8f;
                    } else {
                        if (st.k[0] > 0) f *= 1 + st.k[0] * sinf(TAU_F * st.k[1] * tt) * (st.k[2] > 0 ? expf(-tt * 1000 / st.k[2]) : 1);
                        switch (st.wave) {
                            case SQ:  x = ph[i] < 0.5f ? 0.35f : -0.35f; break;
                            case TRI: x = (ph[i] < 0.5f ? (ph[i] * 4.0f - 1.0f) : (3.0f - ph[i] * 4.0f)) * 0.7f; break;
                            case SIN: x = sinf(ph[i] * TAU_F) * 0.7f; break;
                            default:  x = (ph[i] * 2.0f - 1.0f) * 0.4f; break;
                        }
                    }
                    if (st.kind == TONE && st.k[3] > 0) x *= 0.5f + 0.5f * sinf(TAU_F * st.k[3] * tt);
                }
                v += x * e * lv;
                ph[i] += f * mul / RATE;
                if (ph[i] >= 1.0f) ph[i] -= 1.0f;
            }
            v *= g;
            const int16_t q = (int16_t)(soft(v) * vol);
            buf[k * 2] = q; buf[k * 2 + 1] = q;
        }
        writeFrames(buf, n);
    }
    silence(buf, 16);
    amp(false);
    silence(buf, 24);
    i2s_zero_dma_buffer(PORT);
    CLOCKS_OFF();
}
#else
// The whole sound, at full level (free() it). nullptr: silent, or no memory.
static float* renderSound(uint8_t id, int& total, float& gain) {
    float mul;
    const Recipe* snd = resolve(id, mul);
    if (!snd) return nullptr;
    gain = snd->gain > 0 ? snd->gain : 1.0f;
    float* mix = SoundKit::render(*snd, mul, total, bigAlloc, free);
    if (!mix) Serial.println("[sound] no memory for the sound");
    return mix;
}
static void playNow(uint8_t id) {
    int total = 0;
    float g = 1.0f;
    // One core (the C5): make it level with the screen, not ahead of it.
#if CONFIG_FREERTOS_UNICORE
    vTaskPrioritySet(nullptr, 1);
#endif
    float* mix = renderSound(id, total, g);
#if CONFIG_FREERTOS_UNICORE
    vTaskPrioritySet(nullptr, 2);
#endif
    if (!mix) return;

    // The percent squared: the ear hears loudness on a curve, and squaring
    // the slider gives the bottom half of it real steps instead of a jump.
    const float pct = (float)Settings::soundVolume() / 100.0f;
    const float vol = pct * pct * 32000.0f;
    int16_t buf[CHUNK * 2];

    i2s_start(PORT);
    silence(buf, 24);         // clocks and zeros before the amp wakes: no pop
    amp(true);
    silence(buf, 16);
    for (int at = 0; at < total; ) {
        const int n = (total - at) < CHUNK ? (total - at) : CHUNK;
        for (int i = 0; i < n; i++, at++) {
            const int16_t s = (int16_t)(SoundKit::soft(mix[at] * g) * vol);
            buf[i * 2] = s; buf[i * 2 + 1] = s;
        }
        writeFrames(buf, n);
    }
    free(mix);

    silence(buf, 16);
    amp(false);
    silence(buf, 24);         // let the DMA drain before the clocks stop
    i2s_zero_dma_buffer(PORT);
    CLOCKS_OFF();
}

#if SQW_FILM_SOUND
// A film's soundtrack, for as long as the film asks for it. The board's own
// sounds play over it, and it steps back for them.
static void playFilm() {
    int16_t buf[CHUNK * 2], film[CHUNK];
    float* fx = nullptr; int fxN = 0, fxAt = 0; float fxG = 1.0f, level = 0.0f;
    i2s_start(PORT);
    silence(buf, 24);
    amp(true);
    silence(buf, 16);
    FilmSound::started();
    while (FilmSound::wanted()) {
        const int got = FilmSound::pull(film, CHUNK);
        if (got < CHUNK) memset(film + got, 0, (size_t)(CHUNK - got) * sizeof(int16_t));
        uint8_t id;
        if (!fx && xQueueReceive(s_q, &id, 0) == pdTRUE && id != WAKE) { fx = renderSound(id, fxN, fxG); fxAt = 0; }
        // Two volumes: the film's own, and the board's for its sounds over it.
        const float pct = (float)Settings::showVolume() / 100.0f, vol = pct * pct;
        const float own = (float)Settings::soundVolume() / 100.0f;
        const float to = fx ? 0.3f : 1.0f;
        for (int i = 0; i < CHUNK; i++) {
            level += (to - level) * 0.002f;                 // about 30 ms to step back, or up
            float v = film[i] / 32768.0f * level * vol;
            if (fx) { v += SoundKit::soft(fx[fxAt] * fxG) * own * own; if (++fxAt >= fxN) { free(fx); fx = nullptr; } }
            const int16_t s = (int16_t)(SoundKit::soft(v) * 32000.0f);
            buf[i * 2] = s; buf[i * 2 + 1] = s;
        }
        writeFrames(buf, CHUNK);
        FilmSound::wrote(got);
    }
    free(fx);
    silence(buf, 16);
    amp(false);
    silence(buf, 24);
    i2s_zero_dma_buffer(PORT);
    CLOCKS_OFF();
    FilmSound::stopped();
}
#endif

#endif

// HUNT's tick, for as long as it is wanted. The amplifier stays on between
// ticks: starting it for each would cost more time than there is at the fast
// end. Made as it plays, so nothing is allocated.
static volatile uint16_t s_tickEvery = 0, s_tickHz = 0;
static volatile uint8_t  s_tickN = 0;
uint8_t tickCount() { return s_tickN; }
static void playTicks() {
    static const float TAU_F = 6.2831853f;
    int16_t buf[CHUNK * 2];
    static const int TICK_N = 480;                          // 30 ms, and mostly gone in ten
    int n = TICK_N, left = 0;
    float ph = 0, e = 0, f = 0;
    i2s_start(PORT);
    silence(buf, 24);
    amp(true);
    silence(buf, 16);
    while (const uint16_t every = s_tickEvery) {
        if (uxQueueMessagesWaiting(s_q)) break;             // a real sound first, then back to it
        const int gap = every * (int)RATE / 1000;
        if (left > gap) left = gap;                         // it just got closer: do not finish the old wait
        const float pct = (float)Settings::soundVolume() / 100.0f, vol = pct * pct * 32000.0f;
        for (int i = 0; i < CHUNK; i++) {
            if (left-- <= 0) { s_tickN = (uint8_t)(s_tickN + 1); left = gap; n = 0; ph = 0; e = 0.8f; f = (float)s_tickHz / RATE; }
            float v = 0;
            if (n < TICK_N) { v = sinf(ph * TAU_F) * e; e *= 0.988f; ph += f; if (ph >= 1.0f) ph -= 1.0f; n++; }
            const int16_t s = (int16_t)(v * vol);
            buf[i * 2] = s; buf[i * 2 + 1] = s;
        }
        writeFrames(buf, CHUNK);
    }
    silence(buf, 16);
    amp(false);
    silence(buf, 24);
    i2s_zero_dma_buffer(PORT);
    CLOCKS_OFF();
}

static void soundTask(void*) {
    uint8_t id;
    for (;;) {
        if (xQueueReceive(s_q, &id, portMAX_DELAY) != pdTRUE) continue;
        if (id != WAKE) playNow(id);
        if (s_tickEvery) playTicks();
#if SQW_FILM_SOUND
        if (FilmSound::wanted()) playFilm();                // woken for it (0xFF), or a sound got in first
#endif
    }
}

// ---- the API ---------------------------------------------------------------
void begin() {
    if (PIN_AMP >= 0) pinMode(PIN_AMP, OUTPUT);
    amp(false);
#if defined(M5TOUGH)
    M5Tough::speaker(true);               // once, here, in setup(): the loop task has the bus
#endif
#if defined(TAB5)
    if (!lgfx::i2c::readRegister8(1, 0x10, 0, 400000).has_value()) { Serial.println("[sound] ES8388 did not answer; no speaker"); return; }
#elif !SOUND_NO_CODEC
    Wire.beginTransmission(CODEC);
    if (Wire.endTransmission() != 0) { Serial.println("[sound] ES8311 did not answer; no speaker"); return; }
#endif

#if defined(SQW_PDM_SPEAKER)
    if (!pdmBegin()) { Serial.println("[sound] I2S driver refused"); return; }
    s_q = xQueueCreate(4, sizeof(uint8_t));
    xTaskCreatePinnedToCore(soundTask, "sound", 5120, nullptr, 2, &s_task, 0);
    s_ok = s_q && s_task;
    Serial.printf("[sound] speaker ready on GPIO%d%s\n", SQW_PDM_SPEAKER, s_ok ? "" : " -- task failed");
}
#else
    i2s_config_t cfg = {};
    cfg.mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate          = RATE;
    cfg.bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format       = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count        = 4;
    cfg.dma_buf_len          = CHUNK;
    cfg.use_apll             = false;
    cfg.tx_desc_auto_clear   = true;
    cfg.fixed_mclk           = 0;
    cfg.mclk_multiple        = I2S_MCLK_MULTIPLE_256;
    cfg.bits_per_chan        = I2S_BITS_PER_CHAN_16BIT;
    if (i2s_driver_install(PORT, &cfg, 0, nullptr) != ESP_OK) { Serial.println("[sound] I2S driver refused"); return; }
    i2s_pin_config_t pins = {};
    pins.mck_io_num   = PIN_MCK >= 0 ? PIN_MCK : I2S_PIN_NO_CHANGE;
    pins.bck_io_num   = PIN_BCK;
    pins.ws_io_num    = PIN_WS;
    pins.data_out_num = PIN_DOUT;
    pins.data_in_num  = I2S_PIN_NO_CHANGE;
    i2s_set_pin(PORT, &pins);
    i2s_zero_dma_buffer(PORT);
    // The codec's power-up wants its clocks running; the driver starts them
    // on install. Set the codec up, then park the clocks until a sound.
#if SOUND_NO_CODEC
    CLOCKS_OFF();
    s_q = xQueueCreate(4, sizeof(uint8_t));
    xTaskCreatePinnedToCore(soundTask, "sound", 5120, nullptr, 2, &s_task, portNUM_PROCESSORS > 1 ? 1 : 0);   // one core on the C5 (#121)
    s_ok = s_q && s_task;
    Serial.printf("[sound] I2S amp ready: BCK %d WS %d DOUT %d%s\n", PIN_BCK, PIN_WS, PIN_DOUT, s_ok ? "" : " -- task failed");
#if defined(M5TOUGH)
    // PSRAM is on in this build; say how much heap and PSRAM a sound has to work with.
    Serial.printf("[sound] heap %u free, largest block %u; PSRAM %u free\n", (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)ESP.getFreePsram());
#endif
#else
    const bool ok = codecInit();
#if !defined(TAB5)                          // the ES8388 has no ID to read
    const uint8_t id1 = rd(0xFD), id2 = rd(0xFE);
#endif
    CLOCKS_OFF();
    if (!ok) { Serial.println("[sound] codec setup failed"); return; }
    s_q = xQueueCreate(4, sizeof(uint8_t));
    xTaskCreatePinnedToCore(soundTask, "sound", 5120, nullptr, 2, &s_task, portNUM_PROCESSORS > 1 ? 1 : 0);   // one core on the C5 (#121)
    s_ok = s_q && s_task;
#if defined(TAB5)
    Serial.printf("[sound] ES8388 ready, volume %u%%%s\n", (unsigned)Settings::soundVolume(), s_ok ? "" : " -- task failed");
#elif defined(WIO_TRACKER_L2_PRO)
    Serial.printf("[sound] ES8311 id %02X%02X, volume %u%%, amp on TCA9535 P14%s\n",
                  id1, id2, (unsigned)Settings::soundVolume(), s_ok ? "" : " -- task failed");
#else
    Serial.printf("[sound] ES8311 id %02X%02X ready: MCK %d BCK %d WS %d DOUT %d, amp on GPIO%d%s\n",
                  id1, id2, PIN_MCK, PIN_BCK, PIN_WS, PIN_DOUT, PIN_AMP, s_ok ? "" : " -- task failed");
#endif
#endif
}
#endif  // defined(SQW_PDM_SPEAKER)


void ticking(uint16_t everyMs, uint16_t hz) {
    if (!s_ok) return;
    const bool start = everyMs && !s_tickEvery;
    s_tickHz    = hz;
    s_tickEvery = everyMs;
    if (start) { const uint8_t b = WAKE; xQueueSend(s_q, &b, 0); }
}
void hush(bool on) { s_hush = on; }

void quiet() {
    if (!s_ok) return;
    s_tickEvery = 0;
    xQueueReset(s_q);
    amp(false);
}

bool present() { return s_ok; }

void ampLow(bool activeLow) { s_ampLow = activeLow; amp(false); }


}  // namespace Sound
#endif  // monophonic outputs vs I2S

namespace Sound {
// The rules, for both kinds of board. `alert` is a sound ALERTS plays too.
static bool mayNow(bool alert, bool evenAtNight) {
    const uint8_t mode = Settings::soundMode();              // 0 OFF, 1 ALERTS, 2 ALL
    if (!s_ok || mode == 0 || (!alert && mode < 2) || s_hush) return false;
    return evenAtNight || !Clock::night();
}
static void ask(uint8_t b) { if (s_ok) xQueueSend(s_q, &b, 0); }   // a full queue drops the sound, not the frame
void play(Id id, bool sample) {
    if (id >= Id::COUNT) return;
    const bool alert = id == Id::NEW_DEVICE || id == Id::WATCH_HIT || id == Id::LOW_BATTERY || id == Id::HEADS_UP;
    if (sample || mayNow(alert, id == Id::WATCH_HIT)) ask((uint8_t)id);
}
void newDevice(uint8_t type, bool mustHear) {
    static SoundKit::Gate gate;
    const SoundKit::Event ev = SoundKit::eventFor((DetectionType)type);
    // A kind that is set to SILENT does not use up the quiet between two sounds.
    if (Settings::soundPick(ev) == SoundKit::PICK_OFF || !mayNow(true, false)) return;
    if (!SoundKit::mayPlay(gate, Settings::soundOften(), ev, mustHear, millis())) return;
#if defined(WAVESHARE_C5)
    // Its owner's two: a drone swooshes past, and an Axon body camera oinks
    // before the sound every police find makes.
    if (type == (uint8_t)DetectionType::DRONE) { ask((uint8_t)Id::DRONE); return; }
    if (type == (uint8_t)DetectionType::AXON) ask((uint8_t)Id::OINK);
#endif
    ask((uint8_t)(EVENT + ev));
}
void sampleEvent(uint8_t ev) { if (ev < SoundKit::EV_COUNT) ask((uint8_t)(EVENT + ev)); }
#if SQW_FILM_SOUND
// Its own switch: the show can have sound with the board's own sounds OFF.
bool showMay() { return s_ok && Settings::bumperSound() && !s_hush && !Clock::night(); }
void filmWake() { ask(WAKE); }
#endif
}  // namespace Sound
#endif  // SQW_SPEAKER
