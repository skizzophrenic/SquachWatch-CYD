// DSQWatch — WATCH LIST: the devices you asked to be told about, and
// under them the regulars Squachy has named (see regulars.h).
//
// A tap on one opens its own page: how it stands, its last two weeks, what to
// be told about (COMES BACK, LEAVES, MOVES CLOSER), and HUNT, NAME and REMOVE.
// The list itself is watch_list.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class WatchListHit : uint8_t { NONE, ROW, PAGE, BACK, HUNT, NAME, REMOVE, WHEN, DONE };

void uiWatchListInit(TFT_eSPI& t);               // the list, where it was left
void uiWatchListTick(TFT_eSPI& t, uint32_t now);
// ROW: which row in *row. WHEN: which WHEN_* bit in *row.
WatchListHit uiWatchListHit(TFT_eSPI& t, int x, int y, int* row);
void uiWatchListTap(int row);                    // opens its page
void uiWatchListPage(TFT_eSPI& t);               // the next screenful, round again
void uiWatchListScroll(int delta);
void uiWatchListCloseWhen();                     // back from its page to the list
bool uiWatchListInWhen();
int  uiWatchListPicked();                        // the open one's place on WatchList, or -1
