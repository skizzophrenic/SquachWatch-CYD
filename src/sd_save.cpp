// Settings and unlocks, kept on the SD card: see sd_save.h.
#include "sd_save.h"

#if SQW_SD_SAVE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <new>
#include "clock.h"
#include "save_file.h"
#include "settings.h"
#include "squachy.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#include <dirent.h>
#include <esp_partition.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "frame_push.h"
#include "nvs_walk.h"
#include "sd_log.h"
// Weak: a build without theater.cpp still links, and then nothing is parked.
namespace Theater { bool reelPark() __attribute__((weak)); void reelUnpark() __attribute__((weak)); }
#endif

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
#ifndef SQW_ENV
#define SQW_ENV "unknown"
#endif

namespace SdSave {

using namespace SaveFile;

// ---- the question ----------------------------------------------------------
namespace {
struct Found { char path[44]; Head h; bool mine; };
const uint8_t FOUND_MAX = 5;
Found*  s_found = nullptr;      // only while somebody is being asked
uint8_t s_foundN = 0, s_foundAt = 0;
char    s_body[210];
Ask::Q  s_q;
}

const Ask::Q& question(bool settingsPage) {
    s_body[0] = 0;
    if (s_found && s_foundAt < s_foundN) {
        const Found& f = s_found[s_foundAt];
        char outfits[24] = "";
        if (f.h.outfits > 1) snprintf(outfits, sizeof outfits, "%u outfits, ", (unsigned)f.h.outfits);
        char from[32];
        snprintf(from, sizeof from, "Saved %s%son %s board.", f.h.day, f.h.day[0] ? " " : "", f.mine ? "this" : "another");
        if (settingsPage)
            snprintf(s_body, sizeof s_body, "%s\n+replace the settings you have now\n+replace your alerts and ignore list\n-take away outfits you have now\n-touch WiFi, squad or PIN", from);
        else
            snprintf(s_body, sizeof s_body, "%s\n\nIn it: your settings, %salerts and ignore list.\nNot in it: WiFi, squad and PIN.", from, outfits);
    }
    // After boot the lit button, the one a thumb lands on, is the one that
    // brings everything back. In Settings it is the one that changes nothing.
    s_q.title = settingsPage ? "LOAD A SAVE" : "FOUND YOUR SAVE";
    s_q.body  = s_body;
    s_q.yes   = settingsPage ? "LOAD IT" : "START FRESH";
    s_q.no    = !settingsPage ? "BRING IT BACK" : s_foundAt + 1 < s_foundN ? "OLDER ONE" : "KEEP MINE";
    s_q.red   = false;
    return s_q;
}
bool next() { if (s_foundAt + 1 >= s_foundN) return false; s_foundAt++; return true; }
void done() { free(s_found); s_found = nullptr; s_foundN = s_foundAt = 0; }

#if defined(ARDUINO_ARCH_ESP32)

// ---- the card --------------------------------------------------------------
namespace {
SdLog*   s_sd = nullptr;
bool     s_blank = false;         // the store was empty when the board came up
bool     s_hold = false;          // a save nobody has answered about: not to be written over
uint32_t s_fileMark = 0;          // what the newest file holds
uint32_t s_lastOk = 0;            // millis() of the last time the card was known to match
bool     s_have = false, s_failed = false;
bool     s_compared = false;      // compare() has had its answer

const char* const DIR_ = "/sd";
const char* const PRE  = "squachwatch-save-";

uint32_t boardHash() {
    static uint32_t h = 0;
    if (!h) h = hashChip(ESP.getEfuseMac());
    return h;
}
void path(char out[44], const char* ext) { snprintf(out, 44, "%s/%s%06lX.%s", DIR_, PRE, (unsigned long)(boardHash() & 0xFFFFFF), ext); }

// The card may share the panel's bus, and on a board with one file slot a
// film may be holding it.
struct Card {
    bool parked;
    Card() : parked(Theater::reelPark ? Theater::reelPark() : false) { FramePush::busLock(); }
    ~Card() { FramePush::busUnlock(); if (parked) Theater::reelUnpark(); }
};

bool readAll(int fd, void* p, size_t n) {
    uint8_t* b = (uint8_t*)p;
    while (n) { const int k = ::read(fd, b, n); if (k <= 0) return false; b += k; n -= (size_t)k; }
    return true;
}

// The header alone; with `whole`, everything after it is read through too.
bool peek(const char* p, Head& h, bool whole) {
    const int fd = ::open(p, O_RDONLY);
    if (fd < 0) return false;
    bool ok = readAll(fd, &h, sizeof h) && good(h);
    if (ok && whole) {
        uint8_t b[256];
        uint32_t c = 0, left = h.bytes;
        while (ok && left) {
            const size_t k = left < sizeof b ? left : sizeof b;
            ok = readAll(fd, b, k);
            c = crc32(c, b, k);
            left -= k;
        }
        ok = ok && c == h.crc;
    }
    ::close(fd);
    return ok;
}

// ---- the store -------------------------------------------------------------
// Every entry worth saving, handed to fn. False from fn stops it.
template <typename F> bool walk(F fn) {
    uint8_t* big = nullptr;
    size_t   cap = 0;
    nvs_handle_t h = 0;
    char open[NAME_MAX_ + 1] = "";
    bool ok = true;
    nvs_iterator_t it = sqwNvsEntryFind(NVS_DEFAULT_PART_NAME, NULL, NVS_TYPE_ANY);
    while (it) {
        nvs_entry_info_t in;
        nvs_entry_info(it, &in);
        if (rule(in.namespace_name, in.key) != Keep::NO) {
            if (strcmp(open, in.namespace_name) != 0) {
                if (open[0]) nvs_close(h);
                open[0] = 0;
                if (nvs_open(in.namespace_name, NVS_READONLY, &h) == ESP_OK) { strncpy(open, in.namespace_name, NAME_MAX_); open[NAME_MAX_] = 0; }
            }
            if (open[0]) {
                union { uint8_t b[8]; uint16_t h; uint32_t w; uint64_t d; } num;
                size_t n = 0;
                const uint8_t* data = num.b;
                esp_err_t e = ESP_FAIL;
                switch (in.type) {
                    case NVS_TYPE_U8:  n = 1; e = nvs_get_u8 (h, in.key, &num.b[0]); break;
                    case NVS_TYPE_I8:  n = 1; e = nvs_get_i8 (h, in.key, (int8_t*)&num.b[0]); break;
                    case NVS_TYPE_U16: n = 2; e = nvs_get_u16(h, in.key, &num.h); break;
                    case NVS_TYPE_I16: n = 2; e = nvs_get_i16(h, in.key, (int16_t*)&num.h); break;
                    case NVS_TYPE_U32: n = 4; e = nvs_get_u32(h, in.key, &num.w); break;
                    case NVS_TYPE_I32: n = 4; e = nvs_get_i32(h, in.key, (int32_t*)&num.w); break;
                    case NVS_TYPE_U64: n = 8; e = nvs_get_u64(h, in.key, &num.d); break;
                    case NVS_TYPE_I64: n = 8; e = nvs_get_i64(h, in.key, (int64_t*)&num.d); break;
                    case NVS_TYPE_STR: case NVS_TYPE_BLOB: {
                        const bool str = in.type == NVS_TYPE_STR;
                        e = str ? nvs_get_str(h, in.key, nullptr, &n) : nvs_get_blob(h, in.key, nullptr, &n);
                        if (e != ESP_OK || n > DATA_MAX) { e = ESP_FAIL; break; }
                        if (n > cap) { free(big); cap = n < 256 ? 256 : n; big = (uint8_t*)malloc(cap); if (!big) { cap = 0; ok = false; break; } }
                        e = str ? nvs_get_str(h, in.key, (char*)big, &n) : nvs_get_blob(h, in.key, big, &n);
                        data = big;
                        break;
                    }
                    default: break;
                }
                if (ok && e == ESP_OK) {
                    const Entry en = { (uint8_t)in.type, in.namespace_name, in.key, data, (uint16_t)n };
                    ok = fn(en);
                }
            }
        }
        if (!ok) { nvs_release_iterator(it); break; }
        it = sqwNvsEntryNext(it);
    }
    if (open[0]) nvs_close(h);
    free(big);
    return ok;
}

// Has anything at all been written to the store? Each of its pages starts
// with a header and a map of which entries are in use, and no write leaves
// both as they were: 320 bytes to read, against going through every value.
uint32_t storeHash() {
    static const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, NVS_DEFAULT_PART_NAME);
    uint32_t c = 0;
    uint8_t b[64];
    for (uint32_t off = 0; p && off < p->size; off += 4096)
        if (esp_partition_read(p, off, b, sizeof b) == ESP_OK) c = crc32(c, b, sizeof b);
    return c;
}

// Small writes gathered into sectors.
struct Out {
    int fd; uint32_t crc, n; uint16_t at; bool ok; uint8_t b[512];
    explicit Out(int f) : fd(f), crc(0), n(0), at(0), ok(f >= 0) {}
    void flush() { if (at && ok) ok = ::write(fd, b, at) == (int)at; at = 0; }
    void put(const void* p, size_t k) {
        const uint8_t* s = (const uint8_t*)p;
        crc = crc32(crc, s, k); n += k;
        while (k) {
            size_t m = sizeof b - at; if (m > k) m = k;
            memcpy(b + at, s, m); at += m; s += m; k -= m;
            if (at == sizeof b) flush();
        }
    }
};

enum class Did : uint8_t { SAME, WROTE, FAILED };
Did save() {
    const uint32_t t0 = millis();
    Head h;
    memset(&h, 0, sizeof h);
    uint32_t mk = 0; uint16_t n = 0;
    if (!walk([&](const Entry& e) { const uint32_t m = mark(e); if (m) { mk += m; n++; } return true; }) || !n) return Did::FAILED;
    if (s_have && mk == s_fileMark) {
        Serial.printf("[save] card already matches: %u entries, %lu ms\n", (unsigned)n, (unsigned long)(millis() - t0));
        return Did::SAME;
    }
    const uint32_t t1 = millis();
    h.board = boardHash();
    strncpy(h.env, SQW_ENV, sizeof h.env - 1);
    strncpy(h.version, FIRMWARE_VERSION, sizeof h.version - 1);
    if (Clock::trusted()) {
        h.epoch = Clock::nowEpoch();
        Clock::shortDate(h.day, sizeof h.day);
    }
    h.boots   = Squachy::bootCount();
    h.outfits = Squachy::unlockedOutfitCount();

    char tmp[44], sav[44], old[44];
    path(tmp, "tmp"); path(sav, "sav"); path(old, "old");
    bool ok;
    {
        Card c;
        Out* o = new (std::nothrow) Out(-1);
        if (!o) return Did::FAILED;
        o->fd = ::open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        o->ok = o->fd >= 0;
        // A header that is not one yet: cut the power now and nobody takes
        // this file for a save.
        ok = o->ok && ::write(o->fd, &h, sizeof h) == (int)sizeof h;
        if (ok) {
            ok = walk([&](const Entry& e) {
                uint8_t pre[PRE_MAX];
                const uint16_t k = pack(e, pre);
                if (!k) return true;
                o->put(pre, k); o->put(e.data, e.len);
                h.mark += mark(e); h.entries++;
                return o->ok;
            });
            o->flush();
            ok = ok && o->ok;
            h.bytes = o->n; h.crc = o->crc;
            seal(h);
            ok = ok && ::lseek(o->fd, 0, SEEK_SET) == 0 && ::write(o->fd, &h, sizeof h) == (int)sizeof h;
        }
        if (o->fd >= 0) ok = ::close(o->fd) == 0 && ok;
        delete o;
        // Read back before the good one is moved out of the way.
        Head back;
        ok = ok && peek(tmp, back, true) && back.mark == h.mark;
        if (ok) {
            ::unlink(old);
            ::rename(sav, old);          // fails on the very first save, and that is fine
            ok = ::rename(tmp, sav) == 0;
        } else {
            ::unlink(tmp);
        }
    }
    Serial.printf("[save] %s: %u entries, %lu bytes; %lu ms to read, %lu ms to write\n", ok ? "written to the card" : "FAILED",
                  (unsigned)h.entries, (unsigned long)(h.bytes + sizeof h), (unsigned long)(t1 - t0), (unsigned long)(millis() - t1));
    if (!ok) return Did::FAILED;
    s_have = true; s_fileMark = h.mark;
    return Did::WROTE;
}

// A file back into the store. hardwareOnly: just the touch setup and the
// panel's wiring, which is all early() wants.
bool put(const char* p, bool hardwareOnly) {
    Head h;
    Card c;
    if (!peek(p, h, true)) { Serial.println("[save] that file does not add up; nothing was changed"); return false; }
    const bool mine = h.board == boardHash();
    const int fd = ::open(p, O_RDONLY);
    if (fd < 0) return false;
    ::lseek(fd, sizeof h, SEEK_SET);
    uint8_t* big = (uint8_t*)malloc(DATA_MAX);
    nvs_handle_t s = 0;
    char open[NAME_MAX_ + 1] = "";
    uint16_t wrote = 0, failed = 0, left = 0;
    bool ok = big != nullptr;
    for (uint16_t i = 0; ok && i < h.entries; i++) {
        uint8_t l5[LEAD], nm[2 * NAME_MAX_];
        Lead l;
        char ns[NAME_MAX_ + 1], key[NAME_MAX_ + 1];
        if (!readAll(fd, l5, LEAD) || !lead(l5, l) || !readAll(fd, nm, l.nsLen + l.keyLen) || !readAll(fd, big, l.len)) { ok = false; break; }
        names(l, nm, ns, key);
        const Keep k = rule(ns, key);     // asked again: the file came off a card
        if (k == Keep::NO || (k == Keep::SAME_BOARD && !mine) || (hardwareOnly && k != Keep::SAME_BOARD)) { left++; continue; }
        if (strcmp(open, ns) != 0) {
            if (open[0]) { nvs_commit(s); nvs_close(s); }
            open[0] = 0;
            if (nvs_open(ns, NVS_READWRITE, &s) == ESP_OK) strcpy(open, ns);
        }
        esp_err_t e = ESP_FAIL;
        union { uint8_t b[8]; uint16_t h; uint32_t w; uint64_t d; } num;
        num.d = 0;
        memcpy(num.b, big, l.len < 8 ? l.len : 8);
        // The counts outfits are won by only ever go up: an old save loaded
        // over a newer board takes nothing away. (And the board remembers
        // every start it has had, which is what wantAsk() goes by.)
        if (open[0] && l.type == NVS_TYPE_U32 && (!strcmp(ns, "squachwatch") || !strcmp(key, "boots") || !strcmp(key, "pets"))) {
            uint32_t cur = 0;
            if (nvs_get_u32(s, key, &cur) == ESP_OK && cur > num.w) { left++; continue; }
        }
        if (open[0]) switch (l.type) {
            case NVS_TYPE_U8:  if (l.len == 1) e = nvs_set_u8 (s, key, num.b[0]); break;
            case NVS_TYPE_I8:  if (l.len == 1) e = nvs_set_i8 (s, key, (int8_t)num.b[0]); break;
            case NVS_TYPE_U16: if (l.len == 2) e = nvs_set_u16(s, key, num.h); break;
            case NVS_TYPE_I16: if (l.len == 2) e = nvs_set_i16(s, key, (int16_t)num.h); break;
            case NVS_TYPE_U32: if (l.len == 4) e = nvs_set_u32(s, key, num.w); break;
            case NVS_TYPE_I32: if (l.len == 4) e = nvs_set_i32(s, key, (int32_t)num.w); break;
            case NVS_TYPE_U64: if (l.len == 8) e = nvs_set_u64(s, key, num.d); break;
            case NVS_TYPE_I64: if (l.len == 8) e = nvs_set_i64(s, key, (int64_t)num.d); break;
            case NVS_TYPE_STR:
                // As it was saved: with its own end, and only one.
                if (l.len && !big[l.len - 1] && strlen((const char*)big) == (size_t)l.len - 1) e = nvs_set_str(s, key, (const char*)big);
                break;
            case NVS_TYPE_BLOB: e = nvs_set_blob(s, key, big, l.len); break;
            default: break;
        }
        // Saved as one type and kept as another by this version: the new one.
        if (e == ESP_ERR_NVS_TYPE_MISMATCH) e = ESP_OK;
        if (e == ESP_OK) wrote++; else failed++;
    }
    if (open[0]) { nvs_commit(s); nvs_close(s); }
    free(big);
    ::close(fd);
    Serial.printf("[save] put back %u entries (%u not for this board, %u refused)%s\n", (unsigned)wrote, (unsigned)left, (unsigned)failed, ok ? "" : ", and stopped early");
    return ok && wrote;
}

// What there is on the card: this board's own first, then the newest.
bool better(const Found& a, const Found& b) {
    if (a.mine != b.mine) return a.mine;
    if (a.h.epoch != b.h.epoch) return a.h.epoch > b.h.epoch;
    return a.h.boots > b.h.boots;
}
void find(uint32_t notMark) {
    done();
    s_found = (Found*)malloc(sizeof(Found) * FOUND_MAX);
    if (!s_found) return;
    Card c;
    DIR* d = opendir(DIR_);
    if (!d) return;
    while (struct dirent* e = readdir(d)) {
        if (strncasecmp(e->d_name, PRE, strlen(PRE)) != 0 || strlen(e->d_name) > 34) continue;
        Found f;
        snprintf(f.path, sizeof f.path, "%s/%s", DIR_, e->d_name);
        if (!peek(f.path, f.h, false) || (notMark && f.h.mark == notMark)) continue;
        f.mine = f.h.board == boardHash();
        uint8_t at = 0;
        while (at < s_foundN && !better(f, s_found[at])) at++;
        if (at >= FOUND_MAX) continue;
        if (s_foundN < FOUND_MAX) s_foundN++;
        for (uint8_t i = s_foundN - 1; i > at; i--) s_found[i] = s_found[i - 1];
        s_found[at] = f;
    }
    closedir(d);
}
bool cardUp() { return s_sd && s_sd->ready(); }
}  // namespace

