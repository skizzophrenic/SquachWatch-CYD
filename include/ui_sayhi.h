// SquachWatch-CYD — the SAY HI page: what to say, then who it is saying it to.
// The sending is say_hi.h's.
#pragma once
#include "say_hi.h"
#include <TFT_eSPI.h>

enum class SayHiHit : uint8_t { NONE, BACK, STOP, MORE, TYPE, LINE };   // LINE + i for the i-th

void     uiSayHiOpen();                       // at the choice of lines
void     uiSayHiTick(TFT_eSPI& t, uint32_t now);
SayHiHit uiSayHiHit(int x, int y, int w, int h);
void     uiSayHiTook(SayHiHit hit);           // STOP and MORE turn the page themselves
