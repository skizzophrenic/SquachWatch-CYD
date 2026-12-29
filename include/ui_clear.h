// SquachWatch-CYD — "clear" (idle) screen
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiClearInit(TFT_eSPI& t);
// scanMenu: true while the SCAN button's BLE/WIFI picker is open --
// swaps the bottom bar to Theme::ButtonBarMode::SCAN_PICKER. Nothing
// else on this screen changes; the caller (main.cpp) is what actually
// interprets a tap on the relabeled slots differently.
void uiClearTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool scanMenu = false);
// FOB MODE (StickS3): the main screen with no title bar and no buttons.
// Everything else on it carries on as usual.
void uiClearSetFob(bool on);
// Cardputer ADV, EXT screen on: no page, the counts and hotkeys instead.
void uiClearInfoOnly(bool on);

// A board with a battery hands over a function that fills in the percent and
// whether it is on the cable, and returns false while no cell is plugged in.
// Boards without a battery never set one, and their screen does not change.
typedef bool (*BatterySource)(uint8_t& pct, bool& charging);
void uiClearSetBatterySource(BatterySource fn);
// The battery as the board reads it now; false on a board with no reading.
bool uiClearBatteryNow(uint8_t& pct, bool& charging);
// The live log (Settings::seriousLog()): the windows on the home screen.
// True while a gesture that started on a window is theirs.
bool uiTerminalTouch(int x, int y, bool valid, bool justDown, uint32_t now);
// Whether one of its windows is under (x, y): the menu's wide tap box
// gives way to it everywhere but on the menu glyph itself.
bool uiTerminalWindowAt(int x, int y);
// The device the terminal asked to open (its WATCH/HUNT/INFO/IGNORE menu), once.
bool uiTerminalTakeOpen(uint8_t mac[6]);
// The LOG's order without a tap (emulator shots): 0 TIME, 1 KIND, 2 DEVICE, 3 dBm;
// dir 1 is the first tap's order, -1 the flipped one.
void uiTerminalSetSort(uint8_t col, int8_t dir);
// The terminal's cursor stops for the boards without touch (StickS3, Cardputer).
// Boxes, so the cursor can light each one whole.
uint8_t uiTerminalStops(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap);

// The watch/hunt indicator, bottom left. True when a tap landed on it; main.cpp
// opens the watch list, or HUNT when only a hunt is on. Only ever true while a
// watch or a hunt is actually set -- the pill is not drawn otherwise.
bool uiClearWatchPillHit(int x, int y);
