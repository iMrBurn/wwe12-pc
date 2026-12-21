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

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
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

REXCVAR_DECLARE(uint32_t, user_language);

REXCVAR_DEFINE_BOOL(wwe12_attire_entrances, false, "WWE12",
                    "An entrance per attire (2.0): CREATE AN ENTRANCE asks ALL ATTIRES or one attire of the superstar; "
                    "an attire's entrance is kept in attire_entrances.bin (the save keeps the superstar's own) and "
                    "used in matches when he wears it.");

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

// ---- The box (lot 2b, 2026-12-21): which attire the edit is for ----
// Both edit screens are made by a request the game calls every frame until it is done (ADVANCED sub_829EDB50,
// request +8 kind, +12 superstar; EASY sub_829F2E20, +12 kind, +20 superstar; each step runs sub_829F9AE8(+20 /
// +28), a loading state machine: not to be called by us, the first test's box never opened): the game's message box
// (*0x8324DEF0) is only made during that loading (opening ours at the request's first call read a null box + 0x71C,
// A5b's crash), so the request goes on as the game's until its loader (+4) reaches state 12, the state where its
// next call builds the screen; then our box opens (if the message box is there) and the request is held while it is
// open; once answered, the request goes on as the game's. The game's
// choice box (*0x8324DEF0's list mode, sub_8260DD80(-, text, lines, count, B cancels, 0); closed when sub_8254E8C8
// (&answer) says so, the box's word +20 = 0 after B; as wwe12_universe.cpp uses it) shows 2 lines: ALL ATTIRES /
// CHOOSE AN ATTIRE, then ATTIRE 1 / ATTIRE 2 (with more than 2 attires, ATTIRE 1 OR 2 / ATTIRE 3 OR 4 first). B
// anywhere = all attires (the game's edit). A superstar with one attire, or a team: no box.
REX_EXTERN(__imp__sub_829EDB50);
REX_EXTERN(__imp__sub_829F2E20);
REX_EXTERN(__imp__sub_8260DD80);
REX_EXTERN(__imp__sub_8254E8C8);
REX_EXTERN(__imp__sub_82A41D50);
namespace {
struct Chosen {
  uint32_t id = 0, attire = 0;
};
Chosen g_chosen;  // the attire chosen for the next edit screen of superstar id
enum class Box { kIdle, kFirst, kHalf, kPair };
struct BoxState {
  Box step = Box::kIdle;
  uint32_t request = 0, id = 0, count = 0, first = 1;  // (first: the pair's first attire)
};
BoxState g_box;
uint32_t g_passed = 0;  // the request already answered (let through until its screen is built)

// ---- A6: "< ATTIRE n >" in the EASY / ADVANCED CREATION box (as Kaiko's SvR 2011 port) ----
// The superstar select screen (shared by every mode; its mode at +6460, 14 = CREATE AN ENTRANCE) draws its little
// box every frame with sub_82596A38(screen, ...): two lines (cursor +72), in mode 14 texts 8016 / 8017 (EASY /
// ADVANCED CREATION) put in the box's elements (array r29: line texts at +1400 / +1640). Here, in mode 14 only, the
// attire shown under the two lines; LEFT / RIGHT (hidden from the game while the box is open) change it, 1-4; the
// line's attire is the one the edit is for (1: the game's own, the superstar's profile).
std::atomic<uint32_t> g_line_attire{1};
std::atomic<int64_t> g_line_seen{0};  // when the box was last drawn in mode 14 (steady clock, ms)
std::atomic<uint32_t> g_line_count{4};  // the superstar's attires (1-4): n stays within them
int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
bool LineOpen() { return NowMs() - g_line_seen.load() < 150; }

int Lang() {
  switch (REXCVAR_GET(user_language)) {
  case 3: return 2;
  case 4: return 1;
  case 5: return 3;
  case 6: return 4;
  default: return 0;
  }
}
const char *Word(int k) {
  // 0 question, 1 ALL ATTIRES, 2 CHOOSE AN ATTIRE, 3 ATTIRE %u, 4 ATTIRE %u OR %u
  static const char *const kWords[5][5] = {
      {"ENTRANCE TO EDIT", "ALL ATTIRES", "CHOOSE AN ATTIRE", "ATTIRE %u", "ATTIRE %u OR %u"},
      {"ENTR\xC3\x89" "E \xC3\x80 MODIFIER", "TOUTES LES TENUES", "CHOISIR UNE TENUE", "TENUE %u", "TENUE %u OU %u"},
      {"ZU BEARBEITENDER EINZUG", "ALLE OUTFITS", "OUTFIT W\xC3\x84HLEN", "OUTFIT %u", "OUTFIT %u ODER %u"},
      {"ENTRADA QUE EDITAR", "TODOS LOS ATUENDOS", "ELEGIR UN ATUENDO", "ATUENDO %u", "ATUENDO %u O %u"},
      {"INGRESSO DA MODIFICARE", "TUTTI I COSTUMI", "SCEGLI UN COSTUME", "COSTUME %u", "COSTUME %u O %u"}};
  return kWords[Lang()][k];
}
}  // namespace

