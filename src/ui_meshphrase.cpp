// SquachWatch-CYD — the SquachMesh phrase screen. See include/ui_meshphrase.h.
#include "ui_meshphrase.h"
#include "mesh_ui.h"

#if SQUACH_MESH
#include "theme.h"
#include "meshtalk.h"
#include "meshmsg.h"
#include "settings.h"
#include "detection.h"
#include <Arduino.h>
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace {

enum class Mode : uint8_t { SHOW, ROLLED, PICK, STRETCH };

using MeshUi::Rect;
inline bool inRect(const Rect& r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

Mode        s_mode = Mode::SHOW;
bool        s_done = false;
uint16_t    s_rolled[MeshMsg::PHRASE_WORDS];
uint16_t    s_picked[MeshMsg::PHRASE_WORDS];
uint8_t     s_pickN = 0;
char        s_letter = 0;              // 0 = choosing a letter; else choosing its word
char        s_pending[MeshMsg::PHRASE_TEXT_MAX];
bool        s_stretchShown = false;
const char* s_status = nullptr;
uint16_t    s_statusCol = 0;

// Filled by the draw, read by the touch -- one computation, so the two cannot
// disagree about where anything is.
Rect     s_btn[3];
bool     s_btnOn[3] = { false, false, false };
Rect     s_letterRect[26];
bool     s_letterOn[26] = { false };
Rect     s_wordRect[18];
uint16_t s_wordIdx[18];
uint8_t  s_wordN = 0;

// Which letters start at least one word. The list never changes, so this is
// worked out once, the first time the picker opens.
uint8_t  s_letterWords[26];
bool     s_lettersCounted = false;

Rect s_showRow = { 0, 0, 0, 0 };   // the SHOW PHRASE button, when drawn
uint32_t s_rollAt = 0;             // when the last ROLL was pressed: the words spin
int btnH() { return Theme::compact() ? 20 : Theme::large() ? 44 : 34; }
int barY(TFT_eSPI& t) { return MeshUi::bar(t, 0, 1).y; }

// Up to three buttons sharing the bottom of the screen. The first is BACK.
void chrome(TFT_eSPI& t, const char* l, const char* m, const char* r) {
    const char* labels[3] = { l, m, r };
    int n = 0, k = 0;
    for (int i = 0; i < 3; i++) n += labels[i] != nullptr;
    if (n < 2) n = 2;                       // BACK alone keeps to its corner
    for (int i = 0; i < 3; i++) {
        s_btnOn[i] = labels[i] != nullptr;
        if (!s_btnOn[i]) continue;
        s_btn[i] = MeshUi::bar(t, (uint8_t)k++, (uint8_t)n);
        MeshUi::button(t, s_btn[i], labels[i]);
    }
}

// Body text in a column, stopping short of the buttons if it must.
int para(TFT_eSPI& t, int x, int y, int maxW, const char* text, uint16_t col) {
    MeshUi::textOn(t);
    t.setTextColor(col);
    // Theme::wrapText fills 48-character rows; cap the width at 47 of them.
    if (maxW > 47 * t.textWidth("M")) maxW = 47 * t.textWidth("M");
    char lines[9][48];
    const uint8_t n = Theme::wrapText(t, text, maxW, lines, 9);
    for (uint8_t i = 0; i < n && y + t.fontHeight() < barY(t); i++) {
        t.setCursor(x, y);
        t.print(lines[i]);
        y += t.fontHeight() + (t.fontHeight() < 12 ? 2 : 0);
    }
    t.setTextFont(1);
    return y;
}
// Squachy, in what is left under the words.
void him(TFT_eSPI& t, uint32_t now, int x, int y, int w) {
    const int room = barY(t) - 4 - y;
    if (room < 44 || Settings::serious()) return;
    const float k = std::min(std::min(room / 66.0f, w / 62.0f), 2.4f);
    MeshUi::stand(t, nullptr, x + w / 2, barY(t) - 4, now, k);
}

// The five words as five plates, numbered: read out loud, the numbers are what
// stop two people agreeing on the right words in the wrong order. What there is
// to say about them goes beside, or underneath when the panel stands up.
struct Page { int x, y, w; };
Page plates(TFT_eSPI& t, const char* name, const char* const* words, uint32_t now) {
    static const char* const NONE[MeshMsg::PHRASE_WORDS] = { "", "", "", "", "" };
    const int w = t.width(), top = MeshUi::headH() + 5;
    const bool port = t.height() > w;
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, name, nullptr, Theme::BI_SQUAD);
    const int room = port ? (barY(t) - top) * 6 / 10 : barY(t) - 3 - top;
    int ph = room / MeshMsg::PHRASE_WORDS - 3;
    if (ph > 76) ph = 76;
    const int pw = port ? w - 8 : w * 58 / 100, nb = ph < 40 ? ph : 40;
    for (int i = 0; i < MeshMsg::PHRASE_WORDS; i++) {
        const int y = top + i * (ph + 3);
        const char* word = (words ? words : NONE)[i];
        // A new phrase spins like a fruit machine and stops from the top down.
        const bool spin = s_rollAt && now - s_rollAt < 260u + i * 150u;
        if (spin) word = MeshMsg::WORDS[(now / 55 * 7 + i * 31) % MeshMsg::WORD_N];
        MeshUi::key(t, 4, y, pw, ph, word, false, *word == '-' ? Theme::W95_SHADOW : spin ? Theme::VAPOR_PURPLE : Theme::VAPOR_YELLOW, 3, nb);
        t.fillRoundRect(4, y, nb, ph, ph < 16 ? 3 : 6, Theme::blend(Theme::VAPOR_PINK, Theme::CYAN, i * 63));
        const char num[2] = { (char)('1' + i), 0 };
        t.setTextSize(ph > 22 ? 2 : 1);
        t.setTextColor(Theme::BLACK);
        t.setCursor(4 + (nb - t.textWidth(num)) / 2, y + (ph - t.fontHeight()) / 2 + 1);
        t.print(num);
    }
    t.setTextSize(1);
    if (port) return { 8, top + MeshMsg::PHRASE_WORDS * (ph + 3) + 3, w - 16 };
    return { pw + 12, top, w - pw - 18 };
}

const char* const SAY_SHOWN = "Say these only to people you trust.", *const SAY_HIDDEN = "New members join with ADD, in person.",
          * const SAY_NONE = "Five words your squad shares.";

void drawShow(TFT_eSPI& t, uint32_t now) {
    s_showRow = { 0, 0, 0, 0 };
    s_rollAt = 0;
    const bool ok = MeshTalk::selfTestOk();
    if (MeshTalk::havePhrase()) {
        char buf[MeshMsg::PHRASE_TEXT_MAX];
        snprintf(buf, sizeof buf, "%s", MeshTalk::phrase());
        const char* words[MeshMsg::PHRASE_WORDS] = { "", "", "", "", "" };
        int n = 0;
        for (char* p = buf; *p && n < MeshMsg::PHRASE_WORDS;) {
            words[n++] = p;
            while (*p && *p != ' ') p++;
            if (*p) *p++ = '\0';
        }
        // With SHOW PHRASE off the words are never printed: the squad grows
        // by ADD TO SQUAD only, from this board's side.
        const bool shown = Settings::phraseShown();
        static const char* const DASHES[MeshMsg::PHRASE_WORDS] = { "-----", "-----", "-----", "-----", "-----" };
        const Page p = plates(t, "SQUAD PHRASE", shown ? words : DASHES, now);
        // The switch, an eye that opens and shuts.
        const int bh = btnH() + (t.height() < 200 ? 0 : 6);
        s_showRow = { (int16_t)(p.x - 4), (int16_t)p.y, (int16_t)(p.w + 8), (int16_t)bh };
        MeshUi::key(t, s_showRow.x, p.y, s_showRow.w, bh, shown ? "SHOWN" : "HIDDEN", shown, 0, 2, 34);
        const int ex = s_showRow.x + 20, ey = p.y + bh / 2;
        const uint16_t ec = shown ? Theme::BLACK : Theme::W95_LIGHT, eb = shown ? Theme::CYAN : MeshUi::face();
        if (shown) { t.fillEllipse(ex, ey, 11, 6, ec); t.fillCircle(ex, ey, 4, eb); t.fillCircle(ex, ey, 2, ec); }
        else { t.fillEllipse(ex, ey - 2, 11, 6, ec); t.fillEllipse(ex, ey - 4, 11, 6, eb); for (int k = -1; k < 2; k++) t.drawLine(ex + k * 6, ey + 4, ex + k * 8, ey + 8, ec); }
        const int y = para(t, p.x, p.y + bh + 6, p.w, s_status ? s_status : shown ? SAY_SHOWN : SAY_HIDDEN, s_status ? s_statusCol : Theme::WHITE);
        him(t, now, p.x, y, p.w);
    } else {
        const Page p = plates(t, "SQUAD PHRASE", nullptr, now);
        const int y = para(t, p.x, p.y + 2, p.w, ok ? SAY_NONE
                                                      : "Messages are off: this build failed its own lock test when it started.", ok ? Theme::WHITE : Theme::RED);
        if (ok) him(t, now, p.x, para(t, p.x, y + 5, p.w, s_status ? s_status : "ROLL makes one up. ENTER takes a friend's.", s_status ? s_statusCol : Theme::CYAN), p.w);
    }
    // No way to make a key on a build whose crypto failed the self-test.
    chrome(t, "[ BACK ]", ok ? "[ ROLL ]" : nullptr, ok ? "[ ENTER ]" : nullptr);
}

void drawRolled(TFT_eSPI& t, uint32_t now) {
    const char* words[MeshMsg::PHRASE_WORDS];
    for (int i = 0; i < MeshMsg::PHRASE_WORDS; i++) words[i] = MeshMsg::WORDS[s_rolled[i]];
    const Page p = plates(t, "NEW PHRASE", words, now);
    const int y = para(t, p.x, p.y + 2, p.w, "Read these to your friend.", Theme::WHITE);
    him(t, now, p.x, para(t, p.x, y + 5, p.w, "On theirs: PHRASE, ENTER, same order.", Theme::CYAN), p.w);
    chrome(t, "[ CANCEL ]", "[ REROLL ]", "[ USE ]");
}

void countLetters() {
    if (s_lettersCounted) return;
    uint16_t tmp[18];
    for (int i = 0; i < 26; i++)
        s_letterWords[i] = MeshMsg::wordsStartingWith((char)('A' + i), tmp, 18);
    s_lettersCounted = true;
}

// The phrase so far, five little plates: the words already chosen, the one
// being chosen (its letter, once there is one), and the ones to go.
void progress(TFT_eSPI& t, int y, int h) {
    const int w = t.width() - 8, kw = (w + 3) / MeshMsg::PHRASE_WORDS - 3;
    const char cur[3] = { s_letter ? s_letter : '?', s_letter ? '_' : '\0', '\0' };
    uint8_t size = 1;
    for (int i = 0; i < s_pickN; i++) size = std::min(size, MeshUi::fit(t, MeshMsg::WORDS[s_picked[i]], kw, h, size));
    for (int i = 0; i < MeshMsg::PHRASE_WORDS; i++)
        MeshUi::key(t, 4 + i * (w + 3) / MeshMsg::PHRASE_WORDS, y, kw, h, i < s_pickN ? MeshMsg::WORDS[s_picked[i]] : i == s_pickN ? cur : "",
                    i == s_pickN, i == s_pickN ? Theme::VAPOR_PINK : i < s_pickN ? Theme::VAPOR_YELLOW : 0, size);
}

// Picking is two steps, and only one of them is on screen at a time: the
// alphabet, then that letter's words. The first version showed the five
// slots, all 26 letters and up to eighteen words at once, which made every
// one of them too small to hit reliably with a finger on a resistive panel.
// Splitting them gives each step the whole screen.
void drawPick(TFT_eSPI& t, uint32_t now) {
    const int w = t.width();
    const bool port = t.height() > w;
    const int M = 4, G = 4, avail = w - 2 * M;
    char tb[20];
    snprintf(tb, sizeof tb, "WORD %u OF 5", (unsigned)(s_pickN + 1));
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, tb, nullptr, Theme::BI_SQUAD);
    const int ph = t.height() < 200 ? 11 : Theme::large() ? 24 : 18, top = MeshUi::headH() + ph + 6, gridH = barY(t) - 4 - top;
    progress(t, MeshUi::headH() + 3, ph);

    s_wordN = 0;
    for (bool& on : s_letterOn) on = false;

    if (!s_letter) {
        // The alphabet, as big as it will go. The short last row is centred,
        // so Z does not sit alone in a corner.
        countLetters();
        const int cols = port ? 5 : 7, rows = (26 + cols - 1) / cols;
        const int lw = (avail - (cols - 1) * G) / cols;
        const int lh = (gridH - (rows - 1) * G) / rows;
        for (int i = 0; i < 26; i++) {
            const int r = i / cols, c = i % cols;
            const int inRow = (26 - r * cols) < cols ? 26 - r * cols : cols;
            const int x = M + (cols - inRow) * (lw + G) / 2 + c * (lw + G);
            const int y = top + r * (lh + G);
            s_letterRect[i] = { (int16_t)x, (int16_t)y, (int16_t)lw, (int16_t)lh };
            // A letter no word starts with is drawn, so the alphabet still
            // reads as one, but cannot be pressed.
            s_letterOn[i] = s_letterWords[i] > 0;
            const char s[2] = { (char)('A' + i), '\0' };
            MeshUi::key(t, x, y, lw, lh, s, false, s_letterOn[i] ? Theme::WHITE : MeshUi::face(120), 4);
        }
        return;
    }

    // That letter's words. At most 18 of them -- test/meshmsg_test.cpp holds
    // the list to that -- which is six rows of three in landscape and nine of
    // two in portrait, at twice the size the combined screen could afford.
    // Fewer words get taller keys, up to a limit that keeps them looking like
    // a list rather than a column of slabs.
    s_wordN = MeshMsg::wordsStartingWith(s_letter, s_wordIdx, 18);
    const int cols = port ? 2 : 3;
    const int rows = (s_wordN + cols - 1) / cols;
    const int gw = (avail - (cols - 1) * G) / cols;
    int gh = rows ? (gridH - (rows - 1) * G) / rows : gridH;
    if (gh > (Theme::large() ? 56 : 40)) gh = Theme::large() ? 56 : 40;
    uint8_t size = 3;                                  // the same letters for all of them
    for (uint8_t i = 0; i < s_wordN; i++)
        while (size > 1 && (t.setTextSize(size), t.textWidth(MeshMsg::WORDS[s_wordIdx[i]]) > gw - 8 || t.fontHeight() > gh)) size--;
    for (uint8_t i = 0; i < s_wordN; i++) {
        const int x = M + (i % cols) * (gw + G), y = top + (i / cols) * (gh + G);
        s_wordRect[i] = { (int16_t)x, (int16_t)y, (int16_t)gw, (int16_t)gh };
        MeshUi::key(t, x, y, gw, gh, MeshMsg::WORDS[s_wordIdx[i]], false, 0, size);
    }
}

