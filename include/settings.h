// SquachWatch-CYD — persisted user settings (theme, background style,
// display invert/brightness, alert confidence filter). Everything here
// is a plain value store: it owns NVS persistence and, where it makes
// sense (palette), applies the change itself. Hardware side effects
// that need the TFT/backlight objects (tft.invertDisplay, ledcWrite)
// stay in main.cpp, which reads these getters after a change.
#pragma once

// WATERFALL, SERVER ROOM, ARCADE and PIPES are drawn on the S3 boards (and
// in the emulator) only -- see extra_backgrounds.h.
#if defined(SQW_S3) || !defined(ARDUINO_ARCH_ESP32)
#define SQW_BG_PLUS 1
#else
#define SQW_BG_PLUS 0
#endif
#include <stdint.h>
#include <stddef.h>
#if defined(ESP_PLATFORM)
#include <sdkconfig.h>    // which chip: SQW_STAR below must read the same in every file
#endif
#include "signatures.h"   // Confidence

// Where the PET row is on this board, for every toast that announces one.
#if defined(SQW_SMALL)
#define PET_WHERE "Settings > PET"
#else
#define PET_WHERE "Settings > SQUACHY"
#endif

namespace Settings {
    enum class Background : uint8_t {
        DIGITAL = 0, STARFIELD = 1, TOASTERS = 2,
        AQUARIUM = 3, TERMINAL = 4, FIREFLIES = 5,
        FIRE = 6, SNOWFALL = 7, SPECTRUM = 8,
        // RETIRED. WIREFRAME TUNNEL was the one background that never came
        // good: a tunnel's whole picture is its vanishing point, and Squachy
        // stands exactly there, so it only ever showed its corners. Ten
        // reworks were built and rendered before it was dropped.
        //
        // The VALUE stays. It is saved to NVS as a raw byte, so renumbering
        // would move every board that has SYNTHWAVE or BLACK saved onto a
        // different background. backgroundSelectable() keeps it out of the
        // picker and load() moves anyone who was sitting on it.
        TUNNEL = 9,
        SYNTHWAVE = 10,
        // No animation at all -- the band is filled flat and nothing moves.
        // Only reachable while BORING MODE is on, which is the mode that
        // already strips Squachy, the pet and the idle flourishes. It did
        // not strip the backdrop, so "boring" still meant a screen full of
        // falling glyphs; this is the rest of that thought.
        BLACK = 11,
        // Alley Cat's rainy alley and her cat, read from ALLEYCAT.PAK on the
        // SD card every frame (include/alley_bg.h). In the ring only while a
        // good pack is on the card; saved like any other, so a card that is
        // out for a while comes back to it.
        ALLEY = 12,
        // The S3 boards only (extra_backgrounds.h).
        WATERFALL = 13, SERVERS = 14, ARCADE = 15, PIPES = 16
    };
    static const uint8_t BACKGROUND_COUNT = 17;

    // Whether a background can be reached from the BACKGROUND row right
    // now. Everything except BLACK and ALLEY always can.
    bool backgroundSelectable(Background b);
    // AlleyBg says whether its pack is on the card (on mount, on release).
    void setArtPackReady(bool ready);
    // The ALLEY CAT pet is earned: Neo's deja vu cat (TH3 0N3), tapped on
    // both of her walks. unlockAlley() saves it; true the first time.
    bool alleyUnlocked();
    bool unlockAlley();
    // ALLEY CAT mode: while she is the pet (and her card is in), background()
    // is ALLEY on every screen and the edge taps do not change it. The
    // question is asked of src/alley/alley_mode.cpp, which registers itself.
    void setAlleyModeProvider(bool (*fn)(), void (*leave)());
    bool alleyMode();
    // Her cat put away, and the background that was there before her alley.
    // Every way of picking another background does this first.
    void leaveAlley();
    // While true, everything here answers as if she were not out: the list of
    // backgrounds is read this way, or ALLEY would be the only one on it.
    void alleyAside(bool on);
    const char* backgroundName(Background b);

