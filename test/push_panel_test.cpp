// SquachWatch-CYD: the classic boards' frame push, run for real against a
// pretend panel.
//
// src/frame_push.cpp is compiled here as the classic ESP32 builds it, with the
// SPI registers replaced by a few lines that do what the hardware does: hold a
// window, take 64 bytes at a time, and put them where the window says. After
// every push the pretend panel must show the frame, pixel for pixel (see Stale). A tile that
// changed and was not sent is a stale square on somebody's screen, and nothing
// on the device would ever notice.
#include "test_util.h"
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "serious.h"      // before the panel is renamed below: it brings the emulator's
namespace Serious { uint16_t look(uint16_t c) { return c; } }

static const int GLASS = 480;
static uint16_t g_glass[GLASS][GLASS];
static int  g_x0, g_y0, g_w, g_h, g_at, g_windows, g_bad;
static long g_sent;
static uint32_t g_fifo[16], g_dlen;
static bool g_open;

#define MALLOC_CAP_32BIT 0
// The chip: only the four registers the push touches.
#define SPI_PORT 2
#define SPI_USR 1u
#define SPI_CMD_REG(p) 100
#define SPI_MOSI_DLEN_REG(p) 101
#define SPI_W0_REG(p) 200
#define READ_PERI_REG(r) 0u
static void chipWrite(uint32_t r, uint32_t v) {
    if (r == 101) g_dlen = v;
    else if (r >= 200 && r < 264) g_fifo[(r - 200) / 4] = v;
}
// Its clock moves only with the wire and with waiting, and it refreshes its long side every 17150 us.
static double g_us = 1000; static const double LAP = 17150;
static uint32_t chipMicros() { return (uint32_t)(g_us += .25); }
static void chipDelay(uint32_t ms) { g_us = (double)((uint64_t)(g_us / 1000) + ms) * 1000 + 3; }
static double g_when[GLASS][GLASS / 16];                 // when each sixteen dots were last sent
static int  g_turn = 1, g_deaf = 0;
static int  glassLine() { g_us += 36; return g_deaf ? 511 : (int)(fmod(g_us, LAP) / LAP * 484); }
static void chipGo() {
    g_us += 6.6;
    for (int i = 0; i < 2 && g_w; i++) { const int a = g_at + i * 16; if (a < g_w * g_h) g_when[g_y0 + a / g_w][(g_x0 + a % g_w) / 16] = g_us; }
    if (!g_open || g_dlen != 511) g_bad++;
    for (int i = 0; i < 32; i++, g_at++) {
        if (g_at >= g_w * g_h) { g_bad++; return; }      // more than the window holds
        g_glass[g_y0 + g_at / g_w][g_x0 + g_at % g_w] = (uint16_t)(g_fifo[i / 2] >> (i & 1 ? 16 : 0));
    }
    g_sent += 32;
}
#define WRITE_PERI_REG(r, v) chipWrite(r, v)
#define SET_PERI_REG_MASK(r, v) chipGo()

struct PanelStub {
    void startWrite() { g_open = true; }
    int  getRotation() { return g_turn; }
    void endWrite() { if (g_at != g_w * g_h) g_bad++; g_open = false; }
    void setAddrWindow(int x, int y, int w, int h) {
        g_us += 10;
        if (g_windows && g_at != g_w * g_h) g_bad++;     // the window before was not filled
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > GLASS || y + h > GLASS) { g_bad++; return; }
        g_x0 = x; g_y0 = y; g_w = w; g_h = h; g_at = 0; g_windows++; g_dlen = 0;
    }
};
#define TFT_eSPI PanelStub
#define SQW_PUSH_PANEL_TEST 1
#define ARDUINO_ARCH_ESP32 1
#define micros chipMicros
#define delay chipDelay
#define CONFIG_IDF_TARGET_ESP32 1
#include "../src/frame_push.cpp"

static uint8_t g_frame[480 * 320];
static uint32_t g_seed = 4242;
static uint32_t rnd() { g_seed = g_seed * 1664525u + 1013904223u; return g_seed >> 8; }

