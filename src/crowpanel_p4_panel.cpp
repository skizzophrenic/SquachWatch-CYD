#if defined(TAB5) && defined(CROWPANEL_P4)
#include "tab5_panel.h"
#include "tab5_board.h"
#include "gt911_touch.h"
#include <Arduino.h>
#include <esp_cache.h>
#include <esp_chip_info.h>
#include <esp_ldo_regulator.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <stdio.h>

namespace {
const int      BL_PIN  = 31;
const uint32_t BL_HZ   = 20000;
const uint8_t  BL_BITS = 10;

bool      s_up = false;
bool      s_bl = false;
bool      s_flip = false;
uint16_t* s_fb = nullptr;
char      s_rev[8] = "?";
esp_lcd_panel_handle_t s_panel = nullptr;

struct InitCmd { uint8_t cmd; uint8_t data; uint8_t len; uint16_t delayMs; };
const InitCmd EK79007_INIT[] = {
    { 0xB2, 0x10, 1, 0 },
    { 0x80, 0x8B, 1, 0 },
    { 0x81, 0x78, 1, 0 },
    { 0x82, 0x84, 1, 0 },
    { 0x83, 0x88, 1, 0 },
    { 0x84, 0xA8, 1, 0 },
    { 0x85, 0xE3, 1, 0 },
    { 0x86, 0x88, 1, 0 },
    { 0x11, 0x00, 0, 120 },
};

bool fail(const char* what, esp_err_t e) {
    Serial.printf("[crowp4] %s: %s\n", what, esp_err_to_name(e));
    return false;
}
}

namespace Tab5Panel {

bool begin() {
    if (s_up) return true;
    esp_ldo_channel_handle_t ldo3 = nullptr;
    esp_ldo_channel_config_t l3 = {};
    l3.chan_id = 3;
    l3.voltage_mv = 2500;
    esp_err_t e = esp_ldo_acquire_channel(&l3, &ldo3);
    if (e != ESP_OK) return fail("LDO3 (DSI PHY)", e);

    esp_lcd_dsi_bus_handle_t bus = nullptr;
    esp_lcd_dsi_bus_config_t bc = {};
    bc.bus_id = 0;
    bc.num_data_lanes = 2;
    bc.phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT;
    bc.lane_bit_rate_mbps = 900;
    e = esp_lcd_new_dsi_bus(&bc, &bus);
    if (e != ESP_OK) return fail("DSI bus", e);

    esp_lcd_panel_io_handle_t io = nullptr;
    esp_lcd_dbi_io_config_t ic = {};
    ic.virtual_channel = 0;
    ic.lcd_cmd_bits = 8;
    ic.lcd_param_bits = 8;
    e = esp_lcd_new_panel_io_dbi(bus, &ic, &io);
    if (e != ESP_OK) return fail("DBI io", e);

    esp_lcd_dpi_panel_config_t dc = {};
    dc.virtual_channel = 0;
    dc.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dc.dpi_clock_freq_mhz = 51;
    dc.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
    dc.num_fbs = 1;
    dc.video_timing.h_size = TAB5_NATIVE_W;
    dc.video_timing.v_size = TAB5_NATIVE_H;
    dc.video_timing.hsync_back_porch = 160;
    dc.video_timing.hsync_pulse_width = 70;
    dc.video_timing.hsync_front_porch = 160;
    dc.video_timing.vsync_back_porch = 23;
    dc.video_timing.vsync_pulse_width = 10;
    dc.video_timing.vsync_front_porch = 12;
    e = esp_lcd_new_panel_dpi(bus, &dc, &s_panel);
    if (e != ESP_OK) return fail("DPI panel", e);

    esp_lcd_panel_io_tx_param(io, 0x01, nullptr, 0);
    delay(20);
    for (const InitCmd& c : EK79007_INIT) {
        e = esp_lcd_panel_io_tx_param(io, c.cmd, c.len ? &c.data : nullptr, c.len);
        if (e != ESP_OK) return fail("EK79007 init", e);
        if (c.delayMs) delay(c.delayMs);
    }
    e = esp_lcd_panel_init(s_panel);
    if (e != ESP_OK) return fail("panel init", e);

    void* fb = nullptr;
    e = esp_lcd_dpi_panel_get_frame_buffer(s_panel, 1, &fb);
    if (e != ESP_OK || !fb) return fail("framebuffer", e);
    s_fb = static_cast<uint16_t*>(fb);
    memset(s_fb, 0, (size_t)TAB5_NATIVE_W * TAB5_NATIVE_H * 2);
    sync(s_fb, (uint32_t)TAB5_NATIVE_W * TAB5_NATIVE_H * 2);
    s_up = true;

    s_bl = ledcAttach(BL_PIN, BL_HZ, BL_BITS);
    if (!s_bl) Serial.println("[crowp4] backlight PWM did not attach");

    esp_chip_info_t ci;
    esp_chip_info(&ci);
    snprintf(s_rev, sizeof s_rev, "v%u.%u", (unsigned)(ci.revision / 100), (unsigned)(ci.revision % 100));

    const bool touch = Gt911::begin();
    Serial.printf("[crowp4] panel up: EK79007 %dx%d, framebuffer %p, touch %s, chip %s\n",
                  TAB5_NATIVE_W, TAB5_NATIVE_H, s_fb, touch ? "GT911" : "NONE", s_rev);
    return true;
}

bool      up()          { return s_up; }
bool      hasTouch()    { return s_up && Gt911::present(); }
uint16_t* frameBuffer() { return s_fb; }
uint32_t  lineBytes()   { return (uint32_t)TAB5_NATIVE_W * 2; }

void sync(const void* p, uint32_t bytes) {
    esp_cache_msync((void*)p, bytes,
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

void backlight(uint8_t duty) {
    if (!s_bl) return;
    const uint32_t top = (1u << BL_BITS) - 1;
    ledcWrite(BL_PIN, duty == 0 ? 0 : 100 + (uint32_t)duty * (top - 100) / 255);
}

void setFlip(bool on) { s_flip = on; }
bool flipped() { return s_flip; }
const char* panelName() { return "EK79007"; }
const char* touchName() { return Gt911::present() ? "GT911" : "NONE"; }
const char* chipRev()   { return s_rev; }

}

namespace Tab5Touch {

bool read(int16_t& x, int16_t& y) {
    if (!s_up) return false;
    uint16_t tx, ty;
    if (!Gt911::read(tx, ty)) return false;
    int32_t px = tx, py = ty;
    if (s_flip) { px = (TAB5_PANEL_W - 1) - px; py = (TAB5_PANEL_H - 1) - py; }
    x = (int16_t)px;
    y = (int16_t)py;
    return true;
}

}
#endif
