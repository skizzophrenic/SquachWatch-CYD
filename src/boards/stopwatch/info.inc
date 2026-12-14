// Included in InfoCard so the round layout uses the same page state as the
// shared MORE handler. Reserve the lower arc for navigation on every page.
static void drawRoundInfo(TFT_eSPI& t) {
    claimRows();
    const auto& c = s_card;
    t.fillRect(0,0,466,466,Theme::BG);
    t.setTextWrap(false);
    auto line = [&](int y, const char* text, int size, int width, uint16_t color) {
        if (!text || !*text) return;
        font(t,1);
        t.setTextSize(size);
        while (size>1 && t.textWidth(text)>width) t.setTextSize(--size);
        t.setTextColor(color,Theme::BG);
        t.setCursor(233-t.textWidth(text)/2,y);
        t.print(text);
    };
    line(40,"MORE INFO",2,202,Theme::CYAN);
    line(77,c.name,3,300,c.kindA);
    font(t,1);
    drawPill(t,233-pillWidth(t,c.conf)/2,110,c.conf);
    line(136,c.head,2,362,Theme::WHITE);
    line(159,c.why,1,366,c.kindB);
    // Paginate the advice with the description so no text is lost when a
    // long tip and the optional history compete for space.
    font(t,2);
    const int per=c.history ? 6 : 8;
    const int body=wrapPaged(t,c.body ? c.body : "",354,0,354);
    const int first=s_page*per;
    auto lines = [&](int from, int count, uint16_t color) {
        font(t,2);
        t.setTextColor(color,Theme::BG);
        for (int i=0;i<count;++i) {
            const int row=from+i-first;
            if (row<0 || row>=per) continue;
            t.setCursor(233-t.textWidth(s_rows[i])/2,180+17*row);
            t.print(s_rows[i]);
        }
    };
    lines(0,body,Theme::WHITE);
    char tip[640];
    snprintf(tip,sizeof tip,"TIP  %s",c.tip ? c.tip : "");
    const int advice=(c.tip && *c.tip) ? wrapPaged(t,tip,354,0,354) : 0;
    lines(body,advice,Theme::AMBER);
    s_pages=(body+advice+per-1)/per;
    if (!s_pages) s_pages=1;
    if (s_page>=s_pages) s_page=0;
    if (c.history) {
        char history[80];
        snprintf(history,sizeof history,"%s SEEN   %s PLACES   %s   %s",c.seen,c.places,c.first,
                 c.following ? "FOLLOWING" : "STAYS PUT");
        line(294,history,1,298,c.kindB);
    }
    if (s_pages>1) {
        char page[20]; snprintf(page,sizeof page,"%u / %u",s_page+1,s_pages);
        line(314,page,2,212,Theme::CYAN);
    }
    s_back={95,377,88,38}; s_got={283,377,88,38}; s_more={0,0,0,0};
    if (s_pages>1) s_more={189,377,88,38};
    auto button=[&](const Rect& r,const char* label) {
        if (r.w) Theme::drawButton(t,r.x,r.y,r.w,r.h,label,false,2);
    };
    button(s_back,"BACK"); button(s_more,"MORE"); button(s_got,"GOT IT");
    font(t,1);
}
