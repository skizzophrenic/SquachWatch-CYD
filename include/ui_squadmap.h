// SquachWatch-CYD -- SQUAD MAP, from the SQUACHMESH menu: the squad's pins
// (squad_share.h) around this board's GPS fix, in rings with a scale.
// SHARE SPOT (GPS boards) sends this board's own as AT!.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

void uiSquadMapInit(TFT_eSPI& t);
void uiSquadMapTick(TFT_eSPI& t, uint32_t now);
enum class MapHit : uint8_t { NONE, BACK, SHARE };
MapHit uiSquadMapHit(TFT_eSPI& t, int x, int y);
