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

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <rex/cvar.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_story_arenas_probe, false, "WWE12",
                    "Test: log Create a Story's match moments (arena row, played matches) for the added arenas.");

REX_EXTERN(__imp__sub_827AEBF0);  // story editor: the arena select's choice into the match moment
REX_EXTERN(__imp__sub_82775B30);  // story editor: () -> the moment under the cursor's part at +8

int Wwe12ArenaChosen();  // wwe12_arena_pages.cpp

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

extern "C" REX_FUNC(sub_827AEBF0) {
  if (!REXCVAR_GET(wwe12_story_arenas_probe)) {
    __imp__sub_827AEBF0(ctx, base);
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
