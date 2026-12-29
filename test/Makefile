# DSQWatch — host tests.
#
# The firmware's decoders are pure arithmetic over byte buffers with no
# radio behind them, which means they can be tested on a desktop against
# hand-built packets. That is worth doing precisely because the
# alternative is standing in a field with a drone: an endianness slip in
# a coordinate field produces a plausible-looking wrong answer, not a
# crash, and nothing on the device would ever tell you.
#
#   make          # build and run everything
#   make clean
#
# Include path mirrors sim/Makefile: the sim directory comes first so
# <Arduino.h> and friends resolve to its shims rather than to an ESP32
# core that is not installed on a build machine.
#
# Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
# https://github.com/skizzophrenic/SquachWatch-CYD
# Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

SRC  := ../src
INC  := ../include
SIM  := ../sim
OUT  := out

CXX      ?= g++
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter \
            -I$(SIM) -I$(INC)

TESTS := hunt_meter_test remote_id_test ibeacon_test signatures_test emitter_roundtrip_test ignore_list_test hacker_test pwnagotchi_test shim_fidelity_test device_info_test todo_test blackbox_test autoquiet_test framepush_test push_panel_test touchfit_test logindex_test regulars_test spam_test sd_row_test clock_text_test rawkind_test huntswap_test adfields_test myalerts_test places_test musthear_test watchlist_test scansmall_test serial_hello_test save_file_test list_scroll_test fastmem_test

# Only the units under test get linked in. Pulling the whole firmware
# would drag in TFT_eSPI, NimBLE and the UI, and a test that needs a
# display driver to check a coordinate is not a test anybody runs.
remote_id_test_SRCS          := $(SRC)/remote_id.cpp
# HUNT's meter and channel choice: a header on its own.
hunt_meter_test_SRCS         :=
ibeacon_test_SRCS            := $(SRC)/signatures.cpp
signatures_test_SRCS         := $(SRC)/signatures.cpp
emitter_roundtrip_test_SRCS  := $(SRC)/remote_id.cpp
ignore_list_test_SRCS        := $(SRC)/ignore_list.cpp
myalerts_test_SRCS           := $(SRC)/my_alerts.cpp
hacker_test_SRCS             := $(SRC)/signatures.cpp
pwnagotchi_test_SRCS         := $(SRC)/signatures.cpp
# The pages against the signature tables and the emulator's profiles.
device_info_test_SRCS        := $(SRC)/device_info.cpp $(SRC)/signatures.cpp
todo_test_SRCS               := $(SRC)/device_info.cpp $(SRC)/signatures.cpp
# The rings, on the emulator's RAM flash. The two clock calls it makes are
# stubbed in the test.
blackbox_test_SRCS           := $(SRC)/blackbox.cpp
blackbox_test_FLAGS          := -DBLACKBOX_TEST
# The list under LOG and SCAN: a header, nothing to link.
list_scroll_test_SRCS        :=
# One LOG row per device, over the same RAM flash.
logindex_test_SRCS           := $(SRC)/blackbox.cpp $(SRC)/log_index.cpp
# The neighbours table; the clock is stubbed.
regulars_test_SRCS           := $(SRC)/regulars.cpp $(SRC)/watch_list.cpp
watchlist_test_SRCS          := $(SRC)/watch_list.cpp
scansmall_test_SRCS          := $(SRC)/scan_small.cpp
# Places, the trail over them, and the AirTag status byte it reads.
places_test_SRCS             := $(SRC)/places.cpp $(SRC)/signatures.cpp
autoquiet_test_SRCS       := $(SIM)/detection_sim.cpp $(SRC)/watch_list.cpp $(SRC)/detection_watch.cpp $(SRC)/remote_id.cpp $(SRC)/places.cpp
serial_hello_test_SRCS       :=
huntswap_test_SRCS           := $(SIM)/detection_sim.cpp $(SRC)/watch_list.cpp $(SRC)/detection_watch.cpp $(SRC)/remote_id.cpp $(SRC)/places.cpp
# Header-only, both: the colour arithmetic the overlapped frame push
# builds its table from is inline in frame_push.h, and the shim under
# test IS sim/TFT_eSPI.h.
framepush_test_SRCS          :=
# The classic boards' push itself, against a pretend panel.
push_panel_test_SRCS         :=
shim_fidelity_test_SRCS      :=
# The touch mapping is plain arithmetic in touch_fit.h.
touchfit_test_SRCS           :=
# The catches that must never be missed: must_hear.h, and the engine's debt.
musthear_test_SRCS           := $(SIM)/detection_sim.cpp $(SRC)/watch_list.cpp $(SRC)/detection_watch.cpp $(SRC)/remote_id.cpp $(SRC)/places.cpp
# The flood rules are plain arithmetic in spam_watch.h.
spam_test_SRCS               :=
# The SD log's row.
sd_row_test_SRCS             := $(SRC)/sd_row.cpp
# SET CLOCK's text: a header.
clock_text_test_SRCS         :=
# The save on the SD card: what may go in it, and its format.
save_file_test_SRCS          := $(SRC)/save_file.cpp

# SquachEmit's shot lists against the tables here, when that repository sits
# beside this one (I:\GitHub\SquachWatch-CYD\SquachEmit on the bench). CI
# checks out only this repository, so there the test simply is not built.
EMIT := ../../SquachEmit
ifneq ($(wildcard $(EMIT)/src/emit_shots.cpp),)
TESTS += emitter_sync_test
emitter_sync_test_SRCS       := $(SRC)/signatures.cpp $(EMIT)/src/emit_shots.cpp $(EMIT)/src/emit_data.cpp
emitter_sync_test_FLAGS      := -I$(EMIT)/include
endif

# The angle step under every sinf() and cosf() on the boards (slim_link.cpp).
TESTS += quick_angle_test

.PHONY: all clean
all: $(addprefix run-,$(TESTS))

$(OUT):
	@mkdir -p $(OUT)

define TEST_rule
$(OUT)/$(1): $(1).cpp $$($(1)_SRCS) | $(OUT)
	@$$(CXX) $$(CXXFLAGS) $$($(1)_FLAGS) -o $$@ $$< $$($(1)_SRCS)

.PHONY: run-$(1)
run-$(1): $(OUT)/$(1)
	@./$(OUT)/$(1)
endef

$(foreach t,$(TESTS),$(eval $(call TEST_rule,$(t))))

clean:
	@rm -rf $(OUT)

# It compiles the push into itself. Down here, or it would be the default target.
$(OUT)/push_panel_test: $(SRC)/frame_push.cpp ../include/frame_push.h