constexpr uint32_t kQuestionText = 43950;  // (our question's text id, served by wwe12_match_modes.cpp's text hook)
const char *Wwe12AttireEntrancesText(uint32_t id) {
  return id == kQuestionText && g_box.step != Box::kIdle ? Word(0) : nullptr;
}

namespace {
uint32_t Call(const PPCContext &in, uint8_t *base, void (*fn)(PPCContext &, uint8_t *), uint32_t a, uint32_t b = 0,
              uint32_t c = 0, uint32_t d = 0, uint32_t e = 0, uint32_t f = 0) {
  PPCContext x = in;
  x.r3.u64 = a;
  x.r4.u64 = b;
  x.r5.u64 = c;
  x.r6.u64 = d;
  x.r7.u64 = e;
  x.r8.u64 = f;
  fn(x, base);
  return x.r3.u32;
}

void OpenBox(const PPCContext &in, uint8_t *base, const std::string &a, const std::string &b) {
  static uint32_t s_lines = 0, s_text = 0;
  if (!s_lines) {
    s_lines = REX_KERNEL_MEMORY()->SystemHeapAlloc(8, 0x10);
    s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(2 * 64, 0x10);
  }
  if (!s_lines || !s_text)
    return;
  for (uint32_t i = 0; i < 2; ++i) {
    const std::string &t = i ? b : a;
    const uint32_t at = s_text + i * 64;
    for (uint32_t k = 0; k < 64; ++k)
      bd::mem::store<uint8_t>(at + k, k < t.size() && k < 63 ? uint8_t(t[k]) : 0);
    bd::mem::store<uint32_t>(s_lines + i * 4, at);
  }
  Call(in, base, __imp__sub_8260DD80, 0, kQuestionText, s_lines, 2, 1, 0);  // 1: B closes the box
}

// The box closed? answer: the chosen line, or -1 after B.
bool BoxClosed(const PPCContext &in, uint8_t *base, int &answer) {
  static uint32_t s_answer = 0;
  if (!s_answer)
    s_answer = REX_KERNEL_MEMORY()->SystemHeapAlloc(16, 0x10);
  answer = -1;
  if (!s_answer)
    return true;
  bd::mem::store<uint32_t>(s_answer, 0xFFFFFFFFu);
  if (!Call(in, base, __imp__sub_8254E8C8, s_answer))
    return false;
  answer = int(bd::mem::load<uint32_t>(s_answer));
  const uint32_t box = bd::mem::load<uint32_t>(0x8324DEF0);
  if (box && bd::mem::load<uint32_t>(box + 20) == 0)
    answer = -1;  // (B)
  return true;
}

std::string Fmt(int k, uint32_t a, uint32_t b = 0) {
  char t[64];
  std::snprintf(t, sizeof(t), Word(k), a, b);
  return t;
}

// The request's hook: true = held (our box is open), false = let the game build the screen now.
bool HoldRequest(const PPCContext &in, uint8_t *base, const char *screen, uint32_t request, uint32_t loader_at,
                 uint32_t kind, uint32_t id) {
  if (!REXCVAR_GET(wwe12_attire_entrances) || request == g_passed)
    return false;
  if (g_box.step == Box::kIdle && NowMs() - g_line_seen.load() < 5000) {
    // (A6: the box's ATTIRE line was there: its attire, no box of ours)
    const uint32_t a = g_line_attire.load();
    g_passed = request;
    if (kind == 3 || id >= 1000)
      return false;
    g_chosen = {id, a <= 1 ? 0 : a};
    REXLOG_INFO("[attire entrances] {} edit asked: kind {} superstar {}: attire {} (the box's line)", screen, kind, id,
                a);
    return false;
  }
  if (g_box.step == Box::kIdle) {
    const uint32_t loader = bd::mem::load<uint32_t>(loader_at);
    if (!loader || bd::mem::load<uint32_t>(loader + 4) < 12)
      return false;  // (still loading: the game's step)
    REXLOG_INFO("[attire entrances] {} edit asked: kind {} superstar {}", screen, kind, id);
    g_passed = request;  // (asked once per request)
    if (kind == 3 || id >= 1000)
      return false;  // (a team's entrance)
    if (!bd::mem::load<uint32_t>(0x8324DEF0)) {
      REXLOG_WARN("[attire entrances] no message box yet: superstar {} edited for all attires", id);
      return false;
    }
    const uint32_t table = bd::mem::load<uint32_t>(0x8324E524);
    const uint32_t count = std::min<uint32_t>(table ? Call(in, base, __imp__sub_82A41D50, table, id, 0) : 0, 4);
    REXLOG_INFO("[attire entrances] superstar {}: {} attire(s)", id, count);
    if (count < 2)
      return false;
    g_passed = 0;
    g_box = {Box::kFirst, request, id, count, 1};
    OpenBox(in, base, Word(1), Word(2));
    return true;
  }
  if (g_box.request != request)
    return false;  // (another request: not ours)
  int answer = -1;
  if (!BoxClosed(in, base, answer))
    return true;
  auto done = [&](uint32_t attire) {
    g_chosen = {g_box.id, attire};
    g_passed = request;
    REXLOG_INFO("[attire entrances] superstar {}: {}", g_box.id,
                attire ? "attire " + std::to_string(attire) : std::string("all attires"));
    g_box = {};
    return false;
  };
  if (answer < 0 || answer > 1)
    return done(0);
  switch (g_box.step) {
  case Box::kFirst:
    if (answer == 0)
      return done(0);
    if (g_box.count > 2) {
      g_box.step = Box::kHalf;
      OpenBox(in, base, Fmt(4, 1, 2), g_box.count == 3 ? Fmt(3, 3) : Fmt(4, 3, 4));
      return true;
    }
    g_box.step = Box::kPair;
    g_box.first = 1;
    OpenBox(in, base, Fmt(3, 1), Fmt(3, 2));
    return true;
  case Box::kHalf:
    if (answer == 1 && g_box.count == 3)
      return done(3);
    g_box.step = Box::kPair;
    g_box.first = answer ? 3 : 1;
    OpenBox(in, base, Fmt(3, g_box.first), Fmt(3, g_box.first + 1));
    return true;
  case Box::kPair:
    return done(g_box.first + uint32_t(answer));
  default:
    return done(0);
  }
}
}  // namespace

