// Arduino pin names for ZLX-ESP32-2 (ESP32-C5-WROOM-1U-N8R8, 8 MB Flash, 8 MB PSRAM).
//
// Only the chip's own pins live here. Display, touch and SD pins live in
// include/zlx_esp32_2_user_setup.h so nothing here silently overrides TFT_eSPI.
#ifndef Pins_Arduino_h
#define Pins_Arduino_h

#include "soc/soc_caps.h"
#include <stdint.h>

#define PIN_LED 26
static const uint8_t LED_BUILTIN = PIN_LED;
#define BUILTIN_LED LED_BUILTIN
#define LED_BUILTIN LED_BUILTIN

static const uint8_t TX = 11;
static const uint8_t RX = 12;

// Note: ZLX-ESP32-2 wires GPIO13 to LCD Backlight and GPIO14 to LCD DC/RS.
static const uint8_t USB_DM = 13;
static const uint8_t USB_DP = 14;

static const uint8_t SDA = 4;
static const uint8_t SCL = 5;

// Shared hardware SPI bus: ST7789 LCD (CS 10) and microSD/TF card (CS 27)
static const uint8_t SS   = 27;
static const uint8_t MOSI = 7;
static const uint8_t MISO = 2;
static const uint8_t SCK  = 6;

static const uint8_t A0 = 1;
static const uint8_t A1 = 2;
static const uint8_t A2 = 3;
static const uint8_t A3 = 4;
static const uint8_t A4 = 5;
static const uint8_t A5 = 6;

// LP I2C and LP UART are fixed on the ESP32-C5
static const uint8_t LP_SDA = 4;
static const uint8_t LP_SCL = 5;
#define WIRE1_PIN_DEFINED
#define SDA1 LP_SDA
#define SCL1 LP_SCL
static const uint8_t LP_RX = 12;
static const uint8_t LP_TX = 11;

#endif /* Pins_Arduino_h */
