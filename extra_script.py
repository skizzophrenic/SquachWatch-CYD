# DSQWatch
#
# Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
# https://github.com/skizzophrenic/SquachWatch-CYD
# Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

# Stamps the current git tag/commit into the firmware as FIRMWARE_VERSION,
# shown in the title bar and on DIAGNOSTICS. Falls back to "unknown"
# if git isn't available or this isn't a git checkout at all -- never
# breaks the build over a missing version string.
Import("env")
import os
import subprocess


def get_version():
    # A bench override: SQW_VERSION=9.9.9 makes a build claim a version.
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

# The environment name, as SQW_ENV: which build this is, on the serial greeting,
# in a crash report and in the wardrive file.
env.Append(BUILD_FLAGS=['-DSQW_ENV=\\"%s\\"' % env["PIOENV"]])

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
# TIGHT: jumps land wherever they land. The
# assembler and the linker otherwise pad and widen instructions to bring each
# jump's target to the start of a word, a cycle saved for the bytes of flash
# it takes to fetch: code that is mostly run once a picture loses by it.
TIGHT = ["-mno-target-align"]
def _lto(env, node):
    if not str(node).endswith((".c", ".cpp", ".cc")):
        return node
    # -fno-caller-saves: a value that has to live through a call stays put, not saved
    # and fetched again round each one. Our drawing code is mostly calls: 7 KB less, and quicker.
    return env.Object(node, CCFLAGS=env["CCFLAGS"] + ["-flto", "-ffat-lto-objects", "-fno-caller-saves"] + TIGHT,
                      CXXFLAGS=env["CXXFLAGS"] + ["-flto", "-ffat-lto-objects"])
env.AddBuildMiddleware(_lto, "*")
env.Append(LINKFLAGS=["-flto", "-Os", "-ffat-lto-objects"] + TIGHT + ["-Wl,--size-opt"])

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

# Library code that is linked and never run: three of the C library's four
# printf engines, and the hotspot half of WiFi. See src/slim_link.cpp.
env.Append(LINKFLAGS=["-Wl,--defsym,%s=%s" % p for p in [
    ("_vfprintf_r", "sqw_vfprintf_r"), ("vfprintf", "sqw_vfprintf"),
    ("_vfiprintf_r", "sqw_vfprintf_r"), ("vfiprintf", "sqw_vfprintf"),
    ("_svfiprintf_r", "_svfprintf_r"), ("__ssprint_r", "sqw_ssprint_r")] + [
    (f, "sqw_no_hotspot") for f in ("hostap_init", "hostap_deinit", "wpa_ap_join", "wpa_ap_remove", "wpa_receive")]])

# The Arduino core's own error lines (log_e: "nvs_open failed", "xSemaphore-
# CreateMutex failed"...) off. They were on at the framework's default level,
# 158 format strings and their call sites, 9 KB and more of flash on the
# 2.8in build (measured 2026-11-14), and the firmware never reads them: its
# own reports go out through Serial.printf, which this does not touch.
env.Append(BUILD_FLAGS=["-DCORE_DEBUG_LEVEL=0"])
