// DSQWatch -- the look of the main screens: an instrument's.
//
// The startup, home, alert, HUNT, LOG and MORE INFO screens are drawn
// here. Every other screen has its own layout and takes the plain colours, the
// plain buttons and an empty backdrop from theme.cpp. These are pictures over
// the touch code, no more.
//
// Everything here is drawn in colours an 8-bit frame holds exactly.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include "state.h"
#include "settings.h"
#include "alert_skin.h"
#include "info_card.h"
class TFT_eSPI;
class DetectionEngine;

namespace Serious {
struct Box { int x, y, w, h; };
struct Hunt { const char* label; bool swap; int swapRssi; bool caught; Box back, stop; };
void palette();                              // Theme's colours, the instrument's
void button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed);
void boot(TFT_eSPI& t, uint32_t now, uint32_t startedAt);
void home(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const uint8_t* air, uint8_t head, int top, int bottom);
void alert(TFT_eSPI& t, const AlertSkin::Card& c, const Detection& d, const Box* btn, const Box* chips, Box queue);
void hunt(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const Hunt& h, int top, int bottom);
void logRow(TFT_eSPI& t, const Detection& d, int y, int h, int w);
uint8_t info(TFT_eSPI& t, const InfoCard::Card& c, uint8_t page, Box out[3]);   // MORE INFO; returns its pages
void logEmpty(TFT_eSPI& t, int top, int bottom);
void tour(TFT_eSPI& t);                      // the page after the first boot: where everything is
bool tourHit(int x, int y);                  // on its START, while it is the page last drawn
}
