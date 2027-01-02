// SquachWatch-CYD — LORA SETTINGS. See include/ui_lorasettings.h.
//
// Six cards, and a page behind each that fits the screen: nothing scrolls.
// A card with an ON or an OFF flips; one with more than two answers opens
// them all as buttons, so any of them is one tap away; one that is typed
// opens a page with the letters big. The cards are rebuilt every frame from
// the settings themselves, so there is no copy of any value to fall out of
// step. The Cardputer Zero, which has keys and no touch, keeps the list this
// page used to be (cardputer-zero/src/cm0/ui_lorasettings_list.cpp).
#if (SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))) || SQUACH_LORA_FAKE
#include "ui_lorasettings.h"
#if defined(WIO_TRACKER_L2_PRO)
#include "ui_wifipass.h"
#endif
#include "lora_sniffer.h"
#include "lora_profiles.h"
#include "lora_myname.h"
#include "lora_channels.h"
#include "lora_meshcore.h"
#include "settings.h"
#include "theme.h"
#include "mesh_ui.h"
#include "squachy.h"
#include <Arduino.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

// ---- where we are ------------------------------------------------------------
enum View : uint8_t { V_MAIN, V_RADIO, V_SEND, V_CHATS, V_SCREEN, V_LOOKUPS, V_CHANNELS, V_CHANNEL, V_PICK };
uint8_t  s_view = V_MAIN;
uint8_t  s_door = V_MAIN;     // the page BACK leaves from: opened straight at it
int      s_chScroll = 0;
uint8_t  s_chan = 0;                          // V_CHANNEL: the channelRow open

enum Id : uint8_t {
    NONE = 0,
    RADIO, SEND, CHANNELS, CHATS, SCREEN, LOOKUPS,                 // the front page
    LISTEN, PRESET, CUSTOMFREQ, REGION,
    NAME, SHORTNAME, ANNOUNCE, TX, HOPS,
    MSGSOUND, SAVECHATS, CLEARCHATS, FORGETNAMES,
    LOOK, DETECT, ONSCREEN,
    LK_ALL, LK_CALL, LK_OGN, LK_FEED,
    CH_USE, CH_REMOVE, CH_OPEN,
    PATHHASH,                                                      // MeshCore path hash size (#255)
};
uint8_t  s_pick = NONE;                       // V_PICK: whose answers are up

struct Card {
    Id       id;
    uint8_t  pic;                             // the front page's
    char     label[24], value[24], hint[40];
    uint16_t col;
};
const uint8_t MAX_CARDS = 6;
Card     s_cards[MAX_CARDS];
uint8_t  s_n = 0;

// ---- typing --------------------------------------------------------------------
enum class Edit : uint8_t { NONE, NAME, SHORTNAME, CH_NAME, CH_KEY, CUSTOM };
Edit     s_edit = Edit::NONE;
char     s_buf[81] = { 0 };
uint8_t  s_bufN = 0;
Lora::Proto s_addProto = Lora::Proto::MESHTASTIC;
char     s_addName[24] = { 0 };

// SURE? on the ones that throw something away: the second tap does it.
Id       s_confirm = NONE;
uint32_t s_confirmAt = 0;
const uint32_t CONFIRM_MS = 4000;

char     s_status[48] = { 0 };                // said over the foot of the page for a moment
uint32_t s_statusAt = 0;
uint32_t s_now = 0;
bool     s_resting = false;
int      s_bootRegion = -1;                   // REGION is read at boot: the one this boot runs on

uint16_t dim(uint16_t col, uint16_t t) { return Theme::blend(Theme::BG, col, t); }
uint16_t quiet() { return dim(Theme::WHITE, 150); }
void status(const char* s) { snprintf(s_status, sizeof s_status, "%s", s); s_statusAt = s_now; }
bool confirming(Id id) { return s_confirm == id && s_now - s_confirmAt < CONFIRM_MS; }
bool sure(Id id) {
    if (confirming(id)) { s_confirm = NONE; return true; }
    s_confirm = id; s_confirmAt = s_now;
    return false;
}

// Text in whatever font is on, cut to fit.
void put(TFT_eSPI& t, int x, int y, const char* s, uint16_t col, int maxW) {
    char b[64];
    snprintf(b, sizeof b, "%s", s);
    for (size_t n = strlen(b); n && t.textWidth(b) > maxW; ) b[--n] = '\0';
    t.setTextColor(col); t.setCursor(x, y); t.print(b);
}

// ---- the cards -------------------------------------------------------------------
Card& add(Id id, const char* label, uint8_t pic = Theme::BI_NONE) {
    Card& c = s_cards[s_n < MAX_CARDS ? s_n++ : MAX_CARDS - 1];
    memset(&c, 0, sizeof c);
    c.id = id; c.pic = pic; c.col = Theme::CYAN;
    snprintf(c.label, sizeof c.label, "%s", label);
    return c;
}
#define SAY(field, ...) snprintf(field, sizeof field, __VA_ARGS__)
void onOff(Card& c, bool on, const char* yes, const char* no) {
    SAY(c.value, "%s", on ? "ON" : "OFF");
    SAY(c.hint, "%s", on ? yes : no);
}
void radioWords(const Lora::Profile& p, char* out, size_t cap) {
    char mhz[12], bw[8];
    Lora::formatMHz(p.freqHz, mhz, sizeof mhz);
    Lora::formatBw(p.bwKhz10, bw, sizeof bw);
    snprintf(out, cap, "%s MHz SF%u %s", mhz, (unsigned)p.sf, bw);
}
const char* presetName(const Lora::Profile& p) { return strncmp(p.name, "MT ", 3) == 0 ? p.name + 3 : p.name; }
const char* const REGIONS[] = { "AUTO", "EUROPE", "AMERICAS", "AUSTRALIA", "TAIWAN" };
const char* regionWord(uint8_t g) { return REGIONS[g < 5 ? g : 0]; }

