// SquachWatch-CYD — log screen implementation
//
// Everything the board has caught, in one list: what is here now, then what
// left, then each day before that out of the black box. A row is a picture,
// a name and how near it is; the four buttons on top narrow it down, the
// ones at the bottom turn a page. SERIOUS MODE keeps its own rows and gets
// only the page buttons.
#include "ui_log.h"
#include "cold_ram.h"
#include "list_ui.h"
#include "clock.h"
#include "police_card.h"
#include "serious.h"
#include "theme.h"
#include "privacy.h"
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
// ---- what a row is worth ----------------------------------------------------
enum : uint8_t { V_ALL, V_SERIOUS, V_TRACK, V_CAM, V_N };     // the four buttons on top
bool isTag(DetectionType t) {
    return t == DetectionType::AIRTAG || t == DetectionType::SAMSUNG_TAG || t == DetectionType::GOOGLE_TAG || t == DetectionType::TILE;
}
// 2 is pink, 1 amber, 0 blue. A tag is worth a glance until it has followed
// you to a second place.
uint8_t toneOf(DetectionType t, uint8_t stops) {
    static const uint8_t T[21] = { 0,2,2,2,2,2,1,1,2,1,1,1,1,1,2,2,0,2,0,1,1 };
    if (stops >= 2 && isTag(t)) return 2;
    return (uint8_t)t < 21 ? T[(uint8_t)t] : 0;
}
uint16_t toneCol(uint8_t n) { return n == 2 ? Theme::PINK : n ? Theme::AMBER : Theme::CYAN; }
// Which of the last three buttons a row belongs under, a bit each.
uint8_t tagsOf(DetectionType t, uint8_t stops) {
    uint8_t b = 0;
    if (toneOf(t, stops) == 2) b |= 1;
    if (isTag(t)) b |= 2;
    if (t == DetectionType::FLOCK || t == DetectionType::ALPR || t == DetectionType::CAMERA || t == DetectionType::RING ||
        t == DetectionType::META || t == DetectionType::AXON) b |= 4;
    return b;
}
bool under(uint8_t tags, uint8_t view) { return view == V_ALL || (tags & (1 << (view - 1))); }
bool hereNow(const Detection& d) { return d.active && !d.restored; }
uint32_t secAgo(const Detection& d, uint32_t now) { return now > d.lastSeen ? (now - d.lastSeen) / 1000 : 0; }

// ---- the list ---------------------------------------------------------------
// Shown rows run: s_ord[], the engine's ring in the order it reads best, then
// the black box's kept rows under the chosen button. Everything outside this
// file counts rows as uiLogRow() does, ring then kept, and never by place.
ListScroll s_list;
ListTouch  s_touch;
int        s_bodyTop = 16;                 // where the list starts on the screen, as last drawn
uint8_t    s_view = V_ALL;
// The LOG on one kind (0xFF: all kinds): a DAILY RECAP square opens it so. The
// top strip says which kind, and a tap on it goes back to every kind. The kept
// rows of it are tagged as the SERIOUS ones are otherwise (keptTag()).
uint8_t    s_type = 0xFF;
uint8_t keptView() { return s_type == 0xFF ? s_view : (uint8_t)V_SERIOUS; }
bool typeOk(DetectionType t) { return s_type == 0xFF || (uint8_t)t == s_type; }
uint8_t    s_ord[64], s_ordN = 0;          // LOG_CAP rows in the ring at most
uint16_t   s_cnt[V_N];                     // how many under each button
uint32_t   s_ordSig = 0, s_ordAt = 0;
bool       s_relay = true;                 // the layout is out of date
const uint8_t HEADS = ListScroll::SECS;
const uint32_t D_HERE = 0xFFFFFFFF, D_OLD = 0;   // a heading's day, or: here now, or: no telling
uint32_t   s_headDay[HEADS];
// The kept rows' days, as the index was built: the row each starts at.
const uint8_t DAYS = 24;
uint16_t   s_dayRow[DAYS];
uint32_t   s_dayOf[DAYS];
uint8_t    s_dayN = 0;
uint16_t   s_keptCnt[V_N];

