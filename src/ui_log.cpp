// SquachWatch-CYD — log screen implementation
#include "ui_log.h"
#include "ui_scroll.h"
#include "clock.h"
#include "serious.h"
#include "theme.h"
#include "privacy.h"
#include "settings.h"
#include "blackbox.h"
#include "detection.h"
#include "log_index.h"
#include "regulars.h"
#include "ignore_list.h"
#include <Arduino.h>
#include <string.h>

static int g_scroll = 0;

// ---- where a row comes from ---------------------------------------------
// The first rows are the engine's ring in RAM -- what the board can see, or
// saw a moment ago. Past those, the list carries straight on into the black
// box's sightings in flash, which is the history the ring used to hold
// before it was cut from two hundred rows to sixty-four.
//
// Flash is read a page at a time and held until the page changes, because
// the list is redrawn every frame and a read per row per frame would put the
// cache off for both cores twenty times a second. PAGE is a screenful of
// rows plus room to scroll before it has to read again.
static const uint8_t PAGE = 12;
static BlackBox::DetRecord s_page[PAGE];
static uint16_t s_pageFrom = 0;
static uint8_t  s_pageGot  = 0;
static bool     s_pageOk   = false;

static void invalidatePage() { s_pageOk = false; }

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
static uint32_t s_indexAt     = 0;

static void ensureIndex(const DetectionEngine& eng) {
    const uint8_t n = eng.logCount() > 64 ? 64 : eng.logCount();
    const Detection* newest = n ? eng.logAt(0) : nullptr;
    const uint32_t newestKey = newest ? LogIndex::key(newest->mac, (uint8_t)newest->type) : 0;
    const uint16_t kept = BlackBox::detectionsKept();
    const bool cleared = kept < s_sigKept;   // a CLR: positions mean nothing now
    const bool changed = n != s_sigCount || newestKey != s_sigNewest;
    if (!s_indexWanted && !cleared && !changed) return;
    if (!s_indexWanted && !cleared && millis() - s_indexAt < 3000) return;

    uint32_t keys[64];   // the ring's LOG_CAP; logCount() never exceeds it
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i);
        keys[i] = d ? LogIndex::key(d->mac, (uint8_t)d->type) : 0;
    }
    LogIndex::rebuild(keys, n);
    s_indexWanted = false;
    s_sigCount = n;
    s_sigNewest = newestKey;
    s_sigKept = kept;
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
    if (!s_pageOk || want < s_pageFrom || want >= (uint16_t)(s_pageFrom + s_pageGot)) {
        uint16_t at[PAGE];
        uint8_t n = 0;
        for (uint16_t r = want; r < LogIndex::count() && n < PAGE; r++) {
            uint16_t p;
            if (!LogIndex::position(r, p)) break;
            at[n++] = p;
        }
        s_pageFrom = want;
        s_pageGot  = (uint8_t)BlackBox::readDetectionsAt(at, n, s_page);
        // Short only if records were worn away mid-list; anything past
        // them would land on the wrong row, so the page ends there.
        s_pageOk   = s_pageGot > 0;
        if (!s_pageOk) return nullptr;
    }
    if (want >= (uint16_t)(s_pageFrom + s_pageGot)) return nullptr;
    const BlackBox::DetRecord& r = s_page[want - s_pageFrom];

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

