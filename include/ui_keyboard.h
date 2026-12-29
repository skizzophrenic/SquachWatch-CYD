// DSQWatch — a line of text, typed on the board.
//
// MY ALERTS' patterns and labels, a watched device's name, and SET CLOCK's
// date. SHIFT and a symbols page hold every printable ASCII mark. It types on
// RELEASE with a jump filter, because a resistive panel's last samples as the
// finger lifts are junk.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class KeyTouch  : uint8_t { DOWN, MOVE, UP };
enum class KeyResult : uint8_t { NONE, OK, BACK };

// `prompt` is the header, `subject` the line beside it. It opens holding
// `initial`, takes at most `maxLen` characters, and OK takes an empty field
// only when `allowEmpty` (an optional label).
void           uiKeyboardInit(TFT_eSPI& t, const char* prompt, const char* subject, const char* initial,
                              uint8_t maxLen, bool allowEmpty);
void           uiKeyboardTick(TFT_eSPI& t, uint32_t now);
// The next tick draws everything, not only what changed. For a caller whose
// buffer does not keep the last frame (the 3.5"'s half-height sprite).
void           uiKeyboardRedrawAll();
void           uiKeyboardTouch(int x, int y, uint32_t now, KeyTouch phase);
KeyResult uiKeyboardResult();
const char*    uiKeyboardText();
void           uiKeyboardClear();
