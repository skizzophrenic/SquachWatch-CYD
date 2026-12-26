// SdrRadio on the Tab5, whose radio is its ESP32-C6: the captures are taken
// there (tools/tab5-c6/squach_spec.c) and come over the link a hop at a time.
// A task of its own fetches ahead, in the order the sweep has been asking, so
// the listening goes on while the picture is drawn. It has one hop on order at
// a time: the C6's capture needs the wire quiet.
#include "sdr_radio.h"
#if SQW_SDR && defined(TAB5)
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "tab5_radio.h"

namespace SdrRadio {
static const int CAPS = Tab5Radio::SPEC_CAPS, N = Tab5Radio::SPEC_SAMPLES, SLOTS = 4;
struct Slot { uint32_t us; int got; uint8_t ch; uint8_t raw[CAPS * Tab5Radio::SPEC_PACKED]; };
static const char* s_err = "";
static Slot*    s_slot = nullptr;
static uint32_t s_iq[N];
static int      s_cur = -1, s_at = 0;
static volatile int s_gain = 0;
static QueueHandle_t     s_free = nullptr, s_ready = nullptr;
static SemaphoreHandle_t s_lock = nullptr;
static TaskHandle_t      s_task = nullptr;
// Under s_lock: what to fetch next (0: nothing), how many are fetched or being
// fetched and not used yet, and which channel followed which.
static uint8_t s_plan = 0, s_after[14] = { 0 }, s_last = 0;
static int     s_out = 0;

const char* lastError() { return s_err; }
bool claimBank() { return true; }          // the C6 keeps its own
unsigned gainMax() { return 255; }         // in 1/256 of whatever the C6's range is
void setGain(int index) { s_gain = index < 0 ? 0 : index > 255 ? 255 : index; }

static void fetcher(void*) {
    for (;;) {
        uint8_t i;
        xQueueReceive(s_free, &i, portMAX_DELAY);
        for (;;) {
            xSemaphoreTake(s_lock, portMAX_DELAY);
            const uint8_t ch = s_plan;
            if (ch) { s_plan = s_after[ch]; s_out++; }
            xSemaphoreGive(s_lock);
            if (!ch) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); continue; }
            Slot& s = s_slot[i];
            s.ch = ch;
            s.got = Tab5Radio::specAsk(ch, (uint8_t)CAPS, (uint8_t)s_gain) ? Tab5Radio::specTake(s.raw, &s.us, 200) : -1;
            break;
        }
        xQueueSend(s_ready, &i, portMAX_DELAY);
    }
}

bool begin() {
    Tab5Radio::specBoot();
    if (!Tab5Radio::begin())        { s_err = "the radio did not answer"; return false; }
    if (!Tab5Radio::specCapable())  { s_err = "the radio needs its update"; return false; }
    if (!Tab5Radio::specLink(true)) { s_err = "the radio would not listen"; return false; }
    s_slot  = (Slot*)heap_caps_malloc(sizeof(Slot) * SLOTS, MALLOC_CAP_SPIRAM);
    s_free  = xQueueCreate(SLOTS, 1);
    s_ready = xQueueCreate(SLOTS, 1);
    s_lock  = xSemaphoreCreateMutex();
    if (!s_slot || !s_free || !s_ready || !s_lock) { s_err = "no memory"; return false; }
    for (uint8_t i = 0; i < SLOTS; i++) xQueueSend(s_free, &i, 0);
    // The other core from the drawing.
    if (xTaskCreatePinnedToCore(fetcher, "specfetch", 4096, nullptr, 4, &s_task, xPortGetCoreID() ? 0 : 1) != pdPASS) { s_err = "no memory"; return false; }
    return tune(1);
}

static void letGo() {
    if (s_cur < 0) return;
    const uint8_t i = (uint8_t)s_cur;
    s_cur = -1;
    xQueueSend(s_free, &i, portMAX_DELAY);
}

bool tune(uint8_t ch) {
    letGo();
    s_at = 0;
    if (ch < 1 || ch > 13) { s_err = "not a WiFi channel"; return false; }
    for (int tries = 0; tries < SLOTS + 2; tries++) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        if (s_last) s_after[s_last] = ch;
        const bool idle = !s_out && !s_plan;
        if (idle) s_plan = ch;
        xSemaphoreGive(s_lock);
        if (idle) xTaskNotifyGive(s_task);
        uint8_t i;
        if (xQueueReceive(s_ready, &i, pdMS_TO_TICKS(500)) != pdTRUE) { s_err = "the radio is late"; return false; }
        s_cur = i;
        const bool right = s_slot[i].ch == ch;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_out--;
        if (!right) s_plan = 0;            // fetched in another order: use those up, then start again from here
        xSemaphoreGive(s_lock);
        if (!right) { letGo(); continue; }
        s_last = ch;
        if (s_slot[i].got > 0) return true;
        s_err = "no capture came";
        return false;
    }
    s_err = "the radio is behind";
    return false;
}

const uint32_t* capture(unsigned n, uint32_t* us) {
    if (n > (unsigned)N || s_cur < 0 || s_at >= s_slot[s_cur].got) { s_err = "no capture"; return nullptr; }
    const uint8_t* p = s_slot[s_cur].raw + (size_t)Tab5Radio::SPEC_PACKED * s_at++;
    for (int i = 0; i < N; i += 2, p += 5) {
        s_iq[i]     = p[0] | (uint32_t)p[1] << 8 | (uint32_t)(p[2] & 15) << 16;
        s_iq[i + 1] = p[2] >> 4 | (uint32_t)p[3] << 4 | (uint32_t)p[4] << 12;
    }
    if (us) *us = s_slot[s_cur].us;
    return s_iq;
}
}
#endif
