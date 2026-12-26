# LoRa parity check — upstream T-Deck vs the CM0 port (2026-11-29)

> **2026-11-30:** `firmware/` is at **v1.51.1** (`f60b94f`). Nothing in
> v1.51.0..v1.51.1 touches LoRa (detections, trackball direction, TERMINAL
> TIME taps, CYD sensing, Tab5/CrowPanel touch), so this check stands.

Upstream: skizzophrenic/SquachWatch-CYD at `fa5430a` (master, 5 Tab5/flasher
commits past v1.51.0 — none touch LoRa). Parity target: the T-Deck, the only
upstream board with a keyboard and LoRa (`TDECK_PLUS`). Method: every LoRa
line in `firmware/src` whose `#if` stack names `TDECK_PLUS` / `TWATCH_S3` /
`TLORA_PAGER` but not `CARDPUTER_ADV` (dead in this build), checked against
`src/cm0/` and the patched copies `tools/fw_patch.py` makes. The gap list below is the original finding (2026-11-29); see Status for
what was done about each.

## Status (2026-11-29, later): gaps 1-9 closed, all verified

Each one is checked in `squachd --selftest` (116 checks, 0 failures on the
2026-11-30 build), and the user confirmed them on the device 2026-11-30 —
including gap 3 on air (LISTEN=BOTH catching single MT + MC messages).
Everything is built from patched copies (`tools/fw_patch.py`; the Makefile
rules give the reasons) or done in the harness. The submodule is untouched.

