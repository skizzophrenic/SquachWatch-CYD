// SquachWatch-CYD — desk mode
//
// The board as the thing beside the keyboard: the time, large; the date;
// and a focus timer (25 minutes on, 5 off) that the light on the back marks.
// Detection keeps running behind it and an alert still takes the screen;
// this is a place to leave the board, not a mode that switches anything off.
//
// Reached from Settings' DESK MODE row. The power saver does not dim this
// screen: a clock that goes dark is a clock that is not there.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiDeskInit(TFT_eSPI& t);
void uiDeskTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);

// The two buttons at the bottom: the timer (FOCUS / the count / BREAK) and
// BACK. Returns true when the tap did something.
bool uiDeskHitTimer(int x, int y, int screenW, int screenH);
// Where a cursor should stop, for the boards with no touch panel.
uint8_t uiDeskStops(int screenW, int screenH, uint32_t now, int16_t* xs, int16_t* ys, uint8_t cap);
bool uiDeskHitBack(int x, int y, int screenW, int screenH);
// The gear at the bottom left: the DESK MODE page in Settings.
bool uiDeskHitSettings(int x, int y, int screenW, int screenH);
void uiDeskTapTimer(uint32_t now);
// Every pass, on every screen: 1 as a focus block ends, 2 as a break does.
uint8_t uiDeskTimerTick(uint32_t now);

// A detection while the desk is up: a small card beside the clock for a
// few seconds instead of the full-screen ALERT, so the clock stays a clock.
// Tapping the card opens the full card. main.cpp feeds these the same way
// CLEAR decides to alert, and lights the LED in the type's colour while
// the card is up.
void             uiDeskAlert(const Detection& d, uint32_t now);
bool             uiDeskAlertUp(uint32_t now);
const Detection* uiDeskAlertDetection();
bool             uiDeskAlertSerious(uint32_t now);              // a card must_hear.h ranks is up
void             uiDeskSetWaiting(uint8_t n, DetectionType next); // serious ones behind it
bool             uiDeskHitNext(int x, int y, uint32_t now);     // the line that says so
void             uiDeskAlertDone();                             // the card's time is up now
bool             uiDeskHitAlert(int x, int y, uint32_t now);

// True for a few seconds after a focus block ends: main.cpp lights the LED
// green off this, the same way HUNT's CAUGHT does.
bool uiDeskChime(uint32_t now);
