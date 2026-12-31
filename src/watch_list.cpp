// SquachWatch-CYD — the watch list. See watch_list.h.
#include "watch_list.h"
#include "clock.h"
#include <Preferences.h>
#include <Arduino.h>
#include <string.h>

namespace WatchList {

namespace {

struct __attribute__((packed)) Rec {   // 28 bytes; eight of them is the whole blob
    uint8_t  mac[6];
    uint8_t  type;
    uint8_t  flags;
    char     name[LABEL_MAX + 1];
    uint16_t day;                      // the last local day it was heard on, 0 = never with a clock
    uint16_t bits;                     // and the thirteen before it
};
struct Live {                          // since the board started
    uint32_t heardAt;                  // 0 = not yet
    uint32_t closerAt;
    uint32_t eventAt;
    uint32_t away;                     // seconds, at the last BACK
    int16_t  avg;                      // the signal, smoothed, times 8
    int16_t  bar;                      // CLOSER is measured from here
    int8_t   rssi;
    Event    event;
    bool     leftTold;
    bool     moved;
    bool     first;                    // the last BACK was the first ever
    uint8_t  radio;                    // a typed one, just heard: 1 Bluetooth, 2 WiFi (tick() writes it down)
};

Rec     s_rec[MAX];
Rec     s_gone = {};                   // for UNDO
Live    s_live[MAX];
uint8_t s_n = 0;
bool     s_dirty = false;
uint32_t s_dirtyAt = 0;
uint32_t s_bootAt = 0;
bool     s_began = false;
Preferences s_prefs;
const char* const NS  = "watch";
const char* const KEY = "list";

uint32_t stamp(uint32_t now) { return now ? now : 1; }   // 0 is "never"
void changed() { s_dirty = true; s_dirtyAt = millis(); }

void save() {
    s_dirty = false;
    // putBytes ignores an empty value and keeps the old one: see ignore_list.cpp.
    if (s_n) s_prefs.putBytes(KEY, s_rec, (size_t)s_n * sizeof(Rec));
    else if (s_prefs.isKey(KEY)) s_prefs.remove(KEY);
}
void setName(Rec& r, const char* s) {
    memset(r.name, 0, sizeof r.name);
    if (s) strncpy(r.name, s, LABEL_MAX);
}
// The newest thing wins, except that somebody arriving is never buried.
void raise(uint8_t i, Event e, uint32_t now) {
    s_live[i].eventAt = stamp(now);
    s_live[i].event = e;
}

}  // namespace

void begin() {
    if (s_began) return;
    s_began = true;
    s_bootAt = millis();
    s_prefs.begin(NS, false);
    size_t len = s_prefs.getBytesLength(KEY);
    if (len > sizeof s_rec) len = sizeof s_rec;
    if (len >= sizeof(Rec)) {
        s_prefs.getBytes(KEY, s_rec, len);
        for (Rec& r : s_rec) r.name[LABEL_MAX] = 0;
        s_n = (uint8_t)(len / sizeof(Rec));
    }
}

void tick(uint32_t now) {
    if (!s_began) return;
    const uint16_t today = Clock::trusted() ? (uint16_t)Clock::localDay() : 0;
    for (uint8_t i = 0; i < s_n; i++) {
        Live& l = s_live[i];
        if (!l.heardAt) continue;
        if ((s_rec[i].flags & EITHER) && l.radio) {
            s_rec[i].flags = (uint8_t)((s_rec[i].flags & ~(EITHER | WIFI)) | (l.radio == 2 ? WIFI : 0));
            changed();
        }
        const uint32_t quiet = now - l.heardAt;
        if ((int32_t)quiet < 0) continue;   // heard on the radio task since `now` was read
        if (today && quiet < 5000 && s_rec[i].day != today) {
            s_rec[i].bits = (uint16_t)(daysAt(s_rec[i].bits, s_rec[i].day, today) | 1u);
            s_rec[i].day  = today;
            changed();
        }
        if (quiet >= LEFT_MS && !l.leftTold) {
            l.leftTold = true;
            if (s_rec[i].flags & WHEN_LEFT) raise(i, Event::LEFT, now);
        }
    }
    if (s_dirty && now - s_dirtyAt >= 3000) save();
}

void paused(uint32_t gap, uint32_t now) {
    for (uint8_t i = 0; i < s_n; i++) {
        if (!s_live[i].heardAt) continue;
        const uint32_t at = s_live[i].heardAt + gap;
        s_live[i].heardAt = stamp((int32_t)(at - now) > 0 ? now : at);   // heard meanwhile: never ahead of now
    }
}

uint8_t count() { return s_n; }

int find(const uint8_t* m, bool isBle) {
    for (uint8_t i = 0; i < s_n; i++)
        if (memcmp(s_rec[i].mac, m, 6) == 0 && ((s_rec[i].flags & EITHER) || !(s_rec[i].flags & WIFI) == isBle)) return i;
    return -1;
}

int add(const uint8_t* m, bool isBle, const char* label, DetectionType t, uint32_t now) {
    begin();
    const int at = find(m, isBle);
    if (at >= 0) return at;
    if (s_n >= MAX) return -1;
    Rec& r = s_rec[s_n];
    memset(&r, 0, sizeof r);
    memcpy(r.mac, m, 6);
    r.type  = (uint8_t)t;
    r.flags = (uint8_t)(WHEN_BACK | (isBle ? 0 : WIFI));
    setName(r, label);
    s_live[s_n] = Live{};
    s_live[s_n].heardAt = stamp(now);
    // Counted last: the radio task looks at the first s_n and no further.
    s_n = (uint8_t)(s_n + 1);
    changed();
    return s_n - 1;
}

int addTyped(const uint8_t* m, const char* label) {
    const bool had = find(m, true) >= 0 || find(m, false) >= 0;
    const int i = had ? (find(m, true) >= 0 ? find(m, true) : find(m, false)) : add(m, true, label, DetectionType::UNKNOWN, 0);
    if (i < 0 || had) return i;
    s_rec[i].flags |= EITHER;
    s_live[i].heardAt = 0;             // not here now: we have never heard it
    return i;
}

void removeAt(uint8_t i) {
    if (i >= s_n) return;
    s_gone = s_rec[i];
    const uint8_t last = (uint8_t)(s_n - 1);
    for (uint8_t k = i; k < last; k++) { s_rec[k] = s_rec[k + 1]; s_live[k] = s_live[k + 1]; }
    s_n = last;
    changed();
}
bool remove(const uint8_t* m, bool isBle) {
    const int i = find(m, isBle);
    if (i < 0) return false;
    removeAt((uint8_t)i);
    return true;
}
void clear() {
    begin();
    s_n = 0;
    save();
}

bool putBack() {
    const bool isBle = !(s_gone.flags & WIFI);
    if (!s_gone.name[0] || find(s_gone.mac, isBle) >= 0) return false;
    const int i = add(s_gone.mac, isBle, s_gone.name, (DetectionType)s_gone.type, millis());
    if (i < 0) return false;
    s_rec[i] = s_gone;
    memset(&s_gone, 0, sizeof s_gone);
    changed();
    return true;
}

const uint8_t* mac(uint8_t i)  { return i < s_n ? s_rec[i].mac : nullptr; }
bool ble(uint8_t i)            { return i < s_n && ((s_rec[i].flags & EITHER) ? s_live[i].radio != 2 : !(s_rec[i].flags & WIFI)); }
DetectionType type(uint8_t i) {
    return i < s_n && s_rec[i].type < (uint8_t)DetectionType::COUNT ? (DetectionType)s_rec[i].type : DetectionType::UNKNOWN;
}
const char* name(uint8_t i)    { return i < s_n ? s_rec[i].name : ""; }
bool named(uint8_t i)          { return i < s_n && (s_rec[i].flags & NAMED); }
void rename(uint8_t i, const char* s) {
    if (i >= s_n || !s || !s[0]) return;
    setName(s_rec[i], s);
    s_rec[i].flags |= NAMED;
    changed();
}
uint8_t when(uint8_t i)        { return i < s_n ? (uint8_t)(s_rec[i].flags & WHEN_ALL) : 0; }
void setWhen(uint8_t i, uint8_t bits) {
    if (i >= s_n) return;
    s_rec[i].flags = (uint8_t)((s_rec[i].flags & ~WHEN_ALL) | (bits & WHEN_ALL));
    if (s_live[i].avg) s_live[i].bar = s_live[i].avg;   // CLOSER counts from now
    changed();
}

// `own`: false when it was only spoken to, and the strength is the speaker's.
// Then it is here (BACK, its last-seen time), but no closer and no further.
void heard(const uint8_t* m, bool isBle, int8_t rssi, uint32_t now, bool own) {
    if (!s_n) return;
    const int at = find(m, isBle);
    if (at < 0) return;
    Live& l = s_live[at];
    const uint8_t want = s_rec[at].flags;
    const bool fresh = l.heardAt ? now - l.heardAt >= GONE_MS && (int32_t)(now - l.heardAt) > 0
                                 : (want & EITHER) || now - s_bootAt >= GONE_MS;   // a typed one was never heard before: always news
    if (own || fresh || !l.avg) l.rssi = rssi;
    if (fresh) {
        uint32_t n = 0;
        const Seen s = seen((uint8_t)at, now, n);
        l.away = s == Seen::GONE_SECS ? n : s == Seen::GONE_DAYS ? n * 86400u : 0;
        l.first = !l.heardAt && !s_rec[at].day;
    }
    if (fresh || !l.avg) {
        l.avg = l.bar = (int16_t)(own ? rssi * 8 : 0);   // 0: not known yet, its own first reading sets it
        l.closerAt = stamp(now);               // arriving is its own news
        if (fresh && (want & WHEN_BACK)) raise((uint8_t)at, Event::BACK, now);
    } else if (own) {
        l.avg = (int16_t)(l.avg + (rssi * 8 - l.avg) / 4);
        if (l.avg < l.bar) l.bar = l.avg;
        if (l.avg - l.bar >= CLOSER_DB * 8 && now - l.closerAt >= CLOSER_GAP) {
            l.bar = l.avg;
            l.closerAt = stamp(now);
            if (want & WHEN_CLOSER) raise((uint8_t)at, Event::CLOSER, now);
        }
    }
    l.leftTold = false;
    l.radio = isBle ? 1 : 2;
    l.heardAt = stamp(now);
}

bool follow(const uint8_t* from, const uint8_t* to) {
    const int i = find(from, true);
    if (i < 0 || find(to, true) >= 0) return false;
    memcpy(s_rec[i].mac, to, 6);
    s_live[i].moved = true;
    changed();
    return true;
}
bool first(uint8_t i) { return i < s_n && s_live[i].first; }
uint32_t away(uint8_t i) { return i < s_n ? s_live[i].away : 0; }
bool moved(uint8_t i) { return i < s_n && s_live[i].moved; }

Event take(uint8_t& i, uint32_t now) {
    int best = -1;
    for (uint8_t k = 0; k < s_n; k++) {
        Live& l = s_live[k];
        if (l.event == Event::NONE) continue;
        if ((int32_t)(now - l.eventAt) > (int32_t)EVENT_LIFE) { l.event = Event::NONE; continue; }
        if (best < 0 || (int32_t)(s_live[best].eventAt - l.eventAt) > 0) best = k;
    }
    if (best < 0) return Event::NONE;
    i = (uint8_t)best;
    const Event e = s_live[best].event;
    s_live[best].event = Event::NONE;
    return e;
}

void force(uint8_t i, int8_t rssi, uint32_t now) {
    if (i >= s_n) return;
    s_live[i].rssi = rssi;
    if (!s_live[i].avg) s_live[i].avg = s_live[i].bar = (int16_t)(rssi * 8);
    s_live[i].heardAt = stamp(now);
    raise(i, Event::BACK, now);
}

Seen seen(uint8_t i, uint32_t now, uint32_t& n) {
    n = 0;
    if (i >= s_n) return Seen::UNKNOWN;
    const Live& l = s_live[i];
    if (l.heardAt) {
        const uint32_t q = now - l.heardAt;
        if ((int32_t)q < 0 || q < GONE_MS) return Seen::HERE;
        n = q / 1000;
        return Seen::GONE_SECS;
    }
    if (s_rec[i].day && Clock::trusted() && Clock::localDay() >= s_rec[i].day) {
        n = Clock::localDay() - s_rec[i].day;
        return Seen::GONE_DAYS;
    }
    return Seen::UNKNOWN;
}
int8_t rssi(uint8_t i) { return i < s_n ? s_live[i].rssi : 0; }

uint16_t daysAt(uint16_t bits, uint16_t last, uint16_t today) {
    if (!last || today < last) return today < last ? bits : 0;
    const uint16_t gone = (uint16_t)(today - last);
    return gone > 13 ? 0 : (uint16_t)((bits << gone) & 0x3FFF);
}
uint16_t days(uint8_t i) {
    if (i >= s_n) return 0;
    return Clock::trusted() ? daysAt(s_rec[i].bits, s_rec[i].day, (uint16_t)Clock::localDay()) : s_rec[i].bits;
}

}  // namespace WatchList
