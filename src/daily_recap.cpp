// SquachWatch-CYD -- DAILY RECAP. See include/daily_recap.h.
#include "daily_recap.h"
#include "blackbox.h"
#include "clock.h"
#include "log_index.h"
#include "mesh_ui.h"
#include "plain_words.h"
#include "privacy.h"
#include "settings.h"
#include "theme.h"
#include "trail.h"
#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace DailyRecap {
static Preferences s_p;
static bool     s_open  = false;
static uint8_t  s_hour  = 0;      // off until picked
static uint32_t s_day   = 0;      // the local day the last recap was shown
static const uint8_t HOURS[] = { 0, 18, 19, 20, 21, 22 };

void begin() {
    s_open = s_p.begin("recap", false);
    if (!s_open) return;
    s_hour = s_p.getUChar("hour", 0);
    s_day  = s_p.getUInt("day", 0);
    bool ok = false;
    for (uint8_t h : HOURS) if (h == s_hour) ok = true;
    if (!ok) s_hour = 0;
}
uint8_t hour() { return s_hour; }
void cycleHour() {
    uint8_t i = 0;
    while (i < sizeof HOURS && HOURS[i] != s_hour) i++;
    s_hour = HOURS[(i + 1) % sizeof HOURS];
    if (s_open) s_p.putUChar("hour", s_hour);
}
static void hourWord(char* out, size_t n, uint8_t h) {
    if (Settings::clock24Hour()) snprintf(out, n, "%02u:00", (unsigned)h);
    else snprintf(out, n, "%u %s", (unsigned)(h % 12 ? h % 12 : 12), h < 12 ? "AM" : "PM");
}
const char* label() {
    static char b[8];
    if (!s_hour) return "OFF";
    hourWord(b, sizeof b, s_hour);
    return b;
}
bool due() {
    if (!s_hour || !Clock::isSet()) return false;
    if (Clock::hour() != s_hour) return false;
    const uint32_t day = Clock::localDay();
    if (day == s_day) return false;
    s_day = day;
    if (s_open) s_p.putUInt("day", day);
    return true;
}
}  // namespace DailyRecap

namespace {
const uint8_t KINDS = (uint8_t)DetectionType::COUNT;
// The day, as it was when the page opened.
struct Day {
    uint16_t by[KINDS], hr[24], all, longMin;
    uint8_t  kind[KINDS], kinds, follow, hourNow;
    int8_t   top;                                      // the busiest of the 24, or -1
    char     who[24], date[10];
};
Day      s_d;
uint32_t s_at = 0;                                     // when it opened: the bars grow
uint8_t  s_page = 0;

// Each device once, whichever of the two it is found in first.
struct Seen {
    uint32_t* t; uint16_t cap, n = 0;
#if defined(BOARD_HAS_PSRAM)
    static const uint16_t WANT = 4096;
#else
    static const uint16_t WANT = 1024;
#endif
    Seen() : t((uint32_t*)calloc(WANT, sizeof(uint32_t))), cap(t ? WANT : 0) {}
    ~Seen() { free(t); }
    Seen(const Seen&) = delete;
    bool fresh(uint32_t k) {
        if (!cap || n >= cap - cap / 4) return true;
        uint16_t i = (uint16_t)(k & (cap - 1));
        for (; t[i]; i = (uint16_t)((i + 1) & (cap - 1))) if (t[i] == k) return false;
        t[i] = k; n++;
        return true;
    }
};

void look(const DetectionEngine& eng, uint32_t now) {
    memset(&s_d, 0, sizeof s_d);
    s_d.top = -1;
    s_d.hourNow = Clock::isSet() ? Clock::hour() : 0;
    Clock::shortDate(s_d.date, sizeof s_d.date);
    // The 24 clock hours that end with this one.
    const uint32_t epoch = Clock::isSet() ? Clock::nowEpoch() : 0;
    const uint32_t into = epoch ? Clock::minute() * 60u + epoch % 60 : 0, first = epoch ? epoch - into - 23u * 3600u : 0;
    struct Ctx { Seen seen; uint32_t first, epoch; } c{ {}, first, epoch };
    auto add = [](uint8_t type, int slot) {
        if (type >= KINDS) type = (uint8_t)DetectionType::UNKNOWN;
        s_d.by[type]++; s_d.all++;
        if (slot >= 0 && slot < 24) s_d.hr[slot]++;
    };
    // What this boot has met, then what is kept of it from before.
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        if (!d || d->restored || now - d->lastSeen > 86400000u) continue;
        c.seen.fresh(LogIndex::key(d->mac, (uint8_t)d->type));
        const int32_t back = (int32_t)((now - d->firstSeen) / 1000);
        add((uint8_t)d->type, back < (int32_t)into ? 23 : 22 - (int)((back - (int32_t)into) / 3600));
        if (Trail::following(*d)) s_d.follow++;
        const uint16_t sp = Trail::spanMin(*d);
        if (sp > s_d.longMin) {
            s_d.longMin = sp;
            char pv[40];
            snprintf(s_d.who, sizeof s_d.who, "%s", d->name[0] ? Privacy::name(d->name, pv, sizeof pv) : Plain::shortName(*d));
        }
    }
    if (epoch && c.seen.cap) {
        struct W { Ctx* c; void (*add)(uint8_t, int); } w = { &c, add };
        BlackBox::forEachDetection([](const BlackBox::DetRecord& r, void* p) {
            W& w = *(W*)p;
            if (!r.epoch || r.epoch > w.c->epoch) return true;      // no telling when
            if (r.epoch < w.c->first) return false;                 // newest first: the rest is older
            if (w.c->seen.fresh(LogIndex::key(r.mac, r.type))) w.add(r.type, (int)((r.epoch - w.c->first) / 3600));
            return true;
        }, &w);
    }
    for (uint8_t i = 0; i < 24; i++) if (s_d.hr[i] && (s_d.top < 0 || s_d.hr[i] > s_d.hr[s_d.top])) s_d.top = (int8_t)i;
    // The most of them first, but for the police: always at the front.
    for (uint8_t k = 1; k < KINDS; k++) if (s_d.by[k]) s_d.kind[s_d.kinds++] = k;
    if (s_d.by[0]) s_d.kind[s_d.kinds++] = 0;
    std::sort(s_d.kind, s_d.kind + s_d.kinds, [](uint8_t a, uint8_t b) {
        const bool pa = a == (uint8_t)DetectionType::AXON, pb = b == (uint8_t)DetectionType::AXON;
        return pa != pb ? pa : s_d.by[a] != s_d.by[b] ? s_d.by[a] > s_d.by[b] : a < b;
    });
}
uint8_t hourOf(int slot) { return (uint8_t)((s_d.hourNow + 1 + slot) % 24); }

