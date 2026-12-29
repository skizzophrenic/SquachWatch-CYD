// DSQWatch — SquachWare theme tokens + draw helpers
// RGB565 values mapped from the user's SquachWare CSS variables
// (see docs/SQUACHWARE-AESTHETIC.md for the full mapping).
//
// Derived from SquachWatch-CYD by TalkingSasquach and contributors (GPL-3.0):
// https://github.com/skizzophrenic/SquachWatch-CYD
// Modified for DSQWatch, December 2026. Licensed under GPL-3.0, see LICENSE.
#pragma once
#include <TFT_eSPI.h>
#include "state.h"

namespace Settings { enum class FontKind : uint8_t; }

class DetectionEngine;

namespace Theme {
    // Background and chrome — NOT constexpr. These are runtime
    // variables (default-initialized to the original SquachWare
    // vaporwave values in theme.cpp) and set by Serious::palette(). Every
    // draw call across the project just reads e.g. Theme::BG by name.
    extern uint16_t BG;            // #0a000f
    extern uint16_t TASKBAR;       // #0d001a
    extern uint16_t PURPLE;        // #b400ff
    extern uint16_t CYAN;          // #00fff5
    extern uint16_t PINK;          // #ff2d78
    extern uint16_t VAPOR_PINK;    // #ff71ce
    extern uint16_t VAPOR_PURPLE;  // #b967ff
    extern uint16_t VAPOR_BLUE;    // #01cdfe
    extern uint16_t VAPOR_YELLOW;  // #fffb96
    extern uint16_t GREEN;         // #00ff88
    extern uint16_t AMBER;
    extern uint16_t RED;
    // Fixed regardless of theme — raw black/white contrast, not part
    // of any preset's "personality" colors.
    constexpr uint16_t WHITE        = 0xFFFF;
    constexpr uint16_t BLACK        = 0x0000;

    // Windows 95/98 system chrome.
    //
    // These are NOT the authentic hex values, and that is the whole point.
    // Written first as the real ones (#c0c0c0 face, #dfdfdf inner lit edge)
    // the bevel came out lavender with its inner lit ring missing entirely,
    // because the panel does not round 565 down to RGB332, it TRUNCATES:
    // R332 = R565 >> 2, G332 = G565 >> 3, B332 = B565 >> 3. #c0c0c0 and
    // #dfdfdf both truncate to level (6,6,3) -- the same colour -- and (6,6,3)
    // with only four blue levels is (219,219,255), which is a pale lilac.
    //
    // So the ramp is built from levels the framebuffer can actually reach,
    // and each constant is the 565 value that truncates onto the one wanted:
    //   HILITE   (7,7,3) = 255,255,255
    //   LIGHT    (6,6,3) = 219,219,255
    //   FACE     (5,5,2) = 182,182,170  <- the closest thing to silver here
    //   SHADOW   (4,4,2) = 146,146,170
    //   DKSHADOW (0,0,0) = black
    // Five distinct steps, so all four bevel edges survive the downconvert.
    //
    // Fixed, like the black and white above: the whole point of a system
    // button is that it looks borrowed from a different operating system
    // than the one it is sitting on.
    constexpr uint16_t W95_FACE     = 0xB5B6;  // (5,5,2) button face
    constexpr uint16_t W95_HILITE   = 0xFFFF;  // (7,7,3) outer lit edge
    constexpr uint16_t W95_LIGHT    = 0xDEFB;  // (6,6,3) inner lit edge
    constexpr uint16_t W95_SHADOW   = 0x8410;  // (4,4,2) inner shaded edge
    constexpr uint16_t W95_DKSHADOW = 0x0000;  // (0,0,0) outer shaded edge

    // Threat-tinted color for a detection type
    uint16_t colorFor(DetectionType t);


    // Linear blend between two RGB565 colors. t is 0..256 (8.8 fixed).
    uint16_t blend(uint16_t a, uint16_t b, uint16_t t);
    // Black or white, whichever reads on `fill`. A selected button or tab is
    // filled with PURPLE and used to keep a white label whatever the theme;
    // GH0ST's PURPLE is near white, and three other themes' are pale enough
    // that white on them measured under 2.5:1.
    uint16_t labelOn(uint16_t fill);

