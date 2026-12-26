// CREATE AN ENTRANCE: a MITB ENTRANCE row (2.0, 2026-12-26; asked by the user after BryanCisf's SvR 2011 port, credit in
// THIRD_PARTY.md), and the entrance with the Money in the Bank briefcase of its holders in Universe mode.
// Included at the end of wwe12_universe.cpp.
//
// The row. EASY's screen (sub_829F04F0) has a row widget at screen + 256 and one item per row, by *value*: 0 MOTION,
// 1 CHAMPION, 2 MULTI-TITLE, 3 MOVIE, 4 MUSIC, 5 SAVE; the value under the cursor is screen + 92. Our row is an item of
// value 6 after MULTI-TITLE. Its picture: the layout's record 55 (a superstar's rows, elements 156-178) is followed in
// memory by record 56 (a team's, 179-193), never drawn at the same time; record 55 is made to count them too, one frame /
// cursor / label / value of record 56 become the new row's (copies of the MOVIE row's), the others are hidden, and the
// rows below move down by one step (40). All of it is put back when the screen closes.
// A on the row: the game's own MOTION list, with our list and our choice in its place during the calls (Swap).
// The choice is kept in mitb_entrances.txt next to the save ("<superstar> <name of the entrance>"), never in the save.

REX_EXTERN(__imp__sub_82A05AC0);  // the rows made (widget, layout, team)
REX_EXTERN(__imp__sub_829F8AA0);  // a row widget from a table (widget, layout, 0, table)
REX_EXTERN(__imp__sub_82A05900);  // the rows and lists taken down (screen + 208)
REX_EXTERN(__imp__sub_82A057F0);  // a row's value text (widget, value, text)
REX_EXTERN(__imp__sub_829F8620);  // a row widget: drawn again
REX_EXTERN(__imp__sub_829F0F88);  // the lists filled and the superstar's choices found (screen)
REX_EXTERN(__imp__sub_829EFF18);  // the rows' value texts (screen)
REX_EXTERN(sub_829EFF18);         // ... with ours (below)
REX_EXTERN(__imp__sub_829EFC30);  // changed since the screen opened?
REX_EXTERN(__imp__sub_829F3428);  // A on a row, and its list while open
REX_EXTERN(__imp__sub_829F1778);  // a list screen made (object, {type, index, list, ...})
REX_EXTERN(__imp__sub_829F0D10);  // the preview button (screen + 28)
REX_EXTERN(__imp__sub_829FEB48);  // an item added (list, value, text, copy, flags, icon)
REX_EXTERN(__imp__sub_823F8270);  // a match place's Superstar, 1/2 (-> sub_8267CD30: the record, +16 id x 100 + ...)
REX_EXTERN(__imp__sub_8267CD30);
const std::vector<std::pair<int, std::string>> &Wwe12ModEntrances();  // wwe12_arena_pages.cpp

REXCVAR_DEFINE_BOOL(wwe12_universe_mitb_entrance, true, "WWE12",
                    "CREATE AN ENTRANCE gets a MITB ENTRANCE row; in Universe mode the holder of a Money in the Bank "
                    "briefcase comes in with it (2.0). Off: the game's.");

