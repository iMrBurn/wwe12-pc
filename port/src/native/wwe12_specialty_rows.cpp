// SLOBBER KNOCKER and 3 STAGES OF HELL in PLAY > SPECIALTY (2.0, session Gameplay, 2026-12-08; the user's wish: not in
// HANDICAP > GAUNTLET nor ONE ON ONE > EXTREME RULES, which keep them until this place works).
//
// The menus' table (wwe12_match_modes.cpp: 0x74-byte big-endian records from + 0x28; header + 4 the records, + 8 those
// shown). The game finds an entry by a binary search on the ids, which go up along the table (a record's id is its
// index), and a page's records follow each other; a sub-page's rows find their parent by its id. So a row added inside
// a page can't take a new id, and sharing another row's id gives that row a sub-menu's arrow (HANDICAP's GAUNTLET,
// user's capture of 2026-12-07). Here: our two sub-menu rows go after SPECIALTY's last row (menu.pac: SPECIALTY = id
// 14, its page 12 = records 76-79), with the ids that follow; every record after them gets its id + 2, and every parent
// pointing past them too. This runs first in the menus' hook, before I QUIT, SPECIAL REFEREE, the tornado's and the
// gauntlet's rows, which read the table as it is now. The game's matches don't move: it turns a row into a match by its
// page and its rank in the page (sub_82449898), and no page number changes.
// Their pages (5 / 10 / 15 MINUTES - copies of HANDICAP's GAUNTLET row, rule 82; the sets - copies of ONE ON ONE's
// NORMAL row, rule 0) go at the table's end with new ids, as the other modes' pages. The rows' choices go to the
// gauntlet's and the Three Stages' own code (the same matches as from the old places).
// Off (wwe12_specialty_rows false): no shift, the old places only.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_specialty_rows, true, "WWE12",
                    "SLOBBER KNOCKER and 3 STAGES OF HELL also in PLAY > SPECIALTY (when those modes are on); false = "
                    "no change to SPECIALTY's menu.");
REXCVAR_DECLARE(bool, wwe12_slobber_knocker);
REXCVAR_DECLARE(bool, wwe12_three_stages);

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

void Wwe12GauntletSpecialtyLeaves(const std::vector<std::pair<uint32_t, int>> &leaves);     // id -> minutes' rank
void Wwe12ThreeStagesSpecialtyLeaves(const std::vector<std::pair<uint32_t, int>> &leaves);  // id -> set

namespace {
constexpr u32 kRec = 0x74, kHead = 0x28;
constexpr u32 kLabel = 0x00, kDepth = 0x16, kPage = 0x18, kId = 0x1C, kParent = 0x38, kKind = 0x3C, kHide = 0x40, kLink = 0x54,
              kRowRule = 0x5C;
constexpr u32 kSlobberText = 43930, kMinutesText = 43931, kHellText = 43934, kSetText = 43935;
constexpr int kMinutes = 3, kSets = 2;
u32 BE(const u8 *p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; }
void PutBE(u8 *p, u32 v) {
  p[0] = u8(v >> 24);
  p[1] = u8(v >> 16);
  p[2] = u8(v >> 8);
  p[3] = u8(v);
}
}  // namespace

