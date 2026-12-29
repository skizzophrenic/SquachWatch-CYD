// SquachWatch-CYD — persisted user settings (display invert/brightness, alert confidence filter). Everything here
// is a plain value store: it owns NVS persistence and, where it makes
// sense (the palette), applies the change itself. Hardware side effects
// that need the TFT/backlight objects (tft.invertDisplay, ledcWrite)
// stay in main.cpp, which reads these getters after a change.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "signatures.h"   // Confidence

namespace Settings {
    // Reads all fields from NVS (namespace "settings"), falling back to
    // defaults for anything never saved. Call once at boot, before
    // Theme::applyPalette()/tft.invertDisplay()/backlight setup so the
    // very first frame already reflects a saved choice.
    void load();

    bool       bigButtons();          // BIGGER BUTTONS on the pages of buttons (ui_settings_grid.inc)
    void       toggleBigButtons();
    void       rehearse(bool on);     // while on, a setting can be stepped without being saved
    // The Settings screen's folded groups (one bit per group), and the board
    // defaults its changed-dots compare against.
    uint16_t   foldMask();
    void       setFoldMask(uint16_t m);
    bool       defaultRotationLock();

    // Whether DESK MODE is up.
    void       deskActive(bool on);   // also remembered, so a board switched off on the desk comes back to it
    bool       deskWanted();

    // DESK ALERT, what a catch does on the desk (PR #112 by GreyFox01):
    // CARD, the small card at the bottom left (the default, as it always was);
    // BIG CARD, a box filling most of the screen for its few seconds; FULL
    // SCREEN, straight to the ALERT screen as CLEAR does. A tap on either card
    // opens the full alert.
    bool        deskAlertFull();
    bool        deskAlertBig();
    void        cycleDeskAlert();
    const char* deskAlertName();
    bool        clock24Hour();
    void        toggleClock24Hour();

    bool       inverted();
    void       toggleInvert();       // persists only — caller applies tft.invertDisplay()

    // "Wrong RGB/BGR order" fix for CYD boards whose panel batch
    // disagrees with the header's TFT_RGB_ORDER guess (colors read
    // swapped -- red shows as blue, etc.) -- unrelated to inverted()
    // above, which flips light/dark, not color channels. Persists
    // only — caller reissues the panel's MADCTL byte (see main.cpp's
    // applyColorOrder()), same XOR-against-a-compile-time-baseline
    // convention toggleInvert() already uses.
    bool       rgbSwapped();
    void       toggleRgbSwap();

    // Whether the first-boot color-check screen (see ui_colorcheck.h)
    // has ever been completed -- gates whether it auto-shows right
    // after the boot splash. Settings' own "CHECK COLORS" row can
    // re-enter that screen on demand afterward regardless of this.
    bool       colorChecked();
    void       markColorChecked();

#if defined(TAB5)
    // The Tab5's SCREEN CHECK (main.cpp, runTab5ScreenCheck): whether the
    // picture is turned half a turn (some units show ours upside down), and
    // whether the check has been finished. Both survive a reboot.
    bool       tab5Flip();
    void       setTab5Flip(bool on);
    bool       tab5Checked();
    void       markTab5Checked();
    void       resetTab5Check();    // forget the answer and the flip: the check runs again
#endif

    // Whether the RSSI/confidence primer (see DetectionInfo::
    // rssiConfidencePrimer()) has ever been shown -- gates it to
    // appear exactly once, the first time anyone taps MORE INFO on a
    // LOG entry, before that entry's own explanation.
    bool       infoPrimerShown();
    void       markInfoPrimerShown();
    // Whether POCKET MODE's how-to-wake note has been shown: once ever, the
    // first time the button turns the screen off.
    bool       pocketNoteShown();
    void       markPocketNoteShown();

    // Disables the title-bar rotate button (and the ROTATED gesture it
    // triggers) without touching its icon -- an accidental tap during
    // BLE/WiFi scanning restarts the frame buffer for the new shape,
    // which some users would rather just not risk once they've settled
    // on an orientation.
    bool       rotationLocked();
    void       toggleRotationLock();