void build() {
    s_n = 0;
    switch (s_view) {
    case V_MAIN: {
        Card& r = add(RADIO, "RADIO", Theme::BI_SCAN);
        SAY(r.value, "%s", Settings::loraListenName());
        Card& s = add(SEND, "SENDING", Theme::BI_SEND);
        s.col = Theme::GREEN;
        SAY(s.value, "%s", Settings::loraTxDbm() ? Settings::loraTxName() : "OFF");
        Card& c = add(CHANNELS, "CHANNELS", Theme::BI_LOCK);
        c.col = Theme::PINK;
        uint8_t mcU, mcM, mtU, mtM;
        Lora::channelCapacity(mcU, mcM, mtU, mtM);
        SAY(c.value, mcU + mtU ? "%u OF YOURS" : "BUILT IN", (unsigned)(mcU + mtU));
        Card& h = add(CHATS, "CHATS", Theme::BI_BUBBLE);
        h.col = Theme::VAPOR_YELLOW;
        SAY(h.value, "%u SAVED", (unsigned)Lora::msgCount());
        Card& k = add(SCREEN, "SCREEN", Theme::BI_MODE);
        k.col = Theme::PURPLE;
        SAY(k.value, "%s", Settings::loraLookName());
        Card& o = add(LOOKUPS, "LOOKUPS", Theme::BI_WIFI);
        o.col = Theme::VAPOR_BLUE;
        SAY(o.value, "%s", Settings::loraLookups() ? "ON" : "OFF");
        break;
    }
    case V_RADIO: {
        Card& l = add(LISTEN, "LISTEN TO");
        SAY(l.value, "%s", Settings::loraListenName());
        SAY(l.hint, "%s", Settings::loraListen() == 4 ? "OPERATORS, NO CHATS" : "WHAT THE RADIO HEARS");
        const int16_t i = Lora::meshPresetFind(Lora::Proto::MESHTASTIC, Settings::loraMtPreset());
        Card& p = add(PRESET, "PRESET");
        if (i >= 0) {
            SAY(p.value, "%s", presetName(Lora::profile((uint8_t)i)));
            if (Lora::customRow(Lora::Proto::MESHTASTIC) >= 0) SAY(p.hint, "ON YOUR OWN FREQUENCY");
            else radioWords(Lora::profile((uint8_t)i), p.hint, sizeof p.hint);
        } else { SAY(p.value, "NONE"); SAY(p.hint, "NO MESHTASTIC HERE"); }
        Card& g = add(REGION, "REGION");
        const uint8_t rg = Settings::loraRegion();
        SAY(g.value, "%s", regionWord(rg));
        if (s_bootRegion >= 0 && rg != (uint8_t)s_bootRegion) { SAY(g.hint, "RESTART TO APPLY"); g.col = Theme::AMBER; }
        else SAY(g.hint, "NOW ON %s", Lora::regionName());
        // A frequency of the user's own (Meshtastic's "override frequency", a
        // MeshCore group's own radio settings): both meshes move to it.
        Card& c = add(CUSTOMFREQ, "OWN FREQUENCY");
        const int16_t mt = Lora::customRow(Lora::Proto::MESHTASTIC), mc = Lora::customRow(Lora::Proto::MESHCORE);
        if (mt >= 0 || mc >= 0) {
            const Lora::Profile& q = Lora::profile((uint8_t)(mt >= 0 ? mt : mc));
            char mhz[12];
            Lora::formatMHz(q.freqHz, mhz, sizeof mhz);
            SAY(c.value, "%s MHz", mhz); c.col = Theme::AMBER;
            SAY(c.hint, mt >= 0 && mc >= 0 ? "BOTH NETWORKS ARE ON IT" : "ONE NETWORK IS ON IT");
        } else if (Settings::loraCustom()[0]) { SAY(c.value, "NOT USED"); c.col = Theme::AMBER; SAY(c.hint, "NOT IN %s", Lora::regionName()); }
        else { SAY(c.value, "NONE"); SAY(c.hint, "TAP TO TYPE ONE"); }
        break;
    }
    case V_SEND: {
        Card& x = add(TX, "POWER");
        SAY(x.value, "%s", Settings::loraTxName());
        if (!Settings::loraTxDbm()) { SAY(x.hint, "NOTHING IS SENT"); x.col = Theme::AMBER; }
        else if (Lora::region() == Lora::REGION_EU && Settings::loraTxDbm() > 14) SAY(x.hint, "EU: UNDER 10%% OF TIME");
        else SAY(x.hint, "%s", Settings::loraTxDbm() >= 20 ? "REACHES FAR" : "SAVES BATTERY");
        Card& h = add(HOPS, "HOPS");
        SAY(h.value, "%u", (unsigned)Settings::loraHops());
        SAY(h.hint, Settings::loraHops() == 3 ? "TIMES IT IS PASSED ON" : "3 IS THE USUAL");
        Card& n = add(NAME, "YOUR NAME");
        SAY(n.value, "%s", uiLoraMyName());
        SAY(n.hint, Settings::loraName()[0] ? "ON BOTH NETWORKS" : "TAP TO TYPE YOUR OWN");
        Card& s = add(SHORTNAME, "SHORT NAME");
        char sn[8];
        Lora::MyName::shortName(Settings::loraShortName(), uiLoraMyName(), sn, sizeof sn);
        SAY(s.value, "%s", sn);
        SAY(s.hint, "SHOWN ON MESHTASTIC");
        onOff(add(ANNOUNCE, "SAY YOUR NAME"), Settings::loraAnnounce(), "MESHTASTIC SEES IT", "MESHTASTIC SEES NUMBERS");
        {   // How many bytes of its key each MeshCore repeater adds to a
            // flood this board starts (#255). A tap steps 1, 2, 3.
            Card& ph = add(PATHHASH, "PATH HASH");
            SAY(ph.value, "%u BYTE%s", (unsigned)Settings::loraPathHash(), Settings::loraPathHash() == 1 ? "" : "S");
            if (Settings::loraPathHash() == 1) SAY(ph.hint, "MESHCORE: THE USUAL");
            else { SAY(ph.hint, "NEEDS NEWER REPEATERS"); ph.col = Theme::AMBER; }
        }
        break;
    }
    case V_CHATS: {
        onOff(add(MSGSOUND, "MESSAGE SOUND"), Settings::loraMsgSound(), "A DING FOR A NEW ONE", "NEW ONES ARE SILENT");
        if (Lora::chatsSaveSupported())
            onOff(add(SAVECHATS, "KEEP CHATS"), Settings::loraSaveChats(), "KEPT THROUGH A RESTART", "GONE AT A RESTART");
        Card& c = add(CLEARCHATS, "CLEAR CHATS");
        const bool cc = confirming(CLEARCHATS);
        SAY(c.value, cc ? "SURE? TAP AGAIN" : Lora::msgCount() == 1 ? "%u MESSAGE" : "%u MESSAGES", (unsigned)Lora::msgCount());
        c.col = cc ? Theme::RED : Theme::PINK;
        SAY(c.hint, "ERASES EVERY ONE");
        Card& f = add(FORGETNAMES, "FORGET NAMES");
        const bool cf = confirming(FORGETNAMES);
        SAY(f.value, cf ? "SURE? TAP AGAIN" : "ALL OF THEM");
        f.col = cf ? Theme::RED : Theme::PINK;
        SAY(f.hint, "NAMES LEARNED SO FAR");
        break;
    }
    case V_SCREEN: {
        static const char* const H[4] = { "EVERY EFFECT ON", "THE SAME, NO SPARKLE", "A LIST, NO RADAR", "MOSTLY CHAT" };
        Card& k = add(LOOK, "LOOK");
        SAY(k.value, "%s", Settings::loraLookName());
        SAY(k.hint, "%s", H[Settings::loraLook() & 3]);
        onOff(add(ONSCREEN, "ALERTS HERE"), Settings::loraAlerts(), "THEY POP UP OVER CHATS", "STILL LOGGED + COUNTED");
        Card& d = add(DETECT, "DETECTIONS");
        const uint8_t v = Settings::loraDetect();
        SAY(d.value, "%s", v == 1 ? "OFF ON THIS PAGE" : v ? "OFF" : "ON ");     // "ON " and not a switch: it has three answers
        d.col = v == 0 ? Theme::GREEN : v == 1 ? Theme::AMBER : Theme::RED;
        // What the radios are doing now, not what the setting wishes.
        SAY(d.hint, "%s", s_resting ? "WIFI + BT RESTING" : v ? "WAITING, RADIO IS BUSY" : "WIFI + BLUETOOTH ON");
        break;
    }
    case V_LOOKUPS:
        onOff(add(LK_ALL, "ONLINE LOOKUPS"), Settings::loraLookups(), "ASKS WHO A NODE IS", "NOTHING IS ASKED");
        if (Settings::loraLookups()) {
            onOff(add(LK_CALL, "HAM CALLSIGNS"), Settings::loraLookupCall(), "HAMRIG.COM", "NOT ASKED");
            onOff(add(LK_OGN, "AIRCRAFT"), Settings::loraLookupOgn(), "OPEN GLIDER NETWORK", "NOT ASKED");
            onOff(add(LK_FEED, "MESHCORE NAMES"), Settings::loraLookupFeed(), "FROM ITS ONLINE MAP", "NOT ASKED");
        }
        break;
    case V_CHANNEL: {
        Lora::ChannelRow c;
        if (!Lora::channelRow(s_chan, c)) { s_view = V_CHANNELS; break; }
        Lora::Proto rp; uint8_t ri = 0;
        const bool mine = Lora::channelRowKey(s_chan, rp, ri) && ri == Lora::Chan::txPick(rp);
        Card& u = add(CH_USE, "SEND ON THIS");
        SAY(u.value, "%s", mine ? "YES" : "NO");
        SAY(u.hint, mine ? "YOUR MESSAGES GO HERE" : "TAP TO SEND HERE");
        if (!c.builtIn) {
            Card& r = add(CH_REMOVE, "REMOVE");
            const bool cf = confirming(CH_REMOVE);
            SAY(r.value, cf ? "SURE? TAP AGAIN" : "THIS CHANNEL");
            r.col = cf ? Theme::RED : Theme::PINK;
            SAY(r.hint, "ITS KEY GOES TOO");
        }
        break;
    }
    default: break;
    }
}

