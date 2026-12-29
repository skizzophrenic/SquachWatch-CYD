// SquachWatch-CYD — TFT_eSPI setup for the M5Stack Core2 (ESP32-D0WDQ6-V3,
// 16 MB flash, 320x240 ILI9342C, FT6336 capacitive touch).
//
// Pulled in via -include in platformio.ini's [env:m5core2], ahead of
// TFT_eSPI's own User_Setup, so nothing in the library tree is edited.
//
// The panel is an ILI9342C: an ILI9341 with a wider supply range, the same
// command set as far as TFT_eSPI cares, and M5Stack's own TFT_eSPI fork for
// this board drives it with plain ILI9341_DRIVER (their In_eSPI_Setup.h).
// Pins from that same header, checked against the schematic: display on
// SCK 18 / MOSI 23 / MISO 38 with CS 5 and DC 15.
//
// No TFT_RST and no TFT_BL, both deliberately:
//   - the panel's reset line is the AXP192's own GPIO4 output (the v1.1's
//     ALDO2), not an ESP32 pin -- m5core2_board.cpp pulses it long before
//     tft.init() runs;
//   - the backlight is the AXP192's DCDC3 rail (the v1.1's BLDO1), so there
//     is no pin for TFT_eSPI (or LEDC) to drive, and applyBrightness()
//     talks to the PMIC instead.
//
// Touch is not on this bus either: an FT6336 on I2C (SDA 21, SCL 22, 0x38),
// the same bus as the power chip. See setup()'s M5CORE2 branch.
//
// The SD slot DOES share this bus, with its chip select on GPIO4.
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / M5Stack Core2 / ILI9342C"

#define ILI9341_DRIVER
#define TFT_WIDTH   240
#define TFT_HEIGHT  320
// Landscape (320 wide x 240 tall), the Core2's built-in orientation: the
// hardware buttons sit under the screen's short edge.
#define TFT_ROTATION 1

#define TFT_MISO  38
#define TFT_MOSI  23
#define TFT_SCLK  18
#define TFT_CS     5
#define TFT_DC    15
#define TFT_RST   -1   // driven by the power chip, not by an ESP32 pin

// The same fonts every other 240x320 CYD build loads, and no more.
#define LOAD_GLCD
#define LOAD_FONT2

// 40 MHz: the CYD ILI9341 builds' clock, and the rate M5Stack's own setup
// header names as reliable for this panel. Guarded like cyd_user_setup.h so
// an experimental build can override it with -DSPI_FREQUENCY=... without a
// duplicate header.
#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    16000000

// M5GFX (the library behind M5Unified's picture) turns inversion on for
// this panel; M5Core2's own TFT_eSPI fork does not. The live control point
// is PANEL_NEEDS_INVERSION in panel_colors.h -- the define here is dead
// code for choosing polarity and kept for reference only, same arrangement
// as the Freenove S3's header. If colours look wrong on the glass, flip
// the panel_colors.h constant (or the Settings INVERT row) -- not this.
#define TFT_INVERSION_ON
// Confirmed on the glass 2026-12-28: with RGB the channels come up swapped
// (red shows blue, blue shows red, green right) -- the ILI9342C wants BGR.
#define TFT_RGB_ORDER TFT_BGR
