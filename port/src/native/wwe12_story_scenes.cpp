// Added scenes for the Story Designer (Create a Story), 2.0: the ones of WWE '13, 2K14 and 2K15 WWE '12 hasn't, made by
// the player from their own disc in the Mod Maker (type=scenes, port/src/modmaker/scenes12.h; the idea: Kaiko's SvR
// 2011 PC port; docs/etude_story_designer_univers.md section 3). wwe12_story_scenes = false (the default until it has
// been tried in the game): nothing is read, the game's own library.
//
// A scene needs its script and tracks (/EVPx/N, /EVZx/N: the game tries every letter, sub_828CCC10), a record in the
// library (pac\menu\sas.pac SASE/DATA, piece 0, in one of the 17 categories the game knows), its place (piece 6), its
// question's row (piece 3) and its texts. The files are given to MountEntrances (wwe12_arena_pages.cpp), which appends
// them to served copies of RSC0-3.pac / evtobj.pac / sas.pac; the texts get numbers from kStoryText, which no
// string.pac table has (the attires' are from 60000), answered by the text lookup hook of wwe12_superstar_mods.cpp.
//
// A story keeps its scenes' numbers. With the mod (or the option) taken out the game would stop: it reads the record
// (sub_82787468) and loads the script without checking them. At the bottom, always on: a scene that isn't there plays
// one of the game's own talking scenes, chosen by the moment's people; the story isn't changed, so the scene is back
// with its mod. The method, the stand-ins and the scene pictures: Kaiko's SvR 2011 PC port (port/src/cutscene_mods.cpp,
// MIT, KaikoClanworth1 and contributors), written again for WWE '12's code.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <rex/cvar.h>

#include "../modmaker/svrfmt/archive.h"
#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"
#include "wwe12_story_scenes.h"

REXCVAR_DEFINE_BOOL(wwe12_story_scenes, false, "WWE12",
                    "Story Designer: the scenes of the installed scenes mods (WWE '13, 2K14, 2K15, made in the Mod Maker) "
                    "added to the library.");

void Wwe12AddText(uint32_t number, const std::string &text);  // wwe12_superstar_mods.cpp

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kStoryText = 61000, kStoryTexts = 1000;

struct Added {
  fs::path dir;  // its mod's scenes folder
  Bytes record, place, question;
};
struct Read {
  std::map<int, Added> scenes;
  std::map<uint32_t, std::string> texts;  // the number served -> the text
};

std::map<int, int> g_pictures;  // an added scene -> the game's scene whose picture it shows (it has none of its own)

uint32_t Le32(const Bytes &b, size_t o) {
  return o + 4 <= b.size() ? uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24 : 0u;
}
void SetLe32(Bytes &b, size_t o, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    b[o + size_t(i)] = uint8_t(v >> (8 * i));
}
uint32_t Le16(const Bytes &b, size_t o) { return Le32(b, o) & 0xFFFF; }

bool ReadFile(const fs::path &p, Bytes &out) {
  std::ifstream f(p, std::ios::binary);
  if (!f)
    return false;
  out.assign(std::istreambuf_iterator<char>(f), {});
  return true;
}

Bytes Unhex(const std::string &s) {
  Bytes b;
  for (size_t i = 0; i + 2 <= s.size(); i += 2)
    b.push_back(uint8_t(strtoul(s.substr(i, 2).c_str(), nullptr, 16)));
  return b;
}

