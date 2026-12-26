// SquachWatch-CYD — the BATTERY page: how much, how long, and what uses it
//
// Only on boards that can read their cell (SQW_BATTERY, batt_log.h).
#pragma once
#include "batt_log.h"
#if SQW_BATTERY
#include <TFT_eSPI.h>

void uiBatteryNote(uint32_t now);                    // every pass; keeps its own ten minutes
void uiBatterySetUse(const BattLog::Use& u);         // what the current goes to, as a model has it
void uiBatteryTick(TFT_eSPI& t, uint32_t now);
int  uiBatteryHit(int x, int y, int w, int h);       // 0 nothing, 1 BACK, 2 SAVE MORE
#endif
