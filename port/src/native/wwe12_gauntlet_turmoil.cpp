// Gauntlet Turmoil (2.0, session Gameplay, docs/etude_types_de_match_2_0.md): PLAY > HANDICAP > GAUNTLET TURMOIL >
// 4 / 5 / 6 SUPERSTARS. Everyone on his own; two start, the others come in one at a time (one a minute, at once when
// one is left alone in the ring); a pin or a submission eliminates, the last one left wins.
//
// The idea is Kaiko's Gauntlet Eliminator of his SvR 2011 PC port (same Yuke's engine; port/src/gauntlet_eliminator.cpp
// of github.com/KaikoClanworth1/wwe-svr2011-pc, MIT licence, his agreement of 2026-12-07; credited in THIRD_PARTY.md):
// the game's gauntlet rule made for more people, each on a team of his own; the entries on a timer, sooner when one
// is alone; a fall that doesn't decide the match eliminates; the last fall is the judge's own.
//   Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors. Permission is hereby granted, free of
//   charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to
//   deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge,
//   publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software
//   is furnished to do so, subject to the following conditions: The above copyright notice and this permission
//   notice shall be included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS",
//   WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED.
// Written again for WWE '12's own code (its addresses and fields differ), read 2026-12-07:
// - The rule 82 GAUNTLET (misc.pac RUL, read in the player's file): 4 people, places {0, team 0}, {1, team 1} and two
//   waiting entrants {2, team 1, kind 3}, {3, team 1, kind 3}; form 8, pads' table 6, select layout 2, name 40773.
//   Ours: n people (4-6), place i = {i, team i}, kind 0 for the first two, 3 (waiting) for the others; the pads'
//   table (+24) and the select layout (+52) of a free-for-all rule of n people (14 FATAL 4-WAY, 38 five people, 35
//   6-MAN BATTLE ROYAL), as the tornado rows (wwe12_tornado.cpp). Put back at the next character select.
// - The falls judge sub_82263440: for an actor in the match (+998 0) who lost (+999 != 0), in a gauntlet it brings
//   in a waiting man of the loser's team (+2508 the same, +998 1 or 8 -> 0), then goes on with the match while that
//   team still has a man in it (+998 0, +999 0); else it ends the match (G + 336 the reason, G + 11988 the winner
//   from the loser's +1000). With a team each, the first fall would end the match. So, while at least two others are
//   still in it (in the ring or waiting), one of the others in the ring takes the loser's team for the time of the
//   judge's call: the match goes on exactly as in the game's own gauntlet when a teammate comes in, and the loser
//   leaves the same way (the gauntlet's own walk-out). The last fall is left to the judge.
// - The entries: the task sub_823FA310 walks in, in a gauntlet, an actor not entered yet (+3140 0) whose +998 is 0
//   once the match clock (sub_82257EB0: the word at 0x8317B794) passes its entry time (its participant record's
//   u16 at + 36, in seconds, x the word at 0x8324CE30; participant = sub_8267CD30(actor + 3464)). So an entrant comes
//   in by +998 = 0 and an entry time of 1 s.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_gauntlet_turmoil, false, "WWE12",
                    "Gauntlet Turmoil: HANDICAP > GAUNTLET TURMOIL > 4 / 5 / 6 SUPERSTARS (everyone on his own, entries "
                    "every minute, eliminations).");

#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>
#include <vector>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_82263440);  // the falls judge (r3: the match's judge object)
REX_EXTERN(__imp__sub_8267CD30);  // a participant's record from its number