// ---- where things go ----------------------------------------------------------------
// The fewer the cards, the taller: a page of four has room for bigger ones.
MeshUi::Rect cardRect(uint8_t i) {
    const int top = MeshUi::headH() + 4, rows = (s_n + 1) / 2, h = rows > 2 ? 56 : 72;
    return { (int16_t)(4 + (i & 1) * 157), (int16_t)(top + (i >> 1) * h), (int16_t)(s_n == 1 ? 312 : 155), (int16_t)(h - 3) };
}

// The open MeshCore channels people really use: the name is the key, so a tap
// is all one takes. From the guides of the Boston, Puget Sound, Chicago,
// Cascadia and Bay Area meshes (read 2026-12-30) and the list in
// lora_channels.cpp. Not on by themselves: robots and wardrivers would bury
// the people on Public.
const char* const OPEN_MC[][2] = {
    { "#test", "TRY YOUR RADIO" }, { "#bot", "ROBOTS ANSWER" },  { "#wardriving", "COVERAGE MAPS" },
    { "#emergency", "REAL ONES ONLY" }, { "#weather", "ALERTS" }, { "#hamradio", "OPERATORS" },
    { "#chat", "SMALL TALK" },     { "#ping", "WHO HEARS ME" },  { "#testing", "MORE TESTS" },
    { "#earthquake", "WEST COAST" }, { "#fire", "WEST COAST" },
};
const uint8_t OPEN_N = (uint8_t)(sizeof OPEN_MC / sizeof OPEN_MC[0]);
int openRow(uint8_t i) {                        // its row in the list, or -1
    Lora::ChannelRow c;
    for (uint8_t r = 0; r < Lora::channelRowCount(); r++)
        if (Lora::channelRow(r, c) && c.proto == Lora::Proto::MESHCORE && !strcmp(c.name, OPEN_MC[i][0])) return r;
    return -1;
}