// What a screen does between frames: a few boxes move, a dot blinks, now and then all of it changes.
static void scribble(uint8_t* f, int w, int h) {
    const int kind = rnd() % 12;
    if (kind == 0) { for (int i = 0; i < w * h; i++) f[i] = (uint8_t)rnd(); return; }
    if (kind == 1) return;                                // nothing at all
    for (int n = 1 + rnd() % 6; n > 0; n--) {
        const int x = rnd() % w, y = rnd() % h, bw = 1 + rnd() % (kind == 2 ? w : 40), bh = 1 + rnd() % 40;
        const uint8_t c = (uint8_t)rnd();
        for (int r = y; r < y + bh && r < h; r++) for (int i = x; i < x + bw && i < w; i++) f[r * w + i] = c;
    }
}
static long wrong(const uint8_t* f, int w, int h, int y) {
    long n = 0;
    for (int r = 0; r < h; r++) for (int i = 0; i < w; i++) n += g_glass[y + r][i] != FramePush::rgb332Wire(f[r * w + i]);
    return n;
}

// How many dots lie on a tear after a push: two neighbors that both changed, and
// the refresh showed one of them a turn before the other. `was` is the frame before.
static long tornDots(const uint8_t* was, const uint8_t* f, int w, int h, int y) {
    const bool lie = w > 320, back = g_turn >= 2;
    const auto turn = [&](int r, int c) {
        const double line = lie ? (back ? 479 - (c * 16 + 8) : c * 16 + 8) : (back ? 479 - (y + r) : y + r);
        return ceil((g_when[y + r][c] - line * LAP / 484) / LAP);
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

// The record is sixteen bits a tile, so about one changed tile in 65536 is
// missed (some 50,000 change in each run below). It may only ever be the odd one,
// and it may not stay: anything that cancels out more often than chance fails.
struct Stale {
    int events = 0, run = 0, longest = 0; long most = 0;
    void see(long bad) {
        if (bad && !run) events++;
        run = bad ? run + 1 : 0;
        if (run > longest) longest = run;
        if (bad > most) most = bad;
    }
    bool fine() const { return events <= 3 && longest <= 170 && most <= 2 * 16 * 8; }
};

int main() {
    PanelStub tft;
    suite("The push says yes to every shape the classic boards draw");
    ck("it starts", FramePush::begin());

    struct Shape { int w, h; const char* name; };
    static const Shape shapes[] = { { 320, 240, "320x240: the glass is the frame, 400 frames running" },
                                    { 240, 320, "240x320, straight after a turn" },
                                    { 480, 320, "480x320" }, { 320, 480 / 2, "320x240 again, after the 3.5\"" } };
    for (const Shape& s : shapes) {
        memset(g_frame, 0, sizeof g_frame);
        bool said = true; g_sent = 0; Stale st;
        for (int i = 0; i < 400; i++) { scribble(g_frame, s.w, s.h); said &= FramePush::push(tft, g_frame, s.w, s.h, 0, 0); st.see(wrong(g_frame, s.w, s.h, 0)); }
        ck(s.name, said && st.fine());
        ck("  and most of it was never sent twice", g_sent < 400L * s.w * s.h * 6 / 10);
    }

    suite("The 3.5\" draws one half and then the other");
    {
        static uint8_t half[2][480 * 160];
        bool said = true; Stale st;
        for (int i = 0; i < 400; i++) for (int b = 0; b < 2; b++) {
            scribble(half[b], 480, 160);
            said &= FramePush::push(tft, half[b], 480, 160, 0, b * 160);
            if (i) st.see(b ? wrong(half[0], 480, 160, 0) + wrong(half[1], 480, 160, 160) : wrong(half[0], 480, 160, 0));
        }
        ck("both halves are right after every push", said && st.fine());
        // Something else drew on the panel: both halves must come back, not only the next one drawn.
        for (auto& r : g_glass) for (auto& p : r) p = 0x1234;
        FramePush::invalidate();
        for (int b = 0; b < 2; b++) FramePush::push(tft, half[b], 480, 160, 0, b * 160);
        ck("after invalidate() both halves are sent whole", wrong(half[0], 480, 160, 0) + wrong(half[1], 480, 160, 160) == 0);
    }

    suite("The safety net");
    {
        for (int i = 0; i < 320 * 240; i++) g_frame[i] = (uint8_t)rnd();
        FramePush::invalidate(); FramePush::push(tft, g_frame, 320, 240, 0, 0);
        for (auto& r : g_glass) for (auto& p : r) p = 0x1234;      // and nobody said so
        g_sent = 0; long most = 0; int pushes = 0;
        while (wrong(g_frame, 320, 240, 0) && pushes < 1000) { const long was = g_sent; FramePush::push(tft, g_frame, 320, 240, 0, 0); pushes++; if (g_sent - was > most) most = g_sent - was; }
        // The cursor's track is as long as the biggest panel, so a 320x240 here waits out the 3.5"'s blocks too.
        ck("a stale screen heals by itself", pushes < 200);
        ck("a little at a time, never a whole frame", most <= 320 * 8);
        static uint8_t top[320 * 120];
        for (auto& p : top) p = (uint8_t)rnd();
        FramePush::push(tft, top, 320, 120, 0, 0);
        for (int y = 0; y < 120; y++) for (int x = 0; x < 320; x++) g_glass[y][x] = 0x1234;
        for (pushes = 0; wrong(top, 320, 120, 0) && pushes < 1000; pushes++) FramePush::push(tft, top, 320, 120, 0, 0);
        ck("also where only half the screen is being drawn", pushes < 200);
    }

    suite("The 3.5\" goes round its refresh");
    {
        g_deaf = 1; ck("a panel that does not say where it is: nothing changes", !FramePush::beamBegin(glassLine)); g_deaf = 0;
        static uint8_t half[2][480 * 160], old[480 * 160];
        struct Way { int w, h, turn; const char* name; };
        static const Way ways[] = { { 480, 160, 1, "lying down" }, { 480, 160, 3, "lying down, the other way up" },
                                    { 320, 240, 0, "standing" }, { 320, 240, 2, "standing on its head" } };
        long before[4], after[4], some[4]; bool right = true, told = true, soon = true;
        for (int pass = 0; pass < 3; pass++) {
            if (pass == 1) told = FramePush::beamBegin(glassLine) && FramePush::s_lap > 16900 && FramePush::s_lap < 17400;
            FramePush::s_patience = pass == 1 ? 40000 : 9000;
            for (int k = 0; k < 4; k++) {
                const Way& v = ways[k]; g_turn = v.turn; long torn = 0; Stale st[2]; g_seed = 77;
                for (int i = 0; i < 300; i++) for (int b = 0; b < 2; b++) {
                    memcpy(old, half[b], sizeof old); scribble(half[b], v.w, v.h);
                    g_us += 9000 + rnd() % 14000;                    // the drawing
                    const double t = g_us; const long was = g_sent;
                    right &= FramePush::push(tft, half[b], v.w, v.h, 0, b * v.h);
                    if (pass == 2 && g_us - t > (g_sent - was) * 0.36 + 9000 + 1500) soon = false;
                    if (i) { st[b].see(wrong(half[b], v.w, v.h, b * v.h)); torn += tornDots(old, half[b], v.w, v.h, b * v.h); }
                }
                right &= st[0].fine() && st[1].fine(); (pass == 0 ? before : pass == 1 ? after : some)[k] = torn;
            }
        }
        ck("it takes the panel's time", told);
        ck("the picture is right after every push", right);
        for (int k = 0; k < 4; k++) {
            printf("    %s: torn dots %ld before, %ld with all the time in the world, %ld as it is set\n", ways[k].name, before[k], after[k], some[k]);
            ck(ways[k].name, before[k] > 0 && after[k] * 50 <= before[k] && some[k] * 3 <= before[k]);
        }
        ck("and it never stands waiting longer than it was told", soon);
        g_turn = 1;
    }

    suite("What it turns down");
    ck("a frame with no buffer", !FramePush::push(tft, nullptr, 320, 240, 0, 0));
    ck("a width that is not whole tiles", !FramePush::push(tft, g_frame, 312, 240, 0, 0));
    ck("a height that is not whole tiles", !FramePush::push(tft, g_frame, 320, 135, 0, 0));
    ck("a frame off the bottom of the panel", !FramePush::push(tft, g_frame, 320, 240, 0, 320));
    ck("every window was filled exactly, and never written past", g_bad == 0);
    return report();
}
