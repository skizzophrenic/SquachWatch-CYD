// DSQWatch: the SD log's file name and CSV row, as plain text work.
//
// No card and no Arduino here, so the host tests can check a row to the last
// digit. sd_log.cpp owns the card and calls these.
//
// A row is: time, type, rssi, mac, channel, vendor, name. The time is
// "YYYY-MM-DDTHH:MM:SSZ" in UTC when the clock is trusted, else millis()
// since boot.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "state.h"

namespace SdRow {

// The buffer a caller gives line().
constexpr size_t ROW_MAX = 144;

// "/squachwatch-YYYYMMDD.log" for a local day number (days since 1970), or
// "/squachwatch-nodate.log" for 0. False if it did not fit.
bool fileName(char* out, size_t n, uint32_t localDay);

// One CSV row with its newline. utcEpoch 0 writes `ms` in the first column.
// Returns the length.
int line(char* out, size_t n, const Detection& d, uint32_t utcEpoch, uint32_t ms);

}  // namespace SdRow
