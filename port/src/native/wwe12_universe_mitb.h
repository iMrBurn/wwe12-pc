// Money in the Bank, the Elimination Chamber and the tournaments as the player wants them (2.0, the user's list of
// 2026-12-25, after the Universe of BryanCisf's SvR 2011 mod: his ideas, with his agreement; our own code). Included
// once, at the end of wwe12_universe.cpp (it uses its functions). docs/univers.md, section 57.
//
// - Qualifying matches: MATCH OPTIONS on a singles match chooses the event and, if wanted, the two Superstars; the
//   ENCYCLOPEDIA's page QUALIFYING MATCHES says who is in, who is out and what is to come. Men and women.
// - Cash-in: before a match of the champion's (a title match added before it), or in his title match (a Triple Threat);
//   an option leaves the decision to the AI, after a match or in the simulated shows.
// - Elimination Chamber: its winner may get a title match at WrestleMania instead of the title being at stake.
// - Tournaments: a title shot, a vacant title, the Prestige Cup (beside the King of the Ring).
//
// Lines of universe_stats.txt (those of a later day than today: a future an older save left, not read):
//   "qualifier / qualdone <event> <year> <a> <b> <day>", "qualified <event> <year> <id> <day>" (as the automatic ones),
//   "qualcancel <event> <year> <a> <b> <day>" (the player changed his mind, or edited the match)
//   "cashplan <holder> <title> <day>"      a cash-in put on today's card
//   "cashlate <holder> <title> <how> <type> <day>"  ... during the match (how: 0 LB + BACK, 1 by surprise,
//                                         2 from the start)
//   "chambershot <id> <title> <day>", "chambershotdone <id> <title> <day of the shot> <day>"
//   "cup <id> <day>"                       a Prestige Cup won
//   "mystrand <id> <day>"                  a mystery opponent drawn at random (MATCH OPTIONS > MYSTERY)

namespace {

// ---- the lines -----------------------------------------------------------------------------------------------------

struct EventData {
  struct Qual {
    u32 event, year, a, b, day;
    bool done = false;
  };
  struct In {
    u32 event, year, id, day;
  };
  struct Shot {
    u32 id, title, day;
  };
  std::vector<Qual> quals;
  std::vector<In> in;
  struct Late {
    u32 id, title, how, type, day;
  };
  std::vector<Shot> plans, shots;
  std::vector<Late> lates;
  std::vector<std::pair<u32, u32>> cups;  // {winner, day}
};
// (read again when the file or the day changes; asked at each row drawn)
std::shared_ptr<const EventData> Events(u32 today) {
  static std::mutex s_lock;
  static std::shared_ptr<const EventData> s_data;
  static u64 s_size = ~0ull;
  static u32 s_day = ~0u;
  static std::filesystem::path s_file;
  const std::filesystem::path file = StatsFile();
  std::error_code ec;
  const u64 size = file.empty() ? 0 : u64(std::filesystem::file_size(file, ec));
  std::lock_guard<std::mutex> lock(s_lock);
  if (s_data && size == s_size && today == s_day && file == s_file)
    return s_data;
  auto d = std::make_shared<EventData>();
  const auto same = [](const EventData::Qual &q, u32 e, u32 y, u32 a, u32 b) {
    return q.event == e && q.year == y && ((q.a == a && q.b == b) || (q.a == b && q.b == a));
  };
  std::istringstream f = LiveStats(today);
  std::string line, key;
  while (std::getline(f, line)) {
    if (line.rfind("qual", 0) != 0 && line.rfind("cashplan ", 0) != 0 && line.rfind("cashlate ", 0) != 0 &&
        line.rfind("chambershot", 0) != 0 &&
        line.rfind("cup ", 0) != 0)
      continue;
    std::istringstream s(line);
    u32 v[5] = {}, n = 0;
    s >> key;
    while (n < 5 && s >> v[n])
      ++n;
    if (n < 2 || v[n - 1] > today)
      continue;
    if (key == "qualifier" && n == 5)
      d->quals.push_back({v[0], v[1], v[2], v[3], v[4]});
    else if (key == "qualcancel" && n == 5)
      std::erase_if(d->quals, [&](const auto &q) { return !q.done && same(q, v[0], v[1], v[2], v[3]); });
    else if (key == "qualdone" && n == 5) {
      for (auto &q : d->quals)
        q.done = q.done || same(q, v[0], v[1], v[2], v[3]);
    } else if (key == "qualified" && n == 4)
      d->in.push_back({v[0], v[1], v[2], v[3]});
    else if (key == "cashplan" && n == 3)
      d->plans.push_back({v[0], v[1], v[2]});
    else if (key == "cashlate" && n == 5)
      d->lates.push_back({v[0], v[1], v[2], v[3], v[4]});
    else if (key == "chambershot" && n == 3)
      d->shots.push_back({v[0], v[1], v[2]});
    else if (key == "chambershotdone" && n == 4 && v[3] < today)  // (today's: its card may be made again)
      std::erase_if(d->shots, [&](const auto &h) { return h.id == v[0] && h.title == v[1] && h.day == v[2]; });
    else if (key == "cup" && n == 2)
      d->cups.push_back({v[0], v[1]});
  }
  s_size = size, s_day = today, s_file = file;
  s_data = d;
  return s_data;
}

bool IsWoman(const PPCContext &in, u8 *base, u32 id) { return id < 512 && Call(in, base, __imp__sub_82A32DB8, id) != 0; }
bool CanWrestle(const PPCContext &in, u8 *base, u32 id) {
  return id < 373 && Call(in, base, __imp__sub_826D3218, id, 1) && !Call(in, base, __imp__sub_826CE440, id);
}
const char *EventName(u32 event) { return event == 1 ? "MONEY IN THE BANK" : "ELIMINATION CHAMBER"; }

// what goes with a match an entry was before: scenes, rivalry, WrestleMania build (as OpenChallenge)
void PlainEntry(const PPCContext &in, u8 *base, u32 entry) {
  bd::mem::store<u32>(entry + 8, 0);
  bd::mem::store<u32>(entry + 12, 0);
  for (const u32 bit : {1u, 4u, 5u, 8u})
    Call(in, base, __imp__sub_826D3D48, entry + 4, 2, bit, 0);
}

// ---- the qualifying matches the player chooses ---------------------------------------------------------------------

const char *QualifierWord() {
  static const Words5 kWord = {{"QUALIFYING MATCH", "MATCH DE QUALIFICATION", "QUALIFIKATIONSMATCH", "COMBATE CLASIFICATORIO",
                                "MATCH DI QUALIFICAZIONE"}};
  return kWord();
}

// a singles match to play, without a title, of two men or two women; its Superstars
bool SinglesOf(const PPCContext &in, u8 *base, u32 entry, u32 &a, u32 &b) {
  if (!entry || bd::mem::load<u8>(entry + 3) != 1 || bd::mem::load<u8>(entry + 2) != 2 ||
      Call(in, base, __imp__sub_826D4DC8, entry) || Call(in, base, __imp__sub_82A2FA18, bd::mem::load<u8>(entry)) == 1)
    return false;
  const CardMatch m = ReadCardMatch(in, base, entry);
  if (m.who.size() != 2 || m.sides.size() != 2)
    return false;
  a = bd::mem::load<u16>(entry + 16), b = bd::mem::load<u16>(entry + 28);
  return a < 512 && b < 512;
}

// the events a qualifying match may be for today: those whose PPV is still to come this year, with a match of that sex
std::vector<u32> QualEvents(const PPCContext &in, u8 *base, bool women) {
  std::vector<u32> out;
  const u32 u = UniverseBlock(in, base), today = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  for (u32 e = 1; u && e <= kEvents; ++e) {
    const u32 day = PpvDayFrom(u, kQualEvents[e].ppv, today);
    if (day != ~0u && day / 336 == today / 336 && day > today + 1 && (women ? SpecialCount(e, true) > 0 : SpecialCount(e, false)))
      out.push_back(e);
  }
  return out;
}

void SetQualifier(const PPCContext &in, u8 *base, u32 event, u32 a, u32 b) {
  const u32 day = UniverseDay(in, base), year = day / 336;
  std::vector<std::string> lines;
  bool first = true;
  for (const auto &q : Events(day)->quals)
    first = first && !(q.event == event && q.year == year);
  if (first) {
    lines.push_back(fmt::format("qualbegin {} {} {}", event, year, day));
    QueueNews(event, kNewsQualifying, a);
  }
  lines.push_back(fmt::format("qualifier {} {} {} {} {}", event, year, a, b, day));
  AppendStats(lines);
  BD_INFO("[univers] qualifiers: {} vs {} qualifies for event {} (the player's choice)", a, b, event);
}
void CancelQualifier(const PPCContext &in, u8 *base, u32 event, u32 a, u32 b) {
  const u32 day = UniverseDay(in, base);
  AppendStats({fmt::format("qualcancel {} {} {} {} {}", event, day / 336, a, b, day)});
  BD_INFO("[univers] qualifiers: {} vs {} is no more a qualifying match for event {}", a, b, event);
}

void QualifierRow(const PPCContext &, u8 *, u32) { g_card_redraw = true; }  // (the match's header again)

// who of the two may not: already in (512: nobody)
u32 AlreadyIn(const PPCContext &in, u8 *base, u32 event, std::initializer_list<u32> who) {
  const u32 day = UniverseDay(in, base);
  for (const auto &i : Events(day)->in)
    if (i.event == event && i.year == day / 336)
      for (const u32 id : who)
        if (i.id == id)
          return id;
  return kNobody;
}

void InformAlreadyIn(const PPCContext &in, u8 *base, u32 id, u32 event) {
  static const Words5 kText = {{"QUALIFYING MATCH\n{} has already qualified: {}.", "MATCH DE QUALIFICATION\n{} est déjà qualifié : {}.",
                                "QUALIFIKATIONSMATCH\n{} ist schon qualifiziert: {}.", "COMBATE CLASIFICATORIO\n{} ya está clasificado: {}.",
                                "MATCH DI QUALIFICAZIONE\n{} è già qualificato: {}."}};
  Inform(in, base, fmt::format(fmt::runtime(kText()), NameOf(in, base, id), EventName(event)));
}

// the two chosen by the player take the match's places
void PickQualifier(const PPCContext &in, u8 *base, u32 match, u32 event, u32 first) {
  static const Words5 kFirst = {{"QUALIFYING MATCH\nThe first Superstar?", "MATCH DE QUALIFICATION\nLa première Superstar ?",
                                 "QUALIFIKATIONSMATCH\nDer erste Superstar?", "COMBATE CLASIFICATORIO\n¿La primera Superstar?",
                                 "MATCH DI QUALIFICAZIONE\nLa prima Superstar?"}};
  static const Words5 kSecond = {{"QUALIFYING MATCH\n{} against?", "MATCH DE QUALIFICATION\n{} contre ?",
                                  "QUALIFIKATIONSMATCH\n{} gegen?", "COMBATE CLASIFICATORIO\n¿{} contra?",
                                  "MATCH DI QUALIFICAZIONE\n{} contro?"}};
  const std::set<u32> busy = OthersToday(in, base, match);
  const u32 day = UniverseDay(in, base);
  std::set<u32> qualified;
  for (const auto &i : Events(day)->in)
    if (i.event == event && i.year == day / 336)
      qualified.insert(i.id);
  const bool men = SpecialCount(event, false) != 0, women = SpecialCount(event, true) > 0;
  std::vector<std::pair<std::string, u32>> list;
  for (u32 id = 0; id < 373; ++id) {
    if (id == first || busy.count(id) || qualified.count(id) || !CanWrestle(in, base, id))
      continue;
    const bool w = IsWoman(in, base, id);
    if (first < 512 ? w != IsWoman(in, base, first) : !(w ? women : men))
      continue;
    list.push_back({NameOf(in, base, id), id});
  }
  AskSuperstar(in, base, first < 512 ? fmt::format(fmt::runtime(kSecond()), NameOf(in, base, first)) : std::string(kFirst()), list,
               [match, event, first](const PPCContext &in, u8 *base, u32 id) {
                 if (first >= 512) {
                   PickQualifier(in, base, match, event, id);
                   return;
                 }
                 const u32 entry = MysteryEntry(in, base, match);
                 u32 a = 512, b = 512;
                 if (!SinglesOf(in, base, entry, a, b))
                   return;
                 if (const u32 was = PendingQualifier(a, b, UniverseDay(in, base) / 336))
                   CancelQualifier(in, base, was, a, b);
                 PlainEntry(in, base, entry);
                 if (bd::mem::load<u8>(entry + 6) == kContenderHeader)
                   bd::mem::store<u8>(entry + 6, u8(match + 1));
                 bd::mem::store<u16>(entry + 16, u16(first));
                 bd::mem::store<u16>(entry + 28, u16(id));
                 for (const u32 at : {entry + 16, entry + 28})
                   bd::mem::store<u8>(at + 6, u8(bd::mem::load<u8>(at + 6) & ~1u));
                 SetQualifier(in, base, event, first, id);
                 g_card_redraw = true;
               });
}
}  // namespace

