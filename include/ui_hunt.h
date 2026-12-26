// SquachWatch-CYD — HUNT MODE: how strong the hunted target is, right now
// (DetectionEngine::huntMeter, hunt_meter.h). No magnetometer on this
// hardware, so this deliberately isn't a self-orienting compass -- it's
// a strength meter you sweep by hand/body the way real fox-hunting
// works with a plain omnidirectional receiver: rotate to find where
// the signal fades, walk toward where it doesn't.
#pragma once
#include <TFT_eSPI.h>
#include "detection.h"

void uiHuntInit(TFT_eSPI& t);
// `advance` is false on the second of the 3.5"'s two band passes -- the
// same frame drawn again -- so anything that steps by the call rather
// than by the clock must sit still for it. Other boards draw once.
void uiHuntTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance = true);
// What each button does. Which ones there are depends on what the screen is
// showing: the gauge, the "it changed its ID?" question, or the ending.
enum class HuntAct : uint8_t {
    NONE,
    BACK,       // leaves with the hunt still running; ends the turn if one is under way
    TICK,       // the tick's switch, on boards with a speaker (or, on the watch, a motor)
    TURN,       // starts a turn on the spot, or calls it off
    STOP,       // ends the hunt outright (DetectionEngine::clearHunt) and leaves
    RING,       // the ending, for a tracker this board can ask to beep
    AGAIN,      // ...back to the gauge, the clock started over
    DONE,       // ...as STOP
    NO, YES,    // the question's answers
    OPEN,       // the card of a serious catch made during the hunt
};
struct HuntBtn { HuntAct act; int16_t x, y, w, h; };
uint8_t uiHuntButtons(int w, int h, HuntBtn out[5]);
HuntAct uiHuntHit(int x, int y, int w, int h);
bool    uiHuntHitBack(int x, int y, int w, int h);    // where a BACK key goes
// The serious catch whose card is waiting, or null: a panel says so, and its
// button takes TURN's place.
void    uiHuntSetOffer(const Detection* d);
void    uiHuntCardDone();                             // the ending is put away
bool    uiHuntHasTick();
// A tick has just sounded (or buzzed): the glow round the edge keeps time.
void    uiHuntBeat(uint32_t now);
// How fast to tick and how high. False: nothing to tick about.
bool uiHuntTickRate(uint32_t now, const DetectionEngine& eng, uint16_t& everyMs, uint16_t& hz);
// The hunt wants the screen lit and the radios awake: somebody is walking
// with it and not touching it.
bool uiHuntHolds(uint32_t now, const DetectionEngine& eng);
// True while the gauge is showing CAUGHT: at arm's length for two readings
// running. The status light reads it so the catch shows from the back of the
// board too.
bool uiHuntCaught();
