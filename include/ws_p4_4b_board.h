// SquachWatch-CYD — Waveshare ESP32-P4-WIFI6-Touch-LCD-4B board facts.
//
// The 4B builds as the Tab5 (-DTAB5, so the app, its layouts, the C6
// radio over ESP-Hosted and the RADIO UPDATE all come along) plus WS_P4_4B for
// what differs, the way the Waveshare C5 boards build as the NM-CYD-C5. The
// Tab5's M5GFX panel, its blit and its fallbacks are swapped for ws4b_*.cpp;
// tab5_radio.cpp keeps everything but its power switch and its pins.
//
// Sources (2026-11-30): Waveshare's BSP waveshare/esp32_p4_wifi6_touch_lcd_4b
// 3.0.1 (include/bsp/*.h), Waveshare's ESP32-P4-WIFI6-Touch-LCD-4B pin table
// at docs.waveshare.com, and the waveshare/esp_lcd_st7703 2.0.0 driver.
//
//   Panel   4" 720x720 IPS, ST7703 on MIPI-DSI, 2 lanes at 480 Mbps, DPI 38 MHz.
//           D-PHY powered from the P4's LDO channel 3 at 2.5 V. Reset GPIO27.
//   Light   GPIO26, ACTIVE LOW (0 = full on).
//   Touch   GT911 on I2C SDA 7 / SCL 8, reset GPIO23, INT not wired.
//   Radio   ESP32-C6-MINI-1U on SDIO slot 1; CHIP_PU on GPIO54. No power switch.
//   USB     "USB TO UART" is a CH343P on UART0 (console + flashing); the OTG
//           port is the P4's own USB.
//
// GPIO8-13 are I2S and the touch's SCL here -- the Tab5's SDIO pins. A Tab5
// image on this board drives them as SDIO; that is why it came up dark.
#pragma once

// ---- The glass ---------------------------------------------------------------
#define WS4B_NATIVE_W 720
#define WS4B_NATIVE_H 720

// ---- Backlight floor -------------------------------------------------------------
// Raw 10-bit duty that any nonzero app brightness starts from. Bench 2026-11-30/12-01:
// 420 of 1023 read as a black screen, 775 and 1023 were readable. 775 is the lowest
// value seen readable, so it is the floor until a lower one is measured.
#ifndef WS4B_BL_MIN
#define WS4B_BL_MIN   775
#endif

// ---- Where the app's picture lands ---------------------------------------------
// Square (the default): the app draws 360x360 and each pixel becomes 2x2, the
// whole glass. -DWS4B_WIDE: the Tab5's 640x360 scaled 9/8 to the full width,
// 720x405, centred top to bottom (one logical pixel in eight is two native
// pixels wide and tall). Either way the mapping is nearest neighbour.
#if defined(WS4B_WIDE)
#define WS4B_PIC_NUM  9
#define WS4B_PIC_DEN  8
#else
#define WS4B_PIC_NUM  2
#define WS4B_PIC_DEN  1
#endif
#define WS4B_PIC_W    (TAB5_LOGICAL_W * WS4B_PIC_NUM / WS4B_PIC_DEN)   // 720
#define WS4B_PIC_H    (TAB5_LOGICAL_H * WS4B_PIC_NUM / WS4B_PIC_DEN)   // 720 (wide: 405)
#define WS4B_PIC_X    ((WS4B_NATIVE_W - WS4B_PIC_W) / 2)               // 0
#define WS4B_PIC_Y    ((WS4B_NATIVE_H - WS4B_PIC_H) / 2)               // 0 (wide: 157)

// ---- Pins ----------------------------------------------------------------------
#define WS4B_LCD_RST     27
#define WS4B_LCD_BL      26
#define WS4B_I2C_SDA      7
#define WS4B_I2C_SCL      8
#define WS4B_TP_RST      23
#define WS4B_C6_RESET    54

#define WS4B_DSI_LANES        2
#define WS4B_DSI_LANE_MBPS  480
#define WS4B_DSI_LDO_CHAN     3
#define WS4B_DSI_LDO_MV    2500
