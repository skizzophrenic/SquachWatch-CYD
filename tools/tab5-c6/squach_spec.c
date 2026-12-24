/*
 * SquachWatch spectrum extension for the ESP-Hosted co-processor (ESP32-C6).
 *
 * SPECTRUM on the Tab5: the P4 asks for a hop, this tunes the receiver to a
 * WiFi channel, takes a few short raw captures of what the air sounds like
 * there and sends them over. All the maths is the P4's (src/spectrum_engine.cpp,
 * the same code the CYD and the S3 boards run on their own radios).
 *
 * The capture mechanism -- the "dump engine" that copies the receiver's samples
 * into a fixed place in SRAM -- and its registers come from ESP-SDR
 * (https://github.com/ESPARGOS/esp-sdr, GPL-3.0-or-later, (c) its authors).
 *
 * RECEIVE ONLY, and only ever on a WiFi channel: tuning goes through
 * esp_wifi_set_channel(1..13) and nothing else. There is deliberately no way
 * here to ask for a frequency.
 *
 * MEMORY. The engine always writes at 0x40840000, and while it does the whole
 * 128 KB bank from there up is out of the CPU's reach. So:
 *   - the 4 KB a capture fills is kept out of the heap for good;
 *   - the task that captures has its stack in static memory, which lies below
 *     the bank (build_image.sh refuses an image where it does not);
 *   - the WiFi hardware writes what it hears into memory by itself, interrupts
 *     or not, and a write into the bank during a capture is lost: the C6 locked
 *     up within minutes. So before the P4 starts the WiFi driver for a SPECTRUM
 *     boot it asks for the bank to be held (op 3): whatever is free in it is
 *     taken, and the driver's buffers land elsewhere. The CPU's own use of the
 *     rest of the bank is fine;
 *   - interrupts are off for the 30 us a capture lasts;
 *   - nothing is on its way over SDIO meanwhile: a hop's captures are all
 *     taken before the first is sent, the P4 asks for the next hop only when
 *     it has the last one, and the first capture waits until the answer to
 *     that request has gone out (without the wait an answer was lost now and
 *     then, and the P4 stood still for four seconds).
 */
#include <string.h>
#include <stdbool.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "esp_heap_caps.h"
#include "esp_hosted_peer_data.h"
#include "heap_memory_layout.h"
#include "soc/soc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

static const char *TAG = "squach_spec";

#define CMD_SPEC      0x5120   /* u8 op: 0 off, 1 on, 3 hold the bank, 2 hop + u8 channel, u8 captures (1..4), u8 gain in 1/256 of the range (0 = automatic) */
#define EVT_SPEC      0x5220   /* spec_evt_t, then count x PACKED bytes */

#define BANK          0x40840000u
#define SAMPLES       1024
#define PACKED        (SAMPLES * 20 / 8)
#define CAPS_MAX      4
#define PER_MSG       2
#define ANSWER_US     3000          /* the request's own answer is off the wire by then */
SOC_RESERVE_MEMORY_REGION(0x40840000, 0x40841010, squach_spec_bank);

#define OWNER         0x60095004u
#define CTRL          0x600a9004u
#define GAINREG       0x600a702cu
#define MARK          0xa5a0055au   /* a word the engine never writes */

/* The chip's ROM and PHY library. Receiver on, transmitter off; none of these tunes anything. */
extern void pbus_workmode(void);
extern void rom_pbus_xpd_tx_off(void);
extern void ram_pbus_xpd_rx_on(unsigned);
extern void set_rxclk_en(unsigned);

extern bool squach_sniff_on(void);
extern bool squach_sense_on(void);

typedef struct __attribute__((packed)) {
    uint8_t  channel, first, count, total;   /* captures first..first+count-1 of total */
    uint8_t  status;                         /* 0 good, 1 not on, 2 channel refused, 3 no capture finished */
    uint8_t  gain_max;
    uint16_t us;                             /* the longest capture */
    uint16_t tune_us, hop_us;                /* request to tuned, and to the last capture */
} spec_evt_t;

typedef struct { uint8_t op, channel, caps, gain; int64_t at; } req_t;

static QueueHandle_t s_q;
static StaticQueue_t s_qBuf;
static uint8_t       s_qStore[4 * sizeof(req_t)];
static StaticTask_t  s_tcb;
static StackType_t   s_stack[3584 / sizeof(StackType_t)];
static uint8_t      *s_out;          /* CAPS_MAX packed captures, while on */
static bool          s_on;
static portMUX_TYPE  s_mux = portMUX_INITIALIZER_UNLOCKED;

