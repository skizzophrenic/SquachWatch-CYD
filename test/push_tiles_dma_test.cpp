// SquachWatch-CYD: the push of the 2.8" Freenove S3 and the Marauder V8, tiles
// by DMA round the refresh, run for real against a pretend panel.
//
// src/frame_push.cpp is compiled here as the Freenove builds it, with the IDF's
// SPI driver replaced by one that takes a piece, is busy for as long as the wire
// would be, and puts the dots where the window says. A window set while a piece
// is still on the wire, a piece longer than its window, or a buffer written while
// it is being sent all count against it.
#include "test_util.h"
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "serious.h"
namespace Serious { uint16_t look(uint16_t c) { return c; } }

static const int GLASS = 320;
static uint16_t g_glass[GLASS][GLASS];
static int  g_x0, g_y0, g_w, g_h, g_at, g_windows, g_bad, g_turn = 1;
static long g_sent;
static bool g_open, g_busy;
static double g_us = 1000, g_free = 0, g_nap = 0;        // now; when the wire is free; slept so far
static double g_lap = 11820;
static double g_when[GLASS][GLASS / 16];
static uint32_t chipMicros() { return (uint32_t)(g_us += .25); }
static void chipDelay(uint32_t ms) { g_us = (double)((uint64_t)(g_us / 1000) + ms) * 1000 + 3; }
static int glassLine() { g_us += 19; return (int)(fmod(g_us, g_lap) / g_lap * 324); }

struct PanelStub {
    bool DMA_Enabled = false;
    bool initDMA(bool) { return DMA_Enabled = true; }
    void setSwapBytes(bool) {}
    void startWrite() { g_open = true; }
    int  getRotation() { return g_turn; }
    void endWrite() { if (g_at != g_w * g_h || g_busy) g_bad++; g_open = false; }
    void pushImage(int, int, int, int, uint8_t*, bool, void*) {}
    void setAddrWindow(int x, int y, int w, int h) {
        g_us += 10;
        if (g_busy || (g_windows && g_at != g_w * g_h)) g_bad++;
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > GLASS || y + h > GLASS) { g_bad++; return; }
        g_x0 = x; g_y0 = y; g_w = w; g_h = h; g_at = 0; g_windows++;
    }
};
#define TFT_eSPI PanelStub
// ---- the driver ----
typedef int esp_err_t;
#define ESP_OK 0
typedef void* spi_device_handle_t;
typedef void* TaskHandle_t; typedef void* SemaphoreHandle_t;
struct spi_transaction_t { const void* tx_buffer; size_t length; };
#define MALLOC_CAP_32BIT 0
#define portMAX_DELAY 0xffffffffu
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)
static spi_transaction_t* g_tr; static std::vector<uint16_t> g_copy;
static esp_err_t spi_device_queue_trans(spi_device_handle_t, spi_transaction_t* t, uint32_t) {
    g_us += 12;
    if (!g_open || g_busy) g_bad++;                       // the push keeps one on the wire at a time
    const uint16_t* p = (const uint16_t*)t->tx_buffer; const int n = (int)(t->length / 16);
    g_copy.assign(p, p + n); g_tr = t; g_busy = true;
    for (int i = 0; i < n; i++, g_at++) {
        if (g_at >= g_w * g_h) { g_bad++; break; }
        const int x = g_x0 + g_at % g_w, y = g_y0 + g_at / g_w;
        g_glass[y][x] = p[i]; g_when[y][x / 16] = g_us + i * .4;
    }
    g_sent += n; g_free = g_us + n * .4;                  // 40 MHz
    return ESP_OK;
}
static esp_err_t spi_device_get_trans_result(spi_device_handle_t, spi_transaction_t** out, uint32_t) {
    if (!g_busy) g_bad++;
    if (memcmp(g_tr->tx_buffer, g_copy.data(), g_copy.size() * 2)) g_bad++;    // written over while it went out
    if (g_us < g_free) g_us = g_free;
    g_us += 9; g_busy = false; *out = g_tr;
    return ESP_OK;
}
static void spi_device_acquire_bus(spi_device_handle_t, uint32_t) {}
// ---- the rest of the chip the file names ----
static SemaphoreHandle_t xSemaphoreCreateBinary() { static int a; return &a; }
static SemaphoreHandle_t xSemaphoreCreateRecursiveMutex() { return nullptr; }
static int  xSemaphoreTake(SemaphoreHandle_t, uint32_t) { return 1; }
static void xSemaphoreGive(SemaphoreHandle_t) {}
static int  xSemaphoreTakeRecursive(SemaphoreHandle_t, uint32_t) { return 1; }
static void xSemaphoreGiveRecursive(SemaphoreHandle_t) {}
static void* xSemaphoreGetMutexHolder(SemaphoreHandle_t) { return nullptr; }
static void* xTaskGetCurrentTaskHandle() { return nullptr; }
static int  xTaskCreate(void (*)(void*), const char*, int, void*, int, TaskHandle_t*) { return 0; }
static void vTaskDelay(int) {}
static void taskYIELD() {}
typedef int* esp_timer_handle_t;
struct esp_timer_create_args_t { void (*callback)(void*); const char* name; };
static esp_err_t esp_timer_create(const esp_timer_create_args_t*, esp_timer_handle_t* h) { static int a; *h = &a; return ESP_OK; }
static esp_err_t esp_timer_start_once(esp_timer_handle_t, uint64_t us) { g_us += us + 35; g_nap += us; return ESP_OK; }

