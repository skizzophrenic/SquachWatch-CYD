// SquachWatch-CYD — SQUACHWATCH THEATER: a real film from the SD card.
// See include/theater.h; reels are made by tools/theater/make_reel3.py.
#include "film_sound.h"
#include "theater.h"
#include "cold_ram.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#if defined(ESP_PLATFORM)
#include "frame_push.h"
#endif
#include <Preferences.h>
// SquachWatch Theater HD: the S3 boards with PSRAM and a card slot play JPEG
// reels (version 4) as well, decoded on their second core. Their builds list
// bitbank2/JPEGDEC (platformio.ini); every other board plays version 3 only.
#if !defined(SQW_THEATER_JPEG)
#if defined(ESP_PLATFORM) && (defined(SQW_S3) || defined(TAB5)) && defined(BOARD_HAS_PSRAM) && __has_include(<JPEGDEC.h>)
#define SQW_THEATER_JPEG 1
#else
#define SQW_THEATER_JPEG 0
#endif
#endif
#if SQW_THEATER_JPEG
#include <JPEGDEC.h>
#include <atomic>
#include <new>
#include "frame_push.h"   // SQW_FILM16: the picture goes to the push in full colour
#else
#define SQW_FILM16 0
#endif
#include "theater_find.h"
#include "film_jpeg.h"    // the same reels, by a decoder small enough for a board without PSRAM; every board's point-and-click pictures

// Fills {SEEN1}, {SEEN2} and {TAG} in a riff with what the board saw (ui_signal.cpp).
__attribute__((weak)) void theaterFill(char* s, size_t cap);