REX_EXTERN(__imp__sub_82596A38);
REX_EXTERN(__imp__sub_824C5490);
// The box (A6f, as Kaiko's SvR 2011 port: the game's own 3-line box, the third line "< ATTIRE n >" a real cursor
// line). Read in the log on 2026-12-21 and in the code:
// - sub_82596A38(screen, group) shows element 38 of the screen's layout group (+180 = 0); its +176 is a sub-layout
//   record (144 bytes, in the layout's array at +4, count +20; +76 its element count, +112 its elements, as
//   sub_824C5618 reads them). Elements 0-6 of that array are the 2-line box: 0-2 frame (status_waku, y -18 / 0 /
//   18), 3 / 4 the red bar of each line (red_line02, the cursor's one shown), 5 / 6 the texts (font001, y -10 / 10,
//   8016 / 8017 put there in mode 14 each frame).
// - Elements 7-15 just after are the layout's 3-line box: 7-9 frame (-28 / 0 / 28), 10-12 bars (-10 / 10 / 30),
//   13-15 texts (-20 / 0 / 20), with nothing in them. If the 2-line record counts 16 or more elements they are its
//   own (then the 2-line box's seven are hidden); else they are another record's, shown by another element of the
//   group (found by its +176; then element 38 is hidden and that one shown).
// - The box's cursor is screen +72 (sub_82595CD0 sets it with the line count 2 at +76; sub_82596A38 reds the line
//   equal to it). Our cursor g_v (0-2): on lines 0 / 1 it is the game's; on line 2 (ATTIRE) UP / DOWN / A are ours
//   (hidden from the game), LEFT / RIGHT change n within the superstar's attires; leaving it sets +72.
// Everything we change is copied first and put back as soon as the box is drawn for another mode (or the option is
// off), before the game draws it.
namespace {
struct SavedEl {
  uint32_t at;
  std::array<uint8_t, 240> bytes;
};
std::vector<SavedEl> g_saved;
std::atomic<int> g_v{0};             // our cursor, 0-2
std::atomic<int> g_cursor_set{-1};   // the game's cursor to set at the next draw (leaving line 2)
uint32_t g_gc_last = 0;              // the game's cursor at the last draw
struct BoxB {
  uint32_t arr = 0;   // the 2-line box's elements (the key)
  uint32_t els = 0;   // the 3-line box's 9 elements (0 = not found)
  uint32_t node = 0;  // the group element that shows them (0 = the 2-line record holds them)
};
BoxB g_b;
void SaveEl(uint32_t at) {
  for (const SavedEl &e : g_saved)
    if (e.at == at)
      return;
  SavedEl e{at, {}};
  std::memcpy(e.bytes.data(), bd::mem::at<uint8_t>(at), 240);
  g_saved.push_back(e);
}
void PutBack() {
  if (g_saved.empty())
    return;
  for (const SavedEl &e : g_saved)
    std::memcpy(bd::mem::at<uint8_t>(e.at), e.bytes.data(), 240);
  g_saved.clear();
  REXLOG_INFO("[attire entrances] box put back as the game's");
}
void FindBoxB(uint32_t layout, uint32_t group, uint32_t node38, uint32_t record, uint32_t arr) {
  g_b = {arr, 0, 0};
  const uint32_t count38 = bd::mem::load<uint32_t>(record + 76);
  const uint32_t want = arr + 7 * 240;
  static const uint32_t kKinds[9] = {3046, 3046, 3046, 3044, 3044, 3044, 1001, 1001, 1001};
  for (uint32_t k = 0; k < 9; ++k)
    if (bd::mem::load<uint32_t>(want + k * 240) != kKinds[k]) {
      REXLOG_WARN("[attire entrances] 3-line box not found (element {} kind {}): the 2-line box stays", 7 + k,
                  bd::mem::load<uint32_t>(want + k * 240));
      return;
    }
  if (count38 >= 16) {
    g_b.els = want;
    REXLOG_INFO("[attire entrances] 3-line box: elements 7-15 of the box's own record ({} elements)", count38);
    return;
  }
  // its record, then the group element showing it
  const uint32_t records = bd::mem::load<uint32_t>(layout + 4), nrec = bd::mem::load<uint32_t>(layout + 20);
  uint32_t rec_b = 0;
  for (uint32_t r = 0; records && r < nrec && r < 4096; ++r)
    if (bd::mem::load<uint32_t>(records + r * 144 + 112) == want) {
      rec_b = records + r * 144;
      break;
    }
  const uint32_t groups = bd::mem::load<uint32_t>(layout + 12);
  const uint32_t n = groups && group < bd::mem::load<uint32_t>(layout + 28) ? bd::mem::load<uint32_t>(groups + group * 16)
                                                                              : 0;
  const uint32_t els = n ? bd::mem::load<uint32_t>(groups + group * 16 + 4) : 0;
  for (uint32_t k = 0; rec_b && els && k < n && k < 4096; ++k)
    if (bd::mem::load<uint32_t>(els + k * 240 + 176) == rec_b && els + k * 240 != node38) {
      g_b.els = want;
      g_b.node = els + k * 240;
      REXLOG_INFO("[attire entrances] 3-line box: record {:08X}, shown by element {} of group {}", rec_b, k, group);
      return;
    }
  REXLOG_WARN("[attire entrances] 3-line box: its record ({:08X}) has no element showing it: the 2-line box stays "
              "(box record {} elements)", rec_b, count38);
}
}  // namespace

