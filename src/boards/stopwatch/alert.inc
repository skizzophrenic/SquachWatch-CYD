// The current alert model, arranged around the circular glass. Button bounds
// are shared with uiAlertStops and all the tap handlers.
static void drawRoundAlert(TFT_eSPI& t, const AlertSkin::Card& c, const Lay& L, uint16_t accent) {
    t.fillRect(0,0,L.w,L.h,Theme::BG);
    t.setTextWrap(false);
    const uint8_t skin = Settings::alertSkin();
    const uint16_t colors[] = {Theme::CYAN, Theme::VAPOR_PINK, Theme::AMBER, Theme::GREEN};
    const uint16_t ink = colors[skin % 4];
    auto center = [&](int y, const char* text, int size, int space, uint16_t color) {
        while (size>1 && sysW(t,text,size)>space) --size;
        sysTextC(t,233,y,text,color,Theme::BG,size);
    };
    char buf[96];
    if (c.queue && !c.picking && !s_preview) {
        int x,y,w,h;
        queueRect(L,x,y,w,h);
        snprintf(buf,sizeof buf,"SKIP +%u",c.queue);
        Theme::drawButton(t,x,y,w,h,buf,false,2);
    } else {
        center(37,s_preview ? AlertSkin::name(skin) : "ALERT",2,212,ink);
    }
    center(76,c.typeLabel,3,308,Theme::WHITE);
    center(109,c.verdictWord,2,340,accent);
    snprintf(buf,sizeof buf,"%d dBm   %s",c.rssi,c.trend);
    center(140,buf,2,336,ink);
    // Signal bars follow the upper half of the glass, away from the labels.
    int level=(int)c.rssi+100;
    if (level<0) level=0;
    if (level>70) level=70;
    for (int i=0;i<36;++i) {
        const float angle=(110+i*4)*0.017453293f;
        const int x=233+(int)(209*sinf(angle)), y=233+(int)(209*cosf(angle));
        if (x<110 || x>356) t.fillCircle(x,y,4,i*70<level*36 ? ink : Theme::PURPLE);
    }
    snprintf(buf,sizeof buf,"%s  %s  %s",c.met,c.ownerRow,c.conf);
    center(165,buf,1,392,Theme::WHITE);
    center(182,c.who,2,404,ink);
    center(204,c.mac,1,384,Theme::WHITE);
    if (c.picking) {
        for (int i=0;i<4;++i) {
            int x,y,w,h; chipRect(L,i,x,y,w,h);
            Theme::drawButton(t,x,y,w,h,SNZ[i],false,2);
        }
        return;
    }
    center(219,c.seen,1,386,Theme::WHITE);
    if (c.nStops) {
        const int spacing=360/c.nStops;
        for (int i=0;i<c.nStops;++i) {
            const auto& stop=c.stops[i];
            const int cx=53+i*spacing+spacing/2;
            sysTextC(t,cx,238,stop.place,ink,Theme::BG,1);
            sysTextC(t,cx,251,stop.time,Theme::WHITE,Theme::BG,1);
            sysTextC(t,cx,263,stop.dwell,Theme::WHITE,Theme::BG,1);
        }
    }
    if (s_preview) {
        center(295,AlertSkin::name(skin),2,298,ink);
        const char* labels[]={"PREV","BACK","NEXT"};
        for (int i=0;i<3;++i) Theme::drawButton(t,95+94*i,377,88,38,labels[i],false,2);
    } else {
        for (int i=0;i<5;++i) {
            int x,y,w,h; btnRect(L,i,x,y,w,h);
            Theme::drawButton(t,x,y,w,h,c.btn[i],c.sunk[i],2);
        }
    }
}
