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
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>

#include <rex/runtime.h>
#include <rex/system/kernel_state.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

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

static bool ChamberReadyScreen(u32 screen);  // (the Elimination Chamber's ENTRANCE, below)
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
  const u32 screen = ctx.r3.u32;
  __imp__sub_82575688(ctx, base);
  ChamberReadyScreen(screen);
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
REXCVAR_DEFINE_BOOL(wwe12_chamber_entrances, true, "WWE12",
                    "Elimination Chamber: the Superstars' entrances are played (ENTRANCE ON / OFF in the menus).");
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

// Where the six are (x, z; 0x8317B770 the actors, + 752 the place): who starts in the ring, who in which pod.
static std::string ChamberPlaces() {
  std::string said;
  for (u32 i = 0; i < 6; ++i)
    if (const u32 actor = bd::mem::try_load<u32>(0x8317B770 + 4 * i))
      said += fmt::format(" {}:({:.0f}, {:.0f})", i, std::bit_cast<float>(bd::mem::try_load<u32>(actor + 752)),
                          std::bit_cast<float>(bd::mem::try_load<u32>(actor + 760)));
  return said;
}

REX_EXTERN(__imp__sub_823DC978);  // the match flow's next step (2: the entrances, 24: none)
extern "C" REX_FUNC(sub_823DC978) {
  __imp__sub_823DC978(ctx, base);
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    BD_INFO("[chamber entrances] next step of the match: {} (no entrances = {}), places{}", ctx.r3.u32, ChamberSkip(),
            ChamberPlaces());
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
    BD_INFO("[chamber entrances] entrances ended / skipped (from {:08X}), places{}", u32(ctx.lr), ChamberPlaces());
  __imp__sub_82405E60(ctx, base);
}

// The Chamber's option and a Chamber match set up or on (wwe12_arena_pages.cpp: its missing name plates).
bool Wwe12ChamberEntrances() {
  return bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u8>(kMatchG));
}

// The structure (bgEtc.pac's /STG/CHAI) has two drawing functions: the metal, sub_823C0EF0 (display layer 3), and the
// panes, sub_823C1E68 (layer 36, after). In the entrances (phase 5) the user's test showed the panes alone. So there,
// when the metal has not been drawn since the panes were last, it is drawn just before them (the log says it).
namespace {
constexpr u32 kPhaseWord = 0x8317B7BC;
std::atomic<int> g_metal_since{0};  // the game's own drawings of the metal since the panes' last
}  // namespace
// Issue 115 (2027-01-01), the briefcase entrance in Universe.
// The component of an entrance's prop is still updated once the entrances are over: sub_828D9980 asks the entrance
// manager ([0x8324DF2C]) which entrance plays, but it is gone by then: a crash as the match starts, reading guest 0x14.
// Nothing to place without an entrance: the function is left out.
REX_EXTERN(__imp__sub_828D9980);
extern "C" REX_FUNC(sub_828D9980) {
  if (bd::mem::try_load<u32>(0x8324DF2C))
    __imp__sub_828D9980(ctx, base);
}
// An empty object (number 0) has no prop. The 17 briefcase entrances mark theirs as props where the disc's entrances mark
// superstars: in some matches sub_828CF1A0 puts a superstar's slot in one, read here as a place among the props. Slot 0
// gave the announcers' table, which the entrance then moved into the ring.
REX_EXTERN(__imp__sub_828E8370);  // an entrance's object (r4: +4 number, +16 place) tied to the prop at its place
extern "C" REX_FUNC(sub_828E8370) {
  if (ctx.r4.u32 && !bd::mem::try_load<u32>(ctx.r4.u32 + 4))
    return;
  __imp__sub_828E8370(ctx, base);
}

