#pragma once
// DSQWatch — what the serial console says at every start, and to HELLO.
//
// Keyboard characters only, and never wider than 78 columns: a terminal nobody
// has set up shows it, whatever font or encoding it thinks it has.
// test/serial_hello_test.cpp holds it to that.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#include <stdint.h>
#include <stdio.h>

namespace SerialHello {

struct Info {
    const char* board;
    const char* version;
    const char* started;    // "switched on", "after a crash"
    bool        crashed;
};

// `out` gets one line at a time, without its line ending.
template <class Out>
void print(Out out, const Info& in) {
    char b[80];
    snprintf(b, sizeof b, "DSQWATCH  %.30s", in.version); out(b);
    out("----------------------------------------");
    snprintf(b, sizeof b, "BOARD    %.30s", in.board);   out(b);
    snprintf(b, sizeof b, "STARTED  %.30s", in.started); out(b);
    out(in.crashed ? "CRASH    how to send in the saved crash" : "HELP     lists the commands");
}

template <class Out>
void help(Out out) {
    out("HELLO   the greeting again");
    out("WHO     which board this is, and its version");
    out("LOG     everything it has caught, as a list");
    out("MEM     how much memory is free");
    out("CRASH   the last crash, and how to send it in");
}

}  // namespace SerialHello
