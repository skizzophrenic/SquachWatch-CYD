#ifdef DIYMALLS_P443
#include "tab5_board.h"
#include "tab5_panel.h"
#include <Arduino.h>
#include <Wire.h>
#include <esp_cache.h>
#include <esp_check.h>
#include <esp_chip_info.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_ldo_regulator.h>

extern "C" esp_err_t diymalls_send_commands(esp_lcd_panel_io_handle_t io);
namespace {
uint16_t *pixels;
bool flip, touch;
char revision[12];
constexpr uint8_t gt911 = 0x5d;
constexpr int panelReset = 5;
constexpr int backlightPin = 23;

esp_err_t startDisplay() {
    static esp_ldo_channel_handle_t ldo;
    esp_ldo_channel_config_t power{};
    power.chan_id = 3;
    power.voltage_mv = 2500;
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&power, &ldo), "panel", "LDO");
    esp_lcd_dsi_bus_handle_t bus;
    esp_lcd_dsi_bus_config_t lanes{};
    lanes.num_data_lanes = 2;
    lanes.lane_bit_rate_mbps = 750;
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&lanes, &bus), "panel", "DSI");
    esp_lcd_panel_io_handle_t io;
    esp_lcd_dbi_io_config_t dbi{};
    dbi.lcd_cmd_bits = dbi.lcd_param_bits = 8;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(bus, &dbi, &io), "panel", "DBI");
    pinMode(panelReset, OUTPUT);
    digitalWrite(panelReset, LOW);
    delay(20);
    digitalWrite(panelReset, HIGH);
    delay(120);
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 1, nullptr, 0), "panel", "reset");
    delay(120);
    uint8_t mode = 0x55;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, 0x3a, &mode, 1), "panel", "RGB565");
    ESP_RETURN_ON_ERROR(diymalls_send_commands(io), "panel", "ST7701");
    esp_lcd_dpi_panel_config_t dpi{};
    dpi.dpi_clock_freq_mhz = 34;
    dpi.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
    dpi.num_fbs = 1;
    auto &t = dpi.video_timing;
    t.h_size = TAB5_NATIVE_W;
    t.v_size = TAB5_NATIVE_H;
    t.hsync_back_porch = t.hsync_front_porch = 42;
    t.hsync_pulse_width = 12;
    t.vsync_back_porch = 8;
    t.vsync_pulse_width = 2;
    t.vsync_front_porch = 166;
    esp_lcd_panel_handle_t panel;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_dpi(bus, &dpi, &panel), "panel", "DPI");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), "panel", "scanout");
    return esp_lcd_dpi_panel_get_frame_buffer(panel, 1, (void**)&pixels);
}

bool readRegister(uint16_t reg, uint8_t *buf, size_t len) {
    Wire1.beginTransmission(gt911);
    Wire1.write(reg >> 8);
    Wire1.write((uint8_t)reg);
    if (Wire1.endTransmission(false) || Wire1.requestFrom(gt911, len) != len) return false;
    return Wire1.readBytes(buf, len) == len;
}
}
namespace Tab5Panel {
bool begin() {
    if (pixels) return true;
    pinMode(backlightPin, OUTPUT);
    digitalWrite(backlightPin, LOW);
    if (startDisplay() != ESP_OK) return false;
    uint8_t id[4]{};
    touch = Wire1.begin(SDA, SCL, 400000) && readRegister(0x8140, id, sizeof(id)) && memcmp(id, "911", 3) == 0;
    esp_chip_info_t info;
    esp_chip_info(&info);
    snprintf(revision, sizeof(revision), "v%u.%u", info.revision / 100, info.revision % 100);
    backlight(180);
    Serial.printf("[diymalls] ST7701 800x480, GT911 %.4s, P4 %s\n", (char*)id, revision);
    return true;
}
bool up() { return pixels; }
bool hasTouch() { return touch; }
uint16_t* frameBuffer() { return pixels; }
uint32_t lineBytes() { return TAB5_NATIVE_W * 2; }
void sync(const void* p, uint32_t n) {
    esp_cache_msync((void*)p, n, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}
void backlight(uint8_t duty) { analogWrite(backlightPin, duty); }
void setFlip(bool on) { flip = on; }
bool flipped() { return flip; }
const char* panelName() { return "ST7701"; }
const char* touchName() { return touch ? "GT911" : "NONE"; }
const char* chipRev() { return revision; }
}
namespace Tab5Touch {
bool read(int16_t& x, int16_t& y) {
    static bool down;
    static int16_t lastX, lastY;
    uint8_t status;
    if (!touch || !readRegister(0x814e, &status, 1)) return false;
    // Read a fresh GT911 report once and acknowledge it. Between reports
    // the last position stays valid until the controller reports release.
    if (status & 0x80) {
        uint8_t point[5];
        down = (status & 15) && readRegister(0x814f, point, sizeof(point));
        if (down) {
            lastX = point[3] | (point[4] << 8);
            lastY = TAB5_PANEL_H - 1 - (point[1] | (point[2] << 8));
        }
        Wire1.beginTransmission(gt911);
        const uint8_t clear[] = {0x81, 0x4e, 0};
        Wire1.write(clear, sizeof(clear));
        Wire1.endTransmission();
    }
    x = flip ? TAB5_PANEL_W - 1 - lastX : lastX;
    y = flip ? TAB5_PANEL_H - 1 - lastY : lastY;
    return down;
}
}
#endif
