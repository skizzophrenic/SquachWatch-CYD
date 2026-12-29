// DSQWatch — log screen implementation
//
// Everything the board has caught, in one list: what is here now, then what
// left, then each day before that out of the black box. A row is a picture,
// a name and how near it is; the four buttons on top narrow it down, the
// ones at the bottom turn a page. SERIOUS MODE keeps its own rows and gets
// only the page buttons.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "ui_log.h"
#include "cold_ram.h"
#include "list_ui.h"
#include "clock.h"
#include "serious.h"
#include "theme.h"
#include "settings.h"
#include "blackbox.h"
#include "detection.h"
#include "log_index.h"
#include "regulars.h"
#include "ignore_list.h"
#include "plain_words.h"
#include <Arduino.h>
#include <string.h>
#include <time.h>

namespace {
// ---- the list ---------------------------------------------------------------
// The engine's ring, then the black box's kept rows, as uiLogRow() counts them.
ListScroll s_list;
ListTouch  s_touch;
int        s_bodyTop = 16;                 // where the list starts on the screen, as last drawn
}  // namespace

// ---- where a row comes from ---------------------------------------------
// The first rows are the engine's ring in RAM -- what the board can see, or
// saw a moment ago. Past those, the list carries straight on into the black
// box's sightings in flash, which is the history the ring used to hold
// before it was cut from two hundred rows to sixty-four.
//
// Flash is read a page at a time and held until a row outside it is wanted,
// because the list is redrawn every frame and a read per row per frame would
// put the cache off for both cores twenty times a second. PAGE is a screenful
// of rows and a few to spare; two of those are above the one asked for, so a
// finger pulling the list down does not read a page a row.
#if defined(CONFIG_IDF_TARGET_ESP32)
static const uint8_t PAGE = 12, PAGE_BACK = 2;
#else
static const uint8_t PAGE = 25, PAGE_BACK = 3;
#endif
static COLD_RAM BlackBox::DetRecord s_page[PAGE];
COLD_CLEAR(s_page);
static uint16_t s_pageRow[PAGE];           // which kept row each is
static uint8_t  s_pageGot  = 0;

static void invalidatePage() { s_pageGot = 0; }

// ---- one row per device -----------------------------------------------------
// The flash keeps a record every time a device is first seen or comes back,
// today's included, so the same device used to appear as its live row AND a
// grey KEPT copy, and once more per visit on other days. LogIndex keeps the
// newest of each (MAC + type) that the ring does not already show; see
// log_index.h. Rebuilt when the LOG opens and when the ring changes -- a
// device from yesterday seen again today moves to the live rows, and its grey
// copy has to go -- but at most once a second, since a rebuild reads the
// whole flash history and a busy room adds rows several times a second.
// Three seconds, not one: each rebuild is a run of allocations up to 16 KB
// with the radios running, and a grey copy lingering two more seconds costs
// nothing. The index is let go when the LOG closes (uiLogLeave).
static bool     s_indexWanted = true;
static uint8_t  s_sigCount    = 0xFF;
static uint32_t s_sigNewest   = 0;
static uint16_t s_sigKept     = 0;
static bool     s_sigClock    = false;
static uint32_t s_indexAt     = 0;

static void ensureIndex(const DetectionEngine& eng) {
    const uint8_t n = eng.logCount() > 64 ? 64 : eng.logCount();
    const Detection* newest = n ? eng.logAt(0) : nullptr;
    const uint32_t newestKey = newest ? LogIndex::key(newest->mac, (uint8_t)newest->type) : 0;
    const uint16_t kept = BlackBox::detectionsKept();
    const bool cleared = kept < s_sigKept;   // a CLR: positions mean nothing now
    const bool changed = n != s_sigCount || newestKey != s_sigNewest || Clock::trusted() != s_sigClock;
    if (!s_indexWanted && !cleared && !changed) return;
    if (!s_indexWanted && !cleared && millis() - s_indexAt < 3000) return;

    uint32_t keys[64];   // the ring's LOG_CAP; logCount() never exceeds it
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i);
        keys[i] = d ? LogIndex::key(d->mac, (uint8_t)d->type) : 0;
    }
    LogIndex::rebuild(keys, n);      // no memory for it: every kept row shows
    s_indexWanted = false;
    s_sigCount = n;
    s_sigNewest = newestKey;
    s_sigKept = kept;
    s_sigClock = Clock::trusted();
    s_indexAt = millis();
    invalidatePage();
}

