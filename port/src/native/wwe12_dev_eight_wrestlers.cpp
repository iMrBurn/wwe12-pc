// Dev (2.0, step 0 of docs/etude_plus_de_6_catcheurs.md, off by default): 8 superstars in one match, without making
// any of the game's lists longer. wwe12_dev_eight_wrestlers = true turns the match's two extra characters of slots
// 7 and 8 (role 4: two characters outside the ring, numbers 150 / 153 in the logs of 2026-11-07) into superstars.
//
// What the game does (read in the code, 2026-11-22):
// - sub_822D23A0(loader, slot, desc, ..) asks for each of the match's 9 characters (hooked in wwe12_discord.cpp, which
//   calls Wwe12EightWrestlersDesc first). desc is an 80-byte record: +0 u32 superstar x 100 + attire, +4 the person
//   (an index for sub_8267CD30: 0-5 superstars, 40 the referee, 41-42 the extra two), +5 the slot, +6 the role
//   (0 superstar, 1 referee, 3 run-in, 4 extra), +8 1 for superstars and the referee, 0 for the extra two, +16 the
//   character class (1 = human for all nine), +20 the heap the character is made in (30 + slot), +32..63 where it stands.
// - sub_822D0618 makes the character: with role 4 most of a fighter's parts are left out (the branch on "role == 4"),
//   with role 0 it gets them all (moves, AI, damage...). Same class, same size.
// - sub_822CE4A0 fills the match's character list 0x8317B770 (9 pointers) from the same records.
// - Heaps (table 0x83073260): 30-35 = 1152 KB (slots 0-5), 36 = 544 KB (referee), 37-38 = 492 KB (slots 7-8). The test
//   launcher grows 37 and 38 by 660 KB (wwe12_heap_grow) so a superstar fits as in slots 0-5.
// - The referee and the two extra characters are made at the first match after start-up and kept: the 8-superstar
//   match must be the first one played after launching.
//
// What this changes (only with the cvar on, only for slots 7-8 still at role 4): +0 = the superstar of
// wwe12_dev_eight_ids, +6 = 0, +8 / +9 copied from slot 1's record, and (wwe12_dev_eight_place) the place +32..63 from
// slot 2's / 3's. Done in the record sub_822D23A0 gets, in the participant table's entry if it is another record, and
// again when sub_822D0618 makes the character (hooked here).
// Test 1 (2026-11-22, 3v3 first match): the records were changed when asked, but slots 7-8 still came out as role 4
// characters (+3428 = 4, outside the ring at y 0, z -880): what makes them is logged since ("[eight] making / made").
// Log lines, to measure: "[eight] slot N: ..." for each character asked (before / after), then every 10 s
// "[eight] list: ..." (the 9 characters: role +3428, position) and "[eight] heaps: ..." (the 9 characters' heaps).
// The frame rate is in the game's own "[perf]" lines (every 10 s); heap failures in "[heaps]" (wwe12_heap_probe).

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <fmt/format.h>
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_dev_eight_wrestlers, false, "WWE12",
                    "Dev: the match's two extra characters (slots 7-8) become superstars (8 in the ring). First match "
                    "after start-up only.");
REXCVAR_DEFINE_BOOL(wwe12_dev_eight_place, true, "WWE12",
                    "Dev: wwe12_dev_eight_wrestlers' two superstars start where slots 2 / 3 start (else outside the "
                    "ring, as the extra characters).");
REXCVAR_DEFINE_BOOL(wwe12_dev_eight_force, true, "WWE12",
                    "Dev: every 100 ms, slots 7-8 put back to role 0 (their record and their character) when the game "
                    "has made them role 4 again.");
REXCVAR_DEFINE_BOOL(wwe12_dev_eight_in_match, true, "WWE12",
                    "Dev (step A, 2026-12-14): once slot 0 is in the match (+998 0), slots 7-8 are put in it too "
                    "(+998 0 when it is not).");
REXCVAR_DEFINE_BOOL(wwe12_dev_eight_fight_part, true, "WWE12",
                    "Dev (2026-12-14): slots 7-8 get the fight part (+3400) the game makes only for actors numbered "
                    "below 6.");
REXCVAR_DEFINE_STRING(wwe12_dev_eight_persons, "", "WWE12",
                      "Dev: the \"person\" (+4 of the record) given to slots 7-8, \"slot7,slot8\" (e.g. \"4,5\"); empty = "
                      "keep theirs (41, 42: the commentators').");
REXCVAR_DEFINE_STRING(wwe12_dev_eight_ids, "10202,10702,13102,16102,27602,27902,32202,32502,12302,13902", "WWE12",
                      "Dev: superstars for wwe12_dev_eight_wrestlers (superstar x 100 + attire): slots 7 and 8 take the "
                      "first two of this list that are not already in the match.");