| Gap | Fix | Verified |
|---|---|---|
| 1 DMs tab broadcast | `loraHomeChar`: no conversation picked → *PICK A NAME FIRST* (upstream's guard; the word *tap* changed for keys) | selftest `lora compose:` (FAILs with the guard removed) |
| 2 alerts over the page | patched `main.cpp` LORA_CHAT case: upstream's `loraPageAlertTick` gate inline (+ not while a NAME is typed); `main_linux.cpp loraAlertBackTick` = `s_backToLora` (page / settings / chats); the page also drops whenever the firmware leaves LORA_CHAT on its own | selftest `lora alert:` |
| 3 BOTH = survey | patched `lora_sniffer.cpp`: the home/peek pair set on this board too | preprocessed build has `s_peek = mcShorter`; **on air: verified (user,
2026-11-30 — LISTEN=BOTH caught single MT + MC messages)** |
| 4 no LORA SETTINGS | upstream's `ui_lorasettings.cpp` compiled (170-row bar, key wording, `%%` fix, `cm0LoraSet*` accessors); a sub-page of the LORA page from the menu icon, key cursor in `lora_home.cpp`; upstream's `loraRadioTick` inline in the patched loop (SQUACHWATCH DETECTIONS) | selftest `lora settings:` / `lora detections:`; `--shot` render |
| 5 no DMs | row cursor; ENTER on a DMs row / a Meshtastic line opens the conversation (chip *TO name*), compose → `Lora::sendDm` | selftest `lora dm:` |
| 6 no channel step | the chip is a cursor stop; ENTER → `Lora::Chan::txStep` | selftest `lora chip:` |
| 7 chats BACK | patched `main.cpp`: BACK on the chats (no key back point) asks `cm0LoraChatsBack` → the LORA page | selftest `lora chats:` |
| 8 LORASET console | `main_linux.cpp loraConsoleTick`: LORASET / DET / PRESET / HOME | selftest `lora console:` |
| 9 doc drift | `lora_home.h` switch comment | — |

Added after the audit (2026-11-29, user request): the radar dish is a
cursor stop. Upstream picks a dot by a tap only (`ui_lorahome.cpp`
`RADAR_DOT`; the T-Deck's trackball/keyboard cursor has no stops on the
LoRa pages), so the CM0, with no touch, had no way to it. LEFT/RIGHT step
the dots nearest first (followed by node id), ENTER runs upstream's tap
logic (Meshtastic → DM; MeshCore only with its key, else *NOT A CONTACT
YET: NO ADVERT HEARD*) and opens the conversation on the page's DMs tab.
Selftest `lora dish:`; on the device the user confirmed it (LEFT/RIGHT
step the dots, ENTER opens the DM — 2026-11-30).

Not done, on purpose: the LORA page does not open upstream's chats page
(its CHATS tap). On the CM0 that page has no key navigation (tabs and
lines are taps), and the LORA page's own rows now scroll 24 back and open
DMs, so going there would be a step down.

Found upstream while doing this: `ui_lorasettings.cpp` TX row hint
`"EU 869: KEEP UNDER 10% DUTY CYCLE"` passes a bare `%` to `snprintf`
(`-Wformat`). Patched here and worth reporting upstream.

## At parity

| Upstream | CM0 |
|---|---|
| Engine (`lora_*.cpp`: decoders, nodes, msgs, channels, crypto, McDm, survey) | compiled unchanged (Makefile wildcard) |
| `LoraRadio::` backend (`lora_radio.cpp`, RadioLib) | `lora_lx.cpp` implements every function the engine calls (`begin status apply startReceive startReceiveFor startCad standby irq clearIrq waitIrq readPacket tuneHz busHold busRelease transmit`); `benchTransmit` is not referenced outside `lora_radio.cpp` |
| Boot `applyListen(loraListen)` (`lora_sniffer.cpp:780`, T-Watch/T-Deck) | `main_linux.cpp:160-183` (+ Meshtastic when unset) |
| LORA page drawing (`ui_lorahome.cpp`) | `lora_home.cpp`, 320×170 port |
| Channel send (`uiLoraHomeKey`) | `loraHomeChar` — same name source (`uiLoraMyName` ≡ `MyName::longName(loraName, nickname)`), same caps 160/120, same `txPick` |
| SYSTEM rows LORA CHATS / LORA / LORA TX | patched `ui_settings.cpp` |
| Home pill `twatchLoraBadge` | `lora_home.cpp:1016` (moved top-left: user choice) |
| Chime `tdeckLoraSoundTick` | `main_linux.cpp:141` `loraSoundTick` |
| Console `LORA …` (LISTEN, REGION, CHAN, LOOKUPS, MCDM, NODES, MSGS…) | `Lora::console` is board-neutral, so it works |

Deliberate difference (user decision 2026-11-26, Decided Architecture 20):
the page's tabs/switch retune the radio, session-only. Upstream never retunes.

## Gaps, worst first

1. **A message typed on the DMs tab is broadcast on the channel.**
   Upstream refuses: `ui_lorahome.cpp:1092` `if (s_dmTab) … "TAP A NAME FIRST"`.
   The CM0 `loraHomeChar` (`lora_home.cpp:972-990`) has no `s_dmTab` check,
   so it sends on `netProto()` (the last network) while the chip says
   **PRIVATE** (`chipLabel`, `lora_home.cpp:787`). Text the user believes is
   private goes out in the clear to the public channel. One-line fix: copy
   upstream's guard.

2. **No ON-SCREEN DETECTIONS over the LoRa page or the chats.** On the T-Deck
   `loraPageAlertTick` (`main.cpp:5027`, T-Deck-only) pops the ALERT card
   over LORA_HOME/SETTINGS/CHAT (`loraAlerts` default **true**), and
   `s_backToLora` returns to the page afterwards. On the CM0 the page sets
   `state = LORA_CHAT`, and no alert can pop while it is up. Even if the
   firmware did switch to ALERT, `frameFor()` keeps drawing the page while
   `s_loraPage` is set (`main_linux.cpp:490`), so the card would be hidden.
   Detections are still caught and logged. They are just not shown.

3. **LISTEN = BOTH is the lossy survey, not the T-Deck's home-and-peek.**
   `lora_sniffer.cpp:1290` sets `s_home`/`s_peek` only under `TDECK_PLUS`.
   The T-Deck parks on the shorter preamble and peeks the other
   (`homeAndPeek`, :295). The CM0 runs the plain CAD survey. That is the
   mode that already made the user's pager miss one-shot messages. Fix: the
   page's retune makes this rarely matter, but a `fw_patch` of that `#if`
   would give BOTH its T-Deck behaviour.

4. **No LORA SETTINGS page** (`ui_lorasettings.cpp`, T-Deck-only, reached
   from the LORA page's menu icon). Not settable on the device:
   - Not reachable at all: MESHTASTIC PRESET, HOPS, NAME, SHORT NAME,
     ANNOUNCE NAME, MESSAGE SOUND, SQUACHWATCH DETECTIONS, ON-SCREEN
     DETECTIONS, CLEAR CHATS, FORGET NAMES.
   - Dev console only: REGION, CHANNELS (keys), ONLINE LOOKUPS.

   The defaults apply instead: LongFast, 3 hops, nickname, announce on,
   chime on, detections ON (so the missing `loraRadioTick` Wi-Fi rest is a
   no-op).

5. **No DMs from the CM0.** The T-Deck opens a conversation from a radar dot
   (`RADAR_DOT`), a DM row (`CHAT_DMS`) or a Meshtastic line in the chats,
   and compose there is `LORACHAT_COMPOSE` (`ui_lorachat.cpp:29`,
   T-Deck-only). The CM0 page's cursor stops are BACK / tabs / chat rows /
   switch only, so it cannot open a DM or reply to one. The DMs tab is
   read-only.

6. **No channel stepping.** The T-Deck's chip tap is `uiLoraHomeStepChannel` →
   `Lora::Chan::txStep`. The CM0 chip only displays, so every send goes on
   the default channel of each network.

7. **The chats page is not opened from the LORA page.** The T-Deck's CHATS
   hit opens `LORA_CHAT`, and BACK there returns to the LORA page. On the CM0
   the chats come only from SETTINGS > SYSTEM > LORA CHATS, and BACK goes
   home (the `#else` branch at `main.cpp:12347`).

8. **Console `g_consoleLoraSet`** (`main.cpp:8954`: open LORA SETTINGS, cycle
   DETECTIONS, next MT PRESET) is T-Deck-only, so these console commands do
   nothing on the CM0.

9. Doc drift: the `lora_home.h:45-48` comment still says the switch "never
   retunes the radio". `lora_home.cpp` and LORA_CM0.md have the 2026-11-26
   behaviour right.

## Suggested order

1 (privacy, one line) → 2 (alerts: run upstream's gate from the harness and
drop `s_loraPage` when ALERT opens, return afterwards) → 3 (`fw_patch` the
`#if`) → 5 + 6 (cursor stops for the chip and the DM rows) → 4 (port LORA
SETTINGS at 320×170, or add its rows to SYSTEM) → 7, 8, 9.
