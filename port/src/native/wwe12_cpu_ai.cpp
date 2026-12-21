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
//   Only a superstar played from a pad (actor + 1760 < 4, as wwe12_rumble.cpp) by default, as Kaiko's.
// - CPU REVERSAL RATES (wwe12_cpu_reversal_rates, -1 = BALANCING's sliders, 0-10, 5 = them): the CPU's reversal rates
//   (the AI's getters sub_82981248 .. sub_82981948) read BALANCING > A.I. REVERSALS' bytes, options block 0x8317C850
//   (sub_8267CF38) + 12432..12435, x 0.01. Here, during the getter only, those bytes x the setting / 5 (the player's
//   saved options are never written for good).
// - DAMAGE (wwe12_cpu_damage_level): sub_82248730's scale by level, sub_82276930(level) (its only caller; the level
//   is the difficulty, block + 12382, off line). Here the level asked is the chosen one.
// - MOMENTUM (wwe12_cpu_momentum_level): the momentum rates sub_8224A818 / sub_8224AA70 read the difficulty (block +
//   12382) themselves: during them only, it reads as the chosen level (Kaiko's WithLevel).
// - The screen (2.0 lot 2a): our own, drawn with ImGui over the CPU AI page (as Univers' MY PLAYLIST), laid out as
//   Kaiko's CPU tab: PRESET (AUTO / LEGEND+: every row at its hard end / CUSTOM), the rows, a help line; pad (and its
//   left stick) and mouse (hover, click, wheel, right click = back). B closes it and leaves the page under it.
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
REXCVAR_DEFINE_INT32(wwe12_cpu_kickouts, -1, "WWE12",
                     "CPU kick-outs: a pinned CPU little hurt kicks out more (-1 = AUTO, by wwe12_cpu_ai_smart; 0 = the "
                     "game's own, 1-10).");
