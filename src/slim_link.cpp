// Leaves out library code the classic ESP32 boards carry and never run, in SquachWatch and the
// updater alike. extra_script.py points the names at this file at the link.
//
// 1. The hotspot. SquachWatch joins networks and never is one, but the WiFi library's security
//    half (WPA for the stations of an access point) came along: 8.5 KB. The five ways into it
//    are only taken when an access point starts; ESP-IDF's own CONFIG_ESP_WIFI_SOFTAP_SUPPORT=n
//    leaves the same five out. The driver's own half goes the same way as there: a chip that is
//    never an access point does not fill in its table of access point functions
//    (net80211_softap_funcs_init, empty in ESP-IDF's wifi_init.c then), and 10 KB is let go.
//
// 2. Three printf engines of four. The C library has one to a string and one to a stream, each
//    with and without decimals: 49 KB (measured 2026-12-27). All of them come down to the string
//    engine with decimals, _svfprintf_r. That one leans on a few pieces that live inside another
//    of the four, so linking it used to bring that one along ("tried, no gain", 2026-12-02).
//    They are at the bottom here as newlib has them (its sprint helper and the %1$s tables; BSD
//    licensed), and no copy is.
#if defined(SQW_SLIM_LINK)
#include <errno.h>
#include <reent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define KEEP extern "C" __attribute__((used, noinline))
extern "C" int _svfprintf_r(struct _reent* r, FILE* fp, const char* f, va_list ap);

KEEP int sqw_no_hotspot() { return 0; }

// 4. IPv6, 15 KB, and the two phone apps' ways to hand a board its WiFi name (SmartConfig and
//    provisioning), 4 KB. Our networks are IPv4 and typed in. Nothing here ever asks for an IPv6
//    address, so these are the ways in from the code the two share: a neighbour's packet is given
//    back unread, there is no route to an IPv6 address and no text reads as one, and the timers
//    have nothing to do. extra_script.py has which name goes to which.
extern "C" unsigned char pbuf_free(void* p);
KEEP int sqw_no_net() { return 0; }                                  // done; or none; or not an address
KEEP int sqw_no_route() { return -4; }                               // lwIP's ERR_RTE
KEEP int sqw_no_ip6_input(void* p, void*) { pbuf_free(p); return 0; }

// To a stream: made in memory first, then written in one go.
KEEP int sqw_vfprintf_r(struct _reent* r, FILE* fp, const char* f, va_list ap) {
    char b[96], *p = b;
    va_list again; va_copy(again, ap);
    int n = _vsnprintf_r(r, b, sizeof b, f, ap);
    if (n >= (int)sizeof b) {
        p = (char*)_malloc_r(r, (size_t)n + 1);
        if (p) _vsnprintf_r(r, p, (size_t)n + 1, f, again);
        else { p = b; n = (int)sizeof b - 1; }                 // no room for it: as much as there is
    }
    va_end(again);
    if (n > 0 && _fwrite_r(r, p, 1, (size_t)n, fp) != (size_t)n) n = -1;
    if (p != b) _free_r(r, p);
    return n;
}
KEEP int sqw_vfprintf(FILE* fp, const char* f, va_list ap) { return sqw_vfprintf_r(_REENT, fp, f, ap); }

// ---- what the string engine needs ------------------------------------------
struct SqwIov { const void* base; size_t len; };
struct SqwUio { SqwIov* iov; int iovcnt; size_t resid; };

