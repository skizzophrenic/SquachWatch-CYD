#include "test_util.h"
#include <initializer_list>
#include <Wire.h>
#include "../src/cap_touch.cpp"

static bool readCount(uint8_t count, uint16_t& x, uint16_t& y) {
    Wire.reply = {count, 0x01, 0x23, 0x00, 0x45};
    return CapTouch::read(x, y);
}

int main() {
    CapTouch::begin(16, 15, -1, 0x38);
    suite("FT6336 contact count");
    for (uint8_t count : {1, 2}) {
        uint16_t x = 999, y = 999;
        ck("one or two contacts report the first point",
           readCount(count, x, y) && x == 0x123 && y == 0x45);
    }
    for (uint8_t count : {0, 3, 15, 0x10, 0xF0, 0xFF}) {
        uint16_t x = 999, y = 999;
        ck("invalid/empty contact count leaves output untouched",
           !readCount(count, x, y) && x == 999 && y == 999);
    }
    {
        uint16_t x = 999, y = 999;
        ck("contact count uses the low nibble", readCount(0x81, x, y));
    }
    suite("I2C failures");
    for (unsigned n = 0; n < 5; ++n) {
        Wire.reply.assign(n, 1);
        uint16_t x = 999, y = 999;
        ck("short packet leaves output untouched", !CapTouch::read(x, y) && x == 999 && y == 999);
    }
    Wire.status = 2;
    uint16_t x = 999, y = 999;
    ck("register select failure is not a touch", !readCount(1, x, y) && x == 999 && y == 999);
    Wire.status = 0;

    suite("Other controllers retain their existing count handling");
    for (uint8_t address : {0x15, 0x2E}) {
        CapTouch::begin(1, 2, -1, address);
        ck("valid primary contact", readCount(1, x, y) && x == 0x123 && y == 0x45);
        x = y = 999;
        ck("finger up leaves output untouched", !readCount(0, x, y) && x == 999 && y == 999);
    }
    return report();
}
