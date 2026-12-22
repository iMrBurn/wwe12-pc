// WWE '12: added arenas in Create a Story's matches (2.0, the user's point 3; the idea from Kaiko's SvR 2011 PC port,
// 2.2.8 "Story Designer: modded arenas", MIT - docs/etude_3e_marque_et_arenes_story_2_0.md). Stage 3a: a probe only.
//
// Read (2026-12-21, static):
//  - the story: sub_82769650() = [[0x83230000 + 6096] + 40] (0 if none);
//  - the moment edited: sub_82775B30() = story + 21248 + index x 4056 + 8, index = u16 at story + (u16[story + 88]
//    + 156) x 8 (sub_82769FB8 / sub_8276A1A0 / sub_82C880B0) - the same 4056-byte moments as SvR 2011's;
//  - a match moment (that + 8): +0 match type (u16), +2 arena (u16), +4 a byte of the arena list's; the ARENA row's
//    choice is written by sub_827AEBF0 (0x827AECBC: +2 = sub_825A56C8(the arena select), which wwe12_arena_pages.cpp
//    already turns into the added arena's base stage);
//  - the editor's ARENA row opens the arena select from sub_827ADEF8 (sub_825A67A0, the rule from +0).
// The probe (wwe12_story_arenas_probe, off): on each arena change in the editor, the story, the moment's index, its
// match fields, the mode word, the Universe flag the arena pages look at and the added arena chosen, and the match
// moment's non-zero 16-byte lines; at each match's stage set (sub_828AC150, any caller) the caller, the stage, the
// mode and the story's cursor - to find where a played story match takes its stage.

//
// Stage 3b (wwe12_story_added_arenas, on since the user's test of 2026-12-22; false = the original game): each story match keeps its own added arena.
//  - The tag: the last 8 bytes of the match's moment (moment + 4048): 'SA', the mod's tag, the base stage, a check
//    (u16s). Read before using them: a match's part is written up to +836 only (sub_8275CC00), its sum takes 768 bytes
//    (sub_8275BE10), the bytes up to 4048 belong to the scenes' part (their choice texts, sub_8275D018); a copy, a
//    paste and the saved file take the whole 4056 bytes (sub_8276A1B8, sub_82766F78). A new match doesn't clear them:
//    done here (sub_8275D280).
//  - story_arenas.txt next to the save: "<tag> <base> <mod id>" a line. The tag is a hash of the mod's id (Kaiko's way).
//  - The tag counts only while the match's arena (+2) is still the base it was put in with; mod gone: the game's arena.
//  - Before the first tag the stories without one are copied to story_backups; no copy, no tag.
//  - Played: the story's player (sub_823E42E8: +40 story, +72 step, +76 / +80 a scene / a match taken) loads a set of
//    moments, one match at most; the arena is served at the set's first moment, then each time a match's or a scene's
//    end goes to the next moment (sub_8275F990 from sub_828DD910 / sub_823F4570), a scene getting the game's arena.
//    The player reads the first moment's /STG file ahead (sub_823E1CF0 / sub_823E1E30, kept by name): with a scene
//    then a tagged match on the same stage the scene's file would stay. No reading ahead in a story with a tag, as the
//    game already does for the set's other moments.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_story_arenas_probe, false, "WWE12",
                    "Test: log Create a Story's match moments (arena row, played matches) for the added arenas.");

REXCVAR_DEFINE_BOOL(wwe12_story_added_arenas, true, "WWE12",
                    "Create a Story: each match keeps the added arena picked for it (Mod Maker).");

REX_EXTERN(__imp__sub_8275D280);  // story: makes a moment anew (moment, 0 match / 1 scene, index)
REX_EXTERN(__imp__sub_825A3AB0);  // arena select: its +88 (called right after the choice's stage)
REX_EXTERN(__imp__sub_823E42E8);  // story player: loads a set of moments, a step a call (player)
REX_EXTERN(__imp__sub_8275F990);  // story: to the next moment (story, way)
REX_EXTERN(__imp__sub_827AD690);  // story editor, match page: constructor (keeps the match as it was at +6816)
REX_EXTERN(__imp__sub_827AF380);  // the same page: keeps it again
REX_EXTERN(__imp__sub_827AD158);  // the same page: cancel, the match as it was put back
REX_EXTERN(__imp__sub_827AEBF0);  // story editor: the arena select's choice into the match moment
REX_EXTERN(__imp__sub_82775B30);  // story editor: () -> the moment under the cursor's part at +8

