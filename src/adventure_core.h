// SquachWatch-CYD -- the point-and-click games (DO NOT DISTURB): the story engine.
//
// Plays an "SQA1" file (tools/theater/adventure/make_adventure.py): rooms, spots,
// things to carry and a story in bytecode. No drawing and no card in here, so
// test/adventure_test.cpp plays it on a PC against the browser version's own
// moves. ui_signal_adv.h draws it and hands it the taps.
//
// The story is about 31 KB, more than a plain CYD has free, so it is read
// through eight 256-byte blocks. A script that stops to say something, ask or
// walk keeps its place in `pc` and a short stack, and goes on at the next tick.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace Adv {

typedef bool (*Read)(uint32_t off, void* buf, uint32_t n);

enum Wait : uint8_t { IDLE, RUN, SAY, TIME, WALK, FADE, BOOT, PINS, PICK, CARD, OVER };
enum Pose : uint8_t { STAND, WALKING, REACH, CHEER, SLEEP };

constexpr int INV = 20, FLAGS = 128, PICKS = 8, STACK = 8, LINE = 128;

struct Save {   // kept across restarts: change the layout, change VER
    static constexpr uint8_t VER = 1;
    uint8_t  ver, on, room, invN;
    int16_t  x, hk;
    uint16_t hints, resume;
    uint8_t  hn, inv[INV], f[FLAGS / 8];
};

struct Core {
    static constexpr int BLK = 256, NBLK = 8;
    Read rd = nullptr;
    const uint8_t* all = nullptr;          // the whole file, on a board with room for it
    uint8_t  blk[NBLK][BLK]; int16_t blkAt[NBLK]; uint8_t blkUse[NBLK]; uint8_t useN = 0;
    bool     bad = false;                  // the card stopped answering
    // the header
    uint16_t storyLen = 0, nRooms = 0, nItems = 0, nWho = 0, nMix = 0, nNo = 0, nEnds = 0, nHints = 0, nImgs = 0, nCrew = 0, nFlags = 0, title = 0;
    uint16_t oR = 0, oI = 0, oW = 0, oM = 0, oN = 0, oE = 0, oH = 0, oP = 0, start = 0, cover = 0;
    uint32_t oSq = 0, oIt = 0; uint8_t crew[8];
    // the game
    Save     s, back;                      // back: the place an ending goes back to
    Wait     wait = IDLE; bool task = false, autoPlay = false;
    uint16_t pc = 0, stack[STACK]; uint8_t sp = 0;
    int8_t   cur = -1, sel = -1;           // the thing in hand for this task; the one picked in the bar
    uint8_t  who = 0; char line[LINE]; uint32_t say0 = 0; uint16_t lineGen = 0, lineLen = 0;
    uint32_t until = 0;                    // TIME, FADE
    Wait     then = RUN;                   // what TIME turns into
    int16_t  walkTo = 0; uint32_t walkAt = 0; uint16_t steps = 0; bool left = false;
    int8_t   actK = -1; int8_t actItem = -1; bool actGo = false;
    Pose     pose = STAND;
    uint8_t  fadeRoom = 0; int16_t fadeX = 0;
    uint8_t  bootA = 0, bootB = 0, bootN = 0; bool bootAgain = false;
    uint8_t  pinI = 0, pinMiss = 0; bool pinBad = false; uint32_t pinT0 = 0; const char* pinMsg = "";
    uint16_t pickStr[PICKS], pickPc[PICKS]; uint8_t pickN = 0;
    uint16_t card[3];
    uint16_t full = 0; uint8_t shown = 255;   // a full-screen picture (its number + 1); a face held up
    uint8_t  endN = 0, noI = 0;
    bool     saveDue = false, backDue = false, endDue = false;
    uint16_t gen = 0;                      // goes up when anything a picture depends on may have changed
    void (*onSay)(uint8_t who, const char* text) = nullptr;