// The answers to the one being picked.
struct Choice { char label[18], sub[18]; bool now; };
uint8_t choices(Choice* c, uint8_t cap) {
    uint8_t n = 0;
    auto one = [&](const char* label, const char* sub, bool now) {
        if (n >= cap) return;
        SAY(c[n].label, "%s", label); SAY(c[n].sub, "%s", sub); c[n].now = now; n++;
    };
    switch (s_pick) {
        case LISTEN: {
            const uint8_t v = Settings::loraListen();
            one("BOTH", "MESHTASTIC + MC", v == 3); one("MESHTASTIC", "ONLY", v == 1); one("MESHCORE", "ONLY", v == 2);
            one("LORAWAN", "OPERATORS", v == 4); one("OFF", "RADIO ASLEEP", v == 0);
            break;
        }
        case PRESET: {
            uint8_t rows[24];
            const uint8_t k = Lora::meshPresetRows(Lora::Proto::MESHTASTIC, rows, 24);
            const int16_t cur = Lora::meshPresetFind(Lora::Proto::MESHTASTIC, Settings::loraMtPreset());
            for (uint8_t i = 0; i < k; i++) {
                const Lora::Profile& p = Lora::profile(rows[i]);
                char bw[8], sub[18];
                Lora::formatBw(p.bwKhz10, bw, sizeof bw);
                snprintf(sub, sizeof sub, "SF%u  %s", (unsigned)p.sf, bw);
                one(presetName(p), sub, rows[i] == cur);
            }
            break;
        }
        case REGION:
            for (uint8_t i = 0; i < 5; i++) {
                static const char* const S[5] = { "BY TIME ZONE", "868 MHz", "915 MHz", "915 MHz, + NZ", "920 MHz" };
                one(regionWord(i), S[i], Settings::loraRegion() == i);
            }
            break;
        case TX: {
            const uint8_t v = Settings::loraTxDbm();
            one("OFF", "LISTEN ONLY", v == 0); one("10 dBm", "LOW", v == 10); one("20 dBm", "HIGH", v == 14 || v == 20); one("22 dBm", "FULL", v == 22);
            break;
        }
        case HOPS:
            for (uint8_t i = 1; i <= 7; i++) { char b[4]; snprintf(b, sizeof b, "%u", (unsigned)i); one(b, i == 3 ? "THE USUAL" : i == 1 ? "NEARBY" : i == 7 ? "THE MOST" : "", Settings::loraHops() == i); }
            break;
        case LOOK:
            one("FANCY", "EVERY EFFECT", Settings::loraLook() == 0); one("CALM", "NO SPARKLE", Settings::loraLook() == 1);
            one("PLAIN", "NO RADAR", Settings::loraLook() == 2); one("CHATS", "MOSTLY CHAT", Settings::loraLook() == 3);
            break;
        case DETECT:
            one("ON", "ALWAYS LOOKING", Settings::loraDetect() == 0); one("OFF HERE", "ON THESE PAGES", Settings::loraDetect() == 1);
            one("OFF", "EVERYWHERE", Settings::loraDetect() == 2);
            break;
        case CH_OPEN:
            for (uint8_t i = 0; i < OPEN_N; i++) one(OPEN_MC[i][0], OPEN_MC[i][1], openRow(i) >= 0);
            one("TYPE ONE", "ANY OTHER", false);
            break;
        default: break;
    }
    return n;
}
MeshUi::Rect choiceRect(uint8_t i, uint8_t n) {
    const int cols = n > 6 ? 3 : 2, rows = (n + cols - 1) / cols, top = MeshUi::headH() + 4;
    int h = 168 / rows; if (h > 56) h = 56;
    const int w = 314 / cols;
    return { (int16_t)(4 + (i % cols) * w), (int16_t)(top + (i / cols) * h), (int16_t)(w - 2), (int16_t)(h - 3) };
}

// The channels: every one a row, the network's color on its picture.
MeshUi::List chanList(TFT_eSPI& t) { return MeshUi::list(t, Lora::channelRowCount(), s_chScroll, true); }
MeshUi::List s_list;                          // as last drawn, for the finger

const char* titleOf(uint8_t v) {
    switch (v) {
        case V_RADIO: return "RADIO"; case V_SEND: return "SENDING"; case V_CHATS: return "CHATS"; case V_SCREEN: return "SCREEN";
        case V_LOOKUPS: return "LOOKUPS"; case V_CHANNELS: return "CHANNELS"; default: return "LORA SETTINGS";
    }
}
const char* pickTitle() {
    switch (s_pick) {
        case LISTEN: return "LISTEN TO"; case PRESET: return "PRESET"; case REGION: return "REGION"; case TX: return "POWER";
        case HOPS: return "HOPS"; case LOOK: return "LOOK"; case CH_OPEN: return "OPEN CHANNELS"; default: return "DETECTIONS";
    }
}

// ---- drawing ------------------------------------------------------------------------
void drawCard(TFT_eSPI& t, const MeshUi::Rect& r, const Card& c) {
    const bool on = !strcmp(c.value, "ON"), off = !strcmp(c.value, "OFF") && c.id >= LISTEN && c.id != TX;
    const uint16_t fill = on ? Theme::blend(MeshUi::face(), Theme::CYAN, 40) : MeshUi::face();
    t.fillRoundRect(r.x, r.y, r.w, r.h, 6, fill);
    int x = r.x + 9;
    if (c.pic != Theme::BI_NONE) { Theme::picture(t, c.pic, x - 1, r.y + (r.h - 30) / 2, 2, c.col); x += 39; }
    const int room = r.x + r.w - 6 - x;
    MeshUi::textOn(t, 17);
    const int fh = t.fontHeight(), two = (c.hint[0] ? 0 : 6) + (r.h > 60 ? 6 : 0);
    put(t, x, r.y + 3 + two, c.label, Theme::WHITE, room);
    if (on || off) {                                   // the little switch
        const int y = r.y + 4 + two + fh, w = 28;
        t.fillRoundRect(x, y, w, 13, 6, on ? Theme::CYAN : dim(Theme::WHITE, 60));
        t.fillCircle(on ? x + w - 7 : x + 6, y + 6, 4, on ? Theme::BG : dim(Theme::WHITE, 170));
        put(t, x + w + 6, y - (fh > 8 ? 1 : -3), c.value, on ? Theme::CYAN : quiet(), room - w - 6);
    } else put(t, x, r.y + 3 + two + fh, c.value, c.col, room);
    t.setTextFont(1); t.setTextSize(1);
    if (c.hint[0]) put(t, x, r.y + r.h - (r.h > 60 ? 16 : 12), c.hint, quiet(), room);
}