namespace {
namespace mitb_row {
namespace fs = std::filesystem;
constexpr u32 kStarTable = 0x82069DAC;  // {record 55, 6 rows, kind 4, labels 168, -1, cursors 162, ...}
constexpr u32 kEl = 240, kKept = 180;   // an element; its part that is the layout's (after it: hidden, colour, text)
constexpr u32 kFirst = 156, kTeamFirst = 179, kTeamEnd = 194;
constexpr u32 kFrame = 179, kCursor = 183, kLabel = 187, kValue = 191;  // the new row's
constexpr u32 kFrom[4] = {159, 165, 171, 177}, kNew[4] = {kFrame, kCursor, kLabel, kValue};
constexpr u32 kMoved[] = {159, 160, 161, 165, 166, 167, 171, 172, 173, 177, 178};
constexpr float kStep = 40;
constexpr int kValueRow = 6;

struct State {
  u32 widget = 0, layout = 0;  // the open screen's (0: the game's six rows)
  u32 id = 512;
  int index = 0, opened = 0;
  bool opening = false;
};
State g_s;
struct Kept {
  u32 layout = 0, flat = 0;
  std::array<std::array<u8, kKept>, 4> els;
};
Kept g_kept;
std::vector<std::string> g_names;  // the list's rows: "" automatic, "-" his usual entrance, else the entrance's name

bool On() { return Enabled() && REXCVAR_GET(wwe12_universe_mitb_entrance); }
u32 Screen() { return g_s.widget ? g_s.widget - 256 : 0; }
float Y(u32 flat, u32 k) { return bd::mem::load<float>(flat + k * kEl + 8); }
void SetY(u32 flat, u32 k, float y) { bd::mem::store<float>(flat + k * kEl + 8, y); }
bool Near(float a, float b) { return a > b - 0.5f && a < b + 0.5f; }

u32 Text(const std::string &t) {  // a guest copy, one per text
  static std::map<std::string, u32> s;
  u32 &at = s[t];
  if (!at) {
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(u32(t.size() + 1), 4);
    if (at)
      std::memcpy(bd::mem::at<char>(at), t.c_str(), t.size() + 1);
  }
  return at;
}
void PutText(u32 flat, u32 k, u32 text) {
  const u32 e = flat + k * kEl;
  bd::mem::store<u32>(e + 200, text);
  bd::mem::store<u32>(e + 228, bd::mem::load<u32>(e + 228) & ~0x10u);
}
std::string RowName() {
  static const Words5 kWord = {{"MITB ENTRANCE", "ENTRÉE MITB", "MITB-EINZUG", "ENTRADA MITB", "ENTRATA MITB"}};
  return kWord();
}

// the layout is the one we know, and as the game made it
bool Known(u32 layout) {
  const u32 records = bd::mem::load<u32>(layout + 4), flat = bd::mem::load<u32>(layout + 8);
  if (!records || !flat || bd::mem::load<u32>(layout + 20) <= 56 || bd::mem::load<u32>(layout + 24) < kTeamEnd)
    return false;
  const u32 a = records + 55 * 144, b = records + 56 * 144;
  if (bd::mem::load<u32>(a + 112) != flat + kFirst * kEl || bd::mem::load<u32>(a + 76) != kTeamFirst - kFirst ||
      bd::mem::load<u32>(b + 112) != flat + kTeamFirst * kEl || bd::mem::load<u32>(b + 76) != kTeamEnd - kTeamFirst)
    return false;
  const float y0 = Y(flat, 168);
  for (u32 i = 0; i < 6; ++i)
    if (!Near(Y(flat, 168 + i), y0 + i * kStep) || !Near(Y(flat, 162 + i), Y(flat, 162) + i * kStep) ||
        (i < 5 && !Near(Y(flat, 174 + i), Y(flat, 174) + i * kStep)) ||
        !Near(Y(flat, 156 + i), Y(flat, 156) + i * kStep))
      return false;
  return true;
}
void PutBack(u32 layout) {
  if (!g_kept.layout || g_kept.layout != layout)
    return;
  const u32 flat = g_kept.flat;
  g_kept.layout = 0;
  if (bd::mem::try_load<u32>(layout + 8) != flat || !Near(Y(flat, 159), Y(flat, 158) + 2 * kStep))
    return;  // (another layout since, or read again from its file)
  for (const u32 k : kMoved)
    SetY(flat, k, Y(flat, k) - kStep);
  for (u32 i = 0; i < 4; ++i)
    std::memcpy(bd::mem::at<u8>(flat + kNew[i] * kEl), g_kept.els[i].data(), kKept);
  bd::mem::store<u32>(bd::mem::load<u32>(layout + 4) + 55 * 144 + 76, kTeamFirst - kFirst);
}
void AddRow(u32 layout) {
  const u32 flat = bd::mem::load<u32>(layout + 8);
  g_kept.layout = layout;
  g_kept.flat = flat;
  for (u32 i = 0; i < 4; ++i) {
    u8 *to = bd::mem::at<u8>(flat + kNew[i] * kEl);
    std::memcpy(g_kept.els[i].data(), to, kKept);
    std::memcpy(to, bd::mem::at<u8>(flat + kFrom[i] * kEl), kEl);
  }
  for (const u32 k : kMoved)
    SetY(flat, k, Y(flat, k) + kStep);
  for (u32 k = kTeamFirst; k < kTeamEnd; ++k)
    bd::mem::store<u32>(flat + k * kEl + 180, std::find(std::begin(kNew), std::end(kNew), k) == std::end(kNew));
  bd::mem::store<u32>(bd::mem::load<u32>(layout + 4) + 55 * 144 + 76, kTeamEnd - kFirst);
  PutText(flat, kLabel, Text(RowName()));
  PutText(flat, kValue, 0);
}

// ---- the choices ---------------------------------------------------------------------------------------------------

fs::path ChoicesFile() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator() || state->emulator()->user_data_root().empty())
    return {};
  return state->emulator()->user_data_root() / "mitb_entrances.txt";
}
std::map<u32, std::string> ReadChoices() {
  std::map<u32, std::string> r;
  std::ifstream f(ChoicesFile());
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    const size_t s = line.find(' ');
    const u32 id = u32(std::strtoul(line.c_str(), nullptr, 10));
    if (s != std::string::npos && s && s + 1 < line.size() && id < 512)
      r[id] = line.substr(s + 1);
  }
  return r;
}
void WriteChoices(const std::map<u32, std::string> &all) {
  const fs::path p = ChoicesFile();
  if (p.empty())
    return;
  fs::path tmp = p;
  tmp += ".tmp";
  bool ok = false;
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    for (const auto &[id, name] : all)
      f << id << ' ' << name << '\n';
    f.flush();
    ok = bool(f);
  }
  std::error_code ec;
  if (ok)
    fs::rename(tmp, p, ec);
  if (!ok || ec)
    BD_WARN("[univers] MITB entrances: file not written");
}

