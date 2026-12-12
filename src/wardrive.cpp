// SquachWatch-CYD — wardriving capture and storage. See wardrive.h.
#include "wardrive.h"
#include "wardrive_capture.h"
#include "gnss.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <math.h>

// The CYD GPS builds take the same API from wardrive_sd.cpp -- all but
// the T-Deck Plus and the Wio (WD_FLASH), which keep it here.
#if !defined(CYD_GPS) || defined(WD_FLASH)

#if __has_include(<esp_flash.h>) && (defined(TWATCH_S3) || defined(WD_FLASH))
#include <esp_flash.h>
#include <esp_partition.h>
#define WD_ON_DEVICE 1
#else
#define WD_ON_DEVICE 0
#endif

namespace Wardrive {

namespace {

// ---- where ----------------------------------------------------------------
// After the coredump partition (0x830000 + 64 KB) to the end of the 16 MB
// chip on the S3 watches: 1984 sectors, 63 records each. On the T-Deck Plus
// and the Wio the top 4 MB, above the LoRa chats (0x880000) and the art
// pack shelf (0x900000-0xC00000, pack_shelf.cpp): 1024 sectors, 64,512
// records. The emulator and the tests get 16 sectors of RAM, which is
// plenty to wrap in a test.
#if WD_ON_DEVICE && defined(WD_FLASH)
const uint32_t BASE    = 0xC00000;
const uint32_t SECTORS = (0x1000000 - BASE) / 4096;
#elif WD_ON_DEVICE
const uint32_t BASE    = 0x840000;
const uint32_t SECTORS = (0x1000000 - BASE) / 4096;
#else
const uint32_t BASE    = 0;
const uint32_t SECTORS = 16;
#endif
const uint32_t SECTOR  = 4096;
const uint16_t REC     = sizeof(Record);
const uint16_t PER     = SECTOR / REC - 1;       // slot 0 is the sector's header
const uint32_t MAGIC   = 0x44524157;             // "WARD"
const uint8_t  FORMAT  = 1;

#if WD_ON_DEVICE
bool flashRead(uint32_t off, void* out, uint32_t n)        { return esp_flash_read(esp_flash_default_chip, out, BASE + off, n) == ESP_OK; }
bool flashWrite(uint32_t off, const void* in, uint32_t n)  { return esp_flash_write(esp_flash_default_chip, in, BASE + off, n) == ESP_OK; }
bool flashErase(uint32_t off, uint32_t n)                  { return esp_flash_erase_region(esp_flash_default_chip, BASE + off, n) == ESP_OK; }
bool regionFree() {
    uint32_t chip = 0;
    if (esp_flash_get_size(esp_flash_default_chip, &chip) != ESP_OK || chip < BASE + SECTORS * SECTOR) return false;
    bool clear = true;
    esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
    for (; it; it = esp_partition_next(it)) {
        const esp_partition_t* p = esp_partition_get(it);
        if (p->flash_chip == esp_flash_default_chip && p->address < BASE + SECTORS * SECTOR && p->address + p->size > BASE) {
            Serial.printf("[wardrive] off: partition %s covers 0x%06lx\n", p->label, (unsigned long)p->address);
            clear = false;
        }
    }
    esp_partition_iterator_release(it);
    return clear;
}
#else
uint8_t* s_sim = nullptr;
uint8_t* simFlash() { if (!s_sim) { s_sim = new uint8_t[SECTORS * SECTOR]; memset(s_sim, 0xFF, SECTORS * SECTOR); } return s_sim; }
bool flashRead(uint32_t off, void* out, uint32_t n)       { memcpy(out, simFlash() + off, n); return true; }
bool flashWrite(uint32_t off, const void* in, uint32_t n) {
    uint8_t* f = simFlash() + off; const uint8_t* s = (const uint8_t*)in;
    for (uint32_t i = 0; i < n; i++) f[i] &= s[i];
    return true;
}
bool flashErase(uint32_t off, uint32_t n) { memset(simFlash() + off, 0xFF, n); return true; }
bool regionFree() { return true; }
#endif

uint8_t crc8(const uint8_t* p, size_t n) {
    uint8_t c = 0x5A;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1); }
    return c;
}
bool blank(const uint8_t* p, size_t n) { for (size_t i = 0; i < n; i++) if (p[i] != 0xFF) return false; return true; }

struct __attribute__((packed)) Header {
    uint32_t magic;
    uint8_t  format;
    uint8_t  pad0;
    uint16_t rec;
    uint32_t seq;
    uint8_t  pad[51];
    uint8_t  crc;
};
static_assert(sizeof(Header) == 64, "the header is one slot");

