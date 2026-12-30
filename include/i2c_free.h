#pragma once
// Lets go of an I2C line somebody is still holding, before Wire takes it.
//
// Our chip restarting does not restart the others on the line. One that was in the middle of
// answering when we stopped (a crash, a watchdog) still has a bit to hand over, and holds the data
// line down until it is clocked out: every message after the restart fails, and only the power
// switch cures it. On the L2 Pro that line starts the screen, so the board came back with its last
// picture still up and a dead touch. Nine clocks are the most a byte and its answer can need; then a
// stop, so whoever it was knows the talk is over. Returns how many it took: 0 is a free line.
#include <Arduino.h>

inline uint8_t i2cFree(int sda, int scl) {
    pinMode(sda, INPUT_PULLUP);
    digitalWrite(scl, HIGH);
    pinMode(scl, OUTPUT_OPEN_DRAIN);
    delayMicroseconds(10);
    uint8_t n = 0;
    while (n < 9 && digitalRead(sda) == LOW) {
        digitalWrite(scl, LOW);  delayMicroseconds(10);
        digitalWrite(scl, HIGH); delayMicroseconds(10);
        n++;
    }
    if (n) {
        digitalWrite(scl, LOW);  delayMicroseconds(10);
        digitalWrite(sda, LOW);  pinMode(sda, OUTPUT_OPEN_DRAIN); delayMicroseconds(10);
        digitalWrite(scl, HIGH); delayMicroseconds(10);
        digitalWrite(sda, HIGH); delayMicroseconds(10);
    }
    pinMode(sda, INPUT_PULLUP);
    pinMode(scl, INPUT_PULLUP);
    return n;
}
