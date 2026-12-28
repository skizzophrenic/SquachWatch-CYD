// The Cold Open boot intro and the updater's broadcast screen, rendered at any
// panel size, frame by frame, for checking a board before flashing it.
//   ./bootintro full 320x240 out/ 0 6550 250      (full intro, a still every 250 ms)
//   ./bootintro short 240x135 out/ 0 3600 300
//   ./bootintro update 800x480 out/ down 50       (the update screen, a moment)
// Built on its own (make bootintro), with BOOT_SIGNAL, so squachsim is untouched.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
// FreeRTOS, as much as the update screen's begin() touches: no task here, the
// harness calls frame() itself.
typedef void* TaskHandle_t;
inline int xTaskCreatePinnedToCore(void (*)(void*), const char*, int, void*, int, TaskHandle_t*, int) { return 1; }
inline void vTaskDelay(int) {}
#define pdMS_TO_TICKS(x) (x)
#include "Arduino.h"
#include <algorithm>
using std::min; using std::max;   // Arduino has these unqualified
#include "../src/updater_screen.cpp"
#include "png_writer.h"

static void save(TFT_eSPI& tft, const std::string& path) {
    const auto& px = tft.pixelsRGB565();
    std::vector<uint8_t> rgb((size_t)tft.width() * tft.height() * 3);
    for (size_t i = 0; i < px.size(); i++) {
        const uint16_t c = px[i];
        rgb[i * 3] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
        rgb[i * 3 + 1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
        rgb[i * 3 + 2] = (uint8_t)((c & 31) * 255 / 31);
    }
    PngWriter::write(path.c_str(), tft.width(), tft.height(), rgb.data());
}

int main(int argc, char** argv) {
    if (argc < 5) { fprintf(stderr, "usage: bootintro full|short|update WxH outdir/ ...\n"); return 1; }
    const std::string mode = argv[1];
    int W = 320, H = 240;
    sscanf(argv[2], "%dx%d", &W, &H);
    const std::string out = argv[3];
    TFT_eSPI tft(W, H);
    char name[256];
    if (mode == "update") {
        const char* m = argv[4];
        const int pct = argc > 5 ? atoi(argv[5]) : 40;
        UpdScreen::begin(tft, "v1.53.0", "v1.54.0");
        using UpdScreen::Moment;
        Moment mm = !strcmp(m, "join") ? Moment::JOIN : !strcmp(m, "check") ? Moment::CHECK : !strcmp(m, "done") ? Moment::DONE
                  : !strcmp(m, "retry") ? Moment::RETRY : !strcmp(m, "back") ? Moment::BACK : Moment::DOWN;
        UpdScreen::set(mm, "Couldn't reach the site");
        UpdScreen::progress(pct * 20000u, 2000000u);
        for (int i = 0; i < 6; i++) {
            UpdScreen::frame(1000 + i * 700);
            snprintf(name, sizeof name, "%supdate_%s_%dx%d_%d.png", out.c_str(), m, W, H, i);
            save(tft, name);
        }
        return 0;
    }
    const bool full = mode == "full";
    const int from = argc > 4 ? atoi(argv[4]) : 0, to = argc > 5 ? atoi(argv[5]) : 6550, step = argc > 6 ? atoi(argv[6]) : 250;
    // What a board without PSRAM lends: its frame buffer, 76,800 bytes at
    // 320x240 and at 480x320 (half a screen there). It was 160,000 here, which
    // hid that the 3.5" had room for only the top of him. An eighth argument
    // sets another size.
    std::vector<uint8_t> lend(argc > 7 ? (size_t)atoi(argv[7]) : 76800);
    if (!UpdScreen::beginBoot(tft, lend.data(), lend.size(), full, "v1.54.0")) { fprintf(stderr, "beginBoot refused\n"); return 2; }
    for (int ms = from; ms <= to; ms += step) {
        if (!UpdScreen::drawBoot((uint32_t)ms)) break;
        snprintf(name, sizeof name, "%s%s_%dx%d_%05d.png", out.c_str(), mode.c_str(), W, H, ms);
        save(tft, name);
    }
    UpdScreen::endBoot();
    return 0;
}