namespace {
constexpr u32 kRulesPtr = 0x8324E238, kRuleSize = 108, kGauntlet = 82;
constexpr u32 kActors = 0x8317B770, kPhase = 0x8317B7BC, kMatch = 0x8317C850, kClock = 0x8317B794, kFps = 0x8324CE30;
constexpr u32 kState = 998, kLost = 999, kBeatenBy = 1000, kTeam = 2508, kRole = 3428, kEntered = 3140, kPart = 3464;
constexpr u32 kLabelBranch = 43912, kLabelFirst = 43913;  // GAUNTLET TURMOIL, 4 / 5 / 6 SUPERSTARS
constexpr int kEntryGap = 60;                              // seconds between two entries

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

struct Size {
  u32 people, size_from;
};
constexpr Size kSizes[] = {{4, 14}, {5, 38}, {6, 35}};

std::vector<u32> g_leaf_ids;     // our rows' ids (4, 5, 6 SUPERSTARS)
std::vector<u32> g_game_rows;    // the game's match rows (another match chosen)
std::atomic<int> g_chosen{-1};   // our row chosen (index in kSizes), -1 another match
u32 g_patched_people = 0;        // the rule 82 made ours (0: the game's own)
u8 g_saved_rule[kRuleSize] = {};

// the match
int g_next_at = kEntryGap;       // match seconds: the next entry
u32 g_last_clock = 0;
u32 g_out_logged = 0;            // the actors whose elimination was logged (bits)
int g_last_log_s = -1;

bool On() { return REXCVAR_GET(wwe12_gauntlet_turmoil) && bd::mem::ready(); }
u32 Actor(u32 i) { return bd::mem::try_load<u32>(kActors + i * 4); }
bool Running() {
  return On() && g_patched_people && bd::mem::try_load<u8>(kMatch) == kGauntlet && bd::mem::try_load<u32>(kPhase) == 1;
}
bool Fighting(u32 a) {  // in the match, not lost (the referee aside)
  return a && bd::mem::try_load<u8>(a + kState) == 0 && bd::mem::try_load<u8>(a + kLost) == 0 &&
         bd::mem::try_load<u32>(a + kRole) != 1;
}
bool Waiting(u32 a) {
  const u8 s = a ? bd::mem::try_load<u8>(a + kState) : 0;
  return a && (s == 1 || s == 8) && bd::mem::try_load<u8>(a + kLost) == 0 && bd::mem::try_load<u32>(a + kRole) == 3 &&
         bd::mem::try_load<u32>(a + kEntered) == 0;
}

void Restore() {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (!g_patched_people || !rules)
    return;
  std::memcpy(bd::mem::at<u8>(rules + kGauntlet * kRuleSize), g_saved_rule, kRuleSize);
  BD_INFO("[turmoil] regle 82 remise comme avant");
  g_patched_people = 0;
}

bool Patch(const Size &s) {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (!rules)
    return false;
  const u32 rec = rules + kGauntlet * kRuleSize, size = rules + s.size_from * kRuleSize;
  std::string bytes;
  for (u32 i = 0; i < kRuleSize; ++i)
    bytes += fmt::format("{:02X}", bd::mem::load<u8>(rec + i));
  BD_INFO("[turmoil] fiche 82 avant : {}", bytes);
  // (the record checked against the game's file: 4 people, form 8, its name, the waiting places; the size's rule:
  // its people - so a different record changes nothing)
  const u32 people = bd::mem::load<u16>(rec), form = bd::mem::load<u32>(rec + 20), name = bd::mem::load<u32>(rec + 56);
  const bool waiting = bd::mem::load<u8>(rec + 2 + 3 * 2 + 2) == 3 && bd::mem::load<u8>(rec + 2 + 3 * 3 + 2) == 3;
  if (people != 4 || form != 8 || name != 40773 || !waiting || bd::mem::load<u16>(size) != s.people) {
    BD_WARN("[turmoil] regle 82 inattendue (personnes {}, forme {}, nom {}, attente {} ; regle {} : {} personnes) : rien change",
            people, form, name, waiting, s.size_from, bd::mem::load<u16>(size));
    return false;
  }
  std::memcpy(g_saved_rule, bd::mem::at<u8>(rec), kRuleSize);
  g_patched_people = s.people;
  bd::mem::store<u16>(rec, u16(s.people));
  for (u32 p = 0; p < 6; ++p) {
    const bool in = p < s.people;
    bd::mem::store<u8>(rec + 2 + 3 * p, u8(in ? p : 0));
    bd::mem::store<u8>(rec + 3 + 3 * p, u8(in ? p : 0));
    bd::mem::store<u8>(rec + 4 + 3 * p, u8(in && p >= 2 ? 3 : 0));
  }
  bd::mem::store<u32>(rec + 24, bd::mem::load<u32>(size + 24));  // the pads' moves between the places
  bd::mem::store<u32>(rec + 52, bd::mem::load<u32>(size + 52));  // the character select's layout
  BD_INFO("[turmoil] regle 82 a {} personnes, chacun son equipe ; manettes {} et ecran de choix {} de la regle {}", s.people,
          bd::mem::load<u32>(rec + 24), bd::mem::load<u32>(rec + 52), s.size_from);
  return true;
}

u32 Participant(const PPCContext &in, u8 *base, u32 actor) {
  const u32 slot = bd::mem::try_load<u32>(actor + kPart);
  if (slot >= 43)
    return 0;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  c.r3.u64 = slot;
  __imp__sub_8267CD30(c, base);
  return c.r3.u32;
}

// The next waiting entrant (the lowest place: the select's order), or 0.
u32 NextWaiter(u32 *index) {
  for (u32 i = 0; i < 6; ++i)
    if (const u32 a = Actor(i); Waiting(a)) {
      if (index)
        *index = i;
      return a;
    }
  return 0;
}

// An entrant in: in the match (+998 0, as the judge brings in a teammate) with an entry time of 1 s - the gauntlet's
// entry task walks him to the ring.
void BringIn(const PPCContext &in, u8 *base, u32 a, u32 i, int secs, const char *why) {
  const u32 part = Participant(in, base, a);
  const u16 was = part ? bd::mem::try_load<u16>(part + 36) : 0;
  const u8 state = bd::mem::try_load<u8>(a + kState);
  if (part)
    bd::mem::store<u16>(part + 36, 1);
  bd::mem::store<u8>(a + kState, 0);
  BD_INFO("[turmoil] {} s : le catcheur {} entre ({}) ; etat {} -> 0, temps d'entree {} -> 1{}", secs, i, why, state,
          int16_t(was), part ? "" : " (fiche du participant introuvable)");
}

int Secs() {
  const u32 fps = bd::mem::try_load<u32>(kFps);
  return int(bd::mem::try_load<u32>(kClock) / (fps >= 10 && fps <= 120 ? fps : 60));
}

std::string Everyone() {
  std::string all;
  for (u32 i = 0; i < 6; ++i)
    if (const u32 a = Actor(i))
      all += fmt::format(" {}:etat {} perdu {} par {} equipe {} role {} entre {}", i, bd::mem::try_load<u8>(a + kState),
                         bd::mem::try_load<u8>(a + kLost), bd::mem::try_load<u8>(a + kBeatenBy),
                         int32_t(bd::mem::try_load<u32>(a + kTeam)), bd::mem::try_load<u32>(a + kRole),
                         bd::mem::try_load<u32>(a + kEntered));
  return all;
}
}  // namespace

