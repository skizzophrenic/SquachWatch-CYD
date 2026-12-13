#pragma once
#include <TFT_eSPI.h>
#include "theme.h"
// Optional board presentation hooks. False leaves the shared renderer in charge.
// Hardware-independent screens use the same draw and hit-test geometry.
#if defined(M5_STOPWATCH)
#include "boards/stopwatch/ui_hooks.h"
#else
namespace BoardUI {
inline void panel(TFT_eSPI& t, int x, int y, int w, int h, int radius, uint16_t fill, uint16_t edge) {
    t.fillRect(x,y,w,h,fill);
    t.drawRect(x,y,w,h,edge);
}
inline void rowMetrics(TFT_eSPI&) {}

inline void cardArea(int&, int&, int& x, int& y) { x = y = 0; }

inline bool titleBar(TFT_eSPI& t) { return false; }
inline bool pinnedBack(TFT_eSPI& t, const char* label) { return false; }
inline bool buttonBar(int screenW, int screenH, Theme::ButtonBarGeom& g) { return false; }
inline bool scrollbar(TFT_eSPI& t, int totalItems, int visibleItems, int scrollOffset) { return false; }
inline void control(TFT_eSPI&,int,int,int,int) {}
inline void modal() {}
inline bool button(TFT_eSPI&, int, int, int, int, const char*, bool) { return false; }
}
#endif

namespace BoardUI {
inline void cardPoint(int& x, int& y, int& w, int& h) {
    int ox, oy; cardArea(w, h, ox, oy); x -= ox; y -= oy;
}
// A nested card keeps its parent's viewport. Save and restore all viewport state.
class CardViewport {
    TFT_eSPI& t;
    int x, y, w, h;
    bool datum, changed;
public:
    explicit CardViewport(TFT_eSPI& display) : t(display), x(t.getViewportX()), y(t.getViewportY()),
        w(t.getViewportWidth()), h(t.getViewportHeight()), datum(t.getViewportDatum()), changed(false) {
        int cw=t.width(), ch=t.height(), ox, oy;
        cardArea(cw, ch, ox, oy);
        changed = ox || oy;
        if (changed) { t.fillRect(0,0,t.width(),t.height(),Theme::BG); t.setViewport(ox,oy,cw,ch,true); }
    }
    ~CardViewport() { if(changed) t.setViewport(x,y,w,h,datum); }
    CardViewport(const CardViewport&) = delete;
    CardViewport& operator=(const CardViewport&) = delete;
};
}