uint16_t uiLogRowCount(const DetectionEngine& eng) {
    ensureIndex(eng);
    return (uint16_t)(eng.logCount() + LogIndex::count());
}

const Detection* uiLogRow(const DetectionEngine& eng, int idx) {
    if (idx < 0) return nullptr;
    if (idx < (int)eng.logCount()) return eng.logAt((uint8_t)idx);

    const uint16_t want = (uint16_t)(idx - eng.logCount());
    if (want >= LogIndex::count()) return nullptr;
    uint8_t have = 0;
    while (have < s_pageGot && s_pageRow[have] != want) have++;
    if (have >= s_pageGot) {
        uint16_t r = want > PAGE_BACK ? want - PAGE_BACK : 0;
        uint16_t at[PAGE];
        uint8_t n = 0;
        for (; r < LogIndex::count() && n < PAGE; r++) {
            uint16_t p;
            if (!LogIndex::position(r, p)) break;
            s_pageRow[n] = r;
            at[n++] = p;
        }
        // Short only if records were worn away mid-list; anything past
        // them would land on the wrong row, so the page ends there.
        s_pageGot = (uint8_t)BlackBox::readDetectionsAt(at, n, s_page);
        for (have = 0; have < s_pageGot && s_pageRow[have] != want; ) have++;
        if (have >= s_pageGot) return nullptr;
    }
    const BlackBox::DetRecord& r = s_page[have];

    // Built into one row of its own, because everything downstream -- the
    // drawing, the long press, the confirm panel -- speaks Detection.
    static Detection row;
    memset(&row, 0, sizeof row);
    memcpy(row.mac, r.mac, 6);
    row.rssi      = r.rssi;
    row.channel   = r.channel;
    row.type      = r.type < (uint8_t)DetectionType::COUNT ? (DetectionType)r.type
                                                           : DetectionType::UNKNOWN;
    row.conf      = r.conf <= (uint8_t)Confidence::HIGH_CONF ? (Confidence)r.conf
                                                             : Confidence::LOW_CONF;
    row.restored  = 1;
    row.firstSeen = r.epoch;        // a wall-clock second, not a millis() stamp
    row.hits      = r.hits ? r.hits : 1;
    row.prevRssi  = r.rssi;
    memcpy(row.name, r.name, sizeof row.name);
    row.name[sizeof row.name - 1] = '\0';
    // The vendor is a pointer into the signature tables everywhere else, and
    // the text read back from flash has nowhere to live -- so the row keeps
    // the name it was given and leaves the vendor empty, which vendorText()
    // already handles.
    return &row;
}

void uiLogLeave() {
    // The index's position list (up to 4 KB) is only for this screen; it
    // used to stay allocated from the first LOG visit until a restart.
    if (LogIndex::filtering()) LogIndex::release();
    s_indexWanted = true;
}

