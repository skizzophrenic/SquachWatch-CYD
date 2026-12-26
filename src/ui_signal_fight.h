// SquachWatch-CYD - NEWSROOM: THE MAIN EVENT.
//
// Tonight's guests in a boxing game that plays itself: a match is best of
// three and under a minute. PLAY takes over: pick a fighter, then PUNCH,
// BLOCK and SPECIAL (a tap anywhere is a punch). The show waits until the
// match is over, or nobody has touched it for twenty seconds. A stronger
// signal hits a little harder.
#pragma once

struct Boxer { DetectionType type; const char* name; const char* move; const char* won; uint8_t air; uint16_t c; };   // air: how high it floats
const Boxer ROSTER[] = {
    { DetectionType::DRONE,  "DRONE",    "PROPELLER TAX",     "EVERYBODY GOT RECORDED.",     46, C_CYAN },
    { DetectionType::RING,   "DOORBELL", "PACKAGE DELIVERED", "IT TOLD THE NEIGHBORS.",      0,  C_YEL },
    { DetectionType::AIRTAG, "AIRTAG",   "FOUND YOU",         "IT KNOWS WHERE YOU PARKED.",  10, C_ORANGE },
    { DetectionType::HACKER, "FLIPPER",  "BADGE CLONE",       "IT OPENED THE GARAGE.",       14, C_PINK },
    { DetectionType::CAMERA, "DOOR CAM", "NIGHT VISION",      "YOUR CLIP IS READY.",         30, C_GRN },
    { DetectionType::META,   "GLASSES",  "STARE DOWN",        "IT POSTED THE WHOLE THING.",  34, C_PURPLE } };
