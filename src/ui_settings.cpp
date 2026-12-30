// SquachWatch-CYD — settings screen implementation
#include "ui_settings.h"
#include "daily_recap.h"
#include "log_share.h"
#include "sd_save.h"
#include "ui_ask.h"
#include "plain_words.h"
#include "box_clip.h"
#include "film_sound.h"
#include "show_memory.h"
#include "gnss.h"
#if !defined(ESP32)
#include <stdlib.h>     // getenv: the emulator's SQUACHSIM_SPEAKER
#endif
#include "wardrive.h"
#include "gps_find.h"
#if SQUACH_LORA
#include "ui_lorachat.h"
#endif
#include "ota_core.h"
#include "ota_wifi.h"
#include "theme.h"
#include "privacy.h"
#include "frame_push.h"
#include "settings.h"
#include "outfit_pack.h"
#include "security.h"
#include "ignore_list.h"
#include "my_alerts.h"
#include "squachy.h"
#include "bingo.h"
#include "dex.h"
#include "ui_dex.h"
#include "ui_clear.h"   // uiClearSampleTile(), for the FONTS preview
#include "alert_skin.h" // the ALERT CARD page's style names
#include "pet.h"        // Pet::drawSampleBalloon(), the same
#include "clock.h"      // LAST UPLOAD's date
#include "wigle_up.h"   // the WARDRIVE page's upload rows
#include "encounters.h" // the FIELD JOURNAL page
#include <Arduino.h>

// Was 16, which put the first row's top edge 4px ABOVE the bottom of the
// title bar's 20px icon box (Theme::ICON_BOX_H) -- so the strip a thumb
// reaches for to open/close this screen overlapped the first row's tap
// target, and the miss landed on whatever sat at the top of the list.
// 32 leaves 12px of clear space under the icons. Shared by computeGeom()
// for both drawing and hit-testing, so the rows and their tap targets
// move together.
static const int TOP_MARGIN = 32;

// One scroll position per page, not one shared: see SettingsPage in the header.
static SettingsPage s_page = SettingsPage::MAIN;
static bool s_narrow = false;    // the StickS3 held upright, from computeGeom()
static int g_scrollFor[(int)SettingsPage::COUNT] = {};   // one per SettingsPage
// The bar's width while it is up, else 0: the pinned BACK strip stops short
// of it. Set by every draw and every bar measurement; the strip's own tap
// test runs after a draw, so it always agrees with what is on the screen.
static int    s_barOnW  = 0;

// ---- the Group Cards look (2026-12-12) --------------------------------------------
// One card per group: a filled strip in the group's colour carries the name,
// an 8x8 glyph and a live summary; the rows sit under it on a near-black
// card with a dim border, two rows of backdrop between neighbours. Picked
// from the Settings Look Lab and sized in the Settings Builder: 31 px rows
// on the 2.8", labels 7 px in, a 41 px switch that says ON or OFF, 33 px
// stepper buttons, a 24% tint under a resting finger.
static const int CARD_X0 = 3;          // the cards' left edge
static int      s_cardX1 = 317;        // their right edge, from setCardSpan()
static int      s_pressY   = -1;       // where a finger is resting on the list, or -1
static int      s_pressUpY = -1;       // where it lifted: the tint fades out from there
static uint32_t s_pressUpMs = 0;
static SettingsRow s_animRow = SettingsRow::NONE;   // the row tapped last: its knob slides, its value blinks
static uint32_t s_animAt   = 0;
static uint32_t s_nowMs    = 0;        // the tick's clock, for the drawing helpers
static uint16_t s_rowFill  = 0;        // the card fill under the row being drawn (text backing)
static bool     s_rowLast  = false;    // ...and whether it closes the card
static uint16_t s_folded   = 0;        // RowGroupId bits: a folded group shows its strip alone
static bool     s_foldLoaded = false;
static int cardGap() { return Theme::compact() ? 3 : 6; }
// The BACK card is a little taller than the old strip: a 30 px button on the 2.8".
static int backH(int w) { return Theme::pinnedBackH(w) + (Theme::compact() ? 0 : 4); }
static void setCardSpan(int listW, int screenW) { s_cardX1 = listW - (listW < screenW ? 8 : 3); }
// `pct` percent of `c` over `base` (Theme::blend moves c toward base by t/256).
static uint16_t mix(uint16_t c, uint16_t base, int pct) { return Theme::blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }
static uint16_t dimOf(uint16_t c) { return mix(c, Theme::BG, 42); }
#define g_scroll (g_scrollFor[(uint8_t)s_page])

// BACK is pinned along the bottom now. Height of that strip, reserved out of
// the body so the last row cannot hide underneath it.
// Its own copy, kept in step with Theme's -- the list stops above this
// strip, so a disagreement puts the last row under it, untappable.
#define PINNED_BACK_H (Theme::pinnedBackH(screenW))

// Whether a watch/hunt target exists. Set every tick from the engine, read by
// buildDisplayList() -- which has no engine of its own, and is called by the
// hit test as well as the draw. Same pattern ui_clear.cpp uses for its crowd.
static bool s_hasWatch = false, s_hasHunt = false;
static char s_watchLabel[24] = "", s_huntLabel[24] = "";
// The DEX row's count, for the same reason.
static uint8_t s_dexCaught = 0;

// Fixed display order, grouped so a colored section header can sit
// above each cluster (see groupFor()/RowGroupId below) -- CALIBRATE/
// DIAGNOSTICS used to sit between BEHAVIOR and SQUACHY rows, which
// only worked because nothing before this cared about contiguous
// groups. Squachy-only rows (customizing a character "boring mode"
// has turned off) are filtered out by visibleRows() below rather than
// removed here, so their SettingsRow values stay stable regardless of
// which mode is active.
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(MARAUDER_V8) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(ZLX_ESP32_2) || defined(CYD40) || defined(WS_S3_AMOLED175) || defined(CORES3) || (defined(CARDPUTER_ADV) && !defined(SQUACHSIM)) || defined(NMTECH28) || defined(WAVESHARE_C5) || (defined(TAB5) && !defined(CROWPANEL_P4))
void boardBatteryLine(char* out, size_t n);    // main.cpp: the divider on GPIO9
#endif
#if defined(TWATCH_S3)
void twatchBatteryLine(char* out, size_t n);   // main.cpp, where the power chip lives
uint8_t twatchGpsState();                      // main.cpp: 0 off, 1 starting, 2 no fix, 3 fix
int  twatchChipC();                            // main.cpp: the chip's temperature, cached
#endif

#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(MARAUDER_V8) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(NMTECH28) || defined(WS_C5_35) || defined(WAVESHARE_C5) || defined(CORES3) || (defined(CARDPUTER_ADV) && !defined(SQUACHSIM)) || defined(WS_S3_AMOLED175) || defined(ZLX_ESP32_2) || (defined(TAB5) && !defined(CROWPANEL_P4))
#define BATTERY_ROW 1       // BOARD BATTERY is a page of its own on these
#else
#define BATTERY_ROW 0
#endif

static const SettingsRow ALL_ROWS[] = {
#if SQW_SERIOUS
    SettingsRow::SERIOUS, SettingsRow::SERIOUS_LOOK, SettingsRow::SERIOUS_HOME,
#endif
#if defined(TWATCH_S3)
    // The watch's own page, first: what only a watch has to think about grew
    // to ten rows, so the main list carries one row that opens it.
    SettingsRow::WATCH_SETTINGS,
#endif
#if defined(STICKS3)
    // NEWSROOM and TERMINAL MODE have a button everywhere else (MODE, bottom
    // right); the StickS3's is FOB, so their ways in are here.
    SettingsRow::NEWSROOM, SettingsRow::BORING_MODE,
#endif
    SettingsRow::CONFIDENCE, SettingsRow::AUTO_QUIET,
#if defined(CROWPANEL7)
    // Beside ALERT FILTER and AUTO SNOOZE because it is about alerts: one
    // switch, not a page of knobs like the light. Compiled only for the
    // board with a buzzer, so the emulator (no board macro) never lists it.
    SettingsRow::BUZZER,
#endif
#if SQW_SOUND_ROWS
    // The speaker, in the buzzer's seat: opens the SOUND page.
    SettingsRow::SOUND,
#endif
#if SQW_WIFI_5G
    // What the sniffer listens to, beside what it does with what it hears.
    // Only on a chip that has 5 GHz, so every other board's list is as it was.
    SettingsRow::WIFI_BANDS,
#endif
    SettingsRow::DETECTION_FILTER,
    // The owner's own WiFi names, between what the board filters out and
    // what it has been told to ignore.
    SettingsRow::MY_ALERTS,
    SettingsRow::DAILY_RECAP,
    SettingsRow::IGNORED_DEVICES,
#if defined(SENSE_CYD_APP)
    // Beside what the detector listens for: what the board's radio senses
    // (the detector paused while HUMAN SENSING is up).
    SettingsRow::SENSING,
#endif
#if SQW_SPECTRUM
    SettingsRow::SPECTRUM,
#endif
#if defined(CARDPUTER_ADV)
    SettingsRow::EXT_SCREEN,
#endif
    // APPEARANCE opens the display page -- see APPEARANCE_ROWS. It sat at the
    // very top of this list, which put it under the first thumb that opened
    // the screen and got pressed by accident. Down here with SQUACHMESH it is
    // beside the other row that opens a page rather than changing a value.
#if defined(SQW_SMALL)
    // The small boards keep PET out here, not a page down: it is the one
    // switch for the companion, which is OFF until someone picks one.
    SettingsRow::PET,
#endif
    SettingsRow::APPEARANCE,
#if SQUACH_MESH
    // One row, not two: NAME moved inside the SquachMesh menu, which is a
    // row back on a list carrying twenty-five with three colliding in
    // portrait.
    SettingsRow::SQUACHMESH,
#endif
    // SIZE, OUTFIT, PET and SHADES COLOR all live on the APPEARANCE page now
    // -- see APPEARANCE_ROWS. Everything about how he LOOKS is on one page;
    // what stays here is what he DOES.
    SettingsRow::REPLAY_INTRO, SettingsRow::SHOW_OFF, SettingsRow::VIEW_DIARY,
    SettingsRow::BINGO, SettingsRow::DEX, SettingsRow::CRYPTID_GUIDE,
#if SQUACH_MESH
    SettingsRow::JOURNAL,   // random encounters: who has turned up, and how often they roll
#endif
#if !defined(STICKS3)   // the StickS3 has FOB MODE on the main screen in its place
    SettingsRow::DESK_MODE,
#endif
    SettingsRow::POWER_SAVER,
#if defined(CYD_GPS)
    SettingsRow::WARDRIVE_PAGE,    // WARDRIVE and what it is doing; opens the WARDRIVE page
#endif
#if defined(ESP32) && !defined(TWATCH_S3)
    SettingsRow::CHARGE_MODE,
#endif
#if !defined(STICKS3)   // a fob that keeps no log has nothing to lock, and a PIN on two buttons is misery
    SettingsRow::SECURITY,
#endif
    // CALIBRATE, CHECK COLORS, DIAGNOSTICS and RESET STATS moved behind the
    // SYSTEM row -- see SYSTEM_ROWS. They are the four you touch once a year,
    // and they were sitting below everything you actually adjust.
    SettingsRow::SYSTEM,
    SettingsRow::SHOW_ALL,   // only in a mode that leaves rows out
    // No BACK here: it is pinned to the bottom edge instead, so it is reachable
    // from anywhere in the list rather than only from the end of it.
};
static const uint8_t ALL_ROWS_N = sizeof(ALL_ROWS) / sizeof(ALL_ROWS[0]);

// The APPEARANCE page: everything about how HE looks, then everything about
// how the SCREEN looks. The Legend's aura only gets a row once he has an aura
// to put out.
static const SettingsRow APPEARANCE_ROWS[] = {
    // How HE looks comes first -- these are the rows people open this page to
    // change, and they were a scroll away on the main list. AURA only
    // appears once it has been earned; see buildDisplayList().
    SettingsRow::SQUACHY_SIZE, SettingsRow::STAR_LOOK, SettingsRow::OUTFIT,
#if !defined(SQW_SMALL)   // on the main list there, where it can be found
    SettingsRow::PET,
#endif
    SettingsRow::SHADES_COLOR, SettingsRow::BANTER, SettingsRow::AURA,
#if SQUACH_MESH
    // Who turns up on his screen: the dice, here as well as on the FIELD
    // JOURNAL page, because this is where people look to switch them off.
    SettingsRow::ENCOUNTERS,
#endif
    // Then how the SCREEN looks.
    SettingsRow::THEME, SettingsRow::BACKGROUND, SettingsRow::BACKGROUND_LOCK, SettingsRow::DET_STYLE,
    SettingsRow::LAVA_LAMP, SettingsRow::SEASONAL, SettingsRow::BRIGHTNESS,
#if defined(TDECK_PLUS)
    SettingsRow::KEY_LIGHT,
#endif
    SettingsRow::INVERT, SettingsRow::RGB_SWAP, SettingsRow::ROTATION_LOCK,
    // And the one light that is not on the screen at all.
    SettingsRow::STATUS_LIGHT,
    // How big the words are, on a page of its own.
    SettingsRow::FONTS,
#if !defined(SQW_SMALL) && !defined(TWATCH_S3)
    // The alert card's window: a page of its own. Not on the boards whose
    // screens are too small for a window -- they always draw TRAIL.
    SettingsRow::ALERT_CARD,
#endif
};

// The ALERT CARD page: which window (STYLE opens a live card to step through
// them, the way OUTFIT does), whether it opens with its animation, and
// whether the sunset is behind it.
static const SettingsRow ALERT_ROWS[] = {
    SettingsRow::ALERT_STYLE, SettingsRow::ALERT_MOTION, SettingsRow::ALERT_DESK,
};
static const uint8_t ALERT_ROWS_N = sizeof(ALERT_ROWS) / sizeof(ALERT_ROWS[0]);

#if SQUACH_MESH
// The FIELD JOURNAL page: how often the dice roll, then every kind of
// encounter -- a name once met, "???" until then.
static const SettingsRow JOURNAL_ROWS[] = {
    SettingsRow::ENCOUNTERS,
    SettingsRow::FREE_ROLL,
    SettingsRow::JOURNAL_0, SettingsRow::JOURNAL_1, SettingsRow::JOURNAL_2, SettingsRow::JOURNAL_3, SettingsRow::JOURNAL_4,
    SettingsRow::JOURNAL_5, SettingsRow::JOURNAL_6, SettingsRow::JOURNAL_7, SettingsRow::JOURNAL_8,
    SettingsRow::JOURNAL_9,
};
static const uint8_t JOURNAL_ROWS_N = sizeof(JOURNAL_ROWS) / sizeof(JOURNAL_ROWS[0]);
#endif

#if defined(CYD_GPS) || defined(TWATCH_S3)
// The WARDRIVE page: the switch, what it is doing, and where the log goes --
// to WiGLE over the WiFi on the boards with room for it, through
// squachwatch.com on the rest.
static const SettingsRow WD_ROWS[] = {
    SettingsRow::WATCH_WARDRIVE, SettingsRow::WD_GPS, SettingsRow::WD_COUNT, SettingsRow::WD_KEPT,
#if defined(CARDPUTER_ADV) && defined(CYD_GPS)
    SettingsRow::WARDRIVE_SOUND,
#endif
#if SQW_WIGLE_UPLOAD
    SettingsRow::WD_UPLOAD, SettingsRow::WD_AUTO, SettingsRow::WD_KEY, SettingsRow::WD_LAST,
#else
    SettingsRow::WD_WEB,
#endif
};
static const uint8_t WD_ROWS_N = sizeof(WD_ROWS) / sizeof(WD_ROWS[0]);
#endif

#if SQW_SOUND_ROWS
// The SOUND page: the board's own sounds, then the show's.
static const SettingsRow SOUND_ROWS[] = {
    SettingsRow::SOUND_MODE, SettingsRow::SOUND_VOLUME, SettingsRow::SOUND_SET, SettingsRow::SOUND_EACH, SettingsRow::SOUND_OFTEN,
#if defined(CARDPUTER_ADV) && defined(CYD_GPS)
    SettingsRow::WARDRIVE_SOUND,
#endif
#if SQW_FILM_SOUND || !defined(ESP32)
    SettingsRow::SHOW_SOUND, SettingsRow::SHOW_VOLUME, SettingsRow::SHOW_BUMPERS,
#endif
};
static const uint8_t SOUND_ROWS_N = sizeof(SOUND_ROWS) / sizeof(SOUND_ROWS[0]);
static bool isSoundEv(SettingsRow r) { return r >= SettingsRow::SOUND_EV0 && r <= SettingsRow::SOUND_EV_LAST; }
static uint8_t soundEv(SettingsRow r) { return (uint8_t)((uint8_t)r - (uint8_t)SettingsRow::SOUND_EV0); }
// PICK EACH SOUND: the events this board has, less the ones nothing makes in a mode without Squachy.
static uint8_t soundEvRows(SettingsRow* out) {
    uint8_t n = 0;
    for (uint8_t e = 0; e < SoundKit::EV_COUNT; e++) {
#if !defined(CARDPUTER_ADV) || !defined(CYD_GPS)
        if (e == SoundKit::EV_FIX || e == SoundKit::EV_LOST) continue;
#endif
#if !SQUACH_MESH
        if (e == SoundKit::EV_SQUAD || e == SoundKit::EV_VISIT) continue;
#endif
        if (uiSettingsFunHidden() && (e == SoundKit::EV_VISIT || e == SoundKit::EV_THROW || e == SoundKit::EV_LAND)) continue;
        out[n++] = (SettingsRow)((uint8_t)SettingsRow::SOUND_EV0 + e);
    }
    return n;
}
#endif

// The FONTS page: one row per kind of text. A kind this board can show at
// only one size is left off (see buildDisplayList()).
static const SettingsRow FONT_ROWS[] = {
    SettingsRow::FONT_MENUS, SettingsRow::FONT_TEXT, SettingsRow::FONT_BUTTONS, SettingsRow::FONT_BUBBLES,
    SettingsRow::FONT_PETS, SettingsRow::FONT_XP, SettingsRow::FONT_TERMINAL,
    SettingsRow::TEXT_SPEED,
};
static const uint8_t FONT_ROWS_N = sizeof(FONT_ROWS) / sizeof(FONT_ROWS[0]);
static bool isFontRow(SettingsRow r) {
    return r == SettingsRow::FONT_MENUS || r == SettingsRow::FONT_TEXT ||
           r == SettingsRow::FONT_BUTTONS || r == SettingsRow::FONT_BUBBLES || r == SettingsRow::FONT_XP || r == SettingsRow::FONT_PETS ||
           r == SettingsRow::FONT_TERMINAL;
}
// Which kind the preview shows: the one moved last.
static Settings::FontKind s_previewKind = Settings::FontKind::MENUS;
static Settings::FontKind fontKindFor(SettingsRow r) {
    switch (r) {
        case SettingsRow::FONT_TEXT:    return Settings::FontKind::TEXT;
        case SettingsRow::FONT_BUTTONS: return Settings::FontKind::BUTTONS;
        case SettingsRow::FONT_BUBBLES: return Settings::FontKind::BUBBLES;
        case SettingsRow::FONT_XP:      return Settings::FontKind::XP_TILES;
        case SettingsRow::FONT_PETS:    return Settings::FontKind::PETS;
        case SettingsRow::FONT_TERMINAL: return Settings::FontKind::TERMINAL;
        default:                        return Settings::FontKind::MENUS;
    }
}

#if defined(TWATCH_S3)
// The WATCH SETTINGS page: the battery first (a reading), then the knobs that
// decide how long it lasts, then the buzz, then the tools.
static const SettingsRow WATCH_ROWS[] = {
    SettingsRow::WATCH_BATTERY, SettingsRow::WARDRIVE_PAGE, SettingsRow::WATCH_QUIET_TAGS,
#if SQUACH_LORA
    SettingsRow::WATCH_LORA_CHATS, SettingsRow::WATCH_LORA,
#endif
    SettingsRow::WATCH_RADIO, SettingsRow::WATCH_LISTEN,
    SettingsRow::WATCH_IDLE_CPU, SettingsRow::WATCH_BUZZ,
    SettingsRow::WATCH_TEMP,
};
static const uint8_t WATCH_ROWS_N = sizeof(WATCH_ROWS) / sizeof(WATCH_ROWS[0]);
#endif

// The SYSTEM page: the rarely-needed machinery, off the main list.
static const SettingsRow SYSTEM_ROWS[] = {
    SettingsRow::PRIVACY,
#if BATTERY_ROW
    SettingsRow::BOARD_BATTERY,
#endif
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    // The T-Deck's LoRa radio: the watch's two rows, on the page it has, and
    // its own LORA TX (it has a keyboard to type with).
    SettingsRow::WATCH_LORA_CHATS, SettingsRow::WATCH_LORA, SettingsRow::LORA_TX,
#endif
#if defined(ESP32) && !defined(TWATCH_S3)
    SettingsRow::LAST_RUN,
#endif
#if !defined(SQW_SMALL)   // no touch panel to calibrate on the StickS3 or the Cardputer
    SettingsRow::CALIBRATE,
#endif
    SettingsRow::CHECK_COLORS,
    SettingsRow::DIAGNOSTICS, SettingsRow::UPDATE_FIRMWARE, SettingsRow::UPDATE_CHECK,
#if !defined(STICKS3)   // no WiFi password on two buttons: the StickS3 updates over Bluetooth
    SettingsRow::WIFI_NETWORKS,
    SettingsRow::NEWS_FEED,
#endif
#if SQW_SD_SAVE
    SettingsRow::SD_SAVE, SettingsRow::SD_LOAD,
#endif
#if SQW_LOG_SHARE
    SettingsRow::SHARE_LOGS,
#endif
    SettingsRow::RESET_STATS,
    SettingsRow::RESTORE_DEFAULTS,
};
static const uint8_t SYSTEM_ROWS_N = sizeof(SYSTEM_ROWS) / sizeof(SYSTEM_ROWS[0]);