bool EventsOn() { return Enabled() && REXCVAR_GET(wwe12_universe_events); }
bool QualifiersOn() { return EventsOn() || (Enabled() && REXCVAR_GET(wwe12_universe_qualifiers)); }

u32 QualifierOf(u32 a, u32 b, u32 year, u32 today) {
  for (const auto &q : Events(today)->quals)
    if (!q.done && q.year == year && (today == ~0u || q.day + 8 >= today) && ((q.a == a && q.b == b) || (q.a == b && q.b == a)))
      return q.event;
  return 0;
}

// the edited match of the card (EDIT > SAVE): its qualifying match follows its Superstars
EditedQualifier QualifierBefore(const PPCContext &in, u8 *base, u32 match) {
  EditedQualifier q;
  const u32 entry = EventsOn() ? MysteryEntry(in, base, match) : 0, day = UniverseDay(in, base);
  if (entry && SinglesOf(in, base, entry, q.a, q.b))
    q.event = QualifierOf(q.a, q.b, day / 336, day);
  return q;
}
void QualifierEdited(const PPCContext &in, u8 *base, u32 match, const EditedQualifier &was) {
  if (!was.event)
    return;
  const u32 entry = MysteryEntry(in, base, match);
  u32 a = 512, b = 512;
  const bool singles = SinglesOf(in, base, entry, a, b) && IsWoman(in, base, a) == IsWoman(in, base, b);
  if (singles && ((a == was.a && b == was.b) || (a == was.b && b == was.a)))
    return;
  CancelQualifier(in, base, was.event, was.a, was.b);
  if (singles && AlreadyIn(in, base, was.event, {a, b}) >= 512)
    SetQualifier(in, base, was.event, a, b);
}

// ---- a mystery Superstar drawn at random (2.2, a player's wish, issue #111) ------------------------------------------
//
// MATCH OPTIONS > MYSTERY > "RANDOM: ???": the place chosen goes to a Superstar of the same brand and sex who is not on
// today's card (both halves of a big PPV), marked "???" (the place's +6), and no box of ours tells his name. Not on a
// title or a #1 contender's match, a qualifying match, nor a match of a story or of the road to WrestleMania.
bool RandomMysteryFits(const PPCContext &in, u8 *base, u32 match) {
  const u32 entry = MysteryEntry(in, base, match);
  if (!entry)
    return false;
  u32 a = 512, b = 512;
  const u32 day = UniverseDay(in, base);
  const char *no = bd::mem::load<u8>(entry + 3) != 1 ? "played"
                   : Call(in, base, __imp__sub_826D4DC8, entry) ? "title"
                   : Call(in, base, __imp__sub_82A2FA18, bd::mem::load<u8>(entry)) == 1 ? "Royal Rumble"
                   : bd::mem::load<u8>(entry + 6) == kContenderHeader ? "#1 contender"
                   : StoryMatch(entry) ? "story"
                   : bd::mem::load<u8>(entry + 4) & 0x30 ? "WrestleMania"  // (bits 4 and 5: sub_826D4E68)
                   : SinglesOf(in, base, entry, a, b) && QualifierOf(a, b, day / 336, day) ? "qualifying match"
                   : nullptr;
  if (no)
    BD_INFO("[univers] random mystery: not on card match {} ({})", match, no);
  return !no;
}
bool RandomMystery(u32 id, u32 today) {
  std::istringstream f = LiveStats(today);
  std::string line;
  const std::string is = fmt::format("mystrand {} {}", id, today);
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line == is)
      return true;
  }
  return false;
}
void DrawRandomMystery(const PPCContext &in, u8 *base, u32 match, u32 place) {
  static const Words5 kNobodyFree = {{"MYSTERY\nNo other Superstar of this brand is free today.",
                                      "MYSTÈRE\nAucune autre Superstar de cette marque n'est libre aujourd'hui.",
                                      "GEHEIM\nHeute ist kein anderer Superstar dieser Marke frei.",
                                      "MISTERIO\nHoy no hay otra Superstar de esta marca libre.",
                                      "MISTERO\nOggi nessun'altra Superstar di questo brand è libera."}};
  const u32 entry = MysteryEntry(in, base, match);
  if (!entry || !RandomMysteryFits(in, base, match) || place >= std::min<u32>(bd::mem::load<u8>(entry + 2), 6))
    return;
  const u32 at = entry + 16 + 12 * place, old = bd::mem::load<u16>(at);
  if (old >= 512)
    return;
  std::set<u32> busy = OthersToday(in, base, match);
  for (const u32 id : ReadCardMatch(in, base, entry).who)
    busy.insert(id);
  {
    std::lock_guard<std::mutex> lock(g_big_lock);
    if (const BigCard *c = BigToday(UniverseBlock(in, base)))
      busy.merge(HalfPeople(c->other));
  }
  const bool woman = IsWoman(in, base, old);
  const u32 brand = Call(in, base, __imp__sub_826D2B50, old);
  std::vector<u32> free;
  for (u32 id = 0; id < 373; ++id)
    if (!busy.count(id) && CanWrestle(in, base, id) && Call(in, base, __imp__sub_826D2B50, id) == brand &&
        IsWoman(in, base, id) == woman)
      free.push_back(id);
  if (free.empty()) {
    Inform(in, base, kNobodyFree());
    return;
  }
  const u32 id = free[ChaosRand(u32(free.size()))], day = UniverseDay(in, base);
  PlainEntry(in, base, entry);
  bd::mem::store<u16>(at, u16(id));
  bd::mem::store<u8>(at + 6, u8(bd::mem::load<u8>(at + 6) | 1));
  AppendStats({fmt::format("mystrand {} {}", id, day)});
  g_card_redraw = true;
  BD_INFO("[univers] random mystery: card match {} place {}: {} replaces {} ({} could)", match, place, id, old, free.size());
}
void RandomMysteryMenu(const PPCContext &in, u8 *base, u32 match) {
  static const Words5 kWho = {{"RANDOM MYSTERY\nWhose place will the mystery Superstar take?",
                               "MYSTÈRE ALÉATOIRE\nQui la Superstar mystère va-t-elle remplacer ?",
                               "ZUFÄLLIGES GEHEIMNIS\nWen ersetzt der geheime Superstar?",
                               "MISTERIO ALEATORIO\n¿A quién sustituirá la Superstar misteriosa?",
                               "MISTERO CASUALE\nChi verrà sostituito dalla Superstar misteriosa?"}};
  const u32 entry = MysteryEntry(in, base, match), day = UniverseDay(in, base);
  if (!entry)
    return;
  std::vector<std::string> lines;
  for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(entry + 2), 6); ++p) {
    const u32 at = entry + 16 + 12 * p, id = bd::mem::load<u16>(at);
    lines.push_back((bd::mem::load<u8>(at + 6) & 1) && RandomMystery(id, day) ? std::string("???") : NameOf(in, base, id));
  }
  const size_t places = lines.size();
  lines.push_back(BackWord());
  Choose(in, base, kWho(), lines, [match, places](const PPCContext &in, u8 *base, size_t k) {
    if (k < places)
      DrawRandomMystery(in, base, match, u32(k));
  });
}

// MATCH OPTIONS > QUALIFYING MATCH
bool QualifierFits(const PPCContext &in, u8 *base, u32 match) {
  u32 a = 512, b = 512;
  return EventsOn() && SinglesOf(in, base, MysteryEntry(in, base, match), a, b) &&
         (!QualEvents(in, base, false).empty() || !QualEvents(in, base, true).empty());
}
std::string QualifierMenuLine(const PPCContext &in, u8 *base, u32 match) {
  u32 a = 512, b = 512;
  const u32 day = UniverseDay(in, base);
  const u32 e = SinglesOf(in, base, MysteryEntry(in, base, match), a, b) ? QualifierOf(a, b, day / 336, day) : 0;
  return std::string(QualifierWord()) + ": " + (e ? EventName(e) : MatchOptionsWord(4));
}
void QualifierMenu(const PPCContext &in, u8 *base, u32 match) {
  static const Words5 kAsk = {{"QUALIFYING MATCH\nFor which event?", "MATCH DE QUALIFICATION\nPour quel événement ?",
                               "QUALIFIKATIONSMATCH\nFür welches Event?", "COMBATE CLASIFICATORIO\n¿Para qué evento?",
                               "MATCH DI QUALIFICAZIONE\nPer quale evento?"}};
  std::vector<u32> events = QualEvents(in, base, false);
  for (const u32 e : QualEvents(in, base, true))
    if (std::find(events.begin(), events.end(), e) == events.end())
      events.push_back(e);
  std::vector<std::string> lines;
  for (const u32 e : events)
    lines.push_back(EventName(e));
  lines.push_back(MatchOptionsWord(4));  // (none)
  Choose(in, base, kAsk(), lines, [match, events](const PPCContext &in, u8 *base, size_t k) {
    u32 a = 512, b = 512;
    if (!SinglesOf(in, base, MysteryEntry(in, base, match), a, b))
      return;
    const u32 day = UniverseDay(in, base), was = QualifierOf(a, b, day / 336, day);
    if (k >= events.size()) {
      if (was)
        CancelQualifier(in, base, was, a, b), QualifierRow(in, base, match);
      return;
    }
    static const Words5 kWho = {{"CHOOSE THE SUPERSTARS", "CHOISIR LES SUPERSTARS", "SUPERSTARS WÄHLEN", "ELEGIR SUPERSTARS",
                                 "SCEGLI LE SUPERSTAR"}};
    const u32 event = events[k];
    Choose(in, base, std::string(QualifierWord()) + "\n" + EventName(event),
           {NameOf(in, base, a) + " VS " + NameOf(in, base, b), kWho(), BackWord()},
           [match, event, a, b](const PPCContext &in, u8 *base, size_t k) {
             if (k == 1)
               PickQualifier(in, base, match, event, kNobody);
             if (k != 0)
               return;
             if (const u32 in_already = AlreadyIn(in, base, event, {a, b}); in_already < 512) {
               InformAlreadyIn(in, base, in_already, event);
               return;
             }
             const bool w = IsWoman(in, base, a);
             if (w != IsWoman(in, base, b) || (w ? SpecialCount(event, true) <= 0 : SpecialCount(event, false) == 0)) {
               static const Words5 kNo = {{"QUALIFYING MATCH\nNo match of this event for these two.",
                                           "MATCH DE QUALIFICATION\nAucun match de cet événement pour ces deux-là.",
                                           "QUALIFIKATIONSMATCH\nKein Match dieses Events für diese beiden.",
                                           "COMBATE CLASIFICATORIO\nNo hay combate de este evento para estos dos.",
                                           "MATCH DI QUALIFICAZIONE\nNessun incontro di questo evento per questi due."}};
               Inform(in, base, kNo());
               return;
             }
             const u32 day = UniverseDay(in, base), was = QualifierOf(a, b, day / 336, day);
             if (was == event)
               return;
             if (was)
               CancelQualifier(in, base, was, a, b);
             SetQualifier(in, base, event, a, b);
             QualifierRow(in, base, match);
           });
  });
}

