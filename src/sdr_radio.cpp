#include "sdr_radio.h"
#if SQW_SDR && !defined(TAB5)
#include <Arduino.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_heap_caps.h>
#include <nvs_flash.h>
#include <soc/soc.h>
#if defined(CONFIG_IDF_TARGET_ESP32)
#include <soc/dport_reg.h>
#include <soc/dport_access.h>
#endif
#if defined(CONFIG_IDF_TARGET_ESP32C5)
#include <esp_private/esp_modem_clock.h>
#endif

// The chip's ROM. Receiver on, transmitter off; none of these tunes anything.
extern "C" {
#if defined(CONFIG_IDF_TARGET_ESP32C5)
void phy_pbus_workmode(void);
void phy_pbus_xpd_rx_on(int);
void phy_pbus_xpd_tx_off(void);
void phy_set_rxclk_en(int);
void phy_force_rx_gain(unsigned, unsigned, unsigned);
#define rom_pbus_workmode   phy_pbus_workmode
#define rom_pbus_xpd_rx_on  phy_pbus_xpd_rx_on
#define rom_pbus_xpd_tx_off phy_pbus_xpd_tx_off
#define rom_set_rxclk_en    phy_set_rxclk_en
#else
void rom_pbus_workmode(void);
void rom_pbus_xpd_rx_on(int);
void rom_pbus_xpd_tx_off(void);
void rom_set_rxclk_en(int);
#endif
}