// One step back, whatever the last step was: from a letter's words to the
// alphabet; from the alphabet to the previous word's list, with that word
// taken off; from the very start, out.
void pickBack() {
    if (s_letter) { s_letter = 0; return; }
    if (s_pickN) {
        s_pickN--;
        s_letter = MeshMsg::WORDS[s_picked[s_pickN]][0];
        return;
    }
    s_mode = Mode::SHOW;
}

// Measured: 2.75 s at MeshMsg::ITERS on an ESP32. Said plainly, because the
// screen does not move while it runs and a frozen screen with no warning looks
// like a crash.
void drawStretch(TFT_eSPI& t) {
    const char* words[MeshMsg::PHRASE_WORDS];
    char buf[MeshMsg::PHRASE_TEXT_MAX];
    snprintf(buf, sizeof buf, "%s", s_pending);
    int n = 0;
    for (char* p = strtok(buf, " "); p && n < MeshMsg::PHRASE_WORDS; p = strtok(nullptr, " ")) words[n++] = p;
    while (n < MeshMsg::PHRASE_WORDS) words[n++] = "";
    const Page p = plates(t, "MAKING YOUR KEY", words, 0);
    const int y = para(t, p.x, p.y + 2, p.w, "The screen stops for three seconds.", Theme::WHITE);
    para(t, p.x, y + 5, p.w, "Slow on purpose: anybody guessing waits too.", Theme::CYAN);
}

