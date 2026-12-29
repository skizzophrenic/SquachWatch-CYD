// DSQWatch — WHILE YOU WERE BUSY, and the proof that it is listening
//
// A catch made while a menu, a hunt or a lent-out radio had the screen used
// to be in the LOG and nowhere else. Two or more of them get this page on the
// way back to the main screen.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include "detection.h"

// Gathers what turned up since `since`, most serious first. How many there are.
uint8_t uiBusyCollect(const DetectionEngine& eng, uint32_t since, uint32_t now);
void    uiBusyTick(TFT_eSPI& t, uint32_t now);
int     uiBusyHit(int x, int y, int w, int h);       // 0 nothing, 1 GOT IT, 2 LOG
// Read: the serious ones that have gone since are settled. One still here
// keeps the card it is owed.
void    uiBusySeen(DetectionEngine& eng);