namespace Theater {
namespace {

#if defined(ESP_PLATFORM)
// The card shares the panel's wire on the plain CYD (sd_log.cpp): every
// read waits for the screen push and holds it off, as the log's do.
struct Bus { Bus() { FramePush::busWant(); FramePush::busLock(); } ~Bus() { FramePush::busUnlock(); } };
#else
struct Bus { };
#endif

#if SQW_THEATER_JPEG
// Protect the shared pairs while copying them; SD work and logging stay outside.
portMUX_TYPE s_reelMux = portMUX_INITIALIZER_UNLOCKED;
struct ReelGuard {
    ReelGuard() { portENTER_CRITICAL(&s_reelMux); }
    ~ReelGuard() { portEXIT_CRITICAL(&s_reelMux); }
};
#else
struct ReelGuard {};
#endif

constexpr uint32_t MAGIC = 0x4C525153u;   // "SQRL"
constexpr int RIFF_CAP = 400;
#if defined(TAB5)
constexpr int MAXW = 640;   // the Tab5 canvas is 640 wide: reels may fill it
#else
constexpr int MAXW = 400;
#endif

// What stays in memory while a reel is open is the riffs' times and where
// their words are in the .txt (8 bytes each), one riff's words at a time and
// where the next frame starts: a plain CYD with its card mounted has about
// 10 KB free, in pieces (2026-12-18).
struct Riff { uint32_t ms; uint16_t off; uint8_t who, len; int8_t cond; };   // cond: a game flag it needs (> 0) or needs unset (< 0)

char     s_base[104] = "";          // the reel's path without ".sqr"
uint16_t s_w = 0, s_h = 0;
uint8_t  s_fps = 12, s_step = 12;
bool     s_color = false;
bool     s_jpeg = false;           // a version 4 reel: a JPEG a frame (the S3 boards)
uint32_t s_n = 0, s_data = 0;
// The frames run one after another, each with its size in front, so playing
// is reading on: s_cur is the frame at s_curOff. s_lastI/s_lastOff: the one
// drawn last, for a show frame that comes round before the film's next.
uint32_t s_cur = 0, s_curOff = 0, s_lastOff = 0;
int32_t  s_lastI = -1;
// A game reel jumps about: where the clip it jumped to starts (its frame,
// and where that frame is in the file), so reading on starts there and not
// from the top. An offset of zero means no hint.
struct SeekHint { uint32_t frame, offset; };
SeekHint s_hint{};
SeekHint hintGet() { ReelGuard lock; return s_hint; }
void hintSet(uint32_t frame, uint32_t offset) {
    ReelGuard lock;
    s_hint = {frame, offset};
}
inline void hintSeek(uint32_t i) {
    const SeekHint h = hintGet();
    if (h.offset && h.frame <= i && (s_cur > i || s_cur < h.frame)) { s_cur = h.frame; s_curOff = h.offset; }
}
Riff*    s_riff = nullptr;
// The riff file's CLEAR spans (film ms): the back row ducks for them.
constexpr int CLEAR_CAP = 48;
uint32_t s_clr[CLEAR_CAP][2];
int      s_clrN = 0;
int      s_riffN = 0, s_cur_riff = -1;
char     s_line[100] = "";         // riff s_cur_riff's words
char     s_title[48] = "", s_year[12] = "", s_end[64] = "";
uint32_t s_us = 0, s_usRead = 0;
// The film's own words, as captions: <name>.cap beside the reel, one line
// each, "M:SS.s+D.d WORDS" (start, seconds on screen). Read a line at a time
// as the film plays, never all at once, so a feature's thousand lines cost
// no more than a short's: two lines in memory, the one showing and the next.
struct Cap { uint32_t at, end; char text[84]; };
Cap*     s_cap = nullptr;          // [0] showing (if s_capHave & 1), [1] next (if & 2); nullptr: the film has none
uint8_t  s_capHave = 0;
uint32_t s_capOff = 0, s_capLast = 0;
bool     s_capEof = false;
int      s_afd = -1;               // a point-and-click game's file (advOpen), in the same slot
char     s_apath[96] = "";
int      s_fd = -1;                // the reel, held open while it plays: one of the card's two slots
uint8_t  s_lut[256];               // grey: 4-bit shade x 4x4 dither cell -> RGB332, warm projector light

#if !defined(ESP_PLATFORM)
const char* dirPath() { const char* d = getenv("SQUACHSIM_THEATER"); return d && *d ? d : nullptr; }
#else
// Found once and kept. While there is none, looked for again at most once a
// minute: the show asks between every two segments.
const char* dirPath() {
    static char s_dir[56] = "/sd/theater";
    static bool found = false;
    static uint32_t at = 0;
    if (!found && (!at || millis() - at > 60000)) {
        at = millis() | 1;
        Bus bus;
        found = TheaterFind::find("/sd", s_dir, sizeof s_dir);
        if (found) Serial.printf("[theater] films in %s\n", s_dir);
    }
    return s_dir;
}
#endif

// The last reel played (its file name), kept across restarts, and the one
// the remote picked for next time.
char s_last[64] = "", s_pick[40] = "";
bool s_lastLoaded = false;
void loadLast() {
    if (s_lastLoaded) return;
    s_lastLoaded = true;
    Preferences pr;
    if (pr.begin("theater", true)) { pr.getString("last", s_last, sizeof s_last); pr.end(); }
}
void saveLast(const char* name) {
    if (!strcasecmp(name, s_last)) return;
    snprintf(s_last, sizeof s_last, "%s", name);
    Preferences pr;
    if (pr.begin("theater", false)) { pr.putString("last", s_last); pr.end(); }
}

uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
bool readAt(int fd, uint32_t at, void* buf, size_t n) {
    return lseek(fd, (off_t)at, SEEK_SET) == (off_t)at && read(fd, buf, n) == (ssize_t)n;
}

// ---- the picture: dither to the show's RGB332 --------------------------------------------------
const uint8_t BAYER4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
const uint8_t FADE[16] = { 0, 1, 2, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 };   // colour, in quarters, by shade
// 0..255 channels and a Bayer cell (0..15) to RGB332. (x / 4080 is a
// multiply and a shift: 52,000 of these a frame.)
inline uint8_t dith(int R, int G, int B, uint32_t cell) {
    if (R < 0) R = 0; else if (R > 255) R = 255;
    if (G < 0) G = 0; else if (G > 255) G = 255;
    if (B < 0) B = 0; else if (B > 255) B = 255;
    const uint32_t d = cell * 255u;
    constexpr uint32_t K = 16449;   // 2^26 / 4080, rounded up
    uint32_t r = ((R * 112u + d) * K) >> 26, g = ((G * 112u + d) * K) >> 26, b = ((B * 48u + d) * K) >> 26;
    if (r > 7) r = 7; if (g > 7) g = 7; if (b > 3) b = 3;
    return (uint8_t)(r << 5 | g << 2 | b);
}
void makeLut() {
    for (int v = 0; v < 16; v++)
        for (int c = 0; c < 16; c++) { const int y = v * 17; s_lut[v << 4 | c] = dith(y, y * 15 / 16, y * 13 / 16, c); }
}

// ---- the squeeze: a canonical Huffman code over MED residuals (make_reel3.py) ----------------
struct Huff { uint16_t first[16]; uint8_t count[16], off[16], sym[16]; };
void buildHuff(Huff& h, const uint8_t* lb) {
    uint8_t L[16];
    for (int k = 0; k < 8; k++) { L[2 * k] = lb[k] >> 4; L[2 * k + 1] = lb[k] & 15; }
    memset(&h, 0, sizeof h);
    int n = 0;
    for (int ln = 1; ln < 16; ln++) for (int s = 0; s < 16; s++) if (L[s] == ln) h.sym[n++] = (uint8_t)s;
    for (int s = 0; s < 16; s++) if (L[s]) h.count[L[s]]++;
    uint32_t code = 0; int o = 0;
    for (int ln = 1; ln < 16; ln++) { h.first[ln] = (uint16_t)code; h.off[ln] = (uint8_t)o; o += h.count[ln]; code = (code + h.count[ln]) << 1; }
}
// The frame's bytes come off the card a buffer at a time.
struct Rd { int fd; uint8_t* b; uint32_t cap, pos, fill, left, acc; int nb; bool bad; };
inline uint32_t byteIn(Rd& r) {
    if (r.pos >= r.fill) {
        if (!r.left) { r.bad = true; return 0; }
        const uint32_t want = r.left < r.cap ? r.left : r.cap;
        const uint32_t t0 = micros();
        const ssize_t got = read(r.fd, r.b, want);
        s_usRead += micros() - t0;
        if (got <= 0) { r.bad = true; r.left = 0; return 0; }
        r.fill = (uint32_t)got; r.pos = 0; r.left -= (uint32_t)got;
    }
    return r.b[r.pos++];
}
inline uint32_t symIn(const Huff& h, Rd& r) {
    uint32_t code = 0;
    for (int ln = 1; ln < 16; ln++) {
        if (!r.nb) { r.acc = byteIn(r); r.nb = 8; }
        code = code << 1 | ((r.acc >> --r.nb) & 1);
        const uint32_t d = code - h.first[ln];
        if (d < h.count[ln]) return h.sym[h.off[ln] + d];
    }
    r.bad = true; return 0;
}
// One row of 4-bit shades, predicted from the row above (nullptr: the first).
void unrow(const Huff& h, Rd& r, const uint8_t* prev, uint8_t* row, int w) {
    if (!prev) { uint32_t p = 8; for (int x = 0; x < w; x++) { p = (p + symIn(h, r)) & 15; row[x] = (uint8_t)p; } return; }
    row[0] = (uint8_t)((prev[0] + symIn(h, r)) & 15);
    for (int x = 1; x < w; x++) {
        const int A = row[x - 1], B = prev[x], C = prev[x - 1];
        const int mx = A > B ? A : B, mn = A > B ? B : A;
        const int p = C >= mx ? mn : C <= mn ? mx : A + B - C;
        row[x] = (uint8_t)((p + (int)symIn(h, r)) & 15);
    }
}

int whoOf(const char* s, int n) {
    static const char* const NAMES[5] = { "SQUACHY", "ROBOT", "VOID", "MEATY", "KITTENS" };
    for (int i = 0; i < 5; i++) if ((int)strlen(NAMES[i]) == n && !strncasecmp(s, NAMES[i], n)) return i;
    if (n == 5 && !strncasecmp(s, "M3@TY", 5)) return 3;
    return -1;
}

// "M:SS", "M:SS.s" or "H:MM:SS" into ms; -1 if it isn't a time.
long parseTime(const char* s, const char** end) {
    long parts[3] = { 0, 0, 0 }; int np = 0; long frac = 0, fdiv = 1;
    const char* p = s;
    while (np < 3) {
        if (*p < '0' || *p > '9') return -1;
        long v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
        parts[np++] = v;
        if (*p == ':') { p++; continue; }
        if (*p == '.') { p++; while (*p >= '0' && *p <= '9') { if (fdiv < 1000) { frac = frac * 10 + (*p - '0'); fdiv *= 10; } p++; } }
        break;
    }
    if (np < 2) return -1;
    long sec = 0; for (int i = 0; i < np; i++) sec = sec * 60 + parts[i];
    *end = p;
    return sec * 1000 + frac * 1000 / fdiv;
}

// Every line of the riff file, with where it starts in the file.
template <typename F> void eachLine(const char* path, F f) {
    Bus bus;
    const int fd = ::open(path, O_RDONLY);
    if (fd < 0) return;
    char chunk[256], line[160]; int L = 0; uint32_t at = 0, start = 0; bool over = false;
    for (;;) {
        const ssize_t got = read(fd, chunk, sizeof chunk);
        if (got <= 0) break;
        for (ssize_t i = 0; i < got; i++, at++) {
            const char c = chunk[i];
            if (c == '\n') { line[L] = 0; if (!over) f(line, L, start); L = 0; over = false; start = at + 1; continue; }
            if (L < (int)sizeof line - 1) line[L++] = c; else over = true;
        }
    }
    if (L && !over) { line[L] = 0; f(line, L, start); }
    ::close(fd);
}


// ---- a game: <name>.sqg beside the reel (tools/theater/make_game.py) ----------------------------
// The reel is every clip back to back. The game file, a line each:
//   N start_ms end_ms frame offset   a clip: where it is in the film and the file
//   A words                          the question when it stops
//   P to flag words                  a choice: the clip it goes to (flag 0: always there)
//   T secs to                        the choices are timed: too slow goes to clip `to`
//   X to                             no choice: straight on to clip `to`
//   F flag                           seeing this clip sets the flag (1..7)
//   E words                          an ending, by that name
//   S t0 t1 x y w h flag to words    a hidden tap spot (ms into the clip, film pixels)
//   D t0 t1 fail                     hold to hide from t0 to t1, or off to clip `fail`
//   R ending flag                    (before the first N) a run starts with the flag set
//                                    when this board has found that ending (-1: any)
// Only each clip's place is kept (20 bytes a clip); its words are read when it plays.
struct GIdx { uint32_t start, end, frame, off, line; int8_t endIdx; };
GIdx*    s_gi = nullptr;
int      s_gn = 0, s_gat = -1, s_gEnds = 0;
uint32_t s_gflags = 0;
int8_t   s_gheat = 0;
struct GHist { int8_t at; uint32_t flags; int8_t heat; };
GHist    s_ghist = { -1, 0, 0 };
bool     s_grewound = false;
uint32_t s_gseen = 0;            // the endings found on this board, for R lines
int8_t   s_grem[8][2];           // R lines: ending, flag
uint8_t  s_gremN = 0;
bool     s_gspots = false;
GameNode s_gnode;
char     s_gpath[96] = "";
void gameFree() { free(s_gi); s_gi = nullptr; s_gn = 0; s_gat = -1; s_gEnds = 0; s_gflags = 0; s_gheat = 0; s_ghist.at = -1; s_gpath[0] = 0; hintSet(0, 0); s_gremN = 0; s_gspots = false; }
void loadGame(const char* path) {
    gameFree();
    int n = 0;
    eachLine(path, [&](char* line, int, uint32_t) { if (line[0] == 'N' && line[1] == ' ') n++; });
    if (!n || n > 64) return;
    s_gi = (GIdx*)calloc(n, sizeof(GIdx));
    if (!s_gi) return;
    eachLine(path, [&](char* line, int L, uint32_t start) {
        if (line[0] == 'E' && line[1] == ' ' && s_gn > 0 && s_gi[s_gn - 1].endIdx < 0) { s_gi[s_gn - 1].endIdx = (int8_t)s_gEnds++; return; }
        if (line[0] == 'S' && line[1] == ' ') { s_gspots = true; return; }
        if (line[0] == 'R' && line[1] == ' ' && s_gn == 0 && s_gremN < 8) {
            int e = 0, f = 0;
            if (sscanf(line + 2, "%d %d", &e, &f) == 2 && f > 0 && f < 32 && e >= -1 && e < 32) { s_grem[s_gremN][0] = (int8_t)e; s_grem[s_gremN][1] = (int8_t)f; s_gremN++; }
            return;
        }
        if (line[0] != 'N' || line[1] != ' ' || s_gn >= n) return;
        GIdx& g = s_gi[s_gn];
        unsigned long a = 0, b = 0, f = 0, o = 0;
        if (sscanf(line + 2, "%lu %lu %lu %lu", &a, &b, &f, &o) != 4) return;
        g = { (uint32_t)a, (uint32_t)b, (uint32_t)f, (uint32_t)o, start + (uint32_t)L + 1, -1 };
        s_gn++;
    });
    if (s_gn != n) { gameFree(); return; }
    snprintf(s_gpath, sizeof s_gpath, "%s", path);
}
void upper(char* s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32; }

void loadRiffs(const char* path) {
    // once to count them (and read the title), once to keep them
    for (int pass = 0; pass < 2; pass++) {
        int n = 0;
        eachLine(path, [&](char* line, int L, uint32_t start) {
            while (L && (line[L - 1] == '\r' || line[L - 1] == ' ')) line[--L] = 0;
            if (line[0] == '#') {
                if (pass) return;
                const char* v = nullptr;
                if (!strncasecmp(line, "# TITLE:", 8)) { v = line + 8; while (*v == ' ') v++; snprintf(s_title, sizeof s_title, "%s", v); }
                else if (!strncasecmp(line, "# YEAR:", 7)) { v = line + 7; while (*v == ' ') v++; snprintf(s_year, sizeof s_year, "%s", v); }
                else if (!strncasecmp(line, "# END:", 6)) { v = line + 6; while (*v == ' ') v++; snprintf(s_end, sizeof s_end, "%s", v); }
                else if (!strncasecmp(line, "# CLEAR:", 8) && s_clrN < CLEAR_CAP) {
                    const char* q = line + 8; while (*q == ' ') q++;
                    const char* e2 = nullptr; const long a0 = parseTime(q, &e2);
                    if (a0 < 0) return;
                    while (*e2 == ' ') e2++;
                    const long a1 = parseTime(e2, &e2);
                    if (a1 > a0) { s_clr[s_clrN][0] = (uint32_t)a0; s_clr[s_clrN][1] = (uint32_t)a1; s_clrN++; }
                }
                return;
            }
            const char* e = nullptr;
            const long ms = parseTime(line, &e);
            if (ms < 0 || n >= RIFF_CAP) return;
            while (*e == ' ' || *e == '\t') e++;
            const char* w = e; while (*e && *e != ' ' && *e != '\t') e++;
            const int who = whoOf(w, (int)(e - w));
            while (*e == ' ' || *e == '\t') e++;
            if (who < 0 || !*e) return;
            int8_t cond = 0;   // "?3": only once flag 3 is set; "!3": only before
            if ((*e == '?' || *e == '!') && e[1] >= '0' && e[1] <= '9') {
                const bool neg = *e == '!'; const int f = atoi(e + 1);
                if (f > 0 && f < 32) cond = (int8_t)(neg ? -f : f);
                e++; while (*e >= '0' && *e <= '9') e++;
                while (*e == ' ' || *e == '\t') e++;
                if (!*e) return;
            }
            int len = (int)strlen(e);
            if (*e == '"') { e++; len--; if (len > 0 && e[len - 1] == '"') len--; }
            const uint32_t off = start + (uint32_t)(e - line);
            if (len <= 0 || off > 0xFFFF) return;
            if (len > (int)sizeof s_line - 1) len = (int)sizeof s_line - 1;
            if (pass) s_riff[n] = { (uint32_t)ms, (uint16_t)off, (uint8_t)who, (uint8_t)len, cond };
            n++;
        });
        if (!pass) {
            if (!n) return;
            s_riff = (Riff*)malloc(sizeof(Riff) * n);
            if (!s_riff) return;
        } else s_riffN = n;
    }
    // in time order, whatever order they were written in
    for (int i = 1; i < s_riffN; i++) { Riff r = s_riff[i]; int j = i; while (j > 0 && s_riff[j - 1].ms > r.ms) { s_riff[j] = s_riff[j - 1]; j--; } s_riff[j] = r; }
}

void path(char* out, size_t n, const char* ext) { snprintf(out, n, "%s%s", s_base, ext); }

}  // namespace

#if SQW_THEATER_JPEG
}  // namespace Theater
namespace Theater {
namespace {
// A JPEG reel, on the S3 boards. The second core does the work: a task
// pinned there reads a frame off the card, JPEGDEC turns it into RGB565
// blocks, and each block is dithered by table into the show's RGB332, in one
// of two pictures kept in PSRAM. The show's core only copies the finished
// picture into its frame, and asks for the next one while it draws this one.
JPEGDEC* s_jd = nullptr;
uint8_t* s_jbuf = nullptr; uint32_t s_jcap = 0;
// Three pictures: the one on screen, the one before it (which the push task
// may still be sending), and the one being made. In full colour (SQW_FILM16)
// they are RGB565 in wire order and go to the push as they are; otherwise
// RGB332, dithered, for the show to copy into its frame.
constexpr int PXB = SQW_FILM16 ? 2 : 1;
void*    s_jpic[3] = { nullptr, nullptr, nullptr }; uint32_t s_jpicCap = 0;
int      s_front = 0, s_prev = 1, s_tgt = 2;   // on screen, the one before, the one being made
volatile int32_t s_frontI = -1;        // its film frame
volatile int32_t s_backI = -1;         // the other picture's frame, once ready
volatile int32_t s_want = -1;          // the frame the task is making
// Publishes the worker's writes before the loop reuses its picture/file state.
std::atomic<bool> s_busy{false};
volatile bool    s_jbad = false;       // the reel stopped reading
TaskHandle_t     s_jtask = nullptr;
struct JpegStats { uint32_t us, frames; };
JpegStats s_jstats{};
uint32_t s_jat = 0;
void jpegStatsAdd(uint32_t us) {
    ReelGuard lock;
    s_jstats.us += us;
    s_jstats.frames++;
}
JpegStats jpegStatsTake() {
    ReelGuard lock;
    const JpegStats result = s_jstats;
    s_jstats = {};
    return result;
}
// RGB565 to dithered RGB332: each channel's bits for each of the 16 Bayer
// cells (2 KB), three looks and two ORs a pixel.
uint8_t s_lr[16][32], s_lg[16][64], s_lb[16][32];
bool s_lutJ = false;
void makeLutJ() {
    for (int c = 0; c < 16; c++) {
        for (int v = 0; v < 32; v++) { const int e = v << 3 | v >> 2; s_lr[c][v] = dith(e, 0, 0, c) & 0xE0; s_lb[c][v] = dith(0, 0, e, c) & 0x03; }
        for (int v = 0; v < 64; v++) { const int e = v << 2 | v >> 4; s_lg[c][v] = dith(0, e, 0, c) & 0x1C; }
    }
    s_lutJ = true;
}
int jpegDraw(JPEGDRAW* d) {
    const uint16_t* px = d->pPixels;
    int w = d->iWidth; if (d->x + w > s_w) w = s_w - d->x;
#if SQW_FILM16
    uint16_t* pic16 = (uint16_t*)d->pUser;
    for (int y = 0; y < d->iHeight; y++, px += d->iWidth) {
        const int Y = d->y + y;
        if (Y >= s_h || w <= 0) continue;
        // Little-endian out of the decoder, turned to the panel's (wire) order here.
        uint16_t* o = pic16 + (size_t)Y * s_w + d->x;
        for (int x = 0; x < w; x++) o[x] = __builtin_bswap16(px[x]);
    }
    return 1;
#endif
    uint8_t* pic = (uint8_t*)d->pUser;
    for (int y = 0; y < d->iHeight; y++, px += d->iWidth) {
        const int Y = d->y + y;
        if (Y >= s_h || w <= 0) continue;
        uint8_t* o = pic + (size_t)Y * s_w + d->x;
        const uint8_t* bay = BAYER4 + (Y & 3) * 4;
        for (int x = 0; x < w; x++) {
            const uint16_t v = px[x];
            const int c = bay[(d->x + x) & 3];
            o[x] = s_lr[c][v >> 11] | s_lg[c][v >> 5 & 63] | s_lb[c][v & 31];
        }
    }
    return 1;
}
// One frame into picture `pic`: false if the reel would not read.
bool makeFrame(uint32_t i, void* pic) {
    if (s_fd < 0) {
        char p[112]; path(p, sizeof p, ".sqr");
        s_fd = ::open(p, O_RDONLY);
        if (s_fd < 0) return false;
        s_cur = 0; s_curOff = s_data;
    }
    uint8_t sz[4];
    hintSeek(i);
    if (i < s_cur) { s_cur = 0; s_curOff = s_data; }
    while (s_cur < i) {   // frames the board was too slow for: skipped by their sizes
        if (!readAt(s_fd, s_curOff, sz, 4)) return false;
        s_curOff += 4 + rd32(sz); s_cur++;
    }
    const uint32_t at = s_curOff;
    if (!readAt(s_fd, at, sz, 4)) return false;
    const uint32_t size = rd32(sz);
    if (size < 64 || size > 512 * 1024) return false;
    if (size > s_jcap) {
        free(s_jbuf); s_jcap = 0;
        const uint32_t cap = (size + 16383) & ~16383u;   // grows in 16 KB steps, rarely
        // PSRAM: fast memory measured no quicker (33.4 against 33.7 ms, 2026-12-19) and costs 16 KB of it
        s_jbuf = (uint8_t*)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
        if (!s_jbuf) return false;
        s_jcap = cap;
    }
    if (!readAt(s_fd, at + 4, s_jbuf, size)) return false;
    s_cur = i + 1; s_curOff = at + 4 + size;
    bool ok = s_jd->openRAM(s_jbuf, (int)size, jpegDraw) != 0;
    if (ok) {
        s_jd->setPixelType(RGB565_LITTLE_ENDIAN);
        s_jd->setUserPointer(pic);
        ok = s_jd->decode(0, 0, 0) != 0;
        s_jd->close();
    }
    return ok;
}
void jpegTask(void*) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int32_t i = s_want;
        if (i < 0) { s_busy = false; continue; }
        const uint32_t t0 = micros();
        const bool ok = makeFrame((uint32_t)i, s_jpic[s_tgt]);
        if (ok) { s_backI = i; jpegStatsAdd(micros() - t0); }
        else s_jbad = true;
        s_busy = false;
        // A notification for the next frame may already be pending. Block
        // even then, so continuous playback leaves CPU0's idle/watchdog task
        // time to run, as the soundtrack's card worker does between reads.
        vTaskDelay(1);
    }
}
// A slow card is not permission to close a live file or free a live picture.
// Keep yielding until the worker has actually put the reel down. Never wait
// while holding the card/panel bus: the worker may need it to finish a read.
void jpegIdle() { while (s_busy.load(std::memory_order_acquire)) vTaskDelay(1); }
bool jpegStart() {
    const uint32_t pic = (uint32_t)s_w * s_h;
    if (pic > s_jpicCap) {
        jpegIdle();
        // The push task can still hold an RGB565 picture after the decoder
        // finishes; owning the bus alone does not mean that push has ended.
        FramePush::asyncWait();
        for (int k = 0; k < 3; k++) { free(s_jpic[k]); s_jpic[k] = nullptr; }
        s_jpicCap = 0;
        for (int k = 0; k < 3; k++) if (!(s_jpic[k] = heap_caps_malloc((size_t)pic * PXB, MALLOC_CAP_SPIRAM))) return false;
        s_jpicCap = pic;
    }
    if (!SQW_FILM16 && !s_lutJ) makeLutJ();
    if (!s_jd) {
        void* m = heap_caps_malloc(sizeof(JPEGDEC), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (!m) m = heap_caps_malloc(sizeof(JPEGDEC), MALLOC_CAP_SPIRAM);
        if (!m) return false;
        s_jd = new (m) JPEGDEC();
        Serial.printf("[theater] JPEG decoder: %u bytes\n", (unsigned)sizeof(JPEGDEC));
    }
    if (!s_jtask && xTaskCreatePinnedToCore(jpegTask, "reel", 4096, nullptr, 1, &s_jtask, 0) != pdPASS) { s_jtask = nullptr; return false; }
    return true;
}
void jpegAsk(int32_t i) { s_want = i; s_busy = true; xTaskNotifyGive(s_jtask); }
}  // namespace
#endif