void startStretch() {
    s_mode = Mode::STRETCH;
    s_stretchShown = false;
}

uint16_t wordIndex(const char* w) {
    for (uint16_t i = 0; i < MeshMsg::WORD_N; i++)
        if (!strcmp(MeshMsg::WORDS[i], w)) return i;
    return 0;
}

} // namespace

void uiMeshPhraseInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_mode   = Mode::SHOW;
    s_done   = false;
    s_status = nullptr;
    s_pickN  = 0;
    s_letter = 0;
}

bool uiMeshPhraseDone() { return s_done; }

void uiMeshPhraseTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    (void)eng; (void)advance;

    // The stretch blocks for about a second. It runs on the tick AFTER the
    // "stretching" frame has been drawn and pushed, so the screen says what
    // it is doing instead of freezing on whatever was there.
    if (s_mode == Mode::STRETCH && s_stretchShown) {
        const bool ok = MeshTalk::setPhrase(s_pending);
        s_status    = ok ? "Phrase set. Messages use it now." : "Could not set the phrase.";
        s_statusCol = ok ? Theme::GREEN : Theme::RED;
        s_mode      = Mode::SHOW;
    }

    for (bool& b : s_btnOn) b = false;
    switch (s_mode) {
        case Mode::SHOW:    drawShow(t, now); break;
        case Mode::ROLLED:  drawRolled(t, now); break;
        case Mode::PICK:    drawPick(t, now); chrome(t, "[ BACK ]", nullptr, "[ CANCEL ]"); break;
        case Mode::STRETCH: drawStretch(t); s_stretchShown = true; break;
    }
}

