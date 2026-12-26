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

REXCVAR_DEFINE_BOOL(wwe12_tornado, true, "WWE12",
                    "Tornado matches: 6-MAN > TORNADO TAG and ELIMINATION TORNADO, HANDICAP > TWO ON THREE TORNADO.");

REXCVAR_DEFINE_BOOL(wwe12_2v2v2, true, "WWE12",
                    "6-MAN > 2 ON 2 ON 2 and 2 ON 2 ON 2 HARDCORE (SvR 2008's: three teams of two, all in the ring; "
                    "a row of the select screen = a team).");

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__ANDROID__) || defined(WWE12_IOS)
#include <windows.h>
#endif

#include <atomic>
#include <cstring>
#include <vector>

#include <rex/runtime.h>

#include "svr_hook.h"

REX_EXTERN(__imp__sub_824F7C28);  // a 2D picture drawn (this, ?, place floats, {+0 / +4 floats, +48 picture number}, r7)
#include "core/logging.h"
#include "core/memory_helpers.h"

namespace {
constexpr u32 kRulesPtr = 0x8324E238, kRuleSize = 108;
constexpr u32 kRec = 0x74, kHead = 0x28;
constexpr u32 kLabel = 0x00, kId = 0x1C, kParent = 0x38, kKind = 0x3C, kLink = 0x54, kRowRule = 0x5C;

struct Kind {
  u32 parent;        // the page's parent row (12 6-MAN, 13 HANDICAP)
  u32 source_label;  // the game's row copied
  u32 label;         // our row's text
  u32 source_rule;   // that row's rule (checked)
  u32 rule;          // the rule our row plays: the game's own tornado rule, given more people
  u32 name;          // its name (checked: RUL +56)
  u32 size_from;     // a game's rule of that many people: its pads' table (+24) and select layout (+52)
  u32 people, form;
  u8 num[6], team[6];
  bool hardcore;  // no DQ + extreme rules (OPT 4 / 56 locked on)
  bool rows = false;  // three teams of two: the select screen's rows are the teams (its layout's lists changed)
};
// Try 3 (2026-12-06). Tries 1-2 turned the tag rules 8 / 11 / 19 into tornado ones by their record and options: the
// partners still started on the apron (user's tests), and the match never reads the live tornado / tag options
// (G + 12 + 36 / 58: one reader of 36, sub_8224A0E8, none of 58), so the tag start comes from the rule itself. Now
// our rows play the game's own tornado rules, 4 TORNADO TAG TEAM and 10 ELIMINATION TORNADO TAG (all in the ring at
// the bell, the user's capture of a 2 on 2), given more people as the Special Guest Referee's rows do (wwe12_sref.cpp:
// the people, the places, the pads' table + 24 and the select's layout + 52 of a rule of that size). The places are
// Yuke's own: rule 94 (a 3 on 3 tornado: form 6, numbers 0,1,2,3,1,2, teams 0,1,0,1,0,1) and rule 111 (a 2 on 3
// tornado: form 15, numbers 0..4, teams 0,1,0,1,1). Their options stay the tornado rule's own.
constexpr Kind kKinds[] = {
    {12, 41084, 41090, 8, 4, 40691, 8, 6, 6, {0, 1, 2, 3, 1, 2}, {0, 1, 0, 1, 0, 1}, false},
    {12, 41085, 43910, 11, 10, 40697, 8, 6, 6, {0, 1, 2, 3, 1, 2}, {0, 1, 0, 1, 0, 1}, false},
    {13, 41094, 43911, 19, 4, 40691, 19, 5, 15, {0, 1, 2, 3, 4, 0}, {0, 1, 0, 1, 1, 0}, false},
    // 6-MAN > 2 ON 2 ON 2 (HARDCORE) (2026-12-12, SvR 2008's: "all teams are legal and in the ring at the same time" -
    // no tags, read in its string.pac): the 3 on 3 tornado with three teams of two, places 1+2, 3+4, 5+6 - the rows of
    // the 6-man select screen, its layout's team lists made pairs (kRowLists) -; the hardcore one no DQ + extreme rules.
    {12, 41084, 43913, 8, 4, 40691, 8, 6, 6, {0, 1, 2, 3, 1, 2}, {0, 0, 1, 1, 2, 2}, false, true},
    {12, 41084, 43912, 8, 4, 40691, 8, 6, 6, {0, 1, 2, 3, 1, 2}, {0, 0, 1, 1, 2, 2}, true, true},
};
constexpr int kCount = int(sizeof(kKinds) / sizeof(kKinds[0]));

std::atomic<int> g_chosen{-1};  // our row chosen in the menu (-1: another match)
u32 g_patched = 0xFFFFFFFF;     // the rule given more people now
u8 g_saved_rule[kRuleSize] = {};
constexpr u32 kOptBase = 12852, kOptSize = 64;
// The character select's layouts (read 2026-12-12, docs/etude_types_de_match_2_0.md): a fixed table of the game,
// 0x82025030, 324 bytes each (sub_8256CEB0: layout x 324): 3 words, then six boxes of 13 words - +0 used (0xE empty),
// +8 the column (0 left, 1 middle, 2 right), +12 a list of 6 bytes: the box's own team's boxes first, then the others
// (6-man, layout 10: 00 02 04 01 03 05 on the left), +16.. its pictures. Rows as teams: each box's list made its row's
// pair first (00 01 02 03 04 05 for boxes 0 and 1...).
constexpr u32 kLayouts = 0x82025030, kLayoutSize = 324, kBoxWords = 13;
u32 g_layout_patched = 0xFFFFFFFF;
u32 g_saved_lists[6] = {};
u32 g_row_lists = 0;  // our three lists (guest memory, made once)
// The layouts sit in the image's read-only data (the user's test of 2026-12-12: our first write there crashed the
// game): the host page(s) are made writable once, as wwe12_arena_pages.cpp does; if that fails, no change.
bool LayoutsWritable() {
  static int state = 0;  // 0 not tried, 1 writable, -1 no
  if (state == 0) {
    state = 1;
#if defined(_WIN32) || defined(__ANDROID__) || defined(WWE12_IOS)  // (phones: android/compat/windows.h)
    for (u32 va = kLayouts & ~0xFFFu; va < kLayouts + 13 * kLayoutSize; va += 0x1000) {
      DWORD old = 0;
      if (!VirtualProtect(bd::mem::at<u8>(va), 0x1000, PAGE_READWRITE, &old)) {
        BD_WARN("[tornado] page {:08X} des ecrans de choix pas modifiable : ecran laisse", va);
        state = -1;
      }
    }
#else
    state = -1;
#endif
  }
  return state > 0;
}
bool g_opt_saved = false;
u8 g_saved_opt[kOptSize] = {};

bool On() { return REXCVAR_GET(wwe12_tornado) && bd::mem::ready(); }

void Restore() {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (g_patched == 0xFFFFFFFF || !rules)
    return;
  std::memcpy(bd::mem::at<u8>(rules + g_patched * kRuleSize), g_saved_rule, kRuleSize);
  if (g_layout_patched != 0xFFFFFFFF) {
    const u32 lay = kLayouts + g_layout_patched * kLayoutSize;
    for (u32 b = 0; b < 6; ++b)
      bd::mem::store<u32>(lay + 12 + b * kBoxWords * 4 + 12, g_saved_lists[b]);
    BD_INFO("[tornado] ecran de choix {} remis comme avant", g_layout_patched);
    g_layout_patched = 0xFFFFFFFF;
  }
  if (g_opt_saved)
    std::memcpy(bd::mem::at<u8>(rules + kOptBase + g_patched * kOptSize), g_saved_opt, kOptSize);
  g_opt_saved = false;
  BD_INFO("[tornado] regle {} remise comme avant", g_patched);
  g_patched = 0xFFFFFFFF;
}

bool Patch(const Kind &k) {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  if (!rules)
    return false;
  const u32 rec = rules + k.rule * kRuleSize, size = rules + k.size_from * kRuleSize;
  // (the records checked against the game's file - rule 4 / 10: 4 people, form 6, their names; the size's rule: its
  // people - so a wrong layout changes nothing)
  const u32 people = bd::mem::load<u16>(rec), form = bd::mem::load<u32>(rec + 20), name = bd::mem::load<u32>(rec + 56);
  if (people != 4 || form != 6 || name != k.name || bd::mem::load<u16>(size) != k.people) {
    BD_WARN("[tornado] regle {} inattendue (personnes {}, forme {}, nom {} ; regle {} : {} personnes) : rien change", k.rule,
            people, form, name, k.size_from, bd::mem::load<u16>(size));
    return false;
  }
  std::memcpy(g_saved_rule, bd::mem::at<u8>(rec), kRuleSize);
  g_patched = k.rule;
  bd::mem::store<u16>(rec, u16(k.people));
  for (u32 p = 0; p < k.people; ++p) {
    bd::mem::store<u8>(rec + 2 + 3 * p, k.num[p]);
    bd::mem::store<u8>(rec + 3 + 3 * p, k.team[p]);
    bd::mem::store<u8>(rec + 4 + 3 * p, 0);
  }
  bd::mem::store<u32>(rec + 24, bd::mem::load<u32>(size + 24));  // the pads' moves between the places
  bd::mem::store<u32>(rec + 52, bd::mem::load<u32>(size + 52));  // the character select's layout
  bd::mem::store<u32>(rec + 20, k.form);
  if (k.rows) {  // (the select screen: a row = a team)
    const u32 layout = bd::mem::load<u32>(rec + 52), lay = kLayouts + layout * kLayoutSize;
    bool six = layout < 13;
    for (u32 b = 0; six && b < 6; ++b)
      six = bd::mem::load<u32>(lay + 12 + b * kBoxWords * 4) == 0;
    if (!g_row_lists)
      if ((g_row_lists = REX_KERNEL_MEMORY()->SystemHeapAlloc(32, 0x10))) {
        const u8 lists[3][6] = {{0, 1, 2, 3, 4, 5}, {2, 3, 0, 1, 4, 5}, {4, 5, 0, 1, 2, 3}};
        for (u32 t = 0; t < 3; ++t)
          for (u32 q = 0; q < 6; ++q)
            bd::mem::store<u8>(g_row_lists + t * 8 + q, lists[t][q]);
      }
    if (six && g_row_lists && LayoutsWritable()) {
      for (u32 b = 0; b < 6; ++b) {
        const u32 at = lay + 12 + b * kBoxWords * 4 + 12;
        g_saved_lists[b] = bd::mem::load<u32>(at);
        bd::mem::store<u32>(at, g_row_lists + (b / 2) * 8);
      }
      g_layout_patched = layout;
      BD_INFO("[tornado] ecran de choix {} : une ligne = une equipe (cases 0+1, 2+3, 4+5)", layout);
    } else {
      BD_WARN("[tornado] ecran de choix {} inattendu : equipes laissees", layout);
    }
  }
  if (k.hardcore) {  // (the rule's options, locked: no DQ (4) and extreme rules (56), as the game's EXTREME RULES)
    const u32 opt = rules + kOptBase + k.rule * kOptSize;
    std::memcpy(g_saved_opt, bd::mem::at<u8>(opt), kOptSize);
    g_opt_saved = true;
    bd::mem::store<u8>(opt + 4, 0x81);
    bd::mem::store<u8>(opt + 56, 0x81);
    BD_INFO("[tornado] regle {} : options 4 (sans DQ) et 56 (extreme rules) mises a 1", k.rule);
  }
  BD_INFO("[tornado] regle {} a {} : forme {}, manettes {} et ecran de choix {} de la regle {}", k.rule, k.people, k.form,
          bd::mem::load<u32>(rec + 24), bd::mem::load<u32>(rec + 52), k.size_from);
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
  if (id == 43912)
    return "2 ON 2 ON 2 HARDCORE";
  if (id == 43913)
    return "2 ON 2 ON 2";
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
      if (kKinds[k].parent != parent || (kKinds[k].rows && !REXCVAR_GET(wwe12_2v2v2)))
        continue;
      int src = -1;
      for (u32 i = 0; i < shown; ++i)
        if (bd::mem::try_load<u32>(rec(i) + kParent) == parent && bd::mem::try_load<u32>(rec(i) + kLabel) == kKinds[k].source_label)
          src = int(i);
      if (src < 0 || bd::mem::try_load<u32>(rec(u32(src)) + kRowRule) != kKinds[k].source_rule) {
        BD_INFO("[tornado] ligne {} de la page {} introuvable (ou autre regle) : {} pas ajoutee", kKinds[k].source_label, parent,
                kKinds[k].label);
        continue;
      }
      // (HANDICAP: right after TWO ON THREE TAG, with its id - GAUNTLET, the page's last row, is a sub-menu when a
      // gauntlet of ours is on (wwe12_gauntlet_eliminator.cpp): a row sharing its id would show its arrow)
      adds.push_back({parent == 13 ? u32(src) : u32(last), u32(src), k});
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
    const u32 page_last = out;  // (the record ours go after)
    out += kRec;
    bool any = false;
    for (const Add &a : adds) {
      if (a.after != i)
        continue;
      const Kind &k = kKinds[a.kind];
      std::memcpy(bd::mem::at<u8>(out), bd::mem::at<u8>(rec(a.source)), kRec);
      bd::mem::store<u32>(out + kLabel, k.label);
      bd::mem::store<u32>(out + kRowRule, k.rule);  // (it plays the game's own tornado rule, given more people)
      bd::mem::store<u32>(out + kId, bd::mem::load<u32>(rec(i) + kId));  // (the page's last row's id)
      bd::mem::store<u32>(out + kKind, 5);
      BD_INFO("[tornado] ligne {} ajoutee a la page {} (copie de la ligne {}, regle {}, id {})", k.label, k.parent,
              k.source_label, k.rule, bd::mem::load<u32>(rec(i) + kId));
      out += kRec;
      any = true;
    }
    if (any && (bd::mem::load<u32>(page_last + kKind) & 2)) {  // (after the page's last row)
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

// Step 1 of the 2v2v2 select screen (2026-12-12): which picture is the central "VS". While our rows' layout is on,
// every different picture number this draw gets is logged once (with its place), nothing changed. Layout 10's own
// picture would be 2244 + 10 = 2254 (sub_824F7C28 called with it, wwe12_recomp.124).
extern "C" REX_FUNC(sub_824F7C28) {
  if (g_layout_patched != 0xFFFFFFFF && ctx.r6.u32) {
    static std::vector<bool> seen(65536);  // (a bit per number: cheap on every draw)
    static int logged = 0;
    const u32 pic = bd::mem::try_load<u32>(ctx.r6.u32 + 48);
    if (logged < 400 && pic < 65536 && !seen[pic]) {
      seen[pic] = true;
      ++logged;
      auto f = [](u32 a) {
        const u32 bits = a ? bd::mem::try_load<u32>(a) : 0;
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
      };
      BD_INFO("[tornado] image ecran de choix : numero {} (r7 {:08X}) place {:.1f} {:.1f} / {:.1f} {:.1f}, appel {:08X}", pic,
              ctx.r7.u32, f(ctx.r5.u32), f(ctx.r5.u32 + 4), f(ctx.r6.u32), f(ctx.r6.u32 + 4), u32(ctx.lr));
    }
  }
  __imp__sub_824F7C28(ctx, base);
}