bool ready() { return s_n != 0; }
uint32_t lengthMs() { return s_fps ? s_n * 1000u / s_fps : 0; }
int width() { return s_w; }
int height() { return s_h; }
const char* title() { return s_title; }
const char* year() { return s_year; }
const char* endLine() { return s_end[0] ? s_end : "AND THAT WAS A REAL FILM. A REAL OLD ONE."; }
uint32_t lastDecodeUs() { return s_us; }
uint32_t lastReadUs() { return s_usRead; }
const uint16_t* picture16() {
#if SQW_THEATER_JPEG && SQW_FILM16
    return s_jpeg && s_frontI >= 0 ? (const uint16_t*)s_jpic[s_front] : nullptr;
#else
    return nullptr;
#endif
}

void close() {
#if SQW_THEATER_JPEG
    jpegIdle();
    FramePush::asyncWait();
    s_frontI = s_backI = -1; s_jbad = false;
#endif
    free(s_cap); s_cap = nullptr; s_capHave = 0;
    if (s_fd >= 0) { Bus bus; ::close(s_fd); s_fd = -1; }
    FilmSound::close();
    s_n = 0; s_base[0] = 0;
    free(s_riff); s_riff = nullptr; s_riffN = 0; s_cur_riff = -1;
    s_clrN = 0;
    s_lastI = -1;
    gameFree();
}

