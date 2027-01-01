// SquachWatch-CYD — LORA CHATS. See include/ui_lorachat.h.
//
// The message ring lives in the sniffer, behind its lock, 256 deep and both
// networks mixed. This screen keeps its own copy of the newest few of the
// open tab and rebuilds it only when the ring has moved, so a quiet screen is
// not copying 70 KB out from under a mutex thirty times a second.
//
// Three tabs: MESHTASTIC and MESHCORE, the channels as before, and DMs
// (2026-10-23, the owner's pick): Meshtastic direct messages, a list of
// conversations, a tap opens one. A conversation's own messages carry a mark
// -- dots while it goes, a tick once their node ACKed it, a red cross when
// three tries brought nothing (include/lora_dm.h). A tap on somebody's line
// in the MESHTASTIC tab opens a conversation with them.
//
// SQUACH_LORA_FAKE: the PC emulator's one-shot renderer (the `lorachat`
// screen), off sim/lora_sim.cpp, with the T-Deck's compose line. No board
// defines it.
#if SQUACH_LORA || SQUACH_LORA_FAKE
#include "ui_lorachat.h"
#if defined(WIO_TRACKER_L2_PRO)
#include "ui_wifipass.h"
#endif
#include "lora_sniffer.h"
#include "lora_meshtastic.h"
#include "lora_meshcore.h"
#include "lora_channels.h"
#include "lora_profiles.h"
#include "lora_dm.h"
#include "settings.h"
#include "theme.h"
#include "mesh_ui.h"
#include "privacy.h"
#if defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO) || SQUACH_LORA_FAKE
#define LORACHAT_COMPOSE 1
#include "ui_lorasettings.h"   // uiLoraMyName(): what MeshCore shows before the colon
#else
#define LORACHAT_COMPOSE 0
#endif
#include <Arduino.h>
#include <string.h>

