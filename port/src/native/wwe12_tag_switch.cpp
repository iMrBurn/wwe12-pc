// Switch to another superstar in a match with a button (2.0, session Gameplay; a player's request, docs/
// etude_changer_de_catcheur_2_0.md). Option 1 (the next teammate) validated in game by the user on 2026-12-07 (Tornado
// Tag 2 on 2); option 3 (the user's go the same day): BACK (keyboard Tab / Backspace) gives my pad to the NEXT superstar
// in the ring, opponents included, in every match, and the computer takes the one I leave - as the game itself does
// at a tag (sub_8232BF20, the tag's swap, read 2026-12-07):
//   - the pad number, actor + 1760, swapped;
//   - "played by the computer", read by the actor's method + 92, written by + 88: each given the other's;
//   - actor + 2548 swapped (meaning unknown; the tag swaps it too);
//   - the one the computer now plays gets an empty pad word (sub_8225C4D8(actor + 3376, 0)): no button held passes on.
// Nothing else changes: the superstar keeps his side, his gauges, the match's rules (taking the opponent, I play for
// his side - as in the recent 2K games). The tag's other work is left out (who is legal, the team's tag record).
//
// Skipped: superstars played by another pad (a second player), the eliminated (a superstar's end of the match,
// sub_82261320), the men on the apron in a normal tag match (not legal: + 998 != 0 - the game's own tag asks + 998 == 0
// and + 2302 == 0). Only when: the option is on (wwe12_tag_switch, off by default until a "in a hold" guard is proven),
// a match is running (its frame's tick within 250 ms: not in the pause menu, not in a loading; phase word 1: not in the
// entrances), and the match isn't over (its end for a superstar outside elimination matches, or the victory scene).
//
// The "in a hold" guard isn't known yet: each press logs, for my superstar and the one taken, the fields that point at
// another superstar (a hold's partner?) and the small fields that changed since the last press (study: a press at a
// calm moment, a press during a hold).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_tag_switch, false, "WWE12",
                    "BACK (keyboard Tab) in a match: control the next superstar in the ring (opponents too), the computer "
                    "takes the one you leave.");

#include <atomic>
#include <chrono>
#include <cstring>

#include <rex/ppc/func.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_8225C4D8);  // an actor's pad word delivered (pad object, word)

namespace {
constexpr u32 kActors = 0x8317B770;  // the 6 superstars (+ the referee at 6)
constexpr u32 kPhase = 0x8317B7BC;   // 1 menus / loadings / the match, 5 the entrances
constexpr u32 kMatchInfo = 0x8317C850, kRulesPtr = 0x8324E238, kRuleSize = 108;
constexpr u16 kPadBack = 0x0020;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::atomic<int64_t> g_tick_ms{0};     // the last match frame
std::atomic<int64_t> g_asked_ms[4];    // BACK pressed (per pad), 0: none
std::atomic<u16> g_buttons[4];
std::atomic<bool> g_out[6];         // eliminated (sub_82261320)
std::atomic<bool> g_over{false};    // the match is over (its end, the victory scene)
constexpr u32 kSnap = 4096;
u8 g_snap[6][kSnap];                // each superstar's first 4 KB at the last press (the hold study)
bool g_snapped[6] = {};

bool InMatch() { return NowMs() - g_tick_ms.load() <= 250; }

u32 Actor(int i) { return bd::mem::try_load<u32>(kActors + u32(i) * 4); }

u16 Anim(u32 actor) {
  const u32 st = bd::mem::try_load<u32>(actor + 680);
  return st ? bd::mem::try_load<u16>(st) : 0xFFFF;
}

// Free as the game's own tag asks it (sub_8232BBC0: the man legal, + 998 == 0 - checked by the caller as "as legal as
// me" - and byte + 2302 == 0). No list of motions any more: they change too often (test of 2026-12-07: 51311, 10280,
// 52251 at calm moments, refused). A swap in the middle of a move is accepted for now (to see the swap itself work).
bool Free(u32 actor) { return bd::mem::try_load<u8>(actor + 2302) == 0; }

// The match's rule ends with eliminations (one superstar's end isn't the match's): as wwe12_match_timer.cpp.
bool Eliminations() {
  const u32 rule = bd::mem::try_load<u8>(kMatchInfo);
  if ((rule >= 20 && rule <= 24) || (rule >= 34 && rule <= 37) || rule == 39)
    return true;
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  return rules && rule < 119 && (bd::mem::try_load<u8>(rules + 12852 + rule * 64 + 37) & 1);
}

// The actor's method at vtable + off, with r4 (the computer's flag, + 88) or none (+ 92): its r3.
u32 Method(const PPCContext &in, u8 *base, u32 actor, u32 off, u32 r4 = 0) {
  const u32 vt = bd::mem::try_load<u32>(actor), fn = vt ? bd::mem::try_load<u32>(vt + off) : 0;
  PPCFunc *f = fn ? rex::runtime::ResolveIndirectFunction(fn) : nullptr;
  if (!f)
    return 0xFFFFFFFF;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = actor;
  c.r4.u64 = r4;
  f(c, base);
  return c.r3.u32;
}

void EmptyWord(const PPCContext &in, u8 *base, u32 actor) {
  const u32 pad = bd::mem::try_load<u32>(actor + 3376);
  if (!pad)
    return;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = pad;
  c.r4.u64 = 0;
  __imp__sub_8225C4D8(c, base);
}

// A place's team in the match's rule (its places, 3 bytes each from + 2: number, team, kind), 0xFF if none.
u8 PlaceTeam(int i) {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr), rule = bd::mem::try_load<u8>(kMatchInfo);
  if (!rules || rule >= 119 || u32(i) >= bd::mem::try_load<u16>(rules + rule * kRuleSize))
    return 0xFF;
  return bd::mem::try_load<u8>(rules + rule * kRuleSize + 3 + 3 * u32(i));
}

