#!/usr/bin/env python3
"""Everything that needs the board list, reading tools/boards.json.

    boards.py matrix ci|release     the GitHub Actions build matrix, as JSON
    boards.py list [--status S] [--present FWDIR] [--lab] [--updater]
                                    env names, one a line (--updater: only the
                                    boards on the updater layout)
    boards.py check                 every board is wired up everywhere (CI runs it)
    boards.py assemble FWDIR        a release's files, in the current directory,
                                    from the build jobs' artifacts (FWDIR/fw-<env>/)
    boards.py release-files         the files assemble made that go on the Release
    boards.py site SITEDIR          a release's firmware into the Pages site
    boards.py touched [REF]         which boards to flash before releasing what
                                    changed since REF (default: the last v* tag)
    boards.py chips                 rewrites web-flasher/board-chips.json (the
                                    flasher's FIND MY BOARD reads it)
    boards.py qr                    rewrites include/board_qr.h, each board's QR
                                    code for its own flasher link (needs OpenCV)
    boards.py size ENV BUILDLOG     the size alarm: fails when the app fills more
                                    than SIZE_FAIL of its slot (CI runs it); the
                                    frozen old-layout boards only warn
    boards.py frozen FWDIR          the frozen boards' files (boards.json "frozen"),
                                    downloaded from the release that built them
                                    into FWDIR/fw-<env>/ as if this run had

The frozen boards: SQW_FROZEN_READY (the frozen tags whose releases exist,
comma-separated) and SQW_TAG (this run's tag) come from the workflow. A board
is frozen once its tag is ready and this is not that release.

A build artifact is FWDIR/fw-<env>/ holding bootloader.bin, partitions.bin,
firmware.bin and boot_app0.bin, straight out of .pio/build/<env>/ and the
framework that built it. Where each one goes is read from the board's own
web-flasher manifest, by offset -- the manifest is what the flasher writes, so
the release is made of exactly the files the flasher will ask for:

    below 0x8000  the bootloader      0x8000   the partition table
    0xe000        otadata (boot_app0) 0x10000  the app

Several boards name the same file (every CYD's esp32-bootloader.bin, every
16 MB S3's twatch-s3-partitions.bin). That is only right while they build the
same bytes, so assemble checks it and stops if two differ: a mismatched
bootloader does not report an error, it makes a board that looks bricked.
"""
import ast
import fnmatch
import glob
import hashlib
import html
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = json.load(open(os.path.join(ROOT, "tools", "boards.json"), encoding="utf-8"))
BOARDS = DATA["boards"]
FAMILIES = DATA["families"]
BY_ENV = {b["env"]: b for b in BOARDS}

# esptool's merge_bin settings per chip. The ESP32 merged images have never
# carried otadata; the S3 ones always have. Kept that way so a merged image is
# byte for byte what it was before this script.
MERGE = {
    "esp32":   {"freq": "40m", "otadata": False},
    "esp32s3": {"freq": "80m", "otadata": True},
}


def released():
    return [b for b in BOARDS if b["status"] == "release"]


def is_frozen(b):
    """Built for the last time in b["frozen"]: reuse that release's files."""
    tag = b.get("frozen")
    ready = [t for t in os.environ.get("SQW_FROZEN_READY", "").split(",") if t]
    return bool(tag) and tag in ready and tag != os.environ.get("SQW_TAG", "")


def manifest_path(env):
    return os.path.join(ROOT, "web-flasher", "manifest-%s.json" % env)


def parts(env):
    """(role, file name, offset) for each part the board's manifest flashes."""
    m = json.load(open(manifest_path(env), encoding="utf-8"))
    b = BY_ENV.get(env, {})
    upd = bool(b.get("updater"))   # the updater layout: updater at 0x10000, SquachWatch after it
    app_at = UPDATER_APP_AT[b["flash"]] if upd else 0x10000
    out = []
    for p in m["builds"][0]["parts"]:
        off = p["offset"]
        role = ("updater" if upd and off == 0x10000 else "firmware" if off == app_at
                else "partitions" if off == 0x8000
                else "boot_app0" if off == 0xE000 else "bootloader" if off < 0x8000 else None)
        if role is None:
            sys.exit("::error::%s: a part at 0x%x is not one this script knows" % (env, off))
        out.append((role, p["path"], off))
    return out


# Where SquachWatch sits on the updater layout, by flash size: after a 1 MB
# updater (partitions_updater.csv) or a 1.5 MB one (partitions_updater_8mb.csv).
UPDATER_APP_AT = {"4MB": 0x110000, "8MB": 0x190000}


def present(fwdir, env):
    return os.path.isfile(os.path.join(fwdir, "fw-" + env, "firmware.bin"))