// The installed scenes mods, in the order of their folders' names (a scene two of them have: the first's). The texts are
// numbered in that order: the same mods give the same numbers, those the kept copies hold (EntrancesKey).
Read ReadMods(const fs::path &mods) {
  Read out;
  std::error_code ec;
  std::vector<fs::path> dirs;
  for (fs::directory_iterator it(mods / ".svrmods" / "Scenes", ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec) && !fs::exists(it->path() / "disabled", ec))
      dirs.push_back(it->path());
  std::sort(dirs.begin(), dirs.end());
  uint32_t next = kStoryText;
  for (const auto &d : dirs) {
    std::ifstream f(d / "scenes" / "list.txt", std::ios::binary);
    std::map<int, Added> mine;
    std::map<uint32_t, uint32_t> number;  // the mod's text number -> ours
    for (std::string line; f && std::getline(f, line);) {
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      std::istringstream in(line);
      std::string what, a, b;
      uint32_t n = 0;
      in >> what >> n;
      if (what == "scene" && in >> a >> b) {
        Added s{d / "scenes", Unhex(a), Unhex(b), {}};
        if (n >= 4000 && n < 5000 && s.record.size() == 24 && s.place.size() == 88 && s.record[0] < 17 &&
            Le16(s.record, 12) == n && Le16(s.place, 0) == n && fs::exists(s.dir / ("EVP_" + std::to_string(n) + ".bin"), ec) &&
            fs::exists(s.dir / ("EVZ_" + std::to_string(n) + ".bin"), ec))
          mine[int(n)] = std::move(s);
      } else if (what == "question" && in >> a) {
        Bytes row = Unhex(a);
        if (const auto s = mine.find(int(n)); s != mine.end() && row.size() == 44 && Le16(row, 40) == n)
          s->second.question = std::move(row);
      } else if (what == "text" && next < kStoryText + kStoryTexts) {
        std::string t;
        std::getline(in, t);
        if (!t.empty() && t[0] == ' ')
          t.erase(0, 1);
        for (size_t at = 0; (at = t.find("\\n", at)) != std::string::npos; ++at)
          t.replace(at, 2, "\n");
        number[n] = next;
        out.texts[next++] = t;
      }
    }
    auto ours = [&](Bytes &b, size_t at) {
      const auto it = number.find(Le32(b, at));
      SetLe32(b, at, it == number.end() ? 0 : it->second);
    };
    for (auto &[n, s] : mine) {
      ours(s.record, 16), ours(s.record, 20);
      if (!s.question.empty()) {
        for (size_t k = 0; k < 3; ++k)
          if (Le32(s.question, 12 * k) != 65535)
            ours(s.question, 12 * k + 4), ours(s.question, 12 * k + 8);
        ours(s.question, 36);
      }
      out.scenes.emplace(n, std::move(s));
    }
  }
  return out;
}