namespace {

struct Row {
    char     sender[24];
    char     chan[16];
    char     text[201];
    uint32_t ms;
    int16_t  rssi;
    uint32_t peer;       // DMs: the other node; a channel row: its sender's number (0 = ours)
    Lora::Proto proto;   // DMs: which network the conversation is on
    bool     mine;
    uint8_t  dmState;
    uint8_t  unread;     // the DMs list: that conversation's unread count
    uint8_t  saved;      // Msgs::SAVED_UNDATED: from before a restart, age unknown
};

const uint8_t  KEEP  = 24;       // the newest this many of the open tab
Row            s_rows[KEEP];
uint16_t       s_rowN   = 0;
// The ring keeps up to 256 messages but only KEEP rows are copied out, so
// the rows are a window that follows the scroll. s_rows[0] is the view's
// message number s_base (0 = the newest), and s_viewN is how many the view
// has in all, which is how far it scrolls.
uint16_t       s_base   = 0;
uint16_t       s_viewN  = 0;
uint32_t       s_anchorMs = 0;   // looking back: the newest shown message's time, to keep it in place
uint8_t        s_tab    = 0;     // 0 Meshtastic, 1 MeshCore, 2 DMs
uint32_t       s_peer   = 0;     // the DMs tab: the open conversation, 0 = the list
Lora::Proto    s_peerProto = Lora::Proto::MESHTASTIC;
int            s_scroll = 0;     // rows skipped from the newest
uint32_t       s_sig    = 0xFFFFFFFFu;
uint8_t        s_sigTab = 0xFF;
uint32_t       s_sigPeer = 0;
uint32_t       s_sigAt  = 0;
uint16_t       s_sigBase = 0;
uint16_t       s_count[3] = { 0, 0, 0 };
uint16_t       s_dmUnread = 0;
// The ring's running total when the chats were last looked at; the unread
// count is what arrived since, for every tab.
uint32_t       s_seenTotal = 0;
// Where each drawn row is, for a tap: its top and bottom on screen.
int            s_rowTop[KEEP], s_rowBot[KEEP];
uint8_t        s_rowsDrawn = 0;
uint16_t       s_rowsFrom = 0;
// The open conversation's header line: where "< ALL" was drawn.
int            s_headY = -100;

// When each conversation was last open, for its unread count. A small table:
// the oldest entry goes when it is full, and its node's old messages count
// as unread again -- a harmless way to be wrong.
struct Seen { uint32_t peer, ms; };
Seen           s_seen[16];

uint32_t seenMs(uint32_t peer) {
    for (auto& s : s_seen) if (s.peer == peer) return s.ms;
    return 0;
}
void markSeen(uint32_t peer, uint32_t now) {
    if (!peer) return;
    Seen* slot = nullptr;
    for (auto& s : s_seen) if (s.peer == peer) { slot = &s; break; }
    if (!slot) { slot = &s_seen[0]; for (auto& s : s_seen) if (s.ms < slot->ms) slot = &s; }
    slot->peer = peer; slot->ms = now ? now : 1;
}

const int TAB_H = 22;
#if LORACHAT_COMPOSE
// What is typed, and a word about it after Enter: over the buttons, and only
// while there is something to show.
char     s_compose[161] = { 0 };
uint8_t  s_composeN = 0;
char     s_status[40] = { 0 };
uint32_t s_statusAt = 0;
const int TABS_H = 20;
int  tabTop()  { return MeshUi::headH() + 3; }
bool saying(uint32_t now) { return s_status[0] && now - s_statusAt < 2500; }
#endif

uint16_t dmCol() { return Theme::VAPOR_YELLOW; }
uint16_t tabCol(uint8_t t) { return t == 2 ? dmCol() : t ? Theme::PINK : Theme::CYAN; }
Lora::Proto tabProto(uint8_t t) { return t == 1 ? Lora::Proto::MESHCORE : Lora::Proto::MESHTASTIC; }

// Messages that arrived this boot: the ones back from flash were read (or
// not) before the restart and are not news now.
uint32_t ringTotal() { return (uint32_t)Lora::msgCount() + Lora::msgDropped() - Lora::msgRestored(); }

void chanName(Lora::Proto p, uint8_t idx, char* out, size_t cap) {
    if (p == Lora::Proto::MESHTASTIC) { Meshtastic::Channel c = Meshtastic::channel(idx); snprintf(out, cap, "%s", c.name[0] ? c.name : "?"); }
    else                              { MeshCore::Channel c = MeshCore::channel(idx);     snprintf(out, cap, "%s", c.name[0] ? c.name : "?"); }
}

// A DM on either network: Meshtastic's PKI ones and MeshCore's.
bool isDm(const Lora::Msgs::Msg& m) { return m.chan == Lora::Msgs::DM_CHAN; }
// A conversation's name in its network's colour, so two networks in one
// list stay told apart.
uint16_t netCol(Lora::Proto p) { return p == Lora::Proto::MESHCORE ? Theme::PINK : Theme::CYAN; }

// Walk the ring newest first, count every tab, and copy the open tab's
// newest KEEP. Only when something changed -- or, in a conversation, every
// half second, because an ACK moves a mark without moving the ring.
// A message of the open view (a channel tab, or one DM conversation).
bool inView(const Lora::Msgs::Msg& m) {
    if (isDm(m)) return s_tab == 2 && s_peer && m.peer == s_peer && m.proto == s_peerProto;
    const uint8_t c = m.proto == Lora::Proto::MESHTASTIC ? 0 : m.proto == Lora::Proto::MESHCORE ? 1 : 0xFF;
    return c == s_tab;
}
bool talkView() { return s_tab != 2 || s_peer; }

// The row for the view's message i, or nullptr when it is outside the window.
const Row* rowAt(int i) {
    if (i < (int)s_base || i >= (int)s_base + (int)s_rowN) return nullptr;
    return &s_rows[i - s_base];
}

// Looking back and new ones came in: the newest shown message moves down the
// list by as many, so the scroll follows it instead of the page jumping.
void followAnchor(uint16_t n) {
    if (!s_scroll || !s_anchorMs || !talkView()) return;
    Lora::Msgs::Msg m;
    int newer = 0;
    for (uint16_t i = 0; i < n; i++) {
        if (!Lora::msgAt(i, m)) return;   // the radio had the lock: leave it
        if (inView(m) && m.ms > s_anchorMs && m.saved != Lora::Msgs::SAVED_UNDATED) newer++;
    }
    s_scroll = newer;
}

// Where the window starts for the scroll: a few newer than it, the rest older.
uint16_t baseFor(int scroll) { return scroll > 4 ? (uint16_t)(scroll - 4) : 0; }

void refresh(uint32_t now) {
    const uint32_t sig = ringTotal();
    const bool stale = s_tab == 2 && now - s_sigAt > 500;
    const bool same = s_sigTab == s_tab && s_sigPeer == s_peer;
    if (sig != s_sig && same) followAnchor(Lora::msgCount());
    const uint16_t base = talkView() ? baseFor(s_scroll) : 0;
    if (sig == s_sig && same && base == s_sigBase && !stale) return;
    const uint16_t hadN = s_rowN, hadBase = s_base, hadViewN = s_viewN;
    const uint16_t had[4] = { s_count[0], s_count[1], s_count[2], s_dmUnread };
    s_sig = sig; s_sigTab = s_tab; s_sigPeer = s_peer; s_sigAt = now; s_sigBase = base;
    s_base = base; s_viewN = 0;
    s_rowN = 0; s_count[0] = s_count[1] = s_count[2] = 0; s_dmUnread = 0;
    const uint16_t n = Lora::msgCount();
    Lora::Msgs::Msg m;
    for (uint16_t i = 0; i < n; i++) {
        if (!Lora::msgAt(i, m)) {
            // The radio had the lock: what was here stays up, and this comes
            // round again next time.
            s_sig = sig + 1;
            if (!same) return;
            if (s_rowN < hadN) { s_rowN = hadN; s_base = hadBase; s_viewN = hadViewN; }
            s_count[0] = had[0]; s_count[1] = had[1]; s_count[2] = had[2]; s_dmUnread = had[3];
            return;
        }
        if (isDm(m)) {
            s_count[2]++;
            const bool unread = !m.mine && !m.saved && m.ms > seenMs(m.peer) && !(s_tab == 2 && s_peer == m.peer && s_peerProto == m.proto);
            if (unread) s_dmUnread++;
            if (s_tab != 2) continue;
            if (s_peer) {
                if (m.peer != s_peer || m.proto != s_peerProto) continue;
                if (s_viewN++ < base || s_rowN >= KEEP) continue;
                Row& r = s_rows[s_rowN++];
                snprintf(r.sender, sizeof r.sender, "%s", m.mine ? "YOU" : (m.sender[0] ? m.sender : "?"));
                r.chan[0] = '\0';
                snprintf(r.text, sizeof r.text, "%s", m.text);
                r.ms = m.ms; r.rssi = m.rssi; r.peer = m.peer; r.mine = m.mine; r.dmState = m.dmState; r.unread = 0;
                r.saved = m.saved;
                r.proto = m.proto;
            } else {
                // The list: one row a conversation, its newest line.
                Row* r = nullptr;
                for (uint16_t k = 0; k < s_rowN; k++) if (s_rows[k].peer == m.peer && s_rows[k].proto == m.proto) { r = &s_rows[k]; break; }
                if (!r) {
                    if (s_rowN >= KEEP) continue;
                    r = &s_rows[s_rowN++];
                    memset(r, 0, sizeof *r);
                    r->peer = m.peer;
                    r->proto = m.proto;
                    if (m.mine) Lora::nodeName(m.proto, m.peer, r->sender, sizeof r->sender);
                    else        snprintf(r->sender, sizeof r->sender, "%s", m.sender[0] ? m.sender : "?");
                    snprintf(r->text, sizeof r->text, "%s%s", m.mine ? "you: " : "", m.text);
                    r->ms = m.ms; r->mine = m.mine; r->dmState = m.dmState; r->saved = m.saved;
                } else if (!m.mine && r->mine) {
                    // The newest line was ours; their name as they gave it.
                    snprintf(r->sender, sizeof r->sender, "%s", m.sender[0] ? m.sender : r->sender);
                }
                if (unread && r->unread < 99) r->unread++;
            }
            continue;
        }
        const uint8_t c = m.proto == Lora::Proto::MESHTASTIC ? 0 : m.proto == Lora::Proto::MESHCORE ? 1 : 0xFF;
        if (c > 1) continue;
        s_count[c]++;
        if (c != s_tab) continue;
        if (s_viewN++ < base || s_rowN >= KEEP) continue;
        Row& r = s_rows[s_rowN++];
        snprintf(r.sender, sizeof r.sender, "%s", m.sender[0] ? m.sender : "?");
        chanName(m.proto, m.chan, r.chan, sizeof r.chan);
        snprintf(r.text, sizeof r.text, "%s", m.text);
        r.ms = m.ms;
        r.rssi = m.rssi;
        r.peer = m.proto == Lora::Proto::MESHTASTIC && strcmp(m.sender, "YOU") ? (uint32_t)m.senderId : 0;
        r.proto = m.proto;
        r.mine = false; r.dmState = 0; r.unread = 0;
        r.saved = m.saved;
    }
    if (!talkView()) s_viewN = s_rowN;   // the DMs list: a row a conversation, all in
}

void age(uint32_t now, uint32_t ms, char* out, size_t cap, uint8_t saved = 0) {
    // From before a restart, and the clock has not said when yet.
    if (saved == Lora::Msgs::SAVED_UNDATED) { snprintf(out, cap, "old"); return; }
    const uint32_t s = (now - ms) / 1000;
    if (s < 60)         snprintf(out, cap, "%lus", (unsigned long)s);
    else if (s < 3600)  snprintf(out, cap, "%lum", (unsigned long)(s / 60));
    else if (s < 86400) snprintf(out, cap, "%luh", (unsigned long)(s / 3600));
    else                snprintf(out, cap, "%lud", (unsigned long)(s / 86400));
}

// Word-wrap `text` into `maxW` pixels in the current font. Draws when
// `draw`, and returns the number of lines either way. A word too wide for a
// line on its own is cut where it runs out.
int wrap(TFT_eSPI& t, const char* text, int x, int y, int maxW, int lineH, int yMax, bool draw) {
    char line[64];
    int lines = 0;
    const char* p = text;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        size_t len = 0, lastBreak = 0;
        const char* q = p;
        while (*q && len < sizeof line - 1) {
            line[len] = *q; line[len + 1] = '\0';
            if (t.textWidth(line) > maxW) break;
            if (*q == ' ') lastBreak = len;
            len++; q++;
        }
        if (*q && lastBreak && len < sizeof line - 1) len = lastBreak;
        if (!len) len = 1;
        line[len] = '\0';
        if (draw && y + lines * lineH + lineH <= yMax) {
            t.setCursor(x, y + lines * lineH + Theme::bubbleAscent());
            t.print(line);
        }
        lines++;
        p += len;
    }
    return lines ? lines : 1;
}