extern "C" REX_FUNC(sub_82596A38) {
  const PPCContext in = ctx;
  const uint32_t screen = in.r3.u32;
  const bool ours = REXCVAR_GET(wwe12_attire_entrances) && screen && bd::mem::load<uint32_t>(screen + 6460) == 14;
  if (!ours)
    PutBack();  // (another mode's box, or the option off: the game's box as it was)
  if (ours && LineOpen()) {
    const int set = g_cursor_set.exchange(-1);
    if (set >= 0) {
      bd::mem::store<uint32_t>(screen + 72, uint32_t(set));
      g_gc_last = uint32_t(set);
    }
  }
  __imp__sub_82596A38(ctx, base);
  if (!ours)
    return;
  const uint32_t layout = bd::mem::load<uint32_t>(screen + 276);
  const uint32_t node38 = layout ? Call(in, base, __imp__sub_824C5490, layout, in.r4.u32, 38) : 0;
  const uint32_t record = node38 ? bd::mem::load<uint32_t>(node38 + 176) : 0;
  const uint32_t arr = record ? bd::mem::load<uint32_t>(record + 112) : 0;
  if (!arr)
    return;
  const uint32_t gc = std::min<uint32_t>(bd::mem::load<uint32_t>(screen + 72), 1);
  if (!LineOpen()) {
    g_line_attire = 1;  // (the box just opened: attire 1, the game's cursor)
    g_v = int(gc);
    g_cursor_set = -1;
    g_gc_last = gc;
    // the superstar the box is for: the screen's player selection record, as the game's own box setup reads it
    // (sub_82595CD0: sub_828A9878(*0x8324DEFC, screen +284) -> +0 the superstar id -> its profile sub_82A32DA0);
    // sub_828A9878 is a plain address sum (manager +124 + manager[15960] * 1596 + slot * 244). (A6d read the select
    // grid instead: always 512, nobody.) Its attires as the game counts them (sub_82A41D50, the attire table,
    // locked ones too, a mod's added ones too); unknown superstar: 4.
    uint32_t id = 512;
    if (const uint32_t mgr = bd::mem::load<uint32_t>(0x8324DEFC)) {
      const uint32_t slot = bd::mem::load<uint32_t>(screen + 284);
      if (slot < 8)
        id = bd::mem::load<uint32_t>(mgr + 124 + bd::mem::load<uint32_t>(mgr + 15960) * 1596 + slot * 244);
    }
    const uint32_t table = bd::mem::load<uint32_t>(0x8324E524);
    uint32_t count = 4;
    if (id < 512 && table)
      count = std::clamp<uint32_t>(Call(in, base, __imp__sub_82A41D50, table, id, 0), 1, 4);
    g_line_count = count;
    REXLOG_INFO("[attire entrances] EASY / ADVANCED box shown (mode 14): superstar {}, {} attire(s)", id, count);
    if (g_b.arr != arr)
      FindBoxB(layout, in.r4.u32, node38, record, arr);
  }
  g_line_seen = NowMs();
  // our cursor: the game's on its two lines; on line 2 until the game's own moves (the stick: not ours)
  if (gc != g_gc_last) {
    g_v = int(gc);
  } else {
    int cur = g_v.load();  // (the pad thread may just have gone to line 2: kept)
    if (cur != 2)
      g_v.compare_exchange_strong(cur, int(gc));
  }
  g_gc_last = gc;
  if (!g_b.els)
    return;  // (no 3-line box: the game's box; LEFT / RIGHT still change the attire, unseen)
  const auto a = [&](uint32_t k) { return arr + k * 240; };     // the 2-line box
  const auto b = [&](uint32_t k) { return g_b.els + k * 240; };  // the 3-line box
  for (uint32_t k = 0; k < 7; ++k)
    SaveEl(a(k));
  for (uint32_t k = 0; k < 9; ++k)
    SaveEl(b(k));
  SaveEl(node38);
  if (g_b.node)
    SaveEl(g_b.node);
  static uint32_t s_buf = 0;
  if (!s_buf)
    s_buf = REX_KERNEL_MEMORY()->SystemHeapAlloc(64, 0x10);
  if (!s_buf)
    return;
  const std::string attire = "< " + Fmt(3, g_line_attire.load()) + " >";
  for (uint32_t i = 0; i < 64; ++i)
    bd::mem::store<uint8_t>(s_buf + i, i < attire.size() && i < 63 ? uint8_t(attire[i]) : 0);
  // the 3-line box shown, the 2-line one hidden
  if (g_b.node) {
    bd::mem::store<uint32_t>(node38 + 180, 1);
    bd::mem::store<uint32_t>(g_b.node + 180, 0);
  } else {
    for (uint32_t k = 0; k < 7; ++k)
      bd::mem::store<uint32_t>(a(k) + 180, 1);
  }
  const uint32_t v = uint32_t(std::clamp(g_v.load(), 0, 2));
  const uint32_t texts[3] = {bd::mem::load<uint32_t>(a(5) + 200), bd::mem::load<uint32_t>(a(6) + 200), s_buf};
  static const float kBar[4] = {1, 0, 0, 0.43529427f}, kRed[4] = {1, 0, 0, 1}, kWhite[4] = {1, 1, 1, 1};
  for (uint32_t k = 0; k < 3; ++k) {
    bd::mem::store<uint32_t>(b(k) + 180, 0);                  // frame
    bd::mem::store<uint32_t>(b(3 + k) + 180, k == v ? 0 : 1);  // the cursor line's bar
    bd::mem::store<uint32_t>(b(6 + k) + 180, 0);
    bd::mem::store<uint32_t>(b(6 + k) + 200, texts[k]);
    for (uint32_t c = 0; c < 4; ++c) {
      bd::mem::store<float>(b(3 + k) + 184 + c * 4, kBar[c]);
      bd::mem::store<float>(b(6 + k) + 184 + c * 4, (k == v ? kRed : kWhite)[c]);
    }
  }
  static uint32_t s_calls = 0;
  if (++s_calls % 300 == 1)
    REXLOG_INFO("[attire entrances] box drawn {} time(s): line {}, attire {}", s_calls, v, g_line_attire.load());
}