// The hold study: in a superstar, the words that point at another superstar or the referee, and the bytes that changed
// since the last press when both values are small (flags, states: 0-15).
void Study(int place, const char *who) {
  const u32 a = Actor(place);
  if (!a || !bd::mem::ready())
    return;
  u32 ids[7];
  for (int k = 0; k < 7; ++k)
    ids[k] = Actor(k);
  for (u32 off = 0; off < kSnap; off += 4) {
    const u32 v = bd::mem::try_load<u32>(a + off);
    for (int k = 0; k < 7; ++k)
      if (v && v == ids[k] && k != place)
        BD_INFO("[relais] etude {} (place {}) : +{} -> place {}", who, place, off, k);
  }
  u8 now[kSnap];
  std::memcpy(now, bd::mem::at<u8>(a), kSnap);
  if (g_snapped[place]) {
    int lines = 0;
    for (u32 off = 0; off < kSnap && lines < 40; ++off)
      if (now[off] != g_snap[place][off] && now[off] < 16 && g_snap[place][off] < 16) {
        BD_INFO("[relais] etude {} (place {}) : +{} {} -> {}", who, place, off, g_snap[place][off], now[off]);
        ++lines;
      }
  }
  std::memcpy(g_snap[place], now, kSnap);
  g_snapped[place] = true;
}