    // FONTS on the APPEARANCE page: a slider per kind of text, around the
    // size each board was built with. 0..4 for -2..+2; 2 is as built. Theme
    // decides what a step means on this board and how far it can go
    // (Theme::fontDelta(), Theme::fontRange()).
    // TERMINAL is TERMINAL MODE's LOG: its 6x8 font in 10 px rows, or font 2
    // in 18 px rows (what the large panels are built with).
    enum class FontKind : uint8_t { MENUS = 0, TEXT, BUTTONS, TERMINAL, COUNT };
    uint8_t    fontStep(FontKind k);
    void       setFontStep(FontKind k, uint8_t step);
    // And a face: 0 as built, 1 PIXEL, 2 SMOOTH (Theme::fontSmooth()).
    uint8_t    fontFace(FontKind k);
    void       setFontFace(FontKind k, uint8_t face);

    // Last rotation (0..3, TFT_eSPI's setRotation() values) the rotate
    // button left the screen on -- so it comes back up the same way
    // after a power cycle instead of always resetting to the board's
    // compile-time default. AWOK has no rotate button and never touches
    // this (see main.cpp's setup()/rotate handler, both guarded
    // #if !defined(AWOK)).
    uint8_t    rotation();
    void       saveRotation(uint8_t r);

#if defined(SQW_SMALL)
    bool       buttonHint();            // true for the first eight pages opened: say what the buttons do
#endif
    bool       seriousToured();         // its one page of directions has been read
    void       markSeriousToured();
    uint8_t    seriousLook();           // 0 FIELD, 1 NIGHT RED, 2 DAYLIGHT
    const char* seriousLookLabel();
    void       stepSeriousLook();
    // SERIOUS MODE's home screen: the summary, or TERMINAL MODE's live log in
    // the same plain colours. MODE steps between them; remembered.
    bool       seriousLog();
    void       setSeriousLog(bool on);

    // 32..255 — floor keeps the backlight from going fully dark and
    // unreadable via the settings screen itself.
    uint8_t    brightness();
    void       adjustBrightness(int8_t delta);   // clamps, persists

    // ---- POWER SAVER -----------------------------------------------------
    // Every one of these is an independent, manually chosen setting; the
    // master switch below only gates whether any of them are acted on, so
    // turning it off restores stock behaviour without losing the choices.
    //
    // Nothing here changes the display's SPI clock. That was the obvious
    // idea and it is the wrong one: the panel push is a blocking, polled
    // transfer, so halving the clock does not idle the chip, it keeps the
    // core awake twice as long for the same frame. The savings that are
    // real are the backlight, the idle frame rate, and the core clock.
    bool       powerSaver();
    void       togglePowerSaver();
#if SQW_WIFI_5G
    // 5 GHz scanning, on a board whose chip has it: BAND BOTH (on, the
    // default) or BAND 2 on the console. See hop5() in detection.cpp.
    bool       wifi5();
    void       setWifi5(bool on);
#endif

    // Seconds of no touch before the backlight drops to dimLevel(). 0 = never.
    uint16_t   screenTimeoutSec();
    void       cycleScreenTimeout();

    // Duty the backlight falls to when it times out, 0..255. Allowed to go
    // to 0 (fully off) unlike brightness(), which has a floor of 32: this
    // one always comes back on the next touch, so it cannot strand anyone
    // in front of a black screen the way a dark brightness() could.
    uint8_t    dimLevel();
    void       adjustDimLevel(int8_t delta);

    // Frames per second the main loop is held to once idle. 0 = uncapped.
    uint8_t    idleFps();
    void       cycleIdleFps();

    // Seconds of no touch before the idle frame cap applies. Kept separate
    // from screenTimeoutSec() on purpose -- slowing the animation down is a
    // much smaller imposition than dimming the screen, so most people will
    // want it to happen sooner.
    uint16_t   idleAfterSec();
    void       cycleIdleAfter();

    // Core clock in MHz: 240, 160 or 80. Never below 80 -- the radio needs
    // an 80 MHz APB clock, and the display's SPI divisor and the UART's
    // baud divisor are both derived from it, so dropping under that would
    // take out scanning, the panel and the console together.
    uint16_t   cpuMhz();
    void       cycleCpuMhz();