// ---- the ring ---------------------------------------------------------------
// Sectors are used strictly in order and wrap, so the oldest is always the
// one after the newest: only the newest needs finding at boot.
bool     s_ready = false, s_on = false;
int32_t  s_head = -1;          // newest sector, -1 when empty
uint32_t s_headSeq = 0;
uint16_t s_used = 0;           // slots taken in the head sector
uint32_t s_full = 0;           // full sectors behind the head (<= SECTORS-1)
uint32_t s_written = 0, s_skipped = 0, s_dropped = 0;
uint32_t s_wWifi = 0, s_wBle = 0;

uint32_t off(uint32_t sec, uint16_t slot) { return sec * SECTOR + (uint32_t)slot * REC; }

bool readHeader(uint32_t sec, uint32_t& seq) {
    uint8_t buf[64];
    if (!flashRead(off(sec, 0), buf, REC)) return false;
    const Header& h = *(const Header*)buf;
    if (h.magic != MAGIC || h.format != FORMAT || h.rec != REC || buf[REC - 1] != crc8(buf, REC - 1) || !h.seq) return false;
    seq = h.seq;
    return true;
}

uint16_t slotsUsed(uint32_t sec) {
    uint8_t buf[64];
    uint16_t last = 0;
    for (uint16_t s = 0; s < PER; s++) {
        if (!flashRead(off(sec, (uint16_t)(1 + s)), buf, REC)) break;
        if (!blank(buf, REC)) last = (uint16_t)(s + 1);
        else break;                         // written strictly in order
    }
    return last;
}

bool openSector(uint32_t sec) {
    if (!flashErase(sec * SECTOR, SECTOR)) return false;
    uint8_t buf[64];
    memset(buf, 0, sizeof buf);
    Header& h = *(Header*)buf;
    h.magic = MAGIC; h.format = FORMAT; h.rec = REC; h.seq = s_headSeq + 1;
    buf[REC - 1] = crc8(buf, REC - 1);
    if (!flashWrite(off(sec, 0), buf, REC)) return false;
    if (s_head >= 0) s_full = s_full + 1 < SECTORS ? s_full + 1 : SECTORS - 1;
    s_head = (int32_t)sec; s_headSeq = h.seq; s_used = 0;
    return true;
}

bool append(Record& r) {
    if (!s_ready) return false;
    r.crc = crc8((const uint8_t*)&r, REC - 1);
    if (s_head < 0 || s_used >= PER) {
        const uint32_t next = s_head < 0 ? 0 : ((uint32_t)s_head + 1) % SECTORS;
        if (!openSector(next)) return false;
    }
    const bool ok = flashWrite(off((uint32_t)s_head, (uint16_t)(1 + s_used)), &r, REC);
    s_used++;
    return ok;
}

// ---- the queue --------------------------------------------------------------
// Pending, Q and QN are in wardrive_capture.h.
// Made by begin(), which only a board that can wardrive calls. As plain
// globals they were 3 KB of RAM on every CYD, none of which has a GPS
// (found in the firmware's symbol table, 2026-10-03). Set before s_ready,
// which is what the radio tasks check first.
Q* s_wifiQ = nullptr;
Q* s_bleQ  = nullptr;

// ---- not the same thing twice from the same place ------------------------------
// Seen, AGAIN_S, AGAIN_M and metres() are in wardrive_capture.h. The watch
// keeps its own 1024-entry table, by hash.
const uint16_t SEEN_N = 1024;
Seen* s_seen = nullptr;

uint16_t slotFor(const uint8_t* mac, uint8_t kind) {
    uint32_t h = 2166136261u ^ kind;
    for (int i = 0; i < 6; i++) { h ^= mac[i]; h *= 16777619u; }
    return (uint16_t)(h % SEEN_N);
}

bool worthWriting(const Pending& p, const Gnss::Fix& f, uint32_t epoch) {
    if (!s_seen) { s_seen = new Seen[SEEN_N]; memset(s_seen, 0, sizeof(Seen) * SEEN_N); }
    Seen& s = s_seen[slotFor(p.mac, p.kind)];
    const bool same = s.used && s.kind == p.kind && !memcmp(s.mac, p.mac, 6);
    if (same && epoch - s.epoch < AGAIN_S && metres(s.lat7, s.lon7, f.lat7, f.lon7) < AGAIN_M) return false;
    memcpy(s.mac, p.mac, 6); s.kind = p.kind; s.used = 1;
    s.lat7 = f.lat7; s.lon7 = f.lon7; s.epoch = epoch;
    return true;
}

