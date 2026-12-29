// DSQWatch — the watch list: up to eight devices the owner asked to be
// told about, by name, kept across restarts.
//
// WATCH held one device, forgot it at a restart, and fired for a device that
// had never left. The rules live here, in plain code with no radio in it, so
// the host tests can hold them:
//   - BACK    heard again after a minute or more of silence
//   - LEFT    not heard for two minutes
//   - CLOSER  its signal came up by ten decibels or more
// Each device picks which of the three it wants. A device heard in the first
// minute after a start was there all along, so it is not news.
//
// Stored in the NVS namespace "watch", which a wipe clears: what somebody
// keeps an eye on says a good deal about them.
//
// heard() is called from the radio tasks and touches only the RAM half;
// everything that writes to flash happens in tick(), from loop().
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include "state.h"

namespace WatchList {

static const uint8_t MAX      = 8;
static const uint8_t LABEL_MAX = 15;

enum : uint8_t { WHEN_BACK = 1, WHEN_LEFT = 2, WHEN_CLOSER = 4, WHEN_ALL = 7,
                 NAMED = 0x40, WIFI = 0x80 };
enum class Event : uint8_t { NONE, BACK, LEFT, CLOSER };

static const uint32_t GONE_MS     = 60000;    // this long unheard, then heard: it came back
static const uint32_t LEFT_MS     = 120000;   // this long unheard: it left
static const uint32_t CLOSER_GAP  = 60000;    // between two CLOSER alerts for one device
static const uint32_t EVENT_LIFE  = 120000;   // news older than this is not news
static const int8_t   CLOSER_DB   = 10;

void begin();
void tick(uint32_t now);                      // saves, notices who left, marks the day
void paused(uint32_t gapMs, uint32_t now);    // the radio was busy elsewhere: not their silence

uint8_t count();
// Already on it: its place. Full: -1. A new one starts with BACK switched on,
// and as being here now, so it does not alert the moment it is added.
int     add(const uint8_t* mac, bool ble, const char* label, DetectionType type, uint32_t now);
void    removeAt(uint8_t i);
bool    remove(const uint8_t* mac, bool ble);
void    clear();
bool    putBack();                            // the last one removeAt() or remove() took off
int     find(const uint8_t* mac, bool ble);

const uint8_t* mac(uint8_t i);
bool          ble(uint8_t i);
DetectionType type(uint8_t i);
const char*   name(uint8_t i);                // the owner's name for it, or what it called itself
bool          named(uint8_t i);               // true: the owner's
void          rename(uint8_t i, const char* s);
uint8_t       when(uint8_t i);                // WHEN_* bits
void          setWhen(uint8_t i, uint8_t bits);

void heard(const uint8_t* mac, bool ble, int8_t rssi, uint32_t now);
// The tag at `from` has moved to `to` (an AirTag changes its address every
// quarter of an hour near its owner). True when it was on the list.
bool follow(const uint8_t* from, const uint8_t* to);
bool moved(uint8_t i);                        // followed at least once since the start

// The oldest thing that happened, once. `i` is the device.
Event take(uint8_t& i, uint32_t now);
void  force(uint8_t i, int8_t rssi, uint32_t now);   // the console's WATCHTEST

// HERE NOW, or how long it has been gone. secs is only known when it was
// heard since the board started; otherwise days, 0 for not known either.
enum class Seen : uint8_t { HERE, GONE_SECS, GONE_DAYS, UNKNOWN };
Seen    seen(uint8_t i, uint32_t now, uint32_t& n);
uint32_t away(uint8_t i);                     // when it last came back: seconds it had been gone, 0 = not known
int8_t  rssi(uint8_t i);                      // the last reading, 0 = none since the start
uint16_t days(uint8_t i);                     // bit 0 today, bit 13 two weeks ago
// Shifts a two-week row of days along to `today`. Shared with the regulars.
uint16_t daysAt(uint16_t bits, uint16_t last, uint16_t today);

}  // namespace WatchList
