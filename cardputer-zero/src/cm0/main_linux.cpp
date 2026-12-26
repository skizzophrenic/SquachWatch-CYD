// SquachWatch-CM0 -- squachd, the CM0 harness.
//
// Runs the firmware's own main.cpp (setup/loop) with the real detection.cpp
// behind the radio stubs, in two modes:
//
//   ./squachd                 real time: a borderless 320x170 SDL2 window on
//                             the stock labwc session, the card keys from
//                             the keyboard (holding ESC for a second exits
//                             the app), and the same line console main_live
//                             speaks (T/S/Q) on stdin.
//   ./squachd --fb            the same, on /dev/fb0 and the keyboard's event
//                             device: how the device's app launcher runs it
//                             (fb_io.h). Off a terminal, the log goes to
//                             ~/.local/state/squachwatch/squachd.log.
//   ./squachd --shot out.png  headless: virtual time, the real setup() and
//                             ~160 loop() steps (the 3 s boot splash is 91 of
//                             them), one frame -> RGB888 -> PNG. No display,
//                             no radio, no keyboard: a build + UI smoke test
//                             that needs no device.
//
// Why the harness owns the cadence: in real time the Arduino shim's delay()
// is a no-op, so one loop() per 33 ms tick is what the device's loop rate is.
// No catch-up spiral -- a slow frame is dropped, not repeated. Between ticks
// the thread sleeps (SDL_WaitEventTimeout), and the window is redrawn only
// when a loop() ran: with the software renderer there is no vsync to block
// on, and a spinning render loop would hold a CM0 core at 100%.
//
// Every loop() is preceded by cm0::wifiMonPump(): the sniffer's frames reach
// the firmware's rx callback on THIS thread, never on the feed thread (see
// wifi_mon.h for why).
//
// Panel geometry: the firmware's sim TFT_eSPI shim ignores TFT_WIDTH /
// TFT_HEIGHT and builds `tft` at 320x240 (the CYD); main.cpp's global is
// `TFT_eSPI tft = TFT_eSPI();`. Before setup() runs, the harness replaces it
// with a 320x170 one so every screen lays out for the real panel.
#include <SDL2/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <poll.h>
#include <linux/input.h>
#include <time.h>
#include <unistd.h>
#include <vector>

#include "TFT_eSPI.h"
#include "state.h"
#include "detection.h"
#include "sim_detections.h"
#include "png_writer.h"
#include "wifi_mon.h"
#include "ble_scan.h"
#include "battery.h"
#include "prefs_store.h"
#include "user_fs.h"
#include "SD.h"
#include "fb_io.h"
#include "overlay.h"
#include "dimmer.h"
#include "shake_iio.h"
#include "coming_soon.h"
#include "keymap.h"
#include "i2s_alsa.h"
#include "ui_clear.h"
#include "sound.h"
#include "settings.h"
#if SQUACH_LORA
#include "lora_sniffer.h"
#include "ui_lorachat.h"
#include "ui_lorasettings.h"   // LORASET PRESET: uiLoraSettingsNextPreset
#include "lora_profiles.h"
#include <Preferences.h>
#endif
#include "lora_home.h"
#include "sense_serial.h"
#include "theme.h"

// Defined by the firmware's main.cpp, which this target compiles.
void setup();
void loop();
extern TFT_eSPI tft;
extern AppState state;
extern uint8_t  screenRotation;
extern DetectionEngine engine;
extern uint32_t    transitionStart;   // main.cpp: the screen transition's clock
extern TFT_eSPI*   canvas;            // main.cpp: the active draw target (the frame sprite)

// The card keys the firmware's smallKeysRead() reports, with SQUACHSIM
// (main.cpp, simCardKey): 0 = level (uses down), 1 = next, 2 = previous,
// 3 = BACK (down edge only; HOME until v1.43 -- on the home screen BACK
// opens the menu, as ESC does on the Cardputer ADV).
extern void simCardKey(int what, bool down);
// Characters for the firmware's text screens and hotkeys (see "typing" below).
static void typeChar(char c);

#if SQUACH_LORA
// The page is up (harness-owned, overdraws the firmware). Declared here so
// dispatchLine() can route the console's typing to its compose box.
static bool s_loraPage = false;
#endif

// The HUMAN SENSING page is up (the page itself, below): dispatchLine() and
// the key paths consult it before that point.
static bool s_sensePage = false;
// It was opened from SETTINGS' HUMAN SENSING row: BACK goes back there.
static bool s_senseFromSettings = false;
void cm0EnterSettings();   // patched main.cpp: SETTINGS (see Makefile)

// The firmware's own step rate (main_live.cpp), one loop() per frame.
static const uint32_t STEP_MS = 33;

// How long ESC must be held to quit the app: the on-device exit path (the
// stdin console is a developer channel, and there is no launcher menu to
// kill it from). One second: not an accidental BACK tap, not a wait.
static const uint32_t ESC_EXIT_MS = 1000;

// L's level key is held across the cadence (this thread owns the loop, so a
// sleep inside dispatchLine would never be sampled by loop()). The deadline
// arms in tickLive, whose clock (SDL ticks or monoMs) is per front end.
static bool     s_levelHeld = false, s_levelArmed = false;
static uint32_t s_levelMs = 0, s_levelUntil = 0;

// The Cardputer Zero's panel, landscape: the long side of the two
// cardputer_zero_user_setup.h dimensions across, the short side down.
static const int PANEL_W = TFT_WIDTH > TFT_HEIGHT ? TFT_WIDTH : TFT_HEIGHT;
static const int PANEL_H = TFT_WIDTH > TFT_HEIGHT ? TFT_HEIGHT : TFT_WIDTH;

static void usePanelGeometry() {
    tft = TFT_eSPI(PANEL_W, PANEL_H);
}

#if SQUACH_LORA
// The chime for a new LoRa chat message: upstream's tdeckLoraSoundTick
// (main.cpp), which the firmware compiles for the T-Deck and the T-LoRa
// Pager only -- the keyboard+speaker LoRa boards this page copies. Same
// rules: the squad's MESSAGE sound when the chats' unread count rises, not
// with the chats or the LORA page open, at most once in thirty seconds,
// MESSAGE SOUND on; Sound::play() keeps to SOUND (MESSAGE plays only on
// ALL, as upstream), night and the dimmed screen.
static void loraSoundTick(uint32_t now) {
    static uint32_t lastCheck = 0, lastDing = 0;
    static uint16_t lastUnread = 0;
    if (now - lastCheck < 1000) return;
    lastCheck = now;
    const uint16_t u = uiLoraChatUnread();
    if (u > lastUnread && Settings::loraMsgSound() && state != AppState::LORA_CHAT &&
        state != AppState::LORA_HOME && (!lastDing || now - lastDing > 30000)) {
        lastDing = now;
        Sound::play(Sound::Id::MESSAGE);
        fprintf(stderr, "[lora] new chat message: MESSAGE chime (SOUND %u)\n", (unsigned)Settings::soundMode());
    }
    lastUnread = u;
}
#endif

// One firmware step: queued sniffer frames and BLE adverts first, then
// the loop.
#if SQUACH_LORA
static void loraAlertBackTick();   // the LORA page's back point for an ALERT (below)
static void loraConsoleTick();     // the console's LORASET (below)
#endif
static void step() {
#if SQUACH_LORA
    // The first frame: the CM0's LoRa listen target, EVERY boot. The
    // firmware only auto-applies the saved choice on the TWATCH_S3 and
    // T-Deck boards (lora_sniffer.cpp's setup, board #if) -- the CM0 is
    // neither, so without this the radio silently runs the factory
    // default: the CAD survey, whose short low-duty window misses
    // one-shot messages (a pager's message + a few retransmits).
    // Continuous RX (FOCUS) catches everything on a known network: apply
    // the saved choice every boot, and where there is none (factory
    // default 3 = survey) park on Meshtastic (the user's pager and the
    // SquashWatch nodes) and remember it. SETTINGS > SYSTEM > LORA and the
    // console's LORA LISTEN change it and persist (LORA LISTEN 3 gives a
    // session-only survey: the next boot re-parks Meshtastic, like any
    // unset choice).
    static bool s_loraListenApplied = false;
    if (!s_loraListenApplied) {
        s_loraListenApplied = true;
        uint8_t lstn = Settings::loraListen();
        if (lstn == 3) {   // factory default (survey): park Meshtastic
            Settings::setLoraListen(1);
            lstn = 1;
            fprintf(stderr, "[cm0] lora: no saved listen choice; listening Meshtastic (continuous RX: the survey's CAD window misses one-shot messages)\n");
        }
        Lora::applyListen(lstn);
    }
#endif
    cm0::wifiMonPump();
    cm0::blePump();
    cm0::senseFeedTick(millis());   // the HUMAN SENSING feed (sense_serial.h)
    loop();
    // The page's lifetime is the firmware's SENSING state: if the firmware
    // went home without the harness' BACK (the console's H drives
    // simCardKey directly), the page comes down with it.
    if (s_sensePage && state != AppState::SENSING) { s_sensePage = false; s_senseFromSettings = false; }
#if SQUACH_LORA
    loraSoundTick(millis());
    loraAlertBackTick();
    loraConsoleTick();
#endif
}

// --------------------------------------------------------------- the frame

// The firmware pushes its sprite into tft's buffer at the end of every
// loop(); blit whatever is there.
static void renderFrame(SDL_Renderer* ren, SDL_Texture* tex, const std::vector<uint16_t>& px) {
    const int w = tft.width(), h = tft.height();
    if (px.size() < (size_t)w * h) return;   // buffer not full yet
    SDL_UpdateTexture(tex, nullptr, px.data(), w * 2);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, nullptr, nullptr);
    SDL_RenderPresent(ren);
}

