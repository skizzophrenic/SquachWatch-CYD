// SquachWatch-CYD -- the MeowKit-S3's board glue (env:meowkit).
//
// Everything on this board that is not a plain GPIO sits on one I2C bus
// (SDA 1, SCL 2, 100 kHz), and two chips on it decide whether anything else
// works at all:
//
//   AXP173 (0x34)  the power chip. DCDC1 and LDO2/3/4 feed the board's 3.3 V
//                  rails, the battery is its, and its PEK input is the power
//                  button (a short press is an interrupt flag; a long press
//                  is the chip's own power-off, in hardware).
//   PCA9557 (0x19) an 8-bit I/O expander holding the lines the S3 ran out of:
//                  IO0 panel reset, IO1 panel chip select, IO2 the W25Q64's
//                  chip select, IO3 the speaker amplifier's enable (NS4150B,
//                  active high), IO6 the touch controller's reset.
//
// Also on the bus: FT6336 touch 0x38, ES8311 codec 0x18, ES7210 mic ADC 0x41,
// PCF8563 RTC 0x51, BMI270 IMU 0x68, SHT30 0x44, ST25R3916 NFC 0x50. Only the
// touch and the codec are used here.
//
// The order matters: rails first, then the expander, then the panel's reset
// and chip select, and only then tft.init() -- the panel has no other way to
// be selected. MeowKit::begin() does all of it, from setup(), before init.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace MeowKit {

// Pins that are real GPIOs (the maker's v1.0.4 map, checked on the unit).
static const int PIN_SDA = 1, PIN_SCL = 2;
static const int PIN_BL = 42;                       // active LOW
static const int PIN_BTN_A = 6, PIN_BTN_B = 4;      // active low, pulled up
static const int PIN_JOY_UP = 12, PIN_JOY_DOWN = 18, PIN_JOY_LEFT = 17, PIN_JOY_RIGHT = 8;
static const int PIN_SD_CLK = 47, PIN_SD_CMD = 48, PIN_SD_D0 = 21;
static const int PIN_LED = 38;                      // one WS2812
static const int PIN_I2S_MCK = 15, PIN_I2S_BCK = 14, PIN_I2S_WS = 13, PIN_I2S_DOUT = 16;

// Rails, expander, panel reset and chip select, touch reset. Leaves the
// backlight dark. Returns false if the power chip or the expander did not
// answer (the screen will not come up then; the console says which).
bool begin();

// The backlight on LEDC channel `ch`, with the pin's output inverted in the
// GPIO matrix, so the firmware's usual duty (0 off .. 255 full) is right on
// an active-low pin and every existing ledcWrite() needs no change.
void backlightAttach(uint8_t ch);

// The speaker amplifier (expander IO3). Over I2C: call from the loop task,
// or accept that Wire's own lock serialises it with the touch reads.
void amp(bool on);

// The AXP173's battery: false with no cell. `charging` is the chip's own
// charge flag, not a guess.
bool battery(uint8_t& pct, bool& charging);
void batteryLine(char* out, size_t n);   // "81% 4.12V", "USB", or "NONE"

// True once per short press of the power button (the AXP173's PEK flag),
// read at most every 100 ms; clears the flag.
bool powerButtonPressed(uint32_t now);

// Everything off, through the power chip. The power button turns it back on.
void powerOff();

// Every address that answers on the bus, on the console. For bring-up.
void scanBus();

}  // namespace MeowKit
