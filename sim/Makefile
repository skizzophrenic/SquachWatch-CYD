# SquachWatch-CYD PC emulator.
#
# Builds SquachWatch-CYD's real UI/rendering sources natively against
# the shims in this directory (Arduino.h, TFT_eSPI.h, Preferences.h), so
# layout work can be previewed without flashing hardware.
#
# This lives outside the firmware repo on purpose: it compiles that
# repo's sources but adds nothing to the firmware build.
#
#   make -j8        # build ./squachsim and ./squachsim-live
#   make shots      # render one PNG per screen into out/
#
# Objects go under build/ with -MMD dependency files beside them, so an
# edit recompiles only the translation units that actually include what
# changed, and `make -j` spreads the rest across every core. The old
# single-shot g++ command recompiled everything on every edit, twice
# (once per binary): 20-30 seconds for a one-line change on a 16-core
# machine, because one compiler process cannot use a second core.
#
# Every object also depends on this Makefile, so a change to CXXFLAGS
# rebuilds everything rather than leaving a binary made of mixed flags
# -- editing a -D here and getting a stale build is exactly the kind of
# thing that sends you chasing a bug that isn't there.
#
# Deliberately excluded from the source list: main.cpp (ESP32 setup/loop
# and hardware init), detection.cpp and sd_log.cpp (WiFi/BLE/SD -- see
# detection_sim.cpp for the stand-in), and the touch calibration code.

SIM_DIR  := .
# Path to the firmware sources. The emulator lives INSIDE the firmware
# checkout now, so this is just the parent directory -- it used to be a
# sibling clone, which is precisely why CI could never build it. Still a
# variable rather than a hard-coded "..", so a second checkout can be
# pointed at:
#   make SQUACHWATCH=/path/to/SquachWatch-CYD
# Nothing is vendored, so the emulator always renders whatever the working
# tree currently has.
SQUACHWATCH ?= ..
SRC      := $(SQUACHWATCH)/src
INC      := $(SQUACHWATCH)/include

# Say so up front if the firmware tree is missing, rather than letting the
# first compile fail on a header it cannot find. `make clean` is exempt:
# it never needed the tree and still should not.
ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(INC)),)
$(error SquachWatch-CYD not found at $(SQUACHWATCH) -- set SQUACHWATCH=/path/to/checkout)
endif
endif

CXX      ?= g++
# The sim dir comes first on the include path on purpose: that's what
# makes <TFT_eSPI.h>, <Arduino.h> and <Preferences.h> resolve to the
# shims here rather than to an ESP32 core that isn't installed.
EXTRA_CXXFLAGS ?=
# The button boards (StickS3, Cardputer ADV), natively, beside the usual pair:
#   make OBJ_DIR=~/sm/o BIN=~/sm/squachsim LIVE_BIN=~/sm/squachsim-live GPS_FLAG= \
#        EXTRA_CXXFLAGS="-DSQW_SMALL=1 -DCARDPUTER_ADV=1 -DSQW_RING=1 -DSQUACHSIM=1"
# squachsim-live then takes B lines for the keys (sim/main_live.cpp).
GPS_FLAG ?= -DCYD_GPS=1
# CYD_GPS: both binaries are a cyd-gps build. squachsim-live reads its GPS
# from the NMEA file named by SQUACHSIM_NMEA (sim/gps_sample.nmea is one).
CXXFLAGS := -std=c++17 -DSQW_BATTERY=1 -DSQW_GUIDE=1 -O1 -g -Wall -Wno-unused-parameter $(EXTRA_CXXFLAGS) \
            -I$(SIM_DIR) -I$(INC) -DSQUACH_MESH=1 $(GPS_FLAG)

