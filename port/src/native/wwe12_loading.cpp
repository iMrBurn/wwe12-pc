// WWE '12: faster loading, the way nefariousjosiah's SvR 2009/2010 ports do it (same Yuke's engine).
//
// The engine's graphics object guards the D3D device with a lock the loader thread holds while it
// loads. The loader often calls sub_82819258: once the time since the last loading-screen frame
// (timebase ticks from +200, divided into milliseconds) reaches the budget at +196, it hands the
// device to the main thread for one frame and waits for it. Match loads set a 1 ms budget, so the
// loader worked about 1 ms per 16.7 ms frame: on the Xbox 360 the DVD drive was the bottleneck
// anyway, on PC the data is there at once and loading mostly waited for frames.
//
// The hook raises that budget for the call (never lowers it) and puts the game's value back after,
// so the loading screen still gets a frame every 1/60 s and the loader gets most of each frame.

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>

#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_INT32(wwe12_load_slice_ms, 12, "WWE12",
                     "Milliseconds the loader may work per loading-screen frame (the game uses 1 for "
                     "match loads; 0 keeps the game's value).")
    .range(0, 15);

REX_EXTERN(__imp__sub_82819258);

void Wwe12LoaderTick();  // wwe12_load_turbo.cpp

extern "C" REX_FUNC(sub_82819258) {
  Wwe12LoaderTick();
  const int slice = REXCVAR_GET(wwe12_load_slice_ms);
  const u32 budget_va = ctx.r3.u32 + 196;
  const float budget = bd::mem::load<float>(budget_va);
  if (slice <= 0 || budget >= float(slice)) {
    __imp__sub_82819258(ctx, base);
    return;
  }
  static std::atomic<u32> s_logged{0};
  if (s_logged.fetch_add(1, std::memory_order_relaxed) < 3)
    BD_INFO("[load] loader budget {} ms raised to {} ms", budget, slice);
  bd::mem::store<float>(budget_va, float(slice));
  __imp__sub_82819258(ctx, base);
  // Put the game's budget back, unless the game set a new one meanwhile.
  if (bd::mem::load<float>(budget_va) == float(slice))
    bd::mem::store<float>(budget_va, budget);
}

// ---- an answer that comes before its request is written
//
// sub_827DB078(object, name, heap) asks the loader thread for a file: it queues the request, then writes "not there yet"
// (+16 = 0). When the file is there (sub_827DAE48(data, size, object), on the loader's thread) +16 becomes 1. A file the
// loader still keeps in memory is answered in microseconds: when that falls between the two writes, the 1 is wiped and
// whoever waits for the object waits forever, nothing read any more. The Xbox 360 game has it too. Suspected in the
// endless loading of a Create a Story story (its library, kept from the editor, 2026-12-23; the same story started the
// next time). Here an answer that came during its own request is written again once the request is done.
REXCVAR_DEFINE_BOOL(wwe12_load_answer_fix, false, "WWE12",
                    "A file answered while its request is still being written is not lost (a rare endless loading).");

REX_EXTERN(__imp__sub_827DB078);
REX_EXTERN(__imp__sub_827DAE48);
REX_EXTERN(sub_827DA848);  // (request id) -> the loader's entry, 0 none; +100 its state (9: being answered, 11: done)

namespace {
struct Asking {
  uint32_t depth = 0;
  bool answered = false;
};
std::mutex g_asking_mutex;
std::map<uint32_t, Asking> g_asking;  // the objects whose request is being written
}  // namespace

extern "C" REX_FUNC(sub_827DB078) {
  const uint32_t object = ctx.r3.u32;
  if (!object || !ctx.r4.u32 || !REXCVAR_GET(wwe12_load_answer_fix)) {
    __imp__sub_827DB078(ctx, base);
    return;
  }
  {
    const std::lock_guard hold(g_asking_mutex);
    ++g_asking[object].depth;
  }
  __imp__sub_827DB078(ctx, base);
  // (an earlier request of the object may have been answered meanwhile: then the new one is still on its way)
  const PPCContext after = ctx;
  ctx.r3.u64 = object + 8;
  sub_827DA848(ctx, base);
  const uint32_t entry = ctx.r3.u32, state = entry ? bd::mem::load<uint32_t>(entry + 100) : 11;
  ctx = after;
  const std::lock_guard hold(g_asking_mutex);
  const auto it = g_asking.find(object);
  if (it->second.answered && (state == 9 || state == 11) && bd::mem::load<uint32_t>(object + 16) == 0) {
    bd::mem::store<uint32_t>(object + 16, 1u);
    REXLOG_INFO("[loader] an answer came before its request was written: kept (object {:08X})", object);
  }
  if (--it->second.depth == 0)
    g_asking.erase(it);
}

extern "C" REX_FUNC(sub_827DAE48) {
  const uint32_t object = ctx.r5.u32;
  bool during = false;
  if (object && REXCVAR_GET(wwe12_load_answer_fix)) {
    const std::lock_guard hold(g_asking_mutex);
    during = g_asking.count(object) != 0;
  }
  const uint32_t kind = during ? bd::mem::load<uint32_t>(object) : 0;
  __imp__sub_827DAE48(ctx, base);
  if (!during || ctx.r3.u32 == 1)  // (1: the object doesn't want to be marked)
    return;
  const std::lock_guard hold(g_asking_mutex);
  if (const auto it = g_asking.find(object); it != g_asking.end()) {
    it->second.answered = true;
  } else if (bd::mem::load<uint32_t>(object) == kind && bd::mem::load<uint32_t>(object + 16) == 0) {
    bd::mem::store<uint32_t>(object + 16, 1u);
    REXLOG_INFO("[loader] an answer came before its request was written: kept (object {:08X}, late)", object);
  }
}