// The library with the scenes: SASE/DATA, a little-endian PACH of 7 pieces. The scenes it has already are taken out of
// `scenes`. Empty when it isn't as expected.
Bytes Library(const Bytes &b, std::map<int, Added> &scenes) {
  if (b.size() < 8 || memcmp(b.data(), "PACH", 4) || Le32(b, 4) != 7)
    return {};
  const size_t n = 7, base = 8 + 12 * n;
  std::vector<std::pair<uint32_t, Bytes>> pieces;
  for (size_t i = 0; i < n; ++i) {
    const size_t at = base + Le32(b, 8 + 12 * i + 4), size = Le32(b, 8 + 12 * i + 8);
    if (Le32(b, 8 + 12 * i) != i || at > b.size() || size > b.size() - at)
      return {};
    pieces.push_back({uint32_t(i), Bytes(b.begin() + long(at), b.begin() + long(at + size))});
  }
  const Bytes &lib = pieces[0].second;
  if (Le32(lib, 0) != 17)
    return {};
  struct Category {
    Bytes head, records;
  };
  std::vector<Category> cats;
  size_t at = 4;
  for (int c = 0; c < 17; ++c) {
    const size_t size = 24 * size_t(Le16(lib, at + 2));
    if (at + 12 + size > lib.size() || lib[at] != c)
      return {};
    cats.push_back({Bytes(lib.begin() + long(at), lib.begin() + long(at + 12)),
                    Bytes(lib.begin() + long(at + 12), lib.begin() + long(at + 12 + size))});
    for (size_t r = 0; r < size; r += 24)
      scenes.erase(int(Le16(cats.back().records, r + 12)));
    at += 12 + size;
  }
  Bytes &ask = pieces[3].second, &places = pieces[6].second;
  if (at != lib.size() || ask.size() != 8 + 44 * size_t(Le32(ask, 4)) || places.size() % 88)
    return {};
  for (const auto &[number, s] : scenes) {
    auto &records = cats[s.record[0]].records;
    records.insert(records.end(), s.record.begin(), s.record.end());
    bool placed = false;  // (the game's file has places for scenes of its own that are not listed)
    for (size_t p = 0; p < places.size(); p += 88)
      placed = placed || int(Le16(places, p)) == number;
    if (!placed)
      places.insert(places.end(), s.place.begin(), s.place.end());
    if (!s.question.empty()) {
      ask.insert(ask.end(), s.question.begin(), s.question.end());
      SetLe32(ask, 4, Le32(ask, 4) + 1);
    }
  }
  Bytes out(4, 0);
  SetLe32(out, 0, 17);
  for (auto &c : cats) {
    const uint32_t count = uint32_t(c.records.size() / 24);
    c.head[2] = uint8_t(count), c.head[3] = uint8_t(count >> 8);
    out.insert(out.end(), c.head.begin(), c.head.end());
    out.insert(out.end(), c.records.begin(), c.records.end());
  }
  pieces[0].second = std::move(out);
  Bytes file(base, 0), data;
  memcpy(file.data(), "PACH", 4);
  SetLe32(file, 4, 7);
  for (size_t i = 0; i < n; ++i) {
    SetLe32(file, 8 + 12 * i, uint32_t(i));
    SetLe32(file, 8 + 12 * i + 4, uint32_t(data.size()));
    SetLe32(file, 8 + 12 * i + 8, uint32_t(pieces[i].second.size()));
    data.insert(data.end(), pieces[i].second.begin(), pieces[i].second.end());
    data.resize((data.size() + 3) & ~size_t(3), 0);
  }
  file.insert(file.end(), data.begin(), data.end());
  return file;
}

}  // namespace

bool Wwe12StoryScenesOn() { return REXCVAR_GET(wwe12_story_scenes); }

std::vector<fs::path> Wwe12StoryDlcLibraries(const fs::path &content) {
  std::vector<fs::path> out;
  std::error_code ec, e2;
  for (fs::directory_iterator it(content, ec), end; !ec && it != end; it.increment(ec))
    for (fs::directory_iterator f(it->path() / "pac" / "menu", e2), stop; !e2 && f != stop; f.increment(e2)) {
      std::string n = f->path().filename().string();
      std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return char(tolower(c)); });
      if (n.rfind("sas_", 0) == 0 && f->path().extension() == ".pac")
        out.push_back(f->path());
    }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<StoryPart> Wwe12StoryScenes(const fs::path &mods, const fs::path &content, bool parts,
                                        const std::function<bool(const std::string &, Bytes &)> &read_game) {
  std::vector<StoryPart> out;
  if (!REXCVAR_GET(wwe12_story_scenes))
    return out;
  Read r = ReadMods(mods);
  for (const auto &[n, t] : r.texts)
    Wwe12AddText(n, t);
  g_pictures.clear();
  for (const auto &[n, s] : r.scenes)
    g_pictures[n] = s.record[1] ? 4105 : 4032;  // (a fight, two people who talk)
  if (r.scenes.empty() || !parts)
    return out;
  // The library the game would read: a DLC's own when one is installed (DLC 3 and 4: the same scenes, their arenas and
  // attires added to pieces 1 and 2, each DLC with the earlier ones' rows), the one with the most rows.
  Bytes library, best;
  const auto take = [&](const Bytes &pac) {
    svrfmt::Archive a;
    if (!svrfmt::ArchiveOpen(pac, a, nullptr))
      return;
    for (auto &k : a.root.kids)
      if (k.group.rfind("SASE", 0) == 0)
        if (Bytes b = svrfmt::Unpack(svrfmt::ArchiveData(k)); Le32(b, 4) == 7 && (best.empty() || Le32(b, 28) > Le32(best, 28)))
          best = std::move(b);
  };
  Bytes pac;
  if (read_game("pac/menu/sas.pac", pac))
    take(pac);
  for (const auto &p : Wwe12StoryDlcLibraries(content))
    if (ReadFile(p, pac))
      take(pac);
  if (!best.empty())
    library = Library(best, r.scenes);
  if (library.empty() || r.scenes.empty()) {
    REXLOG_WARN("[story] the Story Designer's library isn't as expected: no scene added");
    return out;
  }
  std::set<std::string> props;
  int added = 0;
  for (const auto &[n, s] : r.scenes) {
    // (its file and letter as the game's own of that hundred; 44xx to 49xx, which it hasn't, with the 43xx)
    const int h = std::min((n - 4000) / 100, 3);
    const std::string rel = "pac/evt/RSC" + std::to_string(h) + ".pac", name = std::to_string(n);
    for (const char *kind : {"EVP", "EVZ"}) {
      StoryPart p{rel, std::string(kind) + char('U' + h), name, {}, false};
      ReadFile(s.dir / (std::string(kind) + "_" + name + ".bin"), p.data);
      out.push_back(std::move(p));
    }
    std::error_code ec;
    for (fs::directory_iterator it(s.dir, ec), end; !ec && it != end; it.increment(ec)) {
      const std::string f = it->path().filename().string();
      if (f.rfind("SOBJ_", 0) != 0 || it->path().extension() != ".bin" || !props.insert(f).second)
        continue;
      StoryPart p{"pac/evt/evtobj.pac", "SOBJ", std::to_string(atoi(f.c_str() + 5)), {}, false};
      ReadFile(it->path(), p.data);
      out.push_back(std::move(p));
    }
    ++added;
  }
  out.push_back({"pac/menu/sas.pac", "SASE", "DATA", std::move(library), true});
  REXLOG_INFO("[story] {} scene(s) added to the Story Designer", added);
  return out;
}

