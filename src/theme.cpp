// SquachWatch-CYD — theme implementation
#include "plain_words.h"
#include "due.h"
#include "theme.h"
#include "ui_ask.h"
#include "ota_core.h"
#include "draw_band.h"
#include "info_card.h"
#include "frame_prof.h"
#include "detection.h"
#include "detection_info.h"
#include "bangers_font.h"
#include "serious.h"
#include "settings.h"
#include "security.h"
#include <new>
#include <type_traits>

namespace Theme {

// Overwritten by Serious::palette() (ui_serious.cpp) before the first frame.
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

static void drawRotateIcon(TFT_eSPI& t, int w, int barH) {
    int x0 = w - ROTATE_ICON_W;
    t.fillRect(x0, 0, ROTATE_ICON_W, barH, BG);
    int cx = x0 + ROTATE_ICON_W / 2;
    int cy = barH / 2;
    int r  = 6;
    // Ring sweeps clockwise from 30 to 330 degrees (drawArc's 0 is 12
    // o'clock), leaving a 60 degree gap centered at the top for the
    // arrowhead to sit in.
    t.drawArc(cx, cy, r, r - 2, 30, 180, CYAN, BG, true);
    t.drawArc(cx, cy, r, r - 2, 180, 330, VAPOR_PINK, BG, true);
    // Arrowhead at the ring's clockwise end (330 degrees), pointing
    // further clockwise (i.e. back up towards the gap) to read as
    // motion, not just a stray triangle.
    t.fillTriangle(cx + 1, cy - r,
                    cx - 4, cy - 3,
                    cx - 2, cy - 1,
                    VAPOR_PINK);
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

static void drawSettingsIcon(TFT_eSPI& t, int barH) {
    t.fillRect(0, 0, SETTINGS_ICON_W, barH, BG);
    int cx = SETTINGS_ICON_W / 2;
    int y0 = barH / 2 - 5;
    t.drawFastHLine(cx - 9, y0,      18, CYAN);
    t.drawFastHLine(cx - 9, y0 + 5,  18, VAPOR_PINK);
    t.drawFastHLine(cx - 9, y0 + 10, 18, CYAN);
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

static void drawLockIcon(TFT_eSPI& t, int w, int barH) {
    const int x0 = lockIconX(w);
    t.fillRect(x0, 0, LOCK_ICON_W, barH, BG);
    const int cx = x0 + LOCK_ICON_W / 2;
    const int cy = barH / 2;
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

void pageBackdrop(TFT_eSPI& t) { t.fillRect(0, 0, t.width(), t.height(), BG); }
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
    drawSettingsIcon(t, ICON_BOX_H);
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
        drawRotateIcon(t, w, ICON_BOX_H);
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
    if (Security::enabled()) drawLockIcon(t, w, ICON_BOX_H);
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
        // The live log has two sizes: the 6x8 font (the small panels'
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
    return k == Settings::FontKind::MENUS || k == Settings::FontKind::BUTTONS;
}
bool fontSmooth(Settings::FontKind k) {
    const uint8_t f = fontHasFace(k) ? Settings::fontFace(k) : 0;
    if (f == 1) return false;
    if (f == 2) return true;
    // As built: menus in the system font, buttons in font 2 on the large panels.
    return k == Settings::FontKind::BUTTONS && s_large;
}
void toggleFontFace(Settings::FontKind k) {
    if (fontHasFace(k)) Settings::setFontFace(k, fontSmooth(k) ? 1 : 2);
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
    Serious::button(t, x, y, w, h, label, pressed);
}

// The way out, the same on every page: Settings draws its own to match,
// because one of its pages splits it in two.
void drawPinnedBack(TFT_eSPI& t) {
    const int w = t.width(), h = pinnedBackH(w), y = t.height() - h;
    const bool down = s_fingerY >= y;
    const uint16_t fill = blend(BG, CYAN, down ? 90 : 16);
    t.fillRect(0, y, w, h, BG);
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
    if (screenH >= 200) {          // gloves: taller, and no dead ground between them
        g.h = screenH >= 300 ? 44 : 36; g.y = screenH - g.h - 4;
        for (int i = 0; i < 3; i++) { g.x[i] = 4 + i * ((screenW - 5) / 3); g.w[i] = (screenW - 5) / 3 - 3; }
        return g;
    }
    g.y = screenH - g.h - 6;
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
    const StripGeom g = computeStrip(t.width(), t.height(), n);
    char s[20];
    t.fillRect(0, g.y, t.width(), t.height() - g.y, BG);       // more or fewer of them than last time
    for (int i = 0; i < n; i++) {
        snprintf(s, sizeof s, (int)strlen(label[i]) * 6 + 24 > g.w[i] - 6 ? "%s" : "[ %s ]", label[i]);   // the brackets go first when it is tight
        drawButton(t, g.x[i], g.y, g.w[i], g.h, s, on == i);
    }
}

void drawButtonBar(TFT_eSPI& t, ButtonId highlighted, ButtonBarMode mode) {
    ButtonBarGeom g = computeButtonBar(t.width(), t.height());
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
    // MODE: the summary, the live log and the desk (main.cpp).
    drawButton(t, g.x[2], g.y, g.w[2], g.h, "[ MODE ]",
#endif
               highlighted == ButtonId::CLR);
}

ButtonId hitTestButtonBar(int x, int y, int screenW, int screenH) {
    ButtonBarGeom g = computeButtonBar(screenW, screenH);
    if (y < g.y || y >= screenH || x < 0 || x >= screenW) return ButtonId::NONE;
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

void drawTransitionSlide(TFT_eSprite& f, uint32_t elapsedMs, uint32_t totalMs, bool fromLeft) {
    uint8_t* p = (uint8_t*)f.getPointer();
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
static const uint32_t GLITCH_MS     = 200;
static const int      GLITCH_JITTER = 2;
static const int      GLITCH_DROP   = 6;    // one row in this many goes missing

static uint32_t glitchHash(uint32_t x) {
    x *= 2654435761u;
    x ^= x >> 15;
    return x;
}

// Advances the shared burst timer and reports whether `now` falls
// inside one. Safe to call more than once for the same `now`: once the
// first call arms a burst, `now < s_glitchUntil` makes every later call in
// that same instant see it's already armed instead of re-rolling.
static bool updateGlitchState(uint32_t now) {
    if (s_glitchNextAt == 0) s_glitchNextAt = now + (uint32_t)random(5000, 10001);
    if (due(now, s_glitchNextAt) && due(now, s_glitchUntil)) {
        s_glitchUntil  = now + GLITCH_MS;
        s_glitchNextAt = s_glitchUntil + (uint32_t)random(5000, 10001);
    }
    return pending(now, s_glitchUntil);
}

// One actual render pass -- shared by the real draw and the ghost copy
// below so both respect the exact same per-row dropout decisions
// (same bucket/row inputs) and tear together instead of independently.
static void drawBangersPass(TFT_eSPI& t, const char* s, int x, int y, uint16_t color,
                             BangersSize size, bool glitching, uint32_t bucket) {
    int cursorX = x;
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
                if (glitching && (glitchHash(bucket * 131u + row) % GLITCH_DROP) == 0) continue;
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

void drawBangersText(TFT_eSPI& t, int x, int y, const char* s, uint16_t color, BangersSize size) {
    uint32_t now = millis();
    bool glitching = updateGlitchState(now);
    uint32_t bucket = now / 40;
    int jitterX = glitching ? (int)(glitchHash(bucket) % (2 * GLITCH_JITTER + 1)) - GLITCH_JITTER : 0;

    // Chromatic-split ghost -- a faint offset copy in a contrasting
    // color, drawn first so the real pass paints over/beside it.
    // Skipped for BLACK: that's the color the outline trick
    // (ui_clear.cpp/ui_watchalert.cpp) uses for its 24-pass solid
    // backing behind the one real colored pass that follows -- ghosting
    // each of those 24 would be wasted work and visual mud, not fringe.
    if (glitching && color != BLACK) {
        uint16_t ghostColor = blend(CYAN, VAPOR_PINK, (uint16_t)(glitchHash(bucket + 7) % 256));
        int ghostOfs = 3;
        drawBangersPass(t, s, x + jitterX + ghostOfs, y - 1, ghostColor, size, glitching, bucket);
    }

    drawBangersPass(t, s, x + jitterX, y, color, size, glitching, bucket);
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
    uint32_t bucket = now / 40;
    int jitterX = glitching ? (int)(glitchHash(bucket) % (2 * GLITCH_JITTER + 1)) - GLITCH_JITTER : 0;
    const int r = radius;
    const int tall = 2 * r + 1;

    int cursorX = x + jitterX;
    for (const char* p = s; *p; p++) {
        const BangersFont::Glyph* g = bangersFind(*p, size);
        if (!g) continue;
        if (g->bitmap) {
            int rowBytes = (g->w + 7) / 8;
            for (int row = 0; row < g->h; row++) {
                if (glitching && (glitchHash(bucket * 131u + row) % GLITCH_DROP) == 0) continue;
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
    int px, py, pw, ph, headingY, textTop, textMaxW, btnX, btnY, btnW, btnH;
    infoRects(screenW, screenH, px, py, pw, ph, headingY,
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
    int px, py, pw, ph, headingY, textTop, textMaxW, btnX, btnY, btnW, btnH;
    infoRects(w, h, px, py, pw, ph, headingY,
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

}  // namespace Theme
