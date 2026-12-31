# SquachWatch-CM0 -- the Cardputer Zero build of SquachWatch-CYD.
#
# An app on the stock OS, not a kiosk: the firmware's real UI and real
# detection engine, compiled against the firmware's own sim shims (reused,
# not vendored -- the -I$(SIM) below) plus this port's radio stubs
# (src/cm0/radio_stub/, Phase 2 swaps the definitions) and the SDL2
# display harness (src/cm0/main_linux.cpp).
#
#   make                             native build, fast iteration
#   make CROSS=aarch64-linux-gnu-    the device binary (aarch64)
#   make SQUACHWATCH=/path/to/checkout
#
# The firmware checkout is never modified: every line this build compiles
# comes from it, exactly as the firmware's own sim/Makefile does.
#
# Objects go under build/ with -MMD dependency files, so an edit recompiles
# only what changed. Every object also depends on this Makefile: a flag
# change here rebuilds everything instead of leaving a binary of mixed
# flags, which is exactly the kind of thing that sends you chasing a bug
# that is not there.

# The firmware is the enclosing SquachWatch-CYD tree (this folder lives in
# it, next to sim/). After a firmware change, rebuild and re-audit the
# CARDPUTER_ADV / SQW_SMALL code (this build borrows those flags, see
# "Board flags" below); `make test` flags the copies that drifted.
# SQUACHWATCH=/path builds against another checkout.
SQUACHWATCH ?= ..
SRC   := $(SQUACHWATCH)/src
INC   := $(SQUACHWATCH)/include
SIM   := $(SQUACHWATCH)/sim
CM0   := src/cm0
STUB  := $(CM0)/radio_stub

CROSS ?=
CXX := $(CROSS)g++

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(INC)),)
$(error SquachWatch-CYD not found at $(SQUACHWATCH) -- set SQUACHWATCH=/path/to/checkout)
endif
endif

EXTRA_CXXFLAGS ?=

# The firmware's version, stamped from its git tag as the firmware's own
# build stamps it (v1.49.0, or v1.49.0-3-gabc1234 between tags). It is not
# only shown: OtaCore::runningVersion() (ota_cm0.cpp) is what the squad
# protocol tells squadmates and compares against.
FIRMWARE_VERSION := $(shell git -C $(SQUACHWATCH) describe --tags --always 2>/dev/null || echo unknown)

# Include order, first wins:
#  1. radio_stub: stand-ins for the ESP32 radio headers the firmware
#     includes. Phase 2 replaces the definitions in radio_stub.cpp with
#     the USB adapter (AF_PACKET monitor vif) and the raw-HCI scanner;
#     the headers -- and the firmware -- do not move.
#  2. the firmware's sim/: Arduino.h, TFT_eSPI.h, Preferences.h, the SPI/
#     Wire/XPT2046 shims, the PNG writer -- the exact shims the firmware's
#     own emulator links against, so the UI renders the way the firmware's
#     sim renders it.
#  3. the firmware's include/: the project's own headers.
#
# Board flags: the firmware's own Cardputer build (sim/Makefile, the
# wasm-cardputer target), minus the browser-only bits:
#  - CARDPUTER_ADV: the TCA8418-keyboard board family; the firmware's
#    keyboard-driven cursor path
#  - SQW_SMALL:     the small-screen layout
#  - SQUACHSIM:     smallKeysRead() returns s_simKeys, which this harness
#    feeds through simCardKey() (defined in main.cpp's SQUACHSIM branch);
#    it also skips the real TCA8418 I2C polling, which the Wire shim
#    would NACK anyway
#  - SQW_DEVTOOLS:  for ONE thing -- the firmware's typed-character channel
#    (g_devType, read by devKeysMerge()), which the harness feeds so the
#    text screens (squad name, WiFi password, PIN) can be typed on and
#    letters work as hotkeys; simCardKey() cannot carry a character.
#    Audited for v1.49: every other SQW_DEVTOOLS hook runs only on a command
#    from the firmware's serial dev console, and that console has no input
#    in this build (SQUACHSIM_SERIAL_IN is not defined, so the sim's
#    Serial.available() is always 0). Re-check on an upstream bump.
#  - SQW_WIFI_5G:   the 5 GHz sniffer path (boot probe of the 28 channels
#    the C5 bit table maps to, the 5 GHz slice in the hop clock, the
#    per-channel accounting). Whether it is actually active at runtime is
#    decided by the adapter's wiphy (radio_stub asks wifiMonHasFiveGhz),
#    so a 2.4-only dongle boots with the path compiled but inert.
#
# sys_shim (first of all): esp_system.h/esp_random.h on the kernel CSPRNG,
# shadowing the sim's fixed-seed LCG -- the device's keys, nonces and
# phrases must not be the emulator's repeatable ones.
#
# mbedtls: the firmware's REAL mesh cipher (src/meshcrypto.cpp) links
# against the system mbedtls 3 -- never the sim's meshcrypto_sim.cpp
# stand-in, which says of itself "must never be linked into firmware".
# Arch ships it under /usr/include/mbedtls3 + /usr/lib/mbedtls3; Debian
# (the arm64 build container: apt-get install libmbedtls-dev) in the
# default paths. libmbedcrypto is linked statically so the device needs no
# extra package; MBEDTLS_STATIC=0 links it dynamically instead.
ifneq ($(wildcard /usr/include/mbedtls3/mbedtls/version.h),)
MBEDTLS_INC ?= /usr/include/mbedtls3
MBEDTLS_LIBDIR ?= /usr/lib/mbedtls3
endif
MBEDTLS_STATIC ?= 1
MBEDTLS_CFLAGS := $(if $(MBEDTLS_INC),-isystem $(MBEDTLS_INC))
ifeq ($(MBEDTLS_STATIC),1)
MBEDTLS_LIBS := $(if $(MBEDTLS_LIBDIR),-L$(MBEDTLS_LIBDIR)) -Wl,-Bstatic -lmbedcrypto -Wl,-Bdynamic
else
MBEDTLS_LIBS := $(if $(MBEDTLS_LIBDIR),-L$(MBEDTLS_LIBDIR)) -lmbedcrypto
endif

# The LoRa engine and its UI pages compile under -DSQUACH_LORA=1 for every
# translation unit when they are linked (the sources below), so the define
# must be global then -- main.cpp's LORA states and Lora::begin()/tick()
# only exist under it. Off by default: a bare `make` builds the app the
# device has always run.
LORA_DEFS :=
ifeq ($(SQUACH_LORA),1)
LORA_DEFS := -DSQUACH_LORA=1
endif