namespace {

constexpr u32 kList = 0x8317B770;       // the match's 9 characters
constexpr u32 kHeapTable = 0x83232A90;  // -> heap descriptors, 36 bytes each {start, end, ...}
constexpr u32 kDescSize = 80;
// +3468 (record +7) of slots 7-8 (try 14: below 7; try 15: that table has one place per value, and with slots 0-5 on
// 0-5 only 6 is left - in try 14 both slots got 6 and only slot 8, set up after slot 7, moved. Try 15: slot 7 alone on 6,
// slot 8 kept on 8, to check it; if so, more than 7 superstars with an AI needs that table made bigger.)
// Try 16: the program table gets two more places (below), so slots 7-8 keep their own values 7 and 8.
u8 ProgramFor(u32 slot) { return u8(slot); }

std::array<std::atomic<u32>, 9> g_desc{};  // the last record asked for each slot
std::array<std::atomic<u32>, 9> g_made{};  // the character sub_822D0618 made for each slot
std::array<std::atomic<u32>, 9> g_brain_calls{};  // brain updates (sub_8232E3B0) per slot since the last list
std::atomic<bool> g_thread{false};
// Try 4 (2026-11-22): the "first match" was the title screen's demo match (a 1 on 1: slots 0, 1, 6, 7, 8), changed
// too; then, while the player's own match was being set up, the getter hook below changed entries 7-8 again with that
// demo's records, and the loading froze. Now: only a match whose slots 2-5 are asked too (6 superstars), everything
// forgotten when a match asks for slot 0, and the getter only acts in the 10 s after slots 7-8 were made.
std::atomic<bool> g_armed{false};                      // this match's slots 7-8 were changed
std::atomic<bool> g_mapped{false};  // slots 7-8 were mapped to persons 6-7 (set before the models load; try 8 fix)
std::atomic<long long> g_made_ms{0};                   // when slot 7 or 8 was last made (steady clock, ms)
long long NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

std::string Bytes(u32 at, u32 n) {
  std::string s;
  for (u32 i = 0; i < n && at; ++i)
    s += fmt::format("{:02X}", bd::mem::try_load<u8>(at + i));
  return s;
}

int PersonFor(u32 slot) {
  const std::string v = REXCVAR_GET(wwe12_dev_eight_persons);
  if (v.empty())
    return -1;
  const size_t comma = v.find(',');
  const std::string one = slot == 7 ? v.substr(0, comma) : comma == std::string::npos ? "" : v.substr(comma + 1);
  return one.empty() ? -1 : std::atoi(one.c_str());
}

// Try 6 crashed loading the models (sub_82839848, a model file's parts): the two superstars given by default (12302,
// 13902) were already in the match (slots 3 and 1), and the game never loads one superstar twice (the select screen
// forbids it). Slots 7 and 8 now take the first two of the list that the match's persons 0-5 don't have.
u32 PersonId(u32 n);  // below
u32 IdFor(u32 slot) {
  const std::string ids = REXCVAR_GET(wwe12_dev_eight_ids);
  u32 skip = slot == 8 ? 1 : 0;
  for (size_t at = 0; at < ids.size();) {
    const size_t comma = std::min(ids.find(',', at), ids.size());
    const u32 id = u32(std::strtoul(ids.substr(at, comma - at).c_str(), nullptr, 10));
    at = comma + 1;
    if (id < 100)
      continue;
    bool used = false;
    for (u32 n = 0; n < 6 && !used; ++n)
      used = PersonId(n) / 100 == id / 100;
    if (used)
      continue;
    if (skip-- == 0)
      return id;
  }
  return 0;
}

u32 PersonId(u32 n) {  // the superstar x 100 + attire of person n (table [0x8317C84C] + 132 + n x 48, +16)
  const u32 t = bd::mem::try_load<u32>(0x8317C84C);
  return t && n < 43 ? bd::mem::try_load<u32>(t + 132 + n * 48 + 16) : 0;
}

// Test 2 (2026-11-22): slots 7-8 were made at role 0 as superstars (class 82004220, as slots 0-5), but 10 s later
// they were at role 4 again, at their place outside the ring: the game puts the participant table's +6 back to 4 (the
// record is that table's entry: same address), then sub_826DDC30 / sub_826DD2C0 copy it into the character (+3428)
// and the role 4 code puts them back outside. Every 100 ms (wwe12_dev_eight_force): record +6 and character +3428
// back to 0, each time logged (the first 20 times), and the writer of the record's +4..+7 caught by wwe12_pin_trap's
// DR2 (wwe12_watch_addr set here), logged as "[compte] adresse surveillee : ... ecrite par wwe12.exe+X" (wwe12.map).
void Force() {
  static int logged = 0;
  for (u32 slot : {7u, 8u}) {
    const u32 rec = g_desc[slot].load(), made = g_made[slot].load();
    // (try 19, 2026-11-30: any role, not only 4 - the game's rebuild sub_828C38E0 wrote 7 / 8 there, try 18)
    if (const u8 r = rec ? bd::mem::try_load<u8>(rec + 6) : 0; r != 0 && bd::mem::try_load<u32>(rec) == IdFor(slot)) {
      bd::mem::try_store<u8>(rec + 6, 0);
      if (logged++ < 20)
        BD_INFO("[eight] force: slot {} record +6 was {} again, set to 0", slot, r);
    }
    const u32 a = bd::mem::try_load<u32>(kList + slot * 4);
    if (a && a == made && bd::mem::try_load<u32>(a + 3468) != ProgramFor(slot)) {
      bd::mem::try_store<u32>(a + 3468, ProgramFor(slot));
      if (logged++ < 20)
        BD_INFO("[eight] force: slot {} character {:08X} +3468 set to {}", slot, a, ProgramFor(slot));
    }
    if (const u32 r = a && a == made ? bd::mem::try_load<u32>(a + 3428) : 0; r != 0) {
      bd::mem::try_store<u32>(a + 3428, 0);
      if (logged++ < 20)
        BD_INFO("[eight] force: slot {} character {:08X} role was {}, set to 0", slot, a, r);
    }
  }
}

// Step A (2026-12-14, reading): the actor's byte +998 is the game's "in the match" state: 465 reads, 312 of them test
// it for 0 (targets, falls judge sub_82263440, entries sub_823FA310...). The match placement sub_82386168 writes it per
// actor: 3 for a wrestler who still has to make his entrance (0 once in), 9 for a role 7 actor, 0 in a few other
// cases. Tries 15-20 made slots 7-8 like slots 0-5 except for this byte, which nobody set. So: once slot 0 is in the
// match (+998 0), slots 7-8 get +998 0 too (wwe12_dev_eight_in_match). The 9 actors' +998 / +999 (lost) / +2508
// (team) / +3140 (entered) are logged on change ("[eight] in-match:").
void InMatch() {
  static std::string last;
  static int lines = 0;
  std::string line;
  for (u32 i = 0; i < 9; ++i) {
    const u32 a = bd::mem::try_load<u32>(kList + i * 4);
    line += a ? fmt::format(" {}:{}/{}/{}/{}", i, bd::mem::try_load<u8>(a + 998), bd::mem::try_load<u8>(a + 999),
                            int(bd::mem::try_load<u32>(a + 2508)), bd::mem::try_load<u32>(a + 3140))
              : fmt::format(" {}:-", i);
  }
  if (line != last && lines < 80) {
    ++lines;
    BD_INFO("[eight] in-match: slot:+998/+999/team/entered{}", line);
    last = line;
  }
  if (!REXCVAR_GET(wwe12_dev_eight_in_match))
    return;
  const u32 first = bd::mem::try_load<u32>(kList);
  if (!first || bd::mem::try_load<u8>(first + 998) != 0)
    return;  // the match has not started yet (entrances)
  for (u32 slot : {7u, 8u}) {
    const u32 a = bd::mem::try_load<u32>(kList + slot * 4);
    if (!a || a != g_made[slot].load())
      continue;
    if (const u8 v = bd::mem::try_load<u8>(a + 998); v != 0) {
      bd::mem::try_store<u8>(a + 998, 0);
      if (lines < 80) {
        ++lines;
        BD_INFO("[eight] in-match: slot {} actor {:08X} +998 was {}, set to 0", slot, a, v);
      }
    }
  }
}

// Track 1 (2026-12-14, log only): the task that takes a wrestler from rest to the fight stance 1350 (sub_822836A8,
// made by sub_82285958) waits on the actor's target [actor + 2984]. Every second, for the 9 actors: their motion, the
// target at +2984 and the one at +3400 (each as the slot it holds in the list, "-" none, "?" not in the list) and the
// target's motion ("[eight] targets:"). Changes nothing.
std::string TargetSlot(u32 t) {
  if (!t)
    return "-";
  for (u32 i = 0; i < 9; ++i)
    if (bd::mem::try_load<u32>(kList + i * 4) == t)
      return std::to_string(i);
  return fmt::format("?{:08X}", t);
}

void Targets() {
  static int lines = 0;
  if (lines >= 400)
    return;
  std::string line;
  int present = 0;
  for (u32 i = 0; i < 9; ++i) {
    const u32 a = bd::mem::try_load<u32>(kList + i * 4);
    if (!a) {
      line += fmt::format(" {}:-", i);
      continue;
    }
    ++present;
    const u32 t = bd::mem::try_load<u32>(a + 2984), t2 = bd::mem::try_load<u32>(a + 3400);
    const u32 m = bd::mem::try_load<u32>(a + 680);
    const u32 tm = t ? bd::mem::try_load<u32>(t + 680) : 0;
    line += fmt::format(" {}:m{} t{}(m{}) t3400:{}", i, m ? bd::mem::try_load<u16>(m) : 0, TargetSlot(t),
                        tm ? bd::mem::try_load<u16>(tm) : 0, TargetSlot(t2));
  }
  if (!present)
    return;
  ++lines;
  BD_INFO("[eight] targets:{}", line);
}

// Every 100 ms while on: Force and InMatch; every second: Targets; every 10 s: the 9 characters and their heaps.
void Watch() {
  for (u32 tick = 1;; ++tick) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    if (!REXCVAR_GET(wwe12_dev_eight_wrestlers))
      continue;
    if (REXCVAR_GET(wwe12_dev_eight_force) && g_armed.load())
      Force();
    if (g_armed.load())
      InMatch();
    if (g_armed.load() && tick % 10 == 0)
      Targets();
    if (tick % 100)
      continue;
    std::string list, heaps;
    int present = 0;
    for (u32 i = 0; i < 9; ++i) {
      const u32 a = bd::mem::try_load<u32>(kList + i * 4);
      if (!a) {
        list += fmt::format(" {}:-", i);
        continue;
      }
      ++present;
      list += fmt::format(" {}:role {} at ({:.0f} {:.0f} {:.0f})", i, int(bd::mem::try_load<u32>(a + 3428)),
                          bd::mem::try_load<float>(a + 752), bd::mem::try_load<float>(a + 756),
                          bd::mem::try_load<float>(a + 760));
      if (i >= 6)  // (+1736 / +1752: 1 1 for the referee too, so not "hidden"; made: the character sub_822D0618 made)
        list += fmt::format(" [{:08X} {} class {:08X} +1736 {} +1752 {}]", a,
                            a == g_made[i].load() ? "made here" : "NOT the one made", bd::mem::try_load<u32>(a),
                            bd::mem::try_load<u32>(a + 1736), bd::mem::try_load<u32>(a + 1752));
    }
    if (!present)
      continue;  // not in a match
    for (u32 slot : {7u, 8u})
      if (const u32 rec = g_desc[slot].load())
        list += fmt::format(" | record {} role {}", slot, bd::mem::try_load<u8>(rec + 6));
    list += " | brain updates:";
    for (u32 i = 0; i < 9; ++i)
      list += fmt::format(" {}", g_brain_calls[i].exchange(0));
    const u32 table = bd::mem::try_load<u32>(kHeapTable);
    for (u32 i = 0; i < 9 && table; ++i) {
      const u32 d = g_desc[i].load();
      const u32 h = d ? bd::mem::try_load<u32>(d + 20) : 0;
      if (!d || h >= 64)
        continue;
      const u32 s = bd::mem::try_load<u32>(table + h * 36), e = bd::mem::try_load<u32>(table + h * 36 + 4);
      heaps += fmt::format(" {}:heap {} {} KB", i, h, e > s ? (e - s) / 1024 : 0);
    }
    BD_INFO("[eight] list ({} characters):{}", present, list);
    // Try 13 (2026-11-22): slots 7-8 still stand still. Once per match, 20 s after slots 7-8 were made: the 4640-byte
    // character of slot 7 against slot 4's (a superstar the computer plays), word by word, every word that differs
    // where one of the two is small (flags, states, counters: < 0x10000 or a float of -10000..10000 is printed too) -
    // what still marks slot 7 as a character outside the match.
    static u32 s_compared = 0;
    const u32 c7 = bd::mem::try_load<u32>(kList + 7 * 4), c4 = bd::mem::try_load<u32>(kList + 4 * 4);
    if (c7 && c4 && c7 == g_made[7].load() && c7 != s_compared && NowMs() - g_made_ms.load() > 20000) {
      s_compared = c7;
      std::string diff;
      int n = 0;
      for (u32 off = 0; off < 4640; off += 4) {
        const u32 x = bd::mem::try_load<u32>(c4 + off), y = bd::mem::try_load<u32>(c7 + off);
        if (x == y)
          continue;
        const bool small = x < 0x10000 || y < 0x10000 || x > 0xFFFF0000u || y > 0xFFFF0000u;
        if (!small)
          continue;
        diff += fmt::format(" +{}:{:X}/{:X}", off, x, y);
        if (++n % 16 == 0) {
          BD_INFO("[eight] slot 4 vs slot 7 (+offset:slot4/slot7):{}", diff);
          diff.clear();
        }
      }
      if (!diff.empty())
        BD_INFO("[eight] slot 4 vs slot 7 (+offset:slot4/slot7):{}", diff);
      BD_INFO("[eight] slot 4 vs slot 7: {} small words differ", n);
    }
    BD_INFO("[eight] heaps:{} (fill: wwe12_heap_watermark)", heaps);
  }
}

}  // namespace

