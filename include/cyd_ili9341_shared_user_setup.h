// SquachWatch-CYD — TFT_eSPI setup for a 2.8" ILI9341 board whose touch chip
// shares the screen's wires (Freenove FNK0114F, and unbranded boards like it).
//
// The 2.8" CYD's panel, pins and backlight; only the XPT2046 moved, from the
// CYD's own 25/32/39 bus to the display's 12/13/14. On cyd-ili9341 the picture
// is right and touch is dead. Worked out and proven by jabone on their board
// (issue 105, a bit-banged probe of both wirings).
#pragma once

#define USER_SETUP_INFO    "SquachWatch-CYD / 2.8 inch / ILI9341, touch on the display bus"
#define ILI9341_DRIVER
// Portrait native. We rotate to landscape at runtime via setRotation(1).
#define TFT_WIDTH   240
#define TFT_HEIGHT  320
#define TFT_ROTATION 1

// SPI pins (canonical 2.8" CYD pinout, multiple sources)
#define TFT_MISO  12
#define TFT_MOSI  13
#define TFT_SCLK  14
#define TFT_CS    15
#define TFT_DC     2
#define TFT_RST   -1   // NO software reset — rely on power-on reset.
                       // Setting RST to a wrong GPIO can hold the panel in reset
                       // and produce a solid white screen.
#define TFT_BL    21

// The XPT2046 is on THIS bus with its chip select on 33, so TFT_eSPI drives it
// (RLPHANTOM_R's touch path in main.cpp). HSPI keeps the card's
// SPI.begin(18, 19, 23, 5) off the display's pins.
#define USE_HSPI_PORT
#define TOUCH_CS  33
#define SPI_TOUCH_FREQUENCY    2500000

// Backlight
#define TFT_BACKLIGHT_ON   1
#define PWM_FREQ           5000
#define PWM_MAX_DUTY       255

// SPI frequencies
// Guarded so [env:cyd-ili9341-fast] can override it with
// -DSPI_FREQUENCY=80000000 -- see cyd_user_setup.h for the full note on
// what that overclock costs and why there is no value between 40 and 80.
#ifndef SPI_FREQUENCY
#define SPI_FREQUENCY         40000000
#endif
#define SPI_READ_FREQUENCY    20000000

// Fonts. Only the built-in GLCD font (font 1) is loaded: nothing in
// this project ever calls setTextFont(), setFreeFont() or loadFont(),
// and there are no .vlw assets -- every screen uses font 1 via
// setTextSize(), and the one custom typeface (Bangers, on the ALERT
// and CLEAR headings) ships as its own glyph tables in
// include/bangers_font.h rather than through TFT_eSPI at all.
// LOAD_FONT2/4/6/7/8 and SMOOTH_FONT were ~11KB of glyph data plus the
// .vlw renderer that nothing could reach.
#define LOAD_GLCD
// And font 2, the 16-row proportional face, for the speech bubbles: the
// 6x8 font was a squint on a 2.4" screen and the only other size it comes
// in is double. About 3 KB of glyphs.
// NOTE: editing this file does not rebuild the library -- delete
// .pio/build/<env>/lib*/TFT_eSPI first, or the board runs the old config.
#define LOAD_FONT2

// ILI9341 is normal (non-inverted) polarity, RGB order -- the two
// lines that actually differ from cyd_user_setup.h's ST7789 config.
#define TFT_INVERSION_OFF
#define TFT_RGB_ORDER TFT_RGB
