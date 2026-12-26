// CASH IN in the pause menu (2.0). After BryanCisf's Universe for SvR 2011, with his agreement (THIRD_PARTY.md): his
// idea and his order of things - a CASH IN row while a title match is played, the match stopped, the same match played
// again at once as a Triple Threat with the holder, his cash-in scene at its start, everyone left where the scene ends.
// Our own code, on WWE '12's own means. Included once, at the end of wwe12_universe.cpp. docs/univers.md, section 57.
//
// - The row: the pause menu's root page lists its rows at page + 1012 (sub_82528690; 0 RETURN TO GAME ... 8 QUIT MATCH,
//   9 NEXT MOMENT, Create a Story's only, 10 none). Row 9 is ours in the Universe, second line. Its box is NEXT
//   MATCH's (sub_825119B8, texts 27910-27912) with our texts, its answer NEXT MATCH's (sub_8250BE80).
// - YES: the card's entry becomes a Triple Threat (CashInTriple) and NEXT MATCH's own way is taken: the match quits,
//   manager + 5048 = 1. When the result is noted (sub_826C95E0) that flag is hidden, so that the stopped match isn't
//   simulated: it stays to be played, and the next match is this one (sub_826BAF28). The task that goes from a match
//   to the next (sub_82546700) simulates the one just left if it wasn't noted (sub_826C9050) and loads the next one
//   unplayed (sub_826BFFB0, 1): not simulated, and the same one loaded (sub_826BFFB0, 0).
// - The scene: the game has its own cash-in scene (WCID list 1 n 42: act 32239) for a cash-in on a champion alone. It
//   is asked as the game does (manager + 5020 = 1 in sub_826C1578, back to 0 after), with our cast: champion, holder,
//   referee, and the challenger lying down (roles 0, 2, 1, 3 of the act); the act's motions are those of WWE 2K25's
//   scene (resource 105, tools/pack_cash_in_scene.py; docs/donnees_autorisees.md), the ropes stay the
//   game's own, re-timed; the briefcase is the game's model on our path (tools/dev/cash_in_case.py). The states after it are the game's (a role's + 1: 8 a worn-out champion, 2 lying).
// - Stopped before its end (QUIT MATCH): the entry is put back as it was, the briefcase is kept.

REX_EXTERN(__imp__sub_82528690);  // pause, root page: its rows (page, &selected)
REX_EXTERN(__imp__sub_8250B450);  // pause: a row opened (menu, row) -> the next page
REX_EXTERN(__imp__sub_8250BE80);  // pause: NEXT MATCH's box answered (menu, 0 yes / 1 no / else nothing yet)
REX_EXTERN(__imp__sub_826C95E0);  // the match's result noted
REX_EXTERN(__imp__sub_826C1578);  // before a match: its scenes chosen (manager)
REX_EXTERN(__imp__sub_826BF5C0);  // a scene's record put in the queue (manager, list, id, record, roles)
REX_EXTERN(__imp__sub_826D84D0);  // the match's people, for a scene: made (obj)
REX_EXTERN(__imp__sub_826D85F0);  // ... filled (obj, 0, 0)
REX_EXTERN(__imp__sub_827D2EA0);  // free (at, kind)
REX_EXTERN(__imp__sub_826D4EC8);  // card entry: titles counted (entry, 1)

std::vector<uint8_t> Wwe12ShippedFile(int resource, const char *name);  // wwe12_arena_pages.cpp