// The DESK SETTINGS page: everything about the desk in one place, so it can
// grow. How it looks first; then who is on it. (Its OPEN row went when the
// main screen's MODE button became the way in.)
static const SettingsRow DESK_ROWS[] = {
    SettingsRow::DESK_BACKGROUND,
    SettingsRow::CLOCK_FONT, SettingsRow::CLOCK_SIZE, SettingsRow::CLOCK_BACKDROP,
    SettingsRow::CLOCK_FORMAT,
    SettingsRow::DESK_ALERT,
    SettingsRow::TIME_ZONE,
#if SQUACH_MESH
    SettingsRow::DESK_SQUAD, SettingsRow::DESK_CROWD, SettingsRow::DESK_VISIT,
#endif
};
static const uint8_t DESK_ROWS_N = sizeof(DESK_ROWS) / sizeof(DESK_ROWS[0]);
static const uint8_t APPEARANCE_ROWS_N = sizeof(APPEARANCE_ROWS) / sizeof(APPEARANCE_ROWS[0]);
// The display buffers below are sized off the longest of the lists (the
// DESK MODE page's is checked against it just below).
// It used to be the main one, until that list lost its NICKNAME row and
// the APPEARANCE page outgrew it.
static const uint8_t LIST_MAX_N = APPEARANCE_ROWS_N > ALL_ROWS_N ? APPEARANCE_ROWS_N : ALL_ROWS_N;
static_assert(SYSTEM_ROWS_N <= LIST_MAX_N, "the display list is sized off LIST_MAX_N");
static_assert(DESK_ROWS_N <= LIST_MAX_N, "the display list is sized off LIST_MAX_N");
#if defined(TWATCH_S3)
static_assert(WATCH_ROWS_N <= LIST_MAX_N, "the display list is sized off LIST_MAX_N");
#endif
#if SQW_SOUND_ROWS
static_assert(SoundKit::EV_COUNT <= LIST_MAX_N, "the display list is sized off LIST_MAX_N");
#endif
// Kept as a thin shim over s_page so nothing that reads it has to change.
#define s_appearance (s_page == SettingsPage::APPEARANCE)

// ---- what each mode leaves off the list ----
//
// A row that does nothing in the mode Settings was opened from only makes the
// list longer. The main screen lists everything; the desk, NEWSROOM and
// TERMINAL MODE end with SHOW ALL, so nobody looking for OUTFIT is left
// wondering where it went. SERIOUS MODE has no such row: it is meant to look
// like the fun was never there, and its own switch is first on the list.
//
// PET and AURA before they are earned are different: they stay hidden whatever
// this says (see buildDisplayList), because naming them gives the secret away.
static SettingsFrom s_from = SettingsFrom::HOME;
static bool s_showAll = false;
void uiSettingsFrom(SettingsFrom f) { s_from = f; }
void uiSettingsToggleShowAll()      { s_showAll = !s_showAll; }

// The show's sound rows: only NEWSROOM and the main screen's list have a use
// for them.
static bool isShowSoundRow(SettingsRow r) {
#if SQW_SOUND_ROWS
    return r == SettingsRow::SHOW_SOUND || r == SettingsRow::SHOW_VOLUME || r == SettingsRow::SHOW_BUMPERS;
#else
    (void)r; return false;
#endif
}
// The main screen's own furniture and the Squachy collections: nothing away
// from the main screen draws them.
static bool isHomeOnlyRow(SettingsRow r) {
    switch (r) {
        case SettingsRow::REPLAY_INTRO: case SettingsRow::SHOW_OFF: case SettingsRow::SQUACHY_SIZE: case SettingsRow::STAR_LOOK: case SettingsRow::BANTER:
        case SettingsRow::VIEW_DIARY: case SettingsRow::BINGO: case SettingsRow::DEX: case SettingsRow::CRYPTID_GUIDE:
        case SettingsRow::JOURNAL: case SettingsRow::ENCOUNTERS: case SettingsRow::DET_STYLE: case SettingsRow::LAVA_LAMP:
        case SettingsRow::FONT_XP: return true;
        default: return false;
    }
}
// Anything with Squachy in it, for the two modes without him.
static bool isFunRow(SettingsRow r) {
    if (isHomeOnlyRow(r) || isShowSoundRow(r)) return true;
    switch (r) {
        case SettingsRow::SQUACHY_NAME: case SettingsRow::SHADES_COLOR: case SettingsRow::OUTFIT: case SettingsRow::PET: case SettingsRow::AURA:
        case SettingsRow::SEASONAL: case SettingsRow::NEWS_FEED: case SettingsRow::FONT_BUBBLES: case SettingsRow::FONT_PETS: return true;
        default: return false;
    }
}
static bool modeLeavesOut(SettingsRow r) {
#if SQW_SERIOUS
    if (Settings::serious()) {
        if (isFunRow(r)) return true;
        switch (r) {   // the looks it replaces with its own, on the desk too
            case SettingsRow::THEME: case SettingsRow::BACKGROUND: case SettingsRow::BACKGROUND_LOCK: case SettingsRow::BORING_MODE: case SettingsRow::ALERT_CARD: case SettingsRow::BUTTON_LOOK:
            case SettingsRow::DESK_BACKGROUND: case SettingsRow::CLOCK_FONT: case SettingsRow::CLOCK_SIZE: case SettingsRow::CLOCK_BACKDROP:
            case SettingsRow::DESK_SQUAD: case SettingsRow::DESK_CROWD: case SettingsRow::DESK_VISIT: return true;
            default: return false;
        }
    }
#endif
    if (Settings::boringMode()) return isFunRow(r);
    switch (s_from) {
        case SettingsFrom::NEWSROOM: return isHomeOnlyRow(r) || r == SettingsRow::OUTFIT || r == SettingsRow::DESK_MODE || r == SettingsRow::FONT_TERMINAL;
        case SettingsFrom::DESK:     return isHomeOnlyRow(r) || isShowSoundRow(r) || r == SettingsRow::PET || r == SettingsRow::NEWS_FEED ||
                                            r == SettingsRow::FONT_PETS || r == SettingsRow::FONT_TERMINAL;
        default:                     return false;
    }
}
// Is there anything for SHOW ALL to show? True of the three modes that leave
// rows out and can bring them back.
static bool modeTrims() { return !Settings::serious() && (Settings::boringMode() || s_from != SettingsFrom::HOME); }
bool uiSettingsFunHidden() { return Settings::boringMode() && !(s_showAll && modeTrims()); }

// Rows TERMINAL MODE has switched off: with SHOW ALL on they are drawn grey,
// with the reason in place of the value.
static bool isSquachyOnlyRow(SettingsRow r) {
    if (Settings::serious()) return false;   // gone from the list instead
    return r == SettingsRow::REPLAY_INTRO || r == SettingsRow::SHOW_OFF ||
           r == SettingsRow::SQUACHY_NAME ||
           // NOT Appearance: it is the only way to theme, background,
           // brightness, invert, colour order and rotation lock, none of which
           // are about Squachy. Listed here for one hour and boring mode lost
           // its brightness control -- see groupFor(), which moves the row to
           // SYSTEM in that mode instead of hiding it.
           // Nor SQUACHMESH: messages and Heads-Ups arrive in every mode.
           r == SettingsRow::SHADES_COLOR || r == SettingsRow::SQUACHY_SIZE ||
           r == SettingsRow::OUTFIT ||
           r == SettingsRow::PET || r == SettingsRow::AURA || r == SettingsRow::STAR_LOOK;
}

enum class RowGroupId : uint8_t { APPEARANCE, BEHAVIOR, SQUACHY, SYSTEM, DESK, SQUAD, WATCH, FONTS, ALERTS, WARDRIVE, JOURNAL, SOUNDS, SHOW };
static RowGroupId s_rowGroup = RowGroupId::SYSTEM;  // the row being drawn: its group...
static uint16_t foldBit(RowGroupId g) { return (uint16_t)(1u << (uint8_t)g); }

static RowGroupId groupFor(SettingsRow r) {
    if (r == SettingsRow::TURNED_OFF) return RowGroupId::BEHAVIOR;
    // Appearance sits with the Squachy rows because that is where it was asked
    // for and where a thumb opening this screen will not hit it by accident.
    // Boring mode filters every OTHER row in that group, though, and a lone
    // "APPEARANCE" under a SQUACHY heading in a mode with no Squachy reads as
    // a leftover. It goes to SYSTEM there -- still reachable, which is the
    // part that matters, since the display rows live behind it.
    if (r == SettingsRow::APPEARANCE && Settings::boringMode()) return RowGroupId::SYSTEM;
#if defined(CYD_GPS)
    // Under its neighbor's heading: a CYD has no WATCH heading.
    if (r == SettingsRow::WARDRIVE_PAGE) return groupFor(SettingsRow::POWER_SAVER);
#endif
    switch (r) {
        case SettingsRow::WATCH_WARDRIVE: case SettingsRow::WD_GPS: case SettingsRow::WD_COUNT:
        case SettingsRow::WD_KEPT: case SettingsRow::WD_UPLOAD: case SettingsRow::WD_AUTO:
        case SettingsRow::WD_KEY: case SettingsRow::WD_LAST: case SettingsRow::WD_WEB:
#if defined(CARDPUTER_ADV)
        case SettingsRow::WARDRIVE_SOUND:
#endif
            if (s_page == SettingsPage::WARDRIVE) return RowGroupId::WARDRIVE;
            if (s_page == SettingsPage::SOUND) return RowGroupId::SOUNDS;
            break;
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND_MODE: case SettingsRow::SOUND_VOLUME: case SettingsRow::SOUND_SET:
        case SettingsRow::SOUND_EACH: case SettingsRow::SOUND_OFTEN:
            return RowGroupId::SOUNDS;
        case SettingsRow::SHOW_SOUND: case SettingsRow::SHOW_VOLUME: case SettingsRow::SHOW_BUMPERS:
            return RowGroupId::SHOW;
#endif
        case SettingsRow::ENCOUNTERS:
            return s_page == SettingsPage::JOURNAL ? RowGroupId::JOURNAL : RowGroupId::APPEARANCE;
        case SettingsRow::FREE_ROLL:
            return RowGroupId::JOURNAL;
        case SettingsRow::JOURNAL:
            return groupFor(SettingsRow::DEX);
        default:
            if (r >= SettingsRow::JOURNAL_0 && r <= SettingsRow::JOURNAL_9) return RowGroupId::JOURNAL;
#if SQW_SOUND_ROWS
            if (isSoundEv(r)) return RowGroupId::SOUNDS;
#endif
            break;
    }
    switch (r) {
        case SettingsRow::WATCH_BATTERY:
        case SettingsRow::WATCH_RADIO:
        case SettingsRow::WATCH_LISTEN:
        case SettingsRow::WATCH_IDLE_CPU:
        case SettingsRow::WATCH_BUZZ:
        case SettingsRow::WATCH_SETTINGS:
        case SettingsRow::WATCH_TEMP:
        case SettingsRow::WARDRIVE_PAGE:
        case SettingsRow::WATCH_LORA:
        case SettingsRow::WATCH_LORA_CHATS:
        case SettingsRow::LORA_TX:
        case SettingsRow::WATCH_QUIET_TAGS:
            return RowGroupId::WATCH;
        // TIME ZONE sat on the SYSTEM page too, the same setting twice. Only
        // the clock reads it, so it lives with the clock.
        case SettingsRow::TIME_ZONE:
        case SettingsRow::DESK_OPEN:
        case SettingsRow::DESK_BACKGROUND:
        case SettingsRow::CLOCK_FONT:
        case SettingsRow::CLOCK_SIZE:
        case SettingsRow::CLOCK_BACKDROP:
        case SettingsRow::CLOCK_FORMAT:
        case SettingsRow::DESK_ALERT:
            return RowGroupId::DESK;
        case SettingsRow::DESK_SQUAD:
        case SettingsRow::DESK_CROWD:
        case SettingsRow::DESK_VISIT:
            return RowGroupId::SQUAD;
        case SettingsRow::THEME:
        case SettingsRow::BACKGROUND:
        case SettingsRow::BACKGROUND_LOCK:
        case SettingsRow::BRIGHTNESS:
        case SettingsRow::INVERT:
        case SettingsRow::RGB_SWAP:
        case SettingsRow::ROTATION_LOCK:
        case SettingsRow::STATUS_LIGHT:
        case SettingsRow::SHADES_COLOR:
        case SettingsRow::AURA:
        case SettingsRow::STAR_LOOK:
        // SIZE, OUTFIT and PET moved onto the APPEARANCE page with the rest of
        // how he looks. They answer APPEARANCE rather than SQUACHY so the page
        // draws under one header instead of splitting in two.
        case SettingsRow::SQUACHY_SIZE:
        case SettingsRow::OUTFIT:
        case SettingsRow::PET:
        case SettingsRow::BANTER:
        case SettingsRow::DET_STYLE:
        case SettingsRow::LAVA_LAMP:
        case SettingsRow::KEY_LIGHT:
        case SettingsRow::SEASONAL:
        case SettingsRow::FONTS:
        case SettingsRow::ALERT_CARD:
            return RowGroupId::APPEARANCE;
        case SettingsRow::ALERT_STYLE:
        case SettingsRow::ALERT_MOTION:
        case SettingsRow::ALERT_DESK:
            return RowGroupId::ALERTS;
        case SettingsRow::FONT_MENUS:
        case SettingsRow::FONT_TEXT:
        case SettingsRow::FONT_BUTTONS:
        case SettingsRow::FONT_BUBBLES:
        case SettingsRow::FONT_XP:
        case SettingsRow::FONT_PETS:
        case SettingsRow::FONT_TERMINAL:
        case SettingsRow::TEXT_SPEED:
        case SettingsRow::FONT_PREVIEW:
            return RowGroupId::FONTS;
        case SettingsRow::SERIOUS:
        case SettingsRow::SERIOUS_LOOK:
        case SettingsRow::SERIOUS_HOME:
        case SettingsRow::BORING_MODE:
        case SettingsRow::NEWSROOM:
        case SettingsRow::CONFIDENCE:
        case SettingsRow::AUTO_QUIET:
#if defined(CROWPANEL7)
        case SettingsRow::BUZZER:
#endif
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND:
#endif
#if SQW_WIFI_5G
        case SettingsRow::WIFI_BANDS:
#endif
        case SettingsRow::DETECTION_FILTER:
        case SettingsRow::MY_ALERTS:
        case SettingsRow::IGNORED_DEVICES:
#if defined(SENSE_CYD_APP)
        case SettingsRow::SENSING:
#endif
#if SQW_SPECTRUM
        case SettingsRow::SPECTRUM:
#endif
            return RowGroupId::BEHAVIOR;
        case SettingsRow::SQUACHY_NAME:
        case SettingsRow::APPEARANCE:
        case SettingsRow::SQUACHMESH:
        case SettingsRow::REPLAY_INTRO:
        case SettingsRow::VIEW_DIARY:
        case SettingsRow::BINGO:
        case SettingsRow::DEX:
        case SettingsRow::CRYPTID_GUIDE:
        case SettingsRow::DESK_MODE:
        case SettingsRow::SHOW_OFF:
            return RowGroupId::SQUACHY;
        default:  // CALIBRATE, CHECK_COLORS, DIAGNOSTICS, RESET_STATS, BACK
            return RowGroupId::SYSTEM;
    }
}

static const char* groupName(RowGroupId g) {
    switch (g) {
        case RowGroupId::APPEARANCE: return "APPEARANCE";
        case RowGroupId::BEHAVIOR:   return "BEHAVIOR";
        case RowGroupId::SQUACHY:    return Settings::boringMode() ? "SQUAD AND DESK" : "SQUACHY";
        case RowGroupId::DESK:       return "DESK";
        case RowGroupId::SQUAD:      return "SQUAD";
        case RowGroupId::FONTS:      return "TEXT SIZE";
        case RowGroupId::ALERTS:     return "ALERT CARD";
        case RowGroupId::WARDRIVE:   return "WARDRIVE";
        case RowGroupId::JOURNAL:    return "FIELD JOURNAL";
        case RowGroupId::SOUNDS:     return s_page == SettingsPage::SOUND_EACH ? "TAP TO CHANGE" : s_narrow ? "DEVICE" : "DEVICE SOUNDS";
        case RowGroupId::SHOW:       return s_narrow ? "MOVIES" : "MOVIES AND BUMPERS";
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)
        case RowGroupId::WATCH:      return "LORA";    // the T-Deck has the watch's LoRa rows and nothing else of the watch's
#else
        case RowGroupId::WATCH:      return "WATCH";
#endif
        default:                     return "SYSTEM";
    }
}

// Picked from colors already in the palette -- nothing new to invent,
// and it means a custom theme preset re-tints these along with
// everything else instead of clashing with it.
static uint16_t groupColor(RowGroupId g) {
    if (Settings::serious()) return Theme::AMBER;
    switch (g) {
        case RowGroupId::APPEARANCE: return Theme::CYAN;
        case RowGroupId::BEHAVIOR:   return Theme::AMBER;
        case RowGroupId::SQUACHY:    return Theme::VAPOR_PINK;
        case RowGroupId::DESK:       return Theme::CYAN;
        case RowGroupId::SQUAD:      return Theme::GREEN;
        case RowGroupId::FONTS:      return Theme::CYAN;
        case RowGroupId::ALERTS:     return Theme::PINK;
        case RowGroupId::WARDRIVE:   return Theme::GREEN;
        case RowGroupId::JOURNAL:    return Theme::AMBER;
        case RowGroupId::SOUNDS:     return Theme::CYAN;
        case RowGroupId::SHOW:       return Theme::VAPOR_PINK;
        case RowGroupId::WATCH:      return Theme::AMBER;
        default:                     return Theme::VAPOR_PURPLE;
    }
}

// One entry per thing actually drawn -- a header or a row -- built
// fresh each tick from whatever visibleRows() currently allows (mode-
// dependent) so a header only ever appears above a group that
// actually has visible rows in it. Shared by drawing and hit-testing
// so a tap always lands on whatever's actually on screen.
struct DisplayItem {
    bool       isHeader;
    RowGroupId group;
    SettingsRow row;   // only meaningful when !isHeader
};

// Is this row for this board, and for what its owner has earned? The modes
// are another matter: modeLeavesOut().
static bool rowHere(SettingsRow r) {
#if SQW_GRID
    if (r == SettingsRow::TURNED_OFF)  return Settings::offByHand() != 0;
    if (r == SettingsRow::HUNT_TARGET) return s_hasHunt;
#endif
    // PET and AURA are hidden by not being EARNED rather than by a
    // mode. Showing a permanently-off row for something you have never
    // seen would give the secret away -- and a switch for an aura he
    // does not have yet would be a switch that does nothing.
#if SQW_SERIOUS
    if (!Settings::serious() && (r == SettingsRow::SERIOUS_LOOK || r == SettingsRow::SERIOUS_HOME)) return false;
#if !SQW_LOOK_TABLE && defined(ESP_PLATFORM)
    if (r == SettingsRow::SERIOUS_LOOK) return false;      // the looks live in the push's colour table, which this board does without
#endif
#endif
    if (r == SettingsRow::PET && !Squachy::anyPetUnlocked()) return false;
    if (r == SettingsRow::AURA && !Squachy::hasAura()) return false;
#if !SQW_STAR
    if (r == SettingsRow::STAR_LOOK) return false;
#endif
    // A CYD with no GPS wired to it (gps_find.h).
    if (r == SettingsRow::WARDRIVE_PAGE && !gpsHere()) return false;
    // No battery to show, no lamp to switch.
    if (r == SettingsRow::LAVA_LAMP && !uiClearHasBattery()) return false;
    // The flip clock and the tubes come in cases of their own.
    if (r == SettingsRow::CLOCK_BACKDROP && Settings::clockFont() > 1) return false;
    // Not a secret, just impossible: a board without a second app slot or
    // a Bluetooth server has nothing to update into.
    // (Under Launcher the check and the headlines still work, and the update
    // row says whose job it is.)
    if ((r == SettingsRow::UPDATE_FIRMWARE || r == SettingsRow::UPDATE_CHECK || r == SettingsRow::NEWS_FEED) && !OtaCore::online()) return false;
#if SQW_SD_SAVE
    if (r == SettingsRow::SD_LOAD && !SdSave::canLoad()) return false;
#endif
    // TEXT has one size off the large panels (it never grows): no
    // slider, rather than one with a single stop.
    if (r == SettingsRow::FONT_TEXT && !Theme::large()) return false;
    // A compact screen draws its own mini tiles, at one size.
    if (r == SettingsRow::FONT_XP && Theme::compact()) return false;
#if SQW_SOUND_ROWS && !defined(ESP32)
    // The emulator has no speaker: the page is there for the release clip
    // to show, and only when it asks.
    if (r == SettingsRow::SOUND && !getenv("SQUACHSIM_SPEAKER")) return false;
#endif
    return true;
}

