// Paint Tool: 10 pages of 20 logos (200 instead of 20). After Kaiko's SvR 2011 PC port (paint_pages.cpp, MIT: the idea
// and the method - the game only ever sees a normal 20-slot .pt, page 1 is the real file, pages 2-10 live beside it).
// Study and proofs: docs/etude_slots_caw_logos_2_0.md (sections 7-14). Our code, written from WWE '12's own functions.
//
// - The .pt (0x64582C bytes, not compressed, big-endian): header 02A78E9A 00000003, 20 slots of 0x50468, a last word
//   = 0x02A78E9A + 3 + the sum of the 20 slot sums. A slot's sum (at +0x50464) is sub_82A57078's (SlotSum below,
//   checked on every slot of a real .pt and by tools/dev/pt_check.py).
// - Pages 2-10: <user root>\B13EBABEBABEBABE\54510890\paint\pNN_sMM.bin, one raw slot per used slot (NN 02-10, MM
//   01-20), no file = empty slot. The Mod Maker's LOGOS page writes the same files (port/src/modmaker/logos.h).
// - The .pt's four storage tasks are only ever used for the .pt (genre r4 = 1): open sub_82584FA0, read sub_825850E8,
//   write sub_826280E8, close sub_82585048. On pages 2-10 they are ours: the read fills the buffer with the page, the
//   write stores the page's slots, open / close do nothing; each ends as a real task that worked (+32 done = 1, +36
//   ok = 1, +40 = +44 = 0: the storage class's vt+8 / +12 / +16 / +20, vtable 0x8205C280). The real .pt is never
//   opened then.
// - LB / RB turn the page only in the GRID (its own update sub_82905738 ran just now, the grid idle, the Paint Tool's
//   manager idle: state +28 == 0). In the logo editor LB / RB are the game's UNDO / REDO (user's pass, 2026-12-18) and
//   are never touched. The page turn: the page left is stored (page 1 changed: the real .pt written by us - a dated
//   copy in SaveBackups first, sums checked before and after, a .tmp then renamed; the user's choice (a), 2026-12-18;
//   if any check fails the page does not change and nothing is touched), the new page copied into the manager's blob
//   (PTM+104), then state 34: the game rebuilds the 20 thumbnails itself (34 -> 35 -> 0).
// - Every other reader of the logos (the Created Superstar's logo list...) goes through the same read: it gets the page
//   last shown in the Paint Tool.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_paint_pages, true, "WWE12",
                    "Paint Tool: 10 pages of 20 logos (LB / RB in the logo grid). Page 1 is the game's own file, "
                    "pages 2-10 are kept beside the save (paint folder). Idea after Kaiko's SvR 2011 PC port.");

namespace fs = std::filesystem;

