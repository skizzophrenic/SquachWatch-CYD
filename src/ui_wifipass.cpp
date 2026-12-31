// SquachWatch-CYD — a WiFi password, and anything else in two cases. The
// keyboard is ui_keys.cpp's. See include/ui_wifipass.h.
#include "ui_wifipass.h"
#include "ui_keys.h"
#include "theme.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

namespace {

// macOS's <limits.h> defines PASS_MAX as a macro (the legacy getpass()
// limit), which the emulator build there trips over. Nothing here wants
// that one.
#ifdef PASS_MAX
#undef PASS_MAX
#endif
const uint8_t PASS_MAX = 63;          // the WPA2 limit
#if defined(WIO_TRACKER_L2_PRO)
constexpr uint8_t TEXT_MAX = 160;     // longest Meshtastic message
#else
constexpr uint8_t TEXT_MAX = PASS_MAX;
#endif

char s_ssid[33] = "";
char s_buf[TEXT_MAX + 1] = "";
WifiPassResult s_result = WifiPassResult::NONE;

void open(TFT_eSPI& t, const char* prompt, const char* subject, const char* initial, uint8_t most, bool empty, bool secret, bool words) {
    snprintf(s_ssid, sizeof s_ssid, "%s", subject ? subject : "");
    uiWifiPassClear();
    if (initial) snprintf(s_buf, (size_t)most + 1, "%s", initial);
    s_result = WifiPassResult::NONE;
    KeysJob j;
    j.buf = s_buf; j.max = most;
    j.words = words; j.secret = secret; j.empty = empty;
    j.ask = prompt; j.sub = s_ssid;
    uiKeysOpen(j, t.width(), t.height());
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void take(KeysHit h) {
    if (h == KeysHit::OK)   s_result = WifiPassResult::OK;
    if (h == KeysHit::BACK) s_result = WifiPassResult::BACK;
}

}  // namespace

void uiWifiPassInit(TFT_eSPI& t, const char* ssid) { open(t, "PASSWORD FOR", ssid, nullptr, PASS_MAX, false, true, false); }

void uiWifiPassInitText(TFT_eSPI& t, const char* prompt, const char* subject, const char* initial,
                        uint8_t maxLen, bool allowEmpty, bool secret, bool words) {
    open(t, prompt ? prompt : "", subject, initial, maxLen && maxLen < TEXT_MAX ? maxLen : TEXT_MAX, allowEmpty, secret, words && !secret);
}

void uiWifiPassTick(TFT_eSPI& t, uint32_t now) { uiKeysTick(t, now); }
void uiWifiPassRedrawAll()                     { uiKeysRedraw(); }
void uiWifiPassKey(char c, uint32_t now)       { take(uiKeysKey(c, now)); }
void uiWifiPassTouch(int x, int y, uint32_t now, WifiPassTouch phase) { take(uiKeysTouch(x, y, now, (KeysTouch)phase)); }

WifiPassResult uiWifiPassResult() { return s_result; }
const char*    uiWifiPassText()   { return s_buf; }
const char*    uiWifiPassSsid()   { return s_ssid; }
void           uiWifiPassClear()  { memset(s_buf, 0, sizeof s_buf); }

// BACK's rectangle, for the boards that aim a cursor or use ESC.
bool uiWifiPassBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) { return uiKeysBack(x, y, w, h); }
