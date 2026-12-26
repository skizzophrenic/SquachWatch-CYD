#pragma once
#include <stdint.h>

// What Squachy says while the board starts: the intro (updater_screen.cpp) and
// the old splash (ui_boot.cpp) both pick from here.
static const char* const BOOT_LINES[] = {
    "Surveillance state? Not on my watch.",
    "Smile! I'm watching the watchers.",
    "No cameras were harmed. Yet.",
    "Privacy is dead. I'm the eulogy.",
    "Big Brother's ugly cousin, actually.",
    "I collect MAC addresses, not friends.",
    "They see everything. I see them too.",
    "Somewhere, a camera just got nervous.",
    "Not paranoid. Just well-informed.",
    "Trust no lens.",
    "Detecting nonsense since day one.",
    // Every other start he explains why it took so long. Under 36 letters: the
    // intro cuts away before he finishes a longer one.
    "Sorry. Couldn't find my sunglasses.",
    "Sorry. I parked in the woods.",
    "I was ready. The screen wasn't.",
    "I took the stairs. We have none.",
    "Traffic. I live in this box.",
    "I hit snooze. For science.",
};
static const uint8_t BOOT_LINE_COUNT = sizeof(BOOT_LINES) / sizeof(BOOT_LINES[0]), BOOT_EXCUSES = 6;
static inline uint8_t pickBootLine(uint32_t r) {
    const uint8_t plain = BOOT_LINE_COUNT - BOOT_EXCUSES;
    return (r & 1) ? plain + (r >> 1) % BOOT_EXCUSES : (r >> 1) % plain;
}
