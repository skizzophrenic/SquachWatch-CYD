// Included from main.cpp after the shared cursor and screen hit tests.
// Only the round board has the curved menu, bottom action row and lock target.
template<class Add>
static void stopwatchMenuStop(Add add) {
    add(233, (int)(232.5f - StopWatchUI::menuArc().radius));
}

template<class Add>
static void stopwatchBarStops(int w, int h, Add add) {
    const auto bar = Theme::computeButtonBar(w, h);
    for (int i = 0; i < 3; ++i)
        add(bar.x[i] + bar.w[i]/2, bar.y + bar.h/2);
}

// The shared screens below have different target counts or positions here.
template<class Add>
static bool stopwatchScreenStops(int w, int h, Add add) {
    switch (state) {
        case AppState::OUTFIT:
            stopwatchBarStops(w, h, add);
            return true;
        case AppState::HUNT: {
            StickPt at;
            if (stickSweep([&](int x, int y) { return uiHuntHitBack(x,y,w,h); }, at)) add(at.x, at.y);
            if (stickSweep([&](int x, int y) { return uiHuntHitStop(x,y,w,h); }, at)) add(at.x, at.y);
            return true;
        }
        case AppState::WATCH_ALERT:
            add(w / 2, h / 3);
            add(w / 2, h - 53);
            return true;
#if defined(SENSE_CYD_APP)
        case AppState::SENSING: {
            stopwatchBarStops(w, h, add);
            int16_t x, y;
            uiSensingBannerStop(w, h, x, y);
            add(x, y);
            return true;
        }
#endif
        default:
            return false;
    }
}

// Header controls participate only on screens whose handlers enable them.
static void stopwatchHeaderStops(StickPt* pts, uint8_t& count) {
    const bool modal=s_infoPending || s_confirmPending || (state==AppState::SETTINGS && uiSettingsConfirmRow()!=SettingsRow::NONE);
    const bool menu=state==AppState::CLEAR || state==AppState::LOG || state==AppState::SETTINGS || state==AppState::OUTFIT ||
        state==AppState::RAWSCAN || state==AppState::DETECTION_FILTER || state==AppState::IGNORE_LIST || state==AppState::POWER_SAVER ||
        state==AppState::SECURITY || state==AppState::STATUS_LIGHT || state==AppState::DESK || state==AppState::SENSING || state==AppState::CRYPTID_GUIDE || stopwatchExtraMenu();
    auto header=[&](int x,int y) {
        for(uint8_t i=0;i<count;++i) if(pts[i].x==x && pts[i].y==y) return;
        if(count<STICK_STOPS_MAX) pts[count++]={(int16_t)x,(int16_t)y,0};
    };
    if(!modal && !(state==AppState::CLEAR && (s_fob || s_scanPickerOpen || uiZoneCardWanted()))) {
        if (menu) stopwatchMenuStop(header);
        if(Security::enabled() && !Security::locked() && ((menu && state!=AppState::SENSING) || state==AppState::DIARY || state==AppState::HUNT || state==AppState::DIAGNOSTICS)) header(340,66);
    }
}
