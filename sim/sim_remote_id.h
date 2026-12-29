// DSQWatch PC emulator -- a made-up drone's own Remote ID broadcast.
//
// Three real ASTM F3411 adverts (Basic ID, Location, System) pushed through
// the engine's mergeRemoteId(), which in the emulator runs the REAL decoder,
// so the drone's INFO page shows genuinely decoded values: its serial, where
// the aircraft is and where the pilot is standing. Sent from the drone
// detection's own address, so the INFO page matches the two up.
//
// Placed round Bluff Creek, the project's one example place (never any other
// real location): the aircraft ~350 m north-east at 120 m, the pilot ~70 m
// off the board. Used by the one-shot renderer.
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include "detection.h"
#include <string.h>

inline void simDroneRemoteId(DetectionEngine& eng, const uint8_t mac[6]) {
    auto put32 = [](uint8_t* p, int32_t v) {
        p[0] = (uint8_t)(v & 0xFF);         p[1] = (uint8_t)((v >> 8) & 0xFF);
        p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF);
    };
    uint8_t msg[3][25];
    memset(msg, 0, sizeof msg);
    msg[0][0] = (0x0 << 4) | 0x2;              // Basic ID
    msg[0][1] = (0x1 << 4) | 0x2;              // a serial number, a multirotor
    memcpy(msg[0] + 2, "SIMDRONE-0001       ", 20);
    msg[1][0] = (0x1 << 4) | 0x2;              // Location: the aircraft
    put32(msg[1] + 5,  414418000);             // 41.44180
    put32(msg[1] + 9, -1236931000);            // -123.69310
    { const uint16_t alt = (uint16_t)((120 + 1000) * 2);
      msg[1][15] = (uint8_t)(alt & 0xFF); msg[1][16] = (uint8_t)(alt >> 8); }
    msg[2][0] = (0x4 << 4) | 0x2;              // System: the operator
    put32(msg[2] + 2,  414395000);             // 41.43950
    put32(msg[2] + 6, -1236952000);            // -123.69520
    for (int i = 0; i < 3; i++) {
        uint8_t adv[32];
        adv[0] = 1 + 2 + 27;                   // AD type + UUID + body
        adv[1] = 0x16;                         // service data, 16-bit UUID
        adv[2] = 0xFA; adv[3] = 0xFF;          // 0xFFFA, little endian
        adv[4] = 0x0D;                         // ODID application code
        adv[5] = (uint8_t)(i + 1);             // message counter
        memcpy(adv + 6, msg[i], 25);
        eng.mergeRemoteId(mac, adv, (uint8_t)(1 + adv[0]));
    }
}
