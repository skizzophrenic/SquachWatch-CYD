# Stamps the current git tag/commit into the firmware as FIRMWARE_VERSION,
# shown on the Diary screen (see src/ui_diary.cpp). Falls back to "unknown"
# if git isn't available or this isn't a git checkout at all -- never
# breaks the build over a missing version string.
Import("env")
import os
import subprocess


def get_version():
    # A bench override: SQW_VERSION=9.9.9 makes a build claim a version, so a
    # squad update nudge from it counts as newer on a board built from the
    # same tree. Never set in a release build.
    forced = os.environ.get("SQW_VERSION", "").strip()
    if forced:
        return forced
    try:
        v = subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            stderr=subprocess.DEVNULL,
        ).decode().strip()
        return v if v else "unknown"
    except Exception:
        return "unknown"


env.Append(BUILD_FLAGS=['-DFIRMWARE_VERSION=\\"%s\\"' % get_version()])

# The environment name, as SQW_ENV. A Bluetooth update is signed for exactly one
# build and the board checks the signature against its own name, so an image
# for a different board -- a different display driver, say -- is refused
# rather than installed as a white screen. See include/ota_ble.h.
env.Append(BUILD_FLAGS=['-DSQW_ENV=\\"%s\\"' % env["PIOENV"]])

# The WiFi move (include/ota_move.h). A classic board's two-slot build moves
# itself onto the updater layout during a WiFi update when that board has a
# new-layout twin: [env:<name>-next] in platformio.ini (the 2.8in ST7789's
# is cyd-next, from before the others, so the plain 40 MHz cyd's is
# cyd-std-next). The twin is the build it installs.
# Not in the twin itself, nor in the updater.
_MOVE_TWIN = {"cyd-fast": "cyd-next", "cyd": "cyd-std-next"}
def _move_target():
    me = env["PIOENV"]
    if os.environ.get("SQW_UPDATER", "").strip() == "1": return None
    cfg = env.GetProjectConfig()
    part = cfg.get("env:" + me, "board_build.partitions", "")
    if os.path.basename(str(part)) != "partitions_ota.csv": return None
    twin = _MOVE_TWIN.get(me, me + "-next")
    return twin if cfg.has_section("env:" + twin) else None
_mt = _move_target()
if _mt:
    env.Append(BUILD_FLAGS=['-DSQW_MOVE_TO=\\"%s\\"' % _mt])
    print("WiFi move: this build moves the board to %s" % _mt)

# The Cold Open boot intro and the broadcast update screen (BOOT_SIGNAL,
# updater_screen.cpp) are in every SquachWatch build except the old classic
# two-slot table, which has no room for the art (its twin has them), and the
# updater itself (which draws the broadcast its own way).
def _old_classic():
    part = env.GetProjectConfig().get("env:" + env["PIOENV"], "board_build.partitions", "")
    return os.path.basename(str(part)) == "partitions_ota.csv"
if os.environ.get("SQW_UPDATER", "").strip() != "1" and not _old_classic() \
        and not any("BOOT_SIGNAL" in str(f) for f in env.get("BUILD_FLAGS", [])):
    env.Append(BUILD_FLAGS=["-DBOOT_SIGNAL=1"])

# The old classic two-slot build is only a stepping stone now (2026-12-15):
# the flasher installs the updater layout, and a board still on the old one
# takes this build over WiFi just to make the move (SQW_MOVE_TO above). New
# features are built for the updater layout and left out of this one with
# #if !defined(SQW_STEPPING_STONE), so it never runs out of room.
if os.environ.get("SQW_UPDATER", "").strip() != "1" and _old_classic():
    env.Append(BUILD_FLAGS=["-DSQW_STEPPING_STONE=1"])

# On the updater layout SquachWatch borrows the updater's copy of the Max
# Headroom close-ups instead of carrying its own (updater_screen.cpp,
# findShared) and of the shelf, the show's faces and more (art_shelf.h):
# about 80 KB and 133 KB back on every classic board.
def _updater_layout():
    part = env.GetProjectConfig().get("env:" + env["PIOENV"], "board_build.partitions", "")
    return os.path.basename(str(part)) in ("partitions_updater.csv", "partitions_updater_8mb.csv")
