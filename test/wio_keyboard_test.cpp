#include "ui_wifipass.h"
#include "theme.h"
#include "mesh_ui.h"
#include "settings.h"
#include "test_util.h"
#include <cstring>

// The input path only needs a screen size and the background colour.
namespace Theme {
uint16_t BG, CYAN, VAPOR_PINK, VAPOR_YELLOW, GREEN;
bool large() { return false; }
void bodyFontOn(TFT_eSPI&) {}
void bodyFontOff(TFT_eSPI&) {}
uint16_t blend(uint16_t a, uint16_t, uint16_t) { return a; }
}
namespace MeshUi {
uint16_t face(uint8_t) { return 0; }
void page(TFT_eSPI&, uint32_t, int) {}
void button(TFT_eSPI&, const Rect&, const char*, bool) {}
void key(TFT_eSPI&, int, int, int, int, const char*, bool, uint16_t, uint8_t, int) {}
}
namespace Settings { bool privacyMode() { return false; } }

static void typePastLimit() {
    for (int i = 0; i < 180; ++i) uiWifiPassKey('x', i);
}

int main() {
    TFT_eSPI display(320, 240);
    suite("L2 Pro radio and WiFi touch keyboard");
    uiWifiPassInitText(display, "SEND", "MESHTASTIC", "", 160, false);
    uiWifiPassKey('\n', 0);
    ck("an empty message stays in the editor", uiWifiPassResult() == WifiPassResult::NONE);
    typePastLimit();
    ck("a Meshtastic message accepts 160 characters", strlen(uiWifiPassText()) == 160);
    uiWifiPassTouch(295, 220, 500, WifiPassTouch::DOWN);
    uiWifiPassTouch(295, 220, 550, WifiPassTouch::UP);
    ck("touch OK submits the full message", uiWifiPassResult() == WifiPassResult::OK);
    uiWifiPassInitText(display, "SEND", "MESHCORE", "draft", 120, false);
    typePastLimit();
    ck("a MeshCore group message stops at 120", strlen(uiWifiPassText()) == 120);
    uiWifiPassTouch(24, 11, 600, WifiPassTouch::DOWN);
    ck("Back cancels the draft", uiWifiPassResult() == WifiPassResult::BACK);
    uiWifiPassInitText(display, "EDIT", "CHANNEL KEY", "", 64, true, true);
    typePastLimit();
    ck("all 64 hex digits fit", strlen(uiWifiPassText()) == 64);
    uiWifiPassInit(display, "test");
    ck("opening a WiFi field clears the previous text", *uiWifiPassText() == 0);
    typePastLimit();
    ck("WiFi still stops at 63", strlen(uiWifiPassText()) == 63);
    uiWifiPassClear();
    ck("the buffer clears after use", *uiWifiPassText() == 0);
    return report();
}