const char* listenLine() {
    switch (Settings::loraListen()) {
        case 0:  return "LORA IS OFF (WATCH SETTINGS > LORA)";
        case 1:  return "LISTENING: MESHTASTIC";
        case 2:  return "LISTENING: MESHCORE";
        case 4:  return "LISTENING: LORAWAN (NO CHATS THERE)";
        default: return "LISTENING: BOTH";
    }
}

// A sent DM's mark, 10 x 8 at (x, y): three dots while it goes (or waits for
// their key), a tick once ACKed, a red cross when it failed.
void drawMark(TFT_eSPI& t, int x, int y, uint8_t st) {
    switch (st) {
        case Lora::Dm::ST_DELIVERED:
            for (int k = 0; k < 2; k++) {
                t.drawLine(x, y + 4 + k, x + 3, y + 7 + k, Theme::GREEN);
                t.drawLine(x + 3, y + 7 + k, x + 9, y + 1 + k, Theme::GREEN);
            }
            break;
        case Lora::Dm::ST_FAILED:
            for (int k = 0; k < 2; k++) {
                t.drawLine(x + 1 + k, y + 1, x + 7 + k, y + 7, Theme::RED);
                t.drawLine(x + 7 + k, y + 1, x + 1 + k, y + 7, Theme::RED);
            }
            break;
        case Lora::Dm::ST_SENDING: case Lora::Dm::ST_WAIT_KEY: {
            const uint16_t c = Theme::blend(Theme::BG, Theme::WHITE, 150);
            for (int k = 0; k < 3; k++) t.fillRect(x + k * 4, y + 5, 2, 2, c);
            break;
        }
        default: break;
    }
}

#if LORACHAT_COMPOSE
const uint16_t FRESH_MS = 15000;          // how long a new one stands out

