// SquachWatch-CYD -- DAILY RECAP: the last 24 hours by kind, on a card at an
// hour picked in Settings > ALERTS (OFF, the default, or 6 PM to 10 PM).
// The page counts every device of the last 24 clock hours, this boot's from
// the engine and the rest from the kept history (blackbox.h), by kind and by
// the hour it turned up, and says whether anything followed you (trail.h). A
// tap on a kind opens the LOG on that kind (uiLogSetType). By itself once a
// day at most, and only with the clock set; DIARY's TODAY opens it any time.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

namespace DailyRecap {
void        begin();          // after Settings
uint8_t     hour();           // 0 off, else the local hour (18..22)
void        cycleHour();
const char* label();          // "OFF", "9 PM"
// The hour has come and today has not had one. Marks it shown.
bool        due();
}

void uiRecapInit(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now);
void uiRecapTick(TFT_eSPI& t, uint32_t now);
enum class RecapHit : uint8_t { NONE, BACK, KIND, LOG, MORE };
// BACK, a kind (`kind` says which: its LOG), the whole LOG, the next page of
// kinds (uiRecapMore() turns it), or NONE.
RecapHit uiRecapHit(TFT_eSPI& t, int x, int y, DetectionType& kind);
void uiRecapMore();
