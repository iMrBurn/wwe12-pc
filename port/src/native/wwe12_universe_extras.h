// "More ways to play" (2.0, the user's list of 2026-12-25): what is at stake in a match, open challenges, three Universes
// to switch between, the year a Universe starts in, and injuries of overworked Superstars. Included once, at the end of
// wwe12_universe.cpp (it uses its functions). docs/univers.md, "Plus de façons de jouer".
//
// What the game gives:
// - brand 6 of a Superstar's record (+27) is FREE AGENT: where EDIT BRAND puts someone released (sub_8258B248 ->
//   sub_826D3DC0(id, 6)). He is on no show any more, and EDIT BRAND can bring him back.
// - sub_826CEC60(-, id, brand): the draft's own change of brand.
// - an injury: the Universe record's +92 bit 31 and +96 the day it began (sub_826CEA88(view, id, 1), which also takes
//   his #1 contender places away). The game brings him back by itself when today - that day reaches 168
//   (sub_826C3388, unsigned), with its own news: an injury of n weeks is one that began 168 - 7 n days ago.
//
// Lines of universe_stats.txt:
//   "stake <day> <kind> <id>..."          what is at stake in today's match between these (kind 0: nothing any more)
//   "lastchance <title> <loser> <champion> <day>", "lastchanceend <title> <day>" (the title has a new champion)
//   "startyear <year>"                    the Universe's first year
//   "fatigue <id> <weeks> <day>"          an overworked Superstar's injury

