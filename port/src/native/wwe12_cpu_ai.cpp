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
REXCVAR_DEFINE_INT32(wwe12_cpu_kickouts, 0, "WWE12",
                     "CPU kick-outs: a pinned CPU little hurt kicks out more (0 = the game's own, 1-10).");
REXCVAR_DEFINE_INT32(wwe12_pin_bar_by_damage, 0, "WWE12",
                     "The kick-out bar's green zone narrows with the damage taken (0 = the game's own, 1-10).");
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

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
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

enum ScreenRow { kPresetRow, kChanceRow, kRatesRow, kDamageRow, kWindowRow, kPinRow, kMomentumRow, kKickRow, kScreenRows };
struct RowDef {
  const char *key;
  std::vector<int> values;  // [0] = the game's own
  int hard;                 // LEGEND+'s
  char kind;                // 'a' AUTO + numbers, 'p' AUTO + %, 'l' AUTO + levels, 'o' OFF + numbers
};
const RowDef &Def(int row) {
  static const RowDef kDefs[kScreenRows] = {
      {"", {0, 1}, 1, 'x'},
      {"wwe12_cpu_reversal_chance", {-1, 0, 25, 50, 75, 100, 125, 150, 175, 200}, 200, 'p'},
      {"wwe12_cpu_reversal_rates", {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 10, 'a'},
      {"wwe12_cpu_damage_level", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_cpu_reversal_window", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_pin_bar_by_damage", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 10, 'o'},
      {"wwe12_cpu_momentum_level", {-1, 0, 1, 2, 3}, 3, 'l'},
      {"wwe12_cpu_kickouts", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, 10, 'o'},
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
  case kKickRow: return REXCVAR_GET(wwe12_cpu_kickouts);
  default: return 0;
  }
}

int ScreenIndex(int row) {  // the value shown: the nearest of the row's
  const RowDef &d = Def(row);
  const int v = CvarOf(row);
  if (v < 0)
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
  for (int r = kChanceRow; r < kScreenRows; ++r) {
    const int v = Def(r).values[ScreenIndex(r)];
    game = game && ScreenIndex(r) == 0;
    hard = hard && v == Def(r).hard;
  }
  return game ? 0 : hard ? 1 : 2;
}

struct ScreenTexts {
  const char *title, *label[kScreenRows], *help[kScreenRows], *preset[3], *off, *keys;
};
constexpr ScreenTexts kScreenTexts[] = {
    {"CPU AI",
     {"PRESET", "CPU REVERSAL CHANCE", "CPU REVERSAL RATES", "DAMAGE", "REVERSAL WINDOW", "PIN BAR BY DAMAGE",
      "MOMENTUM", "AI: KICK-OUTS"},
     {"AUTO: the CPU as the DIFFICULTY you pick in the game. LEGEND+: harder than LEGEND - every row below at its "
      "hard end.",
      "How often the CPU reverses, % of the game's own for the difficulty. AUTO: the game's. From the next match.",
      "BALANCING > A.I. REVERSALS' sliders, all at once: 5 = as you set them, 10 = twice, 0 = never. AUTO: your "
      "sliders.",
      "The damage as at this difficulty. AUTO: the match's difficulty.",
      "How long a reversal press counts, as at this difficulty (for everyone). AUTO: the match's difficulty.",
      "The kick-out bar's green zone narrows as you take damage. OFF: the game's.",
      "The momentum rates as at this difficulty. AUTO: the match's difficulty.",
      "A pinned CPU that is little hurt kicks out more often. OFF: the game's."},
     {"AUTO", "LEGEND+", "CUSTOM"},
     "OFF",
     "UP / DOWN  ROW      LEFT / RIGHT  CHANGE      B  BACK"},
    {"IA DU CPU",
     {"PR\xC3\x89R\xC3\x89GLAGE", "CHANCE DE CONTRE DU CPU", "TAUX DE CONTRE DU CPU", "D\xC3\x89" "G\xC3\x82" "TS",
      "FEN\xC3\x8A" "TRE DE CONTRE", "BARRE DE TOMB\xC3\x89" " SELON D\xC3\x89" "G\xC3\x82" "TS", "MOMENTUM",
      "IA : D\xC3\x89" "GAGEMENTS"},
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
      "Un CPU tomb\xC3\xA9 et peu bless\xC3\xA9 se d\xC3\xA9gage plus souvent. NON : comme le jeu."},
     {"AUTO", "LEGEND+", "PERSO"},
     "NON",
     "HAUT / BAS  LIGNE      GAUCHE / DROITE  CHANGER      B  RETOUR"},
    {"CPU-KI",
     {"VOREINSTELLUNG", "KONTER-CHANCE DER CPU", "KONTER-RATEN DER CPU", "SCHADEN", "KONTER-ZEITFENSTER",
      "PIN-LEISTE NACH SCHADEN", "MOMENTUM", "KI: BEFREIEN"},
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
      "Eine wenig verletzte CPU befreit sich \xC3\xB6" "fter aus dem Pin. AUS: wie das Spiel."},
     {"AUTO", "LEGEND+", "EIGENE"},
     "AUS",
     "OBEN / UNTEN  ZEILE      LINKS / RECHTS  \xC3\x84NDERN      B  ZUR\xC3\x9C" "CK"},
    {"IA DE LA CPU",
     {"PREAJUSTE", "CONTRAATAQUES DE LA CPU", "TASAS DE CONTRAATAQUE", "DA\xC3\x91O", "VENTANA DE CONTRAATAQUE",
      "BARRA DE PIN SEG\xC3\x9AN DA\xC3\x91O", "MOMENTUM", "IA: SE LIBERA"},
     {"AUTO: la CPU seg\xC3\xBAn la DIFICULTAD elegida en el juego. LEGEND+: m\xC3\xA1s dif\xC3\xAD" "cil que "
      "LEYENDA, cada fila al m\xC3\xA1ximo.",
      "Cu\xC3\xA1nto contraataca la CPU, en % de lo del juego. AUTO: lo del juego. Desde el pr\xC3\xB3ximo combate.",
      "Los controles de EQUILIBRIO > CONTRAATAQUES DE LA IA, todos juntos: 5 = tus ajustes, 10 = el doble, 0 = "
      "nunca. AUTO: tus ajustes.",
      "El da\xC3\xB1o como en esta dificultad. AUTO: la del combate.",
      "Cu\xC3\xA1nto tiempo cuenta un contraataque, como en esta dificultad (para todos). AUTO: la del combate.",
      "La zona verde de la barra de pin se reduce con el da\xC3\xB1o. NO: como el juego.",
      "El momentum como en esta dificultad. AUTO: la del combate.",
      "Una CPU poco da\xC3\xB1" "ada se libera m\xC3\xA1s a menudo del pin. NO: como el juego."},
     {"AUTO", "LEGEND+", "PROPIO"},
     "NO",
     "ARRIBA / ABAJO  FILA      IZQUIERDA / DERECHA  CAMBIAR      B  VOLVER"},
    {"IA DELLA CPU",
     {"PREIMPOSTAZIONE", "CONTROMOSSE DELLA CPU", "TASSI DI CONTROMOSSA", "DANNI", "FINESTRA DI CONTROMOSSA",
      "BARRA DI SCHIENAMENTO DA DANNI", "MOMENTUM", "IA: SI LIBERA"},
     {"AUTO: la CPU secondo la DIFFICOLT\xC3\x80 scelta nel gioco. LEGEND+: pi\xC3\xB9 difficile di LEGGENDA, "
      "ogni riga al massimo.",
      "Quanto spesso la CPU contrattacca, in % di quella del gioco. AUTO: quella del gioco. Dal prossimo incontro.",
      "I cursori di BILANCIAMENTO > CONTROMOSSE IA, tutti insieme: 5 = le tue impostazioni, 10 = il doppio, 0 = "
      "mai. AUTO: i tuoi cursori.",
      "I danni come a questa difficolt\xC3\xA0. AUTO: quella dell'incontro.",
      "Quanto conta una contromossa, come a questa difficolt\xC3\xA0 (per tutti). AUTO: quella dell'incontro.",
      "La zona verde della barra di schienamento si riduce con i danni. NO: come il gioco.",
      "Il momentum come a questa difficolt\xC3\xA0. AUTO: quella dell'incontro.",
      "Una CPU poco ferita si libera pi\xC3\xB9 spesso dallo schienamento. NO: come il gioco."},
     {"AUTO", "LEGEND+", "PERSONALE"},
     "NO",
     "SU / GI\xC3\x99  RIGA      SINISTRA / DESTRA  CAMBIA      B  INDIETRO"},
};
const ScreenTexts &ST() { return kScreenTexts[CurrentLang()]; }

std::string ScreenValue(int row) {
  const ScreenTexts &s = ST();
  if (row == kPresetRow)
    return s.preset[Preset()];
  const RowDef &d = Def(row);
  const int i = ScreenIndex(row);
  if (i == 0)
    return d.kind == 'o' ? s.off : "AUTO";
  const int v = d.values[i];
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
    for (int r = kChanceRow; r < kScreenRows; ++r)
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
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, 200));
    const float x0 = W * 0.5f - 640 * k, x1 = W * 0.5f + 640 * k, y0 = H * 0.08f, y1 = H * 0.92f;
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(18, 18, 24, 240), 6 * k);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(185, 0, 0, 255), 6 * k, 0, 2 * k);
    const float pad = 30 * k, title_px = 46 * k;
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
int Wwe12CpuAiPad(uint32_t user, uint16_t buttons, int16_t lx, int16_t ly) {
  if (user >= 4)
    return 0;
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
