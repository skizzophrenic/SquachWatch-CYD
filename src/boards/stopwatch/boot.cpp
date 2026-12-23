#include "ui_boot.h"
#include "theme.h"
#include <math.h>
#if defined(M5_STOPWATCH)
void uiBootStatus(TFT_eSPI& t,const char* title,const char* line1,
                  const char* line2,uint16_t color) {
    t.fillRect(0,0,t.width(),t.height(),Theme::BLACK);
    // These two prompts run directly on the panel, before the main sprite.
    for(int deg=0;deg<360;deg+=6) {
        const float a=deg*0.01745329252f;
        const int r=deg%30 ? 207:202;
        for(int i=r;i<212;i+=2)
            t.fillRect(232+lroundf(i*sinf(a)),232+lroundf(i*cosf(a)),2,2,color);
    }
    t.setTextFont(1);t.setTextWrap(false);
    auto line=[&](const char* text,int y,int size) {
        t.setTextSize(size);t.setTextColor(color,Theme::BLACK);
        t.setCursor((t.width()-t.textWidth(text))/2,y);t.print(text);
    };
    line(title,180,3);
    line(line1,232,2);
    line(line2,258,2);
    t.setTextSize(1);
}
#endif
