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
#include "svrfmt/jboy.h"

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

// The main bones of a character's body model ("Bip ..."), sorted: the fingers' order differs from one
// character to another in WWE '12's own files (the women, 125, 337), and so do the other bones (chest, face, hair, cloth).
inline std::vector<std::string> Bones(const svrfmt::Model &m) {
  std::vector<std::string> out;
  for (const auto &n : m.nodes)
    if (n.name.rfind("Bip", 0) == 0)
      out.push_back(n.name);
  std::sort(out.begin(), out.end());
  return out;
}

// What a character file (.pac) from anywhere is: kFine when the game can draw it for one of its people. A file
// of another game must be made WWE '12's first (NEW SUPERSTAR).
enum class Fit { kFine, kUnreadable, kNoModel, kOtherGame };
inline Fit Check(const Bytes &pac, const Bytes &stock, std::string *detail = nullptr) {
  const auto body = [](const Bytes &file, svrfmt::Model &m) {
    svrfmt::Archive a;
    if (file.empty() || !svrfmt::ArchiveOpen(file, a, nullptr))
      return Fit::kUnreadable;
    if (a.xcompress || a.root.kind == svrfmt::ArcKind::Hspc)  // (WWE '13 to 2K17)
      return Fit::kOtherGame;
    for (auto &k : a.root.kids)
      if (k.group.rfind("EMD", 0) == 0) {
        if (!svrfmt::ArchiveExpand(k))
          return Fit::kNoModel;
        for (const auto &c : k.kids)
          if (c.id == 0)
            return svrfmt::JboyRead(svrfmt::ArchiveData(c), m, nullptr) ? Fit::kFine : Fit::kNoModel;
        return Fit::kNoModel;
      }
    return Fit::kNoModel;
  };
  svrfmt::Model m, own;
  if (const Fit f = body(pac, m); f != Fit::kFine)
    return f;
  if (!m.w12)  // (SmackDown vs. Raw)
    return Fit::kOtherGame;
  if (body(stock, own) != Fit::kFine)
    return Fit::kUnreadable;
  const auto a = Bones(m), b = Bones(own);
  // (WWE '13 and later have two more thigh bones, even in an unpacked file: port13_star.h)
  const bool later = std::any_of(m.nodes.begin(), m.nodes.end(), [](const auto &n) { return n.name == "L_Thigh_u"; });
  if (a == b && !a.empty() && !later)
    return Fit::kFine;
  if (detail) {
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i])
      ++i;
    *detail = std::to_string(a.size()) + " bones / " + std::to_string(b.size()) + ", bone " + std::to_string(i) + ": " +
              (i < a.size() ? a[i] : "-") + " / " + (i < b.size() ? b[i] : "-");
  }
  return Fit::kOtherGame;
}

}  // namespace staff12