// What he has to say about it.
void says(char* b, size_t n) {
    if (!s_d.all)              { snprintf(b, n, "Nobody all day. I alphabetized the cables."); return; }
    if (s_d.follow)            { snprintf(b, n, "Something followed us. Go look in the LOG."); return; }
    if (s_d.by[(int)DetectionType::AXON]) { snprintf(b, n, "We had police company today."); return; }
    char h[8] = "";
    if (s_d.top >= 0) DailyRecap::hourWord(h, sizeof h, hourOf(s_d.top));
    switch ((Clock::localDay() + s_d.all) % 4) {
        case 0:  snprintf(b, n, "I counted twice. Same number."); break;
        case 1:  if (*h) { snprintf(b, n, "%s was a lot. I hid.", h); break; }   // fall through
        case 2:  snprintf(b, n, "%u of them. One of me.", (unsigned)s_d.all); break;
        default: snprintf(b, n, "Good haul. My notebook is full."); break;
    }
}

// ---- where everything goes ----------------------------------------------------
struct Plan { int gx, w, tileY, tileH, barsY, barsH, y, cell, cellH, cols, rows, gap, side, foot; bool him; uint8_t pages, buttons; };
Plan plan(int w, int h) {
    Plan p;
    const bool tiny = Theme::compact(), big = Theme::large(), port = h > w;
    p.gap = tiny ? 2 : 4;
    const int top = MeshUi::headH() + (tiny ? 2 : 4);
    p.foot = MeshUi::bar(w, h, 0, 2).y - (tiny ? 2 : 5);
    p.him  = !tiny && !Settings::serious() && w >= (port ? 200 : 300);
    p.side = p.him && !port ? w * 29 / 100 : 0;
    p.gx = p.side + 4; p.w = w - 4 - p.gx;
    int room = p.foot - top;
    const int most = p.him && port ? room - (big ? 118 : 72) : room;    // his place, held upright
    p.tileY = top; p.tileH = tiny ? 26 : big ? 54 : 38;
    p.barsY = top + p.tileH + p.gap;
    p.barsH = tiny ? (port ? 44 : 0) : big ? 74 : 46;
    p.y = p.barsY + (p.barsH ? p.barsH + p.gap : 0);
    room = top + most - p.y;
    p.rows = std::max(1, (room + p.gap) / ((tiny ? 32 : big ? 62 : 38) + p.gap));
    p.cols = std::max(2, (p.w + p.gap) / ((tiny ? 52 : big ? 78 : 50) + p.gap));
    if (p.rows > 1 && s_d.kinds && s_d.kinds <= p.cols * (p.rows - 1)) p.rows = std::max(1, (s_d.kinds + p.cols - 1) / p.cols);
    p.cellH = std::min((room + p.gap) / p.rows - p.gap, tiny ? 40 : big ? 84 : 58);
    p.cell  = (p.w + p.gap) / p.cols - p.gap;
    p.pages = (uint8_t)std::max(1, (s_d.kinds + p.cols * p.rows - 1) / (p.cols * p.rows));
    p.buttons = p.pages > 1 ? 3 : 2;
    return p;
}
MeshUi::Rect cellAt(const Plan& p, int i) {
    return { (int16_t)(p.gx + i % p.cols * (p.cell + p.gap)), (int16_t)(p.y + i / p.cols * (p.cellH + p.gap)), (int16_t)p.cell, (int16_t)p.cellH };
}

