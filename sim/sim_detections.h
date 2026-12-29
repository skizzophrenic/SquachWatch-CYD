// SquachWatch-Sim — synthetic detections for the interactive emulator.
//
// The emulator has no radios, so the only way to see the UI react to a
// detection is to hand it one. This builds a Detection that looks like
// something the real matcher would have produced: the vendor strings
// and OUIs below are lifted from src/signatures.cpp, so a triggered
// AirTag shows up on LOG and ALERT reading exactly the way a real one
// does.
//
// ONE PROFILE PER DEVICE, not per type. A type is a bucket -- HACKER is a
// Flipper Zero, a Pwnagotchi, a Pineapple and a deauther -- and each device
// has its own MORE INFO page (device_info.cpp), so each has to be summonable
// here or its page is one nobody can look at. test/device_info_test.cpp fails
// if a page has no profile. The first profile of each type is what `T AIRTAG`
// and the other by-type callers get.
//
// What this does NOT do is exercise the code that decides what counts
// as a detection. detection_sim.cpp's postBle() is `pushLog(d)` -- no
// signature match, no dedup, no reactivation of a stale entry, and no
// Settings::typeEnabled() guard. So the TYPE FILTER screen has no
// effect on anything triggered here, deliberately: filtering is a
// property of the real engine, and mirroring it into the stub would be
// testing the mirror rather than the firmware.
#pragma once
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "state.h"
#include "signatures.h"
#include "my_alerts.h"

struct SimDetectionProfile {
    DetectionType type;
    uint8_t       oui[3];
    const char*   vendor;   // as the firmware writes it; fits Detection::vendor[12]
    const char*   name;     // fits Detection::name[20]; "" where the real match has none
    int8_t        rssi;     // a plausible default; the caller can override
    bool          wifi;     // found over WiFi: gets a channel, which is how LOG tells
    const char*   label;    // what the emulator's picker calls it
};

