// WWE '12 PC: the CPU's settings (2.0, session Gameplay), OPTIONS > GRAPHICS > CPU AI in the game's menus.
//
// The idea and the formulas are Kaiko's (his SvR 2011 PC port, KaikoClanworth1/wwe-svr2011-pc, MIT: the CPU tab's
// REVERSAL WINDOW row, CPU AI: KICK-OUTS and PIN BAR BY DAMAGE, docs/CPU_DIFFICULTY.md and docs/CPU_AI.md), found
// again in WWE '12's own code (read 2026-12-20). Every setting at its first value is the game's own behaviour.
// Kaiko's notice (MIT): "Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors".
//
// - CPU REVERSAL CHANCE (wwe12_cpu_reversal_chance, -1 = the game's, else % of it): each CPU's reversal object is made
//   by sub_82990948 (called from the AI's set-up sub_8297DB60), which stores PROB at +8 from the difficulty (table
//   0x82065D98: 30 / 55 / 80 / 100 for EASY .. LEGEND); a reversal roll must be under PROB x the move's value / 100.
//   Here PROB x the setting / 100, once, when the object is made (a match's start).
// - REVERSAL WINDOW (wwe12_cpu_reversal_window, -1 = the game's, 0-3 = EASY .. LEGEND's): the frames a reversal
//   press counts (sub_8223BF68, for anyone reversing, as in the game), whose base by difficulty is sub_8223BF10(level)
//   (table 0x83174124, filled at start; its only caller). Here the level asked is the chosen one.
// - CPU KICK-OUTS (wwe12_cpu_kickouts, 0 = the game's, 1-10): a pinned CPU (the AI's pin behaviour sub_829A43B8) waits
//   a delay (sub_8298D4A8: the AI tables' numbers by its damage colour, the pin's number and the difficulty, plus a
//   draw), then holds the button (command 170) until the bar's cursor reaches the green zone (sub_823CC670) and some
//   frames more (sub_8298D598), then lets go: a long delay lets the count reach 3, a long hold lets go past the zone.
//   Here both x (1 - level x 10 / 8 / 4 / 0 % by its damage colour white / yellow / orange / red, sub_8298B630):
//   a CPU little hurt kicks out more, a red one as the game has it. No draw added (the game's own is made first).
// - PIN BAR BY DAMAGE (wwe12_pin_bar_by_damage, 0 = the game's, 1-10): the green zone of the kick-out bar is
//   [start, start + width] (the pin object 'FLMG' of [actor+3444]: +80, +84), the width from sub_823CB850: the health
//   left of the four body parts ([actor+3364] +56..62), weighted, x difficulty, 4-120. The game narrows it only by
//   the parts hit; here width x (1 - level x 8 % x min(1, 1.5 x damage taken / full health)), never under 4, for
//   whoever is pinned (the player's bar narrows, and the CPU's own release lands outside it more often when hurt).
//   Full health: +64..70 when they read as such (the bell's), else 120 each (an exhibition's, wwe12_match_modes.cpp).
//
// Off line only, as the game: these change numbers the game already uses, never how many draws are made.

#include "wwe12_cpu_ai.h"

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_cpu_ai_page, true, "WWE12",
                    "OPTIONS > GRAPHICS gets a CPU AI page (the CPU's settings below; idea from Kaiko's SvR 2011 "
                    "PC port).");
REXCVAR_DEFINE_INT32(wwe12_cpu_reversal_chance, -1, "WWE12",
                     "CPU reversal chance, % of the game's (-1 = the game's own, 0-200).");
REXCVAR_DEFINE_INT32(wwe12_cpu_reversal_window, -1, "WWE12",
                     "Reversal window: the frames a reversal press counts, as at that difficulty (-1 = the game's "
                     "own, 0 EASY, 1 NORMAL, 2 HARD, 3 LEGEND).");
REXCVAR_DEFINE_INT32(wwe12_cpu_kickouts, 0, "WWE12",
                     "CPU kick-outs: a pinned CPU little hurt kicks out more (0 = the game's own, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_pin_bar_by_damage, 0, "WWE12",
                     "The kick-out bar's green zone narrows with the damage taken (0 = the game's own, 1-10).");
REXCVAR_DECLARE(uint32_t, user_language);

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <string>

