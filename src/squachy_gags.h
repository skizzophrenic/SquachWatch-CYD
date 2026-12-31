#pragma once
// Squachy's gags. Included by squachy.cpp, ahead of drawBody(). Each one is
// worked out from how long it has been running and nothing else, so a banded
// board that draws him twice a frame draws the same thing twice. pose() moves
// him through s_rig; front() draws whatever is in the air, on him or on the
// glass. startGag() and stopGag() in squachy.cpp decide when.
namespace Gag {
enum Id : uint8_t { GUM_FACE, GUM_LIFT, GUM_LEAVES, JUGGLE, DANCE, STRETCH, NAP, WINK, LEAN,
                    BUFFER, STARE, PEEK, MOONWALK, SECRET, FAR, LIFE, COUNT };     // LIFE: one of the longer ones, squachy_life.inc
struct Say { uint8_t gag; uint16_t at; const char* line; bool low; };     // low: he is up close, so under his chin
const Say SAYS[] = {
    { GUM_FACE, 100, "Watch this.", false }, { GUM_FACE, 4200, "I can still see. It's all pink.", false }, { GUM_FACE, 7600, "Got it all.", false },
    { GUM_LIFT, 100, "Watch this.", false }, { GUM_LIFT, 3500, "Oh no.", false }, { GUM_LIFT, 7000, "That was the whole flight plan.", false },
    { GUM_LEAVES, 100, "Watch this.", false }, { GUM_LEAVES, 5000, "It had plans.", false }, { GUM_LEAVES, 9300, "It did not have plans.", false },
    { JUGGLE, 100, "No hands! I don't have any.", false }, { JUGGLE, 5000, "...Packet loss.", false }, { JUGGLE, 9100, "Retransmitted.", false },
    { DANCE, 4300, "How long was I on screen?", false }, { DANCE, 7200, "Worth it.", false },
    { STRETCH, 2600, "Right. The box.", false }, { STRETCH, 5600, "Roomier this way.", false },
    { NAP, 5400, "I was monitoring.", false }, { NAP, 8300, "That's not mine.", false },
    { WINK, 2000, "It's stuck.", false }, { WINK, 4900, "Who turned off the lights.", true }, { WINK, 8000, "Never wink.", false },
    { LEAN, 3300, "Anybody in there?", true }, { LEAN, 7300, "You smudged my screen.", false },
    { BUFFER, 100, "So anyway, I was--", false }, { BUFFER, 6200, "...and that's why I'm banned.", false },
    { STARE, 200, "Staring contest. Go.", false }, { STARE, 6900, "You blinked.", false },
    { PEEK, 4500, "Still there?", true }, { PEEK, 8100, "Just checking.", false },
    { SECRET, 1900, nullptr, true }, { SECRET, 6500, "We never spoke.", false },
    { FAR, 2900, "Can you still see me?", false }, { FAR, 6700, "How about now?", true },
    { MOONWALK, 1300, "Smooth.", false }, { MOONWALK, 6600, "Nobody saw the end part.", false },
};
// The same moments the way he remembers them: every other time a gag comes
// round it has these words instead. One for each line above, in order.
const char* const THEN[] = {
    "This gum came on a tape. Six feet of it.", "Somebody get the peanut butter.", "It worked. I'm a sandwich now.",
    "It came with a baseball card.", "Oh no.", "I still have the card.",
    "I've had this piece since fourth grade.", "Go. Be free. Call collect.", "It reversed the charges.",
    "I learned this from a library book.", "...I learned most of it.", "The book is nineteen years late.",
    "This is how we asked people to dance.", "Nobody said yes.",
    "Ow. Picture tube.", "These used to weigh ninety pounds.",
    "I was taping it. I wasn't asleep.", "That's not mine.",
    "My grandmother warned me about this.", "Did the tape run out?", "Picture day. Every single year.",
    "Is it on channel three?", "Blow on it and try again.",
    "So then my mom picked up the phone and--", "...and that's how I lost the whole download.",
    "First one to blink gives back the cartridge.", "You blinked. It has my name on it in marker.",
    "Can you come outside?", "Okay. I'll be on my bike.",
    nullptr, "Pinky swear.",
    "This is how big a TV was.", "And this is how close we sat.",
    "Normally there's cardboard.", "That's what the cardboard is for.",
};
static_assert(sizeof(THEN) / sizeof(THEN[0]) == sizeof(SAYS) / sizeof(SAYS[0]), "a line for every line");
static uint16_t s_then = 0;                             // which gags are on their second set, a bit each
const uint16_t LEN[COUNT] = { 10000, 9200, 11600, 11200, 10000, 8400, 10600, 11000, 11000, 9000, 8600, 10200, 9200, 8600, 10400 };

static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
struct Rig {
    bool armL, armR, front;                 // front: the arms go over his face
    float lx, ly, rx, ry, wide;             // where each arm ends, from his middle and head top; wide: out to the edges
    float dx, dy, off, size;                // off: in screen widths
    float head, headX, face, dip, hip, hairX, hairY, legL, legR;
    float shade, lid, tilt, up;
    int8_t mouth, walk; uint8_t shut;       // mouth -1: whatever he was doing. shut: 1 left, 2 right, 3 both, 4 no blinking
    uint32_t hold;                          // not 0: stopped dead at this moment
};
static const char* const SECRETS[] = {
    "It's always DNS.", "I ate a SIM card once.", "I've never seen the forest.",
    "The toaster has a better IP.", "The van knows my name.", "There is no second Squachy.",
    "I never rewound it.", "My uncle doesn't work there.", "I taped over the wedding.",
};
static Rig s_rig;
static uint8_t  s_which = 0;                            // which secret
static uint8_t  s_gag = COUNT;
static uint32_t s_from = 0, s_now = 0, s_last = 0;     // began, this frame, how far in the frame before was

static float ease(float t, float a, float b) { float k = (t - a) / (b - a); k = k < 0 ? 0 : k > 1 ? 1 : k; return k * k * (3 - 2 * k); }
static float hump(float t, float a, float b) { return t <= a || t >= b ? 0.0f : sinf((t - a) / (b - a) * 3.14159265f); }
static float hold(float t, float a, float b, float c, float d) { return ease(t, a, b) * (1 - ease(t, c, d)); }   // in, stay, out
static float mixf(float a, float b, float k) { return a + (b - a) * k; }
static bool  in(float t, float a, float b) { return t >= a && t < b; }
// Rest is where his arms hang; an arm on its way up starts there.
static void armR(Rig& r, float x, float y, float k) { if (k > 0.01f) { r.armR = true; r.rx = mixf(14, x, k); r.ry = mixf(44, y, k); } }
static void armL(Rig& r, float x, float y, float k) { if (k > 0.01f) { r.armL = true; r.lx = mixf(-14, x, k); r.ly = mixf(44, y, k); } }
static void land(Rig& r, float t, float at) { const float k = hump(t, at, at + 420); r.dip += 7 * k; r.hairY -= 4 * hump(t, at - 200, at + 120); r.head += 2 * k; }
// Three puffs, with a breath between them. How full the bubble is, 0 to 1.
static float puffs(float t) { return 0.35f * ease(t, 1100, 1450) + 0.33f * ease(t, 1750, 2100) + 0.32f * ease(t, 2400, 2800); }
static void blow(Rig& r, float t) {
    if (t < 1000) { r.mouth = ((int)t / 170) & 1 ? (int8_t)Look::M_FLAT : (int8_t)Look::M_SMIRK; r.head = 0.7f * sinf(t / 54.0f); return; }
    const float in_ = hump(t, 900, 1150) + hump(t, 1500, 1800) + hump(t, 2150, 2450), out = hump(t, 1100, 1500) + hump(t, 1750, 2150) + hump(t, 2400, 2850);
    r.head = -2.2f * in_ + 1.6f * out; r.dip = 1.5f * out; r.up = -1.2f * ease(t, 1000, 2800); r.hairY = -1.5f * in_;
}

// Up to the glass: k 0.55 is a good look at him, 0.7 is mostly face. He comes
// down as he comes in, so it is his head that ends up in the middle.
static void near(Rig& r, float k) { r.size = 1 + k; r.dy = 42 * k; }

static void pose(uint8_t g, float t, Rig& r) {
    memset(&r, 0, sizeof r);
    r.size = 1.0f; r.mouth = -1;
    const float wob = sinf(t / 90.0f);
    switch (g) {
        case GUM_FACE:
            if (t < 3400) { blow(r, t); if (t > 2850) { r.shut = 4; r.face = 0; r.tilt = 0.4f; } break; }
            r.head = 4.0f * hump(t, 3400, 3720); r.hairY = -5 * hump(t, 3380, 3800); r.dip = 3 * hump(t, 3400, 3800); r.shut = 4;
            if (t < 4200) r.mouth = Look::M_OH;
            if (in(t, 3900, 5600)) r.face = 1.8f * sinf((t - 3900) / 210.0f);                          // looks for the room
            if (in(t, 5700, 7300)) { r.front = true; armR(r, 12 - 22 * ease(t, 6000, 6700), 9, hold(t, 5700, 6000, 6900, 7300)); r.headX = -2.0f * hump(t, 6000, 6900); }
            if (t > 7500) { r.head = -1; r.mouth = in(t, 7600, 9600) ? -1 : (int8_t)Look::M_GRIN; }
            break;
        case GUM_LIFT: {
            if (t < 2900) { blow(r, t); break; }
            const float k = ease(t, 2900, 4700);
            if (t < 6200) {
                r.dy = -8.0f * k + 0.8f * sinf(t / 260.0f) * k; r.dx = 3.0f * sinf(t / 480.0f) * k; r.up = -2.2f * k; r.shade = -4.5f * k; r.hairY = 1.5f * k;
                armL(r, -23, 24 + wob * 5, k); armR(r, 23, 24 - wob * 5, k);
                if (k > 0.2f) { r.legL = 2.5f + 2.5f * wob; r.legR = 2.5f - 2.5f * wob; }                // still walking
            } else { const float d = (t - 6200) / 260.0f; r.dy = d < 1 ? -8.0f * (1 - d * d) : 0; land(r, t, 6460); r.shade = -4.5f * (1 - ease(t, 6700, 6800));
                r.mouth = t < 6900 ? (int8_t)Look::M_OH : -1; if (t > 6900) r.tilt = 0.6f; }
            break; }
        case GUM_LEAVES:
            if (t < 2900) { blow(r, t); break; }
            if (t < 7000) { const float w = hold(t, 2900, 3100, 6400, 7000); r.up = -1.6f * w; r.shade = -3.4f * w; r.head = -1.6f * w; r.face = 2.2f * w; r.headX = w; r.mouth = t < 4600 ? (int8_t)Look::M_OH : -1; }
            armR(r, 24, 13 + sinf(t / 105.0f) * 4, hold(t, 4300, 4600, 6200, 6600));                     // bye
            if (in(t, 6600, 7600)) { r.head = 2; r.tilt = -1.0f; r.up = -0.5f; r.mouth = Look::M_FLAT; }
            if (t > 7900) { r.face = -2.0f * (1 - ease(t, 9000, 9300)); r.tilt = t < 9100 ? 0 : 1.0f; r.mouth = in(t, 7900, 9100) ? (int8_t)Look::M_OH : -1; r.head = 3 * hump(t, 9050, 9300); r.lid = t > 9300 ? 0.35f : 0; }
            break;
        case JUGGLE:
            if (t < 4600) {
                const float k = ease(t, 0, 300), a = t / 200.0f * 3.14159265f;
                armL(r, -20, 27 - 4 * fabsf(sinf(a)), k); armR(r, 20, 27 - 4 * fabsf(cosf(a)), k);
                r.face = 1.8f * sinf(t / 191.0f) * k; r.headX = 0.8f * sinf(t / 191.0f) * k; r.head = -1.2f * k; r.up = -0.8f * k; r.dip = 1.2f * fabsf(sinf(a)) * k;
                if (t > 3850) { r.face = 0; r.head = 1.5f; r.shade = 2.5f; r.up = -1.5f; }
            } else {
                const float k = 1 - ease(t, 4600, 5000); armL(r, -20, 27, k); armR(r, 20, 27, k);
                const float dn = 1 - ease(t, 6500, 6700); r.head = 2.0f * dn; r.shade = 3.0f * dn; r.up = -1 * dn; r.mouth = t < 5000 ? (int8_t)Look::M_FLAT : -1;
                r.legR = 6 * hump(t, 6700, 7100); r.dx = -2 * hump(t, 6650, 7150);                       // a boot
                if (in(t, 7100, 8500)) { r.face = 2; r.mouth = Look::M_SMIRK; }
                if (t >= 8500) { r.headX = 4 * hump(t, 8500, 8900); r.head = 3 * hump(t, 8500, 8800); r.hairX = 5 * hump(t, 8500, 9000); r.shade = -4.5f * (1 - ease(t, 8950, 9050)); r.mouth = t < 9000 ? (int8_t)Look::M_OH : -1; r.up = t < 9000 ? -2 : 0; }
            }
            break;
        case DANCE: {
            const bool again = t > 8600;
            const float c = again ? t - 8600 : t < 3000 ? t : 3000, back = again ? 1 : 1 - ease(t, 5000, 6000);
            const float s = sinf(c / 300.0f * 3.14159265f), lo = again ? 1 : 1 - ease(t, 3900, 4900);
            r.dx = s * 7 * back; r.hip = -s * 2 * back; r.head = (fabsf(s) * 3 - 1) * back; r.headX = s * 2 * back; r.dip = 2.5f * (1 - fabsf(s)) * back; r.hairX = -s * 3 * back;
            armL(r, -22, s > 0 ? 4 : 30, lo); armR(r, 22, s > 0 ? 30 : 4, back);                         // one arm at a time
            if (s > 0.4f) r.legL = 4 * back; else if (s < -0.4f) r.legR = 4 * back;
            r.mouth = t < 3000 || again ? (int8_t)Look::M_GRIN : t < 4300 ? (int8_t)Look::M_FLAT : -1;
            if (in(t, 3000, 4300)) { r.up = -2.4f; r.shut = 4; }
            if (in(t, 6000, 8600)) { r.legR = ((int)t / 240) & 1 ? 2 : 0; r.face = 1.5f * hold(t, 6100, 6300, 6900, 7100); }   // the foot has not stopped
            break; }
        case STRETCH:
            if (t < 1900) { const float k = ease(t, 200, 1000), more = ease(t, 1000, 1850); r.dip = 4 * hump(t, 0, 400); armL(r, -19 - 2 * more, -15 * more, k); armR(r, 19 + 2 * more, -15 * more, k); r.mouth = Look::M_YAWN; r.lid = 1; r.head = -1.5f * k; r.hairY = -2 * more; }
            else if (t < 2300) { const float k = 1 - ease(t, 1900, 2150); armL(r, -21, -15, k); armR(r, 21, -15, k); r.mouth = Look::M_OH; r.up = -2.5f; r.shade = -4.5f; r.head = 3 * hump(t, 1880, 2300); r.dip = 5 * hump(t, 1880, 2300); r.shut = 4; }
            else if (t < 4600) { r.front = true; armR(r, 13 + sinf(t / 95.0f) * 2.5f, -1, hold(t, 2350, 2600, 4200, 4500)); r.tilt = -1.0f; r.lid = 0.4f; r.head = 1; r.headX = -1; r.mouth = t < 2600 ? (int8_t)Look::M_WAVY : -1; }
            else { const float k = hold(t, 4700, 5000, 7500, 7750); armL(r, -21, 25, k); armR(r, 21, 25, k); r.wide = hold(t, 5000, 5800, 7300, 7500);
                r.head = -1 * k; r.lid = 0.7f * r.wide; r.mouth = in(t, 5600, 7400) ? -1 : (int8_t)Look::M_GRIN; r.dip = 4 * hump(t, 7450, 7850); if (r.wide > 0.98f) r.dx = 1.2f * sinf(t / 60.0f) * hump(t, 5900, 6500); }
            break;
        case NAP:
            if (t < 4300) { r.lid = 1; r.mouth = Look::M_FLAT; const float nod = fmodf(t, 1300) / 1300; r.head = 1.5f + 4 * nod * nod; r.dip = 1.5f * nod; r.headX = -1.5f * ease(t, 0, 3000); r.hairY = nod; }
            else { r.head = 6 * hump(t, 4300, 4700); r.dip = 5 * hump(t, 4300, 4750); r.hairY = -5 * hump(t, 4280, 4700); r.shade = -5 * (1 - ease(t, 5200, 5350)); r.up = t < 5300 ? -2.5f : 0; r.shut = t < 6000 ? 4 : 0;
                r.mouth = t < 5300 ? (int8_t)Look::M_OH : in(t, 7300, 8300) ? (int8_t)Look::M_FLAT : -1;
                if (in(t, 7300, 9300)) { r.face = t < 8250 ? -2.2f : 0; r.head = t < 8250 ? 1.5f : 0; r.up = -1; }
                r.legL = 6 * hump(t, 9300, 9700); r.dx = 2 * hump(t, 9250, 9750); }
            break;
        case WINK:
            if (t < 300) break;
            r.shut = t < 3700 ? 1 : t < 4600 ? 2 : t < 7200 ? 3 : 4;
            r.head = -0.8f * hold(t, 300, 500, 1000, 1200);
            if (in(t, 1200, 1800)) { r.shut = ((int)t / 130) & 1 ? 3 : 1; r.headX = sinf(t / 40.0f); }                       // trying
            r.mouth = t < 1200 ? (int8_t)Look::M_SMIRK : t < 2000 ? (int8_t)Look::M_WAVY : in(t, 4600, 4900) ? (int8_t)Look::M_OH : -1;
            r.front = in(t, 3300, 5000);
            armL(r, -11, 9, hump(t, 3300, 4000)); armR(r, 11, 9, hump(t, 4250, 4950));
            r.head += 3 * hump(t, 3650, 3950) + 3 * hump(t, 4580, 4900); r.headX += 2.5f * hump(t, 3650, 3950) - 2.5f * hump(t, 4580, 4900);
            if (in(t, 5100, 6600)) { armL(r, -24, 26 + 3 * sinf(t / 130.0f), hold(t, 5100, 5400, 6200, 6600)); armR(r, 24, 26 - 3 * sinf(t / 130.0f), hold(t, 5100, 5400, 6200, 6600)); r.face = 1.8f * sinf(t / 260.0f); }
            if (in(t, 6700, 7300)) { r.face = 3.0f * sinf(t / 32.0f); r.headX = 1.5f * sinf(t / 32.0f); r.hairX = -4 * sinf(t / 32.0f); r.mouth = Look::M_WAVY; }   // shakes it loose
            if (in(t, 7300, 8000)) r.up = -1.8f;
            // Blind, he walks into the glass, and that is what knocks it loose.
            near(r, 0.6f * ease(t, 5100, 6680) * (1 - ease(t, 6900, 7600)));
            if (in(t, 5100, 6650)) { const float s = sinf(t / 95.0f); r.legL += 3 * (s > 0 ? s : 0); r.legR += 3 * (s < 0 ? -s : 0); }
            if (in(t, 8000, 9900)) { r.tilt = 1.0f; r.lid = 0.35f; }
            if (in(t, 10100, 10500)) { r.shut = 1; r.mouth = Look::M_WAVY; }                             // oh no
            break;
        case LEAN: {
            const float k = hold(t, 800, 1600, 6100, 6600); r.size = 1 + 0.55f * k; r.dy = 23 * k; r.off = 0.09f * k; r.shut = in(t, 1300, 5200) ? 4 : 0;
            r.face = 2 * hold(t, 100, 250, 550, 700); r.shade = 3.5f * hold(t, 1900, 2100, 5000, 5200); r.up = -1.2f * k;
            if (in(t, 2000, 4900)) { r.front = true; const float tap = hump(t, 2300, 2450) + hump(t, 2600, 2750) + hump(t, 2900, 3050); armR(r, 19 - 2 * tap, 12 + 3 * tap, hold(t, 2000, 2250, 3200, 3500)); }
            if (in(t, 5200, 6100)) { r.mouth = Look::M_OH; r.lid = 0.5f; }                               // fogs it up
            if (in(t, 6700, 9301)) r.face = 2 * hold(t, 6700, 6900, 7300, 7500) + 2 * hold(t, 8900, 9100, 9900, 9901);
            if (in(t, 6700, 7300)) { r.head = -1; r.mouth = Look::M_FLAT; r.tilt = 0.6f; }
            if (t > 9300) { r.front = true; armR(r, 25 + 5 * sinf(t / 90.0f), 25, hold(t, 9300, 9500, 10500, 10800)); r.face = 2; r.headX = 1.5f; r.mouth = Look::M_FLAT; }
            break; }
        case BUFFER: {
            const float u = t < 1400 ? t : t < 5700 ? 1400 : t;
            armR(r, 23, 12 + sinf(u / 110.0f) * 5, hold(u, 0, 300, 5900, 6200)); r.head = -1; r.face = 1.2f;
            if (in(t, 1400, 5700)) r.hold = s_from + 1400;
            else if (in(t, 5700, 6000)) { r.headX = 1.5f * sinf(t / 20.0f); }                          // catches up
            break; }
        case STARE:
            if (t < 5700) { r.shut = 4; r.hold = s_from + 200; const float k = ease(t, 2200, 5100); near(r, 0.7f * k); r.tilt = 1.2f * k; r.up = 0.6f * k; if (t > 4300) r.headX = 0.7f * sinf(t / 24.0f); r.mouth = in(t, 200, 2400) ? -1 : (int8_t)Look::M_FLAT; }
            else { near(r, 0.7f * (1 - ease(t, 6300, 7000))); r.shut = t < 6200 ? 3 : 0; r.head = 2 * hump(t, 5700, 6000); r.mouth = t < 6300 ? (int8_t)Look::M_FLAT : -1; if (t > 6300) r.head = -1; }
            break;
        case PEEK:
            if (t < 1300) { r.walk = -1; r.off = -0.65f * t / 1300; }
            else if (t < 4000) { const float k = hold(t, 2000, 2350, 3500, 3700); r.off = 0.65f - 0.17f * k; r.face = -2.4f; r.headX = -4 * k; r.shade = 3.5f; r.up = -2; r.shut = 4; }
            else if (t < 6300) { const float k = ease(t, 4100, 4400) * (1 - ease(t, 5900, 6250)); near(r, 0.75f); r.off = -0.85f + 0.36f * k; r.face = 2.4f; r.headX = 4 * k; r.shade = 3.5f; r.up = -2; r.shut = 4; }
            else if (t < 7700) { r.walk = 1; r.off = -0.48f * (1 - (t - 6300) / 1400); }
            else r.head = -1 * ease(t, 7700, 8000);
            break;
        case MOONWALK:
            if (t < 2500) { r.walk = 1; r.off = -0.26f * t / 2500; r.headX = -2; r.hip = -2; }
            else if (t < 3000) { r.off = -0.26f; r.head = 2 * hump(t, 2500, 3000); }
            else if (t < 5500) { r.walk = -1; r.off = -0.26f + 0.5f * (t - 3000) / 2500; r.headX = 2; r.hip = 2; }
            else if (t < 6400) { const float k = hump(t, 5500, 6400); r.off = 0.24f; r.dx = 8 * k; r.dip = 8 * k; r.head = 5 * k; r.mouth = Look::M_OH; armL(r, -25, 12 + wob * 6, k); armR(r, 25, 12 - wob * 6, k); r.hairX = 5 * k; }
            else { r.off = 0.24f * (1 - ease(t, 8300, 9200)); if (t > 8300) r.walk = -1; r.tilt = 0.6f; }
            break;
        case SECRET: {
            const float k = hold(t, 800, 1500, 5300, 6000); near(r, 0.6f * k);
            r.face = -2.4f * hold(t, 100, 250, 450, 550) + 2.4f * hold(t, 550, 650, 800, 900) - 2.4f * hold(t, 4000, 4150, 4450, 4550) + 2.4f * hold(t, 4550, 4650, 5000, 5100);
            r.headX = r.face * 0.6f; r.lid = 0.45f * k; r.head = 1.5f * k; r.shut = in(t, 1500, 5200) ? 4 : 0;
            if (in(t, 3900, 5300)) r.mouth = Look::M_SMIRK;
            if (in(t, 1800, 3950)) { r.front = true; armR(r, 13, 21, hold(t, 1800, 2050, 3700, 3950)); }   // behind his arm
            if (t > 6000) { r.face = 2.0f * hold(t, 7300, 7500, 8300, 8500); r.mouth = in(t, 7200, 8500) ? (int8_t)Look::M_FLAT : -1; r.up = -1.2f * hold(t, 7300, 7500, 8300, 8500); }
            break; }
        case FAR: {
            // Off into the distance, and back a bit too far.
            const float back = ease(t, 0, 2500) * (1 - ease(t, 5100, 6300)), close = hold(t, 5900, 6500, 8900, 9800);
            r.size = 1 - 0.58f * back + 0.65f * close; r.dy = -34 * back + 27 * close; r.off = 0.20f * back;
            if (t < 2500) r.walk = 1; else if (in(t, 5100, 6400)) r.walk = -1;
            if (in(t, 2700, 5000)) { const float k = hold(t, 2700, 2950, 4700, 5000), v = 5 * sinf(t / 110.0f); armR(r, 23, 8 + v, k); armL(r, -23, 8 - v, k); }
            if (t > 6400) { r.head = 3 * hump(t, 6400, 6750); r.up = -1.5f * close; r.shade = 4.6f * hold(t, 6900, 7100, 8500, 8700); r.mouth = t < 6700 ? (int8_t)Look::M_OH : -1; r.shut = t < 8900 ? 4 : 0; }
            if (in(t, 6720, 7320)) { r.front = true; armR(r, 14, 12 + r.shade, hold(t, 6720, 6880, 7120, 7320)); }   // pulls his glasses down
            if (in(t, 7600, 8300)) { r.shut = 1; r.mouth = Look::M_SMIRK; r.headX = -hump(t, 7600, 8300); }           // and a wink
            break; }
        default: break;
    }
}

// ---- the props -------------------------------------------------------------
static void letter(TFT_eSPI& t, int x, int y, int sz, const char* s, uint16_t c, uint16_t key) {
    const uint8_t f = t.textfont; t.setTextFont(1); t.setTextSize(sz);
    const int room = t.width() - (int)strlen(s) * 6 * sz; if (x > room) x = room;
    t.setTextColor(key); t.setCursor(x + 1, y + 1); t.print(s); t.setCursor(x - 1, y); t.print(s);
    t.setTextColor(c); t.setCursor(x, y); t.print(s); t.setTextSize(1); t.setTextFont(f);
}

static void front(TFT_eSPI& t, int cx, int hy, int hh, float scale, uint16_t key, int kb) {
    using namespace Theme;
    const float ms = (float)(s_now - s_from);
    auto U = [scale](float v) { return (int)lroundf(v * scale); };
    const uint16_t pink = blend(VAPOR_PINK, WHITE, 55);
    const int floorY = hy - U(s_rig.dy) - U(s_rig.dip) + U(55), home = cx - U(s_rig.dx) - (int)(s_rig.off * t.width());
    auto bubble = [&](int x, int y, int r) {
        t.fillCircle(x, y, r + kb, key); t.fillCircle(x, y, r, pink); t.fillCircle(x - r / 3, y - r / 3, r / 5 + 1, WHITE);
    };
    auto dust = [&](int x, float at) {
        const float k = (ms - at) / 420; if (k < 0 || k > 1) return;
        for (int i = 0; i < 6; i++) t.fillCircle(x + (i < 3 ? -1 : 1) * U(12 + (i % 3) * 4 + 9 * k), floorY - U((i % 3) * 2 * k + 2), U(2.6f * (1 - k)) + 1, blend(BG, WHITE, 150));
    };
    switch (s_gag) {
        case GUM_FACE: case GUM_LIFT: case GUM_LEAVES: {
            const float big = s_gag == GUM_LIFT ? 13.0f : s_gag == GUM_FACE ? 14.0f : 8.5f, end = s_gag == GUM_LIFT ? 6200 : s_gag == GUM_FACE ? 3400 : 2900;
            const float gk = puffs(ms), r = (1.5f + (big - 1.5f) * gk + sinf(ms / 110.0f) * 0.6f * gk) * scale;
            const int my = hh + U(19);
            if (ms > 1080 && ms < end) bubble(cx, my + (int)(r * (s_gag == GUM_FACE ? 0.8f - 0.75f * ease(ms, 2300, 2900) : 0.8f)), (int)r);   // the big one comes up over his face
            if (s_gag == GUM_LEAVES && ms >= end) {
                const float k = (ms - end) / 1000;
                if (ms < 6600) bubble(home + (int)(sinf(k * 1.9f) * U(9)) + U(13 * k), my + (int)(r * 0.8f) - (int)(U(7) * k * k + U(8) * k), (int)r);
                if (in(ms, 7700, 9100)) { const float q = (ms - 7700) / 1400; bubble(home - (int)((1 - q) * t.width() * 0.5f) - U(9 * q * 0), hh + U(16 - 9 * sinf(q * 3.14159265f * 1.5f) - 3 * (1 - q)), U(5)); }   // it came back
            }
            const float pops = s_gag == GUM_LEAVES ? 9100 : end, pk = (ms - pops) / 380;
            if (pk >= 0 && pk <= 1) for (int i = 0; i < 9; i++) t.fillCircle(cx + (int)(cosf(i * 0.7f) * (4 + pk * 22) * scale), my - U(4) + (int)(sinf(i * 0.7f) * (4 + pk * 22) * scale), (int)(U(2.6f) * (1 - pk)) + 1, pink);
            if (s_gag == GUM_LIFT) dust(cx, 6460);
            if (s_gag == GUM_FACE && ms > end) {
                const int gx = cx + U(s_rig.headX);
                const float k = ease(ms, 6000, 6700), d = ease(ms, 3700, 5400);
                const int x1 = gx + U(16) - U(33 * k), x0 = gx - U(16);
                if (x1 > x0 + 4) {                                          // on his shades, and dripping
                    t.fillRoundRect(x0, hh + U(3), x1 - x0, U(13), U(4), pink);
                    const float bx[7] = { -15, -9, -2, 5, 11, 15, 16 }, by[7] = { 13, 3, 1.5f, 3, 1.5f, 6, 13 }, br[7] = { 4.4f, 3.4f, 3, 3.6f, 3, 3.4f, 3.8f };
                    for (int i = 0; i < 7; i++) if (gx + U(bx[i]) < x1) t.fillCircle(gx + U(bx[i]), hh + U(by[i]), U(br[i]), pink);
                    const float dx[4] = { -11, -3, 4, 12 }, dl[4] = { 5, 9, 3, 7 };
                    for (int i = 0; i < 4; i++) if (gx + U(dx[i]) < x1) { t.fillRect(gx + U(dx[i]) - U(1.3f), hh + U(14), U(2.6f), U(1 + dl[i] * d), pink); t.fillCircle(gx + U(dx[i]), hh + U(15 + dl[i] * d), U(1.7f), pink); }
                    t.fillRoundRect(x0 + U(4), hh + U(5), U(8), U(1.5f) + 1, 1, WHITE); t.fillRect(x0 + U(14), hh + U(5), U(2), U(1.5f) + 1, WHITE);
                    if (k > 0.05f) for (int i = 0; i < 3; i++) t.drawLine(x1, hh + U(7 + 3 * i), cx + U(s_rig.rx), hy + U(s_rig.ry), pink);   // strings of it
                }
                t.fillCircle(gx + U(16), hh + U(6), U(3.4f), pink); t.fillCircle(gx + U(18), hh + U(10), U(2.2f), pink); t.fillRect(gx + U(14.5f), hh + U(4), U(1) + 1, U(1) + 1, WHITE);   // the bit he misses
            }
            break; }
        case JUGGLE:
            for (uint8_t i = 0; i < 3; i++) {
                const bool lost = i == 1; const float stop = lost ? 3800 : 4600;
                if (ms > stop && !lost) continue;
                const float ph = ms > stop ? stop + 400 : ms + i * 400.0f, u = fmodf(ph, 1200) / 1200; const int sd = ((int)(ph / 1200) & 1) ? 1 : -1;
                float x = -sd * 19 * cosf(u * 3.14159265f), y = 26 - sinf(u * 3.14159265f) * 40;
                int px = cx + U(x), py = hy + U(y);
                if (ms > stop) {
                    const float f = (ms - stop) / 1000, y0 = y, fl = 52, hit = sqrtf((fl - y0) / 150);
                    x += (15 - x) * (f < 1 ? f : 1); y = y0 + 150 * f * f;
                    if (f > hit) { const float b = f - hit; y = b < 0.4f ? fl - 9 * sinf(b / 0.4f * 3.14159265f) : b < 0.6f ? fl - 3 * sinf((b - 0.4f) / 0.2f * 3.14159265f) : fl; }
                    px = home + U(x); py = floorY + U(y - 55);
                    if (ms > 6900) { const float q = (ms - 6900) / 500; px += (int)(q * q * t.width() * 0.5f); py -= U(14 * sinf((q > 1 ? 1 : q) * 1.6f)); }
                    if (ms > 8000) {                                        // the long way round
                        const float q = (ms - 8000) / 500;
                        if (q < 1) { px = home - (int)((1 - q) * t.width() * 0.55f) - U(12); py = floorY + U(-46 - 6 * sinf(q * 3.14159265f)); }
                        else { const float b = (ms - 8500) / 1000; px = home - U(12 + 20 * (b < 0.8f ? b : 0.8f)); const float yy = -46 - 34 * b + 130 * b * b; py = floorY + U(yy > -3 ? -3 : yy); }
                    }
                }
                const int s = U(3);
                t.fillRect(px - s - kb, py - s - kb, 2 * s + 2 * kb, 2 * s + 2 * kb, key); t.fillRect(px - s, py - s, 2 * s, 2 * s, colorFor(s_recentTypes[i]));
                t.fillRect(px - s + 1, py - s + 1, s, 2, WHITE);            // a label on it
            }
            break;
        case DANCE:
            for (int i = 0; i < 3; i++) {                                    // notes; they stop when he does, and fall
                const bool again = ms > 8600; const float c = again ? ms - 8600 : ms < 3000 ? ms : 3000, a = fmodf(c + i * 520, 1560) / 1560;
                float x = (i == 1 ? -1 : 1) * (27 + 3 * sinf(a * 9)), y = 24 - 26 * a;
                if (!again && ms > 3500) { const float f = (ms - 3500 - i * 160) / 1000; if (f > 0) y += 130 * f * f; if (y > 52) y = 52; if (ms > 8300) continue; }
                const int px = home + U(x), py = floorY + U(y - 55); const uint16_t c2 = i == 1 ? CYAN : VAPOR_PINK;
                t.fillCircle(px, py, U(1.8f), c2); t.fillRect(px + U(1), py - U(7), U(0.8f) + 1, U(7), c2); t.fillRect(px + U(1), py - U(7), U(3.4f), U(1.6f), c2);
            }
            break;
        case STRETCH:
            if (in(ms, 1880, 2250)) for (int sd = -1; sd < 2; sd += 2) for (int i = -1; i < 2; i++) { const int x = cx + sd * U(21), y = floorY - U(66); t.drawWideLine(x + i * U(3), y + U(1), x + i * U(8), y + U(7), 2, WHITE, key); }
            for (int i = 0; i < 6; i++) { const float f = (ms - 1950 - i * 70) / 1000; if (f < 0 || f > 1.1f) continue; t.fillRect(cx + U((i & 1 ? 1 : -1) * (15 + i * 2.4f)), floorY - U(66) + U(4 + 55 * f * f), U(1) + 1, U(1) + 1, WHITE); }   // plaster
            break;
        case NAP: {
            for (int i = 0; i < 4; i++) {                                   // three float off; the fourth has had enough
                const float a = ms - 300 - i * 800; if (a < 0) continue;
                const int sz = (int)(scale * 0.75f * (i + 2) / 2.4f) + 1;
                float x = 15 + i * 1.5f + a / 1000 * 4 + sinf(a / 220) * 1.2f, y = 1 - a / 1000 * 13; int ox = cx - U(s_rig.headX), oy = floorY - U(55);
                if (i < 3) { if (a > 1500) continue; }
                else if (a > 700) {
                    float fall = (a - 1000) / 1000; const float hx0 = 22.3f, hy0 = -8.1f;                   // hangs there first
                    if (fall < 0) { x = hx0 + sinf(ms / 30.0f) * 0.7f; y = hy0; }
                    else if (fall < 0.6f) { const float k = ease(fall, 0, 0.55f); x = mixf(hx0, 0, k); y = hy0 - 9 * sinf(k * 3.14159265f) + 2 * k; }
                    else { const float b = fall - 0.6f; x = -36 * (b < 0.75f ? b : 0.75f); y = -7 - 30 * b + 130 * b * b; if (y > 47) y = 47; }
                    if (ms > 9500) { const float q = (ms - 9500) / 1000; x -= 150 * q; y -= 30 * sinf(q * 3); }
                }
                letter(t, ox + U(x) - 3 * sz, oy + U(y) - 4 * sz, sz, "Z", CYAN, key);
            }
            break; }
        case WINK:
            if (in(ms, 300, 1000)) { const int x = cx - U(18), y = hh + U(1), n = U(2 + 1.5f * hump(ms, 300, 1000)); t.drawFastHLine(x - n, y, 2 * n + 1, WHITE); t.drawFastVLine(x, y - n, 2 * n + 1, WHITE); }
            for (int i = 0; i < 2; i++) if (in(ms, i ? 4580 : 3650, i ? 4800 : 3870)) for (int j = -1; j < 2; j++) t.drawLine(cx + U((i ? 1 : -1) * 16), hh + U(9 + j * 3), cx + U((i ? 1 : -1) * 22), hh + U(9 + j * 7), WHITE);
            break;
        case LEAN:
            for (int i = 0; i < 3; i++) { const float a = ms - (2370 + i * 300); if (in(a, 0, 260)) for (int j = 0; j < 2; j++) t.drawCircle(cx + U(17), hy + U(14), U(3 + a / 45) + j, WHITE); }
            if (ms > 5300 && ms < 10500) {                                  // breath, then what is left of it, on the glass
                const float k = ease(ms, 5300, 6000), base = scale / s_rig.size; int gx = home + (int)(base * 27); if (gx > t.width() - (int)(base * 14)) gx = t.width() - (int)(base * 14); const int gy = floorY - (int)(base * 29);
                const uint16_t fog = rgb565(182, 182, 170);
                const int w = (int)(base * 15 * k), h = (int)(base * 8 * k), cut = ms > 9500 ? (int)((ms - 9500) / 1000 * 2 * w) : 0;
                for (int y = -h; y <= h; y += 2) { const int q = (int)(w * sqrtf(1 - (float)(y * y) / (float)(h * h + 1))); for (int x = -q + (y & 2); x <= q; x += 4) if (x > cut - w) t.drawFastHLine(gx + x, gy + y, 2, fog); }
            }
            break;
        case BUFFER:
            if (in(ms, 1900, 5700)) for (int i = 0; i < 8; i++) { const int lit = ((int)ms / 110 - i) & 7; t.fillCircle(cx + (int)(cosf(i * 0.785f) * U(7)), hy + U(33) + (int)(sinf(i * 0.785f) * U(7)), U(1.3f), blend(BLACK, WHITE, (uint16_t)(255 - lit * 28))); }
            break;
        default: break;
    }
}
}  // namespace Gag