    // Draws the gradient titlebar across the full width, with a 1-px
    // purple bottom border, centered white text, and the settings
    // (hamburger) button in the top-left corner.
    void drawTitleBar(TFT_eSPI& t, const char* title);

    // The chrome every list screen BELOW Settings shares, so they read as
    // one family with it: a small heading at the top in the colour of the
    // Settings row that opened them, the same row panels, and a BACK strip
    // pinned to the bottom edge. Before this each of them had a title that
    // drawTitleBar() no longer draws, no way back but the gear, and rows
    // in whatever colour the file happened to use.
    // The title bar's corner icons: each blanks a box this wide and this
    // high at its end of the top edge, painted after the screen below.
    static const int TITLE_ICON_W      = 28;
    static const int TITLE_ICON_BAND_H = 20;
    static const int PINNED_BACK_H  = 26;
    // ...and how tall it actually is on THIS panel. The strip is the bottom
    // button on every menu screen, and those rows draw a size bigger on a
    // wide panel -- a size-2 BACK under size-3 rows is the one small thing
    // left on the screen. Size 3 is 24 px of glyph, which 26 cannot hold.
    // Takes a width rather than a display because two of its callers are hit
    // tests that are handed a screen size and nothing else.
    int pinnedBackH(int panelW);
    // A screen under 200 rows: lists keep their
    // letters and give up the air round them -- a thinner BACK strip and
    // tighter rows, so four fit where two did. Set by uiMenuTextSize() from
    // the sprite it is handed, or outright by a board that knows.
    void setCompact(bool on);
#if defined(ESP_PLATFORM)
    // Never, on a board with a full screen: a constant, so the small
    // layouts cost those boards nothing.
    constexpr bool s_compact = false;
    constexpr bool compact() { return false; }
#else
    bool compact();
#endif
    // A panel 320 or more on its SHORT side: the 3.5" boards, 480x320 either
    // way up. The chrome that was drawn for 320x240 is drawn larger there, because at the same pixel
    // size it reads as half the size on the bigger glass. Set once at boot.
    void setLarge(bool on);
    bool large();
    int  listRowPad();          // added to the font height for a list row

    // ---- one look for every page ----
    // An empty page.
    void pageBackdrop(TFT_eSPI& t);
    // The strip along the top: the page's name at the left, the version at
    // the right, between the corner icons if drawTitleBar() put them there.
    int  titleBarH();
    void titleStrip(TFT_eSPI& t, const char* name);
    // The button every page uses. `off` is one that would do nothing now.
    // icon: 'w' WiFi, 'b' Bluetooth, '<' go back; 0 for none.
    void drawPageButton(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool off = false, char icon = 0);
    // A page arriving from the right (or back from the left), over the last
    // drawn frame. For frames redrawn whole every time.
    void drawTransitionSlide(TFT_eSprite& f, uint32_t elapsedMs, uint32_t totalMs, bool fromLeft);
    // A screen's name in the row between the corner icons, for the screens
    // whose rows start right under them.

    // The face for running text: paragraphs, captions, status lines. On the
    // large panels the 6x8 system font at size 1 reads at half its size on
    // the 2.8", so there it becomes font 2 -- the bubble's 16-row face, about
    // as wide per letter, so a wrap fits nearly the same words to a line.
    // Everywhere else it is the system font at size 1, exactly as before.
    // Line heights must come from fontHeight() after this, never a literal.
    void bodyFontOn(TFT_eSPI& t);
    void bodyFontOff(TFT_eSPI& t);
    // A vertical distance laid out for the system font's 12-pixel lines,
    // stretched to the body font's 19 on the large panels; unchanged on the
    // rest. For the screens that place their lines at y + 12, y + 24, ...
    int bodyY(int px);
    // A dialog button's height, one step taller on the large panels.
    int dialogBtnH(int base);
    // A headline's text size (digits, YOU'RE IN, a title), one step up on
    // the large panels. Always with the system font, never font 2.
    uint8_t upSize(uint8_t base);