UI_SRCS  := $(SRC)/theme.cpp \
            $(SRC)/art_shelf.cpp \
            $(SRC)/theater.cpp \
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
            $(SIM_DIR)/meshcrypto_sim.cpp \
            $(SIM_DIR)/meshsim.cpp \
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
            $(SRC)/draw_band.cpp \
            $(SRC)/blackbox.cpp \
            $(SRC)/fastmem.cpp \
            $(SRC)/log_index.cpp \
            $(SRC)/bingo.cpp \
            $(SRC)/ui_bingo.cpp \
            $(SRC)/dex.cpp \
            $(SRC)/regulars.cpp \
            $(SRC)/watch_list.cpp \
            $(SRC)/detection_watch.cpp \
            $(SRC)/show_memory.cpp \
            $(SRC)/places.cpp \
            $(SRC)/notices.cpp \
            $(SRC)/ui_dex.cpp \
            $(SRC)/ui_cryptid_guide.cpp \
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
            $(SRC)/tag_ring.cpp \
            $(SRC)/ui_settings.cpp \
            $(SRC)/ui_boot.cpp \
            $(SRC)/ui_colorcheck.cpp \
            $(SRC)/ui_diagnostics.cpp \
            $(SRC)/ui_desk.cpp \
            $(SRC)/ui_signal.cpp \
            $(SRC)/news_feed.cpp \
            $(SRC)/ui_zone.cpp \
            $(SRC)/ui_diary.cpp \
            $(SRC)/ui_hunt.cpp \
            $(SRC)/ui_serious.cpp \
            $(SRC)/ui_spectrum.cpp \
            $(SRC)/spectrum_model.cpp $(SRC)/spectrum_sigs.cpp \
            $(SRC)/ui_outfit.cpp \
            $(SRC)/ui_outfit_unlock.cpp $(SRC)/daily_recap.cpp \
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
            $(SRC)/ui_sysprops.cpp $(SRC)/guide.cpp \
            $(SRC)/ui_wifinets.cpp \
            $(SRC)/ui_logshare.cpp \
            $(SRC)/log_share.cpp \
            $(SRC)/ui_myalerts.cpp \
            $(SRC)/my_alerts.cpp \
            $(SRC)/frame_push.cpp \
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
            $(SIM_DIR)/ota_sim.cpp

# touch_cal.cpp for the touchcal screen, which runs the real calibration flow
# with a scripted finger. Only here: the live and web builds already compile it.
SIM_SRCS := $(SIM_DIR)/main_sim.cpp $(SIM_DIR)/detection_sim.cpp $(SRC)/touch_cal.cpp

# The T-Deck's LORA page (the `lora` screen), driven by a made-up band:
# sim/lora_sim.cpp stands in for the sniffer the way detection_sim.cpp stands
# in for the detection engine, and the profile table is the real one.
# SQUACH_LORA_FAKE (on this renderer's own objects only, below) makes
# include/lora_sniffer.h declare the real calls instead of its no-ops, and is
# what src/ui_lorahome.cpp is built under here. Not -DSQUACH_LORA: that also
# switches on the network halves of lora_feed.cpp and lora_enrich.cpp. The
# live and web builds never see it, so their main.cpp is the CYD's as before.
# The chats screen (`lorachat`) and the compose lines' channel chip read the
# decoders' real channel tables and Lora::Chan's pick, so those come too.
SIM_SRCS += $(SRC)/ui_lorahome.cpp $(SRC)/ui_lorasettings.cpp $(SIM_DIR)/lora_sim.cpp             $(SRC)/lora_profiles.cpp $(SRC)/lora_crypto.cpp
SIM_SRCS += $(SRC)/ui_lorachat.cpp $(SRC)/lora_meshtastic.cpp $(SRC)/lora_meshcore.cpp $(SRC)/lora_channels.cpp
SIM_FLAGS := -DSQUACH_LORA_FAKE=1

