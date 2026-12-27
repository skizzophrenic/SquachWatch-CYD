// SquachWatch-CYD — manual raw BLE/WiFi scanner screen
// What CLEAR's SCAN button opens: one sweep of Bluetooth and then WiFi, on a
// radar, and then a list of what it heard. In SERIOUS MODE it is one or the
// other, from the button's picker, in two plain windows.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiRawScanInit(TFT_eSPI& t, bool isBle);
// Back from a card opened on a result: a clean screen, the scan, the list and
// where it was scrolled all kept.
void uiRawScanResume(TFT_eSPI& t);

// isBle: which radio is listening now, or in SERIOUS MODE which one this scan
// is of. done: the whole sweep is over, both halves of it when there are two.
// leftMs: until then. backOn: say that alerts are on again.
void uiRawScanSetFoot(int px);        // SERIOUS MODE: rows the caller keeps for its own strip
void uiRawScanTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng,
                    bool isBle, bool done, uint32_t leftMs, bool backOn,
                    // false on the second of the 3.5"'s band passes: the same
                    // frame again, so the mascot must not step twice.
                    bool advance = true);
void uiRawScanScroll(int delta);      // for keys: positive = the next row down comes into view

// The finger, once a frame. Pages, drags, the tabs and MAP / LIST are dealt
// with in here; what is left is the caller's to do.
enum class ScanTap : uint8_t { NONE, BACK, SWITCH, AGAIN, OPEN };   // SWITCH: the other radio. OPEN: card is what to open
ScanTap uiRawScanTouch(const DetectionEngine& eng, bool isBle, int w, int h, int x, int y, bool valid, bool down, bool up, uint32_t now, Detection& card);

int     uiRawScanRowAt(int x, int y); // the row there as last drawn, from 0; -1 for none, or while there is no list
uint8_t uiRawScanButtons();           // how many are along the bottom: Theme::computeStrip() has where. The first is BACK
