// SquachWatch-CM0 -- tuner: a driver call in a helper process (see tuner.h).
#include "tuner.h"

#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

namespace {

struct Req { uint32_t a, b, c; };

// The helper: everything here is async-signal-safe (the parent has threads,
// so after fork only such calls are allowed).
[[noreturn]] void helperMain(int sock, int keepFd, cm0::TunerOp op, pid_t parent) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (getppid() != parent) _exit(0);   // the parent died before the prctl
    // Hold nothing but the socket and keepFd: a helper wedged in the kernel
    // must not keep the framebuffer, ALSA, the log or the packet socket.
    struct rlimit rl;
    int maxFd = 1024;
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY)
        maxFd = rl.rlim_cur < 65536 ? (int)rl.rlim_cur : 65536;
    for (int fd = 3; fd < maxFd; fd++)
        if (fd != sock && fd != keepFd) close(fd);
    for (;;) {
        Req q;
        const ssize_t n = recv(sock, &q, sizeof q, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n != (ssize_t)sizeof q) _exit(0);   // EOF: the parent is done with us
        const int32_t r = op(keepFd, q.a, q.b, q.c);
        if (send(sock, &r, sizeof r, MSG_NOSIGNAL) != (ssize_t)sizeof r) _exit(0);
    }
}

long monoMs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

// Give up on the helper: kill it, never wait (it may be stuck in the
// kernel, where SIGKILL waits for the call to return). One WNOHANG reap in
// case it did die; otherwise it is a zombie of ours until we exit.
void abandon(cm0::Tuner& t) {
    if (t.sock >= 0) { close(t.sock); t.sock = -1; }
    if (t.pid > 0) {
        kill(t.pid, SIGKILL);
        (void)waitpid(t.pid, nullptr, WNOHANG);
        t.pid = -1;
    }
}

}   // namespace

namespace cm0 {

bool tunerStart(Tuner& t, TunerOp op, int keepFd) {
    if (t.pid > 0) return true;
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sv) != 0) return false;
    const pid_t parent = getpid();
    const pid_t pid = fork();
    if (pid < 0) { close(sv[0]); close(sv[1]); return false; }
    if (pid == 0) {
        close(sv[0]);
        helperMain(sv[1], keepFd, op, parent);
    }
    close(sv[1]);
    t.pid = pid;
    t.sock = sv[0];
    t.hung = false;
    return true;
}

int tunerCall(Tuner& t, uint32_t a, uint32_t b, uint32_t c, int timeoutMs) {
    if (t.hung) return -ETIMEDOUT;
    if (t.sock < 0) return -EPIPE;
    const Req q = { a, b, c };
    ssize_t n;
    do n = send(t.sock, &q, sizeof q, MSG_NOSIGNAL); while (n < 0 && errno == EINTR);
    if (n != (ssize_t)sizeof q) { abandon(t); return -EPIPE; }
    const long deadline = monoMs() + timeoutMs;
    for (;;) {
        const long left = deadline - monoMs();
        if (left <= 0) { t.hung = true; abandon(t); return -ETIMEDOUT; }
        struct pollfd pfd = { t.sock, POLLIN, 0 };
        const int pr = poll(&pfd, 1, (int)left);
        if (pr < 0 && errno == EINTR) continue;
        if (pr == 0) continue;   // the deadline check above ends it
        int32_t r = 0;
        n = recv(t.sock, &r, sizeof r, MSG_DONTWAIT);
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n != (ssize_t)sizeof r) { abandon(t); return -EPIPE; }   // helper died
        return r;
    }
}

void tunerStop(Tuner& t) {
    if (t.hung || t.pid <= 0) { abandon(t); return; }
    close(t.sock);   // EOF: a healthy helper exits on its own
    t.sock = -1;
    for (int i = 0; i < 20; i++) {
        if (waitpid(t.pid, nullptr, WNOHANG) == t.pid) { t.pid = -1; return; }
        struct timespec ts = {0, 10 * 1000 * 1000};
        nanosleep(&ts, nullptr);
    }
    abandon(t);   // did not exit in 200 ms: treat as wedged
}

}   // namespace cm0
