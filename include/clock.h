// DSQWatch — wall-clock time
//
// Everything with a timestamp on it used to be counting from boot. A log
// row reading "71581:47" is 71581 minutes since the board powered up,
// which tells you the order things happened in and nothing else -- and the
// diary, which is supposed to be a record of days, could not name one.
//
// HOW IT GETS SET. By hand, and only by hand: SET CLOCK in Settings > CLOCK,
// or over serial (TIME <epoch>, at the documented 2,000,000 baud). The board
// never joins a network to ask. It is honest about not knowing: unset,
// everything falls back to uptime exactly as before.
//
// It survives a reboot, which is the case that matters most: the ESP32
// keeps system time across a software reset, so a watchdog or a panic (or
// the SD-card boot loop) does not lose it. Pulling the power does, until
// somebody sets it again.
//
// The zone is the user's to pick (TIME ZONE, on the same page): a POSIX
// rule per zone, so daylight saving flips itself.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Clock {

// Whether the clock has been told what time it is. Everything below
// degrades to uptime when this is false rather than inventing a date.
bool isSet();

// The note to self. Every ten minutes the time is written to flash, and
// a cold boot with no clock starts from that note: not the right time,
// since nobody knows how long the power was off, but not earlier than
// the note, which keeps the day count and the anniversaries honest. Such
// a clock is set but not trusted: the calendar helpers use it, the hour
// helpers (night, the LOG stamps, the hour lines) wait
// for a real answer. Any real set replaces the guess.
bool trusted();
// From loop(): writes the note when it is due.
void tick(uint32_t now);

// Seconds since the Unix epoch, or 0 when unset.
uint32_t nowEpoch();

// Sets the clock. Rejects anything before 2025, which is what an unset
// ESP32 reports and what a mistyped command usually looks like.
bool setEpoch(uint32_t epoch);

uint32_t uptimeSec();

// "3d 04:11:52", or "04:11:52" under a day.
void formatUptime(char* out, size_t n);

// "2026-09-08 14:32", or "not set" -- for the diagnostics screen.
void formatClock(char* out, size_t n);

// One millis() stamp, as a log row wants it: "14:32" wall-clock when the
// clock is set and the stamp is from today, "9/13" when it is from another
// day, and the old "MMMM:SS" since boot when the clock is not set.
void formatStamp(uint32_t ms, char* out, size_t n);
// The same for a wall-clock second kept from an earlier boot (the black
// box): "14:32" today, "9/13" another day, "--:--" when it was never known.
void formatEpochStamp(uint32_t epoch, char* out, size_t n);

// ---- the calendar, once the clock is set ----------------------------
// Local hour 0..23, and the local day as a
// count of days since the epoch -- the thing to compare to know whether it
// is still the same day. All 0 when unset.
uint8_t  hour();
uint8_t  minute();
void     shortDate(char* out, size_t n);      // "DEC 26", or nothing
uint32_t localDay();
uint32_t localDayOf(uint32_t epoch);   // the same count for any moment
// "SUN SEP 14" and "14:32", for the time zone card.
void formatDate(char* out, size_t n);
void formatTime(char* out, size_t n);

// ---- set by hand -------------------------------------------------------
// The local time as SET CLOCK's field starts with it, "2026-12-29 14:32", or
// nothing while the clock is not set.
void localText(char* out, size_t n);
// That, typed back: year month day hour minute in the chosen zone, with
// anything between them. False, and nothing changed, when it is not a time.
bool setLocalText(const char* s);

// ---- the zone ---------------------------------------------------------
uint8_t     zoneCount();
const char* zoneName(uint8_t i);
uint8_t     zoneStep(uint8_t i, int dir);   // the zone before (-1) or after (+1) i, west to east
void        applyZone(uint8_t i);   // Settings calls this at boot and on change

// ---- the board's own history ------------------------------------------
// The first day this board ever knew the date, remembered in NVS the first
// time the clock is set. 0 until then.
uint32_t bornEpoch();
void begin();   // once in setup(), after Settings -- loads the NVS bits

// Polled from loop(). Reads a line and understands one command:
//
//   TIME <seconds since epoch>
//
// One line, no handshake, no menu. It is meant to be typed into a serial
// monitor or piped from `date +%s`, both of which somebody debugging this
// board already has open.
void pollSerial();

}  // namespace Clock