    // Reads all fields from NVS (namespace "settings"), falling back to
    // defaults for anything never saved. Call once at boot, before
    // Theme::applyPalette()/tft.invertDisplay()/backlight setup so the
    // very first frame already reflects a saved choice.
    void load();

    uint8_t    paletteIndex();
    bool       bigButtons();          // BIGGER BUTTONS on the pages of buttons (ui_settings_grid.inc)
    void       toggleBigButtons();
    uint8_t    buttonLook();          // BUTTON STYLE: a Theme::ButtonLook
    void       cycleButtonLook();
    void       rehearse(bool on);     // while on, a setting can be stepped without being saved
    void       cyclePalette();       // advances+wraps, persists, applies to Theme
    // The Settings screen's folded groups (one bit per group), and the board
    // defaults its changed-dots compare against.
    uint16_t   foldMask();
    void       setFoldMask(uint16_t m);
    bool       defaultRotationLock();
    uint8_t    defaultAlertSkin();

    Background background();
    void       cycleBackground();    // advances+wraps, persists (saved by tick() once the taps stop)
    // For the bench: this session only, NOT saved, so the owner's own pick
    // is back at the next boot. Refuses a background the menu cannot reach.
    bool       previewBackground(Background b);

    // Desk mode keeps its own background, remembered separately ("deskBg"),
    // so the scene you leave beside the keyboard is not the scene you carry
    // in your pocket. Until one is picked it follows the main one. While
    // deskActive(true) is set, background() answers with the desk's, so
    // every drawing routine works unchanged.
    void       deskActive(bool on);   // also remembered, so a board switched off on the desk comes back to it
    bool       deskWanted();
    // SIGNAL MODE (the show), remembered the same way: a board switched off
    // on the show comes back to it.
    void       signalActive(bool on);
    bool       signalWanted();
    void       cycleDeskBackground();
    void       cyclePrevDeskBackground();
    // The desk's own pick, for the DESK MODE page's row -- background() only
    // answers with it while the desk is actually up.
    Background deskBackground();

    // The desk clock. FONT: 0 the segment digits, 1 Bangers. SIZE: 0 small,
    // 1 medium (the size it has always been), 2 large, 3 X-LARGE (half as big
    // again as medium, held back where it would not fit). BACKDROP: what plays
    // inside its plate -- 0 plain, 1 digital rain, 2 snow, 3 flying toasters,
    // 4 fire, 5 starfield, 6 fireflies. The time format is 12 or 24 hour.
    uint8_t     clockFont();
    const char* clockFontName();
    void        cycleClockFont();
    uint8_t     clockSize();
    const char* clockSizeName();
    void        cycleClockSize();
    // DESK ALERT, what a catch does on the desk (PR #112 by GreyFox01):
    // CARD, the small card at the bottom left (the default, as it always was);
    // BIG CARD, a box filling most of the screen for its few seconds; FULL
    // SCREEN, straight to the ALERT screen as CLEAR does. A tap on either card
    // opens the full alert.
    bool        deskAlertFull();
    bool        deskAlertBig();
    void        cycleDeskAlert();
    const char* deskAlertName();
    uint8_t     clockBackdrop();
    const char* clockBackdropName();
    void        cycleClockBackdrop();
    void        cyclePrevClockBackdrop();
    bool        clock24Hour();
    void        toggleClock24Hour();
    void       cyclePrevBackground(); // same, but backward
    void       tick(uint32_t now);    // from loop(): writes a background choice once the taps stop