if os.environ.get("SQW_UPDATER", "").strip() != "1" and _updater_layout():
    env.Append(BUILD_FLAGS=["-DSQW_SHARE_HEADS=1"])

# C++ exceptions off, for everything this build compiles: our code, the
# Arduino core and the libraries built from source. The framework turns them
# on, and that keeps an unwind table for every function so a throw can find
# its way to a catch -- but there is no catch anywhere in the firmware (a
# build with them off would refuse to compile one), so a throw has only ever
# ended in abort() and a restart, and still does. The tables were 61.7 KB of
# the 3.2in build (measured 2026-10-06). -fno-exceptions goes last, so it
# wins over the framework's -fexceptions (as a build flag: CXXFLAGS from
# a pre: script land before the framework's and lose). C accepts it too.
env.Append(BUILD_FLAGS=["-fno-exceptions"])

# The updater (src/updater_main.cpp, partitions_updater*.csv): the same
# environment built as the small install-only program instead of SquachWatch.
#   SQW_UPDATER=1 PLATFORMIO_BUILD_DIR=.pio/updater pio run -e cyd-fast
# Same screen setup and signs-for name as the board's SquachWatch; only the
# updater's own file and the install core are compiled.
if os.environ.get("SQW_UPDATER", "").strip() == "1":
    env.Append(BUILD_FLAGS=["-DSQW_UPDATER=1"])
    env.Replace(SRC_FILTER=["-<*>", "+<updater_main.cpp>", "+<updater_screen.cpp>", "+<ota_core.cpp>", "+<art_shelf.cpp>", "+<slim_link.cpp>"])
    # Sized against its own slot (1 MB; 1.5 on the C5s), not SquachWatch's (app_partition_name).
    env.BoardConfig().update("build.app_partition_name", "updater")
# A check on each packet the ESP32-S3's WiFi library takes off the radio (src/wifi_guard.cpp has the
# why): this build links a copy of libpp.a whose table of packet routines has ours in one place.
# The copy's folder goes in front of the framework's own, which is added later. The updater never
# reads the signal.
if os.environ.get("SQW_UPDATER", "").strip() != "1" and env.BoardConfig().get("build.mcu", "") == "esp32s3":
    import shutil
    _tool = os.path.join(env.PioPlatform().get_package_dir("toolchain-xtensa-esp32s3"), "bin", "xtensa-esp32s3-elf-")
    _dir = os.path.join(env.subst("$BUILD_DIR"), "wifi_guard")
    os.makedirs(_dir, exist_ok=True)
    shutil.copyfile(os.path.join(env.PioPlatform().get_package_dir("framework-arduinoespressif32"), "tools", "sdk", "esp32s3", "lib", "libpp.a"),
                    os.path.join(_dir, "libpp.a"))
    subprocess.check_call([_tool + "ar", "x", "libpp.a", "wdev.o"], cwd=_dir)
    subprocess.check_call([_tool + "objcopy", "--redefine-sym", "wDev_ProcessRxSucData=sqw_wifi_packet", "wdev.o"], cwd=_dir)
    subprocess.check_call([_tool + "objcopy", "--weaken-symbol=sqw_wifi_packet", "wdev.o"], cwd=_dir)
    subprocess.check_call([_tool + "ar", "r", "libpp.a", "wdev.o"], cwd=_dir)
    env.Prepend(LIBPATH=[_dir])
    env.Append(BUILD_FLAGS=["-DSQW_WIFI_GUARD=1"])
