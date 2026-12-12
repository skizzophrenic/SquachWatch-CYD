// SquatchWatch-CM0 -- the HUMAN SENSING radio's serial feed (see
// sense_serial.h). The splitter, the tick-driven state machine and the
// port probes, all on the UI thread: the only place the line grammar is
// implemented. No clocks in here -- every function takes `now` (millis,
// virtual in --shot/--selftest, real in a live run), the same clock the
// harness passes to wifiMonPump()/blePump().
#include "sense_serial.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/auxv.h>
#include <termios.h>
#include <unistd.h>

namespace {

int         s_fd = -1;
bool        s_live = false;        // senseFeedPreopen() ran: a live run may reprobe
bool        s_everLine = false;    // any line since boot (the "never heard" split)
bool        s_lost = false;        // the port went away; a reprobe reopens it
uint32_t    s_lastLineMs = 0;
uint32_t    s_openedAt = 0;        // the first tick that saw the port open
uint32_t    s_nextProbeMs = 0;
uint32_t    s_lostAtMs = 0;
char        s_path[128] = "";      // the port in use ("" = none)

// The line accumulator and its byte intake. A record is processed when its
// '\n' arrives; what it earned waits for the tick that stamps it (the
// inject carries no clock of its own -- the contract's clockless, by design).
uint8_t     s_acc[SENSE_BUF_MAX + 1];
size_t      s_accN = 0;
bool        s_pendingHeartbeat = false;
uint8_t     s_pendingTgts = 0;     // bitmask of the $T slots a record updated

// The stream's own bookkeeping (the --replay test's eye on the splitter).
uint32_t    s_reports = 0, s_targets = 0, s_ignored = 0, s_bad = 0, s_resync = 0;

SenseReport s_report;              // zeroed before the first line
SenseTarget s_tgts[4];
bool        s_tgtsSeen[4] = { false, false, false, false };
uint32_t    s_tgtsMs[4] = { 0, 0, 0, 0 };

// True when the binary holds capabilities: the env overrides are a
// developer channel, like the GPS's (getauxval, as gps_serial.cpp).
bool secure() { return getauxval(AT_SECURE) != 0; }

// The probe path: SQUACH_SENSE_DEV (any path) when it is honored, else the
// first /dev/ttyACM0..7 that opens and is a tty. ttyS0/serial0 is the Cap
// HAT's GPS UART and is never probed.
bool probePath(char* out, size_t cap) {
    const char* e = secure() ? nullptr : getenv("SQUACH_SENSE_DEV");
    if (e && *e) { snprintf(out, cap, "%s", e); return true; }
    for (int i = 0; i <= 7; i++) {
        char p[32];
        snprintf(p, sizeof p, "/dev/ttyACM%d", i);
        const int fd = ::open(p, O_RDWR | O_NONBLOCK | O_NOCTTY);
        if (fd < 0) continue;
        const bool tty = isatty(fd) != 0;
        ::close(fd);
        if (tty) { snprintf(out, cap, "%s", p); return true; }
    }
    return false;
}

// One candidate: raw 8N1, no line discipline, non-blocking (the S3's CDC
// streams 8N1 bytes; the termios is hygiene, kept best-effort).
int openProbe(const char* path) {
    const int fd = ::open(path, O_RDWR | O_NONBLOCK | O_NOCTTY | O_CLOEXEC);
    if (fd < 0 || !isatty(fd)) { if (fd >= 0) ::close(fd); return -1; }
    struct termios t;
    if (tcgetattr(fd, &t) == 0) {
        cfmakeraw(&t);
        t.c_cflag |= CLOCAL | CREAD;
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        tcsetattr(fd, TCSANOW, &t);
    }
    return fd;
}

struct Rec { bool heartbeat; uint8_t tgts; };   // tgts: bitmask, 1 << slot

// One '\n'-delimited record, from p (sense_serial.h: the resync rule -- a
// record that fails to parse is retried from its next '$').
Rec processRecord(const char* p) {
    if (!*p) return { false, 0 };   // a blank line: ignored, no heartbeat
    if (p[0] == '$' && p[1] == 'S') {
        if (senseParseLine(p, s_report)) { s_reports++; return { true, 0 }; }
        if (const char* q = strchr(p + 1, '$')) { s_resync++; return processRecord(q); }
        s_bad++; return { false, 0 };
    }
    if (p[0] == '$' && p[1] == 'T') {
        SenseTarget t;
        if (senseParseTarget(p, t)) {
            s_targets++;
            s_tgts[t.idx] = t;
            s_tgtsSeen[t.idx] = true;
            return { true, (uint8_t)(1u << t.idx) };
        }
        if (const char* q = strchr(p + 1, '$')) { s_resync++; return processRecord(q); }
        s_bad++; return { false, 0 };
    }
    if (p[0] == '$' && (p[1] == 'I' || p[1] == 'V')) { s_ignored++; return { true, 0 }; }
    if (p[0] == '#') {
        if (const char* q = strchr(p + 1, '$')) return processRecord(q);   // glued record
        s_ignored++; return { true, 0 };
    }
    // The next '$', never p: a record that starts with a bare '$' (an
    // interleaved or truncated record) would otherwise retry the same pointer
    // forever -- strchr(p) returns p. The 2026-11-30 live freeze.
    if (const char* q = strchr(p + 1, '$')) { s_resync++; return processRecord(q); }
    s_bad++; return { false, 0 };
}

void feedByte(uint8_t b) {
    if (b == '\n') {
        s_acc[s_accN] = 0;
        const Rec r = processRecord(reinterpret_cast<const char*>(s_acc));
        if (r.heartbeat) s_pendingHeartbeat = true;
        s_pendingTgts |= r.tgts;
        s_accN = 0;
        return;
    }
    if (b == '\r') return;   // tolerated, never emitted
    if (s_accN >= SENSE_BUF_MAX) { s_bad++; s_accN = 0; }   // no newline in 1 KB: drop it
    s_acc[s_accN++] = b;
}

}   // namespace

