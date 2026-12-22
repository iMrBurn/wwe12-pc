// Staff mods: the referee or the ring announcer an added arena brings (type=staff). The idea and the rule of its size:
// Kaiko's SvR 2011 PC port (port/docs/STAFF_MODS.md, MIT, KaikoClanworth1 and contributors); our code. WWE '12's
// people have the same numbers as there: referee 255, ring announcer 187 or 188 (by the arena). They keep their number;
// only the model drawn changes, when that arena is played (wwe12_arena_pages.cpp, wwe12_arena_staff).
//
// Their models are small and have small rooms: a wrestler's own crashed Kaiko's game. A model is cut down to the parts
// a stock staff model has (0 the mesh, 10 / 12 the pictures, 40, 80, 10000 the cloth) and its pictures are halved until
// the whole, stored and unpacked, is no bigger than the role's own model (for the announcer, the smaller of the two).
#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "arena_edit.h"
#include "entrance13.h"

namespace staff12 {

using svrfmt::Bytes;

struct Size {
  size_t stored = 0, unpacked = 0;
};
inline Size SizeOf(const Bytes &body) {
  Size s;
  s.stored = body.size();
  std::vector<svrfmt::PachEntry> leaves;
  if (svrfmt::PachRead(svrfmt::Unpack(body), leaves))
    for (const auto &l : leaves)
      s.unpacked += svrfmt::Unpack(l.data).size();
  return s;
}

inline std::vector<int> People(bool referee) { return referee ? std::vector<int>{255} : std::vector<int>{187, 188}; }

// The first attire of a chNNN.pac (its first "EMD " entry), {} if none.
inline Bytes BodyOf(const Bytes &pac) {
  svrfmt::Archive a;
  if (!svrfmt::ArchiveOpen(pac, a, nullptr))
    return {};
  for (const auto &k : a.root.kids)
    if (k.group.rfind("EMD", 0) == 0)
      return svrfmt::ArchiveData(k);
  return {};
}

// The room of a role: the smallest of its own models.
inline Size Room(const disc::GameDisc &w12, bool referee) {
  Size room;
  for (int n : People(referee)) {
    Bytes pac;
    if (!w12.Read("pac/ch/ch" + std::to_string(n) + ".pac", pac))
      return {};
    const Size s = SizeOf(BodyOf(pac));
    room.stored = room.stored ? (std::min)(room.stored, s.stored) : s.stored;
    room.unpacked = room.unpacked ? (std::min)(room.unpacked, s.unpacked) : s.unpacked;
  }
  return room;
}

// A chNNN.pac's first attire, for that room; {} and `why` when it can't be.
inline Bytes Body(const Bytes &pac, const Size &room, std::vector<std::string> &halved, std::string *why) {
  halved.clear();
  svrfmt::Archive a;
  std::string error;
  if (!room.stored || !svrfmt::ArchiveOpen(pac, a, &error) || a.root.kids.empty()) {
    *why = error.empty() ? "unreadable" : error;
    return {};
  }
  size_t first = 0;
  while (first < a.root.kids.size() && a.root.kids[first].group.rfind("EMD", 0) != 0)
    ++first;
  if (first == a.root.kids.size()) {
    *why = "no model";
    return {};
  }
  auto &body = a.root.kids[first];
  if (!svrfmt::ArchiveExpand(body) || body.kind != svrfmt::ArcKind::Pach) {
    *why = "no model";
    return {};
  }
  body.kids.erase(std::remove_if(body.kids.begin(), body.kids.end(),
                                 [](const auto &k) {
                                   return k.id != 0 && k.id != 10 && k.id != 12 && k.id != 40 && k.id != 80 && k.id != 10000;
                                 }),
                  body.kids.end());
  svrfmt::ArchiveTouch(body);
  arena_edit::Arena fit;
  if (!fit.Load(svrfmt::ArchiveSave(a), why, int(first)))
    return {};
  // (Fit counts what is stored: the budget is lowered until what it unpacks to is right too)
  Bytes out, best;
  for (size_t budget = room.stored; budget > 100000; budget = budget * 9 / 10) {
    const auto more = fit.Fit(budget, out, true, true);
    halved.insert(halved.end(), more.begin(), more.end());
    svrfmt::Archive made;
    if (!svrfmt::ArchiveOpen(out, made, why) || made.root.kids.size() <= first)
      return {};
    const Bytes b = svrfmt::ArchiveData(made.root.kids[first]);
    const Size s = SizeOf(b);
    if (s.stored <= room.stored && s.unpacked <= room.unpacked)
      return b;
    if (more.empty() && s.stored > budget)
      break;  // (nothing left to make smaller)
  }
  *why = "too big";
  return {};
}

}  // namespace staff12