// The three tabs under the title, the open one filled.
void drawTabs(TFT_eSPI& t, int y, int h) {
    static const char* const N[3] = { "MESHTASTIC", "MESHCORE", "PRIVATE" };
    const int w = (t.width() - 8 + 4) / 3;
    t.setTextFont(1); t.setTextSize(1);
    for (uint8_t i = 0; i < 3; i++) {
        const int x = 4 + i * w;
        const bool hot = i == 2 && s_dmUnread && s_tab != 2, on = i == s_tab || hot;
        const uint16_t fill = on ? tabCol(i) : MeshUi::face();
        t.fillRoundRect(x, y, w - 4, h, 5, fill);
        char b[24];
        if (hot) snprintf(b, sizeof b, "PRIVATE %u NEW", (unsigned)s_dmUnread);
        else     snprintf(b, sizeof b, "%s %u", N[i], (unsigned)s_count[i]);
        t.setTextColor(on ? Theme::labelOn(fill) : tabCol(i));
        t.setCursor(x + (w - 4 - t.textWidth(b)) / 2, y + (h - 7) / 2);
        t.print(b);
    }
}

// The buttons: BACK, the channel it goes out on, SEND.
void drawFoot(TFT_eSPI& t) {
    const bool talk = s_tab != 2 || s_peer;
    char chip[24];
    if (s_tab == 2) snprintf(chip, sizeof chip, "%s", s_peer ? "PRIVATE" : "TAP A NAME");
    else {
        const Lora::Proto p = tabProto(s_tab);
        Lora::Chan::txName(p, Lora::Chan::txPick(p), chip, sizeof chip);
    }
    const MeshUi::Rect r = MeshUi::bar(t, 1, 3);
    MeshUi::button(t, MeshUi::bar(t, 0, 3), "BACK");
    MeshUi::key(t, r.x, r.y, r.w, r.h, chip, false, tabCol(s_tab), 1);
    if (talk) MeshUi::button(t, MeshUi::bar(t, 2, 3), "SEND");
}

// What is being typed, its end kept in sight; or what became of it.
void drawTyped(TFT_eSPI& t, uint32_t now) {
    const bool say = saying(now);
    const int y = MeshUi::bar(t, 0, 3).y - 27, w = t.width() - 8;
    t.fillRoundRect(4, y, w, 24, 6, say ? Theme::VAPOR_YELLOW : MeshUi::face(110));
    if (!say) t.drawRoundRect(4, y, w, 24, 6, tabCol(s_tab));
    MeshUi::textOn(t);
    char line[164];
    snprintf(line, sizeof line, "%s%s", say ? s_status : s_compose, say || (now / 450) % 2 ? "" : "_");
    const char* q = line;
    while (*q && t.textWidth(q) > w - 18) q++;
    t.setTextColor(say ? Theme::labelOn(Theme::VAPOR_YELLOW) : Theme::WHITE);
    t.setCursor(12, y + (24 - t.fontHeight()) / 2); t.print(q);
    t.setTextFont(1);
}

void note(uint8_t k, int top, int bot) { if (k < KEEP) { s_rowTop[k] = top; s_rowBot[k] = bot; s_rowsDrawn = k + 1; } }

// Everybody's bubbles, the newest at the bottom.
void drawTalk(TFT_eSPI& t, uint32_t now, int top, int foot) {
    int yb = foot - 4;
    uint8_t k = 0;
    for (int i = s_scroll; i < s_viewN && yb > top + 8; i++, k++) {
        const Row* rp = rowAt(i);
        if (!rp) break;
        const Row& r = *rp;
        const bool mine = r.mine || !strcmp(r.sender, "YOU"), fresh = !mine && !r.saved && now - r.ms < FRESH_MS;
        const uint16_t net = s_tab == 2 ? netCol(r.proto) : tabCol(s_tab);
        MeshUi::textOn(t);
        const int up = MeshUi::bubble(t, mine ? t.width() - 10 : 10, yb, t.width() - 52, r.text, mine,
                                      fresh ? net : mine ? Theme::blend(Theme::BG, Theme::GREEN, 110) : Theme::blend(Theme::BG, net, 70), 6);
        t.setTextFont(1);
        char ago[8], pv[40], head[72];
        age(now, r.ms, ago, sizeof ago, r.saved);
        snprintf(head, sizeof head, "%s  %s%s%s", mine ? "YOU" : Privacy::name(r.sender, pv, sizeof pv), ago, r.chan[0] ? "  " : "", r.chan);
        const int x = mine ? t.width() - 12 - t.textWidth(head) : 12;
        t.setTextColor(mine ? Theme::GREEN : net);
        t.setCursor(x, up - 9); t.print(head);
        if (r.mine) drawMark(t, x - 15, up - 10, r.dmState);
        note(k, up - 10, yb);
        yb = up - 15;
    }
}

// Who there is to talk to in private, a card each.
void drawPeople(TFT_eSPI& t, uint32_t now, int top, int foot) {
    MeshUi::List l;
    l.top = top; l.gap = 3; l.fit = 4; l.n = s_rowN;
    l.rowH = (int16_t)((foot - top + l.gap) / l.fit - l.gap);
    l.w = (int16_t)(t.width() - 8 - (l.n > l.fit ? 8 : 0));
    if (s_scroll > l.n - l.fit) s_scroll = l.n - l.fit;
    if (s_scroll < 0) s_scroll = 0;
    l.first = s_rowsFrom = s_scroll;
    for (int i = l.first; i < l.n && i < l.first + l.fit; i++) {
        const Row& r = s_rows[i];
        const MeshUi::Rect c = MeshUi::rowOf(l, i);
        char pv[40], ago[8], u[10];
        age(now, r.ms, ago, sizeof ago, r.saved);
        snprintf(u, sizeof u, r.unread ? "%u NEW" : "%s", r.unread ? (unsigned)r.unread : 0u);
        MeshUi::card(t, c, Privacy::name(r.sender, pv, sizeof pv), r.text, Theme::W95_LIGHT, Theme::BI_BUBBLE, netCol(r.proto), false, 54);
        if (r.unread) MeshUi::tag(t, c.x + c.w - 8, c.y + c.h / 2, u, Theme::VAPOR_YELLOW);
        else {
            t.setTextColor(Theme::W95_LIGHT);
            t.setCursor(c.x + c.w - 9 - t.textWidth(ago), c.y + c.h / 2 - 3); t.print(ago);
        }
        note((uint8_t)(i - l.first), c.y, c.y + c.h);
    }
    MeshUi::scrollbar(t, l);
}
#endif

}  // namespace