    // Disables the two CLEAR-screen gestures that cycle background
    // (the left/right edge-zone tap, and boring mode's "tap anywhere"
    // stand-in for it) without touching the Settings screen's own
    // BACKGROUND row -- once you've found a favorite, an accidental
    // edge tap during normal use shouldn't change it, but deliberately
    // opening Settings and picking a new one always should. Same
    // "disable the accidental-tap surface, not the deliberate menu
    // path" reasoning as rotationLocked(), just split across two call
    // sites instead of rotation's one (see main.cpp's CLEAR case).
    bool       backgroundLocked();
    void       toggleBackgroundLocked();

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
    // What the yeti pet has been found to do: bit 0 he has been thrown, bit
    // 1 he has been tapped (and danced). Until each is, his lines drop hints.
    uint8_t    yetiFound();
    void       markYetiFound(uint8_t bits);

    // Disables the title-bar rotate button (and the ROTATED gesture it
    // triggers) without touching its icon -- an accidental tap during
    // BLE/WiFi scanning restarts the frame buffer for the new shape,
    // which some users would rather just not risk once they've settled
    // on an orientation.
    bool       rotationLocked();
    void       toggleRotationLock();

    // The Legend's aura: lit unless put out on the APPEARANCE page.
    // The 3D Squachy (src/squachy_star.h): 74 KB of pictures, on the boards with
    // the flash and the memory to spare. Everybody else draws him, always.
#if !defined(SQW_STAR)
#if defined(SQW_SMALL) || (defined(ESP_PLATFORM) && !defined(TAB5) && !(defined(BOARD_HAS_PSRAM) && defined(CONFIG_IDF_TARGET_ESP32S3)))
#define SQW_STAR 0
#else
#define SQW_STAR 1
#endif
#endif
    bool       starLook();      // SQUACHY: 3D rather than drawn
    void       toggleStarLook();
    bool       auraShown();
    void       toggleAura();
    // DETECTIONS on the APPEARANCE page: XP (the counter buttons across the
    // top, Squachy on the button bar) or CLASSIC (the NEARBY headline and
    // the full counter rows at the bottom, as before v1.31.0).
    bool       detXp();
    bool       pillWords();           // TOP BOXES set to WORDS: names, no pictures
    void       cycleDetStyle();       // TOP BOXES: ICONS, WORDS, CLASSIC (detXp off)
    // LAVA LAMP on the APPEARANCE page, on boards with a battery: the home
    // screen's battery lamp, on (the default) or off (issue #132).
    bool       keyLight();        // the T-Deck's keyboard light: lit with the screen, or left to ALT+B
    void       toggleKeyLight();
    bool       lavaLamp();
    void       toggleLavaLamp();
    // SEASONAL on the APPEARANCE page: AUTO shows the December look from
    // December 1 to 26 (december.h); OFF never does. The HOLIDAY MODE card
    // asks once a year, and the year it last asked is kept so it does not
    // ask again.
    bool       seasonal();
    void       setSeasonal(bool on);
    void       toggleSeasonal();
    uint16_t   seasonAskedYear();
    void       setSeasonAskedYear(uint16_t year);

    // ALERT CARD on the APPEARANCE page (see alert_skin.h): which window the
    // alert card is drawn in (0 is the TRAIL card itself, then the eleven
    // operating-system skins), whether the window opens with its animation,
    // and whether the skins that sit on a desk show the sunset behind the
    // window or a plain colour. Panels too small for a window keep TRAIL
    // whatever the pick.
    uint8_t    alertSkin();
    void       setAlertSkin(uint8_t id);
    void       cycleAlertSkin(bool back);
    bool       alertAnimate();
    void       toggleAlertAnimate();
    bool       alertSunset();
    void       toggleAlertSunset();

    // FONTS on the APPEARANCE page: a slider per kind of text, around the
    // size each board was built with. 0..4 for -2..+2; 2 is as built. Theme
    // decides what a step means on this board and how far it can go
    // (Theme::fontDelta(), Theme::fontRange()).
    // TERMINAL is TERMINAL MODE's LOG: its 6x8 font in 10 px rows, or font 2
    // in 18 px rows (what the large panels are built with).
    enum class FontKind : uint8_t { MENUS = 0, TEXT, BUTTONS, BUBBLES, XP_TILES, PETS, TERMINAL, COUNT };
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