static DisplayItem s_fullItems[LIST_MAX_N + 8];
static uint8_t     s_fullN = 0;
static uint8_t buildDisplayList(DisplayItem* out) {
    SettingsRow rows[LIST_MAX_N + 3];   // + the two tracking rows, and what is switched off
    uint8_t n = 0;
    const SettingsRow* src = ALL_ROWS;
    uint8_t            srcN = ALL_ROWS_N;
    if (s_page == SettingsPage::APPEARANCE) { src = APPEARANCE_ROWS; srcN = APPEARANCE_ROWS_N; }
    else if (s_page == SettingsPage::SYSTEM) { src = SYSTEM_ROWS;    srcN = SYSTEM_ROWS_N; }
    else if (s_page == SettingsPage::DESK)   { src = DESK_ROWS;      srcN = DESK_ROWS_N; }
    else if (s_page == SettingsPage::FONTS)  { src = FONT_ROWS;      srcN = FONT_ROWS_N; }
    else if (s_page == SettingsPage::ALERT_CARD) { src = ALERT_ROWS; srcN = ALERT_ROWS_N; }
#if defined(CYD_GPS) || defined(TWATCH_S3)
    else if (s_page == SettingsPage::WARDRIVE) { src = WD_ROWS; srcN = WD_ROWS_N; }
#endif
#if SQW_SOUND_ROWS
    SettingsRow evRows[SoundKit::EV_COUNT];
    if (s_page == SettingsPage::SOUND)           { src = SOUND_ROWS; srcN = SOUND_ROWS_N; }
    else if (s_page == SettingsPage::SOUND_EACH) { src = evRows; srcN = soundEvRows(evRows); }
#endif
#if SQUACH_MESH
    if (s_page == SettingsPage::JOURNAL) { src = JOURNAL_ROWS; srcN = JOURNAL_ROWS_N; }
#endif
#if defined(TWATCH_S3)
    else if (s_page == SettingsPage::WATCH)  { src = WATCH_ROWS;     srcN = WATCH_ROWS_N; }
#endif
    // The tracking rows come first on the main page, and only when a target is
    // actually set -- the whole point is that a watch stops being invisible.
    if (s_page == SettingsPage::MAIN) {
        // WATCH LIST is always there: it is also where the regulars are, and
        // an empty one says how to put something on it.
        if (Settings::offByHand()) rows[n++] = SettingsRow::TURNED_OFF;   // before anything: it explains what never shows up
        rows[n++] = SettingsRow::WATCH_TARGET;
        if (s_hasHunt)  rows[n++] = SettingsRow::HUNT_TARGET;
    }
    for (uint8_t i = 0; i < srcN; i++) {
        const SettingsRow r = src[i];
        // What this mode has no use for goes, unless SHOW ALL is on.
        if (modeLeavesOut(r) && !(s_showAll && modeTrims())) continue;
        if (r == SettingsRow::SHOW_ALL && !modeTrims()) continue;
        if (!rowHere(r)) continue;
        rows[n++] = r;
    }

    uint8_t count = 0;
    bool haveLastGroup = false;
    RowGroupId lastGroup = RowGroupId::APPEARANCE;
    for (uint8_t i = 0; i < n; i++) {
        RowGroupId g = groupFor(rows[i]);
        // No SYSTEM header over the APPEARANCE page's own BACK.
        //
        // The APPEARANCE row used to be exempt too, back when it sat at the
        // top of the list and read as a heading in its own right. It lives in
        // the SQUACHY cluster now, so that exemption would suppress the
        // SQUACHY header whenever APPEARANCE happened to come first in it.
        const bool headerless = (s_appearance && rows[i] == SettingsRow::BACK) || rows[i] == SettingsRow::TURNED_OFF;
        if (!headerless && (!haveLastGroup || g != lastGroup)) {
            out[count].isHeader = true;
            out[count].group = g;
            count++;
            lastGroup = g;
            haveLastGroup = true;
        }
        out[count].isHeader = false;
        out[count].group = g;
        out[count].row = rows[i];
        count++;
    }
    // The whole list, for the strips' summaries and row counts (a folded
    // group's rows are not in `out`). Folding is for a page with more than one
    // card: with one, its strip is a label.
    s_fullN = count;
    for (uint8_t i = 0; i < count; i++) s_fullItems[i] = out[i];
    uint8_t headers = 0;
    for (uint8_t i = 0; i < count; i++) if (out[i].isHeader) headers++;
    if (headers > 1 && s_folded) {
        uint8_t k = 0;
        for (uint8_t i = 0; i < count; i++) {
            if (!out[i].isHeader && (s_folded & foldBit(out[i].group)) && out[i].row != SettingsRow::TURNED_OFF) continue;
            out[k++] = out[i];
        }
        count = k;
    }
    return count;
}
static bool pageFolds() {
    uint8_t headers = 0;
    for (uint8_t i = 0; i < s_fullN; i++) if (s_fullItems[i].isHeader) headers++;
    return headers > 1;
}

// Fixed heights at the bigger text size, not "shrink to fit everything
// on one screen" the way this used to work -- doubling the text size
// (the only step available with the built-in GLCD font; no fractional
// sizes) meant not everything could fit anymore regardless, so this
// scrolls now instead, same pattern LOG/raw-scan already use. Headers
// use the smaller size-1 text, both to distinguish them from real rows
// and to keep them from eating too much vertical space. Needs a live
// TFT_eSPI& since heights depend on actual font metrics -- shared by
// drawing and hit-testing so they can't drift apart.
// BACKGROUND and OUTFIT are the only two rows whose value can collide with
// its own label, and they are worth measuring rather than guessing about.
// The built-in font advances 12px a character at size 2, the label starts at
// x=8, and the value is right-aligned with 18px held back for the scrollbar.
// "WIREFRAME TUNNEL" is sixteen characters, so on a 320-wide screen it ran
// 18px INTO "BACKGROUND" -- and in portrait, at 240 wide, it ran 98px in and
// even "SYNTHWAVE" collided. drawRow() measures neither and clips nothing,
// so they simply overprinted each other.
//
// Giving the value its own line makes that impossible for any name, now or
// later, which is why this beats shrinking the text or truncating it.
static bool isTwoLineRow(SettingsRow r) {
#if SQW_SOUND_ROWS
    if (s_narrow && (isSoundEv(r) || r == SettingsRow::SOUND_SET)) return true;
#endif
    return r == SettingsRow::BACKGROUND || r == SettingsRow::DESK_BACKGROUND ||
           r == SettingsRow::OUTFIT;
}

// The preview's height, from computeGeom(): it depends on the kind shown and
// its size, both of which only a live display can measure.
static int s_previewH = 40;
// The slider rows keep the height a row has at the built size, whatever
// MENUS says: the controls stay put while the preview shows the change.
static int s_fontRowH = 26;

// ---- what a row does ----
#include "ui_settings_help.inc"
// The row last touched opens a line of help under itself. The text is part of
// the row (a tap on it is a tap on the row) and its height is the same for
// every row, so the row under the finger stays under it: a second tap there
// always finds the same one, even when a row above has just closed.
static SettingsRow s_helpRow = SettingsRow::NONE;
static bool s_helpFresh = false;          // opened since the last frame: may need room made at the bottom
static int  s_helpH = 14, s_offH = 30;    // from computeGeom()
static int  s_pad = 0;                    // the list starts this much lower, after making that room
static uint32_t s_curAt = 0;              // when a cursor board last had its cursor on the list
static bool helpOpen(SettingsRow r) { return r == s_helpRow && r != SettingsRow::NONE; }
static void helpClose() { s_helpRow = SettingsRow::NONE; s_pad = 0; }

static int itemHeight(const DisplayItem& it, int rowH, int headerH, int tallH) {
    if (it.isHeader) return headerH;
    if (it.row == SettingsRow::FONT_PREVIEW) return s_previewH;
    if (isFontRow(it.row)) return s_fontRowH;
    if (it.row == SettingsRow::TURNED_OFF) return s_offH;
    return (isTwoLineRow(it.row) ? tallH : rowH) + (helpOpen(it.row) ? s_helpH : 0);
}

// How far down the list is allowed to go. Scrolling was clamped at the top
// and nowhere else, so the list ran on into empty space: past the end you
// were left looking at background with the rows you wanted somewhere above
// the fold, and the pinned BACK strip sitting under a thumb that had nothing
// left to aim at.
//
// The stop is two rows of slack under the last item rather than a hard
// bottom edge. A list that halts with its last row jammed against the strip
// looks stuck; two rows of air reads as "that is the end" and leaves the
// bottom rows somewhere comfortable to press.
//
// Measured from the END of the list backwards, because the items are not all
// the same height -- BACKGROUND and OUTFIT take two lines, group headers take
// less than a row -- so the answer is not arithmetic on a row count.
static int maxScroll(const DisplayItem* items, uint8_t n,
                     int top, int bodyBottom, int rowH, int headerH, int tallH) {
    int want = (bodyBottom - top) - 2 * rowH;
    if (want < 1) want = 1;            // a screen too short for the slack
    int s = n, used = 0;
    while (s > 0 && used < want) {
        s--;
        used += itemHeight(items[s], rowH, headerH, tallH);
    }
    return s;
}

// ---- the scroll bar ------------------------------------------------------------
// A real one down the right-hand side, for everybody who never takes to
// dragging the list with a thumb (2026-12-05: "people keep not being good at
// touch scrolling"). An arrow box at each end steps one row, and keeps
// stepping while it is held; the track between them jumps to where it is
// touched and follows a finger dragged along it. Dragging the list itself
// still works as before.
//
// Only on a page longer than the screen, and then the rows give up its width
// (listW): a bar drawn over the values would hide the very thing a row says.
// Not on the small boards, which have no touch and move by buttons.
#if defined(SQW_SMALL)
static int barW(TFT_eSPI&) { return 0; }
#else
static int barW(TFT_eSPI&) { return Theme::large() ? 34 : 26; }
#endif
static int8_t s_barHeld = 0;   // the part a finger is on (uiSettingsBarPart), for the pressed look
static int    g_barMax  = 0;   // the last scroll stop, as the bar's touches last measured it

// The width the rows are drawn and hit-tested in. The row panel ends 8px
// short of it and a value 18px short, so +5 leaves a 3px gap before the bar.
static int listW(TFT_eSPI& t, int screenW, int maxS) {
    return (barW(t) && maxS > 0) ? screenW - barW(t) + 5 : screenW;
}

struct BarGeom { bool on; int x, w, top, bottom, arrowH, trackY, trackH, thumbY, thumbH; };
// Top to bottom of the screen down the right-hand edge (user, 2026-12-05:
// "should take up all vertical space"): from under the corner icon's band
// to the screen's last row, past the list and beside the BACK strip, which
// gives up that width (pinnedBackRect).
static BarGeom barGeom(TFT_eSPI& t, int screenW, int screenH, int scroll, int maxS,
                       int totalItems) {
    BarGeom g{};
    g.w = barW(t);
    const int top = Theme::TITLE_ICON_BAND_H + 2, bottom = screenH;
    g.on = g.w > 0 && maxS > 0 && (bottom - top) >= 3 * g.w;
    s_barOnW = g.on ? g.w : 0;
    if (!g.on) return g;
    g.x = screenW - g.w;
    g.top = top;
    g.bottom = bottom;
    // A pad a thumb can land on: 30 px tall on the 2.8" (the Builder's
    // number), whatever the rail's width.
    g.arrowH = Theme::large() ? 40 : (Theme::compact() ? g.w : 30);
    g.trackY = top + g.arrowH + 1;
    g.trackH = bottom - g.arrowH - 1 - g.trackY;
    // The thumb shows how much of the page is on screen: the rows past the
    // last scroll stop are what the screen holds at the bottom.
    const int shown = totalItems - maxS;
    g.thumbH = totalItems > 0 ? g.trackH * shown / totalItems : g.trackH;
    if (g.thumbH < g.w) g.thumbH = g.w;
    if (g.thumbH > g.trackH) g.thumbH = g.trackH;
    const int s = scroll < 0 ? 0 : (scroll > maxS ? maxS : scroll);
    g.thumbY = g.trackY + (g.trackH - g.thumbH) * s / maxS;
    return g;
}

static void barArrow(TFT_eSPI& t, int x, int y, int w, int h, bool up, bool held) {
    t.fillRect(x, y, w, h, held ? Theme::CYAN : Theme::TASKBAR);
    t.drawRect(x, y, w, h, dimOf(Theme::CYAN));
    const int cx = x + w / 2, cy = y + h / 2, r = w / 4;
    const uint16_t c = held ? Theme::BG : Theme::CYAN;
    if (up) t.fillTriangle(cx - r - 1, cy + r / 2 + 1, cx + r + 1, cy + r / 2 + 1, cx, cy - r, c);
    else    t.fillTriangle(cx - r - 1, cy - r / 2 - 1, cx + r + 1, cy - r / 2 - 1, cx, cy + r, c);
}

static void drawBar(TFT_eSPI& t, const BarGeom& g) {
    if (!g.on) return;
    barArrow(t, g.x, g.top, g.w, g.arrowH, true, s_barHeld == 1);
    barArrow(t, g.x, g.bottom - g.arrowH, g.w, g.arrowH, false, s_barHeld == 2);
    t.fillRect(g.x, g.trackY, g.w, g.trackH, Theme::BG);
    t.drawRect(g.x, g.trackY, g.w, g.trackH, dimOf(Theme::CYAN));
    const uint16_t c = s_barHeld == 3 ? Theme::WHITE : mix(Theme::CYAN, Theme::BG, 55);
    t.fillRect(g.x + 3, g.thumbY + 2, g.w - 6, g.thumbH - 4, c);
    // Three grip lines across the middle, the way a thumb says "hold me".
    const int my = g.thumbY + g.thumbH / 2;
    if (g.thumbH >= 16)
        for (int k = -1; k <= 1; k++) t.drawFastHLine(g.x + 7, my + k * 3, g.w - 14, Theme::BG);
}

// ---- the FONTS page ----------------------------------------------------------
static void rowPanel(TFT_eSPI& t, int w, int y, int hgt);   // below, with the other rows
// The preview: a box with a sample of the kind moved last, drawn by the same
// code that draws the real thing, so what it shows is what the screens get.
#if defined(SQW_SMALL)
static const char* const PREVIEW_TEXT = "Squachy spotted a tracker tagging along. Pick a row to see where it went.";
#else
static const char* const PREVIEW_TEXT = "Squachy spotted a tracker tagging along. Tap a row to see where it went.";
#endif
static const char* const PREVIEW_SAY  = "Like this?";
static const char* const PREVIEW_PET  = "Me next!";
static const int PREVIEW_CAP = 12;    // the "PREVIEW" caption's rows
static int previewButtonH() { return Theme::dialogBtnH(24); }
// TERMINAL MODE's LOG at the size FONTS > TERMINAL gives it: the same rule
// ui_terminal.inc uses (font 2 in 18 px rows, or the 6x8 font in 10).
static int previewTermFont() { return (Theme::large() ? 1 : 0) + Theme::fontDelta(Settings::FontKind::TERMINAL) >= 1 ? 2 : 1; }
static int previewTermRowH() { return previewTermFont() == 2 ? 18 : 10; }
static int previewHeight(TFT_eSPI& t, int w) {
    int sample = 0;
    switch (s_previewKind) {
        case Settings::FontKind::MENUS:
            Theme::menuFontOn(t, t.height() > t.width());
            sample = t.fontHeight() + Theme::listRowPad();
            break;
        case Settings::FontKind::TEXT: {
            Theme::bodyFontOn(t);
            char lines[4][48];
            const uint8_t n = Theme::wrapText(t, PREVIEW_TEXT, w - 34, lines, 4);
            sample = n * (t.fontHeight() + 2);
            break;
        }
        case Settings::FontKind::BUTTONS:  sample = previewButtonH(); break;
        case Settings::FontKind::XP_TILES: sample = 12 * Theme::xpTileScale() + 4; break;
        case Settings::FontKind::TERMINAL: sample = 2 * previewTermRowH() + 4; break;
        case Settings::FontKind::PETS: {
            Theme::petFontOn(t);
            const int fh = t.fontHeight();
            sample = (fh > 8 ? fh - 1 : 9) + 6 + 4 + 4;   // a line, its margins, the tail and a gap
            break;
        }
        default:                           sample = Squachy::bubbleHeight(t, PREVIEW_SAY); break;
    }
    t.setTextFont(1);
    t.setTextSize(1);
    return PREVIEW_CAP + sample + 10;
}
static void drawFontPreview(TFT_eSPI& t, int w, int y, int hgt) {
    const int x0 = 3, ww = w - 10;
    t.fillRect(0, y - 2, w, hgt + 2, Theme::BG);   // its own strip, below the list's backdrop
    t.fillRect(x0, y + 1, ww, hgt - 4, Theme::BG);
    t.drawRect(x0, y + 1, ww, hgt - 4, Theme::CYAN);
    t.setTextFont(1);
    t.setTextSize(1);
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(x0 + 5, y + 4);
    static const char* const KIND[7] = { "MENUS", "TEXT", "BUTTONS", "BUBBLES", "TOP BOXES", "PETS", "TERMINAL" };
    int8_t lo, hi;
    Theme::fontRange(t, s_previewKind, lo, hi);
    int8_t cur = Theme::fontDelta(s_previewKind);
    if (cur < lo) cur = lo;
    if (cur > hi) cur = hi;
    char cap[40];
    if (Theme::fontHasFace(s_previewKind))
        snprintf(cap, sizeof cap, "PREVIEW  %s: %s, %s", KIND[(int)s_previewKind], Theme::fontStepName(cur),
                 Theme::fontSmooth(s_previewKind) ? "SMOOTH" : "PIXEL");
    else
        snprintf(cap, sizeof cap, "PREVIEW  %s: %s", KIND[(int)s_previewKind], Theme::fontStepName(cur));
    t.print(cap);
    const int sy = y + 1 + PREVIEW_CAP;
    switch (s_previewKind) {
        case Settings::FontKind::MENUS: {
            // One of this screen's own rows.
            const int rh = hgt - PREVIEW_CAP - 10;
            Theme::drawListRowPanel(t, ww - 2, sy, rh);
            Theme::menuFontOn(t, t.height() > t.width());
            while (t.textWidth("ALERT FILTER") + t.textWidth("ALL") + 8 > ww - 34 && Theme::menuFontSmaller(t)) {}
            t.setTextColor(Theme::AMBER, Theme::BG);
            t.setCursor(x0 + 8, sy + (rh - t.fontHeight()) / 2);
            t.print("ALERT FILTER");
            t.setTextColor(Theme::WHITE, Theme::BG);
            t.setCursor(x0 + ww - 18 - t.textWidth("ALL"), sy + (rh - t.fontHeight()) / 2);
            t.print("ALL");
            break;
        }
        case Settings::FontKind::TEXT: {
            Theme::bodyFontOn(t);
            char lines[4][48];
            const uint8_t n = Theme::wrapText(t, PREVIEW_TEXT, w - 34, lines, 4);
            t.setTextColor(Theme::WHITE, Theme::BG);
            for (uint8_t i = 0; i < n; i++) {
                t.setCursor(x0 + 10, sy + 2 + i * (t.fontHeight() + 2));
                t.print(lines[i]);
            }
            break;
        }
        case Settings::FontKind::BUTTONS: {
            // A screen's own button and a window's, side by side.
            const int bh = previewButtonH(), gap = 8;
            const int bw = (ww - 16 - gap) / 2;
            Theme::drawButton(t, x0 + 8, sy + 2, bw, bh, "[ GOT IT ]", false);
            Theme::drawWin95Button(t, x0 + 8 + bw + gap, sy + 2, bw, bh, "YES", false);
            break;
        }
        case Settings::FontKind::PETS:
            // A pet's balloon, its tail on a pet-sized box just under it.
            Pet::drawSampleBalloon(t, x0 + ww / 2 - 11, y + hgt - 8, 22, PREVIEW_PET);
            break;
        case Settings::FontKind::TERMINAL: {
            // Two of TERMINAL MODE's LOG rows, in its own colours and spacing.
            const int f = previewTermFont(), rh = previewTermRowH();
            static const char* const ROW[2][4] = { { "00:53", "TAG", "AIRTAG x2", "-42" },
                                                   { "00:51", "FLOCK", "FLOCK x3", "-66" } };
            const int cx[3] = { 0, f == 1 ? 36 : 52, f == 1 ? 78 : 112 };
            t.fillRect(x0 + 6, sy + 2, ww - 12, 2 * rh, 0x0802);
            t.setTextFont(f);
            t.setTextSize(1);
            for (int i = 0; i < 2; i++) {
                const int ry = sy + 2 + i * rh + (rh - t.fontHeight()) / 2;
                if (i == 0) t.fillRect(x0 + 6, sy + 2, ww - 12, rh, Theme::CYAN);
                const uint16_t fg = i == 0 ? Theme::BLACK : Theme::CYAN;
                t.setTextColor(fg);
                for (int c = 0; c < 3; c++) { t.setCursor(x0 + 10 + cx[c], ry); t.print(ROW[i][c]); }
                t.setCursor(x0 + ww - 10 - t.textWidth(ROW[i][3]), ry);
                t.print(ROW[i][3]);
            }
            break;
        }
        case Settings::FontKind::XP_TILES: {
            // Two of the main screen's own counter tiles.
            int tx = x0 + 8;
            tx += uiClearSampleTile(t, tx, sy + 2, DetectionType::FLOCK, 2) + 4 * Theme::xpTileScale();
            uiClearSampleTile(t, tx, sy + 2, DetectionType::CAMERA, 5);
            break;
        }
        default:
            Squachy::drawSampleBubble(t, x0 + ww / 2, sy + 2, PREVIEW_SAY);
            break;
    }
    t.setTextFont(1);
    t.setTextSize(1);
}