namespace {

// The game's participant table entry of a slot: sub_8268B380([0x8322DD44], slot) = [0x8322DD44] + 528 + slot x 80. Read
// by sub_826DD2C0 / sub_826DDC30, which copy its +6 into the character's role (+3428) for characters at role 4.
u32 TableEntry(u32 slot) {
  const u32 owner = bd::mem::try_load<u32>(0x8322DD44);
  return owner ? owner + 528 + slot * kDescSize : 0;
}

// One record of slot 7 / 8 made a superstar's (the record sub_822D23A0 gets, or the participant table's entry, or the
// record again when sub_822D0618 makes the character). True if it was changed now.
bool Rewrite(u32 slot, u32 rec, const char *where) {
  if (!rec || bd::mem::try_load<u8>(rec + 6) != 4)
    return false;
  const u32 one = g_desc[1].load();
  const u32 want = IdFor(slot);
  if (!one || want < 100) {
    BD_WARN("[eight] {} slot {} left as it is (slot 1 seen: {}, superstar from wwe12_dev_eight_ids: {})", where, slot,
            one != 0, want);
    return false;
  }
  bd::mem::store<u32>(rec, want);
  bd::mem::store<u8>(rec + 6, 0);
  bd::mem::store<u8>(rec + 8, bd::mem::try_load<u8>(one + 8));
  bd::mem::store<u8>(rec + 9, bd::mem::try_load<u8>(one + 9));
  if (const int person = PersonFor(slot); person >= 0)
    bd::mem::store<u8>(rec + 4, u8(person));
  // Try 14 (2026-11-22): the comparison of try 13 (slot 4 / slot 7's characters) showed +3468 = 4 / 7. +3468 is the
  // record's +7, or its slot +5 when +7 is 0xFF (so for everyone here); sub_8295C618 gives the match's behaviour
  // programs to characters whose +3468 is below 7 only (its table of 7, [manager + (12 + n) x 4]): slots 7-8 got none.
  // Both get 6 (the last place of that table; they are allies of each other there).
  bd::mem::store<u8>(rec + 7, ProgramFor(slot));
  // Where it starts: the role 4 characters stand outside the ring, on the floor (test 2026-11-22: (-60 0 -880),
  // (80 0 -880); superstars at y -120). With wwe12_dev_eight_place: slot 2's / 3's place (+32 position, +48 the next
  // 16 bytes, both copied into the character at +752 / +736 by sub_822D0618), 60 units to the side.
  if (REXCVAR_GET(wwe12_dev_eight_place)) {
    const u32 from = g_desc[slot == 7 ? 2 : 3].load();
    if (from && from != rec) {
      for (u32 b = 32; b < 64; b += 4)
        bd::mem::store<u32>(rec + b, bd::mem::try_load<u32>(from + b));
      bd::mem::store<float>(rec + 32, bd::mem::try_load<float>(from + 32) + (slot == 7 ? 60.0f : -60.0f));
    }
  }
  static std::atomic<int> logged{0};
  if (logged++ < 40)
    BD_INFO("[eight] {}: slot {} is now superstar {} attire {} (role 0) at {:08X}: {}", where, slot, want / 100,
            want % 100, rec, Bytes(rec, 64));
  return true;
}

}  // namespace

void Wwe12PinTrapStart();  // wwe12_pin_trap.cpp (dev)