// wwe12_arena_pages.cpp
int Wwe12ArenaChosen();
std::string Wwe12ArenaId(int n);
int Wwe12ArenaFind(const std::string &id, uint32_t &base);
void Wwe12ArenaPlay(int n, uint32_t stage);

namespace {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

constexpr u32 kStoryHolder = 0x83230000 + 6096, kMoments = 21248, kMomentSize = 4056, kMatchPart = 8;
constexpr u32 kGame = 0x8317C850, kMode = 12460;  // (sub_8267CF38's object: 3 = a story played, 4 = the editor)

u32 Story() {
  const u32 holder = bd::mem::try_load<u32>(kStoryHolder);
  return holder ? bd::mem::try_load<u32>(holder + 40) : 0;
}

// The moment under the editor's cursor (its index, 0xFFFF if none) and its match part.
u32 EditedMatch(u32 story, u32 &index) {
  index = 0xFFFF;
  if (!story)
    return 0;
  const u32 cur = bd::mem::try_load<u16>(story + 88, 0xFFFF);
  if (cur == 0xFFFF)
    return 0;
  index = bd::mem::try_load<u16>(story + (cur + 156) * 8, 0xFFFF);
  if (index >= 500)
    return 0;
  return story + kMoments + index * kMomentSize + kMatchPart;
}

void DumpMatch(u32 match, u32 index) {
  int lines = 0;
  for (u32 o = 0; o < kMomentSize - kMatchPart && lines < 80; o += 16) {
    bool any = false;
    for (u32 k = 0; k < 16; ++k)
      any |= bd::mem::try_load<u8>(match + o + k) != 0;
    if (!any)
      continue;
    std::string hex;
    for (u32 k = 0; k < 16; k += 4) {
      char b[12];
      std::snprintf(b, sizeof b, "%08X ", bd::mem::try_load<u32>(match + o + k));
      hex += b;
    }
    BD_INFO("[story arenas]   moment {} +{:4}: {}", index, o, hex);
    ++lines;
  }
}

// 3a bis (the user's run of 2026-12-21: no line - the match's place was picked on the LOCATION list, ARENA /
// BACKSTAGE / CUSTOM ARENA, not on the arena select sub_827AEBF0 is the choice of): the moment's first 64 bytes are
// watched wherever the editor asks for it (sub_82775B30, the getter every editor page calls), each change logged.
u32 g_watched = 0;
u8 g_seen[64];

void Watch(u32 part, const char *from) {
  if (!part)
    return;
  u8 now[64];
  for (u32 k = 0; k < 64; ++k)
    now[k] = bd::mem::try_load<u8>(part + k);
  if (part != g_watched) {
    g_watched = part;
    std::memcpy(g_seen, now, 64);
    const u32 story = Story();
    BD_INFO("[story arenas] {}: moment at {:08X} (story {:08X}, index {}), type {} arena {} +4 {}, mode {}", from, part,
            story, story ? (part - kMatchPart - story - kMoments) / kMomentSize : 0, bd::mem::try_load<u16>(part),
            bd::mem::try_load<u16>(part + 2), now[4], bd::mem::try_load<u32>(kGame + kMode));
    return;
  }
  for (u32 k = 0; k < 64; ++k)
    if (now[k] != g_seen[k])
      BD_INFO("[story arenas]   moment {:08X} +{}: {} -> {}", part, k, g_seen[k], now[k]);
  if (std::memcmp(now, g_seen, 64) != 0) {
    std::memcpy(g_seen, now, 64);
    BD_INFO("[story arenas]   now type {} arena {}, added arena chosen {}", bd::mem::try_load<u16>(part),
            bd::mem::try_load<u16>(part + 2), Wwe12ArenaChosen());
  }
}

// ---- 3b ---------------------------------------------------------------------------------------------------------

namespace fs = std::filesystem;

constexpr u32 kTag = 4048, kMomentCount = 500;     // (kTag: from the moment's start)
constexpr u32 kMagic = 0x5341, kCheck = 0x5A5A;    // 'SA'
constexpr size_t kFileMoments = 20140;             // the moments in a story file (sub_8275CA48)
constexpr u32 kFirstMadeUp = 150;                  // (wwe12_arena_pages.cpp's added stages; 200+: custom arenas)

bool On() { return REXCVAR_GET(wwe12_story_added_arenas); }

struct Tag {
  u32 tag = 0, stage = 0;  // tag 0: none
};

Tag MakeTag(u32 magic, u32 tag, u32 stage, u32 check) {
  if (magic != kMagic || !tag || check != (tag ^ stage ^ kCheck))
    return {};
  return {tag, stage};
}

Tag ReadTag(u32 moment) {
  return MakeTag(bd::mem::try_load<u16>(moment + kTag), bd::mem::try_load<u16>(moment + kTag + 2),
                 bd::mem::try_load<u16>(moment + kTag + 4), bd::mem::try_load<u16>(moment + kTag + 6));
}

void WriteTag(u32 moment, const Tag &t) {
  bd::mem::try_store<u16>(moment + kTag, u16(t.tag ? kMagic : 0));
  bd::mem::try_store<u16>(moment + kTag + 2, u16(t.tag));
  bd::mem::try_store<u16>(moment + kTag + 4, u16(t.tag ? t.stage : 0));
  bd::mem::try_store<u16>(moment + kTag + 6, u16(t.tag ? t.tag ^ t.stage ^ kCheck : 0));
}

bool IsMatch(u32 moment) {
  return moment && bd::mem::try_load<u8>(moment, 0xFF) == 0 && bd::mem::try_load<u16>(moment + 2, 0xFFFF) != 0xFFFF;
}

fs::path UserRoot() {
  auto *state = REX_KERNEL_STATE();
  if (!state || !state->emulator())
    return {};
  return state->emulator()->user_data_root();
}

struct Known {
  u32 stage;
  std::string id;
};
std::map<u32, Known> g_known;  // tag -> its mod (story_arenas.txt)
bool g_known_read = false;

void ReadKnown() {
  if (g_known_read || UserRoot().empty())
    return;
  g_known_read = true;
  std::ifstream f(UserRoot() / "story_arenas.txt");
  std::string line;
  while (std::getline(f, line)) {
    unsigned tag = 0, stage = 0;
    char id[256] = {};
    if (std::sscanf(line.c_str(), "%x %u %255s", &tag, &stage, id) == 3 && tag && tag < 0x10000)
      g_known[tag] = {stage, id};
  }
}

bool WriteKnown() {
  const fs::path to = UserRoot() / "story_arenas.txt";
  fs::path part = to;
  part += ".tmp";
  {
    std::ofstream f(part, std::ios::trunc);
    for (const auto &[tag, k] : g_known) {
      char head[32];
      std::snprintf(head, sizeof head, "%04X %u ", tag, k.stage);
      f << head << k.id << '\n';
    }
    f.flush();
    if (!f)
      return false;
  }
  std::error_code ec;
  fs::rename(part, to, ec);
  return !ec;
}

u32 HashOf(const std::string &id) {
  u32 h = 2166136261u;
  for (const char c : id)
    h = (h ^ u8(std::tolower(u8(c)))) * 16777619u;
  h = (h >> 16 ^ h) & 0xFFFF;
  return h ? h : 1;
}

// The mod's tag, made when it has none (0: story_arenas.txt couldn't be written).
u32 TagFor(const std::string &id, u32 stage) {
  ReadKnown();
  for (auto &[tag, k] : g_known)
    if (k.id == id) {
      if (k.stage != stage) {
        k.stage = stage;
        WriteKnown();
      }
      return tag;
    }
  u32 tag = HashOf(id);
  while (g_known.count(tag))
    tag = tag == 0xFFFF ? 1 : tag + 1;
  g_known[tag] = {stage, id};
  if (WriteKnown())
    return tag;
  g_known.erase(tag);
  return 0;
}

// The added arena a match plays (-1: the game's one at +2).
int ArenaOf(u32 moment, Tag &t) {
  t = IsMatch(moment) ? ReadTag(moment) : Tag{};
  if (!t.tag || bd::mem::try_load<u16>(moment + kMatchPart + 2) != t.stage)
    return -1;
  ReadKnown();
  u32 stage = 0;
  const auto it = g_known.find(t.tag);
  if (it != g_known.end()) {
    const int n = Wwe12ArenaFind(it->second.id, stage);
    return n >= 0 && stage == t.stage ? n : -1;
  }
  for (int n = 0;; ++n) {  // (the file lost, or a story from another PC: by its name's hash)
    const std::string id = Wwe12ArenaId(n);
    if (id.empty())
      return -1;
    if (HashOf(id) == t.tag && Wwe12ArenaFind(id, stage) == n && stage == t.stage)
      return n;
  }
}

// The story files without a tag copied to story_backups (a copy is only ever replaced by a file without tags).
bool BackUpStories() {
  static std::map<std::string, fs::file_time_type> s_done;  // (looked at, not written since)
  const fs::path root = UserRoot();
  if (root.empty())
    return false;
  const fs::path saves = root / "B13EBABEBABEBABE" / "54510890" / "00000001", to = root / "story_backups";
  std::error_code ec;
  if (!fs::exists(saves, ec))
    return !ec;  // (nothing saved yet)
  fs::directory_iterator it(saves, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (name.find("ScriptShow") == std::string::npos)
      continue;
    std::error_code fe;
    const bool folder = fs::is_directory(it->path(), fe);
    const fs::path from = folder ? it->path() / "SaveData.Dat" : it->path();
    if (fe)
      return false;
    if (!fs::exists(from, fe)) {
      if (fe)
        return false;
      continue;
    }
    const auto time = fs::last_write_time(from, fe);
    if (fe)
      return false;
    const auto seen = s_done.find(name);
    if (seen != s_done.end() && seen->second == time)
      continue;
    std::ifstream f(from, std::ios::binary);
    const std::vector<char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (!f.is_open() || f.bad() || d.empty())
      return false;
    bool tagged = false;
    for (size_t i = 0; folder && i < kMomentCount && kFileMoments + (i + 1) * kMomentSize <= d.size(); ++i) {
      const auto *m = reinterpret_cast<const u8 *>(d.data()) + kFileMoments + i * kMomentSize;
      const auto w = [m](u32 o) { return u32(m[o] << 8 | m[o + 1]); };
      tagged |= m[0] == 0 && w(2) != 0xFFFF && MakeTag(w(kTag), w(kTag + 2), w(kTag + 4), w(kTag + 6)).tag != 0;
    }
    if (!tagged) {
      const fs::path copy = folder ? to / name / "SaveData.Dat" : to / name;
      fs::path part = copy;
      part += ".tmp";
      fs::create_directories(copy.parent_path(), fe);
      std::ofstream o(part, std::ios::binary | std::ios::trunc);
      o.write(d.data(), std::streamsize(d.size()));
      o.close();
      if (fe || !o)
        return false;
      fs::rename(part, copy, fe);
      if (fe)
        return false;
      BD_INFO("[story arenas] {} copied to story_backups ({} bytes, no added arena in it yet)", name, d.size());
    }
    s_done[name] = time;
  }
  return !ec;
}

// The arena select's choice was put in a story match: its tag.
void KeepChoice(u32 part) {
  const u32 moment = part - kMatchPart, stage = bd::mem::try_load<u16>(part + 2);
  const int n = Wwe12ArenaChosen();
  const std::string id = Wwe12ArenaId(n);
  u32 made_from = 0;
  if (id.empty() || Wwe12ArenaFind(id, made_from) != n || made_from != stage) {
    WriteTag(moment, {});
    BD_INFO("[story arenas] match at {:08X}: the game's arena {}", moment, stage);
  } else if (!BackUpStories()) {
    WriteTag(moment, {});
    BD_WARN("[story arenas] the stories couldn't be copied to story_backups: {} not kept, arena {} plays", id, stage);
  } else if (const u32 tag = TagFor(id, stage); tag) {
    WriteTag(moment, {tag, stage});
    BD_INFO("[story arenas] match at {:08X}: {} kept, tag {:04X}, stage {}", moment, id, tag, stage);
  } else {
    WriteTag(moment, {});
    BD_WARN("[story arenas] story_arenas.txt couldn't be written: {} not kept, arena {} plays", id, stage);
  }
  // (the choice itself forgotten: only the tag says what plays, and the editor's scenes show the game's arenas)
  if (stage < kFirstMadeUp)
    Wwe12ArenaPlay(-1, stage);
}

// The moment being played (what sub_8275F208 finds): the moments loaded at +3056, their number +3060, the cursor +36.
u32 PlayedMoment(u32 story) {
  const u32 all = bd::mem::try_load<u32>(story + 3056), count = bd::mem::try_load<u32>(story + 3060);
  const u32 cursor = bd::mem::try_load<u16>(story + 36, 0xFFFF);
  for (u32 i = 0; all && i < count && i < kMomentCount; ++i)
    if (bd::mem::try_load<u16>(all + i * kMomentSize + 2, 0xFFFF) == cursor)
      return all + i * kMomentSize;
  return 0;
}

bool AnyTag(u32 story) {
  const u32 all = bd::mem::try_load<u32>(story + 3056), count = bd::mem::try_load<u32>(story + 3060);
  for (u32 i = 0; all && i < count && i < kMomentCount; ++i)
    if (IsMatch(all + i * kMomentSize) && ReadTag(all + i * kMomentSize).tag)
      return true;
  return false;
}

void ServeMoment(u32 story, const char *when) {
  const u32 moment = story ? PlayedMoment(story) : 0;
  if (!moment)
    return;
  Tag t;
  const int n = ArenaOf(moment, t);
  const u32 stage = bd::mem::try_load<u16>(moment + kMatchPart + 2);
  if (n >= 0 || stage < kFirstMadeUp)
    Wwe12ArenaPlay(n, stage);
  BD_INFO("[story arenas] {}: moment {}, a {}, stage {}, tag {:04X}: {}", when, bd::mem::try_load<u16>(moment + 2),
          IsMatch(moment) ? "match" : "scene", stage, t.tag, n >= 0 ? Wwe12ArenaId(n) : "the game's arena");
}

bool g_choice_made = false;  // sub_827AEBF0 took the arena select's choice (not a cancel)
u32 g_kept_moment = 0;       // the match page's copy of the match: its moment and its tag then
Tag g_kept_tag;

void KeepBefore() {
  u32 index = 0xFFFF;
  const u32 part = EditedMatch(Story(), index);
  g_kept_moment = part && IsMatch(part - kMatchPart) ? part - kMatchPart : 0;
  g_kept_tag = g_kept_moment ? ReadTag(g_kept_moment) : Tag{};
}

void Armed(const char *hook) {
  BD_INFO("[story arenas] probe armed: first call of {}", hook);
}

}  // namespace