namespace {
constexpr u32 kSlots = 20, kSlot = 0x50468, kBlob = 0x64582C, kMagic = 0x02A78E9Au, kVersion = 3;
constexpr u32 kSumAt = 0x50464, kTrailer = 8 + kSlots * kSlot;
constexpr int kPages = 10;
constexpr u16 kPadLb = 0x0100, kPadRb = 0x0200;

fs::path g_root;                 // the user data root (Documents\wwe12 or the test folder)
std::atomic<int> g_page{1};      // the page shown (1-10)
std::atomic<int> g_request{0};   // LB / RB asked in the grid: -1 / +1
std::atomic<u32> g_ptm{0};       // the Paint Tool's manager (sub_82911BE0's this)
std::atomic<double> g_ptm_t{0};
std::atomic<u32> g_grid{0};      // the grid (sub_82905738's this): read fresh, it changes at each return to the grid
std::atomic<double> g_grid_t{0};
std::mutex g_io;
// State 34 frees the 20 thumbnail textures and makes new ones (sub_82910B20), but the grid's screen still draws the old
// ones (white, 2026-12-18 test): the game's DELETE (sub_829052E0) calls sub_829086C0(screen, 1, 0) after its rebuild,
// screen = sub_82A27208(*0x8324DF54) (= its +8). Done here too once the manager is back at 0.
std::atomic<bool> g_rebind{false};
constexpr u32 kPaintGlobal = 0x8324DF54;

double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
u32 Be32(const u8 *p) { return u32(p[0]) << 24 | u32(p[1]) << 16 | u32(p[2]) << 8 | p[3]; }
u32 Be16(const u8 *p) { return u32(p[0]) << 8 | p[1]; }
void PutBe32(u8 *p, u32 v) {
  for (int i = 0; i < 4; ++i)
    p[i] = u8(v >> (24 - 8 * i));
}

// sub_82A57078: a slot's sum (the slot's id for a Created Superstar's logo).
u32 SlotSum(const u8 *s) {
  u32 sum = 0;
  for (u32 i = 56; i < 64; ++i)
    sum += u32(int32_t(int8_t(s[i])));
  for (u32 o : {0u, 4u, 8u, 12u, 16u, 20u, 24u, 28u, 32u, 36u, 64u, 68u})
    sum += Be32(s + o);
  for (u32 o = 72; o < 72 + 0x40000; o += 4)  // the 256 x 256 ARGB canvas
    sum += Be32(s + o);
  const u8 *t = s + 0x40048;  // the 8-bit TGA: header, palette, pixels
  for (u32 i : {0u, 1u, 2u, 7u, 16u, 17u})
    sum += t[i];
  for (u32 i : {3u, 5u, 8u, 10u, 12u, 14u, 18u})
    sum += Be16(t + i);
  for (u32 o = 20; o < 20 + 1024; o += 4)
    sum += Be32(t + o);
  for (u32 i = 0; i < 65536; ++i)
    sum += t[1044 + i];
  const u8 *z = s + 0x5045C;  // the date
  sum += Be16(z);
  for (u32 i = 2; i < 8; ++i)
    sum += z[i];
  return sum;
}
u8 *SlotOf(std::vector<u8> &b, u32 k) { return b.data() + 8 + k * kSlot; }
bool Used(const u8 *s) { return Be32(s) != 0; }
void EmptySlot(u8 *s) {  // as the game empties one (sub_82930630: cleared, +8 = 3)
  std::memset(s, 0, kSlot);
  PutBe32(s + 8, 3);
  PutBe32(s + kSumAt, SlotSum(s));
}
// The sums and the last word made right (a copy of the game's blob: the game sums a slot again only when it saves).
void FixBlob(std::vector<u8> &b) {
  PutBe32(b.data(), kMagic);
  PutBe32(b.data() + 4, kVersion);
  u32 total = kMagic + kVersion;
  for (u32 k = 0; k < kSlots; ++k) {
    u8 *s = SlotOf(b, k);
    PutBe32(s + kSumAt, SlotSum(s));
    total += Be32(s + kSumAt);
  }
  PutBe32(b.data() + kTrailer, total);
}
bool CheckBlob(std::vector<u8> &b) {
  if (b.size() != kBlob || Be32(b.data()) != kMagic || Be32(b.data() + 4) != kVersion)
    return false;
  u32 total = kMagic + kVersion;
  for (u32 k = 0; k < kSlots; ++k) {
    const u8 *s = SlotOf(b, k);
    if (SlotSum(s) != Be32(s + kSumAt))
      return false;
    total += Be32(s + kSumAt);
  }
  return Be32(b.data() + kTrailer) == total;
}

fs::path SaveDir() { return g_root / "B13EBABEBABEBABE" / "54510890"; }
fs::path PtFile() { return SaveDir() / "00000001" / "00PaintTool.pt" / "SaveData.Dat"; }
fs::path PageFile(int page, u32 k) {
  char name[32];
  snprintf(name, sizeof(name), "p%02d_s%02u.bin", page, k + 1);
  return SaveDir() / "paint" / name;
}
bool ReadFile(const fs::path &p, std::vector<u8> &out) {
  std::ifstream f(p, std::ios::binary);
  if (!f)
    return false;
  out.assign(std::istreambuf_iterator<char>(f), {});
  return true;
}
bool WriteSafe(const fs::path &p, const u8 *data, size_t n) {  // a .tmp, then renamed over the file
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  fs::path tmp = p;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f.write(reinterpret_cast<const char *>(data), std::streamsize(n)))
      return false;
  }
  fs::rename(tmp, p, ec);
  if (ec) {
    BD_WARN("[paint pages] {} : renommage impossible ({})", p.string(), ec.message());
    fs::remove(tmp, ec);
    return false;
  }
  return true;
}

