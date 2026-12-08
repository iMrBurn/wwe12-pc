// Climbing the announcers' table (2.0, session Gameplay, 2026-12-08; study: docs/etude_foule_armes_et_table_commentateurs_2_0.md).
//
// What we know (read, not guessed): bgEtc.pac's weapons' settings give the announcers' table (model 60) its own type 12,
// unbreakable, too heavy to carry, with no hit sphere; the ordinary table (models 50 / 52) is type 11, the one a
// superstar climbs. An I Quit match's objects (logs of 2026-11-15) are types 6 7 32 32 3 live and a parked 11 among
// others, no 12: the announcers' table seems to be part of the arena, not one of the 72 match objects. So:
//   - wwe12_announcer_log (off): the 72 objects (type, parked, holder, place) when they change, and player 1's place
//     about once a second when he moves - stand by the announcers' table, the log gives its spot;
//   - wwe12_announcer_table (off): a first try of "way B+": the match's ordinary table (type 11, made live again when
//     parked, as the I Quit's microphone: sub_82254518) is put at wwe12_announcer_table_x / _y / _z (command line
//     only, no toml key) and kept there while nobody holds it. Nothing happens while the three are 0.
// Objects: 72 pointers at 0x83113630; object + 80 its type, + 96 its holder, + 3236 parked; an object's or an actor's
// place: + 752 (x, y, z, big-endian floats) and its copy at the pointer + 768 (wwe12_sref.cpp's Place).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_announcer_log, false, "WWE12",
                    "Log the match's objects and player 1's place (to find the announcers' table's spot).");
REXCVAR_DEFINE_BOOL(wwe12_announcer_table, false, "WWE12",
                    "Test: put the match's table on the announcers' table, at wwe12_announcer_table_x / _y / _z.");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_x, 0.0, "WWE12", "Test: the table's place, x.");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_y, 0.0, "WWE12", "Test: the table's place, y (height).");
REXCVAR_DEFINE_DOUBLE(wwe12_announcer_table_z, 0.0, "WWE12", "Test: the table's place, z.");

#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include <fmt/format.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_82254518);  // a parked object of a type made live again (-1, type, 0, 0): the object, 0 if none

namespace {
constexpr u32 kObjects = 0x83113630, kCount = 72, kActors = 0x8317B770, kTableType = 11;
constexpr u32 kType = 80, kHolder = 96, kPlace = 752, kPlaceCopy = 768, kParked = 3236;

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
u32 Find(u32 type) {
  for (u32 i = 0; i < kCount; ++i)
    if (const u32 o = bd::mem::try_load<u32>(kObjects + i * 4); o && bd::mem::try_load<u32>(o + kType) == type)
      return o;
  return 0;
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
    s += fmt::format(" [{} t{}{}", i, bd::mem::try_load<u32>(o + kType), parked ? " p" : "");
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
  if (x == 0.f && y == 0.f && z == 0.f)
    return;
  u32 table = Find(kTableType);
  if (!table) {
    if (Now() - g_table_t > 5.0) {
      g_table_t = Now();
      BD_INFO("[table com] essai : aucune table (type 11) dans ce match");
    }
    return;
  }
  if (bd::mem::try_load<u32>(table + kParked) != 0) {  // parked: made live again (the I Quit microphone's way)
    PPCContext c = in;
    c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
    c.r3.s64 = -1;
    c.r4.u64 = kTableType;
    c.r5.u64 = 0;
    c.r6.u64 = 0;
    __imp__sub_82254518(c, base);
    BD_INFO("[table com] essai : table sortie ({:08X} -> {:08X})", table, c.r3.u32);
    table = c.r3.u32;
    if (!table)
      return;
  }
  if (table != g_table) {
    g_table = table;
    BD_INFO("[table com] essai : table {:08X} posee a {:.1f} {:.1f} {:.1f}", table, x, y, z);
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
}