int Wwe12StoryPicture(int scene) {
  const auto it = g_pictures.find(scene);
  return it == g_pictures.end() ? 0 : it->second;
}

// ---- a scene that isn't there

namespace {

constexpr uint32_t kEditor = 0x832317D0;  // -> the Story Designer's data; +40 the story being edited
constexpr uint32_t kPlayer = 0x832317CC;  // -> the story being played; +3056 its moments, +3060 how many (sub_8275FC58)
constexpr uint32_t kStoryMoments = 21248, kMoment = 4056, kMoments = 500;

// The game's own talking scenes with 8 pages, playable in the ring, by their people (0-3 the cast, 4 an interviewer, 5 a
// Diva): Kaiko's list, the same scenes in WWE '12.
struct StandIn {
  int scene;
  std::set<int> people;
};
const std::vector<StandIn> &StandIns() {
  static const std::vector<StandIn> k = {{4203, {0}},          {4032, {0, 1}},       {4012, {0, 5}},       {4059, {0, 1, 2}},
                                         {4019, {0, 1, 4}},    {4013, {0, 1, 5}},    {4044, {0, 1, 2, 3}}, {4061, {0, 1, 2, 4}},
                                         {4201, {0, 2, 3, 4}}, {4102, {0, 1, 2, 3, 4}}};
  return k;
}

// The people of the moments that name this scene. A moment: u8 type (1: a scene), then from +8 u16 scene, +5 how many
// people, +16 8 bytes each, +4 which of the scene's people they play (sub_82771100).
std::set<int> People(int scene) {
  using bd::mem::load;
  std::set<int> out;
  const uint32_t editor = load<uint32_t>(kEditor), story = editor ? load<uint32_t>(editor + 40) : 0,
                 player = load<uint32_t>(kPlayer), played = player ? load<uint32_t>(player + 3056) : 0;
  const uint32_t first = played ? played : story ? story + kStoryMoments : 0;
  const uint32_t count = played ? (std::min)(load<uint32_t>(player + 3060), kMoments) : story ? kMoments : 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t m = first + i * kMoment;
    if (load<uint8_t>(m) != 1 || int(load<uint16_t>(m + 8)) != scene)
      continue;
    const int n = (std::min)(int(load<uint8_t>(m + 13)), 6);
    for (int k = 0; k < n; ++k)
      if (const int role = load<uint8_t>(m + 24 + 8 * uint32_t(k) + 4); role < 10)
        out.insert(role);
  }
  return out;
}

