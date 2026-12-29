// DSQWatch
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.

// Part of theme.cpp, inside namespace Theme: the finger, and the pictures
// that go beside a label.

// Where the finger is, for the button under it to light up. main.cpp says so
// every frame, and only for a touch that began on the screen being shown.
static int16_t s_fingerX = -1, s_fingerY = -1;
void setFinger(int x, int y) { s_fingerX = (int16_t)x; s_fingerY = (int16_t)y; }
static bool fingerOn(int x, int y, int w, int h) { return s_fingerX >= x && s_fingerX < x + w && s_fingerY >= y && s_fingerY < y + h; }

static const uint16_t BTN_ICON[BI_NONE][14] = {       // 14 rows of 14 dots, from the top bit
    { 0x0300, 0x1FE0, 0x3030, 0x4788, 0x1FE0, 0x3030, 0x0300, 0x0780, 0x0300, 0x0300, 0x0780, 0x0780, 0x0FC0, 0x0000 },   // SCAN
    { 0x0000, 0xDFFC, 0xDFFC, 0x0000, 0x0000, 0xDFE0, 0xDFE0, 0x0000, 0x0000, 0xDFFC, 0xDFFC, 0x0000, 0xDFC0, 0xDFC0 },   // LOG
    { 0x0000, 0x1FE0, 0x7878, 0xE01C, 0x8FC4, 0x1FE0, 0x3870, 0x2790, 0x0FC0, 0x0CC0, 0x0300, 0x0780, 0x0300, 0x0000 },   // WIFI
    { 0x0300, 0x0780, 0x0780, 0x0CC0, 0x0CC0, 0x1CE0, 0x1CE0, 0x3CF0, 0x3CF0, 0x7FF8, 0x7CF8, 0xFFFC, 0xFFFC, 0x0000 },   // WARN
    { 0x0300, 0x0300, 0x1FE0, 0x3330, 0x6018, 0x4008, 0xF33C, 0xF33C, 0x4008, 0x6018, 0x3330, 0x1FE0, 0x0300, 0x0300 },   // HUNT
    { 0x0000, 0x6018, 0x7038, 0x3870, 0x1CE0, 0x0FC0, 0x0780, 0x0780, 0x0FC0, 0x1CE0, 0x3870, 0x7038, 0x6018, 0x0000 },   // CROSS
    { 0x0FC0, 0x1FE0, 0x33F0, 0x27F0, 0x2FF0, 0x3FF0, 0x3FF0, 0x1FE0, 0x0FC0, 0x0FC0, 0x0000, 0x0FC0, 0x0FC0, 0x0780 },   // BULB
};

static void lookIcon(TFT_eSPI& t, uint8_t icon, int x, int y, int s, uint16_t c) {
    for (int j = 0; j < 14; j++) {
        uint16_t b = BTN_ICON[icon][j];
        for (int i = 0; b; ) {
            if (!(b & 0x8000)) { b <<= 1; i++; continue; }
            int run = 0; while (b & 0x8000) { run++; b <<= 1; }
            t.fillRect(x + i * s, y + j * s, run * s, s, c); i += run;
        }
    }
}
void picture(TFT_eSPI& t, uint8_t pic, int x, int y, int s, uint16_t c) { if (pic < BI_NONE) lookIcon(t, pic, x, y, s, c); }