Preferences s_prefs;

}  // namespace

// ---- the API ------------------------------------------------------------------

bool begin() {
    s_ready = false; s_head = -1; s_headSeq = 0; s_used = 0; s_full = 0;
    if (!regionFree()) return false;
    uint32_t top = 0, valid = 0;
    for (uint32_t i = 0; i < SECTORS; i++) {
        uint32_t seq;
        if (!readHeader(i, seq)) continue;
        valid++;
        if (seq > top) { top = seq; s_head = (int32_t)i; }
    }
    if (s_head >= 0) {
        s_headSeq = top;
        s_used = slotsUsed((uint32_t)s_head);
        s_full = valid ? valid - 1 : 0;
    }
    if (!s_wifiQ) s_wifiQ = new Q();
    if (!s_bleQ)  s_bleQ  = new Q();
    s_ready = true;
    if (s_prefs.begin("wardrive", false)) { s_on = s_prefs.getBool("on", false); s_prefs.end(); }
    Serial.printf("[wardrive] %lu records kept of %lu, %s\n", (unsigned long)count(), (unsigned long)capacity(), s_on ? "ON" : "off");
    return true;
}

void setEnabled(bool on) {
    s_on = on;
    if (s_prefs.begin("wardrive", false)) { s_prefs.putBool("on", on); s_prefs.end(); }
}
bool enabled() { return s_on; }

void noteWifi(const uint8_t* bssid, const char* ssid, uint16_t auth, uint8_t channel, int8_t rssi) {
    if (!s_on || !s_ready || !bssid) return;
    Pending p;
    memset(&p, 0, sizeof p);
    p.kind = KIND_WIFI;
    memcpy(p.mac, bssid, 6);
    p.rssi = rssi; p.channel = channel; p.auth = auth;
    if (ssid) { size_t n = strnlen(ssid, 32); memcpy(p.name, ssid, n); p.nameLen = (uint8_t)n; }
    if (!s_wifiQ->push(p)) s_dropped++;
}

void noteBle(const uint8_t* mac, const char* name, int8_t rssi, bool haveMfgr, uint16_t mfgr) {
    if (!s_on || !s_ready || !mac) return;
    Pending p;
    memset(&p, 0, sizeof p);
    p.kind = KIND_BLE;
    memcpy(p.mac, mac, 6);
    p.rssi = rssi;
    if (haveMfgr) { p.flags |= F_HAS_MFGR; p.auth = mfgr; }
    if (name) { size_t n = strnlen(name, 32); memcpy(p.name, name, n); p.nameLen = (uint8_t)n; }
    if (!s_bleQ->push(p)) s_dropped++;
}

void tick(uint32_t nowMs) {
    if (!s_wifiQ || !s_bleQ) return;        // begin() never ran: nothing can have been queued
    Pending p;
    // Emptied either way, so a queue filled while there was no fix does not
    // turn into rows stamped with the first fix that arrives later.
    const bool fix = s_on && s_ready && Gnss::fresh(nowMs);
    const Gnss::Fix& f = Gnss::fix();
    const uint32_t epoch = f.epoch ? f.epoch + (nowMs - f.atMs) / 1000u : 0;
    for (int n = 0; n < 2 * QN; n++) {
        const bool got = s_wifiQ->pop(p) || s_bleQ->pop(p);
        if (!got) break;
        if (!fix || !epoch) continue;
        if (!worthWriting(p, f, epoch)) { s_skipped++; continue; }
        Record r;
        memset(&r, 0, sizeof r);
        r.kind = p.kind; r.flags = (uint8_t)(p.flags | (Gnss::faked() ? F_FAKE : 0));
        memcpy(r.mac, p.mac, 6);
        r.rssi = p.rssi; r.channel = p.channel; r.auth = p.auth;
        r.lat7 = f.lat7; r.lon7 = f.lon7; r.altM = f.altM; r.accM = f.accM;
        r.epoch = epoch;
        r.nameLen = p.nameLen; memcpy(r.name, p.name, p.nameLen);
        if (append(r)) { s_written++; if (r.kind == KIND_WIFI) s_wWifi++; else s_wBle++; }
    }
}

