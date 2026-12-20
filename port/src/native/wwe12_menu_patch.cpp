// WWE '12: the main menu's SHOP entry (the Xbox LIVE marketplace, dead today) becomes "EXIT"
// (string 45061, translated by the game into its five languages); choosing it closes the game
// (decide hook in wwe12_quit.cpp). Xbox LIVE keeps its own entry, labelled Online.
//
// The menu table lives raw in pac/menu/menu.pac, in two copies (two layouts of the same menus):
// a 16-byte header {1, record count, records kept in memory, ...}, then 0x74-byte big-endian
// records, the first being a root. Fields: +0x18 label string id, +0x30 page (1 = main menu),
// +0x34 record id. Only the label of SHOP's record changes.
//
// A real 8th entry was tried: appended to a table, the game loads it (once the kept-records count
// grows too) but numbers its list position by runs of same-page records, and the main menu
// screen lists its own entries anyway; records cannot move either (menus link by position:
// inserting one after SHOP broke the way back from sub-menus). Left for later.
//
// The patched file is built at startup from the player's own menu.pac into
// Documents\wwe12\patched and served over the original through the VFS overlay (never shipped).

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging/macros.h>

#include "wwe12_graphics_menu.h"
#include "wwe12_jukebox.h"
#include "wwe12_cpu_ai.h"

REXCVAR_DECLARE(bool, wwe12_quit_entry);
REXCVAR_DECLARE(bool, wwe12_graphics_menu);
REXCVAR_DECLARE(bool, wwe12_jukebox_menu);

