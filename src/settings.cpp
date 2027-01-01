// SquachWatch-CYD — persisted user settings implementation
#include "settings.h"
#include "dry_prefs.h"
#include <sound.h>      // <>: the Cardputer Zero has its own, first on its path
#include "sound_kit.h"
#include "alert_skin.h"   // which alert card skins this board carries
#include "lora_myname.h"
#if SQUACH_LORA || defined(WIO_TRACKER_L2_PRO)
#include "lora_profiles.h"
#endif
#include <stdio.h>
#include <strings.h>
#include <string.h>
#include "clock.h"
#include "theme.h"
#include <Preferences.h>

namespace Settings {

static DryPrefs s_prefs;
static uint8_t     s_palette    = 0;
static bool        s_bigBtn     = false;
static uint8_t     s_btnLook = 0;
static Background  s_background = Background::DIGITAL;
static uint16_t    s_mascotPace   = 120;   // PACE: ms between the mascot's steps
static uint8_t     s_mascotTempo  = 70;    // TEMPO: percent on his durations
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
static bool        s_msgTutor     = false;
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
// And on the Waveshare 1.75C: a square canvas on a round panel has no rotation.
#if defined(TWATCH_S3) || defined(CROWPANEL7) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(TAB5) || defined(WS_S3_AMOLED175)
static const bool DEFAULT_ROTATION_LOCK = true;
#else
static const bool DEFAULT_ROTATION_LOCK = false;
#endif
static bool        s_rotationLocked = DEFAULT_ROTATION_LOCK;
static bool        s_aura = true;
static bool        s_star = false;
static bool        s_detXp = true, s_pillWords = false;   // TOP BOXES
static bool        s_lavaLamp = true;
static bool        s_keyLight = false;
static bool        s_seasonal = true;     // SEASONAL: AUTO (the December look) or OFF
static uint16_t    s_seasonAsk = 0;       // the year the HOLIDAY MODE card last asked
// The alert card's window. A skin the S3 boards can afford in glass; the
// ESP32 boards get System 7, which costs nothing to read back.
#if defined(SQW_S3)
static const uint8_t DEFAULT_ALERT_SKIN = 4;   // GLASS
#else
static const uint8_t DEFAULT_ALERT_SKIN = 3;   // SYSTEM 7
#endif
static uint8_t     s_alertSkin = DEFAULT_ALERT_SKIN;
static bool       s_alertAnimate = true;
static bool        s_alertSunset = true;
// Eight is the ceiling because the radio's own squad ring holds eight (see
// SQUAD_N in mesh.cpp). A menu that offered thirty would be offering something
// the hardware cannot hear: the ninth board in the room evicts the first, and
// the screen would still show eight.
static const uint8_t CROWD_MAX = 8;
static uint8_t     s_meshCrowd = 1;   // how many on screen at once, 1..CROWD_MAX; 0 = NONE
static bool        s_deskSquad     = false;   // the squad on the desk clock as well
static uint8_t     s_deskCrowd     = 1;       // the desk's own HOW MANY
static bool        s_deskFullVisit = false;   // one visitor: the whole visit, not a chat
// The screen's starting rotation: landscape on every CYD; the watch reads
// one step round from that with its crown on the right (LilyGo's default).
#if defined(TWATCH_S3)
static const uint8_t DEFAULT_ROTATION = 2;
#elif defined(MEOWKIT)
// Landscape with the joystick on the left is rotation 3 on this panel (the
// maker's own firmware runs it there).
static const uint8_t DEFAULT_ROTATION = 3;
#elif defined(CROWPANEL7) || defined(TAB5) || defined(WS_S3_AMOLED175)
static const uint8_t DEFAULT_ROTATION = 0;   // the panel is landscape as wired (the Tab5: as blitted)
#else
static const uint8_t DEFAULT_ROTATION = 1;
#endif
static uint8_t     s_rotation = DEFAULT_ROTATION;
// OFF / 5 / 10. Stored as the number itself rather than an index, so the
// value in NVS still means something if the choices ever change.
static uint8_t s_autoQuiet = 0;
static bool        s_backgroundLocked = false;
static uint8_t     s_deskBg     = 255;     // 255: not picked yet, follow s_background
static bool        s_deskActive = false;
static uint8_t     s_clockFont     = 0;   // 0 segments, 1 Bangers, 2 flip, 3 tubes
static uint8_t     s_clockSize     = 1;   // 0 small, 1 medium, 2 large, 3 XL
static bool        s_deskAlertFull = false;   // a desk detection opens the full ALERT by itself
static bool        s_deskAlertBig  = false;   // the desk alert: a near full-screen box, not the small card
static uint8_t     s_clockBackdrop = 0;   // 0 plain, 1 rain, 2 snow, 3 toasters, 4 fire, 5 stars, 6 fireflies
static bool        s_clock24Hour   = false;
// FONTS: per kind of text, 0..4 for -2..+2 around the built size (2 is as
// built). Keys fntMenu, fntText, fntBtn, fntBub, fntXp, fntPet. And a face
// per kind, 0 as built, 1 PIXEL, 2 SMOOTH: keys fcMenu .. fcPet.
// What a board starts on before anyone touches FONTS. The Tab5's picks from
// its size lab (2026-10-20): button labels a step bigger and the counter
// tiles a step smaller on its 5" glass, everything else as built.
#if defined(TAB5)
static const uint8_t FONT_DEFAULT[(int)FontKind::COUNT] = { 2, 2, 3, 2, 1, 2, 2 };
#else
static const uint8_t FONT_DEFAULT[(int)FontKind::COUNT] = { 2, 2, 2, 2, 2, 2, 2 };
#endif
static uint8_t     s_fontStep[(int)FontKind::COUNT] = { FONT_DEFAULT[0], FONT_DEFAULT[1], FONT_DEFAULT[2], FONT_DEFAULT[3], FONT_DEFAULT[4], FONT_DEFAULT[5], FONT_DEFAULT[6] };
static uint8_t     s_fontFace[(int)FontKind::COUNT] = { 0, 0, 0, 0, 0, 0, 0 };
static const char* const FONT_KEYS[(int)FontKind::COUNT] = { "fntMenu", "fntText", "fntBtn", "fntBub", "fntXp", "fntPet", "fntTerm" };
static const char* const FACE_KEYS[(int)FontKind::COUNT] = { "fcMenu", "fcText", "fcBtn", "fcBub", "fcXp", "fcPet", "fcTerm" };
static const uint8_t CLOCK_BG_N  = 7;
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
// MEDIUM (85%). Only ever consulted on a board that has never been told
// otherwise -- anyone who has touched the SIZE row has a stored value and
// keeps it, which is why changing this default is safe.
static uint8_t     s_sqSizeIx = 1;
static uint8_t     s_brightness = 255;
static Confidence  s_minConf    = Confidence::LOW_CONF;
static bool        s_boringMode = false;
static bool        s_alleyUnlocked = false;   // ALLEY CAT earned (the deja vu cat)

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
#elif defined(NMTECH28)
static constexpr uint8_t DEFAULT_SOUND_VOLUME = 12;   // its amplifier is louder still
#else
static constexpr uint8_t DEFAULT_SOUND_VOLUME = 25;
#endif
static uint8_t  s_soundVol     = DEFAULT_SOUND_VOLUME;
// The rest of the SOUND page, on the boards that have it (and the emulator).
#if SQW_SPEAKER || !defined(ESP32)
#define SOUND_PAGE 1
static uint8_t  s_sndPick[SoundKit::EV_COUNT];
static uint8_t  s_sndOften     = SoundKit::CALM;
static uint8_t  s_showVol      = DEFAULT_SOUND_VOLUME;
static bool     s_bumpSnd      = false;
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
static uint8_t  s_loraPathHash = 1;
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
static uint8_t s_lightIdle   = 1;    // BREATHE
static uint8_t s_lightColor  = 0;    // THEME on RGB boards; 100% on ZLX
static uint8_t s_lightBright = 4;    // of 7
static bool    s_remoteUpdate = false;
static bool    s_phraseShown  = true;
static bool    s_updateCheck  = true;
static bool    s_sdSave       = true;
static bool    s_newsFeed     = false;   // NEWS FEED: real headlines at boot, off from new
static uint8_t s_timeZone     = 10;   // UTC in Clock's table
static bool    s_tzChosen     = false;
static const char* const LIGHT_IDLE_NAMES[]  = { "OFF", "BREATHE", "SOLID" };
static const char* const TEXT_SPEED_NAMES[] = { "NORMAL", "SLOW", "SLOWER" };
static uint8_t s_textSpeed = 0;
static const char* const BANTER_NAMES[]      = { "IMPORTANT", "LESS", "NORMAL", "MORE" };
static const float       BANTER_SCALE[]      = { 2.5f, 2.5f, 1.0f, 0.5f };
static uint8_t s_banter = 2;   // NORMAL: what every board did before the row existed
// BACKGROUND is stored as 10, after the fixed colours, so the indices saved
// by the first build stay what they were; the cycle below still visits it
// second, next to THEME, which is where it belongs on the screen.
static const char* const LIGHT_COLOR_NAMES[] = { "THEME", "RED", "ORANGE", "YELLOW", "GREEN",
                                                 "CYAN", "BLUE", "PURPLE", "PINK", "WHITE",
                                                 "BACKGROUND", "BLACKLIGHT" };
static const uint8_t LIGHT_COLOR_N = sizeof(LIGHT_COLOR_NAMES) / sizeof(LIGHT_COLOR_NAMES[0]);

const char* backgroundName(Background b) {
    switch (b) {
        case Background::DIGITAL:    return "DIGITAL RAIN";
        case Background::STARFIELD: return "STARFIELD";
        case Background::TOASTERS:  return "FLYING TOASTERS";
        case Background::AQUARIUM:  return "AQUARIUM";
        case Background::TERMINAL:  return "TERMINAL LOG";
        case Background::FIREFLIES: return "FIREFLIES";
        case Background::FIRE:      return "FIRE";
        case Background::SNOWFALL:  return "SNOWFALL";
        case Background::SPECTRUM:  return "THE GIBSON";
        case Background::TUNNEL:    return "WIREFRAME TUNNEL";
        case Background::SYNTHWAVE: return "SYNTHWAVE";
        case Background::BLACK:     return "BLACK";
        case Background::ALLEY:     return "ALLEY CAT";
        default:                    return "?";
    }
}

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
uint16_t huntBest() { return s_huntBest; }
bool huntBest(uint16_t secs) {
    if (!secs || (s_huntBest && secs >= s_huntBest)) return false;
    s_huntBest = secs;
    s_prefs.putUShort("huntBest", secs);
    return true;
}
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
uint8_t showVolume() { return s_showVol; }
void adjustShowVolume(int8_t delta) {
    const int v = (int)s_showVol + delta;
    s_showVol = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    s_prefs.putUChar("sndShow", s_showVol);
}
bool bumperSound() { return s_bumpSnd; }
void toggleBumperSound() { s_bumpSnd = !s_bumpSnd; s_prefs.putBool("sndBump", s_bumpSnd); }
#endif
uint8_t loraMode()  { return s_loraMode; }
void cycleLoraMode() { s_loraMode = (uint8_t)((s_loraMode + 1) % 3); s_prefs.putUChar("loraMode", s_loraMode); }
static bool taiwanRadioPlan() {
#if SQUACH_LORA
    return Lora::region() == Lora::REGION_TW;
#else
    return false;
#endif
}
uint8_t loraListen() {
    return taiwanRadioPlan() && s_loraListen ? 1 : s_loraListen;
}
// BOTH, MESHTASTIC, MESHCORE, LORAWAN, OFF, and round. 0-3 are a bit each
// for the two meshes, which the LORA page reads as such; 4 is neither of
// them: the radio parked on LoRaWAN's downlink channel, where the meshes are
// not heard and the LORAWAN detection is.
void cycleLoraListen() {
    static const uint8_t NEXT[5] = { 3, 2, 4, 1, 0 };
    if (taiwanRadioPlan()) s_loraListen = loraListen() ? 0 : 1;
    else s_loraListen = NEXT[s_loraListen <= 4 ? s_loraListen : 0];
    s_prefs.putUChar("loraLstn", s_loraListen);
}
void setLoraListen(uint8_t v) { s_loraListen = v > 4 ? 3 : v; s_prefs.putUChar("loraLstn", s_loraListen); }
const char* loraListenName() {
    static const char* const N[5] = { "OFF", "MESHTASTIC", "MESHCORE", "BOTH", "LORAWAN" };
    const uint8_t listen = loraListen();
    return N[listen <= 4 ? listen : 3];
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
void setLoraRegion(uint8_t r) { s_loraRegion = r > LORA_REGION_TW ? 0 : r; s_prefs.putUChar("loraRgn", s_loraRegion); }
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
uint8_t loraPathHash() { return s_loraPathHash; }
void cycleLoraPathHash() { s_loraPathHash = (uint8_t)(s_loraPathHash >= 3 ? 1 : s_loraPathHash + 1); s_prefs.putUChar("loraPathHash", s_loraPathHash); }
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
static uint32_t s_hunt = 0;

uint8_t huntProgress(Hunt h) {
    const uint8_t i = (uint8_t)h;
    if (i >= (uint8_t)Hunt::COUNT) return 0;
    return (uint8_t)((s_hunt >> (8 * i)) & 0xFFu);
}

void setHuntProgress(Hunt h, uint8_t v) {
    const uint8_t i = (uint8_t)h;
    if (i >= (uint8_t)Hunt::COUNT) return;
    const uint32_t next = (s_hunt & ~(0xFFu << (8 * i))) | ((uint32_t)v << (8 * i));
    if (next == s_hunt) return;            // nothing changed, nothing written
    s_hunt = next;
    s_prefs.putUInt("hunt", s_hunt);
}

static uint16_t s_fold = 0;   // the Settings screen's folded groups, one bit per RowGroupId
#if SQW_SERIOUS
static void loadSerious();
#endif
void load() {
    s_prefs.begin("settings", false);
    s_fold       = (uint16_t)s_prefs.getShort("fold", 0);
    s_hunt       = s_prefs.getUInt("hunt", 0);
    s_bigBtn     = s_prefs.getBool("bigbtn", false);
    s_btnLook    = s_prefs.getUChar("btnlook", 0);
    if (s_btnLook >= Theme::LOOK_COUNT) s_btnLook = 0;
    s_palette    = (uint8_t)s_prefs.getUChar("pal", 0);
    if (s_palette >= Theme::PALETTE_COUNT) s_palette = 0;
    // SYNTHWAVE is the default a fresh device comes up on -- it is the
    // scene the boot splash already uses, so first power-on flows from
    // the splash into the same sunset instead of switching to something
    // else the moment onboarding ends. Only affects installs with no
    // saved value; anyone who has ever picked a background keeps theirs.
    s_background = (Background)s_prefs.getUChar("bg", (uint8_t)Background::SYNTHWAVE);
    if ((uint8_t)s_background >= BACKGROUND_COUNT) s_background = Background::DIGITAL;
    s_inverted   = s_prefs.getBool("inv", false);
#if defined(WIO_TRACKER_L2_PRO)
    // This board used to start with every colour inverted, and turning INVERT
    // on was the cure. It starts right now, so an INVERT saved before that is
    // let go, once.
    if (!s_prefs.getBool("invok", false)) {
        if (s_inverted) { s_inverted = false; s_prefs.putBool("inv", false); }
        s_prefs.putBool("invok", true);
    }
#endif
    s_rgbSwapped = s_prefs.getBool("rgbswap", false);
    s_colorChecked = s_prefs.getBool("colorchk", false);
#if defined(TAB5)
    s_tab5Flip    = s_prefs.getBool("t5flip", false);
    s_tab5Checked = s_prefs.getBool("t5chk", false);
#endif
    // 120 and 70: chosen by eye on two boards the day the frame rate doubled
    // (2026-09-20), against 62 and 100, and kept.
    s_mascotPace   = (uint16_t)s_prefs.getUInt("pace", 120);
    s_mascotTempo  = s_prefs.getUChar("tempo", 70);
    if (s_mascotPace < 10 || s_mascotPace > 500) s_mascotPace = 120;
    if (s_mascotTempo < 50 || s_mascotTempo > 200) s_mascotTempo = 70;
#if SQUACH_MESH
    // Both off unless asked for. See the note in settings.h.
    s_meshDetect   = s_prefs.getBool("meshrx", false);
    s_meshCrowd    = s_prefs.getUChar("crowd", 1);
    if (s_meshCrowd > CROWD_MAX) s_meshCrowd = 1;
    // Two draws exactly what one does -- see cycleMeshCrowd(). An older build
    // could not have stored it, but a hand-edited NVS can, and a setting that
    // does nothing is worse than one that moved.
    if (s_meshCrowd == 2) s_meshCrowd = 3;
    s_deskSquad     = s_prefs.getBool("crwdesk", false);
    // Follows the main screen's until the desk has one of its own: the two
    // were one setting, and a board upgraded mid-use should look the same.
    s_deskCrowd     = s_prefs.getUChar("dskcrwd", s_meshCrowd);
    // NONE is the main screen's alone (the desk has SQUAD ON DESK for that).
    if (s_deskCrowd < 1 || s_deskCrowd > CROWD_MAX || s_deskCrowd == 2) s_deskCrowd = s_meshCrowd ? s_meshCrowd : 1;
    s_deskFullVisit = s_prefs.getBool("dskvisit", false);
    s_meshTransmit = s_prefs.getBool("meshtx", false);
    s_meshConsent  = s_prefs.getBool("meshok", false);
    s_phoneQwerty  = s_prefs.getBool("qwerty", false);
    s_messagesOn   = s_prefs.getBool("msgon", false);
    s_meshHeadsUp  = s_prefs.getBool("headsup", true);
    s_msgTutor     = s_prefs.getBool("msgtut", false);
#endif
    s_infoPrimerShown = s_prefs.getBool("infoprimer", false);
    s_pocketNoteShown = s_prefs.getBool("pocketnote", false);
    s_rotationLocked = s_prefs.getBool("rotlock", DEFAULT_ROTATION_LOCK);
    // A new key, not the top hat's: somebody who took the hat off never said
    // anything about the aura, and should see it once before deciding.
    s_aura           = s_prefs.getBool("aura", true);
#if SQW_STAR
    s_star           = s_prefs.getBool("star3d", false);
#endif
    s_detXp          = s_prefs.getBool("detxp", true);
    s_pillWords      = s_prefs.getBool("detwords", false);
    s_lavaLamp       = s_prefs.getBool("lavalamp", true);
#if defined(TDECK_PLUS)
    s_keyLight       = s_prefs.getBool("keylight", false);
#endif
    s_seasonal       = s_prefs.getBool("seasonal", true);
    s_seasonAsk      = (uint16_t)s_prefs.getUInt("seasonAsk", 0);
    s_alertSkin      = s_prefs.getUChar("askin", DEFAULT_ALERT_SKIN);
    // A pick this board does not carry (a settings file from a bigger board,
    // or a list that has since shrunk) comes up as the default instead.
    if (!AlertSkin::available(s_alertSkin)) s_alertSkin = DEFAULT_ALERT_SKIN;
    // Stored as it was when it had three steps: 2 was OFF.
    s_alertAnimate   = s_prefs.getUChar("amotion", 0) != 2;
    s_alertSunset    = s_prefs.getBool("asunset", true);
    s_rotation = s_prefs.getUChar("rot", DEFAULT_ROTATION);
    if (s_rotation > 3) s_rotation = DEFAULT_ROTATION;
#if defined(TDECK_PLUS) || defined(MEOWKIT)
    s_rotation = DEFAULT_ROTATION;   // landscape: the one way the T-Deck (keyboard down) and the MeowKit (controls either side) are held
#endif
    s_backgroundLocked = s_prefs.getBool("bglock", false);
    s_deskBg = s_prefs.getUChar("deskBg", 255);
    s_clockFont     = s_prefs.getUChar("clkfont", 0);
    s_clockSize     = s_prefs.getUChar("clksize", 1);
    s_deskAlertBig  = s_prefs.getBool("dskabig", false);
    s_deskAlertFull = s_prefs.getBool("dskafull", false);
    for (int i = 0; i < (int)FontKind::COUNT; i++) {
        s_fontStep[i] = s_prefs.getUChar(FONT_KEYS[i], FONT_DEFAULT[i]);
        if (s_fontStep[i] > 4) s_fontStep[i] = FONT_DEFAULT[i];
        s_fontFace[i] = s_prefs.getUChar(FACE_KEYS[i], 0);
        if (s_fontFace[i] > 2) s_fontFace[i] = 0;
    }
    s_clockBackdrop = s_prefs.getUChar("clkbg", 0);
    s_clock24Hour   = s_prefs.getBool("clk24", false);
    if (s_clockFont > 3)     s_clockFont = 0;
    if (s_clockSize > 3)     s_clockSize = 1;
    if (s_clockBackdrop >= CLOCK_BG_N) s_clockBackdrop = 0;
    if (s_deskBg != 255 && s_deskBg >= BACKGROUND_COUNT) s_deskBg = 255;
    s_brightness = s_prefs.getUChar("bri", 255);
    if (s_brightness < 32) s_brightness = 32;
    s_autoQuiet  = s_prefs.getUChar("autoquiet", 0);
    if (s_autoQuiet != 0 && s_autoQuiet != 5 && s_autoQuiet != 10) s_autoQuiet = 0;
    s_minConf    = (Confidence)s_prefs.getUChar("conf", (uint8_t)Confidence::LOW_CONF);
    if ((uint8_t)s_minConf > (uint8_t)Confidence::HIGH_CONF) s_minConf = Confidence::LOW_CONF;
    s_boringMode = s_prefs.getBool("boring", false);
#if SQW_SERIOUS
    loadSerious();
#endif
    s_alleyUnlocked = s_prefs.getBool("alleyCat", false);
    // BLACK only exists while boring mode does. A board that saved it and
    // then had boring mode turned off -- or one restored from someone
    // else's settings -- would otherwise boot to a flat screen with the
    // option missing from the ring, and no way to cycle out of it.
    if (!s_boringMode && s_background == Background::BLACK) {
        s_background = Background::DIGITAL;
    }
    // Same problem, permanent version: TUNNEL is gone from the ring, so a
    // board that saved it would boot to an unpainted band with no way to
    // cycle out. Moved to the default rather than to DIGITAL -- it is what a
    // fresh device shows, and the two look nothing alike.
    if (s_background == Background::TUNNEL) s_background = Background::SYNTHWAVE;
    // ALLEY was briefly a background of its own (never released); it is the
    // ALLEY CAT pet's now.
    if (s_background == Background::ALLEY) s_background = Background::DIGITAL;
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
    // One volume and one switch did everything before: start the show's from them.
    s_showVol      = s_prefs.getUChar("sndShow", s_soundVol);
    if (s_showVol > 100) s_showVol = s_soundVol;
    s_bumpSnd      = s_prefs.getBool("sndBump", s_soundMode == 2);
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
    if (s_loraRegion > LORA_REGION_TW) s_loraRegion = 0;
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
    s_loraPathHash = s_prefs.getUChar("loraPathHash", 1);
    if (s_loraPathHash < 1 || s_loraPathHash > 3) s_loraPathHash = 1;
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
    s_lightIdle    = s_prefs.getUChar("ltIdle", 1);
    s_banter       = s_prefs.getUChar("banter", 2);
    s_textSpeed    = s_prefs.getUChar("txtspd", 0);
    if (s_textSpeed > 2) s_textSpeed = 0;
    if (s_banter > 3) s_banter = 2;
    s_lightColor   = s_prefs.getUChar("ltColor", 0);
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
    s_newsFeed     = s_prefs.getBool("news", false);
    s_timeZone     = s_prefs.getUChar("tz", 10);
    s_tzChosen     = s_prefs.getBool("tzSet", false);
    if (s_timeZone >= Clock::zoneCount()) s_timeZone = 10;
    Clock::applyZone(s_timeZone);
    if (s_lightIdle > 2)                 s_lightIdle = 1;
    if (s_lightColor >= LIGHT_COLOR_N)   s_lightColor = 0;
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
    s_sqSizeIx = (uint8_t)s_prefs.getUInt("sqsize", 1);
    if (s_sqSizeIx > 2) s_sqSizeIx = 2;

    uint8_t savedCount = (uint8_t)s_prefs.getUInt("typecount", 0);
    if (savedCount && savedCount < (uint8_t)DetectionType::COUNT) {
        for (uint8_t t = savedCount; t < (uint8_t)DetectionType::COUNT; t++) {
            if (DEFAULT_OFF & (1u << t)) continue;   // arrives off, like a fresh install
            s_typeMask |= (1u << t);
        }
        s_prefs.putUInt("typemask", s_typeMask);
        s_prefs.putUInt("typecount", (uint32_t)DetectionType::COUNT);
    }

    Theme::applyPalette(s_palette);
}

uint8_t paletteIndex() { return s_palette; }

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
uint8_t defaultAlertSkin()    { return DEFAULT_ALERT_SKIN; }

bool bigButtons()       { return s_bigBtn; }
void toggleBigButtons() { s_bigBtn = !s_bigBtn; s_prefs.putBool("bigbtn", s_bigBtn); }
uint8_t buttonLook()    { return s_btnLook; }
void cycleButtonLook()  { s_btnLook = (s_btnLook + 1) % Theme::LOOK_COUNT; s_prefs.putUChar("btnlook", s_btnLook); }
void rehearse(bool on)  { DryPrefs::dry() = on; }
void cyclePalette() {
    s_palette = (uint8_t)((s_palette + 1) % Theme::PALETTE_COUNT);
    s_prefs.putUChar("pal", s_palette);
    Theme::applyPalette(s_palette);
}

// ALLEY CAT mode (src/alley/alley_mode.cpp): while she is the pet, her alley
// is the background, on every screen. Picking any other background puts her
// away: it used to do nothing, which left PET as the only way out.
static bool (*s_alleyMode)() = nullptr;
static void (*s_alleyLeave)() = nullptr;
static bool s_alleyAside = false;
void setAlleyModeProvider(bool (*fn)(), void (*leave)()) { s_alleyMode = fn; s_alleyLeave = leave; }
bool alleyMode() { return !s_alleyAside && s_alleyMode && s_alleyMode(); }
void leaveAlley() { if (alleyMode() && s_alleyLeave) s_alleyLeave(); }
void alleyAside(bool on) { s_alleyAside = on; }

Background background() {
    if (s_deskActive && s_deskBg != 255 && backgroundSelectable((Background)s_deskBg)) return (Background)s_deskBg;
    if (alleyMode()) return Background::ALLEY;
    return s_background;
}
void deskActive(bool on) {
    s_deskActive = on;
    // Written only on a change: this is called every time CLEAR is entered.
    if (s_prefs.getBool("deskOn", false) != on) s_prefs.putBool("deskOn", on);
}
bool deskWanted() { return s_prefs.getBool("deskOn", false); }
void signalActive(bool on) {
    if (s_prefs.getBool("signalOn", false) != on) s_prefs.putBool("signalOn", on);
}
bool signalWanted() { return s_prefs.getBool("signalOn", false); }
static void stepDeskBackground(int dir) {
    uint8_t b = (s_deskBg == 255) ? (uint8_t)s_background : s_deskBg;
    for (uint8_t i = 0; i < BACKGROUND_COUNT; i++) {
        b = (uint8_t)((b + BACKGROUND_COUNT + dir) % BACKGROUND_COUNT);
        if (backgroundSelectable((Background)b)) break;
    }
    s_deskBg = b;
    s_prefs.putUChar("deskBg", s_deskBg);
}
uint8_t     clockFont()         { return s_clockFont; }
const char* clockFontName()     { static const char* const N[4] = { "DIGITAL", "BANGERS", "FLIP CLOCK", "GLOW TUBES" }; return N[s_clockFont]; }
void        cycleClockFont()    { s_clockFont = (uint8_t)((s_clockFont + 1) % 4); s_prefs.putUChar("clkfont", s_clockFont); }
uint8_t     clockSize()         { return s_clockSize; }
const char* clockSizeName()     { static const char* const N[4] = { "SMALL", "MEDIUM", "LARGE", "X-LARGE" }; return N[s_clockSize]; }
void        cycleClockSize()    { s_clockSize = (uint8_t)((s_clockSize + 1) % 4); s_prefs.putUChar("clksize", s_clockSize); }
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
uint8_t     clockBackdrop()     { return s_clockBackdrop; }
const char* clockBackdropName() {
    static const char* const N[CLOCK_BG_N] = { "PLAIN", "RAIN", "SNOW", "TOASTERS", "FIRE", "STARFIELD", "FIREFLIES" };
    return N[s_clockBackdrop];
}
void        cycleClockBackdrop() { s_clockBackdrop = (uint8_t)((s_clockBackdrop + 1) % CLOCK_BG_N); s_prefs.putUChar("clkbg", s_clockBackdrop); }
void        cyclePrevClockBackdrop() { s_clockBackdrop = (uint8_t)((s_clockBackdrop + CLOCK_BG_N - 1) % CLOCK_BG_N); s_prefs.putUChar("clkbg", s_clockBackdrop); }
bool        clock24Hour() { return s_clock24Hour; }
void        toggleClock24Hour() { s_clock24Hour = !s_clock24Hour; s_prefs.putBool("clk24", s_clock24Hour); }

Background deskBackground() {
    if (s_deskBg != 255 && backgroundSelectable((Background)s_deskBg)) return (Background)s_deskBg;
    return s_background;
}
void cycleDeskBackground()     { stepDeskBackground(1); }
void cyclePrevDeskBackground() { stepDeskBackground(-1); }

// Constant-initialised, so the emulator can set it before main() runs.
static bool s_artPackReady = false;
void setArtPackReady(bool ready) { s_artPackReady = ready; }
bool alleyUnlocked() { return s_alleyUnlocked; }

bool backgroundSelectable(Background b) {
    // TUNNEL is retired and never selectable again -- see the note on the
    // enum. Everything else about it is deleted; only the number survives,
    // so that saved bytes keep meaning what they meant.
    if (b == Background::TUNNEL) return false;
    // ALLEY is never in the ring: it comes with the ALLEY CAT pet (her cat
    // belongs in her alley), and alleyMode() puts it up while she is out.
    if (b == Background::ALLEY) return false;
    // BLACK is the other conditional one, and it is gated on boring mode
    // rather than hidden behind a second setting: somebody who has already
    // turned the mascot off is exactly the person who wants the option, and
    // nobody else would go looking for it.
    return (b != Background::BLACK) || s_boringMode;
}

// Both directions skip anything not currently selectable, so BLACK simply
// is not in the ring until boring mode puts it there. Bounded by
// BACKGROUND_COUNT rather than looping until it finds one: if a future
// change ever made everything unselectable this would spin forever, and a
// hung UI is a worse failure than a background that will not change.
bool previewBackground(Background b) {
    if ((uint8_t)b >= BACKGROUND_COUNT || !backgroundSelectable(b)) return false;
    s_background = b;
    return true;
}

// A tap on the screen edge steps the background, and a flash write in the
// same frame stalls the very frame that should show the new one (and a
// row of taps is a row of writes). The choice is saved once the taps stop.
static const uint32_t BG_SAVE_AFTER_MS = 1500;
static uint32_t s_bgDirtyAt = 0;   // 0 = saved

void cycleBackground() {
    if (alleyMode()) { leaveAlley(); return; }   // back to the one that was there before her
    for (uint8_t i = 0; i < BACKGROUND_COUNT; i++) {
        s_background = (Background)(((uint8_t)s_background + 1) % BACKGROUND_COUNT);
        if (backgroundSelectable(s_background)) break;
    }
    s_bgDirtyAt = millis() | 1u;
}

void cyclePrevBackground() {
    if (alleyMode()) { leaveAlley(); return; }   // back to the one that was there before her
    for (uint8_t i = 0; i < BACKGROUND_COUNT; i++) {
        s_background = (Background)(((uint8_t)s_background + BACKGROUND_COUNT - 1) % BACKGROUND_COUNT);
        if (backgroundSelectable(s_background)) break;
    }
    s_bgDirtyAt = millis() | 1u;
}

// The ALLEY CAT pet, earned (Neo's deja vu cat, both walks). True the first time.
bool unlockAlley() {
    if (s_alleyUnlocked) return false;
    s_alleyUnlocked = true;
    s_prefs.putBool("alleyCat", true);
    return true;
}

void tick(uint32_t now) {
    if (s_bgDirtyAt && now - s_bgDirtyAt >= BG_SAVE_AFTER_MS) {
        s_bgDirtyAt = 0;
        s_prefs.putUChar("bg", (uint8_t)s_background);
    }
}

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

static uint8_t s_yetiFound = 0xFF;   // read on first use
uint8_t yetiFound() {
    if (s_yetiFound == 0xFF) s_yetiFound = s_prefs.getUChar("yetiFound", 0);
    return s_yetiFound;
}
void markYetiFound(uint8_t bits) {
    const uint8_t now = (uint8_t)(yetiFound() | bits);
    if (now == s_yetiFound) return;
    s_yetiFound = now;
    s_prefs.putUChar("yetiFound", now);
}

void markPocketNoteShown() {
    s_pocketNoteShown = true;
    s_prefs.putBool("pocketnote", true);
}

bool auraShown() { return s_aura; }
bool starLook() { return s_star; }
void toggleStarLook() { s_star = !s_star; s_prefs.putBool("star3d", s_star); }

bool detXp() { return s_detXp; }
bool pillWords() { return s_pillWords; }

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

void cycleDetStyle() {
    const bool was = s_pillWords;
    s_pillWords = s_detXp && !was; s_detXp = s_pillWords || !s_detXp;
    s_prefs.putBool("detxp", s_detXp); s_prefs.putBool("detwords", s_pillWords);
}

uint8_t alertSkin() { return s_alertSkin; }
void setAlertSkin(uint8_t id) {
    if (!AlertSkin::available(id)) id = DEFAULT_ALERT_SKIN;
    s_alertSkin = id;
    s_prefs.putUChar("askin", s_alertSkin);
}
// The next (or the one before) of the skins this board carries.
void cycleAlertSkin(bool back) {
    uint8_t id = s_alertSkin;
    for (uint8_t k = 0; k < AlertSkin::COUNT; k++) {
        id = (uint8_t)((id + (back ? AlertSkin::COUNT - 1 : 1)) % AlertSkin::COUNT);
        if (AlertSkin::available(id)) break;
    }
    setAlertSkin(id);
}
bool alertAnimate() { return s_alertAnimate; }
void toggleAlertAnimate() {
    s_alertAnimate = !s_alertAnimate;
    s_prefs.putUChar("amotion", s_alertAnimate ? 0 : 2);
}
bool alertSunset() { return s_alertSunset; }
void toggleAlertSunset() {
    s_alertSunset = !s_alertSunset;
    s_prefs.putBool("asunset", s_alertSunset);
}

bool seasonal() { return s_seasonal; }
void setSeasonal(bool on) {
    s_seasonal = on;
    s_prefs.putBool("seasonal", s_seasonal);
}
void toggleSeasonal() { setSeasonal(!s_seasonal); }
uint16_t seasonAskedYear() { return s_seasonAsk; }
void setSeasonAskedYear(uint16_t y) {
    s_seasonAsk = y;
    s_prefs.putUInt("seasonAsk", s_seasonAsk);
}

bool keyLight() { return s_keyLight; }
void toggleKeyLight() {
    s_keyLight = !s_keyLight;
    s_prefs.putBool("keylight", s_keyLight);
}

bool lavaLamp() { return s_lavaLamp; }
void toggleLavaLamp() {
    s_lavaLamp = !s_lavaLamp;
    s_prefs.putBool("lavalamp", s_lavaLamp);
}

void toggleAura() {
    s_aura = !s_aura;
    s_prefs.putBool("aura", s_aura);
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

bool backgroundLocked() { return s_backgroundLocked; }

void toggleBackgroundLocked() {
    s_backgroundLocked = !s_backgroundLocked;
    s_prefs.putBool("bglock", s_backgroundLocked);
}

bool        lightOn()         { return s_lightOn; }
bool        lightAlerts()     { return s_lightAlerts; }
bool        lightMessages()   { return s_lightMsgs; }
uint8_t     lightIdle()       { return s_lightIdle; }
uint8_t     lightColor()      { return s_lightColor; }
uint8_t     lightBrightness() { return s_lightBright; }
const char* lightIdleName()   { return LIGHT_IDLE_NAMES[s_lightIdle > 2 ? 1 : s_lightIdle]; }
const char* lightColorName() {
#if defined(ZLX_ESP32_2)
    static const char* const LEVEL_NAMES[11] = {
        "100%", "90%", "80%", "70%", "60%", "50%",
        "40%", "30%", "20%", "10%", "0%"
    };
    return LEVEL_NAMES[s_lightColor < 11 ? s_lightColor : 0];
#else
    return LIGHT_COLOR_NAMES[s_lightColor < LIGHT_COLOR_N ? s_lightColor : 0];
#endif
}
void toggleLight()         { s_lightOn = !s_lightOn;         s_prefs.putBool("ltOn", s_lightOn); }
void toggleLightAlerts()   { s_lightAlerts = !s_lightAlerts; s_prefs.putBool("ltAlert", s_lightAlerts); }
void toggleLightMessages() { s_lightMsgs = !s_lightMsgs;     s_prefs.putBool("ltMsg", s_lightMsgs); }
void cycleLightIdle()      { s_lightIdle = (uint8_t)((s_lightIdle + 1) % 3);            s_prefs.putUChar("ltIdle", s_lightIdle); }
uint8_t     banter()       { return s_banter; }
uint8_t     textSpeed()     { return s_textSpeed; }
const char* textSpeedName() { return TEXT_SPEED_NAMES[s_textSpeed]; }
void        cycleTextSpeed(){ s_textSpeed = (uint8_t)((s_textSpeed + 1) % 3); s_prefs.putUChar("txtspd", s_textSpeed); }
uint32_t    readingMs(uint32_t ms) { return ms + ms * s_textSpeed / 2; }
const char* banterName()   { return BANTER_NAMES[s_banter > 3 ? 2 : s_banter]; }
float       banterScale()  { return BANTER_SCALE[s_banter > 3 ? 2 : s_banter]; }
// Quiet to loud: IMPORTANT, LESS, NORMAL, MORE, round again.
void cycleBanter()         { s_banter = (uint8_t)((s_banter + 1) % 4);                 s_prefs.putUChar("banter", s_banter); }
void cycleLightColor() {
#if defined(ZLX_ESP32_2)
    // ZLX: 100%, 90%, ... 10%, 0%, then back to 100%.
    s_lightColor = (uint8_t)((s_lightColor + 1) % 11);
#else
    // Original RGB-board behaviour:
    // THEME -> BACKGROUND -> RED ... BLUE -> BLACKLIGHT -> PURPLE ... WHITE -> THEME.
    if      (s_lightColor == 6)  s_lightColor = 11;
    else if (s_lightColor == 11) s_lightColor = 7;
    else if (s_lightColor == 0)  s_lightColor = 10;
    else if (s_lightColor == 10) s_lightColor = 1;
    else if (s_lightColor >= 9)  s_lightColor = 0;
    else                         s_lightColor++;
#endif
    s_prefs.putUChar("ltColor", s_lightColor);
}
bool lightShow(const char* name) {
#if !defined(ZLX_ESP32_2)
    for (uint8_t i = 0; i < LIGHT_COLOR_N; i++) if (!strcasecmp(name, LIGHT_COLOR_NAMES[i])) {
        s_lightOn = true; s_lightIdle = 2; s_lightColor = i; s_lightBright = 7;
        s_prefs.putBool("ltOn", true); s_prefs.putUChar("ltIdle", 2); s_prefs.putUChar("ltColor", i); s_prefs.putUChar("ltBri7", 7);
        return true;
    }
#endif
    (void)name;
    return false;
}
void cycleLightBrightness() { s_lightBright = (uint8_t)(s_lightBright % 7 + 1);          s_prefs.putUChar("ltBri7", s_lightBright); }
bool remoteUpdate()         { return s_remoteUpdate; }
void toggleRemoteUpdate()   { s_remoteUpdate = !s_remoteUpdate; s_prefs.putBool("rmtUpd", s_remoteUpdate); }
bool phraseShown()          { return s_phraseShown; }
void togglePhraseShown()    { s_phraseShown = !s_phraseShown; s_prefs.putBool("phrShow", s_phraseShown); }
bool updateCheck()          { return s_updateCheck; }
void toggleUpdateCheck()    { s_updateCheck = !s_updateCheck; s_prefs.putBool("updChk", s_updateCheck); }
bool sdSave()               { return s_sdSave; }
void toggleSdSave()         { s_sdSave = !s_sdSave; s_prefs.putBool("sdsave", s_sdSave); }
#if defined(SQW_BENCH_NEWS)
bool newsFeed()             { return true; }   // bench: the feed test, whatever the setting says
#else
bool newsFeed()             { return s_newsFeed; }
#endif
void toggleNewsFeed()       { s_newsFeed = !s_newsFeed; s_prefs.putBool("news", s_newsFeed); }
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

#if SQW_SERIOUS
static bool    s_serious = false, s_seriousAsked = false;
static uint8_t s_seriousLook = 0;
static bool    s_seriousLog = false;
bool seriousLog()       { return s_serious && s_seriousLog; }
void setSeriousLog(bool on) { if (s_seriousLog != on) s_prefs.putBool("serlog", on); s_seriousLog = on; }
bool serious()          { return s_serious; }
bool seriousAsked()     { return s_seriousAsked; }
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
uint8_t seriousLook()   { return s_serious ? s_seriousLook : 0; }
const char* seriousLookLabel() { static const char* const N[] = { "FIELD", "NIGHT RED", "DAYLIGHT" }; return N[s_seriousLook]; }
void setSerious(bool on) {
    s_serious = on; s_seriousAsked = true;
    s_prefs.putBool("serious", on);
    Theme::applyPalette(s_palette);
}
void stepSeriousLook() { s_seriousLook = (uint8_t)((s_seriousLook + 1) % 3); s_prefs.putUChar("serlook", s_seriousLook); }
static void loadSerious() {
    s_seriousAsked = s_prefs.isKey("serious"); s_serious = s_prefs.getBool("serious", false);
    s_seriousLook = s_prefs.getUChar("serlook", 0); if (s_seriousLook > 2) s_seriousLook = 0;
    s_seriousLog = s_prefs.getBool("serlog", false);
}
bool boringMode() { return s_boringMode || s_serious; }
#else
bool boringMode() { return s_boringMode; }
#endif

void toggleBoringMode() {
    s_boringMode = !s_boringMode;
    s_prefs.putBool("boring", s_boringMode);
    // Turning boring mode off strands anyone sitting on BLACK: the option
    // is gone from the ring, and without this they would be looking at a
    // flat screen with no way to cycle out of it.
    if (!s_boringMode && s_background == Background::BLACK) {
        s_background = Background::DIGITAL;
        s_prefs.putUChar("bg", (uint8_t)s_background);
    }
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

// SMALL / MEDIUM / LARGE. LARGE is 100 and is the default, so a board that
// has never been told otherwise draws him exactly as it always did.
static const uint8_t     SQ_SIZE_PCT[3]   = { 70, 85, 100 };
static const char* const SQ_SIZE_LABEL[3] = { "SMALL", "MEDIUM", "LARGE" };
static const uint8_t     SQ_SIZE_N        = 3;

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
uint8_t meshCrowd() { return s_meshCrowd; }
bool    deskSquad() { return s_deskSquad; }
void    toggleDeskSquad() {
    s_deskSquad = !s_deskSquad;
    s_prefs.putBool("crwdesk", s_deskSquad);
}
bool    deskFullVisit() { return s_deskFullVisit; }
void    toggleDeskFullVisit() {
    s_deskFullVisit = !s_deskFullVisit;
    s_prefs.putBool("dskvisit", s_deskFullVisit);
}
uint8_t deskCrowd() { return s_deskCrowd; }

static const char* crowdLabel(uint8_t n) {
    // ONE is a different thing, not a count of one: it is the ordinary visit,
    // with the set pieces and the emotes that a crowd stands down.
    if (n == 0) return "NONE";
    if (n == 1) return "ONE";
    static char b[10];
    snprintf(b, sizeof b, "UP TO %u", (unsigned)n);
    return b;
}
const char* meshCrowdLabel() { return crowdLabel(s_meshCrowd); }
const char* deskCrowdLabel() { return crowdLabel(s_deskCrowd); }

// Every number from one to eight, one per tap, wrapping -- except two. It used
// to offer only 1, 4 and 8 on the grounds that eight values would be eight
// taps, which is true, but how many to put on screen is a matter of taste and
// of screen size, and that is the owner's call rather than ours.
//
// TWO IS SKIPPED because it is the one number that would change nothing. The
// crowd needs two PEERS before it draws anything, so "up to 2" is one visitor
// -- which is the ordinary visit ONE already gives, and gives better: the
// arrivals, the high fives, the rock-paper-scissors and every other set piece
// written for exactly two Squachys, all of which a crowd stands down. A menu
// value that silently does nothing reads as a bug.
static uint8_t nextCrowd(uint8_t c) {
    uint8_t n = (uint8_t)(c >= CROWD_MAX ? 1 : c + 1);
    if (n == 2) n = 3;
    return n;
}
// The main screen's goes NONE -> ONE -> 3 .. 8 -> NONE. NONE keeps everybody
// off the screen -- no visit, no crowd -- while the squad badge, messages and
// heads-ups carry on: one Squachy each when a desk full of boards is under test.
void cycleMeshCrowd() {
    s_meshCrowd = s_meshCrowd >= CROWD_MAX ? 0 : nextCrowd(s_meshCrowd);
    s_prefs.putUChar("crowd", s_meshCrowd);
}
void cycleDeskCrowd() {
    s_deskCrowd = nextCrowd(s_deskCrowd);
    s_prefs.putUChar("dskcrwd", s_deskCrowd);
}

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
bool meshTutorSeen()    { return s_msgTutor; }
void setMeshTutorSeen() { s_msgTutor = true; s_prefs.putBool("msgtut", true); }
#endif

uint16_t mascotPaceMs() { return s_mascotPace; }
void setMascotPaceMs(uint16_t ms) {
    s_mascotPace = ms < 10 ? 10 : (ms > 500 ? 500 : ms);
    s_prefs.putUInt("pace", s_mascotPace);
}
uint8_t mascotTempoPct() { return s_mascotTempo; }
void setMascotTempoPct(uint8_t pct) {
    s_mascotTempo = pct < 50 ? 50 : (pct > 200 ? 200 : pct);
    s_prefs.putUChar("tempo", s_mascotTempo);
}

uint8_t squachySizePct() {
    return SQ_SIZE_PCT[s_sqSizeIx < SQ_SIZE_N ? s_sqSizeIx : (uint8_t)(SQ_SIZE_N - 1)];
}
const char* squachySizeLabel() {
    return SQ_SIZE_LABEL[s_sqSizeIx < SQ_SIZE_N ? s_sqSizeIx : (uint8_t)(SQ_SIZE_N - 1)];
}
void cycleSquachySize() {
    s_sqSizeIx = (uint8_t)((s_sqSizeIx + 1) % SQ_SIZE_N);
    s_prefs.putUInt("sqsize", s_sqSizeIx);
}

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
        "pal", "bigbtn", "btnlook", "bg", "bglock", "bri", "rotlock", "aura", "detxp", "detwords", "lavalamp", "keylight", "seasonal", "askin", "amotion", "asunset", "sqsize", "banter", "txtspd",
        "deskBg", "clkfont", "clksize", "clkbg", "clk24", "dskabig", "dskafull", "crwdesk", "dskcrwd", "dskvisit",
        "autoquiet", "conf", "boring", "serlook", "serlog", "privacy", "extscr", "qTrack", "wifi5", "updChk", "news", "sdsave",
        "typemask", "typecount", "recorders",
        "pwrOn", "pwrScrnT", "pwrDim", "pwrFps", "pwrIdleT", "pwrCpu", "pwrWake", "pwrRadio", "bleWin", "idleCpu",
        "buzzMode", "buzz", "buzzer", "sndMode", "sndLvl", "sndShow", "sndBump", "sndOften", "sndPick", "huntTick",
        "ltOn", "ltAlert", "ltMsg", "ltIdle", "ltColor", "ltBri7", "ltBright",
    };
    for (const char* k : KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
    for (const char* k : FONT_KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
    for (const char* k : FACE_KEYS) if (s_prefs.isKey(k)) s_prefs.remove(k);
#if SQW_SERIOUS
    if (s_serious) setSerious(false);     // not forgotten: the first-boot question stays answered
#endif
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
