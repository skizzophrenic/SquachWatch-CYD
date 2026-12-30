// The buttons: one painter for every screen's, in the look picked under
// Settings > SCREEN > BUTTONS. Part of theme.cpp, inside namespace Theme.
// The boards with no touch screen (SQW_SMALL) keep the plain bracketed ones.

// Where the finger is, for the button under it to light up. main.cpp says so
// every frame, and only for a touch that began on the screen being shown.
static int16_t s_fingerX = -1, s_fingerY = -1;
void setFinger(int x, int y) { s_fingerX = (int16_t)x; s_fingerY = (int16_t)y; }
static bool fingerOn(int x, int y, int w, int h) { return s_fingerX >= x && s_fingerX < x + w && s_fingerY >= y && s_fingerY < y + h; }

static const char* const LOOK_NAME[LOOK_COUNT] = { "LIT CARDS", "GLOSSY", "ONE DOCK", "ARCADE KEYS", "NEON", "CLASSIC" };
const char* buttonLookName(uint8_t look) { return LOOK_NAME[look < LOOK_COUNT ? look : 0]; }
#if defined(SQW_SMALL)
bool buttonLooksOn() { return false; }
void picture(TFT_eSPI&, uint8_t, int, int, int, uint16_t) {}
void drawPicButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool on, uint8_t, uint16_t) { drawButton(t, x, y, w, h, label, on); }
void drawLookButton(TFT_eSPI&, int, int, int, int, const char*, uint16_t, bool, bool, int) {}
#else
bool buttonLooksOn() {
#if SQW_SERIOUS
    if (Settings::serious()) return false;                 // Serious Mode has its own
#endif
    return Settings::buttonLook() != LOOK_CLASSIC;
}

