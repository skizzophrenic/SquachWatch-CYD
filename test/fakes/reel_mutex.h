#pragma once
#include <mutex>
struct portMUX_TYPE { std::mutex mutex; };
#define portMUX_INITIALIZER_UNLOCKED {}
inline void portENTER_CRITICAL(portMUX_TYPE* mux) { mux->mutex.lock(); }
inline void portEXIT_CRITICAL(portMUX_TYPE* mux) { mux->mutex.unlock(); }
