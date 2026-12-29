# DSQWatch PC emulator.
#
# Builds DSQWatch's real UI/rendering sources natively against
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
#
# Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
# https://github.com/skizzophrenic/SquachWatch-CYD
# Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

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
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wno-unused-parameter $(EXTRA_CXXFLAGS) \
            -I$(SIM_DIR) -I$(INC)

UI_SRCS  := $(SRC)/theme.cpp \
            $(SRC)/page_ui.cpp \
            $(SRC)/boot_count.cpp \
            $(SRC)/ui_ask.cpp \
            $(SRC)/ui_beaconwarn.cpp \
            $(SRC)/settings.cpp \
            $(SRC)/signatures.cpp \
            $(SRC)/remote_id.cpp \
            $(SRC)/clock.cpp \
            $(SRC)/blackbox.cpp \
            $(SRC)/fastmem.cpp \
            $(SRC)/log_index.cpp \
            $(SRC)/regulars.cpp \
            $(SRC)/watch_list.cpp \
            $(SRC)/detection_watch.cpp \
            $(SRC)/places.cpp \
            $(SRC)/detection_info.cpp \
            $(SRC)/info_card.cpp \
            $(SRC)/device_info.cpp \
            $(SRC)/ui_clear.cpp \
            $(SRC)/ui_light.cpp \
            $(SRC)/status_light.cpp \
            $(SRC)/ui_log.cpp \
            $(SRC)/ui_alert.cpp \
            $(SRC)/ui_settings.cpp \
            $(SRC)/ui_boot.cpp \
            $(SRC)/ui_colorcheck.cpp \
            $(SRC)/ui_diagnostics.cpp \
            $(SRC)/ui_zone.cpp \
            $(SRC)/ui_hunt.cpp \
            $(SRC)/ui_serious.cpp \
            $(SRC)/ignore_list.cpp \
            $(SRC)/ui_detfilter.cpp \
             $(SRC)/ui_ignorelist.cpp $(SRC)/ui_watchlist.cpp $(SRC)/ui_notice.cpp $(SRC)/ui_busy.cpp $(SRC)/plain_words.cpp \
            $(SRC)/ui_rawscan.cpp \
            $(SRC)/ui_keyboard.cpp \
            $(SRC)/ui_myalerts.cpp \
            $(SRC)/my_alerts.cpp \
            $(SRC)/frame_push.cpp \
            $(SRC)/frame_prof.cpp \
            $(SRC)/fast_sprite.cpp \
            $(SRC)/sd_row.cpp \
            $(SRC)/save_file.cpp \
            $(SRC)/sd_save.cpp

# touch_cal.cpp for the touchcal screen, which runs the real calibration flow
# with a scripted finger. Only here: the live build already compiles it.
SIM_SRCS := $(SIM_DIR)/main_sim.cpp $(SIM_DIR)/detection_sim.cpp $(SRC)/touch_cal.cpp

# The interactive target additionally compiles the firmware's real
# main.cpp -- its actual setup()/loop(), state machine, gesture handling
# and touch mapping -- plus the touch calibration main.cpp includes.
# detection.cpp/sd_log.cpp stay replaced by detection_sim.cpp (radios).
#
# -include of the board's user setup supplies the TFT_/pin macros
# main.cpp expects; that header has no includes of its own, so it's safe
# to pull in here. No board macro is defined (no CYD35), which
# selects the same plain XPT2046 path the real cyd board takes.
LIVE_SRCS := $(SRC)/main.cpp \
             $(SRC)/touch_cal.cpp \
             $(SIM_DIR)/main_live.cpp \
             $(SIM_DIR)/detection_sim.cpp \
             $(SRC)/clock.cpp
# -include Arduino.h mirrors what the Arduino build system does for
# every translation unit: touch_cal.cpp and friends call pinMode/delay
# without including it themselves and rely on that being implicit.
LIVE_FLAGS := -include $(SIM_DIR)/Arduino.h -include $(INC)/cyd_user_setup.h \
              -DSQUACHSIM_SERIAL_IN=1
# clock.cpp is compiled again for the live build, the one place Serial reads
# console lines (SQUACHSIM_SERIAL_IN, sim/Arduino.h). Its console commands
# name globals that only main.cpp defines, so the one-shot renderer keeps the
# shared copy, where Serial never has input.
LIVE_UI_OBJS = $(filter-out $(OBJ_DIR)/ui/clock.o,$(UI_OBJS))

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
DEPS      := $(UI_OBJS:.o=.d) $(SIM_OBJS:.o=.d) $(LIVE_OBJS:.o=.d)

# Where a .cpp can come from. make looks in this directory first (the
# cwd always wins over vpath), then the firmware tree -- so a file here
# that shared a name with one in src/ would silently shadow it. None do
# today; the guard keeps it that way.
vpath %.cpp $(SRC) $(SIM_DIR)
CLASH := $(filter $(notdir $(wildcard $(SIM_DIR)/*.cpp)),$(notdir $(wildcard $(SRC)/*.cpp)))
ifneq ($(CLASH),)
$(error same basename in $(SRC) and $(SIM_DIR), vpath would pick the wrong one: $(CLASH))
endif

all: $(BIN) $(LIVE_BIN)
live: $(LIVE_BIN)

$(OBJ_DIR)/ui/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR)/sim/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(OBJ_DIR)/live/%.o: %.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(LIVE_FLAGS) -MMD -MP -c -o $@ $<

$(BIN): $(UI_OBJS) $(SIM_OBJS)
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
	rm -rf out .nvs

.PHONY: all live shots clean
