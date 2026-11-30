// SquachWatch-CYD -- the Waveshare ESP32-S3-Touch-AMOLED-1.75C's touch
// controller, a Hynitron CST9217 on I2C at 0x5A with 16-bit register
// addresses (high byte first).
//
// Where each fact came from (2026-11-30): a working bike-GPS firmware on this
// same board. A report is ten bytes at register 0xD000 for one point: byte 6
// must be the acknowledge value 0xAB, byte 5's low seven bits are the number
// of points, and a point is valid when byte 0's low nibble is 0x06, with x =
// b1<<4 | b3>>4 and y = b2<<4 | b3&0x0F. The chip's id (0x9217) is read from
// 0xD204 after writing 0xD1 0x01 to 0xD101 (command mode). Its axes are
// mirrored against the panel's, so both are flipped.
//
// read() reports LOGICAL pixels, the app's 240x240 canvas (the push scales it
// onto the panel, ws_s3_amoled175_board.h), so TouchFit's built-in fit is a
// plain pass-through, like the Freenove 3.5"'s.
#pragma once
#include <stdint.h>

namespace Cst9217 {
    static const uint8_t  ADDR = 0x5A;
    static const uint8_t  ACK = 0xAB;
    static const uint16_t NX_MIN = 0, NX_MAX = 240, NY_MIN = 0, NY_MAX = 240;

    // One report to a panel pixel, mirrored into the panel's frame. False when
    // the report is stale, has no point down, or is not a touch report. Pure
    // (no I2C), so the host test can feed it recorded bytes.
    inline bool parse(const uint8_t* raw, int panel, int& px, int& py) {
        if (raw[6] != ACK) return false;
        if ((raw[5] & 0x7F) < 1 || (raw[0] & 0x0F) != 0x06) return false;
        int x = (raw[1] << 4) | (raw[3] >> 4);
        int y = (raw[2] << 4) | (raw[3] & 0x0F);
        x = (panel - 1) - x;
        y = (panel - 1) - y;
        if (x < 0 || y < 0 || x >= panel || y >= panel) return false;
        px = x;
        py = y;
        return true;
    }

    // Starts I2C on these pins, pulses the controller's reset (active low) and
    // checks its id. Once, from setup().
    void begin(int sda, int scl, int rst, int irq);
    // True if the controller answered with its id after begin().
    bool probe();
    // True and fills x/y (logical pixels) while a finger is down on the canvas.
    bool read(uint16_t& x, uint16_t& y);
}
