// Compile the actual player against a deterministic task/panel scheduler.
// A slow SD read must not let close()/resize take memory away from its worker.
#include "test_util.h"
#include <cstdlib>
#include <stdlib.h>
#include <atomic>
#include "fakes/reel_mutex.h"
#include <cstring>
#include <strings.h>
#ifdef _WIN32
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
static unsigned ticks, finishAt, panelWaits;
struct StopWorker {};
static unsigned notifications;
static void* watched[3];
static bool freedByDecoder, freedByPanel;
static void testFree(void*);
static void vTaskDelay(unsigned);
static unsigned ulTaskNotifyTake(int, unsigned) {
    if (++notifications > 1) throw StopWorker{};
    return 1;
}
static void xTaskNotifyGive(TaskHandle_t) {}
static int xTaskCreatePinnedToCore(void (*)(void*), const char*, unsigned, void*, int, TaskHandle_t* h, int) { *h = (void*)1; return pdPASS; }
static void* heap_caps_malloc(size_t n, unsigned) { return malloc(n); }
#define free testFree
#include "../src/theater.cpp"
#undef free
void theaterFill(char*, size_t) {}
namespace FramePush { void asyncWait() { ++panelWaits; } }
static void testFree(void* p) {
    for (void* q : watched) if (p && p == q) {
        if (Theater::s_busy) freedByDecoder = true;
        if (!panelWaits) freedByPanel = true;
    }
    free(p);
}
static void vTaskDelay(unsigned n) {
    ticks += n;
    // Completing a job publishes a picture, exactly as the other core does.
    if (ticks >= finishAt) Theater::s_busy = false;
    if (ticks > 2000) { fprintf(stderr, "worker never drained\n"); exit(2); }
}
static void busyFor(unsigned n) { ticks = 0; finishAt = n; Theater::s_busy = true; }
int main() {
    suite("An SD worker slower than 400 ticks");
    busyFor(650);
    Theater::jpegIdle();
    ck("wait returns only after decoder releases its resources", !Theater::s_busy && ticks >= 650);
    busyFor(700);
    Theater::s_n = 99;
    Theater::close();
    ck("close drains the worker before discarding reel state", !Theater::s_busy && ticks >= 700 && !Theater::ready());
    busyFor(650);
    Theater::s_w = 400; Theater::s_h = 240;
    Theater::s_jpicCap = 1;
    for (int k = 0; k < 3; ++k) watched[k] = Theater::s_jpic[k] = malloc(2);
    panelWaits = 0;
    ck("picture allocation succeeds", Theater::jpegStart());
    ck("resize never frees a decoder's live picture", !freedByDecoder && !Theater::s_busy && ticks >= 650);
    ck("resize never frees a panel's live picture", !freedByPanel && panelWaits > 0);
    ticks = 0; Theater::s_busy = false; Theater::jpegIdle();
    ck("an idle worker needs no delay", ticks == 0);
    suite("Back-to-back JPEG jobs leave time for CPU0's idle task");
    FILE* reel = tmpfile();
    if (!reel) return 2;
    const uint8_t bytes[68] = {64, 0, 0, 0}; // one frame, decoded by the fake JPEGDEC
    fwrite(bytes, 1, sizeof bytes, reel); fflush(reel);
    Theater::s_fd = fileno(reel); Theater::s_cur = Theater::s_curOff = 0;
    Theater::s_want = 0; Theater::s_busy = true; notifications = 0; ticks = 0;
    try { Theater::jpegTask(nullptr); } catch (const StopWorker&) {}
    ck("the worker decoded the supplied frame", Theater::jpegStatsTake().frames > 0);
    ck("a completed decode blocks for at least one scheduler tick", ticks >= 1);
    fclose(reel); Theater::s_fd = -1;
    return report();
}