namespace {
constexpr u32 kCashManager = 0x83231548, kPauseCashText = 27061, kCashAct = 32239, kCashRow = 9;
struct PauseCash {
  CashChoice c{kNobody, 23, kNobody};
  u32 match = 0;
  std::array<u8, 104> was{};  // (the card's entry before)
  bool again = false;         // the match is about to be played again
  bool on = false;            // it is played, with the scene
};
PauseCash g_pause_cash;          // (game thread)
CashChoice g_pause_offer{kNobody, 23, kNobody};
bool g_pause_row = false;        // CASH IN is in the menu shown
u32 g_pause_box = 0;             // our box (the menu's page)
bool g_pause_box_texts = false;  // it is being built: NEXT MATCH's texts are ours
std::string g_pause_name;         // the holder's name, for the box
bool g_pause_back = false;       // NO: the menu comes back on our row
std::atomic<bool> g_cash_scene{false};  // the act 32239 of the next match read is ours
bool g_cash_queue = false;       // sub_826C1578 is running for us

// The match being played as a card's entry (104 bytes), from its setup (*0x8324E3A4: +0 how many fight, +4 1 a title
// match, +12 the type; a place, 2244 bytes: +716 the title he brings, 255 none, +717 his pad, 255 the CPU, +724 his id).
// (The game's own, sub_826C1C38, reads the result's record, empty until the end: seen 2026-12-26.)
bool PlayedEntry(const PPCContext &in, u8 *base, u32 setup, u32 out) {
  if (bd::mem::load<u32>(setup) != 2 || bd::mem::load<u32>(setup + 4) != 1)
    return false;
  u32 title = 255;
  for (u32 p = 0; p < 2; ++p)
    title = std::min<u32>(title, bd::mem::load<u8>(setup + 716 + p * 2244));
  Call(in, base, __imp__sub_826D4888, out, bd::mem::load<u8>(setup + 12));
  bd::mem::store<u8>(out + 1, u8(title));
  bd::mem::store<u8>(out + 2, 2);
  bd::mem::store<u8>(out + 3, 1);
  Call(in, base, __imp__sub_826D4DD8, out, 1);
  Call(in, base, __imp__sub_826D4EC8, out, 1);
  bd::mem::store<u8>(out + 6, 27);
  for (u32 p = 0; p < 2; ++p) {
    const u32 at = out + 16 + 12 * p, from = setup + 716 + p * 2244;
    bd::mem::store<u16>(at, u16(bd::mem::load<u32>(from + 8)));
    bd::mem::store<u8>(at + 2, 0);
    bd::mem::store<u8>(at + 3, u8(p));
    bd::mem::store<u8>(at + 4, bd::mem::load<u8>(from + 1));
  }
  return title < 23;
}

// The holder who may cash in on the match being played, and that match as a card's entry (played): one changed with
// EDIT on the card isn't written there before its end (seen 2026-12-26: the card still had the other two).
bool PauseCashOffer(const PPCContext &ctx, u8 *base, CashChoice &out, std::array<u8, 104> &played) {
  const auto no = [](const std::string &why) {
    static std::string s_said;  // (once a reason)
    if (std::exchange(s_said, why) != why)
      BD_INFO("[univers] pause menu: no CASH IN, {}", why);
    return false;
  };
  const u32 mgr = bd::mem::try_load<u32>(kCashManager), setup = bd::mem::try_load<u32>(0x8324E3A4);
  if (!EventsOn() || !mgr || !setup || bd::mem::try_load<u32>(kInUniverseFlag) != 1)
    return false;
  if (g_late.armed)
    return no("one is already coming in this match");
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x400) & ~0xFu;
  const u32 u = UniverseBlock(in, base), match = bd::mem::load<u8>(mgr + 32), entry = in.r1.u32 + 0x200;
  std::memset(bd::mem::at<u8>(entry), 0, 104);
  if (!u || !MysteryEntry(in, base, match))
    return no("the match isn't one of the card's");
  if (!PlayedEntry(in, base, setup, entry))
    return no(fmt::format("not a one-on-one title match ({} fight, title match {})", bd::mem::load<u32>(setup), bd::mem::load<u32>(setup + 4)));
  std::memcpy(played.data(), bd::mem::at<u8>(entry), played.size());
  const CardMatch m = ReadCardMatch(in, base, entry);
  if (m.title >= 23 || bd::mem::load<u8>(entry + 2) != 2 || m.who.size() != 2 || m.sides.size() != 2)
    return no(fmt::format("the match isn't understood (type {}, {} Superstars, title {})", played[0], m.who.size(), m.title));
  for (const CashChoice &c : CashChoices(in, base, u, m.who))
    if (c.title == m.title) {
      out = c;
      return true;
    }
  return no(fmt::format("no briefcase holder may aim at title {} ({} vs {})", m.title, m.who[0], m.who[1]));
}