void uiLoraChatInit(TFT_eSPI& t) {
    s_scroll = 0; s_anchorMs = 0;
    s_sig = 0xFFFFFFFFu;
    s_seenTotal = ringTotal();
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

// Back from something that covered the chats (an alert): the same tab and
// the same place in it, not the top.
void uiLoraChatResume(TFT_eSPI& t) {
    s_sig = 0xFFFFFFFFu;   // redraw; refresh() moves the scroll past what came in
    s_seenTotal = ringTotal();
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiLoraChatSelect(uint8_t tab) {
    if (tab > 2) tab = 2;
    if (tab != s_tab) { s_tab = tab; s_scroll = 0; }
    if (tab != 2) s_peer = 0;
}

void uiLoraChatOpenDm(uint32_t peer, Lora::Proto p) {
    s_tab = 2;
    s_peer = peer;
    s_peerProto = p;
    s_scroll = 0;
    s_sig = 0xFFFFFFFFu;
    markSeen(peer, millis());
}

uint32_t uiLoraChatDmSeenMs(uint32_t peer) { return seenMs(peer); }

uint16_t uiLoraChatDmUnread() {
    refresh(millis());
    return s_dmUnread;
}

void uiLoraChatScroll(int delta) {
#if LORACHAT_COMPOSE
    if (s_tab != 2 || s_peer) delta = -delta;      // the newest is at the bottom there
#endif
    s_scroll += delta;
    if (s_scroll > (int)s_viewN - 1) s_scroll = (int)s_viewN - 1;
    if (s_scroll < 0) s_scroll = 0;
    // The window follows on the next refresh (baseFor); the anchor is the
    // newest message shown, for when more arrive while looking back.
    const Row* r = rowAt(s_scroll);
    s_anchorMs = s_scroll && r && r->saved != Lora::Msgs::SAVED_UNDATED ? r->ms : 0;
}

#if !SQUACH_LORA_FAKE   // the emulator's own drives the LORA page's badge
uint16_t uiLoraChatUnread() {
    const uint32_t tot = ringTotal();
    // The ring was cleared (LORA SETTINGS > CLEAR CHATS): start counting again.
    if (tot < s_seenTotal) s_seenTotal = tot;
    return (uint16_t)(tot > s_seenTotal ? (tot - s_seenTotal > 999 ? 999 : tot - s_seenTotal) : 0);
}
#endif

#if LORACHAT_COMPOSE
void uiLoraChatTick(TFT_eSPI& t, uint32_t now) {
    refresh(now);
    s_seenTotal = ringTotal();   // looking at it is reading it
    if (s_tab == 2 && s_peer) markSeen(s_peer, now);
    const bool talk = s_tab != 2 || s_peer, typed = s_composeN || saying(now);
    const int top = tabTop() + TABS_H + 4, foot = MeshUi::bar(t, 0, 3).y - 4 - (typed ? 26 : 0);
    s_rowsDrawn = 0; s_rowsFrom = (uint16_t)s_scroll;
    MeshUi::page(t, now, MeshUi::headH());
    if (s_rowN) { if (talk) drawTalk(t, now, top, foot); else drawPeople(t, now, top, foot); }
    else {
        MeshUi::List l;
        memset(&l, 0, sizeof l);
        l.top = top;
        const char* says = s_tab == 2 ? (s_peer ? "Nothing yet. Say hello! Only they can read it." : "Nobody yet. Tap somebody's line under MESHTASTIC and talk to them in private.")
                         : s_tab ? "Quiet on MeshCore so far. Public and # channels land here." : "Quiet on Meshtastic so far. The LongFast channel lands here.";
        MeshUi::empty(t, now, l, says, says);
    }
    if (typed) drawTyped(t, now);
    if (talk && s_scroll) {                                 // looking back: how far
        char b[20];
        snprintf(b, sizeof b, "%d NEWER", s_scroll);
        MeshUi::tag(t, t.width() / 2 + 34, foot - 8, b, Theme::VAPOR_YELLOW);
    }
    t.fillRect(0, MeshUi::headH(), t.width(), TABS_H + 5, Theme::BG);
    drawTabs(t, tabTop(), TABS_H);
    if (s_tab == 2 && s_peer) {
        char nm[24], pv[40];
        Lora::nodeName(s_peerProto, s_peer, nm, sizeof nm);
        const bool mc = s_peerProto == Lora::Proto::MESHCORE;
        MeshUi::header(t, Privacy::name(nm, pv, sizeof pv), Lora::dmHasKey(s_peerProto, s_peer) ? (mc ? "MESHCORE" : "MESHTASTIC") : mc ? "NOT A CONTACT" : "NO KEY YET", Theme::BI_LOCK);
    } else {
        static const char* const L[5] = { "THE RADIO IS OFF", "HEARS MESHTASTIC", "HEARS MESHCORE", "HEARS BOTH", "LORAWAN: NO CHATS" };
        const uint8_t v = Settings::loraListen();
        MeshUi::header(t, "LORA CHATS", !Settings::loraTxDbm() && v ? "SENDING IS OFF" : L[v < 5 ? v : 3], Theme::BI_BUBBLE);
    }
    drawFoot(t);
}

// ---- the LORA page's share of it ----
uint8_t uiLoraChatTab() { return s_tab; }
void uiLoraChatSay(const char* s, uint32_t now) { snprintf(s_status, sizeof s_status, "%s", s); s_statusAt = now; }

void uiLoraChatBrief(TFT_eSPI& t, uint32_t now, int tabsY, int tabsH) {
    s_scroll = 0; s_anchorMs = 0;   // the newest, so the window starts at the top
    refresh(now);
    const int rowH = 18, y0 = tabsY + tabsH + 3, foot = MeshUi::bar(t, 0, 3).y;
    const bool typed = s_composeN || saying(now);
    const int n = (foot - (typed ? 27 : 0) - y0) / rowH;
    s_rowsDrawn = 0; s_rowsFrom = 0;
    for (int i = 0; i < n && i < s_rowN; i++) {
        const Row& r = s_rows[i];
        const int y = y0 + i * rowH;
        const uint16_t net = s_tab == 2 ? netCol(r.proto) : tabCol(s_tab);
        const bool fresh = !r.mine && !r.saved && strcmp(r.sender, "YOU") && now - r.ms < FRESH_MS;
        t.fillRoundRect(4, y, t.width() - 8, rowH - 1, 4, fresh ? Theme::blend(Theme::BG, net, 80) : i ? Theme::BG : MeshUi::face(90));
        char pv[40], ago[10];
        if (r.unread) snprintf(ago, sizeof ago, "NEW"); else age(now, r.ms, ago, sizeof ago, r.saved);
        MeshUi::textOn(t, 17);
        const int ty = y + (rowH - 1 - t.fontHeight()) / 2, agoX = t.width() - 9 - t.textWidth(ago);
        int x = 9;
        // The name keeps to a third of the line, the words get the rest.
        for (int k = 0; k < 2; k++) {
            char b[64];
            snprintf(b, sizeof b, "%s", k ? r.text : Privacy::name(r.sender, pv, sizeof pv));
            const int room = k ? agoX - 6 - x : 100;
            size_t len = strlen(b);
            while (len && t.textWidth(b) > room) b[--len] = '\0';
            t.setTextColor(k ? Theme::WHITE : net);
            t.setCursor(x, ty); t.print(b);
            x += t.textWidth(b) + 8;
        }
        t.setTextColor(r.unread ? Theme::VAPOR_YELLOW : Theme::blend(Theme::BG, Theme::WHITE, 170));
        t.setCursor(agoX, ty); t.print(ago);
        note((uint8_t)i, y, y + rowH - 1);
    }
    if (!s_rowN) {
        MeshUi::textOn(t, 17);
        const int y = MeshUi::words(t, t.width() / 2, y0 + 6, t.width() - 24, s_tab == 2 ? "Nobody yet. Tap a dot on the radar, or a name in the chats."
                                    : s_tab ? "Quiet on MeshCore so far." : "Quiet on Meshtastic so far.", Theme::W95_LIGHT, 2);
        // REGION on AUTO goes by the time zone, and a new board has none: it
        // listens to Europe's band, wherever it is, and hears nobody.
        if (s_tab < 2 && Settings::loraRegion() == 0 && !strcmp(Settings::timeZoneName(), "UTC") && Lora::region() == Lora::REGION_EU)
            MeshUi::words(t, t.width() / 2, y + 3, t.width() - 24, "This is Europe's band. Not there? SETTINGS, RADIO, REGION.", Theme::AMBER, 2);
    }
    if (typed) drawTyped(t, now);
    t.setTextFont(1);
    drawTabs(t, tabsY, tabsH);
    drawFoot(t);
}
#else
void uiLoraChatTick(TFT_eSPI& t, uint32_t now) {
    refresh(now);
    s_seenTotal = ringTotal();   // looking at it is reading it
    if (s_tab == 2 && s_peer) markSeen(s_peer, now);
    const int w = t.width(), h = t.height();
    int bodyBottom = h - Theme::pinnedBackH(w) - 2;
    t.fillRect(0, 0, w, bodyBottom, Theme::BG);
    s_rowsDrawn = 0; s_rowsFrom = (uint16_t)s_scroll; s_headY = -100;

    // The three tabs, the open one filled. A narrow screen drops the counts,
    // then the long names.
    const int tabY = Theme::LIST_TOP;
    const char* names[3] = { "MESHTASTIC", "MESHCORE", "DMs" };
    const char* shortNames[3] = { "MESHT", "MCORE", "DMs" };
    t.setTextSize(1);
    const int tw = (w - 8) / 3;
    for (uint8_t i = 0; i < 3; i++) {
        const int x0 = 4 + i * tw + (i ? 2 : 0), x1 = 4 + (i + 1) * tw - 2;
        const bool on = (i == s_tab);
        const uint16_t col = tabCol(i);
        if (on) t.fillRoundRect(x0, tabY, x1 - x0, TAB_H, 4, col);
        else    t.drawRoundRect(x0, tabY, x1 - x0, TAB_H, 4, col);
        char lab[24];
        const uint16_t cnt = i == 2 ? (s_dmUnread ? s_dmUnread : s_count[2]) : s_count[i];
        snprintf(lab, sizeof lab, "%s %u", names[i], (unsigned)cnt);
        if (t.textWidth(lab) > x1 - x0 - 4) snprintf(lab, sizeof lab, "%s", names[i]);
        if (t.textWidth(lab) > x1 - x0 - 4) snprintf(lab, sizeof lab, "%s", shortNames[i]);
        // Unread DMs: the tab's label in white on yellow even when it is shut.
        const bool hot = i == 2 && s_dmUnread && !on;
        if (hot) t.fillRoundRect(x0, tabY, x1 - x0, TAB_H, 4, col);
        t.setTextColor(on || hot ? Theme::BG : col, on || hot ? col : Theme::BG);
        t.setCursor(x0 + ((x1 - x0) - t.textWidth(lab)) / 2, tabY + (TAB_H - t.fontHeight()) / 2);
        t.print(lab);
    }

    int y = tabY + TAB_H + 4;
    if (s_tab == 2 && s_peer) {
        // The conversation's header: the way back to the list, and whose it is.
        char nm[24], who[48];
        Lora::nodeName(s_peerProto, s_peer, nm, sizeof nm);
        char pv[40];
        const bool mc = s_peerProto == Lora::Proto::MESHCORE;
        snprintf(who, sizeof who, "%s%s", Privacy::name(nm, pv, sizeof pv),
                 Lora::dmHasKey(s_peerProto, s_peer) ? (mc ? "  MESHCORE" : "  MESHTASTIC") : mc ? "  (NOT A CONTACT)" : "  (NO KEY YET)");
        s_headY = y;
        t.setTextColor(dmCol(), Theme::BG);
        t.setCursor(6, y); t.print("< ALL DMs");
        t.setTextColor(netCol(s_peerProto), Theme::BG);
        t.setCursor(w - 8 - t.textWidth(who), y); t.print(who);
    } else {
        t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 140), Theme::BG);
        t.setCursor(6, y);
        t.print(s_tab == 2 ? "PRIVATE MESSAGES: MESHTASTIC + MESHCORE" : listenLine());
    }
    y += t.fontHeight() + 5;

    if (!s_rowN) {
        Theme::bubbleFontOn(t);
        t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 170), Theme::BG);
        const char* msg = s_tab == 2 ? (s_peer ? "Nothing yet. Type below to send them a private message."
                                               : "No private messages yet. Tap somebody's line in the MESHTASTIC tab to message them.")
                        : s_tab ? "No MeshCore messages yet. Public and hashtag channels show up here."
                                : "No Meshtastic messages yet. The public LongFast channel shows up here.";
        wrap(t, msg, 8, y + 6, w - 16, Theme::bubbleTextH() + 2, bodyBottom, true);
        Theme::bubbleFontOff(t);
        Theme::drawPinnedBack(t);
        return;
    }

    const uint16_t accent = tabCol(s_tab);
    const int lineH = Theme::bubbleTextH() + 1;
    for (int i = s_scroll; i < s_viewN && y < bodyBottom - 12; i++) {
        const Row* rp = rowAt(i);
        if (!rp) break;
        const Row& r = *rp;
        const int top = y;
        t.setTextSize(1);
        char ago[8];
        age(now, r.ms, ago, sizeof ago, r.saved);
        char pv[40];
        if (s_tab == 2 && !s_peer) {
            // The list: who, how long ago, their newest line, an unread count.
            if (r.unread) t.fillRect(4, y - 2, w - 8, t.fontHeight() + lineH + 6, Theme::blend(Theme::BG, accent, 28));
            const uint16_t rb = r.unread ? Theme::blend(Theme::BG, accent, 28) : Theme::BG;
            t.setTextColor(netCol(r.proto), rb);
            t.setCursor(6, y); t.print(Privacy::name(r.sender, pv, sizeof pv));
            if (r.unread) { char u[8]; snprintf(u, sizeof u, "  %u NEW", (unsigned)r.unread); t.setTextColor(Theme::WHITE, rb); t.print(u); }
            t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 120), rb);
            t.setCursor(w - 8 - t.textWidth(ago), y); t.print(ago);
            y += t.fontHeight() + 2;
            Theme::bubbleFontOn(t);
            char one[64]; snprintf(one, sizeof one, "%s", r.text);
            size_t n = strlen(one);
            while (n && t.textWidth(one) > w - 20) one[--n] = '\0';
            t.setTextColor(Theme::WHITE, rb);
            t.setCursor(10, y + Theme::bubbleAscent()); t.print(one);
            Theme::bubbleFontOff(t);
            y += lineH + 6;
        } else {
            // A message: who, which channel (or the mark on one of ours), how long ago.
            t.setTextColor(r.mine ? Theme::blend(Theme::BG, Theme::WHITE, 200) : s_tab == 2 ? netCol(r.proto) : accent, Theme::BG);
            t.setCursor(6, y);
            t.print(Privacy::name(r.sender, pv, sizeof pv));
            t.setTextColor(Theme::blend(Theme::BG, Theme::WHITE, 120), Theme::BG);
            if (r.chan[0]) { t.print("  "); t.print(r.chan); }
            const int agoX = w - 8 - t.textWidth(ago);
            t.setCursor(agoX, y);
            t.print(ago);
            if (r.mine) drawMark(t, agoX - 14, y, r.dmState);
            y += t.fontHeight() + 2;
            Theme::bubbleFontOn(t);
            t.setTextColor(Theme::WHITE, Theme::BG);
            const int n = wrap(t, r.text, 10, y, w - 20, lineH, bodyBottom, true);
            Theme::bubbleFontOff(t);
            y += n * lineH + 6;
        }
        if (s_rowsDrawn < KEEP) { s_rowTop[s_rowsDrawn] = top - 2; s_rowBot[s_rowsDrawn] = y - 3; s_rowsDrawn++; }
        if (y < bodyBottom) t.drawFastHLine(6, y - 3, w - 12, Theme::blend(Theme::BG, accent, 60));
    }
    Theme::drawPinnedBack(t);
}
#endif

