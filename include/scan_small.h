// SquachWatch-CYD — a small sscanf for the callers that are left
//
// Most of the firmware's own text goes through scan_num.h. What still pulled
// newlib's two full scanners into the CYD (17 KB) is the Bluetooth library
// reading one "1.2.3" and tzset() reading the zone rule. platformio.ini points both
// names here (-Wl,--wrap). It knows %d, %hu, %lu, %n, %<width>[set] and plain
// letters, which is all those use, and says so on the console if anything ever
// asks it for more. test/scansmall_test.cpp holds it against the real one.
#pragma once
#include <stdarg.h>

int scanSmall(const char* s, const char* fmt, va_list ap);