// ---- the ENCYCLOPEDIA's page: who is in ----------------------------------------------------------------------------

std::string QualifiersPageName() {
  static const Words5 kName = {{"QUALIFYING MATCHES", "QUALIFICATIONS", "QUALIFIKATIONEN", "CLASIFICACIONES", "QUALIFICAZIONI"}};
  return kName();
}
void BuildQualifiers(const PPCContext &in, u8 *base) {
  static const Words5 kIn = {{"QUALIFIED", "QUALIFIÉ", "QUALIFIZIERT", "CLASIFICADO", "QUALIFICATO"}};
  static const Words5 kOut = {{"OUT", "ÉLIMINÉ", "RAUS", "ELIMINADO", "ELIMINATO"}};
  static const Words5 kToCome = {{"TO COME", "À VENIR", "BEVORSTEHEND", "PENDIENTE", "IN ARRIVO"}};
  static const Words5 kNone = {{"NO QUALIFYING MATCH YET", "PAS ENCORE DE QUALIFICATION", "NOCH KEINE QUALIFIKATION",
                                "AÚN NO HAY CLASIFICACIONES", "ANCORA NESSUNA QUALIFICAZIONE"}};
  static const Words5 kWhere = {{"MATCH CARDS, THEN LB: QUALIFYING MATCH", "CARTE DES MATCHS, PUIS LB : MATCH DE QUALIFICATION",
                                 "MATCH CARDS, DANN LB: QUALIFIKATIONSMATCH", "MATCH CARDS, LUEGO LB: COMBATE CLASIFICATORIO",
                                 "MATCH CARDS, POI LB: MATCH DI QUALIFICAZIONE"}};
  static const Words5 kPlaces = {{"{} QUALIFIED", "{} QUALIFIÉS", "{} QUALIFIZIERT", "{} CLASIFICADOS", "{} QUALIFICATI"}};
  auto &t = g_pages.table;
  g_pages.subtitle = QualifiersPageName();
  const u32 u = UniverseBlock(in, base), now = u ? bd::mem::load<u32>(u + kUniverseDay) : 0, year = now / 336;
  const auto d = Events(now);
  for (u32 e = 1; u && e <= kEvents; ++e) {
    while (t.size() % kTableRows)  // (each event on its own pages)
      t.push_back({"", ""});
    const size_t page = t.size() / kTableRows;
    u32 count = 0;
    std::vector<std::pair<std::string, std::string>> rows[2];  // men, women
    std::set<u32> in_it;
    for (const auto &i : d->in)
      if (i.event == e && i.year == year && in_it.insert(i.id).second) {
        rows[IsWoman(in, base, i.id)].push_back({NameOf(in, base, i.id), kIn()});
        ++count;
      }
    for (const auto &q : d->quals)
      if (q.event == e && q.year == year && !q.done && q.day + 8 >= now)
        rows[IsWoman(in, base, q.a)].push_back({NameOf(in, base, q.a) + "  VS  " + NameOf(in, base, q.b), kToCome()});
    std::set<u32> out;
    for (const auto &q : d->quals)
      for (const u32 id : {q.a, q.b})
        if (q.event == e && q.year == year && q.done && !in_it.count(id) && out.insert(id).second)
          rows[IsWoman(in, base, id)].push_back({NameOf(in, base, id), kOut()});
    const std::string when = PpvWhen(in, base, u, kQualEvents[e].ppv);
    if (!ArtOn())
      t.push_back({std::string(EventName(e)) + "  -  " + when, "", true});
    for (const auto &sex : rows)
      for (const auto &[label, value] : sex)
        t.push_back({label, value});
    if (rows[0].empty() && rows[1].empty()) {
      t.push_back({kNone(), ""});
      if (EventsOn())
        t.push_back({kWhere(), ""});
    }
    if (ArtOn()) {
      hist::Item item{EventName(e), fmt::format(fmt::runtime(kPlaces()), count), when};
      item.show = kQualEvents[e].ppv;
      for (size_t p = page; p * kTableRows < t.size(); ++p)
        g_pages.art[p] = {false, {item}};
    }
  }
}

// ---- a cash-in before a match, or in it ----------------------------------------------------------------------------

REX_EXTERN(__imp__sub_826D4888);  // a card entry: cleared (entry, 0)
REX_EXTERN(__imp__sub_826D47F8);  // a place of a card entry (12 bytes): cleared
REX_EXTERN(__imp__sub_826D4A90);  // a card entry: write place n (entry, n, place)

namespace {
struct CashChoice {
  u32 holder, title, champion;
};
bool HoldsBriefcase(const PPCContext &, u8 *, u32 u, u32 id) {
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  if (bd::mem::load<u16>(u + kBriefcaseHolder) == id)
    return true;
  const auto &men = BriefcaseHolders(day);
  const auto women = WomenHolders(day);
  return std::find(men.begin(), men.end(), id) != men.end() || std::find(women.begin(), women.end(), id) != women.end();
}
// the titles a holder may cash in on, held by one of these (as HolderMayCashIn)
std::vector<CashChoice> CashChoices(const PPCContext &in, u8 *base, u32 u, const std::vector<u32> &who) {
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  std::vector<u32> holders;
  const auto add = [&](u32 id) {
    if (id < 512 && std::find(holders.begin(), holders.end(), id) == holders.end())
      holders.push_back(id);
  };
  add(bd::mem::load<u16>(u + kBriefcaseHolder));
  for (const u32 id : BriefcaseHolders(day))
    add(id);
  for (const u32 id : WomenHolders(day))
    add(id);
  std::vector<CashChoice> out;
  for (const u32 id : holders) {
    if (!CanWrestle(in, base, id) || std::find(who.begin(), who.end(), id) != who.end())
      continue;
    const bool w = IsWoman(in, base, id);
    for (u32 t = 0; t < 23; ++t) {
      const u32 champion = TitleHolder(t, 0);
      const bool world = t == 0 || t == 1 || t == 4 || t == 5;
      if (champion >= 512 || std::find(who.begin(), who.end(), champion) == who.end() || (!w && !world && !CashInAll()) ||
          IsWoman(in, base, champion) != w || Call(in, base, __imp__sub_82A39CE8, t) ||
          !Call(in, base, __imp__sub_82A39EF8, id, t, 1) || !TitleOnShows(u, t))
        continue;
      out.push_back({id, t, champion});
      break;  // (the first title, as the game)
    }
  }
  return out;
}

// the briefcase is used: its lines, the news, the game's own holder
void UseBriefcase(const PPCContext &in, u8 *base, u32 u, u32 id, bool won, u32 day) {
  AppendStats({fmt::format("{} {} {}", IsWoman(in, base, id) ? "wmitbclear" : "mitbclear", id, day),
               fmt::format("cashin {} {} {}", id, won ? 1 : 0, day)});
  g_mitb_dirty = g_women_dirty = true;
  if (bd::mem::load<u16>(u + kBriefcaseHolder) == id) {
    bd::mem::store<u16>(u + kBriefcaseHolder, kNobody);
    bd::mem::store<u8>(u + kBriefcaseHolder + 2, 0);
  }
  CashInNews(id, won);
  FillGameHolder(u);
}

const char *CashWord() {
  static const Words5 kWord = {{"CASH IN", "ENCAISSER LA MALLETTE", "KOFFER EINLÖSEN", "CANJEAR EL MALETÍN", "INCASSARE LA VALIGETTA"}};
  return kWord();
}

// a title match, champion against holder, added before this one (the card's 8 places: the last must be free)
bool CashInBefore(const PPCContext &ctx, u8 *base, u32 match, const CashChoice &c) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  const u32 list = MysteryEntry(in, base, 0), place = in.r1.u32 + 0x200;
  if (!list || match >= 7 || bd::mem::load<u8>(list + 7 * 104 + 2))
    return false;
  for (u32 k = 7; k > match; --k) {
    std::memcpy(bd::mem::at<u8>(list + k * 104), bd::mem::at<u8>(list + (k - 1) * 104), 104);
    if (const u8 h = bd::mem::load<u8>(list + k * 104 + 6); h >= 1 && h <= 8)  // (its MATCH #n)
      bd::mem::store<u8>(list + k * 104 + 6, u8(k + 1));
  }
  const u32 entry = list + match * 104;
  Call(in, base, __imp__sub_826D4888, entry, 0);  // (then as the game's own cash-in match, sub_826EB3B0)
  bd::mem::store<u8>(entry, 0);
  bd::mem::store<u8>(entry + 1, u8(c.title));
  bd::mem::store<u8>(entry + 2, 2);
  bd::mem::store<u8>(entry + 3, 1);
  Call(in, base, __imp__sub_826D4DD8, entry, 1);
  bd::mem::store<u8>(entry + 6, 27);
  bd::mem::store<u8>(entry + 7, 0);
  for (u32 p = 0; p < 2; ++p) {
    Call(in, base, __imp__sub_826D47F8, place);
    bd::mem::store<u16>(place, u16(p ? c.holder : c.champion));
    bd::mem::store<u8>(place + 2, 0);
    bd::mem::store<u8>(place + 3, u8(p));
    bd::mem::store<u8>(place + 4, 0xFF);
    bd::mem::store<u8>(place + 5, 0);
    Call(in, base, __imp__sub_826D4A90, entry, p, place);
  }
  return true;
}
// the holder joins the champion's title match: a Triple Threat
bool CashInTriple(const PPCContext &in, u8 *base, u32 match, const CashChoice &c) {
  const u32 entry = MysteryEntry(in, base, match);
  if (!entry)
    return false;
  const CardMatch m = ReadCardMatch(in, base, entry);
  if (m.title != c.title || m.who.size() != 2 || m.sides.size() != 2 || bd::mem::load<u8>(entry + 2) != 2)
    return false;
  PlainEntry(in, base, entry);
  bd::mem::store<u8>(entry, 13);
  bd::mem::store<u8>(entry + 2, 3);
  std::memcpy(bd::mem::at<u8>(entry + 40), bd::mem::at<u8>(entry + 28), 12);
  bd::mem::store<u16>(entry + 40, u16(c.holder));
  bd::mem::store<u8>(entry + 43, u8(m.sides.count(2) ? (m.sides.count(1) ? 0 : 1) : 2));
  bd::mem::store<u8>(entry + 45, 0);
  bd::mem::store<u8>(entry + 46, 0);
  return true;
}

}  // namespace