    // The watch's two battery knobs, both only while POWER SAVER is on.
    // BLE LISTEN: how much of each 100 ms the Bluetooth receiver is open,
    // 25, 50 or 75 percent. The receiver is the watch's whole battery story
    // (about 100 mA whenever it is open), and a tracker announcing itself
    // every second or two is still caught within seconds at 25. Off the
    // watch this reads 75, the window every board has always run.
    uint8_t    bleListen();
    uint8_t    bleListenRaw();
    void       cycleBleListen();
    // SLEEP CPU: the core clock while the screen is asleep, 80, 160 or 240.
    // The screen-on clock is CPU CLOCK above; this one never goes above it.
    uint16_t   idleCpuMhz();
    uint16_t   idleCpuMhzRaw();
    void       cycleIdleCpu();

    // Whether an alert pulls the backlight back up. On by default: a
    // detector that dims itself and then hides the alert it just found is
    // worse than useless.
    bool       wakeOnAlert();
    void       toggleWakeOnAlert();
    // TAGS + RINGS on the watch: AirTags, Tiles, Samsung and Google tags and
    // Ring cameras are logged but never interrupt -- no card, no buzz, no
    // screen waking. On by default: a commute is fifty AirTags an hour.
    // How long each of the last few boots ran, in minutes, newest first --
    // the runtime log for boards that cannot read their battery. main.cpp
    // notes the running boot every ten minutes; the entry for a boot that
    // ended is how long it lasted (to within ten minutes).
    void       noteRunMinutes(uint16_t boot, uint16_t minutes);
    uint8_t    runHistory(uint16_t* boots, uint16_t* minutes, uint8_t cap);
    // PRIVACY MODE (SYSTEM): the screen hides the device half of every
    // address and all but three characters of every device and network
    // name. See include/privacy.h. Off by default.
    bool       privacyMode();
    // HUMAN SENSING (SENSE_CYD_APP builds): set while its screen is up, so a board
    // switched off there boots back into it.
    bool       sensing();
    void       setSensing(bool on);
    // Which HUMAN SENSING page was showing (0 SENSING .. 3 VITALS), so a
    // restart comes back to it. Saved when the page is turned.
    uint8_t    sensePage();
    void       setSensePage(uint8_t p);
    // EXT SCREEN (the Cardputer ADV): a second panel on the EXT header shows
    // the main scene, and the built-in screen is left for the menus.
    bool       extScreen();
    void       toggleExtScreen();
    void       togglePrivacyMode();
    bool       quietTrackers();
    void       toggleQuietTrackers();
    // Set the first time this watch's GPS answers: it is an S3 Plus, whose
    // bigger cell takes a faster charge. Never cleared by a GPS that is
    // merely switched off.
    bool       watchPlus();
    void       setWatchPlus();
    // The T-Watch's buzz on an alert (the DRV2605 haptic motor). Kept on
    // every board so the settings file reads the same; only the watch has
    // a motor to use it.
    // One row: OFF, HIGH, MED, LOW. buzz() is "not OFF"; buzzStrength() is
    // 0 LOW, 1 MED, 2 HIGH, which picks the motor driver's effect library
    // (1 is meant for a 1.3 V motor, 2 for a 3 V one -- the watch's is 3 V),
    // the patterns, and at HIGH lifts the drive clamp a little too.
    bool       buzz();
    uint8_t    buzzStrength();
    const char* buzzModeName();
    void       cycleBuzz();

    // The watch's radio duty cycle; see RADIO_DUTY_NAMES in settings.cpp.
    // 0 when the saver is off. Watch only.
    uint8_t     radioDuty();
    uint8_t     radioDutyRaw();
    const char* radioDutyName(uint8_t ix);
    void        cycleRadioDuty();

    // ---- BUZZER ----------------------------------------------------------
    // The CrowPanel 7's buzzer, behind the helper MCU that runs its backlight.
    // OFF by default, and ON means one chirp for a device this board has not
    // logged before, at the moment the alert goes up -- never for one coming
    // back, never with the screen dimmed, never at night. The rules live with
    // the hook in main.cpp (alertMayInterrupt); this is only the switch.
    // Boards without a buzzer never show the row; the value is kept on all
    // of them so a saved preference travels, the way the light's knobs do.
    bool        buzzerOn();
    void        toggleBuzzer();

