// SquachWatch-CYD -- a film's JPEG frames on the boards without PSRAM.
//
// A small baseline JPEG decoder for one job: a theater reel's frames (version
// 4, tools/theater/make_reel_jpeg.py), straight into the show's dithered RGB332,
// a 16x16 block at a time. The S3 boards use JPEGDEC on their second core; that
// is 18 KB of memory, and a plain CYD plays films with less than that free. This
// one works in FJ (about 3.4 KB, lent from the frame's own rows) plus whatever
// read buffer it is given.
//
// 4:2:0 colour or grey, Huffman tables from the file, restart markers. Not
// progressive, not 4:4:4: the reel maker writes neither.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
// The two busy functions run from fast memory on the chip (about 2 KB of it):
// from flash they share the cache with everything else a frame does. Not on the
// Tough: its extra memory needs a workaround in the libraries that already
// fills the chip's fast memory.
#if defined(ESP_PLATFORM)
#include <esp_attr.h>
#if defined(M5TOUGH)
#define FJ_HOT __attribute__((noinline))
#else
#define FJ_HOT IRAM_ATTR __attribute__((noinline))
#endif
#else
#define FJ_HOT
#ifndef DRAM_ATTR
#define DRAM_ATTR
#endif
#endif
#pragma GCC push_options
#pragma GCC optimize("O2")

