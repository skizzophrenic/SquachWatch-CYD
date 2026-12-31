// SquachWatch-CYD — theme implementation
#include "plain_words.h"
#include "due.h"
#include "theme.h"
#include "ui_ask.h"
#include "ota_core.h"
#include "draw_band.h"
#include "info_card.h"
#include "frame_prof.h"
#include "caustic_tile.h"
#include "row_pen.h"
#include "lil_guy.h"
#include "detection.h"
#include "detection_info.h"
#include "bangers_font.h"
#include "squachy.h"
#include "serious.h"
#include "settings.h"
#include "security.h"
#include "alley_bg.h"
#include <new>
#include <type_traits>

namespace Theme {

// Usable bottom of the background band, published by whichever screen
// owns the layout. -1 means nobody said, so backgrounds fall back to
// their own yEnd. Declared up here because drawFlyingToasters() reads
// it and sits well above the setters.
static int s_bgFloor   = -1;

// How much of a "frame" has elapsed since the last one, for the backgrounds
// that animate by stepping once per call. Computed once per frame at the top
// of drawActiveBackground() and read by every stepper below.
//
// Those steppers were written as `x += 0.06f` per call and nothing tied them
// to the clock, so they ran at whatever the board's frame rate was: ~54 ms a
// frame on cyd-fast, ~65 on the 40 MHz boards, 33 in the emulator -- three
// different speeds for the same animation, and nobody could tell because no
// two were ever side by side. Then the wide-line fix took cyd-fast from 18 to
// 25 fps (2026-09-11) and every one of them visibly sped up, which is how
// it was noticed at all.
//
// ANIM_REF_MS is the cadence they were tuned at -- the cyd-fast frame before
// that fix, which is the speed the owner was used to. A stepper multiplies
// its increment by s_steps, so it moves the same distance per second on any
// board, at any frame rate. Capped so a stall (a message screen, a scan)
// does not deliver ten frames' worth of motion in one jump when CLEAR
// comes back; a frame skipped is a frame skipped.
//
// The ski hill and the fireflies already did this their own way, with a
// `ds = dt / 16` per function; this is the same idea for the rest, at the
// cadence the rest were tuned at rather than retuning every constant.
static const uint32_t ANIM_REF_MS = 50;
// Where the text starts, as opposed to where the ground is. See
// setBackgroundFloor's comment in theme.h for why these are two values.
static int s_bgTextTop = -1;

// Default-initialized to the original SquachWare vaporwave values —
// applyPalette(0) (VAPRW4VE) reproduces these exactly.
uint16_t BG           = 0x0801;
uint16_t TASKBAR      = 0x0803;
uint16_t PURPLE       = 0xAC1F;
uint16_t CYAN         = 0x07FF;
uint16_t PINK         = 0xF96F;
uint16_t VAPOR_PINK   = 0xFB99;
uint16_t VAPOR_PURPLE = 0xBB5F;
uint16_t VAPOR_BLUE   = 0x067F;
uint16_t VAPOR_YELLOW = 0xFFD2;
uint16_t GREEN        = 0x07E0;
uint16_t AMBER        = 0xFD20;
uint16_t RED          = 0xF800;

// Six presets in the spirit of skizzophrenic/M5PORKCHOP_DualScreen's
// theme table (same leetspeak naming style). BG/TASKBAR stay dark
// across all of them (everything in the UI assumes a dark backdrop
// with light/colored text on top of it) — only the accent hues shift
// per theme. RED is kept literal "red" in most presets since it also
// reads as an alert-severity color, not just decoration.
const Palette kPalettes[PALETTE_COUNT] = {
    { "VAPRW4VE",   0x0801, 0x0803, 0xAC1F, 0x07FF, 0xF96F, 0xFB99, 0xBB5F, 0x067F, 0xFFD2, 0x07E0, 0xFD20, 0xF800 },
    { "CYB3RGR33N", 0x0000, 0x0120, 0x07E0, 0x2FE6, 0x8FE8, 0xAFEA, 0x5FE9, 0x07E8, 0xCFEA, 0x07E0, 0xFFE0, 0xF800 },
    { "AMB3RTERM",  0x0800, 0x1000, 0xFD20, 0xFEA0, 0xFCC0, 0xFDE0, 0xFB80, 0xFC40, 0xFFE0, 0xFEA0, 0xFD20, 0xF800 },
    { "BUBBL3GUM",  0x1002, 0x2004, 0xF81F, 0xFB9D, 0xF96F, 0xFB99, 0xE01F, 0xFA1F, 0xFFF0, 0xFB56, 0xFD20, 0xF800 },
    { "GH0ST",      0x0000, 0x2104, 0xFFFF, 0xF79E, 0xC638, 0xEF7D, 0xB5B6, 0xDEFB, 0xFFFF, 0xFFFF, 0xFFFF, 0xF800 },
    { "BL00D",      0x1000, 0x2000, 0xF800, 0xFB2C, 0xFAEB, 0xF9AB, 0xC0C4, 0xF9CB, 0xFC60, 0xF800, 0xFD20, 0xF800 },
    // The opener's dusk, every value one an 8-bit frame holds exactly: an
    // indigo night, plum, aqua, dusty pink, peach, lavender, teal, the sun's
    // yellow, mint, gold, and a rose for RED. Softer than the rest on purpose.
    { "DU5K",       0x200A, 0x000A, 0x4935, 0x6EDF, 0xDB75, 0xFDB5, 0xB5BF, 0x05B5, 0xFECA, 0x6ED5, 0xFDAA, 0xDA4A },
};

void applyPalette(uint8_t idx) {
#if SQW_SERIOUS
    if (Settings::serious()) { Serious::palette(); return; }
#endif
    if (idx >= PALETTE_COUNT) idx = 0;
    const Palette& p = kPalettes[idx];
    BG = p.bg; TASKBAR = p.taskbar; PURPLE = p.purple; CYAN = p.cyan;
    PINK = p.pink; VAPOR_PINK = p.vaporPink; VAPOR_PURPLE = p.vaporPurple;
    VAPOR_BLUE = p.vaporBlue; VAPOR_YELLOW = p.vaporYellow; GREEN = p.green;
    AMBER = p.amber; RED = p.red;
}

static uint16_t s_overlayDim = 0;
uint16_t overlayDim() { return s_overlayDim; }

Palette dimPaletteForOverlay(uint16_t t) {
    Palette saved = { "", BG, TASKBAR, PURPLE, CYAN, PINK, VAPOR_PINK,
                      VAPOR_PURPLE, VAPOR_BLUE, VAPOR_YELLOW, GREEN, AMBER, RED };
    s_overlayDim = t;
    PURPLE       = blend(PURPLE, BG, t);
    CYAN         = blend(CYAN, BG, t);
    PINK         = blend(PINK, BG, t);
    VAPOR_PINK   = blend(VAPOR_PINK, BG, t);
    VAPOR_PURPLE = blend(VAPOR_PURPLE, BG, t);
    VAPOR_BLUE   = blend(VAPOR_BLUE, BG, t);
    VAPOR_YELLOW = blend(VAPOR_YELLOW, BG, t);
    GREEN        = blend(GREEN, BG, t);
    AMBER        = blend(AMBER, BG, t);
    RED          = blend(RED, BG, t);
    return saved;
}

void restorePalette(const Palette& saved) {
    s_overlayDim = 0;
    BG = saved.bg; TASKBAR = saved.taskbar; PURPLE = saved.purple; CYAN = saved.cyan;
    PINK = saved.pink; VAPOR_PINK = saved.vaporPink; VAPOR_PURPLE = saved.vaporPurple;
    VAPOR_BLUE = saved.vaporBlue; VAPOR_YELLOW = saved.vaporYellow; GREEN = saved.green;
    AMBER = saved.amber; RED = saved.red;
}

uint16_t colorFor(DetectionType t) {
    switch (t) {
        case DetectionType::FLOCK:
        case DetectionType::AXON:
        case DetectionType::META:
            return PINK;
        case DetectionType::SKIMMER:
            return VAPOR_YELLOW;
        case DetectionType::RAVEN:
        case DetectionType::ALPR:
        // MY ALERTS: amber, with the police kit. It was asked for to spot
        // patrol cars by their routers, and whatever else it ends up
        // watching for, it is something the owner wanted to be warned about.
        case DetectionType::MINE:
            return AMBER;
        case DetectionType::AIRTAG:
        case DetectionType::DRONE:
        case DetectionType::SAMSUNG_TAG:
        case DetectionType::GOOGLE_TAG:
        case DetectionType::TILE:
        // Filed with the trackers rather than left on the default. It is not
        // following YOU the way a tag in your coat is, but it exists to know
        // when you walk past, which is the same colour of problem.
        case DetectionType::IBEACON:
            return VAPOR_PURPLE;
        case DetectionType::CAMERA:
        case DetectionType::RING:
        // A microphone in the room, filed with the cameras in the room.
        case DetectionType::LISTENER:
            return CYAN;
        case DetectionType::DEAUTH:
        case DetectionType::EVILTWIN:
        // Filed with the two attack detections rather than with the
        // cameras. Everything else on this screen is equipment that
        // watches; this is equipment that reaches out and does something
        // to a radio, which is the same colour of problem as a deauth
        // flood or a rogue AP -- and often literally the box producing one.
        case DetectionType::HACKER:
            return RED;
        // Infrastructure, and said so: a utility's meter network is not
        // watching anybody and is not attacking anything. It gets the colour
        // nothing else on this screen uses for a warning.
        case DetectionType::LORAWAN:
            return GREEN;
        default:
            return GREEN;
    }
}

uint16_t labelOn(uint16_t fill) {
    const int r = (fill >> 11) & 0x1F, g = (fill >> 5) & 0x3F, b = fill & 0x1F;
    // Perceived brightness, 0..~255, with the 5/6/5 channels scaled to 8 bits.
    const int luma = (r * 8 * 54 + g * 4 * 183 + b * 8 * 19) >> 8;
    return luma > 120 ? BLACK : WHITE;
}

uint16_t blend(uint16_t a, uint16_t b, uint16_t t) {
    // 8.8 fixed-point t, 0..256
    uint8_t ar = (a >> 8) & 0xF8;
    uint8_t ag = (a >> 3) & 0xFC;
    uint8_t ab = (a << 3) & 0xF8;
    uint8_t br = (b >> 8) & 0xF8;
    uint8_t bg = (b >> 3) & 0xFC;
    uint8_t bb = (b << 3) & 0xF8;
    uint8_t rr = (uint8_t)(((uint16_t)ar * (256 - t) + (uint16_t)br * t) >> 8) & 0xF8;
    uint8_t rg = (uint8_t)(((uint16_t)ag * (256 - t) + (uint16_t)bg * t) >> 8) & 0xFC;
    uint8_t rb = (uint8_t)(((uint16_t)ab * (256 - t) + (uint16_t)bb * t) >> 8) & 0xF8;
    return (uint16_t)((rr << 8) | (rg << 3) | (rb >> 3));
}

uint16_t titlebarColor(int x, int w) {
    if (w <= 1) return CYAN;
    // Clean two-stop cyan -> magenta fade across the full bar.
    return blend(CYAN, VAPOR_PINK, (uint16_t)(((uint32_t)x * 256) / w));
}

// Rotate button drawn in the top-right corner of the title bar: a
// circular arrow (a ~300 degree ring, cyan into magenta, with an
// arrowhead at the open end) instead of the previous "flip" glyph
// (vertical divider + two triangles) — reads as an actual rotate/
// refresh icon at a glance instead of an abstract shape. The tap
// target (ROTATE_HIT_*) is bigger than the visual icon and extends
// below the title bar into the content area — a finger needs a much
// bigger target than a stylus would.
static const int ROTATE_ICON_W = Theme::TITLE_ICON_W;
// A quarter bigger than they were, and the ICON grew as well as the target.
// The targets were already 44x40, far larger than the 22px glyph inside them,
// so what made these awkward to hit was never the hit box -- it was that they
// looked tiny and people aimed at the drawing rather than at the button.
static const int ROTATE_HIT_W  = 55;
static const int ROTATE_HIT_H  = 50;

void drawBarPill(TFT_eSPI& t, int x, int w, uint16_t c) {
    const int y = 0, h = LIST_TOP + 1;            // some lists start on the very next row
    x++; w -= 2;
    if (!buttonLooksOn()) {
        t.fillRoundRect(x, y, w, h, 3, blend(c, BG, 205));
        t.drawRoundRect(x, y, w, h, 3, blend(c, BG, 38));
        return;
    }
    drawLookButton(t, x, y, w, h, "", c, false, false);
    const uint8_t look = Settings::buttonLook();         // the bright ones: a dark window for the picture
    if (look == LOOK_GLOSS || look == LOOK_KEYS) t.fillRect(x + 2, y + 2, w - 4, h - (look == LOOK_KEYS ? 5 : 4), blend(c, BG, 218));
}

static void drawRotateIcon(TFT_eSPI& t, int w) {
    int x0 = w - ROTATE_ICON_W;
    drawBarPill(t, x0, ROTATE_ICON_W, VAPOR_PINK);
    // Drawn by hand, a bit a pixel, the left one lowest: an arc and a triangle
    // this small came out ragged. The tail fades, so it reads as turning.
    static const uint16_t RING[13] = { 0x01F0, 0x03FC, 0x020E, 0x0006, 0x0003, 0x0003, 0x0003, 0x1803, 0x1803, 0x0C06, 0x0E0E, 0x07FC, 0x01F0 };
    static const uint16_t HEAD[13] = { 0x1000, 0x1800, 0x1C00, 0x1F00, 0x1F80, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000 };
    const int gx = x0 + (ROTATE_ICON_W - 13) / 2, gy = 2;
    const uint16_t tail = blend(BG, CYAN, 140);
    for (int y = 0; y < 13; y++) for (int x = 0; x < 13; x++) {
        if ((RING[y] >> x) & 1)      t.drawPixel(gx + x, gy + y, x > 8 && y > 6 ? tail : CYAN);
        else if ((HEAD[y] >> x) & 1) t.drawPixel(gx + x, gy + y, VAPOR_PINK);
    }
}

bool rotateButtonHit(int x, int y, int w) {
    return x >= w - ROTATE_HIT_W && x < w && y >= 0 && y < ROTATE_HIT_H;
}

// Settings button, mirrored into the top-left corner of the title bar:
// a 3-bar "hamburger" glyph, same oversized tap target treatment as the
// rotate icon on the other side.
static const int SETTINGS_ICON_W = Theme::TITLE_ICON_W;
static const int SETTINGS_HIT_W  = 55;
static const int SETTINGS_HIT_H  = 50;
// The two icons float over live background now that the bar behind them is
// gone, so each keeps a small opaque box of its own -- without it a thin
// cyan glyph disappears against the synthwave sun.
static const int ICON_BOX_H      = Theme::TITLE_ICON_BAND_H;

static void drawSettingsIcon(TFT_eSPI& t) {
    drawBarPill(t, 0, SETTINGS_ICON_W, CYAN);
    const int x0 = SETTINGS_ICON_W / 2 - 7, y0 = 3;
    for (int i = 0; i < 3; i++) t.fillRect(x0, y0 + i * 4, 14, 2, i == 1 ? VAPOR_PINK : CYAN);
}

void drawBevel(TFT_eSPI& t, int x, int y, int w, int h, uint16_t face,
               uint16_t lit, uint16_t litSoft, uint16_t shd, uint16_t shdSoft,
               bool sunk) {
    t.fillRect(x + 2, y + 2, w - 4, h - 4, face);
    const uint16_t oTL = sunk ? shd : lit,         oBR = sunk ? lit : shd;
    const uint16_t iTL = sunk ? shdSoft : litSoft, iBR = sunk ? litSoft : shdSoft;
    t.drawFastHLine(x, y, w, oTL);         t.drawFastVLine(x, y, h, oTL);
    t.drawFastHLine(x, y + h - 1, w, oBR); t.drawFastVLine(x + w - 1, y, h, oBR);
    t.drawFastHLine(x + 1, y + 1, w - 2, iTL);            t.drawFastVLine(x + 1, y + 1, h - 2, iTL);
    t.drawFastHLine(x + 1, y + h - 2, w - 2, iBR);        t.drawFastVLine(x + w - 2, y + 1, h - 2, iBR);
}

void drawSteelPanel(TFT_eSPI& t, int x, int y, int w, int h, bool sunk) {
    drawBevel(t, x, y, w, h, W95_FACE, W95_HILITE, W95_LIGHT, W95_SHADOW, W95_DKSHADOW, sunk);
}

// The key is the same raised edge over a coloured face, so it is drawn by
// the same code -- it used to be a second copy of those eight lines, and
// the two had already drifted by one shade.
void drawSteelKey(TFT_eSPI& t, int x, int y, int w, int h, bool lit) {
    drawBevel(t, x, y, w, h, lit ? PURPLE : TASKBAR,
              W95_LIGHT, W95_FACE, W95_DKSHADOW, W95_SHADOW, false);
}

bool settingsButtonHit(int x, int y) {
    return x >= 0 && x < SETTINGS_HIT_W && y >= 0 && y < SETTINGS_HIT_H;
}

static bool s_rotateIconVisible = true;
// Whether the icon is currently ON the glass, so hiding it can erase what
// it left behind once rather than every frame. See drawTitleBar().
static bool s_rotateIconDrawn = false;

void setRotateIconVisible(bool visible) {
    s_rotateIconVisible = visible;
}

// The padlock. Shown only while a PIN is set (Security::enabled()), so its hit
// box does not exist otherwise. It shares the rotate icon's box when rotation
// is hidden, else sits one icon-width to its left.
static const int LOCK_ICON_W = 26;
static const int LOCK_HIT_W   = 44;

// Same condition drawTitleBar uses to decide whether the rotate icon is up.
static bool rotateShown() {
    return s_rotateIconVisible && !Settings::rotationLocked();
}
// Left edge of the padlock's own icon box.
static int lockIconX(int w) {
    return rotateShown() ? (w - ROTATE_ICON_W - LOCK_ICON_W) : (w - LOCK_ICON_W);
}

int titleBarRightIconsX(int w) {
    if (Security::enabled()) return lockIconX(w);
    if (rotateShown()) return w - ROTATE_ICON_W;
    return w;
}

static void drawLockIcon(TFT_eSPI& t, int w) {
    const int x0 = lockIconX(w);
    drawBarPill(t, x0, LOCK_ICON_W, AMBER);
    const int cx = x0 + LOCK_ICON_W / 2;
    const int cy = 7;
    // A little shackle over a body.
    t.drawFastHLine(cx - 3, cy - 4, 6, AMBER);
    t.drawFastVLine(cx - 3, cy - 4, 3, AMBER);
    t.drawFastVLine(cx + 2, cy - 4, 3, AMBER);
    t.fillRect(cx - 5, cy - 1, 10, 7, AMBER);
    t.drawPixel(cx, cy + 2, BG);            // keyhole
}

bool lockButtonHit(int x, int y, int w) {
    if (!Security::enabled()) return false;
    const int x0 = lockIconX(w);
    return x >= x0 - (LOCK_HIT_W - LOCK_ICON_W) && x < x0 + LOCK_ICON_W &&
           y >= 0 && y < ROTATE_HIT_H;
}


// The bar is gone; the two buttons that lived on it are not.
//
// It used to paint a full-width gradient, a rule, and a centred title across
// the top sixteen rows of every screen. What it actually CARRIED was the only
// route into Settings, the only route back out of four screens, and the
// rotation control -- so those stay, as floating corner buttons, and the
// decoration goes.
//
// The `title` argument is deliberately kept and deliberately ignored. Twelve
// screens call this, each passing its own name; keeping the signature means
// none of them changed, and putting a title back later is a one-line edit
// here rather than twelve.
//
// Note what did NOT change: every screen still starts its body at y=16 and
// still tells Squachy his band begins there. He sizes himself from the space
// he is given -- scale = charAvail / BASE_HEIGHT -- so handing him the
// sixteen freed rows would have made him a tenth bigger and moved everything
// hanging off him. The rows are freed on screen without being offered to the
// layout, which is the whole trick.
// TFT_eSPI's font 2: the built-in 16-row proportional face. A dozen fonts
// with more personality were tried in its place (tools/ttf2gfx.py converts
// any TrueType face; the emulator's shim renders the result) and every one
// of them looked converted rather than native at this size. The plain one
// reads best. A build can still try another with -DBUBBLE_FONT=3
// -DBUBBLE_GFX_FONT=<name> and that face's header on the include path.
#ifndef BUBBLE_FONT
#define BUBBLE_FONT 2
#endif
#if BUBBLE_FONT == 2
void bubbleFontOn(TFT_eSPI& t)  { t.setTextFont(2); }
void bubbleFontOff(TFT_eSPI& t) { t.setTextFont(1); }
int  bubbleTextH()  { return 16; }
int  bubbleAscent() { return 0; }
#else
static int s_bubAb = -1, s_bubBb = 0;
static void bubbleMeasure() {
    if (s_bubAb >= 0) return;
    s_bubAb = 0; s_bubBb = 0;
    const GFXfont& f = BUBBLE_GFX_FONT;
    for (int c = 0; c <= (int)(f.last - f.first); c++) {
        const int ab = -f.glyph[c].yOffset;
        const int bb = f.glyph[c].height - ab;
        if (ab > s_bubAb) s_bubAb = ab;
        if (bb > s_bubBb) s_bubBb = bb;
    }
}
void bubbleFontOn(TFT_eSPI& t)  { t.setFreeFont(&BUBBLE_GFX_FONT); }
void bubbleFontOff(TFT_eSPI& t) { t.setTextFont(1); }
int  bubbleTextH()  { bubbleMeasure(); return s_bubAb + s_bubBb; }
int  bubbleAscent() { bubbleMeasure(); return s_bubAb; }
#endif

// On the large panels the size-2 heading sits low in a taller band, clear of
// the corner icons above it (TITLE_ICON_BAND_H), which a centred one touched.
int listHeadingH() { return large() ? 20 : 14; }

int listHeadingY(TFT_eSPI& t) {
    return large() ? TITLE_ICON_BAND_H + (16 - t.fontHeight()) / 2
                   : LIST_TOP + (listHeadingH() - t.fontHeight()) / 2;
}

static bool s_barIcons = false;     // drawTitleBar() ran for the page being drawn
int titleBarH() { return large() ? 20 : 16; }
void titleStrip(TFT_eSPI& t, const char* name) {
    const int w = t.width(), h = titleBarH();
    const int lo = s_barIcons ? TITLE_ICON_W : 0, hi = s_barIcons ? titleBarRightIconsX(w) : w;
    s_barIcons = false;
    const uint16_t fill = blend(BG, PURPLE, 70);
    t.fillRect(lo, 0, hi - lo, h - 1, fill);
    t.drawFastHLine(lo, h - 1, hi - lo, PURPLE);
    t.setTextFont(1);
    t.setTextWrap(false);
    t.setTextSize(uiTextSize(t, 1));
    if (t.textWidth(name) > hi - lo - 8) t.setTextSize(1);
    const int y = (h - t.fontHeight()) / 2;
    t.setTextColor(WHITE, fill);
    t.setCursor(lo + 5, y); t.print(name);
    const int used = lo + 5 + t.textWidth(name);
    t.setTextSize(1);
    const char* v = OtaCore::runningVersion();
    const int vx = hi - 5 - t.textWidth(v);
    if (vx > used + 12) {
        t.setTextColor(blend(fill, WHITE, 120), fill);
        t.setCursor(vx, (h - t.fontHeight()) / 2); t.print(v);
    }
}

static const DetectionEngine* s_pageEng = nullptr;
void pageEngine(const DetectionEngine* e) { s_pageEng = e; }
void pageBackdrop(TFT_eSPI& t, uint32_t now) {
    if (!s_pageEng) { t.fillRect(0, 0, t.width(), t.height(), BG); return; }
    const Palette saved = dimPaletteForOverlay(179);
    drawActiveBackground(t, now, 0, t.height(), *s_pageEng, DrawBand::has(0, 1));
    restorePalette(saved);
    dimRegion(t, 0, 0, t.width(), t.height(), 90);
}
void textPanel(TFT_eSPI& t, int y, int h) {
    t.fillRect(3, y, t.width() - 6, h, BG);
    t.drawRect(3, y, t.width() - 6, h, PURPLE);
}

void bodyFontOn(TFT_eSPI& t) {
    t.setTextFont(large() && fontDelta(Settings::FontKind::TEXT) >= 0 ? 2 : 1);
    t.setTextSize(1);
}
void bodyFontOff(TFT_eSPI& t) { t.setTextFont(1); }
int bodyY(int px)              { return large() ? px * 19 / 12 : px; }
int dialogBtnH(int base)       { return large() ? base + 8 : base; }
uint8_t upSize(uint8_t base)   { return large() && fontDelta(Settings::FontKind::TEXT) >= 0 ? base + 1 : base; }

void drawListRowPanel(TFT_eSPI& t, int w, int y, int hgt) {
    // Four rows of backdrop between tiles, not two, so they read as tiles
    // on the scene rather than as a ruled list. Inset a row from the top
    // as well so the text, centred on the row, stays centred on the tile.
    const int x0 = 3, ww = w - 10, hh = hgt - 4;
    if (ww <= 0 || hh <= 0) return;
    t.fillRect(x0, y + 1, ww, hh, BG);
    t.drawRect(x0, y + 1, ww, hh, PURPLE);
}

#if defined(ESP_PLATFORM) && !defined(SQW_SMALL)
void setCompact(bool) {}
#else
static bool s_compact = false;
void setCompact(bool on) { s_compact = on; }
bool compact()           { return s_compact; }
#endif
static bool s_large = false;
void setLarge(bool on)   { s_large = on; }
bool large()             { return s_large; }
int  listRowPad()        { return s_compact ? 5 : 10; }
int pinnedBackH(int panelW) { return s_compact ? 18 : (panelW >= 400 ? 36 : PINNED_BACK_H); }

bool pinnedBackHit(int x, int y, int screenW, int screenH) {
    return x >= 0 && x < screenW && y >= screenH - pinnedBackH(screenW) && y < screenH;
}

void drawTitleBar(TFT_eSPI& t, const char* title) {
    (void)title;
    int w = t.width();
    drawSettingsIcon(t);
    s_barIcons = true;
    // Gone when rotation is locked, not just on AWOK. It used to keep
    // drawing while locked, on the reasoning that leaving the control
    // visible shows the switch exists -- but the tap handler has always
    // been gated on the same flag, so what it actually showed was a button
    // that does nothing. A visible inert control reads as a bug, not as a
    // setting; the switch is in SETTINGS > ROTATION LOCK, which is where it
    // was turned on in the first place.
    const bool show = s_rotateIconVisible && !Settings::rotationLocked();
    if (show) {
        drawRotateIcon(t, w);
        s_rotateIconDrawn = true;
    } else if (s_rotateIconDrawn) {
        // Clear exactly once, on the transition. Doing it unconditionally
        // would stamp a BG rectangle into the top-right corner on AWOK,
        // where the icon has never been drawn and the background currently
        // shows through -- a regression on the one board that already had
        // this right.
        t.fillRect(w - ROTATE_ICON_W, 0, ROTATE_ICON_W, ICON_BOX_H, BG);
        s_rotateIconDrawn = false;
    }
    // The padlock, only while a PIN is set. Every screen that draws this bar
    // repaints its whole top band from the background first, so a lock that
    // was there last frame and is not now leaves nothing behind -- no erase
    // needed, unlike the rotate icon above, which predates that repaint.
    if (Security::enabled()) drawLockIcon(t, w);
}

uint8_t uiTextSize(TFT_eSPI& t, uint8_t base) {
    // The large panels in portrait too: 320 wide, but on 3.5" glass.
    return (base == 1 && (t.width() >= 400 || large())) ? 2 : base;
}

uint8_t uiMenuTextSize(TFT_eSPI& t) {
    if (t.height() < 200) setCompact(true);
    const int s = (t.width() >= 400 ? 3 : 2) + fontDelta(Settings::FontKind::MENUS);
    return (uint8_t)(s < 1 ? 1 : s > 4 ? 4 : s);
}

// ---- FONTS ------------------------------------------------------------------
#ifdef LOAD_FONT4
static const int PET_FACES_N = 4;   // the pets' ladder, below
#else
static const int PET_FACES_N = 3;
#endif
// See theme.h. A stored step is -2..+2 around the size each board was built
// with; every consumer clamps it to the sizes it actually has. A stored face
// is 0 (as built), 1 PIXEL (the 6x8 system font) or 2 SMOOTH (font 2).
int8_t fontDelta(Settings::FontKind k) {
    int s = (int)Settings::fontStep(k) - 2;
    return (int8_t)(s < -2 ? -2 : s > 2 ? 2 : s);
}
void fontRange(TFT_eSPI& t, Settings::FontKind k, int8_t& lo, int8_t& hi) {
    using Settings::FontKind;
    switch (k) {
        case FontKind::MENUS: {
            // The system font at sizes 1 to 4, around the 2 or 3 rows are.
            const int base = t.width() >= 400 ? 3 : 2;
            lo = (int8_t)(1 - base);
            hi = (int8_t)(s_compact ? 0 : 4 - base);
            break;
        }
        // Down to the 2.8in's sizes on the large panels, and never up: the
        // screens place their lines for the size they were built with.
        case FontKind::TEXT:     lo = s_large ? -1 : 0; hi = 0; break;
        // Labels are measured against their boxes, so up is always safe to
        // ask for; down only where they were stepped up to begin with.
        case FontKind::BUTTONS:  lo = s_large ? -1 : 0; hi = 2; break;
        // His bubble: four rungs (see speechApply()).
        case FontKind::BUBBLES:  lo = (int8_t)(s_large ? -2 : -1); hi = (int8_t)(s_compact ? 0 : s_large ? 1 : 2); break;
        // The XP tiles come in two sizes, 1x and 2x; a compact screen draws
        // its own mini tiles and has neither.
        case FontKind::XP_TILES: lo = (int8_t)(s_large && !s_compact ? -1 : 0); hi = (int8_t)(s_large || s_compact ? 0 : 1); break;
        // The pets' balloons: the 6x8 font, font 2, (font 4,) font 2 doubled.
        case FontKind::PETS:     lo = (int8_t)(s_large ? -1 : 0); hi = (int8_t)(s_compact ? 0 : PET_FACES_N - 1 - (s_large ? 1 : 0)); break;
        // TERMINAL MODE's LOG has two sizes: the 6x8 font (the small panels'
        // as built) and font 2 (the large panels'). One step either way.
        case FontKind::TERMINAL: lo = (int8_t)(s_large ? -1 : 0); hi = (int8_t)(s_large || s_compact ? 0 : 1); break;
        default:                 lo = hi = 0; break;
    }
}
const char* fontStepName(int8_t step) {
    static const char* const N[5] = { "TINY", "SMALLER", "NORMAL", "BIGGER", "HUGE" };
    return N[(step < -2 ? -2 : step > 2 ? 2 : step) + 2];
}
void setFontDelta(TFT_eSPI& t, Settings::FontKind k, int step) {
    int8_t lo, hi;
    fontRange(t, k, lo, hi);
    if (step < lo) step = lo;
    if (step > hi) step = hi;
    Settings::setFontStep(k, (uint8_t)(step + 2));
}
bool fontHasFace(Settings::FontKind k) {
    return k == Settings::FontKind::MENUS || k == Settings::FontKind::BUTTONS ||
           k == Settings::FontKind::BUBBLES || k == Settings::FontKind::PETS;
}
bool fontSmooth(Settings::FontKind k) {
    const uint8_t f = fontHasFace(k) ? Settings::fontFace(k) : 0;
    if (f == 1) return false;
    if (f == 2) return true;
    // As built: menus in the system font, buttons in font 2 on the large
    // panels; his bubble and the pets' balloons in font 2 from the rung that
    // has it (the 6x8 font below that).
    if (k == Settings::FontKind::BUBBLES) return (s_large ? 2 : 1) + fontDelta(k) >= 1;
    if (k == Settings::FontKind::PETS)    return (s_large ? 1 : 0) + fontDelta(k) >= 1;
    return k == Settings::FontKind::BUTTONS && s_large;
}
void toggleFontFace(Settings::FontKind k) {
    if (fontHasFace(k)) Settings::setFontFace(k, fontSmooth(k) ? 1 : 2);
}
int xpTileScale() {
    const int k = (s_large ? 2 : 1) + fontDelta(Settings::FontKind::XP_TILES);
    return k < 1 ? 1 : k > 2 ? 2 : k;
}

// How tall a face is: the system font 8 rows a size, font 2 16, font 4 26.
static int faceH(uint8_t font, uint8_t size) { return (font == 4 ? 26 : font == 2 ? 16 : 8) * size; }

// The face menuFontOn() last set, for menuFontSmaller() to step down from.
// Asked for as the system font at a size; a menu set to SMOOTH gets the
// smooth face nearest below it -- font 2 (16 rows), font 4 (26) on the boards
// that carry it, font 2 doubled (32) -- and one set to PIXEL gets the system
// font where it would have had font 2.
static uint8_t s_menuFont = 1, s_menuSize = 1;
static void menuFace(TFT_eSPI& t, uint8_t font, uint8_t size) {
    const uint8_t face = Settings::fontFace(Settings::FontKind::MENUS);
    if (face == 2 && font == 1) {
#ifdef LOAD_FONT4
        if (size == 3) { font = 4; size = 1; }
        else
#endif
        { font = 2; size = size >= 4 ? 2 : 1; }
    }
    else if (face == 1 && font == 2) { font = 1; size = (uint8_t)(size * 2); }
    s_menuFont = font; s_menuSize = size;
    t.setTextFont(font);
    t.setTextSize(size);
}
void menuFontSized(TFT_eSPI& t, int size) { menuFace(t, 1, (uint8_t)(size < 1 ? 1 : size > 4 ? 4 : size)); }
void menuFontOn(TFT_eSPI& t, bool narrow) {
    if (!narrow) {
        menuFontSized(t, uiMenuTextSize(t));
        return;
    }
    // A narrow row's face was the body font -- font 2 on the large panels,
    // the system font elsewhere -- and that, not TEXT, is what MENUS moves:
    // down to the system font, up through its sizes 2 and 3.
    const int8_t s = fontDelta(Settings::FontKind::MENUS);
    if (s < 0)        menuFace(t, 1, 1);
    else if (s > 0)   menuFace(t, 1, (uint8_t)(1 + s));
    else              menuFace(t, s_large ? 2 : 1, 1);
}
void subListTextSize(TFT_eSPI& t, bool compact, const char* label, const char* value, int w) {
    const int base = compact ? 1 : 2;
    int ts = base + fontDelta(Settings::FontKind::MENUS);
    if (ts < 1) ts = 1;
    if (ts > 4) ts = 4;
    menuFontSized(t, ts);
    while (ts > base && t.textWidth(label) + (value ? t.textWidth(value) + 8 : 0) > w - 26) menuFontSized(t, --ts);
}
bool menuFontSmaller(TFT_eSPI& t) {
    if (s_menuFont == 4) { s_menuFont = 2; t.setTextFont(2); return true; }
    if (s_menuSize > 1)  { s_menuSize--; t.setTextSize(s_menuSize); return true; }
    if (s_menuFont == 2) { s_menuFont = 1; t.setTextFont(1); return true; }
    return false;
}

// His bubble, a rung at a time. In font 2 (SMOOTH, as built): the 6x8 font,
// font 2, font 2 doubled, font 2 tripled -- the 2.8in boards speak on the
// second rung and the large panels on the third. In PIXEL: the system font
// at 1, 2, 3, 4. BUBBLES moves the rung. speechFontOn() picks it and the
// rest answer for the rung it picked, so a caller that steps down with
// speechFontSmaller() gets measurements that match.
static int  s_speechLvl = 1, s_speechBase = 1;
static bool s_speechPixel = false;
static void speechApply(TFT_eSPI& t) {
    if (s_speechPixel)    { t.setTextFont(1); t.setTextSize((uint8_t)(s_speechLvl + 1)); return; }
    if (s_speechLvl == 0) { t.setTextFont(1); t.setTextSize(1); return; }
    bubbleFontOn(t);
    t.setTextSize(s_speechLvl);
}
void speechFontOn(TFT_eSPI& t, bool small) {
    s_speechBase  = small ? 1 : (s_large ? 2 : 1);
    s_speechPixel = !small && Settings::fontFace(Settings::FontKind::BUBBLES) == 1;
    int lvl = small ? 1 : s_speechBase + fontDelta(Settings::FontKind::BUBBLES);
    s_speechLvl = lvl < 0 ? 0 : lvl > 3 ? 3 : lvl;
    speechApply(t);
}
bool speechAboveNormal()        { return s_speechLvl > s_speechBase; }
void speechFontSmaller(TFT_eSPI& t) { if (s_speechLvl > 0) { s_speechLvl--; speechApply(t); } }
int speechScale()  { return s_speechPixel ? s_speechLvl + 1 : (s_speechLvl == 0 ? 1 : s_speechLvl); }
int speechTextH()  { return (s_speechPixel || s_speechLvl == 0) ? 8 : bubbleTextH(); }
int speechAscent() { return (s_speechPixel || s_speechLvl == 0) ? 0 : bubbleAscent(); }

// A button label's faces, smallest first: the system font, font 2 (as tall
// as size 2, about as narrow as size 1), then the system font at 2, 3, 4.
// BUTTONS moves a label along this from the face it would have had, and the
// label takes the biggest face at or below that which its box can hold. Set
// to PIXEL or SMOOTH, it moves along that face's own sizes instead.
struct LabelFace { uint8_t font, size; };
static const LabelFace LABEL_FACES[]  = { {1, 1}, {2, 1}, {1, 2}, {1, 3}, {1, 4} };
static const LabelFace PIXEL_FACES[]  = { {1, 1}, {1, 2}, {1, 3}, {1, 4} };
#ifdef LOAD_FONT4
static const LabelFace SMOOTH_FACES[] = { {2, 1}, {4, 1}, {2, 2}, {2, 3} };
#else
static const LabelFace SMOOTH_FACES[] = { {2, 1}, {2, 2}, {2, 3} };
#endif
static const int SMOOTH_N = sizeof(SMOOTH_FACES) / sizeof(SMOOTH_FACES[0]);
// The pets' balloons, smallest first. As built: the 6x8 font on the small
// panels, font 2 (bold) on the large ones; PETS moves along this, and a
// PIXEL or SMOOTH pick along that face's own sizes.
#ifdef LOAD_FONT4
static const LabelFace PET_FACES[] = { {1, 1}, {2, 1}, {4, 1}, {2, 2} };
#else
static const LabelFace PET_FACES[] = { {1, 1}, {2, 1}, {2, 2} };
#endif
static const LabelFace PET_PIXEL[] = { {1, 1}, {1, 2}, {1, 3} };
static uint8_t s_petFont = 1, s_petSize = 1;
static void petFace(TFT_eSPI& t, uint8_t font, uint8_t size) {
    s_petFont = font; s_petSize = size;
    t.setTextFont(font);
    t.setTextSize(size);
}
void petFontOn(TFT_eSPI& t) {
    const uint8_t face = Settings::fontFace(Settings::FontKind::PETS);
    const LabelFace* L = face == 1 ? PET_PIXEL : face == 2 ? PET_FACES + 1 : PET_FACES;
    const int n = face == 1 ? 3 : face == 2 ? PET_FACES_N - 1 : PET_FACES_N;
    // The rung the board was built with, on this ladder.
    const int native = face == 2 ? 0 : (s_large ? 1 : 0);
    int lvl = native + fontDelta(Settings::FontKind::PETS);
    if (lvl < 0) lvl = 0;
    if (lvl >= n) lvl = n - 1;
    petFace(t, L[lvl].font, L[lvl].size);
}
bool petFontSmaller(TFT_eSPI& t) {
    if (s_petFont == 4) { petFace(t, 2, 1); return true; }
    if (s_petSize > 1)  { petFace(t, s_petFont, s_petSize - 1); return true; }
    if (s_petFont == 2) { petFace(t, 1, 1); return true; }
    return false;
}

// Moves from (font, size) by the BUTTONS step to the biggest face that fits
// maxW x maxH, and leaves it set. Nothing smaller than the ladder's first.
static void labelFaceStep(TFT_eSPI& t, const char* label, uint8_t& font, uint8_t& size, int maxW, int maxH) {
    const int8_t step = fontDelta(Settings::FontKind::BUTTONS);
    const uint8_t face = Settings::fontFace(Settings::FontKind::BUTTONS);
    if (step == 0 && face == 0) return;
    const LabelFace* L = face == 1 ? PIXEL_FACES : face == 2 ? SMOOTH_FACES : LABEL_FACES;
    const int n = face == 1 ? 4 : face == 2 ? SMOOTH_N : 5;
    // Where the face it would have had sits on this ladder: the tallest
    // rung no taller than it (the first, if all are).
    const int h0 = faceH(font, size);
    int at = 0;
    for (int i = 0; i < n; i++) {
        const int hi = faceH(L[i].font, L[i].size);
        if (hi < h0 || (hi == h0 && (face != 0 || (L[i].font == font && L[i].size == size)))) at = i;
    }
    int target = at + step;
    if (target < 0) target = 0;
    if (target >= n) target = n - 1;
    // The biggest that fits; when not even the ladder's first does (a box
    // sized for the 6x8 font, set to SMOOTH), the face it would have had.
    for (int i = target; i >= 0; i--) {
        t.setTextFont(L[i].font);
        t.setTextSize(L[i].size);
        if (t.textWidth(label) <= maxW && t.fontHeight() <= maxH) {
            font = L[i].font; size = L[i].size;
            break;
        }
    }
    t.setTextFont(font);
    t.setTextSize(size);
}

#if defined(CARDPUTER_ADV)
static const uint8_t HOT_MAX = 32;
static HotButton s_hot[HOT_MAX];
static uint8_t   s_hotN = 0;
static uint32_t  s_hotSeq = 0;

void hotButton(int x, int y, int w, int h, const char* label) {
    if (!label) return;
    char c = 0;
    for (const char* p = label; *p; p++) {
        const char u = (*p >= 'a' && *p <= 'z') ? (char)(*p - 32) : *p;
        if (u >= 'A' && u <= 'Z') { c = (char)(u + 32); break; }
    }
    uint8_t slot = HOT_MAX;
    for (uint8_t i = 0; i < s_hotN; i++)
        if (s_hot[i].x == x && s_hot[i].y == y && s_hot[i].w == w && s_hot[i].h == h) { slot = i; break; }
    if (slot == HOT_MAX) {
        if (s_hotN < HOT_MAX) slot = s_hotN++;
        else {
            slot = 0;
            for (uint8_t i = 1; i < HOT_MAX; i++) if (s_hot[i].seq < s_hot[slot].seq) slot = i;
        }
    }
    s_hot[slot] = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, c, ++s_hotSeq, millis() };
}

