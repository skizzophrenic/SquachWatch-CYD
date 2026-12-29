// DSQWatch — persisted user settings (display invert/brightness, alert confidence filter). Everything here
// is a plain value store: it owns NVS persistence and, where it makes
// sense (the palette), applies the change itself. Hardware side effects
// that need the TFT/backlight objects (tft.invertDisplay, ledcWrite)
// stay in main.cpp, which reads these getters after a change.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "signatures.h"   // Confidence

namespace Settings {
    // Reads all fields from NVS (namespace "settings"), falling back to
    // defaults for anything never saved. Call once at boot, before
    // Theme::applyPalette()/tft.invertDisplay()/backlight setup so the
    // very first frame already reflects a saved choice.
    void load();

    void       rehearse(bool on);     // while on, a setting can be stepped without being saved

    bool       inverted();
    void       toggleInvert();       // persists only — caller applies tft.invertDisplay()

    // "Wrong RGB/BGR order" fix for CYD boards whose panel batch
    // disagrees with the header's TFT_RGB_ORDER guess (colors read
    // swapped -- red shows as blue, etc.) -- unrelated to inverted()
    // above, which flips light/dark, not color channels. Persists
    // only — caller reissues the panel's MADCTL byte (see main.cpp's
    // applyColorOrder()), same XOR-against-a-compile-time-baseline
    // convention toggleInvert() already uses.
    bool       rgbSwapped();
    void       toggleRgbSwap();

    // Whether the first-boot color-check screen (see ui_colorcheck.h)
    // has ever been completed -- gates whether it auto-shows right
    // after the boot splash. Settings' own "CHECK COLORS" row can
    // re-enter that screen on demand afterward regardless of this.
    bool       colorChecked();
    void       markColorChecked();

    // Whether the RSSI/confidence primer (see DetectionInfo::
    // rssiConfidencePrimer()) has ever been shown -- gates it to
    // appear exactly once, the first time anyone taps MORE INFO on a
    // LOG entry, before that entry's own explanation.
    bool       infoPrimerShown();
    void       markInfoPrimerShown();
    // Whether POCKET MODE's how-to-wake note has been shown: once ever, the
    // first time the button turns the screen off.
    bool       pocketNoteShown();
    void       markPocketNoteShown();

    // FONTS on the APPEARANCE page: a slider per kind of text, around the
    // size each board was built with. 0..4 for -2..+2; 2 is as built. Theme
    // decides what a step means on this board and how far it can go
    // (Theme::fontDelta(), Theme::fontRange()).
    enum class FontKind : uint8_t { MENUS = 0, TEXT, BUTTONS, COUNT };
    uint8_t    fontStep(FontKind k);
    void       setFontStep(FontKind k, uint8_t step);
    // And a face: 0 as built, 1 PIXEL, 2 SMOOTH (Theme::fontSmooth()).
    uint8_t    fontFace(FontKind k);
    void       setFontFace(FontKind k, uint8_t face);

    bool       seriousToured();         // its one page of directions has been read
    void       markSeriousToured();

    // 32..255 — floor keeps the backlight from going fully dark and
    // unreadable via the settings screen itself.
    uint8_t    brightness();
    void       adjustBrightness(int8_t delta);   // clamps, persists


    // ---- STATUS LIGHT ----------------------------------------------------
    // The RGB LED on the back of the 2.8" CYD. See status_light.h for the
    // rules it follows; these are only the knobs. Every one of them is
    // independent: LIGHT is the master switch and the others keep their
    // values while it is off.
    bool        lightOn();
    void        toggleLight();
    bool        lightAlerts();           // detection flashes
    void        toggleLightAlerts();

    // TEXT SPEED, on the FONTS page: how long words stay up, for anybody who
    // wants longer to read them. 0 NORMAL, 1 SLOW (half as long again), 2
    // SLOWER (twice as long): pop-up notes and alert cards.
    uint8_t     textSpeed();
    const char* textSpeedName();
    void        cycleTextSpeed();
    uint32_t    readingMs(uint32_t ms);   // a time meant for reading, at that speed
    uint8_t     lightBrightness();       // 1..7, caps everything
    void        cycleLightBrightness();

    // CARD BACKUP: a copy of the settings and unlocks on the SD card, kept up
    // to date (sd_save.h). On from the start: it is no use to anybody who
    // only finds it after losing them.
    bool        sdSave();
    void        toggleSdSave();

    const char* timeZoneName();
    void        stepTimeZone(int dir);      // the card's arrows: steps without choosing
    void        setTimeZone(uint8_t i);     // from the ZONE serial command
    void        markTimeZoneChosen();       // THIS IS RIGHT on the card
    bool        timeZoneChosen();


    // Minimum confidence an alert needs to interrupt with the ALERT
    // screen. LOW_CONF = no filtering (every match alerts, the
    // original behavior).
    Confidence  minConfidence();
    void        cycleMinConfidence();
    const char* minConfidenceLabel();

    // AUTO SNOOZE: how many times one device may interrupt with the full
    // ALERT screen before it has to earn the next one by coming CLOSER.
    // 0 is off. Nothing is actually silenced -- see Detection::quietBar --
    // which matters on a device whose job is telling you what is near you.
    uint8_t     autoQuietAfter();
    void        cycleAutoQuiet();
    const char* autoQuietLabel();

    // Per-type detection on/off (Settings > DETECTION FILTER). A
    // disabled type is dropped at the point it's first classified --
    // never logged, counted, or alerted on -- not just hidden after
    // the fact, and it isn't a scan-side filter (the radios can't be
    // told "ignore AirTags"; every advertisement is still received,
    // it's just discarded once matched against a disabled type). Off
    // by default nothing changes: every type starts enabled, so a
    // fresh install behaves exactly as it always has. UNKNOWN isn't
    // included -- it's the "matched a signature but not a specific
    // brand" fallback, not a type someone would want to blanket-mute.
    bool     typeEnabled(DetectionType t);
    // Voice recorders: LISTENER devices with a switch of their own that
    // arrives ON. Somebody recording a room is worth knowing about even for
    // an owner who keeps speakers muted (see isRecorderVendor()).
    bool     recordersEnabled();
    void     toggleRecorders();

    void     toggleType(DetectionType t);
    // Kinds the owner switched off: the two that arrive off do not count.
    bool     typeOffByHand(DetectionType t);
    uint8_t  offByHand();          // how many, voice recorders included
    void     turnAllBackOn();
    // Everything on the Settings pages back to how a new board has it. Not the
    // ignore list, MY ALERTS, time zone or the answers
    // to the first-boot checks (colours, screen, touch).
    void     restoreDefaults();
    uint8_t  enabledTypeCount();   // for a Settings-row "12/14" summary

}