namespace FilmJpeg {

typedef int (*Fill)(void* ctx, uint8_t* buf, int cap);                       // more of the file; 0 at its end
typedef void (*Block)(void* ctx, int x, int y, int w, int h, const uint8_t* px332);

struct FJ {
    uint16_t lut[4][256];        // the next 8 bits: length << 8 | symbol; 0: a longer code
    uint16_t maxc[4][17], base[4][17];
    uint8_t  dcv[2][16], acv[2][162];
    uint16_t q[2][64];           // in zigzag order
    int16_t  blk[64];
    uint8_t  y[256], c[2][64];
    // the file
    Fill fill; void* fctx; uint8_t* rb; int cap, pos, have;
    uint32_t acc; int nb; bool mark, eof;
};

static DRAM_ATTR const uint8_t ZZ[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };

static inline __attribute__((always_inline)) int fjByte(FJ& f) {
    if (f.pos >= f.have) {
        if (f.eof) return -1;
        f.have = f.fill(f.fctx, f.rb, f.cap); f.pos = 0;
        if (f.have <= 0) { f.have = 0; f.eof = true; return -1; }
    }
    return f.rb[f.pos++];
}
static inline int fjWord(FJ& f) { const int a = fjByte(f), b = fjByte(f); return a < 0 || b < 0 ? -1 : a << 8 | b; }

// At least 25 bits in hand. Past a marker or the end: zeros.
static inline __attribute__((always_inline)) void fjNeed(FJ& f) {
    while (f.nb <= 24) {
        int b = 0;
        if (!f.mark) {
            b = fjByte(f);
            if (b == 0xFF) { const int n = fjByte(f); if (n != 0) { f.mark = true; b = 0; } }
            else if (b < 0) { f.mark = true; b = 0; }
        }
        f.acc |= (uint32_t)b << (24 - f.nb); f.nb += 8;
    }
}
static inline __attribute__((always_inline)) void fjDrop(FJ& f, int n) { f.acc <<= n; f.nb -= n; }

// t: 0, 1 the DC tables, 2, 3 the AC ones. -1: not a code.
static inline __attribute__((always_inline)) int fjSym(FJ& f, int t) {
    const uint16_t e = f.lut[t][f.acc >> 24];
    if (e) { fjDrop(f, e >> 8); return e & 255; }
    const uint32_t top = f.acc >> 16;
    for (int ln = 9; ln <= 16; ln++) {
        const uint32_t code = top >> (16 - ln);
        if (f.maxc[t][ln] && code < f.maxc[t][ln]) {
            const int k = (uint16_t)(f.base[t][ln] + code);
            if (k >= (t < 2 ? 16 : 162)) return -1;
            fjDrop(f, ln);
            return t < 2 ? f.dcv[t][k] : f.acv[t - 2][k];
        }
    }
    return -1;
}
static inline __attribute__((always_inline)) int fjBits(FJ& f, int n) {   // n bits as JPEG signs them (n 1..15)
    const int v = (int)(f.acc >> (32 - n)); fjDrop(f, n);
    return v < (1 << (n - 1)) ? v - (1 << n) + 1 : v;
}

static bool fjTables(FJ& f, int len) {     // DHT
    while (len > 0) {
        const int id = fjByte(f); if (id < 0 || (id & 0xEE)) return false;
        const int t = (id >> 4) * 2 + (id & 1), vcap = t < 2 ? 16 : 162;
        uint8_t cnt[17]; int n = 0;
        for (int i = 1; i <= 16; i++) { const int b = fjByte(f); if (b < 0) return false; cnt[i] = (uint8_t)b; n += b; }
        if (n > vcap) return false;
        uint8_t* v = t < 2 ? f.dcv[t] : f.acv[t - 2];
        for (int i = 0; i < n; i++) v[i] = (uint8_t)fjByte(f);
        memset(f.lut[t], 0, sizeof f.lut[t]);
        uint32_t code = 0; int k = 0;
        for (int ln = 1; ln <= 16; ln++) {
            f.base[t][ln] = (uint16_t)(k - (int)code);
            for (int i = 0; i < cnt[ln]; i++, code++, k++)
                if (ln <= 8) {
                    const uint32_t a = code << (8 - ln), m = 1u << (8 - ln);
                    if (a + m > 256) return false;
                    for (uint32_t j = 0; j < m; j++) f.lut[t][a + j] = (uint16_t)(ln << 8 | v[k]);
                }
            f.maxc[t][ln] = cnt[ln] ? (uint16_t)code : 0;   // one past the last (0xFFFF is never a code)
            code <<= 1;
        }
        len -= 17 + n;
    }
    return len == 0;
}

static inline __attribute__((always_inline)) uint8_t fjClamp(int v) { return (uint8_t)((unsigned)v <= 255u ? v : v < 0 ? 0 : 255); }

// The 8-point transform, twelve-bit constants.
#define FJ_1D(s0, s1, s2, s3, s4, s5, s6, s7) \
    int p2 = s2, p3 = s6, p1 = (p2 + p3) * 2217, t2 = p1 + p3 * -7567, t3 = p1 + p2 * 3135; \
    p2 = s0; p3 = s4; int t0 = (p2 + p3) * 4096, t1 = (p2 - p3) * 4096; \
    int x0 = t0 + t3, x3 = t0 - t3, x1 = t1 + t2, x2 = t1 - t2; \
    t0 = s7; t1 = s5; t2 = s3; t3 = s1; \
    p3 = t0 + t2; int p4 = t1 + t3; p1 = t0 + t3; p2 = t1 + t2; int p5 = (p3 + p4) * 4816; \
    t0 *= 1223; t1 *= 8410; t2 *= 12586; t3 *= 6149; \
    p1 = p5 + p1 * -3685; p2 = p5 + p2 * -10497; p3 *= -8034; p4 *= -1597; \
    t3 += p1 + p4; t2 += p2 + p3; t1 += p2 + p4; t0 += p1 + p3;

static FJ_HOT void fjIdct(const int16_t* d, uint32_t cols, uint8_t* o, int stride) {
    int v[64];
    for (int i = 0; i < 8; i++) {
        const int16_t* s = d + i; int* w = v + i;
        if (!(cols >> i & 1)) { const int dc = s[0] * 4; for (int k = 0; k < 64; k += 8) w[k] = dc; continue; }   // nothing below its first
        FJ_1D(s[0], s[8], s[16], s[24], s[32], s[40], s[48], s[56])
        x0 += 512; x1 += 512; x2 += 512; x3 += 512;
        w[0] = (x0 + t3) >> 10; w[56] = (x0 - t3) >> 10; w[8] = (x1 + t2) >> 10; w[48] = (x1 - t2) >> 10;
        w[16] = (x2 + t1) >> 10; w[40] = (x2 - t1) >> 10; w[24] = (x3 + t0) >> 10; w[32] = (x3 - t0) >> 10;
    }
    for (int i = 0; i < 8; i++, o += stride) {
        const int* s = v + i * 8;
        FJ_1D(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7])
        const int r = 65536 + (128 << 17);
        x0 += r; x1 += r; x2 += r; x3 += r;
        o[0] = fjClamp((x0 + t3) >> 17); o[7] = fjClamp((x0 - t3) >> 17); o[1] = fjClamp((x1 + t2) >> 17); o[6] = fjClamp((x1 - t2) >> 17);
        o[2] = fjClamp((x2 + t1) >> 17); o[5] = fjClamp((x2 - t1) >> 17); o[3] = fjClamp((x3 + t0) >> 17); o[4] = fjClamp((x3 - t0) >> 17);
    }
}

static FJ_HOT bool fjBlock(FJ& f, int qt, int tab, int& pred, uint8_t* o, int stride) {
    const uint16_t* q = f.q[qt];
    fjNeed(f);
    const int s = fjSym(f, tab); if (s < 0 || s > 11) return false;
    if (s) { fjNeed(f); pred += fjBits(f, s); }
    const int dc = pred * q[0];
    uint32_t cols = 0; bool any = false;
    for (int k = 1; k < 64; k++) {
        fjNeed(f);
        const int rs = fjSym(f, 2 + tab); if (rs < 0) return false;
        const int n = rs & 15;
        if (!n) { if (rs != 0xF0) break; k += 15; continue; }
        k += rs >> 4; if (k > 63) return false;
        if (f.nb < n) fjNeed(f);
        if (!o) { fjDrop(f, n); continue; }   // read past, not wanted
        if (!any) { any = true; memset(f.blk, 0, sizeof f.blk); }
        const int z = ZZ[k];
        f.blk[z] = (int16_t)(fjBits(f, n) * q[k]);
        if (z > 7) cols |= 1u << (z & 7);
    }
    if (!o) return true;
    if (!any) {   // one flat shade, as most of a sky is
        const uint8_t v = fjClamp(((dc + 4) >> 3) + 128);
        for (int r = 0; r < 8; r++, o += stride) memset(o, v, 8);
        return true;
    }
    f.blk[0] = (int16_t)dc;
    fjIdct(f.blk, cols, o, stride);
    return true;
}