    // ---- the file
    uint8_t b(uint32_t o) {
        if (all) return o < storyLen || !storyLen ? all[o] : 0;
        const int16_t n = (int16_t)(o / BLK);
        for (int i = 0; i < NBLK; i++) if (blkAt[i] == n) { blkUse[i] = ++useN ? useN : fresh(i); return blk[i][o % BLK]; }
        int at = 0; for (int i = 0; i < NBLK; i++) { if (blkAt[i] < 0) { at = i; break; } if ((uint8_t)(useN - blkUse[i]) > (uint8_t)(useN - blkUse[at])) at = i; }
        blkAt[at] = -1;
        uint32_t want = BLK; const uint32_t base = (uint32_t)n * BLK;
        if (storyLen && base >= storyLen) { bad = true; return 0; }
        if (!rd || !rd(base, blk[at], want)) { bad = true; return 0; }
        blkAt[at] = n; blkUse[at] = ++useN ? useN : fresh(at);
        return blk[at][o % BLK];
    }
    uint8_t fresh(int keep) { memset(blkUse, 0, sizeof blkUse); useN = 1; (void)keep; return 1; }   // the counter came round
    uint16_t u(uint32_t o) { const uint16_t a = b(o); return (uint16_t)(a | b(o + 1) << 8); }
    uint32_t u4(uint32_t o) { const uint32_t a = u(o); return a | (uint32_t)u(o + 2) << 16; }
    // A string, with %c the crew who came and %h the hints used.
    int str(uint16_t o, char* out, int cap) {
        int n = 0;
        for (;; o++) {
            char c = (char)b(o); if (!c || bad) break;
            if (c == '%') {
                const char d = (char)b(o + 1);
                if (d == 'c' || d == 'h') { char t[8]; snprintf(t, sizeof t, "%d", d == 'c' ? crewN() : (int)s.hints); for (const char* q = t; *q && n < cap - 1; q++) out[n++] = *q; o++; continue; }
            }
            if (n < cap - 1) out[n++] = c;
        }
        out[n] = 0; return n;
    }
    bool open(Read r, const uint8_t* mem) {
        rd = r; all = mem; bad = false; useN = 0; storyLen = 0;
        for (int i = 0; i < NBLK; i++) { blkAt[i] = -1; blkUse[i] = 0; }
        if (b(0) != 'S' || b(1) != 'Q' || b(2) != 'A' || b(3) != '1') return false;
        uint16_t* const h[] = { &storyLen, &nRooms, &nItems, &nWho, &nMix, &nNo, &nEnds, &nHints, &nImgs, &nCrew, &nFlags, &title };
        uint16_t v[12]; for (int i = 0; i < 12; i++) v[i] = u(4 + 2 * i);
        uint16_t* const o[] = { &oR, &oI, &oW, &oM, &oN, &oE, &oH, &oP, &start, &cover };
        for (int i = 0; i < 10; i++) *o[i] = u(28 + 2 * i);
        oSq = u4(48); oIt = u4(52);
        for (int i = 0; i < 8; i++) crew[i] = b(56 + i);
        for (int i = 0; i < 12; i++) *h[i] = v[i];
        if (bad || !nRooms || !nWho || !nNo || nCrew > 8 || nFlags > FLAGS || nItems > 64) return false;
        fresh_(s); back = s; back.ver = 0; wait = IDLE; task = false;
        return true;
    }

    // ---- the tables
    struct Room { uint16_t name, img, pat, spots; uint8_t nP, nS; };
    struct Patch { uint8_t kind, arg; uint16_t img; int16_t x, y; uint16_t cond; };
    struct Spot { uint8_t k; uint16_t name; int16_t x, y, w, h, at; uint16_t cond, rules; uint8_t nR; };
    struct Img { uint32_t off, len; uint16_t w, h; };
    Room room(int r) { const uint32_t p = oR + 10u * r; Room q; q.name = u(p); q.img = u(p + 2); q.pat = u(p + 4); q.nP = b(p + 6); q.nS = b(p + 7); q.spots = u(p + 8); return q; }
    Patch patch(const Room& r, int i) { const uint32_t p = r.pat + 10u * i; Patch q; q.kind = b(p); q.arg = b(p + 1); q.img = u(p + 2); q.x = (int16_t)u(p + 4); q.y = (int16_t)u(p + 6); q.cond = u(p + 8); return q; }
    Spot spot(int r, int k) {
        const uint32_t p = room(r).spots + 18u * k; Spot q; q.k = (uint8_t)k; q.name = u(p); q.x = (int16_t)u(p + 2); q.y = (int16_t)u(p + 4); q.w = (int16_t)u(p + 6); q.h = (int16_t)u(p + 8);
        q.at = (int16_t)u(p + 10); q.cond = u(p + 12); q.rules = u(p + 14); q.nR = b(p + 16); return q;
    }
    Img img(int i) { const uint32_t p = oP + 12u * i; Img q; q.off = u4(p); q.len = u4(p + 4); q.w = u(p + 8); q.h = u(p + 10); return q; }
    uint16_t itemName(int i) { return u(oI + 6u * i); }
    uint8_t  itemIcon(int i) { return b(oI + 6u * i + 4); }
    uint16_t whoName(int w) { return u(oW + 4u * w); }
    uint16_t whoCol(int w) { return u(oW + 4u * w + 2); }