static bool openNamed(const char* dir, const char* name);
bool open() {
    if (s_n) return true;
    const char* dir = dirPath();
    if (!dir) return false;
    Bus bus;
    DIR* d = opendir(dir);
    if (!d) {
        Serial.printf("[theater] no folder %s (errno %d); the card has:", dir, errno);
        if (DIR* r = opendir("/sd")) { for (struct dirent* e; (e = readdir(r)) != nullptr; ) Serial.printf(" %s", e->d_name); closedir(r); } else Serial.printf(" (root will not open either, errno %d)", errno);
        Serial.println();
        return false;
    }
    // The reels take turns, in name order: the one after the last one played
    // (kept in the settings, so a restart doesn't start the list over), or the
    // one picked on the remote's NOW SHOWING.
    loadLast();
    char name[64] = "", first[64] = "", picked[64] = "";
    for (struct dirent* e; (e = readdir(d)) != nullptr; ) {
        const size_t L = strlen(e->d_name);
        if (!(L > 4 && L < 64 && !strcasecmp(e->d_name + L - 4, ".sqr") && e->d_name[0] != '.')) continue;
        if (s_pick[0] && strlen(s_pick) == L - 4 && !strncasecmp(e->d_name, s_pick, L - 4)) snprintf(picked, sizeof picked, "%s", e->d_name);
        if (!first[0] || strcasecmp(e->d_name, first) < 0) snprintf(first, sizeof first, "%s", e->d_name);
        if (s_last[0] && strcasecmp(e->d_name, s_last) <= 0) continue;   // at or before the last one
        if (!name[0] || strcasecmp(e->d_name, name) < 0) snprintf(name, sizeof name, "%s", e->d_name);
    }
    closedir(d);
    s_pick[0] = 0;
    if (picked[0]) snprintf(name, sizeof name, "%s", picked);
    else if (!name[0]) snprintf(name, sizeof name, "%s", first);   // past the end: round again
    if (name[0]) saveLast(name);
    return openNamed(dir, name);
}

// A bumper: one of the reels in the theater folder's bumpers/ folder, at
// random (never the same one twice running). NEWSROOM plays them full
// screen between segments.
char s_bumpLast[64] = "";
// Which bumpers go where, by name: sw_* are the unhinged ones, [sw]'s own and
// a rare treat in the news (one bumper in eight); news_* air only in the news;
// the rest air in both. snd_ in a name (sw_snd_knock): only while it can be heard.
bool openBumper(uint32_t seed, bool sw) { return openBumperAs(seed, sw ? 2 : ((seed >> 4) % 8 == 0 ? 1 : 0)); }
// kind: 0 the news's everyday ones (no sw_), 1 only sw_, 2 [sw] (all but news_).
bool openBumperAs(uint32_t seed, int kind) {
    close();
    const char* dir = dirPath();
    if (!dir) return false;
    char sub[72]; snprintf(sub, sizeof sub, "%s/bumpers", dir);
    char pick[64] = "", only[64] = "";
    {   Bus bus;
        DIR* d = opendir(sub);
        if (!d) return false;
        int n = 0;
        for (struct dirent* e; (e = readdir(d)) != nullptr; ) {
            const size_t L = strlen(e->d_name);
            if (!(L > 4 && L < 40 && !strcasecmp(e->d_name + L - 4, ".sqr") && e->d_name[0] != '.')) continue;
            const bool isSw = !strncasecmp(e->d_name, "sw_", 3), isNews = !strncasecmp(e->d_name, "news_", 5);
            if (kind == 0 ? isSw : kind == 1 ? !isSw : isNews) continue;
            if (strcasestr(e->d_name, "snd_") && !FilmSound::bumperMay()) continue;   // nothing without its sound
            snprintf(only, sizeof only, "%s", e->d_name);
            if (!strcasecmp(e->d_name, s_bumpLast)) continue;
            n++;   // one in n: an even pick over the ones seen, in one pass
            seed = seed * 1103515245u + 12345u;
            if ((seed >> 8) % (uint32_t)n == 0) snprintf(pick, sizeof pick, "%s", e->d_name);
        }
        closedir(d);
    }
    if (!pick[0]) snprintf(pick, sizeof pick, "%s", only);   // just the one: it again
    if (!pick[0] && kind != 0) return openBumperAs(seed, 0);   // none of that kind: an everyday one
    if (!pick[0]) return false;
    snprintf(s_bumpLast, sizeof s_bumpLast, "%s", pick);
    return openNamed(sub, pick);
}

// dir/name (name with its .sqr): the reel opened, with its riffs, game and captions.
static bool openNamed(const char* dir, const char* name) {
    if (!name[0] || strlen(dir) + strlen(name) + 2 > sizeof s_base) return false;
    Bus bus;   // the card's lock, held right through (it nests)
    if (s_fd >= 0) { ::close(s_fd); s_fd = -1; }   // a reel still open would hold the one slot
    snprintf(s_base, sizeof s_base, "%s/%.*s", dir, (int)strlen(name) - 4, name);
    char p[112]; path(p, sizeof p, ".sqr");
    const int fd = ::open(p, O_RDONLY);
    if (fd < 0) { Serial.printf("[theater] cannot open %s (errno %d)\n", p, errno); s_base[0] = 0; return false; }
    uint8_t hd[32];
    const bool ok = read(fd, hd, 32) == 32 && rd32(hd) == MAGIC && (hd[4] == 3 || hd[4] == 4) && hd[5];
    ::close(fd);
    if (!ok) { Serial.printf("[theater] %s is not a reel this board plays: make it again with make_reel.py\n", name); s_base[0] = 0; return false; }
    s_jpeg = hd[4] == 4;
    s_fps = hd[5]; s_color = s_jpeg || (rd16(hd + 6) & 1) != 0; s_w = rd16(hd + 8); s_h = rd16(hd + 10);
    s_data = rd32(hd + 20); s_step = hd[24] ? hd[24] : 12;
    const uint32_t n = rd32(hd + 12);
    if (!n || !s_w || !s_h || s_w > MAXW || s_h > 480 || (s_w & 1) || (s_h & 1)) { s_base[0] = 0; return false; }
    makeLut();
    s_n = n; s_cur = 0; s_curOff = s_data; s_lastI = -1;
    // the title: the file's name until the riffs say otherwise
    snprintf(s_title, sizeof s_title, "%.*s", (int)strlen(name) - 4, name);
    for (char* q = s_title; *q; q++) { if (*q == '_' || *q == '-') *q = ' '; else if (*q >= 'a' && *q <= 'z') *q -= 32; }
    s_year[0] = 0; s_end[0] = 0;
    path(p, sizeof p, ".txt");
    loadRiffs(p);
    path(p, sizeof p, ".sqg");
    loadGame(p);
    path(p, sizeof p, ".cap");
    {   Bus bus; const int cf = ::open(p, O_RDONLY);
        if (cf >= 0) { ::close(cf); s_cap = (Cap*)malloc(2 * sizeof(Cap)); }
        s_capHave = 0; s_capOff = 0; s_capLast = 0; s_capEof = false; }
    FilmSound::open(s_base);
    Serial.printf("[theater] %s: %ux%u %s, %lu frames at %u fps (%lu s), %d riffs%s\n", name, s_w, s_h, s_jpeg ? "JPEG" : s_color ? "colour" : "grey", (unsigned long)s_n, s_fps,
                  (unsigned long)(lengthMs() / 1000), s_riffN, s_gn ? ", a game" : "");
    return true;
}