# Recursive on purpose: every use of CXXFLAGS is in a recipe, and flags may
# be added later in this file.
CXXFLAGS = -std=c++17 -O2 -g -Wall -Wno-unused-parameter $(EXTRA_CXXFLAGS) \
            -DFIRMWARE_VERSION=\"$(FIRMWARE_VERSION)\" \
            -I$(CM0)/sys_shim -I$(STUB) -I$(CM0) -I$(SIM) -I$(GEN_INC) -I$(INC) \
            -I$(SQUACHWATCH)/tools/tab5-c6/sense \
            $(MBEDTLS_CFLAGS) \
            -include $(CM0)/sys_shim/arduino_cm0.h \
            -include $(CM0)/cardputer_zero_user_setup.h \
            -DSQUACH_MESH=1 -DCYD_GPS=1 \
            -DSQW_SAY_HI=0 -DCARDPUTER_ADV=1 -DSQW_SMALL=1 -DSQUACHSIM=1 -DSQW_DEVTOOLS=1 \
            -DSQW_WIFI_5G=1 \
            -DCYD_GPS_BAUD=115200 \
            $(LORA_DEFS)

LDLIBS := -lSDL2 $(MBEDTLS_LIBS) -lpthread -lasound

# The firmware's shared UI: the sim Makefile's list, minus its two
# stand-ins -- detection_sim.cpp (the real detection.cpp below replaces it)
# and meshcrypto_sim.cpp (the real meshcrypto.cpp replaces it).
UI_SRCS := $(SRC)/theme.cpp \
            $(SRC)/art_shelf.cpp \
            $(SRC)/alley_bg.cpp \
            $(SRC)/outfit_pack.cpp \
            $(SRC)/art_packs.cpp \
            $(SRC)/alley/alley_cat.cpp \
            $(SRC)/alley/alley_mode.cpp \
            $(SRC)/gnss.cpp \
            $(SRC)/squachy.cpp \
            $(SRC)/squachmesh.cpp \
            $(SRC)/mesh.cpp \
            $(SRC)/goblin.cpp \
            $(SRC)/december.cpp \
            $(SRC)/encounters.cpp \
            $(SRC)/meshmsg.cpp \
            $(SRC)/emote_script.cpp \
            $(SRC)/crowd_bench.cpp \
            $(SRC)/meshwords.cpp \
            $(SRC)/meshtalk.cpp \
            $(SRC)/meshtutor.cpp \
            $(SRC)/meshcrypto.cpp \
            $(SRC)/ui_phone.cpp \
            $(SRC)/qwerty.cpp \
            $(SRC)/ui_meshmenu.cpp \
            $(SRC)/ui_meshwarn.cpp \
            $(SRC)/ui_ask.cpp \
            $(SRC)/ui_beaconwarn.cpp \
            $(SRC)/security.cpp \
            $(SRC)/ui_security.cpp \
            $(SRC)/ui_squad.cpp \
            $(SRC)/ui_meshphrase.cpp \
            $(SRC)/ui_meshcompose.cpp \
            $(SRC)/settings.cpp \
            $(SRC)/sound_kit.cpp \
            $(SRC)/lora_myname.cpp \
            $(SRC)/signatures.cpp \
            $(SRC)/remote_id.cpp \
            $(SRC)/clock.cpp \
            $(SRC)/blackbox.cpp \
            $(SRC)/fastmem.cpp \
            $(SRC)/log_index.cpp \
            $(SRC)/bingo.cpp \
            $(SRC)/ui_bingo.cpp \
            $(SRC)/dex.cpp \
            $(SRC)/regulars.cpp \
            $(SRC)/watch_list.cpp \
            $(SRC)/detection_watch.cpp \
            $(SRC)/places.cpp \
            $(SRC)/notices.cpp \
            $(SRC)/ui_dex.cpp \
            $(SRC)/detection_info.cpp \
            $(SRC)/info_card.cpp \
            $(SRC)/device_info.cpp \
            $(SRC)/idle_events.cpp \
            $(SRC)/ui_clear.cpp \
            $(SRC)/ui_power.cpp \
            $(SRC)/ui_light.cpp \
            $(SRC)/status_light.cpp \
            $(SRC)/pet.cpp \
            $(SRC)/ui_log.cpp \
            $(SRC)/ui_alert.cpp \
            $(SRC)/alert_skin.cpp \
            $(SRC)/alert_skin_roles.cpp \
            $(SRC)/ui_settings.cpp \
            $(SRC)/ui_boot.cpp \
            $(SRC)/ui_colorcheck.cpp \
            $(SRC)/ui_diagnostics.cpp \
            $(SRC)/ui_desk.cpp \
            $(SRC)/ui_signal.cpp \
            $(SRC)/theater.cpp \
            $(SRC)/news_feed.cpp \
            $(SRC)/show_memory.cpp \
            $(SRC)/ui_zone.cpp \
            $(SRC)/ui_diary.cpp $(SRC)/daily_recap.cpp \
            $(SRC)/ui_hunt.cpp \
            $(SRC)/ui_outfit.cpp \
            $(SRC)/ui_outfit_unlock.cpp \
            $(SRC)/ignore_list.cpp \
            $(SRC)/ui_ignorelist.cpp $(SRC)/ui_watchlist.cpp $(SRC)/ui_notice.cpp $(SRC)/ui_busy.cpp $(SRC)/ui_battery.cpp $(SRC)/say_hi.cpp $(SRC)/ui_sayhi.cpp $(SRC)/plain_words.cpp $(SRC)/police_card.cpp $(SRC)/card_text.cpp \
            $(SRC)/ui_detfilter.cpp \
            $(SRC)/ui_rawscan.cpp \
            $(SRC)/ui_watchalert.cpp \
            $(SRC)/ui_update.cpp \
            $(SRC)/ui_nudge.cpp \
            $(SRC)/ui_squadupdate.cpp \
            $(SRC)/ui_invite.cpp \
            $(SRC)/ui_wifipass.cpp \
            $(SRC)/ui_keys.cpp \
            $(SRC)/ui_sysprops.cpp \
            $(SRC)/ui_wifinets.cpp \
            $(SRC)/ui_logshare.cpp \
            $(SRC)/log_share.cpp \
            $(SRC)/frame_push.cpp \
            $(SRC)/ui_serious.cpp \
            $(SRC)/frame_prof.cpp \
            $(SRC)/fast_sprite.cpp \
            $(SRC)/wardrive_fmt.cpp \
            $(SRC)/wifi_auth.cpp \
            $(SRC)/wardrive_seen.cpp \
            $(SRC)/wardrive_sd.cpp \
            $(SRC)/sd_row.cpp \
            $(SRC)/save_file.cpp \
            $(SRC)/store_room.cpp \
            $(SRC)/sd_save.cpp \
            $(SRC)/sound.cpp \
            $(SRC)/my_alerts.cpp \
            $(SRC)/ui_myalerts.cpp \
            $(SRC)/ui_cryptid_guide.cpp \
            $(CM0)/ota_cm0.cpp

# The radio half: the real engine plus the firmware's SD log (detection.cpp
# carries an SdLog member, include/sd_log.h), and the stub that stands in
# for the ESP32's radios until Phase 2.
RADIO_SRCS := $(SRC)/detection.cpp \
              $(SRC)/sd_log.cpp \
              $(STUB)/radio_stub.cpp

