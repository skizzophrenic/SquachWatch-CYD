// SquachWatch-CYD — the Waveshare ESP32-P4-WIFI6-Touch-LCD-4B's panel, touch and
// backlight, behind the Tab5Panel / Tab5Touch interface (tab5_panel.h) so the
// rest of the Tab5 build runs unchanged. See ws_p4_4b_board.h for the board.
//
// The bring-up is Waveshare's BSP (bsp_display_new_with_handles(), 3.0.1) in
// the same order: backlight PWM, D-PHY LDO, VO4 LDO, DSI bus, DBI command IO,
// the ST7703 driver over a DPI panel, reset, init. RGB565, one framebuffer.
#if defined(WS_P4_4B)
#include "tab5_panel.h"
#include "tab5_board.h"
#include "ws_p4_4b_board.h"
#include "gt911_touch.h"
#include <Arduino.h>
#include <esp_cache.h>
#include <esp_chip_info.h>
#include <esp_ldo_regulator.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_io.h>
#include <driver/ledc.h>
#include <driver/gpio.h>
#include <string.h>
#include <stdio.h>
#include "esp_lcd_st7703.h"

namespace {
bool      s_up = false;
uint16_t* s_fb = nullptr;
bool      s_flip = false;
bool      s_touch = false;
char      s_rev[8] = "?";
esp_lcd_panel_handle_t s_panel = nullptr;

const ledc_channel_t BL_CH    = LEDC_CHANNEL_0;
const ledc_timer_t   BL_TIMER = LEDC_TIMER_1;

bool backlightInit() {
    ledc_timer_config_t t = {};
    t.speed_mode = LEDC_LOW_SPEED_MODE;
    t.duty_resolution = LEDC_TIMER_10_BIT;
    t.timer_num = BL_TIMER;
    t.freq_hz = 5000;
    t.clk_cfg = LEDC_AUTO_CLK;
    if (ledc_timer_config(&t) != ESP_OK) return false;
    ledc_channel_config_t c = {};
    c.gpio_num = WS4B_LCD_BL;
    c.speed_mode = LEDC_LOW_SPEED_MODE;
    c.channel = BL_CH;
    c.intr_type = LEDC_INTR_DISABLE;
    c.timer_sel = BL_TIMER;
    c.duty = 0;                    // dark until the first frame is in
    c.hpoint = 0;
    c.flags.output_invert = 1;     // the light is ACTIVE LOW
    return ledc_channel_config(&c) == ESP_OK;
}

bool ldo(int chan, int mv) {
    esp_ldo_channel_handle_t h = nullptr;
    esp_ldo_channel_config_t cfg = {};
    cfg.chan_id = chan;
    cfg.voltage_mv = mv;
    const esp_err_t e = esp_ldo_acquire_channel(&cfg, &h);
    if (e != ESP_OK) Serial.printf("[ws4b] LDO %d (%d mV): %s\n", chan, mv, esp_err_to_name(e));
    return e == ESP_OK;
}

// Logical pixel (lx, ly) of the app's picture covers native columns
// [s_x0[lx], s_x0[lx+1]) and rows [s_y0[ly], s_y0[ly+1]).
uint16_t s_x0[TAB5_LOGICAL_W + 1];
uint16_t s_y0[TAB5_LOGICAL_H + 1];

}  // namespace

// Shared with ws4b_blit.cpp and ws4b_display.cpp.
namespace Ws4bMap {
uint16_t x0(int32_t lx) { return s_x0[lx]; }
uint16_t y0(int32_t ly) { return s_y0[ly]; }
}

