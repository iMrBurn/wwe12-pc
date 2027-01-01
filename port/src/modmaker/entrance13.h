// A superstar's entrance from WWE '13 (docs/plan_movesets.md, step 4). WWE '13's entrances are WWE '12's format
// (Kaiko's OTHER_GAMES_ENTRANCES.md; compared here: Cena's script 93 % the same bytes, the same track trees):
//  - WWE '13: pac\evt\Entrance00..08.pac (xcompressed EPK8), groups "EVP " (the script, "0FOP") and "EVZ " (a PACH of
//    YANM tracks, one per object), entries named by the entrance number: NNN and its variants 1xNNN (10NNN..14NNN);
//  - WWE '12: pac\evt\Nyujyo0-9,A.pac, the same entries in groups by number range (Nyujyo0 EVP1 / EVZ1 100.., Nyujyo1
//    EVP2 137.., Nyujyo2 EVP3 179.., Nyujyo3 EVP4 272.., Nyujyo4 EVP5 328.., Nyujyo5 EVPE 480.., Nyujyo6 EVPF 512..,
//    Nyujyo7 EVPG 532.., Nyujyo8 EVPH 552.., Nyujyo9 EVPI 600..855, NyujyoA EVPK 50..55); the superstar's CHAR / PRO
//    +0x1D4 names the entrance (16-bit little-endian).
// (Its theme comes with the superstar, any game's: theme_source.h, superstar/theme.wem.)
// Besides its script and tracks, an entrance has a game event script (pac\gm.pac GMEV/NNNN, 1536 bytes, PACH; Cena's
// the same bytes in both games) and its effects (pac\prtcls.pac PCE6/NNNN, PACH): without them the superstar never
// showed and no music played (2026-10-28, the game's lookups logged: /GMEV/0246 and /PCE6/0246 missing).
// WWE 2K14 stores its entrances (Entrance00-08.pac) and victory scenes (Winning00-03.pac) the same way, in xcompressed
// EPAC (Kaiko's wwe13_entrance.py): the same scripts and tracks (Cena 139: the same sizes, the same YANM; its tracks'
// header names "25000139_A00_def" where WWE '12 / '13 have "25000", after a length of 5), so the readers below take it too.
// Entrance(): an entrance's entries as WWE '13 stores them (unpacked), for the game to serve under WWE '12's names; the
// tracks' IK legs baked to FK (yanm_ik.h: WWE '12 ignores IK, the feet walked on their heels).
#pragma once

#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "game_disc.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"
#include "svrfmt/pac.h"
#include "svrfmt/texture.h"
#include "svrfmt/xcompress.h"
#include "yanm_ik.h"

namespace entrance13 {

using Bytes = std::vector<uint8_t>;

struct Part {
  int number = 0;    // NNN or a variant 1xNNN
  std::string kind;  // "EVP" (the script), "EVZ" (the tracks), "GMEV" (the game event script), "PCE6" (the effects)
  Bytes data;
};

// 2K14's track records name their object "25000254_A00_def" (+0x4C, the object's number 25000 + index, then the
// entrance's and its variant's); WWE '12 / '13 write "25000" alone. As WWE '12's: the text cut after its 5 digits (its
// own 2K14 entrance served as is, the superstar never showed, 2026-11-01). Returns how many were cut.
inline int NameTracks12(Bytes &evz) {
  Bytes b = svrfmt::IsBpe(evz) ? svrfmt::Unpack(evz) : evz;
  svrfmt::Archive a;
  if (!svrfmt::ArchiveOpen(b, a, nullptr))
    return 0;
  int n = 0;
  for (auto &k : a.root.kids) {
    Bytes d = svrfmt::ArchiveData(k);
    if (svrfmt::IsBpe(d))
      d = svrfmt::Unpack(d);
    if (d.size() < 0x70 || d[0x4C] != '2' || d[0x4C + 5] == 0)
      continue;
    std::fill(d.begin() + 0x4C + 5, d.begin() + 0x6C, uint8_t(0));
    svrfmt::ArchiveReplace(k, d), ++n;
  }
  if (n)
    evz = svrfmt::ArchiveSave(a);
  return n;
}

// WWE '12's group letter for an entrance number (its base number: the last three digits), "" if none.
inline std::string Group12(int number) {
  const int n = number % 1000;
  if (n >= 50 && n <= 55)
    return "K";
  struct R {
    int from;
    const char *g;
  };
  static const R r[] = {{600, "I"}, {552, "H"}, {532, "G"}, {512, "F"}, {480, "E"}, {328, "5"},
                        {272, "4"}, {179, "3"}, {137, "2"}, {100, "1"}};
  for (const auto &x : r)
    if (n >= x.from)
      return x.g;
  return "";
}

// WWE '12's Nyujyo file for a group letter.
inline std::string File12(const std::string &group) {
  static const char *g = "12345EFGHIK";
  for (int i = 0; g[i]; ++i)
    if (group.size() == 1 && group[0] == g[i]) {
      char f[32];
      snprintf(f, sizeof(f), "pac/evt/Nyujyo%c.pac", i < 10 ? char('0' + i) : 'A');
      return f;
    }
  return "";
}

// Whether WWE '12 (w12: the player's) has an entrance `number` already (in its Nyujyo file for that group).
inline bool Exists12(const disc::GameDisc &w12, int number) {
  const std::string g = Group12(number), file = File12(g);
  Bytes b;
  svrfmt::Archive a;
  if (file.empty() || !w12.Read(file, b) || !svrfmt::ArchiveOpen(b, a, nullptr))
    return true;  // (unknown: as taken)
  for (const auto &k : a.root.kids)
    if (k.group.rfind("EVP", 0) == 0 && atoi(k.name.c_str()) == number)
      return true;
  return false;
}

// A source script's full-screen video (its tail's record of type 9, {u16 type, u16 0, u32 frame, u16 frames, u16
// items, offset}: 2K15 Bray Wyatt 398 from frame 0 for 1220 frames, his video full screen while he waits in the dark;
// WWE '12 Drew McIntyre 278 730): how many frames, 0 if none. Its tail at +0x1C (offsets from +8).
inline uint32_t FullScreenOf(const Bytes &evp) {
  auto Be32 = [&](const Bytes &b, size_t o) {
    return o + 4 <= b.size() ? uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3] : 0u;
  };
  if (evp.size() < 0x50 || !Be32(evp, 0x1C))
    return 0;
  const size_t h = size_t(Be32(evp, 0x1C)) + 8;
  if (h + 8 > evp.size())
    return 0;
  const uint32_t lists = Be32(evp, h) & 0xFFFF, at = Be32(evp, h + 4) + 8;
  for (uint32_t l = 0; l < lists && l < 64 && at + 16 * size_t(l + 1) <= evp.size(); ++l)
    if ((Be32(evp, at + 16 * l) >> 16) == 9 && Be32(evp, at + 16 * l + 4) == 0)
      return Be32(evp, at + 16 * l + 8) >> 16;
  return 0;
}

// The frame its tail's music record (type 1) starts at, set: 0 when the theme carries its full-screen video's sound
// first (theme_convert::ToPcmWithIntro). Returns whether it had one.
inline bool SetMusicFrame(Bytes &evp, uint32_t frame) {
  auto be32 = [&](size_t o) {
    return o + 4 <= evp.size() ? uint32_t(evp[o]) << 24 | uint32_t(evp[o + 1]) << 16 | uint32_t(evp[o + 2]) << 8 | evp[o + 3] : 0u;
  };
  if (evp.size() < 0x50 || !be32(0x1C))
    return false;
  const size_t h = size_t(be32(0x1C)) + 8;
  const uint32_t lists = be32(h) & 0xFFFF, at = be32(h + 4) + 8;
  bool found = false;
  for (uint32_t l = 0; l < lists && l < 64 && at + 16 * size_t(l + 1) <= evp.size(); ++l)
    if ((be32(at + 16 * l) >> 16) == 1) {
      for (int k = 0; k < 4; ++k)
        evp[at + 16 * l + 4 + size_t(k)] = uint8_t(frame >> (24 - 8 * k));
      found = true;
    }
  return found;
}

// WWE '12's entrance scripts (their base number, not the variants) end with a tail (Kaiko's svr08_entrance.py:
// header +0x18 = 0x10000, +0x1C its offset; {u16 number, u16 2, offset of the records}, records {u16 type, u16 0, u32
// 100, u32 3, offset of 3 items {u8 kind, u24 0, offset of the value}}): type 1, the music (u32 999: the superstar's
// own), and type 8, the movie (u16 999: its titantron). WWE '13's and 2K14's have none; without it the game played the
// entrance with no music, no crowd and no titantron (2K14 Ultimate Warrior, 2026-11-01; WWE '13 Mankind had been given
// this tail by hand). Offsets are from +8, listed in the POF0 after the data. Returns whether a tail was added.
inline bool AddTail12(Bytes &evp, int number, uint32_t fullscreen = 0) {
  using yanm::ik::detail::Put16;
  using yanm::ik::detail::Put32;
  auto b32 = [&](size_t o) { return uint32_t(evp[o]) << 24 | uint32_t(evp[o + 1]) << 16 | uint32_t(evp[o + 2]) << 8 | evp[o + 3]; };
  if (evp.size() < 0x50 || memcmp(evp.data(), "0FOP", 4))
    return false;
  const uint32_t end = b32(4);  // the data's end (from +8): the POF0 chunk follows
  if (end % 4 || 8 + size_t(end) + 8 > evp.size() || memcmp(&evp[8 + end], "POF0", 4))
    return false;
  // A tail of its own (2K14 Damien Sandow's 360: four records of type 13, which WWE '12 doesn't know - his entrance
  // had no music and no titantron, 2026-11-05): replaced when it has neither a music (1) nor a movie (8) record (the
  // data from its start on is dropped: it ends the data, as WWE '12's and 2K14's do); kept otherwise.
  uint32_t t = end;
  if (const uint32_t own = b32(0x1C); own != 0) {
    if (own % 4 || own + 8 > end)
      return false;
    const uint32_t n = uint32_t(evp[8 + own + 2]) << 8 | evp[8 + own + 3], first = b32(8 + own + 4);
    for (uint32_t l = 0; l < n && l < 64; ++l) {
      const size_t r = 8 + size_t(first) + 16 * l;
      if (r + 2 > evp.size())
        return false;
      const uint32_t type = uint32_t(evp[r]) << 8 | evp[r + 1];
      // (kept only when WWE '12's: {u32 frame, u32 3}. 2K14 Chris Jericho's 104 has a music record of 2K14's own
      // form, {u16 120, u16 20, u16 1174, u16 3}: WWE '12 read frame 7864340 and never started his theme, a player's
      // report 2026-11-06; replaced as the others)
      if ((type == 1 || type == 8) && r + 12 <= evp.size() && b32(r + 4) < 0x10000 && (b32(r + 8) >> 16) == 0)
        return false;
    }
    t = own;
  }
  std::vector<uint32_t> pof = yanm::ik::detail::PofRead(evp, 8 + end + 8, b32(8 + end + 4));
  const Bytes rest(evp.begin() + ptrdiff_t(8 + end + 8 + b32(8 + end + 4)), evp.end());
  pof.erase(std::remove_if(pof.begin(), pof.end(), [&](uint32_t o) { return o >= t; }), pof.end());
  evp.resize(8 + t);
  // (a third record, type 9, with `fullscreen`: the entrance video full screen from frame 0 for that many frames, as Drew
  // McIntyre's 278 {u16 9, u32 0, u16 730, u16 1, one item of kind 2: u32 0})
  const uint32_t lists = fullscreen ? 3 : 2, items = 8 + 16 * lists, nitems = fullscreen ? 7 : 6, v = items + 8 * nitems;
  const uint32_t m = v + (fullscreen ? 12 : 8);  // (the movie's values after the music's and the full screen's)
  Bytes tail((m + 6 + 15) / 16 * 16, 0);
  Put16(tail, 0, uint16_t(number)), Put16(tail, 2, uint16_t(lists)), Put32(tail, 4, t + 8);
  // (the music from frame 100, or after the full-screen video: 2K15 Bray Wyatt's started over his video, the user)
  const uint32_t music = fullscreen > 100 ? fullscreen : 100;
  const uint32_t list[3][4] = {{1, music, 3, items}, {8, 100, 3, items + 24}, {9, 0, (fullscreen << 16) | 1, items + 48}};
  for (uint32_t l = 0; l < lists; ++l)
    Put16(tail, 8 + 16 * l, uint16_t(list[l][0])), Put32(tail, 8 + 16 * l + 4, list[l][1]),
        Put32(tail, 8 + 16 * l + 8, list[l][2]), Put32(tail, 8 + 16 * l + 12, t + list[l][3]);
  const uint32_t item[7][2] = {{0x02000000, v + 4}, {0x01000000, v},     {0x01000000, v + 2}, {0x03000000, m},
                               {0x03000000, m + 2}, {0x03000000, m + 4}, {0x02000000, v + 8}};
  for (uint32_t i = 0; i < nitems; ++i)
    Put32(tail, items + 8 * i, item[i][0]), Put32(tail, items + 8 * i + 4, t + item[i][1]);
  Put32(tail, v + 4, 999), Put16(tail, m, 999);
  evp.insert(evp.end(), tail.begin(), tail.end());
  Put32(evp, 0x18, 0x10000), Put32(evp, 0x1C, t);
  pof.push_back(0x1C - 8), pof.push_back(t + 4);
  for (uint32_t l = 0; l < lists; ++l)
    pof.push_back(t + 8 + 16 * l + 12);
  for (uint32_t i = 0; i < nitems; ++i)
    pof.push_back(t + items + 8 * i + 4);
  std::sort(pof.begin(), pof.end());
  pof.erase(std::unique(pof.begin(), pof.end()), pof.end());  // (+0x1C is listed already, even when 0)
  Put32(evp, 4, t + uint32_t(tail.size())), Put32(evp, 0xC, t + uint32_t(tail.size()));
  const Bytes pb = yanm::ik::detail::PofWrite(pof);
  evp.insert(evp.end(), {'P', 'O', 'F', '0'});
  for (int i = 0; i < 4; ++i)
    evp.push_back(uint8_t(uint32_t(pb.size()) >> (24 - 8 * i)));
  evp.insert(evp.end(), pb.begin(), pb.end());
  evp.insert(evp.end(), rest.begin(), rest.end());
  return true;
}