extern "C" REX_FUNC(sub_82775B30) {
  __imp__sub_82775B30(ctx, base);
  if (!REXCVAR_GET(wwe12_story_arenas_probe))
    return;
  static bool s_armed = false;
  if (!s_armed) {
    s_armed = true;
    Armed("sub_82775B30 (the moment getter)");
  }
  Watch(ctx.r3.u32, "editor");
}

// A new match: no tag left from what the moment was before.
extern "C" REX_FUNC(sub_8275D280) {
  const u32 moment = ctx.r3.u32, kind = ctx.r4.u32;
  __imp__sub_8275D280(ctx, base);
  if (On() && moment && kind == 0)
    WriteTag(moment, {});
}

extern "C" REX_FUNC(sub_825A3AB0) {
  if (u32(ctx.lr) == 0x827AEC60)
    g_choice_made = true;
  __imp__sub_825A3AB0(ctx, base);
}

// The match page keeps the match's first 768 bytes and puts them back on a cancel: the tag with them.
extern "C" REX_FUNC(sub_827AD690) {
  __imp__sub_827AD690(ctx, base);
  if (On())
    KeepBefore();
}

extern "C" REX_FUNC(sub_827AF380) {
  if (On())
    KeepBefore();
  __imp__sub_827AF380(ctx, base);
}