int StandInFor(int scene) {
  std::set<int> people = People(scene);
  if (people.empty())
    people = {0, 1};
  int best = 4032, best_score = -1000;
  for (const auto &s : StandIns()) {
    int have = 0;
    for (int p : s.people)
      have += int(people.count(p));
    if (const int score = have * 10 - int(s.people.size()); score > best_score)
      best = s.scene, best_score = score;
  }
  static std::mutex lock;
  static std::set<int> told;
  const std::lock_guard hold(lock);
  if (told.insert(scene).second)
    REXLOG_WARN("[story] scene {} isn't installed: the game's {} plays in its place ({} people)", scene, best, people.size());
  return best;
}

bool IsStoryScene(uint32_t n) { return n >= 4000 && n <= 4999; }

}  // namespace

REX_EXTERN(sub_827D98D8);  // (path, 0) -> the entry of the game's files, 0 none

namespace {
bool Exists(PPCContext &ctx, uint8_t *base, uint32_t path) {
  const PPCContext saved = ctx;
  ctx.r3.u64 = path, ctx.r4.u64 = 0;
  sub_827D98D8(ctx, base);
  const bool yes = ctx.r3.u32 != 0;
  ctx = saved;
  return yes;
}
}  // namespace

// (scene, path, size): the path of a script, "/EVP<letter>/<scene>".
REX_EXTERN(__imp__sub_828CCC10);
extern "C" REX_FUNC(sub_828CCC10) {
  const PPCContext in = ctx;
  __imp__sub_828CCC10(ctx, base);
  if (!IsStoryScene(in.r3.u32) || Exists(ctx, base, in.r4.u32))
    return;
  ctx = in;
  ctx.r3.u64 = uint32_t(StandInFor(int(in.r3.u32)));
  __imp__sub_828CCC10(ctx, base);
}

// (scene, path, size, &end): the path of its tracks.
REX_EXTERN(__imp__sub_828E5F08);
extern "C" REX_FUNC(sub_828E5F08) {
  const PPCContext in = ctx;
  __imp__sub_828E5F08(ctx, base);
  if (!IsStoryScene(in.r3.u32) || Exists(ctx, base, in.r4.u32))
    return;
  ctx = in;
  ctx.r3.u64 = uint32_t(StandInFor(int(in.r3.u32)));
  __imp__sub_828E5F08(ctx, base);
}

// (library, scene) -> its record, 0 none. (4055 to 4058, the belts' sizes, have none in the game's: left to it.)
REX_EXTERN(__imp__sub_8277CA20);
extern "C" REX_FUNC(sub_8277CA20) {
  const PPCContext in = ctx;
  __imp__sub_8277CA20(ctx, base);
  const uint32_t n = in.r4.u32 & 0xFFFF;
  if (ctx.r3.u32 || !IsStoryScene(n) || (n >= 4055 && n <= 4058))
    return;
  ctx = in;
  ctx.r4.u64 = uint32_t(StandInFor(int(n)));
  __imp__sub_8277CA20(ctx, base);
}