    void drawListRowPanel(TFT_eSPI& t, int w, int y, int hgt);


    // Hit test for the settings button drawn by drawTitleBar (top-left
    // corner). The tap target is deliberately bigger than the visual icon
    // (extends below the title bar) so it's easy to hit with a finger.
    bool settingsButtonHit(int x, int y);

    // SquachWare-style soft button: cyan label, 1-px purple border,
    // BG fill; pressed = filled purple with white label. textSize
    // defaults to 1 (every existing caller's original look); a screen
    // with just one standalone button and room to spare (LOG's MORE
    // INFO panel's GOT IT) can pass 2 for a more prominent label --
    // caller's responsibility to size w/h generously enough to fit it.
    // A short-lived confirmation panel, centred over whatever is beneath it.
    // For actions that change state without changing screen: tapping IGNORE on
    // the log's long-press menu closes the menu and otherwise looks exactly
    // like tapping CANCEL, so without this there is no evidence the tap did
    // anything at all. `sub` may be nullptr.
    void showToast(const char* head, const char* sub, uint16_t accent, uint32_t ms = 1500);
    // A toast is on screen right now (the home screen keeps full speed for it).
    bool toastUp(uint32_t now);
    // The UNDO strip (2026-12-12): a removal happens at once and this gives it
    // six seconds to be taken back. A pink card along the bottom of the screen
    // with the deed in words and an UNDO button; a tap on the button calls
    // `fn`, a tap anywhere else on the strip dismisses it. Drawn by the three
    // screens that remove things (WIFI NETWORKS, MY ALERTS, IGNORED), after
    // their own tick, and their taps go to undoTap() first while it is up.
    void    showUndo(const char* head, void (*fn)(), uint32_t ms = 6000);
    bool    undoUp(uint32_t now);
    void    drawUndo(TFT_eSPI& t, uint32_t now);
    uint8_t undoTap(int x, int y, int screenW, int screenH, uint32_t now);   // 0 not on it, 1 undone, 2 dismissed

    // No-op unless a toast is live. Call last, after the screen has drawn.
    void drawToast(TFT_eSPI& t, uint32_t now);

    // How big to draw the built-in font on THIS panel.
    //
    // The layout is already responsive -- every box, bar and row is sized
    // from t.width()/t.height() -- but the text inside was not, so on the
    // 3.5" the boxes grew and the letters did not. It is worse than it
    // sounds: that panel is 165 pixels to the inch against the 2.8"'s 143,
    // so the same 8-pixel glyph is physically SMALLER on the bigger screen,
    // 1.23 mm against 1.42.
    //
    // The built-in font scales in whole numbers only, so a 480-wide row is
    // 80 characters at size 1 or 40 at size 2 -- the 2.8"'s comfortable 53
    // is not reachable. So this steps up only the smallest text, and only
    // where a short label has the room: headings, buttons, status. Dense
    // lists keep size 1 and their row counts with it.
    //
    // Keyed on the WIDTH a line actually has, not on which board it is: the
    // 3.5" in portrait is 320 wide, the same as the 2.8" in landscape, and
    // should read the same there. Every narrower panel gets `base` back and
    // nothing about it changes. The large panels (Theme::large()) step up in
    // portrait as well: 320 wide there, but the same 3.5" glass.
    uint8_t uiTextSize(TFT_eSPI& t, uint8_t base);

    // Menu and list rows. These are already drawn at size 2 everywhere, and
    // on the 3.5" that is still physically SMALLER than size 2 on the 2.8" --
    // 165 pixels to the inch against 143 -- so a wide panel steps them to 3.
    // Every list in this codebase takes its row height from fontHeight(), by
    // long-standing habit so drawing and hit-testing cannot drift, which
    // means the rows get taller by themselves and the targets grow with the
    // letters. Narrow panels get 2 back and nothing about them moves.
    // MENUS moves it a size either way (1 to 4).
    uint8_t uiMenuTextSize(TFT_eSPI& t);