// WWE '12's victory scripts end with a shorter tail: one record, type 8, the movie (u16 999), 3 items of kind 3 (u16
// 999, 0, 0), 0x3C bytes (Cena's 6139). WWE '13's and 2K14's have none: given this one. Returns whether it was added.
inline bool AddVictoryTail12(Bytes &evp, int number) {
  using yanm::ik::detail::Put16;
  using yanm::ik::detail::Put32;
  auto b32 = [&](size_t o) { return uint32_t(evp[o]) << 24 | uint32_t(evp[o + 1]) << 16 | uint32_t(evp[o + 2]) << 8 | evp[o + 3]; };
  if (evp.size() < 0x50 || memcmp(evp.data(), "0FOP", 4) || b32(0x1C) != 0)
    return false;
  const uint32_t t = b32(4);
  if (t % 4 || 8 + size_t(t) + 8 > evp.size() || memcmp(&evp[8 + t], "POF0", 4))
    return false;
  std::vector<uint32_t> pof = yanm::ik::detail::PofRead(evp, 8 + t + 8, b32(8 + t + 4));
  const Bytes rest(evp.begin() + ptrdiff_t(8 + t + 8 + b32(8 + t + 4)), evp.end());
  evp.resize(8 + t);
  Bytes tail(0x3C, 0);
  Put16(tail, 0, uint16_t(number)), Put16(tail, 2, 1), Put32(tail, 4, t + 8);
  Put16(tail, 8, 8), Put32(tail, 0xC, 100), Put32(tail, 0x10, 3), Put32(tail, 0x14, t + 0x18);
  for (uint32_t i = 0; i < 3; ++i)
    Put32(tail, 0x18 + 8 * i, 0x03000000), Put32(tail, 0x1C + 8 * i, t + 0x30 + 2 * i);
  Put16(tail, 0x30, 999);
  evp.insert(evp.end(), tail.begin(), tail.end());
  Put32(evp, 0x18, 0x10000), Put32(evp, 0x1C, t);
  for (uint32_t o : {0x1Cu - 8, t + 4, t + 0x14, t + 0x1C, t + 0x24, t + 0x2C})
    pof.push_back(o);
  std::sort(pof.begin(), pof.end());
  pof.erase(std::unique(pof.begin(), pof.end()), pof.end());
  Put32(evp, 4, t + 0x3C), Put32(evp, 0xC, t + 0x3C);
  const Bytes pb = yanm::ik::detail::PofWrite(pof);
  evp.insert(evp.end(), {'P', 'O', 'F', '0'});
  for (int i = 0; i < 4; ++i)
    evp.push_back(uint8_t(uint32_t(pb.size()) >> (24 - 8 * i)));
  evp.insert(evp.end(), pb.begin(), pb.end());
  evp.insert(evp.end(), rest.begin(), rest.end());
  return true;
}

// ---- WWE 2K15 / 2K16 / 2K17 (after Kaiko's wwe13_entrance.py, docs/OTHER_GAMES_ENTRANCES.md: 2K15
// pac\evt\Entrance00-10.pac, groups EVP2 / EVZ; 2K16 / 2K17 one pac per scene, pac\evt\NNNNN.pac (victories 06NNN,
// variants 1xNNN), EPAC with 4-character names or 2K17's HSPC with the tracks in an SHDC; their game event scripts in
// pac\gimmick\gmevNNNN.pac, effects in pac\particle\pce6NNNN.pac, props in pac\prop\NNNN.pac.)
namespace detail {

inline uint32_t Be32(const Bytes &b, size_t o) {
  return o + 4 <= b.size() ? uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3] : 0u;
}

inline bool OpenPac(const disc::GameDisc &g, const std::string &f, svrfmt::Archive &a) {
  Bytes b;
  if (!g.Read(f, b))
    return false;
  if (svrfmt::IsXcompress(b)) {
    Bytes o;
    if (!svrfmt::XcompressDecode(b, o))
      return false;
    b.swap(o);
  }
  return svrfmt::ArchiveOpen(b, a, nullptr);
}

// An entry's data, as a track bank: a PACH as is, an SHDC (2K17) made a PACH of the same leaves.
inline Bytes AsPach(svrfmt::ArcNode &k) {
  Bytes u = svrfmt::Unpack(svrfmt::ArchiveData(k));
  if (svrfmt::IsPach(u))
    return u;
  if (u.size() < 4 || memcmp(u.data(), "SHDC", 4) || !svrfmt::ArchiveExpand(k))
    return {};
  std::vector<svrfmt::PachEntry> leaves;
  for (auto &c : k.kids)
    leaves.push_back({c.id, svrfmt::Unpack(svrfmt::ArchiveData(c))});
  return svrfmt::PachWrite(leaves);
}

}  // namespace detail

// 2K15-2K17 scripts' 788-byte object slots as WWE '12's 212 (words 0-50 and 195-196: 2K14's slot; the rest, longer
// rope / turnbuckle key lists, dropped: Kaiko's evp_788_to_212). The script is written again (header, objects, slots,
// POF0; its tail left out: AddTail12 writes WWE '12's). False when its slots aren't 788 bytes (left as it is).
inline bool Evp788To212(Bytes &evp) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  if (evp.size() < 0x50 || memcmp(evp.data(), "0FOP", 4))
    return false;
  const uint32_t n = Be32(evp, 0x40) & 0xFFFF, t = Be32(evp, 0x48) + 8, end = Be32(evp, 4) + 8;
  if (!n || t + 32 * size_t(n) > evp.size() || end > evp.size())
    return false;
  // the slot size: from one object's slots to the next one's
  int slot = 0;
  for (uint32_t i = 0; i < n && !slot; ++i) {
    const uint32_t ns = Be32(evp, t + 32 * i + 24) >> 16, bp = Be32(evp, t + 32 * i + 28) + 8;
    uint32_t next = end;
    for (uint32_t j = 0; j < n; ++j) {
      const uint32_t b = Be32(evp, t + 32 * j + 28) + 8;
      if (b > bp && b < next)
        next = b;
    }
    if (ns && next > bp && (next - bp) % ns == 0 && (next - bp) / ns <= 1000)
      slot = int((next - bp) / ns);
  }
  if (slot != 788)
    return false;
  Bytes out(0x4C + 32 * size_t(n), 0);
  std::copy(evp.begin() + 0x10, evp.begin() + 0x4C, out.begin() + 0x10);
  Put32(out, 0x14, 0x18), Put32(out, 0x18, 0), Put32(out, 0x1C, 0), Put32(out, 0x48, 0x44);
  std::vector<uint32_t> pof = {0x14 - 8, 0x1C - 8, 0x48 - 8};
  Bytes slots;
  // (a script whose superstar has fewer than 6 slots, 2K15's one-slot one-takes: every object padded to 6, the new
  // ones off, for IntroToStage12 to move slot 0 to slot 5)
  const uint32_t pad = (Be32(evp, t + 24) >> 16) < 6 ? 6 : 0;
  for (uint32_t i = 0; i < n; ++i) {
    const size_t q = t + 32 * size_t(i), o = 0x4C + 32 * size_t(i);
    std::copy(evp.begin() + long(q), evp.begin() + long(q + 32), out.begin() + long(o));
    const uint32_t ns = Be32(evp, q + 24) >> 16, bp = Be32(evp, q + 28) + 8;
    Put32(out, o + 28, uint32_t(0x4C + 32 * size_t(n) + slots.size() - 8));
    pof.push_back(uint32_t(o + 28 - 8));
    for (uint32_t k = 0; k < ns; ++k) {
      const size_t s = bp + 788 * size_t(k);
      if (s + 788 > evp.size())
        return false;
      slots.insert(slots.end(), evp.begin() + long(s), evp.begin() + long(s + 51 * 4));
      slots.insert(slots.end(), evp.begin() + long(s + 195 * 4), evp.begin() + long(s + 197 * 4));
    }
    if (ns && ns < pad) {
      // (each a copy of slot 0, off: the people's spots kept, the game places the announcer from slot 5's; empty ones
      // put him under the mat, 2K15 Bray Wyatt, 2026-11-02)
      for (uint32_t k = ns; k < pad; ++k) {
        Bytes s(evp.begin() + long(bp), evp.begin() + long(bp + 51 * 4));
        s.insert(s.end(), evp.begin() + long(bp + 195 * 4), evp.begin() + long(bp + 197 * 4));
        Put32(s, 0, k << 16), Put32(s, 8, k);
        slots.insert(slots.end(), s.begin(), s.end());
      }
      Put32(out, o + 24, (pad << 16) | (Be32(out, o + 24) & 0xFFFF));
    }
  }
  out.insert(out.end(), slots.begin(), slots.end());
  out.resize(out.size() + (16 - (out.size() - 8) % 16) % 16, 0);
  const uint32_t size = uint32_t(out.size() - 8);
  memcpy(out.data(), "0FOP", 4);
  Put32(out, 4, size);
  out[8] = 'E', out[9] = 'V', out[10] = 0, out[11] = 0;
  Put32(out, 0xC, size);
  std::sort(pof.begin(), pof.end());
  const Bytes pb = yanm::ik::detail::PofWrite(pof);
  out.insert(out.end(), {'P', 'O', 'F', '0'});
  for (int i = 0; i < 4; ++i)
    out.push_back(uint8_t(uint32_t(pb.size()) >> (24 - 8 * i)));
  out.insert(out.end(), pb.begin(), pb.end());
  // (what follows the source's POF0, if anything)
  if (end + 8 <= evp.size() && !memcmp(&evp[end], "POF0", 4)) {
    const size_t after = end + 8 + Be32(evp, end + 4);
    if (after < evp.size())
      out.insert(out.end(), evp.begin() + long(after), evp.end());
  }
  evp.swap(out);
  return true;
}