void uiLogInit(TFT_eSPI& t) {
    g_scroll = 0;
    invalidatePage();
    s_indexWanted = true;
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants of whatever screen was drawn before when t is a sprite.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiLogScroll(int delta) {
    invalidatePage();
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

// Row geometry, shared by uiLogTick() (drawing) and uiLogRowAt() (hit
// testing) so the two can never drift apart -- same reasoning as
// ui_rawscan.cpp's rowLayout(): rowH depends on live font metrics, not
// a compile-time constant.
static void rowLayout(TFT_eSPI& t, int bodyTop, int& detailY, int& rowH) {
    if (Theme::compact()) {
        // One line a row on a 135-row screen: type, name or address,
        // signal, time. The address and the count are a press away, on
        // MORE INFO.
        t.setTextSize(1);
        detailY = 3;
        rowH = t.fontHeight() + 7;
        (void)bodyTop;
        return;
    }
    t.setTextSize(2);
    int nameH = t.fontHeight();
    Theme::bodyFontOn(t);           // the detail line's face (16 rows on the large panels)
    int detailH = t.fontHeight();
    Theme::bodyFontOff(t);
    // Each row is a card now, the same panel Settings draws: two pixels of
    // air above the type label, three below the detail line, and the card's
    // own two-pixel gap under that.
    const int topPad = 3;
    detailY = topPad + nameH;
    rowH = topPad + nameH + detailH + 3 + 2;
    (void)bodyTop;
}

int uiLogRowAt(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    Theme::ButtonBarGeom bar = Theme::computeButtonBar(screenW, screenH);
    const int bodyTop = 16, bodyBottom = bar.y - 4;
    if (y < bodyTop || y >= bodyBottom) return -1;
    int detailY, rowH;
    rowLayout(t, bodyTop, detailY, rowH);
    return g_scroll + (y - bodyTop) / rowH;
}

void uiLogTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    int w = t.width();
    int h = t.height();

    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    const int bodyTop    = 16;
    const int bodyBottom = bar.y - 4;
    const int bodyH      = bodyBottom - bodyTop;


    // Body -- whatever background style CLEAR is showing, drawn at
    // reduced strength behind the list, same treatment Settings' body
    // got (see Theme::dimPaletteForOverlay()'s comment). Rows never had
    // a full-row fillRect of their own to begin with (just a
    // drawFastHLine separator plus per-field two-arg setTextColor()
    // calls, which already erase their own glyph cells against
    // Theme::BG), so this drops in with no further changes needed.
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
if (!Theme::stillBackdrop(t)) switch (Settings::background()) {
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
    // Title bar
    char title[32];
    snprintf(title, sizeof(title), ">> LOG  (%u) <<", (unsigned)uiLogRowCount(eng));
    Theme::drawTitleBar(t, title);

    const uint16_t count = uiLogRowCount(eng);

    if (count == 0) {
#if SQW_SERIOUS
        if (Settings::serious()) { Serious::logEmpty(t, bodyTop, bodyBottom); Theme::drawButtonBar(t, ButtonId::LOG, Theme::ButtonBarMode::LOG); return; }
#endif
        // Make the empty state impossible to mistake for a broken screen.
        float pulse = 0.55f + 0.45f * sinf((float)(now % 2000) / 2000.0f * 6.2831853f);
        uint16_t col = Theme::blend(Theme::GREEN, Theme::CYAN, (uint16_t)(pulse * 200.0f));
        t.setTextSize(w >= 170 ? 3 : 2);
        t.setTextColor(col, Theme::BG);
        const char* msg = "LOG EMPTY";
        int mw = t.textWidth(msg);
        t.setCursor((w - mw) / 2, bodyTop + bodyH / 3);
        t.print(msg);

        t.setTextSize(1);
        t.setTextColor(Theme::CYAN, Theme::BG);
        // The plain truth first, then the narrator gets bored of it.
        static const char* const WHY[][2] = {
            { "no detections yet", "" },
            { "Nothing here.", "He checked twice." },
            { "Zero crimes.", "That we know of." },
            { "He blamed the log.", "The log was fine." },
        };
        static uint32_t since = 0, last = 0;
        if (!last || now - last > 1000) since = now;   // just opened
        last = now;
        const uint8_t say = Settings::boringMode() ? 0 : (now - since) / 6000 % 4;
        for (uint8_t i = 0; i < 2; i++) {
            const char* sub = WHY[say][i];
            t.setCursor((w - t.textWidth(sub)) / 2, bodyTop + bodyH / 3 + 35 + i * 12);
            t.print(sub);
        }

        Theme::drawButtonBar(t, ButtonId::LOG, Theme::ButtonBarMode::LOG);
        return;
    }

    // Row height derived from the actual rendered text heights, not a
    // guessed constant -- the size-2 type label is 16px tall, but the
    // MAC/RSSI/hits line below it used to start at a fixed y+14,
    // running the two lines into each other (confirmed on real
    // hardware: the label's bottom smeared into the MAC line above
    // it).
    // fontHeight() with NO argument -- fontHeight(int) takes a font
    // INDEX (2 means "built-in font #2", not "current font at size
    // 2"), which was silently querying an unrelated font's metrics
    // instead of the GLCD font actually being drawn here.
    t.setTextSize(2);
    int nameH = t.fontHeight();
    Theme::bodyFontOn(t);
    int detailH = t.fontHeight();
    Theme::bodyFontOff(t);
    int detailY, rowH;
    rowLayout(t, bodyTop, detailY, rowH);     // the hit test's numbers, exactly
    const int topPad = detailY - nameH;

    uiClampScroll(g_scroll, count, bodyH, rowH);
    int y = bodyTop;
    int idx = g_scroll;
    int max = (bodyH / rowH);

    for (int i = 0; i < max && idx < count; i++, idx++) {
        const Detection* d = uiLogRow(eng, idx);
        if (!d) break;
        // The card: Settings' row panel, so the two screens are one family.
        // It also puts a solid ground under the text, which the synthwave
        // sun used to shine through.
#if SQW_SERIOUS
        if (Settings::serious()) { Serious::logRow(t, *d, y, rowH, w); y += rowH; continue; }
#endif
        Theme::drawListRowPanel(t, w, y, rowH);
        if (Theme::compact()) {
            const bool kept = d->restored;
            const uint16_t dim = Theme::W95_SHADOW;
            t.setTextSize(1);
            const int ty = y + detailY;
            t.setTextColor(kept ? dim : Theme::colorFor(d->type), Theme::BG);
            t.setCursor(6, ty);
            t.print(detectionTypeName(d->type));
            char ts[12];
            if (d->restored) Clock::formatEpochStamp(d->firstSeen, ts, sizeof(ts));
            else             Clock::formatStamp(d->firstSeen, ts, sizeof(ts));
            const int tsX = w - 10 - t.textWidth(ts);
            t.setTextColor(kept ? dim : Theme::VAPOR_PINK, Theme::BG);
            t.setCursor(tsX, ty);
            t.print(ts);
            char rs[8];
            snprintf(rs, sizeof rs, "%d", d->rssi);
            const int rsX = tsX - 6 - t.textWidth("-100");
            t.setTextColor(kept ? dim : Theme::CYAN, Theme::BG);
            t.setCursor(rsX + t.textWidth("-100") - t.textWidth(rs), ty);
            t.print(rs);
            // The name, or the regulars' name for it, or the address's tail.
            char nm[40], pv[40];
            const char* reg = Regulars::nameFor(d->mac);
            if (reg)             snprintf(nm, sizeof nm, "%s", reg);
            else if (d->name[0]) snprintf(nm, sizeof nm, "%s", Privacy::name(d->name, pv, sizeof pv));
            else { char mac[24]; Privacy::mac(mac, sizeof mac, d->mac); const size_t ml = strlen(mac);
                   snprintf(nm, sizeof nm, "%s", ml > 8 ? mac + ml - 8 : mac); }
            if (IgnoreList::contains(d->mac)) { char tmp[40]; snprintf(tmp, sizeof tmp, "(IGN) %s", nm); snprintf(nm, sizeof nm, "%s", tmp); }
#if defined(SQW_SMALL)
            // After the type, whichever is wider: GOOGLE_TAG ran into the name.
            int typeW = t.textWidth(detectionTypeName(d->type));
            if (typeW < t.textWidth("EVIL TWIN")) typeW = t.textWidth("EVIL TWIN");
            const int nx = 6 + typeW + 6, nmax = rsX - 6 - nx;
#else
            const int nx = 6 + t.textWidth("EVIL TWIN") + 6, nmax = rsX - 6 - nx;
#endif
            while (nm[0] && t.textWidth(nm) > nmax) nm[strlen(nm) - 1] = '\0';
            t.setTextColor(kept ? dim : (reg ? Theme::VAPOR_PINK : Theme::WHITE), Theme::BG);
            t.setCursor(nx, ty);
            t.print(nm);
            y += rowH;
            continue;
        }

        // A row the black box kept from an earlier boot is drawn faded: it
        // is history, and it sat beside live rows looking exactly like one.
        const bool kept = d->restored;
        const uint16_t dim = Theme::W95_SHADOW;

        // Type label (colored), in the system font whatever the row before
        // left behind.
        Theme::bodyFontOff(t);
        t.setTextSize(2);
        t.setTextColor(kept ? dim : Theme::colorFor(d->type), Theme::BG);
        t.setCursor(8, y + topPad);
        t.print(detectionTypeName(d->type));
        const int labelEnd = 8 + t.textWidth(detectionTypeName(d->type));

        // MAC + RSSI line, in the body font (the system font at size 1
        // everywhere but the large panels).
        Theme::bodyFontOn(t);
        t.setTextColor(kept ? dim : Theme::WHITE, Theme::BG);
        char mac[24];
        Privacy::mac(mac, sizeof mac, d->mac);
        t.setCursor(8, y + detailY);
        t.print(mac);

        // RSSI — MAC above runs "XX:XX:XX:XX:XX:XX" (17 chars, 102px
        // in the system font) starting from x=8, so this column can't
        // start before ~114 without drawing on top of it. Measured, so the
        // body font's wider digits move the columns with them: 116 and 168
        // in the system font, as they always were.
        const int rssiX = 8 + t.textWidth("00:00:00:00:00:00") + 6;
        const int hitsX = rssiX + t.textWidth("-100dBm") + 10;
        t.setTextColor(kept ? dim : Theme::CYAN, Theme::BG);
        t.setCursor(rssiX, y + detailY);
        t.printf("%ddBm", d->rssi);
        // Closer or further since a couple of seconds ago, for a row that is
        // actually here: green up for nearer, red down for further, nothing
        // for the few dB of wobble a still device makes. The same arrow, and
        // the same deadband, as the raw scan's NEARBY list.
        if (!kept && d->active) {
            const int delta = (int)d->rssi - (int)d->prevRssi;
            const int ax = rssiX + t.textWidth("-100dBm") + 3, ay = y + detailY + (detailH - 7) / 2;
            if (delta >= 4)       t.fillTriangle(ax, ay + 6, ax + 6, ay + 6, ax + 3, ay, Theme::GREEN);
            else if (delta <= -4) t.fillTriangle(ax, ay, ax + 6, ay, ax + 3, ay + 6, Theme::RED);
        }

        // Hits
        t.setTextColor(kept ? dim : Theme::VAPOR_PURPLE, Theme::BG);
        t.setCursor(hitsX, y + detailY);
        char hitsTxt[8];
        snprintf(hitsTxt, sizeof hitsTxt, "x%u", d->hits);
        t.print(hitsTxt);
        const int hitsEnd = hitsX + t.textWidth(hitsTxt);

        // An ignored device says so on its row (issue #18): a grey tag at the
        // end of the detail line, IGNORED where it fits and IGN where the
        // screen is narrow. Grey, because an ignored device is one that has
        // been told to be quiet.
        if (IgnoreList::contains(d->mac)) {
            const char* tag = "IGNORED";
            if (w - 14 - t.textWidth(tag) - 4 < hitsEnd + 6) tag = "IGN";
            const int tw2 = t.textWidth(tag) + 4;
            const int tx  = w - 14 - tw2;
            if (tx >= hitsEnd + 6) {
                t.fillRoundRect(tx, y + detailY - 1, tw2, detailH + 1, 2, Theme::W95_SHADOW);
                t.setTextColor(Theme::WHITE, Theme::W95_SHADOW);
                t.setCursor(tx + 2, y + detailY);
                t.print(tag);
            }
        }

        // Timestamp (right edge)
        // Wall-clock once somebody has set it, minutes-since-boot until
        // then -- which is what this column always was. A row reading
        // "71581:47" was 71581 minutes of uptime, technically an ordering
        // and nothing more.
        char ts[12];
        // A row the black box kept from an earlier boot carries its
        // wall-clock second instead of a millis() stamp.
        if (d->restored) Clock::formatEpochStamp(d->firstSeen, ts, sizeof(ts));
        else             Clock::formatStamp(d->firstSeen, ts, sizeof(ts));
        int tw = t.textWidth(ts);
        t.setTextColor(kept ? dim : Theme::VAPOR_PINK, Theme::BG);
        t.setCursor(w - tw - 14, y + topPad);
        t.print(ts);

        // The device's own name, in the gap between the type label and the
        // timestamp. Detection has carried this field all along and nothing
        // ever drew it, so a Flipper called "Ozzyx", a Pwnagotchi's name,
        // an iBeacon's deployment and a drone's serial were all being
        // captured and then thrown away at the last step.
        //
        // Truncated to whatever actually fits rather than clipped by the
        // driver: the timestamp is drawn already and text written past it
        // would land on top of it. Two characters of margin at each end
        // keep the columns visibly separate at a glance.
        // A regular's neighbour-name comes first, in pink, then whatever the
        // device calls itself. "Gary" on its own when it calls itself nothing.
        const char* reg = Regulars::nameFor(d->mac);
        if (d->name[0] || reg) {
            const int nameX   = labelEnd + 8;
            const int nameMax = (w - tw - 14) - 6 - nameX;
            if (nameMax > 0) {
                char nm[sizeof(d->name) + 16];
                char pv[40];
                const char* own = Privacy::name(d->name, pv, sizeof pv);
                if (reg && d->name[0]) snprintf(nm, sizeof nm, "%s: %s", reg, own);
                else if (reg)          snprintf(nm, sizeof nm, "%s", reg);
                else                   snprintf(nm, sizeof nm, "%s", own);
                while (nm[0] && t.textWidth(nm) > nameMax) nm[strlen(nm) - 1] = '\0';
                if (nm[0]) {
                    // Centred against the size-2 type label beside it.
                    // Sharing its top edge would leave the small text
                    // hanging off the cap height of the big text.
                    t.setTextColor(kept ? dim : (reg ? Theme::VAPOR_PINK : Theme::WHITE), Theme::BG);
                    t.setCursor(nameX, y + topPad + (nameH - detailH) / 2);
                    t.print(nm);
                }
            }
        }

        y += rowH;
    }
    Theme::bodyFontOff(t);

    // Scroll position indicator -- reserved 10px on the right edge
    // (the timestamp column above already stops short of the true
    // edge to make room for it) so there's finally a visual hint this
    // list can hold more than what's on screen.
    Theme::drawScrollbar(t, w - 4, bodyTop, bodyH, count, max, g_scroll);

    // Bottom soft buttons
    Theme::drawButtonBar(t, ButtonId::LOG, Theme::ButtonBarMode::LOG);
}