    // ---- SOUND -----------------------------------------------------------
    // The speaker (sound.h). DEVICE SOUNDS are 0 OFF (the default: opt in,
    // like the buzzer), 1 ALERTS (a new device, a watch-list hit, the squad's
    // heads-up, a low battery) or 2 ALL (those plus messages, visitors, throws,
    // the pets and the cable). Only the boards with a speaker show the rows.
    uint8_t     soundMode();
    bool        huntTick();         // HUNT ticks (or buzzes) faster as you close in
    void        toggleHuntTick();
    const char* soundModeName();
    void        cycleSoundMode();
    uint8_t     soundVolume();                    // 0..100
    void        adjustSoundVolume(int8_t delta);  // clamps, persists
    // Which set each event (SoundKit::Event) plays from, or PICK_OFF.
    constexpr uint8_t SOUND_MIX = 254;            // soundSet(): not all from one
    uint8_t     soundPick(uint8_t ev);
    void        cycleSoundPick(uint8_t ev);       // through the sets, then silent
    uint8_t     soundSet();                       // the set they all share, PICK_OFF, or SOUND_MIX
    const char* soundSetName();
    void        setSoundSet(uint8_t set);
    void        cycleSoundSet();
    uint8_t     soundOften();                     // SoundKit::Often
    const char* soundOftenName();
    void        cycleSoundOften();

    // ---- LORA ------------------------------------------------------------
    // The wireless slot: OFF, FOCUS on one profile, or SURVEY over the band
    // (Lora::Mode's values), and which profile FOCUS parks on (an index into
    // lora_profiles.cpp's table). Only the CrowPanel 7 shows the rows; the
    // values are kept everywhere, like the buzzer's.
    uint8_t     loraMode();
    void        cycleLoraMode();
    // Which band plan the sniffer listens to: 0 AUTO (the Americas' time
    // zones get US 915, everywhere else EU 868), 1 EU, 2 US. Read at boot.
    // The watch's LORA row: 0 OFF, 1 MESHTASTIC, 2 MESHCORE, 3 BOTH (the
    // default: the radio takes turns between the two). Applied by
    // Lora::applyListen().
    uint8_t     loraListen();
    void        setLoraListen(uint8_t v);   // 0 off, 1 Meshtastic, 2 MeshCore, 3 both, 4 LoRaWAN
    void        cycleLoraListen();
    const char* loraListenName();
    // LORA TX (the T-Deck): what the chats' compose line sends at. 0 = off,
    // else dBm. Off by default: a sniffer that talks is opt-in.
    uint8_t     loraTxDbm();
    void        cycleLoraTx();         // OFF -> 10 dBm -> 20 dBm -> 22 dBm -> OFF
    const char* loraTxName();
    uint8_t     loraRegion();
    void        setLoraRegion(uint8_t r);
    uint8_t     loraFocus();
    void        setLoraFocus(uint8_t ix);

    // ONLINE LOOKUPS: whether this board may ask a public service about a node
    // it heard. Four switches, not one, because a master alone cannot say
    // "aircraft yes, callsigns no" -- which is the setting a careful operator
    // actually wants. All four default OFF, and that is the one place this
    // differs in shape from updateCheck() below: that switch talks to
    // first-party infrastructure about THIS board and defaults ON, these talk
    // to third parties about OTHER PEOPLE. What each one sends, and the
    // measured harm behind the default, is in include/lora_enrich.h.
    //
    // The fourth is a different KIND of request and still defaults off. The
    // MeshCore adverts feed sends a row count and nothing else -- no key, no
    // prefix, no name, nothing about what this board heard (include/lora_feed.h)
    // -- so it is the one source here that cannot betray anything even in
    // principle. It is off by default anyway: this board does not join a
    // network unasked, whatever the request would have said.
    bool        loraLookups();           // the master
    void        toggleLoraLookups();
    bool        loraLookupCall();        // hamrig.com, for APRS and MeshCom callsigns
    void        toggleLoraLookupCall();
    bool        loraLookupOgn();         // the OGN device database, for FANET
    void        toggleLoraLookupOgn();
    bool        loraLookupFeed();        // meshcore.df0x.de recent adverts, to name MeshCore rows
    void        toggleLoraLookupFeed();

