// THE FIELD GUIDE: what to do in a jam, from MODE's menu. All of it, words and
// pictures, is one file on the SD card (field_guide.sqb, made by
// handbook/tools/board.py); the board only knows how to read one. No card, or
// no guide on it, and here() is false: the button is not shown.
#pragma once
#ifndef SQW_GUIDE
#define SQW_GUIDE 0
#endif
#if SQW_GUIDE
#include <TFT_eSPI.h>

namespace Guide {
bool here();                                     // the card had a whole one, last time it was looked at
void look();                                     // look at the card again: a few ms
bool open(uint32_t now);                         // to its front page. False: no guide, or no memory to read it with
void close();
bool tick(TFT_eSPI& t, uint32_t now);            // draws what changed, over what it drew before. True: something did
bool touch(bool down, int x, int y, uint32_t now);   // every loop. True: BACK off the front page, or the card is gone
void redraw();                                   // something else has been on the screen
#if !defined(ESP_PLATFORM)
bool jump(uint16_t page, uint8_t menu);          // the emulator's: straight to a screen. False when it would not read
int  pages();
#endif
}
#endif
