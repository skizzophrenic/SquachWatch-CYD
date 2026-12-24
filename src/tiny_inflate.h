#pragma once
// Raw deflate, unpacked from one block of memory into another. Small rather
// than quick (a code at a time, no lookup tables): what it unpacks is a few
// hundred KB, once, when he changes clothes (src/outfit_pack.cpp).
// Everything is checked against both buffers, so a damaged file fails.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace TinyInflate {

struct In {
    const uint8_t* p; size_t n, at; uint32_t bits; uint8_t have; bool bad;
    uint32_t get(uint8_t k) {
        while (have < k) {
            if (at >= n) { bad = true; return 0; }
            bits |= (uint32_t)p[at++] << have; have += 8;
        }
        const uint32_t v = bits & ((1u << k) - 1u);
        bits >>= k; have -= k;
        return v;
    }
};

struct Codes {
    uint16_t count[16], sym[288];
    bool make(const uint8_t* len, int n) {
        memset(count, 0, sizeof count);
        for (int i = 0; i < n; i++) count[len[i]]++;
        int left = 1;
        for (int i = 1; i < 16; i++) { left = (left << 1) - count[i]; if (left < 0) return false; }
        uint16_t off[16]; off[1] = 0;
        for (int i = 1; i < 15; i++) off[i + 1] = off[i] + count[i];
        for (int i = 0; i < n; i++) if (len[i]) sym[off[len[i]]++] = (uint16_t)i;
        return true;
    }
    int read(In& in) const {
        int code = 0, first = 0, at = 0;
        for (int i = 1; i < 16; i++) {
            code |= (int)in.get(1);
            if (in.bad) return -1;
            const int c = count[i];
            if (code - c < first) return sym[at + code - first];
            at += c; first = (first + c) << 1; code <<= 1;
        }
        return -1;
    }
};

// True when src unpacks to exactly outN bytes. `work` is scratch room, so a
// task with a small stack does not carry the code tables on it.
struct Work { Codes lit, dist; uint8_t len[320]; };
inline bool run(const uint8_t* src, size_t n, uint8_t* out, size_t outN, Work& w) {
    static const uint16_t LB[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t  LX[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t DB[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const uint8_t  DX[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    static const uint8_t  ORDER[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    In in = { src, n, 0, 0, 0, false };
    size_t o = 0;
    for (bool last = false; !last;) {
        last = in.get(1);
        const uint32_t kind = in.get(2);
        if (in.bad || kind == 3) return false;
        if (kind == 0) {
            in.bits = 0; in.have = 0;
            if (in.at + 4 > n) return false;
            const uint32_t l = src[in.at] | (uint32_t)src[in.at + 1] << 8, c = src[in.at + 2] | (uint32_t)src[in.at + 3] << 8;
            in.at += 4;
            if (l != (~c & 0xFFFFu) || in.at + l > n || o + l > outN) return false;
            memcpy(out + o, src + in.at, l); in.at += l; o += l;
            continue;
        }
        if (kind == 1) {
            for (int i = 0; i < 288; i++) w.len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            if (!w.lit.make(w.len, 288)) return false;
            memset(w.len, 5, 30);
            if (!w.dist.make(w.len, 30)) return false;
        } else {
            const int nl = (int)in.get(5) + 257, nd = (int)in.get(5) + 1, nc = (int)in.get(4) + 4;
            if (in.bad || nl > 286 || nd > 30) return false;
            memset(w.len, 0, 19);
            for (int i = 0; i < nc; i++) w.len[ORDER[i]] = (uint8_t)in.get(3);
            if (!w.lit.make(w.len, 19)) return false;
            for (int i = 0; i < nl + nd;) {
                const int s = w.lit.read(in);
                if (s < 0) return false;
                if (s < 16) { w.len[i++] = (uint8_t)s; continue; }
                uint8_t v = 0; int rep;
                if (s == 16) { if (!i) return false; v = w.len[i - 1]; rep = 3 + (int)in.get(2); }
                else rep = s == 17 ? 3 + (int)in.get(3) : 11 + (int)in.get(7);
                if (in.bad || i + rep > nl + nd) return false;
                while (rep--) w.len[i++] = v;
            }
            if (!w.len[256] || !w.dist.make(w.len + nl, nd) || !w.lit.make(w.len, nl)) return false;
        }
        for (;;) {
            const int s = w.lit.read(in);
            if (s < 0) return false;
            if (s < 256) { if (o >= outN) return false; out[o++] = (uint8_t)s; continue; }
            if (s == 256) break;
            if (s > 285) return false;
            const size_t l = LB[s - 257] + in.get(LX[s - 257]);
            const int ds = w.dist.read(in);
            if (ds < 0 || ds > 29) return false;
            const size_t d = DB[ds] + in.get(DX[ds]);
            if (in.bad || d > o || o + l > outN) return false;
            for (size_t i = 0; i < l; i++, o++) out[o] = out[o - d];
        }
    }
    return o == outN;
}

}  // namespace TinyInflate
