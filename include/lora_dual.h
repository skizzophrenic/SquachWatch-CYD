// SquachWatch-CYD — which LR2021 a profile belongs on, when two are fitted.
//
// Radio A stays on Meshtastic. Radio B stays on MeshCore. A frame read off a
// radio is stamped with that radio's locked profile, so the classifier sees
// the network the modem was actually tuned to. No radio and no Arduino: the
// host test pins the assignment, and the sniffer uses this same function.
#pragma once
#include "lora_pkt.h"

namespace LoraDual {

enum class Radio : uint8_t { A = 0, B = 1 };

// profileA / profileB are 0xFF when that radio has nothing to lock to.
// active is the both-listen case: at least one of the two networks is in
// this band plan, so the sniffer should stop hopping and hold the lock.
struct Lock {
    bool    active;
    bool    haveA;
    bool    haveB;
    uint8_t profileA;
    uint8_t profileB;
};

inline Lock plan(bool haveMt, uint8_t mt, bool haveMc, uint8_t mc) {
    Lock L{};
    L.haveA = haveMt;
    L.haveB = haveMc;
    L.profileA = haveMt ? mt : 0xFF;
    L.profileB = haveMc ? mc : 0xFF;
    L.active = haveMt || haveMc;
    return L;
}

inline bool armed(Radio r, const Lock& L) {
    return r == Radio::B ? L.haveB : L.haveA;
}

inline uint8_t profileFor(Radio r, const Lock& L) {
    return r == Radio::B ? L.profileB : L.profileA;
}

// Where a transmit profile goes. MeshCore is radio B. Meshtastic, and every
// other network, is radio A — the modem the single-radio path already uses.
inline Radio radioFor(Lora::Proto hint) {
    return hint == Lora::Proto::MESHCORE ? Radio::B : Radio::A;
}

// The five air settings a lock has to keep independent. Two radios can hold
// two of these at once; one radio has to hop.
struct Air {
    uint32_t freqHz;
    uint16_t bwKhz10;
    uint8_t  sf;
    uint8_t  cr;
    uint8_t  sync;
    bool operator==(const Air& o) const {
        return freqHz == o.freqHz && bwKhz10 == o.bwKhz10 && sf == o.sf && cr == o.cr && sync == o.sync;
    }
    bool operator!=(const Air& o) const { return !(*this == o); }
};

inline Air airOf(const Lora::Profile& p) {
    return Air{ p.freqHz, p.bwKhz10, p.sf, p.cr, p.sync };
}

inline bool independent(const Air& a, const Air& b) { return a != b; }

}