#include "../launcher/toml_file.h"
#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

namespace {

#include "wwe12_cpu_ai_page.inc"

std::filesystem::path g_toml_path;

// ---- the page's rows ----
// Values: CHANCE 0 = the game's, then 0 25 50 75 125 150 175 200 %; WINDOW 0 = the game's, then EASY .. LEGEND;
// KICK-OUTS and PIN BAR 0 = the game's, then levels 2 4 6 8 10.
constexpr int kChance[] = {-1, 0, 25, 50, 75, 125, 150, 175, 200};
constexpr int kRows = 4;
constexpr int kCount[kRows] = {9, 5, 6, 6};
constexpr uint32_t kLabel = 43440;
constexpr uint32_t kValue[kRows] = {43460, 43470, 43480, 43490};

int Index(int row) {
  switch (row) {
  case 0: {
    const int v = REXCVAR_GET(wwe12_cpu_reversal_chance);
    int best = 0;
    for (int i = 1; i < kCount[0]; ++i)
      if (v >= 0 && std::abs(kChance[i] - v) < std::abs(kChance[best] - v))
        best = i;
    return v < 0 ? 0 : best;
  }
  case 1: return std::clamp(REXCVAR_GET(wwe12_cpu_reversal_window) + 1, 0, 4);
  case 2: return std::clamp((REXCVAR_GET(wwe12_cpu_kickouts) + 1) / 2, 0, 5);
  default: return std::clamp((REXCVAR_GET(wwe12_pin_bar_by_damage) + 1) / 2, 0, 5);
  }
}

const char *Key(int row) {
  static const char *const k[kRows] = {"wwe12_cpu_reversal_chance", "wwe12_cpu_reversal_window", "wwe12_cpu_kickouts",
                                       "wwe12_pin_bar_by_damage"};
  return k[row];
}

int ValueOf(int row, int index) {
  switch (row) {
  case 0: return kChance[index];
  case 1: return index - 1;
  default: return index * 2;
  }
}

// ---- texts (EN, FR, DE, ES, IT) ----
enum Lang { kEn, kFr, kDe, kEs, kIt };
Lang CurrentLang() {
  switch (REXCVAR_GET(user_language)) {
  case 3: return kDe;
  case 4: return kFr;
  case 5: return kEs;
  case 6: return kIt;
  default: return kEn;
  }
}
struct Texts {
  const char *title, *label[kRows], *games, *level[4];
};
constexpr Texts kTexts[] = {
    {"CPU AI",
     {"CPU REVERSAL CHANCE", "REVERSAL WINDOW", "CPU KICK-OUTS", "PIN BAR BY DAMAGE"},
     "GAME'S",
     {"EASY", "NORMAL", "HARD", "LEGEND"}},
    {"IA DU CPU",
     {"CHANCE DE CONTRE DU CPU", "FEN\xC3\x8A" "TRE DE CONTRE", "D\xC3\x89" "GAGEMENTS DU CPU",
      "BARRE DE TOMB\xC3\x89" " SELON D\xC3\x89" "G\xC3\x82" "TS"},
     "D'ORIGINE",
     {"FACILE", "NORMAL", "DIFFICILE", "L\xC3\x89" "GENDE"}},
    {"CPU-KI",
     {"KONTER-CHANCE DER CPU", "KONTER-ZEITFENSTER", "CPU BEFREIT SICH", "PIN-LEISTE NACH SCHADEN"},
     "ORIGINAL",
     {"LEICHT", "NORMAL", "SCHWER", "LEGENDE"}},
    {"IA DE LA CPU",
     {"CONTRAATAQUES DE LA CPU", "VENTANA DE CONTRAATAQUE", "LA CPU SE LIBERA", "BARRA DE PIN SEG\xC3\x9A" "N DA\xC3\x91" "O"},
     "ORIGINAL",
     {"F\xC3\x81" "CIL", "NORMAL", "DIF\xC3\x8D" "CIL", "LEYENDA"}},
    {"IA DELLA CPU",
     {"CONTROMOSSE DELLA CPU", "FINESTRA DI CONTROMOSSA", "LA CPU SI LIBERA", "BARRA DI SCHIENAMENTO DA DANNI"},
     "ORIGINALE",
     {"FACILE", "NORMALE", "DIFFICILE", "LEGGENDA"}},
};

std::string ValueText(int row, int index) {
  const Texts &t = kTexts[CurrentLang()];
  if (index == 0)
    return t.games;
  switch (row) {
  case 0: return std::to_string(kChance[index]) + "%";
  case 1: return t.level[index - 1];
  default: return std::to_string(index * 2);
  }
}

int Clamp(int v, int lo, int hi) { return std::clamp(v, lo, hi); }

}  // namespace

