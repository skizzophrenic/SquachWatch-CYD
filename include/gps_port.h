// SquachWatch-CYD: the receive side of one UART and nothing else, for the GPS a
// plain CYD finds on its P3 socket (gps_find.h).
//
// The Arduino port takes close to 2 KB of heap whatever its buffer: an event
// queue, five locks, a ring of its own. With a card in, NEWSROOM up and
// WARDRIVE on that was half of what a CYD had left (measured 2026-12-30, 4.1 KB).
// This is the buffer and one interrupt. Classic ESP32 only, UART2.
//
// The interrupt is an ordinary one, not in IRAM: while the flash is being
// written it waits, the chip's own 128 bytes fill, and a sentence may be lost.
// Its checksum says so and the next second says it again.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <driver/uart.h>
#include <hal/uart_ll.h>
#include <soc/uart_periph.h>
#include <esp_intr_alloc.h>

namespace GpsPort {

static uint8_t*          s_buf  = nullptr;
static uint16_t          s_mask = 0;            // the size less one; a power of two
static volatile uint16_t s_head = 0, s_tail = 0;
static intr_handle_t     s_intr = nullptr;

static void onBytes(void*) {
    const uint32_t why = uart_ll_get_intsts_mask(&UART2);
    uint16_t h = s_head;
    for (uint32_t n = uart_ll_get_rxfifo_len(&UART2); n; n--) {
        uint8_t c;
        uart_ll_read_rxfifo(&UART2, &c, 1);
        const uint16_t nx = (uint16_t)((h + 1) & s_mask);
        if (nx != s_tail) { s_buf[h] = c; h = nx; }      // full: the newest is let go
    }
    s_head = h;
    uart_ll_clr_intsts_mask(&UART2, why);
}

inline bool isOpen() { return s_buf != nullptr; }

inline void close() {
    if (s_intr) {
        uart_ll_disable_intr_mask(&UART2, UART_LL_INTR_MASK);
        esp_intr_free(s_intr);                            // from the core that made it: loop()'s
        s_intr = nullptr;
    }
    free(s_buf);
    s_buf = nullptr;
}

// size: a power of two. False when there was no room, and then nothing is held.
inline bool open(uint32_t baud, int rxPin, uint16_t size) {
    close();
    s_buf = (uint8_t*)malloc(size);
    if (!s_buf) return false;
    s_mask = (uint16_t)(size - 1);
    s_head = s_tail = 0;
    uart_config_t c = {};
    c.baud_rate = (int)baud;
    c.data_bits = UART_DATA_8_BITS;
    c.parity    = UART_PARITY_DISABLE;
    c.stop_bits = UART_STOP_BITS_1;
    c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    c.source_clk = UART_SCLK_APB;
    bool ok = uart_param_config(UART_NUM_2, &c) == ESP_OK &&
              uart_set_pin(UART_NUM_2, UART_PIN_NO_CHANGE, rxPin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK;
    uart_ll_disable_intr_mask(&UART2, UART_LL_INTR_MASK);
    uart_ll_clr_intsts_mask(&UART2, UART_LL_INTR_MASK);
    uart_ll_set_rxfifo_full_thr(&UART2, 64);              // half full, or...
    uart_ll_set_rx_tout(&UART2, 20);                      // ...quiet for two letters
    ok = ok && esp_intr_alloc(uart_periph_signal[2].irq, 0, onBytes, nullptr, &s_intr) == ESP_OK;
    if (!ok) { close(); return false; }
    uart_ll_ena_intr_mask(&UART2, UART_INTR_RXFIFO_FULL | UART_INTR_RXFIFO_TOUT);
    return true;
}

// The next letter, or -1.
inline int read() {
    const uint16_t t = s_tail;
    if (!s_buf || t == s_head) return -1;
    const uint8_t c = s_buf[t];
    s_tail = (uint16_t)((t + 1) & s_mask);
    return c;
}

}  // namespace GpsPort