// Copies the engine's pieces into the string. For the asprintf family the string grows.
KEEP int sqw_ssprint_r(struct _reent* r, FILE* fp, SqwUio* u) {
    const SqwIov* iov = u->iov;
    const char* p = nullptr;
    size_t len = 0;
    if (!u->resid) { u->iovcnt = 0; return 0; }
    do {
        while (!len) { p = (const char*)iov->base; len = iov->len; iov++; }
        int w = fp->_w;
        if ((int)len >= w && (fp->_flags & (__SMBF | __SOPT))) {
            const int at = (int)(fp->_p - fp->_bf._base);
            int size = fp->_bf._size * 3 / 2;
            if (size < at + (int)len + 1) size = at + (int)len + 1;
            unsigned char* s;
            if (fp->_flags & __SOPT) {                        // asnprintf leaves the first buffer alone
                s = (unsigned char*)_malloc_r(r, (size_t)size);
                if (s) { memcpy(s, fp->_bf._base, (size_t)at); fp->_flags = (short)((fp->_flags & ~__SOPT) | __SMBF); }
            } else {
                s = (unsigned char*)_realloc_r(r, fp->_bf._base, (size_t)size);
                if (!s) { _free_r(r, fp->_bf._base); fp->_flags = (short)(fp->_flags & ~__SMBF); }
            }
            if (!s) { r->_errno = ENOMEM; fp->_flags |= __SERR; u->resid = 0; u->iovcnt = 0; return EOF; }
            fp->_bf._base = s; fp->_p = s + at; fp->_bf._size = size;
            w = (int)len; fp->_w = size - at;
        }
        if ((int)len < w) w = (int)len;
        memmove(fp->_p, p, (size_t)w);
        fp->_w -= w; fp->_p += w;
        u->resid -= len;                                      // what did not fit counts as written
        len = 0;
    } while (u->resid);
    u->iovcnt = 0;
    return 0;
}
#define TABLE extern "C" __attribute__((used))
// The %1$s reader: what to do next, by where it is (9 at a time) and the kind of character.
TABLE const unsigned char __action_table[108] = {
    0, 1, 0, 3, 4, 0, 0, 0, 0, 0, 1, 0, 3, 4, 0, 0, 0, 0, 0, 0, 7, 3, 4, 0, 0, 0, 0,
    0, 0, 0, 3, 4, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 2, 0, 3, 4, 0, 0, 0, 0,
    0, 1, 0, 5, 6, 5, 0, 0, 0, 0, 1, 0, 5, 6, 0, 0, 0, 0, 0, 0, 0, 3, 4, 0, 0, 0, 0,
    0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// ... where that leaves it.
TABLE const unsigned char __state_table[108] = {
    1, 2, 11, 4, 11, 5, 6, 1, 11, 1, 2, 11, 4, 11, 5, 6, 1, 11, 11, 11, 3, 4, 11, 5, 11, 11, 11,
    11, 11, 11, 4, 11, 5, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 5, 8, 11, 4, 11, 11, 7, 11, 11,
    11, 9, 11, 4, 11, 5, 11, 11, 11, 11, 10, 11, 4, 11, 11, 11, 11, 11, 11, 11, 11, 4, 11, 11, 11, 11, 11,
    11, 11, 3, 11, 11, 11, 11, 11, 11, 11, 11, 8, 11, 11, 11, 11, 11, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// ... and the kind each character is.
TABLE const unsigned char __chclass[256] = {
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 7, 8, 8, 7, 2, 8, 8, 7, 8, 8, 6, 7, 8, 7, 5, 8, 0, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 8, 8, 8, 8, 8, 8, 8, 4, 8, 4, 4, 4, 4, 4, 8, 8, 8, 8, 3, 8, 8, 4, 8,
    8, 8, 4, 8, 4, 8, 8, 4, 8, 8, 8, 8, 8, 8, 8, 8, 4, 8, 4, 4, 4, 4, 4, 3, 4, 3, 8,
    3, 8, 4, 4, 4, 3, 8, 4, 3, 4, 8, 8, 4, 8, 3, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
};
#endif

// 3. (Every board.) The step before a float sine or cosine that brings a big angle down to within an
//    eighth of a turn. The C library does it in pieces, in a loop, for anything past 32 turns, and
//    ours are nearly all that: sinf(now * 0.004f) gets there in under a minute. This is the same
//    answer from one 24 by 96 bit multiply: 20 times quicker, and 1.5 KB less than what it replaces.
//    (The method is Arm's, from their optimized-routines, MIT licensed. Checked against 113-bit
//    arithmetic on 30 million angles: test/quick_angle_test.cpp has a smaller go at it.)
#if defined(ESP_PLATFORM)
#include <stdint.h>
// used: only the C library calls it, which the optimiser does not see.
extern "C" __attribute__((used)) int32_t __ieee754_rem_pio2f(float x, float* y);
#include "quick_angle.h"
#endif