# No lock around a function-local static's first use: ~4.7 KB of guard code
# (measured 2026-12-02). The screens run on the loop task; the statics in the
# radio callbacks are plain data, not constructed objects.
env.Append(CXXFLAGS=["-fno-threadsafe-statics"])
# Link-time optimisation for everything compiled from source: our files, the
# Arduino core and the libraries (TFT_eSPI, NimBLE...). The linker inlines
# and drops across all of them. -41 KB on the 2.8in for our sources alone,
# -12 KB more with the core and libraries in (measured 2026-12-02). The
# ESP-IDF .a files are prebuilt and untouched. Fat objects keep plain code
# beside the optimiser's, for anything that reads them. Assembly stays as it
# is. The framework appends -fno-lto to the LINK after this script's flags,
# so lto_post.py (post:) puts -flto back; see platformio.ini's extra_scripts.
#
# TIGHT, on the ESP32 and the ESP32-S3: jumps land wherever they land. The
# assembler and the linker otherwise pad and widen instructions to bring each
# jump's target to the start of a word, a cycle saved for the bytes of flash
# it takes to fetch: code that is mostly run once a picture loses by it.
TIGHT = ["-mno-target-align"] if env.BoardConfig().get("build.mcu", "") in ("esp32", "esp32s2", "esp32s3") else []
SLIM_DRAW = ["-freciprocal-math", "-fno-reorder-blocks", "-ftree-switch-conversion", "-frename-registers",
             "-fno-tree-dominator-opts"] if env.BoardConfig().get("build.mcu", "") == "esp32" and _updater_layout() else []
DRAWS = ("ui_signal", "ui_clear", "ui_desk", "ui_log", "ui_alert", "ui_settings", "ui_outfit", "squachy", "theme", "pet",
         "clock", "alert_skin", "police_card", "mesh_ui")
def _lto(env, node):
    if not str(node).endswith((".c", ".cpp", ".cc")):
        return node
    cxx = env["CXXFLAGS"] + ["-flto", "-ffat-lto-objects"]
    # Alley Cat's cat (src/alley/) is her MeowKit code, written for C++17
    # (std::clamp, inline variables). Only those files get it; the rest of
    # the firmware keeps the framework's standard.
    if "/alley/" in str(node).replace("\\", "/"):
        cxx = [f for f in cxx if not f.startswith("-std=")] + ["-std=gnu++17"]
    # DRAWING, on the classic boards: smaller for the same pictures. A division by a fixed number is
    # one multiply (831 of them went through the C library), a table answers a switch that only
    # looks a value up, and the framework's block shuffling is off. By name, so that what listens,
    # measures and decides (detection, trail, HUMAN SENSING, LoRa, GPS) is built as it always was.
    draw = SLIM_DRAW if os.path.basename(str(node)).startswith(DRAWS) and "/src/" in "/" + str(node).replace("\\", "/") else []
    # -fno-caller-saves: a value that has to live through a call stays put, not saved
    # and fetched again round each one. Our drawing code is mostly calls: 7 KB less, and quicker.
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + ["-flto", "-ffat-lto-objects", "-fno-caller-saves"] + TIGHT + draw,
                      CXXFLAGS=cxx)
env.AddBuildMiddleware(_lto, "*")
env.Append(LINKFLAGS=["-flto", "-Os", "-ffat-lto-objects"] + TIGHT + (["-Wl,--size-opt"] if TIGHT else []))

# The exception runtime itself, 13 KB of it (measured 2026-12-02): a throw is
# abort() here (above), so say so at the link. Every entry point of the C++
# exception runtime, the stack unwinder and the standard library's throw
# helpers becomes abort, and none of that code is linked. Not the frame-table
# registry (unwind-dw2-fde): the framework's startup calls into it at boot.
env.Append(LINKFLAGS=["-Wl,--defsym,%s=abort" % s for s in (
    "__cxa_throw", "__cxa_allocate_exception", "__cxa_free_exception",
    "__cxa_begin_catch", "__cxa_end_catch", "__cxa_rethrow", "__cxa_call_unexpected",
    "__gxx_personality_v0", "_Unwind_Resume", "_Unwind_RaiseException", "_Unwind_Resume_or_Rethrow",
    "_ZSt19__throw_logic_errorPKc", "_ZSt20__throw_length_errorPKc", "_ZSt25__throw_bad_function_callv", "_ZSt17__throw_bad_allocv", "_ZSt24__throw_invalid_argumentPKc", "_ZSt20__throw_out_of_rangePKc", "_ZSt24__throw_out_of_range_fmtPKcz", "_ZSt16__throw_bad_castv",
)])