// Page `page` as a 20-slot .pt image. Page 1: the real file. Pages 2-10: the page's files (a file of the wrong size or
// sum is shown empty, said in the log, left as it is).
bool BuildPage(int page, std::vector<u8> &b) {
  if (page == 1) {
    if (!ReadFile(PtFile(), b) || b.size() != kBlob) {
      BD_WARN("[paint pages] page 1 : {} illisible", PtFile().string());
      return false;
    }
    return true;
  }
  b.assign(kBlob, 0);
  int used = 0;
  for (u32 k = 0; k < kSlots; ++k) {
    u8 *s = SlotOf(b, k);
    std::vector<u8> f;
    if (ReadFile(PageFile(page, k), f)) {
      if (f.size() == kSlot && SlotSum(f.data()) == Be32(f.data() + kSumAt)) {
        std::memcpy(s, f.data(), kSlot);
        ++used;
        continue;
      }
      BD_WARN("[paint pages] {} : taille {} ou somme fausse, place montree vide (fichier laisse tel quel)",
              PageFile(page, k).filename().string(), f.size());
    }
    EmptySlot(s);
  }
  FixBlob(b);
  BD_INFO("[paint pages] page {} lue : {} logo(s)", page, used);
  return true;
}

// The game's blob (`guest`, 0x64582C bytes) stored as page `page`. Page 1: written only if it differs from the file,
// a dated copy in SaveBackups first, the sums checked before and after. False: nothing could be stored (the caller
// keeps the page).
bool StorePage(int page, const u8 *guest) {
  std::vector<u8> b(guest, guest + kBlob);
  if (page == 1) {
    std::vector<u8> disk;
    if (ReadFile(PtFile(), disk) && disk == b)
      return true;  // unchanged
    FixBlob(b);
    if (!CheckBlob(b)) {
      BD_WARN("[paint pages] page 1 : sommes fausses apres calcul, rien n'est ecrit");
      return false;
    }
    if (!disk.empty()) {
      char stamp[32];
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      localtime_s(&tm, &t);
      std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &tm);
      const fs::path dir = g_root / "SaveBackups" / (std::string("paint_page1_") + stamp);
      std::error_code ec;
      fs::create_directories(dir, ec);
      fs::copy_file(PtFile(), dir / "SaveData.Dat", fs::copy_options::overwrite_existing, ec);
      if (ec) {
        BD_WARN("[paint pages] page 1 : copie de sauvegarde impossible ({}), rien n'est ecrit", ec.message());
        return false;
      }
    }
    if (!WriteSafe(PtFile(), b.data(), b.size())) {
      BD_WARN("[paint pages] page 1 : ecriture impossible, le fichier du jeu n'a pas change");
      return false;
    }
    std::vector<u8> back;
    if (!ReadFile(PtFile(), back) || !CheckBlob(back)) {
      BD_WARN("[paint pages] page 1 : relecture FAUSSE apres ecriture (copie dans SaveBackups)");
      return false;
    }
    BD_INFO("[paint pages] page 1 enregistree dans le fichier du jeu (copie avant dans SaveBackups)");
    return true;
  }
  FixBlob(b);
  int used = 0;
  bool ok = true;
  for (u32 k = 0; k < kSlots; ++k) {
    const u8 *s = SlotOf(b, k);
    std::error_code ec;
    if (Used(s)) {
      ok &= WriteSafe(PageFile(page, k), s, kSlot);
      ++used;
    } else {
      fs::remove(PageFile(page, k), ec);
    }
  }
  BD_INFO("[paint pages] page {} enregistree : {} logo(s){}", page, used, ok ? "" : " (une ecriture a echoue)");
  return ok;
}

bool Ours(u32 kind) { return REXCVAR_GET(wwe12_paint_pages) && kind == 1 && g_page.load() >= 2 && !g_root.empty(); }
void Done(u32 obj) {  // a storage task ended, as one that worked
  bd::mem::store<u32>(obj + 44, 0);
  bd::mem::store<u32>(obj + 32, 1);
  bd::mem::store<u32>(obj + 36, 1);
  bd::mem::store<u32>(obj + 40, 0);
}
}  // namespace

