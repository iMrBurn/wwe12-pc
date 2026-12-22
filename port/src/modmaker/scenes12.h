// The Story Designer's (Create a Story) scenes WWE '13, 2K14 and 2K15 have and WWE '12 hasn't, from the player's own
// disc (2.0; the idea: Kaiko's SvR 2011 PC port, whose Story Designer takes scenes of other games; our code, from our
// own reading of the files: docs/etude_story_designer_univers.md). No voices: WWE '12's scenes have none, the player
// types the lines.
//
// The four games share the format. A scene N (4000-4999): its script /EVPx/N and its tracks /EVZx/N (WWE '12 pac\evt\
// RSC0-3.pac; WWE '13 / 2K14 WSD*.pac, 2K15 Universe*.pac), and in pac\menu\sas.pac SASE/DATA, a little-endian PACH:
// piece 0 the library (a category's {u8 number, u8 0, u16 count, u32 name, u32 description}, then its records: 24
// bytes in WWE '12, 40 later, the texts' numbers in the last 8), piece 3 the questions (44 bytes: 3 x {scene, 2 texts},
// a text, u16 scene, u16 mask), piece 6 where a scene is played (88 bytes, u16 scene first: the same in the four games).
// The scripts of WWE '13 and 2K14 are WWE '12's byte for byte but for a few flags (201 scenes compared, 2026-12-22);
// 2K15's have longer slots (Evp788To212). What WWE '12 doesn't know in the tracks' commands is taken out.
//
// The mod (type=scenes, private=1: made from a disc, never shared) holds, for the game (wwe12_story_scenes.cpp),
// scenes/list.txt:
//   scene N <record, 24 bytes in hex> <place, 88 bytes in hex>      (the texts' numbers are the source game's)
//   question N <row, 44 bytes in hex>
//   text T <UTF-8, "\n" a new line>
// and scenes/EVP_N.bin, scenes/EVZ_N.bin, scenes/SOBJ_M.bin (a prop WWE '12 hasn't).
#pragma once

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "belt12.h"
#include "entrance13.h"
#include "strings2k.h"

