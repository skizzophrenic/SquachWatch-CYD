// SquachWatch-CYD -- the seam between the app and the 1.75C's CO5300.
//
// The same arrangement as the Freenove 3.5" (st77922_display.h says why at
// length): main.cpp upcasts its off-screen sprite to TFT_eSPI*, so TFT_eSPI
// has to stay as the TYPE, and it stops being a DRIVER. Its constructor is
// inert, the hot drawing methods are virtual, and the sprite never reaches
// the parent's bus except through pushSprite(), which this board never
// calls: FramePush's QSPI route ships the frame instead, and Co5300
// (co5300_qspi.h) owns the bus.
//
// Differences from the Freenove's: the canvas is 240x240 (the T-Watch's) and
// is scaled up and centred on the 466 px disc by the push, so the few things
// that draw straight at the panel do the same mapping for a rectangle
// (ws_s3_amoled175_board.h), and rotation is not supported -- a square
// canvas on a round panel has no use for it, and the app keeps rotation 0 on
// this board (SQW_FIXED_LANDSCAPE in main.cpp).
#pragma once
#include <TFT_eSPI.h>

class Co5300TFT : public TFT_eSPI {
public:
    Co5300TFT() : TFT_eSPI(240, 240) {}

    // ---- hidden, not overridden -------------------------------------------
    // Non-virtual in the base and only ever called by name on the one global
    // `tft`, so name-hiding binds them to ours.
    void init(uint8_t tc = 0);
    void begin(uint8_t tc = 0) { init(tc); }
    void setRotation(uint8_t) { rotation = 0; }
    // applyColorOrder() in main.cpp sends MADCTL through these on the SPI
    // boards; the panel's MADCTL stays at 0 here (RGB).
    void writecommand(uint8_t) {}
    void writecommand(uint16_t) {}
    void writedata(uint8_t) {}
    void invertDisplay(bool on);
    // No transactions and no address window from the library's side.
    void startWrite() {}
    void endWrite() {}
    void setAddrWindow(int32_t, int32_t, int32_t, int32_t) {}
    void fillScreen(uint32_t color);

    // ---- overridden virtuals ----------------------------------------------
    int16_t  width(void) override  { return _width; }
    int16_t  height(void) override { return _height; }
    void     drawPixel(int32_t x, int32_t y, uint32_t color) override;
    void     fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) override;
    void     drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t color) override;
    void     drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t color) override;
    void     drawLine(int32_t xs, int32_t ys, int32_t xe, int32_t ye, uint32_t color) override;
    uint16_t readPixel(int32_t x, int32_t y) override;
    void     pushColor(uint16_t color) override;
    void     setWindow(int32_t xs, int32_t ys, int32_t xe, int32_t ye) override;

    // Text, drawn into a small sprite and copied across with fillRect, for
    // the reason the Freenove's is: the library's own text routines write
    // straight to the SPI registers the panel's QSPI driver owns.
    void     drawChar(int32_t x, int32_t y, uint16_t c, uint32_t color, uint32_t bg, uint8_t size) override;
    int16_t  drawChar(uint16_t uniCode, int32_t x, int32_t y, uint8_t font) override;
    int16_t  drawChar(uint16_t uniCode, int32_t x, int32_t y) override;
    void     begin_nin_write() override {}
    void     end_nin_write() override {}

private:
    int32_t _wx0 = 0, _wy0 = 0, _wx1 = 0, _wy1 = 0, _wcx = 0, _wcy = 0;
};