// SIG-UUID and company-ID matches have no OUI of their own in the firmware,
// so those get a locally-administered prefix rather than one that would claim
// to be a real registration.
inline const SimDetectionProfile kSimProfiles[] = {
    // FLOCK -- the first is what `T FLOCK` gets
    { DetectionType::FLOCK,       {0xB4, 0x1E, 0x52}, "Flock-MA-L",  "",               -70, true,  "Flock camera (registered)" },
    { DetectionType::FLOCK,       {0x02, 0xF1, 0x0D}, "Flock-Cam",   "",               -66, true,  "Flock camera hotspot" },
    { DetectionType::FLOCK,       {0x24, 0xB2, 0xB9}, "Flock-Liteo", "",               -72, true,  "Liteon chip (maybe Flock)" },
    { DetectionType::FLOCK,       {0xD0, 0x39, 0x57}, "Flock",       "",               -74, true,  "Unverified Flock address" },
    { DetectionType::FLOCK,       {0x58, 0x8E, 0x81}, "Flock-SiLab", "",               -73, true,  "WiFi module (maybe Flock)" },
    { DetectionType::FLOCK,       {0x00, 0x03, 0x7F}, "Flock-QCA",   "",               -75, true,  "Qualcomm factory address" },
    { DetectionType::FLOCK,       {0x02, 0xF1, 0x0C}, "Flock-Setup", "",               -60, true,  "Flock setup network" },
    { DetectionType::FLOCK,       {0x02, 0xF1, 0x0B}, "Flock-BLE",   "FS Ext Battery", -66, false, "Flock external battery" },
    { DetectionType::FLOCK,       {0x02, 0x09, 0xC8}, "Flock-BLE",   "",               -71, false, "Flock Bluetooth (XUNTONG)" },
    // AXON
    { DetectionType::AXON,        {0x02, 0xAB, 0x03}, "Axon-Body3",  "",               -66, true,  "Axon Body 3" },
    { DetectionType::AXON,        {0x02, 0xAB, 0x02}, "Axon-Body2",  "",               -67, true,  "Axon Body 2" },
    { DetectionType::AXON,        {0x02, 0xAB, 0x04}, "Axon-Body4",  "",               -65, true,  "Axon Body 4" },
    { DetectionType::AXON,        {0x02, 0xAF, 0x1D}, "Axon-Field",  "",               -72, true,  "Axon field network" },
    { DetectionType::AXON,        {0x00, 0x25, 0xDF}, "Axon",        "",               -74, true,  "Axon / TASER hardware" },
    { DetectionType::AXON,        {0xE4, 0x05, 0x40}, "Axon-Body",   "",               -73, true,  "Axon body cam address" },
    { DetectionType::AXON,        {0x28, 0x24, 0xFF}, "Axon-Signal", "",               -70, true,  "Axon Signal sensor" },
    { DetectionType::AXON,        {0x02, 0xB3, 0xC0}, "Axon-BWC",    "",               -68, false, "Axon body cam (BWC tag)" },
    { DetectionType::AXON,        {0x00, 0x09, 0xBC}, "BodyWorn",    "BodyWorn Remote",-71, false, "BodyWorn remote" },
    { DetectionType::AXON,        {0x00, 0x1D, 0x96}, "WatchGuard",  "",               -73, true,  "WatchGuard Video" },
    { DetectionType::AXON,        {0x00, 0x23, 0xBD}, "DigitalAlly", "",               -74, true,  "Digital Ally" },
    { DetectionType::AXON,        {0x00, 0x16, 0xED}, "BodyWorn",    "",               -72, true,  "BodyWorn camera" },
    { DetectionType::AXON,        {0xFC, 0x01, 0x9E}, "VIEVU",       "",               -73, true,  "VIEVU body cam" },
    { DetectionType::AXON,        {0x9C, 0x83, 0xBF}, "PRO-VISION",  "",               -72, true,  "PRO-VISION body cam" },
    { DetectionType::AXON,        {0x48, 0x46, 0x8D}, "Zepcam",      "",               -71, true,  "Zepcam body cam" },
    { DetectionType::AXON,        {0x00, 0x24, 0x39}, "DigitalBarr", "",               -74, true,  "Digital Barriers" },
    // META
    { DetectionType::META,        {0x02, 0xFD, 0x5F}, "RayBanMeta",  "",               -66, false, "Ray-Ban Meta glasses" },
    { DetectionType::META,        {0x02, 0x01, 0xAB}, "Meta",        "",               -64, false, "Meta radio (glasses or Quest)" },
    { DetectionType::META,        {0x02, 0x0D, 0x53}, "Luxottica",   "",               -67, false, "Luxottica frames" },
    { DetectionType::META,        {0x02, 0x03, 0xC2}, "Snap",        "",               -65, false, "Snap Spectacles" },
    { DetectionType::META,        {0x02, 0x06, 0x0C}, "Vuzix",       "",               -66, false, "Vuzix glasses" },
    { DetectionType::META,        {0x28, 0xE8, 0x88}, "Rokid",       "",               -66, true,  "Rokid glasses" },
    // SKIMMER -- over Bluetooth a name match is labelled just "BLE"
    { DetectionType::SKIMMER,     {0x98, 0xD3, 0x31}, "BLE",         "HC-05",          -49, false, "HC-05 module" },
    { DetectionType::SKIMMER,     {0x02, 0x42, 0x04}, "BLE",         "RN42",           -52, false, "RN42 module" },
    { DetectionType::SKIMMER,     {0x02, 0xB7, 0x04}, "BLE",         "BT04-A",         -55, false, "BT04-A module" },
    { DetectionType::SKIMMER,     {0x20, 0x13, 0x00}, "Skim-Linvor", "linvor",         -51, false, "Linvor HC-06" },
    { DetectionType::SKIMMER,     {0x02, 0x11, 0x01}, "Skim-SPP",    "",               -53, false, "Bluetooth serial port" },
    // RAVEN, AIRTAG, DRONE
    { DetectionType::RAVEN,       {0x02, 0x31, 0x00}, "Raven",       "Gunshot Sensor", -79, false, "Raven gunshot sensor" },
    { DetectionType::AIRTAG,      {0x02, 0x00, 0x4C}, "Apple",       "AirTag",         -42, false, "Apple AirTag" },
    { DetectionType::AIRTAG,      {0x02, 0x00, 0x55}, "Apple",       "Not set up",     -50, false, "AirTag, not set up" },
    { DetectionType::AIRTAG,      {0x02, 0x12, 0x4C}, "Find My",     "",               -58, false, "Find My tag" },
    { DetectionType::DRONE,       {0x02, 0xFF, 0xFA}, "DroneID",     "OpenDroneID",    -71, false, "Drone Remote ID" },
    { DetectionType::DRONE,       {0xB0, 0x30, 0xC8}, "Teal",        "",               -70, true,  "Teal police drone" },
    // ALPR -- Motorola Solutions, which absorbed Vigilant, and Genetec AutoVu
    { DetectionType::ALPR,        {0x00, 0x04, 0x7D}, "ALPR-Mtrla",  "",               -76, true,  "Motorola plate reader" },
    { DetectionType::ALPR,        {0x00, 0xBF, 0x15}, "ALPR-Gentec", "",               -75, true,  "Genetec AutoVu" },
    { DetectionType::ALPR,        {0x00, 0x1D, 0x4D}, "ALPR-Carmen", "",               -74, true,  "Carmen ANPR" },
    { DetectionType::ALPR,        {0x00, 0x30, 0x7E}, "Redflex",     "",               -76, true,  "Redflex traffic camera" },
    // CAMERA -- each maker's own prefix from the OUI table
    { DetectionType::CAMERA,      {0x2C, 0xAA, 0x8E}, "Wyze",        "",               -63, true,  "Wyze camera" },
    { DetectionType::CAMERA,      {0xB8, 0xD7, 0xAF}, "Wyze-Mod",    "",               -66, true,  "Wyze module" },
    { DetectionType::CAMERA,      {0xF8, 0x51, 0x28}, "SimpliSafe",  "",               -64, true,  "SimpliSafe" },
    { DetectionType::CAMERA,      {0xF0, 0x27, 0x2D}, "Amazon",      "",               -62, true,  "Amazon device" },
    { DetectionType::CAMERA,      {0xC0, 0x56, 0xE3}, "Hikvision",   "",               -64, true,  "Hikvision camera" },
    { DetectionType::CAMERA,      {0x00, 0xE0, 0x4C}, "Realtek",     "",               -67, true,  "Realtek chip" },
    { DetectionType::CAMERA,      {0xBC, 0xDD, 0xC2}, "Arlo",        "",               -65, true,  "Arlo camera" },
    { DetectionType::CAMERA,      {0x4C, 0x69, 0x05}, "Blink",       "",               -61, true,  "Blink camera" },
    { DetectionType::CAMERA,      {0xA4, 0xC1, 0x38}, "Tuya",        "",               -68, true,  "Tuya device" },
    { DetectionType::CAMERA,      {0xE0, 0xA7, 0x00}, "Verkada",     "",               -70, true,  "Verkada camera" },
    { DetectionType::CAMERA,      {0x70, 0x1A, 0xD5}, "Avigilon",    "",               -71, true,  "Avigilon camera" },
    { DetectionType::CAMERA,      {0x00, 0x40, 0x8C}, "Axis",        "",               -69, true,  "Axis camera" },
    // MaxIntel Scout's camera makers (2026-11-29).
    { DetectionType::CAMERA,      {0x08, 0xED, 0xED}, "Dahua",       "",               -60, true,  "Dahua camera" },
    { DetectionType::CAMERA,      {0x14, 0xBA, 0x88}, "Uniview",     "",               -61, true,  "Uniview camera" },
    { DetectionType::CAMERA,      {0x3C, 0xDA, 0x6D}, "Tiandy",      "",               -62, true,  "Tiandy camera" },
    { DetectionType::CAMERA,      {0x00, 0x09, 0x18}, "Hanwha",      "",               -63, true,  "Hanwha camera" },
    { DetectionType::CAMERA,      {0x00, 0x01, 0x31}, "Bosch",       "",               -64, true,  "Bosch camera" },
    { DetectionType::CAMERA,      {0x00, 0x02, 0xD1}, "Vivotek",     "",               -65, true,  "Vivotek camera" },
    { DetectionType::CAMERA,      {0x00, 0x03, 0xC5}, "Mobotix",     "",               -66, true,  "Mobotix camera" },
    { DetectionType::CAMERA,      {0x00, 0x13, 0xE2}, "GeoVision",   "",               -67, true,  "GeoVision camera" },
    { DetectionType::CAMERA,      {0x70, 0xB9, 0xBB}, "Hankvision",  "",               -68, true,  "Hankvision camera" },
    { DetectionType::CAMERA,      {0x00, 0x65, 0x1E}, "Amcrest",     "",               -69, true,  "Amcrest camera" },
    { DetectionType::CAMERA,      {0x00, 0x1F, 0x54}, "Lorex",       "",               -70, true,  "Lorex camera" },
    { DetectionType::CAMERA,      {0xBC, 0x51, 0xFE}, "Swann",       "",               -71, true,  "Swann camera" },
    { DetectionType::CAMERA,      {0xEC, 0x71, 0xDB}, "Reolink",     "",               -72, true,  "Reolink camera" },
    { DetectionType::CAMERA,      {0x0C, 0xA6, 0x4C}, "EZVIZ",       "",               -73, true,  "EZVIZ camera" },
    { DetectionType::CAMERA,      {0x02, 0x10, 0xD7}, "Insta360",    "",               -66, false, "Insta360 camera" },
    { DetectionType::CAMERA,      {0x58, 0x70, 0xC6}, "Yi",          "",               -74, true,  "Yi camera" },
    { DetectionType::CAMERA,      {0x60, 0x7E, 0xA4}, "Imilab",      "",               -75, true,  "Imilab device" },
    { DetectionType::CAMERA,      {0x18, 0xB4, 0x30}, "Nest",        "",               -76, true,  "Nest device" },
    { DetectionType::CAMERA,      {0x04, 0x41, 0x69}, "GoPro",       "",               -60, true,  "GoPro action cam" },
    { DetectionType::CAMERA,      {0x00, 0x1B, 0xD8}, "FLIR",        "",               -61, true,  "FLIR camera" },
    { DetectionType::CAMERA,      {0xD4, 0x2D, 0xC5}, "i-PRO",       "",               -70, true,  "i-PRO camera" },
    // The dashcam and hidden-camera hotspots: the name is the SSID, as the
    // WiFi path writes it, and the hidden camera's is its UID.
    { DetectionType::CAMERA,      {0x00, 0x25, 0x42}, "BlackVue",    "BlackVue770X-A1B2C3", -63, true, "Dashcam" },
    { DetectionType::CAMERA,      {0x2C, 0x42, 0x05}, "Lytx",        "",               -72, true,  "Fleet camera" },
    { DetectionType::CAMERA,      {0x06, 0xCA, 0x3E}, "LookCam",     "ACCQ-046396-NNMPZ", -51, true, "Hidden camera" },
    // The tag networks, Ring, and the rogue-radio behaviours
    { DetectionType::SAMSUNG_TAG, {0x02, 0xFD, 0x5A}, "Samsung",     "Galaxy SmartTag",-58, false, "Samsung SmartTag" },
    { DetectionType::GOOGLE_TAG,  {0x02, 0xFE, 0xAA}, "Google",      "Find My Device", -61, false, "Google Find My tracker" },
    { DetectionType::TILE,        {0x02, 0xFE, 0xED}, "Tile",        "Tile Mate",      -81, false, "Tile tracker" },
    { DetectionType::RING,        {0xFC, 0x65, 0xDE}, "Ring",        "Ring Doorbell",  -55, true,  "Ring doorbell" },
    { DetectionType::DEAUTH,      {0x02, 0xDE, 0xAD}, "Deauth",      "Deauth Flood",   -47, true,  "WiFi deauth flood" },
    // The name field is the impersonated SSID, as processWiFiQ() writes it.
    { DetectionType::EVILTWIN,    {0x02, 0xE7, 0x11}, "EvilTwin",    "HomeNet-5G",     -52, true,  "Evil twin AP" },
    // Six hex of the proximity UUID, then major.minor -- as the detector does.
    { DetectionType::IBEACON,     {0x02, 0x00, 0x4C}, "iBeacon",     "B9407F 10.42",   -59, false, "iBeacon" },
    // HACKER -- the prefix real Zeros advertise from, and the name they use
    { DetectionType::HACKER,      {0x80, 0xE1, 0x26}, "Flipper",     "Flipper Ozzyx",  -49, false, "Flipper Zero" },
    { DetectionType::HACKER,      {0x02, 0x50, 0x57}, "Pwnagotchi",  "rikki",          -62, true,  "Pwnagotchi" },
    { DetectionType::HACKER,      {0x06, 0x50, 0x49}, "Pineapple",   "",               -60, true,  "WiFi Pineapple" },
    { DetectionType::HACKER,      {0x0A, 0x4B, 0x41}, "Karma",       "Home WiFi",      -59, true,  "Karma attack" },
    { DetectionType::HACKER,      {0x06, 0xDE, 0xA7}, "Deauther",    "",               -57, true,  "ESP deauther" },
    { DetectionType::HACKER,      {0x02, 0xC0, 0xCA}, "Hak5-LA",     "",               -63, true,  "Hak5 address" },
    { DetectionType::HACKER,      {0x06, 0x47, 0x68}, "WardriveESP", "WardriveESP-3F2A", -58, false, "WardriveESP board" },
    { DetectionType::HACKER,      {0x06, 0xB1, 0x5C}, "Biscuit",     "Biscuit",        -61, false, "Biscuit wardriver" },
    { DetectionType::HACKER,      {0x24, 0x6F, 0x28}, "nyanBOX",     "nyanBOX-1A2B LV 12", -57, false, "nyanBOX" },
    // LORAWAN -- the made-up address Lora::OpAlert::macFor gives an operator,
    // and the operator's name where a device's would be.
    { DetectionType::LORAWAN,     {0x02, 0x4C, 0x57}, "LoRaWAN",     "Oresundskraft",  -97, false, "LoRaWAN operator" },
    // MY ALERTS -- an in-car router of the kind it was asked for. The label
    // is the first pattern on the list when there is one (see below).
    { DetectionType::MINE,        {0x02, 0x76, 0x45}, "CITY PD",     "veh912",         -64, true,  "My alert (car WiFi)" },
    // LISTENER -- a Sonos on the room's WiFi, and a HomePod that heard "Hey Siri".
    { DetectionType::LISTENER,    {0x34, 0x7E, 0x5C}, "Sonos",       "",               -58, true,  "Sonos speaker" },
    { DetectionType::LISTENER,    {0x02, 0x00, 0x4C}, "HomePod",     "",               -63, false, "HomePod" },
    { DetectionType::LISTENER,    {0x02, 0x0F, 0xB2}, "PLAUD",       "",               -64, false, "PLAUD recorder" },
};
inline const size_t kSimProfileCount = sizeof(kSimProfiles) / sizeof(kSimProfiles[0]);

