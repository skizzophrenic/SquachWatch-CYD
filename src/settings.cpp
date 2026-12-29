// SquachWatch-CYD — persisted user settings implementation
#include "settings.h"
#include "dry_prefs.h"
#include <sound.h>      // <>: the Cardputer Zero has its own, first on its path
#include "sound_kit.h"
#include "lora_myname.h"
#if defined(WIO_TRACKER_L2_PRO)
#include "lora_profiles.h"
#endif
#include <stdio.h>
#include <strings.h>
#include <string.h>
#include "clock.h"
#include "theme.h"
#include "serious.h"
#include <Preferences.h>

namespace Settings {

static DryPrefs s_prefs;
static bool        s_bigBtn     = false;
static bool        s_inverted   = false;
static bool        s_rgbSwapped = false;
static bool        s_colorChecked = false;
#if defined(TAB5)
static bool        s_tab5Flip = false, s_tab5Checked = false;
#endif
#if SQUACH_MESH
// Declared with the other flags: load() reads them long before the accessors
// below are defined.
static bool        s_meshDetect   = false;
static bool        s_meshTransmit = false;
static bool        s_meshConsent  = false;
static bool        s_phoneQwerty  = false;
static bool        s_messagesOn   = false;
static bool        s_meshHeadsUp  = true;
#endif
static bool        s_infoPrimerShown = false;
static bool        s_pocketNoteShown = false;
// Locked on the watch: a square screen with a crown has one way up, and a
// corner button that spins it is a thing to hit by accident on a wrist.
// Locked on the CrowPanel too, for a different reason: an RGB panel has no
// MADCTL, so rotating it would be a per-pixel software transform of an
// 800x480 buffer every frame -- and the panel is natively landscape anyway.
// And on the T-Deck: a keyboard under the screen has exactly one way up.
// And on the Tab5 for now: the blit turns the frame landscape and has no
// portrait mapping yet (tab5_board.h).
#if defined(TWATCH_S3) || defined(CROWPANEL7) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(TAB5)
static const bool DEFAULT_ROTATION_LOCK = true;
#else
static const bool DEFAULT_ROTATION_LOCK = false;
#endif
static bool        s_rotationLocked = DEFAULT_ROTATION_LOCK;
// The screen's starting rotation: landscape on every CYD; the watch reads
// one step round from that with its crown on the right (LilyGo's default).
#if defined(TWATCH_S3)
static const uint8_t DEFAULT_ROTATION = 2;
#elif defined(MEOWKIT)
// Landscape with the joystick on the left is rotation 3 on this panel (the
// maker's own firmware runs it there).
static const uint8_t DEFAULT_ROTATION = 3;
#elif defined(CROWPANEL7) || defined(TAB5)
static const uint8_t DEFAULT_ROTATION = 0;   // the panel is landscape as wired (the Tab5: as blitted)
#else
static const uint8_t DEFAULT_ROTATION = 1;
#endif
static uint8_t     s_rotation = DEFAULT_ROTATION;
// OFF / 5 / 10. Stored as the number itself rather than an index, so the
// value in NVS still means something if the choices ever change.
static uint8_t s_autoQuiet = 0;
static bool        s_deskActive = false;
static bool        s_deskAlertFull = false;   // a desk detection opens the full ALERT by itself
static bool        s_deskAlertBig  = false;   // the desk alert: a near full-screen box, not the small card
static bool        s_clock24Hour   = false;
// FONTS: per kind of text, 0..4 for -2..+2 around the built size (2 is as
// built). Keys fntMenu .. fntTerm. And a face
// per kind, 0 as built, 1 PIXEL, 2 SMOOTH: keys fcMenu .. fcTerm.
// What a board starts on before anyone touches FONTS. The Tab5's picks from
// its size lab (2026-10-20): button labels a step bigger
// on its 5" glass, everything else as built.
#if defined(TAB5)
static const uint8_t FONT_DEFAULT[(int)FontKind::COUNT] = { 2, 2, 3, 2 };
#else
static const uint8_t FONT_DEFAULT[(int)FontKind::COUNT] = { 2, 2, 2, 2 };
#endif
static uint8_t     s_fontStep[(int)FontKind::COUNT] = { FONT_DEFAULT[0], FONT_DEFAULT[1], FONT_DEFAULT[2], FONT_DEFAULT[3] };
static uint8_t     s_fontFace[(int)FontKind::COUNT] = { 0, 0, 0, 0 };
static const char* const FONT_KEYS[(int)FontKind::COUNT] = { "fntMenu", "fntText", "fntBtn", "fntTerm" };
static const char* const FACE_KEYS[(int)FontKind::COUNT] = { "fcMenu", "fcText", "fcBtn", "fcTerm" };
// Bit N = DetectionType N enabled. UNKNOWN (0) is never included -- see
// Types that arrive switched OFF, on a fresh install and on upgrade alike.
//
// Only IBEACON so far, and it is not a judgement about how interesting they
// are -- it is about how MANY. Proximity beacons are bolted to shelves in
// their dozens; one shop can put more of them in range than this device
// would otherwise see all week, and the ALERT screen is gated on confidence
// rather than on type, so with an exact-match signature every one of them
// would take over the display. Off by default, one tap away in DETECTION
// FILTER, and everything about the detection itself is honest either way.
//
// LISTENER joined it: a smart speaker on a kitchen counter is not something
// to be alerted about at home, only when it is somewhere it should not be,
// and the owner who wants the room check turns it on.
static const uint32_t DEFAULT_OFF = (1u << (uint8_t)DetectionType::IBEACON) |
                                    (1u << (uint8_t)DetectionType::LISTENER);

// typeEnabled()'s comment. Default has bits 1..(COUNT-1) set (every real
// type on), computed once at namespace-init time rather than a hand-
// maintained literal so it can never drift out of sync with COUNT.
// 32-bit, not 16. DetectionType::COUNT reached 17 when IBEACON was added
// (18 with HACKER, 19 with LORAWAN),
// and bit 16 does not exist in a uint16_t -- the shift is undefined and the
// last type silently loses its switch. NVS has always stored this through
// putUInt/getUInt, so the saved format is unchanged and nothing migrates.
static uint32_t    s_typeMask = 0;
static bool        s_recorders = true;   // RECORDER row in the TYPE FILTER
static uint8_t     s_brightness = 255;
static Confidence  s_minConf    = Confidence::LOW_CONF;

// ---- power saver ---------------------------------------------------------
// Indices into the tables below rather than raw values, so the menu can
// cycle them without knowing what the steps are and a saved index stays
// valid if a step is ever inserted.
static const uint16_t SCREEN_TIMEOUTS[] = { 0, 15, 30, 60, 120, 300 };
static const uint8_t  SCREEN_TIMEOUTS_N = sizeof(SCREEN_TIMEOUTS) / sizeof(SCREEN_TIMEOUTS[0]);
static const uint8_t  IDLE_FPS[]        = { 0, 20, 12, 8, 5 };
static const uint8_t  IDLE_FPS_N        = sizeof(IDLE_FPS) / sizeof(IDLE_FPS[0]);
static const uint16_t IDLE_AFTER[]      = { 5, 10, 20, 30, 60 };
static const uint8_t  IDLE_AFTER_N      = sizeof(IDLE_AFTER) / sizeof(IDLE_AFTER[0]);
static const uint16_t CPU_MHZ[]         = { 240, 160, 80 };
static const uint8_t  CPU_MHZ_N         = sizeof(CPU_MHZ) / sizeof(CPU_MHZ[0]);

// On by default on the watch: a screen timeout is what makes a watch a
// watch, and the rest of the saver's rows stay at their stock values until
// someone changes them.
#if defined(TWATCH_S3)
static const bool DEFAULT_POWER_SAVER = true;
#elif defined(STICKS3)
// The StickS3 is a keychain on a small cell: a screen and a scan left on
// all day is not a fob. On by default, with a minute before the screen goes
// dark, and a shake brings it back (see shake.cpp).
static const bool DEFAULT_POWER_SAVER = true;
#else
static const bool DEFAULT_POWER_SAVER = false;
#endif
#if defined(STICKS3)
static const uint8_t DEFAULT_SCR_TIMEOUT_IX = 3;   // 60 s
static const uint8_t DEFAULT_DIM_LEVEL      = 0;   // dark: the backlight is the fob's biggest draw
#else
static const uint8_t DEFAULT_SCR_TIMEOUT_IX = 2;   // 30 s
static const uint8_t DEFAULT_DIM_LEVEL      = 16;  // ~6%, dim but not off
#endif
static bool     s_powerSaver   = DEFAULT_POWER_SAVER;
#if SQW_WIFI_5G
static bool     s_wifi5        = true;
#endif
static uint8_t  s_scrTimeoutIx = DEFAULT_SCR_TIMEOUT_IX;
static uint8_t  s_dimLevel     = DEFAULT_DIM_LEVEL;
static uint8_t  s_idleFpsIx    = 2;    // 12 fps
static uint8_t  s_idleAfterIx  = 1;    // 10 s
static uint8_t  s_cpuIx        = 0;    // 240 MHz, the stock clock
static const uint8_t  BLE_LISTEN[]   = { 25, 50, 75 };
static const uint16_t IDLE_CPU[]     = { 80, 160, 240 };
#if defined(TWATCH_S3)
static const uint8_t  BLE_LISTEN_DEFAULT = 0;   // 25%
static const uint8_t  IDLE_CPU_DEFAULT   = 0;   // 80 MHz asleep
#else
static const uint8_t  BLE_LISTEN_DEFAULT = 2;   // 75%, as always
static const uint8_t  IDLE_CPU_DEFAULT   = 2;   // no change asleep
#endif
static uint8_t  s_bleIx        = BLE_LISTEN_DEFAULT;
static uint8_t  s_idleCpuIx    = IDLE_CPU_DEFAULT;
static bool     s_wakeOnAlert  = true;
static bool     s_quietTrack   = true;
static bool     s_privacy      = false;
static bool     s_sensing      = false;
static uint8_t  s_sensePage    = 0;
static bool     s_extScreen    = false;
struct __attribute__((packed)) RunEntry { uint16_t boot, minutes; };
static const uint8_t RUNS_N = 8;
static RunEntry  s_runs[RUNS_N] = {};
static bool     s_watchPlus    = false;
static uint8_t  s_buzzMode     = 2;    // 0 OFF, 1 HIGH, 2 MED, 3 LOW; MED by default
// The watch's radio duty cycle: on for a few seconds, resting for the rest.
// 0 ALWAYS, 1 five seconds of thirty, 2 ten of sixty, 3 BLE always on with
// WiFi five of thirty. Watch only; the CYDs never read it.
static const char* const RADIO_DUTY_NAMES[] = { "ALWAYS", "5/30", "10/60", "BLE+5/30" };
static const uint8_t     RADIO_DUTY_N       = 4;
#if defined(TWATCH_S3)
// BLE+5/30: Bluetooth listens all the time, WiFi rests 25 s in every 30.
// Trackers walking past are the catches that cannot wait; WiFi is the
// radio that costs the most to keep on.
static const uint8_t RADIO_DUTY_DEFAULT = 3;
#else
static const uint8_t RADIO_DUTY_DEFAULT = 1;
#endif
static uint8_t  s_radioDutyIx  = RADIO_DUTY_DEFAULT;

// ---- buzzer --------------------------------------------------------------
// Opt in. The one setting here that can make a sound, so it starts off and
// stays off until somebody finds the row. Only the CrowPanel 7 shows it.
static bool     s_buzzer       = false;
// The speaker (sound.h): off until somebody finds the row, MED when they do.
static uint8_t  s_soundMode    = 0;    // 0 OFF, 1 ALERTS, 2 ALL
static uint8_t  s_huntTick     = 2;    // HUNT's tick: 0 off, 1 on, 2 never touched
#if defined(WIO_TRACKER_L2_PRO)
static constexpr uint8_t DEFAULT_SOUND_VOLUME = 85;
#else
static constexpr uint8_t DEFAULT_SOUND_VOLUME = 25;
#endif
static uint8_t  s_soundVol     = DEFAULT_SOUND_VOLUME;
// The rest of the SOUND page, on the boards that have it (and the emulator).
#if SQW_SPEAKER || !defined(ESP32)
#define SOUND_PAGE 1
static uint8_t  s_sndPick[SoundKit::EV_COUNT];
static uint8_t  s_sndOften     = SoundKit::CALM;
#endif

// ---- LoRa -----------------------------------------------------------------
// SURVEY by default: the detector posture, everything in the band. FOCUS is
// the sysop's, set from the LORA screen or the console.
static uint8_t  s_loraMode     = 2;
static uint8_t  s_loraFocus    = 0;
static uint8_t  s_loraRegion   = 0;   // AUTO
static uint8_t  s_loraListen   = 3;   // BOTH
static uint8_t  s_loraTx       = 0;   // LORA TX: 0 off, else dBm
// The online lookups, all four OFF. See Settings::loraLookups() for why the
// default is the opposite of the update check's.
static bool     s_loraLookups  = false;
static bool     s_loraLkCall   = false;
static bool     s_loraLkOgn    = false;
static bool     s_loraLkFeed   = false;
// The LORA SETTINGS page's: the name on the air, the NodeInfo switch, and how
// detection behaves around the LoRa pages. See settings.h.
static char     s_loraName[Lora::MyName::NAME_LEN + 1]   = { 0 };
static char     s_loraShort[Lora::MyName::SHORT_LEN + 1] = { 0 };
static bool     s_loraAnnounce = true;
static uint8_t  s_loraDetect   = 0;   // ON
static bool     s_loraAlerts   = true;
static uint8_t  s_loraHops     = 3;
static bool     s_loraMsgSnd   = true;
static bool     s_loraSaveCh   = true;
static uint8_t  s_loraLook     = 0;   // FANCY
static char     s_loraMtPre[16] = { 0 };   // "" = LongFast
static char     s_loraCustom[32] = { 0 };  // "" = CUSTOM off
static char     s_loraTxCh[2][24] = { { 0 }, { 0 } };   // [0] Meshtastic, [1] MeshCore; "" = default

// ---- status light --------------------------------------------------------
static bool    s_lightOn     = true;
static bool    s_lightAlerts = true;
static bool    s_lightMsgs   = true;
static uint8_t s_lightBright = 4;    // of 7
static bool    s_remoteUpdate = false;
static bool    s_phraseShown  = true;
static bool    s_updateCheck  = true;
static bool    s_sdSave       = true;
static uint8_t s_timeZone     = 10;   // UTC in Clock's table
static bool    s_tzChosen     = false;
static const char* const TEXT_SPEED_NAMES[] = { "NORMAL", "SLOW", "SLOWER" };
static uint8_t s_textSpeed = 0;


// Every getter reports the STOCK value when the master switch is off, so
// the rest of the firmware never has to ask twice: one call tells it both
// whether the feature is on and what to do.
bool     powerSaver()       { return s_powerSaver; }
#if defined(TWATCH_S3)
// On the watch the screen times out POWER SAVER or not: a screen left on is
// never what a wrist wants. The two exceptions are the cable (main.cpp
// keeps it lit on USB) and NEVER, kept as the deliberate override.
uint16_t screenTimeoutSec() { return SCREEN_TIMEOUTS[s_scrTimeoutIx]; }
#else
uint16_t screenTimeoutSec() { return s_powerSaver ? SCREEN_TIMEOUTS[s_scrTimeoutIx] : 0; }
#endif
uint8_t  dimLevel()         { return s_dimLevel; }
uint8_t  idleFps()          { return s_powerSaver ? IDLE_FPS[s_idleFpsIx] : 0; }
uint16_t idleAfterSec()     { return IDLE_AFTER[s_idleAfterIx]; }
uint16_t cpuMhz()           { return s_powerSaver ? CPU_MHZ[s_cpuIx] : 240; }
bool     wakeOnAlert()      { return s_wakeOnAlert; }
bool     quietTrackers()    { return s_quietTrack; }
bool     privacyMode()      { return s_privacy; }
bool     sensing()          { return s_sensing; }
uint8_t  sensePage()        { return s_sensePage; }
bool     extScreen()        { return s_extScreen; }
bool     watchPlus()        { return s_watchPlus; }
bool     buzz()             { return s_buzzMode != 0; }
// Only while POWER SAVER is on. Either RADIO DUTY row (the Power screen,
// or WATCH in settings) picks the mode; neither turns the saver on.
uint8_t  radioDuty()        { return s_powerSaver ? s_radioDutyIx : 0; }
uint8_t  radioDutyRaw()     { return s_radioDutyIx; }
const char* radioDutyName(uint8_t ix) { return RADIO_DUTY_NAMES[ix < RADIO_DUTY_N ? ix : 0]; }
void cycleRadioDuty() {
    s_radioDutyIx = (uint8_t)((s_radioDutyIx + 1) % RADIO_DUTY_N);
    s_prefs.putUChar("pwrRadio", s_radioDutyIx);
}

uint16_t screenTimeoutSecRaw() { return SCREEN_TIMEOUTS[s_scrTimeoutIx]; }
uint8_t  idleFpsRaw()          { return IDLE_FPS[s_idleFpsIx]; }
uint16_t cpuMhzRaw()           { return CPU_MHZ[s_cpuIx]; }
uint8_t  bleListen()           { return s_powerSaver ? BLE_LISTEN[s_bleIx] : 75; }
uint8_t  bleListenRaw()        { return BLE_LISTEN[s_bleIx]; }
void cycleBleListen() {
    s_bleIx = (uint8_t)((s_bleIx + 1) % 3);
    s_prefs.putUChar("bleWin", s_bleIx);
}
uint16_t idleCpuMhz()          { return s_powerSaver ? IDLE_CPU[s_idleCpuIx] : 240; }
uint16_t idleCpuMhzRaw()       { return IDLE_CPU[s_idleCpuIx]; }
void cycleIdleCpu() {
    s_idleCpuIx = (uint8_t)((s_idleCpuIx + 1) % 3);
    s_prefs.putUChar("idleCpu", s_idleCpuIx);
}

#if SQW_WIFI_5G
bool wifi5()           { return s_wifi5; }
void setWifi5(bool on) { s_wifi5 = on; s_prefs.putBool("wifi5", on); }
#endif
void togglePowerSaver() {
    s_powerSaver = !s_powerSaver;
    s_prefs.putBool("pwrOn", s_powerSaver);
}
void cycleScreenTimeout() {
    s_scrTimeoutIx = (uint8_t)((s_scrTimeoutIx + 1) % SCREEN_TIMEOUTS_N);
    s_prefs.putUChar("pwrScrnT", s_scrTimeoutIx);
}
void adjustDimLevel(int8_t delta) {
    int v = (int)s_dimLevel + delta;
    if (v < 0)   v = 0;
    if (v > 128) v = 128;          // past half brightness it is not dim any more
    s_dimLevel = (uint8_t)v;
    s_prefs.putUChar("pwrDim", s_dimLevel);
}
void cycleIdleFps() {
    s_idleFpsIx = (uint8_t)((s_idleFpsIx + 1) % IDLE_FPS_N);
    s_prefs.putUChar("pwrFps", s_idleFpsIx);
}
void cycleIdleAfter() {
    s_idleAfterIx = (uint8_t)((s_idleAfterIx + 1) % IDLE_AFTER_N);
    s_prefs.putUChar("pwrIdleT", s_idleAfterIx);
}
void cycleCpuMhz() {
    s_cpuIx = (uint8_t)((s_cpuIx + 1) % CPU_MHZ_N);
    s_prefs.putUChar("pwrCpu", s_cpuIx);
}

uint8_t buzzStrength() { return s_buzzMode == 0 ? 0 : (uint8_t)(3 - s_buzzMode); }
const char* buzzModeName() {
    static const char* const N[] = { "OFF", "HIGH", "MED", "LOW" };
    return N[s_buzzMode < 4 ? s_buzzMode : 2];
}
void cycleBuzz() {
    s_buzzMode = (uint8_t)((s_buzzMode + 1) % 4);
    s_prefs.putUChar("buzzMode", s_buzzMode);
}
void noteRunMinutes(uint16_t boot, uint16_t minutes) {
    if (s_runs[0].boot == boot) {
        if (s_runs[0].minutes == minutes) return;
    } else {
        memmove(&s_runs[1], &s_runs[0], sizeof(RunEntry) * (RUNS_N - 1));
        s_runs[0].boot = boot;
    }
    s_runs[0].minutes = minutes;
    s_prefs.putBytes("runs", s_runs, sizeof s_runs);
}
uint8_t runHistory(uint16_t* boots, uint16_t* minutes, uint8_t cap) {
    uint8_t n = 0;
    for (uint8_t i = 0; i < RUNS_N && n < cap; i++) {
        if (!s_runs[i].boot) break;
        boots[n] = s_runs[i].boot; minutes[n] = s_runs[i].minutes; n++;
    }
    return n;
}
void toggleExtScreen() {
    s_extScreen = !s_extScreen;
    s_prefs.putBool("extscr", s_extScreen);
}
void togglePrivacyMode() {
    s_privacy = !s_privacy;
    s_prefs.putBool("privacy", s_privacy);
}
void setSensing(bool on) {
    s_sensing = on;
    s_prefs.putBool("sensing", s_sensing);
}
void setSensePage(uint8_t p) {
    if (p == s_sensePage) return;
    s_sensePage = p;
    s_prefs.putUChar("sensePg", p);
}
void toggleQuietTrackers() {
    s_quietTrack = !s_quietTrack;
    s_prefs.putBool("qTrack", s_quietTrack);
}
void setWatchPlus() {
    if (s_watchPlus) return;
    s_watchPlus = true;
    s_prefs.putBool("wPlus", true);
}
void toggleWakeOnAlert() {
    s_wakeOnAlert = !s_wakeOnAlert;
    s_prefs.putBool("pwrWake", s_wakeOnAlert);
}
bool buzzerOn()     { return s_buzzer; }
void toggleBuzzer() { s_buzzer = !s_buzzer; s_prefs.putBool("buzzer", s_buzzer); }
uint8_t soundMode() { return s_soundMode; }
// Until it has been switched once it goes along with the board: on where the
// board is allowed to make a noise at all.
bool huntTick() {
    if (s_huntTick < 2) return s_huntTick != 0;
#if defined(TWATCH_S3)
    return s_buzzMode != 0;
#else
    return s_soundMode != 0;
#endif
}
static uint16_t s_huntBest = 0;
void toggleHuntTick() { s_huntTick = huntTick() ? 0 : 1; s_prefs.putUChar("huntTick", s_huntTick); }
const char* soundModeName() {
    static const char* const N[] = { "OFF", "ALERTS", "ALL" };
    return N[s_soundMode < 3 ? s_soundMode : 0];
}
void cycleSoundMode() { s_soundMode = (uint8_t)((s_soundMode + 1) % 3); s_prefs.putUChar("sndMode", s_soundMode); }
uint8_t soundVolume() { return s_soundVol; }
void adjustSoundVolume(int8_t delta) {
    int16_t v = (int16_t)s_soundVol + delta;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    s_soundVol = (uint8_t)v;
    s_prefs.putUChar("sndLvl", s_soundVol);
}
#if defined(SOUND_PAGE)
static void saveSoundPicks() { s_prefs.putBytes("sndPick", s_sndPick, sizeof s_sndPick); }
uint8_t soundPick(uint8_t ev) { return ev < SoundKit::EV_COUNT ? s_sndPick[ev] : SoundKit::PICK_OFF; }
void cycleSoundPick(uint8_t ev) {
    if (ev >= SoundKit::EV_COUNT) return;
    uint8_t& p = s_sndPick[ev];
    p = p == SoundKit::PICK_OFF ? 0 : p + 1 < SoundKit::SET_COUNT ? (uint8_t)(p + 1) : SoundKit::PICK_OFF;
    saveSoundPicks();
}
uint8_t soundSet() {
    for (uint8_t i = 1; i < SoundKit::EV_COUNT; i++) if (s_sndPick[i] != s_sndPick[0]) return SOUND_MIX;
    return s_sndPick[0];
}
const char* soundSetName() { const uint8_t s = soundSet(); return s == SOUND_MIX ? "MY MIX" : SoundKit::setName(s); }
void setSoundSet(uint8_t set) { memset(s_sndPick, set, sizeof s_sndPick); saveSoundPicks(); }
void cycleSoundSet() { const uint8_t s = soundSet(); setSoundSet(s + 1 < SoundKit::SET_COUNT ? (uint8_t)(s + 1) : 0); }
uint8_t soundOften() { return s_sndOften; }
const char* soundOftenName() {
    static const char* const N[] = { "CALM", "RARE", "EVERY ONE" };
    return N[s_sndOften < SoundKit::OFTEN_COUNT ? s_sndOften : 0];
}
void cycleSoundOften() { s_sndOften = (uint8_t)((s_sndOften + 1) % SoundKit::OFTEN_COUNT); s_prefs.putUChar("sndOften", s_sndOften); }
#endif
uint8_t loraMode()  { return s_loraMode; }
void cycleLoraMode() { s_loraMode = (uint8_t)((s_loraMode + 1) % 3); s_prefs.putUChar("loraMode", s_loraMode); }
uint8_t loraListen() { return s_loraListen; }
// BOTH, MESHTASTIC, MESHCORE, LORAWAN, OFF, and round. 0-3 are a bit each
// for the two meshes, which the LORA page reads as such; 4 is neither of
// them: the radio parked on LoRaWAN's downlink channel, where the meshes are
// not heard and the LORAWAN detection is.
void cycleLoraListen() {
    static const uint8_t NEXT[5] = { 3, 2, 4, 1, 0 };
    s_loraListen = NEXT[s_loraListen <= 4 ? s_loraListen : 0];
    s_prefs.putUChar("loraLstn", s_loraListen);
}
void setLoraListen(uint8_t v) { s_loraListen = v > 4 ? 3 : v; s_prefs.putUChar("loraLstn", s_loraListen); }
const char* loraListenName() {
    static const char* const N[5] = { "OFF", "MESHTASTIC", "MESHCORE", "BOTH", "LORAWAN" };
    return N[s_loraListen <= 4 ? s_loraListen : 3];
}
uint8_t loraTxDbm() {
#if defined(WIO_TRACKER_L2_PRO)
    if (Lora::region() == Lora::REGION_EU && s_loraTx > 14) return 14;
#endif
    return s_loraTx;
}
void cycleLoraTx() {
    const uint8_t current = loraTxDbm();
    s_loraTx = current == 0 ? 10 : current == 10 ? 20 : current == 20 ? 22 : 0;
    s_prefs.putUChar("loraTx", s_loraTx);
}
const char* loraTxName() {
    const uint8_t dbm = loraTxDbm();
    switch (dbm) {
        case 0: return "OFF";
        case 10: return "10 dBm";
#if defined(WIO_TRACKER_L2_PRO)
        case 14: return "14 dBm";
#endif
        case 20: return "20 dBm";
        default: return "22 dBm";
    }
}
uint8_t loraRegion() { return s_loraRegion; }
void setLoraRegion(uint8_t r) { s_loraRegion = r > 3 ? 0 : r; s_prefs.putUChar("loraRgn", s_loraRegion); }   // 0 AUTO, 1 EU, 2 US, 3 AU
uint8_t loraFocus() { return s_loraFocus; }
void setLoraFocus(uint8_t ix) { s_loraFocus = ix; s_prefs.putUChar("loraFocus", ix); }
// Keys: 8, 9, 9 and 9 characters, inside NVS's limit of 15, and none of them is
// a prefix of "loraChans" -- which matters, because that entry holds the whole
// channel list and is the one thing in this namespace that must not be
// shadowed by a near-miss key.
bool loraLookups()       { return s_loraLookups; }
void toggleLoraLookups() { s_loraLookups = !s_loraLookups; s_prefs.putBool("loraLkup", s_loraLookups); }
bool loraLookupCall()       { return s_loraLkCall; }
void toggleLoraLookupCall() { s_loraLkCall = !s_loraLkCall; s_prefs.putBool("loraLkCal", s_loraLkCall); }
bool loraLookupOgn()       { return s_loraLkOgn; }
void toggleLoraLookupOgn() { s_loraLkOgn = !s_loraLkOgn; s_prefs.putBool("loraLkOgn", s_loraLkOgn); }
bool loraLookupFeed()       { return s_loraLkFeed; }
void toggleLoraLookupFeed() { s_loraLkFeed = !s_loraLkFeed; s_prefs.putBool("loraLkMcF", s_loraLkFeed); }

// Keys 8, 9, 8, 7 and 8 characters; none begins "loraChans". An empty name
// removes its key rather than storing "": the default is the absence.
const char* loraName() { return s_loraName; }
void setLoraName(const char* n) {
    snprintf(s_loraName, sizeof s_loraName, "%s", n ? n : "");
    Lora::MyName::clean(s_loraName, Lora::MyName::NAME_LEN);
    if (s_loraName[0]) s_prefs.putString("loraName", s_loraName);
    else               s_prefs.remove("loraName");
}
const char* loraShortName() { return s_loraShort; }
void setLoraShortName(const char* n) {
    snprintf(s_loraShort, sizeof s_loraShort, "%s", n ? n : "");
    Lora::MyName::clean(s_loraShort, Lora::MyName::SHORT_LEN);
    if (s_loraShort[0]) s_prefs.putString("loraShort", s_loraShort);
    else                s_prefs.remove("loraShort");
}
bool loraAnnounce()       { return s_loraAnnounce; }
void toggleLoraAnnounce() { s_loraAnnounce = !s_loraAnnounce; s_prefs.putBool("loraAnnc", s_loraAnnounce); }
uint8_t loraDetect() { return s_loraDetect; }
void cycleLoraDetect() { s_loraDetect = (uint8_t)((s_loraDetect + 1) % 3); s_prefs.putUChar("loraDet", s_loraDetect); }
const char* loraDetectName() {
    static const char* const N[3] = { "ON", "OFF ON LORA PAGE", "OFF" };
    return N[s_loraDetect < 3 ? s_loraDetect : 0];
}
bool loraAlerts()       { return s_loraAlerts; }
void toggleLoraAlerts() { s_loraAlerts = !s_loraAlerts; s_prefs.putBool("loraAlrt", s_loraAlerts); }
uint8_t loraHops() { return s_loraHops; }
void cycleLoraHops() { s_loraHops = (uint8_t)(s_loraHops >= 7 ? 1 : s_loraHops + 1); s_prefs.putUChar("loraHops", s_loraHops); }
bool loraMsgSound()       { return s_loraMsgSnd; }
void toggleLoraMsgSound() { s_loraMsgSnd = !s_loraMsgSnd; s_prefs.putBool("loraMsgSnd", s_loraMsgSnd); }
uint8_t loraLook() { return s_loraLook; }
void cycleLoraLook() { s_loraLook = (uint8_t)((s_loraLook + 1) % 4); s_prefs.putUChar("loraLook", s_loraLook); }
const char* loraLookName() {
    static const char* const N[4] = { "FANCY", "CALM", "PLAIN", "CHATS" };
    return N[s_loraLook < 4 ? s_loraLook : 0];
}
bool loraSaveChats()       { return s_loraSaveCh; }
void toggleLoraSaveChats() { s_loraSaveCh = !s_loraSaveCh; s_prefs.putBool("loraSaveCh", s_loraSaveCh); }
const char* loraCustom() { return s_loraCustom; }
void setLoraCustom(const char* line) {
    snprintf(s_loraCustom, sizeof s_loraCustom, "%s", line ? line : "");
    if (s_loraCustom[0]) s_prefs.putString("loraCustom", s_loraCustom);
    else                 s_prefs.remove("loraCustom");
}
const char* loraMtPreset() { return s_loraMtPre; }
void setLoraMtPreset(const char* name) {
    snprintf(s_loraMtPre, sizeof s_loraMtPre, "%s", name ? name : "");
    // LongFast is the default, and the default is the absence of the key.
    if (s_loraMtPre[0] && strcasecmp(s_loraMtPre, "LongFast") != 0) s_prefs.putString("loraMtPre", s_loraMtPre);
    else { s_loraMtPre[0] = '\0'; s_prefs.remove("loraMtPre"); }
}

// Keys 10 characters each, and neither begins "loraChans".
const char* loraTxChan(bool meshcore) { return s_loraTxCh[meshcore ? 1 : 0]; }
void setLoraTxChan(bool meshcore, const char* name) {
    char* s = s_loraTxCh[meshcore ? 1 : 0];
    snprintf(s, sizeof s_loraTxCh[0], "%s", name ? name : "");
    const char* key = meshcore ? "loraTxChMc" : "loraTxChMt";
    if (s[0]) s_prefs.putString(key, s);
    else      s_prefs.remove(key);
}

// The channel list. Bytes in, bytes out: the store does not know or care what
// a MeshCore hashtag is, which is why this pair takes a blob and the record
// format lives with the decoders that write it.
size_t loraChannels(uint8_t* out, size_t cap) {
    if (!out || !cap) return 0;
    // getBytesLength on a missing key is 0, which is exactly the empty list --
    // no separate "has this ever been written" flag needed.
    size_t len = s_prefs.getBytesLength("loraChans");
    if (!len) return 0;
    if (len > cap) len = cap;
    return s_prefs.getBytes("loraChans", out, len);
}

bool setLoraChannels(const uint8_t* rec, size_t n) {
    // Preferences::putBytes returns early on a zero-length value without
    // touching NVS, so writing an empty list would be a silent no-op and the
    // old blob would survive to be restored at the next boot. That exact bug
    // shipped in v1.5.6 through v1.5.19 in IgnoreList::save(); emptying the list has
    // to remove the key instead.
    if (!rec || !n) { s_prefs.remove("loraChans"); return true; }
    return s_prefs.putBytes("loraChans", rec, n) == n;
}

// ---- easter-egg hunt progress ----------------------------------------
// Packed into one NVS entry rather than one each: the store has a few
// hundred entries free and this is not where they should go.



static uint16_t s_fold = 0;   // the Settings screen's folded groups, one bit per RowGroupId
static void loadSerious();
void load() {
    s_prefs.begin("settings", false);
    s_fold       = (uint16_t)s_prefs.getShort("fold", 0);
    s_bigBtn     = s_prefs.getBool("bigbtn", false);
    s_inverted   = s_prefs.getBool("inv", false);
    s_rgbSwapped = s_prefs.getBool("rgbswap", false);
    s_colorChecked = s_prefs.getBool("colorchk", false);
#if defined(TAB5)
    s_tab5Flip    = s_prefs.getBool("t5flip", false);
    s_tab5Checked = s_prefs.getBool("t5chk", false);
#endif
#if SQUACH_MESH
    // Both off unless asked for. See the note in settings.h.
    s_meshDetect   = s_prefs.getBool("meshrx", false);
    s_meshTransmit = s_prefs.getBool("meshtx", false);
    s_meshConsent  = s_prefs.getBool("meshok", false);
    s_phoneQwerty  = s_prefs.getBool("qwerty", false);
    s_messagesOn   = s_prefs.getBool("msgon", false);
    s_meshHeadsUp  = s_prefs.getBool("headsup", true);
#endif
    s_infoPrimerShown = s_prefs.getBool("infoprimer", false);
    s_pocketNoteShown = s_prefs.getBool("pocketnote", false);
    s_rotationLocked = s_prefs.getBool("rotlock", DEFAULT_ROTATION_LOCK);
    s_rotation = s_prefs.getUChar("rot", DEFAULT_ROTATION);
    if (s_rotation > 3) s_rotation = DEFAULT_ROTATION;
#if defined(TDECK_PLUS) || defined(MEOWKIT)
    s_rotation = DEFAULT_ROTATION;   // landscape: the one way the T-Deck (keyboard down) and the MeowKit (controls either side) are held
#endif
    s_deskAlertBig  = s_prefs.getBool("dskabig", false);
    s_deskAlertFull = s_prefs.getBool("dskafull", false);
    for (int i = 0; i < (int)FontKind::COUNT; i++) {
        s_fontStep[i] = s_prefs.getUChar(FONT_KEYS[i], FONT_DEFAULT[i]);
        if (s_fontStep[i] > 4) s_fontStep[i] = FONT_DEFAULT[i];
        s_fontFace[i] = s_prefs.getUChar(FACE_KEYS[i], 0);
        if (s_fontFace[i] > 2) s_fontFace[i] = 0;
    }
    s_clock24Hour   = s_prefs.getBool("clk24", false);
    s_brightness = s_prefs.getUChar("bri", 255);
    if (s_brightness < 32) s_brightness = 32;
    s_autoQuiet  = s_prefs.getUChar("autoquiet", 0);
    if (s_autoQuiet != 0 && s_autoQuiet != 5 && s_autoQuiet != 10) s_autoQuiet = 0;
    s_minConf    = (Confidence)s_prefs.getUChar("conf", (uint8_t)Confidence::LOW_CONF);
    if ((uint8_t)s_minConf > (uint8_t)Confidence::HIGH_CONF) s_minConf = Confidence::LOW_CONF;
    loadSerious();
    s_powerSaver   = s_prefs.getBool("pwrOn", DEFAULT_POWER_SAVER);
#if SQW_WIFI_5G
    s_wifi5        = s_prefs.getBool("wifi5", true);
#endif
#if defined(TWATCH_S3)
    // Once per watch: POWER SAVER on. The default only reaches a watch that
    // never saved the switch, and every watch that went through the bench
    // builds had it saved OFF -- the radios then never rested and a night on
    // the wrist lasted 2.2 hours. After this one pass, OFF sticks as usual.
    if (!s_prefs.getBool("pwrWatch1", false)) {
        s_powerSaver = true;
        s_prefs.putBool("pwrOn", true);
        s_prefs.putBool("pwrWatch1", true);
    }
#endif
    s_scrTimeoutIx = s_prefs.getUChar("pwrScrnT", DEFAULT_SCR_TIMEOUT_IX);
    s_dimLevel     = s_prefs.getUChar("pwrDim", DEFAULT_DIM_LEVEL);
    s_idleFpsIx    = s_prefs.getUChar("pwrFps", 2);
    s_idleAfterIx  = s_prefs.getUChar("pwrIdleT", 1);
    s_cpuIx        = s_prefs.getUChar("pwrCpu", 0);
    s_bleIx        = s_prefs.getUChar("bleWin", BLE_LISTEN_DEFAULT);
    s_idleCpuIx    = s_prefs.getUChar("idleCpu", IDLE_CPU_DEFAULT);
    if (s_bleIx > 2)     s_bleIx = BLE_LISTEN_DEFAULT;
    if (s_idleCpuIx > 2) s_idleCpuIx = IDLE_CPU_DEFAULT;
    s_wakeOnAlert  = s_prefs.getBool("pwrWake", true);
    s_quietTrack   = s_prefs.getBool("qTrack", true);
    s_privacy      = s_prefs.getBool("privacy", false);
    s_sensing      = s_prefs.getBool("sensing", false);
    s_sensePage    = s_prefs.getUChar("sensePg", 0);
    s_extScreen    = s_prefs.getBool("extscr", false);
    if (s_prefs.getBytesLength("runs") == sizeof s_runs) s_prefs.getBytes("runs", s_runs, sizeof s_runs);
    s_watchPlus    = s_prefs.getBool("wPlus", false);
    // The old on/off switch carries over: a watch that had BUZZ off stays off.
    s_buzzMode     = s_prefs.getUChar("buzzMode", s_prefs.getBool("buzz", true) ? 2 : 0);
    if (s_buzzMode > 3) s_buzzMode = 2;
    s_radioDutyIx  = s_prefs.getUChar("pwrRadio", RADIO_DUTY_DEFAULT);
    if (s_radioDutyIx >= RADIO_DUTY_N) s_radioDutyIx = RADIO_DUTY_DEFAULT;
    // The T-Watch's BUZZ (haptics on an alert) already owns "buzz", and with
    // the opposite default, so the CrowPanel's buzzer keeps its own key.
    s_buzzer       = s_prefs.getBool("buzzer", false);
    s_soundMode    = s_prefs.getUChar("sndMode", 0);
    s_huntTick     = s_prefs.getUChar("huntTick", 2);
    s_huntBest     = s_prefs.getUShort("huntBest", 0);
    if (s_soundMode > 2) s_soundMode = 0;
    s_soundVol     = s_prefs.getUChar("sndLvl", DEFAULT_SOUND_VOLUME);
    if (s_soundVol > 100) s_soundVol = DEFAULT_SOUND_VOLUME;
#if defined(SOUND_PAGE)
    s_sndOften     = s_prefs.getUChar("sndOften", SoundKit::CALM);
    if (s_sndOften >= SoundKit::OFTEN_COUNT) s_sndOften = SoundKit::CALM;
    // Read what is there: a release with more events finds a shorter list.
    memset(s_sndPick, SoundKit::SET_DEFAULT, sizeof s_sndPick);
    { const size_t n = s_prefs.getBytesLength("sndPick");
      if (n && n <= sizeof s_sndPick) s_prefs.getBytes("sndPick", s_sndPick, sizeof s_sndPick); }
    for (uint8_t& p : s_sndPick) if (p >= SoundKit::SET_COUNT && p != SoundKit::PICK_OFF) p = SoundKit::SET_DEFAULT;
#endif
    s_loraMode     = s_prefs.getUChar("loraMode", 2);
    if (s_loraMode > 2) s_loraMode = 2;
    s_loraFocus    = s_prefs.getUChar("loraFocus", 0);
    s_loraRegion   = s_prefs.getUChar("loraRgn", 0);
    s_loraListen   = s_prefs.getUChar("loraLstn", 3);
    if (s_loraListen > 4) s_loraListen = 3;
    s_loraTx = s_prefs.getUChar("loraTx", 0);
    if (s_loraTx != 10 && s_loraTx != 20 && s_loraTx != 22) s_loraTx = 0;   // 22 came with #138 and was lost at every restart
    if (s_loraRegion > 3) s_loraRegion = 0;
    // False, every time, unless somebody has said otherwise on this board.
    s_loraLookups  = s_prefs.getBool("loraLkup", false);
    s_loraLkCall   = s_prefs.getBool("loraLkCal", false);
    s_loraLkOgn    = s_prefs.getBool("loraLkOgn", false);
    s_loraLkFeed   = s_prefs.getBool("loraLkMcF", false);
    s_loraName[0] = s_loraShort[0] = '\0';
    if (s_prefs.isKey("loraName"))  s_prefs.getString("loraName", s_loraName, sizeof s_loraName);
    if (s_prefs.isKey("loraShort")) s_prefs.getString("loraShort", s_loraShort, sizeof s_loraShort);
    Lora::MyName::clean(s_loraName, Lora::MyName::NAME_LEN);
    Lora::MyName::clean(s_loraShort, Lora::MyName::SHORT_LEN);
    s_loraAnnounce = s_prefs.getBool("loraAnnc", true);
    s_loraDetect   = s_prefs.getUChar("loraDet", 0);
    if (s_loraDetect > 2) s_loraDetect = 0;
    s_loraAlerts   = s_prefs.getBool("loraAlrt", true);
    s_loraHops     = s_prefs.getUChar("loraHops", 3);
    if (s_loraHops < 1 || s_loraHops > 7) s_loraHops = 3;
    s_loraMsgSnd   = s_prefs.getBool("loraMsgSnd", true);
    s_loraSaveCh   = s_prefs.getBool("loraSaveCh", true);
    s_loraLook     = s_prefs.getUChar("loraLook", 0);
    if (s_loraLook > 3) s_loraLook = 0;
    s_loraMtPre[0] = '\0';
    if (s_prefs.isKey("loraMtPre")) s_prefs.getString("loraMtPre", s_loraMtPre, sizeof s_loraMtPre);
    s_loraCustom[0] = '\0';
    if (s_prefs.isKey("loraCustom")) s_prefs.getString("loraCustom", s_loraCustom, sizeof s_loraCustom);
    s_loraTxCh[0][0] = s_loraTxCh[1][0] = '\0';
    if (s_prefs.isKey("loraTxChMt")) s_prefs.getString("loraTxChMt", s_loraTxCh[0], sizeof s_loraTxCh[0]);
    if (s_prefs.isKey("loraTxChMc")) s_prefs.getString("loraTxChMc", s_loraTxCh[1], sizeof s_loraTxCh[1]);
    s_lightOn      = s_prefs.getBool("ltOn", true);
    s_lightAlerts  = s_prefs.getBool("ltAlert", true);
    s_lightMsgs    = s_prefs.getBool("ltMsg", true);
    s_textSpeed    = s_prefs.getUChar("txtspd", 0);
    if (s_textSpeed > 2) s_textSpeed = 0;
    // Seven steps since v1.25: two dimmer ones went in under the old five,
    // under a new key. A board that saved one of the five keeps its level
    // (old 1..5 is new 3..7) instead of dropping two rungs.
    if (s_prefs.isKey("ltBri7")) s_lightBright = s_prefs.getUChar("ltBri7", 4);
    else                         s_lightBright = (uint8_t)(s_prefs.getUChar("ltBright", 2) + 2);
    // On by default since v1.7.7: a squad member can only ever make this board
    // install a signed release newer than the one it runs, with a countdown
    // and SKIP, and the trust is the phrase they already hold. Off is for
    // anyone who wants it.
    s_remoteUpdate = s_prefs.getBool("rmtUpd", true);
    s_phraseShown  = s_prefs.getBool("phrShow", true);
    s_updateCheck  = s_prefs.getBool("updChk", true);
    s_sdSave       = s_prefs.getBool("sdsave", true);
    s_timeZone     = s_prefs.getUChar("tz", 10);
    s_tzChosen     = s_prefs.getBool("tzSet", false);
    if (s_timeZone >= Clock::zoneCount()) s_timeZone = 10;
    Clock::applyZone(s_timeZone);
    if (s_lightBright < 1 || s_lightBright > 7) s_lightBright = 4;
    // A saved index from a build with more steps than this one must not walk
    // off the end of the table.
    if (s_scrTimeoutIx >= SCREEN_TIMEOUTS_N) s_scrTimeoutIx = DEFAULT_SCR_TIMEOUT_IX;
    if (s_idleFpsIx    >= IDLE_FPS_N)        s_idleFpsIx    = 2;
    if (s_idleAfterIx  >= IDLE_AFTER_N)      s_idleAfterIx  = 1;
    if (s_cpuIx        >= CPU_MHZ_N)         s_cpuIx        = 0;
    if (s_dimLevel     > 128)                s_dimLevel     = 16;

    // Every real type defaults ON except the ones in DEFAULT_OFF below.
    uint32_t allTypesOn = 0;
    for (uint8_t t = 1; t < (uint8_t)DetectionType::COUNT; t++) allTypesOn |= (1u << t);
    allTypesOn &= ~DEFAULT_OFF;
    s_typeMask = s_prefs.getUInt("typemask", allTypesOn);
    s_recorders = s_prefs.getBool("recorders", true);
    // A mask saved by an older build only has bits for the types that
    // existed then, so every type added since would come back OFF for
    // anyone who had ever touched the TYPE FILTER screen -- a new
    // detection silently disabled on upgrade, which is the worst way
    // for it to fail. "typecount" records how many types the saved mask
    // was written against; anything above that is a type the user has
    // never had the chance to express an opinion about, so it defaults
    // on like it would for a fresh install.

    uint8_t savedCount = (uint8_t)s_prefs.getUInt("typecount", 0);
    if (savedCount && savedCount < (uint8_t)DetectionType::COUNT) {
        for (uint8_t t = savedCount; t < (uint8_t)DetectionType::COUNT; t++) {
            if (DEFAULT_OFF & (1u << t)) continue;   // arrives off, like a fresh install
            s_typeMask |= (1u << t);
        }
        s_prefs.putUInt("typemask", s_typeMask);
        s_prefs.putUInt("typecount", (uint32_t)DetectionType::COUNT);
    }

    Serious::palette();
}


// Which Settings groups are folded to their strip (ui_settings.cpp), one bit
// per RowGroupId; and the defaults the dots there compare against, which
// live in this file's board-specific constants.
uint16_t foldMask() { return s_fold; }
void setFoldMask(uint16_t m) {
    if (m == s_fold) return;
    s_fold = m;
    s_prefs.putShort("fold", (int16_t)m);
}
bool    defaultRotationLock() { return DEFAULT_ROTATION_LOCK; }

bool bigButtons()       { return s_bigBtn; }
void toggleBigButtons() { s_bigBtn = !s_bigBtn; s_prefs.putBool("bigbtn", s_bigBtn); }
void rehearse(bool on)  { DryPrefs::dry() = on; }


void deskActive(bool on) {
    s_deskActive = on;
    // Written only on a change: this is called every time CLEAR is entered.
    if (s_prefs.getBool("deskOn", false) != on) s_prefs.putBool("deskOn", on);
}
bool deskWanted() { return s_prefs.getBool("deskOn", false); }
bool        deskAlertBig()      { return s_deskAlertBig; }
bool        deskAlertFull()     { return s_deskAlertFull; }
// CARD -> BIG CARD -> FULL SCREEN -> CARD, kept as the two switches.
void        cycleDeskAlert() {
    if (s_deskAlertFull)     { s_deskAlertFull = false; s_deskAlertBig = false; }
    else if (s_deskAlertBig) { s_deskAlertFull = true; }
    else                     { s_deskAlertBig = true; }
    s_prefs.putBool("dskafull", s_deskAlertFull);
    s_prefs.putBool("dskabig", s_deskAlertBig);
}
const char* deskAlertName() { return s_deskAlertFull ? "FULL SCREEN" : s_deskAlertBig ? "BIG CARD" : "CARD"; }
bool        clock24Hour() { return s_clock24Hour; }
void        toggleClock24Hour() { s_clock24Hour = !s_clock24Hour; s_prefs.putBool("clk24", s_clock24Hour); }





bool inverted() { return s_inverted; }

void toggleInvert() {
    s_inverted = !s_inverted;
    s_prefs.putBool("inv", s_inverted);
}

bool rgbSwapped() { return s_rgbSwapped; }

void toggleRgbSwap() {
    s_rgbSwapped = !s_rgbSwapped;
    s_prefs.putBool("rgbswap", s_rgbSwapped);
}

bool colorChecked() { return s_colorChecked; }

void markColorChecked() {
    s_colorChecked = true;
    s_prefs.putBool("colorchk", true);
}

#if defined(TAB5)
bool tab5Flip() { return s_tab5Flip; }
void setTab5Flip(bool on) { s_tab5Flip = on; s_prefs.putBool("t5flip", on); }
bool tab5Checked() { return s_tab5Checked; }
void markTab5Checked() { s_tab5Checked = true; s_prefs.putBool("t5chk", true); }
void resetTab5Check() {
    s_tab5Checked = false; s_prefs.putBool("t5chk", false);
    s_tab5Flip = false;    s_prefs.putBool("t5flip", false);
}
#endif

bool infoPrimerShown() { return s_infoPrimerShown; }

void markInfoPrimerShown() {
    s_infoPrimerShown = true;
    s_prefs.putBool("infoprimer", true);
}

bool pocketNoteShown() { return s_pocketNoteShown; }


void markPocketNoteShown() {
    s_pocketNoteShown = true;
    s_prefs.putBool("pocketnote", true);
}



uint8_t fontStep(FontKind k) { return (uint8_t)k < (uint8_t)FontKind::COUNT ? s_fontStep[(int)k] : 1; }
uint8_t fontFace(FontKind k) { return (uint8_t)k < (uint8_t)FontKind::COUNT ? s_fontFace[(int)k] : 0; }
void setFontFace(FontKind k, uint8_t face) {
    if ((uint8_t)k >= (uint8_t)FontKind::COUNT || face > 2 || s_fontFace[(int)k] == face) return;
    s_fontFace[(int)k] = face;
    s_prefs.putUChar(FACE_KEYS[(int)k], face);
}
void setFontStep(FontKind k, uint8_t step) {
    if ((uint8_t)k >= (uint8_t)FontKind::COUNT || step > 4 || s_fontStep[(int)k] == step) return;
    s_fontStep[(int)k] = step;
    s_prefs.putUChar(FONT_KEYS[(int)k], step);
}






bool rotationLocked() { return s_rotationLocked; }

void toggleRotationLock() {
    s_rotationLocked = !s_rotationLocked;
    s_prefs.putBool("rotlock", s_rotationLocked);
}

uint8_t rotation() { return s_rotation; }

void saveRotation(uint8_t r) {
    s_rotation = r;
    s_prefs.putUChar("rot", r);
}



bool        lightOn()         { return s_lightOn; }
bool        lightAlerts()     { return s_lightAlerts; }
bool        lightMessages()   { return s_lightMsgs; }
uint8_t     lightBrightness() { return s_lightBright; }
void toggleLight()         { s_lightOn = !s_lightOn;         s_prefs.putBool("ltOn", s_lightOn); }
void toggleLightAlerts()   { s_lightAlerts = !s_lightAlerts; s_prefs.putBool("ltAlert", s_lightAlerts); }
void toggleLightMessages() { s_lightMsgs = !s_lightMsgs;     s_prefs.putBool("ltMsg", s_lightMsgs); }
uint8_t     textSpeed()     { return s_textSpeed; }
const char* textSpeedName() { return TEXT_SPEED_NAMES[s_textSpeed]; }
void        cycleTextSpeed(){ s_textSpeed = (uint8_t)((s_textSpeed + 1) % 3); s_prefs.putUChar("txtspd", s_textSpeed); }
uint32_t    readingMs(uint32_t ms) { return ms + ms * s_textSpeed / 2; }
void cycleLightBrightness() { s_lightBright = (uint8_t)(s_lightBright % 7 + 1);          s_prefs.putUChar("ltBri7", s_lightBright); }
bool remoteUpdate()         { return s_remoteUpdate; }
void toggleRemoteUpdate()   { s_remoteUpdate = !s_remoteUpdate; s_prefs.putBool("rmtUpd", s_remoteUpdate); }
bool phraseShown()          { return s_phraseShown; }
void togglePhraseShown()    { s_phraseShown = !s_phraseShown; s_prefs.putBool("phrShow", s_phraseShown); }
bool updateCheck()          { return s_updateCheck; }
void toggleUpdateCheck()    { s_updateCheck = !s_updateCheck; s_prefs.putBool("updChk", s_updateCheck); }
bool sdSave()               { return s_sdSave; }
void toggleSdSave()         { s_sdSave = !s_sdSave; s_prefs.putBool("sdsave", s_sdSave); }
uint8_t     timeZone()      { return s_timeZone; }
const char* timeZoneName()  { return Clock::zoneName(s_timeZone); }
bool        timeZoneChosen(){ return s_tzChosen; }
void markTimeZoneChosen() {
    if (!s_tzChosen) { s_tzChosen = true; s_prefs.putBool("tzSet", true); }
}
#if defined(SQW_DEVTOOLS)
void unmarkTimeZoneChosen() { s_tzChosen = false; s_prefs.putBool("tzSet", false); }
#endif
void setTimeZone(uint8_t i) {
    if (i >= Clock::zoneCount()) return;
    s_timeZone = i;
    s_prefs.putUChar("tz", s_timeZone);
    markTimeZoneChosen();
    Clock::applyZone(s_timeZone);
}
// The arrows on the card and the SYSTEM row step without marking the zone
// chosen: only THIS IS RIGHT, the row's own tap, or the flasher does that.
void cycleTimeZone()     { stepTimeZone(1); markTimeZoneChosen(); }
void stepTimeZone(int dir) {
    s_timeZone = Clock::zoneStep(s_timeZone, dir);
    s_prefs.putUChar("tz", s_timeZone);
    Clock::applyZone(s_timeZone);
}

static uint8_t s_seriousLook = 0;
static bool    s_seriousLog = false;
bool seriousLog()       { return s_seriousLog; }
void setSeriousLog(bool on) { if (s_seriousLog != on) s_prefs.putBool("serlog", on); s_seriousLog = on; }
#if defined(SQW_SMALL)
bool buttonHint() {
    const uint8_t n = s_prefs.getUChar("btnhint", 0);
    if (n >= 8) return false;
    s_prefs.putUChar("btnhint", (uint8_t)(n + 1));
    return true;
}
#endif
bool seriousToured()    { return s_prefs.getBool("sertour", false); }
void markSeriousToured() { s_prefs.putBool("sertour", true); }
uint8_t seriousLook()   { return s_seriousLook; }
const char* seriousLookLabel() { static const char* const N[] = { "FIELD", "NIGHT RED", "DAYLIGHT" }; return N[s_seriousLook]; }
void stepSeriousLook() { s_seriousLook = (uint8_t)((s_seriousLook + 1) % 3); s_prefs.putUChar("serlook", s_seriousLook); }
static void loadSerious() {
    s_seriousLook = s_prefs.getUChar("serlook", 0); if (s_seriousLook > 2) s_seriousLook = 0;
    s_seriousLog = s_prefs.getBool("serlog", false);
}
uint8_t brightness() { return s_brightness; }

void adjustBrightness(int8_t delta) {
    int16_t v = (int16_t)s_brightness + delta;
    if (v < 32) v = 32;
    if (v > 255) v = 255;
    s_brightness = (uint8_t)v;
    s_prefs.putUChar("bri", s_brightness);
}

Confidence minConfidence() { return s_minConf; }

// On the watch, POWER SAVER holds AUTO SNOOZE at five at most. Every alert
// lights the screen and buzzes, and a night of two Ring cameras coming back
// every two and a half minutes was about ninety of them: most of a battery.
#if defined(TWATCH_S3)
static bool autoQuietForced() { return s_powerSaver && (s_autoQuiet == 0 || s_autoQuiet > 5); }
uint8_t autoQuietAfter() { return autoQuietForced() ? 5 : s_autoQuiet; }
#else
uint8_t autoQuietAfter() { return s_autoQuiet; }
#endif

const char* autoQuietLabel() {
#if defined(TWATCH_S3)
    if (autoQuietForced()) return "SAVER 5";
#endif
    switch (s_autoQuiet) {
        case 5:  return "AFTER 5";
        case 10: return "AFTER 10";
        default: return "OFF";
    }
}

void cycleAutoQuiet() {
    s_autoQuiet = (s_autoQuiet == 0) ? 5 : (s_autoQuiet == 5 ? 10 : 0);
    s_prefs.putUChar("autoquiet", s_autoQuiet);
}

void cycleMinConfidence() {
    uint8_t next = (uint8_t)s_minConf + 1;
    if (next > (uint8_t)Confidence::HIGH_CONF) next = 0;
    s_minConf = (Confidence)next;
    s_prefs.putUChar("conf", next);
}

const char* minConfidenceLabel() {
    switch (s_minConf) {
        case Confidence::LOW_CONF:  return "ALL";
        case Confidence::MED_CONF:  return "MED+";
        case Confidence::HIGH_CONF: return "HIGH ONLY";
        default:                    return "?";
    }
}


#if SQUACH_MESH
bool meshDetect()   { return s_meshDetect; }
bool meshTransmit() { return s_meshTransmit && s_meshConsent; }
bool meshConsent()  { return s_meshConsent; }
void setMeshConsent(bool v) {
    s_meshConsent = v;
    s_prefs.putBool("meshok", v);
}
const char* meshDetectLabel()   { return s_meshDetect   ? "ON" : "OFF"; }
// Reports what the RADIO is doing, not what the flag holds -- meshTransmit()
// is the same answer the advertiser gets, so the row cannot say ON while
// nothing is going out.
const char* meshTransmitLabel() { return meshTransmit() ? "ON" : "OFF"; }



void cycleMeshDetect()   { s_meshDetect   = !s_meshDetect;   s_prefs.putBool("meshrx", s_meshDetect); }
void cycleMeshTransmit() { s_meshTransmit = !s_meshTransmit; s_prefs.putBool("meshtx", s_meshTransmit); }

const char* meshSummary() {
    // Never bare "ON"/"OFF", and always with the arrow.
    //
    // The row opens a screen, but it looked like a switch: every toggle on
    // that list says ON or OFF, so a row saying ON reads as one you tap to
    // flip. The rows that DO open screens show data instead -- "14/14",
    // "3" -- because a number cannot be mistaken for a toggle state.
    //
    // RX/TX rather than DETECT/SEND for width: "SQUACHMESH" plus
    // "DETECT+SEND" collides with itself on the 240px portrait rotation at
    // this row's size-2 text, which is the same trap already documented on
    // TYPE FILTER and IGNORED.
    if (s_meshDetect && meshTransmit()) return "RX+TX >";
    if (s_meshDetect)                   return "RX >";
    if (meshTransmit())                 return "TX >";
    return "OFF >";
}

bool phoneQwerty() { return s_phoneQwerty; }
void togglePhoneQwerty() {
    s_phoneQwerty = !s_phoneQwerty;
    s_prefs.putBool("qwerty", s_phoneQwerty);
}
bool messagesOn() { return s_messagesOn; }
void toggleMessages() {
    s_messagesOn = !s_messagesOn;
    s_prefs.putBool("msgon", s_messagesOn);
}
bool meshHeadsUp() { return s_meshHeadsUp; }
void toggleMeshHeadsUp() {
    s_meshHeadsUp = !s_meshHeadsUp;
    s_prefs.putBool("headsup", s_meshHeadsUp);
}
#endif



bool typeEnabled(DetectionType t) {
    uint8_t idx = (uint8_t)t;
    if (idx == 0 || idx >= (uint8_t)DetectionType::COUNT) return true;  // UNKNOWN, or out of range -- never gated
    // MY ALERTS has no row in TYPE FILTER: the list is its switch, and an
    // empty list matches nothing.
    if (t == DetectionType::MINE) return true;
    return (s_typeMask & (1u << idx)) != 0;
}

void toggleType(DetectionType t) {
    uint8_t idx = (uint8_t)t;
    if (idx == 0 || idx >= (uint8_t)DetectionType::COUNT || t == DetectionType::MINE) return;
    s_typeMask ^= (1u << idx);
    s_prefs.putUInt("typemask", s_typeMask);
    // Stamped alongside the mask so a later firmware can tell which
    // types this mask was written against -- see load()'s upgrade path.
    s_prefs.putUInt("typecount", (uint32_t)DetectionType::COUNT);
}

bool recordersEnabled() { return s_recorders; }

void toggleRecorders() {
    s_recorders = !s_recorders;
    s_prefs.putBool("recorders", s_recorders);
}

bool typeOffByHand(DetectionType t) { return !typeEnabled(t) && !(DEFAULT_OFF & (1u << (uint8_t)t)); }
uint8_t offByHand() {
    uint8_t n = s_recorders ? 0 : 1;
    for (uint8_t i = 0; i < CATALOGUE_N; i++) if (typeOffByHand(catalogueAt(i))) n++;
    return n;
}
void turnAllBackOn() {
    for (uint8_t i = 0; i < CATALOGUE_N; i++) if (typeOffByHand(catalogueAt(i))) toggleType(catalogueAt(i));
    if (!s_recorders) toggleRecorders();
}

void restoreDefaults() {
    // Forget the saved values and read them again: load() already knows what
    // each one starts as on this board, so there is no second list to drift.
    static const char* const KEYS[] = {
        "bigbtn", "bri", "rotlock", "txtspd",
        "clk24", "dskabig", "dskafull", 
        "autoquiet", "conf", "serlook", "serlog", "privacy", "extscr", "qTrack", "wifi5", "updChk", "sdsave",
        "typemask", "typecount", "recorders",
        "pwrOn", "pwrScrnT", "pwrDim", "pwrFps", "pwrIdleT", "pwrCpu", "pwrWake", "pwrRadio", "bleWin", "idleCpu",
        "buzzMode", "buzz", "buzzer", "sndMode", "sndLvl", "sndOften", "sndPick", "huntTick",
        "ltOn", "ltAlert", "ltMsg", "ltBri7", "ltBright",
    };
    for (const char* k : KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
    for (const char* k : FONT_KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
    for (const char* k : FACE_KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
    load();
}

uint8_t enabledTypeCount() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < CATALOGUE_N; i++) {
        if (s_typeMask & (1u << (uint8_t)catalogueAt(i))) n++;
    }
    return n;
}

}