// Out of a conversation to the list of them; false when there is none open.
bool uiLoraChatBack() {
    if (s_tab != 2 || !s_peer) return false;
    s_peer = 0; s_scroll = 0; s_sig = 0xFFFFFFFFu;
    return true;
}

bool uiLoraChatTap(int x, int y, uint32_t now) {
    (void)x; (void)now;
    // "< ALL DMs": back to the list.
    if (s_tab == 2 && s_peer && y >= s_headY - 4 && y < s_headY + 12) { s_peer = 0; s_scroll = 0; s_sig = 0xFFFFFFFFu; return true; }
    for (uint8_t k = 0; k < s_rowsDrawn; k++) {
        if (y < s_rowTop[k] || y > s_rowBot[k]) continue;
        const Row* rp = rowAt(s_rowsFrom + k);
        if (!rp) return false;
        const Row& r = *rp;
        // The DMs list: open that conversation. The MESHTASTIC tab: start (or
        // reopen) one with whoever said that line.
        if (s_tab == 2 && !s_peer) { uiLoraChatOpenDm(r.peer, r.proto); return true; }
        if (s_tab == 0 && r.peer)  { uiLoraChatOpenDm(r.peer, Lora::Proto::MESHTASTIC); return true; }
        return false;
    }
    return false;
}