// The day a wall-clock second falls on, asked thousands of times in a row for
// rows that mostly share one.
uint32_t dayOfEpoch(uint32_t e) {
    static uint32_t lo = 1, hi = 0, day = 0;
    if (!Clock::trusted() || e < 1600000000u) return D_OLD;
    if (e < lo || e >= hi) {
        const time_t tt = (time_t)e; struct tm m; localtime_r(&tt, &m);
        lo = e - (uint32_t)(m.tm_hour * 3600 + m.tm_min * 60 + m.tm_sec); hi = lo + 86400u; day = Clock::localDayOf(e);
    }
    return day;
}
uint8_t keptTag(uint16_t row, const BlackBox::DetRecord& r, void*) {
    const uint8_t tags = s_type != 0xFF ? r.type == s_type : tagsOf(r.type < (uint8_t)DetectionType::COUNT ? (DetectionType)r.type : DetectionType::UNKNOWN, 0);
    for (uint8_t v = 0; v < V_N; v++) if (under(tags, v)) s_keptCnt[v]++;
    const uint32_t d = dayOfEpoch(r.epoch);
    if ((!s_dayN || s_dayOf[s_dayN - 1] != d) && s_dayN < DAYS) {
        s_dayRow[s_dayN] = row; s_dayOf[s_dayN] = s_dayN == DAYS - 1 ? D_OLD : d; s_dayN++;
    }
    return tags;
}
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

// The next kept row up (-1) or down (+1) that is under the chosen button.
static int keptNext(int row, int dir) {
    const int n = LogIndex::count();
    for (row += dir; row >= 0 && row < n; row += dir) if (keptView() == V_ALL || under(LogIndex::tagOf((uint16_t)row), keptView())) return row;
    return -1;
}
// The k-th of them. Walks from the last one asked for, which is next door.
static int keptAt(int k) {
    static int atK = 0, atRow = 0; static uint8_t view = V_ALL; static uint32_t gen = 0;
    if (keptView() == V_ALL) return k < LogIndex::count() ? k : -1;
    if (view != keptView() || gen != s_ordAt || atRow < 0) { view = keptView(); gen = s_ordAt; atK = 0; atRow = keptNext(-1, 1); }
    while (atRow >= 0 && atK < k) { atRow = keptNext(atRow, 1); atK++; }
    while (atRow >= 0 && atK > k) { atRow = keptNext(atRow, -1); atK--; }
    return atRow;
}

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
    memset(s_keptCnt, 0, sizeof s_keptCnt);
    s_dayN = 0;
    if (!LogIndex::rebuild(keys, n, keptTag)) {
        // No memory for it: every kept row shows, untagged, under one heading.
        memset(s_keptCnt, 0, sizeof s_keptCnt);
        s_keptCnt[V_ALL] = LogIndex::count();
        s_dayN = s_keptCnt[V_ALL] ? 1 : 0; s_dayRow[0] = 0; s_dayOf[0] = D_OLD;
    }
    s_indexWanted = false;
    s_sigCount = n;
    s_sigNewest = newestKey;
    s_sigKept = kept;
    s_sigClock = Clock::trusted();
    s_indexAt = millis();
    s_relay = true;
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
        int r = want;
        for (uint8_t b = 0; b < PAGE_BACK; b++) { const int up = keptNext(r, -1); if (up < 0) break; r = up; }
        uint16_t at[PAGE];
        uint8_t n = 0;
        for (; r >= 0 && n < PAGE; r = keptNext(r, 1)) {
            uint16_t p;
            if (!LogIndex::position((uint16_t)r, p)) break;
            s_pageRow[n] = (uint16_t)r;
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
    else { s_list = ListScroll(); s_view = V_ALL; s_type = 0xFF; }
    s_relay = true;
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
    if (Settings::serious()) return place;
    if (place < s_ordN) return s_ord[place];
    const int k = keptAt(place - s_ordN);
    return k < 0 ? -1 : eng.logCount() + k;
}

void uiLogScroll(int delta) { s_list.step(delta); }
void uiLogSetType(DetectionType t) { s_type = (uint8_t)t; s_view = V_ALL; s_list.top = 0; s_relay = true; s_indexWanted = true; invalidatePage(); }

int uiLogRowAt(int x, int y) { (void)x; return s_list.rowAt(y - s_bodyTop); }

