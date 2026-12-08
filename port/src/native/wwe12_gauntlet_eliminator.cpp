// Gauntlet Eliminator (2.0, session Gameplay; first called "Gauntlet Turmoil" - renamed on 2026-12-08: a real Gauntlet
// Turmoil is one superstar against a team, one at a time), docs/etude_types_de_match_2_0.md): PLAY > HANDICAP > GAUNTLET ELIMINATOR
// (4), (5), (6): 4 to 6 superstars. Everyone on his own; two start, the others come in one at a time (one a minute, at once when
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

REXCVAR_DEFINE_BOOL(wwe12_gauntlet_eliminator, true, "WWE12",
                    "Gauntlet Eliminator: HANDICAP > GAUNTLET ELIMINATOR (4), (5), (6) (everyone on his own, entries "
                    "every minute, eliminations).");
REXCVAR_DEFINE_BOOL(wwe12_gauntlet_1v1, true, "WWE12",
                    "Gauntlet (2K's, here wwe12_gauntlet_1v1): HANDICAP > GAUNTLET (4), (5), (6) (one on one in turn: the loser is out, the winner "
                    "stays and meets the next; the last one left wins).");
REXCVAR_DEFINE_BOOL(wwe12_gauntlet_turmoil, true, "WWE12",
                    "Gauntlet Turmoil: the game's GAUNTLET renamed GAUNTLET TURMOIL (4), plus (3), (5), (6) (your superstar "
                    "against a team, one at a time; the numbers count everyone in the match).");
REXCVAR_DEFINE_BOOL(wwe12_slobber_knocker, false, "WWE12",
                    "Slobber Knocker: SPECIALTY > SLOBBER KNOCKER 5 / 10 / 15 MINUTES (your superstar against "
                    "an endless line of 5 opponents until the time runs out; a beaten one goes back in the line).");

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

REX_EXTERN(__imp__sub_82263440);  // the falls judge (r3: the match's judge object)
REX_EXTERN(__imp__sub_8267CD30);  // a participant's record from its number
REX_EXTERN(__imp__sub_82257EB0);  // the match clock (frames), as the entry task reads it
REX_EXTERN(__imp__sub_82407DC8);  // the end scene's script number (r3: a copy of the match's setup, G's layout)

