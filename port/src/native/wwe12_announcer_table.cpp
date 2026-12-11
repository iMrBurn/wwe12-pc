// The announcers' table (2.0, session Gameplay, 2026-12-08; study:
// docs/etude_foule_armes_et_table_commentateurs_2_0.md).
//
// What we know (read, not guessed):
//   - The match's objects: 72 pointers at 0x83113630; object + 80 its kind, + 96 its holder, + 3236 parked; an object's
//     or an actor's place: + 752 (x, y, z, big-endian floats; y points down: the floor 0, the ring -120) and its copy at
//     the pointer + 768 (wwe12_sref.cpp's Place). An actor's + 2536 = the object slot he holds (-1: nothing).
//   - The kind is the weapon's model number in bgEtc.pac's weapons' settings / 10 (WWE 2K14's same engine, Jarrod's
//     notes: src/assets/arena_props_table.h, src/scene_live/desk_keys.h, BSD-3-Clause, credit in THIRD_PARTY.md): 6 the
//     announcers' table (model 60), 7 its top (70, resting on it at y -48.25), 4 a chair (40), 5 the ordinary table (50),
//     11 a ladder (110), 32 / 33 / 34 the steps; the table and its top stand at (0, 0, -760). The user's log of
//     2026-12-08 (wwe12_test/table1.log) shows exactly that: 6 and 7 at (0, 0, -760), 4 chairs, no table 5 in that match.
// So:
//   - wwe12_announcer_log (off): the objects (kind, parked, holder, place) when they change, player 1's place about once a
//     second when he moves;
//   - (the "way B+" test - an ordinary table kept on the announcers' table - was removed on the user's word, 2026-12-11:
//     the climb is to come from WWE 2K14's own, LB to take the protection off, then LB by the table to climb it);
//   - (the crowd's weapons test was removed, 2026-12-11: the game has its own fans with weapons in Extreme Rules, seen in
//     game by the user).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_announcer_log, false, "WWE12",
                    "Log the match's objects and player 1's place (the announcers' table's study).");

#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include <fmt/format.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"


namespace {
constexpr u32 kObjects = 0x83113630, kCount = 72, kActors = 0x8317B770;
constexpr u32 kKind = 80, kHolder = 96, kPlace = 752, kPlaceCopy = 768, kParked = 3236;

float LoadF(u32 a) {
  const u32 bits = bd::mem::try_load<u32>(a);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}
double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string g_last_objects;
double g_objects_t = 0, g_p1_t = 0;
float g_p1[3] = {1e9f, 1e9f, 1e9f};

void LogObjects() {
  const double t = Now();
  if (t - g_objects_t < 2.0)
    return;
  g_objects_t = t;
  std::string s;
  for (u32 i = 0; i < kCount; ++i) {
    const u32 o = bd::mem::try_load<u32>(kObjects + i * 4);
    if (!o)
      continue;
    const bool parked = bd::mem::try_load<u32>(o + kParked) != 0;
    s += fmt::format(" [{} t{}{}", i, bd::mem::try_load<u32>(o + kKind), parked ? " p" : "");
    if (!parked)
      s += fmt::format(" {:.0f},{:.0f},{:.0f}", LoadF(o + kPlace), LoadF(o + kPlace + 4), LoadF(o + kPlace + 8));
    if (const u32 h = bd::mem::try_load<u32>(o + kHolder))
      s += fmt::format(" tenu {:08X}", h);
    s += "]";
  }
  if (s != g_last_objects) {
    BD_INFO("[table com] objets :{}", s.empty() ? " aucun" : s);
    g_last_objects = std::move(s);
  }
}

void LogPlayer() {
  const double t = Now();
  if (t - g_p1_t < 1.0)
    return;
  g_p1_t = t;
  const u32 a = bd::mem::try_load<u32>(kActors);
  if (!a)
    return;
  const float p[3] = {LoadF(a + kPlace), LoadF(a + kPlace + 4), LoadF(a + kPlace + 8)};
  if (std::fabs(p[0] - g_p1[0]) + std::fabs(p[1] - g_p1[1]) + std::fabs(p[2] - g_p1[2]) < 3.f)
    return;
  std::memcpy(g_p1, p, sizeof p);
  BD_INFO("[table com] catcheur 0 : x {:.1f} y {:.1f} z {:.1f}", p[0], p[1], p[2]);
}

}  // namespace

// From the superstars' update (wwe12_match_modes.cpp, any superstar, so several times a frame: what's done here is
// timed or idempotent).
void Wwe12AnnouncerTableTick(const PPCContext &, u8 *) {
  if (!bd::mem::ready())
    return;
  if (REXCVAR_GET(wwe12_announcer_log)) {
    LogObjects();
    LogPlayer();
  }
}
