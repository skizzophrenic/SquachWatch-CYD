// Included by main.cpp for access to its private navigation state.
static bool stopwatchBackOverride() {
    if (state==AppState::CLEAR && !s_scanPickerOpen) return true;
    if(state==AppState::SENSING) {enterSettings();return true;}
    if ((state==AppState::DIARY || state==AppState::OUTFIT || state==AppState::OUTFIT_UNLOCK) && s_watchParent==AppState::SETTINGS) {
        enterSettings(); return true;
    }
    return false;
}

// True stops the main loop after a power-off request.
static bool stopwatchUpdate() {
    StopWatch::update();
    const auto wifiState=OtaWifi::state(); const auto bleState=OtaBle::state();
    const bool installing=wifiState==OtaWifi::State::DOWNLOADING || wifiState==OtaWifi::State::VERIFYING || wifiState==OtaWifi::State::DONE ||
        bleState==OtaBle::State::RECEIVING || bleState==OtaBle::State::VERIFYING || bleState==OtaBle::State::DONE;
    bool dimmed=s_screenDimmed;
#if defined(SENSE_CYD_APP)
    dimmed=dimmed || s_senseDark;
#endif
    const bool l=StopWatch::buttonADown(), r=StopWatch::buttonBDown();
    const bool began=(l&&!s_watchInput.left.down)||(r&&!s_watchInput.right.down);
    const uint8_t actions=s_watchInput.tick(l,r,millis(),dimmed,installing || state==AppState::BOOT || s_chargeMode);
    if(began) lastTouch=millis();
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
        s_infoPending=false;s_confirmPending=false;s_scanPickerOpen=false;
        if(onRawScanScreen()) engine.stopRawScan();
        if(state==AppState::DESK) s_backToDesk=true;
        enterSettings();
        uiSettingsOpenPage(SettingsPage::MAIN);
    }
    if(actions & (StopWatchInput::BACK|StopWatchInput::SELECT)) lastTouch=millis()-TOUCH_DEBOUNCE_MS-1;
    return false;
}
