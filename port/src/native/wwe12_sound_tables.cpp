// WWE '12 PC: the sound engine's lookup tables in the newest DLC's sound package, put back in the
// order the game's code expects (wwe12_comm_table_fix, on by default).
//
// With DLC packages installed the game drops the disc's sound tables (pac\sound.pac, /YAFH/DUPL)
// for those of the highest-numbered DLC (pac\sound_dlc_NN.pac, /YAFH/SDDC: sub_82747D48). Each
// table starts with {u32 type, u32 16 (header size), u32 data size, u32 count} (big-endian). The
// type 12 table is {u32 hash, u32 group} pairs: the disc's is sorted by hash, one DLC package's
// has the same pairs sorted by group, and with it Lawler's Universe replies stay silent (Cole asks,
// nobody answers). Sorting it by hash again changes nothing else: same pairs, nothing written to disk.
//
// The package's tables are "ZLIB"-wrapped, each on its own, and inflated through zlib's inflate
// (sub_827F57A8, two callers: sub_827E1248 whole buffer, sub_827E5F00 streamed). When a stream
// ends (inflate returns 1), its output starts at next_out (+12) - total_out (+20): a type 12 table
// there is sorted.
//
// The added entrances' pyro sounds (wwe12_entrance_pyro_sound, on by default, heard in game
// 2026-12-26): sub_82759160(object, table, size) keeps
// a copy of the scenes' sound table (its own allocation of the size given), then sub_82759928 turns it to big-endian.
// It is given a longer table, the added entrances in its list (wwe12_pyro_banks.h): the disc's, a DLC's and a mod's
// (mods\pac\sound.pac) alike, nothing written to disk.

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/runtime.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"
#include "wwe12_pyro_banks.h"

REXCVAR_DEFINE_BOOL(wwe12_comm_table_fix, true, "WWE12",
                    "Sort the DLC sound package's hash table the way the disc's is (Lawler's Universe commentary).");
REXCVAR_DEFINE_BOOL(wwe12_comm_table_probe, false, "WWE12",
                    "Probe: log each zlib stream's end (output address, size, first words).");
REXCVAR_DEFINE_BOOL(wwe12_entrance_pyro_sound, true, "WWE12",
                    "Added entrances: their pyros heard (their sound bank loaded, as the game's own entrances').");

REX_EXTERN(__imp__sub_82759160);

namespace {

u32 Be32(const u8 *p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }

void PutBe32(u8 *p, u32 v) {
  p[0] = u8(v >> 24);
  p[1] = u8(v >> 16);
  p[2] = u8(v >> 8);
  p[3] = u8(v);
}

constexpr u32 kHashTableType = 12, kHeaderSize = 16, kMaxEntries = 4096;

// Sorts the type 12 table at the start of [va, va + size) by hash; true when it was not sorted.
bool SortHashTable(u32 va, u32 size) {
  if (size < kHeaderSize + 8)
    return false;
  auto *p = static_cast<u8 *>(bd::mem::try_translate(va, 4));
  if (!p || Be32(p) != kHashTableType || Be32(p + 4) != kHeaderSize)
    return false;
  const u32 bytes = Be32(p + 8), count = Be32(p + 12);  // the pairs' size, header excluded
  if (count == 0 || count > kMaxEntries || bytes != count * 8 || kHeaderSize + bytes > size ||
      !bd::mem::try_translate(va + kHeaderSize + bytes - 1, 1))
    return false;
  std::vector<std::pair<u32, u32>> pairs(count);
  for (u32 i = 0; i < count; ++i)
    pairs[i] = {Be32(p + kHeaderSize + i * 8), Be32(p + kHeaderSize + i * 8 + 4)};
  const auto by_hash = [](const auto &a, const auto &b) { return a.first < b.first; };
  if (std::is_sorted(pairs.begin(), pairs.end(), by_hash))
    return false;
  std::stable_sort(pairs.begin(), pairs.end(), by_hash);
  for (u32 i = 0; i < count; ++i) {
    PutBe32(p + kHeaderSize + i * 8, pairs[i].first);
    PutBe32(p + kHeaderSize + i * 8 + 4, pairs[i].second);
  }
  return true;
}

}  // namespace

// Called by the inflate hook (wwe12_load_turbo.cpp) with the z_stream and inflate's result.
void Wwe12FixSoundTableAfterInflate(u32 stream, u32 result) {
  constexpr u32 kStreamEnd = 1;
  const u32 next_out = bd::mem::try_load<u32>(stream + 12), total_out = bd::mem::try_load<u32>(stream + 20);
  if (REXCVAR_GET(wwe12_comm_table_probe) && stream) {
    static int logged = 0;
    if (logged < 2000) {
      ++logged;
      const u32 out = next_out - total_out;
      BD_INFO("[sound] inflate result {} out 0x{:08X} total {} head {:08X} {:08X} {:08X} {:08X}", result, out,
              total_out, bd::mem::try_load<u32>(out), bd::mem::try_load<u32>(out + 4),
              bd::mem::try_load<u32>(out + 8), bd::mem::try_load<u32>(out + 12));
    }
  }
  if (result != kStreamEnd || !stream || !REXCVAR_GET(wwe12_comm_table_fix))
    return;
  if (!next_out || total_out < kHeaderSize + 8 || total_out > next_out)
    return;
  const u32 out = next_out - total_out;
  if (SortHashTable(out, total_out))
    BD_INFO("[sound] hash table at 0x{:08X} ({} entries) sorted by hash (wwe12_comm_table_fix)", out,
            bd::mem::try_load<u32>(out + 12));
}

