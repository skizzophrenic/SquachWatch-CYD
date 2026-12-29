// DSQWatch — settings screen (colours, invert, brightness, alert confidence filter, calibration entry)
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include "ui_cards.h"
#include <TFT_eSPI.h>
#include "detection.h"

enum class SettingsRow : uint8_t {
    BRIGHTNESS,
    INVERT,
    RGB_SWAP,
    CONFIDENCE,
    AUTO_QUIET,     // "AUTO SNOOZE": how often one device may interrupt
    DETECTION_FILTER,
    IGNORED_DEVICES,
    CALIBRATE,
    CHECK_COLORS,
    DIAGNOSTICS,
    WATCH_TARGET,   // "WATCHING: <name>", only while a watch is set. Taps clear it.
    HUNT_TARGET,    // "HUNTING: <name>", same deal
    STATUS_LIGHT,    // on the APPEARANCE page: opens the RGB LED's screen
    SET_CLOCK,       // on the CLOCK page: the date and time, typed in
    TIME_ZONE,       // on the CLOCK page: which zone the real clock shows
    FONTS,           // on the APPEARANCE page: opens the FONTS page
    FONT_MENUS,      // on the FONTS page: list and settings rows
    FONT_TEXT,       // on the FONTS page: running text, headings, info panels
    FONT_BUTTONS,    // on the FONTS page: button labels
    TEXT_SPEED,      // on the FONTS page: how long words stay up
    MY_ALERTS,       // MY ALERTS: the owner's own WiFi names to alert on (opens the screen)
    RESTORE_DEFAULTS, // on the SYSTEM page: every setting back to new; data and unlocks stay (asks first)
    BACK,
    TURNED_OFF,      // first on the list, only while a kind of detection has been switched off by hand
    SD_SAVE,         // on the SYSTEM page: CARD BACKUP, a copy of settings and unlocks on the SD card
    SD_LOAD,         // ...and LOAD A SAVE, only with a card in (asks first)
    COUNT,
    NONE = 255
};

void uiSettingsInit(TFT_eSPI& t);
// Back from one of Settings' own screens: same page, same scroll (main.cpp
// decides which of the two applies).
void uiSettingsResume(TFT_eSPI& t);
void uiSettingsTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);

// The pages behind Settings are this same screen with other cards on it.
// uiSettingsInit() always comes back to the main page.
enum class SettingsPage : uint8_t { MAIN = 0, FONTS = 5, COUNT };
void         uiSettingsOpenPage(SettingsPage p);

// The row a tap just acted on: its switch's knob slides, its value blinks.
void uiSettingsNoteChanged(SettingsRow r, uint32_t now);
// RESTORE DEFAULTS, after its panel: every setting back to new. The caller
// re-applies what lives outside Settings (backlight, radio bands, the push).
void uiSettingsRestoreDefaults();

// ---- confirmation panel ---------------------------------------------------
// Some rows cannot be taken back by tapping them again: CALIBRATE TOUCH, for
// one, throws away a working calibration before it knows the new one is any
// good. They put a panel up first. It is drawn over the list by uiSettingsTick()
// and hit-tested the same way the log screen's confirm panel is, except that
// the pending row lives in this module rather than in main.cpp -- there is
// nothing main.cpp needs it for between the tap that sets it and the tap that
// answers it.
enum class SettingsConfirmTap { NONE, CONFIRM, CANCEL };

// SettingsRow::NONE clears it. Anything without its own panel text is ignored.
void               uiSettingsSetConfirm(SettingsRow r);
SettingsRow        uiSettingsConfirmRow();
SettingsConfirmTap uiSettingsHitConfirm(int x, int y);

// Settings as buttons (ui_settings_grid.inc). A
// tap is settled by uiCardsPress(); this is what it does: the row to act on,
// or NONE when it was the page's own business. `out`: BACK, out of Settings.
SettingsRow uiSettingsGridTap(TFT_eSPI& t, int x, int y, bool& out);
bool        uiSettingsGridBack();    // one level up; true when that is out of Settings
uint8_t     uiSettingsGridPlace();   // which page is up, and how deep it is
uint8_t     uiSettingsGridDepth();
