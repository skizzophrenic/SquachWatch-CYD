// SquachWatch-CYD — WATCH LIST: the devices you asked to be told about, and
// under them the regulars Squachy has named (see regulars.h).
//
// A tap picks a row; a second tap on it opens what it should tell you about:
// COMES BACK, LEAVES, MOVES CLOSER. The buttons act on the picked one. The
// list itself is watch_list.h.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class WatchListHit : uint8_t { NONE, ROW, PAGE, BACK, HUNT, NAME, REMOVE, WHEN, DONE };

void uiWatchListInit(TFT_eSPI& t);               // keeps the picked row when there still is one
void uiWatchListTick(TFT_eSPI& t, uint32_t now);
// ROW: which row in *row. WHEN: which WHEN_* bit in *row.
WatchListHit uiWatchListHit(TFT_eSPI& t, int x, int y, int* row);
void uiWatchListTap(int row);                    // picks it, or opens the picked one
void uiWatchListPage();                          // the next screenful, round again
void uiWatchListScroll(int delta);
void uiWatchListCloseWhen();                     // back from the three switches to the list
bool uiWatchListInWhen();
int  uiWatchListPicked();                        // a place on WatchList, or -1
