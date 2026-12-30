// Seeed Wio Tracker L2 Pro. Wiring and sequencing follow the Meshtastic
// seeed_wio_tracker_L2 variant and device-ui LGFX_WIO_TRACKER_L2 configuration.
#if defined(WIO_TRACKER_L2_PRO)
#include "wio_l2.h"
#include <Arduino.h>
#include <Wire.h>
#include <LovyanGFX.hpp>

namespace WioL2 {
namespace {
constexpr uint8_t EXIO = 0x21, LIGHT = 0x2c, ADC = 0x48;
constexpr uint8_t LCD_CS = 1 << 4, LCD_POWER = 1 << 5, LCD_RESET = 1 << 6;
constexpr uint8_t TOUCH_RESET = 1, GPS_RESET = 1 << 1, AMP = 1 << 4;
constexpr uint8_t GPS = 1 << 5, SD_POWER = 1 << 6, DIVIDER = 1 << 7;
constexpr uint8_t POWER = GPS | SD_POWER | DIVIDER | TOUCH_RESET;
bool up, rails;
int16_t winX, winY, winW;

class Display : public lgfx::LGFX_Device {
    lgfx::Bus_SPI bus;
    lgfx::Panel_NV3031B lcd;
public:
    Display() {
        auto b = bus.config();
        b.spi_host = SPI3_HOST;
        b.spi_mode = 3;
        b.freq_write = 40000000;
        b.pin_sclk = 42;
        b.pin_io0 = 41; b.pin_io1 = 40; b.pin_io2 = 39; b.pin_io3 = 38;
        bus.config(b);
        lcd.setBus(&bus);
        auto p = lcd.config();
        p.pin_cs = 46;
        p.pin_rst = -1;
        p.memory_width = p.panel_width = PANEL_W;
        p.memory_height = p.panel_height = PANEL_H;
        // p.invert does nothing on this panel: see include/panel_colors.h.
        p.rgb_order = true;
        p.bus_shared = false;
        lcd.config(p);
        setPanel(&lcd);
    }
    void swapColors(bool swap) {
        auto p = lcd.config();
        p.rgb_order = !swap;
        lcd.config(p);
        lcd.setRotation(0);
    }
};
Display screen;

bool wr(uint8_t addr, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr);
    Wire.write(reg); Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool powerUp() {
    if (!Wire.begin(47, 48, 100000)) return false;
    // Set latches before changing direction. OTG and PA stay off. Hold INT
    // low through touch reset to select 0x5d, then return it to an input.
    if (!wr(EXIO, 2, LCD_CS | LCD_POWER) ||
        !wr(EXIO, 3, GPS | SD_POWER | DIVIDER | GPS_RESET) ||
        !wr(EXIO, 6, 0x87) || !wr(EXIO, 7, 0x04)) return false;
    delay(50);
    if (!wr(EXIO, 2, LCD_CS | LCD_POWER | LCD_RESET) ||
        !wr(EXIO, 3, POWER)) return false;
    delay(500);
    return wr(EXIO, 6, 0x8f);
}
}

bool begin() {
    if (up) return true;
    rails = powerUp();
    if (!rails) { Serial.println("[wio] TCA9535 power setup failed"); return false; }
    if (!wr(LIGHT, 0, 1) || !wr(LIGHT, 1, 1) || !wr(LIGHT, 2, 0) ||
        !wr(LIGHT, 4, 0x4e) || !wr(LIGHT, 5, 0xf0)) return false;
    for (uint8_t i = 0; i < 4; ++i) {
        if (!wr(LIGHT, 0x14 + i, 200) || !wr(LIGHT, 0x18 + i, 0)) return false;
    }
    if (!wr(LIGHT, 2, 0x0f) || !wr(LIGHT, 0x0f, 0x55)) return false;
    up = screen.init();
    screen.setRotation(0); // FramePush rotates into native panel coordinates.
    Serial.printf("[wio] NV3031B %s\n", up ? "ready" : "init failed");
    return up;
}

bool ready() { return up; }
void backlight(uint8_t duty) {
    if (!rails) return;
    for (uint8_t i = 0; i < 4; ++i) wr(LIGHT, 0x18 + i, duty);
}
bool wakePressed(uint32_t now) {
    static uint32_t sampledAt;
    static bool previous, stable;
    if (!rails || now - sampledAt < 25) return false;
    sampledAt = now;
    Wire.beginTransmission(EXIO); Wire.write(0); // input port 0, WAKE is P00
    if (Wire.endTransmission(false) || Wire.requestFrom(EXIO, (uint8_t)1) != 1) return false;
    const bool down = (Wire.read() & 1) == 0;
    const bool pressed = down && previous && !stable;
    if (down == previous) stable = down;
    previous = down;
    return pressed;
}
void amp(bool on) { if (rails) wr(EXIO, 3, on ? POWER | AMP : POWER); }
uint16_t batteryMv() {
    if (!rails) return 0;
    // ADS1115 AIN0, single conversion, +/-4.096 V, 128 SPS, 2:1 divider.
    Wire.beginTransmission(ADC);
    Wire.write(1); Wire.write(0xc3); Wire.write(0x83);
    if (Wire.endTransmission()) return 0;
    delay(9);
    Wire.beginTransmission(ADC); Wire.write(0);
    if (Wire.endTransmission(false) || Wire.requestFrom(ADC, (uint8_t)2) != 2) return 0;
    const uint16_t hi = Wire.read();
    const int16_t raw = (hi << 8) | Wire.read();
    return raw > 0 ? raw / 4 : 0;
}
void sleep() {
    if (!rails) return;
    if (up) screen.sleep();
    backlight(0);
    wr(LIGHT, 0, 0);
    wr(EXIO, 3, 0);
    wr(EXIO, 2, 0);
    rails = up = false;
}
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    if (up) screen.fillRect(x, y, w, h, c);
}
void invert(bool on) { if (up) screen.invertDisplay(on); }
void colorOrder(bool swap) { if (up) screen.swapColors(swap); }

void setWindow(int16_t x, int16_t y, int16_t right, int16_t) {
    winX = x; winY = y; winW = right - x + 1;
}
bool queuePixels(const uint16_t* wire, size_t count, bool) {
    if (!up || winW <= 0 || count % winW) return false;
    const int rows = count / winW;
    // By DMA: without it the library feeds the wire by hand, 64 bytes at a time,
    // and the wire stood idle for two thirds of a frame.
    screen.pushImageDMA(winX, winY, winW, rows, reinterpret_cast<const lgfx::swap565_t*>(wire));
    winY += rows;
    return true;
}
void pushFallback(const uint8_t* rgb332, int width, int height) {
    if (!up || !rgb332 || width != PANEL_H || height != PANEL_W) return;
    screen.setRotation(1);
    screen.pushImage(0, 0, width, height, reinterpret_cast<const lgfx::rgb332_t*>(rgb332));
    screen.setRotation(0);
}
void wait() {} // pushImage completes each chunk before returning.
} // namespace WioL2
#endif
