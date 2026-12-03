// TFT_eSPI setup for ZLX-ESP32-2: ESP32-C5-WROOM-1U-N8R8, 2.8" 240x320 ST7789
// (BGR color order, inversion OFF) sharing hardware SPI with microSD (CS 27).
// XPT2046 resistive touch is on an independent software SPI bus (GPIO 3/4/5/23/25),
// so TOUCH_CS is intentionally omitted here to keep TFT_eSPI off those pins.
#define USER_SETUP_INFO "SquachWatch-CYD / ZLX-ESP32-2 / ST7789"

#define ST7789_DRIVER
// For ST7789, ST7735, ILI9163 and GC9A01 ONLY, define the pixel width and height in portrait orientation
#define TFT_WIDTH   240
#define TFT_HEIGHT  320
#define TFT_INVERSION_OFF
// BGR: with RGB the colours came out swapped (seen 2026-10-12).
#define TFT_RGB_ORDER TFT_BGR

// LED back-light control pin
#define TFT_BL   13
#define TFT_BACKLIGHT_ON HIGH

#define TFT_MISO  2
#define TFT_MOSI  7
#define TFT_SCLK  6
#define TFT_CS    10
// Chip select control pin
#define TFT_DC    14
// Data Command control pin
#define TFT_RST   -1

#define LOAD_GLCD   // Font 1. Original Adafruit 8 pixel font needs ~1820 bytes in FLASH
#define LOAD_FONT2  // Font 2. Small 16 pixel high font, needs ~3534 bytes in FLASH, 96 characters
#define LOAD_FONT4  // Font 4. Medium 26 pixel high font, needs ~5848 bytes in FLASH, 96 characters
#define LOAD_FONT6  // Font 6. Large 48 pixel font, needs ~2666 bytes in FLASH, only characters 1234567890:-.apm
#define LOAD_FONT7  // Font 7. 7 segment 48 pixel font, needs ~2438 bytes in FLASH, only characters 1234567890:-.
#define LOAD_FONT8  // Font 8. Large 75 pixel font needs ~3256 bytes in FLASH, only characters 1234567890:-.
//#define LOAD_FONT8N // Font 8. Alternative to Font 8 above, slightly narrower, so 3 digits fit a 160 pixel TFT
#define LOAD_GFXFF  // FreeFonts. Include access to the 48 Adafruit_GFX free fonts FF1 to FF48 and custom fonts
#define SMOOTH_FONT

#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY  40000000 //#define SPI_FREQUENCY  20000000
#endif
#define SPI_READ_FREQUENCY  20000000