// a line of the page: a row's record {0, hidden, 0, 0, text}
void PauseLine(u32 page, u32 line, u32 text, bool hidden) {
  const u32 at = bd::mem::load<u32>(page + 40) + line * 20;
  for (u32 k = 0; k < 5; ++k)
    bd::mem::store<u32>(at + k * 4, k == 4 ? text : k == 1 && hidden ? 1 : 0);
}

// the champion's opponent in a one-on-one entry
u32 Challenger(const std::array<u8, 104> &e, u32 champion) {
  const u32 a = u32(e[16] << 8) | e[17], b = u32(e[28] << 8) | e[29];
  return a == champion ? b : a;
}

// YES
bool PauseCashNow(const PPCContext &in, u8 *base) {
  const u32 mgr = bd::mem::try_load<u32>(kCashManager);
  CashChoice c;
  std::array<u8, 104> played{};
  if (!mgr || !PauseCashOffer(in, base, c, played) || c.holder != g_pause_offer.holder)
    return false;
  PauseCash p;
  p.c = c;
  p.match = bd::mem::load<u8>(mgr + 32);
  const u32 entry = MysteryEntry(in, base, p.match), type = played[0], day = UniverseDay(in, base);
  if (!entry)
    return false;
  std::memcpy(p.was.data(), bd::mem::at<u8>(entry), p.was.size());
  const u32 other = Challenger(played, c.champion);
  if (ReadCardMatch(in, base, entry).who == std::vector<u32>{std::min(c.champion, other), std::max(c.champion, other)} &&
      bd::mem::load<u8>(entry + 1) == c.title) {
    for (u32 k = 0; k < 2; ++k)  // (each place's pad, chosen when it was played)
      for (u32 j = 0; j < 2; ++j)
        if (bd::mem::load<u16>(entry + 16 + 12 * k) == ((played[16 + 12 * j] << 8) | played[17 + 12 * j]))
          bd::mem::store<u8>(entry + 20 + 12 * k, played[20 + 12 * j]);
  } else {
    // (changed with EDIT)
    std::memcpy(bd::mem::at<u8>(entry), played.data(), played.size());
  }
  if (!CashInTriple(in, base, p.match, c)) {
    std::memcpy(bd::mem::at<u8>(entry), p.was.data(), p.was.size());
    return false;
  }
  bd::mem::store<u8>(entry + 44, 0xFF);  // (the holder: the CPU's)
  AppendStats({fmt::format("cashplan {} {} {}", c.holder, c.title, day), fmt::format("cashlate {} {} 2 {} {}", c.holder, c.title, type, day)});
  p.again = true;
  g_pause_cash = p;
  BD_INFO("[univers] cash-in from the pause menu: {} on {} (title {}), match {} is played again as a Triple Threat", c.holder,
          c.champion, c.title, p.match);
  return true;
}