    // The LORA SETTINGS page's own (the T-Deck, from the LORA page's SET).
    // The name both networks see, typed on the keyboard, and Meshtastic's
    // four-character short name. "" for either means the default -- the squad
    // nickname, and SQWT or its first four (include/lora_myname.h) -- and is
    // what an untouched board has. Keys "loraName" and "loraShort".
    const char* loraName();
    void        setLoraName(const char* n);      // cleaned (lora_myname.h); "" or null clears
    const char* loraShortName();
    void        setLoraShortName(const char* n);
    // ANNOUNCE NAME: the Meshtastic NodeInfo before a text. ON by default.
    // Key "loraAnnc".
    bool        loraAnnounce();
    void        toggleLoraAnnounce();
    // SQUACHWATCH DETECTIONS: 0 ON (the default), 1 OFF ON LORA PAGE (WiFi and
    // Bluetooth rest while the LORA page, its settings or the chats are up),
    // 2 OFF (rest everywhere, until switched back). main.cpp's
    // loraRadioTick() does the resting. Key "loraDet".
    uint8_t     loraDetect();
    void        cycleLoraDetect();               // ON -> OFF ON LORA PAGE -> OFF -> ON
    const char* loraDetectName();
    // ON-SCREEN DETECTIONS: whether a catch may pop the ALERT card (and its
    // sound) over the LORA page, its settings or the chats. ON by default;
    // OFF still catches, logs and counts. Key "loraAlrt".
    bool        loraAlerts();
    void        toggleLoraAlerts();
    // HOPS: the hop limit (and hop start) on every Meshtastic frame this board
    // sends, texts and the NodeInfo. 1-7, 3 by default. Key "loraHops".
    uint8_t     loraHops();
    void        cycleLoraHops();                 // 3 -> 4 ... 7 -> 1 ... 3
    // MESSAGE SOUND: the ding (T-Deck) or buzz (watch) for a new LoRa chat
    // message. ON by default. Key "loraMsgSnd".
    bool        loraMsgSound();
    void        toggleLoraMsgSound();
    // LOOK: how busy the LORA page is. 0 FANCY (every effect, the default),
    // 1 CALM (same layout, no sparkle), 2 PLAIN (a NODES HEARD list in place
    // of the radar), 3 CHATS (one numbers line and a tall chat window).
    // Key "loraLook".
    uint8_t     loraLook();
    void        cycleLoraLook();                 // FANCY -> CALM -> PLAIN -> CHATS -> FANCY
    const char* loraLookName();
    // SAVE CHATS: the LoRa chats kept in flash through a restart (the T-Deck,
    // include/lora_chat_store.h). ON by default. Key "loraSaveCh". Flipping
    // it is not enough on its own: the caller tells Lora::saveChatsChanged().
    bool        loraSaveChats();
    void        toggleLoraSaveChats();
    // MESHTASTIC PRESET: the preset Meshtastic is listened to and sent on, by
    // name ("MediumFast"), so it means the same in EU 868 and US 915. "" is
    // the default, LongFast. Found in the band plan by Lora::meshPresetFind.
    // Key "loraMtPre".
    const char* loraMtPreset();
    void        setLoraMtPreset(const char* name);
    // CUSTOM: a frequency of the user's own for both meshes, as typed on
    // LORA SETTINGS ("915.0", or "915.0 250 11 5": MHz, BW kHz, SF, CR;
    // Lora::parseCustom reads it). "" is off, the band plan's own spots.
    // Kept as typed, so a line saved under another REGION is simply not
    // used there. Key "loraCustom".
    const char* loraCustom();
    void        setLoraCustom(const char* line);
    // The CHANNEL CHIP on the T-Deck's compose lines: which channel each
    // network's texts go out on, by NAME ("#hiking", "RidgeCrew"), never by
    // index -- an index shifts when a channel above it is removed on the
    // CHANNELS page, and a send that slid onto the neighbouring channel is the
    // one mistake a picker must not make. "" is the default (Meshtastic: the
    // preset's own channel; MeshCore: Public) and is the absence of the key.
    // Lora::Chan::txPick (include/lora_channels.h) turns it into a channel and
    // falls back to the default when the name is gone. Keys "loraTxChMt" and
    // "loraTxChMc".
    const char* loraTxChan(bool meshcore);
    void        setLoraTxChan(bool meshcore, const char* name);

