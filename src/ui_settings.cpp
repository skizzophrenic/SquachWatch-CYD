// DSQWatch — settings screen implementation
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_settings.h"
#include "sd_save.h"
#include "ui_ask.h"
#include "plain_words.h"
#include "theme.h"
#include "settings.h"
#include "ignore_list.h"
#include "my_alerts.h"
#include "clock.h"
#include <Arduino.h>


static SettingsPage s_page = SettingsPage::MAIN;

static SettingsRow s_animRow = SettingsRow::NONE;   // the row tapped last: its knob slides, its value blinks
static uint32_t s_animAt   = 0;
static uint32_t s_nowMs    = 0;        // the tick's clock, for the drawing helpers
static uint16_t s_rowFill  = 0;        // the card fill under the row being drawn (text backing)
// `pct` percent of `c` over `base` (Theme::blend moves c toward base by t/256).
static uint16_t mix(uint16_t c, uint16_t base, int pct) { return Theme::blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }


// Whether a watch/hunt target exists, and what the two are called. Set every
// tick from the engine: the row lists have no engine of their own.
static bool s_hasWatch = false, s_hasHunt = false;
static char s_watchLabel[24] = "", s_huntLabel[24] = "";




// The FONTS page: one row per kind of text. A kind this board can show at
// only one size is left off (see rowHere()).
static const SettingsRow FONT_ROWS[] = {
    SettingsRow::FONT_MENUS, SettingsRow::FONT_TEXT, SettingsRow::FONT_BUTTONS,
    SettingsRow::TEXT_SPEED,
};
static bool isFontRow(SettingsRow r) {
    return r == SettingsRow::FONT_MENUS || r == SettingsRow::FONT_TEXT ||
           r == SettingsRow::FONT_BUTTONS;
}
// Which kind the preview shows: the one moved last.
static Settings::FontKind s_previewKind = Settings::FontKind::MENUS;
static Settings::FontKind fontKindFor(SettingsRow r) {
    switch (r) {
        case SettingsRow::FONT_TEXT:    return Settings::FontKind::TEXT;
        case SettingsRow::FONT_BUTTONS: return Settings::FontKind::BUTTONS;
        default:                        return Settings::FontKind::MENUS;
    }
}


// Is this row for this board, as it stands?
static bool rowHere(SettingsRow r) {
    if (r == SettingsRow::TURNED_OFF)  return Settings::offByHand() != 0;
    if (r == SettingsRow::HUNT_TARGET) return s_hasHunt;
#if SQW_SD_SAVE
    if (r == SettingsRow::SD_LOAD && !SdSave::canLoad()) return false;
#endif
    // TEXT has one size off the large panels (it never grows): no
    // slider, rather than one with a single stop.
    if (r == SettingsRow::FONT_TEXT && !Theme::large()) return false;
    return true;
}

// The rows of a page behind Settings.
static uint8_t pageRows(SettingsRow* out) {
    uint8_t k = 0;
    for (const SettingsRow r : FONT_ROWS) if (rowHere(r)) out[k++] = r;
    return k;
}

// ---- what a row does ----
#include "ui_settings_help.inc"

// The preview: a box with a sample of the kind moved last, drawn by the same
// code that draws the real thing, so what it shows is what the screens get.
static const char* const PREVIEW_TEXT = "There is a tracker tagging along. Tap a row to see where it went.";
static const int PREVIEW_CAP = 12;    // the "PREVIEW" caption's rows
static int previewButtonH() { return Theme::dialogBtnH(24); }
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
        default:                           break;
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
    static const char* const KIND[] = { "MENUS", "TEXT", "BUTTONS" };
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
        default:
            break;
    }
    t.setTextFont(1);
    t.setTextSize(1);
}

static void gridReset();
static void gridResume();
static void gridOpened();
static bool gridBegin(TFT_eSPI& t, const DetectionEngine& eng);
static void gridDraw(TFT_eSPI& t, uint32_t now);