// the game's scene record for the cash-in, with our cast, put in the queue before the match (list 1)
bool QueueCashScene(const PPCContext &ctx, u8 *base) {
  PPCContext in = ctx;
  in.r1.u32 = (in.r1.u32 - 0x2000) & ~0xFu;
  const u32 mgr = bd::mem::load<u32>(kCashManager), setup = bd::mem::load<u32>(0x8324E3A4);
  const u32 list = Call(in, base, __imp__sub_826D66F0, 1);
  if (!list || bd::mem::load<u16>(list + 4) <= 42 || bd::mem::load<u16>(list + 8 + 42 * 564 + 468) != kCashAct) {
    BD_WARN("[univers] cash-in scene: the game's record isn't there");
    return false;
  }
  const u32 people = in.r1.u32 + 0x200, cast = in.r1.u32 + 0x1400, roles = in.r1.u32 + 0x1500, record = in.r1.u32 + 0x1600;
  std::memset(bd::mem::at<u8>(people), 0, 0x1000);
  Call(in, base, __imp__sub_826D84D0, people);
  Call(in, base, __imp__sub_826D85F0, people, 0, 0);
  u32 place[3] = {6, 6, 6};  // champion, holder, challenger
  for (u32 p = 0; p < 3; ++p) {  // (3 on: those around the match, for its scenes)
    const u32 id = bd::mem::load<u32>(setup + 724 + p * 2244);
    if (id < 512)
      place[id == g_pause_cash.c.champion ? 0 : id == g_pause_cash.c.holder ? 1 : 2] = p;
  }
  u32 value[3] = {}, ids[3] = {};
  for (u32 k = 0; k < 3; ++k)
    if (place[k] < 6) {
      ids[k] = bd::mem::load<u32>(setup + 724 + place[k] * 2244);
      value[k] = bd::mem::load<u32>(people + 3000 + place[k] * 12 + 8);
    }
  if (const u32 at = bd::mem::load<u32>(people))
    Call(in, base, __imp__sub_827D2EA0, at, 2);
  if (place[0] > 5 || place[1] > 5 || place[2] > 5) {
    BD_WARN("[univers] cash-in scene: places {} {} {}, no scene", place[0], place[1], place[2]);
    return false;
  }
  for (u32 k = 0; k < 6; ++k) {  // {source 0 = in the match, place, Superstar, role, value}
    const u32 e = cast + k * 20;
    bd::mem::store<u32>(e, 0);
    bd::mem::store<u32>(e + 4, u32(-1));
    bd::mem::store<u32>(e + 8, 512);
    bd::mem::store<u32>(e + 12, 0);
    bd::mem::store<u32>(e + 16, 0);
  }
  const auto put = [&](u32 k, u32 at, u32 id, u32 role, u32 v) {
    const u32 e = cast + k * 20;
    bd::mem::store<u32>(e + 4, at);
    bd::mem::store<u32>(e + 8, id);
    bd::mem::store<u32>(e + 12, role);
    bd::mem::store<u32>(e + 16, v);
  };
  put(0, place[0], ids[0], 1, value[0]);
  put(1, place[1], ids[1], 1, value[1]);  // (the game's 20 asks its own holder: ours may be another)
  put(2, 6, 255, 18, 40);                 // the referee
  put(3, place[2], ids[2], 1, value[2]);
  // the record: the challenger is its 4th role, the act's track 3; where the scene leaves them ({x, z, degrees})
  std::memcpy(bd::mem::at<u8>(record), bd::mem::at<u8>(list + 8 + 42 * 564), 564);
  bd::mem::store<u8>(record + 474, 3);
  static constexpr int16_t kEnd[4][3] = {{-130, -126, 143}, {168, 172, -40}, {162, -117, 41}, {-123, 145, 110}};
  for (u32 k = 0; k < 4; ++k)
    for (u32 a = 0; a < 3; ++a)
      bd::mem::store<u16>(record + 44 + k * 6 + a * 2, u16(kEnd[k][a]));
  static constexpr u8 kLying[24] = {1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0, 0};
  std::memcpy(bd::mem::at<u8>(record + 192 + 3 * 24), kLying, 24);
  bd::mem::store<u8>(record + 192 + 24, 1);
  std::memcpy(bd::mem::at<u8>(roles), bd::mem::at<u8>(record + 192), 144);
  const u32 filled = Call(in, base, __imp__sub_826BF660, mgr, 1, cast, record);
  const u32 queued = Call(in, base, __imp__sub_826BF5C0, mgr, 1, bd::mem::load<u16>(record + 2), record, roles);
  BD_INFO("[univers] cash-in scene: champion {} (place {}), holder {} ({}), challenger {} ({}): cast {}, queued {}", ids[0],
          place[0], ids[1], place[1], ids[2], place[2], filled, queued);
  if (filled == 1)
    g_cash_scene = true, g_mitb_scene_holder = ids[1];
  return filled == 1;
}

