// Where he was actually drawn, so his fire can follow his own outline.
//
// The aura goes behind him, so it is drawn first, and his pose, his arms, his
// hair and whatever he is wearing come after it. So each drawing leaves its
// outline here -- how far left and right he reached, a row for every unit of
// his height -- and the fire of the next one burns round that. Nothing is
// worked out twice, and a new hat or pose needs no numbers of its own.
//
// Filled runs and rectangles report themselves while `on` is set (fast_sprite.h
// on the boards, TFT_eSPI.h in the emulator). Single pixels, lines and runs of
// one or two are left out: sparks and lightning are not his outline.
#pragma once
#include <stdint.h>

namespace OutlineTrace {
enum : int { ROWS = 92, HEAD = 44 };
struct Slot {
    uint32_t at = 0;             // when, and where he stood
    int16_t  cx = -30000;
    int8_t   l[ROWS], r[ROWS];   // quarter units from his middle; l > r is nothing there
    int8_t   il[ROWS - HEAD], ir[ROWS - HEAD];   // from his head up, the gap in the middle, between two raised arms; il > ir is none
};
template <int N> struct Pen {    // a template only so that this header can hold its own variables
    static bool on;
    static Slot* s;
    static int32_t cx, ground, k;                                    // k: 1024 / scale
};
template <int N> bool Pen<N>::on = false;
template <int N> Slot* Pen<N>::s = nullptr;
template <int N> int32_t Pen<N>::cx = 0;
template <int N> int32_t Pen<N>::ground = 0;
template <int N> int32_t Pen<N>::k = 1024;
typedef Pen<0> P;

inline void add(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (w < 3 || h < 1) return;
    // Most of what is drawn is inside what already has been.
    int32_t a = ((x - P::cx) * P::k) >> 8, b = ((x + w - P::cx) * P::k) >> 8;
    int32_t r0 = ((P::ground - y - h) * P::k) >> 10, r1 = ((P::ground - y - 1) * P::k) >> 10;
    if (r1 < 0 || r0 >= ROWS) return;
    if (a < -126) a = -126;
    if (b > 126) b = 126;
    if (r0 < 0) r0 = 0;
    if (r1 >= ROWS) r1 = ROWS - 1;
    for (; r0 <= r1; r0++) {
        if (a >= P::s->l[r0] && b <= P::s->r[r0] && (r0 < HEAD || P::s->il[r0 - HEAD] == 127)) continue;
        if (a < P::s->l[r0]) P::s->l[r0] = (int8_t)a;
        if (b > P::s->r[r0]) P::s->r[r0] = (int8_t)b;
        if (r0 < HEAD) continue;
        int8_t& il = P::s->il[r0 - HEAD]; int8_t& ir = P::s->ir[r0 - HEAD];
        if (b >= 0 && a <= 0) { il = 127; ir = -127; }
        else if (b < 0) { if (b > il) il = (int8_t)b; }
        else if (a < ir) ir = (int8_t)a;
    }
}
inline void mark(int32_t x, int32_t y, int32_t w, int32_t h) { if (P::on) add(x, y, w, h); }
inline void stop() { P::on = false; }

// Something drawn with him that is not him: his orb, the dust off his feet.
struct Hold {
    const bool was;
    Hold() : was(P::on) { P::on = false; }
    ~Hold() { P::on = was; }
};
}  // namespace OutlineTrace
