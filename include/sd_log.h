// SquachWatch-CYD — optional SD card event log
// If the SD card is mounted at boot, each Detection -- its first sight, and
// every return after it went quiet -- is appended to
// /squachwatch-YYYYMMDD.log as one CSV line, one file per local day. Until the
// clock is trusted the rows go to /squachwatch-nodate.log, because a guessed
// date can be days behind.
// Row columns: time (UTC "YYYY-MM-DDTHH:MM:SSZ", or millis() since boot when
// the clock is not trusted), type, rssi, mac, channel, vendor, name. A GPS
// build adds latitude, longitude and accuracy (see sd_row.h).
// If the card is absent, every call is a silent no-op.
#pragma once
namespace fs { class FS; }
#include <Arduino.h>
#include "state.h"

// The plain CYD's card has a wire of its own (18/19/23) on the same SPI
// engine as the screen (14/13/12). TFT_eSPI's initDMA() (the boot intro's
// fast push) routes that engine's MISO back to the screen's pin 12, and the
// card goes deaf: "Select Failed" from then on, every read and write
// (2026-12-18). This puts MISO back on the card's pin; a no-op elsewhere.
void sdBusRestore();

class SdLog {
public:
    // returns true if card mounted. early: only that, before anything else is
    // up (sd_save.cpp); end() lets it go again and begin() starts over.
    bool begin(bool early = false);
    void end();
    bool ready() const { return _ready; }
    static fs::FS* card();     // the card itself, or nullptr when none is mounted
    bool released() const { return _released; }   // let go for HUMAN SENSING: there, just not mounted
    void logEvent(const Detection& d);
    // n rows from a ring of cap, starting at from, through one open of the file.
    // False when the card is busy with something else: ask again.
    bool logEvents(const Detection* ring, uint8_t cap, uint8_t from, uint8_t n);
    void tick();               // flush / housekeeping (called from loop)
    // Deletes every squachwatch log file on the card. For the security wipe --
    // the phrase and the ignore list live in NVS, but the detection history a
    // wipe must also erase is here. A no-op when no card is mounted.
    void wipe();
    // HUMAN SENSING on a board with no PSRAM: the mount holds ~14 KB of the
    // heap's one big block (the FAT driver's sector buffers), which sensing
    // needs. release() unmounts for the visit; resume() mounts again after,
    // only if release() was what unmounted it. Rows seen meanwhile are not
    // logged. See main.cpp's sensing block.
    void release();
    bool resume();
private:
    bool     _ready = false;
    bool     _released = false;  // unmounted by release(), not by a missing card
    uint32_t _lastFlush = 0;
    uint32_t _day = 0;           // the local day _filename is for; 0 is nodate
    char     _filename[32] = {0};
    void     openDaily();
};
