// Three Stages of Hell (2.0, session Gameplay, 2026-12-08; docs/etude_types_de_match_2_0.md): PLAY > ONE ON ONE >
// EXTREME RULES > 3 STAGES OF HELL > NORMAL / FCA / LMS, NORMAL / LMS / SUBMISSION. One on one, the first to win two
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
// - The menu: ONE ON ONE's EXTREME RULES row (rule 77) becomes a sub-menu (the gauntlet's way, a copy of HANDICAP's ONE
//   ON TWO sub-menu record with the row's own text, id, page and place - no shared id, so no arrow on another row):
//   EXTREME RULES (a copy of the old row: the same match) and 3 STAGES OF HELL, itself a sub-menu of the sets (copies of
//   ONE ON ONE's NORMAL row, rule 0). As in Kaiko's port, 3 STAGES OF HELL is under EXTREME RULES. Our pages go at the
//   table's end with new ids.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_three_stages, false, "WWE12",
                    "Three Stages of Hell: ONE ON ONE > EXTREME RULES > 3 STAGES OF HELL (two falls out of three, each "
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
constexpr u32 kNormalRule = 0, kExtremeRule = 77;

// the menus' table (wwe12_match_modes.cpp: 0x74-byte big-endian records from + 0x28; header + 4 the records)
constexpr u32 kRec = 0x74, kHead = 0x28;
constexpr u32 kLabel = 0x00, kDepth = 0x16, kPage = 0x18, kId = 0x1C, kParent = 0x38, kKind = 0x3C, kHide = 0x40, kLink = 0x54,
              kRowRule = 0x5C;
u32 BE(const u8 *p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; }
void PutBE(u8 *p, u32 v) {
  p[0] = u8(v >> 24);
  p[1] = u8(v >> 16);
  p[2] = u8(v >> 8);
  p[3] = u8(v);
}

enum Kind { kNormal, kFca, kLms, kSubmission };
constexpr const char *kKindName[] = {"NORMAL", "FALLS COUNT ANYWHERE", "LAST MAN STANDING", "SUBMISSION"};
constexpr const char *kKindShort[] = {"NORMAL", "FCA", "LMS", "SUBMISSION"};
constexpr Kind kSets[][3] = {{kNormal, kFca, kLms}, {kNormal, kLms, kSubmission}};
constexpr int kSetCount = int(sizeof(kSets) / sizeof(kSets[0]));
constexpr u32 kText = 43934;  // 3 STAGES OF HELL, then the sets' rows

std::vector<std::pair<u32, int>> g_leaves;  // our sets' rows: id -> set
std::vector<std::pair<u32, int>> g_spec_leaves;  // SPECIALTY > 3 STAGES OF HELL's rows (wwe12_specialty_rows.cpp): the same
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

