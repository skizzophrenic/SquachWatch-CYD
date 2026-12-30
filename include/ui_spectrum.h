#pragma once
#include <TFT_eSPI.h>
// SPECTRUM: the 2.4 GHz band, four ways (MODE): SIGNAL CITY, SCANNER, BUG SWEEP and
// SURF REPORT. One set of keys, one tuning, one marker for all of them.
// Draws from SpectrumModel and SpectrumSigs; the radio is spectrum_engine.h.
// Zooming and tuning only change what is shown: the radio stays on WiFi's own
// channels whatever is on the glass.
bool uiSpectrumInit(TFT_eSPI* panel, int w, int h);   // false: no memory
void uiSpectrumEnd();
void uiSpectrumPushRow(uint32_t now);                 // this sweep into the histories
// A strip of n rows at a time, in full colour and in the order the wire wants.
using SpectrumOut = void (*)(int x, int y, int w, int n, uint16_t* px);
// For a panel that says which line it is refreshing. A page is sent in a few
// parts, each begun where no refresh shows half of it: how long until part `p`
// can be (us); begin it, true if the refresh runs from the far end; it is out.
struct SpectrumBeam { int (*until)(int p); bool (*start)(int p); void (*stop)(); };
void uiSpectrumDraw(SpectrumOut out, uint32_t now, bool all = false, const SpectrumBeam* beam = nullptr);   // only what changed since the last one, or all of it
bool uiSpectrumTouch(bool down, int x, int y, uint32_t now);   // every pass; true: BACK
void uiSpectrumKey(char k);   // the console's hands: m l t + - [ ] and 0-3 for a tab