// ---- the .pt's storage tasks (pages 2-10: ours)
REX_EXTERN(__imp__sub_82584FA0);
extern "C" REX_FUNC(sub_82584FA0) {  // open / create (r8 = size or 0)
  if (Ours(ctx.r4.u32) && (ctx.r8.u32 == kBlob || ctx.r8.u32 == 0)) {
    Done(ctx.r3.u32);
    return;
  }
  __imp__sub_82584FA0(ctx, base);
}
REX_EXTERN(__imp__sub_825850E8);
extern "C" REX_FUNC(sub_825850E8) {  // read (r5 = buffer, r6 = size)
  if (Ours(ctx.r4.u32) && ctx.r6.u32 == kBlob && ctx.r5.u32) {
    std::lock_guard<std::mutex> lock(g_io);
    std::vector<u8> b;
    if (BuildPage(g_page.load(), b))
      std::memcpy(bd::mem::at<u8>(ctx.r5.u32), b.data(), kBlob);
    Done(ctx.r3.u32);
    return;
  }
  __imp__sub_825850E8(ctx, base);
}
REX_EXTERN(__imp__sub_826280E8);
extern "C" REX_FUNC(sub_826280E8) {  // write (r5 = buffer, r6 = size)
  if (Ours(ctx.r4.u32) && ctx.r6.u32 == kBlob && ctx.r5.u32) {
    std::lock_guard<std::mutex> lock(g_io);
    StorePage(g_page.load(), bd::mem::at<u8>(ctx.r5.u32));
    Done(ctx.r3.u32);
    return;
  }
  if (ctx.r4.u32 == 1 && ctx.r6.u32 == kBlob && REXCVAR_GET(wwe12_paint_pages))
    BD_INFO("[paint pages] page 1 : le jeu enregistre les logos dans son propre fichier");
  __imp__sub_826280E8(ctx, base);
}
REX_EXTERN(__imp__sub_82585048);
extern "C" REX_FUNC(sub_82585048) {  // close
  if (Ours(ctx.r4.u32)) {
    Done(ctx.r3.u32);
    return;
  }
  __imp__sub_82585048(ctx, base);
}

// ---- the grid and the page turn
u32 Wwe12PaintGrid(double *age) {  // (wwe12_paint_probe.cpp)
  *age = Now() - g_grid_t.load();
  return g_grid.load();
}
u32 Wwe12PaintManager(double *age) {
  *age = Now() - g_ptm_t.load();
  return g_ptm.load();
}
int Wwe12PaintPage() { return g_page.load(); }
void Wwe12PaintProbeTick(u32 ptm);  // (wwe12_paint_probe.cpp)
void Wwe12PaintLabelTick();          // (below)

REX_EXTERN(__imp__sub_82905738);
extern "C" REX_FUNC(sub_82905738) {  // the grid's own update
  g_grid = ctx.r3.u32;
  g_grid_t = Now();
  Wwe12PaintLabelTick();
  __imp__sub_82905738(ctx, base);
}

namespace {
bool GridIdle(u32 ptm) {
  double age = 0;
  const u32 grid = Wwe12PaintGrid(&age);
  if (!grid || age > 0.1 || !ptm || bd::mem::try_load<u32>(ptm + 28) != 0)
    return false;
  const u32 gs = bd::mem::try_load<u32>(grid + 284);
  return gs == 0 || gs == 4;
}
void TurnPage(u32 ptm, int step) {
  const u32 blob = bd::mem::try_load<u32>(ptm + 104);
  if (!blob) {
    BD_WARN("[paint pages] pas de blob en PTM+104 : page inchangee");
    return;
  }
  const int from = g_page.load();
  const int to = (from - 1 + step + kPages) % kPages + 1;
  std::lock_guard<std::mutex> lock(g_io);
  if (!StorePage(from, bd::mem::at<u8>(blob))) {
    BD_WARN("[paint pages] la page {} n'a pas pu etre enregistree : on reste sur la page {}", from, from);
    return;
  }
  std::vector<u8> b;
  if (!BuildPage(to, b) || !CheckBlob(b)) {
    BD_WARN("[paint pages] la page {} est illisible ou fausse : on reste sur la page {}", to, from);
    return;
  }
  std::memcpy(bd::mem::at<u8>(blob), b.data(), kBlob);
  g_page = to;
  bd::mem::store<u32>(ptm + 28, 34);  // the game rebuilds the 20 thumbnails (34 -> 35 -> 0)
  g_rebind = true;
  BD_INFO("[paint pages] page {} -> page {} (vignettes refaites par le jeu)", from, to);
}
}  // namespace