// ---- a cash-in during the match ------------------------------------------------------------------------------------
//
// The card's match becomes a Triple Threat as above ("cashlate <holder> <title> <how> <its type before> <day>"), but its
// third place is set up as a waiting entrant (kind 3, as the game does for an interferer - sub_826C1578 - and for the
// Elimination Chamber's pods): he is out of sight, out of the match. The task sub_823FA310 walks a waiting entrant in
// once the match clock passes his entry time (his participant's record + 36, in seconds; 0: never), in any match. Then
// he is made one of the fighters (role 0). Before that, a fall between the two others ends the match (the judge
// sub_82263440 counts those whose +998 is 0); then the card's entry is made one on one again before the game notes the
// result: he keeps his briefcase and has no loss.
REX_EXTERN(__imp__sub_82257EB0);  // the match clock (frames)
REX_EXTERN(__imp__sub_8267CD30);  // a participant's record from its number
namespace {
struct LateCash {
  bool armed = false, started = false, called = false, in = false, told = false;
  u32 holder = kNobody, champion = kNobody, how = 0, type = 0, clock = 0, place = 0, champion_place = 0, team = 2;
  int at = 0, called_at = 0;
};
LateCash g_late;  // (game thread)
std::atomic<bool> g_late_asked{false};
std::atomic<int64_t> g_late_waits_ms{0};  // he is waiting: the last match frame that saw it (the pad's hook)
int64_t LateNow() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
u32 LateActor(u32 i) { return bd::mem::try_load<u32>(0x8317B770 + i * 4); }
u32 LatePart(const PPCContext &in, u8 *base, u32 actor) {  // his participant's record
  const u32 slot = actor ? bd::mem::try_load<u32>(actor + 3464) : 43;
  return slot < 43 ? Call(in, base, __imp__sub_8267CD30, slot) : 0;
}
bool LateDown(u32 actor) {  // on the mat (the motions' numbers: wwe12_iquit.cpp's Down)
  const u32 st = actor ? bd::mem::try_load<u32>(actor + 680) : 0;
  const u32 a = st ? bd::mem::try_load<u16>(st) : 0xFFFF;
  return a <= 30 || (a >= 440 && a <= 480);
}
std::string LateActors() {
  std::string all;
  for (u32 i = 0; i < 6; ++i)
    if (const u32 a = LateActor(i))
      all += fmt::format(" {}:state {} lost {} team {} role {} entered {}", i, bd::mem::try_load<u8>(a + 998), bd::mem::try_load<u8>(a + 999),
                         int32_t(bd::mem::try_load<u32>(a + 2508)), bd::mem::try_load<u32>(a + 3428), bd::mem::try_load<u32>(a + 3140));
  return all;
}
const EventData::Late *LatePlan(u32 day, u32 holder) {
  static std::shared_ptr<const EventData> s_keep;
  s_keep = Events(day);
  for (auto it = s_keep->lates.rbegin(); it != s_keep->lates.rend(); ++it)
    if (it->id == holder && (it->day == day || (it->day + 1 == day && it->day % 7 == 5)))
      return it->how < 2 ? &*it : nullptr;  // (2: from the start, chosen after)
  return nullptr;
}
}  // namespace

// a place's kind set in the match's setup (wwe12_sref.cpp's hook of sub_82A36150): the holder waits
uint32_t Wwe12UniverseCashKind(const PPCContext &in, uint8_t *base, uint32_t setup, uint32_t place, uint32_t kind) {
  if (!EventsOn() || place >= 6 || bd::mem::try_load<u32>(kInUniverseFlag) != 1)
    return kind;
  if (place == 0)
    g_late = {};
  const u32 u = UniverseBlock(in, base), id = bd::mem::try_load<u32>(setup + 724 + place * 2244);
  if (!u || id >= 512 || kind != 0)
    return kind;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  if (place != 2 || !HoldsBriefcase(in, base, u, id))
    return kind;
  const EventData::Late *p = LatePlan(day, id);
  if (!p)
    return kind;
  const u32 champion = TitleHolder(p->title, 0);
  g_late.champion_place = 6;
  for (u32 k = 0; k < 2; ++k)
    if (bd::mem::try_load<u32>(setup + 724 + k * 2244) == champion)
      g_late.champion_place = k;
  if (g_late.champion_place > 1)
    return kind;  // (another match of his today)
  g_late.armed = true;
  g_late.holder = id, g_late.champion = champion, g_late.how = p->how, g_late.type = p->type, g_late.place = place;
  g_late.at = 45 + int(ChaosRand(75));
  g_late_asked = false;
  BD_INFO("[univers] cash-in during the match: {} waits in place {} (champion {} in place {}, {})", id, place, champion,
          g_late.champion_place, p->how ? fmt::format("by surprise from {} s", g_late.at) : std::string("LB + BACK"));
  return 3;
}

// the pads (wwe12_match_modes.cpp's XInputGetState hook): LB + BACK while he waits; what the game must not see
uint16_t Wwe12UniverseCashPad(uint32_t user, uint16_t buttons) {
  static std::atomic<u16> s_was[4];
  if (user >= 4 || LateNow() - g_late_waits_ms.load() > 250)
    return 0;
  const bool both = (buttons & 0x0120) == 0x0120;
  if (both && (s_was[user].exchange(buttons) & 0x0120) != 0x0120)
    g_late_asked = true;
  if (!both)
    s_was[user] = buttons;
  return both ? 0x0120 : 0;
}

// each match frame (wwe12_match_modes.cpp)
void Wwe12UniverseCashTick(const PPCContext &ctx, uint8_t *base) {
  if (!g_late.armed || bd::mem::try_load<u32>(0x8317B7BC) != 1)
    return;
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x400) & ~0xFu;
  const u32 clock = Call(in, base, __imp__sub_82257EB0, 0);
  if (g_late.started && clock == g_late.clock)
    return;  // (called from every Superstar's update: once a frame)
  const u32 a = LateActor(g_late.place), fps = bd::mem::try_load<u32>(0x8324CE30);
  const int secs = int(clock / (fps >= 10 && fps <= 120 ? fps : 60));
  if (!g_late.started || clock < g_late.clock) {  // (the start, a REMATCH)
    g_late.started = true;
    g_late.called = g_late.in = g_late.told = false;
    g_late_asked = false;
    // (he must not come by himself: outside a gauntlet the task only looks at his role and his entry time; and out of
    // the match, the judge counts those whose +998 is 0)
    const u32 part = LatePart(in, base, a);
    BD_INFO("[univers] cash-in during the match: rule {}, entry time {}, start:{}", bd::mem::try_load<u8>(0x8317C850),
            part ? int(int16_t(bd::mem::try_load<u16>(part + 36))) : -999, LateActors());
    if (part && bd::mem::try_load<u32>(a + 3428) == 3 && bd::mem::try_load<u32>(a + 3140) == 0) {
      g_late.team = bd::mem::try_load<u32>(a + 2508);
      bd::mem::store<u16>(part + 36, 0);
      if (bd::mem::try_load<u8>(a + 998) == 0)
        bd::mem::store<u8>(a + 998, 1);
    }
  }
  g_late.clock = clock;
  if (!a)
    return;
  if (g_late.in) {
    if (!g_late.told && secs >= g_late.called_at + 8) {
      g_late.told = true;
      BD_INFO("[univers] cash-in during the match: {} s:{}", secs, LateActors());
    }
    return;
  }
  // (over already: a fall between the two others)
  for (u32 i = 0; i < 2; ++i)
    if (const u32 o = LateActor(i); !g_late.called && (!o || bd::mem::try_load<u8>(o + 999) != 0))
      return;
  if (!g_late.called) {
    if (bd::mem::try_load<u32>(a + 3428) != 3)
      return;  // (not a waiting entrant)
    if (bd::mem::try_load<u32>(a + 3140) != 0) {  // (in by himself all the same: made a fighter at the next frame)
      g_late.called = true;
      g_late.called_at = secs;
      return;
    }
    g_late_waits_ms = LateNow();
    const bool now = g_late.how ? secs >= g_late.at && (LateDown(LateActor(g_late.champion_place)) || secs >= g_late.at + 90)
                                : g_late_asked.exchange(false) && secs >= 3;
    if (!now)
      return;
    const u32 part = LatePart(in, base, a);
    if (!part)
      return;
    BD_INFO("[univers] cash-in during the match: {} s, {} is called (entry time {} -> 1):{}", secs, g_late.holder,
            int16_t(bd::mem::try_load<u16>(part + 36)), LateActors());
    bd::mem::store<u16>(part + 36, 1);
    g_late.called = true;
    g_late.called_at = secs;
    return;
  }
  if (bd::mem::try_load<u32>(a + 3140) != 0) {
    // the entry task took him (sub_82386168): outside a Royal Rumble he is a run-in (+998 3, +2205 1: sub_8297B8C0 makes
    // him leave again, "lost"), his team not put back. A fighter as the others, as the Rumble's entrants are made
    const std::string was = LateActors();
    bd::mem::store<u8>(a + 998, 0);
    bd::mem::store<u32>(a + 3428, 0);
    bd::mem::store<u8>(a + 2205, 0);
    bd::mem::store<u8>(a + 2206, 0);
    bd::mem::store<u32>(a + 2508, g_late.team);
    BD_INFO("[univers] cash-in during the match: the game's run-in:{}", was);
    g_late.in = true;
    BD_INFO("[univers] cash-in during the match: {} s, {} is in the match:{}", secs, g_late.holder, LateActors());
  } else if (!g_late.told && secs >= g_late.called_at + 10) {
    g_late.told = true;
    BD_WARN("[univers] cash-in during the match: {} s, {} didn't come:{}", secs, g_late.holder, LateActors());
  }
}

// the match's result, before anything is noted: he never came, the match was one on one
void LateCashResult(const PPCContext &in, u8 *base, u32 record, u32 winner) {
  const LateCash was = std::exchange(g_late, LateCash{});
  if (!was.armed || !was.started || was.in || winner == 2 || bd::mem::load<u8>(record + 2) != 3 ||
      bd::mem::load<u16>(record + 40) != was.holder)
    return;
  Call(in, base, __imp__sub_826D47F8, record + 40);
  bd::mem::store<u8>(record + 2, 2);
  bd::mem::store<u8>(record, u8(was.type));
  BD_INFO("[univers] cash-in during the match: {} didn't come in, his briefcase is kept (match type {} again)", was.holder, was.type);
}

namespace {
void CashInOn(const PPCContext &in, u8 *base, u32 match, const CashChoice &c) {
  static const Words5 kAsk = {{"CASH IN\n{} against {} for the {}.", "ENCAISSER LA MALLETTE\n{} contre {} pour le titre {}.",
                               "KOFFER EINLÖSEN\n{} gegen {} um den Titel {}.", "CANJEAR EL MALETÍN\n{} contra {} por el {}.",
                               "INCASSARE LA VALIGETTA\n{} contro {} per il {}."}};
  static const Words5 kBefore = {{"BEFORE THIS MATCH", "AVANT CE MATCH", "VOR DIESEM MATCH", "ANTES DE ESTE COMBATE",
                                  "PRIMA DI QUESTO INCONTRO"}};
  static const Words5 kTriple = {{"FROM THE START: TRIPLE THREAT", "DÈS LE DÉBUT : TRIPLE THREAT", "VON BEGINN AN: TRIPLE THREAT",
                                  "DESDE EL INICIO: TRIPLE THREAT", "DALL'INIZIO: TRIPLE THREAT"}};
  static const Words5 kPress = {{"DURING THE MATCH: LB + BACK", "PENDANT LE MATCH : LB + BACK", "WÄHREND DES MATCHES: LB + BACK",
                                 "DURANTE EL COMBATE: LB + BACK", "DURANTE L'INCONTRO: LB + BACK"}};
  static const Words5 kSurprise = {{"DURING THE MATCH: BY SURPRISE", "PENDANT LE MATCH : PAR SURPRISE", "WÄHREND DES MATCHES: ÜBERRASCHEND",
                                    "DURANTE EL COMBATE: POR SORPRESA", "DURANTE L'INCONTRO: A SORPRESA"}};
  const u32 entry = MysteryEntry(in, base, match);
  const CardMatch m = entry ? ReadCardMatch(in, base, entry) : CardMatch{};
  const bool triple = m.title == c.title && m.who.size() == 2 && m.sides.size() == 2;
  std::vector<std::string> lines{kBefore()};
  if (triple)
    lines.insert(lines.end(), {kTriple(), kPress(), kSurprise()});
  lines.push_back(BackWord());
  Choose(in, base,
         fmt::format(fmt::runtime(kAsk()), NameOf(in, base, c.holder), NameOf(in, base, c.champion), TitleName(in, base, c.title)), lines,
         [match, c, triple](const PPCContext &in, u8 *base, size_t k) {
           if (k > (triple ? 3u : 0u))
             return;
           const u32 type = bd::mem::try_load<u8>(MysteryEntry(in, base, match));  // (before it is a Triple Threat)
           if (!(k ? CashInTriple(in, base, match, c) : CashInBefore(in, base, match, c))) {
             static const Words5 kFull = {{"CASH IN\nThe card is full: no room for one more match.",
                                           "ENCAISSER LA MALLETTE\nLa carte est pleine : pas de place pour un match de plus.",
                                           "KOFFER EINLÖSEN\nDie Card ist voll: kein Platz für ein weiteres Match.",
                                           "CANJEAR EL MALETÍN\nEl cartel está lleno: no cabe otro combate.",
                                           "INCASSARE LA VALIGETTA\nLa card è piena: non c'è posto per un altro incontro."}};
             Inform(in, base, kFull());
             return;
           }
           AppendStats({fmt::format("cashplan {} {} {}", c.holder, c.title, UniverseDay(in, base))});
           if (k)
             AppendStats({fmt::format("cashlate {} {} {} {} {}", c.holder, c.title, k == 1 ? 2 : k == 3 ? 1 : 0, type, UniverseDay(in, base))});
           g_card_redraw = true;
           BD_INFO("[univers] cash-in: {} cashes in on {} (title {}) {} card match {}", c.holder, c.champion, c.title,
                   k > 1 ? "during" : k ? "in" : "before", match);
         });
}

// today's cash-in put on the card, in this match: its holder (512: none)
u32 PlannedCash(const PPCContext &in, u8 *base, const CardMatch &m, u32 day) {
  if (m.title >= 23 || !EventsOn())
    return kNobody;
  const u32 u = UniverseBlock(in, base);
  for (const auto &p : Events(day)->plans)
    if (p.title == m.title && (p.day == day || (p.day + 1 == day && p.day % 7 == 5)) &&
        std::find(m.who.begin(), m.who.end(), p.id) != m.who.end() && u && HoldsBriefcase(in, base, u, p.id))
      return p.id;
  return kNobody;
}
}  // namespace