void Wwe12CpuAiInit(std::filesystem::path toml_path) { g_toml_path = std::move(toml_path); }

bool Wwe12CpuAiMenuEnabled() { return REXCVAR_GET(wwe12_cpu_ai_page); }

const uint8_t *Wwe12CpuAiPageScript(size_t *size) {
  *size = sizeof(kCpuAiPage);
  return kCpuAiPage;
}

void Wwe12CpuAiPageInit(uint32_t array) {
  for (int r = 0; r < kRows; ++r) {
    bd::mem::store<u32>(array + u32(r) * 4, u32(Index(r)));
    bd::mem::store<u32>(array + u32(kRows + r) * 4, 1);
    bd::mem::store<u32>(array + u32(2 * kRows + r) * 4, u32(kCount[r] - 1));
  }
  BD_INFO("[cpu ai] page: chance {} %, window {}, kick-outs {}, pin bar {}", REXCVAR_GET(wwe12_cpu_reversal_chance),
          REXCVAR_GET(wwe12_cpu_reversal_window), REXCVAR_GET(wwe12_cpu_kickouts), REXCVAR_GET(wwe12_pin_bar_by_damage));
}

void Wwe12CpuAiPageUpdate(uint32_t array) {
  TomlFile f;
  const bool can_save = !g_toml_path.empty() && f.Load(g_toml_path);
  bool changed = false;
  for (int r = 0; r < kRows; ++r) {
    const int v = int(bd::mem::load<u32>(array + u32(r) * 4));
    if (v < 0 || v >= kCount[r] || v == Index(r))
      continue;
    const int value = ValueOf(r, v);
    rex::cvar::SetFlagByName(Key(r), std::to_string(value));
    if (can_save)
      f.SetInt(Key(r), value);  // (written only when changed: no key in the shipped wwe12.toml)
    changed = true;
  }
  if (changed && can_save && f.Save())
    BD_INFO("[cpu ai] settings saved to {}", rex::path_to_utf8(g_toml_path));
  BD_INFO("[cpu ai] page: {} (chance {} %, window {}, kick-outs {}, pin bar {})", changed ? "changes applied" : "no change",
          REXCVAR_GET(wwe12_cpu_reversal_chance), REXCVAR_GET(wwe12_cpu_reversal_window),
          REXCVAR_GET(wwe12_cpu_kickouts), REXCVAR_GET(wwe12_pin_bar_by_damage));
}

std::string Wwe12CpuAiText(uint32_t id) {
  if (!REXCVAR_GET(wwe12_cpu_ai_page))
    return {};
  const Texts &t = kTexts[CurrentLang()];
  if (id == kWwe12CpuAiText)
    return t.title;
  if (id >= kLabel && id < kLabel + kRows)
    return t.label[id - kLabel];
  for (int r = 0; r < kRows; ++r)
    if (id >= kValue[r] && id < kValue[r] + u32(kCount[r]))
      return ValueText(r, int(id - kValue[r]));
  return {};
}

// ==== the hooks ==========================================================================

// CPU REVERSAL CHANCE: a CPU's reversal object made (r3), PROB at +8.
REX_EXTERN(__imp__sub_82990948);
extern "C" REX_FUNC(sub_82990948) {
  const u32 obj = ctx.r3.u32;
  __imp__sub_82990948(ctx, base);
  const int pct = REXCVAR_GET(wwe12_cpu_reversal_chance);
  if (pct < 0 || !obj)
    return;
  const u32 prob = bd::mem::load<u32>(obj + 8);
  const u32 now = u32(int64_t(prob) * Clamp(pct, 0, 200) / 100);
  bd::mem::store<u32>(obj + 8, now);
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 6)
    BD_INFO("[cpu ai] a CPU's reversal chance {} -> {} ({} %)", prob, now, pct);
}