REX_EXTERN(__imp__sub_829086C0);
REX_EXTERN(__imp__sub_82A56E18);
REX_EXTERN(__imp__sub_82683530);
REX_EXTERN(__imp__sub_82911BE0);
extern "C" REX_FUNC(sub_82911BE0) {  // the Paint Tool manager's update
  const u32 ptm = ctx.r3.u32;
  g_ptm = ptm;
  g_ptm_t = Now();
  Wwe12PaintProbeTick(ptm);
  if (const int step = g_request.exchange(0); step && REXCVAR_GET(wwe12_paint_pages) && !g_root.empty()) {
    if (GridIdle(ptm))
      TurnPage(ptm, step);
    else
      BD_INFO("[paint pages] {} ignore : la grille n'est pas au repos", step < 0 ? "LB" : "RB");
  }
  __imp__sub_82911BE0(ctx, base);
  if (g_rebind.load() && bd::mem::try_load<u32>(ptm + 28) == 0) {
    g_rebind = false;
    const u32 g = bd::mem::try_load<u32>(kPaintGlobal);
    const u32 screen = g ? bd::mem::try_load<u32>(g + 8) : 0;
    if (screen) {
      PPCContext c = ctx;
      c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
      c.r3.u64 = screen;
      c.r4.u64 = 1;
      c.r5.u64 = 0;
      __imp__sub_829086C0(c, base);
      BD_INFO("[paint pages] vignettes remises dans la grille ({:08X})", screen);
    } else {
      BD_WARN("[paint pages] ecran de la grille introuvable : vignettes non remises");
    }
  }
}

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): LB / RB in the grid only. Hides nothing (they
// do nothing in the grid; in the editor they are UNDO / REDO and stay the game's).
u16 Wwe12PaintPagesPad(u32 user, u16 buttons) {
  static u16 s_buttons[4] = {};
  if (user >= 4)
    return 0;
  const u16 newly = u16(buttons & ~s_buttons[user]);
  s_buttons[user] = buttons;
  if (!REXCVAR_GET(wwe12_paint_pages) || !(newly & (kPadLb | kPadRb)))
    return 0;
  double age = 0;
  Wwe12PaintGrid(&age);
  if (age > 0.1 || Now() - g_ptm_t.load() > 0.1)
    return 0;  // not in the grid: the editor's UNDO / REDO, or not the Paint Tool
  g_request = (newly & kPadLb) ? -1 : 1;
  return 0;
}

// ---- The Created Superstar's logo list: the logos of ALL pages (after Kaiko's SvR 2011 port, paint_pages.cpp "The
// Created Superstar logo picker", MIT: the same list in both games). User 2026-12-18: turning to the right page in the
// Paint Tool before choosing a logo in the CAW is a pain ("si j'en ai 60 ça va être le bordel"), so the CAW's list shows
// every used logo of the 10 pages, one after the other (page 1 first), with no page to choose.
// - The list (one, the game's: *(0x8324E5A0)+56; constructor sub_82A5DF50; loader steps sub_82A5E1F8, +16 step, 7 =
//   done) is made for 20 logos: +28 count, +32 types (1 = 256x256, 2 = 128x128), +112 / +192 the 256 / 128 textures,
//   +272 the 20 8-bit pictures (0x10414 each), +0x1452A0 slots, +0x1452F0 ids, +0x145340 headers (56 bytes = slot
//   +8..+63). Everything else asks through accessors: type 82A5DCD8, texture 82A5DD08 / 82A5DD60, picture 82A5DDE8, id
//   82A5DE00, slot 82A5DE30, header 82A5DE60 / 82A5DE78 (r3 list, r4 n; 82A5DD60: r3 out, r4 list, r5 n).
// - Here the count is the number of used logos of all pages, the accessors answer from an index of all pages, and the
//   20 picture places are a window: logo n is put in place n % 20 (picture copied, texture filled again by the game's
//   sub_82A56E18, as the loader does) when the game asks for it.
// - Two screens keep a table by SLOT number (sub_8293CE00, sub_829584C0: the Paint Tool's own lists): for them the list
//   stays the page shown in the Paint Tool (its count and its logos), else they would mix the pages.
namespace {
constexpr u32 kListState = 16, kListCount = 28, kListTypes = 32, kListTex256 = 112, kListTex128 = 192;
constexpr u32 kListPictures = 272, kPicture = 0x10414, kTgaAt = 0x40048, kHeadAt = 8, kHeadSize = 56;
struct Logo {
  int page;
  u32 slot, type, id;
  u8 head[kHeadSize];
};
std::vector<Logo> g_logos;    // all pages' used logos, page order
int g_page_start[kPages + 2] = {};  // index of each page's first logo (page p: [start[p], start[p + 1]))
u32 g_list = 0, g_heads = 0;
int g_window[kSlots];
std::string g_stamp;

std::string AllStamp() {  // what the files were when indexed (sizes and times)
  std::string s;
  std::error_code ec;
  auto add = [&](const fs::path &p) {
    const auto t = fs::last_write_time(p, ec);
    s += ec ? std::string("-;") : std::to_string(fs::file_size(p, ec)) + ":" + std::to_string((long long)t.time_since_epoch().count()) + ";";
  };
  add(PtFile());
  for (int page = 2; page <= kPages; ++page)
    for (u32 k = 0; k < kSlots; ++k)
      add(PageFile(page, k));
  return s;
}

// Bytes [offset, offset + n) of page `page`'s slot `k` (page 1: the game's file).
bool ReadSlot(int page, u32 k, u8 *out, size_t n, size_t offset) {
  std::ifstream f(page == 1 ? PtFile() : PageFile(page, k), std::ios::binary);
  if (!f)
    return false;
  f.seekg(std::streamoff((page == 1 ? 8 + size_t(k) * kSlot : 0) + offset));
  return bool(f.read(reinterpret_cast<char *>(out), std::streamsize(n)));
}

void IndexLogos(u32 list) {
  std::lock_guard<std::mutex> lock(g_io);
  g_logos.clear();
  g_stamp = AllStamp();
  for (int page = 1; page <= kPages; ++page) {
    g_page_start[page] = int(g_logos.size());
    for (u32 k = 0; k < kSlots; ++k) {
      u8 head[64] = {};
      if (!ReadSlot(page, k, head, sizeof(head), 0) || !Be32(head))
        continue;
      u8 width[2] = {}, sum[4] = {};
      ReadSlot(page, k, width, 2, kTgaAt + 12);
      ReadSlot(page, k, sum, 4, kSumAt);
      Logo logo{page, k, Be16(width) == 128 ? 2u : 1u, Be32(sum), {}};
      std::memcpy(logo.head, head + kHeadAt, kHeadSize);
      g_logos.push_back(logo);
    }
  }
  g_page_start[kPages + 1] = int(g_logos.size());
  if (!g_heads)
    g_heads = REX_KERNEL_MEMORY()->SystemHeapAlloc(kPages * kSlots * kHeadSize, 4);
  for (size_t i = 0; g_heads && i < g_logos.size(); ++i)
    std::memcpy(bd::mem::at<u8>(g_heads + u32(i) * kHeadSize), g_logos[i].head, kHeadSize);
  for (int &w : g_window)
    w = -1;
  g_list = list;
  bd::mem::store<u32>(list + kListCount, u32(g_logos.size()));
  BD_INFO("[paint pages] liste des logos du CAW : {} logo(s) de toutes les pages", g_logos.size());
}

bool PageView(u64 lr) {  // the two screens with a table by slot
  const u32 a = u32(lr);
  return (a >= 0x8293CE00 && a < 0x8293D0B8) || (a >= 0x829584C0 && a < 0x82958740);
}
// Logo of the game's n for this caller, -1: none.
int Pick(u32 list, u32 n, u64 lr) {
  if (!REXCVAR_GET(wwe12_paint_pages) || !list || list != g_list || bd::mem::try_load<u32>(list + kListState) != 7)
    return -2;  // not ours: the game's own
  if (PageView(lr)) {
    const int p = std::clamp(g_page.load(), 1, kPages);
    return int(n) < g_page_start[p + 1] - g_page_start[p] ? g_page_start[p] + int(n) : -1;
  }
  return n < g_logos.size() ? int(n) : -1;
}

// Logo m's picture into its place (m % 20) and its texture filled again.
u32 Show(PPCContext &ctx, u8 *base, u32 list, int m) {
  const u32 place = u32(m) % kSlots;
  if (g_window[place] == m)
    return place;
  const Logo &logo = g_logos[size_t(m)];
  const u32 picture = list + kListPictures + place * kPicture;
  {
    std::lock_guard<std::mutex> lock(g_io);
    if (!ReadSlot(logo.page, logo.slot, bd::mem::at<u8>(picture), kPicture, kTgaAt))
      return place;
  }
  bd::mem::store<u32>(list + kListTypes + place * 4, logo.type);
  const u32 tex = bd::mem::try_load<u32>(list + (logo.type == 2 ? kListTex128 : kListTex256) + place * 4);
  if (tex && bd::mem::try_load<u32>(tex + 20) == 0) {  // (+20 = 1: its upload still waits, and will read this picture)
    PPCContext c = ctx;
    c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
    c.r3.u64 = tex;
    c.r4.u64 = picture + 20;
    c.r5.u64 = picture + 20 + 1024;
    __imp__sub_82A56E18(c, base);
  }
  g_window[place] = m;
  return place;
}
}  // namespace

REX_EXTERN(__imp__sub_82A5E1F8);
extern "C" REX_FUNC(sub_82A5E1F8) {  // a step of the list's loader
  const u32 list = ctx.r3.u32;
  const u32 before = bd::mem::try_load<u32>(list + kListState);
  __imp__sub_82A5E1F8(ctx, base);
  if (REXCVAR_GET(wwe12_paint_pages) && !g_root.empty() && before != 7 && bd::mem::try_load<u32>(list + kListState) == 7)
    IndexLogos(list);
}

REX_EXTERN(__imp__sub_828D5450);
extern "C" REX_FUNC(sub_828D5450) {  // a "+28" getter: the list's count among others
  const u32 list = ctx.r3.u32;
  if (list && list == g_list && REXCVAR_GET(wwe12_paint_pages) && bd::mem::try_load<u32>(list + kListState) == 7) {
    const u32 a = u32(ctx.lr);
    if (a >= 0x82952790 && a < 0x829528C8 && AllStamp() != g_stamp) {  // the CAW's picker opens: files changed since?
      BD_INFO("[paint pages] logos changes depuis le chargement : liste du CAW refaite");
      IndexLogos(list);
    }
    if (PageView(ctx.lr)) {
      const int p = std::clamp(g_page.load(), 1, kPages);
      ctx.r3.u64 = u32(g_page_start[p + 1] - g_page_start[p]);
      return;
    }
  }
  __imp__sub_828D5450(ctx, base);
}

#define PAINT_ACCESSOR(addr, list_reg, n_reg, body)          \
  REX_EXTERN(__imp__sub_##addr);                             \
  extern "C" REX_FUNC(sub_##addr) {                          \
    const u32 list = ctx.list_reg.u32;                       \
    const int m = Pick(list, ctx.n_reg.u32, ctx.lr);         \
    if (m == -2)                                             \
      return __imp__sub_##addr(ctx, base);                   \
    body                                                     \
  }
PAINT_ACCESSOR(82A5DCD8, r3, r4, { ctx.r3.u64 = m < 0 ? 0 : g_logos[size_t(m)].type; })
PAINT_ACCESSOR(82A5DE00, r3, r4, { ctx.r3.u64 = m < 0 ? 0 : g_logos[size_t(m)].id; })
PAINT_ACCESSOR(82A5DE30, r3, r4, { ctx.r3.u64 = m < 0 ? 0 : g_logos[size_t(m)].slot; })
PAINT_ACCESSOR(82A5DE60, r3, r4, { ctx.r3.u64 = (m < 0 || !g_heads) ? 0 : g_heads + u32(m) * kHeadSize; })
PAINT_ACCESSOR(82A5DE78, r3, r4, {
  if (m < 0 || !g_heads) {
    ctx.r3.u64 = 0;
    return;
  }
  ctx.r3.u64 = g_heads + u32(m) * kHeadSize;  // (the game's tail: sub_82683530, byte +49 of the header)
  __imp__sub_82683530(ctx, base);
})
PAINT_ACCESSOR(82A5DD08, r3, r4, {
  ctx.r4.u64 = m < 0 ? 0 : Show(ctx, base, list, m);
  __imp__sub_82A5DD08(ctx, base);
})
PAINT_ACCESSOR(82A5DDE8, r3, r4, {
  ctx.r4.u64 = m < 0 ? 0 : Show(ctx, base, list, m);
  __imp__sub_82A5DDE8(ctx, base);
})
PAINT_ACCESSOR(82A5DD60, r4, r5, {
  ctx.r5.u64 = m < 0 ? 0 : Show(ctx, base, list, m);
  __imp__sub_82A5DD60(ctx, base);
})
#undef PAINT_ACCESSOR

// ---- the page label (as the arena select's, wwe12_arena_pages.cpp: after Kaiko's ArenaPageLabel, MIT)
bool Wwe12PlayStationIcons();  // (wwe12_buttons.cpp)
namespace {
rex::ui::ImGuiDrawer *g_drawer = nullptr;
std::function<void(std::function<void()>)> g_post;
std::atomic<bool> g_label_open{false};
class PaintPageLabel final : public rex::ui::ImGuiDialog {
 public:
  explicit PaintPageLabel(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnClose() override { g_label_open = false; }
  void OnDraw(ImGuiIO &io) override {
    const double idle = Now() - g_grid_t.load();
    if (idle > 1.0 || !REXCVAR_GET(wwe12_paint_pages)) {
      Close();
      return;
    }
    if (idle > 0.25)
      return;
    const float w = io.DisplaySize.x, h = io.DisplaySize.y;
    const float gw = std::min(w, h * 16.0f / 9.0f), gh = gw * 9.0f / 16.0f;
    const float x0 = (w - gw) * 0.5f, y0 = (h - gh) * 0.5f, scale = gh / 720.0f;
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    const bool ps = Wwe12PlayStationIcons();
    char text[48];
    snprintf(text, sizeof(text), "%s   PAGE %d / %d   %s", ps ? "L1" : "LB", g_page.load(), kPages, ps ? "R1" : "RB");
    const float size = 26.0f * scale;
    const ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const ImVec2 c(x0 + gw * 0.5f, y0 + gh * 0.085f);
    const ImVec2 pad(14.0f * scale, 6.0f * scale);
    const ImVec2 a(c.x - ts.x * 0.5f - pad.x, c.y - ts.y * 0.5f - pad.y), b(c.x + ts.x * 0.5f + pad.x, c.y + ts.y * 0.5f + pad.y);
    dl->AddRectFilled(a, b, IM_COL32(10, 12, 18, 215), 6.0f * scale);
    dl->AddRect(a, b, IM_COL32(220, 220, 225, 255), 6.0f * scale, 0, 2.0f * scale);
    dl->AddText(font, size, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), IM_COL32(255, 255, 255, 255), text);
  }
};
}  // namespace

// Called from the grid's update: opens the label once (on the UI thread).
void Wwe12PaintLabelTick() {
  if (!REXCVAR_GET(wwe12_paint_pages) || !g_drawer || !g_post || g_label_open.exchange(true))
    return;
  g_post([] { new PaintPageLabel(g_drawer); });
}

void Wwe12PaintPagesInit(const fs::path &user_root, rex::ui::ImGuiDrawer *drawer,
                         std::function<void(std::function<void()>)> post) {
  g_root = user_root;
  g_drawer = drawer;
  g_post = std::move(post);
}
