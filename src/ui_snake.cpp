// SquachWatch-CYD -- SNAKE. See include/ui_snake.h.
#include "ui_snake.h"
#include "theme.h"
#include <Arduino.h>
#include <esp_system.h>
#include <stdio.h>

// ---- shared bits ----------------------------------------------------------------
static void page(TFT_eSPI& t, const char* title, const char* strip) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, strip);
    t.setTextWrap(false);
}
// The bottom bar: one button here.
static void bar(TFT_eSPI& t, const char* a) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    Theme::drawButton(t, g.x[0], g.y, g.w[0], g.h, a, false);
}
static int barHit(TFT_eSPI& t, int x, int y) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    if (y < g.y) return -1;
    for (int k = 0; k < 3; k++) if (x >= g.x[k] && x < g.x[k] + g.w[k]) return k;
    return -1;
}
static int barTop(TFT_eSPI& t) { return Theme::computeButtonBar(t.width(), t.height()).y; }

// ---- SNAKE -----------------------------------------------------------------------------------
static const int SN_MAX = 160;
static int8_t  s_sx[SN_MAX], s_sy[SN_MAX];
static int     s_len = 0, s_dir = 0, s_nextDir = 0;   // 0 right, 1 down, 2 left, 3 up
static int8_t  s_fx = 0, s_fy = 0;
static int     s_gw = 0, s_gh = 0, s_cell = 0, s_ox = 0, s_oy = 0;
static uint32_t s_step = 0;
static bool    s_over = false;
static uint16_t s_score = 0, s_best = 0;

static bool onSnake(int x, int y, int from) {
    for (int i = from; i < s_len; i++) if (s_sx[i] == x && s_sy[i] == y) return true;
    return false;
}
static void food() {
    for (int k = 0; k < 200; k++) {
        const int x = (int)(esp_random() % (uint32_t)s_gw), y = (int)(esp_random() % (uint32_t)s_gh);
        if (!onSnake(x, y, 0)) { s_fx = (int8_t)x; s_fy = (int8_t)y; return; }
    }
}
void uiSnakeInit(TFT_eSPI& t, uint32_t now) {
    const int top = 26, bottom = barTop(t) - 4;
    s_cell = t.width() >= 400 ? 14 : 10;
    s_gw = (t.width() - 8) / s_cell; s_gh = (bottom - top) / s_cell;
    s_ox = (t.width() - s_gw * s_cell) / 2; s_oy = top;
    s_len = 4; s_dir = s_nextDir = 0; s_over = false; s_score = 0;
    for (int i = 0; i < s_len; i++) { s_sx[i] = (int8_t)(s_gw / 2 - i); s_sy[i] = (int8_t)(s_gh / 2); }
    food();
    s_step = now;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}
void uiSnakeTick(TFT_eSPI& t, uint32_t now) {
    if (!s_over && now - s_step >= 140) {
        s_step = now;
        s_dir = s_nextDir;
        int nx = s_sx[0] + (s_dir == 0) - (s_dir == 2), ny = s_sy[0] + (s_dir == 1) - (s_dir == 3);
        if (nx < 0 || ny < 0 || nx >= s_gw || ny >= s_gh || onSnake(nx, ny, 0)) {
            s_over = true;
            if (s_score > s_best) s_best = s_score;
        } else {
            const bool eat = nx == s_fx && ny == s_fy;
            if (eat && s_len < SN_MAX) s_len++;
            for (int i = s_len - 1; i > 0; i--) { s_sx[i] = s_sx[i - 1]; s_sy[i] = s_sy[i - 1]; }
            s_sx[0] = (int8_t)nx; s_sy[0] = (int8_t)ny;
            if (eat) { s_score++; food(); }
        }
    }
    char title[32]; snprintf(title, sizeof title, ">> SNAKE  %u <<", (unsigned)s_score);
    page(t, title, "ARCADE");
    t.drawRect(s_ox - 1, s_oy - 1, s_gw * s_cell + 2, s_gh * s_cell + 2, Theme::PURPLE);
    t.fillRect(s_ox + s_fx * s_cell + 1, s_oy + s_fy * s_cell + 1, s_cell - 2, s_cell - 2, Theme::RED);
    for (int i = 0; i < s_len; i++)
        t.fillRect(s_ox + s_sx[i] * s_cell + 1, s_oy + s_sy[i] * s_cell + 1, s_cell - 2, s_cell - 2, i ? Theme::GREEN : Theme::CYAN);
    if (s_over) {
        t.setTextSize(2); t.setTextColor(Theme::AMBER, Theme::BG);
        const char* a = "GAME OVER";
        t.setCursor((t.width() - t.textWidth(a)) / 2, s_oy + s_gh * s_cell / 2 - 16); t.print(a);
        t.setTextSize(1); t.setTextColor(Theme::WHITE, Theme::BG);
        char b[40]; snprintf(b, sizeof b, "SCORE %u   BEST %u   TAP TO PLAY", (unsigned)s_score, (unsigned)s_best);
        t.setCursor((t.width() - t.textWidth(b)) / 2, s_oy + s_gh * s_cell / 2 + 6); t.print(b);
    }
    bar(t, "BACK");
}
bool uiSnakeTap(TFT_eSPI& t, int x, int y, uint32_t now) {
    if (barHit(t, x, y) == 0) return true;
    if (y >= barTop(t)) return false;
    if (s_over) { uiSnakeInit(t, now); return false; }
    // Toward the side of the head the tap is on, across the way it is going.
    const int hx = s_ox + s_sx[0] * s_cell + s_cell / 2, hy = s_oy + s_sy[0] * s_cell + s_cell / 2;
    const int dx = x - hx, dy = y - hy;
    int want;
    if (s_dir == 0 || s_dir == 2) want = dy > 0 ? 1 : 3;
    else                          want = dx > 0 ? 0 : 2;
    if ((want + 2) % 4 != s_dir) s_nextDir = want;
    return false;
}