    // ---- FONTS (Settings > APPEARANCE > FONTS) ----
    // Each kind of text is a step from the size the board was built with:
    // -2..+2, a slider on the FONTS page. Only the faces every board has are
    // used (the 6x8 system font at whole sizes, and font 2), so fontRange()
    // says how far each kind can actually go on this panel; consumers clamp
    // the stored step to what they can draw.
    //   MENUS    list and settings rows, the BACK strip (uiMenuTextSize)
    //   TEXT     the body font, headings, upSize(): down to the 2.8in's
    //            sizes on the large panels, never up -- ~70 layouts place
    //            their lines for the size they were built with
    //   BUTTONS  drawButton() and drawWin95Button() labels, measured
    //            against their boxes
    // MENUS and BUTTONS also take a face: PIXEL (the 6x8 system
    // font) or SMOOTH (font 2), the two every board has. Until one is picked
    // each keeps the face it was built with.
    int8_t      fontDelta(Settings::FontKind k);
    bool        fontHasFace(Settings::FontKind k);
    bool        fontSmooth(Settings::FontKind k);          // the face in use, picked or as built
    void        toggleFontFace(Settings::FontKind k);      // PIXEL <-> SMOOTH
    void        fontRange(TFT_eSPI& t, Settings::FontKind k, int8_t& lo, int8_t& hi);
    void        setFontDelta(TFT_eSPI& t, Settings::FontKind k, int step);   // clamped to fontRange()
    const char* fontStepName(int8_t step);
    // A settings or list row's face: the system font at uiMenuTextSize(), or
    // for a narrow (portrait) row the smaller face it always used, both moved
    // by MENUS. menuFontSmaller() steps down one size for a row too long for
    // the screen; false when there is nothing smaller.
    void menuFontOn(TFT_eSPI& t, bool narrow);
    // A menu face asked for as the system font at `size`, in MENUS' face.
    void menuFontSized(TFT_eSPI& t, int size);
    bool menuFontSmaller(TFT_eSPI& t);
    // Drawn by Serious::button(). Lit while the finger is on it, or `pressed`.
    void drawButton(TFT_eSPI& t, int x, int y, int w, int h,
                    const char* label, bool pressed, uint8_t textSize = 1);
    // The buttons' pictures, 14 dots square. picture() draws one.
    enum : uint8_t { BI_SCAN, BI_LOG, BI_WIFI, BI_WARN, BI_HUNT, BI_CROSS, BI_BULB, BI_NONE };
    void picture(TFT_eSPI& t, uint8_t pic, int x, int y, int s, uint16_t c);
    void setFinger(int x, int y);     // where the screen is being touched, -1 for nowhere: that button lights up

    // A real Windows 95/98 push button: silver face, two-pixel bevel, black
    // system-font label. `sunken` inverts the bevel and nudges the label a
    // pixel down and right, which is what Win95 itself did and is the whole
    // reason a pressed button reads as pressed rather than as recoloured.
    //
    // Distinct from drawButton() above, which is the vaporwave chrome the
    // rest of the device uses. Both exist on purpose: this one is for the
    // controls that are meant to feel like they came out of a system dialog.
    // The Win95 raised/sunken edge, on its own so everything that wants a
    // panel draws the SAME one. Two rings: an outer hard edge and an inner
    // soft one, swapped when `sunk`. Lives here rather than in whichever
    // screen needed it first.
    void drawBevel(TFT_eSPI& t, int x, int y, int w, int h, uint16_t face,
                   uint16_t lit, uint16_t litSoft, uint16_t shd, uint16_t shdSoft,
                   bool sunk);

    // drawBevel with the Win95 steel ramp already filled in: the keyboard chassis, the sunken bezel around a readout. The
    // ramp is chosen because the authentic #c0c0c0/#dfdfdf pair collapses
    // into one colour in RGB332 and this one does not.
    void drawSteelPanel(TFT_eSPI& t, int x, int y, int w, int h, bool sunk = false);