void early(SdLog& sd) {
    s_sd = &sd;
    nvs_handle_t h;
    uint32_t boots = 0;
    if (nvs_open("squachy", NVS_READONLY, &h) == ESP_OK) { nvs_get_u32(h, "boots", &boots); nvs_close(h); }
    if (boots) return;
    s_blank = true;
    if (!sd.begin(true)) return;
    char p[44];
    Head hd;
    path(p, "sav");
    bool there; { Card c; there = peek(p, hd, false); }
    if (there) put(p, true);
    sd.end();
}

// This board's own save, against what the board remembers. Once a start, and
// before anything is written: from wantAsk(), or from tick() on a start that
// never got to the question (a locked board, one that came up in a repair).
static void compare() {
    static uint8_t tries = 0;
    if (s_compared || !cardUp()) return;
    char p[44];
    Head h;
    path(p, "sav");
    bool mine, there;
    { Card c; mine = peek(p, h, false); struct stat st; there = mine || ::stat(p, &st) == 0; }
    // There, but it would not open: on some boards the card allows only a few
    // open files. Not the same as having no save. Asked again on the next tick.
    if (there && !mine && ++tries < 8) return;
    s_compared = true;
    // It has seen more starts than the board remembers: the store was
    // emptied, and nobody has said yet what to do about it.
    s_hold = mine && h.boots > Squachy::bootCount();
    s_have = mine && !s_hold;
    if (s_have) s_fileMark = h.mark;
    Serial.printf("[save] this board's own: %s, %lu starts to the board's %lu%s\n", mine ? "found" : there ? "unreadable" : "none",
                  (unsigned long)(mine ? h.boots : 0), (unsigned long)Squachy::bootCount(), s_hold ? " -- kept until somebody says" : "");
}

