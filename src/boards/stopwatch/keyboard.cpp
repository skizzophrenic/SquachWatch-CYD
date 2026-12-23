#if defined(M5_STOPWATCH)
#include "ui_keyboard.h"
#include "theme.h"
#include "boards/stopwatch/stopwatch_ui.h"
#include <string.h>
namespace BoardKeyboard {
namespace {
const char K_SHIFT=1,K_SYM=2,K_DEL='\b',K_OK='\n';
const char K_PAGE = 3, K_NUM = 4, K_ABC = 5;
uint8_t s_group = 0, s_page = 0;
const char* const WATCH_CHARS[] = {"abcdefghijklmnopqrstuvwxyz ", "1234567890 ", "!@#$%^&*()-_=+[]{}\\|;:'\",.<>/?`~ "};

}
void reset() { s_group=s_page=0; }
const char* label(char ch) {
    switch(ch) { case K_SYM:return "#+="; case K_PAGE:return "NEXT";
        case K_NUM:return "123"; case K_ABC:return "ABC"; default:return nullptr; }
}
bool type(char ch) {
    switch(ch) {
        case K_SYM:s_group=2;s_page=0;return true;
        case K_ABC:s_group=0;s_page=0;return true;
        case K_NUM:s_group=1;s_page=0;return true;
        case K_PAGE:s_page=(s_page+1)%((strlen(WATCH_CHARS[s_group])+14)/15);return true;
        default:return false;
    }
}
bool layout(int w,bool shift,int& keyTop,void (*put)(int,int,int,int,char)) {
    keyTop=138;
    const char tabs[]={K_ABC,K_NUM,K_SYM,K_PAGE};
    for(int i=0;i<4;++i) put(55+i*90,138,84,40,tabs[i]);
    const char* chars=WATCH_CHARS[s_group];
    const int len=strlen(chars);
    for(int row=0;row<3;++row) {
        const int y=186+row*50;
        const int margin=RoundLayout::inset(y,44,w,20);
        const int kw=(w-2*margin-4*6)/5;
        for(int col=0;col<5;++col) {
            const int at=s_page*15+row*5+col;
            if(at>=len) continue;
            char c=chars[at];
            if(shift && c>='a' && c<='z') c-=32;
            put(margin+col*(kw+6),y,kw,44,c);
        }
    }
    put(35,398,110,38,K_SHIFT); put(178,398,110,38,K_DEL); put(321,398,110,38,K_OK);
    return true;

}
bool drawKey(TFT_eSPI& t,int x,int y,int w,int h,char ch,const char* lab,bool lit) {

    const bool active=lit || (ch==K_ABC && s_group==0) || (ch==K_NUM && s_group==1) || (ch==K_SYM && s_group==2);
    if(StopWatchUI::button(x,y,w,h,lab,active)) return true;
    t.fillRoundRect(x,y,w,h,12,active ? Theme::PURPLE:Theme::BG);
    t.drawRoundRect(x,y,w,h,12,Theme::CYAN);
    t.setTextFont(1); t.setTextSize(ch>='!' && ch<='~' ? 3:2);
    if(t.textWidth(lab)>w-8) t.setTextSize(1);
    t.setTextColor(Theme::WHITE);
    t.setCursor(x+(w-t.textWidth(lab))/2,y+(h-t.fontHeight())/2);t.print(lab);
    t.setTextSize(1);
    return true;

}
bool title(TFT_eSPI& t,int w,const char* ssid) {
    t.setTextSize(1); t.setTextColor(Theme::CYAN, Theme::BG);
    char title[34]; snprintf(title, sizeof title, "%.28s", ssid);
    t.setCursor((w - t.textWidth(title)) / 2, 72); t.print(title);
    return true;
}
}
#endif
