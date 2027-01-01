// SquachWatch-CYD — settings screen (theme, background, invert,
// brightness, alert confidence filter, calibration entry, reset stats)
#pragma once
#include "ui_cards.h"
#include "sdr_radio.h"
#include <TFT_eSPI.h>
#include "detection.h"
#include "sound_kit.h"
#include <sound.h>   // SQW_SPEAKER; not "sound.h": the Cardputer Zero has its own, first on its path

// The speaker's two rows: on the boards with one, and in the emulator, where
// they are listed only with SQUACHSIM_SPEAKER set (for the release clip) so
// the web emulator never offers a sound it cannot make.
#if SQW_SPEAKER || !defined(ESP32) || defined(CORES3) || defined(WAVESHARE_C5) || defined(M5TOUGH) || defined(NMTECH28)
#define SQW_SOUND_ROWS 1
#else
#define SQW_SOUND_ROWS 0
#endif

enum class SettingsRow : uint8_t {
    THEME = 0,
    BACKGROUND,
    BACKGROUND_LOCK,
    BRIGHTNESS,
    INVERT,
    RGB_SWAP,
    ROTATION_LOCK,
    BORING_MODE,
    NEWSROOM,       // the StickS3's way into the show; every other board has MODE
    CONFIDENCE,
    AUTO_QUIET,     // "AUTO SNOOZE": how often one device may interrupt
    DETECTION_FILTER,
    IGNORED_DEVICES,
    POWER_SAVER,
    SECURITY,
    CALIBRATE,
    CHECK_COLORS,
    DIAGNOSTICS,
    REPLAY_INTRO,
    SHOW_OFF,
    SHADES_COLOR,
    SQUACHY_SIZE,
    OUTFIT,
    PET,
    VIEW_DIARY,
    RESET_STATS,
    SQUACHY_NAME,   // opens the payphone; SquachMesh builds only
    SQUACHMESH,     // announce ourselves to other SquachWatches
    APPEARANCE,     // opens the APPEARANCE page: the display rows, and the aura
    AURA,           // on the APPEARANCE page, once he is a Legend
    STAR_LOOK,      // on the APPEARANCE page: drawn or 3D, on the boards that carry the pictures (SQW_STAR)
    SYSTEM,         // opens the SYSTEM page: calibrate, colours, diagnostics, reset
    WATCH_TARGET,   // "WATCHING: <name>", only while a watch is set. Taps clear it.
    HUNT_TARGET,    // "HUNTING: <name>", same deal
    UPDATE_FIRMWARE, // on the SYSTEM page: Bluetooth update, or switch slots
    UPDATE_CHECK,    // on the SYSTEM page: ask the site at boot, over saved WiFi
    WIFI_NETWORKS,   // on the SYSTEM page: the saved networks, up to six
    STATUS_LIGHT,    // on the APPEARANCE page: opens the RGB LED's screen
    BANTER,          // on the APPEARANCE page: how much he talks when nothing is happening
    TIME_ZONE,       // on the DESK MODE page: which zone the real clock shows
    BINGO,           // opens the bingo card
    DEX,             // opens the SQUACHY-DEX
    DESK_MODE,       // opens the DESK MODE page
    DESK_OPEN,       // on the DESK MODE page: go to the desk
    DESK_BACKGROUND, // on the DESK MODE page: the desk's own scene
    DESK_SQUAD,      // on the DESK MODE page: the squad under the clock, on or off
    DESK_CROWD,      // on the DESK MODE page: how many of them
    DESK_VISIT,      // on the DESK MODE page: one visitor chats, or does the whole visit
    CLOCK_FONT,      // on the DESK MODE page: which of the four clocks
    CLOCK_SIZE,      // on the DESK MODE page: small, medium, large, extra-large
    CLOCK_BACKDROP,  // on the DESK MODE page: what plays inside the clock
    DESK_ALERT,      // on the DESK MODE page: a catch is a small card, a big card, or the full ALERT
    WATCH_BATTERY,   // the T-Watch only: charge and voltage, under WATCH
    WATCH_RADIO,     // the T-Watch only: the radio duty cycle, under WATCH
    WATCH_LISTEN,    // the T-Watch only: BLE LISTEN, how much of the time the receiver is open
    WATCH_IDLE_CPU,  // the T-Watch only: SLEEP CPU, the clock while the screen is asleep
    WATCH_BUZZ,      // the T-Watch only: buzz on an alert, OFF / HIGH / MED / LOW
    WATCH_SETTINGS,  // the T-Watch only: the row on the main list that opens the WATCH SETTINGS page
    WATCH_TEMP,      // the T-Watch only: the chip's temperature, a reading, under WATCH
    WATCH_WARDRIVE,  // the T-Watch only: WARDRIVE, every network and device with where, for WiGLE
#if defined(CARDPUTER_ADV)
    WARDRIVE_SOUND,  // the Cardputer: beeps for the fix and a tick for new rows
#endif
    WATCH_QUIET_TAGS, // the T-Watch only: TAGS + RINGS, logged without waking the watch
    WATCH_LORA,      // the T-Watch only: LORA, which networks the LoRa radio listens to
    WATCH_LORA_CHATS, // the T-Watch only: LORA CHATS, what it decoded, one chat per network
    LORA_TX,         // the T-Deck only: LORA TX, off or the power the chats' compose line sends at
#if defined(CROWPANEL7)
    BUZZER,          // the CrowPanel 7 only, the one board with a buzzer: OFF, or NEW ONLY
#endif
#if SQW_SOUND_ROWS
    SOUND,           // the boards with a speaker: opens the SOUND page
    SOUND_MODE,      // on it: DEVICE SOUNDS, OFF / ALERTS / ALL
    SOUND_VOLUME,    // and how loud: 0-100% on its - and + buttons
    SOUND_SET,       // which set they come from
    SOUND_EACH,      // opens PICK EACH SOUND
    SOUND_OFTEN,     // how often new devices may speak
    SHOW_SOUND,      // the movies' and bumpers' switch, the TV remote's SOUND key
    SHOW_VOLUME,     // their own volume
    SHOW_BUMPERS,    // whether the bumpers between them may use it
    SOUND_EV0, SOUND_EV_LAST = SOUND_EV0 + SoundKit::EV_COUNT - 1,   // PICK EACH SOUND: one row per event
#endif
#if SQW_WIFI_5G
    WIFI_BANDS,      // a chip with 5 GHz only (the NM-CYD-C5): 2.4+5, or 2.4
#endif
    BOARD_BATTERY,   // Freenove S3s, Marauder V8 and T-Deck Plus only: known battery sensing, on SYSTEM
    CHARGE_MODE,     // the CYD boards: radios and screen off so a battery charges faster
    LAST_RUN,        // the CYD boards: how long the previous boot ran, on the SYSTEM page
    PRIVACY,         // PRIVACY MODE: addresses and names masked on screen, on the SYSTEM page
    EXT_SCREEN,      // the Cardputer ADV only: a second panel on the EXT header
    KEY_LIGHT,       // the T-Deck only: its keyboard lit while the screen is on
    DET_STYLE,       // TOP BOXES: the counts on the home screen as ICONS, WORDS or CLASSIC rows
    LAVA_LAMP,       // on the APPEARANCE page, boards with a battery: the home screen's lamp, on or off
    SEASONAL,        // on the APPEARANCE page: AUTO (the December look, Dec 1-26) or OFF
    CLOCK_FORMAT,    // on the DESK MODE page: 12-hour or 24-hour time
    FONTS,           // on the APPEARANCE page: opens the FONTS page
    FONT_MENUS,      // on the FONTS page: list and settings rows
    FONT_TEXT,       // on the FONTS page: running text, headings, info panels
    FONT_BUTTONS,    // on the FONTS page: button labels
    FONT_BUBBLES,    // on the FONTS page: his bubble and the pets' balloons
    FONT_XP,         // on the FONTS page: the XP counter tiles, 1x or 2x
    FONT_PETS,       // on the FONTS page: the pets' balloons
    FONT_TERMINAL,   // on the FONTS page: TERMINAL MODE's LOG
    TEXT_SPEED,      // on the FONTS page: how long words stay up
    FONT_PREVIEW,    // on the FONTS page: a sample of the last kind moved, at its size
    SHARE_LOGS,      // on the SYSTEM page (-DSQW_LOG_SHARE=1 builds): the logs to a computer over WiFi
    ALERT_CARD,      // on the APPEARANCE page: opens the ALERT CARD page
    ALERT_STYLE,     // on the ALERT CARD page: opens the style browser (a live card, arrows to step)
    ALERT_MOTION,    // on the ALERT CARD page: OPEN WITH ANIMATION, yes or no
    ALERT_DESK,      // on the ALERT CARD page: SUNSET BEHIND, yes or no
#if defined(SENSE_CYD_APP)
    SENSING,         // HUMAN SENSING: WiFi motion sensing on the CYD's own radio (opens the screen)
#endif
#if SQW_SPECTRUM
    SPECTRUM,        // the 2.4 GHz band, live: restarts into a mode of its own (ui_spectrum.h)
#endif
    MY_ALERTS,       // MY ALERTS: the owner's own WiFi names to alert on (opens the screen)
    CRYPTID_GUIDE,   // CRYPTID FIELD GUIDE: who has been found, and equipping Mothman (opens the screen)
    // The WARDRIVE page, on the boards that wardrive. WARDRIVE_PAGE is the
    // row that opens it, showing what WARDRIVE is doing; the page itself has
    // the switch (WATCH_WARDRIVE) and these:
    WARDRIVE_PAGE,
    WD_GPS,          // the fix: satellites, or why there is none
    WD_COUNT,        // this drive: networks and Bluetooth devices written
    WD_KEPT,         // the file being written (SD), or how full the watch's log is
    WD_UPLOAD,       // UPLOAD NOW: to WiGLE over the saved WiFi (SQW_WIGLE_UPLOAD)
    WD_AUTO,         // AUTO UPLOAD: OFF, or ON CHARGER
    WD_KEY,          // WIGLE KEY: whose, or how to set it
    WD_LAST,         // LAST UPLOAD: when, and how many rows
    WD_WEB,          // the boards without the upload: it is on squachwatch.com
    // Random encounters: the FIELD JOURNAL row opens its page, which has the
    // ENCOUNTERS setting and one row per kind (JOURNAL_0 + Encounters::Kind).
    JOURNAL,
    ENCOUNTERS,
    FREE_ROLL,       // READY, or how long until the next: selecting it rolls
    JOURNAL_0, JOURNAL_1, JOURNAL_2, JOURNAL_3, JOURNAL_4, JOURNAL_5, JOURNAL_6, JOURNAL_7, JOURNAL_8,
    JOURNAL_9,
    DAILY_RECAP,      // ALERTS: the last 24 hours by kind, on a card at an hour (daily_recap.h)
    NEWS_FEED,        // on the SYSTEM page: real headlines for NEWSROOM, fetched at boot
    RESTORE_DEFAULTS, // on the SYSTEM page: every setting back to new; data and unlocks stay (asks first)
    SERIOUS,          // SERIOUS MODE, first on the main page
    SERIOUS_LOOK,     // ...and its colours, while it is on
    SERIOUS_HOME,     // ...and its home screen: the summary, or the live log
    SHOW_ALL,         // last on the main page: the rows this mode has no use for
    BACK,
    TURNED_OFF,      // first on the list, only while a kind of detection has been switched off by hand
    RADIO_TOOLS,     // under TOOLS on the button pages: HUMAN SENSING and SPECTRUM, which take the radio
    BIG_BUTTONS,     // BIGGER BUTTONS on those pages
    BUTTON_LOOK,     // BUTTON STYLE: how every button is drawn
    SD_SAVE,         // on the SYSTEM page: CARD BACKUP, a copy of settings and unlocks on the SD card
    SD_LOAD,         // ...and LOAD A SAVE, only with a card in (asks first)
    COUNT,
    NONE = 255
};