namespace {

struct Words5 {
  const char *t[5];
  const char *operator()() const { return t[CurrentLang()]; }
};

std::string UpperName(const PPCContext &in, u8 *base, u32 id) { return id < 512 ? NameOf(in, base, id) : std::string("-"); }

// ---- the lines kept in universe_stats.txt --------------------------------------------------------------------------

enum StakeKind : u32 {
  kNoStake, kLeavesBrand, kLeavesTown, kTitleCareer, kWinnerAll, kLastChance, kTeamBreaks,
  kOpenChallengeMark,  // (an open challenge: its header only)
  kStakeKinds
};
struct Stake {
  u32 day = 0, kind = 0;
};
struct LastChance {
  u32 title, loser, champion, day;
};
std::mutex g_extras_lock;
bool g_extras_loaded = false;
std::map<std::vector<u32>, Stake> g_stakes;  // a match's Superstars, sorted -> what is at stake
std::vector<LastChance> g_last_chances;

void LoadExtras() {  // (g_extras_lock held)
  if (g_extras_loaded || StatsFile().empty())
    return;
  g_extras_loaded = true;
  g_stakes.clear(), g_last_chances.clear();
  hist::g_first_year = 0;
  std::ifstream f(StatsFile());
  std::string line, key;
  while (std::getline(f, line)) {
    if (line.rfind("stake ", 0) != 0 && line.rfind("lastchance", 0) != 0 && line.rfind("startyear ", 0) != 0)
      continue;
    std::istringstream s(line);
    s >> key;
    if (key == "stake") {
      Stake st;
      std::vector<u32> who;
      if (!(s >> st.day >> st.kind))
        continue;
      for (u32 id; s >> id;)
        who.push_back(id);
      std::sort(who.begin(), who.end());
      g_stakes[who] = st;
    } else if (key == "lastchance") {
      LastChance l;
      if (s >> l.title >> l.loser >> l.champion >> l.day)
        g_last_chances.push_back(l);
    } else if (key == "lastchanceend") {
      u32 title = 99;
      if (s >> title)
        std::erase_if(g_last_chances, [&](const LastChance &l) { return l.title == title; });
    } else if (key == "startyear") {
      u32 year = 0;
      if (s >> year && year >= 1900 && year <= 2999)
        hist::g_first_year = year;
    }
  }
}

// ---- a card's match ------------------------------------------------------------------------------------------------

struct CardMatch {
  std::map<u32, std::vector<u32>> sides;  // side -> its Superstars
  std::vector<u32> who;                   // all of them, sorted
  u32 title = 255;                        // at stake (255: none)
};
// A match of a story: +4 bit 8 (sub_826D4D30, its 8 bytes at +8). Without it, +8 and +12 are two scenes {played, scene,
// its argument, a byte the game never sets: 0x60 on every match of a save, 2027-01-02}: never test them as whole words.
bool StoryMatch(u32 entry) { return (bd::mem::load<u8>(entry + 5) & 1) != 0; }
bool SceneMatch(u32 entry) { return ((bd::mem::load<u32>(entry + 8) | bd::mem::load<u32>(entry + 12)) & 0x00FFFF00) != 0; }
CardMatch ReadCardMatch(const PPCContext &in, u8 *base, u32 entry) {
  CardMatch m;
  if (Call(in, base, __imp__sub_82A2FA18, bd::mem::load<u8>(entry)) == 1)
    return m;  // (a Royal Rumble)
  const u32 places = std::min<u32>(bd::mem::load<u8>(entry + 2), 6);
  for (u32 p = 0; p < places; ++p)
    if (const u32 at = entry + 16 + 12 * p, id = bd::mem::load<u16>(at); id < 512) {
      m.sides[bd::mem::load<u8>(at + 3)].push_back(id);
      m.who.push_back(id);
    }
  std::sort(m.who.begin(), m.who.end());
  if (Call(in, base, __imp__sub_826D4DC8, entry))
    m.title = bd::mem::load<u8>(entry + 1);
  return m;
}

u32 StakeOf(const std::vector<u32> &who, u32 today) {
  if (!ExtrasOn() || who.size() < 2)
    return kNoStake;
  std::lock_guard<std::mutex> lock(g_extras_lock);
  LoadExtras();
  const auto it = g_stakes.find(who);
  if (it == g_stakes.end())
    return kNoStake;
  // (the day it was chosen; a PPV on two nights: its Sunday too)
  const u32 day = it->second.day;
  return day == today || (day + 1 == today && day % 7 == 5) ? it->second.kind : u32(kNoStake);
}

// the titles a show uses that he holds
std::vector<u32> TitlesOf(const PPCContext &in, u8 *base, u32 id) {
  std::vector<u32> out;
  for (u32 t = 0; t < 23; ++t)
    if ((TitleHolder(t, 0) == id || TitleHolder(t, 1) == id) && TitleUsedByAShow(in, base, t))
      out.push_back(t);
  return out;
}

const char *StakeName(u32 kind) {
  static const Words5 kNames[kStakeKinds] = {
      {{"NONE", "AUCUN", "KEINER", "NINGUNO", "NESSUNO"}},
      {{"LOSER LEAVES THE BRAND", "LE PERDANT QUITTE LA MARQUE", "VERLIERER VERLÄSST DIE BRAND", "EL PERDEDOR DEJA LA MARCA",
        "CHI PERDE LASCIA IL ROSTER"}},
      {{"LOSER LEAVES TOWN", "LE PERDANT S'EN VA", "VERLIERER GEHT", "EL PERDEDOR SE VA", "CHI PERDE SE NE VA"}},
      {{"TITLE VS. CAREER", "TITRE CONTRE CARRIÈRE", "TITEL GEGEN KARRIERE", "TÍTULO CONTRA CARRERA",
        "TITOLO CONTRO CARRIERA"}},
      {{"WINNER TAKES ALL", "LE GAGNANT PREND TOUT", "ALLES ODER NICHTS", "EL GANADOR SE LO LLEVA TODO",
        "CHI VINCE PRENDE TUTTO"}},
      {{"LAST CHANCE", "DERNIÈRE CHANCE", "LETZTE CHANCE", "ÚLTIMA OPORTUNIDAD", "ULTIMA OCCASIONE"}},
      {{"LOSING TEAM SPLITS", "L'ÉQUIPE PERDANTE SE SÉPARE", "VERLIERERTEAM TRENNT SICH", "LA PAREJA PERDEDORA SE SEPARA",
        "IL TEAM SCONFITTO SI SCIOGLIE"}},
      {{"OPEN CHALLENGE", "DÉFI OUVERT", "OFFENE HERAUSFORDERUNG", "DESAFÍO ABIERTO", "SFIDA APERTA"}}};
  return kNames[std::min<u32>(kind, kStakeKinds - 1)]();
}
const char *StakeExplained(u32 kind) {
  static const Words5 kTexts[kStakeKinds] = {
      {{"Nothing more than the match itself.", "Rien de plus que le match.", "Nichts außer dem Match selbst.",
        "Nada más que el combate.", "Niente oltre all'incontro."}},
      {{"The loser moves to the other brand right after the match.", "Le perdant change de marque juste après le match.",
        "Der Verlierer wechselt direkt nach dem Match zur anderen Brand.",
        "El perdedor pasa a la otra marca justo después del combate.",
        "Chi perde passa all'altro roster subito dopo l'incontro."}},
      {{"The loser becomes a free agent: on no show any more.\nEDIT BRAND can bring them back.",
        "Le perdant devient agent libre : plus dans aucun show.\nMODIFIER LA MARQUE peut les faire revenir.",
        "Der Verlierer wird vertragslos und tritt in keiner Show mehr auf.\nÜber die Brand-Bearbeitung ist eine Rückkehr "
        "möglich.",
        "El perdedor queda sin contrato: fuera de todos los shows.\nSe le puede hacer volver al editar la marca.",
        "Chi perde resta senza contratto: fuori da ogni show.\nPuò tornare modificando il roster."}},
      {{"The champion risks the title, the challenger their career:\nif the challenger loses, they become a free agent.",
        "Le champion risque son titre, le challenger sa carrière :\ns'il perd, il devient agent libre.",
        "Der Champion riskiert den Titel, der Herausforderer die Karriere:\nVerliert er, ist er vertragslos.",
        "El campeón arriesga el título y el aspirante su carrera:\nsi pierde, queda sin contrato.",
        "Il campione rischia il titolo, lo sfidante la carriera:\nse perde, resta senza contratto."}},
      {{"Both champions put their titles on the line: the winner leaves with everything.",
        "Les deux champions mettent leurs titres en jeu : le gagnant repart avec tout.",
        "Beide Champions setzen ihre Titel aufs Spiel: Der Sieger nimmt alles mit.",
        "Los dos campeones ponen sus títulos en juego: el ganador se lo lleva todo.",
        "Entrambi i campioni mettono in palio i titoli: chi vince prende tutto."}},
      {{"If the challenger loses, they cannot be ranked for this title any more\nwhile this champion holds it.",
        "Si le challenger perd, il ne sera plus classé pour ce titre\ntant que ce champion le détient.",
        "Verliert der Herausforderer, wird er für diesen Titel nicht mehr gewertet,\nsolange dieser Champion ihn hält.",
        "Si el aspirante pierde, no entrará en la clasificación de este título\nmientras este campeón lo tenga.",
        "Se lo sfidante perde, non sarà più in classifica per questo titolo\nfinché lo detiene questo campione."}},
      {{"The team that loses breaks up right after the match.", "L'équipe qui perd se sépare juste après le match.",
        "Das Team, das verliert, trennt sich direkt nach dem Match.",
        "La pareja que pierda se separa justo después del combate.", "Il team che perde si scioglie subito dopo l'incontro."}},
      {{"", "", "", "", ""}}};
  return kTexts[std::min<u32>(kind, kStakeKinds - 1)]();
}

bool TeamMates(const PPCContext &in, u8 *base, const std::vector<u32> &two) {
  if (two.size() != 2)
    return false;
  const u32 team = Call(in, base, __imp__sub_82A3CF90, two[0], 512, 512);
  return team && team == Call(in, base, __imp__sub_82A3CF90, two[1], 512, 512);
}

// what this match can have at stake (two sides only: "the loser" of a Triple Threat is not known)
std::vector<u32> StakeChoices(const PPCContext &in, u8 *base, const CardMatch &m) {
  std::vector<u32> out;
  if (m.sides.size() != 2)
    return out;
  const std::vector<u32> &a = m.sides.begin()->second, &b = m.sides.rbegin()->second;
  // a champion of another title than the match's cannot leave (his title would be left without a champion on its show),
  // nor the holder of a briefcase
  bool others = false, both = true, champion = false;
  const std::vector<u32> cases = BriefcaseHolders(UniverseDay(in, base));
  for (const auto *side : {&a, &b}) {
    size_t held = 0;
    for (const u32 id : *side) {
      if (std::find(cases.begin(), cases.end(), id) != cases.end())
        others = true;
      for (const u32 t : TitlesOf(in, base, id)) {
        ++held;
        (t == m.title ? champion : others) = true;
      }
    }
    both = both && held > 0;
  }
  if (!others)
    out.push_back(kLeavesBrand), out.push_back(kLeavesTown);
  if (m.title < 23 && champion) {
    if (!others)
      out.push_back(kTitleCareer);
    out.push_back(kLastChance);
  }
  if (both && a.size() == b.size() && a.size() <= 2)
    out.push_back(kWinnerAll);
  if (TeamMates(in, base, a) && TeamMates(in, base, b))
    out.push_back(kTeamBreaks);
  return out;
}

void SetStake(const std::vector<u32> &who, u32 day, u32 kind) {
  std::string line = fmt::format("stake {} {}", day, kind);
  for (const u32 id : who)
    line += fmt::format(" {}", id);
  AppendStats({line});
  std::lock_guard<std::mutex> lock(g_extras_lock);
  LoadExtras();
  g_stakes[who] = {day, kind};
}

// ---- after a match -------------------------------------------------------------------------------------------------

struct Due {
  bool on = false, story = false;
  u32 day = 0, kind = 0, title = 255;
  std::vector<u32> winners, losers, champions;  // (champions: the title's before the match)
  std::vector<u32> loser_titles;                // the titles the losers held
};
Due g_due;

// his #1 contender places given up (as an injury does it: sub_826D5118(U + 51024, title, nobody, place))
void NoContender(const PPCContext &in, u8 *base, u32 u, u32 id, u32 only = 99) {
  for (u32 t = 0; t < 23; ++t)
    for (u32 place = 0; place < 2 && (only == 99 || only == t); ++place)
      if (Call(in, base, __imp__sub_826D5088, u + 51024, t, place) == id)
        Call(in, base, __imp__sub_826D5118, u + 51024, t, kNobody, place);
}

void StakeNews(u32 kind, u32 id, u32 id2, u32 arg) {
  if (REXCVAR_GET(wwe12_universe_more_news) && id < 512)
    QueueNews3(kMoreEvent + kind, id, id2, kNobody, arg);
}

void ApplyStake(const PPCContext &in, u8 *base, const Due &d) {
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x800) & ~0xFu;
  const u32 view = x.r1.u32 + 0x100;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u || d.losers.empty() || d.winners.empty()) {
    BD_INFO("[univers] stakes: {} with no winner: nothing happens", StakeName(d.kind));
    return;
  }
  const u32 winner = d.winners[0];
  const auto was_champion = [&](u32 id) { return std::find(d.champions.begin(), d.champions.end(), id) != d.champions.end(); };
  switch (d.kind) {
  case kLeavesBrand:
  case kLeavesTown:
  case kTitleCareer:
    for (const u32 id : d.losers) {
      if (d.kind == kTitleCareer && was_champion(id))
        continue;  // (he has lost his title)
      // (the title at stake is the winner's: a simulated match gives it only after this, sub_826C44E0)
      const std::vector<u32> held = TitlesOf(x, base, id);
      if (std::any_of(held.begin(), held.end(), [&](u32 t) { return t != d.title; })) {
        BD_INFO("[univers] stakes: {} still holds a title: stays", id);
        continue;
      }
      NoContender(x, base, u, id);
      const u32 was = Call(x, base, __imp__sub_826D2B50, id);
      if (d.kind == kLeavesBrand) {
        const u32 to = was == 0 ? 1 : was == 1 ? 0 : ChaosRand(2);
        Call(x, base, __imp__sub_826CDC48, view);
        Call(x, base, __imp__sub_826CEC60, view, id, to);
        Call(x, base, __imp__sub_826CE098, view);
        StakeNews(kStakeBrand, id, winner, to);
      } else {
        Call(x, base, __imp__sub_826D3DC0, id, 6);
        StakeNews(d.kind == kTitleCareer ? kStakeCareer : kStakeTown, id, winner, d.title < 23 ? d.title : 23);
      }
      g_brands[id] = u8(Call(x, base, __imp__sub_826D2B50, id));  // (no draft news for it)
      BD_INFO("[univers] stakes: {}: {} leaves, brand {} -> {}", StakeName(d.kind), id, was,
              Call(x, base, __imp__sub_826D2B50, id));
    }
    break;
  case kWinnerAll:
    for (const u32 t : d.loser_titles) {
      const bool tag = Call(x, base, __imp__sub_82A39CE8, t) != 0;
      if (tag != (d.winners.size() == 2))
        continue;
      for (u32 place = 0; place < (tag ? 2u : 1u); ++place)
        if (TitleHolder(t, place) != d.winners[place])
          Call(x, base, sub_82A3A060, t, d.winners[place], place);  // (our hook: the reign is noted)
      StakeNews(kStakeAll, winner, d.losers[0], t);
      BD_INFO("[univers] stakes: winner takes all: title {} to {}", t, winner);
    }
    break;
  case kLastChance:
    for (const u32 id : d.losers) {
      if (d.title >= 23 || was_champion(id) || TitleHolder(d.title, 0) >= 512)
        continue;
      NoContender(x, base, u, id, d.title);
      const LastChance l{d.title, id, TitleHolder(d.title, 0), d.day};
      AppendStats({fmt::format("lastchance {} {} {} {}", l.title, l.loser, l.champion, l.day)});
      {
        std::lock_guard<std::mutex> lock(g_extras_lock);
        LoadExtras();
        g_last_chances.push_back(l);
      }
      StakeNews(kStakeLast, id, l.champion, d.title);
      BD_INFO("[univers] stakes: last chance: {} not ranked for title {} while {} holds it", id, d.title, l.champion);
    }
    break;
  case kTeamBreaks:
    if (TeamMates(x, base, d.losers)) {
      Call(x, base, __imp__sub_826CDC48, view);
      Call(x, base, __imp__sub_826E7B88, view, d.losers[0], d.losers[1]);
      Call(x, base, __imp__sub_826CE098, view);
      StakeNews(kStakeSplit, d.losers[0], d.losers[1], 23);
      BD_INFO("[univers] stakes: the team {} & {} splits", d.losers[0], d.losers[1]);
    }
    break;
  default:
    break;
  }
}

