#pragma once
#include "sdr_radio.h"
#if SQW_SDR
namespace SpectrumEngine {
bool begin();     // after SdrRadio::claimBank()
bool sweep();     // the whole band once, into SpectrumModel; false if nothing was captured
extern uint32_t sweepUs, tuneUs, lost;
extern float floorDb;
}
#endif