// The entrance through the cage's door (wwe12_chamber_door.h) brings the scenes' cage, at the same place: the match's own,
// which has no door, isn't drawn while it plays. The number of the entrance playing: sub_828C2208, once its manager
// ([0x8324DF2C]) is there.
bool Wwe12ChamberDoorEntrance(u32 number);  // (wwe12_arena_pages.cpp; 0: any)
REX_EXTERN(sub_828C2208);
// The pods' glass (the user's video: opaque, dark). The scenes' cage draws its own with the props, before the crowd, and
// it hides the crowd behind it; the match's is drawn after everything. So the renderer leaves the scenes' glass out
// (hooks/draw.cpp: g_wwe12_scene_cage) and the match's function draws its own two glass models, 5 and 6, at the same
// places: its other models are replaced by an empty one (an object whose functions do nothing).
std::atomic<bool> g_wwe12_scene_cage{false};
thread_local bool t_glass_only = false;
static u32 EmptyModel() {
  static const u32 s_model = [] {
    const u32 at = REX_KERNEL_MEMORY()->SystemHeapAlloc(1024, 16);
    if (at) {
      std::memset(bd::mem::at<u8>(at), 0, 1024);
      bd::mem::store<u32>(at, at + 768);
      for (u32 i = 0; i < 64; ++i)
        bd::mem::store<u32>(at + 768 + i * 4, 0x82383D78);  // (a function of the game that only returns)
    }
    return at;
  }();
  return s_model;
}
static bool ChamberDoorPlaying(PPCContext &ctx, u8 *base) {
  if (!Wwe12ChamberDoorEntrance(0) || !Wwe12ChamberEntrances() || bd::mem::try_load<u32>(kPhaseWord) != 5 || !bd::mem::try_load<u32>(0x8324DF2C)) {
    g_wwe12_scene_cage = false;
    return false;
  }
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
  sub_828C2208(c, base);
  const bool playing = c.r3.u32 && Wwe12ChamberDoorEntrance(c.r3.u32);
  g_wwe12_scene_cage = playing;
  static std::atomic<int> s_last{-1};
  if (const int now = playing ? int(c.r3.u32) : 0; s_last.exchange(now) != now)
    BD_INFO("[chamber door] entrance {} playing: the match's cage {}", c.r3.u32, playing ? "hidden" : "drawn");
  return playing;
}
// Its height (the user's test, 2026-12-29: that cage "a bit too high"). In an arena with a raised ramp each prop of an
// entrance has its floor's height put in +756 by sub_828D9980 (its component: +32 -> the prop, whose +80 is its model); the
// cage's is that plus wwe12_chamber_door_drop. For the test, numpad - / + or Page Down / Page Up (down / up, 1 cm, held: repeated) move it.
// 0 since the cage's own animation is found (wwe12_chamber_door.h, "250NN"): its track puts it at its height.
REXCVAR_DEFINE_INT32(wwe12_chamber_door_drop, 0, "WWE12",
                     "Chamber entrance through the door: the cage lower by this many cm");
REXCVAR_DEFINE_BOOL(wwe12_chamber_door_adjust, false, "WWE12",
                    "Test: numpad - / + or Page Down / Page Up move the cage of the Chamber's door entrance down / up, its height in the log");