// 2K16 / 2K17 track banks (PACH of motion records) for WWE '12: YANM version 5 chunks marked 4 (read the same,
// Kaiko), mode-4 chunks (boned props) made empty (mode 0, no track; the block table code below is for taking them out) (header +0x0C first block, +0x48 block
// count, table at 0x70: 0x28 bytes each, +0x24 the block's offset from the first). Returns how many were changed.
inline int Tracks12(Bytes &evz) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  std::vector<svrfmt::PachEntry> leaves;
  if (!svrfmt::PachRead(evz, leaves))
    return 0;
  int changed = 0;
  for (auto &e : leaves) {
    Bytes l = svrfmt::Unpack(e.data);
    if (l.size() < 0x70)
      continue;
    const uint32_t first = Be32(l, 0x0C), count = Be32(l, 0x48);
    std::vector<Bytes> keep;
    bool touched = false;
    for (uint32_t i = 0; i < count && 0x70 + 0x28 * size_t(i + 1) <= l.size(); ++i) {
      const size_t ent = 0x70 + 0x28 * size_t(i), y = size_t(first) + Be32(l, ent + 0x24);
      if (y + 10 <= l.size() && !memcmp(&l[y], "YANM", 4)) {
        if (l[y + 8] == 5)
          l[y + 8] = 4, touched = true;
        if (l[y + 9] == 4) {  // (kept, made an empty chunk: mode 0, no track; taken out, a prop left with no block
          l[y + 9] = 0;        //  crashed the game, 2K16 Kevin Owens / 2K17 AJ Styles, 2026-11-02)
          l[y + 10] = l[y + 11] = 0;
          touched = true;
        }
      }
      keep.push_back(Bytes(l.begin() + long(ent), l.begin() + long(ent + 0x28)));
    }
    if (keep.size() != count && count) {
      for (uint32_t i = 0; i < count; ++i) {
        const size_t ent = 0x70 + 0x28 * size_t(i);
        if (i < keep.size())
          std::copy(keep[i].begin(), keep[i].end(), l.begin() + long(ent));
        else
          std::fill(l.begin() + long(ent), l.begin() + long(ent + 0x28), uint8_t(0));
      }
      Put32(l, 0x48, uint32_t(keep.size()));
    }
    if (touched) {
      e.data = std::move(l);
      ++changed;
    }
  }
  if (changed)
    evz = svrfmt::PachWrite(leaves);
  return changed;
}

// 2K16 / 2K17's ring announcer microphone (prop 159, object 9, no parent) as WWE '12 / 2K15's: prop 2038 held by the
// announcer (object 7, prop 5009 with a skeleton): each slot's word 52 = his index << 16 (9999 << 16: none). Returns
// whether it was there.
inline bool Mic12(Bytes &evp) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  if (evp.size() < 0x50)
    return false;
  const uint32_t n = Be32(evp, 0x40) & 0xFFFF, t = Be32(evp, 0x48) + 8;
  int mic = -1, announcer = -1;
  for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= evp.size(); ++i) {
    const uint32_t model = Be32(evp, t + 32 * size_t(i) + 4), type = Be32(evp, t + 32 * size_t(i) + 8);
    if (type == 0x100 && model == 159 && mic < 0)
      mic = int(i);
    if (type == 0x100 && model == 5009 && announcer < 0)
      announcer = int(i);
  }
  if (mic < 0 || announcer < 0)
    return false;
  const size_t q = t + 32 * size_t(mic);
  Put32(evp, q + 4, 2038);
  const uint32_t ns = Be32(evp, q + 24) >> 16, bp = Be32(evp, q + 28) + 8;
  for (uint32_t s = 0; s < ns && bp + 212 * size_t(s + 1) <= evp.size(); ++s)
    Put32(evp, bp + 212 * size_t(s) + 208, uint32_t(announcer) << 16);
  return true;
}

// A script whose superstar (object 0) is in slot 0 alone: WWE '12 plays slot 0 as the hidden intro (Kaiko's
// entrance_ring.py: segments at slots 0, 5, 10, 15, 20), with the music only, no crowd and no ring announcer (2K15
// Rusev 475, Sami Zayn 478: their whole entrance in slot 0). Every object in slot 0 but the lights (type +12 =
// 0x10000) moved to slot 5 (its flags and words 3-52), slot 0 off, and its blocks "0000xxxx" named "0005xxxx": with
// it, Rusev's 2K15 entrance played with the crowd and the announcer (2026-11-02). Its script needs 6 slots or more
// (Evp788To212 pads 2K15's one-slot ones). Returns how many scripts.
inline int IntroToStage12(std::vector<Part> &parts) {
  using detail::Be32;
  int changed = 0;
  for (auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    auto &d = evp.data;
    const uint32_t n = Be32(d, 0x40) & 0xFFFF, t = Be32(d, 0x48) + 8;
    if (!n || t + 32 * size_t(n) > d.size())
      continue;
    // (one with its video full screen first, 2K15 Bray Wyatt's: kept in slot 0, the video over it as Drew McIntyre's)
    if (FullScreenOf(d))
      continue;
    // (object 0: shown in slot 0, in no other one, 6 slots or more)
    const uint32_t ns0 = Be32(d, t + 24) >> 16, bp0 = Be32(d, t + 28) + 8;
    if (ns0 < 6 || bp0 + 212 * size_t(ns0) > d.size() || !(d[bp0 + 2] & 1))
      continue;
    bool later = false;
    for (uint32_t k = 1; k < ns0; ++k)
      later = later || (d[bp0 + 212 * size_t(k) + 2] & 1);
    if (later)
      continue;
    std::set<uint32_t> moved;
    for (uint32_t i = 0; i < n; ++i) {
      const size_t q = t + 32 * size_t(i);
      const uint32_t ns = Be32(d, q + 24) >> 16, bp = Be32(d, q + 28) + 8;
      if (Be32(d, q + 12) == 0x10000 || ns < 6 || bp + 212 * size_t(ns) > d.size() || !(d[bp + 2] & 1))
        continue;
      const size_t s0 = bp, s5 = bp + 212 * 5;
      d[s5 + 2] = d[s0 + 2], d[s5 + 3] = d[s0 + 3];
      std::copy(d.begin() + long(s0 + 12), d.begin() + long(s0 + 212), d.begin() + long(s5 + 12));
      d[s0 + 2] = 0;
      moved.insert(i);
    }
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || !svrfmt::PachRead(evz.data, leaves))
        continue;
      for (auto &e : leaves) {
        if (!moved.count(e.id))
          continue;
        Bytes l = svrfmt::Unpack(e.data);
        if (l.size() < 0x70)
          continue;
        for (uint32_t b = 0, nb = Be32(l, 0x48); b < nb && 0x70 + 0x28 * size_t(b + 1) <= l.size(); ++b)
          if (!memcmp(&l[0x70 + 0x28 * size_t(b) + 4], "0000", 4))
            memcpy(&l[0x70 + 0x28 * size_t(b) + 4], "0005", 4);
        e.data = std::move(l);
      }
      evz.data = svrfmt::PachWrite(leaves);
    }
    ++changed;
  }
  return changed;
}

// The cameras (objects of type +8 = 0x10000): WWE '12's have two blocks a segment, "SSSS0000" and "SSSS0001", and play
// the second (Kaiko's entrance_ring.py: "y1 is the one played"); 2K15's one-slot scripts have the first alone (Bray
// Wyatt 398: the camera stayed on the stage, the superstar never seen, 2026-11-02). A block alone gets its twin, the
// same bytes named "...0001". Returns how many records.
inline int CameraTwins12(std::vector<Part> &parts) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  int changed = 0;
  for (const auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    std::set<uint32_t> cameras;
    const uint32_t n = Be32(evp.data, 0x40) & 0xFFFF, t = Be32(evp.data, 0x48) + 8;
    for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= evp.data.size(); ++i)
      if (Be32(evp.data, t + 32 * size_t(i) + 8) == 0x10000)
        cameras.insert(i);
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || cameras.empty() || !svrfmt::PachRead(evz.data, leaves))
        continue;
      bool any = false;
      for (auto &e : leaves) {
        if (!cameras.count(e.id))
          continue;
        const Bytes l = svrfmt::Unpack(e.data);
        if (l.size() < 0x70)
          continue;
        const uint32_t first = Be32(l, 0x0C), count = Be32(l, 0x48);
        std::vector<std::string> names;
        for (uint32_t b = 0; b < count && 0x70 + 0x28 * size_t(b + 1) <= l.size(); ++b)
          names.emplace_back(reinterpret_cast<const char *>(&l[0x70 + 0x28 * size_t(b) + 4]), 8);
        // the blocks again, each "....0000" with no "....0001" followed by its twin
        std::vector<std::pair<Bytes, Bytes>> blocks;  // (table entry, bytes)
        bool twins = false;
        for (uint32_t b = 0; b < names.size(); ++b) {
          const size_t ent = 0x70 + 0x28 * size_t(b), y = first + Be32(l, ent + 0x24);
          const size_t end = std::min(l.size(), y + 32 * size_t(Be32(l, ent) & 0xFFFFFF));
          if (y >= end)
            continue;
          Bytes entry(l.begin() + long(ent), l.begin() + long(ent + 0x28)), data(l.begin() + long(y), l.begin() + long(end));
          data.resize((data.size() + 31) / 32 * 32, 0);
          blocks.push_back({entry, data});
          const std::string &nm = names[b];
          if (nm.compare(4, 4, "0000") == 0 &&
              std::find(names.begin(), names.end(), nm.substr(0, 4) + "0001") == names.end()) {
            memcpy(&entry[4 + 4], "0001", 4);
            blocks.push_back({entry, data});
            twins = true;
          }
        }
        if (!twins)
          continue;
        const uint32_t k = uint32_t(blocks.size()), nf = (0x70 + 0x28 * k + 31) / 32 * 32;
        Bytes out(l.begin(), l.begin() + 0x70);
        out.resize(nf, 0);
        uint32_t off = 0;
        for (uint32_t b = 0; b < k; ++b) {
          Put32(blocks[b].first, 0x24, off);
          std::copy(blocks[b].first.begin(), blocks[b].first.end(), out.begin() + long(0x70 + 0x28 * size_t(b)));
          off += uint32_t(blocks[b].second.size());
        }
        for (const auto &b : blocks)
          out.insert(out.end(), b.second.begin(), b.second.end());
        Put32(out, 0, 0x50 + 0x28 * k), Put32(out, 4, off), Put32(out, 0x0C, nf), Put32(out, 0x48, k);
        e.data = std::move(out);
        any = true;
        ++changed;
      }
      if (any)
        evz.data = svrfmt::PachWrite(leaves);
    }
  }
  return changed;
}