// An object's block (y 6-59) of the game's act, kept, with its times moved: from[i] -> to[i], straight between them.
void RetimeBlock(u8 *b, size_t size, const std::vector<std::pair<int, int>> &map, bool still_ropes) {
  const auto be16 = [](const u8 *p) { return u32((p[0] << 8) | p[1]); };
  const auto put16 = [](u8 *p, int v) { p[0] = u8(v >> 8), p[1] = u8(v); };
  const auto at = [&](int t) {
    for (size_t i = 0; i + 1 < map.size(); ++i)
      if (t <= map[i + 1].first)
        return map[i].second + int((int64_t(t - map[i].first) * (map[i + 1].second - map[i].second)) /
                                   std::max(1, map[i + 1].first - map[i].first));
    return map.back().second + t - map.back().first;
  };
  if (size < 24 || std::memcmp(b, "YANM", 4) != 0 || b[9] != 0)
    return;
  const size_t len = Be32At(b + 4);
  static constexpr struct {
    u16 bit;
    u8 key, body;  // a key's bytes, the component's
    bool absolute;
  } kKind[] = {{0x8000, 4, 24, false}, {0x4000, 4, 8, false}, {0x2000, 8, 8, false}, {0x1000, 4, 8, false}, {0x0800, 2, 8, false},
               {0x0400, 2, 8, false},  {0x0200, 8, 8, true},  {0x0100, 8, 24, false}, {0x0010, 4, 8, false}, {0x0008, 2, 8, false}};
  u8 *y = b + 8;
  if (8 + len + 8 > size || len < 8)
    return;
  size_t o = Be32At(y + 4);
  for (u32 t = 0, n = be16(y + 2); t < n && o + 8 <= len; ++t) {
    const u32 flags = be16(y + o), track = be16(y + o + 2), hash = Be32At(y + o + 4);
    size_t c = o + 8;
    for (const auto &k : kKind) {
      if (!(flags & k.bit))
        continue;
      if (c + k.body > len)
        return;
      const size_t keys = Be32At(y + c), count = k.key == 2 ? be16(y + c + 4) : Be32At(y + c + 4);
      if (keys + count * k.key > len)
        return;
      if (still_ropes && hash == 0x0e5bf865 && k.bit == 0x0100)
        PutBe32At(y + c + 8, 0);  // (its moves' scale: he slides in under them)
      int was = 0, now = 0;
      for (size_t i = 0; i < count; ++i) {
        u8 *d = y + keys + i * k.key + (k.key == 8 ? 6 : k.key - 1);
        const int step = k.key == 8 ? int(be16(d)) : *d;
        if (k.absolute) {
          put16(d, at(step));
          continue;
        }
        was += step;
        const int next = std::clamp(at(was) - now, 0, k.key == 8 ? 65535 : 255);
        now += next;
        if (k.key == 8)
          put16(d, next);
        else
          *d = u8(next);
      }
      c += k.body;
    }
    if (track < 8)
      return;
    o += track;
  }
  size_t e = 8 + len;  // POF0, then YAT2: the events
  e += 8 + Be32At(b + e + 4);
  if (e + 20 > size || std::memcmp(b + e, "YAT2", 4) != 0)
    return;
  const u32 events = be16(b + e + 10);
  for (u32 i = 0; i < events && e + 20 + i * 8 + 8 <= size; ++i)
    put16(b + e + 20 + i * 8, at(int(be16(b + e + 20 + i * 8))));
}
}  // namespace

// the texts of the row and of its box (the string manager's hook)
uint32_t PauseCashText(uint32_t id) {
  if (id != kPauseCashText && !(g_pause_box_texts && id >= 27910 && id <= 27912))
    return 0;
  static u32 s_at[4] = {};
  const u32 slot = id == kPauseCashText ? 3 : id - 27910;
  if (!s_at[slot])
    s_at[slot] = REX_KERNEL_MEMORY()->SystemHeapAlloc(512, 0x10);
  if (!s_at[slot])
    return 0;
  std::string text = CashWord();
  if (id == 27911 || id == 27912) {
    static const Words5 kAsk = {{"{} cashes in the Money in the Bank briefcase! The match becomes a Triple Threat for the title.",
                                 "{} encaisse sa mallette Money in the Bank ! Le match devient un Triple Threat pour le titre.",
                                 "{} löst den Money in the Bank-Koffer ein! Das Match wird zum Triple Threat um den Titel.",
                                 "¡{} canjea el maletín de Money in the Bank! El combate pasa a ser un Triple Threat por el título.",
                                 "{} incassa la valigetta Money in the Bank! L'incontro diventa un Triple Threat per il titolo."}};
    static const Words5 kNote = {{"The match starts again after the scene.", "Le match reprend à zéro après la scène.",
                                  "Das Match beginnt nach der Szene von vorn.", "El combate empieza de nuevo tras la escena.",
                                  "L'incontro ricomincia dopo la scena."}};
    text = id == 27912 ? std::string(kNote()) : fmt::format(fmt::runtime(kAsk()), g_pause_name);
  }
  std::memset(bd::mem::at<char>(s_at[slot]), 0, 512);
  std::memcpy(bd::mem::at<char>(s_at[slot]), text.data(), std::min<size_t>(text.size(), 511));
  return s_at[slot];
}