// ------------------------------------------------------------------ stdin

// Line-by-line, non-blocking: the console is a side channel, and select()
// with a zero timeout means the loop cadence never waits for a human. One
// read() per call, of whatever select() said is there -- a second read on
// the (blocking) fd would stall the UI until the rest of a partial line
// arrived. stdin is not made O_NONBLOCK: that flag would leak to the shell
// sharing the terminal. EOF (stdin = /dev/null from a launcher) closes the
// console for good.
static std::string s_stdinBuf;
static bool        s_stdinOpen = true;

static bool readLineNonblock(char* out, size_t outLen) {
    if (s_stdinOpen) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(STDIN_FILENO, &rfds);
        timeval tv = { 0, 0 };
        if (select(STDIN_FILENO + 1, &rfds, nullptr, nullptr, &tv) > 0) {
            char chunk[256];
            const ssize_t n = read(STDIN_FILENO, chunk, sizeof chunk);
            if (n == 0) s_stdinOpen = false;
            else if (n > 0) s_stdinBuf.append(chunk, (size_t)n);
        }
    }
    for (;;) {
        const size_t eol = s_stdinBuf.find_first_of("\r\n");
        if (eol == std::string::npos) {
            if (s_stdinBuf.size() > 120) s_stdinBuf.clear();   // a stuck line
            return false;
        }
        std::string line = s_stdinBuf.substr(0, eol);
        s_stdinBuf.erase(0, eol + 1);
        if (line.empty()) continue;   // the \n of a \r\n, or a bare Enter
        const size_t n = line.size() < outLen - 1 ? line.size() : outLen - 1;
        memcpy(out, line.data(), n);
        out[n] = 0;
        return true;
    }
}

// A profile index (what Y lists) or a type name as the LOG screen spells
// it -- same resolver as main_live, so hand-driving the harness does not
// drift from the GUI's protocol.
static const SimDetectionProfile* parseProfile(const char* s) {
    while (*s == ' ') s++;
    if (!*s) return nullptr;
    if (*s >= '0' && *s <= '9') {
        const int n = atoi(s);
        return (n >= 0 && (size_t)n < kSimProfileCount) ? &kSimProfiles[n] : nullptr;
    }
    for (uint8_t i = 1; i < (uint8_t)DetectionType::COUNT; i++) {
        const char* nm = detectionTypeName((DetectionType)i);
        if (nm && strcasecmp(nm, s) == 0) return simProfileFor((DetectionType)i);
    }
    return nullptr;
}

// The same commands main_live takes, minus the touch and mesh ones the
// device drives itself.
static void dispatchLine(const char* in, bool& quit) {
    char line[128];
    strncpy(line, in, sizeof line - 1);
    line[sizeof line - 1] = 0;

    char* l = line;
    while (*l == ' ' || *l == '\t') l++;
    const char cmd = *l;

    if (cmd == 'Q') {
        quit = true;
    } else if (cmd == 'S') {
        int n = 1;
        sscanf(l + 1, "%d", &n);
        if (n < 1) n = 1;
        for (int i = 0; i < n; i++) step();
    } else if (cmd == 'T') {
        char* arg = l + 1;
        while (*arg == ' ' || *arg == '\t') arg++;
        char* sp = strpbrk(arg, " \t");
        int rssi = 0;
        if (sp) { *sp = 0; rssi = atoi(sp + 1); }
        if (const SimDetectionProfile* p = parseProfile(arg)) {
            static uint16_t serial = 0;
            Detection d;
            simMakeDetection(d, *p, millis(), rssi, serial++);
            engine.postBle(d);
            fprintf(stderr, "[detect] %s (%s) %s %ddBm\n",
                    detectionTypeName(p->type), p->label, d.name, d.rssi);
        } else {
            fprintf(stderr, "[detect] unknown profile: %s\n", arg);
        }
    } else if (cmd == 'Y') {
        // Type text as on the keyboard (a hotkey off a text screen); '\n'
        // and '\b' are written as \n and \b.
        if (s_sensePage) {   // the sense page has no text input
            fprintf(stderr, "[sense] Y dropped: the sense page is open\n");
        } else {
        const char* t = l + 1;
        if (*t == ' ') t++;
        for (; *t && *t != '\n'; t++) {
            if (t[0] == '\\' && (t[1] == 'n' || t[1] == 'b')) {
                const char c = t[1] == 'n' ? '\n' : '\b';
                t++;
#if SQUACH_LORA
                if (s_loraPage) cm0::loraHomeChar(c, SDL_GetTicks());   // the page's compose box, not the firmware console
                else
#endif
                    typeChar(c);
                continue;
            }
            if (t[0] == '\\') continue;   // unknown escape: skip
#if SQUACH_LORA
            if (s_loraPage) { cm0::loraHomeChar(t[0], SDL_GetTicks()); continue; }
#endif
            typeChar(t[0]);
        }
        }
    } else if (cmd == 'N') {
        simCardKey(1, true);   // next: a down edge, consumed at the next loop()
    } else if (cmd == 'P') {
        simCardKey(2, true);   // prev
    } else if (cmd == 'H') {
        simCardKey(3, true);   // back (the console letter predates v1.43, when this was home)
    } else if (cmd == 'L') {
        // Level is a *state*, not an edge: press it here, release it in
        // tickLive() when the clock passes the deadline. A nanosleep here
        // would block the shared cadence and the press never sampled.
        int ms = 120;
        sscanf(l + 1, "%d", &ms);
        if (ms < 1) ms = 120;
        if (!s_levelHeld) {
            simCardKey(0, true);
            s_levelHeld = true;
            s_levelArmed = false;
            s_levelMs = (uint32_t)ms;
        }
    } else if (cmd == 'G') {
        // HUMAN SENSING: the console's Y path bypasses hotkeyLetter, so a
        // dedicated command is the QA nav path (h on the keyboard, below).
        if (state == AppState::CLEAR) {
            cm0::sensePageEnter();
        } else {
            fprintf(stderr, "[sense] G ignored: not on the home screen\n");
        }
    } else {
        fprintf(stderr,
            "[console] unknown command (T <n|type> [rssi] / S [n] / Q / N / P / H / L / G / Y <text>)\n");
    }
}

// -------------------------------------------------------------- keyboard

// The card keys, as the labwc session delivers them to the window. The
// mapping is the firmware's own smallKeysRead() (main.cpp, the TCA8418
// branch): ENTER or space = the level key, down/right/TAB = next, up/left =
// previous, ESC or DEL = back (on the home screen: the menu). The TCA8418
// does not auto-repeat, so the compositor's key repeat is ignored: holding
// an arrow is one step, as on the Cardputer ADV.
//
// ESC is also the exit: its key-down starts a clock (s_escDownAt), the
// key-up cancels it, and the main loop quits once it has run ESC_EXIT_MS.
// The back key-press has already gone out at key-down -- by the time the
// app quits the user has watched the UI step back (or the menu open),
// which is the cue.
static uint32_t s_escDownAt = 0;   // 0 = ESC not held

#if SQUACH_LORA
#endif


// ------------------------------------------------------------------ main

// Headless: virtual time, boot the real setup(), run the loop until the
// boot splash has long since finished, and write one frame to a PNG.
static const std::vector<uint16_t>& frameFor(uint32_t now);
static void drawSensePage(TFT_eSPI& t);   // the SENSE page, below

#if SQUACH_LORA
static void enterLoraPage();   // the page-open path (below, LoRa block)
#endif

static int runShot(const char* outPath) {
    unsetenv("SQUACHSIM_SD");   // no card: a shot is the same on every machine
    SimClock::virtualTime = true;
    usePanelGeometry();
    cm0::wifiMonStart();   // false = no adapter: the stub radio, as Phase 1
    setup();
    uiClearSetBatterySource(cm0::batteryState);   // the lava lamp (battery.h)
    for (int i = 0; i < 160; i++) {
        SimClock::nowMs += STEP_MS;
        step();
    }
    // Dev channel: SQW_SHOT_CMDS="T camera -50;T airtag -60" runs console
    // lines (the stdin commands, ';'-separated) before the last frames, so a
    // screen with detections on it can be shot headlessly.
    if (const char* cmds = getenv("SQW_SHOT_CMDS")) {
        std::string all(cmds);
        size_t at = 0;
        bool quit = false;
        while (at <= all.size()) {
            const size_t semi = all.find(';', at);
            std::string line = all.substr(at, semi == std::string::npos ? std::string::npos : semi - at);
            line += '\n';
            dispatchLine(line.c_str(), quit);
            if (semi == std::string::npos) break;
            at = semi + 1;
        }
        for (int i = 0; i < 60; i++) { SimClock::nowMs += STEP_MS; step(); }
    }
#if SQUACH_LORA
    // Dev channel: SQW_SHOT_PAGE=1 opens the LORA page for the shot, so the
    // page can be screenshotted headlessly. Unset (the normal --shot) leaves
    // the home screen as before. SQW_SHOT_PAGE=settings: its LORA SETTINGS.
    if (const char* sp = getenv("SQW_SHOT_PAGE")) {
        enterLoraPage();
        if (strcmp(sp, "settings") == 0) cm0::loraHomeOpenSettings(true);
    }
    for (int i = 0; i < 12; i++) { SimClock::nowMs += STEP_MS; step(); }
#endif
    // Dev channel: SQW_SHOT_SENSE=1 opens the HUMAN SENSING page for the
    // shot, so the page can be screenshotted headlessly. A synthetic $S
    // (MOTION, score 65, pres 1) and two $T lines go through the same test
    // inject the live feed's splitter sees -- no device is opened.
    if (getenv("SQW_SHOT_SENSE")) {
        const char stream[] =
            "$S,2145762,65,4,72,4,2,-39,87,100,4,2,30,22,25,310,0,1\n"
            "$T,0,7CD449,-39,18,54,100,91\n"
            "$T,1,44B211,-52,14,38,100,84\n";
        cm0::senseFeedTestInject(reinterpret_cast<const uint8_t*>(stream), sizeof stream - 1);
        cm0::sensePageEnter();
        for (int i = 0; i < 12; i++) { SimClock::nowMs += STEP_MS; step(); }
    }
    cm0::bleScanShutdown();
    cm0::wifiMonStop();
    const int w = tft.width(), h = tft.height();
    const std::vector<uint16_t>& px = frameFor(SimClock::nowMs);
    if (px.size() < (size_t)w * h) {
        fprintf(stderr, "[shot] framebuffer not full yet (%zu px)\n", px.size());
        return 1;
    }
    std::vector<uint8_t> rgb;
    rgb.reserve((size_t)w * h * 3);
    for (uint16_t v : px) {
        const uint8_t r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
        rgb.push_back((uint8_t)((r << 3) | (r >> 2)));
        rgb.push_back((uint8_t)((g << 2) | (g >> 4)));
        rgb.push_back((uint8_t)((b << 3) | (b >> 2)));
    }
    if (!PngWriter::write(outPath, w, h, rgb.data())) {
        fprintf(stderr, "[shot] cannot write %s\n", outPath);
        return 1;
    }
    printf("[shot] %dx%d -> %s\n", w, h, outPath);
    return 0;
}