// REVERSAL WINDOW: the base frames by difficulty, asked with the level in r3.
REX_EXTERN(__imp__sub_8223BF10);
extern "C" REX_FUNC(sub_8223BF10) {
  const int level = REXCVAR_GET(wwe12_cpu_reversal_window);
  if (level >= 0)
    ctx.r3.u64 = u64(Clamp(level, 0, 3));
  __imp__sub_8223BF10(ctx, base);
}

REX_EXTERN(__imp__sub_8298B630);  // a pinned CPU's damage colour, 0 white .. 3 red (reads only)

namespace {
// The share of the kick-out's delay / extra hold a pinned CPU keeps (r3 = its pin behaviour).
double KickoutKeep(PPCContext &ctx, u8 *base, u32 behaviour) {
  const int level = Clamp(REXCVAR_GET(wwe12_cpu_kickouts), 0, 10);
  if (!level || !behaviour)
    return 1.0;
  PPCContext x = ctx;
  x.r3.u64 = behaviour;
  __imp__sub_8298B630(x, base);
  static constexpr int kPct[4] = {10, 8, 4, 0};
  const int colour = Clamp(int(x.r3.u32), 0, 3);
  return std::max(0.0, 1.0 - level * kPct[colour] / 100.0);
}
}  // namespace

// CPU KICK-OUTS: the delay before the pinned CPU holds the button.
REX_EXTERN(__imp__sub_8298D4A8);
extern "C" REX_FUNC(sub_8298D4A8) {
  const u32 behaviour = ctx.r3.u32;
  const double keep = KickoutKeep(ctx, base, behaviour);
  __imp__sub_8298D4A8(ctx, base);  // (its draw made as the game's)
  if (keep >= 1.0)
    return;
  const int was = int(ctx.r3.u32);
  const int now = int(was * keep);
  ctx.r3.u64 = u64(int64_t(now));
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 12)
    BD_INFO("[cpu ai] pinned CPU: delay {} -> {} (x {:.2f})", was, now, keep);
}

// CPU KICK-OUTS: the frames it keeps holding once the cursor is in the zone.
REX_EXTERN(__imp__sub_8298D598);
extern "C" REX_FUNC(sub_8298D598) {
  const u32 behaviour = ctx.r3.u32;
  const double keep = KickoutKeep(ctx, base, behaviour);
  __imp__sub_8298D598(ctx, base);
  if (keep >= 1.0)
    return;
  const int was = int(ctx.r3.u32);
  const int now = int(was * keep);
  ctx.r3.u64 = u64(int64_t(now));
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 12)
    BD_INFO("[cpu ai] pinned CPU: hold {} -> {} (x {:.2f})", was, now, keep);
}

// PIN BAR BY DAMAGE: the green zone's width (r3 the pinned man, or r4 when r3 is 0).
REX_EXTERN(__imp__sub_823CB850);
extern "C" REX_FUNC(sub_823CB850) {
  const u32 actor = ctx.r3.u32 ? ctx.r3.u32 : ctx.r4.u32;
  __imp__sub_823CB850(ctx, base);
  const int level = Clamp(REXCVAR_GET(wwe12_pin_bar_by_damage), 0, 10);
  const int width = int(ctx.r3.u32);
  if (!level || !actor || width <= 4)
    return;
  const u32 stats = bd::mem::try_load<u32>(actor + 3364);
  if (!stats)
    return;
  int left = 0, full = 0;
  for (u32 k = 0; k < 4; ++k) {
    const int now = int(bd::mem::try_load<u16>(stats + 56 + k * 2));
    const int top = int(bd::mem::try_load<u16>(stats + 64 + k * 2));
    const int max = top >= 100 && top < 1000 ? top : 120;
    left += std::clamp(now < 32768 ? now : 0, 0, max);  // (below 0 when worn out: 65535...)
    full += max;
  }
  if (full <= 0)
    return;
  const double taken = 1.0 - double(left) / full;
  const double keep = 1.0 - level * 0.08 * std::min(1.0, 1.5 * taken);
  const int now = std::max(4, int(width * keep));
  ctx.r3.u64 = u64(int64_t(now));
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 12)
    BD_INFO("[cpu ai] pin bar: width {} -> {} (damage {:.0f} %)", width, now, taken * 100);
}