namespace {

constexpr uint32_t kRecordSize = 0x74;
constexpr uint32_t kExitStringId = 45061;
constexpr uint32_t kShopStringId = 41035;

uint32_t Be32(const uint8_t *p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}
void SetBe32(uint8_t *p, uint32_t v) {
  p[0] = uint8_t(v >> 24);
  p[1] = uint8_t(v >> 16);
  p[2] = uint8_t(v >> 8);
  p[3] = uint8_t(v);
}

bool ReadGameFile(rex::filesystem::VirtualFileSystem *fs, const char *path,
                  std::vector<uint8_t> &out) {
  rex::filesystem::Entry *entry = fs->ResolvePath(path);
  if (!entry)
    return false;
  rex::filesystem::File *file = nullptr;
  if (entry->Open(rex::filesystem::FileAccess::kFileReadData, &file) != 0 || !file)
    return false;
  out.resize(entry->size());
  size_t read = 0;
  const bool ok = file->ReadSync(std::span<uint8_t>(out.data(), out.size()), 0, &read) == 0 &&
                  read == out.size();
  file->Destroy();
  return ok;
}

// OPTIONS > GRAPHICS in the game's menus (wwe12_graphics_menu, wwe12_graphics_menu.cpp): the
// IN-GAME MANUAL record (label 41184, kind 1 = a sub-menu; its entries are the records whose parent,
// +0x50, is its id, +0x34: TUTORIAL, ABILITIES, ATTRIBUTES and a hidden fourth, kind 7) keeps its
// sub-menu, whose three visible entries become DISPLAY / GRAPHICS / ADVANCED (labels
// kWwe12GraphicsNativeTabText + n), each linked to 1304 (the game's IN-GAME OPTIONS page, whose
// script is then replaced). Tested 2026-10-20: +0x30 is not the parent (it matched other records).
bool PatchGraphicsPages(std::vector<uint8_t> &d, size_t base) {
  const uint32_t count = Be32(&d[base + 4]);
  const size_t first = base + 0x10;
  if (first + size_t(count) * kRecordSize > d.size())
    return false;
  uint32_t manual = 0xFFFFFFFFu;
  for (uint32_t k = 0; k < count; ++k) {
    const uint8_t *r = &d[first + size_t(k) * kRecordSize];
    if (Be32(r + 0x18) == 41184 && Be32(r + 0x54) == 1)
      manual = Be32(r + 0x34);
  }
  if (manual == 0xFFFFFFFFu)
    return false;
  uint32_t n = 0;
  for (uint32_t k = 0; k < count && n < 3; ++k) {
    uint8_t *r = &d[first + size_t(k) * kRecordSize];
    if (Be32(r + 0x50) != manual || Be32(r + 0x54) != 5)
      continue;
    SetBe32(r + 0x18, kWwe12GraphicsNativeTabText + n);
    SetBe32(r + 0x6C, 1304);
    SetBe32(r + 0x70, 2);
    ++n;
  }
  // (2.0, Gameplay) the fourth: CPU AI (wwe12_cpu_ai.cpp). Kind 7 is a list's last entry (BALANCING's DAMAGE, the
  // main menu's SHOP...); this one (41033, link 1323) has the flags 0x130000 at +0x58 the visible ones lack (the
  // GRAPHICS list showed three entries): cleared, its label and link made the others'.
  if (n == 3 && Wwe12CpuAiMenuEnabled() && !Wwe12CpuAiInBalancing())  // (else under BALANCING, below)
    for (uint32_t k = 0; k < count; ++k) {
      uint8_t *r = &d[first + size_t(k) * kRecordSize];
      if (Be32(r + 0x50) != manual || Be32(r + 0x54) != 7)
        continue;
      SetBe32(r + 0x18, kWwe12CpuAiText);
      SetBe32(r + 0x58, 0);
      SetBe32(r + 0x6C, 1304);
      SetBe32(r + 0x70, 2);
      break;
    }
  return n == 3;
}

// (2.0, Gameplay) OPTIONS > GAMEPLAY > MATCH OPTIONS > BALANCING gets a 4th entry, CPU AI (wwe12_cpu_ai.cpp; user's
// wish of 2026-12-20, in place of the GRAPHICS one). BALANCING's three entries (A.I. REVERSALS, DAMAGE, GENERAL: parent
// BALANCING, page 46) are the table's last three records, in both tables of menu.pac: a record appended after them
// carries on their run of same-page records, and no record moves (the 2026-10 8th main-menu entry was inserted in
// the middle: every record after it moved, and B's way back broke). The free bytes after each table (0x188 / 0x1FC
// zeros before the next data) take it: the file keeps its size. The record: GENERAL's copied, label kWwe12CpuAiText,
// id = the count, kind 7 (a list's last; GENERAL becomes 5), link 1304 (the IN-GAME OPTIONS page, as GRAPHICS'
// entries: its script swapped, its Init opens the CPU screen); the header's count and both kept counts + 1 (the
// 8th-entry test: the game loads an appended record once the kept count grows too).
bool PatchBalancingEntry(std::vector<uint8_t> &d, size_t base) {
  const uint32_t count = Be32(&d[base + 4]);
  if (count < 4)
    return false;
  const size_t end = base + 0x10 + size_t(count) * kRecordSize;
  if (end + kRecordSize > d.size())
    return false;
  const uint8_t *last[3] = {&d[end - 3 * kRecordSize], &d[end - 2 * kRecordSize], &d[end - kRecordSize]};
  const uint32_t parent = Be32(last[2] + 0x50), page = Be32(last[2] + 0x30);
  for (const uint8_t *r : last)
    if (Be32(r + 0x50) != parent || Be32(r + 0x30) != page)
      return false;
  if (Be32(last[0] + 0x54) != 5 || Be32(last[1] + 0x54) != 5 || Be32(last[2] + 0x54) != 7)
    return false;
  bool balancing = false;  // (the parent is BALANCING: label 41143, a sub-menu)
  for (uint32_t k = 0; k < count && !balancing; ++k) {
    const uint8_t *r = &d[base + 0x10 + size_t(k) * kRecordSize];
    balancing = Be32(r + 0x34) == parent && Be32(r + 0x18) == 41143 && Be32(r + 0x54) == 1;
  }
  if (!balancing || Be32(last[2] + 0x34) != count - 1)
    return false;
  for (size_t k = end; k < end + kRecordSize; ++k)
    if (d[k] != 0)
      return false;  // (no free room after the table: left as it is)
  std::memcpy(&d[end], last[2], kRecordSize);
  uint8_t *r = &d[end];
  SetBe32(r + 0x18, kWwe12CpuAiText);
  SetBe32(r + 0x34, count);
  SetBe32(r + 0x54, 7);
  SetBe32(r + 0x6C, 1304);
  SetBe32(r + 0x70, 2);
  SetBe32(&d[end - kRecordSize + 0x54], 5);  // (GENERAL: no longer the last)
  SetBe32(&d[base + 4], count + 1);
  SetBe32(&d[base + 8], Be32(&d[base + 8]) + 1);
  SetBe32(&d[base + 12], Be32(&d[base + 12]) + 1);
  return true;
}

// OPTIONS > JUKEBOX (wwe12_jukebox_menu, wwe12_jukebox.cpp): the OPTIONS menu's CREDITS record
// (label 41039, kind 5 = a screen, link 1315) becomes JUKEBOX (label kWwe12JukeboxText), linked to
// 1304 like the GRAPHICS pages: the game's IN-GAME OPTIONS page, whose script is then replaced.
bool PatchJukeboxEntry(std::vector<uint8_t> &d, size_t base) {
  const uint32_t count = Be32(&d[base + 4]);
  const size_t first = base + 0x10;
  if (first + size_t(count) * kRecordSize > d.size())
    return false;
  for (uint32_t k = 0; k < count; ++k) {
    uint8_t *r = &d[first + size_t(k) * kRecordSize];
    if (Be32(r + 0x18) != 41039 || Be32(r + 0x54) != 5)
      continue;
    SetBe32(r + 0x18, kWwe12JukeboxText);
    SetBe32(r + 0x6C, 1304);
    SetBe32(r + 0x70, 2);
    return true;
  }
  return false;
}

// Relabels the main menu's SHOP record of the table whose header is at 'base'.
bool RelabelShop(std::vector<uint8_t> &d, size_t base) {
  const uint32_t count = Be32(&d[base + 4]);
  const size_t first = base + 0x10;
  bool found = false;
  if (first + size_t(count) * kRecordSize > d.size())
    return false;
  for (uint32_t k = 0; k < count; ++k) {
    uint8_t *r = &d[first + size_t(k) * kRecordSize];
    if (REXCVAR_GET(wwe12_quit_entry) && Be32(r + 0x30) == 1 && Be32(r + 0x18) == kShopStringId) {
      SetBe32(r + 0x18, kExitStringId);
      found = true;
    }
  }
  return found;
}

}  // namespace

