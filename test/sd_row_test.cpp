// DSQWatch: the SD log's row, src/sd_row.cpp.
//
// The card is the record that outlives the board's own. A comma or a line
// break in a name a stranger picked must not shift the columns after it, or
// start a row of its own.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include "sd_row.h"
#include "test_util.h"
#include <cstdio>
#include <cstring>

static Detection sample() {
    Detection d{};
    const uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03};
    memcpy(d.mac, mac, 6);
    d.rssi = -61;
    d.channel = 6;
    d.type = DetectionType::FLOCK;
    d.vendor = "Flock";
    strcpy(d.name, "Falcon");
    return d;
}

static int commas(const char* s) {
    int n = 0;
    for (; *s; s++) if (*s == ',') n++;
    return n;
}

int main() {
    char row[SdRow::ROW_MAX];
    const Detection d = sample();

    suite("Seven columns");
    SdRow::line(row, sizeof row, d, 0, 71581);
    ck("today's format", strcmp(row, "71581,FLOCK,-61,AA:BB:CC:01:02:03,6,Flock,Falcon\n") == 0);
    ck("no trailing commas", commas(row) == 6);

    suite("Wall-clock time");
    SdRow::line(row, sizeof row, d, 1791289925, 71581);
    ck("UTC first, when the clock is trusted", strncmp(row, "2026-10-06T12:32:05Z,FLOCK,", 27) == 0);

    suite("A comma in the name");
    Detection c = sample();
    strcpy(c.name, "Cam,Front");
    SdRow::line(row, sizeof row, c, 0, 71581);
    ck("becomes a dot", strstr(row, ",Cam.Front\n") != nullptr);
    ck("and no column is gained", commas(row) == 6);
    strcpy(c.name, "Cam\nFront");
    SdRow::line(row, sizeof row, c, 0, 71581);
    ck("a line break becomes a dot too", strstr(row, ",Cam.Front\n") != nullptr && !strchr(row, '\n')[1]);

    return report();
}
