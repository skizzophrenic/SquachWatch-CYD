#if defined(CORES3)
#include <Arduino.h>
#include <Wire.h>
#include <M5Unified.h>
#include <cmath>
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

// Reference edge is the top of the case in its normal landscape orientation.
int magneticHeading(uint32_t now) {
    static m5::I2C_Class internal;
    static m5::IMU_Class imu;
    static const bool ready = [] {
        internal.setPort(I2C_NUM_1, 12, 11);
        if (!imu.begin(&internal, m5::board_t::board_M5StackCoreS3)) return false;
        imu.setCalibration(0, 0, 64);
        return true;
    }();
    static uint32_t polled, sampled;
    static int heading = -1;
    if (!ready) return -1;
    if (now - polled >= 50) {
        polled = now;
        if (imu.update() & m5::IMU_Class::sensor_mask_mag) {
            const auto& data = imu.getImuData();
            const auto& a = data.accel;
            const auto& m = data.mag;
            const float norm = sqrtf(a.x*a.x + a.y*a.y + a.z*a.z);
            // Project magnetic north and the forward axis into the horizontal plane.
            if (norm > 0.7f && norm < 1.3f) {
                const float ux = a.x/norm, uy = a.y/norm, uz = a.z/norm;
                const float east = m.z*ux - m.x*uz;
                const float north = m.y - uy*(m.x*ux + m.y*uy + m.z*uz);
                if (fabsf(uy) < 0.98f && hypotf(east, north) > 0.01f) {
                    heading = (lroundf(atan2f(east, north)*180.0f/PI) + 360) % 360;
                    sampled = now;
                }
            }
        }
    }
    return now - sampled < 1000 ? heading : -1;
}

// Port A is the external I2C controller (SDA 2, SCL 1).
// The touch controller and power management share the separate internal bus.
static bool cardBusReady;
void beginCardKB() {
    // SY7088 supplies accessory 5 V on battery, as in M5Unified's CoreS3 init.
    lgfx::i2c::bitOn(bus, expander, 0x03, 0x80);
    cardBusReady = Wire.begin(2, 1, 100000);
    Wire.setTimeOut(5);
}
uint8_t readCardKey() {
    static uint32_t nextPoll;
    const uint32_t now = millis();
    if (!cardBusReady || (int32_t)(now - nextPoll) < 0) return 0;
    constexpr uint8_t address = 0x5F;
    if (Wire.requestFrom(address, uint8_t(1)) != 1) {
        nextPoll = now + 1000;  // optional keyboard, including hot-plug
        return 0;
    }
    nextPoll = now + 15;
    return Wire.read();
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
