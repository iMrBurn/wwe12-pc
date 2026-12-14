// MYSTERY OPPONENT (2.0, session Gameplay, 2026-12-14; the user's idea, after Kaiko's SvR 2011 Universe mystery
// opponents): PLAY > ONE ON ONE gets a MYSTERY OPPONENT row (wwe12_match_modes.cpp adds it, a copy of NORMAL's row,
// as I QUIT is a copy of SUBMISSION's). The player picks his superstar and, for now, any opponent; when the ready
// screen opens (sub_82575688, wwe12_rumble_arena.cpp's hook calls Wwe12MysteryOpponentReady), the opponent's place
// gets a superstar drawn at random and is shown as "???" until the match.
//
// What the game does (read 2026-12-14, with the Universe session): in a Universe card, the booker record's +21 (card
// place +6) makes the place "???", and its +28 (card place bit 0x40) has someone drawn at random from the whole
// roster (sub_826E26A8 / sub_826E1D68); here we draw ourselves. The match select puts a superstar in a place with sub_828A9E50(setup, place,
// id) and draws it as "???" / the silhouette with sub_828AAFC8(setup, place, 0) - the Universe's Royal Rumble
// mystery entrants use the same two calls (validated in the game, 2026-11-29). Setup = [0x8324DEFC]; its places at
// setup + [setup + 15960] * 1596 + 124 + 244 p (+0 id, bit 31 a flag; +44 the pad, 255 = the computer).
// The draw: numbers 50-372 whose roster record (sub_82684910) exists, unlocked (byte 247), with an overall
// (sub_82A339B0) above 0 (not a referee, announcer or other staff); not 231 / 289 (SECURITY GUARD C / WWE DOCTOR);
// the same gender as the player's superstar (sub_82A32DB8); not the player, not anyone in the match's places.
// Off by default (wwe12_mystery_opponent).

#include <rex/cvar.h>

#include <atomic>
#include <random>
#include <string>
#include <vector>

#include <fmt/format.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_mystery_opponent, false, "WWE12",
                    "PLAY > ONE ON ONE gets a MYSTERY OPPONENT match: the opponent is drawn at random (same gender) "
                    "and shown as ??? until the match.");

REX_EXTERN(__imp__sub_82684910);  // the roster record of a superstar number
REX_EXTERN(__imp__sub_82A339B0);  // its overall
REX_EXTERN(__imp__sub_82A32DB8);  // a woman?
REX_EXTERN(__imp__sub_828A9E50);  // match select: a place's superstar (setup, place, id)
REX_EXTERN(__imp__sub_828AAFC8);  // match select: a place's superstar known (setup, place, known)

namespace {
constexpr u32 kSetupPtr = 0x8324DEFC, kInUniverseFlag = 0x8324E51C;
constexpr u32 kLabel = 43940;
std::atomic<bool> g_chosen{false};  // the match being set up is a MYSTERY OPPONENT one
std::mt19937 g_rng{std::random_device{}()};
int g_lines = 0;
void Line(const std::string &t) {
  if (g_lines++ < 200)
    BD_INFO("[mystery opponent] {}", t);
}

u32 Call(const PPCContext &in, u8 *base, void (*fn)(PPCContext &, u8 *), u32 a, u32 b = 0, u32 c = 0) {
  PPCContext x = in;
  x.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  x.r3.u64 = a;
  x.r4.u64 = b;
  x.r5.u64 = c;
  fn(x, base);
  return x.r3.u32;
}
}  // namespace

bool Wwe12MysteryOpponentOn() { return REXCVAR_GET(wwe12_mystery_opponent); }
uint32_t Wwe12MysteryOpponentLabel() { return kLabel; }
const char *Wwe12MysteryOpponentText(uint32_t id) {
  return id == kLabel && REXCVAR_GET(wwe12_mystery_opponent) ? "MYSTERY OPPONENT" : nullptr;
}

// wwe12_match_modes.cpp: a match chosen in PLAY's lists (mystery = its MYSTERY OPPONENT row), or a higher menu (false)
void Wwe12MysteryOpponentChosen(bool mystery) {
  if (g_chosen.exchange(mystery) != mystery)
    Line(mystery ? "row chosen" : "another match chosen: no mystery opponent");
}

// The character select's place panels (wwe12_sref.cpp's hooks): the opponent's place (1) reads "???" in a MYSTERY
// OPPONENT match - he is picked as usual, then drawn again at the ready screen.
bool Wwe12MysteryOpponentPanel(uint32_t place) {
  return place == 1 && REXCVAR_GET(wwe12_mystery_opponent) && g_chosen.load() &&
         bd::mem::try_load<u32>(kInUniverseFlag) != 1;
}

// The ready screen opens (sub_82575688, before the game's code builds it).
void Wwe12MysteryOpponentReady(const PPCContext &ctx, uint8_t *base, uint32_t flags) {
  if (!REXCVAR_GET(wwe12_mystery_opponent) || !g_chosen.load() || !bd::mem::ready() || !(flags & 1) ||
      bd::mem::try_load<u32>(kInUniverseFlag) == 1)
    return;
  const u32 setup = bd::mem::try_load<u32>(kSetupPtr);
  if (!setup)
    return;
  const u32 idx = bd::mem::try_load<u32>(setup + 15960);
  if (idx > 16)
    return;
  const u32 places = setup + idx * 1596 + 124;
  u32 ids[6], pads[6];
  for (u32 p = 0; p < 6; ++p) {
    ids[p] = bd::mem::try_load<u32>(places + 244 * p) & 0x7FFFFFFF;
    pads[p] = bd::mem::try_load<u32>(places + 244 * p + 44);
  }
  // the player's place: the first one with a pad (else place 0); the mystery: the other of the two
  const u32 player = pads[0] != 255 ? 0 : pads[1] != 255 ? 1 : 0, other = player ^ 1;
  const u32 me = ids[player];
  if (me < 50 || me >= 373) {
    Line(fmt::format("ready screen: the player's superstar {} (place {}) is not one of the game's: nothing done", me,
                     player));
    return;
  }
  const bool woman = Call(ctx, base, __imp__sub_82A32DB8, me) != 0;
  std::vector<u32> pool;
  for (u32 id = 50; id < 373; ++id) {
    if (id == 231 || id == 289)
      continue;
    bool taken = false;
    for (u32 p = 0; p < 6; ++p)
      taken = taken || ids[p] == id;
    if (taken)
      continue;
    const u32 rec = Call(ctx, base, __imp__sub_82684910, id);
    if (!rec || !bd::mem::try_load<u8>(rec + 247))
      continue;
    if (Call(ctx, base, __imp__sub_82A339B0, rec) == 0)
      continue;
    if ((Call(ctx, base, __imp__sub_82A32DB8, id) != 0) != woman)
      continue;
    pool.push_back(id);
  }
  if (pool.empty()) {
    Line(fmt::format("ready screen: no superstar to draw for {} ({}): the opponent stays {}", me,
                     woman ? "woman" : "man", ids[other]));
    return;
  }
  const u32 pick = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(g_rng)];
  Call(ctx, base, __imp__sub_828A9E50, setup, other, pick);
  Call(ctx, base, __imp__sub_828AAFC8, setup, other, 0);
  Line(fmt::format("ready screen: player {} (place {}, pad {}), place {} was {} -> {} drawn among {} ({}), shown as ???",
                   me, player, pads[player], other, ids[other], pick, pool.size(), woman ? "women" : "men"));
}
