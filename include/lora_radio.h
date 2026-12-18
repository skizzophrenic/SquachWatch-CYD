// SquachWatch-CYD — one LoRa modem behind RadioLib, or two LR2021s.
//
// The chip is chosen at build time. The boards that ship LoRa carry an SX1262
// and that is the default. -DLORA_LR2021 selects Semtech's LR2021 instead
// (the same sniffer and the same sub-GHz profiles). -DLORA_LR2021_24GHZ and
// -DLORA_LR2021_FLRC add the 2.4 GHz LoRa and FLRC rows; without them this
// wrapper never leaves sub-GHz LoRa. The calls below are that one radio.
// -DLORA_DUAL_LR2021 adds a second LR2021: those same calls stay on radio A,
// and the overloads that take an Id reach radio B. The IRQ word is the
// contract either modem is translated into, so the sniffer matches one set
// of flags whichever chip raised them.
//
// A thin wrapper that keeps RadioLib's types out of every other file. One
// caller at a time: the sniffer's own task (lora_sniffer.cpp) owns the SPI
// bus and is the only thing that calls in here after begin(). With two
// radios it still is: it finishes one radio's exchange before it starts
// the other's, which is what makes a shared SPI bus safe.
#pragma once
#include <stdint.h>
#include "lora_pkt.h"

namespace LoraRadio {

// What bring-up found, for DIAGNOSTICS and the serial log.
struct BringUp {
    bool     busyLow;       // BUSY fell after a reset pulse: something is powered on the slot
    bool     chipFound;     // an SX126x version string, or an LR2021 GetVersion
    bool     ok;            // RadioLib is up and the modem answers
    char     version[17];   // the chip's own version string, or what the bus returned
    uint8_t  tcxoDeci;      // the DIO3 voltage that worked, in tenths of a volt; 0 = crystal
    int16_t  err;           // the last RadioLib error code, 0 when ok
    uint16_t devErrors;     // the chip's own error word after bring-up (0 when the driver cannot read it)
};

// Probes the slot without RadioLib first (a reset pulse, then the version
// register), so a K1 on the card position costs milliseconds and not
// RadioLib's ten retries. Then brings the modem up, trying the TCXO voltages
// docs/LORA.md lists. False when nothing answered; r says how far it got.
bool begin(BringUp& r);
const BringUp& status();

// Reconfigure the modem for a profile. Standby first; the caller restarts
// reception afterwards. Frequency jumps beyond the last image calibration's
// reach recalibrate on the way.
bool apply(const Lora::Profile& p);

// Continuous reception, the IRQ line on every event below.
bool startReceive();
// Reception with a timeout, in milliseconds (at most ~262 s).
bool startReceiveFor(uint32_t ms);
// A CAD of `symbols` symbols (2, 4 or 8). With gotoRx, the chip drops into
// reception by itself on a hit, for at most rxMs.
// detPeak 0 = RadioLib's default for the SF; higher calls noise a preamble
// less often, at some cost in range.
bool startCad(uint8_t symbols, bool gotoRx, uint32_t rxMs, uint8_t detPeak = 0);
// True when the modem now in force has no CAD. FLRC is that modem: the survey
// listens for one short window instead, and a received frame is the hit.
// Always false on an SX1262, an SX1276, and an LR2021 that is still in LoRa.
bool detectByRx();
void standby();

// The IRQ word the sniffer matches against, and clearing some of it.
// These are the SX126x positions. An LR2021's own flags do not fit in sixteen
// bits (packet-received is bit 18), so that backend translates both ways and
// these values stay the ones irq() returns.
enum Irq : uint16_t {
    IRQ_RX_DONE   = 0x0002,
    IRQ_PREAMBLE  = 0x0004,
    IRQ_HDR_VALID = 0x0010,
    IRQ_HDR_ERR   = 0x0020,
    IRQ_CRC_ERR   = 0x0040,
    IRQ_CAD_DONE  = 0x0080,
    IRQ_CAD_HIT   = 0x0100,
    IRQ_TIMEOUT   = 0x0200,
};
uint16_t irq();
void     clearIrq(uint16_t bits);
// Blocks the calling task until the IRQ line fires or ms pass. True on the IRQ.
bool waitIrq(uint32_t ms);

// After IRQ_RX_DONE: the bytes, the signal, the header. Fills everything but
// ms/epoch/profile/proto; the caller has those. False if the read failed.
bool readPacket(Lora::Packet& pk);

// The instantaneous RSSI, for the noise floor and the spectrum sweep.
int16_t rssiNow();
// Tune only (no modem reconfiguration), for a sweep; the modem stays in RX.
bool tuneHz(uint32_t hz);

// A run of calls that should take ONE turn on a shared bus (a hop: apply()
// then startCad(); after a hit, the flag read and clear). On the T-Deck each
// exchange otherwise pays its own hand-over with the screen push, about 3 ms,
// forty times a hop (measured 2026-10-13: 130 ms a hop, every preamble
// missed). Nests; no-ops where the radio has a bus of its own.
void busHold();
void busRelease();

// One frame at `dbm`, on whatever apply() last set, blocking until it is sent
// (the T-Deck's chat compose; the bench's test frames). The caller parks the
// sniffer first: see Lora::sendText().
bool transmit(const uint8_t* d, uint8_t n, int8_t dbm);

#if LORA_BENCH_TX
// BENCH ONLY, never in a release: one frame at `dbm`, on whatever apply()
// last set, blocking until it is sent. Exists so one watch can prove another
// hears; the product is receive-only.
bool benchTransmit(const uint8_t* d, uint8_t n, int8_t dbm);
#endif

#if defined(LORA_DUAL_LR2021)
// Radio A is the modem the calls above already use. Radio B is the second
// LR2021. begin() brings both up; it returns true when either answered, and
// the BringUp it fills is A when A answered and B only when A did not.
enum class Id : uint8_t { A = 0, B = 1 };
bool ready(Id id);
const BringUp& status(Id id);
bool apply(Id id, const Lora::Profile& p);
bool startReceive(Id id);
bool startReceiveFor(Id id, uint32_t ms);
bool startCad(Id id, uint8_t symbols, bool gotoRx, uint32_t rxMs, uint8_t detPeak = 0);
void standby(Id id);
uint16_t irq(Id id);
void clearIrq(Id id, uint16_t bits);
bool waitIrq(Id id, uint32_t ms);
bool readPacket(Id id, Lora::Packet& pk);
int16_t rssiNow(Id id);
bool tuneHz(Id id, uint32_t hz);
void busHold(Id id);
void busRelease(Id id);
bool transmit(Id id, const uint8_t* d, uint8_t n, int8_t dbm);
#endif

}
