// DSQWatch: the SD log's file name and CSV row. See sd_row.h.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "sd_row.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace SdRow {

bool fileName(char* out, size_t n, uint32_t localDay) {
    int len;
    if (localDay == 0) {
        len = snprintf(out, n, "/squachwatch-nodate.log");
    } else {
        time_t t = (time_t)localDay * 86400;
        struct tm tm;
        gmtime_r(&t, &tm);
        len = snprintf(out, n, "/squachwatch-%04d%02d%02d.log",
                       tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    }
    return len > 0 && (size_t)len < n;
}

// Copies at most n-1 characters, with commas turned into dots so a vendor or
// a name never shifts the columns after it -- and control characters too, so
// a network named with a line break in it cannot start a row of its own.
static void safeCopy(char* out, size_t n, const char* in) {
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; i++)
        out[i] = (in[i] == ',' || (unsigned char)in[i] < 0x20 || in[i] == 0x7F) ? '.' : in[i];
    out[i] = 0;
}

int line(char* out, size_t n, const Detection& d, uint32_t utcEpoch, uint32_t ms) {
    char when[24];
    if (utcEpoch) {
        time_t t = (time_t)utcEpoch;
        struct tm tm;
        gmtime_r(&t, &tm);
        snprintf(when, sizeof when, "%04d-%02d-%02dT%02d:%02d:%02dZ",
                 tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                 tm.tm_hour, tm.tm_min, tm.tm_sec);
    } else {
        snprintf(when, sizeof when, "%lu", (unsigned long)ms);
    }
    char mac[18];
    snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
             d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5]);
    // The same widths as the row always had: 11 characters of vendor, 19 of name.
    char vendorSafe[12], nameSafe[20];
    safeCopy(vendorSafe, sizeof vendorSafe, vendorText(d));
    safeCopy(nameSafe, sizeof nameSafe, d.name);

    int len = snprintf(out, n, "%s,%s,%d,%s,%u,%s,%s",
                       when, detectionTypeName(d.type), d.rssi, mac,
                       d.channel, vendorSafe, nameSafe);
    if (len < 0) return 0;
    if ((size_t)len >= n) len = (int)n - 1;

    int k = snprintf(out + len, n - len, "\n");
    if (k > 0) len += k;
    if ((size_t)len >= n) len = (int)n - 1;
    return len;
}

}  // namespace SdRow