// A script or track bank of any of these games made WWE '12's: slots, tail (base numbers), track names, IK legs.
inline void To12(Part &p) {
  if (p.kind == "EVP") {
    const uint32_t fullscreen = FullScreenOf(p.data);  // (read before Evp788To212, which leaves the source's tail out)
    if (Evp788To212(p.data))
      Mic12(p.data);
    if (p.number < 1000)
      AddTail12(p.data, p.number, fullscreen);
    else if (p.number >= 6000 && p.number < 7000)
      AddVictoryTail12(p.data, p.number);
  } else if (p.kind == "EVZ") {
    Tracks12(p.data);
    NameTracks12(p.data);
    yanm::ik::BakeEntranceTracks(p.data);
  }
}

// Every object of the script gets a motion record in the track bank: WWE '12's (and 2K15's) banks have one per
// object, an empty one (96 bytes, no block) for those that don't move; 2K16's have only the moving ones, and the game
// crashed looking for the others (2K16 Kevin Owens, read of 0x9C in sub_824DE430, 2026-11-02).
inline int FillTracks(std::vector<Part> &parts) {
  static const uint8_t kEmpty[96] = {
      0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x60,
      0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x85, 0x00, 0x00, 'r',  'o',  'o',  't',  0x00, 0x00, 0x00, 0x00, 0x83, 0x47, 0x83, 0x89,
      0x81, 0x5B, 0x00, 0x00, '%',  's',  0x00, 0x00, 'o',  'p',  'e',  'n',  ':',  '%',  's',  '\n',
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  int added = 0;
  for (const auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    const uint32_t n = detail::Be32(evp.data, 0x40) & 0xFFFF;
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || !svrfmt::PachRead(evz.data, leaves))
        continue;
      bool changed = false;
      for (uint32_t i = 0; i < n; ++i)
        if (std::none_of(leaves.begin(), leaves.end(), [&](const auto &e) { return e.id == i; })) {
          leaves.push_back({i, Bytes(kEmpty, kEmpty + sizeof(kEmpty))});
          changed = true;
          ++added;
        }
      if (changed) {
        std::sort(leaves.begin(), leaves.end(), [](const auto &x, const auto &y) { return x.id < y.id; });
        evz.data = svrfmt::PachWrite(leaves);
      }
    }
  }
  return added;
}

// A 2K16 / 2K17 scene pac (pac\evt\NNNNN.pac): its script and track bank as parts numbered `number`.
inline void ScenePac(const disc::GameDisc &g, int number, std::vector<Part> &out) {
  char f[32];
  snprintf(f, sizeof(f), "pac/evt/%05d.pac", number);
  svrfmt::Archive a;
  if (!detail::OpenPac(g, f, a))
    return;
  for (auto &k : a.root.kids) {
    const Bytes u = svrfmt::Unpack(svrfmt::ArchiveData(k));
    if (u.size() >= 4 && !memcmp(u.data(), "0FOP", 4)) {
      out.push_back({number, "EVP", u});
    } else {
      Bytes z = detail::AsPach(k);
      if (!z.empty())
        out.push_back({number, "EVZ", std::move(z)});
    }
  }
  // Its lights: the global object's tracks are in pac\evt\light\elNNNNN.pac (EVL, a PACH: 2K16 Kevin Owens' 458 has
  // object 11's there, the EVZ hasn't it; WWE '12 keeps them in the EVZ and crashed without them, 2026-11-02): put in.
  snprintf(f, sizeof(f), "pac/evt/light/el%05d.pac", number);
  svrfmt::Archive l;
  if (!detail::OpenPac(g, f, l))
    return;
  for (auto &p : out) {
    if (p.kind != "EVZ" || p.number != number)
      continue;
    std::vector<svrfmt::PachEntry> leaves, more;
    if (!svrfmt::PachRead(p.data, leaves))
      continue;
    for (auto &k : l.root.kids) {
      const Bytes z = detail::AsPach(k);
      if (!z.empty())
        svrfmt::PachRead(z, more);
    }
    bool added = false;
    for (auto &m : more)
      if (std::none_of(leaves.begin(), leaves.end(), [&](const auto &e) { return e.id == m.id; })) {
        leaves.push_back({m.id, svrfmt::Unpack(m.data)});
        added = true;
      }
    if (added) {
      std::sort(leaves.begin(), leaves.end(), [](const auto &x, const auto &y) { return x.id < y.id; });
      p.data = svrfmt::PachWrite(leaves);
    }
  }
}

// Whether an entrance's base script has fewer than WWE '12's 5 segments (21 slots: segments at 0, 5, 10, 15, 20; 0 the
// hidden intro, 20 the ring part, Kaiko's entrance_ring.py). WWE '12's superstars' all have 21; 2K15's 75 of 138
// don't: 18 have one slot, 35 six (segments 0 and 5, the superstar only in 0: Rusev 475, Sami Zayn 478), others 11
// or 16. WWE '12 played those with the music alone, no crowd and no ring announcer (2026-11-02): IntroToStage12 moves
// them out of the hidden intro (2K16's re-cuts of them aren't always the same entrance: Rusev's, the user).
inline bool OneTake(const std::vector<Part> &parts, int number) {
  for (const auto &p : parts)
    if (p.kind == "EVP" && p.number == number && p.data.size() >= 0x50) {
      const uint32_t n = detail::Be32(p.data, 0x40) & 0xFFFF, t = detail::Be32(p.data, 0x48) + 8;
      return n > 0 && t + 32 <= p.data.size() && (detail::Be32(p.data, t + 24) >> 16) < 21;
    }
  return false;
}

// 2K16 / 2K17: the entrance (a pac\evt\00NNN.pac) whose script's name (+0x22, "0105_AJ_Styles") is the superstar's
// (letters and digits compared, case ignored; a script named exactly so first, else one starting so), 0 if none.
// 2K17's profiles can't be read here (an HSPC chEtc): its AJ Styles is number 610 but enters with 105 (610 is a
// generic champion's entrance, 2026-11-02).
inline int EntranceByName(const disc::GameDisc &g, const std::string &superstar) {
  auto key = [](const std::string &s) {
    std::string k;
    for (unsigned char c : s)
      if (isalnum(c))
        k += char(tolower(c));
    return k;
  };
  const std::string want = key(superstar);
  if (want.empty())
    return 0;
  int starts = 0, close = 0;
  for (const auto &f : g.List("pac/evt")) {
    if (f.size() != 9 || f.compare(0, 2, "00") != 0 || _stricmp(f.c_str() + 5, ".pac") != 0)
      continue;
    const int n = atoi(f.c_str());
    svrfmt::Archive a;
    if (n <= 0 || n >= 1000 || !detail::OpenPac(g, "pac/evt/" + f, a))
      continue;
    for (auto &k : a.root.kids) {
      const Bytes u = svrfmt::Unpack(svrfmt::ArchiveData(k));
      if (u.size() < 0x40 || memcmp(u.data(), "0FOP", 4))
        continue;
      std::string name(reinterpret_cast<const char *>(&u[0x22]), 30);
      name = name.c_str();
      if (const size_t us = name.find('_'); us != std::string::npos)
        name = name.substr(us + 1);  // ("0105_")
      const std::string k2 = key(name);
      if (k2 == want)
        return n;
      if (!starts && k2.rfind(want, 0) == 0)
        starts = n;
      // (one letter more or less, from 6 letters: 2K17 named Goldberg's script "0361_Golberg", 2026-11-04)
      if (!close && want.size() >= 6 && k2.size() + 1 == want.size()) {
        size_t a = 0;
        while (a < k2.size() && k2[a] == want[a])
          ++a;
        if (k2.compare(a, std::string::npos, want, a + 1, std::string::npos) == 0)
          close = n;
      }
      if (!close && want.size() >= 6 && want.size() + 1 == k2.size()) {
        size_t a = 0;
        while (a < want.size() && k2[a] == want[a])
          ++a;
        if (want.compare(a, std::string::npos, k2, a + 1, std::string::npos) == 0)
          close = n;
      }
    }
  }
  return starts ? starts : close;
}

// A game's effects (pac\prtcls.pac PCE6/NNNN, a PACH) of entrance `number`, empty if none.
inline Bytes Pce6Of(const disc::GameDisc &g, int number) {
  svrfmt::Archive a;
  if (!detail::OpenPac(g, "pac/prtcls.pac", a))
    return {};
  for (auto &k : a.root.kids)
    if (k.group.rfind("PCE6", 0) == 0 && atoi(k.name.c_str()) == number)
      return svrfmt::Unpack(svrfmt::ArchiveData(k));
  return {};
}

// An entrance's parts numbered `to` (base number) instead of `from`: when WWE '12 has an entrance of that number already
// (2K16 Kevin Owens 458, 2K17 AJ Styles 610: WWE '12's own), the added one gets a free number. Its variants follow
// (1xNNN), the scripts' own number (+0x20) and their tail's (u16 at the tail).
inline void Renumber(std::vector<Part> &parts, int from, int to) {
  using yanm::ik::detail::Put16;
  for (auto &p : parts) {
    if (p.number % 1000 != from % 1000)
      continue;
    p.number = p.number / 1000 * 1000 + to % 1000;
    if (p.kind == "EVP" && p.data.size() >= 0x50) {
      Put16(p.data, 0x20, uint16_t(p.number));
      if (const uint32_t t = detail::Be32(p.data, 0x1C); t && 8 + size_t(t) + 2 <= p.data.size())
        Put16(p.data, 8 + t, uint16_t(p.number));
    }
  }
}

// The mod's file of a part (superstar/entrance/EVP_246.bin, GMEV_246.bin...): the game serves it as
// /EVP<group>/<number>, /GMEV/<number, 4 digits>...
inline std::string ModPath(const Part &p) {
  if (p.kind == "SOBJ")  // (its objects: served in evtobj.pac with the entrance or the victory scene)
    return "superstar/objects/SOBJ_" + std::to_string(p.number) + ".bin";
  return "superstar/entrance/" + p.kind + "_" + std::to_string(p.number) + ".bin";
}

