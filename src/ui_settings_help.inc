// What each Settings row does, in one line; and, held, in a few. Included by
// ui_settings.cpp. The one line is 45 letters at most (a host-size promise the
// layout counts on); a row with nothing more to say has no second text.
struct RowHelp { SettingsRow row; const char* one; const char* more; };
static const RowHelp HELP[] = {
    { SettingsRow::WATCH_TARGET, "Devices you want told about every time",
      "Any device on this list alerts every time it turns up, even with AUTO SNOOZE on. Devices you meet often are here too." },
    { SettingsRow::HUNT_TARGET, "Tap to stop hunting this device", nullptr },
    { SettingsRow::SERIOUS_LOOK, "Pick what reads best where you are", nullptr },
    { SettingsRow::SERIOUS_HOME, "A summary, or every catch as it happens", nullptr },
    { SettingsRow::CONFIDENCE, "How sure it must be to alert. All get logged",
      "ALL alerts on every catch. MED+ skips the ones that are only a maybe. HIGH ONLY waits until it is sure. Whatever you pick, everything still goes in the LOG." },
    { SettingsRow::AUTO_QUIET, "Hushes a device that keeps alerting",
      "After 5 or 10 alerts, a device goes to the LOG without a card unless it comes closer than ever. It gets its turn back after half an hour. Police gear counts too, so leave this off to see every one." },
    { SettingsRow::DETECTION_FILTER, "Turn off kinds you never want to see",
      "A kind you turn off is ignored completely: no alert, and nothing in the LOG. To keep the LOG and only cut alerts, use ALERT FILTER instead." },
    { SettingsRow::MY_ALERTS, "WiFi names of your own to alert on", nullptr },
    { SettingsRow::IGNORED_DEVICES, "Devices you hushed. Let them back in here", nullptr },
#if SQW_SOUND_ROWS
    { SettingsRow::SOUND, "What it plays, how loud and how often", nullptr },
    { SettingsRow::SOUND_MODE, "ALERTS is catches only. ALL adds the rest", nullptr },
    { SettingsRow::SOUND_VOLUME, "For alerts and the board's own sounds", nullptr },
    { SettingsRow::SOUND_SET, "One style for every sound. Plays a sample", nullptr },
    { SettingsRow::SOUND_EACH, "Mix styles, or silence just one", nullptr },
    { SettingsRow::SOUND_OFTEN, "How often one kind of device may sound", nullptr },
#endif
#if SQW_WIFI_5G
    { SettingsRow::WIFI_BANDS, "Both finds more. 2.4 alone checks it oftener", nullptr },
#endif
    { SettingsRow::APPEARANCE, "Colors, brightness, text size", nullptr },
#if SQUACH_MESH
    { SettingsRow::SQUACHMESH, "Nearby SquachWatches and messages", nullptr },
#endif
    { SettingsRow::DESK_MODE, "The clock screen: its look and its alerts", nullptr },
    { SettingsRow::POWER_SAVER, "Dims and slows down when nobody is looking",
      "Dims the screen and slows the picture once you stop touching it. Detection keeps running. Tap to choose how long it waits and how far it goes." },
#if defined(CYD_GPS) || defined(TWATCH_S3)
    { SettingsRow::WARDRIVE_PAGE, "Log every network with where it was", nullptr },
    { SettingsRow::WATCH_WARDRIVE, "Needs a GPS fix before it writes anything", nullptr },
    { SettingsRow::WD_GPS, "Go outside for the first fix", nullptr },
    { SettingsRow::WD_COUNT, "What this drive has logged so far", nullptr },
#if SQW_WIGLE_UPLOAD
    { SettingsRow::WD_UPLOAD, "Send the log to wigle.net over your WiFi", nullptr },
    { SettingsRow::WD_AUTO, "Sends by itself while charging at home", nullptr },
    { SettingsRow::WD_KEY, "Your WiGLE account. Set at squachwatch.com", nullptr },
#endif
#endif
#if defined(ESP32) && !defined(TWATCH_S3)
    { SettingsRow::CHARGE_MODE, "Everything off, so it charges faster", nullptr },
#endif
    { SettingsRow::SECURITY, "A PIN lock, and what it does if attacked", nullptr },
    { SettingsRow::SYSTEM, "Updates, WiFi, checks and starting over", nullptr },
    // APPEARANCE
    { SettingsRow::BRIGHTNESS, "Lower lasts longer on a battery", nullptr },
    { SettingsRow::INVERT, "Only if the picture looks like a negative", nullptr },
    { SettingsRow::RGB_SWAP, "Only if red things look blue", nullptr },
    { SettingsRow::ROTATION_LOCK, "Stops the turn button from working", nullptr },
    { SettingsRow::STATUS_LIGHT, "The light on the board: when and what color", nullptr },
    { SettingsRow::FONTS, "How big each kind of text is, and how long it stays", nullptr },
    { SettingsRow::TEXT_SPEED, "How long words stay up", "SLOW is half as long again, SLOWER is twice as long. Pop-ups and alerts." },
    // DESK SETTINGS
    { SettingsRow::DESK_ALERT, "How much of the desk a catch takes over",
      "CARD is a small one in the corner. BIG CARD covers most of the screen for a few seconds. FULL SCREEN goes straight to the alert. A tap on either card opens the whole alert. Police gear always takes the full screen." },
#if SQW_GRID
    { SettingsRow::TIME_ZONE, "Where you are, for the clock", nullptr },
#else
    { SettingsRow::TIME_ZONE, "Tap left or right to step through them", nullptr },
#endif
    // SYSTEM
    { SettingsRow::PRIVACY, "Hides names and addresses, for filming", nullptr },
#if defined(SENSE_CYD_APP)
    { SettingsRow::SENSING, "Feels movement with WiFi. Detection stops", nullptr },
#endif
#if SQW_SPECTRUM
    { SettingsRow::SPECTRUM, "See the radio waves. Detection stops", nullptr },
#endif
#if defined(ESP32) && !defined(TWATCH_S3)
    { SettingsRow::LAST_RUN, "How long it ran before this start", nullptr },
#endif
#if SQW_GRID
    { SettingsRow::RADIO_TOOLS, "Feel people move, or see the radio waves",
      "HUMAN SENSING and SPECTRUM. Each needs the whole radio, so nothing is detected while one is open. Each says so and asks first." },
    { SettingsRow::BIG_BUTTONS, "Fewer to a page, twice the size",
      "For a screen that is hard to hit, or for gloves." },
    { SettingsRow::TURNED_OFF, "Kinds you switched off. Tap: all back on", nullptr },
#endif
    { SettingsRow::CALIBRATE, "If taps land in the wrong place", nullptr },
    { SettingsRow::CHECK_COLORS, "If the colors look wrong", nullptr },
    { SettingsRow::DIAGNOSTICS, "Memory, radios and version, for bug reports", nullptr },
    { SettingsRow::UPDATE_FIRMWARE, "Over WiFi or Bluetooth. Keeps your settings", nullptr },
    { SettingsRow::UPDATE_CHECK, "Joins your WiFi for a moment at start", nullptr },
    { SettingsRow::WIFI_NETWORKS, "Your own WiFi, for updates", nullptr },
#if SQW_SD_SAVE
    { SettingsRow::SD_SAVE, "Settings, copied to the SD card",
      "Kept up to date by itself. If the board is ever erased, or other firmware has been on it, it finds the copy and asks. WiFi, squad and PIN are never on the card." },
    { SettingsRow::SD_LOAD, "Put a save on the card back. Asks first", nullptr },
#endif
    { SettingsRow::RESET_STATS, "Every count back to zero. Asks first", nullptr },
    { SettingsRow::RESTORE_DEFAULTS, "Settings as they came. Asks first", nullptr },
#if defined(TWATCH_S3)
    { SettingsRow::WATCH_RADIO, "Shorter listening lasts longer, misses more", nullptr },
    { SettingsRow::WATCH_LISTEN, "How much of the time Bluetooth listens", nullptr },
    { SettingsRow::WATCH_IDLE_CPU, "Slower lasts longer with the screen off", nullptr },
    { SettingsRow::WATCH_BUZZ, "How hard it buzzes on an alert", nullptr },
    { SettingsRow::WATCH_QUIET_TAGS, "Trackers and Rings: LOG only, or alert too", nullptr },
#endif
#if defined(CARDPUTER_ADV)
    { SettingsRow::EXT_SCREEN, "Home on the big screen, menus on this one", nullptr },
#endif
};
static const RowHelp* helpFor(SettingsRow r) {
    for (const RowHelp& h : HELP) if (h.row == r) return &h;
    return nullptr;
}
