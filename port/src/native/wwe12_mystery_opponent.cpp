// MYSTERY OPPONENT (2.0, session Gameplay, 2026-12-14; the user's idea, after Kaiko's SvR 2011 Universe mystery
// opponents): each list of PLAY (ONE ON ONE ... HANDICAP, parents 8-14) gets a MYSTERY OPPONENT row
// (wwe12_match_modes.cpp adds it after the list's last match, a copy of its first match's row, as I QUIT is a copy of
// SUBMISSION's). In the character select, each place confirmed with RANDOM is a mystery one (one to five, as the
// player likes: user, 2026-12-14); when the ready screen opens (sub_82575688, wwe12_rumble_arena.cpp's hook calls
// Wwe12MysteryOpponentReady), each mystery place gets a superstar drawn at random (no one twice) and is shown as
// "???" until the match. Places picked by hand stay as they are.
//
// What the game does (read 2026-12-14, with the Universe session): in a Universe card, the booker record's +21 (card
// place +6) makes the place "???", and its +28 (card place bit 0x40) has someone drawn at random from the whole
// roster (sub_826E26A8 / sub_826E1D68); here we draw ourselves. The match select puts a superstar in a place with sub_828A9E50(setup, place,
// id) and draws it as "???" / the silhouette with sub_828AAFC8(setup, place, 0) - the Universe's Royal Rumble
// mystery entrants use the same two calls (validated in the game, 2026-11-29). Setup = [0x8324DEFC]; its places at
// setup + [setup + 15960] * 1596 + 124 + 244 p (+0 id, bit 31 a flag; +44 the pad, a byte: 0-3 a pad, 255 the computer).
// The draw: numbers 50-372 whose roster record (sub_82684910) exists, unlocked (byte 247), with an overall
// (sub_82A339B0) above 0 (not a referee, announcer or other staff); not 231 / 289 (SECURITY GUARD C / WWE DOCTOR);
// the same gender as the player's superstar (sub_82A32DB8); not the player, not anyone in the match's places.
// Off by default (wwe12_mystery_opponent).

#include <rex/cvar.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

#include <fmt/format.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_mystery_opponent, true, "WWE12",
                    "Each list of PLAY gets a MYSTERY OPPONENT match: each place taken with RANDOM is drawn at random "
                    "(same gender) and shown as ??? until the match (on by default since 2026-12-14, user's choice).");

REX_EXTERN(__imp__sub_82684910);  // the roster record of a superstar number
REX_EXTERN(__imp__sub_82A339B0);  // its overall
REX_EXTERN(__imp__sub_82A32DB8);  // a woman?
REX_EXTERN(__imp__sub_828A9E50);  // match select: a place's superstar (setup, place, id)
REX_EXTERN(__imp__sub_828AAFC8);  // match select: a place's superstar known (setup, place, known)
REX_EXTERN(__imp__sub_828AB008);  // match select: a place's second "unknown" flag (+240; setup, place, value)
REX_EXTERN(__imp__sub_82597D50);  // character select: the cell under a place's cursor taken (panel)

