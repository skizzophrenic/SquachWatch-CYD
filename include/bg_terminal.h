// SquachWatch-CYD -- the TERMINAL LOG background: a piece of theme.cpp, included once, inside namespace Theme.
// ---- XYZZY ----------------------------------------------------------------
// The magic word from the first adventure game. Every so often the terminal
// types it, large, either side of Squachy, and holds it for a few seconds.
// Tap it three times (three appearances) and consumeXyzzy() reports each
// one; the third is the YZZERD unlock.
//
// Either side of him, not centred like the banner below: he stands in the
// middle of this band and a centred word is behind him.
static const uint32_t XYZZY_SHOW_MS = 3500;
static const uint8_t  XYZZY_NEEDED  = 3;
static uint32_t s_xyzzyNextAt = 0, s_xyzzyStart = 0, s_xyzzyHitAt = 0;
// Where the word is RIGHT NOW, so a tap can find it -- same shape as the
// lodge and the eye: published every frame it is up, stale after 250 ms.
static int      s_xyzzyX[2] = { 0, 0 }, s_xyzzyY = 0, s_xyzzyHW = 0, s_xyzzyHH = 0;
static uint32_t s_xyzzyAt = 0;
static uint8_t  s_xyzzyTaps = 0, s_xyzzyPending = 0;

uint8_t consumeXyzzy() {
    const uint8_t n = s_xyzzyPending;
    s_xyzzyPending = 0;
    return n;
}

// Bring the word up now rather than on its own clock: the console's XYZZY
// command and the emulator, so the unlock can be tested without waiting.
void summonXyzzy() { if (!s_xyzzyStart) s_xyzzyNextAt = 1; }

static void drawXyzzy(TFT_eSPI& t, uint32_t now, int yStart, int bandH) {
    if (!s_xyzzyNextAt) s_xyzzyNextAt = now + (uint32_t)random(12000, 24000);
    if (!s_xyzzyStart) {
        if (pending(now, s_xyzzyNextAt)) return;
        s_xyzzyStart = now ? now : 1;
        s_xyzzyHitAt = 0;
    }
    const bool hit = s_xyzzyHitAt != 0;
    if (hit ? (now - s_xyzzyHitAt > 450) : (now - s_xyzzyStart > XYZZY_SHOW_MS)) {
        s_xyzzyStart  = 0;
        s_xyzzyHitAt  = 0;
        s_xyzzyNextAt = now + (uint32_t)random(14000, 28000);
        return;
    }
    const int w  = t.width();
    const int sz = (w >= 300) ? 2 : 1;
    const int cw = 6 * sz * 5, ch = 8 * sz;              // "XYZZY"
    const int cy = yStart + bandH / 3;
    // Tapped: it flashes inverted, then goes. Otherwise yellow on the dark,
    // with a cursor blinking after it, so it reads as typed.
    const uint16_t ink = hit ? BG : VAPOR_YELLOW, paper = hit ? VAPOR_YELLOW : BG;
    t.setTextSize(sz);
    t.setTextColor(ink, paper);
    for (uint8_t k = 0; k < 2; k++) {
        const int cx = k == 0 ? w / 5 : w - w / 5;
        t.fillRect(cx - cw / 2 - 4, cy - ch / 2 - 3, cw + 8 + 6 * sz, ch + 6, paper);
        t.drawRect(cx - cw / 2 - 4, cy - ch / 2 - 3, cw + 8 + 6 * sz, ch + 6, VAPOR_YELLOW);
        t.setCursor(cx - cw / 2, cy - ch / 2);
        t.print("XYZZY");
        if (!hit && ((now / 300) & 1)) t.fillRect(cx + cw / 2 + sz, cy - ch / 2, 5 * sz, ch, VAPOR_YELLOW);
        s_xyzzyX[k] = cx + 3 * sz;
    }
    t.setTextSize(1);
    if (!hit) {
        // Generous: it is a word to be poked at, not a target to be hit.
        s_xyzzyY = cy; s_xyzzyHW = cw / 2 + 4 + 3 * sz + 8; s_xyzzyHH = ch / 2 + 3 + 10;
        s_xyzzyAt = now ? now : 1;
    }
}

// Not a line of it is kept. Which one is where comes from how many have gone by,
// and what it says from its number.
static const uint8_t TERM_LINES = (SQW_BG_MAX_W >= 600) ? 40 : 20;
namespace bgst_term { struct State { uint32_t from = 0; }; }