# The app's own harness: the SDL2 window, keyboard and stdin protocol; and
# the firmware's real main.cpp with the two modules it drags in.
APP_SRCS := $(SRC)/main.cpp \
            $(SRC)/cap_touch.cpp \
            $(SRC)/touch_cal.cpp \
            $(CM0)/main_linux.cpp \
            $(CM0)/wifi_mon.cpp \
            $(CM0)/tuner.cpp \
            $(CM0)/ble_scan.cpp \
            $(CM0)/battery.cpp \
            $(CM0)/selftest.cpp \
            $(CM0)/prefs_store.cpp \
            $(CM0)/user_fs.cpp \
            $(CM0)/sd_card.cpp \
            $(CM0)/gps_serial.cpp \
            $(CM0)/sense_serial.cpp \
            $(CM0)/fb_io.cpp \
            $(CM0)/overlay.cpp \
            $(CM0)/dimmer.cpp \
            $(CM0)/i2s_alsa.cpp \
            $(CM0)/coming_soon.cpp \
            $(CM0)/sound_log.cpp \
            $(CM0)/shake_iio.cpp

# Phase 7 LoRa (receive-only). Off by default; enable with
# `make SQUACH_LORA=1`. Links the upstream LoRa engine and its UI pages
# (everything the firmware's own T-Deck/T-Watch builds would link under
# SQUACH_LORA), with one substitution: lora_radio.cpp is the ESP32
# SX1262 backend for the LoraRadio:: symbols and is never compiled here --
# src/cm0/lora_lx.cpp is this board's (SPI EXT bus, gpiochip0, cap power;
# docs/LORA_CM0.md). The wildcard picks up new engine files on an upstream
# bump; lora_radio.cpp is the one permanent exclusion. The filter also
# drops any engine file the sim list already links (lora_myname.cpp,
# which the mesh name path uses without SQUACH_LORA): it compiles under
# the global define in its original list, twice-linked is an ld error.
ifeq ($(SQUACH_LORA),1)
APP_SRCS += $(CM0)/lora_lx.cpp $(CM0)/lora_home.cpp \
            $(filter-out $(SRC)/lora_radio.cpp $(UI_SRCS) $(RADIO_SRCS), \
                $(wildcard $(SRC)/lora_*.cpp) $(wildcard $(SRC)/ui_lora*.cpp))
endif

SRCS := $(UI_SRCS) $(RADIO_SRCS) $(APP_SRCS)

# Settings for features this board does not have yet (EXT SCREEN, UPDATE
# CHECK): their calls are routed to coming_soon.cpp, which keeps them OFF
# and shows "FEATURE COMING SOON" -- see that file. Theme::showToast is
# wrapped as well, to turn the EXT SCREEN row's own "EXT SCREEN OFF" toast
# (which would replace ours) into the same message. Sound::play is wrapped
# by sound_log.cpp: one log line per alert sound or dropped request.
COMING_SOON_LDFLAGS := -Wl,--wrap=_ZN8Settings9extScreenEv \
                       -Wl,--wrap=_ZN8Settings15toggleExtScreenEv \
                       -Wl,--wrap=_ZN8Settings11updateCheckEv \
                       -Wl,--wrap=_ZN8Settings17toggleUpdateCheckEv \
                       -Wl,--wrap=_ZN5Theme9showToastEPKcS1_tj \
                       -Wl,--wrap=_ZN5Sound4playENS_2IdEb \
                       -Wl,--wrap=_ZN5Sound9newDeviceEhb

BIN := squachd
OBJ_DIR := build
UI_OBJS   := $(patsubst %.cpp,$(OBJ_DIR)/ui/%.o,$(notdir $(UI_SRCS)))
CM0_OBJS  := $(patsubst %.cpp,$(OBJ_DIR)/cm0/%.o,$(notdir $(RADIO_SRCS) $(APP_SRCS)))
OBJS := $(UI_OBJS) $(CM0_OBJS)
DEPS := $(OBJS:.o=.d)

