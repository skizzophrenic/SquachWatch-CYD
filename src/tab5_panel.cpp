#if defined(TAB5) && !defined(CROWPANEL_P4)
#include "tab5_panel.h"
#include "tab5_board.h"
#include "tab5_battery.h"
#include <Arduino.h>
#include <M5GFX.h>
#include <lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>
#include <esp_cache.h>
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