# Library code that is linked and never run, left out of the updater-layout
# classic boards, SquachWatch and the updater alike: three of the C library's
# four printf engines, the hotspot half of WiFi, IPv6 and the phone apps'
# WiFi setup. See src/slim_link.cpp.
if env.BoardConfig().get("build.mcu", "") == "esp32" and _updater_layout():
    env.Append(BUILD_FLAGS=["-DSQW_SLIM_LINK=1"] + ([] if os.environ.get("SQW_UPDATER", "").strip() == "1" else ["-DSQW_NEAR_TEXT=1"]))
    env.Append(LINKFLAGS=["-Wl,--defsym,%s=%s" % p for p in [
        ("_vfprintf_r", "sqw_vfprintf_r"), ("vfprintf", "sqw_vfprintf"),
        ("_vfiprintf_r", "sqw_vfprintf_r"), ("vfiprintf", "sqw_vfprintf"),
        ("_svfiprintf_r", "_svfprintf_r"), ("__ssprint_r", "sqw_ssprint_r")] + [
        (f, "sqw_no_hotspot") for f in ("hostap_init", "hostap_deinit", "wpa_ap_join", "wpa_ap_remove", "wpa_receive",
                                          "net80211_softap_funcs_init")] + [
        (f, "sqw_no_net") for f in ("nd6_tmr", "nd6_cleanup_netif", "nd6_restart_netif", "nd6_reachability_hint",
                                      "nd6_get_destination_mtu", "mld6_stop", "mld6_report_groups", "ip6addr_aton",
                                      "ip6_route", "ip6_select_source_address", "ip6_chksum_pseudo", "icmp6_dest_unreach",
                                      "netif_ip6_addr_set", "netif_ip6_addr_set_state",
                                      "esp_smartconfig_stop", "wifi_prov_mgr_deinit")] + [
        (f, "sqw_no_route") for f in ("ip6_output_if", "ip6_output_if_src", "ethip6_output", "netif_get_ip6_addr_match",
                                        "mld6_joingroup", "mld6_joingroup_netif", "mld6_leavegroup", "mld6_leavegroup_netif")] + [
        ("ip6_input", "sqw_no_ip6_input")]])

# The Arduino core's own error lines (log_e: "nvs_open failed", "xSemaphore-
# CreateMutex failed"...) off. They were on at the framework's default level,
# 158 format strings and their call sites, 9 KB and more of flash on the
# 2.8in build (measured 2026-11-14), and the firmware never reads them: its
# own reports go out through Serial.printf, which this does not touch. A
# board env that sets a level itself (the Tab5 bench builds) keeps it.
if not any("CORE_DEBUG_LEVEL" in str(f) for f in env.get("BUILD_FLAGS", [])):
    env.Append(BUILD_FLAGS=["-DCORE_DEBUG_LEVEL=0"])

# HUMAN SENSING (SETTINGS > HUMAN SENSING, src/sense_cyd/) in every build for
# an ESP32 or an ESP32-S3: the shipping boards, their variants and the bench
# builds that run the app. The ESP32-C5 boards are named one by one below (a
# port of its own, only where it has been on the bench), and not the Tab5 (no radio of its own), nor
# the CrowPanel and Tab5 bench builds that have no app. It costs ~33 KB of
# flash and ~0.3 KB of fixed RAM; its ~8.5 KB of buffers come from the heap
# only while the screen is open (v1.42.0 had them fixed, and CYDs short of
# heap went deaf).
_SENSE_SKIP = ("crowpanel7-paneltest", "crowpanel7-probe", "crowpanel7-touchtrace", "crowpanel7-native")
if env.BoardConfig().get("build.mcu", "") in ("esp32", "esp32s3") and env["PIOENV"] not in _SENSE_SKIP \
        and not env["PIOENV"].startswith("tab5") and not env["PIOENV"].startswith("crowpanel-p4"):
    env.Append(BUILD_FLAGS=["-DSENSE_CYD_APP=1"])
# The Tab5 (ESP32-P4) senses through its C6 radio (src/sense_cyd/sense_tab5.cpp);
# its bench envs (tab5-paneltest, tab5-radiotest) stay without it.
elif env["PIOENV"] in ("tab5", "crowpanel-p4"):
    env.Append(BUILD_FLAGS=["-DSENSE_CYD_APP=1"])
