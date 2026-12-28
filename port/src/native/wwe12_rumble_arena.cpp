// WWE '12: the Royal Rumble in any arena (user, 2026-12-14; the idea from Kaiko's SvR 2011 PC port, 2.2.7 "Royal
// Rumble: SELECT ARENA", MIT - his code read, the same lock found in WWE '12 and rewritten here for it).
//
// The lock (read 2026-12-14). Each rule's record ([0x8324E238] + rule x 108, sub_82A30590) says where it may play:
// +36 the mode, +40 its own arena. sub_82A31AD8(r3 arena, r4 rule) answers "may this rule play in this arena":
// mode 0 any, 1 the arena's own flag (arena info +25; arena 21 never), 2 none, 3 arena 21 only, 4 its +40 arena only.
//  - The match set-up's ARENA row: sub_825F3EA8 asks sub_82603BD0(menu, 119) - "rule's +36 != 4" - and greys the row
//    (sub_8260EB40 state 3 instead of 0) when it is 0. That is the one call of sub_82603BD0 (lr 0x825F4144).
//  - The arena select's list: sub_828A98A8 walks the arenas (and 200+ for the added ones) and keeps those
//    sub_82A31AD8 allows for the set-up's rule (lr 0x828A9904 and 0x828A999C).
//  - Then the pick is the set-up's arena like any match's: no other reader of +36 forces +40 in an exhibition
//    (sub_82A39A38 only uses +40 for 300 = no pick; sub_827AD690, which forces it when +36 >= 2, is the Universe
//    calendar's - left alone, as are sub_827AD8C0's checks).
// Ours, for the Royal Rumble rules (20-23: 10, 20, 30, 40 men) only: the row not greyed, and at those two list calls an
// arena a one-on-one (rule 0) may play in is allowed too. With no pick the Rumble keeps its own arena (22).
// misc.pac's RUL / OPT (read 2026-12-14): Rumbles 20-23 mode 4 arena 22; the Elimination Chamber (39, 40, 93) mode 4
// arena 21 - the structure itself is stage 21 (bg21.pac), which mode 1 refuses to every other match: a Chamber in
// another arena would have no Chamber at all, so it is left locked. (Backstage rules: arena 78.)
// Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors (MIT) - the idea and the approach; THIRD_PARTY.md.
#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_rumble_any_arena, true, "WWE12",
                    "Royal Rumble: the match set-up's ARENA row opens, every arena a normal match may use (validated "
                    "2026-12-14)");

#include <algorithm>
#include <atomic>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

namespace {
using u32 = uint32_t;
constexpr u32 kRumbleFirst = 20, kRumbleLast = 23;
constexpr u32 kListCall1 = 0x828A9904, kListCall2 = 0x828A999C, kRowCall = 0x825F4144;
bool IsRumble(u32 rule) { return rule >= kRumbleFirst && rule <= kRumbleLast; }
}  // namespace

REX_EXTERN(__imp__sub_82603BD0);
extern "C" REX_FUNC(sub_82603BD0) {
  const u32 menu = ctx.r3.u32, what = ctx.r4.u32, lr = u32(ctx.lr);
  __imp__sub_82603BD0(ctx, base);
  if (ctx.r3.u32 || what != 119 || lr != kRowCall || !menu || !REXCVAR_GET(wwe12_rumble_any_arena) ||
      !bd::mem::ready())
    return;
  const u32 rule = bd::mem::try_load<u32>(menu + 36);
  if (!IsRumble(rule))
    return;
  ctx.r3.u64 = 1;
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 3)
    BD_INFO("[rumble arena] Royal Rumble (rule {}): the ARENA row opens", rule);
}

// The random arena (sub_828AB980(set-up)): for a rule that is not 77-80 it builds the allowed list and, with more than
// one, picks one at random into the set-up's +88; with one, the rule's +40. With our wider list a Rumble got a random
// arena at its VS screen (the user's test of 2026-12-14: WrestleMania XXVII shown) - so not inside it: no pick = 22.
thread_local bool t_in_random = false;
REX_EXTERN(__imp__sub_828AB980);
extern "C" REX_FUNC(sub_828AB980) {
  t_in_random = true;
  __imp__sub_828AB980(ctx, base);
  t_in_random = false;
}

