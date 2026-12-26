// WWE '12 PC: the sound banks of the added entrances' pyros (wwe12_sound_tables.cpp).
//
// The game loads an entrance's pyro sounds (a bank of sound\Entrance.pck) by the entrance's number, from a list in its
// sound tables (pac\sound.pac, or the newest DLC's pac\sound_dlc_NN.pac: 55 or 57 numbers). An added entrance's number
// isn't there: its pyros were seen and not heard. Found by Jay (a player), with the list's layout and most of the
// sound -> bank table below; checked here against the game's own entrances (40 of 43 the same, the three others use
// more than one bank).
//
// The list, little-endian, every pointer an offset from the table's start:
//   "PTGA" 1 count first-cell "NSNE"; cells "TMGA" record next number, 16 bytes each. The game's loader turns the
//   `count` cells after the head to big-endian one after the other (sub_827596D0), without following `next`: cells
//   added anywhere else are left unread. So the whole list is written again at the table's end, the old cells' records
//   kept where they are, and the one pointer to the head changed.
//   record "TPME" 2 "DAOL" a "DLNU" b; a / b: "CORP" 1 ("KBDL" / "KBLU") c; c: "DMOC" banks {length, 0, name}...
//   Each record is turned in place too: one for each cell.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../modmaker/svrfmt/pac.h"

