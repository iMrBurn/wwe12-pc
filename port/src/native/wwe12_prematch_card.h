// An added arena's pre-match screen made of its VS screen (2.0): MatchHD.pac's MLYE/MBnn (7000 layout, 7001 pictures,
// 7002 animation) and LoadHD.pac's LOAD/90nn (2, 3, 4: the same three, then 5-7 the same in every arena's) go together,
// so an arena that brings only the first got its base's before the match (ECW showed Fatal 4-Way's, 2026-12-24).
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../modmaker/svrfmt/archive.h"

namespace prematch_card {

using svrfmt::Bytes;

// An entry's size once unpacked, from its own header.
inline uint32_t Unpacked(const Bytes &e) {
  if (e.size() >= 16 && !memcmp(e.data(), "ZLIB", 4))
    return uint32_t(e[12] | e[13] << 8 | e[14] << 16) | uint32_t(e[15]) << 24;
  return uint32_t(svrfmt::Unpack(e).size());
}

// The LOAD/90<base> of `loadhd` (opened) wearing the VS screen `card` ("PACH"), empty if it can't be. The game reads it in
// a fixed room: never more than its own biggest one, `room` (Room below).
inline Bytes Make(const svrfmt::Archive &loadhd, uint32_t base, const Bytes &card, uint64_t room) {
  char name[8];
  snprintf(name, sizeof(name), "90%02u", base);
  std::vector<svrfmt::PachEntry> own, out;
  if (!svrfmt::PachRead(card, own))
    return {};
  for (const auto &k : loadhd.root.kids)
    if (k.group == "LOAD" && k.name == name && !svrfmt::PachRead(k.stored, out))
      return {};
  int worn = 0;
  uint64_t size = 0;
  for (auto &e : out) {
    for (const auto &c : own)
      if (e.id >= 2 && e.id <= 4 && c.id == 6998 + e.id)
        e.data = c.data, ++worn;
    size += Unpacked(e.data);
  }
  return worn == 3 && size <= room ? svrfmt::PachWrite(out) : Bytes{};
}

// The size, unpacked, of the game's biggest pre-match screen.
inline uint64_t Room(const svrfmt::Archive &loadhd) {
  uint64_t room = 0;
  for (const auto &k : loadhd.root.kids) {
    std::vector<svrfmt::PachEntry> es;
    if (k.group != "LOAD" || k.name.size() != 4 || k.name.compare(0, 2, "90") != 0 || !svrfmt::PachRead(k.stored, es))
      continue;
    uint64_t size = 0;
    for (const auto &e : es)
      size += Unpacked(e.data);
    room = std::max(room, size);
  }
  return room;
}

}  // namespace prematch_card