std::vector<std::pair<int, std::string>> Entrances() {  // the installed entrances with the briefcase
  std::vector<std::pair<int, std::string>> r;
  for (const auto &e : Wwe12ModEntrances())
    if (e.second.find("MITB") != std::string::npos || e.second.find("MONEY IN THE BANK") != std::string::npos)
      r.push_back(e);
  std::sort(r.begin(), r.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
  return r;
}
int Numbered(const std::string &name) {
  for (const auto &e : Entrances())
    if (e.second == name)
      return e.first;
  return 0;
}
// AUTOMATIC: the one made for him (its name ends with his), else a generic one for a woman, a hero or a villain
int Automatic(const PPCContext &in, u8 *base, u32 id) {
  if (id >= 512)
    return 0;
  const auto all = Entrances();
  std::string his = NameOf(in, base, id);
  for (char &c : his)
    c = char(toupper(u8(c)));
  if (!his.empty() && his != "?" && his != "--")
    for (const auto &e : all)
      if (e.second == "MITB " + his)
        return e.first;
  const u32 c = Call(in, base, __imp__sub_82A32DB0, id);
  const std::string kind = IsWoman(in, base, id) ? "GENERIC FEMALE"
                           : c && bd::mem::load<u8>(c + 29) != 0 ? "GENERIC HEEL"
                                                                 : "GENERIC FACE";
  for (const std::string &want : {kind, std::string(kind == "GENERIC HEEL" ? "GENERIC FACE" : "")}) {
    std::vector<int> fits;
    for (const auto &e : all)
      if (!want.empty() && e.second.find(want) != std::string::npos)
        fits.push_back(e.first);
    if (!fits.empty())
      return fits[id % fits.size()];
  }
  return 0;
}
int EntranceOf(const PPCContext &in, u8 *base, u32 id) {  // 0: his usual one
  const auto all = ReadChoices();
  const auto it = all.find(id);
  if (it != all.end() && it->second == "-")
    return 0;
  if (it != all.end())
    if (const int n = Numbered(it->second))
      return n;
  return Automatic(in, base, id);
}

// ---- our list, as the game's lists are: +0 count, +4 room, +8 items, +12 heap, +16 title {text, own length, heap}; an
// item: +0 value, +4 flags, +8 icon, +12 text {as the title} -----------------------------------------------------------

constexpr u32 kMost = 200;
u32 List() {
  static u32 s = 0;
  if (!s && (s = REX_KERNEL_MEMORY()->SystemHeapAlloc(32 + kMost * 24, 16)))
    std::memset(bd::mem::at<u8>(s), 0, 32 + kMost * 24);
  return s;
}
void FillList(const PPCContext &in, u8 *base, u32 screen) {
  const u32 list = List(), items = list + 32;
  if (!list)
    return;
  const u32 motions = screen + 2392;
  const u32 at = bd::mem::load<u32>(screen + 136);
  const u32 usual = at < bd::mem::load<u32>(motions) ? bd::mem::load<u32>(bd::mem::load<u32>(motions + 8) + at * 24) : 0;
  g_names.clear();
  const auto add = [&](u32 value, const std::string &text, const std::string &name) {
    if (g_names.size() >= kMost)
      return;
    const u32 i = items + u32(g_names.size()) * 24;
    bd::mem::store<u32>(i, value);
    bd::mem::store<u32>(i + 4, 0);
    bd::mem::store<u32>(i + 8, 0xFFFFFFFF);
    bd::mem::store<u32>(i + 12, Text(text));
    bd::mem::store<u32>(i + 16, 0);
    bd::mem::store<u32>(i + 20, bd::mem::load<u32>(motions + 12));
    g_names.push_back(name);
  };
  const int automatic = Automatic(in, base, g_s.id);
  static const Words5 kAuto = {{"AUTOMATIC", "AUTOMATIQUE", "AUTOMATISCH", "AUTOMÁTICA", "AUTOMATICA"}};
  static const Words5 kUsual = {
      {"USUAL ENTRANCE", "ENTRÉE HABITUELLE", "ÜBLICHER EINZUG", "ENTRADA HABITUAL", "ENTRATA ABITUALE"}};
  // (which one it is, said on the row: "AUTO: THE MIZ")
  std::string first = kAuto();
  for (const auto &[number, name] : Entrances())
    if (automatic && number == automatic)
      first = "AUTO: " + (name.rfind("MITB ", 0) == 0 ? name.substr(5) : name);
  add(automatic ? u32(automatic) : usual, first, "");
  add(usual, kUsual(), "-");
  for (const auto &[number, name] : Entrances())
    add(u32(number), name, name);
  bd::mem::store<u32>(list, u32(g_names.size()));
  bd::mem::store<u32>(list + 4, kMost);
  bd::mem::store<u32>(list + 8, items);
  bd::mem::store<u32>(list + 12, bd::mem::load<u32>(motions + 12));
  bd::mem::store<u32>(list + 16, Text(RowName()));
  bd::mem::store<u32>(list + 20, 0);
  bd::mem::store<u32>(list + 24, bd::mem::load<u32>(motions + 24));
}

// The MOTION row's list and choice replaced by ours while the game's code runs.
struct Swap {
  u32 screen;
  std::array<u8, 28> list;
  u32 index;
  explicit Swap(u32 s) : screen(s), index(bd::mem::load<u32>(s + 136)) {
    std::memcpy(list.data(), bd::mem::at<u8>(s + 2392), 28);
    std::memcpy(bd::mem::at<u8>(s + 2392), bd::mem::at<u8>(List()), 28);
    bd::mem::store<u32>(s + 136, u32(g_s.index));
    bd::mem::store<u32>(s + 92, 0);
  }
  ~Swap() {
    g_s.index = int(std::min<u32>(bd::mem::load<u32>(screen + 136), g_names.empty() ? 0 : u32(g_names.size()) - 1));
    std::memcpy(bd::mem::at<u8>(screen + 2392), list.data(), 28);
    bd::mem::store<u32>(screen + 136, index);
    bd::mem::store<u32>(screen + 92, u32(kValueRow));
  }
};
bool Ours(u32 screen) {
  return g_s.widget && screen == Screen() && List() && !g_names.empty() &&
         bd::mem::load<u32>(screen + 92) == u32(kValueRow);
}
void Refresh(const PPCContext &in, u8 *base, u32 screen) {
  PPCContext x = in;
  x.r3.u64 = screen;
  sub_829EFF18(x, base);
}
}  // namespace mitb_row
}  // namespace

