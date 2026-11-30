// Reads of guest memory that may land on an unmapped page (ported from GoldenEye's port).
//
// The Plume renderer reads guest memory at addresses the game hands it (texture, vertex and
// shader pointers). A bad one must cost a texture or a draw, not the game. On Windows that is
// __try / __except (the files are built with -fasync-exceptions). Elsewhere the same blocks use
// sigsetjmp: a handler in the SDK's exception chain (rex::arch::ExceptionHandler, which owns
// SIGSEGV) jumps back out of a faulting read inside a guarded block; any other fault goes on to
// the SDK's handling as before.
//
//   PD_GUARD_BEGIN
//     ... reads ...
//   PD_GUARD_FAULT
//     return false;   // a read faulted
//   PD_GUARD_END
//
// Guarded blocks may return or nest. Locals changed inside the block and read after a fault
// must be volatile (setjmp rules).
#pragma once

#if defined(_WIN32)

#define PD_GUARD_BEGIN __try {
#define PD_GUARD_FAULT \
  }                    \
  __except (EXCEPTION_EXECUTE_HANDLER) {
#define PD_GUARD_END }

#else

#include <csetjmp>
#include <csignal>

#include <pthread.h>

namespace pd::guard {

struct Frame {
  sigjmp_buf env;
};

// The innermost guarded block of this thread (none: faults are not ours).
inline thread_local Frame* current = nullptr;

// Puts the jump-out handler into the SDK's exception chain (once).
void InstallOnce();

// Leaves `current` as it was when the block ends, by return or by a fault.
struct Scope {
  Frame* previous;
  explicit Scope(Frame* p) : previous(p) {}
  ~Scope() { current = previous; }
};

// The fault arrived with SIGSEGV blocked (the handler's own mask); sigsetjmp(.., 0) skips the
// costly mask save, so unblock it again here.
inline void Unblock() {
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGSEGV);
  sigaddset(&set, SIGBUS);
  pthread_sigmask(SIG_UNBLOCK, &set, nullptr);
}

}  // namespace pd::guard

#define PD_GUARD_BEGIN                                      \
  {                                                         \
    pd::guard::InstallOnce();                               \
    pd::guard::Frame pd_guard_frame_;                       \
    pd::guard::Scope pd_guard_scope_(pd::guard::current);   \
    if (sigsetjmp(pd_guard_frame_.env, 0) == 0) {           \
      pd::guard::current = &pd_guard_frame_;
#define PD_GUARD_FAULT                                      \
    }                                                       \
    else {                                                  \
      pd::guard::current = pd_guard_scope_.previous;        \
      pd::guard::Unblock();
#define PD_GUARD_END \
    }                \
  }

#endif