void foot(TFT_eSPI& t, uint8_t n, const char* a, const char* b = nullptr, const char* c = nullptr, const char* d = nullptr) {
    const char* const L[4] = { a, b, c, d };
    for (uint8_t i = 0; i < n; i++) MeshUi::button(t, MeshUi::bar(t, i, n), L[i]);
}
bool chanPages(const MeshUi::List& l) { return l.n > l.fit; }

void drawEdit(TFT_eSPI& t) {
    const char *title, *hint;
    uint16_t acc = Theme::CYAN;
    switch (s_edit) {
        case Edit::NAME:      title = "YOUR NAME";     hint = "Leave it empty for the one your board already has."; break;
        case Edit::SHORTNAME: title = "SHORT NAME";    hint = "Up to four letters. Empty makes one from your name."; break;
        case Edit::CUSTOM:    title = "OWN FREQUENCY"; hint = "In MHz, like 915.0. You can add BW, SF and CR after it. Empty turns it off."; break;
        case Edit::CH_NAME:   title = "NEW CHANNEL";   hint = s_addProto == Lora::Proto::MESHCORE ? "Its name. One that starts with # needs no key." : "Its name, just as the others spell it."; break;
        default:              title = s_addName;       hint = s_addProto == Lora::Proto::MESHCORE ? "Its key in hex. Leave it empty for a # channel." : "Its key, as Meshtastic shows it."; break;
    }
    if (s_edit == Edit::CH_NAME || s_edit == Edit::CH_KEY) acc = s_addProto == Lora::Proto::MESHCORE ? Theme::PINK : Theme::CYAN;
    MeshUi::header(t, title, s_edit == Edit::CH_NAME ? (s_addProto == Lora::Proto::MESHCORE ? "MESHCORE" : "MESHTASTIC") : nullptr, Theme::BI_TYPE);
    t.fillRoundRect(4, 40, 312, 44, 8, MeshUi::face());
    t.drawRoundRect(4, 40, 312, 44, 8, acc);
    char line[84];
    SAY(line, "%s%s", s_buf, (s_now / 450) % 2 ? "_" : " ");
    t.setTextFont(1); t.setTextSize(t.textWidth(line) > 144 ? 1 : 2);
    const char* p = line;
    while (*p && t.textWidth(p) > 296) p++;           // the tail shows while typing
    t.setTextColor(Theme::WHITE); t.setCursor(14, 62 - t.fontHeight() / 2); t.print(p);
    MeshUi::textOn(t);
    MeshUi::words(t, 160, 100, 296, s_status[0] && s_now - s_statusAt < 2500 ? s_status : hint,
                  s_status[0] && s_now - s_statusAt < 2500 ? Theme::VAPOR_YELLOW : Theme::WHITE, 4);
    foot(t, 2, "CANCEL", "SAVE");
}

void draw(TFT_eSPI& t) {
    if (s_edit != Edit::NONE) { drawEdit(t); return; }
    if (s_view == V_PICK) {
        MeshUi::header(t, pickTitle(), s_pick == PRESET ? "MESHTASTIC'S OWN" : s_pick == CH_OPEN ? "MESHCORE" : nullptr);
        Choice c[12];
        const uint8_t n = choices(c, 12);
        for (uint8_t i = 0; i < n; i++) {
            const MeshUi::Rect r = choiceRect(i, n);
            const uint16_t fill = c[i].now ? Theme::CYAN : MeshUi::face();
            t.fillRoundRect(r.x, r.y, r.w, r.h, 6, fill);
            MeshUi::textOn(t, 17);
            const int fh = t.fontHeight(), all = fh + (c[i].sub[0] ? 11 : 0), y = r.y + (r.h - all) / 2;
            put(t, r.x + (r.w - t.textWidth(c[i].label)) / 2, y, c[i].label, c[i].now ? Theme::labelOn(fill) : Theme::WHITE, r.w - 4);
            t.setTextFont(1); t.setTextSize(1);
            put(t, r.x + (r.w - t.textWidth(c[i].sub)) / 2, y + fh + 2, c[i].sub, c[i].now ? Theme::labelOn(fill) : quiet(), r.w - 4);
        }
        foot(t, 1, "BACK");
        return;
    }
    if (s_view == V_CHANNELS) {
        char sub[32], nm[24];
        Lora::Chan::txName(Lora::Proto::MESHTASTIC, Lora::Chan::txPick(Lora::Proto::MESHTASTIC), nm, sizeof nm);
        SAY(sub, "%u IN ALL", (unsigned)Lora::channelRowCount());
        MeshUi::header(t, "CHANNELS", sub, Theme::BI_LOCK);
        s_list = chanList(t);
        for (int i = s_list.first; i < s_list.n && i < s_list.first + s_list.fit; i++) {
            Lora::ChannelRow c;
            if (!Lora::channelRow((uint8_t)i, c)) continue;
            const MeshUi::Rect r = MeshUi::rowOf(s_list, i);
            const bool mc = c.proto == Lora::Proto::MESHCORE;
            char k[24], line[48];
            Lora::channelKeyPreview((uint8_t)i, k, sizeof k);
            SAY(line, "%s, %s", mc ? "MESHCORE" : "MESHTASTIC", c.builtIn ? "BUILT IN" : c.enabled ? "YOURS" : "MUTED");
            Lora::Proto rp; uint8_t ri = 0;
            const bool here = Lora::channelRowKey((uint8_t)i, rp, ri) && ri == Lora::Chan::txPick(rp);
            MeshUi::card(t, r, c.name, line, mc ? Theme::PINK : Theme::CYAN, Theme::BI_BUBBLE, mc ? Theme::PINK : Theme::CYAN, false, here ? 62 : 0);
            if (here) MeshUi::tag(t, r.x + r.w - 8, r.y + r.h / 2, "SENDS", Theme::VAPOR_YELLOW);
        }
        MeshUi::scrollbar(t, s_list);
        if (chanPages(s_list)) foot(t, 4, "BACK", "+ MT", "+ MC", "MORE"); else foot(t, 3, "BACK", "+ MESHTASTIC", "+ MESHCORE");
        return;
    }
    if (s_view == V_CHANNEL) {
        Lora::ChannelRow c;
        if (Lora::channelRow(s_chan, c)) MeshUi::header(t, c.name, c.proto == Lora::Proto::MESHCORE ? "MESHCORE" : "MESHTASTIC", Theme::BI_LOCK);
    } else MeshUi::header(t, titleOf(s_view), s_view == V_MAIN ? Lora::regionName() : nullptr);
    for (uint8_t i = 0; i < s_n; i++) drawCard(t, cardRect(i), s_cards[i]);
    foot(t, 1, "BACK");
}

