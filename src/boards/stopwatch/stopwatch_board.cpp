#if defined(M5_STOPWATCH)
#include "boards/stopwatch/stopwatch_board.h"
#include "boards/stopwatch/stopwatch_geometry.h"
#include "frame_push.h"
#include "settings.h"
#include <M5Unified.h>
#include "boards/stopwatch/stopwatch_input.h"
#include <driver/gpio.h>
#include <esp_timer.h>
#include <freertos/queue.h>

namespace StopWatch {
namespace {
bool up = false;
bool haveTouchSample = false;
struct Edge { uint32_t at; uint8_t mask; };
QueueHandle_t edges = nullptr;
esp_timer_handle_t keyTimer = nullptr;
StopWatchInput::Contacts contacts;

void samplePins(void*) {
    // M5Unified configures GPIO2 (yellow) and GPIO1 (blue) active low.
    const uint8_t mask = (!gpio_get_level(GPIO_NUM_2) ? 1 : 0)
                       | (!gpio_get_level(GPIO_NUM_1) ? 2 : 0);
    const uint32_t now = millis();
    if (!contacts.changed(mask, now)) return;
    const Edge event{now, mask};
    if (xQueueSend(edges, &event, 0) != pdTRUE) {
        // Discard stale gestures after an unusually long stall. Never lose
        // the last release, which would leave a button held indefinitely.
        xQueueReset(edges);
        xQueueSend(edges, &event, 0);
    }
}

void startKeys() {
    edges = xQueueCreate(16, sizeof(Edge));
    if (!edges) return;
    esp_timer_create_args_t args{};
    args.callback = samplePins;
    args.name = "watch.keys";
    if (esp_timer_create(&args, &keyTimer) == ESP_OK &&
        esp_timer_start_periodic(keyTimer, 5000) == ESP_OK) return;
    if (keyTimer) esp_timer_delete(keyTimer);
    vQueueDelete(edges);
    edges = nullptr;
}

int rows = 0;
int padX = 0, padY = 0;
uint16_t colors[256];
// A typed pixel buffer bypasses M5GFX's ambiguous uint16_t/swapBytes overload.
lgfx::rgb565_t row[StopWatchGeometry::PANEL];
uint16_t swapRedBlue(uint16_t c) {
    return (c & 0x07E0) | ((c & 0xF800) >> 11) | ((c & 0x001F) << 11);
}
}

bool begin() {
    if (up) return true;
    auto cfg = M5.config();
    cfg.serial_baudrate = 0; // main.cpp already configured native USB
    cfg.fallback_board = m5::board_t::board_M5StopWatch;
    cfg.external_display_value = 0;
    cfg.output_power = false;
    cfg.internal_mic = false;
    cfg.internal_spk = false;
    cfg.internal_imu = false;
    cfg.internal_rtc = false;
    M5.begin(cfg);
    // Do not claim success based on fallback_board: require a real panel.
    up = M5.Display.getBoard() == m5gfx::board_t::board_M5StopWatch
        && M5.Display.width() >= StopWatchGeometry::PANEL
        && M5.Display.height() >= StopWatchGeometry::PANEL;
    if (!up) {
        Serial.println("[stopwatch] M5GFX did not initialize the StopWatch panel");
        return false;
    }
    M5.Display.setRotation(0);
    // M5GFX 0.2.26 exposes 468x468 for the specified 466x466 glass.
    padX = StopWatchGeometry::driverPadding(M5.Display.width());
    padY = StopWatchGeometry::driverPadding(M5.Display.height());
    M5.Display.fillScreen(0);
    M5.Power.setVibration(0);
    for (int c = 0; c < 256; ++c) {
        const uint16_t wire = FramePush::rgb332Wire(static_cast<uint8_t>(c));
        colors[c] = (wire >> 8) | (wire << 8); // native RGB565 for M5GFX
    }
    Serial.printf("[stopwatch] CO5300 driver %dx%d, native 466x466 circular layout, touch %s\n",
                  M5.Display.width(), M5.Display.height(), hasTouch() ? "yes" : "NO");
    return true;
}

bool ready() { return up; }
bool hasTouch() { return up && M5.Display.touch() != nullptr; }
bool readTouch(int16_t& x, int16_t& y) {
    if (!hasTouch()) return false;
    // M5.update() already read the CST820 and converted its coordinates.
    // A second I2C transaction can lose a short contact before pollTouch().
    if (haveTouchSample) {
        haveTouchSample = false;
        if (!M5.Touch.getCount()) return false;
        const auto& point = M5.Touch.getDetail();
        if (!point.isPressed()) return false;
        return StopWatchGeometry::toLogical(point.x, point.y, x, y, M5.Display.width(), M5.Display.height());
    }
    // Boot and calibration also poll directly outside the main loop.
    lgfx::touch_point_t p;
    if (M5.Display.getTouch(&p, 1) < 1) return false;
    return StopWatchGeometry::toLogical(p.x, p.y, x, y, M5.Display.width(), M5.Display.height());
}
void brightness(uint8_t value) { if (up) M5.Display.setBrightness(value); }
void update() {
    if (!up) return;
    M5.update();
    haveTouchSample = M5.Touch.isEnabled();
    static bool started = false;
    if (!started) {
        startKeys();
        Serial.printf("[stopwatch] buttons: %s\n", edges ? "5 ms sampler" : "frame polling");
        started = true;
    }
}
void powerOff() {
    if (!up) return;
    M5.Power.setVibration(0);
    M5.Display.setBrightness(0);
    M5.Power.powerOff(); // StopWatch M5PM1 shutdown, with the library's sleep fallback.
}
bool buttonSample(bool& left, bool& right, uint32_t& at) {
    static uint8_t held = 0;
    at = millis();
    if (!edges) {
        left = up && M5.BtnA.isPressed();
        right = up && M5.BtnB.isPressed();
        return false;
    }
    Edge e;
    const bool changed = xQueueReceive(edges, &e, 0) == pdTRUE;
    if (changed) { held = e.mask; at = e.at; }
    left = held & 1;
    right = held & 2;
    return changed;
}
bool batteryState(uint8_t& percent, bool& charging) {
    if (!up) return false;
    static uint32_t sampled = 0;
    static int level = -1;
    static bool charge = false;
    if (!sampled || millis() - sampled >= 2000) {
        sampled = millis();
        level = M5.Power.getBatteryLevel();
        charge = M5.Power.isCharging() == m5::Power_Class::is_charging;
    }
    if (level < 0) return false;
    percent = static_cast<uint8_t>(level > 100 ? 100 : level);
    charging = charge;
    return true;
}
void fillRect(int x, int y, int w, int h, uint16_t color) {
    using namespace StopWatchGeometry;
    if (!up || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > WIDTH) w = WIDTH - x;
    if (y + h > HEIGHT) h = HEIGHT - y;
    if (Settings::rgbSwapped()) color = swapRedBlue(color);
    if (w > 0 && h > 0) M5.Display.fillRect(padX + LEFT + x, padY + TOP + y, w, h, color);
}
void invert(bool enabled) { if (up) M5.Display.invertDisplay(enabled); }
void push(const uint8_t* pixels, int w, int h, int x, int y,
          const uint8_t* backdrop, uint16_t surround) {
    using namespace StopWatchGeometry;
    rows = 0;
    if (!up || !pixels || w <= 0 || h <= 0 || w > WIDTH || h > HEIGHT) return;
    const int x0 = x < 0 ? -x : 0;
    const int x1 = x + w > WIDTH ? WIDTH - x : w;
    if (x0 >= x1) return;
    const bool swap = Settings::rgbSwapped();
    M5.Display.startWrite();
    // rgb565_t selects the native-color converter regardless of swapBytes.
    // This applies equally to avatar pixels, backgrounds and partial updates.
    // A complete frame owns the entire glass, including transitions away
    // from the animated home screen. Never leave the previous scene's rim.
    if (x == 0 && y == 0 && w == WIDTH && h == HEIGHT) {
        for (int py = 0; py < PANEL; ++py) {
            for (int px = 0; px < PANEL; ++px) {
                uint16_t c = surround;
                if (px >= LEFT && px < LEFT + WIDTH && py >= TOP && py < TOP + HEIGHT)
                    c = colors[pixels[(py - TOP) * WIDTH + px - LEFT]];
                else if (backdrop) c = colors[backdrop[py * PANEL + px]];
                row[px] = swap ? swapRedBlue(c) : c;
            }
            M5.Display.pushImage(padX, padY + py, PANEL, 1, row);
            ++rows;
        }
        M5.Display.endWrite();
        return;
    }
    for (int sy = 0; sy < h; ++sy) {
        if (y + sy < 0 || y + sy >= HEIGHT) continue;
        for (int sx = x0; sx < x1; ++sx) {
            const uint16_t c = colors[pixels[sy * w + sx]];
            row[sx - x0] = swap ? swapRedBlue(c) : c;
        }
        M5.Display.pushImage(padX + LEFT + x + x0, padY + TOP + y + sy, x1 - x0, 1, row);
        ++rows;
    }
    M5.Display.endWrite();
}
int lastRows() { return rows; }
}
#endif