void uiMeshPhraseTouch(int x, int y) {
    int b = -1;
    for (int i = 0; i < 3; i++) if (s_btnOn[i] && inRect(s_btn[i], x, y)) b = i;

    switch (s_mode) {
        case Mode::SHOW:
            if (s_showRow.w && inRect(s_showRow, x, y)) { Settings::togglePhraseShown(); return; }
            if (b == 0) s_done = true;
            else if (b == 1) { MeshTalk::rollPhrase(s_rolled); s_status = nullptr; s_mode = Mode::ROLLED; s_rollAt = millis(); }
            else if (b == 2) { s_pickN = 0; s_letter = 0; s_status = nullptr; s_mode = Mode::PICK; }
            break;
        case Mode::ROLLED:
            if (b == 0) s_mode = Mode::SHOW;
            else if (b == 1) { MeshTalk::rollPhrase(s_rolled); s_rollAt = millis(); }
            else if (b == 2 && MeshMsg::phraseText(s_rolled, s_pending, sizeof s_pending)) startStretch();
            break;
        case Mode::PICK:
            if (b == 0) { pickBack(); return; }
            if (b == 2) { s_mode = Mode::SHOW; return; }
            // Only the step on screen answers: its rects are the only ones
            // this frame filled in.
            if (!s_letter) {
                for (int i = 0; i < 26; i++)
                    if (s_letterOn[i] && inRect(s_letterRect[i], x, y)) { s_letter = (char)('A' + i); return; }
                return;
            }
            for (uint8_t i = 0; i < s_wordN; i++) {
                if (!inRect(s_wordRect[i], x, y)) continue;
                s_picked[s_pickN++] = s_wordIdx[i];
                s_letter = 0;
                if (s_pickN == MeshMsg::PHRASE_WORDS &&
                    MeshMsg::phraseText(s_picked, s_pending, sizeof s_pending)) startStretch();
                return;
            }
            break;
        case Mode::STRETCH:
            break;                             // nothing to press while it runs
    }
}

