#pragma once
#include <stdint.h>

// P4 console on USB Serial/JTAG. UART0 uses the standard P4 pads.
static const uint8_t TX = 37, RX = 38;
static const uint8_t SDA = 7, SCL = 8;
// No board SPI bus is used by this display or its radio.
static const uint8_t SS = 0xff, MOSI = 0xff, MISO = 0xff, SCK = 0xff;

#define BOARD_HAS_SDIO_ESP_HOSTED
#define BOARD_SDIO_ESP_HOSTED_CLK   18
#define BOARD_SDIO_ESP_HOSTED_CMD   19
#define BOARD_SDIO_ESP_HOSTED_D0    14
#define BOARD_SDIO_ESP_HOSTED_D1    15
#define BOARD_SDIO_ESP_HOSTED_D2    16
#define BOARD_SDIO_ESP_HOSTED_D3    17
#define BOARD_SDIO_ESP_HOSTED_RESET 54
