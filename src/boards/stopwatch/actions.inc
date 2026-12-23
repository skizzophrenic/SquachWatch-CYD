// Included by main.cpp for access to its private navigation state.
static bool stopwatchBackOverride() {
    if (state==AppState::CLEAR && !s_scanPickerOpen) return true;
    if(state==AppState::SENSING) {enterSettings();return true;}
    if ((state==AppState::DIARY || state==AppState::OUTFIT || state==AppState::OUTFIT_UNLOCK) && s_watchParent==AppState::SETTINGS) {
        enterSettings(); return true;
    }
    return false;
}

// Translate picture taps once. A rim action must not also tap the next screen.
static void stopwatchSignalTouch(TouchPoint& tp,bool& justDown,bool& swallow,uint32_t now) {
    using WatchMedia::SignalAction;
    const auto action=WatchMedia::signalPoint(tp.x,tp.y,uiSignalRemoteUp());
    if(action==SignalAction::Picture) return;
    tp.valid=false;
    if(!justDown) return;
    justDown=false;
    if(action==SignalAction::Ignore) return;
    lastTouch=now;
    s_stickPtsAt=0;
    swallow=true;
    switch(action) {
        case SignalAction::Back:
            if(uiSignalRemoteUp()) uiSignalRemoteBack();
            else { Settings::signalActive(false); enterClear(); }
            break;
        case SignalAction::Remote: uiSignalOpenRemote(now); break;
        case SignalAction::Menu: s_settingsFromSignal=true; enterSettings(); break;
        case SignalAction::Mode:
            if(Serial && Serial.availableForWrite()>48) Serial.println("[watch-touch] MODE on Signal");
            showToTerminal();
            break;
        default: break;
    }
}

// True stops the main loop after a power-off request.
static bool stopwatchUpdate() {
    if(state!=AppState::SIGNAL) WatchMedia::signalRelease();
    StopWatch::update();
    const auto wifiState=OtaWifi::state(); const auto bleState=OtaBle::state();
    const bool installing=wifiState==OtaWifi::State::DOWNLOADING || wifiState==OtaWifi::State::VERIFYING || wifiState==OtaWifi::State::DONE ||
        bleState==OtaBle::State::RECEIVING || bleState==OtaBle::State::VERIFYING || bleState==OtaBle::State::DONE;
    bool dimmed=s_screenDimmed;
#if defined(SENSE_CYD_APP)
    dimmed=dimmed || s_senseDark;
#endif
    uint8_t actions = 0;
    // Consume edges in timestamp order. Leave subsequent gestures queued
    // until the current action has been dispatched to its screen.
    bool changed;
    do {
        bool l, r;
        uint32_t at;
        changed = StopWatch::buttonSample(l, r, at);
        if ((l && !s_watchInput.left.down) || (r && !s_watchInput.right.down)) lastTouch=millis();
        actions = s_watchInput.tick(l,r,at,dimmed,installing || state==AppState::BOOT || s_chargeMode);
    } while (changed && !actions);
    if(actions&StopWatchInput::WAKE) {
        s_screenDimmed=false;
#if defined(SENSE_CYD_APP)
        senseWake();
#endif
        applyBrightness();
    }
    if(installing) {s_watchActions=0;s_stickHoldUntil=0;s_stickDrag=0;}
    else s_watchActions|=actions & (StopWatchInput::BACK|StopWatchInput::HOME|StopWatchInput::NEXT|StopWatchInput::SELECT);
    if(actions & StopWatchInput::POWER_OFF) {
        s_watchActions=0;s_stickHoldUntil=0;s_stickDrag=0;
        StopWatch::powerOff();
        return true;
    }
    if((actions & StopWatchInput::MENU) && !Security::locked() &&
       state!=AppState::LOCKED && state!=AppState::PIN_ENTRY &&
       wifiState==OtaWifi::State::OFF && bleState==OtaBle::State::OFF) {
        s_watchActions=0;s_stickHoldUntil=0;s_stickDrag=0;
        s_infoPending=false;s_scanPickerOpen=false;
        if(onRawScanScreen()) engine.stopRawScan();
        if(state==AppState::DESK) s_backToDesk=true;
        enterSettings();
        uiSettingsOpenPage(SettingsPage::MAIN);
    }
    if(actions & (StopWatchInput::BACK|StopWatchInput::SELECT)) lastTouch=millis()-TOUCH_DEBOUNCE_MS-1;
    return false;
}