    // A keyboard key in the same steel, for the text keyboard. `lit` is the key under the finger.
    void drawSteelKey(TFT_eSPI& t, int x, int y, int w, int h, bool lit);
    // bold: the label struck twice, a pixel apart (the alert's IGNORE).
    void drawWin95Button(TFT_eSPI& t, int x, int y, int w, int h,
                         const char* label, bool sunken, bool bold = false);

    // A Win95 dialog window, as System Properties draws one: the raised
    // frame, a navy title bar carrying `title` in font 2 with a close box at
    // its end, and the grey face inside. Returns the first row under the
    // title bar. Text inside goes black on W95_FACE. The close box is
    // decoration: the dialog's own buttons are the way out.
    int drawWin95Window(TFT_eSPI& t, int x, int y, int w, int h, const char* title);

    // Bottom [SCAN][LOG][MODE] button bar, laid out from the current
    // screen width/height so it fits any panel. Button height is a fixed finger-sized touch target,
    // independent of screen size. Settings lives in the title bar (see
    // settingsButtonHit above), not this bar.
    struct ButtonBarGeom {
        int y, h;
        int x[3], w[3];
    };
    ButtonBarGeom computeButtonBar(int screenW, int screenH);

    // MAIN is the home screen's [SCAN][LOG] bar. SCAN_PICKER is
    // [BLE][WIFI][BACK]: the SCAN button opens it in place rather than
    // switching screens. A hit on it says SCAN, LOG or CLR, by position.
    enum class ButtonBarMode { MAIN, SCAN_PICKER };
    void drawButtonBar(TFT_eSPI& t, ButtonId highlighted, ButtonBarMode mode = ButtonBarMode::MAIN);
    // The same bar with 1 to 5 buttons of the caller's own, all one width: what
    // the lists use, for turning a page. The hit test has no gaps in it and goes
    // on down to the edge of the screen. on: the one to light, or -1.
    struct StripGeom { int x[5], w[5], y, h; };
    StripGeom computeStrip(int screenW, int screenH, int n);
    void drawStrip(TFT_eSPI& t, const char* const* label, int n, int on = -1);
    int  hitStrip(int x, int y, int screenW, int screenH, int n);
    // The nearest of them, all the way to the foot of the screen: no
    // dead ground between them or under them.
    ButtonId hitTestButtonBar(int x, int y, int screenW, int screenH, ButtonBarMode mode);


    // Scroll-position indicator for a scrollable list -- a thin track
    // spanning the content area's full height plus a brighter "thumb"
    // sized and positioned proportionally to how much is visible vs.
    // total, so a user can actually tell there's more content below
    // (previously nothing on-screen ever hinted a list could scroll).
    // x is the right-hand edge column it's drawn at; reserve ~10px of
    // width there in the caller's own row layout so this doesn't
    // overlap right-aligned row content. Draws nothing at all when
    // totalItems <= visibleItems -- no indicator when everything
    // already fits on one screen.
    void drawScrollbar(TFT_eSPI& t, int x, int y, int h,
                       int totalItems, int visibleItems, int scrollOffset);

    // The detected thing, drawn at any centre and size. Replaces
    // drawAlertFx, which anchored its art at a fixed (w/2, h-46) and
    // repainted the whole panel -- fine when the icon was scenery at the
    // bottom of the ALERT screen, useless once it had to sit inside a
    // gauge.
    //
    // `s` is a half-size: the art occupies roughly 2s by 2s around
    // (cx, cy). It is drawn opaquely over whatever is already there and
    // erases nothing, so the caller owns the background.
    void drawTypeIcon(TFT_eSPI& t, DetectionType type, int cx, int cy, int s);

    // A hacker gadget that is not a Flipper (all of HACKER draws as one in
    // drawTypeIcon): gadgetOf() reads its title, 0 for none of these.
    uint8_t gadgetOf(const char* title);
    void drawGadgetIcon(TFT_eSPI& t, uint8_t gadget, int cx, int cy, int s);
    // A catch's own picture: its gadget when it is one, else its type's icon.
    uint8_t gadgetOf(const Detection& d);
    void drawDetectionIcon(TFT_eSPI& t, const Detection& d, int cx, int cy, int s);




