// Three Stages of Hell (2.0, session Gameplay, 2026-12-08; docs/etude_types_de_match_2_0.md): PLAY > SPECIALTY >
// 3 STAGES OF HELL (wwe12_specialty_rows.cpp) > NORMAL / FCA / LMS, NORMAL / LMS / SUBMISSION. One on one, the first to win two
// falls wins; each fall under another stipulation. Phase 1: only the sets that need nothing loaded at the bell (the
// TABLE / TLC / LADDER set - the TLC rule from the bell, its prize hung again - is phase 2, after this one's test).
//
// The idea and the method are Kaiko's Three Stages of Hell of his SvR 2011 PC port (same Yuke's engine;
// port/src/three_stages.cpp of github.com/KaikoClanworth1/wwe-svr2011-pc, MIT licence, his agreement of 2026-12-07;
// credited in THIRD_PARTY.md): one match, not three (health and damage carry over); before the falls judge, a fall
// that doesn't win the match is counted for the side that beat him and taken back (lost 0, the judge goes on); the
// match's live options then switch to the next stage - only what wins a fall, from the match's own; count-outs off in
// every stage (a count-out ends the match outside the falls judge).
//   Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors. Permission is hereby granted, free of
//   charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to
//   deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge,
//   publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software
//   is furnished to do so, subject to the following conditions: The above copyright notice and this permission
//   notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS",
//   WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED.
// Written again for WWE '12's own code, read 2026-12-08:
// - The live options: G + 12 (G = 0x8317C850), the rule's OPT record copied there for the match (sub_82A39AC0 ->
//   sub_82A3E090): option k at G + 12 + k (G + 20 = option 8, the time limit - proven, wwe12_match_timer.cpp's study).
//   The options' meanings, from misc.pac's OPT records against rule 0's (the same as SvR 2011's): + 1 pinfall (2
//   anywhere), + 3 rope breaks, + 5 count-out, + 7 give up, + 17 falls count anywhere (rule 43), + 26 last man
//   standing (rule 59), + 27 disqualification; rule 67 SUBMISSION: + 1 0, + 5 0.
// - The falls judge sub_82263440 (hooked in wwe12_gauntlet_eliminator.cpp, which calls Wwe12ThreeStagesBeforeJudge
//   first): an actor in the match (+998 0) who lost (+999 != 0; +1000 the actor who beat him) ends the match when his
//   team (+2508) has no one else in it.
// - The menu: SPECIALTY > 3 STAGES OF HELL > the sets (copies of ONE ON ONE's NORMAL row, rule 0), made by
//   wwe12_specialty_rows.cpp (user's wish of 2026-12-08; first under ONE ON ONE > EXTREME RULES, as in Kaiko's port).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_three_stages, false, "WWE12",
                    "Three Stages of Hell: SPECIALTY > 3 STAGES OF HELL (two falls out of three, each "
                    "under another stipulation: NORMAL / FALLS COUNT ANYWHERE / LAST MAN STANDING, NORMAL / LAST MAN "
                    "STANDING / SUBMISSION).");

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_82257EB0);  // the match clock (frames)