// ---- doing -------------------------------------------------------------------------
void startEdit(Edit e, const char* initial) {
    s_edit = e;
    s_status[0] = '\0';
    SAY(s_buf, "%s", initial ? initial : "");
    s_bufN = (uint8_t)strlen(s_buf);
}
void cancelEdit() { s_edit = Edit::NONE; s_bufN = 0; memset(s_buf, 0, sizeof s_buf); }

uint8_t editMax() {
    switch (s_edit) {
        case Edit::NAME:      return (uint8_t)Lora::MyName::NAME_LEN;
        case Edit::SHORTNAME: return (uint8_t)Lora::MyName::SHORT_LEN;
        case Edit::CH_NAME:   return 23;
        case Edit::CUSTOM:    return 31;
        default:              return 80;
    }
}
// Spaces end a name on the console (LORA CHAN MT <name> <key>), so they are
// not part of one here either.
void noSpaces() {
    size_t w = 0;
    for (size_t r = 0; s_buf[r]; r++) if (s_buf[r] != ' ') s_buf[w++] = s_buf[r];
    s_buf[w] = '\0';
}

void commitEdit() {
    switch (s_edit) {
        case Edit::NAME:
            Settings::setLoraName(s_buf);
            Lora::identityChanged();                      // the next text says it first
            status(Settings::loraName()[0] ? "NAME SAVED" : "BACK TO THE USUAL NAME");
            cancelEdit();
            break;
        case Edit::SHORTNAME:
            Settings::setLoraShortName(s_buf);
            Lora::identityChanged();
            status("SHORT NAME SAVED");
            cancelEdit();
            break;
        case Edit::CUSTOM: {
            Lora::Custom c;
            char why[40];
            if (!Lora::parseCustom(s_buf, c, why, sizeof why)) { status(why); return; }   // the line stays to fix
            Settings::setLoraCustom(c.freqHz ? s_buf : "");
            // Re-tuned now, and the mesh it moved to hears the name first.
            Lora::applyListen(Settings::loraListen());
            Lora::identityChanged();
            status(c.freqHz ? "BOTH NETWORKS MOVED TO IT" : "BACK TO THE USUAL PLACE");
            cancelEdit();
            break;
        }
        case Edit::CH_NAME:
            noSpaces();
            if (!s_buf[0]) { status("A CHANNEL NEEDS A NAME"); return; }
            SAY(s_addName, "%s", s_buf);
            startEdit(Edit::CH_KEY, "");
            break;
        case Edit::CH_KEY: {
            noSpaces();
            char msg[40], line[48];
            const bool ok = Lora::channelAdd(s_addProto, s_addName, s_buf, msg, sizeof msg);
            memset(s_buf, 0, sizeof s_buf);               // wiped either way: the key is not kept here
            s_bufN = 0;
            if (ok) cancelEdit();
            SAY(line, "%s: %s", s_addName, msg);
            status(line);
            break;
        }
        default: break;
    }
}

// Stepped round to, the way the chats' own button does it: a channel that
// cannot be sent on is passed over.
bool sendOn(uint8_t row) {
    Lora::Proto p; uint8_t want = 0;
    if (!Lora::channelRowKey(row, p, want)) return false;
    const uint8_t was = Lora::Chan::txPick(p);
    for (int k = 0; k < 64 && Lora::Chan::txPick(p) != want; k++) if (Lora::Chan::txStep(p) == was) break;
    return Lora::Chan::txPick(p) == want;
}

// A setting that can only be stepped, stepped until it says `want`.
template <class Get, class Step> void stepTo(Get get, Step step, uint8_t want) { for (int k = 0; k < 8 && get() != want; k++) step(); }

