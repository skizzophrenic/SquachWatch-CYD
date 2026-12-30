// SquachWatch-CYD -- Serial.flush() that cannot hang the board.
//
// Where the console is the chip's own USB (the S3s, the Tab5), the library's
// flush() waits until the computer has read every byte, with no time limit.
// With nothing listening that is never: the first-boot calibration filled the
// buffer and the board sat in setup() on a black screen (2026-09-22). Asking
// "is anyone there" first was not enough: a program that reads the port and
// then closes it still counts as there, and both S3 boards stood at "Hold
// anywhere now to reset touch calibration..." until it was opened again
// (2026-12-29). A web flasher letting go after an install does just that.
//
// So: only for as long as somebody is taking it.
#pragma once
#include <Arduino.h>

// The wait by itself, so that a test can stand in for the port. 256 bytes free
// is an empty buffer; 40 ms without one more byte gone is nobody there.
template <class Port> inline void flushWhileRead(Port& port) {
    int was = -1;
    const uint32_t began = millis();
    for (uint32_t t = began; millis() - t < 40 && millis() - began < 1000; delay(1)) {
        const int room = port.availableForWrite();
        if (room >= 256) return;
        if (room > was) t = millis();
        was = room;
    }
}
static inline void serialFlush() {
#if defined(SQW_S3) || defined(TAB5) || (defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT)
    if (Serial) flushWhileRead(Serial);
#else
    Serial.flush();   // a real serial port: it goes out whether or not anyone reads it
#endif
}
