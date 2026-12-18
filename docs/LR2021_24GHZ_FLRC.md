# LR2021 2.4 GHz LoRa and FLRC

This sits on the LR2021 driver in [LoRa](LORA.md) ("On an LR2021"). That driver
tunes sub-GHz LoRa. This one adds the other two modems the same chip can run,
without changing an SX1262 or SX1276 build and without moving a sub-GHz
profile's index.

RadioLib stays at **7.7.1**. The calls used here are the ones that release
already has: `setBandwidth`, `setCodingRate(cr, longInterleave)`, `beginFLRC`,
`setBitRate`, `setCodingRate` for an FLRC code, `setDataShaping`,
`setSyncWord` of four bytes, `setCRC`, `fixedPacketLengthMode` and
`variablePacketLengthMode`. There is no 1.625 MHz LoRa bandwidth in that
driver, so Meshtastic's 2.4 GHz ShortTurbo and LongTurbo (SX1280, 1625 kHz)
are not rows.

No LR2021 was on the bench for this. The numbers below are the ones the
firmware and RadioLib program. Hearing them is still to be done.

## Flags

| Flag | What it adds |
|---|---|
| `-DLORA_LR2021_24GHZ=1` | 2.4 GHz LoRa rows (Meshtastic LORA_24 and ExpressLRS LoRa) |
| `-DLORA_LR2021_FLRC=1` | FLRC rows (generic bitrates and ExpressLRS FLRC) |

Both need `-DLORA_LR2021=1`. `env:lr2021` defines all three. Any other
`-DSQUACH_LORA=1` environment stays on its SX1262 until someone passes the
same flags. Dropping either feature flag leaves the other, and the sub-GHz
table, in place.

The rows are appended after the band plan and after CUSTOM. EU 868 is the
longest plan: 43 rows, plus two CUSTOM rows, plus these, still fits the
64-bit survey mask.

## Where the frequencies come from

Meshtastic's LORA_24 region is 2400.0–2483.5 MHz, spacing 0, power limit
10 dBm (`RadioInterface.cpp`). The slot count is

```
numChannels = floor((2483.5 - 2400.0) / bandwidthMHz)
freq = 2400.0 + bandwidth/2 + (djb2(presetName) % numChannels) * bandwidth
```

`Lora::meshtasticSlotHz` rounds that division. At 250 kHz the two agree
(US LongFast, 104 slots, 906.875 MHz). At 812.5 kHz they do not: the firmware
has 102 channels and the helper has 103, and a node transmits the firmware's
number. `Lr2021Hf::meshtastic24SlotHz` is the floor. LongFast lands on
**2404.46875 MHz**.

ExpressLRS hops. The 2.4 GHz grid is 2400.4 MHz plus 1 MHz steps. Every ELRS
row dwells on **2440.4 MHz** (step 40). A hop that is not on that step is not
heard. Following the hop sequence needs the binding UID and is not built.

Generic FLRC rows sit on **2440.0 MHz**, inside 2400–2483.5 once the
datasheet bandwidth of that bitrate is included.

The chip will tune 2400–2500 MHz. A row is also checked to keep
centre ± bandwidth/2 inside 2400.0–2483.5.

## 2.4 GHz LoRa

Bandwidths RadioLib 7.7.1 will program, in kHz: 31.25, 41.67, 62.5, 83.34,
101.56, 125, 203.125, 250, 406.25, 500, 812.5, 1000. Spreading factor 5–12.
Coding rate 4/5–4/8 normally. Long interleave accepts 4/4, 4/5, 4/6 and 4/8,
and rejects 4/7.

406.25 kHz does not fit the profile field, which counts in 100 Hz steps
(406.3 kHz is what `LORA LIST` prints). Both floats select the same register.
The modem write uses 406.25.

Sync word 0x2B, 16-symbol preamble, CRC on, explicit header. The payload is
the same Meshtastic frame the sub-GHz decoder already reads.

| Row | Preset | MHz | kHz | SF | CR |
|---|---|---:|---:|---:|---|
| 24 MT LongFast | LongFast | 2404.46875 | 812.5 | 11 | 4/5 |
| 24 MT MedFast | MediumFast | 2410.15625 | 812.5 | 9 | 4/5 |
| 24 MT ShortF | ShortFast | 2445.09375 | 812.5 | 7 | 4/5 |
| 24 MT ShortS | ShortSlow | 2476.78125 | 812.5 | 8 | 4/5 |
| 24 MT MedSlow | MediumSlow | 2441.84375 | 812.5 | 10 | 4/5 |
| 24 MT LongMod | LongModerate | 2427.828125 | 406.25 | 11 | 4/8 |
| 24 MT LongSlow | LongSlow | 2435.140625 | 406.25 | 12 | 4/8 |

ExpressLRS LoRa, from its 2.4 GHz air-rate table. Implicit header, CRC off
(the frame has its own), sync 0x12, long interleave, one dwell at 2440.4 MHz.
The bytes on the air are obfuscated with the binding phrase. The sniffer
labels the burst `ELRS` and does not treat the first bits as a packet type.

| Row | Rate | SF | CR | Preamble | Bytes |
|---|---|---:|---|---:|---:|
| ELRS L500 | 500 Hz | 5 | 4/6 long | 12 | 8 |
| ELRS L333 | 333 Hz, 8 ch | 5 | 4/8 long | 12 | 13 |
| ELRS L250 | 250 Hz | 6 | 4/8 long | 14 | 8 |
| ELRS L150 | 150 Hz | 7 | 4/8 long | 12 | 8 |
| ELRS L50 | 50 Hz | 8 | 4/8 long | 12 | 8 |

