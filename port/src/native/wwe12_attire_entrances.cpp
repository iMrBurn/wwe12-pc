// An entrance per attire for the game's superstars (2.0, stage 2, lot 1, 2026-12-21; the idea is Kaiko's,
// MIT, credit in THIRD_PARTY.md). attire_entrances.bin, next to the save folder (the user data root), holds whole
// entrance blocks per (superstar, attire); at a match's start each place whose superstar wears an attire with a block
// gets it. The save is never touched: without the file nothing changes.
//
// Read 2026-12-21: sub_828C7EC0(manager) copies each place's profile entrance block (profile + 464, 280 bytes:
// defaults, music, video, entrance, champion's, multi-title's, a created entrance's parts) to S = manager + 36 +
// place x 280. In mode 6 (CREATE AN ENTRANCE's preview, *(0x8317C850 + 12460)) it copies the editor's block and sets
// manager + 4; in mode 2 it puts the defaults back (values = defaults, created entrance off). The place's superstar:
// sub_8267CD30(sub_823F8270(place)) + 16 = id x 100 + attire x 10 + kind (51200 none).
//
// File: "AEN1", u32 count (LE), then per record u16 id (LE), u8 attire (1-4), u8 0, 280 bytes as in guest memory.
// Lot 1 has no menu: a test cvar writes one record (John Cena 139, attire 2: his champion's entrance as his
// entrance) to prove the match side.

#include <rex/cvar.h>
#include <rex/ppc/func.h>
#include <rex/runtime.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <utility>
#include <vector>

#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_attire_entrances_test, false, "WWE12",
                    "Test (2.0, entrance per attire): John Cena in attire 2 gets his champion's entrance as his "
                    "entrance (written to attire_entrances.bin).");

REXCVAR_DEFINE_INT32(wwe12_attire_entrances_edit, 0, "WWE12",
                     "Test (2.0, entrance per attire, lot 2a): CREATE AN ENTRANCE edits John Cena's entrance for this "
                     "attire (1-4; 0 = the game's), kept in attire_entrances.bin; his save keeps its own.");

namespace {
namespace fs = std::filesystem;
constexpr uint32_t kBlock = 280;
using Block = std::array<uint8_t, kBlock>;
using Records = std::map<std::pair<uint32_t, uint32_t>, Block>;  // (id, attire 1-4) -> block

fs::path File() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "attire_entrances.bin";
}

Records Load(const fs::path &p) {
  Records r;
  std::ifstream f(p, std::ios::binary);
  char magic[4] = {};
  uint32_t n = 0;
  if (!f.read(magic, 4) || std::memcmp(magic, "AEN1", 4) || !f.read(reinterpret_cast<char *>(&n), 4))
    return r;
  for (uint32_t i = 0; i < n && i < 4096; ++i) {
    uint8_t head[4];
    Block b;
    if (!f.read(reinterpret_cast<char *>(head), 4) || !f.read(reinterpret_cast<char *>(b.data()), kBlock))
      break;
    const uint32_t id = head[0] | (head[1] << 8), attire = head[2];
    if (attire >= 1 && attire <= 4)
      r[{id, attire}] = b;
  }
  return r;
}

bool Save(const fs::path &p, const Records &r) {
  const fs::path tmp = p.string() + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    const uint32_t n = uint32_t(r.size());
    f.write("AEN1", 4);
    f.write(reinterpret_cast<const char *>(&n), 4);
    for (const auto &[k, b] : r) {
      const uint8_t head[4] = {uint8_t(k.first), uint8_t(k.first >> 8), uint8_t(k.second), 0};
      f.write(reinterpret_cast<const char *>(head), 4);
      f.write(reinterpret_cast<const char *>(b.data()), kBlock);
    }
    if (!f)
      return false;
  }
  std::error_code ec;
  fs::rename(tmp, p, ec);
  return !ec;
}
// ---- Editing an attire's entrance (lot 2a) ----
// Read 2026-12-21: sub_829EC6E0(screen, kind, superstar) builds CREATE AN ENTRANCE's edit screen for a superstar
// (+4732), before anything is read from his profile; sub_829ED2D0(screen) writes the edit into his profile
// (sub_82685CD8(id) + 464: the block, a created entrance's flag +195, USER PLAYLIST's name +200) when leaving with the
// changes; sub_829EDBD0 tears the screen down (every way out). The swap: at the build his profile's block (P0) is kept
// (here and in attire_entrances_edit.bin) and the attire's block, if any, put in; after the write the profile's block
// goes to attire_entrances.bin and P0 back; at the tear-down P0 back in any case. So the save never keeps an attire's
// block: a save written while editing would (none seen: the game saves after leaving), and a crash while editing
// leaves the marker file, put back at the next edit screen or match.
struct Swap {
  bool on = false;
  uint32_t id = 0, attire = 0, profile = 0;
  Block p0{};
};
Swap g_swap;

