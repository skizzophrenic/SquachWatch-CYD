#pragma once
// ALLEY CAT mode: Alley Cat's cat as Squachy's pet, in her alley -- her own
// MeowKit code (alley_cat.cpp and friends, here in src/alley/), with the art
// read off the card by AlleyBg instead of carried in flash. Her shop room,
// sounds and splash are not part of it: on SquachWatch she is the pet and
// the alley is the background, and that is all.
//
// On while ALLEY CAT is the pet, her pack is on the card and the screen is
// one her art fits (320x240, 8-bit). While on, Settings::background() is
// ALLEY everywhere (Settings::alleyMode()). Ways out: a second tap on a screen
// edge, another background from Settings, MODE > SQUACHY, or another pet.
#include <stdint.h>

class TFT_eSPI;

namespace AlleyMode {
    // She is the pet and can be drawn (pet chosen + earned + pack in, not
    // in boring mode).
    bool wanted();
    // The cat exists (made the first time the main screen drew her).
    bool enabled();
    // The main screen's band: her alley, and anything of hers that stands
    // behind Squachy. False when it is not hers to draw this frame.
    bool backdrop(TFT_eSPI& t, uint32_t now, int ceiling, int floor, bool advance);
    // Over Squachy: the cat, her box, her words.
    void overlay(TFT_eSPI& t, uint32_t now, int ceiling, int floor);
    // A touch on the main screen, every frame while a finger is down and
    // once as it lifts. True if she (or her box, or a spot in her alley)
    // took it, and nothing else should. blockNew: a card over the scene owns
    // a touch that starts on it.
    bool captures(bool down, int x, int y, uint32_t now, bool blockNew = false);
    // A tap on a screen edge, which steps the background everywhere else. The
    // first one in her alley only says so (true: it is used up); a second
    // within a few seconds is let through, and picking a background leaves.
    bool edgeTap(uint32_t now);
    // The main screen came back (clear) or went under a menu: she holds
    // still while nobody can see her.
    void page(bool clear, uint32_t now);
    // A catch: her ears go up.
    void notifyDetection(uint32_t now);
    // Let the cat go while something else owns the screen (NEWSROOM): on a
    // CYD she holds the memory its films and card need. The main screen
    // makes her again the next time it draws her.
    void release();
}
