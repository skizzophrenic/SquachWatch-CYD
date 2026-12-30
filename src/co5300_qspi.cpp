// SquachWatch-CYD -- the CO5300 over QSPI. See co5300_qspi.h.
#include "co5300_qspi.h"
#if defined(WS_S3_AMOLED175)
#include <Arduino.h>
#include <string.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>

namespace Co5300 {

#ifndef SQW_QSPI_HZ
#define SQW_QSPI_HZ 40000000
#endif
static const uint32_t QSPI_HZ = SQW_QSPI_HZ;   // 40 MHz is what the working bike-GPS build ran; 80 MHz is untried
static const uint8_t  CMD_1W = 0x02, CMD_4W = 0x32;
static const uint8_t  RAM_WRITE = 0x2C, RAM_CONTINUE = 0x3C;

static spi_device_handle_t   s_dev = nullptr;
static bool                  s_ready = false;
static bool                  s_inFlight = false;
static spi_transaction_ext_t s_tx;              // the one pixel transfer in flight
static uint16_t*             s_fill = nullptr;  // a DMA-capable run of one colour, for fillRect
static const size_t          FILL_PX = 2048;

// GFX Library for Arduino 1.6.9's co5300_init_operations, as a stream:
// register, byte count, milliseconds to wait after, the bytes. Sleep out
// (0x11), 0xFE 0x00 (user command set), 0xC4 0x80 (SPI mode control: quad),
// 16 bits a pixel (0x3A 0x55), CTRL display 1 (0x53 0x20), HBM brightness
// (0x63 0xFF), display on (0x29), normal brightness (0x51 0xD0), contrast
// enhancement off (0x58 0x00), then what the library's setRotation(0) and
// invertDisplay(false) send: MADCTL RGB (0x36 0x00) and inversion off (0x20).
static const uint8_t INIT[] = {
    0x11, 0, 120,
    0xFE, 1, 0,  0x00,
    0xC4, 1, 0,  0x80,
    0x3A, 1, 0,  0x55,
    0x53, 1, 0,  0x20,
    0x63, 1, 0,  0xFF,
    0x29, 0, 0,
    0x51, 1, 0,  0xD0,
    0x58, 1, 10, 0x00,
    0x36, 1, 0,  0x00,
    0x20, 0, 0,
};

bool ready() { return s_ready; }

void reinit() {
    if (!s_ready) return;
    for (size_t i = 0; i < sizeof INIT;) {
        const uint8_t reg = INIT[i], n = INIT[i + 1], ms = INIT[i + 2];
        writeReg(reg, INIT + i + 3, n);
        if (ms) delay(ms);
        i += 3 + n;
    }
}

// A one-lane command: `reg` in the address, `len` bytes after. Synchronous.
void writeReg(uint8_t reg, const uint8_t* data, size_t len) {
    if (!s_ready) return;
    wait();
    // Queued like the pixels, never polled: a polled send right behind a queued
    // one can wait for the bus for ever (see src/wio_l2.cpp, landed()).
    spi_transaction_ext_t t;
    memset(&t, 0, sizeof t);
    t.base.flags     = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    t.base.cmd       = CMD_1W;
    t.base.addr      = (uint32_t)reg << 8;
    t.command_bits   = 8;
    t.address_bits   = 24;
    if (len) {
        // Small, and the driver copies anything under four words into its
        // own DMA-safe space; INIT lives in flash, which DMA cannot read.
        uint8_t tmp[16];
        if (len > sizeof tmp) len = sizeof tmp;
        memcpy(tmp, data, len);
        t.base.tx_buffer = tmp;
        t.base.length    = 8 * len;
    }
    spi_device_transmit(s_dev, &t.base);
}

bool begin() {
    if (s_ready) return true;
    // The panel's reset, timed as the library's tftInit() does it.
    pinMode(IO_RST, OUTPUT);
    digitalWrite(IO_RST, HIGH);
    delay(10);
    digitalWrite(IO_RST, LOW);
    delay(200);
    digitalWrite(IO_RST, HIGH);
    delay(200);

    spi_bus_config_t bus;
    memset(&bus, 0, sizeof bus);
    bus.mosi_io_num     = IO_D0;
    bus.miso_io_num     = IO_D1;
    bus.sclk_io_num     = IO_SCLK;
    bus.quadwp_io_num   = IO_D2;
    bus.quadhd_io_num   = IO_D3;
    bus.data4_io_num    = -1;
    bus.data5_io_num    = -1;
    bus.data6_io_num    = -1;
    bus.data7_io_num    = -1;
    bus.max_transfer_sz = (int)(MAX_PIXELS * 2 + 8);
    bus.flags           = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS | SPICOMMON_BUSFLAG_QUAD;
    esp_err_t r = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (r != ESP_OK) { Serial.printf("[co5300] bus would not start: %d\n", (int)r); return false; }
    spi_device_interface_config_t dev;
    memset(&dev, 0, sizeof dev);
    dev.command_bits   = 0;      // set per transaction
    dev.address_bits   = 0;
    dev.mode           = 0;
    dev.clock_speed_hz = (int)QSPI_HZ;
    dev.spics_io_num   = IO_CS;
    dev.flags          = SPI_DEVICE_HALFDUPLEX;
    dev.queue_size     = 4;
    r = spi_bus_add_device(SPI2_HOST, &dev, &s_dev);
    if (r != ESP_OK) { Serial.printf("[co5300] device would not add: %d\n", (int)r); return false; }
    s_fill = (uint16_t*)heap_caps_malloc(FILL_PX * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    s_ready = true;
    reinit();
    // Everything outside the scaled canvas is never drawn again, so it has to
    // start black, and the controller's RAM powers up with noise in it.
    fillRect(0, 0, PANEL_W, PANEL_H, 0x0000);
    Serial.printf("[co5300] up: %dx%d over QSPI at %lu MHz, fill run %s\n", PANEL_W, PANEL_H,
                  (unsigned long)(QSPI_HZ / 1000000), s_fill ? "ready" : "NOT allocated");
#if defined(SQW_QSPI_TEST)
    // Bring-up only (-DSQW_QSPI_TEST=1): four quadrants of the whole panel,
    // five seconds, before anything else draws. Top-left red, top-right
    // green, bottom-left blue, bottom-right white. Says whether the direct
    // path puts the right colour in the right place with no frame push in the
    // picture: pink instead of white would be a byte-order fault, streaks on
    // the right edge a column-offset one.
    fillRect(0,   0,   232, 232, 0xF800);
    fillRect(234, 0,   232, 232, 0x07E0);
    fillRect(0,   234, 232, 232, 0x001F);
    fillRect(234, 234, 232, 232, 0xFFFF);
    Serial.println("[co5300] TEST: red | green over blue | white, for 5 s");
    delay(5000);
    fillRect(0, 0, PANEL_W, PANEL_H, 0x0000);
#endif
    return true;
}

void setWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    x0 += COL_OFFSET;
    x1 += COL_OFFSET;
    const uint8_t xs[4] = { (uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1 };
    const uint8_t ys[4] = { (uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1 };
    writeReg(0x2A, xs, 4);
    writeReg(0x2B, ys, 4);
}

void wait() {
    if (!s_inFlight) return;
    spi_transaction_t* done = nullptr;
    spi_device_get_trans_result(s_dev, &done, portMAX_DELAY);
    s_inFlight = false;
}

bool queuePixels(const uint16_t* dma, size_t count, bool first) {
    if (!s_ready || !count) return false;
    if (count > MAX_PIXELS) count = MAX_PIXELS;
    // As on the ST77922: memory write is opened with a bare 0x2C on one lane,
    // and every run of pixels after it goes behind 0x3C, continue. On the
    // wire that is what the library sends too (writeCommand(RAMWR), then
    // 0x32 with 0x3C in the address for the data).
    if (first) writeReg(RAM_WRITE, nullptr, 0);
    wait();
    memset(&s_tx, 0, sizeof s_tx);
    s_tx.base.flags     = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    s_tx.base.cmd       = CMD_4W;
    s_tx.base.addr      = (uint32_t)RAM_CONTINUE << 8;
    s_tx.command_bits   = 8;
    s_tx.address_bits   = 24;
    s_tx.base.tx_buffer = dma;
    s_tx.base.length    = count * 16;
    const esp_err_t r = spi_device_queue_trans(s_dev, &s_tx.base, portMAX_DELAY);
    if (r != ESP_OK) { Serial.printf("[co5300] queue failed: %d\n", (int)r); return false; }
    s_inFlight = true;
    return true;
}

void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t rgb565) {
    if (!s_ready || !s_fill || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PANEL_W) w = PANEL_W - x;
    if (y + h > PANEL_H) h = PANEL_H - y;
    if (w <= 0 || h <= 0) return;
    const uint16_t c = wire(rgb565);
    for (size_t i = 0; i < FILL_PX; i++) s_fill[i] = c;
    setWindow(x, y, x + w - 1, y + h - 1);
    size_t left = (size_t)w * (size_t)h;
    bool first = true;
    while (left) {
        const size_t n = left < FILL_PX ? left : FILL_PX;
        queuePixels(s_fill, n, first);
        first = false;
        left -= n;
    }
    wait();
}

void invert(bool on) { writeReg(on ? 0x21 : 0x20, nullptr, 0); }

void brightness(uint8_t level) { writeReg(0x51, &level, 1); }

void sleep(bool on) {
    if (on) {
        writeReg(0x28, nullptr, 0);
        writeReg(0x10, nullptr, 0);
        delay(120);
    } else {
        writeReg(0x11, nullptr, 0);
        delay(120);
        writeReg(0x29, nullptr, 0);
    }
}

}  // namespace Co5300
#endif  // WS_S3_AMOLED175