constexpr uint8_t BOXERS = 6;
enum FSt : uint8_t { ST_IDLE, ST_DASH, ST_PUNCH, ST_HEAVY, ST_SHOOT, ST_BLOCK, ST_BACK, ST_HURT };
enum FPh : uint8_t { P_PICK, P_INTRO, P_FIGHT, P_FINISH, P_KO, P_BELT };
struct Fighter { uint8_t id, won, combo; FSt st; bool done; float hp, ghost, x, v, meter; uint32_t at, last; int think; };
struct Bout {
    Fighter f[2]; FPh ph; uint8_t round, winner, streak, champ; bool last, play, picked; int8_t sup;
    uint32_t t, pa, supAt, shake, sparkAt, touch, wall, seed; int stop; float sparkX, sparkY; const char* word;
    float shotX; int8_t shotBy;                               // one in the air at a time; -1 none
};
Bout s_bt; uint32_t s_btSeen = 0xFFFFFFFF;
int16_t s_fb4[4][4];                                          // PLAY or PUNCH, BLOCK, SPECIAL, and the panel's own scale
inline float fr() { s_bt.seed = s_bt.seed * 1103515245u + 12345u; return ((s_bt.seed >> 12) & 1023) / 1024.0f; }
int8_t boxDb(uint8_t id) { for (uint8_t i = 0; i < s_guestN; i++) if (s_guest[i].type == ROSTER[id].type) return s_guest[i].rssi; return (int8_t)(-56 - id * 2); }
void boutGo(FPh p) { s_bt.ph = p; s_bt.pa = s_bt.t; }
void boutPick(uint8_t a) {
    s_bt.f[0].id = a; do s_bt.f[1].id = (uint8_t)(fr() * BOXERS) % BOXERS; while (s_bt.f[1].id == a);
    s_bt.f[0].won = s_bt.f[1].won = 0; s_bt.f[0].meter = s_bt.f[1].meter = 0; s_bt.round = 1;
}
void boutMatch() {
    uint8_t a = (uint8_t)(fr() * BOXERS) % BOXERS;            // one of tonight's, when any of them box
    for (uint8_t k = 0; k < s_guestN; k++) { const uint8_t g = (uint8_t)((s_loop + k) % s_guestN); for (uint8_t i = 0; i < BOXERS; i++) if (ROSTER[i].type == s_guest[g].type) { a = i; k = 200; break; } if (k == 200) break; }
    boutPick(a); boutGo(P_PICK);
}
void boutRound() {
    for (int i = 0; i < 2; i++) { Fighter& q = s_bt.f[i]; q.hp = q.ghost = 1; q.x = i ? 236 : 84; q.v = 0; q.st = ST_IDLE; q.combo = 0; q.think = 700 + i * 300; q.done = false; }
    s_bt.shotBy = s_bt.sup = -1; s_bt.stop = 0; s_bt.sparkAt = 0; boutGo(P_INTRO);
}
void boutHit(int i, float pow, const char* word) {
    Fighter &a = s_bt.f[i], &d = s_bt.f[1 - i]; const uint32_t t = s_bt.t;
    if (d.st == ST_BLOCK) { pow *= 0.2f; word = "BLOCKED"; }
    d.hp -= pow * 1.6f * (1 + (boxDb(a.id) + 60) / 120.0f); if (d.hp < 0) d.hp = 0;
    if (d.st != ST_BLOCK) { d.st = ST_HURT; d.at = t; } d.v = (i ? -1 : 1) * 0.16f;
    a.combo = t - a.last < 1300 ? a.combo + 1 : 1; a.last = t; a.meter = std::min(1.0f, a.meter + 0.2f); d.meter = std::min(1.0f, d.meter + 0.1f);
    s_bt.stop = 70; s_bt.shake = t; s_bt.sparkAt = t; s_bt.sparkX = d.x - (i ? -14 : 14); s_bt.sparkY = ROSTER[d.id].air * 0.7f; s_bt.word = word;
}
void boutAct(int i, FSt k) {
    Fighter& a = s_bt.f[i]; if (s_bt.ph != P_FIGHT || s_bt.sup >= 0 || a.st != ST_IDLE) return;
    if (k == ST_PUNCH && fabsf(a.x - s_bt.f[1 - i].x) > 104) k = fr() < 0.6f || s_bt.shotBy >= 0 ? ST_DASH : ST_SHOOT;
    a.st = k; a.at = s_bt.t; a.done = false;
}
void boutSuper(int i) { Fighter& a = s_bt.f[i]; if (s_bt.ph == P_FIGHT && s_bt.sup < 0 && a.meter >= 1 && a.st != ST_HURT) { a.meter = 0; a.st = ST_IDLE; s_bt.sup = (int8_t)i; s_bt.supAt = s_bt.t; } }
void boutEnd() { s_bt.play = false; s_segStart = s_showClock - FIGHT_MS; }      // on with the show
void boutStep(int dt) {
    Bout& b = s_bt; b.t += dt; const uint32_t t = b.t, e = t - b.pa;
    if (b.ph == P_PICK) { if (b.play ? b.picked && e > 700 : e > 3200) boutRound(); return; }
    if (b.ph == P_INTRO) { if (e > 1500) boutGo(P_FIGHT); return; }
    if (b.ph == P_FINISH) { if (e > 3600) boutGo(P_KO); return; }
    if (b.ph == P_KO) {
        if (e < (b.last ? 3400u : 1900u)) return;
        if (!b.last) { b.round++; boutRound(); return; }
        const uint8_t id = b.f[b.winner].id; b.streak = id == b.champ ? b.streak + 1 : 1; b.champ = id; boutGo(P_BELT); return;
    }
    if (b.ph == P_BELT) { if (e > (b.play ? 9000u : 4000u)) boutEnd(); return; }
    if (b.sup >= 0) { if (t - b.supAt > 1300) { const int i = b.sup; b.sup = -1; b.f[1 - i].st = ST_IDLE; boutHit(i, 0.28f, "WOW!"); } b.pa += dt; return; }
    if (b.stop > 0) { b.stop -= dt; return; }
    for (int i = 0; i < 2; i++) {
        Fighter &a = b.f[i], &d = b.f[1 - i]; const int dir = i ? -1 : 1; const uint32_t q = t - a.at; const bool you = b.play && !i;
        a.ghost += (a.hp - a.ghost) * std::min(1.0f, dt / 500.0f); a.x += a.v * dt; a.v *= powf(0.99f, dt);
        if (a.st == ST_DASH) { a.x += dir * dt * 0.3f; if (fabsf(a.x - d.x) < 82 || q > 500) { a.st = ST_PUNCH; a.at = t; a.done = false; } }
        else if ((a.st == ST_PUNCH && q > 130) || (a.st == ST_HEAVY && q > 340)) {
            if (!a.done) { a.done = true; static const char* const SAY[3] = { "BEEP!", "PING!", "DING!" }; if (fabsf(a.x - d.x) < 112) boutHit(i, a.st == ST_PUNCH ? 0.07f : 0.13f, a.st == ST_PUNCH ? SAY[(int)(fr() * 3) % 3] : "BONK!"); }
        } else if (a.st == ST_SHOOT && q > 200 && !a.done) { a.done = true; if (b.shotBy < 0) { b.shotBy = (int8_t)i; b.shotX = a.x + dir * 26; } }
        else if (a.st == ST_BACK) a.x -= dir * dt * 0.17f;
        static const uint16_t LEN[8] = { 0, 9999, 330, 640, 420, 460, 320, 280 };
        if (a.st != ST_IDLE && t - a.at > LEN[a.st]) a.st = ST_IDLE;
        if (a.st == ST_IDLE) {
            if (!you && (a.think -= dt) < 0) {
                a.think = (b.play ? 420 : 300) + (int)(fr() * 620); const float r = fr();
                if (a.meter >= 1) boutSuper(i); else boutAct(i, r < 0.13f ? ST_BACK : r < 0.25f ? ST_BLOCK : r < 0.5f && fabsf(a.x - d.x) < 108 ? ST_HEAVY : ST_PUNCH);
            }
            if (fabsf(a.x - d.x) > 150) a.x += dir * dt * 0.05f;
        }
        a.x = a.x < 38 ? 38 : a.x > 282 ? 282 : a.x;
    }
    const float gap = b.f[1].x - b.f[0].x; if (gap < 64) { b.f[0].x -= (64 - gap) / 2; b.f[1].x += (64 - gap) / 2; }
    if (b.shotBy >= 0) { b.shotX += (b.shotBy ? -1 : 1) * dt * 0.24f; const int i = b.shotBy; if (fabsf(b.shotX - b.f[1 - i].x) < 24) { b.shotBy = -1; boutHit(i, 0.08f, "ZAP!"); } else if (b.shotX < -10 || b.shotX > 330) b.shotBy = -1; }
    const int l = b.f[0].hp <= 0 ? 0 : b.f[1].hp <= 0 ? 1 : -1;
    if (l >= 0 || e > (b.play ? 60000u : 9500u)) {            // nobody down: the one with more left
        b.winner = (uint8_t)(l >= 0 ? 1 - l : b.f[0].hp >= b.f[1].hp ? 0 : 1); b.last = ++b.f[b.winner].won >= 2; boutGo(b.last ? P_FINISH : P_KO);
    }
}
bool fightOn() { return s_bt.play && s_runN && s_run[s_idx].kind == Seg::FIGHT; }
// The six fighters' places on the page that picks one.
void boxCell(int i, int& x, int& y, int& w, int& h) { const int B = H - STRIP_H; w = W / 3; h = B * 28 / 100; x = (i % 3) * w; y = B * 19 / 100 + (i / 3) * h; }
// PLAY, or one of the three; anywhere else in a game is a punch.
bool fightTap(int x, int y, uint32_t now) {
    Bout& b = s_bt; auto in = [&](int i) { return s_fb4[i][2] && x >= s_fb4[i][0] - 3 && x < s_fb4[i][0] + s_fb4[i][2] + 3 && y >= s_fb4[i][1] - 3 && y < s_fb4[i][1] + s_fb4[i][3] + 3; };
    if (!b.play) { if (!in(0)) return false; b.play = true; b.picked = false; b.touch = now; boutMatch(); b.f[0].id = 255; return true; }
    if (y >= H - STRIP_H) return false;
    b.touch = now;
    if (b.ph == P_PICK) { for (uint8_t i = 0; i < BOXERS && !b.picked; i++) { int cx, cy, cw, ch; boxCell(i, cx, cy, cw, ch); if (x >= cx && x < cx + cw && y >= cy && y < cy + ch) { boutPick(i); b.picked = true; b.pa = b.t; } } return true; }
    if (b.ph == P_BELT) { if (b.t - b.pa > 2500) {   // not the last of the punches
        if (in(0)) { b.picked = false; boutMatch(); b.f[0].id = 255; } else boutEnd(); } return true; }
    if (in(1)) boutAct(0, ST_BLOCK); else if (in(2)) boutSuper(0); else boutAct(0, ST_PUNCH);
    return true;
}
void fightKey(TFT_eSPI& t, int i, int x, int y, int w, int h, const char* s, uint16_t c, bool lit) {
    s_fb4[i][0] = (int16_t)x; s_fb4[i][1] = (int16_t)y; s_fb4[i][2] = (int16_t)w; s_fb4[i][3] = (int16_t)h;
    bar(t, x, y, w, h, lit ? c : C_INK); t.drawRect(x, y, w, h, lit ? C_WHITE : c); const uint8_t k = sfFit(F_SHOUT, s, w - 6, h * 56 / 100); ftC(t, x + w / 2, y + (h - sfCap(k)) / 2, s, lit ? C_INK : c, k);
}
void arena(TFT_eSPI& t, uint8_t k, int g, int B, uint32_t now) {
    static const uint16_t S0[3] = { rgb(20, 0, 60), rgb(4, 8, 40), rgb(6, 12, 40) }, S1[3] = { rgb(255, 80, 60), rgb(30, 50, 100), rgb(10, 20, 50) }, F0[3] = { rgb(180, 60, 140), rgb(70, 76, 110), rgb(50, 90, 140) }, LN[3] = { rgb(255, 120, 200), rgb(120, 126, 160), rgb(80, 160, 220) };
    if (s_pull) s_pull();
    for (int y = 0; y < g; y++) ditherRow(t, y, mix565(S0[k], S1[k], (float)y / g));
    for (int y = g; y < B; y++) ditherRow(t, y, mix565(F0[k], rgb(14, 10, 50), (float)(y - g) / (B - g)));
    if (s_push) s_push();
    for (int i = -8; i <= 8; i++) t.drawLine(W / 2 + SX(i * 16), g, W / 2 + SX(i * 44), B - 1, LN[k]);
    t.drawFastHLine(0, g, W, C_WHITE);
    if (k == 0) {                                             // a rooftop, and the city that came to watch
        for (int i = 0; i < 15; i++) { const int h = SY(40 + (int)(unit(i) * 60)), x = SX(i * 22 - 4); t.fillRect(x, g - h, SX(20), h, rgb(36, 8, 64));
            for (int j = 0; j < h / SY(9); j++) if (unit(i * 9 + j) > 0.45f) t.fillRect(x + SX(3 + (j & 1) * 8), g - h + SY(5 + j * 9), SX(4), SY(3), unit(i + j * 7 + now / 900) > 0.5f ? C_YEL : rgb(128, 64, 30)); }
        for (int i = 0; i < 24; i++) { const int y = g - SY(6) - (int)(fabsf(sinf(now / 250.0f + i)) * SY(4)); t.fillCircle(SX(i * 14 + 4), y, SY(6), rgb(14, 4, 40)); }
    } else if (k == 1) {                                      // a parking lot, the shop still open
        for (int x : { 60, 250 }) { t.fillRect(SX(x) - 1, SY(20), 3, g - SY(20), rgb(60, 64, 100)); t.fillRect(SX(x - 9), SY(17), SX(19), SY(5), rgb(255, 240, 190)); }
        const int x = SX(116), y = g - SY(58), w = SX(96); t.fillRect(x, y, w, SY(58), rgb(150, 40, 64)); t.fillRect(x + 4, y + 4, w - 8, SY(16), C_INK);
        { const uint8_t c = sfPx(F_SHOUT, SY(12)); sfNow(t, x + (w - sfW("OPEN", c)) / 2, y + 4 + (SY(16) - sfCap(c)) / 2, "OPEN", (now / 700) % 5 ? C_GRN : rgb(20, 60, 30), c, 0, W); }
        for (int i = 0; i < 4; i++) t.fillRect(x + SX(8 + i * 21), g - SY(32), SX(17), SY(20), rgb(130, 180, 190));
    } else for (int i = 0; i < 9; i++) {                      // a server room
        const int x = SX(i * 37 - 6), rh = (g - SY(24)) / 12; t.fillRect(x, SY(18), SX(32), g - SY(22), rgb(32, 36, 64));
        for (int j = 0; j < 12; j++) { t.fillRect(x + 3, SY(22) + j * rh, SX(26), rh - 3, C_INK); for (int q = 0; q < 4; q++) t.fillRect(x + SX(5 + q * 5), SY(22) + j * rh + rh / 3, SX(3), 2, unit(i * 97 + j * 13 + q + now / (170 + j * 30)) > 0.5f ? (q == 3 ? C_ORANGE : C_GRN) : rgb(12, 40, 30)); }
    }
}
void segFight(TFT_eSPI& t, const DetectionEngine& eng, uint32_t now, uint32_t segT) {
    Bout& b = s_bt;
    if (b.play && now - b.wall > 1500) b.play = false;         // it was left in the middle of a game
    if (s_btSeen != s_segStart && !b.play) { s_btSeen = s_segStart; memset(s_fb4, 0, sizeof s_fb4); b.seed = hash32(now) | 1; b.t = 100; b.wall = now; b.champ = b.streak ? b.champ : 255; b.picked = false; boutMatch(); }
    { int dt = (int)(now - b.wall); b.wall = now; if (dt > 100) dt = 100; if (dt > 0) while (dt > 0) { const int q = dt > 34 ? 34 : dt; boutStep(q); dt -= q; } }
    if (b.play) {                                             // the show waits, but not for an empty chair
        if (now - b.touch > 20000) boutEnd(); else { s_segStart = s_showClock - std::min<uint32_t>(segT, 5000); }
        s_btSeen = s_segStart;
    }
    const uint32_t T = b.t, e = T - b.pa; const int B = H - STRIP_H, bh = tiny() ? 17 : std::max(20, (int)(26 * std::min(W / 320.0f, H / 240.0f))), g = B - (b.play && b.ph == P_FIGHT ? bh + 12 : SY(24)); const bool small = tiny(), up = slim();
    const float k = std::min(W / 320.0f, H / 240.0f) * (up && !small ? 1.15f : 1); const uint8_t body = sfPx(F_ROUND, small ? 9 : TS > 1 ? 15 : 10); char s[48];
    memset(s_fb4, 0, sizeof s_fb4);
    if (b.ph == P_PICK) {
        t.fillRect(0, 0, W, B, rgb(20, 0, 64)); for (int i = 0; i < 14; i++) { const int x = (int)((i * W / 7 + now / 30) % (2 * W)) - W / 2; t.fillTriangle(x, 0, x + W / 14, 0, x - W / 4, B, rgb(44, 8, 100)); }
        const int top = B * 19 / 100, cw = W / 3, ch = B * 28 / 100; const char* hd = b.play ? "PICK YOUR FIGHTER" : "THE MAIN EVENT"; { const uint8_t c = sfFit(F_SHOUT, hd, W - 12, top * 70 / 100); ftC(t, W / 2, (top - sfCap(c)) / 2, hd, C_YEL, c); }
        for (uint8_t i = 0; i < BOXERS; i++) {
            const int x = (i % 3) * cw + 3, y = top + (i / 3) * ch + 2, w = cw - 6, h = ch - 4; const bool a = b.f[0].id == i, c = b.f[1].id == i && (!b.play || b.picked);
            t.fillRect(x, y, w, h, C_INK); t.drawRect(x, y, w, h, rgb(100, 72, 160)); if (a || c) for (int q = 0; q < 3; q++) t.drawRect(x + q, y + q, w - 2 * q, h - 2 * q, !q && (now / 160) & 1 ? C_WHITE : a ? C_CYAN : C_PINK);
            const uint8_t nc = sfFit(F_ROUND, ROSTER[i].name, w - 4, sfCap(body)); iconIn(t, ROSTER[i].type, x + w / 2, y + (h - sfCap(nc) - 5) / 2, std::min(w, h - sfCap(nc) - 8) * 40 / 100); if (sfW(ROSTER[i].name, nc) <= w - 2) ftC(t, x + w / 2, y + h - sfCap(nc) - 5, ROSTER[i].name, C_WHITE, nc); else txt(t, x + (w - tw(t, ROSTER[i].name, 1)) / 2, y + h - 11, ROSTER[i].name, C_WHITE, 1);
            if (a || c) { bar(t, a ? x : x + w - 14 * TS, y, 14 * TS, 8 * TS + 3, a ? C_CYAN : C_PINK); txt(t, (a ? x : x + w - 14 * TS) + 2, y + 2, a ? "1P" : "2P", C_INK, TS); }
        }
        const int y0 = top + 2 * ch, rm = B - y0;
        if (b.f[0].id < BOXERS) {
            const uint8_t c = sfFit(F_SHOUT, "DOORBELL", W * 38 / 100, rm * 34 / 100); const int y = y0 + rm * 12 / 100;
            for (int i = 0; i < 2; i++) { const Boxer& r = ROSTER[b.f[i].id]; ft(t, i ? W - 8 - sfW(r.name, c) : 8, y, r.name, i ? C_PINK : C_CYAN, c); snprintf(s, sizeof s, "%d dBm", boxDb(b.f[i].id)); if (rm > sfCap(c) + 14 * TS) txt(t, i ? W - 8 - tw(t, s, TS) : 8, y + sfCap(c) + 5, s, C_WHITE, TS); }
            ftC(t, W / 2, y, "VS", C_WHITE, sfPx(F_BLOCK, sfCap(c)));
        }
        if (!b.play) { const int w = std::min(W / 3, (int)(86 * k)); fightKey(t, 0, (W - w) / 2, B - bh - 3, w, bh, "PLAY", C_GRN, (now / 600) & 1); }
        strip(t, eng, now, "FIGHT", b.play ? "TAP THE ONE YOU LIKE" : "THEY WILL FIGHT ANYWAY. PLAY TAKES OVER.", C_RED); return;
    }
    if (b.ph == P_BELT) {
        const Boxer& r = ROSTER[b.champ]; t.fillRect(0, 0, W, B, rgb(60, 20, 0)); for (int i = 0; i < 12; i++) { const float a = i * 0.5236f + now / 2600.0f; t.fillTriangle(W / 2, B * 42 / 100, W / 2 + (int)(cosf(a) * W), B * 42 / 100 + (int)(sinf(a) * W), W / 2 + (int)(cosf(a + 0.26f) * W), B * 42 / 100 + (int)(sinf(a + 0.26f) * W), rgb(100, 44, 0)); }
        static const uint16_t CF[4] = { C_PINK, C_CYAN, C_YEL, C_GRN }; for (int i = 0; i < 40; i++) t.fillRect((int)(unit(i + 3) * W + sinf(now / 300.0f + i) * 6), (int)(unit(i) * B + now * (1 + unit(i + 9)) / 18) % B, 3 * TS, 4 * TS, CF[i & 3]);
        const uint8_t hc = sfFit(F_SHOUT, "TONIGHT'S CHAMPION", W - 16, B * 13 / 100); ftC(t, W / 2, 6, "TONIGHT'S CHAMPION", C_YEL, hc); iconIn(t, r.type, W / 2, B * 40 / 100, (int)(B * (up && !small ? 17 : 21) / 100));
        const int by = B * 68 / 100, br = B * 7 / 100, bw = std::min(W * 3 / 5, B); t.fillRect((W - bw) / 2, by - br * 6 / 10, bw, br * 12 / 10, rgb(110, 64, 20)); for (int i = -1; i <= 1; i++) { const int q = i ? br * 6 / 10 : br; t.fillCircle(W / 2 + i * bw * 3 / 10, by, q, C_YEL); t.fillCircle(W / 2 + i * bw * 3 / 10, by, q * 3 / 4, C_GOLD); }
        const uint8_t nc = sfFit(F_SHOUT, r.name, W / 2, B * 10 / 100); const int ny = by + br + 5; ftC(t, W / 2, ny, r.name, C_WHITE, nc);
        if (b.play) { const int w = std::min(W / 3, (int)(92 * k)); fightKey(t, 0, W - w - 5, B - bh - 4, w, bh, "AGAIN", C_GRN, (now / 600) & 1); }
        snprintf(s, sizeof s, b.streak > 1 ? "%u IN A ROW" : b.play ? (b.winner ? "NOT YOU" : "THAT'S YOU") : "NEW CHAMPION", (unsigned)b.streak); if (ny + sfCap(nc) + 5 + 8 * TS < B) txt(t, (W - tw(t, s, TS)) / 2, ny + sfCap(nc) + 5, s, C_YEL, TS);
        strip(t, eng, now, "FIGHT", "THE BELT IS A USB CABLE. CHARGE ONLY.", C_RED); return;
    }
    const uint8_t place = (uint8_t)((s_loop / 4 + b.round) % 3); const int sh = T - b.shake < 130 && b.shake ? ((T / 30) & 1 ? 2 : -2) : 0; arena(t, place, g, B, now);
    const int R = (int)(35 * k);
    auto Y = [&](int id) { return g - R - 2 - (int)(ROSTER[id].air * 0.72f * k * (small ? 0.4f : 1)); };
    for (int i = 0; i < 2; i++) {                             // the two of them, gloves up
        const Fighter& a = b.f[i]; const Boxer& r = ROSTER[a.id]; const int dir = i ? -1 : 1; const uint32_t q = T - a.at; const bool lose = (b.ph == P_KO || b.ph == P_FINISH) && i != b.winner;
        float gx = 20, gy = 0, x = a.x, y = Y(a.id) + (r.air ? sinf(T / 210.0f + i) * 5 : -fabsf(sinf(T / 260.0f + i)) * 3) * k; auto u = [&](float n) { const float v = q / n; return v > 1 ? 1.0f : v; };
        if (a.st == ST_PUNCH) gx += sinf(u(300) * 3.14f) * 44; if (a.st == ST_SHOOT) gx += sinf(u(400) * 3.14f) * 22; if (a.st == ST_BLOCK) { gx = 15; gy = -9; }
        if (a.st == ST_HEAVY) { const float v = u(620); gx = v < 0.5f ? 20 - v * 44 : 20 + sinf((v - 0.5f) * 6.28f) * 56; if (v < 0.5f) x -= dir * v * 18; }
        if (a.st == ST_HURT) { x -= dir * 4; y -= sinf(u(280) * 3.14f) * 6 * k; }
        if (b.ph == P_KO && !lose) { y -= fabsf(sinf(T / 170.0f)) * 12 * k; gy = -26; }
        const int px = SX((int)x) + sh; int py = (int)y, rr = R;
        if (lose) { const float d = b.ph == P_KO ? 1 : ez(((int)e - 2100) / 700.0f); py += (int)((g - R * 0.45f - py) * d); rr = R - (int)(R * 0.25f * d); }
        t.fillEllipse(px, g + 5, (int)(22 * k), std::max(2, (int)(3 * k)), rgb(20, 4, 50)); iconIn(t, r.type, px, py, rr);
        if (a.st == ST_HURT && q < 90) t.drawCircle(px, py, rr + 2, C_WHITE);
        if (lose && b.ph == P_KO) { for (int j = 0; j < 3; j++) { const float w = T / 300.0f + j * 2.1f; const int sx = px + (int)(cosf(w) * R), sy = py - rr - (int)(8 * k) + (int)(sinf(w) * 5 * k), z = std::max(2, (int)(4 * k)); t.fillTriangle(sx - z, sy, sx + z, sy, sx, sy - z, C_YEL); t.fillTriangle(sx - z, sy - z / 2, sx + z, sy - z / 2, sx, sy + z / 2, C_YEL); } continue; }
        if (lose && b.ph == P_FINISH) continue;
        for (int m = 0; m < 2; m++) { const int X = px + (int)(dir * (R * 0.55f + (m ? (a.st == ST_BLOCK ? 20 : 13) : gx) * k)), Yy = py + (int)((4 + gy + m * 9) * k), z = std::max(3, (int)(7 * k)); t.fillCircle(X, Yy, z + 1, C_BLACK); t.fillCircle(X, Yy, z, m ? mix565(r.c, C_BLACK, 0.3f) : r.c); t.fillCircle(X - z / 3, Yy - z / 3, std::max(1, z / 3), mix565(r.c, C_WHITE, 0.6f)); }
        if (a.st == ST_BLOCK) for (int j = -1; j <= 1; j++) t.drawEllipse(px + dir * (int)(R * 0.9f), py, (int)(16 * k) + j, (int)(32 * k) + j, C_WHITE);
        if (b.play && !i && b.ph == P_FIGHT && ((T / 200) & 1)) ftC(t, px, std::max(SY(46), py - R - (int)(16 * k)), "YOU", C_GRN, sfPx(F_BLOCK, (int)(12 * k)));
    }
    if (b.shotBy >= 0) { const int d = b.shotBy ? -1 : 1, x = SX((int)b.shotX), y = Y(b.f[b.shotBy].id); const uint16_t c = ROSTER[b.f[b.shotBy].id].c; for (int r = 0; r < 3; r++) for (int j = -5; j <= 5; j++) t.fillRect(x - (int)(d * (r * 7 - cosf(j * 0.24f) * 9) * k), y + (int)(sinf(j * 0.24f) * 14 * k), 2 * TS, 3 * TS, r ? c : C_WHITE); }
    if (b.sparkAt && T - b.sparkAt < 420) {
        const float u = (T - b.sparkAt) / 420.0f; const int x = SX((int)b.sparkX), y = g - R - (int)(b.sparkY * k * (small ? 0.4f : 1));
        for (int a = 0; a < 10; a++) { const float r = (a & 1 ? 9 : 24) * (0.5f + u) * k, w = a * 0.628f; t.fillTriangle(x, y, x + (int)(cosf(w) * r), y + (int)(sinf(w) * r), x + (int)(cosf(w + 0.5f) * 7 * k), y + (int)(sinf(w + 0.5f) * 7 * k), mix565(a & 1 ? C_YEL : C_WHITE, C_RED, u)); }
        const uint8_t c = sfPx(F_BLOCK, std::max(9, (int)(16 * k))); const int w = sfW(b.word, c) / 2 + 4; if (u < 0.8f) ftC(t, std::max(w, std::min(W - w, x)), std::max(SY(50), y - (int)((44 + u * 10) * k)), b.word, C_YEL, c);
    }
    if (b.sup >= 0) {                                         // the special: a close-up across the middle
        const Boxer& r = ROSTER[b.f[b.sup].id]; const float u = ez((T - b.supAt) / 260.0f); const int y = B * 32 / 100, h = B * 30 / 100, n = h * 44 / 100, d = b.sup ? -1 : 1;
        bar(t, 0, y, W, h, mix565(r.c, C_INK, 0.6f)); for (int i = 0; i < 16; i++) { const int w = SX(40 + (int)(unit(i + 4) * 80)), x = (int)((uint32_t)(unit(i + 8) * 2 * W + (T - b.supAt) * W / 360 + (i & 1) * 40) % (uint32_t)(W + w)) - w; t.drawFastHLine(d > 0 ? x : W - x - w, y + 2 + (int)(unit(i) * (h - 4)), w, mix565(r.c, C_WHITE, 0.5f)); }
        t.fillRect(0, y, W, 2, C_WHITE); t.fillRect(0, y + h - 2, W, 2, C_WHITE); const int ix = (int)((n + 8) * (2 * u - 1)); iconIn(t, r.type, d > 0 ? ix : W - ix, y + h / 2, n);
        if (T - b.supAt > 300) { const int l = d > 0 ? 2 * n + 14 : 6, w = W - 2 * n - 20; const uint8_t c = sfFit(F_SHOUT, r.move, w, h * 45 / 100); ftC(t, l + w / 2, y + (h - sfCap(c)) / 2, r.move, C_WHITE, c); }
    }
    const int bw = W / 2 - SX(18), hh = small ? 7 : SY(11), y0 = small ? 5 : SY(9), ny = y0 + hh + 4;
    for (int i = 0; i < 2; i++) {                             // the bars
        const Fighter& a = b.f[i]; const Boxer& r = ROSTER[a.id]; const int x = i ? W - bw - 6 : 6; auto fill = [&](float v, uint16_t c) { const int n = (int)(bw * v); t.fillRect(i ? x : x + bw - n, y0, n, hh, c); };
        bar(t, x - 2, y0 - 2, bw + 4, hh + 4, C_WHITE); t.fillRect(x, y0, bw, hh, rgb(96, 10, 20)); fill(a.ghost, C_WHITE); fill(a.hp, a.hp > 0.35f ? C_YEL : (T / 120) & 1 ? C_RED : C_ORANGE);
        txt(t, i ? x + bw - tw(t, r.name, TS) : x, ny, r.name, C_WHITE, TS); const int my = ny + 8 * TS + 2, mw = bw * 45 / 100, n = (int)(mw * a.meter); t.fillRect(i ? x + bw - mw : x, my, mw, 3 * TS, C_INK); t.fillRect(i ? x + bw - n : x, my, n, 3 * TS, a.meter >= 1 && (T / 100) & 1 ? C_WHITE : r.c);
        for (int j = 0; j < 2; j++) t.fillCircle(i ? x + 4 * TS + j * 9 * TS : x + bw - 4 * TS - j * 9 * TS, ny + 4 * TS, 3 * TS, j < a.won ? C_YEL : rgb(64, 50, 100));
        if (a.combo > 1 && T - a.last < 1100 && b.ph == P_FIGHT) { snprintf(s, sizeof s, "%u HITS", (unsigned)a.combo); const uint8_t c = sfPx(F_SHOUT, (int)(18 * k)); ft(t, i ? W - 8 - sfW(s, c) : 8, my + 6 * TS, s, r.c, c); }
    }
    if (b.ph == P_INTRO) {
        const int h = B * 26 / 100, y = B * 36 / 100; bar(t, 0, y, (int)(W * ez(e / 350.0f)), h, C_RED); t.fillRect(0, y + h, W, 3, C_YEL); snprintf(s, sizeof s, "ROUND %u", b.round); static const char* const PL[3] = { "THE ROOFTOP", "THE PARKING LOT", "THE SERVER ROOM" };
        const bool go = e > 950; const uint8_t c = sfFit(F_SHOUT, go ? "SCAN!" : s, W - 20, h * (go ? 70 : 52) / 100); ftC(t, W / 2, y + (go ? (h - sfCap(c)) / 2 : h / 10), go ? "SCAN!" : s, C_WHITE, c); if (!go) txt(t, (W - tw(t, PL[place], TS)) / 2, y + h - 8 * TS - 4, PL[place], C_YEL, TS);
    }
    if (b.ph == P_FINISH) {                                   // the cord
        const int px = SX((int)b.f[1 - b.winner].x) + (b.winner ? -1 : 1) * (int)(30 * k), ox = b.winner ? -20 : W + 20; const float u = ez(((int)e - 1200) / 700.0f); int lx = 0, ly = 0;
        for (int i = 0; i <= 16; i++) { const float q = i / 16.0f; const int x = px + (int)((ox - px) * q), y = g - (int)(10 * k) + (int)((sinf(q * 9 + e / 200.0f) * 4 - u * 30) * (1 - q) * k); if (i) for (int j = 0; j < 3; j++) t.drawLine(lx, ly + j, x, y + j, C_BLACK); lx = x; ly = y; }
        const int py = g - (int)((14 + u * 32) * k), z = std::max(6, (int)(12 * k)); t.fillRect(px - z / 2, py, z, z, C_WHITE); t.fillRect(px - z / 2 - z / 3, py + z / 6, z / 3, 2, C_TEXT); t.fillRect(px - z / 2 - z / 3, py + z * 2 / 3, z / 3, 2, C_TEXT);
        if (u > 0 && u < 1) for (int i = 0; i < 8; i++) t.fillRect(px + (int)((unit(i + T / 50) * 34 - 20) * k), py - (int)(unit(i + 20 + T / 50) * 30 * k), 3, 3, C_YEL);
        if (e < 2000) { if ((e / 260) % 4 != 3) { const uint8_t c = sfFit(F_SHOUT, "UNPLUG IT!", W - 20, B * 17 / 100); ftC(t, W / 2, B * 27 / 100, "UNPLUG IT!", C_RED, c); } }
        else if (e > 2300) { const char* l = "IT NEVER SAW THE CORD COMING."; const uint8_t c = sfFit(F_SHOUT, l, W - 12, B * 9 / 100); bar(t, 0, B * 27 / 100 - 5, W, sfCap(c) + 10, C_INK); ftC(t, W / 2, B * 27 / 100, l, C_WHITE, c); }
    }
    if (b.ph == P_KO) {
        const Boxer& r = ROSTER[b.f[b.winner].id]; const char* l = b.last ? "K.O." : "ROUND OVER"; const uint8_t c = sfFit(F_SHOUT, l, W - 24, B * (b.last ? 22 : 15) / 100); ftC(t, W / 2, B * 24 / 100, l, (now / 240) & 1 ? C_YEL : C_WHITE, c);
        if (b.last && e > 900) { const int y = B * 24 / 100 + sfCap(c) + 10; if (b.play) snprintf(s, sizeof s, "%s %s", b.winner ? "YOU LOSE." : "YOU WIN.", r.won); else snprintf(s, sizeof s, "%s WINS. %s", r.name, r.won); char wb[48]; memcpy(wb, s, sizeof wb); const char* ln[3]; const uint8_t kc = sfPx(F_ROUND, small ? 9 : TS > 1 ? 16 : 12); const int n = wrapPx(wb, kc, W - 16, ln, 3), lh = sfCap(kc) + 5; bar(t, 0, y, W, n * lh + 8, C_INK); for (int i = 0; i < n; i++) ftC(t, W / 2, y + 6 + i * lh, ln[i], r.c, kc); }
    }
    if (b.play) {
        const int w = (W - 16) / 3; fightKey(t, 0, 4, B - bh - 4, w, bh, "PUNCH", C_RED, b.f[0].st == ST_PUNCH); fightKey(t, 1, 8 + w, B - bh - 4, w, bh, "BLOCK", C_CYAN, b.f[0].st == ST_BLOCK); fightKey(t, 2, 12 + 2 * w, B - bh - 4, w, bh, "SPECIAL", b.f[0].meter >= 1 ? C_YEL : C_MUTE, b.f[0].meter >= 1 && (T / 200) & 1);
    } else if (b.ph != P_FINISH) { const int w = (int)(58 * k) < 40 ? 40 : (int)(58 * k); fightKey(t, 0, W - w - 5, B - bh - 3, w, bh, "PLAY", C_GRN, false); }
    strip(t, eng, now, "FIGHT", "NO DEVICES WERE HARMED. ONE WAS UNPLUGGED.", C_RED);
}