// The mode Settings was opened from. A mode's list leaves out the rows that do
// nothing in it; the main screen has them all. TERMINAL and SERIOUS MODE are
// read live, since both can be switched from the list itself.
enum class SettingsFrom : uint8_t { HOME, DESK, NEWSROOM };
void uiSettingsFrom(SettingsFrom f);
void uiSettingsToggleShowAll();    // the SHOW ALL row; off again at the next visit
// A mode without Squachy, and SHOW ALL is not on: what only he uses is left out.
bool uiSettingsFunHidden();

void uiSettingsInit(TFT_eSPI& t);
// The switch its rows end in, for a row somewhere else: ends at xRight, over `under`.
void uiSettingsSwitch(TFT_eSPI& t, int xRight, int cy, bool on, uint16_t c, uint16_t under);
// Back from one of Settings' own screens: same page, same scroll (main.cpp
// decides which of the two applies).
void uiSettingsResume(TFT_eSPI& t);
void uiSettingsTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);
void uiSettingsScroll(int delta);     // positive = scroll down
// The scroll bar down the right-hand side (only on a page longer than the
// screen). Part under a touch: 0 none, 1 the up arrow, 2 the down arrow,
// 3 the track. Grab says where on the thumb the finger took hold (pass it
// back to every Drag); Drag moves the page so the thumb sits under the
// finger. Held is the part to draw pressed (0 when the finger lifts).
uint8_t uiSettingsBarPart(TFT_eSPI& t, int x, int y, int screenW, int screenH);
int     uiSettingsBarGrab(TFT_eSPI& t, int y, int screenW, int screenH);
void    uiSettingsBarDrag(TFT_eSPI& t, int y, int grabOffset, int screenW, int screenH);
void    uiSettingsBarHeld(uint8_t part);

