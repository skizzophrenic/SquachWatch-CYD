// SquachWatch-CYD — ASTM F3411 Remote ID decoder. See remote_id.h.
#include "remote_id.h"
#include <string.h>

namespace RemoteId {

// ---- the wire format ----------------------------------------------------
// A Bluetooth Legacy advert is a run of AD structures, each one a length
// byte, a type byte, then length-1 bytes of data. Remote ID rides in the
// Service Data structure (type 0x16) under UUID 0xFFFA, and inside that
// sits a one-byte application code, a one-byte message counter, then
// exactly 25 bytes of message.
static const uint8_t AD_SERVICE_DATA_16 = 0x16;
static const uint16_t ODID_UUID         = 0xFFFA;
static const uint8_t ODID_APP_CODE      = 0x0D;
static const uint8_t MSG_SIZE           = 25;
static const uint8_t MSG_PACK           = 0xF;   // several messages in one
static const uint8_t PACK_MAX           = 9;

// Message types live in the TOP nibble of byte 0. The bottom nibble is the
// protocol version, which we do not check: the field layouts this reads
// have been stable across every published version, and refusing to decode
// a drone because it advertised version 3 would be worse than decoding it.
static const uint8_t MSG_BASIC_ID = 0x0;
static const uint8_t MSG_LOCATION = 0x1;
static const uint8_t MSG_SYSTEM   = 0x4;

// Fixed-point scales, straight out of the reference implementation:
// coordinates are degrees x 10^7, and altitude is half-metres offset by
// 1000m so that below-sea-level values still fit an unsigned 16-bit field.
static const double LATLON_MULT = 10000000.0;
static const float  ALT_DIV     = 0.5f;
static const float  ALT_ADDER   = 1000.0f;

// Little-endian, because the standard's structs are packed and every
// device implementing it is little-endian. Read byte by byte rather than
// cast: the payload comes off the radio unaligned, and a 32-bit load at an
// odd address is a LoadStoreError exception on this chip rather than a
// slow read like it would be on a PC.
static int32_t rd32(const uint8_t* p) {
    return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                     ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}
static uint16_t rd16(const uint8_t* p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

const char* uaTypeName(uint8_t t) {
    switch (t) {
        case 1:  return "PLANE";
        case 2:  return "QUAD";
        case 3:  return "HELI";
        case 4:  return "GYRO";
        case 5:  return "VTOL";
        case 6:  return "ORNITH";
        case 7:  return "GLIDER";
        case 8:  return "KITE";
        case 9:  return "FREEBAL";
        case 10: return "CAPBAL";
        case 11: return "AIRSHIP";
        case 12: return "PARA";
        case 13: return "ROCKET";
        case 14: return "TETHER";
        case 15: return "GROUND";
        default: return "UNKNOWN";
    }
}

void reset(Info& out) { out = Info(); }

void absorb(Info& into, const Info& from) {
    if (from.haveBasic) { into.haveBasic = true; into.uaType = from.uaType; memcpy(into.serial, from.serial, sizeof into.serial); }
    if (from.haveLoc)   { into.haveLoc = true; into.lat = from.lat; into.lon = from.lon; into.altM = from.altM; }
    if (from.haveOperator) { into.haveOperator = true; into.opLat = from.opLat; into.opLon = from.opLon; }
}

// Decodes one 25-byte message body into `out`.
static bool mergeMessage(const uint8_t* m, Info& out, uint32_t now) {
    const uint8_t type = (uint8_t)((m[0] >> 4) & 0x0F);

    if (type == MSG_BASIC_ID) {
        // Byte 1 splits IDType (high) from UAType (low); the serial is the
        // next 20 bytes, space- or NUL-padded rather than terminated.
        out.uaType = (uint8_t)(m[1] & 0x0F);
        memcpy(out.serial, m + 2, 20);
        out.serial[20] = '\0';
        for (int i = 19; i >= 0; i--) {
            if (out.serial[i] == ' ' || out.serial[i] == '\0') out.serial[i] = '\0';
            else break;
        }
        out.haveBasic = true;
        out.at = now;
        return true;
    }

    if (type == MSG_LOCATION) {
        const int32_t la = rd32(m + 5);
        const int32_t lo = rd32(m + 9);
        // 0,0 is the standard's "unknown", and it is also a real place, so
        // treating it as no-fix is the lesser wrong of the two.
        if (la == 0 && lo == 0) return true;
        out.lat  = (float)((double)la / LATLON_MULT);
        out.lon  = (float)((double)lo / LATLON_MULT);
        out.altM = (float)rd16(m + 15) * ALT_DIV - ALT_ADDER;
        out.haveLoc = true;
        out.at = now;
        return true;
    }

    if (type == MSG_SYSTEM) {
        // The interesting one. Bytes 2-9 are where the pilot is standing.
        const int32_t la = rd32(m + 2);
        const int32_t lo = rd32(m + 6);
        if (la == 0 && lo == 0) return true;
        out.opLat = (float)((double)la / LATLON_MULT);
        out.opLon = (float)((double)lo / LATLON_MULT);
        out.haveOperator = true;
        out.at = now;
        return true;
    }

    // Auth, Self-ID and Operator-ID reach here. A Message Pack never does:
    // mergePack() opens those.
    return false;
}

// A Message Pack: a header byte (0xF in the top nibble), the size of one
// message (25), how many follow (1-9), then the messages back to back. Both
// WiFi forms carry one, and so does a Bluetooth 5 advert. `room` is how many
// bytes are really there.
static bool mergePack(const uint8_t* pack, uint16_t room, Info& out, uint32_t now) {
    if (room < 3 || ((pack[0] >> 4) & 0x0F) != MSG_PACK || pack[1] != MSG_SIZE) return false;
    uint8_t n = pack[2];
    if (n > PACK_MAX) n = PACK_MAX;
    // Only the messages it really holds.
    if (3u + (uint16_t)n * MSG_SIZE > room) n = (uint8_t)((room - 3) / MSG_SIZE);
    for (uint8_t k = 0; k < n; k++) mergeMessage(pack + 3 + k * MSG_SIZE, out, now);
    return true;
}

// The Remote ID service data in an advert: the pointer just past the
// AD type (UUID, app code, counter, message) and its size, or null.
static const uint8_t* findServiceData(const uint8_t* payload, uint16_t len, uint8_t& size) {
    if (!payload || len < 4) return nullptr;
    uint16_t i = 0;
    while (i < len) {
        const uint8_t adLen = payload[i];
        if (adLen == 0) break;
        if ((uint16_t)i + 1u + adLen > (uint16_t)len) break;
        const uint8_t  adType = payload[i + 1];
        const uint8_t* adData = payload + i + 2;
        const uint8_t  adSize = (uint8_t)(adLen - 1);
        if (adType == AD_SERVICE_DATA_16 && adSize >= 3 &&
            rd16(adData) == ODID_UUID && adData[2] == ODID_APP_CODE) {
            size = adSize;
            return adData;
        }
        i = (uint16_t)(i + 1 + adLen);
    }
    return nullptr;
}

bool present(const uint8_t* payload, uint16_t len) {
    uint8_t size = 0;
    return findServiceData(payload, len, size) != nullptr;
}

// ---- the WiFi Beacon form -------------------------------------------------
// A vendor-specific element (ID 221) under the ASD-STAN OUI FA:0B:BC, OUI
// type 0x0D, then a counter and a Message Pack.
static const uint8_t IE_VENDOR = 221;
static const uint8_t ASD_OUI[3] = { 0xFA, 0x0B, 0xBC };
static const uint8_t PARROT_OUI[3] = { 0x90, 0x3A, 0xE6 };   // Parrot SA: see mergeBeacon

bool mergeBeacon(const uint8_t* ies, uint16_t len, Info& out, uint32_t now) {
    if (!ies) return false;
    uint16_t i = 0;
    while ((uint32_t)i + 2u <= len) {
        const uint8_t id = ies[i], ieLen = ies[i + 1];
        const uint8_t* body = ies + i + 2;
        if ((uint32_t)i + 2u + ieLen > len) break;       // runs off the frame: stop
        // OUI (3), OUI type, counter, pack header, message size, count.
        // Parrot's drones send the same pack under their own OUI,
        // 90:3A:E6, and without ASD-STAN's 0x0D type byte.
        const bool room   = id == IE_VENDOR && ieLen >= 8;     // asked first: the last element of a frame may hold none of these bytes
        const bool asd    = room && memcmp(body, ASD_OUI, 3) == 0 && body[3] == ODID_APP_CODE;
        const bool parrot = room && memcmp(body, PARROT_OUI, 3) == 0;
        if (asd || parrot)
            return mergePack(body + 5, (uint16_t)(ieLen - 5), out, now);
        i = (uint16_t)(i + 2 + ieLen);
    }
    return false;
}

// ---- the WiFi NAN form ------------------------------------------------------
// A public action frame (category 4, action 9) under the WiFi Alliance's OUI,
// type 0x13: NAN service discovery. Then attributes, each an ID, a 16-bit
// little-endian length and its body. The Service Descriptor (3) for the
// service "org.opendroneid.remoteid" -- the six bytes are that name's hash --
// holds a counter and a Message Pack.
static const uint8_t NAN_SDF[6]  = { 0x04, 0x09, 0x50, 0x6F, 0x9A, 0x13 };
static const uint8_t NAN_ODID[6] = { 0x88, 0x69, 0x19, 0x9D, 0x92, 0x09 };

bool mergeNan(const uint8_t* body, uint16_t len, Info& out, uint32_t now) {
    if (!body || len < sizeof NAN_SDF || memcmp(body, NAN_SDF, sizeof NAN_SDF) != 0) return false;
    uint16_t i = sizeof NAN_SDF;
    while ((uint32_t)i + 3u <= len) {
        const uint16_t aLen = rd16(body + i + 1);
        const uint8_t* a = body + i + 3;
        if ((uint32_t)i + 3u + aLen > len) break;        // runs off the frame: stop
        // Service ID (6), instance, requestor, control, info length, counter.
        // Control 0x10 says service info follows directly; 0x4C are the
        // optional fields that would sit in between, which the standard's
        // form never has.
        if (body[i] == 0x03 && aLen >= 11 && memcmp(a, NAN_ODID, 6) == 0 && (a[8] & 0x5C) == 0x10) {
            const uint8_t info = a[9];
            if (info < 1 || 10u + info > aLen) return false;
            return mergePack(a + 11, (uint16_t)(info - 1), out, now);
        }
        i = (uint16_t)(i + 3 + aLen);
    }
    return false;
}

bool merge(const uint8_t* payload, uint16_t len, Info& out, uint32_t now) {
    // UUID, app code, counter, then the message itself, or a pack of them
    // where the advert is a Bluetooth 5 one with the room.
    uint8_t size = 0;
    const uint8_t* d = findServiceData(payload, len, size);
    if (!d) return false;
    if (size > 4 + MSG_SIZE && ((d[4] >> 4) & 0x0F) == MSG_PACK) return mergePack(d + 4, (uint16_t)(size - 4), out, now);
    if (size < 4 + MSG_SIZE) return false;
    return mergeMessage(d + 4, out, now);
}

}  // namespace RemoteId