# Where a .cpp can come from. A same-basename collision would let vpath
# silently pick the wrong file (src/ ahead of src/alley, which is ahead of
# nothing): the guard checks alley's names against every directory before
# it, and the sim/cm0 dirs' against src/.
vpath %.cpp $(SRC) $(SIM) $(CM0) $(STUB) $(SRC)/alley
CLASH := $(strip \
  $(filter $(notdir $(wildcard $(SIM)/*.cpp) $(wildcard $(CM0)/*.cpp) $(wildcard $(STUB)/*.cpp)),$(notdir $(wildcard $(SRC)/*.cpp))) \
  $(filter $(notdir $(wildcard $(SIM)/*.cpp) $(wildcard $(CM0)/*.cpp) $(wildcard $(STUB)/*.cpp) $(wildcard $(SRC)/*.cpp)),$(notdir $(wildcard $(SRC)/alley/*.cpp))))
ifneq ($(CLASH),)
$(error same basename across the vpath dirs; vpath would pick the wrong one: $(CLASH))
endif

all: $(BIN)

# FIRMWARE_VERSION comes from git, not from this file, so the Makefile
# dependency below cannot see it change (a new commit, a tag). The
# stamp is rewritten only when the version differs from what it holds, and
# every object depends on it: a new version rebuilds everything that
# compiled the old one into it -- never a binary that tells the squad a
# stale version.
VERSION_STAMP := $(OBJ_DIR)/firmware-version
$(shell mkdir -p $(OBJ_DIR); [ "$$(cat $(VERSION_STAMP) 2>/dev/null)" = "$(FIRMWARE_VERSION)" ] || echo "$(FIRMWARE_VERSION)" > $(VERSION_STAMP))

# SQUACH_LORA flips -DSQUACH_LORA for every object, so a toggle between
# `make` and `make SQUACH_LORA=1` must rebuild everything: same stamp
# trick, or the link would mix flagged and unflagged objects. A missing stamp
# is written too: with the flag unset, "missing" and "empty" would compare
# equal and a fresh OBJ_DIR would have no stamp file to depend on.
LORA_FLAG_STAMP := $(OBJ_DIR)/lora-flag
$(shell mkdir -p $(OBJ_DIR); [ -f $(LORA_FLAG_STAMP) ] && [ "$$(cat $(LORA_FLAG_STAMP))" = "$(SQUACH_LORA)" ] || echo "$(SQUACH_LORA)" > $(LORA_FLAG_STAMP))

# Patched upstream HEADERS (tools/fw_patch.py), found ahead of $(INC) on the
# include path by every translation unit. Made when the Makefile is read --
# every object needs them before its first compile -- and replaced only when
# the text changes, so a make with nothing new rebuilds nothing.
# ui_settings.h: the HUMAN SENSING row (SettingsRow::SENSING) is compiled in
# without SENSE_CYD_APP (the CYD's own radio engine, off here): the row opens
# the CM0's sense page (src/cm0/main_linux.cpp, cm0SenseFromSettings), fed
# by the AtomS3 (user, 2026-11-30).
GEN_INC := $(OBJ_DIR)/gen-inc
$(shell mkdir -p $(GEN_INC) && python3 tools/fw_patch.py $(INC)/ui_settings.h $(GEN_INC)/ui_settings.h.new \
    '#if defined(SENSE_CYD_APP)' '#if 1   // CM0: the HUMAN SENSING row (see Makefile, GEN_INC)' >&2 && \
    { cmp -s $(GEN_INC)/ui_settings.h.new $(GEN_INC)/ui_settings.h && rm -f $(GEN_INC)/ui_settings.h.new || \
      mv $(GEN_INC)/ui_settings.h.new $(GEN_INC)/ui_settings.h; })
ifeq ($(wildcard $(GEN_INC)/ui_settings.h),)
$(error GEN_INC: ui_settings.h was not generated -- upstream moved the SENSE_CYD_APP line?)
endif

$(OBJ_DIR)/ui/%.o: %.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(OBJ_DIR)/cm0/%.o: %.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Patched copies of upstream sources (tools/fw_patch.py): whole-line
# substitutions into $(OBJ_DIR)/gen/, so the firmware's sources are never edited. Each
# old line must occur exactly once (or N times, "N:") or the build stops -- upstream moved it,
# re-check the substitution by hand. Used for parity with the T-Deck, the only
# upstream board with a keyboard and LoRa, where upstream gates a feature on
# TDECK_PLUS (defining TDECK_PLUS itself would drag in its battery, trackball
# and other board code).
FW_PATCH := python3 tools/fw_patch.py
define GPS_MARGIN_CM0
                               + (gpsLabelShown() ? gpsLabelW() + 2 : 0)   // the GPS label, left of the icons
#endif
#if SQUACH_LORA
                               + cm0LoraPillReserve()   // CM0: the LORA pill, left of the tiles
endef
export GPS_MARGIN_CM0
define PILL_DECL_CM0
void twatchLoraBadge(TFT_eSPI& t);  // CM0: src/cm0/lora_home.cpp (upstream's is main.cpp's, T-Watch/T-Deck)
int  cm0LoraPillReserve();          // CM0: the pill's width, for the tiles beside it
endef
export PILL_DECL_CM0
#
# ui_settings.cpp: the LoRa rows on SETTINGS > SYSTEM (LORA CHATS / LORA /
# LORA TX). main.cpp already handles all three rows under SQUACH_LORA alone.
$(OBJ_DIR)/gen/ui_settings.cpp: $(SRC)/ui_settings.cpp tools/fw_patch.py Makefile
	@mkdir -p $(dir $@)
	@$(FW_PATCH) $< $@ \
	  '#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))' '#if SQUACH_LORA   // CM0: the T-Deck'"'"'s LoRa rows (see Makefile)' \
	  '3:#if defined(SENSE_CYD_APP)' '#if 1   // CM0: the HUMAN SENSING row (see Makefile, GEN_INC)'
#
# ui_clear.cpp: the LORA pill on the home screen. Upstream's T-Deck puts it
# top centre and drops the counter tiles under it; here (user, 2026-11-25) the
# two share the top row: the pill left, by the menu icon, and the tiles
# centred in the room left -- reserved through iconMargin, the way upstream
# reserves the corner GPS label's width. upstream's twatchLoraBadge lives in
# main.cpp under the T-Deck's #if, so this build's copy is src/cm0/lora_home.cpp's.
# The free roll's die on the main screen: upstream throws it by a tap (or
# the P key); the CM0 has no touch, so it is a cursor stop too (user,
# 2026-11-29). ui_clear.cpp says where the die is now (it moves about);
# main.cpp's CLEAR stops add it after the watch pill. SELECT taps it, which
# runs upstream's own uiClearEncounterTap -> freeThrow.
define DIE_AT_CM0
// CM0: where the free roll's die is drawn now, for the cursor (see Makefile).
bool cm0ClearDieAt(int16_t& x, int16_t& y) {
    if (!s_freeShown || s_freeCx < -500) return false;
    x = (int16_t)s_freeCx; y = (int16_t)s_freeCy;
    return true;
}
// CM0: the cursor's die stop, where it was put. The die moves about (it
// plays with Squachy) faster than the stops refresh, so a press there is
// taken as meaning the die wherever it is now: the free roll's own
// no-touch throw (uiClearFreeRoll, as the P key), not a hit test.
static int16_t s_cm0DieStopX = -1000, s_cm0DieStopY = -1000;
void cm0ClearDieStopAt(int16_t x, int16_t y) { s_cm0DieStopX = x; s_cm0DieStopY = y; }
bool cm0ClearDieStopTap(int x, int y) {
    if (!s_freeShown || x != s_cm0DieStopX || y != s_cm0DieStopY) return false;
    s_freeWant = true; s_freeWantAt = 0;
    return true;
}
// CM0: when TERMINAL MODE's order last changed, for the selftest.
uint32_t cm0TerminalSortAt() { return s_tmSortAt; }
bool uiClearFreeRoll() {
endef
export DIE_AT_CM0
define DIE_AT_STUB_CM0
bool uiClearFreeRoll() { return false; }
bool cm0ClearDieAt(int16_t&, int16_t&) { return false; }   // CM0 (see Makefile)
void cm0ClearDieStopAt(int16_t, int16_t) {}
bool cm0ClearDieStopTap(int, int) { return false; }
uint32_t cm0TerminalSortAt() { return 0; }
endef
export DIE_AT_STUB_CM0
define DIE_STOP_CM0
        if (stickSweep(clearWatchAt, c))  add(c.x, c.y);   // the watch / hunt pill
        { extern bool cm0ClearDieAt(int16_t&, int16_t&); extern void cm0ClearDieStopAt(int16_t, int16_t);   // CM0: the free roll's die (see Makefile)
          int16_t dx, dy; if (cm0ClearDieAt(dx, dy)) { add(dx, dy); cm0ClearDieStopAt(dx, dy); } }
endef
export DIE_STOP_CM0
define DIE_TAP_CM0
                       (uiClearEncounterTap(tp.x, tp.y, now) || cm0ClearDieStopTap(tp.x, tp.y))) {   // CM0: the die stop (see Makefile)
endef
export DIE_TAP_CM0
# The HUMAN SENSING row (see GEN_INC): upstream's case is under
# SENSE_CYD_APP (its radio engine); here the row opens the CM0 page, whose
# BACK comes back to SETTINGS through cm0EnterSettings().
define SENSE_ROW_CM0
                        case SettingsRow::POWER_SAVER: enterPower(); break;
#if !defined(SENSE_CYD_APP)
                        case SettingsRow::SENSING: { extern void cm0SenseFromSettings(); cm0SenseFromSettings(); break; }   // CM0 (see Makefile)
#endif
endef
export SENSE_ROW_CM0
define STICK_STOPS_TEST_CM0
static bool stickBackPoint(StickPt& at);   // below, after the scan picker's flag
bool cm0ClearDieStopTap(int x, int y);   // CM0: patched ui_clear.cpp (see Makefile)
// CM0: SETTINGS, from the HUMAN SENSING page's BACK (see Makefile).
static void enterSettings();
void cm0EnterSettings() { enterSettings(); }
// CM0: the cursor's stops as they are now, for the selftest (see Makefile).
uint8_t cm0StickStops(int16_t* xs, int16_t* ys, uint8_t cap, uint8_t* cur) {
    if (cur) *cur = s_stickStop;
    StickPt p[STICK_STOPS_MAX];
    const uint8_t n = stickStops(p, true);
    uint8_t k = 0;
    for (; k < n && k < cap; k++) { xs[k] = p[k].x; ys[k] = p[k].y; }
    return k;
}
endef
export STICK_STOPS_TEST_CM0
$(OBJ_DIR)/gen/ui_clear.cpp: $(SRC)/ui_clear.cpp tools/fw_patch.py Makefile
	@mkdir -p $(dir $@)
	@$(FW_PATCH) $< $@ \
	  '#if SQUACH_LORA && (defined(TWATCH_S3) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))' '#if SQUACH_LORA   // CM0: the LORA pill (see Makefile)' \
	  '3:#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))' '#if SQUACH_LORA   // CM0: the LORA pill (include, tiles, draw)' \
	  '                          || (!SQW_LORA_BUTTON && Settings::loraListen() != 0)   // the LORA pill, where it is not a button' \
	  '                          // CM0: the tiles stay on the top row, beside the pill (iconMargin below)' \
	  '                               + (gpsLabelShown() ? gpsLabelW() + 2 : 0)   // the GPS label, left of the icons' \
	  "$$GPS_MARGIN_CM0" \
	  'void twatchLoraBadge(TFT_eSPI& t);  // main.cpp: LORA n NEW, under it, while chats are unread' \
	  "$$PILL_DECL_CM0" \
	  'bool uiClearFreeRoll() {' "$$DIE_AT_CM0" \
	  'bool uiClearFreeRoll() { return false; }' "$$DIE_AT_STUB_CM0"

$(OBJ_DIR)/ui/ui_settings.o $(OBJ_DIR)/ui/ui_clear.o: $(OBJ_DIR)/ui/%.o: $(OBJ_DIR)/gen/%.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -iquote $(SRC) -MMD -MP -c $< -o $@

# main.cpp: ON-SCREEN DETECTIONS over the LoRa pages (docs/LORA_PARITY.md
# gap 2). Upstream's loraPageAlertTick and its call in the LORA_CHAT case are
# T-Deck-only, and enabling them pulls in the T-Deck's whole LoRa state
# machine (LORA_HOME/SETTINGS pages this build replaces). So the case gets
# the same gate inline: LORA SETTINGS' ON-SCREEN DETECTIONS, not during
# onboarding, freshCatch + ALERT FILTER + IGNORE + alertMayInterrupt. The
# harness (main_linux.cpp loraAlertBackTick) is the back point.
define LORA_CHAT_ALERT_CM0
        case AppState::LORA_CHAT: {
            // CM0: upstream's loraPageAlertTick gate (see Makefile)
            extern bool uiLoraSettingsEditing();   // ui_lorasettings.cpp: no card over a NAME being typed
            if (Settings::loraAlerts() && !Squachy::onboardingActive() && !uiLoraSettingsEditing()) {
                const Detection* latest = freshCatch(now);
                if (latest &&
                    latest->conf >= Settings::minConfidence() && !IgnoreList::silenced(latest->mac) &&
                    alertMayInterrupt(*latest)) {
                    uiAlertSetRedacted(false);
                    enterAlert(*latest);
                    break;
                }
            }
endef
export LORA_CHAT_ALERT_CM0
# LORA SETTINGS' SQUACHWATCH DETECTIONS (docs/LORA_PARITY.md gap 4):
# upstream's loraRadioTick, T-Deck-only, inline in the loop. OFF ON LORA PAGE
# rests WiFi/BLE scanning while a LoRa page is up -- on the CM0 every LoRa
# page is the firmware's LORA_CHAT state -- and OFF rests them everywhere.
define LORA_RADIO_TICK_CM0
#if SQUACH_LORA   // CM0: upstream's loraRadioTick (see Makefile)
    {
        static uint32_t triedAt = 0;
        static bool rested = false;
        const uint8_t mode = Settings::loraDetect();
        bool want = mode == 2 || (mode == 1 && state == AppState::LORA_CHAT);
        if (state == AppState::UPDATE || OtaWifi::state() != OtaWifi::State::OFF || onRawScanScreen()) want = false;
        if (want) {
            if (!engine.radiosResting() && now - triedAt >= 1000) {
                triedAt = now;
                if (engine.restRadios(true)) {
                    rested = true;
                    Serial.printf("[radio] resting for LoRa: %s\n", mode == 2 ? "detections OFF" : "on a LoRa page");
                }
            }
        } else if (rested) {
            rested = false;
            if (engine.radiosResting()) { engine.wakeRadios(); Serial.println("[radio] awake: detections back on"); }
        }
    }
#endif
#if SQUACH_LORA && defined(TWATCH_S3)
endef
export LORA_RADIO_TICK_CM0
# BACK on the chats (docs/LORA_PARITY.md gap 7): the T-Deck goes to the LORA
# page -- "not back to the settings page the chats were opened from"
# (2026-10-13) -- other boards home. On the CM0 the chats have no back point
# for the keys, so BACK lands on "no way back here"; the harness' LORA page
# takes it there instead (cm0LoraChatsBack, main_linux.cpp).
define LORA_CHATS_BACK_CM0
#if SQUACH_LORA
        { extern bool cm0LoraChatsBack(); if (state == AppState::LORA_CHAT && cm0LoraChatsBack()) { s_stickHome = false; return tp; } }   // CM0 (see Makefile)
#endif
        Serial.println("[keys] back: no way back here, going home");
endef
export LORA_CHATS_BACK_CM0
# Keyboard reach on lists with tall rows (user, 2026-11-30: SETTINGS >
# APPEARANCE's THEME, PET, SHADES, BANTER, BACKGROUND LOCK, DET STYLE,
# SEASONAL... could not be reached by TAB/arrows). stickDropPartial() drops a
# row as "cut off by the edge" when it is under 3/4 of the TALLEST row in
# view -- and APPEARANCE's OUTFIT and BACKGROUND rows carry previews several
# rows tall, so every ordinary row beside them was dropped as a sliver and
# never became a stop. Here a row is partial only if it is the top or bottom
# one of its list (only those can be cut) and short against a TYPICAL row
# (the lower median; the tallest, as upstream, when there are just two).
# Upstream bug: every board with a short screen.
define STICK_PARTIAL_CM0
        // CM0: only an edge row can be cut, and it is measured against a
        // typical row, not the tallest (see Makefile, STICK_PARTIAL_CM0).
        int16_t hs[STICK_STOPS_MAX]; int hn = 0, yMin = 32767, yMax = -32768;
        for (uint8_t j = 0; j < n; j++)
            if (c[j].group == c[i].group && c[i].group >= 0) {
                if (hn < STICK_STOPS_MAX) { int k = hn++; while (k > 0 && hs[k - 1] > c[j].ht) { hs[k] = hs[k - 1]; k--; } hs[k] = c[j].ht; }
                if (c[j].y < yMin) yMin = c[j].y;
                if (c[j].y > yMax) yMax = c[j].y;
            }
        const int typH = members >= 3 && hn ? hs[(hn - 1) / 2] : maxH;
        const bool edge = c[i].y == yMin || c[i].y == yMax;
        const bool partial = c[i].group >= 0 && members >= 2 && edge && c[i].ht * 4 < typH * 3;
endef
export STICK_PARTIAL_CM0
$(OBJ_DIR)/gen/main.cpp: $(SRC)/main.cpp tools/fw_patch.py Makefile
	@mkdir -p $(dir $@)
	@$(FW_PATCH) $< $@ \
	  '        case AppState::LORA_CHAT: {' "$$LORA_CHAT_ALERT_CM0" \
	  '#if SQUACH_LORA && defined(TWATCH_S3)' "$$LORA_RADIO_TICK_CM0" \
	  '        Serial.println("[keys] back: no way back here, going home");' "$$LORA_CHATS_BACK_CM0" \
	  '        if (stickSweep(clearWatchAt, c))  add(c.x, c.y);   // the watch / hunt pill' "$$DIE_STOP_CM0" \
	  "static bool stickBackPoint(StickPt& at);   // below, after the scan picker's flag" "$$STICK_STOPS_TEST_CM0" \
	  '                       uiClearEncounterTap(tp.x, tp.y, now)) {' "$$DIE_TAP_CM0" \
	  '        const bool partial = c[i].group >= 0 && members >= 2 && c[i].ht * 4 < maxH * 3;' "$$STICK_PARTIAL_CM0" \
	  '                        case SettingsRow::POWER_SAVER: enterPower(); break;' "$$SENSE_ROW_CM0"

$(OBJ_DIR)/cm0/main.o: $(OBJ_DIR)/gen/main.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -iquote $(SRC) -MMD -MP -c $< -o $@

# lora_sniffer.cpp: LISTEN = BOTH as the T-Deck does it (docs/LORA_PARITY.md
# gap 3). Upstream sets the home/peek pair -- park on the shorter preamble,
# one CAD look at the other -- only under TDECK_PLUS; every other board gets
# the plain two-preset CAD survey, which misses one-shot messages (one
# MeshCore in four on the T-Deck, 2026-10-13; the user's pager here). The
# engine's homeAndPeek() itself is board-neutral and already compiled.
$(OBJ_DIR)/gen/lora_sniffer.cpp: $(SRC)/lora_sniffer.cpp tools/fw_patch.py Makefile
	@mkdir -p $(dir $@)
	@$(FW_PATCH) $< $@ \
	  '#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO)' '#if 1   // CM0: the T-Deck'"'"'s home-and-peek for BOTH (see Makefile)'

$(OBJ_DIR)/cm0/lora_sniffer.o: $(OBJ_DIR)/gen/lora_sniffer.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -iquote $(SRC) -MMD -MP -c $< -o $@

# ui_lorasettings.cpp: LORA SETTINGS as one list (docs/LORA_PARITY.md gap 4),
# kept here from before upstream's page became cards to touch: this board has
# keys and no touch, and a list with a cursor suits them. Made from
# src/cm0/ui_lorasettings_list.inc, with the panel (170 rows, not 240), the
# bar's wording and a few accessors for the key cursor (src/cm0/lora_home.cpp).
define LORASET_CM0_API
bool uiLoraSettingsEditing() { return s_edit != Edit::NONE; }

// CM0: the key cursor (src/cm0/lora_home.cpp). No touch panel here, so a row
// is pressed by index; the rows are rebuilt first, as a frame would.
int  cm0LoraSetRowCount() { build(); s_contentH = contentHeight(); clampScroll(); return s_rowN; }
bool cm0LoraSetRowSection(int i) { return i >= 0 && i < s_rowN && s_rows[i].section; }
int  cm0LoraSetRowOffset(int i) {   // from the top of the content
    int off = 0;
    for (int k = 0; k < i && k < s_rowN; k++) off += s_rows[k].section ? SEC_H : ROW_H;
    return off;
}
int  cm0LoraSetRowH() { return ROW_H; }
int  cm0LoraSetListTop() { return LIST_TOP; }
int  cm0LoraSetListH() { return LIST_BOT - LIST_TOP; }
int  cm0LoraSetScroll() { return s_scroll[(int)s_view]; }
bool cm0LoraSetChannelsView() { return s_view == View::CHANNELS; }
void cm0LoraSetPress(int i, uint32_t now) {   // uiLoraSettingsTap's row branch
    s_now = now;
    build();
    if (i < 0 || i >= s_rowN) return;
    const Row& r = s_rows[i];
    if (s_edit != Edit::NONE) { if (!editOn(r)) { cancelEdit(); status("NOT SAVED"); } return; }
    if (!r.section) tapRow(r);
}
void cm0LoraSetCancelEdit() { cancelEdit(); status("NOT SAVED"); }
endef
export LORASET_CM0_API
$(OBJ_DIR)/gen/ui_lorasettings.cpp: src/cm0/ui_lorasettings_list.inc tools/fw_patch.py Makefile
	@mkdir -p $(dir $@)
	@$(FW_PATCH) $< $@ \
	  '#if (SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))) || SQUACH_LORA_FAKE' '#if SQUACH_LORA   // CM0: LORA SETTINGS (see Makefile)' \
	  'const int BAR_Y = 226;' 'const int BAR_Y = 156;   // CM0: a 170-row panel' \
	  '    t.fillRect(0, BAR_Y, W, 240 - BAR_Y, 0x0862);' '    t.fillRect(0, BAR_Y, W, 170 - BAR_Y, 0x0862);' \
	  '        snprintf(r.hint, sizeof r.hint, "BOTH NETWORKS. TAP TO TYPE");' '        snprintf(r.hint, sizeof r.hint, "BOTH NETWORKS. ENTER TO TYPE");' \
	  '    else if (s_edit != Edit::NONE) s = "TYPE. ENTER SAVES, DEL ERASES, TAP AWAY = CANCEL";' '    else if (s_edit != Edit::NONE) s = "TYPE. ENTER SAVES, DEL ERASES, ESC CANCELS";' \
	  '    else s = "DRAG OR W / S TO SCROLL.  TAP A ROW TO CHANGE IT";' '    else s = "UP / DOWN MOVES.  ENTER CHANGES IT.  ESC LEAVES";' \
	  'bool uiLoraSettingsEditing() { return s_edit != Edit::NONE; }' "$$LORASET_CM0_API" \
	  '        else if (Lora::region() == Lora::REGION_EU && Settings::loraTxDbm() > 14) snprintf(r.hint, sizeof r.hint, "EU 869: KEEP UNDER 10% DUTY CYCLE");' \
	  '        else if (Lora::region() == Lora::REGION_EU && Settings::loraTxDbm() > 14) snprintf(r.hint, sizeof r.hint, "EU 869: KEEP UNDER 10%% DUTY CYCLE");   // CM0: upstream'"'"'s bare % is a format conversion'

$(OBJ_DIR)/cm0/ui_lorasettings.o: $(OBJ_DIR)/gen/ui_lorasettings.cpp Makefile $(VERSION_STAMP) $(LORA_FLAG_STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -iquote $(SRC) -MMD -MP -c $< -o $@

# The detection log on the "card" (a folder, see radio_stub/SD.h). Up to
# v1.41 the firmware's SdLog::begin() refused on every SQW_SMALL build, so
# this unit was compiled with -USQW_SMALL. Since v1.43 the refusal skips
# CARDPUTER_ADV builds (the Cardputer ADV has a slot) and this build
# defines that flag, so sd_log.cpp now compiles with the same flags as
# everything else. sdlog-slot-check guards it: the TWATCH_S3/SQW_SMALL
# "no card slot" refusal must stay compiled out of this build.
sdlog-slot-check:
	@mkdir -p $(OBJ_DIR)/check
	@$(CXX) $(CXXFLAGS) -E -C $(SRC)/sd_log.cpp -o $(OBJ_DIR)/check/sd_log.i
	@if grep -q 'GPIO19/20 are the S3' $(OBJ_DIR)/check/sd_log.i; then \
	   echo "sdlog-slot-check: FAIL -- SdLog::begin() refuses on this build again (upstream changed the gate)"; exit 1; \
	 else echo "sdlog-slot-check: ok (SdLog::begin's no-slot refusal is compiled out)"; fi

# main.cpp includes <SD.h> only `#if defined(ESP32)`, but its CARDPUTER_ADV
# code (the /gps-status.log wardrive diary, v1.43) uses File and SD on any
# build that defines the flag -- this one. The folder-backed SD.h is what
# the ESP32 header would have given it.
$(OBJ_DIR)/cm0/main.o: CXXFLAGS += -include $(STUB)/SD.h

# The speaker: upstream gives CARDPUTER_ADV a tones-only player (no noise,
# breath or echo: that board has no PSRAM). The Cardputer Zero has memory
# to spare, so sound.cpp alone is compiled without the flag and keeps the
# full renderer (the firmware's #else pins, which i2s_alsa ignores). That
# is only sound while no header in the unit changes with the flag (an
# inline or a layout that did would break the one-definition rule), so
# `make test` runs sound-odr-check over every header the unit includes.
$(OBJ_DIR)/ui/sound.o: CXXFLAGS += -UCARDPUTER_ADV

sound-odr-check:
	@mkdir -p $(OBJ_DIR)/check
	@$(CXX) $(CXXFLAGS) -UCARDPUTER_ADV -MM -MT x $(SRC)/sound.cpp -MF $(OBJ_DIR)/check/sound.deps
	@hdrs=$$(tr ' \\' '\n\n' < $(OBJ_DIR)/check/sound.deps | grep '\.h$$'); \
	 bad=$$(grep -l CARDPUTER_ADV $$hdrs src/cm0/sys_shim/arduino_cm0.h src/cm0/cardputer_zero_user_setup.h); \
	 if [ -n "$$bad" ]; then echo "sound-odr-check: FAIL -- headers that change with CARDPUTER_ADV:"; echo "$$bad"; exit 1; \
	 else echo "sound-odr-check: ok ($$(echo "$$hdrs" | wc -l) headers, none read CARDPUTER_ADV)"; fi

# The Debian package (scripts/build-deb.sh): dist/squachwatch_<ver>_arm64.deb,
# installing /usr/bin/squachd (root:netdev 0750 + the two caps, set by its
# postinst), the launcher entry and its icon. Build it in the arm64
# container (docker/Dockerfile); install with `sudo apt install ./<deb>`.
deb: $(BIN)
	sh scripts/build-deb.sh $(BIN) dist

# Install on the device and into its app launcher (scripts/install.sh):
#   make deploy DEVICE=user@host     (after building the aarch64 binary)
# Copies the binary, the launcher entry and its icon to a fresh temp dir
# there and runs the installer with sudo (root:netdev 0750 + the two caps).
deploy: $(BIN)
	@test -n "$(DEVICE)" || { echo "make deploy DEVICE=user@host"; exit 1; }
	@d=$$(ssh $(DEVICE) mktemp -d) && \
	 scp -q $(BIN) assets/squachwatch.desktop assets/squachwatch.png scripts/install.sh $(DEVICE):$$d/ && \
	 ssh $(DEVICE) "sudo sh $$d/install.sh $$d; rm -f $$d/squachd $$d/squachwatch.desktop $$d/squachwatch.png $$d/install.sh; rmdir $$d"

$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) $(COMING_SOON_LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

-include $(DEPS)

# The RX-pipeline unit test: the real wifi_mon.o, no radio needed.
TEST_BIN := build/wifi_mon_test
$(OBJ_DIR)/test/wifi_mon_test.o: $(CM0)/wifi_mon_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(TEST_BIN): $(OBJ_DIR)/test/wifi_mon_test.o $(OBJ_DIR)/cm0/wifi_mon.o $(OBJ_DIR)/cm0/tuner.o
	$(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# The BLE scanner's wire format + report parse: the real ble_scan.o.
BLE_TEST_BIN := build/ble_scan_test
$(OBJ_DIR)/test/ble_scan_test.o: $(CM0)/ble_scan_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(BLE_TEST_BIN): $(OBJ_DIR)/test/ble_scan_test.o $(OBJ_DIR)/cm0/ble_scan.o
	$(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# The battery lamp's status rule.
BATT_TEST_BIN := build/battery_test
$(OBJ_DIR)/test/battery_test.o: $(CM0)/battery_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(BATT_TEST_BIN): $(OBJ_DIR)/test/battery_test.o $(OBJ_DIR)/cm0/battery.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# Preferences on disk: the sys_shim Preferences.h + the real prefs_store.o.
PREFS_TEST_BIN := build/prefs_test
$(OBJ_DIR)/test/prefs_test.o: $(CM0)/prefs_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(PREFS_TEST_BIN): $(OBJ_DIR)/test/prefs_test.o $(OBJ_DIR)/cm0/prefs_store.o $(OBJ_DIR)/cm0/user_fs.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# The SD library over a folder: the real sd_card.o.
SD_TEST_BIN := build/sd_test
$(OBJ_DIR)/test/sd_test.o: $(CM0)/sd_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(SD_TEST_BIN): $(OBJ_DIR)/test/sd_test.o $(OBJ_DIR)/cm0/sd_card.o $(OBJ_DIR)/cm0/user_fs.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# The helper-process channel set: a call that never returns (2026-11-30).
TUNER_TEST_BIN := build/tuner_test
$(OBJ_DIR)/test/tuner_test.o: $(CM0)/tuner_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(TUNER_TEST_BIN): $(OBJ_DIR)/test/tuner_test.o $(OBJ_DIR)/cm0/tuner.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# The exit modal over a frame: geometry, the progress bar, bounds.
OVERLAY_TEST_BIN := build/overlay_test
$(OBJ_DIR)/test/overlay_test.o: $(CM0)/overlay_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(OVERLAY_TEST_BIN): $(OBJ_DIR)/test/overlay_test.o $(OBJ_DIR)/cm0/overlay.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# Auto-dim on a fake backlight directory.
DIM_TEST_BIN := build/dimmer_test
$(OBJ_DIR)/test/dimmer_test.o: $(CM0)/dimmer_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(DIM_TEST_BIN): $(OBJ_DIR)/test/dimmer_test.o $(OBJ_DIR)/cm0/dimmer.o
	$(CXX) $(CXXFLAGS) -o $@ $^
# Shake and tap over IIO on a fake bmi270 directory and a fake backlight;
# shake-sync-check keeps its copies of the firmware's detector verbatim.
# The keyboard's characters (keymap.h), header-only.
KEYMAP_TEST_BIN := build/keymap_test
$(OBJ_DIR)/test/keymap_test.o: $(CM0)/keymap_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(KEYMAP_TEST_BIN): $(OBJ_DIR)/test/keymap_test.o
	$(CXX) $(CXXFLAGS) -o $@ $^
SHAKE_TEST_BIN := build/shake_test
$(OBJ_DIR)/test/shake_test.o: $(CM0)/shake_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(SHAKE_TEST_BIN): $(OBJ_DIR)/test/shake_test.o $(OBJ_DIR)/cm0/shake_iio.o $(OBJ_DIR)/cm0/dimmer.o
	$(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
shake-sync-check:
	@sh scripts/shake_sync_check.sh $(SQUACHWATCH)
# The speaker: the real firmware sound.o (unmodified) over i2s_alsa.o, on
# the null PCM -- no card needed; --loopback is the device's real card.
AUDIO_TEST_BIN := build/audio_test
$(OBJ_DIR)/test/audio_test.o: $(CM0)/audio_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(AUDIO_TEST_BIN): $(OBJ_DIR)/test/audio_test.o $(OBJ_DIR)/cm0/i2s_alsa.o \
                   $(OBJ_DIR)/ui/sound.o $(OBJ_DIR)/ui/settings.o \
                   $(OBJ_DIR)/ui/clock.o $(OBJ_DIR)/ui/sound_kit.o \
                   $(OBJ_DIR)/cm0/audio_test_stubs.o \
                   $(OBJ_DIR)/ui/lora_myname.o \
                   $(OBJ_DIR)/cm0/prefs_store.o \
                   $(OBJ_DIR)/cm0/user_fs.o
	$(CXX) $(CXXFLAGS) -o $@ $^ -lpthread -lasound
# The sensing radio's line protocol: the real sense_serial.o (USB CDC feed
# + line parser). --replay <file> runs a captured stream through the same
# splitter the live feed uses: >= 1 report parsed, the buffer drained, and
# the counts printed, or the test fails.
SENSE_TEST_BIN := build/sense_serial_test
$(OBJ_DIR)/test/sense_serial_test.o: $(CM0)/sense_serial_test.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@
$(SENSE_TEST_BIN): $(OBJ_DIR)/test/sense_serial_test.o $(OBJ_DIR)/cm0/sense_serial.o
	$(CXX) $(CXXFLAGS) -o $@ $^ -lpthread
# The shim's sound.h is a verbatim copy of the firmware's enum and API
# declarations: if the firmware's Id list drifts (a new sound), the copy
# is stale and the build must say so.
sound-enum-check:
	@mkdir -p $(OBJ_DIR)/check
	@awk '/enum class Id/,/COUNT/' $(INC)/sound.h > $(OBJ_DIR)/check/sound.enum.fw
	@awk '/enum class Id/,/COUNT/' $(CM0)/sys_shim/sound.h > $(OBJ_DIR)/check/sound.enum.shim
	@if diff -u $(OBJ_DIR)/check/sound.enum.fw $(OBJ_DIR)/check/sound.enum.shim >/dev/null; then \
	   echo "sound-enum-check: ok"; \
	 else echo "sound-enum-check: FAIL -- the shim's Sound::Id drifted from the firmware's"; \
	   diff -u $(OBJ_DIR)/check/sound.enum.fw $(OBJ_DIR)/check/sound.enum.shim | head -20; exit 1; fi
test: $(TEST_BIN) $(TUNER_TEST_BIN) $(BLE_TEST_BIN) $(BATT_TEST_BIN) $(PREFS_TEST_BIN) $(SD_TEST_BIN) $(OVERLAY_TEST_BIN) $(DIM_TEST_BIN) $(SHAKE_TEST_BIN) $(KEYMAP_TEST_BIN) $(AUDIO_TEST_BIN) $(SENSE_TEST_BIN) sdlog-slot-check sound-odr-check sound-enum-check shake-sync-check
	./$(TEST_BIN)
	./$(TUNER_TEST_BIN)
	./$(BLE_TEST_BIN)
	./$(BATT_TEST_BIN)
	./$(PREFS_TEST_BIN)
	./$(SD_TEST_BIN)
	./$(OVERLAY_TEST_BIN)
	./$(DIM_TEST_BIN)
	./$(SHAKE_TEST_BIN)
	./$(KEYMAP_TEST_BIN)
	./$(AUDIO_TEST_BIN)
	./$(SENSE_TEST_BIN)

# Non-root runs: the two capabilities the sniffer needs, on the binary.
# wifi_mon raises them into the ambient set so its iw/ip children get them
# too -- which is safe only because those children are fixed root-owned
# tools exec'd without a shell, with validated argv and a fixed env, and
# SQUACH_WIFI_IF is ignored when privileged (see wifi_mon.cpp, runTool).
# Whoever can run a CAP_NET_RAW binary can sniff, so the binary is made
# owner/group-only (0750) first. Re-run after every rebuild.
caps: $(BIN)
	chmod 0750 $(BIN)
	sudo setcap cap_net_admin,cap_net_raw+ep $(BIN)

clean:
	rm -rf $(OBJ_DIR) $(BIN)

.PHONY: all clean test caps sdlog-slot-check sound-odr-check sound-enum-check shake-sync-check deploy deb
