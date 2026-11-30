// See pd_guarded_read.h. Outside Windows only.

#include "pd_guarded_read.h"

#if !defined(_WIN32)

#include <mutex>

#include <rex/exception_handler.h>

namespace pd::guard {
namespace {

// Called from the SDK's SIGSEGV handler, after its own handlers (MMIO and the like) declined
// the fault. Inside a guarded block: jump back to it.
bool JumpOut(rex::arch::Exception* /*ex*/, void* /*data*/) {
  Frame* frame = current;
  if (!frame) return false;
  current = nullptr;
  siglongjmp(frame->env, 1);
}

}  // namespace

void InstallOnce() {
  static std::once_flag once;
  std::call_once(once, [] { rex::arch::ExceptionHandler::Install(JumpOut, nullptr); });
}

}  // namespace pd::guard

#endif
