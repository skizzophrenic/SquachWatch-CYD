// TFT_eSPI drawing surface for the Freenove ST77922 and Wio L2 Pro NV3031B.
// FramePush sends the sprite to the panel in portrait chunks. Direct drawing
// uses the same rotation so screen coordinates agree with the touch driver.
#pragma once
#include <TFT_eSPI.h>
#if defined(WIO_TRACKER_L2_PRO)
#include "wio_l2.h"
namespace QspiPanel = WioL2;
#else
#include "st77922_qspi.h"
namespace QspiPanel = St77922;
#endif

class QspiTFT : public TFT_eSPI {
public:
    QspiTFT() : TFT_eSPI(QspiPanel::PANEL_W, QspiPanel::PANEL_H) {}

    // ---- hidden, not overridden -------------------------------------------
    // Non-virtual in the base and only ever called by name on the one global
    // `tft`, so name-hiding binds them to ours.
    void init(uint8_t tc = 0);
    void begin(uint8_t tc = 0) { init(tc); }
    void setRotation(uint8_t r);
    // applyColorOrder() in main.cpp sends MADCTL through these on the SPI
    // boards; the panel's MADCTL stays at 0 here (portrait, RGB).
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
    // The net under the whole app: if the sprite ever fails to allocate,
    // main.cpp reseats `canvas` to point at `tft` itself and keeps drawing.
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

    // Text, drawn into a small sprite and copied across with fillRect. The
    // library's own text routines write straight to the S3's SPI2 registers
    // -- the peripheral the panel's QSPI driver owns -- and the driver only
    // re-applies its settings when another device has had the bus, so one
    // line of boot text left every frame after it going out wrong: a green
    // cast over everything (found on the board 2026-10-09).
    void     drawChar(int32_t x, int32_t y, uint16_t c, uint32_t color, uint32_t bg, uint8_t size) override;
    int16_t  drawChar(uint16_t uniCode, int32_t x, int32_t y, uint8_t font) override;
    int16_t  drawChar(uint16_t uniCode, int32_t x, int32_t y) override;
    // The library's write bracket: SPI.beginTransaction() and the chip
    // select, on that same peripheral. Nothing to bracket here.
    void     begin_nin_write() override {}
    void     end_nin_write() override {}

    // A rectangle in rotation `rot`'s screen coordinates to the panel's own
    // portrait frame. Pure arithmetic; FramePush uses the same mapping.
    static void toPanel(uint8_t rot, int32_t x, int32_t y, int32_t w, int32_t h,
                        int32_t& px, int32_t& py, int32_t& pw, int32_t& ph);
private:
    int32_t _wx0 = 0, _wy0 = 0, _wx1 = 0, _wy1 = 0, _wcx = 0, _wcy = 0;
};