// A slider row, one line: the label, then - [track] +. The stops are the
// sizes this board has for the kind; the one it was built with is marked
// taller. The label is in the face the row had at the built size, so nothing
// on these rows moves while you slide them. Shared by the draw and the tap.
struct SliderGeom { int bh, bw, by, minusX, plusX, x0, x1; };
// MENUS, BUTTONS and BUBBLES also have a face: their label is a box, drawn
// in the face the kind is set to, and a tap on it swaps PIXEL and SMOOTH.
static void sliderLabelFace(TFT_eSPI& t) { t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1); }
static SliderGeom sliderGeom(TFT_eSPI& t, int w, int y, int hgt) {
    SliderGeom g;
    sliderLabelFace(t);
    int labelW = t.textWidth("TOP BOXES");
    if (t.textWidth("TERMINAL") > labelW) labelW = t.textWidth("TERMINAL");
    t.setTextFont(2);
    if (t.textWidth("BUBBLES") > labelW) labelW = t.textWidth("BUBBLES");
    labelW += 14;
    t.setTextFont(1);
    g.bh = hgt - 8;
    if (g.bh < 10) g.bh = 10;
    g.bw = g.bh + 6;
    g.by = y + (hgt - g.bh) / 2;
    g.minusX = 8 + labelW;
    g.plusX  = w - 18 - g.bw;
    g.x0 = g.minusX + g.bw + 8;
    g.x1 = g.plusX - 8;
    return g;
}
static void drawFontRow(TFT_eSPI& t, int w, int y, int hgt, const char* label,
                        Settings::FontKind k, uint16_t labelColor) {
    rowPanel(t, w, y, hgt);
    int8_t lo, hi;
    Theme::fontRange(t, k, lo, hi);
    int8_t cur = Theme::fontDelta(k);
    if (cur < lo) cur = lo;
    if (cur > hi) cur = hi;
    const SliderGeom g = sliderGeom(t, w, y, hgt);
    if (Theme::fontHasFace(k)) {
        t.drawRect(5, y + 2, g.minusX - 10, hgt - 4, labelColor);
        t.setTextFont(Theme::fontSmooth(k) ? 2 : 1);
        t.setTextSize(1);
    } else {
        sliderLabelFace(t);
    }
    t.setTextColor(labelColor, Theme::BG);
    t.setCursor(8, y + (hgt - t.fontHeight()) / 2);
    t.print(label);
    t.setTextFont(1);

    Theme::drawWin95Button(t, g.minusX, g.by, g.bw, g.bh, "-", false, true);
    Theme::drawWin95Button(t, g.plusX,  g.by, g.bw, g.bh, "+", false, true);
    const int cy = g.by + g.bh / 2;
    t.fillRect(g.x0, cy - 1, g.x1 - g.x0 + 1, 3, Theme::PURPLE);
    const int n = hi - lo;
    for (int s = lo; s <= hi; s++) {
        const int sx = n ? g.x0 + (g.x1 - g.x0) * (s - lo) / n : (g.x0 + g.x1) / 2;
        const int tick = s == 0 ? g.bh / 2 - 1 : g.bh / 4;
        t.fillRect(sx - 1, cy - tick, 3, 2 * tick + 1, s == 0 ? Theme::CYAN : Theme::PURPLE);
    }
    const int kx = n ? g.x0 + (g.x1 - g.x0) * (cur - lo) / n : (g.x0 + g.x1) / 2;
    const int r = g.bh / 2 - 3 > 3 ? g.bh / 2 - 3 : 3;
    t.fillCircle(kx, cy, r, Theme::VAPOR_PINK);
    t.drawCircle(kx, cy, r, Theme::WHITE);
}

static void computeGeom(TFT_eSPI& t, int screenH, int& top, int& bodyBottom,
                        int& rowH, int& headerH, int& tallH) {
    s_narrow = t.width() < 200;
    top = TOP_MARGIN + s_pad;
    // The pinned BACK strip owns the bottom of the screen, so the list stops
    // above it -- otherwise the last row draws underneath and cannot be tapped.
    bodyBottom = screenH - backH(t.width()) - 1;   // -1, not -2: a strip and five 31 px rows fit the 2.8" exactly
    t.setTextSize(Theme::uiMenuTextSize(t));
    // Two pixels taller than the text strictly needs on each side: a 24 px
    // row was a near miss for a thumb, 26 is not, and seven of them still
    // fit above the BACK strip in landscape. A wide panel draws the row a
    // size bigger, and this carries it: taller letters, taller row, bigger
    // thumb target, all off the one number.
    // Five more than the other lists: the Builder's 31 px row (5.6 mm on
    // the 2.8"), the whole of it the target. Not on a compact panel.
    rowH = t.fontHeight() + Theme::listRowPad() + (Theme::compact() ? 0 : 5);
    const int big = t.fontHeight();
    t.setTextSize(Theme::large() ? 2 : 1);
    // The group strip, and the gap of backdrop above it that separates the cards.
    headerH = t.fontHeight() + (Theme::compact() ? 6 : 8) + cardGap();
    Theme::bodyFontOn(t);   // a two-line row's label line (drawTwoLineRow)
    tallH   = t.fontHeight() + big + 7;
    {   // the help line: as many as the longest one needs here
        const int room = t.width() - (Theme::large() ? 34 : 26) - 20;
        s_helpH = ((45 * t.textWidth("nnnnnnnnnn") / 10 + room - 1) / room) * (t.fontHeight() + 1) + 5;
        s_offH  = 2 * t.fontHeight() + 11;
    }
    Theme::bodyFontOff(t);
    if (s_page == SettingsPage::FONTS) {
        // Shorter than a list row: six of them and a preview share the page.
        s_fontRowH = Theme::large() ? 28 : 22;
        // The preview is pinned above the UP strip, outside the list, so it
        // is always on screen whatever size it shows; the sliders scroll
        // in what is left.
        s_previewH = previewHeight(t, t.width());
        bodyBottom -= s_previewH + 2;
    }
}

// Row height is decided in exactly one place, itemHeight() below, shared by
// drawing and hit testing -- if those two ever disagree, a tap lands on the
// row above the one you pressed.

#if SQW_GRID
static void gridReset();
static void gridResume();
static void gridOpened();
static bool gridBegin(TFT_eSPI& t, const DetectionEngine& eng);
static void gridDraw(TFT_eSPI& t, uint32_t now);
#endif

