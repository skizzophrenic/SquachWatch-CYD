#if defined(M5_STOPWATCH)
#include "boards/stopwatch/media.h"
#include "boards/stopwatch/stopwatch_ui.h"
#include "ui_signal.h"
#include "ui_spectrum.h"
#include "theme.h"
#include <new>

namespace WatchMedia {
namespace {
using namespace StopWatchArc;
using namespace StopWatchUI;
TFT_eSprite* studio=nullptr;

void scale(TFT_eSPI& t,uint16_t ink) {
    // Speaker slots curve along both sides, clear of the picture.
    for(int i=-9;i<=9;i++) {
        const int w=22-i*i/5,y=232+i*10;
        t.fillRect(42-w,y,w,2,Theme::PURPLE);
        t.fillRect(424,y,w,2,Theme::PURPLE);
    }
    // Short tick marks run outside the picture, following the panel edge.
    for(int a=0;a<360;a+=3) {
        const auto p=point(227,a), q=point(a%15?225:222,a);
        t.drawLine(lroundf(p.x),lroundf(p.y),lroundf(q.x),lroundf(q.y),a%15?Theme::PURPLE:ink);
    }
}
void title(TFT_eSPI& t,const char* name) {
    const Arc arc{187,151,209,21};
    arcText(t,arc,name,Theme::CYAN,true);
    for(int side : {-1,1}) for(int i=0;i<4;i++) {
        const auto p=point(187,180+side*(25+i*3));
        t.fillCircle(lroundf(p.x),lroundf(p.y),i<2?3:2,i<2?Theme::PINK:Theme::PURPLE);
    }
}
void keyFace(TFT_eSPI& t,int i,const char* label,bool active,bool focus) {
    const auto a=pad(i);
    drawArc(t,a,active?Theme::PURPLE:Theme::BG,focus?Theme::WHITE:Theme::CYAN);
    if(focus) {
        auto inside=a; inside.half-=3;
        outlineArc(t,inside,Theme::AMBER);
    }
    if(label[0]=='-' || label[0]=='+') {
        const auto p=point(a.radius,(a.start+a.end)*.5f);
        const int x=lroundf(p.x),y=lroundf(p.y);
        t.fillRect(x-10,y-2,21,5,Theme::WHITE);
        if(label[0]=='+') t.fillRect(x-2,y-10,5,21,Theme::WHITE);
        return;
    }
    arcText(t,a,label,active?Theme::AMBER:Theme::WHITE,i>=3);
}
}

void intro(TFT_eSPI& t,uint32_t elapsed,bool update,bool show) {
    scale(t,Theme::CYAN);
    title(t,update?"FIRMWARE":"SQUACHWATCH");
    const StopWatchArc::Arc lower{189,-32,32,20};
    StopWatchUI::arcText(t,lower,update?"UPDATING":show?"ON AIR":"TAP TO SKIP",Theme::AMBER);
    const int lit=(elapsed/110)%7;
    for(int i=0;i<7;i++) t.fillCircle(191+14*i,382,3,i==lit?Theme::PINK:Theme::PURPLE);
}

void signalInit(TFT_eSPI& panel) {
    if(!studio) {
        studio=new(std::nothrow) TFT_eSprite(&panel);
        if(studio) {
            studio->setColorDepth(8);
            if(!studio->createSprite(Width,Height)) signalRelease();
        }
    }
    if(studio) uiSignalInit(*studio);
}
void signalRelease() {
    if(!studio) return;
    uiSignalSetBuffer(nullptr,0,0);
    studio->deleteSprite();
    delete studio;
    studio=nullptr;
}

void signalDraw(TFT_eSprite& frame,uint32_t now,const DetectionEngine& engine) {
    frame.fillRect(0,0,466,466,Theme::BG);
    if(!studio) {
        title(frame,"NO MEMORY");
        keyFace(frame,2,"MODE",false,false);
        return;
    }
#if defined(ESP32)
    uiSignalSetBuffer(static_cast<uint8_t*>(studio->getPointer()),Width,Height);
#else
    // The native simulator stores every sprite as RGB565.
    uiSignalSetBuffer(nullptr,0,0);
    uiSignalSetBufferHooks(nullptr,nullptr);
#endif
    uiSignalTick(*studio,now,engine,true);
#if defined(ESP32)
    studio->pushToSprite(&frame,X,Y);
#else
    for(int y=0;y<Height;y++) for(int x=0;x<Width;x++)
        frame.drawPixel(X+x,Y+y,studio->readPixel(x,y));
#endif
    const bool remote=uiSignalRemoteUp();
    scale(frame,Theme::CYAN);
    title(frame,remote?"REMOTE":"SIGNAL");
    keyFace(frame,0,"BACK",false,false);
    keyFace(frame,1,remote?"MENU":"REMOTE",remote,false);
    keyFace(frame,2,"MODE",false,false);
}

// Both direct touches and keyboard-generated taps arrive in glass coordinates.
SignalAction signalPoint(int& x,int& y,bool remote) {
    if(picture(x,y)) {
        x-=X; y-=Y;
        return SignalAction::Picture;
    }
    switch(keyAt(x,y,3)) {
        case 0: return SignalAction::Back;
        case 1: return remote ? SignalAction::Menu : SignalAction::Remote;
        case 2: return SignalAction::Mode;
        default: return SignalAction::Ignore;
    }
}

void spectrumStrip(TFT_eSprite& frame,int y,int w,int n,const uint16_t* px) {
    if(w!=Width || y<0 || y>=Height || !px) return;
    // The last strip can straddle the old toolbar. Only copy chart pixels.
    if(n>Height-y) n=Height-y;
    for(int j=0;j<n;j++) {
#if defined(ESP32)
        auto* dst=static_cast<uint8_t*>(frame.getPointer())+(Y+y+j)*466+X;
#endif
        for(int i=0;i<w;i++) {
            const uint16_t p=px[j*w+i];
#if defined(ESP32)
            // Native strips have their RGB565 bytes in display wire order.
            const uint16_t c=(p>>8)|(p<<8);
            dst[i]=((c>>8)&0xe0)|((c>>6)&0x1c)|((c>>3)&3);
#else
            frame.drawPixel(X+i,Y+y+j,p);
#endif
        }
    }
}

bool spectrumPress(int key) {
    // The original toolbar has TOOL before MINUS. On the upper arc TOOL
    // belongs in the middle, flanked by the two zoom controls.
    static const int actions[]={0,1,2,4,3,5};
    return key>=0 && key<6 && uiSpectrumPress(actions[key]);
}

void spectrumKeys(TFT_eSPI& frame,int focus,int pressed) {
    const auto status=uiSpectrumBar();
    const char* labels[]={"BACK","MODE","LOOK","-",status.tool,"+"};
    scale(frame,Theme::CYAN);
    for(int i=0;i<6;i++)
        keyFace(frame,i,labels[i],i==pressed || (i==4 && status.active),i==focus);
    frame.fillRect(211,77,44,22,Theme::BG);
    char zoom[8]; snprintf(zoom,sizeof zoom,"%ux",unsigned(status.zoom));
    StopWatchUI::arcText(frame,{144,170,190,9},zoom,Theme::AMBER,true);
}

// Capture a key or a chart gesture on initial contact. A pan cannot hit a
// footer action, and a missed key never places a marker on the chart.
bool SpectrumInput::sample(bool down,int px,int py,uint32_t now) {
    if(down && !held) {
        held=true;
        key=keyAt(px,py,6);
        chart=picture(px,py);
    }
    if(!held) return false;
    if(chart) {
        if(down) {
            x=px<X?0:px>=X+Width?Width-1:px-X;
            y=py<Y?0:py>=Y+Height?Height-1:py-Y;
        }
        uiSpectrumTouch(down,x,y,now);
    }
    if(down) return false;
    held=chart=false;
    const int action=key;
    key=-1;
    return spectrumPress(action);
}
}
#endif
