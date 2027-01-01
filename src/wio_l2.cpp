// Seeed Wio Tracker L2 Pro. Wiring and sequencing follow the Meshtastic
// seeed_wio_tracker_L2 variant and device-ui LGFX_WIO_TRACKER_L2 configuration.
#if defined(WIO_TRACKER_L2_PRO)
#include "wio_l2.h"
#include <Arduino.h>
#include <Wire.h>
#include "i2c_free.h"
#include <string.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include "frame_push.h"

namespace WioL2 {
namespace {
constexpr uint8_t EXIO = 0x21, LIGHT = 0x2c, ADC = 0x48;
constexpr uint8_t LCD_CS = 1 << 4, LCD_POWER = 1 << 5, LCD_RESET = 1 << 6;
constexpr uint8_t TOUCH_RESET = 1, GPS_RESET = 1 << 1, AMP = 1 << 4;
constexpr uint8_t GPS = 1 << 5, SD_POWER = 1 << 6, DIVIDER = 1 << 7;
constexpr uint8_t POWER = GPS | SD_POWER | DIVIDER | TOUCH_RESET;
bool up, rails;

// The panel, an NV3031B on a four-lane bus of its own. A command is 0x02 with
// the register in a 24-bit address, all on one lane; pixels are 0x32 with
// "memory write" there, and four lanes after it. The start-up sequence is
// LovyanGFX's (Panel_NV3031B, FreeBSD licence, (c) its authors), which drove
// this panel here until 2026-12-30. Its sender stood and watched the wire, on
// the core that draws; this one queues a piece and sleeps until it has gone.
constexpr int IO_CS = 46, IO_CLK = 42, IO_D0 = 41, IO_D1 = 40, IO_D2 = 39, IO_D3 = 38;
constexpr int QSPI_HZ = 40000000;
constexpr size_t MAX_PIXELS = 0x4000, FILL_PX = 512;
constexpr uint8_t PAUSE = 0x80;                 // or'ed into the count: milliseconds to wait follow the bytes
const uint8_t INIT[] = {
    0xFD, 2, 0x06, 0x08,
    0x60, 1, 0x0C,
    0x61, 2, 0x07, 0x04,
    0xB4, 1, 0x01,
    0xB1, 3, 0x0F, 0x02, 0x03,
    0xB5, 4, 0x02, 0x02, 0x0A, 0x14,
    0xB6, 5, 0x44, 0x01, 0x9F, 0x00, 0x02,
    0xDF, 1, 0x11,
    0x67, 1, 0x21,
    0x68, 4, 0x90, 0x4F, 0x27, 0x21,
    0xE1, 2, 0x20, 0x69,
    0xE4, 2, 0x69, 0x20,
    0xE2, 6, 0x10, 0x12, 0x12, 0x30, 0x39, 0x3F,
    0xE5, 6, 0x3F, 0x33, 0x2D, 0x12, 0x12, 0x10,
    0xE0, 8, 0x06, 0x06, 0x0B, 0x12, 0x11, 0x11, 0x0E, 0x19,
    0xE3, 8, 0x19, 0x13, 0x14, 0x14, 0x14, 0x12, 0x08, 0x05,
    0xE6, 2, 0x00, 0xFF,
    0xE7, 6, 0x01, 0x04, 0x03, 0x03, 0x00, 0x12,
    0xE8, 3, 0x00, 0x70, 0x00,
    0xEC, 1, 0x54,
    0xFD, 2, 0xFA, 0xFC,
    0x3A, 1, 0x55,                              // 16-bit colour
    0x11, 0 | PAUSE, 100,                       // awake
    0x29, 1, 0x00,                              // on, with the empty byte this chip wants after it
};
spi_device_handle_t dev = nullptr;
// What is on the wire: a piece is three sends, its rows, "memory write" and the
// pixels. EVERYTHING goes through the driver's queue. A polled send right behind
// a queued one can wait for the bus for ever when the interrupt is on the other
// core (espressif/esp-idf#18527, fixed there 2026-09-17, not in the IDF this is
// built with): this board stopped dead that way within minutes, 2026-12-30.
spi_transaction_ext_t tx[3];
int onWire = 0;
uint16_t* fillRun = nullptr;
int16_t winX0, winX1, winY;

void landed() {
    spi_transaction_t* done = nullptr;
    for (; onWire; onWire--) spi_device_get_trans_result(dev, &done, portMAX_DELAY);
}
bool send(uint8_t cmd, uint8_t r, uint32_t mode, const void* data, size_t len) {
    spi_transaction_ext_t& t = tx[onWire];
    memset(&t, 0, sizeof t);
    t.base.flags = mode | SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    t.base.cmd = cmd; t.base.addr = (uint32_t)r << 8;
    t.command_bits = 8; t.address_bits = 24;
    t.base.length = 8 * len;
    if (len && len <= 4) { t.base.flags |= SPI_TRANS_USE_TXDATA; memcpy(t.base.tx_data, data, len); }
    else t.base.tx_buffer = len ? data : nullptr;
    const esp_err_t e = spi_device_queue_trans(dev, &t.base, portMAX_DELAY);
    if (e != ESP_OK) { Serial.printf("[wio] the panel's queue: %d\n", (int)e); return false; }
    onWire++;
    return true;
}
void reg(uint8_t r, const uint8_t* data = nullptr, size_t len = 0) {
    if (!dev) return;
    landed();
    uint8_t tmp[12];                            // INIT is in flash, where DMA can't read
    if (len > sizeof tmp) len = sizeof tmp;
    if (len) memcpy(tmp, data, len);
    send(0x02, r, 0, tmp, len);
    landed();
}
void span(uint8_t r, int16_t a, int16_t b) {
    const uint8_t v[4] = { (uint8_t)(a >> 8), (uint8_t)a, (uint8_t)(b >> 8), (uint8_t)b };
    reg(r, v, 4);
}
bool panelUp() {
    spi_bus_config_t bus;
    memset(&bus, 0, sizeof bus);
    bus.mosi_io_num = IO_D0; bus.miso_io_num = IO_D1; bus.sclk_io_num = IO_CLK;
    bus.quadwp_io_num = IO_D2; bus.quadhd_io_num = IO_D3;
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = MAX_PIXELS * 2 + 8;
    bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS | SPICOMMON_BUSFLAG_QUAD;
    esp_err_t e = spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO);
    if (e != ESP_OK) { Serial.printf("[wio] the panel's bus would not start: %d\n", (int)e); return false; }
    spi_device_interface_config_t d;
    memset(&d, 0, sizeof d);
    d.mode = 3; d.clock_speed_hz = QSPI_HZ; d.spics_io_num = IO_CS;
    d.flags = SPI_DEVICE_HALFDUPLEX; d.queue_size = 3;
    e = spi_bus_add_device(SPI3_HOST, &d, &dev);
    if (e != ESP_OK) { dev = nullptr; Serial.printf("[wio] the panel would not add: %d\n", (int)e); return false; }
    fillRun = (uint16_t*)heap_caps_malloc(FILL_PX * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    reg(0x00);                                  // a nothing first: it settles the bus
    for (size_t i = 0; i < sizeof INIT;) {
        const uint8_t r = INIT[i], n = INIT[i + 1] & ~PAUSE; const bool pause = INIT[i + 1] & PAUSE;
        reg(r, INIT + i + 2, n);
        i += 2 + n;
        if (pause) delay(INIT[i++]);
    }
    return fillRun != nullptr;
}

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
    // Three goes: after a crash one of the chips can still be holding the line (i2c_free.h).
    for (uint8_t go = 0; go < 3 && !rails; go++) {
        if (go) { Wire.end(); delay(20); }
        const uint8_t held = i2cFree(47, 48);
        if (held) Serial.printf("[wio] the I2C line was held, free after %u clocks\n", (unsigned)held);
        rails = powerUp();
    }
    if (!rails) { Serial.println("[wio] TCA9535 power setup failed"); return false; }
    if (!wr(LIGHT, 0, 1) || !wr(LIGHT, 1, 1) || !wr(LIGHT, 2, 0) ||
        !wr(LIGHT, 4, 0x4e) || !wr(LIGHT, 5, 0xf0)) return false;
    for (uint8_t i = 0; i < 4; ++i) {
        if (!wr(LIGHT, 0x14 + i, 200) || !wr(LIGHT, 0x18 + i, 0)) return false;
    }
    if (!wr(LIGHT, 2, 0x0f) || !wr(LIGHT, 0x0f, 0x55)) return false;
    up = panelUp();
    colorOrder(false);     // upright: FramePush turns the picture into the panel's own coordinates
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
// A restart of the board leaves the card's power on, and some cards never answer
// again after one (a DEF CON badge's 1 GB, 2027-01-01). P02 is the slot's own
// switch, low with a card in. Its wires are let go first, or they feed the card.
bool cardRestart() {
    if (!rails) return false;
    Wire.beginTransmission(EXIO); Wire.write(0);
    if (Wire.endTransmission(false) || Wire.requestFrom(EXIO, (uint8_t)1) != 1 || (Wire.read() & 4)) return false;
    for (uint8_t pin = 1; pin <= 3; pin++) pinMode(pin, INPUT);
    const bool off = wr(EXIO, 3, POWER & ~SD_POWER);
    delay(400);
    const bool on = wr(EXIO, 3, POWER);
    delay(50);
    return off && on;
}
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
    if (up) reg(0x10);
    backlight(0);
    wr(LIGHT, 0, 0);
    wr(EXIO, 3, 0);
    wr(EXIO, 2, 0);
    rails = up = false;
}
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    if (!up || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PANEL_W) w = PANEL_W - x;
    if (y + h > PANEL_H) h = PANEL_H - y;
    if (w <= 0 || h <= 0) return;
    landed();
    const int some = (int)w * h < (int)FILL_PX ? w * h : FILL_PX;
    for (int i = 0; i < some; i++) fillRun[i] = (uint16_t)(c << 8 | c >> 8);
    setWindow(x, y, x + w - 1, y + h - 1);
    for (const int rows = FILL_PX / w; h > 0; h -= rows) queuePixels(fillRun, (size_t)w * (h < rows ? h : rows), false);
    landed();
}
void invert(bool on) { if (up) reg(on ? 0x21 : 0x20); }
void colorOrder(bool swap) {
    const uint8_t v = swap ? 0xC8 : 0xC0;
    if (up) reg(0x36, &v, 1);
}