namespace {

pyro_banks::Wanted g_pyro_banks;

pyro_banks::Bytes ReadFile(const std::filesystem::path &p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

// The installed mods' own entrances (superstar\entrance\GMEV_<number>.bin) and their pyros' banks: those of the script's
// sounds, or the manifest's pyro_bank= (one or two names, "Pyro_Kane,Pyro_Edge"). The same folders and order
// as wwe12_arena_pages.cpp, which serves these entrances.
void ScanPyroBanks() {
  namespace fs = std::filesystem;
  const fs::path mods = rex::filesystem::GetExecutableFolder() / "mods";
  std::error_code ec;
  for (const char *kind : {"Superstars", "Moves", "Entrances"}) {
    std::vector<fs::path> dirs;
    for (fs::directory_iterator it(mods / ".svrmods" / kind, ec), end; !ec && it != end; it.increment(ec))
      dirs.push_back(it->path());
    ec.clear();
    std::sort(dirs.begin(), dirs.end());
    for (const auto &d : dirs) {
      if (fs::exists(d / "disabled", ec) || !fs::exists(d / "manifest.txt", ec))
        continue;
      const auto m = ReadFile(d / "manifest.txt");
      const std::string manifest = "\n" + std::string(m.begin(), m.end());
      std::vector<std::string> given;
      if (const size_t at = manifest.find("\npyro_bank="); at != std::string::npos) {
        const size_t from = at + 11;
        const std::string line = manifest.substr(from, manifest.find_first_of("\r\n", from) - from) + ",";
        std::string name;
        for (const char c : line) {
          if (c == ',') {
            if (const std::string bank = pyro_banks::Known(name); !bank.empty())
              given.push_back(bank);
            else if (!name.empty())
              BD_WARN("[pyro] {}: pyro_bank={} isn't one of the pyros' banks", rex::path_to_utf8(d.filename()), name);
            name.clear();
          } else if (c != ' ') {
            name += c;
          }
        }
      }
      for (fs::directory_iterator it(d / "superstar" / "entrance", ec), end; !ec && it != end; it.increment(ec)) {
        const std::string f = rex::path_to_utf8(it->path().filename());
        if (f.size() < 10 || f.rfind("GMEV_", 0) != 0 || !f.ends_with(".bin") ||
            f.find_first_not_of("0123456789", 5) != f.size() - 4)
          continue;
        const int number = atoi(f.c_str() + 5);
        auto banks = given.empty() ? pyro_banks::OfScript(ReadFile(it->path())) : given;
        if (number <= 0 || banks.empty())
          continue;
        std::string all;
        for (const auto &b : banks)
          all += (all.empty() ? "" : ", ") + b;
        BD_INFO("[pyro] added entrance {}: {}{}", number, all,
                banks.size() > pyro_banks::kMostBanks ? " (the first two loaded)" : "");
        g_pyro_banks.emplace(uint32_t(number), std::move(banks));
      }
      ec.clear();
    }
  }
}

}  // namespace

// The sound tables' owner takes a copy of one: r3 = the owner, r4 = the table (little-endian), r5 = its size.
extern "C" REX_FUNC(sub_82759160) {
  const u32 table = ctx.r4.u32, size = ctx.r5.u32;
  static std::once_flag s_scanned;
  if (REXCVAR_GET(wwe12_entrance_pyro_sound))
    std::call_once(s_scanned, ScanPyroBanks);
  if (g_pyro_banks.empty() || !table || size < 1024 || size > 0x400000) {
    __imp__sub_82759160(ctx, base);
    return;
  }
  const auto *p = static_cast<const u8 *>(bd::mem::try_translate(table, 1));
  if (!bd::mem::try_translate(table + size - 1, 1))
    p = nullptr;
  pyro_banks::Bytes bytes;
  if (p)
    bytes.assign(p, p + size);
  const int added = p ? pyro_banks::Add(bytes, g_pyro_banks) : 0;
  const u32 copy = added ? REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(bytes.size()), 0x10) : 0;
  void *to = copy ? bd::mem::try_translate(copy, 1) : nullptr;
  if (to) {
    std::memcpy(to, bytes.data(), bytes.size());
    ctx.r4.u64 = copy;
    ctx.r5.u64 = u32(bytes.size());
  }
  BD_INFO("[pyro] sound table of {} bytes: {} added entrance(s) in its list{}", size, to ? added : 0,
          added && !to ? " (no memory)" : "");
  __imp__sub_82759160(ctx, base);
  if (copy)
    REX_KERNEL_MEMORY()->SystemHeapFree(copy);  // (the game kept its own copy)
}