namespace {
constexpr u32 kRulesPtr = 0x8324E238, kRuleSize = 108, kGauntlet = 82;
constexpr u32 kActors = 0x8317B770, kPhase = 0x8317B7BC, kMatch = 0x8317C850, kFps = 0x8324CE30;
constexpr u32 kState = 998, kLost = 999, kBeatenBy = 1000, kTeam = 2508, kRole = 3428, kEntered = 3140, kPart = 3464;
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

// Our rows. A Gauntlet Turmoil (2026-12-08: one superstar against a team, one at a time) is the game's own gauntlet
// with 2 to 5 opponents: the player team 0, the others team 1 (the judge brings in the loser's next teammate and ends
// the match when the player loses). A Gauntlet Eliminator: everyone on his own (entries and eliminations ours).
struct Size {
  u32 label;      // the row's text (ours): 3 / 4 / 5 / 6 SUPERSTARS
  u32 people;
  u32 size_from;  // a rule of that many people: its pads' table and select layout
  bool own;       // each on his own team (Eliminator, 1v1) or the player against team 1 (Turmoil)
  bool timer;     // entries every minute (Eliminator); else only when one is left alone in the ring (1v1)
  u32 minutes = 0;  // a Slobber Knocker: its time limit (a Turmoil whose beaten opponents go back in the line)
};
// (4: the gauntlet's own pads and select - P1 against three; the user's test of 2026-12-07 with the FATAL 4-WAY's
// select made everyone a fighter, no one waited. 3: ONE ON TWO, rule 15.)
// (A Gauntlet 1v1, 2026-12-08 - 2K's "Gauntlet": two in the ring, the loser out, the winner stays and meets the next
// one, who comes in at once; the Eliminator's code without its timer. TURMOIL 4 is the game's own GAUNTLET.)
constexpr u32 kPeopleText = 43923;  // 3 SUPERSTARS (+ people - 3)
// GAUNTLET TURMOIL, GAUNTLET ELIMINATOR, GAUNTLET, SLOBBER KNOCKER (the types' page), then 5 / 10 / 15 MINUTES
constexpr u32 kTypeText = 43927;
constexpr Size kSizes[] = {{kPeopleText + 0, 3, 15, false, false}, {kPeopleText + 1, 4, kGauntlet, false, false},
                           {kPeopleText + 2, 5, 38, false, false}, {kPeopleText + 3, 6, 35, false, false},
                           {kPeopleText + 1, 4, kGauntlet, true, true}, {kPeopleText + 2, 5, 38, true, true},
                           {kPeopleText + 3, 6, 35, true, true},
                           {kPeopleText + 1, 4, kGauntlet, true, false}, {kPeopleText + 2, 5, 38, true, false},
                           {kPeopleText + 3, 6, 35, true, false},
                           {kTypeText + 4, 6, 35, false, false, 5}, {kTypeText + 5, 6, 35, false, false, 10},
                           {kTypeText + 6, 6, 35, false, false, 15}};
constexpr int kRows = int(sizeof(kSizes) / sizeof(kSizes[0]));
constexpr int kTypes = 4;
int TypeOf(const Size &z) { return z.minutes ? 3 : !z.own ? 0 : z.timer ? 1 : 2; }
bool AnyOn() {
  return REXCVAR_GET(wwe12_gauntlet_eliminator) || REXCVAR_GET(wwe12_gauntlet_turmoil) || REXCVAR_GET(wwe12_gauntlet_1v1) ||
         REXCVAR_GET(wwe12_slobber_knocker);
}
bool RowOn(const Size &z) {
  if (z.minutes)
    return REXCVAR_GET(wwe12_slobber_knocker);
  if (!z.own)  // (TURMOIL 4, the game's own GAUNTLET, is always there once the GAUNTLET row is a sub-menu)
    return z.people == 4 ? AnyOn() : REXCVAR_GET(wwe12_gauntlet_turmoil);
  return z.timer ? REXCVAR_GET(wwe12_gauntlet_eliminator) : REXCVAR_GET(wwe12_gauntlet_1v1);
}
const char *Mode(const Size &z) { return z.minutes ? "Slobber" : !z.own ? "Turmoil" : z.timer ? "Eliminator" : "1v1"; }

std::vector<std::pair<u32, int>> g_leaves;  // our "n SUPERSTARS" rows: id -> index in kSizes
std::vector<std::pair<u32, int>> g_spec_leaves;  // SPECIALTY > SLOBBER KNOCKER's rows (wwe12_specialty_rows.cpp): the same
std::atomic<int> g_chosen{-1};   // our row chosen (index in kSizes), -1 another match
u32 g_patched_people = 0;        // the rule 82 made ours (0: the game's own)
bool g_patched_own = false;      // ... for an Eliminator or a 1v1 (else a Turmoil)
bool g_patched_timer = false;    // ... with entries every minute (Eliminator)
u32 g_patched_minutes = 0;       // ... a Slobber Knocker of that many minutes
u8 g_saved_rule[kRuleSize] = {};
u8 g_saved_time = 0;             // the rule 82's time limit option (OPT 8) before ours
constexpr u32 kOptTime = 12852 + kGauntlet * 64 + 8;  // (OPT: rules + 12852 + rule x 64; bit 7 locked, 0-6 the value)

// the match
int g_next_at = kEntryGap;       // match seconds: the next entry
u32 g_last_clock = 0;
bool g_started = false;          // this match's start seen
std::string g_last_state;        // the actors' last logged state
u32 g_out_logged = 0;            // the actors whose elimination was logged (bits)
int g_beaten = 0;                // a Slobber Knocker: the opponents beaten
u32 g_lost_seen = 0;             // ... the opponents whose fall was counted (bits; cleared when he waits again)
char g_slobber_name[48] = {};    // ... the match's name with the count

bool On() { return AnyOn() && bd::mem::ready(); }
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
  if (g_patched_minutes)
    bd::mem::store<u8>(rules + kOptTime, g_saved_time);
  g_patched_minutes = 0;
  BD_INFO("[gauntlet] regle 82 remise comme avant");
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
  BD_INFO("[gauntlet] fiche 82 avant : {}", bytes);
  // (the record checked against the game's file: 4 people, form 8, its name, the waiting places; the size's rule:
  // its people - so a different record changes nothing)
  const u32 people = bd::mem::load<u16>(rec), form = bd::mem::load<u32>(rec + 20), name = bd::mem::load<u32>(rec + 56);
  const bool waiting = bd::mem::load<u8>(rec + 2 + 3 * 2 + 2) == 3 && bd::mem::load<u8>(rec + 2 + 3 * 3 + 2) == 3;
  if (people != 4 || form != 8 || name != 40773 || !waiting || bd::mem::load<u16>(size) != s.people) {
    BD_WARN("[gauntlet] regle 82 inattendue (personnes {}, forme {}, nom {}, attente {} ; regle {} : {} personnes) : rien change",
            people, form, name, waiting, s.size_from, bd::mem::load<u16>(size));
    return false;
  }
  std::memcpy(g_saved_rule, bd::mem::at<u8>(rec), kRuleSize);
  g_patched_people = s.people;
  g_patched_own = s.own;
  g_patched_timer = s.timer;
  g_patched_minutes = s.minutes;
  if (s.minutes) {  // (the time limit locked to ours: the options' screen shows it, the match copies it to G + 20)
    g_saved_time = bd::mem::load<u8>(rules + kOptTime);
    bd::mem::store<u8>(rules + kOptTime, u8(0x80 | s.minutes));
    BD_INFO("[gauntlet] Slobber Knocker : limite de temps (option 8) {:02X} -> {:02X}", g_saved_time, 0x80 | s.minutes);
  }
  bd::mem::store<u16>(rec, u16(s.people));
  for (u32 p = 0; p < 6; ++p) {
    const bool in = p < s.people;
    bd::mem::store<u8>(rec + 2 + 3 * p, u8(in ? p : 0));
    bd::mem::store<u8>(rec + 3 + 3 * p, u8(!in ? 0 : s.own ? p : p == 0 ? 0 : 1));
    bd::mem::store<u8>(rec + 4 + 3 * p, u8(in && p >= 2 ? 3 : 0));
  }
  bd::mem::store<u32>(rec + 24, bd::mem::load<u32>(size + 24));  // the pads' moves between the places
  bd::mem::store<u32>(rec + 52, bd::mem::load<u32>(size + 52));  // the character select's layout
  BD_INFO("[gauntlet] regle 82 a {} personnes, {} ; manettes {} et ecran de choix {} de la regle {}", s.people,
          s.own ? (s.timer ? "chacun son equipe (Eliminator)" : "chacun son equipe (1v1)")
                : s.minutes ? "le joueur contre l'equipe 1 (Slobber Knocker)" : "le joueur contre l'equipe 1 (Turmoil)",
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
  BD_INFO("[gauntlet] {} s : le catcheur {} entre ({}) ; etat {} -> 0, temps d'entree {} -> 1{}", secs, i, why, state,
          int16_t(was), part ? "" : " (fiche du participant introuvable)");
}

// The match clock, from the game's own reader (sub_82257EB0: the word at 0x8317B7D4 in a match; the word read first,
// 0x8317B794, stayed 0 - user's test of 2026-12-07: the start was seen again at every frame).
u32 g_clock = 0;
u32 Clock(const PPCContext &in, u8 *base) {
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  __imp__sub_82257EB0(c, base);
  return c.r3.u32;
}
int Secs() {
  const u32 fps = bd::mem::try_load<u32>(kFps);
  return int(g_clock / (fps >= 10 && fps <= 120 ? fps : 60));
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

// A Slobber Knocker's line (each match frame, after the Turmoil's entries). The opponents are team 1. A fall counts
// once (+999 0 -> not 0 while in the match). The beaten one walks out (the gauntlet's own walk-out: +998 4 at once,
// +999 back to 0 when it ends, about 4 s - user's 1v1 test of 2026-12-08, gauntlet5.log); then he waits again, as at
// the start: +998 1, role 3 (the entry task, sub_823FA310, takes in a gauntlet an actor with +1028 0, +3140 0 and
// +998 0; the judge calls a waiting teammate by +998 1 / 8 -> 0), +3140 0, +1000 0, +1752 0 (the entry task's own
// step), an entry time of 1 s. His damage stays (nothing reloaded, as Kaiko's last version).
void SlobberQueue(const PPCContext &ctx, u8 *base, int secs) {
  for (u32 i = 1; i < 6; ++i) {
    const u32 a = Actor(i);
    if (!a || bd::mem::try_load<u32>(a + kTeam) != 1 || bd::mem::try_load<u32>(a + kRole) == 1)
      continue;
    const u8 state = bd::mem::try_load<u8>(a + kState), lost = bd::mem::try_load<u8>(a + kLost);
    if (state == 0 && lost != 0 && !(g_lost_seen & (1u << i))) {
      g_lost_seen |= 1u << i;
      ++g_beaten;
      BD_INFO("[gauntlet] {} s : Slobber Knocker, le catcheur {} est battu (perdu {}) : BEATEN {}", secs, i, lost, g_beaten);
    }
    if (state != 4 || lost != 0 || bd::mem::try_load<u32>(a + 1028) != 0)
      continue;  // (still in the ring, waiting, or walking out)
    const u32 part = Participant(ctx, base, a);
    bd::mem::store<u8>(a + kState, 1);
    bd::mem::store<u8>(a + kBeatenBy, 0);
    bd::mem::store<u32>(a + kEntered, 0);
    bd::mem::store<u32>(a + 1752, 0);
    bd::mem::store<u32>(a + kRole, 3);
    if (part)
      bd::mem::store<u16>(part + 36, 1);
    g_lost_seen &= ~(1u << i);
    BD_INFO("[gauntlet] {} s : Slobber Knocker, le catcheur {} est sorti et se remet en attente{}", secs, i,
            part ? "" : " (fiche du participant introuvable)");
  }
}
}  // namespace

// Our rows' texts.
const char *Wwe12GauntletText(uint32_t id) {
  if (!AnyOn())
    return nullptr;
  static const char *const kTypeNames[] = {"GAUNTLET TURMOIL", "GAUNTLET ELIMINATOR", "GAUNTLET", "SLOBBER KNOCKER",
                                           "5 MINUTES", "10 MINUTES", "15 MINUTES"};
  static const char *const kPeople[] = {"3 SUPERSTARS", "4 SUPERSTARS", "5 SUPERSTARS", "6 SUPERSTARS"};
  if (id >= kTypeText && id < kTypeText + 7) {
    // (each type / time text logged the first time the game asks for it: a row drawn - user's test of 2026-12-08,
    // SLOBBER KNOCKER not seen in GAUNTLET's page although the table has it)
    static std::atomic<u32> s_asked{0};
    if (!(s_asked.fetch_or(1u << (id - kTypeText)) & (1u << (id - kTypeText))))
      BD_INFO("[gauntlet] texte {} demande par le jeu : {}", id, kTypeNames[id - kTypeText]);
    return kTypeNames[id - kTypeText];
  }
  if (id >= kPeopleText && id < kPeopleText + 4)
    return kPeople[id - kPeopleText];
  // (the rule 82's names on the match's screens - the match kind's, the card's - for a match of ours: its type)
  if ((id == 27482 || id == 40773) && g_patched_people && g_patched_minutes) {
    // (the count: a text copied again at each read - wwe12_match_modes.cpp)
    if (g_beaten > 0)
      std::snprintf(g_slobber_name, sizeof(g_slobber_name), "SLOBBER KNOCKER - BEATEN: %d", g_beaten);
    else
      std::snprintf(g_slobber_name, sizeof(g_slobber_name), "SLOBBER KNOCKER");
    return g_slobber_name;
  }
  if ((id == 27482 || id == 40773) && g_patched_people)
    return !g_patched_own ? "GAUNTLET TURMOIL" : g_patched_timer ? "GAUNTLET ELIMINATOR" : "GAUNTLET";
  return nullptr;
}

// The menus' table being parsed (wwe12_match_modes.cpp, sub_82DE92F8, after the Special Referee's and the tornado's
// rows; user's wish of 2026-12-08: one GAUNTLET row, not a dozen). HANDICAP's GAUNTLET row becomes a sub-menu (a copy
// of ONE ON TWO's record, the GAUNTLET row's own text, id, page and place): GAUNTLET TURMOIL / GAUNTLET ELIMINATOR /
// GAUNTLET, each a sub-menu of 3 / 4 / 5 / 6 SUPERSTARS (copies of the old GAUNTLET row: rule 82). The game finds
// entries by a binary search on the ids (they go up along the table; a page's records follow each other) and a
// sub-page's rows by their parent's id: a sub-menu sharing a row's id gave that row a sub-menu's arrow (user's capture
// of 2026-12-07). So no sub-menu here shares an id: GAUNTLET keeps its own (the tornado's row, which shared it, now goes
// after TWO ON THREE TAG with that row's id - wwe12_tornado.cpp), and our pages go at the table's end with new ids, as
// the Special Referee's.
void Wwe12GauntletMenu(PPCContext &ctx) {
  // (SLOBBER KNOCKER is in SPECIALTY - wwe12_specialty_rows.cpp, user's wish of 2026-12-08 - not in GAUNTLET's page)
  if (!On() || !(REXCVAR_GET(wwe12_gauntlet_eliminator) || REXCVAR_GET(wwe12_gauntlet_turmoil) || REXCVAR_GET(wwe12_gauntlet_1v1)))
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
  for (u32 i = 0; i < n; ++i) {
    max_id = std::max(max_id, BE(rec(i) + kId));
    max_page = std::max(max_page, BE(rec(i) + kPage));
    if (play < 0 && !hidden(i) && BE(rec(i) + kLabel) == 41001)
      play = int(i);
  }
  if (play < 0)
    return;
  const int handicap = find(41014, BE(rec(u32(play)) + kId));
  if (handicap < 0) {
    BD_INFO("[gauntlet] menu : HANDICAP introuvable, rien change");
    return;
  }
  const u32 hid = BE(rec(u32(handicap)) + kId);
  const int gauntlet = find(41089, hid), model = find(41193, hid);  // GAUNTLET (rule 82), ONE ON TWO (a sub-menu)
  if (gauntlet < 0 || model < 0 || BE(rec(u32(gauntlet)) + kRowRule) != kGauntlet || BE(rec(u32(gauntlet)) + kLink) != 0x7D0) {
    BD_INFO("[gauntlet] menu : page HANDICAP inattendue, rien change");
    return;
  }
  const u32 gid = BE(rec(u32(gauntlet)) + kId);
  for (u32 i = 0; i < n; ++i)  // (its id its own: no other row has it, none has it as parent)
    if ((i != u32(gauntlet) && BE(rec(i) + kId) == gid) || BE(rec(i) + kParent) == gid) {
      BD_INFO("[gauntlet] menu : l'id {} de GAUNTLET est partage (ligne {}, texte {}), rien change", gid, i, BE(rec(i) + kLabel));
      return;
    }
  std::vector<u8> out(t, t + kHead + n * kRec);  // the records; the bytes after them follow ours
  // GAUNTLET: a sub-menu now (ONE ON TWO's record with GAUNTLET's text, id, page, parent, place and "last" bit)
  {
    u8 *g = out.data() + kHead + u32(gauntlet) * kRec;
    const u8 *m = rec(u32(model));
    const u32 label = BE(g + kLabel), page = BE(g + kPage), parent = BE(g + kParent), last = BE(g + kKind) & 2;
    const u8 depth = g[kDepth];
    std::memcpy(g, m, kRec);
    PutBE(g + kLabel, label);
    PutBE(g + kId, gid);
    PutBE(g + kPage, page);
    PutBE(g + kParent, parent);
    PutBE(g + kKind, 1 | last);
    g[kDepth] = depth;
  }
  u32 added = 0;
  auto add = [&](const u8 *from, u32 label, u32 id, u32 parent, u32 page, u32 depth, u32 kind) {
    const size_t at = out.size();
    out.insert(out.end(), from, from + kRec);
    u8 *r = out.data() + at;
    PutBE(r + kLabel, label);
    PutBE(r + kId, id);
    PutBE(r + kParent, parent);
    PutBE(r + kPage, page);
    PutBE(r + kKind, kind);
    r[kDepth] = u8(depth);
    r[kHide + 1] &= u8(~1u);
    ++added;
  };
  const u32 depth = rec(u32(gauntlet))[kDepth];
  std::vector<int> types;
  for (int type = 0; type < kTypes; ++type)
    for (int k = 0; k < kRows; ++k)
      if (TypeOf(kSizes[k]) == type && RowOn(kSizes[k]) && !kSizes[k].minutes) {
        types.push_back(type);
        break;
      }
  const u32 types_page = ++max_page;
  std::vector<u32> type_ids;
  for (size_t i = 0; i < types.size(); ++i) {
    type_ids.push_back(++max_id);
    add(rec(u32(model)), kTypeText + u32(types[i]), type_ids.back(), gid, types_page, depth + 1, i + 1 == types.size() ? 3 : 1);
  }
  std::vector<std::pair<u32, int>> leaves;
  std::string list;
  for (size_t i = 0; i < types.size(); ++i) {
    const u32 page = ++max_page;
    std::vector<int> rows;
    for (int k = 0; k < kRows; ++k)
      if (TypeOf(kSizes[k]) == types[i] && RowOn(kSizes[k]) && !kSizes[k].minutes)
        rows.push_back(k);
    for (size_t j = 0; j < rows.size(); ++j) {
      const u32 id = ++max_id;
      add(rec(u32(gauntlet)), kSizes[rows[j]].label, id, type_ids[i], page, depth + 2, j + 1 == rows.size() ? 7 : 5);
      leaves.emplace_back(id, rows[j]);
      list += fmt::format(" {}:{}/{}", id, Mode(kSizes[rows[j]]), kSizes[rows[j]].people);
    }
  }
  out.insert(out.end(), t + kHead + n * kRec, t + size);
  PutBE(out.data() + 4, total + added);
  PutBE(out.data() + 8, shown + added);
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(out.size()), 0x10);
  if (!copy)
    return;
  std::memcpy(bd::mem::at<u8>(copy), out.data(), out.size());
  g_leaves = leaves;
  std::string tlist;
  for (size_t i = 0; i < types.size(); ++i)
    tlist += fmt::format(" {}:{}", type_ids[i], kTypeText + u32(types[i]));
  BD_INFO("[gauntlet] menu : GAUNTLET (id {}) devient un sous-menu ; pages {} a {} ; types id:texte (page {}) :{} ; lignes "
          "id:type/catcheurs :{}", gid, types_page, max_page, types_page, tlist, list);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = u32(out.size());
}