// Headless detection self-test (selftest.cpp): virtual time, the real
// setup() and boot splash, then synthetic deauth frames and tracker adverts
// through the port's radio paths into the real engine. No sniffer.
int runSelftest(void (*step)());
static int runSelftestMode() {
    unsetenv("SQUACHSIM_SD");   // no card, no stray wardrive files
    SimClock::virtualTime = true;
    usePanelGeometry();
    setup();
    for (int i = 0; i < 160; i++) {
        SimClock::nowMs += STEP_MS;
        step();
    }
    const int rc = runSelftest(step);
    cm0::bleScanShutdown();
    return rc;
}

// What goes to the screen: the firmware's frame, with the exit modal on
// top while ESC is being held (overlay.h). `now` is on the same clock as
// s_escDownAt (SDL ticks or monoMs, per front end).
static std::vector<uint16_t> s_composed;
static const std::vector<uint16_t>& frameFor(uint32_t now) {
#if SQUACH_LORA
    if (s_loraPage) cm0::loraHomeDraw(tft, now);   // the page owns the screen while it is up
#endif
    if (s_sensePage) drawSensePage(tft);      // the page owns the screen while it is up
    const std::vector<uint16_t>* px = &tft.pixelsRGB565();
    // A wedged Wi-Fi driver (wifi_mon.h): say so for the rest of the run,
    // rather than show a radar that has silently stopped hearing anything.
    static std::vector<uint16_t> s_hungFrame;
    if (cm0::wifiMonHung()) {
        cm0::composeWifiHung(*px, tft.width(), tft.height(), s_hungFrame);
        px = &s_hungFrame;
    }
    if (s_escDownAt && (int32_t)(now - s_escDownAt) >= (int32_t)cm0::EXIT_HINT_MS) {
        const float p = (float)(now - s_escDownAt) / (float)ESC_EXIT_MS;
        cm0::composeExitHint(*px, tft.width(), tft.height(), p, s_composed);
        return s_composed;
    }
    return *px;
}

// ------------------------------------------------------------ live modes
//
// Two front ends over one live run:
//   (default)  an SDL2 window -- the labwc session, a desktop, development.
//   --fb       /dev/fb0 + the keyboard's event device -- how the device's
//              app launcher runs its apps (fb_io.h).

// --------------------------------------------------------------- the LORA page
//
// The firmware's LORA page is wired for the watch and the T-Deck only:
// their settings rows, the console block, the key routing -- all behind
// those board definitions. On the CM0 the page is replaced by a harness-
// owned one (src/cm0/lora_home.{h,cpp}) that replicates the T-Deck's
// landing page on the panel. R on the home screen opens it (the firmware
// state is still set, exactly as the chat page does it, so BACK takes the
// app home as it does everywhere else). While the page is up, the card
// keys drive the page: arrows scroll the message list, LEVEL cycles the
// tab. The page draws over the firmware's
// own chat page every frame (frameFor()).
#if SQUACH_LORA
static void enterLoraPage() {
    s_loraPage = true;
    cm0::loraHomeEnter();
    state = AppState::LORA_CHAT;
    transitionStart = millis();
    uiLoraChatInit(*canvas);
}
static void leaveLoraPage() {
    s_loraPage = false;
    cm0::loraHomeLeave();
}
// BACK off the page: the page comes down and the firmware's own BACK takes
// the app home. Flagged, so the chats' BACK hook (cm0LoraChatsBack, below)
// lets this one through instead of reopening the page.
static bool s_pageBackSent = false;
static void pageBackHome() {
    leaveLoraPage();
    s_pageBackSent = true;
    simCardKey(3, true);
}

// ON-SCREEN DETECTIONS over the LORA page and the chats (docs/LORA_PARITY.md
// gap 2). The patched main.cpp's LORA_CHAT case runs upstream's
// loraPageAlertTick gate and opens the ALERT card. This is upstream's
// s_backToLora: the page comes down so the card shows, and once the card
// is dismissed (the firmware goes home, enterClear) the app goes back to
// where it was. Entering either page again clears the back point, as
// upstream does, so a stale one never bounces a later BACK.
// The console's LORASET [DET|PRESET|HOME] (clock.cpp parses it into
// g_consoleLoraSet; upstream acts on it in main.cpp for the T-Deck only):
// the same four actions, on this board's page (docs/LORA_PARITY.md gap 8).
extern volatile int8_t g_consoleLoraSet;
static void loraConsoleTick() {
    if (g_consoleLoraSet < 0) return;
    const int8_t c = g_consoleLoraSet;
    g_consoleLoraSet = -1;
    if (c == 0) {
        if (state != AppState::LORA_CHAT || !s_loraPage) enterLoraPage();
        cm0::loraHomeOpenSettings(true);
        fprintf(stderr, "[lora] LORA SETTINGS open\n");
    } else if (c == 1) {
        Settings::cycleLoraDetect();
        fprintf(stderr, "[lora] SQUACHWATCH DETECTIONS %s\n", Settings::loraDetectName());
    } else if (c == 3) {
        uiLoraSettingsNextPreset();
        const int16_t i = Lora::meshPresetFind(Lora::Proto::MESHTASTIC, Settings::loraMtPreset());
        fprintf(stderr, "[lora] MESHTASTIC PRESET %s\n", i >= 0 ? Lora::profile((uint8_t)i).name : "none");
    } else {
        if (s_loraPage || state == AppState::LORA_CHAT) pageBackHome();
        else if (state != AppState::CLEAR) simCardKey(3, true);
        fprintf(stderr, "[lora] home\n");
    }
}

// BACK on the chats page (SETTINGS > SYSTEM > LORA CHATS): the LORA page, as
// on the T-Deck (the patched main.cpp asks here; docs/LORA_PARITY.md gap 7).
bool cm0LoraChatsBack() {
    if (s_pageBackSent) { s_pageBackSent = false; return false; }
    if (s_loraPage) return false;
    enterLoraPage();
    fprintf(stderr, "[lora] chats BACK: the LORA page\n");
    return true;
}

// The selftest's way onto the page (src/cm0/selftest.cpp), and whether it is up.
namespace cm0 {
void loraPageOpen() { enterLoraPage(); }
bool loraPageUp()   { return s_loraPage; }
}
enum class LoraBack : uint8_t { NONE, PAGE, SETTINGS, CHATS };
static LoraBack s_loraBack = LoraBack::NONE;
static void loraAlertBackTick() {
    static AppState prev = AppState::CLEAR;
    const AppState was = prev;
    prev = state;
    if (was == AppState::LORA_CHAT && state == AppState::ALERT) {
        s_loraBack = !s_loraPage ? LoraBack::CHATS : cm0::loraHomeSettingsOpen() ? LoraBack::SETTINGS : LoraBack::PAGE;
        if (s_loraPage) leaveLoraPage();
        fprintf(stderr, "[lora] ALERT over the %s; back there after it\n",
                s_loraBack == LoraBack::PAGE ? "LORA page" : s_loraBack == LoraBack::SETTINGS ? "LORA SETTINGS" : "chats");
        return;
    }
    if (state == AppState::LORA_CHAT) { s_loraBack = LoraBack::NONE; return; }
    // The page's lifetime is the firmware's LORA_CHAT state, as the SENSE
    // page's is SENSING: if the firmware left without the harness' BACK (a
    // celebration, the console), the page must not overdraw what came next.
    if (s_loraPage) leaveLoraPage();
    if (state == AppState::CLEAR && s_loraBack != LoraBack::NONE) {
        const LoraBack to = s_loraBack;
        s_loraBack = LoraBack::NONE;
        if (to == LoraBack::PAGE) enterLoraPage();
        else if (to == LoraBack::SETTINGS) { enterLoraPage(); cm0::loraHomeOpenSettings(false); }
        else { state = AppState::LORA_CHAT; transitionStart = millis(); uiLoraChatInit(*canvas); }
        prev = state;
    }
}
#endif