// From wwe12_discord.cpp's sub_822D23A0 hook, before the game: a match character is asked for (slot, its record).
void Wwe12EightWrestlersDesc(u32 slot, u32 desc) {
  if (!REXCVAR_GET(wwe12_dev_eight_wrestlers) || !desc || slot >= 9)
    return;
  if (!g_thread.exchange(true))
    std::thread(Watch).detach();
  if (slot == 0) {  // a new match: forget the last one
    for (auto &d : g_desc)
      d = 0;
    for (auto &m : g_made)
      m = 0;
    g_armed = false;
  }
  g_desc[slot] = desc;
  const u32 table = TableEntry(slot);
  BD_INFO("[eight] slot {}: id {} role {} person {} heap {} (record {:08X}: {}; participant table entry {:08X}, role {})",
          slot, bd::mem::try_load<u32>(desc), bd::mem::try_load<u8>(desc + 6), bd::mem::try_load<u8>(desc + 4),
          bd::mem::try_load<u32>(desc + 20), desc, Bytes(desc, 24), table,
          table ? int(bd::mem::try_load<u8>(table + 6)) : -1);
  if (slot != 7 && slot != 8)
    return;
  if (!g_desc[2].load() || !g_desc[3].load() || !g_desc[4].load() || !g_desc[5].load()) {
    BD_INFO("[eight] slot {}: not a match of 6 superstars (the title screen's demo, a 1 on 1...): left as it is", slot);
    return;
  }
  g_armed = true;
  if (Rewrite(slot, desc, "asked") && slot == 7) {
    // who writes the record's +6 afterwards: wwe12_pin_trap's DR2 on the word +4..+7 (needs --wwe12_pin_trap=true)
    rex::cvar::SetFlagByName("wwe12_watch_addr", std::to_string(int32_t(desc + 4)));
    Wwe12PinTrapStart();
    BD_INFO("[eight] DR2 on slot 7's record +4 ({:08X}) if wwe12_pin_trap is on", desc + 4);
  }
  if (table && table != desc)
    Rewrite(slot, table, "participant table");
}

// sub_822D0618(loader, slot, record, ..) makes a match character (directly from sub_822D23A0, or later from the loader's
// job sub_822D2260, with the same record). Test of 2026-11-22: slots 7-8 were still made as role 4 characters (+3428 = 4,
// hidden, outside the ring) although their records said role 0 when asked. Here the record is set again just before
// the character is made, and what was made is logged (its class: vtable +0; role +3428; hidden +1736 / +1752).
REX_EXTERN(__imp__sub_822D0618);
extern "C" REX_FUNC(sub_822D0618) {
  const u32 loader = ctx.r3.u32, slot = ctx.r4.u32, rec = ctx.r5.u32;
  const bool on = REXCVAR_GET(wwe12_dev_eight_wrestlers) && slot < 9;
  if (on) {
    const u32 id = bd::mem::try_load<u32>(rec);
    const u8 role = bd::mem::try_load<u8>(rec + 6);
    BD_INFO("[eight] making slot {}: record {:08X} id {} role {}", slot, rec, id, role);
    if ((slot == 7 || slot == 8) && g_armed.load()) {
      Rewrite(slot, rec, "making");  // (logs when the record had gone back to role 4)
      // Try 19 (2026-11-30): try 18 saw slots 7-8 made with role 7 / 8 (the game's rebuild, sub_828C38E0, from the
      // persons; Rewrite only knew 4) and the character then held in the outside-match wait (+1096 = 1). Role 0.
      if (const u8 r = bd::mem::try_load<u8>(rec + 6); r != 0 && bd::mem::try_load<u32>(rec) == IdFor(slot)) {
        bd::mem::try_store<u8>(rec + 6, 0);
        BD_INFO("[eight] t19 making slot {}: record role {} set to 0", slot, r);
      }
    }
  }
  __imp__sub_822D0618(ctx, base);
  if (!on)
    return;
  const u32 table = bd::mem::try_load<u32>(loader);
  const u32 a = table ? bd::mem::try_load<u32>(table + slot * 4) : 0;
  g_made[slot] = a;
  if (slot == 7 || slot == 8)
    g_made_ms = NowMs();
  BD_INFO("[eight] made slot {}: character {:08X} class {:08X} role {} hidden {} {}", slot, a,
          a ? bd::mem::try_load<u32>(a) : 0, a ? int(bd::mem::try_load<u32>(a + 3428)) : -1,
          a ? bd::mem::try_load<u32>(a + 1736) : 0, a ? bd::mem::try_load<u32>(a + 1752) : 0);
  // Try 18 (2026-11-30, log only): slots 7-8 get their AI program (try 17) but their brain keeps going back to the
  // outside-match wait (motion 20150, actor +1096 = 1). wwe12_pin_trap's DR2 moves from the record to slot 7's actor
  // +1096: each distinct code that writes it is logged ("[compte] adresse surveillee ... wwe12.exe+X", wwe12.map; our
  // own Free, which writes 0 there every 2 s, shows up too).
  if (slot == 7 && a && g_armed.load()) {
    rex::cvar::SetFlagByName("wwe12_watch_addr", std::to_string(int32_t(a + 1096)));
    Wwe12PinTrapStart();
    BD_INFO("[eight] t18 DR2 on slot 7's actor +1096 ({:08X}) if wwe12_pin_trap is on", a + 1096);
  }
}

// sub_8268B380(table, slot) = table + 528 + slot x 80: how the game reads a participant table entry (84 callers).
// Try 3 (2026-11-22, iMrBurn's screenshot): slots 7-8 kept at role 0 by Force came into the ring, but as the two
// commentators, standing still. DR2 on the record caught sub_828C38E0 (a match setup step: wwe12.exe+291A8DD..9AE,
// called from sub_828E5C08 / sub_828E5DA0) rebuilding the table ~150 ms after the characters were made: entry cleared
// by sub_824C0F90, then refilled from the persons (id 15006 / 15306, person 41 / 42, role 4). So every read of entries
// 7-8 through this getter now finds them as our superstars again (the model, the role and what follows read them so).
REX_EXTERN(__imp__sub_8268B380);
extern "C" REX_FUNC(sub_8268B380) {
  const u32 table = ctx.r3.u32, slot = ctx.r4.u32;
  __imp__sub_8268B380(ctx, base);
  if ((slot != 7 && slot != 8) || !REXCVAR_GET(wwe12_dev_eight_wrestlers) || !g_armed.load() ||
      NowMs() - g_made_ms.load() > 10000)
    return;  // (only this match's slots 7-8, in the 10 s after they were made: the set-up's rebuilds)
  const u32 entry = ctx.r3.u32;
  if (table && table == bd::mem::try_load<u32>(0x8322DD44) && bd::mem::try_load<u8>(entry + 6) == 4 && IdFor(slot) >= 100)
    Rewrite(slot, entry, "read");
}

