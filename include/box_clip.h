// SquachWatch-CYD — a fence around a drawing, that works in both halves.
//
// setViewport() moves two things at once: where drawing is allowed, and where
// row 0 is. The 3.5" and 4" CYDs draw each screen in two halves by moving row
// 0, so any screen that set a viewport of its own, or cleared it, put all that
// came after it back in the top half: the menus came out as two copies of
// their top row. This moves only the fence. The box is in the same coordinates
// as whatever is drawn in it, and out() puts back what was there.
#pragma once
#include <TFT_eSPI.h>

namespace BoxClip {

#if defined(CYD35)

struct Keep { int32_t x, y, w, h; bool off; };

#if defined(ARDUINO)
// The library keeps the fence (_vpX.._vpH, right and bottom edges plus one)
// apart from the origin (_xDatum, _yDatum), and offers no call for one alone.
struct Lib : TFT_eSPI {
    static Keep in(TFT_eSPI& t, int32_t x, int32_t y, int32_t w, int32_t h) {
        int32_t &vx = t.*(&Lib::_vpX), &vy = t.*(&Lib::_vpY), &vw = t.*(&Lib::_vpW), &vh = t.*(&Lib::_vpH);
        const Keep k = { vx, vy, vw, vh, t.*(&Lib::_vpOoB) };
        x += t.*(&Lib::_xDatum); y += t.*(&Lib::_yDatum);
        if (x > vx) vx = x;
        if (y > vy) vy = y;
        if (x + w < vw) vw = x + w;
        if (y + h < vh) vh = y + h;
        if (vw <= vx || vh <= vy) { vw = vx; vh = vy; t.*(&Lib::_vpOoB) = true; }   // none of it is in this half
        return k;
    }
    static void out(TFT_eSPI& t, const Keep& k) {
        t.*(&Lib::_vpX) = k.x; t.*(&Lib::_vpY) = k.y; t.*(&Lib::_vpW) = k.w; t.*(&Lib::_vpH) = k.h; t.*(&Lib::_vpOoB) = k.off;
    }
};
inline Keep in(TFT_eSPI& t, int x, int y, int w, int h) { return Lib::in(t, x, y, w, h); }
inline void out(TFT_eSPI& t, const Keep& k)             { Lib::out(t, k); }
#else
inline Keep in(TFT_eSPI& t, int x, int y, int w, int h) { t.fence(x, y, w, h); return Keep(); }
inline void out(TFT_eSPI& t, const Keep&)               { t.unfence(); }
#endif

#else   // one pass over the whole frame: the viewport does it

struct Keep { int32_t x, y, w, h; bool datum; };
inline Keep in(TFT_eSPI& t, int x, int y, int w, int h) {
    const Keep k = { t.getViewportX(), t.getViewportY(), t.getViewportWidth(), t.getViewportHeight(), t.getViewportDatum() };
    t.setViewport(x, y, w, h, false);
    return k;
}
inline void out(TFT_eSPI& t, const Keep& k) { if (k.datum) t.setViewport(k.x, k.y, k.w, k.h, true); else t.resetViewport(); }

#endif

}  // namespace BoxClip
