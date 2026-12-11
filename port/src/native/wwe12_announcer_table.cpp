// The announcers' table and the crowd's weapons (2.0, session Gameplay, 2026-12-08; study:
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
//   - sub_82254518(-1, kind, 0, 0) makes a parked object of a kind live again (the I Quit's microphone, wwe12_iquit.cpp).
// So:
//   - wwe12_announcer_log (off): the objects (kind, parked, holder, place) when they change, player 1's place about once a
//     second when he moves;
//   - wwe12_announcer_table (off), "way B+": the match's ordinary table (kind 5) made live and kept on the announcers'
//     table (wwe12_announcer_table_x / _y / _z, default 0 / -55 / -760) while nobody holds it: its climb and its moves
//     are the game's. Only in matches that load a table (an I Quit's did, an ordinary one didn't);
//   - wwe12_crowd_weapons (off), the simple version: player 1 out of the ring, far from it (by the barrier), standing
//     still 2 s with nothing in his hands - a parked weapon (a chair first) comes at his feet "from the crowd". No fan
//     moves; once every 20 s at most.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_announcer_log, false, "WWE12",
                    "Log the match's objects and player 1's place (the announcers' table's study).");
REXCVAR_DEFINE_BOOL(wwe12_announcer_table, false, "WWE12",
                    "Test: the match's table (when it has one) put on the announcers' table, to climb it.");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_x, 0.0, "WWE12", "Test: the table's place on the announcers' table, x.");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_y, -55.0, "WWE12", "Test: the table's place, y (up is negative).");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_z, -760.0, "WWE12", "Test: the table's place, z.");
REXCVAR_DEFINE_BOOL(wwe12_crowd_weapons, false, "WWE12",
                    "Test: standing still by the barrier with empty hands, a weapon comes from the crowd.");

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include <fmt/format.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_82254518);  // a parked object of a kind made live again (-1, kind, 0, 0): the object, 0 if none

namespace {
constexpr u32 kObjects = 0x83113630, kCount = 72, kActors = 0x8317B770;
constexpr u32 kKind = 80, kHolder = 96, kPlace = 752, kPlaceCopy = 768, kParked = 3236, kHolds = 2536;
constexpr u32 kTable = 5;
constexpr u32 kCrowdKinds[] = {4, 102, 5, 11};  // a chair, the hammer, a table, a ladder: the first one parked

float LoadF(u32 a) {
  const u32 bits = bd::mem::try_load<u32>(a);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}
void Put(u32 obj, float x, float y, float z) {
  const float v[3] = {x, y, z};
  const u32 p = bd::mem::try_load<u32>(obj + kPlaceCopy);
  for (u32 i = 0; i < 3; ++i) {
    u32 bits;
    std::memcpy(&bits, &v[i], 4);
    bd::mem::store<u32>(obj + kPlace + i * 4, bits);
    if (p)
      bd::mem::store<u32>(p + i * 4, bits);
  }
}
double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
// The first object of a kind (parked or not: wanted_parked 0 / 1, or -1 any).
u32 Find(u32 kind, int wanted_parked = -1) {
  for (u32 i = 0; i < kCount; ++i)
    if (const u32 o = bd::mem::try_load<u32>(kObjects + i * 4); o && bd::mem::try_load<u32>(o + kKind) == kind) {
      const int parked = bd::mem::try_load<u32>(o + kParked) != 0;
      if (wanted_parked < 0 || parked == wanted_parked)
        return o;
    }
  return 0;
}
u32 MakeLive(const PPCContext &in, u8 *base, u32 kind) {
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  c.r3.s64 = -1;
  c.r4.u64 = kind;
  c.r5.u64 = 0;
  c.r6.u64 = 0;
  __imp__sub_82254518(c, base);
  return c.r3.u32;
}

std::string g_last_objects;
double g_objects_t = 0, g_p1_t = 0;
float g_p1[3] = {1e9f, 1e9f, 1e9f};
u32 g_table = 0, g_held_logged = 0;
double g_table_t = 0;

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

void TryTable(const PPCContext &in, u8 *base) {
  const float x = float(REXCVAR_GET(wwe12_announcer_table_x)), y = float(REXCVAR_GET(wwe12_announcer_table_y)),
              z = float(REXCVAR_GET(wwe12_announcer_table_z));
  u32 table = Find(kTable);
  if (!table) {
    if (Now() - g_table_t > 10.0) {
      g_table_t = Now();
      BD_INFO("[table com] essai : pas de table (objet 5) dans ce match");
    }
    return;
  }
  if (bd::mem::try_load<u32>(table + kParked) != 0) {
    const u32 live = MakeLive(in, base, kTable);
    BD_INFO("[table com] essai : table sortie ({:08X} -> {:08X})", table, live);
    table = live;
    if (!table)
      return;
  }
  if (table != g_table) {
    g_table = table;
    BD_INFO("[table com] essai : table {:08X} posee sur la table des commentateurs ({:.1f} {:.1f} {:.1f})", table, x, y, z);
  }
  if (const u32 h = bd::mem::try_load<u32>(table + kHolder)) {  // (somebody holds it: left to the game)
    if (h != g_held_logged) {
      g_held_logged = h;
      BD_INFO("[table com] essai : table tenue par {:08X}, laissee au jeu", h);
    }
    return;
  }
  g_held_logged = 0;
  Put(table, x, y, z);
}

// The crowd's weapon: player 1 still by the barrier with empty hands.
float g_still[3] = {1e9f, 1e9f, 1e9f};
double g_still_since = 0, g_given_t = -1e9;
void TryCrowd(const PPCContext &in, u8 *base) {
  const u32 a = bd::mem::try_load<u32>(kActors);
  if (!a)
    return;
  const double t = Now();
  const float p[3] = {LoadF(a + kPlace), LoadF(a + kPlace + 4), LoadF(a + kPlace + 8)};
  const bool out = p[1] > -30.f && std::max(std::fabs(p[0]), std::fabs(p[2])) > 380.f;  // (on the floor, past the ringside)
  const bool empty = bd::mem::try_load<u32>(a + kHolds) == 0xFFFFFFFFu;
  if (std::fabs(p[0] - g_still[0]) + std::fabs(p[2] - g_still[2]) > 4.f || !out || !empty) {
    std::memcpy(g_still, p, sizeof p);
    g_still_since = t;
    return;
  }
  if (t - g_still_since < 2.0 || t - g_given_t < 20.0)
    return;
  g_given_t = t;
  for (u32 kind : kCrowdKinds)
    if (Find(kind, 1)) {
      const u32 o = MakeLive(in, base, kind);
      if (!o)
        continue;
      Put(o, p[0], 0.f, p[2]);
      BD_INFO("[foule] arme {} donnee par le public ({:08X}) aux pieds du catcheur 0 : x {:.1f} z {:.1f}", kind, o, p[0], p[2]);
      return;
    }
  BD_INFO("[foule] aucune arme rangee a donner (x {:.1f} z {:.1f})", p[0], p[2]);
}
}  // namespace

// From the superstars' update (wwe12_match_modes.cpp, any superstar, so several times a frame: what's done here is
// timed or idempotent).
void Wwe12AnnouncerTableTick(const PPCContext &ctx, u8 *base) {
  if (!bd::mem::ready())
    return;
  if (REXCVAR_GET(wwe12_announcer_log)) {
    LogObjects();
    LogPlayer();
  }
  if (REXCVAR_GET(wwe12_announcer_table))
    TryTable(ctx, base);
  if (REXCVAR_GET(wwe12_crowd_weapons))
    TryCrowd(ctx, base);
}
