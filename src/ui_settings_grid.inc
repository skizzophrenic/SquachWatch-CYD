// Settings as buttons, on the boards with a touch panel (SQW_GRID): eight big
// ones to start with, then cards two across, a page at a time. Nothing here
// scrolls, so nothing a finger does can be taken for a scroll. Included at the
// end of ui_settings.cpp, whose rows, values and help these are.
#include "ui_settings_icons.h"
#include "mesh_ui.h"
#include "guide.h"
// The two screens that take the radio. The picture renderer has neither, and
// draws both buttons all the same.
#if !defined(ESP32) && !defined(__EMSCRIPTEN__)
#define GRID_SENSE 1
#define GRID_SPEC  1
#else
#if defined(SENSE_CYD_APP)
#define GRID_SENSE 1
#else
#define GRID_SENSE 0
#endif
#define GRID_SPEC SQW_SPECTRUM
#endif
namespace Grid {
enum Cat : uint8_t { ALERTS, SQUACHY, SCREEN, TOOLS, TROPHIES, SQUAD, WIFI, SYSTEM, CATS,
                     M_HOME = CATS, M_NEWS, M_TERM, M_DESK, M_SERIOUS, M_RADIO, M_GUIDE,     // MODE's menu, in GridMode's order
                     R_SENSE, R_SPEC, TILES };                                      // RADIO TOOLS, a page of it
static const char* const NAME[TILES] = { "ALERTS", "SQUACHY", "SCREEN", "TOOLS", "TROPHIES", "SQUAD", "WIFI", "SYSTEM",
                                         "SQUACHY", "NEWSROOM", "TERMINAL", "DESK CLOCK", "SERIOUS", "RADIO TOOLS", "FIELD GUIDE", "HUMAN SENSING", "SPECTRUM" };
// Every row, by button. BACK ends one. A row is in one place only; the pages
// some of them open are the lists' own (DESK_ROWS, SOUND_ROWS...).
static const SettingsRow ROWS[] = {
    SettingsRow::TURNED_OFF, SettingsRow::DETECTION_FILTER, SettingsRow::CONFIDENCE, SettingsRow::WATCH_TARGET, SettingsRow::MY_ALERTS, SettingsRow::DAILY_RECAP,
    SettingsRow::IGNORED_DEVICES, SettingsRow::AUTO_QUIET,
#if !defined(TWATCH_S3)
    SettingsRow::ALERT_CARD,
#endif
    SettingsRow::STATUS_LIGHT,
#if defined(CROWPANEL7)
    SettingsRow::BUZZER,
#endif
#if SQW_SOUND_ROWS
    SettingsRow::SOUND,
#endif
    SettingsRow::HUNT_TARGET, SettingsRow::BACK,
    // SQUACHY
    SettingsRow::OUTFIT, SettingsRow::PET, SettingsRow::SQUACHY_SIZE, SettingsRow::SHADES_COLOR, SettingsRow::BANTER,
#if SQUACH_MESH
    SettingsRow::ENCOUNTERS,
#endif
    SettingsRow::STAR_LOOK, SettingsRow::AURA, SettingsRow::BACK,
    // SCREEN
    SettingsRow::BRIGHTNESS,
#if defined(TDECK_PLUS)
    SettingsRow::KEY_LIGHT,
#endif
    SettingsRow::THEME, SettingsRow::BACKGROUND, SettingsRow::BUTTON_LOOK, SettingsRow::FONTS, SettingsRow::BACKGROUND_LOCK,
    SettingsRow::DET_STYLE, SettingsRow::SEASONAL, SettingsRow::ROTATION_LOCK, SettingsRow::LAVA_LAMP,
    SettingsRow::INVERT, SettingsRow::RGB_SWAP, SettingsRow::CHECK_COLORS, SettingsRow::BACK,
    // TOOLS
    SettingsRow::RADIO_TOOLS, SettingsRow::DESK_MODE,
#if SQW_SERIOUS
    SettingsRow::SERIOUS,
#endif
    SettingsRow::POWER_SAVER,
#if defined(TWATCH_S3)
    SettingsRow::WATCH_SETTINGS,
#elif defined(CYD_GPS)
    SettingsRow::WARDRIVE_PAGE,
#endif
#if SQUACH_LORA && !defined(TWATCH_S3)
    SettingsRow::WATCH_LORA_CHATS, SettingsRow::WATCH_LORA, SettingsRow::LORA_TX,
#endif
#if !defined(TWATCH_S3)
    SettingsRow::CHARGE_MODE,
#endif
#if SQW_SERIOUS
    SettingsRow::SERIOUS_LOOK, SettingsRow::SERIOUS_HOME,
#endif
    SettingsRow::BACK,
    // TROPHIES
    SettingsRow::BINGO, SettingsRow::DEX, SettingsRow::CRYPTID_GUIDE,
#if SQUACH_MESH
    SettingsRow::JOURNAL,
#endif
    SettingsRow::VIEW_DIARY, SettingsRow::SHOW_OFF, SettingsRow::REPLAY_INTRO, SettingsRow::BACK,
    // SQUAD opens SquachMesh's own menu
    SettingsRow::BACK,
    // WIFI
    SettingsRow::WIFI_NETWORKS,
#if SQW_WIFI_5G
    SettingsRow::WIFI_BANDS,
#endif
    SettingsRow::UPDATE_FIRMWARE, SettingsRow::UPDATE_CHECK, SettingsRow::NEWS_FEED,
#if SQW_LOG_SHARE
    SettingsRow::SHARE_LOGS,
#endif
    SettingsRow::BACK,
    // SYSTEM
    SettingsRow::SECURITY, SettingsRow::PRIVACY, SettingsRow::CALIBRATE, SettingsRow::BIG_BUTTONS, SettingsRow::DIAGNOSTICS,
#if BATTERY_ROW
    SettingsRow::BOARD_BATTERY,
#endif
#if !defined(TWATCH_S3)
    SettingsRow::LAST_RUN,
#endif
#if SQW_SD_SAVE
    SettingsRow::SD_SAVE, SettingsRow::SD_LOAD,
#endif
    SettingsRow::RESET_STATS, SettingsRow::RESTORE_DEFAULTS, SettingsRow::BACK,
};
static uint16_t color(uint8_t c) {
    if (Settings::serious()) return Theme::AMBER;
    switch (c) {
        case ALERTS: return Theme::AMBER;   case SQUACHY: return Theme::VAPOR_PINK; case SCREEN: return Theme::CYAN;
        case TOOLS:  return Theme::GREEN;   case TROPHIES: return Theme::VAPOR_YELLOW; case SQUAD: return Theme::PINK;
        case WIFI:   return Theme::VAPOR_BLUE; default: return Theme::VAPOR_PURPLE;
        case M_HOME: return Theme::VAPOR_YELLOW; case M_NEWS: return Theme::VAPOR_PINK; case M_TERM: return Theme::GREEN;
        case M_DESK: return Theme::VAPOR_BLUE; case M_SERIOUS: return Theme::AMBER; case M_RADIO: return Theme::CYAN; case M_GUIDE: return Theme::VAPOR_PURPLE; case R_SENSE: return Theme::AMBER; case R_SPEC: return Theme::CYAN;
    }
}
static const uint8_t ROWS_MAX = LIST_MAX_N + 8;
static int8_t  s_cat = -1;                    // the button that is open
static uint8_t s_at[CATS] = {};               // the page each one was left on
static SettingsRow s_pick = SettingsRow::NONE, s_why = SettingsRow::NONE;
static uint8_t s_pickAt = 0;
static bool    s_ask = false;                 // the ? is on: the next card says what it does
static int     s_px = -1, s_py = -1;          // where a finger rests

// MODE's menu: every mode as a button. RADIO TOOLS on it is a page of its own,
// for the two that take the radio, so nobody turns the alerts off by browsing.
enum Sheet : uint8_t { S_NONE, S_MODES, S_RADIO };
static uint8_t s_sheet = S_NONE, s_radioFrom = S_NONE, s_modeNow = 0, s_modeHit = 0;
static const bool RADIO_TOOLS_HERE = GRID_SENSE || GRID_SPEC;
static uint8_t catCards(uint8_t c, SettingsRow* out);
// THE FIELD GUIDE has a button only while the card in the slot has one on it.
static uint8_t guideTile(uint8_t* out, uint8_t n) {
#if SQW_GUIDE
    if (Guide::here()) out[n++] = M_GUIDE;
#else
    (void)out;
#endif
    return n;
}
static uint8_t tiles(uint8_t* out) {
    uint8_t n = 0;
    if (s_sheet == S_NONE) {         // a button with nothing behind it (SERIOUS MODE has no trophies) is left off
        SettingsRow rows[ROWS_MAX];
        for (uint8_t c = 0; c < CATS; c++) {
            if (c == SQUAD) { if (SQUACH_MESH) out[n++] = c; continue; }
            const uint8_t k = catCards(c, rows);
            if (k > 1 || (k && rows[0] != SettingsRow::SHOW_ALL)) out[n++] = c;   // nor one with only SHOW ALL left (TERMINAL MODE's SQUACHY)
        }
        return n;
    }
    if (s_sheet == S_RADIO) {
        if (GRID_SENSE) out[n++] = R_SENSE;
        if (GRID_SPEC)  out[n++] = R_SPEC;
        return n;
    }
    if (Settings::serious()) { out[n++] = M_SERIOUS; out[n++] = M_TERM; out[n++] = M_DESK; if (RADIO_TOOLS_HERE) out[n++] = M_RADIO; n = guideTile(out, n); out[n++] = M_HOME; return n; }
    out[n++] = M_HOME; out[n++] = M_NEWS; out[n++] = M_TERM; out[n++] = M_DESK;
#if SQW_SERIOUS
    out[n++] = M_SERIOUS;
#endif
    if (RADIO_TOOLS_HERE) out[n++] = M_RADIO;
    return guideTile(out, n);
}
struct Geo { int16_t top, bottom, barY, barH, cols, rows, cw, ch; };
static int titleTop() { return Theme::TITLE_ICON_BAND_H + 2; }
static Geo geo(TFT_eSPI& t, int w, int h, int band, bool front) {
    Geo g;
    g.barH = Theme::compact() ? 28 : Theme::large() ? 52 : 40;
    g.barY = h - g.barH;
    g.top = titleTop() + band; g.bottom = g.barY - 1;
    const int body = g.bottom - g.top;
    if (front) {
        uint8_t l[TILES]; const uint8_t n = tiles(l);
        g.cols = s_sheet == S_RADIO ? (w > h ? n : 1) : w <= h ? 2 : n > 6 ? 4 : 3;
        g.rows = (n + g.cols - 1) / g.cols;
    }
    else {
        g.cols = 2;
        g.rows = body / (Theme::large() ? 56 : Theme::compact() ? 38 : 43); if (g.rows < 1) g.rows = 1; if (g.rows > 6) g.rows = 6;   // four rows of two on the 2.8 inch
        if (Settings::bigButtons()) { g.cols = w > h ? 2 : 1; g.rows = body / (Theme::large() ? 100 : 78); if (g.rows < 1) g.rows = 1; }
    }
    g.cw = w / g.cols; g.ch = body / g.rows;
    (void)t;
    return g;
}
static void cell(const Geo& g, int i, int& x, int& y) { x = (i % g.cols) * g.cw; y = g.top + (i / g.cols) * g.ch; }

// The cards behind one of the eight. Where the mode Settings was opened from
// leaves some out, the last card brings them back.
static uint8_t catCards(uint8_t c, SettingsRow* out) {
    const SettingsRow* p = ROWS;
    for (; c; p++) if (*p == SettingsRow::BACK) c--;
    uint8_t n = 0; bool cut = false;
    for (; *p != SettingsRow::BACK; p++) {
        if (!rowHere(*p)) continue;
        if (modeLeavesOut(*p)) { cut = true; if (!(s_showAll && modeTrims())) continue; }
        out[n++] = *p;
    }
    if (cut && modeTrims()) out[n++] = SettingsRow::SHOW_ALL;
    return n;
}
// The cards on show: a button's own rows, or a page that was a list.
static uint8_t cards(SettingsRow* out) {
    if (s_page == SettingsPage::MAIN) return catCards((uint8_t)s_cat, out);
    DisplayItem it[LIST_MAX_N + 8];
    const uint8_t m = buildDisplayList(it);
    uint8_t n = 0;
    for (uint8_t i = 0; i < m; i++) if (!it[i].isHeader) out[n++] = it[i].row;
    return n;
}
static uint8_t& pageAt() { static uint8_t sub[(int)SettingsPage::COUNT]; return s_page == SettingsPage::MAIN ? s_at[s_cat < 0 ? 0 : s_cat] : sub[(uint8_t)s_page]; }     // which page of its cards each is on: kept while something behind it is open, the first one each time it is opened
static uint16_t pageColor() { return s_page == SettingsPage::MAIN && s_cat >= 0 ? color(s_cat) : Theme::CYAN; }

// ---- every choice at once ----
// A kind of text: its sizes, then the same again in its other face.
static Settings::FontKind s_fk = Settings::FontKind::MENUS;
static TFT_eSPI* s_t = nullptr;
static void fontStep() {
    int8_t lo, hi; Theme::fontRange(*s_t, s_fk, lo, hi);
    int cur = Theme::fontDelta(s_fk) + 1;
    if (cur > hi) { cur = lo; if (Theme::fontHasFace(s_fk)) Theme::toggleFontFace(s_fk); }
    Theme::setFontDelta(*s_t, s_fk, (int8_t)cur);
}
static void zoneStep() { Settings::stepTimeZone(1); }
// The settings a tap used to step through one at a time. The names are had by
// walking the setting round once (with nothing saved), so there is no second
// list of them to keep in step.
typedef void (*Step)();
static Step stepOf(SettingsRow r) {
    if (isFontRow(r)) { s_fk = fontKindFor(r); s_previewKind = s_fk; return fontStep; }
    switch (r) {
        case SettingsRow::TIME_ZONE: return zoneStep;
        case SettingsRow::THEME: return Settings::cyclePalette;          case SettingsRow::BACKGROUND: return Settings::cycleBackground;
        case SettingsRow::BUTTON_LOOK: return Settings::cycleButtonLook; case SettingsRow::DET_STYLE: return Settings::cycleDetStyle;
        case SettingsRow::CONFIDENCE: return Settings::cycleMinConfidence; case SettingsRow::AUTO_QUIET: return Settings::cycleAutoQuiet;
        case SettingsRow::SQUACHY_SIZE: return Settings::cycleSquachySize; case SettingsRow::SHADES_COLOR: return Squachy::cycleShadesColor;
        case SettingsRow::TEXT_SPEED: return Settings::cycleTextSpeed;
        case SettingsRow::BANTER: return Settings::cycleBanter;          case SettingsRow::PET: return Squachy::cyclePet;
        case SettingsRow::ENCOUNTERS: return Encounters::cycleLevel;     case SettingsRow::DESK_BACKGROUND: return Settings::cycleDeskBackground;
        case SettingsRow::CLOCK_FONT: return Settings::cycleClockFont;   case SettingsRow::CLOCK_SIZE: return Settings::cycleClockSize;
        case SettingsRow::CLOCK_BACKDROP: return Settings::cycleClockBackdrop; case SettingsRow::DESK_ALERT: return Settings::cycleDeskAlert;
#if SQUACH_MESH
        case SettingsRow::DESK_CROWD: return Settings::cycleDeskCrowd;
#endif
#if SQW_SOUND_ROWS
        case SettingsRow::SOUND_MODE: return Settings::cycleSoundMode;   case SettingsRow::SOUND_SET: return Settings::cycleSoundSet;
        case SettingsRow::SOUND_OFTEN: return Settings::cycleSoundOften;
#endif
        default: return nullptr;
    }
}
static const uint8_t PICKS = 40;           // the time zones are the long one
static char (*s_names)[20] = nullptr;      // held while a picker is open
static uint8_t s_namesN = 0;
static void closePick() { s_pick = SettingsRow::NONE; free(s_names); s_names = nullptr; s_namesN = 0; }
static const DetectionEngine* s_eng = nullptr;
static void content(SettingsRow r, char* vb, size_t n, const char*& label, const char*& value) {
    if (r == SettingsRow::RADIO_TOOLS) { label = "RADIO TOOLS"; value = GRID_SENSE && GRID_SPEC ? "SENSE, SPECTRUM >" : GRID_SENSE ? "SENSING >" : "SPECTRUM >"; return; }
    if (r == SettingsRow::TURNED_OFF) { label = "TURN ALL BACK ON"; snprintf(vb, n, "%u OFF", (unsigned)Settings::offByHand()); value = vb; return; }
    bool danger; rowContent(r, *s_eng, vb, n, label, value, danger);
    if (r == SettingsRow::BRIGHTNESS) label = "BRIGHTNESS";
    if (r == SettingsRow::TIME_ZONE)  label = "TIME ZONE";
    if (r == SettingsRow::FONTS)      label = "TEXT SIZE";
    if (r == SettingsRow::STAR_LOOK)  label = "LOOK";
}
// A card that says OFF but opens a page wears an arrow, not a switch.
static bool opensPage(SettingsRow r) { return r == SettingsRow::POWER_SAVER || r == SettingsRow::SECURITY || r == SettingsRow::STATUS_LIGHT || r == SettingsRow::WARDRIVE_PAGE || r == SettingsRow::JOURNAL || r == SettingsRow::VIEW_DIARY || r == SettingsRow::DIAGNOSTICS; }
static void nameNow(SettingsRow r, char* out, size_t n) {
    if (isFontRow(r)) {
        const Settings::FontKind k = fontKindFor(r);
        if (Theme::fontHasFace(k)) snprintf(out, n, "%s %s", Theme::fontStepName(Theme::fontDelta(k)), Theme::fontSmooth(k) ? "SMOOTH" : "PIXEL");
        else snprintf(out, n, "%s", Theme::fontStepName(Theme::fontDelta(k)));
        return;
    }
    char vb[24]; const char *l, *v; content(r, vb, sizeof vb, l, v);
    snprintf(out, n, "%s", v ? v : "");
}
static uint8_t openPick(SettingsRow r) {
    const Step st = stepOf(r);
    if (!st) return 0;
    if (!s_names) s_names = (char(*)[20])malloc(PICKS * 20);
    if (!s_names) return 0;
    Settings::alleyAside(true);      // ALLEY CAT out: every background, not just hers
    Settings::rehearse(true);
    nameNow(r, s_names[0], 20);
    uint8_t n = 1;
    char again[20];
    for (; n <= PICKS; n++) { st(); nameNow(r, again, 20); if (!strcmp(again, s_names[0])) break; if (n < PICKS) snprintf(s_names[n], 20, "%s", again); }
    Settings::rehearse(false);
    Settings::alleyAside(false);
    if (n > PICKS) n = PICKS;
    // Always in the same order, whatever it was set to: from the first by name in the walk's own ring.
    uint8_t lo = 0;
    for (uint8_t i = 1; i < n; i++) if (strcmp(s_names[i], s_names[lo]) < 0) lo = i;
    static const char* const FIRST[] = { "OFF", "SMALL", "ALL", "CARD", "PLAIN", "SMALLER PIXEL", "SMALLER", "NORMAL PIXEL", "LESS", "US EASTERN", "LIT CARDS", "ICONS" };
    bool got = false;
    for (const char* f : FIRST) for (uint8_t i = 0; i < n && !got; i++) if (!strcmp(s_names[i], f)) { lo = i; got = true; }
    char tmp[20];
    for (uint8_t k = 0; k < lo; k++) { memcpy(tmp, s_names[0], 20); memmove(s_names[0], s_names[1], (n - 1) * 20); memcpy(s_names[n - 1], tmp, 20); }
    s_namesN = n;
    return n;
}
// Steps round to `want`, saving once: on the last step only. A kind of text
// is two settings (its size, its face), so there every step is kept.
static void choose(SettingsRow r, const char* want) {
    const Step st = stepOf(r);
    char now[20];
    if (r == SettingsRow::BACKGROUND) Settings::leaveAlley();
    nameNow(r, now, sizeof now);
    if (!st || !strcmp(now, want)) return;
    if (isFontRow(r)) { for (uint8_t k = 0; k < PICKS && strcmp(now, want); k++) { st(); nameNow(r, now, sizeof now); } return; }
    Settings::rehearse(true);
    uint8_t k = 0;
    while (k < PICKS && strcmp(now, want)) { st(); k++; nameNow(r, now, sizeof now); }
    for (uint8_t i = 1; i < s_namesN; i++) st();     // round again, to the one before it
    Settings::rehearse(false);
    do { st(); nameNow(r, now, sizeof now); } while (strcmp(now, want) && k++ < 2 * PICKS);
}

// ---- the page as it stands: drawn from, and touched by ----
static const uint8_t CELLS = 20;
struct Lay {
    Geo g; int16_t w; uint8_t n, per, at, pages; bool help;
    SettingsRow row[CELLS]; uint8_t tile[TILES]; bool step[CELLS];
    int* scroll;                     // a page behind Settings: where it keeps its place
};
static Lay s_lay;
// The last button takes the room left over beside it: a field guide makes seven.
static int span(const Geo& g, int i, int n) { return i == n - 1 && s_lay.tile[i] == M_GUIDE ? g.cw * (g.cols - i % g.cols) : g.cw; }
static bool front() { return s_sheet || (s_page == SettingsPage::MAIN && s_cat < 0); }
enum Hit : int8_t { NOTHING = -1, BACK = -2, HELP = -3, ON = -4, PREV = -5 };
static int qW()    { return s_lay.help ? (Theme::large() ? 72 : 46) : 0; }
static int moreW() { return s_lay.pages > 1 ? (s_lay.w - qW()) / 2 : 0; }
static int prevW() { return s_lay.pages > 2 ? moreW() / 3 : 0; }                 // past two pages there is a way back as well as on
static int hitAt(int x, int y) {     // a cell of this page, or one of Hit
    const Geo& g = s_lay.g;
    if (!g.cw) return NOTHING;
    if (y >= g.barY) return x < s_lay.w - qW() - moreW() ? BACK : x < s_lay.w - moreW() ? HELP : x < s_lay.w - moreW() + prevW() ? PREV : ON;
    if (y < (s_lay.scroll ? g.top - 6 : Theme::TITLE_ICON_BAND_H - 4)) return NOTHING;     // the title bar has its own buttons
    // The nearest one: a touch between two, or a hair above the first, still counts.
    int c = x / g.cw, r = y < g.top ? 0 : (y - g.top) / g.ch;
    if (c >= g.cols) c = g.cols - 1;
    if (r >= g.rows) r = g.rows - 1;
    int i = r * g.cols + c;
    if (s_sheet == S_MODES && i >= s_lay.n && s_lay.tile[s_lay.n - 1] == M_GUIDE) i = s_lay.n - 1;      // the wide one (span)
    return s_lay.at * s_lay.per + i < s_lay.n ? i : NOTHING;
}

// ---- drawing ----
static void box(TFT_eSPI& t, int x, int y, int w, int h, uint16_t fill, uint16_t edge) {
    t.fillRect(x, y, w, h, fill);
    t.drawRect(x, y, w, h, edge);
    chamferTop(t, x, x + w, y); chamferBottom(t, x, x + w, y + h);
}
static void fit(TFT_eSPI& t, const char* s, int room, bool big) {
    if (Theme::large()) { if (big) Theme::menuFontSized(t, 2); else { t.setTextFont(2); t.setTextSize(1); } }
    else { t.setTextFont(2); t.setTextSize(1); }
    if (t.textWidth(s) > room) { t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1); }
    if (t.textWidth(s) > room) t.setTextFont(1);
}
static bool under(int x, int y, int w, int h) { return s_px >= x && s_px < x + w && s_py >= y && s_py < y + h; }
static void bar(TFT_eSPI& t, const char* back) {
    const Geo& g = s_lay.g; const int w = s_lay.w, qw = qW(), more = moreW(), prev = prevW();
    const int y = g.barY + 1, h = g.barH - 3;
    t.fillRect(0, g.barY, w, g.barH, Theme::BG);
    auto btn = [&](int x, int bw, const char* s, uint16_t c, bool lit) {
        const bool dn = under(x, y, bw, h);
        if (Theme::buttonLooksOn()) { Theme::drawLookButton(t, x + 2, y, bw - 4, h, s, c, lit, dn); return; }
        const uint16_t f = lit || dn ? c : mix(c, Theme::BG, 18);
        box(t, x + 2, y, bw - 4, h, f, c);
        fit(t, s, bw - 10, true); t.setTextColor(lit || dn ? Theme::BG : c, f);
        t.setCursor(x + (bw - t.textWidth(s)) / 2, y + (h - t.fontHeight()) / 2); t.print(s);
    };
    btn(0, w - qw - more, back, Theme::CYAN, false);
    if (qw) btn(w - qw - more, qw, "?", Theme::AMBER, s_ask);
    if (prev) btn(w - more, prev, "<", pageColor(), false);
    if (more) { char m[16]; snprintf(m, sizeof m, prev ? "%d/%d >" : "MORE %d/%d >", s_lay.at + 1, s_lay.pages); btn(w - more + prev, more - prev, m, pageColor(), false); }
    t.setTextFont(1);
}
static void status(uint8_t c, char* b, size_t n) {
    b[0] = 0;
    char vb[24]; const char *l, *v = nullptr;
    switch (c) {
        case ALERTS:   if (Settings::offByHand()) { snprintf(b, n, "%u KINDS OFF", (unsigned)Settings::offByHand()); return; }
                       content(SettingsRow::DETECTION_FILTER, vb, sizeof vb, l, v); snprintf(b, n, "%s KINDS", v ? v : ""); return;
        case SQUACHY:  if (Settings::boringMode()) snprintf(b, n, "RESTING"); else { const char* o = Squachy::outfitName(); snprintf(b, n, "%s", strcmp(o, "NONE") ? o : "NO OUTFIT"); } return;
        case SCREEN:   content(Settings::serious() ? SettingsRow::BRIGHTNESS : SettingsRow::THEME, vb, sizeof vb, l, v); break;
        case M_HOME:   snprintf(b, n, "%s", s_modeNow == c ? Settings::alleyMode() ? "LEAVE THE ALLEY" : "ON NOW" : Settings::serious() ? "LEAVE SERIOUS" : "HOME"); return;
        case M_NEWS:   snprintf(b, n, "%s", s_modeNow == c ? "ON NOW" : "HIS TV SHOW"); return;
        case M_TERM:   snprintf(b, n, "%s", s_modeNow == c ? "ON NOW" : "JUST THE DATA"); return;
        case M_DESK:   snprintf(b, n, "%s", s_modeNow == c ? "ON NOW" : "TIME AND ALERTS"); return;
        case M_SERIOUS: snprintf(b, n, "%s", s_modeNow == c ? "ON NOW" : Settings::serious() ? "THE COUNTS" : "NO SQUACHY"); return;
        case M_RADIO:  snprintf(b, n, "%s", !GRID_SENSE || (GRID_SPEC && (s_nowMs / 2500) & 1) ? "SPECTRUM" : "HUMAN SENSING"); return;     // what is in there, in turn
        case M_GUIDE:  snprintf(b, n, "IN A JAM? (BETA)"); return;
        case R_SENSE:  snprintf(b, n, "FEEL PEOPLE MOVE"); return;
        case R_SPEC:   snprintf(b, n, "SEE THE AIRWAVES"); return;
        case TOOLS: {                                                      // what is in there, a word at a time
            static const char* const IN[] = {
#if GRID_SENSE
                "SENSING",
#endif
#if GRID_SPEC
                "SPECTRUM",
#endif
                "DESK CLOCK", "LOW POWER",
            };
#if defined(CYD_GPS) || defined(TWATCH_S3)      // the CYD's web version has no wardrive log to ask
            if (Wardrive::enabled()) { snprintf(b, n, "WARDRIVE ON"); return; }
#endif
            snprintf(b, n, "%s", IN[(s_nowMs / 2500) % (sizeof IN / sizeof IN[0])]); return;
        }
        case TROPHIES: snprintf(b, n, "%u CAUGHT", (unsigned)s_dexCaught); return;
        case SQUAD:    content(SettingsRow::SQUACHMESH, vb, sizeof vb, l, v); break;
        case WIFI:     if (OtaCore::availableVersion()[0]) { snprintf(b, n, "UPDATE!"); return; }
                       content(SettingsRow::WIFI_NETWORKS, vb, sizeof vb, l, v); break;
        default:       content(SettingsRow::SECURITY, vb, sizeof vb, l, v); snprintf(b, n, "PIN %s", v ? v : ""); return;
    }
    snprintf(b, n, "%s", v ? v : "");
    size_t k = strlen(b); while (k && (b[k - 1] == '>' || b[k - 1] == ' ')) b[--k] = 0;
}
static const float SQ_K = 1.6f; static const int SQ_Y = 26;      // Squachy in his own button: how big, and how much of him is below it
// The eight names in one size: the longest of them decides it.
static void nameFont(TFT_eSPI& t, int w, bool wide) {
    if (Theme::large()) for (int s = !wide && w > 180 ? 3 : 2; s > 1; s--) { Theme::menuFontSized(t, s); if (t.textWidth(NAME[TROPHIES]) < (wide ? w - 58 : w - 4)) return; }
    t.setTextFont(2); t.setTextSize(1);
}
static void tile(TFT_eSPI& t, uint8_t c, int x, int y, int w, int h, uint32_t now) {
    const uint16_t col = color(c);
    const bool dn = under(x, y, w, h);
    x += 2; y += 2; w -= 4; h -= 4;
    // Lit from below: the button's color rises out of the card.
    const int step = h > 120 ? 6 : 4;
    for (int j = 0; j < h; j += step) t.fillRect(x, y + j, w, j + step > h ? h - j : step, mix(col, Theme::TASKBAR, dn ? 55 : 4 + 34 * j / h));
    t.drawRect(x, y, w, h, dn ? Theme::WHITE : mix(col, Theme::BG, 75));
    chamferTop(t, x, x + w, y); chamferBottom(t, x, x + w, y + h);
    const bool dbl = w > s_lay.g.cw;          // the one that fills the row (span): laid out like the rest, in the middle
    const bool wide = (dbl ? s_lay.g.cw - 4 : w) > h * 3 / 2;          // held upright: the picture beside the words
    const bool him = c == SQUACHY || c == M_HOME, ser = Settings::serious();
    const char* name = !ser ? NAME[c] : c == M_HOME ? "NORMAL" : c == M_TERM ? "LIVE LOG" : c == M_SERIOUS ? "SUMMARY" : NAME[c];
    nameFont(t, dbl ? s_lay.g.cw - 4 : w, wide);
    const int nameH = t.fontHeight(), statH = Theme::large() ? 18 : 11;
    const int s = Theme::large() ? (h > 130 ? 4 : 3) : h < 56 ? 1 : h > 100 ? 3 : 2, is = 16 * s;
    const int bw = wide ? 0 : nameH + statH + 6;
    char st[24]; status(c, st, sizeof st);
    int in = 4;
    if (dbl && wide) {                        // the picture and its words, as one, in the middle
        int tw = t.textWidth(name) + 1;
        t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1);
        if (t.textWidth(st) > tw) tw = t.textWidth(st);
        in = (w - is - 5 - tw) / 2; if (in < 4) in = 4;
    }
    const int ix = wide ? x + in : x + (w - is) / 2, iy = wide ? y + (h - is) / 2 : y + (h - bw - is) / 2 + 1;
    if (him && !ser && (c == M_HOME || !Settings::boringMode())) {
        // Himself, in whatever he has on.
        const int cx = ix + is / 2, bot = wide ? y + h - 2 : y + h - bw + 1, top = wide && bot - is - 12 > y + 2 ? bot - is - 12 : y + 2;   // beside the words: no wider than a picture
        const BoxClip::Keep whole = BoxClip::in(t, x + 1, top, w - 2, bot - top);
        const float k = (float)(bot - top) * SQ_K / 100.0f;
        Squachy::drawWaving(t, cx, bot + (int)(SQ_Y * k), now, k);
        BoxClip::out(t, whole);
    } else {
        for (int p = 0; p < 2; p++) for (int j = 0; j < 16; j++) {
            const uint16_t ink = p ? mix(Theme::WHITE, col, 70 - 4 * j) : Theme::BG;
            uint16_t bits = GRID_ICON[c][j];
            for (int i = 0; bits; i++, bits <<= 1) if (bits & 0x8000) {
                int run = 1; while ((uint16_t)(bits << run) & 0x8000) run++;
                t.fillRect(ix + i * s + (p ? 0 : s), iy + j * s + (p ? 0 : s), run * s, s, ink);
                i += run - 1; bits <<= run - 1;
            }
        }
    }
    const int tx = wide ? ix + is + 5 : x + 2, tw = wide ? x + w - tx - 1 : w - 4;
    int ty = wide ? y + (h - nameH - statH) / 2 : y + h - bw + 3;
    nameFont(t, dbl ? s_lay.g.cw - 4 : w, wide);
    t.setTextColor(Theme::WHITE);
    if (c >= CATS && t.textWidth(name) >= tw) {      // a narrow one: the word that matters
        if (c == R_SENSE) name = "SENSING"; else if (c == M_DESK) name = "CLOCK"; else if (c == M_RADIO) name = "RADIO"; else if (c == M_GUIDE) name = "GUIDE";
    }
    if (c == M_SERIOUS && !ser && t.textWidth("SERIOUS MODE") < tw) name = "SERIOUS MODE";
    const int nx = wide ? tx : tx + (tw - t.textWidth(name)) / 2;
    t.setCursor(nx, ty); t.print(name); t.setCursor(nx + 1, ty); t.print(name);
    t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1);
    if (c >= CATS && t.textWidth(st) > tw) {   // the square watch: fewer words
        static const char* const SHORT[] = { "HOME", "HIS TV SHOW", "JUST DATA", "TIME, ALERTS", "NO SQUACHY", "SENSING", "IN A JAM?", "FINDS MOTION", "SEE AIRWAVES" };
        snprintf(st, sizeof st, "%s", SHORT[c - CATS]);
    }
    while (st[0] && t.textWidth(st) > tw) st[strlen(st) - 1] = 0;
    t.setTextColor(mix(Theme::WHITE, col, 35));
    t.setCursor(wide ? tx : tx + (tw - t.textWidth(st)) / 2, ty + nameH + 1); t.print(st);
}
struct Face { const char* label; const char* value; const char* step; ValueKind kind; bool opens, dim, dot, moving, round; DetectionType pic; uint16_t col; };
static void cardDraw(TFT_eSPI& t, const Face& f, int x, int y, int w, int h) {
    const uint16_t col = f.col;
    const bool dn = under(x, y, w, h), on = f.kind == ValueKind::SWITCH_ON && !f.dim, sw = f.kind == ValueKind::SWITCH_ON || f.kind == ValueKind::SWITCH_OFF;
    x += 2; y += 2; w -= 4; h -= 4;
    const uint16_t base = f.round ? MeshUi::face() : Theme::TASKBAR, fill = dn ? mix(col, base, 50) : on ? mix(col, base, 30) : base;
    s_rowFill = fill;
    if (f.round) t.fillRoundRect(x, y, w, h, 6, fill);
    else box(t, x, y, w, h, fill, dn ? Theme::WHITE : mix(col, Theme::BG, on ? 90 : 45));
    char v[24]; snprintf(v, sizeof v, "%s", f.value ? f.value : "");
    if (f.kind == ValueKind::PAGE) { size_t n = strlen(v); v[--n] = 0; while (n && v[n - 1] == ' ') v[--n] = 0; }
    int px = x + 6;
    if (f.pic != DetectionType::COUNT) { const int s = h / 4; Theme::drawTypeIcon(t, f.pic, px + s * 3 / 2, y + h / 2, s); px += s * 3 + 6; }
    const bool two = v[0] || f.step;
    const int room = x + w - 5 - px - (f.opens && !two ? 9 : 0);
    fit(t, f.label, room, w > 300);
    const int fh = t.fontHeight();
    const int ty = two ? y + h / 2 - fh + (fh > 8 ? 1 : -2) : y + (h - fh) / 2;
    t.setTextColor(f.dim ? Theme::W95_SHADOW : Theme::WHITE, fill);
    t.setCursor(px, ty); t.print(f.label);
    if (f.dot && t.textWidth(f.label) + 9 < room) t.fillRect(px + t.textWidth(f.label) + 4, ty + fh / 2 - 1, 4, 4, col);
    const int y2 = y + h / 2 + 1;
    if (f.step) {
        const int bh = h / 2 - 5, bw = w * 2 / 5 - 4;
        stepperButton(t, x + 4, y2, bw, bh, false, col); stepperButton(t, x + w - 4 - bw, y2, bw, bh, true, col);
        fit(t, f.step, w - 2 * bw - 10, false); t.setTextColor(col, fill);
        t.setCursor(x + (w - t.textWidth(f.step)) / 2, y2 + (bh - t.fontHeight()) / 2); t.print(f.step);
    } else if (sw) {
        int slide = 256;
        if (f.moving && s_nowMs - s_animAt < 120) slide = (int)((s_nowMs - s_animAt) * 256 / 120);
        const int sh = h / 2 - 5 > 24 ? 24 : h / 2 - 5;
        drawSwitch(t, px, y2, switchW(), sh, f.kind == ValueKind::SWITCH_ON, f.dim ? Theme::W95_SHADOW : col, slide);
    } else if (v[0]) {
        fit(t, v, room - (f.opens ? 9 : 0), true);
        t.setTextColor(f.dim ? Theme::W95_SHADOW : col, fill);
        t.setCursor(px, y2 + (h / 2 - 3 - t.fontHeight()) / 2); t.print(v);
    }
    if (f.opens) drawChevron(t, x + w - 6, two ? y2 + h / 4 - 2 : y + h / 2, col);
    t.setTextFont(1);
}
static void card(TFT_eSPI& t, SettingsRow r, int x, int y, int w, int h) {
    char vb[24], sv[8], nm[20]; const char *label = "", *value = nullptr;
    content(r, vb, sizeof vb, label, value);
    const bool pickable = stepOf(r) != nullptr, off = Settings::boringMode() && isSquachyOnlyRow(r);
    if (isFontRow(r)) { nameNow(r, nm, sizeof nm); value = nm; }
    Face f;
    f.label = label; f.value = off ? "terminal" : value; f.step = isStepperRow(r) ? stepperValue(r, sv, sizeof sv) : nullptr;
    const bool page = opensPage(r);
    f.kind = pickable || off || page ? ValueKind::TEXT : valueKind(value);
    f.opens = !off && (page || f.kind == ValueKind::PAGE || f.kind == ValueKind::BADGE || pickable || r == SettingsRow::OUTFIT || r == SettingsRow::WATCH_TARGET);
    f.dim = off; f.dot = !rowIsDefault(r); f.moving = r == s_animRow; f.pic = DetectionType::COUNT; f.col = pageColor(); f.round = false;
    cardDraw(t, f, x, y, w, h);
}
static void option(TFT_eSPI& t, SettingsRow r, const char* name, bool cur, int x, int y, int w, int h) {
    const uint16_t col = pageColor();
    const bool dn = under(x, y, w, h);
    x += 2; y += 2; w -= 4; h -= 4;
    if (r == SettingsRow::BUTTON_LOOK) {   // a style is drawn in itself
        uint8_t k = 0; while (k < Theme::LOOK_COUNT - 1 && strcmp(name, Theme::buttonLookName(k))) k++;
        if (cur) box(t, x, y, w, h, Theme::BG, Theme::WHITE);
        const int in = cur ? 4 : 2;
        Theme::drawLookButton(t, x + in, y + in, w - 2 * in, h - 2 * in, name, Theme::CYAN, cur, dn, k);
        return;
    }
    const uint16_t fill = cur ? col : dn ? mix(col, Theme::TASKBAR, 50) : Theme::TASKBAR;
    box(t, x, y, w, h, fill, cur || dn ? Theme::WHITE : mix(col, Theme::BG, 45));
    fit(t, name, w - 8, false);
    const Theme::Palette* p = nullptr;
    if (r == SettingsRow::THEME) for (uint8_t i = 0; i < Theme::PALETTE_COUNT; i++) if (!strcmp(name, Theme::kPalettes[i].name)) p = &Theme::kPalettes[i];
    const int fh = t.fontHeight(), ty = p ? y + h / 2 - fh + 1 : y + (h - fh) / 2;
    t.setTextColor(cur ? Theme::BG : Theme::WHITE, fill);
    t.setCursor(x + (w - t.textWidth(name)) / 2, ty); t.print(name);
    if (p) {   // a theme shows its own colors
        const uint16_t c[6] = { p->vaporPink, p->cyan, p->vaporPurple, p->amber, p->green, p->red };
        const int sw = 12, sx = x + (w - 6 * sw) / 2, sy = y + h / 2 + 3;
        t.fillRect(sx - 2, sy - 1, 6 * sw + 4, h / 2 - 8, p->bg);
        for (int i = 0; i < 6; i++) t.fillRect(sx + i * sw, sy + 1, sw - 1, h / 2 - 12, c[i]);
    }
    t.setTextFont(1);
}
static int rowsUsed() { const int left = s_lay.n - s_lay.at * s_lay.per; return ((left > s_lay.per ? s_lay.per : left) + s_lay.g.cols - 1) / s_lay.g.cols; }
static bool covers() { return rowsUsed() >= s_lay.g.rows; }      // no wallpaper shows: none need be drawn
static void ground(TFT_eSPI& t) {
    const int y0 = Theme::titleBarH();
    t.drawFastHLine(Theme::TITLE_ICON_W, y0, Theme::titleBarRightIconsX(s_lay.w) - Theme::TITLE_ICON_W, Theme::BG);   // the corner buttons end a row lower
    t.fillRect(0, y0 + 1, s_lay.w, (covers() ? s_lay.g.barY : s_lay.g.top + rowsUsed() * s_lay.g.ch + 1) - y0 - 1, Theme::BG);
}
static int pickBand(TFT_eSPI& t) { return isFontRow(s_pick) ? previewHeight(t, t.width()) + 4 : Theme::large() ? 54 : 34; }
static int radioBand() { return s_sheet != S_RADIO ? 0 : Theme::large() ? 24 : 14; }     // the line that says alerts pause
static void layout(TFT_eSPI& t, int w, int h) {
    Lay& l = s_lay;
    const bool fr = front(), pk = !fr && s_pick != SettingsRow::NONE;
    l.scroll = nullptr; l.w = (int16_t)w; l.help = !s_sheet && !fr;
    l.g = geo(t, w, h, fr ? radioBand() : pk ? pickBand(t) : 0, fr);
    l.per = (uint8_t)(l.g.cols * l.g.rows);
    SettingsRow rows[ROWS_MAX];
    l.n = fr ? tiles(l.tile) : pk ? s_namesN : cards(rows);
    l.pages = fr || !l.n ? 1 : (uint8_t)((l.n + l.per - 1) / l.per);
    uint8_t none = 0; uint8_t& at = fr ? none : pk ? s_pickAt : pageAt();
    if (at >= l.pages) at = 0;
    l.at = at;
    for (int i = 0; i < CELLS; i++) {
        const int k = at * l.per + i;
        l.row[i] = !fr && !pk && k < l.n ? rows[k] : SettingsRow::NONE;
        l.step[i] = isStepperRow(l.row[i]);
    }
}
static void draw(TFT_eSPI& t, uint32_t now, int w, int h) {
    const Geo& g = s_lay.g;
    const int left = s_lay.n - s_lay.at * s_lay.per;
    ground(t);
    if (front()) {
        if (s_sheet == S_RADIO) {
            t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1); t.setTextColor(Theme::AMBER, Theme::BG);
            const char* s = "Alerts pause while one of these is open"; if (t.textWidth(s) > w - 4) s = "Alerts pause while these are open";
            t.setCursor((w - t.textWidth(s)) / 2, titleTop() + 3); t.print(s);
        }
        for (uint8_t c = 0; c < s_lay.n; c++) { int x, y; cell(g, c, x, y); tile(t, s_lay.tile[c], x, y, span(g, c, s_lay.n), g.ch, now); }
        bar(t, "< BACK");
        return;
    }
    if (s_pick != SettingsRow::NONE) {
        char vb[24], cur[20]; const char *l, *v; content(s_pick, vb, sizeof vb, l, v); nameNow(s_pick, cur, sizeof cur);
        if (isFontRow(s_pick)) drawFontPreview(t, w + 4, titleTop() + 1, pickBand(t) - 2);
        else {
            fit(t, l, w - 12, true); t.setTextColor(pageColor(), Theme::BG); t.setCursor(6, titleTop() + 1); t.print(l);
            if (const RowHelp* hp = helpFor(s_pick)) {
                const int hy = titleTop() + 2 + t.fontHeight();
                t.setTextFont(Theme::large() ? 2 : 1); t.setTextSize(1); t.setTextColor(Theme::WHITE, Theme::BG);
                Ask::words(t, hp->one, 6, hy, w - 12, t.fontHeight() + 1, w < 300 ? 2 : 1, true);
            }
        }
        for (int i = 0; i < s_lay.per && i < left; i++) {
            const char* name = s_names[s_lay.at * s_lay.per + i];
            int x, y; cell(g, i, x, y);
            option(t, s_pick, name, !strcmp(name, cur), x, y, g.cw, g.ch);
        }
        bar(t, "< DONE");
        return;
    }
    for (int i = 0; i < s_lay.per && i < left; i++) { int x, y; cell(g, i, x, y); card(t, s_lay.row[i], x, y, g.cw, g.ch); }
    bar(t, "< BACK");
    if (s_why != SettingsRow::NONE) { s_peekRow = s_why; s_peekY = s_py < 0 ? h : s_py; drawPeek(t, w, h, *s_eng); s_peekRow = SettingsRow::NONE; }
}
static void title(char* s, size_t n) {
    if (s_ask) snprintf(s, n, "Tap one to see what it does");
    else if (front()) snprintf(s, n, "%s", s_sheet == S_RADIO ? "RADIO TOOLS" : s_sheet ? "PICK A MODE" : "SETTINGS");
    else if (s_page == SettingsPage::MAIN) snprintf(s, n, "SETTINGS > %s", NAME[s_cat]);
    else snprintf(s, n, "SETTINGS > %s", s_page == SettingsPage::FONTS ? "TEXT SIZE" : pageName(s_page));
}
// One level up. True when that is out of Settings, back to where it was opened.
static bool back() {
    s_ask = false;
    if (s_why != SettingsRow::NONE)  { s_why = SettingsRow::NONE; return false; }
    if (s_sheet == S_RADIO)          { s_sheet = s_radioFrom; return false; }
    if (s_sheet)                     { s_sheet = S_NONE; return true; }
    if (s_pick != SettingsRow::NONE) { closePick(); return false; }
    if (s_page != SettingsPage::MAIN) {
        const SettingsPage up = uiSettingsParentPage();
        if (up == SettingsPage::MAIN && s_cat < 0) return true;      // the desk's own button opened it straight here
        uiSettingsOpenPage(up);
        return false;
    }
    if (s_cat >= 0) { s_cat = -1; return false; }
    return true;
}
static SettingsRow s_chose = SettingsRow::NONE;
// A finished tap. Returns the row to act on, or NONE when it was the grid's own business; `out` when it is BACK out of Settings.
static SettingsRow tap(TFT_eSPI& t, int x, int y, bool& out) {
    out = false;
    const int i = hitAt(x, y);
    if (s_why != SettingsRow::NONE) { s_why = SettingsRow::NONE; return SettingsRow::NONE; }
    const bool fr = front(), pk = !fr && s_pick != SettingsRow::NONE;
    switch (i) {
        case NOTHING: return SettingsRow::NONE;
        case BACK:    out = back(); return SettingsRow::NONE;
        case HELP:    s_ask = !s_ask; return SettingsRow::NONE;
        case ON: case PREV: { uint8_t& at = pk ? s_pickAt : pageAt(); at = (uint8_t)((at + (i == ON ? 1 : s_lay.pages - 1)) % s_lay.pages); return SettingsRow::NONE; }
        default: break;
    }
    if (fr) {
        const uint8_t c = s_lay.tile[i];
#if defined(SENSE_CYD_APP)
        if (c == R_SENSE) return SettingsRow::SENSING;       // each says that detection stops, and asks
#endif
#if SQW_SPECTRUM
        if (c == R_SPEC)  return SettingsRow::SPECTRUM;
#endif
        if (c == M_RADIO) { s_sheet = S_RADIO; s_radioFrom = S_MODES; }
        else if (s_sheet == S_MODES) s_modeHit = c;
        else if (c == SQUAD) return SettingsRow::SQUACHMESH;
        else if (c < CATS) { s_cat = (int8_t)c; pageAt() = 0; }
        return SettingsRow::NONE;
    }
    if (pk) { 
        choose(s_pick, s_names[s_lay.at * s_lay.per + i]);
        if (s_pick == SettingsRow::TIME_ZONE) Settings::markTimeZoneChosen();
        s_chose = s_pick;
        return SettingsRow::NONE;
    }
    const SettingsRow r = s_lay.row[i];
    if (s_ask) { s_ask = false; s_why = r; s_py = y; return SettingsRow::NONE; }
    if (r == SettingsRow::RADIO_TOOLS) { s_sheet = S_RADIO; s_radioFrom = S_NONE; return SettingsRow::NONE; }
    if (uiSettingsRowIsOff(r)) return r;                     // TERMINAL MODE has it off: main.cpp says so
    if (const Step st = stepOf(r)) {
        if (openPick(r) > 2) {
            s_pick = r; s_pickAt = 0;
            char cur[20]; nameNow(r, cur, sizeof cur);
            const Geo pg = geo(t, s_lay.w, t.height(), pickBand(t), false);
            for (uint8_t k = 0; k < s_namesN; k++) if (!strcmp(s_names[k], cur)) s_pickAt = k / (pg.cols * pg.rows);
            return SettingsRow::NONE;
        }
        closePick();
        if (isFontRow(r)) { st(); return SettingsRow::NONE; }      // two choices: the other one
    }
    return r;
}
// Which way a stepper's card was pressed: its left half down, its right half up.
static int side(int x) { const int cw = s_lay.g.cw; return cw && x % cw < cw / 2 ? -1 : 1; }
// Every button on the page by number, for the boards that aim a cursor.
static int idAt(int x, int y) {
    const int i = hitAt(x, y);
    return i == NOTHING ? -1 : i < 0 ? 900 - i : s_lay.step[i] ? 2 * i + (side(x) > 0) : 2 * i;
}
// ---- aim, then lift ----
// What is under the finger lights while it is down, and the press is settled by
// where the finger was once it had landed: a resistive panel's first reading is
// taken before the finger is properly down and its last as it leaves, and both
// can be a row out. A gap shorter than 90 ms is the panel losing the finger,
// not the finger leaving.
struct Aim { int16_t x[6], y[6]; uint8_t n; bool down, wait; uint32_t seen; };
static Aim s_aim;
static int16_t mid(const int16_t* a, uint8_t n) {
    int16_t b[6]; for (uint8_t i = 0; i < n; i++) { int16_t v = a[i]; int j = i; while (j && b[j - 1] > v) { b[j] = b[j - 1]; j--; } b[j] = v; }
    return b[n / 2];
}
static bool aim(bool valid, bool landed, int x, int y, uint32_t now, int& ax, int& ay) {   // true: lifted, at ax, ay
    Aim& a = s_aim;
    if (a.wait) {                                   // the finger that opened this page has to leave it first
        if (valid) a.seen = now; else if (now - a.seen > 90) a.wait = false;
        if (a.wait) return false;
    }
    if (valid) {
        if (!a.down && !landed) return false;       // a finger that was down before this page was
        if (!a.down) { a.down = true; a.n = 0; }
        a.seen = now;
        if (a.n == 6) { memmove(a.x, a.x + 1, 10); memmove(a.y, a.y + 1, 10); a.n = 5; }
        a.x[a.n] = (int16_t)x; a.y[a.n] = (int16_t)y; a.n++;
        s_px = mid(a.x, a.n); s_py = mid(a.y, a.n);
        return false;
    }
    if (!a.down || now - a.seen < 90) return false;
    a.down = false;
    ax = s_px; ay = s_py; s_px = s_py = -1;
    return now - a.seen < 700;                      // longer: an alert took the screen from under it
}
static void letGo() { s_aim.down = false; s_aim.wait = true; s_px = s_py = -1; }
}  // namespace Grid