namespace {
// Which rows, in what order, under which headings: when the ring has changed,
// and once a second for the ones that have just gone quiet. What was at the
// top of the screen stays there, unless that was the top of the list.
void layout(const DetectionEngine& eng, uint32_t now) {
    const uint8_t ring = eng.logCount() > 64 ? 64 : eng.logCount();
    uint32_t sig = 2166136261u;
    for (uint8_t i = 0; i < ring; i++) {
        const Detection* d = eng.logAt(i);
        sig = (sig ^ (d ? (uint32_t)(d->mac[5] | d->mac[4] << 8 | d->mac[3] << 16) ^ ((uint32_t)d->type << 24) ^ (d->active ? 0x40000000u : 0) ^ (d->restored ? 0x80000000u : 0) : 0)) * 16777619u;
    }
    if (!s_relay && sig == s_ordSig && now - s_ordAt < 1000) return;
    // Who is on the top line, to put back there.
    uint8_t mac[6]; DetectionType type = DetectionType::UNKNOWN; int32_t off = 0; int kept = -1; bool pin = false;
    if (s_list.top > 0 && s_list.rows) {
        const uint16_t i = s_list.firstAt(s_list.top);
        if (i < s_list.rows) {
            off = s_list.top - s_list.rowY(i);
            if (i >= s_ordN) { kept = i - s_ordN; pin = true; }
            else if (sig == s_ordSig) { const Detection* d = eng.logAt(s_ord[i]); if (d) { memcpy(mac, d->mac, 6); type = d->type; pin = true; } }
        }
    }
    s_relay = false; s_ordSig = sig; s_ordAt = now ? now : 1;

    memcpy(s_cnt, s_keptCnt, sizeof s_cnt);
    s_ordN = 0; s_list.secs = 0;
    uint32_t day = 0;
    auto head = [&](uint16_t at, uint32_t d) {
        if ((s_list.secs && d == day) || s_list.secs >= HEADS) return;
        day = d; s_list.at[s_list.secs] = at; s_headDay[s_list.secs++] = d;
    };
    // Here now: the serious ones first, then as they came.
    for (int tone = 2; tone >= 0; tone--)
        for (uint8_t i = 0; i < ring; i++) {
            const Detection* d = eng.logAt(i);
            if (!d || !hereNow(*d) || toneOf(d->type, d->stops) != tone) continue;
            const uint8_t tags = tagsOf(d->type, d->stops);
            for (uint8_t v = 0; v < V_N; v++) if (under(tags, v)) s_cnt[v]++;
            if (under(tags, s_view) && typeOk(d->type)) { head(s_ordN, D_HERE); s_ord[s_ordN++] = i; }
        }
    // Gone since: the one that left last on top. Then what a restart brought
    // back, which is in order already.
    const uint8_t here = s_ordN;
    for (int old = 0; old < 2; old++)
        for (uint8_t i = 0; i < ring; i++) {
            const Detection* d = eng.logAt(i);
            if (!d || hereNow(*d) || (d->restored != 0) != (old != 0)) continue;
            const uint8_t tags = tagsOf(d->type, d->stops);
            for (uint8_t v = 0; v < V_N; v++) if (under(tags, v)) s_cnt[v]++;
            if (!under(tags, s_view) || !typeOk(d->type)) continue;
            uint8_t j = s_ordN++;
            if (!old) for (; j > here && eng.logAt(s_ord[j - 1])->lastSeen < d->lastSeen; j--) s_ord[j] = s_ord[j - 1];
            s_ord[j] = i;
        }
    const uint32_t epoch = Clock::trusted() ? Clock::nowEpoch() : 0;
    for (uint8_t i = here; i < s_ordN; i++) {
        const Detection* d = eng.logAt(s_ord[i]);
        // With no clock, a row from this boot still sorts above one from before it.
        head(i, d->restored ? dayOfEpoch(d->firstSeen) : epoch ? dayOfEpoch(epoch - secAgo(*d, now)) : 1);
    }
    uint16_t rows = s_ordN;
    const uint16_t kn = LogIndex::count();
    for (uint8_t k = 0; k < s_dayN; k++) {
        const uint16_t to = k + 1 < s_dayN ? s_dayRow[k + 1] : kn;
        uint16_t in = 0;
        if (keptView() == V_ALL) in = to - s_dayRow[k];
        else for (uint16_t r = s_dayRow[k]; r < to; r++) if (under(LogIndex::tagOf(r), keptView())) in++;
        if (in) { head(rows, s_dayOf[k]); rows += in; }
    }
    s_list.rows = rows;
    if (pin) {
        int j = -1;
        if (kept >= 0) j = s_ordN + kept;
        else for (uint8_t i = 0; i < s_ordN && j < 0; i++) { const Detection* d = eng.logAt(s_ord[i]); if (d->type == type && !memcmp(d->mac, mac, 6)) j = i; }
        if (j >= 0 && j < rows) s_list.top = s_list.rowY((uint16_t)j) + off;
    }
}

struct Geo { int rh, hh, ic, top, bot, chips; uint8_t z; };
Geo geo(int w, int h) {
    const int s = w < h ? w : h;
    Geo g;
    const bool small = s < 200, big = s >= 320, huge = s >= 460;
    g.rh = small ? 26 : huge ? 60 : big ? 48 : 35;
    g.hh = small ? 11 : big ? 20 : 14;
    g.ic = small ? 9 : huge ? 22 : big ? 18 : 13;
    g.z  = small ? 1 : huge ? 3 : 2;
    g.chips = small ? 0 : big ? 34 : 25;
    g.top = Theme::LIST_TOP + (g.chips ? g.chips + 4 : 1);
    g.bot = Theme::computeButtonBar(w, h).y - 4;
    return g;
}

void small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c) { t.setTextColor(c); t.setCursor(x, y); t.print(s); }
void cut(TFT_eSPI& t, char* b, int maxW) {               // to fit, with two dots where it stopped
    size_t n = strlen(b); if (t.textWidth(b) <= maxW) return;
    while (n > 2) { b[--n] = 0; b[n - 1] = b[n - 2] = '.'; if (n < 4 || t.textWidth(b) <= maxW) break; }
}
void agoWords(char* b, size_t n, uint32_t s) {
    if (s < 90) snprintf(b, n, "Just left");
    else if (s < 5400) snprintf(b, n, "Left %u min ago", (unsigned)((s + 30) / 60));
    else snprintf(b, n, "Left %u hours ago", (unsigned)((s + 1800) / 3600));
}
void clock12(char* b, size_t n, uint32_t epoch) {
    if (epoch < 1600000000u) { b[0] = 0; return; }
    const time_t e = (time_t)epoch; struct tm m; localtime_r(&e, &m);
    if (Settings::clock24Hour()) snprintf(b, n, "%02d:%02d", m.tm_hour, m.tm_min);
    else snprintf(b, n, "%d:%02d %s", m.tm_hour % 12 ? m.tm_hour % 12 : 12, m.tm_min, m.tm_hour < 12 ? "AM" : "PM");
}

