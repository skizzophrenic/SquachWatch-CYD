// SquachWatch-CM0 -- tuner: a driver call that may never return, run in a
// helper process so the app can walk away from it.
//
// 2026-11-30: the mt7921u oopsed mid-run (NULL deref in its rx worker, then
// in its own reset). The feed thread was inside an nl80211 SET_WIPHY at that
// moment and never came back (state D, in mt792x_unassign_vif_chanctx).
// Exit then hung on joining it -- and even without the join, Linux does not
// report a process as exited while one of its threads is stuck in the
// kernel, so the launcher (`sh -c squachd`) would wait forever anyway. A
// call made from another process can be abandoned: the helper is killed and
// never waited on, and squachd itself still exits.
//
// One request at a time over a SOCK_SEQPACKET socketpair (send with
// MSG_NOSIGNAL: a dead helper is an error, not a SIGPIPE). After fork the
// child closes every descriptor but its socket and `keepFd` (so a wedged
// helper holds no framebuffer, ALSA or log fd) and uses only async-signal-
// safe calls: the parent has threads.
#pragma once
#include <cstdint>
#include <sys/types.h>

namespace cm0 {

// Runs in the helper. Returns the result sent back (e.g. 0 / -errno).
// Must be async-signal-safe (no malloc, no stdio, no locks).
using TunerOp = int (*)(int keepFd, uint32_t a, uint32_t b, uint32_t c);

struct Tuner {
    pid_t pid = -1;
    int   sock = -1;     // the parent's end
    bool  hung = false;  // a call timed out; the helper was abandoned
};

// Fork the helper. `keepFd` (may be -1) stays open in it for `op`.
bool tunerStart(Tuner& t, TunerOp op, int keepFd);

// op(keepFd, a, b, c) in the helper. Returns its result; -ETIMEDOUT when no
// answer came within `timeoutMs` (the helper is then SIGKILLed, not waited
// on, and t.hung is set: every later call returns -ETIMEDOUT at once);
// -EPIPE when the helper is not running.
int tunerCall(Tuner& t, uint32_t a, uint32_t b, uint32_t c, int timeoutMs);

// End the helper. A healthy one exits on EOF and is reaped (SIGKILL after
// 200 ms); a hung one is not waited on. Returns at once either way.
void tunerStop(Tuner& t);

}   // namespace cm0
