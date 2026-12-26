#pragma once
// SquachWatch-CYD — what the serial console says at every start, and to HELLO.
//
// The one printed at a start is keyboard characters only, and never wider than
// 78 columns: a terminal nobody has set up shows it, whatever font or encoding
// it thinks it has. The blocks and the color are for HELLO, which somebody has
// to ask for. test/serial_hello_test.cpp holds both to that.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace SerialHello {

struct Info {
    const char* board;
    const char* version;
    const char* started;    // "switched on", "after a crash"
    bool        crashed;
    bool        serious;    // no joke, no lights
};

// SQUACHWATCH, five columns by six rows a letter, high bit on the left.
inline uint8_t glyphRow(char c, int row) {
    static const char    L[] = "SQUACHWT";
    static const uint8_t G[8][6] = {
        { 15, 24, 14,  3,  3, 30 }, { 14, 27, 27, 27, 14,  3 }, { 27, 27, 27, 27, 27, 14 }, { 14, 27, 27, 31, 27, 27 },
        { 15, 24, 24, 24, 24, 15 }, { 27, 27, 31, 27, 27, 27 }, { 27, 27, 21, 21, 31, 27 }, { 31,  4,  4,  4,  4,  4 },
    };
    const char* p = strchr(L, c);
    return p && c ? G[p - L][row] : 0;
}

// `out` gets one line at a time, without its line ending.
template <class Out>
void print(Out out, const Info& in, bool color) {
    static const char NAME[] = "SQUACHWATCH";
    char b[300];
    const char* const next = in.crashed ? "Crash saved. Type CRASH for how to send it in." : "Type HELP to see what you can ask.";
    if (in.serious) {
        snprintf(b, sizeof b, "SQUACHWATCH  %.30s", in.version); out(b);
        out("----------------------------------------");
        snprintf(b, sizeof b, "BOARD    %.30s", in.board);   out(b);
        snprintf(b, sizeof b, "STARTED  %.30s", in.started); out(b);
        out(in.crashed ? "CRASH    how to send in the saved crash" : "HELP     lists the commands");
        return;
    }
    const char* const off = color ? "\x1b[0m" : "";
    auto rule = [&](const char* hue, const char* ch) {
        int n = snprintf(b, sizeof b, "%s", color ? hue : "");
        for (int i = 0; i < 74; i++) n += snprintf(b + n, sizeof b - n, "%s", ch);
        snprintf(b + n, sizeof b - n, "%s", off);
        out(b);
    };
    rule("\x1b[38;5;213m", color ? "\xE2\x95\x90" : "=");
    out("");
    if (color) {
        // Two rows of the letters to a line, as half blocks: gold, orange, pink.
        static const char* const HUE[3] = { "\x1b[38;5;221m", "\x1b[38;5;173m", "\x1b[38;5;213m" };
        static const char* const CELL[4] = { " ", "\xE2\x96\x84", "\xE2\x96\x80", "\xE2\x96\x88" };
        for (int r = 0; r < 3; r++) {
            int n = snprintf(b, sizeof b, "    %s", HUE[r]);
            for (const char* p = NAME; *p; p++)
                for (int i = 5; i >= 0; i--) {   // the sixth is the gap
                    const int bit = i - 1, a = bit < 0 ? 0 : glyphRow(*p, r * 2) >> bit & 1, z = bit < 0 ? 0 : glyphRow(*p, r * 2 + 1) >> bit & 1;
                    n += snprintf(b + n, sizeof b - n, "%s", CELL[a * 2 + z]);
                }
            snprintf(b + n, sizeof b - n, "%s", off);
            out(b);
        }
    } else {
        for (int r = 0; r < 6; r++) {
            int n = snprintf(b, sizeof b, "    ");
            for (const char* p = NAME; *p; p++) {
                for (int i = 4; i >= 0; i--) b[n++] = glyphRow(*p, r) >> i & 1 ? '#' : ' ';
                b[n++] = ' ';
            }
            while (n && b[n - 1] == ' ') n--;
            b[n] = 0;
            out(b);
        }
    }
    out("");
    snprintf(b, sizeof b, "    %s%s%s", color ? "\x1b[38;5;80m" : "",
             in.crashed ? "WE ARE EXPERIENCING BIGFOOT DIFFICULTIES" : "IT IS NOT PARANOIA IF THE LOG HAS TIMESTAMPS", off);
    out(b);
    out("");
    rule("\x1b[38;5;213m", color ? "\xE2\x94\x80" : "-");
    const char* const k = color ? "\x1b[38;5;80m" : "";
    // A release fits on one line; a bench build's long version takes two.
    const bool two = strlen(in.board) + strlen(in.version) + strlen(in.started) > 44;
    snprintf(b, sizeof b, "    %sBOARD%s %.28s   %sVERSION%s %.24s%s%s%s%s%.20s", k, off, in.board, k, off, in.version,
             two ? "" : "   ", two ? "" : k, two ? "" : "STARTED", two ? "" : color ? "\x1b[0m " : " ", two ? "" : in.started);
    out(b);
    if (two) { snprintf(b, sizeof b, "    %sSTARTED%s %.30s", k, off, in.started); out(b); }
    snprintf(b, sizeof b, "    %s", next); out(b);
    out("");
    rule("\x1b[38;5;213m", color ? "\xE2\x95\x90" : "=");
    if (color) out("    Odd symbols up there? This window doesn't do color. Nothing is broken.");
}

template <class Out>
void help(Out out) {
    out("HELLO   the greeting again, in color");
    out("WHO     which board this is, and its version");
    out("LOG     everything it has caught, as a list");
    out("MEM     how much memory is free");
    out("CRASH   the last crash, and how to send it in");
}

}  // namespace SerialHello