fs::path EditMarker() {
  const fs::path f = File();
  return f.empty() ? f : f.parent_path() / "attire_entrances_edit.bin";
}
}  // namespace

REX_EXTERN(__imp__sub_82685CD8);
namespace {
uint32_t Profile(const PPCContext &ctx, uint8_t *base, uint32_t id) {
  PPCContext x = ctx;
  x.r3.u64 = id;
  __imp__sub_82685CD8(x, base);
  return x.r3.u32;
}
void PutBlock(uint32_t va, const Block &b) {
  for (uint32_t i = 0; i < kBlock; ++i)
    bd::mem::store<uint8_t>(va + i, b[i]);
}
Block GetBlock(uint32_t va) {
  Block b;
  for (uint32_t i = 0; i < kBlock; ++i)
    b[i] = bd::mem::load<uint8_t>(va + i);
  return b;
}
// A marker left by a crash while editing: its superstar's block put back.
void Recover(const PPCContext &ctx, uint8_t *base) {
  if (g_swap.on)
    return;
  const fs::path m = EditMarker();
  std::error_code ec;
  if (m.empty() || !fs::exists(m, ec))
    return;
  std::ifstream f(m, std::ios::binary);
  uint8_t head[4] = {};
  Block b;
  if (f.read(reinterpret_cast<char *>(head), 4) && f.read(reinterpret_cast<char *>(b.data()), kBlock)) {
    const uint32_t id = head[0] | (head[1] << 8);
    if (const uint32_t p = Profile(ctx, base, id)) {
      PutBlock(p + 464, b);
      REXLOG_WARN("[attire entrances] superstar {}: his own entrance put back (left by an edit cut short)", id);
    }
  }
  f.close();
  fs::remove(m, ec);
}
void EndSwap(bool keep, const char *why) {
  if (!g_swap.on)
    return;
  if (keep) {
    const fs::path path = File();
    Records records = Load(path);
    records[{g_swap.id, g_swap.attire}] = GetBlock(g_swap.profile + 464);
    const auto &b = records[{g_swap.id, g_swap.attire}];
    if (!Save(path, records))
      REXLOG_WARN("[attire entrances] {} not written", path.string());
    else
      REXLOG_INFO("[attire entrances] superstar {} attire {} saved: music {} video {} entrance {}", g_swap.id,
                  g_swap.attire, (b[12] << 8) | b[13], (b[14] << 8) | b[15], (b[16] << 8) | b[17]);
  }
  PutBlock(g_swap.profile + 464, g_swap.p0);
  g_swap.on = false;
  std::error_code ec;
  fs::remove(EditMarker(), ec);
  REXLOG_INFO("[attire entrances] superstar {}: his own entrance back in his profile ({})", g_swap.id, why);
}
}  // namespace

REX_EXTERN(__imp__sub_829EC6E0);
REX_EXTERN(__imp__sub_829ED2D0);
REX_EXTERN(__imp__sub_829EDBD0);

namespace {
// Start the swap for an edit screen of superstar `id` (kind 3 = a team's: left alone).
void StartSwap(const PPCContext &in, uint8_t *base, const char *screen, uint32_t kind, uint32_t id) {
  Recover(in, base);
  const uint32_t attire = uint32_t(REXCVAR_GET(wwe12_attire_entrances_edit));
  REXLOG_INFO("[attire entrances] {} edit screen built: kind {} superstar {} (test attire {})", screen, kind, id, attire);
  // (2a: John Cena only, a test; 2b gives the choice)
  if (g_swap.on || attire < 1 || attire > 4 || id != 139 || kind == 3)
    return;
  const uint32_t p = Profile(in, base, id);
  if (!p)
    return;
  const Block p0 = GetBlock(p + 464);
  const fs::path m = EditMarker();
  if (m.empty())
    return;
  std::ofstream f(m, std::ios::binary | std::ios::trunc);
  const uint8_t head[4] = {uint8_t(id), uint8_t(id >> 8), uint8_t(attire), 0};
  f.write(reinterpret_cast<const char *>(head), 4);
  f.write(reinterpret_cast<const char *>(p0.data()), kBlock);
  f.close();
  if (!f) {
    REXLOG_WARN("[attire entrances] marker not written: superstar {} edited as the game does", id);
    return;
  }
  g_swap = {true, id, attire, p, p0};
  const Records records = Load(File());
  const auto it = records.find({id, attire});
  if (it != records.end())
    PutBlock(p + 464, it->second);
  REXLOG_INFO("[attire entrances] editing superstar {} attire {} ({})", id, attire,
              it != records.end() ? "its own entrance" : "from his entrance");
}
}  // namespace

