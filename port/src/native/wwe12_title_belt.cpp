// TITLE BELT AT RINGSIDE (2.0, session Gameplay, 2026-12-20; from Kaiko's SvR 2011 port, MIT - credit in
// THIRD_PARTY.md): in a title match, the title belt lies by the timekeeper's bell, a weapon picked up as any other.
//
// What we know (read in the game's code and files, 2026-12-20):
//   - bgEtc.pac STG /WPON: object kind 3 = the bell ("1030_bell"), kind 14 = the title belt (model "1140_belt", its
//     pictures belt_14..belt_22 one per title) - a weapon of the game, no data added.
//   - The match's models list (sub_821F5B70, r3 the list: +0 count, the kinds from +4) gets kind 14 by itself when a
//     participant has a title (sub_82A36378(*0x8324E3A4): 6 entries from +716, 2244 bytes each, +0 the title byte
//     (255 none), +8 512 = an empty place), outside some modes: the game's own "title match". So the belt's model is
//     loaded in those matches already: nothing is added to the list (no memory taken).
//   - The match's objects are made at its start by sub_822EE080; sub_82254E18 lays one (the arena's placed objects):
//     r3 -1 (a free slot), r7 the kind, f1-f3 its place (y down: the floor 0), f4-f6 its rotation, on the stack +84 its
//     motion, +92 the place (0 the ring, 1 the floor), +100 a flag - as SvR 2011's sub_821D2070 that Kaiko calls with
//     motion 15010 (lying), the floor, flag 1. The object: + 80 its kind, + 752 its place (wwe12_announcer_table.cpp).
// So, with wwe12_title_belt_ringside on: when the models list holds kind 14 and a participant has a title, after the
// match's objects are made, one more kind-14 object is laid on the floor by the bell (Kaiko's offset: toward the
// ring's middle along x, a little away from the ring along z; at (-400, 0, -770) if no bell is found).
// The line: BALANCING > CPU AI > TITLE BELT AT RINGSIDE (wwe12_cpu_ai.cpp). Off by default (the game as it was).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_title_belt_ringside, false, "WWE12",
                    "Title matches: a title belt lies by the timekeeper's bell, a weapon to pick up (Kaiko's idea).");

#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>

#include <fmt/format.h>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_82254E18);  // lay an object of a kind at a place (see above): the object, 0 if none

namespace {
constexpr u32 kObjects = 0x83113630, kCount = 72, kKind = 80, kPlace = 752, kParked = 3236;
constexpr u32 kBellKind = 3, kBeltKind = 14;
constexpr u32 kLyingMotion = 15010;
std::atomic<bool> g_loaded{false};  // the match's models list holds the belt (kind 14)

float LoadF(u32 a) {
  const u32 bits = bd::mem::try_load<u32>(a);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

// A participant has a title (the test the models list makes, sub_82A36378).
bool TitleMatch() {
  const u32 m = bd::mem::try_load<u32>(0x8324E3A4);
  if (!m)
    return false;
  for (u32 k = 0; k < 6; ++k) {
    const u32 e = m + 716 + k * 2244;
    if (bd::mem::try_load<u32>(e + 8) != 512 && bd::mem::try_load<u8>(e) != 255)
      return true;
  }
  return false;
}
}  // namespace

// From the models list's hook (wwe12_iquit.cpp, sub_821F5B70), after the game's: is the belt in it?
void Wwe12TitleBeltList(u32 list) {
  if (!REXCVAR_GET(wwe12_title_belt_ringside) || !list) {
    g_loaded = false;
    return;
  }
  const u32 n = std::min<u32>(bd::mem::try_load<u32>(list), 512);
  bool has = false;
  for (u32 i = 0; i < n && !has; ++i)
    has = bd::mem::try_load<u32>(list + 4 + i * 4) == kBeltKind;
  g_loaded = has;
  BD_INFO("[ceinture] liste des modeles : {} objets, ceinture (14) {}", n, has ? "chargee" : "pas chargee");
}

// From the match objects' hook (wwe12_iquit.cpp, sub_822EE080), after the game's.
void Wwe12TitleBeltPlace(const PPCContext &ctx, u8 *base) {
  if (!REXCVAR_GET(wwe12_title_belt_ringside))
    return;
  if (!g_loaded.exchange(false)) {
    BD_INFO("[ceinture] objets du match : pas de ceinture chargee (pas un match a titre), rien pose");
    return;
  }
  if (!TitleMatch()) {
    BD_INFO("[ceinture] objets du match : aucun titre en jeu, rien pose");
    return;
  }
  float bx = 0, by = 0, bz = 0;
  bool bell = false;
  for (u32 i = 0; i < kCount && !bell; ++i) {
    const u32 o = bd::mem::try_load<u32>(kObjects + i * 4);
    if (o && bd::mem::try_load<u32>(o + kKind) == kBellKind) {
      bell = true;
      bx = LoadF(o + kPlace), by = LoadF(o + kPlace + 4), bz = LoadF(o + kPlace + 8);
    }
  }
  float x = -400.0f, z = -770.0f;
  if (bell) {
    x = bx + (bx < 0 ? 110.0f : -110.0f);  // (toward the ring's middle)
    z = bz + (bz < 0 ? -30.0f : 30.0f);    // (a little away from the ring)
  }
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 0x400) & ~15u;
  bd::mem::store<u32>(c.r1.u32 + 84, kLyingMotion);
  bd::mem::store<u32>(c.r1.u32 + 92, 1);  // (the floor)
  bd::mem::store<u32>(c.r1.u32 + 100, 1);
  c.r3.s64 = -1;
  c.r4.u64 = 0;
  c.r5.u64 = 0;
  c.r6.u64 = 0;
  c.r7.u64 = kBeltKind;
  c.f1.f64 = x;
  c.f2.f64 = 0.0;
  c.f3.f64 = z;
  c.f4.f64 = 0.0;
  c.f5.f64 = 0.0;
  c.f6.f64 = 0.0;
  __imp__sub_82254E18(c, base);
  const u32 made = c.r3.u32;
  BD_INFO("[ceinture] objets du match : cloche {} ({:.0f}, {:.0f}, {:.0f}) ; ceinture posee a ({:.0f}, 0, {:.0f}) : {}",
          bell ? "trouvee" : "introuvable", bx, by, bz, x, z,
          made ? fmt::format("objet {:08X}, place {}, rangee {}", made, bd::mem::try_load<u32>(made + 1760),
                             bd::mem::try_load<u32>(made + kParked))
               : std::string("pas faite (plus de place libre ?)"));
}