uint8_t hotButtons(const HotButton** out) {
    const uint32_t now = millis();
    uint8_t k = 0;
    for (uint8_t i = 0; i < s_hotN; i++)
        if (now - s_hot[i].at <= 400) s_hot[k++] = s_hot[i];
    s_hotN = k;
    *out = s_hot;
    return s_hotN;
}
#else
void hotButton(int, int, int, int, const char*) {}
#endif

#include "theme_buttons.inc"

void drawButton(TFT_eSPI& t, int x, int y, int w, int h,
                const char* label, bool pressed, uint8_t textSize) {
#if defined(CARDPUTER_ADV)
    hotButton(x, y, w, h, label);
#endif
    pressed = pressed || fingerOn(x, y, w, h);
#if SQW_SERIOUS
    if (Settings::serious()) { Serious::button(t, x, y, w, h, label, pressed); return; }
#endif
#if !defined(SQW_SMALL)
    if (buttonLooksOn()) { lookButton(t, x, y, w, h, label, pressed, false, BI_NONE, textSize); return; }
#endif
    uint16_t fill = pressed ? PURPLE : BG;
    uint16_t fg   = pressed ? labelOn(PURPLE) : CYAN;
    t.fillRect(x, y, w, h, fill);
    t.drawRect(x, y, w, h, PURPLE);
    // Button labels are short and their boxes grew with the panel, so this is
    // the safest place for the step-up. But not every button is a third of the
    // screen: the phone screen's QWERTY and BACK sit in boxes sized for size-1
    // text, and the bigger label ran straight out of them with its brackets
    // cut off. So the step-up has to earn its place -- measure it, and keep
    // the smaller size if it does not fit. That makes this self-limiting for
    // every button on every screen instead of a list of exceptions.
    uint8_t ts = uiTextSize(t, textSize);
    if (ts != textSize) {
        t.setTextSize(ts);
        if (t.textWidth(label) > w - 6 || t.fontHeight() > h - 2) ts = textSize;
    }
    // A large panel's label that cannot take size 2 gets font 2 rather than
    // the 8-row system font: about as wide, half again as tall.
    bool body = false;
    if (ts == 1 && textSize == 1 && large() && h >= 20) {
        t.setTextFont(2);
        t.setTextSize(1);
        body = t.textWidth(label) <= w - 6;
        if (!body) t.setTextFont(1);
    }
    // FONTS > BUTTONS moves that along the label faces, measured against
    // the box like the step-up above.
    uint8_t font = body ? 2 : 1;
    t.setTextSize(ts);
    labelFaceStep(t, label, font, ts, w - 6, h - 2);
    t.setTextColor(fg, fill);
    int tw = t.textWidth(label);
    int th = t.fontHeight();
    t.setCursor(x + (w - tw) / 2, y + (h - th) / 2);
    t.print(label);
    if (font != 1) t.setTextFont(1);
}

