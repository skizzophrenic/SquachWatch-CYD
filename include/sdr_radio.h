#pragma once
// Raw receive captures from the chip's own 2.4 GHz radio, for SPECTRUM.
//
// The capture mechanism -- the "dump engine" that copies the receiver's
// samples into a fixed bank of SRAM -- and its registers come from ESP-SDR
// (https://github.com/ESPARGOS/esp-sdr, GPL-3.0-or-later, (c) its authors).
//
// RECEIVE ONLY, and only ever on a WiFi channel: tuning goes through
// esp_wifi_set_channel(1..13) and nothing else. There is deliberately no way
// here to ask for a frequency.
#include <stdint.h>
#if defined(ESP32)
#include <sdkconfig.h>
#endif
// The Tab5 captures on its ESP32-C6 (sdr_radio_tab5.cpp). Not yet the Waveshare
// 4B: its console is a UART and its panel has no strip path (Tab5Blit::strip565).
#if defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32S3) || (defined(TAB5) && !defined(CROWPANEL_P4) && !defined(WS_P4_4B))
#define SQW_SDR 1
#else
#define SQW_SDR 0
#endif

// The SPECTRUM screen: not the small boards yet (no touch), nor the 3.5" CYD,
// whose screen is drawn half at a time, nor the CrowPanel 7 and the Wio, whose
// panels are not TFT_eSPI's (spectrumStrip()). On the classic ESP32 only the
// new flash layout (BOOT_SIGNAL) has the room.
#if SQW_SDR && !defined(SQW_SMALL) && !defined(CYD35) && !defined(CROWPANEL7) && !defined(WIO_TRACKER_L2_PRO) && \
    (!defined(CONFIG_IDF_TARGET_ESP32) || defined(BOOT_SIGNAL))
#define SQW_SPECTRUM 1
#else
#define SQW_SPECTRUM 0
#endif

#if SQW_SPECTRUM
void consoleSpectrum();   // main.cpp: restart into the screen
void consoleFrameShot();
#endif

#if SQW_SDR
namespace SdrRadio {
// Claims the capture bank out of the heap. Call it before anything else has
// allocated: the bank is at one fixed address, and false means something is
// already sitting on it.
bool claimBank();
// WiFi up in receive, nothing joined, nothing sent. After claimBank().
bool begin();
bool tune(uint8_t channel);           // 1..13
// n samples (256..16380) at 40 MS/s. nullptr when the capture failed. Each
// word: I bits 0-9, Q bits 10-19 (signed), receiver gain index bits 20-27.
const uint32_t* capture(unsigned n, uint32_t* us = nullptr);
void setGain(int index);              // -1 = the chip's own automatic gain
unsigned gainMax();
const char* lastError();
}
#endif