// Injuries of overworked Superstars (wwe12_universe_fatigue): his matches of the last four weeks ("match" lines, this one
// included). Measured on a two-year save: 3 or 4 for most, 8 or more in 6 % of the matches, 10 or more in 1 %. From the
// level's limit on, each match is a risk: 10 %, and 10 % more for each match beyond (40 % at most); out 2 to 4 weeks.
// Never a champion, a briefcase's holder, someone in a tournament, in a rivalry's match or still to wrestle today, nor
// when the brand would be short of Superstars.
void Fatigue(const PPCContext &in, u8 *base, const Due &d) {
  static const u32 kLimit[4] = {99, 10, 8, 6};
  const u32 limit = kLimit[std::clamp<int>(REXCVAR_GET(wwe12_universe_fatigue), 0, 3)];
  if (limit == 99 || d.story)
    return;
  std::map<u32, u32> count;
  for (const auto *side : {&d.winners, &d.losers})
    for (const u32 id : *side)
      if (id < 373)
        count[id] = 0;
  {
    std::ifstream f(StatsFile());
    std::string line;
    while (std::getline(f, line)) {
      u32 day = 0;
      if (line.rfind("match ", 0) != 0 || std::sscanf(line.c_str(), "match %u", &day) != 1 || day > d.day ||
          d.day - day >= 28)
        continue;
      // "match <day> <show> <n> <type> <title> <winner's side> <id>:<side>..."
      for (size_t at = line.find(':'); at != std::string::npos; at = line.find(':', at + 1)) {
        const size_t from = line.rfind(' ', at);
        const auto it = from == std::string::npos ? count.end() : count.find(u32(std::atoi(line.c_str() + from + 1)));
        if (it != count.end())
          ++it->second;
      }
    }
  }
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = Call(x, base, __imp__sub_82683A30, 0);
  if (!u)
    return;
  const u32 today = bd::mem::load<u32>(u + kUniverseDay);
  for (const auto &[id, n] : count) {
    if (n < limit || ChaosRand(100) >= std::min<u32>(10 + (n - limit) * 10, 40))
      continue;
    const std::vector<u32> cases = BriefcaseHolders(today);
    // (the winner of a title match: the champion, now or in a moment)
    bool safe = std::find(cases.begin(), cases.end(), id) != cases.end() || !TitlesOf(x, base, id).empty() ||
                (d.title < 23 && std::find(d.winners.begin(), d.winners.end(), id) != d.winners.end()) ||
                Call(x, base, __imp__sub_826CE440, id) != 0;
    for (const Bracket &b : OpenBrackets(x, base, today))
      safe = safe || std::find(b.seeds.begin(), b.seeds.end(), id) != b.seeds.end();
    for (u32 k = 0; k < 8 && !safe; ++k)
      if (const u32 e = MysteryEntry(x, base, k); e && bd::mem::load<u8>(e + 3) == 1)
        for (const u32 other : ReadCardMatch(x, base, e).who)
          safe = safe || other == id;
    const u32 brand = Call(x, base, __imp__sub_826D2B50, id), woman = Call(x, base, __imp__sub_82A32DB8, id) ? 1 : 0;
    u32 others = 0;
    for (u32 k = 0; k < 373 && !safe; ++k)
      others += k != id && Call(x, base, __imp__sub_826D3218, k, 1) && Call(x, base, __imp__sub_826D2B50, k) == brand &&
                        (Call(x, base, __imp__sub_82A32DB8, k) ? 1u : 0u) == woman && !Call(x, base, __imp__sub_826CE440, k)
                    ? 1 : 0;
    const int32_t index = int32_t(Call(x, base, __imp__sub_826D3320, id));
    if (safe || others < (woman ? 5u : 12u) || index < 0) {
      BD_INFO("[univers] fatigue: {} ({} matches in 4 weeks) spared", id, n);
      continue;
    }
    const u32 weeks = 2 + ChaosRand(3), view = x.r1.u32 + 0x800;
    Call(x, base, __imp__sub_826CDC48, view);
    Call(x, base, __imp__sub_826CEA88, view, id, 1);
    bd::mem::store<u32>(u + u32(index) * 112 + 96, today - 168 + 7 * weeks);
    Call(x, base, __imp__sub_826CE098, view);
    AppendStats({fmt::format("fatigue {} {} {}", id, weeks, today)});
    StakeNews(kFatigue, id, kNobody, 23 | weeks << 8);
    BD_INFO("[univers] fatigue: {} ({} matches in 4 weeks) injured for {} weeks (day {})", id, n, weeks, today);
    return;  // (one a match)
  }
}

