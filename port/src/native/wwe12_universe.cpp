// WWE '12: Universe mode, RESET UNIVERSE (as in WWE '13). See docs/univers.md.
//
// The Universe menu's EDIT SUPERSTAR entry is labelled EDIT UNIVERSE. Choosing it opens, as in
// WWE '13, a sub-menu in the game's own choice box: EDIT SUPERSTARS (the Superstar editor, as
// before), EDIT TITLES (the game's own TITLE MANAGEMENT screen of OPTIONS > TITLE SETTINGS, here on
// the Universe champions) and RESET UNIVERSE (asks once more, backs the save up in the launcher's
// format, SAVES page, then resets the Universe to the one a new save starts with; the reset lives in
// memory until the game next saves, after a show, and the messages say so). On by default
// (wwe12_universe_edit = false turns it off).
//
// The choice box: the message box (*0x8324DEF0) has a list mode (request kind 4: text id, then at
// +24 the number of choices and at +28 an array of string pointers), opened by sub_8260DD80(-, text
// id, choices, count, cancel, 0) as the game's own "Do Not Review / Remind Me Later" box does (cancel
// = request +12: 1 lets B close the box, as the game's sub_82623608 asks); once closed, the answer
// (sub_8254E8C8) is the chosen line, from 0 (anything else: cancelled).
//
// TITLE MANAGEMENT (menu.pac record "TITLE SETTINGS", link 0x52E): the main menu's scene for it
// (sub_825477E8) makes a 2 560-byte object (operator new sub_821A0000) with sub_82564548(object,
// pad), which registers itself as a layout screen (updated and drawn on its own); it is finished when
// the word at object+228+16 is 5, then destroyed with sub_82565A30(object, 1). Its rows ({holder,
// title, place, ...}, 24 bytes from object+376) come from sub_82A39FC8(title, place, 1), which reads
// the Universe champions table in the Universe; on leaving it asks to keep the changes, writes them
// with sub_82A3A060 and saves the game to disk. Its X button (VACATE TITLE, vtable slot sub_82565390)
// keeps our limit in the Universe: no VACANT for a title a weekly show uses.
//
// Also VACANT, as in SvR 2011: on a Superstar's page, choosing again the belt he already holds
// offers to vacate it, for a title no weekly show uses (see the VACANT section below).
//
// What a new save does to the Universe, and so the reset:
//   1. sub_826D5938(U): clears the Universe block (U = sub_82683A30()).
//   2. sub_826BE3C0(start data, size): applies the Universe's starting data (superstars, show
//      cards, PPVs, brands, relationships); it is the new-save callback of BATL/SAVE's entry 4.
//   3. The Universe championship table (0x83226508, 23 titles x 2 u16 holders, 512 = nobody) gets
//      the default holders of the table at 0x8324E3A8 (16-byte records: +0 holder, +4 partner,
//      +12 kind, 2 = tag), as sub_82A39E08 does, but for the Universe table only.
// Clearing alone crashes on entering the Universe (tested 2026-10-18).
//
// The start data: on the way into the Universe the game reads BATL/SAVE; sub_826EC008(this, pack)
// is that read's "end" callback and gets the opened pack (a reader handle). Its entry with id 4 is
// the start data, BPE-compressed; the game's reader expands it: sub_827D8E30(pack, id) = index,
// sub_827D9528(pack, index) = a new copy (freed with sub_827D2EA0(copy, 0)), a 6-entry "PACH" pack
// of 6 756 bytes. A copy of our own is kept for the reset.
//
// The Universe menu (found 2026-10-20): a layout menu screen, vtable 0x82021F98. Its A button
// goes through sub_824D1FB0, which calls the screen's action, vtbl[18] = sub_825453D8 (it starts
// the transition to the chosen entry's screen); the chosen entry is the screen's word +28 (0 MATCH
// CARDS ... 4 EDIT SUPERSTAR, 5 EDIT TEAM, 6 EDIT BRAND). vtbl[1] = sub_824D3458 runs every frame
// (all layout menus share it). Texts: the string manager's sub_821A4400(this, id) returns the text
// of an id; 27045 is EDIT SUPERSTAR; 27026-27029 are unused in WWE '12 and carry our messages.
// The game's message box (object *0x8324DEF0): sub_8254E7E8(id) asks yes/no, sub_8254E680(id)
// informs, sub_8254E8C8(&answer) returns non-zero once closed (answer 1 = yes).

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <bit>
#include <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <set>
#include <mutex>
#include <sstream>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <random>
#include <string>

#include "wwe12_universe_history.h"

#include <fmt/format.h>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/runtime.h>

#include "wwe12_show_banner.h"
#include "../launcher/toml_file.h"
#include "../modmaker/svrfmt/pac.h"
#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"
#include "wwe12_graphics_menu.h"
#include "wwe12_regen_check.h"
#include "wwe12_preset_names.h"

REXCVAR_DECLARE(uint32_t, user_language);
REXCVAR_DECLARE(bool, wwe12_universe_ecw_show);  // (defined with the show mods)

// (2.0) PPVs of 9 to 14 matches, at the end of the file
void BigCardWritten();
uint32_t BigCardOffset();
bool BigCardOpening();
bool BigCardToday();
uint32_t BigNumberText(uint32_t id, uint32_t game);
bool BigCardFlip(const PPCContext &in, uint8_t *base, uint32_t card);
void BigCardLeft(const PPCContext &in, uint8_t *base, uint32_t card);
// ("ultimate" Universe, tournaments for a vacant title, at the end of the file)
// (2.0) the shows' titles: first champion, one tag title per brand (code at the end of the file)
REXCVAR_DEFINE_BOOL(wwe12_universe_title_setup, true, "WWE12",
                    "Universe: a show's title without a champion asks for its first one (or stays vacant, its ranking "
                    "kept), and EDIT CALENDAR > TAG TEAM TITLES gives RAW and SmackDown one tag title each.");
REXCVAR_DEFINE_BOOL(wwe12_universe_vacant_titles, true, "WWE12",
                    "Universe: TITLE MANAGEMENT may vacate a show's title, and a vacant title is decided at the next PPV "
                    "of its brand, first against second of its ranking (needs wwe12_universe_title_setup).");
// may a show's title be vacant (both settings)
bool VacantTitlesOn();
// (a brand of its own's titles, at the end of the file)
bool BrandTitlesOn();
bool ChampionElsewhere(u32 u, u32 id, u32 brand);
struct BrandDefense {
  u32 title = 23, champion[2] = {512, 512}, contender[2] = {512, 512};
};
bool PickBrandDefense(const PPCContext &in, u8 *base, u32 u, u32 show, const std::vector<u32> &fit,
                      const std::set<u32> &used, bool team_match, bool ppv, const std::set<u32> &done, BrandDefense &out);
struct BrandPpvMatch {
  u32 title, kind;
};
std::vector<BrandPpvMatch> BrandPpvTitles(const PPCContext &in, u8 *base, u32 u, u32 ppv);
// Night of Champions (2.0, at the end of the file): every match for a title
REXCVAR_DEFINE_BOOL(wwe12_universe_night_of_champions, true, "WWE12",
                    "Universe: at Night of Champions (or a PPV with its THEME), every match is a title match: all the "
                    "titles of the brands taking part, 8 at most (needs wwe12_universe_title_setup).");
struct ChampionsMatch {
  u32 title, tpl;
};
std::vector<ChampionsMatch> ChampionsCard(const PPCContext &in, u8 *base, u32 u, u32 ppv, u32 brands,
                                          const std::map<u32, u32> &layout, u32 main_event);
u32 PpvBrand(u32 u, u32 ppv);
bool PpvHas(u32 u, u32 ppv, u32 brand);
u32 OwnBrandShow(u32 u, u32 brand);
bool BrandHasTitle(u32 u, u32 brand, u32 title);
u32 OwnBrandsMask(u32 u);
// the vacant titles a PPV of these brands (bit 0 RAW, 1 SmackDown) can decide: {title, card template kind}
std::vector<std::pair<uint32_t, uint32_t>> VacantForPpv(const PPCContext &in, uint8_t *base, uint32_t u, uint32_t brands);
// the match the player made for a vacant title: {format, match type, Superstars...} (none: empty)
std::vector<uint32_t> VacantMatch(uint32_t title);
const char *TagTitlesMenuName();
void TagTitlesMenu(const PPCContext &in, uint8_t *base);
void TitleSetupTick(const PPCContext &in, uint8_t *base, uint32_t screen);
void TitleSetupShowEdit(const PPCContext &in, uint8_t *base, bool saved);
bool UltimateTournamentsOn();
void UltimateTitleVacated(const PPCContext &in, uint8_t *base, uint32_t title);
// before a show's single title is vacated: false when refused (no tournament possible); its seeds kept for after
bool UltimateBeforeVacate(const PPCContext &in, uint8_t *base, uint32_t title);
void UltimateTournamentResult(uint32_t a, uint32_t b, uint32_t winner);
bool UltimateTourneySemi(const PPCContext &x, uint8_t *base, uint32_t a, uint32_t b, uint32_t day);
bool UltimateVacantTitle(const PPCContext &x, uint8_t *base, uint32_t title);
bool UltimateTourneyPossible(const PPCContext &in, uint8_t *base, uint32_t title);
// back on the Universe menu after TITLE MANAGEMENT: a vacated show title's question (tournament or vacant)
void UltimateAskVacant(const PPCContext &in, uint8_t *base);
// (2.0 tournaments: brackets of 4 / 8 / 16, the King of the Ring, at the end of the file)
void BracketResult(const PPCContext &in, uint8_t *base, uint32_t a, uint32_t b, uint32_t winner, uint32_t day);
std::string BracketHeader(const PPCContext &in, uint8_t *base, uint32_t a, uint32_t b, uint32_t day);
void TourneyMenu(const PPCContext &in, uint8_t *base);  // EDIT UNIVERSE > TOURNAMENTS
const char *TourneyMenuName();                          // ("TOURNAMENTS", in the game's language)
// (the interference's type chosen by the player: the box's question while it asks ours, at the end of the file)
uint32_t InterferenceQuestionText(uint32_t id);
bool InterferenceChoice(const PPCContext &ctx, uint8_t *base, uint32_t card);
void InterferenceKindBegin();
void InterferenceKindEnd();

REXCVAR_DEFINE_BOOL(wwe12_universe_qualifiers, false, "WWE12",
                    "Universe: qualifying matches before Money in the Bank and the Elimination Chamber, "
                    "with news.");
REXCVAR_DEFINE_BOOL(wwe12_universe_card_probe, false, "WWE12",
                    "Dev: log every card entry the Universe writes (104 bytes) with its booker record's head.");
REXCVAR_DEFINE_BOOL(wwe12_universe_injuries, true, "WWE12",
                    "Universe: Superstars can be injured, out of action for some weeks, a serious injury included "
                    "(false: nobody is injured; WWE '12 has no other end of career).");
// (1.6, #89: its hook, sub_826E7808, is with the "ultimate" Universe code at the end of the file)
REXCVAR_DEFINE_BOOL(wwe12_universe_same_brand_stories, false, "WWE12",
                    "Universe: a story (and so its rivalry) only joins Superstars of one brand: no RAW Superstar "
                    "with a SmackDown one (false = the game's: any brand).");
// (2.0, a player's suggestion of 2026-12-18, as WWE 2K14 and Kaiko's SvR 2011 port: its hook, sub_826E9338, is with
// the end of the file)
REXCVAR_DEFINE_BOOL(wwe12_universe_rivalries, true, "WWE12",
                    "Universe: the game's rivalry system (its stories, which start rivalries, alliances, turns and "
                    "teams). false = no new story starts (those running end).");
// (2.0: TeamsWeekly, before UltimateDaily; 0 = the game's, user's choice of 2026-11-29)
REXCVAR_DEFINE_INT32(wwe12_universe_min_teams, 0, "WWE12",
                     "Universe: TAG TEAM FORMATION (0-3): 0 = the game's (only its stories form teams); 1 LOW, 2 NORMAL, "
                     "3 HIGH: RAW and SmackDown keep at least 2 / 4 / 6 men's teams and 1 / 2 / 3 women's teams (a new "
                     "one a week while fewer; HIGH: now and then one more).");
// (2.0: the stories' team breaks, sub_826E7B88's hook with TeamsWeekly; a player's suggestion of 2026-12-18)
REXCVAR_DEFINE_INT32(wwe12_universe_team_splits, 0, "WWE12",
                     "Universe: TAG TEAM SPLITS (0-3): 0 = the game's; 1 FEWER (half of the stories' splits), 2 RARE "
                     "(one in ten), 3 MORE (also a team that loses a tag match may split, 15 %).");
// (2.0: its code is after the "stories of one brand" one)
REXCVAR_DEFINE_INT32(wwe12_universe_rumble_mystery, 0, "WWE12",
                     "Universe: Royal Rumble mystery entrants: 0-30 of its entrants shown as \"???\" until the match "
                     "(those of no weekly show first; the line-up is the game's) (0 = the game's).");
// (2.0: its code is with MATCHES PER SHOW's templates; a line of UNIVERSE OPTIONS; PPVs: their Divas title matches)
REXCVAR_DEFINE_INT32(wwe12_universe_women_matches, 0, "WWE12",
                     "Universe: women's matches on each RAW / SmackDown card, 1-3 (0 = the game's: its card templates "
                     "have one at most). Ordinary men's matches become women's singles matches; the main event and the "
                     "#1 contender's matches stay. PPVs: 1 = a Divas title match on each, 2-3 = both Divas titles.");
REXCVAR_DEFINE_INT32(wwe12_universe_mitb_briefcases, 1, "WWE12",
                     "Universe: Money in the Bank briefcases (1 = the game's: one match, one holder; 0 = none, for a women's one; 2 = a match "
                     "for RAW and one for SmackDown at the PPV, two holders, each cashing in as the game's).");
// (2.0, the user's 2026-12-25 limits: Money in the Bank 1-4 matches, 2 of men and 2 of women at most; Royal Rumble 1 or 2,
// one of each at most; Elimination Chamber 1-4 of any mix. Code: MakeSpecialMatches; the men's Money in the Bank number
// is wwe12_universe_mitb_briefcases, 0-2; the white briefcase in wwe12_arena_pages.cpp.)
REXCVAR_DEFINE_INT32(wwe12_universe_mitb_women, 0, "WWE12",
                     "Universe: women's Money in the Bank matches at the PPV of the men's (0 = the game's, 1, 2): each "
                     "winner holds a white briefcase.");
REXCVAR_DEFINE_INT32(wwe12_universe_chamber_men, -1, "WWE12",
                     "Universe: men's Elimination Chamber matches at its PPV (-1 = the game's, 0-4).");
REXCVAR_DEFINE_INT32(wwe12_universe_chamber_women, 0, "WWE12",
                     "Universe: women's Elimination Chamber matches at its PPV (0 = the game's, 1-4).");
REXCVAR_DEFINE_INT32(wwe12_universe_rumble_men, 1, "WWE12",
                     "Universe: the men's Royal Rumble (1 = the game's, 0 = none, when there is a women's).");
REXCVAR_DEFINE_INT32(wwe12_universe_rumble_women, 0, "WWE12",
                     "Universe: a women's Royal Rumble (0 = the game's, 1: 10, 20 or 30 women, as many as the roster "
                     "has; the winner gets a women's title match at WrestleMania).");
REXCVAR_DEFINE_BOOL(wwe12_universe_cash_in_all, false, "WWE12",
                    "Universe: the Money in the Bank briefcase can be cashed in on every singles title a show uses "
                    "(false = the game's: the world titles; the women's holder: the women's titles).");
REXCVAR_DEFINE_BOOL(wwe12_universe_smart_booking, false, "WWE12",
                    "Universe: a PPV match the game could not fill is booked with sense: rivals first, a stipulation "
                    "of the PPV's theme, no kind of match twice on a card (false = the game's: one of 7 match types "
                    "at random, 4-Way Ladder included).");
REXCVAR_DEFINE_INT32(wwe12_universe_title_defenses, 0, "WWE12",
                     "Universe: chance (percent) that a weekly match with a champion in it becomes his "
                     "title's defense (0 = the game's own cards).");
REXCVAR_DEFINE_BOOL(wwe12_universe_probe, false, "WWE12",
                    "Dev: log the screen, its vtable, action and first words on every A button of a "
                    "layout menu, and the call chain of each Decision sound (to find a screen's code).");

REXCVAR_DEFINE_BOOL(wwe12_universe_edit, true, "WWE12",
                    "Universe menu: EDIT SUPERSTAR becomes EDIT UNIVERSE, which can reset the "
                    "Universe (as in WWE '13).");

REX_EXTERN(__imp__sub_827D8E30);  // pack: index of an entry id (pack, id), -1 if none
REX_EXTERN(__imp__sub_827D9528);  // pack: new expanded copy of an entry (pack, index)
REX_EXTERN(__imp__sub_827D2EA0);  // free (data, 0)
REX_EXTERN(__imp__sub_82683A30);  // Universe block
REX_EXTERN(__imp__sub_826D5938);  // Universe block clear
REX_EXTERN(__imp__sub_826BE3C0);  // Universe new-save init (data, size)
REX_EXTERN(__imp__sub_8254E7E8);  // message box: yes/no question (text id)
REX_EXTERN(__imp__sub_8254E680);  // message box: information (text id)
REX_EXTERN(__imp__sub_8254E8C8);  // message box: closed? (&answer)
REX_EXTERN(__imp__sub_8260DD80);  // message box: choice list (-, text id, choices, count, 0, 0)
REX_EXTERN(__imp__sub_8253E240);  // main menu manager: active pad
REX_EXTERN(__imp__sub_821A0000);  // operator new (size)
REX_EXTERN(__imp__sub_82564548);  // TITLE MANAGEMENT: constructor (object, pad)
REX_EXTERN(__imp__sub_82565A30);  // TITLE MANAGEMENT: destructor (object, 1 = free)
REX_EXTERN(__imp__sub_828942C0);  // button bar: prompt set (9 = A SELECT, B BACK)

bool Wwe12AddedSuperstar(uint32_t id);  // wwe12_superstar_mods.cpp: a superstar added by a mod

namespace {

constexpr u32 kUniverseMenuVtbl = 0x82021F98;
constexpr u32 kEditSuperstarEntry = 4;
constexpr u32 kEditSuperstarText = 27045;
constexpr u32 kAskText = 27026, kConfirmText = 27027, kDoneText = 27028, kHintText = 27029;
constexpr u32 kVacateAskText = 27030, kVacateDoneText = 27031;
constexpr u32 kTitleUsedText = 27032;
// The sub-menu's lines (EDIT SUPERSTARS, EDIT TITLES, RESET UNIVERSE), 27033-27035: the last of
// our texts (27026-27040 are unused in WWE '12).
constexpr u32 kChoiceText = 27033, kChoiceCount = 3;
// The attire box (X on a Superstar's page): its question (with the current choice), "more" for a
// second page, and the message for a Superstar with a single attire.
constexpr u32 kAttireText = 27036, kAttireMoreText = 27037, kAttireOnlyText = 27038;
// The Superstar page's button bar: its "DEFAULT" (text 45087) followed by "Y ATTIRE" (U+E007 = the
// Y button's icon, drawn by the game as Y or triangle depending on the pad, as in its own
// "Y COPY").
constexpr u32 kAttirePromptText = 27039;
constexpr u32 kDefaultPromptText = 45087;
// After a reset saved to disk at once (the last of our texts: 27026-27040 are unused in WWE '12).
constexpr u32 kResetSavedText = 27040;
constexpr u32 kLastText = kResetSavedText;
// The contender settings' question (27048: unused in WWE '12, FEUD MANAGER in WWE '13).
constexpr u32 kContenderText = 27048;
// A Superstar's statistics (27049: unused in WWE '12, STATISTICS in WWE '13), written each time.
constexpr u32 kStatsText = 27049;
std::string g_stats_text;
enum Choice : u32 { kEditSuperstars, kEditTitles, kResetUniverse };

constexpr u32 kUniverseTitles = 0x83226508;   // 23 titles x {holder, partner}, u16
constexpr u32 kDefaultChampions = 0x8324E3A8; // 16-byte records, loaded flag at +368
constexpr u32 kTitleCount = 23;
constexpr u16 kNobody = 512;

bool Enabled() { return REXCVAR_GET(wwe12_universe_edit); }

// ---- texts ----------------------------------------------------------------------------------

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

// The attire box's question, written when the box opens (the current choice in it).
std::string g_attire_question;
// Our paged choice boxes' question (27051: empty in WWE '12) and information messages.
constexpr u32 kChooseText = 27051;
// SCHEDULE's button bar: "Y EDIT DAY" (27052: empty in WWE '12).
constexpr u32 kDayText = 27052;
std::string g_choose_question;
// The Superstar page's last button bar label ("DEFAULT   Y ATTIRE"), written when the page shows.
std::string g_attire_prompt;

// The entry's label says what it is (the user worried players would not find the reset under a
// bare "UNIVERS"); it fits the menu (LISTE DES MATCHS is 16 characters).
const char *Text(u32 id) {
  static const char *const kTexts[][5] = {
      // EDIT SUPERSTAR's new label
      {"EDIT UNIVERSE", "MODIFIER L'UNIVERS", "WELT BEARBEITEN", "EDITAR UNIVERSO",
       "MODIFICA UNIVERSE"},
      // the sub-menu's question
      {"EDIT UNIVERSE\nWhat do you want to edit?", "MODIFIER L'UNIVERS\nQue voulez-vous modifier ?",
       "WELT BEARBEITEN\nWas m\xC3\xB6" "chtest du bearbeiten?",
       "EDITAR UNIVERSO\n\xC2\xBF" "Qu\xC3\xA9 quieres editar?",
       "MODIFICA UNIVERSE\nCosa vuoi modificare?"},
      // the confirmation
      {"All WWE Universe progress will be lost (calendar, rankings, champions, rivalries).\nA "
       "backup of your save is made first (launcher, SAVES page).\nContinue?",
       "Toute la progression de l'Univers WWE sera perdue (calendrier, classements, champions, "
       "rivalit\xC3\xA9s).\nUne copie de votre sauvegarde est faite avant (launcher, page "
       "SAUVEGARDES).\nContinuer ?",
       "Der gesamte Fortschritt der WWE-Welt geht verloren (Kalender, Ranglisten, Champions, "
       "Rivalit\xC3\xA4ten).\nVorher wird eine Kopie deines Spielstands erstellt (Launcher, Seite "
       "SAVES).\nFortfahren?",
       "Se perder\xC3\xA1 todo el progreso del Universo WWE (calendario, clasificaciones, campeones, "
       "rivalidades).\nAntes se hace una copia de tu partida (launcher, p\xC3\xA1gina "
       "SAVES).\n\xC2\xBF" "Continuar?",
       "Tutti i progressi del WWE Universe andranno persi (calendario, classifiche, campioni, "
       "rivalit\xC3\xA0).\nPrima viene fatta una copia del tuo salvataggio (launcher, pagina "
       "SAVES).\nContinuare?"},
      // done
      {"The WWE Universe has been reset. A backup of your save was made first.\nLeave WWE "
       "Universe and come back to see it. The reset is saved the next time the game saves "
       "(after your next show).",
       "L'Univers WWE a \xC3\xA9t\xC3\xA9 remis \xC3\xA0 z\xC3\xA9ro. Une copie de votre "
       "sauvegarde a \xC3\xA9t\xC3\xA9 faite avant.\nQuittez l'Univers WWE et revenez-y pour le "
       "voir. La remise \xC3\xA0 z\xC3\xA9ro sera enregistr\xC3\xA9" "e \xC3\xA0 la prochaine "
       "sauvegarde du jeu (apr\xC3\xA8s votre prochaine \xC3\xA9mission).",
       "Die WWE-Welt wurde zur\xC3\xBC" "ckgesetzt. Vorher wurde eine Kopie deines Spielstands "
       "erstellt.\nVerlasse die WWE-Welt und kehre zur\xC3\xBC" "ck, um sie zu sehen. Das "
       "Zur\xC3\xBC" "cksetzen wird beim n\xC3\xA4" "chsten Speichern des Spiels gesichert (nach "
       "deiner n\xC3\xA4" "chsten Show).",
       "El Universo WWE se ha reiniciado. Antes se hizo una copia de tu partida.\nSal del "
       "Universo WWE y vuelve a entrar para verlo. El reinicio se guardar\xC3\xA1 la pr\xC3\xB3xima "
       "vez que el juego guarde (tras tu pr\xC3\xB3ximo show).",
       "Il WWE Universe \xC3\xA8 stato azzerato. Prima \xC3\xA8 stata fatta una copia del tuo "
       "salvataggio.\nEsci dal WWE Universe e rientra per vederlo. L'azzeramento sar\xC3\xA0 "
       "salvato al prossimo salvataggio del gioco (dopo il tuo prossimo show)."},
      // the one-time "new" hint (shown on the Universe menu once, see below)
      {"New: you can now reset your WWE Universe.\nChoose EDIT UNIVERSE in this menu (a backup "
       "of your save is made first).",
       "Nouveau : vous pouvez remettre votre Univers WWE \xC3\xA0 z\xC3\xA9ro.\nChoisissez "
       "MODIFIER L'UNIVERS dans ce menu (une copie de votre sauvegarde est faite avant).",
       "Neu: Du kannst deine WWE-Welt jetzt zur\xC3\xBC" "cksetzen.\nW\xC3\xA4hle WELT BEARBEITEN "
       "in diesem Men\xC3\xBC (vorher wird eine Kopie deines Spielstands erstellt).",
       "Novedad: ahora puedes reiniciar tu Universo WWE.\nElige EDITAR UNIVERSO en este "
       "men\xC3\xBA (antes se hace una copia de tu partida).",
       "Novit\xC3\xA0: ora puoi azzerare il tuo WWE Universe.\nScegli MODIFICA UNIVERSE in questo "
       "menu (prima viene fatta una copia del tuo salvataggio)."},
      // VACANT: the question (a title no show uses, chosen again for its own champion)
      {"Vacate this title?\nNo show uses it, so it stays vacant until you give it to a Superstar.",
       "Rendre ce titre vacant ?\nAucune \xC3\xA9mission ne l'utilise : il restera vacant jusqu'\xC3\xA0 "
       "ce que vous le donniez \xC3\xA0 un Superstar.",
       "Diesen Titel vakant machen?\nKeine Show nutzt ihn: Er bleibt vakant, bis du ihn einem "
       "Superstar gibst.",
       "\xC2\xBF" "Dejar este t\xC3\xADtulo vacante?\nNing\xC3\xBAn show lo usa: quedar\xC3\xA1 vacante "
       "hasta que se lo des a una Superstar.",
       "Rendere vacante questo titolo?\nNessuno show lo usa: rester\xC3\xA0 vacante finch\xC3\xA9 non "
       "lo darai a una Superstar."},
      // VACANT: done
      {"The title is now vacant.", "Le titre est maintenant vacant.", "Der Titel ist jetzt vakant.",
       "El t\xC3\xADtulo ahora est\xC3\xA1 vacante.", "Il titolo ora \xC3\xA8 vacante."},
      // TITLE MANAGEMENT in the Universe: X on a title a show uses
      {"A weekly show uses this title, so it cannot be vacant.\nChange the show's titles first "
       "(SCHEDULE, X on the show).",
       "Une \xC3\xA9mission utilise ce titre : il ne peut pas \xC3\xAAtre vacant.\nChangez d'abord "
       "les titres de l'\xC3\xA9mission (CALENDRIER, X sur l'\xC3\xA9mission).",
       "Eine Show nutzt diesen Titel, daher kann er nicht vakant werden.\n\xC3\x84ndere zuerst die "
       "Titel der Show (KALENDER, X auf der Show).",
       "Un show usa este t\xC3\xADtulo, as\xC3\xAD que no puede quedar vacante.\nCambia antes los "
       "t\xC3\xADtulos del show (CALENDARIO, X sobre el show).",
       "Uno show usa questo titolo, quindi non pu\xC3\xB2 restare vacante.\nCambia prima i titoli "
       "dello show (CALENDARIO, X sullo show)."},
      // the sub-menu's lines
      {"EDIT SUPERSTARS", "MODIFIER LES SUPERSTARS", "SUPERSTARS BEARBEITEN", "EDITAR SUPERSTARS",
       "MODIFICA SUPERSTAR"},
      {"EDIT TITLES", "MODIFIER LES TITRES", "TITEL BEARBEITEN", "EDITAR T\xC3\x8DTULOS",
       "MODIFICA TITOLI"},
      {"RESET UNIVERSE", "R\xC3\x89INITIALISER L'UNIVERS", "WELT ZUR\xC3\x9C" "CKSETZEN",
       "REINICIAR UNIVERSO", "AZZERA UNIVERSE"},
      // the attire box's question: "%s" = the current choice
      {"UNIVERSE ATTIRE\nCurrent: %s", "TENUE DANS L'UNIVERS\nActuelle : %s",
       "OUTFIT IN DER WWE-WELT\nAktuell: %s", "ATUENDO EN EL UNIVERSO\nActual: %s",
       "COSTUME NEL WWE UNIVERSE\nAttuale: %s"},
      // the attire box's next page
      {"MORE...", "PLUS...", "MEHR...", "M\xC3\x81S...", "ALTRO..."},
      // a Superstar with one attire
      {"This Superstar has a single attire.", "Ce Superstar n'a qu'une tenue.",
       "Dieser Superstar hat nur ein Outfit.", "Esta Superstar solo tiene un atuendo.",
       "Questa Superstar ha un solo costume."},
      // the Superstar page's button bar, after the game's "DEFAULT" (U+E00E = RB, as in the game's
      // "RB EDIT")
      {"%s   \xEE\x80\x87 ATTIRE   \xEE\x80\x8E MORE", "%s   \xEE\x80\x87 TENUE   \xEE\x80\x8E PLUS",
       "%s   \xEE\x80\x87 OUTFIT   \xEE\x80\x8E MEHR", "%s   \xEE\x80\x87 ATUENDO   \xEE\x80\x8E M\xC3\x81S",
       "%s   \xEE\x80\x87 COSTUME   \xEE\x80\x8E ALTRO"},
      // done, and saved at once
      {"The WWE Universe has been reset and saved. A backup of your save was made first.\nLeave WWE "
       "Universe and come back to see it.",
       "L'Univers WWE a \xC3\xA9t\xC3\xA9 remis \xC3\xA0 z\xC3\xA9ro et enregistr\xC3\xA9. Une copie "
       "de votre sauvegarde a \xC3\xA9t\xC3\xA9 faite avant.\nQuittez l'Univers WWE et revenez-y pour "
       "le voir.",
       "Die WWE-Welt wurde zur\xC3\xBC" "ckgesetzt und gespeichert. Vorher wurde eine Kopie deines "
       "Spielstands erstellt.\nVerlasse die WWE-Welt und kehre zur\xC3\xBC" "ck, um sie zu sehen.",
       "El Universo WWE se ha reiniciado y guardado. Antes se hizo una copia de tu partida.\nSal del "
       "Universo WWE y vuelve a entrar para verlo.",
       "Il WWE Universe \xC3\xA8 stato azzerato e salvato. Prima \xC3\xA8 stata fatta una copia del tuo "
       "salvataggio.\nEsci dal WWE Universe e rientra per vederlo."},
  };
  if (id == kAttireText && !g_attire_question.empty())
    return g_attire_question.c_str();
  if (id == kAttirePromptText && !g_attire_prompt.empty())
    return g_attire_prompt.c_str();
  if (id == kStatsText)
    return g_stats_text.c_str();
  if (id == kChooseText)
    return g_choose_question.c_str();
  if (id == kDayText) {
    static const char *const kDay[5] = {"EDIT DAY", "MODIFIER LE JOUR", "TAG BEARBEITEN",
                                        "EDITAR D\xC3\x8D" "A", "MODIFICA GIORNO"};
    return kDay[CurrentLang()];
  }
  if (id == kContenderText) {
    static const char *const kContender[5] = {
        "CONTENDER SETTINGS\nThe titles this Superstar may be ranked for (A changes a line).",
        "R\xC3\x89GLAGES D'ASPIRANT\nLes titres pour lesquels ce Superstar peut \xC3\xAAtre "
        "class\xC3\xA9 (A change une ligne).",
        "HERAUSFORDERER\nDie Titel, f\xC3\xBCr die dieser Superstar gewertet werden kann (A "
        "\xC3\xA4ndert eine Zeile).",
        "AJUSTES DE ASPIRANTE\nLos t\xC3\xADtulos por los que este Superstar puede clasificarse "
        "(A cambia una l\xC3\xADnea).",
        "IMPOSTAZIONI SFIDANTE\nI titoli per cui questa Superstar pu\xC3\xB2 essere in classifica "
        "(A cambia una riga)."};
    return kContender[CurrentLang()];
  }
  size_t row;
  if (id == kEditSuperstarText)
    row = 0;
  else if (id >= kAskText && id <= kLastText)
    row = id - kAskText + 1;
  else
    return nullptr;
  return kTexts[row][CurrentLang()];
}

// Our texts as guest strings (the game draws the text the string manager returns), one 512-byte
// slot per text, rewritten when the language changes.
u32 GuestText(u32 id) {
  constexpr u32 kSlot = 512;
  constexpr u32 kSlots = 1 + kLastText - kAskText + 1 + 4;  // + contender, stats, chooser, day
  const char *text = Text(id);
  if (!text)
    return 0;
  static u32 s_block = 0;
  static const char *s_for[kSlots] = {};
  if (!s_block)
    s_block = REX_KERNEL_MEMORY()->SystemHeapAlloc(kSlots * kSlot, 0x20);
  if (!s_block)
    return 0;
  const u32 slot = id == kEditSuperstarText ? 0
                   : id == kContenderText   ? kSlots - 3
                   : id == kStatsText       ? kSlots - 2
                   : id == kChooseText      ? kSlots - 1
                   : id == kDayText         ? kSlots - 4
                                            : id - kAskText + 1;
  const u32 at = s_block + slot * kSlot;
  if (s_for[slot] != text || id == kAttireText || id == kAttirePromptText || id == kStatsText ||
      id == kChooseText) {
    std::memset(bd::mem::at<char>(at), 0, kSlot);
    std::memcpy(bd::mem::at<char>(at), text, std::min<size_t>(std::strlen(text), kSlot - 1));
    s_for[slot] = text;
  }
  return at;
}

// ---- backup ---------------------------------------------------------------------------------

// Before a reset, the save on disk is backed up exactly as the launcher's SAVES page does it
// (port/src/launcher/saves.h): Documents\wwe12\SaveBackups\<date>\ mirrors the save package
// folder (B13EBABEBABEBABE\54510890) and the achievements file, with backup.txt = "auto" then a
// label; only the latest 10 automatic backups are kept. It appears on the SAVES page and restores
// from there.
bool BackupSave(const char *label = "Before RESET UNIVERSE") {
  namespace fs = std::filesystem;
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator())
    return false;
  const fs::path root = state->emulator()->user_data_root();
  if (root.empty())
    return false;
  const fs::path save_dir = root / "B13EBABEBABEBABE" / "54510890";
  const fs::path ach_file = root / "achievements" / "54510890.toml";
  const fs::path backups = root / "SaveBackups";
  std::error_code ec;
  const bool has_save = fs::exists(save_dir, ec), has_ach = fs::exists(ach_file, ec);
  if (!has_save && !has_ach)
    return true;  // nothing on disk yet: nothing to lose
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &now);
  char stamp[32];
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &tm);
  std::string name = stamp;
  for (int n = 2; fs::exists(backups / name, ec); ++n)
    name = std::string(stamp) + "_" + std::to_string(n);
  const fs::path dest = backups / name;
  fs::create_directories(dest, ec);
  if (!ec && has_save) {
    fs::create_directories(dest / "B13EBABEBABEBABE", ec);
    if (!ec)
      fs::copy(save_dir, dest / "B13EBABEBABEBABE" / "54510890",
               fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
  }
  if (!ec && has_ach) {
    fs::create_directories(dest / "achievements", ec);
    if (!ec)
      fs::copy_file(ach_file, dest / "achievements" / ach_file.filename(),
                    fs::copy_options::overwrite_existing, ec);
  }
  if (ec) {
    BD_INFO("[univers] backup failed: {}", ec.message());
    std::error_code ignore;
    fs::remove_all(dest, ignore);
    return false;
  }
  std::ofstream(dest / "backup.txt") << "auto\n" << label << "\n";
  // Keep the latest 10 automatic backups (names sort by date), as the launcher does.
  // (kept as paths: a folder renamed by the player may hold characters outside the code page, and
  // path::string() throws on them)
  std::vector<fs::path> automatic;
  for (const auto &e : fs::directory_iterator(backups, ec)) {
    std::string kind;
    std::ifstream info(e.path() / "backup.txt");
    if (e.is_directory() && std::getline(info, kind) && kind == "auto")
      automatic.push_back(e.path().filename());
  }
  std::sort(automatic.rbegin(), automatic.rend());
  for (size_t i = 10; i < automatic.size(); ++i)
    fs::remove_all(backups / automatic[i], ec);
  BD_INFO("[univers] save backed up to {}", rex::path_to_utf8(dest));
  return true;
}

// ---- reset ----------------------------------------------------------------------------------

// The Universe's start data, copied into guest memory of our own.
u32 g_start_data = 0;
u32 g_start_size = 0;

// Calls a guest function with up to six arguments, on a copy of the hooked call's context.
template <typename Fn>
u32 Call(const PPCContext &in, u8 *base, Fn fn, u32 a, u32 b = 0, u32 c = 0, u32 d = 0, u32 e = 0,
         u32 f = 0) {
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

// Size of a "PACH" pack: "PACH", u32 count, then count x {id, offset, size} (little-endian),
// offsets from the end of that table.
u32 PackSize(u32 pack) {
  const u8 *p = bd::mem::try_at<const u8>(pack);
  if (!p || std::memcmp(p, "PACH", 4) != 0)
    return 0;
  const auto le32 = [p](u32 o) {
    return u32(p[o]) | u32(p[o + 1]) << 8 | u32(p[o + 2]) << 16 | u32(p[o + 3]) << 24;
  };
  const u32 count = le32(4);
  if (!count || count > 64)
    return 0;
  const u32 table_end = 8 + count * 12;
  u32 end = table_end;
  for (u32 i = 0; i < count; ++i)
    end = std::max(end, table_end + le32(8 + i * 12 + 4) + le32(8 + i * 12 + 8));
  return end < 0x100000 ? end : 0;
}

void KeepStartData(const PPCContext &in, u8 *base, u32 batl_save) {
  auto *memory = REX_KERNEL_MEMORY();
  const u32 index = Call(in, base, __imp__sub_827D8E30, batl_save, 4);
  if (index == 0xFFFFFFFFu) {
    BD_INFO("[univers] BATL/SAVE read: no entry 4 in pack 0x{:08X}", batl_save);
    return;
  }
  const u32 pack = Call(in, base, __imp__sub_827D9528, batl_save, index);
  const u32 size = pack ? PackSize(pack) : 0;
  if (size) {
    if (g_start_data && g_start_size < size) {
      memory->SystemHeapFree(g_start_data);
      g_start_data = 0;
    }
    if (!g_start_data)
      g_start_data = memory->SystemHeapAlloc(size, 0x20);
    if (g_start_data) {
      std::memcpy(bd::mem::at<u8>(g_start_data), bd::mem::at<u8>(pack), size);
      g_start_size = size;
    }
  }
  if (pack)
    Call(in, base, __imp__sub_827D2EA0, pack, 0);
  BD_INFO("[univers] BATL/SAVE read: Universe start data kept, {} bytes", g_start_size);
}

void ResetUniverseChampions() {
  if (!bd::mem::load<u32>(kDefaultChampions + 368)) {
    BD_INFO("[univers] reset: default champions not loaded, Universe champions kept");
    return;
  }
  for (u32 t = 0; t < kTitleCount; ++t) {
    const u32 rec = kDefaultChampions + t * 16;
    const u16 holder = u16(bd::mem::load<u32>(rec));
    const u16 partner = bd::mem::load<u8>(rec + 12) == 2 ? u16(bd::mem::load<u32>(rec + 4)) : kNobody;
    bd::mem::store<u16>(kUniverseTitles + t * 4, holder);
    bd::mem::store<u16>(kUniverseTitles + t * 4 + 2, partner);
  }
}

// ---- stat tracking (as WWE 2K14's STATISTICS): the title history ------------------------------
//
// WWE '12 keeps no history. Every change of a Universe title's holder goes through the game's
// sub_82A3A060(title, holder, place) (match results, TITLE MANAGEMENT, ...): in the Universe
// (*0x8324E51C == 1), each real change is written to universe_stats.txt next to the save folder,
// one line "title <title> <place> <new holder> <old holder> <day>", the day being the Universe's
// own counter (U + 0xDDC4: month = day / 28 % 12 by sub_826D2890, week = day / 7). Reigns and weeks
// held are counted from it. A
// reset of the Universe moves the file aside (universe_stats_before_reset.txt).

constexpr u32 kUniverseDay = 0xDDC4;  // in the Universe block: days since its start

std::filesystem::path StatsFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "universe_stats.txt";
}

// ---- two Money in the Bank briefcases: their holders (see "two briefcases" below) -----------------
//
// The holders, from universe_stats.txt: the "mitb <id> <day>" lines of the last day a briefcase was won (up to today:
// the lines of a later day belong to a future an older save left), less those cleared since ("mitbclear <id> <day>",
// written when the game clears the briefcase for a cash-in). Cached; read again when the day changes or after a line
// of ours.
bool g_mitb_dirty = true;
u32 g_mitb_day = ~0u;
std::vector<u32> g_mitb_holders;
std::map<u32, u32> g_mitb_brand;  // a holder's briefcase: the brand of the match he won ("mitbbrand <id> <brand> <day>")
u32 g_mitb_last_brand = 0;        // the last briefcase won this session

const std::vector<u32> &BriefcaseHolders(u32 today) {
  if (!g_mitb_dirty && g_mitb_day == today)
    return g_mitb_holders;
  g_mitb_dirty = false;
  g_mitb_day = today;
  g_mitb_holders.clear();
  std::vector<std::pair<u32, u32>> won, cleared;
  std::ifstream f(StatsFile());
  std::string line;
  u32 id = 0, day = 0;
  u32 brand = 0;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "mitbbrand %u %u %u", &id, &brand, &day) == 3) {
      if (day <= today)
        g_mitb_brand[id] = brand;
    } else if (std::sscanf(line.c_str(), "mitbclear %u %u", &id, &day) == 2) {
      if (day <= today)
        cleared.push_back({id, day});
    } else if (std::sscanf(line.c_str(), "mitb %u %u", &id, &day) == 2) {
      if (day <= today && id < 512)
        won.push_back({id, day});
    }
  }
  u32 last = 0;
  bool any = false;
  for (const auto &[i, d] : won)
    if (!any || d > last)
      last = d, any = true;
  for (const auto &[i, d] : won) {
    if (!any || d != last || std::find(g_mitb_holders.begin(), g_mitb_holders.end(), i) != g_mitb_holders.end())
      continue;
    const bool gone = std::any_of(cleared.begin(), cleared.end(), [&](const auto &c) {
      return c.first == i && c.second >= last;
    });
    if (!gone)
      g_mitb_holders.push_back(i);
  }
  return g_mitb_holders;
}

// ---- the women's events and the number of special matches (2.0; see MakeSpecialMatches below) --------
//
// Their lines of universe_stats.txt: "wmitb <id> <day>" a women's briefcase won, "wmitbclear <id> <day>" cashed in,
// "wrumble <id> <day>" the women's Royal Rumble won. (A later day's lines: a future an older save left.)
struct WomenLines {
  u32 won_day = 0, rumble = 512, rumble_day = 0;
  std::vector<u32> won, holders;  // the last PPV's winners, and those who still hold their briefcase
};
bool g_women_dirty = true;
bool g_women_lines = false;  // (briefcases or a Rumble won: followed even with the matches turned off after)
// The number of matches asked: event 1 Money in the Bank, 2 Elimination Chamber, 3 Royal Rumble; -1 the game's.
int SpecialCount(u32 event, bool women) {
  const auto at = [](int v, int low, int high) { return std::clamp(v, low, high); };
  if (women)
    return event == 1   ? at(REXCVAR_GET(wwe12_universe_mitb_women), 0, 2)
           : event == 2 ? at(REXCVAR_GET(wwe12_universe_chamber_women), 0, 4)
                        : at(REXCVAR_GET(wwe12_universe_rumble_women), 0, 1);
  const int men = event == 1   ? at(REXCVAR_GET(wwe12_universe_mitb_briefcases), 0, 2)
                  : event == 2 ? at(REXCVAR_GET(wwe12_universe_chamber_men), -1, 4)
                               : at(REXCVAR_GET(wwe12_universe_rumble_men), 0, 1);
  if ((event != 2 && men == 1) || (men == 0 && !SpecialCount(event, true)))
    return -1;  // (at least one match)
  return men;
}
bool SpecialMatchesOn() {
  for (const u32 e : {1u, 2u, 3u})
    if (SpecialCount(e, true) > 0 || SpecialCount(e, false) >= 0)
      return Enabled();
  return false;
}
bool CashInAll() { return Enabled() && REXCVAR_GET(wwe12_universe_cash_in_all); }
bool WomenEvents() {
  return Enabled() && (g_women_lines || SpecialCount(1, true) || SpecialCount(2, true) || SpecialCount(3, true));
}
const WomenLines &WomenToday(u32 today) {
  static WomenLines s_lines;
  static u32 s_day = ~0u;
  if (!g_women_dirty && s_day == today)
    return s_lines;
  g_women_dirty = false;
  s_day = today;
  s_lines = {};
  std::ifstream f(StatsFile());
  std::string line;
  u32 id = 0, day = 0;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] != 'w')
      continue;
    if (std::sscanf(line.c_str(), "wmitbclear %u %u", &id, &day) == 2) {
      if (day <= today && day >= s_lines.won_day)
        std::erase(s_lines.holders, id);
    } else if (std::sscanf(line.c_str(), "wmitb %u %u", &id, &day) == 2) {
      if (day > today || id >= 512)
        continue;
      if (day != s_lines.won_day)
        s_lines.won.clear(), s_lines.holders.clear(), s_lines.won_day = day;
      if (std::find(s_lines.won.begin(), s_lines.won.end(), id) == s_lines.won.end())
        s_lines.won.push_back(id), s_lines.holders.push_back(id);
    } else if (std::sscanf(line.c_str(), "wrumble %u %u", &id, &day) == 2) {
      if (day <= today && id < 512)
        s_lines.rumble = id, s_lines.rumble_day = day;
    }
  }
  g_women_lines = !s_lines.holders.empty() || s_lines.rumble < 512;
  return s_lines;
}
// who holds a women's briefcase
std::vector<u32> WomenHolders(u32 today) {
  return WomenEvents() ? WomenToday(today).holders : std::vector<u32>{};
}

struct Reign {
  u32 title, place, holder, from_day, to_day;  // to_day = ~0u while it goes on
};

// The title history, from the file: every reign, in order.
// (up_to: lines of a later day are left out: they belong to a future that an older save, loaded again, left)
std::vector<Reign> LoadReigns(u32 up_to = ~0u) {
  std::vector<Reign> reigns;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 title, place, holder, old_holder, day;
    if (std::sscanf(line.c_str(), "title %u %u %u %u %u", &title, &place, &holder, &old_holder,
                    &day) != 5 || day > up_to)
      continue;
    for (Reign &r : reigns)
      if (r.title == title && r.place == place && r.to_day == ~0u)
        r.to_day = day;
    if (holder != kNobody)
      reigns.push_back({title, place, holder, day, ~0u});
  }
  return reigns;
}

// The match lines of universe_stats.txt (written after each Universe match, see the match results
// hook): "rumble <id> <won> <day>", "mania <id> <main event> <won> <day>", "mitb <id> <day>"
// (won the briefcase), "cashin <id> <won> <day>".
struct MatchStats {
  u32 rumble_wins = 0, rumble_entries = 0, mania_matches = 0, mania_main_events = 0,
      mania_wins = 0, mitb_wins = 0, cash_ins = 0, cash_in_wins = 0;
};

MatchStats LoadMatchStats(u32 id) {
  MatchStats m;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 who, a, b, day;
    if (std::sscanf(line.c_str(), "rumble %u %u %u", &who, &a, &day) == 3 && who == id) {
      ++m.rumble_entries;
      m.rumble_wins += a ? 1 : 0;
    } else if (std::sscanf(line.c_str(), "mania %u %u %u %u", &who, &a, &b, &day) == 4 &&
               who == id) {
      ++m.mania_matches;
      m.mania_main_events += a ? 1 : 0;
      m.mania_wins += b ? 1 : 0;
    } else if (std::sscanf(line.c_str(), "mitb %u %u", &who, &day) == 2 && who == id) {
      ++m.mitb_wins;
    } else if (std::sscanf(line.c_str(), "cashin %u %u %u", &who, &a, &day) == 3 && who == id) {
      ++m.cash_ins;
      m.cash_in_wins += a ? 1 : 0;
    }
  }
  return m;
}

// (2.0) A tournament's bracket of 4, 8 or 16 (a vacant title's, kind 0; the King of the Ring, kind 1), one round a
// card (see "tournaments 2.0" at the end of the file). Lines of universe_stats.txt:
// "bracket <day> <kind> <title> <host> <final> <n> <seed 1> ... <seed n>" (seeds in the bracket's order: pairs 1-2,
// 3-4...; title 255 for none; host the weekly show of its rounds, 255 = the title's shows; final a PPV 10-22, 255 =
// the host), "bwin <day> <kind> <winner>" (a match of it won: a Superstar's wins in it say how far he went),
// "bend <day> <kind>" (cancelled or given up), "kotr <winner> <day>" (a King of the Ring crowned).
struct Bracket {
  u32 day = 0, kind = 0, title = 255, host = 255, final_ppv = 255;
  std::vector<u32> seeds;
  std::map<u32, u32> wins;
  std::map<std::pair<u32, u32>, u32> due_since;  // a pair's match: the first card it could go on ("bdue")
  bool ended = false;
  u32 DueSince(u32 a, u32 b) const {
    const auto it = due_since.find({std::min(a, b), std::max(a, b)});
    return it == due_since.end() ? ~0u : it->second;
  }
  u32 Rounds() const {
    u32 r = 0;
    while ((size_t(1) << r) < seeds.size())
      ++r;
    return r;
  }
  u32 WinsOf(u32 id) const {
    const auto it = wins.find(id);
    return it == wins.end() ? 0 : it->second;
  }
  // round r's places (512: not known yet)
  std::vector<u32> Round(u32 r) const {
    std::vector<u32> p = seeds;
    for (u32 k = 0; k < r && p.size() > 1; ++k) {
      std::vector<u32> next;
      for (size_t i = 0; i + 1 < p.size(); i += 2) {
        u32 w = 512;
        for (const u32 x : {p[i], p[i + 1]})
          if (x < 512 && WinsOf(x) >= k + 1)
            w = x;
        next.push_back(w);
      }
      p = std::move(next);
    }
    return p;
  }
  u32 Winner() const {
    const std::vector<u32> f = Round(Rounds());
    return f.size() == 1 ? f[0] : 512;
  }
  // the next matches to play: the lowest round's undecided pairs whose two Superstars are known ({a, b, round})
  std::vector<std::array<u32, 3>> Pending() const {
    for (u32 r = 0; r < Rounds(); ++r) {
      const std::vector<u32> p = Round(r);
      std::vector<std::array<u32, 3>> out;
      bool open = false;
      for (size_t i = 0; i + 1 < p.size(); i += 2) {
        const u32 a = p[i], b = p[i + 1];
        if ((a < 512 && WinsOf(a) > r) || (b < 512 && WinsOf(b) > r))
          continue;  // (decided)
        open = true;
        if (a < 512 && b < 512)
          out.push_back({a, b, r});
      }
      if (open)
        return out;
    }
    return {};
  }
};

std::vector<Bracket> LoadBrackets() {
  std::vector<Bracket> all;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream s(line);
    std::string key;
    s >> key;
    u32 day = 0, kind = 0;
    if (key == "bracket") {
      Bracket b;
      u32 n = 0;
      if (!(s >> b.day >> b.kind >> b.title >> b.host >> b.final_ppv >> n) || (n != 4 && n != 8 && n != 16))
        continue;
      for (u32 k = 0, id = 0; k < n && s >> id; ++k)
        b.seeds.push_back(id);
      if (b.seeds.size() == n)
        all.push_back(std::move(b));
    } else if (key == "bwin" || key == "bend") {
      u32 winner = 512;
      if (!(s >> day >> kind) || (key == "bwin" && !(s >> winner)))
        continue;
      for (Bracket &b : all)
        if (b.day == day && b.kind == kind) {
          if (key == "bend")
            b.ended = true;
          else if (winner < 512)
            ++b.wins[winner];
        }
    } else if (key == "bdue") {  // "bdue <day> <kind> <a> <b> <since>"
      u32 a = 512, c = 512, since = 0;
      if (!(s >> day >> kind >> a >> c >> since))
        continue;
      for (Bracket &b : all)
        if (b.day == day && b.kind == kind)
          b.due_since.emplace(std::make_pair(std::min(a, c), std::max(a, c)), since);
    }
  }
  return all;
}

void StatsReset() {
  const std::filesystem::path file = StatsFile();
  std::error_code ec;
  if (!file.empty() && std::filesystem::exists(file, ec))
    std::filesystem::rename(file, file.parent_path() / "universe_stats_before_reset.txt", ec);
}

// ---- the Superstars' original brands ------------------------------------------------------------
//
// A Superstar's brand (RAW 0, SmackDown 1, ...) is in his own record (286 bytes, sub_82684910(id),
// +24..+27, the Universe reads +27 by sub_826D2B50), not in the Universe block: a reset left the
// brands as they were. The original records come from misc.pac's group /CHAR/DAT (class at 0x820ECC78),
// read by sub_82DCAA58(this, data, size): for each roster place k < 323 (sub_82683878), its Superstar
// sub_82A33440(k), entry of 4 + 286 bytes (u16 version 1, u16 size + 4), into the record k
// (sub_82683940) or, when this+48 is set, into the buffer there. The data is kept when the game reads
// it; a reset reads it again into a buffer of ours and puts back bytes +24..+27 of every record.
// Created Superstars (ids < 50, sub_82A330D8) have no original record: their brand is kept.
// So is a mod's added superstar's (Wwe12AddedSuperstar): the disc's record at his place is a blank or DLC one, whose
// brand put him back on SmackDown (a player's Goldberg, WCW, 2026-11-09); he keeps the one he has.
REX_EXTERN(__imp__sub_82DCAA58);  // /CHAR/DAT reader (this, data, size)
REX_EXTERN(__imp__sub_82A33418);  // Superstar -> roster place (512: none)
REX_EXTERN(__imp__sub_82A330D8);  // a created Superstar?
REX_EXTERN(__imp__sub_82684910);  // a Superstar's record
REX_EXTERN(__imp__sub_82A33458);  // a Superstar in the game's data (the reader skips the others)

constexpr u32 kRosterPlaces = 323, kRecordSize = 286;
u32 g_char_data = 0, g_char_size = 0;

extern "C" REX_FUNC(sub_82DCAA58) {
  const u32 data = ctx.r4.u32, size = ctx.r5.u32;
  if (!bd::mem::load<u32>(ctx.r3.u32 + 48) && data && size && size < 0x400000) {
    auto *memory = REX_KERNEL_MEMORY();
    if (g_char_data && g_char_size < size) {
      memory->SystemHeapFree(g_char_data);
      g_char_data = 0;
    }
    if (!g_char_data)
      g_char_data = memory->SystemHeapAlloc(size, 0x20);
    if (g_char_data) {
      std::memcpy(bd::mem::at<u8>(g_char_data), bd::mem::at<u8>(data), size);
      g_char_size = size;
    }
    BD_INFO("[univers] /CHAR/DAT read: {} bytes kept", g_char_size);
  }
  __imp__sub_82DCAA58(ctx, base);
}

void RestoreBrands(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;  // the reader needs ~3 KB of stack
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  if (!g_char_data) {
    BD_INFO("[univers] reset: /CHAR/DAT not read this session, brands kept");
    return;
  }
  auto *memory = REX_KERNEL_MEMORY();
  const u32 reader = memory->SystemHeapAlloc(64, 0x10);
  const u32 records = memory->SystemHeapAlloc(kRosterPlaces * kRecordSize, 0x10);
  if (reader && records) {
    std::memset(bd::mem::at<u8>(reader), 0, 64);
    std::memset(bd::mem::at<u8>(records), 0, kRosterPlaces * kRecordSize);
    bd::mem::store<u32>(reader + 48, records);
    Call(in, base, __imp__sub_82DCAA58, reader, g_char_data, g_char_size);
    u32 changed = 0, read = 0, kept = 0;
    for (u32 k = 0; k < kRosterPlaces; ++k)
      for (u32 o = 0; o < kRecordSize; o += 4)
        if (bd::mem::load<u32>(records + k * kRecordSize + o)) {
          ++read;
          break;
        }
    BD_INFO("[univers] reset: {} original records read, reader now at +{}", read,
            bd::mem::load<u32>(reader + 48) - records);
    for (u32 id = 50; id < 512 && REXCVAR_GET(wwe12_universe_probe); ++id) {
      const u32 place = Call(in, base, __imp__sub_82A33418, id);
      const u32 to = Call(in, base, __imp__sub_82684910, id);
      if (place >= kRosterPlaces || !to)
        continue;
      const u32 from = records + place * kRecordSize;
      BD_INFO("[univers] brands: {} place {} in data {} now {}/{}/{}/{} original {}/{}/{}/{}", id,
              place, Call(in, base, __imp__sub_82A33458, id), bd::mem::load<u8>(to + 24),
              bd::mem::load<u8>(to + 25), bd::mem::load<u8>(to + 26), bd::mem::load<u8>(to + 27),
              bd::mem::load<u8>(from + 24), bd::mem::load<u8>(from + 25),
              bd::mem::load<u8>(from + 26), bd::mem::load<u8>(from + 27));
    }
    for (u32 id = 50; id < 512; ++id) {
      if (Call(in, base, __imp__sub_82A330D8, id))
        continue;
      if (Wwe12AddedSuperstar(id)) {
        ++kept;
        continue;
      }
      const u32 place = Call(in, base, __imp__sub_82A33418, id);
      if (place >= kRosterPlaces)
        continue;
      const u32 from = records + place * kRecordSize;
      const u32 to = Call(in, base, __imp__sub_82684910, id);
      if (!to || !Call(in, base, __imp__sub_82A33458, id))  // no original record for him
        continue;
      for (u32 k = 24; k < 28; ++k)
        if (bd::mem::load<u8>(to + k) != bd::mem::load<u8>(from + k)) {
          bd::mem::store<u8>(to + k, bd::mem::load<u8>(from + k));
          ++changed;
        }
    }
    BD_INFO("[univers] reset: original brands put back ({} bytes changed, {} added superstar(s) kept theirs)",
            changed, kept);
  }
  if (reader)
    memory->SystemHeapFree(reader);
  if (records)
    memory->SystemHeapFree(records);
}

void ClearSaturdayPpvs();  // (the PPVs of a Saturday, below)

bool ResetUniverse(const PPCContext &in, u8 *base) {
  const u32 universe = Call(in, base, __imp__sub_82683A30, 0);
  if (!g_start_data || !g_start_size || !universe) {
    BD_INFO("[univers] reset: no start data (0x{:08X}, {} bytes), nothing done", g_start_data,
            g_start_size);
    return false;
  }
  Call(in, base, __imp__sub_826D5938, universe);
  Call(in, base, __imp__sub_826BE3C0, g_start_data, g_start_size);
  ResetUniverseChampions();
  RestoreBrands(in, base);
  StatsReset();
  ClearSaturdayPpvs();
  BD_INFO("[univers] reset: done (block 0x{:08X} cleared, start data applied, default champions)",
          universe);
  return true;
}

// ---- the EDIT UNIVERSE dialogue -------------------------------------------------------------

enum class Step {
  kIdle, kMenu, kConfirm, kDone, kHint, kVacateAsk, kVacateDone, kTitles, kAttire, kSaving, kChoose
};
Step g_step = Step::kIdle;
u32 g_screen = 0;  // the Universe menu screen the dialogue belongs to
u32 g_answer = 0;  // guest word for the message box's answer
u32 g_vacate_title = 0;  // the title the VACANT question is about

// The one-time hint: the first time the Universe menu shows (2 s in, no other message box open),
// a message says the reset exists and where. Documents\wwe12\universe_reset_hint.txt remembers
// it was shown.
std::filesystem::path HintFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "universe_reset_hint.txt";
}

int g_hint_pending = -1;  // -1: not checked yet

bool HintPending() {
  if (g_hint_pending < 0) {
    const std::filesystem::path file = HintFile();
    std::error_code ec;
    g_hint_pending = !file.empty() && !std::filesystem::exists(file, ec);
  }
  return g_hint_pending == 1;
}

void HintShown() {
  g_hint_pending = 0;
  const std::filesystem::path file = HintFile();
  if (!file.empty())
    std::ofstream(file) << "The RESET UNIVERSE hint was shown.\n";
}

// The message box closed? (answer: 1 = yes for a question, the chosen line for a choice list)
bool BoxClosed(const PPCContext &in, u8 *base, u32 &answer) {
  if (!g_answer)
    g_answer = REX_KERNEL_MEMORY()->SystemHeapAlloc(16, 0x10);
  answer = 0xFFFFFFFFu;
  if (!g_answer)
    return true;
  bd::mem::store<u32>(g_answer, 0xFFFFFFFFu);
  if (!Call(in, base, __imp__sub_8254E8C8, g_answer))
    return false;
  answer = bd::mem::load<u32>(g_answer);
  // A choice box closed with B gives the line under the cursor too: the box's word +20 tells them
  // apart (1 after A, sub_824D1A20; 0 after B, sub_824D1A50). B is only allowed in our choice boxes.
  const u32 box = bd::mem::load<u32>(0x8324DEF0);
  if (box && bd::mem::load<u32>(box + 20) == 0 &&
      (g_step == Step::kMenu || g_step == Step::kAttire || g_step == Step::kChoose))
    answer = 0xFFFFFFFFu;
  return true;
}

// The sub-menu: the game's choice box with our three lines (guest array of string pointers).
void AskMenu(const PPCContext &in, u8 *base) {
  static u32 s_choices = 0;
  if (!s_choices)
    s_choices = REX_KERNEL_MEMORY()->SystemHeapAlloc(kChoiceCount * 4, 0x10);
  if (!s_choices)
    return;
  for (u32 i = 0; i < kChoiceCount; ++i)
    bd::mem::store<u32>(s_choices + i * 4, GuestText(kChoiceText + i));
  Call(in, base, __imp__sub_8260DD80, 0, kAskText, s_choices, kChoiceCount, 1, 0);  // 1: B cancels
}

// ---- EDIT TITLES: the game's TITLE MANAGEMENT screen ------------------------------------------

constexpr u32 kTitleScreenSize = 2560;
constexpr u32 kMainMenuManager = 0x8317C594;  // the main menu's manager (its active pad)
u32 g_titles = 0;                             // the TITLE MANAGEMENT object while it is open
u32 g_menu_frames = 0;                        // frames since the sub-menu opened
u32 g_box_lines = 0;    // lines of the choice box shown (3: the third line is placed by hand)

bool OpenTitles(const PPCContext &in, u8 *base) {
  const u32 manager = bd::mem::load<u32>(kMainMenuManager);
  const u32 pad = manager ? Call(in, base, __imp__sub_8253E240, manager) : 0;
  const u32 object = Call(in, base, __imp__sub_821A0000, kTitleScreenSize);
  if (!object) {
    BD_INFO("[univers] titles: no memory for TITLE MANAGEMENT");
    return false;
  }
  Call(in, base, __imp__sub_82564548, object, pad);
  g_titles = object;
  BD_INFO("[univers] titles: TITLE MANAGEMENT opened (0x{:08X}, pad {})", object, pad);
  return true;
}

// Done once its state (object+228+16) is 5, as the main menu's scene checks it.
bool TitlesFinished() { return bd::mem::load<u32>(g_titles + 228 + 16) == 5; }

void CloseTitles(const PPCContext &in, u8 *base) {
  Call(in, base, __imp__sub_82565A30, g_titles, 1);
  // The button bar keeps TITLE MANAGEMENT's prompts (X VACATE TITLE): back to the Universe
  // menu's set, 9 (A SELECT, B BACK), as the menu itself sets it (sub_825463E8).
  Call(in, base, __imp__sub_828942C0, 9);
  BD_INFO("[univers] titles: TITLE MANAGEMENT closed");
  g_titles = 0;
}

// ---- a third line in the choice box -----------------------------------------------------------
//
// The box's layout (layout = box+1952; elements of 240 bytes in an array at +8, count at +24, as
// sub_824C5458 reads them) was read with wwe12_universe_probe on 2026-10-20. Element fields: +0
// kind, +4 x, +8 y (in the parent's units), +12/+16 scale, +80 font name, +176 parent, +180
// hidden, +184..+196 colour (RGBA floats; the cursor's line is red), +200 text.
// - 0xD2 / 0xD3: the two choice lines (font001, y -8 / +8);
// - 0xD6 / 0xD7: their red underlines (red_line01, y -2 / +14), shown for the cursor's line;
// - a third choice goes to 0xD4, a smaller text of another group (font000, scale 0.7) drawn over
//   the first line, and its "underline" is 0xD8, a textless element: nothing shows.
// While our sub-menu is open, 0xD4 becomes a copy of 0xD3 one step lower (its text and colour
// stay the game's), and the three lines with their underlines move up 3/4 of a step into the
// empty line under the question, so that the third stays inside the box. The cursor code
// (sub_8288F0A0) shows underline 0xD6 + cursor, so 0xD8 (textless) for the third line: there, the
// second line's underline 0xD7 is moved under the third line instead (an underline of another
// group, such as the yes/no boxes' 0xDC, stays hidden: tested). The elements are put back as they
// were when the box closes.

constexpr u32 kMessageBox = 0x8324DEF0;
constexpr u32 kLine1 = 0xD2, kLine2 = 0xD3, kLine3 = 0xD4;
constexpr u32 kUnder1 = 0xD6, kUnder2 = 0xD7, kUnder3State = 0xD8;

u32 BoxElement(u32 id) {
  const u32 box = bd::mem::load<u32>(kMessageBox);
  const u32 layout = box ? bd::mem::load<u32>(box + 1952) : 0;
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  if (!array || id >= bd::mem::load<u32>(layout + 24))
    return 0;
  return array + id * 240;
}

struct SavedElement {
  u32 id = 0, at = 0;
  u8 bytes[240] = {};
};
SavedElement g_saved[6];
bool g_saved_ok = false;

const SavedElement &Saved(u32 id) {
  for (const SavedElement &e : g_saved)
    if (e.id == id)
      return e;
  return g_saved[0];
}
float SavedFloat(u32 id, u32 o) {
  u32 v;
  std::memcpy(&v, Saved(id).bytes + o, 4);
  v = _byteswap_ulong(v);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

// An element made a copy of a saved one, except the fields listed (kept).
void CopyElement(u32 to, u32 from_id, std::initializer_list<u32> keep) {
  const u8 *src = Saved(from_id).bytes;
  for (u32 o = 0; o < 240; o += 4) {
    if (std::find(keep.begin(), keep.end(), o) != keep.end())
      continue;
    std::memcpy(bd::mem::at<u8>(to + o), src + o, 4);
  }
}

void PlaceThirdChoice() {
  if (!g_saved_ok) {
    // Once the box has laid its lines out (the second line has its text).
    // 0xD8 too: it is the yes/no boxes' YES, and the cursor code leaves its transparency there.
    const u32 ids[6] = {kLine1, kLine2, kLine3, kUnder1, kUnder2, kUnder3State};
    const u32 line2 = BoxElement(kLine2);
    if (!line2 || !bd::mem::load<u32>(line2 + 200))
      return;
    for (int i = 0; i < 6; ++i) {
      g_saved[i].id = ids[i];
      g_saved[i].at = BoxElement(ids[i]);
      if (!g_saved[i].at)
        return;
      std::memcpy(g_saved[i].bytes, bd::mem::at<u8>(g_saved[i].at), 240);
    }
    g_saved_ok = true;
  }
  const float step = SavedFloat(kLine2, 8) - SavedFloat(kLine1, 8);
  const float up = step * 0.75f;
  const u32 line1 = BoxElement(kLine1), line2 = BoxElement(kLine2), line3 = BoxElement(kLine3);
  const u32 under1 = BoxElement(kUnder1), under2 = BoxElement(kUnder2);
  const u32 under3_state = BoxElement(kUnder3State);
  if (!line1 || !line2 || !line3 || !under1 || !under2 || !under3_state)
    return;
  CopyElement(line3, kLine2, {180, 184, 188, 192, 196, 200});
  bd::mem::store<float>(line1 + 8, SavedFloat(kLine1, 8) - up);
  bd::mem::store<float>(line2 + 8, SavedFloat(kLine2, 8) - up);
  bd::mem::store<float>(line3 + 8, SavedFloat(kLine2, 8) + step - up);
  bd::mem::store<float>(under1 + 8, SavedFloat(kUnder1, 8) - up);
  const u32 box = bd::mem::load<u32>(kMessageBox);
  if (box && bd::mem::load<u32>(box + 56) == 2) {  // the cursor on the third line
    bd::mem::store<u32>(under2 + 180, bd::mem::load<u32>(under3_state + 180));
    bd::mem::store<u32>(under2 + 196, bd::mem::load<u32>(under3_state + 196));
    bd::mem::store<float>(under2 + 8, SavedFloat(kUnder2, 8) + step - up);
  } else {
    bd::mem::store<float>(under2 + 8, SavedFloat(kUnder2, 8) - up);
  }
}

// More than 3 lines (our paged boxes, up to kMaxLines): the box is laid out for 2 lines (texts D2 /
// D3, small-font copies D4 / D5 at the same places, underlines D6 / D7); its cursor code walks count
// lines over 0xD2 + i, so a 5th line's text lands in an underline, and its hidden 7-line list
// (E1-E8) is never drawn. A text element draws "\n" as a new line (the question does): so D2 shows
// all our lines but the cursor's (left empty), white, and D3, at the same place, only the cursor's
// line (the others empty), red; everything else of the choice hidden, every frame after the cursor
// code.
constexpr u32 kMaxLines = 7;  // a 6-Superstar match and RANDOM
SavedElement g_many[12];
bool g_many_ok = false;
u32 g_many_text[kMaxLines] = {};  // the lines' guest strings

void PlaceManyChoices() {
  const u32 lines = std::min(g_box_lines, kMaxLines);
  if (!g_many_ok) {
    u32 k = 0;
    for (u32 id = 0xD2; id <= 0xDD; ++id)
      g_many[k++].id = id;
    for (SavedElement &e : g_many) {
      e.at = BoxElement(e.id);
      if (!e.at)
        return;
      std::memcpy(e.bytes, bd::mem::at<u8>(e.at), 240);
    }
    g_many_ok = true;
  }
  static u32 s_block = 0;
  if (!s_block)
    s_block = REX_KERNEL_MEMORY()->SystemHeapAlloc(4 * 512, 0x10);
  if (!s_block)
    return;
  const u32 box = bd::mem::load<u32>(kMessageBox);
  const u32 cursor = box ? std::min(bd::mem::load<u32>(box + 56), lines - 1) : 0;
  // two columns across the box (a block's text is centred on its y): the first half on
  // the left (D2 white, D3 red), the rest on the right (D4 white, D5 red)
  const u32 left = (lines + 1) / 2;
  std::string white[2], red[2];
  size_t longest[2] = {0, 0};  // (each column's longest line: long ones side by side overlap, UNIVERSE OPTIONS)
  for (u32 k = 0; k < lines; ++k) {
    const char *t = g_many_text[k] ? bd::mem::try_at<const char>(g_many_text[k]) : nullptr;
    const size_t n = t ? std::strlen(t) : 0;
    longest[k < left ? 0 : 1] = std::max(longest[k < left ? 0 : 1], n);
  }
  for (u32 k = 0; k < lines; ++k) {
    const char *t = g_many_text[k] ? bd::mem::try_at<const char>(g_many_text[k]) : nullptr;
    const std::string line = t ? t : "";
    const u32 col = k < left ? 0 : 1, row = col ? k - left : k;
    white[col] += (row ? "\n" : "") + (k == cursor ? std::string(" ") : line);
    red[col] += (row ? "\n" : "") + (k == cursor ? line : std::string(" "));
  }
  // a block is centred on its y: the right column padded to the left one's lines, so rows align
  for (u32 row = lines - left; row < left; ++row) {
    white[1] += "\n ";
    red[1] += "\n ";
  }
  for (u32 id = 0xD6; id <= 0xDD; ++id)
    if (const u32 at = BoxElement(id))
      bd::mem::store<u32>(at + 180, 1);
  static const float kRed[4] = {0.8039f, 0.0784f, 0.0784f, 1.0f}, kWhite[4] = {1, 1, 1, 1};
  const u32 ids[4] = {0xD2, 0xD3, 0xD4, 0xD5};
  for (u32 i = 0; i < 4; ++i) {
    const u32 at = BoxElement(ids[i]);
    if (!at)
      continue;
    const u32 col = i / 2;
    const bool is_red = i % 2 == 1;
    const std::string &text = is_red ? red[col] : white[col];
    const u32 str = s_block + i * 512;
    std::memset(bd::mem::at<char>(str), 0, 512);
    std::memcpy(bd::mem::at<char>(str), text.data(), std::min<size_t>(text.size(), 511));
    std::memcpy(bd::mem::at<u8>(at), g_many[0].bytes, 240);  // the first line as laid out
    bd::mem::store<float>(at + 4, col ? 75.0f : -75.0f);
    float scale = left > 3 ? 0.82f : 0.9f;
    // two lines side by side fit up to about 40 characters together at 0.9: smaller beyond (not under 0.55)
    if (longest[0] + longest[1] > 40)
      scale = std::max(0.55f, scale * 40.0f / float(longest[0] + longest[1]));
    bd::mem::store<float>(at + 8, -2.0f);
    bd::mem::store<float>(at + 12, scale);
    bd::mem::store<float>(at + 16, scale);
    bd::mem::store<u32>(at + 180, 0);
    bd::mem::store<u32>(at + 200, str);
    for (u32 c = 0; c < 4; ++c)
      bd::mem::store<float>(at + 184 + c * 4, (is_red ? kRed : kWhite)[c]);
  }
}

void RestoreChoiceElements() {
  if (g_saved_ok)
    for (const SavedElement &e : g_saved)
      std::memcpy(bd::mem::at<u8>(e.at), e.bytes, 240);
  g_saved_ok = false;
  if (g_many_ok)
    for (const SavedElement &e : g_many)
      std::memcpy(bd::mem::at<u8>(e.at), e.bytes, 240);
  g_many_ok = false;
}

// Dev (wwe12_universe_probe): the choice elements, to see what the box's layout holds.
void DumpChoiceElements(const char *when) {
  for (u32 id = 0xC8; id <= 0xE8; ++id) {
    const u32 e = BoxElement(id);
    if (!e)
      continue;
    std::string words;
    for (u32 o = 0; o < 240; o += 4)
      words += fmt::format(" {:08X}", bd::mem::load<u32>(e + o));
    BD_INFO("[univers] box {} element 0x{:02X} @0x{:08X}:{}", when, id, e, words);
  }
}

}  // namespace

namespace {

// While a Universe match's edit menu is built: the label of the row that becomes SAVE (see
// sub_82574BD8 below), given the game's "SAVE" instead.
u32 g_save_label = 0;
constexpr u32 kGameSaveText = 238;

}  // namespace

// The string manager's "text of id": EDIT SUPERSTAR's new label and our questions.
REX_EXTERN(__imp__sub_821A4400);
namespace {
u32 QualNewsText(u32 id);
void FlushNews(const PPCContext &in, u8 *base);
void AnnounceChampions(const PPCContext &in, u8 *base, bool menu);
void DraftCheck(const PPCContext &in, u8 *base);
}  // namespace

// SCHEDULE's full button bars (set 518: A SELECT, B BACK, X EDIT; set 6: B BACK, shared with other
// screens) get "Y EDIT DAY" at the end of their last label: that label is one of ours (27053 = the
// game's EDIT, 27054 = its BACK), the game's text plus "   Y EDIT DAY" while SCHEDULE shows, the
// game's text alone elsewhere.
constexpr u32 kEditPlusDayText = 27053, kBackPlusDayText = 27054;
constexpr u32 kGameEditText = 45409, kGameBackText = 45040;
u32 g_universe_menu_for_bar = 0;  // the Universe menu (its +288 the panel shown, +276 SCHEDULE)
// CHAMPIONSHIPS of a show of its own brand (SHOW EDIT): the bar's X.
// (27059 is also the game's own, NEWS' lines: ours only while that bar shows; "NO TITLE" on each news, test of 2026-12-24)
constexpr u32 kNoTitleText = 27059;
int g_no_title_label = -1;  // set 505's own third label while the page's bar shows (-1: not lent)
// SHOW EDIT's bar (set 4: A SELECT, B CANCEL, shared): its CANCEL becomes 27055 = the game's CANCEL
// plus "   Y MATCHES" while SHOW EDIT is open.
constexpr u32 kCancelPlusMatchesText = 27055, kGameCancelText = 45041;
bool g_show_edit_open = false;
// RANKINGS' first screen (set 9: A SELECT, B BACK, shared by many screens): its BACK becomes 27056 =
// the game's BACK plus "   Y STATISTICS" while RANKINGS shows its titles (menu +288 == +264, R+2360
// = 0: no title's ranking open).
constexpr u32 kBackPlusStatsText = 27056;
// MATCH CARDS' bars (sub_82556138: set 521 a match to play, 513 the same when sub_82555DD0 says so; 517 no match
// to play, 6 a match played). 521 / 513 are a single text each (45415 / 45413: the whole bar, B BACK X SIMULATE
// Y INTERFERE RB EDIT, icons inside), which becomes 27057 / 27058: the game's text (kept here) plus
// "   LB MATCH OPTIONS" in the Universe.
constexpr u32 kOptionsBarText[2] = {27057, 27058};
u32 g_options_bar_game[2] = {0, 0};  // the game's label each replaced
// (LB on MATCH CARDS: MATCH OPTIONS and its lines; global, as the bar text below needs it)
const char *MatchOptionsWord(size_t k) {
  // 0 the box, 1 TITLE AT STAKE, 2 MYSTERY, 3 #1 CONTENDER, 4 none, 5 the contender box's question
  static const char *const kWords[5][6] = {
      {"MATCH OPTIONS", "TITLE AT STAKE", "MYSTERY", "#1 CONTENDER", "NONE",
       "#1 CONTENDER\nThe winner of this match becomes the #1 contender for:"},
      {"OPTIONS DU MATCH", "TITRE EN JEU", "MYST\xC3\x88RE", "N\xC2\xB0" "1 ASPIRANT", "AUCUN",
       "N\xC2\xB0" "1 ASPIRANT\nLe vainqueur de ce match devient l'aspirant n\xC2\xB0" "1 au titre :"},
      {"MATCH-OPTIONEN", "TITEL STEHT AUF DEM SPIEL", "GEHEIM", "HERAUSFORDERER NR. 1", "KEINER",
       "HERAUSFORDERER NR. 1\nDer Sieger dieses Matches wird Herausforderer Nr. 1 auf:"},
      {"OPCIONES DEL COMBATE", "T\xC3\x8DTULO EN JUEGO", "MISTERIO", "CONTENDIENTE N.\xC2\xBA" " 1", "NINGUNO",
       "CONTENDIENTE N.\xC2\xBA" " 1\nEl ganador de este combate ser\xC3\xA1 el contendiente n.\xC2\xBA" " 1 al:"},
      {"OPZIONI INCONTRO", "TITOLO IN PALIO", "MISTERO", "SFIDANTE N. 1", "NESSUNO",
       "SFIDANTE N. 1\nIl vincitore di questo incontro diventa lo sfidante n. 1 al:"}};
  return kWords[CurrentLang()][k];
}

// Gameplay's texts (wwe12_match_modes.cpp: the character select's "FINISHERS: n"): the game's text it
// asks for, then its completed copy.
u32 Wwe12MatchModesGameText(u32 id);  // 0 = not Gameplay's; else the game's text to complete
u32 Wwe12MatchModesText(u32 game);    // the completed text's guest address (or game as is)

extern "C" REX_FUNC(sub_821A4400) {
  if (const u32 mm = Wwe12MatchModesGameText(ctx.r4.u32)) {
    ctx.r4.u64 = mm;
    __imp__sub_821A4400(ctx, base);
    ctx.r3.u64 = Wwe12MatchModesText(ctx.r3.u32);
    return;
  }
  if (g_save_label && ctx.r4.u32 == g_save_label)
    ctx.r4.u64 = kGameSaveText;
  const u32 asked = ctx.r4.u32;
  if (asked >= 27140 && asked <= 27147) {  // MATCH #1 - #8
    __imp__sub_821A4400(ctx, base);
    ctx.r3.u64 = BigNumberText(asked, ctx.r3.u32);
    return;
  }
  if (asked == kBackPlusStatsText) {
    ctx.r4.u64 = kGameBackText;
    __imp__sub_821A4400(ctx, base);
    const u32 m = g_universe_menu_for_bar;
    const u32 r = m ? bd::mem::load<u32>(m + 264) : 0;
    const bool rankings = Enabled() && r && bd::mem::load<u32>(0x8324E51C) == 1 &&
                          (bd::mem::load<u32>(m + 288) == r ||
                           bd::mem::load<u32>(m + 28 + 28) == 2) &&  // or RANKINGS' line chosen
                          bd::mem::load<u32>(r + 2360) == 0;
    const char *game = ctx.r3.u32 ? bd::mem::try_at<const char>(ctx.r3.u32) : nullptr;
    if (rankings && game) {
      static const char *const kStats[5] = {"STATISTICS", "STATISTIQUES", "STATISTIKEN",
                                            "ESTAD\xC3\x8DSTICAS", "STATISTICHE"};
      static u32 s_at = 0;
      if (!s_at)
        s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(128, 0x10);
      if (s_at) {
        const std::string text = std::string(game) + "   \xEE\x80\x87 " + kStats[CurrentLang()];
        std::memset(bd::mem::at<char>(s_at), 0, 128);
        std::memcpy(bd::mem::at<char>(s_at), text.data(), std::min<size_t>(text.size(), 127));
        ctx.r3.u64 = s_at;
      }
    }
    return;
  }
  if ((asked == kOptionsBarText[0] && g_options_bar_game[0]) || (asked == kOptionsBarText[1] && g_options_bar_game[1])) {
    ctx.r4.u64 = g_options_bar_game[asked == kOptionsBarText[1]];
    __imp__sub_821A4400(ctx, base);
    const char *game = ctx.r3.u32 ? bd::mem::try_at<const char>(ctx.r3.u32) : nullptr;
    if (Enabled() && game && bd::mem::load<u32>(0x8324E51C) == 1) {
      static u32 s_at[2] = {};
      u32 &at = s_at[asked == kOptionsBarText[1]];
      if (!at)
        at = REX_KERNEL_MEMORY()->SystemHeapAlloc(256, 0x10);
      if (at) {
        std::string text = std::string(game) + "   \xEE\x80\x8B " + MatchOptionsWord(0);  // (U+E00B: LB)
        static const char *const kOther[5] = {"OTHER MATCHES", "AUTRES MATCHS", "WEITERE MATCHES", "OTROS COMBATES",
                                              "ALTRI INCONTRI"};
        if (BigCardToday())  // (a PPV of more than 8 matches: LEFT / RIGHT)
          text += std::string("   < > ") + kOther[CurrentLang()];
        std::memset(bd::mem::at<char>(at), 0, 256);
        std::memcpy(bd::mem::at<char>(at), text.data(), std::min<size_t>(text.size(), 255));
        ctx.r3.u64 = at;
      }
    }
    return;
  }
  if (asked == kNoTitleText && g_no_title_label >= 0) {
    static const char *const kNoTitle[5] = {"NO TITLE", "AUCUN TITRE", "KEIN TITEL", "SIN T\xC3\x8DTULO",
                                            "NESSUN TITOLO"};
    static u32 s_at = 0;
    if (!s_at)
      s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(32, 0x10);
    if (s_at)
      std::snprintf(bd::mem::at<char>(s_at), 32, "%s", kNoTitle[CurrentLang()]);
    ctx.r3.u64 = s_at;
    return;
  }
  if (asked == kCancelPlusMatchesText) {
    ctx.r4.u64 = kGameCancelText;
    __imp__sub_821A4400(ctx, base);
    const char *game = ctx.r3.u32 ? bd::mem::try_at<const char>(ctx.r3.u32) : nullptr;
    if (Enabled() && g_show_edit_open && game) {
      static const char *const kMatches[5] = {"MATCHES", "MATCHS", "MATCHES", "COMBATES",
                                              "INCONTRI"};
      static u32 s_at = 0;
      if (!s_at)
        s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(128, 0x10);
      if (s_at) {
        const std::string text = std::string(game) + "   \xEE\x80\x87 " + kMatches[CurrentLang()];
        std::memset(bd::mem::at<char>(s_at), 0, 128);
        std::memcpy(bd::mem::at<char>(s_at), text.data(), std::min<size_t>(text.size(), 127));
        ctx.r3.u64 = s_at;
      }
    }
    return;
  }
  if (asked == kEditPlusDayText || asked == kBackPlusDayText) {
    ctx.r4.u64 = asked == kEditPlusDayText ? kGameEditText : kGameBackText;
    __imp__sub_821A4400(ctx, base);
    const u32 m = g_universe_menu_for_bar;
    const bool schedule = Enabled() && m && bd::mem::load<u32>(0x8324E51C) == 1 &&  // in the Universe
                          bd::mem::load<u32>(m + 288) == bd::mem::load<u32>(m + 276);
    const char *game = ctx.r3.u32 ? bd::mem::try_at<const char>(ctx.r3.u32) : nullptr;
    if (schedule && game) {
      static u32 s_at[2] = {};
      u32 &at = s_at[asked == kBackPlusDayText];
      if (!at)
        at = REX_KERNEL_MEMORY()->SystemHeapAlloc(128, 0x10);
      if (at) {
        const std::string text = std::string(game) + "   \xEE\x80\x87 " + Text(kDayText);
        std::memset(bd::mem::at<char>(at), 0, 128);
        std::memcpy(bd::mem::at<char>(at), text.data(), std::min<size_t>(text.size(), 127));
        ctx.r3.u64 = at;
      }
    }
    return;
  }
  const u32 id = ctx.r4.u32;
  __imp__sub_821A4400(ctx, base);
  if (const u32 text = InterferenceQuestionText(id)) {  // (the interference box asking our question)
    ctx.r3.u64 = text;
    return;
  }
  if (const u32 text = Enabled() ? QualNewsText(id) : 0) {
    ctx.r3.u64 = text;
    return;
  }
  if (Enabled() && (id == kEditSuperstarText || id == kContenderText || id == kStatsText ||
                    id == kChooseText || id == kDayText ||
                    (id >= kAskText && id <= kLastText))) {
    if (const u32 text = GuestText(id))
      ctx.r3.u64 = text;
  } else if (const u32 text = Wwe12NativeGraphicsGuestText(id)) {
    ctx.r3.u64 = text;  // OPTIONS > GRAPHICS in the game's menus (wwe12_graphics_menu.cpp)
  } else if (const u32 text = Wwe12PresetNameText(id, u32(ctx.lr))) {
    ctx.r3.u64 = text;  // preset entrances / move-sets named (wwe12_preset_names.cpp)
  }
}

// BATL/SAVE read end (this, pack): keep the Universe's start data.
REX_EXTERN(__imp__sub_826EC008);
extern "C" REX_FUNC(sub_826EC008) {
  const PPCContext in = ctx;
  __imp__sub_826EC008(ctx, base);
  KeepStartData(in, base, in.r4.u32);
}

namespace {
void OpenUniverseMenu(const PPCContext &in, u8 *base);
void Chosen(const PPCContext &in, u8 *base, u32 answer);
}  // namespace

// UNIVERSE OPTIONS, our line under EDIT BRAND (2.0, defined with the menu's per-frame update)
bool Wwe12MenuLineChosen(const PPCContext &in, u8 *base, u32 screen);
bool Wwe12MenuLineButtons(const PPCContext &in, u8 *base, u32 screen);

// The Universe menu's action (A on an entry): EDIT UNIVERSE opens the sub-menu first.
REX_EXTERN(__imp__sub_825453D8);
extern "C" REX_FUNC(sub_825453D8) {
  const u32 screen = ctx.r3.u32;
  if (Wwe12MenuLineChosen(ctx, base, screen))
    return;
  if (Enabled() && g_step == Step::kIdle && bd::mem::try_load<u32>(screen) == kUniverseMenuVtbl &&
      bd::mem::try_load<u32>(screen + 28) == kEditSuperstarEntry) {
    g_screen = screen;
    g_step = Step::kMenu;
    g_box_lines = kChoiceCount;
    g_menu_frames = 0;
    g_saved_ok = false;  // the box lays its lines out again: take them before moving them
    OpenUniverseMenu(ctx, base);
    return;
  }
  if (g_step != Step::kIdle)
    return;  // a dialogue is open: no transition meanwhile
  __imp__sub_825453D8(ctx, base);
}

// ---- VACANT (a title no show uses) --------------------------------------------------------
//
// A Superstar's page has a grid of belts (screen vtable 0x82029BB8). Its action, sub_825B47B0
// (grid = r3, its owner = grid - 28): the chosen cell is owner+(118 + grid[+640])*4 (cells:
// owner+656 count), a cell = {title, place}; the edited Superstar is grid+256. It reads the
// cell's holder (sub_82DEA428 = sub_82A39FC8(title, place, 1)); when that is already the edited
// Superstar it does nothing, otherwise it gives the title (sub_82DEA418 = sub_82A3A060), or asks
// for a partner first for a tag title. As in SvR 2011, choosing the belt a Superstar already holds
// now offers to vacate it, for a title no weekly show uses (each show's record, U + 27360 +
// show * 984, has at +904 one byte per title: 0 = unused, 1-4 = MAJOR / MINOR / TAG / DIVA, as
// sub_826CC180 reads it). Universe only (*0x8324E51C == 1: the Universe champions table).
namespace {

constexpr u32 kBeltGridVtbl = 0x82029BB8;
constexpr u32 kInUniverseFlag = 0x8324E51C;

bool TitleUsedByAShow(const PPCContext &in, u8 *base, u32 title) {
  const u32 universe = Call(in, base, __imp__sub_82683A30, 0);
  if (!universe)
    return true;  // unknown: leave it alone
  for (u32 show = 0; show < 10; ++show)
    if (bd::mem::load<u8>(universe + 27360 + show * 984 + 904 + title))
      return true;
  return false;
}

}  // namespace

REX_EXTERN(__imp__sub_825B47B0);  // the belt grid's action
REX_EXTERN(__imp__sub_82A39FC8);  // holder (title, place, universe check)
REX_EXTERN(__imp__sub_82A3A060);  // set holder (title, holder, place)
static std::map<u32, u32> g_news_champion;       // title -> the last new champion announced
struct TitleWon {
  u32 holder;
  bool vacant;  // (nobody held it: the game never announces it)
  ULONGLONG tick;
};
static std::map<u32, TitleWon> g_title_match_change;  // titles won in a match, to announce ("New Champion")
extern "C" REX_FUNC(sub_825B47B0) {
  const u32 grid = ctx.r3.u32;
  if (Enabled() && g_step == Step::kIdle && bd::mem::try_load<u32>(grid) == kBeltGridVtbl &&
      bd::mem::load<u32>(kInUniverseFlag) == 1) {
    const u32 owner = grid - 28;
    const int k = int(bd::mem::load<u32>(grid + 640));
    const int count = int(bd::mem::load<u32>(owner + 656));
    const u32 cell = (k >= 0 && k < count) ? bd::mem::load<u32>(owner + (118 + k) * 4) : 0;
    if (cell) {
      const u32 title = bd::mem::load<u32>(cell), place = bd::mem::load<u32>(cell + 4);
      const u32 edited = bd::mem::load<u32>(grid + 256);
      if (title < kTitleCount && Call(ctx, base, __imp__sub_82A39FC8, title, place, 1) == edited &&
          !TitleUsedByAShow(ctx, base, title)) {
        g_screen = grid;
        g_vacate_title = title;
        g_step = Step::kVacateAsk;
        Call(ctx, base, __imp__sub_8254E7E8, kVacateAskText);
        return;
      }
    }
  }
  if (g_step != Step::kIdle && grid == g_screen)
    return;  // our question is open
  __imp__sub_825B47B0(ctx, base);
}

namespace {

void VacateTitle(const PPCContext &in, u8 *base, u32 title) {
  Call(in, base, __imp__sub_82A3A060, title, kNobody, 0);
  Call(in, base, __imp__sub_82A3A060, title, kNobody, 1);
  BD_INFO("[univers] title {} vacated (no show uses it)", title);
}

}  // namespace

// TITLE MANAGEMENT's X button (VACATE TITLE, this = the screen object): the chosen row is
// [+28] + [+2520] (cursor + scroll), its title at +380 + row * 24. In the Universe, a title a
// weekly show uses stays: the game's message box says why.
REX_EXTERN(__imp__sub_82565390);
REX_EXTERN(__imp__sub_82A39CE8);  // title: tag team?
extern "C" REX_FUNC(sub_82565390) {
  const u32 screen = ctx.r3.u32;
  // (VacantTitlesOn: any title, tag ones too; back on the Universe menu, TitleSetupTick asks what to do with it)
  if (Enabled() && !VacantTitlesOn() && bd::mem::load<u32>(kInUniverseFlag) == 1) {
    const u32 row = bd::mem::load<u32>(screen + 28) + bd::mem::load<u32>(screen + 2520);
    const u32 title = row < 64 ? bd::mem::load<u32>(screen + 380 + row * 24) : kTitleCount;
    // (with tournaments on, a show's title may be vacated: a tournament crowns the next champion)
    // (with the unpredictable Universe a single show title may be vacated when a 4-man tournament can crown the
    // next champion; never left vacant: the game empties a title's ranking with its champion, and the show then
    // finds nobody for its matches - SmackDown at 0-1 match, user's test 2026-11-20; a tag title: still refused)
    if (title < kTitleCount && TitleUsedByAShow(ctx, base, title) &&
        (!UltimateTournamentsOn() || Call(ctx, base, __imp__sub_82A39CE8, title))) {
      BD_INFO("[univers] titles: VACATE refused, a show uses title {}", title);
      Call(ctx, base, __imp__sub_8254E680, kTitleUsedText);
      return;
    }
    // (a tournament not possible: fewer than 4 free contenders in the title's ranking - as just after the title was
    // given back: its ranking comes back with the next show)
    if (title < kTitleCount && TitleUsedByAShow(ctx, base, title) && !UltimateTourneyPossible(ctx, base, title)) {
      static const char *const kNoTourney[5] = {
          "This title cannot be vacant now: its 4-man tournament needs 4 free contenders in its ranking.\n"
          "Try again after the next show.",
          "Ce titre ne peut pas \xC3\xAAtre vacant maintenant : son tournoi \xC3\xA0 4 demande 4 pr\xC3\xA9tendants "
          "libres dans son classement.\nR\xC3\xA9" "essayez apr\xC3\xA8s le prochain show.",
          "Dieser Titel kann jetzt nicht vakant werden: sein Turnier mit 4 braucht 4 freie Herausforderer in seiner "
          "Rangliste.\nVersuche es nach der n\xC3\xA4" "chsten Show erneut.",
          "Este t\xC3\xADtulo no puede quedar vacante ahora: su torneo de 4 necesita 4 aspirantes libres en su "
          "clasificaci\xC3\xB3n.\nInt\xC3\xA9ntalo de nuevo tras el pr\xC3\xB3ximo show.",
          "Questo titolo non pu\xC3\xB2 essere vacante ora: il suo torneo a 4 richiede 4 sfidanti liberi nella sua "
          "classifica.\nRiprova dopo il prossimo show."};
      BD_INFO("[univers] titles: VACATE refused, fewer than 4 free contenders for title {}", title);
      g_stats_text = kNoTourney[int(CurrentLang())];
      Call(ctx, base, __imp__sub_8254E680, kStatsText);
      return;
    }
  }
  __imp__sub_82565390(ctx, base);
}

// ---- Universe attires (as in WWE 2K14) --------------------------------------------------------
//
// A Universe match always starts with every Superstar in attire 0: sub_826BE900(this, M, match, 1)
// fills the match-select object M (*0x8324DEFC, shared with the character select) from the card,
// and its setter sub_828A9E50 resets each place's attire. Places: M + [M+15960] * 1596 + 124 + i *
// 244 (+0 id, +16 attire, +20 Superstar Threads slot or -1, +44 controller). After the card is
// loaded, each Superstar gets the attire chosen for him here (or one of his attires at random),
// set the way the character select does it (sub_825AE158): sub_828AA050(M, place, attire) and
// sub_828AA070(M, place, threads slot). The player can still change it in EDIT PARTICIPANTS.
//
// His attires, listed as the character select lists them (sub_825ADD48):
// - ORIGINAL (string 6571): attire 0, slot -1;
// - the game's attires: table T = *0x8324E524, [T+3200] entries of 40 bytes {id, count, 4 x {name
//   string id, unlock}}; sub_82A41D50(T, id, 0) = count (attire 0 included), sub_82A41C70(T, id, k)
//   = {name, unlock} of attire k, sub_82A3FE18(id, k) = unlocked; attire k, slot -1;
// - his Superstar Threads attires: 3 records of 108 bytes at sub_82685CD8(id) + 744 + j * 108:
//   +0 the attire it is made from (-1 = empty slot), +40 its name (text); attire [+0], slot j.
// Created Superstars (their attires are elsewhere) are left alone.
//
// The choice: Y on a Superstar's page in the Universe (screen vtable 0x82028C88; Y = button 0x40,
// handled for every layout screen by sub_824D1AF0, empty on that page, whose X is DEFAULT; the
// page's Superstar is sub_82DEA3A8()) opens the game's choice box with ORIGINAL, his attires and
// RANDOM (string 278); more than three lines go on pages ("MORE..."). Kept in
// Documents\wwe12\universe_attires.txt ("id attire slot" lines; random = "id -1 -1"), not in the
// save.

REX_EXTERN(__imp__sub_826BE900);  // Universe card -> match select (this, M, match, 1)
REX_EXTERN(__imp__sub_828AA050);  // match select: a place's attire (M, place, attire)
REX_EXTERN(__imp__sub_828AA070);  // match select: a place's Superstar Threads slot (M, place, slot)
REX_EXTERN(__imp__sub_82A41D50);  // attires: count (T, id, unlocked only)
REX_EXTERN(__imp__sub_82A41C70);  // attires: {name, unlock} of attire k (T, id, k)
REX_EXTERN(__imp__sub_82A3FE18);  // attires: attire k unlocked? (id, k)
REX_EXTERN(__imp__sub_82685CD8);  // a Superstar's record in save block 2 (Superstar Threads at +744)
REX_EXTERN(__imp__sub_82DEA3A8);  // Superstar page: the Superstar shown
REX_EXTERN(__imp__sub_824D1AF0);  // layout screens: button 0x40 (Y)
REX_EXTERN(__imp__sub_8254E920);  // the Universe screens' shared layout

namespace {

constexpr u32 kSuperstarPageVtbl = 0x82028C88;
constexpr u32 kAttireTable = 0x8324E524;
constexpr u32 kStringManager = 0x8317B86C;
constexpr u32 kOriginalText = 6571, kRandomText = 278;
constexpr u32 kFirstCreated = 50;  // Superstar ids 0-49 are created Superstars

// One line of the attire box / one attire a match can use.
struct Attire {
  int attire = 0;  // -1 = random, -2 = "more..."
  int slot = -1;   // Superstar Threads slot, or -1
  bool operator==(const Attire &o) const { return attire == o.attire && slot == o.slot; }
};
const Attire kRandom{-1, -1}, kMore{-2, -1};

std::map<u32, Attire> g_attires;  // Superstar id -> chosen attire
bool g_attires_loaded = false;

std::filesystem::path AttiresFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "universe_attires.txt";
}

void LoadAttires() {
  if (g_attires_loaded)
    return;
  g_attires_loaded = true;
  std::ifstream f(AttiresFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 id;
    int attire, slot;
    if (std::sscanf(line.c_str(), "%u %d %d", &id, &attire, &slot) == 3)
      g_attires[id] = {attire, slot};
  }
}

void SaveAttires() {
  const std::filesystem::path file = AttiresFile();
  if (file.empty())
    return;
  std::ofstream f(file);
  f << "# Universe attires chosen in the game (Y on a Superstar's page): Superstar id, attire, "
       "Superstar Threads slot (-1 = none). \"id -1 -1\" = random.\n";
  for (const auto &[id, a] : g_attires)
    f << id << ' ' << a.attire << ' ' << a.slot << '\n';
}

// The game's text of an id (guest address), in the player's language.
u32 GameText(const PPCContext &in, u8 *base, u32 id) {
  return Call(in, base, __imp__sub_821A4400, bd::mem::load<u32>(kStringManager), id);
}

// Every attire of a Superstar, as the character select lists them, with their names (guest texts).
std::vector<std::pair<Attire, u32>> SuperstarAttires(const PPCContext &in, u8 *base, u32 id) {
  std::vector<std::pair<Attire, u32>> out;
  out.push_back({{0, -1}, GameText(in, base, kOriginalText)});
  if (id < kFirstCreated)
    return out;
  const u32 table = bd::mem::load<u32>(kAttireTable);
  const u32 count = table ? Call(in, base, __imp__sub_82A41D50, table, id, 0) : 0;
  for (u32 k = 1; k < count && k < 8; ++k) {
    if (!Call(in, base, __imp__sub_82A3FE18, id, k))
      continue;  // locked
    const u32 info = Call(in, base, __imp__sub_82A41C70, table, id, k);
    const u32 name = info ? bd::mem::load<u32>(info) : 0;
    out.push_back({{int(k), -1}, name ? GameText(in, base, name) : 0});
  }
  if (const u32 record = Call(in, base, __imp__sub_82685CD8, id))
    for (int j = 0; j < 3; ++j) {
      const u32 threads = record + 744 + u32(j) * 108;
      const int from = int(bd::mem::load<u32>(threads));
      if (from >= 0)
        out.push_back({{from, j}, threads + 40});
    }
  return out;
}

// The attire box being shown.
u32 g_attire_id = 0;
std::vector<std::pair<Attire, u32>> g_attire_options;  // lines: attires then RANDOM
std::vector<std::pair<Attire, u32>> g_attire_page;     // the lines of the page shown
size_t g_attire_first = 0;                             // first option of the page shown

void ShowAttirePage(const PPCContext &in, u8 *base, size_t first) {
  g_attire_first = first;
  g_attire_page.clear();
  const size_t left = g_attire_options.size() - first;
  if (left <= 3) {
    g_attire_page.assign(g_attire_options.begin() + first, g_attire_options.end());
  } else {
    g_attire_page = {g_attire_options[first], g_attire_options[first + 1],
                     {kMore, GuestText(kAttireMoreText)}};
  }
  static u32 s_choices = 0;
  if (!s_choices)
    s_choices = REX_KERNEL_MEMORY()->SystemHeapAlloc(4 * 4, 0x10);
  if (!s_choices)
    return;
  for (size_t i = 0; i < g_attire_page.size(); ++i)
    bd::mem::store<u32>(s_choices + u32(i) * 4, g_attire_page[i].second);
  // The question, with the current choice.
  LoadAttires();
  const auto it = g_attires.find(g_attire_id);
  const Attire current = it == g_attires.end() ? Attire{0, -1} : it->second;
  u32 current_text = GameText(in, base, kOriginalText);
  for (const auto &[a, text] : g_attire_options)
    if (a == current)
      current_text = text;
  const char *name = current_text ? bd::mem::try_at<const char>(current_text) : nullptr;
  g_attire_question.clear();  // Text(kAttireText) gives the language's format again
  char buffer[480];
  std::snprintf(buffer, sizeof(buffer), Text(kAttireText), name ? name : "");
  g_attire_question = buffer;
  g_box_lines = u32(g_attire_page.size());
  g_menu_frames = 0;
  g_saved_ok = false;
  Call(in, base, __imp__sub_8260DD80, 0, kAttireText, s_choices, g_box_lines, 1, 0);  // 1: B cancels
}

// ---- paged choice boxes (the game's box, 2 lines + MORE... a page) -------------------------------
//
// The game's choice box shows 3 lines at most: longer lists go by pages of two lines and "MORE...",
// as the attire box. The answer goes to a function of ours (B closes the box).

struct Chooser {
  std::string question;
  std::vector<std::string> options;
  std::function<void(const PPCContext &, u8 *, size_t)> done;
  size_t first = 0;
  std::vector<size_t> page;  // the options on the box (npos: MORE...)
};
Chooser g_chooser;

void ShowChoosePage(const PPCContext &in, u8 *base, size_t first) {
  Chooser &c = g_chooser;
  c.first = first < c.options.size() ? first : 0;
  c.page.clear();
  const size_t left = c.options.size() - c.first;
  if (left <= kMaxLines) {
    for (size_t i = c.first; i < c.options.size(); ++i)
      c.page.push_back(i);
  } else {
    for (size_t i = 0; i + 1 < kMaxLines; ++i)
      c.page.push_back(c.first + i);
    c.page.push_back(std::string::npos);
  }
  static u32 s_lines = 0, s_choices = 0;
  if (!s_lines)
    s_lines = REX_KERNEL_MEMORY()->SystemHeapAlloc(kMaxLines * 96, 0x10);
  if (!s_choices)
    s_choices = REX_KERNEL_MEMORY()->SystemHeapAlloc(kMaxLines * 4, 0x10);
  if (!s_lines || !s_choices)
    return;
  for (size_t i = 0; i < c.page.size(); ++i) {
    const u32 at = s_lines + u32(i) * 96;
    const std::string &t =
        c.page[i] == std::string::npos ? std::string(Text(kAttireMoreText)) : c.options[c.page[i]];
    std::memset(bd::mem::at<char>(at), 0, 96);
    std::memcpy(bd::mem::at<char>(at), t.data(), std::min<size_t>(t.size(), 95));
    bd::mem::store<u32>(s_choices + u32(i) * 4, at);
    g_many_text[i] = at;
  }
  // the box lays a one-line question over its first line: a title line above it (EDIT UNIVERSE,
  // the first line of our menu's question)
  g_choose_question = c.question;
  if (g_choose_question.find('\n') == std::string::npos) {
    const std::string ask = Text(kAskText);
    g_choose_question = ask.substr(0, ask.find('\n')) + "\n" + g_choose_question;
  }
  g_step = Step::kChoose;
  g_box_lines = u32(c.page.size());
  g_menu_frames = 0;
  g_saved_ok = false;
  g_many_ok = false;
  Call(in, base, __imp__sub_8260DD80, 0, kChooseText, s_choices, g_box_lines, 1, 0);  // 1: B cancels
}

void Choose(const PPCContext &in, u8 *base, std::string question, std::vector<std::string> options,
            std::function<void(const PPCContext &, u8 *, size_t)> done, size_t first = 0) {
  g_chooser.question = std::move(question);
  g_chooser.options = std::move(options);
  g_chooser.done = std::move(done);
  ShowChoosePage(in, base, first);
}

// An information box (closed by the per-frame driver).
void Inform(const PPCContext &in, u8 *base, const std::string &text) {
  g_stats_text = text;
  g_step = Step::kHint;
  Call(in, base, __imp__sub_8254E680, kStatsText);
}

void Chosen(const PPCContext &in, u8 *base, u32 answer) {
  g_step = Step::kIdle;
  Chooser &c = g_chooser;
  if (answer >= c.page.size())
    return;  // B
  if (c.page[answer] == std::string::npos) {
    ShowChoosePage(in, base, c.first + kMaxLines - 1);
    return;
  }
  const auto done = c.done;  // it may open another box
  done(in, base, c.page[answer]);
}

// ---- the Universe's schedule (as WWE 2K14's EDIT CALENDAR) -----------------------------------------
//
// U + 0xDE00: 7 bytes, a weekday each (Monday first) = the weekly show airing then (0 RAW, 1
// SmackDown, 2 Superstars, 3 NXT, 0xFF none); Sunday is never read there (PPVs). Shows 0-2 have their own
// booker (sub_826EB218), NXT uses the RAW one. U + 0xDDD0: 48 bytes, month * 4 + week = the
// PPV (10-22) or 0xFF. Show records: U + 27360 + k * 984 (+832 name; +929 + b: uses brand b,
// 0 RAW, 1 SmackDown). WWE '12's own SHOW EDIT only flips a show between Monday and Friday (and its
// label follows the show, not the table).

constexpr u32 kWeekTable = 0xDE00, kPpvTable = 0xDDD0, kShowRecords = 27360, kShowRecordSize = 984;
constexpr u32 kNoShow = 0xFF;
// Weekly shows offered: RAW, SmackDown, Superstars and the game's hidden show 3 "NXT" (brands 0 and 1, its own logo;
// booked by the RAW booker, as the factory gives shows 3-9; tested 2026-11-13 with the dev cvar
// wwe12_universe_show3_day: its cards are made and shown like the others).
// Off (default, until NXT is finished): EXACTLY 1.3.0 - NXT is not offered anywhere and our NXT hooks do nothing.
REXCVAR_DEFINE_BOOL(wwe12_universe_nxt, false, "WWE12",
                    "Universe: NXT (the game's hidden show 3) as a 4th weekly show (EDIT CALENDAR, SCHEDULE, MATCHES "
                    "PER SHOW). Unfinished: off by default.");
bool NxtOn() { return REXCVAR_GET(wwe12_universe_nxt); }
u32 WeeklyShows() { return NxtOn() ? 4 : 3; }

// ---- created weekly shows (2.0, as WWE 2K14's "create shows") -----------------------------------------------------
//
// The game keeps 10 weekly show records (0 RAW, 1 SmackDown, 2 Superstars, 3 NXT, 4-9 empty: name '', +927 = 255, no
// brand). A created show takes a free one of 4-9: the whole record of RAW, SmackDown or Superstars is copied into it
// (its brands, titles, match templates, logo, matchup, flags: every field the game's own), then its number (+927) and
// its name (+832) are set, and it is put on a weekday. All of it lives in the game's own records and week table, so in
// the save. Its booker: the factory sub_826EB218 reads the show (sub_826D0840(view)) and gives 0 and 3-9 RAW's booker,
// 1 SmackDown's, 2 Superstars' - a created show gets its base's (sub_826D0840 answers the base during that call). The
// booker then books it from its base's Superstars and titles, like its base; the card is the created show's.
constexpr u32 kFirstCreatedShow = 4, kLastCreatedShow = 9;
bool CreatedShow(u32 u, u32 k) {
  return u && k >= kFirstCreatedShow && k <= kLastCreatedShow &&
         bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 927) == k;
}
// a created show's base: 2 (both brands, as Superstars), 1 (SmackDown), else 0 (RAW)
u32 CreatedBase(u32 u, u32 k) {
  const u32 r = u + kShowRecords + k * kShowRecordSize;
  const bool raw = bd::mem::load<u8>(r + 929) != 0, sd = bd::mem::load<u8>(r + 930) != 0;
  return raw && sd ? 2 : sd ? 1 : 0;
}

// ---- a created show of a brand of its own (2.0, lot 2b: "the third brand") -----------------------------------------
//
// The method is Kaiko's (SvR 2011 PC port, extra_universe.cpp, ThirdBrandNight; the idea of its ECW brand comes from
// BryanCisf's Universe mod), rewritten for WWE '12, MIT licence: "Copyright (c) 2026 KaikoClanworth1 and the SvR 2011
// PC port contributors". The game books the night as its base's (RAW's booker); once it has, everybody on the card is
// replaced by a member of the brand (RecastBrandNight, below with the bookers).
// WWE '12 keeps 13 brands in the save (U + 0xC348, 53 bytes each: the name, +50 bit 0x80 in use): 0 RAW, 1 SmackDown,
// 2 NXT, 3 Diva, 4 LEGENDS, 5 WCW, 6 FREE AGENT, 7-12 the player's own (EDIT BRAND: ECW is made there). A Superstar's
// brand is one of them (+27), and EDIT BRAND moves them. The show's own brand b: its record's +929 + b, next to its
// base's (+929 / +930, still read by CreatedBase).
REXCVAR_DEFINE_BOOL(wwe12_universe_third_brand, true, "WWE12",
                    "Universe: CREATE A SHOW also offers the other brands of EDIT BRAND (NXT, WCW, a new ECW...): only "
                    "the brand's members wrestle on that show (8 needed). false = RAW's and SmackDown's only.");
REXCVAR_DEFINE_BOOL(wwe12_universe_brand_titles, true, "WWE12",
                    "Universe: the titles of a created show's own brand (ECW...) are really its: RANKINGS has a page for "
                    "it (LB / RB), its members are ranked, its champions defend on its shows and at the PPVs.");
constexpr u32 kBrandTable = 0xC348, kBrandSize = 53, kNoBrand = 0xFF;
constexpr size_t kBrandNightMembers = 8;  // (Kaiko's minimum)
constexpr u32 kOwnBrands[] = {2, 5, 7, 8, 9, 10, 11, 12};  // (not Diva, LEGENDS, FREE AGENT: EDIT SHOW refuses them)
REX_EXTERN(__imp__sub_826D3218);  // a Superstar in use in the Universe? (id, 1)
REX_EXTERN(__imp__sub_826D2B50);  // a Superstar's brand
REX_EXTERN(__imp__sub_826D3DC0);  // a Superstar's brand: write (id, brand)
REX_EXTERN(__imp__sub_82A32DB8);  // a Superstar: a woman?
REX_EXTERN(__imp__sub_826D3320);  // a Superstar's Universe record index, -1 if none

std::string BrandName(u32 u, u32 brand) {
  const char *n = bd::mem::try_at<const char>(u + kBrandTable + brand * kBrandSize);
  const std::string name = n ? std::string(n, strnlen(n, 45)) : std::string();
  return name.empty() ? "BRAND " + std::to_string(brand) : name;
}
// a created show's own brand, kNoBrand if none (or the setting is off)
u32 OwnBrandOf(u32 record) {  // (a show's record, or SHOW EDIT's copy of it)
  const u32 k = record ? bd::mem::load<u8>(record + 927) : 0xFF;
  if (!REXCVAR_GET(wwe12_universe_third_brand) || k < kFirstCreatedShow || k > kLastCreatedShow)
    return kNoBrand;
  for (const u32 b : kOwnBrands)
    if (bd::mem::load<u8>(record + 929 + b))
      return b;
  return kNoBrand;
}
u32 OwnBrand(u32 u, u32 k) { return CreatedShow(u, k) ? OwnBrandOf(u + kShowRecords + k * kShowRecordSize) : kNoBrand; }
// a brand's Superstars in use in the Universe, men and women; fit = not the injured ones
void BrandMembers(const PPCContext &in, u8 *base, u32 u, u32 brand, bool fit, std::vector<u32> &men,
                  std::vector<u32> &women) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(x, base, __imp__sub_826D3218, id, 1) || Call(x, base, __imp__sub_826D2B50, id) != brand)
      continue;
    if (fit) {
      const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
      if (index < 0 || (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u))
        continue;
    }
    (Call(x, base, __imp__sub_82A32DB8, id) ? women : men).push_back(id);
  }
}
size_t BrandCount(const PPCContext &in, u8 *base, u32 u, u32 brand) {
  std::vector<u32> men, women;
  BrandMembers(in, base, u, brand, false, men, women);
  return men.size() + women.size();
}
// the night being booked: its booker, the show, its own brand; which records were re-cast (bit i)
struct BrandNight {
  u32 booker = 0, show = 0, brand = kNoBrand, recast = 0;
  std::map<u32, u32> defenses;  // match -> the brand's title at stake in it (wwe12_universe_brand_titles)
};
BrandNight g_brand_night;

// the weekly shows offered: RAW, SmackDown, Superstars, NXT (with its setting), then the created ones
std::vector<u32> WeeklyShowList(u32 u) {
  std::vector<u32> shows;
  for (u32 k = 0; k < WeeklyShows(); ++k)
    shows.push_back(k);
  for (u32 k = kFirstCreatedShow; k <= kLastCreatedShow; ++k)
    if (CreatedShow(u, k))
      shows.push_back(k);
  return shows;
}
bool IsWeeklyShow(u32 u, u32 show) {
  const auto shows = WeeklyShowList(u);
  return std::find(shows.begin(), shows.end(), show) != shows.end();
}
thread_local int t_factory_show = -1;  // (sub_826EB218 making a created show's booker: its base, for sub_826D0840)
thread_local bool t_nxt_booking = false;  // (dev log) inside NXT's card call
bool NxtProbeLive();  // NXT is on and its booker lives (dev logs)
u32 g_nxt_probe_lines = 0;

struct CalendarWords {
  const char *calendar, *weekly, *ppvs, *days[6], *no_show, *move, *remove, *host, *raw, *smackdown,
      *both, *week, *airs_on, *pick_show, *pick_day, *pick_ppv, *pick_month, *pick_week, *what,
      *done_day, *done_none, *done_ppv, *done_ppv_none, *done_host, *matches, *pick_count,
      *default_count, *all_ppvs, *done_matches, *bumped, *menu;
};
const CalendarWords &CWords() {
  static const CalendarWords kWords[5] = {
      {"EDIT CALENDAR", "WEEKLY SHOWS", "PPVs", {"MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY",
       "FRIDAY", "SATURDAY"}, "NOT ON THE CALENDAR", "MOVE", "REMOVE FROM THE CALENDAR",
       "HOST SHOW", "RAW", "SMACKDOWN", "RAW AND SMACKDOWN", "WEEK", "on %s", "Which show?",
       "%s airs %s.\nWhich day?", "Which PPV?", "%s: which month?", "%s: which week of %s?",
       "%s (%s).\nWhat do you want to change?", "%s now airs on %s.", "%s is no longer on the calendar.",
       "%s now takes place in week %u of %s.", "%s is no longer on the calendar.",
       "%s is now hosted by %s.", "MATCHES PER SHOW", "%s: how many matches? (now %s)",
       "GAME DEFAULT", "ALL PPVs", "%s: %s.\nThe next cards will follow it.",
       "\n%s no longer airs (it was on that day).", "EDIT UNIVERSE"},
      {"MODIFIER LE CALENDRIER", "SHOWS HEBDOMADAIRES", "PPV", {"LUNDI", "MARDI", "MERCREDI",
       "JEUDI", "VENDREDI", "SAMEDI"}, "PAS AU CALENDRIER", "D\xC3\x89PLACER",
       "RETIRER DU CALENDRIER", "SHOW ORGANISATEUR", "RAW", "SMACKDOWN", "RAW ET SMACKDOWN",
       "SEMAINE", "le %s", "Quel show ?", "%s passe %s.\nQuel jour ?", "Quel PPV ?",
       "%s : quel mois ?", "%s : quelle semaine de %s ?", "%s (%s).\nQue voulez-vous changer ?",
       "%s passe maintenant le %s.", "%s n'est plus au calendrier.",
       "%s a maintenant lieu la semaine %u de %s.", "%s n'est plus au calendrier.",
       "%s est maintenant organis\xC3\xA9 par %s.", "MATCHS PAR SHOW",
       "%s : combien de matchs ? (actuellement %s)", "R\xC3\x89GLAGE DU JEU", "TOUS LES PPV",
       "%s : %s.\nLes prochaines cartes le suivront.",
       "\n%s ne passe plus (il \xC3\xA9tait ce jour-l\xC3\xA0).", "MODIFIER L'UNIVERS"},
      {"KALENDER BEARBEITEN", "WOCHENSHOWS", "PPVs", {"MONTAG", "DIENSTAG", "MITTWOCH",
       "DONNERSTAG", "FREITAG", "SAMSTAG"}, "NICHT IM KALENDER", "VERSCHIEBEN",
       "AUS DEM KALENDER NEHMEN", "AUSRICHTENDE SHOW", "RAW", "SMACKDOWN", "RAW UND SMACKDOWN",
       "WOCHE", "am %s", "Welche Show?", "%s l\xC3\xA4uft %s.\nWelcher Tag?", "Welcher PPV?",
       "%s: welcher Monat?", "%s: welche Woche im %s?", "%s (%s).\nWas m\xC3\xB6" "chtest du \xC3\xA4ndern?",
       "%s l\xC3\xA4uft jetzt am %s.", "%s ist nicht mehr im Kalender.",
       "%s findet jetzt in Woche %u im %s statt.", "%s ist nicht mehr im Kalender.",
       "%s wird jetzt von %s ausgerichtet.", "MATCHES PRO SHOW",
       "%s: wie viele Matches? (jetzt %s)", "SPIELSTANDARD", "ALLE PPVs",
       "%s: %s.\nDie n\xC3\xA4" "chsten Matchkarten folgen dem.",
       "\n%s l\xC3\xA4uft nicht mehr (sie war an dem Tag).", "WWE-WELT BEARBEITEN"},
      {"EDITAR CALENDARIO", "SHOWS SEMANALES", "PPV", {"LUNES", "MARTES", "MI\xC3\x89RCOLES", "JUEVES",
       "VIERNES", "S\xC3\x81" "BADO"}, "FUERA DEL CALENDARIO", "MOVER", "QUITAR DEL CALENDARIO",
       "SHOW ORGANIZADOR", "RAW", "SMACKDOWN", "RAW Y SMACKDOWN", "SEMANA", "el %s",
       "\xC2\xBF" "Qu\xC3\xA9 show?", "%s se emite %s.\n\xC2\xBF" "Qu\xC3\xA9 d\xC3\xAD" "a?",
       "\xC2\xBF" "Qu\xC3\xA9 PPV?", "%s: \xC2\xBF" "qu\xC3\xA9 mes?", "%s: \xC2\xBF" "qu\xC3\xA9 semana de %s?",
       "%s (%s).\n\xC2\xBF" "Qu\xC3\xA9 quieres cambiar?", "%s se emite ahora el %s.",
       "%s ya no est\xC3\xA1 en el calendario.", "%s es ahora la semana %u de %s.",
       "%s ya no est\xC3\xA1 en el calendario.", "%s lo organiza ahora %s.",
       "COMBATES POR SHOW", "%s: \xC2\xBF" "cu\xC3\xA1ntos combates? (ahora %s)", "VALOR DEL JUEGO",
       "TODOS LOS PPV", "%s: %s.\nLas pr\xC3\xB3ximas carteleras lo seguir\xC3\xA1n.",
       "\n%s ya no se emite (era ese d\xC3\xAD" "a).", "EDITAR UNIVERSO"},
      {"MODIFICA CALENDARIO", "SHOW SETTIMANALI", "PPV", {"LUNED\xC3\x8C", "MARTED\xC3\x8C",
       "MERCOLED\xC3\x8C", "GIOVED\xC3\x8C", "VENERD\xC3\x8C", "SABATO"}, "FUORI CALENDARIO", "SPOSTA",
       "TOGLI DAL CALENDARIO", "SHOW ORGANIZZATORE", "RAW", "SMACKDOWN", "RAW E SMACKDOWN",
       "SETTIMANA", "il %s", "Quale show?", "%s va in onda %s.\nQuale giorno?", "Quale PPV?",
       "%s: quale mese?", "%s: quale settimana di %s?", "%s (%s).\nCosa vuoi cambiare?",
       "%s ora va in onda il %s.", "%s non \xC3\xA8 pi\xC3\xB9 in calendario.",
       "%s ora si tiene nella settimana %u di %s.", "%s non \xC3\xA8 pi\xC3\xB9 in calendario.",
       "%s ora \xC3\xA8 organizzato da %s.", "INCONTRI PER SHOW",
       "%s: quanti incontri? (ora %s)", "VALORE DEL GIOCO", "TUTTI I PPV",
       "%s: %s.\nLe prossime card lo seguiranno.",
       "\n%s non va pi\xC3\xB9 in onda (era quel giorno).", "MODIFICA UNIVERSO"}};
  return kWords[CurrentLang()];
}

std::string Format(const char *format, const std::string &a, const std::string &b = {}) {
  char buffer[512];
  std::snprintf(buffer, sizeof(buffer), format, a.c_str(), b.c_str());
  return buffer;
}

u32 UniverseBlock(const PPCContext &in, u8 *base) { return Call(in, base, __imp__sub_82683A30, 0); }

std::string ShowName(u32 u, u32 show) {
  const char *n = bd::mem::try_at<const char>(u + kShowRecords + show * kShowRecordSize + 832);
  std::string name = n ? std::string(n, strnlen(n, 63)) : std::string();
  return name.empty() ? "?" : name;
}

std::string MonthName(const PPCContext &in, u8 *base, u32 month) {
  const u32 t = GameText(in, base, 27250 + month);  // JANUARY ... DECEMBER
  const char *n = t ? bd::mem::try_at<const char>(t) : nullptr;
  return n ? n : std::to_string(month + 1);
}

std::string ShowDay(u32 u, u32 show) {
  for (u32 d = 0; d < 6; ++d)
    if (bd::mem::load<u8>(u + kWeekTable + d) == show)
      return Format(CWords().airs_on, CWords().days[d]);
  return CWords().no_show;
}

// ---- PPVs on a Saturday (2.0) -------------------------------------------------------------------------------------
//
// The game keeps a PPV by week (U + 0xDDD0, month * 4 + week) and always plays it on that week's Sunday. A PPV set to
// SATURDAY keeps its week there (so everything that reads "this week's PPV" stays right), and only the question "which
// show airs on this day" (sub_826CCCD8, asked by the calendar, the cards, the news and the passing days) answers
// otherwise: on that week's Saturday the PPV (a weekly show of the Saturdays does not air that week), on its Sunday
// nothing (the game passes over an empty day by itself). So one PPV a week, Saturday or Sunday. The save is not changed: which PPVs are
// on a Saturday is kept in universe_shows.txt ("ppvday <ppv> 5"); without that file or this setting they are back on
// Sunday.
REXCVAR_DEFINE_BOOL(wwe12_universe_ppv_saturday, true, "WWE12",
                    "Universe: a PPV can be moved to the Saturday of its week (SCHEDULE > Y EDIT DAY, EDIT CALENDAR > "
                    "PPVs). false = every PPV on a Sunday, as the game.");
std::filesystem::path ShowsFile();         // (below: universe_shows.txt)
const char *PpvCountWord(bool one_ppv);
u32 PpvMatches(u32 ppv);  // (below: the number of matches the player gave a PPV, 0: none)
void ChoosePpvCount(const PPCContext &in, u8 *base, u32 ppv, const std::string &name);
bool TwoNights(u32 ppv);  // (a PPV of more than 8 matches on its Saturday and its Sunday, the player's choice)
void EndTwoNights(u32 ppv);
void MakeOpening(const PPCContext &in, u8 *base);  // (a PPV of more than 8 matches: its opening half made)
thread_local bool t_skip_sunday = false;  // (its Sunday is empty: the card was played whole)
std::atomic<u32> g_saturday_ppvs{0};       // bit k: PPV k is on a Saturday
std::atomic<bool> g_saturday_loaded{false};
u32 SaturdayMask() {
  if (!g_saturday_loaded.load(std::memory_order_acquire)) {
    const std::filesystem::path file = ShowsFile();
    if (file.empty())
      return 0;
    u32 mask = 0, ppv = 0, day = 0;
    std::ifstream f(file);
    std::string line;
    while (std::getline(f, line))
      if (std::sscanf(line.c_str(), "ppvday %u %u", &ppv, &day) == 2 && ppv >= 10 && ppv <= 22 && day == 5)
        mask |= 1u << ppv;
    g_saturday_ppvs = mask;
    g_saturday_loaded.store(true, std::memory_order_release);
  }
  return g_saturday_ppvs;
}
void SetSaturdayMask(u32 mask) {
  if (SaturdayMask() == mask)
    return;
  const std::filesystem::path file = ShowsFile();
  if (file.empty())
    return;
  g_saturday_ppvs = mask;
  std::vector<std::string> others;
  {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line))
      if (line.rfind("ppvday ", 0) != 0 && !line.empty())
        others.push_back(line);
  }
  std::ofstream f(file, std::ios::trunc);
  for (const auto &l : others)
    f << l << '\n';
  for (u32 k = 10; k <= 22; ++k)
    if (mask >> k & 1)
      f << "ppvday " << k << " 5\n";
  BD_INFO("[univers] calendar: PPVs on a Saturday: mask {:06X}", mask);
}
void ClearSaturdayPpvs() { SetSaturdayMask(0); }
bool SaturdayPpvsOn() { return Enabled() && REXCVAR_GET(wwe12_universe_ppv_saturday); }
bool OnSaturday(u32 ppv) { return ppv >= 10 && ppv <= 22 && SaturdayPpvsOn() && ((SaturdayMask() >> ppv & 1) || TwoNights(ppv)); }
void SetOnSaturday(u32 ppv, bool saturday) {
  if (ppv >= 10 && ppv <= 22)
    SetSaturdayMask(saturday ? SaturdayMask() | 1u << ppv : SaturdayMask() & ~(1u << ppv));
}
u32 WeekPpv(u32 u, u32 day) {  // the PPV of a day's week, kNoShow if none
  const u8 ppv = bd::mem::load<u8>(u + kPpvTable + (day / 28) % 12 * 4 + (day / 7) % 4);
  return ppv >= 10 && ppv <= 22 ? ppv : kNoShow;
}
u32 SaturdayPpv(u32 u, u32 day) {  // the PPV this day's week plays on its Saturday, kNoShow if none
  const u32 ppv = WeekPpv(u, day);
  return OnSaturday(ppv) ? ppv : kNoShow;
}
const char *SundayWord() {
  static const char *const kText[5] = {"SUNDAY", "DIMANCHE", "SONNTAG", "DOMINGO", "DOMENICA"};
  return kText[CurrentLang()];
}
const char *PpvDayWord(u32 ppv) {
  static std::string s_both;
  if (TwoNights(ppv))
    return (s_both = std::string(CWords().days[5]) + " + " + SundayWord()).c_str();
  return OnSaturday(ppv) ? CWords().days[5] : SundayWord();
}
const char *MoveDayWord(bool saturday) {  // the choice that puts a PPV on the other day
  static const char *const kText[2][5] = {
      {"MOVE TO SUNDAY", "PASSER AU DIMANCHE", "AUF SONNTAG LEGEN", "PASAR AL DOMINGO", "SPOSTA A DOMENICA"},
      {"MOVE TO SATURDAY", "PASSER AU SAMEDI", "AUF SAMSTAG LEGEN", "PASAR AL S\xC3\x81" "BADO", "SPOSTA A SABATO"}};
  return kText[saturday][CurrentLang()];
}

// Today must keep a show: the game never stands on a day without one (it goes from one to the next), and its MATCH
// CARDS then read the matches of no show (sub_82558EA0: 8 of them, each at address 0; crash of 2026-12-23, ECW deleted
// on its own day). So a change of the calendar that would leave today empty is undone, and said.
struct CalendarCopy {
  u8 week[7], ppvs[48];
  u32 saturdays;  // (SaturdayMask)
  u32 today;      // (TodayShow)
};
u32 TodayShow(u32 u);
CalendarCopy CopyCalendar(u32 u) {
  CalendarCopy c;
  std::memcpy(c.week, bd::mem::at<u8>(u + kWeekTable), sizeof c.week);
  std::memcpy(c.ppvs, bd::mem::at<u8>(u + kPpvTable), sizeof c.ppvs);
  c.saturdays = SaturdayMask();
  c.today = TodayShow(u);
  return c;
}
u32 TodayShow(u32 u) {  // as sub_826D0840: kNoShow if none
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), weekday = day % 7;
  const u32 saturday = weekday >= 5 ? SaturdayPpv(u, day) : u32(kNoShow);
  const u32 k = saturday != kNoShow ? (weekday == 5 || TwoNights(saturday) ? saturday : u32(kNoShow))
                : weekday < 6       ? bd::mem::load<u8>(u + kWeekTable + weekday)
                                    : bd::mem::load<u8>(u + kPpvTable + (day / 28) % 12 * 4 + (day / 7) % 4);
  const u32 r = u + kShowRecords + k * kShowRecordSize;
  return k < 23 && (bd::mem::load<u8>(r + 928) & 0x40) && bd::mem::load<u8>(r + 927) != kNoShow ? k : u32(kNoShow);
}
void SayTodayKept(const PPCContext &in, u8 *base, const std::string &name) {
  static const char *const kText[5] = {
      "%s is today's show.\nPlay or skip this day first, then change it.",
      "%s est le show d'aujourd'hui.\nJoue ou passe d'abord cette journ\xC3\xA9" "e, puis modifie-le.",
      "%s ist die heutige Show.\nSpiele oder \xC3\xBC" "berspringe zuerst diesen Tag, dann \xC3\xA4ndere sie.",
      "%s es el show de hoy.\nJuega o salta primero este d\xC3\xAD" "a y luego c\xC3\xA1mbialo.",
      "%s \xC3\xA8 lo show di oggi.\nGioca o salta prima questo giorno, poi modificalo."};
  BD_INFO("[univers] calendar: '{}' is today's show, left where it is", name);
  Inform(in, base, Format(kText[CurrentLang()], name));
}
// after a change: true if it emptied today, or changed a Saturday's show of today for a PPV or back (its card is not
// made for today) (the calendar is put back, the player told)
bool TodayEmptied(const PPCContext &in, u8 *base, u32 u, const CalendarCopy &before) {
  const u32 today_now = TodayShow(u);
  const bool saturday = bd::mem::load<u32>(u + kUniverseDay) % 7 == 5 && today_now != before.today &&
                        ((today_now >= 10 && today_now <= 22) || (before.today >= 10 && before.today <= 22));
  if (today_now != kNoShow && !saturday)
    return false;
  const CalendarCopy now = CopyCalendar(u);
  std::memcpy(bd::mem::at<u8>(u + kWeekTable), before.week, sizeof before.week);
  std::memcpy(bd::mem::at<u8>(u + kPpvTable), before.ppvs, sizeof before.ppvs);
  SetSaturdayMask(before.saturdays);
  const u32 today = TodayShow(u);
  if (today == kNoShow) {  // (empty before too: the change stands)
    std::memcpy(bd::mem::at<u8>(u + kWeekTable), now.week, sizeof now.week);
    std::memcpy(bd::mem::at<u8>(u + kPpvTable), now.ppvs, sizeof now.ppvs);
    SetSaturdayMask(now.saturdays);
    return false;
  }
  SayTodayKept(in, base, ShowName(u, today));
  return true;
}

void PickWeeklyShow(const PPCContext &in, u8 *base) {
  const CalendarWords &w = CWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  std::vector<std::string> shows;
  const std::vector<u32> list = WeeklyShowList(u);
  for (const u32 k : list)
    shows.push_back(ShowName(u, k));
  Choose(in, base, w.pick_show, shows, [list](const PPCContext &in, u8 *base, size_t pick) {
    const CalendarWords &w = CWords();
    const u32 u = UniverseBlock(in, base);
    if (pick >= list.size())
      return;
    const size_t show = list[pick];
    std::vector<std::string> days(w.days, w.days + 6);
    days.push_back(w.no_show);
    Choose(in, base, Format(w.pick_day, ShowName(u, u32(show)), ShowDay(u, u32(show))), days,
           [show](const PPCContext &in, u8 *base, size_t day) {
             const CalendarWords &w = CWords();
             const u32 u = UniverseBlock(in, base);
             if (!u)
               return;
             std::string bumped;
             const CalendarCopy before = CopyCalendar(u);
             for (u32 d = 0; d < 7; ++d)
               if (bd::mem::load<u8>(u + kWeekTable + d) == show)
                 bd::mem::store<u8>(u + kWeekTable + d, kNoShow);
             if (day < 6) {
               const u8 there = bd::mem::load<u8>(u + kWeekTable + u32(day));
               if (there != kNoShow && there != show)
                 bumped = Format(w.bumped, ShowName(u, there));
               bd::mem::store<u8>(u + kWeekTable + u32(day), u8(show));
             }
             if (TodayEmptied(in, base, u, before))
               return;
             BD_INFO("[univers] calendar: show {} on day {} (week table {:02X} {:02X} {:02X} {:02X} "
                     "{:02X} {:02X} {:02X})", show, day, bd::mem::load<u8>(u + kWeekTable),
                     bd::mem::load<u8>(u + kWeekTable + 1), bd::mem::load<u8>(u + kWeekTable + 2),
                     bd::mem::load<u8>(u + kWeekTable + 3), bd::mem::load<u8>(u + kWeekTable + 4),
                     bd::mem::load<u8>(u + kWeekTable + 5), bd::mem::load<u8>(u + kWeekTable + 6));
             Inform(in, base,
                    (day < 6 ? Format(w.done_day, ShowName(u, u32(show)), w.days[day])
                             : Format(w.done_none, ShowName(u, u32(show)))) + bumped);
           });
  });
}

// Where a PPV is (month * 4 + week), or 48.
u32 PpvSlot(u32 u, u32 ppv) {
  for (u32 i = 0; i < 48; ++i)
    if (bd::mem::load<u8>(u + kPpvTable + i) == ppv)
      return i;
  return 48;
}

std::string PpvWhen(const PPCContext &in, u8 *base, u32 u, u32 ppv) {
  const u32 slot = PpvSlot(u, ppv);
  if (slot >= 48)
    return CWords().no_show;
  return MonthName(in, base, slot / 4) + " - " + CWords().week + " " + std::to_string(slot % 4 + 1) +
         (OnSaturday(ppv) ? std::string(" - ") + CWords().days[5] : std::string());
}

// SCHEDULE's screen when a box opened from it changes the calendar (0: from EDIT CALENDAR): its cells drawn again
void RedrawSchedule(const PPCContext &in, u8 *base, u32 screen);

// A PPV to the Saturday or the Sunday of its week.
void SetPpvDay(const PPCContext &in, u8 *base, u32 ppv, bool saturday, u32 screen) {
  const u32 u = UniverseBlock(in, base);
  if (!u || PpvSlot(u, ppv) >= 48)
    return;
  if (TwoNights(ppv)) {
    const u32 day = bd::mem::load<u32>(u + kUniverseDay);
    if (day % 7 >= 5 && WeekPpv(u, day) == ppv) {
      SayTodayKept(in, base, ShowName(u, ppv));
      return;
    }
    EndTwoNights(ppv);
  }
  const CalendarCopy before = CopyCalendar(u);
  SetOnSaturday(ppv, saturday);
  if (TodayEmptied(in, base, u, before))
    return;
  BD_INFO("[univers] calendar: PPV {} on the {} of its week", ppv, saturday ? "Saturday" : "Sunday");
  RedrawSchedule(in, base, screen);
  Inform(in, base, Format(CWords().done_day, ShowName(u, ppv), PpvDayWord(ppv)) + "\n" + PpvWhen(in, base, u, ppv));
}

void MovePpv(const PPCContext &in, u8 *base, u32 ppv, u32 month, u32 screen) {
  const CalendarWords &w = CWords();
  const u32 u = UniverseBlock(in, base);
  const std::string name = ShowName(u, ppv), month_name = MonthName(in, base, month);
  std::vector<std::string> weeks;
  for (u32 k = 1; k <= 4; ++k) {
    const u8 there = bd::mem::load<u8>(u + kPpvTable + month * 4 + k - 1);
    weeks.push_back(std::string(w.week) + " " + std::to_string(k) +
                    (there != kNoShow && there != ppv ? "  (" + ShowName(u, there) + ")" : ""));
  }
  char question[256];
  std::snprintf(question, sizeof(question), w.pick_week, name.c_str(), month_name.c_str());
  Choose(in, base, question, weeks, [ppv, month, screen](const PPCContext &in, u8 *base, size_t week) {
    const CalendarWords &w = CWords();
    const u32 u = UniverseBlock(in, base);
    if (!u)
      return;
    const u32 slot = month * 4 + u32(week), old = PpvSlot(u, ppv);
    const u8 there = bd::mem::load<u8>(u + kPpvTable + slot);
    const CalendarCopy before = CopyCalendar(u);
    for (u32 i = 0; i < 48; ++i)  // the PPV leaves its date(s)
      if (bd::mem::load<u8>(u + kPpvTable + i) == ppv)
        bd::mem::store<u8>(u + kPpvTable + i, kNoShow);
    if (there != kNoShow && there != ppv && old < 48)
      bd::mem::store<u8>(u + kPpvTable + old, there);  // the one there takes its old date
    bd::mem::store<u8>(u + kPpvTable + slot, u8(ppv));
    if (TodayEmptied(in, base, u, before))
      return;
    BD_INFO("[univers] calendar: PPV {} in month {} week {} (was slot {}, {} moved)", ppv, month,
            week + 1, old, there);
    RedrawSchedule(in, base, screen);
    char text[256];
    std::snprintf(text, sizeof(text), w.done_ppv, ShowName(u, ppv).c_str(), u32(week + 1),
                  MonthName(in, base, month).c_str());
    std::string message = text;
    if (there != kNoShow && there != ppv)
      message += "\n" + ShowName(u, there) + ": " + PpvWhen(in, base, u, there);
    Inform(in, base, message);
  });
}

// ---- PPV themes (2.0, as WWE 2K14: "the same matches as the SummerSlam PPV") -- prepared, OFF until the records'
// values are read (log "show records", 2026-11-30): the PPV booker (sub_826F1F00) takes the match templates of the
// PPV's own record (+900 table, +902 group) only when +928 has bit 0x40 (sub_826CBE50), else the month's. A theme
// gives a PPV another PPV's +900 / +902 and sets that bit; the originals are kept in universe_shows.txt
// ("ppvtheme <ppv> <table> <group> <flags>") for THEME > DEFAULT. A template table or group that does not exist made
// the game crash (NXT, 2026-11-13): the values must be checked against the log first.
// Read 2026-11-30 (log "show records", test_history_2): PPV record k (10-22) has table k - 10, group 0, flags 68 (bit
// 0x40 already set: the booker always reads the record's table): a theme = another PPV's table 0-12, group 0. ON.
constexpr bool kPpvThemes = true;
const char *ThemeWord(bool default_word) {
  static const char *const kTheme[5] = {"THEME", "TH\xC3\x88ME", "THEMA", "TEMA", "TEMA"};
  static const char *const kDefault[5] = {"DEFAULT (ITS OWN MATCHES)", "PAR D\xC3\x89" "FAUT (SES PROPRES MATCHS)",
                                          "STANDARD (EIGENE MATCHES)", "PREDETERMINADO (SUS COMBATES)",
                                          "PREDEFINITO (I SUOI INCONTRI)"};
  return (default_word ? kDefault : kTheme)[CurrentLang()];
}
void ThemePpv(const PPCContext &in, u8 *base, u32 ppv, u32 source) {  // source 0xFF: back to the game's
  const u32 u = UniverseBlock(in, base);
  if (!u || ppv < 10 || ppv > 22)
    return;
  const u32 r = u + kShowRecords + ppv * kShowRecordSize;
  std::vector<std::string> keep;
  u32 t = 0, g = 0, f = 0, p = 0;
  bool have = false;
  {
    std::ifstream file(ShowsFile());
    std::string line;
    while (std::getline(file, line)) {
      if (std::sscanf(line.c_str(), "ppvtheme %u %u %u %u", &p, &t, &g, &f) == 4 && p == ppv) {
        have = true;
        continue;
      }
      keep.push_back(line);
    }
  }
  const u32 orig_t = have ? t : bd::mem::load<u16>(r + 900), orig_g = have ? g : bd::mem::load<u16>(r + 902),
            orig_f = have ? f : bd::mem::load<u8>(r + 928);
  if (source >= 10 && source <= 22) {
    const u32 s = u + kShowRecords + source * kShowRecordSize;
    bd::mem::store<u16>(r + 900, bd::mem::load<u16>(s + 900));
    bd::mem::store<u16>(r + 902, bd::mem::load<u16>(s + 902));
    bd::mem::store<u8>(r + 928, u8(bd::mem::load<u8>(r + 928) | 0x40));
    keep.push_back(fmt::format("ppvtheme {} {} {} {}", ppv, orig_t, orig_g, orig_f));
  } else {
    bd::mem::store<u16>(r + 900, u16(orig_t));
    bd::mem::store<u16>(r + 902, u16(orig_g));
    bd::mem::store<u8>(r + 928, u8(orig_f));
  }
  std::ofstream out(ShowsFile(), std::ios::trunc);
  for (const auto &l : keep)
    out << l << "\n";
  BD_INFO("[univers] PPV {} theme: {} (record +900 {} +902 {:04X} +928 {:02X})", ppv, source, bd::mem::load<u16>(r + 900),
          bd::mem::load<u16>(r + 902), bd::mem::load<u8>(r + 928));
}

void EditPpv(const PPCContext &in, u8 *base, u32 ppv, u32 screen = 0) {
  const CalendarWords &w = CWords();
  const u32 u = UniverseBlock(in, base);
  std::vector<std::string> what_lines = {w.move, w.host, w.remove};
  if (kPpvThemes)
    what_lines.push_back(ThemeWord(false));
  if (SaturdayPpvsOn() && PpvSlot(u, ppv) < 48)
    what_lines.push_back(MoveDayWord(!OnSaturday(ppv)));
  const size_t count_line = what_lines.size();
  what_lines.push_back(std::string(PpvCountWord(false)) +
                       (PpvMatches(ppv) ? ":  " + std::to_string(PpvMatches(ppv)) : std::string()));
  Choose(in, base, Format(w.what, ShowName(u, ppv), PpvWhen(in, base, u, ppv)),
         what_lines, [ppv, screen, count_line](const PPCContext &in, u8 *base, size_t what) {
           if (what == count_line) {
             if (const u32 u = UniverseBlock(in, base))
               ChoosePpvCount(in, base, ppv, ShowName(u, ppv));
             return;
           }
           if (what == (kPpvThemes ? 4 : 3)) {  // the other day of its week
             SetPpvDay(in, base, ppv, !OnSaturday(ppv), screen);
             return;
           }
           if (what == 3) {  // THEME: another PPV's matches, or the game's
             const u32 u = UniverseBlock(in, base);
             std::vector<std::string> sources = {ThemeWord(true)};
             for (u32 k = 10; k < 23; ++k)
               sources.push_back(ShowName(u, k));
             Choose(in, base, ShowName(u, ppv), sources, [ppv](const PPCContext &in, u8 *base, size_t s) {
               ThemePpv(in, base, ppv, s == 0 ? 0xFF : u32(9 + s));
               const u32 uu = UniverseBlock(in, base);
               Inform(in, base, ShowName(uu, ppv) + "  -  " + ThemeWord(false) + ":  " +
                                    (s == 0 ? std::string(ThemeWord(true)) : ShowName(uu, u32(9 + s))));
             });
             return;
           }
           const CalendarWords &w = CWords();
           const u32 u = UniverseBlock(in, base);
           if (!u)
             return;
           const u32 record = u + kShowRecords + ppv * kShowRecordSize;
           if (what == 0) {
             std::vector<std::string> months;
             for (u32 m = 0; m < 12; ++m)
               months.push_back(MonthName(in, base, m));
             Choose(in, base, Format(w.pick_month, ShowName(u, ppv)), months,
                    [ppv, screen](const PPCContext &in, u8 *base, size_t month) {
                      MovePpv(in, base, ppv, u32(month), screen);
                    });
           } else if (what == 1) {
             std::vector<std::string> hosts = {w.raw, w.smackdown, w.both};
             std::vector<u32> brands;  // (brands of their own, with a show)
             const u32 mask = OwnBrandsMask(u);
             for (const u32 b : kOwnBrands)
               if (mask >> b & 1)
                 brands.push_back(b), hosts.push_back(BrandName(u, b));
             if (!brands.empty()) {  // (the last line: everybody)
               std::string all = std::string(w.raw) + " + " + w.smackdown;
               for (const u32 b : brands)
                 all += " + " + BrandName(u, b);
               hosts.push_back(all);
             }
             Choose(in, base, ShowName(u, ppv), hosts,
                    [ppv, brands, hosts](const PPCContext &in, u8 *base, size_t host) {
                      const CalendarWords &w = CWords();
                      const u32 u = UniverseBlock(in, base);
                      if (!u || host >= hosts.size())
                        return;
                      const u32 record = u + kShowRecords + ppv * kShowRecordSize;
                      const bool all = host == 3 + brands.size();  // (only offered with brands of their own)
                      for (const u32 b : kOwnBrands)
                        bd::mem::store<u8>(record + 929 + b, all || (host >= 3 && brands[host - 3] == b));
                      bd::mem::store<u8>(record + 929, host == 0 || host == 2 || all);  // RAW
                      bd::mem::store<u8>(record + 930, host == 1 || host == 2 || all);  // SmackDown
                      BD_INFO("[univers] calendar: PPV {} hosted by {}", ppv, host);
                      Inform(in, base,
                             Format(w.done_host, ShowName(u, ppv), hosts[host].c_str()));
                    });
           } else {
             const CalendarCopy before = CopyCalendar(u);
             for (u32 i = 0; i < 48; ++i)
               if (bd::mem::load<u8>(u + kPpvTable + i) == ppv)
                 bd::mem::store<u8>(u + kPpvTable + i, kNoShow);
             if (TodayEmptied(in, base, u, before))
               return;
             BD_INFO("[univers] calendar: PPV {} removed", ppv);
             RedrawSchedule(in, base, screen);
             Inform(in, base, Format(w.done_ppv_none, ShowName(u, ppv)));
           }
           (void)record;
         });
}

void PickPpv(const PPCContext &in, u8 *base) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  std::vector<std::string> ppvs;
  for (u32 k = 10; k < 23; ++k)
    ppvs.push_back(ShowName(u, k));
  Choose(in, base, CWords().pick_ppv, ppvs, [](const PPCContext &in, u8 *base, size_t k) {
    EditPpv(in, base, 10 + u32(k));
  });
}

// ---- EDIT CALENDAR > CREATE A SHOW / DELETE A SHOW (2.0) ----
struct CreateWords {
  const char *create, *remove, *pick_name, *pick_base, *pick_day, *raw, *smackdown, *both, *done, *full, *pick_delete,
      *deleted, *none;
};
const CreateWords &CrWords() {
  static const CreateWords kWords[5] = {
      {"CREATE A SHOW", "DELETE A SHOW", "New show: its name?", "%s: whose Superstars?", "%s: which day?", "RAW'S",
       "SMACKDOWN'S", "RAW'S AND SMACKDOWN'S",
       "%s is created and airs on %s.\nIts cards use %s Superstars and titles, as that show does.",
       "No room for another show (6 created at most).", "Which created show to delete?",
       "%s is deleted (its show slot is free again).", "No created show to delete."},
      {"CR\xC3\x89" "ER UN SHOW", "SUPPRIMER UN SHOW", "Nouveau show : son nom ?", "%s : quels catcheurs ?",
       "%s : quel jour ?", "CEUX DE RAW", "CEUX DE SMACKDOWN", "CEUX DE RAW ET SMACKDOWN",
       "%s est cr\xC3\xA9\xC3\xA9 et passe le %s.\nSes cartes prennent %s (catcheurs et titres), comme ce show.",
       "Plus de place pour un autre show (6 cr\xC3\xA9\xC3\xA9s au plus).", "Quel show cr\xC3\xA9\xC3\xA9 supprimer ?",
       "%s est supprim\xC3\xA9 (sa place est de nouveau libre).", "Aucun show cr\xC3\xA9\xC3\xA9 \xC3\xA0 supprimer."},
      {"SHOW ERSTELLEN", "SHOW L\xC3\x96SCHEN", "Neue Show: ihr Name?", "%s: welche Superstars?", "%s: welcher Tag?",
       "DIE VON RAW", "DIE VON SMACKDOWN", "DIE VON RAW UND SMACKDOWN",
       "%s ist erstellt und l\xC3\xA4uft am %s.\nIhre Matchkarten nehmen %s (Superstars und Titel), wie diese Show.",
       "Kein Platz f\xC3\xBCr eine weitere Show (h\xC3\xB6" "chstens 6 erstellt).", "Welche erstellte Show l\xC3\xB6schen?",
       "%s ist gel\xC3\xB6scht (ihr Platz ist wieder frei).", "Keine erstellte Show zum L\xC3\xB6schen."},
      {"CREAR UN SHOW", "BORRAR UN SHOW", "Nuevo show: \xC2\xBF" "su nombre?", "%s: \xC2\xBF" "qu\xC3\xA9 Superstars?",
       "%s: \xC2\xBF" "qu\xC3\xA9 d\xC3\xAD" "a?", "LOS DE RAW", "LOS DE SMACKDOWN", "LOS DE RAW Y SMACKDOWN",
       "%s est\xC3\xA1 creado y se emite el %s.\nSus carteleras usan %s (Superstars y t\xC3\xADtulos), como ese show.",
       "No hay sitio para otro show (6 creados como m\xC3\xA1ximo).", "\xC2\xBF" "Qu\xC3\xA9 show creado borrar?",
       "%s est\xC3\xA1 borrado (su sitio vuelve a estar libre).", "Ning\xC3\xBAn show creado que borrar."},
      {"CREA UNO SHOW", "ELIMINA UNO SHOW", "Nuovo show: il suo nome?", "%s: quali Superstar?", "%s: quale giorno?",
       "QUELLE DI RAW", "QUELLE DI SMACKDOWN", "QUELLE DI RAW E SMACKDOWN",
       "%s \xC3\xA8 creato e va in onda il %s.\nLe sue card usano %s (Superstar e titoli), come quello show.",
       "Non c'\xC3\xA8 posto per un altro show (6 creati al massimo).", "Quale show creato eliminare?",
       "%s \xC3\xA8 eliminato (il suo posto \xC3\xA8 di nuovo libero).", "Nessuno show creato da eliminare."}};
  return kWords[CurrentLang()];
}
// (2.0, a show of a brand of its own)
struct BrandWords {
  const char *row, *row_few, *done, *few, *release, *keep, *to, *released;
};
const BrandWords &BrWords() {
  static const BrandWords kWords[5] = {
      {"%s ONLY (%u)", "%s ONLY (%u, 8 NEEDED)",
       "%s is created and airs on %s.\nOnly %s's members wrestle on it, without titles.",
       "\nThe brand needs 8 members (EDIT BRAND): until then, its cards are RAW's.",
       "%s is deleted.\n%u Superstars are still in %s: where do they go?", "THEY STAY IN IT", "TO %s",
       "%u Superstars moved to %s."},
      {"%s SEULEMENT (%u)", "%s SEULEMENT (%u, IL EN FAUT 8)",
       "%s est cr\xC3\xA9\xC3\xA9 et passe le %s.\nSeuls les membres de %s y combattent, sans titre en jeu.",
       "\nLa marque a besoin de 8 membres (MODIFIER MARQUE) : d'ici l\xC3\xA0, ses cartes sont celles de RAW.",
       "%s est supprim\xC3\xA9.\n%u catcheurs sont encore dans %s : o\xC3\xB9 vont-ils ?", "ILS Y RESTENT",
       "VERS %s", "%u catcheurs sont pass\xC3\xA9s \xC3\xA0 %s."},
      {"NUR %s (%u)", "NUR %s (%u, 8 N\xC3\x96TIG)",
       "%s ist erstellt und l\xC3\xA4uft am %s.\nNur die Mitglieder von %s treten dort an, ohne Titel.",
       "\nDie Marke braucht 8 Mitglieder: bis dahin sind ihre Matchkarten die von RAW.",
       "%s ist gel\xC3\xB6scht.\n%u Superstars sind noch bei %s: wohin mit ihnen?", "SIE BLEIBEN DORT", "ZU %s",
       "%u Superstars sind jetzt bei %s."},
      {"SOLO %s (%u)", "SOLO %s (%u, HACEN FALTA 8)",
       "%s est\xC3\xA1 creado y se emite el %s.\nSolo luchan los miembros de %s, sin t\xC3\xADtulos.",
       "\nLa marca necesita 8 miembros: hasta entonces, sus carteleras son las de RAW.",
       "%s est\xC3\xA1 borrado.\n%u Superstars siguen en %s: \xC2\xBF" "ad\xC3\xB3nde van?", "SE QUEDAN", "A %s",
       "%u Superstars han pasado a %s."},
      {"SOLO %s (%u)", "SOLO %s (%u, NE SERVONO 8)",
       "%s \xC3\xA8 creato e va in onda il %s.\nVi lottano solo i membri di %s, senza titoli.",
       "\nIl marchio ha bisogno di 8 membri: fino ad allora le sue card sono quelle di RAW.",
       "%s \xC3\xA8 eliminato.\n%u Superstar sono ancora in %s: dove vanno?", "RESTANO L\xC3\x8C", "A %s",
       "%u Superstar sono passate a %s."}};
  return kWords[CurrentLang()];
}
// The names offered for a created show (the game's font: capitals; one of them per show)
constexpr const char *kCreatedShowNames[] = {"ECW", "WCW NITRO", "MAIN EVENT", "HEAT", "VELOCITY",
                                             "SATURDAY NIGHT'S MAIN EVENT", "THUNDER", "SUPERSTARS EXTRA"};

void PutShow(u32 u, u32 show, u32 weekday);  // (below: a show on a weekday, 6 = off the calendar)

// a Mod Maker show (type=show; "show mods" below, with the added arenas)
struct ShowMod {
  std::string id, name, arena_mod;
  u32 base_show = 0, arena = 0xFFFF, day = 6;  // (its suggestions; 0xFFFF / 6: none)
};
std::vector<ShowMod> ShowMods();                            // the installed ones (none with the setting off)
void ShowModMade(u32 record, u32 show, const ShowMod *mod);  // show made: its mod's arena and pictures, or none (null)
void ShowModGone(u32 show);                                 // show deleted: its added arena and its mod forgotten
void EcwLook(u32 u);                                        // the created shows named ECW: ECW's logo, picture, arena

void CreateShowOn(const PPCContext &in, u8 *base, const std::string &name, u32 base_show, u32 day,
                  u32 brand = kNoBrand, const ShowMod *mod = nullptr) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  u32 k = kFirstCreatedShow;
  while (k <= kLastCreatedShow && bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 927) != 0xFF)
    ++k;
  if (k > kLastCreatedShow) {
    Inform(in, base, CrWords().full);
    return;
  }
  // (a show of its own brand: the save copied first, as before RESET UNIVERSE; no copy, no show)
  if (brand != kNoBrand && !BackupSave("Before a show of its own brand")) {
    BD_WARN("[univers] third brand: no copy of the save, '{}' not created", name);
    return;
  }
  const u32 from = u + kShowRecords + base_show * kShowRecordSize, to = u + kShowRecords + k * kShowRecordSize;
  std::memcpy(bd::mem::at<u8>(to), bd::mem::at<u8>(from), kShowRecordSize);
  bd::mem::store<u8>(to + 927, u8(k));
  std::memset(bd::mem::at<char>(to + 832), 0, 32);
  std::memcpy(bd::mem::at<char>(to + 832), name.data(), std::min<size_t>(name.size(), 31));
  if (REXCVAR_GET(wwe12_universe_third_brand))
    for (const u32 b : kOwnBrands)  // (its own brand only, not one its base show was given in EDIT SHOW)
      bd::mem::store<u8>(to + 929 + b, u8(b == brand));
  ShowModMade(to, k, mod);
  if (!mod)
    EcwLook(u);
  PutShow(u, k, day);
  BD_INFO("[univers] calendar: show {} created, '{}' (a copy of show {}), on weekday {}", k, name, base_show, day);
  const CreateWords &c = CrWords();
  char text[512];
  if (brand != kNoBrand) {
    const size_t members = BrandCount(in, base, u, brand);
    BD_INFO("[univers] third brand: show {} '{}' is brand {}'s ({}, {} members)", k, name, brand, BrandName(u, brand),
            members);
    std::snprintf(text, sizeof text, BrWords().done, name.c_str(), CWords().days[day], BrandName(u, brand).c_str());
    Inform(in, base, std::string(text) + (members < kBrandNightMembers ? BrWords().few : ""));
    return;
  }
  std::snprintf(text, sizeof text, c.done, name.c_str(), CWords().days[day],
                base_show == 2 ? c.both : base_show == 1 ? c.smackdown : c.raw);
  Inform(in, base, text);
}

void CreateShow(const PPCContext &in, u8 *base) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  bool room = false;
  for (u32 k = kFirstCreatedShow; k <= kLastCreatedShow; ++k)
    room = room || bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 927) == 0xFF;
  if (!room) {
    Inform(in, base, CrWords().full);
    return;
  }
  std::vector<std::string> names;  // (the names no show has yet, the show mods' first)
  std::vector<ShowMod> mods;       // (mods[i] is line i)
  const auto taken = [u](const std::string &n) {
    for (u32 k = 0; k < 10; ++k)
      if (ShowName(u, k) == n)
        return true;
    return false;
  };
  for (const ShowMod &m : ShowMods())
    if (!taken(m.name) && std::find(names.begin(), names.end(), m.name) == names.end()) {
      names.push_back(m.name);
      mods.push_back(m);
    }
  for (const char *n : kCreatedShowNames)
    if (!taken(n) && std::find(names.begin(), names.end(), n) == names.end())
      names.push_back(n);
  if (names.empty())
    names.push_back("SHOW " + std::to_string(std::rand() % 90 + 10));
  std::vector<std::string> lines = names;
  for (size_t i = 0; i < mods.size(); ++i)
    lines[i] += " (MOD)";
  Choose(in, base, CrWords().pick_name, lines, [names, mods](const PPCContext &in, u8 *base, size_t n) {
    if (n >= names.size())
      return;
    const std::string name = names[n];
    const bool is_mod = n < mods.size();
    const ShowMod mod = is_mod ? mods[n] : ShowMod{};
    const CreateWords &c = CrWords();
    std::vector<std::string> whose = {c.raw, c.smackdown, c.both};
    std::vector<u32> bases = {0, 1, 2};  // (the first three lines: a mod's own first)
    std::rotate(whose.begin(), whose.begin() + mod.base_show, whose.begin() + mod.base_show + 1);
    std::rotate(bases.begin(), bases.begin() + mod.base_show, bases.begin() + mod.base_show + 1);
    std::vector<u32> brands;  // (the lines after these three: a brand of its own)
    const u32 u = UniverseBlock(in, base);
    if (u && REXCVAR_GET(wwe12_universe_third_brand))
      for (const u32 b : kOwnBrands) {
        const u32 members = u32(BrandCount(in, base, u, b));
        if (!members && !(bd::mem::load<u8>(u + kBrandTable + b * kBrandSize + 50) & 0x80))
          continue;  // (an empty place of EDIT BRAND)
        char line[96];
        std::snprintf(line, sizeof line, members < kBrandNightMembers ? BrWords().row_few : BrWords().row,
                      BrandName(u, b).c_str(), members);
        whose.push_back(line);
        brands.push_back(b);
      }
    Choose(in, base, Format(c.pick_base, name), whose,
           [name, brands, bases, is_mod, mod](const PPCContext &in, u8 *base, size_t b) {
             if (b >= 3 + brands.size())
               return;
             const u32 brand = b < 3 ? kNoBrand : brands[b - 3];
             const u32 base_show = b < 3 ? bases[b] : 0;  // (a brand's show: booked by RAW's booker, then re-cast)
             std::vector<u32> order = {0, 1, 2, 3, 4, 5};  // (the days, a mod's own first)
             if (mod.day < 6)
               std::rotate(order.begin(), order.begin() + mod.day, order.begin() + mod.day + 1);
             std::vector<std::string> days;
             for (const u32 d : order)
               days.push_back(CWords().days[d]);
             Choose(in, base, Format(CrWords().pick_day, name), days,
                    [name, base_show, brand, order, is_mod, mod](const PPCContext &in, u8 *base, size_t day) {
                      if (day < 6)
                        CreateShowOn(in, base, name, base_show, order[day], brand, is_mod ? &mod : nullptr);
                    });
           });
  });
}

void DeleteShow(const PPCContext &in, u8 *base) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  std::vector<u32> created;
  std::vector<std::string> names;
  for (u32 k = kFirstCreatedShow; k <= kLastCreatedShow; ++k)
    if (CreatedShow(u, k)) {
      created.push_back(k);
      names.push_back(ShowName(u, k));
    }
  if (created.empty()) {
    Inform(in, base, CrWords().none);
    return;
  }
  Choose(in, base, CrWords().pick_delete, names, [created](const PPCContext &in, u8 *base, size_t i) {
    const u32 u = UniverseBlock(in, base);
    if (!u || i >= created.size())
      return;
    const u32 k = created[i];
    const std::string name = ShowName(u, k);
    if (TodayShow(u) == k) {
      SayTodayKept(in, base, name);
      return;
    }
    const u32 brand = OwnBrand(u, k);
    PutShow(u, k, 6);  // (off the calendar first)
    const u32 r = u + kShowRecords + k * kShowRecordSize;
    // back to an empty slot as the game made it: no name, no show number, no brand, no flags
    std::memset(bd::mem::at<char>(r + 832), 0, 32);
    bd::mem::store<u8>(r + 927, 0xFF);
    bd::mem::store<u8>(r + 928, 0);
    for (u32 b = 0; b < 13; ++b)
      bd::mem::store<u8>(r + 929 + b, 0);
    ShowModGone(k);
    BD_INFO("[univers] calendar: created show {} '{}' deleted", k, name);
    // (a brand's last show: its members would wrestle nowhere - Kaiko's "release" to RAW or SmackDown, if asked)
    bool other_show = false;
    for (u32 j = kFirstCreatedShow; j <= kLastCreatedShow; ++j)
      other_show = other_show || (brand != kNoBrand && OwnBrand(u, j) == brand);
    const u32 members = brand != kNoBrand && !other_show ? u32(BrandCount(in, base, u, brand)) : 0;
    if (members) {
      char ask[512];
      std::snprintf(ask, sizeof ask, BrWords().release, name.c_str(), members, BrandName(u, brand).c_str());
      Choose(in, base, ask,
             {BrWords().keep, Format(BrWords().to, BrandName(u, 0)), Format(BrWords().to, BrandName(u, 1))},
             [brand](const PPCContext &in, u8 *base, size_t where) {
               const u32 u = UniverseBlock(in, base);
               if (!u || where < 1 || where > 2)
                 return;
               if (!BackupSave("Before a brand's members are released")) {
                 BD_WARN("[univers] third brand: no copy of the save, members left as they are");
                 return;
               }
               std::vector<u32> all, women;
               BrandMembers(in, base, u, brand, false, all, women);
               all.insert(all.end(), women.begin(), women.end());
               for (const u32 id : all)
                 Call(in, base, __imp__sub_826D3DC0, id, u32(where - 1));
               BD_INFO("[univers] third brand: {} members of brand {} released to brand {}", all.size(), brand,
                       where - 1);
               char text[256];
               std::snprintf(text, sizeof text, BrWords().released, u32(all.size()),
                             BrandName(u, u32(where - 1)).c_str());
               Inform(in, base, text);
             });
      return;
    }
    Inform(in, base, Format(CrWords().deleted, name));
  });
}

void EditCalendar(const PPCContext &in, u8 *base) {
  const CalendarWords &w = CWords();
  const CreateWords &c = CrWords();
  std::vector<std::string> lines = {w.weekly, w.ppvs, c.create, c.remove};
  if (REXCVAR_GET(wwe12_universe_title_setup))
    lines.push_back(TagTitlesMenuName());
  Choose(in, base, w.calendar, lines, [](const PPCContext &in, u8 *base, size_t i) {
    if (i == 0)
      PickWeeklyShow(in, base);
    else if (i == 1)
      PickPpv(in, base);
    else if (i == 2)
      CreateShow(in, base);
    else if (i == 3)
      DeleteShow(in, base);
    else if (i == 4)
      TagTitlesMenu(in, base);
  });
}

// ---- matches per show (as WWE 2K14's show setting MATCHES) ---------------------------------------
//
// Each kind of show has a booker class (sub_826EB218 picks it from the current show): its virtual
// slot 3 is the number of matches of the card, read when the card is booked (sub_826EB510, a job of
// its own thread) and when it is written (sub_826C8120): RAW / SmackDown sub_826F19E0 (4, vtables
// 0x8203EB08 / 0x8203EB1C), Superstars sub_82E05C90 (3, a "return 3" shared with other classes,
// vtable 0x8203EB30), PPVs sub_826F1EF8 (6). A card has 8 records at most; the match templates of a
// show give 6 at most (the last match is the title / main event one). Our setting replaces the
// number (universe_shows.txt: "matches <0 RAW / 1 SmackDown / 2 Superstars / 10 PPVs> <n>").

constexpr u32 kBookerRaw = 0x8203EB08, kBookerSmackDown = 0x8203EB1C, kBookerSuperstars = 0x8203EB30;
std::atomic<u32> g_matches[5] = {0, 0, 0, 0, 0};  // RAW, SmackDown, Superstars, PPVs, NXT (0: the game's)
std::atomic<u32> g_ppv_nights{0};  // bit k: PPV k, bit 0: ALL PPVs, on two nights when it has more than 8 ("ppvnights <k> 2")
constexpr u32 kMostPpvMatches = 14;
std::atomic<u32> g_ppv_matches[13] = {};  // a PPV's own number, 10-22 ("ppvmatches <ppv> <n>"; 0: ALL PPVs')
constexpr u32 kNxtSlot = 4;
u32 MatchSlot(u32 key) { return key >= 10 ? 3 : key == 3 ? kNxtSlot : std::min<u32>(key, 2); }
std::atomic<bool> g_matches_loaded{false};

std::filesystem::path ShowsFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "universe_shows.txt";
}

void LoadMatchCounts() {
  if (g_matches_loaded.exchange(true))
    return;
  std::ifstream f(ShowsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 key = 0, n = 0;
    if (std::sscanf(line.c_str(), "matches %u %u", &key, &n) == 2 && n <= (key >= 10 ? kMostPpvMatches : 8u))
      g_matches[MatchSlot(key)] = n;
    else if (std::sscanf(line.c_str(), "ppvmatches %u %u", &key, &n) == 2 && key >= 10 && key <= 22 && n <= kMostPpvMatches)
      g_ppv_matches[key - 10] = n;
    else if (std::sscanf(line.c_str(), "ppvnights %u %u", &key, &n) == 2 && (key == 0 || (key >= 10 && key <= 22)) && n == 2)
      g_ppv_nights |= 1u << key;
  }
}

void SaveMatchCounts() {
  const std::filesystem::path file = ShowsFile();
  if (file.empty())
    return;
  std::vector<std::string> others;  // (other lines kept: the PPV themes' "ppvtheme ...")
  {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line))
      if (line.rfind("matches ", 0) != 0 && line.rfind("ppvmatches ", 0) != 0 && line.rfind("ppvnights ", 0) != 0 &&
          !line.empty())
        others.push_back(line);
  }
  std::ofstream f(file);
  for (const auto &l : others)
    f << l << '\n';
  const u32 keys[5] = {0, 1, 2, 10, 3};
  for (u32 i = 0; i < 5; ++i)
    if (g_matches[i])
      f << "matches " << keys[i] << ' ' << g_matches[i] << '\n';
  for (u32 i = 0; i < 13; ++i)
    if (g_ppv_matches[i])
      f << "ppvmatches " << 10 + i << ' ' << g_ppv_matches[i] << '\n';
  for (u32 k = 0; k <= 22; ++k)
    if (g_ppv_nights >> k & 1)
      f << "ppvnights " << k << " 2\n";
}
bool TwoNights(u32 ppv) {
  if (ppv < 10 || ppv > 22 || !SaturdayPpvsOn())
    return false;
  LoadMatchCounts();
  const u32 own = g_ppv_matches[ppv - 10];
  return (own ? own : g_matches[3].load()) > 8 && (g_ppv_nights >> (own ? ppv : 0) & 1);
}
void EndTwoNights(u32 ppv) {  // (one evening again; with ALL PPVs' number, the PPV keeps it as its own)
  if (!TwoNights(ppv))
    return;
  if (!g_ppv_matches[ppv - 10])
    g_ppv_matches[ppv - 10] = g_matches[3].load();
  g_ppv_nights &= ~(1u << ppv);
  SaveMatchCounts();
}
// A PPV's number of matches chosen (ppv 0: ALL PPVs'). More than 8: on one evening, or on two?
void SetPpvCount(const PPCContext &in, u8 *base, u32 ppv, const std::string &name, u32 n, bool two) {
  const u32 u = UniverseBlock(in, base), day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  std::atomic<u32> &count = ppv ? g_ppv_matches[ppv - 10] : g_matches[3];
  const u32 old_count = count, old_nights = g_ppv_nights, week = u ? WeekPpv(u, day) : u32(kNoShow);
  const bool was_two = TwoNights(week);
  count = n;
  g_ppv_nights = two ? old_nights | 1u << ppv : old_nights & ~(1u << ppv);
  if (u && day % 7 >= 5 && TwoNights(week) != was_two) {  // (its weekend is on: the calendar stays as it is)
    count = old_count, g_ppv_nights = old_nights;
    SayTodayKept(in, base, ShowName(u, week));
    return;
  }
  SaveMatchCounts();
  if (n > 8)
    MakeOpening(in, base);  // (today's PPV, its card made and nothing played yet: longer at once)
  BD_INFO("[univers] matches per show: PPV {} -> {}{}", ppv, n, two ? " on two nights" : "");
  static const char *const kNights[5] = {"SATURDAY + SUNDAY", "SAMEDI + DIMANCHE", "SAMSTAG + SONNTAG",
                                         "S\xC3\x81" "BADO + DOMINGO", "SABATO + DOMENICA"};
  std::string now = n ? std::to_string(n) : std::string(CWords().default_count);
  if (!n && ppv && g_matches[3])
    now = std::string(CWords().all_ppvs) + " (" + std::to_string(g_matches[3]) + ")";
  if (two)
    now += std::string("  -  ") + kNights[CurrentLang()];
  Inform(in, base, Format(CWords().done_matches, name, now));
}
void PpvCountChosen(const PPCContext &in, u8 *base, u32 ppv, const std::string &name, u32 n) {
  if (n <= 8 || !SaturdayPpvsOn()) {
    SetPpvCount(in, base, ppv, name, n, false);
    return;
  }
  static const char *const kText[5][3] = {
      {"%s: %s matches", "THE SAME EVENING, IN TWO PARTS", "TWO NIGHTS: SATURDAY + SUNDAY"},
      {"%s : %s matchs", "LE M\xC3\x8AME SOIR, EN DEUX PARTIES", "DEUX SOIRS : SAMEDI + DIMANCHE"},
      {"%s: %s Matches", "AM SELBEN ABEND, IN ZWEI TEILEN", "ZWEI ABENDE: SAMSTAG + SONNTAG"},
      {"%s: %s combates", "LA MISMA NOCHE, EN DOS PARTES", "DOS NOCHES: S\xC3\x81" "BADO + DOMINGO"},
      {"%s: %s incontri", "LA STESSA SERA, IN DUE PARTI", "DUE SERATE: SABATO + DOMENICA"}};
  const char *const *t = kText[CurrentLang()];
  Choose(in, base, Format(t[0], name, std::to_string(n)), {t[1], t[2]},
         [ppv, name, n](const PPCContext &in, u8 *base, size_t two) { SetPpvCount(in, base, ppv, name, n, two == 1); });
}

u32 PpvMatches(u32 ppv) {
  LoadMatchCounts();
  return ppv >= 10 && ppv <= 22 ? g_ppv_matches[ppv - 10].load() : 0;
}
const char *PpvCountWord(bool one_ppv) {
  static const char *const kNumber[5] = {"NUMBER OF MATCHES", "NOMBRE DE MATCHS", "ANZAHL DER MATCHES",
                                         "N\xC3\x9AMERO DE COMBATES", "NUMERO DI INCONTRI"};
  static const char *const kOne[5] = {"ONE PPV...", "UN SEUL PPV...", "EIN EINZELNER PPV...", "UN SOLO PPV...",
                                      "UN SOLO PPV..."};
  return (one_ppv ? kOne : kNumber)[CurrentLang()];
}
// One PPV's number of matches (1-14, the whole card; the first line: as ALL PPVs, else the game's).
void ChoosePpvCount(const PPCContext &in, u8 *base, u32 ppv, const std::string &name) {
  if (ppv < 10 || ppv > 22)
    return;
  const CalendarWords &w = CWords();
  const auto now = [](u32 n) {
    return n              ? std::to_string(n)
           : g_matches[3] ? std::string(CWords().all_ppvs) + " (" + std::to_string(g_matches[3]) + ")"
                          : std::string(CWords().default_count);
  };
  std::vector<std::string> counts;
  LoadMatchCounts();
  for (u32 n = 0; n <= kMostPpvMatches; ++n)
    counts.push_back(now(n));
  Choose(in, base, Format(w.pick_count, name, now(g_ppv_matches[ppv - 10])), counts,
         [name, ppv](const PPCContext &in, u8 *base, size_t pick) { PpvCountChosen(in, base, ppv, name, u32(pick)); });
}

// The number of matches of one kind of show (0 RAW, 1 SmackDown, 2 Superstars, 3 the PPVs, 4 NXT).
void ChooseMatchCount(const PPCContext &in, u8 *base, u32 which, const std::string &name,
                      std::function<void(const PPCContext &, u8 *)> after = {}) {
  const CalendarWords &w = CWords();
  LoadMatchCounts();
  static const u32 kDefault[5] = {4, 4, 3, 6, 4};
  const auto now = [which](u32 n) {
    return n            ? std::to_string(n)
           : which == 3 ? std::string(CWords().default_count)  // (6, and the titles added to it)
                        : std::string(CWords().default_count) + " " + std::to_string(kDefault[which]);
  };
  std::vector<std::string> counts = {which == 3 ? std::string(w.default_count)
                                                : std::string(w.default_count) + " (" + std::to_string(kDefault[which]) + ")"};
  for (u32 n = 1; n <= (which == 3 ? kMostPpvMatches : 6u); ++n)  // (a PPV's: the whole card)
    counts.push_back(std::to_string(n));
  Choose(in, base, Format(w.pick_count, name, now(g_matches[which])), counts,
         [name, which, now, after](const PPCContext &in, u8 *base, size_t pick) {
           if (which == 3) {
             PpvCountChosen(in, base, 0, name, u32(pick));
             return;
           }
           g_matches[which] = u32(pick);  // 0: the game's
           SaveMatchCounts();
           BD_INFO("[univers] matches per show: {} -> {}", which, pick);
           if (after)
             after(in, base);
           Inform(in, base, Format(CWords().done_matches, name, now(u32(pick))));
         });
}

void EditMatches(const PPCContext &in, u8 *base) {
  const CalendarWords &w = CWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  LoadMatchCounts();
  std::vector<std::string> shows = {ShowName(u, 0), ShowName(u, 1), ShowName(u, 2), w.all_ppvs};
  if (NxtOn())
    shows.push_back(ShowName(u, 3));
  shows.push_back(PpvCountWord(true));
  Choose(in, base, w.matches, shows, [shows](const PPCContext &in, u8 *base, size_t which) {
    if (which + 1 == shows.size()) {
      const u32 u = UniverseBlock(in, base);
      if (!u)
        return;
      std::vector<std::string> ppvs;
      for (u32 k = 10; k < 23; ++k)
        ppvs.push_back(ShowName(u, k) + (PpvMatches(k) ? ":  " + std::to_string(PpvMatches(k)) : std::string()));
      Choose(in, base, CWords().pick_ppv, ppvs, [](const PPCContext &in, u8 *base, size_t k) {
        if (const u32 u = UniverseBlock(in, base))
          ChoosePpvCount(in, base, 10 + u32(k), ShowName(u, 10 + u32(k)));
      });
      return;
    }
    ChooseMatchCount(in, base, u32(which), shows[which]);
  });
}

// ---- SCHEDULE: a day's cell edited from the calendar (as WWE 2K14's PLANNING) ---------------------
//
// SCHEDULE's screen S (vtable 0x82023988; its owner S-28): S+284 the cursor's day, S+29680 the view
// (Universe view: +4 = U); sub_8255C408(S-28) draws the 28 cells again. Y (unused there) opens our
// box for that day: a weekday (day % 7 < 6, Monday first) shows its weekly show (U + 0xDE00 + weekday):
// empty -> put RAW / SMACKDOWN / SUPERSTARS there (moved from its old day); a show -> MOVE (another
// day), MATCHES, REMOVE. A Sunday is a PPV date (U + 0xDDD0 + month * 4 + week, week = day / 7 % 4,
// month = sub_826D2890(day)): empty -> put a PPV there (moved from its old date, swapped with none);
// a PPV -> MOVE, HOST SHOW, REMOVE.

constexpr u32 kScheduleVtbl = 0x82023988;
REX_EXTERN(__imp__sub_8255C408);  // SCHEDULE: draw the cells (S - 28)
REX_EXTERN(__imp__sub_826D2890);  // a day's month

void RedrawSchedule(const PPCContext &in, u8 *base, u32 screen) {
  if (bd::mem::try_load<u32>(screen) == kScheduleVtbl)
    Call(in, base, __imp__sub_8255C408, screen - 28);
}

void PutShow(u32 u, u32 show, u32 weekday) {  // weekday 6: off the calendar
  for (u32 d = 0; d < 7; ++d)
    if (bd::mem::load<u8>(u + kWeekTable + d) == show)
      bd::mem::store<u8>(u + kWeekTable + d, kNoShow);
  if (weekday < 6)
    bd::mem::store<u8>(u + kWeekTable + weekday, u8(show));
}

struct ScheduleWords {
  const char *put, *move, *remove, *matches, *nothing;
};
const ScheduleWords &SWords() {
  static const ScheduleWords kWords[5] = {
      {"PUT A SHOW HERE", "MOVE", "REMOVE", "MATCHES", "Nothing on this day."},
      {"METTRE UN SHOW ICI", "D\xC3\x89PLACER", "RETIRER", "MATCHS", "Rien ce jour-l\xC3\xA0."},
      {"SHOW HIERHER", "VERSCHIEBEN", "ENTFERNEN", "MATCHES", "Nichts an diesem Tag."},
      {"PONER UN SHOW AQU\xC3\x8D", "MOVER", "QUITAR", "COMBATES", "Nada este d\xC3\xAD" "a."},
      {"METTI UNO SHOW QUI", "SPOSTA", "TOGLI", "INCONTRI", "Niente in questo giorno."}};
  return kWords[CurrentLang()];
}

// SCHEDULE's Y on a Saturday: the line that puts a PPV there - the week's one (on its Sunday until now), or one to choose.
std::string SaturdayLine(u32 u, u32 day) {
  static const char *const kPut[5] = {"PUT A PPV HERE", "METTRE UN PPV ICI", "PPV HIERHER", "PONER UN PPV AQU\xC3\x8D",
                                      "METTI UN PPV QUI"};
  const u32 ppv = WeekPpv(u, day);
  return ppv == kNoShow ? std::string(kPut[CurrentLang()]) : ShowName(u, ppv) + ": " + MoveDayWord(true);
}
// A PPV into an empty week, on its Saturday or its Sunday (from its old date, if any).
void PutPpv(const PPCContext &in, u8 *base, u32 screen, u32 day, bool saturday) {
  const CalendarWords &w = CWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const u32 month = (day / 28) % 12, week = (day / 7) % 4, slot = month * 4 + week;
  std::vector<std::string> ppvs;
  for (u32 k = 10; k < 23; ++k)
    ppvs.push_back(ShowName(u, k));
  Choose(in, base, MonthName(in, base, month) + " - " + w.week + " " + std::to_string(week + 1) +
                       (saturday ? std::string(" - ") + w.days[5] : std::string()) + "\n" + w.pick_ppv,
         ppvs, [screen, slot, month, week, saturday](const PPCContext &in, u8 *base, size_t k) {
           const u32 u = UniverseBlock(in, base);
           const u32 ppv = 10 + u32(k);
           const CalendarCopy before = CopyCalendar(u);
           for (u32 i = 0; i < 48; ++i)
             if (bd::mem::load<u8>(u + kPpvTable + i) == ppv)
               bd::mem::store<u8>(u + kPpvTable + i, kNoShow);
           bd::mem::store<u8>(u + kPpvTable + slot, u8(ppv));
           if (SaturdayPpvsOn())
             SetOnSaturday(ppv, saturday);
           if (TodayEmptied(in, base, u, before))
             return;
           BD_INFO("[univers] schedule: PPV {} put in slot {}{}", ppv, slot, saturday ? " (Saturday)" : "");
           RedrawSchedule(in, base, screen);
           char text[256];
           std::snprintf(text, sizeof(text), CWords().done_ppv, ShowName(u, ppv).c_str(), week + 1,
                         MonthName(in, base, month).c_str());
           Inform(in, base, saturday ? std::string(text) + "\n" + CWords().days[5] : std::string(text));
         });
}
void PutSaturdayPpv(const PPCContext &in, u8 *base, u32 screen, u32 day) {
  const u32 u = UniverseBlock(in, base), ppv = u ? WeekPpv(u, day) : u32(kNoShow);
  if (ppv != kNoShow)
    SetPpvDay(in, base, ppv, true, screen);
  else
    PutPpv(in, base, screen, day, true);
}

void ScheduleCell(const PPCContext &in, u8 *base, u32 screen) {
  const CalendarWords &w = CWords();
  const ScheduleWords &sw = SWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(screen + 284);
  const u32 weekday = day % 7;
  g_screen = screen;
  const bool saturday = weekday == 5 && SaturdayPpvsOn();
  if (saturday && SaturdayPpv(u, day) != kNoShow) {  // the week's PPV airs here
    EditPpv(in, base, SaturdayPpv(u, day), screen);
    return;
  }
  if (weekday < 6) {
    const u8 show = bd::mem::load<u8>(u + kWeekTable + weekday);
    if (!IsWeeklyShow(u, show)) {  // empty (or a show we don't schedule): put one here
      std::vector<std::string> shows;
      const std::vector<u32> list = WeeklyShowList(u);
      for (const u32 k : list)
        shows.push_back(ShowName(u, k) + "  (" + ShowDay(u, k) + ")");
      if (saturday)
        shows.push_back(SaturdayLine(u, day));
      Choose(in, base, std::string(w.days[weekday]) + "\n" + sw.put, shows,
             [screen, weekday, list, day, saturday](const PPCContext &in, u8 *base, size_t pick) {
               const u32 u = UniverseBlock(in, base);
               if (saturday && pick == list.size()) {
                 PutSaturdayPpv(in, base, screen, day);
                 return;
               }
               if (pick >= list.size())
                 return;
               const u32 k = list[pick];
               const CalendarCopy before = CopyCalendar(u);
               PutShow(u, u32(k), weekday);
               if (TodayEmptied(in, base, u, before))
                 return;
               BD_INFO("[univers] schedule: show {} put on weekday {}", k, weekday);
               RedrawSchedule(in, base, screen);
               Inform(in, base, Format(CWords().done_day, ShowName(u, u32(k)), CWords().days[weekday]));
             });
      return;
    }
    const std::string name = ShowName(u, show);
    std::vector<std::string> what_lines = {sw.move, sw.matches, sw.remove};
    if (saturday)
      what_lines.push_back(SaturdayLine(u, day));
    Choose(in, base, name + "  (" + w.days[weekday] + ")", what_lines,
           [screen, show, name, day](const PPCContext &in, u8 *base, size_t what) {
             const CalendarWords &w = CWords();
             const u32 u = UniverseBlock(in, base);
             if (what == 3) {
               PutSaturdayPpv(in, base, screen, day);
             } else if (what == 0) {
               std::vector<std::string> days(w.days, w.days + 6);
               Choose(in, base, Format(w.pick_day, name, ShowDay(u, show)), days,
                      [screen, show, name](const PPCContext &in, u8 *base, size_t to) {
                        const u32 u = UniverseBlock(in, base);
                        const u8 there = bd::mem::load<u8>(u + kWeekTable + u32(to));
                        std::string bumped;
                        if (there != kNoShow && there != show)
                          bumped = Format(CWords().bumped, ShowName(u, there));
                        const CalendarCopy before = CopyCalendar(u);
                        PutShow(u, show, u32(to));
                        if (TodayEmptied(in, base, u, before))
                          return;
                        RedrawSchedule(in, base, screen);
                        Inform(in, base, Format(CWords().done_day, name, CWords().days[to]) + bumped);
                      });
             } else if (what == 1) {
               // (a created show: its base's number of matches - its base's booker books it)
               ChooseMatchCount(in, base, MatchSlot(CreatedShow(u, show) ? CreatedBase(u, show) : show), name);
             } else {
               const CalendarCopy before = CopyCalendar(u);
               PutShow(u, show, 6);
               if (TodayEmptied(in, base, u, before))
                 return;
               RedrawSchedule(in, base, screen);
               Inform(in, base, Format(w.done_none, name));
             }
           });
    return;
  }
  // a Sunday: a PPV date (or the empty Sunday of a week whose PPV airs on its Saturday: that PPV)
  const u32 ppv = WeekPpv(u, day);
  if (ppv == kNoShow) {
    PutPpv(in, base, screen, day, false);
    return;
  }
  EditPpv(in, base, ppv, screen);  // MOVE / HOST SHOW / REMOVE, as from EDIT CALENDAR
}

// ---- EDIT UNIVERSE (as WWE 2K14's list) -------------------------------------------------------

// ---- UNIVERSE OPTIONS: title defenses and qualifying matches -----------------------------------
//
// Two settings of ours, set here and saved to wwe12.toml next to the exe (the launcher's file):
// wwe12_universe_title_defenses (0 / 10 / 25 / 50 / 100, percent; 0 = the game's own cards) and
// wwe12_universe_qualifiers (true / false).

// The "ultimate" Universe's level (its code at the end of the file; a row of UNIVERSE OPTIONS)
REXCVAR_DEFINE_INT32(wwe12_universe_chaos, 0, "WWE12",
                     "Universe: how unpredictable (0 = the game's, 1 a little, 2 a lot, 3 madness): card layouts, "
                     "stipulations, contenders, mystery opponents, turns, betrayals, more scenes.");
struct OptionWords {
  const char *options, *defenses, *qualifiers, *off, *on, *done_defenses, *done_qualifiers, *briefcases,
      *done_briefcases, *injuries, *done_injuries, *chaos, *done_chaos, *levels[4], *brands, *done_brands;
};
const OptionWords &OWords() {
  static const OptionWords kWords[5] = {
      {"UNIVERSE OPTIONS", "TITLE DEFENSES", "QUALIFYING MATCHES", "OFF", "ON",
       "Title defenses on weekly shows: %s.", "Qualifying matches (Money in the Bank, Elimination "
       "Chamber): %s.", "MONEY IN THE BANK BRIEFCASES", "Money in the Bank briefcases: %s (2 = one for RAW, one for SmackDown).", "INJURIES", "Injuries: %s.",
       "UNPREDICTABLE UNIVERSE", "Unpredictable Universe: %s.\nRandom card layouts and stipulations, surprise "
       "contenders, mystery opponents, turns, betrayals, more scenes.", {"OFF (THE GAME'S)", "A LITTLE", "A LOT", "MADNESS"}, "STORIES OF ONE BRAND",
       "Stories of one brand: %s.\nA new story (and its rivalry) no longer joins RAW and SmackDown Superstars."},
      {"OPTIONS DE L'UNIVERS", "D\xC3\x89" "FENSES DE TITRE", "MATCHS DE QUALIFICATION", "NON", "OUI",
       "D\xC3\xA9" "fenses de titre dans les shows : %s.",
       "Matchs de qualification (Money in the Bank, Elimination Chamber) : %s.", "MALLETTES MONEY IN THE BANK",
       "Mallettes Money in the Bank : %s (2 = une pour RAW, une pour SmackDown).", "BLESSURES", "Blessures : %s.",
       "UNIVERS IMPR\xC3\x89VISIBLE", "Univers impr\xC3\xA9visible : %s.\nCartes et stipulations au hasard, "
       "pr\xC3\xA9tendants surprise, adversaires myst\xC3\xA8re, retournements, trahisons, plus de sc\xC3\xA8nes.",
       {"NON (LE JEU)", "UN PEU", "BEAUCOUP", "FOLIE"}, "HISTOIRES D'UNE SEULE MARQUE",
       "Histoires d'une seule marque : %s.\nUne nouvelle histoire (et sa rivalit\xC3\xA9) ne m\xC3\xAAle plus RAW et SmackDown."},
      {"WWE-WELT-OPTIONEN", "TITELVERTEIDIGUNGEN", "QUALIFIKATIONSMATCHES", "AUS", "AN",
       "Titelverteidigungen in den Wochenshows: %s.",
       "Qualifikationsmatches (Money in the Bank, Elimination Chamber): %s.", "MONEY-IN-THE-BANK-KOFFER",
       "Money-in-the-Bank-Koffer: %s (2 = einer f\xC3\xBCr RAW, einer f\xC3\xBCr SmackDown).", "VERLETZUNGEN", "Verletzungen: %s.",
       "UNVORHERSEHBARE WWE-WELT", "Unvorhersehbare WWE-Welt: %s.\nZuf\xC3\xA4llige Matchkarten und Stipulationen, "
       "\xC3\xBC" "berraschende Herausforderer, geheime Gegner, Turns, Verrat, mehr Szenen.",
       {"AUS (DAS SPIEL)", "EIN WENIG", "VIEL", "WAHNSINN"}, "STORYS NUR EINER MARKE",
       "Storys nur einer Marke: %s.\nEine neue Story (und ihre Rivalit\xC3\xA4t) mischt RAW und SmackDown nicht mehr."},
      {"OPCIONES DEL UNIVERSO", "DEFENSAS DE T\xC3\x8DTULO", "COMBATES CLASIFICATORIOS", "NO", "S\xC3\x8D",
       "Defensas de t\xC3\xADtulo en los shows semanales: %s.",
       "Combates clasificatorios (Money in the Bank, Elimination Chamber): %s.", "MALETINES MONEY IN THE BANK",
       "Maletines Money in the Bank: %s (2 = uno para RAW, uno para SmackDown).", "LESIONES", "Lesiones: %s.",
       "UNIVERSO IMPREVISIBLE", "Universo imprevisible: %s.\nCarteleras y estipulaciones al azar, aspirantes "
       "sorpresa, rivales misteriosos, cambios de bando, traiciones, m\xC3\xA1s escenas.",
       {"NO (EL JUEGO)", "UN POCO", "MUCHO", "LOCURA"}, "HISTORIAS DE UNA SOLA MARCA",
       "Historias de una sola marca: %s.\nUna nueva historia (y su rivalidad) ya no mezcla RAW y SmackDown."},
      {"OPZIONI UNIVERSE", "DIFESE DEL TITOLO", "INCONTRI DI QUALIFICAZIONE", "NO", "S\xC3\x8C",
       "Difese del titolo negli show settimanali: %s.",
       "Incontri di qualificazione (Money in the Bank, Elimination Chamber): %s.", "VALIGETTE MONEY IN THE BANK",
       "Valigette Money in the Bank: %s (2 = una per RAW, una per SmackDown).", "INFORTUNI", "Infortuni: %s.",
       "UNIVERSE IMPREVEDIBILE", "Universe imprevedibile: %s.\nCard e stipulazioni a caso, sfidanti a sorpresa, "
       "avversari misteriosi, turn, tradimenti, pi\xC3\xB9 scene.",
       {"NO (IL GIOCO)", "UN PO'", "MOLTO", "FOLLIA"}, "STORIE DI UN SOLO BRAND",
       "Storie di un solo brand: %s.\nUna nuova storia (e la sua rivalit\xC3\xA0) non mescola pi\xC3\xB9 RAW e SmackDown."}};
  return kWords[CurrentLang()];
}

// UNIVERSE OPTIONS' 7th line (2.0): ROYAL RUMBLE LEGENDS
struct LegendWords {
  const char *label, *done;
};
const LegendWords &RumbleLegendsWords() {
  static const LegendWords kWords[5] = {
      {"ROYAL RUMBLE MYSTERY ENTRANTS", "Royal Rumble mystery entrants: %s.\nThey show as ??? until the match "
                                        "(Superstars of no weekly show first)."},
      {"MYST\xC3\x88RES DU ROYAL RUMBLE", "Participants myst\xC3\xA8res du Royal Rumble : %s.\nIls s'affichent en ??? "
                                          "jusqu'au match (catcheurs d'aucun show d'abord)."},
      {"ROYAL-RUMBLE-MYSTERY", "Geheime Royal-Rumble-Teilnehmer: %s.\nSie erscheinen bis zum Match als ??? "
                               "(zuerst Superstars ohne Wochenshow)."},
      {"MISTERIOSOS DEL ROYAL RUMBLE", "Participantes misteriosos del Royal Rumble: %s.\nAparecen como ??? hasta el "
                                       "combate (primero los sin show semanal)."},
      {"MISTERIOSI DELLA ROYAL RUMBLE", "Partecipanti misteriosi della Royal Rumble: %s.\nAppaiono come ??? fino "
                                        "all'incontro (prima i Superstar senza show settimanale)."}};
  return kWords[CurrentLang()];
}

// UNIVERSE OPTIONS' tag teams line (2.0): MINIMUM TAG TEAMS
const LegendWords &TeamsWords() {
  static const LegendWords kWords[5] = {
      {"TAG TEAM FORMATION", "Tag team formation: %s.\nRAW and SmackDown keep at least 2 / 4 / 6 men's teams and "
                             "1 / 2 / 3 women's teams (LOW / NORMAL / HIGH): a new one each week while fewer."},
      {"FORMATION DES \xC3\x89QUIPES", "Formation des \xC3\xA9quipes : %s.\nRAW et SmackDown gardent au moins 2 / 4 / 6 "
                                     "\xC3\xA9quipes d'hommes et 1 / 2 / 3 de femmes : une nouvelle chaque semaine sinon."},
      {"TAG-TEAM-BILDUNG", "Tag-Team-Bildung: %s.\nRAW und SmackDown behalten mindestens 2 / 4 / 6 M\xC3\xA4nner- und "
                           "1 / 2 / 3 Frauen-Teams: sonst jede Woche ein neues."},
      {"FORMACI\xC3\x93N DE PAREJAS", "Formaci\xC3\xB3n de parejas: %s.\nRAW y SmackDown mantienen al menos 2 / 4 / 6 "
                                     "parejas de hombres y 1 / 2 / 3 de mujeres: si no, una nueva cada semana."},
      {"FORMAZIONE TAG TEAM", "Formazione tag team: %s.\nRAW e SmackDown tengono almeno 2 / 4 / 6 team maschili e "
                              "1 / 2 / 3 femminili: altrimenti uno nuovo ogni settimana."}};
  return kWords[CurrentLang()];
}
// UNIVERSE OPTIONS' RIVALRIES line (2.0)
const LegendWords &RivalriesWords() {
  static const LegendWords kWords[5] = {
      {"RIVALRIES", "Rivalries: %s.\nOFF: no new story starts (and so no new rivalry, alliance, turn or team of the "
                    "game's); the running ones go on."},
      {"RIVALIT\xC3\x89S", "Rivalit\xC3\xA9s : %s.\nOFF : plus aucune nouvelle histoire (donc plus de rivalit\xC3\xA9, "
                         "alliance, changement de camp ou \xC3\xA9quipe du jeu) ; celles en cours continuent."},
      {"RIVALIT\xC3\x84TEN", "Rivalit\xC3\xA4ten: %s.\nOFF: keine neue Story (also keine neue Rivalit\xC3\xA4t, kein "
                           "B\xC3\xBCndnis, kein Team des Spiels); laufende gehen weiter."},
      {"RIVALIDADES", "Rivalidades: %s.\nOFF: ninguna historia nueva (ni rivalidades, alianzas o parejas del juego); "
                      "las que siguen terminan."},
      {"RIVALIT\xC3\x80", "Rivalit\xC3\xA0: %s.\nOFF: nessuna nuova storia (n\xC3\xA9 rivalit\xC3\xA0, alleanze o team "
                        "del gioco); quelle in corso continuano."}};
  return kWords[CurrentLang()];
}
// UNIVERSE OPTIONS' TAG TEAM SPLITS line (2.0)
const LegendWords &SplitsWords() {
  static const LegendWords kWords[5] = {
      {"TAG TEAM SPLITS", "Tag team splits: %s.\nFEWER: half of the stories' splits; RARE: one in ten; MORE: a team "
                          "that loses a tag match may also split."},
      {"S\xC3\x89PARATIONS D'\xC3\x89QUIPES", "S\xC3\xA9parations d'\xC3\xA9quipes : %s.\nMOINS : la moiti\xC3\xA9 de celles "
                                              "des histoires ; RARES : une sur dix ; PLUS : une \xC3\xA9quipe battue peut "
                                              "aussi se s\xC3\xA9parer."},
      {"TAG-TEAM-TRENNUNGEN", "Tag-Team-Trennungen: %s.\nWENIGER: die H\xC3\xA4lfte; SELTEN: eine von zehn; MEHR: ein "
                              "geschlagenes Team kann sich auch trennen."},
      {"SEPARACIONES DE PAREJAS", "Separaciones de parejas: %s.\nMENOS: la mitad; RARAS: una de cada diez; M\xC3\x81S: "
                                  "una pareja derrotada tambi\xC3\xA9n puede separarse."},
      {"SEPARAZIONI DEI TAG TEAM", "Separazioni dei tag team: %s.\nMENO: la met\xC3\xA0; RARE: una su dieci; DI PI\xC3\x99: "
                                   "un team sconfitto pu\xC3\xB2 anche separarsi."}};
  return kWords[CurrentLang()];
}
// their values: k = 0 the game's ... 3
const char *FormationLevel(int k) {
  static const char *const kWords[5][4] = {{"THE GAME'S", "LOW", "NORMAL", "HIGH"},
                                           {"CELLE DU JEU", "FAIBLE", "NORMALE", "\xC3\x89LEV\xC3\x89" "E"},
                                           {"DES SPIELS", "NIEDRIG", "NORMAL", "HOCH"},
                                           {"LA DEL JUEGO", "BAJA", "NORMAL", "ALTA"},
                                           {"DEL GIOCO", "BASSA", "NORMALE", "ALTA"}};
  return kWords[CurrentLang()][std::clamp(k, 0, 3)];
}
const char *SplitsLevel(int k) {
  static const char *const kWords[5][4] = {{"THE GAME'S", "FEWER", "RARE", "MORE"},
                                           {"CELLES DU JEU", "MOINS", "RARES", "PLUS"},
                                           {"DES SPIELS", "WENIGER", "SELTEN", "MEHR"},
                                           {"LAS DEL JUEGO", "MENOS", "RARAS", "M\xC3\x81S"},
                                           {"DEL GIOCO", "MENO", "RARE", "DI PI\xC3\x99"}};
  return kWords[CurrentLang()][std::clamp(k, 0, 3)];
}

// UNIVERSE OPTIONS' women's matches line (2.0): WOMEN'S MATCHES PER SHOW
const LegendWords &WomenWords() {
  static const LegendWords kWords[5] = {
      {"WOMEN'S MATCHES PER SHOW", "Women's matches per show: %s.\nOrdinary men's matches become women's matches; at "
                                   "the PPVs, the Divas titles (2 or 3 = both)."},
      {"MATCHS DE FEMMES PAR SHOW", "Matchs de femmes par show : %s.\nDes matchs d'hommes ordinaires deviennent des "
                                    "matchs de femmes ; aux PPV, les titres Divas (2 ou 3 = les deux)."},
      {"FRAUENMATCHES PRO SHOW", "Frauenmatches pro Show: %s.\nGew\xC3\xB6hnliche M\xC3\xA4nnermatches werden zu "
                                 "Frauenmatches; bei den PPVs die Divas-Titel (2 oder 3 = beide)."},
      {"COMBATES FEMENINOS POR SHOW", "Combates femeninos por show: %s.\nCombates masculinos normales pasan a ser "
                                      "femeninos; en los PPV, los t\xC3\xADtulos Divas (2 o 3 = ambos)."},
      {"INCONTRI FEMMINILI PER SHOW", "Incontri femminili per show: %s.\nIncontri maschili normali diventano "
                                      "femminili; ai PPV, i titoli Divas (2 o 3 = entrambi)."}};
  return kWords[CurrentLang()];
}

void SaveUniverseOption(const char *key, const std::string &value) {
  rex::cvar::SetFlagByName(key, value);
  const std::filesystem::path toml = rex::filesystem::GetExecutableFolder() / "wwe12.toml";
  TomlFile f;
  if (!f.Load(toml)) {
    BD_WARN("[univers] options: cannot read {}", rex::path_to_utf8(toml));
    return;
  }
  f.SetRaw(key, value);
  if (f.Save())
    BD_INFO("[univers] options: {} = {} saved", key, value);
}

// UNIVERSE OPTIONS' SPECIAL MATCHES lines (2.0, the user's list of 2026-12-25): the numbers of men's and women's matches
// and the briefcase's titles. Their option numbers: 2 (the old briefcases' line), then 11-16.
const char *SpecialLabel(size_t k) {  // k = 1-7
  static const char *const kWords[5][7] = {
      {"MONEY IN THE BANK: MEN", "MONEY IN THE BANK: WOMEN", "ELIMINATION CHAMBER: MEN", "ELIMINATION CHAMBER: WOMEN",
       "ROYAL RUMBLE: MEN", "ROYAL RUMBLE: WOMEN", "BRIEFCASE CASHED IN ON"},
      {"MONEY IN THE BANK : HOMMES", "MONEY IN THE BANK : FEMMES", "ELIMINATION CHAMBER : HOMMES",
       "ELIMINATION CHAMBER : FEMMES", "ROYAL RUMBLE : HOMMES", "ROYAL RUMBLE : FEMMES", "MALLETTE ENCAISS\xC3\x89" "E SUR"},
      {"MONEY IN THE BANK: M\xC3\x84NNER", "MONEY IN THE BANK: FRAUEN", "ELIMINATION CHAMBER: M\xC3\x84NNER",
       "ELIMINATION CHAMBER: FRAUEN", "ROYAL RUMBLE: M\xC3\x84NNER", "ROYAL RUMBLE: FRAUEN", "KOFFER EINL\xC3\x96SBAR F\xC3\x9CR"},
      {"MONEY IN THE BANK: HOMBRES", "MONEY IN THE BANK: MUJERES", "ELIMINATION CHAMBER: HOMBRES",
       "ELIMINATION CHAMBER: MUJERES", "ROYAL RUMBLE: HOMBRES", "ROYAL RUMBLE: MUJERES", "MALET\xC3\x8DN CANJEABLE POR"},
      {"MONEY IN THE BANK: UOMINI", "MONEY IN THE BANK: DONNE", "ELIMINATION CHAMBER: UOMINI",
       "ELIMINATION CHAMBER: DONNE", "ROYAL RUMBLE: UOMINI", "ROYAL RUMBLE: DONNE", "VALIGETTA INCASSABILE PER"}};
  return kWords[CurrentLang()][std::clamp<size_t>(k, 1, 7) - 1];
}
const char *CashInWord(bool all) {
  static const char *const kWords[5][2] = {{"WORLD TITLES", "ALL TITLES"},
                                           {"TITRES MONDIAUX", "TOUS LES TITRES"},
                                           {"WELTTITEL", "ALLE TITEL"},
                                           {"T\xC3\x8DTULOS MUNDIALES", "TODOS LOS T\xC3\x8DTULOS"},
                                           {"TITOLI MONDIALI", "TUTTI I TITOLI"}};
  return kWords[CurrentLang()][all ? 1 : 0];
}
std::string SpecialValue(size_t i);  // (an option's value as the panel shows it)
std::string SpecialLine(size_t k) { return std::string(SpecialLabel(k)) + ":  " + SpecialValue(9 + k); }

// UNIVERSE OPTIONS (2.0): three groups, each a box of 2 or 3 lines in the game's own layout (all 7 options in one box
// laid them out in two columns whose long lines lay on top of each other, user's test of 2026-11-28).
std::vector<std::string> OptionLines() {
  const OptionWords &o = OWords();
  const int32_t pct = REXCVAR_GET(wwe12_universe_title_defenses);
  const std::string defenses = pct > 0 ? std::to_string(pct) + " %" : o.off;
  const std::string qualifiers = REXCVAR_GET(wwe12_universe_qualifiers) ? o.on : o.off;
  const std::string briefcases = SpecialValue(2);
  return {std::string(o.defenses) + ":  " + defenses, std::string(o.qualifiers) + ":  " + qualifiers,
          std::string(SpecialLabel(1)) + ":  " + briefcases,
          std::string(o.injuries) + ":  " + (REXCVAR_GET(wwe12_universe_injuries) ? o.on : o.off),
          std::string(o.chaos) + ":  " + o.levels[std::clamp<int>(REXCVAR_GET(wwe12_universe_chaos), 0, 3)],
          std::string(o.brands) + ":  " + (REXCVAR_GET(wwe12_universe_same_brand_stories) ? o.on : o.off),
          std::string(RumbleLegendsWords().label) + ":  " +
              (REXCVAR_GET(wwe12_universe_rumble_mystery) > 0
                   ? std::to_string(std::clamp<int>(REXCVAR_GET(wwe12_universe_rumble_mystery), 1, 30))
                   : std::string(o.off)),
          std::string(TeamsWords().label) + ":  " + FormationLevel(REXCVAR_GET(wwe12_universe_min_teams)),
          std::string(WomenWords().label) + ":  " +
              (REXCVAR_GET(wwe12_universe_women_matches) > 0
                   ? std::to_string(std::clamp<int>(REXCVAR_GET(wwe12_universe_women_matches), 1, 3))
                   : std::string(o.levels[0])),
          std::string(SplitsWords().label) + ":  " + SplitsLevel(REXCVAR_GET(wwe12_universe_team_splits)),
          std::string(RivalriesWords().label) + ":  " + (REXCVAR_GET(wwe12_universe_rivalries) ? o.on : o.off),
          SpecialLine(2), SpecialLine(3), SpecialLine(4), SpecialLine(5), SpecialLine(6), SpecialLine(7)};
}
// the groups (2026-12-20, one per kind, so the options to come have their place): matches and titles (defenses,
// qualifiers, briefcases, women's matches), Superstars (injuries, Rumble legends), tag teams (formation, splits),
// stories (rivalries, unpredictable Universe, one brand); option numbers of OptionLines / OptionChosen
constexpr size_t kGroupCount = 5;
const std::vector<size_t> kOptionGroups[kGroupCount] = {
    {0, 1, 8}, {2, 11, 12, 13, 14, 15, 16}, {3, 6}, {7, 9}, {10, 4, 5}};
const char *BackWord() {
  static const char *const kBack[5] = {"BACK", "RETOUR", "ZUR\xC3\x9C" "CK", "VOLVER", "INDIETRO"};
  return kBack[CurrentLang()];
}
const char *OptionGroupName(size_t g) {
  static const char *const kNames[5][kGroupCount] = {
      {"MATCHES AND TITLES", "SPECIAL MATCHES", "SUPERSTARS", "TAG TEAMS", "STORIES"},
      {"MATCHS ET TITRES", "MATCHS SP\xC3\x89" "CIAUX", "SUPERSTARS", "\xC3\x89QUIPES", "HISTOIRES"},
      {"MATCHES UND TITEL", "SPEZIALMATCHES", "SUPERSTARS", "TAG TEAMS", "STORYS"},
      {"COMBATES Y T\xC3\x8DTULOS", "COMBATES ESPECIALES", "SUPERSTARS", "PAREJAS", "HISTORIAS"},
      {"INCONTRI E TITOLI", "INCONTRI SPECIALI", "SUPERSTAR", "TAG TEAM", "STORIE"}};
  return kNames[CurrentLang()][std::min<size_t>(g, kGroupCount - 1)];
}
void OptionChosen(const PPCContext &in, u8 *base, size_t i);
}  // namespace
// (Royal Rumble mystery entrants, below: defined outside the unnamed namespace, so declared here outside it too - the
// link failed once)
void RumbleMysteryOnCard(const PPCContext &in, u8 *base);
namespace {

const char *MoreWord() {
  static const char *const kMore[5] = {"MORE...", "PLUS...", "MEHR...", "M\xC3\x81S...", "ALTRO..."};
  return kMore[CurrentLang()];
}
// A group's box: 3 lines at most, the game's own one-column layout (more than 3 = our two-column box, whose long
// option lines lay on top of each other: MATCHES AND TITLES with 4 options + BACK, user's test of 2026-12-14). A group
// of more than 3 options: pages of 2 options + MORE... (the last page: its options, up to 3).
void OptionGroupPage(const PPCContext &in, u8 *base, size_t g, size_t first) {
  const std::vector<std::string> lines = OptionLines();
  const std::vector<size_t> &group = kOptionGroups[g];
  const bool last = group.size() - first <= 3;
  const size_t n = last ? group.size() - first : 2;
  std::vector<std::string> shown;
  for (size_t k = 0; k < n; ++k)
    shown.push_back(lines[group[first + k]]);
  if (!last)
    shown.push_back(MoreWord());
  Choose(in, base, OptionGroupName(g), shown, [g, first, n, last](const PPCContext &in, u8 *base, size_t k) {
    if (k < n)
      OptionChosen(in, base, kOptionGroups[g][first + k]);
    else if (!last && k == n)
      OptionGroupPage(in, base, g, first + n);
  });
}

void UniverseOptions(const PPCContext &in, u8 *base) {
  Choose(in, base, OWords().options, {OptionGroupName(0), OptionGroupName(1), OptionGroupName(2), OptionGroupName(3), OptionGroupName(4)},
         [](const PPCContext &in, u8 *base, size_t g) {
           if (g < kGroupCount)
             OptionGroupPage(in, base, g, 0);
         });
}

void ChooseSpecial(const PPCContext &in, u8 *base, size_t i);  // (below: the panel's values, in a box)
void OptionChosen(const PPCContext &in, u8 *base, size_t i) {
           if (i == 2 || i > 10) {
             ChooseSpecial(in, base, i);
             return;
           }
           const OptionWords &o = OWords();
           if (i == 8) {
             // (4 values and BACK: one column)
             Choose(in, base, WomenWords().label, {o.levels[0], "1", "2", "3", BackWord()},
                    [](const PPCContext &in, u8 *base, size_t k) {
                      if (k > 3)
                        return;
                      SaveUniverseOption("wwe12_universe_women_matches", std::to_string(k));
                      char text[512];
                      std::snprintf(text, sizeof(text), WomenWords().done,
                                    k ? std::to_string(k).c_str() : OWords().levels[0]);
                      Inform(in, base, text);
                    });
           } else if (i == 7 || i == 9) {
             // TAG TEAM FORMATION / SPLITS: 4 levels and BACK, one column
             const bool form = i == 7;
             std::vector<std::string> levels;
             for (int k = 0; k < 4; ++k)
               levels.push_back(form ? FormationLevel(k) : SplitsLevel(k));
             levels.push_back(BackWord());
             Choose(in, base, form ? TeamsWords().label : SplitsWords().label, levels,
                    [form](const PPCContext &in, u8 *base, size_t k) {
                      if (k > 3)
                        return;
                      SaveUniverseOption(form ? "wwe12_universe_min_teams" : "wwe12_universe_team_splits",
                                         std::to_string(k));
                      char text[512];
                      std::snprintf(text, sizeof(text), form ? TeamsWords().done : SplitsWords().done,
                                    form ? FormationLevel(int(k)) : SplitsLevel(int(k)));
                      Inform(in, base, text);
                    });
           } else if (i == 6) {
             // (0-30: OFF, 1-10, 15, 20, 25, 30; pages of 7 with MORE...)
             static const int kCounts[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 25, 30};
             std::vector<std::string> counts;
             for (const int c : kCounts)
               counts.push_back(c ? std::to_string(c) : std::string(o.off));
             Choose(in, base, RumbleLegendsWords().label, counts, [](const PPCContext &in, u8 *base, size_t k) {
               static const int kCounts[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 25, 30};
               const int c = k < std::size(kCounts) ? kCounts[k] : 0;
               SaveUniverseOption("wwe12_universe_rumble_mystery", std::to_string(c));
               RumbleMysteryOnCard(in, base);  // (the Royal Rumble on the card: its mysteries now)
               char text[512];
               std::snprintf(text, sizeof(text), RumbleLegendsWords().done, c ? std::to_string(c).c_str() : OWords().off);
               Inform(in, base, text);
             });
           } else if (i == 10) {
             Choose(in, base, RivalriesWords().label, {o.off, o.on}, [](const PPCContext &in, u8 *base, size_t k) {
               SaveUniverseOption("wwe12_universe_rivalries", k ? "true" : "false");
               char text[512];
               std::snprintf(text, sizeof(text), RivalriesWords().done, k ? OWords().on : OWords().off);
               Inform(in, base, text);
             });
           } else if (i == 5) {
             Choose(in, base, o.brands, {o.off, o.on}, [](const PPCContext &in, u8 *base, size_t k) {
               SaveUniverseOption("wwe12_universe_same_brand_stories", k ? "true" : "false");
               char text[256];
               std::snprintf(text, sizeof(text), OWords().done_brands, k ? OWords().on : OWords().off);
               Inform(in, base, text);
             });
           } else if (i == 0) {
             Choose(in, base, o.defenses, {o.off, "10 %", "25 %", "50 %", "100 %"},
                    [](const PPCContext &in, u8 *base, size_t k) {
                      static const int kPct[5] = {0, 10, 25, 50, 100};  // as the launcher's
                      SaveUniverseOption("wwe12_universe_title_defenses", std::to_string(kPct[k]));
                      char text[256];
                      std::snprintf(text, sizeof(text), OWords().done_defenses,
                                    k ? (std::to_string(kPct[k]) + " %").c_str() : OWords().off);
                      Inform(in, base, text);
                    });
           } else if (i == 4) {
             const OptionWords &w = OWords();
             static const char *const kBack[5] = {"BACK", "RETOUR", "ZURÜ" "CK", "VOLVER", "INDIETRO"};
             // (a 5th line, BACK: with 4 the game lays the box out in two columns)
             Choose(in, base, w.chaos, {w.levels[0], w.levels[1], w.levels[2], w.levels[3], kBack[CurrentLang()]},
                    [](const PPCContext &in, u8 *base, size_t k) {
                      if (k > 3)
                        return;
                      SaveUniverseOption("wwe12_universe_chaos", std::to_string(k));
                      char text[512];
                      std::snprintf(text, sizeof(text), OWords().done_chaos, OWords().levels[k]);
                      Inform(in, base, text);
                    });
           } else if (i == 3) {
             Choose(in, base, o.injuries, {o.off, o.on}, [](const PPCContext &in, u8 *base, size_t k) {
               SaveUniverseOption("wwe12_universe_injuries", k ? "true" : "false");
               char text[256];
               std::snprintf(text, sizeof(text), OWords().done_injuries, k ? OWords().on : OWords().off);
               Inform(in, base, text);
             });
           } else {
             Choose(in, base, o.qualifiers, {o.off, o.on},
                    [](const PPCContext &in, u8 *base, size_t k) {
                      SaveUniverseOption("wwe12_universe_qualifiers", k ? "true" : "false");
                      char text[256];
                      std::snprintf(text, sizeof(text), OWords().done_qualifiers,
                                    k ? OWords().on : OWords().off);
                      Inform(in, base, text);
                    });
           }
}

void OpenUniverseMenu(const PPCContext &in, u8 *base) {
  const CalendarWords &w = CWords();
  Choose(in, base, Text(kAskText),
         {Text(kChoiceText + kEditSuperstars), Text(kChoiceText + kEditTitles), w.calendar,
          w.matches, OWords().options, TourneyMenuName(), Text(kChoiceText + kResetUniverse)},
         [](const PPCContext &in, u8 *base, size_t i) {
           BD_INFO("[univers] EDIT UNIVERSE: choice {}", i);
           if (i == 0) {
             Call(in, base, __imp__sub_825453D8, g_screen);  // the Superstar editor, as before
           } else if (i == 1) {
             if (OpenTitles(in, base))
               g_step = Step::kTitles;
           } else if (i == 2) {
             EditCalendar(in, base);
           } else if (i == 3) {
             EditMatches(in, base);
           } else if (i == 4) {
             UniverseOptions(in, base);
           } else if (i == 5) {
             TourneyMenu(in, base);  // (2.0: King of the Ring, cancel a tournament)
           } else {
             g_step = Step::kConfirm;
             Call(in, base, __imp__sub_8254E7E8, kConfirmText);
           }
         });
}


// ---- contender settings (as WWE 2K14's "contender settings") ----------------------------------
//
// Per Superstar, the kinds of title he may be ranked for: a show's titles are, in order, its MAJOR,
// MINOR, TAG and DIVA (sub_826CC180(show) gives the four, as the RANKINGS screen reads them). A
// Superstar kept out of a kind is never ranked for those titles, so never #1 contender, so never in
// their matches: the game's "may he contend for this title" (sub_82A39EF8(id, title, 1), which only
// looks at men / women) answers no, but only when asked by the Universe's rankings (sub_826CFDA8
// singles, sub_826D18E8 tag teams) and booking filter (sub_826E1380), known by their return
// addresses; TITLE MANAGEMENT, MATCH CREATOR and matches still ask the game. Chosen from the
// attire box (Y on a Superstar's page, its last line), kept in universe_contenders.txt next to
// universe_attires.txt ("id mask", bit k = kind k kept out), not in the save.

REX_EXTERN(__imp__sub_82A39EF8);  // may this Superstar contend for this title (id, title, 1)
REX_EXTERN(__imp__sub_826CDC48);  // Universe view: open (428 bytes)
REX_EXTERN(__imp__sub_826CE098);  // Universe view: close
REX_EXTERN(__imp__sub_826CCB88);  // Universe view: show k
REX_EXTERN(__imp__sub_826CC180);  // show: its four titles (show, out[4], 23 = none)

constexpr Attire kContender{-3, -1};  // the attire box's "CONTENDERS..." line
constexpr Attire kStats{-4, -1};      // the attire box's "STATISTICS..." line
constexpr u32 kKinds = 4;             // MAJOR, MINOR, TAG, DIVA
constexpr u32 kKindText = 27606;      // the game's MAJOR, MINOR, TAG, DIVA
constexpr u32 kOnText = 27613, kOffText = 27614;
constexpr u32 kContenderReturns[] = {0x826CFF0C, 0x826D1AE0, 0x826E13A8};

std::map<u32, u32> g_contenders;  // Superstar id -> kinds kept out (bits)
bool g_contenders_loaded = false;
bool g_contender_box = false;     // the box shows the contender settings
u32 g_contender_page = 0;         // 0: MAJOR, MINOR, MORE...; 1: TAG, DIVA

std::filesystem::path ContendersFile() {
  const std::filesystem::path attires = AttiresFile();
  return attires.empty() ? attires : attires.parent_path() / "universe_contenders.txt";
}

void LoadContenders() {
  if (g_contenders_loaded)
    return;
  g_contenders_loaded = true;
  std::ifstream f(ContendersFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 id, mask;
    if (std::sscanf(line.c_str(), "%u %u", &id, &mask) == 2 && mask)
      g_contenders[id] = mask & 0xF;
  }
}

void SaveContenders() {
  const std::filesystem::path file = ContendersFile();
  if (file.empty())
    return;
  std::ofstream f(file);
  f << "# Universe contender settings (Y on a Superstar's page): Superstar id, then the kinds of "
       "title he is kept out of (1 major, 2 minor, 4 tag, 8 diva, added up).\n";
  for (const auto &[id, mask] : g_contenders)
    f << id << ' ' << mask << '\n';
}

// The kind of a title (0-3), from the show that has it; -1 if no show has it. Kept a second.
int TitleKind(const PPCContext &in, u8 *base, u32 title) {
  static int s_kind[24];
  static long long s_until = 0;
  const long long now = GetTickCount64();
  if (now >= s_until) {
    std::fill(std::begin(s_kind), std::end(s_kind), -1);
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;  // our view and table below the caller's stack
    const u32 view = x.r1.u32 + 0x800, titles = view + 0x200;
    Call(x, base, __imp__sub_826CDC48, view);
    for (u32 k = 0; k < 13; ++k) {
      const u32 show = Call(x, base, __imp__sub_826CCB88, view, k);
      if (!show || !bd::mem::load<u32>(show))
        continue;
      for (u32 i = 0; i < kKinds; ++i)
        bd::mem::store<u32>(titles + i * 4, 23);
      Call(x, base, __imp__sub_826CC180, show, titles);
      for (u32 i = 0; i < kKinds; ++i) {
        const u32 t = bd::mem::load<u32>(titles + i * 4);
        if (t < 23 && s_kind[t] < 0)
          s_kind[t] = int(i);
      }
    }
    Call(x, base, __imp__sub_826CE098, view);
    s_until = now + 1000;
  }
  return title < 23 ? s_kind[title] : -1;
}

REX_EXTERN(__imp__sub_826D2C30);  // a title's name (title)

// The attire box's "STATISTICS..." line, as a guest string.
u32 StatsLine() {
  static const char *const kLine[5] = {"STATISTICS...", "STATISTIQUES...", "STATISTIKEN...",
                                       "ESTAD\xC3\x8DSTICAS...", "STATISTICHE..."};
  static u32 s_at = 0;
  if (!s_at)
    s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(64, 0x10);
  if (s_at) {
    std::memset(bd::mem::at<char>(s_at), 0, 64);
    std::strncpy(bd::mem::at<char>(s_at), kLine[CurrentLang()], 63);
  }
  return s_at;
}

// A Superstar's title history, as WWE 2K14's STATISTICS page shows it: per title, the reigns and
// the weeks held (a reign still going counts up to this week). From universe_stats.txt.
void ShowStats(const PPCContext &in, u8 *base, u32 id) {
  static const char *const kHead[5] = {"TITLE HISTORY", "HISTORIQUE DES TITRES", "TITELHISTORIE",
                                       "HISTORIAL DE T\xC3\x8DTULOS", "STORIA DEI TITOLI"};
  static const char *const kLine[5] = {"%s: %u reign(s), %u week(s)",
                                       "%s : %u r\xC3\xA8gne(s), %u semaine(s)",
                                       "%s: %u Regentschaft(en), %u Woche(n)",
                                       "%s: %u reinado(s), %u semana(s)",
                                       "%s: %u regno/i, %u settimana/e"};
  static const char *const kNone[5] = {
      "No title won since statistics began (version 1.0).",
      "Aucun titre gagn\xC3\xA9 depuis le d\xC3\xA9" "but des statistiques (version 1.0).",
      "Kein Titel gewonnen, seit die Statistik l\xC3\xA4uft (Version 1.0).",
      "Ning\xC3\xBAn t\xC3\xADtulo ganado desde el inicio de las estad\xC3\xADsticas (versi\xC3\xB3n 1.0).",
      "Nessun titolo vinto dall'inizio delle statistiche (versione 1.0)."};
  const u32 lang = CurrentLang();
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  const u32 now = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  u32 reigns[23] = {}, weeks[23] = {};
  for (const Reign &r : LoadReigns()) {
    if (r.holder != id || r.title >= 23)
      continue;
    ++reigns[r.title];
    const u32 to = r.to_day == ~0u ? now : r.to_day;
    weeks[r.title] += (to > r.from_day ? to - r.from_day : 0) / 7;
  }
  std::string text = kHead[lang];
  bool any = false;
  for (u32 t = 0; t < 23; ++t) {
    if (!reigns[t])
      continue;
    const u32 name = Call(in, base, __imp__sub_826D2C30, t);
    const char *n = name ? bd::mem::try_at<const char>(name) : nullptr;
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), kLine[lang], n ? n : "?", reigns[t], weeks[t]);
    text += '\n';
    text += buffer;
    any = true;
  }
  if (!any) {
    text += '\n';
    text += kNone[lang];
  }
  g_stats_text = text;
  g_step = Step::kHint;  // an information box, closed by the per-frame driver
  Call(in, base, __imp__sub_8254E680, kStatsText);
}

// The attire box's last line, as a guest string.
u32 ContenderLine() {
  static const char *const kLine[5] = {"CONTENDER SETTINGS...", "R\xC3\x89GLAGES D'ASPIRANT...",
                                       "HERAUSFORDERER...", "AJUSTES DE ASPIRANTE...",
                                       "IMPOSTAZIONI SFIDANTE..."};
  static u32 s_at = 0;
  if (!s_at)
    s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(64, 0x10);
  if (s_at) {
    std::memset(bd::mem::at<char>(s_at), 0, 64);
    std::strncpy(bd::mem::at<char>(s_at), kLine[CurrentLang()], 63);
  }
  return s_at;
}

void ShowContenderPage(const PPCContext &in, u8 *base, u32 page) {
  g_contender_box = true;
  g_contender_page = page;
  LoadContenders();
  const u32 mask = g_contenders.count(g_attire_id) ? g_contenders[g_attire_id] : 0;
  static u32 s_lines = 0, s_choices = 0;
  if (!s_lines)
    s_lines = REX_KERNEL_MEMORY()->SystemHeapAlloc(kKinds * 64, 0x10);
  if (!s_choices)
    s_choices = REX_KERNEL_MEMORY()->SystemHeapAlloc(4 * 4, 0x10);
  if (!s_lines || !s_choices)
    return;
  const auto text = [&](u32 id) {
    const u32 t = GameText(in, base, id);
    const char *s = t ? bd::mem::try_at<const char>(t) : nullptr;
    return std::string(s ? s : "");
  };
  u32 n = 0;
  for (u32 k = page * 2; k < page * 2 + 2; ++k) {
    const std::string line =
        text(kKindText + k) + "   " + text((mask >> k) & 1 ? kOffText : kOnText);
    const u32 at = s_lines + k * 64;
    std::memset(bd::mem::at<char>(at), 0, 64);
    std::memcpy(bd::mem::at<char>(at), line.data(), std::min<size_t>(line.size(), 63));
    bd::mem::store<u32>(s_choices + n++ * 4, at);
  }
  if (page == 0)
    bd::mem::store<u32>(s_choices + n++ * 4, GuestText(kAttireMoreText));
  g_box_lines = n;
  g_menu_frames = 0;
  g_saved_ok = false;
  Call(in, base, __imp__sub_8260DD80, 0, kContenderText, s_choices, n, 1, 0);  // 1: B cancels
}

void ContenderChosen(const PPCContext &in, u8 *base, u32 answer) {
  if (answer >= g_box_lines) {
    g_contender_box = false;
    g_step = Step::kIdle;
    return;
  }
  if (g_contender_page == 0 && answer == 2) {
    ShowContenderPage(in, base, 1);
    return;
  }
  const u32 kind = g_contender_page * 2 + answer;
  LoadContenders();
  u32 &mask = g_contenders[g_attire_id];
  mask ^= 1u << kind;
  if (!mask)
    g_contenders.erase(g_attire_id);
  SaveContenders();
  BD_INFO("[univers] contenders: Superstar {} kept out of kinds 0x{:X}", g_attire_id,
          g_contenders.count(g_attire_id) ? g_contenders[g_attire_id] : 0);
  ShowContenderPage(in, base, g_contender_page);  // the line shows its new value
}

}  // namespace

extern "C" REX_FUNC(sub_82A39EF8) {
  const u32 from = u32(ctx.lr), id = ctx.r3.u32, title = ctx.r4.u32;
  const PPCContext in = ctx;
  __imp__sub_82A39EF8(ctx, base);
  if (!ctx.r3.u32 || !Enabled() ||
      std::find(std::begin(kContenderReturns), std::end(kContenderReturns), from) ==
          std::end(kContenderReturns))
    return;
  LoadContenders();
  const auto it = g_contenders.find(id);
  if (it == g_contenders.end())
    return;
  const int kind = TitleKind(in, base, title);
  if (kind >= 0 && (it->second >> kind) & 1)
    ctx.r3.u64 = 0;  // kept out of this kind of title
}

namespace {

// After the box closed with an answer.
void AttireChosen(const PPCContext &in, u8 *base, u32 answer) {
  if (answer >= g_attire_page.size()) {
    g_step = Step::kIdle;
    return;
  }
  const Attire choice = g_attire_page[answer].first;
  if (choice == kContender) {
    ShowContenderPage(in, base, 0);  // g_step stays kAttire
    return;
  }
  if (choice == kStats) {
    ShowStats(in, base, g_attire_id);
    return;
  }
  if (choice == kMore) {
    ShowAttirePage(in, base, g_attire_first + 2);  // g_step stays kAttire
    return;
  }
  LoadAttires();
  if (choice == Attire{0, -1})
    g_attires.erase(g_attire_id);
  else
    g_attires[g_attire_id] = choice;
  SaveAttires();
  BD_INFO("[univers] attire of Superstar {}: {} (Superstar Threads slot {})", g_attire_id,
          choice.attire, choice.slot);
  g_step = Step::kIdle;
}

// The attire for a Superstar in a match: his choice if he still has it, one at random, or none.
bool MatchAttire(const PPCContext &in, u8 *base, u32 id, Attire &out) {
  LoadAttires();
  const auto it = g_attires.find(id);
  if (it == g_attires.end())
    return false;
  const auto attires = SuperstarAttires(in, base, id);
  if (it->second == kRandom) {
    if (attires.size() < 2)
      return false;
    static std::mt19937 s_random{std::random_device{}()};
    out = attires[std::uniform_int_distribution<size_t>(0, attires.size() - 1)(s_random)].first;
    return true;
  }
  for (const auto &[a, text] : attires)
    if (a == it->second) {
      out = a;
      return true;
    }
  return false;  // no longer his (Superstar Threads slot emptied, attire locked)
}

}  // namespace

namespace {

// Dev (wwe12_universe_probe): every element and group of the Universe screens' layout
// (sub_8254E920(): groups of 144 bytes at +4, count +20, each {+76 count, +112 its elements};
// elements of 240 bytes at +8, count +24), written once to Documents\wwe12\logs\umsi_layout.txt
// the first time a Superstar's page shows.
void DumpPageLayout(const PPCContext &in, u8 *base, const char *name = "umsi_layout.txt",
                    bool once = true, u32 layout = 0) {
  static bool s_done = false;
  if (once && s_done)
    return;
  s_done = s_done || once;
  if (!layout)
    layout = Call(in, base, __imp__sub_8254E920, 0);
  auto *state = REX_KERNEL_STATE();
  if (!layout || !state || !state->emulator())
    return;
  std::error_code ec;
  std::filesystem::create_directories(state->emulator()->user_data_root() / "logs", ec);
  std::ofstream f(state->emulator()->user_data_root() / "logs" / name);
  const auto str = [](u32 at, u32 max) {
    std::string out;
    for (u32 i = 0; i < max; ++i) {
      const u8 c = bd::mem::try_load<u8>(at + i);
      if (!c)
        break;
      out += (c >= 32 && c < 127) ? char(c) : '?';
    }
    return out;
  };
  const u32 groups = bd::mem::load<u32>(layout + 4), group_count = bd::mem::load<u32>(layout + 20);
  const u32 elements = bd::mem::load<u32>(layout + 8), element_count = bd::mem::load<u32>(layout + 24);
  f << fmt::format("layout 0x{:08X}: {} groups at 0x{:08X}, {} elements at 0x{:08X}\n", layout,
                   group_count, groups, element_count, elements);
  for (u32 g = 0; g < group_count && g < 4096; ++g) {
    const u32 at = groups + g * 144;
    std::string words;
    for (u32 o = 0; o < 144; o += 4)
      words += fmt::format(" {:08X}", bd::mem::load<u32>(at + o));
    f << fmt::format("G{} @{:08X} n={} first={:08X}:{}\n", g, at, bd::mem::load<u32>(at + 76),
                     bd::mem::load<u32>(at + 112), words);
  }
  for (u32 e = 0; e < element_count && e < 8192; ++e) {
    const u32 at = elements + e * 240;
    const u32 text = bd::mem::load<u32>(at + 200);
    f << fmt::format("E{} @{:08X} kind={:X} x={} y={} sx={} sy={} font={} name={} parent={:08X} "
                     "hidden={} text={}\n",
                     e, at, bd::mem::load<u32>(at), bd::mem::load<float>(at + 4),
                     bd::mem::load<float>(at + 8), bd::mem::load<float>(at + 12),
                     bd::mem::load<float>(at + 16), str(at + 80, 16), str(at + 96, 16),
                     bd::mem::load<u32>(at + 176), bd::mem::load<u32>(at + 180),
                     text ? str(text, 40) : std::string("-"));
  }
  BD_INFO("[univers] probe: Universe layout dumped ({} groups, {} elements)", group_count,
          element_count);
}

}  // namespace

namespace {

// The button bar's sets: help data H = *0x8324DF18, records of 20 bytes at [H+48], count [H+52]:
// three places of two u16 text ids {button, label}, +12 u16 set id (sub_828BB8C0 looks a set up,
// sub_828BE488 shows it; three places at most). A Superstar's page shows set 505 (its vtable slot
// 26, sub_825AAD38, calls sub_828942C0(505)): {45000 SELECT}, {45001 BACK}, {45003 DEFAULT}, seen
// 2026-10-21. No place is free: in the Universe, the third label becomes our text, the game's
// DEFAULT followed by "Y ATTIRE" (button icons can sit inside a text); outside, it is put back.
constexpr u32 kHelpData = 0x8324DF18;
constexpr u32 kSuperstarPageHelpSet = 505;

void SetAttirePrompt(const PPCContext &in, u8 *base, bool on) {
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  for (u32 r = 0; records && r < count && r < 4096; ++r) {
    const u32 at = records + r * 20;
    if (bd::mem::load<u16>(at + 12) != kSuperstarPageHelpSet)
      continue;
    const u16 label = bd::mem::load<u16>(at + 10);
    if (on && label == kDefaultPromptText) {
      const u32 text = GameText(in, base, kDefaultPromptText);
      const char *word = text ? bd::mem::try_at<const char>(text) : nullptr;
      g_attire_prompt.clear();  // Text(kAttirePromptText) gives the language's format again
      char buffer[256];
      std::snprintf(buffer, sizeof(buffer), Text(kAttirePromptText), word ? word : "DEFAULT");
      g_attire_prompt = buffer;
      bd::mem::store<u16>(at + 10, u16(kAttirePromptText));
    } else if (!on && label == kAttirePromptText) {
      bd::mem::store<u16>(at + 10, u16(kDefaultPromptText));
    }
    return;
  }
}

}  // namespace

// A Superstar's page shows its button bar (set 505): "Y ATTIRE" in it in the Universe.
REX_EXTERN(__imp__sub_825AAD38);
extern "C" REX_FUNC(sub_825AAD38) {
  SetAttirePrompt(ctx, base, Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1);
  __imp__sub_825AAD38(ctx, base);
}

// Y on a layout screen (button 0x40; X, 0x80, is DEFAULT on a Superstar's page): on a
// Superstar's page in the Universe, the attire box.
// ---- Mystery places chosen by the player (2.0, MATCH CARDS' LB) ---------------------------------
//
// A layout screen's buttons go through sub_824D1AF0 (Y, 0x40), sub_824D1B68 (X, 0x80), sub_824D1BE0 (LB,
// 0x100), sub_824D1D48 (RB, 0x200)...: each reads its screen's vtable at a "may" slot (+84, +88, +92, +104)
// and an action slot (+32, +36, +40, +52). MATCH CARDS (panel C, its screen S = C + 28, vtable 0x82023358,
// read in image.bin 2026-12-14): Y = the game's interference box (+32 825565D8; Y was ours for an hour,
// user: "Y is the interference"), X SIMULATE (ours first: the winner), RB EDIT, LB (+40 empty in the game) ours,
// read from S + 64 by our per-frame code before any dispatch: MATCH OPTIONS (TITLE AT STAKE / MYSTERY / BACK, since
// LB was TITLE AT STAKE alone). MYSTERY opens a box of the match's places (the one under the
// cursor: C + 552 its row, C + 4100 + 4 * row the card match), each "NAME" or "NAME: ???"; A turns one
// over, the last line closes. A mystery place = byte +6 of the card entry's place (entry + 16 + 12 p,
// the entry: today's card list, sub_826CCC38(view, show) + 4, + 104 * match): MATCH CARDS draws it as the silhouette (sub_82555A38), the
// match's load makes it unknown in the select and the VS screen (sub_826BE900 -> sub_828AAFC8(M, p, 0)),
// the match learns it the same way (sub_826C0910, sub_828AAFE8), our card news skip it. Nobody is drawn:
// never the place's bit 0x40 (a random draw by sub_826E26A8) nor +2 (a draw at the match's load); the
// Superstar stays, so a simulation's result is his.
REX_EXTERN(__imp__sub_826D0840);  // Universe view: the show of today
REX_EXTERN(__imp__sub_826CCC38);  // Universe view: a show's card (view, show; +4 its matches, 104 bytes each)
REX_EXTERN(__imp__sub_82A2FA18);  // a match type: 1 = Royal Rumble
REX_EXTERN(__imp__sub_82A32618);  // a Superstar's name
constexpr u32 kMatchCardsVtbl = 0x82023358;
u32 g_mystery_match = ~0u;  // the card match whose places the box shows
u32 g_mystery_copy = 0;      // the card screen's copy of its entry (0: none)
const char *MysteryDoneWord() {
  static const char *const kDone[5] = {"DONE", "TERMIN\xC3\x89", "FERTIG", "LISTO", "FATTO"};
  return kDone[CurrentLang()];
}
const char *MysteryQuestion() {
  static const char *const kText[5] = {
      "MYSTERY\nA Superstar set to ??? stays hidden until his entrance.",
      "MYST\xC3\x88RE\nUn Superstar mis en ??? reste cach\xC3\xA9 jusqu'\xC3\xA0 son entr\xC3\xA9" "e.",
      "GEHEIM\nEin auf ??? gesetzter Superstar bleibt bis zu seinem Einzug verborgen.",
      "MISTERIO\nUn Superstar en ??? queda oculto hasta su entrada.",
      "MISTERO\nUna Superstar messa su ??? resta nascosta fino al suo ingresso."};
  return kText[CurrentLang()];
}
// The card entry of a match today (0: none), by a view of our own (as sub_826C63D8 does).
u32 MysteryEntry(const PPCContext &in, u8 *base, u32 match) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  // (as TITLE AT STAKE: today's show, its card list, 104 bytes a match)
  const u32 show = Call(x, base, __imp__sub_826D0840, view);
  const u32 card = Call(x, base, __imp__sub_826CCC38, view, show);
  const u32 list = card ? bd::mem::load<u32>(card + 4) : 0;
  Call(x, base, __imp__sub_826CE098, view);
  return list && match < 8 ? list + match * 104 : 0;
}
void MysteryBox(const PPCContext &in, u8 *base, size_t cursor) {
  const u32 entry = MysteryEntry(in, base, g_mystery_match);
  if (!entry)
    return;
  const u32 places = std::min<u32>(bd::mem::load<u8>(entry + 2), 6);
  std::vector<std::string> lines;
  for (u32 p = 0; p < places; ++p) {
    const u32 at = entry + 16 + 12 * p, id = bd::mem::load<u16>(at);
    const u32 name = id < 512 ? Call(in, base, __imp__sub_82A32618, id) : 0;
    std::string line = name ? std::string(bd::mem::at<char>(name)) : "-";
    if (bd::mem::load<u8>(at + 6) & 1)
      line += ":  ???";
    lines.push_back(line);
  }
  lines.push_back(MysteryDoneWord());
  Choose(in, base, MysteryQuestion(), lines,
         [places](const PPCContext &in, u8 *base, size_t k) {
           if (k >= places)
             return;
           const u32 entry = MysteryEntry(in, base, g_mystery_match);
           if (!entry || k >= std::min<u32>(bd::mem::load<u8>(entry + 2), 6))
             return;
           const u32 at = entry + 16 + 12 * u32(k), id = bd::mem::load<u16>(at);
           const u8 now = u8(bd::mem::load<u8>(at + 6) ^ 1);
           bd::mem::store<u8>(at + 6, now);
           if (g_mystery_copy && bd::mem::load<u16>(g_mystery_copy + 16 + 12 * u32(k)) == id)
             bd::mem::store<u8>(g_mystery_copy + 16 + 12 * u32(k) + 6, now);
           BD_INFO("[univers] mystery mark: card match {} place {} ({}) {}", g_mystery_match, k, id,
                   now & 1 ? "shown as ???" : "shown again");
           MysteryBox(in, base, k);
         },
         0);
  (void)cursor;
}
// MATCH OPTIONS > MYSTERY (TitleButton's box, below): the box of card match `match`; `copy` = the card screen's
// copy of its entry (C + 3248 + row * 104: what MATCH CARDS draws, so a silhouette shows at once), 0 = none.
void MatchMysteryOpen(const PPCContext &in, u8 *base, u32 match, u32 copy) {
  g_mystery_match = match;
  g_mystery_copy = copy;
  const u32 entry = match < 8 ? MysteryEntry(in, base, match) : 0;
  const u32 places = entry ? bd::mem::load<u8>(entry + 2) : 0;
  BD_INFO("[univers] mystery mark: card match {} (entry {:08X}, {} places)", int(match), entry, places);
  if (!entry || places < 2 || places > 6 || Call(in, base, __imp__sub_82A2FA18, bd::mem::load<u8>(entry)) == 1)
    return;  // (no match, or a Royal Rumble: its own mysteries)
  MysteryBox(in, base, 0);
}

extern "C" REX_FUNC(sub_824D1AF0) {
  const u32 screen = ctx.r3.u32;
  if (Enabled() && g_step == Step::kIdle && bd::mem::try_load<u32>(screen) == kSuperstarPageVtbl &&
      bd::mem::load<u32>(kInUniverseFlag) == 1) {
    const u32 id = Call(ctx, base, __imp__sub_82DEA3A8, 0);
    g_attire_id = id;
    g_attire_options = SuperstarAttires(ctx, base, id);
    g_screen = screen;
    BD_INFO("[univers] attire box: Superstar {}, {} attire(s)", id, g_attire_options.size());
    if (g_attire_options.size() < 2) {  // statistics and titles: the RB / LB pages
      g_step = Step::kHint;  // an information box, closed by the per-frame driver
      Call(ctx, base, __imp__sub_8254E680, kAttireOnlyText);
      return;
    }
    g_attire_options.push_back({kRandom, GameText(ctx, base, kRandomText)});
    g_contender_box = false;
    g_step = Step::kAttire;
    ShowAttirePage(ctx, base, 0);
    return;
  }
  __imp__sub_824D1AF0(ctx, base);
}

// (Royal Rumble mystery entrants: the match select's side, with the code of the mysteries below)
void RumbleMysterySetup(const PPCContext &in, u8 *base, u32 m);

// A Universe card loaded into the match select: the attires chosen for its Superstars.
extern "C" REX_FUNC(sub_826BE900) {
  const PPCContext in = ctx;
  __imp__sub_826BE900(ctx, base);
  if (!Enabled())
    return;
  const u32 m = in.r4.u32;
  if (!m)
    return;
  const u32 places = m + bd::mem::load<u32>(m + 15960) * 1596 + 124;
  for (u32 i = 0; i < 6; ++i) {
    const u32 id = bd::mem::load<u32>(places + i * 244) & 0x7FFFFFFF;
    Attire a;
    if (id >= 512 || !MatchAttire(in, base, id, a))
      continue;
    Call(in, base, __imp__sub_828AA050, m, i, u32(a.attire));
    Call(in, base, __imp__sub_828AA070, m, i, u32(a.slot));
    BD_INFO("[univers] match place {}: Superstar {} in attire {} (Superstar Threads slot {})", i,
            id, a.attire, a.slot);
  }
  RumbleMysterySetup(in, base, m);
}

// ---- every title's full ranking (RANKINGS) -----------------------------------------------------
//
// A title's ranking screen (opened by sub_82553770, the screen's base at this - 28) is set up by
// sub_825535E0: on entry its +56 is the title's place in the show (0-3: major, minor, tag team,
// Divas), then +56..+68 become the page state {page, pages, 0, scrolling}. The ranking itself
// (sub_825530A0, up to 180 Superstars or teams of the show) exists for every title, and pages =
// 2 + (count - 6) / 12 when count > 5, but the game turns scrolling off (+68 = 0, arrows 900/901
// hidden) unless the title is the show's first. In the Universe, every title scrolls like the
// major one: +68 = 1 and the down arrow (901) shown when there is more than one page.

REX_EXTERN(__imp__sub_825535E0);  // a title's ranking screen: set up for its title
REX_EXTERN(__imp__sub_824C5458);  // layout: element by id (layout, id)

namespace {
constexpr u32 kRankingDownArrow = 901;
}  // namespace

extern "C" REX_FUNC(sub_825535E0) {
  const PPCContext in = ctx;
  const u32 self = ctx.r3.u32;
  const u32 place = bd::mem::load<u32>(self + 56);
  __imp__sub_825535E0(ctx, base);
  if (!Enabled() || bd::mem::load<u32>(kInUniverseFlag) != 1 || place == 0 ||
      bd::mem::load<u32>(self + 60) < 2)
    return;
  bd::mem::store<u32>(self + 68, 1);
  if (const u32 arrow = Call(in, base, __imp__sub_824C5458, bd::mem::load<u32>(self + 296),
                             kRankingDownArrow))
    bd::mem::store<u32>(arrow + 180, 0);
  BD_INFO("[univers] ranking: title place {}, {} ranked, {} pages, scrolling on", place,
          bd::mem::load<u32>(self + 8852), bd::mem::load<u32>(self + 60));
}

// ---- a ranking's order changed by hand (as WWE '13's X EDIT) -----------------------------------
//
// On a title's ranking (layout screen S, vtable kRankingVtbl; the ranking object R = S - 28), X
// starts editing: a red cursor on a Superstar of the list, moved with up/down (the pages follow);
// A takes him (gold) and up/down then move him one place at a time; A again puts him down; B or X
// ends. The champion stays on top.
//
// The list (R+2368, 32-byte entries, +0 Superstar, +24 this week's points; [R+8852] entries,
// entry 0 = the champion, 1 = the #1 contender) is sorted by those points, high first
// (sub_82552A00); sub_826CE180 gives 1000 to the champion and 999 to the #1 contender (Universe
// table U+0xC750, written with sub_826D5118(table, title, Superstar, 0)), the others their Universe
// record's points for the title (U + sub_826D3320(id) * 112 + title * 2, u16). A move rewrites the
// #1 contender and these points, strictly decreasing in the new order (the same values, raised
// where needed), then sub_825530A0(R) rebuilds the list and page 0. A copy of the save is made
// before the first change. Singles titles only (tag team rankings list teams).
//
// Pages: page 0 = the champion and #1..#4, page p = list entries 5 + (p - 1) * 12 ... + 11 (rows
// drawn every frame from S+28 = the page by sub_82552A78). The layout screen's pressed buttons
// for the frame are S+64 (16 A, 32 B, 128 X; up / down by the list's direction S+20, masks at
// 0x8201AD80), handled by sub_824D20A0: while editing, they are ours.

REX_EXTERN(__imp__sub_824D20A0);  // layout screens: the frame's buttons
REX_EXTERN(__imp__sub_823D35B8);  // layout screens: the list moved (screen, 1 up / 2 down)
REX_EXTERN(__imp__sub_82552CE8);  // ranking screen: show the page's rows
REX_EXTERN(__imp__sub_825530A0);  // ranking: build the list
REX_EXTERN(__imp__sub_82A39CE8);  // title: tag team?
REX_EXTERN(__imp__sub_826D3320);  // Superstar: Universe record index, -1 if none
REX_EXTERN(__imp__sub_826D5118);  // #1 contenders: set (table, title, Superstar, place)

namespace {

constexpr u32 kRankingVtbl = 0x82023240;
constexpr u32 kContenders = 0xC750;  // in the Universe block
constexpr u32 kRankingHelpSet = 515;
constexpr u32 kButtonX = 45003, kEditLabel = 45409;  // button bar: X icon, the game's "EDIT"
constexpr u32 kUp = 1, kDown = 2, kA = 16, kB = 32, kY = 64, kX = 128;
constexpr u32 kContenderName = 948, kRowName = 1020;  // layout elements
constexpr u32 kListMasks = 0x8201AD80;  // per list direction: {previous, -, next, -}

struct RankEdit {
  u32 screen = 0;     // the layout screen being edited, 0 = not editing
  u32 cursor = 1;     // list entry
  bool held = false;  // the Superstar under the cursor moves with it
  u32 lit = 0;        // the element coloured, and its colour before
  u32 lit_rgba[4] = {};
  bool backed_up = false;
};
RankEdit g_rank;
u32 g_universe_menu = 0;  // the Universe menu object (sub_82545A70)

u32 RankObject(u32 screen) { return screen - 28; }
u32 RankCount(u32 r) { return std::min<u32>(bd::mem::load<u32>(r + 8852), 180); }
u32 RankId(u32 r, u32 i) { return bd::mem::load<u32>(r + 2368 + i * 32); }
u32 RankPage(u32 i) { return i <= 4 ? 0 : 1 + (i - 5) / 12; }

void Unlight() {
  if (g_rank.lit)
    for (u32 k = 0; k < 4; ++k)
      bd::mem::store<u32>(g_rank.lit + 184 + k * 4, g_rank.lit_rgba[k]);
  g_rank.lit = 0;
}

// The cursor's name in red (gold while held).
void Light(u32 r) {
  // The name's element: page 0's #1..#4 are elements 948..951, a list page's rows 1020..1031
  // (sub_82552A78; other screens of the layout show the same names, so not found by text).
  const u32 i = g_rank.cursor;
  const u32 id = i <= 4 ? kContenderName + i - 1 : kRowName + (i - 5) % 12;
  const u32 layout = bd::mem::load<u32>(r + 296);
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  const u32 count = layout ? bd::mem::load<u32>(layout + 24) : 0;
  const u32 found = array && id < count ? array + id * 240 : 0;
  const u32 text = found ? bd::mem::load<u32>(found + 200) : 0;
  const char *want = text ? bd::mem::try_at<const char>(text) : nullptr;
  static u32 s_logged = ~0u;
  if (g_rank.cursor != s_logged) {
    s_logged = g_rank.cursor;
    BD_INFO("[univers] ranking edit: cursor {} ({}) -> element 0x{:08X}", g_rank.cursor,
            want ? want : "?", found);
  }
  if (found != g_rank.lit) {
    Unlight();
    if (found) {
      for (u32 k = 0; k < 4; ++k)
        g_rank.lit_rgba[k] = bd::mem::load<u32>(found + 184 + k * 4);
      g_rank.lit = found;
    }
  }
  if (g_rank.lit) {
    // the game's red for a menu's chosen line (0.80, 0.08, 0.08), gold while held
    const float rgba[4] = {g_rank.held ? 1.0f : 0.8039f, g_rank.held ? 0.75f : 0.0784f,
                           g_rank.held ? 0.1f : 0.0784f, 1.0f};
    for (u32 k = 0; k < 4; ++k)
      bd::mem::store<float>(g_rank.lit + 184 + k * 4, rgba[k]);
  }
}

// Swaps list entries a and b (>= 1) in the saved ranking, then rebuilds the list.
void RankSwap(const PPCContext &in, u8 *base, u32 r, u32 a, u32 b) {
  const u32 n = RankCount(r), title = bd::mem::load<u32>(r + 8848);
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  if (!u || a == 0 || b == 0 || a >= n || b >= n)
    return;
  if (!g_rank.backed_up) {
    g_rank.backed_up = BackupSave("Before RANKINGS EDIT");
    if (!g_rank.backed_up) {
      BD_WARN("[univers] ranking edit: backup failed, nothing changed");
      return;
    }
  }
  std::vector<u32> order;
  for (u32 i = 1; i < n; ++i)
    order.push_back(RankId(r, i));
  std::swap(order[a - 1], order[b - 1]);
  if (order[0] != RankId(r, 1))
    Call(in, base, __imp__sub_826D5118, u + kContenders, title, order[0], 0);
  // The others' points: their values, high first, kept strictly decreasing from the bottom up.
  std::vector<u32> records, points;
  for (u32 i = 1; i < order.size(); ++i) {
    const int32_t index = int32_t(Call(in, base, __imp__sub_826D3320, order[i]));
    const u32 rec = index < 0 ? 0 : u + u32(index) * 112;
    records.push_back(rec);
    points.push_back(rec ? bd::mem::load<u16>(rec + title * 2) : 0);
  }
  std::sort(points.begin(), points.end(), std::greater<u32>());
  for (size_t i = points.size(); i-- > 0;)
    if (i + 1 < points.size() && points[i] <= points[i + 1])
      points[i] = points[i + 1] + 1;
  for (size_t i = 0; i < records.size(); ++i)
    if (records[i])
      bd::mem::store<u16>(records[i] + title * 2, u16(std::min<u32>(points[i], 998)));
  Call(in, base, __imp__sub_825530A0, r);
  BD_INFO("[univers] ranking edit: title {}, places {} and {} swapped", title, a, b);
}

void RankEditEnd() {
  Unlight();
  g_rank.screen = 0;
  g_rank.held = false;
}

// The ranking's button bar: X EDIT in a free place (logged once).
void RankEditPrompt() {
  static bool s_done = false;
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  for (u32 i = 0; records && i < count && i < 4096; ++i) {
    const u32 at = records + i * 20;
    if (bd::mem::load<u16>(at + 12) != kRankingHelpSet)
      continue;
    if (!s_done)
      BD_INFO("[univers] ranking: button bar set {}: {:04X} {:04X} {:04X} {:04X} {:04X} {:04X}",
              kRankingHelpSet, bd::mem::load<u16>(at), bd::mem::load<u16>(at + 2),
              bd::mem::load<u16>(at + 4), bd::mem::load<u16>(at + 6), bd::mem::load<u16>(at + 8),
              bd::mem::load<u16>(at + 10));
    s_done = true;
    for (u32 k = 0; k < 3; ++k)
      if (bd::mem::load<u16>(at + k * 4) == kButtonX)
        return;
    for (u32 k = 0; k < 3; ++k) {
      if (bd::mem::load<u16>(at + k * 4) != 0xFFFF)
        continue;
      bd::mem::store<u16>(at + k * 4, u16(kButtonX));
      bd::mem::store<u16>(at + k * 4 + 2, u16(kEditLabel));
      BD_INFO("[univers] ranking: X EDIT in the button bar (place {})", k);
      return;
    }
    return;
  }
  if (!s_done)
    BD_INFO("[univers] ranking: button bar set {} not found", kRankingHelpSet);
  s_done = true;
}

// Dev: the ranking layout's shown texts, when editing starts (logs/rank_layout.txt).
void DumpRankLayout(u32 r) {
  auto *state = REX_KERNEL_STATE();
  const u32 layout = bd::mem::load<u32>(r + 296);
  if (!layout || !state || !state->emulator())
    return;
  std::ofstream f(state->emulator()->user_data_root() / "logs" / "rank_layout.txt");
  const u32 array = bd::mem::load<u32>(layout + 8), count = bd::mem::load<u32>(layout + 24);
  for (u32 e = 0; e < count && e < 8192; ++e) {
    const u32 at = array + e * 240, text = bd::mem::load<u32>(at + 200);
    const char *t = text ? bd::mem::try_at<const char>(text) : nullptr;
    f << fmt::format("E{} hidden={} rgba={} {} {} {} num={} flags={:X} text={}\n", e,
                     bd::mem::load<u32>(at + 180), bd::mem::load<float>(at + 184),
                     bd::mem::load<float>(at + 188), bd::mem::load<float>(at + 192),
                     bd::mem::load<float>(at + 196), bd::mem::load<u32>(at + 220),
                     bd::mem::load<u32>(at + 228), t ? std::string(t, strnlen(t, 40)) : "-");
  }
}

}  // namespace

// The Universe menu's screens are made by sub_82545A70(menu): +260 MATCH CARDS, +264 RANKINGS (the
// ranking object R, vtable 0x820232C8, its layout screen at R+28), +268 ... (one object each).
REX_EXTERN(__imp__sub_82545A70);
REX_EXTERN(__imp__sub_82A341A0);  // a Superstar's brand byte k (record +24 + k; 3 = the Universe's)
REX_EXTERN(__imp__sub_826D3218);  // a Superstar in use (id, 1)
REX_EXTERN(__imp__sub_82A32618);  // Superstar: name

// Dev (wwe12_universe_probe): every Superstar's four brand bytes, to find the original brands.
void DumpBrands(const PPCContext &in, u8 *base) {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator())
    return;
  std::error_code ec;
  std::filesystem::create_directories(state->emulator()->user_data_root() / "logs", ec);
  std::ofstream f(state->emulator()->user_data_root() / "logs" / "brands.txt");
  for (u32 id = 0; id < 512; ++id) {
    if (!Call(in, base, __imp__sub_826D3218, id, 1))
      continue;
    const u32 name = Call(in, base, __imp__sub_82A32618, id);
    const char *n = name ? bd::mem::try_at<const char>(name) : nullptr;
    f << fmt::format("{} {} {} {} {} {}\n", id, Call(in, base, __imp__sub_82A341A0, id, 0),
                     Call(in, base, __imp__sub_82A341A0, id, 1),
                     Call(in, base, __imp__sub_82A341A0, id, 2),
                     Call(in, base, __imp__sub_82A341A0, id, 3), n ? n : "?");
  }
}

namespace {
void SetPromptLabel(u32 set, u32 k, u32 from, u32 to);
}

void Wwe12ForgetAddedRelations(const PPCContext &ctx, uint8_t *base);  // wwe12_superstar_mods.cpp

void Wwe12DiscordUniverseMenu();  // wwe12_discord.cpp (Rich Presence: a Universe match is over)
void FillGameHolder(u32 u);
void Twists(const PPCContext &x, u8 *base, u32 record, u32 places, u32 winner_side);  // ("ultimate" Universe)
void TeamSplitAfterMatch(const PPCContext &x, u8 *base, u32 record, u32 places, u32 winner_side);  // (2.0)
void ChaosMystery(const PPCContext &in, u8 *base, u32 rec);  // (two Money in the Bank briefcases, below)
// ("ultimate" Universe, 2026-11-13, at the end of the file: rivalry news, surprise returns, rematch clause, RIVALRY
// MATCH header)
bool UltimateBooking(const PPCContext &in, u8 *base, u32 booker, u32 i);  // (true: a match changed)
void UltimateBookingAfter(const PPCContext &in, u8 *base, u32 booker, u32 entry, u32 i);
void UltimateDaily(const PPCContext &x, u8 *base, u32 u, u32 day, bool first);
void UltimateReturnPlayed(u32 id);
bool UltimateRivalryHeader(const PPCContext &x, u8 *base, u32 a, u32 b);
bool UltimateWantsVs();      // the rivalry news are on (the "vs" lines are written)
bool UltimateHeaderOn();     // the RIVALRY MATCH header is on
void Show3Experiment(u32 u);  // (dev, at the end of the file)
void WeeklyNews(const PPCContext &in, u8 *base);  // (more news, below)
void AppendStats(const std::vector<std::string> &lines);
void Wwe12EncyclopediaNewMenu();

extern "C" REX_FUNC(sub_82545A70) {
  Wwe12DiscordUniverseMenu();
  // added Superstars without allies or rivals from the start, before any select screen (once each)
  Wwe12ForgetAddedRelations(ctx, base);
  DraftCheck(ctx, base);  // (a draft after the show's last match: its news)
  FlushNews(ctx, base);
  FillGameHolder(Call(ctx, base, __imp__sub_82683A30, 0));  // (two briefcases: one cashed in, the other's again)
  WeeklyNews(ctx, base);  // (more news: briefcase held long, long reigns, injured; once a day)
  Show3Experiment(Call(ctx, base, __imp__sub_82683A30, 0));  // (dev: a 4th weekly show)
  g_universe_menu = ctx.r3.u32;
  g_universe_menu_for_bar = ctx.r3.u32;
  Wwe12EncyclopediaNewMenu();
  if (Enabled())
    SetPromptLabel(9, 1, kGameBackText, kBackPlusStatsText);  // before the Universe's bars
  if (const u32 u = Enabled() ? Call(ctx, base, __imp__sub_82683A30, 0) : 0) {
    std::string week, ppv;
    for (u32 d = 0; d < 7; ++d)
      week += fmt::format(" {:02X}", bd::mem::load<u8>(u + 0xDE00 + d));
    for (u32 i = 0; i < 48; ++i)
      ppv += fmt::format("{}{:02X}", i % 4 ? "" : " ", bd::mem::load<u8>(u + 0xDDD0 + i));
    BD_INFO("[univers] calendar: weekdays{} | PPVs by month{}", week, ppv);
  }
  if (REXCVAR_GET(wwe12_universe_probe))
    DumpBrands(ctx, base);
  __imp__sub_82545A70(ctx, base);
}

// ---- a Superstar's page: CONTENDERS and STATISTICS pages (as WWE 2K14's, RB / LB) -------------
//
// The Universe menu M shows one panel at a time: M+288 = the panel shown, chosen from its list
// (sub_82544EE8: 0 MATCH CARDS +260, 1 SCHEDULE +276, 2 RANKINGS +264, 3 NEWS +280, 4 EDIT UNIVERSE
// +268, 5 EDIT TEAM +272, 6 EDIT BRAND +284); changing it = the old one's vtable +92 (hide,
// sub_82545070 with its chain at +256), M+288 = the new one, its vtable +88 (show, sub_82545008). On a
// Superstar's page (EDIT UNIVERSE's panel), RB / LB go to our pages and back: they show the RANKINGS
// panel (R = M+264), the four titles of the Superstar's show (R+2352 = show 0 / 1, refreshed as its own
// LB / RB do: sub_82552768, sub_82551CB8, sub_82551F48, sub_82552048), while the Superstar's page keeps
// the buttons (ours here). Each title's champion line (elements 842/854/866/881, their red copies
// 843/855/867/882 hidden) shows instead:
// - CONTENDERS: his place in that title's ranking (sub_826D2508), CHAMPION, or OFF when kept out
//   (§21); up / down choose a title, X turns it on / off;
// - STATISTICS: his reigns and weeks held (universe_stats.txt).
// The header (830, the show's name) shows the Superstar and the page. B goes back to his page.

REX_EXTERN(__imp__sub_825ACEC0);  // a Superstar's page: show it (page object; its vtable +88)
REX_EXTERN(__imp__sub_8258D240);  // the Superstar list: its row changed
REX_EXTERN(__imp__sub_82545070);  // Universe menu: hide a panel
REX_EXTERN(__imp__sub_82545008);  // Universe menu: show a panel
REX_EXTERN(__imp__sub_82552768);  // rankings: refresh (as its LB / RB)
REX_EXTERN(__imp__sub_82551CB8);
REX_EXTERN(sub_82551CB8);
REX_EXTERN(__imp__sub_82551F48);  // rankings: the show's four title names
REX_EXTERN(__imp__sub_82552048);  // rankings: the champions
REX_EXTERN(__imp__sub_826D2508);  // a title's ranking (view, title, out, max): count
REX_EXTERN(__imp__sub_826CC0B8);  // show: is this Superstar on it (show, id)


namespace {

constexpr u32 kPanelShown = 288, kRankingsPanel = 264;
constexpr u32 kTitleRowName[4] = {842, 854, 866, 881}, kTitleRowRed[4] = {843, 855, 867, 882};
constexpr u32 kHeaderName = 830;
// The pages' top, as WWE 2K14's: LB / RB (U+E00B / U+E00E; U+E00D is the left stick) and the
// page's name.
constexpr const char *kPageKeys = "\xEE\x80\x8B \xEE\x80\x8E   ";
constexpr u32 kLB = 0x100, kRB = 0x200;

struct SuperstarPages {
  u32 page = 0;    // 0 the game's page, 1 CONTENDERS, 2 STATISTICS
  u32 screen = 0;  // the Superstar's page
  u32 old_panel = 0;
  u32 id = 0, show = 0, row = 0;
  u32 titles[4] = {23, 23, 23, 23};
  std::string lines[4], header, name;
  u32 page_input = 2, menu_input = 0;  // the +224 of his page and of the Universe menu, before
  u32 list_row = 0, list_top = 0;  // the Superstar list's row and first row shown
  u32 menu_state = 0;              // the Universe menu's +296 (2: a panel's screen is open)
  struct Row {
    std::string label, value;
    bool section = false;  // a section's title (red, as in 2K14)
  };
  std::vector<Row> table;  // the STATISTICS page's rows
  u32 table_page = 1;      // its page of 12 rows (the rankings list's pages 1, 2)
  std::string top, subtitle;  // the table's top line (897) and, after LB / RB, the page's (898)
  bool global = false;        // the Universe's statistics (RANKINGS, Y), not a Superstar's
  bool options = false;       // UNIVERSE OPTIONS' panel (2.0): only the rows shown have their stripe, the chosen one
                              // its red stripe
  bool menu = false;          // (2.0) opened from the Universe menu's ENCYCLOPEDIA line, its buttons are there
  std::string menu_place;     // "(2 / 6)", the page's place in the encyclopedia's list
  u32 section = 0;            // their page: titles, champions, Money in the Bank, Royal Rumble
  u32 global_place = 0;       // RANKINGS' title place (R+56) before they opened
  // TITLES / CHAMPIONS: one title a table page, with the game's banner (its belt, R+8848 = the title)
  std::vector<u32> page_titles;
  std::vector<std::string> page_names, page_champs;
  std::vector<bool> page_banner;  // false for a tag title (its page has another layout: no belt)
  std::vector<u32> page_champ_ids;  // the champion's portrait (R+8900, read by sub_82552240)
  u32 global_champ = 512;           // RANKINGS' own R+8900 before they opened
  u32 global_title = 0;  // RANKINGS' title (R+8848) before they opened
};
SuperstarPages g_pages;

u32 PageText(u32 slot, const std::string &text) {  // guest strings of ours, 96 bytes each
  static u32 s_block = 0;
  if (!s_block)
    s_block = REX_KERNEL_MEMORY()->SystemHeapAlloc(8 * 96, 0x10);
  if (!s_block)
    return 0;
  const u32 at = s_block + slot * 96;
  std::memset(bd::mem::at<char>(at), 0, 96);
  std::memcpy(bd::mem::at<char>(at), text.data(), std::min<size_t>(text.size(), 95));
  return at;
}

// Changing the panel shown, as the Universe menu does.
void SetPanel(const PPCContext &in, u8 *base, u32 panel) {
  const u32 m = g_universe_menu, old = bd::mem::load<u32>(m + kPanelShown);
  if (old == panel || !panel)
    return;
  if (old)
    Call(in, base, __imp__sub_82545070, old);
  bd::mem::store<u32>(m + kPanelShown, panel);
  Call(in, base, __imp__sub_82545008, panel);
}

// EDIT UNIVERSE's Superstar list (screen, vtable 0x82027970) is its panel's +412 (its screen +28,
// then +384). Its rows scroll with an object at +1760 ({+0 row in the window, +4 first row shown,
// +8 rows shown, +12 rows, +16 wrap}, sub_8254DE48 moves it); showing the panel again starts it at
// the top: its row and first row are kept and put back, then its "row changed" (vtable +80,
// sub_8258D240, nothing moved: +88 = 0) makes that row's Superstar the current one again
// (sub_82DEA390) and draws the header.
constexpr u32 kSuperstarList = 412, kListScroll = 1760;
// The Universe menu's +296: 2 while a panel's own screen is open (here the Superstar list): the
// menu takes the buttons back when it closes. Showing a panel sets it to 0: it is put back.
constexpr u32 kMenuState = 296;

// RANKINGS had two pages (R+2352: 0 RAW, 1 SmackDown; its LB and RB both flip it, sub_82553848). A page more for each
// created show of a brand of its own (wwe12_universe_brand_titles): R+2352 stays 1 and the calls that ask for "show 0 or
// 1" (known by their return addresses) get that show instead.
int g_rank_show = -1;           // the created show RANKINGS shows, -1 = the game's page
bool g_rank_show_off = false;   // (the statistics' table borrows RAW's / SmackDown's rows)
std::vector<u32> OwnBrandShows(u32 u) {  // one a brand
  std::vector<u32> shows;
  std::set<u32> brands;
  for (u32 k = kFirstCreatedShow; u && BrandTitlesOn() && k <= kLastCreatedShow; ++k)
    if (const u32 b = OwnBrand(u, k); b != kNoBrand && brands.insert(b).second)
      shows.push_back(k);
  return shows;
}
int RankShow() {
  if (g_rank_show < 0 || g_rank_show_off || !BrandTitlesOn() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return -1;
  return g_rank_show;
}

// The Superstar's show (0 / 1, the RANKINGS panel's two, or his brand's own) and its four titles; his place in each.
void ReadSuperstar(const PPCContext &in, u8 *base) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800, titles = view + 0x200;
  Call(x, base, __imp__sub_826CDC48, view);
  g_pages.show = 0;
  const u32 brand = Call(x, base, __imp__sub_826D2B50, g_pages.id), u = UniverseBlock(x, base);
  for (u32 k = 0; k < 2; ++k) {
    const u32 show = Call(x, base, __imp__sub_826CCB88, view, k);
    if (show && bd::mem::load<u32>(show) && Call(x, base, __imp__sub_826CC0B8, show, brand)) {
      g_pages.show = k;
      break;
    }
  }
  for (const u32 k : OwnBrandShows(u))
    if (OwnBrand(u, k) == brand)
      g_pages.show = k;
  const u32 show = Call(x, base, __imp__sub_826CCB88, view, g_pages.show);
  for (u32 i = 0; i < 4; ++i)
    bd::mem::store<u32>(titles + i * 4, 23);
  if (show && bd::mem::load<u32>(show))
    Call(x, base, __imp__sub_826CC180, show, titles);
  for (u32 i = 0; i < 4; ++i)
    g_pages.titles[i] = bd::mem::load<u32>(titles + i * 4);
  Call(x, base, __imp__sub_826CE098, view);
}

// His place in a title's ranking: 0 champion, n, or -1 not in it.
int RankOf(const PPCContext &in, u8 *base, u32 title) {
  static u32 s_out = 0;
  if (!s_out)
    s_out = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  if (!s_out || title >= 23)
    return -1;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, title, s_out, 180), 180);
  Call(x, base, __imp__sub_826CE098, view);
  for (u32 i = 0; i < n; ++i)
    for (u32 k = 0; k < 5; ++k)  // a team's members are +0..+16
      if (bd::mem::load<u32>(s_out + i * 32 + k * 4) == g_pages.id)
        return int(i);
  return -1;
}

void BuildLines(const PPCContext &in, u8 *base) {
  static const char *const kPage[2][5] = {
      {"CHAMPIONSHIPS", "CHAMPIONNATS", "TITEL", "CAMPEONATOS", "TITOLI"},
      {"STATISTICS", "STATISTIQUES", "STATISTIKEN", "ESTAD\xC3\x8DSTICAS", "STATISTICHE"}};
  static const char *const kRank[5] = {"RANK %d", "RANG %d", "RANG %d", "PUESTO %d", "POSIZIONE %d"};
  static const char *const kChampion[5] = {"CHAMPION", "CHAMPION", "CHAMPION", "CAMPE\xC3\x93N",
                                           "CAMPIONE"};
  static const char *const kHeld[5] = {"HELD %u - %u WEEK(S)", "D\xC3\x89TENU %u - %u SEMAINE(S)",
                                       "GEHALTEN %u - %u WOCHE(N)", "%u VECES - %u SEMANA(S)",
                                       "DETENUTO %u - %u SETTIMANA/E"};
  const u32 lang = CurrentLang();
  const u32 name = Call(in, base, __imp__sub_82A32618, g_pages.id);
  const char *n = name ? bd::mem::try_at<const char>(name) : nullptr;
  g_pages.name = n ? n : "";
  g_pages.header = std::string(kPageKeys) + kPage[g_pages.page == 1 ? 0 : 1][lang];
  LoadContenders();
  const u32 mask = g_contenders.count(g_pages.id) ? g_contenders[g_pages.id] : 0;
  u32 reigns[23] = {}, weeks[23] = {};
  if (g_pages.page == 2) {
    const u32 u = Call(in, base, __imp__sub_82683A30, 0);
    const u32 now = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
    for (const Reign &r : LoadReigns())
      if (r.holder == g_pages.id && r.title < 23) {
        ++reigns[r.title];
        const u32 to = r.to_day == ~0u ? now : r.to_day;
        weeks[r.title] += (to > r.from_day ? to - r.from_day : 0) / 7;
      }
  }
  for (u32 i = 0; i < 4; ++i) {
    u32 t = g_pages.titles[i];
    if (t < 23 && !Call(in, base, __imp__sub_82A39EF8, g_pages.id, t, 1))
      t = 23;  // not his kind of title (a Divas title for a man): "-", as in 2K14
    char buffer[96] = "-";
    if (t < 23 && g_pages.page == 1) {
      if ((mask >> i) & 1) {
        const u32 off = GameText(in, base, kOffText);
        const char *o = off ? bd::mem::try_at<const char>(off) : nullptr;
        std::snprintf(buffer, sizeof(buffer), "%s", o ? o : "OFF");
      } else {
        const int rank = RankOf(in, base, t);
        if (rank == 0)
          std::snprintf(buffer, sizeof(buffer), "%s", kChampion[lang]);
        else if (rank > 0)
          std::snprintf(buffer, sizeof(buffer), kRank[lang], rank);
      }
    } else if (t < 23 && g_pages.page == 2) {
      std::snprintf(buffer, sizeof(buffer), kHeld[lang], reigns[t], weeks[t]);
    }
    g_pages.lines[i] = buffer;
  }
}

// Our texts on the RANKINGS panel, every frame (the game may draw it again).
void ApplyPage(u32 r) {
  const u32 layout = r ? bd::mem::load<u32>(r + 296) : 0;
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  if (!array || bd::mem::load<u32>(layout + 24) <= 887)
    return;
  const auto set = [&](u32 e, u32 text) {
    const u32 at = array + e * 240;
    bd::mem::store<u32>(at + 200, text);
    bd::mem::store<u32>(at + 228, bd::mem::load<u32>(at + 228) & ~0x10u);  // a text, not a number
  };
  set(kHeaderName, PageText(4, g_pages.header));
  for (u32 i = 0; i < 4; ++i) {
    const u32 text = PageText(i, g_pages.lines[i]);
    const bool chosen = g_pages.page == 1 && i == g_pages.row;
    const float rgba[4] = {chosen ? 0.8039f : 1.0f, chosen ? 0.0784f : 1.0f,
                           chosen ? 0.0784f : 1.0f, 1.0f};
    for (u32 e : {kTitleRowName[i], kTitleRowRed[i]}) {  // the line and its copy (the one seen)
      set(e, text);
      for (u32 k = 0; k < 4; ++k)
        bd::mem::store<float>(array + e * 240 + 184 + k * 4, rgba[k]);
    }
  }
}

// ---- the STATISTICS page: a table on the rankings' list page -----------------------------------
//
// A title's ranking (RANKINGS, then A) is opened by its screen's sub_82553770 (R+28; R+56 = the
// title's place) and closed by sub_82552D40 (its B); its list pages (R+56 = page >= 1, R+60 =
// pages) draw 12 rows (sub_82552CE8): name 1020 + k, number 1032 + k, last week's 1044 + k (numbers
// in +220 with flag 0x10 of +228; texts in +200 without it). The page shows our rows instead, as
// WWE 2K14's STATISTICS: sections (TITLES, ROYAL RUMBLE, WRESTLEMANIA, MONEY IN THE BANK) and
// their lines, two columns. Its top: 897 the page's name, 898 / 899 the columns' names (cleared),
// 911 / 912 the champion's label and name (the Superstar's), 913-915 his portrait (hidden).

REX_EXTERN(__imp__sub_82553770);  // a title's ranking: open (its screen)
REX_EXTERN(__imp__sub_82552D40);  // a title's ranking: close (its screen)
REX_EXTERN(__imp__sub_82552240);  // a title's ranking: its top (R)
REX_EXTERN(__imp__sub_82552910);  // a title's ranking: its belt's image (R)

constexpr u32 kTableRows = 12, kRowLabel = 1020, kRowHeld = 1032, kRowTotal = 1044;

// UNIVERSE HISTORY (2.0): the statistics' new sections (SEASONS, RECORDS) and the Superstar's wins / losses
struct HistoryWords {
  const char *seasons, *year, *so_far, *records, *most_reigns, *longest_reign, *most_weeks, *most_wins,
      *longest_streak, *triple_crown, *grand_slam, *matches, *wins_losses, *win_rate;
};
// (2.0, as WWE '13) the pages' order: logical kinds 0 TITLES, 6 RANKINGS, 7 SHOWS, 1 FORMER CHAMPIONS, 8 HISTORIC
// STATS, 2 MONEY IN THE BANK, 3 ROYAL RUMBLE, 4 SEASONS, 5 RECORDS; 9 LAST MATCHES (match history) after SHOWS
// (2.0) and 10 TOURNAMENTS (the brackets, the Kings of the Ring) after it
// (2.0, UNIVERSE ENCYCLOPEDIA) 9 is PAST SHOWS now, 1 the titles' whole history; 12 TOP STORIES, 11 HEAD TO HEAD,
// 13 SLAMMY AWARDS (wwe12_universe_history.h)
constexpr u32 kGlobalOrder[] = {0, 6, 7, 9, 12, 10, 1, 8, 2, 3, 4, 5, 11, 13};
constexpr u32 kGlobalPages = 14;
struct History13Words {
  const char *rankings, *times_ranking, *weeks_ranking, *shows, *ppvs, *historic, *career, *years_months;
};
const History13Words &H13Words() {
  static const History13Words kWords[5] = {
      {"TITLE RANKINGS", "TIMES WON - RANKING", "WEEKS HELD - RANKING", "SHOWS", "PPVs", "HISTORIC STATS",
       "TIME ACTIVE", "%s YEAR(S) %s MONTH(S)"},
      {"CLASSEMENT DES TITRES", "NB DE FOIS REMPORT\xC3\x89 - CLASSEMENT", "NB DE SEMAINES D\xC3\x89TENU - CLASSEMENT",
       "SHOWS", "PPV", "STATS HISTORIQUES", "DUR\xC3\x89" "E D'ACTIVIT\xC3\x89", "%s AN(S) %s MOIS"},
      {"TITEL-RANGLISTEN", "ANZAHL GEWONNEN - RANGLISTE", "WOCHEN GEHALTEN - RANGLISTE", "SHOWS", "PPVs",
       "HISTORISCHE STATISTIKEN", "AKTIVE ZEIT", "%s JAHR(E) %s MONAT(E)"},
      {"CLASIFICACI\xC3\x93N DE T\xC3\x8DTULOS", "VECES GANADO - CLASIFICACI\xC3\x93N",
       "SEMANAS CON EL T\xC3\x8DTULO - CLASIFICACI\xC3\x93N", "SHOWS", "PPV", "ESTAD\xC3\x8DSTICAS HIST\xC3\x93RICAS",
       "TIEMPO EN ACTIVO", "%s A\xC3\x91O(S) %s MES(ES)"},
      {"CLASSIFICHE DEI TITOLI", "VOLTE VINTO - CLASSIFICA", "SETTIMANE DETENUTO - CLASSIFICA", "SHOW", "PPV",
       "STATISTICHE STORICHE", "TEMPO IN ATTIVIT\xC3\x80", "%s ANNO/I %s MESE/I"}};
  return kWords[CurrentLang()];
}
const HistoryWords &HWords() {
  static const HistoryWords kWords[5] = {
      {"SEASONS", "YEAR %s", "SO FAR", "RECORDS", "MOST TITLE REIGNS", "LONGEST REIGN", "MOST WEEKS AS CHAMPION",
       "MOST WINS", "LONGEST WIN STREAK", "TRIPLE CROWN", "GRAND SLAM", "MATCHES", "WINS - LOSSES", "WIN RATE"},
      {"SAISONS", "ANN\xC3\x89" "E %s", "EN COURS", "RECORDS", "PLUS DE R\xC3\x88GNES", "PLUS LONG R\xC3\x88GNE",
       "PLUS DE SEMAINES CHAMPION", "PLUS DE VICTOIRES", "PLUS LONGUE S\xC3\x89RIE DE VICTOIRES", "TRIPLE COURONNE",
       "GRAND CHELEM", "MATCHS", "VICTOIRES - D\xC3\x89" "FAITES", "TAUX DE VICTOIRE"},
      {"SAISONS", "JAHR %s", "BISHER", "REKORDE", "MEISTE TITELREGENTSCHAFTEN", "L\xC3\x84NGSTE REGENTSCHAFT",
       "MEISTE WOCHEN ALS CHAMPION", "MEISTE SIEGE", "L\xC3\x84NGSTE SIEGESSERIE", "TRIPLE CROWN", "GRAND SLAM",
       "MATCHES", "SIEGE - NIEDERLAGEN", "SIEGQUOTE"},
      {"TEMPORADAS", "A\xC3\x91O %s", "EN CURSO", "R\xC3\x89" "CORDS", "M\xC3\x81S REINADOS", "REINADO M\xC3\x81S LARGO",
       "M\xC3\x81S SEMANAS DE CAMPE\xC3\x93N", "M\xC3\x81S VICTORIAS", "RACHA DE VICTORIAS M\xC3\x81S LARGA",
       "TRIPLE CORONA", "GRAND SLAM", "COMBATES", "VICTORIAS - DERROTAS", "\xC3\x89XITO"},
      {"STAGIONI", "ANNO %s", "IN CORSO", "RECORD", "PI\xC3\x99 REGNI", "REGNO PI\xC3\x99 LUNGO",
       "PI\xC3\x99 SETTIMANE DA CAMPIONE", "PI\xC3\x99 VITTORIE", "STRISCIA DI VITTORIE PI\xC3\x99 LUNGA",
       "TRIPLA CORONA", "GRAND SLAM", "INCONTRI", "VITTORIE - SCONFITTE", "PERCENTUALE VITTORIE"}};
  return kWords[CurrentLang()];
}

struct StatWords {
  const char *titles, *held, *weeks, *total, *rumble, *singles, *wins, *entries, *mania, *matches,
      *main_events, *win_rate, *mitb, *cash_rate, *page, *kinds[4];
};
const StatWords &Words() {
  static const StatWords kWords[5] = {
      {"TITLES", "HELD", "WEEKS", "TOTAL", "ROYAL RUMBLE", "WINS", "WINS", "ENTRIES", "WRESTLEMANIA",
       "MATCHES", "MAIN EVENTS", "WIN RATE", "MONEY IN THE BANK", "WIN RATE AFTER CASH-IN",
       "STATISTICS", {"MAJOR", "MINOR", "TAG", "DIVA"}},
      {"TITRES", "D\xC3\x89TENU", "SEMAINES", "TOTAL", "ROYAL RUMBLE", "VICTOIRES", "VICTOIRES",
       "PARTICIPATIONS", "WRESTLEMANIA", "PARTICIPATIONS", "MAIN EVENT", "TAUX DE VICTOIRE",
       "MONEY IN THE BANK", "TAUX DE VICTOIRE APR\xC3\x88S CASH-IN", "STATISTIQUES",
       {"MAJEUR", "MINEUR", "TAG", "DIVA"}},
      {"TITEL", "GEHALTEN", "WOCHEN", "GESAMT", "ROYAL RUMBLE", "SIEGE", "SIEGE", "TEILNAHMEN",
       "WRESTLEMANIA", "MATCHES", "MAIN EVENTS", "SIEGQUOTE", "MONEY IN THE BANK",
       "SIEGQUOTE NACH CASH-IN", "STATISTIKEN", {"MAJOR", "MINOR", "TAG", "DIVA"}},
      {"T\xC3\x8DTULOS", "VECES", "SEMANAS", "TOTAL", "ROYAL RUMBLE", "VICTORIAS", "VICTORIAS",
       "PARTICIPACIONES", "WRESTLEMANIA", "COMBATES", "EVENTO PRINCIPAL", "\xC3\x89XITO",
       "MONEY IN THE BANK", "\xC3\x89XITO TRAS CANJEAR", "ESTAD\xC3\x8DSTICAS",
       {"MAYOR", "MENOR", "PAREJAS", "DIVA"}},
      {"TITOLI", "DETENUTO", "SETTIMANE", "TOTALE", "ROYAL RUMBLE", "VITTORIE", "VITTORIE",
       "PARTECIPAZIONI", "WRESTLEMANIA", "INCONTRI", "MAIN EVENT", "PERCENTUALE VITTORIE",
       "MONEY IN THE BANK", "VITTORIE DOPO IL CASH-IN", "STATISTICHE",
       {"MAGGIORE", "MINORE", "TAG", "DIVA"}}};
  return kWords[CurrentLang()];
}

void AppendLastMatches(const PPCContext &ctx, u8 *base, u32 now);  // (defined after the match history's loader)

// (2.0, the encyclopedia) what the player chose to see
namespace hist = wwe12::history;
struct HistoryChoice {
  hist::ShowFilter filter;       // PAST SHOWS
  u32 a = kNobody, b = kNobody;  // HEAD TO HEAD: the two chosen (none: the most frequent pairs)
  u32 duel = kNobody;            // a Superstar's STATISTICS: his opponent (none: his own pages)
} g_hist;

// The Superstar's lines, from universe_stats.txt.
void BuildTable(const PPCContext &in, u8 *base) {
  const StatWords &w = Words();
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  const u32 now = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  u32 reigns[23] = {}, weeks[23] = {};
  for (const Reign &r : LoadReigns())
    if (r.holder == g_pages.id && r.title < 23) {
      ++reigns[r.title];
      const u32 to = r.to_day == ~0u ? now : r.to_day;
      weeks[r.title] += (to > r.from_day ? to - r.from_day : 0) / 7;
    }
  const MatchStats m = LoadMatchStats(g_pages.id);
  const auto num = [](u32 v) { return std::to_string(v); };
  const auto rate = [](u32 won, u32 of) {
    return of ? std::to_string(won * 100 / of) + "%" : std::string("0%");
  };
  auto &t = g_pages.table;
  t.clear();
  const auto two = [](const std::string &a, const std::string &b) { return a + "  -  " + b; };
  // (the right column's header kept short: "HELD - WEEKS" was squeezed, user's test of 2026-12-01)
  static const char *const kHeldWeeks[5] = {"TIMES-WKS", "FOIS-SEM", "MAL-WO", "VECES-SEM", "VOLTE-SET"};
  t.push_back({w.titles, kHeldWeeks[CurrentLang()], true});
  u32 all_reigns = 0, all_weeks = 0;
  for (u32 i = 0; i < 4; ++i) {
    const u32 title = g_pages.titles[i];
    std::string name = w.kinds[i];
    if (title < 23) {
      const u32 n = Call(in, base, __imp__sub_826D2C30, title);
      const char *s = n ? bd::mem::try_at<const char>(n) : nullptr;
      name += std::string("  ") + (s ? s : "");
    }
    const bool his = title < 23 && Call(in, base, __imp__sub_82A39EF8, g_pages.id, title, 1);
    t.push_back({name, his ? two(num(reigns[title]), num(weeks[title])) : "--"});
  }
  for (u32 title = 0; title < 23; ++title) {
    all_reigns += reigns[title];
    all_weeks += weeks[title];
  }
  t.push_back({w.total, two(num(all_reigns), num(all_weeks))});
  {  // (2.0, UNIVERSE HISTORY) wins - losses, from the "res <id> <won> <day>" lines (a match with a winner, no Rumble)
    const HistoryWords &h = HWords();
    u32 wins = 0, losses = 0;
    std::ifstream f(StatsFile());
    std::string line;
    u32 id = 0, won = 0, d = 0;
    while (std::getline(f, line))
      if (std::sscanf(line.c_str(), "res %u %u %u", &id, &won, &d) == 3 && id == g_pages.id && d <= now)
        (won ? wins : losses) += 1;
    t.push_back({h.matches, w.total, true});
    t.push_back({h.wins_losses, two(num(wins), num(losses))});
    t.push_back({h.win_rate, rate(wins, wins + losses)});
    // (as WWE '13) time active: from his first match noted to today (a year = 336 days, a month = 28)
    u32 first = ~0u;
    {
      std::ifstream g(StatsFile());
      while (std::getline(g, line))
        if (std::sscanf(line.c_str(), "res %u %u %u", &id, &won, &d) == 3 && id == g_pages.id && d < first)
          first = d;
    }
    const u32 active = first == ~0u || now < first ? 0 : now - first;
    // (on the left: the right column squeezes long text, user's test of 2026-12-01)
    t.push_back({std::string(H13Words().career) + ":  " +
                     (first == ~0u ? std::string("--")
                                   : Format(H13Words().years_months, num(active / 336), num(active % 336 / 28))),
                 ""});
  }
  t.push_back({w.rumble, w.total, true});
  t.push_back({w.wins, num(m.rumble_wins)});
  t.push_back({w.entries, num(m.rumble_entries)});
  t.push_back({w.mania, w.total, true});
  t.push_back({w.matches, num(m.mania_matches)});
  t.push_back({w.main_events, num(m.mania_main_events)});
  t.push_back({w.wins, num(m.mania_wins)});
  t.push_back({w.win_rate, rate(m.mania_wins, m.mania_matches)});
  t.push_back({w.mitb, w.total, true});
  t.push_back({w.wins, num(m.mitb_wins)});
  t.push_back({w.cash_rate, rate(m.cash_in_wins, m.cash_ins)});
  {  // (2.0) King of the Ring: his crowns ("kotr <id> <day>")
    u32 crowns = 0, id = 0, d = 0;
    std::ifstream f(StatsFile());
    std::string line;
    while (std::getline(f, line))
      if (std::sscanf(line.c_str(), "kotr %u %u", &id, &d) == 2 && id == g_pages.id && d <= now)
        ++crowns;
    t.push_back({"KING OF THE RING", w.total, true});
    t.push_back({w.wins, num(crowns)});
  }
  AppendLastMatches(in, base, now);  // (2.0) on their own pages: LAST MATCHES, HEAD TO HEAD
  g_pages.top = g_pages.name;
  g_hist.duel = kNobody;
  hist::World keys;
  keys.lang = int(CurrentLang());
  g_pages.subtitle = std::string(w.page) + "   \xEE\x80\x89 " + hist::T(keys, hist::kHeadToHead);
}

// ---- the Universe's statistics, as WWE 2K14's WWE.com > STATISTICS (RANKINGS, then Y) ------------
//
// The same table as a Superstar's STATISTICS (a title's ranking page with our rows), four pages with
// LB / RB: TITLES (per title: most reigns, most weeks held), CHAMPIONS (per title: the champion and
// the former ones, weeks held), MONEY IN THE BANK (the briefcase's holder, the former winners and
// their cash-in), ROYAL RUMBLE (the winners and their WrestleMania match). From universe_stats.txt:
// what happened since the statistics are kept.

struct GlobalWords {
  const char *champions, *most_reigns, *most_weeks, *champion, *former, *holder, *winners, *won,
      *lost, *wm_rate, *nobody, *weeks, *total_reigns;
};
const GlobalWords &GWords() {
  static const GlobalWords kWords[5] = {
      {"CHAMPIONS", "MOST REIGNS", "MOST WEEKS HELD", "CHAMPION", "FORMER CHAMPIONS", "HOLDER",
       "PREVIOUS WINNERS", "WON", "LOST", "WRESTLEMANIA WIN RATE", "NOBODY YET", "WEEKS",
       "TOTAL REIGNS"},
      {"CHAMPIONS", "NB DE FOIS REMPORT\xC3\x89", "NB DE SEMAINES D\xC3\x89TENU", "CHAMPION",
       "ANCIENS CHAMPIONS", "D\xC3\x89TENTEUR", "VAINQUEURS PR\xC3\x89" "C\xC3\x89" "DENTS", "GAGN\xC3\x89",
       "PERDU", "TAUX DE VICTOIRE WRESTLEMANIA", "PERSONNE POUR L'INSTANT", "SEMAINES",
       "R\xC3\x88GNES AU TOTAL"},
      {"CHAMPIONS", "MEISTE REGENTSCHAFTEN", "MEISTE WOCHEN", "CHAMPION", "FR\xC3\x9CHERE CHAMPIONS",
       "INHABER", "FR\xC3\x9CHERE SIEGER", "GEWONNEN", "VERLOREN", "SIEGQUOTE WRESTLEMANIA",
       "NOCH NIEMAND", "WOCHEN", "REGENTSCHAFTEN INSGESAMT"},
      {"CAMPEONES", "M\xC3\x81S REINADOS", "M\xC3\x81S SEMANAS", "CAMPE\xC3\x93N",
       "CAMPEONES ANTERIORES", "PORTADOR", "GANADORES ANTERIORES", "GAN\xC3\x93", "PERDI\xC3\x93",
       "\xC3\x89XITO EN WRESTLEMANIA", "NADIE A\xC3\x9AN", "SEMANAS", "REINADOS EN TOTAL"},
      {"CAMPIONI", "PI\xC3\x99 REGNI", "PI\xC3\x99 SETTIMANE", "CAMPIONE", "EX CAMPIONI", "DETENTORE",
       "VINCITORI PRECEDENTI", "VINTO", "PERSO", "VITTORIE A WRESTLEMANIA", "ANCORA NESSUNO",
       "SETTIMANE", "REGNI IN TOTALE"}};
  return kWords[CurrentLang()];
}

std::string NameOf(const PPCContext &in, u8 *base, u32 id) {
  if (id >= 512)
    return "--";
  const u32 n = Call(in, base, __imp__sub_82A32618, id);
  const char *t = n ? bd::mem::try_at<const char>(n) : nullptr;
  return t ? t : "?";
}

std::string TitleName(const PPCContext &in, u8 *base, u32 title) {
  const u32 n = Call(in, base, __imp__sub_826D2C30, title);
  const char *t = n ? bd::mem::try_at<const char>(n) : nullptr;
  return t ? t : "?";
}

struct Event {
  std::string kind;
  u32 id, a, b, day;
};
std::vector<Event> LoadEvents() {
  std::vector<Event> events;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    char kind[16] = {};
    u32 v[4] = {};
    const int n = std::sscanf(line.c_str(), "%15s %u %u %u %u", kind, &v[0], &v[1], &v[2], &v[3]);
    if (n < 3)
      continue;
    const std::string k = kind;
    if (k == "rumble" && n >= 4)
      events.push_back({k, v[0], v[1], 0, v[2]});
    else if (k == "mania" && n >= 5)
      events.push_back({k, v[0], v[1], v[2], v[3]});
    else if (k == "mitb" || k == "wmitb")  // (the women's briefcase, 2.0)
      events.push_back({"mitb", v[0], 0, 0, v[1]});
    else if (k == "cashin" && n >= 4)
      events.push_back({k, v[0], v[1], 0, v[2]});
  }
  return events;
}

// (2.0, match history) the "match" lines (written after each Universe match since 2.0), oldest first
struct MatchRecord {
  u32 day = 0, show = 0, n = 0, type = 0, title = 255, winner = 255;  // winner: the winning side, 255 a draw
  std::vector<std::pair<u32, u32>> who;  // {id, side}; a Royal Rumble: its winner alone
  bool rumble() const { return who.size() == 1; }
};
std::vector<MatchRecord> LoadMatches(u32 now) {
  std::vector<MatchRecord> matches;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("match ", 0) != 0)
      continue;
    std::istringstream s(line.substr(6));
    MatchRecord m;
    if (!(s >> m.day >> m.show >> m.n >> m.type >> m.title >> m.winner) || m.day > now)
      continue;
    std::string pair;
    while (s >> pair) {
      u32 id = 0, side = 0;
      if (std::sscanf(pair.c_str(), "%u:%u", &id, &side) == 2 && id < 512)
        m.who.push_back({id, side});
    }
    if (!m.who.empty())
      matches.push_back(std::move(m));
  }
  return matches;
}

struct MatchWords {
  const char *last_matches, *def, *won, *lost, *draw, *title, *head_to_head, *none;
};
const MatchWords &MWords() {
  static const MatchWords kWords[5] = {
      {"LAST MATCHES", "DEF.", "W", "L", "DRAW", "TITLE", "HEAD TO HEAD", "NO MATCH YET"},
      {"DERNIERS MATCHS", "D\xC3\x89" "F.", "V", "D", "NUL", "TITRE", "FACE \xC3\x80 FACE", "AUCUN MATCH POUR L'INSTANT"},
      {"LETZTE MATCHES", "BESIEGT", "S", "N", "UNENT.", "TITEL", "DIREKTER VERGLEICH", "NOCH KEIN MATCH"},
      {"\xC3\x9ALTIMOS COMBATES", "VENCE A", "V", "D", "EMPATE", "T\xC3\x8DTULO", "CARA A CARA",
       "NING\xC3\x9AN COMBATE A\xC3\x9AN"},
      {"ULTIMI INCONTRI", "BATTE", "V", "S", "PARI", "TITOLO", "TESTA A TESTA", "NESSUN INCONTRO ANCORA"}};
  return kWords[CurrentLang()];
}

// A side's names ("A & B"); kept short when the row would be squeezed: the first name and "+n".
std::string SideNames(const PPCContext &in, u8 *base, const std::vector<u32> &ids, bool short_form) {
  std::string s;
  if (short_form && ids.size() > 1)
    return NameOf(in, base, ids[0]) + " +" + std::to_string(ids.size() - 1);
  for (const u32 id : ids)
    s += (s.empty() ? "" : " & ") + NameOf(in, base, id);
  return s;
}

// The show and its date: "RAW - MAY WEEK 3" (and the year when it is not this one).
std::string MatchDate(const PPCContext &in, u8 *base, u32 u, u32 day, u32 show, u32 now) {
  std::string s = ShowName(u, show) + "  -  " + MonthName(in, base, day / 28 % 12) + " " + CWords().week + " " +
                  std::to_string(day / 7 % 4 + 1);
  if (day / 336 != now / 336)
    s += "  -  " + Format(HWords().year, std::to_string(day / 336 + 1));
  return s;
}


// ---- the Universe's encyclopedia (2.0; wwe12_universe_history.h works the pages out of universe_stats.txt) ----------
std::string MatchTypeName(const PPCContext &in, u8 *base, u32 type);

struct HistoryView {
  hist::World w;
  hist::Timeline t;
  u32 u = 0;
};

// (in, base: used while the view lives)
void LoadHistory(const PPCContext &in, u8 *base, HistoryView &h) {
  h.u = Call(in, base, __imp__sub_82683A30, 0);
  hist::World &w = h.w;
  w.now = h.u ? bd::mem::load<u32>(h.u + kUniverseDay) : 0;
  w.lang = int(CurrentLang());
  const u32 u = h.u, now = w.now;
  const auto names = std::make_shared<std::map<u32, std::string>>();
  w.name = [&in, base, names](u32 id) {
    const auto it = names->find(id);
    return it != names->end() ? it->second : names->emplace(id, NameOf(in, base, id)).first->second;
  };
  w.title = [&in, base](u32 t) { return TitleName(in, base, t); };
  w.show = [u](u32 show) { return u && show <= 22 ? ShowName(u, show) : std::string("?"); };
  w.type = [&in, base](u32 t) { return MatchTypeName(in, base, t); };
  w.date = [&in, base, now](u32 day) {
    std::string s = MonthName(in, base, day / 28 % 12) + " " + CWords().week + " " + std::to_string(day / 7 % 4 + 1);
    if (day / 336 != now / 336)
      s += "  -  " + Format(HWords().year, std::to_string(day / 336 + 1));
    return s;
  };
  w.woman = [&in, base](u32 id) { return Call(in, base, __imp__sub_82A32DB8, id) != 0; };
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800, out = view + 0x200;
  Call(x, base, __imp__sub_826CDC48, view);
  for (u32 k = 0; k < 2; ++k) {
    const u32 show = Call(x, base, __imp__sub_826CCB88, view, k);
    if (!show || !bd::mem::load<u32>(show))
      continue;
    for (u32 i = 0; i < 4; ++i)
      bd::mem::store<u32>(out + i * 4, 23);
    Call(x, base, __imp__sub_826CC180, show, out);
    for (u32 i = 0; i < 4; ++i)
      if (const u32 t = bd::mem::load<u32>(out + i * 4); t < 23) {
        if (std::find(w.titles.begin(), w.titles.end(), t) == w.titles.end())
          w.titles.push_back(t);
        if (i == 0)
          w.majors.insert(t);
      }
  }
  Call(x, base, __imp__sub_826CE098, view);
  std::ifstream f(StatsFile());
  h.t.Load(f, now);
  for (const hist::Event &e : h.t.events)
    if (e.kind == hist::Event::kTitle && e.a < 23 && std::find(w.titles.begin(), w.titles.end(), e.a) == w.titles.end())
      w.titles.push_back(e.a);
  for (const u32 t : w.titles) {
    std::array<u32, 2> who{hist::kNoOne, hist::kNoOne};
    for (u32 place = 0; place < 2; ++place)
      if (const u32 id = Call(x, base, __imp__sub_82A39FC8, t, place, 1) & 0xFFFF; id < 512)
        who[place] = id;
    w.champions[t] = who;
  }
  h.t.MakeReigns(w);
}

void AddRows(const hist::Rows &rows) {
  for (const hist::Row &r : rows) {
    std::string label = r.label;
    if (label.size() > 63) {  // (a row's text, TableText: 63 bytes; no half letter)
      size_t n = 63;
      while (n && (u8(label[n]) & 0xC0) == 0x80)
        --n;
      label.resize(n);
    }
    g_pages.table.push_back({label, r.value, r.section});
  }
}

// The Superstar's card, STATISTICS, after his titles, Royal Rumble...: his streaks and career, his places in the
// rankings, his reigns, every match of his and all his opponents (A: one of them, their matches).
void AppendLastMatches(const PPCContext &ctx, u8 *base, u32) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  HistoryView h;
  LoadHistory(in, base, h);
  auto &t = g_pages.table;
  while (t.size() % kTableRows)
    t.push_back({"", ""});
  AddRows(hist::Profile(h.w, h.t, g_pages.id));
}

std::string SectionName(u32 kind) {
  hist::World w;
  w.lang = int(CurrentLang());
  switch (kind) {
  case 0: return Words().titles;
  case 1: return hist::T(w, hist::kReignsTitle);
  case 2: return Words().mitb;
  case 3: return Words().rumble;
  case 4: return HWords().seasons;
  case 5: return HWords().records;
  case 6: return H13Words().rankings;
  case 7: return H13Words().shows;
  case 8: return H13Words().historic;
  case 9: return hist::T(w, hist::kPastTitle);
  case 10: return hist::T(w, hist::kTourneys);
  case 11: return hist::T(w, hist::kHeadToHead);
  case 12: return hist::T(w, hist::kStoriesTitle);
  default: return "SLAMMY AWARDS";
  }
}

void BuildGlobal(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  const StatWords &w = Words();
  const GlobalWords &g = GWords();
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  const u32 now = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  const auto num = [](u32 v) { return std::to_string(v); };
  const auto weeks_of = [&](const Reign &r) {
    const u32 to = r.to_day == ~0u ? now : r.to_day;
    return (to > r.from_day ? to - r.from_day : 0) / 7;
  };
  // the shows' titles, in the shows' order, then any other title with a history
  std::vector<u32> titles;
  {
    const u32 view = in.r1.u32 + 0x800, out = view + 0x200;
    Call(in, base, __imp__sub_826CDC48, view);
    for (u32 k = 0; k < 2; ++k) {
      const u32 show = Call(in, base, __imp__sub_826CCB88, view, k);
      if (!show || !bd::mem::load<u32>(show))
        continue;
      for (u32 i = 0; i < 4; ++i)
        bd::mem::store<u32>(out + i * 4, 23);
      Call(in, base, __imp__sub_826CC180, show, out);
      for (u32 i = 0; i < 4; ++i) {
        const u32 t = bd::mem::load<u32>(out + i * 4);
        if (t < 23 && std::find(titles.begin(), titles.end(), t) == titles.end())
          titles.push_back(t);
      }
    }
    Call(in, base, __imp__sub_826CE098, view);
  }
  const std::vector<Reign> reigns = LoadReigns();
  for (const Reign &r : reigns)
    if (r.title < 23 && std::find(titles.begin(), titles.end(), r.title) == titles.end())
      titles.push_back(r.title);
  const std::vector<Event> events = LoadEvents();
  auto &t = g_pages.table;
  t.clear();
  g_pages.top = w.page;
  g_pages.page_titles.clear();
  g_pages.page_names.clear();
  g_pages.page_champs.clear();
  g_pages.page_banner.clear();
  g_pages.page_champ_ids.clear();
  const auto champion_of = [&](u32 title) {
    std::string champ;
    for (u32 place = 0; place < 2; ++place) {
      const u32 id = Call(in, base, __imp__sub_82A39FC8, title, place, 1) & 0xFFFF;
      if (id < 512)
        champ += (champ.empty() ? "" : " & ") + NameOf(in, base, id);
    }
    return champ;
  };
  const auto new_page = [&](u32 title) {  // a title's page starts (the last one padded to 12 rows)
    while (t.size() % kTableRows)
      t.push_back({"", ""});
    g_pages.page_titles.push_back(title);
    g_pages.page_names.push_back(TitleName(in, base, title));
    const std::string champ = champion_of(title);
    g_pages.page_champs.push_back(champ.empty() ? "--" : champ);
    g_pages.page_champ_ids.push_back(Call(in, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF);
    const bool tag = Call(in, base, __imp__sub_82A39CE8, title) != 0;
    g_pages.page_banner.push_back(!tag);
    if (tag)  // no banner: the title and its champions as the page's first rows
      t.push_back({g_pages.page_names.back(), "", true});
    if (tag)
      t.push_back({std::string(GWords().champion) + ":  " + g_pages.page_champs.back(), ""});
  };
  // (2.0) the pages in WWE '13's order (index g_pages.section): TITLES, RANKINGS, SHOWS, FORMER CHAMPIONS, HISTORIC
  // STATS, then MONEY IN THE BANK, ROYAL RUMBLE, SEASONS, RECORDS; the subtitle says "n / 9"
  const u32 kind = kGlobalOrder[g_pages.section % kGlobalPages];
  switch (kind) {
  case 0:  // TITLES: the records
    g_pages.subtitle = w.titles;
    for (u32 title : titles) {
      std::map<u32, u32> count, held;
      for (const Reign &r : reigns)
        if (r.title == title) {
          ++count[r.holder];
          held[r.holder] += weeks_of(r);
        }
      const auto best = [](const std::map<u32, u32> &m) {
        std::pair<u32, u32> b{512, 0};
        for (const auto &[id, v] : m)
          if (v > b.second)
            b = {id, v};
        return b;
      };
      const auto [most, times] = best(count);
      const auto [longest, wk] = best(held);
      u32 all = 0;
      for (const auto &[id, v] : count)
        all += v;
      new_page(title);
      t.push_back({w.titles, w.total, true});
      t.push_back({std::string(g.most_reigns) + ":  " + (times ? NameOf(in, base, most) : "--"),
                   times ? num(times) : "--"});
      t.push_back({std::string(g.most_weeks) + ":  " + (wk ? NameOf(in, base, longest) : "--"),
                   wk ? num(wk) : "--"});
      t.push_back({g.total_reigns, num(all)});
    }
    break;
  case 1: {  // (2.0) TITLE HISTORY: every reign of each title, the latest first, on as many pages as it takes
    HistoryView h;
    LoadHistory(in, base, h);
    g_pages.subtitle = SectionName(1);
    for (const u32 title : titles) {
      hist::Rows rows = hist::TitleReigns(h.w, h.t, title);
      if (rows.empty())
        rows.push_back({g.nobody, ""});
      const size_t most = Call(in, base, __imp__sub_82A39CE8, title) ? kTableRows - 2 : kTableRows;  // (new_page)
      for (size_t at = 0; at < rows.size(); at += most) {
        new_page(title);
        AddRows({rows.begin() + at, rows.begin() + std::min(rows.size(), at + most)});
      }
    }
    break;
  }
  case 2: {  // MONEY IN THE BANK
    g_pages.subtitle = w.mitb;
    const u32 holder = u ? bd::mem::load<u16>(u + 51004) : 512;
    t.push_back({w.mitb, "", true});
    t.push_back({std::string(g.holder) + ":  " + (holder < 512 ? NameOf(in, base, holder) : "--"),
                 ""});
    if (u && REXCVAR_GET(wwe12_universe_mitb_briefcases) >= 2)  // (two briefcases: the other holder)
      for (const u32 other : BriefcaseHolders(bd::mem::load<u32>(u + kUniverseDay)))
        if (other != holder)
          t.push_back({std::string(g.holder) + ":  " + NameOf(in, base, other), ""});
    for (const u32 woman : u ? WomenHolders(bd::mem::load<u32>(u + kUniverseDay)) : std::vector<u32>{})
      t.push_back({std::string(g.holder) + " (DIVAS):  " + NameOf(in, base, woman), ""});
    u32 cash_ins = 0, cash_wins = 0;
    for (const Event &e : events)
      if (e.kind == "cashin") {
        ++cash_ins;
        cash_wins += e.a ? 1 : 0;
      }
    t.push_back({w.cash_rate, cash_ins ? num(cash_wins * 100 / cash_ins) + "%" : "0%"});
    t.push_back({g.winners, "CASH-IN", true});
    bool any = false;
    for (auto e = events.rbegin(); e != events.rend(); ++e) {
      if (e->kind != "mitb")
        continue;
      std::string result = "--";
      for (const Event &c : events)
        if (c.kind == "cashin" && c.id == e->id && c.day >= e->day) {
          result = c.a ? g.won : g.lost;
          break;
        }
      t.push_back({NameOf(in, base, e->id), result});
      any = true;
    }
    if (!any)
      t.push_back({g.nobody, ""});
    break;
  }
  case 4:  // (2.0, UNIVERSE HISTORY) SEASONS: a year a page, latest first
  case 5: {  // (2.0) RECORDS
    const HistoryWords &h = HWords();
    // the shows' titles by kind: majors, minors, tag (each show's 4: major, minor, tag, Diva)
    std::set<u32> majors, minors, tags;
    {
      const u32 view = in.r1.u32 + 0x800, out = view + 0x200;
      Call(in, base, __imp__sub_826CDC48, view);
      for (u32 k = 0; k < 2; ++k) {
        const u32 show = Call(in, base, __imp__sub_826CCB88, view, k);
        if (!show || !bd::mem::load<u32>(show))
          continue;
        for (u32 i = 0; i < 4; ++i)
          bd::mem::store<u32>(out + i * 4, 23);
        Call(in, base, __imp__sub_826CC180, show, out);
        const u32 a = bd::mem::load<u32>(out), b = bd::mem::load<u32>(out + 4), c = bd::mem::load<u32>(out + 8);
        if (a < 23) majors.insert(a);
        if (b < 23) minors.insert(b);
        if (c < 23) tags.insert(c);
      }
      Call(in, base, __imp__sub_826CE098, view);
    }
    const auto short_title = [&](u32 title) {  // "WORLD HEAVYWEIGHT CHAMPIONSHIP" -> "WORLD HEAVYWEIGHT"
      std::string s = TitleName(in, base, title);
      for (const char *cut : {" CHAMPIONSHIP", " Championship", " TITLE", " Title"}) {
        const size_t p = s.find(cut);
        if (p != std::string::npos && p > 0)
          s = s.substr(0, p);
      }
      return s;
    };
    if (kind == 4) {
      g_pages.subtitle = h.seasons;
      const u32 years = now / 336 + 1;
      for (u32 y = years; y-- > 0;) {
        while (t.size() % kTableRows)
          t.push_back({"", ""});
        const u32 first = y * 336, last = std::min(now, first + 335);
        t.push_back({Format(h.year, std::to_string(y + 1)), y + 1 == years ? h.so_far : "", true});
        u32 shown = 0;
        for (const u32 title : titles) {
          if (shown >= 8)
            break;
          std::string champ;
          for (const Reign &r : reigns)
            if (r.title == title && r.from_day <= last && (r.to_day == ~0u || r.to_day > last))
              champ += (champ.empty() ? "" : " & ") + NameOf(in, base, r.holder);
          t.push_back({short_title(title) + ":  " + (champ.empty() ? std::string("--") : champ), ""});
          ++shown;
        }
        std::string rumble, mitb;
        for (const Event &e : events)
          if (e.day >= first && e.day <= last) {
            if (e.kind == "rumble" && e.a)
              rumble += (rumble.empty() ? "" : ", ") + NameOf(in, base, e.id);
            else if (e.kind == "mitb")
              mitb += (mitb.empty() ? "" : ", ") + NameOf(in, base, e.id);
          }
        t.push_back({std::string(w.rumble) + ":  " + (rumble.empty() ? std::string("--") : rumble), ""});
        t.push_back({std::string(w.mitb) + ":  " + (mitb.empty() ? std::string("--") : mitb), ""});
      }
    } else {
      g_pages.subtitle = h.records;
      std::map<u32, u32> reigns_of, weeks_of_id;
      u32 longest_id = 512, longest = 0, longest_title = 23;
      std::map<u32, std::set<u32>> held;  // id -> titles held
      for (const Reign &r : reigns) {
        ++reigns_of[r.holder];
        const u32 wk = weeks_of(r);
        weeks_of_id[r.holder] += wk;
        held[r.holder].insert(r.title);
        if (wk > longest)
          longest = wk, longest_id = r.holder, longest_title = r.title;
      }
      // wins and the longest winning streak ("res <id> <won> <day>", in order)
      std::map<u32, u32> wins, streak, best_streak;
      {
        std::ifstream f(StatsFile());
        std::string line;
        u32 id = 0, won = 0, d = 0;
        while (std::getline(f, line))
          if (std::sscanf(line.c_str(), "res %u %u %u", &id, &won, &d) == 3 && d <= now) {
            wins[id] += won ? 1 : 0;
            streak[id] = won ? streak[id] + 1 : 0;
            best_streak[id] = std::max(best_streak[id], streak[id]);
          }
      }
      const auto best = [](const std::map<u32, u32> &m) {
        std::pair<u32, u32> b{512, 0};
        for (const auto &[id, v] : m)
          if (v > b.second)
            b = {id, v};
        return b;
      };
      const auto row = [&](const char *label, std::pair<u32, u32> b) {
        t.push_back({std::string(label) + ":  " + (b.second ? NameOf(in, base, b.first) : std::string("--")),
                     b.second ? num(b.second) : "--"});
      };
      t.push_back({h.records, "", true});
      row(h.most_reigns, best(reigns_of));
      t.push_back({std::string(h.longest_reign) + ":  " +
                       (longest ? NameOf(in, base, longest_id) + " (" + short_title(longest_title) + ")"
                                : std::string("--")),
                   longest ? num(longest) : "--"});
      row(h.most_weeks, best(weeks_of_id));
      row(h.most_wins, best(wins));
      row(h.longest_streak, best(best_streak));
      // Triple Crown: a major, a minor and a tag title; Grand Slam: that and every minor title of the shows
      std::vector<std::string> crown, slam;
      for (const auto &[id, ts] : held) {
        const auto any = [&](const std::set<u32> &kind) {
          for (const u32 x : kind)
            if (ts.count(x))
              return true;
          return false;
        };
        if (!any(majors) || !any(minors) || !any(tags))
          continue;
        crown.push_back(NameOf(in, base, id));
        bool all_minors = !minors.empty();
        for (const u32 x : minors)
          all_minors = all_minors && ts.count(x);
        if (all_minors)
          slam.push_back(NameOf(in, base, id));
      }
      t.push_back({h.triple_crown, num(u32(crown.size())), true});
      for (const auto &n : crown)
        t.push_back({n, ""});
      if (crown.empty())
        t.push_back({g.nobody, ""});
      t.push_back({h.grand_slam, num(u32(slam.size())), true});
      for (const auto &n : slam)
        t.push_back({n, ""});
      if (slam.empty())
        t.push_back({g.nobody, ""});
      while (t.size() % kTableRows)
        t.push_back({"", ""});
      HistoryView v;
      LoadHistory(in, base, v);
      AddRows(hist::Records(v.w, v.t));
    }
    break;
  }
  case 6: {  // (2.0, as WWE '13) TITLE RANKINGS: a title's top 10 by times won, then (next page) by weeks held
    const History13Words &h = H13Words();
    g_pages.subtitle = h.rankings;
    for (const u32 title : titles) {
      std::map<u32, u32> count, held;
      for (const Reign &r : reigns)
        if (r.title == title) {
          ++count[r.holder];
          held[r.holder] += weeks_of(r);
        }
      for (int which = 0; which < 2; ++which) {
        const auto &m = which ? held : count;
        std::vector<std::pair<u32, u32>> top(m.begin(), m.end());  // {id, value}
        std::sort(top.begin(), top.end(),
                  [](const auto &a, const auto &b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
        new_page(title);
        t.push_back({which ? h.weeks_ranking : h.times_ranking, "", true});
        u32 shown = 0;
        for (const auto &[id, v] : top) {
          if (shown >= 10 || t.size() % kTableRows == 0)
            break;
          t.push_back({std::to_string(shown + 1) + ".  " + NameOf(in, base, id), num(v)});
          ++shown;
        }
        if (!shown)
          t.push_back({g.nobody, ""});
      }
    }
    break;
  }
  case 7: {  // (2.0, as WWE '13) SHOWS: the week (Monday - Saturday nights), then the PPVs in the calendar's order
    const History13Words &h = H13Words();
    const CalendarWords &cw = CWords();
    g_pages.subtitle = h.shows;
    t.push_back({h.shows, "", true});
    // (the right column is drawn squeezed when long - user's test of 2026-12-01: names and dates on the left)
    for (u32 d = 0; d < 6; ++d) {
      const u8 show = u ? bd::mem::load<u8>(u + kWeekTable + d) : kNoShow;
      t.push_back({std::string(cw.days[d]) + ":  " + (show == kNoShow ? std::string("--") : ShowName(u, show)), ""});
    }
    t.push_back({h.ppvs, "", true});
    for (u32 slot = 0; slot < 48 && u; ++slot) {
      const u8 ppv = bd::mem::load<u8>(u + kPpvTable + slot);
      if (ppv >= 10 && ppv <= 22)
        t.push_back({ShowName(u, ppv) + "  -  " + MonthName(in, base, slot / 4) + " " + cw.week + " " +
                         num(slot % 4 + 1) + (OnSaturday(ppv) ? std::string(" - ") + cw.days[5] : std::string()),
                     ""});
    }
    break;
  }
  case 8: {  // (2.0, as WWE '13) HISTORIC STATS: the record holders (Royal Rumble, WrestleMania, Money in the Bank)
    const History13Words &h = H13Words();
    g_pages.subtitle = h.historic;
    std::map<u32, u32> rr_wins, rr_entries, wm_wins, wm_main, wm_matches, mitb_wins, cash_wins;
    for (const Event &e : events) {
      if (e.kind == "rumble") {
        ++rr_entries[e.id];
        rr_wins[e.id] += e.a ? 1 : 0;
      } else if (e.kind == "mania") {
        ++wm_matches[e.id];
        wm_main[e.id] += e.a ? 1 : 0;
        wm_wins[e.id] += e.b ? 1 : 0;
      } else if (e.kind == "mitb") {
        ++mitb_wins[e.id];
      } else if (e.kind == "cashin") {
        cash_wins[e.id] += e.a ? 1 : 0;
      }
    }
    const auto best = [](const std::map<u32, u32> &m) {
      std::pair<u32, u32> b{512, 0};
      for (const auto &[id, v] : m)
        if (v > b.second)
          b = {id, v};
      return b;
    };
    const auto row = [&](const char *label, const std::map<u32, u32> &m) {
      const auto b = best(m);
      t.push_back({std::string(label) + ":  " + (b.second ? NameOf(in, base, b.first) : std::string("--")),
                   b.second ? num(b.second) : "--"});
    };
    t.push_back({w.rumble, "", true});
    row(w.wins, rr_wins);
    row(w.entries, rr_entries);
    t.push_back({w.mania, "", true});
    row(w.wins, wm_wins);
    row(w.main_events, wm_main);
    row(w.matches, wm_matches);
    t.push_back({w.mitb, "", true});
    row(w.wins, mitb_wins);
    row("CASH-IN", cash_wins);
    break;
  }
  case 9: case 11: case 12: case 13: {  // (2.0) PAST SHOWS, HEAD TO HEAD, TOP STORIES, SLAMMY AWARDS
    HistoryView h;
    LoadHistory(in, base, h);
    g_pages.subtitle = SectionName(kind);
    AddRows(kind == 9    ? hist::PastShows(h.w, h.t, g_hist.filter)
            : kind == 12 ? hist::Stories(h.w, h.t)
            : kind == 13 ? hist::SlammyPages(h.w, h.t)
            : g_hist.a < kNobody && g_hist.b < kNobody ? hist::Duel(h.w, h.t, g_hist.a, g_hist.b)
                                                       : hist::Rivalries(h.w, h.t));
    BD_INFO("[univers] history: section {}: {} matches, {} reigns, {} rewinds, {} rows", kind, h.t.matches.size(),
            h.t.reigns.size(), h.t.rewinds, t.size());
    break;
  }
  case 10: {  // (2.0) TOURNAMENTS: the Kings of the Ring, then each bracket (newest first) as text, round by round
    struct Words10 {
      const char *section, *kings, *winner, *cancelled, *under_way, *final, *none, *tourney;
    };
    static const Words10 kWords10[5] = {
        {"TOURNAMENTS", "KINGS OF THE RING", "WINNER", "CANCELLED", "UNDER WAY", "FINAL", "NO TOURNAMENT YET",
         "TOURNAMENT"},
        {"TOURNOIS", "KINGS OF THE RING", "VAINQUEUR", "ANNUL\xC3\x89", "EN COURS", "FINALE",
         "AUCUN TOURNOI POUR L'INSTANT", "TOURNOI"},
        {"TURNIERE", "KINGS OF THE RING", "SIEGER", "ABGESAGT", "L\xC3\x84UFT", "FINALE", "NOCH KEIN TURNIER",
         "TURNIER"},
        {"TORNEOS", "KINGS OF THE RING", "GANADOR", "CANCELADO", "EN CURSO", "FINAL", "NING\xC3\x9AN TORNEO A\xC3\x9AN",
         "TORNEO"},
        {"TORNEI", "KINGS OF THE RING", "VINCITORE", "ANNULLATO", "IN CORSO", "FINALE", "NESSUN TORNEO ANCORA",
         "TORNEO"}};
    static const char *const kRound[4][5] = {
        {"FINAL", "FINALE", "FINALE", "FINAL", "FINALE"},
        {"SEMI-FINALS", "DEMI-FINALES", "HALBFINALE", "SEMIFINALES", "SEMIFINALI"},
        {"QUARTER-FINALS", "QUARTS DE FINALE", "VIERTELFINALE", "CUARTOS DE FINAL", "QUARTI DI FINALE"},
        {"FIRST ROUND", "1ER TOUR", "ERSTE RUNDE", "PRIMERA RONDA", "PRIMO TURNO"}};
    const Words10 &w10 = kWords10[CurrentLang()];
    const MatchWords &mw = MWords();
    g_pages.subtitle = w10.section;
    // the Kings of the Ring ("kotr <id> <day>")
    {
      std::vector<std::pair<u32, u32>> kings;
      std::ifstream f(StatsFile());
      std::string line;
      u32 id = 0, d = 0;
      while (std::getline(f, line))
        if (std::sscanf(line.c_str(), "kotr %u %u", &id, &d) == 2 && d <= now)
          kings.push_back({id, d});
      if (!kings.empty()) {
        t.push_back({w10.kings, "", true});
        for (auto k = kings.rbegin(); k != kings.rend(); ++k)
          t.push_back({Format(HWords().year, num(k->second / 336 + 1)) + ":  " + NameOf(in, base, k->first), ""});
      }
    }
    const std::vector<Bracket> brackets = LoadBrackets();
    if (brackets.empty() && t.empty())
      t.push_back({w10.none, ""});
    const auto name = [&](u32 id) { return id < 512 ? NameOf(in, base, id) : std::string("???"); };
    for (auto b = brackets.rbegin(); b != brackets.rend(); ++b) {
      if (b->day > now)
        continue;
      while (t.size() % kTableRows)  // (each bracket on its own page)
        t.push_back({"", ""});
      const u32 winner = b->Winner();
      t.push_back({b->kind == 1 ? "KING OF THE RING  -  " + Format(HWords().year, num(b->day / 336 + 1))
                                : std::string(w10.tourney) + ":  " + (b->title < 23 ? TitleName(in, base, b->title) : "?"),
                   "", true});
      std::string where = b->host < 3 ? ShowName(u, b->host) : std::string();
      if (b->final_ppv >= 10 && b->final_ppv <= 22)
        where += (where.empty() ? "" : "  -  ") + std::string(w10.final) + ":  " + ShowName(u, b->final_ppv);
      if (!where.empty())
        t.push_back({where, ""});
      t.push_back({winner < 512 ? std::string(w10.winner) + ":  " + NameOf(in, base, winner)
                                : b->ended ? std::string(w10.cancelled) : std::string(w10.under_way),
                   ""});
      for (u32 r = 0; r < b->Rounds(); ++r) {
        const std::vector<u32> p = b->Round(r);
        t.push_back({kRound[std::min<u32>(b->Rounds() - 1 - r, 3)][CurrentLang()], "", true});
        for (size_t i = 0; i + 1 < p.size(); i += 2) {
          const u32 a = p[i], c = p[i + 1];
          const bool a_won = a < 512 && b->WinsOf(a) > r, c_won = c < 512 && b->WinsOf(c) > r;
          if (a_won || c_won)
            t.push_back({name(a_won ? a : c) + "  " + mw.def + "  " + name(a_won ? c : a), ""});
          else
            t.push_back({name(a) + "  VS  " + name(c), ""});
        }
      }
    }
    break;
  }
  default: {  // ROYAL RUMBLE: the winners and their next WrestleMania match
    g_pages.subtitle = w.rumble;
    u32 wm = 0, wm_wins = 0;
    std::vector<SuperstarPages::Row> rows;
    for (auto e = events.rbegin(); e != events.rend(); ++e) {
      if (e->kind != "rumble" || !e->a)
        continue;
      std::string result = "--";
      for (const Event &m : events)
        if (m.kind == "mania" && m.id == e->id && m.day > e->day) {
          result = m.b ? g.won : g.lost;
          ++wm;
          wm_wins += m.b ? 1 : 0;
          break;
        }
      rows.push_back({NameOf(in, base, e->id), result});
    }
    t.push_back({w.rumble, "", true});
    t.push_back({g.wm_rate, wm ? num(wm_wins * 100 / wm) + "%" : "0%"});
    t.push_back({g.winners, "WM", true});
    if (rows.empty())
      t.push_back({g.nobody, ""});
    t.insert(t.end(), rows.begin(), rows.end());
    break;
  }
  }
  hist::World keys;  // (2.0) A chooses what is shown, X goes to a page
  keys.lang = int(CurrentLang());
  // (2.0, as WWE '13's page marks) the page's place among the sections
  g_pages.subtitle += g_pages.menu ? "   " + g_pages.menu_place
                                   : "   (" + std::to_string(g_pages.section % kGlobalPages + 1) + " / " +
                                         std::to_string(kGlobalPages) + ")";
  if (kind == 9 || kind == 11 || kind == 13)
    g_pages.subtitle += std::string("   \xEE\x80\x89 ") + hist::T(keys, hist::kChooseKey);
  else if (g_pages.menu)
    g_pages.subtitle += std::string("   \xEE\x80\x88 ") + hist::T(keys, hist::kBackKey);
  if (!g_pages.menu)
    g_pages.subtitle += std::string("   \xEE\x80\x8A ") + hist::T(keys, hist::kPagesKey);
}

u32 TableText(u32 slot, const std::string &text) {  // guest strings of ours, 64 bytes each
  static u32 s_block = 0;
  constexpr u32 kSlots = 3 * kTableRows + 8;
  if (!s_block)
    s_block = REX_KERNEL_MEMORY()->SystemHeapAlloc(kSlots * 64, 0x10);
  if (!s_block || slot >= kSlots)
    return 0;
  const u32 at = s_block + slot * 64;
  std::memset(bd::mem::at<char>(at), 0, 64);
  std::memcpy(bd::mem::at<char>(at), text.data(), std::min<size_t>(text.size(), 63));
  return at;
}

// The table's own layout, as WWE 2K14's: the champion's banner (907-912, its copy 916-921) hidden,
// the Superstar's name on top (897) with LB / RB and the page's name under it (898), the 12 rows
// bigger and spread over the banner's place: stripes 996 + k / 1008 + k, labels 1020 + k, values in
// the rank's column 1032 + k (white; the last-week column 1044 + k is grey and hidden), arrows 900 /
// 901. Element: +4 x, +8 y, +12 / +16 scale, +180 hidden. The game's values are kept and put back
// when the table closes (the RANKINGS' own page uses the same layout).
struct Placed {
  u32 e;
  float x, y, sx, sy;
  u32 hidden, text, flags;  // and its text (+200) and its flags (+228)
  float rgba[4];            // and its colour (+184)
};
std::vector<Placed> g_table_placed;
u32 g_table_array = 0;

constexpr float kStripe0 = 92, kStripeStep = 17;

void Keep(u32 array, u32 e) {  // an element's values, kept to be put back
  const u32 at = array + e * 240;
  if (g_table_array != array) {
    g_table_placed.clear();
    g_table_array = array;
  }
  if (std::none_of(g_table_placed.begin(), g_table_placed.end(),
                   [&](const Placed &p) { return p.e == e; }))
    g_table_placed.push_back({e, bd::mem::load<float>(at + 4), bd::mem::load<float>(at + 8),
                              bd::mem::load<float>(at + 12), bd::mem::load<float>(at + 16),
                              bd::mem::load<u32>(at + 180), bd::mem::load<u32>(at + 200),
                              bd::mem::load<u32>(at + 228),
                              {bd::mem::load<float>(at + 184), bd::mem::load<float>(at + 188),
                               bd::mem::load<float>(at + 192), bd::mem::load<float>(at + 196)}});
}

void Place(u32 array, u32 e, float x, float y, float scale, bool hidden) {
  const u32 at = array + e * 240;
  Keep(array, e);
  const Placed &old = *std::find_if(g_table_placed.begin(), g_table_placed.end(),
                                    [&](const Placed &p) { return p.e == e; });
  bd::mem::store<float>(at + 4, x < 0 ? old.x : x);
  bd::mem::store<float>(at + 8, y < 0 ? old.y : y);
  bd::mem::store<float>(at + 12, scale < 0 ? old.sx : scale);
  bd::mem::store<float>(at + 16, scale < 0 ? old.sy : scale);
  bd::mem::store<u32>(at + 180, hidden);
}

std::map<u32, float> g_width_saved;  // UNIVERSE OPTIONS: the value elements' widths we changed (+20)

void RestoreTableLayout(u32 r) {
  for (const auto &[at, w] : g_width_saved)
    bd::mem::store<float>(at + 20, w);
  g_width_saved.clear();
  const u32 layout = r ? bd::mem::load<u32>(r + 296) : 0;
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  if (array && array == g_table_array)
    for (const Placed &p : g_table_placed) {
      const u32 at = array + p.e * 240;
      bd::mem::store<float>(at + 4, p.x);
      bd::mem::store<float>(at + 8, p.y);
      bd::mem::store<float>(at + 12, p.sx);
      bd::mem::store<float>(at + 16, p.sy);
      bd::mem::store<u32>(at + 180, p.hidden);
      bd::mem::store<u32>(at + 200, p.text);
      bd::mem::store<u32>(at + 228, p.flags);
      for (u32 c = 0; c < 4; ++c)
        bd::mem::store<float>(at + 184 + c * 4, p.rgba[c]);
    }
  g_table_placed.clear();
  g_table_array = 0;
}

// Our rows on the list page, every frame.
void ApplyTable(u32 r) {
  const u32 layout = r ? bd::mem::load<u32>(r + 296) : 0;
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  if (!array || bd::mem::load<u32>(layout + 24) < kRowTotal + kTableRows)  // up to element 1055
    return;
  const auto element = [&](u32 e) { return array + e * 240; };
  const auto text = [&](u32 e, u32 t) {
    Keep(array, e);
    bd::mem::store<u32>(element(e) + 200, t);
    bd::mem::store<u32>(element(e) + 228, bd::mem::load<u32>(element(e) + 228) & ~0x10u);
  };
  // a title's page (the Universe's TITLES / CHAMPIONS): the game's own layout, with its banner (the
  // title's belt and its champion), the values in the rank's column
  const size_t title_page = g_pages.table_page - 1;
  if (g_pages.global && title_page < g_pages.page_titles.size() && g_pages.page_banner[title_page]) {
    text(897, TableText(3 * kTableRows, g_pages.page_names[title_page]));
    text(898, TableText(3 * kTableRows + 1, std::string(kPageKeys) + g_pages.subtitle));
    text(899, TableText(3 * kTableRows + 2, ""));
    text(912, TableText(3 * kTableRows + 4, g_pages.page_champs[title_page]));
    for (u32 k = 0; k < kTableRows; ++k) {
      const size_t i = title_page * kTableRows + k;
      const bool shown = i < g_pages.table.size() && !g_pages.table[i].label.empty();
      const bool second = shown && g_pages.table[i].label[0] == ' ';  // (2.0: a reign's show and date, smaller)
      Place(array, kRowLabel + k, -1, -1, second ? 0.75f : -1, !shown);
      Place(array, kRowHeld + k, 392, -1, second ? 0.75f : -1, !shown);
      Place(array, kRowTotal + k, -1, -1, -1, true);
      if (!shown)
        continue;
      const auto &row = g_pages.table[i];
      text(kRowLabel + k, TableText(k * 3, row.label));
      text(kRowHeld + k, TableText(k * 3 + 1, row.value));
      const float red[4] = {0.8039f, 0.0784f, 0.0784f, 1.0f}, white[4] = {1, 1, 1, 1};
      for (u32 c = 0; c < 4; ++c) {
        bd::mem::store<float>(element(kRowLabel + k) + 184 + c * 4, row.section ? red[c] : white[c]);
        bd::mem::store<float>(element(kRowHeld + k) + 184 + c * 4, row.section ? red[c] : white[c]);
      }
    }
    return;
  }
  text(897, TableText(3 * kTableRows, g_pages.top));
  text(898, TableText(3 * kTableRows + 1, std::string(kPageKeys) + g_pages.subtitle));
  text(899, TableText(3 * kTableRows + 2, ""));
  Place(array, 898, 96, 55, 0.7f, false);
  if (g_pages.options) {  // UNIVERSE OPTIONS: no brand logo (894-896, the cursor's brand); the title over its subtitle
    for (u32 e = 894; e <= 896; ++e)
      Place(array, e, -1, -1, -1, true);
    Place(array, 897, 155, 27, -1, false);  // (x 155 = the options' names, ~765 px on a 1920 screen)
    Place(array, 898, 155, 55, 0.7f, false);
  }
  for (u32 e = 907; e <= 921; ++e)  // the champion's banner and its copy
    Place(array, e, -1, -1, -1, true);
  const float last = kStripe0 + kStripeStep * (kTableRows - 1);
  Place(array, 900, -1, kStripe0 - 10, -1, g_pages.options);  // (the scroll arrows: none on UNIVERSE OPTIONS)
  Place(array, 901, -1, last - 10, -1, g_pages.options);
  for (u32 k = 0; k < kTableRows; ++k) {
    const size_t i = (g_pages.table_page - 1) * kTableRows + k;
    const bool shown = i < g_pages.table.size();
    const float y = kStripe0 + kStripeStep * k;
    if (g_pages.options) {  // (UNIVERSE OPTIONS: no stripe on the empty rows; the red one on the chosen row only)
      const bool chosen = shown && g_pages.table[i].section;
      Place(array, 996 + k, -1, y, -1, !shown);
      Place(array, 1008 + k, -1, y, -1, !chosen);
    } else {
      Place(array, 996 + k, -1, y, -1, false);
      Place(array, 1008 + k, -1, y, -1, false);
    }
    if (g_pages.options) {
      // UNIVERSE OPTIONS: the game's places (a value's element is 18 wide, +20 - the label's 280: a wider one moves
      // it, user's test of 2026-12-20), all the values one smaller size so that short words are not squeezed
      const bool long_label = shown && g_pages.table[i].label.size() > 22;
      Place(array, kRowLabel + k, -1, y - 18, long_label ? 0.7f : 0.8f, !shown);
      Place(array, kRowHeld + k, 337, y - 11, 0.8f, !shown);
      // the value's box: 18 wide (+20), its text squeezed into it. The try of 11:37 (+20 = 150) showed it wider,
      // not moved (it had moved by our x 300 / y - 18): 70 reaches the frame's edge (x 337 + 70 ~ 407)
      const u32 v = element(kRowHeld + k);
      const float w = bd::mem::load<float>(v + 20);
      if (w > 4.0f && w < 70.0f) {
        g_width_saved.emplace(v, w);  // (put back with the rest of the layout)
        bd::mem::store<float>(v + 20, 70.0f);
      }  // (a margin on the right: the frame ends ~416)
    } else {
      Place(array, kRowLabel + k, -1, y - 18, 0.8f, !shown);
      Place(array, kRowHeld + k, 392, y - 11, 0.85f, !shown);  // the values, white
    }
    Place(array, kRowTotal + k, -1, -1, -1, true);
    if (!shown)
      continue;
    const auto &row = g_pages.table[i];
    text(kRowLabel + k, TableText(k * 3, row.label));
    text(kRowHeld + k, TableText(k * 3 + 1, row.value));
    const float red[4] = {0.8039f, 0.0784f, 0.0784f, 1.0f}, white[4] = {1, 1, 1, 1};
    for (u32 c = 0; c < 4; ++c)
      bd::mem::store<float>(element(kRowLabel + k) + 184 + c * 4, row.section ? red[c] : white[c]);
    for (u32 c = 0; c < 4; ++c)
      bd::mem::store<float>(element(kRowHeld + k) + 184 + c * 4, row.section ? red[c] : white[c]);
  }
}

void ShowTablePage(const PPCContext &in, u8 *base, u32 r, u32 page) {
  RestoreTableLayout(r);  // each page lays itself out again (a title's page keeps the game's)
  g_pages.table_page = page;
  const bool title_page = g_pages.global && page - 1 < g_pages.page_titles.size();
  // A singles title's page: the game draws its banner (belt, champion) for R+8848. A tag title's
  // page has another layout (big portraits): drawn as RANKINGS' own title, with our plain table.
  if (title_page) {
    u32 singles = g_pages.global_title;  // a singles title for a tag title's page
    for (size_t i = 0; i < g_pages.page_titles.size(); ++i)
      if (g_pages.page_banner[i]) {
        singles = g_pages.page_titles[i];
        break;
      }
    bd::mem::store<u32>(r + 8848, g_pages.page_banner[page - 1] ? g_pages.page_titles[page - 1] : singles);
  }
  bd::mem::store<u32>(r + 56, page);  // the list's page
  bd::mem::store<u32>(r + 60, std::max<u32>(bd::mem::load<u32>(r + 60), std::max<u32>(3, page + 1)));
  Call(in, base, __imp__sub_82552CE8, r + 28);
  if (title_page && g_pages.page_banner[page - 1]) {
    // the title's belt (elements 908 / 917), then its champion's portrait: the top's first
    // Superstar is R+8900 (then the 4 contenders, every 8 bytes)
    Call(in, base, __imp__sub_82552910, r);
    bd::mem::store<u32>(r + 8900, g_pages.page_champ_ids[page - 1]);
    Call(in, base, __imp__sub_82552240, r);
  }
  ApplyTable(r);
}

void OpenTable(const PPCContext &in, u8 *base, u32 r) {
  bd::mem::store<u32>(r + 56, 0);  // the show's first title: its ranking has rows enough
  g_rank_show_off = true;
  Call(in, base, __imp__sub_82553770, r + 28);
  g_rank_show_off = false;
  ShowTablePage(in, base, r, 1);
}

void CloseTable(const PPCContext &in, u8 *base, u32 r) {
  RestoreTableLayout(r);
  if (bd::mem::load<u32>(r + 2360) == 1)
    Call(in, base, __imp__sub_82552D40, r + 28);
}

void KeepButtons();

// STATISTICS is a table (the rankings list page with our rows)
bool TablePage(u32 page) { return page == 2; }

void OpenPage(const PPCContext &in, u8 *base, u32 page) {
  const u32 m = g_universe_menu;
  const u32 r = m ? bd::mem::load<u32>(m + kRankingsPanel) : 0;
  if (!r || (g_pages.page == 0 && bd::mem::load<u32>(r + 2360) != 0))
    return;
  if (TablePage(g_pages.page))
    CloseTable(in, base, r);
  if (g_pages.page == 0) {
    g_pages.old_panel = bd::mem::load<u32>(m + kPanelShown);
    g_pages.page_input = bd::mem::load<u32>(g_pages.screen + 224);
    g_pages.menu_input = bd::mem::load<u32>(m + 28 + 224);
    BD_INFO("[univers] pages: buttons of his page {}, of the menu {}", g_pages.page_input,
            g_pages.menu_input);
    g_pages.id = Call(in, base, __imp__sub_82DEA3A8, 0);
    g_pages.row = 0;
    g_pages.menu_state = bd::mem::load<u32>(m + kMenuState);
    g_pages.list_row = bd::mem::load<u32>(g_pages.old_panel + kSuperstarList + kListScroll);
    g_pages.list_top = bd::mem::load<u32>(g_pages.old_panel + kSuperstarList + kListScroll + 4);
    ReadSuperstar(in, base);
    SetPanel(in, base, r);
  }
  g_pages.page = page;
  KeepButtons();
  bd::mem::store<u32>(r + 2352, std::min<u32>(g_pages.show, 1));
  g_rank_show = g_pages.show >= kFirstCreatedShow ? int(g_pages.show) : -1;
  Call(in, base, __imp__sub_82552768, r);
  Call(in, base, sub_82551CB8, r);  // (ours: the marks of the brands' pages)
  Call(in, base, __imp__sub_82551F48, r);
  Call(in, base, __imp__sub_82552048, r);
  BuildLines(in, base);
  if (page == 2) {
    BuildTable(in, base);
    OpenTable(in, base, r);
  }
  BD_INFO("[univers] Superstar {} page {} (show {}, titles {} {} {} {})", g_pages.id, page,
          g_pages.show, g_pages.titles[0], g_pages.titles[1], g_pages.titles[2],
          g_pages.titles[3]);
}

// Hiding EDIT UNIVERSE's panel hands the buttons to the Universe menu (its screen S = M+28):
// while our pages show, the Superstar's page keeps them (layout screens' +224: 0 none, 1 from the
// next frame, 2 now) and S has none.
void KeepButtons() {
  if (!g_pages.page || !g_universe_menu)
    return;
  bd::mem::store<u32>(g_pages.screen + 224, 2);
  bd::mem::store<u32>(g_universe_menu + 28 + 224, 0);
  if (const u32 r = bd::mem::load<u32>(g_universe_menu + kRankingsPanel))
    bd::mem::store<u32>(r + 28 + 224, 0);  // a title's ranking (the table) takes none either
}

void ClosePages(const PPCContext &in, u8 *base) {
  if (TablePage(g_pages.page) && g_universe_menu)
    CloseTable(in, base, bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
  if (g_pages.page && g_universe_menu && g_pages.old_panel) {
    SetPanel(in, base, g_pages.old_panel);
    const u32 list = g_pages.old_panel + kSuperstarList;
    bd::mem::store<u32>(list + kListScroll, g_pages.list_row);
    bd::mem::store<u32>(list + kListScroll + 4, g_pages.list_top);
    bd::mem::store<u32>(list + 88, 0);
    Call(in, base, __imp__sub_8258D240, list);                // his row again, and the header
    Call(in, base, __imp__sub_825ACEC0, g_pages.screen - 28);  // his page drawn again
    bd::mem::store<u32>(g_universe_menu + kMenuState, g_pages.menu_state);
    bd::mem::store<u32>(g_pages.screen + 224, g_pages.page_input);  // as before
    bd::mem::store<u32>(g_universe_menu + 28 + 224, g_pages.menu_input);
    Call(in, base, sub_825AAD38, g_pages.screen - 28);  // its button bar again
  }
  g_pages.page = 0;
}

// (2.0, the encyclopedia) A Superstar to choose among many: the names in order, by groups of a box's 7 lines.
void AskSuperstar(const PPCContext &in, u8 *base, const std::string &question, std::vector<std::pair<std::string, u32>> who,
                  std::function<void(const PPCContext &, u8 *, u32)> done) {
  if (who.empty())
    return;
  std::sort(who.begin(), who.end());
  const size_t n = who.size(), groups = n <= kMaxLines ? n : std::min<size_t>(kMaxLines, (n + kMaxLines - 1) / kMaxLines);
  std::vector<std::string> lines;
  std::vector<size_t> starts;
  for (size_t g = 0; g < groups; ++g) {
    const size_t from = n * g / groups, to = n * (g + 1) / groups - 1;
    starts.push_back(from);
    lines.push_back(from == to ? who[from].first : who[from].first + "  -  " + who[to].first);
  }
  starts.push_back(n);
  Choose(in, base, question, lines, [question, who, starts, done](const PPCContext &in, u8 *base, size_t k) {
    if (k + 1 >= starts.size())
      return;
    if (starts[k + 1] - starts[k] == 1)
      done(in, base, who[starts[k]].second);
    else
      AskSuperstar(in, base, question, {who.begin() + starts[k], who.begin() + starts[k + 1]}, done);
  });
}

std::string HistoryAsk(const std::string &question) { return std::string(Words().page) + "\n" + question; }

void GlobalAgain(const PPCContext &in, u8 *base) {  // the page's rows again, after a choice
  if (!g_pages.global || g_pages.options || !g_universe_menu)
    return;
  BuildGlobal(in, base);
  ShowTablePage(in, base, bd::mem::load<u32>(g_universe_menu + kRankingsPanel), 1);
}

void AskPastShows(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  HistoryView h;
  LoadHistory(in, base, h);
  std::set<u32> there;
  for (const hist::Match &m : h.t.matches)
    there.insert(m.show);
  std::vector<int> shows{-1, -2};
  std::vector<std::string> lines{hist::T(h.w, hist::kAllShows), hist::T(h.w, hist::kPpvsOnly)};
  for (const u32 show : there) {
    shows.push_back(int(show));
    lines.push_back(h.w.show(show));
  }
  Choose(in, base, HistoryAsk(hist::T(h.w, hist::kAskShows)), lines, [shows](const PPCContext &ctx, u8 *base, size_t k) {
    if (k >= shows.size())
      return;
    PPCContext in = ctx;
    in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
    HistoryView h;
    LoadHistory(in, base, h);
    hist::ShowFilter filter;
    filter.show = shows[k];
    std::set<u32> months;
    for (const hist::Match &m : h.t.matches)
      if (hist::Shown(filter, m.show, m.day))
        months.insert(m.day / 28);
    std::vector<u32> until{hist::kOpen};
    std::vector<std::string> lines{hist::T(h.w, hist::kLatest)};
    for (auto m = months.rbegin(); m != months.rend(); ++m) {
      until.push_back(*m * 28 + 27);
      lines.push_back(MonthName(in, base, *m % 12) + "  -  " + Format(HWords().year, std::to_string(*m / 12 + 1)));
    }
    const auto show_it = [filter, until](const PPCContext &in, u8 *base, size_t k) {
      if (k >= until.size())
        return;
      g_hist.filter = filter;
      g_hist.filter.up_to = until[k];
      GlobalAgain(in, base);
    };
    if (until.size() <= 2)
      show_it(in, base, 0);
    else
      Choose(in, base, HistoryAsk(hist::T(h.w, hist::kFromWhen)), lines, show_it);
  });
}

std::vector<std::pair<std::string, u32>> HistoryPeople(const HistoryView &h, u32 but = kNobody) {  // who had a match
  std::set<u32> ids;
  for (const hist::Match &m : h.t.matches)
    for (const auto &p : m.who)
      ids.insert(p.first);
  ids.erase(but);
  std::vector<std::pair<std::string, u32>> who;
  for (const u32 id : ids)
    who.push_back({h.w.name(id), id});
  return who;
}
void AskHeadToHead(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  HistoryView h;
  LoadHistory(in, base, h);
  AskSuperstar(in, base, HistoryAsk(hist::T(h.w, hist::kAskFirst)), HistoryPeople(h), [](const PPCContext &ctx, u8 *base, u32 a) {
    PPCContext in = ctx;
    in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
    HistoryView h;
    LoadHistory(in, base, h);
    AskSuperstar(in, base, HistoryAsk(hist::Say(hist::T(h.w, hist::kAskSecond), h.w.name(a))), HistoryPeople(h, a),
                 [a](const PPCContext &in, u8 *base, u32 b) {
                   g_hist.a = a, g_hist.b = b;
                   GlobalAgain(in, base);
                 });
  });
}

// SLAMMY AWARDS: a finished year's winners can be the player's own ("slammy <year> <award> <a> <b> <day>").
void AskSlammy(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  HistoryView h;
  LoadHistory(in, base, h);
  std::vector<u32> years;
  std::vector<std::string> lines;
  for (u32 y = h.w.now / hist::kYearDays; y-- > 0;)
    if (hist::Slammys(h.w, h.t, y).any()) {
      years.push_back(y);
      lines.push_back(Format(HWords().year, std::to_string(y + 1)));
    }
  if (years.empty()) {
    Inform(in, base, hist::T(h.w, hist::kNotYet));
    return;
  }
  Choose(in, base, HistoryAsk(hist::T(h.w, hist::kAskYear)), lines, [years](const PPCContext &ctx, u8 *base, size_t k) {
    if (k >= years.size())
      return;
    PPCContext in = ctx;
    in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
    HistoryView h;
    LoadHistory(in, base, h);
    const u32 year = years[k];
    const std::string ask = HistoryAsk(hist::Say(hist::T(h.w, hist::kAskAward), std::to_string(year + 1)));
    std::vector<std::string> lines;
    for (u32 a = 0; a < hist::kAwards; ++a)
      lines.push_back(hist::T(h.w, hist::AwardWord(hist::Award(a))));
    Choose(in, base, ask, lines, [year](const PPCContext &ctx, u8 *base, size_t k) {
      if (k >= hist::kAwards)
        return;
      PPCContext in = ctx;
      in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
      HistoryView h;
      LoadHistory(in, base, h);
      const hist::Slammys s(h.w, h.t, year);
      const hist::Award award = hist::Award(k);
      std::vector<std::pair<u32, u32>> picks;
      std::vector<std::string> lines;
      for (const hist::Pick &p : s.Nominees(award)) {
        picks.push_back({p.a, p.b});
        lines.push_back(s.Text(award, p));
      }
      if (picks.empty()) {
        Inform(in, base, hist::T(h.w, hist::kNothing));
        return;
      }
      const u32 day = h.w.now;
      Choose(in, base, HistoryAsk(hist::T(h.w, hist::AwardWord(award))), lines,
             [year, award, picks, day](const PPCContext &in, u8 *base, size_t k) {
               if (k >= picks.size())
                 return;
               AppendStats({fmt::format("slammy {} {} {} {} {}", year, u32(award), picks[k].first, picks[k].second, day)});
               GlobalAgain(in, base);
             });
    });
  });
}

void AskSection(const PPCContext &in, u8 *base) {  // X: straight to a page
  hist::World w;
  w.lang = int(CurrentLang());
  std::vector<std::string> lines;
  for (const u32 kind : kGlobalOrder)
    lines.push_back(SectionName(kind));
  Choose(in, base, HistoryAsk(hist::T(w, hist::kAskPage)), lines, [](const PPCContext &in, u8 *base, size_t k) {
    if (k >= kGlobalPages)
      return;
    g_pages.section = u32(k);
    GlobalAgain(in, base);
  });
}

// A Superstar's STATISTICS, A: one of his opponents, their matches (B: his pages again).
void AskOpponent(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  HistoryView h;
  LoadHistory(in, base, h);
  std::vector<std::pair<std::string, u32>> who;
  for (const auto &[id, v] : hist::Opponents(h.t, g_pages.id))
    who.push_back({h.w.name(id), id});
  AskSuperstar(in, base, HistoryAsk(hist::Say(hist::T(h.w, hist::kAskSecond), h.w.name(g_pages.id))), who,
               [](const PPCContext &ctx, u8 *base, u32 id) {
                 if ((g_pages.page != 2 && !g_pages.menu) || !g_universe_menu)
                   return;
                 PPCContext in = ctx;
                 in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
                 HistoryView h;
                 LoadHistory(in, base, h);
                 g_hist.duel = id;
                 g_pages.table.clear();
                 AddRows(hist::Duel(h.w, h.t, g_pages.id, id));
                 g_pages.subtitle = hist::T(h.w, hist::kHeadToHead);
                 ShowTablePage(in, base, bd::mem::load<u32>(g_universe_menu + kRankingsPanel), 1);
               });
}

// The Superstar's page buttons while our pages show (all of them ours). False: not ours.
bool SuperstarPageButtons(const PPCContext &in, u8 *base, u32 screen) {
  if (!Enabled() || !g_universe_menu || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return false;
  const u32 pressed = bd::mem::load<u32>(screen + 64);
  if (pressed && REXCVAR_GET(wwe12_universe_probe))
    BD_INFO("[univers] probe: pages {} buttons 0x{:X}; menu +224 {}, rankings screen +224 {}",
            g_pages.page, pressed, bd::mem::load<u32>(g_universe_menu + 28 + 224),
            bd::mem::load<u32>(bd::mem::load<u32>(g_universe_menu + kRankingsPanel) + 28 + 224));
  // (a box of ours open over the page, and a few frames after: its buttons are not the page's)
  static u32 s_quiet = 0;
  if (g_pages.page && g_step != Step::kIdle) {
    s_quiet = 10;
    bd::mem::store<u32>(screen + 64, 0);
    KeepButtons();
    return true;
  }
  if (g_pages.page && s_quiet) {
    --s_quiet;
    bd::mem::store<u32>(screen + 64, 0);
    KeepButtons();
    ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
    return true;
  }
  // the pages in RB's order: the game's, CONTENDERS, STATISTICS
  const std::vector<u32> order = {0, 1, 2};
  const auto step = [&](u32 from, bool rb) {
    const size_t at = std::find(order.begin(), order.end(), from) - order.begin();
    return order[(at + (rb ? 1 : order.size() - 1)) % order.size()];
  };
  if (g_pages.page == 0) {
    if (!(pressed & (kRB | kLB)))
      return false;
    g_pages.screen = screen;
    OpenPage(in, base, step(0, (pressed & kRB) != 0));
  } else if ((pressed & kB) && g_pages.page == 2 && g_hist.duel < kNobody) {  // (from a duel: his pages again)
    BuildTable(in, base);
    ShowTablePage(in, base, bd::mem::load<u32>(g_universe_menu + kRankingsPanel), 1);
  } else if (pressed & kB) {
    ClosePages(in, base);
  } else if (pressed & (kRB | kLB)) {
    const u32 next = step(g_pages.page, (pressed & kRB) != 0);
    if (next == 0)
      ClosePages(in, base);
    else
      OpenPage(in, base, next);
  } else if (g_pages.page == 2) {
    const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
    const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
    const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
    const u32 r = bd::mem::load<u32>(g_universe_menu + kRankingsPanel);
    const u32 pages = u32((g_pages.table.size() + kTableRows - 1) / kTableRows);
    if ((pressed & up) && g_pages.table_page > 1)
      ShowTablePage(in, base, r, g_pages.table_page - 1);
    else if ((pressed & down) && g_pages.table_page < pages)
      ShowTablePage(in, base, r, g_pages.table_page + 1);
    else if (pressed & kA) {
      g_screen = screen;
      AskOpponent(in, base);
    }
  } else if (g_pages.page == 1) {
    const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
    const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
    const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
    if ((pressed & up) && g_pages.row > 0)
      --g_pages.row;
    else if ((pressed & down) && g_pages.row < 3)
      ++g_pages.row;
    if ((pressed & (kA | kX)) && g_pages.titles[g_pages.row] < 23) {  // on / off
      LoadContenders();
      u32 &mask = g_contenders[g_pages.id];
      mask ^= 1u << g_pages.row;
      if (!mask)
        g_contenders.erase(g_pages.id);
      SaveContenders();
      BuildLines(in, base);
    }
  }
  bd::mem::store<u32>(screen + 64, 0);
  if (g_pages.page) {
    KeepButtons();
    const u32 r = bd::mem::load<u32>(g_universe_menu + kRankingsPanel);
    if (g_pages.page == 1)
      ApplyPage(r);
    else
      ApplyTable(r);
  }
  return true;
}

// RANKINGS' buttons for the Universe's statistics: Y on its first screen opens them; then LB / RB
// their pages, up / down the table's pages, B back. True: the frame's buttons were ours.
bool GlobalStatsButtons(const PPCContext &in, u8 *base, u32 screen) {
  const u32 r = RankObject(screen), pressed = bd::mem::load<u32>(screen + 64);
  const bool detail = bd::mem::load<u32>(screen + 2332) == 1;
  // (2.0: a box of ours over the table, and a few frames after: its buttons are not the table's)
  static u32 s_quiet = 0;
  if (g_pages.menu) {  // (the encyclopedia: the Universe menu has the buttons, EncyclopediaButtons)
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (g_pages.global && !g_pages.options && detail && (g_step != Step::kIdle || s_quiet)) {
    s_quiet = g_step != Step::kIdle ? 10 : s_quiet - 1;
    bd::mem::store<u32>(screen + 64, 0);
    ApplyTable(r);
    return true;
  }
  const u32 kind = kGlobalOrder[g_pages.section % kGlobalPages];
  if (!g_pages.global) {
    if (!(pressed & kY) || detail || g_pages.page)
      return false;
    g_pages.global = true;
    g_pages.section = 0;
    g_hist = {};
    g_pages.global_place = bd::mem::load<u32>(r + 56);
    g_pages.global_title = bd::mem::load<u32>(r + 8848);
    g_pages.global_champ = bd::mem::load<u32>(r + 8900);
    BuildGlobal(in, base);
    OpenTable(in, base, r);
    BD_INFO("[univers] statistics: open ({} rows)", g_pages.table.size());
  } else if (!detail) {  // closed meanwhile
    RestoreTableLayout(r);
    bd::mem::store<u32>(r + 8848, g_pages.global_title);
    bd::mem::store<u32>(r + 8900, g_pages.global_champ);
    g_pages.global = false;
    return false;
  } else if ((pressed & kB) && !g_pages.options && kind == 11 && g_hist.a < kNobody) {  // (a duel: the pairs again)
    g_hist.a = g_hist.b = kNobody;
    BuildGlobal(in, base);
    ShowTablePage(in, base, r, 1);
  } else if ((pressed & (kA | kX)) && !g_pages.options && g_universe_menu) {
    g_screen = screen;  // (the box is followed from this screen's update, sub_824D3458)
    if (pressed & kX)
      AskSection(in, base);
    else if (kind == 9)
      AskPastShows(in, base);
    else if (kind == 11)
      AskHeadToHead(in, base);
    else if (kind == 13)
      AskSlammy(in, base);
  } else if (pressed & kB) {
    bd::mem::store<u32>(r + 56, g_pages.global_place);
    bd::mem::store<u32>(r + 8848, g_pages.global_title);
    bd::mem::store<u32>(r + 8900, g_pages.global_champ);
    CloseTable(in, base, r);
    g_pages.global = false;
    BD_INFO("[univers] statistics: closed");
  } else if (pressed & (kLB | kRB)) {
    g_pages.section = (g_pages.section + (pressed & kRB ? 1 : kGlobalPages - 1)) % kGlobalPages;
    BuildGlobal(in, base);
    ShowTablePage(in, base, r, 1);
  } else {
    const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
    const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
    const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
    const u32 pages = u32((g_pages.table.size() + kTableRows - 1) / kTableRows);
    if ((pressed & up) && g_pages.table_page > 1)
      ShowTablePage(in, base, r, g_pages.table_page - 1);
    else if ((pressed & down) && g_pages.table_page < pages)
      ShowTablePage(in, base, r, g_pages.table_page + 1);
  }
  bd::mem::store<u32>(screen + 64, 0);
  if (g_pages.global)
    ApplyTable(r);
  return true;
}

}  // namespace

// The rankings' list rows and its top block are drawn again by the game (sub_82552A78,
// sub_82552240, R in r3): while our STATISTICS page shows, our texts go back on after them.
REX_EXTERN(__imp__sub_82552A78);
extern "C" REX_FUNC(sub_82552A78) {
  const u32 r = ctx.r3.u32;
  __imp__sub_82552A78(ctx, base);
  if (TablePage(g_pages.page) || g_pages.global)
    ApplyTable(r);
}

REX_EXTERN(__imp__sub_82552240);
extern "C" REX_FUNC(sub_82552240) {
  const u32 r = ctx.r3.u32;
  __imp__sub_82552240(ctx, base);
  if (TablePage(g_pages.page) || g_pages.global)
    ApplyTable(r);
}

bool CardButtons(const PPCContext &in, u8 *base, u32 screen);  // MATCH CARDS: X chooses the winner

void ChoiceColumns(u32 screen);  // left / right in our two-column choice boxes
namespace {
bool ScheduleButtons(const PPCContext &in, u8 *base, u32 screen);  // Y on SCHEDULE: a day's cell
bool ShowEditButtons(const PPCContext &in, u8 *base, u32 screen);  // Y on SHOW EDIT: its matches
}

void Wwe12MouseProbeTick(int kind, const PPCContext &ctx, u8 *base);  // wwe12_mouse_probe.cpp (dev)
extern "C" REX_FUNC(sub_824D20A0) {
  Wwe12MouseProbeTick(2, ctx, base);
  const u32 screen = ctx.r3.u32;
  ChoiceColumns(screen);
  AnnounceChampions(ctx, base, true);
  FlushNews(ctx, base);
  if (CardButtons(ctx, base, screen))
    return;
  if (ScheduleButtons(ctx, base, screen))
    return;
  if (ShowEditButtons(ctx, base, screen))
    return;
  Wwe12MenuLineButtons(ctx, base, screen);  // (only zeroes the press it takes: the screen goes on)
  if (bd::mem::try_load<u32>(screen) == kSuperstarPageVtbl) {
    if (SuperstarPageButtons(ctx, base, screen))
      return;
  } else if (g_pages.page && bd::mem::try_load<u32>(g_pages.screen) != kSuperstarPageVtbl) {
    ClosePages(ctx, base);  // his page closed meanwhile
  }
  // Dev (wwe12_universe_probe): the buttons of a Superstar's page and of RANKINGS, and the shared
  // layout as each shows it (LB / RB pressed: logs/umsi_<screen>_<n>.txt), for the pages to come.
  if (REXCVAR_GET(wwe12_universe_probe) && bd::mem::load<u32>(kInUniverseFlag) == 1) {
    const u32 vtbl = bd::mem::try_load<u32>(screen), pressed = bd::mem::load<u32>(screen + 64);
    if (pressed)
      BD_INFO("[univers] probe: screen {:08X} (vtable {:08X}) buttons 0x{:X}, +224 {}", screen,
              vtbl, pressed, bd::mem::load<u32>(screen + 224));
    if (pressed && (vtbl == kSuperstarPageVtbl || vtbl == kRankingVtbl)) {
      static u32 s_dumps = 0;
      if ((pressed & 0x300) && s_dumps < 8) {
        const char *what = vtbl == kSuperstarPageVtbl ? "superstar" : "rankings";
        DumpPageLayout(ctx, base, fmt::format("umsi_{}_{}.txt", what, s_dumps).c_str(), false);
        // the rankings screen's own layout (R+296, R = the Universe menu's +264)
        const u32 r = g_universe_menu ? bd::mem::load<u32>(g_universe_menu + 264) : 0;
        const u32 layout = r ? bd::mem::load<u32>(r + 296) : 0;
        BD_INFO("[univers] probe: Universe menu {:08X}, rankings {:08X}, its layout {:08X}",
                g_universe_menu, r, layout);
        if (layout)
          DumpPageLayout(ctx, base, fmt::format("rlay_{}_{}.txt", what, s_dumps).c_str(), false,
                         layout);
        ++s_dumps;
      }
    }
  }
  if (!Enabled() || bd::mem::try_load<u32>(screen) != kRankingVtbl ||
      bd::mem::load<u32>(kInUniverseFlag) != 1) {
    __imp__sub_824D20A0(ctx, base);
    return;
  }
  if (g_rank.screen != screen && GlobalStatsButtons(ctx, base, screen))
    return;
  RankEditPrompt();
  const u32 r = RankObject(screen), pressed = bd::mem::load<u32>(screen + 64);
  const bool detail = bd::mem::load<u32>(screen + 2332) == 1;  // a title's ranking is open
  if (!detail && (pressed & kA) && g_rank.screen != screen && RankShow() >= 0) {  // (a title it hasn't: no ranking)
    const u32 u = UniverseBlock(ctx, base), kind = bd::mem::load<u32>(r + 56) + 1;
    bool there = false;
    for (u32 t = 0; u && t < 23; ++t)
      there = there || bd::mem::load<u8>(u + kShowRecords + u32(RankShow()) * kShowRecordSize + 904 + t) == kind;
    if (!there)
      bd::mem::store<u32>(screen + 64, pressed & ~u32(kA));
  }
  if (g_rank.screen != screen) {
    if (g_rank.screen)
      RankEditEnd();
    if (!(pressed & kX) || !detail || RankCount(r) < 3 ||
        Call(ctx, base, __imp__sub_82A39CE8, bd::mem::load<u32>(r + 8848)) != 0) {
      __imp__sub_824D20A0(ctx, base);
      return;
    }
    g_rank.screen = screen;
    g_rank.held = false;
    const u32 page = bd::mem::load<u32>(screen + 28);
    g_rank.cursor = page == 0 ? 1 : std::min(RankCount(r) - 1, 5 + (page - 1) * 12);
    BD_INFO("[univers] ranking edit: on (title {}, {} ranked)", bd::mem::load<u32>(r + 8848),
            RankCount(r));
    if (REXCVAR_GET(wwe12_universe_probe))
      DumpRankLayout(r);
  } else if (!detail || (pressed & (kB | kX))) {
    BD_INFO("[univers] ranking edit: off");
    RankEditEnd();
  } else {
    // up / down as the screen's list reads them: masks by its direction S+20 (sub_824D2148)
    const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
    const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
    const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
    if (pressed && REXCVAR_GET(wwe12_universe_probe))
      BD_INFO("[univers] ranking edit: buttons 0x{:X} (list direction {})", pressed, dir);
    const u32 n = RankCount(r);
    u32 next = g_rank.cursor;
    if ((pressed & up) && g_rank.cursor > 1)
      next = g_rank.cursor - 1;
    else if ((pressed & down) && g_rank.cursor + 1 < n)
      next = g_rank.cursor + 1;
    const bool swap = next != g_rank.cursor && g_rank.held;
    if (swap)
      RankSwap(ctx, base, r, g_rank.cursor, next);
    g_rank.cursor = next;
    if (pressed & kA)
      g_rank.held = !g_rank.held;
    const u32 page = RankPage(g_rank.cursor);
    if (page != bd::mem::load<u32>(screen + 28)) {
      // as the screen's own list does (sub_824D2148): the page and its "moved" (vtable slot 6);
      // then the rows (vtable slot 20, sub_82552A78 inside)
      const u32 down = page > bd::mem::load<u32>(screen + 28);
      bd::mem::store<u32>(screen + 28, page);
      Call(ctx, base, __imp__sub_823D35B8, screen, down ? 2u : 1u);
      Call(ctx, base, __imp__sub_82552CE8, screen);  // the rows of the new page
    } else if (swap) {
      Call(ctx, base, __imp__sub_82552CE8, screen);  // the page's rows in their new order
    }
  }
  bd::mem::store<u32>(screen + 64, 0);  // the frame's buttons were ours
  if (g_rank.screen == screen)
    Light(r);
}


// ---- an added Superstar's allies and rivals --------------------------------------------------------
//
// A Superstar's relations: sub_826D4F98(U, id) (U = a view's +12: 180 records of 40 bytes, 7200 bytes,
// as sub_826CBCD0(view + 8, copy) copies them; the relation calls take view + 8) -> his record, +0..+16 five allies,
// +20..+36 five rivals (Superstar numbers, 512 = none; the place is the level, sub_826CBCE8 reads it,
// sub_826CD7F0 / sub_826CD600 change it; the game's start ones come from BATL/SAVE "WDR",
// sub_826BE3C0). An added Superstar (mods pack, wwe12_superstar_mods.cpp) takes a number whose
// relations the Universe already had: Damien Sandow at 116 had Eve as ally and four Divas as rivals
// (2026-11-05). The pack calls this once, when it makes the save's copy of his record again: his
// lists emptied, and his number taken out of everyone else's.
REX_EXTERN(__imp__sub_826D4F98);  // a Superstar's relations record (U, id)
REXCVAR_DEFINE_BOOL(wwe12_universe_added_relations, true, "WWE12",
                    "Universe: an added Superstar (mods) starts without allies or rivals (false = 1.0: he "
                    "kept those of his number's former Superstar).");

void Wwe12UniverseForgetRelations(const PPCContext &in, u8 *base, u32 id) {
  if (id >= 373 || !REXCVAR_GET(wwe12_universe_added_relations))
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 u = bd::mem::load<u32>(view + 12);  // (+4 is another table: cleared there by mistake at first)
  // anything to change? (a copy of the save first, once a session, as before RESET UNIVERSE)
  bool any = false;
  for (u32 y = 0; u && y < 373 && !any; ++y)
    if (const u32 rec = Call(x, base, __imp__sub_826D4F98, u, y))
      for (u32 k = 0; k < 10 && !any; ++k) {
        const u32 who = bd::mem::load<u32>(rec + k * 4);
        any = y == id ? who != 512 : who == id;
      }
  if (const u32 rec = u ? Call(x, base, __imp__sub_826D4F98, u, id) : 0) {
    std::string words;
    for (u32 k = 0; k < 10; ++k)
      words += fmt::format(" {:X}", bd::mem::load<u32>(rec + k * 4));
    BD_INFO("[univers] added Superstar {}: U 0x{:08X} record 0x{:08X}:{}", id, u, rec, words);
  }
  static bool s_backed_up = false;
  if (any && !s_backed_up)
    s_backed_up = BackupSave("Before an added Superstar's relations are cleared");
  if (any && !s_backed_up) {
    BD_WARN("[univers] added Superstar {}: no copy of the save, relations left as they are", id);
    any = false;
  }
  u32 own = 0, others = 0;
  for (u32 y = 0; any && y < 373; ++y) {
    const u32 rec = Call(x, base, __imp__sub_826D4F98, u, y);
    if (!rec)
      continue;
    for (u32 k = 0; k < 10; ++k) {
      const u32 at = rec + k * 4, who = bd::mem::load<u32>(at);
      if (y == id ? who != 512 : who == id) {
        bd::mem::store<u32>(at, 512);
        ++(y == id ? own : others);
      }
    }
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (any)
    BD_INFO("[univers] added Superstar {}: relations cleared ({} of his, {} in others' lists)", id,
          own, others);
}

// ---- a show's minimum roster (15 in the game) --------------------------------------------------
//
// The game wants 15 Superstars per show, tested in three places, each with its own 15:
// - sub_826D3B58(id) "can leave his show" (a transfer to another brand, or back to the default:
//   messages 51274 / 51275; also sub_8258A088): his show's roster sub_826D0598(show, 0, 0, 1)
//   must be > 15;
// - sub_82599DB0, a contract (message 51411): counts the show's Superstars with
//   sub_826CC0B8(show, id, ...) over all 373, needs 15;
// - sub_82583B78, a show's brands chosen in EDIT BRAND (message 51413): counts the Superstars of
//   the chosen brands (S + (brand + 66) * 4 = 1), needs 15, else S+428 = {0, 51413, 1}.
// With wwe12_universe_min_roster below 15: in the first two, the count is raised by 15 - minimum
// (only for the call made there, known by its return address); the third is redone after the
// game refused: our own count, and if it is enough, the game's own "accepted" end (the 13 shows'
// brands kept with sub_826CC0E0, the screen's done flag, sub_82550538). A copy of the save is made
// the first time a roster smaller than the game's minimum is let through.

REXCVAR_DEFINE_INT32(wwe12_universe_min_roster, 15, "WWE12",
                     "Universe: the fewest Superstars a show may have (the game's own is 15).");

REX_EXTERN(__imp__sub_826D3B58);  // roster: may this Superstar leave his show?
REX_EXTERN(__imp__sub_826D0598);  // roster: a show's size (show, 0, 0, 1)
REX_EXTERN(__imp__sub_826CC0B8);  // roster: is this Superstar on the show? (show, id)
REX_EXTERN(__imp__sub_82583B78);  // EDIT BRAND: the show's brands chosen
REX_EXTERN(__imp__sub_82A32DB8);  // Superstar: a woman?
REX_EXTERN(__imp__sub_826D2B50);  // Superstar: his brand
REX_EXTERN(__imp__sub_826CC0E0);  // show: set a brand (shows, brand, on)
REX_EXTERN(__imp__sub_82550538);  // EDIT BRAND: done
bool Wwe12TuCawRoster();  // wwe12_title_update.cpp: created Superstars count in a show's roster (TU2)

namespace {

constexpr u32 kGameMinRoster = 15;
constexpr u32 kLeaveCountReturn = 0x826D3C84;     // sub_826D3B58's call to sub_826D0598
constexpr u32 kContractCountReturn = 0x8259A028;  // sub_82599DB0's call to sub_826CC0B8
constexpr u32 kShowRosterText = 51413;

u32 MinRoster() {
  const int32_t min = REXCVAR_GET(wwe12_universe_min_roster);
  return u32(std::clamp<int32_t>(min, 1, int32_t(kGameMinRoster)));
}

bool SmallRosters() { return MinRoster() < kGameMinRoster; }

// The first time a roster under the game's minimum gets through: a copy of the save.
void SmallRosterBackup() {
  static bool s_done = false;
  if (!s_done)
    s_done = BackupSave("Before a show under 15 Superstars");
}

u32 g_contract_extra = 0;  // the contract count's remaining raise

}  // namespace

extern "C" REX_FUNC(sub_826D0598) {
  const u32 from = u32(ctx.lr);
  // r5 = 0: the count starts at number 100; other: at 0, created Superstars counted too (as TU2 passes it here)
  if (from == kLeaveCountReturn && Wwe12TuCawRoster())
    ctx.r5.u64 = 1;
  __imp__sub_826D0598(ctx, base);
  if (from == kLeaveCountReturn && SmallRosters()) {
    const u32 size = ctx.r3.u32;
    ctx.r3.u64 = size + (kGameMinRoster - MinRoster());
    static u32 s_logged = 0;
    if (size <= kGameMinRoster && ctx.r3.u32 > kGameMinRoster) {
      SmallRosterBackup();
      if (size != s_logged)  // asked every frame while a Superstar is chosen
        BD_INFO("[univers] roster: {} on the show, may leave (minimum {})", size, MinRoster());
      s_logged = size;
    }
  }
}

extern "C" REX_FUNC(sub_826CC0B8) {
  const u32 from = u32(ctx.lr);
  const u32 probe_rec = bd::mem::try_load<u32>(ctx.r3.u32), probe_brand = ctx.r4.u32;
  __imp__sub_826CC0B8(ctx, base);
  if (g_nxt_probe_lines < 60 && NxtProbeLive()) {
    static std::mutex s_lock;
    static std::set<u64> s_seen;
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_seen.insert((u64(from) << 32) | (u64(probe_rec) << 8) | probe_brand).second) {
      ++g_nxt_probe_lines;
      BD_INFO("[univers] NXT probe: show record {:08X} brand {} -> {} (from {:08X})", probe_rec, probe_brand,
              ctx.r3.u32, from);
    }
  }
  if (from == kContractCountReturn && ctx.r3.u32 == 0 && g_contract_extra) {
    --g_contract_extra;  // counted as on the show: the count reaches 15 with minimum - 15 fewer
    ctx.r3.u64 = 1;
  }
}

REX_EXTERN(__imp__sub_82599DB0);
extern "C" REX_FUNC(sub_82599DB0) {
  g_contract_extra = SmallRosters() ? kGameMinRoster - MinRoster() : 0;
  __imp__sub_82599DB0(ctx, base);
  g_contract_extra = 0;
}

extern "C" REX_FUNC(sub_82583B78) {
  const PPCContext in = ctx;
  const u32 s = ctx.r3.u32;
  const u32 before[3] = {bd::mem::load<u32>(s + 428), bd::mem::load<u32>(s + 432),
                         bd::mem::load<u32>(s + 436)};
  __imp__sub_82583B78(ctx, base);
  if (!SmallRosters() || before[1] == kShowRosterText || bd::mem::load<u32>(s + 432) != kShowRosterText)
    return;
  u32 count = 0;
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(in, base, __imp__sub_826D3218, id, 1) || Call(in, base, __imp__sub_82A32DB8, id) ||
        (!Wwe12TuCawRoster() && Call(in, base, __imp__sub_82A330D8, id) == 1))  // (TU2: created ones count)
      continue;
    const int32_t brand = int32_t(Call(in, base, __imp__sub_826D2B50, id));
    if (brand >= 0 && brand < 13 && bd::mem::load<u32>(s + (u32(brand) + 66) * 4) == 1)
      ++count;
  }
  BD_INFO("[univers] roster: show of {} Superstars (minimum {})", count, MinRoster());
  if (count < MinRoster())
    return;
  // Accepted after all: the refusal undone, then what the game does when there are 15.
  for (u32 k = 0; k < 3; ++k)
    bd::mem::store<u32>(s + 428 + k * 4, before[k]);
  SmallRosterBackup();
  for (u32 k = 0; k < 13; ++k)
    Call(in, base, __imp__sub_826CC0E0, bd::mem::load<u32>(s + 420), k,
         bd::mem::load<u32>(s + 264 + k * 4));
  bd::mem::store<u32>(bd::mem::load<u32>(s + 444), 1);
  Call(in, base, __imp__sub_82550538, s - 28);
}

// The title history: each change of a Universe title's holder, with the week (see StatsFile).
REX_EXTERN(__imp__sub_82A39FC8);  // a title's holder (title, place, 1)
void TitleChangeNews(const PPCContext &in, u8 *base, u32 title, u32 holder);  // (more news, below)
REX_EXTERN(__imp__sub_826D4DC8);  // card entry: a title match?
extern "C" REX_FUNC(sub_82A3A060) {
  const PPCContext in = ctx;
  const u32 title = ctx.r3.u32, holder = ctx.r4.u32 & 0xFFFF, place = ctx.r5.u32;
  const bool universe = Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1 && title < 23 &&
                        place < 2;
  const u32 old_holder = universe ? Call(in, base, __imp__sub_82A39FC8, title, place, 1) & 0xFFFF
                                  : 0;
  // ("ultimate" Universe) a show's title vacated: its tournament's seeds now, while its ranking is there (the game
  // empties it with the champion: none found after, test of 2026-11-13); refused when no tournament is possible
  if (universe && holder == kNobody && old_holder != kNobody && place == 0 && !VacantTitlesOn() &&
      !UltimateBeforeVacate(in, base, title))
    return;
  __imp__sub_82A3A060(ctx, base);
  if (!universe || old_holder == holder)
    return;
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  const u32 day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  const std::filesystem::path file = StatsFile();
  if (!file.empty())
    std::ofstream(file, std::ios::app)
        << "title " << title << ' ' << place << ' ' << holder << ' ' << old_holder << ' ' << day
        << '\n';
  BD_INFO("[univers] stats: title {} place {}: {} -> {} (day {}, from 0x{:08X})", title, place,
          old_holder, holder, day, u32(in.lr));
  TitleChangeNews(in, base, title, holder);
  if (place == 0 && holder < 512 && u32(in.lr) == 0x826D4208)  // (a match's result)
    g_title_match_change[title] = {holder, old_holder == kNobody, GetTickCount64()};
  else if (place == 0)
    g_news_champion.erase(title);  // (vacated, or given in a menu: the same one may win it again)
  if (holder == kNobody && place == 0 && !VacantTitlesOn())  // (on: asked on the Universe menu)
    UltimateTitleVacated(in, base, title);  // ("ultimate" Universe: a tournament for a show's title)
}

// More news (1.4): a cash-in's result, streaks (see MoreNewsText).
void DefenseNews(const PPCContext &in, u8 *base, u32 record, u32 day);
void WeeklyNews(const PPCContext &in, u8 *base);
void CardNews(const PPCContext &in, u8 *base, u32 booker, u32 entry, u32 i);
bool PpvCardNews(const PPCContext &x, u8 *base, u32 u, u32 day, const std::vector<std::pair<u32, u32>> &who);
void ContenderWonNews(u32 record, u32 winner_id);
void CashInNews(u32 id, bool won);
void StreakNews(const std::vector<std::pair<u32, bool>> &result, u32 day);

// The results of the Universe's matches (played or simulated): all go through
// sub_826CEF28(view, show, -, match, winner's place, loser's place, 1). The show: 0-9 the weekly
// shows, 10-22 the PPVs in the game's order (10 Royal Rumble, 11 Elimination Chamber, 12
// WrestleMania, ...); its matches: sub_826CCC38(view, show) +4 (104-byte records), +8 how many; a
// record's +0 = its match type (sub_82A2FA18(type) == 1: the Royal Rumble, whose result the game
// keeps with sub_826CCA20), +3 = 2 once played; its places: sub_826D4958(record, out, place), out
// +0 the Superstar (u16), +3 his side. The winners: the winner's side. Written to universe_stats.txt:
// "rumble <id> <won> <day>" for everyone in a Royal Rumble, "mania <id> <main event> <won> <day>" for
// everyone at WrestleMania (main event = the card's last match).
REX_EXTERN(__imp__sub_826CEF28);  // a Universe match's result
REX_EXTERN(__imp__sub_826CCC38);  // Universe view: a show's matches
REX_EXTERN(__imp__sub_826D4958);  // a match record: a place (record, out, place)
REX_EXTERN(__imp__sub_826D4F90);  // a match record: its places
REX_EXTERN(__imp__sub_82A2FA18);  // a match type: 1 = Royal Rumble

constexpr u32 kShowWrestleMania = 12;

// Money in the Bank: the briefcase's holder is U + 51004 (u16, 512 = nobody; the Royal Rumble's
// winner is U + 51000), read by sub_826CC718(view), set by sub_826CCA90(view, id, flag) right after a
// Money in the Bank match (type 76, sub_82A2F998) for its winner, cleared by sub_826CCAB8(view) when
// he cashes in: the cash-in match is added at the end of the card and the briefcase is cleared just
// after its result (seen 2026-10-27), or before the match on another path (sub_826C95E0). So the
// last result's Superstars are kept: at the clear, the holder's result in it is the cash-in's; if he
// was not in it, his next result is. Lines: "mitb <id> <day>" when he wins the briefcase,
// "cashin <id> <won> <day>" for the cash-in.
REX_EXTERN(__imp__sub_826CCA90);  // Money in the Bank: the briefcase's new holder
REX_EXTERN(__imp__sub_826CCAB8);  // Money in the Bank: the briefcase cashed in (holder cleared)

constexpr u32 kBriefcaseHolder = 51004;
u32 g_cashed_holder = 512;               // the holder cleared before his cash-in's result
std::vector<std::pair<u32, bool>> g_last_result;  // the last match's Superstars, won or not

void AppendStats(const std::vector<std::string> &lines) {
  const std::filesystem::path file = StatsFile();
  if (lines.empty() || file.empty())
    return;
  std::ofstream f(file, std::ios::app);
  for (const std::string &l : lines)
    f << l << '\n';
}

u32 UniverseDay(const PPCContext &in, u8 *base) {
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  return u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
}

// ---- two briefcases (1.4, wwe12_universe_mitb_briefcases = 2) ------------------------------------
//
// The game has one holder (U + 51004, its flag byte U + 51006). With two briefcases, the PPV has a Money in the Bank
// match per brand (MakeSecondMitb below) and both winners hold one: the first winner of the day is set by the game,
// the second is only written to universe_stats.txt ("mitb <id> <day>", BriefcaseHolders). Everything the game does
// with its holder is then done for either one:
// - its "is he the holder?" tests (sub_826CC718 compared with a Superstar: the briefcase at his entrance
//   sub_826C0910, in the match sub_82DEA688, the stories' role 20 sub_826DB518, sub_826E6238, sub_826D7A40) answer yes
//   for both (the callers by their return address, the Superstar in their register);
// - the cash-in offer after a champion's match (sub_82554460, then the prompt sub_82554670, the cash-in match
//   sub_826EB3B0 and the clear sub_826CCAB8) is asked for the game's holder, then for the other one, who is put in
//   U + 51004 for it: the game's own cash-in then runs for him. The clear writes "mitbclear"; the one left becomes the
//   game's holder again at the next offer or Universe menu.
REX_EXTERN(__imp__sub_826CC718);  // Money in the Bank: the game's holder (view)
REX_EXTERN(__imp__sub_82554460);  // after a match: may the holder cash in? (menu)

bool TwoBriefcases() { return Enabled() && REXCVAR_GET(wwe12_universe_mitb_briefcases) >= 2; }

std::map<u32, u8> g_mitb_flag;  // the flag byte each holder was given (U + 51006)
// 2.0: every holder who may cash in now, asked one after the other (the first one's box is open, a NO asks the next)
struct CashOffer {
  u32 id, title;  // (title: MATCH CARDS + 4096)
};
std::vector<CashOffer> g_offers;

void SetGameHolder(u32 u, u32 id) {
  bd::mem::store<u16>(u + kBriefcaseHolder, u16(id));
  const auto it = g_mitb_flag.find(id);
  bd::mem::store<u8>(u + kBriefcaseHolder + 2, it != g_mitb_flag.end() ? it->second : 0);
}

// The game's holder while another one is asked or cashes in (put in U + 51004 for it): put back after a NO to all, after
// the cash-in, or at the next Universe menu when a save was loaded in between. (A women's holder is never the game's.)
u32 g_men_holder = 512;
u8 g_men_flag = 0;
bool g_men_known = false;     // (kept this session; else read from the lines)
bool g_other_cashing = false;  // a holder who isn't the game's cashes in: the match is going on
u32 g_cash_title = 255;       // the title the player just said YES for (for sub_826C9128 below)
void PutMenHolderBack(u32 u) {
  if (g_men_known) {
    bd::mem::store<u16>(u + kBriefcaseHolder, u16(g_men_holder));
    bd::mem::store<u8>(u + kBriefcaseHolder + 2, g_men_flag);
  } else {
    const auto &h = BriefcaseHolders(bd::mem::load<u32>(u + kUniverseDay));
    SetGameHolder(u, h.empty() ? 512 : h.front());
  }
  BD_INFO("[univers] Money in the Bank: {} is the game's holder again", bd::mem::load<u16>(u + kBriefcaseHolder));
  g_men_known = g_other_cashing = false;
}
// is the Superstar in U + 51004 a women's briefcase's winner?
bool WomanInGameHolder(u32 u) {
  const u32 now = bd::mem::load<u16>(u + kBriefcaseHolder);
  if (!WomenEvents() || now >= 512)
    return false;
  const auto &won = WomenToday(bd::mem::load<u32>(u + kUniverseDay)).won;
  return std::find(won.begin(), won.end(), now) != won.end();
}

// The game's holder made one of the holders when it has none (a cash-in cleared it).
void FillGameHolder(u32 u) {
  if (!u || !Enabled())
    return;
  WomenToday(bd::mem::load<u32>(u + kUniverseDay));
  if (WomanInGameHolder(u))
    PutMenHolderBack(u);
  g_men_known = g_other_cashing = false;
  g_offers.clear();
  if (!TwoBriefcases())
    return;
  const u32 now = bd::mem::load<u16>(u + kBriefcaseHolder);
  const auto &h = BriefcaseHolders(bd::mem::load<u32>(u + kUniverseDay));
  if (now < 512 || h.empty())
    return;
  SetGameHolder(u, h.front());
  BD_INFO("[univers] Money in the Bank: {} holds the game's briefcase again", h.front());
}

// For the Mod Maker's served scenes (wwe12_arena_pages.cpp): should the Money in the Bank scene that is being read
// show the blue (SmackDown) briefcase? Yes with two briefcases when the game's holder (the one cashing in: he is put
// in U + 51004 for it) won SmackDown's match; with no holder (the scene of the win itself), the last briefcase won.
bool Wwe12MitbBlue() {
  if (!TwoBriefcases())
    return false;
  const u32 rec = bd::mem::try_load<u32>(0x8317FA08);
  if (!rec)
    return false;
  const u32 u = rec + 0x3F394;  // (the Universe block, sub_82683A30)
  const u32 holder = bd::mem::load<u16>(u + kBriefcaseHolder);
  BriefcaseHolders(bd::mem::load<u32>(u + kUniverseDay));  // (reads the brands)
  const auto it = g_mitb_brand.find(holder);
  const u32 brand = holder < 512 && it != g_mitb_brand.end() ? it->second : g_mitb_last_brand;
  BD_INFO("[univers] Money in the Bank scene: holder {}, briefcase of brand {} ({})", holder, brand,
          brand == 1 ? "blue" : "red");
  return brand == 1;
}

// Is the match's first Superstar a woman? Her briefcase is the white one: the women's Money in the Bank match, their
// holder's cash-in, the scene of the win. (The places' table, as wwe12_arena_pages.cpp's WearsLook: a place's +16 is
// the Superstar x 100 + attire x 10 + kind.)
bool Wwe12MitbWhite(const PPCContext &in, uint8_t *base) {
  if (!WomenEvents())
    return false;
  const u32 manager = bd::mem::try_load<u32>(0x8317C84C);
  for (u32 place = 0; manager && place < 16; ++place)
    if (const u32 id = bd::mem::load<u32>(manager + 132 + place * 48 + 16) / 100; id && id < 512) {
      PPCContext x = in;
      x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
      const bool woman = Call(x, base, __imp__sub_82A32DB8, id) != 0;
      BD_INFO("[univers] Money in the Bank briefcase read: first Superstar {} ({})", id, woman ? "a woman: white" : "a man");
      return woman;
    }
  return false;
}

extern "C" REX_FUNC(sub_826CCA90) {
  const u32 id = ctx.r4.u32;
  const u32 u = bd::mem::load<u32>(ctx.r3.u32 + 4);
  if (WomenEvents() && u && id < 512) {
    PPCContext x = ctx;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    if (Call(x, base, __imp__sub_82A32DB8, id)) {  // (the women's briefcase: the men's holder stays the game's)
      const u32 day = bd::mem::load<u32>(u + kUniverseDay);
      AppendStats({fmt::format("wmitb {} {}", id, day)});
      g_women_dirty = true;
      g_mitb_flag[id] = ctx.r5.u8;
      BD_INFO("[univers] women's Money in the Bank: {} holds the white briefcase", id);
      return;
    }
  }
  if (Enabled() && id < 512) {
    const u32 day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
    const u32 now = u ? bd::mem::load<u16>(u + kBriefcaseHolder) : 512;
    // the second briefcase: a briefcase already won today by another
    bool second = false;
    if (TwoBriefcases() && u && now < 512 && now != id) {
      const auto &h = BriefcaseHolders(day);
      second = std::find(h.begin(), h.end(), now) != h.end() && g_mitb_day == day && [&] {
        std::ifstream f(StatsFile());
        std::string line;
        u32 i = 0, d = 0;
        while (std::getline(f, line))
          if (std::sscanf(line.c_str(), "mitb %u %u", &i, &d) == 2 && i == now && d == day)
            return true;
        return false;
      }();
    }
    // the briefcase's colour: the brand of the match he won (its men were all of one brand), "mitbbrand" line
    const u32 brand = Call(ctx, base, __imp__sub_826D2B50, id);
    BD_INFO("[univers] Money in the Bank: {} holds the {} briefcase (brand {})", id, second ? "second" : "game's", brand);
    AppendStats({fmt::format("mitb {} {}", id, day), fmt::format("mitbbrand {} {} {}", id, brand, day)});
    g_mitb_last_brand = brand;
    g_mitb_dirty = true;
    g_mitb_flag[id] = ctx.r5.u8;
    if (second)
      return;  // the game's holder stays (the first of the day)
  }
  __imp__sub_826CCA90(ctx, base);
}

// 2.0 regeneration: the Superstar asked about sits in a non-volatile register of the caller (r28-r31), which
// non_volatile_as_local keeps out of ctx. Recorded where the caller gets it (docs/rendu_2_0.md, palier 3):
//   sub_826C0910  r29 = sub_82A35618's result (call 0x826C0B48)
//   sub_82DEA688  r30 = its own r3 at entry
//   sub_826DB518  r28 = sub_826BA5F0's result (call 0x826DB574), the Superstar at +8
//   sub_826E6238  r31 = sub_82A31FD0's result (call 0x826E625C)
//   sub_826D7A40  r31 = sub_826BA5F0's result (call 0x826D7A78), the Superstar at +8
thread_local u32 t_holder_ask_826C0910 = 0, t_holder_ask_82DEA688 = 0, t_holder_ask_826DB518 = 0,
                 t_holder_ask_826E6238 = 0, t_holder_ask_826D7A40 = 0;
REX_EXTERN(__imp__sub_82A35618);
extern "C" REX_FUNC(sub_82A35618) {
  const u32 from = u32(ctx.lr);
  __imp__sub_82A35618(ctx, base);
  if (from == 0x826C0B48)
    t_holder_ask_826C0910 = ctx.r3.u32;
}
REX_EXTERN(__imp__sub_82DEA688);
extern "C" REX_FUNC(sub_82DEA688) {
  t_holder_ask_82DEA688 = ctx.r3.u32;
  __imp__sub_82DEA688(ctx, base);
}
REX_EXTERN(__imp__sub_826BA5F0);
extern "C" REX_FUNC(sub_826BA5F0) {
  const u32 from = u32(ctx.lr);
  __imp__sub_826BA5F0(ctx, base);
  if (from == 0x826DB574)
    t_holder_ask_826DB518 = ctx.r3.u32;
  else if (from == 0x826D7A78)
    t_holder_ask_826D7A40 = ctx.r3.u32;
}
REX_EXTERN(__imp__sub_82A31FD0);
extern "C" REX_FUNC(sub_82A31FD0) {
  const u32 from = u32(ctx.lr);
  __imp__sub_82A31FD0(ctx, base);
  if (from == 0x826E625C)
    t_holder_ask_826E6238 = ctx.r3.u32;
}

// sub_826CC718(view): the game's holder. For its "is he the holder?" callers, the Superstar asked about is answered
// when he holds either briefcase.
extern "C" REX_FUNC(sub_826CC718) {
  const u32 from = u32(ctx.lr);
  u32 asked = 512;
  if (TwoBriefcases() || WomenEvents()) {
    static std::atomic<bool> s_seen[5];
    switch (from) {
    case 0x826C0BE8:  // sub_826C0910 (entrance)
      asked = t_holder_ask_826C0910;
      Wwe12RegenCheck(s_seen[0], "MITB ask sub_826C0910 r29", asked, ctx.r29.u32);
      break;
    case 0x82DEA6B4:  // sub_82DEA688 (in the match)
      asked = t_holder_ask_82DEA688;
      Wwe12RegenCheck(s_seen[1], "MITB ask sub_82DEA688 r30", asked, ctx.r30.u32);
      break;
    case 0x826DB618:  // sub_826DB518 (a story's role 20)
      Wwe12RegenCheck(s_seen[2], "MITB ask sub_826DB518 r28", t_holder_ask_826DB518, ctx.r28.u32);
      asked = bd::mem::load<u32>(t_holder_ask_826DB518 + 8);
      break;
    case 0x826E6278:  // sub_826E6238
      asked = t_holder_ask_826E6238;
      Wwe12RegenCheck(s_seen[3], "MITB ask sub_826E6238 r31", asked, ctx.r31.u32);
      break;
    case 0x826D7A94:  // sub_826D7A40
      Wwe12RegenCheck(s_seen[4], "MITB ask sub_826D7A40 r31", t_holder_ask_826D7A40, ctx.r31.u32);
      asked = bd::mem::load<u32>(t_holder_ask_826D7A40 + 8);
      break;
    default: break;
    }
  }
  const u32 view = ctx.r3.u32;
  __imp__sub_826CC718(ctx, base);
  if (asked >= 512 || ctx.r3.u32 == asked)
    return;
  const u32 u = bd::mem::load<u32>(view + 4);
  if (!u)
    return;
  // (the women's holder: at her entrance and in the match; not for the stories, whose cash-in is on a man's title)
  if (from == 0x826C0BE8 || from == 0x82DEA6B4) {
    const auto women = WomenHolders(bd::mem::load<u32>(u + kUniverseDay));
    if (std::find(women.begin(), women.end(), asked) != women.end()) {
      ctx.r3.u64 = asked;
      return;
    }
  }
  if (!TwoBriefcases())
    return;
  const auto &h = BriefcaseHolders(bd::mem::load<u32>(u + kUniverseDay));
  if (std::find(h.begin(), h.end(), asked) != h.end())
    ctx.r3.u64 = asked;
}

// Our own test of a cash-in, after the match just shown (the game's refuses any match with a woman and looks at the titles
// 0, 1, 4 and 5 only): a match of two at most, played, with another Superstar of the holder's sex who is the champion of
// a singles title: a women's one for a women's holder, with wwe12_universe_cash_in_all any one a show uses.
REX_EXTERN(__imp__sub_826D21D8);  // Universe view: a match's state (view, match), 1 = its result is shown
REX_EXTERN(__imp__sub_826D09C8);  // Universe view: a match's card entry (view, out, match)
// (a title no show uses keeps its last champion forever: not one of those)
bool TitleOnShows(u32 u, u32 title) {
  for (const u32 k : WeeklyShowList(u))
    if (bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + title))
      return true;
  return false;
}
bool HolderMayCashIn(const PPCContext &in, u8 *base, u32 card, u32 id, u32 &title) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x600) & ~0xFu;
  const u32 out = x.r1.u32 + 0x200, u = Call(x, base, __imp__sub_82683A30, 0);
  const bool woman = Call(x, base, __imp__sub_82A32DB8, id) != 0;
  Call(x, base, __imp__sub_826D09C8, card + 4172, out, bd::mem::load<u32>(card + 56));
  if (!u || (!woman && !CashInAll()) ||
      Call(x, base, __imp__sub_826D21D8, card + 4172, bd::mem::load<u32>(card + 552)) != 1)
    return false;
  const u32 places = bd::mem::load<u8>(out + 2);
  if (!places || places > 2)
    return false;
  std::vector<u32> titles = {0, 1, 5, 4};  // (the game's order, then the others)
  for (u32 t = 0; t < 23; ++t)
    if (t > 1 && t != 4 && t != 5)
      titles.push_back(t);
  for (const u32 t : titles) {
    if (Call(x, base, __imp__sub_82A39CE8, t) || !Call(x, base, __imp__sub_82A39EF8, id, t, 1) || !TitleOnShows(u, t))
      continue;
    const u32 champion = Call(x, base, __imp__sub_82A39FC8, t, 0, 1) & 0xFFFF;
    if (champion >= 512 || champion == id || (Call(x, base, __imp__sub_82A32DB8, champion) != 0) != woman)
      continue;
    for (u32 p = 0; p < places; ++p)
      if (bd::mem::load<u16>(out + 16 + p * 12) == champion) {
        title = t;
        return true;
      }
  }
  return false;
}

// sub_82554460(menu): after a match, may the holder cash in (a champion of title 0, 1, 4 or 5 was in it)? Asked for
// the game's holder, then for the other ones (each put in U + 51004 for the game's test), then our own test. The first
// who may stays there, his title in card + 4096; the others wait for his NO (sub_825572C8 below).
extern "C" REX_FUNC(sub_82554460) {
  const u32 u = TwoBriefcases() || WomenEvents() || CashInAll() ? Call(ctx, base, __imp__sub_82683A30, 0) : 0;
  if (!u) {
    __imp__sub_82554460(ctx, base);
    return;
  }
  if (g_other_cashing && bd::mem::load<u16>(u + kBriefcaseHolder) < 512) {
    ctx.r3.u64 = 0;  // (a cash-in is on: nobody else's meanwhile)
    return;
  }
  if (g_men_known)  // (a box left without an answer)
    PutMenHolderBack(u);
  FillGameHolder(u);
  const u32 card = ctx.r3.u32, day = bd::mem::load<u32>(u + kUniverseDay);
  const u32 first = bd::mem::load<u16>(u + kBriefcaseHolder);
  const u8 first_flag = bd::mem::load<u8>(u + kBriefcaseHolder + 2);
  const u32 old_title = bd::mem::load<u32>(card + 4096);
  std::vector<u32> holders;
  if (first < 512)
    holders.push_back(first);
  if (TwoBriefcases())
    for (const u32 id : BriefcaseHolders(day))
      if (id != first)
        holders.push_back(id);
  const size_t men = holders.size();
  for (const u32 id : WomenHolders(day))
    holders.push_back(id);
  for (size_t k = 0; k < holders.size(); ++k) {
    const u32 id = holders[k];
    u32 title = 255;
    if (k < men) {
      if (id != first)
        SetGameHolder(u, id);
      bd::mem::store<u32>(card + 4096, 255);
      PPCContext c = ctx;
      __imp__sub_82554460(c, base);
      if (c.r3.u32)
        title = bd::mem::load<u32>(card + 4096);
    }
    if (title < 23 || HolderMayCashIn(ctx, base, card, id, title))
      g_offers.push_back({id, title});
  }
  bd::mem::store<u16>(u + kBriefcaseHolder, u16(first));
  bd::mem::store<u8>(u + kBriefcaseHolder + 2, first_flag);
  if (g_offers.empty()) {
    bd::mem::store<u32>(card + 4096, old_title);
    ctx.r3.u64 = 0;
    return;
  }
  std::string who;
  for (const CashOffer &o : g_offers)
    who += fmt::format(" {} (title {})", o.id, o.title);
  BD_INFO("[univers] Money in the Bank: may cash in now:{}; the game's holder is {}", who, first);
  g_men_holder = first, g_men_flag = first_flag, g_men_known = true;
  if (g_offers[0].id != first)
    SetGameHolder(u, g_offers[0].id);
  bd::mem::store<u32>(card + 4096, g_offers[0].title);
  ctx.r3.u64 = 1;
}

// The cash-in match, once the scene is chosen: sub_826C9128(view, match) looks for the champion of the titles 0, 1, 5
// and 4 in the match just played (its sub_82A39FC8 at 0x826C921C), then makes the match for that title
// (sub_826EB3B0). For another title (the women's, or any with wwe12_universe_cash_in_all), its first look is for the
// title the player was asked about, and the match is made for it.
REX_EXTERN(__imp__sub_826C9128);
REX_EXTERN(__imp__sub_826EB3B0);  // Universe: the cash-in match's card entry (entry, title, match, manager)
thread_local u32 t_cash_title = 255;
extern "C" REX_FUNC(sub_826C9128) {
  const u32 title = g_cash_title;
  g_cash_title = 255;
  t_cash_title = Enabled() && title < 23 && title != 0 && title != 1 && title != 4 && title != 5 ? title : 255;
  if (t_cash_title < 23)
    BD_INFO("[univers] Money in the Bank: the cash-in match is for the title {}", title);
  __imp__sub_826C9128(ctx, base);
  t_cash_title = 255;
}
extern "C" REX_FUNC(sub_82A39FC8) {
  if (t_cash_title < 23 && u32(ctx.lr) == 0x826C9220)
    ctx.r3.u64 = t_cash_title;
  __imp__sub_82A39FC8(ctx, base);
}
extern "C" REX_FUNC(sub_826EB3B0) {
  if (t_cash_title < 23)
    ctx.r4.u64 = t_cash_title;
  __imp__sub_826EB3B0(ctx, base);
}

// ---- injuries on / off (1.4, asked by players: "injured Superstars, two ends of career in my Universe") ---------
//
// A Superstar is put out of action by sub_826CEA88(view, id, 1): bit 31 of his Universe record's +92 with the week in
// +96 (sub_826D46E8), and he loses his #1 contender places; 0 brings him back. Callers with 1: a match's result
// (sub_826C55E0, only when his show keeps more than 15) and a story (sub_826E7A10). With wwe12_universe_injuries off,
// the 1 is refused (bringing back still works, so the injured of an older save come back as the game decides).
// (Coded once on 2026-10-27 and removed at the user's request; asked again for 1.4.)
REX_EXTERN(__imp__sub_826CEA88);  // Universe: put a Superstar out of action / back (view, id, on)
extern "C" REX_FUNC(sub_826CEA88) {
  if (Enabled() && !REXCVAR_GET(wwe12_universe_injuries) && ctx.r5.u32 == 1) {
    BD_INFO("[univers] injuries off: Superstar {} stays in action", ctx.r4.u32);
    return;
  }
  __imp__sub_826CEA88(ctx, base);
}

// MATCH CARDS' per-frame code (card C, its state C + 4164: 2 = the cash-in box is open). The box's answer
// (sub_8288EEF8(box): 1 = YES, then C + 540 = 1 and the cash-in; 0 = NO, sub_82554200) is read before the game: a NO
// while the other holder may cash in too puts him in U + 51004 and opens the same box for him (sub_82554670) once the
// message box is free (C + 528, set by the NO, cleared). So the player picks who cashes in: NO to the first, YES to
// the second.
REX_EXTERN(__imp__sub_825572C8);  // MATCH CARDS: per frame (card)
REX_EXTERN(__imp__sub_82554670);  // MATCH CARDS: the cash-in box (card)
REX_EXTERN(__imp__sub_8288EEF8);  // message box: its answer

extern "C" REX_FUNC(sub_825572C8) {
  const u32 card = ctx.r3.u32;
  if (InterferenceChoice(ctx, base, card))
    return;  // (our question asked again in the interference box)
  const u32 box = bd::mem::load<u32>(0x8324DEF0);
  int32_t answer = -3;
  if (!g_offers.empty() && bd::mem::load<u32>(card + 4164) == 2 && box && bd::mem::load<u32>(box + 1820) == 0)
    answer = int32_t(Call(ctx, base, __imp__sub_8288EEF8, box));
  const u32 u = answer == 0 || answer == 1 || answer == -2 ? Call(ctx, base, __imp__sub_82683A30, 0) : 0;
  if (!u) {
    __imp__sub_825572C8(ctx, base);
    return;
  }
  if (answer == 0 && g_offers.size() > 1) {
    // NO for this holder: the game would go on to the match at once (test of 2026-11-12), so the box is asked again for
    // the next one instead, before the game reads the NO (the box takes the new question).
    g_offers.erase(g_offers.begin());
    const CashOffer next = g_offers[0];
    SetGameHolder(u, next.id);
    bd::mem::store<u32>(card + 4096, next.title);
    Call(ctx, base, __imp__sub_82554670, card);
    BD_INFO("[univers] Money in the Bank: NO, now asking {} (title {}, box answer now {})", next.id, next.title,
            int32_t(Call(ctx, base, __imp__sub_8288EEF8, box)));
    return;
  }
  const CashOffer asked = g_offers[0];
  g_offers.clear();
  if (answer == 1)
    g_cash_title = asked.title;
  __imp__sub_825572C8(ctx, base);
  BD_INFO("[univers] Money in the Bank: box answered {} for {} (title {})", answer, asked.id, asked.title);
  if (answer != 1)
    PutMenHolderBack(u);  // (the next offer asks the game's holder first again)
  else if (asked.id != g_men_holder)
    g_other_cashing = true;
  else
    g_men_known = false;
}

extern "C" REX_FUNC(sub_826CCAB8) {
  const u32 u = bd::mem::load<u32>(ctx.r3.u32 + 4);
  const u32 holder = u ? bd::mem::load<u16>(u + kBriefcaseHolder) : 512;
  const bool woman = u && WomanInGameHolder(u);
  if (Enabled() && holder < 512) {
    AppendStats({fmt::format("{} {} {}", woman ? "wmitbclear" : "mitbclear", holder, UniverseDay(ctx, base))});
    g_mitb_dirty = g_women_dirty = true;
    const auto it = std::find_if(g_last_result.begin(), g_last_result.end(),
                                 [&](const auto &r) { return r.first == holder; });
    if (it != g_last_result.end()) {
      AppendStats({fmt::format("cashin {} {} {}", holder, it->second ? 1 : 0,
                               UniverseDay(ctx, base))});
      CashInNews(holder, it->second);
      BD_INFO("[univers] Money in the Bank: {} cashed in, {}", holder, it->second ? "won" : "lost");
    } else {
      g_cashed_holder = holder;
      BD_INFO("[univers] Money in the Bank: {} cashes in (result to come)", holder);
    }
  }
  __imp__sub_826CCAB8(ctx, base);
  if (u && (woman || g_other_cashing))
    PutMenHolderBack(u);
}

// The Royal Rumble's winner (U + 51000, set by sub_826CEF28 at its result): the women's is ours only, WrestleMania's
// main event keeps the men's.
REX_EXTERN(__imp__sub_826CCA20);
extern "C" REX_FUNC(sub_826CCA20) {
  const u32 id = ctx.r4.u32, u = bd::mem::load<u32>(ctx.r3.u32 + 4);
  if (WomenEvents() && u && id < 512) {
    PPCContext x = ctx;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    if (Call(x, base, __imp__sub_82A32DB8, id)) {
      AppendStats({fmt::format("wrumble {} {}", id, bd::mem::load<u32>(u + kUniverseDay))});
      g_women_dirty = true;
      BD_INFO("[univers] women's Royal Rumble: {} wins it (a women's title match at WrestleMania)", id);
      return;
    }
  }
  __imp__sub_826CCA20(ctx, base);
}

// ---- qualifying matches for Money in the Bank and the Elimination Chamber (as WWE '13 mods) ----------
//
// With wwe12_universe_qualifiers (off by default = the game's own PPVs), in the weeks before the PPV
// (Money in the Bank, show 16, July week 3; Elimination Chamber, show 11, February week 3; wherever
// the calendar puts them: the 2 weeks before, in its month) each weekly card gets one qualifying
// match: a one-on-one of two men, not a title match nor a special one. Its winner qualifies; the PPV's
// match (type 76 / an Elimination Chamber type) gets the qualified Superstars in its places when the
// PPV's card is written (the booker's record, before sub_826EAEB0), unless one is already elsewhere on
// that card. News (the game's writer sub_826D1630, its two unused types): type 6 "qualifying matches
// begin this week", type 5 "X has qualified", the event in the news' +14 / +15 (0x51, event); their
// texts (27068-27071, empty in WWE '12) are ours while such a news is drawn (sub_82559468 /
// sub_82559A08 read the news given in r4). Kept in universe_stats.txt: "qualifier <event> <year> <a>
// <b> <day>", "qualified <event> <year> <id> <day>", "qualbegin <event> <year>" (year = day / 336).

REX_EXTERN(__imp__sub_826D1630);  // Universe view: add a news (view, record of 16 bytes)
// "New Champion" (its type 7: +0 / +2 the new holders, u32 +4 the title) is written only when a champion was in the
// match and lost it (MATCH CARDS + 208, his place, 6 = none; sub_826D3418, matches of 5 at most): nothing for a vacant
// title decided there. Those title changes are kept here, and announced after the match's own news.
extern "C" REX_FUNC(sub_826D1630) {
  if (const u32 r = ctx.r4.u32; r && bd::mem::load<u8>(r + 12) == 7)
    if (const u32 title = bd::mem::load<u32>(r + 4); title < 23)
      g_news_champion[title] = bd::mem::load<u16>(r);
  __imp__sub_826D1630(ctx, base);
}
REX_EXTERN(__imp__sub_826D51A0);  // a news record: cleared

namespace {
constexpr u32 kNewsMarker = 0x51000000, kNewsQualified = 5, kNewsQualifying = 6;
constexpr u32 kEvents = 2;
struct QualEvent {
  u32 ppv;  // its PPV (show)
  const char *qualifying[5], *begin[5], *secured[5], *qualified[5];
};
const QualEvent kQualEvents[kEvents + 1] = {
    {},
    {16,
     {"MONEY IN THE BANK QUALIFYING MATCH", "MATCH DE QUALIFICATION MONEY IN THE BANK",
      "MONEY IN THE BANK QUALIFIKATION", "COMBATE CLASIFICATORIO MONEY IN THE BANK",
      "QUALIFICAZIONE MONEY IN THE BANK"},
     {"Money in the Bank qualifying matches begin this week. Superstars will compete for a place in "
      "the Money in the Bank Ladder Match!",
      "Les matchs de qualification pour Money in the Bank commencent cette semaine. Les Superstars "
      "vont se battre pour une place dans le Ladder Match Money in the Bank !",
      "Diese Woche beginnen die Qualifikationsmatches f\xC3\xBCr Money in the Bank. Die Superstars "
      "k\xC3\xA4mpfen um einen Platz im Money in the Bank Ladder Match!",
      "Esta semana empiezan los combates clasificatorios de Money in the Bank. \xC2\xA1Las Superstars "
      "luchar\xC3\xA1n por un puesto en la Money in the Bank Ladder Match!",
      "Questa settimana iniziano le qualificazioni per Money in the Bank. Le Superstar lotteranno per "
      "un posto nel Money in the Bank Ladder Match!"},
     {"MONEY IN THE BANK PLACE SECURED!", "PLACE ASSUR\xC3\x89" "E POUR MONEY IN THE BANK !",
      "PLATZ BEI MONEY IN THE BANK SICHER!", "\xC2\xA1PUESTO ASEGURADO EN MONEY IN THE BANK!",
      "POSTO ASSICURATO A MONEY IN THE BANK!"},
     {"%s has qualified for the Money in the Bank Ladder Match!",
      "%s s'est qualifi\xC3\xA9 pour le Ladder Match Money in the Bank !",
      "%s hat sich f\xC3\xBCr das Money in the Bank Ladder Match qualifiziert!",
      "\xC2\xA1%s se ha clasificado para la Money in the Bank Ladder Match!",
      "%s si \xC3\xA8 qualificato per il Money in the Bank Ladder Match!"}},
    {11,
     {"ELIMINATION CHAMBER QUALIFYING MATCH", "MATCH DE QUALIFICATION ELIMINATION CHAMBER",
      "ELIMINATION CHAMBER QUALIFIKATION", "COMBATE CLASIFICATORIO ELIMINATION CHAMBER",
      "QUALIFICAZIONE ELIMINATION CHAMBER"},
     {"Elimination Chamber qualifying matches begin this week. Superstars will compete for a place "
      "inside the Elimination Chamber!",
      "Les matchs de qualification pour l'Elimination Chamber commencent cette semaine. Les "
      "Superstars vont se battre pour une place dans l'Elimination Chamber !",
      "Diese Woche beginnen die Qualifikationsmatches f\xC3\xBCr die Elimination Chamber. Die "
      "Superstars k\xC3\xA4mpfen um einen Platz in der Elimination Chamber!",
      "Esta semana empiezan los combates clasificatorios de Elimination Chamber. \xC2\xA1Las "
      "Superstars luchar\xC3\xA1n por un puesto en la Elimination Chamber!",
      "Questa settimana iniziano le qualificazioni per l'Elimination Chamber. Le Superstar "
      "lotteranno per un posto nell'Elimination Chamber!"},
     {"ELIMINATION CHAMBER PLACE SECURED!", "PLACE ASSUR\xC3\x89" "E DANS L'ELIMINATION CHAMBER !",
      "PLATZ IN DER ELIMINATION CHAMBER SICHER!", "\xC2\xA1PUESTO ASEGURADO EN ELIMINATION CHAMBER!",
      "POSTO ASSICURATO NELL'ELIMINATION CHAMBER!"},
     {"%s has qualified for the Elimination Chamber!",
      "%s s'est qualifi\xC3\xA9 pour l'Elimination Chamber !",
      "%s hat sich f\xC3\xBCr die Elimination Chamber qualifiziert!",
      "\xC2\xA1%s se ha clasificado para la Elimination Chamber!",
      "%s si \xC3\xA8 qualificato per l'Elimination Chamber!"}}};

u32 g_news_event = 0;  // the event of the news being drawn (its texts are ours meanwhile)

// A news of ours: its event (+14 = 0x51, +15 the event; first version: +4 = 0x51000000 + event).
bool g_news_begin = false;  // the news being drawn is "qualifying matches begin"
// A draft news of ours (type 5, +14 = 0x52, +15 the new brand: 0 RAW, 1 SmackDown): the brand + 1 while drawn.
constexpr u8 kDraftMarker = 0x52;
constexpr u32 kDraftEvent = 100;  // (queued as event 100 + brand)
u32 g_news_draft = 0;
// More news of ours (1.4, "a lot more news"): type 5, +14 = 0x53, +15 the kind (kMore*): the kind + 1 while drawn.
constexpr u8 kMoreMarker = 0x53;
constexpr u32 kMoreEvent = 200;  // (queued as event 200 + kind)
// The game's own news types, queued as event 1000 + type (no marker: the game draws its own texts): 2 New Rivalry,
// 8 "Why %s Why?" (a turn to heel), 9 Fan Favorite (a turn to face) (titles 27062 / 27076 / 27074 by the type table
// 0x82023738, in the order of string.pac's news texts).
constexpr u32 kNativeEvent = 1000;
enum MoreKind : u32 {
  kCashInWon, kCashInLost, kStreak5, kStreak10, kStreak15, kLosing5,
  kMitbHeld, kDoubleGold, kReignWeeks, kFightingChamp, kMedical,
  kContenderWon, kContenderTriple, kContenderShowdown, kMystery, kMysteryPartner, kMomentumHigh, kMomentumLow, kTop5Out,
  kPastGlory, kHistoricReign, kWrestleManiaRep, kTeamsFinalized,
  kRivalFeud, kRivalDominant, kRivalPayback, kRematch, kSurpriseReturn,  // ("ultimate" Universe, 2026-11-13)
  kTourneyStart, kTourneyFinal,
  kTourneyStart8, kKotrStart, kKotrFinal, kKotrWinner, kKotrCrowned,  // (2.0 tournaments: 8 / 16, King of the Ring)
  kWomenRumble,  // (2.0: the women's Royal Rumble won)
  kSlammyStar, kSlammyDiva, kSlammyRivalry,  // (2.0: the year's Slammy Awards; {N} the year)
  kMoreKinds
};
// (its argument in the news' +10, u16, which the game neither clears nor reads: a title, title + 256 * another title
// or title + 256 * a number)
u32 g_news_more = 0;
u32 g_news_more_arg = 0;  // the news' +10 while drawn
bool g_news_woman = false;  // the news drawn is a woman's (its +0)
std::string g_more_title1, g_more_title2;  // ... its titles' names, and number (set by the drawing hooks)
std::string g_more_name2, g_more_name3, g_more_brand;     // ... and its 2nd / 3rd Superstars' names (+2, +4)
u32 g_more_number = 0;
REXCVAR_DEFINE_BOOL(wwe12_universe_more_news, true, "WWE12",
                    "Universe: more news (a Money in the Bank cash-in's result, winning streaks of 5, 10 and 15, "
                    "5 losses in a row).");

u32 NewsEvent(u32 rec) {
  g_news_begin = false;
  g_news_draft = 0;
  g_news_more = 0;
  if (!rec)
    return 0;
  const u32 type = bd::mem::load<u8>(rec + 12);
  if (type == kNewsQualified && bd::mem::load<u8>(rec + 14) == kMoreMarker) {
    g_news_more = std::min<u32>(bd::mem::load<u8>(rec + 15), kMoreKinds - 1) + 1;
    g_news_more_arg = bd::mem::load<u16>(rec + 10);
    return 0;
  }
  if (type == kNewsQualified && bd::mem::load<u8>(rec + 14) == kDraftMarker) {
    g_news_draft = (bd::mem::load<u8>(rec + 15) & 1) + 1;
    return 0;
  }
  if (type != kNewsQualified && type != kNewsQualifying)
    return 0;
  g_news_begin = type == kNewsQualifying ||
                 (bd::mem::load<u8>(rec + 14) == 0x51 && (bd::mem::load<u8>(rec + 15) & 0x80));
  const u32 e = bd::mem::load<u8>(rec + 14) == 0x51 ? bd::mem::load<u8>(rec + 15) & 0x7F
                : bd::mem::load<u32>(rec + 4) > kNewsMarker ? bd::mem::load<u32>(rec + 4) - kNewsMarker
                                                            : 0;
  return e <= kEvents ? e : 0;
}

struct Qualifier {
  u32 event, year, a, b;
  u32 b2 = 512, b3 = 512;  // (more news: a 2nd and 3rd Superstar, in the news' +2 / +4)
};
std::mutex g_qual_mutex;
std::vector<Qualifier> g_pending_news;  // news to add on the game's thread: {event, type, id}

// The Universe's day now (the qualifier lines of a later day belong to a future the save left: an
// older save loaded again; they are ignored).
u32 g_qual_today = ~0u;

// The qualifier lines of this year and event (their last number: their day).
std::vector<std::array<u32, 3>> QualLines(const char *kind, u32 event, u32 year) {
  std::vector<std::array<u32, 3>> out;
  std::ifstream f(StatsFile());
  std::string line, k;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    u32 ev = 0, yr = 0;
    if (!(is >> k) || k != kind || !(is >> ev >> yr) || ev != event || yr != year)
      continue;
    std::vector<u32> rest;
    for (u32 v; is >> v;)
      rest.push_back(v);
    if (!rest.empty() && rest.back() > g_qual_today)
      continue;
    out.push_back({rest.size() > 0 ? rest[0] : 0, rest.size() > 1 ? rest[1] : 0, 0});
  }
  return out;
}

// The event whose qualifying weeks hold this day (0: none).
u32 QualEventOn(u32 u, u32 day, u32 month) {
  const u32 week = (day / 7) % 4;
  for (u32 e = 1; e <= kEvents; ++e) {
    const u32 slot = PpvSlot(u, kQualEvents[e].ppv);
    if (slot >= 48)
      continue;
    const u32 m = slot / 4, w = slot % 4;
    if (month == m && week < w && week + 2 >= w)
      return e;
  }
  return 0;
}

// A qualifying match still to be played between these two: its event (0: none).
u32 PendingQualifier(u32 a, u32 b, u32 year) {
  for (u32 e = 1; e <= kEvents; ++e) {
    const auto quals = QualLines("qualifier", e, year);
    const auto done = QualLines("qualdone", e, year);
    for (const auto &q : quals)
      if ((q[0] == a && q[1] == b) || (q[0] == b && q[1] == a)) {
        const bool played = std::any_of(done.begin(), done.end(), [&](const auto &d) {
          return (d[0] == q[0] && d[1] == q[1]);
        });
        if (!played)
          return e;
      }
  }
  return 0;
}

void QueueNews(u32 event, u32 type, u32 id) {
  std::lock_guard<std::mutex> lock(g_qual_mutex);
  g_pending_news.push_back({event, 0, type, id});  // a = the news' type, b = its Superstar
}
void QueueNews3(u32 event, u32 id, u32 id2, u32 id3, u32 arg) {
  std::lock_guard<std::mutex> lock(g_qual_mutex);
  Qualifier q{event, arg, kNewsQualified, id};
  q.b2 = id2, q.b3 = id3;
  g_pending_news.push_back(q);
}
void QueueNews(u32 event, u32 type, u32 id, u32 arg) {
  std::lock_guard<std::mutex> lock(g_qual_mutex);
  g_pending_news.push_back({event, arg, type, id});  // (year = the more news' argument)
}
}  // namespace

void CashInNews(u32 id, bool won) {
  if (!REXCVAR_GET(wwe12_universe_more_news) || id >= 512)
    return;
  QueueNews(kMoreEvent + (won ? kCashInWon : kCashInLost), kNewsQualified, id);
  BD_INFO("[univers] news: {}'s cash-in {}", id, won ? "won" : "lost");
}

// The streak of each Superstar of this match, this result included ("res" lines of universe_stats.txt up to today).
void StreakNews(const std::vector<std::pair<u32, bool>> &result, u32 day) {
  if (!REXCVAR_GET(wwe12_universe_more_news))
    return;
  std::map<u32, std::pair<u32, u32>> streak;  // id -> {wins in a row, losses in a row}
  for (const auto &[id, won] : result)
    streak[id] = {0, 0};
  std::ifstream f(StatsFile());
  std::string line;
  u32 id = 0, won = 0, d = 0;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "res %u %u %u", &id, &won, &d) != 3 || d > day)
      continue;
    const auto it = streak.find(id);
    if (it == streak.end())
      continue;
    it->second = won ? std::make_pair(it->second.first + 1, 0u) : std::make_pair(0u, it->second.second + 1);
  }
  for (const auto &[i, w] : result) {
    auto &[wins, losses] = streak[i];
    if (w)
      ++wins, losses = 0;
    else
      wins = 0, ++losses;
    const int kind = w ? (wins == 5 ? kStreak5 : wins == 10 ? kStreak10 : wins == 15 ? kStreak15 : -1)
                       : (losses == 5 ? kLosing5 : -1);
    if (kind < 0)
      continue;
    QueueNews(kMoreEvent + u32(kind), kNewsQualified, i);
    BD_INFO("[univers] news: Superstar {} {} {} in a row", i, w ? wins : losses, w ? "wins" : "losses");
  }
}

// A "more news" line already written ("news <kind> <a> <b> <c>" in universe_stats.txt): each milestone once.
bool NewsDone(const std::string &key) {
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line))
    if (line == key)
      return true;
  return false;
}

void NewsOnce(const std::string &key, u32 kind, u32 id, u32 arg) {
  if (NewsDone(key))
    return;
  AppendStats({key});
  QueueNews(kMoreEvent + kind, kNewsQualified, id, arg);
  BD_INFO("[univers] news: {} (Superstar {})", key, id);
}

// Double Gold: the new holder of a title already holds another one (a tag title's two places count).
void TitleChangeNews(const PPCContext &in, u8 *base, u32 title, u32 holder) {
  if (!REXCVAR_GET(wwe12_universe_more_news) || holder >= 512 || title >= 23)
    return;
  // (only the titles the Universe uses: one that has changed hands in this save. The untracked old titles - ECW, WCW,
  // Hardcore... - keep their holders forever: tag champions "held" two titles, test of 2026-11-12)
  std::set<u32> used;
  for (const Reign &r : LoadReigns())
    used.insert(r.title);
  for (u32 other = 0; other < 23; ++other) {
    if (other == title || !used.count(other))
      continue;
    for (u32 place = 0; place < 2; ++place)
      if ((Call(in, base, __imp__sub_82A39FC8, other, place, 1) & 0xFFFF) == holder) {
        QueueNews(kMoreEvent + kDoubleGold, kNewsQualified, holder, title | (other << 8));
        BD_INFO("[univers] news: Double Gold, {} holds titles {} and {}", holder, title, other);
        return;
      }
  }
}

// Fighting Champion: a title match (the card entry's title flag, its byte 1 the title) won by the champion ("defense
// <title> <id> <day>"); at 6 and 10 defenses in a row of his reign, a news.
void DefenseNews(const PPCContext &in, u8 *base, u32 record, u32 day) {
  if (!REXCVAR_GET(wwe12_universe_more_news) || !record || !Call(in, base, __imp__sub_826D4DC8, record))
    return;
  const u32 title = bd::mem::load<u8>(record + 1);
  if (title >= 23)
    return;
  const u32 champ = Call(in, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;
  const auto it = std::find_if(g_last_result.begin(), g_last_result.end(), [&](const auto &r) { return r.first == champ; });
  if (champ >= 512 || it == g_last_result.end() || !it->second)
    return;
  AppendStats({fmt::format("defense {} {} {}", title, champ, day)});
  u32 since = 0;  // his reign's first day
  for (const Reign &r : LoadReigns(day))
    if (r.title == title && r.place == 0 && r.holder == champ && r.to_day == ~0u)
      since = r.from_day;
  u32 n = 0;
  std::ifstream f(StatsFile());
  std::string line;
  u32 t = 0, id = 0, d = 0;
  while (std::getline(f, line))
    if (std::sscanf(line.c_str(), "defense %u %u %u", &t, &id, &d) == 3 && t == title && id == champ && d >= since &&
        d <= day)
      ++n;
  if (n == 6 || n == 10)
    NewsOnce(fmt::format("news fighting {} {} {} {}", title, champ, since, n), kFightingChamp, champ, title | (n << 8));
  // Historic Reign: this reign ties the title's most defenses in one reign (4 or more), once a reign
  u32 best = 0;
  for (const Reign &r : LoadReigns(day)) {
    if (r.title != title || r.place != 0 || r.to_day == ~0u)
      continue;
    u32 c = 0;
    std::ifstream g(StatsFile());
    while (std::getline(g, line))
      if (std::sscanf(line.c_str(), "defense %u %u %u", &t, &id, &d) == 3 && t == title && id == r.holder &&
          d >= r.from_day && d < r.to_day)
        ++c;
    best = std::max(best, c);
  }
  if (best >= 4 && n == best)
    NewsOnce(fmt::format("news historic {} {} {}", title, champ, since), kHistoricReign, champ, title);
}

// Once a day, at the Universe menu: a briefcase held for over 3 months (84 days), reigns of 10, 25 and 52 weeks, and
// now and then a medical update for an injured Superstar (his Universe record's +92 bit 31, as sub_826CEA88 sets it).
// (2.0, the encyclopedia) once a week: each singles title's ranking, when it changed ("rank <title> <day> <ids...>", its
// first 10; a Superstar's STATISTICS show his places); in a year's first weeks the Slammy Awards' news of the last one.
void HistoryWeek(const PPCContext &ctx, u8 *base) {
  if (!Enabled() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;  // (a Universe view at in.r1 + 0x800)
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  static u32 s_week = ~0u;
  if (s_week == day / 7)
    return;
  s_week = day / 7;
  HistoryView h;
  LoadHistory(in, base, h);
  static u32 s_out = 0;
  if (!s_out)
    s_out = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  std::vector<std::string> lines;
  for (const u32 title : h.w.titles) {
    if (!s_out || Call(in, base, __imp__sub_82A39CE8, title))
      continue;
    const u32 view = in.r1.u32 + 0x800;
    Call(in, base, __imp__sub_826CDC48, view);
    const u32 n = std::min<u32>(Call(in, base, __imp__sub_826D2508, view, title, s_out, 180), 180);
    Call(in, base, __imp__sub_826CE098, view);
    std::vector<u32> ids;
    for (u32 k = 0; k < n && ids.size() < 10; ++k)
      if (const u32 id = bd::mem::load<u32>(s_out + k * 32); id < 512 && id != h.w.champions[title][0])
        ids.push_back(id);
    const hist::Rank *last = nullptr;
    for (const hist::Rank &r : h.t.ranks)
      if (r.title == title)
        last = &r;
    if (ids.empty() || (last && last->ids == ids))
      continue;
    std::string line = fmt::format("rank {} {}", title, day);
    for (const u32 id : ids)
      line += fmt::format(" {}", id);
    lines.push_back(line);
  }
  AppendStats(lines);
  BD_INFO("[univers] history: day {}, {} rankings kept", day, lines.size());
  if (day < hist::kYearDays || day % hist::kYearDays >= 28 || !REXCVAR_GET(wwe12_universe_more_news))
    return;
  const u32 year = day / hist::kYearDays - 1;
  const hist::Slammys s(h.w, h.t, year);
  const u32 arg = 23 | (year + 1) << 8;
  if (const hist::Pick p = s.Winner(hist::kSuperstar); p.there())
    NewsOnce(fmt::format("news slammy {}", year), kSlammyStar, p.a, arg);
  if (const hist::Pick p = s.Winner(hist::kDiva); p.there())
    NewsOnce(fmt::format("news slammydiva {}", year), kSlammyDiva, p.a, arg);
  const std::string key = fmt::format("news slammyrivalry {}", year);
  if (const hist::Pick p = s.Winner(hist::kRivalry); p.there() && !NewsDone(key)) {
    AppendStats({key});
    QueueNews3(kMoreEvent + kSlammyRivalry, p.a, p.b, kNobody, arg);
  }
}

void WeeklyNews(const PPCContext &in, u8 *base) {
  HistoryWeek(in, base);
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_more_news) || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;  // (a Universe view at x.r1 + 0x800, the calls below it)
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  static u32 s_day = ~0u;
  if (s_day == day)
    return;
  const bool first = s_day == ~0u;  // (the first look after a load: no random news)
  s_day = day;
  // the briefcase(s)
  {
    std::ifstream f(StatsFile());
    std::string line;
    u32 id = 0, d = 0;
    std::map<u32, u32> won;
    while (std::getline(f, line))
      if (std::sscanf(line.c_str(), "mitb %u %u", &id, &d) == 2 && d <= day)
        won[id] = d;
    std::vector<u32> holders = BriefcaseHolders(day);
    const u32 game = bd::mem::load<u16>(u + kBriefcaseHolder);
    if (game < 512 && std::find(holders.begin(), holders.end(), game) == holders.end())
      holders.push_back(game);
    for (const u32 h : holders)
      if (won.count(h) && day >= won[h] + 84)
        NewsOnce(fmt::format("news mitbheld {} {}", h, won[h]), kMitbHeld, h, 0);
  }
  // long reigns
  for (const Reign &r : LoadReigns(day)) {
    if (r.to_day != ~0u || r.place != 0 || r.holder >= 512 || r.title >= 23 || day < r.from_day)
      continue;
    const u32 weeks = (day - r.from_day) / 7;
    for (const u32 m : {10u, 25u, 52u})
      if (weeks >= m && weeks < m + 4)
        NewsOnce(fmt::format("news reign {} {} {} {}", r.title, r.holder, r.from_day, m), kReignWeeks, r.holder,
                 r.title | (m << 8));
  }
  // Past Glory: in the week before the Royal Rumble (PPV 10), a former winner still on the roster ("rumble <id> 1")
  {
    const u32 now = (day / 28) % 12 * 4 + (day / 7) % 4, rumble = PpvSlot(u, 10);
    if (rumble < 48 && (rumble == now || rumble == (now + 1) % 48)) {
      std::ifstream f(StatsFile());
      std::string line;
      u32 id = 0, won = 0, d = 0;
      std::vector<u32> winners;
      while (std::getline(f, line))
        if (std::sscanf(line.c_str(), "rumble %u %u %u", &id, &won, &d) == 3 && won && d < day &&
            std::find(winners.begin(), winners.end(), id) == winners.end() && Call(x, base, __imp__sub_826D3218, id, 1))
          winners.push_back(id);
      if (!winners.empty()) {
        static std::mt19937 s_pick{std::random_device{}()};
        const u32 who = winners[std::uniform_int_distribution<size_t>(0, winners.size() - 1)(s_pick)];
        NewsOnce(fmt::format("news pastglory {}", day / 336), kPastGlory, who, 0);
      }
    }
  }
  // the top 5 of each singles title the Universe uses (its ranking, sub_826D2508: 32-byte rows, +0 the Superstar):
  // one who drops out of it (and is not its champion) gets a news; one a week at most (113 in a year with 2 a day,
  // test of 2026-11-13); the first look after a load only keeps them
  {
    static std::map<u32, std::vector<u32>> s_top;
    static u32 s_out = 0;
    if (!s_out)
      s_out = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
    std::set<u32> used;
    for (const Reign &r : LoadReigns(day))
      used.insert(r.title);
    static u32 s_last_news = ~0u;
    u32 told = s_last_news != ~0u && day < s_last_news + 7 ? 1 : 0;
    for (const u32 title : used) {
      if (!s_out || title >= 23 || Call(x, base, __imp__sub_82A39CE8, title))
        continue;
      const u32 view = x.r1.u32 + 0x800;
      Call(x, base, __imp__sub_826CDC48, view);
      const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, title, s_out, 180), 5);
      Call(x, base, __imp__sub_826CE098, view);
      std::vector<u32> top;
      for (u32 k = 0; k < n; ++k)
        top.push_back(bd::mem::load<u32>(s_out + k * 32));
      const u32 champ = Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;
      if (!first && s_top.count(title))
        for (const u32 id : s_top[title])
          if (id < 512 && id != champ && told < 1 && std::find(top.begin(), top.end(), id) == top.end()) {
            QueueNews(kMoreEvent + kTop5Out, kNewsQualified, id, title);
            BD_INFO("[univers] news: {} drops out of title {}'s top 5", id, title);
            ++told;
            s_last_news = day;
          }
      s_top[title] = top;
    }
  }
  // ("ultimate" Universe) returns from injury noticed, and the week's rivalry news
  UltimateDaily(x, base, u, day, first);
  // a medical update, one week in four, for one injured Superstar
  static std::mt19937 s_random{std::random_device{}()};
  if (first || std::uniform_int_distribution<int>(0, 3)(s_random) != 0)
    return;
  std::vector<u32> injured;
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(x, base, __imp__sub_826D3218, id, 1))
      continue;
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    if (index >= 0 && (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u))
      injured.push_back(id);
  }
  if (injured.empty())
    return;
  const u32 who = injured[std::uniform_int_distribution<size_t>(0, injured.size() - 1)(s_random)];
  QueueNews(kMoreEvent + kMedical, kNewsQualified, who, 0);
  BD_INFO("[univers] news: medical update for {}", who);
}

// A card entry written (104 bytes: +1 its title, +2 its places, +6 its header: 1-8 MATCH #n, 9 MAIN EVENT, 10 #1
// CONTENDER'S MATCH (texts 27098 + n - 1); places at +16 + 12 * p: +0 the Superstar, u16, +3 his side, +6 = 1: shown
// as "???", a mystery opponent; seen with wwe12_universe_card_probe, 2026-11-12/13. (+7 is not the header: a "MATCH #1"
// with +7 = 8 had its news as a #1 contender's match, test of 2026-11-13.)): a news for a #1 contender's match (2 or 3 Superstars) and for a mystery
// opponent. Each card entry once (the same card can be written again).
constexpr u32 kContenderHeader = 10;  // a card entry's +6: "#1 CONTENDER'S MATCH"
void CardNews(const PPCContext &in, u8 *base, u32 booker, u32 entry, u32 i) {
  if (!REXCVAR_GET(wwe12_universe_more_news))
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  const u32 day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  static std::set<u64> s_done;
  const u64 key = (u64(bd::mem::try_load<u32>(booker)) << 32) ^ (u64(day) << 4) ^ i;
  const u32 places = std::min<u32>(bd::mem::load<u8>(entry + 2), 8), title = bd::mem::load<u8>(entry + 1);
  std::vector<std::pair<u32, u32>> who;  // Superstar, side
  u32 hidden_side = ~0u;
  for (u32 p = 0; p < places; ++p) {
    const u32 at = entry + 16 + p * 12, id = bd::mem::load<u16>(at);
    if (id >= 512)
      continue;
    if (bd::mem::load<u8>(at + 6) == 1)
      hidden_side = bd::mem::load<u8>(at + 3);
    else
      who.push_back({id, bd::mem::load<u8>(at + 3)});
  }
  if (who.empty() || s_done.count(key))
    return;
  if (bd::mem::try_load<u32>(booker) == 0x8203EB44 /* the PPV booker */ && u && PpvCardNews(x, base, u, day, who)) {
    s_done.insert(key);
    return;
  }
  if (hidden_side != ~0u) {
    // (a tag match: the hidden one is the partner of a Superstar on his side, test of 2026-11-13)
    s_done.insert(key);
    for (const auto &[id, side] : who)
      if (side == hidden_side) {
        QueueNews(kMoreEvent + kMysteryPartner, kNewsQualified, id, 0);
        BD_INFO("[univers] news: mystery partner for {}", id);
        return;
      }
    for (const auto &[id, side] : who)
      if (side != hidden_side) {
        QueueNews(kMoreEvent + kMystery, kNewsQualified, id, 0);
        BD_INFO("[univers] news: mystery opponent for {}", id);
        break;
      }
    return;
  }
  if (bd::mem::load<u8>(entry + 6) != kContenderHeader || title >= 23)
    return;
  s_done.insert(key);
  // (the news' picture shows its first Superstar's brand logo: one of the show's brand first - a SmackDown logo on a
  // RAW #1 contender's match, test of 2026-11-13)
  const u32 vtbl = bd::mem::try_load<u32>(booker);
  const u32 show_brand = vtbl == kBookerRaw ? 0 : vtbl == kBookerSmackDown ? 1 : ~0u;
  if (show_brand != ~0u)
    std::stable_partition(who.begin(), who.end(), [&](const auto &w) {
      return Call(x, base, __imp__sub_826D2B50, w.first) == show_brand;
    });
  if (who.size() == 2)
    QueueNews3(kMoreEvent + kContenderShowdown, who[0].first, who[1].first, 512, title);
  else if (who.size() >= 3)
    QueueNews3(kMoreEvent + kContenderTriple, who[0].first, who[1].first, who[2].first, title);
  else
    return;
  BD_INFO("[univers] news: #1 contender's match for title {} ({} Superstars)", title, who.size());
}

// Momentum (-50 .. 50, a Superstar's Universe record +102, set by sub_826D4710(record, value) only): a news when it
// rises to 40 or more (Unstoppable Force) or falls to -30 or less (Locker Room Doubts), texts by Jay. The record is
// U + index * 112 (index: sub_826D3320(id)).
REX_EXTERN(__imp__sub_826D4710);
extern "C" REX_FUNC(sub_826D4710) {
  const u32 rec = ctx.r3.u32;
  const int32_t before = rec ? int8_t(bd::mem::load<u8>(rec + 102)) : 0, after = std::clamp<int32_t>(ctx.r4.s32, -50, 50);
  const PPCContext in = ctx;
  __imp__sub_826D4710(ctx, base);
  const int kind = before < 40 && after >= 40 ? int(kMomentumHigh) : before > -30 && after <= -30 ? int(kMomentumLow) : -1;
  if (kind < 0 || !Enabled() || !REXCVAR_GET(wwe12_universe_more_news) || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || rec < u || (rec - u) % 112)
    return;
  const int32_t index = int32_t((rec - u) / 112);
  for (u32 id = 0; id < 512; ++id)
    if (int32_t(Call(x, base, __imp__sub_826D3320, id)) == index) {
      const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
      QueueNews(kMoreEvent + u32(kind), kNewsQualified, id, brand < 2 ? brand : 255);
      BD_INFO("[univers] news: momentum of {} {} -> {}", id, before, after);
      return;
    }
}

// A PPV card's match (CardNews): at WrestleMania (PPV 12), a match between two brands (each side all of one brand) gets
// "X will represent BRAND at WrestleMania" for its first Superstar (2 such news a card at most); at Survivor Series
// (PPV 21), a match of 6 or more between RAW and SmackDown gets "Teams Finalized" with both captains. Which PPV: the
// one of this week or the next in the calendar (U + 0xDDD0). True: a news was made.
bool PpvCardNews(const PPCContext &x, u8 *base, u32 u, u32 day, const std::vector<std::pair<u32, u32>> &who) {
  const u32 now = (day / 28) % 12 * 4 + (day / 7) % 4;
  const auto soon = [&](u32 ppv) {
    const u32 slot = PpvSlot(u, ppv);
    return slot < 48 && (slot == now || slot == (now + 1) % 48);
  };
  const bool mania = soon(12), series = soon(21);
  if (!mania && !series)
    return false;
  std::map<u32, std::set<u32>> brands;  // side -> brands
  std::map<u32, u32> first;             // side -> its first Superstar
  for (const auto &[id, side] : who) {
    brands[side].insert(Call(x, base, __imp__sub_826D2B50, id));
    first.emplace(side, id);
  }
  if (brands.size() != 2)
    return false;
  const auto a = brands.begin(), b = std::next(brands.begin());
  if (a->second.size() != 1 || b->second.size() != 1 || *a->second.begin() == *b->second.begin() ||
      *a->second.begin() > 1 || *b->second.begin() > 1)
    return false;
  if (series && who.size() >= 6) {
    QueueNews3(kMoreEvent + kTeamsFinalized, first[a->first], first[b->first], 512, 0);
    BD_INFO("[univers] news: Survivor Series teams finalized");
    return true;
  }
  static u32 s_mania_day = ~0u, s_mania_count = 0;
  if (!mania)
    return false;
  if (s_mania_day != day)
    s_mania_day = day, s_mania_count = 0;
  if (s_mania_count >= 2)
    return false;
  ++s_mania_count;
  const u32 id = first[a->first];
  QueueNews(kMoreEvent + kWrestleManiaRep, kNewsQualified, id, *a->second.begin());
  BD_INFO("[univers] news: {} represents brand {} at WrestleMania", id, *a->second.begin());
  return true;
}

// The winner of a #1 contender's match (entry +6 = 10) is the title's new #1 contender.
void ContenderWonNews(u32 record, u32 winner_id) {
  if (!REXCVAR_GET(wwe12_universe_more_news) || !record || bd::mem::load<u8>(record + 6) != kContenderHeader ||
      winner_id >= 512)
    return;
  const u32 title = bd::mem::load<u8>(record + 1);
  if (title >= 23)
    return;
  QueueNews(kMoreEvent + kContenderWon, kNewsQualified, winner_id, title);
  BD_INFO("[univers] news: {} is the new #1 contender for title {}", winner_id, title);
}

namespace {

// Titles won in a match that the game did not announce. A simulated match's result comes after its news (sub_826C8690):
// the next one does it, or the menus after a show's last match (menu: a title that was vacant only, a second later -
// for another one the game's own news may still come).
void AnnounceChampions(const PPCContext &in, u8 *base, bool menu) {
  if (g_title_match_change.empty() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  for (auto it = g_title_match_change.begin(); it != g_title_match_change.end();) {
    const auto [title, won] = *it;
    if (menu && (!won.vacant || GetTickCount64() - won.tick < 1000)) {
      ++it;
      continue;
    }
    it = g_title_match_change.erase(it);
    const auto said = g_news_champion.find(title);
    if (!REXCVAR_GET(wwe12_universe_more_news) || (said != g_news_champion.end() && said->second == won.holder))
      continue;
    g_news_champion[title] = won.holder;
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    Qualifier q{kNativeEvent + 7, title, 7, won.holder};
    q.b2 = Call(x, base, __imp__sub_82A39CE8, title) ? Call(x, base, __imp__sub_82A39FC8, title, 1, 1) & 0xFFFF : 512;
    BD_INFO("[univers] news: new champion {} / {} of title {} (not announced by the game)", won.holder, q.b2, title);
    std::lock_guard<std::mutex> lock(g_qual_mutex);
    g_pending_news.push_back(q);
  }
}

// The queued news, added on the game's thread (from the menus' input dispatch).
void FlushNews(const PPCContext &in, u8 *base) {
  std::vector<Qualifier> news;
  {
    std::lock_guard<std::mutex> lock(g_qual_mutex);
    news.swap(g_pending_news);
  }
  for (const Qualifier &n : news) {
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
    const u32 view = x.r1.u32 + 0x400, record = x.r1.u32 + 0x200;
    Call(x, base, __imp__sub_826CDC48, view);
    Call(x, base, __imp__sub_826D51A0, record);
    // one Superstar (its picture alone: the news shows a picture for each of +0 .. +8), the event
    // in the free +14 / +15 (0x51, event)
    bd::mem::store<u16>(record, u16(n.b < 512 ? n.b : 512));
    if (n.event >= kNativeEvent) {  // one of the game's own types
      bd::mem::store<u16>(record + 2, u16(n.b2 < 512 ? n.b2 : 512));
      bd::mem::store<u8>(record + 12, u8(n.event - kNativeEvent));
      if (n.event == kNativeEvent + 7)
        bd::mem::store<u32>(record + 4, n.year);  // (its title)
      Call(x, base, __imp__sub_826D1630, view, record);
      Call(x, base, __imp__sub_826CE098, view);
      BD_INFO("[univers] news: the game's type {} (Superstars {}, {})", n.event - kNativeEvent, n.b, n.b2);
      continue;
    }
    // the game shows type 5 only (its type 6 is never drawn): both are type 5, +15 bit 7 = "begin"
    if (n.event >= kMoreEvent) {
      bd::mem::store<u8>(record + 14, kMoreMarker);
      bd::mem::store<u8>(record + 15, u8(n.event - kMoreEvent));
      bd::mem::store<u16>(record + 10, u16(n.year));
      bd::mem::store<u16>(record + 2, u16(n.b2 < 512 ? n.b2 : 512));
      bd::mem::store<u16>(record + 4, u16(n.b3 < 512 ? n.b3 : 512));
    } else if (n.event >= kDraftEvent) {
      bd::mem::store<u8>(record + 14, kDraftMarker);
      bd::mem::store<u8>(record + 15, u8(n.event - kDraftEvent));
    } else {
      bd::mem::store<u8>(record + 14, 0x51);
      bd::mem::store<u8>(record + 15, u8(n.event | (n.a == kNewsQualifying ? 0x80 : 0)));
    }
    bd::mem::store<u8>(record + 12, u8(kNewsQualified));
    Call(x, base, __imp__sub_826D1630, view, record);
    Call(x, base, __imp__sub_826CE098, view);
    BD_INFO("[univers] qualifiers: news type {} for event {} (Superstar {})", n.a, n.event, n.b);
  }
}
}  // namespace

// A news drawn: its texts (sub_82559468 the line, sub_82559A08 the title; the news in r4).
// (a more news: its titles' names and number for its text)
void MoreNewsNames(const PPCContext &in, u8 *base, u32 rec) {
  if (!g_news_more)
    return;
  const u32 kind = g_news_more - 1, a = g_news_more_arg & 0xFF, b = g_news_more_arg >> 8;
  const bool momentum = kind == kMomentumHigh || kind == kMomentumLow || kind == kWrestleManiaRep;  // (a brand)
  g_more_title1 = a < 23 && !momentum ? TitleName(in, base, a) : std::string();
  g_more_brand = !momentum ? std::string() : a == 0 ? "RAW" : a == 1 ? "SmackDown" : "WWE";
  g_more_title2 = kind == kDoubleGold && b < 23 ? TitleName(in, base, b) : std::string();
  g_more_number = kind == kDoubleGold ? 0 : b;
  g_more_name2 = rec ? NameOf(in, base, bd::mem::load<u16>(rec + 2)) : std::string();
  g_more_name3 = rec ? NameOf(in, base, bd::mem::load<u16>(rec + 4)) : std::string();
}

bool WomanNews(const PPCContext &in, u8 *base, u32 rec) {
  const u32 id = rec ? bd::mem::load<u16>(rec) : 512;
  if (id >= 512)
    return false;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  return Call(x, base, __imp__sub_82A32DB8, id) != 0;
}

REX_EXTERN(__imp__sub_82559468);
extern "C" REX_FUNC(sub_82559468) {
  g_news_event = NewsEvent(ctx.r4.u32);
  MoreNewsNames(ctx, base, ctx.r4.u32);
  g_news_woman = WomanNews(ctx, base, ctx.r4.u32);
  __imp__sub_82559468(ctx, base);
  g_news_woman = false;
  g_news_event = 0;
  g_news_draft = 0;
  g_news_more = 0;
}
REX_EXTERN(__imp__sub_82559A08);
extern "C" REX_FUNC(sub_82559A08) {
  g_news_event = NewsEvent(ctx.r4.u32);
  MoreNewsNames(ctx, base, ctx.r4.u32);
  g_news_woman = WomanNews(ctx, base, ctx.r4.u32);
  __imp__sub_82559A08(ctx, base);
  g_news_woman = false;
  g_news_event = 0;
  g_news_draft = 0;
  g_news_more = 0;
}

// A news's picture: sub_82558FC8(screen S, news) names the six news pictures (elements 390-395, S+1040
// + i * 336 = sub_82550B68(name) of "newsBG_01".."newsBG_06" by sub_828366A8, the element's +204
// pointing there), hides them, then shows the one of the news's type (table 0x820236A8: type 5 =
// 392, newsBG_03, the blue globe). For our qualifying news its name becomes the PPV's own
// background (PPVbg_MinB, PPVbg_EC, as the calendar's), asked by the user (2026-11-05).
REXCVAR_DEFINE_BOOL(wwe12_universe_news_ppv_picture, true, "WWE12",
                    "Universe: the qualifying news show their PPV's picture (false = 1.0: the blue globe).");
REX_EXTERN(__imp__sub_82558FC8);
REX_EXTERN(__imp__sub_82550B68);  // a picture's reference from its name (out, name)
REX_EXTERN(__imp__sub_828366A8);  // a picture's reference set (to, reference as 8 bytes in r4)
extern "C" REX_FUNC(sub_82558FC8) {
  const PPCContext in = ctx;
  __imp__sub_82558FC8(ctx, base);
  const u32 event = NewsEvent(in.r4.u32);
  // A more news (1.4): a win or a title's the game's own "big win" picture (types 7 New Champion, 10-12 upset, Royal
  // Rumble, Money in the Bank: element 393, newsBG_04; table 0x820236A8 read from the image), a medical update the
  // injuries' (type 15: newsBG_01); the others (before a match, losses) keep the globe. Asked by the user, 2026-11-13.
  const u32 more = g_news_more;
  const char *more_bg = nullptr;
  if (more) {
    switch (more - 1) {
    case kCashInWon: case kStreak5: case kStreak10: case kStreak15: case kDoubleGold: case kReignWeeks:
    case kFightingChamp: case kContenderWon: case kWomenRumble: case kSlammyStar:
    case kSlammyDiva: case kSlammyRivalry:
      more_bg = "newsBG_04";
      break;
    case kMedical:
      more_bg = "newsBG_01";
      break;
    default:
      break;
    }
  }
  g_news_more = 0;
  if ((!event || !REXCVAR_GET(wwe12_universe_news_ppv_picture)) && !more_bg)
    return;
  static u32 s_names[kEvents + 3] = {};
  const u32 slot = more_bg ? (more_bg[9] == '4' ? kEvents + 1 : kEvents + 2) : event;
  u32 &name = s_names[slot];
  if (!name) {
    const char *text = more_bg ? more_bg : event == 1 ? "PPVbg_MinB" : "PPVbg_EC";
    name = REX_KERNEL_MEMORY()->SystemHeapAlloc(32, 0x10);
    if (!name)
      return;
    std::memset(bd::mem::at<char>(name), 0, 32);
    std::memcpy(bd::mem::at<char>(name), text, std::strlen(text));
  }
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 out = x.r1.u32 + 0x200;
  x.r3.u64 = out, x.r4.u64 = name;
  __imp__sub_82550B68(x, base);
  const u64 ref = bd::mem::load<u64>(out);
  x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  x.r3.u64 = in.r3.u32 + 1040 + 2 * 336;  // newsBG_03's, the type 5 picture's
  x.r4.u64 = ref;
  __imp__sub_828366A8(x, base);
}

// A news's Superstar name: sub_82559100(-, id), called only by the news text (sub_8255A558). For 12
// fixed numbers (115, 131, 135, 165, 182, 261, 272, 278, 330, 331, 338, 340) it gives a fixed text of
// string.pac (27950-27961, short names of THQ's), not the record's name (sub_82A32618, as for all
// the others). A mod's added superstar on one of those places had that text: Seth Rollins' news said
// "MVP has won the United States Championship!" with his own picture (a player, 2026-11-10). Those
// texts are used nowhere else. An added superstar's name is now his record's, as for the others.
REXCVAR_DEFINE_BOOL(wwe12_universe_news_added_names, true, "WWE12",
                    "Universe: the news name an added superstar by his own name (false: the game's fixed "
                    "texts for 12 numbers).");
REX_EXTERN(__imp__sub_82559100);
extern "C" REX_FUNC(sub_82559100) {
  const u32 id = ctx.r4.u32;
  if (REXCVAR_GET(wwe12_universe_news_added_names) && id < 512 && Wwe12AddedSuperstar(id)) {
    ctx.r3.u64 = id;
    __imp__sub_82A32618(ctx, base);  // (r3 = his name, as the game's own path returns it)
    return;
  }
  __imp__sub_82559100(ctx, base);
}

namespace {
// Our news texts (27068 / 27069 type 5, 27070 / 27071 type 6), for the news being drawn.
u32 DraftNewsText(u32 id) {
  static const char *const kTitle[2][5] = {
      {"DRAFTED TO RAW!", "DRAFT\xC3\x89 \xC3\x80 RAW !", "ZU RAW GEDRAFTET!", "\xC2\xA1" "DRAFTEADO A RAW!",
       "SCELTO DA RAW AL DRAFT!"},
      {"DRAFTED TO SMACKDOWN!", "DRAFT\xC3\x89 \xC3\x80 SMACKDOWN !", "ZU SMACKDOWN GEDRAFTET!",
       "\xC2\xA1" "DRAFTEADO A SMACKDOWN!", "SCELTO DA SMACKDOWN AL DRAFT!"}};
  static const char *const kLine[2][5] = {
      {"%s has been drafted to RAW!", "%s rejoint RAW lors du Draft !", "%s wurde zu RAW gedraftet!",
       "\xC2\xA1%s ha sido elegido para RAW en el Draft!", "%s passa a RAW con il Draft!"},
      {"%s has been drafted to SmackDown!", "%s rejoint SmackDown lors du Draft !",
       "%s wurde zu SmackDown gedraftet!", "\xC2\xA1%s ha sido elegido para SmackDown en el Draft!",
       "%s passa a SmackDown con il Draft!"}};
  const u32 brand = g_news_draft - 1;
  const bool title = id == 27068 || id == 27070;
  const char *text = title ? kTitle[brand][CurrentLang()] : kLine[brand][CurrentLang()];
  static u32 s_at[2][2] = {};
  u32 &at = s_at[brand][title];
  if (!at)
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(256, 0x10);
  if (!at)
    return 0;
  std::memset(bd::mem::at<char>(at), 0, 256);
  std::memcpy(bd::mem::at<char>(at), text, std::min<size_t>(std::strlen(text), 255));
  return at;
}

// The more news' texts (title, line; "%s" = the Superstar), in the 5 languages.
u32 MoreNewsText(u32 id) {
  struct Texts {
    const char *title[5], *line[5];
  };
  static const Texts kTexts[kMoreKinds] = {
      {{"CASHED IN!", "CASH-IN R\xC3\x89USSI !", "CASH-IN ERFOLGREICH!", "\xC2\xA1" "CANJE EXITOSO!",
        "CASH-IN RIUSCITO!"},
       {"%s cashed in the Money in the Bank briefcase and won the title!",
        "%s a encaiss\xC3\xA9 sa mallette Money in the Bank et remporte le titre !",
        "%s hat den Money-in-the-Bank-Koffer eingel\xC3\xB6st und den Titel gewonnen!",
        "\xC2\xA1%s canje\xC3\xB3 el malet\xC3\xADn de Money in the Bank y gan\xC3\xB3 el t\xC3\xADtulo!",
        "%s ha incassato la valigetta del Money in the Bank e ha vinto il titolo!"}},
      {{"CASH-IN FAILED!", "CASH-IN RAT\xC3\x89 !", "CASH-IN GESCHEITERT!", "\xC2\xA1" "CANJE FALLIDO!",
        "CASH-IN FALLITO!"},
       {"%s cashed in the Money in the Bank briefcase but came up short!",
        "%s a encaiss\xC3\xA9 sa mallette Money in the Bank, mais n'a pas remport\xC3\xA9 le titre !",
        "%s hat den Money-in-the-Bank-Koffer eingel\xC3\xB6st, aber den Titel verpasst!",
        "\xC2\xA1%s canje\xC3\xB3 el malet\xC3\xADn de Money in the Bank, pero no gan\xC3\xB3 el t\xC3\xADtulo!",
        "%s ha incassato la valigetta del Money in the Bank, ma non ha vinto il titolo!"}},
      // (ideas and English texts by Jay, a player, 2026-11-12)
      {{"WINNING STREAK", "S\xC3\x89RIE DE VICTOIRES", "SIEGESSERIE", "RACHA GANADORA", "SERIE VINCENTE"},
       {"%s is on a 5-match winning streak!", "%s encha\xC3\xAEne 5 victoires d'affil\xC3\xA9" "e !",
        "%s hat 5 Siege in Folge!", "\xC2\xA1%s lleva 5 victorias seguidas!", "%s ha vinto 5 incontri di fila!"}},
      {{"WINNING STREAK", "S\xC3\x89RIE DE VICTOIRES", "SIEGESSERIE", "RACHA GANADORA", "SERIE VINCENTE"},
       {"%s is on a 10-match winning streak!", "%s encha\xC3\xAEne 10 victoires d'affil\xC3\xA9" "e !",
        "%s hat 10 Siege in Folge!", "\xC2\xA1%s lleva 10 victorias seguidas!", "%s ha vinto 10 incontri di fila!"}},
      {{"UNBEATABLE!", "INVINCIBLE !", "UNBESIEGBAR!", "\xC2\xA1" "INVENCIBLE!", "IMBATTIBILE!"},
       {"%s is on a 15-match winning streak!", "%s encha\xC3\xAEne 15 victoires d'affil\xC3\xA9" "e !",
        "%s hat 15 Siege in Folge!", "\xC2\xA1%s lleva 15 victorias seguidas!", "%s ha vinto 15 incontri di fila!"}},
      {{"ICE COLD", "S\xC3\x89RIE NOIRE", "EISKALT", "MALA RACHA", "PERIODO NERO"},
       {"%s suffers a 5th straight defeat. Can the slump end?",
        "%s subit une 5e d\xC3\xA9" "faite d'affil\xC3\xA9" "e. La s\xC3\xA9rie noire va-t-elle s'arr\xC3\xAAter ?",
        "%s kassiert die 5. Niederlage in Folge. Kommt die Wende?",
        "%s sufre su 5.\xC2\xAA derrota seguida. \xC2\xBFPodr\xC3\xA1 remontar?",
        "%s subisce la 5\xC2\xAA sconfitta di fila. Riuscir\xC3\xA0 a riprendersi?"}},
      {{"MR. MONEY IN THE BANK", "MR. MONEY IN THE BANK", "MR. MONEY IN THE BANK", "MR. MONEY IN THE BANK",
        "MR. MONEY IN THE BANK"},
       {"%s has held the briefcase for over 3 months. When will the cash-in come?",
        "%s d\xC3\xA9tient la mallette depuis plus de 3 mois. Quand viendra l'encaissement ?",
        "%s hat den Koffer seit \xC3\xBC" "ber 3 Monaten. Wann wird er eingel\xC3\xB6st?",
        "%s tiene el malet\xC3\xADn desde hace m\xC3\xA1s de 3 meses. \xC2\xBF" "Cu\xC3\xA1ndo lo canjear\xC3\xA1?",
        "%s ha la valigetta da oltre 3 mesi. Quando la incasser\xC3\xA0?"}},
      {{"DOUBLE GOLD", "DOUBLE CHAMPION", "DOPPEL-GOLD", "DOBLE ORO", "DOPPIO ORO"},
       {"%s makes history by holding both the {T} and the {U} simultaneously!",
        "%s entre dans l'histoire en d\xC3\xA9tenant \xC3\xA0 la fois le {T} et le {U} !",
        "%s schreibt Geschichte: {T} und {U} gleichzeitig!",
        "\xC2\xA1%s hace historia con el {T} y el {U} a la vez!",
        "%s fa la storia con il {T} e il {U} insieme!"}},
      {{"WHO CAN STOP THEM?", "QUI POURRA L'ARR\xC3\x8ATER ?", "WER KANN DAS STOPPEN?",
        "\xC2\xBFQUI\xC3\x89N PUEDE PARARLO?", "CHI PU\xC3\x92 FERMARLO?"},
       {"%s has successfully defended the {T} for {N} total weeks as champion!",
        "%s d\xC3\xA9" "fend le {T} avec succ\xC3\xA8s depuis {N} semaines !",
        "%s hat den {T} seit {N} Wochen erfolgreich verteidigt!",
        "\xC2\xA1%s ha defendido el {T} durante {N} semanas!",
        "%s ha difeso il {T} per {N} settimane!"}},
      {{"FIGHTING CHAMPION", "CHAMPION COMBATTANT", "K\xC3\x84MPFENDER CHAMPION", "CAMPE\xC3\x93N LUCHADOR",
        "CAMPIONE COMBATTENTE"},
       {"%s has successfully retained the {T} {N} times in a row.",
        "%s a conserv\xC3\xA9 le {T} {N} fois d'affil\xC3\xA9" "e.",
        "%s hat den {T} {N}-mal in Folge verteidigt.",
        "%s ha retenido el {T} {N} veces seguidas.",
        "%s ha mantenuto il {T} {N} volte di fila."}},
      {{"MEDICAL UPDATE", "NOUVELLES M\xC3\x89" "DICALES", "MEDIZINISCHES UPDATE", "PARTE M\xC3\x89" "DICO",
        "AGGIORNAMENTO MEDICO"},
       {"%s has been spotted training at a performance facility.",
        "%s a \xC3\xA9t\xC3\xA9 aper\xC3\xA7u en train de s'entra\xC3\xAEner dans un centre de performance.",
        "%s wurde beim Training in einem Leistungszentrum gesehen.",
        "%s ha sido visto entrenando en un centro de alto rendimiento.",
        "%s \xC3\xA8 stato visto allenarsi in un centro di preparazione."}},
      {{"#1 CONTENDER", "N\xC2\xB0" "1 ASPIRANT", "HERAUSFORDERER NR. 1", "CONTENDIENTE N.\xC2\xBA" " 1",
        "SFIDANTE N. 1"},
       {"%s is officially the new #1 Contender for the {T}!",
        "%s est officiellement le nouvel aspirant n\xC2\xB0" "1 au {T} !",
        "%s ist offiziell der neue Herausforderer Nr. 1 auf den {T}!",
        "\xC2\xA1%s es oficialmente el nuevo contendiente n.\xC2\xBA" " 1 al {T}!",
        "%s \xC3\xA8 ufficialmente il nuovo sfidante n. 1 al {T}!"}},
      {{"TRIPLE THREAT STAKES", "ENJEU EN TRIPLE THREAT", "TRIPLE THREAT MIT EINSATZ", "TRIPLE AMENAZA EN JUEGO",
        "TRIPLE THREAT DECISIVO"},
       {"%s, {B} and {C} collide tonight to crown the next #1 Contender!",
        "%s, {B} et {C} s'affrontent ce soir pour d\xC3\xA9signer le prochain aspirant n\xC2\xB0" "1 !",
        "%s, {B} und {C} treffen heute Abend aufeinander, um den neuen Herausforderer Nr. 1 zu ermitteln!",
        "\xC2\xA1%s, {B} y {C} chocan esta noche para coronar al pr\xC3\xB3ximo contendiente n.\xC2\xBA" " 1!",
        "%s, {B} e {C} si scontrano stasera per decidere il prossimo sfidante n. 1!"}},
      {{"HIGH-STAKES SHOWDOWN", "CHOC D\xC3\x89" "CISIF", "ENTSCHEIDUNGSDUELL", "DUELO DECISIVO", "SFIDA DECISIVA"},
       {"%s and {B} collide tonight, with the winner earning a future shot at the {T}!",
        "%s et {B} s'affrontent ce soir : le vainqueur obtiendra un match pour le {T} !",
        "%s und {B} treffen heute Abend aufeinander: Der Sieger bekommt eine Chance auf den {T}!",
        "\xC2\xA1%s y {B} chocan esta noche: el ganador tendr\xC3\xA1 una oportunidad por el {T}!",
        "%s e {B} si scontrano stasera: il vincitore avr\xC3\xA0 un'occasione per il {T}!"}},
      {{"MYSTERY OPPONENT", "ADVERSAIRE MYST\xC3\x88RE", "MYSTERI\xC3\x96SER GEGNER", "RIVAL MISTERIOSO",
        "AVVERSARIO MISTERIOSO"},
       {"Rumors swirl backstage over who will step up to face %s tonight!",
        "Les rumeurs vont bon train en coulisses : qui affrontera %s ce soir ?",
        "Hinter den Kulissen brodeln die Ger\xC3\xBC" "chte: Wer tritt heute Abend gegen %s an?",
        "\xC2\xA1Los rumores corren entre bastidores sobre qui\xC3\xA9n se enfrentar\xC3\xA1 a %s esta noche!",
        "Nel backstage girano voci su chi affronter\xC3\xA0 %s stasera!"}},
      {{"MYSTERY PARTNER", "PARTENAIRE MYST\xC3\x88RE", "MYSTERI\xC3\x96SER PARTNER", "COMPA\xC3\x91" "ERO MISTERIOSO",
        "PARTNER MISTERIOSO"},
       {"Rumors swirl backstage over who will team with %s tonight!",
        "Les rumeurs vont bon train en coulisses : qui fera \xC3\xA9quipe avec %s ce soir ?",
        "Hinter den Kulissen brodeln die Ger\xC3\xBC" "chte: Wer bildet heute Abend ein Team mit %s?",
        "\xC2\xA1Los rumores corren entre bastidores sobre qui\xC3\xA9n har\xC3\xA1 equipo con %s esta noche!",
        "Nel backstage girano voci su chi far\xC3\xA0 coppia con %s stasera!"}},
      {{"UNSTOPPABLE FORCE", "FORCE IRR\xC3\x89SISTIBLE", "UNAUFHALTSAME KRAFT", "FUERZA IMPARABLE", "FORZA INARRESTABILE"},
       {"%s's momentum is at an all-time high: critics call this the most dangerous competitor on {R} right now.",
        "Le momentum de %s est au plus haut : les critiques y voient le concurrent le plus dangereux de {R} en ce moment.",
        "Das Momentum von %s ist auf einem Rekordhoch: Kritiker sehen hier den gef\xC3\xA4hrlichsten Konkurrenten bei {R}.",
        "El impulso de %s est\xC3\xA1 en su punto m\xC3\xA1s alto: la cr\xC3\xADtica lo ve como el rival m\xC3\xA1s peligroso "
        "de {R} ahora mismo.",
        "Il momentum di %s \xC3\xA8 al massimo: la critica lo considera il rivale pi\xC3\xB9 pericoloso di {R} in questo momento."}},
      {{"LOCKER ROOM DOUBTS", "DOUTES EN COULISSES", "ZWEIFEL IN DER KABINE", "DUDAS EN EL VESTUARIO",
        "DUBBI NELLO SPOGLIATOIO"},
       {"Whispers backstage question whether %s can bounce back from the current downward spiral.",
        "En coulisses, on se demande si %s pourra se relever de sa mauvaise pente actuelle.",
        "Hinter den Kulissen wird gefl\xC3\xBCstert, ob %s aus der aktuellen Abw\xC3\xA4rtsspirale herausfindet.",
        "Entre bastidores se preguntan si %s podr\xC3\xA1 salir de su mala racha actual.",
        "Nel backstage ci si chiede se %s riuscir\xC3\xA0 a riprendersi dalla sua spirale negativa."}},
      {{"TITLE PICTURE SHIFTS", "LA COURSE AU TITRE CHANGE", "DAS TITELRENNEN \xC3\x84NDERT SICH",
        "CAMBIOS EN LA LUCHA POR EL T\xC3\x8DTULO", "CAMBIA LA CORSA AL TITOLO"},
       {"%s drops out of the top 5 rankings for the {T}.",
        "%s sort du top 5 du classement pour le {T}.",
        "%s f\xC3\xA4llt aus den Top 5 der Rangliste f\xC3\xBCr den {T}.",
        "%s sale del top 5 del ranking por el {T}.",
        "%s esce dalla top 5 della classifica per il {T}."}},
      {{"PAST GLORY", "GLOIRE PASS\xC3\x89" "E", "VERGANGENER RUHM", "GLORIA PASADA", "GLORIA PASSATA"},
       {"Former Royal Rumble winner %s aims to repeat history as the Rumble approaches.",
        "Ancien vainqueur du Royal Rumble, %s veut r\xC3\xA9\xC3\xA9" "crire l'histoire \xC3\xA0 l'approche du Rumble.",
        "Der fr\xC3\xBChere Royal-Rumble-Sieger %s will vor dem Rumble Geschichte wiederholen.",
        "El exganador del Royal Rumble %s quiere repetir la historia ahora que se acerca el Rumble.",
        "L'ex vincitore della Royal Rumble %s punta a ripetere la storia con il Rumble alle porte."}},
      {{"HISTORIC REIGN", "R\xC3\x88GNE HISTORIQUE", "HISTORISCHE REGENTSCHAFT", "REINADO HIST\xC3\x93RICO",
        "REGNO STORICO"},
       {"%s approaches the all-time defense record for the {T}.",
        "%s approche le record de d\xC3\xA9" "fenses de l'histoire pour le {T}.",
        "%s n\xC3\xA4hert sich dem Allzeit-Rekord an Titelverteidigungen f\xC3\xBCr den {T}.",
        "%s se acerca al r\xC3\xA9" "cord hist\xC3\xB3rico de defensas del {T}.",
        "%s si avvicina al record storico di difese del {T}."}},
      {{"WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA"},
       {"%s will officially represent {R} at WrestleMania!",
        "%s repr\xC3\xA9sentera officiellement {R} \xC3\xA0 WrestleMania !",
        "%s wird {R} offiziell bei WrestleMania vertreten!",
        "\xC2\xA1%s representar\xC3\xA1 oficialmente a {R} en WrestleMania!",
        "%s rappresenter\xC3\xA0 ufficialmente {R} a WrestleMania!"}},
      {{"TEAMS FINALIZED", "\xC3\x89QUIPES COMPL\xC3\x88TES", "TEAMS STEHEN FEST", "EQUIPOS DEFINIDOS",
        "SQUADRE AL COMPLETO"},
       {"RAW and SmackDown squads are locked in ahead of Sunday's elimination showdown.",
        "Les \xC3\xA9quipes de RAW et SmackDown sont bouclé" "es avant le choc \xC3\xA0 \xC3\xA9limination de dimanche.",
        "Die Teams von RAW und SmackDown stehen vor dem Elimination-Duell am Sonntag fest.",
        "Los equipos de RAW y SmackDown est\xC3\xA1n definidos antes del duelo de eliminaci\xC3\xB3n del domingo.",
        "Le squadre di RAW e SmackDown sono pronte per la sfida a eliminazione di domenica."}},
      // ("ultimate" Universe, 2026-11-13; after WWE 2K14's rivalry news)
      {{"BAD BLOOD", "LA GUERRE CONTINUE", "B\xC3\x96SES BLUT", "MALA SANGRE", "SANGUE CATTIVO"},
       {"%s and {B} can't stand each other. This rivalry is far from over!",
        "%s et {B} ne se supportent plus. Cette rivalit\xC3\xA9 est loin d'\xC3\xAAtre termin\xC3\xA9" "e !",
        "%s und {B} k\xC3\xB6nnen sich nicht ausstehen. Diese Rivalit\xC3\xA4t ist noch lange nicht vorbei!",
        "\xC2\xA1%s y {B} no se soportan. Esta rivalidad est\xC3\xA1 lejos de terminar!",
        "%s e {B} non si sopportano. Questa rivalit\xC3\xA0 \xC3\xA8 tutt'altro che finita!"}},
      {{"DOMINATION", "DOMINATION", "DOMINANZ", "DOMINACI\xC3\x93N", "DOMINIO"},
       {"%s has beaten {B} {N} times this month. Does {B} have an answer?",
        "%s a battu {B} {N} fois ce mois-ci. {B} a-t-il encore une r\xC3\xA9ponse ?",
        "%s hat {B} diesen Monat {N}-mal besiegt. Hat {B} noch eine Antwort?",
        "%s ha vencido a {B} {N} veces este mes. \xC2\xBFTiene {B} alguna respuesta?",
        "%s ha battuto {B} {N} volte questo mese. {B} ha ancora una risposta?"}},
      {{"PAYBACK!", "LA REVANCHE !", "DIE REVANCHE!", "\xC2\xA1" "VENGANZA!", "LA RIVINCITA!"},
       {"%s got revenge on {B}! This rivalry just got even hotter.",
        "%s a pris sa revanche sur {B} ! Cette rivalit\xC3\xA9 s'enflamme encore.",
        "%s hat sich an {B} ger\xC3\xA4" "cht! Diese Rivalit\xC3\xA4t wird immer hei\xC3\x9F" "er.",
        "\xC2\xA1%s se veng\xC3\xB3 de {B}! Esta rivalidad est\xC3\xA1 m\xC3\xA1s caliente que nunca.",
        "%s si \xC3\xA8 vendicato di {B}! Questa rivalit\xC3\xA0 si fa sempre pi\xC3\xB9 accesa."}},
      {{"REMATCH CLAUSE", "CLAUSE DE REVANCHE", "REVANCHE-KLAUSEL", "CL\xC3\x81USULA DE REVANCHA",
        "CLAUSOLA DELLA RIVINCITA"},
       {"%s invokes the rematch clause: the {T} is on the line against {B}!",
        "%s fait valoir sa clause de revanche : le {T} est en jeu face \xC3\xA0 {B} !",
        "%s l\xC3\xB6st die Revanche-Klausel ein: Der {T} steht gegen {B} auf dem Spiel!",
        "\xC2\xA1%s invoca su cl\xC3\xA1usula de revancha: el {T} est\xC3\xA1 en juego contra {B}!",
        "%s fa valere la clausola della rivincita: il {T} \xC3\xA8 in palio contro {B}!"}},
      {{"SURPRISE RETURN!", "RETOUR SURPRISE !", "\xC3\x9C" "BERRASCHENDE R\xC3\x9C" "CKKEHR!", "\xC2\xA1" "REGRESO SORPRESA!",
        "RITORNO A SORPRESA!"},
       // (one "%s" only: the game fills one)
       {"%s is back! The crowd erupts for a surprise return after injury!",
        "%s est de retour ! La foule explose pour ce retour surprise apr\xC3\xA8s blessure !",
        "%s ist zur\xC3\xBC" "ck! Die Halle tobt bei dieser \xC3\xBC" "berraschenden R\xC3\xBC" "ckkehr nach der Verletzung!",
        "\xC2\xA1%s ha vuelto! \xC2\xA1" "El p\xC3\xBA" "blico estalla con este regreso sorpresa tras su lesi\xC3\xB3n!",
        "%s \xC3\xA8 tornato! Il pubblico esplode per questo ritorno a sorpresa dopo l'infortunio!"}},
      {{"TOURNAMENT ANNOUNCED", "TOURNOI ANNONC\xC3\x89", "TURNIER ANGEK\xC3\x9CNDIGT", "TORNEO ANUNCIADO",
        "TORNEO ANNUNCIATO"},
       {"The {T} is vacant! %s, {B}, {C} and one more contender enter a tournament to crown a new champion.",
        "Le {T} est vacant ! %s, {B}, {C} et un dernier pr\xC3\xA9tendant entrent dans un tournoi pour couronner "
        "un nouveau champion.",
        "Der {T} ist vakant! %s, {B}, {C} und ein weiterer Herausforderer k\xC3\xA4mpfen in einem Turnier um "
        "den Titel.",
        "\xC2\xA1" "El {T} est\xC3\xA1 vacante! %s, {B}, {C} y otro aspirante disputan un torneo por el t\xC3\xADtulo.",
        "Il {T} \xC3\xA8 vacante! %s, {B}, {C} e un altro sfidante si contendono il titolo in un torneo."}},
      {{"TOURNAMENT FINAL", "FINALE DU TOURNOI", "TURNIERFINALE", "FINAL DEL TORNEO", "FINALE DEL TORNEO"},
       {"%s and {B} have reached the final: the vacant {T} is on the line!",
        "%s et {B} sont en finale : le {T} vacant est en jeu !",
        "%s und {B} stehen im Finale: Der vakante {T} steht auf dem Spiel!",
        "\xC2\xA1%s y {B} llegan a la final: el {T} vacante est\xC3\xA1 en juego!",
        "%s e {B} sono in finale: il {T} vacante \xC3\xA8 in palio!"}},
      // (2.0) an 8-man tournament for a vacant title, and the King of the Ring
      {{"TOURNAMENT ANNOUNCED", "TOURNOI ANNONC\xC3\x89", "TURNIER ANGEK\xC3\x9CNDIGT", "TORNEO ANUNCIADO",
        "TORNEO ANNUNCIATO"},
       {"The {T} is vacant! %s, {B}, {C} and {N} more contenders enter a tournament to crown a new champion.",
        "Le {T} est vacant ! %s, {B}, {C} et {N} autres pr\xC3\xA9tendants entrent dans un tournoi pour couronner "
        "un nouveau champion.",
        "Der {T} ist vakant! %s, {B}, {C} und {N} weitere Herausforderer k\xC3\xA4mpfen in einem Turnier um "
        "den Titel.",
        "\xC2\xA1" "El {T} est\xC3\xA1 vacante! %s, {B}, {C} y {N} aspirantes m\xC3\xA1s disputan un torneo por el "
        "t\xC3\xADtulo.",
        "Il {T} \xC3\xA8 vacante! %s, {B}, {C} e altri {N} sfidanti si contendono il titolo in un torneo."}},
      {{"KING OF THE RING", "KING OF THE RING", "KING OF THE RING", "KING OF THE RING", "KING OF THE RING"},
       {"The King of the Ring tournament begins! %s, {B}, {C} and {N} more Superstars will fight for the crown.",
        "Le tournoi King of the Ring commence ! %s, {B}, {C} et {N} autres Superstars se battront pour la "
        "couronne.",
        "Das King-of-the-Ring-Turnier beginnt! %s, {B}, {C} und {N} weitere Superstars k\xC3\xA4mpfen um die Krone.",
        "\xC2\xA1" "Comienza el torneo King of the Ring! %s, {B}, {C} y {N} Superstars m\xC3\xA1s luchar\xC3\xA1n por "
        "la corona.",
        "Inizia il torneo King of the Ring! %s, {B}, {C} e altre {N} Superstar si contenderanno la corona."}},
      {{"KING OF THE RING FINAL", "FINALE DU KING OF THE RING", "KING-OF-THE-RING-FINALE", "FINAL DEL KING OF THE RING",
        "FINALE DEL KING OF THE RING"},
       {"%s and {B} have reached the King of the Ring final: one of them will be crowned!",
        "%s et {B} sont en finale du King of the Ring : l'un d'eux sera couronn\xC3\xA9 !",
        "%s und {B} stehen im Finale des King of the Ring: Einer von ihnen wird gekr\xC3\xB6nt!",
        "\xC2\xA1%s y {B} llegan a la final del King of the Ring: uno de ellos ser\xC3\xA1 coronado!",
        "%s e {B} sono in finale del King of the Ring: uno di loro sar\xC3\xA0 incoronato!"}},
      {{"LONG LIVE THE KING", "VIVE LE ROI", "LANG LEBE DER K\xC3\x96NIG", "LARGA VIDA AL REY", "LUNGA VITA AL RE"},
       {"%s is the new King of the Ring! His prize: a match for the {T}.",
        "%s est le nouveau King of the Ring ! Sa r\xC3\xA9" "compense : un match pour le {T}.",
        "%s ist der neue King of the Ring! Sein Preis: ein Match um den {T}.",
        "\xC2\xA1%s es el nuevo King of the Ring! Su premio: un combate por el {T}.",
        "%s \xC3\xA8 il nuovo King of the Ring! Il suo premio: un incontro per il {T}."}},
      {{"LONG LIVE THE KING", "VIVE LE ROI", "LANG LEBE DER K\xC3\x96NIG", "LARGA VIDA AL REY", "LUNGA VITA AL RE"},
       {"%s is the new King of the Ring!", "%s est le nouveau King of the Ring !", "%s ist der neue King of the Ring!",
        "\xC2\xA1%s es el nuevo King of the Ring!", "%s \xC3\xA8 il nuovo King of the Ring!"}},
      {{"WOMEN'S ROYAL RUMBLE", "ROYAL RUMBLE F\xC3\x89MININ", "ROYAL RUMBLE DER DAMEN", "ROYAL RUMBLE FEMENINO",
        "ROYAL RUMBLE FEMMINILE"},
       {"%s wins the Women's Royal Rumble and earns a title match at WrestleMania!",
        "%s remporte le Royal Rumble f\xC3\xA9minin et gagne un match de titre \xC3\xA0 WrestleMania !",
        "%s gewinnt den Royal Rumble der Damen und bekommt ein Titelmatch bei WrestleMania!",
        "\xC2\xA1%s gana el Royal Rumble femenino y tendr\xC3\xA1 un combate por el t\xC3\xADtulo en WrestleMania!",
        "%s vince il Royal Rumble femminile e ottiene un incontro per il titolo a WrestleMania!"}},
      {{"SUPERSTAR OF THE YEAR",
        "SUPERSTAR DE L'ANN\xC3\x89" "E",
        "SUPERSTAR DES JAHRES",
        "SUPERSTAR DEL A\xC3\x91O",
        "SUPERSTAR DELL'ANNO"},
       {"%s wins the Slammy Award for Superstar of the Year! Every winner of year {N} is in RANKINGS > STATISTICS.",
        "%s remporte le Slammy Award de la Superstar de l'ann\xC3\xA9" "e ! Tous les gagnants de l'ann\xC3\xA9" "e {N} sont dans CLASSEMENTS > STATISTIQUES.",
        "%s gewinnt den Slammy Award als Superstar des Jahres! Alle Sieger von Jahr {N} stehen in den STATISTIKEN der Ranglisten.",
        "\xC2\xA1%s gana el Slammy Award a la Superstar del a\xC3\xB1o! Todos los ganadores del a\xC3\xB1o {N} est\xC3\xA1n en las ESTAD\xC3\x8DSTICAS de los rankings.",
        "%s vince lo Slammy Award come Superstar dell'anno! Tutti i vincitori dell'anno {N} sono nelle STATISTICHE delle classifiche."}},
      {{"DIVA OF THE YEAR",
        "DIVA DE L'ANN\xC3\x89" "E",
        "DIVA DES JAHRES",
        "DIVA DEL A\xC3\x91O",
        "DIVA DELL'ANNO"},
       {"%s wins the Slammy Award for Diva of the Year!",
        "%s remporte le Slammy Award de la Diva de l'ann\xC3\xA9" "e !",
        "%s gewinnt den Slammy Award als Diva des Jahres!",
        "\xC2\xA1%s gana el Slammy Award a la Diva del a\xC3\xB1o!",
        "%s vince lo Slammy Award come Diva dell'anno!"}},
      {{"RIVALRY OF THE YEAR",
        "RIVALIT\xC3\x89 DE L'ANN\xC3\x89" "E",
        "RIVALIT\xC3\x84T DES JAHRES",
        "RIVALIDAD DEL A\xC3\x91O",
        "RIVALIT\xC3\x80 DELL'ANNO"},
       {"%s against {B}: the Slammy Award for Rivalry of the Year goes to them!",
        "%s contre {B} : le Slammy Award de la rivalit\xC3\xA9 de l'ann\xC3\xA9" "e est pour eux !",
        "%s gegen {B}: Der Slammy Award f\xC3\xBCr die Rivalit\xC3\xA4t des Jahres geht an sie!",
        "%s contra {B}: \xC2\xA1" "el Slammy Award a la rivalidad del a\xC3\xB1o es para ellos!",
        "%s contro {B}: lo Slammy Award per la rivalit\xC3\xA0 dell'anno va a loro!"}}};
  const u32 kind = g_news_more - 1;
  const bool title = id == 27068 || id == 27070;
  std::string text = title ? kTexts[kind].title[CurrentLang()] : kTexts[kind].line[CurrentLang()];
  const auto put = [&](const char *key, const std::string &value) {
    for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + value.size()))
      text.replace(at, std::strlen(key), value);
  };
  put("{T}", g_more_title1);
  put("{U}", g_more_title2);
  put("{N}", std::to_string(g_more_number));
  put("{B}", g_more_name2);
  put("{R}", g_more_brand);
  put("{C}", g_more_name3);
  static u32 s_at[2] = {};
  u32 &at = s_at[title];
  if (!at)
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(512, 0x10);
  if (!at)
    return 0;
  std::memset(bd::mem::at<char>(at), 0, 512);
  std::memcpy(bd::mem::at<char>(at), text.data(), std::min<size_t>(text.size(), 511));
  return at;
}

// The game's own news of a Royal Rumble / Money in the Bank winner (types 11 / 12, texts 27083-27086) are a man's
// ("MR. MONEY IN THE BANK!", "He can cash in...", the user 2026-12-25): a woman's while one is drawn.
u32 WomanNewsText(u32 id) {
  static const char *const kTexts[4][5] = {
      {"WOMEN'S ROYAL RUMBLE WINNER", "ROYAL RUMBLE F\xC3\x89MININ", "ROYAL RUMBLE DER DAMEN", "ROYAL RUMBLE FEMENINO",
       "ROYAL RUMBLE FEMMINILE"},
      {"%s has won the Women's Royal Rumble, winning her chance at a title at WrestleMania!",
       "%s a remport\xC3\xA9 le Royal Rumble f\xC3\xA9minin ! \xC3\x80 elle un match de titre \xC3\xA0 WrestleMania !",
       "%s hat den Royal Rumble der Damen gewonnen und bekommt ein Titelmatch bei WrestleMania!",
       "\xC2\xA1%s ha ganado el Royal Rumble femenino y tendr\xC3\xA1 un combate por el t\xC3\xADtulo en WrestleMania!",
       "%s ha vinto la Royal Rumble femminile e avr\xC3\xA0 un incontro per il titolo a WrestleMania!"},
      {"MS. MONEY IN THE BANK!", "MISS MONEY IN THE BANK !", "MISS MONEY IN THE BANK!",
       "\xC2\xA1MISS MONEY IN THE BANK!", "MISS MONEY IN THE BANK!"},
      {"%s has won a Women's Money in the Bank Match. She can cash in and challenge the current champion whenever she "
       "wants.",
       "%s a remport\xC3\xA9 un Money in the Bank f\xC3\xA9minin et peut d\xC3\xA9" "fier une championne \xC3\xA0 n'importe quel "
       "moment.",
       "%s hat das Money in the Bank Match der Damen gewonnen und kann somit die Championesse herausfordern.",
       "%s es la ganadora del Money in the Bank femenino. Desde ahora puede cobrar el dinero y retar a la campeona "
       "cuando le apetezca.",
       "%s ha vinto un Money in the Bank Match femminile e pu\xC3\xB2 sfidare la campionessa quando vuole."}};
  const char *text = kTexts[id - 27083][CurrentLang()];
  static u32 s_at[4] = {};
  u32 &at = s_at[id - 27083];
  if (!at)
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(512, 0x10);
  if (!at)
    return 0;
  std::memset(bd::mem::at<char>(at), 0, 512);
  std::memcpy(bd::mem::at<char>(at), text, std::min<size_t>(std::strlen(text), 511));
  return at;
}

u32 QualNewsText(u32 id) {
  if (g_news_woman && id >= 27083 && id <= 27086)
    return WomanNewsText(id);
  if (g_news_more && id >= 27068 && id <= 27071)
    return MoreNewsText(id);
  if (g_news_draft && id >= 27068 && id <= 27071)
    return DraftNewsText(id);
  const u32 e = g_news_event;
  if (!e || id < 27068 || id > 27071)
    return 0;
  const QualEvent &q = kQualEvents[e];
  const u32 lang = CurrentLang();
  const bool title = id == 27068 || id == 27070;
  const char *text = g_news_begin ? (title ? q.qualifying[lang] : q.begin[lang])
                                  : (title ? q.secured[lang] : q.qualified[lang]);
  static u32 s_at[kEvents + 1][2][4] = {};
  u32 &at = s_at[e][g_news_begin][id - 27068];
  if (!at)
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(512, 0x10);
  if (!at)
    return 0;
  std::memset(bd::mem::at<char>(at), 0, 512);
  std::memcpy(bd::mem::at<char>(at), text, std::min<size_t>(std::strlen(text), 511));
  return at;
}
}  // namespace

extern "C" REX_FUNC(sub_826CEF28) {
  const PPCContext in = ctx;
  const u32 view = ctx.r3.u32, show = ctx.r4.u32, match = ctx.r6.u32, winner = ctx.r7.u32;
  std::vector<std::string> lines;
  if (Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1) {
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const u32 out = x.r1.u32 + 0x200;
    const u32 entry = Call(x, base, __imp__sub_826CCC38, view, show);
    const u32 list = entry ? bd::mem::load<u32>(entry + 4) : 0;
    // the card: 8 records, the unused ones without places (entry +8 is not a count)
    u32 count = 0;
    for (u32 k = 0; list && k < 8; ++k)
      if (const u8 n = bd::mem::load<u8>(list + k * 104 + 2); n && n <= 40)
        count = k + 1;
    const u32 record = list && match < count ? list + match * 104 : 0;
    if (record && bd::mem::load<u8>(record + 3) != 2) {
      const bool rumble = Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u8>(record)) == 1;
      const bool mania = show == kShowWrestleMania;
      const u32 places = std::min<u32>(Call(x, base, __imp__sub_826D4F90, record), 40);
      Call(x, base, __imp__sub_826D4958, record, out, winner);
      const u32 winner_id = bd::mem::load<u16>(out), winner_side = bd::mem::load<u8>(out + 3);
      const u32 u = Call(x, base, __imp__sub_82683A30, 0);
      const u32 day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
      g_qual_today = day;
      // this match's Superstars (a cash-in is known when the briefcase is cleared)
      g_last_result.clear();
      std::string sides;  // (2.0, match history) " <id>:<side>" for each Superstar
      for (u32 p = 0; !rumble && p < places; ++p) {
        if (!Call(x, base, __imp__sub_826D4958, record, out, p) || bd::mem::load<u16>(out) >= 512)
          continue;
        const u32 id = bd::mem::load<u16>(out);
        const bool won = winner < 6 && bd::mem::load<u8>(out + 3) == winner_side;
        sides += fmt::format(" {}:{}", id, u32(bd::mem::load<u8>(out + 3)));
        g_last_result.push_back({id, won});
        if (id == g_cashed_holder) {  // the briefcase was cleared before this match
          lines.push_back(fmt::format("cashin {} {} {}", id, won ? 1 : 0, day));
          CashInNews(id, won);
          BD_INFO("[univers] Money in the Bank: {} cashed in, {}", id, won ? "won" : "lost");
          g_cashed_holder = 512;
        }
      }
      for (u32 p = 0; (rumble || mania) && p < places; ++p) {
        if (!Call(x, base, __imp__sub_826D4958, record, out, p))
          continue;
        const u32 id = bd::mem::load<u16>(out);
        if (id >= 512)
          continue;
        // a place's +3: its team (the winner's place 6 = no winner, a draw)
        const bool won = rumble ? winner < 40 && id == winner_id
                                : winner < 6 && bd::mem::load<u8>(out + 3) == winner_side;
        if (rumble)
          lines.push_back(fmt::format("rumble {} {} {}", id, won ? 1 : 0, day));
        else
          lines.push_back(fmt::format("mania {} {} {} {}", id, match + 1 == count && !BigCardOpening() ? 1 : 0,
                                      won ? 1 : 0, day));
      }
      // (2.0, match history) "match <day> <show> <n> <type> <title> <winner's side> <id>:<side>...": the title
      // 255 when none is on the line, the side 255 for a draw; a Royal Rumble: its winner alone (side 0)
      {
        const u32 title = Call(x, base, __imp__sub_826D4DC8, record) ? bd::mem::load<u8>(record + 1) : 255;
        if (rumble && winner < 40 && winner_id < 512)
          sides = fmt::format(" {}:0", winner_id);
        if (!sides.empty())
          lines.push_back(fmt::format("match {} {} {} {} {} {}{}", day, show, match + 1 + BigCardOffset(), u32(bd::mem::load<u8>(record)),
                                      title < 23 ? title : 255, rumble ? 0 : winner < 6 ? winner_side : 255, sides));
      }
      DefenseNews(x, base, record, day);  // (before the game's result: the champion is still the old one)
      if (!rumble && winner < 6)
        Twists(x, base, record, places, winner_side);
      if (!rumble && winner < 6)
        TeamSplitAfterMatch(x, base, record, places, winner_side);
      if (winner < 6)
        ContenderWonNews(record, winner_id);
      if (REXCVAR_GET(wwe12_universe_card_probe)) {
        std::string e;
        for (u32 k = 0; k < 104; ++k)
          e += fmt::format("{:02X}{}", bd::mem::load<u8>(record + k), k % 4 == 3 ? " " : "");
        BD_INFO("[univers] card probe: result show {} match {} entry {}", show, match, e);
      }
      // streaks ("res <id> <won> <day>" for each Superstar of a match with a winner; more news at 5, 10, 15 wins and
      // 5 losses in a row)
      if (!rumble && winner < 6 && !g_last_result.empty()) {
        for (const auto &[id, won] : g_last_result)
          lines.push_back(fmt::format("res {} {} {}", id, won ? 1 : 0, day));
        StreakNews(g_last_result, day);
        // ("ultimate" Universe) a singles match's two Superstars and its winner: "vs <a> <b> <winner> <day>" (the
        // rivalry news), and a surprise return's news
        if (g_last_result.size() == 2) {  // a tournament's match?
          const u32 w = g_last_result[0].second ? g_last_result[0].first : g_last_result[1].first;
          UltimateTournamentResult(g_last_result[0].first, g_last_result[1].first, w);
          BracketResult(x, base, g_last_result[0].first, g_last_result[1].first, w, day);  // (2.0: 4 / 8 / 16)
        }
        if (g_last_result.size() == 2 && UltimateWantsVs())  // (nothing written while it is off)
          lines.push_back(fmt::format("vs {} {} {} {}", g_last_result[0].first, g_last_result[1].first,
                                      g_last_result[0].second ? g_last_result[0].first : g_last_result[1].first, day));
      }
      // (any result, a draw too: the surprise return's news comes with his match)
      if (!rumble)
        for (const auto &[id, won] : g_last_result)
          UltimateReturnPlayed(id);
      // a qualifying match of ours: its winner qualifies
      if (REXCVAR_GET(wwe12_universe_qualifiers) && places == 2 && winner < 2 && g_last_result.size() == 2) {
        const u32 a = g_last_result[0].first, b = g_last_result[1].first, year = day / 336;
        if (const u32 event = PendingQualifier(a, b, year)) {
          const u32 won = g_last_result[0].second ? a : b;

          lines.push_back(fmt::format("qualdone {} {} {} {} {}", event, year, a, b, day));
          lines.push_back(fmt::format("qualified {} {} {} {}", event, year, won, day));
          QueueNews(event, kNewsQualified, won);
          BD_INFO("[univers] qualifiers: {} qualified for event {}", won, event);
        }
      }
      BD_INFO("[univers] result: show {} match {}/{} ({} places), winner {} (side {}){}{}", show,
              match, count, places, winner_id, winner_side, rumble ? ", Royal Rumble" : "",
              mania ? ", WrestleMania" : "");
    }
  }
  __imp__sub_826CEF28(ctx, base);
  AppendStats(lines);
}

// After a match's result (sub_826C8690(owner, match, 1)): for a show's first played match it
// clears the news list (sub_826CD138, when sub_826C4778 says no other match was played) and then
// writes the game's news. Ours go in after it, so they stay with the show's news.
REX_EXTERN(__imp__sub_826C8690);
extern "C" REX_FUNC(sub_826C8690) {
  const PPCContext in = ctx;
  __imp__sub_826C8690(ctx, base);
  DraftCheck(in, base);
  AnnounceChampions(in, base, false);
  WeeklyNews(in, base);  // (also here: shows simulated from MATCH CARDS never pass by the Universe menu, test of 2026-11-13)
  FlushNews(in, base);
}

// ---- SAVE on an edited match of the card (as in WWE '13) ---------------------------------------
//
// EDIT on a card match (the card screen's state machine, sub_8254A778 state 2 = sub_82548F80)
// opens the match's edit screen (2976 bytes, sub_82575688(flags, cursor)), whose menu is built by
// sub_82574BD8: rows by bit of the flags, 1 PLAY (text 284), 2 MATCH CREATOR (286), 4 SELECT ARENA
// (282), 8 CHANGE PARTICIPANTS (514), 16 SIMULATE (487); per shown row j: screen+276+4j = its bit
// (the result, sub_82571F88 reads the cursor's, screen+72), screen+296+4j = enabled, [screen+2964]
// + 20 + 4j = its text. The Universe never shows both 4 and 8, so a free one becomes SAVE (the
// game's text 238) with our own result, kSaveResult.
//
// When the screen closes with it, the card is written as SIMULATE does before simulating
// (sub_826C63D8(-, match, M): the match select M back into the card's match record), then the
// screen's A becomes a B ([screen+20] = 0): the game's own way back to the card, nothing played.

REX_EXTERN(__imp__sub_82574BD8);  // match edit screen: its menu (screen, flags, cursor's bit)
REX_EXTERN(__imp__sub_82575AA8);  // match edit screen: closing
REX_EXTERN(__imp__sub_82548F80);  // card screens: the match edit state
REX_EXTERN(__imp__sub_826C63D8);  // card: match select -> a card match (-, match, M)
REX_EXTERN(__imp__sub_826BAF28);  // card: the next match to play (card context)

namespace {

constexpr u32 kSaveResult = 32;
constexpr u32 kSelectArena = 4, kChangeParticipants = 8;
constexpr u32 kSelectArenaText = 282, kChangeParticipantsText = 514;
constexpr u32 kMatchSelect = 0x8324DEFC;  // M
constexpr u32 kCardContext = 0x83231548;  // +20 = 1: play the show in order, +32 = match loaded
constexpr u32 kCardOwner = 0x8323154C;

u32 EditResult(u32 screen) {
  return bd::mem::load<u32>(screen + 276 + 4 * bd::mem::load<u32>(screen + 72));
}

}  // namespace

// RB EDIT on MATCH CARDS (sub_82554270(C), C = the card panel): the match under its cursor (C+552
// the row, C+4100 + 4 * row its match), kept for SAVE.
u32 g_edited_match = ~0u;
REX_EXTERN(__imp__sub_82554270);
extern "C" REX_FUNC(sub_82554270) {
  const u32 c = ctx.r3.u32;
  const u32 row = bd::mem::load<u32>(c + 552);
  g_edited_match = row < 8 ? bd::mem::load<u32>(c + 4100 + 4 * row) : ~0u;
  BD_INFO("[univers] match edit: RB on row {} = card match {}", row, int(g_edited_match));
  __imp__sub_82554270(ctx, base);
}

extern "C" REX_FUNC(sub_82574BD8) {
  const u32 screen = ctx.r3.u32, flags = ctx.r4.u32;
  u32 bit = 0;
  if (Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1)
    bit = !(flags & kChangeParticipants) ? kChangeParticipants
          : !(flags & kSelectArena)      ? kSelectArena
                                         : 0;
  if (!bit) {
    __imp__sub_82574BD8(ctx, base);
    return;
  }
  ctx.r4.u64 = flags | bit;
  g_save_label = bit == kSelectArena ? kSelectArenaText : kChangeParticipantsText;
  __imp__sub_82574BD8(ctx, base);
  g_save_label = 0;
  for (u32 j = 0; j < 5; ++j) {
    if (bd::mem::load<u32>(screen + 276 + 4 * j) != bit)
      continue;
    bd::mem::store<u32>(screen + 276 + 4 * j, kSaveResult);
    bd::mem::store<u32>(screen + 296 + 4 * j, 1);
    BD_INFO("[univers] match edit menu: flags 0x{:X}, SAVE on row {}", flags, j);
    break;
  }
}

// Closing with SAVE: as SELECT ARENA closes (it skips what PLAY needs, sub_82893B30(0)).
extern "C" REX_FUNC(sub_82575AA8) {
  const u32 screen = ctx.r3.u32;
  const u32 at = screen + 276 + 4 * bd::mem::load<u32>(screen + 72);
  const bool save = bd::mem::load<u32>(at) == kSaveResult;
  if (save)
    bd::mem::store<u32>(at, kSelectArena);
  __imp__sub_82575AA8(ctx, base);
  if (save)
    bd::mem::store<u32>(at, kSaveResult);
}

extern "C" REX_FUNC(sub_82548F80) {
  const u32 self = ctx.r3.u32;
  const u32 screen = bd::mem::load<u32>(self);
  if (bd::mem::load<u32>(self + 44) == 2 && screen && bd::mem::load<u32>(screen + 16) == 5 &&
      bd::mem::load<u32>(screen + 20) != 0 && EditResult(screen) == kSaveResult) {
    const u32 m = bd::mem::load<u32>(kMatchSelect);
    const u32 card = bd::mem::load<u32>(kCardContext);
    if (m && card) {
      // the match edited: the one under the card's cursor (MATCH CARDS = Universe menu + 260: its
      // +552 the row, +4100 + 4 * row the match). Not "the next one to play" (+20 = 1, play the show
      // in order): with that, editing match 3 wrote match 1 (seen 2026-10-27).
      const u32 match = g_edited_match < 8 ? g_edited_match
                        : bd::mem::load<u32>(card + 20) == 1
                            ? Call(ctx, base, __imp__sub_826BAF28, card)
                            : bd::mem::load<u8>(card + 32);
      // (the mystery places chosen with Y: kept for the Superstars still in the match)
      std::set<u32> hidden;
      if (const u32 e = MysteryEntry(ctx, base, match))
        for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(e + 2), 6); ++p)
          if (bd::mem::load<u8>(e + 16 + 12 * p + 6) & 1)
            hidden.insert(bd::mem::load<u16>(e + 16 + 12 * p));
      // (a #1 contender's match - ours or the game's - kept: SAVE writes the header back to the match's number,
      // sub_826C63D8, the title byte +1 kept; not when the edit made it a title match)
      u32 contender_title = 0xFF;
      if (const u32 e = MysteryEntry(ctx, base, match))
        if (bd::mem::load<u8>(e + 6) == kContenderHeader && bd::mem::load<u8>(e + 1) < 23)
          contender_title = bd::mem::load<u8>(e + 1);
      Call(ctx, base, __imp__sub_826C63D8, bd::mem::load<u32>(kCardOwner), match, m);
      BD_INFO("[univers] match edit: SAVE, card match {} written", match);
      if (const u32 e = contender_title < 23 ? MysteryEntry(ctx, base, match) : 0)
        if (!Call(ctx, base, __imp__sub_826D4DC8, e) && bd::mem::load<u8>(e + 6) != kContenderHeader) {
          bd::mem::store<u8>(e + 1, u8(contender_title));
          bd::mem::store<u8>(e + 6, u8(kContenderHeader));
          BD_INFO("[univers] contender match: card match {} kept after SAVE (title {})", match, contender_title);
        }
      if (const u32 e = hidden.empty() ? 0 : MysteryEntry(ctx, base, match))
        for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(e + 2), 6); ++p)
          if (hidden.count(bd::mem::load<u16>(e + 16 + 12 * p)) && !(bd::mem::load<u8>(e + 16 + 12 * p + 6) & 1)) {
            bd::mem::store<u8>(e + 16 + 12 * p + 6, 1);
            BD_INFO("[univers] mystery mark: place {} of card match {} kept after SAVE", p, match);
          }
    }
    bd::mem::store<u32>(screen + 20, 0);  // back to the card, as with B
  }
  __imp__sub_82548F80(ctx, base);
}

// ---- saving to disk at once (after a reset) ----------------------------------------------------
//
// As TITLE MANAGEMENT does it when it leaves with changes (sub_82564DD0): if a profile can save
// (sub_82A27208(sub_8267CD10()) != 0) and the save exists ([sub_82684BE8()] != 0), make the game's
// saver object (33 720 bytes, sub_828955A0) in the game's heap, raise save block 2's flag +0x576BC,
// and start it with sub_825391F0(saver), or sub_82539130(saver, 0) when block 2's byte +0x57667 is
// 0. The saver works on its own (its own "SAVING..." messages); its word +32 becomes non-zero when
// it is done, then it is destroyed with sub_82895740(saver, 1).

REX_EXTERN(__imp__sub_8267CD10);  // the active profile
REX_EXTERN(__imp__sub_82A27208);  // profile: can save
REX_EXTERN(__imp__sub_82684BE8);  // save block 2
REX_EXTERN(__imp__sub_827D1C68);  // heaps: the game's heap
REX_EXTERN(__imp__sub_827D1F18);  // heaps: this thread's heap
REX_EXTERN(__imp__sub_827D28D0);  // heaps: set this thread's heap
REX_EXTERN(__imp__sub_827D2950);  // heaps: state
REX_EXTERN(__imp__sub_827D1F98);  // heaps: set this thread's flag
REX_EXTERN(__imp__sub_828955A0);  // saver: constructor
REX_EXTERN(__imp__sub_825391F0);  // saver: start
REX_EXTERN(__imp__sub_82539130);  // saver: start (first save)
REX_EXTERN(__imp__sub_82895740);  // saver: destructor (saver, 1 = free)

namespace {

u32 g_saver = 0;

u32 StartSave(const PPCContext &in, u8 *base) {
  const u32 profile = Call(in, base, __imp__sub_8267CD10, 0);
  if (!profile || !Call(in, base, __imp__sub_82A27208, profile)) {
    BD_INFO("[univers] save: no profile that can save");
    return 0;
  }
  const u32 block2 = Call(in, base, __imp__sub_82684BE8, 0);
  if (!block2 || !bd::mem::load<u32>(block2)) {
    BD_INFO("[univers] save: no save yet");
    return 0;
  }
  const u32 heap = Call(in, base, __imp__sub_827D1C68, 0);
  const u32 previous = Call(in, base, __imp__sub_827D1F18, 0);
  Call(in, base, __imp__sub_827D28D0, heap);
  const u32 flag = Call(in, base, __imp__sub_827D2950, 0) == 0 ? 1 : 0;
  Call(in, base, __imp__sub_827D1F18, 0);
  Call(in, base, __imp__sub_827D1F98, 1);
  const u32 saver = Call(in, base, __imp__sub_821A0000, 33720);
  if (saver) {
    Call(in, base, __imp__sub_828955A0, saver);
    bd::mem::store<u32>(block2 + 0x576BC, 1);
    if (bd::mem::load<u8>(block2 + 0x57667))
      Call(in, base, __imp__sub_825391F0, saver);
    else
      Call(in, base, __imp__sub_82539130, saver, 0);
  }
  Call(in, base, __imp__sub_827D1F98, flag);
  Call(in, base, __imp__sub_827D28D0, previous);
  BD_INFO("[univers] save: started (saver 0x{:08X})", saver);
  return saver;
}

bool SaveFinished() { return bd::mem::load<u32>(g_saver + 32) != 0; }

void EndSave(const PPCContext &in, u8 *base) {
  Call(in, base, __imp__sub_82895740, g_saver, 1);
  BD_INFO("[univers] save: done");
  g_saver = 0;
}

// ---- RESET UNIVERSE: the start month (2.0, as WWE 2K's "start in which month") ----------------------
//
// After the confirmation, a box asks the month the new Universe starts in (B: no reset). The reset is
// the same; then the Universe's day counter (U + kUniverseDay, 0 after the reset = Monday of week 1 of
// January) becomes month * 28: the first Monday of that month (sub_826D2890: month = day / 28 % 12).
// Only a reset Universe; the year stays 0 (day / 336). The first cards of the start data stay as they
// are (they were made for week 1; the next ones are booked for the new date).
void AskStartMonth(const PPCContext &in, u8 *base) {
  static const char *const kQuestion[5] = {
      "RESET UNIVERSE\nStart in which month?", "R\xC3\x89INITIALISER L'UNIVERS\nCommencer en quel mois ?",
      "WELT ZUR\xC3\x9C" "CKSETZEN\nIn welchem Monat beginnen?",
      "REINICIAR UNIVERSO\n\xC2\xBF" "En qu\xC3\xA9 mes empezar?", "AZZERA UNIVERSE\nIn quale mese iniziare?"};
  std::vector<std::string> months;
  for (u32 m = 0; m < 12; ++m)
    months.push_back(MonthName(in, base, m));
  Choose(in, base, kQuestion[CurrentLang()], months, [](const PPCContext &in, u8 *base, size_t month) {
    if (!BackupSave() || !ResetUniverse(in, base))
      return;
    const u32 u = UniverseBlock(in, base);
    if (u && month > 0 && month < 12) {
      bd::mem::store<u32>(u + kUniverseDay, u32(month) * 28);
      g_mitb_dirty = true;
      BD_INFO("[univers] reset: starts in month {} (day {}, month read back {})", month, month * 28,
              Call(in, base, __imp__sub_826D2890, u32(month) * 28) % 12);
    }
    // Saved to disk at once when the game can save; otherwise at its next save, as before.
    g_saver = StartSave(in, base);
    if (g_saver) {
      g_step = Step::kSaving;
    } else {
      g_step = Step::kDone;
      Call(in, base, __imp__sub_8254E680, kDoneText);
    }
  });
}

}  // namespace

// Dev (2.0, 2026-12-20, OFF): the Universe menu's own layout, for a real UNIVERSE OPTIONS line under EDIT BRAND.
// Once per menu shown (2 s after), Documents\...\logs\umenu_screen.txt (its words around the screen, the 7 entries'
// screens at +260..+284) and umenu_layout_<n>.txt (every layout reached from it, 2 pointers deep); the cursor (+28)
// and the buttons (+64) in the log while it shows.
REXCVAR_DEFINE_BOOL(wwe12_universe_menu_dump, false, "WWE12",
                    "Dev: dump the Universe menu's layout once (logs/umenu_*.txt) and log its cursor.");
namespace {
bool LooksLayout(u32 p) {
  if (p < 0x40000000u || p >= 0xC0000000u || !bd::mem::try_at<u8>(p + 28))
    return false;
  const u32 els = bd::mem::load<u32>(p + 8), cnt = bd::mem::load<u32>(p + 24);
  const u32 grs = bd::mem::load<u32>(p + 4), gcnt = bd::mem::load<u32>(p + 20);
  return els >= 0x40000000u && els < 0xC0000000u && cnt > 0 && cnt < 4096 && grs >= 0x40000000u &&
         grs < 0xC0000000u && gcnt > 0 && gcnt < 4096 && bd::mem::try_at<u8>(els + cnt * 240 - 1) &&
         bd::mem::try_at<u8>(grs + gcnt * 144 - 1);
}

void UniverseMenuDump(const PPCContext &in, u8 *base, u32 screen) {
  static u32 s_screen = 0, s_frames = 0, s_cursor = ~0u, s_dumps = 0;
  if (s_screen != screen) {
    s_screen = screen;
    s_frames = 0;
  }
  const u32 cursor = bd::mem::load<u32>(screen + 28), pressed = bd::mem::load<u32>(screen + 64);
  if (cursor != s_cursor || pressed) {
    BD_INFO("[univers] menu dump: screen {:08X} cursor {} buttons 0x{:X} +224 {}", screen, cursor, pressed,
            bd::mem::load<u32>(screen + 224));
    s_cursor = cursor;
  }
  if (++s_frames != 120 || s_dumps >= 3)
    return;
  ++s_dumps;
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator())
    return;
  std::ofstream f(state->emulator()->user_data_root() / "logs" / fmt::format("umenu_screen_{}.txt", s_dumps));
  std::vector<u32> found;
  const auto consider = [&](u32 p, const std::string &where) {
    if (LooksLayout(p) && std::find(found.begin(), found.end(), p) == found.end()) {
      found.push_back(p);
      f << fmt::format("layout {:08X} at {}\n", p, where);
    }
  };
  for (int o = -0x100; o < 0x600; o += 4) {
    const u32 w = bd::mem::try_load<u32>(screen + o);
    f << fmt::format("{:+05X}: {:08X}\n", o, w);
    consider(w, fmt::format("screen{:+X}", o));
    if (w >= 0x40000000u && w < 0xC0000000u && bd::mem::try_at<u8>(w + 0x400))
      for (u32 k = 0; k < 0x400; k += 4)
        consider(bd::mem::load<u32>(w + k), fmt::format("[screen{:+X}]+{:X}", o, k));
  }
  for (u32 e = 0; e < 7; ++e) {
    const u32 t = bd::mem::try_load<u32>(screen + 260 + 4 * e);
    f << fmt::format("entry screen +{}: {:08X} vtable {:08X}\n", 260 + 4 * e, t, t ? bd::mem::try_load<u32>(t) : 0);
  }
  for (size_t i = 0; i < found.size(); ++i)
    DumpPageLayout(in, base, fmt::format("umenu_layout_{}_{}.txt", s_dumps, i).c_str(), false, found[i]);
  BD_INFO("[univers] menu dump: screen {:08X}, {} layout(s) written", screen, found.size());
}
}  // namespace

// ---- UNIVERSE OPTIONS, a line of ours under EDIT BRAND (2.0, user 2026-12-20: "a special menu under EDIT BRAND") ----
//
// The Universe menu's 7 entries are fixed in its layout (logs of 2026-12-20: texts E8-E14 "font001" _01-_07, one
// step 4 left and 13 down each; the cursor bars E1-E7 "red_line02" _01-_07, 13 under their text, the chosen one's
// hidden flag 0; down on EDIT BRAND wraps to MATCH CARDS). No spare line: as Kaiko's SvR 2011 port does for its hub
// menu (universe_edit.cpp, github.com/KaikoClanworth1/wwe-svr2011-pc, MIT - his method; WWE '12's layout has the
// same records, sprites of 240 bytes here: +4 x, +8 y, +80 font, +96 name, +176 its record, +180 hidden, +200 text),
// the record that draws the menu's sprites (+76 count, +112 sprites) is pointed, from the menu's update to the next
// one, at a longer copy: the game's sprites, then ours - EDIT BRAND's text and bar one step further, the text
// "UNIVERSE OPTIONS". What the game wrote into the copy meanwhile is carried back to its own sprites. Down on EDIT
// BRAND takes our line (the press eaten), up goes back, down again lets the game wrap; A opens the options' box.
REXCVAR_DEFINE_BOOL(wwe12_universe_menu_line, false, "WWE12",
                    "Universe: a UNIVERSE OPTIONS line under EDIT BRAND in the Universe menu (2.0, test).");
namespace {
constexpr u32 kSprite = 240;
struct MenuLine {
  u32 layout = 0, record = 0;  // the layout and the record that draws the menu
  u32 list_at = 112, count_at = 76;  // its list's and count's places (the layout itself: +8, +24)
  u32 sprites = 0, count = 0;  // its own sprites
  u32 copy = 0, room = 0;      // our longer copy (guest), its size in sprites
  u32 text = 0, bar = 0;       // EDIT BRAND's text and bar: their places in the list
  u32 string = 0;              // our line's text (guest)
  bool pointed = false;        // the record points at our copy
  bool chosen = false;         // the cursor is on our line
  u32 screen = 0;
  std::vector<u8> shown;       // the copy as we wrote it (what the game changes in it goes back)
  bool wrap_up = false;        // up on MATCH CARDS: the game goes to EDIT BRAND, ours is taken after it
  bool skip_down = false;      // the short menu: the way over the hidden 7th line (down: to MATCH CARDS, up: to 5)
  u32 string2 = 0;             // the short menu: "EDIT SUPERSTARS" (guest)
  std::string team_word, brand_word;  // the game's EDIT TEAM / EDIT BRAND (their sprites' texts)
  bool editing = false;        // A on our line: in the panel (up / down an option, left / right / A its value)
  u32 category = 0, row = 0;   // the panel's category (its page) and the option under its cursor
  bool panel = false;          // the right panel shows our table (RANKINGS' panel, as STATISTICS)
  u32 old_panel = 0, r56 = 0, r8848 = 0, r8900 = 0;  // the panel shown before, RANKINGS' words before
  bool base_set = false;       // MATCH CARDS' and EDIT BRAND's texts' places, before we squeezed them
  float x0 = 0, y0 = 0, x6 = 0, y6 = 0;
} g_line;

bool SameName(u32 sprite, u32 offset, const char *name) {
  const char *n = bd::mem::try_at<const char>(sprite + offset);
  return n && std::strncmp(n, name, 16) == 0;
}

// The layout's record whose sprites hold EDIT BRAND's text and bar (searched once a layout).
bool SearchLayout(u32 screen, u32 layout, bool fallback) {
  const MenuLine kept = g_line;
  g_line = MenuLine{};
  g_line.copy = kept.copy;  // (guest blocks of ours: kept)
  g_line.base_set = kept.base_set && kept.layout == layout;
  g_line.panel = kept.panel, g_line.old_panel = kept.old_panel;
  g_line.category = kept.category;
  g_line.r56 = kept.r56, g_line.r8848 = kept.r8848, g_line.r8900 = kept.r8900;
  g_line.x0 = kept.x0, g_line.y0 = kept.y0, g_line.x6 = kept.x6, g_line.y6 = kept.y6;
  g_line.room = kept.room;
  g_line.string = kept.string;
  g_line.string2 = kept.string2;
  g_line.team_word = kept.team_word, g_line.brand_word = kept.brand_word;
  g_line.layout = layout;
  const u32 groups = bd::mem::load<u32>(layout + 4), group_count = bd::mem::load<u32>(layout + 20);
  std::vector<u32> candidates;
  for (u32 g = 0; g < group_count && g < 4096; ++g)
    candidates.push_back(groups + g * 144);
  // (the root may be the layout's own, one it points at, or one the screen points at: two pointers deep)
  const auto deep = [&](u32 from, int lo, int hi) {
    for (int o = lo; o < hi; o += 4) {
      const u32 w = bd::mem::try_load<u32>(from + o);
      candidates.push_back(w);
      if (w >= 0x40000000u && w < 0xC0000000u && bd::mem::try_at<u8>(w + 0x200))
        for (u32 k = 0; k < 0x200; k += 4)
          candidates.push_back(bd::mem::load<u32>(w + k));
    }
  };
  candidates.push_back(layout);
  deep(layout, 0, 0x200);
  deep(screen, -0x100, 0x600);
  const u32 sprites = bd::mem::load<u32>(layout + 8), sprite_count = bd::mem::load<u32>(layout + 24);
  for (u32 r : candidates) {
    if (r < 0x40000000u || r >= 0xC0000000u || !bd::mem::try_at<u8>(r + 116))
      continue;
    const u32 list = bd::mem::load<u32>(r + 112), n = bd::mem::load<u32>(r + 76);
    if (n < 2 || n > 512 || list < 0x40000000u || list >= 0xC0000000u || !bd::mem::try_at<u8>(list + n * kSprite - 1))
      continue;
    u32 text = ~0u, bar = ~0u;
    for (u32 i = 0; i < n; ++i) {
      const u32 e = list + i * kSprite;
      if (SameName(e, 96, "_07") && SameName(e, 80, "font001"))
        text = i;
      if (SameName(e, 96, "_07") && SameName(e, 80, "red_line02"))
        bar = i;
    }
    if (text != ~0u && bar != ~0u) {
      g_line.record = r;
      g_line.list_at = 112;
      g_line.count_at = 76;
      g_line.sprites = list;
      g_line.count = n;
      g_line.text = text;
      g_line.bar = bar;
      BD_INFO("[univers] menu line: record {:08X} ({} sprites at {:08X}; EDIT BRAND text {}, bar {})", r, n, list,
              text, bar);
      return true;
    }
  }
  // not found: every record seen whose list starts inside the layout's sprites, and the sprites that name a record
  // pointing at EDIT BRAND's text (for the next try)
  static u32 s_listed = 0;
  for (u32 r : candidates) {
    if (fallback || s_listed >= 200 || r < 0x40000000u || r >= 0xC0000000u || !bd::mem::try_at<u8>(r + 116))
      continue;
    const u32 list = bd::mem::load<u32>(r + 112);
    if (list >= sprites && ++s_listed && list < sprites + sprite_count * kSprite)
      BD_INFO("[univers] menu line: record {:08X}: {} sprites from sprite {}", r, bd::mem::load<u32>(r + 76),
              (list - sprites) / kSprite);
  }
  std::string words;
  for (u32 o = 0; o < 0x80; o += 4)
    words += fmt::format(" {:08X}", bd::mem::load<u32>(layout + o));
  static u32 s_said = 0;
  if (!fallback && s_said++ < 6)
    BD_INFO("[univers] menu line: no record holds EDIT BRAND (layout {:08X}:{})", layout, words);
  // then the layout's own list of every sprite (+8, count +24), if EDIT BRAND's are in it
  for (u32 i = 0; i < sprite_count && i < 8192; ++i) {
    const u32 e = sprites + i * kSprite;
    if (SameName(e, 96, "_07") && SameName(e, 80, "font001") && g_line.text == 0)
      g_line.text = i;
    if (SameName(e, 96, "_07") && SameName(e, 80, "red_line02") && g_line.bar == 0)
      g_line.bar = i;
  }
  if (fallback && g_line.text && g_line.bar) {
    g_line.record = layout;
    g_line.list_at = 8;
    g_line.count_at = 24;
    g_line.sprites = sprites;
    g_line.count = sprite_count;
    BD_INFO("[univers] menu line: the layout's own list ({} sprites; EDIT BRAND text {}, bar {})", sprite_count,
            g_line.text, g_line.bar);
    return true;
  }
  return false;
}

// The menu's record, searched again until found (the first try of 2026-12-20 found it 7 s after the menu showed,
// the second never: the layout at [screen+4]+0x184 is not there at once): every 30 frames, in every layout reached
// from the screen (that one, then the others two pointers deep); kept while it still draws the same sprites.
bool FindMenuRecord(u32 screen) {
  static u32 s_frames = 0, s_tries = 0;
  if (g_line.record && g_line.screen == screen) {
    const u32 list = bd::mem::try_load<u32>(g_line.record + g_line.list_at);
    if (list == g_line.sprites || list == g_line.copy)
      return true;
    BD_INFO("[univers] menu line: record {:08X} changed (list {:08X}), searching again", g_line.record, list);
    g_line.record = 0;
  }
  if (s_frames++ % 30 != 0)
    return false;
  std::vector<u32> layouts;
  const auto add = [&](u32 l) {
    if (LooksLayout(l) && std::find(layouts.begin(), layouts.end(), l) == layouts.end())
      layouts.push_back(l);
  };
  const u32 holder = bd::mem::try_load<u32>(screen + 4);
  add(holder ? bd::mem::try_load<u32>(holder + 0x184) : 0);
  for (int o = -0x100; o < 0x600; o += 4) {
    const u32 w = bd::mem::try_load<u32>(screen + o);
    add(w);
    if (w >= 0x40000000u && w < 0xC0000000u && bd::mem::try_at<u8>(w + 0x400))
      for (u32 k = 0; k < 0x400; k += 4)
        add(bd::mem::load<u32>(w + k));
  }
  for (int pass = 0; pass < 2; ++pass)
    for (u32 l : layouts)
      if (SearchLayout(screen, l, pass == 1)) {
        g_line.screen = screen;
        BD_INFO("[univers] menu line: found in layout {:08X} ({} layout(s) seen, try {})", l, layouts.size(),
                s_tries + 1);
        s_tries = 0;
        return true;
      }
  if (s_tries++ < 10)
    BD_INFO("[univers] menu line: screen {:08X}: not found yet ({} layout(s) seen)", screen, layouts.size());
  return false;
}

// before the game's update (every layout screen's): the record back on the game's sprites, what the game wrote into
// our copy carried over to them
void MenuLineBack(u32 screen) {
  // (only before the menu's own update: the first try put the record back before every layout screen's update - other
  // screens update after the menu in the same frame, so the drawing saw the game's list again, 2026-12-20)
  if (!g_line.pointed || screen != g_line.screen)
    return;
  g_line.pointed = false;
  if (bd::mem::try_load<u32>(g_line.record + g_line.list_at) != g_line.copy) {
    static u32 s_said = 0;
    if (s_said++ < 5)
      BD_INFO("[univers] menu line: the record's list was set back by the game ({:08X}, ours {:08X})",
              bd::mem::try_load<u32>(g_line.record + g_line.list_at), g_line.copy);
    return;  // (the layout was rebuilt meanwhile)
  }
  u8 *copy = bd::mem::at<u8>(g_line.copy), *own = bd::mem::at<u8>(g_line.sprites);
  for (u32 i = 0; i < g_line.count * kSprite && i < g_line.shown.size(); ++i)
    if (copy[i] != g_line.shown[i])
      own[i] = copy[i];
  bd::mem::store<u32>(g_line.record + g_line.list_at, g_line.sprites);
  bd::mem::store<u32>(g_line.record + g_line.count_at, g_line.count);
}

// The right panel while our line is chosen (user 2026-12-20, as WWE '13's): RANKINGS' panel with our table (the
// STATISTICS machinery, global mode, no title pages): the options' values by group, LB / RB its two pages.
REXCVAR_DEFINE_BOOL(wwe12_universe_options_panel_v2, true, "WWE12",
                    "Universe: UNIVERSE OPTIONS' panel, one category a page, values changed in it (false = the first "
                    "table, all options, A opens the box).");

// An option's values in the panel (short: DEFAULT for the game's own), what is saved, and the current one.
struct OptionModel {
  const char *key = "";
  std::vector<std::string> shown, saved;
  size_t current = 0;
};
const char *DefaultWord() {
  static const char *const kWords[5] = {"GAME", "JEU", "SPIEL", "JUEGO", "GIOCO"};  // (the game's own; short)
  return kWords[CurrentLang()];
}
OptionModel ModelOf(size_t i) {
  const OptionWords &o = OWords();
  OptionModel m;
  const auto onoff = [&](const char *key, bool on) {
    m.key = key;
    m.shown = {o.off, o.on};
    m.saved = {"false", "true"};
    m.current = on ? 1 : 0;
  };
  const auto levels = [&](const char *key, int v, const char *(*word)(int)) {
    m.key = key;
    for (int k = 0; k < 4; ++k) {
      m.shown.push_back(k ? word(k) : DefaultWord());
      m.saved.push_back(std::to_string(k));
    }
    m.current = size_t(std::clamp(v, 0, 3));
  };
  const auto numbers = [&](const char *key, int v, int low, int high, int other) {
    m.key = key;
    const int o = other < 0 ? 1 : other;  // (the game's: one at least)
    for (int k = low; k <= high; ++k) {
      if (k >= 0 && (k + o < 1 || k + o > 4))
        continue;
      if (k == v)
        m.current = m.shown.size();
      m.shown.push_back(k < 0 ? std::string(DefaultWord()) : std::to_string(k));
      m.saved.push_back(std::to_string(k));
    }
  };
  switch (i) {
  case 0: {
    static const int kPct[5] = {0, 10, 25, 50, 100};
    m.key = "wwe12_universe_title_defenses";
    const int v = REXCVAR_GET(wwe12_universe_title_defenses);
    for (int k = 0; k < 5; ++k) {
      m.shown.push_back(k ? std::to_string(kPct[k]) + " %" : std::string(o.off));
      m.saved.push_back(std::to_string(kPct[k]));
      if (std::abs(kPct[k] - v) < std::abs(kPct[m.current] - v))
        m.current = size_t(k);
    }
    break;
  }
  case 1: onoff("wwe12_universe_qualifiers", REXCVAR_GET(wwe12_universe_qualifiers)); break;
  // the number of special matches: 1 to 4 in all (the Royal Rumble: 1 or 2), so the values the other sex's leave
  case 2: numbers("wwe12_universe_mitb_briefcases", REXCVAR_GET(wwe12_universe_mitb_briefcases), 0, 2, REXCVAR_GET(wwe12_universe_mitb_women)); break;
  case 11: numbers("wwe12_universe_mitb_women", REXCVAR_GET(wwe12_universe_mitb_women), 0, 2, REXCVAR_GET(wwe12_universe_mitb_briefcases)); break;
  case 12: numbers("wwe12_universe_chamber_men", REXCVAR_GET(wwe12_universe_chamber_men), -1, 4, REXCVAR_GET(wwe12_universe_chamber_women)); break;
  case 13: numbers("wwe12_universe_chamber_women", REXCVAR_GET(wwe12_universe_chamber_women), 0, 4, REXCVAR_GET(wwe12_universe_chamber_men)); break;
  case 14: numbers("wwe12_universe_rumble_men", REXCVAR_GET(wwe12_universe_rumble_men), 0, 1, REXCVAR_GET(wwe12_universe_rumble_women)); break;
  case 15: numbers("wwe12_universe_rumble_women", REXCVAR_GET(wwe12_universe_rumble_women), 0, 1, REXCVAR_GET(wwe12_universe_rumble_men)); break;
  case 16:
    onoff("wwe12_universe_cash_in_all", REXCVAR_GET(wwe12_universe_cash_in_all));
    m.shown = {CashInWord(false), CashInWord(true)};
    break;
  case 3: onoff("wwe12_universe_injuries", REXCVAR_GET(wwe12_universe_injuries)); break;
  case 4: levels("wwe12_universe_chaos", REXCVAR_GET(wwe12_universe_chaos), [](int k) { return OWords().levels[k]; }); break;
  case 5: onoff("wwe12_universe_same_brand_stories", REXCVAR_GET(wwe12_universe_same_brand_stories)); break;
  case 6: {
    static const int kCounts[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 25, 30};
    m.key = "wwe12_universe_rumble_mystery";
    const int v = REXCVAR_GET(wwe12_universe_rumble_mystery);
    for (size_t k = 0; k < std::size(kCounts); ++k) {
      m.shown.push_back(kCounts[k] ? std::to_string(kCounts[k]) : std::string(o.off));
      m.saved.push_back(std::to_string(kCounts[k]));
      if (std::abs(kCounts[k] - v) < std::abs(kCounts[m.current] - v))
        m.current = k;
    }
    break;
  }
  case 7: levels("wwe12_universe_min_teams", REXCVAR_GET(wwe12_universe_min_teams), FormationLevel); break;
  case 8:
    levels("wwe12_universe_women_matches", REXCVAR_GET(wwe12_universe_women_matches),
           [](int k) { static const char *const kN[4] = {"", "1", "2", "3"}; return kN[k]; });
    break;
  case 9: levels("wwe12_universe_team_splits", REXCVAR_GET(wwe12_universe_team_splits), SplitsLevel); break;
  default: onoff("wwe12_universe_rivalries", REXCVAR_GET(wwe12_universe_rivalries)); break;
  }
  return m;
}

std::string SpecialValue(size_t i) {
  const OptionModel m = ModelOf(i);
  return m.current < m.shown.size() ? m.shown[m.current] : "";
}
// (the box of the Universe menu without the panel)
void ChooseSpecial(const PPCContext &in, u8 *base, size_t i) {
  std::vector<std::string> shown = ModelOf(i).shown;
  shown.push_back(BackWord());
  Choose(in, base, SpecialLabel(i == 2 ? 1 : i - 9), shown, [i](const PPCContext &in, u8 *base, size_t k) {
    const OptionModel m = ModelOf(i);
    if (k >= m.saved.size())
      return;
    SaveUniverseOption(m.key, m.saved[k]);
    g_mitb_dirty = true;
    Inform(in, base, std::string(SpecialLabel(i == 2 ? 1 : i - 9)) + " : " + m.shown[k]);
  });
}

// A value changed in the panel: saved at once (as the box did), with the side effects the box had.
void StepOption(const PPCContext &in, u8 *base, size_t i, int step) {
  OptionModel m = ModelOf(i);
  if (m.shown.empty())
    return;
  const size_t n = m.shown.size();
  const size_t k = (m.current + n + size_t(step + int(n))) % n;
  SaveUniverseOption(m.key, m.saved[k]);
  if (i == 2)
    g_mitb_dirty = true;
  if (i == 6)
    RumbleMysteryOnCard(in, base);
  BD_INFO("[univers] menu line: option {} -> {}", m.key, m.saved[k]);
}

void BuildOptionsTable() {
  if (REXCVAR_GET(wwe12_universe_options_panel_v2)) {
    // one category a page: its name on top, its options (label, short value), the cursor's row red while editing
    static const char *const kHint[5][2] = {
        {"A: CHANGE", "< > / A: CHANGE   B: BACK"},
        {"A : MODIFIER", "< > / A : CHANGER   B : RETOUR"},
        {"A: \xC3\x84NDERN", "< > / A: \xC3\x84NDERN   B: ZUR\xC3\x9C" "CK"},
        {"A: CAMBIAR", "< > / A: CAMBIAR   B: VOLVER"},
        {"A: MODIFICA", "< > / A: MODIFICA   B: INDIETRO"}};
    const std::vector<std::string> lines = OptionLines();
    const size_t g = std::min<size_t>(g_line.category, kGroupCount - 1);
    auto &t = g_pages.table;
    t.clear();
    const auto &group = kOptionGroups[g];
    if (g_line.row >= group.size())
      g_line.row = 0;
    for (size_t r = 0; r < group.size(); ++r) {
      const std::string &l = lines[group[r]];
      const OptionModel m = ModelOf(group[r]);
      const std::string value = m.current < m.shown.size() ? m.shown[m.current] : "";
      const bool chosen = g_line.editing && r == g_line.row;
      t.push_back({l.substr(0, l.find(":  ")), chosen ? "< " + value + " >" : value, chosen});
    }
    g_pages.options = true;
    g_pages.table_page = 1;
    g_pages.top = OptionGroupName(g);
    g_pages.subtitle = fmt::format("{}/{}   {}", g + 1, kGroupCount, kHint[CurrentLang()][g_line.editing ? 1 : 0]);
    return;
  }
  g_pages.options = false;
  const std::vector<std::string> lines = OptionLines();
  auto &t = g_pages.table;
  t.clear();
  for (size_t g = 0; g < kGroupCount; ++g) {
    t.push_back({OptionGroupName(g), "", true});
    for (size_t i : kOptionGroups[g]) {
      const std::string &l = lines[i];
      const size_t at = l.find(":  ");
      t.push_back({at == std::string::npos ? l : l.substr(0, at), at == std::string::npos ? "" : l.substr(at + 3)});
    }
  }
  const size_t pages = (t.size() + kTableRows - 1) / kTableRows;
  g_pages.top = OWords().options;
  g_pages.subtitle = fmt::format("{}/{}", g_pages.table_page, pages);
}

// ---- ENCYCLOPEDIA, a line of the Universe menu (2.0, user 2026-12-25: "on devrait creer un menu carrement") ----------
//
// The short menu left the game's 7th line (EDIT BRAND) hidden: it is ours. The game moves its cursor and its red bar
// there by itself; the right panel becomes our table (OptionsPanel, as UNIVERSE OPTIONS). On the line: the list of the
// pages of a category (LB / RB: shows, titles, Superstars); A: in the list; A: the page itself; B: back.
REXCVAR_DEFINE_BOOL(wwe12_universe_encyclopedia, false, "WWE12",
                    "Universe: an ENCYCLOPEDIA line in the short Universe menu (past shows, title history, head to head, "
                    "Slammy Awards...) (2.0, test).");
constexpr u32 kProfile = 100;  // (not one of BuildGlobal's kinds: a Superstar's STATISTICS)
struct Encyclopedia {
  bool on = false;          // our panel shows
  u32 level = 0;            // 0 on the menu's line, 1 in the list, 2 a page
  u32 category = 0, row = 0;
  u32 quiet = 0;            // frames without buttons after a box of ours
  bool brand = false;       // the game's EDIT BRAND was opened (cursor 6): back to EDIT UNIVERSE after it
  u32 string = 0;           // the line's text (guest)
} g_enc;
const std::vector<u32> &EncyclopediaPages(u32 category) {
  static const std::vector<u32> kPages[3] = {{12, 9, 7, 10, 2, 3}, {1, 0, 6}, {kProfile, 11, 5, 8, 4, 13}};
  return kPages[category % 3];
}
std::string EncyclopediaWord(hist::Word word) {
  hist::World w;
  w.lang = int(CurrentLang());
  return hist::T(w, word);
}
std::string EncyclopediaName(u32 kind) {
  return kind == kProfile ? EncyclopediaWord(hist::kProfileWord)
         : kind == 0      ? EncyclopediaWord(hist::kTitleRecords)
         : kind == 7      ? EncyclopediaWord(hist::kShowStats)
                          : SectionName(kind);
}
void EncyclopediaList() {
  auto &t = g_pages.table;
  t.clear();
  const std::vector<u32> &pages = EncyclopediaPages(g_enc.category);
  for (size_t i = 0; i < pages.size(); ++i)
    t.push_back({EncyclopediaName(pages[i]), "", g_enc.level == 1 && i == g_enc.row});
  g_pages.options = true;
  g_pages.page_titles.clear();
  g_pages.table_page = 1;
  static const hist::Word kNames[3] = {hist::kCatShows, hist::kCatTitles, hist::kCatPeople};
  g_pages.top = EncyclopediaWord(hist::kEncyclopedia) + "  -  " + EncyclopediaWord(kNames[g_enc.category % 3]);
  g_pages.subtitle = fmt::format("{} / 3   \xEE\x80\x89 {}", g_enc.category % 3 + 1, EncyclopediaWord(hist::kOpenKey));
  if (g_enc.level)
    g_pages.subtitle += "   \xEE\x80\x88 " + EncyclopediaWord(hist::kBackKey);
}

void OptionsPanel(const PPCContext &in, u8 *base, bool on) {
  const u32 m = g_universe_menu;
  const u32 r = m ? bd::mem::load<u32>(m + kRankingsPanel) : 0;
  if (!r)
    return;
  if (on && !g_line.panel) {
    if (g_pages.page || g_pages.global || bd::mem::load<u32>(r + 2360) != 0)
      return;
    g_line.panel = true;
    g_line.old_panel = bd::mem::load<u32>(m + kPanelShown);
    g_line.r56 = bd::mem::load<u32>(r + 56);
    g_line.r8848 = bd::mem::load<u32>(r + 8848);
    g_line.r8900 = bd::mem::load<u32>(r + 8900);
    SetPanel(in, base, r);
    g_pages.global = true;
    g_pages.page_titles.clear();
    g_pages.table_page = 1;
    if (g_enc.on)
      EncyclopediaList();
    else
      BuildOptionsTable();
    OpenTable(in, base, r);
    BD_INFO("[univers] menu line: panel shown ({} rows; panel before {:08X})", g_pages.table.size(), g_line.old_panel);
  } else if (!on && g_line.panel) {
    g_line.panel = false;
    bd::mem::store<u32>(r + 56, g_line.r56);
    bd::mem::store<u32>(r + 8848, g_line.r8848);
    bd::mem::store<u32>(r + 8900, g_line.r8900);
    CloseTable(in, base, r);
    g_pages.global = false;
    g_pages.options = false;
    g_line.editing = false;
    if (bd::mem::load<u32>(m + kPanelShown) == r)  // (else the game has shown another already)
      SetPanel(in, base, g_line.old_panel);
    BD_INFO("[univers] menu line: panel closed");
  }
}

void EncyclopediaShow(const PPCContext &in, u8 *base) {
  ShowTablePage(in, base, bd::mem::load<u32>(g_universe_menu + kRankingsPanel), 1);
}
void EncyclopediaProfile(const PPCContext &in, u8 *base) {  // (g_pages.id's)
  g_pages.options = false;
  g_pages.page_titles.clear();
  g_pages.name = NameOf(in, base, g_pages.id);
  BuildTable(in, base);
  g_pages.subtitle += "   \xEE\x80\x88 " + EncyclopediaWord(hist::kBackKey);
  EncyclopediaShow(in, base);
}
void EncyclopediaOpen(const PPCContext &in, u8 *base) {  // the list's chosen page
  const std::vector<u32> &pages = EncyclopediaPages(g_enc.category);
  const u32 kind = pages[std::min<size_t>(g_enc.row, pages.size() - 1)];
  BD_INFO("[univers] encyclopedia: page {}", kind);
  g_hist = {};
  g_pages.menu_place = fmt::format("({} / {})", g_enc.row + 1, pages.size());
  if (kind == kProfile) {
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
    std::vector<std::pair<std::string, u32>> who;
    std::set<u32> there;
    {
      HistoryView h;
      LoadHistory(x, base, h);
      for (const auto &[name, id] : HistoryPeople(h))
        there.insert(id);
    }
    for (u32 id = 0; id < 373; ++id)
      if (Call(x, base, __imp__sub_826D3218, id, 1))
        there.insert(id);
    for (const u32 id : there)
      who.push_back({NameOf(x, base, id), id});
    AskSuperstar(x, base, EncyclopediaWord(hist::kEncyclopedia) + "\n" + EncyclopediaWord(hist::kAskProfile), who,
                 [](const PPCContext &in, u8 *base, u32 id) {
                   if (!g_enc.on || !g_universe_menu)
                     return;
                   g_pages.id = id;
                   g_enc.level = 2;
                   EncyclopediaProfile(in, base);
                 });
    return;
  }
  g_enc.level = 2;
  g_pages.options = false;
  g_pages.section = u32(std::find(std::begin(kGlobalOrder), std::end(kGlobalOrder), kind) - std::begin(kGlobalOrder));
  BuildGlobal(in, base);
  EncyclopediaShow(in, base);
}
void EncyclopediaClose(const PPCContext &in, u8 *base) {
  g_enc.on = false;
  g_enc.level = 0;
  g_pages.menu = false;
  g_pages.page_titles.clear();
  g_hist = {};
  OptionsPanel(in, base, false);
}

// the Universe menu's buttons while its cursor is on the 7th line. True: taken.
bool EncyclopediaButtons(const PPCContext &in, u8 *base, u32 screen, u32 pressed, u32 up, u32 down) {
  const u32 r = bd::mem::load<u32>(g_universe_menu + kRankingsPanel);
  if (!g_enc.on) {
    if (g_line.panel)
      return false;
    g_enc.on = true;
    g_enc.level = 0;
    g_enc.row = 0;
    OptionsPanel(in, base, true);
    if (!g_line.panel) {  // (RANKINGS' panel is busy: at the next frame)
      g_enc.on = false;
      return false;
    }
    g_pages.menu = true;
    g_pages.global_title = g_line.r8848;
    BD_INFO("[univers] encyclopedia: shown");
    return false;
  }
  if (g_enc.quiet) {
    --g_enc.quiet;
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (!pressed)
    return false;
  const u32 page_step = pressed & kRB ? 1 : 2;  // (LB / RB among the 3 categories)
  if (g_enc.level == 0) {
    if (pressed & kA) {
      g_enc.level = 1;
      g_enc.row = 0;
      EncyclopediaList();
    } else if (pressed & (kLB | kRB)) {
      g_enc.category = (g_enc.category + page_step) % 3;
      EncyclopediaList();
    } else {
      if (pressed & (up | down | kB))
        EncyclopediaClose(in, base);  // (before the game moves its cursor or leaves the menu)
      return false;
    }
  } else if (g_enc.level == 1) {
    const u32 rows = u32(EncyclopediaPages(g_enc.category).size());
    if (pressed & kB)
      g_enc.level = 0;
    else if (pressed & up)
      g_enc.row = (g_enc.row + rows - 1) % rows;
    else if (pressed & down)
      g_enc.row = (g_enc.row + 1) % rows;
    else if (pressed & (kLB | kRB))
      g_enc.category = (g_enc.category + page_step) % 3, g_enc.row = 0;
    if (pressed & kA) {
      g_screen = screen;
      EncyclopediaOpen(in, base);
    } else {
      EncyclopediaList();
    }
  } else {
    const std::vector<u32> &pages = EncyclopediaPages(g_enc.category);
    const u32 kind = pages[std::min<size_t>(g_enc.row, pages.size() - 1)];
    const u32 count = u32((g_pages.table.size() + kTableRows - 1) / kTableRows);
    if (pressed & kB) {
      if (kind == kProfile && g_hist.duel < kNobody) {
        EncyclopediaProfile(in, base);
      } else if (kind == 11 && g_hist.a < kNobody) {
        g_hist.a = g_hist.b = kNobody;
        BuildGlobal(in, base);
        EncyclopediaShow(in, base);
      } else {
        g_enc.level = 1;
        EncyclopediaList();
        EncyclopediaShow(in, base);
      }
    } else if (pressed & kA) {
      g_screen = screen;
      if (kind == kProfile)
        AskOpponent(in, base);
      else if (kind == 9)
        AskPastShows(in, base);
      else if (kind == 11)
        AskHeadToHead(in, base);
      else if (kind == 13)
        AskSlammy(in, base);
    } else if (pressed & (kLB | kRB)) {  // the list's next page (a Superstar's profile is chosen in the list only)
      const u32 n = u32(pages.size());
      do {
        g_enc.row = (g_enc.row + (pressed & kRB ? 1 : n - 1)) % n;
      } while (pages[g_enc.row] == kProfile);
      EncyclopediaOpen(in, base);
    } else if ((pressed & up) && g_pages.table_page > 1) {
      ShowTablePage(in, base, r, g_pages.table_page - 1);
    } else if ((pressed & down) && g_pages.table_page < count) {
      ShowTablePage(in, base, r, g_pages.table_page + 1);
    }
  }
  if (g_step != Step::kIdle)
    g_enc.quiet = 10;
  ApplyTable(r);
  bd::mem::store<u32>(screen + 64, 0);
  return true;
}

// ---- the short Universe menu (2.0, user 2026-12-20, as WWE '13's): MATCH CARDS, SCHEDULE, RANKINGS, NEWS,
// EDIT SUPERSTARS, EDIT UNIVERSE. The same copy of the menu's sprites as our line: the 5th line's text is "EDIT
// SUPERSTARS" (A: the game's Superstar editor at once), the 6th's the game's "EDIT UNIVERSE" (A: its box - EDIT TEAM,
// EDIT BRAND, the championships, the calendar, ..., UNIVERSE OPTIONS), the 7th (EDIT BRAND) hidden: the game's cursor
// on it is sent on at once (a press of the way it came: down to MATCH CARDS, up to the 6th).
REXCVAR_DEFINE_BOOL(wwe12_universe_short_menu, true, "WWE12",  // (validated by the user 2026-12-20)
                    "Universe: the short menu (6 lines: EDIT SUPERSTARS, EDIT UNIVERSE with EDIT TEAM / EDIT BRAND / "
                    "UNIVERSE OPTIONS inside), as WWE '13's (2.0, test).");

bool EncyclopediaOn() { return REXCVAR_GET(wwe12_universe_encyclopedia) && REXCVAR_GET(wwe12_universe_short_menu); }

void ShortMenuShow(u32 screen) {
  auto *memory = REX_KERNEL_MEMORY();
  if (!g_line.copy || g_line.room < g_line.count + 2) {
    g_line.room = g_line.count + 2;
    g_line.copy = memory->SystemHeapAlloc(g_line.room * kSprite, 0x10);
  }
  if (!g_line.string2)
    g_line.string2 = memory->SystemHeapAlloc(64, 0x10);
  if (!g_line.copy || !g_line.string2)
    return;
  u8 *copy = bd::mem::at<u8>(g_line.copy);
  std::memcpy(copy, bd::mem::at<u8>(g_line.sprites), g_line.count * kSprite);
  u32 t5 = 0, t6 = 0, t7 = 0, b7 = 0;
  for (u32 i = 0; i < g_line.count; ++i) {
    const u32 e = g_line.copy + i * kSprite;
    const bool font = SameName(e, 80, "font001"), bar = SameName(e, 80, "red_line02");
    if (font && SameName(e, 96, "_05"))
      t5 = e;
    if (font && SameName(e, 96, "_06"))
      t6 = e;
    if (font && SameName(e, 96, "_07"))
      t7 = e;
    if (bar && SameName(e, 96, "_07"))
      b7 = e;
  }
  if (!t5 || !t6 || !t7 || !b7)
    return;
  const auto word = [](u32 sprite) {
    const u32 t = bd::mem::load<u32>(sprite + 200);
    const char *c = t ? bd::mem::try_at<const char>(t) : nullptr;
    return std::string(c ? c : "");
  };
  if (g_line.team_word.empty())
    g_line.team_word = word(t6), g_line.brand_word = word(t7);
  const std::string superstars = Text(kChoiceText + kEditSuperstars);
  std::memset(bd::mem::at<char>(g_line.string2), 0, 64);
  std::memcpy(bd::mem::at<char>(g_line.string2), superstars.data(), std::min<size_t>(superstars.size(), 63));
  const u32 universe = bd::mem::load<u32>(t5 + 200);  // (the game's EDIT UNIVERSE: its text moves down a line)
  bd::mem::store<u32>(t5 + 200, g_line.string2);
  bd::mem::store<u32>(t6 + 200, universe);
  if (EncyclopediaOn() && !g_enc.string)
    g_enc.string = memory->SystemHeapAlloc(64, 0x10);
  if (EncyclopediaOn() && g_enc.string) {
    const std::string text = EncyclopediaWord(hist::kEncyclopedia);
    std::memset(bd::mem::at<char>(g_enc.string), 0, 64);
    std::memcpy(bd::mem::at<char>(g_enc.string), text.data(), std::min<size_t>(text.size(), 63));
    bd::mem::store<u32>(t7 + 200, g_enc.string);
  } else {
    bd::mem::store<u32>(t7 + 180, 1);
    bd::mem::store<u32>(b7 + 180, 1);
  }
  g_line.shown.assign(copy, copy + g_line.count * kSprite);
  bd::mem::store<u32>(g_line.record + g_line.list_at, g_line.copy);
  bd::mem::store<u32>(g_line.record + g_line.count_at, g_line.count);
  g_line.pointed = true;
  g_line.screen = screen;
  static bool s_said = false;
  if (!s_said) {
    s_said = true;
    BD_INFO("[univers] short menu: shown (EDIT TEAM '{}', EDIT BRAND '{}' into EDIT UNIVERSE)", g_line.team_word,
            g_line.brand_word);
  }
}

// EDIT UNIVERSE's box in the short menu: the game's EDIT TEAM / EDIT BRAND (their entries' action, the panel first),
// then what EDIT UNIVERSE's box had
void ShortMenuEntry(const PPCContext &in, u8 *base, u32 entry) {
  const u32 s = g_screen, m = g_universe_menu;
  if (!s || !m)
    return;
  bd::mem::store<u32>(s + 28, entry);
  g_enc.brand = entry == 6;
  SetPanel(in, base, bd::mem::load<u32>(m + (entry == 5 ? 272 : 284)));
  BD_INFO("[univers] short menu: entry {} (the game's)", entry);
  PPCContext x = in;
  x.r3.u64 = s;
  __imp__sub_825453D8(x, base);
}

// UNIVERSE OPTIONS from EDIT UNIVERSE's box: the right panel shows the options, in it at once (B leaves)
bool ShortOptionsPanel(const PPCContext &in, u8 *base) {
  OptionsPanel(in, base, true);
  if (!g_line.panel)
    return false;
  g_line.editing = true;
  g_line.row = 0;
  BuildOptionsTable();
  ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
  BD_INFO("[univers] short menu: UNIVERSE OPTIONS panel (category {})", g_line.category);
  return true;
}

void ShortEditUniverse(const PPCContext &in, u8 *base, u32 screen) {
  g_screen = screen;
  g_menu_frames = 0;
  g_saved_ok = false;
  const CalendarWords &w = CWords();
  Choose(in, base, Text(kAskText),
         {g_line.team_word.empty() ? "EDIT TEAM" : g_line.team_word,
          g_line.brand_word.empty() ? "EDIT BRAND" : g_line.brand_word, Text(kChoiceText + kEditTitles), w.calendar,
          w.matches, OWords().options, TourneyMenuName(), Text(kChoiceText + kResetUniverse)},
         [](const PPCContext &in, u8 *base, size_t i) {
           BD_INFO("[univers] short menu: EDIT UNIVERSE choice {}", i);
           if (i == 0 || i == 1) {
             ShortMenuEntry(in, base, i == 0 ? 5 : 6);
           } else if (i == 2) {
             if (OpenTitles(in, base))
               g_step = Step::kTitles;
           } else if (i == 3) {
             EditCalendar(in, base);
           } else if (i == 4) {
             EditMatches(in, base);
           } else if (i == 5) {
             // UNIVERSE OPTIONS: the panel (one category a page, values changed in it), the box when it cannot show
             if (!REXCVAR_GET(wwe12_universe_options_panel_v2) || !ShortOptionsPanel(in, base))
               UniverseOptions(in, base);
           } else if (i == 6) {
             TourneyMenu(in, base);
           } else {
             g_step = Step::kConfirm;
             Call(in, base, __imp__sub_8254E7E8, kConfirmText);
           }
         });
}

// after the Universe menu's update: the copy, with our line
void MenuLineShow(const PPCContext &in, u8 *base, u32 screen) {
  static bool s_seen = false;
  if (!s_seen) {
    s_seen = true;
    BD_INFO("[univers] menu line: on, Universe menu {:08X}", screen);
  }
  if (!FindMenuRecord(screen))
    return;
  if (REXCVAR_GET(wwe12_universe_short_menu)) {
    ShortMenuShow(screen);
    if (g_line.panel) {  // (UNIVERSE OPTIONS' panel: our rows every frame, the values again every 30)
      static u32 s_frames = 0;
      if (++s_frames % 30 == 0 && !g_enc.on)
        BuildOptionsTable();
      ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
    }
    return;
  }
  if (bd::mem::try_load<u32>(screen + 28) != 6)
    g_line.chosen = false;
  if (g_line.wrap_up && bd::mem::try_load<u32>(screen + 28) == 6) {
    g_line.wrap_up = false;
    g_line.chosen = true;
    BD_INFO("[univers] menu line: UNIVERSE OPTIONS chosen (up from MATCH CARDS)");
    OptionsPanel(in, base, true);
  } else if (g_line.wrap_up && bd::mem::try_load<u32>(screen + 28) != 0) {
    g_line.wrap_up = false;
  }
  if (!g_line.chosen && g_line.panel && g_step == Step::kIdle)
    OptionsPanel(in, base, false);
  if (g_line.chosen && g_line.panel) {  // (the values may have changed in the box: every 30 frames)
    static u32 s_frames = 0;
    if (++s_frames % 30 == 0)
      BuildOptionsTable();
    ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
  }
  auto *memory = REX_KERNEL_MEMORY();
  if (!g_line.copy || g_line.room < g_line.count + 2) {
    g_line.room = g_line.count + 2;
    g_line.copy = memory->SystemHeapAlloc(g_line.room * kSprite, 0x10);
  }
  if (!g_line.string)
    g_line.string = memory->SystemHeapAlloc(64, 0x10);
  if (!g_line.copy || !g_line.string)
    return;
  const std::string word = OWords().options;
  std::memset(bd::mem::at<char>(g_line.string), 0, 64);
  std::memcpy(bd::mem::at<char>(g_line.string), word.data(), std::min<size_t>(word.size(), 63));
  u8 *copy = bd::mem::at<u8>(g_line.copy);
  std::memcpy(copy, bd::mem::at<u8>(g_line.sprites), g_line.count * kSprite);
  // our text: EDIT BRAND's, one step further (4 left, 13 down); our bar: EDIT BRAND's, the same
  const auto place = [&](u32 to, u32 from) {
    std::memcpy(copy + to * kSprite, copy + from * kSprite, kSprite);
    const u32 at = g_line.copy + to * kSprite;
    bd::mem::store<float>(at + 4, bd::mem::load<float>(at + 4) - 4.0f);
    bd::mem::store<float>(at + 8, bd::mem::load<float>(at + 8) + 13.0f);
    return at;
  };
  const u32 text = place(g_line.count, g_line.text);
  bd::mem::store<u32>(text + 200, g_line.string);
  bd::mem::store<u32>(text + 180, 0);
  const u32 bar = place(g_line.count + 1, g_line.bar);
  bd::mem::store<u32>(bar + 180, g_line.chosen ? 0 : 1);
  if (g_line.chosen)
    bd::mem::store<u32>(g_line.copy + g_line.bar * kSprite + 180, 1);  // EDIT BRAND's bar off
  // the 8 lines in the 7's room (user, 2026-12-20: the 8th was out of the frame): MATCH CARDS where it is, EDIT
  // BRAND's place for ours, the steps (4 left, 13 down) x 6/7, the texts 0.9 -> 0.8; each bar 13 under its text
  {
    // both in the copy and on the game's own sprites (if the drawing reads those, the squeeze at least shows)
    u32 texts[8] = {}, bars[8] = {}, own_texts[7] = {}, own_bars[7] = {};
    static const char *const kNames[7] = {"_01", "_02", "_03", "_04", "_05", "_06", "_07"};
    for (u32 i = 0; i < g_line.count; ++i)
      for (u32 k = 0; k < 7; ++k) {
        const u32 e = g_line.copy + i * kSprite, o = g_line.sprites + i * kSprite;
        if (SameName(e, 96, kNames[k]) && SameName(e, 80, "font001"))
          texts[k] = e, own_texts[k] = o;
        if (SameName(e, 96, kNames[k]) && SameName(e, 80, "red_line02"))
          bars[k] = e, own_bars[k] = o;
      }
    texts[7] = text;
    bars[7] = bar;
    if (texts[0] && texts[6] && !g_line.base_set) {
      g_line.base_set = true;
      g_line.x0 = bd::mem::load<float>(own_texts[0] + 4), g_line.y0 = bd::mem::load<float>(own_texts[0] + 8);
      g_line.x6 = bd::mem::load<float>(own_texts[6] + 4), g_line.y6 = bd::mem::load<float>(own_texts[6] + 8);
    }
    if (texts[0] && texts[6]) {
      const float x0 = g_line.x0, y0 = g_line.y0;
      const float dx = (g_line.x6 - x0) / 7.0f, dy = (g_line.y6 - y0) / 7.0f;
      // (the dump: each bar at its text's x and at the NEXT line's y - one step down, 13 for the game's 7 lines; with
      // 13 it fell on our line, user 2026-12-20)
      const float bx = 0.0f, by = dy;
      const auto put = [&](u32 t, u32 b, u32 k) {
        if (t) {
          bd::mem::store<float>(t + 4, x0 + dx * k);
          bd::mem::store<float>(t + 8, y0 + dy * k);
          bd::mem::store<float>(t + 12, 0.8f);
          bd::mem::store<float>(t + 16, 0.8f);
        }
        if (b) {
          bd::mem::store<float>(b + 4, x0 + dx * k + bx);
          bd::mem::store<float>(b + 8, y0 + dy * k + by);
        }
      };
      for (u32 k = 0; k < 8; ++k)
        put(texts[k], bars[k], k);
      // the colours (+184..+195, Kaiko's +200..+208 less 16, as the other fields): our text has EDIT BRAND's (red while
      // the game's cursor is on it, and it stays there while ours is chosen): ours the chosen one's colour only while
      // chosen, else a line's not chosen (MATCH CARDS' or SCHEDULE's, the one the cursor is not on); EDIT BRAND not
      // chosen while ours is
      const u32 cursor = bd::mem::load<u32>(screen + 28);
      const u32 plain = cursor == 0 ? texts[1] : texts[0];
      if (plain && texts[6]) {
        u8 chosen_colour[12], plain_colour[12];
        std::memcpy(chosen_colour, bd::mem::at<u8>(texts[6] + 184), 12);  // (EDIT BRAND's, the cursor on 6)
        std::memcpy(plain_colour, bd::mem::at<u8>(plain + 184), 12);
        if (g_line.chosen) {
          std::memcpy(bd::mem::at<u8>(texts[7] + 184), chosen_colour, 12);
          std::memcpy(bd::mem::at<u8>(texts[6] + 184), plain_colour, 12);
        } else {
          std::memcpy(bd::mem::at<u8>(texts[7] + 184), plain_colour, 12);
        }
        static u32 s_said = 0;
        if (s_said++ < 4)
          BD_INFO("[univers] menu line: colours - chosen {:08X} {:08X} {:08X}, plain {:08X} {:08X} {:08X} (ours chosen {})",
                  bd::mem::load<u32>(texts[6] + 184), bd::mem::load<u32>(texts[6] + 188),
                  bd::mem::load<u32>(texts[6] + 192), bd::mem::load<u32>(plain + 184),
                  bd::mem::load<u32>(plain + 188), bd::mem::load<u32>(plain + 192), g_line.chosen);
      }
      for (u32 k = 0; k < 7; ++k)
        put(own_texts[k], own_bars[k], k);
      static bool s_said = false;
      if (!s_said) {
        s_said = true;
        BD_INFO("[univers] menu line: 8 lines from ({}, {}) step ({}, {}), bars +({}, {}), our text '{}' hidden {} "
                "x {} y {}, bar hidden {}",
                x0, y0, dx, dy, bx, by, word, bd::mem::load<u32>(text + 180), bd::mem::load<float>(text + 4),
                bd::mem::load<float>(text + 8), bd::mem::load<u32>(bar + 180));
      }
    }
  }
  g_line.shown.assign(copy, copy + g_line.count * kSprite);
  bd::mem::store<u32>(g_line.record + g_line.list_at, g_line.copy);
  bd::mem::store<u32>(g_line.record + g_line.count_at, g_line.count + 2);
  static bool s_said = false;
  if (!s_said) {
    s_said = true;
    BD_INFO("[univers] menu line: shown ({:08X} +{} -> copy {:08X}, {} sprites)", g_line.record, g_line.list_at,
            g_line.copy, g_line.count + 2);
  }
  g_line.pointed = true;
  g_line.screen = screen;
}
}  // namespace

// (a new Universe menu, sub_82545A70: our panel of the one before is gone with it)
void Wwe12EncyclopediaNewMenu() {
  const u32 string = g_enc.string;
  if (g_enc.on) {
    g_line.panel = false;
    g_pages.global = g_pages.options = g_pages.menu = false;
    g_pages.page_titles.clear();
  }
  g_enc = {};
  g_enc.string = string;
}

// the screens' buttons (sub_824D20A0): down on EDIT BRAND takes our line, up / down leave it
bool Wwe12MenuLineButtons(const PPCContext &in, u8 *base, u32 screen) {
  if (g_enc.on && g_step != Step::kIdle && bd::mem::try_load<u32>(screen) == kUniverseMenuVtbl) {
    g_enc.quiet = 10;  // (a box over the encyclopedia: its buttons are not the menu's)
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (Enabled() && REXCVAR_GET(wwe12_universe_short_menu) && g_step == Step::kIdle &&
      bd::mem::try_load<u32>(screen) == kUniverseMenuVtbl && g_line.record) {
    const u32 pressed = bd::mem::load<u32>(screen + 64), cursor = bd::mem::load<u32>(screen + 28);
    const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
    const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
    const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
    if (g_line.editing && g_line.panel) {  // UNIVERSE OPTIONS' panel: every button ours
      if (!pressed)
        return false;
      const size_t g = std::min<size_t>(g_line.category, kGroupCount - 1);
      const size_t rows = kOptionGroups[g].size();
      constexpr u32 kLeft = 4, kRight = 8;
      if (pressed & kB) {
        OptionsPanel(in, base, false);
        bd::mem::store<u32>(screen + 64, 0);
        return true;
      }
      if ((pressed & up) && g_line.row > 0)
        --g_line.row;
      else if ((pressed & down) && g_line.row + 1 < rows)
        ++g_line.row;
      else if (pressed & (kLeft | kRight | kA))
        StepOption(in, base, kOptionGroups[g][g_line.row], (pressed & kLeft) ? -1 : 1);
      else if (pressed & (kLB | kRB)) {
        g_line.category = (g_line.category + (pressed & kRB ? 1 : kGroupCount - 1)) % kGroupCount;
        g_line.row = 0;
      }
      BuildOptionsTable();
      ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
      bd::mem::store<u32>(screen + 64, 0);
      return true;
    }
    if (g_enc.on && cursor != 6)  // (never seen: the cursor moved without a press)
      EncyclopediaClose(in, base);
    if (EncyclopediaOn() && cursor == 6 && !g_enc.brand && g_universe_menu)
      return EncyclopediaButtons(in, base, screen, pressed, up, down);
    if (cursor == 6) {  // the hidden line: on at once, the way the cursor came (a press of ours)
      if (g_enc.brand)  // (back from the game's EDIT BRAND: up to EDIT UNIVERSE)
        g_line.skip_down = false;
      const u32 way = g_line.skip_down ? bd::mem::load<u32>(kListMasks + dir * 16 + 8) : bd::mem::load<u32>(kListMasks + dir * 16);
      bd::mem::store<u32>(screen + 64, way ? way : (g_line.skip_down ? kDown : kUp));
      g_line.skip_down = false;
      return false;
    }
    g_enc.brand = false;
    if ((pressed & down) && cursor == 5)
      g_line.skip_down = true;
    else if ((pressed & up) && cursor == 0)
      g_line.skip_down = false;
    return false;
  }
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_menu_line) || g_step != Step::kIdle ||
      bd::mem::try_load<u32>(screen) != kUniverseMenuVtbl || !g_line.record)
    return false;
  const u32 pressed = bd::mem::load<u32>(screen + 64);
  const u32 cursor = bd::mem::load<u32>(screen + 28);
  const u32 dir = std::min<u32>(bd::mem::load<u32>(screen + 20), 3);
  const u32 up = bd::mem::load<u32>(kListMasks + dir * 16) | kUp;
  const u32 down = bd::mem::load<u32>(kListMasks + dir * 16 + 8) | kDown;
  // up on MATCH CARDS wraps to the last line, ours (user 2026-12-20): the game wraps to EDIT BRAND, then ours is
  // taken once its update has moved the cursor
  if (pressed && cursor == 0 && (pressed & up) && !(pressed & down)) {
    g_line.wrap_up = true;
    return false;
  }
  if (!pressed || cursor != 6)
    return false;
  // in the panel (A on our line): every button ours
  if (g_line.chosen && g_line.editing && g_line.panel) {
    const size_t g = std::min<size_t>(g_line.category, kGroupCount - 1);
    const size_t rows = kOptionGroups[g].size();
    constexpr u32 kLeft = 4, kRight = 8;
    if (pressed & kB) {
      g_line.editing = false;
    } else if ((pressed & up) && g_line.row > 0) {
      --g_line.row;
    } else if ((pressed & down) && g_line.row + 1 < rows) {
      ++g_line.row;
    } else if (pressed & (kLeft | kRight | kA)) {
      StepOption(in, base, kOptionGroups[g][g_line.row], (pressed & kLeft) ? -1 : 1);
    } else if (pressed & (kLB | kRB)) {
      g_line.category = (g_line.category + (pressed & kRB ? 1 : kGroupCount - 1)) % kGroupCount;
      g_line.row = 0;
    }
    BuildOptionsTable();
    ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (!g_line.chosen && (pressed & down)) {
    g_line.chosen = true;
    bd::mem::store<u32>(screen + 64, 0);
    BD_INFO("[univers] menu line: UNIVERSE OPTIONS chosen");
    OptionsPanel(in, base, true);
    return true;
  }
  if (g_line.chosen && (pressed & (kLB | kRB)) && g_line.panel && REXCVAR_GET(wwe12_universe_options_panel_v2)) {
    g_line.category = (g_line.category + (pressed & kRB ? 1 : kGroupCount - 1)) % kGroupCount;
    g_line.row = 0;
    BuildOptionsTable();
    ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (g_line.chosen && (pressed & (kLB | kRB)) && g_line.panel) {  // the table's pages
    const u32 pages = u32((g_pages.table.size() + kTableRows - 1) / kTableRows);
    const u32 next = pressed & kRB ? g_pages.table_page % pages + 1 : (g_pages.table_page + pages - 2) % pages + 1;
    const u32 r = bd::mem::load<u32>(g_universe_menu + kRankingsPanel);
    g_pages.table_page = next;
    BuildOptionsTable();
    ShowTablePage(in, base, r, next);
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (g_line.chosen && (pressed & up)) {
    g_line.chosen = false;
    OptionsPanel(in, base, false);
    bd::mem::store<u32>(screen + 64, 0);
    return true;
  }
  if (g_line.chosen && (pressed & (down | kB))) {
    g_line.chosen = false;  // the game wraps to MATCH CARDS (or leaves the menu: B)
    OptionsPanel(in, base, false);
  }
  return false;
}

// A on our line (the menu's action, sub_825453D8): the options' box
bool Wwe12MenuLineChosen(const PPCContext &in, u8 *base, u32 screen) {
  if (Enabled() && REXCVAR_GET(wwe12_universe_short_menu) && g_step == Step::kIdle &&
      bd::mem::try_load<u32>(screen) == kUniverseMenuVtbl) {
    const u32 cursor = bd::mem::load<u32>(screen + 28);
    if (cursor == 6 && EncyclopediaOn() && !g_enc.brand)
      return true;  // (ENCYCLOPEDIA: EncyclopediaButtons)
    if (cursor == 4) {  // EDIT SUPERSTARS: the game's editor at once
      BD_INFO("[univers] short menu: EDIT SUPERSTARS");
      PPCContext x = in;
      __imp__sub_825453D8(x, base);
      return true;
    }
    if (cursor == 5) {  // EDIT UNIVERSE: its box
      ShortEditUniverse(in, base, screen);
      return true;
    }
    return false;
  }
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_menu_line) || g_step != Step::kIdle || !g_line.chosen ||
      bd::mem::try_load<u32>(screen) != kUniverseMenuVtbl)
    return false;
  if (REXCVAR_GET(wwe12_universe_options_panel_v2) && g_line.panel) {
    g_line.editing = true;
    g_line.row = 0;
    BuildOptionsTable();
    ApplyTable(bd::mem::load<u32>(g_universe_menu + kRankingsPanel));
    BD_INFO("[univers] menu line: in the panel (category {})", g_line.category);
    return true;
  }
  BD_INFO("[univers] menu line: UNIVERSE OPTIONS opened");
  g_screen = screen;
  g_menu_frames = 0;
  g_saved_ok = false;
  UniverseOptions(in, base);
  return true;
}

// Every layout menu screen's per-frame update: drives the dialogue while it is open (the screen
// itself keeps updating; its A button waits, see above).
REX_EXTERN(__imp__sub_824D3458);
REX_EXTERN(__imp__sub_8254E7D0);  // message box: idle (none open)?
extern "C" REX_FUNC(sub_824D3458) {
  Wwe12MouseProbeTick(1, ctx, base);
  MenuLineBack(ctx.r3.u32);
  const bool menu_line = Enabled() && (REXCVAR_GET(wwe12_universe_menu_line) || REXCVAR_GET(wwe12_universe_short_menu)) &&
                         bd::mem::try_load<u32>(ctx.r3.u32) == kUniverseMenuVtbl;
  const u32 menu_screen = ctx.r3.u32;
  if (REXCVAR_GET(wwe12_universe_menu_dump) && bd::mem::try_load<u32>(ctx.r3.u32) == kUniverseMenuVtbl)
    UniverseMenuDump(ctx, base, ctx.r3.u32);
  if (REXCVAR_GET(wwe12_universe_probe) && bd::mem::try_load<u32>(ctx.r3.u32) == kSuperstarPageVtbl)
    DumpPageLayout(ctx, base);
  if (g_pages.page && ctx.r3.u32 == g_pages.screen) {
    if (bd::mem::try_load<u32>(g_pages.screen) == kSuperstarPageVtbl)
      KeepButtons();  // before the frame's buttons are read
    else
      g_pages.page = 0;
  }
  // The one-time hint, 120 frames (2 s) after the Universe menu shows.
  if (Enabled() && g_step == Step::kIdle && HintPending() &&
      bd::mem::try_load<u32>(ctx.r3.u32) == kUniverseMenuVtbl) {
    static u32 s_screen = 0, s_frames = 0;
    if (s_screen != ctx.r3.u32) {
      s_screen = ctx.r3.u32;
      s_frames = 0;
    }
    if (++s_frames >= 120 && Call(ctx, base, __imp__sub_8254E7D0, 0)) {
      g_screen = ctx.r3.u32;
      g_step = Step::kHint;
      Call(ctx, base, __imp__sub_8254E680, kHintText);
      HintShown();
    }
  }
  if (Enabled() && REXCVAR_GET(wwe12_universe_title_setup) && g_step == Step::kIdle &&
      bd::mem::try_load<u32>(ctx.r3.u32) == kUniverseMenuVtbl)
    TitleSetupTick(ctx, base, ctx.r3.u32);
  if (Enabled() && REXCVAR_GET(wwe12_universe_ecw_show) && g_step == Step::kIdle &&
      bd::mem::try_load<u32>(ctx.r3.u32) == kUniverseMenuVtbl) {
    static u32 s_ticks = 0;
    if (s_ticks++ % 120 == 0)
      EcwLook(UniverseBlock(ctx, base));
  }
  // TITLE MANAGEMENT open: the Universe menu takes no input meanwhile (its word +224 = 0, as
  // the layout screens' update reads it; 1 gives it back from the next frame). The screen is
  // closed from another screen's update, never from its own.
  // Saving after a reset: the saver works on its own; the Universe menu waits, then says it is done.
  if (g_step == Step::kSaving) {
    if (ctx.r3.u32 == g_screen && (!g_saver || SaveFinished())) {
      if (g_saver)
        EndSave(ctx, base);
      g_step = Step::kDone;
      Call(ctx, base, __imp__sub_8254E680, kResetSavedText);
    }
  } else if (g_step == Step::kTitles) {
    if (ctx.r3.u32 == g_screen)
      bd::mem::store<u32>(g_screen + 224, 0);
    if (g_titles && ctx.r3.u32 != g_titles && TitlesFinished()) {
      CloseTitles(ctx, base);
      bd::mem::store<u32>(g_screen + 224, 1);
      g_step = Step::kIdle;
      UltimateAskVacant(ctx, base);  // ("ultimate" Universe: a show title vacated: tournament or vacant?)
    }
  } else if (g_step != Step::kIdle && ctx.r3.u32 == g_screen) {
    if (g_step == Step::kMenu || g_step == Step::kAttire || g_step == Step::kChoose) {
      const u32 frame = g_menu_frames++;
      if (!REXCVAR_GET(wwe12_universe_probe)) {
        if (g_box_lines == 3)
          PlaceThirdChoice();
        else if (g_box_lines > 3)
          PlaceManyChoices();
      } else {
        // Dev: the box as the game draws it, logged at frame 20 and at each cursor move.
        static u32 s_cursor = 0xFFFFFFFFu;
        const u32 box = bd::mem::load<u32>(kMessageBox);
        const u32 cursor = box ? bd::mem::load<u32>(box + 56) : 0;
        if (frame == 0)
          s_cursor = 0xFFFFFFFFu;
        if (frame == 20 || (frame > 20 && cursor != s_cursor)) {
          s_cursor = cursor;
          DumpChoiceElements(fmt::format("frame {} cursor {}", frame, cursor).c_str());
        }
      }
    }
    u32 answer = 0;
    if (BoxClosed(ctx, base, answer)) {
      const bool yes = answer == 1;
      switch (g_step) {
      case Step::kAttire:
        RestoreChoiceElements();
        BD_INFO("[univers] attire box: answer {}", answer);
        if (g_contender_box)
          ContenderChosen(ctx, base, answer);
        else
          AttireChosen(ctx, base, answer);
        break;
      case Step::kChoose:
        RestoreChoiceElements();
        Chosen(ctx, base, answer);
        break;
      case Step::kMenu:
        RestoreChoiceElements();
        BD_INFO("[univers] EDIT UNIVERSE: choice {}", answer);
        g_step = Step::kIdle;
        if (answer == kEditSuperstars) {
          Call(ctx, base, __imp__sub_825453D8, g_screen);  // the Superstar editor, as before
        } else if (answer == kEditTitles) {
          if (OpenTitles(ctx, base))
            g_step = Step::kTitles;
        } else if (answer == kResetUniverse) {
          g_step = Step::kConfirm;
          Call(ctx, base, __imp__sub_8254E7E8, kConfirmText);
        }
        break;
      case Step::kVacateAsk:
        if (yes) {
          VacateTitle(ctx, base, g_vacate_title);
          g_step = Step::kVacateDone;
          Call(ctx, base, __imp__sub_8254E680, kVacateDoneText);
        } else {
          g_step = Step::kIdle;
        }
        break;
      case Step::kConfirm:
        g_step = Step::kIdle;
        if (yes)
          AskStartMonth(ctx, base);  // then the reset itself (B there: nothing is done)
        break;
      default:
        g_step = Step::kIdle;
        break;
      }
    }
  }
  __imp__sub_824D3458(ctx, base);
  if (menu_line)
    MenuLineShow(ctx, base, menu_screen);  // (our UNIVERSE OPTIONS line, until the next update)
}

// The message box's cursor update (underline 0xD6 + i shown for the cursor's line, hidden for the
// others; text 0xD2 + i red or white). It runs after the box has hidden its unused elements for
// the frame, so the third line's underline is placed again here, last.
REX_EXTERN(__imp__sub_8288F0A0);
extern "C" REX_FUNC(sub_8288F0A0) {
  __imp__sub_8288F0A0(ctx, base);
  if (Enabled() &&
      (g_step == Step::kMenu || g_step == Step::kAttire || g_step == Step::kChoose) &&
      g_box_lines >= 3 && !REXCVAR_GET(wwe12_universe_probe)) {
    if (g_box_lines == 3)
      PlaceThirdChoice();
    else
      PlaceManyChoices();
  }
}

// ---- dev probe (wwe12_universe_probe) -------------------------------------------------------

namespace {

// Return addresses up the guest stack (checked reads: the walk ends at the top of the stack).
void LogChain(const char *what, const PPCContext &ctx) {
  u32 chain[8] = {u32(ctx.lr)};
  u32 frame = ctx.r1.u32;
  for (int i = 1; i < 8 && frame; ++i) {
    const u32 back = bd::mem::try_load<u32>(frame);
    if (!back || back <= frame || back - frame > 0x10000)
      break;
    chain[i] = bd::mem::try_load<u32>(back - 8);
    if (!chain[i])
      break;
    frame = back;
  }
  BD_INFO("[univers] {} from {:08X} <- {:08X} <- {:08X} <- {:08X} <- {:08X} <- {:08X} <- {:08X} <- "
          "{:08X}",
          what, chain[0], chain[1], chain[2], chain[3], chain[4], chain[5], chain[6], chain[7]);
}

}  // namespace

// The A button of the layout menus: the screen, its vtable, its action and first words.
REX_EXTERN(__imp__sub_824D1FB0);
extern "C" REX_FUNC(sub_824D1FB0) {
  if (REXCVAR_GET(wwe12_universe_probe)) {
    const u32 screen = ctx.r3.u32;
    const u32 vtbl = bd::mem::try_load<u32>(screen);
    std::string words;
    for (u32 i = 0; i < 96; ++i)
      words += fmt::format(" {:08X}", bd::mem::try_load<u32>(screen + i * 4));
    BD_INFO("[univers] A: screen 0x{:08X} vtbl 0x{:08X} action 0x{:08X} | words:{}", screen, vtbl,
            bd::mem::try_load<u32>(vtbl + 72), words);
  }
  __imp__sub_824D1FB0(ctx, base);
}

// A menu sound's name is printed into its object (sub_8270EEB0(object, format, ...), name at
// object+8): "Decision_8000_0_0" when an entry is chosen.
void Wwe12PyroSoundName(u32 object, u32 lr);  // wwe12_pyro_music.cpp (Gameplay, PYRO MUSIC study)
REX_EXTERN(__imp__sub_8270EEB0);
extern "C" REX_FUNC(sub_8270EEB0) {
  const u32 object = ctx.r3.u32;
  const PPCContext in = ctx;
  __imp__sub_8270EEB0(ctx, base);
  Wwe12PyroSoundName(object, uint32_t(in.lr));
  if (!REXCVAR_GET(wwe12_universe_probe) || !object)
    return;
  const char *name = bd::mem::try_at<const char>(object + 8);
  if (name && (std::strncmp(name, "Decision", 8) == 0 || std::strncmp(name, "Cancel", 6) == 0))
    LogChain(name[0] == 'D' ? "cue Decision" : "cue Cancel", in);
}

// ---- matches per show: the bookers' "number of matches" ------------------------------------------

// A weekly show's match templates (sub_826DC6E8(table, group, i): table +4 groups, group at
// table + 8 + g * 508, its +2 the templates, NULL past them) are fewer than our number: the booker
// (sub_826F15E8, the call returning to 0x826F1690) skips a slot without one, but a card rule then
// reads it (crash seen with RAW at 6, 2026-10-27). So, with our number, the last match takes the
// last template (the main event / title one, as the game's 4th of 4) and the others cycle through
// the other templates. PPVs stay at 6 at most (the game's own number).
thread_local u32 t_weekly_matches = 0;  // our number for the card being booked on this thread
thread_local u32 t_weekly_default = 0;  // the game's number for it (its last template: the main event)
// The rested Superstars' repair below (a match about to be dropped gets a rested Superstar back) was only for our
// number of matches; since 1.5 (user, 2026-11-20: SmackDown often at 0-1 match with the game's number, its small
// roster resting) it is for every weekly card. t_weekly_card = the card's number when the repair is on, 0 if not.
REXCVAR_DEFINE_BOOL(wwe12_universe_rested_repair, true, "WWE12",
                    "Universe: a weekly match about to be dropped (nobody free) may take a rested Superstar, even "
                    "with the game's number of matches (false = before 1.5: only with MATCHES PER SHOW set).");
thread_local u32 t_weekly_card = 0;

namespace {
u32 MatchCount(u32 slot, u32 game) {
  LoadMatchCounts();
  const u32 n = g_matches[slot];
  return n ? std::min<u32>(n, 8) : game;
}
}  // namespace

// The match templates (wuniData.pac MTDT, 84 bytes; +4 the kind, sub_826EA830): weekly RAW / SmackDown take table 13
// (32 groups of 4: kinds 1, 2, 3, 8, 19, the 4th always kind 4, the main event), the shows after a PPV table 15
// (sub_826CD010: 4 templates, all kind 8 = a #1 contender's match, one per title of the show). Matches past the
// game's number reused those templates: two #1 contender's matches for the same title with the same Superstar
// (a player's SmackDown after TLC, 2026-11-06), and the card rules then dropping matches (fewer than asked). So our
// extra matches take the show's own weekly templates other than kind 8 (and, after a PPV, never table 15's).
constexpr u32 kContenderKind = 8;
thread_local u32 t_regular_template = 0;  // the weekly template this booker call picked (0x826F1690)

// Women's matches per weekly card (2.0, a player's suggestion of 2026-12-11). The game has no cap in its code: its 32
// weekly card templates (table 13) have one kind 3 match at most (sub_826EA830: kind 3 = the show's Divas title, booker
// +16; its places "n-th of that title's ranking", slot code 0 with the rank at +22), 7 of them none. So, with the
// setting, ordinary men's matches of the card (kinds 1, 19, 4 first, then the tag match 2; never the main event, never
// a #1 contender's match, kind 8) take women's singles templates of ours: a copy of a game's kind 3 singles template
// with other ranks (after the ranks the card's own Divas match uses: 1 v 2, then 3 v 4, 5 v 6). Read in the code: no
// card rule (0x8203E680, card-level rules 6, 21, 23) drops a second match of a kind; a match nobody can fill is repaired
// by rule 22 (sub_826F09D0) as a singles match of the show's minor title's ranking (men), as any other.
thread_local u32 t_weekly_total = 0;   // the weekly card's number of matches (ours or the game's)
thread_local u32 t_weekly_women = 0;   // women's matches wanted on it (0: the game's)
thread_local u32 t_weekly_booker = 0;  // the weekly booker booking its matches (sub_826F15E8's r3)
constexpr u32 kDivaKind = 3;

namespace {
// the template index (in its group) the weekly booker's match i gets: the game's, or our mapping below
u32 WeeklyIndex(u32 table, u32 group, u32 i) {
  const u32 n = t_weekly_matches, d = t_weekly_default;
  const u32 g = table + 8 + group * 508, count = bd::mem::load<u16>(g + 2);
  if (!n)
    return i;
  if (d >= 2 && count >= d) {
    if (i + 1 == n)
      return d - 1;
    if (i < d - 1)
      return i;
    std::vector<u32> plain;
    for (u32 k = 0; k + 1 < d; ++k)
      if (bd::mem::load<u32>(g + 4 + k * 84 + 4) != kContenderKind)
        plain.push_back(k);
    const u32 extra = i - (d - 1);
    return plain.empty() ? extra % (d - 1) : plain[extra % plain.size()];
  }
  if (count && i >= count)
    return i + 1 == n ? count - 1 : count >= 2 ? i % (count - 1) : 0;
  return i;
}

// our women's singles template q (0-2) after the card's own Divas ranks (base 0-3): ranks base+1+2q v base+2+2q
u32 WomenTemplate(u32 table, u32 base, u32 q) {
  static std::mutex s_lock;
  static u32 s_made[4][3] = {};
  std::lock_guard<std::mutex> lock(s_lock);
  base = std::min<u32>(base, 3), q = std::min<u32>(q, 2);
  if (s_made[base][q])
    return s_made[base][q];
  u32 source = 0;  // a game's kind 3 singles template (format 1) of this table
  const u32 groups = bd::mem::load<u32>(table + 4);
  for (u32 g = 0; g < groups && g < 64 && !source; ++g) {
    const u32 at = table + 8 + g * 508, count = std::min<u32>(bd::mem::load<u16>(at + 2), 6);
    for (u32 k = 0; k < count && !source; ++k)
      if (bd::mem::load<u32>(at + 4 + k * 84 + 4) == kDivaKind && bd::mem::load<u32>(at + 4 + k * 84 + 12) == 1)
        source = at + 4 + k * 84;
  }
  if (!source)
    return 0;
  const u32 t = REX_KERNEL_MEMORY()->SystemHeapAlloc(84, 0x10);
  if (!t)
    return 0;
  std::memcpy(bd::mem::at<u8>(t), bd::mem::at<u8>(source), 84);
  for (u32 slot = 0; slot < 10; ++slot) {  // {u8 code, u8, u16 rank}: two places of the Divas ranking, no others
    bd::mem::store<u8>(t + 20 + slot * 4, slot < 2 ? 0 : 255);
    bd::mem::store<u8>(t + 21 + slot * 4, 0);
    bd::mem::store<u16>(t + 22 + slot * 4, slot < 2 ? u16(base + 1 + 2 * q + slot) : u16(0xFFFF));
  }
  s_made[base][q] = t;
  return t;
}

// the women's template the weekly booker's match i takes (0: its own)
u32 WomenPick(u32 table, u32 group, u32 i) {
  const u32 want = std::min<u32>(t_weekly_women, 3), total = std::min<u32>(t_weekly_total, 8);
  const u32 booker = t_weekly_booker;
  if (!want || total < 2 || i + 1 >= total || !booker || bd::mem::load<u32>(booker + 16) >= 23)
    return 0;  // (the main event stays; a show without a Divas title: none)
  const u32 g = table + 8 + group * 508, count = bd::mem::load<u16>(g + 2);
  if (!count || count > 6)
    return 0;
  std::vector<u32> kinds;
  u32 have = 0, base = 0;
  for (u32 j = 0; j + 1 < total; ++j) {
    const u32 t = g + 4 + std::min<u32>(WeeklyIndex(table, group, j), count - 1) * 84;
    kinds.push_back(bd::mem::load<u32>(t + 4));
    if (kinds.back() != kDivaKind)
      continue;
    ++have;
    for (u32 slot = 0; slot < 10; ++slot)
      if (bd::mem::load<u8>(t + 20 + slot * 4) == 0 && bd::mem::load<u16>(t + 22 + slot * 4) != 0xFFFF)
        base = std::max<u32>(base, bd::mem::load<u16>(t + 22 + slot * 4));
  }
  if (have >= want)
    return 0;
  std::vector<u32> pick;  // singles first, then the tag match
  for (u32 pass = 0; pass < 2; ++pass)
    for (u32 j = 0; j < kinds.size() && pick.size() < want - have; ++j)
      if (pass == 0 ? kinds[j] == 1 || kinds[j] == 19 || kinds[j] == 4 : kinds[j] == 2)
        pick.push_back(j);
  const auto it = std::find(pick.begin(), pick.end(), i);
  return it == pick.end() ? 0 : WomenTemplate(table, base, u32(it - pick.begin()));
}
}  // namespace

REX_EXTERN(__imp__sub_826DC6E8);
extern "C" REX_FUNC(sub_826DC6E8) {
  const u32 table = ctx.r3.u32, group = ctx.r4.u32 & 0xFFFF, i = ctx.r5.u32 & 0xFFFF;
  const u32 n = t_weekly_matches, d = t_weekly_default;
  if (!n && t_weekly_women && ctx.lr == 0x826F1690 && table && group < bd::mem::load<u32>(table + 4)) {
    if (const u32 w = WomenPick(table, group, i)) {  // (the game's number of matches: only the women's matches)
      BD_INFO("[univers] women: match {} of {} becomes a women's match (template {:08X}, group {})", i,
              t_weekly_total, w, group);
      ctx.r3.u64 = w;
      t_regular_template = w;
      return;
    }
  }
  // only the weekly booker's picks (sub_826F15E8), with our number of matches
  if (n && ctx.lr > 0x826F15E8 && ctx.lr < 0x826F1948 && table &&
      group < bd::mem::load<u32>(table + 4)) {
    const u32 count = bd::mem::load<u16>(table + 8 + group * 508 + 2);
    const auto kind = [&](u32 k) { return bd::mem::load<u32>(table + 8 + group * 508 + 4 + k * 84 + 4); };
    if (ctx.lr == 0x826F1690 && t_weekly_women) {
      if (const u32 w = WomenPick(table, group, i)) {
        BD_INFO("[univers] women: match {} of {} becomes a women's match (template {:08X}, group {})", i,
                t_weekly_total, w, group);
        ctx.r3.u64 = w;
        t_regular_template = w;
        return;
      }
    }
    if (ctx.lr == 0x826F1690 && d >= 2 && count >= d) {
      // the game's template d - 1 is its main event (the 4th of RAW's 4): only our last match takes it; the extra
      // ones (d - 1 .. n - 2) take the other templates that aren't #1 contender's matches, in turn
      u32 to = i;
      if (i + 1 == n) {
        to = d - 1;
      } else if (i >= d - 1) {
        std::vector<u32> plain;
        for (u32 k = 0; k + 1 < d; ++k)
          if (kind(k) != kContenderKind)
            plain.push_back(k);
        const u32 extra = i - (d - 1);
        to = plain.empty() ? extra % (d - 1) : plain[extra % plain.size()];
        BD_INFO("[univers] matches: extra match {} takes template {} of group {} (kind {})", i, to, group, kind(to));
      }
      if (to != i)
        ctx.r5.u64 = to;
      __imp__sub_826DC6E8(ctx, base);
      t_regular_template = ctx.r3.u32;
      return;
    }
    if (ctx.lr == 0x826F16C8 && i >= d && t_regular_template) {
      // after a PPV (table 15: a #1 contender's match per title): our extra matches stay the weekly ones
      BD_INFO("[univers] matches: after a PPV, extra match {} keeps its weekly template", i);
      ctx.r3.u64 = t_regular_template;
      return;
    }
    if (count && i >= count) {
      // a group with fewer templates than our number left the slot empty and a card rule read it
      // (sub_826EF988, a player's crash in 1.0.0 with RAW / SmackDown at 5). Past the group's templates, the last
      // match takes its last one, the others cycle the rest.
      const u32 to = i + 1 == n ? count - 1 : count >= 2 ? i % (count - 1) : 0;
      BD_INFO("[univers] matches: template {} of group {} -> {} (the group has {})", i, group,
              to, count);
      ctx.r5.u64 = to;
    }
  }
  __imp__sub_826DC6E8(ctx, base);
}

// Safety net: a weekly booker's match (sub_826F15E8(booker, entry of 48 bytes, i, …), entry +0 its
// template) past the game's number still without a template is booked again as one of the game's
// own matches, which always have one (an empty entry crashes the card rules, sub_826EB510).
REX_EXTERN(__imp__sub_826F15E8);
extern thread_local bool t_chaos_story;  // ("ultimate" Universe: a story's match being booked)
extern "C" REX_FUNC(sub_826F15E8) {
  const PPCContext in = ctx;
  t_chaos_story = bd::mem::try_load<u32>(in.r3.u32 + 11100 + 4 * (in.r5.u32 & 0xFFFF)) != 0xFFFFFFFFu;
  t_weekly_booker = in.r3.u32;  // (the women's matches: its Divas title)
  __imp__sub_826F15E8(ctx, base);
  t_chaos_story = false;
  const u32 entry = in.r4.u32, i = in.r5.u32 & 0xFFFF;
  const u32 n = t_weekly_matches, d = t_weekly_default;
  if (!n || d < 2 || i < d || !entry || bd::mem::load<u32>(entry))
    return;
  for (u32 k = 0; k + 1 < d && !bd::mem::load<u32>(entry); ++k) {
    PPCContext again = in;
    again.r5.u64 = (in.r5.u64 & ~0xFFFFull) | ((i + k) % (d - 1));
    __imp__sub_826F15E8(again, base);
  }
  if (bd::mem::load<u32>(entry))
    bd::mem::store<u32>(entry + 8, i);  // its own place on the card
  BD_WARN("[univers] matches: match {} had no template, booked again ({})", i,
          bd::mem::load<u32>(entry) ? "ok" : "still empty");
}

// Rested Superstars. Before a weekly card (sub_826EB510), the game takes out of the available set every Superstar on
// a card of the last 7 days back to the last PPV (sub_826E2340(set, id) from 0x826EB8B4: set + 4 * id = 0). With
// more matches than the game's, half the brand rests the next week and the places can't be filled: a match with a
// place nobody (512) is invalid (sub_826EAAF8), the game's repair (rule 22, sub_826F09D0(entry, record): a singles
// match of two available Superstars of the show's ranking) finds nobody, and the match is dropped (2 to 4 matches
// with 6 asked, a player and the user, 2026-11-06). So, only for a match about to be dropped, the rested
// Superstars not on this card are made available for the repair, and taken out again after it.
struct Rested {
  u32 set, id, flag;
};
thread_local std::vector<Rested> t_rested;  // this card's rested Superstars (cleared when a card starts)

// NXT (show 3) is booked by a RAW booker: the booker made for it is remembered so it gets its own number of matches.
// sub_826EB218 makes the booker of today's show (sub_826D0840 on a Universe view, as it does).
// The booker's vtbl[4] books the card with its show number written in the code (sub_826F1DA8: r6 = 0 RAW, 1DB0 = 1,
// 1DB8 = 2, then sub_826F1CF0 -> sub_826F15E8(this, ?, ?, show, view)): NXT's card was RAW's (RAW's brand and titles,
// seen 2026-11-13). sub_826F1CF0 is given show 3 for NXT's booker. NXT's record lists brands 0 and 1 in the game's
// data (+929 + b): it gets the NXT brand instead (wwe12_universe_nxt_brand) when that brand has Superstars.
REXCVAR_DEFINE_INT32(wwe12_universe_nxt_brand, 2, "WWE12",
                     "Universe: the brand whose Superstars NXT books (-1 = the game's data: RAW and SmackDown).");
u32 g_nxt_booker = 0;
REX_EXTERN(__imp__sub_826D3218);
REX_EXTERN(__imp__sub_82A32DB8);
REX_EXTERN(__imp__sub_826D2B50);
void NxtBrands(const PPCContext &x, u8 *base, u32 u) {
  if (!u)
    return;
  u32 count[13] = {};
  std::string first[13];
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(x, base, __imp__sub_826D3218, id, 1) || Call(x, base, __imp__sub_82A32DB8, id))
      continue;
    const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
    if (brand >= 13)
      continue;
    if (count[brand]++ < 4)
      first[brand] += fmt::format(" {}", id);
  }
  static bool s_logged = false;
  if (!s_logged) {
    s_logged = true;
    for (u32 b = 0; b < 13; ++b)
      if (count[b])
        BD_INFO("[univers] NXT: brand {} has {} Superstars (ids{} ...)", b, count[b], first[b]);
  }
  // Its match templates: table record +900 (u16, sub_826CBFE8; tables at 0x82231590, sub_826D6800, 17), group +902
  // (low byte, sub_826CC000); sub_826DC6E8(table, group, i) gives NULL past them, and the booker then reads a NULL
  // template (crash seen 2026-11-13 on NXT's first card). NXT takes RAW's (the tables may not be readable here: a
  // check of them crashed, 2026-11-13).
  const u32 r = u + kShowRecords + 3 * kShowRecordSize, raw = u + kShowRecords;
  BD_INFO("[univers] NXT: templates table {} group {:04X}, RAW's table {} group {:04X}", bd::mem::load<u16>(r + 900),
          bd::mem::load<u16>(r + 902), bd::mem::load<u16>(raw + 900), bd::mem::load<u16>(raw + 902));
  bd::mem::store<u16>(r + 900, bd::mem::load<u16>(raw + 900));
  bd::mem::store<u8>(r + 903, bd::mem::load<u8>(raw + 903));  // the group: the u16's low byte (big-endian)
  const int32_t nxt = REXCVAR_GET(wwe12_universe_nxt_brand);
  if (nxt < 0 || nxt >= 13 || count[nxt] < 4)
    return;
  for (u32 b = 0; b < 13; ++b)
    bd::mem::store<u8>(r + 929 + b, u8(b == u32(nxt)));
  BD_INFO("[univers] NXT: books brand {} ({} Superstars), record {:08X}", nxt, count[nxt], r);
}

namespace {
bool NxtProbeLive() { return g_nxt_booker && NxtOn(); }
}  // namespace

// (dev log) who asks a Superstar's brand while NXT's booker lives (each caller once)
extern "C" REX_FUNC(sub_826D2B50) {
  const u32 from = u32(ctx.lr), id = ctx.r3.u32;
  __imp__sub_826D2B50(ctx, base);
  if (g_nxt_booker && NxtOn()) {
    static std::mutex s_lock;
    static std::set<u32> s_seen;
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_seen.size() < 80 && s_seen.insert(from).second)
      BD_INFO("[univers] NXT probe: brand of {} asked from {:08X} -> {} (nxt booking {})", id, from, ctx.r3.u32,
              t_nxt_booking);
  }
}

// (dev log) the brand filter (vtable 0x8203E3A0, its brand at +8) seen while NXT's card is booked
REX_EXTERN(__imp__sub_826E11E0);
extern "C" REX_FUNC(sub_826E11E0) {
  const u32 brand = bd::mem::try_load<u32>(ctx.r3.u32 + 8);
  __imp__sub_826E11E0(ctx, base);
  if (t_nxt_booking && g_nxt_probe_lines < 40) {
    ++g_nxt_probe_lines;
    BD_INFO("[univers] NXT probe: brand filter {} -> {} (from {:08X})", brand, ctx.r3.u32, u32(ctx.lr));
  }
}
REX_EXTERN(__imp__sub_826E1230);
extern "C" REX_FUNC(sub_826E1230) {
  const u32 show = bd::mem::try_load<u32>(ctx.r3.u32 + 8);
  __imp__sub_826E1230(ctx, base);
  if (t_nxt_booking && g_nxt_probe_lines < 40) {
    ++g_nxt_probe_lines;
    BD_INFO("[univers] NXT probe: show filter {} -> {} (from {:08X})", show, ctx.r3.u32, u32(ctx.lr));
  }
}

REX_EXTERN(__imp__sub_826F1CF0);
extern "C" REX_FUNC(sub_826F1CF0) {
  if (g_nxt_booker && ctx.r3.u32 == g_nxt_booker && ctx.r6.u32 == 0) {
    ctx.r6.u64 = 3;
    BD_INFO("[univers] NXT: card booked as show 3");
  }
  const bool nxt = g_nxt_booker && ctx.r3.u32 == g_nxt_booker;
  t_nxt_booking = nxt;
  if (nxt)
    g_nxt_probe_lines = 0;
  __imp__sub_826F1CF0(ctx, base);
  t_nxt_booking = false;
}
REX_EXTERN(__imp__sub_826EB218);
REX_EXTERN(__imp__sub_826D0840);
// The view's current show (the one being booked): inside the booker factory, for a created show, its base's number,
// so the factory builds its base's kind of booker (sub_826EB218 reads it once, right after opening its view).
extern "C" REX_FUNC(sub_826D0840) {
  __imp__sub_826D0840(ctx, base);
  if (t_factory_show >= 0)
    ctx.r3.u64 = u32(t_factory_show);
}
thread_local bool t_making_nxt = false;  // sub_826EB218 is making NXT's booker
extern "C" REX_FUNC(sub_826EB218) {
  // (2.0) a created show (4-9): its base's booker - sub_826D0840, read by the factory, answers the base meanwhile
  t_factory_show = -1;
  g_brand_night = {};
  BrandNight night;
  if (Enabled()) {
    const u32 uu = Call(ctx, base, __imp__sub_82683A30, 0);
    bool any = false;
    for (u32 k = kFirstCreatedShow; k <= kLastCreatedShow && !any; ++k)
      any = CreatedShow(uu, k);
    if (any) {
      PPCContext y = ctx;
      y.r1.u32 = (y.r1.u32 - 0x1000) & ~0xFu;
      const u32 view = y.r1.u32 + 0x800;
      Call(y, base, __imp__sub_826CDC48, view);
      const u32 show = Call(y, base, __imp__sub_826D0840, view);
      Call(y, base, __imp__sub_826CE098, view);
      if (CreatedShow(uu, show)) {
        t_factory_show = int(CreatedBase(uu, show));
        BD_INFO("[univers] created show {}: booked by show {}'s booker", show, t_factory_show);
        night.show = show, night.brand = OwnBrand(uu, show);
      }
    }
  }
  if (!NxtOn()) {
    g_nxt_booker = 0;
    __imp__sub_826EB218(ctx, base);
    t_factory_show = -1;
    if (night.brand != kNoBrand && ctx.r3.u32) {
      night.booker = ctx.r3.u32;
      g_brand_night = night;  // (its job, sub_826EB510, is started after this)
    }
    return;
  }
  PPCContext x = ctx;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 show = Call(x, base, __imp__sub_826D0840, view);
  if (show == 3)
    NxtBrands(x, base, Call(x, base, __imp__sub_82683A30, 0));  // before the booker reads the record
  t_making_nxt = show == 3;
  __imp__sub_826EB218(ctx, base);
  t_making_nxt = false;
  t_factory_show = -1;
  const u32 booker = ctx.r3.u32;
  if (night.brand != kNoBrand && booker) {
    night.booker = booker;
    g_brand_night = night;
  }
  if (g_nxt_booker == booker)
    g_nxt_booker = 0;  // (the same address is reused by the next show's booker)
  if (!booker || bd::mem::try_load<u32>(booker) != kBookerRaw)
    return;
  if (show == 3) {
    g_nxt_booker = booker;
    BD_INFO("[univers] NXT: booker {:08X}", booker);
  } else if (g_nxt_booker == booker) {
    g_nxt_booker = 0;
  }
}

// The booker's constructor reads its show's roster with the show number written in the code (RAW sub_826F1950:
// sub_826F1308(this, 0); SmackDown 1): NXT's booker reads show 3's (NXT's card had RAW's Superstars, 2026-11-13).
REX_EXTERN(__imp__sub_826F1308);
extern "C" REX_FUNC(sub_826F1308) {
  if (t_making_nxt && ctx.r4.u32 == 0) {
    ctx.r4.u64 = 3;
    BD_INFO("[univers] NXT: booker reads show 3's roster");
  }
  __imp__sub_826F1308(ctx, base);
}

REX_EXTERN(__imp__sub_826F19E0);
extern "C" REX_FUNC(sub_826F19E0) {  // RAW / SmackDown: 4
  // a "return 4" shared with other code (a match calls it with r3 = 0 / 1: crash seen 2026-10-27
  // when it was read unchecked): only a booker's r3 is a pointer to one of their vtables
  const u32 vtbl = bd::mem::try_load<u32>(ctx.r3.u32);
  const bool nxt = vtbl == kBookerRaw && ctx.r3.u32 == g_nxt_booker;
  __imp__sub_826F19E0(ctx, base);
  if (Enabled() && (vtbl == kBookerRaw || vtbl == kBookerSmackDown)) {
    const u32 slot = vtbl == kBookerRaw ? (nxt ? kNxtSlot : 0) : 1;
    t_weekly_default = ctx.r3.u32;
    ctx.r3.u64 = MatchCount(slot, ctx.r3.u32);
    t_weekly_matches = g_matches[slot] ? ctx.r3.u32 : 0;
    t_weekly_card = t_weekly_matches || REXCVAR_GET(wwe12_universe_rested_repair) ? ctx.r3.u32 : 0;
    t_weekly_total = ctx.r3.u32;
    t_weekly_women = u32(std::clamp<int32_t>(REXCVAR_GET(wwe12_universe_women_matches), 0, 3));
  }
}

REX_EXTERN(__imp__sub_82E05C90);
extern "C" REX_FUNC(sub_82E05C90) {  // Superstars: 3 (shared with other classes)
  const u32 vtbl = bd::mem::try_load<u32>(ctx.r3.u32);
  __imp__sub_82E05C90(ctx, base);
  if (Enabled() && vtbl == kBookerSuperstars) {
    t_weekly_default = ctx.r3.u32;
    ctx.r3.u64 = MatchCount(2, ctx.r3.u32);
    t_weekly_matches = g_matches[2] ? ctx.r3.u32 : 0;
    t_weekly_card = t_weekly_matches || REXCVAR_GET(wwe12_universe_rested_repair) ? ctx.r3.u32 : 0;
    t_weekly_total = ctx.r3.u32;
    t_weekly_women = 0;  // (Superstars' templates have no women's match)
  }
}

REX_EXTERN(__imp__sub_826F1EF8);
REX_EXTERN(__imp__sub_826D6800);  // the card templates' table n (0-16)
thread_local u32 t_ppv_total = 0;  // the PPV card's number of matches (the women's Divas title matches below)

// Survivor Series (PPV 21, table 11): its groups 1 and 2 open with RAW against SmackDown, 3 on 3 (kind 5, category 16,
// format 7: slots code 9 ranks 3-5 v code 13 ranks 3-5; group 0 has none). A PPV's record keeps group 0 (+902, all
// PPVs at 0 in the "show records" logs of 2026-11-30 .. 2026-12-14: only the weekly shows' advance, sub_826CC020), so
// the game never booked it. With wwe12_universe_survivor_teams, a card of group 0 there takes group 1 or 2 (by year).
REXCVAR_DEFINE_BOOL(wwe12_universe_survivor_teams, true, "WWE12",
                    "Universe: Survivor Series ends with the game's RAW v SmackDown 3-on-3 elimination match as its "
                    "main event (its other card layouts) (false = the game's: its first layout, without it).");
// PPVs of one brand (2.0): EDIT CALENDAR's HOST (RAW / SMACKDOWN / BOTH) writes the PPV record's brands (+929 RAW, +930
// SmackDown), but the game reads them only for its Royal Rumble (rule 21, sub_826EFBA0 -> sub_826D0598) and its stories
// (sub_826E9338): a PPV's card templates (tables 0-12) are the titles of both brands (kinds 9 / 10 / 11 RAW's minor /
// Divas / major, 12 / 13 / 14 SmackDown's, 15 the tag titles; 5 = RAW v SmackDown). With wwe12_universe_ppv_one_brand,
// a PPV hosted by one brand drops the other brand's title matches and the RAW v SmackDown match: a shorter card (the
// booker's count, sub_826F1EF8, and its match i -> the kept template, sub_826EA960). Stories' and special matches stay.
REXCVAR_DEFINE_BOOL(wwe12_universe_ppv_one_brand, true, "WWE12",
                    "Universe: a PPV hosted by RAW or SmackDown only (EDIT CALENDAR) has only that brand's title "
                    "matches, the tag titles and its special matches: a shorter card (false = the game's: both "
                    "brands' titles whatever the host).");
struct PpvCut {
  u32 table = ~0u, group = ~0u;
  std::vector<u32> keep;  // card match i -> the group's template
};
thread_local PpvCut t_ppv_cut;
u32 SurvivorGroup(const PPCContext &in, u8 *base, u32 table, u32 group, bool log) {
  if (!REXCVAR_GET(wwe12_universe_survivor_teams) || table != 11 || group != 0)
    return group;
  const u32 u = UniverseBlock(in, base);
  const u32 g = 1 + (u ? bd::mem::load<u32>(u + kUniverseDay) / 336 % 2 : 0);
  if (log)
    BD_INFO("[univers] survivor: Survivor Series card takes layout {} (RAW v SmackDown, 3 on 3)", g);
  return g;
}

// The number of matches (2.0, the user's wish of 2026-12-25: a choice for each PPV): the PPV's own ("ppvmatches"), else
// ALL PPVs', is the whole card, 1 to 8. Fewer than the layout's: the main event, the PPV's special matches, the major
// titles, then the layout's first ones stay (before, the last templates fell, the main event with them). More: the
// matches we add below (titles, special ones), then singles matches without a title. None asked: the game's 6, and ours.
thread_local u32 t_ppv_asked = 0;  // the number asked for the card being made (0: none)
static void PpvCount(PPCContext &ctx, u8 *base) {  // PPVs: 6
  const PPCContext in = ctx;
  __imp__sub_826F1EF8(ctx, base);
  t_ppv_total = ctx.r3.u32;
  t_ppv_cut = {};
  t_ppv_asked = 0;
  if (!Enabled() || bd::mem::try_load<u32>(in.r3.u32) != 0x8203EB44u || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 u = UniverseBlock(x, base);
  if (!u)
    return;
  // the PPV whose card is made: this week's, else next week's (U + 0xDDD0, month * 4 + week)
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), now = (day / 28) % 12 * 4 + (day / 7) % 4;
  u32 ppv = bd::mem::load<u8>(u + kPpvTable + now);
  if (ppv < 10 || ppv > 22)
    ppv = bd::mem::load<u8>(u + kPpvTable + (now + 1) % 48);
  if (ppv < 10 || ppv > 22)
    return;
  const u32 own = PpvMatches(ppv);
  t_ppv_asked = std::min<u32>(own ? own : MatchCount(3, 0), 8);  // (more: the opening half, at the end of the file)
  const u32 r = u + kShowRecords + ppv * kShowRecordSize;
  const bool raw = bd::mem::load<u8>(r + 929) != 0, sd = bd::mem::load<u8>(r + 930) != 0;
  const bool one = REXCVAR_GET(wwe12_universe_ppv_one_brand) && raw != sd;  // (both or neither: the game's)
  const u32 table = bd::mem::load<u16>(r + 900), layout = bd::mem::load<u16>(r + 902) & 0xFF;
  const u32 group = SurvivorGroup(x, base, table, layout, false);
  const u32 tb = table < 13 ? Call(x, base, __imp__sub_826D6800, table) : 0;
  if (!tb || group >= bd::mem::load<u32>(tb + 4) || (!one && (!t_ppv_asked || t_ppv_asked >= ctx.r3.u32))) {
    if (t_ppv_asked && t_ppv_asked < ctx.r3.u32)
      ctx.r3.u64 = t_ppv_total = t_ppv_asked;
    return;
  }
  const u32 g = tb + 8 + group * 508, count = std::min<u32>(bd::mem::load<u16>(g + 2), 6);
  const auto kind_at = [&](u32 j) { return bd::mem::load<u32>(g + 4 + j * 84 + 4); };
  std::vector<u32> keep;
  std::string dropped;
  for (u32 j = 0; j < count; ++j) {
    const u32 kind = kind_at(j);
    if (one && ((raw ? kind >= 12 && kind <= 14 : kind >= 9 && kind <= 11) || kind == 5))
      dropped += fmt::format(" {}", kind);
    else
      keep.push_back(j);
  }
  if (keep.empty() || (one && keep.size() < 2))
    return;
  if (!one && group != layout)  // (Survivor Series' 3 on 3, template 0, is the main event: PpvTemplate below)
    std::rotate(keep.begin(), keep.begin() + 1, keep.end());
  const u32 n = std::min<u32>(t_ppv_asked ? t_ppv_asked : ctx.r3.u32, u32(keep.size()));
  while (keep.size() > n) {  // the least important of the others leaves, the last ones first
    size_t out = 0;
    int least = 9;
    for (size_t k = 0; k + 1 < keep.size(); ++k) {
      const u32 kind = kind_at(keep[k]), category = bd::mem::load<u32>(g + 4 + keep[k] * 84 + 8);
      const int worth = kind == 30 || kind == 31 || category == 13 || category == 15 || category == 17 ? 4
                        : kind == 11 || kind == 14                                                   ? 3
                        : kind >= 9 && kind <= 15                                                    ? 2
                                                                                                     : 1;
      if (worth <= least)
        least = worth, out = k;
    }
    if (keep.size() == 1)
      break;
    dropped += fmt::format(" {}", kind_at(keep[out]));
    keep.erase(keep.begin() + std::ptrdiff_t(out));
  }
  if (dropped.empty())
    return;
  t_ppv_cut.table = table;
  t_ppv_cut.group = group;
  t_ppv_cut.keep = keep;
  ctx.r3.u64 = n;
  t_ppv_total = n;
  // (sub_826F1EF8 is asked often: logged once per card)
  static thread_local std::string s_last;
  std::string line = fmt::format("PPV {} hosted by {}: {} matches ({} asked; table {} layout {}; kinds{} dropped)", ppv,
                                 !one ? "all" : raw ? "RAW only" : "SmackDown only", n, t_ppv_asked, table, group, dropped);
  if (line != s_last)
    BD_INFO("[univers] one brand: {}", line);
  s_last = std::move(line);
}

// The PPVs' women's matches (with wwe12_universe_women_matches): a PPV's card templates (tables 0-12, 3 groups of 6)
// have one Divas title match at most (kind 10 = RAW's Divas title, 13 = SmackDown's: sub_826EA830 ->
// sub_826D26D8(brand, 3)), some none. The PPV booker's match i (vtable 0x8203EB44 slot 4, sub_826F1F00) takes its
// template from sub_826EA960(booker, table, group, i). With the setting at 1, a PPV without one gets one (RAW's, or
// SmackDown's when RAW's is missing); at 2 or 3, both. A missing one takes the place of a match without a title (not
// the last one, the main event; not a story's match, booker +11100 + 4 i; not a Royal Rumble / Elimination Chamber,
// kinds 30 / 31), else of its brand's minor title match (9 RAW, 12 SmackDown). Its template is a game's own singles
// kind 10 / 13 template (the champion against a contender) of any PPV table.
REX_EXTERN(__imp__sub_826EA960);
REX_EXTERN(__imp__sub_826D6800);  // the card templates' table n (0-16)
REX_EXTERN(__imp__sub_826D26D8);  // a brand's title of a kind (brand, 0 major / 1 minor / 3 Divas), 23 none
// A title both brands have (SHOW EDIT > CHAMPIONSHIPS gives any title to any show) was at stake twice on a PPV: RAW's and
// SmackDown's matches of that sort. The first of the two on the card is a contenders' match instead: a singles match
// without a title (the weekly kind 1, or 3 for the Divas), the title's ranks after those of its real match.
thread_local u32 t_card_give = 23;  // the title of the template just given, when it isn't its kind's
static u32 ContenderTemplate(const PPCContext &x, u8 *base, u32 title, bool divas, u32 first) {
  const u32 tb = Call(x, base, __imp__sub_826D6800, 13);
  static thread_local u32 s_made = 0;
  if (!s_made)
    s_made = REX_KERNEL_MEMORY()->SystemHeapAlloc(32 * 84, 0x10);  // (23-31: the special matches' places)
  if (!tb || !s_made || title >= 32)
    return 0;
  const u32 groups = std::min<u32>(bd::mem::load<u32>(tb + 4), 32), t = s_made + title * 84;
  for (u32 q = 0; q < groups; ++q) {
    const u32 g = tb + 8 + q * 508, n = std::min<u32>(bd::mem::load<u16>(g + 2), 6);
    for (u32 k = 0; k < n; ++k) {
      const u32 at = g + 4 + k * 84;
      if (bd::mem::load<u32>(at + 4) != (divas ? 3u : 1u) || bd::mem::load<u32>(at + 8) != 1 ||
          bd::mem::load<u32>(at + 12) != 1)
        continue;
      std::memcpy(bd::mem::at<u8>(t), bd::mem::at<u8>(at), 84);
      for (u32 slot = 0; slot < 10; ++slot) {
        bd::mem::store<u8>(t + 20 + slot * 4, slot < 2 ? 0 : 255);
        bd::mem::store<u8>(t + 21 + slot * 4, 0);
        bd::mem::store<u16>(t + 22 + slot * 4, slot < 2 ? u16(first + slot) : u16(0xFFFF));
      }
      return t;
    }
  }
  return 0;
}
static void PpvTemplate(PPCContext &ctx, u8 *base) {
  t_card_give = 23;
  bool cut = false;
  if (Enabled() && bd::mem::try_load<u32>(ctx.r3.u32) == 0x8203EB44u) {
    PPCContext x = ctx;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const u32 table = ctx.r4.u32 & 0xFFFF, i = ctx.r6.u32 & 0xFFFF;
    const u32 g0 = ctx.r5.u32 & 0xFFFF, g1 = SurvivorGroup(x, base, table, g0, i == 0);
    ctx.r5.u64 = g1;
    if (t_ppv_cut.table == table && t_ppv_cut.group == g1 && i < t_ppv_cut.keep.size()) {
      BD_INFO("[univers] one brand: PPV match {} takes template {}", i, t_ppv_cut.keep[i]);
      ctx.r6.u64 = t_ppv_cut.keep[i];
      cut = true;
    } else if (g1 != g0) {
      // Survivor Series' 3 on 3 (its layouts' template 0) as the main event (a player's wish, 2026-12-14): the card's
      // last match; the others move up one (the stories' matches are the card's places, not the templates')
      const u32 n = t_ppv_total ? t_ppv_total : 6;
      ctx.r6.u64 = i + 1 < n ? i + 1 : 0;
      if (i + 1 == n)
        BD_INFO("[univers] survivor: the 3 on 3 is the main event (match {} of {})", i, n);
    }
  }
  const PPCContext in = ctx;
  __imp__sub_826EA960(ctx, base);
  const u32 want = u32(std::clamp<int32_t>(REXCVAR_GET(wwe12_universe_women_matches), 0, 2));
  // (a PPV of one brand: its kept templates as they are, the women's setting not mixed with them)
  if (cut || !want || !Enabled() || !ctx.r3.u32 || bd::mem::try_load<u32>(in.r3.u32) != 0x8203EB44u)
    return;
  const u32 booker = in.r3.u32, group = in.r5.u32 & 0xFFFF, i = in.r6.u32 & 0xFFFF;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 table = Call(x, base, __imp__sub_826D6800, in.r4.u32 & 0xFFFF);
  if (!table || group >= bd::mem::load<u32>(table + 4))
    return;
  const u32 g = table + 8 + group * 508, count = std::min<u32>(bd::mem::load<u16>(g + 2), 8);
  const u32 total = std::min<u32>(t_ppv_total ? t_ppv_total : count, count);
  if (total < 2 || i + 1 >= total)
    return;
  std::vector<u32> kinds;
  for (u32 j = 0; j < total; ++j)
    kinds.push_back(bd::mem::load<u32>(g + 4 + j * 84 + 4));
  const auto has = [&](u32 k) { return std::find(kinds.begin(), kinds.end(), k) != kinds.end(); };
  const auto titled = [&](u32 k) {  // (that brand has a Divas title)
    return (Call(x, base, __imp__sub_826D26D8, k == 10 ? 0 : 1, 3) & 0xFFFF) < 23;
  };
  u32 have = u32(has(10)) + u32(has(13));
  std::vector<u32> missing;
  for (const u32 k : {10u, 13u})
    if (have + missing.size() < want && !has(k) && titled(k))
      missing.push_back(k);
  // their places: a match without a title, else the brand's minor title match
  std::vector<std::pair<u32, u32>> placed;  // {match, kind}
  const auto taken = [&](u32 j) {
    return std::any_of(placed.begin(), placed.end(), [&](const auto &p) { return p.first == j; });
  };
  for (const u32 k : missing) {
    u32 at = ~0u;
    for (u32 pass = 0; pass < 2 && at == ~0u; ++pass)
      for (u32 j = 0; j + 1 < total && at == ~0u; ++j) {
        if (taken(j) || bd::mem::try_load<u32>(booker + 11100 + 4 * j) != 0xFFFFFFFFu)
          continue;
        const u32 kind = kinds[j];
        if (pass == 0 ? (kind < 9 || kind > 15) && kind != 30 && kind != 31 && kind != 5  // (5: RAW v SmackDown)
                      : kind == (k == 10 ? 9u : 12u))
          at = j;
      }
    if (at != ~0u)
      placed.push_back({at, k});
  }
  u32 kind = 0;
  for (const auto &p : placed)
    if (p.first == i)
      kind = p.second;
  if (!kind)
    return;
  const u32 divas = Call(x, base, __imp__sub_826D26D8, kind == 10 ? 0 : 1, 3) & 0xFFFF;
  if (REXCVAR_GET(wwe12_universe_title_setup) && (kind == 13 || has(13)) && (have || placed.size() > 1) && divas < 23 &&
      divas == (Call(x, base, __imp__sub_826D26D8, kind == 10 ? 1 : 0, 3) & 0xFFFF)) {
    if (const u32 t = ContenderTemplate(x, base, divas, true, 4)) {  // (one Divas title for both: once at stake)
      BD_INFO("[univers] women: PPV match {} of {} (kind {}) becomes a Divas contenders' match", i, total, kinds[i]);
      t_card_give = divas;
      ctx.r3.u64 = t;
      return;
    }
  }
  for (u32 t = 0; t < 13; ++t) {  // a game's singles template of that kind
    const u32 tb = Call(x, base, __imp__sub_826D6800, t);
    if (!tb)
      continue;
    const u32 groups = std::min<u32>(bd::mem::load<u32>(tb + 4), 8);
    for (u32 q = 0; q < groups; ++q) {
      const u32 at = tb + 8 + q * 508, n = std::min<u32>(bd::mem::load<u16>(at + 2), 8);
      for (u32 k = 0; k < n; ++k)
        if (bd::mem::load<u32>(at + 4 + k * 84 + 4) == kind && bd::mem::load<u32>(at + 4 + k * 84 + 12) == 1) {
          BD_INFO("[univers] women: PPV match {} of {} (kind {}) becomes the {} Divas title match (table {})", i, total,
                  kinds[i], kind == 10 ? "RAW" : "SmackDown", t);
          ctx.r3.u64 = at + 4 + k * 84;
          return;
        }
    }
  }
}

// One tag title per brand (wwe12_universe_title_setup): a PPV's layout has one tag title match at most (kind 15, the
// booker's +12: its titles are RAW's or SmackDown's, month after month), and most layouts are title matches only. So a
// PPV of both brands whose layout has one gets one more match (7; a card holds 8), before the main event: the other
// brand's. A PPV of one brand has that brand's (sub_826EA830 below).
// A vacant title (wwe12_universe_vacant_titles; no tournament for it, two contenders) not on the card gets one more
// match too, while there is room (8): first against second of its ranking, whose winner the game makes the champion
// (sub_826D4030: the holders are only compared with him). On the card already, with more than two Superstars: the
// same plain match instead (not the Elimination Chambers, category 15).
constexpr u32 kRumbleShotDays = 250;  // (the women's Rumble winner's title match: at the next WrestleMania)
constexpr u32 kOtherTag = 99;  // (the tag title the layout's own match has not)
struct PpvExtra {
  u32 title = 23, tpl = 0;
  bool plain = false;  // (a singles match without a title, to reach the number asked)
};
struct PpvTitles {
  u32 matches = 0;              // the card's matches without ours
  std::vector<PpvExtra> extra;  // ours
  std::map<u32, u32> plain;     // a vacant title's kind on the card -> the plain template
  std::map<u32, PpvExtra> again;  // a shared title's other kind on the card -> its contenders' match
  bool all = false;             // ours are the whole card (Night of Champions)
  u32 now = 23;                 // the template just given is ours: its title, asked next (sub_826EA830)
};
thread_local PpvTitles t_ppv_titles;
thread_local u32 t_ppv_booker = 0;
static bool TwoTagTitles(const PPCContext &x, u8 *base, u32 &raw, u32 &sd) {
  raw = Call(x, base, __imp__sub_826D26D8, 0, 2), sd = Call(x, base, __imp__sub_826D26D8, 1, 2);
  return raw < 23 && sd < 23 && raw != sd;
}
// a game's plain match for a title of a kind (9-15): the ranking's first against its second
static u32 PlainTitleTemplate(const PPCContext &x, u8 *base, u32 kind) {
  const bool tag = kind == 15;
  for (u32 t = 0; t < 13; ++t) {
    const u32 tb = Call(x, base, __imp__sub_826D6800, t);
    const u32 groups = tb ? std::min<u32>(bd::mem::load<u32>(tb + 4), 8) : 0;
    for (u32 q = 0; q < groups; ++q) {
      const u32 g = tb + 8 + q * 508, n = std::min<u32>(bd::mem::load<u16>(g + 2), 6);
      for (u32 k = 0; k < n; ++k) {
        const u32 at = g + 4 + k * 84;
        if (bd::mem::load<u32>(at + 4) != kind || bd::mem::load<u32>(at + 8) != 1 ||
            bd::mem::load<u32>(at + 12) != (tag ? 4u : 1u))
          continue;
        bool plain = true;  // {u8 code 0, u8, u16 rank}: 1 v 2, or 1 1 v 2 2
        for (u32 slot = 0; slot < (tag ? 4u : 2u); ++slot)
          plain = plain && bd::mem::load<u8>(at + 20 + slot * 4) == 0 &&
                  bd::mem::load<u16>(at + 22 + slot * 4) == (tag ? slot / 2 : slot) + 1;
        if (plain)
          return at;
      }
    }
  }
  return 0;
}
// ... of another format (8 / 9 / 14 / 13: 3 to 6 Superstars), the player's choice: a copy of ours, one a title
static u32 MadeTitleTemplate(u32 plain, u32 title, u32 format) {
  if (!plain || bd::mem::load<u32>(plain + 12) == format)
    return plain;
  static thread_local u32 s_made = 0;
  if (!s_made)
    s_made = REX_KERNEL_MEMORY()->SystemHeapAlloc(23 * 84, 0x10);
  if (!s_made || title >= 23)
    return plain;
  const u32 t = s_made + title * 84, n = format == 8 ? 3 : format == 9 ? 4 : format == 14 ? 5 : 6;
  std::memcpy(bd::mem::at<u8>(t), bd::mem::at<u8>(plain), 84);
  bd::mem::store<u32>(t + 12, format);
  for (u32 slot = 0; slot < 10; ++slot) {
    bd::mem::store<u8>(t + 20 + slot * 4, slot < n ? 0 : 255);
    bd::mem::store<u8>(t + 21 + slot * 4, 0);
    bd::mem::store<u16>(t + 22 + slot * 4, slot < n ? u16(slot + 1) : u16(0xFFFF));
  }
  return t;
}
// a singles match without a title for the card's place k: a title's ranks first and first + 1 (each place its own copy)
static u32 PlainMatchTemplate(const PPCContext &x, u8 *base, u32 k, u32 first) {
  static thread_local u32 s_made = 0;
  if (!s_made)
    s_made = REX_KERNEL_MEMORY()->SystemHeapAlloc(8 * 84, 0x10);
  const u32 from = s_made && k < 8 ? ContenderTemplate(x, base, 31, false, first) : 0;
  if (!from)
    return 0;
  std::memcpy(bd::mem::at<u8>(s_made + k * 84), bd::mem::at<u8>(from), 84);
  return s_made + k * 84;
}
extern "C" REX_FUNC(sub_826F1EF8) {
  const PPCContext in = ctx;
  PpvCount(ctx, base);
  t_ppv_titles = {};
  const u32 n = ctx.r3.u32;
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_title_setup) || n < 2 ||
      bd::mem::try_load<u32>(in.r3.u32) != 0x8203EB44u || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 u = UniverseBlock(x, base);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), now = (day / 28) % 12 * 4 + (day / 7) % 4;
  u32 ppv = bd::mem::load<u8>(u + kPpvTable + now);  // (as PpvCount: this week's, else next week's)
  if (ppv < 10 || ppv > 22)
    ppv = bd::mem::load<u8>(u + kPpvTable + (now + 1) % 48);
  if (ppv < 10 || ppv > 22)
    return;
  const u32 r = u + kShowRecords + ppv * kShowRecordSize, table = bd::mem::load<u16>(r + 900);
  const bool champions = table == 8 && REXCVAR_GET(wwe12_universe_night_of_champions);
  if (table >= 13 || (n > 7 && !champions))
    return;
  const u32 tb = Call(x, base, __imp__sub_826D6800, table);
  const u32 group = SurvivorGroup(x, base, table, bd::mem::load<u16>(r + 902) & 0xFF, false);
  if (!tb || group >= bd::mem::load<u32>(tb + 4))
    return;
  const u32 g = tb + 8 + group * 508, count = std::min<u32>(bd::mem::load<u16>(g + 2), 8);
  const bool cut = t_ppv_cut.table == table && t_ppv_cut.group == group;  // (one brand's)
  PpvTitles ours;
  ours.matches = n;
  const u32 most = t_ppv_asked ? std::max(t_ppv_asked, n) : 8;  // (the number asked is the whole card's)
  const auto kind_title = [&](u32 kind) {  // 9 / 10 / 11 RAW's minor / Divas / major, 12 / 13 / 14 SmackDown's
    static constexpr u32 kSort[3] = {1, 3, 0};
    return Call(x, base, __imp__sub_826D26D8, kind < 12 ? 0 : 1, kSort[(kind - 9) % 3]) & 0xFFFF;
  };
  std::map<u32, u32> card;  // the title kinds on the card -> their template
  for (u32 j = 0; j < (cut ? u32(t_ppv_cut.keep.size()) : std::min(n, count)); ++j) {
    const u32 at = g + 4 + (cut ? t_ppv_cut.keep[j] : j) * 84, kind = bd::mem::load<u32>(at + 4);
    if (kind < 9 || kind > 15)
      continue;
    card[kind] = at;
    const u32 other = kind < 12 ? kind + 3 : kind - 3;
    if (kind == 15 || !card.count(other))
      continue;
    const u32 title = kind_title(kind);
    if (title >= 23 || title != kind_title(other))
      continue;
    u32 last = 1;  // (the real match, the later of the two, takes the ranking's first ones)
    for (u32 slot = 0; slot < 10; ++slot)
      if (bd::mem::load<u8>(at + 20 + slot * 4) == 0 && bd::mem::load<u16>(at + 22 + slot * 4) < 30)
        last = std::max<u32>(last, bd::mem::load<u16>(at + 22 + slot * 4));
    if (const u32 t = ContenderTemplate(x, base, title, kind == 13 || kind == 10, last + 1)) {
      ours.again[other] = {title, t};
      card.erase(other);
    }
  }
  u32 raw = 23, sd = 23;
  const bool two = TwoTagTitles(x, base, raw, sd);
  const bool of_raw = bd::mem::load<u8>(r + 929) != 0, of_sd = bd::mem::load<u8>(r + 930) != 0;
  if (champions && (of_raw || of_sd)) {
    std::map<u32, u32> layout;  // title -> the game's template for it there
    u32 main_event = 23;
    for (const auto &[kind, at] : card) {
      const u32 title = kind < 15 ? kind_title(kind) : of_raw ? raw : sd;
      if (title < 23)
        layout[title] = at;
      if (title < 23 && at == g + 4 + (std::min(count, 6u) - 1) * 84)
        main_event = title;
    }
    u32 brands = u32(of_raw) | u32(of_sd) << 1;
    for (u32 b = 2; b < 13; ++b)
      if ((OwnBrandsMask(u) >> b & 1) && PpvHas(u, ppv, b))
        brands |= 1u << b;
    if (auto all = ChampionsCard(x, base, u, ppv, brands, layout, main_event); all.size() >= 2) {
      if (t_ppv_asked >= 2 && all.size() > t_ppv_asked)  // (the last ones are the most important)
        all.erase(all.begin(), all.end() - std::ptrdiff_t(t_ppv_asked));
      for (const ChampionsMatch &m : all)
        ours.extra.push_back({m.title, m.tpl});
      ours.matches = u32(all.size()), ours.all = true;
      t_ppv_booker = in.r3.u32;
      ctx.r3.u64 = all.size();
      t_ppv_titles = std::move(ours);
      return;
    }
  }
  if (n > 7)
    return;
  // (2.0: before the vacant and the other brands' titles, which took the last places at the user's first test,
  // 2026-12-25: more matches for the special ones asked, made of them by MakeSpecialMatches; one less for each title match of
  // the women that a women's Chamber or the Rumble winner's match takes the place of)
  if (SpecialMatchesOn() || WomenEvents()) {
    const WomenLines &w = WomenToday(day);
    const int titled = int(card.count(10)) + int(card.count(13));
    const u32 e = ppv == 16 ? 1 : ppv == 11 ? 2 : ppv == 10 ? 3 : 0;
    int more = 0;
    if (e) {
      const int men = SpecialCount(e, false), women = SpecialCount(e, true);
      more = (men < 0 ? 0 : men - 1) + (e == 2 ? std::max(0, women - titled) : women);
    } else if (ppv == 12 && !titled && w.rumble < 512 && day <= w.rumble_day + kRumbleShotDays) {
      more = 1;
    }
    // (singles matches without a title, from the 3rd of a minor or Divas title's ranking on, all replaced after)
    const u32 divas = kind_title(10) < 23 ? kind_title(10) : kind_title(13);
    const u32 minor = kind_title(9) < 23 ? kind_title(9) : kind_title(12);
    int made = 0;
    for (; made < more && made < 8 && n + ours.extra.size() < most; ++made) {
      const bool of_women = divas < 23 && made < 2;
      const u32 title = of_women ? divas : minor, t = ContenderTemplate(x, base, 23 + made, of_women, 3 + 2 * (made % 3));
      if (title >= 23 || !t)
        break;
      ours.extra.push_back({title, t});
    }
    static u32 s_said = ~0u;  // (asked many times a card)
    if (const u32 now = day * 64 + n * 8 + u32(made); more > 0 && std::exchange(s_said, now) != now)
      BD_INFO("[univers] special matches: {} more match(es) on the PPV {} card ({} wanted, {} already)", made, ppv, more, n);
  }
  if (two && of_raw == of_sd && card.count(15) && n + ours.extra.size() < most)
    ours.extra.push_back({kOtherTag, card[15]});
  if (VacantTitlesOn()) {
    std::set<u32> there;  // the titles on the card
    for (const auto &[kind, at] : card) {
      if (kind < 15) {
        there.insert(kind_title(kind));
      } else {
        if (of_raw || of_raw == of_sd)
          there.insert(raw);
        if (of_sd || of_raw == of_sd)
          there.insert(sd);
      }
    }
    const u32 brands = of_raw == of_sd ? 3 : of_raw ? 1 : 2;
    u32 own = 0;  // (and those of the other brands taking part)
    for (u32 b = 2; b < 13; ++b)
      if ((OwnBrandsMask(u) >> b & 1) && PpvHas(u, ppv, b))
        own |= 1u << b;
    for (auto [title, kind] : VacantForPpv(x, base, u, brands | own)) {
      if (kind < 12 && !card.count(kind) && card.count(kind + 3) && kind_title(kind + 3) == title)
        kind += 3;  // (a shared title: its match is SmackDown's)
      const std::vector<u32> made = VacantMatch(title);
      const u32 plain = MadeTitleTemplate(PlainTitleTemplate(x, base, kind), title, made.empty() ? kind == 15 ? 4 : 1 : made[0]);
      if (!plain)
        continue;
      if (!there.count(title)) {
        if (n + ours.extra.size() < most)
          ours.extra.push_back({title, plain});
      } else if (card.count(kind) && kind != 15 &&
                 (!made.empty() || (bd::mem::load<u32>(card[kind] + 8) != 15 &&
                                    bd::mem::load<u32>(card[kind] + 12) != 1))) {
        ours.plain[kind] = plain;
      }
    }
  }
  if (BrandTitlesOn() && (of_raw || of_sd))  // (its other brands' titles, the oldest defenses first, while there is room)
    for (const BrandPpvMatch &m : BrandPpvTitles(x, base, u, ppv)) {
      if (n + ours.extra.size() >= most)
        break;
      if (const u32 t = PlainTitleTemplate(x, base, m.kind))
        ours.extra.push_back({m.title, t});
    }
  // still fewer than asked: singles matches without a title, RAW's and SmackDown's minor titles' rankings in turn (one
  // whose Superstars are on the card already is made again by the game's repair, or ours: wwe12_universe_smart_booking)
  for (u32 k = 0; t_ppv_asked && k < 8 && n + ours.extra.size() < t_ppv_asked; ++k) {
    const bool of_smackdown = of_raw == of_sd ? k % 2 != 0 : of_sd;
    u32 title = kind_title(of_smackdown ? 12 : 9);
    if (title >= 23)
      title = kind_title(of_smackdown ? 9 : 12);
    const u32 t = title < 23 ? PlainMatchTemplate(x, base, k, 3 + 2 * (of_raw == of_sd ? k / 2 : k)) : 0;
    if (!t)
      break;
    ours.extra.push_back({title, t, true});
  }
  t_ppv_booker = in.r3.u32;
  ctx.r3.u64 = n + ours.extra.size();
  t_ppv_titles = std::move(ours);
}
extern "C" REX_FUNC(sub_826EA960) {
  const u32 booker = ctx.r3.u32, i = ctx.r6.u32 & 0xFFFF, n = t_ppv_titles.matches;
  t_ppv_titles.now = 23;
  if (!Enabled() || !n || bd::mem::try_load<u32>(booker) != 0x8203EB44u) {
    PpvTemplate(ctx, base);
    return;
  }
  if (t_ppv_titles.all) {
    // (Night of Champions: the most important ones last, a story's places - its own match - for the first ones)
    if (i >= n) {
      PpvTemplate(ctx, base);
      return;
    }
    std::vector<u32> order;
    for (const bool story : {true, false})
      for (u32 j = 0; j < n; ++j)
        if ((bd::mem::try_load<u32>(booker + 11100 + 4 * j) != 0xFFFFFFFFu) == story)
          order.push_back(j);
    const PpvExtra &e = t_ppv_titles.extra[std::find(order.begin(), order.end(), i) - order.begin()];
    t_ppv_titles.now = e.title;
    ctx.r3.u64 = e.tpl;
    BD_INFO("[univers] night of champions: match {} of {} is for the title {}", i, n, e.title);
    return;
  }
  // our matches' places: before the main event, the last ones no story has (else the last ones)
  const u32 m = u32(t_ppv_titles.extra.size()), total = n + m;
  std::set<u32> places;
  for (u32 pass = 0; pass < 2; ++pass)
    for (u32 j = total - 1; j-- > 0 && places.size() < m;)
      if (pass || bd::mem::try_load<u32>(booker + 11100 + 4 * j) == 0xFFFFFFFFu)
        places.insert(j);
  const u32 before = u32(std::distance(places.begin(), places.lower_bound(i)));
  if (places.count(i)) {
    const PpvExtra &e = t_ppv_titles.extra[before];
    t_ppv_titles.now = e.title;
    ctx.r3.u64 = e.tpl;
    if (e.plain) {
      bd::mem::store<u32>(e.tpl + 16, i + 1);  // (its header: MATCH #n)
      BD_INFO("[univers] matches per show: PPV match {} of {}: one more without a title", i, total);
    } else if (e.title == kOtherTag)
      BD_INFO("[univers] titles: PPV card: match {} of {} is the other brand's tag title match", i, total);
    else
      BD_INFO("[univers] titles: PPV card: match {} of {} is for the title {} (vacant, or another brand's)", i, total, e.title);
    return;
  }
  ctx.r6.u64 = i - before;
  PpvTemplate(ctx, base);
  if (t_card_give < 23) {
    t_ppv_titles.now = t_card_give;
    return;
  }
  const u32 kind = ctx.r3.u32 ? bd::mem::load<u32>(ctx.r3.u32 + 4) : 0;
  if (const auto it = t_ppv_titles.again.find(kind); it != t_ppv_titles.again.end()) {
    BD_INFO("[univers] titles: PPV card: match {} of {} (kind {}): title {} is both brands', a contenders' match", i, total,
            kind, it->second.title);
    t_ppv_titles.now = it->second.title;
    ctx.r3.u64 = it->second.tpl;
    return;
  }
  if (const auto it = t_ppv_titles.plain.find(kind); it != t_ppv_titles.plain.end()) {
    BD_INFO("[univers] titles: PPV card: match {} of {} (kind {}, its title vacant): the match for it", i, total,
            kind);
    ctx.r3.u64 = it->second;
  }
}
REX_EXTERN(__imp__sub_826EA830);  // a card template's title (booker, kind)
thread_local u32 t_card_title = 23;  // the PPV match being made: its title (its match type is asked next)
static void CardTitle(PPCContext &ctx, u8 *base);
extern "C" REX_FUNC(sub_826EA830) {
  const bool ppv = ctx.lr == 0x826F1F90;
  CardTitle(ctx, base);
  t_card_title = ppv ? ctx.r3.u32 : 23;
}
static void CardTitle(PPCContext &ctx, u8 *base) {
  const u32 lr = u32(ctx.lr), booker = ctx.r3.u32, kind = ctx.r4.u32;
  const PPCContext in = ctx;
  __imp__sub_826EA830(ctx, base);
  const u32 ours = t_ppv_titles.now;
  t_ppv_titles.now = 23;
  if (lr != 0x826F1F90 || !Enabled() || !REXCVAR_GET(wwe12_universe_title_setup))
    return;
  if (ours < 23) {
    ctx.r3.u64 = ours;
    return;
  }
  if (kind != 15)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  u32 raw = 23, sd = 23;
  const u32 u = UniverseBlock(x, base), ppv = bd::mem::load<u32>(booker + 11136);
  if (!TwoTagTitles(x, base, raw, sd) || !u || ppv < 10 || ppv > 22)
    return;
  const u32 r = u + kShowRecords + ppv * kShowRecordSize, was = ctx.r3.u32;
  const bool of_raw = bd::mem::load<u8>(r + 929) != 0, of_sd = bd::mem::load<u8>(r + 930) != 0;
  if (of_raw != of_sd)
    ctx.r3.u64 = of_raw ? raw : sd;
  else if (ours == kOtherTag)
    ctx.r3.u64 = was == raw ? sd : raw;
  BD_INFO("[univers] titles: PPV {} tag title match for title {} (the game's: {})", ppv, ctx.r3.u32, was);
}

// Which show airs on a day (view, day): a PPV set to Saturday is there, not on its week's Sunday (SaturdayPpv).
REX_EXTERN(__imp__sub_826CCCD8);
REX_EXTERN(sub_826CCB88);
extern "C" REX_FUNC(sub_826CCCD8) {
  const u32 view = ctx.r3.u32, day = ctx.r4.u32, weekday = day % 7;
  if (weekday >= 5 && SaturdayPpvsOn()) {
    const u32 u = bd::mem::load<u32>(view + 4), ppv = u ? SaturdayPpv(u, day) : u32(kNoShow);
    if (ppv != kNoShow) {
      if (weekday == 5 || (TwoNights(ppv) && !t_skip_sunday))
        ctx.r3.u64 = Call(ctx, base, sub_826CCB88, view, ppv);
      else
        ctx.r3.u64 = view + 292;  // the view's empty entry, as the game's own answer
      return;
    }
  }
  __imp__sub_826CCCD8(ctx, base);
}
// SHOW EDIT's ACCEPT writes the show back on its weekday (U + 0xDE00 + weekday): harmless for a PPV on a Sunday (byte 6
// is never read), but a PPV edited on a Saturday would air every Saturday. It goes to byte 6 as the others.
REX_EXTERN(__imp__sub_826CCFC8);
extern "C" REX_FUNC(sub_826CCFC8) {
  if (ctx.r4.u32 < 6 && ctx.r5.u32 >= 10 && ctx.r5.u32 <= 22 && Enabled())
    ctx.r4.u64 = 6;
  __imp__sub_826CCFC8(ctx, base);
}

// SCHEDULE's cells (sub_8255C408): 28 cells (4 weeks x 7 days), each a 16-byte entry (table at
// 0x82023790..: +4 the layout group 0x2C, +8 its first element, +12 another), drawn with
// sub_8255BFD8(screen, day, cell): the show of the day (sub_826CCCD8(screen+29708, day)) gives its
// logo to the cell's picture. The layout only has a real picture (kind 0xBCA, sprite "PPV_raw") in the
// cells of the game's own days (Monday, Thursday, Friday, Sunday); the others hold a "dummy" (kind
// 0x1027) that draws nothing: a show moved there (EDIT CALENDAR) was not seen. So a cell with a show
// and a dummy first element gets a copy of a real picture element (Monday's cell of the same group),
// keeping its own place (+4 x, +8 y), name (+96) and picture object (+204).
REX_EXTERN(__imp__sub_8255BFD8);
REX_EXTERN(__imp__sub_824C5490);  // layout manager: element (manager, group, index)
constexpr u32 kDummyElement = 0x1027;
std::map<u32, std::array<u8, 240>> g_cell_original;  // cells' dummy elements we made pictures
// Empty days' pictures (2.0): the game draws a cell (sub_8255C0D8 one, sub_8255C408 all 28) only for days with a show,
// and after sub_8255BFD8 sets its elements' +180 (1 = hidden) itself: an empty day (our cursor stops there, our month
// pages reach a month without a PPV) kept the logo of the same cell in the month shown before (December week 1 showed
// October's HELL IN A CELL, user's test of 2026-12-14). After the game's drawing, an empty day's pictures (+0..+3 and
// the chosen day's picture, cell +12) are hidden; their own +180 is put back when the day has a show again.
std::map<u32, u32> g_cell_hidden;                           // element -> its +180 before we hid it
thread_local std::vector<std::pair<u32, u32>> t_empty_cells;  // {layout manager, cell entry} drawn empty
void HideEmptyCells(const PPCContext &in, u8 *base) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x200) & ~0xFu;
  for (const auto &[manager, cell] : t_empty_cells) {
    const u32 group = bd::mem::load<u32>(cell + 4), first = bd::mem::load<u32>(cell + 8);
    const u32 chosen = bd::mem::load<u32>(cell + 12);
    for (u32 n : {first, first + 1, first + 2, first + 3, chosen, chosen + 1, chosen + 2}) {
      const u32 element = Call(x, base, __imp__sub_824C5490, manager, group, n);
      if (!element)
        continue;
      g_cell_hidden.emplace(element, bd::mem::load<u32>(element + 180));
      bd::mem::store<u32>(element + 180, 1);
    }
  }
  t_empty_cells.clear();
}

extern "C" REX_FUNC(sub_8255BFD8) {
  const u32 screen = ctx.r3.u32, day = ctx.r4.u32, cell = ctx.r5.u32;
  if (Enabled() && cell) {
    PPCContext x = ctx;
    x.r1.u32 = (x.r1.u32 - 0x200) & ~0xFu;
    const u32 view = bd::mem::load<u32>(screen + 29708);
    const u32 show = view ? Call(x, base, sub_826CCCD8, view, day) : 0;
    const u32 record = show ? bd::mem::load<u32>(show) : 0;
    const u32 holder = bd::mem::load<u32>(0x8324DEF4);
    const u32 manager = holder ? bd::mem::load<u32>(holder + 96) : 0;
    if (manager) {
      const u32 group = bd::mem::load<u32>(cell + 4), first = bd::mem::load<u32>(cell + 8);
      const u32 chosen = bd::mem::load<u32>(cell + 12);
      // a cell's elements: +0 its picture (+1 / +2 its HD / SD variants, dummies everywhere), +3 a
      // second picture, +6 its frame, +7 the cursor's frame, and the cell entry's +12: the picture
      // of the day chosen (3 elements a day from 56). A dummy one takes a copy of the same element
      // of a real cell of the group (another cell: 8 elements a cell, or 3 for the chosen picture),
      // keeping its place (+4 x, +8 y), its name (+96) and its own picture object (+204: the cell's
      // object, screen + (cell + 2) * 336, which sub_8255BFD8 gives the show's logo).
      const auto convert = [&](u32 n) {
        const u32 element = Call(x, base, __imp__sub_824C5490, manager, group, n);
        if (!element || bd::mem::load<u32>(element) != kDummyElement)
          return;
        const u32 step = n == chosen ? 3 : 8, o = n == chosen ? 56 : n - first;
        u32 model = 0;
        for (u32 e = o; e < 224 && !model; e += step) {
          const u32 at = Call(x, base, __imp__sub_824C5490, manager, group, e);
          if (at && bd::mem::load<u32>(at) != kDummyElement)
            model = at;
        }
        if (!model)
          return;
        u8 keep[8 + 16];
        std::memcpy(keep, bd::mem::at<u8>(element + 4), 8);
        std::memcpy(keep + 8, bd::mem::at<u8>(element + 96), 16);
        const u32 picture = bd::mem::load<u32>(element + 204);
        auto &original = g_cell_original[element];  // the dummy, put back when its day is empty
        std::memcpy(original.data(), bd::mem::at<u8>(element), 240);
        std::memcpy(bd::mem::at<u8>(element), bd::mem::at<u8>(model), 240);
        std::memcpy(bd::mem::at<u8>(element + 4), keep, 8);
        std::memcpy(bd::mem::at<u8>(element + 96), keep + 8, 16);
        bd::mem::store<u32>(element + 204, picture);
      };
      const auto restore = [&](u32 n) {
        const u32 element = Call(x, base, __imp__sub_824C5490, manager, group, n);
        const auto it = element ? g_cell_original.find(element) : g_cell_original.end();
        if (it != g_cell_original.end() && bd::mem::load<u32>(element) != kDummyElement)
          std::memcpy(bd::mem::at<u8>(element), it->second.data(), 240);
      };
      // (an empty day's pictures hidden after the game's drawing, below: shown again when the day has a show)
      if (record) {
        for (u32 n : {first, first + 1, first + 2, first + 3, chosen, chosen + 1, chosen + 2}) {
          const u32 element = Call(x, base, __imp__sub_824C5490, manager, group, n);
          const auto it = element ? g_cell_hidden.find(element) : g_cell_hidden.end();
          if (it != g_cell_hidden.end()) {
            bd::mem::store<u32>(element + 180, it->second);
            g_cell_hidden.erase(it);
          }
        }
      } else {
        t_empty_cells.push_back({manager, cell});
      }
      // (a PPV on a Saturday: that cell has only dummies, as a weekly show moved there)
      const bool weekly = record && day % 7 != 6 && (bd::mem::load<u8>(record + 927) < 10 || day % 7 == 5);
      if (weekly) {
        for (u32 n : {first, first + 3, first + 6, first + 7, chosen})
          convert(n);
      } else if (!record) {
        // an empty day (the game never puts its cursor there): no picture (another day's logo
        // would stay), but the frames, so the cursor shows; its big picture hidden
        for (u32 n : {first, first + 3, chosen})
          restore(n);
        convert(first + 6);
        convert(first + 7);
        for (u32 n = chosen; n < chosen + 3; ++n)
          if (const u32 element = Call(x, base, __imp__sub_824C5490, manager, group, n))
            bd::mem::store<u32>(element + 180, 1);
      } else {  // a PPV (Sundays draw them their own way)
        for (u32 n : {first, first + 3, first + 6, first + 7, chosen})
          restore(n);
      }
    }
  }
  __imp__sub_8255BFD8(ctx, base);
}
REX_EXTERN(__imp__sub_8255C0D8);  // SCHEDULE: draw one cell
thread_local u32 t_cell_depth = 0;  // (sub_8255C408 calls sub_8255C0D8: the outer one hides)
extern "C" REX_FUNC(sub_8255C0D8) {
  const PPCContext in = ctx;
  if (!t_cell_depth++)
    t_empty_cells.clear();
  __imp__sub_8255C0D8(ctx, base);
  if (!--t_cell_depth) {
    if (Enabled())
      HideEmptyCells(in, base);
    t_empty_cells.clear();
  }
}
extern "C" REX_FUNC(sub_8255C408) {  // SCHEDULE: draw the 28 cells
  const PPCContext in = ctx;
  if (!t_cell_depth++)
    t_empty_cells.clear();
  __imp__sub_8255C408(ctx, base);
  if (!--t_cell_depth) {
    if (Enabled())
      HideEmptyCells(in, base);
    t_empty_cells.clear();
  }
}

// ---- choose the winner (as the latest WWE 2K games) --------------------------------------------
//
// MATCH CARDS (card C = Universe menu + 260, its screen S = C + 28, vtable 0x82023358): X (SIMULATE)
// is sub_82556500(S), which finds a match still to play and simulates the one under the cursor (C+552
// = the row, C+4100 + 4 * row = its match) with sub_82554048(C, 1): sub_826C9050(owner, match, mode
// r5 = 0, -1, -1). The simulation has a forced-result mode: r5 = 2, r6 = the winner's place, r7 = the
// loser's (-1: the first place of another team) -> sub_826C4358, which writes the result as the game's
// own (titles, momentum, news, our statistics). So X first asks "Choose the winner of this match":
// each team (its Superstars joined by " & ") or, in a Royal Rumble, each Superstar, then RANDOM (the
// game's own draw). The answer arms the forced result and calls the game's X.

constexpr u32 kCardScreenVtbl = 0x82023358;
REX_EXTERN(__imp__sub_82556500);  // MATCH CARDS: X (S)
REX_EXTERN(__imp__sub_826C9050);  // Universe: simulate a match (owner, match, mode, winner, loser)
REX_EXTERN(__imp__sub_826D0840);  // Universe view: the show of today

namespace {
struct ForcedWinner {
  u32 match = ~0u, place = ~0u;  // armed for this match: its winner's place
};
ForcedWinner g_forced;
std::vector<u32> g_winner_places;  // the box's lines: a place each (the last: RANDOM)

const char *ChooseWinnerText() {
  static const char *const kText[5] = {
      "SIMULATE\nChoose the winner of this match:", "SIMULER\nChoisissez le vainqueur du match :",
      "SIMULIEREN\nW\xC3\xA4hle den Sieger dieses Matches:",
      "SIMULAR\nElige al ganador del combate:", "SIMULA\nScegli il vincitore dell'incontro:"};
  return kText[CurrentLang()];
}
const char *RandomText() {
  static const char *const kText[5] = {"RANDOM", "AL\xC3\x89" "ATOIRE", "ZUFALL", "ALEATORIO",
                                       "CASUALE"};
  return kText[CurrentLang()];
}
}  // namespace

// ---- choose the title at stake (user's request, 2026-11-13) --------------------------------------
//
// LB on MATCH CARDS, on a match still to play: "Choose the title at stake", the show's titles (its
// record's +904 bytes; a PPV, whose record has none: every title a weekly show uses) that fit the
// match (a tag title: teams of two; another: one Superstar a side), then NO TITLE. The answer is the
// card entry's title flag and byte 1 (sub_826D4DD8 / +1, as the title defenses of ours), also put in
// the card screen's copy of it (C + 3248 + row * 104), so the header shows the title at once. The
// winner takes the title as in any title match, the champion in it or not.
REXCVAR_DEFINE_BOOL(wwe12_universe_choose_title, true, "WWE12",
                    "Universe: LB on MATCH CARDS chooses the title at stake in a match (or none).");
REX_EXTERN(__imp__sub_826D4DD8);  // card entry: title match on / off

namespace {
std::vector<u32> g_title_choices;  // the box's lines: a title each (the last: none)

const char *ChooseTitleText() {
  static const char *const kText[5] = {
      "TITLE AT STAKE\nChoose the title for this match:", "TITRE EN JEU\nChoisissez le titre mis en jeu :",
      "TITEL\nW\xC3\xA4hle den Titel dieses Matches:", "T\xC3\x8DTULO EN JUEGO\nElige el t\xC3\xADtulo del combate:",
      "TITOLO IN PALIO\nScegli il titolo dell'incontro:"};
  return kText[CurrentLang()];
}
const char *NoTitleText() {
  static const char *const kText[5] = {"NO TITLE", "AUCUN TITRE", "KEIN TITEL", "SIN T\xC3\x8DTULO",
                                       "NESSUN TITOLO"};
  return kText[CurrentLang()];
}

bool TitleBox(const PPCContext &in, u8 *base, u32 screen, bool contender);
constexpr u32 kMainEventHeader = 9;  // a card entry's +6 (kContenderHeader, 10: "#1 CONTENDER'S MATCH")
// LB on MATCH CARDS: MATCH OPTIONS, on a match still to play that is no Royal Rumble.
bool TitleButton(const PPCContext &in, u8 *base, u32 screen) {
  if (!(bd::mem::load<u32>(screen + 64) & kLB))
    return false;
  const u32 card = screen - 28, row = bd::mem::load<u32>(card + 552);
  if (row >= 8)
    return false;
  const u32 match = bd::mem::load<u32>(card + 4100 + 4 * row);
  const u32 entry = match < 8 ? MysteryEntry(in, base, match) : 0;
  if (!entry || bd::mem::load<u8>(entry + 3) != 1 || Call(in, base, __imp__sub_82A2FA18, bd::mem::load<u8>(entry)) == 1)
    return false;
  const bool title = REXCVAR_GET(wwe12_universe_choose_title);
  // (#1 CONTENDER on the main event too, user's go of 2026-12-15: its header 9 "MAIN EVENT" is a label only - no
  // Universe code tests it, the main event is the card's last match - so it becomes 10, and NONE gives the 9 back)
  const bool contender = true;
  const u32 now = bd::mem::load<u8>(entry + 6) == kContenderHeader && !Call(in, base, __imp__sub_826D4DC8, entry)
                      ? bd::mem::load<u8>(entry + 1) : 0xFF;
  bd::mem::store<u32>(screen + 64, 0);
  g_screen = screen;
  BD_INFO("[univers] match options: row {} = card match {}", row, match);
  enum Line { kTitleLine, kContenderLine, kMysteryLine, kBackLine };
  std::vector<std::string> lines;
  std::vector<Line> what;
  if (title)
    lines.push_back(MatchOptionsWord(1)), what.push_back(kTitleLine);
  if (contender)
    lines.push_back(std::string(MatchOptionsWord(3)) + ": " + (now < 23 ? TitleName(in, base, now) : MatchOptionsWord(4))),
        what.push_back(kContenderLine);
  lines.push_back(MatchOptionsWord(2)), what.push_back(kMysteryLine);
  lines.push_back(BackWord()), what.push_back(kBackLine);
  Choose(in, base, MatchOptionsWord(0), lines, [screen, card, row, match, what](const PPCContext &in, u8 *base, size_t k) {
    const Line line = k < what.size() ? what[k] : kBackLine;
    if (line == kTitleLine)
      TitleBox(in, base, screen, false);
    else if (line == kContenderLine)
      TitleBox(in, base, screen, true);
    else if (line == kMysteryLine)
      MatchMysteryOpen(in, base, match, card + 3248 + row * 104);
  });
  return true;
}

// MATCH OPTIONS > TITLE AT STAKE, or > #1 CONTENDER (2.0, a player's suggestion of 2026-12-14): the same titles
// (those of the show that fit the match: a tag title for teams of two), then NONE. A #1 contender's match is the
// game's own: card entry +6 = 10 (the header "#1 CONTENDER'S MATCH") and +1 the title, no title flag (+4 bit 0,
// sub_826D4DC8). After the match the game itself writes its winners (place +5 = a win) as the title's #1 contender
// (sub_826C8690 at 0x826C8A14: +6 == 10 -> sub_826CCB48(-, +1, the winner, n) = sub_826D5118(U + 0xC750, ...); a tag
// title: both winners, places 0 and 1), and our news "X is the new #1 contender" follows (ContenderWonNews). Any
// number of Superstars a side 1 (singles titles), or of teams of two (tag titles). NONE puts the header back to the
// match's number (+6 = match + 1, as EDIT > SAVE writes it, sub_826C63D8). A title at stake ends a #1 contender's
// match, and a #1 contender's match a title at stake.
// The header a #1 contender's match had before (this session), else: MAIN EVENT for the card's last match, else
// its number (as EDIT > SAVE writes it).
std::map<std::pair<u32, u32>, u8> g_header_before;  // {card list, match} -> header
u32 HeaderBack(u32 list, u32 match) {
  const auto it = g_header_before.find({list, match});
  if (it != g_header_before.end())
    return it->second;
  u32 last = 0;
  for (u32 m = 0; m < 8; ++m)
    if (bd::mem::load<u8>(list + m * 104 + 2))
      last = m;
  return match == last ? kMainEventHeader : match + 1;
}

bool TitleBox(const PPCContext &in, u8 *base, u32 screen, bool contender) {
  const u32 card = screen - 28;
  const u32 row = bd::mem::load<u32>(card + 552);
  if (row >= 8)
    return false;
  const u32 match = bd::mem::load<u32>(card + 4100 + 4 * row);
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800, out = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 show = Call(x, base, __imp__sub_826D0840, view);
  const u32 entry = Call(x, base, __imp__sub_826CCC38, view, show);
  const u32 list = entry ? bd::mem::load<u32>(entry + 4) : 0;
  const u32 record = list && match < 8 ? list + match * 104 : 0;
  std::vector<std::string> options;
  g_title_choices.clear();
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (record && u && bd::mem::load<u8>(record + 3) == 1 &&
      Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u8>(record)) != 1) {  // to play, no Royal Rumble
    const u32 places = std::min<u32>(Call(x, base, __imp__sub_826D4F90, record), 40);
    std::map<u32, u32> team_size;
    for (u32 p = 0; p < places; ++p)
      if (Call(x, base, __imp__sub_826D4958, record, out, p) && bd::mem::load<u16>(out) < 512)
        ++team_size[bd::mem::load<u8>(out + 3)];
    u32 smallest = 99, largest = 0;
    for (auto [team, n] : team_size)
      smallest = std::min(smallest, n), largest = std::max(largest, n);
    const bool singles = team_size.size() >= 2 && largest == 1;
    const bool tags = team_size.size() >= 2 && smallest == 2 && largest == 2;
    const bool show_has = show < 10 && [&] {
      for (u32 t = 0; t < 23; ++t)
        if (bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 904 + t))
          return true;
      return false;
    }();
    for (u32 t = 0; t < 23; ++t) {
      bool used = false;
      if (show_has)
        used = bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 904 + t) != 0;
      else
        for (u32 s = 0; s < 10 && !used; ++s)
          used = bd::mem::load<u8>(u + kShowRecords + s * kShowRecordSize + 904 + t) != 0;
      if (!used)
        continue;
      const bool tag = Call(x, base, __imp__sub_82A39CE8, t) != 0;
      if (tag ? !tags : !singles)
        continue;
      g_title_choices.push_back(t);
      options.push_back(TitleName(in, base, t));
    }
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (!record || bd::mem::load<u8>(record + 3) != 1)
    return false;
  options.push_back(contender ? MatchOptionsWord(4) : NoTitleText());
  g_title_choices.push_back(0xFF);
  g_screen = screen;
  BD_INFO("[univers] {}: show {} match {} ({} titles)", contender ? "contender match" : "choose title", show, match,
          options.size() - 1);
  Choose(in, base, contender ? MatchOptionsWord(5) : ChooseTitleText(), options,
         [card, row, show, match, contender](const PPCContext &in, u8 *base, size_t i) {
    const u32 title = i < g_title_choices.size() ? g_title_choices[i] : 0xFF;
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
    const u32 view = x.r1.u32 + 0x800;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 entry = Call(x, base, __imp__sub_826CCC38, view, show);
    const u32 list = entry ? bd::mem::load<u32>(entry + 4) : 0;
    if (list && match < 8 && contender && title < 23) {
      const u8 was = bd::mem::load<u8>(list + match * 104 + 6);
      if (was != kContenderHeader)
        g_header_before[{list, match}] = was;
    }
    if (list && match < 8 && contender) {
      // the card entry and the card screen's copy of it (its header at once)
      for (const u32 e : {list + match * 104, card + 3248 + row * 104}) {
        if (title < 23) {
          Call(x, base, __imp__sub_826D4DD8, e, 0);
          bd::mem::store<u8>(e + 1, u8(title));
          bd::mem::store<u8>(e + 6, u8(kContenderHeader));
        } else if (bd::mem::load<u8>(e + 6) == kContenderHeader) {
          bd::mem::store<u8>(e + 6, u8(HeaderBack(list, match)));
        }
      }
      Call(x, base, __imp__sub_826CE098, view);
      BD_INFO("[univers] contender match: show {} match {} -> title {}", show, match,
              int(title == 0xFF ? -1 : int(title)));
      return;
    }
    if (list && match < 8) {
      const u32 record = list + match * 104;
      // (a title at stake: no more a #1 contender's match)
      for (const u32 e : {record, card + 3248 + row * 104})
        if (title < 23 && bd::mem::load<u8>(e + 6) == kContenderHeader)
          bd::mem::store<u8>(e + 6, u8(HeaderBack(list, match)));
      Call(x, base, __imp__sub_826D4DD8, record, title < 23 ? 1 : 0);
      if (title < 23)
        bd::mem::store<u8>(record + 1, u8(title));
      const u32 copy = card + 3248 + row * 104;  // the card screen's copy (its header)
      Call(x, base, __imp__sub_826D4DD8, copy, title < 23 ? 1 : 0);
      if (title < 23)
        bd::mem::store<u8>(copy + 1, u8(title));
    }
    Call(x, base, __imp__sub_826CE098, view);
    BD_INFO("[univers] choose title: show {} match {} -> title {}", show, match, int(title == 0xFF ? -1 : int(title)));
  });
  return true;
}

// MATCH CARDS' bars 521 / 513: their last label gets "LB MATCH OPTIONS" (once; see kOptionsBarText)
void MatchOptionsBar() {
  static const u32 kSets[2] = {521, 513};
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  static bool s_dumped = false;  // (test: the sets MATCH CARDS may show, once a session)
  if (!s_dumped && records) {
    s_dumped = true;
    std::string found;
    for (u32 i = 0; i < count && i < 65536; ++i) {
      const u32 at = records + i * 20, set = bd::mem::load<u16>(at + 12);
      if (set == 6 || (set >= 510 && set <= 525))
        found += fmt::format(" | #{} set {}: {}/{} {}/{} {}/{}", i, set, bd::mem::load<u16>(at), bd::mem::load<u16>(at + 2),
                             bd::mem::load<u16>(at + 4), bd::mem::load<u16>(at + 6), bd::mem::load<u16>(at + 8),
                             bd::mem::load<u16>(at + 10));
    }
    BD_INFO("[univers] button bar: {} sets{}", count, found);
  }
  for (u32 i = 0; records && i < count && i < 65536; ++i) {
    const u32 at = records + i * 20, set = bd::mem::load<u16>(at + 12);
    for (u32 j = 0; j < 2; ++j) {
      if (set != kSets[j] || g_options_bar_game[j])
        continue;
      // (MATCH CARDS' sets are one text each, the whole bar with its icons - 521: 45415, 513: 45413, in the
      // record's first field, no label: user's log of 2026-12-14 - so that text is the one completed)
      const u32 first = bd::mem::load<u16>(at), second = bd::mem::load<u16>(at + 2);
      if (first == 0xFFFF || first == 0 || (second != 0xFFFF && second != 0))
        continue;
      g_options_bar_game[j] = first;
      bd::mem::store<u16>(at, u16(kOptionsBarText[j]));
      BD_INFO("[univers] button bar set {}: its text {} -> {} (+ LB MATCH OPTIONS)", set, first, kOptionsBarText[j]);
    }
  }
}
}  // namespace

bool CardButtons(const PPCContext &in, u8 *base, u32 screen) {
  if (Enabled() && bd::mem::try_load<u32>(screen) == kCardScreenVtbl && bd::mem::load<u32>(kInUniverseFlag) == 1)
    MatchOptionsBar();
  if (Enabled() && g_step == Step::kIdle && bd::mem::try_load<u32>(screen) == kCardScreenVtbl &&
      bd::mem::load<u32>(kInUniverseFlag) == 1) {
    if (TitleButton(in, base, screen))
      return true;
    if (bd::mem::load<u32>(screen - 28 + 4164) == 0) {  // (no box of the card's own on)
      const u32 pressed = bd::mem::load<u32>(screen + 64);
      if ((pressed & 12) && BigCardFlip(in, base, screen - 28)) {
        bd::mem::store<u32>(screen + 64, 0);
        return true;
      }
      if (pressed & 32)  // B
        BigCardLeft(in, base, screen - 28);
    }
  }
  if (!Enabled() || g_step != Step::kIdle || bd::mem::try_load<u32>(screen) != kCardScreenVtbl ||
      bd::mem::load<u32>(kInUniverseFlag) != 1 || !(bd::mem::load<u32>(screen + 64) & kX))
    return false;
  const u32 card = screen - 28;
  const u32 row = bd::mem::load<u32>(card + 552);
  const u32 match = bd::mem::load<u32>(card + 4100 + 4 * row);
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800, out = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 show = Call(x, base, __imp__sub_826D0840, view);
  const u32 entry = Call(x, base, __imp__sub_826CCC38, view, show);
  const u32 list = entry ? bd::mem::load<u32>(entry + 4) : 0;
  const u32 record = list && match < 8 ? list + match * 104 : 0;
  std::vector<std::string> options;
  g_winner_places.clear();
  if (record && bd::mem::load<u8>(record + 3) == 1) {  // still to play
    const bool rumble = Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u8>(record)) == 1;
    const u32 places = std::min<u32>(Call(x, base, __imp__sub_826D4F90, record), 40);
    std::vector<u32> teams;
    for (u32 p = 0; p < places; ++p) {
      if (!Call(x, base, __imp__sub_826D4958, record, out, p) || bd::mem::load<u16>(out) >= 512)
        continue;
      const u32 id = bd::mem::load<u16>(out), team = rumble ? p : bd::mem::load<u8>(out + 3);
      const auto it = std::find(teams.begin(), teams.end(), team);
      if (it == teams.end()) {
        teams.push_back(team);
        g_winner_places.push_back(p);
        options.push_back(NameOf(in, base, id));
      } else {
        options[it - teams.begin()] += " & " + NameOf(in, base, id);
      }
    }
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (options.size() < 2)
    return false;  // nothing to choose: the game's X
  options.push_back(RandomText());
  g_winner_places.push_back(~0u);
  bd::mem::store<u32>(screen + 64, 0);
  g_screen = screen;
  BD_INFO("[univers] choose winner: show {} match {} ({} sides)", show, match, options.size() - 1);
  Choose(in, base, ChooseWinnerText(), options,
         [screen, match](const PPCContext &in, u8 *base, size_t i) {
           g_forced = {match, i < g_winner_places.size() ? g_winner_places[i] : ~0u};
           BD_INFO("[univers] choose winner: match {} -> place {}", match, int(g_forced.place));
           Call(in, base, __imp__sub_82556500, screen);  // the game's X
           g_forced = {};
         });
  return true;
}

extern "C" REX_FUNC(sub_826C9050) {
  if (g_forced.match != ~0u && g_forced.place != ~0u && ctx.r4.u32 == g_forced.match &&
      ctx.r5.u32 == 0) {
    ctx.r5.u64 = 2;  // a forced result: the chosen winner, the loser from another team
    ctx.r6.u64 = g_forced.place;
    ctx.r7.s64 = -1;
    BD_INFO("[univers] choose winner: match {} simulated with place {} winning", ctx.r4.u32,
            g_forced.place);
  }
  __imp__sub_826C9050(ctx, base);
}

// Our two-column choice boxes (more than 3 lines): left / right move the cursor (box +56) to the
// same row of the other column. The box takes the up / down of the frame's layout screen, so its
// left / right are read there too (direction bits 4 left, 8 right, or the list masks by its +20).
void ChoiceColumns(u32 screen) {
  if (g_step != Step::kChoose || g_box_lines <= 3)
    return;
  const u32 pressed = bd::mem::load<u32>(screen + 64);
  const u32 box = bd::mem::load<u32>(kMessageBox);
  if (!pressed || !box)
    return;
  if (REXCVAR_GET(wwe12_universe_probe))
    BD_INFO("[univers] choice box: screen {:08X} buttons 0x{:X}, cursor {}", screen, pressed,
            bd::mem::load<u32>(box + 56));
  const u32 lines = std::min(g_box_lines, kMaxLines), left = (lines + 1) / 2;
  const u32 cursor = bd::mem::load<u32>(box + 56);
  u32 next = cursor;
  if ((pressed & 8) && cursor < left && cursor + left < lines)
    next = cursor + left;
  else if ((pressed & 8) && cursor < left)
    next = lines - 1;
  else if ((pressed & 4) && cursor >= left)
    next = cursor - left;
  if (next != cursor) {
    bd::mem::store<u32>(box + 56, next);
    bd::mem::store<u32>(screen + 64, pressed & ~12u);
  }
}

// Dev (wwe12_universe_probe): what the card screens do after a played match (auto-advance study):
// sub_82547EE0(screen) runs every frame; logged when its state (+32), the menu manager's id
// (G+372, G = *0x8317C594) or the card context's words (U = *0x83231548: +16, +20 play in order,
// +32 match, +5032, +5036, +5068 next match) change.
REX_EXTERN(__imp__sub_82547EE0);
extern "C" REX_FUNC(sub_82547EE0) {
  const u32 screen = ctx.r3.u32;
  const auto snap = [&]() {
    const u32 g = bd::mem::load<u32>(0x8317C594), u = bd::mem::load<u32>(0x83231548);
    return fmt::format("state {} G+372 {} U+16 {} U+20 {} U+32 {} U+5032 {} U+5036 {} U+5068 {}",
                       bd::mem::load<u32>(screen + 32), g ? bd::mem::load<u32>(g + 372) : 0,
                       u ? bd::mem::load<u32>(u + 16) : 0, u ? bd::mem::load<u32>(u + 20) : 0,
                       u ? bd::mem::load<u8>(u + 32) : 0, u ? bd::mem::load<u32>(u + 5032) : 0,
                       u ? bd::mem::load<u32>(u + 5036) : 0, u ? bd::mem::load<u32>(u + 5068) : 0);
  };
  const bool probe = REXCVAR_GET(wwe12_universe_probe);
  const std::string before = probe ? snap() : std::string();
  __imp__sub_82547EE0(ctx, base);
  if (probe) {
    static std::string s_last;
    const std::string after = snap();
    if (after != s_last || after != before) {
      BD_INFO("[univers] cards: {} -> {}", before, after);
      s_last = after;
    }
  }
}

// Dev (wwe12_universe_probe): the post-match flow (auto-advance study). sub_823F2E60(this) prepares
// the next Universe match (sub_826C8638, then sub_826C8520's story cues): who calls it, and the
// after-match handler sub_823DDBB0.
REX_EXTERN(__imp__sub_823F2E60);
extern "C" REX_FUNC(sub_823F2E60) {
  if (REXCVAR_GET(wwe12_universe_probe)) {
    BD_INFO("[univers] flow: next match prepared by object {:08X} (vtable {:08X})", ctx.r3.u32,
            bd::mem::try_load<u32>(ctx.r3.u32));
    LogChain("flow: next match", ctx);
  }
  __imp__sub_823F2E60(ctx, base);
}

REX_EXTERN(__imp__sub_823DDBB0);
extern "C" REX_FUNC(sub_823DDBB0) {
  if (REXCVAR_GET(wwe12_universe_probe)) {
    BD_INFO("[univers] flow: after the match, object {:08X} (vtable {:08X})", ctx.r3.u32,
            bd::mem::try_load<u32>(ctx.r3.u32));
    LogChain("flow: after match", ctx);
  }
  __imp__sub_823DDBB0(ctx, base);
  if (REXCVAR_GET(wwe12_universe_probe))
    BD_INFO("[univers] flow: after the match returned {}", ctx.r3.u32);
}

// The Universe's steps, always logged (wwe12_universe_flow_log; log lines only, nothing changed):
// a Universe match that never reaches its result (Steam Deck player, 1.1.0: the match "ends" but no
// victory, no result line) then shows the last step reached. Each step made by the factory
// (sub_823DCC38 id), each change of a mode owner's state (sub_823894C0, owner+32), and a state
// that has not changed for 60 s (once per state: a match itself lasts minutes, so this alone is
// not a fault; the last lines before a stuck screen are what matters).
REXCVAR_DEFINE_BOOL(wwe12_universe_flow_log, true, "WWE12",
                    "Universe: log its steps (state factory ids, state changes, a step unchanged for 60 s).");
namespace {
struct FlowOwner {
  u32 state = 0;
  int64_t since = 0;
  bool told = false;
};
std::mutex g_flow_lock;                  // (no guest call made while held)
std::map<u32, FlowOwner> g_flow_owners;
std::map<u32, u32> g_flow_ids;           // state vtable -> factory id
int64_t FlowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
bool FlowLog() { return REXCVAR_GET(wwe12_universe_flow_log) && bd::mem::load<u32>(kInUniverseFlag) == 1; }
std::string FlowId(u32 vt) {
  const auto it = g_flow_ids.find(vt);
  return it == g_flow_ids.end() ? std::string("?") : std::to_string(it->second);
}
void FlowTick(u32 owner, u32 state) {
  std::lock_guard<std::mutex> lock(g_flow_lock);
  FlowOwner &o = g_flow_owners[owner];
  const int64_t now = FlowMs();
  if (state != o.state) {
    const u32 old_vt = o.state ? bd::mem::try_load<u32>(o.state) : 0;
    const u32 new_vt = state ? bd::mem::try_load<u32>(state) : 0;
    if (o.since)
      BD_INFO("[univers] flow: owner {:08X} step {} (vt {:08X}) -> {} (vt {:08X}) after {} s", owner,
              FlowId(old_vt), old_vt, FlowId(new_vt), new_vt, (now - o.since) / 1000);
    o.state = state;
    o.since = now;
    o.told = false;
  } else if (!o.told && o.since && now - o.since >= 60000) {
    o.told = true;
    const u32 vt = state ? bd::mem::try_load<u32>(state) : 0;
    BD_INFO("[univers] flow: owner {:08X} still in step {} (vt {:08X}, its +4 = {}) for 60 s", owner, FlowId(vt),
            vt, state ? bd::mem::try_load<u32>(state + 4) : 0);
  }
}
}  // namespace

// Dev (wwe12_universe_probe): the mode's state machine (sub_823894C0(owner)): owner+32 = the current
// state object; when it ends (its +4 = 5) the owner's vtable +56 makes the next one. Logged when it
// changes: the owner, its vtable, the maker, the old and new states' vtables.
REX_EXTERN(__imp__sub_823894C0);
extern "C" REX_FUNC(sub_823894C0) {
  const u32 owner = ctx.r3.u32;
  const u32 before = bd::mem::load<u32>(owner + 32);
  const u32 before_vt = before ? bd::mem::try_load<u32>(before) : 0;
  __imp__sub_823894C0(ctx, base);
  if (FlowLog())
    FlowTick(owner, bd::mem::load<u32>(owner + 32));
  if (!REXCVAR_GET(wwe12_universe_probe))
    return;
  const u32 after = bd::mem::load<u32>(owner + 32);
  if (after != before) {
    const u32 vt = bd::mem::try_load<u32>(owner);
    BD_INFO("[univers] flow: owner {:08X} (vtable {:08X}, maker {:08X}) state {:08X} (vt {:08X}) -> "
            "{:08X} (vt {:08X})",
            owner, vt, vt ? bd::mem::try_load<u32>(vt + 56) : 0, before, before_vt, after,
            after ? bd::mem::try_load<u32>(after) : 0);
  }
}

// Dev (wwe12_universe_probe): the state factory sub_823DCC38(-, id 1..34) (the next step of a
// mode: id 2x = match steps...), logged with its caller, to see what follows a Universe match.
REX_EXTERN(__imp__sub_823DCC38);
extern "C" REX_FUNC(sub_823DCC38) {
  const u32 id = ctx.r4.u32;
  if (REXCVAR_GET(wwe12_universe_probe))
    LogChain(fmt::format("flow: state factory id {}", id).c_str(), ctx);
  __imp__sub_823DCC38(ctx, base);
  if (FlowLog()) {
    const u32 vt = ctx.r3.u32 ? bd::mem::try_load<u32>(ctx.r3.u32) : 0;
    if (vt) {
      std::lock_guard<std::mutex> lock(g_flow_lock);
      g_flow_ids[vt] = id;
    }
    BD_INFO("[univers] flow: step id {} made (vt {:08X})", id, vt);
  }
  if (REXCVAR_GET(wwe12_universe_probe))
    BD_INFO("[univers] flow: state factory id {} made {:08X} (vt {:08X})", id, ctx.r3.u32,
            ctx.r3.u32 ? bd::mem::try_load<u32>(ctx.r3.u32) : 0);
}

namespace {
// A button in a button bar set (the help data's 20-byte records: 3 {button, label} pairs, the set at
// +12), in its first free pair; once (it stays in the data).
void AddPrompt(u32 set, u32 button, u32 label) {
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  for (u32 i = 0; records && i < count && i < 4096; ++i) {
    const u32 at = records + i * 20;
    if (bd::mem::load<u16>(at + 12) != set)
      continue;
    for (u32 k = 0; k < 3; ++k)
      if (bd::mem::load<u16>(at + k * 4) == button)
        return;
    for (u32 k = 0; k < 3; ++k)
      if (bd::mem::load<u16>(at + k * 4) == 0xFFFF) {
        bd::mem::store<u16>(at + k * 4, u16(button));
        bd::mem::store<u16>(at + k * 4 + 2, u16(label));
        BD_INFO("[univers] button bar set {}: button {} added (place {})", set, button, k);
        return;
      }
    return;
  }
}

constexpr u32 kButtonY = 45002;  // the button bar's Y icon (A 45000, B 45001, X 45003)

// A set's pair k label changed from one text to another (once).
void SetPromptLabel(u32 set, u32 k, u32 from, u32 to) {
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  for (u32 i = 0; records && i < count && i < 4096; ++i) {
    const u32 at = records + i * 20;
    if (bd::mem::load<u16>(at + 12) == set && bd::mem::load<u16>(at + k * 4 + 2) == from) {
      bd::mem::store<u16>(at + k * 4 + 2, u16(to));
      BD_INFO("[univers] button bar set {}: label {} -> {}", set, from, to);
    }
  }
}

bool ScheduleButtons(const PPCContext &in, u8 *base, u32 screen) {
  if (Enabled() && bd::mem::try_load<u32>(screen) == kScheduleVtbl) {
    g_universe_menu_for_bar = g_universe_menu;
    AddPrompt(522, kButtonY, kDayText);  // B BACK, X EDIT: a free pair
    SetPromptLabel(518, 2, kGameEditText, kEditPlusDayText);  // A SELECT, B BACK, X EDIT: full
    SetPromptLabel(6, 0, kGameBackText, kBackPlusDayText);    // B BACK (other screens too)
  }
  if (!Enabled() || g_step != Step::kIdle || bd::mem::try_load<u32>(screen) != kScheduleVtbl ||
      bd::mem::load<u32>(kInUniverseFlag) != 1 || !(bd::mem::load<u32>(screen + 64) & kY))
    return false;
  bd::mem::store<u32>(screen + 64, 0);
  BD_INFO("[univers] schedule: Y on day {}", bd::mem::load<u32>(screen + 284));
  ScheduleCell(in, base, screen);
  return true;
}
}  // namespace

// SCHEDULE's cursor (sub_8255C770, its arrows) only stops on a day with a show: it asks
// sub_826CE6C0(view, day) and goes on while 255. From there, an empty day answers 254, so the cursor
// stops on every day (Y on it puts a show or a PPV there). Its month pages (sub_8255B198 next, sub_8255B278 previous,
// 0x8255B198 .. 0x8255B3C0) from a Sunday step a week at a time to the next Sunday with a PPV in another month: a month
// left without a PPV (EDIT CALENDAR's MOVE / REMOVE; the game's calendar has one every month) was jumped over (October
// to December after Survivor Series moved, 2026-12-14). From there too, an empty day answers 254.
REX_EXTERN(__imp__sub_826CE6C0);
extern "C" REX_FUNC(sub_826CE6C0) {
  const u32 lr = u32(ctx.lr);
  __imp__sub_826CE6C0(ctx, base);
  if (Enabled() && ctx.r3.u32 == 255 &&
      ((lr >= 0x8255C770 && lr < 0x8255CB08) || (lr >= 0x8255B198 && lr < 0x8255B3C0)))
    ctx.r3.u64 = 254;
}

// ---- SHOW EDIT: Y MATCHES -------------------------------------------------------------------------
//
// WWE '12's SHOW EDIT (X EDIT on SCHEDULE: owner O of 1332 bytes made by sub_82589958, its screen
// O+28, vtable 0x82027188; O+320 its copy of the show's record: +832 the name, +927 the show) is
// full: a MATCHES row would mean moving its UNIVERSE DRAFT, SAVE and DEFAULT rows. So Y opens the
// number of matches of that kind of show (as Y EDIT DAY > MATCHES), told in its button bar.

constexpr u32 kShowEditVtbl = 0x82027188;
REX_EXTERN(__imp__sub_82589958);  // SHOW EDIT: made
u32 g_show_edit_owner = 0;  // SHOW EDIT's owner O (its record copy at O + 320)
extern "C" REX_FUNC(sub_82589958) {
  g_show_edit_open = true;
  g_show_edit_owner = ctx.r3.u32;
  if (Enabled())
    SetPromptLabel(4, 1, kGameCancelText, kCancelPlusMatchesText);  // before its bar is made
  if (Enabled())
    TitleSetupShowEdit(ctx, base, false);
  __imp__sub_82589958(ctx, base);
}

// ---- a show of its own brand in SHOW EDIT: titles left empty, its base not shown (2026-12-23) ------------------------
//
// CHAMPIONSHIPS (owner P of 372 bytes made by sub_82588270, its screen P+28, vtable 0x82027088): +308 0 the four kinds,
// 1 the grid of belts; +28 0 the list, 1 ACCEPT; +44 the line; +264 its view, +268 the show's record holder, +276 + 4k
// the four titles. 23 = none is the game's own value (sub_82587B30 starts with it, sub_826CC180 answers it for a kind
// without a title) and ACCEPT (sub_825883E0) writes no byte for it; the screen only had no way to choose it: X does.
// Only for these shows: the bookers of RAW and SmackDown count on their four titles.
constexpr u32 kTitlesPageVtbl = 0x82027088;
constexpr u32 kNoTitle = 23, kDefaultBarSet = 505;  // (505: A SELECT, B BACK, X DEFAULT: its third label lent)
extern "C" REX_FUNC(sub_82586AA0);
REX_EXTERN(__imp__sub_82586AA0);  // CHAMPIONSHIPS' view: the title pointed at (view, title)
namespace {
ULONGLONG g_titles_page_tick = 0;

u32 HelpSetRecord(u32 set) {
  const u32 help = bd::mem::load<u32>(kHelpData);
  const u32 records = help ? bd::mem::load<u32>(help + 48) : 0;
  const u32 count = help ? bd::mem::load<u32>(help + 52) : 0;
  for (u32 i = 0; records && i < count && i < 4096; ++i)
    if (bd::mem::load<u16>(records + i * 20 + 12) == set)
      return records + i * 20;
  return 0;
}

void NoTitleBar(const PPCContext &in, u8 *base, bool on) {
  if (on == (g_no_title_label >= 0))
    return;
  const u32 at = HelpSetRecord(kDefaultBarSet);
  if (!at || (on && bd::mem::load<u16>(at + 8) != kButtonX))
    return;
  if (on) {
    g_no_title_label = bd::mem::load<u16>(at + 10);
    bd::mem::store<u16>(at + 10, u16(kNoTitleText));
  } else {
    bd::mem::store<u16>(at + 10, u16(g_no_title_label));
    g_no_title_label = -1;
  }
  Call(in, base, __imp__sub_828942C0, on ? kDefaultBarSet : 4);
}

// The page's X (true: taken).
bool TitlesPageButtons(const PPCContext &in, u8 *base, u32 screen) {
  const u32 vtbl = bd::mem::try_load<u32>(screen);
  if (vtbl != kTitlesPageVtbl) {
    if (vtbl == kShowEditVtbl && GetTickCount64() - g_titles_page_tick > 200)  // (the page is closed)
      NoTitleBar(in, base, false);
    return false;
  }
  g_titles_page_tick = GetTickCount64();
  const u32 holder = bd::mem::load<u32>(screen + 268), record = holder ? bd::mem::load<u32>(holder) : 0;
  const bool kinds = bd::mem::load<u32>(screen + 308) == 0 && OwnBrandOf(record) != kNoBrand;
  NoTitleBar(in, base, kinds);
  const u32 k = bd::mem::load<u32>(screen + 44);
  if (!kinds || g_step != Step::kIdle || !(bd::mem::load<u32>(screen + 64) & kX) ||
      bd::mem::load<u32>(screen + 28) != 0 || k >= 4)
    return false;
  bd::mem::store<u32>(screen + 64, 0);
  const u32 view = bd::mem::load<u32>(screen + 264), title = bd::mem::load<u32>(screen + 276 + k * 4);
  if (!view || title == kNoTitle)
    return true;
  bd::mem::store<u32>(screen + 276 + k * 4, kNoTitle);
  bd::mem::store<u32>(view + 9472 + k * 4, kNoTitle);
  bd::mem::store<u32>(view + 9508, 1);  // (the four pictures drawn again)
  Call(in, base, sub_82586AA0, view, kNoTitle);
  BD_INFO("[univers] third brand: show {}, title kind {}: {} -> none (written by ACCEPT, kept by SAVE)",
          bd::mem::load<u8>(record + 927), k + 1, title);
  return true;
}
}  // namespace

// The view leaves the last title's name (element 528) when there is no title: emptied, as it empties the holder's.
extern "C" REX_FUNC(sub_82586AA0) {
  const u32 view = ctx.r3.u32, title = ctx.r4.u32;
  __imp__sub_82586AA0(ctx, base);
  if (!Enabled() || title != kNoTitle)
    return;
  const u32 layout = bd::mem::load<u32>(view + 9464);
  if (const u32 name = layout ? Call(ctx, base, __imp__sub_824C5458, layout, 528) : 0) {
    bd::mem::store<u32>(name + 200, 0x82001AF0);  // the game's empty text
    bd::mem::store<u32>(name + 228, bd::mem::load<u32>(name + 228) & ~0x10u);
  }
}

// ROSTERS showed RAW too: the created show's record keeps its base's flag (+929 RAW, +930 SmackDown) for its booker
// (CreatedBase), though only its brand's members wrestle there. SHOW EDIT's view (sub_82588EA0: view, record, which
// it only reads) is drawn without it; the record is as before right after.
REX_EXTERN(__imp__sub_82588EA0);
extern "C" REX_FUNC(sub_82588EA0) {
  const u32 record = ctx.r4.u32;
  if (!Enabled() || !record || OwnBrandOf(record) == kNoBrand) {
    __imp__sub_82588EA0(ctx, base);
    return;
  }
  const u8 raw = bd::mem::load<u8>(record + 929), smackdown = bd::mem::load<u8>(record + 930);
  bd::mem::store<u8>(record + 929, 0);
  bd::mem::store<u8>(record + 930, 0);
  __imp__sub_82588EA0(ctx, base);
  bd::mem::store<u8>(record + 929, raw);
  bd::mem::store<u8>(record + 930, smackdown);
}

// The booker of such a show (its base's) reads the show's four titles once (sub_826F15E8, 0x826F163C): the kinds left
// empty answer its base's title there, so it books as it did; RecastBrandNight then takes the titles off the card.
extern "C" REX_FUNC(sub_826CC180) {
  const u32 lr = u32(ctx.lr), holder = ctx.r3.u32, out = ctx.r4.u32;
  __imp__sub_826CC180(ctx, base);
  if (lr != 0x826F163C || !Enabled() || !holder || !out)
    return;
  const u32 record = bd::mem::load<u32>(holder);
  if (!record || OwnBrandOf(record) == kNoBrand)
    return;
  const u32 k = bd::mem::load<u8>(record + 927);
  const u32 u = Call(ctx, base, __imp__sub_82683A30, 0);
  if (!CreatedShow(u, k))
    return;
  const u32 titles = u + kShowRecords + CreatedBase(u, k) * kShowRecordSize + 904;
  for (u32 kind = 0; kind < 4; ++kind) {
    if (bd::mem::load<u32>(out + kind * 4) != kNoTitle)
      continue;
    for (u32 t = 0; t < kNoTitle; ++t)
      if (bd::mem::load<u8>(titles + t) == kind + 1) {
        bd::mem::store<u32>(out + kind * 4, t);
        break;
      }
  }
}

REX_EXTERN(__imp__sub_82584E98);  // SHOW EDIT's screen: destroyed
extern "C" REX_FUNC(sub_82584E98) {
  g_show_edit_open = false;
  if (g_no_title_label >= 0) {  // (closed with the page's bar still lent)
    if (const u32 at = HelpSetRecord(kDefaultBarSet))
      bd::mem::store<u16>(at + 10, u16(g_no_title_label));
    g_no_title_label = -1;
  }
  __imp__sub_82584E98(ctx, base);
}

// ---- Added arenas (Mod Maker, wwe12_arena_pages.cpp) as a show's arena ------------------------
//
// A show's record keeps its stage as a u16 at +898 (sub_826CBFB8 reads it, sub_826CBFD0 writes it), checked < 300 by
// sub_826CD8D0; a Universe match turns it into the match's stage in sub_826BBE30 (the view's current show,
// sub_826CCD90, in r31; its stage only if SHOW EDIT saved it, +928 bit 0x40, else 1) -> sub_828AC150(setup, stage,
// 1), which keeps its old stage for one that isn't in the game's list of places (sub_828A98A8). So an added arena's
// made-up stage number (150 + n) can't go into the record: the record keeps its BASE's number (sub_825A56C8 gives it
// back, wwe12_arena_pages.cpp), and universe_arenas.txt, next to the save, says which added arena plays there
// ("show <the record's +927> <mod id>"). Before each Universe match the show's arena is put in its base's file (or the
// game's arena back). A mod removed, or the show's stage changed since: the game's arena plays. SHOW EDIT's ARENA
// row (sub_82583FE8: sub_825A56C8 then sub_826CBFD0 at 0x82584054) shows the added arenas' pages; the choice is
// kept on SHOW EDIT's SAVE (sub_826CBE70 at 0x825893C4 sets the record's bit 0x40), forgotten on CANCEL. The arena
// row's photo stays the base's (sub_82586428 has 21 fixed photos).

REXCVAR_DEFINE_BOOL(wwe12_universe_added_arenas, true, "WWE12",
                    "Universe: SHOW EDIT > ARENA offers the Mod Maker's added arenas (false = 1.0: the game's only).");

// wwe12_arena_pages.cpp
int Wwe12ArenaChosen();                                  // the added arena chosen last (-1: one of the game's)
std::string Wwe12ArenaId(int n);                         // an added arena's mod id ("" if none)
int Wwe12ArenaFind(const std::string &id, uint32_t &base);  // an added arena by mod id (-1: not installed)
int Wwe12ArenaTransition();                              // the stage whose transition it answers with its own (200: a neutral one)
int Wwe12ArenaVsScreen(const std::string &id);           // the VS screen number it answers with its own (-1: none)
void Wwe12ArenaPlay(int n, uint32_t stage);              // put added arena n (or the game's, n < 0) on its stage

// Asked by wwe12_arena_pages.cpp: whether the arena select shows the added arenas' pages in the Universe.
bool Wwe12UniverseArenaPages() { return REXCVAR_GET(wwe12_universe_added_arenas) && g_show_edit_open; }

REX_EXTERN(__imp__sub_826CBFD0);  // a show record holder: set its stage (holder, stage)
REX_EXTERN(__imp__sub_826CBE70);  // a show record holder: "set by SHOW EDIT" (+928 bit 0x40)
REX_EXTERN(__imp__sub_828AC150);  // match setup: set the stage (setup, stage, 1)

namespace {

std::mutex g_arenas_lock;
std::map<u32, std::string> g_show_arenas;  // show (+927) -> added arena's mod id
bool g_show_arenas_loaded = false;
int g_edit_arena = -2;  // SHOW EDIT's ARENA choice not saved yet: added arena index, -1 the game's, -2 none

std::filesystem::path ArenasFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "universe_arenas.txt";
}

void LoadShowArenas() {  // (g_arenas_lock held)
  if (g_show_arenas_loaded)
    return;
  g_show_arenas_loaded = true;
  std::ifstream f(ArenasFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 show = 0;
    char id[256] = {};
    if (std::sscanf(line.c_str(), "show %u %255s", &show, id) == 2)
      g_show_arenas[show] = id;
  }
}

void SaveShowArenas() {  // (g_arenas_lock held)
  const std::filesystem::path file = ArenasFile();
  if (file.empty())
    return;
  std::ofstream f(file);
  for (const auto &[show, id] : g_show_arenas)
    f << "show " << show << ' ' << id << '\n';
}

}  // namespace

// SHOW EDIT's ARENA row: the arena chosen (its base's stage number for an added one).
extern "C" REX_FUNC(sub_826CBFD0) {
  if (ctx.lr == 0x82584054 && REXCVAR_GET(wwe12_universe_added_arenas))
    g_edit_arena = Wwe12ArenaChosen();
  __imp__sub_826CBFD0(ctx, base);
}

// SHOW EDIT's SAVE: the show's added arena kept (or forgotten for one of the game's).
extern "C" REX_FUNC(sub_826CBE70) {
  const u32 record = ctx.r3.u32 ? bd::mem::load<u32>(ctx.r3.u32) : 0;
  if (ctx.lr == 0x825893C4 && record && g_edit_arena != -2) {
    const u32 show = bd::mem::load<u8>(record + 927);
    const std::string id = g_edit_arena >= 0 ? Wwe12ArenaId(g_edit_arena) : std::string();
    std::lock_guard<std::mutex> lock(g_arenas_lock);
    LoadShowArenas();
    const auto it = g_show_arenas.find(show);
    const std::string before = it == g_show_arenas.end() ? std::string() : it->second;
    if (before != id) {
      if (id.empty())
        g_show_arenas.erase(show);
      else
        g_show_arenas[show] = id;
      SaveShowArenas();
      BD_INFO("[univers] show {} arena: {} (stage {})", show, id.empty() ? "the game's" : id,
              bd::mem::load<u16>(record + 898));
    }
  }
  if (ctx.lr == 0x825893C4) {
    g_edit_arena = -2;
    if (Enabled())
      TitleSetupShowEdit(ctx, base, true);
  }
  __imp__sub_826CBE70(ctx, base);
}

// A Universe match's stage (sub_826BBE30: the show's record holder in r31): the show's added arena put on its base's stage,
// or the game's arena (an added one chosen before, in an exhibition or another show, no longer plays there).
u32 g_universe_stage = 1;  // the stage of the Universe match being set up (the scene experiment's aux)
// 2.0 regeneration: sub_826BBE30's r31 is what sub_826CCD90 gave back at 0x826BBE58 (r31 = r3 just after). With
// non_volatile_as_local r31 is a local of that function, no longer in ctx: recorded here instead.
thread_local u32 t_show_holder = 0;
REX_EXTERN(__imp__sub_826CCD90);
extern "C" REX_FUNC(sub_826CCD90) {
  const u32 from = u32(ctx.lr);
  __imp__sub_826CCD90(ctx, base);
  if (from == 0x826BBE58)
    t_show_holder = ctx.r3.u32;
}
// (the show of the match set last and the added arena it plays in, "" if none: ECW's VS screen and intro, below)
u32 g_match_show = 0xFF;
std::string g_match_arena;
void Wwe12RumbleArenaCommit(PPCContext &ctx, uint8_t *base);  // wwe12_rumble_arena.cpp
void Wwe12StoryArenaStage(const PPCContext &ctx);  // wwe12_story_arenas.cpp (a probe, off)
extern "C" REX_FUNC(sub_828AC150) {
  Wwe12StoryArenaStage(ctx);
  if (ctx.lr == 0x826BBE88 && REXCVAR_GET(wwe12_universe_added_arenas)) {
    // (the holder from sub_826CCD90, whose +0 is the record, as sub_826CBE50 / sub_826CBFB8 read it)
    const u32 stage = ctx.r4.u32, holder = t_show_holder;
    static std::atomic<bool> s_seen{false};
    Wwe12RegenCheck(s_seen, "show holder (sub_826BBE30 r31)", holder, ctx.r31.u32);
    const u32 record = holder ? bd::mem::try_load<u32>(holder) : 0;
    int n = -1;
    std::string id;
    g_match_show = 0xFF;
    if (record) {
      const u32 show = bd::mem::load<u8>(record + 927);
      g_match_show = show;
      BD_INFO("[univers] match of show {} ({}) on stage {}", show,
              std::string(reinterpret_cast<const char *>(base + record + 832),
                          strnlen(reinterpret_cast<const char *>(base + record + 832), 31)), stage);
      std::lock_guard<std::mutex> lock(g_arenas_lock);
      LoadShowArenas();
      const auto it = g_show_arenas.find(show);
      if (it != g_show_arenas.end()) {
        id = it->second;
        u32 on = 0;
        n = Wwe12ArenaFind(id, on);
        if (n >= 0 && on != stage)
          n = -1;  // (the show's stage changed since, DEFAULT or RESET UNIVERSE)
        BD_INFO("[univers] show {} on stage {}: {} {}", show, stage, id,
                n >= 0 ? "plays" : "not installed or another stage: the game's arena");
      }
    }
    Wwe12ArenaPlay(n, stage);
    g_match_arena = n >= 0 ? id : std::string();
    g_universe_stage = stage;  // (the scene experiment's aux)
  }
  Wwe12RumbleArenaCommit(ctx, base);  // (the game's, with the Royal Rumble's pick let through: wwe12_rumble_arena.cpp)
}

// SHOW EDIT's ARENA picture (sub_82586428(out, element, stage): a table of 21 {stage, "Uni_arena_*"}, else
// Uni_arena_CAR for stages 200-249, else none, set by sub_824CC810(out, element +44, name)): an added arena shows
// its own photo, made by the Mod Maker from its banner (Wwe12ArenaPictureName, wwe12_superstar_mods.cpp: the guest
// address of "Uni_arena_Mnn", 0 if none). Which one: the arena just chosen on the ARENA row, or the show's saved one
// when the stage drawn is its base's.
uint32_t Wwe12ArenaPictureName(const std::string &id);  // wwe12_superstar_mods.cpp
REX_EXTERN(__imp__sub_82586428);  // SHOW EDIT: the ARENA picture (out, element, stage)
REX_EXTERN(__imp__sub_824CC810);  // a layout element: its texture by name (out, texture list, name)
extern "C" REX_FUNC(sub_82586428) {
  const u32 out = ctx.r3.u32, element = ctx.r4.u32, stage = ctx.r5.u32;
  const u32 list = element ? bd::mem::load<u32>(element + 44) : 0;
  if (list && g_show_edit_open && g_show_edit_owner && REXCVAR_GET(wwe12_universe_added_arenas)) {
    std::string id;
    if (g_edit_arena >= 0) {
      id = Wwe12ArenaId(g_edit_arena);
    } else if (g_edit_arena == -2) {
      const u32 show = bd::mem::load<u8>(g_show_edit_owner + 320 + 927);
      std::lock_guard<std::mutex> lock(g_arenas_lock);
      LoadShowArenas();
      const auto it = g_show_arenas.find(show);
      if (it != g_show_arenas.end())
        id = it->second;
    }
    u32 on = 0;
    const u32 name = !id.empty() && Wwe12ArenaFind(id, on) >= 0 && on == stage ? Wwe12ArenaPictureName(id) : 0;
    if (name) {
      static std::string s_logged;
      if (s_logged != id) {
        s_logged = id;
        BD_INFO("[univers] SHOW EDIT: arena {} shows its own picture {}", id,
                bd::mem::try_at<const char>(name) ? bd::mem::try_at<const char>(name) : "?");
      }
      Call(ctx, base, __imp__sub_824CC810, out, list, name);
      ctx.r3.u64 = out;
      return;
    }
  }
  __imp__sub_82586428(ctx, base);
}

// ---- show mods (2.0): the Mod Maker's Show page -------------------------------------------------------------------
//
// mods\.svrmods\Shows\<id>\manifest.txt: type=show, name= (31 letters at most, no accent), base=raw|smackdown|
// superstars, arena=<a stage of the game's list of places> or arena_mod=<an added arena's id>, day=monday..saturday;
// show\logo.dds and show\banner.dds. CREATE A SHOW lists them first; the show made is then an ordinary created show, in
// the save, with its base's logo and match-up numbers. Its mod is kept in universe_show_mods.txt, next to the save ("show
// <the record's +927> <mod id> <+896> <+897>"): as long as the record keeps those two numbers, the menus draw the mod's
// own pictures instead; another logo or match-up screen chosen in SHOW EDIT wins, a removed mod gives its base's back.
// The pictures are added to the menus' layouts under names of their own at each start (Wwe12ShowPictureName), like the
// added arenas' photos: no picture of the game replaced, no number of the save used.
// Where the game turns a number into a picture's name: sub_82550D60 (a logo, its pair's 1st name), sub_82550C70 (its
// 2nd), sub_82550BE8 (a match-up picture). They get the number only, so the show is the one whose number was read just
// before (sub_826CBF18 the logo, sub_826CBF88 the match-up), or SHOW EDIT's; only for the calls listed here: the
// choice grids of SHOW EDIT ask by number too and keep the game's pictures. The VS screen isn't one of them (MatchHD.pac).

REXCVAR_DEFINE_BOOL(wwe12_universe_show_mods, true, "WWE12",
                    "Universe: CREATE A SHOW offers the Mod Maker's shows (name, logo, match-up picture, arena). false = "
                    "only the names built in.");

REXCVAR_DEFINE_BOOL(wwe12_universe_ecw_show, true, "WWE12",
                    "Universe: a created show named ECW gets ECW's logo, a match-up picture (from the next "
                    "start on) and, if one was added with the Mod Maker, the ECW arena.");

uint32_t Wwe12ShowPictureName(const std::string &id, int which);  // wwe12_superstar_mods.cpp: the guest address of a
                                                                  // show mod's picture's name, 0 logo, 1 logo 2, 2 banner
REX_EXTERN(__imp__sub_826CBF18);  // a show record holder: its logo (+896)
REX_EXTERN(__imp__sub_826CBF88);  // a show record holder: its match-up picture (+897)
REX_EXTERN(__imp__sub_82550B68);  // a menu picture by name (out, name)
REX_EXTERN(__imp__sub_82550D60);  // a show logo by number (out, number)
REX_EXTERN(__imp__sub_82550C70);  // a show logo by number, its 2nd picture (out, number, custom one)
REX_EXTERN(__imp__sub_82550BE8);  // a match-up picture by number (out, number)
REX_EXTERN(__imp__sub_82550F58);  // a show logo put in an element (element, number, custom one) -> sub_82550D60

namespace {

struct ShowPictures {
  std::string id;
  u32 logo = 0, matchup = 0;  // the record's numbers as the show was made
};
std::mutex g_show_mods_lock;
std::map<u32, ShowPictures> g_show_mods;  // show (+927) -> its mod
bool g_show_mods_loaded = false;

std::filesystem::path ShowModsFile() {
  const std::filesystem::path arenas = ArenasFile();
  return arenas.empty() ? arenas : arenas.parent_path() / "universe_show_mods.txt";
}

void LoadShowMods() {  // (g_show_mods_lock held)
  if (g_show_mods_loaded)
    return;
  g_show_mods_loaded = true;
  std::ifstream f(ShowModsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 show = 0, logo = 0, matchup = 0;
    char id[256] = {};
    if (std::sscanf(line.c_str(), "show %u %255s %u %u", &show, id, &logo, &matchup) == 4)
      g_show_mods[show] = {id, logo, matchup};
  }
}

void SaveShowMods() {  // (g_show_mods_lock held)
  const std::filesystem::path file = ShowModsFile();
  if (file.empty())
    return;
  std::ofstream f(file);
  for (const auto &[show, m] : g_show_mods)
    f << "show " << show << ' ' << m.id << ' ' << m.logo << ' ' << m.matchup << '\n';
}

// An ECW show's own look (the user, 2026-12-24): kept as a show mod's, with the id "*ECW" ("*ECW+" once its arena was
// dealt with), so another logo, picture or arena chosen in SHOW EDIT wins and is never taken back. The match-up picture is
// made at the next start (wwe12_superstar_mods.cpp reads the file for "*ECW"; wwe12_show_banner.h). The arena is
// one of the added ones (mods\.svrmods\Arenas), if there is one of ECW's.
constexpr const char *kEcwLook = "*ECW", *kEcwDone = "*ECW+";
void SetShowArena(u32 show, const std::string &id);  // (below)
void EcwLook(u32 u) {
  if (!u || !REXCVAR_GET(wwe12_universe_ecw_show))
    return;
  for (u32 k = kFirstCreatedShow; k <= kLastCreatedShow; ++k) {
    if (!CreatedShow(u, k))
      continue;
    const std::string name = ShowName(u, k);
    if (name.rfind("ECW", 0) != 0 || (name.size() > 3 && name[3] != ' '))
      continue;
    const u32 r = u + kShowRecords + k * kShowRecordSize;
    bool arena = false;
    {
      std::lock_guard<std::mutex> lock(g_show_mods_lock);
      LoadShowMods();
      auto it = g_show_mods.find(k);
      std::error_code ec;
      if (it != g_show_mods.end() && it->second.id[0] != '*' &&
          !std::filesystem::exists(
              rex::filesystem::GetExecutableFolder() / "mods" / ".svrmods" / "Shows" / it->second.id, ec)) {
        g_show_mods.erase(it);  // (made from a show mod since removed)
        it = g_show_mods.end();
      }
      if (it == g_show_mods.end()) {
        if (bd::mem::load<u8>(r + 896) < 4)  // (still a weekly show's)
          bd::mem::store<u8>(r + 896, 21);   // PPV_ECW, in the game's table of logos (0x82022CB8)
        const u32 matchup = bd::mem::load<u8>(r + 897);
        it = g_show_mods.insert({k, {kEcwLook, bd::mem::load<u8>(r + 896), matchup < 4 ? matchup : 255}}).first;
        SaveShowMods();
        BD_INFO("[univers] ECW show {}: logo {}, match-up picture {}", k, bd::mem::load<u8>(r + 896),
                matchup < 4 ? "ECW's at the next start" : "kept");
      }
      arena = it->second.id == kEcwLook;
    }
    if (!REXCVAR_GET(wwe12_universe_added_arenas))
      continue;
    bool weekly = false;  // (still a weekly show's stage: else chosen in SHOW EDIT)
    for (u32 s = 0; s < kFirstCreatedShow; ++s)
      weekly = weekly || bd::mem::load<u16>(r + 898) == bd::mem::load<u16>(u + kShowRecords + s * kShowRecordSize + 898);
    std::string best;
    u32 stage = 0;
    if (!arena) {
      // (dealt with, but the game was closed before it saved: its stage is the old one again, while a game's arena chosen
      // in SHOW EDIT would have taken ours out of the list)
      std::string id;
      {
        std::lock_guard<std::mutex> lock(g_arenas_lock);
        LoadShowArenas();
        if (const auto it = g_show_arenas.find(k); it != g_show_arenas.end())
          id = it->second;
      }
      if (weekly && show_banner::ArenaRank(id) && Wwe12ArenaFind(id, stage) >= 0 &&
          bd::mem::load<u16>(r + 898) != stage) {
        bd::mem::store<u16>(r + 898, u16(stage));
        BD_INFO("[univers] ECW show {}: arena {} again, stage {} (not saved last time)", k, id, stage);
      }
      continue;
    }
    for (int n = 0;; ++n) {
      const std::string id = Wwe12ArenaId(n);
      if (id.empty())
        break;
      if (show_banner::ArenaRank(id) > (best.empty() ? 0 : show_banner::ArenaRank(best)))
        best = id;
    }
    if (best.empty() || Wwe12ArenaFind(best, stage) < 0)
      continue;  // (looked for again: it may be added later)
    bool chosen = false;
    {
      std::lock_guard<std::mutex> lock(g_arenas_lock);
      LoadShowArenas();
      u32 on = 0;
      const auto it = g_show_arenas.find(k);
      chosen = it != g_show_arenas.end() && Wwe12ArenaFind(it->second, on) >= 0;  // (not one since removed)
    }
    chosen = chosen || !weekly;
    if (!chosen) {
      bd::mem::store<u16>(r + 898, u16(stage));
      SetShowArena(k, best);
    }
    std::lock_guard<std::mutex> lock(g_show_mods_lock);
    g_show_mods[k].id = kEcwDone;
    SaveShowMods();
    BD_INFO("[univers] ECW show {}: arena {}", k, chosen ? "already chosen, kept" : best + ", stage " + std::to_string(stage));
  }
}

// one of the game's own stages, in its list of places (number 0x8324E250, 36 bytes each at *0x8324E24C, stage at +4)
bool GameStage(u32 stage) {
  const u32 n = bd::mem::try_load<u32>(0x8324E250), at = bd::mem::try_load<u32>(0x8324E24C);
  for (u32 i = 0; at && i < n && i < 256; ++i)
    if (bd::mem::try_load<u8>(at + i * 36 + 4) == stage)
      return true;
  return false;
}

std::vector<ShowMod> ShowMods() {
  std::vector<ShowMod> out;
  if (!REXCVAR_GET(wwe12_universe_show_mods))
    return out;
  std::error_code ec;
  const std::filesystem::path shows = rex::filesystem::GetExecutableFolder() / "mods" / ".svrmods" / "Shows";
  for (std::filesystem::directory_iterator it(shows, ec), end; !ec && it != end; it.increment(ec)) {
    std::error_code e;
    if (!it->is_directory(e) || std::filesystem::exists(it->path() / "disabled", e))
      continue;
    std::ifstream f(it->path() / "manifest.txt", std::ios::binary);
    std::map<std::string, std::string> v;
    for (std::string line; f && std::getline(f, line);) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
        line.pop_back();
      const size_t eq = line.find('=');
      if (eq != std::string::npos)
        v[line.substr(0, eq)] = line.substr(eq + 1);
    }
    if (v["type"] != "show")
      continue;
    ShowMod m;
    m.id = rex::path_to_utf8(it->path().filename());
    m.name = v["name"];
    bool fine = !m.name.empty() && m.name.size() <= 31 && m.id.size() < 256 && m.id.find(' ') == std::string::npos;
    for (char &c : m.name) {
      fine = fine && u8(c) >= 0x20 && u8(c) < 0x7F;
      if (c >= 'a' && c <= 'z')
        c = char(c - 'a' + 'A');
    }
    if (!fine) {
      BD_WARN("[univers] show mod {}: its name (1 to 31 letters, no accent) or its folder (no space) can't be used", m.id);
      continue;
    }
    m.base_show = v["base"] == "smackdown" ? 1 : v["base"] == "superstars" ? 2 : 0;
    const std::string &arena = v["arena"];
    if (!arena.empty() && arena.size() <= 3 && arena.find_first_not_of("0123456789") == std::string::npos)
      m.arena = u32(std::stoul(arena));
    m.arena_mod = v["arena_mod"];
    constexpr const char *kDays[] = {"monday", "tuesday", "wednesday", "thursday", "friday", "saturday"};
    for (u32 d = 0; d < 6; ++d)
      if (v["day"] == kDays[d])
        m.day = d;
    out.push_back(std::move(m));
  }
  std::sort(out.begin(), out.end(), [](const ShowMod &a, const ShowMod &b) { return a.id < b.id; });
  return out;
}

void SetShowArena(u32 show, const std::string &id) {
  std::lock_guard<std::mutex> lock(g_arenas_lock);
  LoadShowArenas();
  const auto it = g_show_arenas.find(show);
  if (it == g_show_arenas.end() ? id.empty() : it->second == id)
    return;
  if (id.empty())
    g_show_arenas.erase(it);
  else
    g_show_arenas[show] = id;
  SaveShowArenas();
}

void ShowModGone(u32 show) {
  SetShowArena(show, {});  // (else the next show made in its place would play there)
  std::lock_guard<std::mutex> lock(g_show_mods_lock);
  LoadShowMods();
  if (g_show_mods.erase(show))
    SaveShowMods();
}

void ShowModMade(u32 record, u32 show, const ShowMod *mod) {
  ShowModGone(show);  // (the place's last show, gone by RESET UNIVERSE)
  if (!mod)
    return;
  // its arena: the added one if installed, else the game's one it names, else its base's
  u32 stage = 0;
  const bool added = !mod->arena_mod.empty() && REXCVAR_GET(wwe12_universe_added_arenas) &&
                     Wwe12ArenaFind(mod->arena_mod, stage) >= 0;
  if (added) {
    bd::mem::store<u16>(record + 898, u16(stage));
    SetShowArena(show, mod->arena_mod);
  } else if (GameStage(mod->arena)) {
    bd::mem::store<u16>(record + 898, u16(mod->arena));
  }
  // (a base wearing a logo of the player's, 40: its picture comes from elsewhere, the mod's could not take its place)
  if (bd::mem::load<u8>(record + 896) == 40)
    bd::mem::store<u8>(record + 896, u8(mod->base_show));
  std::lock_guard<std::mutex> lock(g_show_mods_lock);
  LoadShowMods();
  g_show_mods[show] = {mod->id, bd::mem::load<u8>(record + 896), bd::mem::load<u8>(record + 897)};
  SaveShowMods();
  BD_INFO("[univers] show {} comes from the mod {}: stage {}{}, logo {}, match-up {}", show, mod->id,
          bd::mem::load<u16>(record + 898), added ? " (" + mod->arena_mod + ")" : "", bd::mem::load<u8>(record + 896),
          bd::mem::load<u8>(record + 897));
}

// the number read last, and the show it is of (the menus read it, then ask its picture on the same thread)
struct NumberRead {
  u32 number = 0xFFFF, show = 0xFF;
};
thread_local NumberRead t_logo_read, t_matchup_read;
thread_local u32 t_logo_for = 0;  // who called sub_82550F58

void NoteRead(NumberRead &r, u32 holder, u32 number) {
  const u32 record = holder ? bd::mem::try_load<u32>(holder) : 0;
  r = {number, record ? bd::mem::try_load<u8>(record + 927) : 0xFFu};
}

// the mod's picture for that number of that show (its name's guest address), 0: the game's
u32 ShowPicture(u32 show, u32 number, int which) {
  if (show < kFirstCreatedShow || show > kLastCreatedShow || !REXCVAR_GET(wwe12_universe_show_mods))
    return 0;
  std::string id;
  {
    std::lock_guard<std::mutex> lock(g_show_mods_lock);
    LoadShowMods();
    const auto it = g_show_mods.find(show);
    if (it == g_show_mods.end() || (which == 2 ? it->second.matchup : it->second.logo) != number)
      return 0;
    id = it->second.id;
  }
  if (id == kEcwDone || id == kEcwLook) {
    if (which != 2 || !REXCVAR_GET(wwe12_universe_ecw_show))
      return 0;
    id = kEcwLook;
  }
  const u32 name = Wwe12ShowPictureName(id, which);
  static std::atomic<u32> s_logged{0};
  const u32 bit = 1u << ((show - kFirstCreatedShow) * 3 + u32(which));
  if (!(s_logged.fetch_or(bit) & bit))
    BD_INFO("[univers] show {}: {} of the mod {}: {}", show, which == 2 ? "match-up picture" : "logo", id,
            name ? bd::mem::try_at<const char>(name) : "none, the game's");
  return name;
}
u32 EditedShow() {
  return g_show_edit_open && g_show_edit_owner ? bd::mem::try_load<u8>(g_show_edit_owner + 320 + 927) : 0xFFu;
}
u32 ReadShow(const NumberRead &r, u32 number) { return r.number == number ? r.show : 0xFFu; }

// draws it (true), or leaves the game to
bool DrawShowPicture(PPCContext &ctx, u8 *base, u32 show, int which) {
  const u32 out = ctx.r3.u32, name = ShowPicture(show, ctx.r4.u32, which);
  if (!name)
    return false;
  Call(ctx, base, __imp__sub_82550B68, out, name);
  ctx.r3.u64 = out;
  return true;
}

}  // namespace

// The ECW show's match (2026-12-24): its VS screen and the pre-match one were its match-up number's (3: NXT's), the show's
// intro videos its stage's (5: Fatal 4-Way's, titles and pyros). When its added arena brings a VS screen, the
// numbers asked give that arena's base's, answered with its own (wwe12_arena_pages.cpp); its intro is a created arena's,
// with no show's name on it. A table gives both from the match-up number: sub_826D2B58 the screen (MLYE/MBnn, LOAD/90nn),
// sub_826D2B90 its letters (MENU/MnnF). sub_826BB500(owner, holder, show) gives the video, 24 = a created arena's (51: none),
// and its pyros' is 23 further.
namespace {
int EcwMatchScreen(u32 matchup) {  // (matchup ~0u: whichever)
  if (g_match_arena.empty() || !REXCVAR_GET(wwe12_universe_ecw_show))
    return -1;
  {
    std::lock_guard<std::mutex> lock(g_show_mods_lock);
    LoadShowMods();
    const auto it = g_show_mods.find(g_match_show);
    if (it == g_show_mods.end() || (it->second.id != kEcwDone && it->second.id != kEcwLook) ||
        (matchup != ~0u && it->second.matchup != matchup))
      return -1;
  }
  return Wwe12ArenaVsScreen(g_match_arena);
}
}  // namespace
REX_EXTERN(__imp__sub_826D2B58);
extern "C" REX_FUNC(sub_826D2B58) {
  const u32 matchup = ctx.r3.u32;
  __imp__sub_826D2B58(ctx, base);
  if (const int own = EcwMatchScreen(matchup); own >= 0) {
    BD_INFO("[univers] ECW show: VS screen {} -> {} (its arena's own)", ctx.r3.u32, own);
    ctx.r3.u64 = u32(own);
  }
}
REX_EXTERN(__imp__sub_826D2B90);
extern "C" REX_FUNC(sub_826D2B90) {
  const u32 matchup = ctx.r3.u32;
  __imp__sub_826D2B90(ctx, base);
  if (const int own = EcwMatchScreen(matchup); own >= 0)
    ctx.r3.u64 = u32(own);
}
// The third number of that table (user, 2026-12-24: « nickel ! sauf la transition qui est encore NXT »): the stage whose
// transition video (/MOVT/M0NN) plays between the match and its replays, kept by sub_82686370; its three callers are the
// transition's. Its sound is picked in sub_8270B548 from the same number: a created arena's (WWE's), not Fatal 4-Way's.
REX_EXTERN(__imp__sub_826D2BC8);
extern "C" REX_FUNC(sub_826D2BC8) {
  const u32 matchup = ctx.r3.u32;
  __imp__sub_826D2BC8(ctx, base);
  if (EcwMatchScreen(matchup) >= 0) {
    const u32 own = u32(Wwe12ArenaTransition());
    BD_INFO("[univers] ECW show: transition of stage {} -> {} ({})", ctx.r3.u32, own, own == 200 ? "neutral" : "its arena's own");
    ctx.r3.u64 = own;
  }
}
REX_EXTERN(__imp__sub_82686378);
extern "C" REX_FUNC(sub_82686378) {
  const u32 from = u32(ctx.lr);
  __imp__sub_82686378(ctx, base);
  if (from == 0x8270B580 && ctx.r3.u32 < 200 && EcwMatchScreen(~0u) >= 0)
    ctx.r3.u64 = 200;
}
REX_EXTERN(__imp__sub_826BB500);
extern "C" REX_FUNC(sub_826BB500) {
  const u32 show = ctx.r5.u32;
  __imp__sub_826BB500(ctx, base);
  constexpr u32 kCreatedArena = 24, kNone = 51;
  if (show == g_match_show && ctx.r3.u32 != kNone && ctx.r3.u32 != kCreatedArena && EcwMatchScreen(~0u) >= 0) {
    BD_INFO("[univers] ECW show: intro video {} -> {} (no other show's)", ctx.r3.u32, kCreatedArena);
    ctx.r3.u64 = kCreatedArena;
  }
}

extern "C" REX_FUNC(sub_826CBF18) {
  const u32 holder = ctx.r3.u32;
  __imp__sub_826CBF18(ctx, base);
  NoteRead(t_logo_read, holder, ctx.r3.u32);
}
extern "C" REX_FUNC(sub_826CBF88) {
  const u32 holder = ctx.r3.u32;
  __imp__sub_826CBF88(ctx, base);
  NoteRead(t_matchup_read, holder, ctx.r3.u32);
}
extern "C" REX_FUNC(sub_82550F58) {
  t_logo_for = u32(ctx.lr);
  __imp__sub_82550F58(ctx, base);
  t_logo_for = 0;
}
extern "C" REX_FUNC(sub_82550D60) {
  const u32 lr = u32(ctx.lr);
  u32 show = 0xFF;
  if (lr == 0x8255C06C || (lr == 0x82550FE0 && (t_logo_for == 0x82551238 || t_logo_for == 0x8255BE7C)))
    show = ReadShow(t_logo_read, ctx.r4.u32);  // the calendar's, the show's panels
  else if (lr == 0x82550FE0 && t_logo_for == 0x82587260)
    show = EditedShow();
  if (!DrawShowPicture(ctx, base, show, 0))
    __imp__sub_82550D60(ctx, base);
}
extern "C" REX_FUNC(sub_82550C70) {
  const u32 show = u32(ctx.lr) == 0x8255398C ? ReadShow(t_logo_read, ctx.r4.u32) : 0xFFu;
  if (!DrawShowPicture(ctx, base, show, 1))
    __imp__sub_82550C70(ctx, base);
}
extern "C" REX_FUNC(sub_82550BE8) {
  const u32 lr = u32(ctx.lr);
  const u32 show = lr == 0x82554194   ? ReadShow(t_matchup_read, ctx.r4.u32)
                   : lr == 0x82587214 ? EditedShow()
                                      : 0xFFu;
  if (!DrawShowPicture(ctx, base, show, 2))
    __imp__sub_82550BE8(ctx, base);
}

namespace {
bool ShowEditButtons(const PPCContext &in, u8 *base, u32 screen) {
  if (Enabled() && TitlesPageButtons(in, base, screen))
    return true;
  if (!Enabled() || bd::mem::try_load<u32>(screen) != kShowEditVtbl)
    return false;
  SetPromptLabel(4, 1, kGameCancelText, kCancelPlusMatchesText);
  if (g_step != Step::kIdle || !(bd::mem::load<u32>(screen + 64) & kY))
    return false;
  const u32 record = screen - 28 + 320;
  const u32 show = bd::mem::load<u8>(record + 927);
  const u32 which = show < 3 ? show : show == 3 && NxtOn() ? kNxtSlot : show >= 10 && show <= 22 ? 3 : 5;
  if (which > kNxtSlot)
    return false;
  bd::mem::store<u32>(screen + 64, 0);
  const char *n = bd::mem::try_at<const char>(record + 832);
  const std::string name(n ? n : "?", n ? strnlen(n, 63) : 1);
  g_screen = screen;
  BD_INFO("[univers] show edit: Y, show {} (matches of kind {})", show, which);
  if (which == 3)  // (a PPV: its own number)
    ChoosePpvCount(in, base, show, name);
  else
    ChooseMatchCount(in, base, which, name);
  return true;
}
}  // namespace

// ---- spontaneous title defenses on weekly shows ---------------------------------------------------
//
// A card's match becomes a title match by one flag of the game: when the card is written
// (sub_826EAEB0(booker, entry, i): the booker's record i = booker + 20 + i * 1320 -> the card entry,
// 104 bytes), the entry's +4 bit 0 (sub_826D4DD8(entry, on), read by sub_826D4DC8) and its byte 1 =
// the title. The rest follows by itself: the belt on the card (sub_82554B68), the title changing hands
// with the result (sub_826D4030 gives the winners the title of byte 1), our statistics. The record:
// +0 match type, +4 its title, +12 its title flag, +16 places, +24 WrestleMania build, +28 rivalry,
// +40 + k * 32 the places (+0 the Superstar, +4 his team). The booker's +4 .. +16: the show's four
// titles (major, minor, tag, divas).
// With wwe12_universe_title_defenses = p (percent, 0 = the game's own cards), a weekly show's match
// that already has a champion of the show in it (both champions on one team for a tag title, against
// one other team) becomes that title's match, with chance p; once a card at most; never a Royal Rumble,
// Money in the Bank or Elimination Chamber, a WrestleMania build or a rivalry's match. Nobody moved.

REX_EXTERN(__imp__sub_826EAEB0);  // booker: record i -> card entry
REX_EXTERN(__imp__sub_826D4DD8);  // card entry: title match on / off
REX_EXTERN(__imp__sub_826D4DC8);  // card entry: a title match?
REX_EXTERN(__imp__sub_82A2F998);  // a match type: Money in the Bank?
REX_EXTERN(__imp__sub_82A2FA98);  // a match type: Elimination Chamber?

namespace {
const void *g_defense_card = nullptr;  // the booker whose card already has a defense of ours
}

namespace {
constexpr u32 kBookerPpv = 0x8203EB44;
u32 g_placed_events = 0;  // the events whose match on the card being written got its qualified

// A PPV card's Money in the Bank / Elimination Chamber match: its places become the qualified
// Superstars (the booker's record, before it is written).
void PlaceQualified(const PPCContext &in, u8 *base, u32 booker, u32 record) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 type = bd::mem::load<u32>(record);
  const u32 event = Call(x, base, __imp__sub_82A2F998, type)   ? 1
                    : Call(x, base, __imp__sub_82A2FA98, type) ? 2
                                                               : 0;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!event || !u)
    return;
  if (const u32 first = bd::mem::load<u32>(record + 40); first < 512 && Call(x, base, __imp__sub_82A32DB8, first))
    return;  // (the women's: no men qualified in it)
  g_qual_today = bd::mem::load<u32>(u + kUniverseDay);
  const u32 year = g_qual_today / 336;
  const auto qualified = QualLines("qualified", event, year);
  if (qualified.empty())
    return;
  // Money in the Bank: one match of the card gets them. The Elimination Chamber: one per title
  // (RAW's and SmackDown's), each gets its brand's qualified (the brand of its title's champion).
  u32 brand = ~0u;
  if (event == 2) {
    const u32 title = bd::mem::load<u32>(record + 4);
    const u32 champ = title < 23 ? Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF : 512;
    brand = champ < 512 ? Call(x, base, __imp__sub_826D2B50, champ) : ~0u;
  }
  const u32 bit = event == 2 && brand < 8 ? 1u << (8 + brand) : 1u << event;
  if (g_placed_events & bit)
    return;
  g_placed_events |= bit;
  const u32 places = std::min<u32>(bd::mem::load<u32>(record + 16), 8);
  // where a Superstar already is on this PPV's card (another match's place: swapped with the one
  // he replaces, so nobody is booked twice)
  const auto elsewhere = [&](u32 id) -> u32 {
    for (u32 k = 0; k < 8; ++k) {
      const u32 r = booker + 20 + k * 1320;
      if (r == record || bd::mem::load<u32>(r + 8) != 1)
        continue;
      for (u32 q = 0; q < std::min<u32>(bd::mem::load<u32>(r + 16), 8); ++q)
        if (bd::mem::load<u32>(r + 40 + q * 32) == id)
          return r + 40 + q * 32;
    }
    return 0;
  };
  std::set<u32> booked;
  // the title match's champion keeps his place (an Elimination Chamber is often a title match)
  const u32 title = bd::mem::load<u32>(record + 4);
  const auto keeps = [&](u32 k) {
    const u32 id = bd::mem::load<u32>(record + 40 + k * 32);
    if (title >= 23)
      return false;
    for (u32 holder = 0; holder < 2; ++holder)
      if ((Call(x, base, __imp__sub_82A39FC8, title, holder, 1) & 0xFFFF) == id)
        return true;
    return false;
  };
  u32 place = 0;
  for (const auto &q : qualified) {
    const u32 id = q[0];
    if (brand < 8 && Call(x, base, __imp__sub_826D2B50, id) != brand)
      continue;  // another brand's Chamber
    bool in_match = false;
    for (u32 k = 0; k < places; ++k)
      in_match = in_match || bd::mem::load<u32>(record + 40 + k * 32) == id;
    if (in_match || booked.count(id) || id >= 512)
      continue;  // already in it
    // a place not held by another qualified Superstar
    while (place < places &&
           (keeps(place) || std::any_of(qualified.begin(), qualified.end(), [&](const auto &o) {
              return o[0] == bd::mem::load<u32>(record + 40 + place * 32);
            })))
      ++place;
    if (place >= places)
      break;
    const u32 replaced = bd::mem::load<u32>(record + 40 + place * 32);
    if (const u32 other = elsewhere(id))
      bd::mem::store<u32>(other, replaced);  // the one replaced takes his other match's place
    BD_INFO("[univers] qualifiers: {} takes place {} of the event {} match (was {})", id, place, event,
            replaced);
    bd::mem::store<u32>(record + 40 + place * 32, id);
    booked.insert(id);
    ++place;
  }
}

const void *g_qualifier_card = nullptr;  // the booker whose card has qualifiers of ours
u32 g_qualifier_count = 0;              // how many (1 a card; the Elimination Chamber: up to 3, its
                                        // two Chambers need 5 a brand in two weeks)

// A weekly card's qualifying match, in the qualifying weeks (after the entry is written). True: one.
bool MarkQualifier(const PPCContext &in, u8 *base, u32 booker, u32 entry, u32 record, u32 i) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  if (i == 0 || g_qualifier_card != reinterpret_cast<const void *>(uintptr_t(booker))) {
    g_qualifier_card = reinterpret_cast<const void *>(uintptr_t(booker));
    g_qualifier_count = 0;
  }
  const u32 type = bd::mem::load<u32>(record);
  if (g_qualifier_count >= 3 || bd::mem::load<u32>(record + 16) != 2 || Call(x, base, __imp__sub_826D4DC8, entry) ||
      bd::mem::load<u32>(record + 24) || bd::mem::load<u32>(record + 28) ||
      Call(x, base, __imp__sub_82A2FA18, type) == 1 || Call(x, base, __imp__sub_82A2F998, type) ||
      Call(x, base, __imp__sub_82A2FA98, type))
    return false;
  const u32 a = bd::mem::load<u32>(record + 40), b = bd::mem::load<u32>(record + 72);
  if (a >= 512 || b >= 512 || bd::mem::load<u32>(record + 44) == bd::mem::load<u32>(record + 76) ||
      Call(x, base, __imp__sub_82A32DB8, a) != 0 || Call(x, base, __imp__sub_82A32DB8, b) != 0)
    return false;  // two men, one against the other
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return false;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), year = day / 336;
  g_qual_today = day;
  const u32 event = QualEventOn(u, day, Call(x, base, __imp__sub_826D2890, day) % 12);
  if (!event)
    return false;
  if (event != 2 && g_qualifier_count >= 1)
    return false;
  const auto quals = QualLines("qualifier", event, year);
  const auto qualified = QualLines("qualified", event, year);
  for (const auto &q : quals)
    if (q[0] == a || q[0] == b || q[1] == a || q[1] == b)
      return false;  // already in a qualifier (one chance each)
  for (const auto &q : qualified)
    if (q[0] == a || q[0] == b)
      return false;  // already qualified
  const u32 brand = Call(x, base, __imp__sub_826D2B50, a);
  if (event == 2) {  // the Elimination Chamber: 5 a brand (its title's Chamber: the champion + 5)
    if (Call(x, base, __imp__sub_826D2B50, b) != brand)
      return false;
    u32 of_brand = 0;
    for (const auto &q : quals)
      of_brand += Call(x, base, __imp__sub_826D2B50, q[0]) == brand ? 1 : 0;
    if (of_brand >= 5)
      return false;
  } else if (quals.size() >= 6) {
    return false;
  }
  std::vector<std::string> lines;
  if (QualLines("qualbegin", event, year).empty())
    lines.push_back(fmt::format("qualbegin {} {} {}", event, year, day));
  // "qualifying matches begin this week", with the first qualifying card: the game has written the
  // last show's news by then (written with its results, the news list is that show's) and NEWS
  // shows them with ours until the next show is played. Once a session (memory, not the file: a
  // save loaded again gets it again).
  static std::set<u32> s_begun;
  if (s_begun.insert(event * 1000 + year).second) {
    u32 face = Call(x, base, __imp__sub_82A39FC8, 1, 0, 1) & 0xFFFF;
    if (face >= 512)
      face = Call(x, base, __imp__sub_82A39FC8, 0, 0, 1) & 0xFFFF;
    QueueNews(event, kNewsQualifying, face);
  }
  lines.push_back(fmt::format("qualifier {} {} {} {} {}", event, year, a, b, day));
  AppendStats(lines);
  ++g_qualifier_count;
  BD_INFO("[univers] qualifiers: match {} of the card ({} vs {}) qualifies for event {}", i, a, b,
          event);
  return true;
}
}  // namespace

// Two briefcases: the PPV card's Money in the Bank match (the booker's records, before the first is written) gets a
// twin: another ordinary match of the card (no title, rivalry, WrestleMania build or special match) becomes a copy of
// it. The game's match takes RAW's men (brand 0), the copy SmackDown's (brand 1): first the qualified ones (qualifying
// matches on), then those the game had put in it, then other men of the brand who are on no other match of the card,
// at random. Nothing changes when a brand has too few.
bool MakeSecondMitb(const PPCContext &in, u8 *base, u32 booker) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const auto record = [&](u32 k) { return booker + 20 + k * 1320; };
  const auto used = [&](u32 k) { return bd::mem::load<u32>(record(k) + 8) == 1; };
  const auto is_mitb = [&](u32 k) { return Call(x, base, __imp__sub_82A2F998, bd::mem::load<u32>(record(k))) != 0; };
  u32 m = 8, c = 8, mitbs = 0;
  for (u32 k = 0; k < 8; ++k)
    if (used(k) && is_mitb(k)) {
      ++mitbs;
      if (m == 8)
        m = k;
    }
  if (m == 8 || mitbs > 1)
    return false;
  // The match that becomes the second one: the first of the card (the opener, not the main event) of the best kind:
  // 0 an ordinary match, 1 a rivalry's or WrestleMania build's, 2 a title match (not the WWE or World title's).
  // (The PPV cards are often all titles and rivalries: none of kind 0 at the first test, 2026-11-12.)
  u32 best = 3;
  std::string card;
  for (u32 k = 0; k < 8; ++k) {
    const u32 r = record(k), type = bd::mem::load<u32>(r);
    if (!used(k))
      continue;
    const u32 title = bd::mem::load<u32>(r + 4);
    card += fmt::format(" [{}: type {} title {} flag {} wm {} rivalry {} places {}]", k, type, title,
                        bd::mem::load<u32>(r + 12), bd::mem::load<u32>(r + 24), bd::mem::load<u32>(r + 28),
                        bd::mem::load<u32>(r + 16));
    if (k == m || bd::mem::load<u32>(r + 16) < 2 || Call(x, base, __imp__sub_82A2FA18, type) == 1 ||
        Call(x, base, __imp__sub_82A2F998, type) || Call(x, base, __imp__sub_82A2FA98, type))
      continue;
    const bool titled = bd::mem::load<u32>(r + 12) != 0;
    const u32 kind = titled ? (title == 0 || title == 1 ? 3 : 2)
                            : (bd::mem::load<u32>(r + 24) || bd::mem::load<u32>(r + 28) ? 1 : 0);
    if (kind < best) {
      best = kind;
      c = k;
    }
  }
  BD_INFO("[univers] Money in the Bank: PPV card{}", card);
  if (c == 8) {
    BD_INFO("[univers] Money in the Bank: no match on the PPV card can become the second briefcase's match");
    return false;
  }
  const u32 places = std::min<u32>(bd::mem::load<u32>(record(m) + 16), 8);
  std::set<u32> elsewhere;  // on the card's other matches
  for (u32 k = 0; k < 8; ++k)
    if (k != m && k != c && used(k))
      for (u32 q = 0; q < std::min<u32>(bd::mem::load<u32>(record(k) + 16), 8); ++q)
        elsewhere.insert(bd::mem::load<u32>(record(k) + 40 + q * 32));
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  std::vector<u32> qualified;
  if (u && REXCVAR_GET(wwe12_universe_qualifiers)) {
    g_qual_today = bd::mem::load<u32>(u + kUniverseDay);
    for (const auto &q : QualLines("qualified", 1, g_qual_today / 336))
      qualified.push_back(q[0]);
  }
  std::vector<u32> in_game;
  for (u32 q = 0; q < places; ++q)
    in_game.push_back(bd::mem::load<u32>(record(m) + 40 + q * 32));
  static std::mt19937 s_random{std::random_device{}()};
  std::vector<u32> others;
  for (u32 id = 0; id < 373; ++id)
    if (Call(x, base, __imp__sub_826D3218, id, 1) && !Call(x, base, __imp__sub_82A32DB8, id) && !elsewhere.count(id))
      others.push_back(id);
  std::shuffle(others.begin(), others.end(), s_random);
  std::vector<u32> picked[2];
  std::set<u32> taken;
  for (u32 brand = 0; brand < 2; ++brand)
    for (const auto *list : {&qualified, &in_game, &others})
      for (const u32 id : *list) {
        if (picked[brand].size() >= places || id >= 512 || taken.count(id) || elsewhere.count(id) ||
            Call(x, base, __imp__sub_826D2B50, id) != brand)
          continue;
        picked[brand].push_back(id);
        taken.insert(id);
      }
  if (picked[0].size() < places || picked[1].size() < places) {
    BD_INFO("[univers] Money in the Bank: too few men for two matches (RAW {}, SmackDown {}, {} places)",
            picked[0].size(), picked[1].size(), places);
    return false;
  }
  for (u32 o = 0; o < 1320; o += 4)
    bd::mem::store<u32>(record(c) + o, bd::mem::load<u32>(record(m) + o));
  std::string raw, sd;
  for (u32 q = 0; q < places; ++q) {
    bd::mem::store<u32>(record(m) + 40 + q * 32, picked[0][q]);
    bd::mem::store<u32>(record(c) + 40 + q * 32, picked[1][q]);
    raw += fmt::format(" {}", picked[0][q]);
    sd += fmt::format(" {}", picked[1][q]);
  }
  BD_INFO("[univers] Money in the Bank: two matches on the PPV card, {} (RAW:{}) and {} (SmackDown:{})", m, raw, c, sd);
  return true;
}

// ---- the special matches of a PPV: how many of men and of women (2.0) ------------------------------
//
// (asked by the user, 2026-12-24 and 25.) The PPV of the Money in the Bank (16), the Elimination Chamber (11) and the
// Royal Rumble (10) gets the number of each asked in UNIVERSE OPTIONS (SpecialCount). Each one more is a copy of the
// game's record (the booker's records, before the first is written, as MakeSecondMitb) with other Superstars, in the
// place of a match of the card: one added for it (sub_826F1EF8 above, when the card has room), else an ordinary one,
// never a men's title match. Fewer men's ones than the game's: a women's one takes the place, else a singles match.
// - Money in the Bank: 6 Superstars, no champion if possible. Two men's ones: one per brand (MakeSecondMitb). A woman
//   who wins holds a white briefcase (sub_826CCA90 above).
// - Elimination Chamber: a title at stake, its champion and the 5 first free ones of its ranking (it replaces that
//   title's match when the card has one); no more title of a champion who can be there: without a title.
// - Royal Rumble: 30, 20 or 10 women (types 22 / 21 / 20), as many as there are.
// - WrestleMania: the women's Rumble winner is the challenger of a women's title's match (made if there is none).
namespace {
std::vector<u32> TourneySeeds(const PPCContext &x, u8 *base, u32 u, u32 title);
}
void MakeSpecialMatches(const PPCContext &in, u8 *base, u32 booker) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), ppv = bd::mem::load<u32>(booker + 11136);
  const auto record = [&](u32 k) { return booker + 20 + k * 1320; };
  const auto used = [&](u32 k) { return bd::mem::load<u32>(record(k) + 8) == 1; };
  const auto places = [&](u32 k) { return std::min<u32>(bd::mem::load<u32>(record(k) + 16), 40); };
  const auto who = [&](u32 k, u32 q) { return bd::mem::load<u32>(record(k) + 40 + q * 32); };
  const auto titled = [&](u32 k) { return bd::mem::load<u32>(record(k) + 12) != 0; };
  const auto title_of = [&](u32 k) { return bd::mem::load<u32>(record(k) + 4); };
  const auto woman = [&](u32 id) { return id < 512 && Call(x, base, __imp__sub_82A32DB8, id) != 0; };
  const auto of_women = [&](u32 k) { return places(k) && woman(who(k, 0)); };
  const auto event = [&](u32 k) -> u32 {  // 1 Money in the Bank, 2 Elimination Chamber, 3 Royal Rumble
    const u32 type = bd::mem::load<u32>(record(k));
    return Call(x, base, __imp__sub_82A2F998, type)      ? 1
           : Call(x, base, __imp__sub_82A2FA98, type)      ? 2
           : Call(x, base, __imp__sub_82A2FA18, type) == 1 ? 3
                                                           : 0;
  };
  const auto show_card = [&](const char *when) {
    std::string card;
    for (u32 k = 0; k < 8; ++k)
      if (used(k))
        card += fmt::format(" [{}: type {} title {} flag {} story {}{} header {} places {}{}]", k,
                            bd::mem::load<u32>(record(k)), title_of(k), titled(k) ? 1 : 0,
                            bd::mem::load<u32>(record(k) + 24), bd::mem::load<u32>(record(k) + 28),
                            bd::mem::load<u8>(record(k) + 36), places(k), of_women(k) ? " women" : "");
    BD_INFO("[univers] special matches: PPV {} {}{}", ppv, when, card);
  };
  const WomenLines &lines = WomenToday(day);
  const bool shot = ppv == 12 && lines.rumble < 512 && day > lines.rumble_day && day <= lines.rumble_day + kRumbleShotDays;
  static const char *const kName[] = {"", "Money in the Bank", "Elimination Chamber", "Royal Rumble"};
  const u32 e = ppv == 16 ? 1 : ppv == 11 ? 2 : ppv == 10 ? 3 : 0;
  const int asked[2] = {e ? SpecialCount(e, false) : -1, e ? SpecialCount(e, true) : 0};  // men, women
  if (!shot && asked[0] < 0 && asked[1] <= 0)
    return;
  show_card("card");
  static std::mt19937 s_random{std::random_device{}()};
  // the men / women who can be on it (in use, not injured, of a brand taking part) and their titles' champions
  struct Side {
    std::vector<u32> all;
    std::map<u32, u32> champion;  // title -> its champion, here
    std::set<u32> champions;      // (all of them)
  } side[2];
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(x, base, __imp__sub_826D3218, id, 1))
      continue;
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    if (index < 0 || (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u))
      continue;
    const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
    if (ppv >= 10 && ppv <= 22 && brand < 13 && !PpvHas(u, ppv, brand))
      continue;
    side[woman(id)].all.push_back(id);
  }
  for (Side &s : side)
    std::shuffle(s.all.begin(), s.all.end(), s_random);
  const auto fit = [&](u32 id, bool w) { return std::find(side[w].all.begin(), side[w].all.end(), id) != side[w].all.end(); };
  for (u32 t = 0; t < 23; ++t) {
    if (Call(x, base, __imp__sub_82A39CE8, t) || !TitleOnShows(u, t))
      continue;
    if (const u32 id = Call(x, base, __imp__sub_82A39FC8, t, 0, 1) & 0xFFFF; id < 512) {
      Side &s = side[woman(id)];
      s.champions.insert(id);
      if (fit(id, woman(id)))
        s.champion[t] = id;
    }
  }
  const auto elsewhere = [&](u32 c, bool special_only) {  // the Superstars of the card's other matches
    std::set<u32> out;
    for (u32 k = 0; k < 8; ++k)
      for (u32 q = 0; k != c && used(k) && (!special_only || event(k)) && q < places(k); ++q)
        out.insert(who(k, q));
    return out;
  };
  // the match a special one takes the place of (8: none)
  const auto place = [&](bool pair) {
    u32 best = 5, c = 8;
    for (u32 k = 0; k < 8; ++k) {
      if (!used(k) || !places(k) || event(k) || (pair && places(k) != 2))
        continue;
      const bool w = of_women(k), story = bd::mem::load<u32>(record(k) + 24) || bd::mem::load<u32>(record(k) + 28);
      const u32 kind = titled(k) ? (w ? 4 : 5) : story ? 3 : w ? 0 : bd::mem::load<u8>(record(k) + 36) == kContenderHeader ? 2 : 1;
      if (kind < best)
        best = kind, c = k;
    }
    return c;
  };
  const auto title_match = [&](u32 t) {  // the card's match for a title (8: none)
    for (u32 k = 0; k < 8; ++k)
      if (used(k) && titled(k) && title_of(k) == t)
        return k;
    return 8u;
  };
  // a match's Superstars, each once on the card: one also elsewhere gives that place to a free one
  const auto write = [&](u32 c, const std::vector<u32> &ids, bool w) {
    std::string names;
    for (u32 q = 0; q < ids.size(); ++q) {
      const u32 at = record(c) + 40 + q * 32;
      bd::mem::store<u32>(at, ids[q]);
      bd::mem::store<u32>(at + 4, q);
      bd::mem::store<u32>(at + 24, 0);
      bd::mem::store<u32>(at + 28, 0);
      names += fmt::format(" {}", ids[q]);
    }
    const std::set<u32> here(ids.begin(), ids.end());
    for (u32 k = 0; k < 8; ++k)
      for (u32 q = 0; k != c && used(k) && q < places(k); ++q) {
        if (!here.count(who(k, q)))
          continue;
        const auto others = elsewhere(8, false);
        const auto &all = side[w].all;
        const auto it = std::find_if(all.begin(), all.end(),
                                     [&](u32 id) { return !others.count(id) && !side[w].champions.count(id); });
        BD_INFO("[univers] special matches: {} is in match {} too{}", who(k, q), k,
                it == all.end() ? ", nobody free for it" : fmt::format(", {} takes that place", *it));
        if (it != all.end() && !titled(k))
          bd::mem::store<u32>(record(k) + 40 + q * 32, *it);
      }
    return names;
  };
  // the game's record of the event, kept as the model of the others
  std::vector<u32> model;
  std::vector<u32> theirs[2];
  if (e)
    for (u32 k = 0; k < 8; ++k)
      if (used(k) && event(k) == e) {
        theirs[of_women(k)].push_back(k);
        if (model.empty())
          for (u32 o = 0; o < 40 + 40 * 32; o += 4)
            model.push_back(bd::mem::load<u32>(record(k) + o));
      }
  if (e && model.empty())
    BD_INFO("[univers] special matches: no {} match of the game's on this card", kName[e]);
  // (the men's ones asked for less than the game's: their places go to the women's first)
  std::vector<u32> freed;
  if (!model.empty() && asked[0] >= 0)
    while (theirs[0].size() > size_t(asked[0]))
      freed.push_back(theirs[0].back()), theirs[0].pop_back();
  for (const bool w : {true, false}) {
    if (model.empty() || asked[w] < 0)
      continue;
    Side &s = side[w];
    std::set<u32> qualified;  // (the qualified men have their place in the game's match, PlaceQualified after)
    if (!w && REXCVAR_GET(wwe12_universe_qualifiers) && e < 3) {
      g_qual_today = day;
      for (const auto &q : QualLines("qualified", e, day / 336))
        qualified.insert(q[0]);
    }
    while (theirs[w].size() < size_t(asked[w])) {
      // the Chamber's title: one of a champion here, with its match on the card first; none twice
      u32 title = 23, c = 8;
      if (e == 2) {
        for (const bool on_card : {true, false})
          for (const auto &[t, id] : s.champion) {
            const u32 k = title_match(t);
            if (title < 23 || (k < 8) != on_card || (k < 8 && event(k)) || (on_card && places(k) > 2))
              continue;
            if (!on_card && elsewhere(8, false).count(id))
              continue;  // (the champion has another match)
            title = t, c = k;
          }
      }
      if (c == 8 && !freed.empty())
        c = freed.back(), freed.pop_back();
      else if (c == 8)
        c = place(false);
      if (c == 8) {
        BD_INFO("[univers] special matches: {} of {}: no match of the card can give its place", kName[e], w ? "women" : "men");
        break;
      }
      const auto taken = elsewhere(c, false), special = elsewhere(c, true);
      std::vector<u32> ids;
      const auto add = [&](u32 id) {
        if (!qualified.count(id) && std::find(ids.begin(), ids.end(), id) == ids.end())
          ids.push_back(id);
      };
      if (title < 23) {
        ids.push_back(s.champion[title]);
        for (const u32 id : TourneySeeds(x, base, u, title))
          if (fit(id, w) && !taken.count(id) && !s.champions.count(id))
            add(id);
      }
      for (const bool champs : {false, true})  // the free ones, the champions last
        for (const u32 id : s.all)
          if (!taken.count(id) && (s.champions.count(id) != 0) == champs)
            add(id);
      for (const u32 id : s.all)  // (too few: some of the card's ordinary matches too)
        if (!special.count(id) && !s.champions.count(id))
          add(id);
      const size_t want = e == 3 ? (ids.size() >= 30 ? 30 : ids.size() >= 20 ? 20 : 10) : 6;
      if (ids.size() < want) {
        BD_INFO("[univers] special matches: {}: too few {} ({} of {})", kName[e], w ? "women" : "men", ids.size(), want);
        break;
      }
      ids.resize(want);
      std::shuffle(ids.begin() + (title < 23 ? 1 : 0), ids.end(), s_random);
      const u32 had = std::min<u32>(model[4], 40);
      for (u32 o = 0; o < 10; ++o)
        bd::mem::store<u32>(record(c) + o * 4, model[o]);
      for (u32 q = 0; q < want; ++q)
        for (u32 o = 0; o < 8; ++o)
          bd::mem::store<u32>(record(c) + 40 + q * 32 + o * 4, model[10 + (q < had ? q : 0) * 8 + o]);
      if (e == 2) {
        bd::mem::store<u32>(record(c), 39);
        bd::mem::store<u32>(record(c) + 12, title < 23 ? 1 : 0);
        bd::mem::store<u32>(record(c) + 4, title < 23 ? title : 0);
      } else if (e == 3) {
        bd::mem::store<u32>(record(c), want == 30 ? 22 : want == 20 ? 21 : 20);
      }
      bd::mem::store<u32>(record(c) + 16, u32(want));
      bd::mem::store<u32>(record(c) + 24, 0);
      bd::mem::store<u32>(record(c) + 28, 0);
      const std::string names = write(c, ids, w);
      theirs[w].push_back(c);
      BD_INFO("[univers] special matches: match {} is a {} of {} (title {}, {} available):{}", c, kName[e],
              w ? "women" : "men", title, s.all.size(), names);
    }
  }
  for (const u32 c : freed) {  // a men's one not wanted and no women's one for its place: a singles match
    if (places(c) < 2 || (theirs[0].empty() && theirs[1].empty()))
      continue;  // (the women's couldn't be made: the game's stays)
    u32 a = 0, b = 1;
    for (u32 q = 0; titled(c) && q < places(c); ++q)
      if (const auto it = side[0].champion.find(title_of(c)); it != side[0].champion.end() && it->second == who(c, q))
        a = q, b = q ? 0 : 1;
    const std::vector<u32> two = {who(c, a), who(c, b)};
    bd::mem::store<u32>(record(c), 0);
    bd::mem::store<u32>(record(c) + 16, 2);
    write(c, two, false);
    BD_INFO("[univers] special matches: match {} is a singles match ({} against {})", c, two[0], two[1]);
  }
  // WrestleMania: the women's Rumble winner's title match
  if (shot) {
    const u32 id = lines.rumble;
    const Side &s = side[1];
    u32 title = 23, c = 8;
    const auto in_match = [&](u32 k, u32 who_id) {
      for (u32 q = 0; q < places(k); ++q)
        if (who(k, q) == who_id)
          return true;
      return false;
    };
    // (the card's own title match, of 2 or more: a Triple Threat at the user's first test, 2026-12-25)
    for (const auto &[t, champ] : s.champion)
      if (const u32 k = title_match(t); champ != id && k < 8 && places(k) >= 2 && (c == 8 || in_match(k, id)))
        title = t, c = k;
    if (c == 8)
      for (const auto &[t, champ] : s.champion)
        if (c == 8 && champ != id && title_match(t) == 8)
          title = t, c = place(true);
    if (!fit(id, true) || c == 8) {
      BD_INFO("[univers] special matches: no WrestleMania title match for the women's Rumble winner {} ({})", id,
              !fit(id, true) ? "injured or gone" : "no women's champion to face, or no place");
      return;
    }
    bd::mem::store<u32>(record(c) + 4, title);
    bd::mem::store<u32>(record(c) + 12, 1);
    bd::mem::store<u32>(record(c) + 24, 0);
    bd::mem::store<u32>(record(c) + 28, 0);
    if (bd::mem::load<u8>(record(c) + 36) == kContenderHeader)
      bd::mem::store<u8>(record(c) + 36, 0);
    const u32 champ = s.champion.at(title);
    std::vector<u32> ids = {champ, id};
    for (u32 q = 0; q < places(c) && ids.size() < places(c); ++q)  // (its other challengers stay)
      if (const u32 other = who(c, q); woman(other) && std::find(ids.begin(), ids.end(), other) == ids.end())
        ids.push_back(other);
    if (ids.size() != places(c)) {
      BD_INFO("[univers] special matches: WrestleMania match {} kept ({} places, {} women)", c, places(c), ids.size());
      return;
    }
    const std::string names = write(c, ids, true);
    BD_INFO("[univers] special matches: WrestleMania match {}: the women's Rumble winner {} against champion {} (title {}):{}",
            c, id, champ, title, names);
  }
  show_card("card after");
}

extern "C" REX_FUNC(sub_826EAEB0) {
  const PPCContext in = ctx;
  const u32 booker = ctx.r3.u32, entry = ctx.r4.u32, i = ctx.r5.u32 & 0xFFFF;
  if (entry && bd::mem::try_load<u32>(booker) == kBookerPpv)
    BigCardWritten();
  if (g_brand_night.recast && booker == g_brand_night.booker) {
    // (2.0, a brand's night: the re-cast card as it is - none of our own bookings, titles or qualifiers on it - and
    // no scene of the game's templates on the re-cast matches: entry +8 / +12, sub_826D4CC0)
    __imp__sub_826EAEB0(ctx, base);
    if (entry && i < 8 && (g_brand_night.recast >> i & 1)) {
      bd::mem::store<u32>(entry + 8, 0);
      bd::mem::store<u32>(entry + 12, 0);
      if (const auto d = g_brand_night.defenses.find(i); d != g_brand_night.defenses.end()) {  // (as the rematches)
        PPCContext x = in;
        x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
        Call(x, base, __imp__sub_826D4DD8, entry, 1);
        bd::mem::store<u8>(entry + 1, u8(d->second));
      }
    }
    return;
  }
  const bool qualifiers = Enabled() && REXCVAR_GET(wwe12_universe_qualifiers) && entry && i < 8 &&
                          bd::mem::load<u32>(kInUniverseFlag) == 1;
  if (qualifiers && i == 0)
    g_placed_events = 0;  // a new card
  if (i == 0 && entry && TwoBriefcases() && bd::mem::load<u32>(kInUniverseFlag) == 1 &&
      bd::mem::try_load<u32>(booker) == kBookerPpv && MakeSecondMitb(in, base, booker))
    g_placed_events |= 1u << 1;  // (the qualified are placed already)
  if (i == 0 && entry && (SpecialMatchesOn() || WomenEvents()) && bd::mem::load<u32>(kInUniverseFlag) == 1 &&
      bd::mem::try_load<u32>(booker) == kBookerPpv)
    MakeSpecialMatches(in, base, booker);
  if (qualifiers && bd::mem::try_load<u32>(booker) == kBookerPpv)
    PlaceQualified(in, base, booker, booker + 20 + i * 1320);
  {
    // ("ultimate" Universe, before the entry is written: a rematch, a surprise return, a mystery opponent)
    const bool ours = entry && i < 8 && bd::mem::load<u32>(kInUniverseFlag) == 1;
    if (ours && !UltimateBooking(in, base, booker, i))
      ChaosMystery(in, base, booker + 20 + i * 1320);
  }
  __imp__sub_826EAEB0(ctx, base);
  if (entry && i < 8 && bd::mem::load<u32>(kInUniverseFlag) == 1)
    UltimateBookingAfter(in, base, booker, entry, i);  // (the rematch made a title match)
  if (entry && i < 8 && g_nxt_booker && booker == g_nxt_booker) {  // NXT's card: who, of which brand
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    std::string who;
    for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(entry + 2), 8); ++p) {
      const u32 id = bd::mem::load<u16>(entry + 16 + p * 12);
      if (id < 512)
        who += fmt::format(" {}(brand {})", id, Call(x, base, __imp__sub_826D2B50, id));
    }
    BD_INFO("[univers] NXT card: match {} record show {}:{}", i, bd::mem::load<u32>(booker + 20 + i * 1320 + 4), who);
  }
  if (REXCVAR_GET(wwe12_universe_card_probe) && entry && i < 8) {
    // Dev: the card entry written (104 bytes) and the booker's record head, to find the #1 contender's and the mystery
    // opponent's marks (news, 1.4)
    std::string e, r;
    for (u32 k = 0; k < 104; ++k)
      e += fmt::format("{:02X}{}", bd::mem::load<u8>(entry + k), k % 4 == 3 ? " " : "");
    const u32 rec = booker + 20 + i * 1320;
    for (u32 k = 0; k < 40; k += 4)
      r += fmt::format(" {:08X}", bd::mem::load<u32>(rec + k));
    BD_INFO("[univers] card probe: booker {:08X} match {} entry {}| record{}", bd::mem::try_load<u32>(booker), i, e, r);
  }
  if (entry && i < 8 && Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1)
    CardNews(in, base, booker, entry, i);
  if (qualifiers) {
    const u32 v = bd::mem::try_load<u32>(booker);
    if ((v == kBookerRaw || v == kBookerSmackDown || v == kBookerSuperstars) &&
        MarkQualifier(in, base, booker, entry, booker + 20 + i * 1320, i))
      return;  // no title defense on a qualifier
  }
  if (!Enabled() || !entry || i >= 8 || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 vtbl = bd::mem::try_load<u32>(booker);
  if (vtbl != kBookerRaw && vtbl != kBookerSmackDown && vtbl != kBookerSuperstars)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 record = booker + 20 + i * 1320;
  const u32 type = bd::mem::load<u32>(record), places = std::min<u32>(bd::mem::load<u32>(record + 16), 8);
  const bool already = Call(x, base, __imp__sub_826D4DC8, entry) != 0;
  if (REXCVAR_GET(wwe12_universe_probe)) {
    std::string who;
    for (u32 k = 0; k < places; ++k)
      who += fmt::format(" {}/{}", bd::mem::load<u32>(record + 40 + k * 32),
                         bd::mem::load<u32>(record + 44 + k * 32));
    BD_INFO("[univers] booking: match {} type {} title {} flag {} (entry: title match {}, byte1 {}) "
            "wm {} rivalry {} places{}",
            i, type, bd::mem::load<u32>(record + 4), bd::mem::load<u32>(record + 12), already,
            bd::mem::load<u8>(entry + 1), bd::mem::load<u32>(record + 24),
            bd::mem::load<u32>(record + 28), who);
  }
  if (i == 0)
    g_defense_card = nullptr;  // a new card
  const int32_t chance = REXCVAR_GET(wwe12_universe_title_defenses);
  if (chance <= 0 || already || g_defense_card == reinterpret_cast<const void *>(uintptr_t(booker)) ||
      places < 2 || bd::mem::load<u32>(record + 24) || bd::mem::load<u32>(record + 28) ||
      Call(x, base, __imp__sub_82A2FA18, type) == 1 || Call(x, base, __imp__sub_82A2F998, type) ||
      Call(x, base, __imp__sub_82A2FA98, type))
    return;
  static std::mt19937 s_random{std::random_device{}()};
  if (int32_t(std::uniform_int_distribution<int>(0, 99)(s_random)) >= chance)
    return;
  const auto team_of = [&](u32 id) {
    for (u32 k = 0; k < places; ++k)
      if (bd::mem::load<u32>(record + 40 + k * 32) == id)
        return int(bd::mem::load<u32>(record + 44 + k * 32));
    return -1;
  };
  for (u32 t = 0; t < 4; ++t) {
    const u32 title = bd::mem::load<u32>(booker + 4 + t * 4);
    if (title >= 23)
      continue;
    const u32 champ = Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;
    const int team = champ < 512 ? team_of(champ) : -1;
    if (team < 0)
      continue;
    if (Call(x, base, __imp__sub_82A39CE8, title)) {  // a tag title: both champions, one other team
      const u32 partner = Call(x, base, __imp__sub_82A39FC8, title, 1, 1) & 0xFFFF;
      std::set<int> teams;
      for (u32 k = 0; k < places; ++k)
        teams.insert(int(bd::mem::load<u32>(record + 44 + k * 32)));
      if (partner >= 512 || team_of(partner) != team || teams.size() != 2 || places != 4)
        continue;
    }
    Call(x, base, __imp__sub_826D4DD8, entry, 1);
    bd::mem::store<u8>(entry + 1, u8(title));
    g_defense_card = reinterpret_cast<const void *>(uintptr_t(booker));
    BD_INFO("[univers] title defense: match {} of the card is now title {}'s (champion {})", i,
            title, champ);
    return;
  }
}

// The special matches' own names on MATCH CARDS and before the match (2.0, asked by the user 2026-12-25: they were all
// "INTERPROMOTIONAL MATCH", the card entry's header 13): sub_825569B8(screen, elements, entry, row) writes a row's header
// into screen + 1024 + row * 181 (181 bytes, which its element shows). A title match keeps its title's name.
std::string SpecialMatchName(const PPCContext &in, u8 *base, u32 entry) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  if (!Enabled() || !entry || bd::mem::load<u32>(kInUniverseFlag) != 1 || Call(x, base, __imp__sub_826D4DC8, entry))
    return {};
  const u32 type = bd::mem::load<u8>(entry);
  const u32 e = Call(x, base, __imp__sub_82A2F998, type)      ? 0
                : Call(x, base, __imp__sub_82A2FA98, type)      ? 1
                : Call(x, base, __imp__sub_82A2FA18, type) == 1 ? 2
                                                                : 3;
  if (e == 3)
    return {};
  static const char *const kNames[3] = {"MONEY IN THE BANK", "ELIMINATION CHAMBER", "ROYAL RUMBLE"};
  static const char *const kWomen[5][2] = {
      {"WOMEN'S ", ""}, {"", " F\xC3\x89MININ"}, {"", " DER DAMEN"}, {"", " FEMENINO"}, {"", " FEMMINILE"}};
  const u32 first = bd::mem::load<u16>(entry + 16);
  static const char *const kMen[5][2] = {
      {"MEN'S ", ""}, {"", " MASCULIN"}, {"", " DER HERREN"}, {"", " MASCULINO"}, {"", " MASCHILE"}};
  if (first < 512 && Call(x, base, __imp__sub_82A32DB8, first))
    return std::string(kWomen[CurrentLang()][0]) + kNames[e] + kWomen[CurrentLang()][1];
  // (the briefcases' two men's matches: whose it is)
  if (e == 0 && TwoBriefcases() && first < 512) {
    const u32 brand = Call(x, base, __imp__sub_826D2B50, first), n = std::min<u32>(bd::mem::load<u8>(entry + 2), 7);
    bool one = brand < 2;
    for (u32 p = 1; p < n && one; ++p)
      if (const u32 id = bd::mem::load<u16>(entry + 16 + p * 12); id < 512)
        one = Call(x, base, __imp__sub_826D2B50, id) == brand;
    if (one)
      return std::string(brand ? "SMACKDOWN " : "RAW ") + kNames[0];
  }
  // (the men's alone: "MEN'S" only when the women have theirs too, the user 2026-12-25)
  if (first < 512 && SpecialCount(e + 1, true) > 0)
    return std::string(kMen[CurrentLang()][0]) + kNames[e] + kMen[CurrentLang()][1];
  return kNames[e];
}
REX_EXTERN(__imp__sub_825569B8);
extern "C" REX_FUNC(sub_825569B8) {
  const PPCContext in = ctx;
  __imp__sub_825569B8(ctx, base);
  if (in.r6.u32 >= 8)
    return;
  const std::string name = SpecialMatchName(in, base, in.r5.u32);
  if (name.empty())
    return;
  const u32 text = in.r3.u32 + 1024 + in.r6.u32 * 181;
  std::memset(bd::mem::at<char>(text), 0, 181);
  std::memcpy(bd::mem::at<char>(text), name.data(), std::min<size_t>(name.size(), 180));
}

// The same before the match (sub_824FF9A0: + 1820 the header's text number, 0 none, + 1828 its text, 181 bytes; the
// entry is the one whose header it asks at 0x824FFAFC).
REX_EXTERN(__imp__sub_826D4CB8);  // a card entry's header (+6)
REX_EXTERN(__imp__sub_824FF9A0);
thread_local u32 t_header_entry = 0;
extern "C" REX_FUNC(sub_826D4CB8) {
  if (u32(ctx.lr) == 0x824FFB00)
    t_header_entry = ctx.r3.u32;
  __imp__sub_826D4CB8(ctx, base);
}
extern "C" REX_FUNC(sub_824FF9A0) {
  const PPCContext in = ctx;
  t_header_entry = 0;
  __imp__sub_824FF9A0(ctx, base);
  const u32 at = ctx.r3.u32, entry = std::exchange(t_header_entry, 0);
  if (!entry || !at || !bd::mem::load<u32>(at + 1820))
    return;
  const std::string name = SpecialMatchName(in, base, entry);
  if (name.empty())
    return;
  std::memset(bd::mem::at<char>(at + 1828), 0, 181);
  std::memcpy(bd::mem::at<char>(at + 1828), name.data(), std::min<size_t>(name.size(), 180));
  BD_INFO("[univers] special matches: before the match, \"{}\"", name);
}

// MATCH CARDS shows a title match only by the show's match-up picture behind the portraits (element
// 23, hidden for other matches, sub_82554B68(C): C+552 the row, C+3248 + row * 104 its copy of the
// card entry, layout C+292, element 30 the header: the match type's name, 27400 + type). After it,
// a title match's header becomes the title's name (sub_826D2C30), as the game names title matches
// elsewhere: a defense of ours (or the game's) is seen at once.
REX_EXTERN(__imp__sub_82554B68);
extern "C" REX_FUNC(sub_82554B68) {
  const PPCContext in = ctx;
  const u32 c = ctx.r3.u32;
  __imp__sub_82554B68(ctx, base);
  if (!Enabled() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 row = bd::mem::load<u32>(c + 552);
  if (row >= 8)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x200) & ~0xFu;
  const u32 copy = c + 3248 + row * 104;
  // a header text of ours left from another row (the game writes it only when the cursor moves):
  // the game's own back (the match type's name, 27400 + type)
  static u32 s_ours[2 + kEvents + 3] = {};  // (the last two: a tournament's header, a women's Royal Rumble's)
  if (const u32 layout0 = bd::mem::load<u32>(c + 292)) {
    const u32 header0 = Call(x, base, __imp__sub_824C5458, layout0, 30);
    const u32 shown = header0 ? bd::mem::load<u32>(header0 + 200) : 0;
    if (shown && std::find(std::begin(s_ours), std::end(s_ours), shown) != std::end(s_ours))
      if (const u32 game = GameText(x, base, 27400 + bd::mem::load<u8>(copy)))
        bd::mem::store<u32>(header0 + 200, game);
  }
  // (2.0) a women's Royal Rumble: "10-WOMAN ROYAL RUMBLE" (the game's "10-MAN...", the same in every language)
  if (const u32 type = bd::mem::load<u8>(copy); type >= 20 && type <= 22) {
    const u32 first = bd::mem::load<u16>(copy + 16), layout = bd::mem::load<u32>(c + 292);
    const u32 header = layout && first < 512 && Call(x, base, __imp__sub_82A32DB8, first)
                           ? Call(x, base, __imp__sub_824C5458, layout, 30)
                           : 0;
    static u32 s_text = 0;
    if (header && !s_text)
      s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(96, 0x10);
    if (header && s_text) {
      const std::string h = fmt::format("{}0-WOMAN ROYAL RUMBLE", type - 19);
      std::memset(bd::mem::at<char>(s_text), 0, 96);
      std::memcpy(bd::mem::at<char>(s_text), h.data(), h.size());
      bd::mem::store<u32>(header + 200, s_text);
      s_ours[2 + kEvents + 2] = s_text;
      bd::mem::store<u32>(header + 228, bd::mem::load<u32>(header + 228) & ~0x10u);
      return;
    }
  }
  // (2.0) a tournament's match (a bracket's: King of the Ring, a vacant title's): "KING OF THE RING: SEMI-FINAL"...
  if (bd::mem::load<u8>(copy + 6) >= 1 && bd::mem::load<u8>(copy + 6) <= 9 &&
      bd::mem::load<u8>(copy + 16 + 6) != 1 && bd::mem::load<u8>(copy + 16 + 12 + 6) != 1 &&
      !Call(x, base, __imp__sub_826D4DC8, copy) && Call(x, base, __imp__sub_826D4F90, copy) == 2) {
    const u32 out = x.r1.u32 + 0x100;
    Call(x, base, __imp__sub_826D4958, copy, out, 0);
    const u32 a = bd::mem::load<u16>(out);
    Call(x, base, __imp__sub_826D4958, copy, out, 1);
    const u32 b = bd::mem::load<u16>(out);
    const u32 u = Call(x, base, __imp__sub_82683A30, 0);
    const u32 layout = bd::mem::load<u32>(c + 292);
    const std::string h = u && a < 512 && b < 512 ? BracketHeader(x, base, a, b, bd::mem::load<u32>(u + kUniverseDay))
                                                  : std::string();
    if (!h.empty() && layout)
      if (const u32 header = Call(x, base, __imp__sub_824C5458, layout, 30)) {
        static u32 s_text = 0;
        if (!s_text)
          s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(96, 0x10);
        if (s_text) {
          std::memset(bd::mem::at<char>(s_text), 0, 96);
          std::memcpy(bd::mem::at<char>(s_text), h.data(), std::min<size_t>(h.size(), 95));
          bd::mem::store<u32>(header + 200, s_text);
          s_ours[2 + kEvents + 1] = s_text;
          bd::mem::store<u32>(header + 228, bd::mem::load<u32>(header + 228) & ~0x10u);
          return;
        }
      }
  }
  // ("ultimate" Universe) a singles match between rivals: "RIVALRY MATCH" (as WWE 2K14's header)
  // (not over another header than MATCH #n / MAIN EVENT, entry +6 1-9; not when a place is a hidden "???", entry
  // place +6 = 1: it would give the mystery away)
  if ((UltimateHeaderOn() || UltimateTournamentsOn()) && bd::mem::load<u8>(copy + 6) >= 1 &&
      bd::mem::load<u8>(copy + 6) <= 9 &&
      bd::mem::load<u8>(copy + 16 + 6) != 1 && bd::mem::load<u8>(copy + 16 + 12 + 6) != 1 &&
      !Call(x, base, __imp__sub_826D4DC8, copy) && Call(x, base, __imp__sub_826D4F90, copy) == 2) {
    const u32 out = x.r1.u32 + 0x100;
    Call(x, base, __imp__sub_826D4958, copy, out, 0);
    const u32 a = bd::mem::load<u16>(out);
    Call(x, base, __imp__sub_826D4958, copy, out, 1);
    const u32 b = bd::mem::load<u16>(out);
    const u32 u = Call(x, base, __imp__sub_82683A30, 0);
    const bool qualifier = REXCVAR_GET(wwe12_universe_qualifiers) && u &&
                           PendingQualifier(a, b, bd::mem::load<u32>(u + kUniverseDay) / 336);
    const u32 layout = bd::mem::load<u32>(c + 292);
    const bool semi = !qualifier && u && a < 512 && b < 512 &&
                      UltimateTourneySemi(x, base, a, b, bd::mem::load<u32>(u + kUniverseDay));
    if (!qualifier && layout && a < 512 && b < 512 && (semi || UltimateRivalryHeader(x, base, a, b)))
      if (const u32 header = Call(x, base, __imp__sub_824C5458, layout, 30)) {
        static const char *const kSemi[5] = {"TOURNAMENT SEMI-FINAL", "TOURNOI : DEMI-FINALE", "TURNIER: HALBFINALE",
                                             "TORNEO: SEMIFINAL", "TORNEO: SEMIFINALE"};
        static const char *const kRivalryOnly[5] = {"RIVALRY MATCH", "MATCH DE RIVALIT\xC3\x89",
                                                    "RIVALIT\xC3\x84TS-MATCH", "COMBATE DE RIVALIDAD",
                                                    "INCONTRO DI RIVALIT\xC3\x80"};
        const char *const *kRivalry = semi ? kSemi : kRivalryOnly;
        static u32 s_text = 0;
        if (!s_text)
          s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(96, 0x10);
        if (s_text) {
          const char *t = kRivalry[CurrentLang()];
          std::memset(bd::mem::at<char>(s_text), 0, 96);
          std::memcpy(bd::mem::at<char>(s_text), t, std::min<size_t>(std::strlen(t), 95));
          bd::mem::store<u32>(header + 200, s_text);
          s_ours[1] = s_text;
          bd::mem::store<u32>(header + 228, bd::mem::load<u32>(header + 228) & ~0x10u);
          return;
        }
      }
  }
  if (REXCVAR_GET(wwe12_universe_qualifiers) && !Call(x, base, __imp__sub_826D4DC8, copy) &&
      Call(x, base, __imp__sub_826D4F90, copy) == 2) {
    const u32 out = x.r1.u32 + 0x100;
    Call(x, base, __imp__sub_826D4958, copy, out, 0);
    const u32 a = bd::mem::load<u16>(out);
    Call(x, base, __imp__sub_826D4958, copy, out, 1);
    const u32 b = bd::mem::load<u16>(out);
    const u32 u = Call(x, base, __imp__sub_82683A30, 0);
    if (u)
      g_qual_today = bd::mem::load<u32>(u + kUniverseDay);
    const u32 event = u ? PendingQualifier(a, b, g_qual_today / 336) : 0;
    const u32 layout = bd::mem::load<u32>(c + 292);
    const u32 header = event && layout ? Call(x, base, __imp__sub_824C5458, layout, 30) : 0;
    if (header) {
      static u32 s_at[kEvents + 1] = {};
      if (!s_at[event])
        s_at[event] = REX_KERNEL_MEMORY()->SystemHeapAlloc(96, 0x10);
      if (s_at[event]) {
        const char *t = kQualEvents[event].qualifying[CurrentLang()];
        std::memset(bd::mem::at<char>(s_at[event]), 0, 96);
        std::memcpy(bd::mem::at<char>(s_at[event]), t, std::min<size_t>(std::strlen(t), 95));
        bd::mem::store<u32>(header + 200, s_at[event]);
        s_ours[2 + event] = s_at[event];
        bd::mem::store<u32>(header + 228, bd::mem::load<u32>(header + 228) & ~0x10u);
      }
    }
    return;
  }
  if (!Call(x, base, __imp__sub_826D4DC8, copy))
    return;
  const u32 title = bd::mem::load<u8>(copy + 1);
  const u32 layout = bd::mem::load<u32>(c + 292);
  const u32 header = title < 23 && layout ? Call(x, base, __imp__sub_824C5458, layout, 30) : 0;
  const u32 name = header ? Call(x, base, __imp__sub_826D2C30, title) : 0;
  if (!name)
    return;
  s_ours[0] = name;
  bd::mem::store<u32>(header + 200, name);
  bd::mem::store<u32>(header + 228, bd::mem::load<u32>(header + 228) & ~0x10u);
}

REX_EXTERN(__imp__sub_826E2340);  // availability set: take a Superstar out (set, id)
extern "C" REX_FUNC(sub_826E2340) {
  if (ctx.lr == 0x826EB8B4 && t_weekly_card && ctx.r4.u32 < 373) {
    const u32 flag = bd::mem::load<u32>(ctx.r3.u32 + 4 * ctx.r4.u32);
    if (flag)
      t_rested.push_back({ctx.r3.u32, ctx.r4.u32, flag});
  }
  __imp__sub_826E2340(ctx, base);
}

REX_EXTERN(__imp__sub_826EAAF8);  // a booked match record: valid (1)
REX_EXTERN(__imp__sub_826F09D0);  // card rule 22: repair an invalid match (entry, record)
static bool SmartRepair(const PPCContext &in, u8 *base);  // (below, with the rivalries)
extern "C" REX_FUNC(sub_826F09D0) {
  const PPCContext in = ctx;
  if (SmartRepair(in, base))
    return;
  __imp__sub_826F09D0(ctx, base);
  const u32 entry = in.r4.u32 ? in.r3.u32 : 0, record = in.r4.u32;
  if (!t_weekly_card || t_rested.empty() || !entry || !record)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  if (Call(x, base, __imp__sub_826EAAF8, record) == 1)
    return;
  // the Superstars on this card (the booker's 8 records: booker + 20 + j * 1320, +16 places, +40 + 32p the ids)
  const u32 index = bd::mem::load<u32>(entry + 8);
  if (index >= 8)
    return;
  const u32 booker = record - 20 - index * 1320;
  std::set<u32> on_card;
  for (u32 j = 0; j < 8; ++j) {
    const u32 r = booker + 20 + j * 1320;
    if (bd::mem::load<u32>(r) == 119)
      continue;
    const u32 places = std::min<u32>(bd::mem::load<u32>(r + 16), 40);
    for (u32 p = 0; p < places; ++p)
      on_card.insert(bd::mem::load<u32>(r + 40 + 32 * p));
  }
  u32 back = 0;
  for (const Rested &r : t_rested)
    if (!on_card.count(r.id) && !bd::mem::load<u32>(r.set + 4 * r.id)) {
      bd::mem::store<u32>(r.set + 4 * r.id, r.flag);
      ++back;
    }
  PPCContext again = in;
  __imp__sub_826F09D0(again, base);
  const bool ok = Call(x, base, __imp__sub_826EAAF8, record) == 1;
  for (const Rested &r : t_rested)  // the ones not picked rest again
    if (!on_card.count(r.id) && bd::mem::load<u32>(r.set + 4 * r.id))
      bd::mem::store<u32>(r.set + 4 * r.id, 0);
  BD_INFO("[univers] matches: match {} had nobody free, {} rested Superstar(s) allowed back: {}", index, back,
          ok ? "booked" : "still dropped");
}

// ---- a brand's night (2.0, lot 2b) ----------------------------------------------------------------------------------
//
// Kaiko's ThirdBrandNight (SvR 2011 PC port; idea: BryanCisf's Universe mod), rewritten for WWE '12's booker, MIT
// licence: "Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors".
// RAW's booker has booked the night (its records booker + 20 + i * 1320, before they are written to the card): every
// person is replaced by a member of the show's brand - a woman by a woman, a tag team's two by two of one of the
// brand's teams when one is free -, nobody twice, not a team mate as an opponent when possible; the lists start further
// on each week. Titles and #1 contender's stakes are taken off (the brand has no titles). Not enough members left for
// a match: a one on one of two free ones, else the game's match stays (logged). Fewer than 8 members: the whole card
// stays the game's. A match already played or edited by the player (card entry +3 == 2, copied by the job into its
// record when the day is booked again) stays, and its people are not taken.
std::set<u32> Champions() {
  std::set<u32> champions;
  for (u32 t = 0; t < kTitleCount; ++t)
    for (const u32 place : {0u, 2u})  // (a tag title: two)
      if (const u32 id = bd::mem::load<u16>(kUniverseTitles + t * 4 + place); id < 373)
        champions.insert(id);
  return champions;
}

// EDIT BRAND's ADD (sub_8258B5F0(editor): +292 = 1 the list is up, +300 the brand; the chosen ones' brand is written
// there without a check): a champion does not join a brand without titles, he keeps his own - Kaiko's rule (SvR 2011
// PC port: "vacate or move it first", and a champion's brand changed by anything else is put back).
REX_EXTERN(__imp__sub_8258B5F0);
extern "C" REX_FUNC(sub_8258B5F0) {
  const PPCContext in = ctx;
  const u32 editor = ctx.r3.u32;
  std::vector<std::pair<u32, u32>> before;  // champion, brand
  if (Enabled() && REXCVAR_GET(wwe12_universe_third_brand) && bd::mem::load<u32>(kInUniverseFlag) == 1 &&
      bd::mem::load<u32>(editor + 292) == 1) {
    const u32 to = bd::mem::load<u32>(editor + 300);
    if (std::find(std::begin(kOwnBrands), std::end(kOwnBrands), to) != std::end(kOwnBrands)) {
      PPCContext x = in;
      x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
      const u32 u = UniverseBlock(x, base);
      for (const u32 id : Champions())
        if (!u || ChampionElsewhere(u, id, to))
          before.push_back({id, Call(x, base, __imp__sub_826D2B50, id)});
    }
  }
  __imp__sub_8258B5F0(ctx, base);
  if (before.empty())
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (const auto &[id, brand] : before)
    if (const u32 now = Call(x, base, __imp__sub_826D2B50, id); now != brand) {
      Call(x, base, __imp__sub_826D3DC0, id, brand);
      BD_INFO("[univers] third brand: {} holds a title, stays in brand {} (not moved to {}): vacate it first", id,
              brand, now);
    }
}

REX_EXTERN(__imp__sub_82A3CA40);  // team n's record (n < 70), 0 if none
REX_EXTERN(__imp__sub_82A3CF90);  // a Superstar's team record (id, 512, 512), 0 if none
REX_EXTERN(__imp__sub_826D0B90);  // the day's card: number of entries (view)
REX_EXTERN(__imp__sub_826D08A8);  // the day's card: entry i's place (view, i)
REX_EXTERN(__imp__sub_826D0930);  // the day's card: entry i (view, i)
void RecastBrandNight(const PPCContext &in, u8 *base, BrandNight &night) {
  night.recast = 0;
  night.defenses.clear();
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0), booker = night.booker;
  if (!u)
    return;
  const std::string brand = BrandName(u, night.brand);
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), week = day / 7;
  std::vector<u32> men, women;
  BrandMembers(x, base, u, night.brand, true, men, women);
  {  // (a champion - of RAW's or SmackDown's title - defends it there: not on this night)
    const std::set<u32> champions = Champions();
    // (wwe12_universe_brand_titles: the brand's own champions wrestle here)
    const auto holds = [&](u32 id) { return champions.count(id) != 0 && ChampionElsewhere(u, id, night.brand); };
    std::erase_if(men, holds);
    std::erase_if(women, holds);
  }
  const size_t members = men.size() + women.size();
  if (members < kBrandNightMembers) {
    BD_INFO("[univers] third brand: {}'s night (show {}, day {}): {} members fit, 8 needed: the game's card stays",
            brand, night.show, day, members);
    return;
  }
  // the matches kept as they are (played, or the player's)
  std::set<u32> kept, used;
  bool defended = false;  // (a title match among them)
  if (bd::mem::load<u32>(booker + 11132) == 1) {
    const u32 view = x.r1.u32 + 0x800;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D0B90, view), 8);
    for (u32 k = 0; k < n; ++k) {
      const u32 place = Call(x, base, __imp__sub_826D08A8, view, k), e = Call(x, base, __imp__sub_826D0930, view, k);
      if (e && place < 8 && bd::mem::load<u8>(e + 3) == 2) {
        kept.insert(place);
        defended = defended || Call(x, base, __imp__sub_826D4DC8, e) != 0;
      }
    }
    Call(x, base, __imp__sub_826CE098, view);
  }
  const auto record = [&](u32 k) { return booker + 20 + k * 1320; };
  const auto places_of = [&](u32 r) { return std::min<u32>(bd::mem::load<u32>(r + 16), 40); };
  for (const u32 k : kept)
    for (u32 p = 0; p < places_of(record(k)); ++p)
      used.insert(bd::mem::load<u32>(record(k) + 40 + 32 * p));
  if (!men.empty())
    std::rotate(men.begin(), men.begin() + week * 3 % men.size(), men.end());
  if (!women.empty())
    std::rotate(women.begin(), women.begin() + week * 2 % women.size(), women.end());
  const auto is_woman = [&](u32 id) { return id < 373 && Call(x, base, __imp__sub_82A32DB8, id) != 0; };
  const auto mates = [&](u32 a, u32 b) {
    const u32 ta = Call(x, base, __imp__sub_82A3CF90, a, 512, 512);
    return ta && ta == Call(x, base, __imp__sub_82A3CF90, b, 512, 512);
  };
  // the next free member, not a team mate of `against` if there is another
  const auto take = [&](bool woman, u32 against) -> u32 {
    for (const bool strict : {true, false})
      for (const u32 id : woman ? women : men)
        if (!used.count(id) && (!strict || against >= 512 || !mates(against, id))) {
          used.insert(id);
          return id;
        }
    return 512;
  };
  const auto team = [&](bool woman, u32 &a, u32 &b) {
    const std::vector<u32> &pool = woman ? women : men;
    for (u32 n = 0; n < 70; ++n) {
      const u32 t = Call(x, base, __imp__sub_82A3CA40, (n + week) % 70);
      const u32 count = t ? bd::mem::load<u16>(t) : 0;
      if (count < 2 || count > 5)
        continue;
      std::vector<u32> free;
      for (u32 m = 0; m < count; ++m) {
        const u32 id = bd::mem::load<u16>(t + 2 + 2 * m);
        if (std::find(pool.begin(), pool.end(), id) != pool.end() && !used.count(id))
          free.push_back(id);
      }
      if (free.size() >= 2) {
        a = free[0], b = free[1];
        used.insert(a), used.insert(b);
        return true;
      }
    }
    return false;
  };
  // the match taken off its stakes, as the game's own repair leaves a plain one (sub_826F09D0)
  const auto plain = [&](u32 r, u32 i) {
    const bool stakes = bd::mem::load<u32>(r + 12) || bd::mem::load<u8>(r + 36) == 10 || bd::mem::load<u32>(r + 28) ||
                        bd::mem::load<u32>(r + 24);
    bd::mem::store<u32>(r + 4, 255);
    bd::mem::store<u32>(r + 12, 0);
    bd::mem::store<u32>(r + 24, 0);  // (WrestleMania build)
    bd::mem::store<u32>(r + 28, 0);  // (a rivalry's match)
    bd::mem::store<u32>(r + 32, 0);
    if (stakes) {
      bd::mem::store<u8>(r + 36, u8(i + 1));
      bd::mem::store<u8>(r + 37, 0);
    }
    return stakes;
  };
  const auto person = [&](u32 r, u32 p, u32 id) {
    const u32 at = r + 40 + 32 * p;
    if (bd::mem::load<u32>(at) != id) {
      bd::mem::store<u32>(at, id);
      bd::mem::store<u8>(at + 21, 0);  // (the replaced one's own marks)
      bd::mem::store<u32>(at + 24, 0);
      bd::mem::store<u32>(at + 28, 0);
    }
  };
  std::vector<u32> todo;
  for (u32 i = 0; i < 8; ++i)
    if (!kept.count(i) && bd::mem::load<u32>(record(i)) < 119 && places_of(record(i)) >= 2 &&
        Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u32>(record(i))) != 1)
      todo.push_back(i);
  // the game's plain one on one, as its repair makes one
  const auto one_on_one = [&](u32 r, u32 i, u32 places, u32 a, u32 b) {
    plain(r, i);
    bd::mem::store<u32>(r, 0);
    bd::mem::store<u32>(r + 16, 2);
    bd::mem::store<u32>(r + 20, 1);
    for (u32 p = 0; p < places; ++p) {
      const u32 at = r + 40 + 32 * p;
      bd::mem::store<u32>(at, p == 0 ? a : p == 1 ? b : 512);
      bd::mem::store<u32>(at + 4, p < 2 ? p : ~0u);
      bd::mem::store<u32>(at + 8, p < 2 ? 0 : ~0u);
      bd::mem::store<u32>(at + 12, p < 2 ? 0 : 14);
      bd::mem::store<u32>(at + 16, 0);
      bd::mem::store<u8>(at + 20, 255);
      bd::mem::store<u8>(at + 21, 0);
      bd::mem::store<u16>(at + 22, 0);
      bd::mem::store<u32>(at + 24, 0);
      bd::mem::store<u32>(at + 28, 0);
    }
  };
  // one of the brand's titles at stake (the oldest defense first, four weeks apart): the last match, or for a tag title
  // the last one of two teams
  // (at the brand's own PPV: all it can, the major one last)
  const bool ppv = night.show >= 10;
  const u32 title_show = ppv ? OwnBrandShow(u, night.brand) : night.show;
  std::set<u32> done;  // (its titles seen)
  if (ppv)
    for (auto it = todo.begin(); it != todo.end();) {  // the game's match for one of them (sub_826EEC10 below): kept
      const u32 r = record(*it), title = bd::mem::load<u32>(r + 4);
      bool ours = title < 23 && bd::mem::load<u32>(r + 8) == 1 && BrandHasTitle(u, night.brand, title);
      for (u32 p = 0; ours && p < places_of(r); ++p) {
        const u32 id = bd::mem::load<u32>(r + 40 + 32 * p);
        ours = id < 373 && !used.count(id) && Call(x, base, __imp__sub_826D2B50, id) == night.brand;
      }
      if (!ours) {
        ++it;
        continue;
      }
      for (u32 p = 0; p < places_of(r); ++p)
        used.insert(bd::mem::load<u32>(r + 40 + 32 * p));
      BD_INFO("[univers] brand titles: {}'s PPV, match {} is title {}'s already", brand, *it, title);
      done.insert(title);
      it = todo.erase(it);
    }
  for (u32 turn = 0; BrandTitlesOn() && !defended && title_show < 10 && !todo.empty() && turn < (ppv ? 4u : 1u); ++turn) {
    u32 teams = 8;
    for (const u32 i : todo) {
      const u32 r = record(i);
      u32 sides[2] = {0, 0};
      bool two = places_of(r) == 4;
      for (u32 p = 0; two && p < 4; ++p) {
        const u32 side = bd::mem::load<u32>(r + 44 + 32 * p);
        two = side < 2 && int32_t(bd::mem::load<u32>(r + 52 + 32 * p)) <= 0;
        if (two)
          ++sides[side];
      }
      if (two && sides[0] == 2)
        teams = i;
    }
    std::vector<u32> fit = men;
    fit.insert(fit.end(), women.begin(), women.end());
    BrandDefense d;
    if (!PickBrandDefense(x, base, u, title_show, fit, used, teams < 8, ppv, done, d))
      break;
    done.insert(d.title);
    {
      const bool tag = d.champion[1] < 512;
      const u32 i = tag ? teams : todo.back(), r = record(i), places = places_of(r);
      std::vector<u32> old(1320 / 4);
      for (u32 o = 0; o < 1320; o += 4)
        old[o / 4] = bd::mem::load<u32>(r + o);
      if (tag) {
        plain(r, i);
        u32 next[2] = {0, 0};
        for (u32 p = 0; p < 4; ++p) {
          const u32 side = bd::mem::load<u32>(r + 44 + 32 * p);
          person(r, p, side == 0 ? d.champion[next[0]++] : d.contender[next[1]++]);
        }
      } else {
        one_on_one(r, i, places, d.champion[0], d.contender[0]);
      }
      if (Call(x, base, __imp__sub_826EAAF8, r) == 1) {
        bd::mem::store<u32>(r + 8, 1);
        night.recast |= 1u << i;
        night.defenses[i] = d.title;
        for (const u32 id : {d.champion[0], d.champion[1], d.contender[0], d.contender[1]})
          if (id < 512)
            used.insert(id);
        std::erase(todo, i);
        BD_INFO("[univers] brand titles: {}'s night, match {} is for title {}: {} / {} against {} / {}", brand, i, d.title,
                d.champion[0], d.champion[1], d.contender[0], d.contender[1]);
      } else {
        for (u32 o = 0; o < 1320; o += 4)
          bd::mem::store<u32>(r + o, old[o / 4]);
        BD_INFO("[univers] brand titles: {}'s night, title {}'s match not valid", brand, d.title);
      }
    }
  }
  for (const u32 i : todo) {
    const u32 r = record(i), places = places_of(r);
    std::vector<u32> old(1320 / 4);
    for (u32 o = 0; o < 1320; o += 4)
      old[o / 4] = bd::mem::load<u32>(r + o);
    const auto back = [&] {
      for (u32 o = 0; o < 1320; o += 4)
        bd::mem::store<u32>(r + o, old[o / 4]);
    };
    const std::set<u32> used_before = used;
    std::vector<u32> was(places), side(places), now(places, 512);
    bool managers = false;
    std::string names_was, names_now;
    for (u32 p = 0; p < places; ++p) {
      was[p] = bd::mem::load<u32>(r + 40 + 32 * p), side[p] = bd::mem::load<u32>(r + 44 + 32 * p);
      managers = managers || int32_t(bd::mem::load<u32>(r + 52 + 32 * p)) > 0;
      names_was += fmt::format(" {}", was[p]);
    }
    bool women_match = false;  // (a place left empty by the game: as the others)
    for (const u32 id : was)
      women_match = women_match || is_woman(id);
    const auto woman_at = [&](u32 p) { return was[p] < 373 ? is_woman(was[p]) : women_match; };
    // (managers: the match becomes a one on one below, the members are for the ring; at the brand's PPV, a big match
    // that would leave the next ones without members too)
    bool whole = !managers;
    if (ppv) {
      const auto left = [&](const std::vector<u32> &pool) {
        return size_t(std::count_if(pool.begin(), pool.end(), [&](u32 id) { return !used.count(id); }));
      };
      const size_t after = size_t(std::count_if(todo.begin(), todo.end(), [&](u32 j) { return j > i; }));
      whole = whole && (places == 2 || left(men) + left(women) >= places + 2 * after);
    }
    if (whole && places == 4 && std::count(side.begin(), side.end(), side[0]) == 2)
      for (u32 first = 0; first < 4; ++first) {
        u32 other = first + 1;
        while (other < 4 && side[other] != side[first])
          ++other;
        u32 a = 512, b = 512;
        if (other < 4 && woman_at(first) == woman_at(other) && team(woman_at(first), a, b))
          now[first] = a, now[other] = b;
      }
    for (u32 p = 0; whole && p < places; ++p)
      if (now[p] >= 512) {
        u32 against = 512;
        for (u32 q = 0; q < p; ++q)
          if (side[q] != side[p])
            against = now[q];
        now[p] = take(woman_at(p), against);
        whole = now[p] < 512;
      }
    if (whole) {
      const bool stakes = plain(r, i);
      for (u32 p = 0; p < places; ++p) {
        person(r, p, now[p]);
        names_now += fmt::format(" {}", now[p]);
      }
      if (Call(x, base, __imp__sub_826EAAF8, r) == 1) {
        bd::mem::store<u32>(r + 8, 1);
        night.recast |= 1u << i;
        BD_INFO("[univers] third brand: {}'s night, match {} (type {}):{} ->{}{}", brand, i, bd::mem::load<u32>(r),
                names_was, names_now, stakes ? " (its stakes taken off)" : "");
        continue;
      }
      back();
    }
    // a one on one of two free members (the game's plain match, as its repair makes one): of the same kind, else of
    // the other one (WWE '12 only: the brand often has no women)
    used = used_before;
    bool made = false;
    for (const bool woman : {women_match, !women_match}) {
      const u32 a = take(woman, 512), b = a < 512 ? take(woman, a) : 512;
      if (b < 512) {
        one_on_one(r, i, places, a, b);
        if (Call(x, base, __imp__sub_826EAAF8, r) == 1) {
          bd::mem::store<u32>(r + 8, 1);
          night.recast |= 1u << i;
          made = true;
          BD_INFO("[univers] third brand: {}'s night, match {}:{} -> {} {} (a one on one of its {})", brand, i,
                  names_was, a, b, woman ? "women" : "men");
          break;
        }
        back();
      }
      used = used_before;
    }
    if (!made)
      BD_INFO("[univers] third brand: {}'s night, match {}: not enough members left, the game's stays ({}): other "
              "brands' people on it", brand, i, names_was);
  }
  BD_INFO("[univers] third brand: {}'s night (show {}, day {}): {} of {} matches re-cast with its {} members ({} kept: "
          "played or edited)", brand, night.show, day, std::popcount(night.recast), todo.size() + night.defenses.size(), members, kept.size());
}

// The weekly card made (sub_826EB510(booker), the booker's records at +20 + j * 1320): with our number, how many
// matches are valid (sub_826EAAF8), logged to check the number of matches per show without opening every card.
REX_EXTERN(__imp__sub_826EB510);
static void CardMade(const PPCContext &in, u8 *base);
static thread_local u32 t_card_job = 0;  // the booker whose card this thread makes
static thread_local std::set<u32> t_card_families;  // the kinds of stipulations its weekly matches were given
extern "C" REX_FUNC(sub_826EB510) {
  const PPCContext in = ctx;
  t_rested.clear();
  {  // (a weekly booker: its number read again below by the game; a PPV's: none of ours)
    const u32 v = bd::mem::try_load<u32>(in.r3.u32);
    if (v != kBookerRaw && v != kBookerSmackDown && v != kBookerSuperstars)
      t_weekly_matches = t_weekly_card = t_weekly_women = 0;
  }
  t_card_job = in.r3.u32;
  t_card_families.clear();
  __imp__sub_826EB510(ctx, base);
  t_card_job = 0;
}
// Its last loop (sub_826EAAF8 on each record, lr 0x826EBBE0), just before its "done" (booker + 10580): our changes were
// made after that, and the game could delete the booker meanwhile (test of 2026-12-24: 8203E7AC, "0 of 4 valid").
extern "C" REX_FUNC(sub_826EAAF8) {
  if (ctx.lr == 0x826EBBE0 && t_card_job && ctx.r3.u32 == t_card_job + 20) {
    PPCContext in = ctx;
    in.r3.u64 = t_card_job;
    t_card_job = 0;
    CardMade(in, base);
  }
  __imp__sub_826EAAF8(ctx, base);
}
static void CardMade(const PPCContext &in, u8 *base) {
  if (in.r3.u32 && BrandTitlesOn() && bd::mem::try_load<u32>(in.r3.u32) == kBookerPpv &&
      bd::mem::load<u32>(kInUniverseFlag) == 1) {  // (a PPV hosted by a brand of its own)
    g_brand_night = {};
    PPCContext y = in;
    y.r1.u32 = (y.r1.u32 - 0x400) & ~0xFu;
    const u32 u = UniverseBlock(y, base), ppv = bd::mem::load<u32>(in.r3.u32 + 11136);
    if (const u32 b = u ? PpvBrand(u, ppv) : kNoBrand; b != kNoBrand) {
      g_brand_night.booker = in.r3.u32, g_brand_night.show = ppv, g_brand_night.brand = b;
      BD_INFO("[univers] brand titles: PPV {} is {}'s", ppv, BrandName(u, b));
    }
  }
  if (in.r3.u32 && g_brand_night.booker == in.r3.u32)
    RecastBrandNight(in, base, g_brand_night);
  const u32 booker = in.r3.u32, n = t_weekly_card;
  if (!n || !booker)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  u32 valid = 0;
  for (u32 j = 0; j < n && j < 8; ++j)
    valid += Call(x, base, __imp__sub_826EAAF8, booker + 20 + j * 1320) == 1;
  // (why a card stays short: the brands of the roster in use and of the rested ones, RAW / SmackDown / other)
  u32 roster[3] = {}, rested[3] = {};
  for (u32 id = 0; id < 373; ++id)
    if (Call(x, base, __imp__sub_826D3218, id, 1))
      ++roster[std::min<u32>(Call(x, base, __imp__sub_826D2B50, id), 2)];
  for (const Rested &r : t_rested)
    ++rested[std::min<u32>(Call(x, base, __imp__sub_826D2B50, r.id), 2)];
  BD_INFO("[univers] matches: card of {:08X}: {} of {} valid ({} Superstar(s) resting: {}/{}/{} RAW/SD/other; "
          "roster {}/{}/{})",
          bd::mem::load<u32>(booker), valid, n, t_rested.size(), rested[0], rested[1], rested[2], roster[0],
          roster[1], roster[2]);
}

// ---- Draft news (asked by the user, 2026-11-06) ------------------------------------------------------------------
//
// The draft moves Superstars between RAW and SmackDown without a news: simulating the draft show, nobody knew who
// went where. (Read around sub_826C0910, "Draft Event Success": no brand changed there.) So the brand of
// every roster place (sub_82A33440(k), its record sub_82684910(id) +27) is kept, and compared after each match result
// (sub_826C8690) and when the Universe menu opens, only on a draft day (sub_826CD010(view, day), the day of
// sub_826CC618(view)) or just after one: each Superstar moved to RAW / SmackDown gets a news (type 5, +14 = 0x52,
// +15 the brand; our texts while drawn). A brand changed in the menus on another day gives none.
REXCVAR_DEFINE_BOOL(wwe12_universe_draft_news, true, "WWE12",
                    "Universe: a news for each Superstar the draft moves to RAW or SmackDown (false = 1.0: none).");
REX_EXTERN(__imp__sub_82A33440);  // roster place -> Superstar
REX_EXTERN(__imp__sub_826CD010);  // Universe view: a draft that day? (view, day)
REX_EXTERN(__imp__sub_826CC618);  // Universe view: today

namespace {
std::map<u32, u8> g_brands;      // the brands last seen
bool g_brands_draft = false;     // ... seen on a draft day

std::map<u32, u8> RosterBrands(const PPCContext &x, u8 *base) {
  std::map<u32, u8> out;
  for (u32 k = 0; k < kRosterPlaces; ++k) {
    const u32 id = Call(x, base, __imp__sub_82A33440, k) & 0xFFFF;
    if (id >= 512)
      continue;
    if (const u32 rec = Call(x, base, __imp__sub_82684910, id))
      out[id] = bd::mem::load<u8>(rec + 27);
  }
  return out;
}

void DraftCheck(const PPCContext &in, u8 *base) {
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_draft_news) || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 view = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 day = Call(x, base, __imp__sub_826CC618, view);
  const bool draft = Call(x, base, __imp__sub_826CD010, view, day) == 1;
  Call(x, base, __imp__sub_826CE098, view);
  auto now = RosterBrands(x, base);
  if (!g_brands.empty() && (draft || g_brands_draft)) {
    u32 moved = 0;
    for (const auto &[id, brand] : now) {
      const auto it = g_brands.find(id);
      if (it == g_brands.end() || it->second == brand || brand > 1)
        continue;
      QueueNews(kDraftEvent + brand, kNewsQualified, id);
      BD_INFO("[univers] draft: Superstar {} moved from brand {} to {}: news queued", id, it->second, brand);
      ++moved;
    }
    BD_INFO("[univers] draft day {}: {} Superstar(s) moved", day, moved);
  }
  g_brands = std::move(now);
  g_brands_draft = draft;
}
}  // namespace

// ---- Dev: the Universe's scenes (wwe12_universe_scene_probe, docs/univers.md §44) ---------------------------------
//
// To tie a WCID scene record (wuniData.pac: 4 lists of 564-byte records, list base + 8 + n * 564; +2 its number, +468
// a u16 of 32100+...) to the act played and its /EVPx/NNNN script: sub_826DC408(buf, list, n) queues a record (its
// return), sub_826BCD40 picks the interference's kind (manager *0x83231548: +5052 on, +5056 the interferer, +5064 the
// kind), sub_826BF660 fills its roles, sub_826DF6D8 starts a cut scene. With wwe12_game_log (acts) and wwe12_dir_log
// (the scripts read) on as well.
REXCVAR_DEFINE_BOOL(wwe12_universe_scene_probe, false, "WWE12",
                    "Dev: log the Universe's scene records queued, the interference's kind and the cut scenes started.");
REX_EXTERN(__imp__sub_826DC408);
REX_EXTERN(__imp__sub_826BCD40);
REX_EXTERN(__imp__sub_826BF660);
REX_EXTERN(__imp__sub_826DF6D8);
REX_EXTERN(__imp__sub_826D66F0);  // WCID: a list's base

extern "C" REX_FUNC(sub_826DC408) {
  const u32 buf = ctx.r3.u32, list = ctx.r4.u32, n = ctx.r5.u32;
  const PPCContext in = ctx;
  __imp__sub_826DC408(ctx, base);
  if (!REXCVAR_GET(wwe12_universe_scene_probe))
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 lb = Call(x, base, __imp__sub_826D66F0, list);
  u32 id = 0, v468 = 0;
  if (lb && n < bd::mem::load<u16>(lb + 4)) {
    const u32 rec = lb + 8 + n * 564;
    id = bd::mem::load<u16>(rec + 2);
    v468 = bd::mem::load<u16>(rec + 468);
  }
  BD_INFO("[univers] scene probe: WCID list {} n {} (record id {}, +468 {}) -> {} (buf {:08X}, from {:08X})", list, n,
          id, v468, ctx.r3.u32, buf, u32(in.lr));
}

extern "C" REX_FUNC(sub_826BCD40) {
  const u32 from = u32(ctx.lr);
  InterferenceKindBegin();  // (the interference's type chosen by the player)
  __imp__sub_826BCD40(ctx, base);
  InterferenceKindEnd();
  if (!REXCVAR_GET(wwe12_universe_scene_probe))
    return;
  const u32 mgr = bd::mem::try_load<u32>(0x83231548);
  if (mgr)
    BD_INFO("[univers] scene probe: interference on {} by {} kind {} (from {:08X})", bd::mem::load<u32>(mgr + 5052),
            bd::mem::load<u32>(mgr + 5056), bd::mem::load<u32>(mgr + 5064), from);
}

extern "C" REX_FUNC(sub_826BF660) {
  const PPCContext in = ctx;
  __imp__sub_826BF660(ctx, base);
  if (REXCVAR_GET(wwe12_universe_scene_probe))
    BD_INFO("[univers] scene probe: roles of {:08X} filled (r4 {:08X} r5 {:08X} r6 {:08X}) -> {}", in.r3.u32, in.r4.u32,
            in.r5.u32, in.r6.u32, ctx.r3.u32);
}

extern "C" REX_FUNC(sub_826DF6D8) {
  static u32 s_last[3] = {};  // (called every frame while it waits: logged when it changes)
  const u32 now[3] = {ctx.r3.u32, ctx.r4.u32, u32(ctx.lr)};
  if (REXCVAR_GET(wwe12_universe_scene_probe) && std::memcmp(now, s_last, sizeof now) != 0 &&
      (std::memcpy(s_last, now, sizeof now), true))
    BD_INFO("[univers] scene probe: cut scene start r3 {:08X} r4 {:08X} r5 {:08X} r6 {:08X} (from {:08X})", ctx.r3.u32,
            ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, u32(ctx.lr));
  __imp__sub_826DF6D8(ctx, base);
}

// ---- Dev: the match setup's cut scene request table (docs/univers.md §44) ------------------------------------------
//
// T = *(0x8317C84C) + 7984 + 960: u32 count, then 16 entries of 144 bytes {+0 kind, +4 aux, +8 u32 scene[16], +72 cast
// [6] (0xC800 none), +96 role [6], +120 [6]}. The game's helpers fill the entry at index count (sub_82694D58(T, kind),
// sub_82694D98(T, i, scene), sub_82694DC0(T, i, id, role, x)) then count it (sub_82694E28). sub_828D2660(player, kind)
// copies one kind's entries into the scene player. wwe12_universe_scene_table_probe logs both; with
// wwe12_universe_scene_inject = N, an interference (sub_826BB878) also asks scene N, kind 9, with the interferer as
// role 0 - the experiment of §44 (does a Create a Story scene play in a Universe match?).
REXCVAR_DEFINE_BOOL(wwe12_universe_scene_table_probe, false, "WWE12",
                    "Dev: log the match setup's cut scene requests (written and read).");
REXCVAR_DEFINE_INT32(wwe12_universe_scene_inject, 0, "WWE12",
                     "Dev: with an interference in a Universe match, also ask this cut scene (0 = off).");
REX_EXTERN(__imp__sub_828D2660);
REX_EXTERN(__imp__sub_82694E28);
REX_EXTERN(__imp__sub_826BB878);
REX_EXTERN(__imp__sub_82694D58);
REX_EXTERN(__imp__sub_82694D98);
REX_EXTERN(__imp__sub_82694DC0);
REX_EXTERN(__imp__sub_82694D78);  // cut scene request: aux (the stage)
REX_EXTERN(__imp__sub_82A342B0);  // a cast id for a cut scene (id, 0, 1)

static u32 SceneTable() {
  const u32 p = bd::mem::try_load<u32>(0x8317C84C);
  return p ? p + 7984 + 960 : 0;
}

static void LogSceneTable(const char *why) {
  const u32 t = SceneTable();
  if (!t)
    return;
  const u32 n = std::min<u32>(bd::mem::load<u32>(t), 16);
  for (u32 i = 0; i < n; ++i) {
    const u32 e = t + 4 + i * 144;
    std::string sc, cast;
    for (u32 k = 0; k < 4; ++k)
      sc += fmt::format(" {}", int32_t(bd::mem::load<u32>(e + 8 + k * 4)));
    for (u32 k = 0; k < 6; ++k)
      cast += fmt::format(" {:X}/{}", bd::mem::load<u32>(e + 72 + k * 4), int32_t(bd::mem::load<u32>(e + 96 + k * 4)));
    BD_INFO("[univers] scene table ({}): entry {} kind {} aux {:08X} scenes{} cast{}", why, i, bd::mem::load<u32>(e),
            bd::mem::load<u32>(e + 4), sc, cast);
  }
}

static u32 g_inject_who = 512;  // an interference's interferer, waiting for the next table read (the experiment)
static u32 g_saved_mode[2] = {~0u, ~0u};  // the setup's +12456 / +12460 while our scene plays in Create a Story's mode
REXCVAR_DEFINE_BOOL(wwe12_universe_scene_inject_mode, false, "WWE12",
                    "Dev: our injected cut scene plays in Create a Story's mode (setup +12456 = 2, +12460 = 4) until the "
                    "match's next table read.");

extern "C" REX_FUNC(sub_828D2660) {
  // (the experiment, 2nd try: the table was emptied between the interference and the match, and a Universe match only
  // reads kinds 1, 8, 10, 11 - test of 2026-11-13: the entry goes in right before the first read, with its kind)
  const int32_t inject = REXCVAR_GET(wwe12_universe_scene_inject);
  constexpr u32 kSetupMode = 0x8317C850;  // sub_8267CF38()
  if (g_saved_mode[0] != ~0u && ctx.r4.u32 != 1) {  // (the next read after ours: the Universe's mode back)
    bd::mem::store<u32>(kSetupMode + 12456, g_saved_mode[0]);
    bd::mem::store<u32>(kSetupMode + 12460, g_saved_mode[1]);
    BD_INFO("[univers] scene table: Universe mode back ({}, {})", g_saved_mode[0], g_saved_mode[1]);
    g_saved_mode[0] = g_saved_mode[1] = ~0u;
  }
  if (inject > 0 && g_inject_who < 512) {
    // (test of 2026-11-13: a Create a Story scene reads its table with the setup's +12456 = 2, +12460 = 4; the Universe
    // has 3 and 0)
    if (REXCVAR_GET(wwe12_universe_scene_inject_mode)) {
      g_saved_mode[0] = bd::mem::load<u32>(kSetupMode + 12456);
      g_saved_mode[1] = bd::mem::load<u32>(kSetupMode + 12460);
      bd::mem::store<u32>(kSetupMode + 12456, 2);
      bd::mem::store<u32>(kSetupMode + 12460, 4);
      BD_INFO("[univers] scene table: Create a Story mode for our scene (was {}, {})", g_saved_mode[0], g_saved_mode[1]);
    }
    const u32 t = SceneTable();
    if (t && bd::mem::load<u32>(t) < 16) {
      PPCContext x = ctx;
      x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
      // (as Create a Story's own request, sub_8275A958: aux = the stage, the 6 roles i with x = -1, each cast an
      // encoded id from sub_82A342B0(id, 0, 1) - 512 gives 0xC800 - not a raw number; 1st try froze, 2026-11-13)
      Call(x, base, __imp__sub_82694D58, t, ctx.r4.u32);
      Call(x, base, __imp__sub_82694D98, t, 0, u32(inject));
      Call(x, base, __imp__sub_82694D78, t, g_universe_stage);
      for (u32 role = 0; role < 6; ++role) {
        const u32 cast = Call(x, base, __imp__sub_82A342B0, role == 0 ? g_inject_who : 512, 0, 1);
        Call(x, base, __imp__sub_82694DC0, t, role, cast, role, 0xFFFFFFFFu);
      }
      Call(x, base, __imp__sub_82694E28, t);
      BD_INFO("[univers] scene table: scene {} asked for kind {} with {}", inject, ctx.r4.u32, g_inject_who);
    }
    g_inject_who = 512;
  }
  if (REXCVAR_GET(wwe12_universe_scene_table_probe)) {
    // (the match setup G = sub_8267CF38() = 0x8317C850: +12456 / +12460 its mode - Universe 0, Create a Story tests 4 -
    // and the bytes Create a Story's request sets, +321..+325, +331; to compare a Create a Story scene with ours)
    constexpr u32 kSetup = 0x8317C850;
    std::string cas;
    for (u32 o : {321u, 322u, 323u, 324u, 325u, 331u})
      cas += fmt::format(" +{}={}", o, bd::mem::load<u8>(kSetup + o));
    BD_INFO("[univers] scene table: read for kind {} (from {:08X}) | setup +12456={} +12460={}{}", ctx.r4.u32,
            u32(ctx.lr), bd::mem::load<u32>(kSetup + 12456), bd::mem::load<u32>(kSetup + 12460), cas);
    LogSceneTable("read");
  }
  __imp__sub_828D2660(ctx, base);
}

extern "C" REX_FUNC(sub_82694E28) {
  if (REXCVAR_GET(wwe12_universe_scene_table_probe))
    BD_INFO("[univers] scene table: entry {} added (from {:08X})", bd::mem::load<u32>(ctx.r3.u32), u32(ctx.lr));
  __imp__sub_82694E28(ctx, base);
}

extern "C" REX_FUNC(sub_826BB878) {
  const PPCContext in = ctx;
  __imp__sub_826BB878(ctx, base);
  if (REXCVAR_GET(wwe12_universe_scene_inject) > 0) {
    g_inject_who = in.r4.u32;
    BD_INFO("[univers] scene table: interference by {}: a scene will be asked at the next read", g_inject_who);
  }
}

// ---- Dev: a 4th weekly show (NXT idea, 1.4 list) ------------------------------------------------------------------
//
// The game has 10 weekly show records (U + 27360 + k * 984, k 0-9; +832 the name, +927 the show, +929 + b its brands)
// but only shows 0-2 are scheduled. Its booker factory sub_826EB218 gives show 0 and shows 3-9 the RAW booker
// (sub_826F1950), 1 SmackDown's (sub_826F1998), 2 Superstars' (sub_826F19E8), 10-22 the PPV one. With
// wwe12_universe_show3_day = d (1 = Monday ... 6 = Saturday), an empty weekday d gets show 3 when the Universe menu
// opens, and the 10 weekly records are logged: does the game make a card for it, and what does it show?
REXCVAR_DEFINE_INT32(wwe12_universe_show3_day, 0, "WWE12",
                     "Dev: put the weekly show 3 on this weekday (1 Monday .. 6 Saturday, 0 = off) to see what the game "
                     "does with a 4th show.");
void Show3Experiment(u32 u) {
  // (2.0, PPV themes to come: once per session, the 23 show records' match templates - table +900, group +902 - and
  // flags +928, bit 0x40 = the booker reads +900 / +902 (sub_826F1F00, sub_826CBE50), else the month's default)
  static bool s_records_logged = false;
  if (u && !s_records_logged) {
    s_records_logged = true;
    std::string line;
    for (u32 k = 0; k < 23; ++k) {
      const u32 r = u + kShowRecords + k * kShowRecordSize;
      line += fmt::format(" {}:{}/{:04X}/{:02X}", k, bd::mem::load<u16>(r + 900), bd::mem::load<u16>(r + 902),
                          bd::mem::load<u8>(r + 928));
    }
    BD_INFO("[univers] show records (show:table/group/flags):{}", line);
  }
  const int32_t d = REXCVAR_GET(wwe12_universe_show3_day);
  if (!u || d < 1 || d > 6)
    return;
  static bool s_logged = false;
  if (!s_logged) {
    s_logged = true;
    for (u32 k = 0; k < 10; ++k) {
      const u32 r = u + 27360 + k * 984;
      std::string brands;
      for (u32 b = 0; b < 13; ++b)
        brands += bd::mem::load<u8>(r + 929 + b) ? fmt::format(" {}", b) : "";
      const char *n = bd::mem::try_at<const char>(r + 832);
      BD_INFO("[univers] show {}: name '{}' +927={} brands{} +896 logo {} +897 matchup {} +928 {:02X}", k,
              n ? std::string(n, strnlen(n, 31)) : "?", bd::mem::load<u8>(r + 927), brands, bd::mem::load<u8>(r + 896),
              bd::mem::load<u8>(r + 897), bd::mem::load<u8>(r + 928));
    }
  }
  const u32 at = u + 0xDE00 + u32(d - 1);
  if (bd::mem::load<u8>(at) == 0xFF) {
    bd::mem::store<u8>(at, 3);
    BD_INFO("[univers] show 3 put on weekday {}", d);
  }
}

// ---- Dev: Universe acts (UN00) swapped, first step towards other games' scenes (docs/univers.md section 44) ----------
//
// The acts of pac/m.pac ZMOT/UN00 are read once per match; at the end of the read sub_824868F8(reader) registers each
// one in the motion manager *(0x8317B870): bank = sub_8246E8C8(manager, act, r20, r22) (manager + 16 * index), act
// record = sub_8246E000(bank, act) (12 bytes: +0 u16 the act, +2 u16 blocks, +4 their table, +8 the data), filled by
// sub_82486648. The UN00 reader has genre 1 (reader +60, sub_82486470). With wwe12_universe_act_swap_from = A and _to =
// B, act A's record takes B's (+2..+11) right after the registration: when the game plays A it should play B. A test
// of the way a scene can be put in (an existing number reused), before converting SvR 2011's.
REXCVAR_DEFINE_INT32(wwe12_universe_act_swap_from, 0, "WWE12",
                     "Dev: Universe act (32100-32468) that plays another one (wwe12_universe_act_swap_to); 1 = every act with as "
                     "many blocks; 0 = off.");
REXCVAR_DEFINE_INT32(wwe12_universe_act_swap_to, 0, "WWE12", "Dev: the act played instead (see _from).");
// Dev (tests): a Universe match always plays its scenes (the roll of each scene record, sub_826D28D0(percent) called
// from sub_826D9978 at 0x826D9AEC, made a success).
REXCVAR_DEFINE_BOOL(wwe12_universe_always_scenes, false, "WWE12",
                    "Dev: every Universe match plays its scenes (for tests of added scenes).");
REX_EXTERN(__imp__sub_826D28D0);
extern "C" REX_FUNC(sub_826D28D0) {
  const u32 from = u32(ctx.lr);
  __imp__sub_826D28D0(ctx, base);
  if (from == 0x826D9AF0 && REXCVAR_GET(wwe12_universe_always_scenes) && ctx.r3.u32 != 1) {
    ctx.r3.u64 = 1;
    BD_INFO("[univers] always scenes: a scene's roll made a success");
  }
}
// (the UN00 reader being run; dev log: what a genre-1 reader registers, the first ids once per reader)
thread_local u32 t_act_reader = 0, t_act_logged = 0;
// ---- More Universe scenes: other games' scenes played at random among the game's own (user's 1.4 list) -------------
//
// Scenes converted to WWE '12 acts (tools/dev/svr_scene_convert.cpp: SvR 2011's UNVS scenes) are files
// <user data>/universe_scenes/<act>.bin (an unpacked act record). When the match's reader registers one of the game's
// acts (sub_82486648(record, unpacked data), UN00 = acts 32000-32999), the data is, by chance, one of ours of the same
// list (the act's hundreds: 321xx, 322xx, 323xx, 324xx = the moment of the show) with the same roles (blocks y < 60):
// the game's own choice of moment and cast, another scene. Ours are copied once into the game's memory and kept.
REXCVAR_DEFINE_BOOL(wwe12_universe_more_scenes, false, "WWE12",
                    "Universe: other games' scenes (universe_scenes folder) played at random instead of the game's "
                    "(same moment, same number of Superstars). Experimental.");
REXCVAR_DEFINE_BOOL(wwe12_universe_more_scenes_any_act, false, "WWE12",
                    "Dev: an added scene may replace any act of its moment and roles (false: only the act it redoes; "
                    "another act places the Superstars elsewhere).");
REXCVAR_DEFINE_STRING(wwe12_universe_more_scenes_only, "", "WWE12",
                      "Dev: only the added scenes whose file name has this text (tests).");
REXCVAR_DEFINE_INT32(wwe12_universe_more_scenes_chance, 50, "WWE12",
                     "Universe: the chance (percent) that a scene of the game is replaced by an added one.");
namespace {
struct AddedScene {
  u32 act = 0, list = 0;
  u64 roles = 0;  // (RolesOf)
  std::string name;
  std::vector<u8> bytes;
};
struct PackedCopies {
  u32 bpe = 0, zlib = 0;
};
// the acts replaced by the reader being run, for their packed copies (sub_824868F8's hook)
thread_local std::vector<std::pair<u32, PackedCopies>> t_replaced;

// A "ZLIB" entry as the game's (m.pac: "ZLIB", u32 LE 0x1230, u32 LE packed size, u32 LE size, a zlib stream), the
// stream made of stored deflate blocks (no compression; the game only inflates it).
std::vector<u8> ZlibStored(const std::vector<u8> &raw) {
  std::vector<u8> z = {0x78, 0x01};
  size_t at = 0;
  do {
    const size_t n = std::min<size_t>(65535, raw.size() - at);
    const bool last = at + n >= raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(u8(n)), z.push_back(u8(n >> 8)), z.push_back(u8(~n)), z.push_back(u8(~n >> 8));
    z.insert(z.end(), raw.begin() + long(at), raw.begin() + long(at + n));
    at += n;
  } while (at < raw.size());
  u32 a = 1, b = 0;
  for (u8 c : raw)
    a = (a + c) % 65521, b = (b + a) % 65521;
  const u32 adler = (b << 16) | a;
  for (int i = 3; i >= 0; --i)
    z.push_back(u8(adler >> (8 * i)));
  std::vector<u8> out = {'Z', 'L', 'I', 'B'};
  for (u32 v : {0x1230u, u32(z.size()), u32(raw.size())})
    for (int i = 0; i < 4; ++i)
      out.push_back(u8(v >> (8 * i)));
  out.insert(out.end(), z.begin(), z.end());
  return out;
}
std::mutex g_added_lock;
std::vector<AddedScene> g_added;
bool g_added_loaded = false;

// an act record's roles: its blocks named %04d%04d with y < 60 (Superstars 0-5, objects above), as bits
template <class Name>
u64 RolesOf(u32 blocks, Name name_of) {
  u64 roles = 0;
  for (u32 i = 0; i < blocks && i < 64; ++i) {
    const std::string nm = name_of(i);
    const int y = nm.size() == 8 ? std::atoi(nm.substr(4).c_str()) : 99;
    if (y < 60)
      roles |= u64(1) << y;
  }
  return roles;
}

u32 Be32At(const u8 *p);
void LoadAddedScenes() {
  if (g_added_loaded)
    return;
  g_added_loaded = true;
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return;
  const std::filesystem::path dir = state->emulator()->user_data_root() / "universe_scenes";
  std::error_code ec;
  for (auto &e : std::filesystem::directory_iterator(dir, ec)) {
    if (e.path().extension() != ".bin")
      continue;
    std::ifstream f(e.path(), std::ios::binary);
    AddedScene sc;
    sc.bytes.assign(std::istreambuf_iterator<char>(f), {});
    sc.name = e.path().stem().string();
    sc.act = u32(std::atoi(sc.name.c_str()));
    if (sc.bytes.size() < 0x70 || sc.act < 32000 || sc.act > 32999)
      continue;
    const u8 *b = sc.bytes.data();
    const u32 n = (u32(b[0x48]) << 24) | (u32(b[0x49]) << 16) | (u32(b[0x4A]) << 8) | b[0x4B];
    if (0x70 + 0x28 * size_t(n) > sc.bytes.size())
      continue;
    // every block inside the file (a bad file must not make us, or the game, read past its end)
    bool inside = 0x70 + 0x28 * size_t(n) <= Be32At(b + 0x0C);
    for (u32 i = 0; inside && i < n; ++i) {
      const u8 *e = b + 0x70 + 0x28 * i;
      inside = size_t(Be32At(b + 0x0C)) + Be32At(e + 0x24) + size_t((e[2] << 8) | e[3]) * 32 <= sc.bytes.size();
    }
    if (!inside) {
      BD_WARN("[univers] added scene {}: a block out of the file, left out", sc.name);
      continue;
    }
    sc.roles = RolesOf(n, [&](u32 i) { return std::string((const char *)b + 0x70 + 0x28 * i + 4, 8); });
    sc.list = sc.act / 100 % 10;
    BD_INFO("[univers] added scene {}: list {}, roles {:X}, {} bytes", sc.name, sc.list, sc.roles, sc.bytes.size());
    g_added.push_back(std::move(sc));
  }
  BD_INFO("[univers] {} added scene(s) in {}", g_added.size(), dir.string());
}

// The data to register instead of the game's act `act` (data: its unpacked record), or 0.
u32 Be32At(const u8 *p) { return (u32(p[0]) << 24) | (u32(p[1]) << 16) | (u32(p[2]) << 8) | p[3]; }
void PutBe32At(u8 *p, u32 v) { p[0] = u8(v >> 24), p[1] = u8(v >> 16), p[2] = u8(v >> 8), p[3] = u8(v); }

// Our scene with the game's act's objects (blocks y 6-59: props, the referee...) added as they are: their motion is the
// game's scene's, our Superstars and cameras are ours. A record: header 0x70 (+0 0x50 + 0x28 n, +4 the blocks' size,
// +0x0C the first block, +0x48 n), the table (0x28 per block: +2 u16 size / 32, +4 the name, +0x24 the offset from the
// first block), the blocks (on 32-byte boundaries). The table is kept sorted by name, as the game's.
std::vector<u8> WithGameObjects(const std::vector<u8> &ours, u32 data) {
  const u8 *g = bd::mem::at<u8>(data);
  const u32 gn = Be32At(g + 0x48), gfirst = Be32At(g + 0x0C);
  const u32 on = Be32At(ours.data() + 0x48), ofirst = Be32At(ours.data() + 0x0C), obody = Be32At(ours.data() + 4);
  struct Ent {
    std::array<u8, 0x28> e;
    std::string name;
    const u8 *block;
    u32 size;
  };
  std::vector<Ent> ents;
  for (u32 i = 0; i < on; ++i) {
    Ent x;
    std::memcpy(x.e.data(), ours.data() + 0x70 + 0x28 * i, 0x28);
    x.name.assign((const char *)x.e.data() + 4, 8);
    x.block = ours.data() + ofirst + Be32At(x.e.data() + 0x24);
    x.size = u32((x.e[2] << 8) | x.e[3]) * 32;
    ents.push_back(x);
  }
  for (u32 i = 0; i < gn && i < 64; ++i) {
    Ent x;
    std::memcpy(x.e.data(), g + 0x70 + 0x28 * i, 0x28);
    x.name.assign((const char *)x.e.data() + 4, 8);
    const int y = std::atoi(x.name.substr(4).c_str());
    if (y < 6 || y >= 60)
      continue;
    x.block = g + gfirst + Be32At(x.e.data() + 0x24);
    x.size = u32((x.e[2] << 8) | x.e[3]) * 32;
    ents.push_back(x);
  }
  std::sort(ents.begin(), ents.end(), [](const Ent &a, const Ent &b) { return a.name < b.name; });
  const u32 n = u32(ents.size()), first = (0x70 + 0x28 * n + 0x1F) & ~0x1Fu;
  std::vector<u8> out(first, 0);
  std::memcpy(out.data(), ours.data(), 0x70);
  u32 body = 0;
  for (u32 i = 0; i < n; ++i) {
    PutBe32At(ents[i].e.data() + 0x24, body);
    std::memcpy(out.data() + 0x70 + 0x28 * i, ents[i].e.data(), 0x28);
    out.insert(out.end(), ents[i].block, ents[i].block + ents[i].size);
    body += ents[i].size;
  }
  PutBe32At(out.data(), 0x50 + 0x28 * n);
  PutBe32At(out.data() + 4, body);
  PutBe32At(out.data() + 0x0C, first);
  PutBe32At(out.data() + 0x48, n);
  (void)obody;
  return out;
}

u32 AddedSceneFor(const PPCContext &in, u8 *base, u32 act, u32 data) {
  if (!REXCVAR_GET(wwe12_universe_more_scenes) || act < 32000 || act > 32999 || !data)
    return 0;
  std::lock_guard<std::mutex> lock(g_added_lock);
  LoadAddedScenes();
  if (g_added.empty())
    return 0;
  const u32 n = bd::mem::try_load<u32>(data + 0x48);
  const u64 roles = RolesOf(n, [&](u32 i) {
    const char *c = bd::mem::try_at<const char>(data + 0x70 + 0x28 * i + 4);
    return c ? std::string(c, 8) : std::string();
  });
  // ours: the same Superstars (roles 0-5); the game's objects (6-59) are added to ours (WithGameObjects). And only a
  // scene made for THIS act (its file's number: WWE '13's remake of it): the game places the Superstars where this
  // act starts, another act's motion played from there was off (Morrison hitting the air far from The Miz, test of
  // 2026-11-13). wwe12_universe_more_scenes_any_act = true: any act of the same moment and roles (the first way).
  std::vector<AddedScene *> same;
  for (auto &sc : g_added)
    if (sc.list == act / 100 % 10 && sc.roles == (roles & 0x3F) && !(sc.roles & ~u64(0x3F)) &&
        (sc.act == act || REXCVAR_GET(wwe12_universe_more_scenes_any_act)) &&
        sc.name.find(REXCVAR_GET(wwe12_universe_more_scenes_only)) != std::string::npos)
      same.push_back(&sc);
  static std::mt19937 rng{std::random_device{}()};
  if (same.empty() || int(rng() % 100) >= REXCVAR_GET(wwe12_universe_more_scenes_chance)) {
    BD_INFO("[univers] scene: act {} (roles {:X}) kept ({} added of its kind)", act, roles, same.size());
    return 0;
  }
  AddedScene *sc = same[rng() % same.size()];
  // (scene, act) -> its copies in the guest's memory (unpacked, ZLIB), per scene AND act (the act's number is written
  // in the data, below). In the system heap, kept for the session: the game never frees them (the unpacked one is
  // only read by sub_82486648; the packed copies normally sit in the reader's pool, freed as a whole), so they can be
  // reused match after match - copies from the game's heap would be freed / reset with it (review of 2026-11-13).
  static std::map<std::pair<std::string, u32>, std::array<u32, 2>> s_copies;
  const bool merged = (roles & ~u64(0x3F)) != 0;
  u32 &guest = s_copies[{sc->name, act}][0];
  u32 &guest_zlib = s_copies[{sc->name, act}][1];
  if (!guest || !guest_zlib) {
    std::vector<u8> bytes = merged ? WithGameObjects(sc->bytes, data) : sc->bytes;
    // The act's number is the record's group name (+0x4C, text): the game keys every block of the registered record
    // by it (sub_82486648 -> sub_8246FC70: {atoi(+0x4C), x, y}) and looks the played act up by it (sub_8246E900): ours
    // carried their own number, every lookup missed and the scene was skipped (no "Act=" posted, 2026-11-13).
    std::fill(bytes.begin() + 0x4C, bytes.begin() + 0x5C, u8(0));
    const std::string num = std::to_string(act);
    std::memcpy(bytes.data() + 0x4C, num.data(), num.size());
    const std::vector<u8> zl = ZlibStored(bytes);
    if (!guest)
      guest = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(bytes.size()), 0x20);
    if (!guest_zlib)
      guest_zlib = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(zl.size()), 0x20);
    if (!guest || !guest_zlib)
      return 0;
    std::memcpy(bd::mem::at<u8>(guest), bytes.data(), bytes.size());
    std::memcpy(bd::mem::at<u8>(guest_zlib), zl.data(), zl.size());
  }
  (void)in, (void)base;
  t_replaced.push_back({act, {0, guest_zlib}});
  BD_INFO("[univers] scene: act {} (roles {:X}) plays the added scene {}{}", act, roles, sc->name,
          (roles & ~u64(0x3F)) ? " (with the act's objects)" : "");
  return guest;
}
}  // namespace

REX_EXTERN(__imp__sub_82486648);
extern "C" REX_FUNC(sub_82486648) {
  const u32 rec = ctx.r3.u32, data = ctx.r4.u32;
  if (t_act_reader)
    if (const u32 ours = AddedSceneFor(ctx, base, bd::mem::load<u16>(rec), data))
      ctx.r4.u64 = ours;
  __imp__sub_82486648(ctx, base);
  if (t_act_reader && REXCVAR_GET(wwe12_universe_act_swap_to) && t_act_logged < 12) {
    ++t_act_logged;
    BD_INFO("[univers] act reader {:08X}: record {:08X} id {} blocks {} data {:08X} (header {:08X} {:08X})", t_act_reader,
            rec, bd::mem::load<u16>(rec), bd::mem::load<u16>(rec + 2), data, bd::mem::try_load<u32>(data),
            bd::mem::try_load<u32>(data + 0x4C));
  }
}
REX_EXTERN(__imp__sub_824868F8);
REX_EXTERN(__imp__sub_8246E8C8);
REX_EXTERN(__imp__sub_8246E000);
REX_EXTERN(__imp__sub_8246E078);
REX_EXTERN(__imp__sub_8246E0F0);
extern "C" REX_FUNC(sub_824868F8) {
  const PPCContext in = ctx;
  const u32 reader = ctx.r3.u32;
  const u32 genre = bd::mem::try_load<u32>(reader + 60);
  t_act_reader = genre == 1 ? reader : 0;
  t_act_logged = 0;
  t_replaced.clear();
  __imp__sub_824868F8(ctx, base);
  t_act_reader = 0;
  // the game keeps a second copy of each act, packed as read (sub_8246E078 / sub_8246E0F0(bank, act): its pointer,
  // bank +4 / +8 arrays; filled after sub_82486648), and plays from it: ours there too (a stored BPE entry)
  if (!t_replaced.empty()) {
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const u32 manager = bd::mem::load<u32>(0x8317B870);
    for (auto [act, ours] : t_replaced) {
      const u32 bank = manager ? Call(x, base, __imp__sub_8246E8C8, manager, act, 0, 0xFF) : 0;
      if (!bank)
        continue;
      for (auto fn : {__imp__sub_8246E078, __imp__sub_8246E0F0}) {
        const u32 at = Call(x, base, fn, bank, act);
        const u32 was = at && at != 0x8317B874 ? bd::mem::try_load<u32>(at) : 0;
        if (!was)
          continue;
        // only the full act's copy ("ZLIB", the 2nd of a pair): the light one ("BPE ") is unpacked without a size check
        // (sub_827E1428) into a buffer made for the game's light copies (~4 KB): ours whole could overflow it; the game's
        // light copy is left (a record is rebuilt from the copy it unpacks: each stays consistent)
        const u32 magic = bd::mem::try_load<u32>(was);
        const u32 mine = magic == 0x5A4C4942 ? ours.zlib : 0;
        BD_INFO("[univers] scene: act {} packed copy {:08X} (magic {:08X}) -> ours {:08X}", act, was, magic, mine);
        if (mine)
          bd::mem::store<u32>(at, mine);
      }
    }
    t_replaced.clear();
  }
  const int32_t from = REXCVAR_GET(wwe12_universe_act_swap_from), to = REXCVAR_GET(wwe12_universe_act_swap_to);
  if (genre != 1 || !(from == 1 || (from >= 32000 && from <= 32999)) || to < 32000 || to > 32999 || from == to)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 manager = bd::mem::load<u32>(0x8317B870);
  if (!manager)
    return;
  const auto record = [&](u32 act) {
    const u32 bank = Call(x, base, __imp__sub_8246E8C8, manager, act, 0, 0xFF);
    const u32 r = bank ? Call(x, base, __imp__sub_8246E000, bank, act) : 0u;
    return r && bd::mem::load<u16>(r) == act ? r : 0u;
  };
  const u32 b = record(u32(to));
  if (!b) {
    BD_INFO("[univers] act swap: act {} not found", to);
    return;
  }
  const u32 blocks = bd::mem::load<u16>(b + 2);
  u32 done = 0;
  for (u32 act = from == 1 ? 32100 : u32(from); act <= (from == 1 ? 32499u : u32(from)); ++act) {
    const u32 a = act == u32(to) ? 0 : record(act);
    if (!a || (from == 1 && bd::mem::load<u16>(a + 2) != blocks))
      continue;  // (all: only the acts with as many blocks, the same cast and camera)
    bd::mem::store<u16>(a + 2, bd::mem::load<u16>(b + 2));
    bd::mem::store<u32>(a + 4, bd::mem::load<u32>(b + 4));
    bd::mem::store<u32>(a + 8, bd::mem::load<u32>(b + 8));
    ++done;
  }
  BD_INFO("[univers] act swap: {} act(s) now play {} ({} blocks, data {:08X})", done, to, blocks,
          bd::mem::load<u32>(b + 8));
}

// ---- "Ultimate" Universe: a less predictable Universe (user's wish, 2026-11-13; study: docs/univers.md section 46) ----
//
// One setting, wwe12_universe_chaos (0 = the game's Universe, 1 a little, 2 a lot, 3 madness), gives each twist its
// chance; each has its own setting too (-1 = the level's). Nothing changes with 0 (the default).
//  - cards: the weekly card layout (template group, record +902) drawn at random instead of the next one (sub_826CC020
//    does +902 += 1 modulo the table's groups: the 32 weekly layouts always came in the same order);
//  - stipulations: a normal match (category 1) of 1 / 4 / 8 / 9 places may become one of the game's own random
//    stipulations for that format (sub_826DC758: lists at 0x8203DC18 + format * 8, the ones its category 18 draws
//    from); never in a story's match;
//  - contenders: a ranking slot (template code 0 / 16, param n = the n-th of the title's ranking, 1 = the champion)
//    may take someone lower (n + 1..3) for this card (sub_826EF468, the template's param restored after);
//  - mystery: a non-title, non-story singles match may hide one of its Superstars as "???" (place +28 = 1, as the
//    game's mystery opponent, code 23) - with its news (CardNews);
//  - turns: after a match, a Superstar may turn (character record +29, the face / heel byte that the stories' effects
//    2 / 3 write; which value is a face is John Cena's), with the game's own news (type 9 Fan Favorite / 8 "Why %s
//    Why?");
//  - betrayals: after a lost tag match, a team may break up: the partners become rivals (sub_826CD7F0(view + 8, a, b,
//    -5), both ways), with the game's New Rivalry news (type 2);
//  - scenes: the game's own scenes play more often (their chance, sub_826CA4E8, times this %, kept under 100);
//  - stories: a second try at starting a story the same day (sub_826C83D8, called daily by sub_826C9018: the game
//    picks one of the possible stories at random, sub_826E9338, and starts it; 16 places).
// (wwe12_universe_chaos: with UNIVERSE OPTIONS, above)
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_cards, -1, "WWE12",
                     "Universe: % of weekly cards with a layout at random (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_stips, -1, "WWE12",
                     "Universe: % of normal matches given a stipulation (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_contenders, -1, "WWE12",
                     "Universe: % of ranking slots given someone lower (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_mystery, -1, "WWE12",
                     "Universe: % of singles matches with a mystery opponent (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_turns, -1, "WWE12",
                     "Universe: % of matches after which a Superstar turns (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_betrayals, -1, "WWE12",
                     "Universe: % of lost tag matches breaking the team up (-1 = the chaos level's).");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_scenes, -1, "WWE12",
                     "Universe: the game's scenes' chance times this % (100 = the game's; -1 = the chaos level's).");

REXCVAR_DEFINE_INT32(wwe12_universe_chaos_rivals, -1, "WWE12",
                     "Universe: % of singles matches given a rival as opponent (-1 = the chaos level's); with the "
                     "unpredictable Universe on, a show's singles match is not the same as last week's either.");
REXCVAR_DEFINE_INT32(wwe12_universe_chaos_stories, -1, "WWE12",
                     "Universe: % of days with a second try at starting a story (-1 = the chaos level's).");
REX_EXTERN(__imp__sub_826CC020);
REX_EXTERN(__imp__sub_826C83D8);
REX_EXTERN(__imp__sub_826D67A0);
REX_EXTERN(__imp__sub_826DC738);
REX_EXTERN(__imp__sub_826DC758);
REX_EXTERN(__imp__sub_826EF468);
REX_EXTERN(__imp__sub_826CA4E8);
REX_EXTERN(__imp__sub_82A32DB0);
REX_EXTERN(__imp__sub_826CD7F0);

namespace {
enum ChaosKind {
  kChaosCards, kChaosStips, kChaosContenders, kChaosMystery, kChaosTurns, kChaosBetrayals, kChaosScenes, kChaosStories,
  kChaosRivals
};
int ChaosPct(ChaosKind k) {
  static const int kLevels[4][9] = {{0, 0, 0, 0, 0, 0, 100, 0, 0},
                                    {35, 10, 15, 6, 3, 10, 150, 15, 30},
                                    {70, 20, 25, 12, 6, 20, 200, 30, 50},
                                    {100, 35, 40, 20, 12, 35, 300, 50, 70}};
  int own = -1;
  switch (k) {
    case kChaosCards: own = REXCVAR_GET(wwe12_universe_chaos_cards); break;
    case kChaosStips: own = REXCVAR_GET(wwe12_universe_chaos_stips); break;
    case kChaosContenders: own = REXCVAR_GET(wwe12_universe_chaos_contenders); break;
    case kChaosMystery: own = REXCVAR_GET(wwe12_universe_chaos_mystery); break;
    case kChaosTurns: own = REXCVAR_GET(wwe12_universe_chaos_turns); break;
    case kChaosBetrayals: own = REXCVAR_GET(wwe12_universe_chaos_betrayals); break;
    case kChaosScenes: own = REXCVAR_GET(wwe12_universe_chaos_scenes); break;
    case kChaosStories: own = REXCVAR_GET(wwe12_universe_chaos_stories); break;
    case kChaosRivals: own = REXCVAR_GET(wwe12_universe_chaos_rivals); break;
  }
  if (own >= 0)
    return own;
  const int level = std::clamp<int>(REXCVAR_GET(wwe12_universe_chaos), 0, 3);
  return kLevels[level][k];
}
std::mutex g_chaos_lock;
std::mt19937 g_chaos_rng{std::random_device{}()};
bool ChaosRoll(ChaosKind k) {
  const int p = ChaosPct(k);
  if (p <= 0)
    return false;
  std::lock_guard<std::mutex> lock(g_chaos_lock);
  return int(g_chaos_rng() % 100) < p;
}
u32 ChaosRand(u32 n) {
  std::lock_guard<std::mutex> lock(g_chaos_lock);
  return n ? u32(g_chaos_rng() % n) : 0;
}
}  // namespace

// cards: the next weekly layout at random (r3 -> the show's record: +902 its group, +900 its table)
extern "C" REX_FUNC(sub_826CC020) {
  const PPCContext in = ctx;
  const u32 rec = bd::mem::try_load<u32>(ctx.r3.u32);
  const u32 before = rec ? bd::mem::load<u16>(rec + 902) : 0;
  __imp__sub_826CC020(ctx, base);
  if (!rec || !ChaosRoll(kChaosCards))
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 tables = Call(x, base, __imp__sub_826D67A0, 0);
  const u32 count = tables ? Call(x, base, __imp__sub_826DC738, tables, bd::mem::load<u16>(rec + 900)) : 0;
  if (count < 3 || count > 64)
    return;
  u32 g = ChaosRand(count);
  for (int tries = 0; tries < 8 && (g == (before + 1) % count || g == before % count); ++tries)
    g = ChaosRand(count);  // (another than the game's next and the last)
  bd::mem::store<u16>(rec + 902, u16(g));
  BD_INFO("[univers] chaos: next card layout {} of {} (table {})", g, count, bd::mem::load<u16>(rec + 900));
}

// stipulations: sub_826DC758(category, format) -> the match type; only from the card call sub_826F15E8, not for a
// story's match (t_chaos_story, set by sub_826F15E8's hook: booker + 11100 + 4 i != -1)
thread_local bool t_chaos_story = false;
static u32 FamilyOf(u32 type);  // (a match type's kind, below)
extern "C" REX_FUNC(sub_826DC758) {
  const u32 cat = ctx.r3.u32, fmt = ctx.r4.u32, from = u32(ctx.lr);
  __imp__sub_826DC758(ctx, base);
  if (from == 0x826F1FA4) {  // (a PPV's: the match type the player gave a vacant title's match)
    const u32 title = std::exchange(t_card_title, 23);
    if (title < 23 && VacantTitlesOn() && bd::mem::load<u16>(kUniverseTitles + title * 4) == kNobody)
      if (const std::vector<u32> made = VacantMatch(title); made.size() >= 2 && made[0] == fmt) {
        ctx.r3.u64 = made[1];
        BD_INFO("[univers] titles: PPV card: the vacant title {}'s match is of type {}", title, made[1]);
        return;
      }
  }
  if (cat != 1 || (fmt != 1 && fmt != 4 && fmt != 8 && fmt != 9) || from < 0x826F15E8 || from >= 0x826F1950 ||
      t_chaos_story || !ChaosRoll(kChaosStips))
    return;
  const u32 list = bd::mem::load<u32>(0x8203DC18 + fmt * 8), n = bd::mem::load<u32>(0x8203DC18 + fmt * 8 + 4);
  if (!list || n < 2 || n > 16)
    return;
  const u32 normal = ctx.r3.u32;
  u32 type = normal;
  for (int tries = 0; tries < 8 && type == normal; ++tries) {
    type = bd::mem::load<u32>(list + 4 * ChaosRand(n));
    if (REXCVAR_GET(wwe12_universe_smart_booking) && t_card_families.count(FamilyOf(type)))
      type = normal;  // (that kind is on the card already)
  }
  if (type == normal)
    return;
  t_card_families.insert(FamilyOf(type));
  ctx.r3.u64 = type;
  BD_INFO("[univers] chaos: a match of format {} made type {} (was {})", fmt, type, normal);
}

// contenders: sub_826EF468(entry r3: +0 template, record r4, set r5, ...) reads the template's slots (+20 + 4 k:
// u8 code, u16 param at +2; 10 slots) of code 0 (r5 0) / 16 (r5 != 0). Only code 0 here: with r5 != 0 and r6 == 1 a
// code-16 slot is filled only when its param is 2 (a changed one would stay empty, review of 2026-11-13). The
// template is the game's shared data: changed and restored under a lock (two booking jobs would mix the restores).
std::mutex g_contender_lock;
extern "C" REX_FUNC(sub_826EF468) {
  const u32 entry = ctx.r3.u32, tpl = entry ? bd::mem::try_load<u32>(entry) : 0;
  // a vacant title (tournament on): its "champion" slot (code 0, param 1) asks the first free rank instead
  // (not with wwe12_universe_title_setup: the vacant title's ranking is there, its first is already rank 1)
  if (!ctx.r5.u32 && !REXCVAR_GET(wwe12_universe_title_setup) && tpl && UltimateVacantTitle(ctx, base, bd::mem::try_load<u32>(entry + 12))) {
    std::lock_guard<std::mutex> lock(g_contender_lock);
    std::set<u16> asked;
    for (u32 k = 0; k < 10; ++k)
      if (bd::mem::load<u8>(tpl + 20 + 4 * k) == 0)
        asked.insert(bd::mem::load<u16>(tpl + 20 + 4 * k + 2));
    std::vector<std::pair<u32, u16>> changed;
    const u32 context = bd::mem::try_load<u32>(entry + 40), vt = bd::mem::try_load<u32>(entry + 12);
    const u32 count = context && vt < 23 ? bd::mem::try_load<u32>(context + 1492 + 964 * vt + 960) : 0;
    for (u32 k = 0; k < 10; ++k) {
      const u32 slot = tpl + 20 + 4 * k;
      if (bd::mem::load<u8>(slot) != 0 || bd::mem::load<u16>(slot + 2) != 1)
        continue;
      u16 to = 2;
      while (asked.count(to) && to < 30)
        ++to;
      if (to > count)
        continue;  // (a rank the ranking hasn't: the place would stay empty, the match dropped)
      asked.insert(to);
      changed.push_back({slot + 2, 1});
      bd::mem::store<u16>(slot + 2, to);
      BD_INFO("[univers] tournament: vacant title {}: the champion's slot takes #{}", bd::mem::load<u32>(entry + 12), to);
    }
    __imp__sub_826EF468(ctx, base);
    for (auto [at, v] : changed)
      bd::mem::store<u16>(at, v);
    return;
  }
  if (ctx.r5.u32 || !tpl || bd::mem::try_load<u32>(entry + 28) != 0 || ChaosPct(kChaosContenders) <= 0) {
    __imp__sub_826EF468(ctx, base);  // (a story's match, set 16, or off: as the game)
    return;
  }
  std::lock_guard<std::mutex> lock(g_contender_lock);
  std::vector<std::pair<u32, u16>> changed;
  // one slot at most, to a rank the title's ranking has (context entry +40, title +12: its count at context + 1492 +
  // 964 * title + 960) and that no other ranking slot of the match asks: two slots on the same rank gave the same
  // Superstar twice, the match was dropped (a 2-match SmackDown, test of 2026-11-13)
  const u32 context = bd::mem::try_load<u32>(entry + 40), title = bd::mem::try_load<u32>(entry + 12);
  const u32 count = context && title < 23 ? bd::mem::try_load<u32>(context + 1492 + 964 * title + 960) : 0;
  std::set<u16> asked;
  for (u32 k = 0; k < 10; ++k)
    if (bd::mem::load<u8>(tpl + 20 + 4 * k) == 0)
      asked.insert(bd::mem::load<u16>(tpl + 20 + 4 * k + 2));
  for (u32 k = 0; k < 10 && changed.empty(); ++k) {
    const u32 slot = tpl + 20 + 4 * k;
    const u8 code = bd::mem::load<u8>(slot);
    const u16 param = bd::mem::load<u16>(slot + 2);
    if (code != 0 || param < 2 || param > 20 || !ChaosRoll(kChaosContenders))
      continue;
    const u16 to = u16(param + 1 + ChaosRand(3));
    if (to > count || to > 30 || asked.count(to))
      continue;
    changed.push_back({slot + 2, param});
    bd::mem::store<u16>(slot + 2, to);
    BD_INFO("[univers] chaos: ranking slot {} takes #{} instead of #{} (of {})", k, to, param, count);
  }
  __imp__sub_826EF468(ctx, base);
  for (auto [at, v] : changed)  // (the template is the game's data: back as it was)
    bd::mem::store<u16>(at, v);
}

// scenes: a scene's chance (sub_826CA4E8(record + 456, A's +29, B's +29) -> %, only the scene code calls it)
extern "C" REX_FUNC(sub_826CA4E8) {
  __imp__sub_826CA4E8(ctx, base);
  const int x = ChaosPct(kChaosScenes), p = int(ctx.r3.u32);
  if (x != 100 && p > 0 && p < 100)
    ctx.r3.u64 = u64(std::clamp(p * x / 100, 1, 99));
}

// ---- stories of one brand (1.6, issue #89 "pointless rivalries") ----------------------------------
//
// A story's roles (CastA-F) are filled by sub_826E86D0(this, role, conditions, cast), a search over each role's
// list of candidates (this + role * 1496, up to 374 ids, count at +1492): for each one, sub_826E7808(this, id,
// conditions + role * 8, cast) (its relation conditions), sub_826E7310 (already cast?), sub_826E7370 (put him),
// then the next role; up to 128 casts kept (this + 12048), one drawn by sub_826E9338. Nothing there reads a
// brand, so a story may join RAW and SmackDown Superstars, hence rivals of two brands. With
// wwe12_universe_same_brand_stories, a candidate of RAW or SmackDown is refused when a role already cast (cast: 6
// slots of 4 bytes, u16 id, 512 = empty; the roles after the current one are emptied on the way back,
// sub_826D52E8) is of the other one. Superstars of no brand (or another one) stay allowed. At worst fewer stories
// start ("StoryTemplate,None").
REX_EXTERN(__imp__sub_826E7808);
extern "C" REX_FUNC(sub_826E7808) {
  const u32 id = ctx.r4.u32, cast = ctx.r6.u32;
  __imp__sub_826E7808(ctx, base);
  if (!ctx.r3.u32 || !cast || !Enabled() || !REXCVAR_GET(wwe12_universe_same_brand_stories))
    return;
  const PPCContext x = ctx;
  const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
  if (brand > 1)
    return;
  for (u32 k = 0; k < 6; ++k) {
    const u32 other = bd::mem::load<u16>(cast + k * 4);
    if (other >= 512 || other == id)
      continue;
    const u32 b = Call(x, base, __imp__sub_826D2B50, other);
    if (b <= 1 && b != brand) {
      static std::atomic<u32> s_logged{0};
      if (s_logged.fetch_add(1, std::memory_order_relaxed) < 20)
        BD_INFO("[univers] same-brand stories: {} (brand {}) not cast with {} (brand {})", id, brand, other, b);
      ctx.r3.u64 = 0;
      return;
    }
  }
}

// ---- Royal Rumble mystery entrants (2.0) -------------------------------------------------------------------------
//
// With wwe12_universe_rumble_mystery = n (1-30), n entrants of the Royal Rumble still to play show as "???" on the
// Universe's screens until the match: picked among the card's own entrants (the line-up is the game's, nothing
// replaced; user's design of 2026-11-29), those of no weekly show first (the game keeps them 7 places), then the others
// in an order fixed by the card (a hash of id and the year, so the same ones from one visit to the next).
// Where the game reads them:
//  - The card's Rumble entry (104 bytes): +0 type, +2 places, +3 state (1 = to play), the entrants as 40 u16 at
//    +16 + 2 p, read by the place getter sub_826D4958 (no hidden flag for a Rumble: its +6 is always 0 there; we set it
//    for the mysteries).
//  - The screens' list goes through sub_826BE900 (ids only, no flag; user's test of 2026-11-29: no "???" with the flag
//    alone): the names are the game's sub_82A32618(id), answered "???" for a mystery when the caller is the Universe
//    menus' screen code (0x82550000-0x82560000) - each caller asking a mystery's name is logged once, to see which one
//    the list uses.
// 0 = the game's.

// A Superstar's brand is ticked on a weekly show (RAW, SmackDown, Superstars, NXT when on)
bool OnAWeeklyShow(PPCContext &x, u8 *base, u32 u, u32 id) {
  const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
  if (brand >= 13)
    return false;
  for (const u32 s : WeeklyShowList(u))
    if (bd::mem::load<u8>(u + kShowRecords + s * kShowRecordSize + 929 + brand) == 1)
      return true;
  return false;
}

std::mutex g_mystery_lock;
std::set<u32> g_mystery;   // (g_mystery_lock) the Rumble to play's mystery entrants
u64 g_mystery_key = 0;     // (g_mystery_lock) the card entry and its entrants they were picked from
std::set<u32> g_mystery_select;  // (g_mystery_lock) the same, picked again from the select's line-up (see below)
std::atomic<bool> g_mystery_any{false};  // g_mystery not empty (the record getters' probe: a fast way out)
REX_EXTERN(__imp__sub_82A32618);  // a Superstar's name (the game's own, not our hook)

// The mystery entrants of a Rumble card entry (to play), cached by its entrants.
// The mysteries among a Rumble's entrants: `want` of them - those in `first` (still there), then those of no weekly show,
// then the others, in an order fixed by the year (a hash of the id).
std::set<u32> PickMysteries(PPCContext &x, u8 *base, const std::vector<u32> &ids, int want, const std::set<u32> &first) {
  std::set<u32> chosen;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return chosen;
  const u32 year = bd::mem::load<u32>(u + kUniverseDay) / 336;
  struct Pick {
    u32 kept, order, hash, id;
  };
  std::vector<Pick> picks;
  for (const u32 id : ids)
    if (id < 512)
      picks.push_back({first.count(id) ? 0u : 1u, OnAWeeklyShow(x, base, u, id) ? 1u : 0u,
                       (id * 2654435761u) ^ (year * 40503u + 0x9E37u), id});
  std::sort(picks.begin(), picks.end(), [](const Pick &a, const Pick &b) {
    return a.kept != b.kept ? a.kept < b.kept : a.order != b.order ? a.order < b.order : a.hash < b.hash;
  });
  for (const Pick &p : picks)
    if (int(chosen.size()) < want)
      chosen.insert(p.id);
  return chosen;
}

std::string IdList(const std::set<u32> &ids) {
  std::string list;
  for (const u32 id : ids)
    list += " " + std::to_string(id);
  return list.empty() ? " none" : list;
}

void RumbleMystery(PPCContext &x, u8 *base, u32 rec) {
  const int want = std::clamp<int>(REXCVAR_GET(wwe12_universe_rumble_mystery), 0, 30);
  const u32 n = std::min<u32>(bd::mem::load<u8>(rec + 2), 40);
  u64 key = (u64(rec) << 32) ^ u64(want) ^ (u64(n) << 8);
  std::vector<u32> ids;
  for (u32 p = 0; p < n; ++p) {
    ids.push_back(bd::mem::load<u16>(rec + 16 + 2 * p));
    key = key * 1099511628211ull + ids.back();
  }
  {
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    if (key == g_mystery_key)
      return;
  }
  const std::set<u32> chosen = PickMysteries(x, base, ids, want, {});
  std::lock_guard<std::mutex> lock(g_mystery_lock);
  g_mystery = chosen;
  g_mystery_select.clear();  // (a new card: the select's own picks are made again when it loads)
  g_mystery_any = !chosen.empty();
  g_mystery_key = key;
  BD_INFO("[univers] rumble mystery: {} of {} entrants hidden:{}", chosen.size(), n, IdList(chosen));
}

// The Royal Rumble still to play on the card (show 10): its mysteries picked now (the setting saved, a new day).
void RumbleMysteryOnCard(const PPCContext &in, u8 *base) {
  if (bd::mem::load<u32>(0x8324E51C) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 entry = Call(x, base, __imp__sub_826CCC38, view, 10);
  const u32 list = entry ? bd::mem::load<u32>(entry + 4) : 0;
  bool found = false;
  for (u32 k = 0; list && k < 8 && !found; ++k) {
    const u32 rec = list + k * 104;
    const u32 n = bd::mem::load<u8>(rec + 2);
    if (n < 10 || n > 40 || bd::mem::load<u8>(rec + 3) != 1 ||
        Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u8>(rec)) != 1)
      continue;
    RumbleMystery(x, base, rec);
    found = true;
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (!found) {
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    g_mystery.clear();
    g_mystery_select.clear();
    g_mystery_any = false;
    g_mystery_key = 0;
  }
}

REX_EXTERN(__imp__sub_826D4958);
extern "C" REX_FUNC(sub_826D4958) {
  const u32 rec = ctx.r3.u32, out = ctx.r4.u32;
  __imp__sub_826D4958(ctx, base);
  if (!ctx.r3.u32 || !rec || !out || !Enabled() || REXCVAR_GET(wwe12_universe_rumble_mystery) <= 0 ||
      bd::mem::load<u32>(0x8324E51C) != 1 || bd::mem::load<u8>(rec + 3) != 1)
    return;
  const u32 id = bd::mem::load<u16>(out);
  if (id >= 512)
    return;
  PPCContext x = ctx;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  if (Call(x, base, __imp__sub_82A2FA18, bd::mem::load<u8>(rec)) != 1)
    return;
  RumbleMystery(x, base, rec);
  std::lock_guard<std::mutex> lock(g_mystery_lock);
  if (g_mystery.count(id))
    bd::mem::store<u8>(out + 6, 1);
}

// A Superstar's name (the game's): "???" for a Rumble mystery, asked by the Universe menus' screen code
REX_EXTERN(__imp__sub_82A32618);
extern "C" REX_FUNC(sub_82A32618) {
  const u32 id = ctx.r3.u32, from = u32(ctx.lr);
  __imp__sub_82A32618(ctx, base);
  if (id >= 512 || !Enabled() || REXCVAR_GET(wwe12_universe_rumble_mystery) <= 0 ||
      bd::mem::load<u32>(0x8324E51C) != 1)
    return;
  {
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    if (!g_mystery.count(id))
      return;
  }
  const bool screens = from >= 0x82550000u && from < 0x82560000u;
  static std::mutex s_lock;
  static std::set<u32> s_callers;
  {
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_callers.size() < 60 && s_callers.insert(from).second)
      BD_INFO("[univers] rumble mystery: name of {} asked by {:08X}{}", id, from, screens ? ": \"???\"" : "");
  }
  if (!screens)
    return;
  static u32 s_text = 0;
  if (!s_text) {
    s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(16, 0x10);
    if (s_text)
      std::memcpy(bd::mem::at<char>(s_text), "???", 4);
  }
  if (s_text)
    ctx.r3.u64 = s_text;
}

// The ROYAL RUMBLE list (CHANGE PARTICIPANTS / ACCEPT, 2 columns of 15, screen made by sub_825A9140: entrants at
// screen + 388 + 12 k, count at +868): each line's name comes from sub_82697120(id, kind) (0 full name sub_82A32618, 1
// menu name sub_82A32758, 2 sub_82A32898), called by the screen's methods sub_825A81A8 (lr 825A81F4) and sub_825A9468
// (lr 825A9894). For a mystery entrant, from those two calls only: "???".
REX_EXTERN(__imp__sub_82697120);
extern "C" REX_FUNC(sub_82697120) {
  const u32 id = ctx.r3.u32, from = u32(ctx.lr);
  __imp__sub_82697120(ctx, base);
  if ((from != 0x825A81F4u && from != 0x825A9894u) || id >= 512 || !g_mystery_any.load() || !Enabled() ||
      REXCVAR_GET(wwe12_universe_rumble_mystery) <= 0 || bd::mem::load<u32>(0x8324E51C) != 1)
    return;
  {
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    // (30, the most: every line, whoever it is - a participant changed on this screen too)
    if (REXCVAR_GET(wwe12_universe_rumble_mystery) < 30 &&
        !(g_mystery_select.empty() ? g_mystery : g_mystery_select).count(id))
      return;
  }
  static u32 s_text = 0;
  if (!s_text) {
    s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(16, 0x10);
    if (s_text)
      std::memcpy(bd::mem::at<char>(s_text), "???", 4);
  }
  if (s_text)
    ctx.r3.u64 = s_text;
  static std::atomic<u32> s_logged{0};
  if (s_logged.fetch_add(1) < 40)
    BD_INFO("[univers] rumble mystery: list line of {} shown as ??? (from {:08X})", id, from);
}

// The Royal Rumble's 30 renders (the match select's screen of the Rumble, drawn by sub_82574358 render by render): their
// requests are built by sub_825721D0, one per entrant - 20 bytes {id, 2, 10 (or 10 + attire), 0, 0} - and loaded by
// sub_828B0BF0(loader, count, requests) (the Rumble's call: lr 825723EC; its other call, lr 825722A8, is the 6 places of
// another match). A mystery's request becomes {373, 2, 1, 0, 0}: what sub_82555A38 writes for the
// game's own mystery places (the "?" silhouette). The entrants' list itself (setup +15984) is not touched.
REX_EXTERN(__imp__sub_828B0BF0);
extern "C" REX_FUNC(sub_828B0BF0) {
  const u32 from = u32(ctx.lr), count = ctx.r4.u32, req = ctx.r5.u32;
  if (from == 0x825723ECu && req && count >= 10 && count <= 40 && g_mystery_any.load() &&
      Enabled() && REXCVAR_GET(wwe12_universe_rumble_mystery) > 0 && bd::mem::load<u32>(0x8324E51C) == 1) {
    // The game changes part of the line-up after the card is loaded (user's test of 2026-11-29: 19 of 30 entrants
    // replaced between the card and this screen, only 11 hidden): the mysteries are picked again from this line-up -
    // the card's still there first - and the list (built from the same line-up) uses them too.
    std::vector<u32> ids;
    for (u32 k = 0; k < count; ++k)
      ids.push_back(bd::mem::load<u32>(req + 20 * k));
    std::set<u32> card;
    {
      std::lock_guard<std::mutex> lock(g_mystery_lock);
      card = g_mystery;
    }
    PPCContext x = ctx;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const std::set<u32> picked =
        PickMysteries(x, base, ids, std::clamp<int>(REXCVAR_GET(wwe12_universe_rumble_mystery), 0, 30), card);
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    g_mystery_select = picked;
    BD_INFO("[univers] rumble mystery: the select's line-up, {} hidden:{}", picked.size(), IdList(picked));
    u32 hidden = 0;
    for (u32 k = 0; k < count; ++k) {
      const u32 r = req + 20 * k, id = bd::mem::load<u32>(r);
      if (id < 512 && g_mystery_select.count(id)) {
        bd::mem::store<u32>(r, 373);
        bd::mem::store<u32>(r + 8, 1);
        ++hidden;
      }
    }
    BD_INFO("[univers] rumble mystery: {} of {} renders as the mystery silhouette", hidden, count);
  }
  __imp__sub_828B0BF0(ctx, base);
}

// The match select loaded with the Royal Rumble (sub_826BE900, after it): the game gives a Rumble's select its 30
// entrants as ids only (setup +16144 count, +15984 + 4 k), while an ordinary match's places go one by one through
// sub_828A9E50(setup, place, id) and sub_828AAFC8(setup, place, known) - known = 0 for its mystery opponents (card place
// +6), which the VS screen and the select draw as "???". Here: the select's 6 places (setup + [setup + 15960] * 1596 +
// 124 + 244 p, id & 0x7FFFFFFF) holding a mystery entrant get known = 0 the same way; everything logged (test).
REX_EXTERN(__imp__sub_828AAFC8);  // match select: a place's Superstar known (setup, place, known)
void RumbleMysterySetup(const PPCContext &in, u8 *base, u32 m) {
  if (!m || REXCVAR_GET(wwe12_universe_rumble_mystery) <= 0 || bd::mem::load<u32>(0x8324E51C) != 1 ||
      !g_mystery_any.load())
    return;
  const u32 count = bd::mem::load<u32>(m + 16144);
  if (count < 10 || count > 40)
    return;  // (not a Rumble)
  std::set<u32> mystery;
  {
    std::lock_guard<std::mutex> lock(g_mystery_lock);
    mystery = g_mystery;
  }
  std::string list;
  for (u32 k = 0; k < count; ++k) {
    const u32 id = bd::mem::load<u32>(m + 15984 + 4 * k);
    list += " " + std::to_string(id) + (mystery.count(id) ? "?" : "");
  }
  BD_INFO("[univers] rumble mystery: the select's Rumble list ({}):{}", count, list);
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 places = m + bd::mem::load<u32>(m + 15960) * 1596 + 124;
  for (u32 i = 0; i < 6; ++i) {
    const u32 raw = bd::mem::load<u32>(places + i * 244), id = raw & 0x7FFFFFFF;
    const bool hide = id < 512 && mystery.count(id);
    BD_INFO("[univers] rumble mystery: select place {}: {:08X}{}", i, raw, hide ? " -> not known (\"???\")" : "");
    if (hide)
      Call(x, base, __imp__sub_828AAFC8, m, i, 0);
  }
}

// mystery: before the card entry is written (sub_826EAEB0's hook), from the booker's record (1320 bytes: +12 title
// flag, +16 places, +28 story, places at +40 + 32 k: +0 id, +28 = 1 "???")
// Title matches (2.0, wwe12_universe_mystery_titles): the record's +12 is the title match flag (sub_826EAEB0 hands it
// to sub_826D4DD8; 0 on every weekly card in the card probes of 2026-11-12, so the PPVs' and stories' title matches,
// our weekly title defenses being made after this). Hidden there: the challenger, never the champion of the title
// (+4); never a vacant title's match. The "???" is only the place's display flag (+28): the place keeps its real
// Superstar, so the result and the title change are the game's as for any title match. The game's own weekly cards
// already put a mystery opponent against the champion (table 13 groups 5, 23, 26, 30: main event, code 23 v rank 1).
REXCVAR_DEFINE_INT32(wwe12_universe_mystery_titles, 0, "WWE12",
                     "Universe: chance (percent) that a singles title match hides its challenger (the game's own, shown "
                     "\"???\" until the match, no random draw; the champion stays known) (0 = the game's: never).");
void ChaosMystery(const PPCContext &in, u8 *base, u32 rec) {
  if (!rec || bd::mem::load<u32>(rec + 28) || bd::mem::load<u32>(rec + 16) != 2)
    return;
  if (bd::mem::load<u32>(rec + 12)) {
    const int32_t pct = std::clamp<int32_t>(REXCVAR_GET(wwe12_universe_mystery_titles), 0, 100);
    if (pct <= 0)
      return;
    {
      std::lock_guard<std::mutex> lock(g_chaos_lock);
      if (int(g_chaos_rng() % 100) >= pct)
        return;
    }
    const u32 title = bd::mem::load<u32>(rec + 4);
    if (title >= 23)
      return;
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const u32 champ = Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;
    const u32 id0 = bd::mem::load<u32>(rec + 40), id1 = bd::mem::load<u32>(rec + 72);
    const u32 k = champ == id0 ? 1 : champ == id1 ? 0 : 2;
    if (champ >= 512 || k == 2)
      return;
    // The challenger stays the game's own (this title's ranking: same gender and brand, never the champion), only
    // hidden: record place +21 becomes the card place's +6 ("???": MATCH CARDS' silhouette sub_82555A38, the select's
    // and the VS screen's unknown place sub_828AAFC8 in sub_826BE900; our card news skip him). Never +28 (the card
    // place's bit 0x40: sub_826E26A8 replaces that place by a random draw from the whole roster - test of 2026-12-14,
    // 176 flagged, 101 played) nor +12 (card place +2: a draw at the match's load, sub_828AB0F8).
    const u32 place = rec + 40 + 32 * k, id = bd::mem::load<u32>(place);
    if (id >= 512 || bd::mem::load<u32>(place + 28) || bd::mem::load<u32>(place + 12) || bd::mem::load<u8>(place + 21))
      return;
    bd::mem::store<u8>(place + 21, 1);
    BD_INFO("[univers] mystery title match: {} is the hidden challenger for title {} (champion {})", id, title, champ);
    return;
  }
  if (!ChaosRoll(kChaosMystery))
    return;
  const u32 k = ChaosRand(2), place = rec + 40 + 32 * k;
  const u32 id = bd::mem::load<u32>(place);
  if (id >= 512 || bd::mem::load<u32>(place + 28))
    return;
  bd::mem::store<u32>(place + 28, 1);
  BD_INFO("[univers] chaos: {} is a mystery opponent", id);
}

// turns and betrayals: after a match's result (sub_826CEF28's hook), from its card entry (places by sub_826D4958)
void Twists(const PPCContext &x0, u8 *base, u32 record, u32 places, u32 winner_side) {
  if (ChaosPct(kChaosTurns) <= 0 && ChaosPct(kChaosBetrayals) <= 0)
    return;
  PPCContext x = x0;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 out = x.r1.u32 + 0x400;
  struct P {
    u32 id, side;
  };
  std::vector<P> ps;
  for (u32 p = 0; p < places && p < 8; ++p)
    if (Call(x, base, __imp__sub_826D4958, record, out, p) && bd::mem::load<u16>(out) < 512)
      ps.push_back({bd::mem::load<u16>(out), bd::mem::load<u8>(out + 3)});
  if (ps.size() < 2)
    return;
  // a turn: one of them (a loser twice as often), its +29 flipped; the face value is John Cena's (139)
  if (ChaosRoll(kChaosTurns)) {
    std::vector<P> pool;
    for (auto &p : ps)
      for (int w = p.side == winner_side ? 1 : 2; w > 0; --w)
        pool.push_back(p);
    const P who = pool[ChaosRand(u32(pool.size()))];
    const u32 ch = Call(x, base, __imp__sub_82A32DB0, who.id), cena = Call(x, base, __imp__sub_82A32DB0, 139);
    static int s_face = -1;  // (Cena's value the first time: kept if he turns himself later)
    if (s_face < 0 && cena && bd::mem::load<u8>(cena + 29) <= 1)
      s_face = bd::mem::load<u8>(cena + 29);
    if (ch && s_face >= 0 && who.id != 139) {
      const u8 face = u8(s_face), was = bd::mem::load<u8>(ch + 29);
      if (was <= 1 && face <= 1) {
        const u8 now = u8(1 - was);
        const u32 type = now == face ? 9 : 8;
        bd::mem::store<u8>(ch + 29, now);
        QueueNews(kNativeEvent + type, type, who.id);
        BD_INFO("[univers] chaos: {} turns {} (+29 {} -> {}, a face is {})", who.id, now == face ? "face" : "heel",
                was, now, face);
      }
    }
  }
  // a betrayal: a tag team that lost (the 2 places of the losing side of a 4-place match) breaks up
  std::vector<u32> losers;
  for (auto &p : ps)
    if (p.side != winner_side)
      losers.push_back(p.id);
  if (losers.size() == 2 && ps.size() == 4 && ChaosRoll(kChaosBetrayals)) {
    const u32 view = x.r1.u32 + 0x100;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 a = losers[0], b = losers[1];
    Call(x, base, __imp__sub_826CD7F0, view + 8, a, b, u32(-5));
    Call(x, base, __imp__sub_826CD7F0, view + 8, b, a, u32(-5));
    Call(x, base, __imp__sub_826CE098, view);
    {
      std::lock_guard<std::mutex> lock(g_qual_mutex);
      Qualifier q{kNativeEvent + 2, 0, 2, a};
      q.b2 = b;
      g_pending_news.push_back(q);
    }
    BD_INFO("[univers] chaos: {} and {} break up, now rivals", a, b);
  }
}

// stories: a second try at starting one (the game picks it, its cast and its place)
extern "C" REX_FUNC(sub_826C83D8) {
  const PPCContext in = ctx;
  __imp__sub_826C83D8(ctx, base);
  if (!ChaosRoll(kChaosStories))
    return;
  PPCContext again = in;
  __imp__sub_826C83D8(again, base);
  BD_INFO("[univers] chaos: a second try at starting a story today");
}

// ---- "Ultimate" Universe, part 2: rivalry news, surprise returns, rematch clause, RIVALRY MATCH header -------------
// (after WWE 2K14's rivalry news and WWE '13 / 2K's rematch and return ideas, docs/univers.md section 47). On with the
// unpredictable Universe from "a little" (wwe12_universe_chaos >= 1), or each by its own setting (-1 = the level's,
// 0 off, 1 on). Nothing changes when off. Since 1.4 (user, 2026-11-17) rivalry news, surprise returns and rematches
// are on by default (1), in the base game too; the RIVALRY MATCH header still follows the level.
//  - rivalry news, once a week: a pair of rivals (relations record +20..+36, the rival slot k = a level k + 1; level 2
//    or more) who met in singles in the last 28 days ("vs" lines of universe_stats.txt, written after each singles
//    result): one beat the other 3 times or more (DOMINATION), the last meeting's winner had lost the one before
//    (PAYBACK), or else they met (BAD BLOOD); one news a week at most, once per pair and week;
//  - surprise returns: a Superstar whose injury ends (Universe record +92 bit 31 cleared) comes back on his show's next
//    weekly card as a mystery opponent ("???", place +28) of a singles match without title nor story, in place of
//    one of its two Superstars; when his match is played, SURPRISE RETURN! (28 days to find a place, then forgotten);
//  - rematch clause: a singles title (not a tag one) changed hands in the last 21 days ("title" lines): the former
//    champion gets one title match against the new one on the show's next weekly card (a singles match without title,
//    story nor WrestleMania build becomes theirs and the title's), with its news; once ("rematch" line);
//  - RIVALRY MATCH: MATCH CARDS names a singles match between rivals (level 2 or more) so (sub_82554B68's hook).
REXCVAR_DEFINE_INT32(wwe12_universe_rivalry_news, 1, "WWE12",
                     "Universe: weekly rivalry news (1 = on, the default since 1.4; 0 off; -1 = with the unpredictable "
                     "Universe; needs "
                     "wwe12_universe_more_news, on by default).");
REXCVAR_DEFINE_INT32(wwe12_universe_surprise_returns, 1, "WWE12",
                     "Universe: a Superstar back from injury returns as a mystery opponent (1 = on, the "
                     "default since 1.4; 0 off; -1 = with the unpredictable Universe; needs wwe12_universe_more_news, on by default).");
REXCVAR_DEFINE_INT32(wwe12_universe_rematches, 1, "WWE12",
                     "Universe: a dethroned champion gets a title rematch on the next weekly card (1 = on, the "
                     "default since 1.4; 0 off; -1 = with the unpredictable Universe).");
REXCVAR_DEFINE_INT32(wwe12_universe_rivalry_header, -1, "WWE12",
                     "Universe: RIVALRY MATCH header for a singles match between rivals (-1 = with the unpredictable "
                     "Universe, 0 off, 1 on).");

REX_EXTERN(__imp__sub_826D2B50);

namespace {
bool UltimateOn(int32_t own) { return own >= 0 ? own > 0 : REXCVAR_GET(wwe12_universe_chaos) >= 1; }

// The rival level of b for a (0: none; 1..5, 5 the strongest), from a's relations record (+20 + 4 k: the rival
// slot k, level k + 1)
u32 RivalLevel(const PPCContext &x, u8 *base, u32 table, u32 a, u32 b) {
  const u32 rec = table && a < 373 ? Call(x, base, __imp__sub_826D4F98, table, a) : 0;
  for (u32 k = 0; rec && k < 5; ++k)
    if (bd::mem::load<u32>(rec + 20 + 4 * k) == b)
      return k + 1;
  return 0;
}

struct Returning {
  u32 id, since;
};
std::mutex g_ultimate_lock;
std::vector<Returning> g_returning;  // back from injury, not yet on a card
std::set<u32> g_returned;            // placed on a card, news when the match is played
std::set<u32> g_last_injured;
bool g_injured_known = false;

// the pending rematches: {title, former champion, new champion}, from the "title" and "rematch" lines
struct Rematch {
  u32 title, former, champion;
};
std::vector<Rematch> PendingRematches(const PPCContext &x, u8 *base, u32 day) {
  std::map<u32, std::array<u32, 3>> last;  // title -> {new, old, day}
  std::set<std::string> done;
  std::vector<std::array<u32, 3>> asked;  // the rematch lines: {title, former, the reign's first day}
  std::ifstream f(StatsFile());
  std::string line;
  u32 t = 0, place = 0, holder = 0, old = 0, d = 0;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "title %u %u %u %u %u", &t, &place, &holder, &old, &d) == 5 && place == 0 &&
        d <= day)
      last[t] = {holder, old, d};
    else if (std::sscanf(line.c_str(), "rematch %u %u %u", &t, &old, &d) == 3) {
      done.insert(fmt::format("{} {} {}", t, old, d));
      asked.push_back({t, old, d});
    }
  }
  std::vector<Rematch> out;
  for (const auto &[title, v] : last) {
    const u32 champ = v[0], former = v[1], since = v[2];
    if (title >= 23 || champ >= 512 || former >= 512 || champ == former || day > since + 21 ||
        done.count(fmt::format("{} {} {}", title, former, since)) || Call(x, base, __imp__sub_82A39CE8, title) ||
        (Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF) != champ)
      continue;
    // (a title won back in a rematch gives the loser no rematch of his own: no endless back and forth)
    const bool won_back = std::any_of(asked.begin(), asked.end(), [&](const std::array<u32, 3> &r) {
      return r[0] == title && r[1] == champ && since >= r[2];
    });
    if (won_back)
      continue;
    out.push_back({title, former, champ});
  }
  return out;
}

thread_local u32 t_rematch_title = 0xFF;  // the title of the rematch just placed in record i (for the entry)
thread_local int t_tourney_match = 0;     // 1: a semi-final just placed, 2: the final (the entry's header, +6)
thread_local u32 t_rematch_since = 0;
}  // namespace

// a singles match between rivals (level 2 or more, either way)?
bool UltimateRivalryHeader(const PPCContext &x0, u8 *base, u32 a, u32 b) {
  if (!UltimateOn(REXCVAR_GET(wwe12_universe_rivalry_header)))
    return false;
  PPCContext x = x0;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 view = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 table = bd::mem::load<u32>(view + 12);
  const bool rivals = RivalLevel(x, base, table, a, b) >= 2 || RivalLevel(x, base, table, b, a) >= 2;
  Call(x, base, __imp__sub_826CE098, view);
  return rivals;
}

bool UltimateWantsVs() { return UltimateOn(REXCVAR_GET(wwe12_universe_rivalry_news)); }
bool UltimateHeaderOn() { return UltimateOn(REXCVAR_GET(wwe12_universe_rivalry_header)); }

// ---- PPV cards booked with sense (wwe12_universe_smart_booking, the user's wish, 2026-12-25) -------------------------
//
// A PPV match whose Superstars are already on the card (both Elimination Chambers take the best of each brand) is
// invalid, and the game's repair (sub_826F09D0, PPV branch) makes another one of any of 7 types with the same chance:
// 0 one on one, 43 Falls Count Anywhere, 59 Last Man Standing, 13 Triple Threat, 62 triple Steel Cage, 58 4-Way
// Ladder, 34 Battle Royal; whatever the PPV and the rest of the card (two 4-Way Ladders at an Elimination Chamber).
// Here instead, for that match: free rivals first, with a stipulation of the PPV's theme; else a plain one on one, a
// tag match, a Triple Threat / Fatal 4-Way or one stipulation, never a kind already on the card nor a pair of the
// last four weeks, the brand with fewer matches first. Nothing possible: the game's repair.
REX_EXTERN(__imp__sub_826E1E60);  // the free Superstar at a rank of a title's ranking (set, title, rank, 0, tag)
REX_EXTERN(__imp__sub_826D26D8);  // a brand's title (brand, 0 major / 1 minor / 2 tag / 3 Divas)
REX_EXTERN(__imp__sub_826EA5E8);  // a booked match record emptied
REX_EXTERN(__imp__sub_826D2B50);  // a Superstar's brand
REX_EXTERN(__imp__sub_82A32DB8);  // a woman?
REX_EXTERN(__imp__sub_82A32DB0);  // the character record (+29: face / heel)

enum MatchFamily : u32 {
  kFamPlain, kFamBlood, kFamFalls, kFamCell, kFamIronMan, kFamLadder, kFamLastMan, kFamCage, kFamSubmission, kFamTable,
  kFamTlc, kFamExtreme, kFamInferno, kFamRoyal, kFamChamber
};
static u32 FamilyOf(u32 type) {
  static constexpr struct { u8 from, to, family; } kFamilies[] = {
      {34, 38, kFamRoyal},  {39, 40, kFamChamber},   {41, 42, kFamBlood},  {43, 48, kFamFalls}, {49, 53, kFamCell},
      {54, 54, kFamIronMan}, {55, 58, kFamLadder},   {59, 59, kFamLastMan}, {60, 66, kFamCage}, {67, 67, kFamSubmission},
      {68, 71, kFamTable},  {72, 75, kFamTlc},       {76, 76, kFamLadder}, {77, 80, kFamExtreme}, {81, 81, kFamInferno}};
  for (const auto &f : kFamilies)
    if (type >= f.from && type <= f.to)
      return f.family;
  return kFamPlain;
}
// a family's match type for 2 / 3 / 4 Superstars each for himself (0: none)
static u32 TypeOf(u32 family, u32 n) {
  static constexpr struct { u8 family, two, three, four; } kTypes[] = {
      {kFamFalls, 43, 47, 48},  {kFamCell, 49, 51, 52},      {kFamIronMan, 54, 0, 0}, {kFamLadder, 55, 57, 58},
      {kFamLastMan, 59, 0, 0},  {kFamCage, 60, 62, 63},      {kFamSubmission, 67, 0, 0}, {kFamTable, 68, 70, 71},
      {kFamTlc, 72, 74, 75},    {kFamExtreme, 77, 79, 80}};
  for (const auto &t : kTypes)
    if (t.family == family)
      return n == 2 ? t.two : n == 3 ? t.three : n == 4 ? t.four : 0;
  return 0;
}
// the stipulations of a PPV's theme (its match table, 0-12), the ones that make sense beside its own big matches
static std::vector<u32> ThemeFamilies(u32 theme) {
  switch (theme) {
    case 1: return {kFamLastMan, kFamFalls, kFamSubmission};                       // Elimination Chamber
    case 2: return {kFamLastMan, kFamFalls, kFamCell, kFamTable};                  // WrestleMania
    case 3: return {kFamExtreme, kFamTable, kFamLadder, kFamLastMan, kFamFalls};   // Extreme Rules
    case 4: return {kFamIronMan, kFamSubmission, kFamTable, kFamLastMan};          // Over the Limit
    case 5: return {kFamSubmission, kFamFalls};                                    // Capitol Punishment
    case 6: return {kFamLastMan, kFamCage, kFamFalls};                             // Money in the Bank
    case 7: return {kFamLastMan, kFamCage, kFamFalls, kFamTable};                  // SummerSlam
    case 9: return {kFamLastMan, kFamFalls, kFamSubmission};                       // Hell in a Cell
    case 10: return {kFamLastMan, kFamTable, kFamFalls, kFamCage};                 // Vengeance
    case 11: return {kFamSubmission, kFamFalls};                                   // Survivor Series
    case 12: return {kFamTable, kFamLadder, kFamTlc};                              // TLC
    default: return {kFamLastMan, kFamFalls};                                      // Royal Rumble, Night of Champions
  }
}

static bool SmartRepair(const PPCContext &in, u8 *base) {
  const u32 entry = in.r3.u32, rec = in.r4.u32;
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_smart_booking) || !entry || !rec)
    return false;
  const u32 ppv = bd::mem::load<u32>(entry + 4), index = bd::mem::load<u32>(entry + 8), set = bd::mem::load<u32>(entry + 40);
  if (ppv < 10 || ppv > 22 || index >= 8 || !set)
    return false;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  if (Call(x, base, __imp__sub_826EAAF8, rec) == 1)
    return false;  // (nothing to repair)
  const u32 u = UniverseBlock(x, base);
  if (!u)
    return false;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  const u32 theme = bd::mem::load<u16>(u + kShowRecords + ppv * kShowRecordSize + 900);

  // the rest of the card
  const u32 booker = rec - 20 - index * 1320;
  std::set<u32> families, on_card;
  bool stipulation = false, tag = false;  // (matches without a title only)
  bool several = false;                   // a match of three or four each for himself
  u32 of_brand[2] = {};
  for (u32 j = 0; j < 8; ++j) {
    const u32 r = booker + 20 + j * 1320;
    if (j == index || bd::mem::load<u32>(r) >= 119 || Call(x, base, __imp__sub_826EAAF8, r) != 1)
      continue;
    const u32 type = bd::mem::load<u32>(r), places = std::min<u32>(bd::mem::load<u32>(r + 16), 40);
    families.insert(FamilyOf(type));
    for (u32 p = 0; p < places; ++p)
      on_card.insert(bd::mem::load<u32>(r + 40 + 32 * p));
    several |= type == 13 || type == 14 || places == 3 || type == 48 || type == 52 || type == 58 || type == 63 ||
               type == 71 || type == 75 || type == 80;
    if (bd::mem::load<u32>(r + 12))
      continue;
    stipulation |= FamilyOf(type) != kFamPlain && FamilyOf(type) != kFamChamber && type != 76;
    tag |= type >= 3 && type <= 12;
    if (const u32 b = Call(x, base, __imp__sub_826D2B50, bd::mem::load<u32>(r + 40)); b < 2)
      ++of_brand[b];
  }

  // the last four weeks: who met whom one on one, and the last PPV's stipulations without a title
  std::set<std::pair<u32, u32>> met;
  std::map<u32, std::set<u32>> before;  // PPV day -> families
  {
    std::ifstream f(StatsFile());
    std::string line;
    while (std::getline(f, line)) {
      u32 d = 0, show = 0, n = 0, type = 0, title = 0, won = 0, a = 0, sa = 0, b = 0, sb = 0;
      const int got = std::sscanf(line.c_str(), "match %u %u %u %u %u %u %u:%u %u:%u", &d, &show, &n, &type, &title, &won,
                                  &a, &sa, &b, &sb);
      if (got < 5 || d >= day || d + 42 < day)
        continue;
      if (show >= 10 && title == 255)
        before[d].insert(FamilyOf(type));
      if (got == 10 && d + 28 >= day && std::count(line.begin(), line.end(), ':') == 2)
        met.insert({std::min(a, b), std::max(a, b)});
    }
  }
  const std::set<u32> last = before.empty() ? std::set<u32>{} : before.rbegin()->second;

  // the free men of each brand of this PPV, by rank: its minor title's ranking (as the game's repair), then its major's
  std::array<std::vector<u32>, 2> pool;
  const bool one = PpvHas(u, ppv, 0) != PpvHas(u, ppv, 1);
  for (u32 brand = 0; brand < 2; ++brand) {
    if (one && !PpvHas(u, ppv, brand))
      continue;
    for (const u32 sort : {1u, 0u}) {
      const u32 title = Call(x, base, __imp__sub_826D26D8, brand, sort) & 0xFFFF;
      for (u32 rank = 0; title < 23 && rank < 30; ++rank) {
        const u32 id = Call(x, base, __imp__sub_826E1E60, set, title, rank, 0, 0);
        if (id < 373 && !on_card.count(id) && !Call(x, base, __imp__sub_82A32DB8, id) &&
            std::find(pool[0].begin(), pool[0].end(), id) == pool[0].end() &&
            std::find(pool[1].begin(), pool[1].end(), id) == pool[1].end())
          pool[brand].push_back(id);
      }
    }
  }

  const auto side = [&](u32 id) {
    const u32 c = Call(x, base, __imp__sub_82A32DB0, id);
    return c ? u32(bd::mem::load<u8>(c + 29)) : 0u;
  };
  const auto met_lately = [&](u32 a, u32 b) { return met.count({std::min(a, b), std::max(a, b)}) != 0; };
  // a stipulation of the theme for n Superstars: none of the card's kinds, rather not one of the last PPV
  const auto stipulated = [&](u32 n) -> u32 {
    std::vector<u32> fresh, any;
    for (const u32 f : ThemeFamilies(theme))
      if (const u32 t = TypeOf(f, n); t && !families.count(f)) {
        any.push_back(t);
        if (!last.count(f))
          fresh.push_back(t);
      }
    const std::vector<u32> &from = fresh.empty() ? any : fresh;
    return from.empty() ? 0 : from[ChaosRand(u32(from.size()))];
  };

  u32 type = 0;
  std::vector<u32> who;
  const char *why = "";
  {  // rivals (level 2 or more), the strongest first
    const u32 view = x.r1.u32 + 0x400;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 table = bd::mem::load<u32>(view + 12);
    std::vector<u32> all = pool[0];
    all.insert(all.end(), pool[1].begin(), pool[1].end());
    u32 best = 1;
    for (size_t a = 0; a < all.size(); ++a)
      for (size_t b = a + 1; b < all.size(); ++b)
        if (const u32 level = std::max(RivalLevel(x, base, table, all[a], all[b]), RivalLevel(x, base, table, all[b], all[a]));
            level > best) {
          best = level;
          who = {all[a], all[b]};
        }
    Call(x, base, __imp__sub_826CE098, view);
  }
  if (!who.empty()) {
    type = stipulated(2);
    why = "rivals";
  } else {
    u32 brand = of_brand[0] != of_brand[1] ? (of_brand[0] > of_brand[1] ? 1 : 0) : ChaosRand(2);
    if (pool[brand].size() < 2)
      brand ^= 1;
    const std::vector<u32> &free = pool[brand];
    if (free.size() < 2)
      return false;
    // the kind of match: plain one on one 45, a stipulation 20, a tag match 20, three or four 15
    const u32 dice = ChaosRand(100);
    if (dice >= 80 && dice < 100 && !tag && free.size() >= 4) {
      std::vector<u32> a, b;  // (faces against heels when there are two of each)
      for (const u32 id : free)
        (side(id) ? b : a).push_back(id);
      if (a.size() >= 2 && b.size() >= 2)
        who = {a[0], a[1], b[0], b[1]};
      else
        who = {free[0], free[3], free[1], free[2]};
      type = 3;
      why = "tag";
    } else if (dice >= 65 && dice < 80 && !several && free.size() >= 3) {
      const u32 n = free.size() >= 4 && ChaosRand(2) ? 4 : 3;
      who.assign(free.begin(), free.begin() + n);
      type = n == 4 ? 14 : 13;
      if (!stipulation && ChaosRand(4) == 0)
        if (const u32 t = stipulated(n))
          type = t;
      why = "three or four";
    } else {
      const u32 a = free[ChaosRand(std::min<u32>(u32(free.size()), 3))];
      u32 b = 512;
      for (u32 pass = 0; pass < 4 && b == 512; ++pass)  // (face against heel, and not met lately, when possible)
        for (const u32 id : free)
          if (id != a && ((pass & 1) || side(id) != side(a)) && ((pass & 2) || !met_lately(a, id))) {
            b = id;
            break;
          }
      who = side(a) && b < 512 && !side(b) ? std::vector<u32>{b, a} : std::vector<u32>{a, b};
      if (dice >= 45 && dice < 65 && !stipulation)
        type = stipulated(2);
      why = "one on one";
    }
  }

  // written as the game's repair does; not valid: all back, the game's own
  std::vector<u8> was(1320);
  for (u32 k = 0; k < 1320; ++k)
    was[k] = bd::mem::load<u8>(rec + k);
  Call(x, base, __imp__sub_826EA5E8, rec);
  bd::mem::store<u32>(rec, type);
  bd::mem::store<u32>(rec + 16, u32(who.size()));
  bd::mem::store<u32>(rec + 20, 1);
  bd::mem::store<u8>(rec + 36, u8(index + 1));
  for (u32 p = 0; p < who.size(); ++p) {
    const u32 at = rec + 40 + 32 * p;
    bd::mem::store<u32>(at, who[p]);
    bd::mem::store<u32>(at + 4, type == 3 ? p / 2 : p);  // (its team, as the table 0x8203DC98 of the game's rule 0)
    if (type != 3)
      bd::mem::store<u32>(at + 8, 0);
    bd::mem::store<u32>(at + 12, 0);
  }
  if (Call(x, base, __imp__sub_826EAAF8, rec) != 1) {
    for (u32 k = 0; k < 1320; ++k)
      bd::mem::store<u8>(rec + k, was[k]);
    BD_INFO("[univers] smart booking: PPV {} match {} (type {}, {} places) not valid: the game's repair", ppv, index, type,
            who.size());
    return false;
  }
  std::string names;
  for (const u32 id : who) {
    Call(x, base, __imp__sub_826E2340, set, id);  // (taken)
    names += fmt::format(" {}", id);
  }
  BD_INFO("[univers] smart booking: PPV {} (theme {}) match {}: {} type {}:{} (free: RAW {}, SmackDown {})", ppv, theme,
          index, why, type, names, pool[0].size(), pool[1].size());
  return true;
}

void UltimateReturnPlayed(u32 id) {
  std::lock_guard<std::mutex> lock(g_ultimate_lock);
  if (!g_returned.erase(id))
    return;
  QueueNews(kMoreEvent + kSurpriseReturn, kNewsQualified, id, 0xFF);
  BD_INFO("[univers] ultimate: {}'s surprise return played", id);
}

// Once a day (WeeklyNews, at the Universe menu or after a result): returns from injury, and the week's rivalry news
// ---- tag teams: new ones when a brand runs short (2.0) ----------------------------------------------------------
//
// The game keeps its teams in a global table (EDIT TEAM's): sub_82A3CA40(n) = team n's record (70 x 296 bytes:
// u16 members at +0, then up to 5 u16 Superstars at +2), sub_82A3CF90(id, 512, 512) = a Superstar's team (0: none).
// Only the stories make or break teams (sub_826E8CC0's effects: 6 = sub_826E7AD0(view, a, b) form, 7 =
// sub_826E7B88(view, a, b) break), and more stories break than form: the teams only went down (user, 2026-11-29).
// With wwe12_universe_min_teams = N (1-6), once a week, a brand (RAW, SmackDown) with fewer than N teams of its own
// (2+ members, all of the brand) gets one: two men of the brand without a team, in use, not injured, not a singles
// champion - allies first (relation +2 or more), else two at random -, formed by the game's own sub_826E7AD0. One team
// per brand and week. 0 = the game's.
REX_EXTERN(__imp__sub_82A3CA40);  // team n's record (n < 70), 0 if none
REX_EXTERN(__imp__sub_82A3CF90);  // a Superstar's team record (id, 512, 512), 0 if none
REX_EXTERN(__imp__sub_826E7AD0);  // stories' effect 6: form a team (view, a, b)
REX_EXTERN(__imp__sub_826CBCE8);  // relations: a's value of b (-5..+5) (view + 8, a, b)

void TeamsWeekly(PPCContext &x, u8 *base, u32 u, u32 day) {
  // TAG TEAM FORMATION (2.0, levels since 2026-12-18): 1 LOW / 2 NORMAL / 3 HIGH = at least 2 / 4 / 6 men's teams and
  // 1 / 2 / 3 women's teams a brand; HIGH: a week in four, one more team (up to 2 above that)
  const int level = std::clamp<int>(REXCVAR_GET(wwe12_universe_min_teams), 0, 3);
  static u32 s_week = ~0u;
  if (s_week == day / 7)
    return;
  s_week = day / 7;
  const auto brand_of = [&](u32 id) { return Call(x, base, __imp__sub_826D2B50, id); };
  const auto injured = [&](u32 id) {
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    return index < 0 || (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u) != 0;
  };
  std::set<u32> champions;
  for (u32 t = 0; t < kTitleCount; ++t)
    champions.insert(bd::mem::load<u16>(kUniverseTitles + t * 4));
  for (u32 slot = 0; slot < 4; ++slot) {
    const u32 brand = slot & 1, woman = slot >> 1;
    const char *who = woman ? "women" : "men";
    u32 teams = 0;
    for (u32 n = 0; n < 70; ++n) {
      const u32 rec = Call(x, base, __imp__sub_82A3CA40, n);
      const u32 count = rec ? bd::mem::load<u16>(rec) : 0;
      if (count < 2 || count > 5)
        continue;
      bool ours = true;
      for (u32 k = 0; k < count && ours; ++k) {
        const u32 id = bd::mem::load<u16>(rec + 2 + 2 * k);
        ours = id < 373 && brand_of(id) == brand && Call(x, base, __imp__sub_826D3218, id, 1) &&
               (Call(x, base, __imp__sub_82A32DB8, id) != 0) == (woman != 0);
      }
      teams += ours ? 1 : 0;
    }
    const int want = level * (woman ? 1 : 2);
    const bool extra = level == 3 && int(teams) < want + 2 && ChaosRand(4) == 0;
    BD_INFO("[univers] teams: {} has {} {}'s team(s) (minimum {}{})", brand ? "SmackDown" : "RAW", teams, who, want,
            extra ? ", one more this week" : "");
    if (want <= 0 || (int(teams) >= want && !extra))
      continue;
    std::vector<u32> free;
    for (u32 id = 0; id < 373; ++id)
      if (brand_of(id) == brand && Call(x, base, __imp__sub_826D3218, id, 1) &&
          (Call(x, base, __imp__sub_82A32DB8, id) != 0) == (woman != 0) &&
          !Call(x, base, __imp__sub_82A3CF90, id, 512, 512) && !injured(id) && !champions.count(id))
        free.push_back(id);
    if (free.size() < 2) {
      BD_INFO("[univers] teams: {}: fewer than 2 {} without a team, none formed", brand ? "SmackDown" : "RAW", who);
      continue;
    }
    const u32 view = x.r1.u32 + 0x400;
    Call(x, base, __imp__sub_826CDC48, view);
    u32 a = 512, b = 512;
    int best = 3;  // (allies: both ways +2 or more, the strongest pair)
    for (size_t i = 0; i < free.size(); ++i)
      for (size_t j = i + 1; j < free.size(); ++j) {
        const int ab = int32_t(Call(x, base, __imp__sub_826CBCE8, view + 8, free[i], free[j]));
        const int ba = int32_t(Call(x, base, __imp__sub_826CBCE8, view + 8, free[j], free[i]));
        if (ab >= 2 && ba >= 2 && ab + ba > best) {
          best = ab + ba;
          a = free[i], b = free[j];
        }
      }
    const bool allies = a < 512;
    if (!allies) {
      const u32 i = ChaosRand(u32(free.size()));
      u32 j = ChaosRand(u32(free.size() - 1));
      if (j >= i)
        ++j;
      a = free[i], b = free[j];
    }
    Call(x, base, __imp__sub_826E7AD0, view, a, b);
    // Partners who like each other: after each match the game takes out of a team every member with no teammate at +1
    // or more (sub_826E4170: relation sub_826CBCE8(view + 8, member, mate) < 1), so a pair at 0 was dissolved after its
    // first match (user's test of 2026-11-29). Both ways at +3 at least.
    for (int k = 0; k < 2; ++k) {
      const u32 p = k ? b : a, q = k ? a : b;
      const int r = int32_t(Call(x, base, __imp__sub_826CBCE8, view + 8, p, q));
      if (r < 3)
        Call(x, base, __imp__sub_826CD7F0, view + 8, p, q, 3u);
    }
    Call(x, base, __imp__sub_826CE098, view);
    const bool made = Call(x, base, __imp__sub_82A3CF90, a, 512, 512) != 0;
    BD_INFO("[univers] teams: {}: new {}'s team {} & {} ({}){}", brand ? "SmackDown" : "RAW", who, a, b,
            allies ? "allies" : "at random", made ? "" : " - NOT made");
    if (made)
      AppendStats({fmt::format("team {} {} {}", a, b, day)});
  }
}

// (journal: who forms, breaks or clears teams - the stories' effects 6 / 7; sub_82A3C8D0(record, n) clears a team
// record: from 826CED2C = a new team's record being made (sub_826CECE0), from 826E4320 = a team dissolved after a match
// (sub_826E4170: its members without a teammate at +1 or more taken out))
extern "C" REX_FUNC(sub_826E7AD0) {
  const u32 a = ctx.r4.u32, b = ctx.r5.u32, from = u32(ctx.lr);
  __imp__sub_826E7AD0(ctx, base);
  BD_INFO("[univers] teams: a story forms a team: {} & {} (from {:08X})", a, b, from);
}
REX_EXTERN(__imp__sub_826E7B88);
thread_local bool t_our_split = false;  // (TeamSplitAfterMatch's own call: never skipped)
extern "C" REX_FUNC(sub_826E7B88) {
  const u32 a = ctx.r4.u32, b = ctx.r5.u32, from = u32(ctx.lr);
  // TAG TEAM SPLITS: FEWER skips half of the stories' splits, RARE nine in ten
  const int splits = Enabled() ? std::clamp<int>(REXCVAR_GET(wwe12_universe_team_splits), 0, 3) : 0;
  if (!t_our_split && (splits == 1 || splits == 2) && ChaosRand(10) < (splits == 1 ? 5u : 9u)) {
    BD_INFO("[univers] teams: a story would break a team ({} leaves {}'s): kept (TAG TEAM SPLITS {})", b, a, splits);
    return;
  }
  __imp__sub_826E7B88(ctx, base);
  BD_INFO("[univers] teams: a story breaks a team: {} leaves {}'s (from {:08X})", b, a, from);
}
REX_EXTERN(__imp__sub_82A3C8D0);
extern "C" REX_FUNC(sub_82A3C8D0) {
  const u32 n = ctx.r4.u32, from = u32(ctx.lr);
  static std::atomic<u32> s_logged{0};
  if (from != 0x826CED2Cu && s_logged.fetch_add(1, std::memory_order_relaxed) < 200)
    BD_INFO("[univers] teams: team {} dissolved (from {:08X}{})", n, from,
            from == 0x826E4320u ? ": after a match, its members not at +1 with each other" : "");
  __imp__sub_82A3C8D0(ctx, base);
}

// TAG TEAM SPLITS = 3 (MORE): a team that loses a tag match (its two of the 4 places, the same team) splits, 15 %,
// by the stories' own break (sub_826E7B88: b leaves a's team; a team of 1 is deleted)
void TeamSplitAfterMatch(const PPCContext &x0, u8 *base, u32 record, u32 places, u32 winner_side) {
  if (!Enabled() || REXCVAR_GET(wwe12_universe_team_splits) != 3 || places != 4 || ChaosRand(100) >= 15)
    return;
  PPCContext x = x0;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 out = x.r1.u32 + 0x400;
  std::vector<u32> losers;
  for (u32 p = 0; p < 4; ++p)
    if (Call(x, base, __imp__sub_826D4958, record, out, p) && bd::mem::load<u16>(out) < 373 &&
        bd::mem::load<u8>(out + 3) != winner_side)
      losers.push_back(bd::mem::load<u16>(out));
  if (losers.size() != 2)
    return;
  const u32 team = Call(x, base, __imp__sub_82A3CF90, losers[0], 512, 512);
  if (!team || team != Call(x, base, __imp__sub_82A3CF90, losers[1], 512, 512))
    return;
  const u32 view = x.r1.u32 + 0x100;
  Call(x, base, __imp__sub_826CDC48, view);
  t_our_split = true;
  Call(x, base, __imp__sub_826E7B88, view, losers[0], losers[1]);
  t_our_split = false;
  Call(x, base, __imp__sub_826CE098, view);
  BD_INFO("[univers] teams: {} & {} lost and split (TAG TEAM SPLITS: MORE)", losers[0], losers[1]);
}

void UltimateDaily(const PPCContext &x0, u8 *base, u32 u, u32 day, bool first) {
  PPCContext x = x0;
  if (!first) {  // (tag teams: a brand short of them gets one, once a week)
    PPCContext t = x0;
    t.r1.u32 = (t.r1.u32 - 0x800) & ~0xFu;
    TeamsWeekly(t, base, u, day);
  }
  if (REXCVAR_GET(wwe12_universe_rumble_mystery) > 0)  // (the Royal Rumble to play: its mystery entrants)
    RumbleMysteryOnCard(x0, base);
  // another save loaded (the day back, or more than a week on): what was seen belongs to the other save
  static u32 s_last_day = ~0u;
  static u32 s_week = ~0u;
  if (s_last_day != ~0u && (day < s_last_day || day > s_last_day + 7)) {
    std::lock_guard<std::mutex> lock(g_ultimate_lock);
    g_last_injured.clear(), g_returning.clear(), g_returned.clear();
    g_injured_known = false;
    s_week = ~0u;
  }
  s_last_day = day;
  // a tournament given up (42 days) while its title is still vacant: another one, or the ranking's first crowned
  if (UltimateTournamentsOn() && !first) {
    std::map<u32, u32> latest;  // title -> its last tournament's day
    std::ifstream f(StatsFile());
    std::string line;
    u32 t = 0, d = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    std::set<u32> ended;
    while (std::getline(f, line)) {
      if (std::sscanf(line.c_str(), "tourney %u %u %u %u %u %u", &t, &d, &s1, &s2, &s3, &s4) == 6 && d <= day)
        latest[t] = d, ended.erase(t);
      else if (std::sscanf(line.c_str(), "tourneyend %u %u", &t, &d) == 2 && d <= day)
        ended.insert(t);
    }
    for (const auto &[title, since] : latest)
      if (title < 23 && !ended.count(title) && day > since + 42 &&
          (Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF) == kNobody) {
        BD_INFO("[univers] tournament: title {}'s tournament given up, a new start", title);
        UltimateTitleVacated(x, base, title);
      }
  }
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  // returns: injured yesterday, not today
  if (UltimateOn(REXCVAR_GET(wwe12_universe_surprise_returns))) {
    std::set<u32> now;
    for (u32 id = 0; id < 373; ++id) {
      if (!Call(x, base, __imp__sub_826D3218, id, 1))
        continue;
      const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
      if (index >= 0 && (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u))
        now.insert(id);
    }
    std::lock_guard<std::mutex> lock(g_ultimate_lock);
    if (g_injured_known && !first)
      for (const u32 id : g_last_injured)
        if (!now.count(id)) {
          g_returning.push_back({id, day});
          BD_INFO("[univers] ultimate: {} is back from injury, waits for a surprise return", id);
        }
    g_returning.erase(std::remove_if(g_returning.begin(), g_returning.end(),
                                     [&](const Returning &r) { return day > r.since + 28; }),
                      g_returning.end());
    g_last_injured = now;
    g_injured_known = true;
  }
  // rivalry news: once a week
  if (first || !UltimateOn(REXCVAR_GET(wwe12_universe_rivalry_news)))
    return;
  if (s_week == day / 7)
    return;
  s_week = day / 7;
  std::vector<std::array<u32, 4>> met;  // {a, b, winner, day} of the last 28 days, oldest first
  {
    std::ifstream f(StatsFile());
    std::string line;
    u32 a = 0, b = 0, w = 0, d = 0;
    while (std::getline(f, line))
      if (std::sscanf(line.c_str(), "vs %u %u %u %u", &a, &b, &w, &d) == 4 && d <= day && d + 28 >= day)
        met.push_back({a, b, w, d});
  }
  if (met.empty())
    return;
  const u32 view = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 table = bd::mem::load<u32>(view + 12);
  struct Pick {
    u32 kind, a, b, n;
  };
  std::vector<Pick> picks;
  std::set<std::pair<u32, u32>> seen;
  for (const auto &m : met) {
    const u32 a = std::min(m[0], m[1]), b = std::max(m[0], m[1]);
    if (!seen.insert({a, b}).second)
      continue;
    if (RivalLevel(x, base, table, a, b) < 2 && RivalLevel(x, base, table, b, a) < 2)
      continue;
    std::vector<u32> winners;
    u32 latest = 0;
    for (const auto &k : met)
      if (std::min(k[0], k[1]) == a && std::max(k[0], k[1]) == b)
        winners.push_back(k[2]), latest = std::max(latest, k[3]);
    if (latest + 7 < day)
      continue;  // (only a pair that met this week: one news per meeting, not one a week for a month)
    const u32 wa = u32(std::count(winners.begin(), winners.end(), a)),
              wb = u32(std::count(winners.begin(), winners.end(), b));
    if (wa >= 3 && wb == 0)
      picks.push_back({kRivalDominant, a, b, wa});
    else if (wb >= 3 && wa == 0)
      picks.push_back({kRivalDominant, b, a, wb});
    else if (winners.size() >= 2 && winners.back() != winners[winners.size() - 2])
      picks.push_back({kRivalPayback, winners.back(), winners.back() == a ? b : a, 0});
    else
      picks.push_back({kRivalFeud, a, b, 0});
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (picks.empty())
    return;
  // the strongest kind first (domination, payback, bad blood), at random among the same kind
  std::stable_sort(picks.begin(), picks.end(), [](const Pick &p, const Pick &q) {
    const auto rank = [](u32 k) { return k == kRivalDominant ? 0 : k == kRivalPayback ? 1 : 2; };
    return rank(p.kind) < rank(q.kind);
  });
  size_t same = 0;
  while (same < picks.size() && picks[same].kind == picks[0].kind)
    ++same;
  static std::mt19937 s_pick{std::random_device{}()};
  const Pick p = picks[std::uniform_int_distribution<size_t>(0, same - 1)(s_pick)];
  const std::string key = fmt::format("news rival {} {} {} {}", p.kind, p.a, p.b, day / 7);
  if (NewsDone(key))
    return;
  AppendStats({key});
  QueueNews3(kMoreEvent + p.kind, p.a, p.b, 512, 0xFF | (p.n << 8));
  BD_INFO("[univers] ultimate: rivalry news {} for {} and {}", p.kind, p.a, p.b);
}


// ---- "Ultimate" Universe, part 3: a tournament for a vacant title (user's 1.4 list, 2026-11-13) -------------------
// With tournaments on (wwe12_universe_tournaments, -1 = with the unpredictable Universe), a weekly show's title may be
// vacated (TITLE MANAGEMENT's VACATE TITLE, refused before: the champion's places stayed empty), and the title's
// place 0 becoming nobody (sub_82A3A060's hook) starts a 4-man tournament: the title's ranking's first four free
// Superstars (sub_826D2508), semi-finals 1 v 4 and 2 v 3 on the show's next weekly card (singles matches without title
// nor story taken over, header TOURNAMENT SEMI-FINAL), then the final, the title's match, between the two winners
// (a draw or an unplayed semi-final: booked again). The final's winner takes the title as in any title match. While
// the title is vacant, a card's "champion" slot (template code 0, param 1) asks the ranking's #1 instead. Lines of
// universe_stats.txt: "tourney <title> <day> <a> <b> <c> <d>", "tourneysf <title> <day> <winner>"; given up after 42
// days. News: TOURNAMENT ANNOUNCED, TOURNAMENT FINAL.
REXCVAR_DEFINE_INT32(wwe12_universe_tournaments, -1, "WWE12",
                     "Universe: a vacant show title is decided by a 4-man tournament (-1 = with the unpredictable "
                     "Universe, 0 off, 1 on).");

namespace {
struct Tourney {
  u32 title = 0xFF, day = 0;
  std::array<u32, 4> seed{512, 512, 512, 512};
  std::vector<u32> winners;  // semi-final winners, in order
};
// the open tournaments (the title still vacant, 42 days at most)
std::vector<Tourney> OpenTourneys(const PPCContext &x, u8 *base, u32 today) {
  std::vector<Tourney> all;
  std::ifstream f(StatsFile());
  std::string line;
  u32 t = 0, d = 0, a = 0, b = 0, c = 0, e = 0;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "tourney %u %u %u %u %u %u", &t, &d, &a, &b, &c, &e) == 6 && d <= today) {
      Tourney n;
      n.title = t, n.day = d, n.seed = {a, b, c, e};
      all.push_back(n);
    } else if (std::sscanf(line.c_str(), "tourneysf %u %u %u", &t, &d, &a) == 3) {
      for (auto &n : all)
        if (n.title == t && n.day == d && std::find(n.winners.begin(), n.winners.end(), a) == n.winners.end())
          n.winners.push_back(a);
    }
  }
  std::vector<Tourney> open;
  for (size_t i = 0; i < all.size(); ++i) {
    const Tourney &n = all[i];
    bool newer = false;  // (a later line for the same title: this one is over)
    for (size_t j = i + 1; j < all.size(); ++j)
      newer = newer || all[j].title == n.title;
    if (!newer && n.title < 23 && today <= n.day + 42 &&
        (Call(x, base, __imp__sub_82A39FC8, n.title, 0, 1) & 0xFFFF) == kNobody)
      open.push_back(n);
  }
  return open;
}
// the semi-final pair p (0: 1 v 4, 1: 2 v 3), decided?
bool SemiDecided(const Tourney &n, int p) {
  const u32 a = n.seed[p ? 1 : 0], b = n.seed[p ? 2 : 3];
  return std::find(n.winners.begin(), n.winners.end(), a) != n.winners.end() ||
         std::find(n.winners.begin(), n.winners.end(), b) != n.winners.end();
}
}  // namespace

bool UltimateTournamentsOn() { return UltimateOn(REXCVAR_GET(wwe12_universe_tournaments)); }

namespace {
// the title's ranking's first four free Superstars (in use, not injured)
std::vector<u32> TourneySeeds(const PPCContext &x, u8 *base, u32 u, u32 title) {
  static u32 s_rank = 0;
  if (!s_rank)
    s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  if (!s_rank)
    return {};
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, title, s_rank, 180), 180);
  Call(x, base, __imp__sub_826CE098, view);
  std::vector<u32> seeds;
  for (u32 k = 0; k < n && seeds.size() < 9; ++k) {  // (9: 8 for a bracket, one may be the champion who loses it)
    const u32 id = bd::mem::load<u32>(s_rank + k * 32);
    if (id >= 512 || !Call(x, base, __imp__sub_826D3218, id, 1))
      continue;
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    if (index < 0 || (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u))
      continue;  // (injured)
    seeds.push_back(id);
  }
  return seeds;
}
}  // namespace

// can a weekly show's single title be vacated (a tournament possible: 4 free contenders)? (VACATE TITLE's check)
bool UltimateTourneyPossible(const PPCContext &in, u8 *base, u32 title) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || title >= 23)
    return false;
  std::vector<u32> seeds = TourneySeeds(x, base, u, title);
  const u32 champ = Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;  // (not in his own tournament)
  seeds.erase(std::remove(seeds.begin(), seeds.end(), champ), seeds.end());
  return seeds.size() >= 4;
}

namespace {
thread_local u32 t_seed_title = 0xFF;
thread_local std::vector<u32> t_seeds;  // taken before the title was vacated
bool ShowTitle(const PPCContext &x, u8 *base, u32 u, u32 title) {
  if (title >= 23 || Call(x, base, __imp__sub_82A39CE8, title))
    return false;  // (a tag title: no tournament)
  for (u32 show = 0; show < 3; ++show)
    if (bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 904 + title) != 0)
      return true;
  return false;
}
}  // namespace

bool UltimateBeforeVacate(const PPCContext &in, u8 *base, u32 title) {
  t_seed_title = 0xFF;
  t_seeds.clear();
  if (!UltimateTournamentsOn() || title >= 23)
    return true;  // (as the game)
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || !ShowTitle(x, base, u, title))
    return true;  // (a title no show uses: as the game)
  std::vector<u32> seeds = TourneySeeds(x, base, u, title);
  // (the champion who loses it is not in its tournament)
  const u32 champ = Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF;
  seeds.erase(std::remove(seeds.begin(), seeds.end(), champ), seeds.end());
  if (seeds.size() < 4) {  // (never vacant: the show would find nobody for its matches, see VACATE TITLE)
    BD_INFO("[univers] tournament: title {} not vacated, only {} free contenders", title, seeds.size());
    return false;
  }
  seeds.resize(seeds.size() >= 8 ? 8 : 4);  // (2.0: 8 when 8 are free)
  t_seed_title = title;  // (the player's vacate: its tournament announced back on the Universe menu)
  t_seeds = std::move(seeds);
  return true;
}

namespace {
struct VacantAsk {
  u32 title;
  std::vector<u32> seeds;
};
std::mutex g_vacant_lock;
std::vector<VacantAsk> g_vacant_ask;  // show titles the player vacated, for the question

std::vector<u32> SeedOrder(const std::vector<u32> &ranked);  // (2.0 brackets, below)

// (2.0) a bracket of 8 when 8 are free, else 4 (kind 0: the title's; rounds on the shows that have the title)
void StartTourney(u32 title, u32 day, const std::vector<u32> &free) {
  const std::vector<u32> ranked(free.begin(), free.begin() + (free.size() >= 8 ? 8 : 4));
  std::string line = fmt::format("bracket {} 0 {} 255 255 {}", day, title, ranked.size());
  for (const u32 id : SeedOrder(ranked))
    line += fmt::format(" {}", id);
  AppendStats({line});
  if (ranked.size() == 8)
    QueueNews3(kMoreEvent + kTourneyStart8, ranked[0], ranked[1], ranked[2], title | (5u << 8));
  else
    QueueNews3(kMoreEvent + kTourneyStart, ranked[0], ranked[1], ranked[2], title);
  BD_INFO("[univers] tournament: title {} vacant, {}", title, line);
}
}  // namespace

// a title's place 0 became nobody: a tournament, for a weekly show's title (fewer than 4 free contenders, or called
// again for a tournament given up: the ranking's first takes the title, it never stays vacant)
void UltimateTitleVacated(const PPCContext &in, u8 *base, u32 title) {
  if (!UltimateTournamentsOn() || title >= 23 || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || Call(x, base, __imp__sub_82A39CE8, title))  // (a tag title: not here)
    return;
  bool used = false;
  for (u32 show = 0; show < 3; ++show)
    used = used || bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 904 + title) != 0;
  if (!used)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  if (t_seed_title == title) {  // the player's: the question when back on the Universe menu
    std::lock_guard<std::mutex> lock(g_vacant_lock);
    g_vacant_ask.push_back({title, t_seeds});
    t_seed_title = 0xFF;
    BD_INFO("[univers] tournament: title {} vacated by the player, {} contenders: to ask", title,
            g_vacant_ask.back().seeds.size());
    return;
  }
  // (a tournament given up: another one if 4 are free, else the title stays vacant - "tourneyend" ends the retries)
  const std::vector<u32> seeds = TourneySeeds(x, base, u, title);
  if (seeds.size() < 4) {
    AppendStats({fmt::format("tourneyend {} {}", title, day)});
    BD_INFO("[univers] tournament: title {} stays vacant, only {} free contenders", title, seeds.size());
    return;
  }
  StartTourney(title, day, seeds);
}

void UltimateAskVacant(const PPCContext &in, u8 *base) {
  VacantAsk v;
  {
    std::lock_guard<std::mutex> lock(g_vacant_lock);
    if (g_vacant_ask.empty())
      return;
    v = g_vacant_ask.front();
    g_vacant_ask.erase(g_vacant_ask.begin());
  }
  static const char *const kTourneyNow[5] = {
      "The %s is vacant.\nA %u-man tournament will crown the next champion.",
      "Le %s est vacant.\nUn tournoi \xC3\xA0 %u d\xC3\xA9signera le prochain champion.",
      "Der %s ist vakant.\nEin Turnier mit %u bestimmt den n\xC3\xA4" "chsten Champion.",
      "El %s est\xC3\xA1 vacante.\nUn torneo de %u decidir\xC3\xA1 el pr\xC3\xB3ximo campe\xC3\xB3n.",
      "Il %s \xC3\xA8 vacante.\nUn torneo a %u decider\xC3\xA0 il prossimo campione."};
  static const char *const kFew[5] = {"The %s stays vacant (fewer than 4 free contenders for a tournament).",
                                      "Le %s reste vacant (moins de 4 pr\xC3\xA9tendants libres pour un tournoi).",
                                      "Der %s bleibt vakant (weniger als 4 freie Herausforderer f\xC3\xBCr ein Turnier).",
                                      "El %s queda vacante (menos de 4 aspirantes libres para un torneo).",
                                      "Il %s resta vacante (meno di 4 sfidanti liberi per un torneo)."};
  const std::string name = TitleName(in, base, v.title);
  const int lang = int(CurrentLang());
  char text[512];
  if (v.seeds.size() < 4) {
    std::snprintf(text, sizeof(text), kFew[lang], name.c_str());
    Inform(in, base, text);
    return;
  }
  // (LEAVE IT VACANT removed, user 2026-11-20: a vacant show title empties its ranking and the show's cards)
  if (const u32 u = Call(in, base, __imp__sub_82683A30, 0))
    StartTourney(v.title, bd::mem::load<u32>(u + kUniverseDay), v.seeds);
  std::snprintf(text, sizeof(text), kTourneyNow[lang], name.c_str(), v.seeds.size() >= 8 ? 8u : 4u);
  Inform(in, base, text);
}

// a singles result: a semi-final's winner
void UltimateTournamentResult(u32 a, u32 b, u32 winner) {
  if (!UltimateTournamentsOn() || winner >= 512)
    return;
  std::ifstream f(StatsFile());
  std::string line;
  u32 t = 0, d = 0, s[4] = {}, w = 0;
  std::vector<std::pair<u32, u32>> found;  // {title, day} of the semi-finals this pair is
  std::set<std::string> done;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "tourney %u %u %u %u %u %u", &t, &d, &s[0], &s[1], &s[2], &s[3]) == 6) {
      const bool sf1 = (a == s[0] && b == s[3]) || (a == s[3] && b == s[0]);
      const bool sf2 = (a == s[1] && b == s[2]) || (a == s[2] && b == s[1]);
      if (sf1 || sf2)
        found.push_back({t, d});
    } else if (std::sscanf(line.c_str(), "tourneysf %u %u %u", &t, &d, &w) == 3) {
      done.insert(fmt::format("{} {} {}", t, d, w));
    }
  }
  for (auto [title, day] : found) {
    if (done.count(fmt::format("{} {} {}", title, day, a)) || done.count(fmt::format("{} {} {}", title, day, b)))
      continue;
    AppendStats({fmt::format("tourneysf {} {} {}", title, day, winner)});
    BD_INFO("[univers] tournament: title {}: {} wins a semi-final", title, winner);
  }
}

namespace {
// Before a weekly card's record i is written (UltimateBooking): a semi-final or the final of an open tournament of
// this booker's titles; true when placed (t_rematch_title then names the final's title, made the title's match after)
bool TourneyBooking(const PPCContext &x, u8 *base, u32 booker, u32 rec, u32 day,
                    const std::function<bool(u32)> &on_card, const std::function<bool(u32)> &injured) {
  if (!UltimateTournamentsOn())
    return false;
  for (const Tourney &n : OpenTourneys(x, base, day)) {
    bool ours = false;
    for (u32 t = 0; t < 4; ++t)
      ours = ours || bd::mem::load<u32>(booker + 4 + 4 * t) == n.title;
    if (!ours)
      continue;
    u32 a = 512, b = 512;
    if (n.winners.size() >= 2) {  // the final
      a = n.winners[0], b = n.winners[1];
    } else {
      for (int p = 0; p < 2 && a >= 512; ++p) {
        const u32 s1 = n.seed[p ? 1 : 0], s2 = n.seed[p ? 2 : 3];
        if (!SemiDecided(n, p) && !on_card(s1) && !on_card(s2) && !injured(s1) && !injured(s2))
          a = s1, b = s2;
      }
    }
    if (a >= 512 || b >= 512 || on_card(a) || on_card(b) || injured(a) || injured(b))
      continue;
    bd::mem::store<u32>(rec + 40, a);
    bd::mem::store<u32>(rec + 40 + 32, b);
    bd::mem::store<u32>(rec + 40 + 28, 0);
    bd::mem::store<u32>(rec + 40 + 32 + 28, 0);
    t_tourney_match = n.winners.size() >= 2 ? 2 : 1;
    if (n.winners.size() >= 2) {
      t_rematch_title = n.title;  // (the final: the title's match)
      const std::string key = fmt::format("news tourneyfinal {} {}", n.title, n.day);
      if (!NewsDone(key)) {
        AppendStats({key});
        QueueNews3(kMoreEvent + kTourneyFinal, a, b, 512, n.title);
      }
    }
    BD_INFO("[univers] tournament: title {} {}: {} v {}", n.title, n.winners.size() >= 2 ? "final" : "semi-final",
            a, b);
    return true;
  }
  return false;
}

}  // namespace

// a pair of a semi-final of an open tournament (MATCH CARDS' header)?
bool UltimateTourneySemi(const PPCContext &x, u8 *base, u32 a, u32 b, u32 day) {
  if (!UltimateTournamentsOn())
    return false;
  for (const Tourney &n : OpenTourneys(x, base, day))
    for (int p = 0; p < 2; ++p) {
      const u32 s1 = n.seed[p ? 1 : 0], s2 = n.seed[p ? 2 : 3];
      if (((a == s1 && b == s2) || (a == s2 && b == s1)) && !SemiDecided(n, p))
        return true;
    }
  return false;
}

// a vacant title's "champion" slot (template code 0, param 1) asks the ranking's #1 (sub_826EF468's hook)
bool UltimateVacantTitle(const PPCContext &x, u8 *base, u32 title) {
  return UltimateTournamentsOn() && title < 23 && (Call(x, base, __imp__sub_82A39FC8, title, 0, 1) & 0xFFFF) == kNobody;
}

// ---- tournaments 2.0: brackets of 4 / 8 / 16 (a vacant title's, the King of the Ring) ------------------------------
// (Bracket, LoadBrackets: with the stats' loaders.) One round a card: the lowest round's matches whose two Superstars
// are known go, as singles matches without title nor story (as the 4-man tournament's semi-finals), on the host's
// weekly cards (a vacant title's: a show that has the title); the final on the PPV chosen, when that PPV's card is
// made (else, once that PPV is over, on the host's next card). The results come from the match results hook (a
// singles match between an open bracket's due pair: "bwin"). An injured Superstar forfeits his match when it is due
// (not the final: it waits). Open: not ended, no winner yet, 16 weeks at most, and a vacant title's while the title
// is vacant (the final is the title's match: its winner takes it). The King of the Ring's winner: a "kotr" line, a
// news and a match for a major title ("kotrshot <id> <title> <day>"): on the next PPV whose card has that title's
// match he takes the challenger's place, else (or after 5 weeks, on a weekly card of a show that has the title) a
// singles match against the champion made the title's match; then "kotrshotdone <id> <title> <day of the shot>".
namespace {
constexpr u32 kBracketVacant = 0, kBracketKotr = 1;
constexpr u32 kBracketGrace = 21;  // days a due match may wait before its winner is declared
void KotrCrowned(const PPCContext &in, u8 *base, u32 id, u32 day);

std::vector<Bracket> OpenBrackets(const PPCContext &x, u8 *base, u32 today) {
  std::vector<Bracket> open;
  for (Bracket &b : LoadBrackets()) {
    if (b.ended || b.day > today || today > b.day + 112 || b.Winner() < 512)
      continue;
    if (b.kind == kBracketVacant &&
        (b.title >= 23 || (Call(x, base, __imp__sub_82A39FC8, b.title, 0, 1) & 0xFFFF) != kNobody))
      continue;
    open.push_back(std::move(b));
  }
  return open;
}

// the day of a PPV's show at or after `from` (~0u: not on the calendar)
u32 PpvDayFrom(u32 u, u32 ppv, u32 from) {
  const u32 slot = PpvSlot(u, ppv);
  if (slot >= 48)
    return ~0u;
  u32 d = from / 336 * 336 + slot * 7 + (OnSaturday(ppv) ? 5 : 6);
  if (d < from)
    d += 336;
  return d;
}

// the PPV whose card is being made: this week's, else next week's (as PpvCardNews)
u32 BookedPpv(u32 u, u32 day) {
  const u32 now = (day / 28) % 12 * 4 + (day / 7) % 4;
  const u8 here = bd::mem::load<u8>(u + kPpvTable + now);
  return here >= 10 && here <= 22 ? here : bd::mem::load<u8>(u + kPpvTable + (now + 1) % 48);
}

// the bracket's order of seeds ranked 1..n: 1 v n, ... (the best two meet in the final at the latest)
std::vector<u32> SeedOrder(const std::vector<u32> &ranked) {
  static const u32 k4[] = {0, 3, 1, 2}, k8[] = {0, 7, 3, 4, 1, 6, 2, 5},
                   k16[] = {0, 15, 7, 8, 3, 12, 4, 11, 1, 14, 6, 9, 2, 13, 5, 10};
  const u32 *order = ranked.size() == 16 ? k16 : ranked.size() == 8 ? k8 : k4;
  std::vector<u32> out;
  for (size_t i = 0; i < ranked.size(); ++i)
    out.push_back(ranked[order[i]]);
  return out;
}

struct KotrShot {
  u32 id, title, day;
};
std::vector<KotrShot> PendingShots(u32 today) {
  std::vector<KotrShot> shots;
  std::ifstream f(StatsFile());
  std::string line;
  u32 id = 0, title = 0, day = 0;
  while (std::getline(f, line)) {
    if (std::sscanf(line.c_str(), "kotrshot %u %u %u", &id, &title, &day) == 3 && day <= today && today <= day + 84)
      shots.push_back({id, title, day});
    else if (std::sscanf(line.c_str(), "kotrshotdone %u %u %u", &id, &title, &day) == 3)
      shots.erase(std::remove_if(shots.begin(), shots.end(),
                                 [&](const KotrShot &s) { return s.id == id && s.title == title && s.day == day; }),
                  shots.end());
  }
  return shots;
}

// any tournament work for the cards (a bracket that may be open, a King of the Ring's title shot)
bool TourneyWork(u32 today) {
  for (const Bracket &b : LoadBrackets())
    if (!b.ended && b.day <= today && today <= b.day + 112 && b.Winner() >= 512)
      return true;
  return !PendingShots(today).empty();
}

// a show (0-2) that has this title
bool BookerHasTitle(u32 booker, u32 title) {
  for (u32 t = 0; t < 4; ++t)
    if (bd::mem::load<u32>(booker + 4 + 4 * t) == title)
      return true;
  return false;
}

// Before a card's record i is written: a bracket's due match (show: 0-2 a weekly show's booker, -1 the PPV booker).
bool BracketBooking(const PPCContext &x, u8 *base, u32 u, u32 booker, int show, u32 rec, u32 day,
                    const std::function<bool(u32)> &on_card, const std::function<bool(u32)> &injured) {
  for (Bracket b : OpenBrackets(x, base, day)) {
    // forfeits (an injured Superstar whose match is due, not in the final; both injured: it waits)
    for (bool again = true; again;) {
      again = false;
      for (const auto &m : b.Pending())
        if (m[2] + 1 < b.Rounds() && injured(m[0]) != injured(m[1])) {
          const u32 w = injured(m[0]) ? m[1] : m[0];
          AppendStats({fmt::format("bwin {} {} {}", b.day, b.kind, w)});
          ++b.wins[w];
          again = true;
          BD_INFO("[univers] tournament {}/{}: {} goes through, {} is injured", b.day, b.kind, w,
                  injured(m[0]) ? m[0] : m[1]);
          break;
        }
    }
    auto due = b.Pending();
    if (due.empty())
      continue;
    bool final = due[0][2] + 1 == b.Rounds();
    if (show < 0) {  // the PPV's card: only its final, on the PPV chosen
      if (!final || b.final_ppv < 10 || b.final_ppv > 22 || BookedPpv(u, day) != b.final_ppv)
        continue;
    } else {
      if (b.host < 3 ? u32(show) != b.host : !BookerHasTitle(booker, b.title))
        continue;
      if (final && b.final_ppv >= 10 && b.final_ppv <= 22) {
        const u32 d = PpvDayFrom(u, b.final_ppv, b.day);
        if (d != ~0u && day <= d)
          continue;  // (the PPV's, not yet over)
      }
    }
    // (a pair's first card that could have it: "bdue"; still not played kBracketGrace days later, its winner is
    // declared: a coin toss (not a vacant title's final: its winner takes the title in the match))
    bool declared = false;
    for (const auto &m : due) {
      const u32 since = b.DueSince(m[0], m[1]);
      if (since == ~0u) {
        AppendStats({fmt::format("bdue {} {} {} {} {}", b.day, b.kind, m[0], m[1], day)});
        b.due_since.emplace(std::make_pair(std::min(m[0], m[1]), std::max(m[0], m[1])), day);
      } else if (day >= since + kBracketGrace && !(final && b.kind == kBracketVacant)) {
        static std::mt19937 s_coin{std::random_device{}()};
        const u32 w = s_coin() & 1 ? m[0] : m[1];
        AppendStats({fmt::format("bwin {} {} {}", b.day, b.kind, w)});
        ++b.wins[w];
        declared = true;
        BD_INFO("[univers] tournament {}/{}: {} declared winner of his round {} match against {} (due since day {})",
                b.day, b.kind, w, m[2] + 1, w == m[0] ? m[1] : m[0], since);
        if (b.kind == kBracketKotr && b.Winner() < 512)
          KotrCrowned(x, base, b.Winner(), day);
      }
    }
    if (declared) {
      due = b.Pending();
      if (due.empty() || (due[0][2] + 1 == b.Rounds()) != final)
        continue;  // (a new round: from the next card on)
    }
    // where a Superstar of the pair is on this card: 0 nowhere (or in this match), 1 in a match already written (not
    // this week), else his place in a match not written yet (who he replaces here takes it, as PlaceQualified)
    const u32 i = (rec - booker - 20) / 1320;
    const auto where = [&](u32 id) -> u32 {
      for (u32 k = 0; k < 8; ++k) {
        const u32 r = booker + 20 + k * 1320;
        if (r == rec || bd::mem::load<u32>(r + 8) != 1)
          continue;
        for (u32 q = 0; q < std::min<u32>(bd::mem::load<u32>(r + 16), 8); ++q)
          if (bd::mem::load<u32>(r + 40 + q * 32) == id)
            return k < i ? 1 : r + 40 + q * 32;
      }
      return 0;
    };
    for (const auto &m : due) {
      const u32 a = m[0], c = m[1];
      const u32 wa = where(a), wc = where(c);
      if (wa == 1 || wc == 1 || injured(a) || injured(c))
        continue;
      std::vector<u32> freed;  // (this match's Superstars not in the pair)
      for (const u32 o : {bd::mem::load<u32>(rec + 40), bd::mem::load<u32>(rec + 40 + 32)})
        if (o != a && o != c)
          freed.push_back(o);
      size_t f = 0;
      for (const u32 slot : {wa, wc})
        if (slot && f < freed.size()) {
          BD_INFO("[univers] tournament {}/{}: {} takes {}'s place in another match", b.day, b.kind, freed[f],
                  bd::mem::load<u32>(slot));
          bd::mem::store<u32>(slot, freed[f++]);
        }
      bd::mem::store<u32>(rec + 40, a);
      bd::mem::store<u32>(rec + 40 + 32, c);
      bd::mem::store<u32>(rec + 40 + 28, 0);
      bd::mem::store<u32>(rec + 40 + 32 + 28, 0);
      t_tourney_match = final ? 2 : 1;
      if (final && b.kind == kBracketVacant)
        t_rematch_title = b.title;  // (the final: the title's match)
      if (final) {
        const std::string key = fmt::format("news bracketfinal {} {}", b.day, b.kind);
        if (!NewsDone(key)) {
          AppendStats({key});
          if (b.kind == kBracketKotr)
            QueueNews3(kMoreEvent + kKotrFinal, a, c, 512, 0xFF);
          else
            QueueNews3(kMoreEvent + kTourneyFinal, a, c, 512, b.title);
        }
      }
      BD_INFO("[univers] tournament {}/{}: round {} of {}: {} v {}{}", b.day, b.kind, m[2] + 1, b.Rounds(), a, c,
              show < 0 ? " (PPV)" : "");
      return true;
    }
  }
  return false;
}

// Before a card's record i is written: a King of the Ring's title shot (see above).
bool KotrShotBooking(const PPCContext &x, u8 *base, u32 booker, int show, u32 rec, u32 i, u32 day,
                     const std::function<bool(u32)> &on_card, const std::function<bool(u32)> &injured) {
  for (const KotrShot &s : PendingShots(day)) {
    const u32 champ = Call(x, base, __imp__sub_82A39FC8, s.title, 0, 1) & 0xFFFF;
    if (champ >= 512 || champ == s.id) {  // (vacant, or he became champion: nothing more to give)
      AppendStats({fmt::format("kotrshotdone {} {} {}", s.id, s.title, s.day)});
      continue;
    }
    if (day <= s.day || injured(s.id) || injured(champ))
      continue;
    // the PPV's card: the title's match there (at its first record's writing, the card is all planned) gets him as
    // the challenger (swapped with his place elsewhere on the card)
    if (show < 0 && i == 0) {
      for (u32 j = 0; j < 8; ++j) {
        const u32 r = booker + 20 + j * 1320;
        if (bd::mem::load<u32>(r + 8) != 1 || bd::mem::load<u32>(r + 16) != 2 || bd::mem::load<u32>(r + 4) != s.title)
          continue;
        const u32 p0 = bd::mem::load<u32>(r + 40), p1 = bd::mem::load<u32>(r + 72);
        if (p0 != champ && p1 != champ)
          continue;
        const u32 at = r + (p0 == champ ? 72 : 40), old = bd::mem::load<u32>(at);
        if (old == s.id)
          break;  // (already his)
        for (u32 k = 0; k < 8; ++k) {  // his place elsewhere: the old challenger takes it
          const u32 o = booker + 20 + k * 1320;
          for (u32 q = 0; o != r && q < std::min<u32>(bd::mem::load<u32>(o + 16), 8); ++q)
            if (bd::mem::load<u32>(o + 40 + q * 32) == s.id)
              bd::mem::store<u32>(o + 40 + q * 32, old);
        }
        bd::mem::store<u32>(at, s.id);
        bd::mem::store<u32>(at + 28, 0);
        AppendStats({fmt::format("kotrshotdone {} {} {}", s.id, s.title, s.day)});
        BD_INFO("[univers] King of the Ring: {} takes {}'s place against champion {} (title {}, PPV match {})", s.id,
                old, champ, s.title, j);
        return false;  // (record i itself is left as it is)
      }
    }
    if (bd::mem::load<u32>(rec + 16) != 2 || bd::mem::load<u32>(rec + 12) || bd::mem::load<u32>(rec + 28) ||
        bd::mem::load<u32>(rec + 24) || on_card(s.id) || on_card(champ))
      continue;
    if (show >= 0 && (day < s.day + 35 || !BookerHasTitle(booker, s.title)))
      continue;
    bd::mem::store<u32>(rec + 40, champ);
    bd::mem::store<u32>(rec + 72, s.id);
    bd::mem::store<u32>(rec + 40 + 28, 0);
    bd::mem::store<u32>(rec + 72 + 28, 0);
    t_rematch_title = s.title;  // (made the title's match after)
    AppendStats({fmt::format("kotrshotdone {} {} {}", s.id, s.title, s.day)});
    BD_INFO("[univers] King of the Ring: {}'s title shot against {} (title {}, match {})", s.id, champ, s.title, i);
    return true;
  }
  return false;
}

// the King of the Ring is crowned: his line, a news, his title shot (his show's major title, else the other's)
void KotrCrowned(const PPCContext &in, u8 *base, u32 id, u32 day) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800, out = view + 0x200;
  std::vector<u32> majors;  // the shows' major titles, his show's first
  Call(x, base, __imp__sub_826CDC48, view);
  for (u32 k = 0; k < 2; ++k) {
    const u32 show = Call(x, base, __imp__sub_826CCB88, view, k);
    if (!show || !bd::mem::load<u32>(show))
      continue;
    for (u32 t = 0; t < 4; ++t)
      bd::mem::store<u32>(out + t * 4, 23);
    Call(x, base, __imp__sub_826CC180, show, out);
    const u32 major = bd::mem::load<u32>(out);
    if (major < 23 && std::find(majors.begin(), majors.end(), major) == majors.end()) {
      if (Call(x, base, __imp__sub_826CC0B8, show, id))
        majors.insert(majors.begin(), major);
      else
        majors.push_back(major);
    }
  }
  Call(x, base, __imp__sub_826CE098, view);
  u32 title = 0xFF;
  for (const u32 t : majors) {
    const u32 champ = Call(x, base, __imp__sub_82A39FC8, t, 0, 1) & 0xFFFF;
    if (champ < 512 && champ != id && Call(x, base, __imp__sub_82A39EF8, id, t, 1)) {
      title = t;
      break;
    }
  }
  std::vector<std::string> lines{fmt::format("kotr {} {}", id, day)};
  if (title < 23)
    lines.push_back(fmt::format("kotrshot {} {} {}", id, title, day));
  AppendStats(lines);
  QueueNews3(kMoreEvent + (title < 23 ? kKotrWinner : kKotrCrowned), id, 512, 512, title < 23 ? title : 0xFF);
  BD_INFO("[univers] King of the Ring: {} is crowned (title shot: {})", id, title);
}
}  // namespace

// a singles result (a draw: nothing): an open bracket's due match won
void BracketResult(const PPCContext &in, u8 *base, u32 a, u32 b, u32 winner, u32 day) {
  if (winner >= 512)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (Bracket &n : OpenBrackets(x, base, day))
    for (const auto &m : n.Pending())
      if ((m[0] == a && m[1] == b) || (m[0] == b && m[1] == a)) {
        AppendStats({fmt::format("bwin {} {} {}", n.day, n.kind, winner)});
        ++n.wins[winner];
        BD_INFO("[univers] tournament {}/{}: {} wins his round {} match", n.day, n.kind, winner, m[2] + 1);
        if (n.kind == kBracketKotr && n.Winner() < 512)
          KotrCrowned(x, base, n.Winner(), day);
        break;
      }
}

// MATCH CARDS' header of an open bracket's due match ("" when it is none): "KING OF THE RING: SEMI-FINAL"...
std::string BracketHeader(const PPCContext &in, u8 *base, u32 a, u32 b, u32 day) {
  static const char *const kRound[4][5] = {
      {"FINAL", "FINALE", "FINALE", "FINAL", "FINALE"},
      {"SEMI-FINAL", "DEMI-FINALE", "HALBFINALE", "SEMIFINAL", "SEMIFINALE"},
      {"QUARTER-FINAL", "QUART DE FINALE", "VIERTELFINALE", "CUARTOS DE FINAL", "QUARTI DI FINALE"},
      {"FIRST ROUND", "1ER TOUR", "ERSTE RUNDE", "PRIMERA RONDA", "PRIMO TURNO"}};
  static const char *const kTourney[5] = {"TOURNAMENT", "TOURNOI", "TURNIER", "TORNEO", "TORNEO"};
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (const Bracket &n : OpenBrackets(x, base, day))
    for (const auto &m : n.Pending())
      if ((m[0] == a && m[1] == b) || (m[0] == b && m[1] == a)) {
        const u32 left = std::min<u32>(n.Rounds() - 1 - m[2], 3);
        return std::string(n.kind == kBracketKotr ? "KING OF THE RING" : kTourney[CurrentLang()]) + ": " +
               kRound[left][CurrentLang()];
      }
  return {};
}

// a vacant title decided by an open bracket (its game's title matches are not title matches)
bool BracketTitleOpen(const PPCContext &x, u8 *base, u32 title, u32 day) {
  for (const Bracket &n : OpenBrackets(x, base, day))
    if (n.kind == kBracketVacant && n.title == title)
      return true;
  return false;
}

// ---- EDIT UNIVERSE > TOURNAMENTS: create a King of the Ring, cancel a tournament (the game's choice boxes) ----------
namespace {
struct TourneyWords {
  const char *menu, *create, *cancel, *size, *superstars, *who, *best, *random, *host, *final, *on_host, *at_ppv,
      *already, *few, *none, *created, *cancelled, *no_show, *mine, *pick, *rest;
};
const TourneyWords &TWords() {
  static const TourneyWords kWords[5] = {
      {"TOURNAMENTS", "CREATE A KING OF THE RING", "CANCEL A TOURNAMENT", "HOW MANY SUPERSTARS?", "SUPERSTARS",
       "WHICH SUPERSTARS?", "THE BEST RANKED", "AT RANDOM", "ROUNDS ON WHICH SHOW?", "WHERE IS THE FINAL?", "ON %s",
       "AT %s", "A King of the Ring is already under way.",
       "Not enough free Superstars (men, not injured) for this tournament.", "No tournament under way.",
       "KING OF THE RING: %u Superstars, one round a week on %s, final %s.\n"
       "The bracket: RANKINGS, then Y, section TOURNAMENTS.",
       "Tournament cancelled: %s.", "No weekly show on the calendar.", "MY CHOICE", "SUPERSTAR %u OF %u?",
       "THE REST AT RANDOM"},
      {"TOURNOIS", "CR\xC3\x89" "ER UN KING OF THE RING", "ANNULER UN TOURNOI", "COMBIEN DE SUPERSTARS ?", "SUPERSTARS",
       "QUELLES SUPERSTARS ?", "LES MIEUX CLASS\xC3\x89" "ES", "AU HASARD", "LES TOURS DANS QUELLE \xC3\x89MISSION ?",
       "O\xC3\x99 A LIEU LA FINALE ?", "DANS %s", "\xC3\x80 %s", "Un King of the Ring est d\xC3\xA9j\xC3\xA0 en cours.",
       "Pas assez de Superstars libres (hommes, non bless\xC3\xA9s) pour ce tournoi.", "Aucun tournoi en cours.",
       "KING OF THE RING : %u Superstars, un tour par semaine dans %s, finale %s.\n"
       "L'arbre : RANKINGS, puis Y, section TOURNOIS.",
       "Tournoi annul\xC3\xA9 : %s.", "Aucune \xC3\xA9mission hebdomadaire au calendrier.", "MON CHOIX",
       "SUPERSTAR %u SUR %u ?", "LE RESTE AU HASARD"},
      {"TURNIERE", "KING OF THE RING ERSTELLEN", "TURNIER ABSAGEN", "WIE VIELE SUPERSTARS?", "SUPERSTARS",
       "WELCHE SUPERSTARS?", "DIE BESTPLATZIERTEN", "ZUF\xC3\x84LLIG", "RUNDEN IN WELCHER SHOW?", "WO IST DAS FINALE?",
       "IN %s", "BEI %s", "Ein King of the Ring l\xC3\xA4uft bereits.",
       "Nicht genug freie Superstars (M\xC3\xA4nner, unverletzt) f\xC3\xBCr dieses Turnier.", "Kein Turnier im Gange.",
       "KING OF THE RING: %u Superstars, eine Runde pro Woche in %s, Finale %s.\n"
       "Der Turnierbaum: RANKINGS, dann Y, Bereich TURNIERE.",
       "Turnier abgesagt: %s.", "Keine w\xC3\xB6" "chentliche Show im Kalender.", "MEINE WAHL",
       "SUPERSTAR %u VON %u?", "DER REST ZUF\xC3\x84LLIG"},
      {"TORNEOS", "CREAR UN KING OF THE RING", "CANCELAR UN TORNEO", "\xC2\xBF" "CU\xC3\x81NTAS SUPERSTARS?",
       "SUPERSTARS", "\xC2\xBFQU\xC3\x89 SUPERSTARS?", "LAS MEJOR CLASIFICADAS", "AL AZAR",
       "\xC2\xBFRONDAS EN QU\xC3\x89 SHOW?", "\xC2\xBF" "D\xC3\x93NDE ES LA FINAL?", "EN %s", "EN %s",
       "Ya hay un King of the Ring en curso.",
       "No hay suficientes Superstars libres (hombres, sin lesiones) para este torneo.",
       "No hay ning\xC3\xBAn torneo en curso.",
       "KING OF THE RING: %u Superstars, una ronda por semana en %s, final %s.\n"
       "El cuadro: RANKINGS, luego Y, secci\xC3\xB3n TORNEOS.",
       "Torneo cancelado: %s.", "No hay ning\xC3\xBAn show semanal en el calendario.", "MI ELECCI\xC3\x93N",
       "\xC2\xBFSUPERSTAR %u DE %u?", "EL RESTO AL AZAR"},
      {"TORNEI", "CREA UN KING OF THE RING", "ANNULLA UN TORNEO", "QUANTE SUPERSTAR?", "SUPERSTAR", "QUALI SUPERSTAR?",
       "LE MEGLIO CLASSIFICATE", "A CASO", "TURNI IN QUALE SHOW?", "DOVE SI SVOLGE LA FINALE?", "A %s", "A %s",
       "Un King of the Ring \xC3\xA8 gi\xC3\xA0 in corso.",
       "Non ci sono abbastanza Superstar libere (uomini, non infortunati) per questo torneo.",
       "Nessun torneo in corso.",
       "KING OF THE RING: %u Superstar, un turno a settimana a %s, finale %s.\n"
       "Il tabellone: RANKINGS, poi Y, sezione TORNEI.",
       "Torneo annullato: %s.", "Nessuno show settimanale nel calendario.", "A MIA SCELTA",
       "SUPERSTAR %u DI %u?", "IL RESTO A CASO"}};
  return kWords[CurrentLang()];
}

std::string Printf(const char *format, const std::string &a) {
  char text[512];
  std::snprintf(text, sizeof(text), format, a.c_str());
  return text;
}

// a bracket's name: "KING OF THE RING - YEAR 2", "TOURNAMENT: <title>"
std::string BracketName(const PPCContext &in, u8 *base, const Bracket &b) {
  static const char *const kTourney[5] = {"TOURNAMENT", "TOURNOI", "TURNIER", "TORNEO", "TORNEO"};
  if (b.kind == kBracketKotr)
    return "KING OF THE RING  -  " + Format(HWords().year, std::to_string(b.day / 336 + 1));
  return std::string(kTourney[CurrentLang()]) + ":  " + (b.title < 23 ? TitleName(in, base, b.title) : "?");
}

// a King of the Ring's Superstars: men in use, not injured, not a major title's champion; the best ranked first
// (the shows' major titles' rankings, one each in turn), the others at random
std::vector<u32> KotrEntrants(const PPCContext &in, u8 *base, u32 n, bool best) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  static u32 s_rank = 0;
  if (!s_rank)
    s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || !s_rank)
    return {};
  const u32 view = x.r1.u32 + 0x800, out = view + 0x200;
  std::vector<u32> majors;
  Call(x, base, __imp__sub_826CDC48, view);
  for (u32 k = 0; k < 2; ++k) {
    const u32 show = Call(x, base, __imp__sub_826CCB88, view, k);
    if (!show || !bd::mem::load<u32>(show))
      continue;
    for (u32 t = 0; t < 4; ++t)
      bd::mem::store<u32>(out + t * 4, 23);
    Call(x, base, __imp__sub_826CC180, show, out);
    if (const u32 major = bd::mem::load<u32>(out); major < 23)
      majors.push_back(major);
  }
  std::vector<std::vector<u32>> ranked(majors.size());
  for (size_t m = 0; best && m < majors.size(); ++m) {
    const u32 count = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, majors[m], s_rank, 180), 180);
    for (u32 k = 0; k < count; ++k)
      ranked[m].push_back(bd::mem::load<u32>(s_rank + k * 32));
  }
  Call(x, base, __imp__sub_826CE098, view);
  std::set<u32> champions;
  for (const u32 t : majors)
    champions.insert(Call(x, base, __imp__sub_82A39FC8, t, 0, 1) & 0xFFFF);
  const auto ok = [&](u32 id) {
    if (id >= 373 || champions.count(id) || !Call(x, base, __imp__sub_826D3218, id, 1) ||
        Call(x, base, __imp__sub_82A32DB8, id))
      return false;
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    return index >= 0 && !(bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u);
  };
  std::vector<u32> picked;
  const auto take = [&](u32 id) {
    if (picked.size() < n && ok(id) && std::find(picked.begin(), picked.end(), id) == picked.end())
      picked.push_back(id);
  };
  for (size_t k = 0; best && picked.size() < n && k < 180; ++k)
    for (const auto &list : ranked)
      if (k < list.size())
        take(list[k]);
  std::vector<u32> others;
  for (u32 id = 0; id < 373; ++id)
    others.push_back(id);
  static std::mt19937 s_random{std::random_device{}()};
  std::shuffle(others.begin(), others.end(), s_random);
  for (const u32 id : others)
    take(id);
  return picked;
}

// (entrants: the player's choice, in his order (1st v 2nd, 3rd v 4th...); empty: the best ranked or at random)
void CreateKotr(const PPCContext &in, u8 *base, u32 n, bool best, u32 host, u32 final_ppv,
                std::vector<u32> entrants = {}) {
  const TourneyWords &w = TWords();
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  const bool chosen = !entrants.empty();
  if (!chosen)
    entrants = KotrEntrants(in, base, n, best);
  if (entrants.size() < n) {
    Inform(in, base, w.few);
    return;
  }
  if (!best && !chosen) {  // (at random: no seeds)
    static std::mt19937 s_random{std::random_device{}()};
    std::shuffle(entrants.begin(), entrants.end(), s_random);
  }
  std::string line = fmt::format("bracket {} {} 255 {} {} {}", day, kBracketKotr, host, final_ppv, n);
  for (const u32 id : best ? SeedOrder(entrants) : entrants)
    line += fmt::format(" {}", id);
  AppendStats({line});
  QueueNews3(kMoreEvent + kKotrStart, entrants[0], entrants[1], entrants[2], 0xFF | ((n - 3) << 8));
  BD_INFO("[univers] King of the Ring created: {}", line);
  const std::string where = final_ppv <= 22 ? Printf(w.at_ppv, ShowName(u, final_ppv) + "  (" +
                                                                     PpvWhen(in, base, u, final_ppv) + ")")
                                            : Printf(w.on_host, ShowName(u, host));
  char text[512];
  std::snprintf(text, sizeof(text), w.created, n, ShowName(u, host).c_str(), where.c_str());
  Inform(in, base, text);
}

// MY CHOICE: the Superstars one by one (a choice box of the free ones, RAW's then SmackDown's then the others, by
// name; its first line fills the rest at random), then the King of the Ring is created
void PickKotr(const PPCContext &in, u8 *base, u32 n, u32 host, u32 final_ppv, std::vector<u32> picked, size_t first) {
  const TourneyWords &w = TWords();
  const u32 u = Call(in, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  struct Entry {
    u32 brand;
    std::string name;
    u32 id;
  };
  std::vector<Entry> list;
  for (const u32 id : KotrEntrants(in, base, 373, false))
    if (std::find(picked.begin(), picked.end(), id) == picked.end())
      list.push_back({std::min<u32>(Call(in, base, __imp__sub_826D2B50, id), 2), NameOf(in, base, id), id});
  if (list.size() + picked.size() < n) {
    Inform(in, base, w.few);
    return;
  }
  std::sort(list.begin(), list.end(),
            [](const Entry &a, const Entry &b) { return std::tie(a.brand, a.name) < std::tie(b.brand, b.name); });
  std::vector<std::string> options{w.rest};
  std::vector<u32> pool;
  for (const Entry &e : list) {
    options.push_back(e.brand < 2 ? e.name + "  (" + ShowName(u, e.brand) + ")" : e.name);
    pool.push_back(e.id);
  }
  char question[128];
  std::snprintf(question, sizeof(question), w.pick, u32(picked.size() + 1), n);
  Choose(
      in, base, question, options,
      [n, host, final_ppv, picked, pool](const PPCContext &in, u8 *base, size_t k) mutable {
        if (k == 0) {  // the rest at random
          static std::mt19937 s_random{std::random_device{}()};
          std::shuffle(pool.begin(), pool.end(), s_random);
          for (size_t q = 0; q < pool.size() && picked.size() < n; ++q)
            picked.push_back(pool[q]);
        } else if (k - 1 < pool.size()) {
          picked.push_back(pool[k - 1]);
        }
        if (picked.size() >= n) {
          BD_INFO("[univers] King of the Ring: the player's {} Superstars chosen", n);
          CreateKotr(in, base, n, false, host, final_ppv, picked);
          return;
        }
        PickKotr(in, base, n, host, final_ppv, picked, k - k % (kMaxLines - 1));  // (the same page)
      },
      first);
}
}  // namespace

const char *TourneyMenuName() { return TWords().menu; }

void TourneyMenu(const PPCContext &in, u8 *base) {
  const TourneyWords &w = TWords();
  Choose(in, base, w.menu, {w.create, w.cancel}, [](const PPCContext &in, u8 *base, size_t pick) {
    const TourneyWords &w = TWords();
    const u32 u = Call(in, base, __imp__sub_82683A30, 0);
    if (!u)
      return;
    const u32 day = bd::mem::load<u32>(u + kUniverseDay);
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
    const std::vector<Bracket> open = OpenBrackets(x, base, day);
    if (pick == 1) {  // cancel one
      if (open.empty()) {
        Inform(in, base, w.none);
        return;
      }
      std::vector<std::string> names;
      for (const Bracket &b : open)
        names.push_back(BracketName(in, base, b));
      Choose(in, base, w.cancel, names, [open, names](const PPCContext &in, u8 *base, size_t k) {
        AppendStats({fmt::format("bend {} {}", open[k].day, open[k].kind)});
        BD_INFO("[univers] tournament {}/{} cancelled", open[k].day, open[k].kind);
        Inform(in, base, Printf(TWords().cancelled, names[k]));
      });
      return;
    }
    for (const Bracket &b : open)
      if (b.kind == kBracketKotr) {
        Inform(in, base, w.already);
        return;
      }
    Choose(in, base, w.size, {std::string("8 ") + w.superstars, std::string("16 ") + w.superstars},
           [](const PPCContext &in, u8 *base, size_t s) {
             const u32 n = s ? 16 : 8;
             const TourneyWords &w = TWords();
             Choose(in, base, w.who, {w.best, w.random, w.mine}, [n](const PPCContext &in, u8 *base, size_t who) {
               const TourneyWords &w = TWords();
               const u32 u = Call(in, base, __imp__sub_82683A30, 0);
               if (!u)
                 return;
               std::vector<u32> shows;  // the weekly shows 0-2 on the calendar
               for (u32 k = 0; k < 3; ++k)
                 for (u32 d = 0; d < 6; ++d)
                   if (bd::mem::load<u8>(u + kWeekTable + d) == k) {
                     shows.push_back(k);
                     break;
                   }
               if (shows.empty()) {
                 Inform(in, base, w.no_show);
                 return;
               }
               std::vector<std::string> names;
               for (const u32 k : shows)
                 names.push_back(ShowName(u, k));
               Choose(in, base, w.host, names, [n, who, shows](const PPCContext &in, u8 *base, size_t h) {
                 const TourneyWords &w = TWords();
                 const u32 u = Call(in, base, __imp__sub_82683A30, 0);
                 if (!u)
                   return;
                 const u32 host = shows[h], day = bd::mem::load<u32>(u + kUniverseDay);
                 const u32 rounds = n == 16 ? 4 : 3;
                 // the final: on the host, or a PPV of the calendar late enough for the rounds before it (one
                 // week each, and one more)
                 std::vector<u32> finals{255};
                 std::vector<std::string> labels{Printf(w.on_host, ShowName(u, host))};
                 const u32 now = (day / 28) % 12 * 4 + (day / 7) % 4;
                 for (u32 step = 0; step < 48 && finals.size() < 7; ++step) {
                   const u8 ppv = bd::mem::load<u8>(u + kPpvTable + (now + step) % 48);
                   const u32 d = ppv >= 10 && ppv <= 22 ? PpvDayFrom(u, ppv, day) : ~0u;
                   if (d == ~0u || d < day + 7 * (rounds + 1) ||
                       std::find(finals.begin(), finals.end(), u32(ppv)) != finals.end())
                     continue;
                   finals.push_back(ppv);
                   labels.push_back(Printf(w.at_ppv, ShowName(u, ppv) + "  (" + PpvWhen(in, base, u, ppv) + ")"));
                 }
                 Choose(in, base, w.final, labels, [n, who, host, finals](const PPCContext &in, u8 *base, size_t f) {
                   if (who == 2)
                     PickKotr(in, base, n, host, finals[f], {}, 0);
                   else
                     CreateKotr(in, base, n, who == 0, host, finals[f]);
                 });
               });
             });
           });
  });
}

namespace {
std::map<int, std::set<std::pair<u32, u32>>> g_last_pairs, g_this_pairs;  // a show's singles pairs: last card, this one

// A singles record (places at +40 / +72): with kChaosRivals' chance, one of them gets a free rival of his show and
// gender as opponent (relations record +20 + 4 k, the strongest first); else, a pair that met on the show's last card
// (and are not rivals) gets another opponent for one of them, a free Superstar of the show and gender at random.
bool BookingTweaks(const PPCContext &x0, u8 *base, u32 u, u32 show, u32 rec, u32 i,
                   const std::function<bool(u32)> &on_card, const std::function<bool(u32)> &injured) {
  if (REXCVAR_GET(wwe12_universe_chaos) <= 0 && ChaosPct(kChaosRivals) <= 0)
    return false;
  PPCContext x = x0;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 a = bd::mem::load<u32>(rec + 40), b = bd::mem::load<u32>(rec + 72);
  if (a >= 512 || b >= 512)
    return false;
  const auto of_show = [&](u32 id) {
    const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
    return brand < 13 && bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 929 + brand) == 1;
  };
  const auto woman = [&](u32 id) { return Call(x, base, __imp__sub_82A32DB8, id) != 0; };
  const auto free_for = [&](u32 id, u32 like) {
    return id < 373 && id != a && id != b && Call(x, base, __imp__sub_826D3218, id, 1) && of_show(id) &&
           !on_card(id) && !injured(id) && woman(id) == woman(like);
  };
  const u32 view = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 table = bd::mem::load<u32>(view + 12);
  const bool rivals = RivalLevel(x, base, table, a, b) || RivalLevel(x, base, table, b, a);
  bool changed = false;
  u32 na = a, nb = b;
  if (!rivals && ChaosRoll(kChaosRivals)) {
    const bool first = ChaosRand(2) == 0;
    const u32 who = first ? a : b;  // keeps his place; his opponent becomes his rival
    const u32 r = table ? Call(x, base, __imp__sub_826D4F98, table, who) : 0;
    for (int k = 4; r && k >= 0 && !changed; --k) {
      const u32 rival = bd::mem::load<u32>(r + 20 + 4 * u32(k));
      if (rival < 512 && free_for(rival, who)) {
        (first ? nb : na) = rival;
        changed = true;
        BD_INFO("[univers] booking: match {}: {} faces his rival {}", i, who, rival);
      }
    }
  }
  bool again = false;
  {
    std::lock_guard<std::mutex> lock(g_ultimate_lock);  // (not held while the pool is built)
    again = g_last_pairs[int(show)].count({std::min(a, b), std::max(a, b)}) != 0;
  }
  if (!changed && !rivals && REXCVAR_GET(wwe12_universe_chaos) >= 1) {
    if (again) {
      std::vector<u32> pool;
      for (u32 id = 0; id < 373; ++id)
        if (free_for(id, a))
          pool.push_back(id);
      if (!pool.empty()) {
        nb = pool[ChaosRand(u32(pool.size()))];
        changed = true;
        BD_INFO("[univers] booking: match {}: {} v {} again, {} instead", i, a, b, nb);
      }
    }
  }
  Call(x, base, __imp__sub_826CE098, view);
  if (changed) {
    bd::mem::store<u32>(rec + 40, na);
    bd::mem::store<u32>(rec + 72, nb);
    bd::mem::store<u32>(rec + 40 + 28, 0);
    bd::mem::store<u32>(rec + 72 + 28, 0);
  }
  std::lock_guard<std::mutex> lock(g_ultimate_lock);
  g_this_pairs[int(show)].insert({std::min(na, nb), std::max(na, nb)});
  return changed;
}
}  // namespace

// Before a weekly card's record i is written: a rematch, else a surprise return, in a singles match without title,
// story nor WrestleMania build (record +12, +28, +24; places at +40 + 32 k, +0 the Superstar, +28 = 1 "???")
bool UltimateBooking(const PPCContext &in, u8 *base, u32 booker, u32 i) {
  t_rematch_title = 0xFF;
  const u32 vtbl = bd::mem::try_load<u32>(booker);
  const int show = vtbl == kBookerRaw ? 0 : vtbl == kBookerSmackDown ? 1 : vtbl == kBookerSuperstars ? 2 : -1;
  const bool ppv = show < 0 && vtbl == kBookerPpv;  // (2.0: a tournament's final, a King of the Ring's title shot)
  if (show < 0 && !ppv)
    return false;
  const bool rematches = UltimateOn(REXCVAR_GET(wwe12_universe_rematches)),
             returns = UltimateOn(REXCVAR_GET(wwe12_universe_surprise_returns));
  // (a show's card starts: last card's singles pairs kept, for "not the same match two weeks running")
  if (!ppv) {
    // (a new card's day: rotate; the same day booked again: kept; an earlier day: another save, forgotten)
    static std::map<int, u32> s_card_day;
    const u32 uu = i == 0 ? Call(in, base, __imp__sub_82683A30, 0) : 0;
    const u32 today = uu ? bd::mem::load<u32>(uu + kUniverseDay) : 0;
    std::lock_guard<std::mutex> lock(g_ultimate_lock);
    if (i == 0 && uu) {
      auto it = s_card_day.find(show);
      if (it == s_card_day.end() || today < it->second) {
        g_last_pairs[show].clear(), g_this_pairs[show].clear();
      } else if (today != it->second) {
        g_last_pairs[show] = g_this_pairs[show];
        g_this_pairs[show].clear();
      } else {
        g_this_pairs[show].clear();  // (the same card booked again)
      }
      s_card_day[show] = today;
    }
  }
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return false;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  const bool tourneys = TourneyWork(day);  // (2.0 brackets, title shots: whatever the settings, the player's)
  if (!tourneys && (ppv || (!rematches && !returns && !UltimateTournamentsOn() && ChaosPct(kChaosRivals) <= 0 &&
                            REXCVAR_GET(wwe12_universe_chaos) <= 0)))
    return false;
  const u32 rec = booker + 20 + i * 1320;
  const bool singles = bd::mem::load<u32>(rec + 16) == 2 && !bd::mem::load<u32>(rec + 12) &&
                       !bd::mem::load<u32>(rec + 28) && !bd::mem::load<u32>(rec + 24);
  if (!singles && !ppv)
    return false;
  const auto on_card = [&](u32 id) {
    for (u32 j = 0; j < 8; ++j) {
      const u32 r = booker + 20 + j * 1320;
      const u32 n = std::min<u32>(bd::mem::load<u32>(r + 16), 8);
      for (u32 k = 0; k < n; ++k)
        if (bd::mem::load<u32>(r + 40 + 32 * k) == id)
          return true;
    }
    return false;
  };
  const auto injured = [&](u32 id) {
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    return index < 0 || (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u) != 0;
  };
  if (ppv)  // (2.0) the PPV's card: a King of the Ring's title shot, a bracket's final
    return KotrShotBooking(x, base, booker, -1, rec, i, day, on_card, injured) ||
           (singles && BracketBooking(x, base, u, booker, -1, rec, day, on_card, injured));
  // a vacant title's tournament first (an older 4-man one, then a bracket), a King of the Ring's title shot
  if (TourneyBooking(x, base, booker, rec, day, on_card, injured))
    return true;
  if (tourneys && (BracketBooking(x, base, u, booker, show, rec, day, on_card, injured) ||
                   KotrShotBooking(x, base, booker, show, rec, i, day, on_card, injured)))
    return true;
  // a rematch: this show's title (booker +4 .. +16), the former champion and the new one both free
  if (rematches) {
    for (const Rematch &r : PendingRematches(x, base, day)) {
      bool ours = false;
      for (u32 t = 0; t < 4; ++t)
        ours = ours || bd::mem::load<u32>(booker + 4 + 4 * t) == r.title;
      if (!ours || on_card(r.former) || on_card(r.champion) || injured(r.former) || injured(r.champion))
        continue;
      bd::mem::store<u32>(rec + 40, r.champion);
      bd::mem::store<u32>(rec + 40 + 32, r.former);
      bd::mem::store<u32>(rec + 40 + 28, 0);
      bd::mem::store<u32>(rec + 40 + 32 + 28, 0);
      t_rematch_title = r.title;
      // (the reign's first day, for the "rematch" line)
      std::ifstream f(StatsFile());
      std::string line;
      u32 t = 0, place = 0, holder = 0, old = 0, d = 0;
      while (std::getline(f, line))
        if (std::sscanf(line.c_str(), "title %u %u %u %u %u", &t, &place, &holder, &old, &d) == 5 && t == r.title &&
            place == 0 && d <= day)
          t_rematch_since = d;
      AppendStats({fmt::format("rematch {} {} {}", r.title, r.former, t_rematch_since)});
      QueueNews3(kMoreEvent + kRematch, r.former, r.champion, 512, r.title);
      BD_INFO("[univers] ultimate: rematch for title {}: {} against champion {} (match {})", r.title, r.former,
              r.champion, i);
      return true;
    }
  }
  // a surprise return: one waiting, of this show (its brand among the show's, record +929 + brand)
  if (returns) {
    std::lock_guard<std::mutex> lock(g_ultimate_lock);
    for (size_t n = 0; n < g_returning.size(); ++n) {
      const u32 id = g_returning[n].id;
      const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
      if (brand >= 13 || bd::mem::load<u8>(u + kShowRecords + u32(show) * kShowRecordSize + 929 + brand) != 1 ||
          on_card(id) || injured(id))
        continue;
      const u32 k = ChaosRand(2), place = rec + 40 + 32 * k;
      if (bd::mem::load<u32>(place) >= 512)
        continue;
      BD_INFO("[univers] ultimate: {} returns as {}'s mystery opponent (match {})", id,
              bd::mem::load<u32>(rec + 40 + 32 * (1 - k)), i);
      bd::mem::store<u32>(place, id);
      bd::mem::store<u32>(place + 28, 1);
      g_returned.insert(id);
      g_returning.erase(g_returning.begin() + long(n));
      return true;
    }
  }
  // booking (with the unpredictable Universe): a rival as the opponent, else not last week's same match
  return BookingTweaks(x, base, u, u32(show), rec, i, on_card, injured);
}

// After the entry is written: the rematch is the title's match (as our title defenses do)
void UltimateBookingAfter(const PPCContext &in, u8 *base, u32 booker, u32 entry, u32 i) {
  // a title match of the game's for a title a tournament decides (vacant): not a title match (the final crowns)
  if (t_rematch_title >= 23 && UltimateTournamentsOn()) {
    PPCContext y = in;
    y.r1.u32 = (y.r1.u32 - 0x400) & ~0xFu;
    const u32 tt = bd::mem::load<u8>(entry + 1);
    const u32 uu = Call(y, base, __imp__sub_82683A30, 0);
    bool open = false;  // (only during its tournament: a vacant title without one is won in its title match, as 2K)
    if (uu && Call(y, base, __imp__sub_826D4DC8, entry) && UltimateVacantTitle(y, base, tt)) {
      for (const Tourney &n : OpenTourneys(y, base, bd::mem::load<u32>(uu + kUniverseDay)))
        open = open || n.title == tt;
      open = open || BracketTitleOpen(y, base, tt, bd::mem::load<u32>(uu + kUniverseDay));  // (2.0: 4 / 8)
    }
    if (open) {
      Call(y, base, __imp__sub_826D4DD8, entry, 0);
      BD_INFO("[univers] tournament: match {} is no more title {}'s match (vacant, a tournament decides)", i,
              bd::mem::load<u8>(entry + 1));
    }
  }
  // a match we placed keeps no header of the one it took over ("#1 CONTENDER'S MATCH"...): MATCH #n, the
  // tournament's final MAIN EVENT (entry +6: 1-8 MATCH #n, 9 MAIN EVENT)
  if (t_tourney_match || t_rematch_title < 23)
    bd::mem::store<u8>(entry + 6, u8(t_tourney_match == 2 ? 9 : std::min<u32>(i + 1, 8)));
  t_tourney_match = 0;
  if (t_rematch_title >= 23)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  Call(x, base, __imp__sub_826D4DD8, entry, 1);
  bd::mem::store<u8>(entry + 1, u8(t_rematch_title));
  BD_INFO("[univers] ultimate: match {} of the card is title {}'s rematch", i, t_rematch_title);
  t_rematch_title = 0xFF;
  (void)booker;
}

// ---- The interference's type, chosen by the player (user's 1.4 list, 2026-11-13) ----------------------------------
// MATCH CARDS' interference box (Y on an entry that allows it: sub_82555788(card) opens the game's yes / no message box
// *0x8324DEF0 with text 27916 "Would you like to interfere in this Match?", card + 4164 = 3; its per-frame code
// sub_825572C8 reads the answer once the box is closed, sub_8288EEF8(box): YES -> the interferer's pick). After a
// YES, the same box asks two questions of ours (text 27916 is ours while they are asked, sub_821A4400's hook):
// "Attack both opponents?" YES = the game's kind 0 (rival of both: an attack before the match, then on both); else
// "Help your ally?" YES = kind 2 (ally of both: helps until an opponent is down), NO = kind 1 (neither: holds the
// referee). The game then goes on with its YES (a NO to the second question is turned into its YES: box + 72 = 0, as
// sub_8288EEF8 answers box + 72 ^ 1 for a yes / no box), and the kind is forced where the game computes it
// (sub_826BCD40 from the interferer's relations with the two opponents, sub_826CBCE8 read twice, table 0x8203D5C8:
// -1 / -1 = 0, 0 = 1, +1 / +1 = 2): those two reads give the chosen relation, so the game queues its own scenes and
// runs its own in-match behaviour for that kind. On with the unpredictable Universe (or its own setting).
REXCVAR_DEFINE_INT32(wwe12_universe_interference_choice, -1, "WWE12",
                     "Universe: after YES to an interference, choose its type (attack both / help an ally / hold the "
                     "referee) (-1 = with the unpredictable Universe, 0 off, 1 on).");
REX_EXTERN(__imp__sub_82555788);  // MATCH CARDS: the interference box (card)
REX_EXTERN(__imp__sub_8254E340);  // screen manager: ready (state 3's first test)
REX_EXTERN(__imp__sub_8254E1A8);  // screen manager: ready (its second test)
REX_EXTERN(__imp__sub_826CBCE8);  // relations: a's value of b (-5..+5)

namespace {
std::atomic<int> g_if_stage{0};   // 0: none, 1: "attack both?" asked, 2: "help your ally?" asked
std::atomic<int> g_if_kind{-1};   // the kind chosen, for the next sub_826BCD40
std::atomic<u32> g_if_who{512};   // its interferer (the pick, card + 4152), the kind applies to him only
std::atomic<bool> g_if_done{false};  // the last answer used: no question again until the box state is left
thread_local int t_if_reads = -1;  // inside sub_826BCD40 with a kind forced: the relation reads done
}  // namespace

uint32_t InterferenceQuestionText(uint32_t id) {
  const int stage = g_if_stage.load();
  if (id != 27916 || stage <= 0)
    return 0;
  static const char *const kAsk[2][5] = {
      {"Attack both opponents?\n(NO: other choices)", "Attaquer les deux adversaires ?\n(NON : autres choix)",
       "Beide Gegner angreifen?\n(NEIN: andere M\xC3\xB6glichkeiten)",
       "\xC2\xBF" "Atacar a los dos rivales?\n(NO: otras opciones)", "Attaccare entrambi gli avversari?\n(NO: altre scelte)"},
      {"Help your ally?\n(NO: distract the referee)", "Aider ton alli\xC3\xA9 ?\n(NON : distraire l'arbitre)",
       "Deinem Verb\xC3\xBCndeten helfen?\n(NEIN: den Ringrichter ablenken)",
       "\xC2\xBF" "Ayudar a tu aliado?\n(NO: distraer al \xC3\xA1rbitro)",
       "Aiutare il tuo alleato?\n(NO: distrarre l'arbitro)"}};
  static u32 s_at[2] = {};
  u32 &at = s_at[stage - 1];
  if (!at)
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(256, 0x10);
  if (!at)
    return 0;
  const char *t = kAsk[stage - 1][CurrentLang()];
  std::memset(bd::mem::at<char>(at), 0, 256);
  std::memcpy(bd::mem::at<char>(at), t, std::min<size_t>(std::strlen(t), 255));
  return at;
}

// MATCH CARDS per frame (before the game's own): true when our next question was asked (the game must not read this
// answer)
bool InterferenceChoice(const PPCContext &ctx, uint8_t *base, uint32_t card) {
  if (!UltimateOn(REXCVAR_GET(wwe12_universe_interference_choice)) || bd::mem::load<u32>(kInUniverseFlag) != 1) {
    g_if_stage = 0, g_if_kind = -1, g_if_who = 512, g_if_done = false;
    return false;
  }
  const u32 state = bd::mem::load<u32>(card + 4164);
  // the kind waits for its interferer: picked (card + 4148 = 1, + 4152 the id), or the pick given up (state 0)
  if (g_if_kind.load() >= 0 && g_if_who.load() >= 512 && state != 3 && state != 4) {
    if (bd::mem::load<u32>(card + 4148) == 1 && bd::mem::load<u32>(card + 4152) < 512) {
      g_if_who = bd::mem::load<u32>(card + 4152);
      BD_INFO("[univers] interference: kind {} for {}", g_if_kind.load(), g_if_who.load());
    } else {
      g_if_kind = -1;
    }
  }
  if (state != 3) {
    g_if_stage = 0, g_if_done = false;  // (another state: our questions are over)
    return false;
  }
  if (g_if_done.load())
    return false;  // (our last answer is the game's: not asked again)
  const u32 box = bd::mem::load<u32>(0x8324DEF0);
  if (!box || bd::mem::load<u32>(box + 1820) != 0 || bd::mem::load<u32>(box + 1804) != 2)
    return false;  // (still open, or not a yes / no box)
  // the game's own conditions before it reads the answer (state 3 at 0x825574FC): the screen manager ready
  // (sub_8254E340 / sub_8254E1A8 of *0x8317C5C4) and its countdown card + 4144 run out
  const u32 screens = bd::mem::load<u32>(0x8317C5C4);
  if (!screens || !Call(ctx, base, __imp__sub_8254E340, screens) || !Call(ctx, base, __imp__sub_8254E1A8, screens) ||
      int32_t(bd::mem::load<u32>(card + 4144)) > 0)
    return false;
  const u32 answer = Call(ctx, base, __imp__sub_8288EEF8, box);
  const int stage = g_if_stage.load();
  const auto ask = [&](int next) {
    g_if_stage = next;
    Call(ctx, base, __imp__sub_82555788, card);
    bd::mem::store<u32>(card + 4164, 3);
    BD_INFO("[univers] interference: question {} asked", next);
  };
  if (stage == 0) {
    if (answer == 1) {  // YES to the game's question: ours
      g_if_kind = -1, g_if_who = 512;
      ask(1);
      return true;
    }
    return false;
  }
  if (stage == 1) {
    if (answer == 1) {
      g_if_kind = 0;
      g_if_stage = 0, g_if_done = true;
      BD_INFO("[univers] interference: attack both opponents (kind 0)");
      return false;  // (the game reads this YES: the interferer's pick)
    }
    ask(2);
    return true;
  }
  // stage 2
  g_if_kind = answer == 1 ? 2 : 1;
  g_if_stage = 0, g_if_done = true;
  if (answer != 1)
    bd::mem::store<u32>(box + 72, 0);  // (the game reads YES)
  BD_INFO("[univers] interference: {} (kind {})", answer == 1 ? "help an ally" : "hold the referee", g_if_kind.load());
  return false;
}

// the relation reads of sub_826BCD40 (its first two: the interferer with each opponent) give the chosen kind's value
extern "C" REX_FUNC(sub_826CBCE8) {
  __imp__sub_826CBCE8(ctx, base);
  if (t_if_reads < 0 || t_if_reads >= 2)
    return;
  ++t_if_reads;
  const int kind = g_if_kind.load();
  ctx.r3.u64 = u64(int64_t(kind == 0 ? -3 : kind == 2 ? 3 : 0));
}

// around sub_826BCD40 (its hook): the chosen kind, once
void InterferenceKindBegin() {
  // (only for the interferer it was chosen for: mgr *0x83231548 + 5056)
  const u32 mgr = bd::mem::try_load<u32>(0x83231548);
  if (g_if_kind.load() >= 0 && g_if_who.load() < 512 && mgr && bd::mem::load<u32>(mgr + 5056) == g_if_who.load())
    t_if_reads = 0;
}
void InterferenceKindEnd() {
  if (t_if_reads >= 0) {
    BD_INFO("[univers] interference: kind {} forced", g_if_kind.load());
    g_if_kind = -1, g_if_who = 512;
  }
  t_if_reads = -1;
}

// ---- the RIVALRIES option (2.0, a player's suggestion of 2026-12-18, as WWE 2K14 and Kaiko's SvR 2011 port) ----------
//
// UNIVERSE OPTIONS > STORIES: RIVALRIES OFF = the game's story pick (sub_826E9338, from the day's sub_826C83D8 at
// 0x826C84B0; 1 = a story started) starts none; the running ones go on to their end. (A RELATIONS page to make
// rivalries by hand was tried on 2026-12-18 and taken out: the game's own page already shows allies and rivals.)
REX_EXTERN(__imp__sub_826E9338);  // the day's story: pick one and start it (1: started)
extern "C" REX_FUNC(sub_826E9338) {
  if (Enabled() && !REXCVAR_GET(wwe12_universe_rivalries) && bd::mem::load<u32>(kInUniverseFlag) == 1) {
    static std::atomic<u32> s_logged{0};
    if (s_logged.fetch_add(1, std::memory_order_relaxed) < 20)
      BD_INFO("[univers] rivalries: OFF, no story starts today");
    ctx.r3.u64 = 0;
    return;
  }
  // (2.0) a brand's night: no story (its scenes would bring other brands' people), as Kaiko's. r5 = the day's show.
  if (Enabled() && REXCVAR_GET(wwe12_universe_third_brand) && bd::mem::load<u32>(kInUniverseFlag) == 1) {
    const u32 u = Call(ctx, base, __imp__sub_82683A30, 0), show = ctx.r5.u32;
    const u32 brand = u ? OwnBrand(u, show) : kNoBrand;
    if (brand != kNoBrand && BrandCount(ctx, base, u, brand) >= kBrandNightMembers) {
      BD_INFO("[univers] third brand: show {} is {}'s night, no story starts today", show, BrandName(u, brand));
      ctx.r3.u64 = 0;
      return;
    }
  }
  __imp__sub_826E9338(ctx, base);
}

// ---- the shows' titles (2.0): first champion, a vacant title's ranking, one tag title per brand -----------------------
//
// The ideas are those of BryanCisf's Universe mod for SvR 2011 (CROWN YOUR CHAMPIONS, SEPARATE TAG TEAM TITLES), asked by
// the user on 2026-12-23; the code is ours. The save has 23 titles x 2 holders (kUniverseTitles, 512 = nobody); a show's
// record has at +904 a byte per title (1-4 = major / minor / tag / Divas). Tag titles: 12 Unified (the game's, both
// brands), 2 WWE, 3 World.
// - A title a show uses, held by nobody or by a Superstar not in the Universe (the old titles' legends): back on the
//   Universe menu, its first champion is asked, or a tournament, or LEFT VACANT ("titlevacant <title> <day>" in
//   universe_stats.txt). A title no show used, given in SHOW EDIT, held by somebody of no brand that has it: asked too.
// - A vacant singles title had no ranking at all: sub_826CFDA8 gives up when the holder isn't a Superstar in use
//   (sub_826D3218 at 0x826CFE94), and the show then had nobody for its matches. Answered "yes" for nobody there: the
//   list is made, without a champion; its first two take the places of a title match (champion = rank 1).
//   (The RANKINGS screens still get the empty list: they draw rank 1 as the champion.)
// - Tag rankings (sub_826D1C88) take every team, no brand asked: with one tag title per brand, the others' are dropped.
REX_EXTERN(__imp__sub_826D1C88);
REX_EXTERN(__imp__sub_826D7D90);
namespace {
constexpr u32 kUnifiedTag = 12, kWweTag = 2, kWorldTag = 3;
thread_local bool t_ranking_screen = false;

bool TitleSetupOn() { return Enabled() && REXCVAR_GET(wwe12_universe_title_setup); }

bool ShowHas(u32 u, u32 k, u32 title) {
  const u32 r = u + kShowRecords + k * kShowRecordSize;
  return bd::mem::load<u8>(r + 927) != kNoShow && (bd::mem::load<u8>(r + 928) & 0x40) &&
         bd::mem::load<u8>(r + 904 + title) != 0;
}
// the brands (bit b) of the shows that have a title; Superstars / NXT / a show of both brands count only alone
u32 TitleBrands(u32 u, u32 title) {
  u32 own = 0, both = 0;
  for (u32 k = 0; k < 10; ++k) {
    if (!ShowHas(u, k, title))
      continue;
    const u32 brand = OwnBrand(u, k), b = k < 3 ? k : k == 3 ? 2 : CreatedBase(u, k);
    if (brand != kNoBrand)
      own |= 1u << brand;
    else if (b < 2)
      own |= 1u << b;
    else
      both = 3;
  }
  return own ? own : both;
}
u32 TitleHolder(u32 title, u32 place) { return bd::mem::load<u16>(kUniverseTitles + title * 4 + place * 2); }
bool TitleHeld(const PPCContext &x, u8 *base, u32 title) {
  const u32 places = Call(x, base, __imp__sub_82A39CE8, title) ? 2 : 1;
  for (u32 p = 0; p < places; ++p) {
    const u32 id = TitleHolder(title, p);
    if (id >= 512 || !Call(x, base, __imp__sub_826D3218, id, 1))
      return false;
  }
  return true;
}
bool HolderOfBrands(const PPCContext &x, u8 *base, u32 title, u32 brands) {
  const u32 b = Call(x, base, __imp__sub_826D2B50, TitleHolder(title, 0));
  return b < 32 && (brands >> b & 1);
}

using Holders = std::array<u32, 2>;
// who can be a title's first champion: its ranking, then anybody of its brands who may hold it
std::vector<Holders> ChampionChoices(const PPCContext &in, u8 *base, u32 u, u32 title) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const bool tag = Call(x, base, __imp__sub_82A39CE8, title) != 0;
  const u32 brands = TitleBrands(u, title);
  std::vector<Holders> out;
  std::set<u32> seen;
  const auto fits = [&](u32 id) {
    if (id >= 373 || !Call(x, base, __imp__sub_826D3218, id, 1) || !Call(x, base, __imp__sub_82A39EF8, id, title, 1))
      return false;
    const u32 b = Call(x, base, __imp__sub_826D2B50, id);
    return b < 32 && (brands >> b & 1);
  };
  const auto add = [&](u32 a, u32 b) {
    if (!fits(a) || (tag && (a == b || !fits(b))) || !seen.insert(a).second)
      return;
    out.push_back({a, tag ? b : u32(kNobody)});
  };
  static u32 s_rank = 0;
  if (!s_rank)
    s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  if (s_rank) {
    const u32 view = x.r1.u32 + 0x800;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, title, s_rank, 180), 180);
    Call(x, base, __imp__sub_826CE098, view);
    for (u32 k = 0; k < n; ++k)
      add(bd::mem::load<u32>(s_rank + k * 32), bd::mem::load<u32>(s_rank + k * 32 + 4));
  }
  if (tag) {
    for (u32 n = 0; n < 70; ++n)
      if (const u32 rec = Call(x, base, __imp__sub_82A3CA40, n))
        if (const u32 members = bd::mem::load<u16>(rec); members >= 2 && members <= 5)
          add(bd::mem::load<u16>(rec + 2), bd::mem::load<u16>(rec + 4));
  } else {
    for (u32 id = 0; id < 373; ++id)
      add(id, kNobody);
  }
  if (out.size() > 60)
    out.resize(60);
  return out;
}

struct TitleSetupWords {
  const char *none, *other, *pick, *tourney, *leave, *who, *done, *left, *nobody, *tags, *tags_ask, *one, *two, *tags_one,
      *tags_two, *keep, *team, *first, *second, *few, *how, *top_two, *make,
      *number, *superstars, *type, *in_order, *choose_them, *pick_one, *made, *ranking;
};
const TitleSetupWords &TsWords() {
  static const TitleSetupWords kWords[5] = {
      {"%s has no champion.\nWho is the first one?", "%s is held by %s, not on this show.\nWho is the champion?",
       "CHOOSE THE CHAMPION", "TOURNAMENT", "LEAVE IT VACANT", "%s\nWho is the champion?", "New champion: %s\n%s",
       "%s is vacant.\nIts next title match: the first\nagainst the second of its ranking.",
       "Nobody on its shows can hold the %s.", "TAG TEAM TITLES", "Tag team titles of RAW and SmackDown\nNow: %s",
       "ONE TITLE FOR BOTH", "ONE TITLE PER BRAND", "RAW and SmackDown share one title:\n%s",
       "RAW: %s\nSmackDown: %s",
       "KEEP THE CHAMPION", "MAKE A NEW TEAM", "%s\nNew team: who is the first?", "%s\nWho is the partner?",
       "\nTeams: RAW %u, SmackDown %u. 2 each are needed\nfor title matches: see %s.",
       "%s is vacant.\nIts match at the next PPV?", "FIRST AGAINST SECOND", "MAKE THE MATCH", "%s\nHow many Superstars?",
       "%s SUPERSTARS", "%s\nWhich match?", "BEST OF THE RANKING", "CHOOSE THEM", "%s\nWho is in the match? (%s)",
       "%s\nAt the next PPV: %s", "The best of the ranking"},
      {"%s : pas de champion.\nQui est le premier ?",
       "%s : le champion est %s, hors de ce show.\nQui est le champion ?", "CHOISIR LE CHAMPION", "TOURNOI",
       "LAISSER VACANT", "%s\nQui est le champion ?", "Nouveau champion : %s\n%s",
       "%s : titre vacant.\nProchain match pour ce titre : le premier\ncontre le deuxi\xC3\xA8me de son classement.",
       "Personne dans ses shows ne peut d\xC3\xA9tenir le titre %s.", "TITRES PAR \xC3\x89QUIPES",
       "Titres par \xC3\xA9quipes de RAW et SmackDown\nActuellement : %s", "UN SEUL TITRE POUR LES DEUX",
       "UN TITRE PAR MARQUE", "RAW et SmackDown partagent un seul titre :\n%s", "RAW : %s\nSmackDown : %s",
       "GARDER LE CHAMPION", "CR\xC3\x89" "ER UNE \xC3\x89QUIPE", "%s\nNouvelle \xC3\xA9quipe : qui est le premier ?",
       "%s\nQui est son partenaire ?",
       "\n\xC3\x89quipes : RAW %u, SmackDown %u. Il en faut 2\npar marque pour les matchs de titre : voir %s.",
       "%s : titre vacant.\nSon match au prochain PPV ?", "LE PREMIER CONTRE LE DEUXI\xC3\x88ME", "COMPOSER LE MATCH",
       "%s\nCombien de Superstars ?", "%s SUPERSTARS", "%s\nQuel match ?", "LES MEILLEURS DU CLASSEMENT", "LES CHOISIR",
       "%s\nQui participe ? (%s)", "%s\nAu prochain PPV : %s", "Les meilleurs du classement"},
      {"%s: kein Champion.\nWer ist der erste?", "%s: Champion ist %s, nicht in dieser Show.\nWer ist Champion?",
       "CHAMPION W\xC3\x84HLEN", "TURNIER", "VAKANT LASSEN", "%s\nWer ist Champion?", "Neuer Champion: %s\n%s",
       "%s ist vakant.\nN\xC3\xA4" "chstes Titelmatch: der Erste\ngegen den Zweiten der Rangliste.",
       "Niemand in seinen Shows kann %s halten.", "TAG-TEAM-TITEL", "Tag-Team-Titel von RAW und SmackDown\nJetzt: %s",
       "EIN TITEL F\xC3\x9CR BEIDE", "EIN TITEL PRO MARKE", "RAW und SmackDown teilen sich einen Titel:\n%s",
       "RAW: %s\nSmackDown: %s",
       "CHAMPION BEHALTEN", "NEUES TEAM BILDEN", "%s\nNeues Team: wer ist der erste?", "%s\nWer ist der Partner?",
       "\nTeams: RAW %u, SmackDown %u. Je 2 sind n\xC3\xB6tig\nf\xC3\xBCr Titelmatches: siehe %s.",
       "%s ist vakant.\nSein Match beim n\xC3\xA4" "chsten PPV?", "ERSTER GEGEN ZWEITEN", "MATCH ERSTELLEN",
       "%s\nWie viele Superstars?", "%s SUPERSTARS", "%s\nWelches Match?", "DIE BESTEN DER RANGLISTE", "AUSW\xC3\x84HLEN",
       "%s\nWer nimmt teil? (%s)", "%s\nBeim n\xC3\xA4" "chsten PPV: %s", "Die Besten der Rangliste"},
      {"%s: sin campe\xC3\xB3n.\n\xC2\xBFQui\xC3\xA9n es el primero?",
       "%s: el campe\xC3\xB3n es %s, fuera de este show.\n\xC2\xBFQui\xC3\xA9n es el campe\xC3\xB3n?",
       "ELEGIR AL CAMPE\xC3\x93N", "TORNEO", "DEJARLO VACANTE", "%s\n\xC2\xBFQui\xC3\xA9n es el campe\xC3\xB3n?",
       "Nuevo campe\xC3\xB3n: %s\n%s", "%s: vacante.\nPr\xC3\xB3ximo combate por el t\xC3\xADtulo:\nel primero contra el segundo de su clasificaci\xC3\xB3n.",
       "Nadie de sus shows puede tener el t\xC3\xADtulo %s.", "T\xC3\x8DTULOS POR PAREJAS",
       "T\xC3\xADtulos por parejas de RAW y SmackDown\nAhora: %s", "UN SOLO T\xC3\x8DTULO PARA AMBAS",
       "UN T\xC3\x8DTULO POR MARCA", "RAW y SmackDown comparten un t\xC3\xADtulo:\n%s", "RAW: %s\nSmackDown: %s",
       "MANTENER AL CAMPE\xC3\x93N", "CREAR UNA PAREJA", "%s\nNueva pareja: \xC2\xBFqui\xC3\xA9n es el primero?",
       "%s\n\xC2\xBFQui\xC3\xA9n es su compa\xC3\xB1" "ero?",
       "\nParejas: RAW %u, SmackDown %u. Hacen falta 2\npor marca para los combates: ver %s.",
       "%s: vacante.\n\xC2\xBFSu combate en el pr\xC3\xB3ximo PPV?", "EL PRIMERO CONTRA EL SEGUNDO", "CREAR EL COMBATE",
       "%s\n\xC2\xBF" "Cu\xC3\xA1ntas Superstars?", "%s SUPERSTARS", "%s\n\xC2\xBFQu\xC3\xA9 combate?",
       "LOS MEJORES DE LA CLASIFICACI\xC3\x93N", "ELEGIRLOS", "%s\n\xC2\xBFQui\xC3\xA9n participa? (%s)",
       "%s\nEn el pr\xC3\xB3ximo PPV: %s", "Los mejores de la clasificaci\xC3\xB3n"},
      {"%s: nessun campione.\nChi \xC3\xA8 il primo?", "%s: il campione \xC3\xA8 %s, fuori da questo show.\nChi \xC3\xA8 il campione?",
       "SCEGLI IL CAMPIONE", "TORNEO", "LASCIA VACANTE", "%s\nChi \xC3\xA8 il campione?", "Nuovo campione: %s\n%s",
       "%s: vacante.\nProssimo incontro titolato: il primo\ncontro il secondo della classifica.",
       "Nessuno nei suoi show pu\xC3\xB2 detenere il titolo %s.", "TITOLI DI COPPIA",
       "Titoli di coppia di RAW e SmackDown\nOra: %s", "UN SOLO TITOLO PER ENTRAMBI", "UN TITOLO PER BRAND",
       "RAW e SmackDown condividono un titolo:\n%s", "RAW: %s\nSmackDown: %s",
       "TIENI IL CAMPIONE", "CREA UN TEAM", "%s\nNuovo team: chi \xC3\xA8 il primo?", "%s\nChi \xC3\xA8 il partner?",
       "\nTeam: RAW %u, SmackDown %u. Ne servono 2\nper brand per gli incontri titolati: vedi %s.",
       "%s: vacante.\nIl suo incontro al prossimo PPV?", "IL PRIMO CONTRO IL SECONDO", "CREA L'INCONTRO",
       "%s\nQuante Superstar?", "%s SUPERSTAR", "%s\nQuale incontro?", "I MIGLIORI DELLA CLASSIFICA", "SCEGLILI",
       "%s\nChi partecipa? (%s)", "%s\nAl prossimo PPV: %s", "I migliori della classifica"}};
  return kWords[CurrentLang()];
}
std::string Say(const char *format, const std::string &a, const std::string &b = {}) {
  char text[400];
  std::snprintf(text, sizeof text, format, a.c_str(), b.c_str());
  return text;
}
std::string HoldersName(const PPCContext &in, u8 *base, const Holders &h) {
  return NameOf(in, base, h[0]) + (h[1] < 512 ? " & " + NameOf(in, base, h[1]) : "");
}

std::set<u32> g_title_quiet;       // asked since the Universe was entered, or left vacant by the player
std::set<u32> g_title_new;         // given to a show in SHOW EDIT, no show had it before
std::array<bool, 23> g_title_had;  // the titles a show had when SHOW EDIT opened

void GiveTitle(const PPCContext &in, u8 *base, u32 title, const Holders &h) {
  Call(in, base, sub_82A3A060, title, h[0], 0);
  Call(in, base, sub_82A3A060, title, h[1], 1);
}
// (straight in the table: no tournament, no line of history - nobody won or lost it)
void EmptyTitle(u32 title) {
  bd::mem::store<u16>(kUniverseTitles + title * 4, u16(kNobody));
  bd::mem::store<u16>(kUniverseTitles + title * 4 + 2, u16(kNobody));
}

// the Superstars without a team who may hold a tag title, not injured, of a gender (2: any)
std::vector<u32> Teamless(const PPCContext &in, u8 *base, u32 u, u32 title, u32 gender) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  const u32 brands = TitleBrands(u, title);
  std::vector<u32> out;
  for (u32 id = 0; id < 373; ++id) {
    if (!Call(x, base, __imp__sub_826D3218, id, 1) || !Call(x, base, __imp__sub_82A39EF8, id, title, 1) ||
        Call(x, base, __imp__sub_82A3CF90, id, 512, 512))
      continue;
    const u32 b = Call(x, base, __imp__sub_826D2B50, id);
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    if (b >= 32 || !(brands >> b & 1) || index < 0 ||
        (bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u) ||
        (gender < 2 && u32(Call(x, base, __imp__sub_82A32DB8, id) != 0) != gender))
      continue;
    out.push_back(id);
  }
  std::vector<std::pair<std::string, u32>> named;
  for (const u32 id : out)
    named.push_back({NameOf(in, base, id), id});
  std::sort(named.begin(), named.end());
  for (size_t k = 0; k < named.size(); ++k)
    out[k] = named[k].second;
  return out;
}

// A real team of the game's (as TeamsWeekly's: friends enough not to be dissolved after a match), then the champions.
bool MakeChampionTeam(const PPCContext &in, u8 *base, u32 u, u32 title, u32 a, u32 b) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 view = x.r1.u32 + 0x400;
  Call(x, base, __imp__sub_826CDC48, view);
  Call(x, base, __imp__sub_826E7AD0, view, a, b);
  for (int k = 0; k < 2; ++k) {
    const u32 p = k ? b : a, q = k ? a : b;
    if (int32_t(Call(x, base, __imp__sub_826CBCE8, view + 8, p, q)) < 3)
      Call(x, base, __imp__sub_826CD7F0, view + 8, p, q, 3u);
  }
  Call(x, base, __imp__sub_826CE098, view);
  const u32 team = Call(x, base, __imp__sub_82A3CF90, a, 512, 512);
  const bool made = team && team == Call(x, base, __imp__sub_82A3CF90, b, 512, 512);
  BD_INFO("[univers] titles: new team {} & {} for title {}{}", a, b, title, made ? "" : " - NOT made");
  if (!made)
    return false;
  AppendStats({fmt::format("team {} {} {}", a, b, bd::mem::load<u32>(u + kUniverseDay))});
  GiveTitle(in, base, title, {a, b});
  return true;
}

void AskNewTeam(const PPCContext &in, u8 *base, u32 title) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const std::vector<u32> who = Teamless(in, base, u, title, 2);
  std::vector<std::string> names;
  for (const u32 id : who)
    names.push_back(NameOf(in, base, id));
  Choose(in, base, Say(TsWords().first, TitleName(in, base, title)), names,
         [title, who](const PPCContext &in, u8 *base, size_t k) {
           const u32 u = UniverseBlock(in, base);
           if (!u || k >= who.size())
             return;
           const u32 a = who[k];
           std::vector<u32> mates = Teamless(in, base, u, title, Call(in, base, __imp__sub_82A32DB8, a) ? 1 : 0);
           mates.erase(std::remove(mates.begin(), mates.end(), a), mates.end());
           if (mates.empty()) {
             Inform(in, base, Say(TsWords().nobody, TitleName(in, base, title)));
             return;
           }
           std::vector<std::string> names;
           for (const u32 id : mates)
             names.push_back(NameOf(in, base, id));
           Choose(in, base, Say(TsWords().second, NameOf(in, base, a)), names,
                  [title, a, mates](const PPCContext &in, u8 *base, size_t k) {
                    const u32 u = UniverseBlock(in, base);
                    if (!u || k >= mates.size())
                      return;
                    const std::string name = TitleName(in, base, title);
                    Inform(in, base, MakeChampionTeam(in, base, u, title, a, mates[k])
                                         ? Say(TsWords().done, HoldersName(in, base, {a, mates[k]}), name)
                                         : Say(TsWords().nobody, name));
                  });
         });
}

// ---- a vacant title's match at the next PPV, made by the player: how many Superstars, which match, who. Kept as
// "vacantmatch <title> <format> <type> <day> <n> <Superstars...>" in universe_stats.txt, until the title is held.
struct MadeMatch {
  u32 title = 23, format = 1, type = 0, n = 2;
  std::vector<u32> who;
};
std::string MatchTypeName(const PPCContext &in, u8 *base, u32 type) {
  const u32 text = GameText(in, base, 27400 + type);
  return text ? std::string(bd::mem::at<const char>(text)) : std::to_string(type);
}
void KeepMade(const PPCContext &in, u8 *base, const MadeMatch &m) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  std::string line = fmt::format("vacantmatch {} {} {} {} {}", m.title, m.format, m.type,
                                 bd::mem::load<u32>(u + kUniverseDay), m.who.size());
  for (const u32 id : m.who)
    line += fmt::format(" {}", id);
  AppendStats({line});
  BD_INFO("[univers] titles: {}", line);
  std::string who = m.who.empty() ? TsWords().ranking : "";
  for (size_t k = 0; k < m.who.size(); ++k)
    who += (k ? k % 2 ? ", " : ",\n" : "") + NameOf(in, base, m.who[k]);
  Inform(in, base, Say(TsWords().made, TitleName(in, base, m.title), MatchTypeName(in, base, m.type)) + "\n" + who);
}
void AskMadeWho(const PPCContext &in, u8 *base, const MadeMatch &m) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const bool tag = m.format == 4;
  if (m.who.size() >= (tag ? 4u : m.n)) {
    KeepMade(in, base, m);
    return;
  }
  std::vector<Holders> left;
  std::vector<std::string> names;
  for (const Holders &h : ChampionChoices(in, base, u, m.title)) {
    const auto in_it = [&](u32 id) { return std::find(m.who.begin(), m.who.end(), id) != m.who.end(); };
    if (in_it(h[0]) || (tag && in_it(h[1])))
      continue;
    left.push_back(h);
    names.push_back(HoldersName(in, base, h));
  }
  const std::string at = fmt::format("{} / {}", m.who.size() / (tag ? 2 : 1) + 1, tag ? 2 : m.n);
  Choose(in, base, Say(TsWords().pick_one, TitleName(in, base, m.title), at), names,
         [m, left, tag](const PPCContext &in, u8 *base, size_t k) {
           if (k >= left.size())
             return;
           MadeMatch next = m;
           next.who.push_back(left[k][0]);
           if (tag)
             next.who.push_back(left[k][1]);
           AskMadeWho(in, base, next);
         });
}
void AskMadeType(const PPCContext &in, u8 *base, const MadeMatch &m) {
  // the game's own lists of match types a format (0x8203DC18: list, count), those its random stipulations draw from
  const u32 list = bd::mem::load<u32>(0x8203DC18 + m.format * 8), n = bd::mem::load<u32>(0x8203DC18 + m.format * 8 + 4);
  std::vector<u32> types;
  std::vector<std::string> names;
  for (u32 k = 0; list && k < std::min<u32>(n, 16); ++k) {
    types.push_back(bd::mem::load<u32>(list + k * 4));
    names.push_back(MatchTypeName(in, base, types.back()));
  }
  if (types.empty())
    return;
  Choose(in, base, Say(TsWords().type, TitleName(in, base, m.title)), names,
         [m, types](const PPCContext &in, u8 *base, size_t k) {
           if (k >= types.size())
             return;
           MadeMatch next = m;
           next.type = types[k];
           const TitleSetupWords &w = TsWords();
           Choose(in, base, Say(w.pick_one, TitleName(in, base, m.title), MatchTypeName(in, base, next.type)),
                  {w.in_order, w.choose_them}, [next](const PPCContext &in, u8 *base, size_t k) {
                    if (k)
                      AskMadeWho(in, base, next);
                    else
                      KeepMade(in, base, next);
                  });
         });
}
void AskVacantMatch(const PPCContext &in, u8 *base, u32 title) {
  const TitleSetupWords &w = TsWords();
  Choose(in, base, Say(w.how, TitleName(in, base, title)), {w.top_two, w.make},
         [title](const PPCContext &in, u8 *base, size_t k) {
           const TitleSetupWords &w = TsWords();
           const std::string name = TitleName(in, base, title);
           const u32 u = UniverseBlock(in, base);
           if (!k || !u) {
             Inform(in, base, Say(w.left, name));
             return;
           }
           MadeMatch m;
           m.title = title;
           if (Call(in, base, __imp__sub_82A39CE8, title)) {  // (the game's tag matches: two teams)
             m.format = 4, m.n = 4;
             AskMadeType(in, base, m);
             return;
           }
           const u32 most = std::min<u32>(u32(ChampionChoices(in, base, u, title).size()), 6);
           std::vector<std::string> lines;
           for (u32 n = 2; n <= most; ++n)
             lines.push_back(Say(w.superstars, std::to_string(n)));
           if (lines.empty()) {
             Inform(in, base, Say(w.nobody, name));
             return;
           }
           Choose(in, base, Say(w.number, name), lines, [m](const PPCContext &in, u8 *base, size_t k) {
             static constexpr u32 kFormats[5] = {1, 8, 9, 14, 13};
             if (k >= 5)
               return;
             MadeMatch next = m;
             next.format = kFormats[k], next.n = u32(k) + 2;
             AskMadeType(in, base, next);
           });
         });
}

void AskChampion(const PPCContext &in, u8 *base, u32 u, u32 title, bool held) {
  enum What { kPick, kTeam, kKeep, kTourney, kLeave };
  const TitleSetupWords &w = TsWords();
  const std::string name = TitleName(in, base, title);
  if (!held && TitleHolder(title, 0) != kNobody) {
    BD_INFO("[univers] titles: title {} was held by {} / {}, not in the Universe: vacant", title, TitleHolder(title, 0),
            TitleHolder(title, 1));
    EmptyTitle(title);  // (its ranking is made then)
  }
  const bool tag = Call(in, base, __imp__sub_82A39CE8, title) != 0;
  const std::vector<Holders> who = ChampionChoices(in, base, u, title);
  const size_t teamless = tag ? Teamless(in, base, u, title, 2).size() : 0;
  if (who.empty() && teamless < 2) {
    BD_INFO("[univers] titles: title {} without a champion, nobody can hold it", title);
    if (!held)
      Inform(in, base, Say(w.nobody, name));
    return;
  }
  std::vector<u32> seeds;
  if (!held && UltimateTournamentsOn()) {
    PPCContext x = in;
    x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
    if (ShowTitle(x, base, u, title))
      seeds = TourneySeeds(x, base, u, title);
  }
  std::vector<std::string> lines;
  std::vector<What> does;
  const auto line = [&](What k, const char *text) { lines.push_back(text), does.push_back(k); };
  // (a brand of its own's title: its champion must be one of its members, he joins it)
  const u32 brands = TitleBrands(u, title), joins = BrandTitlesOn() && !(brands & 3) ? u32(std::countr_zero(brands)) : 32u;
  bool may_join = true;
  for (u32 k = 0; k < (tag ? 2u : 1u); ++k)
    may_join = may_join && !ChampionElsewhere(u, TitleHolder(title, k), joins);
  const std::string keep = joins < 13 ? std::string(w.keep) + " (" + BrandName(u, joins) + ")" : std::string(w.keep);
  if (held && (joins >= 13 || may_join))
    line(kKeep, keep.c_str());
  if (!who.empty())
    line(kPick, w.pick);
  if (teamless >= 2)
    line(kTeam, w.team);
  if (seeds.size() >= 4)
    line(kTourney, w.tourney);
  line(kLeave, w.leave);
  BD_INFO("[univers] titles: title {} ({}): champion asked, {} {}, {} without a team", title,
          held ? "another brand's" : "vacant", who.size(), tag ? "team(s)" : "Superstar(s)", teamless);
  Choose(in, base,
         held ? Say(w.other, name, HoldersName(in, base, {TitleHolder(title, 0), tag ? TitleHolder(title, 1) : 512u}))
              : Say(w.none, name),
         lines, [title, name, who, seeds, does, tag, joins](const PPCContext &in, u8 *base, size_t k) {
           const TitleSetupWords &w = TsWords();
           const u32 u = UniverseBlock(in, base);
           if (!u || k >= does.size())
             return;
           const u32 day = bd::mem::load<u32>(u + kUniverseDay);
           switch (does[k]) {
           case kKeep:
             BD_INFO("[univers] titles: title {} keeps its champion", title);
             if (joins < 13) {
               for (u32 p = 0; p < (tag ? 2u : 1u); ++p)
                 Call(in, base, __imp__sub_826D3DC0, TitleHolder(title, p), joins);
               BD_INFO("[univers] brand titles: {} / {} join brand {}", TitleHolder(title, 0), TitleHolder(title, 1), joins);
               Inform(in, base, name + "\n" + HoldersName(in, base, {TitleHolder(title, 0), tag ? TitleHolder(title, 1) : 512u}) +
                                    ": " + BrandName(u, joins));
             }
             return;
           case kTeam:
             AskNewTeam(in, base, title);
             return;
           case kLeave:
             EmptyTitle(title);
             AppendStats({fmt::format("titlevacant {} {}", title, day)});
             BD_INFO("[univers] titles: title {} left vacant (day {})", title, day);
             if (VacantTitlesOn())
               AskVacantMatch(in, base, title);
             else
               Inform(in, base, Say(w.left, name));
             return;
           case kTourney:
             StartTourney(title, day, seeds);
             Inform(in, base, name + "\n" + w.tourney);
             return;
           case kPick:
             break;
           }
           std::vector<std::string> names;
           for (const Holders &h : who)
             names.push_back(HoldersName(in, base, h));
           Choose(in, base, Say(w.who, name), names, [title, name, who](const PPCContext &in, u8 *base, size_t k) {
             if (k >= who.size())
               return;
             GiveTitle(in, base, title, who[k]);
             BD_INFO("[univers] titles: title {}: first champion {} / {}", title, who[k][0], who[k][1]);
             Inform(in, base, Say(TsWords().done, HoldersName(in, base, who[k]), name));
           });
         });
}

// "titlevacant" lines whose title had no holder since
std::set<u32> LeftVacant() {
  std::set<u32> left;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 t = 0, place = 0, holder = 0;
    if (std::sscanf(line.c_str(), "titlevacant %u", &t) == 1)
      left.insert(t);
    else if (std::sscanf(line.c_str(), "title %u %u %u", &t, &place, &holder) == 3 && place == 0)
      left.erase(t);
  }
  return left;
}

// a show's tag title, 23 if none
u32 TagTitleOf(u32 u, u32 k) {
  for (u32 t = 0; t < 23; ++t)
    if (ShowHas(u, k, t) && bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + t) == 3)
      return t;
  return 23;
}
// one per brand (WWE to RAW and World to SmackDown, or changed in SHOW EDIT)
bool TagTitlesApart(u32 u) {
  const u32 raw = TagTitleOf(u, 0), sd = TagTitleOf(u, 1);
  return raw < 23 && sd < 23 && raw != sd;
}

void SetTagTitles(const PPCContext &in, u8 *base, u32 u, bool apart) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (u32 k = 0; k < 10; ++k) {
    const u32 r = u + kShowRecords + k * kShowRecordSize;
    if (bd::mem::load<u8>(r + 927) == kNoShow || (k >= kFirstCreatedShow && !CreatedShow(u, k)) ||
        OwnBrand(u, k) != kNoBrand)
      continue;
    bool had = k < 2;
    for (u32 t = 0; t < 23; ++t)
      if (bd::mem::load<u8>(r + 904 + t) == 3) {
        had = true;
        bd::mem::store<u8>(r + 904 + t, 0);
      }
    if (!had)
      continue;
    const u32 b = k < 3 ? k : k == 3 ? 2 : CreatedBase(u, k);
    bd::mem::store<u8>(r + 904 + (!apart ? kUnifiedTag : b == 1 ? kWorldTag : kWweTag), 3);
  }
  // the champions: the Unified ones keep their own brand's title; the others are asked (TitleSetupTick)
  const Holders unified = {TitleHolder(kUnifiedTag, 0), TitleHolder(kUnifiedTag, 1)};
  const bool held = TitleHeld(x, base, kUnifiedTag);
  if (apart) {
    const u32 theirs = held && HolderOfBrands(x, base, kUnifiedTag, 2) ? kWorldTag : kWweTag;
    EmptyTitle(kUnifiedTag);
    for (const u32 t : {kWweTag, kWorldTag})
      EmptyTitle(t);
    if (held)
      GiveTitle(in, base, theirs, unified);
  } else {
    for (const u32 t : {kWweTag, kWorldTag})
      EmptyTitle(t);
  }
  for (const u32 t : {kUnifiedTag, kWweTag, kWorldTag})
    g_title_quiet.erase(t);
  BD_INFO("[univers] titles: tag titles {} (Unified champions {} / {})", apart ? "one per brand" : "unified", unified[0],
          unified[1]);
}
}  // namespace

bool VacantTitlesOn() { return TitleSetupOn() && REXCVAR_GET(wwe12_universe_vacant_titles); }

std::vector<std::pair<u32, u32>> VacantForPpv(const PPCContext &in, u8 *base, u32 u, u32 brands) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  static thread_local u32 s_day = ~0u;  // (asked several times a card: its rankings once a day)
  static thread_local std::map<u32, u32> s_contenders;
  static thread_local u32 s_rank = 0;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  if (s_day != day)
    s_day = day, s_contenders.clear();
  std::vector<std::pair<u32, u32>> out;
  for (u32 t = 0; t < 23; ++t) {
    const u32 of = TitleBrands(u, t) & brands;
    if (!of || TitleHolder(t, 0) != kNobody)
      continue;
    bool tourney = BracketTitleOpen(x, base, t, day);
    for (const Tourney &n : OpenTourneys(x, base, day))
      tourney = tourney || n.title == t;
    if (tourney)
      continue;
    const bool tag = Call(x, base, __imp__sub_82A39CE8, t) != 0;
    if (!s_contenders.count(t)) {
      if (!s_rank)
        s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
      if (!s_rank)
        return out;
      const u32 view = x.r1.u32 + 0x800;
      Call(x, base, __imp__sub_826CDC48, view);
      const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, t, s_rank, 180), 180);
      Call(x, base, __imp__sub_826CE098, view);
      u32 count = 0;
      for (u32 k = 0; k < n; ++k)
        count += bd::mem::load<u32>(s_rank + k * 32) < 512 && (!tag || bd::mem::load<u32>(s_rank + k * 32 + 4) < 512);
      s_contenders[t] = count;
      BD_INFO("[univers] titles: title {} is vacant, {} contender(s)", t, count);
    }
    if (s_contenders[t] < 2)
      continue;
    u32 sort = 0;  // the show's: 1 major, 2 minor, 3 tag, 4 Divas
    for (u32 k = 0; k < 10 && !sort; ++k)
      if (ShowHas(u, k, t))
        sort = bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + t);
    const u32 raw = sort == 1 ? 11 : sort == 4 ? 10 : 9;
    out.push_back({t, tag ? 15 : of & 1 ? raw : raw + 3});
  }
  return out;
}

std::vector<u32> VacantMatch(u32 title) {
  std::vector<u32> made;
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 t = 0, place = 0, holder = 0;
    if (line.rfind("vacantmatch ", 0) == 0) {
      std::istringstream in(line.substr(12));
      u32 format = 0, type = 0, day = 0, n = 0, id = 0;
      if (!(in >> t >> format >> type >> day >> n) || t != title || type >= 119)
        continue;
      made = {format, type};
      for (u32 k = 0; k < n && in >> id; ++k)
        made.push_back(id);
    } else if (std::sscanf(line.c_str(), "titlevacant %u", &t) == 1 ||
               (std::sscanf(line.c_str(), "title %u %u %u", &t, &place, &holder) == 3 && place == 0)) {
      if (t == title)
        made.clear();
    }
  }
  return made;
}

// Card rule 4: the champion's places (template code 0, rank 1), taken from the title's holders: left empty when it is
// vacant, and rule 5 (sub_826EF468) skips rank 1; the match, not full, then became an ordinary one (rule 22). For a
// vacant title every place of the ranking is filled here: the Superstars the player chose (a PPV's), else the ranking's
// first ones who are free (sub_826E1E60(set, title, rank, member, 0): 512 when not), a rank asked twice = one team.
// a brand of its own's: the title's contenders (its holders left out), fit ones, not twice on the card
static std::vector<Holders> BrandRanking(const PPCContext &in, u8 *base, u32 title) {
  static thread_local u32 s_rank = 0;
  if (!s_rank)
    s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
  std::vector<Holders> out;
  if (!s_rank)
    return out;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  const bool tag = Call(x, base, __imp__sub_82A39CE8, title) != 0;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D2508, view, title, s_rank, 180), 180);
  Call(x, base, __imp__sub_826CE098, view);
  for (u32 k = 0; k < n; ++k) {
    const u32 a = bd::mem::load<u32>(s_rank + k * 32), b = tag ? bd::mem::load<u32>(s_rank + k * 32 + 4) : u32(kNobody);
    if (a >= 373 || (tag && b >= 373))
      continue;
    bool holder = false;
    for (u32 p = 0; p < (tag ? 2u : 1u); ++p)
      holder = holder || TitleHolder(title, p) == a || (tag && TitleHolder(title, p) == b);
    if (!holder)
      out.push_back({a, b});
  }
  return out;
}
static bool BrandFit(const PPCContext &x, u8 *base, u32 u, u32 id) {
  if (id >= 373 || !Call(x, base, __imp__sub_826D3218, id, 1))
    return false;
  const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
  return index >= 0 && !(bd::mem::load<u32>(u + u32(index) * 112 + 92) & 0x80000000u);
}
// each title's last match before that day, from the results ("match <day> <show> <n> <type> <title> ...")
static std::map<u32, u32> BrandDefenses(u32 before) {
  std::map<u32, u32> last;
  std::ifstream f(StatsFile());
  std::string line;
  u32 d = 0, k = 0, n = 0, type = 0, t = 0;
  while (std::getline(f, line))
    if (std::sscanf(line.c_str(), "match %u %u %u %u %u", &d, &k, &n, &type, &t) == 5 && t < 23 && d < before)
      last[t] = d;
  return last;
}
// the champion of another title of these brands (he has his own match)
static bool BrandChampion(u32 u, u32 id, u32 title, u32 brands) {
  for (u32 t = 0; t < 23; ++t)
    if (t != title && (TitleBrands(u, t) & brands) && (TitleHolder(t, 0) == id || TitleHolder(t, 1) == id))
      return true;
  return false;
}
// who wrestled today already, and who is on this show's next matches (its card is made again after each match, without
// the played ones: the ECW champion wrestled twice, test of 2026-12-24); this title's own match aside
static std::set<u32> OnTonight(const PPCContext &in, u8 *base, u32 u, u32 show, u32 title) {
  std::set<u32> out, played;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  std::ifstream f(StatsFile());
  std::string line;
  while (std::getline(f, line)) {
    u32 d = 0, k = 0, n = 0;
    if (std::sscanf(line.c_str(), "match %u %u %u", &d, &k, &n) != 3 || d != day)
      continue;
    if (k == show)
      played.insert(n - 1);
    for (size_t at = line.find(':'); at != std::string::npos; at = line.find(':', at + 1))
      out.insert(u32(std::strtoul(line.c_str() + line.rfind(' ', at) + 1, nullptr, 10)));
  }
  if (played.empty())
    return out;  // (the show's list may still be last year's)
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 view = x.r1.u32 + 0x800;
  Call(x, base, __imp__sub_826CDC48, view);
  const u32 card = Call(x, base, __imp__sub_826CCC38, view, show), list = card ? bd::mem::load<u32>(card + 4) : 0;
  for (u32 k = 0; list && k < 8; ++k) {
    const u32 e = list + k * 104, places = std::min<u32>(bd::mem::load<u8>(e + 2), 6);
    if (played.count(k) || (bd::mem::load<u8>(e + 1) == title && Call(x, base, __imp__sub_826D4DC8, e)))
      continue;
    for (u32 p = 0; p < places; ++p)
      if (const u32 id = bd::mem::load<u16>(e + 16 + p * 12); id < 373)
        out.insert(id);
  }
  Call(x, base, __imp__sub_826CE098, view);
  return out;
}
static bool OnPpvCard(u32 id) {
  if (!t_ppv_booker || bd::mem::try_load<u32>(t_ppv_booker) != 0x8203EB44u)
    return false;
  for (u32 j = 0; j < 8; ++j) {
    const u32 r = t_ppv_booker + 20 + j * 1320, n = std::min<u32>(bd::mem::load<u32>(r + 16), 40);
    for (u32 p = 0; p < n; ++p)
      if (bd::mem::load<u32>(r + 40 + p * 32) == id)
        return true;
  }
  return false;
}
REX_EXTERN(__imp__sub_826EEC10);
REX_EXTERN(__imp__sub_826E1E60);
REX_EXTERN(__imp__sub_826E1E08);  // availability set: taken? (set, id)
extern "C" REX_FUNC(sub_826EEC10) {
  const PPCContext in = ctx;
  const u32 entry = ctx.r3.u32, record = ctx.r4.u32;
  __imp__sub_826EEC10(ctx, base);
  if (!entry || !record || !TitleSetupOn() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 tpl = bd::mem::load<u32>(entry), set = bd::mem::load<u32>(entry + 40), title = bd::mem::load<u32>(record + 4);
  if (!tpl || !set || title >= 23)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  // a brand of its own's title at a PPV: none of its members are in the game's lists there, so every place is ours
  const u32 u = BrandTitlesOn() ? UniverseBlock(x, base) : 0, brands = u ? TitleBrands(u, title) : 0;
  const bool own = brands && !(brands & 3) && bd::mem::load<u32>(entry + 4) >= 10, held = TitleHolder(title, 0) != kNobody;
  if (held && !own)
    return;
  std::map<u32, std::vector<u32>> teams;  // rank -> its places
  bool champion = false;
  for (u32 k = 0; k < 6; ++k) {
    const u32 slot = tpl + 20 + k * 4, place = record + 40 + k * 32;
    if (bd::mem::load<u8>(slot) != 0 || bd::mem::load<u32>(place) != kNobody)
      continue;
    teams[bd::mem::load<u16>(slot + 2)].push_back(place);
    champion = champion || bd::mem::load<u16>(slot + 2) == 1;
  }
  if (own && held)  // (the game puts the champion in his place itself: only the contender's is empty then)
    for (u32 k = 0; k < 6; ++k)
      champion = champion || (bd::mem::load<u8>(tpl + 20 + k * 4) == 0 && bd::mem::load<u16>(tpl + 22 + k * 4) == 1);
  if (!champion || teams.empty())
    return;  // (a contenders' match: the game's)
  std::vector<u32> chosen;
  if (bd::mem::load<u32>(entry + 4) >= 10 && VacantTitlesOn())
    if (const std::vector<u32> made = VacantMatch(title); made.size() > 2)
      chosen.assign(made.begin() + 2, made.end());
  std::string who;
  const auto put = [&](const std::vector<u32> &places, const std::vector<u32> &ids) {
    for (size_t k = 0; k < places.size(); ++k) {
      bd::mem::store<u32>(places[k], ids[k]);
      Call(x, base, __imp__sub_826E2340, set, ids[k]);
      who += fmt::format(" {}", ids[k]);
    }
  };
  const std::vector<Holders> ranked = own ? BrandRanking(x, base, title) : std::vector<Holders>();
  const std::set<u32> tonight = own ? OnTonight(x, base, u, bd::mem::load<u32>(entry + 4), title) : std::set<u32>();
  const auto free = [&](const std::vector<u32> &ids) {
    if (own)
      return std::all_of(ids.begin(), ids.end(), [&](u32 id) {
        return BrandFit(x, base, u, id) && !OnPpvCard(id) && !tonight.count(id) &&
               (TitleHolder(title, 0) == id || TitleHolder(title, 1) == id || !BrandChampion(u, id, title, brands));
      });
    return std::all_of(ids.begin(), ids.end(), [&](u32 id) { return id < 373 && Call(x, base, __imp__sub_826E1E08, set, id) != 1; });
  };
  size_t next = 0;  // in the chosen ones
  u32 rank = 0;     // in the ranking
  for (const auto &[asked, places] : teams) {
    bool done = false;
    if (own && held && asked == 1) {
      std::vector<u32> ids;
      for (size_t k = 0; k < places.size(); ++k)
        ids.push_back(TitleHolder(title, u32(std::min<size_t>(k, 1))));
      if (!free(ids))
        return;  // (no champion, no title match)
      put(places, ids);
      continue;
    }
    while (!done && next + places.size() <= chosen.size()) {
      const std::vector<u32> ids(chosen.begin() + next, chosen.begin() + next + places.size());
      next += places.size();
      if ((done = free(ids)))
        put(places, ids);
    }
    for (; !done && rank < 30; ++rank) {
      std::vector<u32> ids;
      for (size_t k = 0; k < places.size(); ++k)
        ids.push_back(!own                                        ? Call(x, base, __imp__sub_826E1E60, set, title, rank, u32(k), 0)
                      : rank < ranked.size() && k < 2 ? ranked[rank][k]
                                                      : 512u);
      if ((done = free(ids)))
        put(places, ids);
    }
  }
  BD_INFO("[univers] titles: {} title {}'s match (show {}):{} ({} chosen)", held ? "brand" : "vacant", title, bd::mem::load<u32>(entry + 4), who,
          chosen.size());
}

const char *TagTitlesMenuName() { return TsWords().tags; }

void TagTitlesMenu(const PPCContext &in, u8 *base) {
  const TitleSetupWords &w = TsWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const bool apart = TagTitlesApart(u);
  Choose(in, base, Say(w.tags_ask, apart ? w.two : w.one), {w.one, w.two},
         [apart](const PPCContext &in, u8 *base, size_t k) {
           const TitleSetupWords &w = TsWords();
           const u32 u = UniverseBlock(in, base);
           if (!u)
             return;
           if ((k == 1) != apart)
             SetTagTitles(in, base, u, k == 1);
           if (k != 1) {
             Inform(in, base, Say(w.tags_one, TitleName(in, base, kUnifiedTag)));
             return;
           }
           const u32 raw = TagTitleOf(u, 0), sd = TagTitleOf(u, 1);
           g_title_quiet.erase(raw), g_title_quiet.erase(sd);  // (a vacant one is asked again)
           std::string text = Say(w.tags_two, TitleName(in, base, raw), TitleName(in, base, sd));
           const u32 of_raw = u32(ChampionChoices(in, base, u, raw).size()), of_sd = u32(ChampionChoices(in, base, u, sd).size());
           BD_INFO("[univers] titles: tag titles {} / {}, teams: RAW {}, SmackDown {}", raw, sd, of_raw, of_sd);
           if (of_raw < 2 || of_sd < 2) {  // (no contenders)
             char few[256];
             std::snprintf(few, sizeof few, w.few, of_raw, of_sd, TeamsWords().label);
             text += few;
           }
           Inform(in, base, text);
         });
}

// SHOW EDIT opened (saved = false: which titles have a show), or its SAVE (the ones given now).
void TitleSetupShowEdit(const PPCContext &in, u8 *base, bool saved) {
  const u32 u = TitleSetupOn() ? UniverseBlock(in, base) : 0;
  if (!u)
    return;
  for (u32 t = 0; t < 23; ++t) {
    bool has = false;
    for (u32 k = 0; k < 10; ++k)
      has = has || ShowHas(u, k, t);
    if (!saved)
      g_title_had[t] = has;
    else if (has && !g_title_had[t])
      g_title_new.insert(t), g_title_quiet.erase(t);
  }
}

// The Universe menu, nothing else open: once a second, a show's title without a champion.
void TitleSetupTick(const PPCContext &in, u8 *base, u32 screen) {
  static u32 s_screen = 0, s_frames = 0;
  if (s_screen != screen) {
    s_screen = screen;
    s_frames = 0;
  }
  if (++s_frames % 60 != 0 || bd::mem::load<u32>(kInUniverseFlag) != 1 || !Call(in, base, __imp__sub_8254E7D0, 0))
    return;
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  if (s_frames == 60)
    g_title_quiet = LeftVacant();
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  for (u32 t = 0; t < 23; ++t) {
    const u32 brands = TitleBrands(u, t);
    if (!brands) {
      g_title_new.erase(t);
      continue;
    }
    const bool held = TitleHeld(x, base, t);
    const bool ask = held ? (g_title_new.count(t) || (BrandTitlesOn() && !(brands & 3))) &&
                                !HolderOfBrands(x, base, t, brands)
                          : true;
    g_title_new.erase(t);
    if (!ask) {
      g_title_quiet.erase(t);
      continue;
    }
    if (!g_title_quiet.insert(t).second)
      continue;
    const std::vector<Bracket> open = OpenBrackets(x, base, bd::mem::load<u32>(u + kUniverseDay));
    if (!held && std::any_of(open.begin(), open.end(), [t](const Bracket &b) { return b.kind == kBracketVacant && b.title == t; }))
      continue;  // (its tournament is on)
    g_screen = screen;
    AskChampion(in, base, u, t, held);
    return;
  }
}

// A title's ranking (view, title, out, max): which screen asks (see above).
extern "C" REX_FUNC(sub_826D2508) {
  const bool was = t_ranking_screen;
  t_ranking_screen = ctx.lr == 0x825530DC || ctx.lr == 0x82555124;
  __imp__sub_826D2508(ctx, base);
  t_ranking_screen = was;
}
extern "C" REX_FUNC(sub_826D3218) {
  if (ctx.lr == 0x826CFE94 && (ctx.r3.u32 & 0xFFFF) == kNobody && !t_ranking_screen && TitleSetupOn() &&
      bd::mem::load<u32>(kInUniverseFlag) == 1) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_826D3218(ctx, base);
}

// The tag rankings (view, title, out, max, order): entries of 32 bytes {5 Superstars, size, points x 2}.
extern "C" REX_FUNC(sub_826D1C88) {
  const u32 title = ctx.r4.u32, out = ctx.r5.u32, max = ctx.r6.u32;
  if (!TitleSetupOn() || title >= 23 || !out || !max || bd::mem::load<u32>(kInUniverseFlag) != 1) {
    __imp__sub_826D1C88(ctx, base);
    return;
  }
  PPCContext x = ctx;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = UniverseBlock(x, base), brands = u ? TitleBrands(u, title) : 0;
  if (!brands || (brands & 3) == 3) {  // (both brands', or no show's: the game's)
    __imp__sub_826D1C88(ctx, base);
    return;
  }
  const u32 all = x.r1.u32 + 0x100;  // (70 teams at most)
  const u32 n = std::min<u32>(Call(x, base, __imp__sub_826D1C88, ctx.r3.u32, title, all, 70, ctx.r7.u32), 70);
  u32 kept = 0;
  for (u32 k = 0; k < n && kept < max; ++k) {
    const u32 at = all + k * 32;
    bool ours = true;
    for (u32 m = 0; m < 2 && ours; ++m) {
      const u32 id = bd::mem::load<u32>(at + m * 4);
      const u32 b = id < 512 ? Call(x, base, __imp__sub_826D2B50, id) : 99;
      ours = b < 32 && (brands >> b & 1);
    }
    if (ours)
      std::memcpy(bd::mem::at<u8>(out + kept++ * 32), bd::mem::at<u8>(at), 32);
  }
  for (u32 k = kept; k < max; ++k)  // (the empty entries, as the game's)
    for (u32 w = 0; w < 8; ++w)
      bd::mem::store<u32>(out + k * 32 + w * 4, w < 5 ? u32(kNobody) : 0u);
  ctx.r3.u64 = kept;
}

// The stories: is this Superstar a champion of that kind (id, kind; 2 = tag team)? Only RAW's tag title was looked at.
extern "C" REX_FUNC(sub_826D7D90) {
  const u32 id = ctx.r3.u32, kind = ctx.r4.u32;
  __imp__sub_826D7D90(ctx, base);
  if (ctx.r3.u32 || kind != 2 || id >= 512 || !TitleSetupOn() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 title = Call(ctx, base, __imp__sub_826D26D8, 1, 2);
  if (title < 23 && (TitleHolder(title, 0) == id || TitleHolder(title, 1) == id))
    ctx.r3.u64 = 1;
}

// ---- a brand of its own's titles (wwe12_universe_brand_titles, asked by the user on 2026-12-24) -----------------------
//
// SHOW EDIT > CHAMPIONSHIPS gives a created show of ECW, NXT... its titles, but the game only knew the brands of its
// shows 0-3: such a title had no ranking (sub_826CFDA8 looks at four shows), no page in RANKINGS, and was never at
// stake. Now: its brand's members are ranked; RANKINGS' LB / RB go on to the brand; its titles are at stake at the PPVs it
// takes part in (the player's choice: SHOW EDIT's brands, all of them at first) while there is room, at a PPV of its own
// (neither RAW nor SmackDown: the card re-cast with its members), and on its show when a title was not for eight weeks; a
// vacant one is decided at the next PPV.
bool BrandTitlesOn() {
  return Enabled() && REXCVAR_GET(wwe12_universe_brand_titles) && REXCVAR_GET(wwe12_universe_third_brand) &&
         REXCVAR_GET(wwe12_universe_title_setup);
}

u32 OwnBrandsMask(u32 u) {
  u32 mask = 0;
  for (const u32 k : OwnBrandShows(u))
    mask |= 1u << OwnBrand(u, k);
  return mask;
}

// does he hold a title that isn't this brand's?
bool ChampionElsewhere(u32 u, u32 id, u32 brand) {
  for (u32 t = 0; t < kTitleCount; ++t)
    if ((TitleHolder(t, 0) == id || TitleHolder(t, 1) == id) &&
        (!BrandTitlesOn() || !(TitleBrands(u, t) >> brand & 1)))
      return true;
  return false;
}

// A PPV's brands, as the player chose them (EDIT CALENDAR > HOST SHOW; SHOW EDIT's are greyed for a PPV): all 13 at first.
bool PpvHas(u32 u, u32 ppv, u32 brand) {
  return ppv >= 10 && ppv <= 22 && brand < 13 && bd::mem::load<u8>(u + kShowRecords + ppv * kShowRecordSize + 929 + brand);
}
// neither RAW nor SmackDown: the PPV of a brand of its own (the first one with a show), kNoBrand if none
u32 PpvBrand(u32 u, u32 ppv) {
  if (!BrandTitlesOn() || ppv < 10 || ppv > 22 || PpvHas(u, ppv, 0) || PpvHas(u, ppv, 1))
    return kNoBrand;
  const u32 mask = OwnBrandsMask(u);
  for (const u32 b : kOwnBrands)
    if ((mask >> b & 1) && PpvHas(u, ppv, b))
      return b;
  return kNoBrand;
}
// does the brand take part in a PPV of the calendar?
bool BrandAtPpvs(u32 u, u32 brand) {
  for (u32 k = 0; k < 48; ++k)
    if (PpvHas(u, bd::mem::load<u8>(u + kPpvTable + k), brand))
      return true;
  return false;
}
u32 OwnBrandShow(u32 u, u32 brand) {
  for (const u32 k : OwnBrandShows(u))
    if (OwnBrand(u, k) == brand)
      return k;
  return 0xFF;
}
bool BrandHasTitle(u32 u, u32 brand, u32 title) {
  const u32 k = OwnBrandShow(u, brand);
  return k < 10 && title < 23 && ShowHas(u, k, title);
}

// A title for the brand's night: on its show the one not defended for the longest time, eight weeks at least (the PPVs
// come first; four when the brand is in none); at its own PPV (ppv) each one, the major first, a vacant one between the ranking's first two.
bool PickBrandDefense(const PPCContext &in, u8 *base, u32 u, u32 show, const std::vector<u32> &fit,
                      const std::set<u32> &used, bool team_match, bool ppv, const std::set<u32> &done, BrandDefense &out) {
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  const auto last = BrandDefenses(day);  // (not tonight's: the card made again keeps the same title)
  const bool at_ppvs = BrandAtPpvs(u, OwnBrand(u, show));  // (else its show is the only place for its titles)
  std::vector<std::array<u32, 3>> order;  // {last defense + 1 or 0, kind, title}
  for (u32 t = 0; t < 23; ++t) {
    if (!ShowHas(u, show, t) || done.count(t))
      continue;
    const u32 kind = bd::mem::load<u8>(u + kShowRecords + show * kShowRecordSize + 904 + t);
    const auto had = last.find(t);
    if (ppv) {
      order.push_back({0, kind, t});
      continue;
    }
    if (had == last.end() || day - had->second >= (at_ppvs ? 56u : 28u))
      order.push_back({had == last.end() ? 0 : had->second + 1, kind, t});
  }
  std::sort(order.begin(), order.end());
  const auto ready = [&](u32 id) { return !used.count(id) && std::find(fit.begin(), fit.end(), id) != fit.end(); };
  for (const auto &[when, kind, t] : order) {
    const bool tag = Call(in, base, __imp__sub_82A39CE8, t) != 0;
    if (tag && !team_match)
      continue;
    Holders champion = {TitleHolder(t, 0), tag ? TitleHolder(t, 1) : u32(kNobody)};
    const bool vacant = champion[0] == kNobody;
    if (vacant ? !ppv && at_ppvs : !ready(champion[0]) || (tag && !ready(champion[1]))) {
      BD_INFO("[univers] brand titles: title {}: {}", t, vacant ? "vacant, the next PPV decides" : "its champion can't be there");
      continue;
    }
    std::vector<Holders> two;
    if (!vacant)
      two.push_back(champion);
    for (const Holders &h : BrandRanking(in, base, t))
      if (two.size() < 2 && ready(h[0]) && (!tag || ready(h[1])) &&
          !(ppv && BrandChampion(u, h[0], t, 1u << OwnBrand(u, show))))
        two.push_back(h);
    if (two.size() < 2) {
      BD_INFO("[univers] brand titles: title {} has no contender ready", t);
      continue;
    }
    out.title = t;
    out.champion[0] = two[0][0], out.champion[1] = two[0][1];
    out.contender[0] = two[1][0], out.contender[1] = two[1][1];
    return true;
  }
  return false;
}

// the titles of brands of their own that can be at stake at a PPV of RAW and SmackDown, the oldest defenses first
std::vector<BrandPpvMatch> BrandPpvTitles(const PPCContext &in, u8 *base, u32 u, u32 ppv) {
  std::vector<std::array<u32, 3>> order;
  const auto last = BrandDefenses(bd::mem::load<u32>(u + kUniverseDay));  // (asked several times a card: not today's)
  for (const u32 k : OwnBrandShows(u))
    for (u32 t = 0; t < 23; ++t) {
      if (!PpvHas(u, ppv, OwnBrand(u, k)) || !ShowHas(u, k, t) || (TitleBrands(u, t) & 3) || TitleHolder(t, 0) == kNobody)
        continue;  // (a shared title is RAW's or SmackDown's match; a vacant one: VacantForPpv)
      const bool tag = Call(in, base, __imp__sub_82A39CE8, t) != 0;
      if (!HolderOfBrands(in, base, t, TitleBrands(u, t)) || !BrandFit(in, base, u, TitleHolder(t, 0)) ||
          (tag && !BrandFit(in, base, u, TitleHolder(t, 1))) || BrandRanking(in, base, t).empty())
        continue;
      const auto had = last.find(t);
      order.push_back({had == last.end() ? 0 : had->second + 1, bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + t), t});
    }
  std::sort(order.begin(), order.end());
  std::vector<BrandPpvMatch> out;
  for (const auto &[when, kind, t] : order)
    out.push_back({t, kind == 1 ? 14u : kind == 2 ? 12u : kind == 3 ? 15u : 13u});
  return out;
}

// Night of Champions: the titles of these brands that can be at stake, the first match first (the majors last, the
// game's main event the last one). More than 8: the majors, then the oldest defenses. A Superstar with two titles
// defends the more important one. The card is made again after each match: the same list all night (one for all
// threads), though the holders change.
std::vector<ChampionsMatch> ChampionsCard(const PPCContext &in, u8 *base, u32 u, u32 ppv, u32 brands,
                                          const std::map<u32, u32> &layout, u32 main_event) {
  static std::mutex s_mutex;
  static std::string s_night, s_state;
  static std::vector<ChampionsMatch> s_card;
  std::lock_guard<std::mutex> lock(s_mutex);
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  std::string night = fmt::format("{} {} {:X}", day, ppv, brands), state;
  for (u32 t = 0; t < 23; ++t) {
    if (!(TitleBrands(u, t) & brands))
      continue;
    night += fmt::format(" {}", t);
    state += fmt::format(" {}:{}/{}", t, TitleHolder(t, 0), TitleHolder(t, 1));
    if (TitleHolder(t, 0) == kNobody)
      if (const std::vector<u32> made = VacantMatch(t); !made.empty())
        state += fmt::format("f{}", made[0]);
  }
  if (night == s_night && !s_card.empty()) {
    if (state == s_state)
      return s_card;
    std::ifstream f(StatsFile());
    std::string line;
    const std::string today = fmt::format("match {} {} ", day, ppv);
    while (std::getline(f, line))
      if (line.rfind(today, 0) == 0)
        return s_card;  // (one of its matches is over)
  }
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
  struct Row {
    u32 title, sort, when, tpl;  // sort: 0 major, 1 minor, 2 tag, 3 Divas
    bool own;
  };
  std::vector<Row> rows;
  const auto last = BrandDefenses(day);
  const auto vacant = VacantTitlesOn() ? VacantForPpv(x, base, u, brands) : std::vector<std::pair<u32, u32>>();
  std::string left;
  for (u32 t = 0; t < 23; ++t) {
    const u32 of = TitleBrands(u, t);
    if (!(of & brands))
      continue;
    const bool own = !(of & 3), tag = Call(x, base, __imp__sub_82A39CE8, t) != 0, held = TitleHolder(t, 0) != kNobody;
    bool ready = !own || BrandTitlesOn();
    if (held)
      ready = ready && TitleHeld(x, base, t) && BrandFit(x, base, u, TitleHolder(t, 0)) &&
              (!tag || BrandFit(x, base, u, TitleHolder(t, 1))) && (!own || HolderOfBrands(x, base, t, of)) &&
              !BrandRanking(x, base, t).empty();
    else
      ready = ready && std::any_of(vacant.begin(), vacant.end(), [&](const auto &v) { return v.first == t; });
    u32 sort = tag ? 2 : 1;
    for (u32 k = 0; k < 10; ++k)
      if (ShowHas(u, k, t))
        if (const u32 kind = bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + t); kind >= 1 && kind <= 4) {
          sort = kind - 1;
          break;
        }
    static constexpr u32 kKind[4] = {14, 12, 15, 13};
    const u32 kind = kKind[sort] - ((of & 3) == 1 && sort != 2 ? 3 : 0);
    u32 tpl = PlainTitleTemplate(x, base, kind);
    if (!tpl && sort != 2)
      tpl = PlainTitleTemplate(x, base, kind < 12 ? kind + 3 : kind - 3);
    if (const auto it = layout.find(t); held && !own && it != layout.end()) {
      tpl = it->second;
    } else if (!held && tpl) {
      const std::vector<u32> made = VacantMatch(t);
      tpl = MadeTitleTemplate(tpl, t, made.empty() ? (tag ? 4 : 1) : made[0]);
    }
    if (!ready || !tpl) {
      left += fmt::format(" {}", t);
      continue;
    }
    const auto had = last.find(t);
    rows.push_back({t, sort, had == last.end() ? 0 : had->second + 1, tpl, own});
  }
  std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
    return std::make_tuple(a.sort != 0, a.when, a.sort, a.title) < std::make_tuple(b.sort != 0, b.when, b.sort, b.title);
  });
  std::set<u32> busy;
  std::vector<Row> card;
  for (const Row &r : rows) {
    std::vector<u32> ids;
    for (u32 p = 0; p < 2; ++p)
      if (const u32 id = TitleHolder(r.title, p); id != kNobody && (p == 0 || r.sort == 2))
        ids.push_back(id);
    if (card.size() >= 8 || std::any_of(ids.begin(), ids.end(), [&](u32 id) { return busy.count(id) != 0; })) {
      left += fmt::format(" {}", r.title);
      continue;
    }
    busy.insert(ids.begin(), ids.end());
    card.push_back(r);
  }
  std::sort(card.begin(), card.end(), [&](const Row &a, const Row &b) {
    const auto key = [&](const Row &r) {
      return std::make_tuple(r.title == main_event, 3 - r.sort, !r.own, r.title);
    };
    return key(a) < key(b);
  });
  s_night = night, s_state = state;
  s_card.clear();
  std::string titles;
  for (const Row &r : card) {
    s_card.push_back({r.title, r.tpl});
    titles += fmt::format(" {}", r.title);
  }
  BD_INFO("[univers] night of champions: PPV {} (day {}, brands {:X}): titles{}; left out:{}", ppv, day, brands, titles,
          left.empty() ? " none" : left);
  return s_card;
}

// A title's ranking: the Superstars of its shows' brands (sub_826E1968(filter, id)), those of ours too.
REX_EXTERN(__imp__sub_826CFDA8);
REX_EXTERN(__imp__sub_826E1968);
thread_local u32 t_ranked_brands = 0;
extern "C" REX_FUNC(sub_826CFDA8) {
  const u32 title = ctx.r4.u32, was = t_ranked_brands;
  t_ranked_brands = 0;
  if (title < 23 && BrandTitlesOn() && bd::mem::load<u32>(kInUniverseFlag) == 1)
    if (const u32 u = UniverseBlock(ctx, base))
      if (const u32 brands = TitleBrands(u, title); brands & ~3u)
        t_ranked_brands = brands;
  __imp__sub_826CFDA8(ctx, base);
  t_ranked_brands = was;
}
extern "C" REX_FUNC(sub_826E1968) {
  const u32 brands = ctx.lr == 0x826CFEF4 ? t_ranked_brands : 0;
  if (!brands) {
    __imp__sub_826E1968(ctx, base);
    return;
  }
  const u32 b = Call(ctx, base, __imp__sub_826D2B50, ctx.r4.u32);
  ctx.r3.u64 = b < 32 && (brands >> b & 1) ? 1 : 0;
}

// RANKINGS' page of such a show.
extern "C" REX_FUNC(sub_826CCB88) {
  const u32 lr = u32(ctx.lr);
  if (lr == 0x82551F84 || lr == 0x82552088 || lr == 0x82553624)
    if (const int show = RankShow(); show >= 0)
      ctx.r4.u64 = u32(show);
  __imp__sub_826CCB88(ctx, base);
}
REX_EXTERN(__imp__sub_82551320);  // a show's logo (layout, 3 elements, show, its picture)
extern "C" REX_FUNC(sub_82551320) {
  const u32 lr = u32(ctx.lr);
  if (lr == 0x82551DC4 || lr == 0x82551E7C)
    if (const int show = RankShow(); show >= 0)
      ctx.r7.u64 = u32(show);
  __imp__sub_82551320(ctx, base);
}
REX_EXTERN(__imp__sub_82431780);  // an element's colour (layout, element, colour)
extern "C" REX_FUNC(sub_82431780) {
  if (ctx.lr == 0x82551D90 && RankShow() >= 0)  // (SmackDown's mark: not lit, as RAW's)
    ctx.r5.u64 = ctx.r1.u32 + 96;
  __imp__sub_82431780(ctx, base);
}
// The marks between LB and RB (asked by the user, 2026-12-25): the layout has two (827 / 828, "tab" _01 / _02, x 196 and
// 204; read from MnLayHD.pac), one a brand. One more for each brand's page of ours (two at most) in the places of the
// two contender lists (835 / 836, same group), which only a title's ranking shows (R+2360 = 1): sub_82551CB8 alone
// hides / shows them, and it runs at each change of page or of R+2360, so they are put back before it. RB (829) and
// the name (830) go right of them.
struct BrandMarks {
  u32 array = 0, n = 0;
  std::vector<u8> own[2];  // 835's / 836's bytes
  float x829 = 0, x830 = 0, w830 = 0;
} g_marks;
void BrandMarksBack(u32 array) {
  const u32 n = std::exchange(g_marks.n, 0);
  if (!n || array != g_marks.array || !SameName(array + 835 * kSprite, 80, "tab"))
    return;  // (none, or the layout loaded again meanwhile)
  for (u32 k = 0; k < n; ++k)
    std::memcpy(bd::mem::at<u8>(array + (835 + k) * kSprite), g_marks.own[k].data(), kSprite);
  bd::mem::store<float>(array + 829 * kSprite + 4, g_marks.x829);
  bd::mem::store<float>(array + 830 * kSprite + 4, g_marks.x830);
  bd::mem::store<float>(array + 830 * kSprite + 20, g_marks.w830);
}
extern "C" REX_FUNC(sub_82551CB8) {  // RANKINGS: its logo, marks and lists for the page (R)
  const PPCContext in = ctx;
  const u32 r = ctx.r3.u32, layout = bd::mem::load<u32>(r + 296);
  const u32 array = layout && bd::mem::load<u32>(layout + 24) > 887 ? bd::mem::load<u32>(layout + 8) : 0;
  if (array)
    BrandMarksBack(array);
  __imp__sub_82551CB8(ctx, base);
  if (!array || !BrandTitlesOn() || bd::mem::load<u32>(kInUniverseFlag) != 1 || bd::mem::load<u32>(r + 2360) != 0)
    return;
  const std::vector<u32> shows = OwnBrandShows(UniverseBlock(in, base));
  const u32 n = std::min<u32>(u32(shows.size()), 2);
  if (!n || !SameName(array + 827 * kSprite, 80, "tab") || !SameName(array + 828 * kSprite, 80, "tab") ||
      !SameName(array + 835 * kSprite, 80, "contender_list"))
    return;
  const u32 last = array + 828 * kSprite, rb = array + 829 * kSprite, name = array + 830 * kSprite;
  const float x = bd::mem::load<float>(last + 4), step = x - bd::mem::load<float>(array + 827 * kSprite + 4);
  g_marks.array = array;
  g_marks.n = n;
  g_marks.x829 = bd::mem::load<float>(rb + 4);
  g_marks.x830 = bd::mem::load<float>(name + 4);
  g_marks.w830 = bd::mem::load<float>(name + 20);
  const auto it = std::find(shows.begin(), shows.end(), u32(RankShow()));
  const u32 page = RankShow() < 0 || it == shows.end() ? ~0u : std::min<u32>(u32(it - shows.begin()), n - 1);
  for (u32 k = 0; k < n; ++k) {
    const u32 at = array + (835 + k) * kSprite;
    g_marks.own[k].assign(bd::mem::at<u8>(at), bd::mem::at<u8>(at) + kSprite);
    std::memcpy(bd::mem::at<u8>(at), bd::mem::at<u8>(last), kSprite);
    bd::mem::store<float>(at + 4, x + step * float(k + 1));
    bd::mem::store<u32>(at + 180, 0);
    static constexpr float kLit[4] = {234, 170, 60, 255}, kPlain[4] = {93, 93, 94, 255};  // (the game's two)
    for (u32 c = 0; c < 4; ++c)
      bd::mem::store<float>(at + 184 + c * 4, (k == page ? kLit : kPlain)[c] / 255.0f);
  }
  const float by = step * float(n);
  bd::mem::store<float>(rb + 4, g_marks.x829 + by);
  bd::mem::store<float>(name + 4, g_marks.x830 + by);
  bd::mem::store<float>(name + 20, g_marks.w830 - by);
  static bool s_said = false;
  if (!std::exchange(s_said, true))
    BD_INFO("[univers] rankings: {} mark(s) more between LB and RB (x {}, step {})", n, x, step);
}
extern "C" REX_FUNC(sub_82552048) {  // the champions' names, drawn last: a title it hasn't left no text
  const u32 r = ctx.r3.u32;
  __imp__sub_82552048(ctx, base);
  const u32 layout = RankShow() >= 0 && bd::mem::load<u32>(r + 2360) == 0 ? bd::mem::load<u32>(r + 296) : 0;
  const u32 array = layout ? bd::mem::load<u32>(layout + 8) : 0;
  if (!array || bd::mem::load<u32>(layout + 24) <= 887)
    return;
  {  // (title 23's holder is read past the table: Superstar 0's portrait)
    const u32 u = UniverseBlock(ctx, base), record = u + kShowRecords + u32(RankShow()) * kShowRecordSize;
    for (u32 k = 0; u && k < 4; ++k) {
      bool there = false;
      for (u32 t = 0; t < 23; ++t)
        there = there || bd::mem::load<u8>(record + 904 + t) == k + 1;
      if (there)
        continue;
      bd::mem::store<u32>(r + 8900 + k * 8, 512);
      bd::mem::store<u32>(r + 8904 + k * 8, 512);
      for (const u32 e : {842 + 12 * k + (k == 3 ? 3 : 0), 843 + 12 * k + (k == 3 ? 3 : 0)})
        bd::mem::store<u32>(array + e * 240 + 200, 0);  // (its name, emptied below)
    }
  }
  for (const u32 e : {841, 842, 843, 853, 854, 855, 865, 866, 867, 880, 881, 882})
    if (const u32 at = array + e * 240; bd::mem::load<u32>(at + 200) == 0) {
      bd::mem::store<u32>(at + 200, 0x82001AF0);  // the game's empty text
      bd::mem::store<u32>(at + 228, bd::mem::load<u32>(at + 228) & ~0x10u);
    }
}
REX_EXTERN(__imp__sub_82552F10);  // RANKINGS: shown
extern "C" REX_FUNC(sub_82552F10) {
  if (g_rank_show >= 0) {  // (the show deleted, or another save)
    const std::vector<u32> shows = OwnBrandShows(UniverseBlock(ctx, base));
    if (std::find(shows.begin(), shows.end(), u32(g_rank_show)) == shows.end())
      g_rank_show = -1;
  }
  __imp__sub_82552F10(ctx, base);
}
REX_EXTERN(__imp__sub_82553848);  // RANKINGS' LB / RB (screen): the other brand
extern "C" REX_FUNC(sub_82553848) {
  const u32 screen = ctx.r3.u32;
  if (BrandTitlesOn() && bd::mem::load<u32>(kInUniverseFlag) == 1 && bd::mem::load<u32>(screen + 2332) == 0) {
    const std::vector<u32> shows = OwnBrandShows(UniverseBlock(ctx, base));
    const u32 n = 2 + u32(shows.size());
    u32 at = bd::mem::load<u32>(screen + 2324) ? 1 : 0;
    if (const auto it = std::find(shows.begin(), shows.end(), u32(g_rank_show)); g_rank_show >= 0 && it != shows.end())
      at = 2 + u32(it - shows.begin());
    at = (at + ((bd::mem::load<u32>(screen + 64) & kLB) ? n - 1 : 1)) % n;
    g_rank_show = at < 2 ? -1 : int(shows[at - 2]);
    bd::mem::store<u32>(screen + 2324, at == 0 ? 1 : 0);  // (the game flips it)
    BD_INFO("[univers] rankings: page {} of {} (show {})", at + 1, n, at < 2 ? int(at) : g_rank_show);
  } else {
    g_rank_show = BrandTitlesOn() ? g_rank_show : -1;
  }
  __imp__sub_82553848(ctx, base);
}

// ---- PPVs of 9 to 14 matches (2.0, the user's wish of 2026-12-25: "entre 6 et 14 comme sur les nouveaux 2K") ---------
//
// A show's record (984 bytes, saved) holds 8 card entries of 104 bytes, and the booker, the result code and the screens
// stop at 8 as well. So a longer card is two halves: the game's own booking is the main one (its main event, titles,
// special matches: 8), and once it is written (sub_826C8120) an opening half of 1 to 6 matches without a title is made
// here of the Superstars who are not on it. One half is in the game's record, the other is kept here (and in
// universe_big_ppv.txt); LEFT / RIGHT on MATCH CARDS shows the other one. At the end of the show (sub_826D1078, the next
// day), while the other half has matches to play, it takes the place of the first instead: the same evening, or - the
// player's choice for that PPV ("ppvnights <ppv> 2") - on the Sunday, the first half being on the Saturday.
REX_EXTERN(__imp__sub_826D1078);  // Universe: the next day (view, 0)
REX_EXTERN(__imp__sub_826C8120);  // the booker's job looked at: its card written when done (job)
REX_EXTERN(__imp__sub_826CD4C0);  // the card's entry to write for a booked match (list, match), 0 none
REX_EXTERN(__imp__sub_826C4778);  // no other match of the show played yet? (-, match): the news list is cleared
REX_EXTERN(__imp__sub_826E3160);  // a Superstar who loses momentum when not on the card (id)
REX_EXTERN(__imp__sub_82555190);  // MATCH CARDS: the list made again (card)
REX_EXTERN(__imp__sub_82556138);  // MATCH CARDS: its button bar (card, 1 now)
REX_EXTERN(__imp__sub_825566A8);  // MATCH CARDS entered (card)
REX_EXTERN(__imp__sub_826D4888);  // card entry emptied (entry, type)
REX_EXTERN(__imp__sub_826D4E00);  // card entry: its flag of a booked match (entry, on)
REX_EXTERN(__imp__sub_826D47F8);  // a place emptied (place)
REX_EXTERN(__imp__sub_826D4A90);  // card entry: a place written (entry, n, place)
REX_EXTERN(__imp__sub_82A30590);  // a match type's definition (type): +3 + 3 p the side of place p
REX_EXTERN(__imp__sub_826CE300);  // a Superstar's points in a title's ranking (id, title)

namespace {
constexpr u32 kHalf = 8 * 104;
using Half = std::array<u8, kHalf>;
struct BigCard {
  u32 day = ~0u, ppv = 0;  // (the day its half on the game's card is for)
  bool two = false;        // Saturday + Sunday
  bool main_shown = false; // the half on the game's card
  u32 opening = 0;         // the opening half's matches
  u32 turns = 0;           // how many times the show went on with the other half
  Half shown{}, other{};   // the half on the game's card when it was put there, and the other one
  std::array<u16, 46> champions{};
};
std::mutex g_big_lock;
BigCard g_big;
bool g_big_loaded = false;
std::atomic<bool> g_big_redraw{false};  // (the halves changed places away from MATCH CARDS)
std::atomic<bool> g_big_any{true};  // (a card of that sort may be known: the hooks below look further)
thread_local u32 t_job_mode = 0;
thread_local bool t_big_written = false;
thread_local const std::set<u32> *t_big_rest = nullptr;

u16 HalfU16(const Half &h, u32 at) { return u16(h[at] << 8 | h[at + 1]); }
bool HalfRumble(u32 type) { return type >= 20 && type <= 22; }
u32 HalfPlaces(const Half &h, u32 k) { return h[k * 104 + 3] && h[k * 104] < 119 ? std::min<u32>(h[k * 104 + 2], 40) : 0; }
std::set<u32> HalfPeople(const Half &h) {
  std::set<u32> people;
  for (u32 k = 0; k < 8; ++k)
    for (u32 p = 0, n = HalfPlaces(h, k), step = HalfRumble(h[k * 104]) ? 2 : 12; p < n && (step == 2 || p < 6); ++p)
      if (const u32 id = HalfU16(h, k * 104 + 16 + step * p); id < 512)
        people.insert(id);
  return people;
}
u32 HalfCount(const Half &h, u32 state) {  // its matches: 1 to play, 2 played
  u32 n = 0;
  for (u32 k = 0; k < 8; ++k)
    n += h[k * 104 + 3] == state;
  return n;
}
u32 BigList(u32 u, u32 ppv) { return u + kShowRecords + ppv * kShowRecordSize; }
Half ReadHalf(u32 list) {
  Half h;
  std::memcpy(h.data(), bd::mem::at<u8>(list), kHalf);
  return h;
}
void WriteHalf(u32 list, const Half &h) { std::memcpy(bd::mem::at<u8>(list), h.data(), kHalf); }

std::filesystem::path BigFile() {
  const std::filesystem::path shows = ShowsFile();
  return shows.empty() ? shows : shows.parent_path() / "universe_big_ppv.txt";
}
void SaveBig() {
  const std::filesystem::path file = BigFile();
  if (file.empty())
    return;
  std::ofstream f(file, std::ios::trunc);
  if (g_big.day == ~0u)
    return;
  f << fmt::format("card {} {} {} {} {} {}\n", g_big.day, g_big.ppv, u32(g_big.two), u32(g_big.main_shown), g_big.opening,
                   g_big.turns);
  for (const Half *h : {&g_big.shown, &g_big.other}) {
    f << (h == &g_big.shown ? "shown " : "other ");
    for (const u8 b : *h)
      f << fmt::format("{:02X}", b);
    f << '\n';
  }
  f << "champions";
  for (const u16 c : g_big.champions)
    f << ' ' << c;
  f << '\n';
}
void LoadBig() {
  const std::filesystem::path file = BigFile();
  if (g_big_loaded || file.empty())
    return;
  g_big_loaded = true;
  g_big_any = false;
  std::ifstream f(file);
  std::string word;
  BigCard c;
  u32 parts = 0;
  while (f >> word) {
    if (word == "card") {
      u32 two = 0, main_shown = 0;
      if (f >> c.day >> c.ppv >> two >> main_shown >> c.opening >> c.turns)
        ++parts;
      c.two = two != 0, c.main_shown = main_shown != 0;
    } else if (word == "shown" || word == "other") {
      std::string hex;
      f >> hex;
      if (hex.size() != kHalf * 2 || hex.find_first_not_of("0123456789ABCDEF") != std::string::npos)
        return;
      Half &h = word == "shown" ? c.shown : c.other;
      for (u32 k = 0; k < kHalf; ++k)
        h[k] = u8(std::stoul(hex.substr(k * 2, 2), nullptr, 16));
      ++parts;
    } else if (word == "champions") {
      for (u16 &id : c.champions)
        f >> id;
      ++parts;
    }
  }
  if (parts == 4 && c.ppv >= 10 && c.ppv <= 22 && c.opening >= 1 && c.opening <= 8) {
    g_big = c;
    g_big_any = true;
  }
}
// today's card of two halves, none otherwise (g_big_lock held). A save loaded again may be from before the halves
// changed places: its card is compared with both.
BigCard *BigToday(u32 u) {
  LoadBig();
  if (!u || g_big.day == ~0u || bd::mem::load<u32>(u + kUniverseDay) != g_big.day || WeekPpv(u, g_big.day) != g_big.ppv)
    return nullptr;
  const auto common = [](const std::set<u32> &a, const std::set<u32> &b) {
    return std::count_if(a.begin(), a.end(), [&](u32 id) { return b.count(id) != 0; });
  };
  const std::set<u32> now = HalfPeople(ReadHalf(BigList(u, g_big.ppv)));
  const auto with_shown = common(now, HalfPeople(g_big.shown)), with_other = common(now, HalfPeople(g_big.other));
  if (!with_shown && !with_other)
    return nullptr;
  if (with_other > with_shown) {
    std::swap(g_big.shown, g_big.other);
    g_big.main_shown = !g_big.main_shown;
    BD_INFO("[univers] big PPV: the save has the {} half on its card", g_big.main_shown ? "main" : "opening");
    SaveBig();
  }
  return &g_big;
}
// a title that changed hands since the card was made (a briefcase cashed in): its match still to play gets the new
// champion in the old one's place, unless he is on that half already
void BigChampions(BigCard &c, Half &h) {
  std::set<u32> people = HalfPeople(h);
  for (u32 k = 0; k < 8; ++k) {
    const u32 at = k * 104, title = h[at + 1];
    if (h[at + 3] != 1 || title >= 23 || HalfRumble(h[at]))
      continue;
    for (u32 place = 0; place < 2; ++place) {
      const u32 was = c.champions[title * 2 + place], now = TitleHolder(title, place);
      if (was == now || was >= 512 || now >= 512 || people.count(now))
        continue;
      for (u32 p = 0; p < std::min<u32>(h[at + 2], 6); ++p)
        if (HalfU16(h, at + 16 + 12 * p) == was) {
          h[at + 16 + 12 * p] = u8(now >> 8), h[at + 17 + 12 * p] = u8(now);
          people.insert(now);
          BD_INFO("[univers] big PPV: title {} changed hands: {} defends it instead of {}", title, now, was);
        }
    }
  }
}
void BigSwap(u32 u, BigCard &c) {
  const u32 list = BigList(u, c.ppv);
  const Half now = ReadHalf(list);
  Half next = c.other;
  BigChampions(c, next);
  WriteHalf(list, next);
  c.other = now;
  c.shown = next;
  c.main_shown = !c.main_shown;
  SaveBig();
}
u32 BigWanted(u32 ppv) {  // the number of matches asked for a PPV (0: none)
  const u32 own = PpvMatches(ppv);
  return own ? own : g_matches[3].load();
}

// one match of the opening half
struct OpeningMatch {
  u32 type = 0;
  std::vector<u32> who, side;
  const char *what = "";
};
void WriteOpening(PPCContext &x, u8 *base, u32 e, const OpeningMatch &m, u32 header) {
  const u32 place = x.r1.u32 + 0x100;
  Call(x, base, __imp__sub_826D4888, e, m.type);
  bd::mem::store<u8>(e, u8(m.type));
  bd::mem::store<u8>(e + 1, 255);
  bd::mem::store<u8>(e + 2, u8(m.who.size()));
  bd::mem::store<u8>(e + 3, 1);
  bd::mem::store<u8>(e + 6, u8(header));
  bd::mem::store<u8>(e + 7, 0);
  Call(x, base, __imp__sub_826D4DD8, e, 0);
  Call(x, base, __imp__sub_826D4E00, e, 1);
  // (the places in the order of the type's definition, as the game's writer sub_826EAEB0)
  const u32 definition = Call(x, base, __imp__sub_82A30590, m.type);
  std::vector<bool> used(m.who.size());
  for (u32 p = 0; p < m.who.size(); ++p) {
    const u32 side = definition ? bd::mem::load<u8>(definition + 3 + 3 * p) : m.side[p];
    size_t k = 0;
    while (k < used.size() && (used[k] || m.side[k] != side))
      ++k;
    if (k == used.size())
      k = size_t(std::find(used.begin(), used.end(), false) - used.begin());
    used[k] = true;
    Call(x, base, __imp__sub_826D47F8, place);
    bd::mem::store<u16>(place, u16(m.who[k]));
    bd::mem::store<u8>(place + 2, 0);
    bd::mem::store<u8>(place + 3, u8(m.side[k]));
    bd::mem::store<u8>(place + 4, 0xFF);
    bd::mem::store<u8>(place + 5, 0);
    Call(x, base, __imp__sub_826D4A90, e, p, place);
  }
}

// The opening half, once the game's card of a PPV with more than 8 matches asked is written.
void MakeOpening(const PPCContext &in, u8 *base) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = UniverseBlock(x, base);
  if (!u || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), ppv = TodayShow(u);
  if (ppv < 10 || ppv > 22 || BigWanted(ppv) <= 8)
    return;
  {
    std::lock_guard<std::mutex> lock(g_big_lock);
    if (BigToday(u))  // (made already)
      return;
  }
  const u32 list = BigList(u, ppv);
  Half main = ReadHalf(list);
  const u32 count = HalfCount(main, 1);
  if (!count || HalfCount(main, 2) || BigWanted(ppv) <= count)
    return;
  const u32 wanted = std::min<u32>(BigWanted(ppv) - count, 8);

  std::set<u32> used = HalfPeople(main);
  for (const u32 id : Champions())
    used.insert(id);
  // the brands taking part, their free Superstars, the best placed first (their titles' rankings)
  const bool raw = PpvHas(u, ppv, 0), sd = PpvHas(u, ppv, 1);
  std::vector<u32> brands;
  if (raw || !sd)
    brands.push_back(0);
  if (sd || !raw)
    brands.push_back(1);
  for (u32 b = 2; b < 13; ++b)
    if ((OwnBrandsMask(u) >> b & 1) && PpvHas(u, ppv, b))
      brands.push_back(b);
  struct Pool {
    std::vector<u32> men, women;
    u32 matches = 0;
  };
  std::vector<Pool> pools(brands.size());
  for (size_t b = 0; b < brands.size(); ++b) {
    Pool &pool = pools[b];
    BrandMembers(x, base, u, brands[b], true, pool.men, pool.women);
    for (std::vector<u32> *ids : {&pool.men, &pool.women}) {
      std::erase_if(*ids, [&](u32 id) { return used.count(id) != 0; });
      std::map<u32, u32> points;
      for (const u32 id : *ids)
        for (const u32 sort : {0u, 1u, 3u})
          if (const u32 title = brands[b] < 2 ? Call(x, base, __imp__sub_826D26D8, brands[b], sort) & 0xFFFF : 23; title < 23)
            points[id] = std::max(points[id], Call(x, base, __imp__sub_826CE300, id, title) & 0xFFFF);
      std::stable_sort(ids->begin(), ids->end(), [&](u32 a, u32 c) { return points[a] > points[c]; });
    }
  }
  std::map<std::pair<u32, u32>, u32> met;  // one on one in the last four weeks: how many times
  std::set<u32> lately[2];                 // in a tag match / a match of three or four at a PPV of the last six weeks
  {
    std::ifstream f(StatsFile());
    std::string line;
    while (std::getline(f, line)) {
      u32 d = 0, show = 0, n = 0, type = 0, title = 0, won = 0, a = 0, sa = 0, b = 0, sb = 0;
      if (std::sscanf(line.c_str(), "match %u %u %u %u %u %u %u:%u %u:%u", &d, &show, &n, &type, &title, &won, &a, &sa, &b,
                      &sb) == 10 && d < day && d + 28 >= day && std::count(line.begin(), line.end(), ':') == 2)
        ++met[{std::min(a, b), std::max(a, b)}];
      if (std::sscanf(line.c_str(), "match %u %u %u %u", &d, &show, &n, &type) == 4 && show >= 10 && d < day && d + 42 >= day &&
          (type == 3 || type == 13 || type == 14)) {
        std::istringstream words(line);
        std::string word;
        while (words >> word)
          if (word.find(':') != std::string::npos)
            lately[type == 3 ? 0 : 1].insert(u32(std::strtoul(word.c_str(), nullptr, 10)));
      }
    }
  }
  const auto met_lately = [&](u32 a, u32 b) { return met.count({std::min(a, b), std::max(a, b)}) != 0; };
  const auto heel = [&](u32 id) {
    const u32 c = Call(x, base, __imp__sub_82A32DB0, id);
    return c && bd::mem::load<u8>(c + 29) != 0;
  };
  // (the brand with the fewest matches so far that has n of them free)
  const auto brand_with = [&](size_t n, bool women) -> Pool * {
    Pool *best = nullptr;
    for (Pool &p : pools)
      if ((women ? p.women : p.men).size() >= n && (!best || p.matches < best->matches))
        best = &p;
    return best;
  };
  const auto take = [&](const std::vector<u32> &who) {
    for (Pool &p : pools)
      for (std::vector<u32> *ids : {&p.men, &p.women})
        if (std::erase_if(*ids, [&](u32 id) { return std::find(who.begin(), who.end(), id) != who.end(); }))
          ++p.matches;
  };
  const auto singles = [&](bool women, OpeningMatch &m) {
    Pool *pool = brand_with(2, women);
    if (!pool)
      return false;
    const std::vector<u32> &ids = women ? pool->women : pool->men;
    const u32 a = ids[ChaosRand(std::min<u32>(u32(ids.size()), 2))];
    for (u32 pass = 0; pass < 4 && m.who.empty(); ++pass)  // (face against heel, not met lately, when possible)
      for (const u32 b : ids)
        if (b != a && ((pass & 1) || heel(b) != heel(a)) && ((pass & 2) || !met_lately(a, b))) {
          m.who = heel(a) && !heel(b) ? std::vector<u32>{b, a} : std::vector<u32>{a, b};
          break;
        }
    m.type = 0, m.side = {0, 1}, m.what = women ? "women" : "singles";
    return m.who.size() == 2;
  };
  const auto rivals = [&](OpeningMatch &m) {
    const u32 view = x.r1.u32 + 0x800;
    Call(x, base, __imp__sub_826CDC48, view);
    const u32 table = bd::mem::load<u32>(view + 12);
    u32 best = 1;
    for (const Pool &p : pools)
      for (size_t a = 0; a < p.men.size(); ++a)
        for (size_t b = a + 1; b < p.men.size(); ++b)
          if (const u32 level = std::max(RivalLevel(x, base, table, p.men[a], p.men[b]), RivalLevel(x, base, table, p.men[b], p.men[a]));
              level > best && met[{std::min(p.men[a], p.men[b]), std::max(p.men[a], p.men[b])}] < 2)  // (not a third time)
            best = level, m.who = {p.men[a], p.men[b]};
    Call(x, base, __imp__sub_826CE098, view);
    m.type = 0, m.side = {0, 1}, m.what = "rivals";
    return m.who.size() == 2;
  };
  const auto tag = [&](OpeningMatch &m) {
    std::vector<std::vector<u32>> teams;
    for (const Pool &p : pools)
      for (u32 n = 0; n < 70; ++n) {
        const u32 t = Call(x, base, __imp__sub_82A3CA40, (n + day / 7) % 70), members = t ? bd::mem::load<u16>(t) : 0;
        std::vector<u32> free;
        for (u32 k = 0; k < members && k < 5; ++k)
          if (const u32 id = bd::mem::load<u16>(t + 2 + 2 * k); std::find(p.men.begin(), p.men.end(), id) != p.men.end())
            free.push_back(id);
        if (free.size() >= 2 && std::none_of(teams.begin(), teams.end(), [&](const auto &o) {
              return o[0] == free[0] || o[0] == free[1] || o[1] == free[0] || o[1] == free[1];
            }))
          teams.push_back({free[0], free[1]});
      }
    // (teams not seen at the last PPVs first)
    std::stable_partition(teams.begin(), teams.end(),
                          [&](const auto &t) { return !lately[0].count(t[0]) && !lately[0].count(t[1]); });
    if (teams.size() >= 2) {
      m.who = {teams[0][0], teams[0][1], teams[1][0], teams[1][1]};
    } else if (Pool *pool = brand_with(6, false)) {  // (partners for a night, two others left for a singles match)
      m.who = {pool->men[0], pool->men[3], pool->men[1], pool->men[2]};
    } else {
      return false;
    }
    m.type = 3, m.side = {0, 0, 1, 1}, m.what = "tag";
    return true;
  };
  const auto several = [&](OpeningMatch &m) {
    const u32 n = wanted >= 5 && brand_with(4, false) && ChaosRand(2) ? 4 : 3;
    Pool *pool = brand_with(n, false);
    if (!pool)
      return false;
    std::vector<u32> men = pool->men;
    std::stable_partition(men.begin(), men.end(), [&](u32 id) { return !lately[1].count(id); });
    m.who.assign(men.begin(), men.begin() + n);
    m.type = n == 4 ? 14 : 13, m.what = n == 4 ? "fatal 4-way" : "triple threat";
    for (u32 k = 0; k < n; ++k)
      m.side.push_back(k);
    return true;
  };

  // one of each kind first (as many as asked), then one on ones
  std::vector<OpeningMatch> made;
  const u32 order[5] = {0, 1, 2, 3, 4};  // rivals, tag, women, one on one, three or four
  for (const u32 kind : order) {
    if (made.size() >= wanted)
      break;
    OpeningMatch m;
    if (kind == 0 ? rivals(m) : kind == 1 ? tag(m) : kind == 2 ? singles(true, m) : kind == 3 ? singles(false, m) : several(m)) {
      take(m.who);
      made.push_back(std::move(m));
    }
  }
  while (made.size() < wanted) {
    OpeningMatch m;
    if (!singles(false, m) && !singles(true, m))
      break;
    take(m.who);
    made.push_back(std::move(m));
  }
  if (made.empty()) {
    BD_INFO("[univers] big PPV: PPV {}: {} matches asked, nobody free for more than {}", ppv, BigWanted(ppv), count);
    return;
  }
  std::rotate(made.begin(), made.begin() + 1, made.end());  // (the rivals' last)

  static u32 s_made = 0;
  if (!s_made)
    s_made = REX_KERNEL_MEMORY()->SystemHeapAlloc(kHalf, 0x10);
  if (!s_made)
    return;
  for (u32 k = 0; k < 8; ++k)
    if (k < made.size())
      WriteOpening(x, base, s_made + k * 104, made[k], k + 1);
    else
      Call(x, base, __imp__sub_826D4888, s_made + k * 104, 119);
  Half opening = ReadHalf(s_made);
  u32 first = u32(made.size()), last = count;
  Half none;
  Call(x, base, __imp__sub_826D4888, s_made, 119);
  for (u32 k = 0; k < 8; ++k)
    std::memcpy(none.data() + k * 104, bd::mem::at<u8>(s_made), 104);

  const bool two = TwoNights(ppv) && day % 7 == 5;
  if (two) {
    // two nights of the same size: matches of the main half to the Saturday, the other major title as its main event
    std::vector<std::array<u8, 104>> rest, moved;
    for (u32 k = 0; k < 8; ++k)
      if (main[k * 104 + 3]) {
        rest.emplace_back();
        std::memcpy(rest.back().data(), main.data() + k * 104, 104);
      }
    const u32 target = std::min<u32>((first + u32(rest.size())) / 2, 8);
    const u32 major[2] = {Call(x, base, __imp__sub_826D26D8, 0, 0) & 0xFFFF, Call(x, base, __imp__sub_826D26D8, 1, 0) & 0xFFFF};
    std::array<u8, 104> head{};
    bool has_head = false;
    for (size_t k = 0; k + 1 < rest.size() && first < target && !has_head; ++k)
      if ((rest[k][4] & 1) && rest[k][1] < 23 && (rest[k][1] == major[0] || rest[k][1] == major[1])) {
        head = rest[k], has_head = true;
        rest.erase(rest.begin() + std::ptrdiff_t(k));
      }
    while (first + moved.size() + has_head < target && rest.size() > 2) {
      moved.push_back(rest.front());
      rest.erase(rest.begin());
    }
    if (has_head)
      moved.push_back(head);
    for (const auto &e : moved)
      std::memcpy(opening.data() + 104 * first++, e.data(), 104);
    main = none;
    for (size_t k = 0; k < rest.size(); ++k)
      std::memcpy(main.data() + k * 104, rest[k].data(), 104);
    last = u32(rest.size());
    for (u32 k = 0; k < last; ++k)  // (its matches' numbers: headers 1-8 MATCH #n, 9 MAIN EVENT)
      if (main[k * 104 + 6] >= 1 && main[k * 104 + 6] <= 9)
        main[k * 104 + 6] = u8(k + 1 == last ? 9 : k + 1);
  }
  for (u32 k = 0; k < first; ++k)
    if (opening[k * 104 + 6] >= 1 && opening[k * 104 + 6] <= 9)
      opening[k * 104 + 6] = u8(two && k + 1 == first ? 9 : k + 1);

  std::string what;
  for (const OpeningMatch &m : made) {
    what += fmt::format(" | {}", m.what);
    for (const u32 id : m.who)
      what += fmt::format(" {}", id);
  }
  std::lock_guard<std::mutex> lock(g_big_lock);
  g_big_loaded = true;
  g_big = {};
  g_big.day = day, g_big.ppv = ppv, g_big.two = two, g_big.opening = first;
  g_big.shown = opening, g_big.other = main;
  for (u32 t = 0; t < 23; ++t)
    for (u32 place = 0; place < 2; ++place)
      g_big.champions[t * 2 + place] = u16(TitleHolder(t, place));
  WriteHalf(list, opening);
  g_big_any = true;
  SaveBig();
  BD_INFO("[univers] big PPV: PPV {} day {}: {} matches asked, {} + {} ({}){}", ppv, day, BigWanted(ppv), first, last,
          two ? "Saturday + Sunday" : "the same evening", what);
}
}  // namespace

// (the game's booker writes a PPV's match: sub_826EAEB0's hook)
void BigCardWritten() { t_big_written = true; }
static u32 BigUniverse() {  // (the Universe block, as sub_82683A30)
  const u32 save = bd::mem::try_load<u32>(0x8317FA08);
  return save && bd::mem::try_load<u32>(kInUniverseFlag) == 1 ? save + 0x3F394 : 0;
}
// what the numbers of the half on the card start after: the opening half's matches while the main one is shown, on the
// same evening (MATCH #1 is then MATCH #7)
u32 BigCardOffset() {
  if (!g_big_any)
    return 0;
  std::lock_guard<std::mutex> lock(g_big_lock);
  const BigCard *c = BigToday(BigUniverse());
  return c && c->main_shown && !c->two ? c->opening : 0;
}
bool BigCardToday() {
  if (!g_big_any)
    return false;
  std::lock_guard<std::mutex> lock(g_big_lock);
  return BigToday(BigUniverse()) != nullptr;
}
bool BigCardOpening() {  // the half on the card is the opening one (its last match is not the PPV's main event)
  if (!g_big_any)
    return false;
  std::lock_guard<std::mutex> lock(g_big_lock);
  const BigCard *c = BigToday(BigUniverse());
  return c && !c->main_shown;
}
u32 BigNumberText(u32 id, u32 game) {  // "MATCH #n" (texts 27140-27147) with its number on the whole card
  const u32 from = id - 27140 + 1, offset = BigCardOffset();
  const char *t = game && offset ? bd::mem::try_at<const char>(game) : nullptr;
  if (!t)
    return game;
  std::string text(t, strnlen(t, 60));
  const size_t at = text.rfind(char('0' + from));
  if (at == std::string::npos)
    return game;
  text.replace(at, 1, std::to_string(from + offset));
  static u32 s_at = 0;
  if (!s_at)
    s_at = REX_KERNEL_MEMORY()->SystemHeapAlloc(8 * 64, 0x10);
  if (!s_at)
    return game;
  char *out = bd::mem::at<char>(s_at + (from - 1) * 64);
  if (std::strncmp(out, text.c_str(), 64) != 0) {
    std::memset(out, 0, 64);
    std::memcpy(out, text.data(), std::min<size_t>(text.size(), 63));
  }
  return s_at + (from - 1) * 64;
}
static void BigRedraw(const PPCContext &in, u8 *base, u32 card) {
  bd::mem::store<u32>(card + 552, 0);
  Call(in, base, __imp__sub_82555190, card);
  // (sub_82554740 leaves the panel's state at 7: sub_825572C8 then closes it, back to the menu's left list)
  bd::mem::store<u32>(card + 4164, 0);
}
// LEFT / RIGHT on MATCH CARDS (card = its panel): the other half
bool BigCardFlip(const PPCContext &in, u8 *base, u32 card) {
  if (!g_big_any)
    return false;
  {
    std::lock_guard<std::mutex> lock(g_big_lock);
    const u32 u = BigUniverse();
    BigCard *c = BigToday(u);
    if (!c)
      return false;
    BigSwap(u, *c);
    BD_INFO("[univers] big PPV: the {} half shown", c->main_shown ? "main" : "opening");
  }
  BigRedraw(in, base, card);
  Call(in, base, __imp__sub_82556138, card, 1);
  return true;
}
// B on MATCH CARDS: the opening half first again, while it has matches to play and none of the main one is played
void BigCardLeft(const PPCContext &in, u8 *base, u32 card) {
  if (!g_big_any)
    return;
  {
    std::lock_guard<std::mutex> lock(g_big_lock);
    const u32 u = BigUniverse();
    BigCard *c = BigToday(u);
    if (!c || !c->main_shown || !HalfCount(c->other, 1) || HalfCount(ReadHalf(BigList(u, c->ppv)), 2))
      return;
    BigSwap(u, *c);
    BD_INFO("[univers] big PPV: MATCH CARDS left, the opening half first");
  }
  BigRedraw(in, base, card);
}
extern "C" REX_FUNC(sub_825566A8) {
  if (g_big_redraw.exchange(false) && Enabled())
    BigRedraw(ctx, base, ctx.r3.u32);
  __imp__sub_825566A8(ctx, base);
}

extern "C" REX_FUNC(sub_826C8120) {
  t_job_mode = bd::mem::try_load<u32>(ctx.r3.u32 + 12);
  t_big_written = false;
  const PPCContext in = ctx;
  __imp__sub_826C8120(ctx, base);
  if (std::exchange(t_big_written, false) && Enabled())
    MakeOpening(in, base);
}
extern "C" REX_FUNC(sub_826CD4C0) {
  // (a card of two halves is whole: the empty entries of the shown one are not for the booker. Made again on the
  // player's change - mode 1 - only while no match of it was played: then all of it)
  if (g_big_any && Enabled()) {
    std::lock_guard<std::mutex> lock(g_big_lock);
    const u32 u = BigUniverse();
    if (BigCard *c = BigToday(u)) {
      const u32 list = BigList(u, c->ppv);
      if (t_job_mode != 1 || HalfCount(ReadHalf(list), 2) || HalfCount(c->other, 2)) {
        ctx.r3.u64 = 0;
        return;
      }
      BD_INFO("[univers] big PPV: the card is made again");
      PPCContext x = ctx;
      x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
      for (u32 k = 0; k < 8; ++k)
        Call(x, base, __imp__sub_826D4888, list + k * 104, 119);
      g_big = {};
      g_big_any = false;
      SaveBig();
    }
  }
  __imp__sub_826CD4C0(ctx, base);
}
extern "C" REX_FUNC(sub_826C4778) {  // (the opening half's news stay when the main one begins)
  __imp__sub_826C4778(ctx, base);
  if (ctx.r3.u32 != 1 || !g_big_any)
    return;
  std::lock_guard<std::mutex> lock(g_big_lock);
  if (const BigCard *c = BigToday(BigUniverse()); c && HalfCount(c->other, 2))
    ctx.r3.u64 = 0;
}
extern "C" REX_FUNC(sub_826E3160) {  // (those of the half already played were on the card)
  if (t_big_rest && t_big_rest->count(ctx.r3.u32)) {
    ctx.r3.u64 = 0;
    return;
  }
  __imp__sub_826E3160(ctx, base);
}
extern "C" REX_FUNC(sub_826D1078) {
  std::set<u32> rest;
  const u32 view = ctx.r3.u32, u = Enabled() && ctx.r4.u32 == 0 ? BigUniverse() : 0;
  if (u && u == bd::mem::load<u32>(view + 4)) {
    const u32 day = bd::mem::load<u32>(u + kUniverseDay);
    std::lock_guard<std::mutex> lock(g_big_lock);
    if (BigCard *c = g_big_any ? BigToday(u) : nullptr) {
      if (HalfCount(c->other, 1) && c->turns < 3) {
        ++c->turns;
        if (c->two && day % 7 == 5) {  // (the Sunday: the PPV airs there too, sub_826CCCD8's hook)
          c->day = day + 1;
          bd::mem::store<u32>(u + kUniverseDay, day + 1);
        }
        BigSwap(u, *c);
        g_big_redraw = true;
        BD_INFO("[univers] big PPV: PPV {} goes on with its {} half (day {}, {} matches to play)", c->ppv,
                c->main_shown ? "main" : "opening", bd::mem::load<u32>(u + kUniverseDay), HalfCount(c->shown, 1));
        return;
      }
      rest = HalfPeople(c->other);
    }
    // (a PPV on two nights whose card was one half only, or is over: its Sunday is empty)
    if (day % 7 == 5 && TwoNights(TodayShow(u)))
      t_skip_sunday = true;
  }
  t_big_rest = rest.empty() ? nullptr : &rest;
  __imp__sub_826D1078(ctx, base);
  t_big_rest = nullptr;
  t_skip_sunday = false;
}