REX_EXTERN(__imp__sub_82A31AD8);
extern "C" REX_FUNC(sub_82A31AD8) {
  const u32 arena = ctx.r3.u32, rule = ctx.r4.u32, lr = u32(ctx.lr);
  const PPCContext in = ctx;
  __imp__sub_82A31AD8(ctx, base);
  if (ctx.r3.u32 || !IsRumble(rule) || t_in_random || (lr != kListCall1 && lr != kListCall2) ||
      !REXCVAR_GET(wwe12_rumble_any_arena))
    return;
  PPCContext c = in;
  c.r4.u64 = 0;  // (rule 0, a one-on-one: the arena's own flag)
  __imp__sub_82A31AD8(c, base);
  ctx.r3.u64 = c.r3.u32 ? 1 : 0;
  static std::atomic<int> told{0};
  if (ctx.r3.u32 && told.fetch_add(1) < 3)
    BD_INFO("[rumble arena] Royal Rumble (rule {}) may play in arena {} too", rule, arena);
}

// The ready screen (found 2026-12-14 with the trace below: rule record asked from 0x82575814, inside sub_82575688).
// The exhibition's PLAY / MATCH CREATOR / CHANGE PARTICIPANTS screen is the same 2976-byte class as the Universe
// match screen: sub_82575688(screen, flags, cursor) -> sub_82574BD8 makes a row per bit (1 PLAY, 2 MATCH CREATOR,
// 4 SELECT ARENA, 8 CHANGE PARTICIPANTS, 16 SIMULATE). A Rumble's flags come without 4. Ours: 4 added (outside the
// Universe, whose own hook on sub_82574BD8 turns a missing 4 / 8 into SAVE). Its A on that row opens the arena select
// (sub_825751A0: the list from sub_828A98A8, widened above); back on the screen sub_82576120 commits the pick with
// sub_828AC150(set-up, stage, 0) at lr 0x8257622C, which drops it when the rule's +36 is 4: for that call only the
// record reads 1 (a normal match's), as Kaiko did for SvR 2011's sub_82734BC8. (sub_828AC150 is hooked in
// wwe12_universe.cpp, which calls Wwe12RumbleArenaCommit in place of the game's.)
constexpr u32 kSetupPtr = 0x8324DEFC, kInUniverseFlag = 0x8324E51C, kCommitCall = 0x8257622C;
static u32 SetupEntry(u32 setup) {
  return setup ? setup + bd::mem::load<u32>(setup + 15960) * 1596 : 0;
}

REX_EXTERN(__imp__sub_82575688);
void Wwe12MysteryOpponentReady(const PPCContext &ctx, uint8_t *base, uint32_t flags);  // wwe12_mystery_opponent.cpp
extern "C" REX_FUNC(sub_82575688) {
  const u32 flags = ctx.r4.u32;
  Wwe12MysteryOpponentReady(ctx, base, flags);  // (MYSTERY OPPONENT: the opponent drawn, before the screen is built)
  if (REXCVAR_GET(wwe12_rumble_any_arena) && bd::mem::ready() && (flags & 1) && !(flags & 4) &&
      bd::mem::try_load<u32>(kInUniverseFlag) != 1) {
    const u32 entry = SetupEntry(bd::mem::try_load<u32>(kSetupPtr));
    const u32 rule = entry ? bd::mem::try_load<u32>(entry) : ~0u;
    if (IsRumble(rule)) {
      ctx.r4.u64 = flags | 4;
      BD_INFO("[rumble arena] Royal Rumble (rule {}) ready screen: SELECT ARENA added (flags 0x{:X} -> 0x{:X})", rule,
              flags, flags | 4);
    }
  }
  __imp__sub_82575688(ctx, base);
}

REX_EXTERN(__imp__sub_828AC150);
int Wwe12ArenaChosen();       // wwe12_arena_pages.cpp: the added arena picked (-1: one of the game's)
int Wwe12ArenaChosenStage();  // its base's stage number (-1: none)
void Wwe12RumbleArenaCommit(PPCContext &ctx, uint8_t *base) {
  // An added arena on a base the player hasn't unlocked (ECW plays as Fatal 4-Way, locked in a new save): sub_828AC150
  // drops the pick of a locked stage unless its third argument is 1 (what the Universe passes), the match then had no
  // stage at all (-1): SmackDown's VS screen, no ring loaded, crash at the first entrance (sub_821BF390, the ropes'
  // object missing; seen on Android with a new save, 2026-12-26, the PC has the same code).
  if (u32(ctx.lr) == kCommitCall && ctx.r5.u32 == 0 && Wwe12ArenaChosen() >= 0 &&
      int(ctx.r4.u32) == Wwe12ArenaChosenStage())
    ctx.r5.u64 = 1;
  u32 rec = 0;
  if (u32(ctx.lr) == kCommitCall && REXCVAR_GET(wwe12_rumble_any_arena) && bd::mem::ready()) {
    const u32 entry = SetupEntry(ctx.r3.u32);
    if (entry && IsRumble(bd::mem::try_load<u32>(entry))) {
      rec = bd::mem::try_load<u32>(entry + 1592);
      if (rec && bd::mem::try_load<u32>(rec + 36) != 4)
        rec = 0;
    }
  }
  const u32 stage = ctx.r4.u32;
  if (rec)
    bd::mem::store<u32>(rec + 36, 1);
  __imp__sub_828AC150(ctx, base);
  if (rec) {
    bd::mem::store<u32>(rec + 36, 4);
    BD_INFO("[rumble arena] Royal Rumble's arena picked in SELECT ARENA: {} (set-up now {})", stage,
            bd::mem::try_load<u32>(SetupEntry(ctx.r3.u32 ? ctx.r3.u32 : bd::mem::try_load<u32>(kSetupPtr)) + 88));
  }
}

