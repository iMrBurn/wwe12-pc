// Paint Tool probe (dev, off by default: --wwe12_paint_probe=true). Logos 20 -> 200 (docs/etude_slots_caw_logos_2_0.md,
// sections 12-13): which screen of the Paint Tool is up when a button is pressed - the GRID (where LB / RB will change
// the page) or the logo EDITOR (where they must not). One line per button press while the Paint Tool's manager runs:
// the manager's state (+28), its current sub-menu (+84), and how long ago each candidate grid / editor method last ran.
// Read only: nothing is changed in the game. To be removed (or kept as the page feature's log) once the test has spoken.

#include <atomic>
#include <chrono>

#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_paint_probe, false, "WWE12",
                    "Dev probe: log the Paint Tool's state on every button press (grid or logo editor?).");

namespace {
double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
std::atomic<u32> g_ptm{0};            // the Paint Tool's manager (sub_82911BE0's this), 0 when gone
std::atomic<double> g_ptm_t{0};       // when its update last ran
// Candidates (section 13): the 20-cell drawer of vtable 0x8205F408 (+64), the cell methods 829050F8 / 829051B8.
std::atomic<double> g_t[3] = {};
std::atomic<u32> g_obj[3] = {};
const char *kName[3] = {"82919868 (dessin 20 cases)", "829050F8 (case)", "829051B8 (case)"};
std::atomic<int> g_lines{0};
// The grid's own update (sub_82905738, vtable 0x8205F540: it runs the grid's state +284 - 1 delete, 3 / 5 copy...,
// 0 / 4 nothing): when it last ran, its object, its state. 2026-12-18 user's pass: LB / RB do nothing in the grid
// (bar A SELECT / B BACK / X DELETE / Y COPY) and are UNDO / REDO in the logo editor - so the page change must
// only ever act where the grid's update runs.
std::atomic<double> g_grid_t{0};
std::atomic<u32> g_grid{0};
std::atomic<int> g_grid_seen{-1};  // last "grid running" said in the log (-1 never)
void Mark(int i, u32 obj) {
  if (!REXCVAR_GET(wwe12_paint_probe))
    return;
  g_t[i] = Now();
  g_obj[i] = obj;
}
}  // namespace

REX_EXTERN(__imp__sub_82911BE0);
extern "C" REX_FUNC(sub_82911BE0) {
  if (REXCVAR_GET(wwe12_paint_probe)) {
    g_ptm = ctx.r3.u32;
    const double now = Now();
    g_ptm_t = now;
    const int running = now - g_grid_t.load() < 0.25 ? 1 : 0;
    if (running != g_grid_seen.exchange(running) && g_lines.fetch_add(1) < 400) {
      const u32 grid = g_grid.load();
      BD_INFO("[paint] {} (mise a jour de la grille {:08X}, etat grille {}, etat Paint Tool {})",
              running ? "GRILLE (sa mise a jour tourne)" : "PAS LA GRILLE (sa mise a jour ne tourne plus)", grid,
              grid ? bd::mem::try_load<u32>(grid + 284) : 0, bd::mem::try_load<u32>(ctx.r3.u32 + 28));
    }
  }
  __imp__sub_82911BE0(ctx, base);
}
REX_EXTERN(__imp__sub_82905738);
extern "C" REX_FUNC(sub_82905738) {
  if (REXCVAR_GET(wwe12_paint_probe)) {
    g_grid = ctx.r3.u32;
    g_grid_t = Now();
  }
  __imp__sub_82905738(ctx, base);
}
REX_EXTERN(__imp__sub_82919868);
extern "C" REX_FUNC(sub_82919868) {
  Mark(0, ctx.r3.u32);
  __imp__sub_82919868(ctx, base);
}
REX_EXTERN(__imp__sub_829050F8);
extern "C" REX_FUNC(sub_829050F8) {
  Mark(1, ctx.r3.u32);
  __imp__sub_829050F8(ctx, base);
}
REX_EXTERN(__imp__sub_829051B8);
extern "C" REX_FUNC(sub_829051B8) {
  Mark(2, ctx.r3.u32);
  __imp__sub_829051B8(ctx, base);
}

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): hides nothing.
u16 Wwe12PaintProbePad(u32 user, u16 buttons) {
  static u16 s_buttons[4] = {};
  if (user >= 4 || !REXCVAR_GET(wwe12_paint_probe))
    return 0;
  const u16 newly = u16(buttons & ~s_buttons[user]);
  s_buttons[user] = buttons;
  const double now = Now();
  if (!newly || now - g_ptm_t.load() > 0.5 || g_lines.load() > 400)
    return 0;
  g_lines.fetch_add(1);
  const u32 ptm = g_ptm.load();
  const u32 state = ptm ? bd::mem::try_load<u32>(ptm + 28) : 0;
  const u32 sub = ptm ? bd::mem::try_load<u32>(ptm + 84) : 0;
  const u32 sub_vt = sub ? bd::mem::try_load<u32>(sub) : 0;
  const u32 sub_state = sub ? bd::mem::try_load<u32>(sub + 28) : 0;
  const u32 grid = g_grid.load();
  BD_INFO("[paint] grille : mise a jour il y a {:.2f} s, objet {:08X}, etat grille {}", now - g_grid_t.load(), grid,
          grid ? bd::mem::try_load<u32>(grid + 284) : 0);
  BD_INFO("[paint] manette {} boutons {:04X} (nouveaux {:04X}{}{}) : etat {} sous-menu {:08X} (vt {:08X}, +28 {}) | "
          "{} il y a {:.2f} s ({:08X}) | {} il y a {:.2f} s ({:08X}) | {} il y a {:.2f} s ({:08X})",
          user, buttons, newly, (newly & 0x0100) ? " LB" : "", (newly & 0x0200) ? " RB" : "", state, sub, sub_vt,
          sub_state, kName[0], now - g_t[0].load(), g_obj[0].load(), kName[1], now - g_t[1].load(), g_obj[1].load(),
          kName[2], now - g_t[2].load(), g_obj[2].load());
  return 0;
}