REXCVAR_DEFINE_BOOL(wwe12_cpu_ai_smart, false, "WWE12",
                    "SMART AI: the CPU AI levers on AUTO (-1) follow the difficulty, as Kaiko's (false: the game's own AI).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_aggression, -1, "WWE12", "The CPU attacks more, taunts less (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_moves, -1, "WWE12", "The CPU varies its attacks (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_finishers, -1, "WWE12", "The CPU sets up its finisher more often (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_pins, -1, "WWE12", "The CPU pins a downed opponent more often (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_weapons, -1, "WWE12", "The CPU fetches weapons more often (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_ai_ringout, -1, "WWE12", "The CPU follows an opponent out of the ring (-1 AUTO, 0 the game's, 1-10).");
REXCVAR_DEFINE_BOOL(wwe12_cpu_ai_log, false, "WWE12", "Log each CPU AI machine the levers change (dev).");
REXCVAR_DEFINE_INT32(wwe12_pin_bar_by_damage, 0, "WWE12",
                     "The kick-out bar's green zone narrows with the damage taken (0 = the game's own, 1-10).");
REXCVAR_DEFINE_BOOL(wwe12_cpu_ai_balancing, true, "WWE12",
                    "The CPU AI entry is OPTIONS > GAMEPLAY > MATCH OPTIONS > BALANCING's 4th (false: OPTIONS > "
                    "GRAPHICS' 4th, as before).");
REXCVAR_DEFINE_BOOL(wwe12_cpu_ai_screen, true, "WWE12",
                    "OPTIONS > GRAPHICS > CPU AI opens our CPU screen (every row, a help line; as Kaiko's CPU tab); "
                    "false: the game's option page with 4 rows.");
REXCVAR_DEFINE_INT32(wwe12_cpu_reversal_rates, -1, "WWE12",
                     "CPU reversal rates: BALANCING > A.I. REVERSALS' sliders x this / 5 (-1 = the sliders as set, "
                     "0-10).");
REXCVAR_DEFINE_INT32(wwe12_cpu_damage_level, -1, "WWE12",
                     "Damage as at this difficulty (-1 = the match's, 0 EASY, 1 NORMAL, 2 HARD, 3 LEGEND).");
REXCVAR_DEFINE_INT32(wwe12_cpu_momentum_level, -1, "WWE12",
                     "Momentum rates as at this difficulty (-1 = the match's, 0 EASY, 1 NORMAL, 2 HARD, 3 LEGEND).");
REXCVAR_DEFINE_BOOL(wwe12_pin_bar_humans_only, true, "WWE12",
                    "PIN BAR BY DAMAGE narrows only the bar of a superstar played from a pad.");
REXCVAR_DECLARE(uint32_t, user_language);
REXCVAR_DECLARE(bool, wwe12_title_belt_ringside);  // wwe12_title_belt.cpp

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
#include <rex/runtime.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "../launcher/toml_file.h"
#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

ImFont *Wwe12OverlayFont(bool bold);                // wwe12_display.cpp (Latin, accents; may be null)
rex::ui::ImGuiDrawer *Wwe12OverlayDrawer();         // wwe12_iquit.cpp
void Wwe12OverlayPost(std::function<void()> f);     // wwe12_iquit.cpp: runs f on the UI thread
void Wwe12MouseMenusDrop();                         // wwe12_mouse_menus.cpp: queued menu clicks dropped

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

// ==== the CPU screen (lot 2a) ================================================================

enum ScreenRow {
  kPresetRow, kChanceRow, kRatesRow, kDamageRow, kWindowRow, kPinRow, kMomentumRow,
  kCpuAiRow, kAggrRow, kMovesRow, kFinRow, kPinsRow, kKickRow, kWeapRow, kRingOutRow,
  kBeltRow,  // (not a CPU row: outside PRESET; wwe12_title_belt.cpp)
  kScreenRows
};
struct RowDef {
  const char *key;
  std::vector<int> values;  // [0] = the game's own
  int hard;                 // LEGEND+'s
  char kind;                // 'a' AUTO + numbers, 'p' AUTO + %, 'l' AUTO + levels, 'o' OFF + numbers,
                            // 'v' AUTO, OFF, numbers (a lever), 's' ORIGINAL / SMART AI, 'b' OFF / ON
};
const RowDef &Def(int row) {
  static const std::vector<int> kLever = {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  static const RowDef kDefs[kScreenRows] = {
      {"", {0, 1}, 1, 'x'},
      {"wwe12_cpu_reversal_chance", {-1, 0, 25, 50, 75, 100, 125, 150, 175, 200}, 200, 'p'},
      {"wwe12_cpu_reversal_rates", {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 10, 'a'},
      {"wwe12_cpu_damage_level", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_cpu_reversal_window", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_pin_bar_by_damage", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 10, 'o'},
      {"wwe12_cpu_momentum_level", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_cpu_ai_smart", {0, 1}, 1, 's'},
      {"wwe12_cpu_ai_aggression", kLever, 10, 'v'},
      {"wwe12_cpu_ai_moves", kLever, 10, 'v'},
      {"wwe12_cpu_ai_finishers", kLever, 10, 'v'},
      {"wwe12_cpu_ai_pins", kLever, 10, 'v'},
      {"wwe12_cpu_kickouts", kLever, 10, 'v'},
      {"wwe12_cpu_ai_weapons", kLever, 10, 'v'},
      {"wwe12_cpu_ai_ringout", kLever, 10, 'v'},
      {"wwe12_title_belt_ringside", {0, 1}, 0, 'b'},
  };
  return kDefs[row];
}

int CvarOf(int row) {
  switch (row) {
  case kChanceRow: return REXCVAR_GET(wwe12_cpu_reversal_chance);
  case kRatesRow: return REXCVAR_GET(wwe12_cpu_reversal_rates);
  case kDamageRow: return REXCVAR_GET(wwe12_cpu_damage_level);
  case kWindowRow: return REXCVAR_GET(wwe12_cpu_reversal_window);
  case kPinRow: return REXCVAR_GET(wwe12_pin_bar_by_damage);
  case kMomentumRow: return REXCVAR_GET(wwe12_cpu_momentum_level);
  case kCpuAiRow: return REXCVAR_GET(wwe12_cpu_ai_smart) ? 1 : 0;
  case kAggrRow: return REXCVAR_GET(wwe12_cpu_ai_aggression);
  case kMovesRow: return REXCVAR_GET(wwe12_cpu_ai_moves);
  case kFinRow: return REXCVAR_GET(wwe12_cpu_ai_finishers);
  case kPinsRow: return REXCVAR_GET(wwe12_cpu_ai_pins);
  case kKickRow: return REXCVAR_GET(wwe12_cpu_kickouts);
  case kWeapRow: return REXCVAR_GET(wwe12_cpu_ai_weapons);
  case kRingOutRow: return REXCVAR_GET(wwe12_cpu_ai_ringout);
  case kBeltRow: return REXCVAR_GET(wwe12_title_belt_ringside) ? 1 : 0;
  default: return 0;
  }
}

int ScreenIndex(int row) {  // the value shown: the nearest of the row's
  const RowDef &d = Def(row);
  const int v = CvarOf(row);
  if (v < d.values[0])
    return 0;
  int best = 0;
  for (int i = 1; i < int(d.values.size()); ++i)
    if (std::abs(d.values[i] - v) < std::abs(d.values[best] - v))
      best = i;
  return best;
}

// PRESET: 0 AUTO (every row the game's), 1 LEGEND+ (every row at its hard end), 2 CUSTOM.
int Preset() {
  bool game = true, hard = true;
  for (int r = kChanceRow; r < kBeltRow; ++r) {
    const int v = Def(r).values[ScreenIndex(r)];
    game = game && ScreenIndex(r) == 0;
    hard = hard && v == Def(r).hard;
  }
  return game ? 0 : hard ? 1 : 2;
}

struct ScreenTexts {
  const char *title, *label[kScreenRows], *help[kScreenRows], *preset[3], *off, *keys, *smart[2], *on;
};
constexpr ScreenTexts kScreenTexts[] = {
    {"CPU AI",
     {"PRESET", "CPU REVERSAL CHANCE", "CPU REVERSAL RATES", "DAMAGE", "REVERSAL WINDOW", "PIN BAR BY DAMAGE",
      "MOMENTUM", "CPU AI", "AI: AGGRESSION", "AI: MOVE VARIETY", "AI: FINISHERS", "AI: PINS", "AI: KICK-OUTS",
      "AI: WEAPONS", "AI: FOLLOWS YOU OUT", "TITLE BELT AT RINGSIDE"},
     {"AUTO: the CPU as the DIFFICULTY you pick in the game. LEGEND+: harder than LEGEND - every row below at its "
      "hard end.",
      "How often the CPU reverses, % of the game's own for the difficulty. AUTO: the game's. From the next match.",
      "BALANCING > A.I. REVERSALS' sliders, all at once: 5 = as you set them, 10 = twice, 0 = never. AUTO: your "
      "sliders.",
      "The damage as at this difficulty. AUTO: the match's difficulty.",
      "How long a reversal press counts, as at this difficulty (for everyone). AUTO: the match's difficulty.",
      "The kick-out bar's green zone narrows as you take damage. OFF: the game's.",
      "The momentum rates as at this difficulty. AUTO: the match's difficulty.",
      "ORIGINAL: the game's own AI. SMART AI: the rows below on AUTO follow the difficulty (keener on each).",
      "The CPU attacks more and taunts less. AUTO: as CPU AI says, OFF: the game's.",
      "The CPU varies its attacks: strong grapples, combos, corner moves. AUTO: as CPU AI says, OFF: the game's.",
      "The CPU goes for its finisher set-ups more often. AUTO: as CPU AI says, OFF: the game's.",
      "The CPU pins a downed opponent more often. AUTO: as CPU AI says, OFF: the game's.",
      "A pinned CPU that is little hurt kicks out more often. AUTO: as CPU AI says, OFF: the game's.",
      "The CPU fetches weapons more often. AUTO: as CPU AI says, OFF: the game's.",
      "With you outside the ring, the CPU comes after you instead of waiting. AUTO: as CPU AI says, OFF: the game's.",
      "ON: in a title match the title belt lies by the timekeeper's bell - pick it up and use it as a weapon. OFF: the "
      "game's."},
     {"AUTO", "LEGEND+", "CUSTOM"},
     "OFF",
     "UP / DOWN  ROW      LEFT / RIGHT  CHANGE      B  BACK",
     {"ORIGINAL", "SMART AI"},
     "ON"},
    {"IA DU CPU",
     {"PR\xC3\x89R\xC3\x89GLAGE", "CHANCE DE CONTRE DU CPU", "TAUX DE CONTRE DU CPU", "D\xC3\x89" "G\xC3\x82" "TS",
      "FEN\xC3\x8A" "TRE DE CONTRE", "BARRE DE TOMB\xC3\x89" " SELON D\xC3\x89" "G\xC3\x82" "TS", "MOMENTUM",
      "IA DU CPU", "IA : AGRESSIVIT\xC3\x89", "IA : VARI\xC3\x89T\xC3\x89 DES PRISES", "IA : FINISHERS",
      "IA : TOMB\xC3\x89S", "IA : D\xC3\x89" "GAGEMENTS", "IA : ARMES", "IA : TE SUIT DEHORS",
      "CEINTURE AU BORD DU RING"},
     {"AUTO : le CPU selon la DIFFICULT\xC3\x89 choisie dans le jeu. LEGEND+ : plus dur que LEGEND, chaque ligne "
      "\xC3\xA0 son maximum.",
      "La fr\xC3\xA9quence des contres du CPU, en % de celle du jeu. AUTO : celle du jeu. D\xC3\xA8s le prochain "
      "match.",
      "Les curseurs de \xC3\x89QUILIBRAGE > CONTRES DE L'IA, tous ensemble : 5 = vos r\xC3\xA9glages, 10 = le "
      "double, 0 = jamais. AUTO : vos r\xC3\xA9glages.",
      "Les d\xC3\xA9g\xC3\xA2ts comme \xC3\xA0 cette difficult\xC3\xA9. AUTO : celle du match.",
      "Le temps pendant lequel un contre compte, comme \xC3\xA0 cette difficult\xC3\xA9 (pour tous). AUTO : celle "
      "du match.",
      "La zone verte de la barre de tomb\xC3\xA9 r\xC3\xA9tr\xC3\xA9" "cit quand vous \xC3\xAAtes bless\xC3\xA9. "
      "NON : comme le jeu.",
      "La vitesse du momentum comme \xC3\xA0 cette difficult\xC3\xA9. AUTO : celle du match.",
      "D'ORIGINE : l'IA du jeu. IA MALIGNE : les lignes ci-dessous sur AUTO suivent la difficult\xC3\xA9.",
      "Le CPU attaque plus et provoque moins. AUTO : selon IA DU CPU, NON : comme le jeu.",
      "Le CPU varie ses attaques : prises fortes, encha\xC3\xAEnements, coins. AUTO : selon IA DU CPU, NON : comme "
      "le jeu.",
      "Le CPU pr\xC3\xA9pare plus souvent son finisher. AUTO : selon IA DU CPU, NON : comme le jeu.",
      "Le CPU fait plus souvent le tomb\xC3\xA9 sur un adversaire au sol. AUTO : selon IA DU CPU, NON : comme le "
      "jeu.",
      "Un CPU tomb\xC3\xA9 et peu bless\xC3\xA9 se d\xC3\xA9gage plus souvent. AUTO : selon IA DU CPU, NON : comme "
      "le jeu.",
      "Le CPU va chercher des armes plus souvent. AUTO : selon IA DU CPU, NON : comme le jeu.",
      "Quand vous sortez du ring, le CPU vient vous chercher au lieu d'attendre. AUTO : selon IA DU CPU, NON : "
      "comme le jeu.",
      "OUI : dans un match \xC3\xA0 titre, la ceinture est pos\xC3\xA9" "e pr\xC3\xA8s de la cloche ; "
      "ramassez-la et frappez avec. NON : comme le jeu."},
     {"AUTO", "LEGEND+", "PERSO"},
     "NON",
     "HAUT / BAS  LIGNE      GAUCHE / DROITE  CHANGER      B  RETOUR",
     {"D'ORIGINE", "IA MALIGNE"},
     "OUI"},
    {"CPU-KI",
     {"VOREINSTELLUNG", "KONTER-CHANCE DER CPU", "KONTER-RATEN DER CPU", "SCHADEN", "KONTER-ZEITFENSTER",
      "PIN-LEISTE NACH SCHADEN", "MOMENTUM", "CPU-KI", "KI: AGGRESSIVIT\xC3\x84T", "KI: GRIFF-VIELFALT",
      "KI: FINISHER", "KI: PINS", "KI: BEFREIEN", "KI: WAFFEN", "KI: FOLGT DIR RAUS", "TITELG\xC3\x9CRTEL AM RING"},
     {"AUTO: die CPU wie die im Spiel gew\xC3\xA4hlte SCHWIERIGKEIT. LEGEND+: schwerer als LEGENDE - jede Zeile am "
      "harten Ende.",
      "Wie oft die CPU kontert, in % der des Spiels. AUTO: die des Spiels. Ab dem n\xC3\xA4" "chsten Match.",
      "Die Regler von BALANCE > KI-KONTER, alle zusammen: 5 = deine Einstellung, 10 = doppelt, 0 = nie. AUTO: deine "
      "Regler.",
      "Der Schaden wie auf dieser Schwierigkeit. AUTO: die des Matches.",
      "Wie lange ein Konterdruck z\xC3\xA4hlt, wie auf dieser Schwierigkeit (f\xC3\xBCr alle). AUTO: die des "
      "Matches.",
      "Die gr\xC3\xBCne Zone der Befreiungsleiste wird mit dem Schaden kleiner. AUS: wie das Spiel.",
      "Das Momentum wie auf dieser Schwierigkeit. AUTO: die des Matches.",
      "ORIGINAL: die KI des Spiels. SMART-KI: die Zeilen darunter auf AUTO folgen der Schwierigkeit.",
      "Die CPU greift mehr an und posiert weniger. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Die CPU variiert ihre Angriffe: starke Griffe, Kombos, Ecken. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Die CPU bereitet \xC3\xB6" "fter ihren Finisher vor. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Die CPU pinnt einen liegenden Gegner \xC3\xB6" "fter. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Eine wenig verletzte CPU befreit sich \xC3\xB6" "fter aus dem Pin. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Die CPU holt \xC3\xB6" "fter Waffen. AUTO: wie CPU-KI, AUS: wie das Spiel.",
      "Bist du au\xC3\x9F" "erhalb des Rings, kommt die CPU dir nach, statt zu warten. AUTO: wie CPU-KI, AUS: wie "
      "das Spiel.",
      "AN: in einem Titelmatch liegt der Titelg\xC3\xBCrtel bei der Glocke - aufheben und als Waffe nutzen. AUS: "
      "wie das Spiel."},
     {"AUTO", "LEGEND+", "EIGENE"},
     "AUS",
     "OBEN / UNTEN  ZEILE      LINKS / RECHTS  \xC3\x84NDERN      B  ZUR\xC3\x9C" "CK",
     {"ORIGINAL", "SMART-KI"},
     "AN"},
    {"IA DE LA CPU",
     {"PREAJUSTE", "CONTRAATAQUES DE LA CPU", "TASAS DE CONTRAATAQUE", "DA\xC3\x91O", "VENTANA DE CONTRAATAQUE",
      "BARRA DE PIN SEG\xC3\x9AN DA\xC3\x91O", "MOMENTUM", "IA DE LA CPU", "IA: AGRESIVIDAD", "IA: VARIEDAD",
      "IA: FINISHERS", "IA: PINES", "IA: SE LIBERA", "IA: ARMAS", "IA: TE SIGUE FUERA",
      "CINTUR\xC3\x93N JUNTO AL RING"},
     {"AUTO: la CPU seg\xC3\xBAn la DIFICULTAD elegida en el juego. LEGEND+: m\xC3\xA1s dif\xC3\xAD" "cil que "
      "LEYENDA, cada fila al m\xC3\xA1ximo.",
      "Cu\xC3\xA1nto contraataca la CPU, en % de lo del juego. AUTO: lo del juego. Desde el pr\xC3\xB3ximo combate.",
      "Los controles de EQUILIBRIO > CONTRAATAQUES DE LA IA, todos juntos: 5 = tus ajustes, 10 = el doble, 0 = "
      "nunca. AUTO: tus ajustes.",
      "El da\xC3\xB1o como en esta dificultad. AUTO: la del combate.",
      "Cu\xC3\xA1nto tiempo cuenta un contraataque, como en esta dificultad (para todos). AUTO: la del combate.",
      "La zona verde de la barra de pin se reduce con el da\xC3\xB1o. NO: como el juego.",
      "El momentum como en esta dificultad. AUTO: la del combate.",
      "ORIGINAL: la IA del juego. IA LISTA: las filas de abajo en AUTO siguen la dificultad.",
      "La CPU ataca m\xC3\xA1s y provoca menos. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: como el juego.",
      "La CPU var\xC3\xAD" "a sus ataques: llaves fuertes, combos, esquinas. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: "
      "como el juego.",
      "La CPU prepara su finisher m\xC3\xA1s a menudo. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: como el juego.",
      "La CPU cubre m\xC3\xA1s a menudo a un rival en el suelo. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: como el juego.",
      "Una CPU poco da\xC3\xB1" "ada se libera m\xC3\xA1s a menudo del pin. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: "
      "como el juego.",
      "La CPU busca armas m\xC3\xA1s a menudo. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: como el juego.",
      "Si sales del ring, la CPU va a por ti en vez de esperar. AUTO: seg\xC3\xBAn IA DE LA CPU, NO: como el "
      "juego.",
      "S\xC3\x8D: en un combate por el t\xC3\xADtulo, el cintur\xC3\xB3n est\xC3\xA1 junto a la campana; "
      "c\xC3\xB3gelo y \xC3\xBAsalo como arma. NO: como el juego."},
     {"AUTO", "LEGEND+", "PROPIO"},
     "NO",
     "ARRIBA / ABAJO  FILA      IZQUIERDA / DERECHA  CAMBIAR      B  VOLVER",
     {"ORIGINAL", "IA LISTA"},
     "S\xC3\x8D"},
    {"IA DELLA CPU",
     {"PREIMPOSTAZIONE", "CONTROMOSSE DELLA CPU", "TASSI DI CONTROMOSSA", "DANNI", "FINESTRA DI CONTROMOSSA",
      "BARRA DI SCHIENAMENTO DA DANNI", "MOMENTUM", "IA DELLA CPU", "IA: AGGRESSIVIT\xC3\x80", "IA: VARIET\xC3\x80",
      "IA: FINISHER", "IA: SCHIENAMENTI", "IA: SI LIBERA", "IA: ARMI", "IA: TI SEGUE FUORI",
      "CINTURA A BORDO RING"},
     {"AUTO: la CPU secondo la DIFFICOLT\xC3\x80 scelta nel gioco. LEGEND+: pi\xC3\xB9 difficile di LEGGENDA, "
      "ogni riga al massimo.",
      "Quanto spesso la CPU contrattacca, in % di quella del gioco. AUTO: quella del gioco. Dal prossimo incontro.",
      "I cursori di BILANCIAMENTO > CONTROMOSSE IA, tutti insieme: 5 = le tue impostazioni, 10 = il doppio, 0 = "
      "mai. AUTO: i tuoi cursori.",
      "I danni come a questa difficolt\xC3\xA0. AUTO: quella dell'incontro.",
      "Quanto conta una contromossa, come a questa difficolt\xC3\xA0 (per tutti). AUTO: quella dell'incontro.",
      "La zona verde della barra di schienamento si riduce con i danni. NO: come il gioco.",
      "Il momentum come a questa difficolt\xC3\xA0. AUTO: quella dell'incontro.",
      "ORIGINALE: l'IA del gioco. IA FURBA: le righe sotto su AUTO seguono la difficolt\xC3\xA0.",
      "La CPU attacca di pi\xC3\xB9 e provoca di meno. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "La CPU varia gli attacchi: prese forti, combo, angoli. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "La CPU prepara pi\xC3\xB9 spesso la sua finisher. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "La CPU schiena pi\xC3\xB9 spesso un avversario a terra. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "Una CPU poco ferita si libera pi\xC3\xB9 spesso dallo schienamento. AUTO: come IA DELLA CPU, NO: come il "
      "gioco.",
      "La CPU prende armi pi\xC3\xB9 spesso. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "Se esci dal ring, la CPU ti insegue invece di aspettare. AUTO: come IA DELLA CPU, NO: come il gioco.",
      "S\xC3\x8C: in un incontro titolato la cintura \xC3\xA8 accanto alla campana; raccoglila e usala come "
      "arma. NO: come il gioco."},
     {"AUTO", "LEGEND+", "PERSONALE"},
     "NO",
     "SU / GI\xC3\x99  RIGA      SINISTRA / DESTRA  CAMBIA      B  INDIETRO",
     {"ORIGINALE", "IA FURBA"},
     "S\xC3\x8C"},
};
const ScreenTexts &ST() { return kScreenTexts[CurrentLang()]; }

std::string ScreenValue(int row) {
  const ScreenTexts &s = ST();
  if (row == kPresetRow)
    return s.preset[Preset()];
  const RowDef &d = Def(row);
  const int i = ScreenIndex(row);
  if (d.kind == 's')
    return s.smart[i ? 1 : 0];
  if (d.kind == 'b')
    return i ? s.on : s.off;
  if (i == 0)
    return d.kind == 'o' ? s.off : "AUTO";
  const int v = d.values[i];
  if (d.kind == 'v' && v == 0)
    return s.off;
  switch (d.kind) {
  case 'p': return std::to_string(v) + "%";
  case 'l': return kTexts[CurrentLang()].level[std::clamp(v, 0, 3)];
  default: return std::to_string(v);
  }
}

constexpr int kShown = 9;  // rows on screen; more scroll with the cursor
std::mutex g_screen_mutex;
std::atomic<bool> g_screen_open{false}, g_screen_up{false};
int g_row = 0, g_top = 0;          // (g_screen_mutex)
std::set<int> g_changed_rows;      // (g_screen_mutex) saved to wwe12.toml when the screen closes
u16 g_pad_before[4] = {}, g_hold[4] = {};
std::atomic<int64_t> g_back_from{0}, g_back_until{0};  // B pressed for the page under the screen once it closes

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void SetRow(int row, int value) {  // (g_screen_mutex held)
  rex::cvar::SetFlagByName(Def(row).key, std::to_string(value));
  g_changed_rows.insert(row);
}

void Step(int row, int dir) {  // (g_screen_mutex held) left / right on a row
  if (row == kPresetRow) {
    const bool hard = Preset() != 1;  // AUTO <-> LEGEND+ (CUSTOM: either way, by the direction)
    const bool to_hard = Preset() == 2 ? dir > 0 : hard;
    for (int r = kChanceRow; r < kBeltRow; ++r)
      SetRow(r, to_hard ? Def(r).hard : Def(r).values[0]);
    BD_INFO("[cpu ai] screen: preset {}", to_hard ? "LEGEND+" : "AUTO");
    return;
  }
  const RowDef &d = Def(row);
  const int i = std::clamp(ScreenIndex(row) + dir, 0, int(d.values.size()) - 1);
  if (i != ScreenIndex(row))
    SetRow(row, d.values[i]);
}

void KeepInView() {  // (g_screen_mutex held)
  g_row = std::clamp(g_row, 0, kScreenRows - 1);
  if (g_row < g_top)
    g_top = g_row;
  if (g_row >= g_top + kShown)
    g_top = g_row - kShown + 1;
  g_top = std::clamp(g_top, 0, std::max(0, kScreenRows - kShown));
}

void SaveChanged() {  // (g_screen_mutex held)
  if (g_changed_rows.empty() || g_toml_path.empty())
    return;
  TomlFile f;
  if (!f.Load(g_toml_path))
    return;
  for (int r : g_changed_rows)
    if (Def(r).kind == 's' || Def(r).kind == 'b')  // (booleans: "true" / "false", as the cvar reads them)
      f.SetBool(Def(r).key, CvarOf(r) != 0);
    else
      f.SetInt(Def(r).key, CvarOf(r));  // (only the rows changed: no key in the shipped wwe12.toml)
  if (f.Save())
    BD_INFO("[cpu ai] settings saved to {}", rex::path_to_utf8(g_toml_path));
  g_changed_rows.clear();
}

void CloseScreen() {  // (g_screen_mutex held) any thread
  if (!g_screen_open.exchange(false))
    return;
  SaveChanged();
  Wwe12MouseMenusDrop();  // (the clicks queued meanwhile would reach the page)
  const int64_t now = NowMs();
  g_back_from = now + 60;  // B for the page under it: back to GRAPHICS
  g_back_until = now + 200;
  BD_INFO("[cpu ai] screen closed: chance {}, rates {}, damage {}, window {}, pin bar {}, momentum {}, kick-outs {}",
          REXCVAR_GET(wwe12_cpu_reversal_chance), REXCVAR_GET(wwe12_cpu_reversal_rates),
          REXCVAR_GET(wwe12_cpu_damage_level), REXCVAR_GET(wwe12_cpu_reversal_window),
          REXCVAR_GET(wwe12_pin_bar_by_damage), REXCVAR_GET(wwe12_cpu_momentum_level),
          REXCVAR_GET(wwe12_cpu_kickouts));
}

class CpuScreen final : public rex::ui::ImGuiDialog {
 public:
  explicit CpuScreen(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnClose() override { g_screen_up = false; }
  void OnDraw(ImGuiIO &io) override {
    if (!g_screen_open.load()) {
      Close();
      return;
    }
    std::lock_guard<std::mutex> lock(g_screen_mutex);
    const ScreenTexts &s = ST();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y, k = std::max(0.5f, H / 1080.0f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *bold = Wwe12OverlayFont(true), *text = Wwe12OverlayFont(false);
    if (!bold)
      bold = ImGui::GetFont();
    if (!text)
      text = bold;
    auto put = [&](ImFont *f, float px, float x, float y, ImU32 col, const char *str) {
      dl->AddText(f, px, ImVec2(x + 2 * k, y + 2 * k), IM_COL32(0, 0, 0, 200), str);
      dl->AddText(f, px, ImVec2(x, y), col, str);
    };
    // An opaque screen: the game's page under it (its rows, its ACCEPT / BACK bar) must not show (user's shot,
    // 2026-12-20). Dark, a little lighter in the middle, as the game's menus.
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(W, H * 0.5f), IM_COL32(8, 8, 12, 255), IM_COL32(8, 8, 12, 255),
                                IM_COL32(26, 26, 34, 255), IM_COL32(26, 26, 34, 255));
    dl->AddRectFilledMultiColor(ImVec2(0, H * 0.5f), ImVec2(W, H), IM_COL32(26, 26, 34, 255),
                                IM_COL32(26, 26, 34, 255), IM_COL32(8, 8, 12, 255), IM_COL32(8, 8, 12, 255));
    const float x0 = W * 0.5f - 640 * k, x1 = W * 0.5f + 640 * k, y0 = H * 0.08f, y1 = H * 0.92f;
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(16, 16, 22, 255), 6 * k);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(185, 0, 0, 255), 6 * k, 0, 2 * k);
    const float pad = 30 * k, title_px = 46 * k;
    // the title on a red band, as the game's OPTIONS headers
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + pad * 0.7f + title_px + 10 * k), IM_COL32(150, 0, 0, 255), 6 * k,
                      ImDrawFlags_RoundCornersTop);
    put(bold, title_px, x0 + pad, y0 + pad * 0.7f, IM_COL32(255, 255, 255, 255), s.title);
    // the rows
    const float ly0 = y0 + pad * 0.7f + title_px + 24 * k, rh = 62 * k, gap = 8 * k;
    const float rx0 = x0 + pad, rx1 = x1 - pad, vx = rx0 + (rx1 - rx0) * 0.58f;
    const float px = 28 * k;
    static ImVec2 s_last_mouse(-1, -1);
    const bool moved = io.MousePos.x != s_last_mouse.x || io.MousePos.y != s_last_mouse.y;
    s_last_mouse = io.MousePos;
    int hovered = -1;
    for (int n = 0; n < kShown && g_top + n < kScreenRows; ++n) {
      const int r = g_top + n;
      const float ry = ly0 + n * (rh + gap);
      if (io.MousePos.x >= rx0 && io.MousePos.x < rx1 && io.MousePos.y >= ry && io.MousePos.y < ry + rh)
        hovered = r;
      const bool sel = r == g_row;
      dl->AddRectFilled(ImVec2(rx0, ry), ImVec2(rx1, ry + rh), sel ? IM_COL32(185, 0, 0, 235) : IM_COL32(44, 44, 54, 235),
                        3 * k);
      if (r == kPresetRow)  // (a line under PRESET, as Kaiko's)
        dl->AddLine(ImVec2(rx0, ry + rh + gap * 0.5f), ImVec2(rx1, ry + rh + gap * 0.5f), IM_COL32(185, 0, 0, 160), k);
      const ImVec2 ls = text->CalcTextSizeA(px, FLT_MAX, 0.f, s.label[r]);
      put(text, px, rx0 + 18 * k, ry + (rh - ls.y) * 0.5f, IM_COL32(255, 255, 255, 255), s.label[r]);
      const std::string v = ScreenValue(r);
      const ImVec2 vs = bold->CalcTextSizeA(px, FLT_MAX, 0.f, v.c_str());
      const float vc = (vx + rx1) * 0.5f;
      put(bold, px, vc - vs.x * 0.5f, ry + (rh - vs.y) * 0.5f,
          sel ? IM_COL32(255, 255, 255, 255) : IM_COL32(230, 190, 60, 255), v.c_str());
      if (sel) {
        put(bold, px, vx, ry + (rh - vs.y) * 0.5f, IM_COL32(255, 255, 255, 255), "<");
        const ImVec2 gs = bold->CalcTextSizeA(px, FLT_MAX, 0.f, ">");
        put(bold, px, rx1 - 18 * k - gs.x, ry + (rh - vs.y) * 0.5f, IM_COL32(255, 255, 255, 255), ">");
      }
    }
    // more above / below
    const float ax = (x0 + x1) * 0.5f, tri = 10 * k;
    if (g_top > 0)
      dl->AddTriangleFilled(ImVec2(ax - tri, ly0 - 6 * k), ImVec2(ax + tri, ly0 - 6 * k), ImVec2(ax, ly0 - 6 * k - tri),
                            IM_COL32(230, 190, 60, 255));
    const float lend = ly0 + kShown * (rh + gap);
    if (g_top + kShown < kScreenRows)
      dl->AddTriangleFilled(ImVec2(ax - tri, lend), ImVec2(ax + tri, lend), ImVec2(ax, lend + tri),
                            IM_COL32(230, 190, 60, 255));
    // the mouse: hover = the row, click = change (left of the value's middle: back), wheel, right click = back
    if (hovered >= 0 && moved)
      g_row = hovered;
    if (io.MouseClicked[0] && hovered >= 0) {
      g_row = hovered;
      Step(hovered, io.MousePos.x < (vx + rx1) * 0.5f && io.MousePos.x >= vx ? -1 : 1);
    }
    if (io.MouseWheel != 0.f) {
      g_row += io.MouseWheel > 0 ? -1 : 1;
      KeepInView();
    }
    if (io.MouseClicked[1]) {
      CloseScreen();
      return;
    }
    // the help line of the row, the keys
    const float help_px = 24 * k, foot_px = 22 * k;
    const float hy = y1 - pad - foot_px - 20 * k - help_px * 2.4f;
    dl->AddLine(ImVec2(rx0, hy - 12 * k), ImVec2(rx1, hy - 12 * k), IM_COL32(120, 120, 130, 200), k);
    dl->AddText(text, help_px, ImVec2(rx0, hy), IM_COL32(220, 220, 220, 255), s.help[g_row], nullptr, rx1 - rx0);
    const ImVec2 ks = text->CalcTextSizeA(foot_px, FLT_MAX, 0.f, s.keys);
    put(text, foot_px, (x0 + x1) * 0.5f - ks.x * 0.5f, y1 - pad - foot_px, IM_COL32(255, 255, 255, 255), s.keys);
  }
};

}  // namespace

// From the XInputGetState hook (wwe12_intros.cpp), every pad: -1 = the screen is open (the whole pad hidden from the
// game); else the buttons to hide (still held from the screen).
uint16_t Wwe12AttireEntrancesPad(uint32_t user, uint16_t buttons, int16_t lx);  // wwe12_attire_entrances.cpp
int Wwe12CpuAiPad(uint32_t user, uint16_t buttons, int16_t lx, int16_t ly) {
  if (user >= 4)
    return 0;
  // (CREATE AN ENTRANCE's ATTIRE line: LEFT / RIGHT while its box is open; never with our screen open)
  if (!g_screen_open.load())
    if (const uint16_t attire = Wwe12AttireEntrancesPad(user, buttons, lx)) {
      g_pad_before[user] = buttons;
      return attire;
    }
  const u16 before = g_pad_before[user];
  g_pad_before[user] = buttons;
  if (!g_screen_open.load()) {
    g_hold[user] &= buttons;
    return g_hold[user];
  }
  constexpr u16 kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008, kStart = 0x0010, kA = 0x1000,
                kB = 0x2000;
  u16 dir = u16(buttons & (kUp | kDown | kLeft | kRight));
  if (ly > 16000) dir |= kUp;
  if (ly < -16000) dir |= kDown;
  if (lx < -16000) dir |= kLeft;
  if (lx > 16000) dir |= kRight;
  static u16 s_dir[4] = {};
  static int64_t s_next[4] = {};
  const int64_t now = NowMs();
  u16 step = 0;
  if (dir != s_dir[user]) {
    step = u16(dir & ~s_dir[user]);
    s_next[user] = now + 400;
  } else if (dir && now >= s_next[user]) {
    step = dir;
    s_next[user] = now + 110;
  }
  s_dir[user] = dir;
  const u16 newly = u16(buttons & ~before);
  std::lock_guard<std::mutex> lock(g_screen_mutex);
  if (newly & (kB | kStart)) {
    g_hold[user] = buttons;
    CloseScreen();
    return -1;
  }
  if (step & kUp) g_row = g_row > 0 ? g_row - 1 : kScreenRows - 1;
  if (step & kDown) g_row = g_row < kScreenRows - 1 ? g_row + 1 : 0;
  KeepInView();
  if (step & kLeft) Step(g_row, -1);
  if (step & kRight) Step(g_row, 1);
  if (newly & kA) Step(g_row, 1);
  return -1;
}

// The same hook, player 1: B pressed for the page under the screen once it closed (back to GRAPHICS).
uint16_t Wwe12CpuAiPress() {
  const int64_t now = NowMs();
  return now >= g_back_from.load() && now < g_back_until.load() ? 0x2000 : 0;
}

namespace {
void OpenScreen() {  // game thread (the page's Init)
  if (g_screen_open.load())
    return;
  {
    std::lock_guard<std::mutex> lock(g_screen_mutex);
    g_row = 0;
    g_top = 0;
    g_changed_rows.clear();
  }
  g_screen_open = true;
  BD_INFO("[cpu ai] screen opened (preset {})", Preset());
  if (!g_screen_up.exchange(true)) {
    if (Wwe12OverlayDrawer())
      Wwe12OverlayPost([] {
        if (rex::ui::ImGuiDrawer *d = Wwe12OverlayDrawer())
          new CpuScreen(d);  // deletes itself once closed
        else
          g_screen_up = false;
      });
    else {
      g_screen_up = false;
      g_screen_open = false;
      BD_WARN("[cpu ai] no overlay drawer: the game's page instead");
    }
  }
}
}  // namespace

void Wwe12CpuAiInit(std::filesystem::path toml_path) { g_toml_path = std::move(toml_path); }

bool Wwe12CpuAiMenuEnabled() { return REXCVAR_GET(wwe12_cpu_ai_page); }

bool Wwe12CpuAiInBalancing() { return REXCVAR_GET(wwe12_cpu_ai_balancing); }

const uint8_t *Wwe12CpuAiPageScript(size_t *size) {
  *size = sizeof(kCpuAiPage);
  return kCpuAiPage;
}

void Wwe12CpuAiPageInit(uint32_t array) {
  if (REXCVAR_GET(wwe12_cpu_ai_screen))
    OpenScreen();  // (over the page; the page's rows stay as they are, its Update ignored)
  for (int r = 0; r < kRows; ++r) {
    bd::mem::store<u32>(array + u32(r) * 4, u32(Index(r)));
    bd::mem::store<u32>(array + u32(kRows + r) * 4, 1);
    bd::mem::store<u32>(array + u32(2 * kRows + r) * 4, u32(kCount[r] - 1));
  }
  BD_INFO("[cpu ai] page: chance {} %, window {}, kick-outs {}, pin bar {}", REXCVAR_GET(wwe12_cpu_reversal_chance),
          REXCVAR_GET(wwe12_cpu_reversal_window), REXCVAR_GET(wwe12_cpu_kickouts), REXCVAR_GET(wwe12_pin_bar_by_damage));
}

void Wwe12CpuAiPageUpdate(uint32_t array) {
  if (REXCVAR_GET(wwe12_cpu_ai_screen)) {
    BD_INFO("[cpu ai] page left (the screen set the values)");
    return;
  }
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

// ==== the levers' values (lot 2b) =========================================================

namespace {
enum Lever { kLeverAggr, kLeverMoves, kLeverFin, kLeverPins, kLeverKick, kLeverWeap, kLeverRingOut, kLevers };
// SMART AI's AUTO by difficulty (EASY .. LEGEND), Kaiko's kSmartAuto (aggression, moves, finishers, pins, kick-outs,
// weapons, ring-out).
constexpr int kSmartAuto[4][kLevers] = {
    {3, 5, 4, 3, 2, 3, 5}, {5, 6, 6, 5, 4, 4, 7}, {7, 8, 8, 7, 7, 6, 8}, {9, 9, 10, 9, 8, 8, 9}};
int MatchDifficulty() { return std::clamp(int(bd::mem::load<u8>(0x8317C850u + 12382)), 0, 3); }
// A lever's value now: its row (0-10), or on AUTO (-1) SMART AI's for the difficulty (0 with the game's AI).
int EffectiveLever(int row_value, int lever) {
  if (row_value >= 0)
    return std::clamp(row_value, 0, 10);
  return REXCVAR_GET(wwe12_cpu_ai_smart) ? kSmartAuto[MatchDifficulty()][lever] : 0;
}
}  // namespace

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
  const int level = EffectiveLever(REXCVAR_GET(wwe12_cpu_kickouts), kLeverKick);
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
  if (REXCVAR_GET(wwe12_pin_bar_humans_only) && bd::mem::try_load<u32>(actor + 1760) >= 4)
    return;  // (the CPU's: as the game's)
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

// ==== lot 2a: reversal rates, damage, momentum ==================================================

namespace {
constexpr u32 kOptionsBlock = 0x8317C850u;  // sub_8267CF38's block: +12382 the difficulty, +12432.. the AI reversals
constexpr u32 kDifficulty = 12382, kAiReversals = 12432;

using Original = void (*)(PPCContext &, u8 *);

// CPU REVERSAL RATES: during one getter, BALANCING > A.I. REVERSALS' four bytes x the setting / 5.
void WithRates(PPCContext &ctx, u8 *base, Original original) {
  const int rates = REXCVAR_GET(wwe12_cpu_reversal_rates);
  if (rates < 0) {
    original(ctx, base);
    return;
  }
  u8 kept[4];
  for (u32 i = 0; i < 4; ++i) {
    kept[i] = bd::mem::load<u8>(kOptionsBlock + kAiReversals + i);
    bd::mem::store<u8>(kOptionsBlock + kAiReversals + i, u8(std::clamp(int(kept[i]) * Clamp(rates, 0, 10) / 5, 0, 255)));
  }
  original(ctx, base);
  for (u32 i = 0; i < 4; ++i)
    bd::mem::store<u8>(kOptionsBlock + kAiReversals + i, kept[i]);
  static std::atomic<int> told{0};
  if (told.fetch_add(1) < 4)
    BD_INFO("[cpu ai] reversal rates x {}/5 (sliders {} {} {} {}): {}", rates, kept[0], kept[1], kept[2], kept[3],
            ctx.r3.s32);
}

// MOMENTUM: during one call, the difficulty reads as the chosen level (Kaiko's WithLevel).
void WithLevel(PPCContext &ctx, u8 *base, Original original, int level) {
  if (level < 0) {
    original(ctx, base);
    return;
  }
  const u8 kept = bd::mem::load<u8>(kOptionsBlock + kDifficulty);
  bd::mem::store<u8>(kOptionsBlock + kDifficulty, u8(Clamp(level, 0, 3)));
  original(ctx, base);
  bd::mem::store<u8>(kOptionsBlock + kDifficulty, kept);
}
}  // namespace

#define WWE12_CPU_RATES_HOOK(name)                                         \
  REX_EXTERN(__imp__##name);                                               \
  extern "C" REX_FUNC(name) { WithRates(ctx, base, __imp__##name); }
WWE12_CPU_RATES_HOOK(sub_82981248)
WWE12_CPU_RATES_HOOK(sub_82981328)
WWE12_CPU_RATES_HOOK(sub_82981408)
WWE12_CPU_RATES_HOOK(sub_829814E8)
WWE12_CPU_RATES_HOOK(sub_829815C8)
WWE12_CPU_RATES_HOOK(sub_829816A8)
WWE12_CPU_RATES_HOOK(sub_82981788)
WWE12_CPU_RATES_HOOK(sub_82981868)
WWE12_CPU_RATES_HOOK(sub_82981948)
#undef WWE12_CPU_RATES_HOOK

// DAMAGE: the scale of a level, asked with the level in r3 (sub_82248730 only).
REX_EXTERN(__imp__sub_82276930);
extern "C" REX_FUNC(sub_82276930) {
  const int level = REXCVAR_GET(wwe12_cpu_damage_level);
  if (level >= 0)
    ctx.r3.u64 = u64(Clamp(level, 0, 3));
  __imp__sub_82276930(ctx, base);
}

// MOMENTUM: the two momentum rates.
REX_EXTERN(__imp__sub_8224A818);
extern "C" REX_FUNC(sub_8224A818) {
  WithLevel(ctx, base, __imp__sub_8224A818, REXCVAR_GET(wwe12_cpu_momentum_level));
}
REX_EXTERN(__imp__sub_8224AA70);
extern "C" REX_FUNC(sub_8224AA70) {
  WithLevel(ctx, base, __imp__sub_8224AA70, REXCVAR_GET(wwe12_cpu_momentum_level));
}

// ==== lot 2b: the AI levers =====================================================================
//
// The AI's decisions are state machines in com.pac AIE/S999 (the "JUDE" format, as SvR 2011's: Kaiko's docs/CPU_AI.md).
// A state is 32 bytes: the name id (AIDB/STR) at +0, four slots (type u16, a u16, b u16) at +4 + k x 6, four next
// states (bytes) at +28 + k, a next state number k at first + k x 32. The runner sub_829B7BD0 (SvR 2011's
// sub_828526E0; its object: +0 the machine's first state, +4 the current one) plays one: type 5 "go-chance" (carry on
// with chance a %, else give the machine up), type 3 the percentage pick sub_829B79F0 (the slots' a sum to 100),
// type 4 a condition branch, actions from 10 up. Kaiko's way, kept: for one run, the machine's chances as the levers
// have them, then the game's back. No draw added, no state or branch added or removed.
// WWE '12's data (read 2026-12-20): its attack machines have no pin go-chance (SvR 2011's 5 % after an attack on a
// hurt opponent); its pins come from picks whose branch pins (actions 22 PinFall, 336 PinFallH: DownNearN's 40 %), so
// PINS moves those picks' pin branches up to 80 % at 10. Ring-out: WalkROWeapon and NoCountOutAct's "go out" branches
// (actions 196 / 197 / 181 / 253 in any slot) up to 85 %.

namespace {
enum MachineClass : u8 { kClsNone, kClsAttack, kClsSetup, kClsRingOut, kClsWeapon };
const std::unordered_map<u32, MachineClass> &MachineClasses() {
  static const std::unordered_map<u32, MachineClass> map = {
#include "wwe12_cpu_ai_machines.inc"
  };
  return map;
}

constexpr u32 kStateSize = 32, kMaxStates = 64;
struct SmState {
  u8 *p;
  u32 R16(u32 o) const { return u32(p[o]) << 8 | p[o + 1]; }
  u32 type(int k) const { return R16(4 + k * 6); }
  u32 a(int k) const { return R16(6 + k * 6); }
  u32 next(int k) const { return p[28 + k]; }
  bool used(int k) const { return type(k) || a(k) || R16(8 + k * 6); }
  void set_a(int k, u32 v) { p[6 + k * 6] = u8(v >> 8), p[7 + k * 6] = u8(v); }
};
enum SmKind { kSmOther, kSmEmote, kSmTaunt, kSmSelectEmote, kSmCentre, kSmGoOut, kSmPinCheck, kSmLevel, kSmPin };

struct SmTuning {
  int aggr = 0, moves = 0, fin = 0, pins = 0, weap = 0, ringout = 0;
  bool operator==(const SmTuning &) const = default;
  bool none() const { return *this == SmTuning{}; }
};
struct SmMachine {
  u32 name = 0, states = 0;
  std::vector<u8> own, changed;  // the game's bytes, and the levers'
  SmTuning tuning{-1, -1, -1, -1, -1, -1};
  int changes = 0;
};
std::recursive_mutex g_sm_mutex;
std::unordered_map<u32, SmMachine> g_sm;  // by the first state's address
thread_local int t_sm_depth = 0;

u32 SmReach(const u8 *first) {  // the states a machine reaches (the highest + 1); 0: not a machine
  bool seen[kMaxStates] = {true};
  u32 stack[kMaxStates] = {0}, top = 1, count = 1;
  while (top) {
    SmState s{const_cast<u8 *>(first) + stack[--top] * kStateSize};
    for (int k = 0; k < 4; ++k) {
      if (!s.used(k) && !s.next(k))
        continue;
      const u32 n = s.next(k);
      if (n >= kMaxStates)
        return 0;
      if (!seen[n])
        seen[n] = true, stack[top++] = n, count = std::max(count, n + 1);
    }
  }
  return count;
}

SmKind SmKindOf(u8 *bytes, u32 states, u32 i, int depth = 0) {
  if (i >= states)
    return kSmOther;
  SmState s{bytes + i * kStateSize};
  const u32 t0 = s.type(0);
  if (t0 == 13)
    return kSmTaunt;
  if (t0 == 195)
    return kSmCentre;
  if (t0 == 4 && s.a(0) >= 192 && s.a(0) <= 197)
    return kSmPinCheck;
  if (t0 == 4 && s.a(0) == 200)
    return kSmLevel;
  bool any = false, all8 = true, all3 = true, emotes = true, out = false, pin = false;
  for (int k = 0; k < 4; ++k) {
    if (!s.used(k))
      continue;
    any = true;
    const u32 t = s.type(k);
    out = out || t == 196 || t == 197 || t == 181 || t == 253;
    pin = pin || t == 22 || t == 336;
    if (t != 8)
      all8 = false;
    if (t != 3)
      all3 = false;
    else if (depth || SmKindOf(bytes, states, s.next(k), 1) != kSmEmote)
      emotes = false;
  }
  if (out)
    return kSmGoOut;
  if (pin)
    return kSmPin;
  if (any && all8)
    return kSmEmote;
  if (any && all3 && emotes)
    return kSmSelectEmote;
  return kSmOther;
}

void SmSetPick(SmState s, const std::array<double, 4> &w, int total) {
  int sum = 0, big = -1;
  std::array<int, 4> v{};
  for (int k = 0; k < 4; ++k) {
    if (s.type(k) != 3)
      continue;
    v[k] = std::clamp(int(std::lround(w[k])), 0, 100);
    sum += v[k];
    if (big < 0 || v[k] > v[big])
      big = k;
  }
  if (big < 0)
    return;
  v[big] = std::clamp(v[big] + total - sum, 0, 100);
  for (int k = 0; k < 4; ++k)
    if (s.type(k) == 3)
      s.set_a(k, u32(v[k]));
}

// A pick's branches of one kind moved to `want` of the total (the others scaled to keep the sum).
bool SmRaise(std::array<double, 4> &w, const std::array<SmKind, 4> &kind, SmState o, int total, SmKind which,
             double share, int lever) {
  double go = 0;
  for (int k = 0; k < 4; ++k)
    if (o.type(k) == 3 && kind[k] == which)
      go += w[k];
  const double want = go + (share * total - go) * lever / 10.0;
  if (!(go > 0 && go < total && want > go))
    return false;
  for (int k = 0; k < 4; ++k)
    if (o.type(k) == 3)
      w[k] *= kind[k] == which ? want / go : (total - want) / (total - go);
  return true;
}

int SmTransform(SmMachine &m, MachineClass cls, const SmTuning &t) {
  m.changed = m.own;
  u8 *own = m.own.data();
  int changes = 0;
  std::vector<bool> level_step(m.states, false);
  for (u32 i = 0; i < m.states; ++i)
    if (SmKindOf(own, m.states, i) == kSmLevel) {
      SmState s{own + i * kStateSize};
      for (int k = 0; k < 4; ++k)
        if (s.type(k) == 4 && s.next(k) < m.states)
          level_step[s.next(k)] = true;
    }
  for (u32 i = 0; i < m.states; ++i) {
    SmState o{own + i * kStateSize}, s{m.changed.data() + i * kStateSize};
    const u32 t0 = o.type(0);
    if (t0 == 5) {  // a go-chance
      const int a = int(o.a(0));
      int b = a;
      const SmKind after = SmKindOf(own, m.states, o.next(0));
      if (cls == kClsAttack && after == kSmPinCheck) {
        if (a < 80)
          b = a + (80 - a) * t.pins / 10;
      } else if (cls == kClsAttack && a > 0 && a < 100) {
        b = a + int(std::lround((100 - a) * t.aggr * 0.09));
      } else if (cls == kClsSetup && level_step[i]) {
        b = a + int(std::lround((100 - a) * t.fin * 0.08));
      } else if (cls == kClsWeapon && a > 0 && a < 50) {
        b = a + (50 - a) * t.weap / 10;
      }
      b = std::clamp(b, 0, 100);
      if (b != a)
        s.set_a(0, u32(b)), ++changes;
      continue;
    }
    if (t0 != 3)
      continue;  // a percentage pick
    std::array<double, 4> w{};
    std::array<SmKind, 4> kind{};
    int total = 0, picks = 0;
    for (int k = 0; k < 4; ++k)
      if (o.type(k) == 3)
        w[k] = double(o.a(k)), total += int(o.a(k)), kind[k] = SmKindOf(own, m.states, o.next(k)), ++picks;
    if (picks < 2 || total <= 0)
      continue;
    const std::array<double, 4> was = w;
    if (cls == kClsAttack) {
      if (t.pins > 0)
        SmRaise(w, kind, o, total, kSmPin, 0.8, t.pins);
      auto idle = [&](int k) {
        return kind[k] == kSmEmote || kind[k] == kSmTaunt || kind[k] == kSmSelectEmote || kind[k] == kSmCentre;
      };
      double busy = 0, freed = 0;
      int busy_n = 0;
      for (int k = 0; k < 4; ++k)
        if (o.type(k) == 3 && !idle(k))
          busy += w[k], ++busy_n;
      if (busy > 0 && t.aggr > 0) {  // (taunts and emotes down, their share to the attacks)
        for (int k = 0; k < 4; ++k)
          if (o.type(k) == 3 && idle(k))
            freed += w[k] * 0.08 * t.aggr, w[k] -= w[k] * 0.08 * t.aggr;
        for (int k = 0; k < 4; ++k)
          if (o.type(k) == 3 && !idle(k))
            w[k] += freed * w[k] / busy;
        busy += freed;
      }
      bool has_pin = false;
      for (int k = 0; k < 4; ++k)
        has_pin = has_pin || (o.type(k) == 3 && kind[k] == kSmPin);
      if (busy_n >= 2 && t.moves > 0 && !has_pin) {  // (the attacks evened out: the rare branches up)
        const double mean = busy / busy_n;
        for (int k = 0; k < 4; ++k)
          if (o.type(k) == 3 && !idle(k))
            w[k] += (mean - w[k]) * t.moves * 0.075;
      }
    } else if (cls == kClsRingOut && t.ringout > 0) {
      SmRaise(w, kind, o, total, kSmGoOut, 0.85, t.ringout);
    }
    if (w != was) {
      SmSetPick(s, w, total);
      for (int k = 0; k < 4; ++k)
        if (s.a(k) != o.a(k)) {
          ++changes;
          break;
        }
    }
  }
  return changes;
}

u32 SmName(u32 first) {  // the entry state's name id (a u32, or a u16 in either half)
  const u32 v = bd::mem::try_load<u32>(first);
  return v > 0xFFFF ? v >> 16 : v;
}

SmMachine *SmPrepare(u8 *base, u32 first, const SmTuning &t) {
  const auto cls = MachineClasses().find(SmName(first));
  if (cls == MachineClasses().end())
    return nullptr;
  u8 *guest = base + first;
  if (SmState{guest}.type(0) != 1)
    return nullptr;  // (not an entry state: the layout is not the one read)
  SmMachine &m = g_sm[first];
  if (m.name != cls->first || m.own.empty() || std::memcmp(m.own.data(), guest, m.own.size()) != 0) {
    const u32 states = SmReach(guest);
    if (!states)
      return nullptr;
    m.name = cls->first, m.states = states, m.own.assign(guest, guest + states * kStateSize);
    m.tuning = SmTuning{-1, -1, -1, -1, -1, -1};
  }
  if (!(m.tuning == t)) {
    m.tuning = t;
    m.changes = SmTransform(m, cls->second, t);
    if (REXCVAR_GET(wwe12_cpu_ai_log))
      BD_INFO("[cpu ai] machine {} (class {}, {} states): {} chances changed (aggression {} moves {} finishers {} pins "
              "{} weapons {} ring-out {})",
              m.name, int(cls->second), m.states, m.changes, t.aggr, t.moves, t.fin, t.pins, t.weap, t.ringout);
  }
  return m.changes ? &m : nullptr;
}

SmTuning CurrentTuning() {
  SmTuning t;
  t.aggr = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_aggression), kLeverAggr);
  t.moves = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_moves), kLeverMoves);
  t.fin = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_finishers), kLeverFin);
  t.pins = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_pins), kLeverPins);
  t.weap = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_weapons), kLeverWeap);
  t.ringout = EffectiveLever(REXCVAR_GET(wwe12_cpu_ai_ringout), kLeverRingOut);
  return t;
}
}  // namespace

