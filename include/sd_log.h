// DSQWatch — optional SD card event log
// If the SD card is mounted at boot, each Detection is appended to
// /squachwatch-YYYYMMDD.log as one CSV line, one file per local day. Until the
// clock is trusted the rows go to /squachwatch-nodate.log, because a guessed
// date can be days behind.
// Row columns: time (UTC "YYYY-MM-DDTHH:MM:SSZ", or millis() since boot when
// the clock is not trusted), type, rssi, mac, channel, vendor, name
// (see sd_row.h).
// If the card is absent, every call is a silent no-op.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <Arduino.h>
#include "state.h"


class SdLog {
public:
    // returns true if card mounted. early: only that, before anything else is
    // up (sd_save.cpp); end() lets it go again and begin() starts over.
    bool begin(bool early = false);
    void end();
    bool ready() const { return _ready; }
    void logEvent(const Detection& d);
    void tick();               // flush / housekeeping (called from loop)
private:
    bool     _ready = false;
    uint32_t _lastFlush = 0;
    uint32_t _day = 0;           // the local day _filename is for; 0 is nodate
    char     _filename[32] = {0};
    void     openDaily();
};