#if LORACHAT_COMPOSE
bool uiLoraChatStepChannel(uint32_t now) {
    if (s_tab == 2) {
        snprintf(s_status, sizeof s_status, s_peer ? "PRIVATE: ONLY THEY CAN READ IT" : "TAP A NAME FIRST");
        s_statusAt = now;
        return true;
    }
    const Lora::Proto p = tabProto(s_tab);
    const uint8_t was = Lora::Chan::txPick(p);
    return Lora::Chan::txStep(p) != was;
}

void uiLoraChatKey(char c, uint32_t now) {
    if (c == '\b') { if (s_composeN) s_compose[--s_composeN] = '\0'; return; }
    if (c == '\n') {
        if (!Settings::loraTxDbm()) { snprintf(s_status, sizeof s_status, "SENDING IS OFF: LORA SETTINGS"); s_statusAt = now; return; }
        if (!s_composeN) { snprintf(s_status, sizeof s_status, s_tab == 2 && !s_peer ? "TAP A NAME FIRST" : "JUST START TYPING"); s_statusAt = now; return; }
        if (s_tab == 2) {
            if (!s_peer) { snprintf(s_status, sizeof s_status, "TAP A NAME FIRST"); s_statusAt = now; return; }
            // Queued: the row shows at once with its dots; the sniffer sends it
            // and the mark follows the ACK.
            const bool key = Lora::dmHasKey(s_peerProto, s_peer);
            const uint32_t id = Lora::sendDm(s_peerProto, s_peer, s_compose);
            // MeshCore needs them as a contact first: there is no asking for a key.
            snprintf(s_status, sizeof s_status, !id ? (s_peerProto == Lora::Proto::MESHCORE ? "NOT A CONTACT YET" : "SEND FAILED")
                                                    : key ? "SENDING..." : "ASKING FOR THEIR KEY...");
            s_statusAt = now;
            if (id) { s_composeN = 0; s_compose[0] = '\0'; s_sig = 0xFFFFFFFFu; }
            return;
        }
        snprintf(s_status, sizeof s_status, "SENDING...");
        // LORA SETTINGS' NAME, else the squad nickname (include/lora_myname.h),
        // on the channel the chip shows.
        const Lora::Proto p = tabProto(s_tab);
        const bool ok = Lora::sendText(p, uiLoraMyName(), s_compose, (int8_t)Settings::loraTxDbm(), (int16_t)Lora::Chan::txPick(p));
        snprintf(s_status, sizeof s_status, ok ? "SENT" : "SEND FAILED");
        s_statusAt = now;
        if (ok) { s_composeN = 0; s_compose[0] = '\0'; s_sig = 0xFFFFFFFFu; }
        return;
    }
    if (c < 32 || c > 126) return;
    const uint8_t cap = s_tab == 1 ? 120 : 160;      // MeshCore's group text is shorter; a DM takes 160 on either
    if (s_composeN < cap) { s_compose[s_composeN++] = c; s_compose[s_composeN] = '\0'; }
}
#else
void uiLoraChatKey(char, uint32_t) {}
bool uiLoraChatStepChannel(uint32_t) { return true; }
#endif

