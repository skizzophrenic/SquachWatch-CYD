// SquachWatch-CYD -- everything printed so far, out of the port: before a restart.
#pragma once
#include <Arduino.h>
static inline void serialFlush() {
    Serial.flush();
}
