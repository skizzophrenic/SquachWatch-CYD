// SquachWatch-CYD -- the updater's screen, "Signal Intrusion".
//
// A nod to the 1987 TV hijack: a ribbed panel sweeping behind Squachy up close
// in his updater costume, jump cuts, VHS damage, a station's words for every
// moment, and Squachy talking in subtitles. Designed in the Updater Look Lab
// (look E, pass 5). It draws itself on its own task, in strips, so the
// download carries on underneath; the updater only says what is happening.
#pragma once
#if defined(SQW_UPDATER) || defined(BOOT_SIGNAL)
#include <stdint.h>
#include <TFT_eSPI.h>

namespace UpdScreen {

enum class Moment : uint8_t { JOIN, DOWN, CHECK, DONE, RETRY, BACK, LIVE };

// Starts the screen. `from` and `to` are the versions it shows.
// A board that does not draw through TFT_eSPI's SPI bus (the CrowPanel 7,
// the Tab5, the QSPI boards) gives its own way to put a block of RGB565
// pixels on the panel, before begin()/beginBoot(). Pixels arrive in the
// order setSwapBytes(true) expects: native 16-bit values.
using PushFn = void (*)(int x, int y, int w, int h, uint16_t* px);
using WaitFn = void (*)();
void setPusher(PushFn push, WaitFn wait = nullptr);
#if defined(BOOT_SIGNAL) && !defined(SQW_UPDATER)
// Draw into the app's own 8-bit frame instead (fb = frame.getPointer(), its
// width and height), for the board's usual push to send. nullptr: direct.
void setFrameTarget(uint8_t* fb, int fw, int fh);
// The broadcast inside SquachWatch while it downloads its own update: lend
// it a buffer (2 strips + 16 KB at least), then drawInApp() from the loop.
bool beginInApp(TFT_eSPI& tft, uint8_t* lend, size_t len, const char* from, const char* to);
void drawInApp(uint32_t ms);
void endInApp();
#endif
void begin(TFT_eSPI& tft, const char* from, const char* to);
// What is happening now. `why` is the short reason for RETRY and BACK.
void set(Moment m, const char* why = nullptr);
// Download progress, bytes so far of the whole image.
void progress(uint32_t got, uint32_t total);
// RETRY counts down to this millis().
void retryAt(uint32_t when);

#if defined(BOOT_SIGNAL) && !defined(SQW_UPDATER)   // the boot intro: SquachWatch only, never the updater
// The boot intro, "Cold Open": the owner's recipe from the Boot Intro Lab.
// Drawn from the loop into memory it is lent (the main screen's frame buffer,
// at least ~36 KB). `full` plays the whole 6.9 s; otherwise the 3 s cut.
// The close-ups: true once they are found (the updater layout reads the
// updater's copy) and checked. forgetArt() makes the next call look again.
bool artReady();
void forgetArt();
const uint8_t* plainFace();   // the 5x7 letters, five columns each
bool beginBoot(TFT_eSPI& tft, uint8_t* lend, size_t len, bool full, const char* version);
bool drawBoot(uint32_t ms);   // false once it has finished
void endBoot();
void setShowCut(bool on);   // the boot intro's short cut inside the show: no STARTING bar
#endif

}  // namespace UpdScreen

#endif