extern "C" REX_FUNC(sub_827AD158) {
  if (On()) {
    u32 index = 0xFFFF;
    const u32 part = EditedMatch(Story(), index);
    if (part && g_kept_moment == part - kMatchPart && IsMatch(g_kept_moment))
      WriteTag(g_kept_moment, g_kept_tag);
  }
  __imp__sub_827AD158(ctx, base);
}

// The story's player: a set of moments starts loading.
extern "C" REX_FUNC(sub_823E42E8) {
  const u32 player = ctx.r3.u32;
  if (!On() || !player || bd::mem::load<u32>(player + 72) || bd::mem::load<u32>(player + 76) ||
      bd::mem::load<u32>(player + 80)) {
    __imp__sub_823E42E8(ctx, base);
    return;
  }
  const u32 story = bd::mem::load<u32>(player + 40), ahead = bd::mem::load<u32>(player + 60);
  ServeMoment(story, "a set loads");
  static bool s_tagged = false;  // (the moments are loaded a part at a time: once a tag was seen, for good)
  s_tagged |= story && AnyTag(story);
  if (s_tagged)
    bd::mem::store<u32>(player + 60, 0u);  // (this step then reads nothing ahead, its own case)
  __imp__sub_823E42E8(ctx, base);
  if (s_tagged)
    bd::mem::store<u32>(player + 60, ahead);
}