    // The channel keys the two mesh decoders hold, as one opaque blob. The
    // record format is Lora::Chan's business (include/lora_channels.h); this
    // is only the NVS entry, so that the store stays the one place that talks
    // to Preferences.
    //
    // ONE entry for the whole list, for the reason the egg-hunt progress is
    // packed into one: thirty channels would be thirty entries in a store
    // with a few hundred free, and a channel list is not what that budget is
    // for. Key "loraChans" -- 9 characters, inside NVS's limit of 15, and no
    // other key in settings.cpp begins with those letters.
    size_t      loraChannels(uint8_t* out, size_t cap);        // bytes read; 0 = nothing stored
    // n == 0 removes the entry. False when the store would not take it -- a
    // full NVS partition, say. That has to be reported rather than swallowed:
    // a write that silently fails is a board that silently forgets its keys
    // again, which is the whole bug this entry exists to fix.
    bool        setLoraChannels(const uint8_t* rec, size_t n);

    // ---- STATUS LIGHT ----------------------------------------------------
    // The RGB LED on the back of the 2.8" CYD. See status_light.h for the
    // rules it follows; these are only the knobs. Every one of them is
    // independent: LIGHT is the master switch and the others keep their
    // values while it is off, the same shape as the power saver.
    bool        lightOn();
    void        toggleLight();
    bool        lightAlerts();           // detection flashes
    void        toggleLightAlerts();
    bool        lightMessages();         // the unread blink, and squad visits
    void        toggleLightMessages();

    // TEXT SPEED, on the FONTS page: how long words stay up, for anybody who
    // wants longer to read them. 0 NORMAL, 1 SLOW (half as long again), 2
    // SLOWER (twice as long): pop-up notes and alert cards.
    uint8_t     textSpeed();
    const char* textSpeedName();
    void        cycleTextSpeed();
    uint32_t    readingMs(uint32_t ms);   // a time meant for reading, at that speed
    uint8_t     lightBrightness();       // 1..7, caps everything
    void        cycleLightBrightness();

    // REMOTE UPDATE: whether a squad update nudge over SquachMesh may start
    // an update on this board. OFF by default -- a board in a pocket that
    // reboots on its own is a surprise nobody signed up for -- and on the
    // SECURITY screen, because it is about who can do things to this board.
    bool        remoteUpdate();
    void        toggleRemoteUpdate();

    // UPDATE CHECK: whether the board joins its saved WiFi for a few seconds
    // at boot to ask the site for a newer release. Tells, never installs.
    bool        updateCheck();
    void        toggleUpdateCheck();

    // CARD BACKUP: a copy of the settings and unlocks on the SD card, kept up
    // to date (sd_save.h). On from the start: it is no use to anybody who
    // only finds it after losing them.
    bool        sdSave();
    void        toggleSdSave();

    // TIME ZONE: an index into Clock's zone table, applied at load and on
    // every change. UTC until somebody picks one; timeZoneChosen() says
    // whether anybody has, so the zone card can ask once.
    uint8_t     timeZone();
    const char* timeZoneName();
    void        cycleTimeZone();
    void        stepTimeZone(int dir);      // the card's arrows: steps without choosing
    void        setTimeZone(uint8_t i);     // from the ZONE serial command
    void        markTimeZoneChosen();       // THIS IS RIGHT on the card
#if defined(SQW_DEVTOOLS)
    void        unmarkTimeZoneChosen();     // dev: the card asks again
#endif
    bool        timeZoneChosen();

    // SHOW PHRASE: whether this board ever prints its five words. OFF makes
    // the squad invite-only from this board's side: nobody can read the
    // phrase off it, so the only way in is ADD TO SQUAD, in person. ON by
    // default, which is what every board did before the switch existed.
    bool        phraseShown();
    void        togglePhraseShown();

    // What is CONFIGURED, ignoring the master switch. Only the power menu
    // wants these: it has to show you what you have chosen while the feature
    // is still switched off, which is the order most people will set it up in.
    uint16_t   screenTimeoutSecRaw();
    uint8_t    idleFpsRaw();
    uint16_t   cpuMhzRaw();

    // Minimum confidence an alert needs to interrupt with the ALERT
    // screen. LOW_CONF = no filtering (every match alerts, the
    // original behavior).
    Confidence  minConfidence();
    void        cycleMinConfidence();
    const char* minConfidenceLabel();

    // AUTO SNOOZE: how many times one device may interrupt with the full
    // ALERT screen before it has to earn the next one by coming CLOSER.
    // 0 is off. Nothing is actually silenced -- see Detection::quietBar --
    // which matters on a device whose job is telling you what is near you.
    // On the watch, POWER SAVER makes it five at most.
    uint8_t     autoQuietAfter();
    void        cycleAutoQuiet();
    const char* autoQuietLabel();

