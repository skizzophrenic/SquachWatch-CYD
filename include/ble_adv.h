// SquachWatch-CYD -- stopping our own Bluetooth signal, on both kinds of host.
//
// With SQW_BT5 the library (NimBLE-Arduino 2.6.1) sends through "extended"
// advertising, and there its stop() with no number does not stop anything: it
// asks the host to clear the list, which the host refuses while a signal is on
// the air. A squad message then never went out: 3,000 refusals in a few minutes
// on the 2.8in S3, 2026-12-29. Stopping signal number 0, the only one we have,
// works. Whether it is on is asked of the host too, because the library's own
// note of it outlives a host reset.
#pragma once
#include <NimBLEDevice.h>
namespace BleAdv {
#if SQW_BT5
inline bool on()   { return ble_gap_ext_adv_active(0); }
inline bool stop() { return !on() || NimBLEDevice::getAdvertising()->stop((uint8_t)0); }
#else
inline bool on()   { return NimBLEDevice::getAdvertising()->isAdvertising(); }
inline bool stop() { return NimBLEDevice::getAdvertising()->stop(); }
#endif
}  // namespace BleAdv