void uiSettingsInit(TFT_eSPI& t) {
    // Arriving at Settings is arriving at its main page, at the top. Scroll memory is for moving BETWEEN pages inside one
    // visit -- carrying it across a fresh entry would drop you mid-list with
    // no idea why.
    s_page = SettingsPage::MAIN;
#if SQW_GRID
    gridReset();
#endif
    helpClose();
    s_showAll = false;
    for (uint8_t i = 0; i < sizeof g_scrollFor / sizeof g_scrollFor[0]; i++) g_scrollFor[i] = 0;
    // Any pending question dies with the screen. Coming back to Settings and
    // finding a confirm panel still up from last time would be answering
    // something you no longer remember asking.
    uiSettingsSetConfirm(SettingsRow::NONE);
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// Coming BACK to Settings from one of its own tools (a filter, WIFI
// NETWORKS, DIAGNOSTICS...) is not arriving: it puts you on the page and at
// the place you left. Only the pending question is dropped.
void uiSettingsResume(TFT_eSPI& t) {
#if SQW_GRID
    gridResume();
#endif
    uiSettingsSetConfirm(SettingsRow::NONE);
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// ---- confirmation panel ---------------------------------------------------
// Which row is waiting to be answered, or NONE. Cleared by main.cpp on either
// button and by uiSettingsInit(), so leaving the screen and coming back never
// lands you on a stale question.
static SettingsRow s_confirmRow = SettingsRow::NONE;

// The text for each row that has a panel. Anything not listed here has no
// panel and uiSettingsSetConfirm() refuses it, which is what stops a future
// row from silently getting a blank dialog.
struct ConfirmText { SettingsRow row; Ask::Q q; };
static const ConfirmText CONFIRMS[] = {
#if defined(TAB5)
    // On the Tab5 the row is the SCREEN CHECK: the touch and which way up.
    { SettingsRow::CALIBRATE, { "SCREEN CHECK", "Checks the touch, and which way up the picture is.", "CHECK", "NOT NOW", false } },
#else
    { SettingsRow::CALIBRATE, { "CALIBRATE TOUCH", "+ask you to tap a few targets\n+replace the touch setup you have now\n-change anything else", "START", "KEEP MINE", false } },
#endif
    // Outfits earned by detection count are gated on the lifetime total, so
    // zeroing it takes them away again; the ones earned by finding something
    // are not, and stay put.
    { SettingsRow::RESET_STATS, { "RESET STATS",
      "+zero every catch count\n+empty the SQUACHY-DEX\n+forget devices you meet often\n+lock outfits won by count\n-touch settings or the LOG",
      "RESET", "KEEP THEM", true } },
    { SettingsRow::REPLAY_INTRO, { "REPLAY INTRO", "Runs the first-day walkthrough again, from the top. Nothing is lost.", "REPLAY", "NOT NOW", false } },
    { SettingsRow::RESTORE_DEFAULTS, { "RESTORE DEFAULTS",
      "+turn every detection back on\n+reset look, sound, fonts, desk\n+reset POWER SAVER and light\n-touch your WiFi or squad\n-touch your PIN or ignore list\n-touch the LOG or outfits",
      "RESTORE", "KEEP MINE", true } },
    // One tap took the screen and every radio away.
    { SettingsRow::CHARGE_MODE, { "CHARGE MODE", "Screen and radios off so the battery fills faster. No alerts until you tap to wake it.", "CHARGE", "NOT NOW", false } },
    // One tap joined the WiFi and started sending the whole log.
    { SettingsRow::WD_UPLOAD, { "UPLOAD TO WIGLE", "Joins your saved WiFi and sends the wardrive log to wigle.net.", "UPLOAD", "NOT NOW", false } },
#if defined(SENSE_CYD_APP)   // not the Cardputer Zero, which senses on another board's radio
    // The same radio, the same warning. HUMAN SENSING borrows it until BACK.
    { SettingsRow::SENSING, { "HUMAN SENSING", "Detection is OFF while this is open. No alerts until you press BACK.", "OPEN", "NOT NOW", true } },
#endif
#if SQW_SPECTRUM
    // The board stops being a detector for as long as this is open.
    { SettingsRow::SPECTRUM, { "SPECTRUM", "Detection is OFF while this is open. No alerts until you press BACK.", "OPEN", "NOT NOW", true } },
#endif
};

static const ConfirmText* confirmTextFor(SettingsRow r) {
#if SQW_SD_SAVE
    if (r == SettingsRow::SD_LOAD) {      // it says which save, so it is written as it is asked
        static ConfirmText load;
        load.row = r; load.q = SdSave::question(true);
        return &load;
    }
#endif
    for (const ConfirmText& c : CONFIRMS) if (c.row == r) return &c;
    return nullptr;
}

void uiSettingsSetConfirm(SettingsRow r) {
    s_confirmRow = (r == SettingsRow::NONE || confirmTextFor(r)) ? r : SettingsRow::NONE;
}

SettingsRow uiSettingsConfirmRow() { return s_confirmRow; }

static SettingsConfirmTap confirmTap(int x, int y, bool buttonsOnly) {
    if (s_confirmRow == SettingsRow::NONE) return SettingsConfirmTap::NONE;
    const Ask::Tap a = Ask::hit(x, y, buttonsOnly);
    return a == Ask::Tap::YES ? SettingsConfirmTap::CONFIRM : a == Ask::Tap::NO ? SettingsConfirmTap::CANCEL : SettingsConfirmTap::NONE;
}
SettingsConfirmTap uiSettingsHitConfirm(int x, int y, int, int) { return confirmTap(x, y, false); }
// The two drawn buttons only, nothing around them: for the boards that aim a
// cursor, where "outside the panel cancels" is a tap target nobody can see.
SettingsConfirmTap uiSettingsConfirmButtonAt(int x, int y, int, int) { return confirmTap(x, y, true); }

void uiSettingsScroll(int delta) {
    s_pad = 0;
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

static bool s_wentUp = false;
bool uiSettingsWentUp() { return s_wentUp; }
void uiSettingsOpenPage(SettingsPage p) {
    if (p != s_page) { helpClose(); s_wentUp = p == uiSettingsParentPage(); }
    s_page = p;
#if SQW_GRID
    if (!s_wentUp) gridOpened();
#endif
#if SQW_SOUND_ROWS
    if (p == SettingsPage::SOUND) ShowMem::begin();   // the show's switch is one of its rows
#endif
    // Deliberately NOT resetting g_scroll: each page keeps its own position,
    // so coming back to a page puts you where you left it. That is the whole
    // point of g_scrollFor[] -- see the header.
    uiSettingsSetConfirm(SettingsRow::NONE);
}

SettingsPage uiSettingsCurrentPage() { return s_page; }
SettingsPage uiSettingsParentPage() {
    if (!SQW_GRID && (s_page == SettingsPage::FONTS || s_page == SettingsPage::ALERT_CARD)) return SettingsPage::APPEARANCE;
    if (s_page == SettingsPage::SOUND_EACH) return SettingsPage::SOUND;
#if defined(TWATCH_S3)
    if (s_page == SettingsPage::WARDRIVE) return SettingsPage::WATCH;   // its row is on WATCH SETTINGS
#endif
    return SettingsPage::MAIN;
}

void uiSettingsOpenAppearance(bool open) {
    if (SQW_GRID) return;     // no such page there: BACK is to the button it was opened from
    uiSettingsOpenPage(open ? SettingsPage::APPEARANCE : SettingsPage::MAIN);
}

// True when a mode has switched this row off. main.cpp asks so a tap on a
// greyed row says why instead of doing nothing.
bool uiSettingsRowIsOff(SettingsRow r) {
    return Settings::boringMode() && isSquachyOnlyRow(r);
}

// ---- the pinned BACK strip ---------------------------------------------------
static void pinnedBackRect(int screenW, int screenH, int& x, int& y, int& w, int& h) {
    x = 0;
    w = screenW - s_barOnW;   // the scroll bar runs down beside it
    h = backH(screenW);
    y = screenH - h;
}

static void drawPinnedBack(TFT_eSPI& t, int screenW, int screenH) {
    int x, y, w, h;
    pinnedBackRect(screenW, screenH, x, y, w, h);
    // A full-width cyan card, the same object as the rows above it, with a
    // row of backdrop between: the way out reads as a button, not a border.
    t.fillRect(x, y, w, h, Theme::BG);
    const int bx = x + CARD_X0, bw2 = w - 2 * CARD_X0, by = y + 2, bh = h - 4;
    const uint16_t fill = mix(Theme::CYAN, Theme::BG, 16);
    t.fillRect(bx, by, bw2, bh, fill);
    t.drawRect(bx, by, bw2, bh, Theme::CYAN);
    t.setTextFont(1);
    t.setTextSize(Theme::compact() ? 1 : Theme::uiMenuTextSize(t));
    t.setTextColor(Theme::CYAN, fill);
    const int ty = by + (bh - t.fontHeight()) / 2;
    // The DESK MODE page splits the card: OK on the left goes straight out
    // to wherever Settings was opened from, the desk or the main screen; UP
    // on the right is the usual one level up.
    if (s_page == SettingsPage::DESK) {
        const int half = bw2 / 2;
        t.drawFastVLine(bx + half, by + 3, bh - 6, Theme::CYAN);
        t.setCursor(bx + (half - t.textWidth("OK")) / 2, ty);
        t.print("OK");
        t.setCursor(bx + half + (half - t.textWidth("< UP")) / 2, ty);
        t.print("< UP");
        return;
    }
    const char* lbl = (s_page == SettingsPage::MAIN) ? "< BACK" : "< UP";
    t.setCursor(bx + (bw2 - t.textWidth(lbl)) / 2, ty);
    t.print(lbl);
}

bool uiSettingsTapPinnedOk(int x, int y, int screenW, int screenH) {
    if (s_page != SettingsPage::DESK) return false;
    int bx, by, bw, bh;
    pinnedBackRect(screenW, screenH, bx, by, bw, bh);
    return x >= bx && x < bx + bw / 2 && y >= by && y < by + bh;
}

bool uiSettingsTapPinnedBack(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    (void)t;
#if SQW_GRID
    return uiCardsHit(x, y) == UI_CARDS_BACK;
#endif
    int bx, by, bw, bh;
    pinnedBackRect(screenW, screenH, bx, by, bw, bh);
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
}

// Two pixels off each top corner: the Builder's chamfer, the one the alert
// card and the counter tiles wear.
static void chamferTop(TFT_eSPI& t, int x0, int x1, int y) {
    t.drawFastHLine(x0, y, 2, Theme::BG); t.drawPixel(x0, y + 1, Theme::BG);
    t.drawFastHLine(x1 - 2, y, 2, Theme::BG); t.drawPixel(x1 - 1, y + 1, Theme::BG);
}
static void chamferBottom(TFT_eSPI& t, int x0, int x1, int y1) {
    t.drawFastHLine(x0, y1 - 1, 2, Theme::BG); t.drawPixel(x0, y1 - 2, Theme::BG);
    t.drawFastHLine(x1 - 2, y1 - 1, 2, Theme::BG); t.drawPixel(x1 - 1, y1 - 2, Theme::BG);
}

// An 8x8 mark for each group, in the strip's ink: the shape says which card
// this is before the word does. One byte a row, in RowGroupId order; drawn at
// `s` pixels a dot (two on a wide panel). Eleven glyphs, 88 bytes.
static const uint8_t GROUP_GLYPHS[11][8] = {
    { 0x7C, 0xDE, 0xFB, 0xFF, 0xBF, 0xF3, 0x7E, 0x3C },   // APPEARANCE: a palette
    { 0x18, 0x3C, 0x3C, 0x3C, 0x7E, 0xFF, 0x00, 0x18 },   // BEHAVIOR: a bell
    { 0x7E, 0xFF, 0xDB, 0xFF, 0xFF, 0xBD, 0xC3, 0x7E },   // SQUACHY: his face
    { 0x18, 0x5A, 0x3C, 0xE7, 0xE7, 0x3C, 0x5A, 0x18 },   // SYSTEM: a gear
    { 0x3C, 0x4A, 0x89, 0x8D, 0x81, 0x81, 0x42, 0x3C },   // DESK: a clock
    { 0x92, 0x00, 0xDB, 0xDB, 0xDB, 0xDB, 0x00, 0x00 },   // SQUAD: three of us
    { 0x00, 0x42, 0xA5, 0xA5, 0x99, 0x18, 0x18, 0x18 },   // WATCH / LORA: an aerial
    { 0x18, 0x24, 0x42, 0x42, 0x7E, 0x42, 0x42, 0x00 },   // FONTS: an A
    { 0xFF, 0xFF, 0x81, 0xBD, 0x81, 0xB1, 0x81, 0xFF },   // ALERTS: a card with a title bar
    { 0x3C, 0x7E, 0xE7, 0xE7, 0x7E, 0x3C, 0x18, 0x18 },   // WARDRIVE: a map pin
    { 0xFF, 0x91, 0x91, 0x91, 0x91, 0x91, 0x91, 0xFF },   // JOURNAL: a book
};
static void drawGroupGlyph(TFT_eSPI& t, RowGroupId g, int x, int y, int s, uint16_t c) {
    const uint8_t* rows = GROUP_GLYPHS[(uint8_t)g < 11 ? (uint8_t)g : 3];
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (rows[j] & (0x80 >> i)) t.fillRect(x + i * s, y + j * s, s, s, c);
}

// What the strip says at its right-hand end: for a folded card how many rows
// it hides; for an open one how many of its switches are on, or a word about
// the group where one says more.
static const char* groupSummary(RowGroupId g, const DetectionEngine& eng, bool folded, char* buf, size_t n);
static bool rowIsDefault(SettingsRow r);
static bool groupHasChanges(RowGroupId g) {
    for (uint8_t i = 0; i < s_fullN; i++)
        if (!s_fullItems[i].isHeader && s_fullItems[i].group == g && !rowIsDefault(s_fullItems[i].row)) return true;
    return false;
}
static int stripY(int y) { return y + cardGap(); }
// The RESET chip's span on a strip, when the group has one: at the right,
// before the fold arrow.
static bool resetChip(TFT_eSPI& t, RowGroupId g, int& cx, int& cw) {
    if (!groupHasChanges(g) || (s_folded & foldBit(g))) return false;
    t.setTextFont(1); t.setTextSize(Theme::large() ? 2 : 1);
    cw = t.textWidth("RESET") + 8;
    cx = s_cardX1 - 12 - cw;
    return true;
}
static void drawHeader(TFT_eSPI& t, int w, int y, int hgt, RowGroupId g, const DetectionEngine& eng) {
    (void)w;
    const bool folded = (s_folded & foldBit(g)) && pageFolds();
    const bool ser = Settings::serious();      // SERIOUS MODE: a quiet strip, the values keep the colour
    const uint16_t ink = ser ? Theme::CYAN : Theme::BG, paper = ser ? Theme::PURPLE : groupColor(g);
    const int sy = stripY(y), sh = hgt - cardGap();
    const int x0 = CARD_X0, x1 = s_cardX1;
    t.fillRect(x0, sy, x1 - x0, sh, paper);
    chamferTop(t, x0, x1, sy);
    if (folded) chamferBottom(t, x0, x1, sy + sh);
    t.setTextFont(1);
    t.setTextSize(Theme::large() ? 2 : 1);
    const int fh = t.fontHeight();
    const int ty = sy + (sh - fh) / 2;
    const int gs = Theme::large() ? 2 : 1;   // the glyph's scale: 8 px, or 16 on a wide panel
    drawGroupGlyph(t, g, x0 + 5, sy + (sh - 8 * gs) / 2, gs, ink);
    // Bold: the system font has no weight, so the name is printed twice, a
    // pixel apart, the way the lab drew it.
    t.setTextColor(ink, paper);
    const int nx = x0 + 5 + 8 * gs + 5;
    t.setCursor(nx, ty); t.print(groupName(g));
    t.setCursor(nx + 1, ty); t.print(groupName(g));
    // The right-hand end: [summary] [RESET] [arrow]. The arrow is the fold's
    // cue -- down on an open card, right on a folded one -- and it is what
    // makes a tap on the strip a thing a person can see coming.
    int rx = x1 - 6;
    const int ah = fh > 8 ? 8 : 6;
    const int ay = sy + (sh - ah) / 2;
    if (pageFolds()) {
        if (folded) t.fillTriangle(rx - ah, ay, rx - ah, ay + ah, rx - 1, ay + ah / 2, ink);
        else        t.fillTriangle(rx - ah - 1, ay + 1, rx, ay + 1, rx - ah / 2, ay + ah, ink);
        rx -= ah + 6;
    }
    int cx, cw;
    if (resetChip(t, g, cx, cw)) {
        t.drawRect(cx, sy + 2, cw, sh - 4, ink);
        t.setCursor(cx + 4, ty); t.print("RESET");
        rx = cx - 6;
    }
    char sb[24];
    const char* sum = groupSummary(g, eng, folded, sb, sizeof sb);
    if (sum && *sum) {
        const int sw = t.textWidth(sum);
        if (nx + t.textWidth(groupName(g)) + 8 + sw <= rx) { t.setCursor(rx - sw, ty); t.print(sum); }
    }
}

// `compact` drops the row text from size 2 to size 1. Used in portrait,
// where 240px of width isn't enough for a long label and its value at
// size 2's 12px-per-glyph: "BACKGROUND" ran straight into "MATRIX
// RAIN", and "LOCK BACKGROUND" into its "OFF", with the label drawn
// left-aligned and the value right-aligned into the same pixels. Size 1
// halves glyph width and gives every current row room to spare.
//
// Row *height* deliberately doesn't change with it -- rowH stays keyed
// to size 2 metrics in computeGeom() so tap targets keep their full
// height, and so hit-testing (which shares computeGeom) can't drift
// away from what was drawn.
// Label small on top, value big underneath. That way round on purpose: you
// tap these rows to change the value, so the value is the thing being read,
// and the label is the part you already know.
//
// The label keeps its group colour rather than going grey. This screen draws
// a dimmed animated background behind itself, and a low-contrast label on a
// moving backdrop is the one thing it cannot afford.
//
// `cycles` decides the arrows, and it is not decoration. BACKGROUND cycles
// in place when tapped, so it gets a pair. OUTFIT opens the outfit chooser
// instead, so it gets a single right chevron -- the same grammar the rest of
// the UI uses for "this opens something". Showing a left arrow on a row that
// cannot go left would be a lie told in pixels.
// A solid card behind every option, and a hairline around it.
//
// Rows used to rely on each print() giving its own glyph cells an opaque
// backing, so the live background showed through everywhere between the
// letters. That reads fine over the digital rain and badly over anything
// with big bright shapes -- the synthwave sun and the fire both come
// straight through the gaps in a word.
//
// Filling the row first costs nothing (the dimmed background behind this
// screen already repaints the whole body every frame, so there is no
// erase problem either way) and the 1px edge does the job the old bottom
// hairline was doing, while also closing the row off as an object.
//
// Two pixels short of the row height leaves a gap between neighbours so
// the edges read as separate cards rather than one long grid, and the
// right inset clears the scrollbar at w-4, which draws later and would
// otherwise sit on top of the border.
// The slice of the group's card this row sits on: the near-black fill, the
// dim coloured edges down both sides, a two-pixel gutter of backdrop under
// it (so a thumb never lands on two rows) and, on the last row, the card's
// bottom edge with its chamfered corners. A resting finger tints the slice
// toward the group colour, and the tint fades out after it lifts.
static bool s_rowJoin = false;   // the row's help follows: no gutter and no bottom edge between them
static void rowPanel(TFT_eSPI& t, int w, int y, int hgt) {
    (void)w;
    const int x0 = CARD_X0, x1 = s_cardX1;
    if (x1 - x0 <= 4 || hgt <= 4) return;
    const uint16_t gc = groupColor(s_rowGroup);
    int tint = 0;                       // 0..61 of 256: the Builder's 24%
    if (s_pressY >= y && s_pressY < y + hgt) tint = 61;
    else if (s_pressUpY >= y && s_pressUpY < y + hgt) {
        const uint32_t age = s_nowMs - s_pressUpMs;
        if (age < 180) tint = 61 - (int)(61 * age / 180);
    }
    s_rowFill = tint ? Theme::blend(gc, Theme::TASKBAR, (uint16_t)(256 - tint)) : Theme::TASKBAR;
    const int gutter = s_rowLast || s_rowJoin ? 0 : 2;
    t.fillRect(x0, y, x1 - x0, hgt - gutter, s_rowFill);
    if (gutter) t.fillRect(x0, y + hgt - gutter, x1 - x0, gutter, Theme::BG);
    const uint16_t edge = Settings::serious() ? Theme::TASKBAR : dimOf(gc);
    t.drawFastVLine(x0, y, hgt - gutter, edge);
    t.drawFastVLine(x1 - 1, y, hgt - gutter, edge);
    if (s_rowLast && !s_rowJoin) {
        t.drawFastHLine(x0, y + hgt - 1, x1 - x0, edge);
        chamferBottom(t, x0, x1, y + hgt);
    }
}

// ---- the controls at a row's right-hand end ----------------------------------------
// The whole row is the target; these only say what the row is at.
static int switchW() { return Theme::large() ? 56 : (Theme::compact() ? 30 : 41); }
// A switch that says which way it is: the word inside, the knob at the on
// side. `slide` is 0..256 along the way from off to on, for the frames after
// a tap -- the knob gets there in about 120 ms rather than appearing.
static void drawSwitch(TFT_eSPI& t, int x, int y, int w, int h, bool on, uint16_t c, int slide) {
    const uint16_t off = mix(Theme::WHITE, s_rowFill, 45);
    const int kw = Theme::compact() ? 9 : 13, kx0 = x + 2, kx1 = x + w - kw - 2;
    if (on) { t.fillRect(x, y, w, h, c); chamferTop(t, x, x + w, y); chamferBottom(t, x, x + w, y + h); }
    else    { t.fillRect(x, y, w, h, s_rowFill); t.drawRect(x, y, w, h, off); }
    t.setTextFont(1); t.setTextSize(Theme::large() ? 2 : 1);
    if (slide >= 256) {
        if (on) { t.setTextColor(Theme::BG, c);     t.setCursor(x + 4, y + (h - t.fontHeight()) / 2); t.print("ON"); }
        else    { t.setTextColor(off, s_rowFill);   t.setCursor(x + w - 4 - t.textWidth("OFF"), y + (h - t.fontHeight()) / 2); t.print("OFF"); }
    }
    const int kx = on ? kx0 + (kx1 - kx0) * slide / 256 : kx1 - (kx1 - kx0) * slide / 256;
    t.fillRect(kx, y + 2, kw, h - 4, on ? Theme::WHITE : off);
}
void uiSettingsSwitch(TFT_eSPI& t, int xRight, int cy, bool on, uint16_t c, uint16_t under) {
    s_rowFill = under;
    const int h = Theme::large() ? 24 : Theme::compact() ? 13 : 17;
    drawSwitch(t, xRight - switchW(), cy - h / 2, switchW(), h, on, c, 256);
}
static void drawChevron(TFT_eSPI& t, int xRight, int cy, uint16_t c) {
    const int a = Theme::large() ? 7 : 5;
    t.fillTriangle(xRight - a - 1, cy - a, xRight - a - 1, cy + a, xRight, cy, c);
    t.fillTriangle(xRight - a - 1 - 2, cy - a + 2, xRight - a - 1 - 2, cy + a - 2, xRight - 3, cy, s_rowFill);
}
static void drawBadge(TFT_eSPI& t, int xRight, int cy, const char* txt, uint16_t c) {
    const int tw = t.textWidth(txt), fh = t.fontHeight();
    const int bw = tw + 10, bh = fh + 6;
    t.drawRect(xRight - bw, cy - bh / 2, bw, bh, c);
    t.setTextColor(c, s_rowFill);
    t.setCursor(xRight - bw + 5, cy - fh / 2);
    t.print(txt);
}
// What kind of value this is, from the words themselves: a switch's two
// words, a page's chevron, a count's badge, or plain text.
enum class ValueKind : uint8_t { NONE, SWITCH_ON, SWITCH_OFF, PAGE, BADGE, TEXT };
static ValueKind valueKind(const char* v) {
    if (!v || !*v) return ValueKind::NONE;
    if (!strcmp(v, "ON")  || !strcmp(v, "YES")) return ValueKind::SWITCH_ON;
    if (!strcmp(v, "OFF") || !strcmp(v, "NO"))  return ValueKind::SWITCH_OFF;
    const size_t n = strlen(v);
    if (v[n - 1] == '>') return ValueKind::PAGE;
    bool digits = true;
    for (const char* p = v; *p; p++) if (!(*p >= '0' && *p <= '9') && *p != '/') digits = false;
    return digits ? ValueKind::BADGE : ValueKind::TEXT;
}
static void drawTwoLineRow(TFT_eSPI& t, int w, int y, int hgt, const char* label,
                           const char* value, uint16_t labelColor, bool cycles) {
    rowPanel(t, w, y, hgt);
    Theme::bodyFontOn(t);
    t.setTextColor(labelColor, s_rowFill);
    t.setCursor(CARD_X0 + 7, y + 2);
    t.print(label);
    const int lineY = y + 2 + t.fontHeight() + 1;
    Theme::bodyFontOff(t);

    // Size 2, moved by FONTS > MENUS; a name too long for the room between
    // the arrows steps back down.
    int vs = 2 + Theme::fontDelta(Settings::FontKind::MENUS);
    if (vs < 1) vs = 1;
    if (vs > 4) vs = 4;
    Theme::menuFontSized(t, vs);
    const int right = s_cardX1 - 7;
    while (vs > (s_narrow ? 1 : 2) && value && t.textWidth(value) > right - CARD_X0 - 7 - 2 * (t.textWidth(">") + 4)) Theme::menuFontSized(t, --vs);
    const int vw = value ? t.textWidth(value) : 0;
    // The longest names need the arrows' room on the StickS3 held upright.
    const bool bare = s_narrow && vw > right - CARD_X0 - 7 - 2 * (t.textWidth(">") + 4);
    const int chev = bare ? 0 : t.textWidth(">");
    const int lo = CARD_X0 + 7 + (bare ? 0 : chev + 4);
    const int hi = right - (bare ? 0 : chev + 4);
    // Centred between the arrows rather than in the row, so the longest name
    // still cannot slide underneath one of them.
    int vx = lo + ((hi - lo) - vw) / 2;
    if (vx < lo) vx = lo;
    if (value) {
        t.setTextColor(Theme::WHITE, s_rowFill);
        t.setCursor(vx, lineY);
        t.print(value);
    }
    t.setTextColor(labelColor, s_rowFill);
    if (cycles) { t.setCursor(CARD_X0 + 7, lineY); t.print("<"); }
    if (!bare) { t.setCursor(right - chev, lineY); t.print(">"); }

    t.setTextSize(1);
    t.setTextFont(1);
}

static SettingsRow s_rowDotFor = SettingsRow::NONE;
static void drawRow(TFT_eSPI& t, int w, int y, int hgt, const char* label,
                    const char* value, bool danger, uint16_t labelColor,
                    bool compact) {
    // The full-row fill is back, as a card -- see rowPanel. The glyph-cell
    // backing below stays anyway: it costs nothing now and it is what keeps
    // text crisp if a row is ever drawn without a panel behind it.
    rowPanel(t, w, y, hgt);
    const uint16_t gc = labelColor;          // the group's colour: the value, the control, the dot
    const ValueKind kind = valueKind(value);
    // What the value's control takes up at the right, so the label's shrink
    // loop measures against the room that is really there.
    int ctrlW = 0;
    char shown[24] = {0};                    // the value's text, less a trailing ">"
    if (value) { strncpy(shown, value, sizeof shown - 1); }
    if (kind == ValueKind::PAGE) {
        size_t n = strlen(shown);
        shown[--n] = 0;
        while (n && shown[n - 1] == ' ') shown[--n] = 0;
    }
    // A compact row on a large panel (the 3.5" in portrait) takes the body
    // font: about as wide a letter as size 1, so every row still fits, and
    // half again as tall. FONTS > MENUS moves both; a row the bigger size
    // would run off the screen steps back down, label and value together.
    Theme::menuFontOn(t, compact);
    if (kind == ValueKind::SWITCH_ON || kind == ValueKind::SWITCH_OFF) ctrlW = switchW();
    else if (kind == ValueKind::PAGE)  ctrlW = (Theme::large() ? 10 : 8) + (shown[0] ? t.textWidth(shown) + 6 : 0);
    else if (kind == ValueKind::BADGE) ctrlW = t.textWidth(shown) + 10;
    else if (kind == ValueKind::TEXT)  ctrlW = t.textWidth(shown);
    while (t.textWidth(label) + (ctrlW ? ctrlW + 10 : 0) + 8 > (s_cardX1 - 7) - (CARD_X0 + 7)
           && Theme::menuFontSmaller(t)) {
        if (kind == ValueKind::PAGE)       ctrlW = (Theme::large() ? 10 : 8) + (shown[0] ? t.textWidth(shown) + 6 : 0);
        else if (kind == ValueKind::BADGE) ctrlW = t.textWidth(shown) + 10;
        else if (kind == ValueKind::TEXT)  ctrlW = t.textWidth(shown);
    }
    const int fh = t.fontHeight();
    const int ty = y + (hgt - fh) / 2;
    const int cy = y + hgt / 2;
    // Labels in white, the Builder's pick: the group's colour is for what
    // the row is set to, which is the part a glance is looking for.
    const uint16_t lc = danger ? Theme::RED : (labelColor == Theme::W95_SHADOW ? labelColor : Theme::WHITE);
    t.setTextColor(lc, s_rowFill);
    t.setCursor(CARD_X0 + 7, ty);
    t.print(label);
    // Changed from how it came: a dot after the label, in the group's colour.
    if (s_rowDotFor != SettingsRow::NONE && !rowIsDefault(s_rowDotFor))
        t.fillRect(CARD_X0 + 7 + t.textWidth(label) + 4, cy - 1, 3, 3, gc);
    const int right = s_cardX1 - 7;
    // The value blinks white for a moment after the row that owns it was
    // tapped -- a changed thing says so.
    const bool blink = s_rowDotFor != SettingsRow::NONE && s_rowDotFor == s_animRow && s_nowMs - s_animAt < 250;
    const uint16_t vc = labelColor == Theme::W95_SHADOW ? labelColor : (blink ? Theme::WHITE : gc);
    switch (kind) {
        case ValueKind::SWITCH_ON:
        case ValueKind::SWITCH_OFF: {
            const int sw = switchW(), sh = hgt - (Theme::compact() ? 8 : 12);
            int slide = 256;
            if (s_rowDotFor != SettingsRow::NONE && s_rowDotFor == s_animRow && s_nowMs - s_animAt < 120)
                slide = (int)((s_nowMs - s_animAt) * 256 / 120);
            drawSwitch(t, right - sw, cy - sh / 2, sw, sh, kind == ValueKind::SWITCH_ON, vc, slide);
            break;
        }
        case ValueKind::PAGE:
            drawChevron(t, right, cy, vc);
            if (shown[0]) {
                t.setTextColor(vc, s_rowFill);
                t.setCursor(right - (Theme::large() ? 10 : 8) - 6 - t.textWidth(shown), ty);
                t.print(shown);
            }
            break;
        case ValueKind::BADGE:
            drawBadge(t, right, cy, shown, vc);
            break;
        case ValueKind::TEXT:
            t.setTextColor(vc, s_rowFill);
            t.setCursor(right - t.textWidth(shown), ty);
            t.print(shown);
            break;
        default: break;
    }
    t.setTextFont(1);
}

// ---- the stepper rows ---------------------------------------------------------
// BRIGHT and VOLUME: a percent between a real - and a real + button, at the
// row's right-hand end where a value sits. BRIGHT used to be "BRIGHT -  +"
// in the label with the row split down the middle, which meant a thumb
// landing anywhere on it moved the value; now only the buttons do. The draw
// and the hit test both go through stepperLayout(), so the buttons are
// exactly where they look.
static bool isStepperRow(SettingsRow r) {
    return r == SettingsRow::BRIGHTNESS
#if SQW_SOUND_ROWS
        || r == SettingsRow::SOUND_VOLUME || r == SettingsRow::SHOW_VOLUME
#endif
        ;
}
bool uiSettingsIsStepper(SettingsRow r) { return isStepperRow(r); }
static const char* stepperValue(SettingsRow r, char* buf, size_t n) {
    unsigned pct = 0;
    if (r == SettingsRow::BRIGHTNESS) pct = (unsigned)(Settings::brightness() * 100 / 255);
#if SQW_SOUND_ROWS
    else if (r == SettingsRow::SOUND_VOLUME) pct = Settings::soundVolume();
    else if (r == SettingsRow::SHOW_VOLUME)  pct = Settings::showVolume();
#endif
    snprintf(buf, n, "%u%%", pct);
    return buf;
}
// Where the pieces go: the + against the right margin, the value before it,
// the - before that. Buttons are nearly the row's height, finger-sized on
// every panel; the value's width is measured in the row's own font.
static void stepperLayout(TFT_eSPI& t, int w, int y, int hgt, bool compact, const char* value,
                          int& minusX, int& plusX, int& valX, int& bw, int& bh, int& by) {
    Theme::menuFontOn(t, compact);
    const int vw = t.textWidth(value);
    t.setTextFont(1);
    (void)w;
    // The Builder's 33 px button, 44 on a wide panel; the row's height less a
    // rim. The touch zone (uiSettingsStepHit) is the row's full height.
    bh = hgt - 6;
    bw = Theme::large() ? 44 : (Theme::compact() ? 24 : 33);
    int gap = 8;
    if (t.width() < 200) { bw = 12; gap = 2; }   // the StickS3 upright, whose two buttons do the pressing
    by = y + (hgt - bh) / 2;
    plusX  = s_cardX1 - 7 - bw;
    valX   = plusX - gap - vw;
    minusX = valX - gap - bw;
}
static void stepperButton(TFT_eSPI& t, int x, int y, int w, int h, bool plus, uint16_t c) {
    if (plus) { t.fillRect(x, y, w, h, c); chamferTop(t, x, x + w, y); chamferBottom(t, x, x + w, y + h); }
    else      { t.drawRect(x, y, w, h, c); }
    const uint16_t ink = plus ? Theme::BG : c;
    const int cx = x + w / 2, cy = y + h / 2, a = Theme::large() ? 6 : 4, th = Theme::large() ? 3 : 2;
    t.fillRect(cx - a, cy - th / 2, 2 * a + 1, th, ink);
    if (plus) t.fillRect(cx - th / 2, cy - a, th, 2 * a + 1, ink);
}
static void drawStepperRow(TFT_eSPI& t, int w, int y, int hgt, const char* label, const char* value,
                           uint16_t labelColor, bool compact) {
    drawRow(t, w, y, hgt, label, nullptr, false, labelColor, compact);
    int mx, px, vx, bw, bh, by;
    stepperLayout(t, w, y, hgt, compact, value, mx, px, vx, bw, bh, by);
    Theme::menuFontOn(t, compact);
    const bool blink = s_rowDotFor != SettingsRow::NONE && s_rowDotFor == s_animRow && s_nowMs - s_animAt < 250;
    t.setTextColor(blink ? Theme::WHITE : labelColor, s_rowFill);
    t.setCursor(vx, y + (hgt - t.fontHeight()) / 2);
    t.print(value);
    t.setTextFont(1);
    stepperButton(t, mx, by, bw, bh, false, labelColor);
    stepperButton(t, px, by, bw, bh, true,  labelColor);
    t.setTextSize(1);
}

// Fills in what a row actually shows. valBuf is scratch space for
// rows that need to format a number — only valid for the duration of
// the caller's own loop iteration, not held onto afterward.
static void rowContent(SettingsRow r, const DetectionEngine& eng, char* valBuf, size_t valBufN,
                       const char*& label, const char*& value, bool& danger) {
    danger = false;
    value  = nullptr;
    switch (r) {
        case SettingsRow::BIG_BUTTONS:
            label = "BIGGER BUTTONS"; value = Settings::bigButtons() ? "ON" : "OFF";
            break;
        case SettingsRow::BUTTON_LOOK:
            label = "BUTTON STYLE"; value = Theme::buttonLookName(Settings::buttonLook());
            break;
        case SettingsRow::THEME:
            label = "THEME"; value = Theme::kPalettes[Settings::paletteIndex()].name;
            break;
        case SettingsRow::SYSTEM:
            label = "SYSTEM"; value = OtaCore::availableVersion()[0] ? "UPDATE >" : ">";
            break;
        // The tracking rows. Their whole reason to exist is naming the thing,
        // so the value is the target's own label rather than a state word.
        case SettingsRow::WATCH_TARGET:
            label = "WATCH LIST"; value = s_watchLabel;
            break;
        case SettingsRow::HUNT_TARGET:
            label = "HUNTING"; value = s_huntLabel;
            break;
        case SettingsRow::BACKGROUND:
            label = "BACKGROUND"; value = Settings::backgroundName(Settings::background());
            break;
        case SettingsRow::DESK_OPEN:
            label = "OPEN DESK"; value = ">";
            break;
        case SettingsRow::DESK_BACKGROUND:
            label = "BACKGROUND"; value = Settings::backgroundName(Settings::deskBackground());
            break;
        case SettingsRow::CLOCK_FONT:
            label = "CLOCK STYLE"; value = Settings::clockFontName();
            break;
        case SettingsRow::CLOCK_SIZE:
            label = "CLOCK SIZE"; value = Settings::clockSizeName();
            break;
        case SettingsRow::CLOCK_BACKDROP:
            label = "CLOCK BG"; value = Settings::clockBackdropName();
            break;
        case SettingsRow::CLOCK_FORMAT:
            label = "CLOCK FORMAT"; value = Settings::clock24Hour() ? "24 HOUR" : "12 HOUR";
            break;
        case SettingsRow::DESK_ALERT:
            label = "DESK ALERT"; value = Settings::deskAlertName();
            break;
#if SQUACH_MESH
        case SettingsRow::DESK_SQUAD:
            label = "SQUAD ON DESK"; value = Settings::deskSquad() ? "ON" : "OFF";
            break;
        case SettingsRow::DESK_CROWD:
            label = "HOW MANY"; value = Settings::deskCrowdLabel();
            break;
        // With one visitor. A crowd of them always chats, as on the main screen.
        case SettingsRow::DESK_VISIT:
            label = "VISITOR"; value = Settings::deskFullVisit() ? "FULL VISIT" : "CHATS";
            break;
#endif
        case SettingsRow::BACKGROUND_LOCK:
            label = "LOCK BACKGROUND"; value = Settings::backgroundLocked() ? "ON" : "OFF";
            break;
        case SettingsRow::BRIGHTNESS:
            label = "BRIGHT"; value = stepperValue(r, valBuf, valBufN);
            break;
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND_VOLUME:
        case SettingsRow::SHOW_VOLUME:
            label = "VOLUME"; value = stepperValue(r, valBuf, valBufN);
            break;
#endif
        case SettingsRow::INVERT:
            label = "INVERT COLORS"; value = Settings::inverted() ? "ON" : "OFF";
            break;
        case SettingsRow::RGB_SWAP:
            label = "COLOR ORDER"; value = Settings::rgbSwapped() ? "SWAPPED" : "NORMAL";
            break;
        case SettingsRow::ROTATION_LOCK:
            label = "ROTATION LOCK"; value = Settings::rotationLocked() ? "ON" : "OFF";
            break;
#if SQW_SERIOUS
        case SettingsRow::SERIOUS:
            label = "SERIOUS MODE"; value = Settings::serious() ? "ON" : "OFF";
            break;
        case SettingsRow::SERIOUS_LOOK:
            label = "COLORS"; value = Settings::seriousLookLabel();
            break;
        case SettingsRow::SERIOUS_HOME:
            label = "HOME SCREEN"; value = Settings::seriousLog() ? "LIVE LOG" : "SUMMARY";
            break;
#endif
        case SettingsRow::SHOW_ALL:
            label = "SHOW ALL"; value = s_showAll ? "ON" : "OFF";
            break;
        case SettingsRow::BORING_MODE:
            label = "TERMINAL MODE"; value = Settings::boringMode() ? "ON" : "OFF";
            break;
        case SettingsRow::NEWSROOM:
            label = "NEWSROOM"; value = ">";
            break;
        case SettingsRow::CONFIDENCE:
            label = "ALERT FILTER"; value = Settings::minConfidenceLabel();
            break;
        case SettingsRow::AUTO_QUIET:
            label = "AUTO SNOOZE"; value = Settings::autoQuietLabel();
            break;
#if defined(CROWPANEL7)
        case SettingsRow::BUZZER:
            // NEW ONLY rather than ON: the value says what the switch does,
            // the way AT BOOT and AFTER 5 do, so nobody expects a beep per
            // alert. The rules are in crowpanel7_buzzer.h.
            label = "BUZZER"; value = Settings::buzzerOn() ? "NEW ONLY" : "OFF";
            break;
#endif
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND:
            label = "SOUND";
            snprintf(valBuf, valBufN, "%s >", Settings::soundModeName()); value = valBuf;
            break;
        case SettingsRow::SOUND_MODE:
            // ALERTS is a new device, a watch-list hit, the squad's heads-up
            // and a low battery; ALL adds everything else. See sound.h.
            label = "SOUNDS"; value = Settings::soundModeName();
            break;
        case SettingsRow::SOUND_SET:   label = "SOUND SET"; value = Settings::soundSetName(); break;
        case SettingsRow::SOUND_EACH:  label = s_narrow ? "PICK EACH" : "PICK EACH SOUND"; value = ">"; break;
        case SettingsRow::SOUND_OFTEN: label = "HOW OFTEN"; value = Settings::soundOftenName(); break;
        case SettingsRow::SHOW_SOUND:  label = "SOUND"; value = ShowMem::sound() ? "ON" : "OFF"; break;
        case SettingsRow::SHOW_BUMPERS: label = "BUMPERS TOO"; value = Settings::bumperSound() ? "ON" : "OFF"; break;
#endif
#if SQW_WIFI_5G
        case SettingsRow::WIFI_BANDS:
            // Short values: the label and its value share 240px in portrait
            // at size 2, the squeeze TYPE FILTER below is named for.
            label = "WIFI BANDS"; value = Settings::wifi5() ? "2.4+5" : "2.4";
            break;
#endif
        case SettingsRow::DETECTION_FILTER:
            // "DETECTION FILTER" (the row's own screen title, no width
            // constraint there) overlaps its own "14/14" value in
            // portrait's 240px width at this row's size-2 text --
            // confirmed with the emulator before ever touching
            // hardware. Shortened here only; the destination screen
            // keeps the full name in its title bar.
            label = "WHAT TO DETECT";
            snprintf(valBuf, valBufN, "%u/%u", (unsigned)(Settings::enabledTypeCount() + Settings::recordersEnabled()),
                     (unsigned)CATALOGUE_N + 1);   // voice recorders have a switch of their own on that page
            value = valBuf;
            break;
        case SettingsRow::MY_ALERTS:
            label = "MY ALERTS";
            snprintf(valBuf, valBufN, "%u", (unsigned)MyAlerts::count());
            value = valBuf;
            break;
        case SettingsRow::DAILY_RECAP:
            label = "DAILY RECAP";
            value = DailyRecap::label();
            break;
        case SettingsRow::IGNORED_DEVICES:
            // "IGNORED DEVICES" is the destination screen's title; the row
            // itself is shortened for the same reason TYPE FILTER above is
            // -- the full name collides with its own value on the 240px
            // portrait rotation at this row's size-2 text.
            label = "IGNORED";
            snprintf(valBuf, valBufN, "%u", (unsigned)(IgnoreList::count() + IgnoreList::snoozeCount()));
            value = valBuf;
            break;
#if defined(FREENOVE_S3) || defined(FREENOVE_S3_35) || defined(MARAUDER_V8) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || defined(MEOWKIT) || defined(ZLX_ESP32_2) || defined(CYD40) || defined(WS_S3_AMOLED175) || defined(CORES3) || (defined(CARDPUTER_ADV) && !defined(SQUACHSIM)) || defined(WAVESHARE_C5) || defined(NMTECH28) || (defined(TAB5) && !defined(CROWPANEL_P4))
        case SettingsRow::BOARD_BATTERY:
            label = "BATTERY"; boardBatteryLine(valBuf, valBufN); value = valBuf;
            break;
#endif
#if defined(TWATCH_S3)
        case SettingsRow::WATCH_BATTERY:
            label = "BATTERY"; twatchBatteryLine(valBuf, valBufN); value = valBuf;
            break;
        case SettingsRow::WATCH_RADIO:
            label = "RADIOS"; value = Settings::radioDutyName(Settings::radioDutyRaw());
            break;
        case SettingsRow::WATCH_LISTEN:
            label = "BLE LISTEN"; snprintf(valBuf, valBufN, "%u%%", (unsigned)Settings::bleListenRaw()); value = valBuf;
            break;
        case SettingsRow::WATCH_IDLE_CPU:
            label = "SLEEP CPU"; snprintf(valBuf, valBufN, "%u MHz", (unsigned)Settings::idleCpuMhzRaw()); value = valBuf;
            break;
        case SettingsRow::WATCH_BUZZ:
            label = "BUZZ"; value = Settings::buzzModeName();
            break;
        case SettingsRow::WATCH_SETTINGS:
            label = "WATCH SETTINGS"; value = ">";
            break;
        case SettingsRow::WATCH_TEMP:
            label = "CHIP TEMP"; snprintf(valBuf, valBufN, "%d C", twatchChipC()); value = valBuf;
            break;
        case SettingsRow::WARDRIVE_PAGE:
        case SettingsRow::WATCH_WARDRIVE: {
            // OFF, or what it is doing: finding the GPS, waiting for a fix, or
            // logging, with how many sightings are kept.
            label = "WARDRIVE";
            const uint8_t g = twatchGpsState();
            if (!Wardrive::enabled())  value = "OFF";
            else if (g == 4)           value = "GPS RESTING";
            else if (g <= 1)           value = "GPS STARTING";
            else if (g == 2)           value = "NO FIX YET";
            else { snprintf(valBuf, valBufN, "ON  %lu", (unsigned long)Wardrive::count()); value = valBuf; }
            break;
        }
        case SettingsRow::WATCH_QUIET_TAGS:
            label = "TAGS + RINGS"; value = Settings::quietTrackers() ? "LOG ONLY" : "ALERT";
            break;
#endif
        // The LoRa rows: the watch's and the T-Deck's (the T-Deck lists them on
        // its SYSTEM page), so outside the watch-only block above -- inside it
        // they fell through to "?" on the T-Deck (2026-10-13).
#if SQUACH_LORA
        case SettingsRow::WATCH_LORA:
            label = "LORA"; value = Settings::loraListenName();
            break;
        case SettingsRow::WATCH_LORA_CHATS: {
            label = "LORA CHATS";
            const uint16_t u = uiLoraChatUnread();
            if (u) { snprintf(valBuf, valBufN, "%u NEW", (unsigned)u); value = valBuf; }
            else value = "OPEN";
            break;
        }
        case SettingsRow::LORA_TX:
            label = "LORA TX"; value = Settings::loraTxName();
            break;
#endif
#if defined(CYD_GPS)
        case SettingsRow::WARDRIVE_PAGE:
        case SettingsRow::WATCH_WARDRIVE:
            // OFF, or what stands between it and a row, or the rows written.
            label = "WARDRIVE";
            switch (Wardrive::sdState(millis())) {
                case Wardrive::SdState::OFF:             value = "OFF"; break;
                case Wardrive::SdState::NO_CARD:         value = "NO CARD"; break;
                case Wardrive::SdState::LOW_MEMORY:      value = "LOW MEMORY"; break;
#if defined(CARDPUTER_ADV)
                // Why it is waiting: NO GPS, FINDING 3 SATS.
                case Wardrive::SdState::WAITING_FOR_FIX: value = Gnss::status(millis(), valBuf, valBufN); break;
#else
                case Wardrive::SdState::WAITING_FOR_FIX: value = "WAITING FOR FIX"; break;
#endif
                case Wardrive::SdState::LOGGING:
                    snprintf(valBuf, valBufN, "ON  %lu", (unsigned long)Wardrive::written());
                    value = valBuf;
                    break;
            }
            break;
#endif
#if defined(CARDPUTER_ADV) && defined(CYD_GPS)
        case SettingsRow::WARDRIVE_SOUND:
            label = "WARDRIVE SOUND"; value = Wardrive::soundOn() ? "ON" : "OFF";
            break;
#endif
#if SQUACH_MESH
        // ---- the FIELD JOURNAL ------------------------------------------------
        case SettingsRow::JOURNAL:
            label = "FIELD JOURNAL";
            snprintf(valBuf, valBufN, "%u/%u MET", (unsigned)Encounters::kindsMet(), (unsigned)Encounters::Kind::COUNT);
            value = valBuf;
            break;
        case SettingsRow::ENCOUNTERS:
            // Named in full where it sits among other things.
            label = s_page == SettingsPage::JOURNAL ? "ENCOUNTERS" : "RANDOM ENCOUNTERS"; value = Encounters::levelName();
            break;
        case SettingsRow::FREE_ROLL:
            label = "FREE ROLL";
            if (Encounters::level() == 0)      value = "OFF";
            else if (Encounters::freeReady())  value = "READY";
            else {
                const unsigned m = Encounters::freeInMin();
                snprintf(valBuf, valBufN, "IN %uH %02uM", m / 60, m % 60);
                value = valBuf;
            }
            break;
        case SettingsRow::JOURNAL_0: case SettingsRow::JOURNAL_1: case SettingsRow::JOURNAL_2:
        case SettingsRow::JOURNAL_3: case SettingsRow::JOURNAL_4: case SettingsRow::JOURNAL_5:
        case SettingsRow::JOURNAL_6: case SettingsRow::JOURNAL_7: case SettingsRow::JOURNAL_8:
        case SettingsRow::JOURNAL_9: {
            const Encounters::Kind k = (Encounters::Kind)((uint8_t)r - (uint8_t)SettingsRow::JOURNAL_0);
            const uint16_t n = Encounters::met(k);
            if (!n) {
                label = "???";
                value = Encounters::tierName(Encounters::tierOf(k));
            } else {
                label = Encounters::name(k);
                char when[16] = "";
                if (Encounters::firstEpoch(k)) Clock::formatEpochStamp(Encounters::firstEpoch(k), when, sizeof when);
                const uint16_t sh = Encounters::shinies(k);
                if (k == Encounters::Kind::ELDER && Encounters::photos())
                    snprintf(valBuf, valBufN, "x%u  %u PHOTO%s", (unsigned)n, (unsigned)Encounters::photos(), Encounters::photos() == 1 ? "" : "S");
                else if (sh)
                    snprintf(valBuf, valBufN, "x%u  %s  *%u SHINY", (unsigned)n, when, (unsigned)sh);
                else
                    snprintf(valBuf, valBufN, "x%u  %s", (unsigned)n, when);
                value = valBuf;
            }
            break;
        }
#endif
#if defined(CYD_GPS) || defined(TWATCH_S3)
        // ---- the WARDRIVE page ----------------------------------------------
        case SettingsRow::WD_GPS:
            label = "GPS";
#if defined(TWATCH_S3)
            {
                const uint8_t g = twatchGpsState();
                if (g == 0)      value = "OFF";
                else if (g == 4) value = "RESTING";
                else if (g == 1) value = "STARTING";
                else             value = Gnss::status(millis(), valBuf, valBufN);
            }
#else
            value = Gnss::status(millis(), valBuf, valBufN);
#endif
            break;
        case SettingsRow::WD_COUNT:
            label = "THIS DRIVE";
            snprintf(valBuf, valBufN, "%lu WIFI  %lu BT",
                     (unsigned long)Wardrive::writtenWifi(), (unsigned long)Wardrive::writtenBle());
            value = valBuf;
            break;
        case SettingsRow::WD_KEPT:
#if defined(CYD_GPS) && !defined(WD_FLASH)
            label = "FILE";
            if (Wardrive::sdFileName()[0]) value = Wardrive::sdFileName() + 1;   // without the slash
            else value = Wardrive::enabled() ? "AT THE FIRST FIX" : "NONE THIS DRIVE";
#else
            label = "KEPT";
            snprintf(valBuf, valBufN, "%lu  %lu%% FULL", (unsigned long)Wardrive::count(),
                     Wardrive::capacity() ? (unsigned long)((uint64_t)Wardrive::count() * 100 / Wardrive::capacity()) : 0UL);
            value = valBuf;
#endif
            break;
#if SQW_WIGLE_UPLOAD
        case SettingsRow::WD_UPLOAD:
            label = WigleUp::busy() ? "UPLOADING" : "UPLOAD NOW";
            value = WigleUp::status(valBuf, valBufN);
            break;
        case SettingsRow::WD_AUTO:
            label = "AUTO UPLOAD"; value = WigleUp::autoOn() ? "ON CHARGER" : "OFF";
            break;
        case SettingsRow::WD_KEY:
            label = "WIGLE KEY";
            if (WigleUp::hasKey()) value = WigleUp::keyName()[0] ? WigleUp::keyName() : "SET";
            else value = "SET IT AT SQUACHWATCH.COM";
            break;
        case SettingsRow::WD_LAST: {
            label = "LAST UPLOAD";
            const uint32_t at = WigleUp::lastEpoch();
            if (!at) value = "NEVER";
            else {
                char when[24];
                Clock::formatEpochStamp(at, when, sizeof when);
                snprintf(valBuf, valBufN, "%s  %lu", when, (unsigned long)WigleUp::lastRows());
                value = valBuf;
            }
            break;
        }
#else
        case SettingsRow::WD_WEB:
            label = "UPLOAD";
            value = "AT SQUACHWATCH.COM";
            break;
#endif
#endif
        case SettingsRow::EXT_SCREEN:
            label = "EXT SCREEN"; value = Settings::extScreen() ? "ON" : "OFF";
            break;
        case SettingsRow::PRIVACY:
            label = "PRIVACY MODE"; value = Settings::privacyMode() ? "ON" : "OFF";
            break;
#if defined(SENSE_CYD_APP)
        case SettingsRow::SENSING:
            label = "HUMAN SENSING"; value = ">";   // opens the screen
            break;
#endif
#if SQW_SPECTRUM
        case SettingsRow::SPECTRUM:
            label = "SPECTRUM"; value = ">";        // restarts into it
            break;
#endif
        case SettingsRow::CHARGE_MODE:
            label = "CHARGE MODE"; value = "START";
            break;
        case SettingsRow::LAST_RUN: {
            // The boot before this one: how long it ran before it stopped.
            label = "LAST RUN";
            uint16_t b[2], m[2];
            const uint8_t n = Settings::runHistory(b, m, 2);
            if (n < 2) value = "--";
            else { snprintf(valBuf, valBufN, "%uh %02um", (unsigned)(m[1] / 60), (unsigned)(m[1] % 60)); value = valBuf; }
            break;
        }
        case SettingsRow::POWER_SAVER:
            label = "POWER SAVER"; value = Settings::powerSaver() ? "ON" : "OFF";
            break;
        case SettingsRow::STATUS_LIGHT:
            label = "STATUS LIGHT"; value = Settings::lightOn() ? "ON" : "OFF";
            break;
        case SettingsRow::SECURITY:
            label = "SECURITY"; value = Security::enabled() ? "PIN ON" : "OFF";
            break;
        case SettingsRow::CALIBRATE:
#if defined(TAB5)
            label = "SCREEN CHECK";
#else
            label = "CALIBRATE TOUCH";
#endif
            break;
        case SettingsRow::CHECK_COLORS:
            label = "CHECK COLORS";
            break;
        case SettingsRow::DIAGNOSTICS:
            label = "DIAGNOSTICS";
            break;
        case SettingsRow::UPDATE_FIRMWARE:
            // The row names the newer version when one is known, so the boot
            // check and a member's hello have somewhere to point.
            label = "UPDATE FIRMWARE";
            if (OtaCore::availableVersion()[0]) { snprintf(valBuf, valBufN, "v%s >", OtaCore::availableVersion()); value = valBuf; }
            else value = OtaCore::underLauncher() ? "BY LAUNCHER" : ">";
            break;
        case SettingsRow::UPDATE_CHECK:
            label = "UPDATE CHECK"; value = Settings::updateCheck() ? "AT BOOT" : "OFF";
            break;
        case SettingsRow::NEWS_FEED:
            label = "NEWS FEED"; value = Settings::newsFeed() ? "AT BOOT" : "OFF";
            break;
        case SettingsRow::WIFI_NETWORKS:
            label = "WIFI NETWORKS";
            if (OtaWifi::savedCount()) { snprintf(valBuf, valBufN, "%u SAVED >", (unsigned)OtaWifi::savedCount()); value = valBuf; }
            else value = "NONE >";
            break;
        case SettingsRow::SHARE_LOGS:
            // Over the saved network, so it needs one.
            label = "SHARE LOGS";
            value = OtaWifi::savedCount() ? "WIFI >" : "NO WIFI >";
            break;
        case SettingsRow::TIME_ZONE:
            // Two arrows like BRIGHT's minus and plus: the left half of the
            // row steps west, the right half east, so going one past your
            // zone is one tap back rather than a lap of the world.
            label = "ZONE <  >"; value = Settings::timeZoneName();
            break;
        case SettingsRow::REPLAY_INTRO:
            label = "REPLAY INTRO";
            break;
        case SettingsRow::SHOW_OFF:
            label = "SHOW OFF";
            break;
        case SettingsRow::SHADES_COLOR:
            label = "SHADES COLOR"; value = Squachy::shadesColorName();
            break;
        // "SIZE" rather than "SQUACHY SIZE": this row is already under the
        // SQUACHY heading, and the longer label plus "MEDIUM" overruns a
        // 240px portrait row by two pixels at text size 2.
        case SettingsRow::SQUACHY_SIZE:
            label = "SIZE"; value = Settings::squachySizeLabel();
            break;
#if SQUACH_MESH
        case SettingsRow::SQUACHY_NAME: {
            // What he is actually called: the typed name if there is one,
            // else the curated one. Squachy::nickname() resolves that, so
            // this row cannot disagree with the nameplate. There used to be
            // a second row, NICKNAME, cycling the curated list on its own;
            // once a name was typed it changed something nothing showed.
            label = "NAME";
            value = Squachy::nickname();
            break;
        }
        case SettingsRow::SQUACHMESH:
            label = "SQUACHMESH";
            value = Settings::meshSummary();
            break;
#endif
        case SettingsRow::OUTFIT:
        case SettingsRow::PET:
            label = r == SettingsRow::OUTFIT ? "OUTFIT" : "PET";
            if (Squachy::jailed()) {
                // Serving time: both rows say how long, and neither moves.
                const uint32_t left = (Squachy::jailLeftMs() + 999) / 1000;
                snprintf(valBuf, valBufN, "SERVING %u:%02u", (unsigned)(left / 60), (unsigned)(left % 60));
                value = valBuf;
            } else if (r == SettingsRow::OUTFIT) {
                snprintf(valBuf, valBufN, "%s (%u/%u)", Squachy::outfitName(),
                         (unsigned)Squachy::unlockedOutfitCount(), (unsigned)Squachy::outfitCount());
                value = valBuf;
            } else {
                value = Squachy::petName();
            }
            break;
        case SettingsRow::BANTER:
            label = "BANTER";
            value = Settings::banterName();
            break;
        case SettingsRow::DET_STYLE:
            label = "TOP BOXES";
            value = !Settings::detXp() ? "CLASSIC" : Settings::pillWords() ? "WORDS" : "ICONS";
            break;
#if defined(TDECK_PLUS)
        case SettingsRow::KEY_LIGHT:
            label = "KEYBOARD LIGHT";
            value = Settings::keyLight() ? "ON" : "ALT+B";
            break;
#endif
        case SettingsRow::LAVA_LAMP:
            label = "LAVA LAMP";
            value = Settings::lavaLamp() ? "ON" : "OFF";
            break;
        case SettingsRow::SEASONAL:
            label = "SEASONAL";
            value = Settings::seasonal() ? "AUTO" : "OFF";
            break;
        case SettingsRow::VIEW_DIARY:
            label = "SQUACHY'S DIARY";
            break;
        case SettingsRow::BINGO: {
            label = "BINGO";
            static char bingoVal[12];
            snprintf(bingoVal, sizeof bingoVal, "%u/16 >", (unsigned)Bingo::markedCount());
            value = bingoVal;
            break;
        }
        case SettingsRow::CRYPTID_GUIDE:
            label = "CRYPTID FIELD GUIDE";
            value = Squachy::mothmanUnlocked() ? "1/1 >" : "0/1 >";
            break;
        case SettingsRow::DEX: {
            label = "SQUACHY-DEX";
            static char dexVal[12];
            snprintf(dexVal, sizeof dexVal, "%u/%u >", (unsigned)s_dexCaught, (unsigned)Dex::ENTRIES);
            value = dexVal;
            break;
        }
        case SettingsRow::DESK_MODE:
            label = "DESK SETTINGS";
            value = ">";
            break;
        case SettingsRow::RESTORE_DEFAULTS:
            label = "RESTORE DEFAULTS"; value = nullptr;
            break;
#if SQW_SD_SAVE
        case SettingsRow::SD_SAVE:
            label = "CARD BACKUP"; value = SdSave::status(valBuf, valBufN);
            break;
        case SettingsRow::SD_LOAD:
            label = "LOAD A SAVE"; value = ">";
            break;
#endif
        case SettingsRow::RESET_STATS:
            label = "RESET STATS";
            snprintf(valBuf, valBufN, "%lu total", (unsigned long)eng.lifetimeTotal());
            value = valBuf;
            danger = true;
            break;
        case SettingsRow::APPEARANCE:
            label = "APPEARANCE"; value = ">";
            break;
        case SettingsRow::AURA:
            label = "AURA"; value = Settings::auraShown() ? "LIT" : "OUT";
            break;
        case SettingsRow::STAR_LOOK:   // his outfits in 3D are an art pack
            label = "SQUACHY"; value = !Settings::starLook() ? "DRAWN" : Squachy::outfitIndex() == 0 || Wear::ready() ? "3D" : "3D UNDRESSED";
            break;
        case SettingsRow::FONTS:
            label = "FONTS"; value = ">";
            break;
        case SettingsRow::ALERT_CARD:
            label = "ALERT CARD"; value = ">";
            break;
        case SettingsRow::ALERT_STYLE:
            label = "STYLE"; value = AlertSkin::name(Settings::alertSkin());
            break;
        case SettingsRow::ALERT_MOTION:
            label = "OPEN WITH ANIMATION"; value = Settings::alertAnimate() ? "YES" : "NO";
            break;
        case SettingsRow::ALERT_DESK:
            label = "SUNSET BEHIND"; value = Settings::alertSunset() ? "YES" : "NO";
            break;
        case SettingsRow::FONT_MENUS:   label = "MENUS";   value = nullptr; break;
        case SettingsRow::FONT_TEXT:    label = "TEXT";    value = nullptr; break;
        case SettingsRow::FONT_BUTTONS: label = "BUTTONS"; value = nullptr; break;
        case SettingsRow::FONT_BUBBLES: label = "BUBBLES"; value = nullptr; break;
        case SettingsRow::FONT_XP:      label = "TOP BOXES"; value = nullptr; break;
        case SettingsRow::FONT_PETS:    label = "PETS"; value = nullptr; break;
        case SettingsRow::FONT_TERMINAL: label = "TERMINAL"; value = nullptr; break;
        case SettingsRow::TEXT_SPEED:   label = "TEXT SPEED"; value = Settings::textSpeedName(); break;
        case SettingsRow::FONT_PREVIEW: label = "PREVIEW"; value = nullptr; break;
        case SettingsRow::BACK:
            label = "< BACK";
            break;
        default:
            label = "?";
#if SQW_SOUND_ROWS
            if (isSoundEv(r)) {
                static const char* const N[SoundKit::EV_COUNT] = {
                    "TRACKER", "CAMERA", "POLICE", "DRONE", "HACKER", "OTHERS", "WATCH LIST", "SQUAD", "BATTERY",
                    "MESSAGE", "VISITOR", "THROW", "LANDING", "PLUGGED IN", "UNPLUGGED", "GPS FOUND", "GPS LOST" };
                label = N[soundEv(r)];
                value = SoundKit::soundName(Settings::soundPick(soundEv(r)), soundEv(r));
            }
#endif
            break;
    }
}

// Where you are, across the top of a sub-page: the parent dim, the page
// bright, between the two corner icons. The main page needs no sign.
static const char* pageName(SettingsPage p) {
    switch (p) {
        case SettingsPage::APPEARANCE: return "APPEARANCE";
        case SettingsPage::SYSTEM:     return "SYSTEM";
        case SettingsPage::DESK:       return "DESK SETTINGS";
        case SettingsPage::WATCH:      return "WATCH SETTINGS";
        case SettingsPage::FONTS:      return "FONTS";
        case SettingsPage::ALERT_CARD: return "ALERT CARD";
        case SettingsPage::WARDRIVE:   return "WARDRIVE";
        case SettingsPage::JOURNAL:    return "FIELD JOURNAL";
        case SettingsPage::SOUND:      return "SOUND";
        case SettingsPage::SOUND_EACH: return "EACH SOUND";
        default:                       return "SETTINGS";
    }
}
static void drawPath(TFT_eSPI& t, int w) {
    char s[48];
#if defined(SQW_SMALL)
    if (s_page == SettingsPage::MAIN) snprintf(s, sizeof s, "SETTINGS");
#else
    if (s_page == SettingsPage::MAIN) snprintf(s, sizeof s, w < 300 ? "Hold a row for help" : "Hold a row to see what it does");
#endif
    else snprintf(s, sizeof s, "%s > %s", pageName(uiSettingsParentPage()), pageName(s_page));
    // Where both do not fit, the page itself.
    if ((int)strlen(s) * 6 > Theme::titleBarRightIconsX(w) - Theme::TITLE_ICON_W - 8) snprintf(s, sizeof s, "%s", pageName(s_page));
    Theme::titleStrip(t, s);
}

// Is this row at the value a fresh board has? Only the rows whose default is
// known here get a dot and a place in the group's RESET; the rest are
// readings, pages, or things with no sensible "default" (a time zone).
static bool rowIsDefault(SettingsRow r) {
    switch (r) {
        case SettingsRow::BIG_BUTTONS:    return !Settings::bigButtons();
        case SettingsRow::BUTTON_LOOK:    return Settings::buttonLook() == 0;
        case SettingsRow::THEME:          return Settings::paletteIndex() == 0;
        case SettingsRow::BACKGROUND:     return Settings::background() == Settings::Background::SYNTHWAVE;
        case SettingsRow::ROTATION_LOCK:  return Settings::rotationLocked() == Settings::defaultRotationLock();
        case SettingsRow::BORING_MODE:    return !Settings::boringMode();
        case SettingsRow::CONFIDENCE:     return Settings::minConfidence() == Confidence::LOW_CONF;
        case SettingsRow::AUTO_QUIET:     return Settings::autoQuietAfter() == 0;
        case SettingsRow::PRIVACY:        return !Settings::privacyMode();
        case SettingsRow::SEASONAL:       return Settings::seasonal();
        case SettingsRow::LAVA_LAMP:      return Settings::lavaLamp();
        case SettingsRow::KEY_LIGHT:      return !Settings::keyLight();
        case SettingsRow::DET_STYLE:      return Settings::detXp() && !Settings::pillWords();
        case SettingsRow::AURA:           return Settings::auraShown();
        case SettingsRow::STAR_LOOK:      return !Settings::starLook();
        case SettingsRow::ALERT_MOTION:   return Settings::alertAnimate();
        case SettingsRow::ALERT_DESK:     return Settings::alertSunset();
        case SettingsRow::ALERT_STYLE:    return Settings::alertSkin() == Settings::defaultAlertSkin();
        case SettingsRow::TEXT_SPEED:     return Settings::textSpeed() == 0;
        case SettingsRow::BANTER:         return Settings::banter() == 2;
        case SettingsRow::CLOCK_FORMAT:   return !Settings::clock24Hour();
        case SettingsRow::UPDATE_CHECK:   return Settings::updateCheck();
        case SettingsRow::SD_SAVE:        return Settings::sdSave();
        case SettingsRow::NEWS_FEED:      return !Settings::newsFeed();
        case SettingsRow::DAILY_RECAP:    return DailyRecap::hour() == 0;
        case SettingsRow::WATCH_QUIET_TAGS: return Settings::quietTrackers();
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND_MODE:     return Settings::soundMode() == 0;
        case SettingsRow::SOUND_SET:      return Settings::soundSet() == SoundKit::SET_DEFAULT;
        case SettingsRow::SOUND_OFTEN:    return Settings::soundOften() == SoundKit::CALM;
        case SettingsRow::SHOW_BUMPERS:   return !Settings::bumperSound();
#endif
        default:                          return true;
    }
}
// Back to how it came, through the same setters a tap uses, so nothing is
// written that a tap could not have written. The cycles are bounded.
static void resetRow(SettingsRow r) {
    int guard = 0;
    switch (r) {
        case SettingsRow::THEME:          while (!rowIsDefault(r) && guard++ < 40) Settings::cyclePalette(); break;
        case SettingsRow::BACKGROUND:     while (!rowIsDefault(r) && guard++ < 40) Settings::cycleBackground(); break;
        case SettingsRow::ROTATION_LOCK:  if (!rowIsDefault(r)) Settings::toggleRotationLock(); break;
        case SettingsRow::BORING_MODE:    if (!rowIsDefault(r)) Settings::toggleBoringMode(); break;
        case SettingsRow::CONFIDENCE:     while (!rowIsDefault(r) && guard++ < 8) Settings::cycleMinConfidence(); break;
        case SettingsRow::AUTO_QUIET:     while (!rowIsDefault(r) && guard++ < 8) Settings::cycleAutoQuiet(); break;
        case SettingsRow::PRIVACY:        if (!rowIsDefault(r)) Settings::togglePrivacyMode(); break;
        case SettingsRow::SEASONAL:       if (!rowIsDefault(r)) Settings::toggleSeasonal(); break;
        case SettingsRow::LAVA_LAMP:      if (!rowIsDefault(r)) Settings::toggleLavaLamp(); break;
        case SettingsRow::KEY_LIGHT:      if (!rowIsDefault(r)) Settings::toggleKeyLight(); break;
        case SettingsRow::DET_STYLE:      while (!rowIsDefault(r) && guard++ < 4) Settings::cycleDetStyle(); break;
        case SettingsRow::AURA:           if (!rowIsDefault(r)) Settings::toggleAura(); break;
        case SettingsRow::STAR_LOOK:      if (!rowIsDefault(r)) Settings::toggleStarLook(); break;
        case SettingsRow::ALERT_MOTION:   if (!rowIsDefault(r)) Settings::toggleAlertAnimate(); break;
        case SettingsRow::ALERT_DESK:     if (!rowIsDefault(r)) Settings::toggleAlertSunset(); break;
        case SettingsRow::ALERT_STYLE:    while (!rowIsDefault(r) && guard++ < 24) Settings::cycleAlertSkin(false); break;
        case SettingsRow::TEXT_SPEED:     while (!rowIsDefault(r) && guard++ < 4) Settings::cycleTextSpeed(); break;
        case SettingsRow::BANTER:         while (!rowIsDefault(r) && guard++ < 8) Settings::cycleBanter(); break;
        case SettingsRow::CLOCK_FORMAT:   if (!rowIsDefault(r)) Settings::toggleClock24Hour(); break;
        case SettingsRow::UPDATE_CHECK:   if (!rowIsDefault(r)) Settings::toggleUpdateCheck(); break;
        case SettingsRow::SD_SAVE:        if (!rowIsDefault(r)) Settings::toggleSdSave(); break;
        case SettingsRow::NEWS_FEED:      if (!rowIsDefault(r)) Settings::toggleNewsFeed(); break;
        case SettingsRow::DAILY_RECAP:    while (!rowIsDefault(r) && guard++ < 8) DailyRecap::cycleHour(); break;
        case SettingsRow::WATCH_QUIET_TAGS: if (!rowIsDefault(r)) Settings::toggleQuietTrackers(); break;
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND_MODE:     while (!rowIsDefault(r) && guard++ < 4) Settings::cycleSoundMode(); break;
        case SettingsRow::SOUND_SET:      if (!rowIsDefault(r)) Settings::setSoundSet(SoundKit::SET_DEFAULT); break;
        case SettingsRow::SOUND_OFTEN:    while (!rowIsDefault(r) && guard++ < 4) Settings::cycleSoundOften(); break;
        case SettingsRow::SHOW_BUMPERS:   if (!rowIsDefault(r)) Settings::toggleBumperSound(); break;
#endif
        default: break;
    }
}
static void resetGroup(RowGroupId g) {
    for (uint8_t i = 0; i < s_fullN; i++)
        if (!s_fullItems[i].isHeader && s_fullItems[i].group == g) resetRow(s_fullItems[i].row);
}
void uiSettingsRestoreDefaults() {
    Settings::restoreDefaults();
#if SQW_SOUND_ROWS
    ShowMem::begin(); ShowMem::setSound(true);
#endif
    helpClose();
    s_folded = 0;
    Settings::setFoldMask(0);
}

static const char* groupSummary(RowGroupId g, const DetectionEngine& eng, bool folded, char* buf, size_t n) {
    (void)eng;
    unsigned rows = 0, sw = 0, on = 0;
    for (uint8_t i = 0; i < s_fullN; i++) {
        if (s_fullItems[i].isHeader || s_fullItems[i].group != g || s_fullItems[i].row == SettingsRow::TURNED_OFF) continue;
        rows++;
        char vb[24];
        const char* label; const char* value; bool danger;
        rowContent(s_fullItems[i].row, eng, vb, sizeof vb, label, value, danger);
        const ValueKind k = valueKind(value);
        if (k == ValueKind::SWITCH_ON)  { sw++; on++; }
        if (k == ValueKind::SWITCH_OFF) { sw++; }
    }
    if (folded) { snprintf(buf, n, "%u ROWS", rows); return buf; }
    if (g == RowGroupId::SYSTEM && Settings::privacyMode()) return "PRIVACY ON";
    if (sw >= 2) { snprintf(buf, n, "%u OF %u ON", on, sw); return buf; }
    return "";
}

// ---- folding, presses, the row changed last (main.cpp) ----------------------------------
// A tap on a strip folds its card to the strip alone, or opens it again; the
// choice is remembered. The RESET chip on a strip puts that group back.
// Returns 0 for a tap on nothing of the kind, 1 for a fold or unfold, 2 for a
// reset.
uint8_t uiSettingsHeaderTap(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (SQW_GRID) return 0;
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, screenH, top, bodyBottom, rowH, headerH, tallH);
    DisplayItem items[LIST_MAX_N + 8];
    const uint8_t n = buildDisplayList(items);
    { const int m = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
      if (g_scroll > m) g_scroll = m;
      setCardSpan(listW(t, screenW, m), screenW); }
    int cy = top;
    for (int idx = g_scroll; idx < n; idx++) {
        const int itemH = itemHeight(items[idx], rowH, headerH, tallH);
        if (cy + itemH > bodyBottom) break;
        if (y >= cy && y < cy + itemH) {
            if (!items[idx].isHeader) return 0;
            const RowGroupId g = items[idx].group;
            int rx, rw;
            if (resetChip(t, g, rx, rw) && x >= rx - 4 && x < rx + rw + 4) {
                resetGroup(g);
                Theme::showToast("BACK TO DEFAULT", groupName(g), groupColor(g));
                return 2;
            }
            if (!pageFolds()) return 0;
            s_folded ^= foldBit(g);
            Settings::setFoldMask(s_folded);
            static bool s_said = false;
            if ((s_folded & foldBit(g)) && !s_said) {
                s_said = true;
                Theme::showToast("FOLDED", "Tap the strip to open it", groupColor(g));
            }
            return 1;
        }
        cy += itemH;
    }
    return 0;
}
void uiSettingsPress(int y) { s_pressY = y; }
void uiSettingsRelease(uint32_t now) {
    if (s_pressY < 0) return;
    s_pressUpY = s_pressY; s_pressUpMs = now; s_pressY = -1;
}
void uiSettingsNoteChanged(SettingsRow r, uint32_t now) {
    s_animRow = r; s_animAt = now;
    if (s_curAt && now - s_curAt < 1000) return;      // a cursor board shows its help another way
    if (r == s_helpRow || !helpFor(r)) return;
    s_helpRow = r; s_helpFresh = true;
}

// ---- a row held: what it does, in full ----
static SettingsRow s_peekRow = SettingsRow::NONE;
static int s_peekY = 0;
void uiSettingsPeek(SettingsRow r, int y) { s_peekRow = helpFor(r) ? r : SettingsRow::NONE; s_peekY = y; }
bool uiSettingsPeeking() { return s_peekRow != SettingsRow::NONE; }
static void drawPeek(TFT_eSPI& t, int w, int h, const DetectionEngine& eng) {
    const RowHelp* hp = s_peekRow == SettingsRow::NONE ? nullptr : helpFor(s_peekRow);
    if (!hp) return;
    char vb[24]; const char* label; const char* value; bool danger;
    rowContent(s_peekRow, eng, vb, sizeof vb, label, value, danger);
    const char* text = hp->more ? hp->more : hp->one;
    const int pw = w > 460 ? 440 : w - 16, x = (w - pw) / 2, m = 8;
    Theme::bodyFontOn(t);
    const int lh = t.fontHeight() + (h < 200 ? 1 : 3);
    const int n = Ask::words(t, text, 0, 0, pw - 2 * m, lh, 16, false);
    t.setTextFont(1); t.setTextSize(w < 200 ? 1 : 2);
    const int th = t.fontHeight();
    const int ph = m + th + 6 + (n + 1) * lh + m;
    // In the half the finger is not in, so the thumb never covers it.
    int y = s_peekY > h / 2 ? 18 : h - backH(w) - ph - 2;
    if (y < 0 || y + ph > h) y = (h - ph) / 2;
    t.fillRect(x, y, pw, ph, Theme::BG);
    t.drawRect(x, y, pw, ph, Theme::CYAN);
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(x + m, y + m); t.print(label);
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::WHITE, Theme::BG);
    Ask::words(t, text, x + m, y + m + th + 6, pw - 2 * m, lh, 16, true);
    t.setTextColor(Theme::blend(Theme::WHITE, Theme::BG, 110), Theme::BG);
    t.setCursor(x + m, y + m + th + 6 + n * lh + 1); t.print(SQW_GRID ? "Tap to close" : "Let go to close");
    Theme::bodyFontOff(t);
}

void uiSettingsCursorHelp(TFT_eSPI& t, SettingsRow r, int y, uint32_t now) {
    static SettingsRow last = SettingsRow::NONE;
    static uint32_t since = 0;
    s_curAt = now ? now : 1;
    if (r != last) { last = r; since = now; }
    const RowHelp* hp = helpFor(r);
    if (!hp || s_confirmRow != SettingsRow::NONE || s_page == SettingsPage::FONTS) return;
    const int w = t.width(), h = t.height();
    // The line at once; rested on, the whole of it. At the edge the cursor is not at.
    const char* text = hp->more && now - since > 2500 ? hp->more : hp->one;
    Theme::bodyFontOn(t);
    const int lh = t.fontHeight() + 1, n = Ask::words(t, text, 0, 0, w - 10, lh, 12, false), ph = n * lh + 5;
    const int py = y > h / 2 ? 0 : h - ph;
    t.fillRect(0, py, w, ph, Theme::BG);
    t.drawFastHLine(0, py ? py : ph - 1, w, Theme::CYAN);
    t.setTextColor(Theme::CYAN, Theme::BG);
    Ask::words(t, text, 5, py + 3, w - 10, lh, 12, true);
    Theme::bodyFontOff(t);
}

// The names behind the red card at the top of the list.
static void offNames(TFT_eSPI& t, char* out, size_t n, int maxW) {
    out[0] = 0;
    uint8_t left = Settings::offByHand();
    for (uint8_t i = 0; i <= CATALOGUE_N && left; i++) {
        const bool rec = i == CATALOGUE_N;
        if (rec ? Settings::recordersEnabled() : !Settings::typeOffByHand(catalogueAt(i))) continue;
        char next[72];
        snprintf(next, sizeof next, "%s%s%s", out, out[0] ? ", " : "", rec ? "RECORDER" : Plain::shortName(catalogueAt(i)));
        char all[80];
        snprintf(all, sizeof all, left > 1 ? "%s +%u" : "%s", next, (unsigned)(left - 1));
        if (out[0] && t.textWidth(all) > maxW) break;
        snprintf(out, n, "%s", next); left--;
    }
    if (left) { const size_t k = strlen(out); snprintf(out + k, n - k, " +%u", (unsigned)left); }
}
static void drawTurnedOff(TFT_eSPI& t, int y, int hgt) {
    const int x0 = CARD_X0, x1 = s_cardX1;
    const uint16_t fill = Theme::blend(Theme::BG, Theme::RED, 60);
    t.fillRect(x0, y, x1 - x0, hgt, fill);
    t.drawRect(x0, y, x1 - x0, hgt, Theme::RED);
    chamferTop(t, x0, x1, y); chamferBottom(t, x0, x1, y + hgt);
    Theme::bodyFontOn(t);
    const char* head = s_narrow ? "OFF: " : "YOU TURNED OFF: ";
    char names[76];
    const int hw = t.textWidth(head);
    offNames(t, names, sizeof names, x1 - x0 - 14 - hw);
    t.setTextColor(Theme::WHITE, fill);
    t.setCursor(x0 + 7, y + 4); t.print(head); t.print(names);
    t.setTextColor(Theme::AMBER, fill);
    t.setCursor(x0 + 7, y + 4 + t.fontHeight() + 3); t.print(s_narrow ? "Tap: back on" : "Tap to turn them back on");
    Theme::bodyFontOff(t);
}

void uiSettingsTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    int w = t.width(), h = t.height();

    // buildDisplayList() has no engine of its own and is called by the hit test
    // too, so the answer is cached here once a frame. Same pattern ui_clear.cpp
    // uses for the crowd's tap targets.
    s_hasWatch = eng.watching();
    s_hasHunt  = eng.huntKind()  != DetectionEngine::WatchKind::NONE;
    s_dexCaught = uiDexCaught(eng);
    char pv[40];
    if (WatchList::count() == 1)  snprintf(s_watchLabel, sizeof s_watchLabel, "%s", Privacy::name(WatchList::name(0), pv, sizeof pv));
    else if (s_hasWatch)          snprintf(s_watchLabel, sizeof s_watchLabel, "%u OF %u", (unsigned)WatchList::count(), (unsigned)WatchList::MAX);
    else                          snprintf(s_watchLabel, sizeof s_watchLabel, "EMPTY");
    if (s_hasHunt)  { strncpy(s_huntLabel,  Privacy::name(eng.huntLabel(),  pv, sizeof pv), sizeof(s_huntLabel)  - 1); s_huntLabel[sizeof(s_huntLabel)  - 1] = 0; }

    s_nowMs = now;
#if SQW_GRID
    const int bodyBottom = h;
    const bool wallpaper = gridBegin(t, eng);     // most pages cover it
#else
    const bool wallpaper = true;
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, h, top, bodyBottom, rowH, headerH, tallH);
#endif
    if (!s_foldLoaded) { s_folded = Settings::foldMask(); s_foldLoaded = true; }

    // Whatever background style CLEAR is showing, drawn at reduced
    // strength behind this screen's own rows -- see
    // Theme::dimPaletteForOverlay()'s comment for how (temporarily
    // blending the shared palette toward BG, not per-pixel alpha,
    // which TFT_eSPI can't do cheaply). 179/256 =~ 70% toward BG, i.e.
    // the effect reads at roughly 30% of its normal strength.
    Theme::Palette saved = Theme::dimPaletteForOverlay(179);
        // The background starts at the TOP OF THE SCREEN, not at the body's own
    // top. Those first sixteen rows used to be the title bar's; nothing owns
    // them now except the two corner buttons, which draw their own opaque
    // boxes over whatever is behind them. Leaving the animation to start
    // below them left a flat dead strip across the top of this screen --
    // the same relic CLEAR had, and the same fix.
    //
    // Only the BACKGROUND moves. Everything else on this screen still
    // begins where it did, so no content shifts.
    const int bgTop = 0;
    if (wallpaper && !Theme::stillBackdrop(t)) switch (Settings::background()) {
        case Settings::Background::STARFIELD: Theme::drawStarfield(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TOASTERS:   Theme::drawFlyingToasters(t, now, bgTop, bodyBottom); break;
        case Settings::Background::AQUARIUM:   Theme::drawAquarium(t, now, bgTop, bodyBottom); break;
        case Settings::Background::TERMINAL:   Theme::drawTerminalLog(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIREFLIES:  Theme::drawFireflies(t, now, bgTop, bodyBottom); break;
        case Settings::Background::FIRE:       Theme::drawFire(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SNOWFALL:   Theme::drawSnowfall(t, now, bgTop, bodyBottom); break;
        case Settings::Background::SPECTRUM:   Theme::drawGibson(t, now, bgTop, bodyBottom, eng); break;
        case Settings::Background::SYNTHWAVE: Theme::drawSynthwave(t, now, bgTop, bodyBottom); break;
        case Settings::Background::ALLEY:     Theme::drawAlley(t, now, bgTop, bodyBottom); break;
        // Fills rather than skips -- see the note in drawActiveBackground.
        case Settings::Background::BLACK:      t.fillRect(0, bgTop, t.width(), bodyBottom - bgTop, Theme::BG); break;
        default:                               Theme::drawDigitalRain(t, now, bgTop, bodyBottom, true); break;
    }
    Theme::restorePalette(saved);

    const char* pageTitle = ">> SETTINGS <<";
    if (s_page == SettingsPage::APPEARANCE) pageTitle = ">> APPEARANCE <<";
    else if (s_page == SettingsPage::SYSTEM) pageTitle = ">> SYSTEM <<";
    else if (s_page == SettingsPage::DESK)   pageTitle = ">> DESK SETTINGS <<";
    else if (s_page == SettingsPage::WATCH)  pageTitle = ">> WATCH SETTINGS <<";
    else if (s_page == SettingsPage::FONTS)  pageTitle = ">> FONTS <<";
    else if (s_page == SettingsPage::ALERT_CARD) pageTitle = ">> ALERT CARD <<";
    else if (s_page == SettingsPage::WARDRIVE) pageTitle = ">> WARDRIVE <<";
    else if (s_page == SettingsPage::JOURNAL) pageTitle = ">> FIELD JOURNAL <<";
    else if (s_page == SettingsPage::SOUND) pageTitle = ">> SOUND <<";
    else if (s_page == SettingsPage::SOUND_EACH) pageTitle = ">> EACH SOUND <<";
    Theme::drawTitleBar(t, pageTitle);
#if SQW_GRID
    gridDraw(t, now);
    if (const ConfirmText* ct = confirmTextFor(s_confirmRow)) Ask::draw(t, ct->q);
#else
    drawPath(t, w);

    // +6, not +4: four group headers plus the two tracking rows.
    DisplayItem items[LIST_MAX_N + 8];
    uint8_t n = buildDisplayList(items);
    // Clamped here rather than in uiSettingsScroll(): row heights come from
    // live font metrics, which that function has no display to ask.
    const int maxS = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
    if (g_scroll > maxS) g_scroll = maxS;
    const int lw = listW(t, w, maxS);   // the rows' width: the scroll bar has the rest
    setCardSpan(lw, w);

    // A row that opened its help past the bottom: lift the list by just that
    // much. Whole rows leave at the top and the rest is a gap there, so the
    // touched row stays under the finger.
    if (s_helpFresh) {
        s_helpFresh = false;
        int at = top, k = g_scroll;
        while (k < n && (items[k].isHeader || items[k].row != s_helpRow)) at += itemHeight(items[k++], rowH, headerH, tallH);
        const int over = k < n ? at + itemHeight(items[k], rowH, headerH, tallH) - bodyBottom : 0;
        if (over > 0 && k < n) {
            int gone = s_pad;
            top -= s_pad;
            while (gone < over && g_scroll < k) gone += itemHeight(items[g_scroll++], rowH, headerH, tallH);
            s_pad = gone > over ? gone - over : 0;
            top += s_pad;
        }
    }

    int y = top;
    int idx = g_scroll;
    int visibleCount = 0;
    while (idx < n) {
        int itemH = itemHeight(items[idx], rowH, headerH, tallH);
        if (y + itemH > bodyBottom) break;
        const bool open = !items[idx].isHeader && helpOpen(items[idx].row);
        if (open) itemH -= s_helpH;
        s_rowJoin = open;
        if (!items[idx].isHeader && items[idx].row == SettingsRow::TURNED_OFF) {
            drawTurnedOff(t, y, itemH);
        } else if (items[idx].isHeader) {
            drawHeader(t, lw, y, itemH, items[idx].group, eng);
        } else {
            char valBuf[24];
            const char* label;
            const char* value;
            bool danger;
            rowContent(items[idx].row, eng, valBuf, sizeof(valBuf), label, value, danger);
            // The card slice under this row: its group, and whether it is the
            // last row of the card (the next item is a strip, or nothing).
            s_rowGroup = items[idx].group;
            s_rowLast  = idx + 1 >= n || items[idx + 1].isHeader;
            s_rowDotFor = items[idx].row;
            // Switched off by boring mode: greyed, with the reason where the
            // value goes, rather than gone. See isSquachyOnlyRow().
            const bool off = Settings::boringMode() && isSquachyOnlyRow(items[idx].row);
            if (off) {
                drawRow(t, lw, y, itemH, label, "terminal", false, Theme::W95_SHADOW, h > w);
            } else if (isTwoLineRow(items[idx].row)) {
                drawTwoLineRow(t, lw, y, itemH, label, value, groupColor(items[idx].group),
                               items[idx].row == SettingsRow::BACKGROUND ||
                               items[idx].row == SettingsRow::DESK_BACKGROUND);
            } else if (isFontRow(items[idx].row)) {
                drawFontRow(t, lw, y, itemH, label, fontKindFor(items[idx].row), groupColor(items[idx].group));
            } else if (isStepperRow(items[idx].row)) {
                drawStepperRow(t, lw, y, itemH, label, value, groupColor(items[idx].group), h > w);
            } else {
                drawRow(t, lw, y, itemH, label, value, danger, groupColor(items[idx].group),
                        h > w);
            }
            s_rowDotFor = SettingsRow::NONE;
        }
        y += itemH;
        if (open) {
            s_rowJoin = false;
            rowPanel(t, lw, y, s_helpH);
            Theme::bodyFontOn(t);
            t.setTextColor(Theme::CYAN, s_rowFill);
            Ask::words(t, helpFor(s_helpRow)->one, CARD_X0 + 7, y + 1, s_cardX1 - CARD_X0 - 14, t.fontHeight() + 1, 6, true);
            Theme::bodyFontOff(t);
            y += s_helpH;
        }
        idx++;
        visibleCount++;
    }
    // A card cut off by the bottom of the list still closes: its last visible
    // row gets the edge, so the list never looks torn.
    if (idx < n && y > top) {
        const uint16_t edge = dimOf(groupColor(items[idx - 1].group));
        t.drawFastHLine(CARD_X0, y - 1, s_cardX1 - CARD_X0, edge);
    }

    // The bar where the page is longer than the screen; the old hairline
    // where it is not needed is nothing at all.
    (void)visibleCount;
    const BarGeom bar = barGeom(t, w, h, g_scroll, maxS, n);

    // The way out, always on screen. Drawn before the panels so a confirm or
    // an explanation sits over it rather than under.
    drawPinnedBack(t, w, h);
    if (s_page == SettingsPage::FONTS) drawFontPreview(t, w - s_barOnW, bodyBottom + 2, s_previewH);
    drawBar(t, bar);

    // Over the top of everything, so the list is still visible around it and
    // it is obvious which screen you are being asked about.
    if (const ConfirmText* ct = confirmTextFor(s_confirmRow)) Ask::draw(t, ct->q);
    else drawPeek(t, w, h, eng);
#endif
}

SettingsRow uiSettingsHitTest(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (SQW_GRID) return SettingsRow::NONE;
    (void)x; (void)screenW;
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, screenH, top, bodyBottom, rowH, headerH, tallH);

    DisplayItem items[LIST_MAX_N + 8];
    uint8_t n = buildDisplayList(items);
    // Same clamp the draw applies, so a tap can never be tested against a
    // scroll position the screen is not actually showing.
    { const int m = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
      if (g_scroll > m) g_scroll = m; }

    int cy = top;
    int idx = g_scroll;
    while (idx < n) {
        int itemH = itemHeight(items[idx], rowH, headerH, tallH);
        if (cy + itemH > bodyBottom) break;
        if (y >= cy && y < cy + itemH) {
            return items[idx].isHeader ? SettingsRow::NONE : items[idx].row;
        }
        cy += itemH;
        idx++;
    }
    return SettingsRow::NONE;
}

void uiSettingsSetFontPreview(uint8_t kind) {
    if (kind < (uint8_t)Settings::FontKind::COUNT) s_previewKind = (Settings::FontKind)kind;
}

void uiSettingsFontTap(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (SQW_GRID) return;
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, screenH, top, bodyBottom, rowH, headerH, tallH);
    DisplayItem items[LIST_MAX_N + 8];
    uint8_t n = buildDisplayList(items);
    { const int m = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
      if (g_scroll > m) g_scroll = m; }
    int cy = top;
    for (int idx = g_scroll; idx < n; idx++) {
        const int itemH = itemHeight(items[idx], rowH, headerH, tallH);
        if (cy + itemH > bodyBottom) break;
        if (y >= cy && y < cy + itemH) {
            if (items[idx].isHeader || !isFontRow(items[idx].row)) return;
            const Settings::FontKind k = fontKindFor(items[idx].row);
            int8_t lo, hi;
            Theme::fontRange(t, k, lo, hi);
            int cur = Theme::fontDelta(k);
            if (cur < lo) cur = lo;
            if (cur > hi) cur = hi;
            const SliderGeom g = sliderGeom(t, listW(t, screenW, maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH)), cy, itemH);
            // The buttons step; anywhere along the track jumps to the
            // nearest stop -- a few pixels of slack either way.
            if (x < g.minusX - 4) {                     // the label: the face, where it has one
                if (Theme::fontHasFace(k)) { Theme::toggleFontFace(k); s_previewKind = k; }
                return;
            }
            if (x < g.minusX + g.bw + 4)      cur--;
            else if (x >= g.plusX - 4)        cur++;
            else if (hi > lo) {
                const int span = g.x1 - g.x0;
                int px = x - g.x0;
                if (px < 0) px = 0;
                if (px > span) px = span;
                cur = lo + (px * (hi - lo) + span / 2) / span;
            }
            Theme::setFontDelta(t, k, cur);
            s_previewKind = k;
            return;
        }
        cy += itemH;
    }
}

