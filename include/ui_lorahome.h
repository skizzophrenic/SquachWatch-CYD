// SquachWatch-CYD — LORA, the landing page for the radio on the T-Deck and the
// L2 Pro.
//
// One screen with what the radio knows right now: a radar of who is around,
// how well it hears in one word, who is nearest, the last 80 seconds of
// signal, and under them the chats (ui_lorachat.h) with their tabs, their
// typing and their buttons. Picked on 2026-12-30 ("Mission Control, tidied")
// out of three; it took over from the four numbers and the small print of
// 2026-10-15.
//
// The radar is honest. A node that has sent its position sits at its real
// bearing and distance (log scale, rings in miles) when the board has a fix;
// a node without one sits on the dotted ring at the rim, spaced out, because
// one antenna gives no direction. A filled dot was heard directly, a hollow
// one only through relays, and signal strength is never drawn as distance.
//
// Opened by Enter on the home screen and by the LORA button. Built only with
// SQUACH_LORA on the T-Deck.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "lora_pkt.h"

enum class LoraHomeHit : uint8_t { NONE = 0, BACK, SETTINGS, CHANNEL, COMPOSE, TAB_MESHTASTIC, TAB_MESHCORE, TAB_DMS, CHAT, RADAR_DOT };

void        uiLoraHomeInit(TFT_eSPI& t);
void        uiLoraHomeTick(TFT_eSPI& t, uint32_t now);
LoraHomeHit uiLoraHomeHit(TFT_eSPI& t, int x, int y);
// 0 Meshtastic, 1 MeshCore, 2 PRIVATE, the list of people.
void        uiLoraHomeSetTab(uint8_t tab);
// RADAR_DOT: the node whose dot on the dish was tapped.
uint32_t    uiLoraHomeTappedPeer();
Lora::Proto uiLoraHomeTappedProto();