// ---- an open challenge ---------------------------------------------------------------------------------------------

std::atomic<bool> g_card_redraw{false};

const char *OpenChallengeText() {
  static const Words5 kText = {
      {"OPEN CHALLENGE\nWhich title? A random Superstar will answer the call.",
       "DÉFI OUVERT\nQuel titre ? Une Superstar au hasard relèvera le défi.",
       "OFFENE HERAUSFORDERUNG\nWelcher Titel? Ein zufälliger Superstar nimmt an.",
       "DESAFÍO ABIERTO\n¿Qué título? Una Superstar al azar aceptará el desafío.",
       "SFIDA APERTA\nQuale titolo? Una Superstar a caso accetterà la sfida."}};
  return kText();
}
const char *NoOpenChallengeText() {
  static const Words5 kText = {
      {"OPEN CHALLENGE\nNo champion of this show is free for this match.",
       "DÉFI OUVERT\nAucun champion de ce show n'est libre pour ce match.",
       "OFFENE HERAUSFORDERUNG\nKein Champion dieser Show ist für dieses Match frei.",
       "DESAFÍO ABIERTO\nNingún campeón de este show está libre para este combate.",
       "SFIDA APERTA\nNessun campione di questo show è libero per questo incontro."}};
  return kText();
}

// everyone on today's card but in this match
std::set<u32> OthersToday(const PPCContext &in, u8 *base, u32 match) {
  std::set<u32> out;
  for (u32 k = 0; k < 8; ++k)
    if (const u32 e = k == match ? 0 : MysteryEntry(in, base, k))
      for (const u32 id : ReadCardMatch(in, base, e).who)
        out.insert(id);
  return out;
}

void OpenChallenge(const PPCContext &in, u8 *base, u32 match, u32 title) {
  const u32 entry = MysteryEntry(in, base, match);
  const u32 champion = TitleHolder(title, 0);
  if (!entry || champion >= 512 || bd::mem::load<u8>(entry + 3) != 1 || bd::mem::load<u8>(entry + 2) != 2)
    return;
  const std::set<u32> busy = OthersToday(in, base, match);
  const u32 woman = Call(in, base, __imp__sub_82A32DB8, champion) ? 1 : 0, brand = Call(in, base, __imp__sub_826D2B50, champion);
  const CardMatch was = ReadCardMatch(in, base, entry);
  std::vector<u32> free;
  for (u32 id = 0; id < 373; ++id)
    if (id != champion && Call(in, base, __imp__sub_826D3218, id, 1) && !busy.count(id) &&
        Call(in, base, __imp__sub_826D2B50, id) == brand && (Call(in, base, __imp__sub_82A32DB8, id) ? 1u : 0u) == woman &&
        !Call(in, base, __imp__sub_826CE440, id) && TitlesOf(in, base, id).empty())
      free.push_back(id);
  if (free.size() > 3)  // (a surprise: not the one who was in this match, when others are free)
    std::erase_if(free, [&](u32 id) { return std::find(was.who.begin(), was.who.end(), id) != was.who.end(); });
  if (free.empty()) {
    Inform(in, base, NoOpenChallengeText());
    return;
  }
  const u32 challenger = free[ChaosRand(u32(free.size()))];
  // (no scene, rivalry or WrestleMania build of the old match: +8 / +12, the flags 1, 4, 5 and 8 of +4)
  bd::mem::store<u32>(entry + 8, 0);
  bd::mem::store<u32>(entry + 12, 0);
  for (const u32 bit : {1u, 4u, 5u, 8u})
    Call(in, base, __imp__sub_826D3D48, entry + 4, 2, bit, 0);
  Call(in, base, __imp__sub_826D4DD8, entry, 1);
  bd::mem::store<u8>(entry + 1, u8(title));
  if (bd::mem::load<u8>(entry + 6) == kContenderHeader)
    bd::mem::store<u8>(entry + 6, u8(match + 1));
  for (u32 p = 0; p < 2; ++p) {
    const u32 at = entry + 16 + 12 * p;
    bd::mem::store<u16>(at, u16(p ? challenger : champion));
    bd::mem::store<u8>(at + 6, u8((bd::mem::load<u8>(at + 6) & ~1u) | p));  // (the challenger: ???)
  }
  std::vector<u32> who = {std::min(champion, challenger), std::max(champion, challenger)};
  SetStake(who, UniverseDay(in, base), kOpenChallengeMark);
  StakeNews(kOpenCall, champion, kNobody, title);
  g_card_redraw = true;
  BD_INFO("[univers] open challenge: card match {}: {} defends title {}, answered by {} ({} could)", match, champion, title,
          challenger, free.size());
}

// ---- three Universes -----------------------------------------------------------------------------------------------
//
// Documents\wwe12\universe_slots\slot<n>\: universe.bin (the Universe block, the champions, the tag teams, each
// Superstar's brand bytes), our files next to the save, and info.txt (what the menu shows). The Universe being played is
// in the save as ever; its own folder is written when another one is loaded. Shared by all: the created Superstars and
// everything else of the save.

constexpr u32 kUniverseSlots = 3, kSlotMagic = 0x57313255, kSlotVersion = 1;
constexpr u32 kBlock1 = 0x8317FA08;                              // -> save block 1
constexpr u32 kUniverseSize = 0x100FC, kTeamsAt = 0x168DC, kTeamsSize = 70 * 296, kChampionsSize = 23 * 4;
const char *const kSlotFiles[] = {"universe_stats.txt",  "universe_attires.txt",    "universe_shows.txt",
                                  "universe_arenas.txt", "universe_show_mods.txt",  "universe_contenders.txt",
                                  "universe_big_ppv.txt"};

std::filesystem::path SlotsDir() {
  const std::filesystem::path stats = StatsFile();
  return stats.empty() ? stats : stats.parent_path() / "universe_slots";
}
std::filesystem::path SlotDir(u32 n, const char *suffix = "") { return SlotsDir() / fmt::format("slot{}{}", n, suffix); }

u32 CurrentSlot() {
  std::ifstream f(SlotsDir() / "current.txt");
  u32 n = 1;
  return f >> n && n >= 1 && n <= kUniverseSlots ? n : 1;
}
void SetSlot(u32 n) {
  std::error_code ec;
  std::filesystem::create_directories(SlotsDir(), ec);
  std::ofstream(SlotsDir() / "current.txt", std::ios::trunc) << n << '\n';
}

struct SlotInfo {
  bool there = false;
  u32 day = 0, first_year = 0;
  std::string champion;
};
SlotInfo ReadSlotInfo(u32 n) {
  SlotInfo i;
  std::error_code ec;
  if (!std::filesystem::exists(SlotDir(n) / "universe.bin", ec))
    return i;
  i.there = true;
  std::ifstream f(SlotDir(n) / "info.txt");
  std::string line;
  while (std::getline(f, line))
    if (std::sscanf(line.c_str(), "day %u", &i.day) != 1 && std::sscanf(line.c_str(), "startyear %u", &i.first_year) != 1 &&
        line.rfind("champion ", 0) == 0)
      i.champion = line.substr(9);
  return i;
}
SlotInfo LiveInfo(const PPCContext &in, u8 *base) {
  SlotInfo i;
  i.there = true, i.day = UniverseDay(in, base), i.first_year = hist::g_first_year;
  if (const u32 c = TitleHolder(0, 0); c < 512)
    i.champion = NameOf(in, base, c);
  return i;
}
std::string SlotLabel(const PPCContext &in, u8 *base, u32 n, const SlotInfo &i, bool current) {
  static const Words5 kEmpty = {{"EMPTY", "VIDE", "LEER", "VACÍO", "VUOTO"}};
  static const Words5 kPlaying = {{"PLAYING", "EN COURS", "AKTIV", "EN CURSO", "IN CORSO"}};
  std::string s = fmt::format("{}:  ", n);
  if (!i.there)
    return s + kEmpty();
  s += Format(HWords().year, std::to_string(i.first_year ? i.first_year + i.day / 336 : i.day / 336 + 1)) + ", " +
       MonthName(in, base, i.day / 28 % 12);
  if (!i.champion.empty())
    s += "  -  " + i.champion;
  return current ? s + "  (" + kPlaying() + ")" : s;
}