// The last minute: a filled line, the newest reading on the right. Four bars
// until there is enough of it to draw.
void minuteAt(TFT_eSPI& t, int xr, int y, const Detection& d, int ww, int hh, uint16_t on) {
    const int n = d.sparkCount;
    if (n < 3) {
        const int lit = d.rssi >= -55 ? 4 : d.rssi >= -65 ? 3 : d.rssi >= -77 ? 2 : 1, bw = hh > 18 ? 5 : hh > 11 ? 4 : 2, p = bw + (bw > 2 ? 2 : 1);
        const uint16_t off = Theme::blend(Theme::BG, Theme::PURPLE, 130);
        for (int i = 0; i < 4; i++) { const int b = hh * (i + 1) / 4; t.fillRect(xr - (4 - i) * p + (p - bw), y + hh - b, bw, b, i < lit ? on : off); }
        return;
    }
    const uint16_t fill = Theme::blend(Theme::BG, on, 110);
    auto lvl = [&](int k) { const int v = d.spark[(d.sparkHead + Detection::SPARK_N - n + k) % Detection::SPARK_N]; int q = (v + 100) * hh / 62; return q < 1 ? 1 : q > hh ? hh : q; };
    int lx = 0, ly = 0;
    for (int x = 0; x < ww; x++) {
        const int f = x * (n - 1) * 16 / (ww - 1), k = f / 16 >= n - 1 ? n - 2 : f / 16, r = f - k * 16;
        const int q = (lvl(k) * (16 - r) + lvl(k + 1) * r) / 16, X = xr - ww + x, Y = y + hh - q;
        t.drawFastVLine(X, Y, q, fill);
        if (x) t.drawLine(lx, ly, X, Y, on);
        lx = X; ly = Y;
    }
    t.fillCircle(lx - 1, ly, 2, Theme::WHITE);
}
int tag(TFT_eSPI& t, int xr, int y, const char* s, uint16_t bg, uint16_t ink) {
    const int fh = t.fontHeight(), tw = t.textWidth(s) + 6;
    t.fillRect(xr - tw, y - 2, tw, fh + 3, bg); small(t, xr - tw + 3, y, s, ink); return xr - tw - 4;
}