// The WWE '13 entrance `number`'s parts (its own and its variants'), from the player's WWE '13 (w13).
inline bool Entrance(const disc::GameDisc &w13, int number, std::vector<Part> &out, std::string *why) {
  out.clear();
  // WWE '13, 2K14, 2K15: pac\evt\Entrance00..10.pac (and their DLC's)
  std::vector<std::string> files;
  for (int i = 0; i <= 10; ++i) {
    char f[32];
    snprintf(f, sizeof(f), "pac/evt/Entrance%02d.pac", i);
    files.push_back(f);
  }
  for (const auto &f : w13.List("pac/evt"))
    if (f.size() > 12 && _strnicmp(f.c_str(), "Entrance_dlc", 12) == 0)
      files.push_back("pac/evt/" + f);
  for (const auto &f : files) {
    svrfmt::Archive a;
    if (!detail::OpenPac(w13, f, a))
      continue;
    for (auto &k : a.root.kids) {
      const int n = atoi(k.name.c_str());
      if (n % 1000 != number % 1000 || (n != number && n / 1000 < 10))
        continue;
      if (k.group.rfind("EVP", 0) != 0 && k.group.rfind("EVZ", 0) != 0)
        continue;
      out.push_back({n, k.group.substr(0, 3), svrfmt::Unpack(svrfmt::ArchiveData(k))});
    }
  }
  // 2K16 / 2K17: one pac per scene, and its variants 1xNNN
  if (out.empty())
    for (int v : {number, 10000 + number % 1000, 11000 + number % 1000, 12000 + number % 1000, 13000 + number % 1000,
                  14000 + number % 1000})
      ScenePac(w13, v, out);
  for (auto &p : out)
    To12(p);
  FillTracks(out);
  // its game event script and its effects (2K16 / 2K17: pac\gimmick\gmevNNNN.pac, pac\particle\pce6NNNN.pac)
  if (!out.empty()) {
    char name[8];
    snprintf(name, sizeof(name), "%04d", number % 10000);
    const std::tuple<const char *, const char *, const char *> kinds[] = {{"pac/gm.pac", "pac/gimmick/gmev", "GMEV"},
                                                                          {"pac/prtcls.pac", "pac/particle/pce6", "PCE6"}};
    for (const auto &[file, own, group] : kinds) {
      bool found = false;
      for (const std::string &f : {std::string(file), std::string(own) + name + ".pac"}) {
        svrfmt::Archive a;
        if (found || !detail::OpenPac(w13, f, a))
          continue;
        for (auto &k : a.root.kids) {
          std::string g = k.group, nm = k.name;
          while (!g.empty() && (g.back() == ' ' || g.back() == '\0'))
            g.pop_back();
          while (!nm.empty() && (nm.back() == ' ' || nm.back() == '\0'))
            nm.pop_back();
          if (g == group && nm == name && !found) {
            out.push_back({number, group, svrfmt::Unpack(svrfmt::ArchiveData(k))});
            found = true;
          }
        }
      }
      // (no game event script of its own: WWE '12 then never showed the superstar; Cena's, generic, under its number:
      // 2K15 Sami Zayn's entrance 478 has none)
      if (!found && std::string(group) == "GMEV")
        for (const std::string &f : {std::string(file), std::string(own) + "0139.pac"}) {
          svrfmt::Archive a;
          if (found || !detail::OpenPac(w13, f, a))
            continue;
          for (auto &k : a.root.kids)
            if (!found && k.group.rfind("GMEV", 0) == 0 && atoi(k.name.c_str()) == 139) {
              out.push_back({number, group, svrfmt::Unpack(svrfmt::ArchiveData(k))});
              found = true;
            }
        }
    }
  }
  IntroToStage12(out);
  CameraTwins12(out);
  if (out.empty() && why)
    *why = "no such entrance in its game";
  return !out.empty();
}

// The entrance / victory objects (props: Cena's chain 2718, Kane's mask 2713...) WWE '12 hasn't: the scripts' object
// tables (EVP: u16 count at +0x42, table at +0x48 + 8, 32-byte objects, model at +4) name models; those under 10000
// are pac\evt\evtobj.pac's SOBJ/<model> (PACH {0 the JBOY model, 10 its pictures}; WWE '13's add a 48-byte child
// 200), the same format in WWE '12, '13 and 2K14. Those of `parts` that the player's WWE '12 (w12) has no SOBJ of,
// taken from the game `src`'s evtobj.pac (then its DLC's evtobj_dlcNN.pac), as parts "SOBJ" numbered by model.
inline std::vector<Part> Objects(const disc::GameDisc &src, const disc::GameDisc &w12, const std::vector<Part> &parts) {
  auto be = [](const Bytes &b, size_t o) {
    return o + 4 <= b.size() ? uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3] : 0u;
  };
  std::set<uint32_t> want;
  for (const auto &p : parts)
    if (p.kind == "EVP" && p.data.size() >= 0x50 && !memcmp(p.data.data(), "0FOP", 4)) {
      const uint32_t n = be(p.data, 0x40) & 0xFFFF, t = be(p.data, 0x48) + 8;
      for (uint32_t i = 0; i < n; ++i)
        if (const uint32_t m = be(p.data, t + 32 * size_t(i) + 4); m >= 1000 && m < 10000)
          want.insert(m);
    }
  // (2755: WWE 2K15's ring floor, a prop of 55 of its 138 entrances, its one-takes; WWE '12 has its own ring, and the
  // added one stood as a grey slab through it in Kaiko's SvR 2011 port, 2.3.0. Left out here, HideMissing hides it.)
  want.erase(2755);
  auto open = [](const disc::GameDisc &g, const std::string &f, svrfmt::Archive &a) {
    Bytes b;
    if (!g.Read(f, b))
      return false;
    if (svrfmt::IsXcompress(b)) {
      Bytes o;
      if (!svrfmt::XcompressDecode(b, o))
        return false;
      b.swap(o);
    }
    return svrfmt::ArchiveOpen(b, a, nullptr);
  };
  auto trimmed = [](std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\0'))
      s.pop_back();
    return s;
  };
  std::vector<Part> out;
  svrfmt::Archive a12;
  if (want.empty() || !open(w12, "pac/evt/evtobj.pac", a12))
    return out;
  for (const auto &k : a12.root.kids)
    if (k.group.rfind("SOBJ", 0) == 0)
      want.erase(uint32_t(atoi(trimmed(k.name).c_str())));
  std::vector<std::string> files = {"pac/evt/evtobj.pac", "pac/evt/_EvtObj.pac"};  // (the second: SvR 2008-2010's)
  for (const auto &f : src.List("pac/evt"))
    if (f.rfind("evtobj_dlc", 0) == 0)
      files.push_back("pac/evt/" + f);
  for (uint32_t m : want) {  // (2K16 / 2K17: one pac per prop, pac\prop\NNNN.pac; its SOBJ only, not BOBJ)
    char f[32];
    snprintf(f, sizeof(f), "pac/prop/%04u.pac", m);
    files.push_back(f);
  }
  for (const auto &f : files) {
    svrfmt::Archive a;
    if (want.empty() || !open(src, f, a))
      continue;
    for (auto &k : a.root.kids) {
      const uint32_t m = uint32_t(atoi(trimmed(k.name).c_str()));
      if (k.group.rfind("SOBJ", 0) == 0 && want.count(m)) {
        out.push_back({int(m), "SOBJ", svrfmt::Unpack(svrfmt::ArchiveData(k))});
        want.erase(m);
      }
    }
  }
  return out;
}

namespace detail {

// A 2K16 / 2K17 hand microphone as WWE '12 holds it (tuned in the game with the user, 2026-11-15, Enzo and Cass's
// entrance on Heath Slater and Justin Gabriel, Create an Entrance's preview; ten tries). Ported as it was, it was held
// head down and off the hand: WWE '12 reads its tracks as 2K17 doesn't. What made it right:
//  - the model turned half a turn about its y (x, z negated) and slid 3 cm along its length (x) - TurnMic;
//  - its "base" track's rotation keys (0x0004, a half turn about x in 2K17) without that half turn: R * Rx(pi);
//  - its "root" track's offset in the hand (0x0100) WWE '12's: (10.0, 1.09, -4.8) for the hand that holds it as
//    Enzo does (root rotation's R[2][2] < 0), (8.3, 1.09, -0.4) for the other (Cass); the root rotation kept - MicTracks.
inline void TurnMic(Bytes &m) {
  auto f = [&](size_t o) {
    float v;
    uint32_t u = Be32(m, o);
    memcpy(&v, &u, 4);
    return v;
  };
  auto put = [&](size_t o, float v) {
    uint32_t u;
    memcpy(&u, &v, 4);
    for (int k = 0; k < 4; ++k)
      m[o + size_t(k)] = uint8_t(u >> (24 - 8 * k));
  };
  auto turn = [&](size_t o, bool slide) {  // x, z negated (+ the slide)
    if (o + 12 > m.size())
      return;
    put(o, -f(o) + (slide ? 3.0f : 0.0f));
    put(o + 8, -f(o + 8));
  };
  constexpr size_t kPof = 8, kMesh = 184;
  const size_t table = kPof + Be32(m, 0x1C);
  for (uint32_t i = 0; i < Be32(m, 0x18); ++i) {
    const size_t rec = table + kMesh * i;
    if (rec + kMesh > m.size())
      break;
    const uint32_t count = Be32(m, rec);
    const size_t arrays = kPof + Be32(m, rec + 0x68), vtx = kPof + Be32(m, arrays);
    for (uint32_t v = 0; v < count && vtx + 28 * size_t(v + 1) <= m.size(); ++v) {
      turn(vtx + 28 * size_t(v), true);        // position
      turn(vtx + 28 * size_t(v) + 12, false);  // normal
    }
    turn(rec + 0xA8, true);  // its sphere
  }
  const size_t nodes = kPof + Be32(m, 0x28);
  for (uint32_t j = 0; j < Be32(m, 0x20); ++j)
    turn(nodes + 80 * size_t(j) + 64, true);
}

// The microphone's track records (objects `objects` of a track bank `evz`), see above.
inline void MicTracks(Bytes &evz, const std::set<uint32_t> &objects) {
  using yanm::ik::detail::Put32;
  constexpr uint32_t kBase = 0x0C5879E5, kRoot = 0x0E5BF7F4;  // ("base", "root")
  constexpr float kPi = 3.14159265f, kS16 = 3.14159265f / 32768;
  auto Be16 = [](const Bytes &d, size_t o) { return uint16_t(d[o] << 8 | d[o + 1]); };
  auto S16 = [&](const Bytes &d, size_t o) { return int16_t(Be16(d, o)); };
  auto Put16 = [](Bytes &d, size_t o, int v) { d[o] = uint8_t(uint16_t(v) >> 8), d[o + 1] = uint8_t(v); };
  auto PutF = [&](Bytes &d, size_t o, float v) {
    uint32_t u;
    memcpy(&u, &v, 4);
    Put32(d, o, u);
  };
  using M = std::array<float, 9>;
  auto mul = [](const M &a, const M &b) {
    M r{};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        for (int k = 0; k < 3; ++k)
          r[size_t(3 * i + j)] += a[size_t(3 * i + k)] * b[size_t(3 * k + j)];
    return r;
  };
  auto euler = [&](float x, float y, float z) {  // R = Rz Ry Rx
    const M rx{1, 0, 0, 0, std::cos(x), -std::sin(x), 0, std::sin(x), std::cos(x)};
    const M ry{std::cos(y), 0, std::sin(y), 0, 1, 0, -std::sin(y), 0, std::cos(y)};
    const M rz{std::cos(z), -std::sin(z), 0, std::sin(z), std::cos(z), 0, 0, 0, 1};
    return mul(mul(rz, ry), rx);
  };
  auto q16 = [&](float a) { return std::clamp(int(std::lround(a / kS16)), -32768, 32767); };
  std::vector<svrfmt::PachEntry> leaves;
  if (!svrfmt::PachRead(evz, leaves))
    return;
  bool any = false;
  for (auto &e : leaves) {
    if (!objects.count(e.id))
      continue;
    Bytes l = svrfmt::Unpack(e.data);
    if (l.size() < 0x70)
      continue;
    const uint32_t first = Be32(l, 0x0C), count = Be32(l, 0x48);
    for (uint32_t b = 0; b < count && 0x70 + 0x28 * size_t(b + 1) <= l.size(); ++b) {
      const size_t y = size_t(first) + Be32(l, 0x70 + 0x28 * size_t(b) + 0x24), base = y + 8;
      if (base + 8 > l.size() || memcmp(&l[y], "YANM", 4) || l[base + 1] != 0)
        continue;
      const uint16_t cnt = Be16(l, base + 2);
      size_t o = base + Be32(l, base + 4);
      for (uint16_t k = 0; k < cnt && o + 8 <= l.size(); ++k) {
        const uint16_t F = Be16(l, o), sz = Be16(l, o + 2);
        const uint32_t h = Be32(l, o + 4);
        size_t rot = 0, pos = 0;  // (the streams' descriptors)
        for (const auto &p : yanm::detail::Layout(F, nullptr)) {
          if (p.bit == 0x0004)
            rot = o + 8 + p.off;
          else if (p.bit == 0x0100)
            pos = o + 8 + p.off;
        }
        if ((h == kBase || h == kRoot) && rot) {
          const size_t at = base + Be32(l, rot);
          const uint32_t n = Be32(l, rot + 4);
          std::vector<std::pair<int, bool>> hand;  // (root: each key's frame, Enzo's hand)
          int t = 0;
          for (uint32_t i = 0; i < n && at + 20 * size_t(i + 1) <= l.size(); ++i) {
            const size_t q = at + 20 * size_t(i);
            t += S16(l, q);
            const M r = euler(S16(l, q + 2) * kS16, S16(l, q + 4) * kS16, S16(l, q + 6) * kS16);
            if (h == kRoot) {
              hand.push_back({t, r[8] < 0});
              continue;
            }
            const M rr = mul(r, M{1, 0, 0, 0, -1, 0, 0, 0, -1});  // * Rx(pi)
            const float ey = std::asin(std::clamp(-rr[6], -1.0f, 1.0f));
            Put16(l, q + 2, q16(std::atan2(rr[7], rr[8])));
            Put16(l, q + 4, q16(ey));
            Put16(l, q + 6, q16(std::atan2(rr[3], rr[0])));
          }
          if (h == kRoot && pos && pos + 24 <= l.size() && !hand.empty()) {
            // the offset: Enzo's hand's as the base, the other's as deltas of 1 mm
            const float a[3] = {10.0f, 1.09f, -4.8f}, c[3] = {8.3f, 1.09f, -0.4f};
            const size_t pat = base + Be32(l, pos);
            const uint32_t pn = Be32(l, pos + 4);
            PutF(l, pos + 8, 0.1f);
            for (int i = 0; i < 3; ++i)
              PutF(l, pos + 12 + 4 * size_t(i), a[i]);
            int acc[3] = {0, 0, 0}, pt = 0;
            for (uint32_t i = 0; i < pn && pat + 8 * size_t(i + 1) <= l.size(); ++i) {
              const size_t q = pat + 8 * size_t(i);
              pt += Be16(l, q + 6);
              bool enzo = hand.front().second;
              for (const auto &[ht, e2] : hand)
                if (ht <= pt)
                  enzo = e2;
              for (int c3 = 0; c3 < 3; ++c3) {
                const int want = enzo ? 0 : int(std::lround((c[c3] - a[c3]) / 0.1f));
                Put16(l, q + 2 * size_t(c3), want - acc[c3]);
                acc[c3] = want;
              }
            }
          }
          any = true;
        }
        if (!sz)
          break;
        o += sz;
      }
    }
    e.data = std::move(l);
  }
  if (any)
    evz = svrfmt::PachWrite(leaves);
}

}  // namespace detail