def optional(b):
    """A community board is always optional: nobody here can fix it in a hurry."""
    return bool(b.get("optional") or b.get("owner"))


def sha(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


# Where each part goes when a board has no manifest to say (a compile-only
# board's test image): the bootloader offset is the chip's.
BOOT_AT = {"esp32": 0x1000, "esp32s3": 0x0, "esp32c5": 0x2000, "esp32p4": 0x2000}


# ---- matrix / list -----------------------------------------------------------
def pr_boards(ref):
    """Boards a change since ref is about: its own files changed, its
    platformio.ini section changed, or its boards.json entry is new or
    different. Shared code is left out on purpose -- that is every board, and
    the bench boards are flashed for it (`touched`). Plus every board marked
    "ci_image", whose test image is always wanted."""
    out = {b["env"] for b in BOARDS if b.get("ci_image")}
    if not ref:
        return out
    try:
        changed = [l for l in git("diff", "--name-only", ref).splitlines() if l]
    except subprocess.CalledProcessError:
        return out
    for f in changed:
        for b in BOARDS:
            if any(fnmatch.fnmatch(f, g) for g in b.get("files", [])):
                out.add(b["env"])
        if f == "platformio.ini":
            envs = ini_touched(ref)
            if envs: out |= {e for e in envs if e in BY_ENV}
    try:
        old = {b["env"]: b for b in json.loads(git("show", "%s:tools/boards.json" % ref))["boards"]}
    except (subprocess.CalledProcessError, ValueError, KeyError):
        return out          # no board list back then: nothing to compare with
    for b in BOARDS:
        if old.get(b["env"]) != b:
            out.add(b["env"])
    return out


def cmd_matrix(which, ref=None):
    keep = ("release",) if which == "release" else ("release", "compile")
    images = pr_boards(ref) if which == "ci" else set()
    inc = [{"env": b["env"], "chip": b["chip"], "tool": b["tool"],
            "optional": optional(b), "image": b["env"] in images, "updater": bool(b.get("updater"))}
           for b in BOARDS if b["status"] in keep and not is_frozen(b)]
    print(json.dumps({"include": inc}, separators=(",", ":")))


def cmd_frozen_tags():
    """The frozen tags boards.json names, one a line, for the workflow to look up."""
    for t in sorted({b["frozen"] for b in BOARDS if b.get("frozen")}): print(t)


def cmd_frozen(fwdir):
    """Each frozen board's files, from the release that built them, laid out
    as a build job's artifact (FWDIR/fw-<env>/<role>.bin) plus a FROZEN mark.
    Needs the gh CLI and GH_TOKEN."""
    repo = os.environ.get("GITHUB_REPOSITORY", "")
    for b in released():
        if not is_frozen(b) or present(fwdir, b["env"]): continue
        env, tag = b["env"], b["frozen"]
        d = os.path.join(fwdir, "fw-" + env)
        tmp = os.path.join(fwdir, "_frozen-" + env)
        os.makedirs(d, exist_ok=True); os.makedirs(tmp, exist_ok=True)
        names = [name for _, name, _ in parts(env)]
        cmd = ["gh", "release", "download", tag, "-D", tmp, "--clobber"] + (["-R", repo] if repo else [])
        for n in names: cmd += ["-p", n]
        subprocess.run(cmd, check=True)
        for role, name, _ in parts(env):
            src = os.path.join(tmp, name)
            if not os.path.isfile(src):
                sys.exit("::error::%s is frozen at %s, but that release has no %s" % (env, tag, name))
            shutil.copyfile(src, os.path.join(d, role + ".bin"))
        open(os.path.join(d, "FROZEN"), "w").write(tag + "\n")
        print("%s: frozen at %s (%s)" % (env, tag, ", ".join(names)))


def cmd_merge(env, builddir, boot_app0, out):
    """One image to write at 0x0, for testing a build on a board: every part
    at its offset, otadata included. It covers NVS, so it starts the board
    clean -- fine for a test, and why the flasher never uses one."""
    b = BY_ENV[env]
    src = {"bootloader": os.path.join(builddir, "bootloader.bin"),
           "partitions": os.path.join(builddir, "partitions.bin"),
           "boot_app0": boot_app0,
           "firmware": os.path.join(builddir, "firmware.bin"),
           "updater": os.path.join(builddir, "updater.bin")}
    if os.path.isfile(manifest_path(env)):
        layout = [(r, off) for r, _, off in parts(env)]
    else:
        layout = [("bootloader", BOOT_AT[b["chip"]]), ("partitions", 0x8000),
                  ("boot_app0", 0xE000), ("firmware", 0x10000)]
    freq = MERGE.get(b["chip"], {"freq": "80m"})["freq"]
    cmd = [sys.executable, "-m", "esptool", "--chip", b["chip"], "merge_bin", "-o", out,
           "--flash_mode", "dio", "--flash_freq", freq, "--flash_size", b["flash"]]
    for role, off in sorted(layout, key=lambda x: x[1]):
        cmd += ["0x%x" % off, src[role]]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    print("%s: %s (%d bytes), write it at 0x0" % (env, out, os.path.getsize(out)))


def cmd_list(args):
    status, fwdir, lab, upd = "release", None, False, False
    i = 0
    while i < len(args):
        if args[i] == "--status": status = args[i + 1]; i += 2
        elif args[i] == "--present": fwdir = args[i + 1]; i += 2
        elif args[i] == "--lab": lab = True; i += 1
        elif args[i] == "--updater": upd = True; i += 1
        else: sys.exit("list: unknown %s" % args[i])
    for b in BOARDS:
        if status != "all" and b["status"] != status: continue
        if lab and not b.get("lab", True): continue
        if fwdir and not present(fwdir, b["env"]): continue
        if upd and not b.get("updater"): continue
        print(b["env"])


# ---- chips: what FIND MY BOARD narrows the list by --------------------------
# A board not yet running SquachWatch cannot say what it is; the flasher reads
# its chip and flash size through the bootloader and shows only the released
# boards built for that pair. The file is generated from this list and
# checked by cmd_check, so it cannot drift.
CHIPS_FILE = os.path.join(ROOT, "web-flasher", "board-chips.json")


def chips_json():
    # A classic board with a "next" twin is installed as the twin; only the
    # twin is offered.
    out = {b["env"]: {"chip": b["chip"], "flash": b["flash"]} for b in released() if not b.get("next")}
    return json.dumps(out, indent=1, sort_keys=True) + "\n"


def cmd_chips():
    with open(CHIPS_FILE, "w", encoding="utf-8", newline="\n") as f:
        f.write(chips_json())
    print("wrote web-flasher/board-chips.json (%d boards)" % len(released()))


# ---- qr: each board's own flasher link, as a QR code on its screen ------------
# UPDATE FIRMWARE > USB LINK shows https://squachwatch.com/?board=<env>, which
# opens the flasher with that board picked. The codes are made here, once, and
# committed: a QR encoder on the board would cost the classic CYDs flash they
# do not have, and each build compiles in only its own ~140-byte code.
QR_FILE = os.path.join(ROOT, "include", "board_qr.h")
QR_BASE = "https://squachwatch.com/?board="


def qr_name(env):
    return "QR_" + re.sub(r"[^a-z0-9]", "_", env)


def cmd_qr():
    import cv2   # OpenCV's encoder; only this command needs it
    import numpy as np
    prm = cv2.QRCodeEncoder_Params()
    prm.correction_level = cv2.QRCODE_ENCODER_CORRECT_LEVEL_M
    enc = cv2.QRCodeEncoder.create(prm)
    dets = [cv2.QRCodeDetectorAruco(), cv2.QRCodeDetector()]
    lines = ["// GENERATED by `python tools/boards.py qr` -- do not edit by hand.",
             "// Each released board's QR code for " + QR_BASE + "<env>, one bit a",
             "// module (1 = dark), rows of (n + 7) / 8 bytes, MSB first, no quiet zone.",
             "// Only the code for this build's own SQW_ENV is compiled in: boardQr()'s tests",
             "// are constant, so the optimizer drops the other branches and their arrays.",
             "#pragma once", "#include <stdint.h>", "",
             "struct BoardQr { uint8_t n; const uint8_t* bits; const char* url; };", ""]
    envs = sorted(b["env"] for b in released())
    size = {}
    for env in envs:
        # A classic board's two-slot build points at its twin, the install
        # the flasher offers for it now (the "next" key in boards.json).
        url = QR_BASE + BY_ENV[env].get("next", env)
        img = enc.encode(url)
        dark = np.argwhere(img == 0)
        y0, x0 = dark.min(axis=0); y1, x1 = dark.max(axis=0)
        mod = img[y0:y1 + 1, x0:x1 + 1] == 0
        n = mod.shape[0]
        size[env] = n
        # Read it back the way a phone would: the modules alone, a 4-module
        # quiet zone around them, 8 pixels a module.
        pic = np.pad(np.where(mod, 0, 255).astype(np.uint8), 4, constant_values=255)
        reads = set()
        for sc in (4, 6, 8):
            big = cv2.resize(pic, (pic.shape[1] * sc, pic.shape[0] * sc), interpolation=cv2.INTER_NEAREST)
            for d in dets:
                reads.add(d.detectAndDecode(big)[0])
        got = url if url in reads else sorted(reads)
        if got != url:
            sys.exit("qr: %s did not read back (%r)" % (env, got))
        out = []
        for row in mod:
            bits = 0
            for i, v in enumerate(row):
                if v: bits |= 1 << (7 - i % 8) << (8 * ((n + 7) // 8 - 1 - i // 8))
            out += list(bits.to_bytes((n + 7) // 8, "big"))
        lines.append("// %s  %dx%d" % (url, n, n))
        body = ", ".join("0x%02x" % v for v in out)
        lines.append("static const uint8_t %s[] = {%s};" % (qr_name(env), body))
    lines += ["", "constexpr bool boardQrEq(const char* a, const char* b) {",
              "    return *a == *b && (*a == 0 || boardQrEq(a + 1, b + 1));", "}", "",
              "// This build's code, or n = 0 when the build is not a released board.",
              "inline BoardQr boardQr() {"]
    for env in envs:
        lines.append('    if (boardQrEq(SQW_QR_ENV, "%s")) return {%d, %s, "%s"};'
                     % (env, size[env], qr_name(env), QR_BASE + BY_ENV[env].get("next", env)))
    lines += ["    return {0, nullptr, nullptr};", "}", ""]
    with open(QR_FILE, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("wrote include/board_qr.h (%d boards)" % len(envs))


# ---- check -------------------------------------------------------------------
def cmd_check():
    errs = []
    ini = open(os.path.join(ROOT, "platformio.ini"), encoding="utf-8").read()
    page = open(os.path.join(ROOT, "web-flasher", "index.html"), encoding="utf-8").read()
    counter = open(os.path.join(ROOT, "tools", "install-counter", "worker.js"), encoding="utf-8").read()
    m = re.search(r"const BOARDS = new Set\(\[(.*?)\]\)", counter, re.S)
    counted = set(re.findall(r'"([a-z0-9-]+)"', m.group(1))) if m else set()
    seen = set()
    for b in BOARDS:
        env = b["env"]
        if env in seen: errs.append("%s is listed twice" % env)
        seen.add(env)
        for k in ("chip", "tool", "flash", "status"):
            if k not in b: errs.append("%s has no %s" % (env, k))
        if b.get("chip") not in FAMILIES: errs.append("%s: chip %s has no family" % (env, b.get("chip")))
        if "[env:%s]" % env not in ini: errs.append("%s has no [env:%s] in platformio.ini" % (env, env))
        if b["status"] != "release": continue
        if b.get("next"):
            # A classic board's two-slot build: still built, signed and
            # published (boards on the old layout update from it, and it moves
            # them, include/ota_move.h), but the flasher installs its twin.
            t = BY_ENV.get(b["next"])
            if not t or not t.get("updater") or t["status"] != "release":
                errs.append("%s: its twin %s must be a released updater-layout board" % (env, b["next"]))
            if "[env:%s]" % b["next"] not in ini:
                errs.append("%s: its twin has no [env:%s] in platformio.ini" % (env, b["next"]))
        if not os.path.isfile(manifest_path(env)):
            errs.append("%s has no web-flasher/manifest-%s.json" % (env, env)); continue
        try:
            ps = parts(env)
        except SystemExit as e:
            errs.append(str(e)); continue
        roles = sorted(r for r, _, _ in ps)
        want = ["boot_app0", "bootloader", "firmware", "partitions"] + (["updater"] if b.get("updater") else [])
        if roles != want:
            errs.append("%s: its manifest should flash bootloader, table, otadata%s and app, has %s"
                        % (env, ", updater" if b.get("updater") else "", roles))
        fw = [p for r, p, _ in ps if r == "firmware"]
        if fw and fw[0] != env + "-firmware.bin":
            errs.append("%s: its app must be %s-firmware.bin (updates fetch it by that name), not %s" % (env, env, fw[0]))
        if b.get("merged") and b["chip"] not in MERGE:
            errs.append("%s: no merged-image settings for %s" % (env, b["chip"]))
        if b.get("next"):
            if ('manifest-%s.json"' % env) in page or ("manifest-%s.json'" % env) in page:
                errs.append("%s: the flasher should offer its twin %s, not the two-slot build" % (env, b["next"]))
            continue
        if "manifest-%s.json" % env not in page:
            errs.append("%s is not in web-flasher/index.html (no manifest-%s.json there)" % (env, env))
        if env not in counted:
            errs.append("%s is not in the install counter's BOARDS (tools/install-counter/worker.js)" % env)
        if b.get("stage") not in (None, "lab"):
            errs.append("%s: stage is \"lab\" (its first release, ?lab=1 only) or absent" % env)
        opt = re.search(r'<option value="\./manifest-' + re.escape(env) + r'\.json"[^>]*>', page)
        if b.get("owner"):
            if not re.fullmatch(r"[A-Za-z0-9-]{1,39}", b["owner"]):
                errs.append("%s: owner is a GitHub user name, not %r" % (env, b["owner"]))
            grp = re.search(r'<optgroup label="COMMUNITY BOARDS">(.*?)</optgroup>', page, re.S)
            if not grp or ('manifest-%s.json"' % env) not in grp.group(1):
                errs.append("%s has an owner, so its <option> goes in the COMMUNITY BOARDS group" % env)
            if not opt or ('data-owner="%s"' % b["owner"]) not in opt.group(0):
                errs.append("%s: its <option> needs data-owner=\"%s\" (the flasher shows who tested it)" % (env, b["owner"]))
        elif opt and "data-owner=" in opt.group(0):
            errs.append("%s: data-owner on its <option> but no owner in boards.json" % env)
    for p in glob.glob(os.path.join(ROOT, "web-flasher", "manifest-*.json")):
        env = os.path.basename(p)[len("manifest-"):-len(".json")]
        if env not in BY_ENV or BY_ENV[env]["status"] != "release":
            errs.append("web-flasher/manifest-%s.json has no release board in tools/boards.json" % env)
    for f, fam in FAMILIES.items():
        if fam["pick"] not in BY_ENV: errs.append("family %s picks %s, which is not a board" % (f, fam["pick"]))
    # Every board on the flasher can be searched for: data-keys holds the
    # words people use for it (maker, nicknames, what it has).
    sel = re.search(r'<select[^>]*id="boardSelect".*?</select>', page, re.S)
    for o in re.findall(r'<option [^>]*>', sel.group(0) if sel else ""):
        m = re.search(r'data-keys="([^"]*)"', o)
        if not m or len(m.group(1).split()) < 2:
            v = re.search(r'value="([^"]*)"', o)
            errs.append("flasher option %s needs data-keys=\"...\": the maker, nicknames and what it has, "
                        "so the search box finds it" % (v.group(1) if v else o[:60]))
    try:
        have = open(CHIPS_FILE, encoding="utf-8").read()
    except OSError:
        have = ""
    try:
        qr = open(QR_FILE, encoding="utf-8").read()
    except OSError:
        qr = ""
    for b in released():
        if ('boardQrEq(SQW_QR_ENV, "%s")' % b["env"]) not in qr:
            errs.append("%s has no QR code in include/board_qr.h: run python tools/boards.py qr" % b["env"])
    if have.replace("\r\n", "\n") != chips_json():
        errs.append("web-flasher/board-chips.json is out of date: run python tools/boards.py chips")
    if errs:
        print("\n".join("::error::" + e for e in errs))
        sys.exit(1)
    print("boards.json: %d boards (%d released), all wired up" % (len(BOARDS), len(released())))


# ---- assemble ----------------------------------------------------------------
def cmd_assemble(fwdir):
    owner = {}          # file name -> the board whose bytes it holds
    missing_required, built = [], []
    # Frozen boards last: a file they share with a board built this run (the
    # CYDs' esp32-bootloader.bin) is that board's. Only their own app and any
    # file no fresh board names come from the old release.
    def was_frozen(env): return os.path.isfile(os.path.join(fwdir, "fw-" + env, "FROZEN"))
    for b in sorted(released(), key=lambda b: was_frozen(b["env"])):
        env = b["env"]
        d = os.path.join(fwdir, "fw-" + env)
        if not present(fwdir, env):
            if optional(b):
                print("::warning::No %s build this run; the release goes out without it." % env)
                continue
            missing_required.append(env)
            continue
        built.append(env)
        for role, name, _ in parts(env):
            src = os.path.join(d, role + ".bin")
            if not os.path.isfile(src):
                sys.exit("::error::%s's build has no %s.bin" % (env, role))
            if name in owner:
                if was_frozen(env) and role != "firmware":
                    continue
                if sha(src) != sha(name):
                    sys.exit("::error::%s's %s differs from %s's, and both ship as %s.\n"
                             "Give the board its own file name in its manifest, or work out "
                             "why it diverged, before releasing this." % (env, role, owner[name], name))
            else:
                shutil.copyfile(src, name)
                owner[name] = env
    if missing_required:
        sys.exit("::error::No build for %s: a release needs every board that is not optional."
                 % ", ".join(missing_required))
    if os.path.isfile("esp32-otadata.bin") and os.path.getsize("esp32-otadata.bin") != 8192:
        sys.exit("::error::esp32-otadata.bin is not 8192 bytes")
    for env in built:
        b = BY_ENV[env]
        if not b.get("merged"): continue
        s = MERGE[b["chip"]]
        cmd = [sys.executable, "-m", "esptool", "--chip", b["chip"], "merge_bin",
               "-o", "firmware-%s-merged.bin" % env, "--flash_mode", "dio",
               "--flash_freq", s["freq"], "--flash_size", b["flash"]]
        for role, name, off in sorted(parts(env), key=lambda x: x[2]):
            if role == "boot_app0" and not s["otadata"]: continue
            cmd += ["0x%x" % off, name]
        subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    for name in sorted(owner):
        sharers = sorted(e for e in built if any(n == name for _, n, _ in parts(e)))
        if len(sharers) > 1:
            print("%s: one file for %d boards, identical in every build" % (name, len(sharers)))
    print("assembled %d boards: %s" % (len(built), " ".join(built)))


def release_files():
    files = []
    for b in released():
        env = b["env"]
        if not os.path.isfile(env + "-firmware.bin"): continue
        for _, name, _ in parts(env):
            if name not in files: files.append(name)
        if b.get("merged"): files.append("firmware-%s-merged.bin" % env)
        files.append("manifest-%s.json" % env)
    return files


def cmd_release_files():
    for f in release_files(): print(f)


# ---- site ----------------------------------------------------------------------
def cmd_site(site):
    """The non-lab Pages site's firmware: every part a present board's manifest
    names, and its signature. A board with no build this run comes off the
    page -- manifest and <option> -- rather than sit in the picker and 404."""
    pages = [p for p in (os.path.join(site, "index.html"), os.path.join(site, "next.html")) if os.path.isfile(p)]

    # What the ?lab=1 page needs from a board's <option> to say what the
    # public list says: who tested it, how to get it into download mode, the
    # board's own note on its overclock row (data-ocnote, where it has one),
    # and the words the board finder matches. Only these four: the rest
    # (data-fast, data-tile, ...) point at the public list's other options.
    LAB_KEEP = ("owner", "port", "ocnote", "keys")
    # Every <option ...> opening tag on the pages, read before any board's
    # option comes off (a twin's may go first). A quoted value may hold a ">".
    tags = [o.group(0) for p in pages
            for o in re.finditer(r'<option\s(?:[^">]|"[^"]*")*>', open(p, encoding="utf-8").read())]

    def option_data(env):
        # The board's own option; failing that, the option that offers it as
        # its faster build (data-fast); failing that, its -next twin's (the
        # page offers cyd40-next, not cyd40).
        url = '"./manifest-%s.json"' % env
        for want in ('value=' + url, 'data-fast=' + url):
            for tag in tags:
                if re.search(r'\s' + re.escape(want), tag):
                    d = {k: html.unescape(v) for k, v in re.findall(r'\sdata-([a-z]+)="([^"]*)"', tag)
                         if k in LAB_KEEP and v}
                    if d: return d
        if not env.endswith("-next"):
            return option_data(env + "-next")
        return {}

    def drop_option(env):
        n = 0
        for p in pages:
            t = open(p, encoding="utf-8").read()
            t, k = re.subn(r'[ \t]*<option value="\./manifest-' + re.escape(env) + r'\.json"[^\n]*</option>\n', "", t)
            open(p, "w", encoding="utf-8").write(t)
            n += k
        return n

    for b in released():
        env = b["env"]
        if os.path.isfile(env + "-firmware.bin"):
            for _, name, _ in parts(env):
                shutil.copyfile(name, os.path.join(site, name))
            for sig in (env + "-firmware.sig", env + "-updater.sig"):
                if os.path.isfile(sig):
                    shutil.copyfile(sig, os.path.join(site, sig))
            if b.get("stage") == "lab":
                # A new board's first release: everything ships (so its WiFi
                # updates find their files), but it is offered only under
                # ?lab=1 until its owner has flashed it from the page and said
                # it works. Then "stage" comes out of boards.json.
                data = option_data(env)
                if b.get("owner"): data.setdefault("owner", b["owner"])
                n = drop_option(env)
                m = json.load(open(os.path.join(site, "manifest-%s.json" % env), encoding="utf-8"))
                m["name"] = "LAB New board -- " + m["name"]
                # The flasher's ?lab=1 loader puts these back on the option it
                # makes (web-flasher/index.html). ESP Web Tools does not check a
                # manifest against a schema and ignores keys it does not know.
                if data: m["sqw_option"] = data
                json.dump(m, open(os.path.join(site, "manifest-lab-%s.json" % env), "w"), indent=2)
                print("%s: new board, under ?lab=1 only (%d option off the public list)" % (env, n))
            continue
        mf = os.path.join(site, "manifest-%s.json" % env)
        if os.path.isfile(mf): os.remove(mf)
        n = drop_option(env)
        print("::warning::no %s build this run: its option is off the page (%d removed)" % (env, n))
    missing = []
    for mf in glob.glob(os.path.join(site, "manifest-*.json")):
        if os.path.basename(mf).startswith("manifest-lab-"): continue
        for part in json.load(open(mf))["builds"][0]["parts"]:
            if not os.path.isfile(os.path.join(site, part["path"])):
                missing.append(os.path.basename(mf) + " -> " + part["path"])
    if missing:
        sys.exit("::error::The site is missing files its manifests name:\n" + "\n".join(missing))
    print("site: every manifest's files are present")


def cmd_lab_index(site):
    """manifest-lab-index.json: every test build on the site, for the
    flasher's ?lab=1 list to fetch instead of a list kept in the page."""
    order = {b["env"]: i for i, b in enumerate(BOARDS)}
    found = [os.path.basename(p) for p in glob.glob(os.path.join(site, "manifest-lab-*.json"))
             if not p.endswith("manifest-lab-index.json")]
    found.sort(key=lambda n: order.get(n[len("manifest-lab-"):-len(".json")], 999))
    json.dump(["./" + n for n in found], open(os.path.join(site, "manifest-lab-index.json"), "w"), indent=1)
    print("lab index: %d test build(s)" % len(found))


# ---- touched -------------------------------------------------------------------
NO_FLASH = ["*.md", "docs/*", "sim/*", "test/*", "web-flasher/*", ".github/*", "packs/*",
            "enclosure/*", "LICENSE", ".gitignore", "tools/*"]


def git(*a):
    return subprocess.run(["git", "-C", ROOT] + list(a), capture_output=True, text=True, check=True).stdout


def owned_boards():
    """env -> the physical boards on the bench (tools/flash_known.py's table)."""
    src = open(os.path.join(ROOT, "tools", "flash_known.py"), encoding="utf-8").read()
    for node in ast.walk(ast.parse(src)):
        if isinstance(node, ast.Assign) and any(getattr(t, "id", "") == "BOARDS" for t in node.targets):
            table = ast.literal_eval(node.value)
            out = {}
            for _, (env, what) in table.items():
                out.setdefault(env, []).append(what)
            return out
    return {}


def ini_sections():
    """[(first line, name, extends)] for platformio.ini, in order."""
    secs, cur = [], None
    for i, line in enumerate(open(os.path.join(ROOT, "platformio.ini"), encoding="utf-8"), 1):
        m = re.match(r"\[([^\]]+)\]", line)
        if m:
            cur = [i, m.group(1), []]
            secs.append(cur)
        elif cur and re.match(r"\s*extends\s*=", line):
            cur[2] = [x.strip() for x in line.split("=", 1)[1].split(",")]
    return secs


def ini_touched(ref):
    """The env names a platformio.ini change since ref reaches (through extends)."""
    diff = git("diff", "-U0", ref, "--", "platformio.ini")
    secs = ini_sections()
    hit = set()
    for m in re.finditer(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", diff, re.M):
        line = int(m.group(1))
        name = None
        for first, n, _ in secs:
            if first <= max(line, 1): name = n
        if name is None or not name.startswith("env:"):
            return None            # [platformio], [env] or a shared block: every board
        hit.add(name)
    # Follow extends: a board built on a touched section is touched too.
    grew = True
    while grew:
        grew = False
        for _, n, ext in secs:
            if n not in hit and any(e in hit for e in ext):
                hit.add(n); grew = True
    return {n[4:] for n in hit}


def cmd_touched(ref):
    if not ref:
        ref = git("describe", "--tags", "--abbrev=0", "--match", "v*").strip()
    changed = [l for l in git("diff", "--name-only", ref).splitlines() if l]
    changed += [l for l in git("ls-files", "--others", "--exclude-standard").splitlines() if l]
    owned = owned_boards()
    must, shared, quiet = {}, [], []
    for f in changed:
        hits = [b["env"] for b in BOARDS if any(fnmatch.fnmatch(f, g) for g in b.get("files", []))]
        if f == "platformio.ini":
            envs = ini_touched(ref)
            if envs is None:
                shared.append(f)
            else:
                for e in envs:
                    if e in BY_ENV: must.setdefault(e, []).append(f)
            continue
        if hits:
            for e in hits: must.setdefault(e, []).append(f)
        elif any(fnmatch.fnmatch(f, g) for g in NO_FLASH):
            quiet.append(f)
        else:
            shared.append(f)
    print("Changes since %s: %d files" % (ref, len(changed)))
    if not must and not shared:
        print("\nNothing a board runs has changed: no flashing needed.")
        return
    picks = {}
    if shared:
        print("\nShared code changed (%d files, e.g. %s):" % (len(shared), ", ".join(shared[:4])))
        print("one board from each chip family:")
        for fam, info in FAMILIES.items():
            if any(b["chip"] == fam and b["status"] == "release" for b in BOARDS):
                picks[info["pick"]] = info["name"]
    rows = []
    for env in list(picks) + sorted(e for e in must if e not in picks):
        why = picks.get(env) if env in picks else None
        if env in must:
            why = ((why + "; ") if why else "") + "its own files: " + ", ".join(sorted(set(must[env]))[:3])
        if env in owned:
            rows.append("  FLASH  %-20s %s\n         on: %s" % (env, why, "; ".join(owned[env])))
        else:
            rows.append("  --     %-20s %s\n         no board on the bench: CI's build is the only check"
                        % (env, why))
    print("\n".join(rows))
    if quiet:
        print("\n(%d more files are docs, tests, the emulator, the flasher page or tools: no flashing)" % len(quiet))


# The size alarm. The classic CYDs' 1.9 MB app slot is ~95% full (2026-12-12,
# v1.53.0: 88-97 KB left), and a slot that fills up cannot be grown over the
# air -- the 128 KB after it is the black box. Every board builds with this
# check, so a change that would leave a board nearly out of room fails in CI
# instead of surfacing as a board that will not take the next update.
# Except the old-layout boards (boards.json "frozen"): their last build is
# the stepping stone onto the roomier layout, so they only warn now. The
# linker still fails a build that truly does not fit.
SIZE_WARN = 96.0   # a warning on the run's summary
SIZE_FAIL = 97.0   # the build fails
# bmorcelli's Launcher leaves an app this much on the 2.8, 2.4 and 3.5in CYDs
# (its custom_4Mb.csv, 2026-12-08). Past it, SquachWatch stops fitting beside
# Launcher there: a warning, for a person to decide about.
LAUNCHER_ROOM, UPDATER_SLOT = 0x2A0000, 0x2C0000
IMAGE_EXTRA = 8192    # the .bin is a little more than the linker's number


def cmd_size(env, log):
    m = None
    for line in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"Flash:.*?used (\d+) bytes from (\d+) bytes", line) or m
    if not m:
        sys.exit("size: no 'Flash: ... used N bytes from M bytes' line in %s" % log)
    used, slot = int(m.group(1)), int(m.group(2))
    pct = 100.0 * used / slot
    msg = "%s: app %d of %d bytes (%.1f%%), %d KB left" % (env, used, slot, pct, (slot - used) // 1024)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    frozen = bool(BY_ENV.get(env, {}).get("frozen"))
    if pct > SIZE_FAIL and frozen:
        line = "%s -- over %.0f%%, allowed: an old-layout board on its way out (boards.json frozen)." % (msg, SIZE_FAIL)
        print("::warning title=Nearly full::" + line)
    elif pct > SIZE_FAIL:
        line = "%s -- over the %.0f%% size alarm. Make room before adding to this board." % (msg, SIZE_FAIL)
        print("::error title=Size alarm::" + line)
    elif pct > SIZE_WARN:
        line = "%s -- nearly full (alarm at %.0f%%)." % (msg, SIZE_FAIL)
        print("::warning title=Nearly full::" + line)
    else:
        line = msg
        print(line)
    if slot == UPDATER_SLOT and used + IMAGE_EXTRA > LAUNCHER_ROOM:
        print("::warning title=Launcher::%s no longer fits beside bmorcelli's Launcher on a 2.8, 2.4 or 3.5in CYD (%d bytes of room)." % (env, LAUNCHER_ROOM))
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write("**Size:** " + line + "\n")
    if pct > SIZE_FAIL and not frozen:
        sys.exit(1)


def main(a):
    # One name a line with no \r, so a shell loop gets clean names on Windows too.
    try: sys.stdout.reconfigure(newline="\n")
    except AttributeError: pass
    if not a: sys.exit(__doc__)
    c, rest = a[0], a[1:]
    if c == "matrix": cmd_matrix(rest[0] if rest else "ci", rest[1] if len(rest) > 1 else None)
    elif c == "merge": cmd_merge(*rest[:4])
    elif c == "lab-index": cmd_lab_index(rest[0])
    elif c == "pr-boards": print("\n".join(sorted(pr_boards(rest[0] if rest else None))))
    elif c == "list": cmd_list(rest)
    elif c == "check": cmd_check()
    elif c == "assemble": cmd_assemble(rest[0])
    elif c == "release-files": cmd_release_files()
    elif c == "site": cmd_site(rest[0])
    elif c == "touched": cmd_touched(rest[0] if rest else None)
    elif c == "size": cmd_size(rest[0], rest[1])
    elif c == "chips": cmd_chips()
    elif c == "qr": cmd_qr()
    elif c == "frozen": cmd_frozen(rest[0])
    elif c == "frozen-tags": cmd_frozen_tags()
    else: sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