// The way out, the same on every page: Settings draws its own to match,
// because one of its pages splits it in two.
void drawPinnedBack(TFT_eSPI& t) {
    const int w = t.width(), h = pinnedBackH(w), y = t.height() - h;
    const bool down = s_fingerY >= y;
    const uint16_t fill = blend(BG, CYAN, down ? 90 : 16);
    t.fillRect(0, y, w, h, BG);
#if !defined(SQW_SMALL)
    if (buttonLooksOn()) { lookButton(t, 3, y + 1, w - 6, h - 2, "BACK", down, false, BI_NONE, 1); return; }
#endif
    t.fillRect(3, y + 2, w - 6, h - 4, fill);
    t.drawRect(3, y + 2, w - 6, h - 4, CYAN);
    // The font, not just the size: textfont is sticky on the sprite, and
    // whatever drew last may have left another one on.
    t.setTextFont(1);
    t.setTextSize(s_compact ? 1 : uiMenuTextSize(t));
    t.setTextColor(CYAN, fill);
    t.setCursor((w - t.textWidth("< BACK")) / 2, y + (h - t.fontHeight()) / 2);
    t.print("< BACK");
}

static void pageGlyph(TFT_eSPI& t, char k, int cx, int cy, uint16_t c) {
    switch (k) {
        case 'w':                                   // three arcs and a dot
            for (int i = 0; i < 3; i++) for (int d = -i - 1; d <= i + 1; d++)
                t.drawPixel(cx + d, cy + 2 - 2 * i + (abs(d) > i ? 1 : 0), c);
            t.fillRect(cx - 1, cy + 4, 2, 2, c);
            break;
        case 'b':                                   // the rune
            t.drawFastVLine(cx, cy - 5, 11, c);
            t.drawLine(cx, cy - 5, cx + 3, cy - 2, c); t.drawLine(cx + 3, cy - 2, cx - 3, cy + 3, c);
            t.drawLine(cx, cy + 5, cx + 3, cy + 2, c); t.drawLine(cx + 3, cy + 2, cx - 3, cy - 3, c);
            break;
        case 's':                                   // two heads
            for (int i = 0; i < 2; i++) { const int x = cx - 3 + i * 6; t.fillCircle(x, cy - 2, 2, c); t.fillRect(x - 2, cy + 2, 5, 3, c); }
            break;
        case '<':
            for (int i = 0; i < 4; i++) t.drawFastVLine(cx - 4 + i, cy - i, 2 * i + 1, c);
            t.fillRect(cx, cy - 1, 5, 3, c);
            break;
    }
}
void drawPageButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool off, char icon) {
#if defined(CARDPUTER_ADV)
    hotButton(x, y, w, h, label);
#endif
    const bool down = !off && fingerOn(x, y, w, h);
#if !defined(SQW_SMALL)
    if (buttonLooksOn()) {
        lookButton(t, x, y, w, h, label, down, off, icon == 'w' ? BI_WIFI : icon == 'b' ? BI_BLE : icon == 's' ? BI_SQUAD : icon == '<' ? BI_BACK : BI_NONE, 1);
        return;
    }
#endif
    const uint16_t fill = off ? BG : blend(BG, PURPLE, down ? 130 : 56), edge = off ? blend(BG, PURPLE, 120) : PURPLE;
    t.fillRect(x, y, w, h, fill);
    t.drawRect(x, y, w, h, edge);
    const int in = icon ? 26 : 0;
    if (icon) {
        const int cx = x + 15, cy = y + h / 2;
        t.fillCircle(cx, cy, h < 20 ? 7 : 9, blend(BG, PURPLE, 130));
        pageGlyph(t, icon, cx, cy, WHITE);
    }
    t.setTextWrap(false);
    t.setTextFont(1); t.setTextSize(1);
    uint8_t font = 1, size = 1;
    if (large() && h >= 20) {
        t.setTextFont(2);
        if (t.textWidth(label) > w - 8 - in) t.setTextFont(1);
        else font = 2;
    }
    labelFaceStep(t, label, font, size, w - 8 - in, h - 4);
    t.setTextColor(off ? blend(BG, WHITE, 100) : WHITE, fill);
    t.setCursor(icon ? x + in + 5 : x + (w - t.textWidth(label)) / 2, y + (h - t.fontHeight()) / 2);
    t.print(label);
    t.setTextFont(1); t.setTextSize(1);
}

void drawWin95Button(TFT_eSPI& t, int x, int y, int w, int h,
                     const char* label, bool sunken, bool bold) {
#if defined(CARDPUTER_ADV)
    hotButton(x, y, w, h, label);
#endif
    // Face first, inset by the two bevel rings so the edges below draw over
    // nothing they need to keep.
    t.fillRect(x + 2, y + 2, w - 4, h - 4, W95_FACE);

    // Raised: outer ring lit from the top-left, shaded at the bottom-right,
    // and the inner ring the same way one step softer. Sunken swaps which
    // side is lit -- that swap IS the press, so the two branches are the
    // same four calls with the colour pairs exchanged rather than a
    // separate drawing routine that could drift out of step with this one.
    const uint16_t outerTL = sunken ? W95_DKSHADOW : W95_HILITE;
    const uint16_t outerBR = sunken ? W95_HILITE   : W95_DKSHADOW;
    const uint16_t innerTL = sunken ? W95_SHADOW   : W95_LIGHT;
    const uint16_t innerBR = sunken ? W95_LIGHT    : W95_SHADOW;

    t.drawFastHLine(x, y, w, outerTL);
    t.drawFastVLine(x, y, h, outerTL);
    t.drawFastHLine(x, y + h - 1, w, outerBR);
    t.drawFastVLine(x + w - 1, y, h, outerBR);

    t.drawFastHLine(x + 1, y + 1, w - 2, innerTL);
    t.drawFastVLine(x + 1, y + 1, h - 2, innerTL);
    t.drawFastHLine(x + 1, y + h - 2, w - 2, innerBR);
    t.drawFastVLine(x + w - 2, y + 1, h - 2, innerBR);

    if (!label || !*label) return;

    // Black on silver, no exceptions: a coloured label on a system button is
    // the tell that it is a costume. Centred on the FACE rather than on the
    // whole rect, so the bevel does not pull the text off-centre, then the
    // one-pixel press offset on top.
    // On the large panels the label is font 2, which is also nearer the
    // proportional face Win95 itself used -- where the button is tall and
    // wide enough for it; a squeezed one keeps the system font.
    const uint8_t callerFont = t.textfont;
    t.setTextSize(1);
    t.setTextWrap(false);
    t.setTextColor(BLACK, W95_FACE);
    const bool swapped = large() && h >= 20;
    uint8_t font = 1, size = 1;
    if (swapped) {
        t.setTextFont(2);
        if (t.textWidth(label) > w - 8) t.setTextFont(1);
        else font = 2;
    }
    // FONTS > BUTTONS moves the face, measured against the button's face.
    labelFaceStep(t, label, font, size, w - 8, h - 4);
    const int tw = t.textWidth(label) + (bold ? 1 : 0);
    const int th = t.fontHeight();
    const int ox = sunken ? 1 : 0;
    const int lx = x + 2 + (w - 4 - tw) / 2 + ox, ly = y + 2 + (h - 4 - th) / 2 + ox;
    // Bold is the same label twice, a pixel apart. Drawn with no background
    // (the face is already filled) so the second pass does not wipe the
    // first one's left edge.
    if (bold) t.setTextColor(BLACK);
    t.setCursor(lx, ly);
    t.print(label);
    if (bold) { t.setCursor(lx + 1, ly); t.print(label); }
    if (swapped || font != 1 || size != 1) { t.setTextSize(1); t.setTextFont(callerFont); }   // only ever touched here
}

int drawWin95Window(TFT_eSPI& t, int x, int y, int w, int h, const char* title) {
    const uint16_t NAVY = 0x0010;          // System Properties' title bar
    const int TB = 22;
    t.fillRect(x + 2, y + 2, w - 4, h - 4, W95_FACE);
    t.drawFastHLine(x, y, w, W95_HILITE);
    t.drawFastVLine(x, y, h, W95_HILITE);
    t.drawFastHLine(x, y + h - 1, w, W95_DKSHADOW);
    t.drawFastVLine(x + w - 1, y, h, W95_DKSHADOW);
    t.drawFastHLine(x + 1, y + 1, w - 2, W95_LIGHT);
    t.drawFastVLine(x + 1, y + 1, h - 2, W95_LIGHT);
    t.drawFastHLine(x + 1, y + h - 2, w - 2, W95_SHADOW);
    t.drawFastVLine(x + w - 2, y + 1, h - 2, W95_SHADOW);
    t.fillRect(x + 3, y + 3, w - 6, TB, NAVY);
    const uint8_t callerFont = t.textfont;
    t.setTextFont(2);
    t.setTextSize(1);
    t.setTextWrap(false);
    t.setTextColor(WHITE, NAVY);
    t.setCursor(x + 8, y + 3 + (TB - 16) / 2);
    t.print(title);
    t.setTextFont(callerFont);
    const int cx = x + w - 6 - 18, cy = y + 6;
    drawWin95Button(t, cx, cy, 18, TB - 6, "", false);
    t.drawLine(cx + 5, cy + 4, cx + 11, cy + 10, W95_DKSHADOW);
    t.drawLine(cx + 11, cy + 4, cx + 5, cy + 10, W95_DKSHADOW);
    t.drawLine(cx + 6, cy + 4, cx + 12, cy + 10, W95_DKSHADOW);
    t.drawLine(cx + 12, cy + 4, cx + 6, cy + 10, W95_DKSHADOW);
    return y + 3 + TB + 6;
}

ButtonBarGeom computeButtonBar(int screenW, int screenH) {
    ButtonBarGeom g;
    // Half of the original 40px (which was sized to comfortably clear
    // ~9mm finger-touch-target guidance) — explicitly requested smaller
    // to free up more room above for content. Still tappable, just a
    // tighter target than the original guidance-driven size. Back up a
    // little (2026-12-20) as MODE gets pressed more: 26, 30 on taller panels.
    g.h = screenH >= 300 ? 30 : 26;
    const int margin = 8, gap = 8;
#if SQW_SERIOUS
    if (Settings::serious() && screenH >= 200) {          // gloves: taller, and no dead ground between them
        g.h = screenH >= 300 ? 44 : 36; g.y = screenH - g.h - 4;
        for (int i = 0; i < 3; i++) { g.x[i] = 4 + i * ((screenW - 5) / 3); g.w[i] = (screenW - 5) / 3 - 3; }
        return g;
    }
#endif
    g.y = screenH - g.h - 6;
#if !defined(SQW_SMALL)
    if (buttonLooksOn()) {                                // the same top edge, down over the strip that used to be empty
        const int step = (screenW - 4) / 3;
        g.h += 4;
        for (int i = 0; i < 3; i++) { g.x[i] = 4 + i * step; g.w[i] = step - 4; }
        return g;
    }
#endif
    int bw = (screenW - 2 * margin - 2 * gap) / 3;
    g.w[0] = g.w[1] = g.w[2] = bw;
    g.x[0] = margin;
    g.x[1] = g.x[0] + bw + gap;
    g.x[2] = g.x[1] + bw + gap;
    return g;
}

StripGeom computeStrip(int screenW, int screenH, int n) {
    const ButtonBarGeom b = computeButtonBar(screenW, screenH);
    const int x0 = b.x[0], x1 = b.x[2] + b.w[2]; int gap = b.x[1] - b.x[0] - b.w[0];
    if (n > 3 && gap > 4) gap = 4;
    StripGeom g; g.y = b.y; g.h = b.h;
    for (int i = 0; i < n; i++) { g.x[i] = x0 + i * (x1 - x0 + gap) / n; g.w[i] = x0 + (i + 1) * (x1 - x0 + gap) / n - gap - g.x[i]; }
    return g;
}
int hitStrip(int x, int y, int screenW, int screenH, int n) {
    if (y < computeButtonBar(screenW, screenH).y || y >= screenH || x < 0 || x >= screenW) return -1;
    return x * n / screenW;
}
void drawStrip(TFT_eSPI& t, const char* const* label, int n, int on) {
#if !defined(SQW_SMALL)
    if (buttonLooksOn() && Settings::buttonLook() == LOOK_DOCK) {
        const ButtonBarGeom b = computeButtonBar(t.width(), t.height());
        lookDockBar(t, b, label, n, on, s_fingerY >= b.y && s_fingerX >= 0 ? s_fingerX * n / t.width() : -1);
        return;
    }
#endif
    const StripGeom g = computeStrip(t.width(), t.height(), n);
    char s[20];
    t.fillRect(0, g.y, t.width(), t.height() - g.y, BG);       // more or fewer of them than last time
    for (int i = 0; i < n; i++) {
        snprintf(s, sizeof s, (int)strlen(label[i]) * 6 + 24 > g.w[i] - 6 ? "%s" : "[ %s ]", label[i]);   // the brackets go first when it is tight
        drawButton(t, g.x[i], g.y, g.w[i], g.h, s, on == i);
    }
}

#if SQW_LORA_BUTTON
static int s_loraUnread = -1;
void setLoraButton(int unread) { s_loraUnread = unread; }
#endif
StripGeom computeHomeBar(int screenW, int screenH, int& n) {
#if SQW_LORA_BUTTON
    if (s_loraUnread >= 0) { n = 4; return computeStrip(screenW, screenH, 4); }
#endif
    n = 3;
    const ButtonBarGeom b = computeButtonBar(screenW, screenH);
    StripGeom g = {}; g.y = b.y; g.h = b.h;
    for (int i = 0; i < 3; i++) { g.x[i] = b.x[i]; g.w[i] = b.w[i]; }
    return g;
}

