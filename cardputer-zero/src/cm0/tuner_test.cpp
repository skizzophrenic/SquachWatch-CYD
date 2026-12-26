// tuner unit test -- the helper-process call that the app can walk away
// from (tuner.h). The real failure (a driver call stuck in the kernel, state
// D) cannot be made in a test; what is pinned here is the caller's side of
// the contract: a call that never returns costs the caller its timeout and
// nothing more, and stopping a hung helper never waits on it.
//
//   make test
#include "tuner.h"
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { g_failures++; std::printf("FAIL: %s\n", msg); } \
    else std::printf("ok:   %s\n", msg); \
} while (0)

static long nowMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static int opSum(int, uint32_t a, uint32_t b, uint32_t c) { return (int)(a + b + c); }

// Write `a` to keepFd: proves the kept descriptor reaches the op.
static int opWriteKeep(int fd, uint32_t a, uint32_t, uint32_t) {
    const char ch = (char)a;
    return write(fd, &ch, 1) == 1 ? 0 : -errno;
}

// The wedged driver: never returns (a=1), or answers (a=0).
static int opHang(int, uint32_t a, uint32_t, uint32_t) {
    if (!a) return 7;
    for (;;) pause();
}

int main() {
    signal(SIGPIPE, SIG_DFL);   // a SIGPIPE anywhere must kill the test, not hide

    // -- 1: a healthy helper answers, several calls in a row.
    {
        cm0::Tuner t;
        CHECK(cm0::tunerStart(t, opSum, -1), "start: helper forked");
        CHECK(cm0::tunerCall(t, 1, 2, 3, 1000) == 6, "call: result comes back");
        CHECK(cm0::tunerCall(t, 2412, 0, 0, 1000) == 2412, "call: second call");
        CHECK(!t.hung, "call: not hung");
        const pid_t pid = t.pid;
        const long t0 = nowMs();
        cm0::tunerStop(t);
        CHECK(nowMs() - t0 < 500, "stop: healthy helper ends quickly");
        CHECK(kill(pid, 0) != 0 && errno == ESRCH, "stop: healthy helper reaped (no zombie)");
        CHECK(cm0::tunerCall(t, 1, 1, 1, 100) == -EPIPE, "call after stop: -EPIPE, no SIGPIPE");
    }
    // -- 2: keepFd survives the fd sweep in the helper.
    {
        int p[2];
        CHECK(pipe(p) == 0, "keep: pipe");
        cm0::Tuner t;
        CHECK(cm0::tunerStart(t, opWriteKeep, p[1]), "keep: start");
        CHECK(cm0::tunerCall(t, 'k', 0, 0, 1000) == 0, "keep: op wrote to keepFd");
        char ch = 0;
        CHECK(read(p[0], &ch, 1) == 1 && ch == 'k', "keep: byte arrived");
        cm0::tunerStop(t);
        close(p[0]); close(p[1]);
    }
    // -- 3: the 2026-11-30 freeze. A call that never returns costs the
    //       timeout, marks the tuner hung, and stop does not wait on it.
    {
        cm0::Tuner t;
        CHECK(cm0::tunerStart(t, opHang, -1), "hang: start");
        CHECK(cm0::tunerCall(t, 0, 0, 0, 1000) == 7, "hang: answers while healthy");
        long t0 = nowMs();
        const int r = cm0::tunerCall(t, 1, 0, 0, 300);
        const long took = nowMs() - t0;
        CHECK(r == -ETIMEDOUT, "hang: stuck call returns -ETIMEDOUT");
        CHECK(took >= 280 && took < 800, "hang: ... after its timeout, not before or long after");
        CHECK(t.hung, "hang: tuner marked hung");
        t0 = nowMs();
        CHECK(cm0::tunerCall(t, 0, 0, 0, 1000) == -ETIMEDOUT && nowMs() - t0 < 50,
              "hang: later calls fail at once (no new stuck call)");
        t0 = nowMs();
        cm0::tunerStop(t);
        CHECK(nowMs() - t0 < 50, "hang: stop returns at once");
        CHECK(t.sock < 0, "hang: socket closed");
    }
    // -- 4: the helper holds none of the parent's other descriptors (a
    //       wedged helper must not keep the framebuffer / ALSA / log open).
    {
        const int extra = open("/dev/null", O_RDONLY);
        cm0::Tuner t;
        CHECK(cm0::tunerStart(t, opSum, -1), "fds: start");
        char path[64];
        std::snprintf(path, sizeof path, "/proc/%d/fd/%d", (int)t.pid, extra);
        usleep(50 * 1000);   // the sweep runs before the first read
        CHECK(access(path, F_OK) != 0, "fds: parent's other fd is closed in the helper");
        cm0::tunerStop(t);
        close(extra);
    }

    // Reap anything left (the hung helper in 3 was SIGKILLed, not waited).
    while (waitpid(-1, nullptr, WNOHANG) > 0) {}
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