namespace cm0 {

bool senseFeedPreopen() {
    s_live = true;
    char path[128];
    if (probePath(path, sizeof path)) {
        const int fd = openProbe(path);
        if (fd >= 0) {
            s_fd = fd;
            s_lost = false;
            s_nextProbeMs = 0;
            snprintf(s_path, sizeof s_path, "%s", path);
            std::fprintf(stderr, "[sense] port %s\n", path);
            return true;
        }
    }
    std::fprintf(stderr, "[sense] no device (probed /dev/ttyACM0..7; SQUACH_SENSE_DEV overrides)\n");
    s_nextProbeMs = 0;   // the first tick probes
    return false;
}

void senseFeedClose() {
    if (s_fd >= 0) { ::close(s_fd); s_fd = -1; }
    s_live = false;      // stopLive(): no probing after the port is given back
}

void senseFeedTick(uint32_t now) {
    // 1. Drain the port (a 10 Hz stream is ~2 KB/s; 4 KB per 33 ms tick is plenty).
    if (s_fd >= 0) {
        uint8_t chunk[4096];
        const ssize_t n = ::read(s_fd, chunk, sizeof chunk);
        if (n > 0) {
            for (ssize_t i = 0; i < n; i++) feedByte(chunk[i]);
        } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            // The port died mid-read (an unplug): read says so at once
            // (EIO/ENODEV). A read of 0 is not a death on this kernel --
            // a non-blocking tty with no data pending says 0, not EAGAIN --
            // and a port that stays open but silent is caught by the loss
            // check below (SENSE_STALE_MS without a line).
            ::close(s_fd); s_fd = -1;
            s_lost = true;
            s_lostAtMs = now;
            s_nextProbeMs = now + SENSE_REPROBE_MS;
            std::fprintf(stderr, "[sense] device lost: %s is gone\n", s_path);
        }
    }
    // 2. The heartbeat this tick's bytes (or a test inject) earned: stamped
    //    at tick granularity, once.
    if (s_pendingHeartbeat) {
        s_lastLineMs = now;
        s_everLine = true;
        s_pendingHeartbeat = false;
        for (uint8_t i = 0; i < 4; i++)
            if (s_pendingTgts & (1u << i)) s_tgtsMs[i] = now;
        s_pendingTgts = 0;
    }
    if (s_fd >= 0 && !s_openedAt) s_openedAt = now;
    // 3. Loss: an open port with no heartbeat for SENSE_STALE_MS (or that
    //    never said a word at all).
    if (s_fd >= 0) {
        const uint32_t gap = s_everLine ? (now - s_lastLineMs) : (now - s_openedAt);
        if (gap >= SENSE_STALE_MS) {
            ::close(s_fd); s_fd = -1;
            s_lost = true;
            s_lostAtMs = now;
            std::fprintf(stderr, "[sense] device lost: %s\n",
                         s_everLine ? "no line for 5 s" : "never heard");
            s_nextProbeMs = now + SENSE_REPROBE_MS;
        }
    }
    // 4. Reprobe (a live run only): a lost or absent port, SENSE_REPROBE_MS
    //    apart; a success is fresh until it isn't.
    if (s_live && s_fd < 0 && (int32_t)(now - s_nextProbeMs) >= 0) {
        s_nextProbeMs = now + SENSE_REPROBE_MS;
        char path[128];
        if (probePath(path, sizeof path)) {
            const int fd = openProbe(path);
            if (fd >= 0) {
                s_fd = fd;
                s_lost = false;
                s_openedAt = now;
                s_lastLineMs = now;
                snprintf(s_path, sizeof s_path, "%s", path);
                if (s_everLine)
                    std::fprintf(stderr, "[sense] device back after %u s\n",
                                 (unsigned)((now - s_lostAtMs) / 1000));
                else
                    std::fprintf(stderr, "[sense] port %s\n", path);
            }
        }
    }
}

void senseFeedTestInject(const uint8_t* data, size_t n) {
    for (size_t i = 0; i < n; i++) feedByte(data[i]);
}

const char* senseFeedPath() { return s_fd >= 0 ? s_path : ""; }
bool senseFeedPresent() { return s_fd >= 0; }
bool senseFeedFresh(uint32_t now) { return s_everLine && (now - s_lastLineMs) < SENSE_FRESH_MS; }
uint32_t senseFeedAgeMs(uint32_t now) { return s_everLine ? (now - s_lastLineMs) : UINT32_MAX; }
const SenseReport& senseFeedReport() { return s_report; }

bool senseFeedTarget(uint8_t idx, SenseTarget& out) {
    if (idx > 3 || !s_tgtsSeen[idx]) return false;
    out = s_tgts[idx];
    return true;
}

void senseFeedSend(const char* cmd) {
    if (s_fd < 0 || !cmd) return;
    const size_t n = std::strlen(cmd);
    const ssize_t w = ::write(s_fd, cmd, n);   // best effort: EAGAIN drops silently
    (void)w;
}

SenseScreenState senseScreenState(uint32_t now) {
    if (!s_everLine) return SenseScreenState::NoDevice;   // never heard (or never open, absent)
    if (s_lost) return SenseScreenState::Lost;
    const uint32_t age = now - s_lastLineMs;
    if (age < SENSE_FRESH_MS) return SenseScreenState::Live;
    if (age < SENSE_STALE_MS) return SenseScreenState::Stale;
    return SenseScreenState::Lost;
}

}   // namespace cm0