    // ---- what's true
    bool fl(int i) const { return i >= 0 && i < FLAGS && (s.f[i >> 3] >> (i & 7) & 1); }
    void setFl(int i, bool v) { if (i < 0 || i >= FLAGS) return; if (v) s.f[i >> 3] |= (uint8_t)(1 << (i & 7)); else s.f[i >> 3] &= (uint8_t)~(1 << (i & 7)); gen++; }
    int  crewN() const { int n = 0; for (int i = 0; i < nCrew; i++) n += fl(crew[i]); return n; }
    bool has(int i) const { for (int k = 0; k < s.invN; k++) if (s.inv[k] == i) return true; return false; }
    void give(int i) { if (!has(i) && s.invN < INV) s.inv[s.invN++] = (uint8_t)i; gen++; }
    void drop(int i) { int w = 0; for (int k = 0; k < s.invN; k++) if (s.inv[k] != i) s.inv[w++] = s.inv[k]; s.invN = (uint8_t)w; if (sel == i) sel = -1; if (cur == i) cur = -1; gen++; }
    bool ok(uint16_t c) {
        if (!c) return true;
        const int n = b(c);
        for (int i = 0; i < n; i++) {
            const uint8_t t = b(c + 1 + 2 * i), v = b(c + 2 + 2 * i), k = t & 127;
            const bool r = k == 0 ? fl(v) : k == 1 ? has(v) : k == 2 ? crewN() >= v : k == 3 ? s.room == v : cur < 0;
            if (r == ((t & 128) != 0)) return false;
        }
        return true;
    }

    // ---- a game
    void fresh_(Save& q) { memset(&q, 0, sizeof q); q.ver = Save::VER; q.x = 176; q.hk = -1; }
    void reset() { wait = IDLE; task = false; sp = 0; cur = sel = -1; pose = STAND; full = 0; shown = 255; pickN = 0; actGo = false; bootAgain = false; left = false; gen++; }
    void begin(uint32_t now) { fresh_(s); reset(); startRun(start, now); }
    void resume(const Save& q, uint32_t now) { const Save k = q; s = k; s.resume = 0; reset(); if (k.resume) startRun(k.resume, now); else { s.on = 1; saveDue = true; } }
    bool busy() const { return task; }
    void startRun(uint16_t at, uint32_t now) { task = true; pc = at; sp = 0; wait = RUN; tick(now); }
    void startAct(int k, int item, uint32_t now) { if (task) return; task = true; sp = 0; actGo = true; actK = (int8_t)k; actItem = (int8_t)item; walk(spot(s.room, k).at, now); tick(now); }
    void startWalk(int x, uint32_t now) { if (task) return; task = true; sp = 0; pc = 0; actGo = false; sel = -1; walk(x, now); tick(now); }
    void startHint(uint32_t now) { if (task) return; task = true; sp = 0; pc = 0; wait = RUN; hint(now); tick(now); }
    void startLook(int item, uint32_t now) { if (task) return; task = true; sp = 0; pc = 0; sayAt(0, u(oI + 6u * item + 2), now); tick(now); }
    void startMix(int p, int q, uint32_t now) {
        if (task) return;
        task = true; sp = 0; pc = 0;
        for (int i = 0; i < nMix; i++) {
            const uint32_t m = oM + 6u * i; const int x = b(m), y = b(m + 1);
            if ((x == p && y == q) || (x == q && y == p)) { drop(p); drop(q); give(b(m + 2)); sayAt(0, u(m + 4), now); tick(now); return; }
        }
        nope(now); tick(now);
    }
    int hintAt() { for (int i = 0; i < nHints; i++) if (ok(u(oH + 8u * i))) return i; return -1; }