int uiSettingsStepHit(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
#if SQW_GRID
    return uiCardsSide(x);
#endif
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, screenH, top, bodyBottom, rowH, headerH, tallH);
    DisplayItem items[LIST_MAX_N + 8];
    uint8_t n = buildDisplayList(items);
    { const int m = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
      if (g_scroll > m) g_scroll = m; }
    int cy = top;
    int idx = g_scroll;
    while (idx < n) {
        const int itemH = itemHeight(items[idx], rowH, headerH, tallH);
        if (cy + itemH > bodyBottom) break;
        if (y >= cy && y < cy + itemH) {
            if (items[idx].isHeader || !isStepperRow(items[idx].row)) return 0;
            if (helpOpen(items[idx].row) && y >= cy + itemH - s_helpH) return 0;   // the words under it
            char valBuf[24];
            const char* value = stepperValue(items[idx].row, valBuf, sizeof valBuf);
            int mx, px, vx, bw, bh, by;
            const int lw2 = listW(t, screenW, maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH));
            setCardSpan(lw2, screenW);
            stepperLayout(t, lw2, cy, itemH, screenH > screenW, value, mx, px, vx, bw, bh, by);
            // A few pixels of slack either side: the buttons are the row's
            // height already, and a near miss should count, not do nothing.
            if (x >= mx - 4 && x < mx + bw + 4) return -1;
            if (x >= px - 4 && x < px + bw + 4) return 1;
            return 0;
        }
        cy += itemH;
        idx++;
    }
    return 0;
}

