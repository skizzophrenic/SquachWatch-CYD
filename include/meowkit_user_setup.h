// SquachWatch-CYD -- TFT_eSPI user setup for the MeowKit (MeowKit-S3, the
// retail Kickstarter unit).
//
// ESP32-S3-WROOM-1-N16R8 (16 MB QIO flash, 8 MB OPI PSRAM) with a 320x240 IPS
// ST7789 (a 240x320 panel, held landscape), an FT6336 capacitive panel on the
// shared I2C bus (SDA 1, SCL 2), an AXP173 power chip feeding every rail, and
// a PCA9557 I/O expander (0x19) that owns the panel's CHIP SELECT and RESET.
// Neither of those is a GPIO, so TFT_eSPI gets -1 for both: meowkit_board.h
// pulses the reset, and once the SPI bus is up holds CS low for good. The
// panel is the only device on this SPI bus (the board's W25Q64 has its own
// pins, 9-11, and the SD card is SDMMC), so a CS held low costs nothing.
//
// The backlight (GPIO42) is ACTIVE-LOW and not given to TFT_eSPI: main.cpp
// drives it by LEDC with the pin's output inverted (MeowKit::backlightAttach).
//
// Pins from the maker's published v1.0.4 pin map, checked on the unit.
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / MeowKit-S3 / ST7789 320x240"
#define ST7789_DRIVER
#define TFT_WIDTH   240
#define TFT_HEIGHT  320

#define TFT_MISO  -1   // write-only: nothing to read the panel back on
#define TFT_MOSI  40
#define TFT_SCLK  41
#define TFT_CS    -1   // the PCA9557's IO1, held low from MeowKit::panelSelect() on
#define TFT_DC    39
#define TFT_RST   -1   // the PCA9557's IO0, pulsed by MeowKit::begin()

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SMOOTH_FONT

// SPI mode 0, as the maker runs this panel. TFT_eSPI picks mode 3 for every
// ST7789 otherwise, and with the chip select held low for good that is fatal:
// mode 3's clock idles HIGH, so setting the bus up gives the panel one stray
// rising edge, and every command after it arrives a bit out of step -- a lit
// but black screen, seen on the unit 2026-11-29. Mode 0 idles low, like the
// pin before the bus takes it.
#define TFT_SPI_MODE SPI_MODE0

// 40 MHz for the bring-up: pins 40/41 go through the GPIO matrix (the T-Deck
// runs these same two pins at 40). The maker's firmware writes at 80; try
// -DSPI_FREQUENCY=80000000 once the picture is known good.
#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    16000000

#define TFT_INVERSION_ON     // reference only: main.cpp's PANEL_NEEDS_INVERSION decides