#define SQW_PUSH_PANEL_TEST 1
#define ARDUINO_ARCH_ESP32 1
#define FREENOVE_S3 1
#define SQW_S3 1
#define SQW_TILE_DMA 1
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define SPI_FREQUENCY 40000000
#define micros chipMicros
#define delay chipDelay
#include "../src/frame_push.cpp"
spi_device_handle_t dmaHAL = nullptr;

static uint8_t g_frame[320 * 240], g_old[320 * 240];
static uint32_t g_seed = 4242;
static uint32_t rnd() { g_seed = g_seed * 1664525u + 1013904223u; return g_seed >> 8; }
static bool scribble(uint8_t* f, int w, int h) {         // true: a whole new screen

    const int kind = rnd() % 12;
    if (kind == 0) { for (int i = 0; i < w * h; i++) f[i] = (uint8_t)rnd(); return true; }
    if (kind == 1) return false;
    for (int n = 1 + rnd() % 6; n > 0; n--) {
        const int x = rnd() % w, y = rnd() % h, bw = 1 + rnd() % (kind == 2 ? w : 40), bh = 1 + rnd() % 60;
        const uint8_t c = (uint8_t)rnd();
        for (int r = y; r < y + bh && r < h; r++) for (int i = x; i < x + bw && i < w; i++) f[r * w + i] = c;
    }
    return false;
}
static long wrong(const uint8_t* f, int w, int h) {
    long n = 0;
    for (int r = 0; r < h; r++) for (int i = 0; i < w; i++) n += g_glass[r][i] != FramePush::rgb332Wire(f[r * w + i]);
    return n;
}
// As in push_panel_test.cpp: dots along a line where one side was seen a refresh before the other.
static long tornDots(const uint8_t* was, const uint8_t* f, int w, int h) {
    const bool lie = w == 320, back = g_turn >= 2;
    const auto turn = [&](int r, int c) {
        const double line = lie ? (back ? 319 - (c * 16 + 8) : c * 16 + 8) : (back ? 319 - r : r);
        return ceil((g_when[r][c] - line * g_lap / 324) / g_lap);
    };
    const auto moved = [&](int r, int c) { return memcmp(was + r * w + c * 16, f + r * w + c * 16, 16) != 0; };
    long n = 0;
    for (int r = 0; r < h; r++) for (int c = 0; c < w / 16; c++) {
        if (!moved(r, c)) continue;
        if (c + 1 < w / 16 && moved(r, c + 1) && turn(r, c) != turn(r, c + 1)) n++;
        if (r + 1 < h && moved(r + 1, c) && turn(r, c) != turn(r + 1, c)) n += 16;
    }
    return n;
}