// ---- a story that never starts (log only, wwe12_story_scenes on)
//
// Playing a story with an added scene waited forever right after the player asked the library twice, nothing read any
// more (2026-12-23, cause not known). The player's own steps, sub_823E49E8(player): +68 the step, +72 where it is in it,
// +40 the story played, +44 its saved file; step 0 waits for two objects of the story, +3152 (the questions) and +3160
// (the places), +16 set when their file is there. When it hasn't moved for 5 s: all of it and the file loader's lists.
namespace {
void TellLoader(const char *what, uint32_t list) {
  using bd::mem::try_load;
  uint32_t node = list ? try_load<uint32_t>(list + 4) : 0;
  for (int i = 0; node && i < 40; ++i, node = try_load<uint32_t>(node)) {
    const uint32_t e = try_load<uint32_t>(node + 8), data = e ? try_load<uint32_t>(e + 96) : 0;
    std::string name;
    for (uint32_t k = 0; e && k < 24; ++k) {
      const uint8_t c = try_load<uint8_t>(e + 50 + k);
      if (c < 32 || c > 126)
        break;
      name += char(c);
    }
    if (!name.empty())
      REXLOG_WARN("[story]   {} {}: state {}, cancel {}, sector {:X}, units {:X}, file {}, heap {}, data {:08X}: {:08X} {:08X}",
                  what, name, try_load<uint32_t>(e + 100), try_load<uint32_t>(e + 104), try_load<uint32_t>(e + 36),
                  try_load<uint32_t>(e + 44), try_load<uint16_t>(e + 48), int(try_load<uint32_t>(e + 112)), data,
                  data ? try_load<uint32_t>(data) : 0, data ? try_load<uint32_t>(data + 4) : 0);
  }
}

void TellStuck(uint32_t player) {
  using bd::mem::try_load;
  const uint32_t story = try_load<uint32_t>(player + 40), file = try_load<uint32_t>(player + 44);
  REXLOG_WARN("[story] the player hasn't moved for 5 s: step {}.{}, story {:08X}, file {:08X}", try_load<uint32_t>(player + 68),
              try_load<uint32_t>(player + 72), story, file);
  for (const uint32_t at : {3152u, 3160u})
    if (const uint32_t o = story ? try_load<uint32_t>(story + at) : 0)
      REXLOG_WARN("[story]   +{}: there {}, asked {}, request {:08X} {:08X}, +48.. {:X} {:X} {:X} {:X} {:X} {:X}", at,
                  try_load<uint32_t>(o + 16), try_load<uint32_t>(o + 36), try_load<uint32_t>(o + 8), try_load<uint32_t>(o + 12),
                  try_load<uint32_t>(o + 48), try_load<uint32_t>(o + 52), try_load<uint32_t>(o + 56), try_load<uint32_t>(o + 60),
                  at == 3152 ? try_load<uint32_t>(o + 64) : 0, at == 3152 ? try_load<uint32_t>(o + 68) : 0);
  if (file)
    REXLOG_WARN("[story]   saved file: +16.. {} {} {} {} {}, +60.. {:X} {:X} {:X} {}", try_load<uint32_t>(file + 16),
                try_load<uint32_t>(file + 20), try_load<uint32_t>(file + 24), try_load<uint32_t>(file + 28),
                try_load<uint32_t>(file + 32), try_load<uint32_t>(file + 60), try_load<uint32_t>(file + 64),
                try_load<uint32_t>(file + 68), try_load<uint32_t>(file + 72));
  REXLOG_WARN("[story]   loader: current {:08X}", try_load<uint32_t>(0x83242B38));
  TellLoader("asked", try_load<uint32_t>(0x83242B3C));
  TellLoader("kept", try_load<uint32_t>(0x83242B40));
}
}  // namespace

REX_EXTERN(__imp__sub_823E49E8);
extern "C" REX_FUNC(sub_823E49E8) {
  const uint32_t player = ctx.r3.u32;
  __imp__sub_823E49E8(ctx, base);
  if (!REXCVAR_GET(wwe12_story_scenes) || !player)
    return;
  using clock = std::chrono::steady_clock;
  static uint32_t s_player = 0, s_step = 0, s_at = 0;
  static clock::time_point s_since;
  static bool s_told = false;
  const uint32_t step = bd::mem::try_load<uint32_t>(player + 68), at = bd::mem::try_load<uint32_t>(player + 72);
  const auto now = clock::now();
  if (player != s_player || step != s_step || at != s_at) {
    REXLOG_INFO("[story] player step {}.{}", step, at);
    s_player = player, s_step = step, s_at = at, s_since = now, s_told = false;
  } else if (!s_told && now - s_since > std::chrono::seconds(5)) {
    s_told = true;
    TellStuck(player);
  }
}