// Sub-pages are this same screen with a different list on it, so their rows
// draw and hit-test exactly as they always did. uiSettingsInit() always comes
// back to the main page.
//
// Each page keeps its OWN scroll position, so leaving a page and coming back
// puts you where you were instead of at the top -- the list is long enough
// that losing your place was the most-felt annoyance on this screen.
enum class SettingsPage : uint8_t { MAIN = 0, APPEARANCE = 1, SYSTEM = 2, DESK = 3, WATCH = 4, FONTS = 5, ALERT_CARD = 6, WARDRIVE = 7, JOURNAL = 8, SOUND = 9, SOUND_EACH = 10, COUNT };
// Where UP goes from a page: SOUND_EACH sits inside SOUND and, on the list,
// FONTS inside APPEARANCE; the rest inside MAIN.
SettingsPage uiSettingsParentPage();
void         uiSettingsOpenPage(SettingsPage p);
bool uiSettingsWentUp();     // the last page change was to the parent of the one before
SettingsPage uiSettingsCurrentPage();

// Kept so existing callers read the same. APPEARANCE only.
void uiSettingsOpenAppearance(bool open);


// True when a mode has switched this row off (boring mode, today). A tap on
// one says why rather than silently doing nothing.
bool        uiSettingsRowIsOff(SettingsRow r);

