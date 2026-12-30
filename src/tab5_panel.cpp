#if defined(TAB5) && !defined(CROWPANEL_P4)
#include "tab5_panel.h"
#include "tab5_board.h"
#include "tab5_battery.h"
#include <Arduino.h>
#include <M5GFX.h>
#include <lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>
#include <esp_cache.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_ops.h>
#include <esp_timer.h>
#include <string.h>
#include <esp_chip_info.h>
#include <stdio.h>

namespace {
M5GFX     s_gfx;
bool      s_up = false;
uint16_t* s_fb = nullptr;
uint32_t  s_lineBytes = 0;
bool      s_flip = false;
const char* s_panel = "?";
const char* s_touch = "?";
char      s_rev[8] = "?";

// The two pictures (hidden(), show()).
struct Peek : lgfx::Panel_DSI {                          // M5GFX keeps the driver's handle to itself
    static esp_lcd_panel_handle_t handle(lgfx::Panel_DSI* p) { return p->*(&Peek::_disp_panel_handle); }
};
esp_lcd_panel_handle_t s_dpi = nullptr;
uint16_t* s_two[2] = { nullptr, nullptr };
bool      s_pair = false;                                // both are there and the driver says when it refreshes
int       s_shown = 0;
volatile uint32_t s_turns = 0;                           // refreshes so far
volatile uint32_t s_turnAt = 0;                          // and when, in us
uint32_t  s_tradedAt = 0;
bool      s_letGo = true;                                // the glass is done with the hidden one

bool IRAM_ATTR refreshed(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t*, void*) {
    s_turns = s_turns + 1; s_turnAt = (uint32_t)esp_timer_get_time();
    return false;
}
bool waitLetGo() {
    // The driver takes the picture for the next refresh as the one before
    // ends, and says so just after: one that ended as we traded may have taken
    // the old picture again, so it has to be a clear moment later.
    const uint32_t from = micros();
    while (!s_letGo) {
        if ((int32_t)(s_turnAt - s_tradedAt) > 100) { s_letGo = true; break; }
        if (micros() - from > 60000) return false;
        delay(1);
    }
    return true;
}
}