extern "C" REX_FUNC(sub_82A05AC0) {
  const PPCContext in = ctx;
  const u32 widget = in.r3.u32, layout = in.r4.u32;
  mitb_row::PutBack(layout);
  mitb_row::g_s = {};
  const bool ours = in.r5.u32 != 1 && mitb_row::On();
  if (ours && mitb_row::Known(layout)) {
    mitb_row::g_s.widget = widget;
    mitb_row::g_s.layout = layout;
    mitb_row::AddRow(layout);
  } else if (ours) {
    BD_WARN("[univers] MITB ENTRANCE row: this screen's layout isn't the one known, the game's rows are kept");
  }
  __imp__sub_82A05AC0(ctx, base);
  if (!mitb_row::g_s.widget)
    return;
  // the item of value 6, after MULTI-TITLE (the items differ by their value only)
  const u32 list = widget + 304;
  Call(in, base, __imp__sub_829FEB48, list, u32(mitb_row::kValueRow), 0, 0, 0, 0xFFFFFFFF);
  const u32 items = bd::mem::load<u32>(list + 8);
  static constexpr u32 kOrder[7] = {0, 1, 2, 6, 3, 4, 5};
  if (bd::mem::load<u32>(list) == 7 && items)
    for (u32 i = 0; i < 7; ++i)
      bd::mem::store<u32>(items + i * 24, kOrder[i]);
  Call(in, base, __imp__sub_829F8620, widget);
  BD_INFO("[univers] MITB ENTRANCE row added ({} rows, {} items)", bd::mem::load<u32>(widget + 32),
          bd::mem::load<u32>(list));
}