extern "C" REX_FUNC(sub_82528690) {
  const u32 page = ctx.r3.u32, selected = ctx.r4.u32;
  const PPCContext in = ctx;
  __imp__sub_82528690(ctx, base);
  g_pause_row = false;
  g_pause_box = 0;
  const bool back = std::exchange(g_pause_back, false);
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 count = bd::mem::load<u32>(page + 44);
  std::array<u8, 104> played{};
  if (count < 2 || count >= 10 || bd::mem::load<u32>(page + 1012) != 0 || !PauseCashOffer(x, base, g_pause_offer, played))
    return;
  const u32 lines = bd::mem::load<u32>(page + 40);
  for (u32 k = count; k > 1; --k) {
    bd::mem::store<u32>(page + 1012 + k * 4, bd::mem::load<u32>(page + 1012 + (k - 1) * 4));
    std::memcpy(bd::mem::at<u8>(lines + k * 20), bd::mem::at<u8>(lines + (k - 1) * 20), 20);
  }
  bd::mem::store<u32>(page + 1012 + 4, kCashRow);
  PauseLine(page, 1, kPauseCashText, false);
  bd::mem::store<u32>(page + 44, count + 1);
  bd::mem::store<u32>(bd::mem::load<u32>(page + 36) + 32, count + 1);
  const u32 line = bd::mem::load<u32>(selected);
  bd::mem::store<u32>(selected, back ? 1 : line >= 1 ? line + 1 : line);
  g_pause_row = true;
  g_pause_name = NameOf(x, base, g_pause_offer.holder);
  BD_INFO("[univers] pause menu: CASH IN offered ({} on {}, title {})", g_pause_offer.holder, g_pause_offer.champion, g_pause_offer.title);
}

extern "C" REX_FUNC(sub_8250B450) {
  const bool ours = g_pause_row && ctx.r4.u32 == kCashRow;
  if (ours) {
    ctx.r4.u64 = 6;  // (NEXT MATCH's box)
    g_pause_box_texts = true;
  }
  __imp__sub_8250B450(ctx, base);
  if (ours) {
    g_pause_box_texts = false;
    g_pause_box = ctx.r3.u32;
  }
}

extern "C" REX_FUNC(sub_8250BE80) {
  if (g_pause_box && ctx.r4.u32 <= 1) {
    if (ctx.r4.u32 == 0) {
      PPCContext x = ctx;
      x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
      if (!PauseCashNow(x, base)) {
        BD_WARN("[univers] cash-in from the pause menu: no longer possible");
        ctx.r4.u64 = 1;
      }
    }
    g_pause_box = 0;
    g_pause_back = ctx.r4.u32 == 1;
  }
  __imp__sub_8250BE80(ctx, base);
}

// the result: the match stopped for a cash-in isn't noted; a Triple Threat left before its end is one on one again
extern "C" REX_FUNC(sub_826C95E0) {
  const u32 mgr = bd::mem::try_load<u32>(kCashManager);
  const PPCContext in = ctx;
  if (mgr && g_pause_cash.again) {
    const u32 was = bd::mem::load<u32>(mgr + 5048);
    bd::mem::store<u32>(mgr + 5048, 0);
    __imp__sub_826C95E0(ctx, base);
    bd::mem::store<u32>(mgr + 5048, 1);
    BD_INFO("[univers] cash-in from the pause menu: the match stopped isn't noted (next match flag {} -> 1)", was);
    return;
  }
  const bool next = mgr && bd::mem::load<u32>(mgr + 5048) == 1;
  __imp__sub_826C95E0(ctx, base);
  if (!g_pause_cash.on)
    return;
  const PauseCash was = std::exchange(g_pause_cash, PauseCash{});
  g_cash_scene = false, g_mitb_scene_holder = 512;
  PPCContext x = in;
  x.r1.u32 = (x.r1.u32 - 0x1000) & ~0xFu;
  const u32 entry = MysteryEntry(x, base, was.match);
  if (next || !entry || bd::mem::load<u8>(entry + 3) != 1 || bd::mem::load<u8>(entry + 2) != 3)
    return;  // (played, or simulated)
  std::memcpy(bd::mem::at<u8>(entry), was.was.data(), was.was.size());
  BD_INFO("[univers] cash-in from the pause menu: left before its end, match {} is one on one again, {} keeps the briefcase", was.match,
          was.c.holder);
}

