// DSQWatch — a small sscanf for the callers that are left
//
// Most of the firmware's own text goes through scan_num.h. What still pulled
// newlib's two full scanners into the CYD (17 KB) is the Bluetooth library
// reading one "1.2.3" and tzset() reading the zone rule. platformio.ini points both
// names here (-Wl,--wrap). It knows %d, %hu, %lu, %n, %<width>[set] and plain
// letters, which is all those use, and says so on the console if anything ever
// asks it for more. test/scansmall_test.cpp holds it against the real one.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <stdarg.h>

int scanSmall(const char* s, const char* fmt, va_list ap);
