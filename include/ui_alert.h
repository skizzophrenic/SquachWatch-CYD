// DSQWatch — the full-screen ALERT card.
//
// What it is, how near and which way it is going, the last minute of signal,
// where to look for it and what to do about it; or, for something that came
// along with you, the way it took. Five buttons: RING (or HUNT), WATCH,
// SNOOZE, IGNORE, INFO. It is drawn by ui_serious.cpp from the plain data in
// alert_skin.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "state.h"

class DetectionEngine;

void uiAlertInit(TFT_eSPI& t, const Detection& d);
// The first of this type this board has ever caught: the card says so.
void uiAlertSetFirst(bool first);
// This alert is a spam flood's one announcement (see spam_watch.h): the
// title says SPAM FLOOD.
void uiAlertSetSpam(bool spam);
// How many catches wait behind this card (the +N MORE chip). 0 hides it.
// BACK TO SCAN, NEXT: MY KEYS: the queue button's place when nothing is in
// the queue. A tap on it closes the card, like any other. "" for none.
void uiAlertSetChip(const char* s);
void uiAlertSetQueue(uint8_t n);
// A watched device's news: what happened ("IT IS BACK") in place of the
// verdict, and its name on the list. Clears with the next uiAlertInit().
void uiAlertSetWatchNews(const char* word, const char* name);
// WATCH is held down while this device is the watched one.
void uiAlertSetWatching(bool on);
// SNOOZE was tapped: the four time chips are up over the facts until one is
// picked or the card is tapped elsewhere.
// IGNORE was tapped: a panel over the card says so and offers UNDO.
void uiAlertSetIgnored(bool on);
bool uiAlertIgnoredUp();
bool uiAlertHitUndo(int x, int y, int w, int h);
void uiAlertSetSnoozePicking(bool on);
bool uiAlertSnoozePicking();
// eng: the live row is re-read from it each frame, so the ladder and the
// trail move while the card is up.
void uiAlertTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng,
                 bool infoPending, const char* infoTypeName, const char* infoText);
bool uiAlertTouched();   // any touch since uiAlertInit
void uiAlertNoteTouch();

// The five buttons along the bottom.
bool uiAlertHitMoreInfo(int x, int y, int screenW, int screenH);
bool uiAlertHitHunt(int x, int y, int screenW, int screenH);
bool uiAlertHitWatch(int x, int y, int screenW, int screenH);
bool uiAlertHitSnooze(int x, int y, int screenW, int screenH);
bool uiAlertHitIgnore(int x, int y, int screenW, int screenH);
// The +N MORE chip, when a queue is showing.
bool uiAlertHitQueue(int x, int y, int screenW, int screenH);
// While the snooze chips are up: which one (0..3) a tap landed on, or -1.
int  uiAlertHitSnoozeChip(int x, int y, int screenW, int screenH);