void drawRow(TFT_eSPI& t, const Detection& d, int y, const Geo& g, int w, uint32_t now, bool pressed) {
    const bool live = hereNow(d);
    const uint8_t tone = toneOf(d.type, d.stops);
    const uint16_t tc = toneCol(tone), slab = pressed ? Theme::blend(Theme::BG, Theme::PURPLE, 150) : live ? Theme::blend(Theme::BG, Theme::PURPLE, 62) : Theme::BG;
    const int x0 = 3, ww = w - 13, hh = g.rh - 3;
    t.fillRect(x0, y, ww, hh, slab);
    const uint16_t quiet = Theme::blend(Theme::WHITE, Theme::BG, 96);
    t.fillRect(x0, y, g.z > 1 ? 4 : 2, hh, live ? tc : Theme::blend(tc, Theme::BG, 130));
    // Police gear: its two lights down the edge, trading places while it is here.
    const bool cops = PoliceCard::is(d);
    if (cops) {
        const bool up = live && (now / 500 & 1); const int cw = g.z > 1 ? 5 : 3;
        const uint16_t red = PoliceCard::RED_LAMP, blue = PoliceCard::BLUE_LAMP;
        t.fillRect(x0, y, cw, hh / 2, !live || !up ? red : Theme::blend(red, Theme::BG, 170));
        t.fillRect(x0, y + hh / 2, cw, hh - hh / 2, !live || up ? blue : Theme::blend(blue, Theme::BG, 170));
    }
    // Its picture. A gone one's is dimmed.
    const int icx = x0 + (g.z > 1 ? 8 : 5) + g.ic + g.ic / 6, icy = y + hh / 2 + (d.type == DetectionType::AIRTAG ? g.ic / 5 : 0);
    Theme::Palette keep = Theme::dimPaletteForOverlay(live ? 0 : 110);
    const uint16_t bgk = Theme::BG; Theme::BG = slab;
    Theme::drawDetectionIcon(t, d, icx, icy, g.ic - 3);
    Theme::BG = bgk;
    Theme::restorePalette(keep);
    const int tx = icx + g.ic + g.ic / 2, xr = x0 + ww - 6;
    Theme::bodyFontOn(t); t.setTextWrap(false);
    const int fh = t.fontHeight();
    Theme::bodyFontOff(t); t.setTextSize(g.z);
    const int nh = t.fontHeight(), gap = g.z > 1 ? 3 : 1, y1 = y + (hh - nh - fh - gap) / 2 + 1, y2 = y1 + nh + gap;
    // Right: the last minute of it, or when it was.
    int nameR = xr;
    char b[48];
    if (live) { const int mw = g.z > 1 ? (w >= 400 ? 72 : 44) : 26; minuteAt(t, xr, y1, d, mw, nh - 2, tc); nameR -= mw + 6; }
    else {
        Theme::bodyFontOn(t);
        if (Clock::trusted()) clock12(b, sizeof b, d.restored ? d.firstSeen : Clock::nowEpoch() - secAgo(d, now));
        else if (d.restored) Clock::formatEpochStamp(d.firstSeen, b, sizeof b);
        else Clock::formatStamp(d.firstSeen, b, sizeof b);
        small(t, xr - t.textWidth(b), y1 + 2, b, quiet); nameR -= t.textWidth(b) + 6;
        Theme::bodyFontOff(t);
    }
    // What it is.
    t.setTextSize(g.z);
    const char* what = Plain::name(d);
    if (t.textWidth(what) > nameR - tx) what = Plain::shortName(d);
    if (g.z > 1 && t.textWidth(what) > nameR - tx) t.setTextSize(g.z - 1);
    small(t, tx, y1, what, !live ? quiet : tone == 2 ? tc : Theme::WHITE);
    // Under it: how near or how long gone, then its own name, then a tag if it
    // has earned one.
    Theme::bodyFontOn(t);
    int right = xr;
    const uint8_t days = Regulars::daysFor(d.mac);
    if (cops && g.z > 1) right = tag(t, right, y2, "POLICE", PoliceCard::BLUE_LAMP, Theme::WHITE);
    if (IgnoreList::contains(d.mac)) right = tag(t, right, y2, "IGNORED", Theme::W95_SHADOW, Theme::WHITE);
    else if (d.stops >= 2 && tone == 2) right = tag(t, right, y2, w < 300 && g.z > 1 ? "FOLLOWS" : "FOLLOWING YOU", tc, Theme::BLACK);
    else if (days >= 2) { snprintf(b, sizeof b, "%u DAYS", days); right = tag(t, right, y2, b, live ? Theme::VAPOR_PURPLE : Theme::blend(Theme::VAPOR_PURPLE, Theme::BG, 110), Theme::BLACK); }
    int x = tx;
    const Plain::Range near = Plain::range(d.rssi);
    if (live) snprintf(b, sizeof b, "%s", near == Plain::Range::CLOSE ? "Very close" : near == Plain::Range::NEAR ? "Near" : "Far");
    else if (!d.restored) agoWords(b, sizeof b, secAgo(d, now));
    else snprintf(b, sizeof b, "Was %s", near == Plain::Range::CLOSE ? "very close" : near == Plain::Range::NEAR ? "near" : "far");
    const int delta = (int)d.rssi - (int)d.prevRssi;
    if (live && (delta >= 4 || delta <= -4)) strcat(b, delta > 0 ? ", coming closer" : ", moving off");
    if (t.textWidth(b) > right - x) if (char* c = strchr(b, ',')) *c = 0;
    cut(t, b, right - x);
    small(t, x, y2, b, !live ? Theme::blend(Theme::CYAN, Theme::BG, 100) : delta >= 4 ? Theme::GREEN : Theme::CYAN);
    x += t.textWidth(b) + 8;
    const char* reg = Regulars::nameFor(d.mac); char pv[40];
    snprintf(b, sizeof b, "%s", reg ? reg : d.name[0] ? Privacy::name(d.name, pv, sizeof pv) : "");
    if (x + 24 < right && b[0] && strcasecmp(b, what)) { cut(t, b, right - x); small(t, x, y2, b, live ? (reg ? Theme::VAPOR_PINK : Theme::VAPOR_PURPLE) : Theme::blend(Theme::VAPOR_PURPLE, Theme::BG, 110)); }
    Theme::bodyFontOff(t);
}