static void termLine(KitPen& pen, int x, int y, uint32_t n, int fade) {
    static const char VERBS[10][6]  = { "INIT", "PROBE", "SCAN", "MOUNT", "AUTH", "PARSE", "TRACE", "PING", "SYNC", "LOAD" };
    static const char NOUNS[10][10] = { "kernel", "rf-stack", "node", "socket", "buffer", "daemon", "cache", "uplink", "packet", "handshake" };
    static const char TAILS[7][6]   = { "OK", "DONE", "0x", "READY", "--", "FAIL", "..." };
    static const char EGGS[] = "SQUACHY WAS HERE\0// TODO: catch bigfoot\0sudo make me a squachwich\0ACCESS: GRANTED (nice)\0root@squachwatch: <3\0you found the secret line";
    const uint8_t bg = c8of(BG);
    const uint32_t h = kitHash(n);
    if (h % 45u == 0) { pen.text(x, y, kitNth(EGGS, (h >> 8) % 6u), c8of(VAPOR_PINK), bg); return; }
    const uint8_t c = blend8(BG, GREEN, fade);
    const uint32_t tail = (h >> 16) % 7u;
    pen.text(x, y, VERBS[(h >> 6) % 10u], c, bg);
    pen.text(x + 36, y, NOUNS[(h >> 12) % 10u], c, bg);
    pen.text(x + 96, y, TAILS[tail], c, bg);
    if (tail == 2) for (int i = 0; i < 2; i++) pen.letter(x + 108 + i * 6, y, "0123456789ABCDEF"[h >> (28 - i * 4) & 15], c, bg);
}

void drawTerminalLog(TFT_eSPI& t, uint32_t now, int yStart, int yEnd) {
    now = kitBeat(now);
    bgst_term::State& S = bgState<bgst_term::State>(BGS_TERMINAL);
    KitPen pen(t);
    const int w = pen.w, bandH = yEnd - yStart;
    if (bandH < 20) return;
    const int vis = bandH / 9 < TERM_LINES ? bandH / 9 : TERM_LINES, nCols = TERM_LINES > 20 && w >= 600 ? 3 : 2;
    const uint32_t at = now / 200u;
    if (!S.from) S.from = at ? at : 1;
    t.fillRect(0, yStart, w, bandH, BG);
    // Five lines a second. The other columns miss a beat now and then, so that
    // they are never quite in step, and still all move in the same frame.
    for (int k = 0; k < nCols; k++) {
        const uint32_t miss = k ? 9u - (uint32_t)k * 2u : 0u, n = miss ? at - at / miss : at, n0 = miss ? S.from - S.from / miss : S.from;
        for (int i = 0; i < vis && (uint32_t)i <= n - n0; i++) termLine(pen, k * w / nCols + 4, yStart + i * 9, (n - (uint32_t)i) * 4u + (uint32_t)k, 255 - i * (255 / vis));
        if (k) pen.tall(k * w / nCols, yStart, bandH, blend8(BG, GREEN, 60));
    }
    static bool     flashOn = false;
    static uint32_t flashStart = 0, flashNextAt = 0;
    static uint8_t  flashLine = 0;
    static bool     flashInited = false;
    static const char* const FLASH_LINES[] = {
        "ACCESS GRANTED", "INTRUSION DETECTED", "CONNECTION ESTABLISHED",
        "ROOT SHELL OPEN", "TRACE COMPLETE",
    };
    if (!flashInited) { flashNextAt = now + (uint32_t)random(6000, 14000); flashInited = true; }
    if (!flashOn && due(now, flashNextAt)) {
        flashOn = true;
        flashStart = now;
        flashLine = (uint8_t)random(0, 5);
    }
    if (flashOn) {
        if (now - flashStart < 900) {
            uint16_t col = ((now / 120) % 2) ? GREEN : blend(BG, GREEN, 150);
            t.fillRect(0, yStart + bandH / 2 - 6, w, 12, BG);
            t.setTextSize(1);
            t.setTextColor(col, BG);
            int mw = t.textWidth(FLASH_LINES[flashLine]);
            t.setCursor((w - mw) / 2, yStart + bandH / 2 - 4);
            t.print(FLASH_LINES[flashLine]);
        } else {
            flashOn = false;
            flashNextAt = now + (uint32_t)random(9000, 20000);
        }
    }

    // The magic word, over everything else the terminal has up.
    drawXyzzy(t, now, yStart, bandH);
}