// The row widget made from the superstar's table: seven rows for ours, then each row's own elements.
extern "C" REX_FUNC(sub_829F8AA0) {
  const u32 widget = ctx.r3.u32;
  if (ctx.r6.u32 != mitb_row::kStarTable || !widget || widget != mitb_row::g_s.widget) {
    __imp__sub_829F8AA0(ctx, base);
    return;
  }
  static u32 s_table = 0;
  if (!s_table)
    s_table = REX_KERNEL_MEMORY()->SystemHeapAlloc(48, 16);
  if (!s_table) {
    __imp__sub_829F8AA0(ctx, base);
    return;
  }
  std::memcpy(bd::mem::at<u8>(s_table), bd::mem::at<u8>(mitb_row::kStarTable), 44);
  bd::mem::store<u32>(s_table + 4, 7);
  ctx.r6.u64 = s_table;
  // (made with numbers in a row, the seventh would be on the first value's text: its look is kept)
  const u32 flat = bd::mem::load<u32>(mitb_row::g_s.layout + 8);
  std::array<std::array<u8, 20>, 2> look;
  static constexpr u32 kTouched[2] = {168, 174};
  for (u32 i = 0; i < 2; ++i)
    std::memcpy(look[i].data(), bd::mem::at<u8>(flat + kTouched[i] * mitb_row::kEl + 180), 20);
  __imp__sub_829F8AA0(ctx, base);
  for (u32 i = 0; i < 2; ++i)
    std::memcpy(bd::mem::at<u8>(flat + kTouched[i] * mitb_row::kEl + 180), look[i].data(), 20);
  static constexpr u32 kLabels[7] = {168, 169, 170, mitb_row::kLabel, 171, 172, 173};
  static constexpr u32 kCursors[7] = {162, 163, 164, mitb_row::kCursor, 165, 166, 167};
  const u32 rows = bd::mem::load<u32>(widget + 36);
  for (u32 i = 0; rows && i < 7 && i < bd::mem::load<u32>(widget + 32); ++i) {
    bd::mem::store<u32>(rows + i * 56 + 12, kLabels[i]);
    bd::mem::store<u32>(rows + i * 56 + 20, kCursors[i]);
  }
}

extern "C" REX_FUNC(sub_82A05900) {
  if (mitb_row::g_s.widget && ctx.r3.u32 + 48 == mitb_row::g_s.widget) {
    mitb_row::PutBack(mitb_row::g_s.layout);
    mitb_row::g_s = {};
  }
  __imp__sub_82A05900(ctx, base);
}

extern "C" REX_FUNC(sub_82A057F0) {
  if (!mitb_row::g_s.widget || ctx.r3.u32 != mitb_row::g_s.widget) {
    __imp__sub_82A057F0(ctx, base);
    return;
  }
  const u32 value = ctx.r4.u32;
  if (value < 5 || value == u32(mitb_row::kValueRow))  // (the game finds the element by the row's place)
    mitb_row::PutText(bd::mem::load<u32>(mitb_row::g_s.layout + 8), value < 5 ? 174 + value : mitb_row::kValue,
                      ctx.r5.u32);
}

extern "C" REX_FUNC(sub_829F0F88) {
  const PPCContext in = ctx;
  __imp__sub_829F0F88(ctx, base);
  const u32 screen = in.r3.u32;
  if (!mitb_row::g_s.widget || screen != mitb_row::Screen())
    return;
  auto &s = mitb_row::g_s;
  s.id = bd::mem::load<u32>(screen + 84);
  mitb_row::FillList(in, base, screen);
  const auto all = mitb_row::ReadChoices();
  const auto it = all.find(s.id);
  s.index = 0;
  for (size_t i = 1; it != all.end() && i < mitb_row::g_names.size(); ++i)
    if (mitb_row::g_names[i] == it->second)
      s.index = int(i);
  s.opened = s.index;
  BD_INFO("[univers] MITB ENTRANCE of superstar {}: {} of {} choices", s.id, s.index, mitb_row::g_names.size());
}