    // Per-type detection on/off (Settings > DETECTION FILTER). A
    // disabled type is dropped at the point it's first classified --
    // never logged, counted, or alerted on -- not just hidden after
    // the fact, and it isn't a scan-side filter (the radios can't be
    // told "ignore AirTags"; every advertisement is still received,
    // it's just discarded once matched against a disabled type). Off
    // by default nothing changes: every type starts enabled, so a
    // fresh install behaves exactly as it always has. UNKNOWN isn't
    // included -- it's the "matched a signature but not a specific
    // brand" fallback, not a type someone would want to blanket-mute.
    bool     typeEnabled(DetectionType t);
    // Voice recorders: LISTENER devices with a switch of their own that
    // arrives ON. Somebody recording a room is worth knowing about even for
    // an owner who keeps speakers muted (see isRecorderVendor()).
    bool     recordersEnabled();
    void     toggleRecorders();

#if SQUACH_MESH
    // The two halves of SquachMesh, separately switchable, because they are
    // genuinely different things to consent to.
    //
    // TRANSMIT is the privacy-relevant one and defaults OFF. This device
    // otherwise never transmits, which is written up as a feature; turning
    // it on makes it visible to anybody else's scanner and gives it an
    // identity that follows it around. That should be chosen, not inherited.
    //
    // DETECT also defaults off, so the feature as a whole does nothing until
    // it is asked to. One earlier attempt gated only transmit and left
    // detect always on, which was defensible and still wrong: a setting
    // whose label says off while visitors keep arriving is a setting that
    // lies. Splitting them is the honest version of that argument -- somebody
    // who wants to watch without being seen can now say so.
    bool        meshDetect();
    // FALSE until the warning screen has been accepted, whatever the stored
    // TRANSMIT flag says. The masking lives in the getter rather than at the
    // call sites so there is exactly one place that can be wrong, and so a
    // preference left behind by an older build cannot start a radio the
    // owner of this one never agreed to.
    bool        meshTransmit();
    bool        meshConsent();
    void        setMeshConsent(bool v);
    const char* meshDetectLabel();
    const char* meshTransmitLabel();
    void        cycleMeshDetect();
    void        cycleMeshTransmit();
    // For the one-line summary on the Settings row that opens the menu.
    const char* meshSummary();
    // Which board the payphone screen shows. The keypad is the default and
    // the point; QWERTY is the bailout for people who hate multi-tap, and it
    // is remembered because somebody who hates it hates it every time.
    bool        phoneQwerty();
    void        togglePhoneQwerty();
    // Encrypted messages between SquachWatches that share a phrase. Off until
    // asked for. Reading one needs DETECT; sending one needs TRANSMIT, and so
    // sits behind the same consent gate.
    bool        messagesOn();
    void        toggleMessages();
    // HEADS-UP: telling the squad about a serious catch, and showing theirs.
    // On by default, and silent anyway without MESSAGES and a phrase; the
    // sending half needs TRANSMIT like everything else.
    bool        meshHeadsUp();
    void        toggleMeshHeadsUp();
#endif

    void     toggleType(DetectionType t);
    // Kinds the owner switched off: the two that arrive off do not count.
    bool     typeOffByHand(DetectionType t);
    uint8_t  offByHand();          // how many, voice recorders included
    void     turnAllBackOn();
    // Everything on the Settings pages back to how a new board has it. Not the
    // squad, WiFi, PIN, ignore list, MY ALERTS, LoRa, time zone or the answers
    // to the first-boot checks (colours, screen, touch).
    void     restoreDefaults();
    uint8_t  enabledTypeCount();   // for a Settings-row "12/14" summary

    // How far along an unfinished easter-egg hunt is, kept across restarts.
    // The unlocks themselves have always been saved; this is the PROGRESS
    // towards one, which used to live in memory only -- so a restart in the
    // middle of a hunt that takes minutes threw the hunt away.
    //
    // One entry, four bytes, one counter each. Only hunts that span minutes
    // belong here: the lodge knocks and the moon taps are drum rolls with a
    // 2.5 second window between taps, so they cannot survive a restart by
    // design and are deliberately NOT in it.
    enum class Hunt : uint8_t { EYE_STREAK = 0, COUNT };
}