# The ESP32-C5 boards: the CYD engine with the C5's channel-state recipe
# (sense_cyd.cpp, CONFIG_IDF_TARGET_ESP32C5). Bench-proven on the V8 first.
elif env["PIOENV"] in ("marauder-v8", "nm-cyd-c5"):
    env.Append(BUILD_FLAGS=["-DSENSE_CYD_APP=1"])


# ---------------------------------------------------------------------------
# TFT_eSPI, ESP32-C5.
#
# The C5 processor port originated with the NM-CYD-C5 work and is
# shared by the following environments:
# NM-CYD-C5, Marauder V8, Waveshare C5 and ZLX-ESP32-2.
#
# TFT_eSPI 2.5.43 is upstream's newest release (March 2024) and has no C5
# branch, so it falls through to the plain-Xtensa processor and dies on
# VSPI_HOST and SPI_MOSI_DLEN_REG. This drops RockBase's C5 processor port
# into the copy PlatformIO downloaded and adds the two #elif lines that reach
# it. See boards/nm-cyd-c5-tft_espi/README.md.
#
# It raises rather than warns on anything unexpected. A display driver that
# silently did not get patched is a solid white screen on a board that is
# otherwise running perfectly, which is a miserable thing to debug -- far
# better for the BUILD to stop and say so.
def patch_tft_espi_for_c5(env):
    import shutil

    proj = env.subst("$PROJECT_DIR")
    src = os.path.join(proj, "boards", "nm-cyd-c5-tft_espi")
    lib = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env["PIOENV"], "TFT_eSPI")

    if not os.path.isdir(lib):
        raise Exception(
            "TFT_eSPI is not installed at %s yet, so the ESP32-C5 processor "
            "port cannot be applied. This script must run AFTER the library "
            "manager." % lib
        )

    for name in ("TFT_eSPI_ESP32_C5.c", "TFT_eSPI_ESP32_C5.h"):
        s = os.path.join(src, name)
        d = os.path.join(lib, "Processors", name)
        if not os.path.isfile(s):
            raise Exception("missing %s -- boards/nm-cyd-c5-tft_espi is incomplete" % s)
        # Copy every build: the library can be reinstalled underneath us, and
        # copying 50 KB is cheaper than the failure mode of not copying it.
        shutil.copyfile(s, d)

    # The two dispatch lines. Anchored on the C3 branch that is immediately
    # above where C5 belongs in both files.
    edits = (
        ("TFT_eSPI.h",
         '  #include "Processors/TFT_eSPI_ESP32_C3.h"\n',
         '#elif defined(CONFIG_IDF_TARGET_ESP32C5)\n'
         '  #include "Processors/TFT_eSPI_ESP32_C5.h"\n'),
        ("TFT_eSPI.cpp",
         '    #include "Processors/TFT_eSPI_ESP32_C3.c" // Tested with SPI (8-bit parallel will probably work too!)\n',
         '  #elif defined(CONFIG_IDF_TARGET_ESP32C5)\n'
         '    #include "Processors/TFT_eSPI_ESP32_C5.c"\n'),
    )
    for fname, anchor, addition in edits:
        path = os.path.join(lib, fname)
        with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
            text = f.read()
        if "TFT_eSPI_ESP32_C5" in text:
            continue                      # already patched; runs are idempotent
        if text.count(anchor) != 1:
            raise Exception(
                "%s: expected exactly one ESP32-C3 include to anchor the C5 "
                "branch to, found %d. TFT_eSPI has changed shape -- check "
                "whether it now supports the C5 on its own."
                % (fname, text.count(anchor))
            )
        text = text.replace(anchor, anchor + addition)
        with open(path, "w", encoding="utf-8", errors="surrogateescape") as f:
            f.write(text)
        print("TFT_eSPI: added ESP32-C5 branch to %s" % fname)


if env["PIOENV"] in ("nm-cyd-c5", "marauder-v8", "waveshare-c5-28", "waveshare-c5-28-gps", "ws-c5-35", "ws-c5-35-gps", "zlx-esp32-2"):
    patch_tft_espi_for_c5(env)


