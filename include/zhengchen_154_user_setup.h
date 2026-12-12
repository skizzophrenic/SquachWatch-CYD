// SquachWatch-CYD — TFT_eSPI user setup for the 1.54" zhengchen board
// (xiaozhi-esp32 main/boards/zhengchen/1.54tft-wifi).
//
// ESP32-S3 (16 MB flash, 8 MB OPI PSRAM), a 1.54" 240x240 ST7789 on SPI, no
// touch, three keys (BOOT 0, VOL+ 10, VOL- 39). Pins match the verified
// PotsWatch/PotsCharm zhengchen-154 env headers so one device can be
// flashed by either firmware without a pin map living in two places.
//
// Trap kept visible on purpose: the shared default VOL+ pin (40) is
// TFT_DC on this board. The env MUST pass -DCUBE_KEY_UP=10 (it does).
//
// No voice/battery defines here (unlike the PotsCharm header): this CYD
// build carries no voice stack, and nothing in this tree reads VOICE_*,
// BATT_* or POTS_SEED_PHRASE — see docs/XIAOZHI-ZHENGCHEN-154.md.
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / zhengchen 1.54 / ST7789 240x240"
#define ST7789_DRIVER
#define TFT_WIDTH   240
#define TFT_HEIGHT  240
// Native portrait 240x240: no TFT_ROTATION.

#define TFT_MISO  -1
#define TFT_MOSI  41
#define TFT_SCLK  42
#define TFT_CS    21
#define TFT_DC    40
#define TFT_RST   45
// GPIO20 is the backlight, run by main.cpp's LEDC dimmer (BL_PIN_S3 for
// XIAOZHI_ZHENGCHEN). TFT_eSPI is not given it, as on the StickS3.

#define TFT_INVERSION_ON

#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    16000000

#define LOAD_GLCD
#define LOAD_FONT2