// 2K16 / 2K17's hand props numbered under 1000 (2K17 Enzo Amore's microphone 142, Enzo and Cass's 159: the user and
// Jay on Discord, 2026-11-15, "no microphone"): WWE '12 has no such numbers in evtobj.pac (its SOBJ are 2001-5020), so
// they were hidden. Each is pac\prop\NNNN.pac, an HSPC holding one SHDC with the same children as a SOBJ (0 the JBOY
// model, 10 its pictures, 200, 2000), "ZLIB"-packed: made a SOBJ (PACH of 0, 10 and 200 as BPE) numbered 9000 + NNN
// (free in WWE '12), and `parts`' scripts given that number. The microphones (142, 159) turned and placed in the hand
// as WWE '12 holds them (detail::TurnMic, detail::MicTracks: seen right in the game, 2026-11-15); other props under
// 1000 stay hidden (HideMissing), their placement isn't known.
inline std::vector<Part> Props2K(const disc::GameDisc &src, std::vector<Part> &parts) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  constexpr uint32_t kAt = 9000;
  std::set<uint32_t> want;
  for (const auto &p : parts)
    if (p.kind == "EVP" && p.data.size() >= 0x50) {
      const uint32_t n = Be32(p.data, 0x40) & 0xFFFF, t = Be32(p.data, 0x48) + 8;
      for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= p.data.size(); ++i)
        if (const uint32_t m = Be32(p.data, t + 32 * size_t(i) + 4); Be32(p.data, t + 32 * size_t(i) + 8) == 0x100 &&
                                                                      (m == 142 || m == 159))
          want.insert(m);
    }
  std::vector<Part> out;
  for (uint32_t m : want) {
    char f[32];
    snprintf(f, sizeof(f), "pac/prop/%04u.pac", m);
    Bytes b;
    if (!src.Read(f, b))
      continue;
    if (svrfmt::IsXcompress(b)) {
      Bytes o;
      if (!svrfmt::XcompressDecode(b, o))
        continue;
      b.swap(o);
    }
    svrfmt::Archive a;
    if (!svrfmt::ArchiveOpen(b, a, nullptr) || a.root.kind != svrfmt::ArcKind::Hspc || a.root.kids.size() != 1 ||
        !svrfmt::ArchiveExpand(a.root.kids[0]))
      continue;
    std::vector<svrfmt::PachEntry> leaves;
    bool model = false;
    for (const auto &k : a.root.kids[0].kids) {
      if (k.id != 0 && k.id != 10 && k.id != 200)
        continue;
      Bytes d = svrfmt::ArchiveData(k);
      if (d.empty())
        continue;
      if (k.id == 0 && svrfmt::IsJboy(d)) {
        model = true;
        detail::TurnMic(d);
      }
      leaves.push_back({k.id, svrfmt::BpeEncodeStored(d)});
    }
    if (!model)
      continue;
    out.push_back({int(kAt + m), "SOBJ", svrfmt::PachWrite(leaves)});
    for (auto &p : parts)
      if (p.kind == "EVP" && p.data.size() >= 0x50) {
        const uint32_t n = Be32(p.data, 0x40) & 0xFFFF, t = Be32(p.data, 0x48) + 8;
        std::set<uint32_t> objects;
        for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= p.data.size(); ++i)
          if (Be32(p.data, t + 32 * size_t(i) + 8) == 0x100 && Be32(p.data, t + 32 * size_t(i) + 4) == m) {
            Put32(p.data, t + 32 * size_t(i) + 4, kAt + m);
            objects.insert(i);
          }
        // (their track records: object i's is leaf i of the track bank of the same number)
        for (auto &z : parts)
          if (z.kind == "EVZ" && z.number == p.number && !objects.empty())
            detail::MicTracks(z.data, objects);
      }
  }
  return out;
}

// The props of `parts`' scripts that WWE '12 can't load (no SOBJ in its evtobj.pac, none brought by the mod: 2K17
// AJ Styles' 159, a 2K weapon "WOBJ", and the game crashed in his entrance, 2026-11-02): an existing prop (2001) in
// their place, every slot off (slot word 0, bits 8-15). Props: object type +8 = 0x100. Returns how many.
inline int HideMissing(std::vector<Part> &parts, const disc::GameDisc &w12, const std::vector<Part> &brought) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  std::set<uint32_t> have;
  svrfmt::Archive a;
  if (!detail::OpenPac(w12, "pac/evt/evtobj.pac", a))
    return 0;
  for (const auto &k : a.root.kids)
    if (k.group.rfind("SOBJ", 0) == 0)
      have.insert(uint32_t(atoi(k.name.c_str())));
  for (const auto &b : brought)
    have.insert(uint32_t(b.number));
  int hidden = 0;
  for (auto &p : parts) {
    if (p.kind != "EVP" || p.data.size() < 0x50)
      continue;
    const uint32_t n = Be32(p.data, 0x40) & 0xFFFF, t = Be32(p.data, 0x48) + 8;
    for (uint32_t i = 0; i < n; ++i) {
      const size_t q = t + 32 * size_t(i);
      const uint32_t model = Be32(p.data, q + 4);
      if (Be32(p.data, q + 8) != 0x100 || have.count(model) || model >= 10000)
        continue;
      Put32(p.data, q + 4, 2001);
      const uint32_t ns = Be32(p.data, q + 24) >> 16, bp = Be32(p.data, q + 28) + 8;
      for (uint32_t k = 0; k < ns && bp + 212 * size_t(k) + 4 <= p.data.size(); ++k)
        p.data[bp + 212 * size_t(k) + 2] = 0;
      ++hidden;
    }
  }
  return hidden;
}

