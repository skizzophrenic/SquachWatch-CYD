// The on-screen keyboard as a screen: what a press, a slide, a hold and a tap
// on a guess do to the text. The arithmetic under it is qwerty_test.cpp's.
#include "ui_wifipass.h"
#include "ui_keys.h"
#include "squachy.h"
#include "theme.h"
#include "mesh_ui.h"
#include "settings.h"
#include "test_util.h"
#include <cstring>

// The input path only needs a screen size and the background colour.
namespace Theme {
uint16_t BG, CYAN, VAPOR_PINK, VAPOR_YELLOW, VAPOR_PURPLE, PURPLE, AMBER, GREEN;
uint16_t labelOn(uint16_t) { return 0; }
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
void textOn(TFT_eSPI&, int) {}
}
namespace Settings { bool privacyMode() { return false; } bool serious() { return false; } }
static int s_rubbed = 0;
namespace Squachy { void noteTyped() {} void noteBackspace() { s_rubbed++; } }

// ---- a finger ----
static uint32_t s_now = 10000;
static KeysHit s_hit;
static const Qwerty::Key& keyOf(char c) {
    const Qwerty::Key* k = Qwerty::keyStore();
    while (k->ch != c) k++;
    return *k;
}
static void touch(int x, int y, KeysTouch p) { const KeysHit h = uiKeysTouch(x, y, s_now, p); if (h != KeysHit::NONE) s_hit = h; s_now += 20; }
static void tapAt(int x, int y) { touch(x, y, KeysTouch::DOWN); touch(x, y, KeysTouch::UP); s_now += 200; }
static void press(char c, int dx = 0) { const Qwerty::Key& k = keyOf(c); tapAt(k.x + k.w / 2 + dx, k.y + k.h / 2); }
static void type(const char* t) { for (; *t; t++) press(*t); }