# HUMAN SENSING's screen (the `sensing` screen): the real screen and store from
# src/sense_cyd/, fed by sim/sense_cyd_sim.cpp in place of the radio. Built
# with SENSE_CYD_APP on these objects alone (build/sense/): the flag also adds a
# Settings row, and the rest of the emulator must keep drawing the shipping
# builds' Settings.
# SENSE_RICH_SIM: the render tool also draws SCOPE, SNEAK and VITALS (the
# SENSE_RICH boards' screens) at any size; SQUACHSIM_PAGE=1..3 picks one. The
# web build is left without it: it plays the boards that do not have them.
SENSE_SRCS := $(SRC)/sense_cyd/ui_sensing_cyd.cpp $(SRC)/sense_cyd/ui_sensing_tab5.cpp $(SRC)/sense_cyd/sense_store.cpp $(SRC)/sense_cyd/sense_vitals.cpp $(SIM_DIR)/sense_cyd_sim.cpp

# The interactive target additionally compiles the firmware's real
# main.cpp -- its actual setup()/loop(), state machine, gesture handling
# and touch mapping -- plus the two touch modules main.cpp includes.
# detection.cpp/sd_log.cpp stay replaced by detection_sim.cpp (radios).
#
# -include of the board's user setup supplies the TFT_/pin macros
# main.cpp expects; that header has no includes of its own, so it's safe
# to pull in here. No board macro is defined (no CYD35, no AWOK), which
# selects the same plain XPT2046 path the real cyd board takes.
LIVE_SRCS := $(SRC)/main.cpp \
             $(SRC)/cap_touch.cpp \
             $(SRC)/touch_cal.cpp \
             $(SIM_DIR)/main_live.cpp \
             $(SIM_DIR)/detection_sim.cpp \
             $(SIM_DIR)/updater_screen_sim.cpp \
             $(SRC)/clock.cpp
# -include Arduino.h mirrors what the Arduino build system does for
# every translation unit: cap_touch.cpp and friends call pinMode/delay
# without including it themselves and rely on that being implicit.
LIVE_FLAGS := -include $(SIM_DIR)/Arduino.h -include $(INC)/cyd_user_setup.h \
              -DSQUACHSIM_SERIAL_IN=1 -DBOOT_SIGNAL=1
# clock.cpp is compiled again for the live build, the one place Serial reads
# console lines (SQUACHSIM_SERIAL_IN, sim/Arduino.h). Its console commands
# name globals that only main.cpp defines, so the one-shot renderer keeps the
# shared copy, where Serial never has input.
LIVE_UI_OBJS = $(filter-out $(OBJ_DIR)/ui/clock.o,$(UI_OBJS))

# ---- WebAssembly ----------------------------------------------------
# The same sources as squachsim-live, compiled for the browser. The port
# is small only because every platform dependency already lives behind a
# shim header here: no threads, no sockets, no filesystem, and the
# framebuffer was already a plain array. main_wasm.cpp swaps the native
# harness's stdin/stdout protocol for exported functions.
#
# Needs emsdk on PATH:  source ~/emsdk/emsdk_env.sh
WASM_SRCS := $(UI_SRCS) \
             $(SRC)/main.cpp \
             $(SRC)/cap_touch.cpp \
             $(SRC)/touch_cal.cpp \
             $(SIM_DIR)/main_wasm.cpp \
             $(SIM_DIR)/detection_sim.cpp \
             $(SIM_DIR)/updater_screen_sim.cpp \
             $(SENSE_SRCS)
