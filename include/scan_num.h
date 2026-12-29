// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

#pragma once
// Small number readers for console and network lines, used instead of
// sscanf. sscanf pulls in two copies of the C library's text reader (about
// 17 KB on the CYD); these do the handful of shapes we actually read.
#include <stdint.h>
#include <stddef.h>

namespace ScanNum {

inline const char* skipSp(const char* s) {
    while (s && (*s == ' ' || *s == '\t')) s++;
    return s;
}

// One unsigned number (base 10 or 16, "0x" allowed in 16), after any spaces.
// Returns the character after it, or nullptr when there is no number.
inline const char* u(const char* s, unsigned long& v, int base = 10) {
    s = skipSp(s);
    if (!s) return nullptr;
    if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    const char* b = s;
    unsigned long n = 0;
    for (;; s++) {
        const char c = *s;
        int d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (base == 16 && c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        n = n * (unsigned long)base + (unsigned long)d;
    }
    if (s == b) return nullptr;
    v = n;
    return s;
}

// One signed number, after any spaces.
inline const char* i(const char* s, long& v) {
    s = skipSp(s);
    if (!s) return nullptr;
    bool neg = false;
    if (*s == '-' || *s == '+') { neg = *s == '-'; s++; }
    if (*s < '0' || *s > '9') return nullptr;
    unsigned long n = 0;
    s = u(s, n);
    if (!s) return nullptr;
    v = neg ? -(long)n : (long)n;
    return s;
}

// n numbers in a row. sep is the character between them (' ' means spaces).
// True only when all n were there, like sscanf(...) == n.
inline bool uints(const char* s, unsigned* v, int n, char sep = ' ') {
    for (int k = 0; k < n; k++) {
        if (k && sep != ' ') { if (!s || *s != sep) return false; s++; }
        unsigned long x = 0;
        s = u(s, x);
        if (!s) return false;
        v[k] = (unsigned)x;
    }
    return true;
}


}  // namespace ScanNum
