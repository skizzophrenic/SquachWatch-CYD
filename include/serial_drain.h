// The last line down the console before a restart.
//
// On a board whose USB is the chip's own (the S3s), Serial.flush() waits for
// the computer to read everything, with no time limit. With the cable in and
// no program listening, or on a plain charger, that is forever: SPECTRUM hung
// on TUNING IN... (2026-12-23). A listening computer takes it in a few
// milliseconds, so a short wait does the same job and always ends.
#pragma once
#include <Arduino.h>
#include <string.h>

// A line that arrives whole. Those boards throw away whatever does not fit the
// port's 256 bytes at that moment, so a page of text lost its end (2026-12-24):
// this waits for room instead, a piece at a time. Not for long, and not again
// for a while after nobody took any: with no program listening it costs 60 ms.
inline void serialSay(const char* s) {
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
    static uint32_t deafAt = 0;
    if (deafAt && millis() - deafAt < 500) return;
    deafAt = 0;
    const char* part[2] = { s, "\r\n" };
    for (const char* p : part)
        for (size_t left = strlen(p); left;) {
            uint32_t t = millis();
            int room;
            while ((room = Serial.availableForWrite()) <= 0) {
                if (millis() - t > 60) { deafAt = millis() | 1; return; }
                delay(1);
            }
            const size_t n = Serial.write((const uint8_t*)p, left < (size_t)room ? left : (size_t)room);
            if (!n) delay(1);
            if (!n && millis() - t > 60) { deafAt = millis() | 1; return; }
            p += n; left -= n;
        }
#else
    Serial.println(s);
#endif
}

inline void serialDrain() {
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
    delay(60);
#else
    Serial.flush();
#endif
}