void Put32(std::vector<u8> &out, u32 v) {
  for (u32 k = 0; k < 4; ++k)
    out.push_back(u8(v >> (8 * k)));
}
void PutGuest(std::vector<u8> &out, u32 at, u32 size) {
  const u8 *p = bd::mem::at<u8>(at);
  out.insert(out.end(), p, p + size);
}
constexpr u32 kSlotRoster = 462;  // (Superstars 50 to 511, four bytes each: +24 to +27 of the record, 0xFF = no record)
constexpr u32 kSlotSize = 16 + kUniverseSize + kTeamsSize + kChampionsSize + kSlotRoster * 5;

// The Universe being played, written to slot n's folder (the one that was there is kept as slot<n>_before).
bool WriteSlot(const PPCContext &in, u8 *base, u32 n) {
  namespace fs = std::filesystem;
  const u32 u = UniverseBlock(in, base), block1 = bd::mem::load<u32>(kBlock1);
  if (!u || !block1 || SlotsDir().empty())
    return false;
  std::vector<u8> data;
  data.reserve(kSlotSize);
  Put32(data, kSlotMagic), Put32(data, kSlotVersion), Put32(data, kSlotSize), Put32(data, 0);
  PutGuest(data, u, kUniverseSize);
  PutGuest(data, block1 + kTeamsAt, kTeamsSize);
  PutGuest(data, kUniverseTitles, kChampionsSize);
  for (u32 id = 50; id < 512; ++id) {
    const u32 rec = Call(in, base, __imp__sub_82684910, id);
    data.push_back(rec ? 1 : 0xFF);
    for (u32 k = 24; k < 28; ++k)
      data.push_back(rec ? bd::mem::load<u8>(rec + k) : 0);
  }
  const fs::path to = SlotDir(n), fresh = SlotDir(n, "_new"), before = SlotDir(n, "_before");
  std::error_code ec;
  fs::remove_all(fresh, ec);
  fs::create_directories(fresh, ec);
  if (ec)
    return false;
  {
    std::ofstream f(fresh / "universe.bin", std::ios::binary);
    f.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
    f.close();
    if (!f || fs::file_size(fresh / "universe.bin", ec) != kSlotSize)
      return false;
  }
  for (const char *name : kSlotFiles) {
    const fs::path file = SlotsDir().parent_path() / name;
    if (!fs::exists(file, ec))
      continue;
    fs::copy_file(file, fresh / name, fs::copy_options::overwrite_existing, ec);
    if (ec)
      return false;
  }
  const SlotInfo i = LiveInfo(in, base);
  std::ofstream(fresh / "info.txt") << "day " << i.day << "\nstartyear " << i.first_year << "\nchampion " << i.champion << '\n';
  if (fs::exists(to, ec)) {
    fs::remove_all(before, ec);
    fs::rename(to, before, ec);
    if (ec)
      return false;
  }
  fs::rename(fresh, to, ec);
  if (ec) {
    std::error_code back;
    fs::rename(before, to, back);
    return false;
  }
  BD_INFO("[univers] slots: slot {} written (day {}, {})", n, i.day, i.champion);
  return true;
}

bool ReadSlot(u32 n, std::vector<u8> &data) {
  std::ifstream f(SlotDir(n) / "universe.bin", std::ios::binary);
  data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  const auto word = [&](size_t at) { return data[at] | data[at + 1] << 8 | data[at + 2] << 16 | u32(data[at + 3]) << 24; };
  return data.size() == kSlotSize && word(0) == kSlotMagic && word(4) == kSlotVersion && word(8) == kSlotSize;
}

// Slot n's Universe (read already) becomes the one being played: memory, then our files.
void ApplySlot(const PPCContext &in, u8 *base, u32 n, const std::vector<u8> &data) {
  namespace fs = std::filesystem;
  const u32 u = UniverseBlock(in, base), block1 = bd::mem::load<u32>(kBlock1);
  const u8 *p = data.data() + 16;
  std::memcpy(bd::mem::at<u8>(u), p, kUniverseSize), p += kUniverseSize;
  std::memcpy(bd::mem::at<u8>(block1 + kTeamsAt), p, kTeamsSize), p += kTeamsSize;
  std::memcpy(bd::mem::at<u8>(kUniverseTitles), p, kChampionsSize), p += kChampionsSize;
  for (u32 id = 50; id < 512; ++id, p += 5)
    if (const u32 rec = p[0] == 1 ? Call(in, base, __imp__sub_82684910, id) : 0)
      for (u32 k = 0; k < 4; ++k)
        bd::mem::store<u8>(rec + 24 + k, p[1 + k]);
  std::error_code ec;
  for (const char *name : kSlotFiles) {
    const fs::path from = SlotDir(n) / name, to = SlotsDir().parent_path() / name;
    if (fs::exists(from, ec))
      fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    else
      fs::remove(to, ec);
    if (ec)
      BD_WARN("[univers] slots: {}: {}", name, ec.message());
  }
}

bool CanSaveNow(const PPCContext &in, u8 *base) {  // (as StartSave)
  const u32 profile = Call(in, base, __imp__sub_8267CD10, 0);
  const u32 block2 = Call(in, base, __imp__sub_82684BE8, 0);
  return profile && Call(in, base, __imp__sub_82A27208, profile) && block2 && bd::mem::load<u32>(block2);
}