// ------------------------------------------------------------ the SENSE page
//
// HUMAN SENSING: the AtomS3 coprocessor (sense-s3/) streams the firmware's
// tools/tab5-c6/sense/sense_proto.h line protocol over USB CDC. The feed is
// sense_serial.{h,cpp} (a UI-thread tick, the resyncing splitter, the
// loss/return + reprobe), and the page is harness-owned, exactly like the
// LORA page: it overdraws the firmware every frame (frameFor()), and the
// firmware's state is set to SENSING -- inert in this build (SENSE_CYD_APP
// off) and without a back point, so BACK takes the app home, the LORA
// page's behaviour. h on the home screen or console G opens it;
// LEVEL/ENTER sends RECAL; BACK leaves. The page reads the feed through
// senseScreenState() alone: NoDevice is the FEATURE COMING SOON fallback,
// Lost the waiting page, Live/Stale the instruments -- the upstream
// drawSensingScreen (ui_sensing_cyd.cpp) compressed to 320x170.
// (s_sensePage is defined with the other page flags, above.)

static void small(TFT_eSPI& t, int x, int y, const char* s, uint16_t col) {
    t.setTextFont(1); t.setTextSize(1);
    t.setTextColor(col);
    t.setCursor(x, y);
    t.print(s);
}
// Stale dims everything toward the background (the page's last data).
static uint16_t senseDim(uint16_t c, bool dimmed) {
    return dimmed ? Theme::blend(Theme::BG, c, 140) : c;
}
// The windows' header strip: upstream's osWindow, verbatim.
static void senseWindow(TFT_eSPI& t, int x, int y, int w, int h, const char* name) {
    t.fillRect(x, y, w, h, Theme::BG);
    for (int i = 0; i < w; i++) {
        const int f = i * 512 / w;
        const uint16_t c = f < 256 ? Theme::blend(Theme::PURPLE, Theme::CYAN, (uint16_t)f)
                                   : Theme::blend(Theme::CYAN, Theme::PINK, (uint16_t)(f - 256));
        t.drawFastVLine(x + i, y, 9, Theme::blend(Theme::BG, c, 150));
    }
    small(t, x + 3, y + 1, name, Theme::WHITE);
    t.drawRect(x, y, w, h, Theme::PURPLE);
    t.fillRect(x + w - 8, y + 2, 5, 5, Theme::BG);
    t.drawRect(x + w - 8, y + 2, 5, 5, Theme::WHITE);
}
// The waterfall's colours: BG -> purple -> pink -> pale yellow -> white
// (upstream's ramp, verbatim).
static uint16_t senseRamp(uint8_t v) {
    if (v < 64)  return Theme::blend(Theme::BG, Theme::blend(Theme::BG, Theme::PURPLE, 170), (uint16_t)(v * 4));
    if (v < 128) return Theme::blend(Theme::blend(Theme::BG, Theme::PURPLE, 170), Theme::PINK, (uint16_t)((v - 64) * 4));
    if (v < 192) return Theme::blend(Theme::PINK, Theme::VAPOR_YELLOW, (uint16_t)((v - 128) * 4));
    return Theme::blend(Theme::VAPOR_YELLOW, Theme::WHITE, (uint16_t)((v - 192) * 4));
}

// The page's ring buffers (static, as the contract has them), pushed when a
// newer upMs report arrives: 80 s of (score, state) for the tiles, the last
// 10 s of `live` for the SPECTRUM window.
struct SenseSample { uint8_t score, state; };
static const int SENSE_HIST_MAX = 800;   // 80 s at 10 Hz
static const int SENSE_LIVE_MAX = 100;   // 10 s at 10 Hz
static SenseSample s_senseHist[SENSE_HIST_MAX];
static uint16_t    s_senseLive[SENSE_LIVE_MAX];
static int         s_senseHistN = 0, s_senseHistHead = 0;
static int         s_senseLiveN = 0, s_senseLiveHead = 0;
static uint32_t    s_senseLastUp = 0;
static bool        s_senseHave = false;

static void sensePush() {
    const SenseReport& r = cm0::senseFeedReport();
    if (s_senseHave && r.upMs == s_senseLastUp) return;
    s_senseHave = true;
    s_senseLastUp = r.upMs;
    s_senseHist[s_senseHistHead] = { r.score, r.state };
    s_senseHistHead = (s_senseHistHead + 1) % SENSE_HIST_MAX;
    if (s_senseHistN < SENSE_HIST_MAX) s_senseHistN++;
    s_senseLive[s_senseLiveHead] = r.live;
    s_senseLiveHead = (s_senseLiveHead + 1) % SENSE_LIVE_MAX;
    if (s_senseLiveN < SENSE_LIVE_MAX) s_senseLiveN++;
}

// NOW / FLOOR / PEAK / MARGIN over the last 80 s (upstream's tiles(), the
// same histogram-median FLOOR).
struct SenseTiles { int now, floor, peak, margin; };
static SenseTiles senseTilesData() {
    SenseTiles r = { -1, -1, -1, -1 };
    if (!s_senseHistN) return r;
    const int n = s_senseHistN < SENSE_HIST_MAX ? s_senseHistN : SENSE_HIST_MAX;
    const int start = (s_senseHistHead - n + SENSE_HIST_MAX) % SENSE_HIST_MAX;
    uint16_t hist[34] = { 0 };
    int still = 0;
    for (int i = 0; i < n; i++) {
        const SenseSample& s = s_senseHist[(start + i) % SENSE_HIST_MAX];
        if (s.state >= SENSE_STATE_STILL) {
            if ((int)s.score > r.peak) r.peak = s.score;
            hist[s.score / 3 > 33 ? 33 : s.score / 3]++;
            still++;
        }
    }
    const SenseSample& last = s_senseHist[(start + n - 1) % SENSE_HIST_MAX];
    if (last.state >= SENSE_STATE_STILL) r.now = last.score;
    if (still) { int acc = 0; for (int b = 0; b <= 33; b++) { acc += hist[b]; if (acc * 2 >= still) { r.floor = b * 3 + 1; break; } } }
    if (r.peak >= 0 && r.floor >= 0) r.margin = r.peak - r.floor;
    return r;
}

// The banner's headline, by state (the contract's words; upstream's colours).
struct SenseWord { const char* w; uint16_t c; };
static SenseWord senseWord(const SenseReport& r) {
    switch (r.state) {
        case SENSE_STATE_CAL:      return { "PLEASE STAND BY", Theme::AMBER };
        case SENSE_STATE_LOWDATA:  return { "LOW DATA",        Theme::AMBER };
        case SENSE_STATE_STILL:    return { "CLEAR",           Theme::GREEN };
        case SENSE_STATE_POSSIBLE: return { "POSSIBLE",        Theme::VAPOR_PINK };
        default:                   return { "MOTION",          Theme::PINK };
    }
}
// The page's own eye on the $T slots: the feed's per-slot lastAtMs is inside
// sense_serial.o, so the page stamps a slot when it first sees it or when
// the slot's value changes, and dims it once SENSE_STALE_MS have passed
// without a change (a live slot's line arrives once a second and moves at
// least its rssi or rate).
static SenseTarget s_slotLast[4];
static bool        s_slotHave[4] = { false, false, false, false };
static uint32_t    s_slotSeen[4] = { 0, 0, 0, 0 };

// The title row: the name, the LIVE/STALE dot, and the readings a second.
static void senseTitle(TFT_eSPI& t, uint32_t now, const SenseReport& r, bool stale) {
    t.fillRect(0, 0, t.width(), 13, Theme::TASKBAR);
    small(t, 4, 3, "HUMAN SENSING", Theme::WHITE);
    const int dotX = 4 + (int)t.textWidth("HUMAN SENSING") + 6;
    const uint16_t col = stale ? Theme::AMBER : Theme::GREEN;
    t.fillCircle(dotX, 7, 3, (stale || (now % 1000) < 600) ? col
                 : Theme::blend(Theme::BG, col, 160));
    small(t, dotX + 7, 3, stale ? "STALE" : "LIVE", col);
    char rd[32];
    snprintf(rd, sizeof rd, "ch%u %uG %u/s %ddBm",
             (unsigned)r.chan, (unsigned)r.band, (unsigned)r.rate, (int)r.rssi);
    small(t, t.width() - 4 - (int)t.textWidth(rd), 3, rd, Theme::CYAN);
}

// The motion model's MOTION threshold (upstream's ui_sensing_cyd.cpp).
static const int MOTION_LINE_28 = 28;