// BACK is pinned to the bottom edge rather than living at the end of the list,
// so leaving never means scrolling to find the way out. True when (x,y) is on
// it -- checked before the row hit test, which cannot see it.
bool uiSettingsTapPinnedBack(TFT_eSPI& t, int x, int y, int screenW, int screenH);
// The DESK MODE page's strip has OK on its left half: out of Settings to the
// desk or the main screen, whichever it was opened from. Check before BACK.
bool uiSettingsTapPinnedOk(int x, int y, int screenW, int screenH);

// Row layout matches whatever uiSettingsTick just drew (same geometry
// function underneath), so call this only against a screen that's
// already showing the settings screen. Needs a live TFT_eSPI& (not
// just the screen dimensions) since row height now depends on actual
// font metrics -- same reasoning as ui_rawscan.cpp's uiRawScanRowAt().
SettingsRow uiSettingsHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH);
// The stepper rows (BRIGHT, VOLUME) carry a real - and + button each. For a
// tap that uiSettingsHitTest put on one of those rows: -1 on the minus, +1
// on the plus, 0 anywhere else on the row -- which does nothing, so a thumb
// resting on the label never nudges the value.
int uiSettingsStepHit(TFT_eSPI& t, int x, int y, int screenW, int screenH);
bool uiSettingsIsStepper(SettingsRow r);

