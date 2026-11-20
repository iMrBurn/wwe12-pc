#pragma once
// 2.0 code regeneration (docs/rendu_2_0.md): with non_volatile_as_local, a function's r14-r31 / f14-f31 are
// C++ locals of the generated function, no longer in ctx. A hook that read its CALLER's r28-r31 from ctx would
// read a stale value. Such hooks now take the value from a small recorder hook (the caller's argument at its
// entry, or what the caller got back from a call at a known site) kept in a thread_local.
//
// While ctx is still right (step 1 build), Wwe12RegenCheck compares the recorded value with ctx: once per site
// "[regen] <site> ok" (the recorder was used), and a warning for each difference (the first 20). A difference
// in a step 1 build is a recorder bug; in a step 3 build ctx is expected to be stale.

#include <atomic>

#include "core/logging.h"

inline void Wwe12RegenCheck(std::atomic<bool> &seen, const char *site, uint32_t recorded, uint32_t from_ctx) {
  static std::atomic<int> s_diffs{0};
  if (recorded != from_ctx) {
    if (s_diffs.fetch_add(1) < 20)
      BD_WARN("[regen] {}: recorded {:08X}, ctx {:08X}", site, recorded, from_ctx);
  } else if (!seen.exchange(true)) {
    BD_INFO("[regen] {} ok ({:08X})", site, recorded);
  }
}
