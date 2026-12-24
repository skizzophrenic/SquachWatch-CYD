// SquachWatch-CYD — the SquachMesh consent gate. See include/ui_meshwarn.h.
#include "ui_meshwarn.h"

#if SQUACH_MESH

#include "theme.h"
#include "settings.h"
#include "detection.h"
#include <Arduino.h>

namespace {

// Written as paragraphs rather than one block so the wrap can breathe, and
// so the order is an argument: what goes out, what anybody can do with it,
// and which half of the feature is harmless.
//
// Every number here is real. 1.5 seconds is ADV_MS in detection.cpp; the
// address is the stable public one (see the note in include/squachmesh.h --
// it stays stable because ignoring a specific peer needs something stable to
// key on); the name and appearance are literally what the payload carries.
// If any of those change, this text is wrong and has to change with them.
//
// Messages added one line, and the rest got shorter to make room for it. A
// message's words are encrypted; the fact of sending one is not -- the frame
// rides in a scan response anyone can see for thirty seconds (SEND_MS in
// meshtalk.cpp). That is a real disclosure and it goes on this screen, not in
// a menu note somebody may never read.
const char* const PARAS[] = {
    "TRANSMIT broadcasts a Bluetooth advert every 1.5 seconds, carrying a fixed address that never changes and your Squachy's name and outfit.",
    "Anyone nearby with a scanner can log that address with a time and a place. Because it never changes, those sightings join up into a record of where you have been.",
    "The same trick this device warns you about.",
    "Messages are encrypted. That you sent one is not.",
    "DETECT only listens. It broadcasts nothing.",
};
const uint8_t PARA_N = sizeof(PARAS) / sizeof(PARAS[0]);

// The small screens read it a page at a time: whole paragraphs, as many as
// fit above the buttons.
uint8_t s_page = 0;

const int BTN_GAP = 18;
// Bigger on the large panels, where the rest of the screen grew with them.
int btnW() { return Theme::large() ? 120 : 92; }
int btnH() { return Theme::large() ? 36 : Theme::compact() ? 22 : 28; }

// Buttons sit a fixed distance off the bottom, and both drawing and hit
// testing come through here so they cannot drift apart -- the same reason
// every other two-part control in this codebase shares its geometry.
void buttonGeom(TFT_eSPI& t, int& yesX, int& noX, int& y) {
    const int w = t.width(), h = t.height();
    const int total = btnW() * 2 + BTN_GAP;
    yesX = (w - total) / 2;
    noX  = yesX + btnW() + BTN_GAP;
    // NO first there: it is where the cursor starts.
    if (Theme::compact()) { const int a = yesX; yesX = noX; noX = a; }
    // Inside the dialog window's bottom edge on the large panels (WIN_M).
    y    = h - btnH() - (Theme::large() ? 18 : Theme::compact() ? 4 : 10);
}

// The large panels: the same words in a Win95 dialog, black on grey, in
// front of the dimmed room. It is a system warning, so it looks like one,
// and dark text on a light face is the easiest thing on the board to read.
const int WIN_M = 8;
const uint16_t WARN_RED = 0xA000;

// Which page paragraph `p` is on, and how many there are.
uint8_t pageOf(TFT_eSPI& t, uint8_t p) {
    const int lineH = t.fontHeight() + 1, room = t.height() - btnH() - 6 - 32;
    int y = 0; uint8_t page = 0;
    char lines[8][48];
    for (uint8_t i = 0; i <= p && i < PARA_N; i++) {
        const int hgt = Theme::wrapText(t, PARAS[i], t.width() - 12, lines, 8) * lineH;
        if (y && y + hgt > room) { page++; y = 0; }
        if (i == p) return page;
        y += hgt + 3;
    }
    return page;
}
uint8_t pages(TFT_eSPI& t) { return (uint8_t)(pageOf(t, PARA_N - 1) + 1); }

void drawPaged(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    t.setTextWrap(false);
    t.setTextFont(1);
    t.setTextSize(1);
    const uint8_t n = pages(t);
    if (s_page >= n) s_page = 0;
    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);
    Theme::textPanel(t, 17, by - 3 - 17);
    char head[28];
    snprintf(head, sizeof head, "SQUACHMESH  %u OF %u", (unsigned)s_page + 1, (unsigned)n);
    Theme::titleStrip(t, head);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(6, 21);
    t.print("THIS MAKES YOU TRACKABLE");
    int y = 32;
    t.setTextColor(Theme::WHITE, Theme::BG);
    for (uint8_t p = 0; p < PARA_N; p++) {
        if (pageOf(t, p) != s_page) continue;
        char lines[8][48];
        const uint8_t k = Theme::wrapText(t, PARAS[p], w - 12, lines, 8);
        for (uint8_t i = 0; i < k; i++) { t.setCursor(6, y); t.print(lines[i]); y += t.fontHeight() + 1; }
        y += 3;
    }
    const bool last = s_page + 1 >= n;
    if (last) {
        t.setTextColor(Theme::CYAN, Theme::BG);
        t.setCursor(6, by - 14);
        t.print("Turn on SquachMesh?");
    }
    Theme::drawPageButton(t, noX,  by, btnW(), btnH(), "NO", false);
    Theme::drawPageButton(t, yesX, by, btnW(), btnH(), last ? "YES" : "NEXT", false);
    (void)h;
}

