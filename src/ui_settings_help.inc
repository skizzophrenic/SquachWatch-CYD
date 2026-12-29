// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// What each Settings row does, in one line; and, held, in a few. Included by
// ui_settings.cpp. The one line is 45 letters at most (a host-size promise the
// layout counts on); a row with nothing more to say has no second text.
struct RowHelp { SettingsRow row; const char* one; const char* more; };
static const RowHelp HELP[] = {
    { SettingsRow::WATCH_TARGET, "Devices you want told about every time",
      "Any device on this list alerts every time it turns up, even with AUTO SNOOZE on. Devices you meet often are here too." },
    { SettingsRow::HUNT_TARGET, "Tap to stop hunting this device", nullptr },
    { SettingsRow::CONFIDENCE, "How sure it must be to alert. All get logged",
      "ALL alerts on every catch. MED+ skips the ones that are only a maybe. HIGH ONLY waits until it is sure. Whatever you pick, everything still goes in the LOG." },
    { SettingsRow::AUTO_QUIET, "Hushes a device that keeps alerting",
      "After 5 or 10 alerts, a device goes to the LOG without a card unless it comes closer than ever. It gets its turn back after half an hour. Police gear counts too, so leave this off to see every one." },
    { SettingsRow::DETECTION_FILTER, "Turn off kinds you never want to see",
      "A kind you turn off is ignored completely: no alert, and nothing in the LOG. To keep the LOG and only cut alerts, use ALERT FILTER instead." },
    { SettingsRow::MY_ALERTS, "WiFi names of your own to alert on", nullptr },
    { SettingsRow::IGNORED_DEVICES, "Devices you hushed. Let them back in here", nullptr },
    // APPEARANCE
    { SettingsRow::BRIGHTNESS, "Lower lasts longer on a battery", nullptr },
    { SettingsRow::INVERT, "Only if the picture looks like a negative", nullptr },
    { SettingsRow::RGB_SWAP, "Only if red things look blue", nullptr },
    { SettingsRow::STATUS_LIGHT, "The light on the board: when and what color", nullptr },
    { SettingsRow::FONTS, "How big each kind of text is, and how long it stays", nullptr },
    { SettingsRow::TEXT_SPEED, "How long words stay up", "SLOW is half as long again, SLOWER is twice as long. Pop-ups and alerts." },
    // CLOCK
    { SettingsRow::SET_CLOCK, "Type the date and time. Pick the zone first",
      "Year, month, day, hour and minute, with a space between. It keeps time until the power goes; then it wants setting again. Without it, the LOG counts from the start." },
    { SettingsRow::TIME_ZONE, "Where you are, for the clock", nullptr },
    // SYSTEM
    { SettingsRow::TURNED_OFF, "Kinds you switched off. Tap: all back on", nullptr },
    { SettingsRow::CALIBRATE, "If taps land in the wrong place", nullptr },
    { SettingsRow::CHECK_COLORS, "If the colors look wrong", nullptr },
    { SettingsRow::DIAGNOSTICS, "Memory, radios and version, for bug reports", nullptr },
#if SQW_SD_SAVE
    { SettingsRow::SD_SAVE, "Settings, copied to the SD card",
      "Kept up to date by itself. If the board is ever erased, or other firmware has been on it, it finds the copy and asks." },
    { SettingsRow::SD_LOAD, "Put a save on the card back. Asks first", nullptr },
#endif
    { SettingsRow::RESTORE_DEFAULTS, "Settings as they came. Asks first", nullptr },
};
static const RowHelp* helpFor(SettingsRow r) {
    for (const RowHelp& h : HELP) if (h.row == r) return &h;
    return nullptr;
}
