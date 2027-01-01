// Run the player's hint and statistics code with two host threads.
#include "test_util.h"
#include <atomic>
#include <thread>
#include <cstdlib>
#include <strings.h>
#include "fakes/reel_mutex.h"
#ifdef _WIN32
#include <cstring>
static const char* strcasestr(const char* s, const char* needle) {
    for (; *s; ++s) if (!strncasecmp(s, needle, strlen(needle))) return s;
    return *needle ? nullptr : s;
}
#endif
#define SQUACHSIM 1
#define ARDUINO_ARCH_ESP32 1
#define FREENOVE_S3 1
#define SQW_S3 1
#define BOARD_HAS_PSRAM 1
#define SQW_THEATER_JPEG 1
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_INTERNAL 2
#define MALLOC_CAP_8BIT 4
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
using TaskHandle_t = void*;
static void vTaskDelay(unsigned) {}
static unsigned ulTaskNotifyTake(int, unsigned) { return 1; }
static void xTaskNotifyGive(TaskHandle_t) {}
static int xTaskCreatePinnedToCore(void (*)(void*), const char*, unsigned, void*, int, TaskHandle_t*, int) { return pdPASS; }
static void* heap_caps_malloc(size_t n, unsigned) { return malloc(n); }
#include "../src/theater.cpp"
void theaterFill(char*, size_t) {}
namespace FramePush { void asyncWait() {} }

int main() {
    suite("Seek hints");
    Theater::hintSet(10, 100);
    Theater::s_cur = Theater::s_curOff = 0;
    Theater::hintSeek(15);
    ck("an earlier hint positions the reader", Theater::s_cur == 10 && Theater::s_curOff == 100);
    Theater::hintSet(20, 200);
    Theater::s_cur = Theater::s_curOff = 0;
    Theater::hintSeek(15);
    ck("a later hint does not move the reader", Theater::s_cur == 0 && Theater::s_curOff == 0);
    Theater::hintSet(0, 0);
    std::atomic<bool> done{false};
    constexpr unsigned JOBS = 100000;
    std::thread writer([&] {
        for (unsigned i = 0; i < JOBS; ++i) {
            const uint32_t frame = i % 1000 + 1;
            Theater::hintSet(frame, frame * 16 + 3);
            if (i % 97 == 0) Theater::hintSet(0, 0);
            if (i % 32 == 0) std::this_thread::yield();
        }
        done = true;
    });
    unsigned wrong = 0;
    do {
        const auto h = Theater::hintGet();
        if (h.offset ? h.offset != h.frame * 16 + 3 : h.frame != 0) ++wrong;
    } while (!done);
    writer.join();
    ck("concurrent reads see a complete hint or a clear", wrong == 0);
    Theater::gameFree();
    const auto cleared = Theater::hintGet();
    ck("closing game metadata clears the whole hint", cleared.frame == 0 && cleared.offset == 0);

    suite("JPEG statistics");
    Theater::jpegStatsTake();
    const auto empty = Theater::jpegStatsTake();
    ck("empty window has zero totals", empty.us == 0 && empty.frames == 0);
    done = false;
    std::thread decoder([&] {
        for (unsigned i = 0; i < JOBS; ++i) {
            Theater::jpegStatsAdd(7);
            if (i % 32 == 0) std::this_thread::yield();
        }
        done = true;
    });
    uint64_t us = 0, frames = 0; wrong = 0;
    auto drain = [&] {
        const auto stats = Theater::jpegStatsTake();
        if (stats.us != stats.frames * 7) ++wrong;
        us += stats.us; frames += stats.frames;
    };
    do { drain(); } while (!done);
    decoder.join(); drain();
    ck("each window contains matching time and frame totals", wrong == 0);
    ck("every completed frame is counted once", frames == JOBS);
    ck("every decode time is counted once", us == uint64_t(JOBS) * 7);
    const auto after = Theater::jpegStatsTake();
    ck("draining resets both fields", after.us == 0 && after.frames == 0);
    return report();
}
