// TFT_eSPI supplies the application canvas and fonts. src/wio_l2.cpp drives the panel.
#pragma once
#define USER_SETUP_INFO "SquachWatch / Wio Tracker L2 Pro"
#define ST7789_DRIVER
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define TFT_MISO -1
#define TFT_MOSI -1
#define TFT_SCLK -1
#define TFT_CS -1
#define TFT_DC -1
#define TFT_RST -1
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SMOOTH_FONT
#define SPI_FREQUENCY 40000000
#define SPI_READ_FREQUENCY 16000000
