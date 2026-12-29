// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// What the save on the SD card holds, and its format: see save_file.h.
#include "save_file.h"
#include <string.h>

namespace SaveFile {

static const char MAGIC[9] = "SQWSAVE1";

Keep rule(const char* ns, const char* key) {
    if (!ns || !key) return Keep::NO;
    if (!strcmp(ns, "settings")) {
        // Left by older firmware: channels with their keys.
        if (!strcmp(key, "loraChans")) return Keep::NO;
        // How this panel is wired.
        static const char* const WIRED[] = { "inv", "rgbswap", "colorchk" };
        for (const char* w : WIRED) if (!strcmp(key, w)) return Keep::SAME_BOARD;
        return Keep::YES;
    }
    // The time zone, not the time: an old clock is worse than none.
    if (!strcmp(ns, "clock")) return Keep::NO;
    static const char* const MINE[] = {
        "squachy",        // the name, and what an older version kept
        "squachwatch",    // the counts
        "dex", "bingo", "enc", "bootintro", "sqadv",
        "ignore", "myalerts", "watch",
        "htpshow", "theater",
    };
    for (const char* m : MINE) if (!strcmp(ns, m)) return Keep::YES;
    static const char* const TOUCH[] = { "touchcal", "touchfit", "cyd35touch" };
    for (const char* t : TOUCH) if (!strcmp(ns, t)) return Keep::SAME_BOARD;
    return Keep::NO;
}

uint32_t crc32(uint32_t c, const void* p, size_t n) {
    const uint8_t* b = (const uint8_t*)p;
    c = ~c;
    while (n--) {
        c ^= *b++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

uint16_t pack(const Entry& e, uint8_t out[PRE_MAX]) {
    if (!e.ns || !e.key) return 0;
    const size_t a = strlen(e.ns), b = strlen(e.key);
    if (!a || !b || a > NAME_MAX_ || b > NAME_MAX_ || e.len > DATA_MAX) return 0;
    out[0] = e.type; out[1] = (uint8_t)a; out[2] = (uint8_t)b;
    out[3] = (uint8_t)e.len; out[4] = (uint8_t)(e.len >> 8);
    memcpy(out + LEAD, e.ns, a);
    memcpy(out + LEAD + a, e.key, b);
    return (uint16_t)(LEAD + a + b);
}

uint32_t mark(const Entry& e) {
    uint8_t pre[PRE_MAX];
    const uint16_t n = pack(e, pre);
    return n ? crc32(crc32(0, pre, n), e.data, e.len) : 0;
}

bool lead(const uint8_t in[LEAD], Lead& l) {
    l.type = in[0]; l.nsLen = in[1]; l.keyLen = in[2];
    l.len = (uint16_t)(in[3] | in[4] << 8);
    return l.nsLen && l.keyLen && l.nsLen <= NAME_MAX_ && l.keyLen <= NAME_MAX_ && l.len <= DATA_MAX;
}

void names(const Lead& l, const uint8_t* in, char ns[NAME_MAX_ + 1], char key[NAME_MAX_ + 1]) {
    memcpy(ns, in, l.nsLen);            ns[l.nsLen] = 0;
    memcpy(key, in + l.nsLen, l.keyLen); key[l.keyLen] = 0;
}

void seal(Head& h) {
    memcpy(h.magic, MAGIC, sizeof h.magic);
    h.headCrc = crc32(0, &h, sizeof h - sizeof h.headCrc);
}

bool good(const Head& h) {
    return !memcmp(h.magic, MAGIC, sizeof h.magic) && h.headCrc == crc32(0, &h, sizeof h - sizeof h.headCrc) &&
           h.entries && h.bytes < 64 * 1024 && !h.env[sizeof h.env - 1] && !h.version[sizeof h.version - 1] && !h.day[sizeof h.day - 1];
}

uint32_t hashChip(uint64_t mac) {
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(mac >> (8 * i));
    return crc32(0x53515753u, b, sizeof b);
}

}  // namespace SaveFile