    // "Boring mode" — all detection features stay exactly as they are,
    // this only turns off Squachy's on-screen presence (the CLEAR-
    // screen mascot/animations/speech bubbles and the boot-splash
    // cameo) for anyone who just wants a plain detector.
    bool       boringMode();
    void       toggleBoringMode();

    // SERIOUS MODE (serious.h): the whole board as an instrument, nobody in
    // it. boringMode() is true while it is on, so all TERMINAL MODE quiets
    // stays quiet too.
    // Left out of the RL Phantom's old flash layout, which has no room for it.
#ifndef SQW_SERIOUS
#if defined(RLPHANTOM) && !defined(BOOT_SIGNAL)
#define SQW_SERIOUS 0
#else
#define SQW_SERIOUS 1
#endif
#endif
#if SQW_SERIOUS
    bool       serious();
    void       setSerious(bool on);
    bool       seriousAsked();          // the first-boot question has been answered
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
#else
    constexpr bool serious() { return false; }
    constexpr uint8_t seriousLook() { return 0; }
    constexpr bool seriousLog() { return false; }
#endif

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
    uint16_t    huntBest();                       // the quickest catch, in seconds; 0 = none yet
    bool        huntBest(uint16_t secs);          // a new one; true (and kept) if it beats that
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
    // The show's: a volume for films and bumpers, and whether bumpers (which
    // nobody asked for) may use it. The switch for both is the TV remote's
    // SOUND key (ShowMem::sound).
    uint8_t     showVolume();
    void        adjustShowVolume(int8_t delta);
    bool        bumperSound();
    void        toggleBumperSound();

    // ---- LORA ------------------------------------------------------------
    // The wireless slot: OFF, FOCUS on one profile, or SURVEY over the band
    // (Lora::Mode's values), and which profile FOCUS parks on (an index into
    // lora_profiles.cpp's table). Only the CrowPanel 7 shows the rows; the
    // values are kept everywhere, like the buzzer's.
    uint8_t     loraMode();
    void        cycleLoraMode();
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
    // Saved band plan at boot: 0 AUTO (time zone), 1 EU, 2 US, 3 AU, 4 TW.
    constexpr uint8_t LORA_REGION_TW = 4;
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
    uint8_t     lightIdle();             // 0 OFF, 1 BREATHE, 2 SOLID
    void        cycleLightIdle();

    // BANTER, on the APPEARANCE page: how much Squachy talks when nothing is
    // happening. 0 IMPORTANT (idle chatter off; he still speaks for a catch,
    // a message, a release, the daily hello), 1 LESS, 2 NORMAL, 3 MORE.
    // banterScale() is the multiplier on the idle roll's gaps.
    uint8_t     banter();
    const char* banterName();
    void        cycleBanter();
    float       banterScale();
    // TEXT SPEED, on the FONTS page: how long words stay up, for anybody who
    // wants longer to read them. 0 NORMAL, 1 SLOW (half as long again), 2
    // SLOWER (twice as long). His bubbles, the pets', pop-up notes, alert
    // cards, and the NEWSROOM's own clock, which slows a scene with its words.
    uint8_t     textSpeed();
    const char* textSpeedName();
    void        cycleTextSpeed();
    uint32_t    readingMs(uint32_t ms);   // a time meant for reading, at that speed
    const char* lightIdleName();
    uint8_t     lightColor();            // 0 THEME, 1..9 fixed colours, 10 BACKGROUND
    void        cycleLightColor();
    const char* lightColorName();
    uint8_t     lightBrightness();       // 1..7, caps everything
    void        cycleLightBrightness();
    // The console's LIGHT <color>: on, solid, that color, full brightness.
    // False if there is no such color.
    bool        lightShow(const char* name);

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