// ---- the pages behind Settings, on the same cards (ui_cards.h) ----
void uiCardsPage(TFT_eSPI& t, uint32_t now, const char* title, const char* sub, uint8_t pic, uint16_t col,
                 uint8_t n, UiCardGet get, int& at, bool wall) {
    using namespace Grid;
    const int w = t.width(), h = t.height();
    MeshUi::page(t, now, MeshUi::headH());
    MeshUi::header(t, title, sub, pic);
    s_nowMs = now;
    Lay& l = s_lay;
    Geo& g = l.g;
    g = geo(t, w, h, 0, false); l.w = (int16_t)w; l.help = false; l.n = n; l.scroll = &at;
    const bool big = Settings::bigButtons();
    g.top = (int16_t)(MeshUi::headH() + 3);
    if (wall) g.cols = big ? (w > h ? 3 : 2) : w >= 440 ? 5 : w >= 300 ? 4 : 3;
    const int body = g.bottom - g.top, least = big ? 78 : wall ? (Theme::large() ? 54 : w < 300 ? 42 : 50) : Theme::large() ? 54 : 38;
    const int need = (n + g.cols - 1) / g.cols, most = std::min<int>(CELLS / g.cols, wall ? need : 6);     // no taller than they need be
    g.rows = (int16_t)std::max(1, std::min(body / least, most));
    g.cw = (int16_t)(w / g.cols); g.ch = (int16_t)(body / g.rows);
    l.per = (uint8_t)(g.cols * g.rows); l.pages = (uint8_t)((n + l.per - 1) / l.per);
    if (at >= l.pages) at = 0;
    l.at = (uint8_t)at;
    for (int i = 0; i < CELLS; i++) l.step[i] = false;
    for (int i = 0; i < l.per && at * l.per + i < n; i++) {
        UiCard c; c.label = ""; c.value = nullptr; c.dim = false; c.step = false; c.pic = DetectionType::COUNT;
        get((uint8_t)(at * l.per + i), c);
        int x, y; cell(g, i, x, y);
        if (wall) {
            const bool on = c.value && !strcmp(c.value, "ON");
            MeshUi::device(t, { (int16_t)(x + 2), (int16_t)(y + 2), (int16_t)(g.cw - 4), (int16_t)(g.ch - 4) }, c.pic, c.label, col, on, under(x, y, g.cw, g.ch));
            if (!on) MeshUi::tag(t, x + g.cw - 5, y + 12, "OFF", Theme::VAPOR_PINK);
            continue;
        }
        l.step[i] = c.step;
        Face f; f.label = c.label; f.value = c.step ? nullptr : c.value; f.step = c.step ? c.value : nullptr;
        f.kind = valueKind(c.value); f.opens = f.kind == ValueKind::PAGE; f.dim = c.dim; f.dot = f.moving = false; f.pic = c.pic; f.col = col; f.round = true;
        if (f.kind == ValueKind::BADGE) f.kind = ValueKind::TEXT;
        cardDraw(t, f, x, y, g.cw, g.ch);
    }
    bar(t, "< BACK");
}
int uiCardsHit(int x, int y) {
    const int i = Grid::hitAt(x, y);
    return i >= 0 ? Grid::s_lay.at * Grid::s_lay.per + i : i == Grid::BACK ? UI_CARDS_BACK : -1;
}
bool uiCardsTurn(int x, int y) {
    const Grid::Lay& l = Grid::s_lay;
    const int i = Grid::hitAt(x, y);
    if (!l.scroll || (i != Grid::ON && i != Grid::PREV)) return false;
    *l.scroll = (*l.scroll + (i == Grid::ON ? 1 : l.pages - 1)) % l.pages;
    return true;
}
int  uiCardsSide(int x)      { return Grid::side(x); }
int  uiCardsId(int x, int y) { return Grid::idAt(x, y); }
bool uiCardsPress(bool valid, bool landed, int x, int y, uint32_t now, int& ax, int& ay) { return Grid::aim(valid, landed, x, y, now, ax, ay); }