void headWords(uint32_t day, char* b, size_t n) {
    if (day == D_HERE) { snprintf(b, n, "HERE NOW"); return; }
    if (!Clock::trusted()) { snprintf(b, n, day ? "GONE" : "BEFORE THE RESTART"); return; }
    if (day == D_OLD) { snprintf(b, n, "OLDER"); return; }
    const uint32_t today = Clock::localDay();
    if (day >= today) { snprintf(b, n, "EARLIER TODAY"); return; }
    if (today == day + 1) { snprintf(b, n, "YESTERDAY"); return; }
    static const char* const WD[7] = { "THURSDAY", "FRIDAY", "SATURDAY", "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY" };
    if (today - day < 7) { snprintf(b, n, "%s", WD[day % 7]); return; }
    static const char MO[] = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
    const time_t e = (time_t)day * 86400 + 43200; struct tm m; gmtime_r(&e, &m);
    snprintf(b, n, "%.3s %d", MO + m.tm_mon * 3, m.tm_mday);
}
void drawHead(TFT_eSPI& t, uint8_t k, int y, const Geo& g, int w, uint32_t now) {
    char b[24]; headWords(s_headDay[k], b, sizeof b);
    Theme::bodyFontOn(t);
    const bool here = s_headDay[k] == D_HERE; const uint16_t c = here ? Theme::GREEN : Theme::VAPOR_PURPLE;
    const int fh = t.fontHeight(), ty = y + (g.hh - 2 - fh) / 2;
    t.fillRect(3, y, w - 13, g.hh - 2, Theme::BG);
    int x = 8;
    if (here) { t.fillCircle(x + 3, ty + fh / 2, now / 500 & 1 ? 3 : 2, c); x += 11; }
    small(t, x, ty, b, c); x += t.textWidth(b) + 6;
    snprintf(b, sizeof b, "%u", (unsigned)((k + 1 < s_list.secs ? s_list.at[k + 1] : s_list.rows) - s_list.at[k])); small(t, x, ty, b, Theme::WHITE); x += t.textWidth(b) + 6;
    t.drawFastHLine(x, y + (g.hh - 2) / 2, w - 16 - x, Theme::blend(c, Theme::BG, 150));
    Theme::bodyFontOff(t);
}