static IRAM_ATTR bool capture(uint32_t n, uint32_t *us) {
    volatile uint32_t *iq = (volatile uint32_t *)BANK;
    iq[0] = iq[n / 2] = iq[n - 1] = MARK;
    bool done = false;
    portENTER_CRITICAL(&s_mux);
    const uint32_t owner = REG_READ(OWNER);
    /* The capture block's clocks and lanes, as the chip's own RF test sets them. */
    REG_WRITE(0x600a9804, 0xffffffffu);
    REG_WRITE(0x600a9814, 0x7ffffu);
    REG_WRITE(0x600a980c, 0xffffffffu);
    REG_WRITE(CTRL, 0);
    REG_WRITE(0x600a9014, (REG_READ(0x600a9014) & ~0x01ffffffu) | (1u << 6) | (2u << 12) | (3u << 18));
    REG_WRITE(0x600a9008, (REG_READ(0x600a9008) & ~0x00078000u) | (15u << 15));
    REG_CLR_BIT(0x600a20b4, 1);
    REG_WRITE(OWNER, (owner & ~0xf00u) | 0x400u);
    __asm__ volatile("fence rw,rw" ::: "memory");
    (void)REG_READ(OWNER);
    const uint32_t c = n | (1u << 15);                 /* 40 MS/s */
    const int64_t t0 = esp_timer_get_time();
    REG_WRITE(CTRL, c | (1u << 18));
    REG_WRITE(CTRL, c | (1u << 31));
    REG_WRITE(CTRL, c | (1u << 31) | (1u << 19));
    REG_WRITE(CTRL, c | (1u << 31));
    int64_t t1;
    do { done = (REG_READ(CTRL) & (1u << 18)) != 0; t1 = esp_timer_get_time(); } while (!done && t1 - t0 < 400);
    REG_WRITE(CTRL, 0);
    REG_WRITE(OWNER, owner);
    __asm__ volatile("fence rw,rw" ::: "memory");
    (void)REG_READ(OWNER);
    portEXIT_CRITICAL(&s_mux);
    if (us) *us = (uint32_t)(t1 - t0);
    return done && iq[0] != MARK && iq[n / 2] != MARK && iq[n - 1] != MARK;
}

/* Two 20-bit samples in five bytes. */
static void pack(uint8_t *p) {
    const volatile uint32_t *iq = (const volatile uint32_t *)BANK;
    for (int i = 0; i < SAMPLES; i += 2, p += 5) {
        const uint32_t a = iq[i] & 0xfffffu, b = iq[i + 1] & 0xfffffu;
        p[0] = (uint8_t)a; p[1] = (uint8_t)(a >> 8); p[2] = (uint8_t)((a >> 16) | (b << 4));
        p[3] = (uint8_t)(b >> 4); p[4] = (uint8_t)(b >> 12);
    }
}

static void gain(uint8_t part) {
    const uint32_t g = REG_READ(GAINREG);
    const uint32_t most = (g >> 8) & 127u;
    if (!part || most >= 80) REG_WRITE(GAINREG, g & ~(1u << 23));
    else REG_WRITE(GAINREG, (g & 0x007fffffu) | ((most * part / 256) << 24) | (1u << 23));
}

static void off(void) {
    if (!s_on) return;
    s_on = false;
    gain(0);
    if (!squach_sniff_on() && !squach_sense_on()) esp_wifi_set_promiscuous(false);
    free(s_out); s_out = NULL;
}

#define BANK_END      0x40860000u
#define HOLD_MAX      160
static void *s_hold[HOLD_MAX];
static int   s_holds;
static uint32_t s_held;

