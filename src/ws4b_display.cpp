// SquachWatch-CYD — the 4B's Tab5TFT fallbacks (tab5_display.h): drawing that
// goes straight to `tft` instead of the sprite lands in the DPI framebuffer
// through the same picture mapping the blit uses.
#if defined(WS_P4_4B)
#include "tab5_display.h"
#include "tab5_panel.h"
#include "tab5_blit.h"
#include "ws_p4_4b_board.h"
#include <Arduino.h>

namespace Ws4bMap { uint16_t x0(int32_t lx); uint16_t y0(int32_t ly); }

void Tab5TFT::init(uint8_t) {
    // Deliberately does NOT call TFT_eSPI::init(): there is no SPI panel here.
    if (!Tab5Panel::begin()) Serial.println("[ws4b] panel did not come up; drawing goes nowhere");
    Tab5Blit::begin();
    _init_width  = _width  = TAB5_LOGICAL_W;
    _init_height = _height = TAB5_LOGICAL_H;
    rotation = 0;
    resetViewport();
}

void Tab5TFT::fillScreen(uint32_t color) { fillRect(0, 0, TAB5_LOGICAL_W, TAB5_LOGICAL_H, color); }
void Tab5TFT::drawPixel(int32_t x, int32_t y, uint32_t color) { fillRect(x, y, 1, 1, color); }

void Tab5TFT::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    if (!Tab5Panel::up() || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TAB5_LOGICAL_W) w = TAB5_LOGICAL_W - x;
    if (y + h > TAB5_LOGICAL_H) h = TAB5_LOGICAL_H - y;
    if (w <= 0 || h <= 0) return;
    int32_t nx0 = Ws4bMap::x0(x), nx1 = Ws4bMap::x0(x + w);
    int32_t ny0 = Ws4bMap::y0(y), ny1 = Ws4bMap::y0(y + h);
    if (Tab5Panel::flipped()) {
        const int32_t a = WS4B_NATIVE_W - nx1, b = WS4B_NATIVE_H - ny1;
        nx1 = WS4B_NATIVE_W - nx0; ny1 = WS4B_NATIVE_H - ny0; nx0 = a; ny0 = b;
    }
    uint16_t* const fb = Tab5Panel::frameBuffer();
    const uint16_t c = (uint16_t)color;
    for (int32_t ny = ny0; ny < ny1; ny++) {
        uint16_t* p = fb + (size_t)ny * WS4B_NATIVE_W + nx0;
        for (int32_t n = 0; n < nx1 - nx0; n++) p[n] = c;
        Tab5Panel::sync(p, (uint32_t)(nx1 - nx0) * 2);
    }
    Tab5Blit::invalidate();   // the blit's row hashes no longer describe the glass
}

void Tab5TFT::drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t color) { fillRect(x, y, w, 1, color); }
void Tab5TFT::drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t color) { fillRect(x, y, 1, h, color); }

void Tab5TFT::drawLine(int32_t xs, int32_t ys, int32_t xe, int32_t ye, uint32_t color) {
    int32_t dx = abs(xe - xs), sx = xs < xe ? 1 : -1;
    int32_t dy = -abs(ye - ys), sy = ys < ye ? 1 : -1;
    int32_t err = dx + dy;
    for (;;) {
        drawPixel(xs, ys, color);
        if (xs == xe && ys == ye) break;
        int32_t e2 = 2 * err;
        if (e2 >= dy) { err += dy; xs += sx; }
        if (e2 <= dx) { err += dx; ys += sy; }
    }
}

uint16_t Tab5TFT::readPixel(int32_t x, int32_t y) {
    if (!Tab5Panel::up() || x < 0 || y < 0 || x >= TAB5_LOGICAL_W || y >= TAB5_LOGICAL_H) return 0;
    int32_t nx = Ws4bMap::x0(x), ny = Ws4bMap::y0(y);
    if (Tab5Panel::flipped()) { nx = WS4B_NATIVE_W - 1 - nx; ny = WS4B_NATIVE_H - 1 - ny; }
    return Tab5Panel::frameBuffer()[(size_t)ny * WS4B_NATIVE_W + nx];
}

void Tab5TFT::setWindow(int32_t xs, int32_t ys, int32_t xe, int32_t ye) {
    _wx0 = _wcx = xs; _wy0 = _wcy = ys; _wx1 = xe; _wy1 = ye;
}

void Tab5TFT::pushColor(uint16_t color) {
    drawPixel(_wcx, _wcy, color);
    if (++_wcx > _wx1) { _wcx = _wx0; if (++_wcy > _wy1) _wcy = _wy0; }
}
#endif  // WS_P4_4B