// Dev trace (wwe12_rumble_arena_trace, off): which code asks for a rule while the Rumble's ready screen opens - each
// distinct caller of sub_82A30590 (the rule's record) and sub_82A2FA48 (is it a Rumble), once, with the rule and the
// answer - to find what leaves SELECT ARENA out of that screen (not +36: its only other reader is sub_828AC150).
REXCVAR_DEFINE_BOOL(wwe12_rumble_arena_trace, false, "WWE12",
                    "Dev: log each distinct caller of the rule getters (Royal Rumble ready screen study)");
namespace {
std::atomic<u32> g_seen[256];
std::atomic<u32> g_seen_n{0};
bool FirstTime(u32 key) {
  const u32 n = std::min<u32>(g_seen_n.load(), 256);
  for (u32 i = 0; i < n; ++i)
    if (g_seen[i].load() == key)
      return false;
  const u32 at = g_seen_n.fetch_add(1);
  if (at >= 256)
    return false;
  g_seen[at].store(key);
  return true;
}
}  // namespace

REX_EXTERN(__imp__sub_82A30590);
extern "C" REX_FUNC(sub_82A30590) {
  const u32 rule = ctx.r3.u32, lr = u32(ctx.lr);
  __imp__sub_82A30590(ctx, base);
  if (REXCVAR_GET(wwe12_rumble_arena_trace) && IsRumble(rule) && FirstTime(lr))
    BD_INFO("[rumble arena] trace: rule record {} asked from lr {:08X}", rule, lr);
}

REX_EXTERN(__imp__sub_82A2FA48);
extern "C" REX_FUNC(sub_82A2FA48) {
  const u32 lr = u32(ctx.lr);  // (no argument: the match on now, G + 0 at 0x8317C850, rules 20-23)
  __imp__sub_82A2FA48(ctx, base);
  if (REXCVAR_GET(wwe12_rumble_arena_trace) && ctx.r3.u32 && FirstTime(lr ^ 0x80000000u))
    BD_INFO("[rumble arena] trace: is-Rumble = 1 asked from lr {:08X}", lr);
}

// ---- Entrances in the Elimination Chamber (the user's wish, 2026-12-28; docs/etude_entrees_chamber_et_tenues.md) ----
// Option 38 of a rule's OPT record says whether the match has entrances; the Chamber's rules (39, 40) have it locked off
// (0x80), and sub_82A3E090(rule, out, player's options) would turn it off again for a Chamber ring if it were only
// unlocked. So: set in the options that function hands out (the match set-up's + 12, then G + 12), the record untouched.
REXCVAR_DEFINE_BOOL(wwe12_chamber_entrances, false, "WWE12",
                    "Elimination Chamber: the Superstars' entrances are played (off until seen in game)");
REX_EXTERN(__imp__sub_82A3E090);
extern "C" REX_FUNC(sub_82A3E090) {
  const u32 rule = ctx.r3.u32, out = ctx.r4.u32;
  __imp__sub_82A3E090(ctx, base);
  if ((rule != 39 && rule != 40) || !out || !REXCVAR_GET(wwe12_chamber_entrances) || !bd::mem::ready())
    return;
  const u32 before = bd::mem::try_load<u8>(out + 38);
  bd::mem::store<u8>(out + 38, 1);
  BD_INFO("[chamber entrances] rule {}: entrances {} -> 1", rule, before);
}

// The first test (2026-12-28) showed no entrance with that option alone. sub_82A38718(match set-up) decides at last: its
// G + 311 ("no entrances") is cleared only when the set-up's + 456, its option 38 (+ 50) and the player's ENTRANCE
// choice (+ 333, options + 1) all say yes - so the two others are set too, for the Chamber's rules (+ 8) only. The log
// lines say how far it goes: the choice, the entrants (sub_828D35B8, 0x44 bytes each), the steps, a skip.
namespace {
bool ChamberEntrances(u32 rule) {
  return (rule == 39 || rule == 40) && REXCVAR_GET(wwe12_chamber_entrances) && bd::mem::ready();
}
constexpr u32 kMatchG = 0x8317C850;
u32 ChamberSkip() { return bd::mem::try_load<u8>(kMatchG + 311); }
}  // namespace

