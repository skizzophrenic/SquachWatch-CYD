#if defined(CORES3)
#include <M5GFX.h>
#include "cores3_display.h"
#include "touch_fit.h"

static M5GFX lcd;
static bool nativeRgbOrder;

void CoreS3Display::init() {
    m5gfx::detect_config_t config;
    config.fixed_board = m5gfx::board_M5StackCoreS3;
    lcd.setDetectConfig(config);
    while (!lcd.init()) {
        Serial.println("[cores3] LCD initialization failed; retrying");
        delay(2000);
    }
    nativeRgbOrder = lcd.getPanel()->config().rgb_order;
}
void CoreS3Display::setRotation(uint8_t r) {
    rotation = r & 3;
    // SquachWatch rotation 1 is the CoreS3's native landscape.
    lcd.setRotation((rotation + 3) & 3);
    _width = lcd.width();
    _height = lcd.height();
    resetViewport();
}
bool CoreS3Display::hasTouch() { return lcd.getPanel() && lcd.getPanel()->getTouch(); }
bool CoreS3Display::readTouch(int16_t& a, int16_t& b) {
    int x, y;
    if (!lcd.getTouch(&x, &y)) return false;
    // The shared calibration path expects rotation-independent coordinates.
    float nx, ny;
    TouchFit::screenToNative(x, y, rotation, 240, 320, nx, ny);
    a = nx;
    b = ny;
    return true;
}
void CoreS3Display::swapRedBlue(bool swapped) {
    auto* panel = lcd.getPanel();
    if (!panel) return;
    auto config = panel->config();
    config.rgb_order = nativeRgbOrder != swapped;
    panel->config(config);
    lcd.setRotation(lcd.getRotation());
}
uint16_t CoreS3Display::readPixel(int32_t x, int32_t y) { return lcd.readPixel(x, y); }
void CoreS3Display::brightness(uint8_t level) { lcd.setBrightness(level); }
void CoreS3Display::invertDisplay(bool invert) { lcd.invertDisplay(invert); }
void CoreS3Display::pushFrame(const uint8_t* pixels, int w, int h, int x, int y) {
    lcd.pushImage(x, y, w, h, reinterpret_cast<const lgfx::rgb332_t*>(pixels));
}
void CoreS3Display::pushStrip(int x, int y, int w, int h, const uint16_t* wire) {
    lcd.pushImage(x, y, w, h, reinterpret_cast<const lgfx::swap565_t*>(wire));
}
void CoreS3Display::fillScreen(uint32_t color) { lcd.fillScreen((uint16_t)color); }
void CoreS3Display::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    lcd.fillRect(x, y, w, h, (uint16_t)color);
}
void CoreS3Display::drawPixel(int32_t x, int32_t y, uint32_t color) { lcd.drawPixel(x, y, (uint16_t)color); }
void CoreS3Display::drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t color) { fillRect(x, y, w, 1, color); }
void CoreS3Display::drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t color) { fillRect(x, y, 1, h, color); }
void CoreS3Display::drawLine(int32_t x, int32_t y, int32_t x2, int32_t y2, uint32_t color) {
    lcd.drawLine(x, y, x2, y2, (uint16_t)color);
}
void CoreS3Display::drawChar(int32_t x, int32_t y, uint16_t c, uint32_t fg, uint32_t bg, uint8_t size) {
    lcd.setTextFont(1);
    lcd.setTextSize(size);
    lcd.setTextColor((uint16_t)fg, (uint16_t)bg);
    lcd.drawChar(c, x, y);
}
int16_t CoreS3Display::drawChar(uint16_t c, int32_t x, int32_t y, uint8_t font) {
    lcd.setTextSize(textsize);
    lcd.setTextColor(textcolor, textbgcolor);
    lcd.setTextFont(font);
    return lcd.drawChar(c, x, y);
}
int16_t CoreS3Display::drawChar(uint16_t c, int32_t x, int32_t y) {
    return drawChar(c, x, y, textfont);
}
#endif