    // ---- its answers from the player
    void lineDone() { if (wait != SAY) return; if (bootAgain) { bootAgain = false; wait = BOOT; } else wait = RUN; gen++; }
    void cardDone() { if (wait != CARD) return; wait = RUN; saveDue = true; s.on = 1; gen++; }
    void choose(int i) { if (wait != PICK || i < 0 || i >= pickN) return; pc = pickPc[i]; pickN = 0; wait = RUN; gen++; }
    void bootDone(uint32_t ms, uint32_t now) {
        if (wait != BOOT) return;
        static const char* const SOON[3] = { "TOO SOON. HOLD IT DOWN.", "HOLD IT LONGER. IT CAN TELL WHEN YOU'RE NOT COMMITTED.", "LONGER. COUNT TO TWO. OUT LOUD, IF YOU LIVE ALONE." };
        gen++;
        if (ms >= 2000) { if (ms > 3400) say(0, "OKAY. YOU CAN LET GO NOW. IT'S GETTING WEIRD.", now); else wait = RUN; }
        else { say(0, SOON[bootN++ % 3], now); bootAgain = wait == SAY; if (!bootAgain) wait = RUN; }
    }
    // The pin rides 0..100 and back; the green is where a tap counts.
    int pinAt(uint32_t now) const { const int sp10 = 750 + 120 * pinI - 120 * (pinMiss < 4 ? pinMiss : 4); const uint32_t v = (uint32_t)((uint64_t)(now - pinT0) * (uint32_t)sp10 / 10000u) % 200u; return (int)(v < 100 ? v : 200 - v); }
    int pinLo() const { const int v = 40 - pinMiss * 3; return v < 10 ? 10 : v; }
    int pinHi() const { const int v = 66 + pinMiss * 3; return v > 90 ? 90 : v; }
    void pinTap(uint32_t now) {
        if (wait != PINS) return;
        const int v = pinAt(now);
        if (v >= pinLo() && v <= pinHi()) {
            static const char* const GOOD[6] = { "", "CLICK.", "CLICK. TWO.", "THREE. DON'T BREATHE.", "FOUR. OKAY, BREATHE.", "" };
            pinI++; pinBad = false; pinT0 = now - (now * 7919u) % 900u; pinMsg = GOOD[pinI < 6 ? pinI : 5];
            if (pinI > 4) wait = RUN;
        } else { if (pinMiss < 200) pinMiss++; pinBad = true; pinMsg = pinMiss > 2 ? "THE LOCK FEELS BAD FOR YOU. IT'S HELPING." : "MISSED. THE PIN DROPPED. TRY AGAIN."; }
        gen++;
    }