REX_EXTERN(__imp__sub_82A38718);
extern "C" REX_FUNC(sub_82A38718) {
  const u32 set = ctx.r3.u32;
  const bool ours = set && bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u32>(set + 8));
  if (ours) {
    // (the saved options sub_82A39AC0 takes when a match brings none: sub_82684BE8 + 0x57720)
    BD_INFO("[chamber entrances] match set-up: allowed {}, option 38 = {}, player's ENTRANCE = {} (saved options {}), "
            "arena {}, kind {}",
            bd::mem::try_load<u32>(set + 456), bd::mem::try_load<u8>(set + 50), bd::mem::try_load<u8>(set + 333),
            bd::mem::try_load<u8>(0x831CEEA8 + 0x57720 + 1), bd::mem::try_load<u32>(set + 508),
            bd::mem::try_load<u32>(set + 4));
    bd::mem::store<u32>(set + 456, 1);
    bd::mem::store<u8>(set + 50, 1);
    bd::mem::store<u8>(set + 333, 1);
  }
  __imp__sub_82A38718(ctx, base);
  if (ours)
    BD_INFO("[chamber entrances] match set-up done: no entrances = {}", ChamberSkip());
}

REX_EXTERN(__imp__sub_828D35B8);
REX_EXTERN(__imp__sub_8267CD60);
extern "C" REX_FUNC(sub_828D35B8) {
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG))) {
    PPCContext c = ctx;
    c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
    __imp__sub_8267CD60(c, base);
    const u32 list = c.r3.u32;
    std::string text;
    for (u32 i = 0; list && i < 6; ++i)
      text += fmt::format(" {}:{}", bd::mem::try_load<u32>(list + i * 68), bd::mem::try_load<u32>(list + i * 68 + 8));
    BD_INFO("[chamber entrances] loading the entrances: no entrances = {}, entrants (kind:superstar){}", ChamberSkip(), text);
  }
  __imp__sub_828D35B8(ctx, base);
}

REX_EXTERN(__imp__sub_823DC978);  // the match flow's next step (2: the entrances, 24: none)
extern "C" REX_FUNC(sub_823DC978) {
  __imp__sub_823DC978(ctx, base);
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    BD_INFO("[chamber entrances] next step of the match: {} (no entrances = {})", ctx.r3.u32, ChamberSkip());
}

REX_EXTERN(__imp__sub_828C1D38);  // the entrances are skipped
extern "C" REX_FUNC(sub_828C1D38) {
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    BD_INFO("[chamber entrances] skip asked (from {:08X})", u32(ctx.lr));
  __imp__sub_828C1D38(ctx, base);
}
REX_EXTERN(__imp__sub_82405E60);
extern "C" REX_FUNC(sub_82405E60) {
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    BD_INFO("[chamber entrances] entrances ended / skipped (from {:08X})", u32(ctx.lr));
  __imp__sub_82405E60(ctx, base);
}

// The Chamber's option and a Chamber match set up or on (wwe12_arena_pages.cpp: its missing name plates).
bool Wwe12ChamberEntrances() {
  return bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG));
}

// The structure (bgEtc.pac's /STG/CHAI) has two drawing functions: the metal, sub_823C0EF0 (display layer 3), and the
// panes, sub_823C1E68 (layer 36, after). In the entrances (phase 5) the user's test showed the panes alone. So there,
// when the metal has not been drawn since the panes were last, it is drawn just before them. The log says, once per
// phase, whether the game drew it.
namespace {
constexpr u32 kPhaseWord = 0x8317B7BC;
std::atomic<int> g_metal_since{0};  // the game's own drawings of the metal since the panes' last
}  // namespace
REX_EXTERN(__imp__sub_823C0EF0);
extern "C" REX_FUNC(sub_823C0EF0) {
  g_metal_since.fetch_add(1);
  __imp__sub_823C0EF0(ctx, base);
}
REX_EXTERN(__imp__sub_823C1E68);
extern "C" REX_FUNC(sub_823C1E68) {
  if (Wwe12ChamberEntrances()) {
    const u32 phase = bd::mem::try_load<u32>(kPhaseWord);
    const int metal = g_metal_since.exchange(0);
    static std::atomic<u32> s_said{0};
    const u32 now = (phase << 1) | (metal ? 1u : 0u) | 0x100u;
    if (s_said.exchange(now) != now)
      BD_INFO("[chamber entrances] structure, phase {}: the metal drawn {} time(s) by the game before the panes", phase,
              metal);
    if (phase == 5 && !metal) {
      PPCContext c = ctx;
      c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
      __imp__sub_823C0EF0(c, base);
    }
  }
  __imp__sub_823C1E68(ctx, base);
}