void drawAsWindow(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    const int wx = WIN_M, ww = w - 2 * WIN_M;
    int y = Theme::drawWin95Window(t, wx, WIN_M, ww, h - 2 * WIN_M, "SquachMesh");
    const int tx = wx + 12, tw = ww - 24;
    t.setTextWrap(false);

    t.setTextFont(1);
    t.setTextSize(2);
    t.setTextColor(WARN_RED, Theme::W95_FACE);
    t.setCursor(tx, y);
    t.print("THIS MAKES YOU TRACKABLE");
    y += t.fontHeight() + 8;

    Theme::bodyFontOn(t);
    int maxW = tw;
    if (maxW > 79 * t.textWidth("M")) maxW = 79 * t.textWidth("M");
    const int lineH = t.fontHeight() + 1;
    t.setTextColor(Theme::BLACK, Theme::W95_FACE);
    for (uint8_t p = 0; p < PARA_N; p++) {
        char lines[8][80];
        const uint8_t n = Theme::wrapText(t, PARAS[p], maxW, lines, 8);
        for (uint8_t i = 0; i < n; i++) {
            t.setCursor(tx, y);
            t.print(lines[i]);
            y += lineH;
        }
        y += 5;
    }

    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);
    // The question, in bold the way Win95 drew one: the same word twice, a
    // pixel apart.
    const char* q = "Turn on SquachMesh?";
    const int qx = (w - t.textWidth(q)) / 2, qy = by - t.fontHeight() - 8;
    t.setCursor(qx, qy);     t.print(q);
    t.setTextColor(Theme::BLACK);   // transparent: the second pass only thickens
    t.setCursor(qx + 1, qy); t.print(q);
    Theme::bodyFontOff(t);

    Theme::drawWin95Button(t, yesX, by, btnW(), btnH(), "YES", false);
    Theme::drawWin95Button(t, noX,  by, btnW(), btnH(), "NO",  false);
}

} // namespace

void uiMeshWarnInit(TFT_eSPI& t) {
    s_page = 0;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiMeshWarnTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();

    // Knocked back further than the menu behind it (110 against 128). This
    // screen is all small text and it has to be read, not glanced at.
    Theme::Palette saved = Theme::dimPaletteForOverlay(150);
    Theme::drawActiveBackground(t, now, 0, h, eng, advance);
    Theme::restorePalette(saved);
    Theme::dimRegion(t, 0, 0, w, h, 110);

    if (Theme::compact()) { drawPaged(t); return; }
    if (Theme::large()) { drawAsWindow(t); return; }

    t.setTextWrap(false);
    t.setTextSize(2);
    t.setTextColor(Theme::VAPOR_PINK, Theme::BG);
    t.setCursor(8, 6);
    t.print("SQUACHMESH");

    t.setTextSize(1);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(8, 26);
    t.print("THIS MAKES YOU TRACKABLE");

    // Theme::wrapText fills fixed 48-char rows, so the wrap width is capped
    // at what 47 characters occupy regardless of how wide the panel is. At
    // 320px the margins alone would allow 50, and the two extra characters
    // would be written past the end of the row.
    const int charW = t.textWidth("M");
    int maxW = w - 16;
    if (maxW > 47 * charW) maxW = 47 * charW;

    const int lineH = t.fontHeight() + 1;
    int y = 40;
    t.setTextColor(Theme::WHITE, Theme::BG);
    for (uint8_t p = 0; p < PARA_N; p++) {
        char lines[8][48];
        const uint8_t n = Theme::wrapText(t, PARAS[p], maxW, lines, 8);
        for (uint8_t i = 0; i < n; i++) {
            t.setCursor(8, y);
            t.print(lines[i]);
            y += lineH;
        }
        y += 4;                      // a gap between paragraphs, not a line
    }

    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);

    // The question sits with the buttons rather than at the top, so whatever
    // is being answered is the last thing read before answering it.
    t.setTextColor(Theme::CYAN, Theme::BG);
    const char* q = "Turn on SquachMesh?";
    t.setCursor((w - t.textWidth(q)) / 2, by - 14);
    t.print(q);

    // NO is not the quiet one. A consent dialog whose decline is styled as
    // the lesser option is doing the opposite of what it is for, so both are
    // ordinary system buttons and neither is preselected.
    Theme::drawPageButton(t, yesX, by, btnW(), btnH(), "YES", false);
    Theme::drawPageButton(t, noX,  by, btnW(), btnH(), "NO",  false);
}

bool uiMeshWarnNext(TFT_eSPI& t) {
    if (!Theme::compact() || s_page + 1 >= pages(t)) return false;
    s_page++;
    return true;
}

MeshWarnHit uiMeshWarnHitTest(TFT_eSPI& t, int x, int y) {
    int yesX, noX, by;
    buttonGeom(t, yesX, noX, by);
    const int SLOP = Theme::compact() ? 0 : 6;
    if (y < by - SLOP || y > by + btnH() + SLOP) return MeshWarnHit::NONE;
    if (x >= yesX - SLOP && x <= yesX + btnW() + SLOP) return MeshWarnHit::YES;
    if (x >= noX  - SLOP && x <= noX  + btnW() + SLOP) return MeshWarnHit::NO;
    return MeshWarnHit::NONE;
}

#endif // SQUACH_MESH