// Our rows' texts.
const char *Wwe12GauntletText(uint32_t id) {
  if (!REXCVAR_GET(wwe12_gauntlet_turmoil))
    return nullptr;
  switch (id) {
    case kLabelBranch:
      return "GAUNTLET TURMOIL";
    case kLabelFirst:
      return "4 SUPERSTARS";
    case kLabelFirst + 1:
      return "5 SUPERSTARS";
    case kLabelFirst + 2:
      return "6 SUPERSTARS";
    default:
      return nullptr;
  }
}

// The menus' table being parsed (wwe12_match_modes.cpp, sub_82DE92F8, after the Special Referee's and the tornado's
// rows): GAUNTLET TURMOIL after HANDICAP's last row - a sub-menu, as the Special Referee's (wwe12_sref.cpp: it takes
// the id of the row before it, a match row with no sub-menu, since the game finds entries by a binary search on the
// ids) - and its page, 4 / 5 / 6 SUPERSTARS (copies of the GAUNTLET row: rule 82), at the table's end.
void Wwe12GauntletMenu(PPCContext &ctx) {
  if (!On())
    return;
  Restore();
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
  std::vector<u32> game_rows;
  for (u32 i = 0; i < n; ++i) {
    if (!hidden(i) && BE(rec(i) + kLink) == 0x7D0)
      game_rows.push_back(BE(rec(i) + kId));
    max_id = std::max(max_id, BE(rec(i) + kId));
    max_page = std::max(max_page, BE(rec(i) + kPage));
    if (play < 0 && !hidden(i) && BE(rec(i) + kLabel) == 41001)
      play = int(i);
  }
  if (play < 0)
    return;
  const int handicap = find(41014, BE(rec(u32(play)) + kId));
  if (handicap < 0) {
    BD_INFO("[turmoil] menu : HANDICAP introuvable, rien ajoute");
    return;
  }
  const u32 hid = BE(rec(u32(handicap)) + kId);
  const int gauntlet = find(41089, hid), model = find(41193, hid);  // GAUNTLET (rule 82), ONE ON TWO (a sub-menu)
  int last = -1;
  for (u32 i = 0; i < n; ++i)
    if (!hidden(i) && BE(rec(i) + kParent) == hid)
      last = int(i);
  bool shared_ok = last >= 0 && (BE(rec(u32(last)) + kKind) & 4) != 0;  // (the last row a match: no rows of its own)
  for (u32 i = 0; i < n && shared_ok; ++i)
    if (BE(rec(i) + kParent) == BE(rec(u32(last)) + kId))
      shared_ok = false;
  if (gauntlet < 0 || model < 0 || !shared_ok || BE(rec(u32(gauntlet)) + kRowRule) != kGauntlet ||
      BE(rec(u32(gauntlet)) + kLink) != 0x7D0) {
    BD_INFO("[turmoil] menu : page HANDICAP inattendue, rien ajoute");
    return;
  }
  std::vector<u8> out(t, t + kHead + (u32(last) + 1) * kRec);  // up to HANDICAP's last row
  std::vector<u8> tail(t + kHead + (u32(last) + 1) * kRec, t + size);
  const size_t records_after = (n - u32(last) - 1) * kRec;
  u32 added = 0;
  auto add = [&](int from, u32 label, u32 id, u32 parent, u32 page, u32 depth, u32 kind) {
    const size_t at = out.size();
    out.insert(out.end(), rec(u32(from)), rec(u32(from)) + kRec);
    u8 *r = out.data() + at;
    PutBE(r + kLabel, label);
    PutBE(r + kId, id);
    PutBE(r + kParent, parent);
    PutBE(r + kPage, page);
    PutBE(r + kKind, kind);
    r[kDepth] = u8(depth);
    r[kHide + 1] &= u8(~1u);
    ++added;
    return at;
  };
  u8 *old_last = out.data() + kHead + u32(last) * kRec;
  PutBE(old_last + kKind, BE(old_last + kKind) & ~2u);  // (no longer the page's last)
  const u32 depth = rec(u32(last))[kDepth];
  const u32 branch = BE(rec(u32(last)) + kId);
  add(model, kLabelBranch, branch, hid, BE(rec(u32(last)) + kPage), depth, 3);  // (a sub-menu, the page's last)
  out.insert(out.end(), tail.begin(), tail.begin() + records_after);
  const u32 page = ++max_page;
  std::vector<u32> ids;
  for (u32 k = 0; k < 3; ++k) {
    ids.push_back(++max_id);
    add(gauntlet, kLabelFirst + k, ids.back(), branch, page, depth + 1, k == 2 ? 7 : 5);
  }
  out.insert(out.end(), tail.begin() + records_after, tail.end());
  PutBE(out.data() + 4, total + added);
  PutBE(out.data() + 8, shown + added);
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(out.size()), 0x10);
  if (!copy)
    return;
  std::memcpy(bd::mem::at<u8>(copy), out.data(), out.size());
  g_leaf_ids = ids;
  g_game_rows = game_rows;
  BD_INFO("[turmoil] menu : GAUNTLET TURMOIL ajoute a HANDICAP (id {}), page {} : lignes {} {} {}", branch, page, ids[0], ids[1],
          ids[2]);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = u32(out.size());
}

