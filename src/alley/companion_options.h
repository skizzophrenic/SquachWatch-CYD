#pragma once
#include <cstdint>
#include "developer_layout.h"

namespace CompanionOptions {
inline uint16_t CatSizes[] = {AlleyLayout::CatScale[0], AlleyLayout::CatScale[1], AlleyLayout::CatScale[2]};
inline uint16_t BoxSizes[] = {AlleyLayout::BoxScale[0], AlleyLayout::BoxScale[1], AlleyLayout::BoxScale[2]};
inline constexpr uint8_t DialogueSeconds[] = {0, 2, 4, 6, 9, 12, 15};
inline constexpr uint8_t AlleySoundCount = 11;
// Per-cue baseline chosen by the owner, separate from the live 0-100% trim.
// This lets the mixer save a carefully balanced mix as the new 100% reference.
inline uint8_t AlleySoundBaseline[AlleySoundCount] = {100, 80, 80, 30, 20, 40,
                                                       20, 50, 50, 50, 5};
inline uint8_t AlleySoundVolume[AlleySoundCount] = {100, 100, 100, 100, 100, 100,
                                                     100, 100, 100, 100, 100};
inline bool AlleySoundEnabled[AlleySoundCount] = {true, true, true, true, true, true,
                                                   true, true, true, true, true};
inline uint8_t cat = 1, box = 1, dialogue = 0, volume = 50;
inline bool muted = false, alleyway = false, showSquachy = true;
inline bool squachyVisible() { return !alleyway || showSquachy; }
inline bool wifiListening = true;
inline bool scenePainted = false, inStore = false;
inline const char* bleStatus = "OFF";
inline const char* wifiStatus = "ON";
inline const char* preset(uint8_t index) { return index == 0 ? "S" : index == 1 ? "M" : "L"; }

inline uint32_t dialogueMs(uint32_t automatic) {
    return DialogueSeconds[dialogue] ? uint32_t(DialogueSeconds[dialogue]) * 1000 : automatic;
}
}