# ---------------------------------------------------------------------------
# TFT_eSPI, ESP32-P4. Only for the tab5 environments.
#
# The Tab5 never drives a bus through TFT_eSPI -- the library is kept as the
# TYPE the app's canvas needs (include/tab5_user_setup.h says why) -- so it
# does not need a P4 processor port at all, only something that COMPILES on
# one. Asked to build for a P4, 2.5.43 falls through to the plain-Xtensa
# processor and dies on its SPI registers, exactly as it does on the C5. The
# library's own Generic processor (plain Arduino SPI and digitalWrite) is the
# right answer here: two #elif lines route the P4 to it.
def patch_tft_espi_for_p4(env):
    lib = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env["PIOENV"], "TFT_eSPI")
    if not os.path.isdir(lib):
        raise Exception(
            "TFT_eSPI is not installed at %s yet, so the ESP32-P4 dispatch "
            "cannot be added. This script must run AFTER the library manager." % lib
        )
    edits = (
        ("TFT_eSPI.h",
         '#elif defined (ESP32)\n  #include "Processors/TFT_eSPI_ESP32.h"\n',
         '#elif defined(CONFIG_IDF_TARGET_ESP32P4)\n'
         '  #include "Processors/TFT_eSPI_Generic.h"\n'
         '  #define GENERIC_PROCESSOR\n'),
        ("TFT_eSPI.cpp",
         '#if defined (ESP32)\n  #if defined(CONFIG_IDF_TARGET_ESP32S3)\n',
         '#if defined(CONFIG_IDF_TARGET_ESP32P4)\n'
         '  #include "Processors/TFT_eSPI_Generic.c"\n'
         '#elif defined (ESP32)\n  #if defined(CONFIG_IDF_TARGET_ESP32S3)\n'),
    )
    # The Generic processor turns TFT_CS/TFT_DC into digitalWrite() calls
    # whenever the macro is DEFINED -- and the setup defines them as -1 (the
    # library needs TFT_CS defined for its own `if (TFT_CS >= 0)` tests).
    # digitalWrite(-1) is pin 255 on core 3, which logs an error line on every
    # startWrite()/endWrite() the app makes through its TFT_eSPI& references,
    # two a frame. A -1 pin is no pin: make the guards say so.
    gen = os.path.join(lib, "Processors", "TFT_eSPI_Generic.h")
    with open(gen, "r", encoding="utf-8", errors="surrogateescape") as f:
        text = f.read()
    changed = False
    for pin in ("TFT_DC", "TFT_CS"):
        old = "#ifndef %s\n" % pin
        new = "#if !defined(%s) || (%s < 0)\n" % (pin, pin)
        if text.count(old) == 1:
            text = text.replace(old, new)
            changed = True
        elif text.count(new) != 1:
            raise Exception("%s: expected one '%s' guard to relax, found %d" % (gen, pin, text.count(old)))
    if changed:
        with open(gen, "w", encoding="utf-8", errors="surrogateescape") as f:
            f.write(text)
        print("TFT_eSPI: Generic processor treats TFT_CS/TFT_DC = -1 as no pin")
    # The .h gets the P4 branch added above its anchor; the .cpp has its
    # anchor REPLACED (its leading #if becomes the #elif after the new branch).
    for fname, anchor, addition in edits:
        path = os.path.join(lib, fname)
        with open(path, "r", encoding="utf-8", errors="surrogateescape") as f:
            text = f.read()
        if "CONFIG_IDF_TARGET_ESP32P4" in text:
            continue                      # already patched; runs are idempotent
        if text.count(anchor) != 1:
            raise Exception(
                "%s: expected exactly one anchor for the ESP32-P4 branch, found %d. "
                "TFT_eSPI has changed shape -- check whether it now supports the P4 on its own."
                % (fname, text.count(anchor))
            )
        text = text.replace(anchor, addition + anchor if fname.endswith(".h") else addition)
        with open(path, "w", encoding="utf-8", errors="surrogateescape") as f:
            f.write(text)
        print("TFT_eSPI: added ESP32-P4 (Generic processor) branch to %s" % fname)


if env["PIOENV"] == "tab5" or env["PIOENV"].startswith("tab5-") or env["PIOENV"] == "crowpanel-p4":
    if env["PIOENV"] not in ("tab5-paneltest", "tab5-radiotest"):   # the bench builds have no TFT_eSPI at all
        patch_tft_espi_for_p4(env)