int main() {
    PanelStub tft;
    suite("Tiles by DMA: the panel shows the frame");
    ck("it starts", FramePush::begin());
    static const struct { int w, h, turn; const char* name; } WAY[] = { { 320, 240, 1, "lying down" }, { 320, 240, 3, "lying down, the other way up" },
                                                                        { 240, 320, 0, "standing" }, { 240, 320, 2, "standing on its head" } };
    long torn[3][4] = {}; double wait[3][4] = {}, laps[3] = { 11820, 11820, 8760 };
    for (int pass = 0; pass < 3; pass++) {                // as it was; round the refresh; round the V8's faster one
        g_lap = laps[pass];
        if (pass) ck("it takes the panel's time", FramePush::beamBegin(glassLine) && fabs(FramePush::s_lap - g_lap) < g_lap / 50);
        for (int k = 0; k < 4; k++) {
            const auto& v = WAY[k]; g_turn = v.turn; g_seed = 77;
            int bad = 0, run = 0, longest = 0; bool said = true;
            memset(g_frame, 0, sizeof g_frame); FramePush::invalidate(); FramePush::push(tft, g_frame, v.w, v.h, 0, 0);
            for (int i = 0; i < 400; i++) {
                memcpy(g_old, g_frame, sizeof g_old); const bool fresh = scribble(g_frame, v.w, v.h);
                g_us += 9000 + rnd() % 14000;
                const double t = g_us; const long was = g_sent;
                said &= FramePush::push(tft, g_frame, v.w, v.h, 0, 0);
                wait[pass][k] += (g_us - t - (g_sent - was) * .4) / 400;
                const long n = wrong(g_frame, v.w, v.h); bad += n && !run; run = n ? run + 1 : 0; if (run > longest) longest = run;
                // (The wire takes three refreshes to fill the glass: a new screen tears whatever is done.)
                if (!fresh) torn[pass][k] += tornDots(g_old, g_frame, v.w, v.h);
            }
            ck(v.name, said && bad <= 3 && longest <= 170);
        }
    }
    for (int k = 0; k < 4; k++) {
        printf("    %s: torn dots %ld before, %ld round the refresh (%.1f ms a frame besides the wire), %ld at the V8's (%.1f ms)\n",
               WAY[k].name, torn[0][k], torn[1][k], wait[1][k] / 1000, torn[2][k], wait[2][k] / 1000);
        ck("and far less of it is torn", torn[1][k] * 3 <= torn[0][k] && torn[2][k] * 2 <= torn[0][k]);
    }

    suite("The film goes over the frame, wherever the key still shows");
    {
        static uint16_t pic[160 * 90]; for (int i = 0; i < 160 * 90; i++) pic[i] = (uint16_t)(i * 7 + 1);
        for (int turn : { 1, 0 }) {
            const int w = turn ? 320 : 240, h = turn ? 240 : 320; g_turn = turn;
            const FramePush::Film16 f = { pic, 5, 21, (int16_t)(w - 13), 131, 160, 90 };
            for (int i = 0; i < w * h; i++) g_frame[i] = (uint8_t)(i % 97);
            for (int y = 0; y < f.dh; y++) for (int x = 0; x < f.dw; x++) if ((x + y) % 9) g_frame[(f.y0 + y) * w + f.x0 + x] = FramePush::FILM_KEY;
            long off = 0;
            for (int turnOver = 0; turnOver < 3; turnOver++) {
                for (auto& p : pic) p = (uint16_t)(p * 31 + 5);
                FramePush::setFilm(f); FramePush::push(tft, g_frame, w, h, 0, 0);
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                    const uint8_t c = g_frame[y * w + x]; const int fx = x - f.x0, fy = y - f.y0;
                    const bool in = c == FramePush::FILM_KEY && fx >= 0 && fx < f.dw && fy >= 0 && fy < f.dh;
                    off += g_glass[y][x] != (in ? pic[(fy * f.sh / f.dh) * f.sw + fx * f.sw / f.dw] : FramePush::rgb332Wire(c));
                }
            }
            ck(turn ? "lying down" : "standing", off == 0);
        }
    }
    ck("one piece at a time, every window filled exactly, no buffer touched while it went out", g_bad == 0);
    return report();
}