// The MOTION window: the last 30 s of the score, the marching MOTION line,
// and the four $T mini bars (upstream's strip, compressed to one row).
static void senseMotion(TFT_eSPI& t, uint32_t now, bool dimmed) {
    const int wx = 2, wy = 14, ww = 316, wh = 44;
    senseWindow(t, wx, wy, ww, wh, "MOTION.EXE  30 s");
    const int ix = wx + 1, iw = ww - 2, iy = wy + 10, ih = wh - 11;
    auto yAt = [ih, iy](int sc) { return iy + ih - 1 - sc * (ih - 2) / 100; };
    const int n = s_senseHistN < 300 ? s_senseHistN : 300;
    const int start = (s_senseHistHead - s_senseHistN + SENSE_HIST_MAX) % SENSE_HIST_MAX;
    for (int i = 0; i < n; i++) {
        const SenseSample& s = s_senseHist[(start + s_senseHistN - n + i) % SENSE_HIST_MAX];
        const int x = ix + iw - n + i, y = yAt(s.score);
        const uint16_t base = s.state == SENSE_STATE_MOTION ? Theme::VAPOR_PINK : Theme::VAPOR_BLUE;
        t.drawFastVLine(x, y + 1, (iy + ih - 2) - y, senseDim(Theme::blend(Theme::BG, base, 45), dimmed));
    }
    int lpx = -1, lpy = 0;   // the trace, every second sample (upstream's polyline)
    for (int i = 0; i < n; i += 2) {
        const SenseSample& s = s_senseHist[(start + s_senseHistN - n + i) % SENSE_HIST_MAX];
        const int x = ix + iw - n + i, y = yAt(s.score);
        if (lpx >= 0) t.drawLine(lpx, lpy, x, y, senseDim(Theme::CYAN, dimmed));
        lpx = x; lpy = y;
    }
    if (lpx >= 0) {
        t.fillCircle(lpx, lpy, 2, senseDim(Theme::CYAN, dimmed));
        t.fillRect(lpx - 1, lpy - 1, 2, 2, Theme::WHITE);
    }
    const int ty = yAt(MOTION_LINE_28);
    const int off = (int)((now / 70) % 7);   // the threshold marches, as upstream's does
    for (int x = ix + off; x < wx + ww - 1; x += 7)
        t.drawFastHLine(x, ty, 3, senseDim(Theme::AMBER, dimmed));
    small(t, wx + 5, ty - 9, "MOTION", senseDim(Theme::AMBER, dimmed));
    // The four $T mini bars, inside the window's right edge (dimmed while
    // the slot is stale; unseen slots stay an empty outline).
    const int bx0 = wx + ww - 34, by0 = wy + 12;
    t.fillRect(bx0 - 1, by0 - 1, 34, 24, Theme::BG);
    t.drawRect(bx0 - 1, by0 - 1, 34, 24, Theme::blend(Theme::BG, Theme::PURPLE, 120));
    for (int idx = 0; idx < 4; idx++) {
        SenseTarget tg;
        const bool have = cm0::senseFeedTarget((uint8_t)idx, tg);
        const bool fresh = have && (
            (s_slotHave[idx] && (now - s_slotSeen[idx]) < SENSE_STALE_MS) ||
            (!s_slotHave[idx]) ||
            (tg.idx != s_slotLast[idx].idx || tg.tag != s_slotLast[idx].tag ||
             tg.rssi != s_slotLast[idx].rssi || tg.rate != s_slotLast[idx].rate ||
             tg.score != s_slotLast[idx].score || tg.cal != s_slotLast[idx].cal ||
             tg.rel != s_slotLast[idx].rel));
        if (have) { s_slotLast[idx] = tg; s_slotHave[idx] = true; s_slotSeen[idx] = fresh ? now : s_slotSeen[idx]; }
        const int x = bx0 + idx * 8;
        const int hgt = have ? (int)tg.score * 15 / 100 : 0;
        t.fillRect(x, by0 + 15, 5, 1, Theme::blend(Theme::BG, Theme::WHITE, 80));
        if (hgt) {
            const uint16_t col = fresh ? Theme::CYAN : Theme::blend(Theme::BG, Theme::CYAN, 90);
            t.fillRect(x, by0 + 15 - hgt, 5, hgt, senseDim(col, dimmed));
        }
        const char* slotName = "0123" + idx;
        small(t, x, by0 + 17, slotName, Theme::blend(Theme::BG, Theme::WHITE, 120));
    }
}

// The SPECTRUM window: the last 10 s of `live`, one column a sample
// (upstream's waterfall, compressed to a single scrolling trace).
static void senseSpectrum(TFT_eSPI& t, bool dimmed) {
    const int wx = 2, wy = 59, ww = 106, wh = 40;
    senseWindow(t, wx, wy, ww, wh, "SPECTRUM.EXE");
    const int ix = wx + 1, iw = ww - 2, iy = wy + 10, ih = wh - 11;
    const int n = s_senseLiveN < SENSE_LIVE_MAX ? s_senseLiveN : SENSE_LIVE_MAX;
    const int start = (s_senseLiveHead - s_senseLiveN + SENSE_LIVE_MAX) % SENSE_LIVE_MAX;
    for (int i = 0; i < n; i++) {
        const uint16_t live = s_senseLive[(start + s_senseLiveN - n + i) % SENSE_LIVE_MAX];
        const int hgt = live * (ih - 2) / 1000;
        if (!hgt) continue;
        const int x = ix + iw - n + i;
        t.fillRect(x, iy + ih - 1 - hgt, 1, hgt, senseDim(senseRamp((uint8_t)(live * 255 / 1000)), dimmed));
    }
}

// The tiles row: NOW / FLOOR / PEAK / MARGIN over the last 80 s
// (upstream's tileRow, four across).
static void senseTiles(TFT_eSPI& t, uint32_t now, bool dimmed, const SenseReport& r) {
    const SenseTiles n = senseTilesData();
    static const char* const KEYS[4] = { "NOW", "FLOOR", "PEAK", "MARGIN" };
    const int vals[4] = { n.now, n.floor, n.peak, n.margin };
    const uint16_t dimW = Theme::blend(Theme::BG, Theme::WHITE, 150);
    const uint16_t mcol = n.margin < 0 ? dimW
                       : (n.margin >= 30 ? Theme::GREEN : (n.margin >= 12 ? Theme::AMBER : Theme::RED));
    const uint16_t wc = senseWord(r).c;
    const uint16_t nowc = cm0::senseFeedFresh(now) ? (wc == Theme::GREEN ? Theme::WHITE : wc) : Theme::WHITE;
    const uint16_t colz[4] = { nowc, dimW, Theme::AMBER, mcol };
    const uint16_t fill = Theme::blend(Theme::BG, Theme::VAPOR_BLUE, 26);
    const uint16_t edge = Theme::blend(Theme::BG, Theme::VAPOR_BLUE, 70);
    for (int i = 0; i < 4; i++) {
        const int x = 112 + i * 52, y = 59;
        t.fillRect(x, y, 49, 40, fill);
        t.drawRect(x, y, 49, 40, edge);
        char v[16];
        if (vals[i] < 0) snprintf(v, sizeof v, "--");
        else if (i == 3) snprintf(v, sizeof v, "%+d", vals[i]);
        else snprintf(v, sizeof v, "%d", vals[i]);
        small(t, x + (49 - (int)t.textWidth(KEYS[i])) / 2, y + 10, KEYS[i],
              Theme::blend(Theme::BG, Theme::WHITE, 200));
        small(t, x + (49 - (int)t.textWidth(v)) / 2, y + 22, v, senseDim(colz[i], dimmed));
    }
}

// The headline banner: the state word in Bangers, the score beside it
// (and the calibration while it runs) (upstream's banner, compressed).
static void senseBanner(TFT_eSPI& t, const SenseReport& r, bool dimmed) {
    const int bx = 2, by = 100, bw = 316, bh = 42;
    const SenseWord w = senseWord(r);
    const uint16_t base = Theme::blend(Theme::BG, w.c, 30);
    t.fillRect(bx, by, bw, bh, base);
    for (int y = by + 3; y < by + bh - 3; y += 3)   // scanlines through the band
        t.drawFastHLine(bx + 2, y, bw - 4, Theme::blend(Theme::BG, w.c, 18));
    t.drawRect(bx, by, bw, bh, w.c);
    t.drawRect(bx + 1, by + 1, bw - 2, bh - 2, w.c);
    const Theme::BangersSize bs = Theme::bangersTextWidth(w.w, Theme::BangersSize::MD) <= bw - 120
                                  ? Theme::BangersSize::MD : Theme::BangersSize::SM;
    const int hw = Theme::bangersTextWidth(w.w, bs);
    const int hy = by + (bh - (bs == Theme::BangersSize::MD ? 27 : 20)) / 2;
    Theme::drawBangersOutline(t, bx + 7, hy, w.w, Theme::BLACK, bs, 2);
    Theme::drawBangersText(t, bx + 7, hy, w.w, senseDim(w.c, dimmed), bs);
    char sub[32];
    if (r.state == SENSE_STATE_CAL)
        snprintf(sub, sizeof sub, "score %u  cal %u%%", (unsigned)r.score, (unsigned)r.cal);
    else
        snprintf(sub, sizeof sub, "score %u", (unsigned)r.score);
    const int sx = bx + 7 + hw + 14;
    if (sx + (int)strlen(sub) * 6 <= bx + bw - 4)
        small(t, sx, by + bh / 2 - 4, sub, senseDim(Theme::CYAN, dimmed));
}

// The fallback pages, centred (the FEATURE COMING SOON look from
// coming_soon.cpp, drawn as a page; the hint line names the fix).
static void senseCenterWord(TFT_eSPI& t, int y, const char* s, uint16_t col) {
    const int w = Theme::bangersTextWidth(s, Theme::BangersSize::MD);
    const int x = (t.width() - w) / 2 > 2 ? (t.width() - w) / 2 : 2;
    Theme::drawBangersOutline(t, x, y, s, Theme::BLACK, Theme::BangersSize::MD, 2);
    Theme::drawBangersText(t, x, y, s, col, Theme::BangersSize::MD);
}
static void senseFallbackLine(TFT_eSPI& t, int y, const char* s, uint16_t col) {
    small(t, (t.width() - (int)t.textWidth(s)) / 2, y, s, col);
}
static void senseNoDevice(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    senseFallbackLine(t, 56, "HUMAN SENSING", Theme::blend(Theme::BG, Theme::WHITE, 140));
    senseCenterWord(t, 70, "FEATURE COMING SOON", Theme::AMBER);
    senseFallbackLine(t, 112, "plug in the AtomS3  (SQUACH_SENSE_DEV)",
                      Theme::blend(Theme::BG, Theme::WHITE, 120));
    senseFallbackLine(t, 152, "BACK: LEAVE", Theme::blend(Theme::BG, Theme::WHITE, 120));
}
static void senseLost(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    senseFallbackLine(t, 56, "HUMAN SENSING", Theme::blend(Theme::BG, Theme::WHITE, 140));
    senseCenterWord(t, 70, "DEVICE LOST", Theme::AMBER);
    senseFallbackLine(t, 112, "waiting for the AtomS3 ...",
                      Theme::blend(Theme::BG, Theme::WHITE, 120));
    senseFallbackLine(t, 152, "BACK: LEAVE", Theme::blend(Theme::BG, Theme::WHITE, 120));
}