void Wwe12SpecialtyMenu(PPCContext &ctx) {
  const bool slobber = REXCVAR_GET(wwe12_slobber_knocker), hell = REXCVAR_GET(wwe12_three_stages);
  Wwe12GauntletSpecialtyLeaves({});
  Wwe12ThreeStagesSpecialtyLeaves({});
  if (!REXCVAR_GET(wwe12_specialty_rows) || (!slobber && !hell) || !bd::mem::ready())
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
  for (u32 i = 0; i < n; ++i)  // (the ids are the records' indexes: else nothing changed)
    if (BE(rec(i) + kId) != i) {
      BD_INFO("[specialite] menu : l'id de la fiche {} est {} (pas son rang), rien change", i, BE(rec(i) + kId));
      return;
    }
  int play = -1;
  u32 max_page = 0;
  for (u32 i = 0; i < n; ++i) {
    max_page = std::max(max_page, BE(rec(i) + kPage));
    if (play < 0 && !hidden(i) && BE(rec(i) + kLabel) == 41001)
      play = int(i);
  }
  if (play < 0)
    return;
  const u32 pid = BE(rec(u32(play)) + kId);
  const int spec = find(41187, pid), one = find(41009, pid), handicap = find(41014, pid);
  if (spec < 0 || one < 0 || handicap < 0) {
    BD_INFO("[specialite] menu : SPECIALTY / ONE ON ONE / HANDICAP introuvables, rien change");
    return;
  }
  const u32 sid = u32(spec), oid = u32(one), hid = u32(handicap);
  const int brawl = find(41053, sid);                  // FREE BRAWL: SPECIALTY's own sub-menu (the model of ours)
  const int gauntlet = find(41089, hid);               // HANDICAP's GAUNTLET row: rule 82 (Slobber's rows)
  int normal = -1, last = -1;                          // ONE ON ONE's NORMAL row (the sets' rows); SPECIALTY's last row
  for (u32 i = 0; i < n; ++i) {
    if (normal < 0 && !hidden(i) && BE(rec(i) + kParent) == oid && BE(rec(i) + kLink) == 0x7D0 && BE(rec(i) + kRowRule) == 0 &&
        (BE(rec(i) + kKind) & 4))
      normal = int(i);
    if (BE(rec(i) + kParent) == sid)
      last = int(i);
  }
  if (brawl < 0 || gauntlet < 0 || normal < 0 || last < 0 || BE(rec(u32(gauntlet)) + kRowRule) != 82 ||
      !(BE(rec(u32(last)) + kKind) & 2)) {
    BD_INFO("[specialite] menu : fiches inattendues (FREE BRAWL {}, GAUNTLET {}, NORMAL {}, derniere de SPECIALTY {}), rien change",
            brawl, gauntlet, normal, last);
    return;
  }
  for (u32 i = 0; i < n; ++i)  // (SPECIALTY's records follow each other up to its last)
    if (BE(rec(i) + kParent) == sid && BE(rec(i) + kPage) != BE(rec(u32(last)) + kPage)) {
      BD_INFO("[specialite] menu : SPECIALTY sur plusieurs pages, rien change");
      return;
    }
  const u32 at = u32(last) + 1;             // our rows' place, and the first id shifted
  const u32 shift = (slobber ? 1 : 0) + (hell ? 1 : 0);
  const u32 page = BE(rec(u32(last)) + kPage), depth = rec(u32(last))[kDepth];
  auto moved = [&](u32 v) { return v >= at && v < n ? v + shift : v; };  // (an id after ours: + shift)

  std::vector<u8> out(t, t + kHead + at * kRec);
  // SPECIALTY's last row isn't the last any more
  PutBE(out.data() + kHead + u32(last) * kRec + kKind, BE(rec(u32(last)) + kKind) & ~2u);
  auto add = [&](const u8 *from, u32 text, u32 id, u32 parent, u32 pg, u32 d, u32 kind) {
    const size_t o = out.size();
    out.insert(out.end(), from, from + kRec);
    u8 *r = out.data() + o;
    PutBE(r + kLabel, text);
    PutBE(r + kId, id);
    PutBE(r + kParent, parent);
    PutBE(r + kPage, pg);
    PutBE(r + kKind, kind);
    r[kDepth] = u8(d);
    r[kHide + 1] &= u8(~1u);
  };
  u32 next = at;
  const u32 slobber_id = slobber ? next++ : 0, hell_id = hell ? next++ : 0;
  if (slobber)
    add(rec(u32(brawl)), kSlobberText, slobber_id, sid, page, depth, hell ? 1 : 3);
  if (hell)
    add(rec(u32(brawl)), kHellText, hell_id, sid, page, depth, 3);
  // the game's records after them: id and parent shifted
  u32 parents = 0;
  for (u32 i = at; i < n; ++i) {
    const size_t o = out.size();
    out.insert(out.end(), rec(i), rec(i) + kRec);
    u8 *r = out.data() + o;
    PutBE(r + kId, i + shift);
    if (const u32 p = BE(rec(i) + kParent); moved(p) != p) {
      PutBE(r + kParent, moved(p));
      ++parents;
    }
  }
  for (u32 i = 0; i < at; ++i)  // (a parent before our place pointing past it)
    if (const u32 p = BE(rec(i) + kParent); moved(p) != p) {
      PutBE(out.data() + kHead + i * kRec + kParent, moved(p));
      ++parents;
    }
  // our pages at the end
  u32 id = n + shift;
  std::vector<std::pair<uint32_t, int>> slobber_leaves, hell_leaves;
  if (slobber) {
    const u32 pg = ++max_page;
    for (int m = 0; m < kMinutes; ++m) {
      add(rec(u32(gauntlet)), kMinutesText + u32(m), id, slobber_id, pg, depth + 1, m + 1 == kMinutes ? 7 : 5);
      slobber_leaves.emplace_back(id++, m);
    }
  }
  if (hell) {
    const u32 pg = ++max_page;
    for (int s = 0; s < kSets; ++s) {
      add(rec(u32(normal)), kSetText + u32(s), id, hell_id, pg, depth + 1, s + 1 == kSets ? 7 : 5);
      hell_leaves.emplace_back(id++, s);
    }
  }
  const u32 added = id - n;
  out.insert(out.end(), t + kHead + n * kRec, t + size);
  PutBE(out.data() + 4, total + added);
  PutBE(out.data() + 8, shown + added);
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(out.size()), 0x10);
  if (!copy)
    return;
  std::memcpy(bd::mem::at<u8>(copy), out.data(), out.size());
  Wwe12GauntletSpecialtyLeaves(slobber_leaves);
  Wwe12ThreeStagesSpecialtyLeaves(hell_leaves);
  BD_INFO("[specialite] menu : {} ligne(s) apres la derniere de SPECIALTY (id {}, page {}) : SLOBBER KNOCKER id {}, 3 STAGES OF "
          "HELL id {} ; ids {} a {} -> {} a {} (+{}), {} parents decales ; pages {} ; {} fiches -> {}",
          shift, last, page, slobber ? std::to_string(slobber_id) : "-", hell ? std::to_string(hell_id) : "-", at, n - 1,
          at + shift, n - 1 + shift, shift, parents, max_page, n, n + added);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = u32(out.size());
}