bool CashFits(const PPCContext &in, u8 *base, u32 match) {
  const u32 u = EventsOn() ? UniverseBlock(in, base) : 0, entry = u ? MysteryEntry(in, base, match) : 0;
  if (!entry || bd::mem::load<u8>(entry + 3) != 1)
    return false;
  const CardMatch m = ReadCardMatch(in, base, entry);
  return PlannedCash(in, base, m, bd::mem::load<u32>(u + kUniverseDay)) >= 512 && !CashChoices(in, base, u, m.who).empty();
}
const char *CashMenuLine() { return CashWord(); }
void CashMenu(const PPCContext &in, u8 *base, u32 match) {
  const u32 u = UniverseBlock(in, base), entry = u ? MysteryEntry(in, base, match) : 0;
  if (!entry)
    return;
  const std::vector<CashChoice> choices = CashChoices(in, base, u, ReadCardMatch(in, base, entry).who);
  if (choices.size() == 1)
    CashInOn(in, base, match, choices[0]);
  if (choices.size() < 2)
    return;
  static const Words5 kWho = {{"CASH IN\nWho cashes in?", "ENCAISSER LA MALLETTE\nQui encaisse ?", "KOFFER EINLÖSEN\nWer löst ein?",
                               "CANJEAR EL MALETÍN\n¿Quién lo canjea?", "INCASSARE LA VALIGETTA\nChi incassa?"}};
  std::vector<std::string> lines;
  for (const CashChoice &c : choices)
    lines.push_back(NameOf(in, base, c.holder));
  lines.push_back(BackWord());
  Choose(in, base, kWho(), lines, [match, choices](const PPCContext &in, u8 *base, size_t k) {
    if (k < choices.size())
      CashInOn(in, base, match, choices[k]);
  });
}

// ---- the AI cashes in by itself (option) ---------------------------------------------------------------------------

bool AiCash() { return Enabled() && REXCVAR_GET(wwe12_universe_cash_in_ai); }
namespace {
bool g_ai_box = false;  // MATCH CARDS' cash-in box is our announcement: any answer is the YES
}
// after a match on MATCH CARDS, someone may cash in: does the AI? (one of them kept; the box then says it)
bool AiCashesIn() {
  g_ai_box = false;
  if (g_offers.empty() || ChaosRand(100) >= 20)
    return false;
  g_offers = {g_offers[ChaosRand(u32(g_offers.size()))]};
  g_ai_box = true;
  return true;
}
// sub_82554670: the box
extern "C" REX_FUNC(sub_82554670) {
  if (!g_ai_box || g_offers.empty()) {
    __imp__sub_82554670(ctx, base);
    return;
  }
  static const Words5 kText = {{"MONEY IN THE BANK\n{} is cashing in the briefcase right now for the {}!",
                                "MONEY IN THE BANK\n{} encaisse sa mallette maintenant, pour le titre {} !",
                                "MONEY IN THE BANK\n{} löst jetzt den Koffer ein, um den Titel {}!",
                                "MONEY IN THE BANK\n¡{} canjea ahora mismo su maletín por el {}!",
                                "MONEY IN THE BANK\n{} incassa adesso la valigetta per il {}!"}};
  g_stats_text = fmt::format(fmt::runtime(kText()), NameOf(ctx, base, g_offers[0].id), TitleName(ctx, base, g_offers[0].title));
  Call(ctx, base, __imp__sub_8254E680, kStatsText);  // (an information box, in the same message box)
  BD_INFO("[univers] Money in the Bank: the AI cashes in: {} (title {})", g_offers[0].id, g_offers[0].title);
}
// the box is closed: its answer made a YES (its type 2, yes / no; + 72 = 0, as sub_8288EEF8 reads it)
void AiCashAnswer(u32 box) {
  if (!std::exchange(g_ai_box, false))
    return;
  bd::mem::store<u32>(box + 1804, 2);
  bd::mem::store<u32>(box + 72, 0);
}

// a match simulated away from MATCH CARDS' cursor (the calendar, a whole card): now and then a holder cashes in after it
void SimulatedCash(const PPCContext &ctx, u8 *base, u32 match, u32 from) {
  if (!AiCash() || from == 0x825540DC || from == 0x8254934C || bd::mem::load<u32>(kInUniverseFlag) != 1 || ChaosRand(100) >= 6)
    return;
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = UniverseBlock(in, base), entry = u ? MysteryEntry(in, base, match) : 0;
  if (!entry || bd::mem::load<u8>(entry + 3) != 2)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  const std::vector<CashChoice> choices = CashChoices(in, base, u, ReadCardMatch(in, base, entry).who);
  if (choices.empty())
    return;
  const CashChoice c = choices[ChaosRand(u32(choices.size()))];
  const bool won = ChaosRand(100) < 80;  // (the champion has just wrestled)
  if (won)
    Call(in, base, sub_82A3A060, c.title, c.holder, 0);  // (our hook: the reign is noted)
  UseBriefcase(in, base, u, c.holder, won, day);
  BD_INFO("[univers] Money in the Bank: simulated cash-in of {} on {} (title {}): {}", c.holder, c.champion, c.title, won ? "won" : "lost");
}

// ---- the Elimination Chamber's stakes ------------------------------------------------------------------------------
//
// The game's Chamber is a title match. With the option, or by MATCH OPTIONS > #1 CONTENDER on it: a #1 contender's match
// (card entry's header 10, its title in + 1), and its winner has a match for that title at WrestleMania.

namespace {
struct PpvCard {
  const PPCContext &x;
  u8 *base;
  u32 booker, u;
  u32 rec(u32 k) const { return booker + 20 + k * 1320; }
  u32 word(u32 k, u32 at) const { return bd::mem::load<u32>(rec(k) + at); }
  bool used(u32 k) const { return word(k, 8) == 1; }
  u32 places(u32 k) const { return std::min<u32>(word(k, 16), 40); }
  u32 who(u32 k, u32 q) const { return word(k, 40 + q * 32); }
  bool chamber(u32 k) const { return Call(x, base, __imp__sub_82A2FA98, word(k, 0)) != 0; }
  bool special(u32 k) const {
    return chamber(k) || Call(x, base, __imp__sub_82A2F998, word(k, 0)) || Call(x, base, __imp__sub_82A2FA18, word(k, 0)) == 1;
  }
  bool has(u32 k, u32 id) const {
    for (u32 q = 0; q < places(k); ++q)
      if (who(k, q) == id)
        return true;
    return false;
  }
  bool on_card(u32 id) const {
    for (u32 k = 0; k < 8; ++k)
      if (used(k) && has(k, id))
        return true;
    return false;
  }
  void put(u32 k, u32 q, u32 id) const {
    bd::mem::store<u32>(rec(k) + 40 + q * 32, id);
    bd::mem::store<u32>(rec(k) + 40 + q * 32 + 28, 0);
  }
  bool ordinary(u32 k) const {  // a singles match without title, story nor WrestleMania build
    return used(k) && places(k) == 2 && !word(k, 12) && !word(k, 24) && !word(k, 28) && !special(k) &&
           bd::mem::load<u8>(rec(k) + 36) != kContenderHeader;
  }
  // may he be on this PPV's card (in use, not injured, of a brand that takes part)
  bool fit(u32 id, u32 ppv) const {
    const u32 brand = Call(x, base, __imp__sub_826D2B50, id);
    return CanWrestle(x, base, id) && (brand >= 13 || PpvHas(u, ppv, brand));
  }
};
}  // namespace

// The Elimination Chamber PPV's card (its booker's records, before the first is written): the option
void ChamberShots(const PPCContext &in, u8 *base, u32 booker) {
  if (!Enabled() || !REXCVAR_GET(wwe12_universe_chamber_shot) || bd::mem::load<u32>(booker + 11136) != 11)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const PpvCard c{x, base, booker, Call(x, base, __imp__sub_82683A30, 0)};
  for (u32 k = 0; c.u && k < 8; ++k) {
    const u32 title = c.word(k, 4);
    if (!c.used(k) || !c.chamber(k) || !c.word(k, 12) || title >= 23)
      continue;
    const u32 champion = TitleHolder(title, 0);
    if (champion < 512 && c.has(k, champion)) {  // (he doesn't fight for a match against himself)
      const bool w = IsWoman(x, base, champion);
      const u32 brand = Call(x, base, __imp__sub_826D2B50, champion);
      std::vector<u32> pool = TourneySeeds(x, base, c.u, title), others;
      for (u32 id = 0; id < 373; ++id)
        others.push_back(id);
      for (size_t i = others.size(); i > 1; --i)
        std::swap(others[i - 1], others[ChaosRand(u32(i))]);
      for (const bool same : {true, false})
        for (const u32 id : others)
          if ((Call(x, base, __imp__sub_826D2B50, id) == brand) == same)
            pool.push_back(id);
      u32 instead = kNobody;
      for (const u32 id : pool)
        if (instead >= 512 && id != champion && c.fit(id, 11) && IsWoman(x, base, id) == w && !c.on_card(id) &&
            TitlesOf(x, base, id).empty() && Call(x, base, __imp__sub_82A39EF8, id, title, 1))
          instead = id;
      if (instead >= 512) {
        BD_INFO("[univers] Chamber: nobody free for champion {}'s place, title {} stays at stake", champion, title);
        continue;
      }
      for (u32 q = 0; q < c.places(k); ++q)
        if (c.who(k, q) == champion)
          c.put(k, q, instead);
      // the champion defends it in an ordinary match of the card, when there is one
      for (u32 m = 0; m < 8; ++m)
        if (c.ordinary(m) && IsWoman(x, base, c.who(m, 0)) == w && IsWoman(x, base, c.who(m, 1)) == w &&
            TitlesOf(x, base, c.who(m, 1)).empty() && Call(x, base, __imp__sub_82A39EF8, c.who(m, 1), title, 1)) {
          c.put(m, 0, champion);
          bd::mem::store<u32>(c.rec(m) + 4, title);
          bd::mem::store<u32>(c.rec(m) + 12, 1);
          BD_INFO("[univers] Chamber: champion {} defends title {} against {} (match {})", champion, title, c.who(m, 1), m);
          break;
        }
      BD_INFO("[univers] Chamber: {} instead of champion {}", instead, champion);
    }
    bd::mem::store<u32>(c.rec(k) + 12, 0);
    bd::mem::store<u8>(c.rec(k) + 36, u8(kContenderHeader));
    BD_INFO("[univers] Chamber: match {} is for a match for title {} at WrestleMania", k, title);
  }
}

