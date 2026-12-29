// DSQWatch — persisted user settings implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "settings.h"
#include "dry_prefs.h"
#include <stdio.h>
#include <strings.h>
#include <string.h>
#include "clock.h"
#include "theme.h"
#include "serious.h"
#include <Preferences.h>

namespace Settings {

static DryPrefs s_prefs;
static bool        s_inverted   = false;
static bool        s_rgbSwapped = false;
static bool        s_colorChecked = false;
static bool        s_infoPrimerShown = false;
static bool        s_pocketNoteShown = false;
// OFF / 5 / 10. Stored as the number itself rather than an index, so the
// value in NVS still means something if the choices ever change.
static uint8_t s_autoQuiet = 0;
// FONTS: per kind of text, 0..4 for -2..+2 around the built size (2 is as
// built). Keys fntMenu .. fntBtn. And a face
// per kind, 0 as built, 1 PIXEL, 2 SMOOTH: keys fcMenu .. fcBtn.
// What a board starts on before anyone touches FONTS: as built.
static const uint8_t FONT_DEFAULT[(int)FontKind::COUNT] = { 2, 2, 2 };
static uint8_t     s_fontStep[(int)FontKind::COUNT] = { FONT_DEFAULT[0], FONT_DEFAULT[1], FONT_DEFAULT[2] };
static uint8_t     s_fontFace[(int)FontKind::COUNT] = { 0, 0, 0 };
static const char* const FONT_KEYS[(int)FontKind::COUNT] = { "fntMenu", "fntText", "fntBtn" };
static const char* const FACE_KEYS[(int)FontKind::COUNT] = { "fcMenu", "fcText", "fcBtn" };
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
// (18 with HACKER, 21 today),
// and bit 16 does not exist in a uint16_t -- the shift is undefined and the
// last type silently loses its switch. NVS has always stored this through
// putUInt/getUInt, so the saved format is unchanged and nothing migrates.
static uint32_t    s_typeMask = 0;
static bool        s_recorders = true;   // RECORDER row in the TYPE FILTER
static uint8_t     s_brightness = 255;
static Confidence  s_minConf    = Confidence::LOW_CONF;

// ---- status light --------------------------------------------------------
static bool    s_lightOn     = true;
static bool    s_lightAlerts = true;
static uint8_t s_lightBright = 4;    // of 7
static bool    s_sdSave       = true;
static uint8_t s_timeZone     = 10;   // UTC in Clock's table
static bool    s_tzChosen     = false;
static const char* const TEXT_SPEED_NAMES[] = { "NORMAL", "SLOW", "SLOWER" };
static uint8_t s_textSpeed = 0;


void load() {
    s_prefs.begin("settings", false);
    s_inverted   = s_prefs.getBool("inv", false);
    s_rgbSwapped = s_prefs.getBool("rgbswap", false);
    s_colorChecked = s_prefs.getBool("colorchk", false);
    s_infoPrimerShown = s_prefs.getBool("infoprimer", false);
    s_pocketNoteShown = s_prefs.getBool("pocketnote", false);
    for (int i = 0; i < (int)FontKind::COUNT; i++) {
        s_fontStep[i] = s_prefs.getUChar(FONT_KEYS[i], FONT_DEFAULT[i]);
        if (s_fontStep[i] > 4) s_fontStep[i] = FONT_DEFAULT[i];
        s_fontFace[i] = s_prefs.getUChar(FACE_KEYS[i], 0);
        if (s_fontFace[i] > 2) s_fontFace[i] = 0;
    }
    s_brightness = s_prefs.getUChar("bri", 255);
    if (s_brightness < 32) s_brightness = 32;
    s_autoQuiet  = s_prefs.getUChar("autoquiet", 0);
    if (s_autoQuiet != 0 && s_autoQuiet != 5 && s_autoQuiet != 10) s_autoQuiet = 0;
    s_minConf    = (Confidence)s_prefs.getUChar("conf", (uint8_t)Confidence::LOW_CONF);
    if ((uint8_t)s_minConf > (uint8_t)Confidence::HIGH_CONF) s_minConf = Confidence::LOW_CONF;
    s_lightOn      = s_prefs.getBool("ltOn", true);
    s_lightAlerts  = s_prefs.getBool("ltAlert", true);
    s_textSpeed    = s_prefs.getUChar("txtspd", 0);
    if (s_textSpeed > 2) s_textSpeed = 0;
    // Seven steps since v1.25: two dimmer ones went in under the old five,
    // under a new key. A board that saved one of the five keeps its level
    // (old 1..5 is new 3..7) instead of dropping two rungs.
    if (s_prefs.isKey("ltBri7")) s_lightBright = s_prefs.getUChar("ltBri7", 4);
    else                         s_lightBright = (uint8_t)(s_prefs.getUChar("ltBright", 2) + 2);
    s_sdSave       = s_prefs.getBool("sdsave", true);
    s_timeZone     = s_prefs.getUChar("tz", 10);
    s_tzChosen     = s_prefs.getBool("tzSet", false);
    if (s_timeZone >= Clock::zoneCount()) s_timeZone = 10;
    Clock::applyZone(s_timeZone);
    if (s_lightBright < 1 || s_lightBright > 7) s_lightBright = 4;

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


void rehearse(bool on)  { DryPrefs::dry() = on; }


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


bool        lightOn()         { return s_lightOn; }
bool        lightAlerts()     { return s_lightAlerts; }
uint8_t     lightBrightness() { return s_lightBright; }
void toggleLight()         { s_lightOn = !s_lightOn;         s_prefs.putBool("ltOn", s_lightOn); }
void toggleLightAlerts()   { s_lightAlerts = !s_lightAlerts; s_prefs.putBool("ltAlert", s_lightAlerts); }
uint8_t     textSpeed()     { return s_textSpeed; }
const char* textSpeedName() { return TEXT_SPEED_NAMES[s_textSpeed]; }
void        cycleTextSpeed(){ s_textSpeed = (uint8_t)((s_textSpeed + 1) % 3); s_prefs.putUChar("txtspd", s_textSpeed); }
uint32_t    readingMs(uint32_t ms) { return ms + ms * s_textSpeed / 2; }
void cycleLightBrightness() { s_lightBright = (uint8_t)(s_lightBright % 7 + 1);          s_prefs.putUChar("ltBri7", s_lightBright); }
bool sdSave()               { return s_sdSave; }
void toggleSdSave()         { s_sdSave = !s_sdSave; s_prefs.putBool("sdsave", s_sdSave); }
const char* timeZoneName()  { return Clock::zoneName(s_timeZone); }
bool        timeZoneChosen(){ return s_tzChosen; }
void markTimeZoneChosen() {
    if (!s_tzChosen) { s_tzChosen = true; s_prefs.putBool("tzSet", true); }
}
void setTimeZone(uint8_t i) {
    if (i >= Clock::zoneCount()) return;
    s_timeZone = i;
    s_prefs.putUChar("tz", s_timeZone);
    markTimeZoneChosen();
    Clock::applyZone(s_timeZone);
}
void stepTimeZone(int dir) {
    s_timeZone = Clock::zoneStep(s_timeZone, dir);
    s_prefs.putUChar("tz", s_timeZone);
    Clock::applyZone(s_timeZone);
}

bool seriousToured()    { return s_prefs.getBool("sertour", false); }
void markSeriousToured() { s_prefs.putBool("sertour", true); }
uint8_t brightness() { return s_brightness; }

void adjustBrightness(int8_t delta) {
    int16_t v = (int16_t)s_brightness + delta;
    if (v < 32) v = 32;
    if (v > 255) v = 255;
    s_brightness = (uint8_t)v;
    s_prefs.putUChar("bri", s_brightness);
}

Confidence minConfidence() { return s_minConf; }

uint8_t autoQuietAfter() { return s_autoQuiet; }

const char* autoQuietLabel() {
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
        "bri", "txtspd",
        "autoquiet", "conf", "sdsave",
        "typemask", "typecount", "recorders",
        "ltOn", "ltAlert", "ltBri7", "ltBright",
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
