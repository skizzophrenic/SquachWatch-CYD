// SquachWatch-CYD -- what is left of Squachy: this board's name on the squad
// radio, how often it has started, and what it caught last.
//
// The name is SquachMesh's (mesh.cpp puts it in the advert, by number or as
// typed), and the LoRa node name when none is set. Everything is stored where
// it always was, under "squachy" in NVS, so a board keeps its name across an
// update.
#pragma once
#include <stdint.h>
#include "state.h"

namespace Squachy {
    // The typed name if there is one, or the one picked from the list.
    const char* nickname();
    void        cycleNickname();
    uint8_t     nicknameIndex();
    const char* nicknameAt(uint8_t idx);   // somebody else's, by number

    static const uint8_t CUSTOM_NAME_MAX = 12;
    const char* customName();              // nullptr when none was typed
    void        setCustomName(const char* n);   // nullptr or "" takes it off

    void     noteBoot();                   // once a start, from setup()
    uint32_t bootCount();

    // The last thing caught, or UNKNOWN: the "did you see that?" emote's subject.
}
