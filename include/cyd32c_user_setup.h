// DSQWatch — TFT_eSPI setup for the 3.2" capacitive CYD (Sunton
// ESP32-2432S032C): an ST7789 on HSPI 12/13/14, backlight on 27, and a GT911
// capacitive panel on I2C rather than an XPT2046 -- so no TOUCH_CS: GPIO33 is
// the touch chip's SDA here, and TFT_eSPI must never drive it.
//
// Pulled in via -include in platformio.ini's [env:cyd32c], ahead of TFT_eSPI's
// own User_Setup, so nothing in the library tree is edited. The panel's
// inversion is set in panel_colors.h, not by the define below.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once

#define USER_SETUP_INFO    "DSQWatch / Sunton 3.2 inch capacitive (ESP32-2432S032C) / ST7789"

#define ST7789_DRIVER
#define TFT_WIDTH   240
#define TFT_HEIGHT  320

#define USE_HSPI_PORT
#define TFT_MISO  12
#define TFT_MOSI  13
#define TFT_SCLK  14
#define TFT_CS    15
#define TFT_DC     2
#define TFT_RST   -1   // NO software reset — rely on power-on reset.
#define TFT_BL    27
#define TFT_BACKLIGHT_ON HIGH


// The same fonts every other CYD build loads, and no more: flash is tight.
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SMOOTH_FONT

// 80 MHz, as the 2.8" ST7789 runs (cyd-fast).
#define SPI_FREQUENCY         80000000
#define SPI_READ_FREQUENCY    20000000
#define SPI_TOUCH_FREQUENCY    2500000

#define TFT_INVERSION_ON
#define TFT_RGB_ORDER TFT_BGR