WASM_DIR  := web
WASM_OUT  := $(WASM_DIR)/squachsim.js
# -Os over -O2: this ships over the wire, and the emulator spends its
# time waiting on requestAnimationFrame rather than on compute.
# ALLOW_MEMORY_GROWTH because the frame sprite is allocated at runtime.
#
# NOTE: no -sEXPORT_ES6 here, so the output is a CLASSIC script that
# assigns a global (var SquachSim = ...) and has no ES exports. web/
# index.html must therefore load it with a plain <script src>, not an
# `import` -- an import of a file with no exports fails at module link
# time, so nothing in the page runs and it silently sits on its
# "booting" placeholder with a black canvas. If you add -sEXPORT_ES6=1,
# change index.html back to an import in the same commit.
# -DSQUACH_MESH=1 as the native build has it. It was missing, so the web
# emulator compiled every SquachMesh screen out and never showed the feature
# that every shipping board has had since v1.5.23.
# -DSQUACHSIM_BOOT=1 compiles POCKET MODE in and gives the page sw_boot, so
# the BOOT button drawn on the board does what the real one does.
# -DSENSE_CYD_APP=1: HUMAN SENSING, in every board's build since v1.42.0, so
# here too, on the fake engine in sim/sense_cyd_sim.cpp (DEMO). It was left out
# while sensing was lab-only and v1.42.0's emulator shipped without it: the
# web build has to carry every feature the release does.
# -Os keeps the website's download small; the phone app builds with -O3 for speed.
WASM_OPT ?= -Os
WASM_FLAGS := -std=c++17 $(WASM_OPT) -I$(SIM_DIR) -I$(INC) -DSQUACH_MESH=1 -DSQUACHSIM_BOOT=1 -DSENSE_CYD_APP=1 -DBOOT_SIGNAL=1 \
              -Wno-unused-parameter \
              -include $(SIM_DIR)/Arduino.h \
              -include $(INC)/cyd_user_setup.h \
              -sALLOW_MEMORY_GROWTH=1 \
              -sMODULARIZE=1 -sEXPORT_NAME=SquachSim \
              -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,HEAPU8,UTF8ToString,stringToUTF8,lengthBytesUTF8 \
              -sENVIRONMENT=web,node \
              --closure 0

# The version the browser emulator's boot screen and console print. A board
# gets it from extra_script.py (git describe); without it here the emulator
# said "unknown" and read as a stale build. The release workflow passes the
# tag it is building.
WASM_VERSION ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo unknown)
WASM_FLAGS   += -DFIRMWARE_VERSION='"$(WASM_VERSION)"'

BIN      := squachsim
LIVE_BIN := squachsim-live

# Objects live in build/, split by flag set: ui/ for the shared UI
# sources (same flags in both binaries, compiled once), sim/ for the
# one-shot renderer's own files, live/ for the ones that need the
# board's user setup -include'd. detection_sim.cpp is in two of those
# with different flags, which is why the split is by directory rather
# than by name.
OBJ_DIR  := build
UI_OBJS   := $(patsubst %.cpp,$(OBJ_DIR)/ui/%.o,$(notdir $(UI_SRCS)))
SIM_OBJS  := $(patsubst %.cpp,$(OBJ_DIR)/sim/%.o,$(notdir $(SIM_SRCS)))
LIVE_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/live/%.o,$(notdir $(LIVE_SRCS)))
SENSE_OBJS := $(patsubst %.cpp,$(OBJ_DIR)/sense/%.o,$(notdir $(SENSE_SRCS)))
DEPS      := $(UI_OBJS:.o=.d) $(SIM_OBJS:.o=.d) $(LIVE_OBJS:.o=.d) $(SENSE_OBJS:.o=.d)