// SPECIALTY > SLOBBER KNOCKER's rows (wwe12_specialty_rows.cpp, each menus' parse): id -> the minutes' rank (5 / 10 /
// 15), as our Slobber Knocker rows.
void Wwe12GauntletSpecialtyLeaves(const std::vector<std::pair<uint32_t, int>> &leaves) {
  std::vector<std::pair<u32, int>> mine;
  for (const auto &[id, m] : leaves) {
    int seen = 0;
    for (int k = 0; k < kRows; ++k)
      if (kSizes[k].minutes && seen++ == m)
        mine.emplace_back(id, k);
  }
  g_spec_leaves = mine;
}

// A menu row chosen (wwe12_match_modes.cpp, Wwe12MatchDecide): one of our "n SUPERSTARS" rows (by its id, unique),
// another match, or a higher menu.
void Wwe12GauntletDecide(uint32_t id, uint32_t parent, uint32_t label) {
  if (!AnyOn())
    return;
  std::vector<std::pair<u32, int>> all = g_leaves;
  all.insert(all.end(), g_spec_leaves.begin(), g_spec_leaves.end());
  for (const auto &[leaf, k] : all)
    if (id && leaf == id) {
      if (g_chosen.exchange(k) != k)
        BD_INFO("[gauntlet] choix du menu : {} a {} (ligne {})", Mode(kSizes[k]), kSizes[k].people, id);
      return;
    }
  if (parent <= 14)  // (a higher menu, or another of PLAY's match lists' rows)
    if (g_chosen.exchange(-1) >= 0)
      BD_INFO("[gauntlet] choix du menu {} (parent {}, texte {}) : plus de gauntlet a nous", id, parent, label);
}

