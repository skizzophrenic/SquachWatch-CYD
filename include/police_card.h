// SquachWatch-CYD -- the police card.
//
// Police gear must be impossible to miss (the owner's rule, 2026-12-26). It
// opens with the whole screen in red and blue, then a card of its own in place
// of the usual alert: what it is, how close, where to look, and three big
// buttons, its lights going for as long as it is up. Once it is closed, a
// strip with the same lights stays along the top of the home screens while the
// gear is still heard, and says so when the signal stops. The small boards keep three
// things: what it is, how close, and GOT IT.
//
// Pictures and bookkeeping only. What gets a card, and when, is main.cpp's
// and must_hear.h's.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "state.h"
#include "alert_skin.h"

class DetectionEngine;

namespace PoliceCard {
// Body cameras and the rest of what an officer or a patrol car carries, when
// the match is good enough to say so out loud (MustHear::police). Never Flock.
bool is(const Detection& d);

struct Info {                       // what the alert screen knows and the card shows
    const AlertSkin::Card* c;
    const Detection* d;
    uint32_t cardAt;                // when the card opened
    bool live, byHand;              // still being heard; opened from the LOG, so no opening
};
constexpr uint16_t RED_LAMP = 0xE0A5, BLUE_LAMP = 0x2A9F;   // the two lights
constexpr uint32_t OPENING_MS = 2500;    // the whole screen, first
constexpr uint32_t STAYS_MS   = 30000;   // a card nobody touches: three times the usual
constexpr uint32_t AGAIN_MS   = 10500;   // the sound again, twice, while it is up
void draw(TFT_eSPI& t, uint32_t now, const Info& in);

enum Button : uint8_t { GOT_IT, HUNT, SNOOZE, MEANS, QUEUE };
// Where a button is on a panel this size; false when this size has not got it.
// MEANS is the box that says what the gear does: a tap on it is INFO.
bool rect(Button b, int w, int h, int& x, int& y, int& bw, int& bh);

// A card went up for this one: kept, up to four, while it is still heard.
void note(const Detection& d, uint32_t now);
void forget();   // the log was cleared
// Drops the ones that have gone (the last of them gets the SIGNAL GONE line)
// and the ones snoozed or ignored. Once a frame.
void track(const DetectionEngine& eng, uint32_t now);
// The strip, over a home screen. `whole`: the show, whose top corners are free.
void strip(TFT_eSPI& t, uint32_t now, bool whole);
bool stripUp();   // is there one (or its SIGNAL GONE) to draw right now?
bool near();      // is one of them still being heard?
// The same strip for one still waiting for its card, over a screen no card may
// take (HUNT, something being typed).
void over(TFT_eSPI& t, uint32_t now, const Detection& d);
// HUNT has its own line about it: only the lights, down both sides.
void sides(TFT_eSPI& t, uint32_t now);
// The one the strip is about, when a tap landed on it; null otherwise.
const uint8_t* stripHit(int x, int y, DetectionType& type);
}
