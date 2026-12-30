// SquachWatch-CYD — log (list) screen
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

// The LOG on one kind only (DAILY RECAP's rows); uiLogInit() without
// back clears it.
void uiLogSetType(DetectionType t);
void uiLogInit(TFT_eSPI& t, bool back = false);   // back: from a row's card, the list where it was
void uiLogLeave();                   // from loop() whenever the LOG is not up: lets its index go
void uiLogTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);
void uiLogScroll(int delta);          // for keys: positive = the next row down comes into view

// One row of the list and how many there are, by a number of its own: the
// engine's ring first, newest first, then the black box, which is where the
// board's older sightings live. The screen shows them in another order, and
// only some of them when one of its top buttons is on. A row read from flash
// is carried in a buffer of this screen's, so the pointer is good until the
// next call -- draw it or copy it, do not keep it.
const Detection* uiLogRow(const DetectionEngine& eng, int idx);
uint16_t         uiLogRowCount(const DetectionEngine& eng);

// The place in the list of the row at (x,y), from 0, as last drawn; -1 for
// none. Not the number above: for the keys' cursor.
int uiLogRowAt(int x, int y);

// The finger, once a frame. Turning pages, dragging and the four buttons on
// top are dealt with in here; what is left is the caller's to do.
enum class LogTap : uint8_t { NONE, BACK, CLEAR, OPEN };   // OPEN: row says which
LogTap uiLogTouch(const DetectionEngine& eng, int w, int h, int x, int y, bool valid, bool down, bool up, uint32_t now, int& row);

uint8_t uiLogButtons();               // how many are along the bottom: Theme::computeStrip() has where
void    uiLogArmClear(bool on);       // CLR reads SURE? while it is
