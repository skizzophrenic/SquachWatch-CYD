// SquachWatch-CYD — TFT_eSPI user setup for the 1.54" Xiaozhi-style cube
// (the board ComPiXi ships as main/boards/compixi/compixi-cube-154).
//
// ESP32-S3 (N16R8: 16 MB flash, 8 MB OPI PSRAM), a 1.54" 240x240 ST7789 on
// SPI, no touch, three keys (BOOT 0, VOL+ 40, VOL- 39). Pins match the
// verified PotsWatch/PotsCharm xiaozhi-cube-154 env headers so one device
// can be flashed by either firmware without a pin map living in two places.
//
// No voice/battery defines here (unlike the PotsCharm header): this CYD
// build carries no voice stack, and nothing in this tree reads VOICE_* or
// BATT_* — see docs/XIAOZHI-ZHENGCHEN-154.md for the hardware boundaries.
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / Xiaozhi cube 1.54 / ST7789 240x240"
#define ST7789_DRIVER
#define TFT_WIDTH   240
#define TFT_HEIGHT  240
// Native portrait 240x240: no TFT_ROTATION (the CYD's landscape 1 is
// specific to its 240x320 glass).

#define TFT_MISO  -1
#define TFT_MOSI  10
#define TFT_SCLK  9
#define TFT_CS    14
#define TFT_DC    8
#define TFT_RST   18
// GPIO13 is the backlight, run by main.cpp's LEDC dimmer (BL_PIN_S3 for
// XIAOZHI_CUBE). TFT_eSPI is not given it, as on the StickS3.

#define TFT_INVERSION_ON

#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    16000000

// Fonts: only what this tree calls — font 1 everywhere, font 2 for the
// speech bubbles (Theme::bubbleFontOn). No GFXFF face is used.
#define LOAD_GLCD
#define LOAD_FONT2