2.4 GHz LoRa still uses CAD. The survey's hit path is the sub-GHz one.

## FLRC

Eight bitrates, four coding rates. RadioLib maps the bitrate in kbps onto one
register value and rejects anything else. The bandwidth column is the
datasheet pair for that bitrate, not a separate setting: the chip takes the
pair as one code.

| kbps | kHz | Register |
|---:|---:|---|
| 260 | 444 | `FLRC_BR_260` |
| 325 | 444 | `FLRC_BR_325` |
| 520 | 769 | `FLRC_BR_520` |
| 650 | 888 | `FLRC_BR_650` |
| 1040 | 1333 | `FLRC_BR_1040` |
| 1300 | 1333 | `FLRC_BR_1300` |
| 2080 | 2222 | `FLRC_BR_2080` |
| 2600 | 2666 | `FLRC_BR_2600` |

Coding rates: 1/2, 3/4, 1/1 (uncoded), 2/3. Shaping the rows actually use is
Gaussian BT 0.5, or BT 1.0 for ExpressLRS. A 1-byte CRC is rejected; 0, 2, 3
and 4 are accepted.

Rows, all variable-length except the last, preamble in bits, CRC of 2 bytes
except the last:

| Row | kbps | CR | BT | Preamble | Notes |
|---|---:|---|---|---:|---|
| FLRC 260 | 260 | 2/3 | 0.5 | 16 | 2440.0 MHz, RadioLib sync |
| FLRC 650 | 650 | 2/3 | 0.5 | 16 | the library's own default rate |
| FLRC 1300 | 1300 | 2/3 | 0.5 | 16 | |
| FLRC 2600 | 2600 | 1/2 | 0.5 | 16 | fastest pair |
| FLRC ELRS | 650 | 1/2 | 1.0 | 32 | implicit 8 bytes, 3-byte CRC, 2440.4 MHz |

325, 520, 1040 and 2080 kbps are accepted by the validator and not given a
survey row.

The sync word RadioLib writes unless replaced is `2D 01 4B 1D`. ExpressLRS
builds its own from the 6-byte binding UID, in this order:

```
sync = UID[3] << 24 | UID[4] << 16 | UID[5] << 8 | UID[2]
seed = UID[0] << 8 | UID[1]
```

`LORA ELRS <12 hex digits>` stores that UID. The next time the radio is
applied to `FLRC ELRS` (leave the row and `LORA FOCUS` it again) the sync
word is programmed. `LORA ELRS OFF` returns to `2D014B1D`. The CRC seed is
not programmed: RadioLib 7.7.1's FLRC `setCRC` takes a length, not a seed, so
a bound transmitter's CRC will not match. The payload is still kept, flagged
as a CRC error. The summary says `crc (seed)` on an ELRS burst for that case.

Time on air is RadioLib 7.7.1's `getTimeOnAir` for FLRC: the stored preamble
value is expanded as `(preamble + 1) * 4` bits, plus 21, plus the sync word,
plus 16 bits when the length is variable, and the payload and CRC are then
expanded by the coding rate. Two checks, both at 650 kbps with a 4-byte sync
and an 8-byte payload: 2/3, 16-bit preamble, 2-byte CRC, fixed length, is
370 µs; 1/2, 32-bit preamble, 3-byte CRC, fixed length, is 592 µs.

FLRC has no CAD. While that modem is selected, `detectByRx()` is true and the
survey listens for 30 ms. A frame in that window is the hit, and the radio
lingers 200 ms rather than the two seconds a LoRa hit gets, because a burst
does not bring a conversation behind it. Entering FLRC calls `beginFLRC`,
which resets the chip (the library probes it again). Leaving FLRC calls
`begin()` to get LoRa back, then the ordinary setters. A hop from one FLRC
row to another does not reset.

## What the screen and the console do

The rows use group `2.4 GHZ` and the flag `PF_HF`. They show up in `LORA LIST`.
An FLRC line prints the bitrate, the coding-rate code and the four-byte sync
word instead of a spreading factor.

They are **not** in the survey mask at boot. The sub-GHz walk is unchanged,
including on `env:lr2021`, so a round is still the band plan. `LORA 24` (or
`LORA HF`) ORs every `PF_HF` row into the mask. `LORA FOCUS <n>` parks on one
row in continuous receive, which is the capture path: Meshtastic frames are
decoded by the existing decoder, anything else is labelled `2.4`, `FLRC` or
`ELRS` and the first bytes are shown. `ELRS` is marked obfuscated.

An 8-byte ELRS payload is short enough to satisfy the MeshCore header check.
Classification stops at the `PF_HF` flag, so that frame stays unnamed rather
than becoming a MeshCore packet. A real Meshtastic header (sync 0x2B, at
least 17 bytes, a non-zero node id) is still Meshtastic.

Transmit power above 1.5 GHz stays clamped to +12 dBm, which is the
high-frequency PA. The watch build does not transmit; a bench or a T-Deck
that does is held to that cap. The spectrum sweep is still 863–870 MHz.

## Files

`include/lora_lr2021_profiles.h` and `src/lora_lr2021_profiles.cpp` are the
rows, the validators, the airtime and the burst label. They build on the
host. `src/lora_lr2021_modem.cpp` is the RadioLib write, and only the LR2021
firmware image compiles it. The shared LoRa files gain a flag check at the
end of the profile list, a branch at the start of `apply` / `readPacket`,
the survey's FLRC listen, and the classifier's refusal to guess a sub-GHz
protocol for a `PF_HF` frame.
