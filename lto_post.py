# The framework appends -fno-lto to the link after extra_script.py's flags; this
# runs after that and puts link-time optimisation back on. See extra_script.py.
Import("env")
env["LINKFLAGS"] = [f for f in env["LINKFLAGS"] if f != "-fno-lto"]
env.Append(LINKFLAGS=["-flto"])

# The busiest small helpers in the middle of the code (include/near_text.h):
# a call past half a megabyte costs twice the bytes. The framework's own
# layout, sections.ld, is used as it stands with two lines put in front of the
# code's main rule: the first part of our own code (the optimiser hands it to
# the linker in thirty or so numbered pieces), then the helpers. Everything
# else follows as before. If a later toolchain names the pieces differently
# the helpers only end up at the front: a bigger build, not a broken one.
import os, re
if "-DSQW_NEAR_TEXT=1" in [str(f) for f in env.get("BUILD_FLAGS", [])]:
    PIECES = ["*.ltrans[0-9].ltrans.o", "*.ltrans1[0-2].ltrans.o"]
    LIBS = ["*libgcc.a:_divsf3.*", "*libc.a:lib_a-snprintf.*"] + ["*libm.a:lib_a-%s.*" % m for m in (
        "sf_sin", "sf_cos", "sf_lround", "wf_sqrt", "wf_fmod", "sf_fmin", "sf_fmax", "sf_ceil", "sf_floor")]
    TEXT = "(.literal .literal.* .text .text.*)"
    sdk = os.path.join(env.PioPlatform().get_package_dir("framework-arduinoespressif32"), "tools", "sdk", "esp32", "ld", "sections.ld")
    with open(sdk, encoding="utf-8") as f:
        lay = f.read()
    at = lay.index("*(EXCLUDE_FILE(", lay.index(".flash.text :"))
    mine = "\n    ".join([p + TEXT for p in PIECES] + ["*(.near.literal .near.text)"] + [l + TEXT for l in LIBS]) + "\n\n    "
    out = os.path.join(env.subst("$BUILD_DIR"), "sqw_sections.ld")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(lay[:at] + mine + lay[at:])
    env["LINKFLAGS"] = [out.replace("\\", "/") if f == "sections.ld" else f for f in env["LINKFLAGS"]]
