// A check on each packet the ESP32-S3's WiFi library takes off the radio.
//
// HUMAN SENSING reads the radio's signal measurements (CSI). The radio puts them in front of the
// packet they belong to and says how long they are, and the library takes that length off to find
// the packet. Now and then the radio claims measurements it did not add, mostly while something on
// the channel is downloading: a packet of 140 bytes with "128 bytes" of them, where its own header
// is 44. The library works out -32 bytes of packet, and a copy takes that for 4 GB: it runs on over
// the program in memory, and the board freezes and restarts. Caught in the debugger on two boards
// (2026-12-30). The classic ESP32's library has a check for this (wdev_csi_hw_bug_check); in the
// ESP32-S3's the same check is empty.
//
// Such a packet is thrown away here, the library's own way. Only a packet that claims measurements
// is looked at, so nothing changes for the detector, which never asks for them. The routine lives
// in the chip and the library calls it through a table: extra_script.py links a copy of libpp.a
// whose table has the function below in that place.
#if defined(SQW_WIFI_GUARD)
#include <Arduino.h>

struct RxPiece {                 // the radio's list of filled buffers
    uint32_t size : 12, length : 12, offset : 5, start : 1, end : 1, owner : 1;
    uint8_t* buf;
    RxPiece* next;
};
extern "C" {
    extern RxPiece* volatile wDevCtrl[];                         // the first word: the packet's first piece
    uint32_t wdev_csi_len_align(const void* buf);                // the measurements' length, as the library reads it
    void wDev_ProcessRxSucData(RxPiece* last, uint32_t pieces);
    void wDev_DiscardFrame(RxPiece* last, uint32_t pieces);
}
volatile uint32_t g_wifiMislabeled = 0;

extern "C" __attribute__((used, noinline)) void sqw_wifi_packet(RxPiece* last, uint32_t pieces) {
    const RxPiece* first = wDevCtrl[0];
    const uint32_t csi = first && first->buf ? wdev_csi_len_align(first->buf) & 0xFFFF : 0;
    // The radio's header (44), the measurements, and at least the packet's first word.
    if (csi && first->length < 44 + csi + 4) {
        g_wifiMislabeled = g_wifiMislabeled + 1;
        wDev_DiscardFrame(last, pieces);
        return;
    }
    wDev_ProcessRxSucData(last, pieces);
}
#endif
