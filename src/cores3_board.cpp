#if defined(CORES3)
#include <Arduino.h>
#include <M5GFX.h>
#include "cores3_board.h"

namespace CoreS3 {
namespace {
constexpr int bus = 1;  // M5GFX owns the internal I2C bus on SDA12/SCL11
constexpr int pmic = 0x34;
constexpr int expander = 0x58;
constexpr int amplifier = 0x36;
bool writeAmp(uint8_t reg, uint16_t value) {
    const uint8_t bytes[] = { reg, uint8_t(value >> 8), uint8_t(value) };
    return lgfx::i2c::transactionWrite(bus, amplifier, bytes, sizeof(bytes)).has_value();
}
}

bool speakerPower(bool on) {
    if (!on) {
        // AW9523 P0_2 holds the amplifier in reset between sounds.
        return lgfx::i2c::bitOff(bus, expander, 0x02, 0x04).has_value();
    }
    // CoreS3 AW88298 setup from M5Unified's speaker enable callback.
    // ALDO1 supplies 1.8 V. Sound renders stereo I2S at 16 kHz, 16 bits.
    if (!lgfx::i2c::writeRegister8(bus, pmic, 0x92, 13) ||
        !lgfx::i2c::bitOn(bus, pmic, 0x90, 0x01) ||
        !lgfx::i2c::bitOn(bus, expander, 0x02, 0x04)) return false;
    delay(2);
    const bool ok = writeAmp(0x61, 0x0673) && writeAmp(0x04, 0x4040)
                 && writeAmp(0x05, 0x0008) && writeAmp(0x06, 0x14C3)
                 && writeAmp(0x0C, 0x0064);
    if (!ok) speakerPower(false);
    return ok;
}

bool battery(uint8_t& percent, bool& charging) {
    static uint32_t sampledAt = 0;
    static int cached = -1;
    static bool active = false;
    const uint32_t now = millis();
    if (!sampledAt || now - sampledAt >= 2000) {
        sampledAt = now ? now : 1;
        cached = -1;
        const auto status = lgfx::i2c::readRegister8(bus, pmic, 0x00);
        if (status && (status.value() & 0x08)) { // AXP2101 battery present
            const auto level = lgfx::i2c::readRegister8(bus, pmic, 0xA4);
            const auto mode = lgfx::i2c::readRegister8(bus, pmic, 0x01);
            if (level && mode && level.value() <= 100) {
                cached = level.value();
                active = (mode.value() & 0x60) == 0x20;
            }
        }
    }
    if (cached < 0) return false;
    percent = cached;
    charging = active;
    return true;
}
}
#endif