namespace pyro_banks {

using Bytes = std::vector<uint8_t>;
using Wanted = std::map<uint32_t, std::vector<std::string>>;  // entrance number -> banks (no ".bnk")

inline constexpr size_t kMostBanks = 2;  // (the most one of the game's own entrances loads)

struct SoundBank {
  uint16_t sound;
  const char *bank;
};
inline constexpr SoundBank kSounds[] = {
    {4001, "Pyro_Big_Show"},         {4002, "Pyro_Rob_Van_Dam"},
    {4004, "Pyro_Booker_T"},         {4005, "Pyro_4005_Rocket"},
    {4007, "Pyro_Undertaker"},       {4008, "Pyro_Rey_Mysterio"},
    {4010, "Pyro_Batista_Classic"},  {4011, "Pyro_Shelton_Benjamin"},
    {4013, "Pyro_Booker_T"},         {4016, "Pyro_Tazz"},
    {4017, "Pyro_Goldberg"},         {4018, "Pyro_Shawn_Michaels"},
    {4019, "Pyro_Randy_Orton_Classic"}, {4020, "Pyro_DX_Triple_H"},
    {4021, "Pyro_MVP_Classic"},      {4023, "Pyro_Jeff_Hardy"},
    {4025, "Pyro_King_Booker"},      {4026, "Pyro_Brother_of_Destruction_part1"},
    {4027, "Pyro_Ultimate_Warrior"}, {4029, "Pyro_Hardy_Boyz"},
    {4032, "Pyro_Edge"},             {4033, "Pyro_Chris_Jericho_Classic"},
    {4036, "Pyro_Chris_Jericho"},    {4037, "Pyro_Undertaker"},
    {4038, "Pyro_MVP_part1"},        {4040, "Pyro_John_Morrison"},
    {4041, "Pyro_Jack_Swagger"},     {4042, "Pyro_Jeri_Show"},
    {4053, "Pyro_Kane"},             {4055, "Pyro_Christian"},
    {4057, "Pyro_John_Cena_PPV"},    {4066, "Pyro_Kofi_Kingston"},
    {4067, "Pyro_Goldust"},          {4080, "Pyro_Brother_of_Destruction_part1"},
    {4082, "Pyro_Kurt_Angle"},       {4100, "Pyro_BookerT_FireBall"},
    {4101, "Pyro_Chris_Masters"},    {4105, "Pyro_DX_Triple_H_OneTime"},
    {4509, "Pyro_Alberto_Del_Rio"},  {4510, "Pyro_Kevin_Nash"},
    {4511, "Pyro_Brock_Lesnar"},     {4512, "Pyro_Sin_Cara"},
    {4513, "Pyro_Alberto_Del_Rio"},  {4514, "Pyro_Sin_Cara"},
    {4515, "Pyro_Sin_Cara"},
};

inline uint32_t Le32(const Bytes &b, size_t o) {
  return uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24;
}
inline void Set32(Bytes &b, size_t o, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    b[o + size_t(i)] = uint8_t(v >> (8 * i));
}
inline void Put32(Bytes &b, uint32_t v) {
  b.resize(b.size() + 4);
  Set32(b, b.size() - 4, v);
}
inline void PutTag(Bytes &b, const char *tag) { b.insert(b.end(), tag, tag + 4); }
inline bool Is(const Bytes &b, size_t o, const char *tag) { return o + 4 <= b.size() && !std::memcmp(&b[o], tag, 4); }

// A bank's name as the game's file has it ("pyro_kane.bnk" -> "Pyro_Kane"), empty: not one of the pyros' banks (a name
// of a manifest is never given to the game as it is).
inline std::string Known(std::string name) {
  auto low = [](std::string s) {
    for (char &c : s)
      c = char(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return s;
  };
  name = low(name);
  if (name.size() > 4 && name.ends_with(".bnk"))
    name.resize(name.size() - 4);
  for (const auto &s : kSounds)
    if (low(s.bank) == name)
      return s.bank;
  return {};
}

// The banks of a game event script's pyro sounds (GMEV: record 0 {u16 id, kind, values, first value}, record 2 the
// values, float32; kind 1, value 10: the sound's number, 0 none), in their order, each once.
inline std::vector<std::string> OfScript(const Bytes &gmev) {
  std::vector<std::string> out;
  std::vector<svrfmt::PachEntry> parts;
  if (!svrfmt::PachRead(svrfmt::Unpack(gmev), parts))
    return out;
  Bytes rows, values;
  for (const auto &p : parts)
    if (p.id == 0 || p.id == 2)
      (p.id == 0 ? rows : values) = svrfmt::Unpack(p.data);
  auto u16 = [&](size_t o) { return uint32_t(rows[o]) | uint32_t(rows[o + 1]) << 8; };
  for (size_t o = 0; o + 8 <= rows.size(); o += 8) {
    const size_t at = (size_t(u16(o + 6)) + 10) * 4;
    if (u16(o + 2) != 1 || u16(o + 4) <= 10 || at + 4 > values.size())
      continue;
    const uint32_t raw = Le32(values, at);
    float number;
    std::memcpy(&number, &raw, 4);
    for (const auto &s : kSounds)
      if (number == float(s.sound) && std::find(out.begin(), out.end(), s.bank) == out.end())
        out.push_back(s.bank);
  }
  return out;
}

// Where the pyros' list is in a table (the only "PTGA" with a record that loads a "Pyro_" bank first), its cells'
// {record, number}, and where the one pointer to it is. False: not there, or not as known.
struct List {
  uint32_t head = 0, pointer = 0;
  std::vector<std::pair<uint32_t, uint32_t>> cells;
};
inline bool Find(const Bytes &t, List &out) {
  for (uint32_t h = 0; h + 20 <= t.size(); h += 4) {
    if (!Is(t, h, "PTGA") || Le32(t, h + 4) != 1)
      continue;
    const uint32_t count = Le32(t, h + 8), first = Le32(t, h + 12);
    if (count < 2 || count > 2000 || first != h + 20 || size_t(first) + size_t(count) * 16 > t.size())
      continue;
    List l;
    l.head = h;
    for (uint32_t i = 0; i < count && Is(t, first + i * 16, "TMGA"); ++i)
      l.cells.push_back({Le32(t, first + i * 16 + 4), Le32(t, first + i * 16 + 12)});
    if (l.cells.size() != count)
      continue;
    // its first record: TPME 2 DAOL a; a: CORP 1 KBDL c; c: DMOC n {length, 0, "Pyro_..."}
    size_t at = l.cells[0].first;
    if (!Is(t, at, "TPME") || !Is(t, at + 8, "DAOL") || at + 16 > t.size())
      continue;
    at = Le32(t, at + 12);
    if (!Is(t, at, "CORP") || !Is(t, at + 8, "KBDL") || at + 16 > t.size())
      continue;
    at = Le32(t, at + 12);
    if (!Is(t, at, "DMOC") || at + 24 > t.size() || std::memcmp(&t[at + 16], "Pyro_", 5) != 0)
      continue;
    int pointers = 0;
    for (uint32_t o = 0; o + 4 <= t.size(); o += 4)
      if (Le32(t, o) == h) {
        l.pointer = o;
        ++pointers;
      }
    if (pointers != 1)
      return false;
    out = std::move(l);
    return true;
  }
  return false;
}

// The table with the entrances' banks in its list. The numbers already there are left alone. How many were added (0:
// the table isn't changed).
inline int Add(Bytes &t, const Wanted &wanted) {
  List l;
  if (t.size() % 4 || t.size() < 16 || Le32(t, 4) != t.size() || !Find(t, l))
    return 0;
  Wanted add;
  for (const auto &[number, banks] : wanted)
    if (!banks.empty() &&
        std::none_of(l.cells.begin(), l.cells.end(), [n = number](const auto &c) { return c.second == n; }))
      add[number] = banks;
  if (add.empty())
    return 0;
  for (const auto &[number, banks] : add) {
    const uint32_t record = uint32_t(t.size());
    l.cells.push_back({record, number});
    PutTag(t, "TPME");
    Put32(t, 2);
    PutTag(t, "DAOL");
    Put32(t, 0);
    PutTag(t, "DLNU");
    Put32(t, 0);
    for (int unload = 0; unload < 2; ++unload) {
      Set32(t, record + 12 + size_t(unload) * 8, uint32_t(t.size()));
      PutTag(t, "CORP");
      Put32(t, 1);
      PutTag(t, unload ? "KBLU" : "KBDL");
      Put32(t, uint32_t(t.size()) + 4);
      PutTag(t, "DMOC");
      const size_t n = std::min(banks.size(), kMostBanks);
      Put32(t, uint32_t(n));
      for (size_t i = 0; i < n; ++i) {
        std::string name = banks[i] + ".bnk";
        name.resize((name.size() / 4 + 1) * 4, '\0');
        Put32(t, uint32_t(name.size()));
        Put32(t, 0);
        t.insert(t.end(), name.begin(), name.end());
      }
    }
  }
  const uint32_t head = uint32_t(t.size()), first = head + 20;
  PutTag(t, "PTGA");
  Put32(t, 1);
  Put32(t, uint32_t(l.cells.size()));
  Put32(t, first);
  PutTag(t, "NSNE");
  for (size_t i = 0; i < l.cells.size(); ++i) {
    PutTag(t, "TMGA");
    Put32(t, l.cells[i].first);
    Put32(t, i + 1 < l.cells.size() ? first + uint32_t(i + 1) * 16 : 0);
    Put32(t, l.cells[i].second);
  }
  Set32(t, l.pointer, head);
  Set32(t, 4, uint32_t(t.size()));
  return int(add.size());
}

}  // namespace pyro_banks