namespace {
constexpr u32 kActors = 0x8317B770, kMatch = 0x8317C850, kLive = kMatch + 12, kLiveSize = 64;
constexpr u32 kState = 998, kLost = 999, kBeatenBy = 1000, kTeam = 2508, kRole = 3428;
constexpr u32 kNormalRule = 0;

enum Kind { kNormal, kFca, kLms, kSubmission };
constexpr const char *kKindName[] = {"NORMAL", "FALLS COUNT ANYWHERE", "LAST MAN STANDING", "SUBMISSION"};
constexpr const char *kKindShort[] = {"NORMAL", "FCA", "LMS", "SUBMISSION"};
constexpr Kind kSets[][3] = {{kNormal, kFca, kLms}, {kNormal, kLms, kSubmission}};
constexpr int kSetCount = int(sizeof(kSets) / sizeof(kSets[0]));
constexpr u32 kText = 43934;  // 3 STAGES OF HELL, then the sets' rows

std::vector<std::pair<u32, int>> g_spec_leaves;  // SPECIALTY > 3 STAGES OF HELL's rows (wwe12_specialty_rows.cpp): id -> set
std::atomic<int> g_chosen{-1};              // the set chosen in the menu, -1 another match

// the match
bool g_started = false;
u32 g_last_clock = 0;
int g_stage = 0;           // 0-2
int g_falls[2] = {};       // falls won: [0] actor 0's team, [1] the other one
u32 g_team0 = 0;           // actor 0's team
u8 g_live0[kLiveSize] = {};  // the match's own live options (fall 1)
char g_name[64] = {};

bool On() { return REXCVAR_GET(wwe12_three_stages) && bd::mem::ready(); }
u32 Actor(u32 i) { return bd::mem::try_load<u32>(kActors + i * 4); }
bool Running() { return On() && g_chosen.load() >= 0 && bd::mem::try_load<u8>(kMatch) == kNormalRule; }
Kind KindOf(int stage) { return kSets[std::clamp(g_chosen.load(), 0, kSetCount - 1)][std::clamp(stage, 0, 2)]; }

std::string Hex(u32 at, u32 n) {
  std::string s;
  for (u32 i = 0; i < n; ++i)
    s += fmt::format("{:02X}", bd::mem::try_load<u8>(at + i));
  return s;
}

// The live options for a stage: the match's own, then only the stage's way to win a fall (Kaiko's ApplyStage).
void ApplyStage(int stage) {
  u8 live[kLiveSize];
  std::memcpy(live, g_live0, kLiveSize);
  const auto only = [&](u8 pin, u8 give_up) {
    live[1] = pin;
    live[7] = give_up;
    live[17] = 0;
    live[26] = 0;
  };
  live[5] = 0;  // (no count-out in any stage)
  switch (KindOf(stage)) {
    case kNormal:
      break;
    case kFca:
      only(2, live[7]);
      live[17] = 1, live[3] = 0, live[27] = 0;
      break;
    case kLms:
      only(0, 0);
      live[26] = 1, live[3] = 0, live[27] = 0;
      break;
    case kSubmission:
      only(0, 1);
      break;
  }
  for (u32 i = 0; i < kLiveSize; ++i)
    bd::mem::store<u8>(kLive + i, live[i]);
  BD_INFO("[3stages] manche {} : {} ; options {}", stage + 1, kKindName[KindOf(stage)], Hex(kLive, kLiveSize));
}

u32 Clock(const PPCContext &in, u8 *base) {
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  __imp__sub_82257EB0(c, base);
  return c.r3.u32;
}
}  // namespace

// Our rows' texts and, in our match, its name with the score (the rule 0's card name, 40687).
const char *Wwe12ThreeStagesText(uint32_t id) {
  if (!REXCVAR_GET(wwe12_three_stages))
    return nullptr;
  static const char *const kTexts[] = {"3 STAGES OF HELL", "NORMAL / FCA / LMS", "NORMAL / LMS / SUBMISSION"};
  if (id >= kText && id < kText + 1 + kSetCount)
    return kTexts[id - kText];
  if (id == 40687 && g_chosen.load() >= 0 && g_started) {
    std::snprintf(g_name, sizeof(g_name), "3 STAGES OF HELL %d-%d (%s)", g_falls[0], g_falls[1], kKindShort[KindOf(g_stage)]);
    return g_name;
  }
  return nullptr;
}

// SPECIALTY > 3 STAGES OF HELL's rows (wwe12_specialty_rows.cpp, each menus' parse): id -> set.
void Wwe12ThreeStagesSpecialtyLeaves(const std::vector<std::pair<uint32_t, int>> &leaves) {
  g_spec_leaves.assign(leaves.begin(), leaves.end());
}