    // NEWS FEED: while the boot check is on the saved WiFi, also fetch real
    // headlines for NEWSROOM from news.squachwatch.com (news_feed.h). Off
    // from new: it is the board asking a server for something, if only that.
    bool        newsFeed();
    void        toggleNewsFeed();

    // TIME ZONE: an index into Clock's zone table, applied at load and on
    // every change. UTC until somebody picks one; timeZoneChosen() says
    // whether anybody has, so Squachy can ask once.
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

    // How big Squachy is drawn, as a percentage of the size the layout
    // would otherwise give him. SMALL 70, MEDIUM 85, LARGE 100.
    //
    // Only ever at or below 100. The two guards that size him -- one
    // keeping his crest on screen, one keeping a tall costume's overflow
    // inside a tenth of his height -- are closed-form solutions for the
    // full-size case, and every value below it is strictly more
    // conservative than what they solved for. Above 100 would invalidate
    // both, which is a different and much larger job.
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
    // whose label says off while Squachys keep arriving is a setting that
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
    // CROWD: how many SquachWatches may be on screen at once, roaming rather
    // than standing. 1 is the old behaviour -- one visitor, both of them on
    // the ground. Measured on hardware: eight at the size they shrink to cost
    // LESS to draw than the two at today's size do (17.6 ms against 29).
    //
    // NONE (0) puts nobody else on screen at all -- no visit, no crowd -- for a
    // bench of boards that should each show just its own Squachy; the badge,
    // messages and heads-ups still work.
    //
    // Any number from one to eight, and EIGHT IS NOT ARBITRARY: the radio's
    // squad ring holds eight (SQUAD_N in mesh.cpp), so a ninth board in the
    // room evicts the first. Raising this without raising that would offer a
    // number the hardware cannot hear.
    //
    // Up to four share one row; past four they take two or three, because
    // five across reads as a queue and four across still reads as a group.
    uint8_t     meshCrowd();
    const char* meshCrowdLabel();
    void        cycleMeshCrowd();
    // The DESK MODE page's own squad settings, apart from the main screen's.
    //
    // deskSquad: whether the squad turns up under the clock at all. Off by
    // default: the desk is a clock, and somebody who wants a crowd on the
    // main screen does not necessarily want one under the time.
    // deskCrowd: HOW MANY for the desk, the same values as meshCrowd(). Until
    // it is set it follows the main screen's, which is what it used to share.
    // deskFullVisit: with one visitor, the main screen's whole visit (walk
    // in, high five, set pieces, emotes) rather than the two of them chatting
    // in place, bigger, with their words up on the clock.
    bool        deskSquad();
    void        toggleDeskSquad();
    uint8_t     deskCrowd();
    const char* deskCrowdLabel();
    void        cycleDeskCrowd();
    bool        deskFullVisit();
    void        toggleDeskFullVisit();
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
    // Whether the messages tutorial has run. Set when it STARTS, so a
    // skipped tutorial counts as seen; "?" on the message screen replays it.
    bool        meshTutorSeen();
    void        setMeshTutorSeen();
#endif

    // The mascot's pace, chosen by eye on a real board (PACE N / TEMPO P on
    // the console) and kept. Pace: milliseconds between his steps. Tempo: a
    // percentage on every duration of his -- moods, bubbles, idle gags, the
    // length of a drop or a stretch -- 100 as written, 70 slower.
    uint16_t    mascotPaceMs();
    void        setMascotPaceMs(uint16_t ms);
    uint8_t     mascotTempoPct();
    void        setMascotTempoPct(uint8_t pct);

    uint8_t     squachySizePct();
    const char* squachySizeLabel();
    void        cycleSquachySize();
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
    uint8_t  huntProgress(Hunt h);
    void     setHuntProgress(Hunt h, uint8_t v);   // writes only on a change
}
