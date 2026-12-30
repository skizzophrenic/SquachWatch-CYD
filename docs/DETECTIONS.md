# Detection signatures — provenance and confidence

This file documents every signature SquachWatch-CYD matches, with
the source it came from, the confidence level, and any caveats.

Confidence:
- **High** — multiple independent sources, verified against the
  canonical research (Flock You, Marauder, Eye Spy).
- **Medium** — one or two sources, plausible but not cross-verified.
- **Low** — single source, anecdotal, may have false positives.

---

## Flock Safety — `FLOCK` — **one High prefix, the rest Low**

**Why it works:** Flock Safety cameras have on-board WiFi modules
(typically ESP32) that periodically emit probe requests searching for
available networks. The `addr1` (receiver) trick catches "sleeper"
cameras that aren't actively transmitting — they still leak their MAC
when the promiscuous listener sends them a frame.

**What the audit found.** Every prefix in this table was checked against
the IEEE registry. Exactly **one** is registered to Flock Safety:
`B4:1E:52`, the only High row. The rest (32 rows in all) are the radio
modules Flock builds on: fourteen Liteon, three Silicon Labs, two USI, a
Qualcomm Atheros block for the newer cameras, and a handful from
Flock-You's field list and DeFlock, all Low because other kit uses the
same modules.

Seventeen Espressif blocks used to sit here as well. Espressif makes the
chip in every ESP32, this board and every other SquachWatch included, so
they named all of those a Flock camera; two SquachWatches in a room
flagged each other as ALPR cameras. They came out in v1.38.0, after the
projects that test at real Flock sites stopped trusting them. One prefix
from Flock-You's list was left out on purpose: `48:27:EA` is registered
to Samsung Electronics and would call every Samsung TV a Flock camera.

So the rows stay and the *grading* changed. Confidence is now a property
of the matched signature rather than of the type:

| Grade | Meaning |
|---|---|
| **High** | The block is registered to the company that makes the product. |
| **Medium** | Registered to a parent whose range is far wider than the product — Amazon owns Ring, and also Echo, Fire TV and Kindle. |
| **Low** | A module or ODM vendor whose parts are in everything, or a block not in the IEEE registry. |

Across all 97 OUI rows in the firmware that comes out at 33 High, 4
Medium, 60 Low.

**This is what makes ALERT FILTER work.** It has always been a minimum-
confidence filter, and until now confidence was constant per type, so it
had nothing to filter on. Set it to High and a passing ESP32 stays in the
log without taking over the screen.