// WrestleMania's card: the Chambers' winners in the matches of their titles
void ChamberShotsAtMania(const PPCContext &in, u8 *base, u32 booker) {
  if (!Enabled() || bd::mem::load<u32>(booker + 11136) != 12)
    return;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const PpvCard c{x, base, booker, Call(x, base, __imp__sub_82683A30, 0)};
  if (!c.u)
    return;
  const u32 day = bd::mem::load<u32>(c.u + kUniverseDay);
  const u32 men_rumble = bd::mem::load<u16>(c.u + 51000), women_rumble = WomenToday(day).rumble;
  for (const auto &s : Events(day)->shots) {
    if (day > s.day + 84)
      continue;
    const u32 champion = TitleHolder(s.title, 0);
    if (champion >= 512 || champion == s.id || !CanWrestle(x, base, s.id)) {
      AppendStats({fmt::format("chambershotdone {} {} {} {}", s.id, s.title, s.day, day)});
      BD_INFO("[univers] Chamber: no more match for {} (title {}, champion {})", s.id, s.title, champion);
      continue;
    }
    u32 k = 8;
    for (u32 m = 0; m < 8; ++m)
      if (c.used(m) && c.word(m, 12) && c.word(m, 4) == s.title && !c.special(m))
        k = m;
    if (k < 8 && c.has(k, s.id))
      continue;
    u32 at = 9, old = kNobody;  // the place he takes, who had it
    if (k == 8) {
      for (const bool his : {true, false})  // (the champion's own match without the title, else an ordinary one)
        for (u32 m = 0; m < 8 && k == 8; ++m)
          if (c.ordinary(m) && (his ? c.has(m, champion) : !c.on_card(champion)))
            k = m;
      if (k == 8) {
        BD_INFO("[univers] Chamber: no place at WrestleMania for {} against {} (title {})", s.id, champion, s.title);
        continue;
      }
      old = c.who(k, 1) == champion ? c.who(k, 0) : c.who(k, 1);
      c.put(k, 0, champion);
      bd::mem::store<u32>(c.rec(k) + 4, s.title);
      bd::mem::store<u32>(c.rec(k) + 12, 1);
      at = 1;
    } else {
      for (u32 q = 0; q < std::min(c.places(k), 6u); ++q)
        if (const u32 id = c.who(k, q); id != champion && id != men_rumble && id != women_rumble)
          at = q, old = id;
      if (at == 9 && c.places(k) == 2) {  // (the Royal Rumble's winner has his place: the three of them)
        std::memcpy(bd::mem::at<u8>(c.rec(k) + 40 + 64), bd::mem::at<u8>(c.rec(k) + 40 + 32), 32);
        bd::mem::store<u32>(c.rec(k) + 40 + 64 + 4, 2);
        bd::mem::store<u32>(c.rec(k), 13);
        bd::mem::store<u32>(c.rec(k) + 16, 3);
        at = 2;
      }
      if (at == 9)
        continue;
    }
    for (u32 m = 0; m < 8; ++m)  // (his other match: the one he replaces, else a free one, takes his place)
      for (u32 q = 0; m != k && c.used(m) && q < c.places(m); ++q)
        if (c.who(m, q) == s.id) {
          u32 other = old;
          for (u32 id = 0; other >= 512 && id < 373; ++id)
            if (c.fit(id, 12) && IsWoman(x, base, id) == IsWoman(x, base, s.id) && !c.on_card(id))
              other = id;
          if (other < 512)
            c.put(m, q, other);
        }
    c.put(k, at, s.id);
    AppendStats({fmt::format("chambershotdone {} {} {} {}", s.id, s.title, s.day, day)});
    BD_INFO("[univers] Chamber: {} has his WrestleMania match for title {} against {} (match {}, place {})", s.id, s.title, champion, k, at);
  }
}

// WrestleMania's card is being made: is he one whose challenger's place is won (the Royal Rumble's, a Chamber's winner)?
bool ManiaChallenger(const PPCContext &in, u8 *base, u32 id) {
  const u32 u = UniverseBlock(in, base);
  if (!u || id >= 512 || BookedPpv(u, bd::mem::load<u32>(u + kUniverseDay)) != 12)
    return false;
  if (bd::mem::load<u16>(u + 51000) == id)
    return true;
  for (const auto &s : Events(bd::mem::load<u32>(u + kUniverseDay))->shots)
    if (s.id == id)
      return true;
  return false;
}

// ---- a match's header, its result ----------------------------------------------------------------------------------

namespace {
// a Chamber for the #1 contender's place whose WrestleMania is near enough (84 days: ChamberShotsAtMania)
bool ManiaChamber(const PPCContext &in, u8 *base, u32 entry) {
  if (bd::mem::load<u8>(entry + 6) != kContenderHeader || bd::mem::load<u8>(entry + 1) >= 23 ||
      !Call(in, base, __imp__sub_82A2FA98, bd::mem::load<u8>(entry)))
    return false;
  const u32 u = UniverseBlock(in, base), day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  const u32 mania = u ? PpvDayFrom(u, 12, day) : ~0u;
  return mania != ~0u && mania <= day + 84;
}
}  // namespace
std::string EventHeader(const PPCContext &in, u8 *base, u32 entry) {
  if (!Enabled() || !entry)
    return {};
  static const Words5 kShot = {{"CHAMBER: WRESTLEMANIA TITLE SHOT", "CHAMBER : MATCH DE TITRE À WRESTLEMANIA",
                                "CHAMBER: TITELMATCH BEI WRESTLEMANIA", "CHAMBER: TÍTULO EN WRESTLEMANIA",
                                "CHAMBER: TITOLO A WRESTLEMANIA"}};
  const bool titled = Call(in, base, __imp__sub_826D4DC8, entry) != 0;
  if (!titled && ManiaChamber(in, base, entry))
    return kShot();
  if (!EventsOn())
    return {};
  const u32 day = UniverseDay(in, base);
  if (titled)
    return PlannedCash(in, base, ReadCardMatch(in, base, entry), day) < 512 ? "MONEY IN THE BANK CASH-IN" : "";
  if (bd::mem::load<u8>(entry + 2) == 2) {
    const u32 a = bd::mem::load<u16>(entry + 16), b = bd::mem::load<u16>(entry + 28);
    if (const u32 e = QualifierOf(a, b, day / 336, day))
      return kQualEvents[e].qualifying[CurrentLang()];
  }
  return {};
}

// a match's result (sub_826CEF28's hook, before the game's): a cash-in of ours, the Chamber's WrestleMania match
void EventsResult(const PPCContext &in, u8 *base, u32 record, u32 match, u32 winner_id, u32 winner_side, u32 day) {
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const CardMatch m = ReadCardMatch(in, base, record);
  if (const u32 id = PlannedCash(in, base, m, day); id < 512) {
    const auto side = m.sides.find(winner_side);
    const bool won = side != m.sides.end() && std::find(side->second.begin(), side->second.end(), id) != side->second.end();
    const u32 champion = TitleHolder(m.title, 0);
    BD_INFO("[univers] cash-in: {} cashed in on {} (title {}): {}", id, champion, m.title, won ? "won" : "lost");
    UseBriefcase(in, base, u, id, won, day);
    // the title's next match on this card is the new champion's
    for (u32 k = 0, list = record - match * 104; won && champion < 512 && k < 8; ++k) {
      const u32 e = list + k * 104;
      if (k == match || bd::mem::load<u8>(e + 3) != 1)
        continue;
      const CardMatch n = ReadCardMatch(in, base, e);
      // (and he no longer wrestles for a place against himself: the one he beat takes it in a #1 contender's match)
      const bool in_it = std::find(n.who.begin(), n.who.end(), id) != n.who.end();
      if (in_it && n.title >= 23 && bd::mem::load<u8>(e + 6) == 10 && bd::mem::load<u8>(e + 1) == m.title &&
          std::find(n.who.begin(), n.who.end(), champion) == n.who.end()) {
        for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(e + 2), 6); ++p)
          if (bd::mem::load<u16>(e + 16 + 12 * p) == id) {
            bd::mem::store<u16>(e + 16 + 12 * p, u16(champion));
            g_card_redraw = true;
            BD_INFO("[univers] cash-in: {} takes {}'s place in the #1 contender's match {}", champion, id, k);
          }
        continue;
      }
      if (n.title != m.title || std::find(n.who.begin(), n.who.end(), id) != n.who.end())
        continue;
      for (u32 p = 0; p < std::min<u32>(bd::mem::load<u8>(e + 2), 6); ++p)
        if (bd::mem::load<u16>(e + 16 + 12 * p) == champion) {
          bd::mem::store<u16>(e + 16 + 12 * p, u16(id));
          g_card_redraw = true;
          BD_INFO("[univers] cash-in: {} is the champion of card match {} now", id, k);
        }
    }
  }
  if (m.title >= 23 && winner_id < 512 && ManiaChamber(in, base, record)) {
    const u32 title = bd::mem::load<u8>(record + 1);
    AppendStats({fmt::format("chambershot {} {} {}", winner_id, title, day)});
    StakeNews(kChamberShot, winner_id, kNobody, title);
    BD_INFO("[univers] Chamber: {} wins a match for title {} at WrestleMania", winner_id, title);
  }
}

// ---- tournaments: a title shot, a vacant title, the Prestige Cup ----------------------------------------------------
//
// Brackets as the King of the Ring's (LoadBrackets): kind 0 a vacant title's (its final is the title's match), 2 a
// title shot's (its winner gets a "kotrshot" for that title), 3 the Prestige Cup's (its winner: a "cup" line).

std::string TourneyKindName(u32 kind) {
  static const Words5 kShot = {{"TITLE SHOT TOURNAMENT", "TOURNOI TITLE SHOT", "TITLE-SHOT-TURNIER", "TORNEO TITLE SHOT", "TORNEO TITLE SHOT"}};
  static const Words5 kVacant = {{"VACANT TITLE TOURNAMENT", "TOURNOI TITRE VACANT", "TURNIER: VAKANTER TITEL", "TORNEO TÍTULO VACANTE",
                                  "TORNEO TITOLO VACANTE"}};
  static const Words5 kLeague = {{"ROUND ROBIN", "TOURNOI EN POULES", "GRUPPENTURNIER", "LIGUILLA", "TORNEO A GIRONI"}};
  if (kind == kBracketLeague)
    return kLeague();
  return kind == kBracketKotr ? "KING OF THE RING" : kind == kBracketShot ? kShot() : kind == kBracketCup ? "PRESTIGE CUP" : kVacant();
}
std::vector<std::pair<u32, u32>> CupWinners(u32 today) { return Events(today)->cups; }

void EventBracketWon(const PPCContext &, u8 *, u32 kind, u32 title, u32 winner, u32 day) {
  if (kind == kBracketLeague)
    StakeNews(kLeagueWon, winner, kNobody, 0xFF);
  if ((kind == kBracketShot || kind == kBracketLeague) && title < 23) {
    AppendStats({fmt::format("kotrshot {} {} {}", winner, title, day)});
    StakeNews(kShotWon, winner, kNobody, title);
  } else if (kind == kBracketCup) {
    AppendStats({fmt::format("cup {} {}", winner, day)});
    StakeNews(kCupWon, winner, kNobody, 0xFF);
  }
  BD_INFO("[univers] tournament of kind {} (title {}): {} wins it", kind, title, winner);
}

