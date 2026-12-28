// SquachWatch-CYD - NEWSROOM: Kittens, front on (the owner's art of her,
// yelling and pointing at you). One picture, shared by every scene she is in:
// the Max Headroom interruption, the end of WHAT TO DO, the call-in line, and
// her call into [sw]'s call-in hour.
#pragma once
#include "kittens_front.h"
#include "kittens_jaw.h"
#include <ctype.h>

// Kittens, front on, from her portrait: sc is the size of one of her pixels.
// jaw 0 is the art, wide open; 1, 2 and 3 slide her jaw up to shut.
void kittensFront(TFT_eSPI& t, int cx, int by, float sc, int jaw = 0) {
    const int x0 = cx - (int)(KITTENS_FRONT_W * sc / 2), y0 = by - (int)(KITTENS_FRONT_H * sc);
    const uint8_t* art = Shelf::g_base; if (!art) return;
    art += Shelf::KITTENS_FRONT;
    const uint8_t* patch = jaw >= 1 && jaw <= 3 ? KITTENS_JAW[jaw - 1] : nullptr;
    for (int y = 0; y < KITTENS_FRONT_H; y++) {
        const int sy = y0 + (int)(y * sc), sh = y0 + (int)((y + 1) * sc) - sy, py = y - KITTENS_JAW_Y;
        if (sy >= H) break;
        if (sh < 1) continue;
        const bool jawRow = patch && py >= 0 && py < KITTENS_JAW_H;
        uint8_t was = 0; int from = 0;      // a run of one colour at a time, and where it began
        for (int x = 0; x <= KITTENS_FRONT_W; x++) {
            uint8_t i = 0;
            if (x < KITTENS_FRONT_W) {
                const int px = x - KITTENS_JAW_X;
                const uint8_t b = jawRow && px >= 0 && px < KITTENS_JAW_W ? patch[(py * KITTENS_JAW_W + px) >> 1] : art[(y * KITTENS_FRONT_W + x) >> 1];
                i = (x & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
            }
            if (i == was) continue;
            const int sx = x0 + (int)(x * sc);
            if (was) t.fillRect(from, sy, sx - from, sh, KITTENS_FRONT_PAL[was]);
            was = i; from = sx;
        }
    }
}

// ---- Kittens talking (E5 in the Kittens Mouth Lab, picked 2026-12-19) --------------------------
// Her jaw follows the letters of her line: vowels open it, O and U round
// it, M, B and P press it shut, the rest half. It moves a step at a time,
// never jumping. Her whole head talks too: it dips with the open mouth,
// deeper on the punch words (the last one, or one with ! or ?), nods
// forward at each vowel, bobs up once when she's done, then breathes.
struct KitTalk { int8_t jaw = 3, dy = 0; uint32_t dyT = 0; };
KitTalk s_kit;

// Milliseconds a letter, so a line fits the time it has; between 28 and 62.
uint16_t kitPer(const char* s, uint32_t room) {
    const uint32_t n = (uint32_t)strlen(s) + 1, p = room / n;
    return (uint16_t)(p < 28 ? 28 : p > 62 ? 62 : p);
}

// How long a character takes to say: a letter, a space or an apostrophe one
// beat; punctuation three, a breath.
inline int32_t kitBeat(char c, uint16_t per) {
    const bool letter = isalnum((unsigned char)c);
    return (letter || c == ' ' || c == '\'' || c == '-') ? per : per * 3;
}
// How many characters of s are said by ms: type a caption out with this and
// it keeps time with her mouth.
size_t kitShown(const char* s, int32_t ms, uint16_t per) {
    if (!s || ms < 0) return 0;
    int32_t at = 0; size_t i = 0;
    for (; s[i]; i++) { if (ms < at) break; at += kitBeat(s[i], per); }
    return i;
}
// How open a letter wants her mouth: 0 wide, 1 half, 2 round, 3 shut.
inline int kitShape(char c) {
    c = (char)toupper((unsigned char)c);
    if (strchr("AEIY", c)) return 0;
    if (strchr("OUW", c)) return 2;
    if (strchr("MBP", c)) return 3;
    if (c == ' ') return 2;
    if (isalnum((unsigned char)c)) return 1;
    return 3;
}

// Where she is in the line at ms: jaw 0..3 and her head's nudge in art pixels.
int kitTalk(const char* s, int32_t ms, uint16_t per, uint32_t now, int& dx, int& dy) {
    KitTalk& k = s_kit;
    int want = 3, lean = 0; bool done = true, emph = false; int32_t since = 0;
    if (s && ms >= 0) {
        int32_t at = 0; const int n = (int)strlen(s);
        int i = 0;
        for (; i < n; i++) {
            const int32_t d = kitBeat(s[i], per);
            if (ms < at + d) {
                done = false;
                // this letter and the next say one sound: a consonant before a
                // vowel opens with it, so the jaw moves at about syllable speed
                want = kitShape(s[i]);
                if (want == 1 && i + 1 < n) { const int nx = kitShape(s[i + 1]); if (nx == 0 || nx == 2) want = nx; }
                if (want == 0 || (want == 2 && s[i] != ' ')) lean = ms - at < 60 ? 1 : 0;
                // the word this letter is in: the last one, or one that ends loud
                int a = i, b = i; while (a > 0 && s[a - 1] != ' ') a--; while (b < n && s[b] != ' ') b++;
                if (s[i] != ' ') { emph = b >= n; for (int j = a; j < b; j++) if (s[j] == '!' || s[j] == '?') emph = true; }
                break;
            }
            at += d;
        }
        if (done) since = ms - at;
    } else since = 100000;
    // the jaw keeps up: straight there, through one in-between on a big jump (open to shut)
    if (k.jaw - want > 2) k.jaw -= 2; else if (want - k.jaw > 2) k.jaw += 2; else k.jaw = (int8_t)want;
    // the head: down with the open mouth, deeper on a punch word; after the line, up once, then breathing
    int dWant = k.jaw == 0 ? 2 : k.jaw == 1 ? 1 : 0;
    if (!done && emph && k.jaw == 0) dWant = 4;
    if (done) dWant = since < 140 ? -1 : (int)((now / 900) & 1);
    if (now < k.dyT || now - k.dyT >= 30) { if (k.dy != dWant) k.dy += k.dy < dWant ? 1 : -1; k.dyT = now; }
    dx = done ? 0 : lean; dy = k.dy;
    return k.jaw;
}

// Kittens saying s, ms into it (negative: not yet), per milliseconds a letter.
void kittensTalking(TFT_eSPI& t, int cx, int by, float sc, const char* s, int32_t ms, uint16_t per, uint32_t now) {
    int dx = 0, dy = 0;
    const int jaw = kitTalk(s, ms, per, now, dx, dy);
    kittensFront(t, cx + (int)(dx * sc), by + (int)(dy * sc), sc, jaw);
}
