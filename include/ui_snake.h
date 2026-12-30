// SquachWatch-CYD -- SNAKE, the ARCADE background's own game. A tap on one
// of the arcade's cabinets starts it (Theme::arcadeCabinetAt). Touch only:
// a tap steers toward the side of the head it lands on.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

void uiSnakeInit(TFT_eSPI& t, uint32_t now);
void uiSnakeTick(TFT_eSPI& t, uint32_t now);
// A tap steers (toward the side of the head it lands on) or, once over,
// starts again. True for BACK.
bool uiSnakeTap(TFT_eSPI& t, int x, int y, uint32_t now);