// ---- the Group Cards look (2026-12-12) ----
// A tap that uiSettingsHitTest put on no row may be on a group's strip: fold
// or unfold its card (1), or its RESET chip (2). 0 for neither.
uint8_t uiSettingsHeaderTap(TFT_eSPI& t, int x, int y, int screenW, int screenH);
// Where a finger is resting on the list (the row under it tints), and when
// it lifts (the tint fades). main.cpp calls these every frame it knows.
void uiSettingsPress(int y);
void uiSettingsRelease(uint32_t now);
// The row a tap just acted on: its switch's knob slides, its value blinks.
void uiSettingsNoteChanged(SettingsRow r, uint32_t now);
// A finger resting on a row: what the row does, in full, until it lifts or
// moves. NONE closes it.
void uiSettingsPeek(SettingsRow r, int y);
bool uiSettingsPeeking();
// The boards that aim a cursor: the row it is on and where, so the row's help
// can be shown clear of it. Drawn at once, so call it after the tick.
void uiSettingsCursorHelp(TFT_eSPI& t, SettingsRow r, int y, uint32_t now);
// RESTORE DEFAULTS, after its panel: every setting back to new. The caller
// re-applies what lives outside Settings (backlight, radio bands, the push).
void uiSettingsRestoreDefaults();
// The FONTS page's sliders: a tap on a FONT_ row's - or + steps it, a tap on
// its track jumps to the nearest stop. Call for a tap uiSettingsHitTest put
// on one of those rows.
void uiSettingsFontTap(TFT_eSPI& t, int x, int y, int screenW, int screenH);
// Which kind the preview box shows (Settings::FontKind as a number); a slider
// tap sets it. For the emulator's shots of each.
void uiSettingsSetFontPreview(uint8_t kind);

// ---- confirmation panel ---------------------------------------------------
// Two rows here cannot be taken back by tapping them again: CALIBRATE TOUCH
// throws away a working calibration before it knows the new one is any good,
// and RESET STATS wipes a lifetime count that also gates most of the outfits.
// Both now put a panel up first. It is drawn over the list by uiSettingsTick()
// and hit-tested the same way the log screen's confirm panel is, except that
// the pending row lives in this module rather than in main.cpp -- there is
// nothing main.cpp needs it for between the tap that sets it and the tap that
// answers it.
enum class SettingsConfirmTap { NONE, CONFIRM, CANCEL };

// SettingsRow::NONE clears it. Anything without its own panel text is ignored.
void               uiSettingsSetConfirm(SettingsRow r);
SettingsRow        uiSettingsConfirmRow();
SettingsConfirmTap uiSettingsHitConfirm(int x, int y, int screenW, int screenH);
// The same, but only on the two drawn buttons (NONE everywhere else).
SettingsConfirmTap uiSettingsConfirmButtonAt(int x, int y, int screenW, int screenH);

#if SQW_GRID
// Settings as buttons (ui_settings_grid.inc), instead of the list above. A
// tap is settled by uiCardsPress(); this is what it does: the row to act on,
// or NONE when it was the page's own business. `out`: BACK, out of Settings.
SettingsRow uiSettingsGridTap(TFT_eSPI& t, int x, int y, bool& out);
SettingsRow uiSettingsGridChose();   // a choice just picked from a page of them, once
bool        uiSettingsGridBack();    // one level up; true when that is out of Settings
uint8_t     uiSettingsGridPlace();   // which page is up, and how deep it is
uint8_t     uiSettingsGridDepth();
// MODE's menu: every mode as a button, on the same pages.
enum class GridMode : uint8_t { HOME, NEWS, TERM, DESK, SERIOUS, NONE, GUIDE };   // GUIDE: the field guide, only with one on the card (guide.h)
void        uiSettingsGridModes(GridMode now);
GridMode    uiSettingsGridModeTaken();
#endif