// The character select set up for a rule (wwe12_sref.cpp's hook of sub_828AE798, first thing): the rule 82 made ours
// for our rows, the game's own put back otherwise.
void Wwe12GauntletSelect(uint32_t rule) {
  if (!bd::mem::ready())
    return;
  Restore();
  const int k = g_chosen.load();
  if (!On() || k < 0 || rule != kGauntlet || !RowOn(kSizes[k]))
    return;
  Patch(kSizes[k]);
}

// The match prepared from a rule (wwe12_sref.cpp's hook of sub_82A39AC0(manager, rule, the player's options of that
// rule or 0), which copies the options into G + 12): a Slobber Knocker's time limit. Written at the match's start it
// came too late (user's test of 2026-12-08: G+20 0 at the start, then 5: no TIME OUT at 300 s, the clock set up with
// none). So: before, the player's options get our minutes at + 8 (option 8, the time limit), put back after the copy;
// after, G + 20 is checked (and set if the copy didn't take it).
void Wwe12GauntletPrepare(uint32_t rule, uint32_t options, bool after) {
  static u8 s_saved = 0;
  static bool s_wrote = false;
  if (!On() || !g_patched_minutes || rule != kGauntlet)
    return;
  if (!after) {
    s_wrote = options && bd::mem::ready();
    if (s_wrote) {
      s_saved = bd::mem::try_load<u8>(options + 8);
      bd::mem::store<u8>(options + 8, u8(g_patched_minutes));
    }
    BD_INFO("[gauntlet] Slobber Knocker : preparation du match, options {:08X} +8 {} -> {} ; G+20 avant {}", options, s_saved,
            g_patched_minutes, bd::mem::try_load<u8>(kMatch + 20));
    return;
  }
  if (s_wrote)
    bd::mem::store<u8>(options + 8, s_saved);
  const u8 now = bd::mem::try_load<u8>(kMatch + 20);
  if (now != g_patched_minutes)
    bd::mem::store<u8>(kMatch + 20, u8(g_patched_minutes));
  BD_INFO("[gauntlet] Slobber Knocker : match prepare, G+20 = {}{} ; options du joueur remises ({})", now,
          now != g_patched_minutes ? fmt::format(" -> {}", g_patched_minutes) : "", s_saved);
}