// A machine's run: its chances as the levers have them, for the call (the game's bytes back after).
REX_EXTERN(__imp__sub_829B7BD0);
extern "C" REX_FUNC(sub_829B7BD0) {
  const u32 obj = ctx.r3.u32;
  const u32 first = obj ? bd::mem::try_load<u32>(obj) : 0;
  if (!first || !bd::mem::try_load<u32>(obj + 4) || t_sm_depth > 0) {
    __imp__sub_829B7BD0(ctx, base);
    return;
  }
  const SmTuning t = CurrentTuning();
  if (t.none()) {
    __imp__sub_829B7BD0(ctx, base);
    return;
  }
  std::lock_guard<std::recursive_mutex> lock(g_sm_mutex);
  SmMachine *m = SmPrepare(base, first, t);
  if (!m) {
    __imp__sub_829B7BD0(ctx, base);
    return;
  }
  std::memcpy(base + first, m->changed.data(), m->changed.size());
  ++t_sm_depth;
  __imp__sub_829B7BD0(ctx, base);
  --t_sm_depth;
  std::memcpy(base + first, m->own.data(), m->own.size());
}

// (2.0) BALANCING's 4th entry, CPU AI, in the menus' table as the game parses it (sub_82DE92F8(menus, table r4, size r5),
// hooked in wwe12_match_modes.cpp, which calls this FIRST, before SPECIALTY's / SREF's / the tornado's / the gauntlet's
// rows). Done in menu.pac first (b1ab37c), the record was past the table's size the parser gets: the SPECIALTY copy
// (n = the records the size holds) cut it, the list showed 3 entries (user's capture, 2026-12-20). Here the copy given to
// the parser is one record longer: header +4 (records) and +8 (shown) + 1, size + 0x74. Parsed layout (records from
// +0x28): label +0x00, page +0x18, id +0x1C, parent +0x38, kind +0x3C, hide +0x40, link +0x54, +0x58 (menu.pac's +0x70).
// BALANCING's three (A.I. REVERSALS, DAMAGE, GENERAL) are the table's last records: ours goes after GENERAL with the
// next id (= its index, as SPECIALTY's shift wants), kind 7 (GENERAL becomes 5), link 1304 (the IN-GAME OPTIONS page:
// its script swapped, its Init opens the CPU screen, as the GRAPHICS entry did).
void Wwe12CpuAiBalancingMenu(PPCContext &ctx) {
  if (!REXCVAR_GET(wwe12_cpu_ai_page) || !REXCVAR_GET(wwe12_cpu_ai_balancing) || !bd::mem::ready())
    return;
  constexpr u32 kRec = 0x74, kHead = 0x28;
  constexpr u32 kLabel = 0x00, kPage = 0x18, kId = 0x1C, kParent = 0x38, kKind = 0x3C, kLink = 0x54, kLink2 = 0x58;
  const u32 table = ctx.r4.u32, size = ctx.r5.u32;
  if (!table || size < kHead + 4 * kRec)
    return;
  const u8 *t = bd::mem::at<u8>(table);
  auto be = [](const u8 *p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; };
  auto put = [](u8 *p, u32 v) {
    p[0] = u8(v >> 24);
    p[1] = u8(v >> 16);
    p[2] = u8(v >> 8);
    p[3] = u8(v);
  };
  const u32 total = be(t + 4), shown = be(t + 8);
  const u32 n = std::min(total, (size - kHead) / kRec);
  if (n < 4 || shown > total)
    return;
  auto rec = [&](u32 i) { return t + kHead + i * kRec; };
  const u8 *last[3] = {rec(n - 3), rec(n - 2), rec(n - 1)};
  const u32 parent = be(last[2] + kParent), page = be(last[2] + kPage);
  for (const u8 *r : last)
    if (be(r + kParent) != parent || be(r + kPage) != page)
      return;
  if (be(last[0] + kKind) != 5 || be(last[1] + kKind) != 5 || be(last[2] + kKind) != 7 || be(last[2] + kId) != n - 1)
    return;
  bool balancing = false;  // (their parent is BALANCING: label 41143)
  for (u32 i = 0; i < n && !balancing; ++i)
    balancing = be(rec(i) + kId) == parent && be(rec(i) + kLabel) == 41143;
  if (!balancing)
    return;
  std::vector<u8> out(t, t + kHead + n * kRec);
  out.insert(out.end(), last[2], last[2] + kRec);
  u8 *r = out.data() + kHead + n * kRec;
  put(r + kLabel, kWwe12CpuAiText);
  put(r + kId, n);
  put(r + kKind, 7);
  put(r + kLink, 1304);
  put(r + kLink2, 2);
  put(out.data() + kHead + (n - 1) * kRec + kKind, 5);  // (GENERAL: no longer the last)
  out.insert(out.end(), t + kHead + n * kRec, t + size);
  put(out.data() + 4, total + 1);
  put(out.data() + 8, shown + 1);
  const u32 copy = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(out.size()), 0x10);
  if (!copy)
    return;
  std::memcpy(bd::mem::at<u8>(copy), out.data(), out.size());
  BD_INFO("[cpu ai] menu : BALANCING (id {}) gets a 4th entry, CPU AI (id {}); {} records -> {}", parent, n, n, n + 1);
  ctx.r4.u64 = copy;
  ctx.r5.u64 = u32(out.size());
}