namespace Tab5Panel {

bool begin() {
    if (s_up) return true;
    for (int32_t i = 0; i <= TAB5_LOGICAL_W; i++) s_x0[i] = WS4B_PIC_X + (i * WS4B_PIC_NUM) / WS4B_PIC_DEN;
    for (int32_t i = 0; i <= TAB5_LOGICAL_H; i++) s_y0[i] = WS4B_PIC_Y + (i * WS4B_PIC_NUM) / WS4B_PIC_DEN;

    if (!backlightInit()) Serial.println("[ws4b] backlight PWM did not set up");
    if (!ldo(WS4B_DSI_LDO_CHAN, WS4B_DSI_LDO_MV)) return false;   // VDD_MIPI_DPHY
    ldo(4, 3300);                                                  // VO4, as the BSP does

    esp_lcd_dsi_bus_handle_t bus = nullptr;
    esp_lcd_dsi_bus_config_t bc = {};
    bc.bus_id = 0;
    bc.num_data_lanes = WS4B_DSI_LANES;
    bc.phy_clk_src = (mipi_dsi_phy_clock_source_t)0;   // default, as the BSP passes
    bc.lane_bit_rate_mbps = WS4B_DSI_LANE_MBPS;
    esp_err_t e = esp_lcd_new_dsi_bus(&bc, &bus);
    if (e != ESP_OK) { Serial.printf("[ws4b] DSI bus: %s\n", esp_err_to_name(e)); return false; }

    esp_lcd_panel_io_handle_t io = nullptr;
    esp_lcd_dbi_io_config_t dc = {};
    dc.virtual_channel = 0;
    dc.lcd_cmd_bits = 8;
    dc.lcd_param_bits = 8;
    e = esp_lcd_new_panel_io_dbi(bus, &dc, &io);
    if (e != ESP_OK) { Serial.printf("[ws4b] DBI io: %s\n", esp_err_to_name(e)); return false; }

    // ST7703_720_720_PANEL_60HZ_DPI_CONFIG(RGB565), spelled out for C++.
    static esp_lcd_dpi_panel_config_t dpi = {};
    dpi.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi.dpi_clock_freq_mhz = 38;
    dpi.virtual_channel = 0;
    dpi.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
    dpi.num_fbs = 1;
    dpi.video_timing.h_size = WS4B_NATIVE_W;
    dpi.video_timing.v_size = WS4B_NATIVE_H;
    dpi.video_timing.hsync_back_porch = 50;
    dpi.video_timing.hsync_pulse_width = 20;
    dpi.video_timing.hsync_front_porch = 50;
    dpi.video_timing.vsync_back_porch = 20;
    dpi.video_timing.vsync_pulse_width = 4;
    dpi.video_timing.vsync_front_porch = 20;
    dpi.flags.use_dma2d = true;

    static st7703_vendor_config_t vc = {};
    vc.flags.use_mipi_interface = 1;
    vc.mipi_config.dsi_bus = bus;
    vc.mipi_config.dpi_config = &dpi;

    esp_lcd_panel_dev_config_t pc = {};
    pc.bits_per_pixel = 16;
    pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    pc.reset_gpio_num = WS4B_LCD_RST;
    pc.vendor_config = &vc;
    e = esp_lcd_new_panel_st7703(io, &pc, &s_panel);
    if (e != ESP_OK) { Serial.printf("[ws4b] ST7703 panel: %s\n", esp_err_to_name(e)); return false; }
    if ((e = esp_lcd_panel_reset(s_panel)) != ESP_OK) { Serial.printf("[ws4b] panel reset: %s\n", esp_err_to_name(e)); return false; }
    if ((e = esp_lcd_panel_init(s_panel)) != ESP_OK)  { Serial.printf("[ws4b] panel init: %s\n", esp_err_to_name(e)); return false; }

    void* fb = nullptr;
    e = esp_lcd_dpi_panel_get_frame_buffer(s_panel, 1, &fb);
    if (e != ESP_OK || !fb) { Serial.printf("[ws4b] no framebuffer: %s\n", esp_err_to_name(e)); return false; }
    s_fb = static_cast<uint16_t*>(fb);
    memset(s_fb, 0, (size_t)WS4B_NATIVE_W * WS4B_NATIVE_H * 2);
    sync(s_fb, (uint32_t)WS4B_NATIVE_W * WS4B_NATIVE_H * 2);
    s_up = true;
    // Lit here, as M5GFX's init lights the Tab5: the app only ever lowers it
    // (to 24 across the radio start) and sets the user's level later, so a
    // panel left at duty 0 would look exactly like a dead one.
    backlight(160);

    // Touch: reset low, then up, then the driver's own wake dance and probe.
    pinMode(WS4B_TP_RST, OUTPUT);
    digitalWrite(WS4B_TP_RST, LOW);
    delay(10);
    digitalWrite(WS4B_TP_RST, HIGH);
    delay(60);
    s_touch = Gt911::begin();

    esp_chip_info_t ci;
    esp_chip_info(&ci);
    snprintf(s_rev, sizeof s_rev, "v%u.%u", (unsigned)(ci.revision / 100), (unsigned)(ci.revision % 100));
    Serial.printf("[ws4b] panel up: ST7703 720x720, framebuffer %p, picture %dx%d at y %d, touch %s, chip %s\n",
                  s_fb, WS4B_PIC_W, WS4B_PIC_H, WS4B_PIC_Y, s_touch ? "GT911" : "NONE", s_rev);
    return true;
}

bool      up()          { return s_up; }
bool      hasTouch()    { return s_up && s_touch; }
uint16_t* frameBuffer() { return s_fb; }
uint32_t  lineBytes()   { return WS4B_NATIVE_W * 2; }

void sync(const void* p, uint32_t bytes) {
    esp_cache_msync((void*)p, bytes,
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

void backlight(uint8_t duty) {
    // 0..255 onto the 10-bit timer; output_invert makes duty the ON time.
    // This panel reads black at low duty: the app's "dim" (24, across the radio
    // start and the RADIO UPDATE prompt) was a dead screen at 420 of 1023 on the
    // bench. So anything above 0 starts at WS4B_BL_MIN and the app's scale fills
    // the rest up to 1023; 0 is still off.
    const uint32_t out = duty == 0 ? 0
        : WS4B_BL_MIN + ((uint32_t)duty * (1023 - WS4B_BL_MIN)) / 255;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BL_CH, out);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BL_CH);
}

void setFlip(bool on) {
    s_flip = on;
#if WS4B_PIC_H < WS4B_NATIVE_H
    // Wide only: the picture sits one row lower when flipped (bands of 157
    // and 158), so black both bands plus the row the picture just left. The
    // caller invalidates the blit and repaints the picture over the rest.
    if (s_fb) {
        const size_t row = WS4B_NATIVE_W, top = WS4B_PIC_Y + 1, bot = WS4B_PIC_Y + WS4B_PIC_H - 1;
        memset(s_fb, 0, top * row * 2);
        memset(s_fb + bot * row, 0, (WS4B_NATIVE_H - bot) * row * 2);
        sync(s_fb, top * row * 2);
        sync(s_fb + bot * row, (WS4B_NATIVE_H - bot) * row * 2);
    }
#endif
}
bool flipped() { return s_flip; }
const char* panelName() { return "ST7703"; }
const char* touchName() { return s_touch ? "GT911" : "NONE"; }
const char* chipRev()   { return s_rev; }

}  // namespace Tab5Panel