// A place's kind set in the match's setup (wwe12_sref.cpp's hook of sub_82A36150: the select's commit sets each chosen
// place's kind itself, 0 a fighter - wwe12_sref.cpp): for a Gauntlet Eliminator, the places 2 and after wait (kind 3).
uint32_t Wwe12GauntletKind(uint32_t place, uint32_t kind) {
  if (!On() || !g_patched_people || place < 2 || place >= g_patched_people || kind != 0)
    return kind;
  BD_INFO("[gauntlet] la place {} : genre 0 -> 3 (attend son entree)", place);
  return 3;
}

// Each match frame (wwe12_match_modes.cpp's tick, star 0): the entries.
void Wwe12GauntletTick(const PPCContext &ctx, u8 *base) {
  if (!Running()) {
    g_started = false;
    return;
  }
  const u32 clock = Clock(ctx, base);
  if (g_started && clock == g_last_clock)
    return;  // (called from every superstar's update: once a frame)
  g_clock = clock;
  if (!g_started || g_clock < g_last_clock) {  // (once a match - and a REMATCH: the clock starts again)
    g_started = true;
    g_next_at = kEntryGap;
    g_out_logged = 0;
    g_beaten = 0;
    g_lost_seen = 0;
    g_last_state.clear();
    if (g_patched_minutes)  // (set as the match was prepared - Wwe12GauntletPrepare; written here it came too late)
      BD_INFO("[gauntlet] Slobber Knocker : limite de temps G+20 = {} au debut", bd::mem::try_load<u8>(kMatch + 20));
    BD_INFO("[gauntlet] debut du match ({}) a {} (horloge {})", !g_patched_own ? "Turmoil" : g_patched_timer ? "Eliminator" : "1v1", g_patched_people,
            g_clock);
  }
  g_last_clock = g_clock;
  const int secs = Secs();
  if (const std::string now = Everyone(); now != g_last_state) {  // (the actors' state, when it changes)
    g_last_state = now;
    BD_INFO("[gauntlet] {} s :{}", secs, now);
  }
  if (!g_patched_own) {
    // (a Turmoil: the game brings the next one in - its judge sets his +998 to 0; the entry task walks him in once
    // his entry time, if any, has passed: none for the places the game's gauntlet doesn't have -> 1 s)
    for (u32 i = 2; i < 6; ++i) {
      const u32 a = Actor(i);
      if (!a || bd::mem::try_load<u8>(a + kState) != 0 || bd::mem::try_load<u32>(a + kEntered) != 0 ||
          bd::mem::try_load<u32>(a + kRole) != 3)
        continue;
      const u32 part = Participant(ctx, base, a);
      if (part && int16_t(bd::mem::try_load<u16>(part + 36)) <= 0) {
        bd::mem::store<u16>(part + 36, 1);
        BD_INFO("[gauntlet] {} s : le catcheur {} appele n'avait pas de temps d'entree : 1 s", secs, i);
      }
    }
    if (g_patched_minutes)
      SlobberQueue(ctx, base, secs);
    return;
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
  } else if (g_patched_timer && secs >= g_next_at) {
    BringIn(ctx, base, waiter, index, secs, "a l'heure");
    g_next_at = secs + kEntryGap;
  }
}