void choose(uint8_t i) {
    switch (s_pick) {
        case LISTEN: {
            static const uint8_t V[5] = { 3, 1, 2, 4, 0 };
            Settings::setLoraListen(V[i < 5 ? i : 0]);
            Lora::applyListen(Settings::loraListen());
            break;
        }
        case PRESET: {
            uint8_t rows[24];
            if (i >= Lora::meshPresetRows(Lora::Proto::MESHTASTIC, rows, 24)) return;
            Settings::setLoraMtPreset(presetName(Lora::profile(rows[i])));
            // Re-tuned now, and the new mesh hears the name before the first text.
            Lora::applyListen(Settings::loraListen());
            Lora::identityChanged();
            break;
        }
        case REGION: Settings::setLoraRegion(i); break;
        case TX: {
            static const uint8_t V[4] = { 0, 10, 20, 22 };
            const uint8_t want = V[i & 3];
            for (int k = 0; k < 5; k++) {                 // Europe's L2 Pro says 14 for 20 and up
                const uint8_t v = Settings::loraTxDbm();
                if (v == want || (v == 14 && want >= 20)) break;
                Settings::cycleLoraTx();
            }
            break;
        }
        case HOPS:   stepTo(Settings::loraHops, Settings::cycleLoraHops, (uint8_t)(i + 1)); break;
        case LOOK:   stepTo(Settings::loraLook, Settings::cycleLoraLook, i); break;
        case DETECT: stepTo(Settings::loraDetect, Settings::cycleLoraDetect, i); break;
        case CH_OPEN: {
            if (i >= OPEN_N) {
                s_addProto = Lora::Proto::MESHCORE;
                s_addName[0] = '\0';
                startEdit(Edit::CH_NAME, "");
                break;
            }
            const int row = openRow(i);
            char msg[40], line[48];
            if (row >= 0) SAY(msg, "%s", Lora::channelDropRow((uint8_t)row) ? "OFF AGAIN" : "NOT REMOVED");
            else if (Lora::channelAdd(Lora::Proto::MESHCORE, OPEN_MC[i][0], "", msg, sizeof msg)) {
                // Come here from the chats' channel button, it is the one wanted.
                const int at = s_door == V_PICK ? openRow(i) : -1;
                SAY(msg, "%s", at >= 0 && sendOn((uint8_t)at) ? "ON, AND YOU SEND THERE" : "ON");
            }
            SAY(line, "%s: %s", OPEN_MC[i][0], msg);
            status(line);
            break;
        }
        default: break;
    }
}
uint8_t pickFrom() { return s_pick == CH_OPEN ? V_CHANNELS : s_pick == TX || s_pick == HOPS ? V_SEND : s_pick == LOOK || s_pick == DETECT ? V_SCREEN : V_RADIO; }

void tapCard(const Card& c) {
    if (c.id != s_confirm) s_confirm = NONE;
    switch (c.id) {
        case RADIO:    s_view = V_RADIO; break;
        case SEND:     s_view = V_SEND; break;
        case CHANNELS: s_view = V_CHANNELS; s_chScroll = 0; break;
        case CHATS:    s_view = V_CHATS; break;
        case SCREEN:   s_view = V_SCREEN; break;
        case LOOKUPS:  s_view = V_LOOKUPS; break;
        case LISTEN: case PRESET: case REGION: case TX: case HOPS: case LOOK: case DETECT:
            s_pick = c.id; s_view = V_PICK; break;
        case CUSTOMFREQ: startEdit(Edit::CUSTOM, Settings::loraCustom()); break;
        case NAME:       startEdit(Edit::NAME, Settings::loraName()); break;
        case SHORTNAME:  startEdit(Edit::SHORTNAME, Settings::loraShortName()); break;
        case ANNOUNCE:
            Settings::toggleLoraAnnounce();
            if (Settings::loraAnnounce()) Lora::identityChanged();
            break;
        case MSGSOUND: Settings::toggleLoraMsgSound(); break;
        case PATHHASH: Settings::cycleLoraPathHash(); MeshCore::setFloodHashSize(Settings::loraPathHash()); break;
        case SAVECHATS:
            Settings::toggleLoraSaveChats();
            Lora::saveChatsChanged();
            break;
        case CLEARCHATS:  if (sure(CLEARCHATS))  { Lora::clearChats();  status("CHATS CLEARED"); } break;
        case FORGETNAMES: if (sure(FORGETNAMES)) { Lora::forgetNames(); status("NAMES FORGOTTEN"); } break;
        case ONSCREEN: Settings::toggleLoraAlerts(); break;
        case LK_ALL:   Settings::toggleLoraLookups(); break;
        case LK_CALL:  Settings::toggleLoraLookupCall(); break;
        case LK_OGN:   Settings::toggleLoraLookupOgn(); break;
        case LK_FEED:  Settings::toggleLoraLookupFeed(); break;
        case CH_USE: status(sendOn(s_chan) ? "SENDS ON THIS ONE NOW" : "THIS ONE CAN ONLY BE HEARD"); break;
        case CH_REMOVE:
            if (sure(CH_REMOVE)) {
                status(Lora::channelDropRow(s_chan) ? "CHANNEL REMOVED" : "NOT REMOVED");
                s_view = V_CHANNELS;
            }
            break;
        default: break;
    }
}

LoraSetHit goBack() {
    s_confirm = NONE;
    if (s_edit != Edit::NONE) { cancelEdit(); return LoraSetHit::NONE; }
    if (s_view == V_MAIN || (s_view == s_door && (s_view != V_PICK || s_pick == CH_OPEN))) return LoraSetHit::BACK;
    s_view = s_view == V_PICK ? pickFrom() : s_view == V_CHANNEL ? V_CHANNELS : V_MAIN;
    return LoraSetHit::NONE;
}

}  // namespace

// ---- the API -------------------------------------------------------------------------
void uiLoraSettingsNextPreset() {
    uint8_t rows[24];
    const uint8_t n = Lora::meshPresetRows(Lora::Proto::MESHTASTIC, rows, 24);
    if (!n) return;
    const int16_t cur = Lora::meshPresetFind(Lora::Proto::MESHTASTIC, Settings::loraMtPreset());
    uint8_t k = 0;
    for (uint8_t i = 0; i < n; i++) if (rows[i] == cur) { k = (uint8_t)((i + 1) % n); break; }
    s_pick = PRESET;
    choose(k);
}

const char* uiLoraMyName() {
    return Lora::MyName::longName(Settings::loraName(), Squachy::nickname());
}

