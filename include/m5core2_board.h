// SquachWatch-CYD -- the M5Stack Core2's board glue (env:m5core2).
//
// Almost nothing on this board that SquachWatch needs is a plain ESP32 GPIO:
//   - every 3.3 V rail is a power chip's: the AXP192 on v1.0/v1.3 boards,
//     the AXP2101 on the 2023+ v1.1, at I2C 0x34 on the touch bus;
//   - the panel and the touch controller come out of reset together, from
//     the AXP192's own GPIO4 output (the v1.1's ALDO2);
//   - the backlight is the AXP192's DCDC3 rail (the v1.1's BLDO1): the
//     brightness is a register, not a duty cycle;
//   - the speaker amplifier's enable is the AXP192's GPIO2 (ALDO3 on v1.1).
//
// The revision cannot be told from the outside, so M5Core2::begin() reads
// the chip's own ID (register 0x03: 0x03 on an AXP192, 0x4A on an AXP2101)
// and drives whichever chip answered -- the same probe order M5Unified uses.
//
// Also on the bus: the FT6336 touch at 0x38, driven through cap_touch.cpp
// once begin() has brought the rails up. The bus is SDA 21 / SCL 22, at
// 400 kHz (M5Stack's own rate for it).
//
// The order matters, same as the MeowKit's: rails first, then the
// panel/touch reset pulse (M5Core2::begin(), before tft.init()), so the
// panel hears a clean init as the first thing on its bus.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace M5Core2 {

// The bus, the power chip's rails, and the panel/touch reset pulse. Leaves
// the backlight at M5Stack's own boot brightness and the speaker amp off.
// Returns false if no power chip answered -- the screen will not come up
// then; the console says which chip was looked for.
bool begin();

// True if begin() found the v1.1's AXP2101 rather than the AXP192.
bool isV11();

// The backlight, 0..255 with 255 brightest: DCDC3's voltage (2500..3300 mV)
// on an AXP192, BLDO1's (2400..3300) on a v1.1 -- the same trick M5Stack's
// own ScreenBreath() uses, over I2C. Call from the loop task, or accept
// that Wire's own lock serialises it with the touch reads.
void setBacklight(uint8_t duty);

// The speaker amplifier (the AXP192's GPIO2, the v1.1's ALDO3).
void amp(bool on);

// The vibration motor (the AXP192's LDO3, the v1.1's DLDO1): a dumb ERM on a
// rail, so on/off only -- patterns are timed by the caller. begin() leaves it
// off, whatever an older build left in the battery-backed register.
void motor(bool on);

// The power chip's battery: false with no cell. `charging` is the chip's own
// charge flag, not a guess.
bool battery(uint8_t& pct, bool& charging);
void batteryLine(char* out, size_t n);   // "81% 4.12V", "USB", or "NONE"

// Every address that answers on the bus, on the console. For bring-up.
void scanBus();

}  // namespace M5Core2