namespace SdrRadio {

#if defined(CONFIG_IDF_TARGET_ESP32)
static const uint32_t BANK    = 0x3ffe8000u;
static const uint32_t CTRL    = 0x60033d90u;
static const uint32_t STATUS  = 0x60033d94u;
static const uint32_t LANES   = 0x60033dc4u;
static const uint32_t GAINREG = 0x3ff5c02cu;
static const uint32_t ADCREG  = 0x3ff460a0u;
#elif defined(CONFIG_IDF_TARGET_ESP32C5)
// The engine is given 128 KB of the chip's memory at a time and fills the upper
// half of it from the start. The block under this one holds the firmware's own
// variables, so it gets the one that is all heap. (Measured 2026-12-30: owner
// bits 0x400 = the block at 0x40840000, 0x10000 = its upper half.)
static const uint32_t BANK    = 0x40850000u;
static const uint32_t DUMP    = 0x600a9000u;      // +4 control, +8 source and rate, +12 writer, +24 lanes
static const uint32_t OWNER   = 0x60095004u;
static const uint32_t OWN_IT  = 0x00010400u;
static const uint32_t GAINREG = 0x600a702cu;
#else
static const uint32_t BANK    = 0x3fcd0000u;
static const uint32_t CTRL    = 0x60033d5cu;
static const uint32_t LANES   = 0x60033d90u;
static const uint32_t OWNER   = 0x600c101cu;
static const uint32_t GAINREG = 0x6001c02cu;
#endif
#if defined(CONFIG_IDF_TARGET_ESP32C5)
static const uint32_t BANK_LEN = 0x1100u;         // 1024 samples and some room
static const unsigned MOST     = 1024;
#else
static const uint32_t BANK_LEN = 0x10000u;
static const unsigned MOST     = 16380;
#endif
static const uint32_t MARK     = 0xa5a0055au;   // a word the engine never writes
static const char* s_err = "";
static bool s_bank = false;
static int  s_gain = -1;
#if !defined(CONFIG_IDF_TARGET_ESP32C5)
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
#endif

const char* lastError() { return s_err; }

bool claimBank() {
    if (s_bank) return true;
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    // Whole free blocks, largest first, until one lies across the bank; the
    // misses go back afterwards.
    void* held[12]; int n = 0; uint32_t at = 0;
    while (n < 12) {
        const size_t big = heap_caps_get_largest_free_block(caps);
        if (big < BANK_LEN) { s_err = "the capture memory is in use"; break; }
        void* p = heap_caps_malloc(big, caps);
        if (!p) { s_err = "no block"; break; }
        const uint32_t a = (uint32_t)p;
        if (a <= BANK && a + big >= BANK + BANK_LEN) {
            // Shrink it in place to what lies below the bank, take the bank
            // out of the free space that leaves, and give the rest back.
            // Other regions can answer the same request, so a miss is held
            // until the right one does.
            void* below = BANK - a > 64 ? heap_caps_realloc(p, BANK - a - 32, caps) : nullptr;
            if (!below) heap_caps_free(p);
            void* miss[6]; int m = 0;
            while (m < 6) {
                void* q = heap_caps_malloc(BANK_LEN + 64, caps);
                if (!q) break;
                if ((uint32_t)q <= BANK && (uint32_t)q + BANK_LEN + 64 >= BANK + BANK_LEN) { at = (uint32_t)q; break; }
                miss[m++] = q;
            }
            while (m) heap_caps_free(miss[--m]);
            if (below) heap_caps_free(below);
            if (!at) s_err = "could not line up on the bank";
            break;
        }
        held[n++] = p;
    }
    while (n) heap_caps_free(held[--n]);
    s_bank = at != 0;
    return s_bank;
}

bool begin() {
    if (!s_bank) { s_err = "bank not claimed"; return false; }
    nvs_flash_init();
    esp_event_loop_create_default();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = 0;
    // Nothing is ever received or sent as packets: the least it will start with.
    cfg.static_rx_buf_num = 2;
    cfg.dynamic_rx_buf_num = 2;
    cfg.ampdu_rx_enable = 0;
    cfg.ampdu_tx_enable = 0;
    // The default sets eight 1.6 KB buffers aside for sending: 13 KB that a
    // 3.5" CYD needs for its picture. These are only made when one is used,
    // which is never. (The cache may not be 0.)
    cfg.tx_buf_type = 1;
    cfg.static_tx_buf_num = 0;
    cfg.dynamic_tx_buf_num = 1;
    cfg.cache_tx_buf_num = 1;
    cfg.mgmt_sbuf_num = 6;
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    cfg.rx_mgmt_buf_num = 1;
#endif
    if (esp_wifi_init(&cfg) != ESP_OK)                 { s_err = "wifi init";  return false; }
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (esp_wifi_set_mode(WIFI_MODE_NULL) != ESP_OK)   { s_err = "wifi mode";  return false; }
    if (esp_wifi_start() != ESP_OK)                    { s_err = "wifi start"; return false; }
    esp_wifi_set_ps(WIFI_PS_NONE);
    // Channels 12 and 13 are only ever listened to: nothing here sends.
    wifi_country_t all = { "01", 1, 13, 0, WIFI_COUNTRY_POLICY_MANUAL };
    esp_wifi_set_country(&all);
    // Listening keeps the receiver on; an empty filter drops the packets.
    wifi_promiscuous_filter_t none = { 0 };
    esp_wifi_set_promiscuous_filter(&none);
    if (esp_wifi_set_promiscuous(true) != ESP_OK)      { s_err = "listen";     return false; }
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    // One of the engine's switches is in the Bluetooth block, and answers only
    // while that block has its clock.
    modem_clock_module_enable(PERIPH_BT_MODULE);
    REG_WRITE(0x600a9c04u, 0xffffffffu);
    REG_WRITE(0x600a0800u, REG_READ(0x600a0800u) | BIT(2));
#endif
    return tune(1);
}

unsigned gainMax() { return (REG_READ(GAINREG) >> 8) & 127u; }

static void applyGain() {
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    phy_force_rx_gain(s_gain >= 0, s_gain < 0 ? 0 : (unsigned)s_gain, 0);
    return;
#endif
    const uint32_t g = REG_READ(GAINREG);
    if (s_gain < 0) REG_WRITE(GAINREG, g & ~BIT(23));
    else            REG_WRITE(GAINREG, (g & 0x007fffffu) | ((uint32_t)s_gain << 24) | BIT(23));
}
void setGain(int index) {
    s_gain = index < 0 ? -1 : index > (int)gainMax() ? (int)gainMax() : index;
    applyGain();
}

bool tune(uint8_t ch) {
    if (ch < 1 || ch > 13) { s_err = "not a WiFi channel"; return false; }
    if (esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE) != ESP_OK) { s_err = "channel"; return false; }
    rom_pbus_workmode();
    rom_pbus_xpd_tx_off();
    rom_pbus_xpd_rx_on(1);
    rom_set_rxclk_en(1);
    applyGain();                       // work mode lets go of a held gain
    return true;
}

#if defined(CONFIG_IDF_TARGET_ESP32C5)
// While the engine owns the block nothing in it may be read or written, and the
// stack is in it: so this is one function that keeps everything in registers,
// in memory of its own, called with every interrupt off. (A critical section
// lets the most urgent ones through, and one of those was a crash.)
static uint32_t IRAM_ATTR __attribute__((noinline, optimize("O2"))) grab(uint32_t mode, uint32_t lanes, uint32_t ctrl, uint32_t was, uint32_t turns) {
    volatile uint32_t* const d = (volatile uint32_t*)DUMP;
    volatile uint32_t* const own = (volatile uint32_t*)OWNER;
    d[1] = 0; d[3] = 0; d[2] = mode; d[6] = lanes;
    *own = OWN_IT;
    __asm__ __volatile__("fence rw, rw" ::: "memory");
    (void)*own;
    d[1] = ctrl; d[1] = ctrl | BIT(31); d[1] = ctrl | BIT(31) | BIT(19); d[1] = ctrl | BIT(31);
    while (!(d[1] & BIT(18)) && --turns) {}
    d[1] = 0;
    *own = was;
    __asm__ __volatile__("fence rw, rw" ::: "memory");
    (void)*own;
    return turns;
}
#endif

