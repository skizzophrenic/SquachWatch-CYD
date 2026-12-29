#pragma once
#include "sdr_radio.h"
#if SQW_SDR
namespace SpectrumEngine {
bool begin();     // after SdrRadio::claimBank()
// The whole band once. listen() is the radio and the math, and may run on the
// other core while the last sweep is drawn; take() hands what it heard to
// SpectrumModel, on the core that draws, and is false if nothing was captured.
void listen();
bool take(uint32_t now);
extern uint32_t sweepUs, tuneUs, lost;
extern float floorDb;
}
#endif