extern "C" REX_FUNC(sub_829EFF18) {
  const PPCContext in = ctx;
  __imp__sub_829EFF18(ctx, base);
  const auto &s = mitb_row::g_s;
  if (!s.widget || in.r3.u32 != mitb_row::Screen() || mitb_row::g_names.empty() || !mitb_row::List())
    return;
  mitb_row::PutText(bd::mem::load<u32>(s.layout + 8), mitb_row::kValue,
                    bd::mem::load<u32>(mitb_row::List() + 32 + u32(s.index) * 24 + 12));
}

extern "C" REX_FUNC(sub_829F3428) {
  const PPCContext in = ctx;
  const u32 screen = in.r3.u32;
  if (!mitb_row::Ours(screen)) {
    __imp__sub_829F3428(ctx, base);
    return;
  }
  const u32 before = bd::mem::load<u32>(screen + 88);
  {
    mitb_row::Swap swap(screen);
    mitb_row::g_s.opening = true;
    __imp__sub_829F3428(ctx, base);
    mitb_row::g_s.opening = false;
  }
  if (before && !bd::mem::load<u32>(screen + 88)) {  // the list closed: the texts again, MOTION's own too
    mitb_row::Refresh(in, base, screen);
    BD_INFO("[univers] MITB ENTRANCE of superstar {}: choice {}", mitb_row::g_s.id, mitb_row::g_s.index);
  }
}

extern "C" REX_FUNC(sub_829F1778) {
  if (mitb_row::g_s.opening && ctx.r4.u32)
    bd::mem::store<u32>(ctx.r4.u32 + 8, mitb_row::List());  // (it keeps the list's address)
  __imp__sub_829F1778(ctx, base);
}

extern "C" REX_FUNC(sub_829F0D10) {
  const u32 screen = ctx.r3.u32 - 28;
  if (!mitb_row::Ours(screen)) {
    __imp__sub_829F0D10(ctx, base);
    return;
  }
  mitb_row::Swap swap(screen);
  __imp__sub_829F0D10(ctx, base);
}

extern "C" REX_FUNC(sub_829EFC30) {
  const bool changed = mitb_row::g_s.widget && ctx.r3.u32 == mitb_row::Screen() &&
                       mitb_row::g_s.index != mitb_row::g_s.opened;
  __imp__sub_829EFC30(ctx, base);
  if (changed)
    ctx.r3.u64 = 1;
}

// from wwe12_attire_entrances.cpp's sub_829F14C8 (EASY's choices written): ours too
void Wwe12MitbEntranceSave(uint32_t screen) {
  auto &s = mitb_row::g_s;
  if (!s.widget || screen != mitb_row::Screen() || s.index == s.opened || size_t(s.index) >= mitb_row::g_names.size())
    return;
  auto all = mitb_row::ReadChoices();
  const std::string &name = mitb_row::g_names[s.index];
  if (name.empty())
    all.erase(s.id);
  else
    all[s.id] = name;
  mitb_row::WriteChoices(all);
  s.opened = s.index;
  BD_INFO("[univers] MITB ENTRANCE of superstar {} saved: {}", s.id, name.empty() ? std::string("automatic") : name);
}

// from wwe12_attire_entrances.cpp's sub_828C7EC0 (each place's entrance block at a match's start): the briefcase's
// holders in Universe mode. `block`: the first place's block, 280 bytes each (+16 the entrance, +195 a created one).
void Wwe12MitbEntrances(const PPCContext &in, uint8_t *base, uint32_t blocks) {
  g_mitb_match_holders.clear();
  if (!mitb_row::On() || bd::mem::try_load<u32>(kInUniverseFlag) != 1)
    return;
  const u32 u = UniverseBlock(in, base);
  if (!u)
    return;
  for (u32 place = 0; place < 6; ++place) {
    const u32 rec = Call(in, base, __imp__sub_8267CD30, Call(in, base, __imp__sub_823F8270, place));
    const u32 key = rec ? bd::mem::load<u32>(rec + 16) : 51200, id = key / 100;
    if (id >= 512 || !HoldsBriefcase(in, base, u, id))
      continue;
    g_mitb_match_holders.push_back(id);
    const int n = mitb_row::EntranceOf(in, base, id);
    if (n) {
      bd::mem::store<u16>(blocks + place * 280 + 16, u16(n));
      bd::mem::store<u8>(blocks + place * 280 + 195, 0);
    }
    BD_INFO("[univers] place {}: {} holds the briefcase: entrance {}", place, id,
            n ? std::to_string(n) : std::string("his usual one"));
  }
}