#if defined(WD_FLASH)
// The WARDRIVE row's word for it. Never NO_CARD or LOW_MEMORY here: the log
// needs neither a card nor buffers.
SdState sdState(uint32_t nowMs) {
    if (!s_on) return SdState::OFF;
    return (s_ready && Gnss::fresh(nowMs) && Gnss::fix().epoch) ? SdState::LOGGING : SdState::WAITING_FOR_FIX;
}
#endif

bool     ready()    { return s_ready; }
uint32_t capacity() { return SECTORS * PER; }
uint32_t count()    { return s_head < 0 ? 0 : s_full * PER + s_used; }
uint32_t written()  { return s_written; }
uint32_t writtenWifi() { return s_wWifi; }
uint32_t writtenBle()  { return s_wBle; }

bool next(Cursor& c, Record& r, uint32_t& seq, uint16_t& slot) {
    if (!s_ready || s_head < 0) return false;
    if (!c.started) {
        c.started = true; c.k = 0; c.n = s_full + 1;
        c.sec = ((uint32_t)s_head + SECTORS - s_full) % SECTORS;
        c.slot = 0;
    }
    uint8_t buf[64];
    while (c.k < c.n) {
        uint32_t sq;
        const uint16_t top = (c.sec == (uint32_t)s_head) ? s_used : PER;
        if (c.slot == 0 && !readHeader(c.sec, sq)) { c.slot = top; }
        while (c.slot < top) {
            const uint16_t s = c.slot++;
            if (!flashRead(off(c.sec, (uint16_t)(1 + s)), buf, REC)) return false;
            if (blank(buf, REC) || buf[REC - 1] != crc8(buf, REC - 1)) continue;
            if (!readHeader(c.sec, sq)) break;
            memcpy(&r, buf, REC);
            seq = sq; slot = s;
            return true;
        }
        c.k++; c.sec = (c.sec + 1) % SECTORS; c.slot = 0;
    }
    return false;
}

uint32_t newestSeq() { return s_head < 0 ? 0 : s_headSeq; }

uint32_t countAfter(uint32_t seq, uint16_t slot) {
    if (!s_ready || s_head < 0) return 0;
    const uint32_t oldest = s_headSeq > s_full ? s_headSeq - s_full : 1;
    if (seq == 0 || seq < oldest) return count();
    if (seq > s_headSeq) return count();   // a mark from before a CLEAR
    if (seq == s_headSeq) return s_used > slot + 1u ? s_used - (slot + 1u) : 0;
    const uint32_t restOfThat = PER > slot + 1u ? PER - (slot + 1u) : 0;
    return restOfThat + (s_headSeq - seq - 1) * PER + s_used;
}
uint32_t skipped()  { return s_skipped; }
uint32_t dropped()  { return s_dropped; }

void forEach(bool (*fn)(const Record& r, void* ctx), void* ctx) {
    if (!s_ready || s_head < 0) return;
    const uint32_t n = s_full + 1;
    uint32_t sec = ((uint32_t)s_head + SECTORS - s_full) % SECTORS;
    uint8_t buf[64];
    for (uint32_t k = 0; k < n; k++, sec = (sec + 1) % SECTORS) {
        uint32_t seq;
        if (!readHeader(sec, seq)) continue;
        const uint16_t top = (sec == (uint32_t)s_head) ? s_used : PER;
        for (uint16_t s = 0; s < top; s++) {
            if (!flashRead(off(sec, (uint16_t)(1 + s)), buf, REC)) return;
            if (blank(buf, REC) || buf[REC - 1] != crc8(buf, REC - 1)) continue;
            if (!fn(*(const Record*)buf, ctx)) return;
        }
    }
}

void clear() {
    if (!s_ready) return;
    // Only what was written: a run of sectors ending at the head, in at most
    // two calls (two when the run wraps past the end). One call per sector
    // took ~45 ms each, 46 s for a full T-Deck log, a frozen screen in the
    // middle of a duress wipe; a long run lets the driver use 64 kB block
    // erases and yield to the other tasks between them.
    if (s_head >= 0) {
        const uint32_t start = ((uint32_t)s_head + SECTORS - s_full) % SECTORS;
        const uint32_t n = s_full + 1;
        const uint32_t first = (start + n <= SECTORS) ? n : SECTORS - start;
        flashErase(start * SECTOR, first * SECTOR);
        if (first < n) flashErase(0, (n - first) * SECTOR);
    }
    s_head = -1; s_headSeq = 0; s_used = 0; s_full = 0;
    if (s_seen) memset(s_seen, 0, sizeof(Seen) * SEEN_N);
}

}  // namespace Wardrive

#endif  // !CYD_GPS || WD_FLASH