static void drawSensePage(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    // The page's clock is the feed's own: the tick stamps everything it
    // exposes with millis(), and on live hardware that is a different clock
    // than the front end's (monoMs, since boot) -- the caller's `now` made
    // every feed-relative age enormous, so a streaming radio drew DEVICE
    // LOST. In virtual time the two coincide, which is why the selftest
    // never saw it.
    const uint32_t now = millis();
    const cm0::SenseScreenState sc = cm0::senseScreenState(now);
    if (sc == cm0::SenseScreenState::NoDevice) { senseNoDevice(t); return; }
    if (sc == cm0::SenseScreenState::Lost) { senseLost(t); return; }
    const SenseReport& r = cm0::senseFeedReport();
    sensePush();
    const bool dimmed = sc == cm0::SenseScreenState::Stale;
    senseTitle(t, now, r, dimmed);
    senseMotion(t, now, dimmed);
    senseSpectrum(t, dimmed);
    senseTiles(t, now, dimmed, r);
    senseBanner(t, r, dimmed);
    senseFallbackLine(t, 152, "PRESS: RECAL   BACK: LEAVE",
                      Theme::blend(Theme::BG, Theme::WHITE, 120));
}

// Declared in sense_serial.h: the selftest and the --shot path share these
// entry points; they own the page's key state. The firmware's state is set
// to SENSING -- inert in this build (SENSE_CYD_APP off) and without a back
// point, so BACK takes the app home, the LORA page's behaviour.
namespace cm0 {
void sensePageEnter() {
    s_sensePage = true;
    state = AppState::SENSING;
    transitionStart = millis();
}
void sensePageLeave() {
    s_sensePage = false;
    s_senseFromSettings = false;
}
bool sensePageUp() {
    return s_sensePage;
}
void sensePageBack() {
    const bool toSettings = s_senseFromSettings;
    sensePageLeave();
    if (toSettings) ::cm0EnterSettings();   // patched main.cpp
    else simCardKey(3, true);   // the firmware's BACK: no back point, so home
}
}   // namespace cm0

// SETTINGS' HUMAN SENSING row (patched main.cpp, see Makefile): the page,
// with BACK leading back to SETTINGS.
void cm0SenseFromSettings() {
    cm0::sensePageEnter();
    s_senseFromSettings = true;
    fprintf(stderr, "[sense] opened from SETTINGS\n");
}

static void hotkeyLetter(char c) {
#if SQUACH_LORA
    if (c == 'r' && state == AppState::CLEAR) { enterLoraPage(); return; }
#endif
    if (c == 'h') {   // HUMAN SENSING (the console's G is the QA path, dispatchLine)
        if (state == AppState::CLEAR) cm0::sensePageEnter();
        else fprintf(stderr, "[sense] h ignored: not on the home screen\n");
        return;
    }
    typeChar(c);
}

// The card keys, from either front end. ESC also arms the long-press exit.
enum class CardKey { NONE, LEVEL, NEXT, PREV, BACK };

static void cardKeyEvent(CardKey k, bool isEsc, bool down, uint32_t nowMs) {
    if (isEsc) s_escDownAt = down ? (nowMs ? nowMs : 1) : 0;
#if SQUACH_LORA
    if (s_loraPage && down) {
        // The page owns the nav keys while it is up. BACK closes it (the
        // firmware's own back transition then runs, exactly as it does
        // for the chat page).
        if (k == CardKey::BACK) {
            if (cm0::loraHomeBack(nowMs)) return;   // LORA SETTINGS: up a level, not home
            pageBackHome();
            return;
        }
        // The keyboards' keys arrive by direction (loraPageKey, below);
        // what still comes here is the card-key path (the dev console).
        const LmKey lk = k == CardKey::LEVEL ? LmKey::Enter : k == CardKey::NEXT ? LmKey::Tab : k == CardKey::PREV ? LmKey::Up : LmKey::None;
        if (lk != LmKey::None && cm0::loraHomeKey(lk, nowMs)) pageBackHome();
        return;
    }
#endif
    if (s_sensePage && down) {
        // The page owns the nav keys while it is up. BACK closes it (the
        // firmware's own back transition then runs, exactly as it does
        // for the LORA page).
        if (k == CardKey::BACK) { cm0::sensePageBack(); return; }
        // LEVEL/ENTER sends RECAL, the upstream's non-touch action.
        if (k == CardKey::LEVEL) {
            cm0::senseFeedSend("cal\n");
            fprintf(stderr, "[sense] recal sent\n");
        }
        return;   // NEXT/PREV go nowhere while the page is up
    }
    switch (k) {
        case CardKey::LEVEL: simCardKey(0, down); break;   // a state: down and up
        case CardKey::NEXT:  if (down) simCardKey(1, true); break;
        case CardKey::PREV:  if (down) simCardKey(2, true); break;
        case CardKey::BACK:  if (down) simCardKey(3, true); break;
        default: break;
    }
}

#if SQUACH_LORA
// The LORA page's keys, by direction: the card keys fold Down/Right/TAB into
// one NEXT, and the page's cursor needs them apart. ESC is not here: it goes
// the card-key way, which also arms the long-press exit.
static bool loraPageKey(LmKey k, bool down, uint32_t nowMs) {
    if (!s_loraPage || k == LmKey::None) return false;
    if (down && cm0::loraHomeKey(k, nowMs)) pageBackHome();
    return true;
}
static LmKey pageKeyEvdev(uint16_t c) {
    switch (c) {
        case KEY_ENTER: case KEY_KPENTER: case KEY_SPACE: return LmKey::Enter;
        case KEY_UP: return LmKey::Up;       case KEY_DOWN:  return LmKey::Down;
        case KEY_LEFT: return LmKey::Left;   case KEY_RIGHT: return LmKey::Right;
        case KEY_TAB: return LmKey::Tab;
        case KEY_BACKSPACE: case KEY_DELETE: return LmKey::Back;
        default: return LmKey::None;
    }
}
static LmKey pageKeySdl(SDL_Keycode c) {
    switch (c) {
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: return LmKey::Enter;
        case SDLK_UP: return LmKey::Up;       case SDLK_DOWN:  return LmKey::Down;
        case SDLK_LEFT: return LmKey::Left;   case SDLK_RIGHT: return LmKey::Right;
        case SDLK_TAB: return LmKey::Tab;
        case SDLK_BACKSPACE: case SDLK_DELETE: return LmKey::Back;
        default: return LmKey::None;
    }
}
#endif

static CardKey fromSdl(SDL_Keycode s) {
    switch (s) {
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: return CardKey::LEVEL;
        case SDLK_DOWN: case SDLK_RIGHT: case SDLK_TAB:        return CardKey::NEXT;
        case SDLK_UP: case SDLK_LEFT:                          return CardKey::PREV;
        case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_DELETE: return CardKey::BACK;
        default: return CardKey::NONE;
    }
}

// ---- typing --------------------------------------------------------------
// The firmware's text screens -- the squad name and messages (PHONE), a WiFi
// password, the PIN and the lock screen -- take characters from the
// Cardputer ADV's keyboard on CARDPUTER_ADV builds, and switch the cursor
// off while they are up (main.cpp, cardTyping()). simCardKey() has no way to
// carry a character, so the harness feeds the firmware's own typed-character
// channel instead: g_devType, read one character a loop by devKeysMerge()
// (compiled in by -DSQW_DEVTOOLS=1, see the Makefile). On a text screen the
// character is typed; anywhere else a letter is the screen's hotkey (on the
// home screen: S scan, L log, D desk, B background), as on the real keyboard.
extern char g_devType[48];
extern volatile uint8_t g_devTypeAt, g_devTypeN;

// The firmware's cardTyping(), which is static in main.cpp: kept in step with
// it by hand (the list has not changed since v1.43).
static bool typingScreen() {
    return state == AppState::WIFI_PASS || state == AppState::PIN_ENTRY ||
           state == AppState::LOCKED || state == AppState::PHONE;
}

static void typeChar(char c) {
    // devKeysMerge() reads '~' as ENTER and '^' as DEL (its console encoding),
    // so those two cannot be typed literally; ENTER and DEL go as '\n' / '\b'.
    if (c == '~' || c == '^') return;
    if (g_devTypeAt >= g_devTypeN) { g_devTypeAt = 0; g_devTypeN = 0; }   // all read: reuse
    if (g_devTypeN < sizeof g_devType) g_devType[g_devTypeN++] = c;
}