namespace {

// ---- try 6 (2026-11-22): slots 7-8 as persons 6-7 ------------------------------------------------------------------
// Try 5: still the two commentators, standing still (iMrBurn). The look and the behaviour come from the match's
// "persons", not from the participant records: the person table (sub_8267CD30 / sub_82686058: [0x8317C84C] + 132 +
// n x 48, 43 persons, 0-42) holds +16 superstar x 100 + attire (51200 = none), +8 the slot, +21 / +22 / +23 / +45
// more, and sub_828C38E0 rebuilds the participant entries (and the load list) from them. Which person each slot is
// comes from sub_8268B218 (15 callers): slots 0-8 = persons 0, 1, 2, 3, 4, 5, then 40 (referee), 41, 42 (the
// commentators). Persons 6-39 are there for the Royal Rumble's entrants. So: slots 7-8 = persons 6-7, filled as
// copies of persons 2 and 5 (one from each side: a 3 on 3 becomes 4 on 4) with the superstars of wwe12_dev_eight_ids
// and their own slot.
constexpr u32 kPersons = 0x8317C84C;  // -> + 132 + n x 48
constexpr u32 kPersonSize = 48;

u32 Person(u32 n) {
  const u32 t = bd::mem::try_load<u32>(kPersons);
  return t && n < 43 ? t + 132 + n * kPersonSize : 0;
}

bool FillPersons() {
  for (u32 n = 0; n < 6; ++n) {  // (a match of 6 chosen: persons 0-5 all set)
    const u32 p = Person(n);
    if (!p || bd::mem::try_load<u32>(p + 16) == 51200 || bd::mem::try_load<u32>(p + 16) == 0)
      return false;
  }
  static std::atomic<int> logged{0};
  for (u32 slot : {7u, 8u}) {
    const u32 to = Person(slot - 1), from = Person(slot == 7 ? 2 : 5), id = IdFor(slot);
    if (!to || !from || id < 100)
      return false;
    if (bd::mem::try_load<u32>(to + 16) == id && bd::mem::try_load<u32>(to + 8) == slot)
      continue;  // (done already)
    for (u32 b = 0; b < kPersonSize; b += 4)
      bd::mem::store<u32>(to + b, bd::mem::try_load<u32>(from + b));
    bd::mem::store<u32>(to + 16, id);
    bd::mem::store<u32>(to + 8, slot);
    if (logged++ < 20)
      BD_INFO("[eight] person {} (slot {}) = person {}'s copy, superstar {} attire {}: {}", slot - 1, slot,
              slot == 7 ? 2 : 5, id / 100, id % 100, Bytes(to, kPersonSize));
  }
  return true;
}

}  // namespace

REXCVAR_DEFINE_BOOL(wwe12_dev_eight_persons_map, true, "WWE12",
                    "Dev (wwe12_dev_eight_wrestlers): slots 7-8 are persons 6-7 (copies of persons 2 / 5 with "
                    "wwe12_dev_eight_ids) instead of the commentators 41-42.");

REX_EXTERN(__imp__sub_8268B218);
extern "C" REX_FUNC(sub_8268B218) {
  const u32 out = ctx.r3.u32;
  __imp__sub_8268B218(ctx, base);
  if (!REXCVAR_GET(wwe12_dev_eight_wrestlers) || !REXCVAR_GET(wwe12_dev_eight_persons_map) || !out)
    return;
  if (!FillPersons())
    return;
  bd::mem::store<u32>(out + 28, 6);
  bd::mem::store<u32>(out + 32, 7);
  if (!g_mapped.exchange(true)) {
    // Try 8b (2026-11-22): a 48 KB physical allocation was refused for slot 7's model while the 512 MB were far from
    // full (about 170 MB left in all). The SDK patch rexglue-sdk-physical-any-range lets a request refused in the
    // address range the game asked for go anywhere (address limits only matter to the console's hardware); on only
    // from now (the game probes memory until refused at start-up).
    rex::cvar::SetFlagByName("physical_alloc_any_range", "true");
    BD_INFO("[eight] physical_alloc_any_range on");
  }
  static std::atomic<int> logged{0};
  if (logged++ < 10)
    BD_INFO("[eight] slots -> persons: 7 -> 6, 8 -> 7 (from {:08X})", u32(ctx.lr));
}

// ---- try 8 (2026-11-22): what memory is refused ---------------------------------------------------------------------
// Tries 6 and 7 crashed the same way while loading slot 7's model (sub_82837EC8, a part's buffer from sub_82A9C000), with
// two superstars not in the match the second time (102, 107): "PhysicalHeap::Alloc unable to alloc physical memory in
// parent heap", then the empty result is used. The guest's physical memory is the console's 512 MB (shared by the game's
// heaps, mapped at start-up, and its physical allocations). sub_821AC5E8(size, attributes) is the game's allocator for
// such memory (XMemAlloc-like, by category); when it gives 0 with the 8 superstars on, the size, the attributes and
// the caller are logged, with how much physical memory is left in 4 KB / 64 KB / 16 MB pages.
REX_EXTERN(__imp__sub_821AC5E8);
extern "C" REX_FUNC(sub_821AC5E8) {
  const u32 size = ctx.r3.u32, attr = ctx.r4.u32, caller = u32(ctx.lr);
  __imp__sub_821AC5E8(ctx, base);
  if (ctx.r3.u32 || !REXCVAR_GET(wwe12_dev_eight_wrestlers) || !g_mapped.load())
    return;  // (only once slots 7-8 are mapped, before the models load - try 8 logged nothing while it waited for
             // slot 7 to be asked, which comes after; the 446 refusals of every start-up are the game's own probing)
  static std::atomic<int> logged{0};
  if (logged++ >= 40)
    return;
  std::string left;
  if (auto *memory = REX_KERNEL_MEMORY())
    for (uint32_t ps : {4096u, 65536u, 16u << 20})
      if (auto *h = memory->LookupHeapByType(true, ps))
        left += fmt::format(" {}K pages {} of {} free;", ps >> 10, h->GetUnreservedPageCount(), h->GetTotalPageCount());
  BD_WARN("[eight] memory refused: {} bytes ({} KB), attributes {:08X}, for {:08X} |{}", size, size / 1024, attr, caller,
          left);
}

// ---- try 10 (2026-11-22): slots 7-8 stand still ------------------------------------------------------------------
// Try 9: 8 superstars in the ring (iMrBurn's screenshot), 60 fps, but slots 7-8 stand still, in a tag match and in a
// ladder match too (so not the tag rule's waiting partner). An actor's brain ('CMIF', update sub_8232E3B0(brain),
// [brain + 32] = the actor) acts only if actor + 1044 != 0 and (actor + 1096 == 0 or his motion, [[actor + 680]] u16,
// is the free motion 1350) - docs/arbitre_special.md: after another motion the referee stood still until
// sub_8247C670 (Free) put him back in 1350. Slots 7-8 never made an entrance. Here, for them only: the fields logged
// (every 5 s), and when one stays out of 1350 for 2 s with + 1096 set, Free + 1096 = 0, as for the Special Referee.
// The 10 s list says how many brain updates each slot had: none means their brain is never run (next step elsewhere).
REX_EXTERN(__imp__sub_8232E3B0);
REX_EXTERN(__imp__sub_8247C670);
namespace {
std::array<long long, 9> g_out_since{};
std::array<long long, 9> g_brain_logged{};
}  // namespace

extern "C" REX_FUNC(sub_8232E3B0) {
  const u32 brain = ctx.r3.u32;
  if (REXCVAR_GET(wwe12_dev_eight_wrestlers) && g_mapped.load() && brain) {
    const u32 actor = bd::mem::try_load<u32>(brain + 32);
    for (u32 slot = 0; slot < 9 && actor; ++slot) {
      if (bd::mem::try_load<u32>(kList + slot * 4) != actor)
        continue;
      g_brain_calls[slot].fetch_add(1);
      if (slot != 7 && slot != 8)
        break;
      const u32 st = bd::mem::try_load<u32>(actor + 680);
      const u32 motion = st ? bd::mem::try_load<u16>(st) : 0xFFFF;
      const u32 f1044 = bd::mem::try_load<u32>(actor + 1044), f1096 = bd::mem::try_load<u32>(actor + 1096);
      const long long now = NowMs();
      if (now - g_brain_logged[slot] > 5000) {
        g_brain_logged[slot] = now;
        BD_INFO("[eight] brain slot {}: actor {:08X} motion {} +1044 {:08X} +1096 {} +1880 {} +2155 {}", slot, actor,
                motion, f1044, f1096, bd::mem::try_load<u32>(actor + 1880), bd::mem::try_load<u8>(actor + 2155));
      }
      if (motion == 1350 || f1096 == 0) {
        g_out_since[slot] = 0;
      } else if (!g_out_since[slot]) {
        g_out_since[slot] = now;
      } else if (now - g_out_since[slot] > 2000) {
        g_out_since[slot] = 0;
        PPCContext c = ctx;
        c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
        c.r3.u64 = actor;
        __imp__sub_8247C670(c, base);
        bd::mem::store<u32>(actor + 1096, 0);
        BD_INFO("[eight] slot {}: out of the free motion (motion {}) for 2 s: Free, +1096 = 0", slot, motion);
      }
      break;
    }
  }
  __imp__sub_8232E3B0(ctx, base);
}