namespace Tab5Touch {

// The GT911 reports native 720x720 pixels. The app wants TAB5_PANEL_W x H
// pixels (divided by TAB5_SCALE in main.cpp), so: native -> logical through
// the picture's scale (2 square, 9/8 wide), then logical * TAB5_SCALE. In the
// wide layout a touch in the black bands above and below the picture is no
// touch at all; the square picture covers the whole glass, so it never is.
bool read(int16_t& x, int16_t& y) {
    if (!s_up || !s_touch) return false;
    uint16_t nx, ny;
    if (!Gt911::read(nx, ny)) return false;
    if (s_flip) { nx = (WS4B_NATIVE_W - 1) - nx; ny = (WS4B_NATIVE_H - 1) - ny; }
    if (nx < WS4B_PIC_X || nx >= WS4B_PIC_X + WS4B_PIC_W ||
        ny < WS4B_PIC_Y || ny >= WS4B_PIC_Y + WS4B_PIC_H) return false;
    // The exact inverse of the blit's spans (logical i draws on native
    // [i*NUM/DEN, (i+1)*NUM/DEN)): the largest i whose span starts at or
    // before n. For the square's 2/1 this is n/2.
    const int32_t lx = (((int32_t)nx - WS4B_PIC_X) * WS4B_PIC_DEN + WS4B_PIC_DEN - 1) / WS4B_PIC_NUM;
    const int32_t ly = (((int32_t)ny - WS4B_PIC_Y) * WS4B_PIC_DEN + WS4B_PIC_DEN - 1) / WS4B_PIC_NUM;
    x = (int16_t)(lx * TAB5_SCALE);
    y = (int16_t)(ly * TAB5_SCALE);
    return true;
}

}  // namespace Tab5Touch

#endif  // WS_P4_4B