// The story goes to its next moment: in play, from a match's end or a scene's (the player's two calls only look ahead).
extern "C" REX_FUNC(sub_8275F990) {
  const u32 story = ctx.r3.u32, from = u32(ctx.lr);
  __imp__sub_8275F990(ctx, base);
  if (On() && (from == 0x828DD978 || from == 0x823F4894))
    ServeMoment(story, from == 0x828DD978 ? "after a match" : "after a scene");
}

extern "C" REX_FUNC(sub_827AEBF0) {
  g_choice_made = false;
  if (!REXCVAR_GET(wwe12_story_arenas_probe)) {
    u32 at = 0xFFFF;
    const u32 part = On() ? EditedMatch(Story(), at) : 0;
    __imp__sub_827AEBF0(ctx, base);
    if (part && g_choice_made && IsMatch(part - kMatchPart))
      KeepChoice(part);
    return;
  }
  static bool s_armed = false;
  if (!s_armed) {
    s_armed = true;
    Armed("sub_827AEBF0 (the arena select's choice)");
  }
  u32 index = 0xFFFF;
  const u32 story = Story(), match = EditedMatch(story, index);
  const u32 before = match ? bd::mem::try_load<u16>(match + 2) : 0xFFFF;
  __imp__sub_827AEBF0(ctx, base);
  const u32 after = match ? bd::mem::try_load<u16>(match + 2) : 0xFFFF;
  if (match && after != before) {
    BD_INFO("[story arenas] editor: story {:08X} moment {} at {:08X}: type {} arena {} -> {} (+4 {}), mode {}, "
            "universe flag {}, added arena chosen {}",
            story, index, match, bd::mem::try_load<u16>(match), before, after, bd::mem::try_load<u8>(match + 4),
            bd::mem::try_load<u32>(kGame + kMode), bd::mem::try_load<u32>(0x8324E51C), Wwe12ArenaChosen());
    DumpMatch(match, index);
  }
  if (On() && match && g_choice_made && IsMatch(match - kMatchPart))
    KeepChoice(match);
}

// From wwe12_universe.cpp's sub_828AC150 hook (a match's stage set, every caller): the caller, the stage, the mode
// and the story's cursor.
void Wwe12StoryArenaStage(const PPCContext &ctx) {
  if (!REXCVAR_GET(wwe12_story_arenas_probe))
    return;
  u32 index = 0xFFFF;
  const u32 story = Story(), match = EditedMatch(story, index);
  BD_INFO("[story arenas] stage set: lr {:08X} stage {} flag {}, mode {}, story {:08X}, cursor moment {} (type {} "
          "arena {}), added arena chosen {}",
          u32(ctx.lr), ctx.r4.u32, ctx.r5.u32, bd::mem::try_load<u32>(kGame + kMode), story, index,
          match ? bd::mem::try_load<u16>(match) : 0, match ? bd::mem::try_load<u16>(match + 2) : 0,
          Wwe12ArenaChosen());
}
