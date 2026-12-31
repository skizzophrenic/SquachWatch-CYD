// SquachWatch-CYD -- SERIOUS MODE: the same detector with nobody in it.
//
// One switch for the whole board. It quiets everything TERMINAL MODE quiets
// (Settings::boringMode() is true while it is on) and then replaces the
// startup, home, alert, HUNT and LOG screens with an instrument's. Every
// other screen keeps its layout and takes the plain colours, the plain
// buttons and an empty backdrop from theme.cpp. No detection, alert or
// setting behaves differently: these are pictures over the same touch code.
//
// Everything here is drawn in colours an 8-bit frame holds exactly.
// -DSQW_SERIOUS=0 builds a firmware without any of it.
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
struct Hunt { const char* label; bool redacted, swap; int swapRssi; bool caught; Box back, stop; };
void palette();                              // Theme's colours, the instrument's
void button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed);
void boot(TFT_eSPI& t, uint32_t now, uint32_t startedAt);
void home(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const uint8_t* air, uint8_t head, int top, int bottom);
void logTop(TFT_eSPI& t, const DetectionEngine& eng, int top);   // the live log's title: how many are here, or following
void logColors(uint16_t out[9]);             // TERMINAL MODE's nine (TmTheme's order), in these
void alert(TFT_eSPI& t, const AlertSkin::Card& c, const Detection& d, const Box* btn, const Box* chips, Box queue);
void hunt(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const Hunt& h, int top, int bottom);
void logRow(TFT_eSPI& t, const Detection& d, int y, int h, int w);
uint8_t info(TFT_eSPI& t, const InfoCard::Card& c, uint8_t page, Box out[3]);   // MORE INFO; returns its pages
void desk(TFT_eSPI& t, const DetectionEngine& eng, int32_t leftMs, bool resting, int bottom);   // leftMs < 0: no timer running
void logEmpty(TFT_eSPI& t, int top, int bottom);
void ask(TFT_eSPI& t, uint32_t now);         // first boot: Squachy, or just the tool
int  askHit(int x, int y, int w, int h);     // 0 Squachy, 1 serious, -1 neither
void tour(TFT_eSPI& t);                      // the page after SERIOUS is picked for the first time: where everything is
bool tourHit(int x, int y);                  // on its START, while it is the page last drawn
uint16_t look(uint16_t c);                   // a colour as the picked look shows it
void plain(bool on);                         // every colour as it is, for CHECK COLORS; the pushers want relook() after
}