// Its name, or a shorter one where that would be cut off.
const char* nameFor(DetectionType k, int w) {
    const char* s = Plain::shortName(k);
    if ((int)strlen(s) * 6 <= w) return s;
    switch (k) {
        case DetectionType::AXON:        return "BODYCAM";
        case DetectionType::SAMSUNG_TAG: return "SMARTTAG";
        case DetectionType::GOOGLE_TAG:  return "GOOGLE";
        case DetectionType::HACKER:      return "HACKER";
        case DetectionType::FLOCK:       return "FLOCK";
        case DetectionType::RAVEN:       return "GUNSHOT";
        case DetectionType::ALPR:        return "PLATES";
        case DetectionType::EVILTWIN:    return "FAKE AP";
        case DetectionType::RING:        return "RING";
        default:                         return s;
    }
}

// How many turned up in each hour, the busiest in yellow.
void bars(TFT_eSPI& t, const Plan& p, uint32_t now) {
    const bool big = Theme::large();
    t.fillRoundRect(p.gx, p.barsY, p.w, p.barsH, 6, MeshUi::face());
    t.setTextFont(1); t.setTextSize(1); t.setTextWrap(false);
    if (big) MeshUi::textOn(t, 20);
    const int fh = t.fontHeight(), each = (p.w - 10) / 24, x0 = p.gx + (p.w - each * 24) / 2;
    const int base = p.barsY + p.barsH - fh - 4, room = base - p.barsY - 5;
    const int most = s_d.top < 0 ? 1 : s_d.hr[s_d.top];
    const uint32_t up = std::min<uint32_t>(now - s_at, 500);
    const uint16_t dim = Theme::blend(MeshUi::face(), Theme::CYAN, 70), low = Theme::blend(MeshUi::face(), Theme::CYAN, 170);
    for (int i = 0; i < 24; i++) {
        const int x = x0 + i * each;
        t.fillRect(x, base, each - 1, 1, dim);
        if (s_d.hr[i]) { const int h = std::max(2, (int)((uint32_t)(s_d.hr[i] * room / most) * up / 500)); t.fillRect(x, base - h, each - 1, h, i == s_d.top ? Theme::VAPOR_YELLOW : low); }
    }
    // The hours along the foot: the busiest by name, and the quarters of the
    // day that leave it room.
    int from = 0, to = 0;
    auto mark = [&](int i, uint16_t col) {
        const uint8_t c = hourOf(i);
        char b[8];
        if (Settings::clock24Hour()) snprintf(b, sizeof b, "%u", (unsigned)c);
        else snprintf(b, sizeof b, "%u%s", (unsigned)(c % 12 ? c % 12 : 12), c < 12 ? "AM" : "PM");
        const int tw = t.textWidth(b), x = std::max(p.gx + 3, std::min(x0 + i * each + each / 2 - tw / 2, p.gx + p.w - 3 - tw));
        if (to && x < to + 3 && x + tw + 3 > from) return;
        if (!to) { from = x; to = x + tw; }
        t.setTextColor(col); t.setCursor(x, base + 3); t.print(b);
    };
    if (s_d.top >= 0) mark(s_d.top, Theme::VAPOR_YELLOW);
    for (int i = 0; i < 24; i++) if (hourOf(i) % 6 == 0 && i != s_d.top) mark(i, Theme::W95_LIGHT);
    t.setTextFont(1); t.setTextSize(1);
}
}  // namespace

