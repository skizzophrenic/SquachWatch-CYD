#if defined(TAB5) && defined(CROWPANEL_P4)
#include "tab5_display.h"
#include "tab5_panel.h"
#include "tab5_blit.h"
#include "tab5_board.h"
#include <Arduino.h>

void Tab5TFT::init(uint8_t) {
    if (!Tab5Panel::begin()) Serial.println("[crowp4] panel did not come up; drawing goes nowhere");
    Tab5Blit::begin();

    _init_width  = _width  = TAB5_LOGICAL_W;
    _init_height = _height = TAB5_LOGICAL_H;
    rotation = 0;
    resetViewport();
}

void Tab5TFT::fillScreen(uint32_t color) {
    fillRect(0, 0, TAB5_LOGICAL_W, TAB5_LOGICAL_H, color);
}

void Tab5TFT::drawPixel(int32_t x, int32_t y, uint32_t color) {
    fillRect(x, y, 1, 1, color);
}

void Tab5TFT::fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) {
    if (!Tab5Panel::up() || w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > TAB5_LOGICAL_W) w = TAB5_LOGICAL_W - x;
    if (y + h > TAB5_LOGICAL_H) h = TAB5_LOGICAL_H - y;
    if (w <= 0 || h <= 0) return;
    if (Tab5Panel::flipped()) { x = TAB5_LOGICAL_W - x - w; y = TAB5_LOGICAL_H - y - h; }
    uint16_t* fb = Tab5Panel::frameBuffer();
    const uint32_t stride = Tab5Panel::lineBytes() / 2;
    const uint16_t c = (uint16_t)color;
    const int32_t nx = x * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN, nw = (x + w) * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN - nx;
    const int32_t ny = CROWPANEL_P4_TOP + y * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN;
    const int32_t nh = CROWPANEL_P4_TOP + (y + h) * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN - ny;
    for (int32_t r = 0; r < nh; r++) {
        uint16_t* row = fb + (size_t)(ny + r) * stride + nx;
        for (int32_t i = 0; i < nw; i++) row[i] = c;
        Tab5Panel::sync(row, (uint32_t)nw * 2);
    }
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
    if (Tab5Panel::flipped()) { x = TAB5_LOGICAL_W - 1 - x; y = TAB5_LOGICAL_H - 1 - y; }
    const uint32_t stride = Tab5Panel::lineBytes() / 2;
    return Tab5Panel::frameBuffer()[(size_t)(CROWPANEL_P4_TOP + y * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN) * stride + x * CROWPANEL_P4_NUM / CROWPANEL_P4_DEN];
}

void Tab5TFT::setWindow(int32_t xs, int32_t ys, int32_t xe, int32_t ye) {
    _wx0 = _wcx = xs; _wy0 = _wcy = ys; _wx1 = xe; _wy1 = ye;
}

void Tab5TFT::pushColor(uint16_t color) {
    drawPixel(_wcx, _wcy, color);
    if (++_wcx > _wx1) { _wcx = _wx0; if (++_wcy > _wy1) _wcy = _wy0; }
}

#endif
