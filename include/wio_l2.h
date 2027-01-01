#pragma once
#include <stddef.h>
#include <stdint.h>

namespace WioL2 {
constexpr int16_t PANEL_W = 240, PANEL_H = 320;
bool begin();
bool ready();
void backlight(uint8_t duty);
void amp(bool on);
bool cardRestart();          // the card slot's power off and on. False: no card in it
bool wakePressed(uint32_t now);
uint16_t batteryMv();
void sleep();
void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void invert(bool on);
void colorOrder(bool swap);
void setWindow(int16_t x, int16_t y, int16_t right, int16_t bottom);
bool queuePixels(const uint16_t* wire, size_t count, bool first);
void wait();
void pushFallback(const uint8_t* rgb332, int width, int height);
}