static CardKey fromEvdev(uint16_t c) {
    switch (c) {
        case KEY_ENTER: case KEY_KPENTER: case KEY_SPACE: return CardKey::LEVEL;
        case KEY_DOWN: case KEY_RIGHT: case KEY_TAB:      return CardKey::NEXT;
        case KEY_UP: case KEY_LEFT:                       return CardKey::PREV;
        case KEY_ESC: case KEY_BACKSPACE: case KEY_DELETE: return CardKey::BACK;
        default: return CardKey::NONE;
    }
}

// One key from the device keyboard (--fb). SHIFT is tracked by the caller.
static void evdevKey(uint16_t code, bool down, bool shift, uint32_t nowMs) {
    if (code == KEY_ESC) { cardKeyEvent(CardKey::BACK, true, down, nowMs); return; }
    // ENTER/SPACE press the firmware's cursor as a held state (simCardKey 0),
    // so its key-up must always reach the firmware -- whatever screen the
    // key-down opened. A press that opened a typing screen (the squad menu's
    // NAME row -> the payphone) or the LORA page used to lose its release
    // there: the firmware read a finger held on the screen, so every BACK tap
    // after it was no new touch and did nothing (2026-11-29).
    if (!down && fromEvdev(code) == CardKey::LEVEL) { simCardKey(0, false); return; }
#if SQUACH_LORA
    if (s_loraPage && down) {
        // The page is the compose box first: typed text and its editing keys
        // go straight to it, not to the firmware's dev console.
        if (cm0::loraHomeComposing()) {
            if (code == KEY_ENTER || code == KEY_KPENTER) { cm0::loraHomeChar('\n', nowMs); return; }
            if (code == KEY_BACKSPACE || code == KEY_DELETE) { cm0::loraHomeChar('\b', nowMs); return; }
        }
        if (const char c = cm0::evdevChar(code, shift)) {
            if (c >= ' ' && c <= '~') { cm0::loraHomeChar(c, nowMs); return; }
        }
    }
    if (loraPageKey(pageKeyEvdev(code), down, nowMs)) return;
#endif
    if (typingScreen()) {
        if (code == KEY_UP || code == KEY_DOWN || code == KEY_LEFT || code == KEY_RIGHT) {
            cardKeyEvent(fromEvdev(code), false, down, nowMs);   // arrows still move
            return;
        }
        if (!down) return;
        if (code == KEY_ENTER || code == KEY_KPENTER)      typeChar('\n');
        else if (code == KEY_BACKSPACE || code == KEY_DELETE) typeChar('\b');
        else if (code == KEY_TAB)                          typeChar('\t');   // SHOW/HIDE a password
        else if (const char c = cm0::evdevChar(code, shift)) typeChar(c);
        return;
    }
    if (down && !shift) {
        const char c = cm0::evdevChar(code, false);
#if SQUACH_LORA
        if (c >= 'a' && c <= 'z' && !s_loraPage && !s_sensePage) { hotkeyLetter(c); return; }   // a hotkey
#else
        if (c >= 'a' && c <= 'z') { hotkeyLetter(c); return; }   // a hotkey
#endif
    }
    cardKeyEvent(fromEvdev(code), false, down, nowMs);
}

// For the selftest: one device-keyboard event, as runFb() delivers it.
void cm0TestEvdevKey(uint16_t code, bool down) { evdevKey(code, down, false, 0); }

static uint32_t monoMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

// Started from the launcher, stderr is a socket nobody reads. Then the log
// goes to ~/.local/state/squachwatch/squachd.log (the previous run kept as
// squachd.prev.log), created like every other file of the user's: through
// a no-follow directory descriptor, owned by them (user_fs.h).
static void logToFileIfNoTerminal() {
    if (isatty(STDERR_FILENO)) return;
    const cm0::UserIds& u = cm0::invokingUser();
    if (u.home.empty()) return;
    const std::string dir = u.home + "/.local/state/squachwatch";
    if (!cm0::makeUserDirs(dir)) return;
    const int dfd = open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dfd < 0) return;
    struct stat st;
    if (fstat(dfd, &st) != 0 || st.st_uid != u.uid || (st.st_mode & 022)) { close(dfd); return; }
    (void)renameat(dfd, "squachd.log", dfd, "squachd.prev.log");
    const int fd = openat(dfd, "squachd.log", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    close(dfd);
    if (fd < 0) return;
    if (u.sudo) (void)fchown(fd, u.uid, u.gid);
    dup2(fd, STDERR_FILENO);
    dup2(fd, STDOUT_FILENO);
    close(fd);
    setvbuf(stderr, nullptr, _IONBF, 0);
    setvbuf(stdout, nullptr, _IOLBF, 0);
}

// Everything a live run needs before the first loop(), in the order the
// privileges require: the radios and every device node first (root under
// sudo, or the user's groups), then this thread's file access becomes the
// user's, then the firmware boots.
static bool startLive(bool fb) {
    SimClock::virtualTime = false;   // real time: the harness paces loop()
    TFT_eSPI::rotates = getenv("SQUACHSIM_ROTATE") != nullptr;
    usePanelGeometry();
    // Settings survive a restart (the live app only: --shot and --selftest
    // stay in memory). Before setup(): namespaces load at begin().
    {
        const std::string pd = cm0::prefsDefaultDir();
        cm0::prefsSetDir(pd);
        fprintf(stderr, "[prefs] %s\n", pd.empty() ? "not saved: no home directory" : pd.c_str());
    }
    // The "SD card": a folder (the CM0's card is its root fs). SdLog goes
    // through the SD class; the wardrive CSV through the firmware's own
    // non-ESP32 branch, which reads $SQUACHSIM_SD -- same folder.
    {
        const std::string sd = cm0::sdDefaultRoot();
        cm0::sdSetRoot(sd);
        if (!sd.empty()) setenv("SQUACHSIM_SD", sd.c_str(), 1);
        else unsetenv("SQUACHSIM_SD");
    }
    // The panel and keyboard (root:video / root:input) before the fs switch.
    if (fb && !cm0::fbIoOpen()) return false;
    // The backlight (root:video), for auto-dim while we are in front -- the
    // launcher pauses its own screen-off for us (dimmer.h). --fb only: in a
    // terminal run the launcher's screensaver still owns the panel.
    if (fb) cm0::dimmerOpen(monoMs());
    cm0::wifiMonStart();   // false = no adapter: the stub radio, as Phase 1
    // The GPS UART (root:dialout): opened before the fs switch below, held
    // for the run (gps_serial.h).
    cm0::gpsSerialPreopen();
    // The HUMAN SENSING radio (root:plugdev): same preopen shape
    // (sense_serial.h); no device now = the feed keeps probing on SENSE_REPROBE_MS.
    cm0::senseFeedPreopen();
    // Radios up (they needed root); from here this thread's file access is
    // the user's own -- the firmware's fopen()s included (user_fs.h).
    cm0::useUserFsIds();
    setup();
    uiClearSetBatterySource(cm0::batteryState);   // the lava lamp (battery.h)
    // The speaker: since v1.43 setup() itself calls Sound::begin() on
    // CARDPUTER_ADV builds ("the ES8311 is on the keyboard's bus"), which
    // this one is -- so the harness no longer does (a second begin() would
    // start a second sound task). A missing or busy card is the firmware's
    // own "no speaker" state: present() false, everything silent.
    // The firmware's row gate (ui_settings.cpp) treats every non-ESP32
    // build as an emulator and shows the SOUND/VOLUME rows only when this
    // environment asks for them. The CM0 is not the emulator: when the
    // card actually came up, the rows belong on the settings screen.
    if (Sound::present()) setenv("SQUACHSIM_SPEAKER", "1", 1);
    return true;
}

static void stopLive() {
    cm0::bleScanShutdown();   // app, not kiosk: LE scan + adverts off
    cm0::wifiMonStop();       // ... and the adapter goes back to rest
    cm0::shakeClose();        // the IMU reader thread (shake_iio.h)
    cm0::senseFeedClose();    // the radio's port (sense_serial.h)
    cm0::audioKeepAwake(false);   // the codec may sleep again
    fprintf(stderr, "[prefs] %lu saves this run\n", cm0::prefsSaveCount());
}

// After each live loop():
//  - a coming-soon toast raised from SETTINGS (coming_soon.h): the firmware
//    never draws a toast over the menu, so close it -- BACK, as the ESC key
//    sends it, again while still in SETTINGS (a sub-page's BACK lands on the
//    main list first), at most four, 300 ms apart (a BACK is a 120 ms tap).
//  - the codec held awake while SOUND is on (i2s_alsa.h, audioKeepAwake).
//  - every alert the firmware raises, in the log, with whether the device
//    is new to the log (the only kind the firmware beeps for) or back in
//    range (silent by its design) -- the other half of sound_log.cpp.
static void afterStep(uint32_t now) {
    static uint8_t  leaveTries = 0;
    static uint32_t leaveAt = 0;
    if (cm0TakeLeaveSettings()) { leaveTries = 4; leaveAt = now - 1000; }
    if (leaveTries) {
        if (state != AppState::SETTINGS) {
            leaveTries = 0;
        } else if ((int32_t)(now - leaveAt) >= 300) {
            simCardKey(3, true);
            leaveAt = now;
            leaveTries--;
        }
    }

    // The codec held awake only while sound can play (i2s_alsa.h): SOUND is
    // ALERTS or ALL and the speaker came up. Cheap when nothing changes.
    cm0::audioKeepAwake(Sound::present() && Settings::soundMode() != 0);

    static AppState prev = state;
    if (state != prev) {
        fprintf(stderr, "[state] %u -> %u\n", (unsigned)prev, (unsigned)state);
        if (state == AppState::ALERT || state == AppState::WATCH_ALERT) {
            // POWER SAVER > WAKE ON ALERT (upstream's setting, default ON):
            // an alert lights a screen this harness dimmed, or one the
            // system's zeropowerd blanked (it does not blank it again; the
            // battery saver brings the audio back when the backlight comes
            // on -- measured on the device, 2026-11-30).
            if (Settings::wakeOnAlert() && cm0::dimmerWake(monoMs()))
                fprintf(stderr, "[dim] alert: screen woken (WAKE ON ALERT)\n");
            const Detection* d = engine.latest();
            fprintf(stderr, "[alert] %s: %s%s%s %ddBm (%s)\n",
                    state == AppState::WATCH_ALERT ? "WATCH" : "ALERT",
                    d ? detectionTypeName(d->type) : "?", d && d->name[0] ? " " : "",
                    d ? d->name : "", d ? (int)d->rssi : 0,
                    engine.latestIsNew() ? "new to the log: beeps" : "back in range: silent by design");
        }
        prev = state;
    }
}