// A menu row chosen (wwe12_match_modes.cpp, Wwe12MatchDecide): one of our sets (by its id), another match, or a
// higher menu.
void Wwe12ThreeStagesDecide(uint32_t id, uint32_t parent, uint32_t label) {
  if (!REXCVAR_GET(wwe12_three_stages))
    return;
  for (const auto &[leaf, s] : g_spec_leaves)
    if (id && leaf == id) {
      if (g_chosen.exchange(s) != s)
        BD_INFO("[3stages] choix du menu : serie {} ({} / {} / {})", s, kKindName[kSets[s][0]], kKindName[kSets[s][1]],
                kKindName[kSets[s][2]]);
      return;
    }
  if (parent <= 14)  // (a higher menu, or another of PLAY's match lists' rows)
    if (g_chosen.exchange(-1) >= 0)
      BD_INFO("[3stages] choix du menu {} (parent {}, texte {}) : plus de 3 stages", id, parent, label);
}

// Each match frame (wwe12_match_modes.cpp's tick, any superstar, once a frame): the start (and a REMATCH's: the clock
// starts again) - fall 1, 0-0, the match's own options saved, then fall 1's applied (no count-out).
void Wwe12ThreeStagesTick(const PPCContext &ctx, u8 *base) {
  if (!Running()) {
    g_started = false;
    return;
  }
  const u32 clock = Clock(ctx, base);
  if (g_started && clock == g_last_clock)
    return;
  if (!g_started || clock < g_last_clock) {
    const bool rematch = g_started;
    g_started = true;
    g_stage = 0;
    g_falls[0] = g_falls[1] = 0;
    const u32 a0 = Actor(0);
    g_team0 = a0 ? bd::mem::try_load<u32>(a0 + kTeam) : 0;
    if (!rematch)  // (a REMATCH doesn't set the match up again: fall 1's options are the saved ones)
      for (u32 i = 0; i < kLiveSize; ++i)
        g_live0[i] = bd::mem::try_load<u8>(kLive + i);
    BD_INFO("[3stages] debut du match{} (serie {}, horloge {}) ; options du match {}", rematch ? " (REMATCH)" : "",
            g_chosen.load(), clock, Hex(kLive, kLiveSize));
    ApplyStage(0);
  }
  g_last_clock = clock;
}

// Before the falls judge (wwe12_gauntlet_eliminator.cpp's hook of sub_82263440): a fall that doesn't win the match is
// counted and taken back, and the next stage begins.
void Wwe12ThreeStagesBeforeJudge() {
  if (!Running() || !g_started || g_falls[0] >= 2 || g_falls[1] >= 2)
    return;  // (the match decided: the judge's)
  for (u32 i = 0; i < 6; ++i) {
    const u32 a = Actor(i);
    if (!a || bd::mem::try_load<u8>(a + kState) != 0 || bd::mem::try_load<u8>(a + kLost) == 0 ||
        bd::mem::try_load<u32>(a + kRole) == 1)
      continue;
    const u8 lost = bd::mem::try_load<u8>(a + kLost), by = bd::mem::try_load<u8>(a + kBeatenBy);
    const int side = bd::mem::try_load<u32>(a + kTeam) == g_team0 ? 1 : 0;  // (the side that won the fall)
    const int won = ++g_falls[side];
    BD_INFO("[3stages] manche {} ({}) : le catcheur {} perd (code {}, par {}) ; score {}-{}", g_stage + 1,
            kKindName[KindOf(g_stage)], i, lost, by, g_falls[0], g_falls[1]);
    if (won >= 2)
      return;  // (the judge ends the match)
    bd::mem::store<u8>(a + kLost, 0);  // (taken back: the match goes on)
    bd::mem::store<u8>(a + kBeatenBy, 0);
    g_stage = std::min(g_stage + 1, 2);
    ApplyStage(g_stage);
    return;
  }
}