// ---- try 12 (2026-11-22): let the game activate slots 7-8 itself ----------------------------------------------
// Try 11 (taking slots 7-8 out of sub_823B8028's list) is undone: that list holds all the characters placed at the
// match's start (8 in a ladder of 6 + 2), and taking two out moved slots 2 and 5 outside the ring. What really keeps
// slots 7-8 still: sub_826DDC30, step by step, runs sub_826DD3F0(obj, slot) for slots 0-8. For a character whose role
// suits the mode (+12 of obj: mode 1 = roles 0-3, mode 2 = role 4) it activates him: +1736 = +1752 = 0, [+1028] = 0
// (the "out of the match" flags set by sub_826DD2C0 / sub_826DDC30), his slot, person and team, his place in the
// list, his motion set up (vtable +16 of +1696). When it ran for slots 7-8 the game had just set their role back to 4
// (the setup's rebuild of the participant table): skipped, so they kept the flags and the idle 20150. Here, just before
// it runs for slot 7 or 8 (our made characters), their role is 0 again, so the game activates them as superstars.
REX_EXTERN(__imp__sub_826DD3F0);
extern "C" REX_FUNC(sub_826DD3F0) {
  const u32 slot = ctx.r4.u32;
  if ((slot == 7 || slot == 8) && REXCVAR_GET(wwe12_dev_eight_wrestlers) && g_mapped.load()) {
    const u32 table = bd::mem::try_load<u32>(0x8317434C);  // ([0x83170000 + 17228]: the loader's per-slot characters)
    const u32 a = table ? bd::mem::try_load<u32>(table + (slot + 23) * 4) : 0;
    const u32 mode = bd::mem::try_load<u32>(ctx.r3.u32 + 12);
    const u32 role = a ? bd::mem::try_load<u32>(a + 3428) : 0xFFFFFFFFu;
    if (a && role == 4)
      bd::mem::store<u32>(a + 3428, 0);
    static std::atomic<int> logged{0};
    if (logged++ < 20)
      BD_INFO("[eight] activating slot {}: character {:08X} (made {:08X}) mode {} role {} -> {}", slot, a,
              g_made[slot].load(), mode, int(role), a ? int(bd::mem::try_load<u32>(a + 3428)) : -1);
  }
  __imp__sub_826DD3F0(ctx, base);
}

// ---- try 16 (2026-11-22): two more places in the behaviour program table ------------------------------------------
// The table (study of 2026-11-22): [0x8322E1B4] -> object of sub_8295BA68, its +8 = the manager (76 bytes, sub_8295D6A0),
// whose last 7 words (+48..+72, "place n" = [manager + (12 + n) x 4]) are 16-byte objects made by sub_8295C470 (called
// when a match loads, by sub_8295BCF8) with sub_8295FC10(object, [[manager + 44] + 8], [manager + 40]) in the heap
// [manager + 40]. A character's place is his +3468 (record +7, else his slot). Every reader checks n < 7:
//   n in r4: sub_8295BE88, sub_8295BEB0, sub_8295BEE8, sub_8295C0F0, sub_8295C358, sub_8295C558, sub_8295C7F0;
//   n = byte [r4 + 4]: sub_8295D5D8; n = word [r4 + 4]: sub_8295D1C0;
//   n = the brain's character's +3468: sub_8295DBE0 (when a brain is made: places it, programs 50 / 51).
// Here: two more 16-byte objects are made the same way after sub_8295C470 (places 7 and 8, kept by us), and each reader
// called with n = 7 or 8 runs with n = 6 while place 6 holds our object for 7 or 8 (place 6 is nobody's: slots 0-5 are
// on 0-5), then place 6 and n are put back. Slots 7-8 keep +3468 = 7 / 8.
REX_EXTERN(__imp__sub_8295C470);
REX_EXTERN(__imp__sub_8295FC10);
REX_EXTERN(__imp__sub_827D1F18);
REX_EXTERN(__imp__sub_827D28D0);
REX_EXTERN(__imp__sub_827D2950);
REX_EXTERN(__imp__sub_827D2548);
REX_EXTERN(__imp__sub_827D3600);
REX_EXTERN(__imp__sub_8295BE88);
REX_EXTERN(__imp__sub_8295BEB0);
REX_EXTERN(__imp__sub_8295BEE8);
REX_EXTERN(__imp__sub_8295C0F0);
REX_EXTERN(__imp__sub_8295C358);
REX_EXTERN(__imp__sub_8295C558);
REX_EXTERN(__imp__sub_8295C7F0);
REX_EXTERN(__imp__sub_8295D5D8);
REX_EXTERN(__imp__sub_8295D1C0);
REX_EXTERN(__imp__sub_8295DBE0);

namespace {
std::array<std::atomic<u32>, 2> g_extra{};  // our 16-byte place objects for places 7 and 8
constexpr u32 kWindow = 6;                  // the place lent to 7 / 8 during a call

u32 Manager() {
  const u32 a = bd::mem::try_load<u32>(0x8322E1B4);
  return a ? bd::mem::try_load<u32>(a + 8) : 0;
}

// Before a reader runs for place n: true (and place 6's own object in *saved) if n is 7 or 8 and place 6 now holds ours.
bool Lend(u32 manager, u32 n, u32 *saved) {
  if ((n != 7 && n != 8) || !REXCVAR_GET(wwe12_dev_eight_wrestlers) || !manager || manager != Manager())
    return false;
  const u32 extra = g_extra[n - 7].load();
  if (!extra)
    return false;
  *saved = bd::mem::load<u32>(manager + (12 + kWindow) * 4);
  bd::mem::store<u32>(manager + (12 + kWindow) * 4, extra);
  static std::atomic<int> logged{0};
  if (logged++ < 30)
    BD_INFO("[eight] program place {} lent place {} ({:08X} instead of {:08X})", n, kWindow, extra, *saved);
  return true;
}
void GiveBack(u32 manager, u32 saved) { bd::mem::store<u32>(manager + (12 + kWindow) * 4, saved); }

// A call of the game's allocator / constructors with a scratch stack below the hook's.
PPCContext Scratch(const PPCContext &ctx) {
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
  return c;
}
}  // namespace

