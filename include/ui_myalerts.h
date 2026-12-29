// DSQWatch -- MY ALERTS, from Settings: the owner's own WiFi names.
//
// Lists the patterns (see my_alerts.h) with their labels. ADD types a
// pattern and then a label on the text keyboard, LABEL changes the
// selected one's label, REMOVE drops it. main.cpp routes the keyboard's
// result back here.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class MyAlertsHit : uint8_t { NONE, ROW, ADD, LABEL, REMOVE, BACK, MORE };

void        uiMyAlertsInit(TFT_eSPI& t);
void        uiMyAlertsTick(TFT_eSPI& t, uint32_t now);
// The slot (not the row) comes back in *slot for ROW.
MyAlertsHit uiMyAlertsHit(TFT_eSPI& t, int x, int y, int* slot);
void        uiMyAlertsSelect(int slot);   // -1 clears the highlight
int         uiMyAlertsSelected();
void        uiMyAlertsScroll(int delta);  // positive = down the list
void        uiMyAlertsMore(TFT_eSPI& t);  // the next page, and round to the first
