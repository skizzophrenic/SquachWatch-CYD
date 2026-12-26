// SquachWatch-CYD — one set of plain words for what was caught
#include "plain_words.h"
#include "signatures.h"

namespace Plain {

const char* name(DetectionType t, const char* vendor) {
    switch (t) {
        case DetectionType::FLOCK:       return "FLOCK CAMERA";
        case DetectionType::AXON:        return "POLICE BODY CAMERA";
        case DetectionType::META:        return "SMART GLASSES";
        case DetectionType::SKIMMER:     return "CARD SKIMMER";
        case DetectionType::RAVEN:       return "GUNSHOT SENSOR";
        case DetectionType::AIRTAG:      return "AIRTAG";
        case DetectionType::DRONE:       return "DRONE";
        case DetectionType::ALPR:        return "PLATE READER";
        case DetectionType::CAMERA:      return "SECURITY CAMERA";
        case DetectionType::SAMSUNG_TAG: return "SAMSUNG TAG";
        case DetectionType::GOOGLE_TAG:  return "GOOGLE TRACKER";
        case DetectionType::TILE:        return "TILE TRACKER";
        case DetectionType::RING:        return "RING CAMERA";
        case DetectionType::DEAUTH:      return "WIFI ATTACK";
        case DetectionType::EVILTWIN:    return "FAKE NETWORK";
        case DetectionType::IBEACON:     return "STORE BEACON";
        case DetectionType::HACKER:      return "HACKING GEAR";
        case DetectionType::LORAWAN:     return "LORAWAN NETWORK";
        case DetectionType::MINE:        return "YOUR ALERT";
        case DetectionType::LISTENER:    return isRecorderVendor(vendor) ? "VOICE RECORDER" : "SMART SPEAKER";
        default:                         return "DEVICE";
    }
}

const char* shortName(DetectionType t, const char* vendor) {
    switch (t) {
        case DetectionType::FLOCK:       return "FLOCK CAM";
        case DetectionType::AXON:        return "BODY CAMERA";
        case DetectionType::META:        return "GLASSES";
        case DetectionType::SKIMMER:     return "SKIMMER";
        case DetectionType::RAVEN:       return "SHOT SENSOR";
        case DetectionType::ALPR:        return "PLATE CAM";
        case DetectionType::CAMERA:      return "CAMERA";
        case DetectionType::GOOGLE_TAG:  return "GOOGLE TAG";
        case DetectionType::TILE:        return "TILE";
        case DetectionType::RING:        return "RING CAM";
        case DetectionType::EVILTWIN:    return "FAKE WIFI";
        case DetectionType::IBEACON:     return "BEACON";
        case DetectionType::HACKER:      return "HACKER GEAR";
        case DetectionType::LORAWAN:     return "LORAWAN";
        case DetectionType::LISTENER:    return isRecorderVendor(vendor) ? "RECORDER" : "SPEAKER";
        default:                         return name(t, vendor);
    }
}

Range range(int rssi) { return rssi >= -55 ? Range::CLOSE : rssi >= -74 ? Range::NEAR : Range::FAR; }
const char* rangeWord(int rssi) {
    switch (range(rssi)) {
        case Range::CLOSE: return "VERY CLOSE";
        case Range::NEAR:  return "NEAR";
        default:           return "FAR";
    }
}
const char* sureWord(Confidence c) {
    return c == Confidence::HIGH_CONF ? "SURE" : c == Confidence::MED_CONF ? "LIKELY" : "MAYBE";
}

const char* trendWord(int way, bool brief) {
    if (way > 0) return brief ? "CLOSER" : "GETTING CLOSER";
    if (way < 0) return brief ? "FARTHER" : "GETTING FARTHER";
    return brief ? "STEADY" : "HOLDING STEADY";
}

}  // namespace Plain
