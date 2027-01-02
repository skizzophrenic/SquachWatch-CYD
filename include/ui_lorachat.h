// SquachWatch-CYD — LORA CHATS: what the LoRa listener decoded, one chat per
// network and one for private messages. On the T-Deck and the L2 Pro they are
// bubbles, the newest at the bottom, and can be answered; on a watch a list,
// the newest at the top, to read. Built only with SQUACH_LORA.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "lora_pkt.h"

enum class LoraChatHit : uint8_t { NONE = 0, TAB_MESHTASTIC, TAB_MESHCORE, CHANNEL, TAB_DMS, COMPOSE, BACK };

void        uiLoraChatInit(TFT_eSPI& t);
void        uiLoraChatResume(TFT_eSPI& t);   // back from an alert, keeping the tab and the scroll
void        uiLoraChatTick(TFT_eSPI& t, uint32_t now);
void        uiLoraChatScroll(int delta);   // positive = older
LoraChatHit uiLoraChatHit(TFT_eSPI& t, int x, int y);
void        uiLoraChatSelect(uint8_t tab); // 0 Meshtastic, 1 MeshCore, 2 DMs (the list)
// The DMs tab, open on the conversation with that Meshtastic node.
void        uiLoraChatOpenDm(uint32_t peer, Lora::Proto p = Lora::Proto::MESHTASTIC);
// Private messages to us not yet looked at, every conversation together.
uint16_t    uiLoraChatDmUnread();
// When the conversation with that node was last open (millis): the Cardputer
// Zero's own LoRa page marks what came after it NEW.
uint32_t    uiLoraChatDmSeenMs(uint32_t peer);
// A tap that is not a tab or the chip: a conversation in the DMs list (opens
// it), "< ALL DMs" (back to the list), a line in the MESHTASTIC tab (opens a
// conversation with whoever said it). True when it did something.
bool        uiLoraChatTap(int x, int y, uint32_t now);
// BACK inside a conversation: out to the list of them. False when none is open.
bool        uiLoraChatBack();
// The LORA page's lower half is these chats too, a line each, on the same tab
// and with the same typing: the tabs at tabsY, the newest lines under them,
// what is being typed, and the buttons. And where a tap on it landed.
uint8_t     uiLoraChatTab();
void        uiLoraChatBrief(TFT_eSPI& t, uint32_t now, int tabsY, int tabsH);
LoraChatHit uiLoraChatHit(TFT_eSPI& t, int x, int y, int tabsY, int tabsH);
// A word where the typing goes, for a couple of seconds.
void        uiLoraChatSay(const char* s, uint32_t now);

// Messages decoded since the chats were last open, both networks together,
// for the LORA CHATS row.
uint16_t    uiLoraChatUnread();
// The T-Deck's keyboard while the chats are up: printable keys type, '\b'
// deletes, '\n' sends what is typed on the open tab's network.
void        uiLoraChatKey(char c, uint32_t now);
// The T-Deck compose line's channel chip (CHANNEL above): step the open tab's
// network to its next channel that can be sent on (Lora::Chan::txStep). False
// when there is no other: the page then opens the list, to add one.
bool        uiLoraChatStepChannel(uint32_t now);

#if defined(WIO_TRACKER_L2_PRO)
void uiLoraChatEditText(TFT_eSPI& t);
void uiLoraChatFinishText(bool save, uint32_t now);
#endif