void uiMeshPhraseDemo(uint8_t mode) {
    if (mode == 1) {
        MeshTalk::rollPhrase(s_rolled);
        s_mode = Mode::ROLLED;
    } else if (mode == 2 || mode == 3) {
        // 2 is the word step, 3 the letter step, both two words in.
        s_picked[0] = wordIndex("GIBSON");
        s_picked[1] = wordIndex("MOTHMAN");
        s_pickN  = 2;
        s_letter = mode == 2 ? 'P' : 0;
        s_mode   = Mode::PICK;
    } else {
        s_mode = Mode::SHOW;
    }
}


uint8_t uiMeshPhraseStopRects(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](const Rect& r) { if (r.w > 0 && r.h > 0 && n < cap) { rx[n] = r.x; ry[n] = r.y; rw[n] = r.w; rh[n] = r.h; n++; } };
    if (s_mode == Mode::SHOW) add(s_showRow);
    if (s_mode == Mode::PICK) {
        for (uint8_t i = 0; i < 26; i++) if (s_letterOn[i]) add(s_letterRect[i]);
        for (uint8_t i = 0; i < s_wordN && i < 18; i++) add(s_wordRect[i]);
    }
    for (uint8_t i = 0; i < 3; i++) if (s_btnOn[i]) add(s_btn[i]);
    return n;
}

bool uiMeshPhraseBackRect(int16_t& x, int16_t& y, int16_t& w, int16_t& h) {
    if (!s_btnOn[0] || s_btn[0].w <= 0) return false;   // the first button is always BACK
    x = s_btn[0].x; y = s_btn[0].y; w = s_btn[0].w; h = s_btn[0].h; return true;
}

#endif // SQUACH_MESH