**Not only prefixes.** Flock is also matched by a WiFi network called
exactly `Flock` (exact, not a prefix, so "Flockhart Family WiFi" is
safe), the `flock-` / `FLOCK-` setup SSIDs, Flock's own Bluetooth
accessory service (a 128-bit UUID from a camera's firmware), the BLE
names `Flock`, `Penguin`, `Pigvision`, `Flock_Setup` and `FS Ext
Battery`, the BLE company ID `0x09C8` (XUNTONG, Flock's radio supplier),
and a battery pack that names itself with a bare ten-digit serial. That
last one is a string any gadget could carry, so it is logged Low.

**Source:** [`colonelpanichacks/flock-you`](https://github.com/colonelpanichacks/flock-you)
(MIT) — the canonical Flock detector project. OUI research by
`@NitekryDPaul` and the DeFlockJoplin community. Registrant for every
prefix verified against the IEEE MA-L registry.

**Note:** Flock has reportedly turned off Bluetooth on newer hardware, so
BLE-name based detection is opportunistic.

---

## Axon / Taser — `AXON` — **High confidence**

**Why it works:** Axon body cameras emit `AB2-`, `AB3-`, `AB4-`
SSIDs while in pairing mode. They also use the `00:25:DF` (legacy
Taser International) and `E4:05:40` (modern Axon) OUIs.

**Source:** [Axon Evidence admin docs](https://www.axon.com/help/admin-and-it/software/admin-and-it/device-management/device-settings/bwc-wifi-networks.htm)
(public) + ESPHome community OUI registry
+ Gemini-compiled signature set.

**Confidence in v1.0:** **High** for the SSID-prefix match (we catch
the camera in pairing mode). **Medium** for the OUI match (depends
on the camera being powered on and transmitting).

**Since the OUI audit** the prefixes carry their own grades: `00:25:DF`,
the legacy Taser International block, is High; `E4:05:40` and
`28:24:FF` are Low.

**In-vehicle routers: taken out (2026-11-20, removed 2026-11-30).**
Cradlepoint (`00:30:44`, `00:E0:1C`) and Sierra Wireless AirLink
(`00:A0:D5`, `28:A3:31`, `50:13:9D`, `64:CE:6E`, `84:DB:2F`,
`CC:93:4A`) were filed here at **Low** for one release. A user's log
review (issue #167) found 40 of 45 AXON rows were these routers, from
buses, ambulances and shops, and every screen, alert and count called
them body cameras. They are out of AXON; they return under a type of
their own (FLEET ROUTER) rather than this one.

---

## Camera glasses — `META` (shown as `GLASS`) — **Medium confidence**

**Why it works:** Two independent signatures.

The specific one is BLE service UUID `0xFD5F`, which Ray-Ban Meta
glasses advertise. That one is High on its own.

The broad one is the Bluetooth SIG company IDs that the dedicated
glasses-spotting apps key on: `0x01AB` Meta Platforms, `0x0D53`
Luxottica (who make Ray-Ban), and `0x03C2` Snap, for Spectacles.
(`0x058E`, Meta Platforms Technologies, was here and came out: it is
what Quest headsets send.) This is what turns a one-product
detection into a category one.

**Source:** [Eye Spy project](https://simeononsecurity.com/articles/eye-spy-passive-surveillance-detector-esp32-2026/),
the [HN "glasses to detect smart-glasses" project](https://news.ycombinator.com/item?id=46075882),
[banrays](https://github.com/NullPxl/banrays), and the company-ID list
reported for the Nearby Glasses / AntiZuck apps
([VR.org](https://vr.org/articles/smart-glasses-bluetooth-detection-apps-antizuck-2026)).

**Two more makers (2026-11-20):** Rokid `28:E8:88`, registered to
Lingban Technology (Hangzhou), Rokid's legal name, and Vuzix
`98:DA:92`, both Low: the Rokid link is press and wiki rather than
Rokid's own site, and one Vuzix block covers the Blade and M400 (with
cameras) and the Z100 (without). Looked at and left out: Even Realities,
Echo Frames and Halliday (no camera), Xreal and RayNeo (tethered, rarely
beacon), Brilliant Labs (a 128-bit service UUID only, which the tables
do not carry yet).

**Confidence:** **Medium**, and it was High before the company IDs
were added. Meta puts those same IDs on their other Bluetooth
products, Quest headsets included, so a match means a Meta radio is
nearby rather than a camera necessarily pointed at you. Graded down
deliberately: this file's rule is that a type carrying signatures of
mixed quality reports the lower one.

---

## Card skimmers — `SKIMMER` — **High confidence**

**Why it works:** Cheap Bluetooth-enabled card skimmers are built
from HC-05 / HC-06 / HC-03 modules (or similar — RN42, BT04-A)
and broadcast the module's default name. The classic
serial-port-profile (SPP) UUID `0x1101` is also exposed.

**Source:**
[Sparkfun Skimmer Scanner](https://github.com/sparkfunX/Skimmer_Scanner),
[ESP32Marauder "Detect Card Skimmers"](https://github.com/justcallmekoko/ESP32Marauder/wiki/detect-card-skimmers),
[Eye Spy](https://simeononsecurity.com/articles/eye-spy-passive-surveillance-detector-esp32-2026/).

**Confidence in v1.0:** **High** for the BLE name match.
**Medium** for the SPP UUID (some skimmers use different SPP
implementations). BT Classic inquiry is **not** enabled (it
conflicts with NimBLE on a single radio) and still has not been
switched on, so skimmers are caught by their BLE name. Three module
OUIs (`20:13:00`, `98:D3:00`, `00:1A:7D`) also match, graded Low.

---

## Raven gunshot detector — `RAVEN` — **Medium confidence**

**Why it works:** Raven devices advertise five custom service UUIDs,
`0x3100`, `0x3200`, `0x3300`, `0x3400` and `0x3500` (proprietary, not in
the Bluetooth SIG assigned range), and only those five match. From
v1.24.0 to v1.35.0 every value from `0x3100` to `0x3500` matched, on the
strength of `0x3101` and `0x3102`, the two that hand out a Raven's GPS
position. Those sit inside its GPS service rather than in its advert,
and the wide range named an NVIDIA Shield a Raven (issue #41).

**Source:** [Flock You documentation](https://github.com/colonelpanichacks/flock-you/wiki/Detection-Datasets#raven).

**Confidence in v1.0:** **Medium**. We match the UUIDs but haven't
verified them against a physical Raven device. Likely works.

---

## Apple AirTag / FindMy — `AIRTAG` — **High confidence**

**Why it works:** an AirTag, and any other tag on Apple's Find My network,
broadcasts Apple's company ID (`0x004C`) with message type `0x12`:

| Bytes | What it is |
|---|---|
| `4C 00 12 19 <status> <key...>` | The full frame, once the tag is away from its owner |
| `4C 00 12 02 <status> <hint>` | The short frame, while the owner's phone is close |
| `4C 00 07 19 xx 00 55` | An AirTag that is **not set up**: out of the box, or reset |

**Phones are not tags.** Every iPhone, iPad, Mac and pair of AirPods sends
type `0x12` as well, so the type alone proves nothing. Two bits of the status
byte (`0x30`) say what is sending, and only two of the four answers count:

| `status & 0x30` | Sender | Reported? |
|---|---|---|
| `0x00` | iPhone, iPad, Mac | no |
| `0x10` | AirTag | yes |
| `0x20` | Another brand's Find My tag, or a newer AirTag | yes, as `Find My` |
| `0x30` | AirPods | no |

Up to v1.56.0 that byte was read but not used, and any 30-byte Apple advert
counted too, so iPhones and Macs turned up as `AIRTAG`. In our own bench logs
42 of the 43 frames that had been called an AirTag came from a phone or a Mac.

**Not set up.** That AirTag is still caught. Its card says `NOT SET UP`, its
LOG row says so, and it has its own INFO page: it is not linked to a phone, so
nobody can follow it yet.

**Source:** [AirGuard](https://github.com/seemoo-lab/AirGuard) (the status
bits, `DeviceManager.kt`), the
[ESP32Marauder AirTag sniffer](https://github.com/justcallmekoko/ESP32Marauder),
the [Eye Spy](https://simeononsecurity.com/articles/eye-spy-passive-surveillance-detector-esp32-2026/)
scoring table, and captures from a real AirTag for the not-set-up frame.

**Known gap:** headphones from other brands that are on Find My can use the
same `0x20` as a tag. The ones that follow it with a pairing block are dropped;
the rest show up as `Find My`. Tags also change their address, so one tag can
make more than one LOG row over a day.

---

## Tile trackers — formerly under `AIRTAG`

In v1.0 Tile's `0xFEED` service UUID (from
[Eye Spy](https://simeononsecurity.com/articles/eye-spy-passive-surveillance-detector-esp32-2026/))
was counted as `AIRTAG`. Tile has its own `TILE` type now — see
[Tile trackers — `TILE`](#tile-trackers--tile--high-confidence) below.

---

## OpenDroneID drones — `DRONE` — **Medium confidence**

**Why it works:** ASTM F3411 Remote ID broadcasts over BLE in the
advert's **service data** under UUID `0xFFFA`. The message fills the
whole advert, so a real drone has no room left to list `0xFFFA` among
its services — which is where the check looked until v1.24.0, and why
no real drone was ever reported before then. It reads the service data
now. Drones also put Remote ID in their **WiFi beacons**, as an
ASD-STAN vendor element (`FA:0B:BC`, type `0x0D`) carrying a pack of
messages; since v1.24.0 those are logged as `DRONE` too, named by the
serial in the pack. A third kind speaks over **WiFi NAN** (also called
WiFi Aware) on channel 6: a service discovery frame for
`org.opendroneid.remoteid` with the same pack inside. That one is read too.
Parrot's drones send the pack in their beacons as well, but under Parrot's own
address block (`90:3A:E6`); those are read since v2.0.

**Source:** [ASTM F3411 spec](https://www.astm.org/f3411-22.html) +
[Eye Spy](https://simeononsecurity.com/articles/eye-spy-passive-surveillance-detector-esp32-2026/).

**What it reports:** the payload is decoded now, not just flagged.
An ASTM F3411 advert carries a 25-byte message, and three of the types
are worth reading: Basic ID gives the aircraft serial and airframe
type, Location gives its position and altitude, and System gives the
**operator's** position — where the pilot is standing. A drone sends
those as separate adverts, so the decoder accumulates them per MAC.
Offsets and scaling taken from
[opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c);
coordinates are degrees x 10^7, altitude is half-metres offset by 1000.

Every form gets the full decode — position, altitude, the operator —
on the drone's INFO page. The last three aircraft are remembered, so one
drone talking over WiFi and Bluetooth at once does not wipe its own
record. The WiFi forms are checked against frames built by
opendroneid-core-c itself.

**Bluetooth 5 Long Range:** the ESP32-S3 boards with PSRAM (the Freenove
S3s, CrowPanel 7", T-Deck Plus, T-Watch S3, StickS3, MeowKit, Wio Tracker
L2 Pro) give it a second and a half every twenty, and read the longer adverts
all the time. A look is skipped while HUNT is following something and while
a squad message or invite is on its way. Nothing else changes: the squad
still talks the old way, so every board hears every other.

**What it cannot reach:** the same signal on the other boards. The original
ESP32 is Bluetooth 4.2 and has no such radio. The ESP32-C5 has one, but
listening costs about 7 KB of internal memory those boards do not have
(measured on the Marauder V8, 2026-12-29). They all still hear Bluetooth
*Legacy*, WiFi beacons and WiFi NAN.

**Confidence:** **Medium**. Compliance is rolling out so detection is
opportunistic, and Long Range is heard only by the boards above.

---

## Motorola / Genetec ALPR — `ALPR` — **Medium confidence**

**Correction, and the reason this section was rewritten.** Until
v1.5.20 the only prefix here was `00:0E:58`, documented above as
Vigilant hardware. It is not Vigilant hardware. The IEEE registry
assigns that block to **Sonos, Inc.** of Goleta, California, in
February 2004, and still does — so every Sonos speaker within range
was being logged as a licence-plate reader. It has been removed
rather than corrected, because there was nothing to correct it to.

**Why it works:** IEEE MA-L blocks registered to the vendors who
actually sell these systems. Motorola Solutions, who absorbed
Vigilant: `00:04:7D`, `00:18:85`, `00:1F:92`, `4C:CC:34`, plus
`B8:E2:8C`, which is registered to Motorola Solutions Malaysia rather
than the US parent. Genetec, whose AutoVu line is an LPR platform:
`00:BF:15`, `0C:BF:15`.

**Source:** the IEEE registry itself, read per vendor rather than
copied from another detector — which is how the Sonos entry got in.
Vendor list cross-checked against
[FlipDeFlock](https://github.com/ReconGrunt/FlipDeFlock).

**Confidence:** **Medium** for the type. The blocks are certain; what
is not certain is that a given device on one is a plate reader rather
than some other product from a large vendor. That is the same caveat
`CAMERA` carries. Under the per-signature grading at the top of this
file the seven rows themselves are graded High, because each block
really is registered to the vendor named.

---

## Generic / covert IP cameras — `CAMERA` — **graded per row**

**Why it works:** Most consumer IP cameras use WiFi modules from a
small set of manufacturers. We match OUIs from Wyze, SimpliSafe, Arlo,
Blink, Hikvision, Amazon, Realtek, and Tuya on the consumer side (Ring has
its own type, below), plus Verkada, Avigilon (Alta), and Axis
Communications on the
commercial/institutional side — the brands actually installed in
offices, stores, and public spaces, not just homes.

**Source:** [`skizzophrenic/Cardputer-CSI-Human-Detector`](https://github.com/skizzophrenic/Cardputer-CSI-Human-Detector)
(this author's earlier work, MIT) + Gemini additions for the Tuya
and Wyze-module prefixes. Commercial-vendor OUIs (Verkada `E0:A7:00`,
Avigilon Alta `70:1A:D5`, Axis `00:40:8C`/`B8:A4:4F`) are from the
public IEEE MA-L registry via [maclookup.app](https://maclookup.app),
cross-checked per-vendor.

**Confidence in v1.0:** **High** for the listed vendors — that's the
only camera-matching path actually implemented right now. A
generic "flag any Espressif OUI as a possible camera" fallback was
discussed (see the note atop `kOuiTable` in `signatures.cpp`) but
would need a real audit of Espressif's OUI ranges against known false
positives before shipping — it is **not** built, and the UI does not
show a Low-confidence camera reading in v1.0.

**Since the OUI audit** the rows carry their own grades: the blocks
registered to Wyze, Hikvision, Verkada, Avigilon, Axis and Arlo are
High; Amazon's two are Medium (Amazon makes far more than cameras);
Realtek, Tuya, Blink and Wyze's module block are Low. Two rows were
relabelled by the audit: `F0:27:2D` was "Hikvision" and is Amazon's,
and `28:57:BE` was "Reolink" and is Hikvision's.

**And one the audit graded instead of checking.** `BC:DD:C2` was
labelled "Arlo" and graded Low. It is registered to **Espressif**, so
it matched ESP32s -- dev boards, ESPHome sensors, smart plugs, and
SquachWatch itself -- as covert cameras, while no real Arlo was ever
matched, because none of Arlo Technology's own three blocks
(`FC:9C:98`, `48:62:64`, `A4:11:62`) were in the table at all. They are
now, at High, and the Espressif row is gone. Note that this is the
fallback the paragraph above says is *not* built: one Espressif OUI was
flagging cameras regardless, because it did not look like Espressif.
`tools/check_ouis.py` now reads this table against the IEEE registry so
the next one is caught by a job rather than by a reader.

**Dashcams (2026-11-20).** A dashcam puts up its own WiFi for its phone
app, named as its manual says, and most ride a generic Realtek or Ampak
module, so the name is the handle: `VIOFO_` / `VIOFO-`, `BlackVue`,
`70mai_`, `thinkware`, `NEXTBASE ` (the older series, with the space),
`ROVE_R`, `REDTIGER_`, and `_VANTRUE_` anywhere in the name (Vantrue
puts the model first). The three brands with their own IEEE blocks are
High on the OUI too: BlackVue `00:25:42` (Pittasoft), 70mai `44:27:F3` /
`B8:59:C8`, Thinkware `00:1F:4F`. The fleet systems in delivery vans
and trucks are OUI-only: Lytx `00:16:B2` (DriveCam, its old name),
`2C:42:05`, `50:DF:95`, `70:E4:6E`, `58:A7:48` at Medium, and Samsara
`FC:DB:21` / `28:EA:5B` at Low because the block also covers its plain
vehicle gateways. Left out: Garmin (fifteen blocks shared with every
watch and GPS, no hotspot name), Rexing (module-default names), and
Netradyne and Motive, which hold only 28-bit blocks this table cannot
express yet. Sources: the makers' manuals and support pages, the IEEE
registry.

**Hidden and mini cameras (2026-11-20).** The cheap WiFi cameras sold
for "home security" sit in access-point mode until paired, under a name
from their app's firmware. The biggest family (LookCam, HDWifiCamPro,
JXLCAM, TinyCam Pro and the other CS2/PPPP apps) names the hotspot after
the camera's own UID, `ABCD-123456-ABCDE`: three or four capitals, six
digits, five capitals. That shape is a rule (`isP2pCamSsid`), not a
word list, and no home router is named like it. Prefix rows put the
family on the label (`DGK-` HDWifiCam, `ACCQ-`/`BCCQ-`/`XCCQ-` LookCam,
`HCAM-` TinyCam) plus `CLOUDCAM_` (YCC365), `MEYE_` (Sricam), `GW_IPC`
(Yoosee), `IPC_AP_` (Zosi) and V380's `MV` + six or more digits.
Rejected as too generic: `CAM-`, `A9`, `HD-`, `Camera-`, `IPCAM-`, and
Tuya's `SmartLife-`, which every unpaired plug and bulb also uses.
Sources: the Warwick hidden-camera paper, hacked.camera's prefix table,
the apps' own pairing instructions and manuals.

---

## Samsung Galaxy SmartTag / SmartTag+ — `SAMSUNG_TAG` — **High confidence**

**Why it works:** SmartTags advertise Samsung's own Bluetooth SIG-
assigned 16-bit service UUID, `0xFD5A`, used specifically for SmartTag
discovery (Samsung also has separate assigned UUIDs for onboarding,
`0xFD59`, and firmware update, `0xFE59`, which we don't need for
detection). Unlike AirTag's manufacturer-ID scheme, this UUID isn't
shared with any of Samsung's other product lines.

**Source:** Bluetooth SIG's public 16-bit UUID assignment registry
(`0xFD5A` → Samsung Electronics) + [arXiv:2210.14702](https://arxiv.org/pdf/2210.14702),
an academic security/privacy analysis of Samsung's crowd-sourced
Bluetooth location system that reverse-engineered the SmartTag
protocol.

**Confidence in v1.0:** **High** — a dedicated, SIG-assigned UUID
specific to this product line, same tier as the META match.

---

## Google Find My Device Network trackers — `GOOGLE_TAG` — **Medium confidence**

**Why it works:** Trackers on Google's Find My Device Network
(Chipolo ONE/CARD Point, Pebblebee Card/Clip/Tag, Moto Tag) advertise
under Google's `0xFEAA` service UUID — the same UUID Google has used
for years for general-purpose "Eddystone" beacons. That reuse is the
catch: retail/asset/museum Eddystone beacons unrelated to tracking
also use `0xFEAA`, so a match here means "some Google-beacon-class
device," not specifically a tracker.

**Source:** [Google's official Find My Device Network (FMDN)
specification](https://developers.google.com/nearby/fast-pair/specifications/extensions/fmdn)
(Fast Pair extension docs).

**Confidence in v1.0:** **Medium** — real, current Google documentation,
but the UUID itself is shared with non-tracker Eddystone beacons, so
higher false-positive risk than the Samsung match above.

---

## Tile trackers — `TILE` — **High confidence**

**Why it works:** Tile devices advertise under two 16-bit Bluetooth
service UUIDs, `0xFEED` and `0xFEEC`, both officially assigned to
Tile, Inc. by the Bluetooth SIG. This match previously existed in the
codebase but was bucketed under `AIRTAG` (both being "tracker class"
devices) rather than getting its own type — it's split out here.

**Source:** Bluetooth SIG's public 16-bit UUID assignment registry
(`0xFEED` and `0xFEEC` → Tile, Inc.).

**Confidence in v1.0:** **High** — SIG-assigned UUIDs specific to this
product line, same tier as the Samsung SmartTag match above.

---

## Ring doorbells / cameras — `RING` — **High confidence**

**Why it works:** Ring (Amazon) devices are matched by their
registered WiFi MAC OUI block — 15 prefixes total, covering Ring
LLC's full public MA-L registration. Two of these prefixes previously
existed in the codebase but were bucketed under the generic `CAMERA`
type; the remaining 13 are Ring LLC's complete registered block,
added here so Ring gets its own dedicated type instead of being
indistinguishable from any other camera.

**Source:** Public IEEE MA-L registry, cross-checked via two
independent lookups (netify.ai and maclookup.app) that agree on the
same 13 prefixes for "Ring LLC" (registered 2019-03-01).

**Confidence in v1.0:** **High** — same evidentiary basis (real MA-L
registry OUI matches) as the generic `CAMERA` type. Since the OUI
audit, the 13 Ring LLC blocks are High and the two that came over from
`CAMERA` (`FC:65:DE`, `68:37:E9`) are Medium.

---

## Apple iBeacon — `IBEACON` — **High confidence**, off by default

**Why it works:** the format is fixed by Apple and every byte of the
header is specified, so this is an exact match rather than a judgement
call. Manufacturer data of `4C 00 02 15`, then a 16-byte proximity
UUID, a 2-byte major, a 2-byte minor and a measured-power byte — 25
bytes exactly.

Before this existed these were being thrown away. Apple's company ID
matched the AirTag rule, the AirTag payload check then correctly said
"not a tag", and the advert was dropped — so the most numerous
tracking transmitter most people walk past all day was the one thing
the detector deliberately ignored.

**What the log shows:** six hex digits of the proximity UUID, then
`major.minor`. The UUID is the *deployment* — every beacon a chain
owns shares it — so the same first half in two different places is the
same operator, which is the part worth seeing. Major and minor are
big-endian inside the block even though the company ID two bytes
earlier is little-endian; that is Apple's format, not a bug.

**Off by default,** and it is the only type that is. This is about
volume rather than importance: one shop can put more beacons in range
than this device would otherwise see all week, and the ALERT screen is
gated on confidence rather than type — so an exact-match signature
would mean every shelf in a supermarket taking over the display. It is
one tap away in DETECTION FILTER.

**Not the same thing as a tracker.** A beacon does not follow you. It
shouts an identifier, and an app you already installed decides to care.
The tracking is real; the beacon is only half of it.

**Source:** Apple's iBeacon specification, cross-checked against the
layout used by every open-source beacon library.

**Confidence:** **High** for "this is an iBeacon". That is all it
claims.

---

## Pentest hardware — `HACKER` — **graded per signature**

One type covering Flipper Zero, Pwnagotchi, WiFi Pineapple and the ESP
deauther family. Four products in one bucket because the useful statement
is "there is a tool for attacking radios in this room", not which model it
is — the model goes in the vendor label, and where the device announces a
name, that name goes in the log row.

Everything else this device finds is equipment that *watches*. This is
equipment that transmits at other radios, which is why it shares the red
of `DEAUTH` and `EVILTWIN` rather than the cyan of the cameras.

### Flipper Zero — two signatures, one of them exact

| Signature | Value | Grade |
|---|---|---|
| BLE service UUID | `0x3081` / `0x3082` / `0x3083` — one per case colour | **High** |
| Advertised name | begins `Flipper ` | **Medium** — the owner can change it |

**Flipper's own company ID and address block are not a Flipper Zero.**
Both used to be on this list. A Zero never sends Flipper's Bluetooth
company ID `0x0E29`, and it has no WiFi, so Flipper's IEEE block
`0C:FA:22` (which only WiFi frames are checked against) can never be one.
The thing both actually caught was the **BUSY Bar**, Flipper's desk sign:
its WiFi uses `0C:FA:22`, and until it is paired its Bluetooth advert
carries `0x0E29` beside its own UUID `0x308A`. Bench, 2026-10-14: a BUSY
Bar flagged as a hacker tool, three real Zeros beside it advertising
`0x3082`/`0x3083` from `80:E1:26` addresses and no company ID at all.

**Two constants the ecosystem gets wrong, and we do not.**

ESP32 Marauder's source comments Flipper's BLE company ID as `0x0FBA`.
`0x0FBA` is registered to **Cosonic Intelligent Technologies**, who make
headsets; Flipper Devices is `0x0E29` in the Bluetooth SIG list. Every
project that copied that constant inherited the error.

Wall-of-Flippers checks MAC prefixes `80:E1:26` and `80:E1:27`. Neither
appears anywhere in the IEEE registry — not under Flipper, not under
anybody. Real Zeros do advertise from `80:E1:26`, but an unregistered
prefix is anybody's to use, and the service UUIDs already catch every Zero.

Both are the same failure as the `00:0E:58` entry that sat here for eleven
releases labelled "Vigilant" while belonging to Sonos: a plausible constant
copied between detectors until it reads as fact. Neither is shipped, and
`test/hacker_test.cpp` pins both so a future re-import turns red.

### Pwnagotchi — the strongest signature here, because it volunteers

A pwnagotchi finds other pwnagotchis by putting a JSON blob into its own
beacon frames, in elements numbered 222. It is not obfuscated: the blob is
plain text carrying the unit's **name, identity, face, settings, uptime and
handshake count**. An element holds 255 bytes and the blob is about 650, so
it arrives in three pieces.

We do not parse JSON — pulling a parser into the promiscuous callback would
cost heap and time on every beacon in the air. The elements are walked, and
only a frame with a 222 in it is read further. `pwnd_tot` (the handshake
count), or the identity and settings together where a frame arrives cut
short, is what makes this a pwnagotchi rather than any other device with a
brace in its beacon. The `name` is what the log row shows. It is
attacker-controlled and lands in a rendered field, so anything outside
printable ASCII rejects it outright.

Every pwnagotchi beacons from the same address, `de:ad:be:ef:de:ad`, so each
gets an address of its own here, made from the start of its identity. Two in
a room are two rows. The evil-twin tracker is skipped: these frames are not
from a network anybody could be impersonating.

Up to v1.56.0 the search stopped at the 512th byte of the frame. The keys go
out in alphabetical order, which puts `pwnd_tot` near the 600th, so real
units were missed.

**Confidence: High.** Nothing else on this device is a self-declaration.

### nyanBOX — exact

A [nyanBOX](https://github.com/jbohack/nyanBOX) tells other nyanBOXes it is
there. While it sits at its menu it advertises over Bluetooth with a 128-bit
service ID that spells `nyanBOX-service!`
(`6e79616e-424f-582d-7365-727669636521`), and nothing else sends that. Its
reply to a scan adds the name `nyanBOX-` with four hex digits, and its level,
which the log row shows. The format is read from its own source (MIT).

**Confidence: High** on the service ID, **Medium** on the name alone. It goes
quiet while one of its tools is running, so one that is busy is not seen.

### WiFi Pineapple and the deauthers — circumstantial

| Signature | Value | Grade |
|---|---|---|
| Pineapple management AP | SSID prefix `Pineapple_` | **Medium** |
| Deauther control AP | SSID prefix `pwned` | **Medium** |
| Hak5 MACs | `02:C0:CA`, `02:13:37` | **Low** |
| Karma (vendor `Karma`) | one BSSID using 4+ SSIDs in 2 minutes | **Medium** |

**Karma** is the Pineapple seen by what it does rather than what it is
called, so it still works on one somebody has renamed. PineAP answers every
network name a phone asks for, and beacons a pool of them, from its own
address. An honest access point never does that: 802.11 gives each network
its own BSSID, and a multi-SSID router shows one address per name. Beacons
and probe responses both count (probe responses are how karma answers, and
are read for this alone: they stay out of the evil-twin table). A hidden
network's empty name doesn't count, so an AP that beacons hidden and answers
by name is one name, not two. The row's name is the network it was
answering to when it tripped.

What gets past it: a Pineapple set to use a fresh address per name, and
karma on 5 GHz on a board that only hears 2.4 GHz.

**Hak5 hold no IEEE registration.** The whole 40,000-row registry has no
entry for them, because their hardware is OpenWRT on ODM boards — anything
claiming a "Hak5 OUI" is naming a contract manufacturer. What they do use
are those two locally administered addresses, which is a real habit and a
real hint; but bit 1 of the first octet is set on both, so by construction
they identify no vendor and anyone can set them. The test suite enforces
that no locally-administered row is ever graded above Low.

### What is deliberately NOT in this bucket

**Bare Espressif and other generic silicon.** An ESP32 Marauder, an M5Stack
and a SquachWatch are the same chip. The Espressif prefixes
that once sat under `FLOCK` came out for exactly that reason, and they
are not coming back here. HACKER takes exact signatures only, and that is
what makes it worth alerting on.

**Receive-only and wired gear**, which no firmware change can reach:
HackRF, Ubertooth One, RTL-SDR, Proxmark3, Wi-Fi Coconut, any Alfa card in
monitor mode; Bash Bunny, Rubber Ducky, Key Croc, Shark Jack, LAN Turtle,
Packet Squirrel; and the O.MG cable except while its AP is up.

**The Pineapple Pager**, for now. It does 2.4/5/6 GHz plus BT/BLE and very
likely leaks more than the Mark VII, but no signature for it has been
published and a guess is exactly how the Sonos entry happened.

### On the counter row

`EVILTWIN` has no column of its own; its count is folded into `HACK`. A
rogue AP is not a category of hardware, it is a thing this hardware *does* —
a Pineapple running PineAP karma is an evil twin, the same box seen by its
behaviour instead of its signature. Counting them apart would split one
device across two columns and read as two problems. `DEAUTH` keeps its own
column for the same reason in reverse: a deauth flood is a burst rate, and
plenty of things that are not a Pineapple produce one.

---

## LoRaWAN operators — `LORAWAN` — **High or Medium, by address type**

Only on a board with a LoRa radio (`SQUACH_LORA`), and only while that radio
is listening on a LoRaWAN profile: set **LORA** to LORAWAN (WATCH SETTINGS on
the T-Watch; Settings > TOOLS, or LORA SETTINGS > RADIO > LISTEN TO, on the T-Deck
Plus). The mesh chats go quiet while it listens there. Everything else on
this page is WiFi or Bluetooth; this one comes from the sniffer in
`docs/LORA.md`. Its counter tile reads LWAN.

Every LoRaWAN data frame starts with the device's address in the clear, and
the front of that address is the operator's NetID. The LoRa Alliance registry
is in flash (`include/lora_netid_table.h`, 143 rows), so the board can say
whose network it is hearing without asking anybody: "Oresundskraft", "The
Things Network", "Netmore".

**One detection per operator, not per device.** A utility's meters share a
NetID and a street holds hundreds of them. The log row carries an address
made up from the NetID -- `02:4C:57` and the three NetID bytes -- so IGNORE,
SNOOZE, WATCH and HUNT work on the operator the way they work on a device.
HUNT's gauge moves when the operator's next frame lands, which is minutes
apart, and it is whichever of its devices spoke: a bearing on a network,
not on one meter.

**It alerts once.** A row in the log goes quiet after a minute, and a network
that speaks every ten minutes would otherwise come back as news every time.
The alert returns only after the operator has been unheard for an hour.

| What | Grade |
|---|---|
| DevAddr type 0-2 (the whole NetID is in the address) | **High** |
| DevAddr type 3-7 (11 to 17 bits of a 21-bit NetID) | **Medium** -- the registry row it lands on is the likeliest owner |

### What is deliberately NOT counted

- **Join requests, join accepts and Class B beacons.** None carries a
  DevAddr. A join request names the device's maker and stays in NODES.
- **NetID 0 and 1**, "private/experimental". Not an operator, and where an
  all-zero or garbage header lands.
- **A single downlink.** Gateways send downlinks without a payload CRC, so
  one frame off RX2 is only as good as its header checksum. The same
  operator has to be heard twice within the hour. An uplink whose CRC held
  counts at once.

The payload is encrypted and is never touched. `test/lora_opalert_test.cpp`
pins all of the above.

---

## Your own WiFi names — `MINE` (shown as `MY ALERT`) — **High confidence**

Not a signature table: Settings → MY ALERTS lets the owner type up to eight
network names to alert on, because some of the most useful patterns are
local. It was asked for by a tester whose city's patrol cars run in-car
routers named `veh` plus the unit number, and whose county does the same.

- Checked against every beacon's SSID, after the evil-twin check and ahead
  of the OUI and SSID tables, so a name the owner asked about wins over a
  vendor guess for the same router.
- Plain text is a prefix (the built-in SSID table's rule). `*` and `?` make
  it a whole-name glob, case-insensitive. Under two fixed characters is
  refused; under three is saved with a warning.
- High confidence because the match is exact. What it means is the owner's
  call: anyone can name a router anything.
- No DEX card, not on the BINGO card and not in TYPE FILTER: the list is
  its own switch. While the list has anything in it, MINE takes the main
  screen's twelfth counter and beacons (if on) fold into TRACKER.
- Never shared with the squad: the label is the owner's own words.

---

## Smart speakers — `LISTENER` (shown in the CAM column) — **Medium; HomePod High**, off by default

Microphones in the room: the hotel or rental check, beside the hidden
cameras. Off by default in TYPE FILTER, because a speaker at home is not
news; on the main screen it counts in the CAM column.

- **Sonos**, Medium. Fifteen MA-L blocks registered to Sonos, Inc. (IEEE
  registry, 2026-11-21): `00:0E:58`, `34:7E:5C`, `38:42:0B`, `48:A6:B8`,
  `54:2A:1B`, `5C:AA:FD`, `60:F6:20`, `74:CA:60`, `78:28:CA`, `80:4A:F2`,
  `94:9F:3E`, `B8:E9:37`, `C4:38:75`, `F0:F6:C1`, `F8:5C:24`. Plus Sonos's
  Bluetooth company ID `0x05A7` and service UUID `0xFE07` (Bluetooth SIG;
  ESPresense keys Sonos on the same two). Medium rather than High because
  the maker is certain and the microphone is not: One SL, Five, Sub, Amp,
  Port, Play:1, Play:3, Playbar, Playbase, Connect and IKEA's Symfonisk line
  have none. One, Beam, Arc, Move, Roam and Era do. `00:04:3C` ("SONOS Co.
  Ltd") is a different company and is not matched.
- **HomePod**, High. Apple's Continuity "Hey Siri" message (type `0x08`,
  seven bytes) carries a device class, and `0x0007` is a HomePod
  ([furiousMAC/continuity](https://github.com/furiousMAC/continuity/blob/master/messages/hey_siri.md)).
  It is sent only when somebody nearby says "Hey Siri", so it is rare and
  certain.
- **Google Home / Nest speakers in setup**, Medium. The setup hotspot is
  `GoogleHome` and four digits (Google's own setup help). Once the speaker
  is on the room's WiFi it is a client, and that hotspot is gone.

### What is deliberately NOT matched

- **Amazon Echo.** Amazon's 205 MA-L blocks are every Kindle, Fire TV,
  Ring and Blink too. Company ID `0x0171` is what Amazon tells third-party
  Alexa Gadgets to send; `0xFE03` is the gadgets' UUID, not the Echo's. No
  public capture ties Amazon's other UUIDs to an Echo. Its `Amazon-XXXX`
  setup hotspot is used by other Amazon gear as well.
- **Google speakers on WiFi.** Google's 114 blocks are Pixels and
  Chromecasts too, and Fast Pair (`0xFE2C`) is every Android phone.
- **Nest Labs prefixes** (`64:16:66`, `18:B4:30`): thermostats, smoke alarms
  and cameras. Nest speakers use Google's blocks.
- **Bose, JBL / Harman**: their prefixes and IDs are mostly headphones, car
  audio and speakers with no microphone.

---

## License / attribution

| Source | License | Used for |
|---|---|---|
| flock-you (NitekryDPaul) | MIT (project) | Flock OUI list; v1.24.0's Flock SSID, GATT service, serial-name rule and Raven range |
| ESP32Marauder | GPL-2 | AirTag / skimmer pattern references |
| Eye Spy (simeononsecurity) | (article code) | UUID table and scoring |
| Cardputer-CSI-Human-Detector | MIT | Generic camera OUI list |
| Sparkfun Skimmer Scanner | MIT | Skimmer BT name list |
| Apple FindMy spec | public | AirTag manufacturer format |
| Google Gemini | (compilation assistance) | SSID prefixes, SPP UUID, Sierra Wireless OUI |
| arXiv:2210.14702 (academic paper) | public | Samsung SmartTag UUID |
| Google Find My Device Network spec | public | Google tracker service UUID |
| maclookup.app (IEEE MA-L registry) | public data | Verkada / Avigilon / Axis / Ring OUIs |
| netify.ai (IEEE MA-L registry) | public data | Ring OUI cross-check |
| Bluetooth SIG assigned numbers registry | public | Tile service UUIDs |
| OUI-SPY AXEOFF (colonelpanichacks) | MIT | Axon company ID `0x034D` and service UUIDs `0xFC81` / `0xFE6B` / `0xFE6C` |
| all-cameras-are-beacons (soyboi1312) | Apache-2.0 | Axon `BWCDEVICE` tag, `FS-` Flock names, BodyWorn name, the false-positive work that retired the Espressif Flock rows |
| AirGuard (seemoo-lab) | Apache-2.0 | Tracker service-data matching, DULT, Chipolo |
| Google Fast Pair FMDN spec | public | Find Hub frame types `0x40` / `0x41` |
| furiousMAC/continuity | public research | HomePod "Hey Siri" device class `0x0007` |
| ESPresense | MIT | Sonos company ID `0x05A7` / UUID `0xFE07` cross-check |
| MaxIntel Scout (Ned Walsch, maxintel.org) | MIT | 178 camera and glasses OUIs, four camera company IDs, the HeyCyan glasses service UUID (2026-11-29). Based on MaxIntel Scout by Ned Walsch, maxintel.org |
| alpr_detector (datafx) | GPL-3.0 | Body-cam, Redflex and Motorola OUIs (2026-12-13; addresses only) |
| Flock-You-Android (MaxwellDPS) | GPL-3.0 | Carmen, Dahua and EZVIZ OUIs, Verkada UUIDs, Axis company ID (2026-12-13; identifiers only) |
| eye-spy (simeononsecurity) | Apache-2.0 | Flock QCA9377 factory-default addresses (2026-12-13) |
| WardriveESP (RocketGod) | MIT | Wardrive Go bridge UUIDs and names (2026-12-13) |
| Biscuit wiki (CodeHedge) | public docs | Biscuit's name and service UUID (2026-12-13) |
| OUI-SPY detector, dev branch (colonelpanichacks) | MIT | Teal Drones, Snap, GoPro, Insta360 and PLAUD identifiers (2026-12-13) |

We use signature *data* (OUIs, UUIDs, names) as facts; we don't
copy GPL code into this project.

---

## 2026-12-13 additions: police video, plate readers, wardrivers

A sweep of four newer open detectors (datafx/alpr_detector, GPL-3.0;
MaxwellDPS/Flock-You-Android, GPL-3.0; colonelpanichacks/oui-spy-unified-blue;
simeononsecurity/eye-spy, Apache-2.0) for signatures this one lacked, plus
issue #202. Only the identifiers were taken, never code. Every OUI was read
against the IEEE MA-L registry and every UUID and company ID against the
Bluetooth SIG's lists the same day.

- **Body cameras and in-car video, `AXON`, Medium:** Utility Inc's BodyWorn
  `00:09:BC` and `00:16:ED`, VIEVU `FC:01:9E`, PRO-VISION `9C:83:BF`,
  Zepcam `48:46:8D`, Digital Barriers `00:24:39`. Each maker sells to police
  and security and little else.
- **Plate and traffic cameras, `ALPR`:** Carmen ANPR (Adaptive Recognition
  Hungary) `00:1D:4D`, High; Redflex `00:30:7E`, Medium (an older group
  block); Motorola Solutions Malaysia `10:74:6F` and `9C:86:2B`, Low, since
  those blocks are mostly radios.
- **Cameras, `CAMERA`:** Dahua `40:12:33` (High) and EZVIZ `08:53:B1`
  (Medium), gaps in families already here; Verkada's three SIG UUIDs `0xFD3A`,
  `0xFD3B`, `0xFC2C`; Axis Communications' company ID `0x0D5B`.
- **Flock:** the two factory-default addresses in a Flock camera's QCA9377
  radio images, `00:03:7F:50:00:01` and `00:03:7F:4F:00:16` (eye-spy, from a
  firmware dump), matched on all six bytes and graded Medium rather than the
  block's Low. A unit sends one only until it is provisioned.
- **Wardrivers, `HACKER` (issue #202):** the Wardrive Go phone bridge's
  128-bit service `47686F73-7445-5350-4272-696467655376` and its linked-state
  twin `0547686F-7374-4553-5042-726964675354` (RocketGod's WardriveESP, MIT;
  also GhostESP's GhostLink and Piglet), High; the bridge's names
  `WardriveESP-` and `iosESP` (scan response only), Medium. A Biscuit
  (CodeHedge) only when it is named exactly `Biscuit` **and** carries
  `4fafc201-1fb5-459e-8fcc-c5c9c331914b` -- that UUID alone is Espressif's
  BLE example and on thousands of hobby gadgets.
- **From OUI-SPY's newer detector (dev branch, MIT) and the registry:**
  police and military drones Teal Drones `B0:30:C8` and Shield AI `14:DD:48`
  (`DRONE`, Medium); Snap's own block `98:A4:0E` (`META`, Medium); GoPro's
  SIG UUIDs `0xFEA6`/`0xFEA5`; Insta360 (Arashi Vision) company ID `0x10D7`,
  UUIDs `0xFC2D`-`0xFC30` and block `F0:55:82` (`CAMERA`, Medium: it sells
  gimbals and webcams too); PLAUD voice recorders, company ID `0x0FB2` and
  block `9C:06:CF` (`LISTENER`, not yet seen on the air).
- **Voice recorders get their own switch.** PLAUD rows are `LISTENER`, but
  a recorder has a RECORDER row of its own in the TYPE FILTER that arrives
  ON (speakers stay off by default), and its alert card says VOICE RECORDER.
- **Left out, with reasons:** Motorola Solutions' Bluetooth IDs (`0x04EC`,
  `0xFE04`, `0xFD8E`: they fire on MOTOTRBO radios); Ubicquia, Neology,
  Jenoptik, Safety Vision, Seon and Decatur (mostly streetlights, tolls,
  optics, buses or radar); the MA-M and MA-S blocks of Federal Signal,
  L-3 Mobile-Vision, Kustom, ELSAG and others (`OuiEntry` is 24-bit);
  "WardriverESP32" (no source shows it); and the roughly hundred name
  patterns in Flock-You-Android with no capture behind them.

## 2026-11-29 additions: MaxIntel Scout's camera makers

Based on MaxIntel Scout by Ned Walsch, maxintel.org (MIT): the camera and
glasses makers in its signature table (`scout_sigs.h`, v1.10) that this
detector did not have. Every OUI was read against the IEEE MA-L registry the
same day and kept only where the registrant is the brand, and every company
ID against the Bluetooth SIG's list.

- **OUIs, 178:** Hikvision 83, Dahua 33, EZVIZ 15, GoPro 8, Uniview 5,
  Imilab 5, Hanwha 4, Amcrest 3, Tiandy 3, Axis 2, Bosch 2, Nest 2, FLIR 2,
  Luxottica 2 (under `META`), and one each for Vivotek, Mobotix, GeoVision,
  Hankvision, Lorex, Swann, Reolink, Yi and Vuzix (`META`). High where the
  maker sells little but surveillance, Medium where its blocks cover other
  lines too (EZVIZ, Bosch Security, Hanwha, Dahua's Zhilian brand, GoPro,
  Yi, Luxottica's Tristar factory), Low where the camera is the minority
  (Imilab's watches, Nest's thermostats, FLIR's lab gear, Vuzix).
- **Company IDs, 4:** Arlo `0x0C19`, Hikvision `0x0E25`, Yi (Shanghai
  Xiaoyi) `0x05A1`, GoPro `0x02F2`, all `CAMERA`.
- **Service UUID:** HeyCyan camera glasses,
  `7905fff0-b5ce-4e99-a40f-4b1e122d00d0`, under `META`.
- **Left out, with reasons:** Scout's DJI OUIs (all three are the Ronin and
  Osmo gimbal blocks this table already leaves out); FLIR Radiation (it makes
  radiation detectors); Scout's "FLOCK?" Espressif blocks (retired here on
  2026-10-14); its Meta OUIs (Scout itself grades them 40 of 100); the Wyze,
  Nest and DJI company IDs (the company-ID table has no per-row grade, and
  those cover locks, scales, thermostats and wireless mics as well).

## 2026-11-20 additions

Dashcams, fleet cameras and hidden cameras in setup mode under `CAMERA`,
in-vehicle routers under `AXON` at Low, two glasses makers under `META`
(the sections above have the rows and the reasoning). Every OUI was read
against the IEEE registry the same day (`tools/check_ouis.py`); every
hotspot name comes from the maker's manual or support page, or from the
hidden-camera research cited above. Also new: Google Find Hub frame
`0x41` now reads as the tag being away from its owner (`0x40` with), the
same owner state the AirTag status byte gives.

## 2026-10-14 additions and fixes

Every value below was checked against the IEEE MA-L registry or the Bluetooth
SIG's assigned numbers, except where a row says it comes from field captures.

**Added**

| Type | Signature | Value | Grade | Source |
|---|---|---|---|---|
| `AXON` | BLE company ID | `0x034D` (TASER International) | High | SIG; OUI-SPY AXEOFF |
| `AXON` | BLE service UUIDs | `0xFC81`, `0xFE6B`, `0xFE6C` (Axon / TASER) | High | SIG; OUI-SPY AXEOFF |
| `AXON` | Advert payload | ASCII `BWCDEVICE`, either byte order | High | Field captures, five owner-confirmed (all-cameras-are-beacons) |
| `AXON` | BLE name | contains `BodyWorn` (Utility's body cam remote) | High | Field capture (nite-oui-collection) |
| `AXON` | WiFi OUI | `00:1D:96` WatchGuard Video, `00:23:BD` Digital Ally | Medium | IEEE |
| `RAVEN` | WiFi OUI | `D4:11:D6` ShotSpotter, Inc. | High | IEEE |
| `FLOCK` | SSID prefix | `Flock Camera` (a camera's own hotspot, "Flock Camera net.") | High | Flock-You issue #43 |
| `FLOCK` | BLE name | `FS-` and 4-12 hex digits | High | Field capture at Flock sites |
| `META` | WiFi OUI | `98:59:49` Luxottica Group | Medium | IEEE |
| `META` | BLE UUIDs / company ID | `0xFEB7`, `0xFEB8` (Meta), `0xFE45` (Snap), `0x060C` (Vuzix) | Medium | SIG |
| `GOOGLE_TAG` | Find Hub | service data `0xFEAA` with frame `0x40` or `0x41`, and not from a phone (its flags say it speaks classic Bluetooth too) | Medium | Google FMDN spec, AirGuard |
| `GOOGLE_TAG` | DULT | UUID `0xFCB2`, the cross-maker unwanted-tracker standard | Medium | SIG; AirGuard |
| `GOOGLE_TAG` | Chipolo | UUIDs `0xFE33`, `0xFE65`; company ID `0x08C3` | Medium | SIG |
| `TILE` | BLE UUID | `0xFD84` | High | SIG |
| `CAMERA` | WiFi OUI | Blink: `3C:A0:70`, `70:AD:43`, `74:13:48`, `74:AB:93`, `C8:19:D8`, `F0:74:C1` (Medium); i-PRO `D4:2D:C5` (High) | | IEEE |
| `DRONE` | WiFi OUI | DJI (10 blocks, Medium; 4 Baiwang blocks, Low), Skydio `38:1D:14` (High), Parrot (3 Medium, 2 Low) | | IEEE |

Service UUIDs now also match when they arrive as **service data** (AD `0x16`),
which is how most trackers advertise, not only in the UUID list.

**Fixed**

- The seventeen Espressif blocks filed as "Flock-ESP32" are gone. They named
  every ESP32 a Flock camera, every SquachWatch included; field-tested projects
  no longer trust them.
- `0xFEAA` on its own was any Eddystone shop beacon. Google trackers are now
  matched on Find Hub's own frame types instead.
- Skimmer prefix `98:D3:00` (held by nobody) is now `98:D3:31`, Shenzhen
  Bolutek, the HC-05 module's maker.
- Company ID `0x058E` (Meta Platforms Technologies) is gone: it is what Quest
  headsets send, and real Ray-Ban Meta glasses send `0x01AB` with `0xFD5F`.

**Considered and left out:** Samsung `0xFD59` / `0xFD69` (Galaxy phones send
them for their own offline finding), the circulating "Meta glasses" OUIs
`7C:2A:9E` / `CC:66:0A` / `F4:03:43` / `5C:E9:1E` (Apple, HPE and nobody),
WatchGuard Technologies' `00:01:21` / `00:90:7F` (a firewall maker), and
Axon's `D8:1F:65`, which field captures support but the registry lists as
"Private".
