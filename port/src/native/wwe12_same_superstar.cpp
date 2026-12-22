// The same superstar twice in a match (2.0, Gameplay; a player's idea after Kaiko's SvR 2011 port, written here from
// the game's code): Cena against Cena, or one superstar in two of his attires.
//
// What the game does (read 2026-12-22): the character select asks sub_828AC228(setup, place) whether the superstar under
// a place's cursor can be taken (0 not there, 1 refused, 2 yes). It refuses when another confirmed place holds the same
// person: sub_82A33218(id, id), the two roster records' "person" numbers (+254) equal. Here that comparison answers
// "someone else" while sub_828AC228 runs, nowhere else. The other refusals (women against men, titles, managers, the
// same number as a manager's) stay.
//
// The match itself goes by place, not by number: each place loads its own model file (sub_823BD8A0, "/EMD/%06d%02d",
// its own textures' list), and an entrance takes its actor from its place (sub_828CF148, participants' record +38).
// What still asks by number and gets the first of the two: the commentary (sub_8237xxxx) and some story scenes
// (sub_828D1010); none of those loops needs the number to be alone.
//
// Not in the Universe ([0x8324E51C] == 1), nor when the select works from a list (setup +16160: the Royal Rumble's
// participants...), where a number is the entry itself. Off by default.
#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_same_superstar, false, "WWE12",
                    "Test: the same superstar can be picked by several places of an exhibition match.");

REX_EXTERN(__imp__sub_828AC228);  // character select: can this place take its superstar (setup, place)
REX_EXTERN(__imp__sub_82A33218);  // two superstars: the same person (id, id)

namespace {
thread_local bool t_asking = false;  // inside sub_828AC228, with the option
thread_local bool t_same = false;    // it met the same person
}  // namespace

extern "C" REX_FUNC(sub_828AC228) {
  const u32 setup = ctx.r3.u32, place = ctx.r4.u32;
  if (t_asking || !REXCVAR_GET(wwe12_same_superstar) || !setup || bd::mem::try_load<u32>(0x8324E51Cu) == 1 ||
      bd::mem::try_load<u32>(setup + 16160) != 0) {
    __imp__sub_828AC228(ctx, base);
    return;
  }
  t_asking = true;
  t_same = false;
  __imp__sub_828AC228(ctx, base);
  t_asking = false;
  if (t_same && ctx.r3.u32 == 2) {
    static u32 s_told = 0;
    const u32 id = bd::mem::try_load<u32>(setup + bd::mem::try_load<u32>(setup + 15960) * 1596 + 124 + 244 * place);
    if (id != s_told) {
      s_told = id;
      BD_INFO("[same superstar] place {}: superstar {} already in the match, allowed", place, id);
    }
  }
}

extern "C" REX_FUNC(sub_82A33218) {
  __imp__sub_82A33218(ctx, base);
  if (t_asking && ctx.r3.u32) {
    t_same = true;
    ctx.r3.u64 = 0;
  }
}
