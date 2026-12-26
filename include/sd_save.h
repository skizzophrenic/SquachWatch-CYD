// Settings and unlocks, kept on the SD card.
//
// A copy of the settings store (save_file.h says what goes in) lands on the
// card shortly after anything in it changes. A board that comes up with an
// empty store and a card with a save on it asks whether to put it back: that
// is what somebody sees who runs other firmware in between (Launcher), or
// who erased the board.
//
// One file per board, named for a hash of its chip, so a card can go round
// several of them:
//   /squachwatch-save-XXXXXX.sav    the newest
//   /squachwatch-save-XXXXXX.old    the one before it
//   /squachwatch-save-XXXXXX.keep   START FRESH was the answer: put aside
// The PIN's wipe takes every one of them (SdLog::wipe).
#pragma once
#include <stdint.h>
#include "ui_ask.h"

// A board with a card slot. The old two-slot CYD build is only a stepping
// stone and gets nothing new.
#if !defined(SQW_STEPPING_STONE) && !defined(SQW_UPDATER) && !defined(TWATCH_S3) && !defined(CROWPANEL7) && !defined(CROWPANEL_P4) && \
    (!defined(SQW_SMALL) || defined(CARDPUTER_ADV))
#define SQW_SD_SAVE 1
#else
#define SQW_SD_SAVE 0
#endif

#if SQW_SD_SAVE
class SdLog;
namespace SdSave {
// Before Settings::load(). On an empty store only: the touch setup and the
// panel's wiring come back at once, so the question can be answered.
void early(SdLog& sd);

// After boot, once the card is up: is there a save to ask about?
bool wantAsk();
// The question for the save looked at now, for Ask::draw().
const Ask::Q& question(bool settingsPage);
// START FRESH: the save is put aside, not thrown away.
void decline();

// Every loop. `calm`: a screen that can spare a tenth of a second.
void tick(uint32_t now, bool calm);
void soon();        // somebody has just been changing things: do not wait out the gap

// Settings > SYSTEM. look() finds what there is to load; next() moves on to
// an older one and is false when there is none.
bool        canLoad();
bool        look();
bool        next();
void        done();                       // the list of saves let go
bool        load();                       // written back; the caller restarts the board
const char* status(char* buf, uint8_t n); // "SAVED", "12 MIN AGO", "NO CARD"...

void scrub(const char* path);             // zeroes, before it is deleted
void console(const char* arg);            // SAVE, SAVE NOW
}
#endif
