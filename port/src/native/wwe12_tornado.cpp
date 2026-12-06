// Tornado matches (2.0, session Gameplay, docs/etude_types_de_match_2_0.md): three new rows of the game's own menus.
//   PLAY > 6-MAN    > TORNADO TAG            (3 on 3, everyone in the ring)       from NORMAL TAG     (rule 8)
//   PLAY > 6-MAN    > ELIMINATION TORNADO    (the same, by elimination)          from ELIMINATION TAG (rule 11)
//   PLAY > HANDICAP > TWO ON THREE TORNADO   (2 on 3, everyone in the ring)       from TWO ON THREE TAG (rule 19)
// (2 on 2 Table / Extreme Rules tornado and 2 on 2 Elimination Table Tornado are in the game already: TWO ON TWO >
// TORNADO TAG > TABLE / EXTREME RULES, TWO ON TWO > ELIMINATION TAG > TABLE TORNADO.)
//
// Read in the game's files and code (2026-12-05), as the Special Guest Referee's rows (wwe12_sref.cpp):
// - A menu row is a 0x74-byte record of the menus' table; +0x5C is the rule it plays (6-MAN NORMAL TAG 8,
//   ELIMINATION TAG 11, TWO ON THREE TAG 19). A copy of a row plays the same rule. A row added inside a page takes
//   the id of the page's last row (the game finds rows by id with a binary search) and the page's records follow each
//   other; the page's last row has kind 7, the others 5.
// - Rules: [0x8324E238] + rule x 108 (sub_82A30590), options (OPT) at the same base + 12852 + rule x 64
//   (sub_82A30688; one block of 20468 bytes, sub_82A30500). RUL: +0 people (u16), +2 six places {number, team, kind},
//   +20 the match's form (u32; 2 on 2: 7 tag / 6 tornado; 3 on 3: 12 tag / 11 tornado, as rules 40 and 108; 2 on 3: 15
//   for both, rules 19 and 111), +56 the match's name on the card (text 406NN). OPT: bit 7 = locked, bits 0-6 the value; 36 tornado,
//   58 tag; a tag rule turned tornado by the game itself (3 -> 4, 9 -> 10) also changes 5, 11, 14 and 49.
// - The form picks where everyone starts (sub_82632AD0: form - 1 -> a layout, table at 0x82032708): 2 on 2 tag (7) and
//   tornado (6) both give layout 7, so there the places' numbers (0,1,0,1 / 0,1,2,3) make the difference; but 3 on 3
//   tag (12) and the Elimination Chamber's 3 on 3 tornado (11) both give layout 13, whose places 2-5 are the
//   Chamber's pods: with numbers 0..5 our men started out of the ring (user's test of 2026-12-06). Every rule of the
//   game where 5 or 6 people all start in the ring has the form 21 (layout 15): 6-MAN BATTLE ROYAL 35 / 37,
//   ARMAGEDDON HELL IN A CELL 53, MONEY IN THE BANK 76, and 93 (five men). So ours take the form 21; the teams stay
//   the places' own (0,1,0,1,0,1 / 0,1,0,1,1).
// - The game's own 3-on-3 and 2-on-3 tornado rules exist (108, 111: story matches, KO only, no menu row): the engine
//   plays them in a ring. Here the exhibition rules 8 / 11 / 19 are made tornado ones while our row is the chosen one:
//   the places' numbers 0..n-1 (everyone in the ring at the bell), the form, the name, and the options locked to the
//   tornado values (unlocked ones come from the player's own settings of that rule). Put back at the next character
//   select (sub_828AE798, every mode's matches go through it).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_tornado, false, "WWE12",
                    "Tornado matches: 6-MAN > TORNADO TAG and ELIMINATION TORNADO, HANDICAP > TWO ON THREE TORNADO.");

#include <atomic>
#include <cstring>
#include <vector>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

