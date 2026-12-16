#pragma once

#if defined(ZLX_ESP32_2)

class DetectionEngine;
class TFT_eSPI;

namespace SdManager {
    // Start a private, temporary Wi-Fi AP and serve the already-mounted SD card.
    // Returns false if the card is unavailable or another radio operation owns
    // the radios. The SSID is fixed; a generated password is saved in NVS.
    bool start(DetectionEngine& engine);
    void stop();
    void tick();                 // Call once from loop().
    bool active();
    const char* ssid();
    const char* password();
    const char* error();
    void drawScreen(TFT_eSPI& t);       // QR code, credentials, browser address and controls.
    bool handleTouch(int x, int y, int screenW, int screenH);
}

#endif  // ZLX_ESP32_2