// ---- the reel's slot, lent out (theater.h) -----------------------------------------------
#if defined(BOARD_HAS_PSRAM)
bool reelPark() { return false; }   // two slots: nothing to lend (and the S3 decodes off s_fd on core 0)
void reelUnpark() {}
namespace { struct ReelPause { ReelPause() {} }; }
#else
static bool s_parked = false;
bool reelPark() {
    if (s_afd >= 0) { Bus bus; ::close(s_afd); s_afd = -1; return true; }   // a point-and-click: its next read opens it again
    if (s_fd < 0) return false;
    Bus bus; ::close(s_fd); s_fd = -1; s_parked = true;
    return true;
}
void reelUnpark() {
    if (!s_parked) return;
    s_parked = false;
    if (!s_base[0]) return;
    char p[112]; path(p, sizeof p, ".sqr");
    Bus bus;
    s_fd = ::open(p, O_RDONLY);   // where it was: every read of it gives its own offset
    if (s_fd < 0) Serial.printf("[theater] the reel did not reopen (errno %d)\n", errno);
}
// A scope that needs the slot: the reel steps aside and comes back as it ends.
namespace { struct ReelPause { bool p; ReelPause() : p(reelPark()) {} ~ReelPause() { if (p) reelUnpark(); } }; }
#endif