void setWindow(int16_t x, int16_t y, int16_t right, int16_t) {
    winX0 = x; winX1 = right; winY = y;
    if (up) span(0x2A, x, right);
}
// Whole rows of the window, from memory DMA can read. Each piece names the rows
// it goes to, and it is on its way when this returns: wait() before the memory
// is used again.
bool queuePixels(const uint16_t* wire, size_t count, bool) {
    const int w = winX1 - winX0 + 1;
    if (!up || w <= 0 || !count || count % w || count > MAX_PIXELS) return false;
    const int rows = count / w, last = winY + rows - 1;
    const uint8_t at[4] = { (uint8_t)(winY >> 8), (uint8_t)winY, (uint8_t)(last >> 8), (uint8_t)last };
    landed();
    winY += rows;
    return send(0x02, 0x2B, 0, at, 4) && send(0x02, 0x2C, 0, nullptr, 0) && send(0x32, 0x2C, SPI_TRANS_MODE_QIO, wire, count * 2);
}
void wait() { landed(); }
// A landscape frame, a row of the panel at a time: for when the push can't.
void pushFallback(const uint8_t* rgb332, int width, int height) {
    if (!up || !rgb332 || width != PANEL_H || height != PANEL_W) return;
    landed();
    setWindow(0, 0, PANEL_W - 1, PANEL_H - 1);
    for (int py = 0; py < PANEL_H; py++) {
        landed();
        for (int px = 0; px < PANEL_W; px++) fillRun[px] = FramePush::rgb332Wire(rgb332[(PANEL_W - 1 - px) * width + py]);
        queuePixels(fillRun, PANEL_W, false);
    }
    landed();
}
} // namespace WioL2
#endif
