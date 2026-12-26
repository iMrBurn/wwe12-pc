// Dev-only probe (compiled only with -DWWE12_DEV_PROBES; releases carry no hooks). Rendu 2.0, "two clocks"
// (docs/rendu_2_0.md, 2026-11-19).
//
// The game paces itself on the GUEST vblank: the SDK's "GPU VSync" thread ticks ~60 Hz on a CPU timer
// (MarkVblank), calls the game's graphics interrupt callback with source 0, and bumps the counter the
// WAIT_REG_MEM of SynchronizeToPresentationInterval waits on. Our Present then waits for the HOST vblank
// (FIFO V-sync of the real screen). If the two clocks run at slightly different rates, the phase between
// them drifts, and now and then a frame misses a host vblank (a > 20 ms frame) with CPU and GPU idle.
//
// This probe changes nothing. It timestamps:
//   - every guest vblank: the game's interrupt callback sub_82AAA830 with r3 == 0 (registered by
//     VdSetGraphicsInterruptCallback in sub_82AB5848: lis r10,-32085 / addi r3,r10,-22480);
//   - every host present (Wwe12ClockProbePresented, called by present.cpp after the swap chain present).
// Every 2 s, one "[clockprobe]" line: guest vblanks / s and their mean period, presents / s and their mean
// interval, and the phase "present - last guest vblank" (mean, min, max, and how much it moved from the
// first to the last present of the window). A stable phase = the clocks are locked (stop there); a phase
// that keeps sliding by about one period = two free clocks (go on with wwe12_native_present_sync).

#if defined(WWE12_DEV_PROBES)

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>

#include <rex/cvar.h>

#include "core/logging.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_clockprobe, false, "WWE12",
                    "Debug: log the phase between the game's (guest) vblank and our presents every 2 s.");

namespace {

using Clock = std::chrono::steady_clock;

double Ms(Clock::time_point t) {
  return std::chrono::duration<double, std::milli>(t.time_since_epoch()).count();
}

std::atomic<double> g_last_vblank_ms{0};  // host time of the last guest vblank

std::mutex g_m;

struct Window {
  double start_ms = 0;
  u32 vblanks = 0;
  double first_vblank_ms = 0, last_vblank_ms = 0;
  u32 presents = 0;
  double first_present_ms = 0, last_present_ms = 0;
  double phase_sum = 0, phase_min = 1e9, phase_max = -1e9, phase_first = 0, phase_last = 0;
  u32 late = 0;  // presents more than 20 ms after the previous one
} g_w;

void ReportLocked(double now) {
  Window &w = g_w;
  const double span_s = (now - w.start_ms) / 1000.0;
  if (span_s <= 0)
    return;
  const double vb_period =
      w.vblanks > 1 ? (w.last_vblank_ms - w.first_vblank_ms) / (w.vblanks - 1) : 0;
  const double pr_interval =
      w.presents > 1 ? (w.last_present_ms - w.first_present_ms) / (w.presents - 1) : 0;
  if (w.presents)
    BD_INFO("[clockprobe] guest vblanks {:.1f}/s (period {:.3f} ms) | presents {:.1f}/s (interval {:.3f} ms, "
            "{} over 20 ms) | phase present-vblank mean {:.2f} ms, min {:.2f}, max {:.2f}, first {:.2f} -> "
            "last {:.2f}",
            w.vblanks / span_s, vb_period, w.presents / span_s, pr_interval, w.late,
            w.phase_sum / w.presents, w.phase_min, w.phase_max, w.phase_first, w.phase_last);
  w = Window{};
  w.start_ms = now;
}

}  // namespace

// present.cpp, after the swap chain present of a shown frame.
void Wwe12ClockProbePresented() {
  if (!REXCVAR_GET(wwe12_clockprobe))
    return;
  const double now = Ms(Clock::now());
  const double vb = g_last_vblank_ms.load(std::memory_order_relaxed);
  std::lock_guard lock(g_m);
  Window &w = g_w;
  if (w.start_ms == 0)
    w.start_ms = now;
  if (w.presents && now - w.last_present_ms > 20.0)
    ++w.late;
  if (!w.presents)
    w.first_present_ms = now;
  w.last_present_ms = now;
  ++w.presents;
  if (vb > 0) {
    const double phase = now - vb;
    w.phase_sum += phase;
    w.phase_min = std::min(w.phase_min, phase);
    w.phase_max = std::max(w.phase_max, phase);
    if (w.presents == 1)
      w.phase_first = phase;
    w.phase_last = phase;
  }
  if (now - w.start_ms >= 2000.0)
    ReportLocked(now);
}

// The game's graphics interrupt callback: r3 = source (0 = vblank, 1 = command processor), r4 = device.
REX_EXTERN(__imp__sub_82AAA830);
extern "C" REX_FUNC(sub_82AAA830) {
  if (REXCVAR_GET(wwe12_clockprobe) && ctx.r3.u32 == 0) {
    const double now = Ms(Clock::now());
    g_last_vblank_ms.store(now, std::memory_order_relaxed);
    std::lock_guard lock(g_m);
    Window &w = g_w;
    if (w.start_ms == 0)
      w.start_ms = now;
    if (!w.vblanks)
      w.first_vblank_ms = now;
    w.last_vblank_ms = now;
    ++w.vblanks;
  }
  __imp__sub_82AAA830(ctx, base);
}

#endif  // WWE12_DEV_PROBES
