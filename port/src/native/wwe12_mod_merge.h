// A mod's update over a record the player edited in the game (wwe12_superstar_mods.cpp, wwe12_mods_keep_edits; the idea
// is a player's, after Kaiko's SvR 2011 port; written here). Three records of the same size: the mod's as it was put in
// the save, the save's now, and the mod's new one. What the player changed (now is not the old) stays; all the rest
// is the new one's.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct Wwe12Merged {
  std::vector<uint8_t> record;
  int kept = 0;     // numbers of the player's that stayed where the mod's new one differs
  int updated = 0;  // numbers taken from the new one that weren't there
};

// Moves and entrance as the save keeps them (1068 bytes): 16-bit numbers up to the end of the second entrance block
// (0x1EC), single bytes after. The first 6 bytes (man / diva / created) are always the mod's.
inline Wwe12Merged Wwe12MergeMoves(const std::vector<uint8_t> &old, const std::vector<uint8_t> &now,
                                   const std::vector<uint8_t> &fresh) {
  Wwe12Merged m;
  m.record = fresh;
  if (old.size() != fresh.size() || now.size() != fresh.size())
    return m;
  for (size_t k = 6; k < fresh.size();) {
    const size_t n = k + 1 < 0x1EC && k + 1 < fresh.size() ? 2 : 1;
    bool his = false, differs = false;
    for (size_t i = k; i < k + n; ++i) {
      his |= now[i] != old[i];
      differs |= now[i] != fresh[i];
    }
    if (his)
      for (size_t i = k; i < k + n; ++i)
        m.record[i] = now[i];
    if (differs)
      ++(his ? m.kept : m.updated);
    k += n;
  }
  return m;
}