const char* const CHIP[V_N] = { "ALL", "SERIOUS", "TRACKERS", "CAMERAS" };
void drawChips(TFT_eSPI& t, const Geo& g, int w) {
    t.setTextWrap(false); t.setTextFont(1);
    if (s_type != 0xFF) {   // one kind (uiLogSetType)
        const DetectionType ty = (DetectionType)s_type;
        const int y = Theme::LIST_TOP + 1, ch = g.chips, cw = w - 6;
        const uint16_t c = Theme::colorFor(ty);
        t.fillRect(3, y, cw, ch, c);
        char b[40];
        snprintf(b, sizeof b, "%s  %u", detectionTypeName(ty), (unsigned)s_list.rows);
        t.setTextSize(2); const int nh = t.fontHeight();
        small(t, 9, y + (ch - nh) / 2, b, Theme::BLACK);
        t.setTextSize(1);
        const char* all = "ALL KINDS >";
        Theme::bodyFontOn(t); const int lw = t.textWidth(all), fh = t.fontHeight();
        small(t, w - 9 - lw, y + (ch - fh) / 2, all, Theme::BLACK); Theme::bodyFontOff(t);
        return;
    }
    char b[V_N][6]; bool stack = false;                  // a number and its word side by side, or one over the other when any is tight
    const int cw = (w - 6 - 9) / 4, ch = g.chips, y = Theme::LIST_TOP + 1;
    for (int i = 0; i < V_N; i++) {
        snprintf(b[i], sizeof b[i], "%u", s_cnt[i] > 9999 ? 9999 : s_cnt[i]);
        t.setTextSize(2); const int nw = t.textWidth(b[i]);
        Theme::bodyFontOn(t); if (nw + 5 + t.textWidth(CHIP[i]) > cw - 4) stack = true; Theme::bodyFontOff(t);
    }
    for (int i = 0; i < V_N; i++) {
        const int x = 3 + i * (cw + 3); const bool on = s_view == i, none = !s_cnt[i];
        const uint16_t c = i == V_SERIOUS ? Theme::PINK : i == V_TRACK ? Theme::AMBER : i == V_CAM ? Theme::CYAN : Theme::VAPOR_PURPLE;
        const uint16_t ink = on ? Theme::BLACK : none ? Theme::W95_SHADOW : Theme::WHITE;
        t.fillRect(x, y, cw, ch, on ? c : Theme::blend(Theme::BG, Theme::PURPLE, 62));
        if (!on) t.fillRect(x, y + ch - 2, cw, 2, none ? Theme::blend(c, Theme::BG, 170) : c);
        t.setTextSize(stack && ch < 30 ? 1 : 2);
        const int nw = t.textWidth(b[i]), nh = t.fontHeight();
        if (stack) {
            small(t, x + (cw - nw) / 2, y + (ch < 30 ? 3 : 4), b[i], ink);
            t.setTextSize(1); small(t, x + (cw - t.textWidth(CHIP[i])) / 2, y + ch - 12, CHIP[i], ink);
            continue;
        }
        Theme::bodyFontOn(t); const int lw = t.textWidth(CHIP[i]), fh = t.fontHeight(); Theme::bodyFontOff(t);
        const int sx = x + (cw - nw - 5 - lw) / 2; t.setTextSize(2); small(t, sx, y + (ch - nh) / 2, b[i], ink);
        Theme::bodyFontOn(t); small(t, sx + nw + 5, y + (ch - fh) / 2, CHIP[i], ink); Theme::bodyFontOff(t);
    }
    t.setTextSize(1);
}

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