extern "C" REX_FUNC(sub_826BAF28) {
  if (g_pause_cash.again && ctx.r3.u32 == bd::mem::try_load<u32>(kCashManager)) {
    ctx.r3.u64 = g_pause_cash.match;
    return;
  }
  __imp__sub_826BAF28(ctx, base);
}

REX_EXTERN(__imp__sub_826BFFB0);  // a match of the card loaded (manager, match, 1 = the next one unplayed after it)
extern "C" REX_FUNC(sub_826BFFB0) {
  if (g_pause_cash.again) {
    BD_INFO("[univers] cash-in from the pause menu: match {} loaded again", g_pause_cash.match);
    ctx.r4.u64 = g_pause_cash.match;
    ctx.r5.u64 = 0;
  }
  __imp__sub_826BFFB0(ctx, base);
}
// (sub_826C9050's hook) not simulated: it is about to be played again
bool PauseCashKeeps(uint32_t match) {
  if (!g_pause_cash.again || g_pause_cash.match != match)
    return false;
  BD_INFO("[univers] cash-in from the pause menu: match {} not simulated", match);
  return true;
}

extern "C" REX_FUNC(sub_826C1578) {
  const u32 mgr = ctx.r3.u32;
  g_cash_scene = false, g_mitb_scene_holder = 512;
  if (!g_pause_cash.again) {
    if (g_pause_cash.on)  // (another match)
      g_pause_cash = {};
    __imp__sub_826C1578(ctx, base);
    return;
  }
  BD_INFO("[univers] cash-in from the pause menu: match {} is prepared (card's {})", bd::mem::load<u8>(mgr + 32), g_pause_cash.match);
  g_cash_queue = true;
  bd::mem::store<u32>(mgr + 5020, 1);
  __imp__sub_826C1578(ctx, base);
  bd::mem::store<u32>(mgr + 5020, 0);
  g_cash_queue = false;
  g_pause_cash.again = false;
  g_pause_cash.on = true;
}
bool OurCashScene(PPCContext &ctx, u8 *base) {
  if (!g_cash_queue || ctx.r4.u32 != 1 || ctx.r5.u32 != 42)
    return false;
  ctx.r3.u64 = QueueCashScene(ctx, base) ? 1 : 0;
  return true;
}

// The show's opening (its video and pyros) plays before the evening's first match (sub_826BB090: none played yet, match 0):
// a first match played again for a cash-in had it a second time, before the scene (test 36).
REX_EXTERN(__imp__sub_826BB090);
extern "C" REX_FUNC(sub_826BB090) {
  __imp__sub_826BB090(ctx, base);
  if (ctx.r3.u32 && (g_pause_cash.on || g_pause_cash.again)) {
    BD_INFO("[univers] cash-in from the pause menu: the show's opening isn't played again");
    ctx.r3.u64 = 0;
  }
}

