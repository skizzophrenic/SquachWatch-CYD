#pragma once
namespace BoardUI {
inline void panel(TFT_eSPI& t, int x, int y, int w, int h, int radius, uint16_t fill, uint16_t edge) {
    t.fillRoundRect(x,y,w,h,radius,fill);
    t.drawRoundRect(x,y,w,h,radius,edge);
}
inline void rowMetrics(TFT_eSPI& t) { t.setTextFont(1); }

constexpr bool roundCards = true;
// The bottom three logical targets become curved buttons at frame end.
// Other actions sit above the rim in two columns.
inline void alertButton(int i, int& x, int& y, int& w, int& h) {
    if (i < 2) { x=88+i*150; y=282; w=140; h=46; }
    else { x=95+(i-2)*94; y=377; w=88; h=38; }
}
inline void alertChip(int i, int& x, int& y, int& w, int& h) {
    x=88+(i%2)*150; y=226+(i/2)*55; w=140; h=46;
}
inline void alertQueue(int& x, int& y, int& w, int& h) {
    x=176; y=26; w=114; h=38;
}

bool titleBar(TFT_eSPI& t);
bool pinnedBack(TFT_eSPI& t, const char* label);
bool buttonBar(int screenW, int screenH, Theme::ButtonBarGeom& g);
bool scrollbar(TFT_eSPI& t, int totalItems, int visibleItems, int scrollOffset);
void control(TFT_eSPI& t,int x,int y,int w,int h);
void modal();
bool button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed);
}