static const uint16_t BTN_ICON[BI_NONE][14] = {       // 14 rows of 14 dots, from the top bit
    { 0x0300, 0x1FE0, 0x3030, 0x4788, 0x1FE0, 0x3030, 0x0300, 0x0780, 0x0300, 0x0300, 0x0780, 0x0780, 0x0FC0, 0x0000 },   // SCAN
    { 0x0000, 0xDFFC, 0xDFFC, 0x0000, 0x0000, 0xDFE0, 0xDFE0, 0x0000, 0x0000, 0xDFFC, 0xDFFC, 0x0000, 0xDFC0, 0xDFC0 },   // LOG
    { 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0x0000, 0x0000, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC },   // MODE
    { 0x0000, 0x0600, 0x0E00, 0x1E00, 0x3FFC, 0x7FFC, 0xFFFC, 0x7FFC, 0x3FFC, 0x1E00, 0x0E00, 0x0600, 0x0000, 0x0000 },   // BACK
    { 0x0780, 0x7FF8, 0x7FF8, 0x0000, 0x3FF0, 0x2DB0, 0x2DB0, 0x2DB0, 0x2DB0, 0x2DB0, 0x2DB0, 0x3FF0, 0x3FF0, 0x1FE0 },   // CLEAR
    { 0x0300, 0x0380, 0x03C0, 0x3360, 0x1B30, 0x0F60, 0x07C0, 0x07C0, 0x0F60, 0x1B30, 0x3360, 0x03C0, 0x0380, 0x0300 },   // BLE
    { 0x0000, 0x1FE0, 0x7878, 0xE01C, 0x8FC4, 0x1FE0, 0x3870, 0x2790, 0x0FC0, 0x0CC0, 0x0300, 0x0780, 0x0300, 0x0000 },   // WIFI
    { 0x0300, 0x0780, 0x0780, 0x0CC0, 0x0CC0, 0x1CE0, 0x1CE0, 0x3CF0, 0x3CF0, 0x7FF8, 0x7CF8, 0xFFFC, 0xFFFC, 0x0000 },   // WARN
    { 0x0000, 0x3030, 0x7878, 0x7878, 0x7878, 0x3030, 0x0000, 0x7878, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0xFCFC, 0x0000 },   // SQUAD
    { 0x000C, 0x003C, 0x00F4, 0x03CC, 0x0F18, 0x3C38, 0xFC78, 0x7F78, 0x1FF0, 0x0EF0, 0x0C70, 0x0830, 0x0000, 0x0000 },   // SEND
    { 0x0000, 0x0000, 0xFFFC, 0xDB6C, 0xFFFC, 0xEDBC, 0xFFFC, 0xDB6C, 0xFFFC, 0xF03C, 0xFFFC, 0x0000, 0x0000, 0x0000 },   // TYPE
    { 0x0300, 0x0300, 0x1FE0, 0x3330, 0x6018, 0x4008, 0xF33C, 0xF33C, 0x4008, 0x6018, 0x3330, 0x1FE0, 0x0300, 0x0300 },   // HUNT
    { 0x7FF8, 0xFFFC, 0xCFCC, 0xCFCC, 0xFFFC, 0xFFFC, 0xFCFC, 0xFCFC, 0xFFFC, 0xFFFC, 0xCFCC, 0xCFCC, 0xFFFC, 0x7FF8 },   // DICE
    { 0x0030, 0x0078, 0x00FC, 0x0178, 0x03B0, 0x07C0, 0x0F80, 0x1F00, 0x3E00, 0x5C00, 0x6800, 0xF000, 0xE000, 0x0000 },   // PEN
    { 0x0000, 0x0780, 0x0780, 0x0780, 0x0780, 0x7FF8, 0x7FF8, 0x7FF8, 0x7FF8, 0x0780, 0x0780, 0x0780, 0x0780, 0x0000 },   // PLUS
    { 0x0000, 0x000C, 0x001C, 0x0038, 0x0070, 0xC0E0, 0xE1C0, 0x7380, 0x3F00, 0x1E00, 0x0C00, 0x0000, 0x0000, 0x0000 },   // CHECK
    { 0x0000, 0x6018, 0x7038, 0x3870, 0x1CE0, 0x0FC0, 0x0780, 0x0780, 0x0FC0, 0x1CE0, 0x3870, 0x7038, 0x6018, 0x0000 },   // CROSS
    { 0x0000, 0x3FF0, 0x7FF8, 0xFFFC, 0xCCCC, 0xCCCC, 0xFFFC, 0xFFFC, 0x7FF8, 0x3FF0, 0x1C00, 0x3800, 0x6000, 0x0000 },   // BUBBLE
    { 0x0FC0, 0x3FF0, 0x7FF8, 0x7338, 0xF33C, 0xF33C, 0xFFFC, 0xDFEC, 0xCFCC, 0x6018, 0x7878, 0x3FF0, 0x0FC0, 0x0000 },   // SMILE
    { 0x0300, 0x0780, 0x0FC0, 0x1FE0, 0x3FF0, 0x7FF8, 0xFFFC, 0x3FF0, 0x3CF0, 0x3CF0, 0x3CF0, 0x3CF0, 0x3CF0, 0x0000 },   // HOME
    { 0x0FC0, 0x1860, 0x1860, 0x1860, 0x1860, 0x7FF8, 0x7FF8, 0x7CF8, 0x7CF8, 0x7EF8, 0x7CF8, 0x7FF8, 0x7FF8, 0x0000 },   // LOCK
    { 0x0000, 0x0000, 0xFFF0, 0x8010, 0xB6D8, 0xB6DC, 0xB6DC, 0xB6DC, 0xB6D8, 0x8010, 0xFFF0, 0x0000, 0x0000, 0x0000 },   // BATTERY
    { 0x0FC0, 0x1FE0, 0x33F0, 0x27F0, 0x2FF0, 0x3FF0, 0x3FF0, 0x1FE0, 0x0FC0, 0x0FC0, 0x0000, 0x0FC0, 0x0FC0, 0x0780 },   // BULB
    { 0x0300, 0x0300, 0x0780, 0x0780, 0xFFFC, 0x7FF8, 0x3FF0, 0x1FE0, 0x1FE0, 0x3FF0, 0x3CF0, 0x7038, 0x6018, 0x0000 },   // STAR
#if SQW_LORA_BUTTON
    { 0x1800, 0x1800, 0x1800, 0x18C0, 0x1FE0, 0x1FE0, 0x1020, 0x1020, 0x1FE0, 0x1B60, 0x1FE0, 0x1B60, 0x1FE0, 0x1FE0 },   // LORA: a walkie-talkie
#endif
};