const char *SlotText(u32 k) {  // 0 loaded, 1 copied, 2 deleted, 3 cannot (no save), 4 failed, 5 the menu, 6 an empty one's
  static const Words5 kTexts[] = {
      {{"UNIVERSE %s is ready.\nLeave WWE Universe and come back to see it.",
        "L'UNIVERS %s est prêt.\nQuittez l'Univers WWE et revenez-y pour le voir.",
        "WELT %s ist bereit.\nVerlasse die WWE-Welt und kehre zurück, um sie zu sehen.",
        "El UNIVERSO %s está listo.\nSal del Universo WWE y vuelve para verlo.",
        "L'UNIVERSE %s è pronto.\nEsci dal WWE Universe e rientra per vederlo."}},
      {{"UNIVERSE %s is now a copy of the one you are playing.", "L'UNIVERS %s est maintenant une copie de celui en cours.",
        "WELT %s ist jetzt eine Kopie der aktuellen.", "El UNIVERSO %s es ahora una copia del actual.",
        "L'UNIVERSE %s è ora una copia di quello in corso."}},
      {{"UNIVERSE %s is deleted.", "L'UNIVERS %s est supprimé.", "WELT %s wurde gelöscht.", "El UNIVERSO %s se ha borrado.",
        "L'UNIVERSE %s è stato eliminato."}},
      {{"UNIVERSE SLOTS\nThe game cannot save right now: no other Universe can be loaded.",
        "MES UNIVERS\nLe jeu ne peut pas sauvegarder : impossible de changer d'Univers.",
        "MEINE WELTEN\nDas Spiel kann gerade nicht speichern: kein Wechsel möglich.",
        "MIS UNIVERSOS\nEl juego no puede guardar ahora: no se puede cambiar de Universo.",
        "I MIEI UNIVERSE\nIl gioco non può salvare ora: impossibile cambiare Universe."}},
      {{"UNIVERSE SLOTS\nThis did not work: your Universe has not changed.",
        "MES UNIVERS\nCela n'a pas marché : votre Univers n'a pas changé.",
        "MEINE WELTEN\nDas hat nicht geklappt: Deine Welt ist unverändert.",
        "MIS UNIVERSOS\nNo ha funcionado: tu Universo no ha cambiado.",
        "I MIEI UNIVERSE\nNon ha funzionato: il tuo Universe non è cambiato."}},
      {{"UNIVERSE SLOTS\nKeep up to three Universes and switch between them.",
        "MES UNIVERS\nGardez jusqu'à trois Univers et passez de l'un à l'autre.",
        "MEINE WELTEN\nBehalte bis zu drei Welten und wechsle zwischen ihnen.",
        "MIS UNIVERSOS\nGuarda hasta tres Universos y cambia de uno a otro.",
        "I MIEI UNIVERSE\nTieni fino a tre Universe e passa dall'uno all'altro."}},
      {{"This is the Universe you are playing.", "C'est l'Univers en cours.", "Das ist die aktuelle Welt.",
        "Es el Universo actual.", "È l'Universe in corso."}}};
  return kTexts[k]();
}

void SaveThenSay(const PPCContext &in, u8 *base, const std::string &text) {
  g_saver = StartSave(in, base);
  if (g_saver) {
    g_saved_text = text;
    g_step = Step::kSaving;
  } else {
    Inform(in, base, text);
  }
}

// before another Universe takes the place of this one: this one in its slot, and a copy of the save
bool LeaveSlot(const PPCContext &in, u8 *base) {
  return WriteSlot(in, base, CurrentSlot()) && BackupSave("Before changing Universe");
}

void LoadSlot(const PPCContext &in, u8 *base, u32 n) {
  std::vector<u8> data;
  if (!CanSaveNow(in, base)) {
    Inform(in, base, SlotText(3));
    return;
  }
  if (!ReadSlot(n, data) || !LeaveSlot(in, base)) {
    BD_WARN("[univers] slots: slot {} not loaded ({} bytes read)", n, data.size());
    Inform(in, base, SlotText(4));
    return;
  }
  ApplySlot(in, base, n, data);
  SetSlot(n);
  ExtrasUniverseChanged(false);
  BD_INFO("[univers] slots: slot {} loaded (day {})", n, UniverseDay(in, base));
  SaveThenSay(in, base, Format(SlotText(0), std::to_string(n)));
}

void SlotChosen(const PPCContext &in, u8 *base, u32 n) {
  static const Words5 kUniverse = {{"UNIVERSE", "UNIVERS", "WELT", "UNIVERSO", "UNIVERSE"}};
  static const Words5 kLoad = {{"PLAY THIS UNIVERSE", "JOUER CET UNIVERS", "DIESE WELT SPIELEN", "JUGAR ESTE UNIVERSO",
                                "GIOCA QUESTO UNIVERSE"}};
  static const Words5 kDelete = {{"DELETE", "SUPPRIMER", "LÖSCHEN", "BORRAR", "ELIMINA"}};
  static const Words5 kNew = {{"NEW UNIVERSE", "NOUVEL UNIVERS", "NEUE WELT", "NUEVO UNIVERSO", "NUOVO UNIVERSE"}};
  static const Words5 kCopy = {{"COPY OF THE CURRENT ONE", "COPIE DE CELUI EN COURS", "KOPIE DER AKTUELLEN", "COPIA DEL ACTUAL",
                                "COPIA DI QUELLO IN CORSO"}};
  if (n == CurrentSlot()) {
    Inform(in, base, fmt::format("{} {}\n{}", kUniverse(), n, SlotText(6)));
    return;
  }
  const SlotInfo i = ReadSlotInfo(n);
  if (i.there) {
    Choose(in, base, fmt::format("{} {}\n{}", kUniverse(), n, SlotLabel(in, base, n, i, false).substr(4)),
           {kLoad(), kDelete(), BackWord()}, [n](const PPCContext &in, u8 *base, size_t k) {
             if (k == 0) {
               LoadSlot(in, base, n);
             } else if (k == 1) {
               // (kept aside as slot<n>_before, for a mistake)
               std::error_code ec;
               std::filesystem::remove_all(SlotDir(n, "_before"), ec);
               std::filesystem::rename(SlotDir(n), SlotDir(n, "_before"), ec);
               BD_INFO("[univers] slots: slot {} deleted {}", n, ec ? ec.message() : "");
               Inform(in, base, ec ? std::string(SlotText(4)) : Format(SlotText(2), std::to_string(n)));
             }
           });
    return;
  }
  Choose(in, base, fmt::format("{} {}\n{}", kUniverse(), n, SlotLabel(in, base, n, i, false).substr(4)),
         {kNew(), kCopy(), BackWord()}, [n](const PPCContext &in, u8 *base, size_t k) {
           if (k == 0) {
             if (!CanSaveNow(in, base) || !g_start_data || !g_start_size)
               Inform(in, base, SlotText(3));
             else
               AskStartMonth(in, base, n);
           } else if (k == 1) {
             Inform(in, base, WriteSlot(in, base, n) ? Format(SlotText(1), std::to_string(n)) : std::string(SlotText(4)));
           }
         });
}

}  // namespace

// ---- what the rest of wwe12_universe.cpp calls ---------------------------------------------------------------------