void uiLoraSettingsInit(TFT_eSPI& t, bool fresh) {
    if (s_bootRegion < 0) s_bootRegion = Settings::loraRegion();
    if (fresh) { s_view = s_door = V_MAIN; s_chScroll = 0; }
    cancelEdit();
    s_confirm = NONE;
    s_status[0] = '\0';
#if SQUACH_LORA_FAKE
    // The picture renderer opens a page by its number: a view, 20 and up the
    // answers to one setting, 50 and up a line being typed.
    if (const char* e = getenv("SQUACHSIM_LORASET")) {
        static const uint8_t P[8] = { LISTEN, PRESET, REGION, TX, HOPS, LOOK, DETECT, CH_OPEN };
        const int v = atoi(e);
        if (v >= 50) startEdit(v == 50 ? Edit::NAME : Edit::CH_NAME, v == 50 ? "SQUACHY" : "campfire");
        else if (v >= 20) { s_pick = P[(v - 20) % 8]; s_view = V_PICK; }
        else s_view = (uint8_t)v;
    }
#endif
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiLoraSettingsOpenAt(LoraSetDoor d, uint32_t now) {
    s_now = now;
    if (d == LoraSetDoor::OPEN_MESHCORE) s_pick = CH_OPEN;
    s_view = s_door = d == LoraSetDoor::SENDING ? V_SEND : d == LoraSetDoor::CHANNELS ? V_CHANNELS : V_PICK;
    status(d == LoraSetDoor::SENDING ? "SENDING IS OFF. SET A POWER." : d == LoraSetDoor::CHANNELS ? "ONLY ONE SO FAR. ADD ANOTHER?" : "ONLY PUBLIC SO FAR. TAP TO ADD.");
}

void uiLoraSettingsTick(TFT_eSPI& t, uint32_t now, bool resting) {
    s_now = now;
    s_resting = resting;
    build();
    MeshUi::page(t, now, MeshUi::headH());
    draw(t);
    if (s_edit == Edit::NONE && s_status[0] && now - s_statusAt < 2500) {     // said just over the buttons
        MeshUi::textOn(t, 17);
        const bool full = s_view == V_PICK && s_pick == CH_OPEN;              // buttons right down to the foot: over the title
        const int w = t.textWidth(s_status) + 20, y = full ? (MeshUi::headH() - 21) / 2 : MeshUi::bar(t, 0, 1).y - 24;
        t.fillRoundRect(160 - w / 2, y, w, 21, 8, Theme::VAPOR_YELLOW);
        t.setTextColor(Theme::labelOn(Theme::VAPOR_YELLOW)); t.setCursor(170 - w / 2, y + (21 - t.fontHeight()) / 2); t.print(s_status);
    }
    t.setTextFont(1); t.setTextSize(1);
}

LoraSetHit uiLoraSettingsTap(int x, int y, uint32_t now) {
    s_now = now;
    if (y >= MeshUi::bar(320, 240, 0, 1).y - 3) {                              // the buttons along the foot
        const uint8_t n = s_edit != Edit::NONE ? 2 : s_view == V_CHANNELS ? (chanPages(s_list) ? 4 : 3) : 1;
        uint8_t i = 0;
        while (i + 1 < n && x >= MeshUi::bar(320, 240, i, n).x + MeshUi::bar(320, 240, i, n).w + 3) i++;
        if (!i) return goBack();
        if (s_edit != Edit::NONE) { commitEdit(); return LoraSetHit::NONE; }
        if (i == 3) { MeshUi::more(s_list, s_chScroll); return LoraSetHit::NONE; }
        if (i == 2) { s_pick = CH_OPEN; s_view = V_PICK; return LoraSetHit::NONE; }
        s_addProto = Lora::Proto::MESHTASTIC;
        s_addName[0] = '\0';
        startEdit(Edit::CH_NAME, "");
        return LoraSetHit::NONE;
    }
    if (s_edit != Edit::NONE) return LoraSetHit::NONE;
    if (s_view == V_PICK) {
        Choice c[12];
        const uint8_t n = choices(c, 12);
        for (uint8_t i = 0; i < n; i++) if (choiceRect(i, n).has(x, y)) { choose(i); if (s_pick != CH_OPEN) s_view = pickFrom(); break; }
        return LoraSetHit::NONE;
    }
    if (s_view == V_CHANNELS) {
        const int i = MeshUi::rowAt(s_list, x, y);
        if (i >= 0) { s_chan = (uint8_t)i; s_view = V_CHANNEL; }
        return LoraSetHit::NONE;
    }
    build();
    for (uint8_t i = 0; i < s_n; i++) if (cardRect(i).has(x, y)) { const Card c = s_cards[i]; tapCard(c); break; }
    return LoraSetHit::NONE;
}

// A drag turns the channels' pages: the one list here longer than a screen.
void uiLoraSettingsScrollBy(int px) {
    static int saved = 0;
    if (s_view != V_CHANNELS || s_edit != Edit::NONE) return;
    saved += px;
    while (saved >= 36) { s_chScroll++; saved -= 36; }
    while (saved <= -36) { if (s_chScroll) s_chScroll--; saved += 36; }
}

void uiLoraSettingsKey(char c, uint32_t now) {
    s_now = now;
    if (s_edit == Edit::NONE) {
        if (c == 'w' || c == 'W') uiLoraSettingsScrollBy(-36);
        else if (c == 's' || c == 'S') uiLoraSettingsScrollBy(36);
        else if (c == '\b' && s_view != V_MAIN && goBack() == LoraSetHit::BACK) s_view = s_door = V_MAIN;
        return;
    }
    if (c == '\b') { if (s_bufN) s_buf[--s_bufN] = '\0'; return; }
    if (c == '\n') { commitEdit(); return; }
    if (c < 32 || c > 126) return;
    if (s_bufN < editMax() && s_bufN < sizeof s_buf - 1) { s_buf[s_bufN++] = c; s_buf[s_bufN] = '\0'; }
}

bool uiLoraSettingsEditing() { return s_edit != Edit::NONE; }

#if defined(WIO_TRACKER_L2_PRO)
void uiLoraSettingsEditText(TFT_eSPI& t) {
    const char* field = s_edit == Edit::NAME ? "NAME" : s_edit == Edit::SHORTNAME ? "SHORT NAME" : s_edit == Edit::CUSTOM ? "MHz" :
                        s_edit == Edit::CH_NAME ? "CHANNEL NAME" : "CHANNEL KEY";
    uiWifiPassInitText(t, "EDIT", field, s_buf, editMax(), true, s_edit == Edit::CH_KEY);
}
void uiLoraSettingsFinishText(bool save, uint32_t now) {
    s_now = now;
    if (!save) { cancelEdit(); return; }
    SAY(s_buf, "%s", uiWifiPassText());
    s_bufN = strlen(s_buf);
    commitEdit();
}
#endif

#endif  // (SQUACH_LORA && TDECK_PLUS) || SQUACH_LORA_FAKE