namespace scenes12 {

using svrfmt::Bytes;

// The scenes offered, by family (a question comes with its three answers). Left out: the APA's (their office and seven
// props aren't in WWE '12) and the shows' openings (their arenas).
struct Family {
  std::vector<int> scenes;
  const char *name, *about;  // (our words: for the page, and for WWE 2K15, whose texts of these scenes are gone)
  int question = 0;          // the scene that asks
  const char *ask = "", *answers[3] = {"", "", ""};
};
inline const std::vector<Family> &Families() {
  static const std::vector<Family> kFamilies = {
      {{4071}, "Microphone Taunt", "One superstar taunts with a microphone."},
      {{4123}, "Brawl on the Ramp", "Two superstars start a fight during an entrance."},
      {{4125}, "Entrance Distraction, Ambush", "Distracted by an entrance, a superstar is attacked from behind."},
      {{4281}, "Entrance Distraction, Reversal", "A superstar on the attack is distracted by an entrance."},
      {{4168}, "Entrance Warning", "Two superstars are interrupted by an entrance."},
      {{4284}, "Entrance Warning, Attack", "Two superstars look at an entrance, a third one attacks."},
      {{4164}, "Unhappy Tag Partner", "A team wins, one of the partners leaves."},
      {{4165}, "Double Chair Shot", "Two superstars hit a third one with two chairs."},
      {{4166}, "Attack Reversed", "An attack after the match is reversed."},
      {{4167}, "Betrayed by the Group", "Two partners turn on the winner."},
      {{4282}, "Ringside Distraction", "Four superstars: a distraction, then a sneak attack."},
      {{4283}, "The Chair Trick", "An opponent is handed a chair, the superstar plays dead."},
      {{4662}, "Two Against One", "A superstar walks up to two others."},
      {{4670}, "Attack at the Door", "A superstar leaving a room is attacked, backstage."},
      {{4355, 4356, 4357, 4358}, "Handshake", "A handshake is offered: the player chooses.", 4355, "Shake hands or not?",
       {"Yes.", "Walk away.", "Attack."}},
      {{4370, 4371, 4372, 4373}, "Partners' Victory", "Two partners celebrate: the player chooses what comes next.", 4370,
       "Does the team hold?", {"Yes.", "The first one turns.", "The second one turns."}},
      {{4380, 4381, 4382, 4383}, "The Belt", "A belt is handed over: the player chooses.", 4380, "What about the belt?",
       {"Take it.", "Take it, then attack.", "Refuse it."}},
      {{4390, 4391, 4392, 4393}, "A Chair in the Ring", "A third superstar throws a chair in: the player chooses.", 4390,
       "What about the chair?", {"Attack.", "Refuse.", "Throw it back."}}};
  return kFamilies;
}

namespace detail {

inline uint16_t Le16(const Bytes &b, size_t o) { return o + 2 <= b.size() ? uint16_t(b[o] | b[o + 1] << 8) : uint16_t(0); }
inline uint32_t Le32(const Bytes &b, size_t o) {
  return o + 4 <= b.size() ? uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24 : 0u;
}

// The library's pieces (sas.pac SASE/DATA), {} when there is none.
inline std::map<uint32_t, Bytes> Pieces(const disc::GameDisc &g) {
  std::map<uint32_t, Bytes> out;
  svrfmt::Archive a;
  if (!entrance13::detail::OpenPac(g, "pac/menu/sas.pac", a))
    return out;
  for (auto &k : a.root.kids) {
    if (k.group.rfind("SASE", 0) != 0)
      continue;
    const Bytes b = svrfmt::Unpack(svrfmt::ArchiveData(k));
    const uint32_t n = Le32(b, 4);
    if (b.size() < 8 || memcmp(b.data(), "PACH", 4) || n > 64)
      continue;
    const size_t base = 8 + 12 * size_t(n);
    for (uint32_t i = 0; i < n; ++i) {
      const size_t at = base + Le32(b, 8 + 12 * i + 4), size = Le32(b, 8 + 12 * i + 8);
      if (at <= b.size() && size <= b.size() - at)
        out[Le32(b, 8 + 12 * i)] = Bytes(b.begin() + long(at), b.begin() + long(at + size));
    }
  }
  return out;
}

// The commands WWE '12's scenes and entrances have (its 4 games' census, 2026-12-22).
inline bool Knows(int id) {
  static const std::set<int> kKnown = {1,   2,   3,   4,   6,   8,   13,  29,  30,  31,  51,  52,  87,  88,  114, 115,
                                       130, 131, 148, 149, 161, 164, 165, 166, 167, 168, 169, 179, 180, 192, 193, 194,
                                       195, 196, 198, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 212, 213,
                                       214, 215, 217, 218, 219, 220, 221, 225, 254, 256, 289, 290, 304, 305, 306, 307};
  return kKnown.count(id) != 0;
}

// The commands WWE '12 doesn't know taken out of a track bank; a sound number past 65535 too (4373 has one, 1320000).
// Returns how many, -1 when a block can't be read.
inline int KnownCommands(Bytes &evz) {
  std::vector<svrfmt::PachEntry> leaves;
  if (!svrfmt::PachRead(evz, leaves))
    return -1;
  int out = 0;
  for (auto &e : leaves) {
    Bytes l = svrfmt::Unpack(e.data);
    if (l.size() < 0x70)
      continue;
    face12::detail::Rec r;
    if (!face12::detail::Split(l, r))
      continue;  // (an empty record: no block)
    int here = 0;
    for (auto &[name, b] : r.blocks) {
      std::vector<belt12::detail::Ev> evs;
      size_t at = 0, end = 0;
      if (!belt12::detail::ReadYat2(b, evs, at, end))
        continue;
      int gone = 0;
      for (auto &ev : evs) {
        const size_t before = ev.cmds.size();
        ev.cmds.erase(std::remove_if(ev.cmds.begin(), ev.cmds.end(),
                                     [](const auto &c) { return !Knows(c.id) || (c.id == 4 && Le32(c.data, 0) > 65535); }),
                      ev.cmds.end());
        gone += int(before - ev.cmds.size());
      }
      if (!gone)
        continue;
      evs.erase(std::remove_if(evs.begin(), evs.end(), [](const auto &ev) { return ev.cmds.empty(); }), evs.end());
      Bytes nb(b.begin(), b.begin() + long(at));
      const Bytes y = belt12::detail::WriteYat2(evs);
      nb.insert(nb.end(), y.begin(), y.end());
      nb.insert(nb.end(), b.begin() + long(end), b.end());
      b = std::move(nb);
      here += gone;
    }
    if (here)
      e.data = face12::detail::Join(r), out += here;
  }
  if (out)
    evz = svrfmt::PachWrite(leaves);
  return out;
}

// Where a question's tail is in a script (header +0x1C: {u16, u16 1, u32 records}, one record {u16 10, u16 0, u32
// frame, u16 frames, u16 5, u32 items}): its frame and length. False when there is none.
inline bool QuestionOf(const Bytes &evp, uint32_t &frame, uint32_t &frames) {
  using entrance13::detail::Be32;
  if (evp.size() < 0x50)
    return false;
  const uint32_t own = Be32(evp, 0x1C);
  if (!own || own + 16 > evp.size())
    return false;
  const uint32_t first = Be32(evp, 8 + own + 4) + 8;
  if (first + 16 > evp.size() || (Be32(evp, first) >> 16) != 10)
    return false;
  frame = Be32(evp, first + 4), frames = Be32(evp, first + 8) >> 16;
  return true;
}

// WWE '12's question tail (its 4300: a type-10 record of 5 items of kind 2: 12, 1, 1, 2, 3) added to a script without.
inline bool AddQuestion(Bytes &evp, uint32_t number, uint32_t frame, uint32_t frames) {
  using entrance13::detail::Be32;
  using yanm::ik::detail::Put16;
  using yanm::ik::detail::Put32;
  if (evp.size() < 0x50 || memcmp(evp.data(), "0FOP", 4) || Be32(evp, 0x1C) != 0)
    return false;
  const uint32_t t = Be32(evp, 4);
  if (t % 4 || 8 + size_t(t) + 8 > evp.size() || memcmp(&evp[8 + t], "POF0", 4))
    return false;
  std::vector<uint32_t> pof = yanm::ik::detail::PofRead(evp, 8 + t + 8, Be32(evp, 8 + t + 4));
  const Bytes rest(evp.begin() + long(8 + t + 8 + Be32(evp, 8 + t + 4)), evp.end());
  evp.resize(8 + t);
  static constexpr uint32_t kValues[5] = {12, 1, 1, 2, 3};
  const uint32_t items = 0x18, values = items + 5 * 8, size = (values + 5 * 4 + 15) / 16 * 16;
  Bytes tail(size, 0);
  Put16(tail, 0, uint16_t(number)), Put16(tail, 2, 1), Put32(tail, 4, t + 8);
  Put16(tail, 8, 10), Put32(tail, 0xC, frame), Put32(tail, 0x10, frames << 16 | 5), Put32(tail, 0x14, t + items);
  for (uint32_t i = 0; i < 5; ++i)
    Put32(tail, items + 8 * i, 0x02000000), Put32(tail, items + 8 * i + 4, t + values + 4 * i),
        Put32(tail, values + 4 * i, kValues[i]), pof.push_back(t + items + 8 * i + 4);
  evp.insert(evp.end(), tail.begin(), tail.end());
  Put32(evp, 0x18, 0x10000), Put32(evp, 0x1C, t);
  pof.push_back(0x1C - 8), pof.push_back(t + 4), pof.push_back(t + 0x14);
  std::sort(pof.begin(), pof.end());
  pof.erase(std::unique(pof.begin(), pof.end()), pof.end());
  Put32(evp, 4, t + size), Put32(evp, 0xC, t + size);
  const Bytes pb = yanm::ik::detail::PofWrite(pof);
  evp.insert(evp.end(), {'P', 'O', 'F', '0'});
  for (int i = 0; i < 4; ++i)
    evp.push_back(uint8_t(uint32_t(pb.size()) >> (24 - 8 * i)));
  evp.insert(evp.end(), pb.begin(), pb.end());
  evp.insert(evp.end(), rest.begin(), rest.end());
  return true;
}

// A script as WWE '12's: 2K15's slots made shorter, the number of slots and the question kept.
inline void Script12(Bytes &evp, int number) {
  using entrance13::detail::Be32;
  uint32_t frame = 0, frames = 0;
  const bool asks = QuestionOf(evp, frame, frames);
  const Bytes was = evp;
  if (!entrance13::Evp788To212(evp))
    return;
  // (Evp788To212 pads short scripts to 6 slots for the entrances: a scene keeps its own count)
  const uint32_t n = Be32(evp, 0x40) & 0xFFFF, from = Be32(was, 0x48) + 8, to = Be32(evp, 0x48) + 8;
  for (uint32_t i = 0; i < n; ++i)
    yanm::ik::detail::Put32(evp, to + 32 * i + 24, Be32(was, from + 32 * i + 24));
  if (asks)
    AddQuestion(evp, uint32_t(number), frame, frames);
}

inline std::string Hex(const Bytes &b) {
  std::string s;
  char h[4];
  for (uint8_t c : b)
    snprintf(h, sizeof(h), "%02x", c), s += h;
  return s;
}

}  // namespace detail

struct Scene {
  int number = 0;
  Bytes record;  // 24 bytes, WWE '12's (its texts' numbers: the source game's)
  Bytes place;   // 88 bytes
  std::string name, about;
};

// What a disc has of the scenes above (its library and texts; the scenes themselves are read by Make).
struct Library {
  std::map<int, Scene> scenes;
  std::map<int, Bytes> questions;  // the scene that asks -> its row (44 bytes)
  std::map<uint32_t, std::string> texts;
};

inline bool ReadLibrary(const disc::GameDisc &g, Library &out) {
  using detail::Le16;
  using detail::Le32;
  out = {};
  auto pieces = detail::Pieces(g);
  const Bytes &lib = pieces[0], &ask = pieces[3], &places = pieces[6];
  std::set<int> want;
  for (const auto &f : Families())
    want.insert(f.scenes.begin(), f.scenes.end());
  const uint32_t cats = Le32(lib, 0);
  if (cats < 17 || cats > 18)
    return false;
  // (2K14 has a category of its own at 6: the later ones are one further than WWE '12's; told by scene 4200's,
  // GM: 7 in WWE '12, 8 in 2K14)
  size_t at = 4;
  std::map<int, Bytes> records;
  std::map<int, int> cat_of;
  for (uint32_t c = 0; c < cats && at + 12 <= lib.size(); ++c) {
    const uint32_t count = Le16(lib, at + 2);
    at += 12;
    for (uint32_t i = 0; i < count && at + 40 <= lib.size(); ++i, at += 40) {
      const int n = Le16(lib, at + 12);
      records.emplace(n, Bytes(lib.begin() + long(at), lib.begin() + long(at + 40)));
      cat_of.emplace(n, int(lib[at]));
    }
  }
  if (at != lib.size() || !cat_of.count(4200))
    return false;
  const auto strings = strings2k::Strings(g, 1);
  // (2K15's library still lists these scenes, but their texts are gone or their numbers are other texts': ours then,
  // under numbers of our own; told by the description, "CAST:2 ..." in the others)
  auto own = [&](Bytes &b, size_t at, uint32_t id, const std::string &t) {
    for (int i = 0; i < 4; ++i)
      b[at + size_t(i)] = uint8_t(id >> (8 * i));
    out.texts[id] = t;
  };
  auto text = [&](uint32_t id) {
    const auto it = strings.find(id);
    const std::string t = it == strings.end() ? std::string() : it->second;
    if (!t.empty())
      out.texts[id] = t;
    return t;
  };
  for (int n : want) {
    const auto r = records.find(n);
    if (r == records.end())
      continue;
    Scene s;
    s.number = n;
    s.record.assign(r->second.begin(), r->second.begin() + 16);
    s.record.insert(s.record.end(), r->second.begin() + 32, r->second.begin() + 40);
    if (cat_of[4200] == 8 && s.record[0] > 6)  // (2K14)
      --s.record[0];
    if (s.record[0] > 16)
      continue;
    s.record[8] &= 0x1F;
    const auto about = strings.find(Le32(s.record, 20));
    if (about != strings.end() && about->second.rfind("CAST:", 0) == 0) {
      s.name = text(Le32(s.record, 16)), s.about = text(Le32(s.record, 20));
    } else {
      for (const auto &f : Families())
        for (size_t i = 0; i < f.scenes.size(); ++i)
          if (f.scenes[i] == n)
            s.name = f.name + (i ? " (" + std::to_string(i) + ")" : std::string()), s.about = f.about;
      own(s.record, 16, 100000 + uint32_t(n), s.name), own(s.record, 20, 110000 + uint32_t(n), s.about);
    }
    for (size_t p = 0; p + 88 <= places.size(); p += 88)
      if (Le16(places, p) == n)
        s.place.assign(places.begin() + long(p), places.begin() + long(p + 88));
    if (!s.name.empty() && !s.place.empty())
      out.scenes[n] = std::move(s);
  }
  for (size_t q = 8; q + 44 <= ask.size(); q += 44) {
    Bytes row(ask.begin() + long(q), ask.begin() + long(q + 44));
    const int n = Le16(row, 40);
    if (!want.count(n))
      continue;
    row[43] &= 0x1F;  // (the mask: 14 bits there, 13 in WWE '12)
    const auto asked = out.scenes.find(n);
    if (asked != out.scenes.end() && Le32(asked->second.record, 20) >= 110000) {
      for (const auto &f : Families())
        if (f.question == n) {
          own(row, 36, 120000 + uint32_t(n), f.ask);
          for (int k = 0; k < 3; ++k)
            for (int j = 1; j < 3; ++j)
              own(row, size_t(12 * k + 4 * j), 130000 + uint32_t(n + k), f.answers[k]);
        }
    } else {
      for (int k = 0; k < 3; ++k)
        text(Le32(row, size_t(12 * k + 4))), text(Le32(row, size_t(12 * k + 8)));
      text(Le32(row, 36));
    }
    out.questions[n] = std::move(row);
  }
  // A family is whole or left out.
  for (const auto &f : Families()) {
    bool whole = !f.question || out.questions.count(f.question);
    for (int n : f.scenes)
      whole = whole && out.scenes.count(n);
    if (!whole)
      for (int n : f.scenes)
        out.scenes.erase(n), out.questions.erase(n);
  }
  return !out.scenes.empty();
}

struct Pack {
  std::vector<std::pair<std::string, Bytes>> files;  // "scenes/..."
  std::vector<int> made, failed;
  std::vector<uint32_t> props;  // brought (WWE '12 hasn't them)
  int commands = 0;             // taken out
};

// The chosen scenes for WWE '12.
inline Pack Make(const disc::GameDisc &src, const disc::GameDisc &w12, const Library &lib, const std::set<int> &chosen) {
  Pack out;
  std::map<int, std::vector<entrance13::Part>> parts;
  for (const auto &f : src.List("pac/evt")) {
    std::string low = f;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (low.rfind("wsd", 0) != 0 && low.rfind("universe", 0) != 0)
      continue;
    svrfmt::Archive a;
    if (!entrance13::detail::OpenPac(src, "pac/evt/" + f, a))
      continue;
    for (auto &k : a.root.kids) {
      const int n = atoi(k.name.c_str());
      const std::string kind = k.group.substr(0, 3);
      if (!chosen.count(n) || (kind != "EVP" && kind != "EVZ"))
        continue;
      auto &have = parts[n];
      if (std::any_of(have.begin(), have.end(), [&](const auto &p) { return p.kind == kind; }))
        continue;
      have.push_back({n, kind, svrfmt::Unpack(svrfmt::ArchiveData(k))});
    }
  }
  std::string list;
  std::set<uint32_t> texts, props;
  for (int n : chosen) {
    const auto s = lib.scenes.find(n);
    auto &p = parts[n];
    bool ok = s != lib.scenes.end() && p.size() == 2;
    if (ok) {
      for (auto &x : p)
        if (x.kind == "EVP") {
          detail::Script12(x.data, n);
        } else {
          entrance13::Tracks12(x.data);
          entrance13::NameTracks12(x.data);
          yanm::ik::BakeEntranceTracks(x.data);
          const int gone = detail::KnownCommands(x.data);
          ok = ok && gone >= 0;
          out.commands += (std::max)(gone, 0);
        }
      entrance13::FillTracks(p);
    }
    if (!ok) {
      out.failed.push_back(n);
      continue;
    }
    for (auto &o : entrance13::Objects(src, w12, p))
      if (props.insert(uint32_t(o.number)).second)
        out.files.push_back({"scenes/SOBJ_" + std::to_string(o.number) + ".bin", std::move(o.data)});
    for (auto &x : p)
      out.files.push_back({"scenes/" + x.kind + "_" + std::to_string(n) + ".bin", std::move(x.data)});
    list += "scene " + std::to_string(n) + " " + detail::Hex(s->second.record) + " " + detail::Hex(s->second.place) + "\n";
    texts.insert(detail::Le32(s->second.record, 16)), texts.insert(detail::Le32(s->second.record, 20));
    if (const auto q = lib.questions.find(n); q != lib.questions.end()) {
      list += "question " + std::to_string(n) + " " + detail::Hex(q->second) + "\n";
      for (int k = 0; k < 3; ++k)
        for (int j = 1; j < 3; ++j)
          texts.insert(detail::Le32(q->second, size_t(12 * k + 4 * j)));
      texts.insert(detail::Le32(q->second, 36));
    }
    out.made.push_back(n);
  }
  for (uint32_t t : texts)
    if (const auto it = lib.texts.find(t); it != lib.texts.end()) {
      std::string line;
      for (char c : it->second)
        line += c == '\n' ? std::string("\\n") : c == '\r' ? std::string() : std::string(1, c);
      list += "text " + std::to_string(t) + " " + line + "\n";
    }
  out.props.assign(props.begin(), props.end());
  out.files.insert(out.files.begin(), {"scenes/list.txt", Bytes(list.begin(), list.end())});
  return out;
}

}  // namespace scenes12