void uiSettingsInit(TFT_eSPI& t) {
    // Arriving at Settings is arriving at its main page.
    s_page = SettingsPage::MAIN;
    gridReset();
    // Any pending question dies with the screen. Coming back to Settings and
    // finding a confirm panel still up from last time would be answering
    // something you no longer remember asking.
    uiSettingsSetConfirm(SettingsRow::NONE);
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// Coming BACK to Settings from one of its own tools (a filter, MY
// ALERTS, DIAGNOSTICS...) is not arriving: it puts you on the page and at
// the place you left. Only the pending question is dropped.
void uiSettingsResume(TFT_eSPI& t) {
    gridResume();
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
    { SettingsRow::CALIBRATE, { "CALIBRATE TOUCH", "+ask you to tap a few targets\n+replace the touch setup you have now\n-change anything else", "START", "KEEP MINE", false } },
    { SettingsRow::RESTORE_DEFAULTS, { "RESTORE DEFAULTS",
      "+turn every detection back on\n+reset brightness and fonts\n+reset alerts and status light\n-touch the clock or its zone\n-touch your watch or ignore list\n-touch the LOG",
      "RESTORE", "KEEP MINE", true } },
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

SettingsConfirmTap uiSettingsHitConfirm(int x, int y) {
    if (s_confirmRow == SettingsRow::NONE) return SettingsConfirmTap::NONE;
    const Ask::Tap a = Ask::hit(x, y, false);
    return a == Ask::Tap::YES ? SettingsConfirmTap::CONFIRM : a == Ask::Tap::NO ? SettingsConfirmTap::CANCEL : SettingsConfirmTap::NONE;
}

void uiSettingsOpenPage(SettingsPage p) {
    s_page = p;
    if (p != SettingsPage::MAIN) gridOpened();
    uiSettingsSetConfirm(SettingsRow::NONE);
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

static bool rowIsDefault(SettingsRow r);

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
static void drawChevron(TFT_eSPI& t, int xRight, int cy, uint16_t c) {
    const int a = Theme::large() ? 7 : 5;
    t.fillTriangle(xRight - a - 1, cy - a, xRight - a - 1, cy + a, xRight, cy, c);
    t.fillTriangle(xRight - a - 1 - 2, cy - a + 2, xRight - a - 1 - 2, cy + a - 2, xRight - 3, cy, s_rowFill);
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

// ---- the stepper: BRIGHTNESS, a percent between a - and a + button ----
static bool isStepperRow(SettingsRow r) {
    return r == SettingsRow::BRIGHTNESS;
}
static const char* stepperValue(SettingsRow r, char* buf, size_t n) {
    unsigned pct = 0;
    if (r == SettingsRow::BRIGHTNESS) pct = (unsigned)(Settings::brightness() * 100 / 255);
    snprintf(buf, n, "%u%%", pct);
    return buf;
}
static void stepperButton(TFT_eSPI& t, int x, int y, int w, int h, bool plus, uint16_t c) {
    if (plus) { t.fillRect(x, y, w, h, c); chamferTop(t, x, x + w, y); chamferBottom(t, x, x + w, y + h); }
    else      { t.drawRect(x, y, w, h, c); }
    const uint16_t ink = plus ? Theme::BG : c;
    const int cx = x + w / 2, cy = y + h / 2, a = Theme::large() ? 6 : 4, th = Theme::large() ? 3 : 2;
    t.fillRect(cx - a, cy - th / 2, 2 * a + 1, th, ink);
    if (plus) t.fillRect(cx - th / 2, cy - a, th, 2 * a + 1, ink);
}

// Fills in what a row actually shows. valBuf is scratch space for
// rows that need to format a number — only valid for the duration of
// the caller's own loop iteration, not held onto afterward.
static void rowContent(SettingsRow r, const DetectionEngine& eng, char* valBuf, size_t valBufN,
                       const char*& label, const char*& value, bool& danger) {
    danger = false;
    value  = nullptr;
    switch (r) {
        // The tracking rows. Their whole reason to exist is naming the thing,
        // so the value is the target's own label rather than a state word.
        case SettingsRow::WATCH_TARGET:
            label = "WATCH LIST"; value = s_watchLabel;
            break;
        case SettingsRow::HUNT_TARGET:
            label = "HUNTING"; value = s_huntLabel;
            break;
        case SettingsRow::BRIGHTNESS:
            label = "BRIGHT"; value = stepperValue(r, valBuf, valBufN);
            break;
        case SettingsRow::INVERT:
            label = "INVERT COLORS"; value = Settings::inverted() ? "ON" : "OFF";
            break;
        case SettingsRow::RGB_SWAP:
            label = "COLOR ORDER"; value = Settings::rgbSwapped() ? "SWAPPED" : "NORMAL";
            break;
        case SettingsRow::CONFIDENCE:
            label = "ALERT FILTER"; value = Settings::minConfidenceLabel();
            break;
        case SettingsRow::AUTO_QUIET:
            label = "AUTO SNOOZE"; value = Settings::autoQuietLabel();
            break;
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
        case SettingsRow::IGNORED_DEVICES:
            // "IGNORED DEVICES" is the destination screen's title; the row
            // itself is shortened for the same reason TYPE FILTER above is
            // -- the full name collides with its own value on the 240px
            // portrait rotation at this row's size-2 text.
            label = "IGNORED";
            snprintf(valBuf, valBufN, "%u", (unsigned)(IgnoreList::count() + IgnoreList::snoozeCount()));
            value = valBuf;
            break;
        case SettingsRow::STATUS_LIGHT:
            label = "STATUS LIGHT"; value = Settings::lightOn() ? "ON" : "OFF";
            break;
        case SettingsRow::CALIBRATE:
            label = "CALIBRATE TOUCH";
            break;
        case SettingsRow::CHECK_COLORS:
            label = "CHECK COLORS";
            break;
        case SettingsRow::DIAGNOSTICS:
            label = "DIAGNOSTICS";
            break;
        case SettingsRow::SET_CLOCK:
            label = "SET CLOCK";
            if (Clock::trusted()) { Clock::formatTime(valBuf, valBufN); value = valBuf; } else value = "NOT SET";
            break;
        case SettingsRow::TIME_ZONE:
            // Two arrows like BRIGHT's minus and plus: the left half of the
            // row steps west, the right half east, so going one past your
            // zone is one tap back rather than a lap of the world.
            label = "ZONE <  >"; value = Settings::timeZoneName();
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
        case SettingsRow::FONTS:
            label = "FONTS"; value = ">";
            break;
        case SettingsRow::FONT_MENUS:   label = "MENUS";   value = nullptr; break;
        case SettingsRow::FONT_TEXT:    label = "TEXT";    value = nullptr; break;
        case SettingsRow::FONT_BUTTONS: label = "BUTTONS"; value = nullptr; break;
        case SettingsRow::TEXT_SPEED:   label = "TEXT SPEED"; value = Settings::textSpeedName(); break;
        case SettingsRow::BACK:
            label = "< BACK";
            break;
        default:
            label = "?";
            break;
    }
}

// Where you are, across the top of a sub-page: the parent dim, the page
// bright, between the two corner icons. The main page needs no sign.
static const char* pageName(SettingsPage p) {
    switch (p) {
        case SettingsPage::FONTS:      return "FONTS";
        default:                       return "SETTINGS";
    }
}

// Is this row at the value a fresh board has? Only the rows whose default is
// known here get a dot and a place in the group's RESET; the rest are
// readings, pages, or things with no sensible "default" (a time zone).
static bool rowIsDefault(SettingsRow r) {
    switch (r) {
        case SettingsRow::CONFIDENCE:     return Settings::minConfidence() == Confidence::LOW_CONF;
        case SettingsRow::AUTO_QUIET:     return Settings::autoQuietAfter() == 0;
        case SettingsRow::TEXT_SPEED:     return Settings::textSpeed() == 0;
        case SettingsRow::SD_SAVE:        return Settings::sdSave();
        default:                          return true;
    }
}
void uiSettingsRestoreDefaults() {
    Settings::restoreDefaults();
}


void uiSettingsNoteChanged(SettingsRow r, uint32_t now) { s_animRow = r; s_animAt = now; }

// ---- what a row does, in full ----
static SettingsRow s_peekRow = SettingsRow::NONE;
static int s_peekY = 0;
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
    int y = s_peekY > h / 2 ? 18 : h - Theme::pinnedBackH(w) - (Theme::compact() ? 0 : 4) - ph - 2;
    if (y < 0 || y + ph > h) y = (h - ph) / 2;
    t.fillRect(x, y, pw, ph, Theme::BG);
    t.drawRect(x, y, pw, ph, Theme::CYAN);
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(x + m, y + m); t.print(label);
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::WHITE, Theme::BG);
    Ask::words(t, text, x + m, y + m + th + 6, pw - 2 * m, lh, 16, true);
    t.setTextColor(Theme::blend(Theme::WHITE, Theme::BG, 110), Theme::BG);
    t.setCursor(x + m, y + m + th + 6 + n * lh + 1); t.print("Tap to close");
    Theme::bodyFontOff(t);
}


void uiSettingsTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {

    // buildDisplayList() has no engine of its own and is called by the hit test
    // too, so the answer is cached here once a frame. Same pattern ui_clear.cpp
    // uses for the crowd's tap targets.
    s_hasWatch = eng.watching();
    s_hasHunt  = eng.huntKind()  != DetectionEngine::WatchKind::NONE;
    if (WatchList::count() == 1)  snprintf(s_watchLabel, sizeof s_watchLabel, "%s", WatchList::name(0));
    else if (s_hasWatch)          snprintf(s_watchLabel, sizeof s_watchLabel, "%u OF %u", (unsigned)WatchList::count(), (unsigned)WatchList::MAX);
    else                          snprintf(s_watchLabel, sizeof s_watchLabel, "EMPTY");
    if (s_hasHunt)  { strncpy(s_huntLabel,  eng.huntLabel(), sizeof(s_huntLabel)  - 1); s_huntLabel[sizeof(s_huntLabel)  - 1] = 0; }

    s_nowMs = now;
    const bool wallpaper = gridBegin(t, eng);     // most pages cover it

    if (wallpaper) Theme::pageBackdrop(t);

    Theme::drawTitleBar(t, "SETTINGS");
    gridDraw(t, now);
    if (const ConfirmText* ct = confirmTextFor(s_confirmRow)) Ask::draw(t, ct->q);
}

#include "ui_settings_grid.inc"