# Where a .cpp can come from. make looks in this directory first (the
# cwd always wins over vpath), then the firmware tree -- so a file here
# that shared a name with one in src/ would silently shadow it. None do
# today; the guard keeps it that way.
vpath %.cpp $(SRC) $(SIM_DIR) $(SRC)/sense_cyd $(SRC)/alley
CLASH := $(filter $(notdir $(wildcard $(SIM_DIR)/*.cpp)),$(notdir $(wildcard $(SRC)/*.cpp)))
ifneq ($(CLASH),)
$(error same basename in $(SRC) and $(SIM_DIR), vpath would pick the wrong one: $(CLASH))
endif

all: $(BIN) $(LIVE_BIN)
live: $(LIVE_BIN)
wasm: $(WASM_OUT)

# The T-Deck Plus, for the web page's T-Deck: the same firmware built as the
# board is (-DTDECK_PLUS, -DSQUACH_LORA), so its LORA page, chats, DMs and
# keyboard are the real ones. sim/lora_sim.cpp is the radio (a made-up band
# around Bluff Creek) and sim/gt911_sim.cpp the touch chip. SQUACHSIM leaves
# out what a browser cannot do: the speaker and POWER OFF (include/sound.h).
# No BOOT button: the T-Deck's POCKET MODE is not wired on the board either.
# Its wardrive log is the flash store (wardrive.cpp, WD_FLASH), 16 sectors of
# RAM here, as on the watch.
WASM_TDECK_OUT  := $(WASM_DIR)/squachsim-tdeck.js
WASM_TDECK_SRCS := $(UI_SRCS) $(SRC)/main.cpp $(SRC)/cap_touch.cpp $(SRC)/touch_cal.cpp \
             $(SRC)/ui_lorahome.cpp $(SRC)/ui_lorasettings.cpp $(SRC)/ui_lorachat.cpp \
             $(SRC)/lora_profiles.cpp $(SRC)/lora_crypto.cpp $(SRC)/lora_meshtastic.cpp \
             $(SRC)/lora_meshcore.cpp $(SRC)/lora_channels.cpp $(SRC)/wardrive.cpp \
             $(SIM_DIR)/lora_sim.cpp $(SIM_DIR)/gt911_sim.cpp $(SIM_DIR)/main_wasm.cpp $(SIM_DIR)/detection_sim.cpp $(SIM_DIR)/updater_screen_sim.cpp \
             $(SENSE_SRCS)
WASM_TDECK_FLAGS := $(filter-out -DSQUACHSIM_BOOT=1,$(WASM_FLAGS)) \
             -DTDECK_PLUS=1 -DSQUACH_LORA=1 -DCYD_GPS=1 -DSQW_RING=1 -DSQUACHSIM=1

wasm-tdeck: $(WASM_TDECK_OUT)

$(WASM_TDECK_OUT): $(WASM_TDECK_SRCS) $(wildcard $(SIM_DIR)/*.h) $(wildcard $(INC)/*.h)
	@command -v em++ >/dev/null || { echo "em++ not found -- run: source ~/emsdk/emsdk_env.sh"; exit 1; }
	@mkdir -p $(WASM_DIR)
	em++ $(WASM_TDECK_FLAGS) -sEXPORT_NAME=SquachSimTDeck -o $@ $(WASM_TDECK_SRCS)

# The T-Watch S3 and the Cardputer ADV, built as the boards are, for the
# page's watch and Cardputer. The watch has its own screens, the crown
# (sim/XPowersLib.h stands in for its power chip, which reads it) and LoRa
# listening on the same made-up band as the T-Deck; its touch falls back to
# the CYD's path here, as its FT6336 does not answer. The Cardputer has no
# touch at all: its keyboard drives a cursor (sw_cardkey).
WASM_TWATCH_OUT  := $(WASM_DIR)/squachsim-twatch.js
WASM_TWATCH_SRCS := $(UI_SRCS) $(SRC)/main.cpp $(SRC)/cap_touch.cpp $(SRC)/touch_cal.cpp \
             $(SRC)/ui_lorahome.cpp $(SRC)/ui_lorasettings.cpp $(SRC)/ui_lorachat.cpp \
             $(SRC)/lora_profiles.cpp $(SRC)/lora_crypto.cpp $(SRC)/lora_meshtastic.cpp \
             $(SRC)/lora_meshcore.cpp $(SRC)/lora_channels.cpp \
             $(SRC)/wardrive.cpp $(SIM_DIR)/lora_sim.cpp $(SIM_DIR)/main_wasm.cpp $(SIM_DIR)/detection_sim.cpp $(SIM_DIR)/updater_screen_sim.cpp \
             $(SENSE_SRCS)
WASM_TWATCH_FLAGS := $(filter-out -DSQUACHSIM_BOOT=1,$(WASM_FLAGS)) \
             -DTWATCH_S3=1 -DSQUACH_LORA=1 -DSQW_RING=1 -DSQUACHSIM=1

wasm-twatch: $(WASM_TWATCH_OUT)

$(WASM_TWATCH_OUT): $(WASM_TWATCH_SRCS) $(wildcard $(SIM_DIR)/*.h) $(wildcard $(INC)/*.h)
	@command -v em++ >/dev/null || { echo "em++ not found -- run: source ~/emsdk/emsdk_env.sh"; exit 1; }
	@mkdir -p $(WASM_DIR)
	em++ $(WASM_TWATCH_FLAGS) -sEXPORT_NAME=SquachSimTWatch -o $@ $(WASM_TWATCH_SRCS)

WASM_CARD_OUT  := $(WASM_DIR)/squachsim-cardputer.js
WASM_CARD_SRCS := $(WASM_SRCS)
WASM_CARD_FLAGS := $(filter-out -DSQUACHSIM_BOOT=1,$(WASM_FLAGS)) \
             -DCARDPUTER_ADV=1 -DSQW_SMALL=1 -DSQW_RING=1 -DSQUACHSIM=1

wasm-cardputer: $(WASM_CARD_OUT)

$(WASM_CARD_OUT): $(WASM_CARD_SRCS) $(wildcard $(SIM_DIR)/*.h) $(wildcard $(INC)/*.h)
	@command -v em++ >/dev/null || { echo "em++ not found -- run: source ~/emsdk/emsdk_env.sh"; exit 1; }
	@mkdir -p $(WASM_DIR)
	em++ $(WASM_CARD_FLAGS) -sEXPORT_NAME=SquachSimCardputer -o $@ $(WASM_CARD_SRCS)

# Every browser build the web page loads.
wasm-all: wasm wasm-tdeck wasm-twatch wasm-cardputer

$(WASM_OUT): $(WASM_SRCS) $(wildcard $(SIM_DIR)/*.h) $(wildcard $(INC)/*.h)
	@command -v em++ >/dev/null || { echo "em++ not found -- run: source ~/emsdk/emsdk_env.sh"; exit 1; }
	@mkdir -p $(WASM_DIR)
	em++ $(WASM_FLAGS) -o $@ $(WASM_SRCS)

$(OBJ_DIR)/ui/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR)/sim/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SIM_FLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR)/live/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(LIVE_FLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR)/sense/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SIM_FLAGS) -DSENSE_CYD_APP=1 -DSENSE_RICH_SIM=1 -MMD -MP -c -o $@ $<

$(BIN): $(UI_OBJS) $(SIM_OBJS) $(SENSE_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ -lm

$(LIVE_BIN): $(LIVE_UI_OBJS) $(LIVE_OBJS)
	$(CXX) $(CXXFLAGS) $(LIVE_FLAGS) -o $@ $^ -lm

-include $(DEPS)

shots: $(BIN)
	@mkdir -p out
	./$(BIN) clear    out/clear.png
	./$(BIN) log      out/log.png
	./$(BIN) alert    out/alert.png
	./$(BIN) settings out/settings.png

clean:
	rm -f $(BIN) $(LIVE_BIN)
	rm -rf $(OBJ_DIR)
	# Leftovers from the old single-shot build, which Apple clang gave
	# debug bundles; the object build never makes them.
	rm -rf $(BIN).dSYM $(LIVE_BIN).dSYM
	rm -rf out .nvs $(WASM_DIR)/squachsim.js $(WASM_DIR)/squachsim.wasm $(WASM_DIR)/squachsim-*.js $(WASM_DIR)/squachsim-*.wasm

.PHONY: all live wasm shots clean