// The menus' table being parsed (wwe12_match_modes.cpp, sub_82DE92F8, after the gauntlet's rows).
void Wwe12ThreeStagesMenu(PPCContext &ctx) {
  if (!On())
    return;
  const u32 table = ctx.r4.u32, size = ctx.r5.u32;
  if (!table || size < kHead + kRec)
    return;
  const u8 *t = bd::mem::at<u8>(table);
  const u32 total = BE(t + 4), shown = BE(t + 8);
  const u32 n = std::min(total, (size - kHead) / kRec);
  if (!n || shown > total)
    return;
  auto rec = [&](u32 i) { return t + kHead + i * kRec; };
  auto hidden = [&](u32 i) { return (rec(i)[kHide + 1] & 1) != 0; };
  auto find = [&](u32 label, u32 parent) {
    for (u32 i = 0; i < n; ++i)
      if (!hidden(i) && BE(rec(i) + kLabel) == label && BE(rec(i) + kParent) == parent)
        return int(i);
    return -1;
  };
  u32 max_id = 0, max_page = 0;
  int play = -1;
  for (u32 i = 0; i < n; ++i) {
    max_id = std::max(max_id, BE(rec(i) + kId));
    max_page = std::max(max_page, BE(rec(i) + kPage));
    if (play < 0 && !hidden(i) && BE(rec(i) + kLabel) == 41001)
      play = int(i);
  }
  if (play < 0)
    return;
  const u32 pid = BE(rec(u32(play)) + kId);
  const int one = find(41009, pid), handicap = find(41014, pid);
  const int model = handicap < 0 ? -1 : find(41193, BE(rec(u32(handicap)) + kId));  // ONE ON TWO (a sub-menu)
  if (one < 0 || model < 0) {
    BD_INFO("[3stages] menu : ONE ON ONE ou ONE ON TWO introuvable, rien change");
    return;
  }
  const u32 oid = BE(rec(u32(one)) + kId);
  int extreme = -1, normal = -1;
  for (u32 i = 0; i < n; ++i)
    if (!hidden(i) && BE(rec(i) + kParent) == oid && BE(rec(i) + kLink) == 0x7D0 && (BE(rec(i) + kKind) & 4)) {
      if (extreme < 0 && BE(rec(i) + kRowRule) == kExtremeRule)
        extreme = int(i);
      if (normal < 0 && BE(rec(i) + kRowRule) == kNormalRule)
        normal = int(i);
    }
  if (extreme < 0 || normal < 0) {
    BD_INFO("[3stages] menu : ONE ON ONE sans EXTREME RULES (regle 77) ou NORMAL (regle 0), rien change");
    return;
  }
  const u32 eid = BE(rec(u32(extreme)) + kId);
  for (u32 i = 0; i < n; ++i)  // (its id its own: no other row has it, none has it as parent)
    if ((i != u32(extreme) && BE(rec(i) + kId) == eid) || BE(rec(i) + kParent) == eid) {
      BD_INFO("[3stages] menu : l'id {} d'EXTREME RULES est partage (ligne {}, texte {}), rien change", eid, i, BE(rec(i) + kLabel));
      return;
    }
  std::vector<u8> out(t, t + kHead + n * kRec);
  const u32 label = BE(rec(u32(extreme)) + kLabel), depth = rec(u32(extreme))[kDepth];
  {  // EXTREME RULES: a sub-menu now
    u8 *g = out.data() + kHead + u32(extreme) * kRec;
    const u32 page = BE(g + kPage), parent = BE(g + kParent), last = BE(g + kKind) & 2;
    std::memcpy(g, rec(u32(model)), kRec);
    PutBE(g + kLabel, label);
    PutBE(g + kId, eid);
    PutBE(g + kPage, page);
    PutBE(g + kParent, parent);
    PutBE(g + kKind, 1 | last);
    g[kDepth] = u8(depth);
  }
  u32 added = 0;
  auto add = [&](const u8 *from, u32 text, u32 id, u32 parent, u32 page, u32 d, u32 kind) {
    const size_t at = out.size();
    out.insert(out.end(), from, from + kRec);
    u8 *r = out.data() + at;
    PutBE(r + kLabel, text);
    PutBE(r + kId, id);
    PutBE(r + kParent, parent);
    PutBE(r + kPage, page);
    PutBE(r + kKind, kind);
    r[kDepth] = u8(d);
    r[kHide + 1] &= u8(~1u);
    ++added;
  };
  const u32 page_er = ++max_page, page_sets = ++max_page;
  const u32 er_copy = ++max_id, hell = ++max_id;
  add(rec(u32(extreme)), label, er_copy, eid, page_er, depth + 1, 5);  // EXTREME RULES, the game's match
  add(rec(u32(model)), kText, hell, eid, page_er, depth + 1, 3);       // 3 STAGES OF HELL (last of its page)
  std::vector<std::pair<u32, int>> leaves;
  for (int s = 0; s < kSetCount; ++s) {
    const u32 id = ++max_id;
    add(rec(u32(normal)), kText + 1 + u32(s), id, hell, page_sets, depth + 2, s + 1 == kSetCount ? 7 : 5);
    leaves.emplace_back(id, s);
  }
  out.insert(out.end(), t + kHead + n * kRec, t + size);
  PutBE(out.data() + 4, total + added);
  PutBE(out.data() + 8, shown + added);
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(out.size()), 0x10);
  if (!copy)
    return;
  std::memcpy(bd::mem::at<u8>(copy), out.data(), out.size());
  g_leaves = leaves;
  BD_INFO("[3stages] menu : EXTREME RULES (id {}) devient un sous-menu ; EXTREME RULES id {}, 3 STAGES OF HELL id {}, "
          "series id {} et {} ; pages {} et {}",
          eid, er_copy, hell, leaves[0].first, leaves.back().first, page_er, page_sets);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = u32(out.size());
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
  std::vector<std::pair<u32, int>> all = g_leaves;
  all.insert(all.end(), g_spec_leaves.begin(), g_spec_leaves.end());
  for (const auto &[leaf, s] : all)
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