const uint32_t* capture(unsigned n, uint32_t* us) {
    if (!s_bank || n < 256 || n > MOST) { s_err = "args"; return nullptr; }
    volatile uint32_t* iq = (volatile uint32_t*)BANK;
    iq[0] = iq[n / 2] = iq[n - 1] = MARK;
    bool done = false;
#if defined(CONFIG_IDF_TARGET_ESP32C5)
    REG_WRITE(0x600a20b4u, REG_READ(0x600a20b4u) & ~BIT(1));
    const uint32_t mode  = (REG_READ(DUMP + 8) & ~0x00fe0000u) | (15u << 17) | (1u << 21);     // the receiver's samples, 40 MS/s
    const uint32_t lanes = (REG_READ(DUMP + 24) & ~0x01ffffffu) | 24u | (25u << 6) | (26u << 12) | (27u << 18) | BIT(24);
    const uint32_t was = REG_READ(OWNER);
    uint32_t irq;
    __asm__ __volatile__("csrrci %0, mstatus, 8" : "=r"(irq) :: "memory");
    const uint32_t t0 = ESP.getCycleCount();
    done = grab(mode, lanes, n, was, 4000) != 0;           // 27 us; 4000 turns are 350
    const uint32_t cyc = ESP.getCycleCount() - t0;
    if (irq & 8) __asm__ __volatile__("csrsi mstatus, 8" ::: "memory");
#else
    const uint32_t limit = (n / 40 + 400) * (uint32_t)ESP.getCpuFreqMHz();
    // The bank belongs to the engine until it is handed back, and nothing
    // else may run on this core meanwhile.
    portENTER_CRITICAL(&s_mux);
    const uint32_t t0 = ESP.getCycleCount();
#if defined(CONFIG_IDF_TARGET_ESP32)
    REG_WRITE(CTRL, 0);
    const uint32_t adc = DPORT_REG_READ(ADCREG) & (BIT(9) | BIT(8));
    DPORT_REG_WRITE(ADCREG, DPORT_REG_READ(ADCREG) | BIT(9) | BIT(8));
    ets_delay_us(2);
    const uint32_t sel = DPORT_REG_READ(DPORT_IRAM_DRAM_AHB_SEL_REG);
    const uint32_t lanes = REG_READ(LANES);
    DPORT_REG_WRITE(DPORT_IRAM_DRAM_AHB_SEL_REG, (sel & ~DPORT_MAC_DUMP_MODE_M) | (3u << DPORT_MAC_DUMP_MODE_S));
    REG_WRITE(LANES, 0x03020100u);
    REG_WRITE(CTRL, n | BIT(15) | BIT(31));                             // 40 MS/s
    REG_SET_BIT(CTRL, BIT(19));
    REG_CLR_BIT(CTRL, BIT(19));
    while (!(done = REG_READ(CTRL) & BIT(18)) && ESP.getCycleCount() - t0 < limit) {}
    if ((REG_READ(STATUS) & 0x7fffu) != n) done = false;
    REG_WRITE(CTRL, 0);
    ets_delay_us(10);
    DPORT_REG_WRITE(DPORT_IRAM_DRAM_AHB_SEL_REG, sel);
    REG_WRITE(LANES, lanes);
    DPORT_REG_WRITE(ADCREG, (DPORT_REG_READ(ADCREG) & ~(BIT(9) | BIT(8))) | adc);
#else
    const uint32_t owner = REG_READ(OWNER);
    const uint32_t lanes = REG_READ(LANES);
    REG_WRITE(CTRL, 0);
    REG_WRITE(LANES, (1u << 6) | (2u << 12) | (3u << 18));
    REG_WRITE(OWNER, (owner & ~15u) | 4u);
    const uint32_t c = 0x80000000u | BIT(15) | n;                       // 40 MS/s
    REG_WRITE(CTRL, c);
    REG_WRITE(CTRL, c | BIT(19));
    REG_WRITE(CTRL, c);
    while (!(done = REG_READ(CTRL) & BIT(18)) && ESP.getCycleCount() - t0 < limit) {}
    REG_WRITE(CTRL, 0);
    REG_WRITE(OWNER, owner);
    REG_WRITE(LANES, lanes);
#endif
    const uint32_t cyc = ESP.getCycleCount() - t0;
    portEXIT_CRITICAL(&s_mux);
#endif
    if (us) *us = cyc / ESP.getCpuFreqMHz();
    if (!done || iq[0] == MARK || iq[n / 2] == MARK || iq[n - 1] == MARK) { s_err = "capture timed out"; return nullptr; }
    return (const uint32_t*)BANK;
}
}
#endif