inline const SimDetectionProfile* simProfileFor(DetectionType t) {
    for (size_t i = 0; i < kSimProfileCount; i++)
        if (kSimProfiles[i].type == t) return &kSimProfiles[i];
    return nullptr;
}

// Builds one synthetic sighting. `serial` varies the low three MAC
// bytes so repeated triggers of the same device read as different units
// of the same make rather than one device seen twice -- which is both
// the more interesting case for testing a scrolling log, and the
// scenario that started all this (a commute past dozens of separate
// AirTags).
//
// firstSeen is `now`, which matters: the CLEAR screen only raises the
// full-screen ALERT for a detection first seen within the last 200ms.
inline void simMakeDetection(Detection& d, const SimDetectionProfile& p, uint32_t now,
                             int rssi = 0, uint16_t serial = 0) {
    memset(&d, 0, sizeof(d));
    memcpy(d.mac, p.oui, 3);
    d.mac[3] = (uint8_t)(0xA0 + (serial >> 8));
    d.mac[4] = (uint8_t)(serial & 0xFF);
    d.mac[5] = (uint8_t)(0x5C ^ serial);
    d.rssi      = (int8_t)(rssi != 0 ? rssi : p.rssi);
    // A channel is what marks a WiFi sighting as one -- LOG's long-press
    // decides BLE or WiFi watching on channel == 0.
    d.channel   = p.wifi ? (uint8_t)(1 + (serial % 11)) : 0;
    d.type      = p.type;
    // Without this a memset leaves conf at 0, which is LOW -- and every
    // synthetic sighting would render as a shaky match.
    d.conf      = confidenceFor(p.type);
    d.vendor = p.vendor;   // a pointer into the seed table, as on the board
    snprintf(d.name,   sizeof(d.name),   "%s", p.name);
    // MY ALERTS reads as the owner's own list when they have one: their first
    // entry's label on the plate, as the board would write it.
    if (p.type == DetectionType::MINE) {
        const int8_t slot = MyAlerts::nth(0);
        if (slot >= 0) d.vendor = MyAlerts::tag((uint8_t)slot);
    }
    d.firstSeen = now;
    d.lastSeen  = now;
    d.hits      = 1;
    d.active    = true;
}

inline bool simMakeDetection(Detection& d, DetectionType type, uint32_t now,
                             int rssi = 0, uint16_t serial = 0) {
    const SimDetectionProfile* p = simProfileFor(type);
    if (!p) return false;
    simMakeDetection(d, *p, now, rssi, serial);
    return true;
}

// Every profile as JSON, for both emulators' pickers:
//   [[index, "TYPE", "label"], ...]
// Built once; the labels are ASCII with no quotes, so nothing needs escaping.
inline const char* simProfileCatalog() {
    static char buf[6144];
    if (buf[0]) return buf;
    size_t o = (size_t)snprintf(buf, sizeof buf, "[");
    for (size_t i = 0; i < kSimProfileCount && o < sizeof buf; i++)
        o += (size_t)snprintf(buf + o, sizeof buf - o, "%s[%u,\"%s\",\"%s\"]", i ? "," : "",
                              (unsigned)i, detectionTypeName(kSimProfiles[i].type), kSimProfiles[i].label);
    if (o < sizeof buf) snprintf(buf + o, sizeof buf - o, "]");
    return buf;
}