// A point-and-click game: one .sqa file. Not on the 1.14in panels, which have no room to point.
static bool isAdv(const char* n, size_t L) {
#if defined(STICKS3) || defined(CARDPUTER_ADV)
    (void)n; (void)L; return false;
#else
    return L > 4 && n[0] != '.' && !strcasecmp(n + L - 4, ".sqa");
#endif
}
int list(Listing* out, int max, int kind) {
    ReelPause rp;   // a MOVIES tap mid-film: the titles and the .sqg checks need the slot
    const char* dir = dirPath();
    if (!dir || !out || max <= 0) return 0;
    int n = 0;
    {   Bus bus;
        DIR* d = opendir(dir);
        if (!d) { Serial.printf("[theater] list: cannot open %s (errno %d)\n", dir, errno); return 0; }
        for (struct dirent* e; (e = readdir(d)) != nullptr; ) {
            const size_t L = strlen(e->d_name);
            const bool adv = isAdv(e->d_name, L);
            if (!(L > 4 && L - 4 < sizeof out->base && (adv || !strcasecmp(e->d_name + L - 4, ".sqr")) && e->d_name[0] != '.')) continue;
            Listing it = {};
            it.adv = it.game = adv;
            snprintf(it.base, sizeof it.base, "%.*s", (int)L - 4, e->d_name);
            if (!adv) {   char g[128]; snprintf(g, sizeof g, "%s/%s.sqg", dir, it.base);   // a game: its .sqg beside it
                const int gf = ::open(g, O_RDONLY); it.game = gf >= 0; if (gf >= 0) ::close(gf); }
            if (kind >= 0 && (int)it.game != kind) continue;   // the other tab's
            // in name order, the first max of them
            int at = n;
            while (at > 0 && strcasecmp(out[at - 1].base, it.base) > 0) at--;
            if (at >= max) continue;
            for (int j = (n < max ? n : max - 1); j > at; j--) out[j] = out[j - 1];
            out[at] = it;
            if (n < max) n++;
        }
        closedir(d);
    }
    // each one's title and year: the riff file's header, or the file name
    for (int i = 0; i < n; i++) {
        Listing& it = out[i];
        snprintf(it.title, sizeof it.title, "%s", it.base);
        for (char* q = it.title; *q; q++) { if (*q == '_' || *q == '-') *q = ' '; else if (*q >= 'a' && *q <= 'z') *q -= 32; }
        char p[128]; snprintf(p, sizeof p, "%s/%s%s", dir, it.base, it.adv ? ".sqa" : ".txt");
        Bus bus;
        const int fd = ::open(p, O_RDONLY);
        if (fd < 0) continue;
        if (it.adv) {   // its title is in the file: the header's last word says where
            uint8_t h[28]; char b[36] = "";
            if (read(fd, h, 28) == 28 && lseek(fd, rd16(h + 26), SEEK_SET) >= 0) { const ssize_t k = read(fd, b, sizeof b - 1); if (k > 0) { b[k] = 0; if (b[0]) snprintf(it.title, sizeof it.title, "%s", b); } }
            ::close(fd);
            for (char* q = it.title; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
            continue;
        }
        char buf[400];
        const ssize_t got = read(fd, buf, sizeof buf - 1);
        ::close(fd);
        if (got <= 0) continue;
        buf[got] = 0;
        for (char* line = buf; line && *line; ) {
            char* nl = strchr(line, '\n');
            if (nl) *nl = 0;
            for (char* q = line + strlen(line); q > line && (q[-1] == '\r' || q[-1] == ' '); ) *--q = 0;
            if (!strncasecmp(line, "# TITLE:", 8)) { const char* v = line + 8; while (*v == ' ') v++; if (*v) snprintf(it.title, sizeof it.title, "%s", v); }
            else if (!strncasecmp(line, "# YEAR:", 7)) { const char* v = line + 7; while (*v == ' ') v++; snprintf(it.year, sizeof it.year, "%s", v); }
            line = nl ? nl + 1 : nullptr;
        }
    }
    return n;
}

static COLD_RAM char s_scratch[1024];
COLD_CLEAR(s_scratch);
char* scratch(size_t* n) { if (n) *n = sizeof s_scratch; return s_scratch; }
void count(int* films, int* games) {
    ReelPause rp;
    int f = 0, g = 0;
    const char* dir = dirPath();
    if (dir) {
        Bus bus;
        DIR* d = opendir(dir);
        if (d) {
            for (struct dirent* e; (e = readdir(d)) != nullptr; ) {
                const size_t L = strlen(e->d_name);
                if (L < 44 && isAdv(e->d_name, L)) { g++; continue; }
                if (!(L > 4 && L < 64 && !strcasecmp(e->d_name + L - 4, ".sqr") && e->d_name[0] != '.')) continue;
                char p[128]; snprintf(p, sizeof p, "%s/%.*s.sqg", dir, (int)L - 4, e->d_name);   // a game: its .sqg beside it
                const int gf = ::open(p, O_RDONLY);
                if (gf >= 0) { ::close(gf); g++; } else f++;
            }
            closedir(d);
        }
    }
    if (films) *films = f;
    if (games) *games = g;
}

void pick(const char* base) {
    close();
    snprintf(s_pick, sizeof s_pick, "%s", base ? base : "");
}

bool game() { return s_gn > 0; }
int gameAt() { return s_gat; }
const GameNode* gameNode() { return s_gat >= 0 ? &s_gnode : nullptr; }
bool gameFlag(int f) { return f <= 0 || (f < 32 && (s_gflags >> f & 1)); }
int  gameHeat() { return s_gheat; }
int  gameEndings() { return s_gEnds; }
bool gameCanRewind() { return s_ghist.at >= 0 && !s_grewound; }
void gameSeen(uint32_t mask) { s_gseen = mask; }
bool gameHasSpots() { return s_gspots; }
bool gameGive(int f) {
    if (f <= 0 || f >= 32 || (s_gflags >> f & 1)) return false;
    s_gflags |= 1u << f;
    if (s_gat >= 0) {   // its choices again, with the new flag (where the film is reading stays put)
        const SeekHint hint = hintGet(); const int at = s_gat;
        gameGo(at, false);
        hintSet(hint.frame, hint.offset);
    }
    return true;
}
bool gameGo(int k, bool enter) {
    static uint8_t depth = 0;
    if (k < 0 || k >= s_gn || !s_gpath[0] || depth > 4) return false;
    if (k == 0 && enter) {   // the start: a new run, with what this board remembers
        s_gflags = 0; s_gheat = 0; s_ghist.at = -1; s_grewound = false;
        for (int i = 0; i < s_gremN; i++)
            if (s_grem[i][0] < 0 ? s_gseen != 0 : (s_gseen >> s_grem[i][0] & 1)) s_gflags |= 1u << s_grem[i][1];
    }
    const GIdx& g = s_gi[k];
    GameNode& d = s_gnode;
    memset(&d, 0, sizeof d);
    d.start = g.start; d.end = g.end; d.late = -1; d.next = -1; d.endIdx = g.endIdx; d.holdFail = -1;
    int checkAt = 0, checkTo = -1;
    for (int i = 0; i < 4; i++) d.to[i] = -1;
    // its lines, from just after its N to the next N
    ReelPause rp;   // the reel steps aside for the game file, once a clip
    Bus bus;
    const int fd = ::open(s_gpath, O_RDONLY);
    if (fd < 0) return false;
    if (lseek(fd, (off_t)g.line, SEEK_SET) == (off_t)g.line) {
        char* const buf = s_scratch; const ssize_t got = read(fd, buf, sizeof s_scratch - 1);
        buf[got > 0 ? got : 0] = 0;
        for (char* line = buf; line && *line; ) {
            char* nl = strchr(line, '\n');
            if (!nl && got == (ssize_t)sizeof s_scratch - 1) break;   // cut off: leave it
            if (nl) *nl = 0;
            for (char* q = line + strlen(line); q > line && (q[-1] == '\r' || q[-1] == ' '); ) *--q = 0;
            if (line[0] == 'N' && line[1] == ' ') break;
            const char* v = line + 2;
            if (line[0] == 'A') { snprintf(d.ask, sizeof d.ask, "%s", v); upper(d.ask); }
            else if (line[0] == 'E') { snprintf(d.ending, sizeof d.ending, "%s", v); upper(d.ending); }
            else if (line[0] == 'X') d.next = (int8_t)atoi(v);
            else if (line[0] == 'F') { const int f = atoi(v); if (enter && f > 0 && f < 32) s_gflags |= 1u << f; }
            else if (line[0] == 'H') { if (enter) { const int h = s_gheat + atoi(v); s_gheat = (int8_t)(h < 0 ? 0 : h > 9 ? 9 : h); } }
            else if (line[0] == 'C') sscanf(v, "%d %d", &checkAt, &checkTo);
            else if (line[0] == 'M') d.mash = (uint8_t)atoi(v);
            else if (line[0] == 'D') {
                unsigned long a = 0, b = 0; int f = -1;
                if (sscanf(v, "%lu %lu %d", &a, &b, &f) == 3 && b > a && f >= 0) { d.hold0 = (uint32_t)a; d.hold1 = (uint32_t)b; d.holdFail = (int8_t)f; }
            }
            else if (line[0] == 'S' && d.spots < 3) {
                unsigned long a = 0, b = 0; int x = 0, y = 0, w = 0, h = 0, f = 0, to = -1, used = 0;
                if (sscanf(v, "%lu %lu %d %d %d %d %d %d %n", &a, &b, &x, &y, &w, &h, &f, &to, &used) >= 8 && b > a && w > 0 && h > 0) {
                    GameNode::Spot& s = d.spot[d.spots++];
                    s.t0 = (uint32_t)a; s.t1 = (uint32_t)b; s.x = (int16_t)x; s.y = (int16_t)y; s.w = (int16_t)w; s.h = (int16_t)h;
                    s.flag = (uint8_t)(f > 0 && f < 32 ? f : 0); s.to = (int8_t)to;
                    snprintf(s.name, sizeof s.name, "%s", used > 0 ? v + used : ""); upper(s.name);
                }
            }
            else if (line[0] == 'T') { int sec = 0, to = -1; if (sscanf(v, "%d %d", &sec, &to) == 2) { d.timer = (uint8_t)sec; d.late = (int8_t)to; } }
            else if (line[0] == 'P' && d.picks < 4) {
                // P to need give heat words: need, the flags it needs (a mask)
                int to = -1, give = 0, heat = 0, used = 0; unsigned long need = 0;
                if (sscanf(v, "%d %lu %d %d %n", &to, &need, &give, &heat, &used) >= 4 && used > 0 && (s_gflags & (uint32_t)need) == (uint32_t)need) {
                    d.to[d.picks] = (int8_t)to; d.give[d.picks] = (uint8_t)give; d.heat[d.picks] = (int8_t)heat;
                    snprintf(d.pick[d.picks], sizeof d.pick[0], "%s", v + used); upper(d.pick[d.picks]);
                    d.picks++;
                }
            }
            line = nl ? nl + 1 : nullptr;
        }
    }
    ::close(fd);
    if (enter && checkTo >= 0 && checkAt > 0 && s_gheat >= checkAt) {   // too hot: this clip sends you elsewhere
        depth++; const bool ok = gameGo(checkTo, true); depth--; return ok;
    }
    s_gat = k;
    hintSet(g.frame, g.off);
    return true;
}
bool gamePick(int i) {
    const GameNode& d = s_gnode;
    if (s_gat < 0 || i < 0 || i >= d.picks) return false;
    s_ghist = { (int8_t)s_gat, s_gflags, s_gheat };
    if (d.give[i] > 0 && d.give[i] < 32) s_gflags |= 1u << d.give[i];
    const int h = s_gheat + d.heat[i]; s_gheat = (int8_t)(h < 0 ? 0 : h > 9 ? 9 : h);
    return gameGo(d.to[i], true);
}
bool gameRewind() {
    if (!gameCanRewind()) return false;
    const GHist h = s_ghist;
    s_gflags = h.flags; s_gheat = h.heat;
    if (!gameGo(h.at, false)) return false;
    s_gflags = h.flags; s_gheat = h.heat; s_grewound = true;
    return true;
}


namespace {
// The next caption line from s_capOff on, into c. false at the file's end.
bool capNext(Cap& c) {
    if (s_capEof) return false;
    char p[112]; path(p, sizeof p, ".cap");
    ReelPause rp;   // the reel steps aside, once a caption: with one slot its open failed and no caption ever showed (2026-12-21)
    Bus bus;
    const int fd = ::open(p, O_RDONLY);
    if (fd < 0) { s_capEof = true; return false; }
    char buf[192];
    for (int tries = 0; tries < 64; tries++) {   // past any comments and blank lines
        if (lseek(fd, (off_t)s_capOff, SEEK_SET) < 0) break;
        const ssize_t got = read(fd, buf, sizeof buf - 1);
        if (got <= 0) break;
        buf[got] = 0;
        char* nl = strchr(buf, '\n');
        if (!nl && got < (ssize_t)sizeof buf - 1) nl = buf + got;   // the last line, with no newline
        if (!nl) { s_capOff += (uint32_t)got; continue; }           // too long to be a caption: skip it
        *nl = 0; s_capOff += (uint32_t)(nl - buf) + 1;
        for (char* q = nl - 1; q >= buf && (*q == '\r' || *q == ' '); q--) *q = 0;
        if (buf[0] == '#' || !buf[0]) continue;
        const char* e = nullptr;
        const long at = parseTime(buf, &e);
        if (at < 0 || *e != '+') continue;
        // the duration: seconds with an optional tenth, after the '+'
        const char* d = e + 1; long ds = 0, df = 0, dv = 1;
        while (*d >= '0' && *d <= '9') ds = ds * 10 + (*d++ - '0');
        if (*d == '.') { d++; while (*d >= '0' && *d <= '9') { if (dv < 100) { df = df * 10 + (*d - '0'); dv *= 10; } d++; } }
        while (*d == ' ' || *d == '\t') d++;
        if (!*d) continue;
        c.at = (uint32_t)at; c.end = (uint32_t)at + (uint32_t)(ds * 1000 + df * 1000 / dv);
        snprintf(c.text, sizeof c.text, "%s", d);
        for (char* q = c.text; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
        ::close(fd);
        return true;
    }
    ::close(fd);
    s_capEof = true;
    return false;
}
}  // namespace

const char* captionAt(uint32_t ms) {
    if (!s_cap) return nullptr;
    if (ms + 1000 < s_capLast) { s_capHave = 0; s_capOff = 0; s_capEof = false; }   // the film went back: from the top
    s_capLast = ms;
    if (!(s_capHave & 2) && capNext(s_cap[1])) s_capHave |= 2;
    while ((s_capHave & 2) && s_cap[1].at <= ms) {
        s_cap[0] = s_cap[1]; s_capHave = 1;
        if (capNext(s_cap[1])) s_capHave |= 2;
    }
    return (s_capHave & 1) && ms < s_cap[0].end ? s_cap[0].text : nullptr;
}


namespace {
// The file, for the JPEG decoder: this frame's bytes and no further.
struct JIn { uint32_t left; int fd; };
int jpegFill(void* c, uint8_t* buf, int cap) {
    JIn& j = *(JIn*)c;
    const uint32_t n = j.left < (uint32_t)cap ? j.left : (uint32_t)cap;
    if (!n) return 0;
    const uint32_t t0 = micros();
    const ssize_t got = read(j.fd, buf, n);
    s_usRead += micros() - t0;
    if (got <= 0) { j.left = 0; return 0; }
    j.left -= (uint32_t)got;
    return (int)got;
}
// What dith() works out for a channel, by table: its bits of the RGB332 byte for
// each brightness plus colour plus the Bayer cell's push (-180..+560 of them).
struct ToneTab {
    static constexpr int LO = 232, N = 832;
    uint8_t r[N], g[N], b[N];
};
// Copied, with PUSH, into the lent rows for each frame, so a frame's look-ups do
// not lean on the flash cache. (It gained about 1 ms of 40 on the soak CYD.)
struct ToneRam { uint32_t push[4][4]; ToneTab t; };
constexpr uint8_t toneAt(int v, int top) { return (uint8_t)(v <= 0 ? 0 : v * top / 255 > top ? top : v * top / 255); }
// Built by the compiler, in flash (the classic boards' compiler is C++11: no loops in a constexpr).
template <int... I> struct Ix {};
template <class A, class B> struct Cat;
template <int... A, int... B> struct Cat<Ix<A...>, Ix<B...>> { typedef Ix<A..., ((int)sizeof...(A) + B)...> T; };
template <int N> struct Mk { typedef typename Cat<typename Mk<N / 2>::T, typename Mk<N - N / 2>::T>::T T; };
template <> struct Mk<1> { typedef Ix<0> T; };
template <int... I> constexpr ToneTab makeTone(Ix<I...>) {
    return ToneTab{ { (uint8_t)(toneAt(I - ToneTab::LO, 7) << 5)... }, { (uint8_t)(toneAt(I - ToneTab::LO, 7) << 2)... }, { toneAt(I - ToneTab::LO, 3)... } };
}
constexpr ToneTab TONE = makeTone(Mk<ToneTab::N>::T());
// Red, green and blue ride in one word, ten bits each, so a pixel is one sum and
// three look-ups. This step is still about 18 ms of a 40 ms frame at 280x210
// (the soak CYD, 2026-12-24); four ways of writing it all came out within 2 ms.
// These are the pushes for the four pixels of a 2x2
// square, by whether its row and its column are odd: cell * 255 / 112 for red
// and green, cell * 255 / 48 for blue.
constexpr uint32_t PUSH[4][4] = {
    { 0x00000000u, 0x0120482Au, 0x01B06C3Fu, 0x00902415u },
    { 0x0040100Au, 0x01605835u, 0x01F07C4Au, 0x00D0341Fu },
    { 0x0060180Fu, 0x0190643Au, 0x0220884Fu, 0x00F03C25u },
    { 0x00200805u, 0x0140502Fu, 0x01D07445u, 0x00B02C1Au } };
#pragma GCC push_options
#pragma GCC optimize("O2")
FJ_HOT void toneBlock(const ToneRam* tr, uint8_t* y, const uint8_t* cb, const uint8_t* cr) {
    if (!cb) {   // grey: the projector's warm light, as makeLut() has it
        for (int j = 0; j < 64; j++) { const int v = y[j]; y[j] = dith(v, v * 15 / 16, v * 13 / 16, BAYER4[(j >> 3 & 3) << 2 | (j & 3)]); }
        return;
    }
    constexpr uint32_t ONE = 1u << 20 | 1u << 10 | 1u, MID = (uint32_t)ToneTab::LO * ONE;
    const uint8_t* const tabR = tr->t.r; const uint8_t* const tabG = tr->t.g; const uint8_t* const tabB = tr->t.b;
    uint32_t tint[5];   // the square's colour, whole and as near black fades it (FADE)
    tint[0] = MID;
    for (int j = 0; j < 8; j++) {
        uint8_t* p = y + j * 32;
        for (int i = 0; i < 8; i++, p += 2) {
            const int u = *cb++ - 128, v = *cr++ - 128;
            const int ro = (359 * v) >> 8, go = -((88 * u + 183 * v) >> 8), bo = (454 * u) >> 8;
            tint[4] = MID + ((uint32_t)ro << 20) + ((uint32_t)go << 10) + (uint32_t)bo;
            const bool dark = p[0] < 64 || p[1] < 64 || p[16] < 64 || p[17] < 64;
            if (dark)
                for (int s = 1; s < 4; s++) tint[s] = MID + ((uint32_t)(ro * s >> 2) << 20) + ((uint32_t)(go * s >> 2) << 10) + (uint32_t)(bo * s >> 2);
            const uint32_t* const d = tr->push[(j & 1) << 1 | (i & 1)];
            #define FT_OUT(at, w) p[at] = (uint8_t)(tabR[(w) >> 20] | tabG[(w) >> 10 & 1023] | tabB[(w) & 1023]);
            const uint32_t Y0 = p[0], Y1 = p[1], Y2 = p[16], Y3 = p[17];
            if (!dark) {
                const uint32_t c = tint[4];
                const uint32_t w0 = c + d[0] + Y0 * ONE; FT_OUT(0, w0)
                const uint32_t w1 = c + d[1] + Y1 * ONE; FT_OUT(1, w1)
                const uint32_t w2 = c + d[2] + Y2 * ONE; FT_OUT(16, w2)
                const uint32_t w3 = c + d[3] + Y3 * ONE; FT_OUT(17, w3)
            } else {
                const uint32_t w0 = tint[Y0 < 64 ? Y0 >> 4 : 4] + d[0] + Y0 * ONE; FT_OUT(0, w0)
                const uint32_t w1 = tint[Y1 < 64 ? Y1 >> 4 : 4] + d[1] + Y1 * ONE; FT_OUT(1, w1)
                const uint32_t w2 = tint[Y2 < 64 ? Y2 >> 4 : 4] + d[2] + Y2 * ONE; FT_OUT(16, w2)
                const uint32_t w3 = tint[Y3 < 64 ? Y3 >> 4 : 4] + d[3] + Y3 * ONE; FT_OUT(17, w3)
            }
            #undef FT_OUT
        }
    }
}
#pragma GCC pop_options
#if !SQW_THEATER_JPEG
bool jpegSmall(uint32_t i, Sink sink, void* ctx, uint8_t* work, size_t workLen) {
    uint8_t* own = nullptr;
    if (!work || workLen < sizeof(ToneRam) + sizeof(FilmJpeg::FJ) + 512) {
        workLen = sizeof(ToneRam) + sizeof(FilmJpeg::FJ) + 512;
        own = (uint8_t*)malloc(workLen);
        if (!own) return false;
        work = own;
    }
    struct Free { uint8_t* p; ~Free() { free(p); } } freeIt{ own };
    Bus bus;
    if (s_fd < 0) {
        char p[112]; path(p, sizeof p, ".sqr");
        s_fd = ::open(p, O_RDONLY);
        if (s_fd < 0) return false;
        s_cur = 0; s_curOff = s_data; s_lastI = -1;
    }
    const uint32_t t0 = micros();
    s_usRead = 0;
    uint8_t sz[4];
    uint32_t at;
    if ((int32_t)i == s_lastI) at = s_lastOff;
    else {
        hintSeek(i);
        if (i < s_cur) { s_cur = 0; s_curOff = s_data; }
        while (s_cur < i) {
            if (!readAt(s_fd, s_curOff, sz, 4)) { ::close(s_fd); s_fd = -1; return false; }
            s_curOff += 4 + rd32(sz); s_cur++;
        }
        at = s_curOff;
    }
    if (!readAt(s_fd, at, sz, 4)) { ::close(s_fd); s_fd = -1; return false; }
    const uint32_t size = rd32(sz);
    if (size < 100 || size > 256 * 1024) { ::close(s_fd); s_fd = -1; return false; }
    s_usRead += micros() - t0;
    JIn in{ size, s_fd };
    ToneRam* const tr = (ToneRam*)work;
    memcpy(tr->push, PUSH, sizeof PUSH); memcpy(&tr->t, &TONE, sizeof TONE);
    const bool ok = FilmJpeg::decode(work + sizeof(ToneRam), workLen - sizeof(ToneRam), s_w, s_h, jpegFill, &in, sink, ctx,
                                     [tr](uint8_t* y, const uint8_t* cb, const uint8_t* cr) { toneBlock(tr, y, cb, cr); });
    s_lastI = (int32_t)i; s_lastOff = at; s_cur = i + 1; s_curOff = at + 4 + size;
    s_us = micros() - t0;
    return ok;
}
#endif
}  // namespace

// ---- a point-and-click game's file (ui_signal_adv.h) ---------------------------------------
// One .sqa: story, pictures and people. It takes the reel's place in the card's
// slot; whoever borrows the slot closes it, and the next read opens it again.
static bool advFd() { if (s_afd < 0 && s_apath[0]) s_afd = ::open(s_apath, O_RDONLY); return s_afd >= 0; }
bool advOpen(const char* base) {
    const char* dir = dirPath();
    advClose();
    if (!dir || !base || !base[0] || strlen(dir) + strlen(base) + 6 > sizeof s_apath) return false;
    ReelPause rp;
    Bus bus;
    snprintf(s_apath, sizeof s_apath, "%s/%s.sqa", dir, base);
    if (!advFd()) { s_apath[0] = 0; return false; }
    return true;
}
void advClose() { if (s_afd >= 0) { Bus bus; ::close(s_afd); s_afd = -1; } s_apath[0] = 0; }
uint32_t advSize() { Bus bus; if (!advFd()) return 0; const off_t n = lseek(s_afd, 0, SEEK_END); return n > 0 ? (uint32_t)n : 0; }
bool advRead(uint32_t off, void* buf, uint32_t n) {
    Bus bus;
    for (int go = 0; go < 2; go++) {   // a card that hiccuped: once more, from the top
        if (advFd() && lseek(s_afd, (off_t)off, SEEK_SET) == (off_t)off) {
            uint32_t got = 0;
            while (got < n) { const ssize_t k = read(s_afd, (uint8_t*)buf + got, n - got); if (k <= 0) break; got += (uint32_t)k; }
            if (got == n) return true;
        }
        if (s_afd >= 0) { ::close(s_afd); s_afd = -1; }
    }
    return false;
}
size_t advWork() { return sizeof(ToneRam) + sizeof(FilmJpeg::FJ) + 512; }
namespace { struct MIn { const uint8_t* p; uint32_t left; }; }
bool advPicture(const uint8_t* mem, uint32_t off, uint32_t len, int w, int h, Sink sink, void* ctx, uint8_t* work, size_t workLen,
                bool (*want)(void*, int, int, int, int), int stopY) {
    if (workLen < advWork()) return false;
    ToneRam* const tr = (ToneRam*)work;
    memcpy(tr->push, PUSH, sizeof PUSH); memcpy(&tr->t, &TONE, sizeof TONE);
    auto tone = [tr](uint8_t* y, const uint8_t* cb, const uint8_t* cr) { toneBlock(tr, y, cb, cr); };
    if (mem) {
        MIn in{ mem + off, len };
        return FilmJpeg::decode(work + sizeof(ToneRam), workLen - sizeof(ToneRam), w, h,
            [](void* c, uint8_t* buf, int cap) -> int { MIn& m = *(MIn*)c; const uint32_t n = m.left < (uint32_t)cap ? m.left : (uint32_t)cap; memcpy(buf, m.p, n); m.p += n; m.left -= n; return (int)n; },
            &in, sink, ctx, tone, want, stopY);
    }
    Bus bus;
    if (!advFd() || lseek(s_afd, (off_t)off, SEEK_SET) != (off_t)off) { if (s_afd >= 0) { ::close(s_afd); s_afd = -1; } return false; }
    JIn in{ len, s_afd };
    return FilmJpeg::decode(work + sizeof(ToneRam), workLen - sizeof(ToneRam), w, h, jpegFill, &in, sink, ctx, tone, want, stopY);
}

bool frame(uint32_t ms, Sink sink, void* ctx, uint8_t* work, size_t workLen) {
    if (!s_n) return false;
    uint32_t i = (uint32_t)((uint64_t)ms * s_fps / 1000);
    if (i >= s_n) i = s_n - 1;
#if SQW_THEATER_JPEG
    if (s_jpeg) {
        const uint32_t t0 = micros();
        if (!s_jtask || !s_jpicCap || (uint32_t)s_w * s_h > s_jpicCap) { if (!jpegStart()) return false; }
        if (s_jbad) { jpegIdle(); s_jbad = false; s_frontI = s_backI = -1; if (s_fd >= 0) { ::close(s_fd); s_fd = -1; } return false; }
        if (s_frontI > (int32_t)i + s_fps) s_frontI = -1;   // a game jumped back: what's up is from later
        if (!s_busy) {
            if (s_backI >= 0 && s_backI <= (int32_t)i && s_backI > s_frontI) {
                s_prev = s_front; s_front = s_tgt; s_tgt = 3 - s_prev - s_front;
                s_frontI = s_backI; s_backI = -1;
            }
            // ask for what's due: this frame if it isn't up yet, else the next one
            const int32_t next = s_frontI == (int32_t)i ? (int32_t)i + 1 : (int32_t)i;
            if (next < (int32_t)s_n && s_backI != next) jpegAsk(next);
        }
        s_usRead = 0;
        if (!SQW_FILM16 && s_frontI >= 0) sink(ctx, 0, 0, s_w, s_h, (const uint8_t*)s_jpic[s_front]);   // full colour: picture16()
        s_us = micros() - t0;
        if (millis() - s_jat >= 5000) {
            const JpegStats stats = jpegStatsTake();
            if (stats.frames) {
                Serial.printf("[theater] jpeg: %lu us a frame on the other core, %lu new frames in %lu s; on screen %ld of %lu\n", (unsigned long)(stats.us / stats.frames),
                              (unsigned long)stats.frames, (unsigned long)((millis() - s_jat) / 1000), (long)s_frontI, (unsigned long)i);
                s_jat = millis();
            }
        }
        return true;
    }
#endif
#if !SQW_THEATER_JPEG
    if (s_jpeg) return jpegSmall(i, sink, ctx, work, workLen);
#endif
    // Rows to decode into, then the read buffer: from the lent rows, or the heap.
    const int w = s_w, cw = w / 2;
    const size_t rowsB = (size_t)w * 4 + (size_t)cw * 4 + 16;
    uint8_t* own = nullptr;
    if (!work || workLen < rowsB + 512) {
        own = (uint8_t*)malloc(rowsB + 512);
        if (!own) return false;
        work = own; workLen = rowsB + 512;
    }
    uint8_t* yA = work; uint8_t* yB = yA + w; uint8_t* yC = yB + w; uint8_t* out = yC + w;
    uint8_t* uA = out + w; uint8_t* uB = uA + cw; uint8_t* vA = uB + cw; uint8_t* vB = vA + cw;
    uint8_t* rb = (uint8_t*)(((uintptr_t)(vB + cw) + 3) & ~(uintptr_t)3);
    const uint32_t rbLen = (uint32_t)((work + workLen - rb) & ~(size_t)511);
    struct Free { uint8_t* p; ~Free() { free(p); } } freeIt{ own };
    if (!rbLen) return false;

    Bus bus;
    if (s_fd < 0) {   // opened once; each frame reads on from the last, so no long seek
        char p[112]; path(p, sizeof p, ".sqr");
        s_fd = ::open(p, O_RDONLY);
        if (s_fd < 0) return false;
        s_cur = 0; s_curOff = s_data; s_lastI = -1;
    }
    const uint32_t t0 = micros();
    s_usRead = 0;
    uint8_t sz[4];
    uint32_t at;
    if ((int32_t)i == s_lastI) at = s_lastOff;   // the same frame again: the show is ahead of the film
    else {
        hintSeek(i);
        if (i < s_cur) { s_cur = 0; s_curOff = s_data; }
        while (s_cur < i) {   // frames the show was too slow for: skipped by their sizes
            if (!readAt(s_fd, s_curOff, sz, 4)) { ::close(s_fd); s_fd = -1; return false; }
            s_curOff += 4 + rd32(sz); s_cur++;
        }
        at = s_curOff;
    }
    if (!readAt(s_fd, at, sz, 4)) { ::close(s_fd); s_fd = -1; return false; }
    const uint32_t size = rd32(sz);
    if (size < 9 || size > 256 * 1024) { ::close(s_fd); s_fd = -1; return false; }
    s_usRead += micros() - t0;
    Rd r = { s_fd, rb, rbLen, 0, 0, size, 0, 0, false };
    uint8_t lb[8];
    Huff hy, hc;
    for (int k = 0; k < 8; k++) lb[k] = (uint8_t)byteIn(r);
    buildHuff(hy, lb);
    if (s_color) { for (int k = 0; k < 8; k++) lb[k] = (uint8_t)byteIn(r); buildHuff(hc, lb); }
    uint8_t* prev = nullptr;
    if (!s_color) {
        for (int y = 0; y < s_h && !r.bad; y++) {
            uint8_t* row = (y & 1) ? yB : yA;
            unrow(hy, r, prev, row, w);
            const uint8_t* bay = BAYER4 + (y & 3) * 4;
            for (int x = 0; x < w; x++) out[x] = s_lut[row[x] << 4 | bay[x & 3]];
            sink(ctx, 0, y, w, 1, out);
            prev = row;
        }
    } else {
        uint8_t *pu = nullptr, *pv = nullptr;
        const int st = s_step;
        for (int j = 0; j < s_h / 2 && !r.bad; j++) {
            // three Y rows go round: the pair being made, and the one above them
            const int pi = prev == yA ? 0 : prev == yB ? 1 : prev == yC ? 2 : 2;
            uint8_t* const bufs[3] = { yA, yB, yC };
            uint8_t* r0 = bufs[(pi + 1) % 3]; uint8_t* r1 = bufs[(pi + 2) % 3];
            unrow(hy, r, prev, r0, w); unrow(hy, r, r0, r1, w);
            uint8_t* u = (j & 1) ? uB : uA; uint8_t* v = (j & 1) ? vB : vA;
            unrow(hc, r, pu, u, cw); unrow(hc, r, pv, v, cw);
            for (int k = 0; k < 2; k++) {
                const uint8_t* row = k ? r1 : r0;
                const int y = 2 * j + k;
                const uint8_t* bay = BAYER4 + (y & 3) * 4;
                for (int x = 0; x < w; x++) {
                    // The darkest shades lose their colour: RGB332's first blue
                    // step is a third of the way up, so a near-black with any
                    // tint at all dithers to purple and green speckle.
                    const int f = FADE[row[x]];
                    const int Y = row[x] * 17, cb = (((int)u[x >> 1] - 8) * st * f) >> 2, cr = (((int)v[x >> 1] - 8) * st * f) >> 2;
                    out[x] = dith(Y + ((359 * cr) >> 8), Y - ((88 * cb + 183 * cr) >> 8), Y + ((454 * cb) >> 8), bay[x & 3]);
                }
                sink(ctx, 0, y, w, 1, out);
            }
            prev = r1; pu = u; pv = v;
        }
    }
    s_lastI = (int32_t)i; s_lastOff = at; s_cur = i + 1; s_curOff = at + 4 + size;
    s_us = micros() - t0;
    if (r.bad) { s_lastI = -1; s_cur = 0; s_curOff = s_data; return false; }
    return true;
}

bool clearAt(uint32_t ms) {
    for (int i = 0; i < s_clrN; i++) if (ms >= s_clr[i][0] && ms < s_clr[i][1]) return true;
    return false;
}

const char* riffAt(uint32_t ms, int* who) {
    if (!s_riffN) return nullptr;
    int i = -1;
    auto live = [](const Riff& q) { return !q.cond || (q.cond > 0) == gameFlag(q.cond > 0 ? q.cond : -q.cond); };   // a game's flagged lines
    for (int k = 0; k < s_riffN && s_riff[k].ms <= ms; k++) if (live(s_riff[k])) i = k;
    if (i < 0) return nullptr;
    const Riff& r = s_riff[i];
    uint32_t dur = 1400 + 65 * (uint32_t)r.len; if (dur < 2600) dur = 2600;
    int nx = i + 1; while (nx < s_riffN && !live(s_riff[nx])) nx++;
    if (nx < s_riffN && s_riff[nx].ms - 250 < r.ms + dur) dur = s_riff[nx].ms - 250 > r.ms ? s_riff[nx].ms - 250 - r.ms : 0;
    if (ms >= r.ms + dur) return nullptr;
    if (i != s_cur_riff) {   // its words, off the card, once
        s_cur_riff = i; s_line[0] = 0;
        char p[112]; path(p, sizeof p, ".txt");
        ReelPause rp;   // the reel steps aside for the line, once a riff
        Bus bus;
        const int fd = ::open(p, O_RDONLY);
        if (fd >= 0) {
            if (readAt(fd, r.off, s_line, r.len)) {
                s_line[r.len] = 0;
                for (char* q = s_line; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;   // the show's lines are in capitals
                if (strchr(s_line, '{') && theaterFill) theaterFill(s_line, sizeof s_line);   // {SEEN1}: the board's own scan
            } else s_line[0] = 0;
            ::close(fd);
        }
        if (!s_line[0]) s_cur_riff = -1;   // try again next frame
    }
    if (!s_line[0]) return nullptr;
    if (who) *who = r.who;
    return s_line;
}

}  // namespace Theater