// ADVANCED CREATION's screen: sub_829EC6E0(screen, kind, superstar); written by sub_829ED2D0; torn down by
// sub_829EDBD0.
extern "C" REX_FUNC(sub_829EC6E0) {
  StartSwap(ctx, base, "ADVANCED", ctx.r4.u32, ctx.r5.u32);
  __imp__sub_829EC6E0(ctx, base);
}

extern "C" REX_FUNC(sub_829ED2D0) {
  REXLOG_INFO("[attire entrances] ADVANCED edit written to superstar {}'s profile",
              bd::mem::load<uint32_t>(ctx.r3.u32 + 4732));
  __imp__sub_829ED2D0(ctx, base);
  EndSwap(true, "edit saved");
}

extern "C" REX_FUNC(sub_829EDBD0) {
  REXLOG_INFO("[attire entrances] ADVANCED edit screen closed");
  EndSwap(false, "edit screen closed");
  __imp__sub_829EDBD0(ctx, base);
}

// EASY CREATION's screen (read 2026-12-21, the second test): sub_829F04F0(screen, kind +76 (3 a team), +80, superstar
// +84), its sub_829F14C8 writes the profile's music / video / entrance numbers (+195 cleared), torn down by
// sub_829F0678.
REX_EXTERN(__imp__sub_829F04F0);
REX_EXTERN(__imp__sub_829F14C8);
REX_EXTERN(__imp__sub_829F0678);
extern "C" REX_FUNC(sub_829F04F0) {
  StartSwap(ctx, base, "EASY", ctx.r4.u32, ctx.r6.u32);
  __imp__sub_829F04F0(ctx, base);
}

extern "C" REX_FUNC(sub_829F14C8) {
  REXLOG_INFO("[attire entrances] EASY edit written to superstar {}'s profile", bd::mem::load<uint32_t>(ctx.r3.u32 + 84));
  __imp__sub_829F14C8(ctx, base);
  EndSwap(true, "edit saved");
}

extern "C" REX_FUNC(sub_829F0678) {
  REXLOG_INFO("[attire entrances] EASY edit screen closed");
  EndSwap(false, "edit screen closed");
  __imp__sub_829F0678(ctx, base);
}

REX_EXTERN(__imp__sub_828C7EC0);
REX_EXTERN(__imp__sub_823F8270);
REX_EXTERN(__imp__sub_8267CD30);

extern "C" REX_FUNC(sub_828C7EC0) {
  const PPCContext in = ctx;
  Recover(in, base);
  __imp__sub_828C7EC0(ctx, base);
  const uint32_t manager = in.r3.u32;
  const uint32_t mode = bd::mem::load<uint32_t>(0x8317C850u + 12460);
  if (!manager || mode == 6 || mode == 2 || bd::mem::load<uint32_t>(manager + 4))
    return;  // (CREATE AN ENTRANCE's preview, the defaults mode: the game's)
  const fs::path path = File();
  if (path.empty())
    return;
  std::error_code ec;
  const bool test = REXCVAR_GET(wwe12_attire_entrances_test);
  if (!test && !fs::exists(path, ec))
    return;
  Records records = Load(path);
  bool changed = false;
  for (uint32_t place = 0; place < 6; ++place) {
    PPCContext x = in;
    x.r3.u64 = place;
    __imp__sub_823F8270(x, base);
    __imp__sub_8267CD30(x, base);
    if (!x.r3.u32)
      continue;
    const uint32_t key = bd::mem::load<uint32_t>(x.r3.u32 + 16);
    if (key == 51200)
      continue;
    const uint32_t id = key / 100, attire = (key % 100) / 10 + 1;
    const uint32_t s = manager + 36 + place * kBlock;
    if (test && id == 139 && attire == 2 && !records.count({id, attire})) {
      Block b;
      for (uint32_t i = 0; i < kBlock; ++i)
        b[i] = bd::mem::load<uint8_t>(s + i);
      b[16] = b[18];  // (S + 16 the entrance <- S + 18 the champion's, big-endian u16)
      b[17] = b[19];
      records[{id, attire}] = b;
      changed = true;
      REXLOG_INFO("[attire entrances] test: John Cena attire 2 -> entrance {} written", (b[16] << 8) | b[17]);
    }
    const auto it = records.find({id, attire});
    if (it == records.end())
      continue;
    for (uint32_t i = 0; i < kBlock; ++i)
      bd::mem::store<uint8_t>(s + i, it->second[i]);
    const auto &b = it->second;
    REXLOG_INFO("[attire entrances] place {}: superstar {} attire {}: music {} video {} entrance {} champion {}{}",
                place, id, attire, (b[12] << 8) | b[13], (b[14] << 8) | b[15], (b[16] << 8) | b[17],
                (b[18] << 8) | b[19], b[195] ? " (created entrance)" : "");
  }
  if (changed && !Save(path, records))
    REXLOG_WARN("[attire entrances] {} not written", path.string());
}