extern "C" REX_FUNC(sub_8295C470) {
  const u32 manager = ctx.r3.u32;
  __imp__sub_8295C470(ctx, base);
  g_extra[0] = 0;
  g_extra[1] = 0;
  if (!REXCVAR_GET(wwe12_dev_eight_wrestlers) || !manager)
    return;
  const u32 heap = bd::mem::try_load<u32>(manager + 40), shared = bd::mem::try_load<u32>(manager + 44);
  const u32 arg = shared ? bd::mem::try_load<u32>(shared + 8) : 0;
  PPCContext c = Scratch(ctx);
  __imp__sub_827D1F18(c, base);  // the current heap, to put back
  const u32 before = c.r3.u32;
  c = Scratch(ctx);
  c.r3.u64 = heap;
  __imp__sub_827D28D0(c, base);
  for (u32 k = 0; k < 2; ++k) {
    c = Scratch(ctx);
    __imp__sub_827D2950(c, base);  // (as sub_8295C470: 16 bytes from sub_827D2548, or one unit from sub_827D3600)
    const bool bytes = c.r3.u32 != 0;
    c = Scratch(ctx);
    c.r3.u64 = bytes ? 16 : 1;
    c.r4.u64 = 1;
    if (bytes)
      __imp__sub_827D2548(c, base);
    else
      __imp__sub_827D3600(c, base);
    const u32 obj = c.r3.u32;
    if (obj) {
      c = Scratch(ctx);
      c.r3.u64 = obj;
      c.r4.u64 = arg;
      c.r5.u64 = heap;
      __imp__sub_8295FC10(c, base);
    }
    g_extra[k] = obj;
  }
  c = Scratch(ctx);
  c.r3.u64 = before;
  __imp__sub_827D28D0(c, base);
  BD_INFO("[eight] program table {:08X}: places 7 and 8 made at {:08X} / {:08X} (heap {:08X})", manager,
          g_extra[0].load(), g_extra[1].load(), heap);
}

#define WWE12_EIGHT_LEND_R4(fn)                            extern "C" REX_FUNC(fn) {                                  const u32 manager = ctx.r3.u32, n = ctx.r4.u32;          u32 saved = 0;                                           if (Lend(manager, n, &saved)) {                            ctx.r4.u64 = kWindow;                                    __imp__##fn(ctx, base);                                  GiveBack(manager, saved);                                return;                                                }                                                        __imp__##fn(ctx, base);                                }
WWE12_EIGHT_LEND_R4(sub_8295BE88)
WWE12_EIGHT_LEND_R4(sub_8295BEB0)
WWE12_EIGHT_LEND_R4(sub_8295BEE8)
WWE12_EIGHT_LEND_R4(sub_8295C0F0)
WWE12_EIGHT_LEND_R4(sub_8295C358)
WWE12_EIGHT_LEND_R4(sub_8295C558)
WWE12_EIGHT_LEND_R4(sub_8295C7F0)
#undef WWE12_EIGHT_LEND_R4

extern "C" REX_FUNC(sub_8295D5D8) {  // n = byte [r4 + 4]
  const u32 manager = ctx.r3.u32, arg = ctx.r4.u32;
  const u32 n = arg ? bd::mem::try_load<u8>(arg + 4) : 0;
  u32 saved = 0;
  if (arg && Lend(manager, n, &saved)) {
    bd::mem::store<u8>(arg + 4, u8(kWindow));
    __imp__sub_8295D5D8(ctx, base);
    bd::mem::store<u8>(arg + 4, u8(n));
    GiveBack(manager, saved);
    return;
  }
  __imp__sub_8295D5D8(ctx, base);
}

extern "C" REX_FUNC(sub_8295D1C0) {  // n = word [r4 + 4]
  const u32 manager = ctx.r3.u32, arg = ctx.r4.u32;
  const u32 n = arg ? bd::mem::try_load<u32>(arg + 4) : 0;
  u32 saved = 0;
  if (arg && Lend(manager, n, &saved)) {
    bd::mem::store<u32>(arg + 4, kWindow);
    __imp__sub_8295D1C0(ctx, base);
    bd::mem::store<u32>(arg + 4, n);
    GiveBack(manager, saved);
    return;
  }
  __imp__sub_8295D1C0(ctx, base);
}

extern "C" REX_FUNC(sub_8295DBE0) {  // n = the brain's character's +3468 ([[r3]] = the character)
  const u32 obj = ctx.r3.u32;
  const u32 owner = obj ? bd::mem::try_load<u32>(obj) : 0, actor = owner ? bd::mem::try_load<u32>(owner) : 0;
  const u32 n = actor ? bd::mem::try_load<u32>(actor + 3468) : 0;
  const u32 manager = Manager();
  u32 saved = 0;
  if (actor && Lend(manager, n, &saved)) {
    bd::mem::store<u32>(actor + 3468, kWindow);
    __imp__sub_8295DBE0(ctx, base);
    bd::mem::store<u32>(actor + 3468, n);
    GiveBack(manager, saved);
    return;
  }
  __imp__sub_8295DBE0(ctx, base);
}

// ---- Try 17 (2026-11-29, log only): where slots 7-8 stop on the way to an AI program ----
// docs/etude_plus_de_6_catcheurs.md, "Lecture du 2026-11-29". sub_8268C3D0(mgr, slot) asks a slot's load when
// [mgr + (slot + 21) * 4] != 0 and [[0x8317434C] + (slot + 51) * 4] == 0; sub_822ED298(mgr, slot, record, ...) makes
// the request; the 48-byte load object's update sub_823BD9E8 (state at +28, record at +20, [+44] its helper: +16
// ready, +108 "loaded apart") reaches the AI program at states 4-5. Nothing is changed here.
namespace {
std::mutex g_t17_mu;
std::array<u32, 12> g_t17_objs{};   // load objects seen
std::array<u32, 12> g_t17_last{};   // their last logged state word
std::atomic<int> g_t17_lines{0};
bool T17On() { return REXCVAR_GET(wwe12_dev_eight_wrestlers) && g_t17_lines.load() < 400; }
}  // namespace

REX_EXTERN(__imp__sub_8268C3D0);
extern "C" REX_FUNC(sub_8268C3D0) {
  const u32 mgr = ctx.r3.u32, slot = ctx.r4.u32;
  if (T17On() && slot < 12) {
    const u32 want = bd::mem::load<u32>(mgr + (slot + 21) * 4);
    const u32 tbl = bd::mem::load<u32>(0x8317434C);
    const u32 done = (tbl && slot < 9) ? bd::mem::load<u32>(tbl + (slot + 51) * 4) : 0;
    static std::array<u32, 12> s_last{};
    const u32 now = 0x80000000u | (want ? 1u : 0u) | (done ? 2u : 0u);
    if (s_last[slot] != now) {
      s_last[slot] = now;
      ++g_t17_lines;
      BD_INFO("[eight] t17 ask slot {}: wanted {} already {}", slot, want, done);
    }
  }
  __imp__sub_8268C3D0(ctx, base);
}

REX_EXTERN(__imp__sub_822ED298);
extern "C" REX_FUNC(sub_822ED298) {
  const u32 slot = ctx.r4.u32, rec = ctx.r5.u32;
  if (T17On()) {
    ++g_t17_lines;
    BD_INFO("[eight] t17 request slot {}: record 0x{:08X} id {} person {} slot {} role {} ({} loader)", slot, rec,
            rec ? bd::mem::load<u32>(rec) : 0u, rec ? bd::mem::load<u8>(rec + 4) : 0u,
            rec ? bd::mem::load<u8>(rec + 5) : 0u, rec ? bd::mem::load<u8>(rec + 6) : 0u,
            rec && bd::mem::load<u32>(rec) <= 4999 ? "56-byte" : "48-byte");
  }
  __imp__sub_822ED298(ctx, base);
}