// Issue 115 (2027-01-01): a crash as the match starts, reading guest 0x14. The component of an entrance's prop is still
// updated once the entrances are over: sub_828D9980 asks the entrance manager ([0x8324DF2C]) which entrance plays, but it is
// gone by then (0, + 16, + 4). Nothing to place without an entrance: the function is left out.
// The rest is the probe for the announcers' table seen in the middle of the ring during the briefcase entrance: which prop
// each place (0-71, [0x83113630]) is asked for, what an entrance's objects are tied to, what is left at the end.
REXCVAR_DECLARE(bool, wwe12_universe_scene_probe);
static constexpr u32 kEntranceManager = 0x8324DF2C, kProps = 0x83113630, kPropPlaces = 72;
static u32 PropNumber(u32 prop) { return prop ? bd::mem::try_load<u32>(prop + 80) : 0; }
static void SayProps(const char *when) {
  for (u32 i = 0; i < kPropPlaces; ++i)
    if (const u32 prop = bd::mem::try_load<u32>(kProps + i * 4))
      BD_INFO("[entrance props] {}: place {} = prop {} (0x{:08X}, its own place {})", when, i, PropNumber(prop), prop,
              int(bd::mem::try_load<u32>(prop + 1760)));
}
REX_EXTERN(__imp__sub_823B4D80);  // a prop asked for: r4 -> {u16 number, u8 place}
extern "C" REX_FUNC(sub_823B4D80) {
  if (REXCVAR_GET(wwe12_universe_scene_probe) && ctx.r4.u32) {
    const u32 number = bd::mem::try_load<u16>(ctx.r4.u32), place = bd::mem::try_load<u8>(ctx.r4.u32 + 2);
    const u32 there = place < kPropPlaces ? bd::mem::try_load<u32>(kProps + place * 4) : 0;
    BD_INFO("[entrance props] prop {} asked for at place {} (there: {} 0x{:08X}), from 0x{:08X}", number, place,
            PropNumber(there), there, u32(ctx.lr));
  }
  __imp__sub_823B4D80(ctx, base);
}
REX_EXTERN(__imp__sub_828E8370);  // an entrance's object (r4: +4 number, +16 place) tied to the prop at its place
extern "C" REX_FUNC(sub_828E8370) {
  if (REXCVAR_GET(wwe12_universe_scene_probe) && ctx.r4.u32) {
    const u32 object = ctx.r4.u32, place = bd::mem::try_load<u32>(object + 16);
    const u32 prop = place < kPropPlaces ? bd::mem::try_load<u32>(kProps + place * 4) : 0;
    static u32 s_object = 0, s_prop = 0;
    if (object != s_object || prop != s_prop)
      BD_INFO("[entrance props] object {} (number {}) tied to place {} = prop {} (0x{:08X}){}",
              bd::mem::try_load<u32>(object), bd::mem::try_load<u32>(object + 4), int(place), PropNumber(prop), prop,
              prop && PropNumber(prop) != bd::mem::try_load<u32>(object + 4) ? " NOT THE SAME" : "");
    s_object = object, s_prop = prop;
  }
  // An empty object (number 0) has no prop. The 17 briefcase entrances mark theirs as props where the disc's entrances mark
  // superstars: in some matches sub_828CF1A0 puts a superstar's slot in one, read here as a place among the props. Slot 0
  // gave the announcers' table, which the entrance then moved into the ring (issue 115).
  if (ctx.r4.u32 && !bd::mem::try_load<u32>(ctx.r4.u32 + 4))
    return;
  __imp__sub_828E8370(ctx, base);
}
REX_EXTERN(__imp__sub_828D98E0);  // a prop given the component below
extern "C" REX_FUNC(sub_828D98E0) {
  if (REXCVAR_GET(wwe12_universe_scene_probe)) {
    static u32 s_prop = 0;
    if (const u32 prop = ctx.r3.u32; prop != s_prop) {
      s_prop = prop;
      BD_INFO("[entrance props] component given to prop {} (0x{:08X}, place {})", PropNumber(prop), prop,
              prop ? int(bd::mem::try_load<u32>(prop + 1760)) : -1);
    }
  }
  __imp__sub_828D98E0(ctx, base);
}
REX_EXTERN(__imp__sub_828D9980);
extern "C" REX_FUNC(sub_828D9980) {
  const u32 prop = ctx.r3.u32 ? bd::mem::try_load<u32>(ctx.r3.u32 + 32) : 0;
  if (!bd::mem::try_load<u32>(kEntranceManager)) {
    static u32 s_left = 0;
    if (prop != s_left) {
      BD_INFO("[entrance props] prop {} (0x{:08X}, place {}) still updated after the entrances: left out", PropNumber(prop),
              prop, prop ? int(bd::mem::try_load<u32>(prop + 1760)) : -1);
      if (REXCVAR_GET(wwe12_universe_scene_probe))
        SayProps("after the entrances");
    }
    s_left = prop;
    return;
  }
  __imp__sub_828D9980(ctx, base);
  if (!prop || !Wwe12ChamberDoorEntrance(0) || bd::mem::try_load<u32>(prop + 80) != 2555 || !Wwe12ChamberEntrances())
    return;
  static u32 s_prop = 0;
  static float s_game = 0, s_put = 0;
  static int s_drop = 0;
  const float now = bd::mem::try_load<float>(prop + 756);
  if (prop != s_prop || now != s_put)  // (written by the game again, or left as we put it)
    s_game = now;
  if (prop != s_prop)
    s_drop = REXCVAR_GET(wwe12_chamber_door_drop);
  bool say = prop != s_prop;
  s_prop = prop;
#ifdef _WIN32
  if (REXCVAR_GET(wwe12_chamber_door_adjust)) {
    static int s_wait = 0;
    const auto held = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
    const int way = int(held(VK_SUBTRACT) || held(VK_NEXT)) - int(held(VK_ADD) || held(VK_PRIOR));
    if (!way)
      s_wait = 0;
    else if (s_wait-- <= 0)
      s_drop += way, s_wait = 3, say = true;
  }
#endif
  s_put = s_game + float(s_drop);
  bd::mem::store<float>(prop + 756, s_put);
  if (say) {
    const u32 model = bd::mem::try_load<u32>(prop + 84), nodes = model ? bd::mem::try_load<u32>(model + 180) : 0;
    std::string at;
    for (u32 n = 0; nodes && n < 3; ++n)
      at += fmt::format(" ({:.1f}, {:.1f}, {:.1f})", bd::mem::try_load<float>(nodes + n * 64 + 48),
                        bd::mem::try_load<float>(nodes + n * 64 + 52), bd::mem::try_load<float>(nodes + n * 64 + 56));
    BD_INFO("[chamber door] cage {} cm lower: floor height {:.1f} (the game's {:.1f}), place ({:.1f}, {:.1f}, {:.1f}), nodes{}",
            s_drop, s_put, s_game, bd::mem::try_load<float>(prop + 752), s_put, bd::mem::try_load<float>(prop + 760), at);
  }
}
// The entrances' order (the user, 2027-01-01: the two in the ring when the bell rings must be the 5th and the 6th to have
// come in). Before a Chamber match the game puts its participants in the order chosen in the menu, or drawn (sub_82A37CE8):
// participants 0 and 1 start in the ring, 2 to 5 wait in the pods. The entrances followed the menu's places instead. Their
// order record (sub_82A3F828, r3: six s32, each side's rank, -1 none) gets the same ranks with those two sides moved last.
REX_EXTERN(__imp__sub_823F8270);
REX_EXTERN(__imp__sub_8267CD30);
void Wwe12ChamberEntranceOrder(PPCContext &ctx, u8 *base) {
  const u32 order = ctx.r3.u32;
  if (!order || !bd::mem::ready() || !ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    return;
  std::array<std::pair<int, u32>, 6> by{};  // {rank, side}, those in the ring after the others
  u32 seen = 0;
  for (u32 n = 0; n < 6; ++n) {
    PPCContext c = ctx;
    c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
    c.r3.u64 = n;
    __imp__sub_823F8270(c, base);
    __imp__sub_8267CD30(c, base);
    const u32 part = c.r3.u32, side = part ? bd::mem::try_load<u8>(part + 13) : 255;
    const int rank = side < 6 ? int32_t(bd::mem::try_load<u32>(order + 4 * side)) : -1;
    if (side > 5 || (seen >> side & 1) || rank < 0 || rank > 5 || bd::mem::try_load<u32>(part + 16) == 51200) {
      BD_INFO("[chamber entrances] order left as it is: participant {} has side {}, rank {}", n, side, rank);
      return;
    }
    seen |= 1u << side;
    by[n] = {rank + (n < 2 ? 100 : 0), side};
  }
  std::sort(by.begin(), by.end());
  std::string said;
  for (u32 k = 0; k < 6; ++k) {
    bd::mem::store<u32>(order + 4 * by[k].second, k);
    said += fmt::format(" {}", by[k].second);
  }
  BD_INFO("[chamber entrances] order of the entrances, by side:{} (the last two start in the ring)", said);
}

// Those already in, seen during the next entrances (the user, 2026-12-29: "in their pods, and the 5th in the ring while the
// 6th comes in"). Every entrance's script has five objects, 1 to 5, for them, which sub_828CF1A0 fills from the list of its
// place (+44: who, which object, their actor), standing (animation 25001 of the common ones, 100); but sub_82A3F828 leaves
// that list empty in a match of more than four (sub_82A3F2B0 isn't called). Filled here the same way, once the entrance of
// a place has its people (sub_828D11A0: r3 + 16 the place, r4 + 12 -> the entrance, + 40 its objects, 32 bytes each: + 16
// the actor, + 24 / + 28 the slots, 212 bytes), each at his own spot: slot + 16 = x, y (-120 = the mat, the cage's floor),
// z and the turn (0 = towards -z).
REXCVAR_DECLARE(bool, wwe12_chamber_door);
REX_EXTERN(__imp__sub_828D11A0);
extern "C" REX_FUNC(sub_828D11A0) {
  const u32 self = ctx.r3.u32, entrance = ctx.r4.u32 ? bd::mem::try_load<u32>(ctx.r4.u32 + 12) : 0;
  __imp__sub_828D11A0(ctx, base);
  if (!self || !entrance || !REXCVAR_GET(wwe12_chamber_door) || !ChamberEntrances(bd::mem::try_load<u8>(kMatchG)))
    return;
  const u32 place = bd::mem::try_load<u32>(self + 16), objects = bd::mem::try_load<u32>(entrance + 40);
  const u32 number = bd::mem::try_load<u16>(entrance), count = bd::mem::try_load<u16>(entrance + 34);
  if (!place || place > 5 || !objects || count < 6 || (number >= 600 && number < 1000))
    return;
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
  __imp__sub_8267CD60(c, base);
  const u32 list = c.r3.u32;
  // the pods in the game's order (its table 0x830699E0), for the participants 2 to 5; then the ring, for 0 and 1
  static constexpr float kSpots[5][4] = {{-450, -120, -450, -2.356f}, {-450, -120, 450, -0.785f},
                                         {450, -120, 450, 0.785f}, {450, -120, -450, 2.356f},
                                         {75, -120, -215, 3.0f}};
  std::string said;
  for (u32 n = 0; list && n < place; ++n) {
    const u32 from = list + n * 68, object = objects + 32 * (n + 1), slots = bd::mem::try_load<u32>(object + 28);
    const u32 who = bd::mem::try_load<u32>(from + 8), many = bd::mem::try_load<u16>(object + 24);
    if (!bd::mem::try_load<u32>(from) || who == 51200 || !slots || many > 64)
      continue;
    const int actor = int8_t(bd::mem::load<u8>(from + 38));
    const u32 spot = actor >= 2 && actor <= 5 ? u32(actor - 2) : 4;
    bd::mem::store<u32>(object + 16, u32(int32_t(actor)));
    for (u32 i = 0; i < many; ++i) {
      const u32 slot = slots + 212 * i;
      bd::mem::store<u8>(slot + 2, 1);
      bd::mem::store<u32>(slot + 4, 25001);
      bd::mem::store<u32>(slot + 8, 0);
      bd::mem::store<u32>(slot + 12, 100);
      for (u32 k = 0; k < 4; ++k)
        bd::mem::store<float>(slot + 16 + 4 * k, spot == 4 && actor == 1 && !k ? -kSpots[spot][k] : kSpots[spot][k]);
    }
    said += fmt::format(" {}:{} actor {} ({} slots)", n + 1, who, int32_t(bd::mem::load<u32>(object + 16)), many);
  }
  BD_INFO("[chamber door] entrance {} of place {}: already in{}", number, place + 1, said);
}
REX_EXTERN(__imp__sub_823C0EF0);
extern "C" REX_FUNC(sub_823C0EF0) {
  if (ChamberDoorPlaying(ctx, base))
    return;
  g_metal_since.fetch_add(1);
  __imp__sub_823C0EF0(ctx, base);
}
// The holes between the chains are in the textures' alpha (chem_yoko_temae, model 7: posts and net in one). Drawn there
// with the states left by another layer, they came out black (test 3, 2026-12-28), so the metal gets the states the
// panes' function gives its own nets (sub_823C1660), with depth written: blending +8, alpha test +12 (reference +84 = 1,
// function +88 = 5), both faces +16 = 0, depth write +72 (names deduced from the game's use of these setters).
//
// The entrances' cameras are placed as if there were no structure, and some come right against its wall (radius 700
// round the ring's centre, in cm, y -115 to -790: read in the models). Near it, the wall alone is left out: models 2 and
// 7 (posts) and 3 (net); the base, the floor and the pods stay.
REX_EXTERN(sub_82818B30);  // the calling thread's view matrix (row vectors)
REX_EXTERN(sub_82828DB0);  // depth write: read
REX_EXTERN(sub_828280B8);
REX_EXTERN(sub_82828100);
REX_EXTERN(sub_82828148);
REX_EXTERN(sub_82828190);
REX_EXTERN(sub_82828440);
REX_EXTERN(sub_828285F0);
namespace {
constexpr u32 kDrawStates = 0x8324CE70;     // -> the object the setters take
constexpr u32 kStructure = 0x8317AB70;      // -> the structure, its models from +76
constexpr float kWallRadius = 707.0f, kWallNear = 150.0f, kWallTop = -940.0f;
thread_local u32 t_wall_instead = ~0u;  // the model drawn instead of the wall's (~0: none, the wall is drawn)

u32 GuestCall(PPCContext &ctx, u8 *base, void (*f)(PPCContext &, u8 *), u32 r3, u32 r4) {
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
  c.r3.u64 = r3;
  c.r4.u64 = r4;
  f(c, base);
  return c.r3.u32;
}

bool CameraAtTheWall(PPCContext &ctx, u8 *base) {
  const u32 m = GuestCall(ctx, base, sub_82818B30, 0, 0);
  if (!m)
    return false;
  float eye[3];
  for (u32 i = 0; i < 3; ++i) {
    eye[i] = 0;
    for (u32 j = 0; j < 3; ++j)
      eye[i] -= bd::mem::load<float>(m + 48 + j * 4) * bd::mem::load<float>(m + i * 16 + j * 4);
  }
  const float r = std::sqrt(eye[0] * eye[0] + eye[2] * eye[2]);
  const bool at_wall = std::fabs(r - kWallRadius) < kWallNear && eye[1] > kWallTop;
  static std::atomic<int> s_last{-1}, s_said{0};
  if (s_last.exchange(at_wall) != int(at_wall) && s_said.fetch_add(1) < 60)
    BD_INFO("[chamber entrances] camera ({:.0f}, {:.0f}, {:.0f}), {:.0f} from the centre: wall {}", eye[0], eye[1],
            eye[2], r, at_wall ? "left out" : "drawn");
  return at_wall;
}
}  // namespace
REX_EXTERN(__imp__sub_823BFCD8);
extern "C" REX_FUNC(sub_823BFCD8) {  // the structure's model r4
  const u32 i = ctx.r4.u32;
  if (t_glass_only && i == 3) {  // (the wall's net: the floor's in its place, below)
    ctx.r4.u64 = 1;
  } else if (t_glass_only && i != 1 && i != 5 && i != 6) {  // (1, the floor's net: twice, it shows better)
    ctx.r3.u64 = EmptyModel();
    return;
  }
  if (t_wall_instead != ~0u && (i == 2 || i == 3 || i == 7))
    ctx.r4.u64 = t_wall_instead;
  __imp__sub_823BFCD8(ctx, base);
}
REX_EXTERN(__imp__sub_823C1E68);
extern "C" REX_FUNC(sub_823C1E68) {
  if (!Wwe12ChamberEntrances() || bd::mem::try_load<u32>(kPhaseWord) != 5) {
    g_metal_since.store(0);
    g_wwe12_scene_cage = false;
    __imp__sub_823C1E68(ctx, base);
    return;
  }
  const int metal = g_metal_since.exchange(0);
  if (ChamberDoorPlaying(ctx, base)) {
    if (EmptyModel() && bd::mem::try_load<u32>(kStructure)) {
      // and the floor's net round the ring: the scenes' one has its faces turned down, so it is hardly lit (the user,
      // 2026-12-29). Its fading is put back after, as below.
      const u32 net = bd::mem::try_load<u32>(bd::mem::try_load<u32>(kStructure) + (1 + 19) * 4);
      const u32 fading = net ? bd::mem::try_load<u32>(net + 236) : 0;
      t_glass_only = true;
      __imp__sub_823C1E68(ctx, base);
      t_glass_only = false;
      if (net)
        bd::mem::store<u32>(net + 236, fading);
    }
    return;
  }
  static std::atomic<int> s_said{-1};
  if (s_said.exchange(metal != 0) != int(metal != 0))
    BD_INFO("[chamber entrances] structure, entrances: the metal drawn {} time(s) by the game before the panes", metal);
  const bool at_wall = CameraAtTheWall(ctx, base);
  const u32 states = bd::mem::try_load<u32>(kDrawStates), structure = bd::mem::try_load<u32>(kStructure);
  if (!metal && states && structure) {
    const u32 depth_write = GuestCall(ctx, base, sub_82828DB0, states, 0);
    GuestCall(ctx, base, sub_828280B8, states, 1);
    GuestCall(ctx, base, sub_82828100, states, 1);
    GuestCall(ctx, base, sub_82828440, states, 1);
    GuestCall(ctx, base, sub_82828190, states, 5);
    GuestCall(ctx, base, sub_82828148, states, 0);
    GuestCall(ctx, base, sub_828285F0, states, 1);
    if (at_wall)
      t_wall_instead = 0;  // the base, drawn anyway
    GuestCall(ctx, base, __imp__sub_823C0EF0, ctx.r3.u32, ctx.r4.u32);
    t_wall_instead = ~0u;
    GuestCall(ctx, base, sub_828285F0, states, depth_write);
  }
  // The panes: the floor's net (1) instead of the wall's; they write their fading to the model, so it is put back.
  const u32 floor = at_wall && structure ? bd::mem::try_load<u32>(structure + (1 + 19) * 4) : 0;
  const u32 alpha = floor ? bd::mem::try_load<u32>(floor + 236) : 0;
  if (floor)
    t_wall_instead = 1;
  __imp__sub_823C1E68(ctx, base);
  t_wall_instead = ~0u;
  if (floor)
    bd::mem::store<u32>(floor + 236, alpha);
}

// The menus' ENTRANCE. sub_82A30688(rule) gives a rule's option block; its byte 38 is the entrances' (bit 7 = kept by
// the rule, the rest = its value): 1 in a normal match, 0x80 for the Chamber, so locked and OFF. Every menu asks there:
//  - the exhibition's own screen (superstar select): sub_828AB2E0 = "may the player change it", sub_828A9A50 = the value
//    put in the match's record (+9) when the rule is locked, sub_828A97A0 = the player's change (test 4, 2026-12-28);
//  - the other match options page (sub_82603C10, which only this file opened before: not the screen used).
// So the byte itself becomes a normal match's, in the game's memory only: the player's ON / OFF then goes to the match,
// and nothing forces it.
REX_EXTERN(__imp__sub_82A30688);
extern "C" REX_FUNC(sub_82A30688) {
  const u32 rule = ctx.r3.u32;
  __imp__sub_82A30688(ctx, base);
  if (!ChamberEntrances(rule))
    return;
  const u32 at = ctx.r3.u32 + 38;
  if (bd::mem::try_load<u8>(at) == 0x80) {
    bd::mem::store<u8>(at, u8(1));
    BD_INFO("[chamber entrances] rule {}: the menus' ENTRANCE opened (was locked, OFF)", rule);
  }
}

// The exhibition's ENTRANCE changed by the player: r4 = ON.
REX_EXTERN(__imp__sub_828A97A0);
extern "C" REX_FUNC(sub_828A97A0) {
  if (REXCVAR_GET(wwe12_chamber_entrances))
    BD_INFO("[chamber entrances] menu: ENTRANCE set to {}", ctx.r4.u32 ? "ON" : "OFF");
  __imp__sub_828A97A0(ctx, base);
}

// The Match Creator's ENVIRONMENT page (vtable 0x820281B4; the match type at +24). Its row 0 is ENTRANCE: value +372
// (0 OFF, 1 ON), allowed +376 (0 = greyed and put to OFF, 50 = the player's), DEFAULT's value +368. sub_82594188 (the page
// opened, the saved choice already in +372) puts both to 0 when the ring is the Chamber; sub_82594B60 draws the rows and
// their grey (also after DEFAULT, sub_82594080, which reads the table's 0 again). Test 5, 2026-12-28.
REX_EXTERN(__imp__sub_82594B60);
extern "C" REX_FUNC(sub_82594B60) {
  const u32 page = ctx.r3.u32;
  if (bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u32>(page + 24)))
    bd::mem::store<u32>(page + 376, 50);
  __imp__sub_82594B60(ctx, base);
}
REX_EXTERN(__imp__sub_82594188);
REX_EXTERN(__imp__sub_82593BD0);
extern "C" REX_FUNC(sub_82594188) {
  const u32 page = ctx.r3.u32;
  const bool ours = bd::mem::ready() && ChamberEntrances(bd::mem::try_load<u32>(page + 24));
  const u32 chosen = ours ? bd::mem::try_load<u32>(page + 372) : 0;
  __imp__sub_82594188(ctx, base);
  if (!ours)
    return;
  bd::mem::store<u32>(page + 368, 1);
  bd::mem::store<u32>(page + 372, chosen == 1 ? 1 : 0);
  bd::mem::store<u32>(page + 376, 50);
  GuestCall(ctx, base, __imp__sub_82593BD0, page, 0);  // the grey of the rows
  GuestCall(ctx, base, __imp__sub_82594B60, page, 0);  // the rows
  BD_INFO("[chamber entrances] Match Creator: ENTRANCE opened, now {}", chosen == 1 ? "ON" : "OFF");
}

