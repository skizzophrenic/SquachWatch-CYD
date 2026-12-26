// The Cold Open boot intro and the broadcast update screen (src/updater_screen.cpp)
// in the emulator: the real file, with as much FreeRTOS as it touches. The
// emulator draws them from the loop, so the task is never started.
typedef void* TaskHandle_t;
inline int xTaskCreatePinnedToCore(void (*)(void*), const char*, int, void*, int, TaskHandle_t*, int) { return 1; }
inline void vTaskDelay(int) {}
#define pdMS_TO_TICKS(x) (x)
#include "Arduino.h"
#include <algorithm>
using std::min; using std::max;   // Arduino has these unqualified
#include "../src/updater_screen.cpp"