void uiRecapInit(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now) {
    look(eng, now);
    s_at = now; s_page = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiRecapTick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width(), h = t.height(), top = MeshUi::headH();
    const Plan p = plan(w, h);
    if (s_page >= p.pages) s_page = 0;
    MeshUi::page(t, now, top);
    // Him first: a cape goes behind the numbers, not over them.
    if (p.him) {
        const bool port = h > w;
        const int used = p.y + p.rows * (p.cellH + p.gap);
        const int sy = port ? used : top + 4, room = p.foot - sy, sw = port ? w * 45 / 100 : p.side;
        char b[64]; says(b, sizeof b);
        MeshUi::textOn(t);
        if (port) {
            MeshUi::stand(t, nullptr, sw / 2, p.foot, now, std::min(room / 80.0f, sw / 54.0f));   // room for a hat
            MeshUi::textOn(t);
            MeshUi::bubble(t, sw - 4, -(sy + std::max(0, (room - 4 * t.fontHeight()) / 3)), w - sw, b, false, Theme::VAPOR_PINK, 4);
        } else {
            const int bh = 5 * t.fontHeight() + 14;
            MeshUi::stand(t, nullptr, sw / 2, p.foot, now, std::min((room - bh) / 66.0f, sw / 54.0f));
            MeshUi::textOn(t);
            MeshUi::bubble(t, 4, -(sy + 1), sw - 4, b, false, Theme::VAPOR_PINK, 5);
        }
    }
    MeshUi::header(t, "DAILY RECAP", s_d.date, Theme::BI_STAR);

    const int16_t tw = (int16_t)((p.w - p.gap) / 2);
    char b[24];
    snprintf(b, sizeof b, "%u", (unsigned)s_d.all);
    MeshUi::tile(t, { (int16_t)p.gx, (int16_t)p.tileY, tw, (int16_t)p.tileH }, b, tw < 84 ? "DEVICES" : "DEVICES TODAY", Theme::VAPOR_YELLOW);
    const MeshUi::Rect r2 = { (int16_t)(p.gx + tw + p.gap), (int16_t)p.tileY, tw, (int16_t)p.tileH };
    if (s_d.follow) { snprintf(b, sizeof b, "%u", (unsigned)s_d.follow); MeshUi::tile(t, r2, b, "FOLLOWED YOU", Theme::RED); }
    else MeshUi::tile(t, r2, "NOTHING", "FOLLOWED YOU", Theme::GREEN);
    if (p.barsH) bars(t, p, now);

    const int per = p.cols * p.rows;
    bool small = false;
    MeshUi::textOn(t, p.cellH >= 58 ? 99 : 12);
    for (int i = 0; i < s_d.kinds; i++) small |= t.textWidth(nameFor((DetectionType)s_d.kind[i], p.cell - 4)) > p.cell - 4;
    t.setTextFont(1);
    for (int i = 0; i < per && s_page * per + i < s_d.kinds; i++) {
        const DetectionType k = (DetectionType)s_d.kind[s_page * per + i];
        const MeshUi::Rect r = cellAt(p, i);
        const uint16_t c = Theme::colorFor(k);
        MeshUi::device(t, r, k, nameFor(k, p.cell - 4), c, true, false, small);
        snprintf(b, sizeof b, "%u", (unsigned)s_d.by[(uint8_t)k]);
        t.setTextFont(1); t.setTextSize(1);
        MeshUi::tag(t, r.x + r.w - 2, r.y + (Theme::large() ? 11 : 8), b, c);
    }
    if (!s_d.kinds) {
        MeshUi::textOn(t);
        MeshUi::words(t, p.gx + p.w / 2, p.y + p.cellH / 2 - t.fontHeight(), p.w - 12, "A QUIET DAY", Theme::W95_LIGHT, 2);
    }

    MeshUi::button(t, MeshUi::bar(t, 0, p.buttons), "< BACK");
    if (p.pages > 1) { snprintf(b, sizeof b, "%u/%u >", (unsigned)(s_page + 1), (unsigned)p.pages); MeshUi::button(t, MeshUi::bar(t, 1, 3), b); }
    MeshUi::button(t, MeshUi::bar(t, p.buttons - 1, p.buttons), "LOG");
    t.setTextFont(1); t.setTextSize(1);
}

RecapHit uiRecapHit(TFT_eSPI& t, int x, int y, DetectionType& kind) {
    const Plan p = plan(t.width(), t.height());
    for (uint8_t i = 0; i < p.buttons; i++)
        if (MeshUi::bar(t, i, p.buttons).has(x, y)) return !i ? RecapHit::BACK : i == p.buttons - 1 ? RecapHit::LOG : RecapHit::MORE;
    const int per = p.cols * p.rows;
    for (int i = 0; i < per && s_page * per + i < s_d.kinds; i++)
        if (cellAt(p, i).has(x, y)) { kind = (DetectionType)s_d.kind[s_page * per + i]; return RecapHit::KIND; }
    return RecapHit::NONE;
}
void uiRecapMore() { s_page++; }