bool wantAsk() {
    if (!cardUp()) return false;
    compare();
    if (!s_hold && !s_blank) return false;
    find(0);
    if (!s_foundN) { done(); return false; }
    return true;
}

void decline() {
    done();
    s_blank = false;
    if (s_hold) {
        char a[44], b[44];
        path(a, "sav"); path(b, "keep");
        Card c;
        ::unlink(b);
        ::rename(a, b);
    }
    s_hold = false;
}

static bool s_soon = false;
void soon() { s_soon = true; }

void tick(uint32_t now, bool calm) {
    static uint32_t lookAt = 0, since = 0, from = 0, tried = 0, seen = 0;
    static bool     dirty = true;
    if (now - lookAt < 2000) return;
    lookAt = now;
    if (!Settings::sdSave() || s_found || !cardUp()) return;
    const uint32_t h = storeHash();
    if (h != seen) {
        seen = h; since = now;
        if (!dirty || !from) from = now;
        dirty = true;
    }
    if (!dirty || !calm) return;
    compare();
    if (s_hold || !s_compared) return;
    // Eight quiet seconds, or half a minute of waiting for them: in a busy
    // place the counts are written every few seconds and it never goes quiet.
    if (now - since < 8000 && now - from < 30000) return;
    // Then not again for three minutes, unless somebody has just been in
    // Settings; ten after a card that would not take it.
    if (tried && now - tried < (s_failed ? 600000u : s_soon ? 8000u : 180000u)) return;
    tried = now ? now : 1;
    s_soon = false;
    const Did d = save();
    s_failed = d == Did::FAILED;
    if (!s_failed) { dirty = false; s_lastOk = tried; }
}