LoraChatHit uiLoraChatHit(TFT_eSPI& t, int x, int y) {
#if LORACHAT_COMPOSE
    return uiLoraChatHit(t, x, y, tabTop(), TABS_H);
}
LoraChatHit uiLoraChatHit(TFT_eSPI& t, int x, int y, int tabsY, int tabsH) {
    if (y >= MeshUi::bar(t, 0, 3).y - 3)
        return x < MeshUi::bar(t, 1, 3).x - 3 ? LoraChatHit::BACK : x < MeshUi::bar(t, 2, 3).x - 3 ? LoraChatHit::CHANNEL : s_tab != 2 || s_peer ? LoraChatHit::COMPOSE : LoraChatHit::NONE;
    if (y < tabsY - 3 || y > tabsY + tabsH + 3) return LoraChatHit::NONE;
    const int tw3 = (t.width() - 4) / 3;
    return x < 4 + tw3 ? LoraChatHit::TAB_MESHTASTIC : x < 4 + 2 * tw3 ? LoraChatHit::TAB_MESHCORE : LoraChatHit::TAB_DMS;
#else
    const int tabY = Theme::LIST_TOP;
    if (y < tabY || y > tabY + TAB_H + 4) return LoraChatHit::NONE;
    const int tw = (t.width() - 8) / 3;
    const int k = (x - 4) / tw;
    return k <= 0 ? LoraChatHit::TAB_MESHTASTIC : k == 1 ? LoraChatHit::TAB_MESHCORE : LoraChatHit::TAB_DMS;
#endif
}

#if defined(WIO_TRACKER_L2_PRO)
void uiLoraChatEditText(TFT_eSPI& t) {
    uiWifiPassInitText(t, "SEND", s_tab == 2 ? "DIRECT MESSAGE" : s_tab == 1 ? "MESHCORE" : "MESHTASTIC", s_compose, s_tab == 1 ? 120 : 160, false, false, true);
}
void uiLoraChatFinishText(bool save, uint32_t now) {
    if (!save) return;
    snprintf(s_compose, sizeof s_compose, "%s", uiWifiPassText());
    s_composeN = strlen(s_compose);
    uiLoraChatKey('\n', now);
}
#endif

#endif