/* Every free block of the bank, down to 32 bytes, and none from elsewhere. */
static void hold_bank(void) {
    if (s_holds) return;
    static void *other[HOLD_MAX];
    int others = 0;
    vTaskSuspendAll();
    for (size_t sz = 64 * 1024; sz >= 32; sz /= 2) {
        while (s_holds < HOLD_MAX && others < HOLD_MAX) {
            void *p = heap_caps_malloc(sz, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
            if (!p) break;
            if ((uint32_t)p >= BANK && (uint32_t)p < BANK_END) { s_hold[s_holds++] = p; s_held += sz; }
            else other[others++] = p;
        }
    }
    while (others) heap_caps_free(other[--others]);
    xTaskResumeAll();
}

static uint8_t on(void) {
    if (s_on) return 0;
    /* SPECTRUM has the radio to itself, or not at all. */
    if (squach_sniff_on() || squach_sense_on()) return 1;
    s_out = heap_caps_malloc(sizeof(spec_evt_t) + CAPS_MAX * PACKED, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!s_out) return 1;
    esp_wifi_set_ps(WIFI_PS_NONE);
    /* 12 and 13 are only ever listened to: nothing here sends. */
    wifi_country_t all = { .cc = "01", .schan = 1, .nchan = 13, .policy = WIFI_COUNTRY_POLICY_MANUAL };
    esp_wifi_set_country(&all);
    /* Listening keeps the receiver on; an empty filter drops the packets. */
    wifi_promiscuous_filter_t none = { 0 };
    esp_wifi_set_promiscuous_filter(&none);
    if (esp_wifi_set_promiscuous(true) != ESP_OK) { free(s_out); s_out = NULL; return 1; }
    s_on = true;
    return 0;
}

static void say(spec_evt_t h) { esp_hosted_send_custom_data(EVT_SPEC, (const uint8_t *)&h, sizeof h); }

static void hop(const req_t *r) {
    spec_evt_t h = { .channel = r->channel };
    if (!s_on) { h.status = 1; say(h); return; }
    if (r->channel < 1 || r->channel > 13 || esp_wifi_set_channel(r->channel, WIFI_SECOND_CHAN_NONE) != ESP_OK) { h.status = 2; say(h); return; }
    pbus_workmode();
    rom_pbus_xpd_tx_off();
    ram_pbus_xpd_rx_on(1);
    set_rxclk_en(1);
    gain(r->gain);
    h.tune_us = (uint16_t)(esp_timer_get_time() - r->at);
    esp_rom_delay_us(300);
    while (esp_timer_get_time() - r->at < ANSWER_US) vTaskDelay(1);
    h.gain_max = (uint8_t)((REG_READ(GAINREG) >> 8) & 127u);
    const int want = r->caps < 1 ? 1 : r->caps > CAPS_MAX ? CAPS_MAX : r->caps;
    int got = 0;
    uint32_t most = 0;
    for (int i = 0; i < want; i++) {
        uint32_t us = 0;
        if (capture(SAMPLES, &us)) { pack(s_out + sizeof h + got * PACKED); got++; }
        if (us > most) most = us;
    }
    h.hop_us = (uint16_t)(esp_timer_get_time() - r->at);
    h.us = (uint16_t)most; h.total = (uint8_t)got;
    if (!got) { h.status = 3; say(h); return; }
    for (int at = 0; at < got; at += PER_MSG) {
        const int n = got - at < PER_MSG ? got - at : PER_MSG;
        h.first = (uint8_t)at; h.count = (uint8_t)n;
        /* The header goes just ahead of its captures, over the tail of the
         * ones already sent (send copies before it returns). */
        uint8_t *m = s_out + at * PACKED;
        memcpy(m, &h, sizeof h);
        esp_hosted_send_custom_data(EVT_SPEC, m, sizeof h + n * PACKED);
    }
}

static void spec_task(void *arg) {
    (void)arg;
    req_t r;
    for (;;) {
        if (xQueueReceive(s_q, &r, portMAX_DELAY) != pdTRUE) continue;
        if (r.op == 2) hop(&r);
        else if (r.op == 1) {
            /* tune_us and hop_us say how much is held and how much is left, KB. */
            spec_evt_t h = { .status = s_holds ? on() : 1 };
            h.tune_us = (uint16_t)(s_held / 1024);
            h.hop_us = (uint16_t)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024);
            say(h);
        }
        else off();
    }
}

static void on_spec(uint32_t id, const uint8_t *d, size_t n, void *ctx) {
    (void)id; (void)ctx;
    if (n < 1) return;
    if (d[0] == 3) { hold_bank(); return; }     /* done by the time the request is answered */
    req_t r = { d[0], n > 1 ? d[1] : 0, n > 2 ? d[2] : 0, n > 3 ? d[3] : 0, esp_timer_get_time() };
    xQueueSend(s_q, &r, 0);
}

void squach_spec_init(void) {
    s_q = xQueueCreateStatic(4, sizeof(req_t), s_qStore, &s_qBuf);
    xTaskCreateStatic(spec_task, "spec", sizeof s_stack / sizeof s_stack[0], NULL, 5, s_stack, &s_tcb);
    esp_hosted_register_custom_callback(CMD_SPEC, on_spec, NULL);
    ESP_LOGI(TAG, "spectrum extension ready (idle until asked)");
}