    // Small rotating radar widget for the ALERT screen: a few range
    // rings, a continuously-rotating sweep, and a blip whose distance
    // from center reflects signal strength (closer = stronger) at a
    // bearing that's stable for a given MAC (so it doesn't jump around
    // between frames of the same alert).
    void drawSignalRadar(TFT_eSPI& t, int cx, int cy, int r, uint32_t now,
                        int8_t rssi, float bearingRad);

    // Bangers (SIL OFL) comic-impact display font, baked in as a 1bpp
    // bitmap glyph set (see include/bangers_font.h) — used for
    // headline text where the built-in monospace font is too flat.
    // Covers A-Z, 0-9, space, '!'; anything else is silently skipped.
    // LG is sized for the boot splash title, MD for the ALERT screen's
    // "!! DETECTION !!" — pick whichever fits the string in question.
    enum class BangersSize { LG, MD, SM };   // SM: the info card (bangers_font.h)

    // x,y is the top-left of the font's ascender box, same convention
    // as TFT_eSPI's setCursor for the built-in font.
    void drawBangersText(TFT_eSPI& t, int x, int y, const char* s,
                        uint16_t color, BangersSize size);
    // Total advance width of s at the given size, for centering —
    // same role as TFT_eSPI's textWidth().
    int bangersTextWidth(const char* s, BangersSize size);


    // Greedy word-wrap using the currently-set font's real measured
    // widths (not an assumed char width), so it stays correct even if
    // the font ever changes. No dynamic allocation -- lines[][48] is a
    // caller-owned fixed buffer, fine for the short-to-medium strings
    // this runs on (LOG's MORE INFO panel) -- a line is force-broken the moment it would
    // fill that buffer, independent of maxW, so a generous maxW on a
    // wide panel can't silently truncate a line mid-word. Returns how
    // many of the up-to-maxLines rows it actually filled; text that
    // doesn't fit even at maxLines is silently truncated rather than
    // dropped entirely -- the last row just runs long instead of
    // losing the rest of the sentence.
    uint8_t wrapText(TFT_eSPI& t, const char* text, int maxW,
                     char lines[][48], uint8_t maxLines);
    // The same, 80 letters to a row: running text on the large panels.
    uint8_t wrapText(TFT_eSPI& t, const char* text, int maxW,
                     char lines[][80], uint8_t maxLines);

    // Draw-time scratch, 2.5 KB, shared by things that are never drawn in
    // the same call: the INFO panel's rows, the detection card's rows, and
    // the alert card's colour tables. Each had
    // its own block before, 5.4 KB on a board with 37 KB free at boot.
    // scratchClaim() hands it over and remembers who has it. A holder that
    // keeps something in it between frames (the alert tables) asks
    // scratchHolder() first and rebuilds when it is not them any more.
    constexpr size_t SCRATCH_BYTES = 2560;
    uint8_t*    scratchClaim(const void* who);

    // Modal "MORE INFO" explanation panel -- shared by LOG's confirm
    // panel and ALERT's own MORE INFO button (the two screens are never
    // showing it at the same time, so one implementation is enough).
    // Squachy explains via a lightweight drawWaving() cameo, forced
    // into his talking-mouth animation and patrolling back and forth
    // across the panel, rather than standing still -- a one-shot
    // explanation still reads better with some life in it than a
    // static pose. typeName is a Bangers-font heading (e.g. "RING") --
    // pass nullptr to skip it, which the one-time RSSI/confidence
    // primer page does since it isn't about any one detection type.
    // w/h are the caller's own screen dimensions (not necessarily
    // t.width()/height() -- CYD35's two-pass half-height rendering
    // temporarily changes what those report via setViewport()).
    void drawInfoPanel(TFT_eSPI& t, int w, int h, uint32_t now,
                       const char* typeName, const char* text);
    bool infoPanelHitDismiss(int x, int y, int screenW, int screenH);
}