// A menu row chosen (wwe12_match_modes.cpp, Wwe12MatchDecide): ours, another match, or a higher menu.
void Wwe12GauntletDecide(uint32_t id, uint32_t parent, uint32_t label) {
  if (!REXCVAR_GET(wwe12_gauntlet_turmoil))
    return;
  for (size_t k = 0; k < g_leaf_ids.size() && k < 3; ++k)
    if (id && g_leaf_ids[k] == id) {
      if (g_chosen.exchange(int(k)) != int(k))
        BD_INFO("[turmoil] choix du menu : GAUNTLET TURMOIL a {} (ligne {})", kSizes[k].people, id);
      return;
    }
  if (parent < 8 || std::find(g_game_rows.begin(), g_game_rows.end(), id) != g_game_rows.end())
    if (g_chosen.exchange(-1) >= 0)
      BD_INFO("[turmoil] choix du menu {} (parent {}, texte {}) : plus de Gauntlet Turmoil", id, parent, label);
}

// The character select set up for a rule (wwe12_sref.cpp's hook of sub_828AE798, first thing): the rule 82 made ours
// for our rows, the game's own put back otherwise.
void Wwe12GauntletSelect(uint32_t rule) {
  if (!bd::mem::ready())
    return;
  Restore();
  const int k = g_chosen.load();
  if (!On() || k < 0 || rule != kGauntlet)
    return;
  Patch(kSizes[k]);
}