// ---- for main.cpp ----
// MODE's menu, and which mode it was opened from. Taken: the one picked, once.
void uiSettingsGridModes(GridMode now) { Grid::s_sheet = Grid::S_MODES; Grid::s_modeNow = Grid::M_HOME + (uint8_t)now; }
GridMode uiSettingsGridModeTaken() { const uint8_t m = Grid::s_modeHit; Grid::s_modeHit = 0; return m ? (GridMode)(m - Grid::M_HOME) : GridMode::NONE; }
SettingsRow uiSettingsGridTap(TFT_eSPI& t, int x, int y, bool& out) { return Grid::tap(t, x, y, out); }
SettingsRow uiSettingsGridChose() { const SettingsRow r = Grid::s_chose; Grid::s_chose = SettingsRow::NONE; return r; }
bool uiSettingsGridBack() { return Grid::back(); }
uint8_t uiSettingsGridPlace() {
    using namespace Grid;
    return s_sheet ? 200 + s_sheet : s_pick != SettingsRow::NONE ? 100 + (uint8_t)s_page : s_page != SettingsPage::MAIN ? 50 + (uint8_t)s_page : (uint8_t)(s_cat + 1);
}
uint8_t uiSettingsGridDepth() {
    using namespace Grid;
    if (s_sheet) return s_sheet == S_RADIO ? 2 : 1;
    const uint8_t d = s_page == SettingsPage::MAIN ? s_cat >= 0 : uiSettingsParentPage() == SettingsPage::MAIN ? 2 : 3;
    return s_pick != SettingsRow::NONE ? d + 1 : d;
}
static void gridReset() {
    using namespace Grid;
    s_sheet = S_NONE; s_modeHit = 0; s_cat = -1; s_why = s_chose = SettingsRow::NONE; s_ask = false; closePick(); letGo();
}
static void gridOpened() { Grid::pageAt() = 0; }
static void gridResume() { Grid::s_why = SettingsRow::NONE; Grid::s_ask = false; Grid::letGo(); }
static bool gridBegin(TFT_eSPI& t, const DetectionEngine& eng) {      // false: the wallpaper would not be seen
    Grid::s_eng = &eng; Grid::s_t = &t;
    Grid::layout(t, t.width(), t.height());
    return !Grid::covers();
}
static void gridDraw(TFT_eSPI& t, uint32_t now) {
    char s[48]; Grid::title(s, sizeof s); Theme::titleStrip(t, s);
    Grid::draw(t, now, t.width(), t.height());
}