bool canLoad() { return cardUp(); }
bool look() { find(s_have ? s_fileMark : 0); if (!s_foundN) { done(); return false; } return true; }
bool load() {
    if (!s_found || s_foundAt >= s_foundN) return false;
    char p[44];
    strcpy(p, s_found[s_foundAt].path);
    done();
    return put(p, false);
}

const char* status(char* buf, uint8_t n) {
    if (!Settings::sdSave()) return "OFF";
    if (!cardUp())           return "NO CARD";
    if (s_hold)              return "ASKS AT START";
    if (s_failed)            return "CARD FULL?";
    if (!s_lastOk)           return "ON";
    const uint32_t m = (millis() - s_lastOk) / 60000u;
    if (!m) return "SAVED";
    if (m < 60) snprintf(buf, n, "%lu MIN AGO", (unsigned long)m);
    else        snprintf(buf, n, "%lu H AGO", (unsigned long)(m / 60));
    return buf;
}

void scrub(const char* p) {
    const int fd = ::open(p, O_WRONLY);
    if (fd < 0) return;
    const long size = ::lseek(fd, 0, SEEK_END);
    ::lseek(fd, 0, SEEK_SET);
    uint8_t z[256];
    memset(z, 0, sizeof z);
    for (long at = 0; at < size; at += (long)sizeof z) if (::write(fd, z, sizeof z) != (int)sizeof z) break;
    ::close(fd);
}