uint8_t uiLogButtons() { return s_barN; }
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
    if (!Settings::serious() && geo(w, h).chips && s_touch.y >= Theme::LIST_TOP && s_touch.y < s_bodyTop && (uiLogRowCount(eng) || s_type != 0xFF)) {
        if (s_type != 0xFF) { s_type = 0xFF; s_indexWanted = true; }   // the kind's strip: back to every kind
        else s_view = (uint8_t)(s_touch.x * V_N / w);
        s_list.top = 0; s_relay = true; invalidatePage();
    }
    return LogTap::NONE;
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
    const uint16_t count = uiLogRowCount(eng);
    char title[32];
    snprintf(title, sizeof(title), "LOG  (%u)", (unsigned)count);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, title);

    if (count == 0) {
        s_list.rows = 0; s_list.top = 0;
#if SQW_SERIOUS
        if (Settings::serious()) { Serious::logEmpty(t, bodyTop, bodyBottom); drawBar(t); return; }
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
        drawBar(t);
        return;
    }

    s_list.tick(now);
#if SQW_SERIOUS
    if (Settings::serious()) {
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
#endif

    const Geo g = geo(w, h);
    s_list.rh = g.rh; s_list.hh = g.hh; s_list.body = g.bot - g.top; s_bodyTop = g.top;
    layout(eng, now);
    s_list.clamp();
    if (g.chips) drawChips(t, g, w);
    const int press = s_touch.down() ? s_list.rowAt(s_touch.y - g.top) : -1;
    int end = g.top;
    {
        ClipTo clip(t, 0, g.top, w, s_list.body);
        const uint16_t first = s_list.firstAt(s_list.top);
        for (uint8_t k = 0; k < s_list.secs; k++) {
            const int y = g.top + (int)(s_list.headY(k) - s_list.top);
            if (y + g.hh > g.top && y < g.bot) drawHead(t, k, y + clip.y, g, w, now);
        }
        for (uint16_t i = first; i < s_list.rows; i++) {
            const int y = g.top + (int)(s_list.rowY(i) - s_list.top);
            if (y >= g.bot) break;
            const Detection* d = uiLogRow(eng, rowOf(eng, i));
            if (!d) break;
            drawRow(t, *d, y + clip.y, g, w, now, press == (int)i);
            end = y + g.rh;
        }
    }
    if (!s_list.rows) {
        t.setTextSize(2); const char* m = s_type != 0xFF ? "NONE YET" : s_view == V_SERIOUS ? "NOTHING SERIOUS" : "NONE OF THOSE";
        small(t, (w - t.textWidth(m)) / 2, (g.top + g.bot) / 2 - 8, m, Theme::GREEN); t.setTextSize(1);
    } else if (end + 20 < g.bot && w >= 200) {
        // Room left under the last row: say what a tap does.
        Theme::bodyFontOn(t);
        const char* tip = "Tap a row to open it";
        small(t, (w - t.textWidth(tip)) / 2, end + 6, tip, Theme::CYAN);
        Theme::bodyFontOff(t);
    }
    // The scrollbar, and while the list is on the move the day it is passing.
    const int ty = listBar(t, s_list, w - 6, g.top, 5, Theme::blend(Theme::BG, Theme::PURPLE, 62), s_list.moving() ? Theme::WHITE : Theme::CYAN);
    if (ty >= 0 && s_list.moving() && s_list.secs) {
        uint8_t k = 0; while (k + 1 < s_list.secs && s_list.headY((uint8_t)(k + 1)) <= s_list.top + s_list.body / 3) k++;
        char b[24]; headWords(s_headDay[k], b, sizeof b);
        Theme::bodyFontOn(t);
        const int bw = t.textWidth(b) + 12, bh = t.fontHeight() + 8; int by = ty - bh / 2;
        if (by < g.top) by = g.top;
        if (by + bh > g.bot) by = g.bot - bh;
        t.fillRect(w - 12 - bw, by, bw, bh, Theme::WHITE); small(t, w - 6 - bw, by + 4, b, Theme::BLACK);
        Theme::bodyFontOff(t);
    }
    drawBar(t);
}