static uint16_t lmix(uint16_t c, uint16_t base, int pct) { return blend(c, base, (uint16_t)(256 - pct * 256 / 100)); }
// "[ SCAN ]" -> "SCAN", "< BACK" -> "BACK" with the arrow. Returns the picture.
static uint8_t lookWord(const char* label, char* out, size_t n) {
    size_t k = 0;
    for (const char* p = label ? label : ""; *p && k + 1 < n; p++) { if (*p == '[' || *p == ']' || (*p == ' ' && !k)) continue; out[k++] = *p; }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
    if (out[0] == '<' && out[1] == ' ') { memmove(out, out + 2, k - 1); return BI_BACK; }
    static const char* const W[] = { "SCAN", "LOG", "MODE", "BACK", "CLR", "BLE", "WIFI", "SURE?" };
    for (uint8_t i = 0; i < 8; i++) if (!strcmp(out, W[i])) return i;
    if (!strcmp(out, "AGAIN")) return BI_SCAN;
    if (!strcmp(out, "LIST")) return BI_LOG;
#if SQW_LORA_BUTTON
    if (!strncmp(out, "LORA", 4) && (!out[4] || (out[4] == ' ' && out[5] >= '0' && out[5] <= '9'))) return BI_LORA;   // "LORA", "LORA 3"
#endif
    return BI_NONE;
}
static uint16_t lookColor(uint8_t icon, const char* s) {
    if (icon == BI_LOG) return VAPOR_PINK;
#if SQW_LORA_BUTTON
    if (icon == BI_LORA) return GREEN;
#endif
    if (icon == BI_MODE || icon == BI_WIFI) return VAPOR_YELLOW;
    // What throws something away is red wherever it is.
    if (icon == BI_CLEAR || icon == BI_WARN || !strcmp(s, "REMOVE") || !strcmp(s, "WIPE?") || !strcmp(s, "FORGET")) return RED;
    return CYAN;
}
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
struct LookBox { int x, y, w, h; const char* s; uint8_t icon, size; uint16_t c; bool on, down, off; };
// The picture and the word, centred together. shade: a dark copy one dot down
// and right, or -1 for none.
static void lookFace(TFT_eSPI& t, const LookBox& b, int dy, int h, uint16_t ink, uint16_t word, int32_t shade) {
    if (!b.s[0] && b.icon == BI_NONE) return;             // only the box was wanted
    uint8_t font = 1, size = uiTextSize(t, b.size);
    t.setTextWrap(false);
    t.setTextFont(1); t.setTextSize(size);
    if (size == 1 || t.textWidth(b.s) + 1 > b.w - 6 || t.fontHeight() > h - 4) {
        size = 1; font = h >= 18 ? 2 : 1;
        t.setTextFont(font); t.setTextSize(1);
        if (font == 2 && t.textWidth(b.s) + 1 > b.w - 4) { font = 1; t.setTextFont(1); }
    }
    labelFaceStep(t, b.s, font, size, b.w - 7, h - 4);
    const int tw = b.s[0] ? t.textWidth(b.s) + 1 : 0, th = t.fontHeight();
    const int k = h >= 44 ? 2 : 1, is = 14 * k, gap = tw ? (large() ? 8 : 5) : 0;
    const bool pic = b.icon != BI_NONE && h >= 18 && tw + is + gap <= b.w - 6;
    const int x0 = b.x + (b.w - tw - (pic ? is + gap : 0)) / 2, y = b.y + dy, tx = x0 + (pic ? is + gap : 0), ty = y + (h - th) / 2, iy = y + (h - is) / 2;
    if (shade >= 0) {
        if (pic) lookIcon(t, b.icon, x0 + 1, iy + 1, k, (uint16_t)shade);
        t.setTextColor((uint16_t)shade); t.setCursor(tx + 2, ty + 1); t.print(b.s);
    }
    if (pic) lookIcon(t, b.icon, x0, iy, k, ink);
    t.setTextColor(word);
    for (int i = 0; i < 2; i++) { t.setCursor(tx + i, ty); t.print(b.s); }        // bold: twice, a dot apart
    t.setTextFont(1); t.setTextSize(1);
}
static void lookCorners(TFT_eSPI& t, int x, int y, int w, int h) {
    for (int i = 0; i < 2; i++) {
        const int e = i ? y + h - 1 : y, n = i ? e - 1 : e + 1;
        t.drawFastHLine(x, e, 2, BG); t.drawPixel(x, n, BG); t.drawFastHLine(x + w - 2, e, 2, BG); t.drawPixel(x + w - 1, n, BG);
    }
}
static void lookRise(TFT_eSPI& t, int x, int y, int w, int h, uint16_t c, int from, int to) {    // a color fading over TASKBAR, four rows at a time
    for (int j = 0; j < h; j += 4) t.fillRect(x, y + j, w, j + 4 > h ? h - j : 4, lmix(c, TASKBAR, from + (to - from) * j / h));
}
static void lookDraw(TFT_eSPI& t, uint8_t look, const LookBox& b) {
    const int x = b.x, y = b.y, w = b.w, h = b.h; const uint16_t c = b.c; const bool lit = b.on || b.down;
    switch (look) {
        case LOOK_GLOSS: {                                 // the shine of the counts up top
            const uint16_t top = lmix(WHITE, c, b.down ? 10 : 42), bot = lit ? lmix(WHITE, c, 25) : lmix(c, BG, 78);
            for (int j = 1; j < h - 1; j++) {
                uint16_t f = blend(top, bot, (uint16_t)(j * 256 / (h - 1)));
                if (j < 3) f = blend(f, WHITE, 110);
                const int in = j == 1 || j == h - 2 ? 1 : 0;
                t.drawFastHLine(x + 1 + in, y + j, w - 2 - 2 * in, f);
            }
            t.drawRoundRect(x, y, w, h, 4, lmix(c, BG, 40));
            lookFace(t, b, 0, h, BG, BG, -1);
            break;
        }
        case LOOK_DOCK:                                    // one of the dock's, on its own
            if (lit) t.fillRect(x, y, w, h, lmix(c, TASKBAR, 50)); else lookRise(t, x, y, w, h, PURPLE, 30, 4);
            t.drawRect(x, y, w, h, lmix(PURPLE, BG, 75)); lookCorners(t, x, y, w, h);
            t.fillRect(x + 6, y + h - 3, w - 12, 2, c);
            lookFace(t, b, 0, h - 1, lit ? WHITE : c, b.off ? lmix(WHITE, BG, 45) : WHITE, BG);
            break;
        case LOOK_KEYS: {                                  // a lip under each, gone when it is pressed
            const int lip = h > 32 ? 6 : h > 20 ? 4 : 2, d = b.down ? lip - 1 : 0;
            t.fillRoundRect(x, y + lip, w, h - lip, 5, lmix(c, BG, 38));
            t.fillRoundRect(x, y + d, w, h - lip, 5, lit ? lmix(WHITE, c, 35) : lmix(c, BG, 86));
            t.drawFastHLine(x + 4, y + d + 1, w - 8, lmix(WHITE, c, 65));
            t.drawRoundRect(x, y + d, w, h - lip, 5, lmix(c, BG, 45));
            lookFace(t, b, d, h - lip, BG, BG, -1);
            break;
        }
        case LOOK_NEON: {                                  // tubes on black
            const uint16_t glow = lmix(WHITE, c, 55);
            t.fillRoundRect(x, y, w, h, 6, lmix(c, BG, lit ? 45 : 10));
            t.drawRoundRect(x, y, w, h, 6, lmix(c, BG, 38));
            t.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 5, lit ? WHITE : lmix(WHITE, c, 25));
            t.drawRoundRect(x + 2, y + 2, w - 4, h - 4, 4, lmix(c, BG, 45));
            lookFace(t, b, 0, h, glow, glow, lmix(c, BG, 48));
            break;
        }
        case LOOK_CLASSIC: {                               // only here as a sample of itself: drawButton() keeps the real one
            char s[24]; snprintf(s, sizeof s, "[ %s ]", b.s);
            const uint16_t fill = lit ? PURPLE : BG;
            t.fillRect(x, y, w, h, fill); t.drawRect(x, y, w, h, PURPLE);
            t.setTextFont(1); t.setTextSize(1); t.setTextColor(lit ? labelOn(PURPLE) : CYAN, fill);
            t.setCursor(x + (w - t.textWidth(s)) / 2, y + (h - 8) / 2); t.print(s);
            break;
        }
        default:                                           // lit from below, like the pages of buttons in Settings
            if (lit) t.fillRect(x, y, w, h, lmix(c, TASKBAR, b.down ? 70 : 55)); else lookRise(t, x, y, w, h, c, 6, 42);
            t.drawRect(x, y, w, h, lit ? WHITE : lmix(c, BG, 80)); lookCorners(t, x, y, w, h);
            lookFace(t, b, 0, h, lit ? WHITE : lmix(WHITE, c, 45), b.off ? lmix(WHITE, BG, 45) : WHITE, BG);
            break;
    }
}
void drawLookButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, uint16_t col, bool on, bool down, int look) {
    char s[32]; const uint8_t icon = lookWord(label, s, sizeof s);
    lookDraw(t, look < 0 ? Settings::buttonLook() : (uint8_t)look, { x, y, w, h, s, look < 0 ? icon : (uint8_t)BI_NONE, 1, col, on, down, false });
}
// drawButton() and drawPageButton()'s: off is one there is no use pressing yet.
static void lookButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool on, bool off, uint8_t icon, uint8_t size) {
    char s[32]; const uint8_t own = lookWord(label, s, sizeof s);
    if (icon == BI_NONE) icon = own;
    lookDraw(t, Settings::buttonLook(), { x, y, w, h, s, icon, size, off ? lmix(PURPLE, BG, 60) : lookColor(own, s), on, false, off });
}
void drawPicButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool on, uint8_t pic, uint16_t col) {
    if (!buttonLooksOn()) { drawButton(t, x, y, w, h, label, on); return; }
    char s[32]; const uint8_t own = lookWord(label, s, sizeof s);
    lookDraw(t, Settings::buttonLook(), { x, y, w, h, s, pic == BI_NONE ? own : pic, 1, col ? col : lookColor(own, s), on, fingerOn(x, y, w, h), false });
}
// The bottom buttons in the dock: one piece, right across.
static void lookDockBar(TFT_eSPI& t, const ButtonBarGeom& g, const char* const* lab, int n, int on, int down) {
    const int x0 = 4, W = t.width() - 8;
    lookRise(t, x0, g.y, W, g.h, PURPLE, 30, 4);
    t.drawRect(x0, g.y, W, g.h, lmix(PURPLE, BG, 75)); lookCorners(t, x0, g.y, W, g.h);
    for (int i = 0; i < n; i++) {
        char s[16]; const uint8_t icon = lookWord(lab[i], s, sizeof s); const uint16_t c = lookColor(icon, s);
        const int a = x0 + W * i / n, e = x0 + W * (i + 1) / n; const bool lit = on == i || down == i;
        if (lit) lookRise(t, a + 1, g.y + 1, e - a - 1, g.h - 2, c, 20, 65);
        if (i) t.drawFastVLine(a, g.y + 5, g.h - 10, lmix(PURPLE, BG, 75));
        t.fillRect(a + 8, g.y + g.h - 3, e - a - 16, 2, c);
        lookFace(t, { a, g.y, e - a, g.h, s, icon, 1, c, lit, false, false }, 0, g.h - 1, lit ? WHITE : c, WHITE, BG);
    }
}
#endif