void console(const char* arg) {
    char b[16];
    if (arg && !strncasecmp(arg, "NOW", 3) && cardUp() && !s_hold) { s_failed = save() == Did::FAILED; if (!s_failed) s_lastOk = millis(); }
    Serial.printf("[save] %s; card %s; this board is %06lX\n", status(b, sizeof b), cardUp() ? "in" : "out", (unsigned long)(boardHash() & 0xFFFFFF));
}

#else   // the emulator has no card: the page is there, and SQUACHSIM_SAVE makes the question up

void early(SdLog&) {}
bool look() {
    done();
    s_found = (Found*)calloc(1, sizeof(Found));
    s_foundN = 1;
    s_found->mine = !getenv("SQUACHSIM_SAVE") || strcmp(getenv("SQUACHSIM_SAVE"), "other") != 0;
    strcpy(s_found->h.day, "DEC 26");
    s_found->h.outfits = 14; s_found->h.boots = 340;
    return true;
}
bool wantAsk() { return getenv("SQUACHSIM_SAVE") && look(); }
void decline() { done(); }
void tick(uint32_t, bool) {}
void soon() {}
bool canLoad() { return getenv("SQUACHSIM_SAVE") != nullptr; }
bool load() { done(); return false; }
const char* status(char*, uint8_t) { return !Settings::sdSave() ? "OFF" : getenv("SQUACHSIM_SAVE") ? "SAVED" : "NO CARD"; }
void scrub(const char*) {}
void console(const char*) {}

#endif

}  // namespace SdSave
#endif
