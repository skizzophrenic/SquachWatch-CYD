// SquachWatch-CYD — capacitive touch (CST816/CST820) driver
// Used on the JC2432W328C board variant, whose touch controller sits
// on I2C (SDA/SCL) instead of the original board's dedicated XPT2046
// SPI bus. No IRQ pin is used — the vendor docs for this board say not
// to wire one, so this driver polls the controller directly.
#pragma once
#include <stdint.h>

namespace CapTouch {
    // Starts the I2C bus on the given pins and pulses the controller's
    // reset line (active-low, per this board's vendor docs). Without
    // this the chip can power up in a stale/undefined state — X moved
    // sensibly across taps in early testing but Y stayed frozen, which
    // looks exactly like an unreset chip. Call once from setup(),
    // before probe().
    // `rst` below zero skips the reset pulse (the T-Watch's FT6336 has no
    // reset line we drive); `addr` is the controller's I2C address, 0x15
    // for the CST816/CST820, 0x38 for the FT6336 and 0x2E for the CHSC6540
    // (M5Stack Tough; begin() also sends it the 5A 5A wake M5GFX does), whose registers
    // 0x02..0x06 (finger count, X high/low, Y high/low) share a layout.
    // hz: the bus clock. 100 kHz unless the board has checked its chip and
    // everything else on that bus runs faster (the T-Watch: 400 kHz).
    void begin(int sda, int scl, int rst, uint8_t addr = 0x15, uint32_t hz = 100000);

    // True if a CST816/CST820 answers at its known I2C address (0x15).
    // Call after begin(); if this returns false, call Wire.end() and
    // fall back to the resistive touch path — nothing here should be
    // trusted without a confirmed probe.
    bool probe();

    // FT6336: normal coordinate reporting (gesture mode off, gesture result
    // cleared). The chip keeps its registers across an ESP32 reset on boards
    // whose power chip stays up, so a previous firmware's mode can linger.
    void ft6336Normal();

    // True and fills x/y (native controller coordinates, NOT yet
    // rotated/calibrated to the display's coordinate space) if a
    // finger is currently down.
    bool read(uint16_t& x, uint16_t& y);
}
