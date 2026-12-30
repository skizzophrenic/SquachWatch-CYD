// SquachWatch-CYD -- SIGNAL MODE: the pirate broadcast as a home screen.
//
// The second stop on MODE (normal -> SIGNAL -> TERMINAL -> desk). A late-night
// talk show that is really the detection log told better: Squachy hosts from a
// desk, every detection is a guest on the monitor (picture in picture, tap it
// for the real INFO card), a serious catch breaks in as BREAKING, the newsreel
// along the bottom runs the log, and between stories there are bumpers,
// commercials for the outfits, the signal weather (the WiFi channels) and the
// scores. The look is the boot intro's (src/updater_screen.cpp): ribbed
// panels, static, tears, jump cuts.
//
// Nothing here is a tape. The rundown is rebuilt from the log every loop, the
// lines are templates filled from the guest, and a small no-repeat memory
// keeps the same line from coming back next loop.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiSignalInit(TFT_eSPI& t);
// Gives back the show's working memory (about 9 KB) once it is off screen;
// it is taken again at its next frame. Cheap to call every loop.
void uiSignalRelease();
void uiSignalTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance = true);
// A fresh catch the main loop decided may interrupt: the show cuts to it.
void uiSignalBreaking(const Detection& d, uint32_t now);
// Movie night keeps the screen: true while a movie is on and this catch is not
// a tag that is following you, the one thing that stops the movie.
bool uiSignalMovieHolds(const Detection& d);
bool uiSignalFilmOn();        // a film or a game is on: nothing that can wait may take the screen
bool uiSignalCanBreak();
// The guest on the monitor right now: its MAC, to find the row a tap opens
// (the show keeps copies; the log moves under it). nullptr when nobody is on.
const uint8_t* uiSignalStoryMac();
// Taps. The monitor opens the card; MODE (the chip on the strip) leaves;
// anywhere else opens the remote, whose NEXT skips to the next segment.
bool uiSignalHitMonitor(int x, int y);
bool uiSignalHitMode(int x, int y, int screenW, int screenH);
void uiSignalSkip(uint32_t now);
// The frame's 8-bit buffer, for the tape look (scanlines, colour bleed,
// tracking, the deck's moments and the rare glitch), which works on the
// pixels after everything is drawn. nullptr where the frame is not one
// full-screen 8-bit buffer (the 3.5in CYD's half buffer): the show still
// plays there, with the look's drawn parts only.
void uiSignalSetBuffer(uint8_t* fb, int w, int h);
// The tape look's pass: 0 the first version, 1 to 5 the passes, cumulative.
// 5 is the default. For the emulator's films; nothing on the board sets it.
void uiSignalSetLook(uint8_t pass);
// The emulator's frame is RGB565, not the board's 8 bits: it hands the tape
// an 8-bit copy and two calls, one to fill the copy before the tape works on
// it and one to put it back after. Nothing on the board sets these.
void uiSignalSetBufferHooks(void (*pull)(), void (*push)());
// For a short film: the loop's deck moment goes in the desk segment and one
// of each glitch lands in the first half minute, so a clip can show them.
void uiSignalSetDemo(bool on);
void uiSignalSetAnchor(int staff);   // the emulator: tonight's anchor (0 Squachy ... 10 Meaty, -1 the schedule)
// The show's own taps, before the main loop's: the remote (the TV chip on
// the strip, and the remote's own buttons while it is up) and the CALL
// button on the desk. True when the tap was the show's.
bool uiSignalTap(int x, int y, uint32_t now);
// A tap that was nobody's: the remote comes up.
void uiSignalOpenRemote(uint32_t now);
// The Max Headroom interruption, about once an hour. One of its cast is the
// painted Squachy, the boot intro's short cut: true (once) when it is his
// turn; main.cpp plays the cut, then uiSignalSkip goes on with the show.
// SetIntroOk tells the show the board can play it (else he sits out).
bool uiSignalTakeIntro();
void uiSignalSetIntroOk(bool ok);
// The remote's keys for a pointer that steps (the T-Deck's trackball): NEXT
// first, then the segments and the bottom row, as rectangles. Up or not.
bool    uiSignalRemoteUp();
// IN RANGE on the strip: the log of what's here.
bool    uiSignalHitRange(int x, int y);
// YAH, I KNOW was tapped on BREAKING: the device to snooze (once).
bool    uiSignalTakeSnooze(uint8_t* mac);
// MENU was tapped on the remote: open the main Settings menu (once).
bool    uiSignalTakeMenu();
bool    uiSignalTakeMode();   // the remote's MODE key: the main screen's next mode, as the bottom bar's MODE chip steps it
// Squad messages over the show (ui_signal_mail.h; SQUACH_MESH boards). MailKey
// is a tap on the news bar: the invite, or the mail card. The two takes are
// true once, when TYPE was pressed on the card and when an invite was tapped.
void    uiSignalMailKey(uint32_t now);
bool    uiSignalTakeType();
bool    uiSignalTakeInvite();
// Every loop the show is up: is a finger on the screen? (a game's hold to hide)
void uiSignalTouch(bool down);
// The keys of a board with no touch panel (main.cpp's stickPoll). KeyAt: where
// a letter's button is right now, for a scripted tap there: M MODE, T TV,
// I the guest's card, L the log of what's here, C CALL, Y the snooze. False
// when it is not on the screen. RemoteBack: one step back out of the remote.
bool    uiSignalKeyAt(char c, int& x, int& y);
void    uiSignalRemoteBack();
// What the show tells people to press, by board.
#if defined(CARDPUTER_ADV)
#define SHOW_K_REMOTE "PRESS ENTER"
#define SHOW_K_LEAVE  "ESC LEAVES THE SHOW"
#define SHOW_K_INFO   "PRESS I"
#define SHOW_K_GUEST  "PRESS I."
#define SHOW_K_LIT    "PRESS I FOR THE LIT ONE"
#define SHOW_K_CALL   "AND PRESS C AT|THE DESK TO CALL|IN. I'LL PICK UP."
#define SHOW_K_CALLIN "PRESS C AT THE DESK"
#define SHOW_K_SKIP   "RIGHT ARROW SKIPS"
#define SHOW_K_BAR    "PRESS T"
#define SHOW_K_TAP    "ENTER"
#define SHOW_K_HOLD   "HOLD ENTER"
#define SHOW_K_MAIL   "PRESS R TO ANSWER"
#define SHOW_K_LETTER "PRESS R TO ANSWER"
#elif defined(STICKS3)
// Two buttons: the front one clicked is the remote, held is whatever is on
// offer (the guest's card, CALL, or else the next segment); the side one leaves.
#define SHOW_K_REMOTE "FRONT BUTTON"
#define SHOW_K_LEAVE  "SIDE BUTTON LEAVES THE SHOW"
#define SHOW_K_INFO   "HOLD FRONT"
#define SHOW_K_GUEST  "HOLD FRONT."
#define SHOW_K_LIT    "HOLD FRONT FOR THE LIT ONE"
#define SHOW_K_CALL   "AND HOLD FRONT AT|THE DESK TO CALL|IN. I'LL PICK UP."
#define SHOW_K_CALLIN "HOLD FRONT AT THE DESK"
#define SHOW_K_SKIP   "HOLD FRONT SKIPS"
#define SHOW_K_BAR    "FRONT BUTTON"
#define SHOW_K_TAP    "HOLD"
#define SHOW_K_HOLD   "HOLD FRONT"
#define SHOW_K_MAIL   "ANSWER FROM THE REMOTE"
#define SHOW_K_LETTER "ONE HOP. NO STAMP."
#else
#define SHOW_K_REMOTE "TAP ANYWHERE"
#define SHOW_K_LEAVE  "HOLD THE SCREEN TO LEAVE THE SHOW"
#define SHOW_K_INFO   "TAP"
#define SHOW_K_GUEST  "TAP THE MONITOR."
#define SHOW_K_LIT    "TAP THE LIT ONE"
#define SHOW_K_CALL   "AND TAP CALL|UP TOP TO CALL|IN. I'LL PICK UP."
#define SHOW_K_CALLIN "TAP CALL ON THE DESK"
#define SHOW_K_SKIP   "TAP TO SKIP"
#define SHOW_K_BAR    "TAP THIS BAR"
#define SHOW_K_TAP    "TAP"
#define SHOW_K_HOLD   "HOLD THE SCREEN"
#define SHOW_K_MAIL   "TAP HERE TO ANSWER"
#define SHOW_K_LETTER "TAP IT TO ANSWER"
#endif
// A game's hold to hide is near or on: holding the screen must not leave the show.
bool uiSignalWantsHold();
uint8_t uiSignalRemoteKeys(int16_t* x, int16_t* y, int16_t* w, int16_t* h, uint8_t cap);
// The sleep timer ran out and the show has signed off: true once.
bool uiSignalSleepDue();
// The emulator's films: force the slot, the holiday and the rare event
// (-1: the clock decides). See ui_signal.cpp's Slot, Hol and Rare.
void uiSignalForce(int slot, int hol, int rare);
#if defined(SQW_AD_LAB)
void uiSignalSolo(int kind, int arg);   // the emulator: one segment (Seg number) over and over
const char* uiSignalLabJson();          // the Ad Lab: every ad and the lists, as JSON
void uiSignalLabSet(int ad, const char* field, const char* value);
void uiSignalLabGap(int seconds);
#endif