// From the XInputGetState hook (wwe12_intros.cpp, through wwe12_cpu_ai.cpp's Wwe12CpuAiPad), while the box is open
// in mode 14: UP / DOWN reach the ATTIRE line (line 2, after ADVANCED, before EASY going up), A there does nothing,
// LEFT / RIGHT (d-pad or left stick) change the attire there; what we use is hidden from the game while held.
uint16_t Wwe12AttireEntrancesPad(uint32_t user, uint16_t buttons, int16_t lx) {
  static std::atomic<uint16_t> s_before[4], s_hold[4];
  if (user >= 4)
    return 0;
  constexpr uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008, kA = 0x1000;
  uint16_t now = buttons;
  if (lx < -16000)
    now |= kLeft;
  if (lx > 16000)
    now |= kRight;
  const uint16_t newly = uint16_t(now & ~s_before[user].exchange(now));
  if (!REXCVAR_GET(wwe12_attire_entrances) || !LineOpen()) {
    s_hold[user] = uint16_t(s_hold[user].load() & buttons);
    return s_hold[user].load();
  }
  uint16_t hide = 0;
  int v = g_v.load();
  if (newly & kUp) {
    if (v == 2) {
      v = 1;
      g_cursor_set = 1;
      hide |= kUp;
    } else if (v == 0) {
      v = 2;
      hide |= kUp;
    }
  } else if (newly & kDown) {
    if (v == 2) {
      v = 0;
      g_cursor_set = 0;
      hide |= kDown;
    } else if (v == 1) {
      v = 2;
      hide |= kDown;
    }
  }
  g_v = v;
  if (v == 2 && (newly & kA))
    hide |= kA;
  if (v == 2 && (newly & (kLeft | kRight))) {
    uint32_t a = g_line_attire.load();
    const uint32_t n = std::clamp<uint32_t>(g_line_count.load(), 1, 4);
    a = std::min(a, n);
    a = (newly & kRight) ? (a % n) + 1 : (a + n - 2) % n + 1;
    g_line_attire = a;
    REXLOG_INFO("[attire entrances] pad {}: {} -> attire {}", user, (newly & kRight) ? "RIGHT" : "LEFT", a);
  }
  s_hold[user] = uint16_t((s_hold[user].load() | hide) & buttons);
  return uint16_t(s_hold[user].load() | kLeft | kRight);
}