// The props of WWE '12 superstar `number`'s entrance made for his entrance outfits `outfits` ("00013904",
// "00013924": a texture of the prop named with the last four digits of one, "13904Cap" John Cena's cap 2081, "0304hat"
// the Undertaker's hat 2071 / 3071) taken out of his script: its parts /EVP*/<number> and their segments 1x<number>
// (each a list of objects; a prop of type 0x100 becomes model 2001 with no slot shown, as HideMissing does for the
// props of ported entrances, seen working). An attire mod with a port carries them, so the port isn't dressed in them
// (his script is the same for all his attires: they lose them for all). Parts "EVP" numbered as the game's, unpacked.
// (2026-11-07: invisible copies of the props themselves, in evtobj.pac, froze the match's loading: the GPU waited.)
inline std::vector<Part> OutfitProps(const disc::GameDisc &w12, int number, const std::vector<std::string> &outfits) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  std::vector<Part> out;
  std::vector<std::string> codes;
  for (const auto &o : outfits)
    if (o.size() == 8)
      codes.push_back(o.substr(4));
  if (codes.empty())
    return out;
  // his script's parts and the props they show
  std::vector<Part> scripts;
  std::set<uint32_t> models;
  for (const auto &f : w12.List("pac/evt")) {
    if (_strnicmp(f.c_str(), "Nyujyo", 6) != 0)
      continue;
    svrfmt::Archive a;
    if (!detail::OpenPac(w12, "pac/evt/" + f, a))
      continue;
    for (auto &k : a.root.kids) {
      const int n = atoi(k.name.c_str());
      if (k.group.rfind("EVP", 0) != 0 || (n != number && !(n >= 10000 && n % 1000 == number)))
        continue;
      Part p{n, "EVP", svrfmt::Unpack(svrfmt::ArchiveData(k))};
      if (p.data.size() < 0x50)
        continue;
      const uint32_t c = Be32(p.data, 0x40) & 0xFFFF, t = Be32(p.data, 0x48) + 8;
      for (uint32_t i = 0; i < c && t + 32 * size_t(i + 1) <= p.data.size(); ++i)
        if (Be32(p.data, t + 32 * size_t(i) + 8) == 0x100)
          models.insert(Be32(p.data, t + 32 * size_t(i) + 4));
      scripts.push_back(std::move(p));
    }
  }
  // those made for his outfits
  std::set<uint32_t> hide;
  svrfmt::Archive objs;
  if (models.empty() || !detail::OpenPac(w12, "pac/evt/evtobj.pac", objs))
    return out;
  for (auto &k : objs.root.kids) {
    const uint32_t model = uint32_t(atoi(k.name.c_str()));
    std::vector<svrfmt::PachEntry> kids;
    if (k.group.rfind("SOBJ", 0) != 0 || !models.count(model) ||
        !svrfmt::PachRead(svrfmt::Unpack(svrfmt::ArchiveData(k)), kids))
      continue;
    for (auto &c : kids) {
      std::vector<svrfmt::BundleTexture> t;
      if (c.id == 10 && svrfmt::BundleRead(svrfmt::Unpack(c.data), t))
        for (const auto &x : t)
          for (const auto &code : codes)
            if (x.name.find(code) != std::string::npos)
              hide.insert(model);
    }
  }
  if (hide.empty())
    return out;
  for (auto &p : scripts) {
    const uint32_t c = Be32(p.data, 0x40) & 0xFFFF, t = Be32(p.data, 0x48) + 8;
    bool changed = false;
    for (uint32_t i = 0; i < c && t + 32 * size_t(i + 1) <= p.data.size(); ++i) {
      const size_t q = t + 32 * size_t(i);
      if (Be32(p.data, q + 8) != 0x100 || !hide.count(Be32(p.data, q + 4)))
        continue;
      Put32(p.data, q + 4, 2001);
      const uint32_t ns = Be32(p.data, q + 24) >> 16, bp = Be32(p.data, q + 28) + 8;
      for (uint32_t k = 0; k < ns && bp + 212 * size_t(k) + 4 <= p.data.size(); ++k)
        p.data[bp + 212 * size_t(k) + 2] = 0;
      changed = true;
    }
    if (changed)
      out.push_back(std::move(p));
  }
  return out;
}

// Object 5009 (a prop with a skeleton, type 0x100, track object 25007): WWE '12 and 2K15 only pose it (a 2-track chunk
// per block); 2K16 / 2K17 move every bone of their own skeleton (2K16 Kevin Owens, 2K17 AJ Styles, 2026-11-02). In their
// place, WWE '12's own record of it with the same blocks (from its entrances / victory scenes).
// Returns how many were replaced.
inline int Announcer12(std::vector<Part> &parts, const disc::GameDisc &w12) {
  using detail::Be32;
  constexpr uint32_t kAnnouncer = 5009;
  // a record's blocks (their names), and whether one of its chunks moves more than 2 tracks
  auto blocks = [](const Bytes &l, bool *moves) {
    std::string names;
    if (l.size() < 0x70)
      return names;
    const uint32_t first = Be32(l, 0x0C), count = Be32(l, 0x48);
    for (uint32_t i = 0; i < count && 0x70 + 0x28 * size_t(i + 1) <= l.size(); ++i) {
      const size_t ent = 0x70 + 0x28 * size_t(i), y = size_t(first) + Be32(l, ent + 0x24);
      names.append(reinterpret_cast<const char *>(&l[ent + 4]), 8);
      if (moves && y + 12 <= l.size() && !memcmp(&l[y], "YANM", 4) && ((l[y + 10] << 8) | l[y + 11]) > 2)
        *moves = true;
    }
    return names;
  };
  // the announcer's object index in a script, -1 if none
  auto index = [](const Bytes &evp) {
    if (evp.size() < 0x50)
      return -1;
    const uint32_t n = Be32(evp, 0x40) & 0xFFFF, t = Be32(evp, 0x48) + 8;
    for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= evp.size(); ++i)
      if (Be32(evp, t + 32 * size_t(i) + 4) == kAnnouncer)
        return int(i);
    return -1;
  };
  std::vector<std::pair<std::string, Bytes>> own;  // WWE '12's records of him, by blocks (read once, when needed)
  bool read = false;
  auto load = [&] {
    read = true;
    for (const char *f : {"Nyujyo0", "Nyujyo1", "Winning0", "Winning1"}) {
      svrfmt::Archive a;
      if (!detail::OpenPac(w12, std::string("pac/evt/") + f + ".pac", a))
        continue;
      for (auto &k : a.root.kids) {
        if (k.group.rfind("EVP", 0) != 0)
          continue;
        const int i = index(svrfmt::Unpack(svrfmt::ArchiveData(k)));
        if (i < 0)
          continue;
        for (auto &z : a.root.kids) {
          std::vector<svrfmt::PachEntry> leaves;
          if (z.group.rfind("EVZ", 0) != 0 || z.name != k.name ||
              !svrfmt::PachRead(svrfmt::Unpack(svrfmt::ArchiveData(z)), leaves))
            continue;
          for (auto &e : leaves)
            if (e.id == uint32_t(i)) {
              Bytes l = svrfmt::Unpack(e.data);
              const std::string b = blocks(l, nullptr);
              if (!b.empty() && std::none_of(own.begin(), own.end(), [&](const auto &o) { return o.first == b; }))
                own.push_back({b, std::move(l)});
            }
        }
      }
    }
  };
  int replaced = 0;
  for (const auto &evp : parts) {
    const int i = evp.kind == "EVP" ? index(evp.data) : -1;
    if (i < 0)
      continue;
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || !svrfmt::PachRead(evz.data, leaves))
        continue;
      bool changed = false;
      for (auto &e : leaves) {
        bool moves = false;
        const std::string b = e.id == uint32_t(i) ? blocks(svrfmt::Unpack(e.data), &moves) : std::string();
        if (!moves)
          continue;
        if (!read)
          load();
        for (const auto &o : own)
          if (o.first == b) {
            e.data = o.second;
            changed = true;
            ++replaced;
            break;
          }
      }
      if (changed)
        evz.data = svrfmt::PachWrite(leaves);
    }
  }
  return replaced;
}

// The superstars waiting in the ring (objects of type 1, models 1 and 2): WWE '12 and 2K15 place them with their root
// track (0c5879e5, its base the spot: -76 / -285); 2K16 / 2K17 move another node (5b391f2a / 5b391f26) at 0, which
// WWE '12 hasn't, and the one waiting stood at the origin under the mat (2K16 Kevin Owens / 2K17 AJ Styles,
// 2026-11-02). In each of their blocks, WWE '12's own chunk of the waiting superstar of the same model and rank (the
// k-th model-1 object takes WWE '12's k-th, from its entrances), and in their shown slots its spot (slot words 3-50:
// the track's base and the slot's spot go together; with 2K16's spot he still stood under the mat).
// The people around the ring (type 0x01000000, 2K16's ring announcer) have no spot in 2K16 / 2K17's slots (their game
// places them) and stood at the origin: not shown, as in WWE '12's entrances. Returns how many objects were changed.
inline int Waiting12(std::vector<Part> &parts, const disc::GameDisc &w12) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  constexpr uint32_t kRoot = 0x0C5879E5;
  // the waiting objects of a script: (index, model) in order
  auto waiting = [](const Bytes &evp) {
    std::vector<std::pair<uint32_t, uint32_t>> out;
    if (evp.size() < 0x50)
      return out;
    const uint32_t n = Be32(evp, 0x40) & 0xFFFF, t = Be32(evp, 0x48) + 8;
    for (uint32_t i = 0; i < n && t + 32 * size_t(i + 1) <= evp.size(); ++i) {
      const uint32_t model = Be32(evp, t + 32 * size_t(i) + 4);
      if (Be32(evp, t + 32 * size_t(i) + 8) == 1 && (model == 1 || model == 2))
        out.push_back({i, model});
    }
    return out;
  };
  // a record's block: its YANM and what follows it (its event tags, read by sub_8246E1D0: left at 0, the game crashed
  // on them, 2026-11-02), NN x 32 bytes (NN the low 24 bits of the block's entry), empty if none
  auto chunk = [](const Bytes &l, uint32_t block) {
    if (l.size() < 0x70 || block >= Be32(l, 0x48))
      return Bytes();
    const size_t ent = 0x70 + 0x28 * size_t(block), y = size_t(Be32(l, 0x0C)) + Be32(l, ent + 0x24);
    const size_t end = std::min(l.size(), y + 32 * size_t(Be32(l, ent) & 0xFFFFFF));
    if (y + 8 > l.size() || memcmp(&l[y], "YANM", 4) || y + Be32(l, y + 4) > end)
      return Bytes();
    return Bytes(l.begin() + long(y), l.begin() + long(end));
  };
  // the first shown slot of an object (its offset), 0 if none
  auto shown = [](const Bytes &evp, uint32_t i) {
    const size_t q = Be32(evp, 0x48) + 8 + 32 * size_t(i);
    const uint32_t ns = Be32(evp, q + 24) >> 16, bp = Be32(evp, q + 28) + 8;
    for (uint32_t k = 0; k < ns && bp + 212 * size_t(k + 1) <= evp.size(); ++k)
      if (evp[bp + 212 * size_t(k) + 2] & 1)
        return size_t(bp + 212 * size_t(k));
    return size_t(0);
  };
  // WWE '12's waiting chunks and spots (slot words 3-50), by model, in order (read once, when needed)
  struct Own {
    Bytes chunk, spot;
  };
  std::vector<Own> own[3];
  bool read = false;
  auto load = [&] {
    read = true;
    svrfmt::Archive a;
    if (!detail::OpenPac(w12, "pac/evt/Nyujyo0.pac", a))
      return;
    for (auto &k : a.root.kids) {
      if (k.group.rfind("EVP", 0) != 0)
        continue;
      const Bytes script = svrfmt::Unpack(svrfmt::ArchiveData(k));
      const auto objs = waiting(script);
      if (objs.empty())
        continue;
      for (auto &z : a.root.kids) {
        std::vector<svrfmt::PachEntry> leaves;
        if (z.group.rfind("EVZ", 0) != 0 || z.name != k.name ||
            !svrfmt::PachRead(svrfmt::Unpack(svrfmt::ArchiveData(z)), leaves))
          continue;
        for (const auto &[i, model] : objs)
          for (auto &e : leaves)
            if (e.id == i) {
              Bytes y = chunk(svrfmt::Unpack(e.data), 0);
              const size_t s = shown(script, i);
              if (y.size() >= 0x18 && Be32(y, 0x14) == kRoot && s)
                own[model].push_back({std::move(y), Bytes(script.begin() + long(s + 12), script.begin() + long(s + 204))});
            }
      }
      if (!own[1].empty() && !own[2].empty())
        return;
      own[1].clear(), own[2].clear();
    }
  };
  int rebuilt = 0;
  for (auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    // the people around the ring with no spot in any slot: not shown (object 0, the superstar, has none either: kept)
    const uint32_t n = Be32(evp.data, 0x40) & 0xFFFF, t = Be32(evp.data, 0x48) + 8;
    for (uint32_t i = 1; i < n && t + 32 * size_t(i + 1) <= evp.data.size(); ++i) {
      const size_t q = t + 32 * size_t(i);
      const uint32_t ns = Be32(evp.data, q + 24) >> 16, bp = Be32(evp.data, q + 28) + 8;
      if (Be32(evp.data, q + 8) != 0x01000000 || !shown(evp.data, i))
        continue;
      bool spot = false;
      for (uint32_t k = 0; k < ns && bp + 212 * size_t(k + 1) <= evp.data.size(); ++k)
        for (int w = 3; w <= 7; ++w)
          spot = spot || Be32(evp.data, bp + 212 * size_t(k) + 4 * size_t(w));
      if (spot)
        continue;
      for (uint32_t k = 0; k < ns && bp + 212 * size_t(k + 1) <= evp.data.size(); ++k)
        evp.data[bp + 212 * size_t(k) + 2] = 0;
      ++rebuilt;
    }
    const auto objs = waiting(evp.data);
    if (objs.empty())
      continue;
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || !svrfmt::PachRead(evz.data, leaves))
        continue;
      bool changed = false;
      size_t rank[3] = {};
      for (const auto &[i, model] : objs) {
        const size_t k = rank[model]++;
        for (auto &e : leaves) {
          if (e.id != i)
            continue;
          Bytes l = svrfmt::Unpack(e.data);
          const Bytes y0 = chunk(l, 0);
          if (y0.size() < 0x18 || Be32(y0, 0x14) == kRoot)
            continue;
          if (!read)
            load();
          if (own[model].empty())
            continue;
          const Bytes &with = own[model][k % own[model].size()].chunk;
          const Bytes &spot = own[model][k % own[model].size()].spot;
          {
            const size_t q = t + 32 * size_t(i);
            const uint32_t ns = Be32(evp.data, q + 24) >> 16, bp = Be32(evp.data, q + 28) + 8;
            for (uint32_t s = 0; s < ns && bp + 212 * size_t(s + 1) <= evp.data.size(); ++s)
              if (evp.data[bp + 212 * size_t(s) + 2] & 1)
                std::copy(spot.begin(), spot.end(), evp.data.begin() + long(bp + 212 * size_t(s) + 12));
          }
          // the record again: its header and block table, then the chunk once per block (each block NN x 32 bytes,
          // NN at the entry's +0 low byte, its offset from the first at +0x24; the size from the first at +4)
          const uint32_t first = Be32(l, 0x0C), count = Be32(l, 0x48);
          const uint32_t nn = uint32_t((with.size() + 31) / 32);
          Bytes out(l.begin(), l.begin() + long(first));
          for (uint32_t b = 0; b < count; ++b) {
            const size_t ent = 0x70 + 0x28 * size_t(b);
            out[ent + 3] = uint8_t(nn);
            Put32(out, ent + 0x24, b * nn * 32);
            Bytes block(size_t(nn) * 32, 0);
            std::copy(with.begin(), with.end(), block.begin());
            out.insert(out.end(), block.begin(), block.end());
          }
          Put32(out, 4, count * nn * 32);
          e.data = std::move(out);
          changed = true;
          ++rebuilt;
        }
      }
      if (changed)
        evz.data = svrfmt::PachWrite(leaves);
    }
  }
  return rebuilt;
}