// a match's header when something is at stake ("" otherwise)
std::string StakeHeader(const PPCContext &in, u8 *base, u32 entry) {
  if (!entry || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return {};
  const u32 kind = ExtrasOn() ? StakeOf(ReadCardMatch(in, base, entry).who, UniverseDay(in, base)) : 0;
  return kind ? StakeName(kind) : EventHeader(in, base, entry);  // (a cash-in, a qualifying match, the Chamber's)
}
std::string StakeMenuLine(const PPCContext &in, u8 *base, u32 match) {  // MATCH OPTIONS > STAKES
  static const Words5 kStakes = {{"STAKES", "ENJEU", "EINSATZ", "EN JUEGO", "POSTA"}};
  const u32 entry = MysteryEntry(in, base, match);
  const u32 kind = entry ? StakeOf(ReadCardMatch(in, base, entry).who, UniverseDay(in, base)) : 0;
  return std::string(kStakes()) + ": " + StakeName(kind == kOpenChallengeMark ? 0 : kind);
}
void StakesMenu(const PPCContext &in, u8 *base, u32 match, u32 row) {
  static const Words5 kAsk = {{"STAKES\nWhat is at stake in this match?", "ENJEU\nQu'est-ce qui est en jeu dans ce match ?",
                               "EINSATZ\nWas steht in diesem Match auf dem Spiel?",
                               "EN JUEGO\n¿Qué hay en juego en este combate?", "POSTA\nCosa c'è in palio in questo incontro?"}};
  static const Words5 kNone = {{"STAKES\nOnly for a match with two sides, one against the other.",
                                "ENJEU\nSeulement pour un match avec deux camps face à face.",
                                "EINSATZ\nNur für ein Match mit zwei Seiten gegeneinander.",
                                "EN JUEGO\nSolo para un combate entre dos bandos.",
                                "POSTA\nSolo per un incontro tra due schieramenti."}};
  // (two sides, but one of them has a title or a briefcase to lose by leaving: say who and which)
  static const Words5 kHolder = {{"STAKES\n{} holds the {}.\nPut this title at stake first (MATCH OPTIONS).",
                                  "ENJEU\n{} détient le titre {}.\nMets d'abord ce titre en jeu (OPTIONS DU MATCH).",
                                  "EINSATZ\n{} hält den Titel {}.\nSetze zuerst diesen Titel aufs Spiel (MATCH-OPTIONEN).",
                                  "EN JUEGO\n{} tiene el {}.\nPon antes este título en juego (OPCIONES DEL COMBATE).",
                                  "POSTA\n{} detiene il {}.\nMetti prima in palio questo titolo (OPZIONI INCONTRO)."}};
  static const Words5 kCase = {{"STAKES\n{} holds a Money in the Bank briefcase and cannot leave.",
                                "ENJEU\n{} détient une mallette Money in the Bank et ne peut pas partir.",
                                "EINSATZ\n{} hält einen Money-in-the-Bank-Koffer und kann nicht gehen.",
                                "EN JUEGO\n{} tiene un maletín de Money in the Bank y no puede irse.",
                                "POSTA\n{} ha una valigetta Money in the Bank e non può andarsene."}};
  const u32 entry = MysteryEntry(in, base, match);
  if (!entry)
    return;
  const CardMatch m = ReadCardMatch(in, base, entry);
  std::vector<u32> kinds = StakeChoices(in, base, m);
  if (kinds.empty()) {
    std::string text = kNone();
    if (m.sides.size() == 2) {
      const std::vector<u32> cases = BriefcaseHolders(UniverseDay(in, base));
      for (const auto &[side, ids] : m.sides)
        for (const u32 id : ids) {
          if (std::find(cases.begin(), cases.end(), id) != cases.end())
            text = fmt::format(fmt::runtime(kCase()), NameOf(in, base, id));
          for (const u32 t : TitlesOf(in, base, id))
            if (t != m.title)
              text = fmt::format(fmt::runtime(kHolder()), NameOf(in, base, id), TitleName(in, base, t));
        }
    }
    Inform(in, base, text);
    return;
  }
  kinds.push_back(kNoStake);
  std::vector<std::string> lines;
  for (const u32 k : kinds)
    lines.push_back(StakeName(k));
  Choose(in, base, kAsk(), lines, [match, row, kinds, who = m.who](const PPCContext &in, u8 *base, size_t i) {
    const u32 entry = MysteryEntry(in, base, match);
    if (i >= kinds.size() || !entry || ReadCardMatch(in, base, entry).who != who)
      return;
    SetStake(who, UniverseDay(in, base), kinds[i]);
    RowHeader(row, SpecialMatchName(in, base, entry));
    BD_INFO("[univers] stakes: card match {}: {}", match, StakeName(kinds[i]));
    if (kinds[i] != kNoStake)
      Inform(in, base, std::string(StakeName(kinds[i])) + "\n" + StakeExplained(kinds[i]));
  });
}
// MATCH OPTIONS > OPEN CHALLENGE: on a singles match still to play
bool OpenChallengeFits(const PPCContext &in, u8 *base, u32 match) {
  const u32 entry = MysteryEntry(in, base, match);
  if (!entry || Call(in, base, __imp__sub_82A2F998, bd::mem::load<u8>(entry)) ||
      Call(in, base, __imp__sub_82A2FA98, bd::mem::load<u8>(entry)))
    return false;
  const CardMatch m = ReadCardMatch(in, base, entry);
  return m.who.size() == 2 && m.sides.size() == 2;
}
const char *OpenChallengeWord() { return StakeName(kOpenChallengeMark); }
void OpenChallengeMenu(const PPCContext &in, u8 *base, u32 match) {
  const u32 u = UniverseBlock(in, base), show = u ? TodayShow(u) : kNoShow;
  if (show > 22)
    return;
  const std::set<u32> busy = OthersToday(in, base, match);
  // the show's own titles (a PPV: every weekly show's)
  const auto of = [&](u32 s, u32 t) { return bd::mem::load<u8>(u + kShowRecords + s * kShowRecordSize + 904 + t) != 0; };
  bool own = false;
  for (u32 t = 0; t < 23 && show < 10; ++t)
    own = own || of(show, t);
  std::vector<u32> titles;
  std::vector<std::string> lines;
  for (u32 t = 0; t < 23; ++t) {
    bool used = false;
    for (u32 s = 0; s < 10; ++s)
      used = used || ((!own || s == show) && of(s, t));
    const u32 c = TitleHolder(t, 0);
    if (!used || c >= 512 || Call(in, base, __imp__sub_82A39CE8, t) || busy.count(c) ||
        !Call(in, base, __imp__sub_826D3218, c, 1) || Call(in, base, __imp__sub_826CE440, c))
      continue;
    titles.push_back(t);
    lines.push_back(TitleName(in, base, t));
  }
  if (titles.empty()) {
    Inform(in, base, NoOpenChallengeText());
    return;
  }
  lines.push_back(BackWord());
  Choose(in, base, OpenChallengeText(), lines, [match, titles](const PPCContext &in, u8 *base, size_t i) {
    if (i < titles.size())
      OpenChallenge(in, base, match, titles[i]);
  });
}
// MATCH CARDS' frame: the card drawn again after an open challenge (as LEFT / RIGHT on a PPV of two halves)
void ExtrasCardFrame(const PPCContext &in, u8 *base, u32 card) {
  if (!g_card_redraw.exchange(false))
    return;
  BigRedraw(in, base, card);
  Call(in, base, __imp__sub_82556138, card, 1);
}

// a match's result (sub_826CEF28's hook, before the game's): kept, applied after the game's own work on it
void ExtrasResult(const PPCContext &in, u8 *base, u32 record, u32 winner_side, u32 day) {
  if (!ExtrasOn() && REXCVAR_GET(wwe12_universe_fatigue) <= 0)
    return;
  const CardMatch m = ReadCardMatch(in, base, record);
  g_due = {};
  g_due.on = !m.who.empty();
  g_due.day = day, g_due.title = m.title;
  g_due.kind = StakeOf(m.who, day);
  g_due.story = StoryMatch(record) || SceneMatch(record);
  for (const auto &[side, who] : m.sides)
    for (const u32 id : who)
      (side == winner_side ? g_due.winners : g_due.losers).push_back(id);
  if (m.title < 23)
    for (u32 place = 0; place < 2; ++place)
      if (const u32 c = TitleHolder(m.title, place); c < 512)
        g_due.champions.push_back(c);
  if (g_due.kind == kWinnerAll)
    for (const u32 id : g_due.losers)
      for (const u32 t : TitlesOf(in, base, id))
        if (std::find(g_due.loser_titles.begin(), g_due.loser_titles.end(), t) == g_due.loser_titles.end())
          g_due.loser_titles.push_back(t);
}
void ExtrasAfterMatch(const PPCContext &in, u8 *base) {  // (sub_826C8690's hook, after the game's)
  if (!g_due.on || !Enabled() || bd::mem::load<u32>(kInUniverseFlag) != 1)
    return;
  const Due d = std::exchange(g_due, {});
  if (ExtrasOn() && d.kind && d.kind != kOpenChallengeMark)
    ApplyStake(in, base, d);
  Fatigue(in, base, d);
}

// "Last Chance" lost: not ranked for this title while the same champion holds it
bool LastChanceOut(const PPCContext &in, u8 *base, u32 id, u32 title) {
  if (!ExtrasOn())
    return false;
  std::lock_guard<std::mutex> lock(g_extras_lock);
  LoadExtras();
  for (const LastChance &l : g_last_chances)
    if (l.loser == id && l.title == title && l.day <= UniverseDay(in, base) &&
        (TitleHolder(title, 0) == l.champion || TitleHolder(title, 1) == l.champion))
      return true;
  return false;
}
void ExtrasTitleChanged(u32 title, u32 day) {  // (a new champion: the last chances for it are over)
  std::lock_guard<std::mutex> lock(g_extras_lock);
  LoadExtras();
  if (std::erase_if(g_last_chances, [&](const LastChance &l) { return l.title == title; }))
    AppendStats({fmt::format("lastchanceend {} {}", title, day)});
}

// EDIT UNIVERSE > UNIVERSE SLOTS
std::string SlotsMenuName() {
  static const Words5 kSlotsWord = {{"UNIVERSE SLOTS", "MES UNIVERS", "MEINE WELTEN", "MIS UNIVERSOS", "I MIEI UNIVERSE"}};
  return kSlotsWord();
}
void SlotsMenu(const PPCContext &in, u8 *base) {
  FirstYear();
  const u32 current = CurrentSlot();
  std::vector<std::string> lines;  // (three lines: the game's own box, one column)
  for (u32 n = 1; n <= kUniverseSlots; ++n)
    lines.push_back(SlotLabel(in, base, n, n == current ? LiveInfo(in, base) : ReadSlotInfo(n), n == current));
  Choose(in, base, SlotText(5), lines, [](const PPCContext &in, u8 *base, size_t k) {
    if (k < kUniverseSlots)
      SlotChosen(in, base, u32(k) + 1);
  });
}
bool LeaveSlotFor(const PPCContext &in, u8 *base) {
  if (LeaveSlot(in, base))
    return true;
  Inform(in, base, SlotText(4));
  return false;
}
std::string SlotEntered(u32 slot) {
  SetSlot(slot);
  return Format(SlotText(0), std::to_string(slot));
}

// The Universe is another one (a reset: fresh, or a slot loaded): nothing of the last one stays in memory.
void ExtrasUniverseChanged(bool fresh) {
  g_mitb_dirty = g_women_dirty = true;
  if (!fresh) {
    g_attires.clear(), g_attires_loaded = false;
    g_contenders.clear(), g_contenders_loaded = false;
    g_saturday_ppvs = 0, g_saturday_loaded = false;
    for (auto &n : g_matches)
      n = 0;
    for (auto &n : g_ppv_matches)
      n = 0;
    g_ppv_nights = 0, g_matches_loaded = false;
    {
      std::lock_guard<std::mutex> lock(g_arenas_lock);
      g_show_arenas.clear(), g_show_arenas_loaded = false;
    }
    std::lock_guard<std::mutex> lock(g_show_mods_lock);
    g_show_mods.clear(), g_show_mods_loaded = false;
  }
  {
    std::lock_guard<std::mutex> lock(g_big_lock);
    g_big = {};
    g_big_any = false;
    if (fresh)
      SaveBig();
    else
      g_big_loaded = false;
  }
  {
    std::lock_guard<std::mutex> lock(g_qual_mutex);
    g_pending_news.clear();
  }
  {
    std::lock_guard<std::mutex> lock(g_ultimate_lock);
    g_last_injured.clear(), g_returning.clear(), g_returned.clear();
    g_injured_known = false;
  }
  g_last_result.clear(), g_offers.clear(), g_header_before.clear(), g_brands.clear();
  g_last_pairs.clear(), g_this_pairs.clear();
  g_news_champion.clear(), g_title_match_change.clear();
  g_hist = {};
  g_due = {};
  std::lock_guard<std::mutex> lock(g_extras_lock);
  g_extras_loaded = false;
  LoadExtras();
}

// ---- the year a Universe starts in ---------------------------------------------------------------------------------

u32 FirstYear() {
  std::lock_guard<std::mutex> lock(g_extras_lock);
  LoadExtras();
  return hist::g_first_year;
}
void AskStartYear(const PPCContext &in, u8 *base, std::function<void(const PPCContext &, u8 *, u32)> done) {
  static const Words5 kAsk = {{"Start in which year?", "Commencer en quelle année ?", "In welchem Jahr beginnen?",
                               "¿En qué año empezar?", "In quale anno iniziare?"}};
  static const Words5 kNoYear = {{"YEAR 1", "ANNÉE 1", "JAHR 1", "AÑO 1", "ANNO 1"}};
  std::vector<std::string> lines = {kNoYear()};
  for (u32 d = 1980; d <= 2020; d += 10)
    lines.push_back(fmt::format("{} - {}", d, d + 9));
  Choose(in, base, kAsk(), lines, [done](const PPCContext &in, u8 *base, size_t k) {
    if (k == 0) {
      done(in, base, 0);
      return;
    }
    const u32 first = 1970 + u32(k) * 10;
    std::vector<std::string> years;
    for (u32 y = 0; y < 10; ++y)
      years.push_back(std::to_string(first + y));
    Choose(in, base, kAsk(), years, [done, first](const PPCContext &in, u8 *base, size_t y) {
      done(in, base, first + u32(y));
    });
  });
}

// SCHEDULE: its months with the year chosen ("DECEMBER 2012"). sub_8255B4C8(S) writes the months before, shown and after
// (elements 487-489 of the layout, S + 308 the year shown, S + 312 its day); sub_8255B5E8(S) today's (S + 29600, 33
// bytes). Without a year chosen: the game's.
REX_EXTERN(__imp__sub_8255B4C8);
extern "C" REX_FUNC(sub_8255B4C8) {
  const PPCContext in = ctx;
  __imp__sub_8255B4C8(ctx, base);
  const u32 first = Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1 ? FirstYear() : 0, s = in.r3.u32;
  const u32 holder = bd::mem::try_load<u32>(0x8324DEF4), layout = holder ? bd::mem::try_load<u32>(holder + 96) : 0;
  if (!first || !layout)
    return;
  const u32 year = bd::mem::load<u32>(s + 308), month = Call(in, base, __imp__sub_826D2890, bd::mem::load<u32>(s + 312)) % 12;
  static u32 s_text = 0;
  if (!s_text)
    s_text = REX_KERNEL_MEMORY()->SystemHeapAlloc(3 * 64, 0x10);
  for (u32 k = 0; s_text && k < 3; ++k) {
    const u32 element = Call(in, base, __imp__sub_824C5458, layout, 487 + k);
    if (!element)
      continue;
    const u32 y = first + year - (k == 0 && month == 0 ? 1 : 0) + (k == 2 && month == 11 ? 1 : 0);
    const std::string text = MonthName(in, base, (month + 11 + k) % 12) + " " + std::to_string(y);
    std::memset(bd::mem::at<char>(s_text + k * 64), 0, 64);
    std::memcpy(bd::mem::at<char>(s_text + k * 64), text.data(), std::min<size_t>(text.size(), 63));
    bd::mem::store<u32>(element + 200, s_text + k * 64);
  }
}
REX_EXTERN(__imp__sub_8255B5E8);
extern "C" REX_FUNC(sub_8255B5E8) {
  const PPCContext in = ctx;
  __imp__sub_8255B5E8(ctx, base);
  const u32 first = Enabled() && bd::mem::load<u32>(kInUniverseFlag) == 1 ? FirstYear() : 0;
  char *text = first ? bd::mem::try_at<char>(in.r3.u32 + 29600) : nullptr;
  if (!text)
    return;
  const std::string year = " " + std::to_string(first + UniverseDay(in, base) / 336);
  const size_t n = strnlen(text, 33);
  if (n && n + year.size() < 33 && std::string_view(text, n).find(year) == std::string_view::npos)
    std::memcpy(text + n, year.c_str(), year.size() + 1);
}
