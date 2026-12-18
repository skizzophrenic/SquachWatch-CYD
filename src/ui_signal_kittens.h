// SquachWatch-CYD - NEWSROOM: Kittens, front on (the owner's art of her,
// yelling and pointing at you). One picture, shared by every scene she is in:
// the Max Headroom interruption, the end of WHAT TO DO, the call-in line, and
// her call into [sw]'s call-in hour.
#pragma once
#include "kittens_front.h"
#include "kittens_yell.h"

// Kittens, front on, from her portrait: sc is the size of one of her pixels.
void kittensFront(TFT_eSPI& t, int cx, int by, float sc, int yell = -1) {   // the art yells; yell 0: her mouth between shouts
    const int x0 = cx - (int)(KITTENS_FRONT_W * sc / 2), y0 = by - (int)(KITTENS_FRONT_H * sc);
    for (int y = 0; y < KITTENS_FRONT_H; y++) {
        const int sy = y0 + (int)(y * sc), sh = y0 + (int)((y + 1) * sc) - sy;
        if (sy >= H) break;
        for (int x = 0; x < KITTENS_FRONT_W; x++) {
            uint8_t b = KITTENS_FRONT[(y * KITTENS_FRONT_W + x) >> 1];
            const int px = x - KITTENS_YELL_X, py = y - KITTENS_YELL_Y;
            if (yell >= 0 && px >= 0 && py >= 0 && px < KITTENS_YELL_W && py < KITTENS_YELL_H) b = KITTENS_YELL[yell][(py * KITTENS_YELL_W + px) >> 1];
            const uint8_t i = (x & 1) ? (uint8_t)(b >> 4) : (uint8_t)(b & 15);
            if (!i) continue;
            const int sx = x0 + (int)(x * sc);
            t.fillRect(sx, sy, x0 + (int)((x + 1) * sc) - sx, sh, KITTENS_FRONT_PAL[i]);
        }
    }
}