// Dither(r, g, b, cell) gives the RGB332 byte; cell is the 4x4 Bayer value at x, y.
// want (may be null): which blocks are worth drawing, asked by their place and
// size; the rest are only read past. stopY: nothing below it is wanted.
// work: FJ and the read buffer, 4-byte aligned. False when the frame would not decode.
template <typename Tone>
bool decode(uint8_t* work, size_t len, int w, int h, Fill fill, void* fctx, Block out, void* octx, Tone tone,
            bool (*want)(void* ctx, int x, int y, int w, int h) = nullptr, int stopY = 32767) {
    if (((uintptr_t)work & 3) || len < sizeof(FJ) + 64) return false;
    FJ& f = *(FJ*)work;
    f.fill = fill; f.fctx = fctx; f.rb = work + sizeof(FJ); f.cap = (int)((len - sizeof(FJ)) & ~(size_t)3);
    if (f.cap >= 512) f.cap &= ~511;
    f.pos = f.have = 0; f.acc = 0; f.nb = 0; f.mark = f.eof = false;
    memset(f.maxc, 0, sizeof f.maxc); memset(f.lut, 0, sizeof f.lut);
    int comps = 0, restart = 0, qi[3] = { 0, 1, 1 }, ti[3] = { 0, 1, 1 };
    if (fjWord(f) != 0xFFD8) return false;
    for (;;) {
        int b = fjByte(f); if (b != 0xFF) return false;
        do b = fjByte(f); while (b == 0xFF);
        int L = fjWord(f) - 2; if (L < 0) return false;
        if (b == 0xDB) {
            while (L >= 65) {
                const int id = fjByte(f); if (id < 0 || id > 1) return false;
                for (int i = 0; i < 64; i++) f.q[id][i] = (uint16_t)fjByte(f);
                L -= 65;
            }
            if (L) return false;
        } else if (b == 0xC4) { if (!fjTables(f, L)) return false; }
        else if (b == 0xC0 || b == 0xC1) {
            fjByte(f); const int H = fjWord(f), W = fjWord(f); comps = fjByte(f);
            if (W != w || H != h || (comps != 1 && comps != 3)) return false;
            for (int i = 0; i < comps; i++) {
                fjByte(f); const int hv = fjByte(f), t = fjByte(f);
                if (t < 0 || t > 1 || (comps == 3 && hv != (i ? 0x11 : 0x22))) return false;
                qi[i] = t;
            }
        } else if (b == 0xDD) restart = fjWord(f);
        else if (b == 0xDA) {
            if (fjByte(f) != comps || !comps) return false;
            for (int i = 0; i < comps; i++) { fjByte(f); const int t = fjByte(f); if (t != 0x00 && t != 0x11) return false; ti[i] = t & 1; }
            fjByte(f); fjByte(f); fjByte(f);
            break;
        } else if (b >= 0xC2 && b <= 0xCF) return false;   // progressive and its friends
        else while (L-- > 0) if (fjByte(f) < 0) return false;
    }
    const int S = comps == 3 ? 16 : 8;
    int pred[3] = { 0, 0, 0 }, left = restart;
    for (int my = 0; my < h && my < stopY; my += S)
        for (int mx = 0; mx < w; mx += S) {
            if (restart && !left) {
                f.acc = 0; f.nb = 0;
                if (!f.mark) for (int a = 0;;) { const int b = fjByte(f); if (b < 0) return false; if (a == 0xFF && b >= 0xD0 && b <= 0xD7) break; a = b; }
                f.mark = false; left = restart; pred[0] = pred[1] = pred[2] = 0;
            }
            left--;
            const bool on = !want || want(octx, mx, my, S, S);
            if (comps == 3) {
                for (int k = 0; k < 4; k++) if (!fjBlock(f, qi[0], ti[0], pred[0], on ? f.y + (k & 1) * 8 + (k >> 1) * 128 : nullptr, 16)) return false;
                if (!fjBlock(f, qi[1], ti[1], pred[1], on ? f.c[0] : nullptr, 8) || !fjBlock(f, qi[2], ti[2], pred[2], on ? f.c[1] : nullptr, 8)) return false;
            } else if (!fjBlock(f, qi[0], ti[0], pred[0], on ? f.y : nullptr, 8)) return false;
            if (!on) continue;
            tone(f.y, comps == 3 ? f.c[0] : nullptr, comps == 3 ? f.c[1] : nullptr);
            const int bw = w - mx < S ? w - mx : S, bh = h - my < S ? h - my : S;
            if (bw < S) for (int r = 1; r < bh; r++) memmove(f.y + r * bw, f.y + r * S, bw);
            out(octx, mx, my, bw, bh, f.y);
        }
    return true;
}

}  // namespace FilmJpeg
#pragma GCC pop_options