namespace {
constexpr u32 kSetupPtr = 0x8324DEFC, kInUniverseFlag = 0x8324E51C;
constexpr u32 kLabel = 43940;
std::atomic<bool> g_chosen{false};  // the match being set up is a MYSTERY OPPONENT one
std::atomic<bool> g_random[6] = {};  // the places confirmed with RANDOM in the character select
int g_last_place = -1;               // the place of the last sub_82597D50 call (the select's thread only)
u32 g_last_code[6] = {};             // each place's last sub_82597D50 code (the select's thread only)
int g_log_takes = 0;
std::mt19937 g_rng{std::random_device{}()};
int g_lines = 0;
void Line(const std::string &t) {
  if (g_lines++ < 1000)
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
  // (the marks are reset only when the stipulation is newly chosen: the menus' decide comes again for the same row
  // on the way to the ready screen - the user's test n. 4 of 2026-12-14 lost place 3's mark there; a place gone to
  // again in the select clears its own mark, sub_82597D50 below)
  if (g_chosen.exchange(mystery) != mystery) {
    for (auto &r : g_random)
      r = false;
    g_last_place = -1;
    for (auto &c : g_last_code)
      c = 0;
    Line(mystery ? "row chosen" : "another match chosen: no mystery opponent");
  }
}

// The character select takes the cell under a place's cursor (read 2026-12-14): sub_8259CFD0 calls sub_82597D50
// (panel; the place is its + 284), which returns 5 when the cell holds no superstar (the RANDOM cell: sub_828B6740
// gives 512), 3 / 1 for a superstar's cell, 4 for the cell taken last time again, 6 for a Universe card's "???" place
// and 2 when nothing is done. A place taken on RANDOM is a mystery one in a MYSTERY OPPONENT match (user, 2026-12-14:
// "RANDOM = mystery", one to five as he likes).
// It is called for each cell the cursor goes over (state 4), not only when A is pressed (the user's test n. 3 of
// 2026-12-14: going over RANDOM marked the player's own place). Pressing A on RANDOM starts the game's roulette: the
// select goes to its list ([panel + 25188] != 0) and the calls give 1, one per superstar of the roulette (50, 51,
// 52... in that log). So a place is a mystery one when a 1 follows a 5 (A pressed on RANDOM); it stays one through
// the roulette (1 after 1), and a grid cell gone over again (3 or 5: the player came back to that place) clears it.
extern "C" REX_FUNC(sub_82597D50) {
  const u32 panel = ctx.r3.u32;
  __imp__sub_82597D50(ctx, base);
  const u32 got = ctx.r3.u32;
  if (!REXCVAR_GET(wwe12_mystery_opponent) || !g_chosen.load() || !panel ||
      bd::mem::try_load<u32>(kInUniverseFlag) == 1)
    return;
  const u32 place = bd::mem::try_load<u32>(panel + 284);
  if (place >= 6)
    return;
  const bool back = g_last_place != int(place);
  g_last_place = int(place);
  const bool was = g_random[place].load();
  const u32 before = g_last_code[place];
  // (the roulette ends on its superstar's cell: one 3 right after its 1s keeps the mark - the user's test n. 5 of
  // 2026-12-14 lost place 1's mark there; a 3 after that is the cursor moving again)
  const bool landing = got == 3 && before == 1 && was && !back;
  if (got == 1 && (before == 5 || (before == 1 && was)))
    g_random[place] = true;
  else if (!landing && (got == 3 || got == 5 || (back && got != 1)))  // (back: the select comes to this place again)
    g_random[place] = false;
  if (got == 1 || got == 3 || got == 5)
    g_last_code[place] = got;
  // The place's panel shows "???" and the silhouette as soon as A is pressed on RANDOM (user, 2026-12-14), as for a
  // Universe card's "???" place: the game's code 6 branch above sets sub_828AAFC8(setup, place, 0) and
  // sub_828AB008(setup, place, 1), and the panel's functions read that flag (place + 236 == 0: sub_8259A458 then
  // asks text 43010 instead of the name, sub_8259B838 / sub_8259A220 take their unknown branch; read 2026-12-14).
  // The roulette only changes the place's superstar (sub_828A9E50: + 0, + 16, + 28), not that flag; the grid's code 3
  // (its landing too) sets it back to known (sub_828AAFC8(.., 1)), so it is set again after each call while marked.
  // The real draw is still made at the ready screen.
  {
    const bool now = g_random[place].load();
    const u32 setup = bd::mem::try_load<u32>(kSetupPtr);
    if (setup && (now || was)) {
      Call(ctx, base, __imp__sub_828AAFC8, setup, place, now ? 0 : 1);
      Call(ctx, base, __imp__sub_828AB008, setup, place, now ? 1 : 0);
      if (now != was)
        Line(fmt::format("select: place {} {}", place, now ? "shows the silhouette and ???" : "shown again"));
    }
  }
  if (g_log_takes++ < 300) {
    const u32 setup = bd::mem::try_load<u32>(kSetupPtr);
    const u32 idx = setup ? bd::mem::try_load<u32>(setup + 15960) : 0;
    const u32 id = setup && idx <= 16 ? bd::mem::try_load<u32>(setup + idx * 1596 + 124 + 244 * place) : 0;
    Line(fmt::format("select: place {} took a cell, code {} (state {}, superstar {}{}): mark {} -> {}", place, got,
                     bd::mem::try_load<u32>(panel + 6460), id & 0x7FFFFFFF, back ? ", came to this place" : "",
                     was ? 1 : 0, g_random[place].load() ? 1 : 0));
  }
}

// The match's places and which of them are mystery ones: the places of the rule (its record: [entry + 1592], u16
// people at + 0, team of place p at + 3 + 3p - as wwe12_tornado.cpp / wwe12_sref.cpp read it), the player's = the
// first place with a pad (byte +44 from 0 to 3), else place 0; mystery = a computer place confirmed with RANDOM in the select
// (never a human's place - pad byte +44 from 0 to 3 - and with no human at all any place may be one: user, 2026-12-14).
struct Places {
  u32 setup = 0, list = 0, people = 0, player = 0;
  u32 ids[6] = {}, pads[6] = {}, teams[6] = {};
  bool mystery[6] = {};
};
bool ReadPlaces(Places &pl) {
  pl.setup = bd::mem::try_load<u32>(kSetupPtr);
  if (!pl.setup)
    return false;
  const u32 idx = bd::mem::try_load<u32>(pl.setup + 15960);
  if (idx > 16)
    return false;
  const u32 entry = pl.setup + idx * 1596, rule = bd::mem::try_load<u32>(entry + 1592);
  if (!rule)
    return false;
  pl.people = bd::mem::try_load<u16>(rule);
  if (pl.people < 2 || pl.people > 6)
    return false;
  pl.list = entry + 124;
  for (u32 p = 0; p < 6; ++p) {
    pl.ids[p] = bd::mem::try_load<u32>(pl.list + 244 * p) & 0x7FFFFFFF;
    pl.pads[p] = bd::mem::try_load<u8>(pl.list + 244 * p + 44);  // (a byte, as wwe12_iquit.cpp reads it: 0-3 a pad)
    pl.teams[p] = bd::mem::try_load<u8>(rule + 3 + 3 * p);
  }
  pl.player = 0;
  for (u32 p = 0; p < pl.people; ++p)
    if (pl.pads[p] < 4) {
      pl.player = p;
      break;
    }
  for (u32 p = 0; p < pl.people; ++p)
    pl.mystery[p] = g_random[p].load() && pl.pads[p] >= 4;  // (never a human's place; with no human, any place)
  return true;
}

// The character select's place panels (wwe12_sref.cpp's hooks): a mystery place reads "???" in a MYSTERY OPPONENT
// match - its superstar is picked as usual, then drawn again at the ready screen.
bool Wwe12MysteryOpponentPanel(uint32_t place) {
  if (place >= 6 || !REXCVAR_GET(wwe12_mystery_opponent) || !g_chosen.load() ||
      bd::mem::try_load<u32>(kInUniverseFlag) == 1)
    return false;
  Places pl;
  return ReadPlaces(pl) && place < pl.people && pl.mystery[place];
}

// The ready screen opens (sub_82575688, before the game's code builds it): each mystery place gets a superstar drawn
// at random (sub_828A9E50) and is drawn as "???" (sub_828AAFC8, known 0).
void Wwe12MysteryOpponentReady(const PPCContext &ctx, uint8_t *base, uint32_t flags) {
  if (!REXCVAR_GET(wwe12_mystery_opponent) || !g_chosen.load() || !bd::mem::ready() || !(flags & 1) ||
      bd::mem::try_load<u32>(kInUniverseFlag) == 1)
    return;
  Places pl;
  if (!ReadPlaces(pl)) {
    Line("ready screen: the match's places could not be read: nothing done");
    return;
  }
  const bool human = pl.pads[pl.player] < 4;
  if (!human || pl.mystery[pl.player])
    for (u32 p = 0; p < pl.people; ++p)
      if (!pl.mystery[p]) {
        pl.player = p;  // (no human: the gender of the first place kept)
        break;
      }
  const u32 me = pl.ids[pl.player];
  if (me < 50 || me >= 373) {
    Line(fmt::format("ready screen: the player's superstar {} (place {}) is not one of the game's: nothing done", me,
                     pl.player));
    return;
  }
  const bool woman = Call(ctx, base, __imp__sub_82A32DB8, me) != 0;
  std::vector<u32> pool;
  for (u32 id = 50; id < 373; ++id) {
    if (id == 231 || id == 289)
      continue;
    bool taken = false;
    for (u32 p = 0; p < pl.people; ++p)
      taken = taken || (!pl.mystery[p] && pl.ids[p] == id);  // (the places kept: the player, his partners, humans)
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
  std::string done;
  for (u32 p = 0; p < pl.people; ++p) {
    if (!pl.mystery[p])
      continue;
    if (pool.empty()) {
      done += fmt::format(" | place {}: nobody left, stays {}", p, pl.ids[p]);
      continue;
    }
    const size_t k = std::uniform_int_distribution<size_t>(0, pool.size() - 1)(g_rng);
    const u32 pick = pool[k];
    pool.erase(pool.begin() + std::ptrdiff_t(k));
    Call(ctx, base, __imp__sub_828A9E50, pl.setup, p, pick);
    Call(ctx, base, __imp__sub_828AAFC8, pl.setup, p, 0);
    done += fmt::format(" | place {} (team {}): {} -> {}", p, pl.teams[p], pl.ids[p], pick);
  }
  std::string marks;
  for (u32 p = 0; p < pl.people; ++p)
    marks += g_random[p].load() ? '1' : '0';
  std::string pads;
  for (u32 p = 0; p < pl.people; ++p)
    pads += pl.pads[p] < 4 ? 'H' : 'C';
  Line(fmt::format("ready screen: {} people (H = human, C = computer: {}), reference {} (place {}, {}, team {}, {}), "
                   "mystery row on, RANDOM marks {}{}",
                   pl.people, pads, me, pl.player, human ? "human" : "computer", pl.teams[pl.player],
                   woman ? "women" : "men", marks,
                   done.empty() ? " | no mystery place" : done));
}