void uiLogInit(TFT_eSPI& t, bool back) {
    s_touch.forget();
    if (back) s_list.drop();
    else s_list = ListScroll();
    invalidatePage();
    s_indexWanted = true;
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants of whatever screen was drawn before when t is a sprite.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// The row a place in the list holds, as uiLogRow() counts them.
static int rowOf(const DetectionEngine& eng, int place) {
    if (place < 0 || place >= s_list.rows) return -1;
    return place;
}

void uiLogScroll(int delta) { s_list.step(delta); }

int uiLogRowAt(int x, int y) { (void)x; return s_list.rowAt(y - s_bodyTop); }

namespace {
// ---- the bottom buttons -----------------------------------------------------
bool s_armed = false;                                    // CLR says SURE?
uint8_t s_barN = 2;
void drawBar(TFT_eSPI& t) {
    const char* lab[5]; char pg[14];
    uint8_t n = 0;
    lab[n++] = "BACK";
    n = listPageButtons(s_list, t.width(), lab, n, 2, pg, sizeof pg);
    lab[n++] = s_armed ? "SURE?" : "CLR";
    s_barN = n;
    Theme::drawStrip(t, lab, n);
}
}  // namespace

void    uiLogArmClear(bool on) { s_armed = on; }

LogTap uiLogTouch(const DetectionEngine& eng, int w, int h, int x, int y, bool valid, bool down, bool up, uint32_t now, int& row) {
    const int ly = down ? y : s_touch.y;
    const bool inList = ly >= s_bodyTop && ly < s_bodyTop + s_list.body;
    const ListTouch::Ev e = s_touch.feed(s_list, inList, x, y, valid, down, up, now);
    if (e == ListTouch::NONE) return LogTap::NONE;
    const int b = Theme::hitStrip(s_touch.x, s_touch.y, w, h, s_barN);
    if (b > 0 && b < s_barN - 1) { s_list.page(b == s_barN - 2 ? 1 : -1); return LogTap::NONE; }
    if (e == ListTouch::AGAIN) return LogTap::NONE;       // only the page buttons repeat
    if (b == 0) return LogTap::BACK;
    if (b > 0)  return LogTap::CLEAR;
    if (inList) { row = rowOf(eng, uiLogRowAt(s_touch.x, s_touch.y)); return row >= 0 ? LogTap::OPEN : LogTap::NONE; }
    return LogTap::NONE;
}

void uiLogTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    int w = t.width();
    int h = t.height();

    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    const int bodyTop    = 16;
    const int bodyBottom = bar.y - 4;
    const int bodyH      = bodyBottom - bodyTop;

    // Body. Rows never had
    // a full-row fillRect of their own to begin with (just a
    // drawFastHLine separator plus per-field two-arg setTextColor()
    // calls, which already erase their own glyph cells against
    // Theme::BG), so this drops in with no further changes needed.
    Theme::pageBackdrop(t);
    // Title bar
    const uint16_t count = uiLogRowCount(eng);
    char title[32];
    snprintf(title, sizeof(title), "LOG  (%u)", (unsigned)count);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, title);

    if (count == 0) {
        s_list.rows = 0; s_list.top = 0;
        Serious::logEmpty(t, bodyTop, bodyBottom); drawBar(t); return;
    }

    s_list.tick(now);
    // Its own rows, a list with no headings.
    t.setTextSize(Theme::compact() ? 1 : 2);
    const int nameH = t.fontHeight();
    Theme::bodyFontOn(t);
    const int detailH = t.fontHeight();
    Theme::bodyFontOff(t);
    s_list.rh = nameH + detailH + (Theme::compact() ? 5 : 8);
    s_list.hh = 0; s_list.secs = 0; s_list.rows = count; s_list.body = bodyH; s_bodyTop = bodyTop;
    s_list.clamp();
    {
        ClipTo clip(t, 0, bodyTop, w, bodyH);
        for (uint16_t i = s_list.firstAt(s_list.top); i < count; i++) {
            const int y = bodyTop + (int)(s_list.rowY(i) - s_list.top);
            if (y >= bodyBottom) break;
            const Detection* d = uiLogRow(eng, i);
            if (!d) break;
            Serious::logRow(t, *d, y + clip.y, s_list.rh, w);
        }
    }
    listBar(t, s_list, w - 4, bodyTop, 3, Theme::BG, Theme::CYAN);
    drawBar(t);
    return;
}
