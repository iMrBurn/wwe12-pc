// The same superstar twice in a match (2.0, Gameplay; after Kaiko's SvR 2011 port, written here for WWE '12): Cena against Cena, or one superstar in two of his attires.
//
// What the game does (read 2026-12-22): the character select asks sub_828AC228(setup, place) whether the superstar under
// a place's cursor can be taken (0 not there, 1 refused, 2 yes). It refuses when another confirmed place (+80) holds
// the same person (sub_82A33218: the two roster records' +254 equal) or, among the managers (the places after the
// wrestlers'), the same number. While it runs, the comparison answers "someone else" and a manager of the same number
// has his +80 cleared, put back after: Kaiko's way (SvR 2011 PC port, roster.cpp, MIT), for the managers only - here
// the mixed matches' men / women rules (sub_828A9F28, sub_828AABA0) read the wrestlers' +80. The other refusals stay.
//
// A tag team title won by one superstar beside himself in an exhibition match would be saved with him as both
// champions (sub_825396F8, after the match): the champions before stay (Kaiko's title_new.cpp, the same rule).
//
// The match itself goes by place, not by number: each place loads its own model file (sub_823BD8A0, "/EMD/%06d%02d",
// its own textures' list), and an entrance takes its actor from its place (sub_828CF148, participants' record +38).
// What still asks by number and gets the first of the two: the commentary (sub_8237xxxx) and some story scenes
// (sub_828D1010); none of those loops needs the number to be alone.
//
// Not in the Universe ([0x8324E51C] == 1), nor when the select works from a list (setup +16160: the Royal Rumble's
// participants...), where a number is the entry itself. On by default since the user's test of 2026-12-23 ("tout est parfait").
#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_same_superstar, true, "WWE12",
                    "The same superstar can be picked by several places of an exhibition match.");

REX_EXTERN(__imp__sub_828AC228);  // character select: can this place take its superstar (setup, place)
REX_EXTERN(__imp__sub_82A33218);  // two superstars: the same person (id, id)
REX_EXTERN(__imp__sub_825396F8);  // after a match: its title's holders written
REX_EXTERN(__imp__sub_82A39FC8);  // a title's holder (title, place, 0), 512: nobody
REX_EXTERN(__imp__sub_82A3A060);  // a title's holder set (title, id, place)

namespace {
constexpr u32 kTitles = 23, kNobody = 512;
constexpr u32 kPlaces = 6;  // (a match's record: 1596 bytes, its places 244 each from +124)

thread_local bool t_asking = false;  // inside sub_828AC228, with the option
thread_local bool t_same = false;    // it met the same person

bool Allowed() { return REXCVAR_GET(wwe12_same_superstar) && bd::mem::try_load<u32>(0x8324E51Cu) != 1; }

u32 Holder(const PPCContext &ctx, u8 *base, u32 title, u32 place) {
  PPCContext x = ctx;
  x.r3.u64 = title;
  x.r4.u64 = place;
  x.r5.u64 = 0;
  __imp__sub_82A39FC8(x, base);
  return x.r3.u32 & 0xFFFF;
}
}  // namespace

extern "C" REX_FUNC(sub_828AC228) {
  const u32 setup = ctx.r3.u32, place = ctx.r4.u32;
  if (t_asking || !setup || place >= kPlaces || !Allowed() || bd::mem::try_load<u32>(setup + 16160) != 0) {
    __imp__sub_828AC228(ctx, base);
    return;
  }
  const u32 match = setup + bd::mem::try_load<u32>(setup + 15960) * 1596;
  const u32 id = bd::mem::try_load<u32>(match + 124 + 244 * place);
  const u32 wrestlers = bd::mem::try_load<u32>(match + 92);
  u32 at[kPlaces], was[kPlaces], n = 0;
  for (u32 k = wrestlers; id && k < kPlaces && k < wrestlers + bd::mem::try_load<u32>(match + 96); ++k) {
    const u32 other = match + 124 + 244 * k, confirmed = bd::mem::try_load<u32>(other + 80);
    if (k != place && confirmed && bd::mem::try_load<u32>(other) == id)
      at[n] = other + 80, was[n++] = confirmed;
  }
  for (u32 k = 0; k < n; ++k)
    bd::mem::store<u32>(at[k], 0);
  t_asking = true;
  t_same = n != 0;
  __imp__sub_828AC228(ctx, base);
  t_asking = false;
  for (u32 k = 0; k < n; ++k)
    bd::mem::store<u32>(at[k], was[k]);
  static u32 s_told = 0;
  if (t_same && ctx.r3.u32 == 2 && id != s_told) {
    s_told = id;
    BD_INFO("[same superstar] place {}: superstar {} already in the match, allowed", place, id);
  }
}

extern "C" REX_FUNC(sub_82A33218) {
  __imp__sub_82A33218(ctx, base);
  if (t_asking && ctx.r3.u32) {
    t_same = true;
    ctx.r3.u64 = 0;
  }
}

extern "C" REX_FUNC(sub_825396F8) {
  if (!Allowed()) {
    __imp__sub_825396F8(ctx, base);
    return;
  }
  const PPCContext in = ctx;
  u32 before[kTitles][2];
  for (u32 t = 0; t < kTitles; ++t)
    for (u32 p = 0; p < 2; ++p)
      before[t][p] = Holder(in, base, t, p);
  __imp__sub_825396F8(ctx, base);
  for (u32 t = 0; t < kTitles; ++t) {
    const u32 a = Holder(in, base, t, 0);
    if (a == kNobody || a != Holder(in, base, t, 1) || (before[t][0] == a && before[t][1] == a))
      continue;
    for (u32 p = 0; p < 2; ++p) {
      PPCContext x = in;
      x.r3.u64 = t;
      x.r4.u64 = before[t][p];
      x.r5.u64 = p;
      __imp__sub_82A3A060(x, base);
    }
    BD_INFO("[same superstar] superstar {} won title {} beside himself: its champions stay ({}, {})", a, t, before[t][0],
            before[t][1]);
  }
}
