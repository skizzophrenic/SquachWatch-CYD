// SquachWatch-CYD — TFT_eSPI user setup for the Wireless-Tag WT32-SC01
// (ESP32-WROVER, 3.5" 320x480 ST7796 on SPI, FT6336U capacitive touch on I2C).
// Pins verified on a physical board (LovyanGFX config in the WYRM Holocron
// project): SCLK 14, MOSI 13, MISO 12, DC 21, CS 15, RST 22, BL 23, touch
// SDA 18 / SCL 19 (0x38). Colours: panel runs RGB, no inversion (LovyanGFX
// invert=false, rgb_order=false); INVERT in Settings flips it if it looks wrong.
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / WT32-SC01 / ST7796 / FT6336"
#define ST7796_DRIVER

#define TFT_WIDTH   320
#define TFT_HEIGHT  480

#define TFT_MISO  12
#define TFT_MOSI  13
#define TFT_SCLK  14
#define TFT_CS    15
#define TFT_DC    21
#define TFT_RST   22
#define TFT_BL    23

#define TFT_BACKLIGHT_ON   1
#define PWM_FREQ           5000
#define PWM_MAX_DUTY       255

#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    16000000

#define LOAD_GLCD
#define LOAD_FONT2

#define TFT_RGB_ORDER TFT_RGB