// The scene's camera (test 34, iMrBurn: "la caméra est bien au début mais apres faut corriger"): in an arena with a
// raised ramp (RAW: 1.8 m) the game raises a scene's camera on the ramp (its command 338 at the cuts: 18 = 1.8 m, then 0
// in the ring; every act of the game has it, a converted one doesn't), and ours stayed raised in the ring by ~1.7 m.
// The first shot, on the ramp (eye at z > 1000), is left as it is; the others are put at the ring's height, the scene's
// own (y -120, sub_826EDF60). Animated camera: +324 its act, +560 the eye in the act, +1168 where the act is put.
REX_EXTERN(__imp__sub_8236CEC8);  // the animated camera's matrix made (camera, out)
extern "C" REX_FUNC(sub_8236CEC8) {
  constexpr float kRing = -120;
  const u32 cam = ctx.r3.u32;
  if (!g_cash_scene || !bd::mem::load<u32>(cam + 1440) || bd::mem::load<u32>(cam + 324) != kCashAct) {
    __imp__sub_8236CEC8(ctx, base);
    return;
  }
  const bool ramp = bd::mem::load<float>(cam + 568) > 1000;
  const float was = bd::mem::load<float>(cam + 1172);
  static int s_told = -1;
  if (s_told != int(ramp)) {
    s_told = int(ramp);
    BD_INFO("[univers] cash-in scene: camera {}, eye y {:.0f} z {:.0f}, the game's height {:.0f} (+376 {:.0f}, +1220 {:.0f})",
            ramp ? "on the ramp" : "in the ring: -120", bd::mem::load<float>(cam + 564), bd::mem::load<float>(cam + 568), was,
            bd::mem::load<float>(cam + 376), bd::mem::load<float>(cam + 1220));
  }
  // (where the game has the people, twice a second: test 36 showed Kane and the referee further apart than in the act)
  if (static u32 s_calls = 0; ++s_calls % 30 == 0) {
    std::string line;
    for (const u32 k : {0u, 1u, 2u, 6u})
      if (const u32 a = bd::mem::try_load<u32>(0x8317B770 + k * 4))
        if (const u32 p = bd::mem::try_load<u32>(a + 768), m = bd::mem::try_load<u32>(a + 120); p && m)
          line += fmt::format(" | {}: {:.0f} {:.0f} {:.0f}, body {:.0f} {:.0f} {:.0f}", k, bd::mem::load<float>(p),
                              bd::mem::load<float>(p + 4), bd::mem::load<float>(p + 8), bd::mem::load<float>(m + 48),
                              bd::mem::load<float>(m + 52), bd::mem::load<float>(m + 56));
    BD_INFO("[univers] cash-in scene: eye {:.0f} {:.0f} {:.0f}{}", bd::mem::load<float>(cam + 560),
            bd::mem::load<float>(cam + 564), bd::mem::load<float>(cam + 568), line);
  }
  if (!ramp)
    bd::mem::store<float>(cam + 1172, kRing);
  __imp__sub_8236CEC8(ctx, base);
  bd::mem::store<float>(cam + 1172, was);
}

// the act 32239 being registered (data: the game's, unpacked): ours instead, with the game's briefcase and ropes
uint32_t CashSceneFor(uint32_t act, uint32_t data) {
  if (act != kCashAct || !g_cash_scene || !data)
    return 0;
  static u32 s_plain = 0, s_packed = 0;
  if (!s_plain || !s_packed) {
    const std::vector<u8> ours = Wwe12ShippedFile(105, "32239.bin");
    if (ours.size() < 0x70) {
      BD_WARN("[univers] cash-in scene: not in the exe, the game's own plays");
      return 0;
    }
    std::vector<u8> bytes = WithGameObjects(ours, data);
    std::fill(bytes.begin() + 0x4C, bytes.begin() + 0x5C, u8(0));
    std::memcpy(bytes.data() + 0x4C, "32239", 5);
    const u32 n = Be32At(bytes.data() + 0x48), first = Be32At(bytes.data() + 0x0C);
    for (u32 i = 0; i < n; ++i) {
      const u8 *e = bytes.data() + 0x70 + 0x28 * i;
      const std::string name((const char *)e + 4, 8);
      const size_t at = size_t(first) + Be32At(e + 0x24), size = size_t((e[2] << 8) | e[3]) * 32;
      if (at + size > bytes.size())
        return 0;
      if (name == "00000016")
        RetimeBlock(bytes.data() + at, size, {{0, 0}, {429, 560}, {870, 1146}}, true);
    }
    const std::vector<u8> zl = ZlibStored(bytes);
    s_plain = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(bytes.size()), 0x20);
    s_packed = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(zl.size()), 0x20);
    if (!s_plain || !s_packed)
      return 0;
    std::memcpy(bd::mem::at<u8>(s_plain), bytes.data(), bytes.size());
    std::memcpy(bd::mem::at<u8>(s_packed), zl.data(), zl.size());
    BD_INFO("[univers] cash-in scene: {} blocks, {} bytes", n, bytes.size());
  }
  t_replaced.push_back({act, {0, s_packed}});
  BD_INFO("[univers] cash-in scene: act {} plays WWE 2K25's", act);
  return s_plain;
}