namespace Tab5Panel {

bool begin() {
    if (s_up) return true;
    // M5GFX's autodetect: expanders, the touch FW version probe that tells
    // the ST7123 from the ST7121 (lane speed differs, the DSI ID does not),
    // the DSI bus, the panel's own init list, the framebuffer in PSRAM.
    if (!s_gfx.init() || s_gfx.getBoard() != m5gfx::board_t::board_M5Tab5) {
        Serial.printf("[tab5] M5GFX did not find the panel (board %d)\n", (int)s_gfx.getBoard());
        return false;
    }
    s_gfx.setRotation(TAB5_ROTATION);
    // The panel object is Panel_ST7123 : Panel_DSI, whose config_detail holds
    // the DPI framebuffer the DSI engine scans out. Rows are the native
    // (portrait) width, padded to a word, as Panel_DSI::init() lays them.
    auto* dsi = static_cast<lgfx::Panel_DSI*>(s_gfx.getPanel());
    s_fb = static_cast<uint16_t*>(dsi->config_detail().buffer);
    s_lineBytes = ((TAB5_NATIVE_W * 16 / 8) + 3) & ~3u;
    if (!s_fb) {
        Serial.println("[tab5] M5GFX gave no framebuffer");
        return false;
    }
    s_up = true;
    {
        s_dpi = Peek::handle(dsi);
        void *a = nullptr, *b = nullptr;
        esp_lcd_dpi_panel_event_callbacks_t cb = {};
        cb.on_frame_buf_complete = refreshed;
        if (s_dpi && esp_lcd_dpi_panel_get_frame_buffer(s_dpi, 2, &a, &b) == ESP_OK && a == s_fb && b &&
            esp_lcd_dpi_panel_register_event_callbacks(s_dpi, &cb, nullptr) == ESP_OK) {
            const uint32_t was = s_turns; delay(100);
            s_two[0] = (uint16_t*)a; s_two[1] = (uint16_t*)b;
            s_pair = s_turns - was >= 2;
            Serial.printf("[tab5] %s: %u refreshes in 100 ms\n", s_pair ? "no tearing, two pictures" : "one picture", (unsigned)(s_turns - was));
        } else Serial.println("[tab5] one picture: the driver gave no second");
    }
    // Which of the three Tab5 panels M5GFX picked, told apart by the DSI
    // timing it set for each (M5GFX.cpp, the board_M5Tab5 branch): ST7121 at
    // 70 MHz, ILI9881C with a 140 back porch, ST7123 otherwise.
    {
        const auto det = dsi->config_detail();
        if (det.dpi_freq_mhz == 70)           { s_panel = "ST7121";   s_touch = "ST7123"; }
        else if (det.hsync_back_porch == 140) { s_panel = "ILI9881C"; s_touch = "GT911"; }
        else                                  { s_panel = "ST7123";   s_touch = "ST7123"; }
        if (!s_gfx.touch()) s_touch = "NONE";
        esp_chip_info_t ci;
        esp_chip_info(&ci);
        snprintf(s_rev, sizeof s_rev, "v%u.%u", (unsigned)(ci.revision / 100), (unsigned)(ci.revision % 100));
        Serial.printf("[tab5] screen %s, touch %s, chip %s\n", s_panel, s_touch, s_rev);
    }
    // The radio's power switch is bit 0 of the second expander's output
    // register, and M5GFX's init leaves it ON. Off here, so the ESP32-C6
    // starts fresh when Tab5Radio::begin() powers it, and draws nothing until
    // then. A P4 reset alone does not reset the C6: after a brownout
    // (2026-10-19, on a hub port) it kept sniffing through every reboot and
    // each boot browned out sooner, during this very init.
    // The speaker's amp too: that init leaves it on, hissing. sound.cpp turns
    // it on for as long as a sound lasts.
    lgfx::i2c::bitOff(1, TAB5_PI4IOE1, 0x05, 1u << 1, 100000);
    if (!lgfx::i2c::bitOff(1, 0x44, 0x05, 1u << 0, 100000).has_value())
        Serial.println("[tab5] the radio's power bit would not clear");
    Serial.printf("[tab5] panel up: %dx%d rot %d, framebuffer %p (%u B/line), touch %s\n",
                  (int)s_gfx.width(), (int)s_gfx.height(), (int)s_gfx.getRotation(), s_fb,
                  (unsigned)s_lineBytes, s_gfx.touch() ? "yes" : "NO");
    return true;
}

bool      up()          { return s_up; }
M5GFX&    gfx()         { return s_gfx; }
bool      hasTouch()    { return s_up && s_gfx.touch() != nullptr; }
uint16_t* frameBuffer() { return s_fb; }
uint32_t  lineBytes()   { return s_lineBytes; }

uint16_t* hidden(int& which) {
    which = 0;
    if (!s_pair) return s_fb;
    if (!waitLetGo()) {                                  // it stopped saying: the first picture, from now on
        Serial.println("[tab5] the refresh went quiet: one picture");
        direct(); s_pair = false;
        return s_fb;
    }
    which = 1 - s_shown;
    return s_two[which];
}
void show() {
    if (!s_pair) return;
    const int k = 1 - s_shown;
    // A picture of the driver's own is not copied, only pointed at. One row is
    // named for it to write back; the rest was, by sync().
    if (esp_lcd_panel_draw_bitmap(s_dpi, 0, 0, TAB5_NATIVE_W, 1, s_two[k]) != ESP_OK) return;
    s_tradedAt = (uint32_t)esp_timer_get_time(); s_letGo = false; s_shown = k;
}
void direct() {
    if (!s_pair || s_shown == 0) return;
    waitLetGo();
    const size_t all = (size_t)s_lineBytes * TAB5_NATIVE_H;
    memcpy(s_two[0], s_two[1], all);
    sync(s_two[0], all);
    show();
}

void sync(const void* p, uint32_t bytes) {
    // The framebuffer is in PSRAM behind the P4's cache; the DSI DMA reads
    // memory. Rows are 1440 bytes and not cache-line aligned, so UNALIGNED
    // lets the call round the range out to whole lines.
    esp_cache_msync((void*)p, bytes,
                    ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_TYPE_DATA | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

void backlight(uint8_t duty) {
    if (s_up) s_gfx.setBrightness(duty);
}

void setFlip(bool on) { s_flip = on; }
bool flipped() { return s_flip; }
const char* panelName() { return s_panel; }
const char* touchName() { return s_touch; }
const char* chipRev()   { return s_rev; }

bool readPower(uint16_t& mv, int16_t& ma) {
    // An INA226 at 0x41, on the expanders' bus. Sixteen readings averaged,
    // 1.1 ms each, over and over on its own.
    static const uint8_t AT = 0x41;
    static bool set = false;
    if (!s_up) return false;
    if (!set) {
        uint8_t id[2] = { 0, 0 };
        if (!lgfx::i2c::readRegister(1, AT, 0xFF, id, 2, 400000).has_value() || id[0] != 0x22 || id[1] != 0x60) return false;
        const uint8_t cfg[3] = { 0x00, 0x45, 0x27 };
        if (!lgfx::i2c::transactionWrite(1, AT, cfg, 3, 400000).has_value()) return false;
        set = true;
        delay(40);                                  // the first average
    }
    uint8_t v[2], c[2];
    if (!lgfx::i2c::readRegister(1, AT, 0x02, v, 2, 400000).has_value() ||
        !lgfx::i2c::readRegister(1, AT, 0x01, c, 2, 400000).has_value()) return false;
    mv = Tab5Battery::mvFromRaw((uint16_t)(v[0] << 8 | v[1]));
    ma = Tab5Battery::maFromRaw((int16_t)(c[0] << 8 | c[1]));
    return true;
}

}  // namespace Tab5Panel

namespace Tab5Touch {

bool read(int16_t& x, int16_t& y) {
    if (!s_up) return false;
    lgfx::touch_point_t tp;
    if (s_gfx.getTouch(&tp, 1) < 1) return false;
    int32_t tx = tp.x, ty = tp.y;
    // M5GFX stays at TAB5_ROTATION; the half turn is ours (see setFlip).
    if (s_flip) { tx = (TAB5_PANEL_W - 1) - tx; ty = (TAB5_PANEL_H - 1) - ty; }
    if (tx < -32000) tx = -32000; if (tx > 32000) tx = 32000;
    if (ty < -32000) ty = -32000; if (ty > 32000) ty = 32000;
    x = (int16_t)tx;
    y = (int16_t)ty;
    return true;
}

}  // namespace Tab5Touch
#endif  // TAB5