// Called once the game device and the mods overlay are mounted.
void Wwe12MountMenuPatch(rex::filesystem::VirtualFileSystem *fs, const std::string &game_device,
                         const std::filesystem::path &user_root) {
  const bool native_graphics = REXCVAR_GET(wwe12_graphics_menu);
  const bool jukebox = REXCVAR_GET(wwe12_jukebox_menu);
  if ((!REXCVAR_GET(wwe12_quit_entry) && !native_graphics && !jukebox) || user_root.empty())
    return;
  std::vector<uint8_t> d;
  if (!ReadGameFile(fs, "game:\\pac\\menu\\menu.pac", d)) {
    REXLOG_WARN("Menu : pac\\menu\\menu.pac illisible, pas d'entrée QUITTER");
    return;
  }
  // Each table starts with the header {1, count} followed by the root and the PLAY record
  // (page 1, id 1, label 41001).
  int patched = 0;
  for (size_t p = 0; p + 0x10 + 2 * kRecordSize <= d.size(); p += 4) {
    if (Be32(&d[p]) != 1)
      continue;
    const uint8_t *play = &d[p + 0x10 + kRecordSize];
    if (Be32(play + 0x18) != 41001 || Be32(play + 0x30) != 1 || Be32(play + 0x34) != 1)
      continue;
    const uint32_t count = Be32(&d[p + 4]);
    if (count < 8 || count > 4096)
      continue;
    if (RelabelShop(d, p))
      ++patched;
    if (native_graphics && PatchGraphicsPages(d, p)) {
      ++patched;
      REXLOG_INFO("Menu : OPTIONS > GRAPHICS dans les menus du jeu (table à 0x{:X})", p);
    }
    if (native_graphics && Wwe12CpuAiMenuEnabled() && Wwe12CpuAiInBalancing() && PatchBalancingEntry(d, p)) {
      ++patched;
      REXLOG_INFO("Menu : BALANCING gets a 4th entry, CPU AI (table at 0x{:X}, now {} records)", p, Be32(&d[p + 4]));
    }
    if (jukebox && PatchJukeboxEntry(d, p)) {
      ++patched;
      REXLOG_INFO("Menu : OPTIONS > CREDITS devient JUKEBOX (table à 0x{:X})", p);
    }
    p += size_t(count) * kRecordSize;
  }
  if (!patched) {
    REXLOG_WARN("Menu : entrée SHOP introuvable dans menu.pac, pas d'entrée QUITTER");
    return;
  }
  const std::filesystem::path dir = user_root / "patched";
  std::error_code ec;
  std::filesystem::create_directories(dir / "pac" / "menu", ec);
  {
    std::ofstream f(dir / "pac" / "menu" / "menu.pac", std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char *>(d.data()), std::streamsize(d.size()));
    if (!f) {
      REXLOG_WARN("Menu : impossible d'écrire {}", rex::path_to_utf8(dir / "pac" / "menu" / "menu.pac"));
      return;
    }
  }
  auto overlay = std::make_unique<rex::filesystem::HostPathDevice>(game_device, dir, true);
  if (!overlay->Initialize() || !fs->RegisterOverlay(game_device, std::move(overlay))) {
    REXLOG_WARN("Menu : impossible de servir le menu.pac modifié");
    return;
  }
  REXLOG_INFO("Menu : SHOP devient QUITTER ({} table(s))", patched);
}
