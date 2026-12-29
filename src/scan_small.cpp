// DSQWatch — a small sscanf. See include/scan_small.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "scan_small.h"
#include <stdio.h>
#include <string.h>

static bool space(char c)  { return c == ' ' || (c >= '\t' && c <= '\r'); }
static bool digit(char c)  { return c >= '0' && c <= '9'; }

int scanSmall(const char* s, const char* f, va_list ap) {
    const char* const s0 = s;
    int got = 0;
    for (; *f; f++) {
        if (*f != '%') {
            if (space(*f)) { while (space(*s)) s++; continue; }
            if (!*s) return got ? got : -1;
            if (*s++ != *f) return got;
            continue;
        }
        f++;
        int width = 0; bool half = false, wide = false;
        while (digit(*f)) width = width * 10 + (*f++ - '0');
        if (*f == 'h') { half = true; f++; }
        else if (*f == 'l') { wide = true; f++; }
        if (*f == 'n') { *va_arg(ap, int*) = (int)(s - s0); continue; }
        if (*f == 'd' || *f == 'u') {
            while (space(*s)) s++;
            if (!*s) return got ? got : -1;
            const bool neg = *s == '-';
            const char* p = s + (*s == '-' || *s == '+');
            if (!digit(*p)) return got;
            unsigned long v = 0;
            while (digit(*p)) v = v * 10 + (unsigned long)(*p++ - '0');
            if (neg) v = 0 - v;
            if (half) *va_arg(ap, unsigned short*) = (unsigned short)v;
            else if (wide) *va_arg(ap, unsigned long*) = v;
            else      *va_arg(ap, int*) = (int)v;
            s = p; got++;
            continue;
        }
        if (*f == '[') {
            const char* set = ++f;
            while (*f && *f != ']') f++;
            if (!*f) return got;
            auto in = [&](char c) {
                for (const char* q = set; q < f; q++) {
                    if (q + 2 < f && q[1] == '-') { if (c >= q[0] && c <= q[2]) return true; q += 2; }
                    else if (*q == c) return true;
                }
                return false;
            };
            if (!*s) return got ? got : -1;
            char* out = va_arg(ap, char*);
            int n = 0;
            while (*s && in(*s) && (!width || n < width)) out[n++] = *s++;
            if (!n) return got;
            out[n] = 0; got++;
            continue;
        }
#if defined(ESP32)
        printf("[scan] scanSmall() does not know %%%c\n", *f);
#endif
        return got;
    }
    return got;
}

#if defined(SQW_SCAN_SMALL)
extern "C" int __wrap_sscanf(const char* s, const char* f, ...)  { va_list a; va_start(a, f); const int r = scanSmall(s, f, a); va_end(a); return r; }
extern "C" int __wrap_siscanf(const char* s, const char* f, ...) { va_list a; va_start(a, f); const int r = scanSmall(s, f, a); va_end(a); return r; }
#endif
