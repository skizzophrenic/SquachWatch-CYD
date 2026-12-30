#pragma once
#include <TFT_eSPI.h>

class CoreS3Display : public TFT_eSPI {
public:
    void init();
    void setRotation(uint8_t r);
    void invertDisplay(bool invert);
    void swapRedBlue(bool swapped);
    uint16_t readPixel(int32_t x, int32_t y) override;
    void brightness(uint8_t level);
    bool readTouch(int16_t& a, int16_t& b);
    bool hasTouch();
    void pushFrame(const uint8_t* pixels, int w, int h, int x, int y);
    // A block in full colour, high byte first: SPECTRUM's strips.
    void pushStrip(int x, int y, int w, int h, const uint16_t* wire);
    void fillScreen(uint32_t color);
    void fillRect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color) override;
    void drawPixel(int32_t x, int32_t y, uint32_t color) override;
    void drawFastHLine(int32_t x, int32_t y, int32_t w, uint32_t color) override;
    void drawFastVLine(int32_t x, int32_t y, int32_t h, uint32_t color) override;
    void drawLine(int32_t x, int32_t y, int32_t x2, int32_t y2, uint32_t color) override;
    void drawChar(int32_t x, int32_t y, uint16_t c, uint32_t fg, uint32_t bg, uint8_t size) override;
    int16_t drawChar(uint16_t c, int32_t x, int32_t y, uint8_t font) override;
    int16_t drawChar(uint16_t c, int32_t x, int32_t y) override;
    void begin_nin_write() override {}
    void end_nin_write() override {}
};
