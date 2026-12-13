// Included by main.cpp for access to its private navigation state.
static StopWatchInput::Controller s_watchInput;
static uint8_t s_watchActions = 0;
static bool s_senseWifiPicker=false;
static bool stopwatchExtraMenu() {
    return state==AppState::WIFI_NETS || state==AppState::WIFI_ADD || state==AppState::MY_ALERTS ||
        state==AppState::BINGO || state==AppState::DEX ||
        (state==AppState::UPDATE && OtaWifi::state()==OtaWifi::State::OFF &&
         OtaBle::state()==OtaBle::State::OFF && !OtaCore::restartPending());
}
static uint16_t s_watchContext=0xffff;
static uint16_t stopwatchContext() {
    uint16_t sub = state == AppState::SETTINGS ? (uint16_t)uiSettingsCurrentPage() : 0;
    if(state==AppState::DEX && uiDexCardOpen()) sub=1;
    if (s_infoPending) sub += 8;
    if (s_confirmPending || (state == AppState::SETTINGS && uiSettingsConfirmRow()!=SettingsRow::NONE)) sub += 16;
    if (state == AppState::CLEAR && s_scanPickerOpen) sub += 32;
    return (uint16_t)state * 64 + sub;
}
static bool stopwatchBackOverride();
static SmallKeys smallKeysRead() {
    const uint8_t a=s_watchActions; s_watchActions=0;
    SmallKeys k={}; k.next=a&StopWatchInput::NEXT; k.select=a&StopWatchInput::SELECT;
    k.back=a&StopWatchInput::BACK; k.home=a&StopWatchInput::HOME;
    if(k.back && stopwatchBackOverride()) k.back=false;
    return k;
}