// Each match frame (wwe12_match_modes.cpp's tick, star 0): the entries.
void Wwe12GauntletTick(const PPCContext &ctx, u8 *base) {
  if (!Running())
    return;
  const u32 clock = bd::mem::try_load<u32>(kClock);
  if (clock < g_last_clock || g_last_clock == 0) {  // (a new match, or a REMATCH: the clock starts again)
    g_next_at = kEntryGap;
    g_out_logged = 0;
    g_last_log_s = -1;
    BD_INFO("[turmoil] debut du match a {} :{}", g_patched_people, Everyone());
  }
  g_last_clock = clock;
  const int secs = Secs();
  if (secs != g_last_log_s && secs % 10 == 0) {
    g_last_log_s = secs;
    BD_INFO("[turmoil] {} s :{}", secs, Everyone());
  }
  u32 index = 0;
  const u32 waiter = NextWaiter(&index);
  if (!waiter)
    return;
  int fighting = 0;
  for (u32 i = 0; i < 6; ++i)
    fighting += Fighting(Actor(i)) ? 1 : 0;
  if (fighting <= 1) {
    BringIn(ctx, base, waiter, index, secs, "un seul dans le ring");
    g_next_at = secs + kEntryGap;
  } else if (secs >= g_next_at) {
    BringIn(ctx, base, waiter, index, secs, "a l'heure");
    g_next_at = secs + kEntryGap;
  }
}

// The falls judge: a fall that doesn't decide the match eliminates (see above).
extern "C" REX_FUNC(sub_82263440) {
  if (!Running()) {
    __imp__sub_82263440(ctx, base);
    return;
  }
  u32 buddy = 0, buddy_team = 0;
  for (u32 i = 0; i < 6 && !buddy; ++i) {
    const u32 a = Actor(i);
    if (!a || bd::mem::try_load<u8>(a + kState) != 0 || bd::mem::try_load<u8>(a + kLost) == 0 ||
        bd::mem::try_load<u32>(a + kRole) == 1)
      continue;
    u32 in_ring = 0, waiting = 0, first = 0;
    for (u32 k = 0; k < 6; ++k) {
      const u32 o = Actor(k);
      if (!o || o == a)
        continue;
      if (Fighting(o)) {
        ++in_ring;
        if (!first)
          first = o;
      } else if (Waiting(o)) {
        ++waiting;
      }
    }
    if (in_ring + waiting < 2 || !first)
      continue;  // (the last fall: the judge's; or nobody in the ring to stand for him)
    buddy = first;
    buddy_team = bd::mem::try_load<u32>(first + kTeam);
    bd::mem::store<u32>(first + kTeam, bd::mem::try_load<u32>(a + kTeam));
    if (!(g_out_logged & (1u << i))) {
      g_out_logged |= 1u << i;
      BD_INFO("[turmoil] {} s : le catcheur {} est elimine (perdu {}, par {}) ; {} dans le ring, {} en attente ;{}", Secs(), i,
              bd::mem::try_load<u8>(a + kLost), bd::mem::try_load<u8>(a + kBeatenBy), in_ring, waiting, Everyone());
    }
  }
  __imp__sub_82263440(ctx, base);
  if (buddy)
    bd::mem::store<u32>(buddy + kTeam, buddy_team);
}