namespace {
constexpr u32 kRulesPtr = 0x8324E238, kRuleSize = 108, kOptAt = 12852, kOptSize = 64;
constexpr u32 kRec = 0x74, kHead = 0x28;
constexpr u32 kLabel = 0x00, kId = 0x1C, kParent = 0x38, kKind = 0x3C, kLink = 0x54, kRowRule = 0x5C;

struct Kind {
  u32 parent;        // the page's parent row (12 6-MAN, 13 HANDICAP)
  u32 source_label;  // the game's row copied
  u32 label;         // our row's text
  u32 rule;          // the rule it plays (the source row's)
  u32 people;        // that rule's people
  u32 form_from, form_to;  // the match's form (0: kept)
  u32 name_from, name_to;  // its name's text
};
// 41090 "TORNADO TAG" (the game's own text, HANDICAP's sub-menus); 43910 / 43911 texts of ours (below).
// Names (RUL +56, the match card's; user's test of 2026-12-06: 40695 / 40698 / 40709 read there): the rules' own
// 40695 "6-MAN TAG TEAM", 40698 "ELIMINATION 6-MAN TAG", 40709 "HANDICAP TWO ON THREE TAG"; ours the game's own
// 40691 "TORNADO TAG TEAM" and 40697 "ELIMINATION TORNADO TAG". (+60 holds another name, 21269 / 21273 / 21279:
// left as it is.)
constexpr Kind kKinds[] = {
    {12, 41084, 41090, 8, 6, 12, 21, 40695, 40691},
    {12, 41085, 43910, 11, 6, 12, 21, 40698, 40697},
    {13, 41094, 43911, 19, 5, 15, 21, 40709, 40691},
};
constexpr int kCount = int(sizeof(kKinds) / sizeof(kKinds[0]));

std::atomic<int> g_chosen{-1};  // our row chosen in the menu (-1: another match)
u32 g_patched = 0xFFFFFFFF;     // the rule made tornado now
u8 g_saved_rule[kRuleSize] = {}, g_saved_opt[kOptSize] = {};

bool On() { return REXCVAR_GET(wwe12_tornado) && bd::mem::ready(); }

void Restore() {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (g_patched == 0xFFFFFFFF || !rules)
    return;
  std::memcpy(bd::mem::at<u8>(rules + g_patched * kRuleSize), g_saved_rule, kRuleSize);
  std::memcpy(bd::mem::at<u8>(rules + kOptAt + g_patched * kOptSize), g_saved_opt, kOptSize);
  BD_INFO("[tornado] regle {} remise comme avant", g_patched);
  g_patched = 0xFFFFFFFF;
}

bool Patch(const Kind &k) {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (!rules)
    return false;
  const u32 rec = rules + k.rule * kRuleSize, opt = rules + kOptAt + k.rule * kOptSize;
  // (the record checked against what the game's file says, so a wrong layout changes nothing)
  const u32 people = bd::mem::load<u16>(rec), form = bd::mem::load<u32>(rec + 20), name = bd::mem::load<u32>(rec + 56);
  if (people != k.people || (k.form_from && form != k.form_from) || name != k.name_from ||
      (bd::mem::load<u8>(opt + 36) & 0x7F) != 0 || (bd::mem::load<u8>(opt + 58) & 0x7F) != 1) {
    BD_WARN("[tornado] regle {} inattendue (personnes {}, forme {}, nom {}, options 36 {:02X} 58 {:02X}) : rien change",
            k.rule, people, form, name, bd::mem::load<u8>(opt + 36), bd::mem::load<u8>(opt + 58));
    return false;
  }
  std::memcpy(g_saved_rule, bd::mem::at<u8>(rec), kRuleSize);
  std::memcpy(g_saved_opt, bd::mem::at<u8>(opt), kOptSize);
  g_patched = k.rule;
  for (u32 p = 0; p < k.people; ++p)
    bd::mem::store<u8>(rec + 2 + 3 * p, u8(p));  // (everyone in the ring: places 0..n-1, as rules 40 / 108 / 111)
  if (k.form_to)
    bd::mem::store<u32>(rec + 20, k.form_to);
  bd::mem::store<u32>(rec + 56, k.name_to);
  // the tornado options, locked (as the game's own tornado rules, 4 / 10, but locked)
  bd::mem::store<u8>(opt + 5, 0x80);   // no count-out
  bd::mem::store<u8>(opt + 11, 0x81);
  bd::mem::store<u8>(opt + 14, 0x80);
  bd::mem::store<u8>(opt + 36, 0x81);  // tornado
  bd::mem::store<u8>(opt + 49, 0x80);
  bd::mem::store<u8>(opt + 58, 0x80);  // no tags
  BD_INFO("[tornado] regle {} en tornado : {} personnes dans le ring, forme {} -> {}, nom {} -> {}", k.rule, k.people, form,
          k.form_to ? k.form_to : form, name, k.name_to);
  return true;
}
}  // namespace

// Our rows' texts (43910 / 43911; 41090 is the game's).
const char *Wwe12TornadoText(uint32_t id) {
  if (!REXCVAR_GET(wwe12_tornado))
    return nullptr;
  if (id == 43910)
    return "ELIMINATION TORNADO";
  if (id == 43911)
    return "TWO ON THREE TORNADO";
  return nullptr;
}