extern "C" REX_FUNC(sub_829EDB50) {
  const uint32_t r = ctx.r3.u32;
  if (HoldRequest(ctx, base, "ADVANCED", r, r + 20, bd::mem::load<uint32_t>(r + 8), bd::mem::load<uint32_t>(r + 12)))
    return;
  __imp__sub_829EDB50(ctx, base);
}
extern "C" REX_FUNC(sub_829F2E20) {
  const uint32_t r = ctx.r3.u32;
  if (HoldRequest(ctx, base, "EASY", r, r + 28, bd::mem::load<uint32_t>(r + 12), bd::mem::load<uint32_t>(r + 20)))
    return;
  __imp__sub_829F2E20(ctx, base);
}

namespace {
// Start the swap for an edit screen of superstar `id` (kind 3 = a team's: left alone).
void StartSwap(const PPCContext &in, uint8_t *base, const char *screen, uint32_t kind, uint32_t id) {
  Recover(in, base);
  // (the attire chosen in our box for this superstar's screen, 0 = all: the game's)
  const uint32_t attire = g_chosen.id == id ? g_chosen.attire : 0;
  g_chosen = {};
  g_passed = 0;  // (the next request asks again)
  REXLOG_INFO("[attire entrances] {} edit screen built: kind {} superstar {} (attire {})", screen, kind, id, attire);
  if (g_swap.on || attire < 1 || attire > 4 || kind == 3)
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
  if (!test && (!REXCVAR_GET(wwe12_attire_entrances) || !fs::exists(path, ec)))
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