// One tick of the shared cadence: console lines, the ESC exit, a loop()
// when due. Returns true when a loop() ran (a new frame).
static bool tickLive(uint32_t now, uint32_t& next, bool& quit) {
    char line[128];
    bool ran = false;
    while (!quit && readLineNonblock(line, sizeof line)) {
        dispatchLine(line, quit);
        ran = true;
    }
    if (s_escDownAt && (int32_t)(now - s_escDownAt) >= (int32_t)ESC_EXIT_MS) {
        fprintf(stderr, "[cm0] ESC held %u ms: exiting\n", now - s_escDownAt);
        quit = true;
    }
    if (s_levelHeld) {
        if (!s_levelArmed) { s_levelUntil = now + s_levelMs; s_levelArmed = true; }
        if ((int32_t)(now - s_levelUntil) >= 0) {
            simCardKey(0, false);
            s_levelHeld = s_levelArmed = false;
        }
    }
    if ((int32_t)(now - next) >= 0) {
        step();
        afterStep(now);
        ran = true;
        next = now + STEP_MS;
    }
    return ran;
}

static int runSdl() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (!startLive(false)) { SDL_Quit(); return 1; }

    const int w = tft.width(), h = tft.height();
    // SQUACH_SCALE=N (1..8) opens the window N times larger, with a title bar
    // so it can be moved and resized; the picture keeps its aspect and its
    // pixels (nearest-neighbour). Unset or 1: the borderless 320x170 window.
    // Read even with capabilities: it names no device or path.
    const char* sc = getenv("SQUACH_SCALE");
    const int scale = (sc && atoi(sc) >= 1 && atoi(sc) <= 8) ? atoi(sc) : 1;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_Window* win = SDL_CreateWindow(
        "SquachWatch", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        w * scale, h * scale,
        (scale > 1 ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_BORDERLESS) | SDL_WINDOW_SHOWN);
    SDL_Renderer* ren = nullptr;
    SDL_Texture* tex = nullptr;
    if (win) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (ren) SDL_RenderSetLogicalSize(ren, w, h);   // letterbox, not stretch, on resize
    if (ren) tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!win || !ren || !tex) {
        fprintf(stderr, "SDL window: %s\n", SDL_GetError());
        if (tex) SDL_DestroyTexture(tex);
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        stopLive();
        SDL_Quit();
        return 1;
    }
    SDL_StartTextInput();   // characters for the text screens (SDL_TEXTINPUT)

    step();   // the first frame, immediately
    bool dirty = true;
    uint32_t next = SDL_GetTicks() + STEP_MS;
    bool quit = false;
    while (!quit) {
        // Sleep until the next tick, waking early for input.
        const uint32_t before = SDL_GetTicks();
        const int wait = (int32_t)(next - before) > 0 ? (int)(next - before) : 0;
        SDL_Event ev;
        if (SDL_WaitEventTimeout(&ev, wait)) {
            do {
                if (ev.type == SDL_QUIT) quit = true;
                else if (ev.type == SDL_TEXTINPUT) {
                    // Characters (with SHIFT and the desktop's layout applied):
                    // typed on a text screen, a hotkey letter anywhere else --
                    // or into the LORA page's compose box while it is up.
                    for (const char* t = ev.text.text; *t; t++) {
                        const char c = *t;
                        if (c < ' ' || c > '~') continue;
#if SQUACH_LORA
                        if (s_loraPage) { cm0::loraHomeChar(c, SDL_GetTicks()); continue; }
#endif
                        if (typingScreen()) typeChar(c);
                        else if (c >= 'a' && c <= 'z' && !s_sensePage) hotkeyLetter(c);
                    }
                    dirty = true;
                }
                else if ((ev.type == SDL_KEYDOWN && !ev.key.repeat) || ev.type == SDL_KEYUP) {
                    const SDL_Keycode sym = ev.key.keysym.sym;
                    const bool down = ev.type == SDL_KEYDOWN;
                    // The cursor press is a held state: its key-up always
                    // reaches the firmware (see evdevKey).
                    if (!down && fromSdl(sym) == CardKey::LEVEL) { simCardKey(0, false); dirty = true; continue; }
#if SQUACH_LORA
                    if (s_loraPage && down && cm0::loraHomeComposing() &&
                        (sym == SDLK_RETURN || sym == SDLK_KP_ENTER || sym == SDLK_BACKSPACE || sym == SDLK_DELETE)) {
                        cm0::loraHomeChar((sym == SDLK_BACKSPACE || sym == SDLK_DELETE) ? '\b' : '\n', SDL_GetTicks());
                        dirty = true; continue;
                    }
                    if (loraPageKey(pageKeySdl(sym), down, SDL_GetTicks())) { dirty = true; continue; }
#endif
                    if (typingScreen() && sym != SDLK_ESCAPE && sym != SDLK_UP && sym != SDLK_DOWN &&
                        sym != SDLK_LEFT && sym != SDLK_RIGHT) {
                        // The text arrives as SDL_TEXTINPUT; only the editing keys here.
                        if (down && (sym == SDLK_RETURN || sym == SDLK_KP_ENTER)) typeChar('\n');
                        else if (down && (sym == SDLK_BACKSPACE || sym == SDLK_DELETE)) typeChar('\b');
                        else if (down && sym == SDLK_TAB) typeChar('\t');
                    } else {
                        cardKeyEvent(fromSdl(sym), sym == SDLK_ESCAPE, down, SDL_GetTicks());
                    }
                    dirty = true;   // the exit modal may open or close
                }
                else if (ev.type == SDL_WINDOWEVENT) dirty = true;   // exposed/resized
            } while (SDL_PollEvent(&ev));
        }
        if (tickLive(SDL_GetTicks(), next, quit)) dirty = true;
        if (dirty) {
            renderFrame(ren, tex, frameFor(SDL_GetTicks()));
            dirty = false;
        }
    }

    stopLive();
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

static int runFb() {
    if (!startLive(true)) return 1;
    step();
    cm0::fbPush(frameFor(monoMs()), tft.width(), tft.height());
    uint32_t next = monoMs() + STEP_MS;
    bool quit = false;
    std::vector<cm0::KeyEvent> keys;
    while (!quit) {
        const uint32_t before = monoMs();
        const int wait = (int32_t)(next - before) > 0 ? (int)(next - before) : 0;
        struct pollfd pfd = { cm0::kbdFd(), POLLIN, 0 };
        if (poll(&pfd, 1, wait) > 0 && (pfd.revents & POLLIN)) {
            keys.clear();
            cm0::kbdRead(keys);
            const uint32_t now = monoMs();
            static bool shift = false;
            for (const cm0::KeyEvent& k : keys) {
                if (k.code == KEY_LEFTSHIFT || k.code == KEY_RIGHTSHIFT) { shift = k.down; continue; }
                if (cm0::dimmerKey(k.code, k.down, now)) continue;   // woke the panel: nothing else
                if (!k.repeat) evdevKey(k.code, k.down, shift, now);
            }
            cm0::fbPush(frameFor(now), tft.width(), tft.height());   // the modal may open or close
        }
        cm0::dimmerTick(monoMs());
        // The auto-dim does NOT mute: an idle board is exactly when an
        // alert has to be heard (user decision, 2026-11-20). What keeps it
        // quiet is the firmware's own rules in Sound::play() -- the SOUND
        // mode, the night hours (WATCH_HIT excepted, by its design) and
        // its POWER SAVER hush.
        if (tickLive(monoMs(), next, quit) && !quit)
            cm0::fbPush(frameFor(monoMs()), tft.width(), tft.height());
        // The firmware's own backlight -- SETTINGS > BRIGHTNESS, or POWER
        // SAVER's dim level -- arrives as the emulator's ledcWrite on
        // channel 0 (applyBrightness in main.cpp); the dimmer makes it the
        // panel's real level whenever it is not dimming (dimmer.h).
        if (g_simBacklight >= 0) cm0::dimmerSetAppDuty(g_simBacklight);
    }
    stopLive();
    cm0::dimmerClose();   // the launcher's brightness back before it returns
    cm0::fbClear();
    cm0::fbIoClose();
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 3 && strcmp(argv[1], "--shot") == 0)
        return runShot(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--selftest") == 0)
        return runSelftestMode();
    if (argc == 2 && strcmp(argv[1], "--fb") == 0) {
        logToFileIfNoTerminal();
        return runFb();
    }
    if (argc != 1) {
        fprintf(stderr, "usage: %s [--fb] | %s --shot <out.png> | %s --selftest\n",
                argv[0], argv[0], argv[0]);
        return 1;
    }
    logToFileIfNoTerminal();
    return runSdl();
}