void drawButtonBar(TFT_eSPI& t, ButtonId highlighted, ButtonBarMode mode) {
#if SQW_LORA_BUTTON
    if (mode == ButtonBarMode::MAIN && s_loraUnread >= 0) {
        char lora[12]; snprintf(lora, sizeof lora, s_loraUnread > 99 ? "LORA 99" : s_loraUnread ? "LORA %d" : "LORA", s_loraUnread);
        const char* const L[4] = { "SCAN", "LOG", lora, "MODE" };
        const int on = highlighted == ButtonId::SCAN ? 0 : highlighted == ButtonId::LOG ? 1 : highlighted == ButtonId::LORA ? 2 : highlighted == ButtonId::CLR ? 3 : -1;
        if (buttonLooksOn() && Settings::buttonLook() == LOOK_DOCK) {
            const ButtonBarGeom b = computeButtonBar(t.width(), t.height());
            lookDockBar(t, b, L, 4, on, s_fingerY >= b.y && s_fingerX >= 0 ? s_fingerX * 4 / t.width() : -1);
            return;
        }
        const StripGeom q = computeStrip(t.width(), t.height(), 4);
        for (int i = 0; i < 4; i++) drawButton(t, q.x[i], q.y, q.w[i], q.h, L[i], on == i);
        return;
    }
#endif
    ButtonBarGeom g = computeButtonBar(t.width(), t.height());
#if !defined(SQW_SMALL)
    if (buttonLooksOn() && Settings::buttonLook() == LOOK_DOCK) {
        static const char* const HOME[3] = { "SCAN", "LOG", "MODE" }; static const char* const PICK[3] = { "BLE", "WIFI", "BACK" };
        lookDockBar(t, g, mode == ButtonBarMode::SCAN_PICKER ? PICK : HOME, 3,
                    highlighted == ButtonId::SCAN ? 0 : highlighted == ButtonId::LOG ? 1 : highlighted == ButtonId::CLR ? 2 : -1,
                    s_fingerY >= g.y && s_fingerX >= 0 ? s_fingerX * 3 / t.width() : -1);
        return;
    }
#endif
    if (mode == ButtonBarMode::SCAN_PICKER) {
        drawButton(t, g.x[0], g.y, g.w[0], g.h, "[ BLE ]",  highlighted == ButtonId::SCAN);
        drawButton(t, g.x[1], g.y, g.w[1], g.h, "[ WIFI ]", highlighted == ButtonId::LOG);
        drawButton(t, g.x[2], g.y, g.w[2], g.h, "[ BACK ]", highlighted == ButtonId::CLR);
        return;
    }
    drawButton(t, g.x[0], g.y, g.w[0], g.h, "[ SCAN ]", highlighted == ButtonId::SCAN);
    drawButton(t, g.x[1], g.y, g.w[1], g.h, "[ LOG ]",  highlighted == ButtonId::LOG);
#if defined(STICKS3)
    // On the StickS3 that slot opens FOB MODE, the keychain screen.
    drawButton(t, g.x[2], g.y, g.w[2], g.h, "[ FOB ]",
#else
    // MODE: the main screen, the desk and TERMINAL MODE in turn (main.cpp).
    drawButton(t, g.x[2], g.y, g.w[2], g.h, "[ MODE ]",
#endif
               highlighted == ButtonId::CLR);
}

ButtonId hitTestButtonBar(int x, int y, int screenW, int screenH, ButtonBarMode mode) {
    ButtonBarGeom g = computeButtonBar(screenW, screenH);
    if (y < g.y || y >= screenH || x < 0 || x >= screenW) return ButtonId::NONE;
#if SQW_LORA_BUTTON
    if (mode == ButtonBarMode::MAIN && s_loraUnread >= 0) {
        static const ButtonId B[4] = { ButtonId::SCAN, ButtonId::LOG, ButtonId::LORA, ButtonId::CLR };
        return B[x * 4 / screenW];
    }
#else
    (void)mode;
#endif
    return x * 3 < screenW ? ButtonId::SCAN : x * 3 < screenW * 2 ? ButtonId::LOG : ButtonId::CLR;
}

void drawScanline(TFT_eSPI& t, int y, uint16_t color) {
    t.drawFastHLine(0, y, t.width(), color);
}

void drawScrollbar(TFT_eSPI& t, int x, int y, int h,
                   int totalItems, int visibleItems, int scrollOffset) {
    if (totalItems <= visibleItems || visibleItems <= 0) return;
#if defined(SQW_SMALL)
    // Shown while the list moves, then gone: on a 240x135 screen a bar that
    // never leaves is one more thing in the way. A new list, or the same
    // list scrolled, brings it back for SB_SHOW_MS and it fades out over
    // the last SB_FADE_MS.
    static const uint32_t SB_SHOW_MS = 1200, SB_FADE_MS = 400;
    static int sbX = -1, sbY = -1, sbH = -1, sbTotal = -1, sbOff = -1;
    static uint32_t sbAt = 0;
    const uint32_t nowMs = millis();
    if (x != sbX || y != sbY || h != sbH || totalItems != sbTotal || scrollOffset != sbOff) {
        sbX = x; sbY = y; sbH = h; sbTotal = totalItems; sbOff = scrollOffset;
        sbAt = nowMs;
    }
    const uint32_t age = nowMs - sbAt;
    if (age >= SB_SHOW_MS + SB_FADE_MS) return;
    const uint16_t fade = age <= SB_SHOW_MS ? 0 : (uint16_t)((age - SB_SHOW_MS) * 256 / SB_FADE_MS);
    const uint16_t lineCol  = blend(PURPLE, BG, fade);
    const uint16_t thumbCol = blend(CYAN, BG, fade);
#else
    const uint16_t lineCol = PURPLE, thumbCol = CYAN;
#endif
    t.drawFastVLine(x, y, h, lineCol);
    int thumbH = h * visibleItems / totalItems;
    if (thumbH < 6) thumbH = 6;
    int maxScroll = totalItems - visibleItems;
    if (scrollOffset > maxScroll) scrollOffset = maxScroll;
    if (scrollOffset < 0) scrollOffset = 0;
    int travel = h - thumbH;
    int thumbY = y + (maxScroll > 0 ? (travel * scrollOffset / maxScroll) : 0);
    t.fillRect(x - 1, thumbY, 3, thumbH, thumbCol);
}

// The per-type artwork, picked from the Icon Lab (2026-11-28). It lives in its
// own file because it is long and generated from the lab's designs; see the
// notes at the top of it.
#include "type_icons_art.h"
uint8_t gadgetOf(const Detection& d) {
    return d.type == DetectionType::HACKER ? gadgetOf(DetectionInfo::titleFor(d.type, d.vendor, d.name)) : 0;
}
void drawDetectionIcon(TFT_eSPI& t, const Detection& d, int cx, int cy, int s) {
    const uint8_t g = gadgetOf(d);
    if (g) drawGadgetIcon(t, g, cx, cy, s); else drawTypeIcon(t, d.type, cx, cy, s);
}

void drawPulsingBorder(TFT_eSPI& t, uint32_t now, uint16_t a, uint16_t b,
                       uint8_t thick) {
    // 1.5 s sine pulse, fade between a and b
    float phase = (float)((now / 10) % 1500) / 1500.0f * 6.2831853f;
    float s = 0.5f + 0.5f * sinf(phase);
    uint16_t col = blend(a, b, (uint16_t)(s * 256.0f));
    int w = t.width();
    int h = t.height();
    for (int i = 0; i < thick; i++) {
        t.drawFastHLine(0, i, w, col);
        t.drawFastHLine(0, h - 1 - i, w, col);
        t.drawFastVLine(i, 0, h, col);
        t.drawFastVLine(w - 1 - i, 0, h, col);
    }
}

// The rain's glyph buffer and the terminal's two columns, on the heap: they
// are the two backgrounds that need a real buffer, and as statics they held it on
// every board whichever background was chosen. Freed as soon as something
// else is on screen, which is most of the time for any one of them.
//
// A pointer-to-array rather than a flat block so every charBuf[i][j] below
// still reads as a grid. The two numbers that give it its shape live out
// here with it rather than inside the function that draws.
// The widest band a background is ever asked to fill on this build, in the
// app's own (logical) pixels. The fixed-size buffers below are sized from it,
// so a board with a small screen does not carry a big one's arrays. Every
// board draws at 320 or less across, except the 3.5" (480) and the Tab5
// (640x360 doubled up to its 1280x720 panel). The Tab5 is also the one with
// RAM to spare, so it gets a little more of everything: SQW_BG_DENSITY is
// how many times the usual number of toasters, stars and so on a background
// spreads across the extra room. The emulator can be built with either set
// by hand (EXTRA_CXXFLAGS) to render a Tab5-sized band the way the board does.
#ifndef SQW_BG_MAX_W
#if defined(TAB5)
#define SQW_BG_MAX_W 640
#elif defined(CYD35)
#define SQW_BG_MAX_W 480
#else
#define SQW_BG_MAX_W 320
#endif
#endif
#ifndef SQW_BG_DENSITY
#if defined(TAB5)
#define SQW_BG_DENSITY 2
#else
#define SQW_BG_DENSITY 1
#endif
#endif

// One column every 5 px (drawDigitalRain's SPACING). 96 was set for the
// 3.5"'s 480 and stays the floor so no board's rain changes; the Tab5's 640
// needs 128, or the right half of its screen has no rain at all.
static const int MAX_COLS = (SQW_BG_MAX_W / 5 > 96) ? SQW_BG_MAX_W / 5 : 96;
static const int MAXTRAIL = 24;

// ---- one block of RAM for whichever background is showing -----------------
// Every animated background keeps its flock, school, columns or sparks between
// frames. As plain statics that was all of them at once, 7.7 KB of fixed RAM
// on a 320-wide board, although only one background is ever drawn: the list
// screens that draw one behind them all draw the same Settings::background().
// Sharing one block makes it 1.5 KB (FIREFLIES is the largest), 6 KB back.
// SYNTHWAVE is not in here: it is small, and the boot splash draws it before
// the main background, so it would only cost the other one a fresh start.
//
// So each background's state is a struct (bgst_*::State, next to its draw
// function), and they take turns in one arena the size of the largest. A
// background claims it at the top of its draw call; if another one held it,
// the struct is built fresh, which is the same start every static had at boot.
// Coming back to a background starts it over rather than resuming it.
//
// bgState() and the arena are defined at the end of the file, after every
// State, so the arena can be sized as the largest of them and each claim can
// check at compile time that its State fits.
enum BgStateId : uint8_t {
    BGS_NONE = 0, BGS_RAIN, BGS_STARS, BGS_TOASTERS, BGS_AQUARIUM,
    BGS_TERMINAL, BGS_FIREFLIES, BGS_FIRE, BGS_SNOW, BGS_GIBSON
};
template <typename T> static T& bgState(uint8_t id);

#include "bg_kit.h"
#include "bg_rain.h"

// The catchable eye in the Starfield junk field. Defined next to
// backgroundTap(), which is what consumes them, and declared here for the
// simple reason that drawStarfield sits earlier in the file.
//
// An eye only becomes a target once it has grown past this radius. Below it
// the thing is a speck at the vanishing point that nobody could deliberately
// hit, so it is neither tappable nor counted as one that got away. Half of
// drawStarfield's 52px size cap.
static const int EYE_CATCH_MIN_R = 26;

// Knock on the lodge door: five taps on the SNOWFALL lodge, same count and
// same window as the moon. Declared here because drawSnowfall sits earlier in
// the file than backgroundTap(), which is what consumes them.
static void publishLilGuy(int x, int baseY, int w, int h, uint32_t now);
static void publishLodge(int cx, int ridgeY, uint32_t now);
uint8_t lodgeKnocks();
static void publishBigEye(int cx, int cy, int r, int8_t slot, uint32_t now);
static void bigEyeGone(int8_t slot);
static void drawEyeCatchFx(TFT_eSPI& t, uint32_t now);

#include "bg_stars.h"

#include "bg_toasters.h"

#include "bg_aquarium.h"

#include "bg_terminal.h"

#include "bg_fireflies.h"

// ---- tappable background bits -----------------------------------------
// The werewolf's speech bubble is PUBLISHED rather than drawn where it
// is computed. drawFire is the background: ui_clear paints Squachy over
// it, then the idle-event flourishes, then the ALL CLEAR headline -- so
// a bubble drawn inside drawFire ends up underneath the mascot, and for
// text that does not read as depth, it reads as a rendering fault. It is
// the same reason ALL CLEAR is drawn after Squachy rather than before.
//
// Stale for the same reason the moon below is: if the background is
// switched away from FIRE mid-howl, nothing clears these, so the
// overlay checks the timestamp before it trusts them.
static int      s_wolfSayX = -1, s_wolfSayY = -1;
static int      s_wolfSayKind = 0;
static float    s_wolfHowlK = 0.0f;
static int      s_wolfSayW = 0, s_wolfSayTop = 0;
static uint32_t s_wolfSayAt = 0;

// drawFire publishes its moon here every frame it draws one, and
// backgroundTap() below tests against that. The timestamp matters: a
// moon position left over from a background that is no longer on screen
// must not stay tappable, and drawFire is simply not called once the
// user cycles away.
static int      s_moonX = -1, s_moonY = -1, s_moonR = 0;
static uint32_t s_moonAt = 0;

// Five taps, each within MOON_TAP_WINDOW of the one before, summon the
// werewolf. The window is what makes it a deliberate act rather than an
// accumulation: a tap now and a tap five minutes from now should not
// count toward the same thing. It was ten; five is still a drum roll and
// nobody hits it by accident, because the window does that work, not the
// count.
static const uint32_t MOON_TAP_WINDOW = 2500;
static const uint8_t  MOON_TAPS_NEEDED = 5;
static uint8_t  s_moonTaps  = 0;
static uint32_t s_moonTapAt = 0;
static uint32_t s_wolfAt    = 0;      // 0 = no werewolf on stage
static bool     s_wolfSummonPending = false;   // consumed by main.cpp

// Stage timings, all eased into each other. Nothing here pops: that is
// the whole lesson of the tree that used to strobe in this same scene.
static const uint32_t WOLF_EYES = 1300;   // eyes fade up in the dark
static const uint32_t WOLF_BODY = 1100;   // silhouette resolves around them
static const uint32_t WOLF_HOLD = 2600;   // it just stands there
// The howl is now a shaped move rather than a linear ramp: COIL is the
// crouch he gathers on, RISE is the snap up into the note, and whatever
// is left of WOLF_HOWL is the note held. Longer than it was because the
// SKID line no longer overlaps it -- the howl finally has the stage to
// itself and needs room to land, plus its echoes.
static const uint32_t WOLF_COIL = 420;    // crouch and gather
static const uint32_t WOLF_RISE = 380;    // snap up into the note
static const uint32_t WOLF_HOWL = 2400;   // head goes back
static const uint32_t WOLF_GONE = 1500;   // fades back into the dark
static const uint32_t WOLF_TOTAL = WOLF_EYES + WOLF_BODY + WOLF_HOLD +
                                   WOLF_HOWL + WOLF_GONE;

bool consumeWerewolfSummon() {
    if (!s_wolfSummonPending) return false;
    s_wolfSummonPending = false;
    return true;
}

void dimRegion(TFT_eSPI& t, int x, int y, int w, int h, uint8_t amount) {
    if (amount == 0) return;
    if (amount >= 250) { t.fillRect(x, y, w, h, BG); return; }
    // amount -> row spacing: 128 blanks every other row, 85 every third,
    // 64 every fourth, and so on. Below ~50 the effect stops being worth
    // the pass at all.
    const int step = 255 / (int)amount + 1;
    if (step < 2) { t.fillRect(x, y, w, h, BG); return; }
    for (int yy = y + (step - 1); yy < y + h; yy += step)
        t.drawFastHLine(x, yy, w, BG);
}

// 18 and 22 used to cut lines short ("Press the trackball to wake" showed
// as "Press the trackball t"); drawToast() keeps the box on the screen.
static char     s_toastHead[24] = {0};
static char     s_toastSub[40]  = {0};
static uint16_t s_toastAccent   = 0;
static uint32_t s_toastUntil    = 0;

void toastSlice(TFT_eSPI& t, int cx, int cy, int w, uint32_t now) {
    KitPen pen(t);
    drawToastAt(pen, cx - w / 2, cy - w * 14 / 52, now, false, w * 256 / 52, false);
}

void showToast(const char* head, const char* sub, uint16_t accent, uint32_t ms) {
    strncpy(s_toastHead, head ? head : "", sizeof(s_toastHead) - 1);
    s_toastHead[sizeof(s_toastHead) - 1] = 0;
    strncpy(s_toastSub, sub ? sub : "", sizeof(s_toastSub) - 1);
    s_toastSub[sizeof(s_toastSub) - 1] = 0;
    s_toastAccent = accent;
    s_toastUntil  = millis() + Settings::readingMs(ms);
}

bool toastUp(uint32_t now) { return s_toastUntil && (int32_t)(now - s_toastUntil) < 0; }

// ---- the UNDO strip --------------------------------------------------------------------
static char     s_undoHead[28] = {0};
static void   (*s_undoFn)()    = nullptr;
static uint32_t s_undoUntil    = 0;
void showUndo(const char* head, void (*fn)(), uint32_t ms) {
    strncpy(s_undoHead, head ? head : "", sizeof(s_undoHead) - 1);
    s_undoHead[sizeof(s_undoHead) - 1] = 0;
    s_undoFn    = fn;
    s_undoUntil = millis() + ms;
}
bool undoUp(uint32_t now) { return s_undoUntil && (int32_t)(now - s_undoUntil) < 0; }
static void undoRect(int w, int h, int& x, int& y, int& bw, int& bh, int& ux, int& uw) {
    bh = compact() ? 20 : (large() ? 40 : 30);
    x = 3; bw = w - 6; y = h - bh - 2;
    uw = compact() ? 40 : (large() ? 86 : 64);
    ux = x + bw - uw - 4;
}
void drawUndo(TFT_eSPI& t, uint32_t now) {
    if (!s_undoUntil) return;
    if ((int32_t)(now - s_undoUntil) >= 0) { s_undoUntil = 0; return; }
    int x, y, bw, bh, ux, uw;
    undoRect(t.width(), t.height(), x, y, bw, bh, ux, uw);
    const uint16_t fill = blend(PINK, BG, 205);   // a fifth of the pink over the backdrop
    t.fillRect(x, y, bw, bh, fill);
    t.drawRect(x, y, bw, bh, PINK);
    t.setTextFont(1);
    t.setTextSize(compact() ? 1 : (large() ? 3 : 2));
    const int fh = t.fontHeight();
    t.setTextColor(WHITE, fill);
    // The words, cut to the room before the button rather than run under it.
    char head[sizeof s_undoHead];
    strcpy(head, s_undoHead);
    for (size_t n = strlen(head); n > 1 && t.textWidth(head) > ux - x - 16; ) head[--n] = 0;
    t.setCursor(x + 8, y + (bh - fh) / 2);
    t.print(head);
    // The button: filled, so it is the one thing on the strip that looks pressable.
    t.fillRect(ux, y + 4, uw, bh - 8, PINK);
    t.setTextColor(BG, PINK);
    t.setCursor(ux + (uw - t.textWidth("UNDO")) / 2, y + (bh - fh) / 2);
    t.print("UNDO");
    t.setTextSize(1);
}
uint8_t undoTap(int x, int y, int screenW, int screenH, uint32_t now) {
    if (!undoUp(now)) return 0;
    int sx, sy, bw, bh, ux, uw;
    undoRect(screenW, screenH, sx, sy, bw, bh, ux, uw);
    if (y < sy - 4 || x < sx || x >= sx + bw) return 0;
    const bool onButton = x >= ux - 6;
    s_undoUntil = 0;
    if (onButton && s_undoFn) { s_undoFn(); return 1; }
    return 2;
}

void drawToast(TFT_eSPI& t, uint32_t now) {
    if (!s_toastUntil) return;
    if ((int32_t)(now - s_toastUntil) >= 0) { s_toastUntil = 0; return; }

    const int w = t.width(), h = t.height();
    t.setTextSize(2);
    int bw = t.textWidth(s_toastHead) + 30;
    if (s_toastSub[0]) {
        bodyFontOn(t);
        const int sw = t.textWidth(s_toastSub) + 30;
        if (sw > bw) bw = sw;
        bodyFontOff(t);
    }
    if (bw > w - 20) bw = w - 20;
    const int bh = s_toastSub[0] ? (s_large ? 56 : 48) : 34;
    const int bx = (w - bw) / 2, by = (h - bh) / 2;

    t.fillRect(bx, by, bw, bh, BG);
    t.drawRect(bx, by, bw, bh, s_toastAccent);
    t.drawRect(bx + 1, by + 1, bw - 2, bh - 2, blend(s_toastAccent, BG, 160));

    t.setTextSize(2);
    t.setTextColor(s_toastAccent, BG);
    t.setCursor(bx + (bw - t.textWidth(s_toastHead)) / 2, by + 8);
    t.print(s_toastHead);
    if (s_toastSub[0]) {
        bodyFontOn(t);
        t.setTextColor(WHITE, BG);
        // A narrow panel (the StickS3, the watch) can't fit the longest
        // lines: drop letters off the end rather than spill past the box.
        char sub[sizeof(s_toastSub)];
        strcpy(sub, s_toastSub);
        for (size_t n = strlen(sub); n > 1 && t.textWidth(sub) > bw - 8; ) sub[--n] = 0;
        t.setCursor(bx + (bw - t.textWidth(sub)) / 2, by + 31);
        t.print(sub);
        bodyFontOff(t);
    }
}

void setBackgroundFloor(int y, int textTop) {
    s_bgFloor   = y;
    s_bgTextTop = (textTop >= 0) ? textTop : y;
}
void clearBackgroundFloor()     { s_bgFloor = -1; s_bgTextTop = -1; }

// Cost of the last background draw, exponentially smoothed. Measured
// HERE rather than in loop(), because loop()'s own frame average is
// whatever screen you are currently looking at -- and DIAGNOSTICS,
// which is where you read the number, draws no background at all. Its
// FRAME figure was therefore timing the diagnostics screen and saying
// nothing about the animation it was being consulted about. This one
// holds the last value from a screen that actually drew a backdrop, so
// it survives the walk over to go and read it.
static uint32_t s_bgUsAvg = 0;
uint32_t backgroundUs() { return s_bgUsAvg; }

// Single place that maps the Settings background choice onto a
// renderer. Lifted out of uiClearTick(), which owned it while CLEAR was
// the only screen with a live backdrop.
void releaseBackgroundBuffers() {}                // there are none now

static bool s_stillBackdrop = false;
void setStillBackdrop(bool on) { s_stillBackdrop = on; }
// A sun going down behind a grid, in the theme's own colours, and nothing
// in it that depends on the clock.
static void drawStillBackdrop(TFT_eSPI& t) {
    const int w = t.width(), h = t.height(), horizon = h * 3 / 5;
    t.fillRect(0, 0, w, h, BG);
    const int cx = w / 2, r = h / 3;
    for (int dy = -r; dy <= 0; dy++) {
        // Bands cut out of the lower half of the sun, wider toward the horizon.
        const int row = dy + r;
        if (row > r / 2 && (row % 6) < (row - r / 2) / 6 + 1) continue;
        int half = 0;
        while ((half + 1) * (half + 1) + dy * dy <= r * r) half++;
        t.drawFastHLine(cx - half, horizon + dy, 2 * half + 1, row < r / 2 ? AMBER : VAPOR_PINK);
    }
    t.drawFastHLine(0, horizon, w, VAPOR_PINK);
    for (int y = horizon + 4, step = 4; y < h; y += step, step += 3) t.drawFastHLine(0, y, w, PURPLE);
    for (int x = cx % 24; x < w; x += 24) t.drawFastVLine(x, horizon, h - horizon, PURPLE);
}

bool stillBackdrop(TFT_eSPI& t) {
    if (Settings::serious()) { t.fillRect(0, 0, t.width(), t.height(), BG); return true; }
    if (!s_stillBackdrop || t.height() >= 200) return false;
    drawStillBackdrop(t);
    return true;
}

void drawAlley(TFT_eSPI& t, uint32_t now, int yStart, int yEnd, bool advance) {
    if (!AlleyBg::draw(t, now, yStart, yEnd)) drawDigitalRain(t, now, yStart, yEnd, advance);
}

void drawActiveBackground(TFT_eSPI& t, uint32_t now, int yStart, int yEnd,
                          const DetectionEngine& eng, bool advance) {
    if (stillBackdrop(t)) return;
    const uint32_t bgT0 = micros();
    switch (Settings::background()) {
        case Settings::Background::STARFIELD:  drawStarfield(t, now, yStart, yEnd); break;
        case Settings::Background::TOASTERS:   drawFlyingToasters(t, now, yStart, yEnd); break;
        case Settings::Background::AQUARIUM:   drawAquarium(t, now, yStart, yEnd); break;
        case Settings::Background::TERMINAL:   drawTerminalLog(t, now, yStart, yEnd); break;
        case Settings::Background::FIREFLIES:  drawFireflies(t, now, yStart, yEnd); break;
        case Settings::Background::FIRE:       drawFire(t, now, yStart, yEnd); break;
        case Settings::Background::SNOWFALL:   drawSnowfall(t, now, yStart, yEnd); break;
        case Settings::Background::SPECTRUM:   drawGibson(t, now, yStart, yEnd, eng); break;
        case Settings::Background::SYNTHWAVE:  drawSynthwave(t, now, yStart, yEnd); break;
        case Settings::Background::ALLEY:      drawAlley(t, now, yStart, yEnd, advance); break;
        // Still a fill, not a skip. Every screen that draws a backdrop
        // relies on it to erase the previous frame -- Squachy, the pet and
        // the counters all stopped clearing their own footprints once the
        // background started repainting the whole band. Drawing nothing
        // here would smear rather than go black.
        case Settings::Background::BLACK:      t.fillRect(0, yStart, t.width(), yEnd - yStart, BG); break;
        default:                               drawDigitalRain(t, now, yStart, yEnd, advance); break;
    }
    const uint32_t bgDt = micros() - bgT0;
    s_bgUsAvg = s_bgUsAvg ? s_bgUsAvg + ((int32_t)bgDt - (int32_t)s_bgUsAvg) / 8 : bgDt;
}

// Where the gold toaster was last drawn, and how big. Published by
// drawFlyingToasters() every frame it is on screen so backgroundTap() has
// something to hit-test against -- the same shape as the moon's
// s_moonX/s_moonY, and stale for the same reason: if it has not been
// refreshed in the last few frames the toaster is gone.
static int      s_goldX = -1, s_goldY = -1, s_goldHW = 0, s_goldHH = 0;
static uint32_t s_goldAt = 0;
static bool     s_goldCaught = false;

// The body box, not a generous circle around it. The first version used a
// circle of r = 24*scale + 10 -- about 29px, 4.3% of the band -- and since
// a gold toaster is on screen roughly a third of the time (they take ~35s
// to cross and there are five of them), a random background tap caught one
// about 1.4% of the time. Over forty exploratory taps that is a 44% chance
// of "unlocking" a costume you never knew you were reaching for.
static void publishGoldToaster(int cx, int cy, int hw, int hh, uint32_t now) {
    s_goldX = cx; s_goldY = cy; s_goldHW = hw; s_goldHH = hh; s_goldAt = now;
}

bool consumeToasterCatch() {
    if (!s_goldCaught) return false;
    s_goldCaught = false;
    return true;
}

// The ordinary chrome toasters, the same way: where each was last drawn, so
// a tap can tell WHICH one it hit. Three taps on the same one inside a
// short window and it drops out of the flock as the pet. Three rather than
// one because the gold toaster's one-tap catch is what a stray tap is
// allowed to land; this needs to be meant.
static const uint8_t FLOCK_N = 6;
static int      s_flockX[FLOCK_N], s_flockY[FLOCK_N], s_flockHW[FLOCK_N], s_flockHH[FLOCK_N];
static uint32_t s_flockAt[FLOCK_N] = {};
static int8_t   s_flockTapIdx = -1;
static uint8_t  s_flockTaps = 0;
static uint32_t s_flockTapAt = 0;
static bool     s_flockPetCaught = false;
static void publishFlockToaster(uint8_t i, int cx, int cy, int hw, int hh, uint32_t now) {
    if (i >= FLOCK_N) return;
    s_flockX[i] = cx; s_flockY[i] = cy; s_flockHW[i] = hw; s_flockHH[i] = hh; s_flockAt[i] = now;
}
bool consumeToasterPetCatch() {
    if (!s_flockPetCaught) return false;
    s_flockPetCaught = false;
    return true;
}

bool consumeSharkCatch() {
    if (!s_sharkCaught) return false;
    s_sharkCaught = false;
    return true;
}

// ---- the Starfield eye ---------------------------------------------------
// Catch two in a row and the VOID EYE costume is yours. "In a row" is the
// whole mechanic: without a reset it quietly degrades into "two eyes ever",
// which is not the same game at all. An eye only counts -- as a catch or as
// a miss -- once it has grown past EYE_CATCH_MIN_R, because below that it was
// never a target anyone could have hit.
//
// One eye is tracked for hit-testing but the bookkeeping is per slot: the
// junk field can hold two pieces at once, and a second eyeball arriving must
// not cancel the first one's miss.
static const uint8_t EYE_PAIR_NEEDED = 2;

static int      s_eyeX = -1, s_eyeY = -1, s_eyeR = 0;
static uint32_t s_eyeAt = 0;
static int8_t   s_eyeSlot = -1;
static bool     s_eyeBig[2] = { false, false };   // grew past the threshold
static bool     s_eyeGot[2] = { false, false };   // and was caught before it left
// Caught big eyes in a row. Read back from the settings store at first use:
// two eyes can be minutes apart, so a restart in between used to throw the
// first one away. See Settings::Hunt.
static uint8_t  s_eyeStreak = 0;
static bool     s_eyeStreakRead = false;

static uint8_t eyeStreak() {
    if (!s_eyeStreakRead) {
        s_eyeStreak = Settings::huntProgress(Settings::Hunt::EYE_STREAK);
        if (s_eyeStreak >= EYE_PAIR_NEEDED) s_eyeStreak = 0;   // stale, from a finished hunt
        s_eyeStreakRead = true;
    }
    return s_eyeStreak;
}

static void setEyeStreak(uint8_t v) {
    s_eyeStreak = v;
    s_eyeStreakRead = true;
    Settings::setHuntProgress(Settings::Hunt::EYE_STREAK, v);
}
static bool     s_eyePairPending = false;         // consumed by main.cpp

// The tell. Catching the first of the pair has to be visible or the second
// one is a coin flip: a ring snaps out from where it was, which costs three
// circle outlines for a third of a second.
static int      s_eyeFxX = 0, s_eyeFxY = 0;
static uint32_t s_eyeFxAt = 0;
static const uint32_t EYE_FX_MS = 340;

static void publishBigEye(int cx, int cy, int r, int8_t slot, uint32_t now) {
    if (slot < 0 || slot > 1) return;
    s_eyeBig[slot] = true;
    if (s_eyeGot[slot]) return;             // already caught; stop offering it
    s_eyeX = cx; s_eyeY = cy; s_eyeR = r; s_eyeSlot = slot; s_eyeAt = now;
}

static void bigEyeGone(int8_t slot) {
    if (slot < 0 || slot > 1) return;
    // It got away. Only a big one resets the streak -- see above.
    if (s_eyeBig[slot] && !s_eyeGot[slot]) setEyeStreak(0);
    s_eyeBig[slot] = false;
    s_eyeGot[slot] = false;
    if (s_eyeSlot == slot) s_eyeSlot = -1;
}

// A fresh junk field (the starfield's state starting over after another
// background had the arena): whatever was in flight never left by an edge,
// so neither slot counts as a miss, and neither stays "caught" for the next
// eye to arrive in it.
static void bigEyesForget() {
    for (uint8_t k = 0; k < 2; k++) { s_eyeBig[k] = false; s_eyeGot[k] = false; }
    s_eyeSlot = -1;
}

static void drawEyeCatchFx(TFT_eSPI& t, uint32_t now) {
    if (!s_eyeFxAt || (now - s_eyeFxAt) > EYE_FX_MS) return;
    const uint32_t age = now - s_eyeFxAt;
    const int  base = 14 + (int)((age * 44) / EYE_FX_MS);
    const uint8_t fade = (uint8_t)(255 - (age * 255) / EYE_FX_MS);
    const uint16_t col = blend(BG, VAPOR_PURPLE, fade);
    t.drawCircle(s_eyeFxX, s_eyeFxY, base, col);
    t.drawCircle(s_eyeFxX, s_eyeFxY, base + 3, blend(BG, WHITE, fade));
}

// ---- the lodge -----------------------------------------------------------
// The lodge is 40 wide and 27 tall, sitting ON the ridge line, and it drifts
// across at about 4.7 px a second on the far plane -- roughly a minute and a
// half on screen, then off for anywhere from ten seconds to three minutes.
// That rhythm is the whole reason it works as a target: generous while it is
// there, and impossible to stumble into while it is not.
static const uint8_t LODGE_KNOCKS_NEEDED = 5;
static int      s_lodgeHitX = -1, s_lodgeHitY = 0;
static uint32_t s_lodgeAt = 0;
static uint8_t  s_lodgeKnocks = 0;
static uint32_t s_lodgeKnockAt = 0;
static bool     s_lodgePending = false;
// The igloo that turns up in the SNOWFALL snow: three knocks and MEATY rolls
// out of it. The lodge's box-and-freshness rule; the two eyes in its door are
// the tell, and each knock opens them wider. Meant to be EASY (asked for
// 2026-10-13): it comes by about every half minute, the target is generous,
// and the knocks can be slow.
static const uint8_t  IGLOO_KNOCKS_NEEDED = 3;
static const uint32_t IGLOO_KNOCK_WINDOW  = 6000;
static int      s_iglooHitX = -1, s_iglooHitY = 0;
static uint32_t s_iglooAt = 0, s_iglooKnockAt = 0;
static uint8_t  s_iglooKnocks = 0;
static bool     s_iglooPending = false;
// The FIRE owl while he asks WHAT REEKS?!: where he and his bubble were the
// last frame he asked it, and when. backgroundTap() only believes a frame
// from the last quarter second, the same freshness rule as the eye.
static int      s_owlX = 0, s_owlY = 0, s_owlBubX = 0, s_owlBubY = 0, s_owlBubW = 0, s_owlBubH = 0;
static uint32_t s_owlReekAt = 0;
static bool     s_owlReekPending = false;
// Whether he still asks at all. main.cpp turns it off once the SHAMBLER is
// his: the question has been answered, and a bird saying one line forever
// is a bird nobody looks at.
static bool     s_owlAsks = true;
void setOwlAsks(bool on) { s_owlAsks = on; }

// Where the toasters cameo is RIGHT NOW, so a tap can find him. Same shape
// as the lodge and the starfield eye: the drawing code publishes a box each
// frame, backgroundTap() tests it, and the staleness check means a tap can
// only land while he is actually on screen.
static int      s_lilX = 0, s_lilY = 0, s_lilW = 0, s_lilH = 0;
static uint32_t s_lilAt = 0;
static bool     s_lilPending = false;

static void publishLilGuy(int x, int baseY, int w, int h, uint32_t now) {
    s_lilX = x; s_lilY = baseY - h; s_lilW = w; s_lilH = h; s_lilAt = now;
}

bool consumePetUnlock() {
    if (!s_lilPending) return false;
    s_lilPending = false;
    return true;
}

static void publishLodge(int cx, int ridgeY, uint32_t now) {
    s_lodgeHitX = cx; s_lodgeHitY = ridgeY; s_lodgeAt = now;
}

// How many windows should be lit deliberately rather than on their own
// cycle. snowLodge() reads this so each knock lights another one: the tell
// the Starfield eye taught us a multi-step trigger cannot do without.
uint8_t lodgeKnocks() { return s_lodgeKnocks; }

bool consumeRedGlyph() {
    if (!s_redPending) return false;
    s_redPending = false;
    return true;
}

bool consumeOwlReek() {
    if (!s_owlReekPending) return false;
    s_owlReekPending = false;
    return true;
}

bool consumeLodgeKnock() {
    if (!s_lodgePending) return false;
    s_lodgePending = false;
    return true;
}

bool consumeIglooKnock() {
    if (!s_iglooPending) return false;
    s_iglooPending = false;
    return true;
}

bool consumeEyeCatch() {
    if (!s_eyePairPending) return false;
    s_eyePairPending = false;
    return true;
}

// Generous by a few pixels round the pair, the way the lil guy's box is: they
// are small and only up for five seconds. A hit puts them away and keeps them
// away for twelve, so the discovery toast is not followed by the same eyes.
bool mothmanEyesTap(int x, int y, uint32_t now) {
    if (Settings::background() != Settings::Background::FIREFLIES ||
        !s_ffEyesDrawnAt || now - s_ffEyesDrawnAt > 250 ||
        abs(x - s_ffEyesX) > 17 || abs(y - s_ffEyesY) > 13) return false;
    s_ffEyesDrawnAt = 0;
    s_ffEyesStart = 0;
    s_ffEyesAt = now + 12000u;
    return true;
}

bool backgroundTap(int x, int y, uint32_t now) {
    // Neo's deja vu cat (TH3 0N3), where she walks out past him: ALLEY CAT's door.
    if (Squachy::t3CatTap(x, y, now)) return true;
    if (Settings::background() != Settings::Background::AQUARIUM) now -= now % ANIM_REF_MS;   // the clock the scene is drawn by
    // The lil guy, while he is crossing. Generous by a few pixels each way
    // on purpose -- he is twenty pixels square and moving, which is a much
    // harder target than a lodge that stays still, and this is the EARNED
    // route to the pet rather than a secret meant to resist being found.
    if (s_lilAt && (now - s_lilAt) <= 250) {
        const int m = 6;
        if (x >= s_lilX - m && x <= s_lilX + s_lilW + m &&
            y >= s_lilY - m && y <= s_lilY + s_lilH + m) {
            s_lilPending = true;
            s_lilAt = 0;                          // caught: one tap is enough
            return true;
        }
    }
    // The Starfield eye, while it is close. Circle hit test on the sphere it
    // actually draws -- no generous margin, the way the gold toaster's box
    // was tightened: this one is a big target already, and the whole point of
    // the egg is that it cannot be stumbled into.
    if (s_eyeSlot >= 0 && (now - s_eyeAt) <= 250) {
        const int edx = x - s_eyeX, edy = y - s_eyeY;
        if (edx * edx + edy * edy <= s_eyeR * s_eyeR) {
            s_eyeGot[s_eyeSlot] = true;
            s_eyeFxX = s_eyeX; s_eyeFxY = s_eyeY;
            s_eyeFxAt = now ? now : 1;
            s_eyeSlot = -1;                      // caught: stop accepting taps
            const uint8_t run = (uint8_t)(eyeStreak() + 1);
            if (run >= EYE_PAIR_NEEDED) {
                setEyeStreak(0);               // hunt over; do not keep a stale count
                s_eyePairPending = true;
            } else {
                setEyeStreak(run);
            }
            return true;
        }
    }

    // The FIRE owl, while he is asking WHAT REEKS?!. On him -- a generous box,
    // he is about twenty pixels of bird -- or on his bubble, which is where a
    // finger goes when the question is the thing that caught the eye.
    if (s_owlReekAt && (now - s_owlReekAt) <= 250) {
        const int odx = x - s_owlX, ody = y - s_owlY;
        const bool onOwl = odx >= -14 && odx <= 14 && ody >= -14 && ody <= 18;
        const bool onBub = x >= s_owlBubX - 2 && x <= s_owlBubX + s_owlBubW + 2 &&
                           y >= s_owlBubY - 2 && y <= s_owlBubY + s_owlBubH + 4;
        if (onOwl || onBub) {
            s_owlReekAt = 0;                      // one answer a question
            s_owlReekPending = true;
            return true;
        }
    }

    // The red glyph, while it falls. Generous: it is twelve pixels of a
    // moving letter.
    if (s_redAt && (now - s_redAt) <= 250) {
        const int rdx = x - s_redX, rdy = y - s_redY;
        if (rdx >= -16 && rdx <= 16 && rdy >= -18 && rdy <= 18) {
            s_redAt = 0;
            s_redPending = true;
            return true;
        }
    }

    // XYZZY, while the terminal has it up. Either copy of the word counts.
    if (s_xyzzyAt && (now - s_xyzzyAt) <= 250) {
        const int xdy = y - s_xyzzyY;
        for (uint8_t k = 0; k < 2; k++) {
            const int xdx = x - s_xyzzyX[k];
            if (xdx < -s_xyzzyHW || xdx > s_xyzzyHW || xdy < -s_xyzzyHH || xdy > s_xyzzyHH) continue;
            s_xyzzyAt    = 0;                    // taken: one tap an appearance
            s_xyzzyHitAt = now ? now : 1;
            if (++s_xyzzyTaps >= XYZZY_NEEDED) s_xyzzyTaps = 0;
            s_xyzzyPending = s_xyzzyTaps ? s_xyzzyTaps : XYZZY_NEEDED;
            return true;
        }
    }

    // Five knocks on the lodge door. Box, not circle: it is a building.
    // The window between taps is the moon's, because it is the same idea and
    // it should feel the same in the hand.
    if (s_lodgeHitX >= 0 && (now - s_lodgeAt) <= 250) {
        const int ldx = x - s_lodgeHitX, ldy = y - s_lodgeHitY;
        if (ldx >= -22 && ldx <= 22 && ldy >= -30 && ldy <= 4) {
            if ((now - s_lodgeKnockAt) > MOON_TAP_WINDOW) s_lodgeKnocks = 0;
            s_lodgeKnockAt = now;
            if (++s_lodgeKnocks >= LODGE_KNOCKS_NEEDED) {
                s_lodgeKnocks = 0;
                s_lodgePending = true;
            }
            return true;
        }
    }

    // Three knocks on the igloo in the snow. A box again: it is a building
    // too, and a small one, so a few pixels of slack round it.
    if (s_iglooAt && (now - s_iglooAt) <= 250 && !Squachy::meatyUnlocked()) {
        const int idx = x - s_iglooHitX, idy = y - s_iglooHitY;
        if (idx >= -24 && idx <= 24 && idy >= -30 && idy <= 8) {
            if ((now - s_iglooKnockAt) > IGLOO_KNOCK_WINDOW) s_iglooKnocks = 0;
            s_iglooKnockAt = now;
            if (++s_iglooKnocks >= IGLOO_KNOCKS_NEEDED) {
                s_iglooKnocks = 0;
                s_iglooPending = true;
            }
            return true;
        }
    }

    // The Aquarium shark. The FIRST touch never catches him -- it turns him
    // round -- and the second one, on the pass he makes coming back, does.
    if (s_sharkX >= 0 && (now - s_sharkAt) <= 250) {
        const int sdx = x - s_sharkX, sdy = y - s_sharkY;
        if (sdx <= s_sharkHW && sdx >= -s_sharkHW &&
            sdy <= s_sharkHH && sdy >= -s_sharkHH) {
            if (!s_sharkHunting) {
                s_sharkHunting    = true;
                s_sharkHuntAt     = now;
                s_sharkTurnWanted = true;
            } else {
                s_sharkCaught = true;
                s_sharkFxX = s_sharkX; s_sharkFxY = s_sharkY;
                s_sharkBoltAt = now ? now : 1;
                s_sharkHunting = false;
                s_sharkX = -1;             // taken: stop accepting taps on him
            }
            return true;
        }
    }

    // The rare gold toaster is catchable. One tap, unlike the moon's three:
    // it is only on screen for a few seconds at a time and moving, which is
    // difficulty enough without also demanding a triple-tap on a target
    // that will not still be there.
    if (s_goldX >= 0 && (now - s_goldAt) <= 250) {
        const int gdx = x - s_goldX, gdy = y - s_goldY;
        if (gdx <= s_goldHW && gdx >= -s_goldHW &&
            gdy <= s_goldHH && gdy >= -s_goldHH) {
            s_goldCaught = true;
            s_goldX = -1;               // caught: stop accepting taps on it
            return true;
        }
    }

    // An ordinary toaster: three taps on the same one, each within two and
    // a half seconds of the last, and it is yours.
    for (uint8_t i = 0; i < FLOCK_N; i++) {
        if (!s_flockAt[i] || (now - s_flockAt[i]) > 250) continue;
        const int fdx = x - s_flockX[i], fdy = y - s_flockY[i];
        if (fdx > s_flockHW[i] || fdx < -s_flockHW[i] || fdy > s_flockHH[i] || fdy < -s_flockHH[i]) continue;
        if (s_flockTapIdx != (int8_t)i || (now - s_flockTapAt) > 2500) s_flockTaps = 0;
        s_flockTapIdx = (int8_t)i;
        s_flockTapAt  = now;
        if (++s_flockTaps >= 3) {
            s_flockTaps = 0;
            s_flockTaken = (int8_t)i;
            s_flockAt[i] = 0;
            s_flockPetCaught = true;
        }
        return true;
    }

    // Not drawn recently means not on screen.
    if (s_moonX < 0 || (now - s_moonAt) > 250) return false;
    const int dx = x - s_moonX, dy = y - s_moonY;
    const int r  = s_moonR + 7;            // generous: it is a small target
    if (dx * dx + dy * dy > r * r) return false;
    if (s_wolfAt) return true;             // already out; eat the tap, do nothing
    if ((now - s_moonTapAt) > MOON_TAP_WINDOW) s_moonTaps = 0;
    s_moonTapAt = now;
    if (++s_moonTaps >= MOON_TAPS_NEEDED) {
        s_moonTaps = 0;
        s_wolfAt   = now ? now : 1;        // never 0, that means "none"
        s_wolfSummonPending = true;
    }
    return true;
}

#include "bg_fire.h"

// ---- SNOWFALL -------------------------------------------------------
// A night ski hill with a moon over it, riders on skis and boards coming
// down it, and a yeti who is usually not quite fast enough.
//
// Everything that stands on the ground stands on s_bgFloor, not yEnd --
// the trap the Gibson calls the Mowin' Man bug. The scenery is in snow_hill.h.
// Dawn runs on its own long clock -- minutes, not seconds. It warms the
// sky, melts the bank faster and keeps the yeti off the hill.
static const uint32_t DAWN_CYCLE = 210000;
// Three riders on the hill, each on his own timer and on either skis or a board.
static const uint8_t RIDER_N = 3;
struct Rider {
    int32_t  x;                     // x 256, and air as well
    uint32_t next, crashAt;         // when he sets off; when he went down, 0 = upright
    int16_t  air, vy;               // how high, and how fast he is falling, x 1024
    uint8_t  trick, kind, var, say; // kind: 0 skis, 1 board. var: which outfit
    bool     live;
};
// How long he is down for: gear still leaving, then he lies there, and only
// then does he say something.
static const uint32_t CRASH_TUMBLE = 420, CRASH_HOLD = 1500;
// The chase. How it ends is rolled ONCE when the yeti sets off, and his speed
// follows from it, so one who is going to lose is visibly slower the whole way.
enum : uint8_t { END_GIVEUP, END_WINDED, END_TRIP, END_BEATEN, END_EAT };
enum : uint8_t { CHASE_NONE, CHASE_RUN, CHASE_RESOLVE, CHASE_LEAVE };
enum class YPose : uint8_t { RUN, EAT, WINDED, DOWN, RECOIL };
// Everything anybody says, one after another, and where each lot starts. Short:
// much past fourteen characters is not readable at a glance.
static const char SAYS[] = "oof\0ow.\0*crunch*\0I'm fine\0worth it\0my skis\0send it\0did you see\0"
    "can't catch me\0too slow!\0nice legs\0later, furball\0eat my powder\0still hungry?\0" "GRAAAH\0COME HERE\0MINE\0RRRAAA\0HUNGRY\0STOP RUNNING\0"
    "worth a try\0...fine\0" "*wheeze*\0one sec\0" "BONK\0not today\0" "hm.\0let me see\0checks out\0no lift pass\0" "hi.\0sir?\0I'm mostly bone\0we can talk\0"
    "yep\0five stars\0mm\0worth the run\0" "oh COME on\0not the face\0tell my dog\0bye\0" "OOF\0HA\0ow\0urk";
enum : uint8_t { SAY_CRASH = 0, SAY_SKI = 8, SAY_YETI = 14, SAY_GIVEUP = 20, SAY_WINDED = 22, SAY_BEATEN = 24, SAY_LOOK_Y = 26, SAY_LOOK_S = 30, SAY_BITE_Y = 34, SAY_BITE_S = 38, SAY_OOF = 42, SAY_HA, SAY_OW, SAY_URK };

// The hill takes its turn in the background arena (see bgState) and starts
// over with it: where it has got to, the weather, and who is on it.
namespace bgst_snow {
struct State {
    uint32_t s = 0;                 // how far the hill has gone by, in pixels
    int32_t  sAcc = 0;
    uint32_t beat = 0;              // when it last moved: everything slow keeps this time
    uint32_t igloo = 0, lodge = 0;  // where they stand, each on its own plane
    int32_t  wx = 0, wxTo = 0;      // the weather, 0 clear .. 256 white, x 256
    uint32_t bankAt = 0, trackAt = 0, wxNextAt = 0, lastMs = 0, dawnAt = 0;
    uint32_t dumpAt = 0, dump = 0;  // the tree that let go of its snow, and when
    uint32_t fall[3] = {};          // how far each depth of snow has fallen
    int32_t  fAcc[3] = {}, drift[3] = {}, blow = 0;
    Rider    rid[RIDER_N] = {};
    // The eat keeps its own time: its pose outlives its state by 400 ms.
    uint32_t cAt = 0, cNext = 0, eatAt = 0, sayNextAt = 0, birdAt = 0, til[2] = {};
    int32_t  yX = 0, dogX = 0, hareX = 0;
    int16_t  birdX = 0, birdY = 0;
    int8_t   tgt = -1;              // the rider the yeti has picked, or -1
    uint8_t  st = CHASE_NONE, end = END_GIVEUP, said[2] = {};      // the yeti's line and the skier's
    uint8_t  bank = 0;              // snow lying, 0..255
    bool     init = false;
    uint8_t  dens[3][32] = {};      // how hard it was snowing when each row of flakes set out
    uint8_t  track[128] = {};       // ski tracks, eight pixels each, filling in again
};
}  // namespace bgst_snow

// A small speech bubble with a tail, above whoever said it, in the pets' face.
static void snowSay(TFT_eSPI& t, int x, int topY, const char* txt) {
    const uint8_t callerFont = t.textfont;
    petFontOn(t);
    while (t.textWidth(txt) + 6 > t.width() - 2 && petFontSmaller(t)) {}
    const int bw = t.textWidth(txt) + 6, bh = t.fontHeight() + 3;
    int bx = x - bw / 2;
    if (bx < 1) bx = 1;
    if (bx + bw > t.width() - 1) bx = t.width() - 1 - bw;
    kitSay(t, txt, bx, topY - bh - 4, bw, bh, x - 2, 3, (uint16_t)0xF77C, (uint16_t)0x1061, callerFont);
}

// THE EAT. The payoff, and it runs about one chase in six, so it has to
// be worth having waited for. It is an INSPECTION: he catches the rider, raises
// him to eye level, holds him there and looks at him, turns him over to check the
// other side, and only then eats him. The pause in the middle is the whole joke.
static const uint32_t EAT_GRAB  = 300;    // hoisted off his skis, kicking
static const uint32_t EAT_RAISE = 760;    // lifted to eye level
static const uint32_t EAT_LOOK  = 1320;   // held there. nothing moves.
static const uint32_t EAT_TURN  = 1720;   // rotated over to head-first
static const uint32_t EAT_CHOMP = 2140;   // in, and the jaw closes
static const uint32_t EAT_GULP  = 2440;   // gone; the gut swells
static const uint32_t EAT_PAT   = 2980;   // satisfied
static const uint32_t EAT_TOTAL = EAT_PAT;

// ---- sprites ---------------------------------------------------------

// A round-ended limb: two triangles and a cap at each end. The library's wide
// line blends every edge pixel, which nobody can see on a waving arm.
static void snowLimb(TFT_eSPI& t, int ax, int ay, int bx, int by, int wd, uint16_t c) {
    const int dx = bx - ax, dy = by - ay, r = wd / 2;
    const int len = isqrtInt((dx * dx + dy * dy) * 256);          // x 16
    if (len >= 16) {
        const int nx = -dy * wd * 8 / len, ny = dx * wd * 8 / len;
        fillTri(t, ax + nx, ay + ny, ax - nx, ay - ny, bx + nx, by + ny, c);
        fillTri(t, bx + nx, by + ny, bx - nx, by - ny, ax - nx, ay - ny, c);
        t.fillCircle(ax, ay, r, c);
    }
    t.fillCircle(bx, by, r, c);
}

// holding: put the arms in the reaching pose regardless of what the
// face is doing. The inspection needs his hands out in front while his
// mouth is still SHUT -- the jaw only opens once he has decided -- and
// the arm branch used to key entirely off the pose, so there was no way
// to have one without the other.
static void snowYeti(TFT_eSPI& t, int x, int y, uint32_t now, YPose pose, int bulge = 0,
                     bool holding = false, int holdDX = 0, int holdDY = 0,
                     const YetiRig* rig = nullptr) {
    // Mid grey, not off-white. At (201,206,214) he quantised to
    // (219,219,255) -- within one palette step of the snow he stands on,
    // so his whole body vanished and he read as a floating head. The
    // reference sprite is plainly grey against white for the same reason.
    const uint16_t fur = (uint16_t)0x94D5, furHi = (uint16_t)0xCE9B;
    const uint16_t furS = (uint16_t)0x6350, mane = (uint16_t)0x7BF1;
    const uint16_t head = (uint16_t)0x31A7,   limb = (uint16_t)0x2987;
    const uint16_t eye = (uint16_t)0xF922,   tooth = (uint16_t)0xFE83;
    const uint16_t claw = (uint16_t)0xEF7E;

    if (pose == YPose::DOWN) {
        // Face down in the snow, legs still going. The funniest of the
        // five and the cheapest -- it is the same parts, on their side.
        const int kick = kitSway(turnOf(now, 90.0f), 4);
        t.fillRect(x - 18, y - 12, 34, 10, fur);
        t.fillRect(x - 18, y - 12, 34, 3,  furHi);
        t.fillRect(x + 14, y - 14, 14, 9,  head);
        t.fillRect(x + 12, y - 16, 6, 4,   mane);
        t.fillRect(x - 24, y - 10, 8, 4,   limb);
        t.fillRect(x - 22, y - 20 + kick, 4, 10, limb);
        t.fillRect(x - 14, y - 22 - kick, 4, 11, limb);
        t.fillRect(x + 18, y - 6, 6, 3, tooth);
        return;
    }
    // A rig (the pet's dances) brings its own everything: no bob, its own
    // lean and hips, a hop, and a crouch that lowers the body while the
    // feet stay planted -- B is the body line, Bf the feet.
    const bool worn = pose == YPose::WINDED;
    const int bob = rig ? 0 : kitSway(turnOf(now, worn ? 260.0f : 90.0f), worn ? 5 : 3) / 2;
    const int cr = rig ? rig->crouch : 0;
    const int Bf = y - bob - (rig ? rig->hop : 0);
    const int B = Bf + cr;
    if (rig) bulge = rig->bulge;
    const int lean = rig ? rig->lean : ((pose == YPose::WINDED) ? 4 : ((pose == YPose::RECOIL) ? -6 : 0));
    // The legs were detached, twice over. The body's six rows start at
    // B-38 and are 22 tall, so the belly ends at B-16 -- and the legs
    // started at B-13, leaving three pixels of night between his hips
    // and his torso. Worse, `lean` moved the body and not the legs, so
    // WINDED and RECOIL slid the whole torso six pixels off them.
    //
    // Legs now start at B-17, one pixel INTO the bottom body row so
    // there is no seam at any bob offset, and they carry half the lean:
    // his hips move with him, just less than his shoulders do.
    const int hip = rig ? rig->hip : lean / 2;
    // A gait, in opposition. Free -- it moves rectangles that were being
    // drawn anyway -- and a running character with rigid legs was the
    // other half of why he read as a cardboard cutout.
    const int gait = (!rig && pose == YPose::RUN) ? kitSway(turnOf(now, 90.0f), 4) : 0;
    t.fillRect(x - 8 + hip, B - 17, 4, 15 - cr, limb);
    t.fillRect(x + 4 + hip, B - 17, 4, 15 - cr, limb);
    // Feet swing fore and aft, and the trailing one lifts off the snow.
    t.fillRect(x - 12 + hip + gait, Bf - 3 - ((gait > 2) ? 1 : 0) - (rig ? rig->lLift : 0), 8, 3, limb);
    t.fillRect(x +  4 + hip - gait, Bf - 3 - ((gait < -2) ? 1 : 0) - (rig ? rig->rLift : 0), 8, 3, limb);
    // The torso, drawn once the arm that goes behind him (a rig's) is down.
    auto drawBody = [&]() {
        static const int8_t  gw[6] = { 8, 10, 11, 11, 10, 8 };
        static const uint8_t gh[6] = { 3, 3, 4, 5, 4, 3 };
        int yy = B - 38;
        for (int i = 0; i < 6; i++) {
            const int extra = (bulge && i >= 1 && i <= 4) ? bulge : 0;
            t.fillRect(x - gw[i] - extra + lean, yy, (gw[i] + extra) * 2, gh[i], fur);
            yy += gh[i];
        }
        t.fillRect(x - 11 + lean, B - 33, 3, 14, furS);
        t.fillRect(x + 6 + lean,  B - 35, 4, 12, furHi);
    };
    // ---- arms: shoulder, elbow, hand ---------------------------------
    // What was here before was two dark bars floating beside him. The arm
    // rect ran y B-40..B-28 at x-20..x-16, while the torso's widest row
    // only reaches x-11 -- a five to six pixel channel of background down
    // the whole arm, with the top two rows above the torso entirely,
    // since the body does not start until B-38. Against white snow, with
    // the arms in near-black limb and the body in pale fur, they read as
    // two objects rather than as one animal.
    //
    // The joint is now at x +/- 7, B-34, which is INSIDE the second body
    // row (that one runs -10..10 across B-35..B-32), and the upper arm is
    // drawn in FUR rather than limb, so it emerges from the creature
    // instead of being bolted to the side of it. Only the forearm goes
    // dark. The colour change does as much work here as the geometry.
    const int jy = B - 34;
    auto arm = [&](int sd) {
        int ex, ey, hx, hy;
        if (rig) {
            // Straight from the rig: whatever the dance says this frame.
            const int8_t* a = rig->arms[sd < 0 ? 0 : 1];
            ex = a[0]; ey = a[1]; hx = a[2]; hy = a[3];
        } else if (holding || pose == YPose::EAT || pose == YPose::RECOIL) {
            // Reaching. Held rather than cycling -- this is a gesture with
            // a victim on the end of it, not a loop. holdDX/holdDY let the
            // eat sequence walk the hands from the snow up to eye level
            // and back in to the mouth.
            ex = sd * 13;          ey = -46 + holdDY / 2;
            hx = sd * 11 + 4 + holdDX; hy = -56 + holdDY;
        } else if (pose == YPose::WINDED) {
            // Hands down on his knees, barely moving.
            ex = sd * 13; ey = -30;
            hx = sd * 11; hy = -22 + kitSway(turnOf(now, 260.0f), 3) / 2;
        } else {
            // TUBE MAN. The whole arm ripples: the elbow leads and the
            // hand follows about a quarter cycle behind it. That LAG is
            // the entire reason it reads as loose rather than as merely
            // fast -- an arm whose parts all move in phase is a rigid arm
            // being waved, which is what the old swing looked like.
            //
            // The two sides run on opposite phases so he is never
            // symmetrical, which is the other half of it.
            const uint16_t ph = (uint16_t)(turnOf(now, 294.0f) + sd * 20861), pl = (uint16_t)(ph - 15646);
            ex = sd * (15 + kitSway(ph, 6));  ey = -42 + kitSway(ph, 7);
            hx = sd * (17 + kitSway(pl, 10)); hy = -55 + kitSway(pl, 9);
        }
        const int sx  = x + sd * 7 + lean, sy = jy;
        const int aex = x + ex + lean,     aey = B + ey;
        const int ahx = x + hx + lean,     ahy = B + hy;
        // Upper arm: fur, with a shaded core down the middle so it has
        // the same two-tone the rest of him does.
        snowLimb(t, sx, sy, aex, aey, 7, fur);
        snowLimb(t, sx, sy, aex, aey, 4, furS);
        // Forearm, dark, and a patch over the elbow so the corner between
        // the two segments does not notch.
        snowLimb(t, aex, aey, ahx, ahy, 5, limb);
        t.fillRect(aex - 3, aey - 3, 6, 6, fur);
        t.fillRect(ahx - 3, ahy - 2, 7, 5, limb);
        for (int c = 0; c < 3; c++) {
            const int e = (c == 1) ? 1 : 0;
            t.fillRect(ahx - 4 + c * 3, ahy + 3 - e, 2, 4 + e, claw);
        }
    };
    const int behind = rig ? rig->behind : 0;
    if (behind) arm(behind);
    drawBody();
    for (int sd = -1; sd <= 1; sd += 2) if (sd != behind) arm(sd);
    // The head can click a pixel off the body (a rig's headShift); eyes can
    // go dark for a blink; the mouth opens as wide as the rig says.
    const int hl = lean + (rig ? rig->headShift : 0);
    t.fillRect(x - 11 + hl, B - 52, 22, 4, mane);
    t.fillRect(x - 13 + hl, B - 50, 3, 7, mane);
    t.fillRect(x + 10 + hl, B - 50, 3, 7, mane);
    t.fillRect(x - 10 + hl, B - 49, 20, 13, head);
    if (!rig || !rig->eyesOff) {
        t.fillRect(x - 7 + hl, B - 45, 6, 4, eye);
        t.fillRect(x + 1 + hl, B - 45, 6, 4, eye);
        t.fillRect(x - 7 + hl, B - 46, 3, 2, eye);
        t.fillRect(x + 4 + hl, B - 46, 3, 2, eye);
    }
    const int th = rig ? rig->mouth : ((pose == YPose::EAT) ? 7 : ((pose == YPose::WINDED) ? 6 : 4));
    t.fillRect(x - 7 + hl, B - 40, 14, th, tooth);
    for (int i = 0; i < 4; i++) t.fillRect(x - 4 + i * 3 + hl, B - 40, 1, th, head);
    if (!rig && pose == YPose::EAT) t.fillRect(x - 7 + hl, B - 40 + th / 2, 14, 1, head);
}

// He is not only the hill's any more: the pet draws him too. Two of his five
// poses are all a visit needs -- the gait he chases with, and standing about.
void drawYeti(TFT_eSPI& t, int x, int baseY, uint32_t now, YetiPose pose) {
    YPose p = YPose::WINDED;
    switch (pose) {
    case YetiPose::WALK:   p = YPose::RUN;    break;
    case YetiPose::NAP:    p = YPose::DOWN;   break;
    case YetiPose::FLINCH: p = YPose::RECOIL; break;
    case YetiPose::STAND:  break;
    }
    snowYeti(t, x, baseY, now, p);
}

void drawYetiRig(TFT_eSPI& t, int x, int baseY, uint32_t now, const YetiRig& r) {
    snowYeti(t, x, baseY, now, YPose::WINDED, 0, false, 0, 0, &r);
}

// Anything the background needs drawn ON TOP of the mascot. Called by
// ui_clear after Squachy and the idle-event flourishes, before the title
// bar (which owns its own row and repaints it whole).
//
// Only the werewolf's bubble uses this so far. It is here rather than in
// drawFire because drawFire runs first by definition -- it is the
// background -- and a speech bubble is the one thing in a scene that
// cannot afford to be half-covered. Everything else the fire draws is
// happy to be occluded by the mascot; text is not.
void drawBackgroundOverlay(TFT_eSPI& t, uint32_t now) {
    // Stale guard, same shape as the moon's: a background switch does
    // not clear these, so an old position must not paint a ghost.
    if (s_wolfSayY < 0 || (now - s_wolfSayAt) > 250u) return;
    const int w = s_wolfSayW;
    const int yStart = s_wolfSayTop;
        auto wolfBubble = [&](const char* txt, int by, uint8_t dim, bool big) {
            // The howl is the 6x8 font doubled everywhere; the lines are the pets' face.
            const uint8_t callerFont = t.textfont;
            if (big) { t.setTextFont(1); t.setTextSize(2); } else petFontOn(t);
            const int bw = t.textWidth(txt) + (big ? 11 : 7), bh = t.fontHeight() + (big ? 4 : 3);
            kitSay(t, txt, w - 2 - bw < 1 ? 1 : w - 2 - bw, by < yStart + 1 ? yStart + 1 : by, bw, bh, s_wolfSayX - 3, 4,
                   blend(BG, (uint16_t)0xEF5B, dim), blend(BG, (uint16_t)0x1061, dim), callerFont);
        };
        // One echo behind the note, drawn first so the loud one sits in front of it.
        if (s_wolfSayKind == 2 && s_wolfHowlK > 0.20f) wolfBubble("awooo...", s_wolfSayY - 22, 110, false);
        if (s_wolfSayKind) wolfBubble(s_wolfSayKind == 1 ? "Don't Be a SKID!" : "AWOOOO!", s_wolfSayY, 255, s_wolfSayKind == 2);
}

#include "snow_hill.h"

#include "bg_gibson.h"

#include "bg_synthwave.h"

void drawGlitchText(TFT_eSPI& t, int y, const char* text,
                    uint16_t color, uint32_t now) {
    int8_t jitter = (int8_t)((now / 150) % 3) - 1;  // -1, 0, +1
    int w = t.width();
    t.setTextSize(1);
    t.setTextColor(color, BG);
    int tw = t.textWidth(text);
    t.setCursor((w - tw) / 2 + jitter * 2, y);
    t.print(text);
}

void drawTransitionSlide(FastSprite& f, uint32_t elapsedMs, uint32_t totalMs, bool fromLeft) {
    // The buffer being drawn, not getPointer(): that is always the sprite's
    // first one, and the boards that push in the background swap two. Every
    // other frame of the slide moved the picture already on its way out and
    // left the new one where it was. The emulator has no buf().
    uint8_t* p = (uint8_t*)f.getPointer();
    if (p && f.buf()) p = f.buf();
    if (!p || elapsedMs >= totalMs) return;
    // Fast at first and settling: a square curve, over a third of the panel.
#if defined(ESP_PLATFORM)
    const int px = f.getColorDepth() / 8;
#else
    const int px = 2;                 // the emulator keeps two bytes a pixel at any depth
#endif
    const int w = f.width(), h = f.height();
    const uint32_t left = totalMs - elapsedMs;
    const int dx = (int)((uint32_t)(w / 3) * left / totalMs * left / totalMs);
    if (dx <= 0 || px < 1) return;
    for (int y = 0; y < h; y++, p += w * px) {
        if (fromLeft) { memmove(p, p + dx * px, (w - dx) * px); memset(p + (w - dx) * px, 0, dx * px); }
        else          { memmove(p + dx * px, p, (w - dx) * px); memset(p, 0, dx * px); }
    }
}

void drawTransitionGlitch(TFT_eSPI& t, uint32_t elapsedMs, uint32_t totalMs) {
    if (elapsedMs >= totalMs) return;
    int w = t.width();
    int h = t.height();
    float fade = 1.0f - (float)elapsedMs / (float)totalMs;
    int bands = 2 + (int)(fade * 5);

    // One row of pixels, in the shared draw scratch: the glitch is a
    // whole-screen pass of its own, nothing else draws while it runs.
    static const char tag = 0;
    static const int MAX_W = 400;
    static_assert(MAX_W * sizeof(uint16_t) <= SCRATCH_BYTES, "a glitch row fits the scratch");
    uint16_t* rowBuf = (uint16_t*)scratchClaim(&tag);
    int useW = (w < MAX_W) ? w : MAX_W;

    for (int i = 0; i < bands; i++) {
        int maxY = (h > 3) ? h - 3 : 1;
        int by   = random(0, maxY);
        int bh   = 1 + random(0, 2);
        int xoff = random(-10, 11);
        if (xoff == 0) xoff = 4;
        for (int row = 0; row < bh && (by + row) < h; row++) {
            int y = by + row;
            for (int x = 0; x < useW; x++) rowBuf[x] = t.readPixel(x, y);
            for (int x = 0; x < useW; x++) {
                int sx = x - xoff;
                if (sx < 0) sx = 0;
                if (sx >= useW) sx = useW - 1;
                t.drawPixel(x, y, rowBuf[sx]);
            }
        }
    }
    if (random(0, 3) == 0) {
        t.drawFastHLine(0, random(0, h), w, blend(BG, WHITE, (uint16_t)(fade * 200)));
    }
}

void drawSignalRadar(TFT_eSPI& t, int cx, int cy, int r, uint32_t now,
                     int8_t rssi, float bearingRad) {
    t.drawCircle(cx, cy, r,           blend(BG, CYAN, 90));
    t.drawCircle(cx, cy, r * 2 / 3,   blend(BG, CYAN, 60));
    t.drawCircle(cx, cy, r / 3,       blend(BG, CYAN, 40));
    t.drawFastHLine(cx - r, cy, 2 * r, blend(BG, CYAN, 30));
    t.drawFastVLine(cx, cy - r, 2 * r, blend(BG, CYAN, 30));

    // Continuously rotating sweep line.
    float sweep = (float)(now % 2000) / 2000.0f * 6.2831853f;
    int sx = cx + (int)(sinf(sweep) * r);
    int sy = cy - (int)(cosf(sweep) * r);
    t.drawLine(cx, cy, sx, sy, blend(BG, GREEN, 200));

    // Blip: stronger signal (less negative rssi) sits closer to center.
    float sigT = (float)(rssi + 90) / 60.0f;   // -90dBm..-30dBm -> 0..1
    if (sigT < 0.0f) sigT = 0.0f;
    if (sigT > 1.0f) sigT = 1.0f;
    float blipR = r * (1.0f - sigT * 0.85f);
    int bx = cx + (int)(sinf(bearingRad) * blipR);
    int by = cy - (int)(cosf(bearingRad) * blipR);
    uint16_t blipCol = (sigT > 0.66f) ? RED : (sigT > 0.33f ? AMBER : GREEN);
    t.fillCircle(bx, by, 3, blipCol);
    t.drawCircle(bx, by, 5, blend(BG, blipCol, 120));

    t.drawCircle(cx, cy, r, VAPOR_PINK);
}

static const BangersFont::Glyph* bangersFind(char c, BangersSize size) {
    const BangersFont::Glyph* table = size == BangersSize::LG ? BangersFont::LG_GLYPHS
                                    : size == BangersSize::SM ? BangersFont::SM_GLYPHS : BangersFont::MD_GLYPHS;
    uint8_t count = size == BangersSize::LG ? BangersFont::LG_GLYPH_COUNT
                  : size == BangersSize::SM ? BangersFont::SM_GLYPH_COUNT : BangersFont::MD_GLYPH_COUNT;
    for (uint8_t i = 0; i < count; i++) {
        if (table[i].ch == c) return &table[i];
    }
    return nullptr;
}

// Where the ink of s actually lands, relative to the point drawBangersText is
// given: for centring text by its letters, not by its advance box.
void bangersInkBox(const char* s, BangersSize size, int& x0, int& y0, int& x1, int& y1) {
    int cx = 0; x0 = y0 = 1 << 14; x1 = y1 = -(1 << 14);
    for (const char* p = s; *p; p++) {
        const BangersFont::Glyph* g = bangersFind(*p, size);
        if (!g) continue;
        if (g->w && g->h) {
            if (cx + g->xoff < x0) x0 = cx + g->xoff;
            if (cx + g->xoff + g->w > x1) x1 = cx + g->xoff + g->w;
            if (g->yoff < y0) y0 = g->yoff;
            if (g->yoff + g->h > y1) y1 = g->yoff + g->h;
        }
        cx += g->advance;
    }
    if (x1 < x0) { x0 = y0 = x1 = y1 = 0; }
}

int bangersTextWidth(const char* s, BangersSize size) {
    int w = 0;
    for (const char* p = s; *p; p++) {
        const BangersFont::Glyph* g = bangersFind(*p, size);
        if (g) w += g->advance;
    }
    return w;
}

// Random brief "signal corruption" glitch on Bangers headline text --
// a whole-text x-jitter plus scattered horizontal scanline dropouts,
// refreshed every ~40ms during a short burst that fires every 5-10s.
// Deterministic from `now` (a cheap multiplicative hash, not repeated
// random() calls) rather than rolling fresh dice per row: several
// callers redraw the same string many times per frame at tiny offsets
// to backfill a solid-color outline behind the real fill color (see
// ui_alert.cpp/ui_watchalert.cpp) -- if each of those passes rolled
// its own random jitter they'd all land differently and the outline
// would smear apart from the fill instead of tearing together like
// one corrupted signal.
static uint32_t s_glitchNextAt   = 0;
static uint32_t s_glitchUntil    = 0;
static uint8_t  s_glitchLevel    = 1;   // 0..4, see triggerGlitchBurst()'s comment

// Per-level tuning -- index is the clamped 0..4 intensity. Deliberately
// NOT a smooth curve: level 3 is where a full-screen tear (see
// drawGlitchStatic()) joins in on top of everything else, so levels 3
// and 4 jump harder than the 0->1->2 ramp does.
static const uint32_t BURST_MS_BY_LEVEL[]    = { 150, 200, 260, 320, 420 };
static const int      SPECKLE_N_BY_LEVEL[]   = {  60, 110, 170, 240, 320 };
static const int      JITTER_MAX_BY_LEVEL[]  = {   1,   2,   3,   4,   5 };
static const int      DROPOUT_MOD_BY_LEVEL[] = {  10,   6,   4,   3,   2 };  // 1-in-N rows drop

static uint32_t glitchHash(uint32_t x) {
    x *= 2654435761u;
    x ^= x >> 15;
    return x;
}

// Advances the shared burst timer and reports whether `now` falls
// inside one. Safe to call more than once for the same `now` (e.g.
// once from drawGlitchStatic() and again from several drawBangersText()
// calls within one frame) -- once the first call arms a burst,
// `now < s_glitchUntil` makes every later call in that same instant
// see it's already armed instead of re-rolling.
static bool updateGlitchState(uint32_t now) {
    if (s_glitchNextAt == 0) s_glitchNextAt = now + (uint32_t)random(5000, 10001);
    if (due(now, s_glitchNextAt) && due(now, s_glitchUntil)) {
        // Ambient, nobody-asked-for-it bursts always stay mild (level
        // 1) so idle screens read as consistent flavor, not a ramping
        // spectacle -- only an explicit triggerGlitchBurst() call asks
        // for something louder.
        s_glitchLevel  = 1;
        s_glitchUntil  = now + BURST_MS_BY_LEVEL[s_glitchLevel];
        s_glitchNextAt = s_glitchUntil + (uint32_t)random(5000, 10001);
    }
    return pending(now, s_glitchUntil);
}

bool glitchActive() {
    return updateGlitchState(millis());
}

void triggerGlitchBurst(uint8_t intensity) {
    if (Settings::serious()) return;
    if (intensity > 4) intensity = 4;
    uint32_t now = millis();
    s_glitchLevel  = intensity;
    s_glitchUntil  = now + BURST_MS_BY_LEVEL[intensity];
    s_glitchNextAt = s_glitchUntil + (uint32_t)random(5000, 10001);
}

// Real per-frame TV-static snow, not the deterministic per-bucket
// jitter drawBangersText() uses -- this has no multi-pass outline to
// stay in sync with, so a fresh random() scatter every call (i.e.
// every frame it's active) gives the authentic flickering-snow look
// instead of a held static pattern.
void drawGlitchStatic(TFT_eSPI& t, int x0, int y0, int x1, int y1) {
    if (!glitchActive()) return;
    int rw = x1 - x0, rh = y1 - y0;
    if (rw <= 0 || rh <= 0) return;
    static const uint16_t SPECKLE_COLORS[] = {
        WHITE, CYAN, VAPOR_PINK, VAPOR_PURPLE, VAPOR_BLUE, PURPLE,
    };
    int speckleN = SPECKLE_N_BY_LEVEL[s_glitchLevel];
    for (int i = 0; i < speckleN; i++) {
        int sx = x0 + random(0, rw);
        int sy = y0 + random(0, rh);
        uint16_t col = SPECKLE_COLORS[random(0, 6)];
        if (random(0, 3) == 0) t.drawFastHLine(sx, sy, 2, col);
        else                   t.drawPixel(sx, sy, col);
    }
    // The big payoff at the top two levels -- a genuine pixel-shifted
    // screen tear layered on top of the speckle/text glitch already
    // drawn this frame, reusing the same tear drawTransitionGlitch()
    // already does for screen-change transitions (fade=1.0 at level 4,
    // a smaller half-strength tear at level 3) rather than a second
    // bespoke tear implementation.
    if (s_glitchLevel >= 3) {
        drawTransitionGlitch(t, (s_glitchLevel >= 4) ? 0 : 50, 100);
    }
}

// One actual render pass -- shared by the real draw and the ghost copy
// below so both respect the exact same per-row dropout decisions
// (same bucket/row inputs) and tear together instead of independently.
static void drawBangersPass(TFT_eSPI& t, const char* s, int x, int y, uint16_t color,
                             BangersSize size, bool glitching, uint32_t bucket, uint8_t level) {
    int cursorX = x;
    int dropoutMod = DROPOUT_MOD_BY_LEVEL[level];
    for (const char* p = s; *p; p++) {
        const BangersFont::Glyph* g = bangersFind(*p, size);
        if (!g) continue;
        if (g->bitmap) {
            int rowBytes = (g->w + 7) / 8;
            for (int row = 0; row < g->h; row++) {
                // Same dropout decision for a given (bucket, row) no
                // matter which glyph or which pass is drawing it, so a
                // dropped scanline tears across the whole word at once
                // instead of a random per-letter speckle.
                if (glitching && (glitchHash(bucket * 131u + row) % dropoutMod) == 0) continue;
                const uint8_t* rowPtr = g->bitmap + row * rowBytes;
                int runStart = -1;
                for (int col = 0; col <= g->w; col++) {
                    bool bit = false;
                    if (col < g->w) {
                        uint8_t byte = rowPtr[col / 8];
                        bit = (byte >> (7 - (col % 8))) & 1;
                    }
                    if (bit && runStart < 0) runStart = col;
                    if (!bit && runStart >= 0) {
                        t.drawFastHLine(cursorX + g->xoff + runStart, y + g->yoff + row, col - runStart, color);
                        runStart = -1;
                    }
                }
            }
        }
        cursorX += g->advance;
    }
}

int bangersGlyphAdvance(char c) {
    const BangersFont::Glyph* g = bangersFind(c, BangersSize::LG);
    return g ? g->advance : 0;
}

int bangersGlyphInkLeft(char c) {
    const BangersFont::Glyph* g = bangersFind(c, BangersSize::LG);
    if (!g || !g->bitmap) return 0;
    // The first column with any ink in it, plus the glyph's own offset.
    const int rowBytes = (g->w + 7) / 8;
    for (int col = 0; col < g->w; col++)
        for (int row = 0; row < g->h; row++)
            if ((g->bitmap[row * rowBytes + col / 8] >> (7 - (col % 8))) & 1) return g->xoff + col;
    return g->xoff;
}

void bangersDigitInk(int& top, int& height) {
    int lo = 1000, hi = -1000;
    for (char c = '0'; c <= '9'; c++) {
        const BangersFont::Glyph* g = bangersFind(c, BangersSize::LG);
        if (!g) continue;
        if (g->yoff < lo) lo = g->yoff;
        if (g->yoff + g->h > hi) hi = g->yoff + g->h;
    }
    top = lo < hi ? lo : 0;
    height = lo < hi ? hi - lo : 1;
}

void drawBangersGlyphScaled(TFT_eSPI& t, int x, int yTop, char c, uint16_t color, float scale,
                            int outline, uint16_t outlineColor) {
    const BangersFont::Glyph* g = bangersFind(c, BangersSize::LG);
    if (!g || !g->bitmap || !g->w || g->w > 30 || scale <= 0.0f) return;
    const int rowBytes = (g->w + 7) / 8;
    // A source row as bits: column c at bit 30 - c, so column -1 and those past
    // the right edge read as blank. The face's widest letter is 26.
    auto rowAt = [&](int row) -> uint32_t {
        if (row < 0 || row >= g->h) return 0;
        uint32_t v = 0;
        for (int i = 0; i < rowBytes; i++) v |= (uint32_t)g->bitmap[row * rowBytes + i] << (24 - 8 * i);
        return (v >> (32 - g->w)) << (31 - g->w);
    };
    const int dw = (int)((float)g->w * scale + 0.5f), dh = (int)((float)g->h * scale + 0.5f);
    const int ox = x + (int)lroundf((float)g->xoff * scale);
    const int oy = yTop + (int)lroundf((float)g->yoff * scale);
    // How far one pixel goes in the source, in 65536ths, and where the first one
    // lands: whole numbers from here on. The C5 has no hardware for the other
    // kind, and there this was a fifth of an alert's frame.
    const int32_t inv = (int32_t)(65536.0f / scale + 0.5f), first = inv / 2 - 32768;
    // The ink as runs, a few per row, kept only when an outline wants them:
    // a clock digit is two or three runs a row, and 120 rows of four is under
    // a kilobyte of stack for as long as this call lasts.
    const int RUN_ROWS = 120, RUNS = 4;
    struct Row { uint8_t n; uint8_t s[RUNS], e[RUNS]; };
    const bool keep = outline > 0 && dh <= RUN_ROWS && dw < 255;
    Row rows[RUN_ROWS];
    auto emit = [&](int dy, int from, int to) {
        if (!keep) { t.drawFastHLine(ox + from, oy + dy, to - from, color); return; }
        Row& r = rows[dy];
        if (r.n < RUNS) { r.s[r.n] = (uint8_t)from; r.e[r.n] = (uint8_t)to; r.n++; }
        else            r.e[RUNS - 1] = (uint8_t)to;          // one more: fold it into the last
    };
    for (int dy = 0; dy < dh; dy++) {
        if (keep) rows[dy].n = 0;
        const int32_t sy = first + inv * dy, fy = (sy & 0xFFFF) >> 4;
        const int y0 = (int)(sy >> 16);
        const uint32_t top = rowAt(y0), bot = rowAt(y0 + 1);
        if (!(top | bot)) continue;
        int runStart = -1;
        int32_t sx = first;
        for (int dx = 0; dx <= dw; dx++, sx += inv) {
            bool on = false;
            if (dx < dw) {
                const int x0 = (int)(sx >> 16);
                const int a = (int)(top >> (29 - x0)) & 3, b = (int)(bot >> (29 - x0)) & 3;
                // Bilinear over the four source pixels, kept where it is at
                // least half ink: the edge lands between the source pixels
                // instead of on their grid, which is what keeps it smooth.
                // All four alike, which is most of them, needs no sum.
                if ((a & b) == 3) on = true;
                else if (a | b) {
                    const int32_t fx = (sx & 0xFFFF) >> 4;
                    on = (4096 - fy) * ((4096 - fx) * (a >> 1) + fx * (a & 1)) +
                         fy          * ((4096 - fx) * (b >> 1) + fx * (b & 1)) >= 4096 * 2048;
                }
            }
            if (on && runStart < 0) runStart = dx;
            if (!on && runStart >= 0) {
                emit(dy, runStart, dx);
                runStart = -1;
            }
        }
    }
    if (!keep) return;
    // The keyline: every run, widened by `outline` and repeated on the rows
    // `outline` above and below it -- a square brush, the same shape the
    // eight offset copies used to make -- then the ink over it.
    for (int dy = 0; dy < dh; dy++)
        for (int k = 0; k < rows[dy].n; k++)
            for (int oyy = -outline; oyy <= outline; oyy++)
                t.drawFastHLine(ox + rows[dy].s[k] - outline, oy + dy + oyy,
                                rows[dy].e[k] - rows[dy].s[k] + 2 * outline, outlineColor);
    for (int dy = 0; dy < dh; dy++)
        for (int k = 0; k < rows[dy].n; k++)
            t.drawFastHLine(ox + rows[dy].s[k], oy + dy, rows[dy].e[k] - rows[dy].s[k], color);
}

// ---- the desk clock's backdrops --------------------------------------------
// A cheap integer hash, so a column or a flake can have its own speed and
// start without anything being stored.
static uint32_t bdHash(uint32_t v) {
    v ^= v >> 16; v *= 0x7feb352dU; v ^= v >> 15; v *= 0x846ca68bU; v ^= v >> 16;
    return v;
}

// The clock fire's heat, one byte per 4 px cell, bottom row seeded.
static uint8_t* s_cfHeat = nullptr;
static int      s_cfCols = 0, s_cfRows = 0;
static uint32_t s_cfStep = 0;

void releaseClockBackdrop() {
    free(s_cfHeat);
    s_cfHeat = nullptr;
    s_cfCols = s_cfRows = 0;
}

void drawClockBackdrop(TFT_eSPI& t, uint32_t now, int x, int y, int w, int h, uint8_t kind) {
    if (kind != 4 && s_cfHeat) releaseClockBackdrop();
    if (kind == 0 || w <= 0 || h <= 0) return;
    // Clipped, with coordinates left absolute: nothing drawn here can reach
    // past the plate, whatever it is doing at the edges.
    //
    // setViewport() REPLACES, it does not nest, and with vpDatum false it puts
    // the datum back to zero. On the 3.5" the caller has a band viewport set
    // with a datum of (0, -halfH) for the second pass, so replacing it blind
    // made this backdrop draw at raw panel rows -- and the second band came
    // out as a copy of the first, one on top of the other. Carry the datum in
    // by hand instead: adding it to x and y puts this function's absolute
    // coordinates into the sprite's own space, which is what the replacement
    // viewport clips in, and the outer viewport goes back on the way out.
    // Everywhere else the datum is zero and none of this moves anything.
    const int32_t vx = t.getViewportX(),     vy = t.getViewportY();
    const int32_t vw = t.getViewportWidth(), vh = t.getViewportHeight();
    const bool    vd = t.getViewportDatum();
    x += vx; y += vy;
    t.setViewport(x, y, w, h, false);
    if (kind == 1) {
        // Digital rain: the same glyphs and the same depth colours as the
        // background, dimmed so the time stays the brightest thing.
        static const char GL[] = "01ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*<>{}[]/\\|+=~SASQUACH";
        static const uint16_t HUE[3] = { VAPOR_PURPLE, CYAN, GREEN };
        const int COL = 6, ROW = 8, TRAIL = 7;
        t.setTextSize(1);
        for (int c = 0; c * COL < w; c++) {
            const uint32_t hsh = bdHash((uint32_t)c * 2654435761U + 17U);
            const uint32_t speed = 28 + hsh % 40;                   // px per second
            const int span = h + TRAIL * ROW / 2;
            const int head = (int)(((now / 1000U) * speed + (now % 1000U) * speed / 1000U + (hsh >> 8)) % (uint32_t)span);
            const uint16_t hue = HUE[(hsh >> 5) % 3];
            for (int k = 0; k < TRAIL; k++) {
                const int gy = head - k * ROW;
                const int row = gy / ROW;
                if (gy < -ROW || gy > h) continue;
                const uint8_t fade = (uint8_t)(k == 0 ? 230 : 200 - k * 24);
                const uint16_t col = blend(BG, k == 0 ? WHITE : hue, fade);
                const char ch = GL[bdHash((uint32_t)(c * 131 + row * 7919) + (now / 220U)) % (sizeof(GL) - 1)];
                t.setTextColor(col);                 // one colour: drawn without a box
                t.drawChar((uint16_t)ch, x + c * COL, y + gy);
            }
        }
    } else if (kind == 2) {
        // Snow: three depths of flake, the far ones small, slow and faint.
        const int N = 48;
        for (int i = 0; i < N; i++) {
            const uint32_t hsh = bdHash((uint32_t)i * 40503U + 7U);
            const int layer = i % 3;
            const uint32_t speed = (uint32_t)(6 + layer * 7 + hsh % 5);     // px per second
            const int fy = (int)(((uint64_t)now * speed / 1000U + (hsh >> 4)) % (uint32_t)(h + 4)) - 2;
            const float sway = sinf((float)now / (900.0f + (float)(hsh % 700)) + (float)(hsh % 628) / 100.0f);
            const int fx = (int)((hsh >> 12) % (uint32_t)w) + (int)(sway * (1.5f + (float)layer));
            const uint16_t col = blend(BG, WHITE, (uint8_t)(120 + layer * 60));
            if (layer == 2) t.fillRect(x + fx, y + fy, 2, 2, col);
            else            t.drawPixel(x + fx, y + fy, col);
        }
    } else if (kind == 3) {
        // Flying toasters, on the background's own heading: in at the lower
        // left, gently up and off at the upper right, a quarter of a pixel up
        // for every pixel across. Sizes and speeds from the same ranges the
        // background uses, at its smaller end, so they are the same flock in
        // a smaller sky rather than a new drawing.
        const uint16_t chrome = (uint16_t)0xBDF2;
        struct Flyer { uint16_t speed, sc; bool toast; int8_t lift; };
        static const Flyer F[4] = {
            { 20, 159, false,  0 }, { 26, 141, true,  10 },
            { 17, 148, false, -8 }, { 23, 169, false, 16 },
        };
        const int lane = w + 70;                         // entry to exit, in pixels
        for (int i = 0; i < 4; i++) {
            const int along = (int)(((uint64_t)now * F[i].speed / 1000U + (uint32_t)(i * lane / 4)) % (uint32_t)lane);
            const int fx = x - 60 + along;
            const int bh = 34 * F[i].sc >> 8;
            const int fy = y + h - bh / 2 + F[i].lift - along / 4;
            KitPen pen(t);
            if (F[i].toast) drawToastAt(pen, fx, fy, now, false, F[i].sc, false);
            else            drawToasterAt(pen, fx, fy, now + (uint32_t)i * 170U, chrome, F[i].sc);
        }
    } else if (kind == 4) {
        // Fire: the classic -- a hot bottom row, every cell above it taking
        // the heat of a neighbour below, a little cooler and a little
        // sideways. Coarse 4 px cells, so the whole plate is under 2 KB.
        const int CELL = 4;
        const int cols = w / CELL + 1, rows = h / CELL + 2;
        if (!s_cfHeat || cols != s_cfCols || rows != s_cfRows) {
            releaseClockBackdrop();
            s_cfHeat = (uint8_t*)calloc((size_t)cols * (size_t)rows, 1);
            if (!s_cfHeat) { t.setViewport(vx, vy, vw, vh, vd); return; }
            s_cfCols = cols; s_cfRows = rows;
            s_cfStep = now;
        }
        const uint8_t HOT = 36;
        // The chip's own random numbers are slow to fetch, and this wants
        // hundreds a step: one is fetched, and the rest are shuffled from it.
        uint32_t seed = (uint32_t)random(1, 0x7FFFFFFF);
        const auto dice = [&seed]() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
        // A fixed 60 ms step, however fast the screen is drawn, so the flames
        // rise at the same speed on every board.
        // After a pause (Settings, an alert) it catches up at most three
        // steps, starting three steps back from now -- so the clock it keeps
        // lands exactly on `now`, and never runs ahead of it. Setting it TO
        // now before adding the steps left it 180 ms in the future, and the
        // next frame's subtraction wrapped round to three steps again, for
        // good: the flames ran at three times their speed.
        if ((int32_t)(now - s_cfStep) < 0) s_cfStep = now;
        int steps = (int)((now - s_cfStep) / 60U);
        if (steps > 3) { steps = 3; s_cfStep = now - 180U; }
        for (int n = 0; n < steps; n++) {
            s_cfStep += 60U;
            // The seed row flickers: mostly hot, with a few cold gaps that
            // travel up as the flame's tongues.
            for (int c = 0; c < cols; c++) {
                const uint32_t q = dice();
                s_cfHeat[(rows - 1) * cols + c] = (q & 7) == 0 ? (uint8_t)(10 + ((q >> 8 & 255) * 14 >> 8)) : HOT;
            }
            for (int r = 0; r < rows - 1; r++) {
                for (int c = 0; c < cols; c++) {
                    const uint32_t q = dice();
                    int sc = c - 1 + (int)((q & 255) * 3 >> 8);
                    if (sc < 0) sc = 0;
                    if (sc >= cols) sc = cols - 1;
                    const int below = s_cfHeat[(r + 1) * cols + sc];
                    // Cooling scaled to the plate's height, so a short plate
                    // still shows flame tips rather than a solid block.
                    // About three a row on average: flames reach a little over
                    // half way up, in tongues, instead of filling the plate.
                    const int cool = (int)((q >> 8 & 255) * 5 >> 8) + ((q >> 16 & 3) == 0 ? 2 : 0);
                    s_cfHeat[r * cols + c] = (uint8_t)(below > cool ? below - cool : 0);
                }
            }
        }
        // Heat to colour, dimmed: the time is the brightest thing here.
        // Every heat's colour once, then each row in runs of one colour.
        uint8_t ink[HOT + 1];
        for (int v = 0; v <= HOT; v++)
            ink[v] = v < 4  ? c8of(BG)
                   : v < 14 ? blend8(BG, (uint16_t)0x7860, (v - 3) * 23)
                   : v < 26 ? blend8((uint16_t)0x7860, (uint16_t)0xB220, (v - 14) * 21)
                            : blend8((uint16_t)0xB220, (uint16_t)0xCCA3, (v - 26) * 25);
        KitPen pen(t);
        for (int r = 0; r < rows; r++) {
            const uint8_t* const heat = s_cfHeat + r * cols;
            for (int c = 0; c < cols; ) {
                const uint8_t col = ink[heat[c]];
                int e = c + 1;
                while (e < cols && ink[heat[e]] == col) e++;
                if (col != ink[0]) pen.box(x + c * CELL, y + h - (rows - r) * CELL + CELL, (e - c) * CELL, CELL, col);
                c = e;
            }
        }
    } else if (kind == 5) {
        // Starfield: stars streaming out of the middle, slow and small near
        // it and bright, fast and trailing at the edges.
        const float cx = (float)x + (float)w * 0.5f, cy = (float)y + (float)h * 0.5f;
        const float reach = (float)w * 0.55f;
        const int N = 70;
        for (int i = 0; i < N; i++) {
            const uint32_t hsh = bdHash((uint32_t)i * 2246822519U + 3U);
            const float ang = (float)(hsh % 6283) / 1000.0f;
            const uint32_t life = 2600U + (hsh >> 16) % 1800U;
            const float p = (float)((now + (hsh >> 3)) % life) / (float)life;
            const float d = p * p * reach;
            const float dx = cosf(ang), dy = sinf(ang) * 0.55f;       // the plate is wide, not round
            const int sx = (int)(cx + dx * d), sy = (int)(cy + dy * d);
            const uint16_t col = blend(BG, WHITE, (uint16_t)(40 + p * 200.0f));
            if (p > 0.6f) {
                const float d0 = d * 0.9f;
                t.drawLine((int)(cx + dx * d0), (int)(cy + dy * d0), sx, sy, col);
            } else {
                t.drawPixel(sx, sy, col);
            }
        }
    } else if (kind == 6) {
        // Fireflies: a dozen slow wanderers, each glowing up and fading on
        // its own clock, with a soft halo when it is at its brightest.
        const int N = 18;
        for (int i = 0; i < N; i++) {
            const uint32_t hsh = bdHash((uint32_t)i * 3266489917U + 11U);
            const float ph = (float)(hsh % 6283) / 1000.0f;
            const float px = (float)((hsh >> 8) % 1000) / 1000.0f;
            const float py = (float)((hsh >> 18) % 1000) / 1000.0f;
            const float fx = (float)x + (float)w * (0.08f + 0.84f * (0.5f + 0.5f * sinf((float)now / (5200.0f + (float)(hsh % 3000)) + ph + px * 6.0f)));
            const float fy = (float)y + (float)h * (0.12f + 0.76f * (0.5f + 0.5f * sinf((float)now / (4100.0f + (float)((hsh >> 5) % 2600)) + ph * 1.7f + py * 6.0f)));
            // Lit more of the time than dark, and never quite out while lit.
            float glow = (sinf((float)now / (700.0f + (float)((hsh >> 11) % 900)) + ph) + 0.35f) / 1.35f;
            if (glow < 0.0f) continue;
            const uint16_t core = blend(BG, (uint16_t)0xE7ED, (uint16_t)(110 + glow * 145.0f));
            const uint16_t halo = blend(BG, (uint16_t)0x9646, (uint16_t)(40 + glow * 120.0f));
            const uint16_t far  = blend(BG, (uint16_t)0x5C03, (uint16_t)(glow * 90.0f));
            const int ix = (int)fx, iy = (int)fy;
            if (glow > 0.5f) {
                t.drawPixel(ix - 2, iy, far); t.drawPixel(ix + 2, iy, far);
                t.drawPixel(ix, iy - 2, far); t.drawPixel(ix, iy + 2, far);
            }
            t.fillRect(ix - 1, iy - 1, 3, 3, halo);
            t.drawPixel(ix, iy, core);
        }
    }
    t.setViewport(vx, vy, vw, vh, vd);
}

void drawBangersText(TFT_eSPI& t, int x, int y, const char* s, uint16_t color, BangersSize size) {
    uint32_t now = millis();
    bool glitching = updateGlitchState(now);
    uint8_t level = s_glitchLevel;
    uint32_t bucket = now / 40;
    int jitterMax = JITTER_MAX_BY_LEVEL[level];
    int jitterX = glitching ? (int)(glitchHash(bucket) % (2 * jitterMax + 1)) - jitterMax : 0;

    // Chromatic-split ghost -- a faint offset copy in a contrasting
    // color, drawn first so the real pass paints over/beside it.
    // Skipped for BLACK: that's the color the outline trick
    // (ui_clear.cpp/ui_watchalert.cpp) uses for its 24-pass solid
    // backing behind the one real colored pass that follows -- ghosting
    // each of those 24 would be wasted work and visual mud, not fringe.
    // Offset grows with level too, so the fringe visibly widens along
    // with everything else instead of staying a fixed 2px at any
    // intensity.
    if (glitching && color != BLACK) {
        uint16_t ghostColor = blend(CYAN, VAPOR_PINK, (uint16_t)(glitchHash(bucket + 7) % 256));
        int ghostOfs = 2 + level;
        drawBangersPass(t, s, x + jitterX + ghostOfs, y - 1, ghostColor, size, glitching, bucket, level);
    }

    drawBangersPass(t, s, x + jitterX, y, color, size, glitching, bucket, level);
}

// The outline behind a headline, in one pass instead of twenty-four.
//
// The 24-pass trick draws the same text at every offset in a 5x5 square but
// the centre, each pass scanning every glyph bitmap bit by bit and drawing
// every ink run again. NEARBY at LG that way was 14.8 ms of every frame on
// the main screen -- measured -- which is as much as the whole animated
// background and nearly as much as pushing the frame to the panel.
//
// Same picture, one scan: every ink run becomes one block, the run widened
// by `radius` each side and `radius` rows above and below. The union of
// those blocks IS the union of the 24 offsets (the one pixel the offsets
// miss, the run's own, the colour pass then paints over in both versions),
// so the result is identical to the pixel -- checked against the emulator's
// renders, not asserted.
//
// The glitch is reproduced, not skipped: same jitter, same dropped rows,
// from the same hash of the same bucket the colour pass will use, so a
// burst tears the outline and the fill together the way it did before.
void drawBangersOutline(TFT_eSPI& t, int x, int y, const char* s, uint16_t color,
                        BangersSize size, uint8_t radius) {
    uint32_t now = millis();
    bool glitching = updateGlitchState(now);
    uint8_t level = s_glitchLevel;
    uint32_t bucket = now / 40;
    int jitterMax = JITTER_MAX_BY_LEVEL[level];
    int jitterX = glitching ? (int)(glitchHash(bucket) % (2 * jitterMax + 1)) - jitterMax : 0;
    int dropoutMod = DROPOUT_MOD_BY_LEVEL[level];
    const int r = radius;
    const int tall = 2 * r + 1;

    int cursorX = x + jitterX;
    for (const char* p = s; *p; p++) {
        const BangersFont::Glyph* g = bangersFind(*p, size);
        if (!g) continue;
        if (g->bitmap) {
            int rowBytes = (g->w + 7) / 8;
            for (int row = 0; row < g->h; row++) {
                if (glitching && (glitchHash(bucket * 131u + row) % dropoutMod) == 0) continue;
                const uint8_t* rowPtr = g->bitmap + row * rowBytes;
                int runStart = -1;
                for (int col = 0; col <= g->w; col++) {
                    bool bit = false;
                    if (col < g->w) {
                        uint8_t byte = rowPtr[col / 8];
                        bit = (byte >> (7 - (col % 8))) & 1;
                    }
                    if (bit && runStart < 0) runStart = col;
                    if (!bit && runStart >= 0) {
                        t.fillRect(cursorX + g->xoff + runStart - r, y + g->yoff + row - r,
                                   (col - runStart) + 2 * r, tall, color);
                        runStart = -1;
                    }
                }
            }
        }
        cursorX += g->advance;
    }
}

// Ported from squachy.cpp verbatim (was a private static there,
// duplicated for LOG's MORE INFO panel until this promotion) -- see
// its declaration in theme.h for the full behavior notes.
//
// lines[][48], not [40]: confirmed on real hardware that a wide-enough
// maxW (a caller with real screen width to spare) let a line accumulate
// several words -- each individually well under maxW in pixels -- past
// the buffer's own char capacity before the width check ever tripped,
// silently truncating mid-word ("...Amazon's vid" instead of "video").
// The strlen() check added below is the actual fix (forces a break the
// moment the buffer itself would fill, independent of maxW); the wider
// buffer just means that happens less often in the first place.
// One body for both row widths: 48 for everything that has always used it,
// 80 for running text on the large panels, where font 2 fits 70 letters to a
// landscape line and a 48-letter row stopped every line two thirds across.
template <size_t N>
static uint8_t wrapInto(TFT_eSPI& t, const char* text, int maxW,
                        char lines[][N], uint8_t maxLines) {
    // 320, not the original 160 -- fine for every short quip/bubble
    // this ran on originally, but LOG's MORE INFO panel passes real
    // paragraph-length explanations (the RSSI/confidence primer alone
    // is ~290 chars), which strncpy was silently truncating before a
    // single word ever got wrapped. The 80-letter form (the large panels)
    // takes 640: the longest MORE INFO explanations run past 320, and with
    // paging there is room to show every word of them.
    char buf[N == 80 ? 640 : 320];
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;

    uint8_t n = 0;
    // Cleared by its first byte, not with = "": in the web emulator (em++ -Os)
    // that initializer also zeroed buf[0] right beside it, so every wrapped
    // paragraph came out empty -- the INFO primer and the colour check's hint.
    char lineBuf[N];
    lineBuf[0] = 0;
    char* word = strtok(buf, " ");
    while (word) {
        char trial[N];
        if (lineBuf[0]) snprintf(trial, sizeof(trial), "%s %s", lineBuf, word);
        else            snprintf(trial, sizeof(trial), "%s", word);
        bool tooWide = lineBuf[0] &&
                       (t.textWidth(trial) > maxW || strlen(trial) >= sizeof(lineBuf) - 1);
        if (tooWide) {
            if (n >= maxLines - 1) break; // out of lines -- let the rest go rather than drop it silently
            strncpy(lines[n], lineBuf, sizeof(lines[n]) - 1); lines[n][sizeof(lines[n]) - 1] = 0; n++;
            strncpy(lineBuf, word, sizeof(lineBuf) - 1); lineBuf[sizeof(lineBuf) - 1] = 0;
        } else {
            strncpy(lineBuf, trial, sizeof(lineBuf) - 1); lineBuf[sizeof(lineBuf) - 1] = 0;
        }
        word = strtok(nullptr, " ");
    }
    if (lineBuf[0] && n < maxLines) {
        strncpy(lines[n], lineBuf, sizeof(lines[n]) - 1); lines[n][sizeof(lines[n]) - 1] = 0; n++;
    }
    return n;
}

uint8_t wrapText(TFT_eSPI& t, const char* text, int maxW,
                 char lines[][48], uint8_t maxLines) {
    return wrapInto<48>(t, text, maxW, lines, maxLines);
}
uint8_t wrapText(TFT_eSPI& t, const char* text, int maxW,
                 char lines[][80], uint8_t maxLines) {
    return wrapInto<80>(t, text, maxW, lines, maxLines);
}

// Info panel geometry -- see theme.h's comment on drawInfoPanel() for
// what this is/who uses it.
// The compact panels' rows (and the small panels' narrow ones) and the large
// panels' rows. A board is one or the
// other (or neither), never both, so they share one block: 2.5 KB, not 3.6.
// The same block is the draw scratch other screens borrow (theme.h,
// scratchClaim): the panel claims it back before each use.
static const uint8_t INFO_COMPACT_MAX = 24, INFO_WIDE_MAX = 32;
alignas(4) static union {
    char    compact[INFO_COMPACT_MAX][48];
    char    wide[INFO_WIDE_MAX][80];
    uint8_t raw[SCRATCH_BYTES];
} s_infoRows;
static_assert(sizeof s_infoRows == SCRATCH_BYTES, "the scratch is the info rows");
static const void* s_scratchWho = nullptr;
uint8_t* scratchClaim(const void* who) {
    s_scratchWho = who;
    return s_infoRows.raw;
}
const void* scratchHolder() { return s_scratchWho; }

static void infoRects(int screenW, int screenH,
                       int& px, int& py, int& pw, int& ph,
                       int& headingY,
                       int& squachyCx, int& squachyBaseY, float& squachyScale, int& squachyWander,
                       int& textTop, int& textMaxW,
                       int& btnX, int& btnY, int& btnW, int& btnH) {
    // As much of the screen as the panel can reasonably use -- the
    // description text (size 1, see drawInfoPanel()) still needs real
    // room, and a small-margin modal reads fine here since it's the
    // only thing on screen while it's up.
    // Wider and taller on the large panels, where the text is the body font.
    // In portrait there it takes most of the height too: the text is
    // size 2, 25 letters to a line, and the longest explanation needs 13.
    const bool big = s_large;
    pw = screenW - 16;
    if (pw > (big ? 440 : 300)) pw = big ? 440 : 300;
    ph = screenH - 8;
    const int phMax = big ? (screenH > screenW ? 440 : 304) : 260;
    if (ph > phMax) ph = phMax;
    px = (screenW - pw) / 2;
    py = (screenH - ph) / 2;

    headingY = py + 6;
    squachyCx = px + pw / 2;
    squachyScale = 0.78f;
    squachyBaseY = py + 88;
    squachyWander = pw / 2 - 40;
    if (squachyWander < 0) squachyWander = 0;
    textTop = py + (big ? 92 : 104);
    textMaxW = pw - 16;

    btnH = big ? 32 : 26;
    btnW = pw - 20;
    btnX = px + 10;
    btnY = py + ph - btnH - 8;
}

// On a compact screen the text is shown a page at a time, and GOT IT reads
// MORE until the last one. The page goes back to the first whenever the
// panel has not been drawn for a moment, which is how a new one opens.
static uint8_t  s_infoPage = 0, s_infoPages = 1;
static uint32_t s_infoDrawnAt = 0;
bool infoPanelHitDismiss(int x, int y, int screenW, int screenH) {
    // The new card (info_card.h) takes the tap while it is the one up.
    if (!s_compact && InfoCard::fresh(millis())) return InfoCard::tapCloses(x, y, screenW, screenH);
    if (s_compact) {
        const int bw = screenW - 28, bh = 18, bx = 14, by = screenH - 4 - 4 - bh;
        if (!(x >= bx && x <= bx + bw && y >= by && y <= by + bh)) return false;
        static uint32_t last = 0;
        const uint32_t now = millis();
        if (now - last < 250) return false;     // one press, one page
        last = now;
        if (s_infoPage + 1 < s_infoPages) { s_infoPage++; return false; }
        s_infoPage = 0;
        return true;
    }
    int px, py, pw, ph, headingY, squachyCx, squachyBaseY, squachyWander, textTop, textMaxW, btnX, btnY, btnW, btnH;
    float squachyScale;
    infoRects(screenW, screenH, px, py, pw, ph, headingY, squachyCx, squachyBaseY, squachyScale, squachyWander,
              textTop, textMaxW, btnX, btnY, btnW, btnH);
    if (!(x >= btnX && x <= btnX + btnW && y >= btnY && y <= btnY + btnH)) return false;
    // Every panel pages its text the way the compact ones do: the button
    // reads MORE until the last page. Only the large panels used to, so on
    // the 2.8" and the watch a long paragraph ran on behind the button.
    {
        static uint32_t last = 0;
        const uint32_t now = millis();
        if (now - last < 250) return false;     // one press, one page
        last = now;
        if (s_infoPage + 1 < s_infoPages) { s_infoPage++; return false; }
        s_infoPage = 0;
    }
    return true;
}

void drawInfoPanel(TFT_eSPI& t, int w, int h, uint32_t now,
                   const char* typeName, const char* text) {
    // A detection's MORE INFO: the card main.cpp fed this frame. The primer
    // (no typeName), Bingo and the small boards keep the panel below.
    if (!s_compact && typeName && InfoCard::fresh(now)) { InfoCard::draw(t, w, h, now); return; }
    if (s_compact) {
        if (now - s_infoDrawnAt > 400) s_infoPage = 0;
        s_infoDrawnAt = now;
        const int px = 4, py = 4, pw = w - 8, ph = h - 8;
        t.fillRoundRect(px, py, pw, ph, 5, BG);
        t.drawRoundRect(px, py, pw, ph, 5, PURPLE);
        t.setTextWrap(false);
        int ly = py + 5;
        if (typeName) {
            t.setTextSize(1);
            t.setTextColor(VAPOR_PINK, BG);
            t.setCursor(px + (pw - t.textWidth(typeName)) / 2, ly);
            t.print(typeName);
            ly += 12;
        }
        const int btnH = 18, btnY = py + ph - btnH - 4;
        const int per = (btnY - 3 - ly) / 10;
        scratchClaim(&s_infoRows);
        char (*lines)[48] = s_infoRows.compact;
        t.setTextSize(1);
        const uint8_t n = wrapText(t, text, pw - 10, lines, INFO_COMPACT_MAX);
        s_infoPages = (uint8_t)(per > 0 ? (n + per - 1) / per : 1);
        if (!s_infoPages) s_infoPages = 1;
        if (s_infoPage >= s_infoPages) s_infoPage = 0;
        t.setTextColor(WHITE, BG);
        for (int i = s_infoPage * per; i < n && i < (s_infoPage + 1) * per; i++) {
            t.setCursor(px + 5, ly);
            t.print(lines[i]);
            ly += 10;
        }
        char lbl[24];
        if (s_infoPage + 1 < s_infoPages) snprintf(lbl, sizeof lbl, "[ MORE %u/%u ]", s_infoPage + 1, s_infoPages);
        else                              snprintf(lbl, sizeof lbl, "[ GOT IT ]");
        drawButton(t, px + 10, btnY, pw - 20, btnH, lbl, false, 1);
        return;
    }
    int px, py, pw, ph, headingY, squachyCx, squachyBaseY, squachyWander, textTop, textMaxW, btnX, btnY, btnW, btnH;
    float squachyScale;
    infoRects(w, h, px, py, pw, ph, headingY, squachyCx, squachyBaseY, squachyScale, squachyWander,
              textTop, textMaxW, btnX, btnY, btnW, btnH);

    t.fillRoundRect(px, py, pw, ph, 6, BG);
    t.drawRoundRect(px, py, pw, ph, 6, PURPLE);

    // No heading during the one-time RSSI/confidence primer page --
    // typeName is null then since that page isn't about any one type.
    if (typeName) {
        int tw = bangersTextWidth(typeName, BangersSize::MD);
        int maxTw = pw - 16;
        if (tw > maxTw) tw = maxTw; // clipped, not shrunk -- every real type name fits comfortably as-is
        drawBangersText(t, px + (pw - tw) / 2, headingY, typeName, VAPOR_PINK, BangersSize::MD);
    }

    Squachy::drawWaving(t, squachyCx, squachyBaseY, now, squachyScale, nullptr, true, squachyWander);

    // The large panels set it at size 2, a page of as many lines as fit
    // above the button; everywhere else the size-1 seven it always had.
    // TEXT smaller sets it at size 1 there too, still paged.
    t.setTextSize(s_large && fontDelta(Settings::FontKind::TEXT) >= 0 ? 2 : 1);
    t.setTextWrap(false);
    t.setTextColor(WHITE, BG);
    const int step = s_large ? t.fontHeight() + 3 : 12;
    scratchClaim(&s_infoRows);
    char (*wide)[80] = s_infoRows.wide;
    // The narrow rows share the compact panel's buffer: room for a long
    // paragraph, paged above. (Seven lines on the stack cut the rest off.)
    char (*narrow)[48] = s_infoRows.compact;
    int per = (btnY - 4 - textTop) / step;
    if (per < 1) per = 1;
    const uint8_t n = s_large ? wrapText(t, text, textMaxW, wide, INFO_WIDE_MAX)
                              : wrapText(t, text, textMaxW, narrow, INFO_COMPACT_MAX);
    int first = 0, last = n;
    {
        if (now - s_infoDrawnAt > 400) s_infoPage = 0;   // a new panel opens on page one
        s_infoDrawnAt = now;
        s_infoPages = (uint8_t)((n + per - 1) / per);
        if (!s_infoPages) s_infoPages = 1;
        if (s_infoPage >= s_infoPages) s_infoPage = 0;
        first = s_infoPage * per;
        last  = first + per < n ? first + per : n;
    }
    int ly = textTop;
    for (int i = first; i < last; i++) {
        const char* line = s_large ? wide[i] : narrow[i];
        int lw = t.textWidth(line);
        t.setCursor(px + (pw - lw) / 2, ly);
        t.print(line);
        ly += step;
    }
    t.setTextSize(1);

    char lbl[24];
    if (s_infoPage + 1 < s_infoPages) snprintf(lbl, sizeof lbl, "[ MORE %u/%u ]", s_infoPage + 1, s_infoPages);
    else                                         snprintf(lbl, sizeof lbl, "[ GOT IT ]");
    drawButton(t, btnX, btnY, btnW, btnH, lbl, false, 2);
}

// ---- the background arena (see BgStateId near the top) --------------------
// Sized as the largest State on this build -- they all scale with
// SQW_BG_MAX_W and SQW_BG_DENSITY -- so a background that outgrows it is a
// compile error in bgState() below, never a quiet overrun. A new background
// with state goes in this list as well as in BgStateId.
template <typename T> constexpr size_t bgMaxSize() { return sizeof(T); }
template <typename T, typename U, typename... R> constexpr size_t bgMaxSize() {
    return sizeof(T) > bgMaxSize<U, R...>() ? sizeof(T) : bgMaxSize<U, R...>();
}
static const size_t BG_ARENA_BYTES =
    bgMaxSize<bgst_rain::State, bgst_stars::State, bgst_toast::State, bgst_aqua::State,
              bgst_term::State, bgst_flies::State, bgst_fire::State, bgst_snow::State, bgst_gib::State>();
alignas(8) static uint8_t s_bgArena[BG_ARENA_BYTES];
static uint8_t s_bgOwner = BGS_NONE;

// The arena, as background `id`'s State. If another background (or nobody)
// held it, the State is built fresh first: every member back to its default,
// exactly as the old statics started at boot. Only ever called from that
// background's own draw function, so nothing reads the arena as one
// background's State while another's is in it.
static bool __attribute__((noinline)) bgTurn(uint8_t id) { const bool fresh = s_bgOwner != id; s_bgOwner = id; return fresh; }
template <typename T> static inline T& bgState(uint8_t id) {
    static_assert(sizeof(T) <= sizeof(s_bgArena), "background state outgrew the arena -- add it to BG_ARENA_BYTES");
    static_assert(alignof(T) <= 8, "background state needs more alignment than the arena has");
    static_assert(std::is_trivially_destructible<T>::value, "the arena never runs destructors");
    if (bgTurn(id)) new (s_bgArena) T();
    return *reinterpret_cast<T*>(s_bgArena);
}

}  // namespace Theme