// ---- the round robin (kind 4; TheCreature's idea on Discord, as the G1 Climax or the Continental Classic) -----------

namespace {
std::string BlockName(u32 block) {
  static const Words5 kBlock = {{"BLOCK ", "POULE ", "GRUPPE ", "GRUPO ", "GIRONE "}};
  return std::string(kBlock()) + char('A' + block);
}
// MATCH CARDS' header of a block's match: "ROUND ROBIN: BLOCK A"; a single block's: "ROUND ROBIN: ROUND 2"
std::string LeagueHeader(const Bracket &b, u32 id, u32 round) {
  static const Words5 kRound = {{"ROUND ", "TOUR ", "RUNDE ", "RONDA ", "TURNO "}};
  const auto at = std::find(b.seeds.begin(), b.seeds.end(), id) - b.seeds.begin();
  return TourneyKindName(b.kind) + ": " + (b.Blocks() == 2 ? BlockName(u32(at) / b.BlockSize()) : kRound() + std::to_string(round + 1));
}
// the encyclopedia's rows: the blocks' tables, the final, then every match
void LeagueRows(const PPCContext &in, u8 *base, const Bracket &b) {
  static const Words5 kPoints = {{"PTS", "PTS", "PKT", "PTS", "PTI"}};
  static const Words5 kRecord = {{"W-L-D    PTS", "V-D-N    PTS", "S-N-U    PKT", "G-P-E    PTS", "V-P-N    PTI"}};
  static const Words5 kTable = {{"STANDINGS", "CLASSEMENT", "TABELLE", "CLASIFICACIÓN", "CLASSIFICA"}};
  static const Words5 kMatches = {{"MATCHES", "MATCHS", "MATCHES", "COMBATES", "INCONTRI"}};
  static const Words5 kFinal = {{"FINAL", "FINALE", "FINALE", "FINAL", "FINALE"}};
  static const Words5 kDraw = {{"DRAW", "MATCH NUL", "UNENTSCHIEDEN", "EMPATE", "PAREGGIO"}};
  auto &t = g_pages.table;
  const auto room = [&](size_t rows) {  // (a table on one page)
    while (t.size() % kTableRows && t.size() % kTableRows + rows > kTableRows)
      t.push_back({"", ""});
  };
  const auto name = [&](u32 id) { return id < 512 ? NameOf(in, base, id) : std::string("???"); };
  const auto title = [&](u32 block, const char *what) { return b.Blocks() == 2 ? BlockName(block) + "  -  " + what : std::string(what); };
  for (u32 block = 0; block < b.Blocks(); ++block) {
    room(b.BlockSize() + 1);
    t.push_back({title(block, kTable()), kRecord(), true});
    u32 place = 0;
    for (const auto &s : b.Table(block))  // "1.  JOHN CENA        2-0-1    5 PTS": won, lost, drawn
      t.push_back({fmt::format("{}.  {}", ++place, name(s.id)),
                   fmt::format("{}-{}-{}    {} {}", s.won, s.lost, s.drawn, s.Points(), kPoints())});
  }
  const auto f = b.Finalists();
  room(2);
  t.push_back({kFinal(), "", true});
  t.push_back({b.champion < 512 ? name(b.champion) + "  " + MWords().def + "  " + name(b.champion == f[0] ? f[1] : f[0])
                                : name(f[0]) + "  VS  " + name(f[1]), ""});
  for (u32 block = 0; block < b.Blocks(); ++block) {
    room(b.BlockSize() == 4 ? 7 : 12);
    t.push_back({title(block, kMatches()), "", true});
    for (const auto &m : b.BlockMatches(block)) {
      const u32 w = b.Met(m[0], m[1]);
      t.push_back({w < 512 ? name(w) + "  " + MWords().def + "  " + name(w == m[0] ? m[1] : m[0]) : name(m[0]) + "  VS  " + name(m[1]),
                   w == 512 ? kDraw() : ""});
    }
  }
}

const char *FewWord() {
  static const Words5 kFew = {{"Not enough free Superstars for this tournament.", "Pas assez de Superstars libres pour ce tournoi.",
                               "Nicht genug freie Superstars für dieses Turnier.", "No hay suficientes Superstars libres para este torneo.",
                               "Non ci sono abbastanza Superstar libere per questo torneo."}};
  return kFew();
}
struct TourneyPlan {
  u32 kind = 0, title = 255, n = 8, who = 0, host = 255, final_ppv = 255;
  bool women = false;
};
// those who may enter: free, of its sex, no champion of its title nor of a major one; its ranking's order first
std::vector<u32> PlanEntrants(const PPCContext &ctx, u8 *base, const TourneyPlan &p, u32 n) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return {};
  std::set<u32> champions;
  std::vector<u32> ranking;  // the titles whose rankings give the order
  for (u32 t = 0; t < 23; ++t) {
    if (Call(in, base, __imp__sub_82A39CE8, t) || !TitleOnShows(u, t))
      continue;
    const u32 c = TitleHolder(t, 0);
    if (p.title < 23 ? t == p.title : c < 512 && (IsWoman(in, base, c) == p.women) && (p.women || t < 2))
      ranking.push_back(t), champions.insert(c);
  }
  std::vector<u32> out;
  const auto add = [&](u32 id) {
    if (out.size() < n && CanWrestle(in, base, id) && !champions.count(id) && std::find(out.begin(), out.end(), id) == out.end() &&
        (p.title < 23 ? Call(in, base, __imp__sub_82A39EF8, id, p.title, 1) != 0 : IsWoman(in, base, id) == p.women) &&
        Call(in, base, __imp__sub_826D2B50, id) != 6)  // (no free agent)
      out.push_back(id);
  };
  if (p.who == 0) {
    static u32 s_rank = 0;
    if (!s_rank)
      s_rank = REX_KERNEL_MEMORY()->SystemHeapAlloc(180 * 32, 0x10);
    const u32 view = in.r1.u32 + 0x800;
    std::vector<std::vector<u32>> lists;
    Call(in, base, __imp__sub_826CDC48, view);
    for (const u32 t : ranking) {
      const u32 count = s_rank ? std::min<u32>(Call(in, base, __imp__sub_826D2508, view, t, s_rank, 180), 180) : 0;
      lists.emplace_back();
      for (u32 k = 0; k < count; ++k)
        lists.back().push_back(bd::mem::load<u32>(s_rank + k * 32));
    }
    Call(in, base, __imp__sub_826CE098, view);
    for (size_t k = 0; k < 180; ++k)
      for (const auto &l : lists)
        if (k < l.size())
          add(l[k]);
  }
  std::vector<u32> others;
  for (u32 id = 0; id < 373; ++id)
    others.push_back(id);
  for (size_t i = others.size(); i > 1; --i)
    std::swap(others[i - 1], others[ChaosRand(u32(i))]);
  for (const u32 id : others)
    add(id);
  return out;
}

// where its rounds are: a show, or (a vacant title's) those that have the title
std::string PlanHost(u32 u, const TourneyPlan &p) {
  if (p.host < 10)
    return ShowName(u, p.host);
  std::string names;
  for (const u32 k : WeeklyShowList(u))
    if (p.title < 23 && bd::mem::load<u8>(u + kShowRecords + k * kShowRecordSize + 904 + p.title))
      names += (names.empty() ? "" : " / ") + ShowName(u, k);
  return names.empty() ? "WWE" : names;
}

void CreatePlan(const PPCContext &in, u8 *base, const TourneyPlan &p, std::vector<u32> entrants) {
  const TourneyWords &w = TWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay);
  if (entrants.empty()) {
    entrants = PlanEntrants(in, base, p, p.n);
    if (entrants.size() == p.n && p.who == 0 && p.kind != kBracketLeague)
      entrants = SeedOrder(entrants);
    if (entrants.size() == p.n && p.who == 0 && p.kind == kBracketLeague && p.n >= 8) {  // (the best shared out: 1 4 5 8, 2 3 6 7)
      std::vector<u32> blocks[2];
      for (size_t k = 0; k < entrants.size(); ++k)
        blocks[(k + 1) / 2 % 2].push_back(entrants[k]);
      entrants = blocks[0];
      entrants.insert(entrants.end(), blocks[1].begin(), blocks[1].end());
    }
  }
  if (entrants.size() < p.n) {
    Inform(in, base, FewWord());
    return;
  }
  std::string line = fmt::format("bracket {} {} {} {} {} {}", day, p.kind, p.title, p.host, p.final_ppv, p.n);
  for (const u32 id : entrants)
    line += fmt::format(" {}", id);
  AppendStats({line});
  const u32 more = (p.n - 3) << 8;
  if (p.kind == kBracketVacant)
    StakeNews(p.n > 4 ? kTourneyStart8 : kTourneyStart, entrants[0], entrants[1], p.title | (p.n > 4 ? more : 0));
  else
    StakeNews(p.kind == kBracketShot ? kShotStart : p.kind == kBracketLeague ? kLeagueStart : kCupStart, entrants[0], entrants[1],
              (p.title < 23 ? p.title : 0xFF) | more);
  BD_INFO("[univers] tournament created: {}", line);
  const std::string host = PlanHost(u, p);
  const std::string where = p.final_ppv <= 22 ? Printf(w.at_ppv, ShowName(u, p.final_ppv) + "  (" + PpvWhen(in, base, u, p.final_ppv) + ")")
                                              : Printf(w.on_host, host);
  char text[640];
  if (p.kind == kBracketLeague) {
    static const Words5 kMade = {
        {"%u Superstars on %s, final %s. Everyone in a block meets once: 2 points for a win, 1 for a draw.\nThe standings: ENCYCLOPEDIA, TOURNAMENTS.",
         "%u Superstars dans %s, finale %s. Chacun affronte toute sa poule : 2 points par victoire, 1 par match nul.\nLe classement : ENCYCLOPÉDIE, TOURNOIS.",
         "%u Superstars in %s, Finale %s. Jeder gegen jeden in seiner Gruppe: 2 Punkte pro Sieg, 1 pro Unentschieden.\nDie Tabelle: ENZYKLOPÄDIE, TURNIERE.",
         "%u Superstars en %s, final %s. Todos contra todos en cada grupo: 2 puntos por victoria, 1 por empate.\nLa clasificación: ENCICLOPEDIA, TORNEOS.",
         "%u Superstar a %s, finale %s. Tutti contro tutti in ogni girone: 2 punti a vittoria, 1 a pareggio.\nLa classifica: ENCICLOPEDIA, TORNEI."}};
    std::snprintf(text, sizeof(text), kMade(), p.n, host.c_str(), where.c_str());
    Inform(in, base, TourneyKindName(p.kind) + (p.title < 23 ? " - " + TitleName(in, base, p.title) : "") + "\n" + text);
    return;
  }
  std::snprintf(text, sizeof(text), w.created, p.n, host.c_str(), where.c_str());
  std::string said = text;  // ("KING OF THE RING: ..." in the five languages)
  said.replace(0, std::strlen("KING OF THE RING"), TourneyKindName(p.kind) + (p.title < 23 ? " - " + TitleName(in, base, p.title) : ""));
  Inform(in, base, said);
}

// MY CHOICE: one by one, as the King of the Ring's
void PickPlan(const PPCContext &in, u8 *base, const TourneyPlan &p, std::vector<u32> picked) {
  std::vector<std::pair<std::string, u32>> list;
  for (const u32 id : PlanEntrants(in, base, p, 373))
    if (std::find(picked.begin(), picked.end(), id) == picked.end())
      list.push_back({NameOf(in, base, id), id});
  if (list.size() + picked.size() < p.n) {
    Inform(in, base, FewWord());
    return;
  }
  char question[128];
  std::snprintf(question, sizeof(question), TWords().pick, u32(picked.size() + 1), p.n);
  const std::string block = p.kind == kBracketLeague && p.n >= 8 ? "  -  " + BlockName(picked.size() < p.n / 2 ? 0 : 1) : std::string();
  AskSuperstar(in, base, TourneyKindName(p.kind) + block + "\n" + question, list, [p, picked](const PPCContext &in, u8 *base, u32 id) mutable {
    picked.push_back(id);
    if (picked.size() >= p.n)
      CreatePlan(in, base, p, picked);
    else
      PickPlan(in, base, p, picked);
  });
}