// The falls judge: a fall that doesn't decide the match eliminates (see above). A Slobber Knocker (a Turmoil): the
// game's own judge; only a warning when no opponent waits (the judge would end the match: the line came round too fast).
void Wwe12ThreeStagesBeforeJudge();  // wwe12_three_stages.cpp: a fall that doesn't win a Three Stages of Hell

extern "C" REX_FUNC(sub_82263440) {
  Wwe12ThreeStagesBeforeJudge();
  if (!Running() || !g_patched_own) {  // (a Turmoil: the game's own judge)
    if (Running() && g_patched_minutes) {
      bool fall = false, waiter = false;
      for (u32 i = 1; i < 6; ++i)
        if (const u32 a = Actor(i); a && bd::mem::try_load<u32>(a + kTeam) == 1) {
          fall |= bd::mem::try_load<u8>(a + kState) == 0 && bd::mem::try_load<u8>(a + kLost) != 0;
          waiter |= Waiting(a);
        }
      if (fall && !waiter)
        BD_WARN("[gauntlet] {} s : Slobber Knocker, un adversaire battu et personne en attente (fin du match par le juge) ;{}",
                Secs(), Everyone());
    }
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
    if (!(g_out_logged & (1u << i))) {
      g_out_logged |= 1u << i;
      BD_INFO("[gauntlet] {} s : le catcheur {} est elimine (perdu {}, par {}) ; {} dans le ring, {} en attente ;{}", Secs(), i,
              bd::mem::try_load<u8>(a + kLost), bd::mem::try_load<u8>(a + kBeatenBy), in_ring, waiting, Everyone());
    }
    buddy = first;  // (after the log: the teams as they are)
    buddy_team = bd::mem::try_load<u32>(first + kTeam);
    bd::mem::store<u32>(first + kTeam, bd::mem::try_load<u32>(a + kTeam));
  }
  __imp__sub_82263440(ctx, base);
  if (buddy)
    bd::mem::store<u32>(buddy + kTeam, buddy_team);
}

// The end scene's script (sub_82407DC8(the match's setup copy)): with a time limit (+ 20) it asks the 80xx scenes - in a
// Slobber Knocker, 8050, its winner behind a cage's mesh (user's test of 2026-12-08). A Slobber Knocker's end has the
// normal one (6000 + the winner): the limit hidden from it for the call.
extern "C" REX_FUNC(sub_82407DC8) {
  const u32 setup = ctx.r3.u32;
  u8 limit = 0;
  const bool ours = On() && g_patched_minutes && setup && bd::mem::try_load<u8>(setup) == kGauntlet &&
                    (limit = bd::mem::try_load<u8>(setup + 20)) != 0;
  if (ours)
    bd::mem::store<u8>(setup + 20, 0);
  __imp__sub_82407DC8(ctx, base);
  if (ours) {
    bd::mem::store<u8>(setup + 20, limit);
    BD_INFO("[gauntlet] Slobber Knocker : scene de fin normale (limite {} cachee pour le choix de la scene)", limit);
  }
}