// The ready screen (PLAY / MATCH CREATOR): in the other matches its help line at the bottom has ENTRANCE ON / OFF
// (sub_828942C0's lines 28 = ON, 30 = OFF) beside SELECT / BACK, changed by the player (sub_82575E78). The screen: +56 its
// value, +68 "may be changed", +336 -> the match's Match Creator choices (its type, then at +8 the ring). With ring 3, the
// Chamber, the game puts +68 to 0 and line 9 (SELECT / BACK alone) in three places, whatever the match's option says:
// the build (sub_82574BD8), the line (sub_825749F8), the return from the Match Creator (sub_82576120).
static bool ChamberReadyScreen(u32 screen) {
  if (!REXCVAR_GET(wwe12_chamber_entrances) || !bd::mem::ready())
    return false;
  const u32 match = bd::mem::try_load<u32>(screen + 336);
  if (!match || bd::mem::try_load<u8>(match + 8) != 3 || !ChamberEntrances(bd::mem::try_load<u32>(match)))
    return false;
  bd::mem::store<u32>(screen + 68, 1);
  return true;
}

REX_EXTERN(sub_828942C0);
REX_EXTERN(sub_828AB2C0);  // the match's ENTRANCE: 1 = ON
REX_EXTERN(__imp__sub_825749F8);
extern "C" REX_FUNC(sub_825749F8) {
  const u32 screen = ctx.r3.u32;
  if (!ChamberReadyScreen(screen)) {
    __imp__sub_825749F8(ctx, base);
    return;
  }
  const u32 on = GuestCall(ctx, base, sub_828AB2C0, bd::mem::try_load<u32>(kSetupPtr), 0);
  GuestCall(ctx, base, sub_828942C0, on ? 28 : 30, 0);
  bd::mem::store<u32>(screen + 56, on);
  BD_INFO("[chamber entrances] ready screen: ENTRANCE {} shown", on ? "ON" : "OFF");
}

REX_EXTERN(__imp__sub_82576120);
extern "C" REX_FUNC(sub_82576120) {  // a page opened from the screen closed; row 2 = MATCH CREATOR
  const u32 screen = ctx.r3.u32;
  const bool creator = REXCVAR_GET(wwe12_chamber_entrances) && bd::mem::ready() &&
                       bd::mem::try_load<u32>(screen + 276 + 4 * bd::mem::try_load<u32>(screen + 72)) == 2;
  __imp__sub_82576120(ctx, base);
  if (creator && ChamberReadyScreen(screen))
    GuestCall(ctx, base, sub_825749F8, screen, 0);
}
