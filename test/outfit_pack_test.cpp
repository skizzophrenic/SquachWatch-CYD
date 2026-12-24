// The 3D outfits' pack (packs/outfits/OUTFITS.PAK, src/outfit_pack.cpp): every
// outfit he owns is in it, under its own number, and unpacks to a whole
// picture; and a pack damaged anywhere is refused rather than drawn.
#include "../include/outfit_pack.h"
#include <stdio.h>
#include <string.h>
#include <vector>



static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::vector<uint8_t> file(const char* p) {
    std::vector<uint8_t> b; FILE* f = fopen(p, "rb"); if (!f) return b;
    uint8_t x[4096]; size_t n; while ((n = fread(x, 1, sizeof x, f)) > 0) b.insert(b.end(), x, x + n);
    fclose(f); return b;
}

int main() {
    std::vector<uint8_t> b = file("../packs/outfits/OUTFITS.PAK");
    CHECK(b.size() > 100000 && b.size() < 1048576 - 4096);   // one place on the shelf is 1 MB
    if (b.empty()) return 1;
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 128; i < b.size(); i++) { c ^= b[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); }
    c = ~c;
    CHECK((uint32_t)(b[28] | b[29] << 8 | b[30] << 16 | (uint32_t)b[31] << 24) == c);
    CHECK(Wear::loadFromMemory(b.data(), b.size()));
    for (uint8_t id = 1; id < 22; id++) {              // OutfitId, src/squachy.cpp
        const Wear::Suit* s = Wear::get(id);
        CHECK(s != nullptr); if (!s) { printf("  outfit %d\n", id); continue; }
        CHECK(s->id == id && s->w >= 60 && s->w <= 240 && s->h >= 120);
        for (int f = 0; f < Wear::FRAMES; f++) {
            uint32_t on = 0; for (uint32_t k = 0; k < (uint32_t)s->w * s->h; k++) on += s->pix[(uint32_t)f * s->w * s->h + k] != 0;
            CHECK(on > 5000);                          // somebody is in the picture
            CHECK(s->foot[f] < 40 && s->top[f] < 60);
        }
    }
    CHECK(Wear::get(0) == nullptr && Wear::get(60) == nullptr);
    CHECK(!Wear::loadFromMemory(b.data(), 64));        // cut short
    std::vector<uint8_t> half(b.begin(), b.begin() + b.size() / 2);
    Wear::loadFromMemory(half.data(), half.size());
    for (uint8_t id = 1; id < 22; id++) Wear::get(id); // whatever is left, or nothing: no reading past the end
    uint32_t r = 12345;
    for (int n = 0; n < 60; n++) {                     // damage, anywhere
        std::vector<uint8_t> d = b;
        for (int k = 0; k < 40; k++) { r = r * 1664525u + 1013904223u; d[128 + r % (d.size() - 128)] ^= (uint8_t)(r >> 24 | 1); }
        if (!Wear::loadFromMemory(d.data(), d.size())) continue;
        const Wear::Suit* s = Wear::get((uint8_t)(1 + n % 21));
        if (s) for (uint32_t k = 0; k < (uint32_t)s->w * s->h * Wear::FRAMES; k++) if (s->pix[k] > 31) { CHECK(false); break; }
    }
    if (!fails) printf("outfit_pack_test: all good\n");
    return fails != 0;
}