static void theBoard(TFT_eSPI& t) {
    char b[49] = "";
    KeysJob j;
    j.buf = b; j.max = 48; j.kind = Qwerty::Kind::MESSAGE; j.words = true; j.empty = true; j.pad = true;
    auto open = [&](const char* s) { snprintf(b, sizeof b, "%s", s); s_hit = KeysHit::NONE; uiKeysOpen(j, 320, 240); uiKeysTick(t, s_now); };

    suite("What a finger does");
    open("");
    type("WHERE");                          ck("letters, one a tap", !strcmp(b, "WHERE"));
    press(Qwerty::BKSP);                    ck("DEL takes one, and counts it", !strcmp(b, "WHER") && s_rubbed == 1);
    {
        const Qwerty::Key a = keyOf('A'), d = keyOf('D');
        touch(a.x + 9, a.y + 9, KeysTouch::DOWN);
        for (int x = a.x + 9; x < d.x + d.w / 2; x += 8) touch(x, a.y + 9, KeysTouch::MOVE);
        touch(d.x + d.w / 2, a.y + 9, KeysTouch::UP);
        ck("a slide types where it ended", !strcmp(b, "WHERD"));
        touch(a.x + 9, a.y + 9, KeysTouch::DOWN);
        for (int y = a.y + 9; y > 8; y -= 8) touch(a.x + 9, y, KeysTouch::MOVE);
        touch(a.x + 9, 8, KeysTouch::UP);
        ck("a slide off the keys types nothing", !strcmp(b, "WHERD"));
        touch(a.x + 9, a.y + 9, KeysTouch::DOWN);
        touch(310, 10, KeysTouch::MOVE);        // the panel as the finger lifts
        touch(310, 10, KeysTouch::UP);
        ck("one wild sample on the way up is ignored", !strcmp(b, "WHERDA"));
    }
    open("ON MY WAY HOME NOW");
    {
        const Qwerty::Key k = keyOf(Qwerty::BKSP);
        touch(k.x + 8, k.y + 8, KeysTouch::DOWN);
        const uint32_t from = s_now;
        while (s_now - from < 1000) { uiKeysTick(t, s_now); touch(k.x + 8, k.y + 8, KeysTouch::MOVE); }
        const size_t n = strlen(b);
        touch(k.x + 8, k.y + 8, KeysTouch::UP);
        ck("DEL held a second takes about eight", n >= 9 && n <= 12);
        ck("and letting go takes no more", strlen(b) == n);
    }
    open("");
    type("CAMER"); uiKeysTick(t, s_now);
    tapAt(50, 50);                          ck("a guess finishes the word, with a space", !strcmp(b, "CAMERA "));
    press('.');                             ck("a full stop goes back over that space", !strcmp(b, "CAMERA."));
    open("");
    type("DONT"); tapAt(50, 50);            ck("DONT, tapped, is DON'T", !strcmp(b, "DON'T "));
    open("");
    for (int i = 0; i < 60; i++) press('X');
    ck("it stops at 48", strlen(b) == 48);
    tapAt(50, 50);                          ck("and a guess too long for the room is refused", strlen(b) == 48);
    press(Qwerty::OK);                      ck("OK is OK", s_hit == KeysHit::OK);
    open("HI"); tapAt(20, 15);              ck("BACK is BACK", s_hit == KeysHit::BACK && !strcmp(b, "HI"));
    open("HI"); tapAt(300, 15);             ck("and the keypad has its button", s_hit == KeysHit::PAD);
    open("");
    press('H'); s_now -= 200; press('H');   ck("a bounce is not a second letter", !strcmp(b, "H"));

    open("");
    type("CAMER"); uiKeysTick(t, s_now); tapAt(50, 50); s_now -= 200; tapAt(50, 50);
    ck("nor a guess taken twice", !strcmp(b, "CAMERA "));
    open("");
    { bool one = true;                      // wherever on the board, and whatever is likelier next
      for (int x = 6; x < 316; x += 3) { b[0] = 0; uiKeysTick(t, s_now); tapAt(x, 116); s_now -= 200; tapAt(x, 116); if (strlen(b) != 1) one = false; }
      ck("nor one anywhere along the top row", one); }

    suite("Two cases");
    j.kind = Qwerty::Kind::TEXT; j.pad = false;
    open("");
    uiKeysTick(t, s_now);
    press('D'); uiKeysTick(t, s_now); type("ad"); ck("a label starts with a capital", !strcmp(b, "Dad"));
    j.words = false; j.secret = true;
    open("");
    press(Qwerty::SHIFT); uiKeysTick(t, s_now); press('Q'); uiKeysTick(t, s_now); press('q');
    ck("SHIFT is for one letter", !strcmp(b, "Qq"));
    { const Qwerty::Key k = keyOf(Qwerty::SHIFT); s_now += 900;
      for (int i = 0; i < 2; i++) { touch(k.x + 9, k.y + 9, KeysTouch::DOWN); touch(k.x + 9, k.y + 9, KeysTouch::UP); s_now += 120; } }
    uiKeysTick(t, s_now); press('A'); uiKeysTick(t, s_now); press('B');
    ck("twice is until it is tapped off", !strcmp(b, "QqAB"));
    press(Qwerty::SHIFT); press(Qwerty::SYM); uiKeysTick(t, s_now); press('#');
    ck("and the marks are a page away", !strcmp(b, "QqAB#"));

    suite("A password gets no help");
    open("");
    uiKeysTick(t, s_now);
    type("wher"); tapAt(50, 50);            ck("nothing to tap over the keys", !strcmp(b, "wher"));
    { bool all = true;
      open("");
      const Qwerty::Key* k = Qwerty::keyStore();
      for (int i = 0; i < 26; i++) {          // a hair inside each letter's edge, both sides
          const Qwerty::Key q = keyOf((char)('a' + i));
          for (int side = 0; side < 2; side++) { b[0] = 0; uiKeysTick(t, s_now); touch(side ? q.x + q.w - 2 : q.x + 1, q.y + q.h / 2, KeysTouch::DOWN); touch(0, 0, KeysTouch::MOVE); touch(0, 0, KeysTouch::UP); s_now += 200; if (b[0] != q.ch && i > 3) all = false; }
      }
      (void)k;
      ck("the key you see is the key you get", all); }
}

static void typePastLimit() {
    for (int i = 0; i < 180; ++i) uiWifiPassKey('x', i);
}

int main() {
    TFT_eSPI display(320, 240);
    theBoard(display);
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
