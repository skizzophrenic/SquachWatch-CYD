#pragma once
// Only the interface used by theater.cpp. No JPEG is decoded in the lifetime test.
#include <stdint.h>
#define RGB565_LITTLE_ENDIAN 0
struct JPEGDRAW { uint16_t* pPixels; int x, y, iWidth, iHeight; void* pUser; };
struct JPEGDEC {
    int openRAM(uint8_t*, int, int (*)(JPEGDRAW*)) { return 1; }
    void setPixelType(int) {}
    void setUserPointer(void*) {}
    int decode(int, int, int) { return 1; }
    void close() {}
};