// The menus' table being parsed (wwe12_match_modes.cpp, sub_82DE92F8, after the Special Referee's rows): our rows
// after each page's last row. r4 / r5 become a longer copy.
void Wwe12TornadoMenu(PPCContext &ctx) {
  if (!REXCVAR_GET(wwe12_tornado))
    return;
  const u32 table = ctx.r4.u32, size = ctx.r5.u32;
  const u32 total = table ? bd::mem::try_load<u32>(table + 4) : 0, shown = table ? bd::mem::try_load<u32>(table + 8) : 0;
  if (!table || shown == 0 || shown > total || size < kHead + shown * kRec)
    return;
  auto rec = [&](u32 i) { return table + kHead + i * kRec; };
  // per page: its last row and the source rows
  struct Add {
    u32 after;   // the record it goes after (the page's last one)
    u32 source;  // the record copied
    int kind;
  };
  std::vector<Add> adds;
  for (u32 parent : {12u, 13u}) {
    int last = -1;
    for (u32 i = 0; i < shown; ++i)
      if (bd::mem::try_load<u32>(rec(i) + kParent) == parent)
        last = int(i);
    if (last < 0 || bd::mem::try_load<u32>(rec(u32(last)) + kLink) != 0x7D0) {
      BD_INFO("[tornado] page {} : derniere ligne introuvable ou sans match, rien ajoute", parent);
      continue;
    }
    for (int k = 0; k < kCount; ++k) {
      if (kKinds[k].parent != parent)
        continue;
      int src = -1;
      for (u32 i = 0; i < shown; ++i)
        if (bd::mem::try_load<u32>(rec(i) + kParent) == parent && bd::mem::try_load<u32>(rec(i) + kLabel) == kKinds[k].source_label)
          src = int(i);
      if (src < 0 || bd::mem::try_load<u32>(rec(u32(src)) + kRowRule) != kKinds[k].rule) {
        BD_INFO("[tornado] ligne {} de la page {} introuvable (ou autre regle) : {} pas ajoutee", kKinds[k].source_label, parent,
                kKinds[k].label);
        continue;
      }
      adds.push_back({u32(last), u32(src), k});
    }
  }
  if (adds.empty())
    return;
  const u32 n = u32(adds.size());
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(size + n * kRec, 0x10);
  if (!copy)
    return;
  // header, then the records with ours after each page's last one, then whatever follows the shown records
  std::memcpy(bd::mem::at<u8>(copy), bd::mem::at<u8>(table), kHead);
  u32 out = copy + kHead;
  for (u32 i = 0; i < shown; ++i) {
    std::memcpy(bd::mem::at<u8>(out), bd::mem::at<u8>(rec(i)), kRec);
    const u32 page_last = out;
    out += kRec;
    bool any = false;
    for (const Add &a : adds) {
      if (a.after != i)
        continue;
      const Kind &k = kKinds[a.kind];
      std::memcpy(bd::mem::at<u8>(out), bd::mem::at<u8>(rec(a.source)), kRec);
      bd::mem::store<u32>(out + kLabel, k.label);
      bd::mem::store<u32>(out + kId, bd::mem::load<u32>(rec(i) + kId));  // (the page's last row's id)
      bd::mem::store<u32>(out + kKind, 5);
      BD_INFO("[tornado] ligne {} ajoutee a la page {} (copie de la ligne {}, regle {}, id {})", k.label, k.parent,
              k.source_label, k.rule, bd::mem::load<u32>(rec(i) + kId));
      out += kRec;
      any = true;
    }
    if (any) {
      bd::mem::store<u32>(page_last + kKind, 5);  // (the old last row: a choice now)
      bd::mem::store<u32>(out - kRec + kKind, 7);  // (ours, the page's last)
    }
  }
  const u32 rest = size - (kHead + shown * kRec);
  std::memcpy(bd::mem::at<u8>(out), bd::mem::at<u8>(table + kHead + shown * kRec), rest);
  bd::mem::store<u32>(copy + 4, total + n);
  bd::mem::store<u32>(copy + 8, shown + n);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = size + n * kRec;
}

// A menu row chosen (wwe12_match_modes.cpp, Wwe12MatchDecide): ours or another.
void Wwe12TornadoDecide(uint32_t id, uint32_t parent, uint32_t label) {
  (void)id;
  if (!REXCVAR_GET(wwe12_tornado))
    return;
  int chosen = -1;
  for (int k = 0; k < kCount; ++k)
    if (kKinds[k].parent == parent && kKinds[k].label == label)
      chosen = k;
  if (parent < 8 || (parent <= 14 && chosen < 0) || chosen >= 0) {
    const int was = g_chosen.exchange(chosen);
    if (was != chosen)
      BD_INFO("[tornado] choix du menu : parent {} texte {} -> {}", parent, label,
              chosen >= 0 ? int(kKinds[chosen].label) : -1);
  }
}

// The character select set up for a rule (wwe12_sref.cpp's hook of sub_828AE798, first thing): our rule made tornado
// for our row, the last one put back otherwise.
void Wwe12TornadoSelect(uint32_t rule) {
  if (!bd::mem::ready())
    return;
  Restore();
  const int k = g_chosen.load();
  if (!On() || k < 0 || kKinds[k].rule != rule)
    return;
  Patch(kKinds[k]);
}
