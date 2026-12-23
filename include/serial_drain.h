// The last line down the console before a restart.
//
// On a board whose USB is the chip's own (the S3s), Serial.flush() waits for
// the computer to read everything, with no time limit. With the cable in and
// no program listening, or on a plain charger, that is forever: SPECTRUM hung
// on TUNING IN... (2026-12-23). A listening computer takes it in a few
// milliseconds, so a short wait does the same job and always ends.
#pragma once
#include <Arduino.h>

inline void serialDrain() {
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
    delay(60);
#else
    Serial.flush();
#endif
}