// ---- the scroll bar's touches (main.cpp) ----------------------------------------
static BarGeom barNow(TFT_eSPI& t, int screenW, int screenH) {
    int top, bodyBottom, rowH, headerH, tallH;
    computeGeom(t, screenH, top, bodyBottom, rowH, headerH, tallH);
    DisplayItem items[LIST_MAX_N + 8];
    const uint8_t n = buildDisplayList(items);
    const int m = maxScroll(items, n, top, bodyBottom, rowH, headerH, tallH);
    if (g_scroll > m) g_scroll = m;
    BarGeom g = barGeom(t, screenW, screenH, g_scroll, m, n);
    g_barMax = m;
    return g;
}

uint8_t uiSettingsBarPart(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    if (SQW_GRID) return 0;
    const BarGeom g = barNow(t, screenW, screenH);
    // A few pixels of slack to the left: the bar is at the screen's edge,
    // and a thumb aiming at it lands a little inside.
    if (!g.on || x < g.x - 4 || y < g.top || y >= g.bottom) return 0;
    if (y < g.top + g.arrowH) return 1;
    if (y >= g.bottom - g.arrowH) return 2;
    return 3;
}

void uiSettingsBarDrag(TFT_eSPI& t, int y, int grabOffset, int screenW, int screenH) {
    if (SQW_GRID) return;
    s_pad = 0;
    const BarGeom g = barNow(t, screenW, screenH);
    if (!g.on || g_barMax <= 0) return;
    const int span = g.trackH - g.thumbH;
    int top = y - grabOffset - g.trackY;
    if (top < 0) top = 0;
    if (span > 0 && top > span) top = span;
    g_scroll = span > 0 ? (top * g_barMax + span / 2) / span : 0;
}

int uiSettingsBarGrab(TFT_eSPI& t, int y, int screenW, int screenH) {
    if (SQW_GRID) return 0;
    const BarGeom g = barNow(t, screenW, screenH);
    if (!g.on) return 0;
    // On the thumb: hold it where it was taken. Elsewhere on the track: the
    // thumb's middle comes to the finger.
    if (y >= g.thumbY && y < g.thumbY + g.thumbH) return y - g.thumbY;
    return g.thumbH / 2;
}

void uiSettingsBarHeld(uint8_t part) { s_barHeld = (int8_t)part; }

#if SQW_GRID
#include "ui_settings_grid.inc"
#endif