REX_EXTERN(__imp__sub_823BD9E8);
extern "C" REX_FUNC(sub_823BD9E8) {
  const u32 obj = ctx.r3.u32;
  __imp__sub_823BD9E8(ctx, base);
  if (!T17On())
    return;
  const u32 state = bd::mem::load<u32>(obj + 28), rec = bd::mem::load<u32>(obj + 20),
            help = bd::mem::load<u32>(obj + 44);
  const u32 ready = help ? bd::mem::load<u32>(help + 16) : 0, apart = help ? bd::mem::load<u32>(help + 108) : 0;
  const u32 word = (state & 0xFF) | (ready ? 0x100u : 0u) | (apart ? 0x200u : 0u) | (rec ? 0x400u : 0u);
  std::lock_guard lock(g_t17_mu);
  u32 k = 0;
  while (k < g_t17_objs.size() && g_t17_objs[k] && g_t17_objs[k] != obj)
    ++k;
  if (k == g_t17_objs.size())
    return;
  g_t17_objs[k] = obj;
  if (g_t17_last[k] == word)
    return;
  g_t17_last[k] = word;
  ++g_t17_lines;
  BD_INFO("[eight] t17 load object {} (0x{:08X}): state {} | record 0x{:08X} slot {} person {} | helper ready {} "
          "apart {} | +36 {}",
          k, obj, state, rec, rec ? bd::mem::load<u8>(rec + 5) : 0xFFu, rec ? bd::mem::load<u8>(rec + 4) : 0xFFu,
          ready, apart, bd::mem::load<u32>(obj + 36));
}

// ---- Try 20 (2026-11-30): who holds slots 7-8 in the outside-match wait ----
// Try 18 / 19: sub_823C6BC0(component, v) (`stw r4,68(r3)`; the component at actor + 1028, so actor + 1096) writes 1 for
// slot 7's actor about 3 times a frame, role 0 or not. Here: each distinct caller (guest return address) that writes
// a non-zero value for slots 7-8's actors is logged; with wwe12_dev_eight_block_wait (test, off) the value is refused
// (0 written instead) for those two actors only.
REXCVAR_DEFINE_BOOL(wwe12_dev_eight_block_wait, false, "WWE12",
                    "Dev (8 wrestlers, try 20): refuse the outside-match wait (actor +1096 != 0) for slots 7-8.");

REX_EXTERN(__imp__sub_823C6BC0);
extern "C" REX_FUNC(sub_823C6BC0) {
  const u32 comp = ctx.r3.u32, v = ctx.r4.u32;
  if (v != 0 && REXCVAR_GET(wwe12_dev_eight_wrestlers) && g_armed.load()) {
    for (u32 slot : {7u, 8u}) {
      const u32 a = g_made[slot].load();
      if (!a || comp != a + 1028)
        continue;
      const u32 lr = u32(ctx.lr);
      static std::mutex s_mu;
      static std::vector<u32> s_seen;
      {
        std::lock_guard lock(s_mu);
        if (std::find(s_seen.begin(), s_seen.end(), lr) == s_seen.end() && s_seen.size() < 32) {
          s_seen.push_back(lr);
          BD_INFO("[eight] t20 slot {}: outside-match wait {} written, called from {:08X}{}", slot, v, lr,
                  REXCVAR_GET(wwe12_dev_eight_block_wait) ? " (refused)" : "");
        }
      }
      if (REXCVAR_GET(wwe12_dev_eight_block_wait))
        ctx.r4.u64 = 0;
    }
  }
  __imp__sub_823C6BC0(ctx, base);
}

// ---- Track 1 fix (2026-12-14). The fight part at actor + 3400 (a 14928-byte object, sub_822C5FA0) is made at match
// set-up by sub_821E4340 (and sub_821E1D80, which it calls): for each of the 9 actors of 0x8317B770 that has no part
// in its component list (actor + 1696; sub_822BB700 gives the part, 0 = none), but sub_821E1D80 only for an actor
// numbered below 6 ([actor + 1764] < 6). Slots 7-8 (numbers 7 / 8) never got one: their brain runs, with a target, but
// they never fight (6-pack log of 2026-12-14). After the game's function, the same calls for slots 7-8: the actor's
// heap (+3476) made current (sub_827D1F18 / sub_827D28D0), sub_821A0000(14928), sub_822C5FA0(object, actor,
// [[actor + 32] + 132]), the component's method + 4 (component, object), + 3400 = sub_822BB700(component), the heap
// put back. Only once slot 0 has its part (the game has done its own), and every pointer checked first.
REX_EXTERN(__imp__sub_821E4340);
REX_EXTERN(__imp__sub_822BB700);
REX_EXTERN(__imp__sub_821A0000);
REX_EXTERN(__imp__sub_822C5FA0);

namespace {
std::atomic<int> g_part_lines{0};
void PartLine(const std::string &t) {
  if (g_part_lines++ < 60)
    BD_INFO("[eight] fight part: {}", t);
}

u32 PartOf(const PPCContext &ctx, u8 *base, u32 comp) {
  PPCContext c = Scratch(ctx);
  c.r3.u64 = comp;
  __imp__sub_822BB700(c, base);
  return c.r3.u32;
}

void MakeFightPart(const PPCContext &ctx, u8 *base, u32 slot) {
  const u32 a = bd::mem::try_load<u32>(kList + slot * 4);
  if (!a || a != g_made[slot].load()) {
    PartLine(fmt::format("slot {}: no actor of ours ({:08X})", slot, a));
    return;
  }
  const u32 comp = a + 1696;
  const u32 have = bd::mem::try_load<u32>(a + 3400), part = PartOf(ctx, base, comp);
  if (have || part) {
    PartLine(fmt::format("slot {}: already has one (+3400 {:08X}, part {:08X})", slot, have, part));
    return;
  }
  const u32 heap = bd::mem::try_load<u32>(a + 3476), sub = bd::mem::try_load<u32>(a + 32);
  const u32 arg = sub ? bd::mem::try_load<u32>(sub + 132) : 0;
  const u32 vt = bd::mem::try_load<u32>(comp), fn = vt ? bd::mem::try_load<u32>(vt + 4) : 0;
  PPCFunc *add = fn ? rex::runtime::ResolveIndirectFunction(fn) : nullptr;
  if (!heap || !sub || !add) {
    PartLine(fmt::format("slot {}: skipped (heap {:08X}, +32 {:08X}, add method {:08X})", slot, heap, sub, fn));
    return;
  }
  PPCContext c = Scratch(ctx);
  __imp__sub_827D1F18(c, base);
  const u32 before = c.r3.u32;
  c = Scratch(ctx);
  c.r3.u64 = heap;
  __imp__sub_827D28D0(c, base);
  c = Scratch(ctx);
  c.r3.u64 = 14928;
  __imp__sub_821A0000(c, base);
  u32 obj = c.r3.u32;
  if (obj) {
    c = Scratch(ctx);
    c.r3.u64 = obj;
    c.r4.u64 = a;
    c.r5.u64 = arg;
    __imp__sub_822C5FA0(c, base);
    obj = c.r3.u32;
  }
  if (obj) {
    c = Scratch(ctx);
    c.r3.u64 = comp;
    c.r4.u64 = obj;
    add(c, base);
    bd::mem::store<u32>(a + 3400, PartOf(ctx, base, comp));
  }
  c = Scratch(ctx);
  c.r3.u64 = before;
  __imp__sub_827D28D0(c, base);
  PartLine(fmt::format("slot {}: actor {:08X} number {} -> object {:08X}, +3400 now {:08X} (heap {:08X})", slot, a,
                       bd::mem::try_load<u32>(a + 1764), obj, bd::mem::try_load<u32>(a + 3400), heap));
}
}  // namespace

extern "C" REX_FUNC(sub_821E4340) {
  __imp__sub_821E4340(ctx, base);
  if (!REXCVAR_GET(wwe12_dev_eight_wrestlers) || !REXCVAR_GET(wwe12_dev_eight_fight_part) || !g_armed.load())
    return;
  const u32 first = bd::mem::try_load<u32>(kList);
  if (!first || !bd::mem::try_load<u32>(first + 3400))
    return;  // the game has not made its own parts yet
  for (u32 slot : {7u, 8u})
    MakeFightPart(ctx, base, slot);
}