void AskPlanFinal(const PPCContext &in, u8 *base, TourneyPlan p) {
  const TourneyWords &w = TWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  const u32 day = bd::mem::load<u32>(u + kUniverseDay), now = (day / 28) % 12 * 4 + (day / 7) % 4;
  const bool league = p.kind == kBracketLeague;
  const u32 rounds = league ? (p.n >= 8 ? p.n / 2 : p.n) : p.n == 16 ? 4 : p.n == 8 ? 3 : 2;
  const u32 last = day + (league && rounds > 4 ? 161 : 105);  // (a tournament is given up a week later)
  std::vector<u32> finals{255};
  std::vector<std::string> labels{Printf(w.on_host, PlanHost(u, p))};
  for (u32 step = 0; step < 48 && finals.size() < 7; ++step) {  // (the PPVs late enough for the rounds before it)
    const u8 ppv = bd::mem::load<u8>(u + kPpvTable + (now + step) % 48);
    const u32 d = ppv >= 10 && ppv <= 22 ? PpvDayFrom(u, ppv, day) : ~0u;
    if (d == ~0u || d < day + 7 * (rounds + 1) || d > last || std::find(finals.begin(), finals.end(), u32(ppv)) != finals.end())
      continue;
    finals.push_back(ppv);
    labels.push_back(Printf(w.at_ppv, ShowName(u, ppv) + "  (" + PpvWhen(in, base, u, ppv) + ")"));
  }
  Choose(in, base, w.final, labels, [p, finals](const PPCContext &in, u8 *base, size_t k) mutable {
    if (k >= finals.size())
      return;
    p.final_ppv = finals[k];
    if (p.who == 2)
      PickPlan(in, base, p, {});
    else
      CreatePlan(in, base, p, {});
  });
}

void AskPlanHost(const PPCContext &in, u8 *base, TourneyPlan p) {
  const TourneyWords &w = TWords();
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  if (p.kind == kBracketVacant) {  // (the shows that have the title)
    AskPlanFinal(in, base, p);
    return;
  }
  std::vector<u32> shows;
  std::vector<std::string> names;
  for (const u32 k : WeeklyShowList(u))
    for (u32 d = 0; d < 6; ++d)
      if (bd::mem::load<u8>(u + kWeekTable + d) == k) {
        shows.push_back(k);
        names.push_back(ShowName(u, k));
        break;
      }
  if (shows.empty()) {
    Inform(in, base, w.no_show);
    return;
  }
  Choose(in, base, w.host, names, [p, shows](const PPCContext &in, u8 *base, size_t k) mutable {
    if (k >= shows.size())
      return;
    p.host = shows[k];
    AskPlanFinal(in, base, p);
  });
}

void AskPlanSize(const PPCContext &in, u8 *base, TourneyPlan p) {
  const TourneyWords &w = TWords();
  p.who = 1;
  const size_t free = PlanEntrants(in, base, p, 16).size();
  std::vector<u32> sizes;
  std::vector<std::string> lines;
  for (const u32 n : p.kind == kBracketLeague ? std::vector<u32>{4, 6, 8, 12} : std::vector<u32>{4, 8, 16})
    if (n <= free) {
      sizes.push_back(n);
      lines.push_back(std::to_string(n) + " " + w.superstars +
                      (p.kind == kBracketLeague && n >= 8 ? "  (2 x " + std::to_string(n / 2) + ")" : std::string()));
    }
  if (sizes.empty()) {
    Inform(in, base, FewWord());
    return;
  }
  Choose(in, base, w.size, lines, [p, sizes](const PPCContext &in, u8 *base, size_t k) mutable {
    if (k >= sizes.size())
      return;
    p.n = sizes[k];
    const TourneyWords &w = TWords();
    Choose(in, base, w.who, {w.best, w.random, w.mine}, [p](const PPCContext &in, u8 *base, size_t who) mutable {
      p.who = u32(who);
      AskPlanHost(in, base, p);
    });
  });
}

// the titles a tournament may be for: a weekly show's singles ones, with a champion (a title shot) or vacant
void AskPlanTitle(const PPCContext &ctx, u8 *base, TourneyPlan p) {
  static const Words5 kAsk = {{"FOR WHICH TITLE?", "POUR QUEL TITRE ?", "UM WELCHEN TITEL?", "¿POR QUÉ TÍTULO?", "PER QUALE TITOLO?"}};
  static const Words5 kNoneVacant = {{"No title is vacant. EDIT TITLES > VACATE TITLE makes one vacant.",
                                      "Aucun titre n'est vacant. ÉDITER LES TITRES > RENDRE VACANT en libère un.",
                                      "Kein Titel ist vakant. TITEL BEARBEITEN macht einen vakant.",
                                      "Ningún título está vacante. EDITAR TÍTULOS deja uno vacante.",
                                      "Nessun titolo è vacante. MODIFICA TITOLI ne rende uno vacante."}};
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x1000) & ~0xFu;
  const u32 u = UniverseBlock(in, base), day = u ? bd::mem::load<u32>(u + kUniverseDay) : 0;
  std::vector<u32> titles;
  std::vector<std::string> lines;
  std::set<u32> under_way;  // (a vacated title's own tournament)
  if (u)
    for (const Tourney &n : OpenTourneys(in, base, day))
      under_way.insert(n.title);
  for (u32 t = 0; u && t < 23; ++t)
    if (!under_way.count(t) && !Call(in, base, __imp__sub_82A39CE8, t) && TitleOnShows(u, t) && (TitleHolder(t, 0) >= 512) == (p.kind == kBracketVacant) && !BracketTitleOpen(in, base, t, day)) {
      titles.push_back(t);
      lines.push_back(TitleName(in, base, t));
    }
  if (titles.empty()) {
    static const Words5 kNoneHeld = {{"No title can be used for this tournament.", "Aucun titre ne peut servir pour ce tournoi.",
                                      "Kein Titel ist für dieses Turnier verfügbar.", "Ningún título sirve para este torneo.",
                                      "Nessun titolo è disponibile per questo torneo."}};
    Inform(in, base, TourneyKindName(p.kind) + "\n" + (p.kind == kBracketVacant ? kNoneVacant() : kNoneHeld()));
    return;
  }
  Choose(in, base, TourneyKindName(p.kind) + "\n" + kAsk(), lines, [p, titles](const PPCContext &in, u8 *base, size_t k) mutable {
    if (k >= titles.size())
      return;
    p.title = titles[k];
    AskPlanSize(in, base, p);
  });
}

// men or women (when at least four women may enter)
void AskPlanSex(const PPCContext &in, u8 *base, TourneyPlan p) {
  TourneyPlan women = p;
  women.women = true, women.who = 1;
  if (PlanEntrants(in, base, women, 4).size() < 4) {
    AskPlanSize(in, base, p);
    return;
  }
  static const Words5 kMen = {{"MEN", "HOMMES", "MÄNNER", "HOMBRES", "UOMINI"}};
  static const Words5 kWomen = {{"WOMEN", "FEMMES", "FRAUEN", "MUJERES", "DONNE"}};
  Choose(in, base, TourneyKindName(p.kind), {kMen(), kWomen(), BackWord()}, [p](const PPCContext &in, u8 *base, size_t k) mutable {
    p.women = k == 1;
    if (k < 2)
      AskPlanSize(in, base, p);
  });
}
}  // namespace

// EDIT UNIVERSE > TOURNAMENTS: the five kinds, and a tournament cancelled
void EventTourneyMenu(const PPCContext &in, u8 *base) {
  const TourneyWords &w = TWords();
  Choose(in, base, w.menu,
         {TourneyKindName(kBracketKotr), TourneyKindName(kBracketShot), TourneyKindName(kBracketVacant), TourneyKindName(kBracketCup),
          TourneyKindName(kBracketLeague), w.cancel},
         [](const PPCContext &in, u8 *base, size_t k) {
           if (k == 0 || k == 5) {
             TourneyPicked(in, base, k ? 1 : 0);  // (as before)
             return;
           }
           TourneyPlan p;
           p.kind = k == 1 ? kBracketShot : k == 2 ? kBracketVacant : k == 3 ? kBracketCup : kBracketLeague;
           PPCContext x = in;
           x.r1.u32 = (x.r1.u32 - 0x400) & ~0xFu;
           const u32 day = UniverseDay(x, base);
           for (const Bracket &b : LoadBrackets(day))  // (a bracket is known by its day and kind)
             if (b.kind == p.kind && !b.ended && (b.day == day || (p.kind == kBracketCup && b.day <= day && day <= b.LastDay() && b.Winner() >= 512))) {
               static const Words5 kOne = {{"A tournament of this kind is already under way.", "Un tournoi de ce type est déjà en cours.",
                                            "Ein Turnier dieser Art läuft bereits.", "Ya hay un torneo de este tipo en curso.",
                                            "Un torneo di questo tipo è già in corso."}};
               Inform(in, base, TourneyKindName(p.kind) + "\n" + kOne());
               return;
             }
           if (p.kind == kBracketLeague) {  // the trophy, or a match for a title
             static const Words5 kStake = {{"WHAT DOES THE WINNER GET?", "QUE GAGNE LE VAINQUEUR ?", "WAS BEKOMMT DER SIEGER?",
                                            "¿QUÉ GANA EL VENCEDOR?", "COSA OTTIENE IL VINCITORE?"}};
             static const Words5 kGlory = {{"THE GLORY", "LA GLOIRE", "DEN RUHM", "LA GLORIA", "LA GLORIA"}};
             static const Words5 kShot = {{"A TITLE MATCH", "UN MATCH POUR UN TITRE", "EIN TITELMATCH", "UN COMBATE POR UN TÍTULO",
                                           "UN INCONTRO PER UN TITOLO"}};
             Choose(in, base, TourneyKindName(p.kind) + "\n" + kStake(), {kGlory(), kShot(), BackWord()},
                    [p](const PPCContext &in, u8 *base, size_t k) {
                      if (k == 1)
                        AskPlanTitle(in, base, p);
                      else if (k == 0)
                        AskPlanSex(in, base, p);
                    });
             return;
           }
           if (p.kind != kBracketCup) {
             AskPlanTitle(in, base, p);
             return;
           }
           AskPlanSex(in, base, p);
         });
}

// ---- UNIVERSE OPTIONS > SPECIAL MATCHES' two lines -----------------------------------------------------------------

const char *EventOptionLabel(size_t k) {  // 0 the Chamber's stakes, 1 who decides a cash-in
  static const Words5 kLabels[2] = {{{"CHAMBER: AT STAKE", "CHAMBER : ENJEU", "CHAMBER: EINSATZ", "CHAMBER: EN JUEGO", "CHAMBER: POSTA"}},
                                    {{"CASH-IN DECIDED BY", "CASH-IN DÉCIDÉ PAR", "CASH-IN ENTSCHEIDET", "CANJE DECIDIDO POR", "CASH-IN DECISO DA"}}};
  return kLabels[k ? 1 : 0]();
}
const char *EventOptionValue(size_t k, bool on) {
  static const Words5 kValues[2][2] = {{{{"TITLE", "TITRE", "TITEL", "TÍTULO", "TITOLO"}},
                                        {{"WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA", "WRESTLEMANIA"}}},
                                       {{{"YOU", "VOUS", "DU", "TÚ", "TE"}}, {{"THE AI", "L'IA", "DIE KI", "LA IA", "L'IA"}}}};
  return kValues[k ? 1 : 0][on ? 1 : 0]();
}
