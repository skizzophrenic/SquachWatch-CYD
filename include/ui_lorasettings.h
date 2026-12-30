// SquachWatch-CYD — LORA SETTINGS, on the T-Deck and the L2 Pro.
//
// Reached only from SETTINGS on the LORA page, and BACK returns there. The
// main Settings keeps its own LoRa rows as they were.
//
// Six cards, each opening a page of its own that fits without scrolling:
//   RADIO     LISTEN TO, PRESET, REGION, OWN FREQUENCY (typed: "915.0" or
//             "915.0 250 11 5")
//   SENDING   POWER, HOPS, YOUR NAME, SHORT NAME, SAY YOUR NAME
//   CHANNELS  the decoders' channel keys: a list, and a page for each one.
//             A saved key is only ever shown as its first and last four
//             characters
//   CHATS     MESSAGE SOUND, KEEP CHATS, CLEAR CHATS, FORGET NAMES
//   SCREEN    LOOK, ALERTS HERE, DETECTIONS
//   LOOKUPS   ONLINE LOOKUPS and its three switches
// ON and OFF flip where they are; a card with more answers opens a page with
// all of them as buttons. What is typed has a page too, with CANCEL and SAVE:
// Enter saves, and an empty line means the default.
//
// Built with SQUACH_LORA on those two, and in the emulator (SQUACH_LORA_FAKE).
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class LoraSetHit : uint8_t { NONE = 0, BACK };

// `fresh`: from the LORA page (top of the main list); false keeps where it
// was, for coming back from an ALERT card.
void       uiLoraSettingsInit(TFT_eSPI& t, bool fresh);
// After Init, from a button that needs something set first: SENDING when
// sending is off, and when there is no other channel to send on, the open
// MeshCore ones to pick from, or the list for Meshtastic, which has no such
// thing. BACK on that page leaves for where the button was.
enum class LoraSetDoor : uint8_t { SENDING, CHANNELS, OPEN_MESHCORE };
void       uiLoraSettingsOpenAt(LoraSetDoor d, uint32_t now);
// `resting`: whether WiFi and Bluetooth scanning are resting right now
// (DetectionEngine::radiosResting()), for the DETECTIONS row to say so.
void       uiLoraSettingsTick(TFT_eSPI& t, uint32_t now, bool resting);
// A tap that was not a drag. BACK means leave for the LORA page; everything
// else is handled here.
LoraSetHit uiLoraSettingsTap(int x, int y, uint32_t now);
// A drag, in pixels: positive moves the list up (shows what is further down).
void       uiLoraSettingsScrollBy(int px);
// The keyboard: W/S scroll, unless an edit line is open, which takes every key.
void       uiLoraSettingsKey(char c, uint32_t now);
bool       uiLoraSettingsEditing();
// MESHTASTIC PRESET's tap: the next preset this band plan has (round to
// LongFast), saved, the radio re-tuned, the NodeInfo due again. Also the
// bench's LORASET PRESET.
void       uiLoraSettingsNextPreset();

// The name both chats send with: LORA SETTINGS' NAME, else the squad
// nickname, else SQUACHY (include/lora_myname.h).
const char* uiLoraMyName();

#if defined(WIO_TRACKER_L2_PRO)
void uiLoraSettingsEditText(TFT_eSPI& t);
void uiLoraSettingsFinishText(bool save, uint32_t now);
#endif