void Switch(const PPCContext &ctx, u8 *base, u32 user) {
  if (g_over.load()) {
    BD_INFO("[relais] manette {} : match fini, rien", user);
    return;
  }
  // (each press: the six places as they stand)
  for (int i = 0; i < 6; ++i)
    if (const u32 a = Actor(i))
      BD_INFO("[relais] place {} : equipe {}, legal {}, motion {} (+2302 {}), manette {}, ordinateur {}, elimine {}", i,
              PlaceTeam(i), bd::mem::try_load<u8>(a + 998), Anim(a), bd::mem::try_load<u8>(a + 2302),
              bd::mem::try_load<u32>(a + 1760), Method(ctx, base, a, 92), g_out[i].load());
  int me = -1;
  for (int i = 0; i < 6 && me < 0; ++i) {
    const u32 a = Actor(i);
    if (a && bd::mem::try_load<u32>(a + 1760) == user && Method(ctx, base, a, 92) == 0)
      me = i;
  }
  if (me < 0) {
    BD_INFO("[relais] manette {} : aucun catcheur a elle, rien", user);
    return;
  }
  const u32 mine = Actor(me);
  Study(me, "moi");
  if (!Free(mine)) {
    BD_INFO("[relais] manette {} : catcheur {} pas libre (+2302), rien", user, me);
    return;
  }
  for (int k = 1; k < 6; ++k) {
    const int i = (me + k) % 6;
    const u32 a = Actor(i);
    if (!a)
      continue;
    const u8 legal = bd::mem::try_load<u8>(a + 998);
    const u32 cpu = Method(ctx, base, a, 92);
    if (legal != 0 || cpu == 0 || cpu == 0xFFFFFFFF || !Free(a) || g_out[i].load()) {
      BD_INFO("[relais] manette {} : catcheur {} saute (legal {}, ordinateur {}, libre {}, elimine {})", user, i, legal, cpu,
              Free(a), g_out[i].load());
      continue;
    }
    Study(i, "pris");
    // (the tag's swap, sub_8232BF20: out = mine, in = a)
    const u32 pad_a = bd::mem::try_load<u32>(a + 1760);
    bd::mem::store<u32>(mine + 1760, pad_a);
    bd::mem::store<u32>(a + 1760, user);
    Method(ctx, base, mine, 88, cpu);
    Method(ctx, base, a, 88, 0);
    const u32 x = bd::mem::try_load<u32>(mine + 2548);
    bd::mem::store<u32>(mine + 2548, bd::mem::try_load<u32>(a + 2548));
    bd::mem::store<u32>(a + 2548, x);
    EmptyWord(ctx, base, mine);
    BD_INFO("[relais] manette {} : catcheur {} -> {} fait (equipe {} -> {} ; manettes {} / {} avant, {} / {} apres ; "
            "ordinateur {} / {})",
            user, me, i, PlaceTeam(me), PlaceTeam(i), user, pad_a, bd::mem::try_load<u32>(mine + 1760),
            bd::mem::try_load<u32>(a + 1760), Method(ctx, base, mine, 92), Method(ctx, base, a, 92));
    return;
  }
  BD_INFO("[relais] manette {} : aucun autre catcheur libre, rien", user);
}
}  // namespace

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): BACK in a match is ours (hidden from the game).
u16 Wwe12TagSwitchPad(u32 user, u16 buttons) {
  if (user >= 4 || !REXCVAR_GET(wwe12_tag_switch))
    return 0;
  const u16 newly = u16(buttons & ~g_buttons[user].exchange(buttons));
  if (!InMatch())
    return 0;  // (BACK stays the game's in the menus)
  if (newly & kPadBack)
    g_asked_ms[user] = NowMs();
  return kPadBack;
}

// Once per match frame (wwe12_match_modes.cpp, the first superstar's gauge read; game thread).
void Wwe12TagSwitchTick(const PPCContext &ctx, u8 *base) {
  if (!REXCVAR_GET(wwe12_tag_switch))
    return;
  g_tick_ms = NowMs();
  const bool match = bd::mem::try_load<u32>(kPhase) == 1;
  for (u32 p = 0; p < 4; ++p) {
    const int64_t at = g_asked_ms[p].exchange(0);
    if (at && match && NowMs() - at <= 250)
      Switch(ctx, base, p);
  }
}

// A match starts (wwe12_match_timer.cpp, from the hook of sub_822B51A0): nobody out, not over.
void Wwe12TagSwitchStart() {
  for (auto &o : g_out)
    o = false;
  g_over = false;
  std::memset(g_snapped, 0, sizeof g_snapped);
}

// A superstar's end of the match (wwe12_iquit.cpp, sub_82261320: r3 the victim) or the victory scene
// (wwe12_match_timer.cpp): out, and the match over unless it is only an elimination.
void Wwe12TagSwitchEnd(u32 victim, bool victory_scene) {
  if (victory_scene) {
    g_over = true;
    return;
  }
  for (int i = 0; i < 6; ++i)
    if (victim && (victim == Actor(i) || victim == u32(i)))
      g_out[i] = true;
  if (!Eliminations())
    g_over = true;
  if (REXCVAR_GET(wwe12_tag_switch))
    BD_INFO("[relais] fin pour {:08X}{}", victim, g_over.load() ? " : match fini" : " (elimination)");
}
