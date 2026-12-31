// SquachWatch-CYD — the on-screen keyboard, the one every screen types on.
//
// Two screens open it: ui_phone.cpp for a name and a SquachMesh message, and
// ui_wifipass.cpp for a password, a label, or anything else in two cases. They
// own the text; this draws the board over the whole screen, takes the touches,
// and edits the text in place. What a press means is worked out in qwerty.cpp.
//
// Top to bottom: BACK, the text, and one more button; the guesses (or what is
// being asked for, when there is nothing to guess); and the keys, which get
// every row that is left. It types on RELEASE, so a finger can slide to the
// key it wanted, with a bubble over it saying which one that is.
//
// Only what changed is drawn again. The update page has no frame buffer to
// spare while a password is typed, so there a full repaint would be a flash on
// every key; everywhere else it keeps the loop quick enough never to miss one.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "qwerty.h"

struct KeysJob {
    char*        buf   = nullptr;       // the text, ended with a zero, room for max + 1
    uint8_t      max   = 0;
    Qwerty::Kind kind  = Qwerty::Kind::TEXT;
    bool         words = false;         // lean toward words, and offer them
    bool         secret = false;        // stars, and a SHOW button
    bool         empty = false;         // OK takes nothing at all
    bool         pad   = false;         // a button to the payphone's keypad
    const char*  ask   = "";            // what is wanted: PASSWORD FOR
    const char*  sub   = "";            // and for what
};

enum class KeysTouch : uint8_t { DOWN, MOVE, UP };
enum class KeysHit   : uint8_t { NONE, OK, BACK, PAD, SHUFFLE };

void    uiKeysOpen(const KeysJob& job, int w, int h);
// `ghost` stands dimmed in an empty field; `say` takes the field over.
void    uiKeysTick(TFT_eSPI& t, uint32_t now, const char* ghost = nullptr, const char* say = nullptr);
KeysHit uiKeysTouch(int x, int y, uint32_t now, KeysTouch phase);
// A character from a real keyboard: '\b' deletes, '\n' is OK, a tab is SHOW.
KeysHit uiKeysKey(char c, uint32_t now);
// The next tick draws everything: for a buffer that did not keep the last frame.
void    uiKeysRedraw();
bool    uiKeysBack(int16_t& x, int16_t& y, int16_t& w, int16_t& h);