// The people of a script (objects 1-8 of type 0x01000000: the places the game puts the ring announcer and the others
// at) have a spot in every slot in WWE '12 and 2K15 (words 4-7: x, y, z, turn); 2K16 / 2K17 have none (their game
// places them), and the announcer and the superstar waiting stood at the origin, under the mat (2K16 Kevin Owens, 2K17
// AJ Styles, right with these, 2026-11-02). Those with no spot take WWE '12's (its first entrance with them: each
// slot's flags and words 3-52, slot by slot). Returns how many objects.
inline int People12(std::vector<Part> &parts, const disc::GameDisc &w12) {
  using detail::Be32;
  auto people = [](const Bytes &evp, uint32_t i, size_t *bp, uint32_t *ns) {
    const uint32_t n = Be32(evp, 0x40) & 0xFFFF, t = Be32(evp, 0x48) + 8;
    const size_t q = t + 32 * size_t(i);
    if (i >= n || q + 32 > evp.size() || Be32(evp, q + 8) != 0x01000000)
      return false;
    *ns = Be32(evp, q + 24) >> 16, *bp = Be32(evp, q + 28) + 8;
    return *ns > 0 && *bp + 212 * size_t(*ns) <= evp.size();
  };
  Bytes own;  // WWE '12's script with them (read once, when needed)
  bool read = false;
  int changed = 0;
  for (auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    for (uint32_t i = 1; i <= 8; ++i) {
      size_t bp = 0;
      uint32_t ns = 0;
      if (!people(evp.data, i, &bp, &ns))
        continue;
      bool spot = false;
      for (uint32_t s = 0; s < ns && !spot; ++s)
        for (int w = 4; w <= 7; ++w)
          spot = spot || Be32(evp.data, bp + 212 * size_t(s) + 4 * size_t(w));
      if (spot)
        continue;
      if (!read) {
        read = true;
        svrfmt::Archive a;
        if (detail::OpenPac(w12, "pac/evt/Nyujyo0.pac", a))
          for (auto &k : a.root.kids) {
            if (k.group.rfind("EVP", 0) != 0)
              continue;
            Bytes d = svrfmt::Unpack(svrfmt::ArchiveData(k));
            size_t b = 0;
            uint32_t m = 0;
            if (d.size() >= 0x50 && people(d, 1, &b, &m)) {
              own = std::move(d);
              break;
            }
          }
      }
      size_t wbp = 0;
      uint32_t wns = 0;
      if (own.empty() || !people(own, i, &wbp, &wns))
        continue;
      for (uint32_t s = 0; s < ns; ++s) {
        const size_t from = wbp + 212 * size_t(std::min(s, wns - 1)), to = bp + 212 * size_t(s);
        std::copy(own.begin() + long(from + 2), own.begin() + long(from + 4), evp.data.begin() + long(to + 2));
        std::copy(own.begin() + long(from + 12), own.begin() + long(from + 212), evp.data.begin() + long(to + 12));
      }
      ++changed;
    }
  }
  return changed;
}

// WWE '12 and 2K15 scripts have the superstars waiting in the ring (type 1) from object 12 on, models 1, 2, 1, 2...;
// 2K16 / 2K17 have a prop at 12 and them after it (1, 1, 2, 2), and the one waiting and the ring announcer (placed by
// the game) stood under the mat in the middle of the ring (2K16 Kevin Owens, 2K17 AJ Styles; 2K15 Seth Rollins right,
// 2026-11-02). Objects 12 on put in WWE '12's order: in the script (each object's +0 its index, each slot's +4
// 25000 + it) and in the track bank (leaf ids, the record's name "250NN" at +0x4C). Returns how many scripts.
inline int WaitingFirst12(std::vector<Part> &parts) {
  using detail::Be32;
  using yanm::ik::detail::Put32;
  constexpr uint32_t kFrom = 12;
  int changed = 0;
  for (auto &evp : parts) {
    if (evp.kind != "EVP" || evp.data.size() < 0x50)
      continue;
    const uint32_t n = Be32(evp.data, 0x40) & 0xFFFF, t = Be32(evp.data, 0x48) + 8;
    if (n <= kFrom || t + 32 * size_t(n) > evp.data.size())
      continue;
    std::vector<uint32_t> ones, twos, rest;
    for (uint32_t i = kFrom; i < n; ++i) {
      const uint32_t model = Be32(evp.data, t + 32 * size_t(i) + 4), type = Be32(evp.data, t + 32 * size_t(i) + 8);
      (type == 1 && model == 1 ? ones : type == 1 && model == 2 ? twos : rest).push_back(i);
    }
    std::vector<uint32_t> order;  // order[k]: the object that goes to kFrom + k
    for (size_t a = 0, b = 0; a < ones.size() || b < twos.size();) {
      if (a < ones.size())
        order.push_back(ones[a++]);
      if (b < twos.size())
        order.push_back(twos[b++]);
    }
    order.insert(order.end(), rest.begin(), rest.end());
    bool same = true;
    for (size_t k = 0; k < order.size(); ++k)
      same = same && order[k] == kFrom + k;
    if (same)
      continue;
    std::vector<uint32_t> to(n);  // to[old]: its new index
    for (uint32_t i = 0; i < n; ++i)
      to[i] = i;
    for (size_t k = 0; k < order.size(); ++k)
      to[order[k]] = uint32_t(kFrom + k);
    const Bytes old = evp.data;
    for (uint32_t i = kFrom; i < n; ++i) {
      const size_t from = t + 32 * size_t(i), q = t + 32 * size_t(to[i]);
      std::copy(old.begin() + long(from), old.begin() + long(from + 32), evp.data.begin() + long(q));
      Put32(evp.data, q, to[i]);
      const uint32_t ns = Be32(evp.data, q + 24) >> 16, bp = Be32(evp.data, q + 28) + 8;
      for (uint32_t s = 0; s < ns && bp + 212 * size_t(s + 1) <= evp.data.size(); ++s)
        Put32(evp.data, bp + 212 * size_t(s) + 4, 25000 + to[i]);
    }
    for (auto &evz : parts) {
      std::vector<svrfmt::PachEntry> leaves;
      if (evz.kind != "EVZ" || evz.number != evp.number || !svrfmt::PachRead(evz.data, leaves))
        continue;
      for (auto &e : leaves) {
        if (e.id < kFrom || e.id >= n || to[e.id] == e.id)
          continue;
        e.id = to[e.id];
        Bytes l = svrfmt::Unpack(e.data);
        if (l.size() >= 0x51 && l[0x4C] == '2') {
          char name[8];
          snprintf(name, sizeof(name), "%05u", 25000 + e.id);
          memcpy(&l[0x4C], name, 5);
        }
        e.data = std::move(l);
      }
      std::sort(leaves.begin(), leaves.end(), [](const auto &x, const auto &y) { return x.id < y.id; });
      evz.data = svrfmt::PachWrite(leaves);
    }
    ++changed;
  }
  return changed;
}

// A superstar's victory scene in WWE '13 (pac\evt\Winning00-03.pac, xcompressed EPK8, groups "EVP " / "EVZ ", entries
// 6000 + its number: Mankind 6246), its tracks' IK legs baked as an entrance's. WWE '12 looks for 6000 + the superstar's
// own number (sub_82407DC8: participant +16 + 6000, every group letter tried by sub_828CCC10 "/%s%c/%d"), so an added
// superstar's is served under 6000 + its slot (wwe12_arena_pages.cpp). Parts "EVP" and "EVZ", number 6000 + `number`.
inline bool Victory(const disc::GameDisc &w13, int number, std::vector<Part> &out) {
  out.clear();
  const int want = 6000 + number % 1000;
  for (int i = 0; i <= 9; ++i) {
    char f[32];
    snprintf(f, sizeof(f), "pac/evt/Winning%02d.pac", i);
    svrfmt::Archive a;
    if (!detail::OpenPac(w13, f, a))
      continue;
    for (auto &k : a.root.kids)
      if (atoi(k.name.c_str()) == want && (k.group.rfind("EVP", 0) == 0 || k.group.rfind("EVZ", 0) == 0))
        out.push_back({want, k.group.substr(0, 3), svrfmt::Unpack(svrfmt::ArchiveData(k))});
  }
  if (out.empty())  // (2K16 / 2K17: pac\evt\06NNN.pac)
    ScenePac(w13, want, out);
  for (auto &p : out)
    To12(p);
  FillTracks(out);
  CameraTwins12(out);
  return out.size() == 2;
}

}  // namespace entrance13
