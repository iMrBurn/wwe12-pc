// The Universe's encyclopedia (2.0): its past shows, every title reign, the records, the Superstars' full history, two
// Superstars head to head, the Slammy Awards and the top stories, worked out from universe_stats.txt.
//
// No call to the game here: it gives the names, dates and titles (World) and draws the rows, 12 a page
// (wwe12_universe.cpp, RANKINGS > Y and a Superstar's STATISTICS). tools/dev/universe_history_test.cpp prints the same
// pages from a universe_stats.txt.
//
// A save loaded again leaves the lines of an abandoned future in the file: a match line of an earlier day drops what
// came later (Load).
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <istream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace wwe12::history {
using u32 = uint32_t;
constexpr u32 kNoOne = 512, kNoTitle = 23, kPageRows = 12, kYearDays = 336, kOpen = ~0u;

struct Row {
  std::string label, value;
  bool section = false;  // red
};
using Rows = std::vector<Row>;

// What a page shows with the game's own pictures (portraits, a belt, a show's logo): a page's banner, over its rows, or
// five on a page (the banner and four cards, as RANKINGS' champion and contenders).
struct Item {
  std::string label, name, detail, value;           // small line, big line, 2nd small line, on the right
  u32 a = kNoOne, b = kNoOne;                       // the portraits
  u32 title = kNoTitle, show = 255;                 // the belt, or the logo
  bool versus = false;                              // the banner: a on the left, b on the right
  std::string top;                                  // the page's first line, if not the section's
};
using Items = std::vector<Item>;
struct Head {  // the banner from this page of rows on
  size_t page = 0;
  Item item;
};
using Heads = std::vector<Head>;

struct Match {
  u32 day = 0, show = 0, n = 0, type = 0, title = 255, winner = 255;  // winner: the winning side, 255 a draw
  std::vector<std::pair<u32, u32>> who;                               // {id, side}; a Royal Rumble: its winner alone
  bool rumble() const { return who.size() == 1; }
  bool draw() const { return winner == 255 && !rumble(); }
  int side(u32 id) const {
    for (const auto &[i, s] : who)
      if (i == id)
        return int(s);
    return -1;
  }
  bool won(u32 id) const { return rumble() ? who[0].first == id : !draw() && side(id) == int(winner); }
  std::vector<u32> of_side(u32 s) const {
    std::vector<u32> ids;
    for (const auto &[i, x] : who)
      if (x == s)
        ids.push_back(i);
    return ids;
  }
  u32 sides() const {
    std::set<u32> s;
    for (const auto &p : who)
      s.insert(p.second);
    return u32(s.size());
  }
};
struct Event {
  enum Kind { kTitle, kDefense, kResult, kRumble, kWomenRumble, kMitb, kCashIn, kKing, kSlammy } kind;
  u32 day = 0, id = 0, a = 0, b = 0, c = 0;
};
struct Rank {
  u32 day = 0, title = 0;
  std::vector<u32> ids;  // from the first contender
};
struct Reign {
  u32 title = 0;
  std::array<u32, 2> who{kNoOne, kNoOne}, before{kNoOne, kNoOne};
  u32 from = 0, to = kOpen;
  bool since_start = false;  // held when the statistics began
  bool cash_in = false;
  u32 show = 255;            // where it was won, 255 not known
  std::set<u32> defenses;    // their days
  bool has(u32 id) const { return id < kNoOne && (who[0] == id || who[1] == id); }
};

inline bool Same(const std::array<u32, 2> &a, const std::array<u32, 2> &b) {  // the same holders, in any order
  return a == b || (a[0] == b[1] && a[1] == b[0]);
}

struct World {
  u32 now = 0;
  int lang = 0;
  std::function<std::string(u32)> name, title, show, type, date;  // (date: of a day, short)
  std::function<bool(u32)> woman;
  std::vector<u32> titles;                      // the Universe's, in its order
  std::set<u32> majors;
  std::map<u32, std::array<u32, 2>> champions;  // the game's own, now
};

enum Word {
  kDef,
  kDraw,
  kTitleWord,
  kNew,
  kNewChampion,
  kNothing,
  kSinceStart,
  kDayLetter,
  kDefShort,
  kW,
  kL,
  kWonBy,
  kLongestReigns,
  kDaysWord,
  kDaysShort,
  kMostDefensesReign,
  kMostDefenses,
  kBestStreaks,
  kWorstStreaks,
  kMostMainEvents,
  kMostPpvWins,
  kMostMatches,
  kMostMet,
  kMatchesWord,
  kWinsOf,
  kNeither,
  kOneOnOne,
  kTitleMatches,
  kPartners,
  kPartnersWon,
  kEveryMatch,
  kStreaks,
  kCurrentStreak,
  kBestStreak,
  kWorstStreak,
  kCareer,
  kMainEvents,
  kPpvWins,
  kTitlesHeld,
  kDefensesWord,
  kLongestReign,
  kRankings,
  kNowBest,
  kRankHistory,
  kOut,
  kHisReigns,
  kHisMatches,
  kHeadToHead,
  kSlammyYear,
  kSlammySoFar,
  kAwSuperstar,
  kAwDiva,
  kAwTagTeam,
  kAwRivalry,
  kAwBreakout,
  kAwMatch,
  kAwUpset,
  kAwStreak,
  kStoryChange,
  kStoryCashIn,
  kStoryLongest,
  kStoryVacant,
  kStoryLast,
  kStoryRumble,
  kStoryRumbleMore,
  kStoryMitb,
  kStoryMitbMore,
  kStoryCashLost,
  kStoryCashLostMore,
  kStoryKing,
  kStoryStreak,
  kStoryStreakMore,
  kStorySlammy,
  kPastTitle,
  kReignsTitle,
  kRecordsTitle,
  kStoriesTitle,
  kAskShows,
  kAllShows,
  kPpvsOnly,
  kFromWhen,
  kLatest,
  kAskFirst,
  kAskSecond,
  kAskAward,
  kAskYear,
  kNotYet,
  kPagesKey,
  kAskPage,
  kTourneys,
  kEncyclopedia,
  kCatShows,
  kCatTitles,
  kCatPeople,
  kProfileWord,
  kAskProfile,
  kTitleRecords,
  kShowStats,
  kOpenKey,
  kBackKey,
  kChooseKey,
  kWords
};
inline const char *T(const World &w, Word word) {
  static const char *const kTexts[kWords][5] = {
      {"DEF.", "D\xC3\x89" "F.", "BESIEGT", "VENCE A", "BATTE"},
      {"DRAW", "NUL", "UNENT.", "EMPATE", "PARI"},
      {"TITLE", "TITRE", "TITEL", "T\xC3\x8DTULO", "TITOLO"},
      {"NEW", "NOUV.", "NEU", "NUEVO", "NUOVO"},
      {"NEW CHAMPION", "CHANGEMENT DE CHAMPION", "NEUER CHAMPION", "NUEVO CAMPE\xC3\x93N", "NUOVO CAMPIONE"},
      {"NOTHING YET", "RIEN POUR L'INSTANT", "NOCH NICHTS", "NADA A\xC3\x9AN", "ANCORA NIENTE"},
      {"CHAMPION SINCE THE START", "CHAMPION DEPUIS LE D\xC3\x89" "BUT", "CHAMPION SEIT BEGINN", "CAMPE\xC3\x93N DESDE EL INICIO", "CAMPIONE DALL'INIZIO"},
      {"D", "J", "T", "D", "G"},
      {"DEF", "D\xC3\x89" "F", "VERT", "DEF", "DIF"},
      {"W", "V", "S", "V", "V"},
      {"L", "D", "N", "D", "S"},
      {"WINNER:  {0}", "VAINQUEUR :  {0}", "SIEGER:  {0}", "GANADOR:  {0}", "VINCITORE:  {0}"},
      {"LONGEST REIGNS", "PLUS LONGS R\xC3\x88GNES", "L\xC3\x84NGSTE REGENTSCHAFTEN", "REINADOS M\xC3\x81S LARGOS", "REGNI PI\xC3\x99 LUNGHI"},
      {"DAYS", "JOURS", "TAGE", "D\xC3\x8D" "AS", "GIORNI"},
      {"DAYS", "JOURS", "TAGE", "D\xC3\x8D" "AS", "GIORNI"},
      {"MOST DEFENSES IN ONE REIGN", "PLUS DE D\xC3\x89" "FENSES EN UN R\xC3\x88GNE", "MEISTE VERTEIDIGUNGEN (EINE REGENTSCHAFT)", "M\xC3\x81S DEFENSAS EN UN REINADO", "PI\xC3\x99 DIFESE IN UN REGNO"},
      {"MOST TITLE DEFENSES", "PLUS DE D\xC3\x89" "FENSES DE TITRE", "MEISTE TITELVERTEIDIGUNGEN", "M\xC3\x81S DEFENSAS DE T\xC3\x8DTULO", "PI\xC3\x99 DIFESE TITOLATE"},
      {"BEST WINNING STREAKS", "MEILLEURES S\xC3\x89RIES DE VICTOIRES", "BESTE SIEGESSERIEN", "MEJORES RACHAS DE VICTORIAS", "MIGLIORI SERIE DI VITTORIE"},
      {"WORST LOSING STREAKS", "PIRES S\xC3\x89RIES DE D\xC3\x89" "FAITES", "SCHLIMMSTE NIEDERLAGENSERIEN", "PEORES RACHAS DE DERROTAS", "PEGGIORI SERIE DI SCONFITTE"},
      {"MOST MAIN EVENTS", "PLUS DE MAIN EVENTS", "MEISTE MAIN EVENTS", "M\xC3\x81S MAIN EVENTS", "PI\xC3\x99 MAIN EVENT"},
      {"MOST PPV WINS", "PLUS DE VICTOIRES EN PPV", "MEISTE PPV-SIEGE", "M\xC3\x81S VICTORIAS EN PPV", "PI\xC3\x99 VITTORIE NEI PPV"},
      {"MOST MATCHES", "PLUS DE MATCHS", "MEISTE MATCHES", "M\xC3\x81S COMBATES", "PI\xC3\x99 INCONTRI"},
      {"MOST FREQUENT RIVALRIES", "LES PLUS GRANDS FACE-\xC3\x80-FACE", "H\xC3\x84UFIGSTE DUELLE", "RIVALIDADES M\xC3\x81S REPETIDAS", "RIVALIT\xC3\x80 PI\xC3\x99 FREQUENTI"},
      {"MATCHES", "MATCHS", "MATCHES", "COMBATES", "INCONTRI"},
      {"WINS:  {0}", "VICTOIRES :  {0}", "SIEGE:  {0}", "VICTORIAS:  {0}", "VITTORIE:  {0}"},
      {"DRAW, OR WON BY ANOTHER", "NUL, OU GAGN\xC3\x89 PAR UN AUTRE", "UNENTSCHIEDEN / ANDERER SIEGER", "EMPATE, O GAN\xC3\x93 OTRO", "PARI, O VINTO DA UN ALTRO"},
      {"ONE ON ONE", "EN UN CONTRE UN", "EINS GEGEN EINS", "UNO CONTRA UNO", "UNO CONTRO UNO"},
      {"TITLE MATCHES", "MATCHS DE TITRE", "TITELMATCHES", "COMBATES POR EL T\xC3\x8DTULO", "INCONTRI TITOLATI"},
      {"MATCHES AS PARTNERS", "MATCHS EN \xC3\x89QUIPE ENSEMBLE", "MATCHES ALS PARTNER", "COMBATES COMO COMPA\xC3\x91" "EROS", "INCONTRI IN COPPIA"},
      {"WON AS PARTNERS", "GAGN\xC3\x89S EN \xC3\x89QUIPE", "SIEGE ALS PARTNER", "GANADOS COMO COMPA\xC3\x91" "EROS", "VINTI IN COPPIA"},
      {"EVERY MATCH", "TOUS LEURS MATCHS", "ALLE MATCHES", "TODOS SUS COMBATES", "TUTTI GLI INCONTRI"},
      {"STREAKS", "S\xC3\x89RIES", "SERIEN", "RACHAS", "SERIE"},
      {"CURRENT STREAK", "S\xC3\x89RIE EN COURS", "AKTUELLE SERIE", "RACHA ACTUAL", "SERIE ATTUALE"},
      {"BEST WINNING STREAK", "MEILLEURE S\xC3\x89RIE DE VICTOIRES", "BESTE SIEGESSERIE", "MEJOR RACHA DE VICTORIAS", "MIGLIOR SERIE DI VITTORIE"},
      {"WORST LOSING STREAK", "PIRE S\xC3\x89RIE DE D\xC3\x89" "FAITES", "L\xC3\x84NGSTE NIEDERLAGENSERIE", "PEOR RACHA DE DERROTAS", "PEGGIOR SERIE DI SCONFITTE"},
      {"CAREER", "CARRI\xC3\x88RE", "KARRIERE", "CARRERA", "CARRIERA"},
      {"MAIN EVENTS", "MAIN EVENTS", "MAIN EVENTS", "MAIN EVENTS", "MAIN EVENT"},
      {"PPV WINS", "VICTOIRES EN PPV", "PPV-SIEGE", "VICTORIAS EN PPV", "VITTORIE NEI PPV"},
      {"DIFFERENT TITLES HELD", "TITRES DIFF\xC3\x89RENTS D\xC3\x89TENUS", "VERSCHIEDENE TITEL", "T\xC3\x8DTULOS DISTINTOS", "TITOLI DIVERSI"},
      {"TITLE DEFENSES", "D\xC3\x89" "FENSES DE TITRE", "TITELVERTEIDIGUNGEN", "DEFENSAS DE T\xC3\x8DTULO", "DIFESE TITOLATE"},
      {"LONGEST REIGN (DAYS)", "PLUS LONG R\xC3\x88GNE (JOURS)", "L\xC3\x84NGSTE REGENTSCHAFT (TAGE)", "REINADO M\xC3\x81S LARGO (D\xC3\x8D" "AS)", "REGNO PI\xC3\x99 LUNGO (GIORNI)"},
      {"PLACE IN THE RANKINGS", "PLACE DANS LES CLASSEMENTS", "PLATZ IN DEN RANGLISTEN", "PUESTO EN LOS RANKINGS", "POSTO NELLE CLASSIFICHE"},
      {"NOW-BEST", "ACT.-MAX", "JETZT-TOP", "HOY-MEJOR", "ORA-TOP"},
      {"RANKING HISTORY", "HISTORIQUE DES CLASSEMENTS", "RANGLISTEN-VERLAUF", "HISTORIAL DE RANKINGS", "STORICO CLASSIFICHE"},
      {"OUT", "SORTI", "RAUS", "FUERA", "FUORI"},
      {"TITLE REIGNS", "R\xC3\x88GNES", "REGENTSCHAFTEN", "REINADOS", "REGNI"},
      {"EVERY MATCH", "TOUS LES MATCHS", "ALLE MATCHES", "TODOS LOS COMBATES", "TUTTI GLI INCONTRI"},
      {"HEAD TO HEAD", "FACE \xC3\x80 FACE", "DIREKTER VERGLEICH", "CARA A CARA", "TESTA A TESTA"},
      {"SLAMMY AWARDS  -  YEAR {0}", "SLAMMY AWARDS  -  ANN\xC3\x89" "E {0}", "SLAMMY AWARDS  -  JAHR {0}", "SLAMMY AWARDS  -  A\xC3\x91O {0}", "SLAMMY AWARDS  -  ANNO {0}"},
      {"YEAR {0}  -  LEADERS SO FAR", "ANN\xC3\x89" "E {0}  -  EN T\xC3\x8ATE POUR L'INSTANT", "JAHR {0}  -  BISHER VORNE", "A\xC3\x91O {0}  -  L\xC3\x8D" "DERES POR AHORA", "ANNO {0}  -  IN TESTA FINORA"},
      {"SUPERSTAR OF THE YEAR", "SUPERSTAR DE L'ANN\xC3\x89" "E", "SUPERSTAR DES JAHRES", "SUPERSTAR DEL A\xC3\x91O", "SUPERSTAR DELL'ANNO"},
      {"DIVA OF THE YEAR", "DIVA DE L'ANN\xC3\x89" "E", "DIVA DES JAHRES", "DIVA DEL A\xC3\x91O", "DIVA DELL'ANNO"},
      {"TAG TEAM OF THE YEAR", "\xC3\x89QUIPE DE L'ANN\xC3\x89" "E", "TAG TEAM DES JAHRES", "EQUIPO DEL A\xC3\x91O", "TAG TEAM DELL'ANNO"},
      {"RIVALRY OF THE YEAR", "RIVALIT\xC3\x89 DE L'ANN\xC3\x89" "E", "RIVALIT\xC3\x84T DES JAHRES", "RIVALIDAD DEL A\xC3\x91O", "RIVALIT\xC3\x80 DELL'ANNO"},
      {"BREAKOUT STAR OF THE YEAR", "R\xC3\x89V\xC3\x89LATION DE L'ANN\xC3\x89" "E", "AUFSTEIGER DES JAHRES", "REVELACI\xC3\x93N DEL A\xC3\x91O", "RIVELAZIONE DELL'ANNO"},
      {"MATCH OF THE YEAR", "MATCH DE L'ANN\xC3\x89" "E", "MATCH DES JAHRES", "COMBATE DEL A\xC3\x91O", "INCONTRO DELL'ANNO"},
      {"UPSET OF THE YEAR", "SURPRISE DE L'ANN\xC3\x89" "E", "\xC3\x9C" "BERRASCHUNG DES JAHRES", "SORPRESA DEL A\xC3\x91O", "SORPRESA DELL'ANNO"},
      {"WINNING STREAK OF THE YEAR", "S\xC3\x89RIE DE VICTOIRES DE L'ANN\xC3\x89" "E", "SIEGESSERIE DES JAHRES", "RACHA DEL A\xC3\x91O", "SERIE DI VITTORIE DELL'ANNO"},
      {"TITLE CHANGE:  {0}", "CHANGEMENT DE TITRE :  {0}", "TITELWECHSEL:  {0}", "CAMBIO DE T\xC3\x8DTULO:  {0}", "CAMBIO DI TITOLO:  {0}"},
      {"CASH-IN:  {0}", "CASH-IN :  {0}", "CASH-IN:  {0}", "CASH-IN:  {0}", "CASH-IN:  {0}"},
      {"RECORD REIGN OVER:  {0}", "FIN D'UN R\xC3\x88GNE RECORD :  {0}", "REKORDREGENTSCHAFT ENDET:  {0}", "FIN DE UN REINADO R\xC3\x89" "CORD:  {0}", "FINE DI UN REGNO RECORD:  {0}"},
      {"VACATED:  {0}", "TITRE VACANT :  {0}", "TITEL VAKANT:  {0}", "T\xC3\x8DTULO VACANTE:  {0}", "TITOLO VACANTE:  {0}"},
      {"LAST CHAMPION:  {0}", "DERNIER CHAMPION :  {0}", "LETZTER CHAMPION:  {0}", "\xC3\x9ALTIMO CAMPE\xC3\x93N:  {0}", "ULTIMO CAMPIONE:  {0}"},
      {"ROYAL RUMBLE WINNER:  {0}", "ROYAL RUMBLE GAGN\xC3\x89 :  {0}", "ROYAL-RUMBLE-SIEG:  {0}", "GANA EL ROYAL RUMBLE:  {0}", "VINCE LA ROYAL RUMBLE:  {0}"},
      {"A TITLE MATCH AT WRESTLEMANIA", "UN MATCH DE TITRE \xC3\x80 WRESTLEMANIA", "EIN TITELMATCH BEI WRESTLEMANIA", "UN COMBATE POR EL T\xC3\x8DTULO EN WRESTLEMANIA", "UN INCONTRO TITOLATO A WRESTLEMANIA"},
      {"MONEY IN THE BANK:  {0}", "MONEY IN THE BANK :  {0}", "MONEY IN THE BANK:  {0}", "MONEY IN THE BANK:  {0}", "MONEY IN THE BANK:  {0}"},
      {"WINS THE BRIEFCASE", "REMPORTE LA MALLETTE", "GEWINNT DEN KOFFER", "GANA EL MALET\xC3\x8DN", "VINCE LA VALIGETTA"},
      {"CASH-IN FAILED:  {0}", "CASH-IN RAT\xC3\x89 :  {0}", "CASH-IN GESCHEITERT:  {0}", "CANJEO FALLIDO:  {0}", "CASH-IN FALLITO:  {0}"},
      {"THE BRIEFCASE IS GONE FOR NOTHING", "LA MALLETTE EST PERDUE POUR RIEN", "DER KOFFER IST UMSONST WEG", "EL MALET\xC3\x8DN NO SIRVI\xC3\x93 DE NADA", "LA VALIGETTA \xC3\x88 SPRECATA"},
      {"A NEW KING:  {0}", "UN NOUVEAU ROI :  {0}", "EIN NEUER K\xC3\x96NIG:  {0}", "UN NUEVO REY:  {0}", "UN NUOVO RE:  {0}"},
      {"STREAK OVER:  {0}", "FIN DE S\xC3\x89RIE :  {0}", "SERIE GERISSEN:  {0}", "FIN DE LA RACHA:  {0}", "FINE DELLA SERIE:  {0}"},
      {"{0} WINS IN A ROW, STOPPED BY {1}", "{0} VICTOIRES DE SUITE, STOPP\xC3\x89 PAR {1}", "{0} SIEGE IN FOLGE, GESTOPPT VON {1}", "{0} VICTORIAS SEGUIDAS, HASTA {1}", "{0} VITTORIE DI FILA, FERMATO DA {1}"},
      {"SUPERSTAR OF THE YEAR:  {0}", "SUPERSTAR DE L'ANN\xC3\x89" "E :  {0}", "SUPERSTAR DES JAHRES:  {0}", "SUPERSTAR DEL A\xC3\x91O:  {0}", "SUPERSTAR DELL'ANNO:  {0}"},
      {"PAST SHOWS", "ANCIENS SHOWS", "VERGANGENE SHOWS", "SHOWS PASADOS", "SHOW PASSATI"},
      {"TITLE HISTORY", "HISTORIQUE DES TITRES", "TITELHISTORIE", "HISTORIAL DE T\xC3\x8DTULOS", "STORIA DEI TITOLI"},
      {"TOP 10", "TOP 10", "TOP 10", "TOP 10", "TOP 10"},
      {"TOP STORIES", "LES GRANDES NEWS", "TOP-STORIES", "GRANDES NOTICIAS", "GRANDI NOTIZIE"},
      {"PAST SHOWS: WHICH ONES?", "ANCIENS SHOWS : LESQUELS ?", "WELCHE SHOWS?", "\xC2\xBFQU\xC3\x89 SHOWS?", "QUALI SHOW?"},
      {"ALL THE SHOWS", "TOUS LES SHOWS", "ALLE SHOWS", "TODOS LOS SHOWS", "TUTTI GLI SHOW"},
      {"PPVs ONLY", "SEULEMENT LES PPV", "NUR PPVs", "SOLO LOS PPV", "SOLO I PPV"},
      {"UP TO WHEN?", "JUSQU'\xC3\x80 QUAND ?", "BIS WANN?", "\xC2\xBFHASTA CU\xC3\x81NDO?", "FINO A QUANDO?"},
      {"THE LATEST", "LES PLUS R\xC3\x89" "CENTS", "DIE NEUESTEN", "LOS M\xC3\x81S RECIENTES", "I PI\xC3\x99 RECENTI"},
      {"HEAD TO HEAD: THE FIRST SUPERSTAR", "FACE \xC3\x80 FACE : LE PREMIER CATCHEUR", "DUELL: DER ERSTE SUPERSTAR", "CARA A CARA: LA PRIMERA SUPERSTAR", "TESTA A TESTA: LA PRIMA SUPERSTAR"},
      {"{0} AGAINST...", "{0} CONTRE...", "{0} GEGEN...", "{0} CONTRA...", "{0} CONTRO..."},
      {"SLAMMY AWARDS, YEAR {0}: CHOOSE A WINNER", "SLAMMY AWARDS, ANN\xC3\x89" "E {0} : CHOISIR UN GAGNANT", "SLAMMY AWARDS, JAHR {0}: SIEGER W\xC3\x84HLEN", "SLAMMY AWARDS, A\xC3\x91O {0}: ELEGIR GANADOR", "SLAMMY AWARDS, ANNO {0}: SCEGLI IL VINCITORE"},
      {"SLAMMY AWARDS: WHICH YEAR?", "SLAMMY AWARDS : QUELLE ANN\xC3\x89" "E ?", "SLAMMY AWARDS: WELCHES JAHR?", "SLAMMY AWARDS: \xC2\xBFQU\xC3\x89 A\xC3\x91O?", "SLAMMY AWARDS: QUALE ANNO?"},
      {"THE YEAR IS NOT OVER YET:\nTHE WINNERS ARE KNOWN AT ITS END.", "L'ANN\xC3\x89" "E N'EST PAS FINIE :\nLES GAGNANTS SERONT CONNUS \xC3\x80 LA FIN.", "DAS JAHR IST NOCH NICHT VORBEI:\nDIE SIEGER STEHEN AM ENDE FEST.", "EL A\xC3\x91O NO HA TERMINADO:\nLOS GANADORES SE SABR\xC3\x81N AL FINAL.", "L'ANNO NON \xC3\x88 FINITO:\nI VINCITORI SI SAPRANNO ALLA FINE."},
      {"PAGES", "PAGES", "SEITEN", "P\xC3\x81GINAS", "PAGINE"},
      {"WHICH PAGE?", "QUELLE PAGE ?", "WELCHE SEITE?", "\xC2\xBFQU\xC3\x89 P\xC3\x81GINA?", "QUALE PAGINA?"},
      {"TOURNAMENTS", "TOURNOIS", "TURNIERE", "TORNEOS", "TORNEI"},
      {"ENCYCLOPEDIA", "ENCYCLOP\xC3\x89" "DIE", "ENZYKLOP\xC3\x84" "DIE", "ENCICLOPEDIA", "ENCICLOPEDIA"},
      {"SHOWS", "SHOWS", "SHOWS", "SHOWS", "SHOW"},
      {"TITLES", "TITRES", "TITEL", "T\xC3\x8DTULOS", "TITOLI"},
      {"SUPERSTARS", "CATCHEURS", "SUPERSTARS", "SUPERSTARS", "SUPERSTAR"},
      {"SUPERSTAR PROFILE", "FICHE D'UN CATCHEUR", "SUPERSTAR-PROFIL", "PERFIL DE UNA SUPERSTAR", "SCHEDA DI UNA SUPERSTAR"},
      {"WHICH SUPERSTAR?", "QUEL CATCHEUR ?", "WELCHER SUPERSTAR?", "\xC2\xBFQU\xC3\x89 SUPERSTAR?", "QUALE SUPERSTAR?"},
      {"RECORDS BY TITLE", "RECORDS PAR TITRE", "REKORDE PRO TITEL", "R\xC3\x89" "CORDS POR T\xC3\x8DTULO", "RECORD PER TITOLO"},
      {"SHOW STATISTICS", "STATS DES SHOWS", "SHOW-STATISTIKEN", "ESTAD\xC3\x8DSTICAS DE SHOWS", "STATISTICHE SHOW"},
      {"OPEN", "OUVRIR", "\xC3\x96" "FFNEN", "ABRIR", "APRI"},
      {"BACK", "RETOUR", "ZUR\xC3\x9C" "CK", "VOLVER", "INDIETRO"},
      {"CHOOSE", "CHOISIR", "W\xC3\x84HLEN", "ELEGIR", "SCEGLI"},
  };
  return kTexts[word][w.lang >= 0 && w.lang < 5 ? w.lang : 0];
}
inline std::string Say(std::string text, const std::string &a, const std::string &b = {}) {
  for (const auto &[key, value] : {std::pair<const char *, const std::string &>{"{0}", a}, {"{1}", b}})
    if (const size_t at = text.find(key); at != std::string::npos)
      text.replace(at, 3, value);
  return text;
}
inline std::string Num(u32 v) { return std::to_string(v); }
// a year's number: 1, 2, 3... or the calendar years from the one the player chose for the Universe's start
inline u32 g_first_year = 0;
inline std::string YearNum(u32 year) { return Num(g_first_year ? g_first_year + year : year + 1); }

struct Timeline {
  std::vector<Match> matches;  // in the order they were
  std::vector<Event> events;
  std::vector<Rank> ranks;
  std::vector<Reign> reigns;  // by title, in time
  u32 rewinds = 0;

  void Load(std::istream &f, u32 now) {
    std::string line;
    u32 last = 0;
    const auto later = [](u32 d) { return [d](const auto &x) { return x.day > d; }; };
    while (std::getline(f, line)) {
      u32 v[6] = {};
      const char *s = line.c_str();
      if (line.rfind("match ", 0) == 0) {
        std::istringstream in(line.substr(6));
        Match m;
        if (!(in >> m.day >> m.show >> m.n >> m.type >> m.title >> m.winner) || m.day > now)
          continue;
        std::string pair;
        while (in >> pair) {
          u32 id = 0, side = 0;
          if (std::sscanf(pair.c_str(), "%u:%u", &id, &side) == 2 && id < kNoOne)
            m.who.push_back({id, side});
        }
        if (m.who.empty())
          continue;
        if (m.day < last) {
          ++rewinds;
          std::erase_if(matches, later(m.day));
          std::erase_if(events, later(m.day));
          std::erase_if(ranks, later(m.day));
        }
        last = m.day;
        std::erase_if(matches, [&](const Match &o) { return o.day == m.day && o.show == m.show && o.n == m.n; });
        matches.push_back(std::move(m));
      } else if (line.rfind("rank ", 0) == 0) {
        std::istringstream in(line.substr(5));
        Rank r;
        u32 id = 0;
        if (!(in >> r.title >> r.day) || r.day > now)
          continue;
        while (in >> id)
          r.ids.push_back(id);
        std::erase_if(ranks, [&](const Rank &o) { return o.title == r.title && o.day >= r.day; });
        ranks.push_back(std::move(r));
      } else {
        Event e{};
        if (std::sscanf(s, "title %u %u %u %u %u", v, v + 1, v + 2, v + 3, v + 4) == 5)
          e = {Event::kTitle, v[4], v[2], v[0], v[1], v[3]};  // the holder, a the title, b the place, c the one before
        else if (std::sscanf(s, "defense %u %u %u", v, v + 1, v + 2) == 3)
          e = {Event::kDefense, v[2], v[1], v[0]};
        else if (std::sscanf(s, "res %u %u %u", v, v + 1, v + 2) == 3)
          e = {Event::kResult, v[2], v[0], v[1]};
        else if (std::sscanf(s, "rumble %u %u %u", v, v + 1, v + 2) == 3 && v[1])
          e = {Event::kRumble, v[2], v[0]};
        else if (std::sscanf(s, "wrumble %u %u", v, v + 1) == 2)
          e = {Event::kWomenRumble, v[1], v[0]};
        else if (std::sscanf(s, "mitb %u %u", v, v + 1) == 2 || std::sscanf(s, "wmitb %u %u", v, v + 1) == 2)
          e = {Event::kMitb, v[1], v[0]};
        else if (std::sscanf(s, "cashin %u %u %u", v, v + 1, v + 2) == 3)
          e = {Event::kCashIn, v[2], v[0], v[1]};
        else if (std::sscanf(s, "kotr %u %u", v, v + 1) == 2)
          e = {Event::kKing, v[1], v[0]};
        else if (std::sscanf(s, "slammy %u %u %u %u %u", v, v + 1, v + 2, v + 3, v + 4) == 5)
          e = {Event::kSlammy, v[4], v[1], v[2], v[3], v[0]};  // the award, a and b the choice, c the year
        else
          continue;
        if (e.day > now)
          continue;
        if (e.kind != Event::kTitle && e.kind != Event::kResult && e.kind != Event::kSlammy &&
            std::any_of(events.begin(), events.end(), [&](const Event &o) {
              const auto kind = [](const Event &x) { return x.kind == Event::kWomenRumble ? Event::kRumble : x.kind; };
              return kind(o) == kind(e) && o.day == e.day && o.id == e.id && o.a == e.a;
            }))
          continue;
        events.push_back(e);
      }
    }
    std::stable_sort(matches.begin(), matches.end(),
                     [](const Match &a, const Match &b) { return a.day != b.day ? a.day < b.day : a.n < b.n; });
    std::stable_sort(events.begin(), events.end(), [](const Event &a, const Event &b) { return a.day < b.day; });
  }

  u32 first_day() const {
    u32 d = kOpen;
    if (!matches.empty())
      d = matches.front().day;
    if (!events.empty())
      d = std::min(d, events.front().day);
    return d == kOpen ? 0 : d;
  }
  bool main_event(const Match &m) const {
    const auto next = std::upper_bound(matches.begin(), matches.end(), m, [](const Match &a, const Match &b) {
      return a.day != b.day ? a.day < b.day : a.n < b.n;
    });
    return next == matches.end() || next->day != m.day;
  }
  u32 show_of(u32 day) const {
    for (const Match &m : matches)
      if (m.day == day)
        return m.show;
    return 255;
  }

  void MakeReigns(const World &w) {
    reigns.clear();
    std::set<u32> all(w.titles.begin(), w.titles.end());
    for (const Event &e : events)
      if (e.kind == Event::kTitle && e.a < kNoTitle)
        all.insert(e.a);
    for (const u32 title : all) {
      std::array<u32, 2> cur{kNoOne, kNoOne};
      bool seen[2] = {}, any = false;
      std::vector<const Event *> own;
      for (const Event &e : events)
        if (e.kind == Event::kTitle && e.a == title && e.b < 2) {
          own.push_back(&e);
          if (!seen[e.b])
            seen[e.b] = true, cur[e.b] = e.c < kNoOne ? e.c : u32(kNoOne);
        }
      const auto open = [&](u32 day, std::array<u32, 2> who, bool start) {
        std::array<u32, 2> before{kNoOne, kNoOne};
        if (any && reigns.back().title == title) {
          if (reigns.back().to == kOpen)
            reigns.back().to = day;
          before = reigns.back().who;
        }
        if (who[0] >= kNoOne && who[1] >= kNoOne)
          return;
        Reign r;
        r.title = title, r.who = who, r.before = before, r.from = day, r.since_start = start;
        reigns.push_back(r);
        any = true;
      };
      if (cur[0] < kNoOne || cur[1] < kNoOne)
        open(first_day(), cur, true);
      std::array<u32, 2> next = cur;
      bool set[2] = {};
      u32 day = kOpen;
      const auto commit = [&] {
        if (day != kOpen && !Same(next, cur))
          open(day, next, false);
        cur = next;
        set[0] = set[1] = false;
      };
      for (const Event *e : own) {
        if (day != kOpen && (e->day != day || set[e->b]))
          commit();
        day = e->day;
        set[e->b] = true;
        next[e->b] = e->id < kNoOne ? e->id : u32(kNoOne);
      }
      commit();
      // (the champion of the game is the right one: a title given outside our sight)
      if (const auto it = w.champions.find(title); it != w.champions.end() && !Same(it->second, cur))
        open(own.empty() ? first_day() : w.now, it->second, own.empty());
    }
    std::erase_if(reigns, [](const Reign &r) { return r.to == r.from && r.since_start; });
    for (Reign &r : reigns) {
      if (!r.since_start) {
        for (const Match &m : matches)
          if (m.day == r.from && m.title == r.title && (m.won(r.who[0]) || m.won(r.who[1])))
            r.show = m.show;
        for (const Event &e : events)
          if (e.kind == Event::kCashIn && e.day == r.from && e.a && r.has(e.id))
            r.cash_in = true;
        if (r.show == 255)
          r.show = show_of(r.from);
      }
      const auto in_it = [&](u32 d) { return d >= r.from && (d < r.to || r.to == kOpen) && (d != r.from || r.since_start); };
      for (const Event &e : events)
        if (e.kind == Event::kDefense && e.a == r.title && r.has(e.id) && in_it(e.day))
          r.defenses.insert(e.day);
      for (const Match &m : matches)
        if (m.title == r.title && in_it(m.day) && (m.won(r.who[0]) || m.won(r.who[1])))
          r.defenses.insert(m.day);
    }
  }
};

inline u32 Days(const Reign &r, u32 now) {
  const u32 to = r.to == kOpen ? now : r.to;
  return to > r.from ? to - r.from : 0;
}
inline std::string ShortTitle(const World &w, u32 title) {  // "WORLD HEAVYWEIGHT CHAMPIONSHIP" -> "WORLD HEAVYWEIGHT"
  std::string s = w.title(title);
  for (const char *cut : {" CHAMPIONSHIP", " Championship", " TITLE", " Title"})
    if (const size_t p = s.find(cut); p != std::string::npos && p > 0)
      s = s.substr(0, p);
  return s;
}
inline std::string Names(const World &w, const std::vector<u32> &ids, bool brief = false) {
  if (brief && ids.size() > 1)
    return w.name(ids[0]) + " +" + Num(u32(ids.size()) - 1);
  std::string s;
  for (const u32 id : ids)
    if (id < kNoOne)
      s += (s.empty() ? "" : " & ") + w.name(id);
  return s.empty() ? "--" : s;
}
inline std::string Names(const World &w, const std::array<u32, 2> &two) {
  return Names(w, std::vector<u32>(two.begin(), two.end()));
}
inline void PageEnd(Rows &t, u32 rows = kPageRows) {
  while (t.size() % rows)
    t.push_back({});
}
inline void Keep(Rows &t, u32 n) {  // n rows that stay on one page
  if (t.size() % kPageRows + n > kPageRows)
    PageEnd(t);
}
// "A DEF. B" (a draw: "A - B"), short enough for a row
inline std::string MatchLine(const World &w, const Match &m) {
  if (m.rumble())
    return Say(T(w, kWonBy), w.name(m.who[0].first));
  std::map<u32, std::vector<u32>> by_side;
  for (const auto &[id, side] : m.who)
    by_side[side].push_back(id);
  std::string label;
  for (const bool brief : {false, true}) {
    std::string winners, others;
    u32 n = 0;
    for (const auto &[side, ids] : by_side) {
      if (side == m.winner && !m.draw()) {
        winners = Names(w, ids, brief);
        continue;
      }
      ++n;
      if (brief && n > 2)
        continue;
      others += (others.empty() ? "" : m.draw() ? " - " : ", ") + Names(w, ids, brief);
    }
    if (brief && n > 2)
      others += " +" + Num(n - 2);
    label = m.draw() ? others : winners + "  " + T(w, kDef) + "  " + others;
    if (label.size() <= 44)
      break;
  }
  return label;
}
inline std::string ShowDate(const World &w, u32 show, u32 day) {
  return (show == 255 ? std::string() : w.show(show) + "  -  ") + w.date(day);
}

// ---- past shows: a page (or two) each, the newest first ---------------------------------------------------------------
struct ShowFilter {
  int show = -1;      // -1 every show, -2 the PPVs, else this one
  u32 up_to = kOpen;  // this day and before
};
inline bool Shown(const ShowFilter &f, u32 show, u32 day) {
  return day <= f.up_to && (f.show == -1 || (f.show == -2 ? show >= 10 && show <= 22 : int(show) == f.show));
}
inline std::vector<u32> Winners(const Match &m) {
  std::vector<u32> ids;
  for (const auto &p : m.who)
    if (m.won(p.first))
      ids.push_back(p.first);
  return ids;
}
inline void Put(Item &item, const std::vector<u32> &who) {
  item.a = who.empty() ? kNoOne : who[0];
  item.b = who.size() < 2 ? kNoOne : who[1];
}
inline Rows PastShows(const World &w, const Timeline &t, const ShowFilter &filter, Heads *heads = nullptr, u32 most = 40) {
  Rows rows;
  std::map<std::pair<u32, u32>, std::vector<const Match *>> cards;
  for (const Match &m : t.matches)
    if (Shown(filter, m.show, m.day))
      cards[{m.day, m.show}].push_back(&m);
  u32 shows = 0;
  for (auto c = cards.rbegin(); c != cards.rend() && shows < most; ++c, ++shows) {
    PageEnd(rows);
    if (heads) {  // (the show's logo, its main event's winner)
      const auto [day, show] = c->first;
      const Match *main = c->second.back();
      for (const Match *m : c->second)
        if (t.main_event(*m))
          main = m;
      Item item{w.date(day), show == 255 ? std::string("--") : w.show(show), MatchLine(w, *main)};
      item.show = show;
      Put(item, main->draw() ? std::vector<u32>{} : Winners(*main));
      heads->push_back({rows.size() / kPageRows, item});
    } else {
      rows.push_back({ShowDate(w, c->first.second, c->first.first), "", true});
    }
    for (const Match *m : c->second) {
      Row row{MatchLine(w, *m), m->draw() ? T(w, kDraw) : ""};
      std::string detail;
      if (m->rumble() || (m->type != 0 && m->type != 3))
        detail = m->rumble() ? "ROYAL RUMBLE" : w.type(m->type);
      if (m->title < kNoTitle) {
        const bool changed = std::any_of(t.reigns.begin(), t.reigns.end(), [&](const Reign &r) {
          return r.title == m->title && r.from == m->day && !r.since_start && (m->won(r.who[0]) || m->won(r.who[1]));
        });
        detail += (detail.empty() ? "" : "  -  ") + ShortTitle(w, m->title);
        row.value = changed ? T(w, kNew) : T(w, kTitleWord);
        if (changed)
          detail += std::string("  -  ") + T(w, kNewChampion);
        if (detail.size() > 54)  // (the right column says NEW)
          detail = ShortTitle(w, m->title) + (changed ? std::string("  -  ") + T(w, kNewChampion) : std::string());
      }
      Keep(rows, detail.empty() ? 1 : 2);
      rows.push_back(std::move(row));
      if (!detail.empty())
        rows.push_back({"      " + detail, ""});
    }
  }
  if (rows.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}

// ---- the championship database: a title's reigns, the newest first ------------------------------------------------------
inline Rows TitleReigns(const World &w, const Timeline &t, u32 title) {
  Rows rows;
  u32 n = 0;
  for (const Reign &r : t.reigns)
    n += r.title == title;
  for (auto r = t.reigns.rbegin(); r != t.reigns.rend(); ++r) {
    if (r->title != title)
      continue;
    rows.push_back({Num(n--) + ".  " + Names(w, r->who), Num(Days(*r, w.now)) + " " + T(w, kDayLetter)});
    std::string where = r->since_start ? std::string(T(w, kSinceStart)) : ShowDate(w, r->show, r->from);
    if (r->cash_in)
      where = std::string("CASH-IN, ") + where;
    rows.push_back({"      " + where, Num(u32(r->defenses.size())) + " " + T(w, kDefShort)});
  }
  return rows;
}

// ---- records ------------------------------------------------------------------------------------------------------------
struct Tally {
  u32 matches = 0, wins = 0, losses = 0, main_events = 0, ppv_wins = 0, title_matches = 0, streak = 0, best = 0,
      bad = 0, worst = 0, best_to = 0;
};
// results from the "res" lines before the first match kept, from the matches after it
inline std::map<u32, Tally> Tallies(const Timeline &t, u32 from = 0, u32 to = kOpen) {
  std::map<u32, Tally> all;
  const u32 first = t.matches.empty() ? kOpen : t.matches.front().day;
  const auto one = [&](u32 id, bool won, u32 day) {
    Tally &x = all[id];
    ++x.matches;
    (won ? x.wins : x.losses) += 1;
    x.streak = won ? x.streak + 1 : 0;
    x.bad = won ? 0 : x.bad + 1;
    if (x.streak > x.best)
      x.best = x.streak, x.best_to = day;
    x.worst = std::max(x.worst, x.bad);
  };
  for (const Event &e : t.events)
    if (e.kind == Event::kResult && e.day < first && e.day >= from && e.day <= to)
      one(e.id, e.a != 0, e.day);
  for (const Match &m : t.matches) {
    if (m.day < from || m.day > to || m.rumble())
      continue;
    const bool main = t.main_event(m);
    for (const auto &[id, side] : m.who) {
      if (m.draw())
        ++all[id].matches;
      else
        one(id, side == m.winner, m.day);
      all[id].main_events += main;
      all[id].title_matches += m.title < kNoTitle;
      all[id].ppv_wins += m.show >= 10 && m.show <= 22 && m.won(id);
    }
  }
  return all;
}
inline Rows Records(const World &w, const Timeline &t, Heads *heads = nullptr) {
  Rows rows;
  const auto page = [&](Word head, Word column) {
    if (heads && !heads->empty() && rows.size() == heads->back().page * kPageRows)  // (nothing on the page before)
      rows.push_back({T(w, kNothing), ""});
    PageEnd(rows);
    if (heads)
      heads->push_back({rows.size() / kPageRows,
                        {T(w, head) + (column == kWords ? std::string() : std::string("  -  ") + T(w, column)), "--"}});
    else
      rows.push_back({T(w, head), column == kWords ? "" : T(w, column), true});
  };
  const auto first = [&](const std::vector<u32> &who, u32 title, u32 value) {  // the record's holder, in the banner
    if (!heads)
      return;
    Item &item = heads->back().item;
    item.name = Names(w, who);
    item.value = Num(value);
    item.title = title;
    if (title < kNoTitle)
      item.detail = ShortTitle(w, title);
    Put(item, who);
  };
  const auto holders = [](const Reign &r) {
    std::vector<u32> who;
    for (const u32 id : r.who)
      if (id < kNoOne)
        who.push_back(id);
    return who;
  };
  std::vector<const Reign *> reigns;
  for (const Reign &r : t.reigns)
    reigns.push_back(&r);
  std::stable_sort(reigns.begin(), reigns.end(),
                   [&](const Reign *a, const Reign *b) { return Days(*a, w.now) > Days(*b, w.now); });
  page(kLongestReigns, kDaysWord);
  if (!reigns.empty() && Days(*reigns[0], w.now))
    first(holders(*reigns[0]), reigns[0]->title, Days(*reigns[0], w.now));
  for (size_t i = 0; i < reigns.size() && i < 10; ++i)
    if (Days(*reigns[i], w.now))
      rows.push_back({Num(u32(i) + 1) + ".  " + Names(w, reigns[i]->who) + "  (" + ShortTitle(w, reigns[i]->title) + ")",
                      Num(Days(*reigns[i], w.now))});
  std::stable_sort(reigns.begin(), reigns.end(),
                   [](const Reign *a, const Reign *b) { return a->defenses.size() > b->defenses.size(); });
  page(kMostDefensesReign, kWords);
  if (!reigns.empty() && !reigns[0]->defenses.empty())
    first(holders(*reigns[0]), reigns[0]->title, u32(reigns[0]->defenses.size()));
  for (size_t i = 0; i < reigns.size() && i < 10; ++i)
    if (!reigns[i]->defenses.empty())
      rows.push_back({Num(u32(i) + 1) + ".  " + Names(w, reigns[i]->who) + "  (" + ShortTitle(w, reigns[i]->title) + ")",
                      Num(u32(reigns[i]->defenses.size()))});
  std::map<u32, u32> defenses;
  for (const Reign &r : t.reigns)
    for (const u32 id : r.who)
      if (id < kNoOne)
        defenses[id] += u32(r.defenses.size());
  const std::map<u32, Tally> tallies = Tallies(t);
  const auto top = [&](Word head, const auto &value) {
    std::vector<std::pair<u32, u32>> list;
    for (const auto &[id, x] : tallies)
      if (const u32 v = value(id, x))
        list.push_back({id, v});
    std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    page(head, kWords);
    if (!list.empty())
      first({list[0].first}, kNoTitle, list[0].second);
    for (size_t i = 0; i < list.size() && i < 10; ++i)
      rows.push_back({Num(u32(i) + 1) + ".  " + w.name(list[i].first), Num(list[i].second)});
    if (list.empty())
      rows.push_back({T(w, kNothing), ""});
  };
  top(kMostDefenses, [&](u32 id, const Tally &) { return defenses.count(id) ? defenses[id] : 0u; });
  top(kBestStreaks, [](u32, const Tally &x) { return x.best; });
  top(kWorstStreaks, [](u32, const Tally &x) { return x.worst; });
  top(kMostMainEvents, [](u32, const Tally &x) { return x.main_events; });
  top(kMostPpvWins, [](u32, const Tally &x) { return x.ppv_wins; });
  top(kMostMatches, [](u32, const Tally &x) { return x.matches; });
  return rows;
}

// ---- head to head -------------------------------------------------------------------------------------------------------
struct Versus {
  u32 met = 0, won = 0, lost = 0, drawn = 0, last = 0;
};
inline std::map<u32, Versus> Opponents(const Timeline &t, u32 id) {
  std::map<u32, Versus> all;
  for (const Match &m : t.matches) {
    const int mine = m.side(id);
    if (mine < 0)
      continue;
    for (const auto &[other, side] : m.who)
      if (int(side) != mine) {
        Versus &v = all[other];
        ++v.met;
        (m.draw() ? v.drawn : m.won(id) ? v.won : v.lost) += 1;
        v.last = m.day;
      }
  }
  return all;
}
inline std::vector<std::pair<u32, Versus>> Sorted(const std::map<u32, Versus> &all) {
  std::vector<std::pair<u32, Versus>> list(all.begin(), all.end());
  std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
    return a.second.met != b.second.met ? a.second.met > b.second.met : a.second.last > b.second.last;
  });
  return list;
}
inline std::string Score(const Versus &v) {
  return Num(v.won) + "-" + Num(v.lost) + (v.drawn ? "-" + Num(v.drawn) : std::string());
}
using Pairs = std::vector<std::pair<std::pair<u32, u32>, Versus>>;
inline Pairs MostMet(const Timeline &t) {  // the pairs who met most
  std::map<std::pair<u32, u32>, Versus> pairs;
  for (const Match &m : t.matches)
    for (const auto &[a, sa] : m.who)
      for (const auto &[b, sb] : m.who)
        if (a < b && sa != sb) {
          Versus &v = pairs[{a, b}];
          ++v.met;
          (m.draw() || (!m.won(a) && !m.won(b)) ? v.drawn : m.won(a) ? v.won : v.lost) += 1;
          v.last = m.day;
        }
  Pairs list(pairs.begin(), pairs.end());
  std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
    return a.second.met != b.second.met ? a.second.met > b.second.met : a.second.last > b.second.last;
  });
  return list;
}
inline Items RivalryItems(const World &w, const Timeline &t) {
  Items items;
  const Pairs list = MostMet(t);
  for (size_t i = 0; i < list.size() && i < 20; ++i) {
    const auto &[pair, v] = list[i];
    Item item{"#" + Num(u32(i) + 1) + "  -  " + T(w, kMatchesWord) + ":  " + Num(v.met),
              w.name(pair.first) + "  VS  " + w.name(pair.second), Score(v), "", pair.first, pair.second};
    item.versus = true;
    item.top = T(w, kMostMet);
    items.push_back(item);
  }
  if (items.empty())
    items.push_back({T(w, kHeadToHead), T(w, kNothing)});
  return items;
}
inline Rows Rivalries(const World &w, const Timeline &t) {
  const Pairs list = MostMet(t);
  Rows rows{{T(w, kMostMet), T(w, kMatchesWord), true}};
  for (size_t i = 0; i < list.size() && i < 10; ++i)
    rows.push_back({Num(u32(i) + 1) + ".  " + w.name(list[i].first.first) + "  VS  " + w.name(list[i].first.second),
                    Num(list[i].second.met)});
  if (list.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}
inline Rows Duel(const World &w, const Timeline &t, u32 a, u32 b, Heads *heads = nullptr) {
  Versus all, single;
  u32 titles = 0, together = 0, together_won = 0;
  std::vector<const Match *> met;
  for (const Match &m : t.matches) {
    const int sa = m.side(a), sb = m.side(b);
    if (sa < 0 || sb < 0)
      continue;
    if (sa == sb) {
      ++together;
      together_won += m.won(a);
      continue;
    }
    met.push_back(&m);
    for (Versus *v : {&all, &single}) {
      if (v == &single && m.who.size() != 2)
        continue;
      ++v->met;
      (m.won(a) ? v->won : m.won(b) ? v->lost : v->drawn) += 1;
    }
    titles += m.title < kNoTitle;
  }
  Rows rows;
  if (heads) {
    Item item{T(w, kHeadToHead), w.name(a) + "  VS  " + w.name(b), Score(all), "", a, b};
    item.versus = true;
    heads->push_back({0, item});
  } else {
    rows.push_back({w.name(a) + "  VS  " + w.name(b), Score(all), true});
  }
  rows.push_back({T(w, kMatchesWord), Num(all.met)});
  rows.push_back({Say(T(w, kWinsOf), w.name(a)), Num(all.won)});
  rows.push_back({Say(T(w, kWinsOf), w.name(b)), Num(all.lost)});
  rows.push_back({T(w, kNeither), Num(all.drawn)});
  rows.push_back({T(w, kOneOnOne), Score(single)});
  rows.push_back({T(w, kTitleMatches), Num(titles)});
  rows.push_back({T(w, kPartners), Num(together)});
  if (together)
    rows.push_back({T(w, kPartnersWon), Num(together_won)});
  PageEnd(rows);
  rows.push_back({T(w, kEveryMatch), "", true});
  for (auto m = met.rbegin(); m != met.rend() && rows.size() < 20 * kPageRows; ++m) {
    const bool wa = (*m)->won(a), wb = (*m)->won(b);
    Keep(rows, 2);
    rows.push_back({wa || wb ? Say(T(w, kWonBy), w.name(wa ? a : b)) : T(w, kNeither),
                    (*m)->title < kNoTitle ? T(w, kTitleWord) : ""});
    rows.push_back({"      " + ShowDate(w, (*m)->show, (*m)->day), ""});
  }
  if (met.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}

// ---- a Superstar's pages (after his titles, Royal Rumble...) ------------------------------------------------------------
inline Item ProfileItem(const World &w, const Timeline &t, u32 id, const std::string &brand) {  // over all of them
  Item item{brand.empty() ? std::string(T(w, kProfileWord)) : brand, w.name(id)};
  item.a = id;
  for (const auto &[title, who] : w.champions)
    if ((who[0] == id || who[1] == id) && (item.title == kNoTitle || w.majors.count(title)))
      item.title = title;
  if (item.title < kNoTitle)
    item.label = w.title(item.title);
  const std::map<u32, Tally> tallies = Tallies(t);
  if (const auto it = tallies.find(id); it != tallies.end())
    item.detail = Num(it->second.wins) + " " + T(w, kW) + "  -  " + Num(it->second.losses) + " " + T(w, kL);
  return item;
}
inline Rows Profile(const World &w, const Timeline &t, u32 id) {
  Rows rows;
  const std::map<u32, Tally> tallies = Tallies(t);
  const auto it = tallies.find(id);
  const Tally x = it == tallies.end() ? Tally{} : it->second;
  std::set<u32> held;
  u32 defenses = 0, longest = 0;
  for (const Reign &r : t.reigns)
    if (r.has(id)) {
      held.insert(r.title);
      defenses += u32(r.defenses.size());
      longest = std::max(longest, Days(r, w.now));
    }
  rows.push_back({T(w, kStreaks), "", true});
  rows.push_back({T(w, kCurrentStreak), x.streak ? Num(x.streak) + " " + T(w, kW) : x.bad ? Num(x.bad) + " " + T(w, kL) : "--"});
  rows.push_back({T(w, kBestStreak), Num(x.best) + " " + T(w, kW)});
  rows.push_back({T(w, kWorstStreak), Num(x.worst) + " " + T(w, kL)});
  rows.push_back({T(w, kCareer), "", true});
  rows.push_back({T(w, kMainEvents), Num(x.main_events)});
  rows.push_back({T(w, kPpvWins), Num(x.ppv_wins)});
  rows.push_back({T(w, kTitleMatches), Num(x.title_matches)});
  rows.push_back({T(w, kTitlesHeld), Num(u32(held.size()))});
  rows.push_back({T(w, kDefensesWord), Num(defenses)});
  rows.push_back({T(w, kLongestReign), longest ? Num(longest) : "--"});

  // his place in the titles' rankings: now, the best, then each change
  std::map<u32, std::vector<std::pair<u32, u32>>> places;  // title -> {day, place (0: out)}
  for (const Rank &r : t.ranks) {
    const auto at = std::find(r.ids.begin(), r.ids.end(), id);
    const u32 place = at == r.ids.end() ? 0 : u32(at - r.ids.begin()) + 1;
    auto &list = places[r.title];
    if ((list.empty() && place) || (!list.empty() && list.back().second != place))
      list.push_back({r.day, place});
  }
  std::erase_if(places, [](const auto &p) { return p.second.empty(); });
  if (!places.empty()) {
    PageEnd(rows);
    rows.push_back({T(w, kRankings), T(w, kNowBest), true});
    for (const auto &[title, list] : places) {
      u32 best = 99;
      for (const auto &p : list)
        if (p.second)
          best = std::min(best, p.second);
      rows.push_back({ShortTitle(w, title), (list.back().second ? "#" + Num(list.back().second) : std::string("--")) + "  #" + Num(best)});
    }
    std::vector<std::array<u32, 3>> changes;  // day, title, place
    for (const auto &[title, list] : places)
      for (const auto &[day, place] : list)
        changes.push_back({day, title, place});
    std::stable_sort(changes.begin(), changes.end(), [](const auto &a, const auto &b) { return a[0] > b[0]; });
    PageEnd(rows);
    rows.push_back({T(w, kRankHistory), "", true});
    for (size_t i = 0; i < changes.size() && i < 35; ++i)
      rows.push_back({w.date(changes[i][0]) + "  -  " + ShortTitle(w, changes[i][1]),
                      changes[i][2] ? "#" + Num(changes[i][2]) : T(w, kOut)});
  }

  if (!held.empty()) {
    PageEnd(rows);
    rows.push_back({T(w, kHisReigns), T(w, kDaysWord), true});
    for (auto r = t.reigns.rbegin(); r != t.reigns.rend(); ++r) {
      if (!r->has(id))
        continue;
      Keep(rows, 2);
      const u32 partner = r->who[0] == id ? r->who[1] : r->who[0];
      rows.push_back({ShortTitle(w, r->title) + (partner < kNoOne ? "  (& " + w.name(partner) + ")" : std::string()),
                      Num(Days(*r, w.now))});
      rows.push_back({"      " + (r->since_start ? std::string(T(w, kSinceStart)) : ShowDate(w, r->show, r->from)),
                      Num(u32(r->defenses.size())) + " " + T(w, kDefShort)});
    }
  }

  PageEnd(rows);
  rows.push_back({T(w, kHisMatches), Num(u32(std::count_if(t.matches.begin(), t.matches.end(),
                                                              [&](const Match &m) { return m.side(id) >= 0; }))),
                  true});
  bool any = false;
  for (auto m = t.matches.rbegin(); m != t.matches.rend() && rows.size() < 40 * kPageRows; ++m) {
    const int mine = m->side(id);
    if (mine < 0)
      continue;
    any = true;
    std::vector<u32> others, partners;
    for (const auto &[other, side] : m->who)
      if (int(side) != mine)
        others.push_back(other);
      else if (other != id)
        partners.push_back(other);
    std::string label = m->rumble() ? "ROYAL RUMBLE" : "VS  " + Names(w, others);
    if (!partners.empty())
      label += "  (& " + Names(w, partners) + ")";
    if (label.size() > 44)
      label = "VS  " + Names(w, others, true) + (partners.empty() ? "" : "  (& " + Names(w, partners, true) + ")");
    std::string value = m->draw() ? T(w, kDraw) : m->won(id) ? T(w, kW) : T(w, kL);
    if (m->title < kNoTitle && !m->draw())
      value += std::string(" ") + T(w, kTitleWord);
    Keep(rows, 2);
    rows.push_back({label, value});
    rows.push_back({"      " + ShowDate(w, m->show, m->day), ""});
  }
  if (!any)
    rows.push_back({T(w, kNothing), ""});

  PageEnd(rows);
  rows.push_back({T(w, kHeadToHead), std::string(T(w, kW)) + "-" + T(w, kL), true});
  const auto met = Sorted(Opponents(t, id));
  for (size_t i = 0; i < met.size() && i < 59; ++i)
    rows.push_back({w.name(met[i].first), Score(met[i].second)});
  if (met.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}

// ---- the Slammy Awards: a year's best, chosen here (or by the player: "slammy" lines) -------------------------------------
enum Award { kSuperstar, kDiva, kTagTeam, kRivalry, kBreakout, kBestMatch, kUpset, kStreakAward, kAwards };
struct Pick {
  u32 a = kNoOne, b = kNoOne;       // the Superstars; a match's: its day and its number
  double points = 0;
  const Match *match = nullptr;
  bool there() const { return a != kNoOne; }
};
struct Slammys {
  const World &w;
  const Timeline &t;
  u32 year, first, last;
  std::map<u32, double> points;
  std::map<u32, Tally> tallies;

  Slammys(const World &world, const Timeline &timeline, u32 y)
      : w(world), t(timeline), year(y), first(y * kYearDays), last(std::min(world.now, y * kYearDays + kYearDays - 1)) {
    points = Points(first, last);
    tallies = Tallies(t, first, last);
  }
  std::map<u32, double> Points(u32 from, u32 to) const {
    std::map<u32, double> p;
    for (const Match &m : t.matches) {
      if (m.day < from || m.day > to)
        continue;
      const bool ppv = m.show >= 10 && m.show <= 22, main = t.main_event(m);
      for (const auto &[id, side] : m.who)
        p[id] += m.won(id) ? 1.0 + (ppv ? 2 : 0) + (m.title < kNoTitle ? 2 : 0) + (main ? 1 : 0) + (m.rumble() ? 12 : 0) +
                                 (m.show == 12 && main ? 8 : 0)
                           : m.draw() ? 0 : -0.5;
    }
    for (const Reign &r : t.reigns) {
      const u32 a = std::max(r.from, from), b = std::min(r.to == kOpen ? w.now : r.to, to + 1);
      if (b < a || a > to)
        continue;
      const bool major = w.majors.count(r.title) != 0;
      for (const u32 id : r.who)
        if (id < kNoOne)
          p[id] += (b - a) / 7 * (major ? 1.0 : 0.4) + (!r.since_start && r.from >= from ? (major ? 12 : 5) : 0);
    }
    for (const Event &e : t.events)
      if (e.day >= from && e.day <= to)
        p[e.id] += e.kind == Event::kKing ? 8 : e.kind == Event::kMitb ? 6 : 0;
    return p;
  }
  double of(u32 id) const {
    const auto it = points.find(id);
    return it == points.end() ? 0 : it->second;
  }
  std::vector<Pick> Nominees(Award award) const {
    std::vector<Pick> list;
    const auto sorted = [&](size_t most = 5) {
      std::stable_sort(list.begin(), list.end(), [](const Pick &a, const Pick &b) { return a.points > b.points; });
      if (list.size() > most)
        list.resize(most);
      return list;
    };
    if (award == kSuperstar || award == kDiva) {
      for (const auto &[id, v] : points)
        if (v > 0 && w.woman(id) == (award == kDiva))
          list.push_back({id, kNoOne, v});
      return sorted();
    }
    if (award == kStreakAward) {
      for (const auto &[id, x] : tallies)
        if (x.best > 1)
          list.push_back({id, kNoOne, double(x.best)});
      return sorted();
    }
    if (award == kBreakout) {  // the biggest step up from the year before; the first year: a first title
      const std::vector<Pick> star = Nominees(kSuperstar);
      const std::map<u32, double> before = year ? Points(first - kYearDays, first - 1) : std::map<u32, double>{};
      for (const auto &[id, v] : points) {
        if (v <= 0 || (!star.empty() && star[0].a == id))
          continue;
        const auto old = before.find(id);
        const double was = old == before.end() ? 0 : old->second;
        bool champion_before = false, champion_now = false;
        for (const Reign &r : t.reigns)
          if (r.has(id))
            (r.since_start || r.from < first ? champion_before : champion_now) |= r.from <= last;
        const double step = v - was + (champion_now && !champion_before ? 20 : 0) - (champion_before ? 20 : 0);
        if (step > 0)
          list.push_back({id, kNoOne, step});
      }
      return sorted();
    }
    if (award == kTagTeam || award == kRivalry) {
      std::map<std::pair<u32, u32>, double> pairs;
      std::map<std::pair<u32, u32>, u32> times;
      for (const Match &m : t.matches) {
        if (m.day < first || m.day > last || m.rumble())
          continue;
        const bool ppv = m.show >= 10 && m.show <= 22;
        for (const auto &[a, sa] : m.who)
          for (const auto &[b, sb] : m.who) {
            if (a >= b)
              continue;
            if (award == kTagTeam && sa == sb && m.of_side(sa).size() == 2) {
              ++times[{a, b}];
              pairs[{a, b}] += m.won(a) ? 3 + (ppv ? 1 : 0) + (m.title < kNoTitle ? 2 : 0) : -1;
            } else if (award == kRivalry && sa != sb) {
              ++times[{a, b}];
              pairs[{a, b}] += (m.who.size() == 2 ? 3 : 1) + (ppv ? 2 : 0) + (m.title < kNoTitle ? 2 : 0);
            }
          }
      }
      if (award == kTagTeam)
        for (const Reign &r : t.reigns)
          if (r.who[0] < kNoOne && r.who[1] < kNoOne && r.from <= last && (r.to == kOpen || r.to >= first)) {
            const auto key = std::minmax(r.who[0], r.who[1]);
            pairs[{key.first, key.second}] += 4 + (std::min(r.to == kOpen ? w.now : r.to, last) - std::max(r.from, first)) / 14;
            times[{key.first, key.second}] += 2;
          }
      for (const auto &[pair, v] : pairs)
        if (v > 0 && times[pair] >= 2)
          list.push_back({pair.first, pair.second, v});
      return sorted();
    }
    // the matches: the stakes and who was in them; the biggest upset: a winner far below the loser
    for (const Match &m : t.matches) {
      if (m.day < first || m.day > last || m.rumble() || m.draw())
        continue;
      const bool ppv = m.show >= 10 && m.show <= 22;
      double v = 0;
      if (award == kBestMatch) {
        v = (m.show == 12 ? 6 : ppv ? 4 : 0) + (t.main_event(m) ? 4 : 0);
        if (m.title < kNoTitle) {
          v += w.majors.count(m.title) ? 6 : 2;
          for (const Reign &r : t.reigns)
            if (r.title == m.title && r.from == m.day && !r.since_start)
              v += 4;
        }
        double people = 0;
        for (const auto &p : m.who)
          people += std::max(0.0, of(p.first));
        v += people / double(m.who.size()) / 10;
      } else {
        if (m.who.size() != 2)
          continue;
        const u32 a = m.won(m.who[0].first) ? m.who[0].first : m.who[1].first;
        const u32 b = a == m.who[0].first ? m.who[1].first : m.who[0].first;
        v = of(b) - of(a) + (ppv ? 5 : 0) + (m.title < kNoTitle ? 5 : 0);
        if (of(b) <= of(a))
          continue;
      }
      if (v > 0)
        list.push_back({m.day, m.n, v, &m});
    }
    return sorted();
  }
  Pick Winner(Award award) const {
    const std::vector<Pick> list = Nominees(award);
    Pick won = list.empty() ? Pick{} : list[0];
    for (const Event &e : t.events)  // (the player's choice: the last one)
      if (e.kind == Event::kSlammy && e.c == year && e.id == u32(award))
        for (const Pick &p : list)
          if (p.a == e.a && p.b == e.b)
            won = p;
    return won;
  }
  std::string Text(Award award, const Pick &p) const {
    if (!p.there())
      return "--";
    if (p.match)
      return MatchLine(w, *p.match);
    if (award == kRivalry)
      return w.name(p.a) + "  VS  " + w.name(p.b);
    return p.b < kNoOne ? w.name(p.a) + " & " + w.name(p.b) : w.name(p.a);
  }
  bool any() const {
    return std::any_of(t.matches.begin(), t.matches.end(), [&](const Match &m) { return m.day >= first && m.day <= last; });
  }
};
inline Word AwardWord(Award award) {
  static const Word kNames[kAwards] = {kAwSuperstar, kAwDiva, kAwTagTeam, kAwRivalry, kAwBreakout, kAwMatch, kAwUpset, kAwStreak};
  return kNames[award];
}
inline Items SlammyItems(const World &w, const Timeline &t) {  // 8 a year: two pages of five
  Items items;
  for (u32 y = w.now / kYearDays + 1; y-- > 0;) {
    const Slammys s(w, t, y);
    if (!s.any())
      continue;
    const std::string year = Say(T(w, y < w.now / kYearDays ? kSlammyYear : kSlammySoFar), YearNum(y));
    for (u32 k = 0; k < 10; ++k) {
      Item item;
      if (k < kAwards) {
        const Award award = Award(k);
        const Pick p = s.Winner(award);
        item = {T(w, AwardWord(award)), s.Text(award, p)};
        if (p.match) {
          item.detail = ShowDate(w, p.match->show, p.match->day);
          const std::vector<u32> won = Winners(*p.match);
          item.a = won.empty() ? kNoOne : won[0];
          for (const auto &m : p.match->who)
            if (!p.match->won(m.first) && item.b == kNoOne)
              item.b = m.first;
          item.versus = item.a < kNoOne && item.b < kNoOne;
        } else if (p.there()) {
          item.a = p.a, item.b = p.b;
          item.versus = award == kRivalry;
          if (const auto it = s.tallies.find(p.a); it != s.tallies.end() && p.b == kNoOne)  // his year
            item.detail = Num(it->second.wins) + " " + T(w, kW) + "  -  " + Num(it->second.losses) + " " + T(w, kL);
        }
        if (award == kStreakAward && p.there())
          item.value = Num(u32(p.points));
      }
      item.top = year;
      items.push_back(item);
    }
  }
  if (items.empty())
    items.push_back({"SLAMMY AWARDS", T(w, kNothing)});
  return items;
}
inline Rows SlammyPages(const World &w, const Timeline &t) {  // two pages a year, the latest first
  Rows rows;
  for (u32 y = w.now / kYearDays + 1; y-- > 0;) {
    const Slammys s(w, t, y);
    if (!s.any())
      continue;
    const bool over = y < w.now / kYearDays;
    for (u32 k = 0; k < kAwards; ++k) {
      const Award award = Award(k);
      if (k == 0 || k == 5) {
        PageEnd(rows);
        rows.push_back({Say(T(w, over ? kSlammyYear : kSlammySoFar), YearNum(y)), "", true});
      }
      const Pick p = s.Winner(award);
      rows.push_back({T(w, AwardWord(award)), "", true});
      rows.push_back({s.Text(award, p), award == kStreakAward && p.there() ? Num(u32(p.points)) : ""});
      if (p.match)
        rows.push_back({"      " + ShowDate(w, p.match->show, p.match->day), ""});
    }
  }
  if (rows.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}

// ---- the top stories ------------------------------------------------------------------------------------------------------
struct Story {
  u32 day;
  std::string head, detail;
  std::array<u32, 2> who{kNoOne, kNoOne};
  u32 title = kNoTitle;
};
inline std::vector<Story> AllStories(const World &w, const Timeline &t) {  // the latest first
  std::vector<Story> all;
  std::map<u32, u32> longest;  // title -> its longest reign so far
  for (const Reign &r : t.reigns) {
    const std::string title = ShortTitle(w, r.title);
    if (!r.since_start) {
      std::string detail = title;
      if (r.before[0] < kNoOne || r.before[1] < kNoOne) {
        const Reign *old = nullptr;
        for (const Reign &o : t.reigns)
          if (o.title == r.title && o.to == r.from && o.who == r.before)
            old = &o;
        detail += std::string("  -  ") + T(w, kDef) + "  " + Names(w, r.before);
        if (detail.size() > 54)  // (a tag team: its first name)
          detail = title + "  -  " + T(w, kDef) + "  " + Names(w, {r.before[0], r.before[1]}, true);
        if (old && detail.size() < 44)
          detail += "  (" + Num(Days(*old, w.now)) + " " + T(w, kDaysShort) + ")";
      }
      all.push_back({r.from, Say(T(w, r.cash_in ? kStoryCashIn : kStoryChange), Names(w, r.who)), detail, r.who, r.title});
    }
    if (r.to != kOpen) {
      const u32 days = Days(r, w.now);
      if (days >= 70 && longest.count(r.title) && days > longest[r.title])
        all.push_back({r.to, Say(T(w, kStoryLongest), Names(w, r.who)), title + "  -  " + Num(days) + " " + T(w, kDaysShort),
                       r.who, r.title});
      longest[r.title] = std::max(longest[r.title], days);
      const bool followed = std::any_of(t.reigns.begin(), t.reigns.end(),
                                        [&](const Reign &o) { return o.title == r.title && o.from == r.to && &o != &r; });
      if (!followed)
        all.push_back({r.to, Say(T(w, kStoryVacant), title), Say(T(w, kStoryLast), Names(w, r.who)), r.who, r.title});
    }
  }
  for (const Event &e : t.events) {
    if (e.kind == Event::kRumble || e.kind == Event::kWomenRumble)
      all.push_back({e.day, Say(T(w, kStoryRumble), w.name(e.id)), T(w, kStoryRumbleMore), {e.id, kNoOne}});
    else if (e.kind == Event::kMitb)
      all.push_back({e.day, Say(T(w, kStoryMitb), w.name(e.id)), T(w, kStoryMitbMore), {e.id, kNoOne}});
    else if (e.kind == Event::kCashIn && !e.a)
      all.push_back({e.day, Say(T(w, kStoryCashLost), w.name(e.id)), T(w, kStoryCashLostMore), {e.id, kNoOne}});
    else if (e.kind == Event::kKing)
      all.push_back({e.day, Say(T(w, kStoryKing), w.name(e.id)), "KING OF THE RING", {e.id, kNoOne}});
  }
  std::map<u32, u32> streak;
  for (const Match &m : t.matches) {
    if (m.rumble() || m.draw())
      continue;
    for (const auto &[id, side] : m.who) {
      if (side == m.winner) {
        ++streak[id];
        continue;
      }
      if (streak[id] >= 8)
        all.push_back({m.day, Say(T(w, kStoryStreak), w.name(id)),
                       Say(T(w, kStoryStreakMore), Num(streak[id]), Names(w, m.of_side(m.winner), true)), {id, kNoOne}});
      streak[id] = 0;
    }
  }
  for (u32 y = 0; y < w.now / kYearDays; ++y) {
    const Slammys s(w, t, y);
    if (const Pick p = s.Winner(kSuperstar); s.any() && p.there())
      all.push_back({y * kYearDays + kYearDays - 1, Say(T(w, kStorySlammy), w.name(p.a)), Say(T(w, kSlammyYear), YearNum(y)),
                     {p.a, kNoOne}});
  }
  std::stable_sort(all.begin(), all.end(), [](const Story &a, const Story &b) { return a.day > b.day; });
  return all;
}
inline Items StoryItems(const World &w, const Timeline &t, u32 most = 60) {
  Items items;
  for (const Story &s : AllStories(w, t)) {
    if (items.size() >= most)
      break;
    const u32 show = t.show_of(s.day);
    Item item{ShowDate(w, show, s.day), s.head, s.detail, "", s.who[0], s.who[1], s.title, show};
    if (const size_t at = s.head.find(":  "); at != std::string::npos) {  // "TITLE CHANGE  -  MAY WEEK 3", then who
      std::string what = s.head.substr(0, at);
      while (!what.empty() && what.back() == ' ')
        what.pop_back();
      item.label = what + "  -  " + w.date(s.day);
      item.name = s.head.substr(at + 3);
    }
    if (s.title < kNoTitle)  // (its belt is there)
      if (const std::string title = ShortTitle(w, s.title) + "  -  "; item.detail.size() > 34 && item.detail.rfind(title, 0) == 0)
        item.detail.erase(0, title.size());
    items.push_back(item);
  }
  if (items.empty())
    items.push_back({T(w, kStoriesTitle), T(w, kNothing)});
  return items;
}
inline Rows Stories(const World &w, const Timeline &t, u32 most = 60) {
  const std::vector<Story> all = AllStories(w, t);
  Rows rows;
  u32 day = kOpen;
  for (size_t i = 0; i < all.size() && i < most; ++i) {
    const bool head = all[i].day != day;
    if (rows.size() % kPageRows + (head ? 3 : 2) > kPageRows)
      PageEnd(rows);
    if (head)
      rows.push_back({ShowDate(w, t.show_of(all[i].day), all[i].day), "", true});
    day = all[i].day;
    rows.push_back({all[i].head, ""});
    rows.push_back({"      " + all[i].detail, ""});
  }
  if (rows.empty())
    rows.push_back({T(w, kNothing), ""});
  return rows;
}
}  // namespace wwe12::history
