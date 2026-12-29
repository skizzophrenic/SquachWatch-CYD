// DSQWatch — ignored-devices screen, reached via Settings'
// "IGNORED DEVICES" row. A flat scrollable list, one row per muted MAC,
// each with a REMOVE hit zone on the right. Same row-list shape as the
// detection filter, which is the closest existing sibling: a list of
// things you turn off, one tap per row.
//
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "state.h"

void uiIgnoreListInit(TFT_eSPI& t);
void uiIgnoreListTick(TFT_eSPI& t, uint32_t now);
void uiIgnoreListScroll(int delta);   // positive = scroll down

void uiIgnoreListMore(TFT_eSPI& t);   // the next page, and round to the first

// Only a row's button answers for the row: the rest of it does nothing, so a
// stray tap cannot quietly bring back a device you muted on purpose.
enum class IgnoreHit : uint8_t { NONE, ROW, MORE, BACK };
IgnoreHit uiIgnoreListHit(TFT_eSPI& t, int x, int y, int* row);