    // ---- the script
    void say(uint8_t w, const char* text, uint32_t now) {
        who = w; if (text != line) snprintf(line, sizeof line, "%s", text);
        lineLen = (uint16_t)strlen(line); say0 = now; lineGen++; gen++;
        if (onSay) onSay(w, line);
        wait = autoPlay ? RUN : SAY;
    }
    void sayAt(uint8_t w, uint16_t o, uint32_t now) { str(o, line, sizeof line); say(w, line, now); }
    void nope(uint32_t now) { const uint8_t i = noI; noI = (uint8_t)((noI + 1) % nNo); sayAt(0, u(oN + 2u * i), now); }
    void walk(int x, uint32_t now) { x = x < 26 ? 26 : x > 294 ? 294 : x; walkTo = (int16_t)x; walkAt = now; wait = WALK; if (autoPlay) s.x = (int16_t)x; }
    void pause(uint32_t ms, uint32_t now, Wait after = RUN) { then = after; if (autoPlay) { wait = after; return; } wait = TIME; until = now + ms; }
    void hint(uint32_t now) {
        const int i = hintAt(); if (i < 0) return;
        if (s.hk != i) { s.hk = (int16_t)i; s.hn = 0; }
        const int k = s.hn < 2 ? s.hn : 2; s.hn = (uint8_t)(k + 1); s.hints++;
        uint8_t w = 0;
        for (int j = 0; j < nWho; j++) { const uint16_t n = whoName(j); if (b(n) == 'T' && b(n + 1) == '0' && b(n + 2) == '@') { w = (uint8_t)j; break; } }
        sayAt(w, u(oH + 8u * i + 2 + 2 * k), now);
    }
    // What using `cur` (or a bare hand) on a spot runs; 0 when nothing does.
    uint16_t ruleFor(int k) {
        const Spot q = spot(s.room, k);
        for (int j = 0; j < q.nR; j++) {
            const uint32_t p = q.rules + 10u * j; const int n = b(p); bool hit = n == 255 || (n == 0 && cur < 0);
            if (!hit && n && n != 255 && cur >= 0) for (int i = 0; i < n && i < 4; i++) hit |= b(p + 1 + i) == cur;
            if (hit && ok(u(p + 6))) return u(p + 8);
        }
        return 0;
    }
    void finish() {
        task = false; sel = -1; cur = -1; wait = IDLE; sp = 0; pose = STAND; shown = 255; full = 0; s.on = 1; saveDue = true; gen++;
    }
    void ended(uint32_t now) { (void)now; wait = OVER; task = false; sel = cur = -1; sp = 0; pose = STAND; s.on = 0; endDue = true; saveDue = true; gen++; }
    void tick(uint32_t now) {
        if (wait == TIME && (int32_t)(now - until) >= 0) { wait = then; pose = pose == SLEEP ? SLEEP : STAND; gen++; if (wait == OVER) { ended(now); return; } }
        if (wait == FADE && (int32_t)(now - until) >= 0) { s.room = fadeRoom; s.x = fadeX; shown = 255; full = 0; s.on = 1; saveDue = true; wait = RUN; gen++; }
        if (wait == WALK) {   // four pixels every 33 ms, however often this runs
            while (now - walkAt >= 33 && s.x != walkTo) {
                walkAt += 33; const int d = walkTo - s.x; left = d < 0; steps++; pose = WALKING;
                s.x = (int16_t)(d > 4 ? s.x + 4 : d < -4 ? s.x - 4 : walkTo);
            }
            if (s.x == walkTo) {
                pose = STAND; wait = RUN; gen++;
                if (actGo) { actGo = false; cur = actItem; pc = ruleFor(actK); if (!pc && cur >= 0) nope(now); }
            }
        }
        for (int guard = 0; wait == RUN && task; guard++) {
            if (bad || guard > 4000) { bad = true; finish(); return; }
            const uint8_t op = pc ? b(pc++) : 0;
            switch (op) {
                case 0: if (sp) pc = stack[--sp]; else { finish(); return; } break;
                case 1: { const uint8_t w = b(pc); const uint16_t t = u(pc + 1); pc += 3; sayAt(w, t, now); break; }
                case 2: setFl(b(pc++), true); break;
                case 3: setFl(b(pc++), false); break;
                case 4: give(b(pc++)); break;
                case 5: drop(b(pc++)); break;
                case 6: fadeRoom = b(pc); fadeX = (int16_t)u(pc + 1); pc += 3; wait = FADE; until = now + (autoPlay ? 0 : 150); if (autoPlay) { s.room = fadeRoom; s.x = fadeX; shown = 255; full = 0; wait = RUN; gen++; } break;
                case 7: pose = REACH; gen++; pause(320, now); break;
                case 8: pose = CHEER; gen++; pause(700, now); break;
                case 9: { const uint16_t ms = u(pc); pc += 2; pause(ms, now); break; }
                case 10: shown = b(pc++); gen++; break;
                case 11: bootA = b(pc); bootB = b(pc + 1); pc += 2; bootN = 0; gen++; if (!autoPlay) wait = BOOT; break;
                case 12: pinI = 0; pinMiss = 0; pinBad = false; pinT0 = now; pinMsg = "TAP WHEN THE PIN IS IN THE GREEN"; gen++; if (!autoPlay) wait = PINS; break;
                case 13: {
                    const int n = b(pc++); pickN = 0;
                    for (int i = 0; i < n; i++, pc += 6) if (pickN < PICKS && ok(u(pc + 2))) { pickStr[pickN] = u(pc); pickPc[pickN++] = u(pc + 4); }
                    gen++; if (pickN) wait = PICK; else { bad = true; } break;
                }
                case 14: pc = u(pc); break;
                case 15: pc = ok(u(pc)) ? u(pc + 2) : (uint16_t)(pc + 4); break;
                case 16: if (sp >= STACK) { bad = true; break; } stack[sp++] = (uint16_t)(pc + 2); pc = u(pc); break;
                case 17: { const int k = b(pc); pc = ruleFor(k); if (!pc && cur >= 0) nope(now); break; }
                case 18: endN = b(pc++); pause(400, now, OVER); if (wait == OVER) { ended(now); return; } break;
                case 19: for (int i = 0; i < 3; i++) card[i] = u(pc + 2 * i); pc += 6; say0 = now; gen++; if (!autoPlay) wait = CARD; else saveDue = true; break;
                case 20: full = u(pc); pc += 2; shown = 255; gen++; break;
                case 21: back = s; back.resume = u(pc); pc += 2; backDue = true; break;
                case 22: hint(now); break;
                case 23: pose = b(pc++) ? SLEEP : STAND; gen++; break;
                default: bad = true;
            }
        }
    }
};

}  // namespace Adv
