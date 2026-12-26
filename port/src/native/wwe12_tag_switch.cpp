// Switch to another superstar in a match with a button (2.0, session Gameplay; a player's request, docs/
// etude_changer_de_catcheur_2_0.md). Option 1 (the next teammate) validated in game by the user on 2026-12-07 (Tornado
// Tag 2 on 2); option 3 (the user's go the same day): BACK (keyboard Tab / Backspace) gives my pad to the NEXT superstar
// in the ring, opponents included, in every match, and the computer takes the one I leave - as the game itself does
// at a tag (sub_8232BF20, the tag's swap, read 2026-12-07):
//   - the pad number, actor + 1760, swapped;
//   - "played by the computer", read by the actor's method + 92, written by + 88: each given the other's;
//   - actor + 2548 swapped (meaning unknown; the tag swaps it too);
//   - the one the computer now plays gets an empty pad word (sub_8225C4D8(actor + 3376, 0)): no button held passes on.
// Nothing else changes: the superstar keeps his side, his gauges, the match's rules (taking the opponent, I play for
// his side - as in the recent 2K games). The tag's other work is left out (who is legal, the team's tag record).
//
// Skipped: superstars played by another pad (a second player), the eliminated (a superstar's end of the match,
// sub_82261320), the men on the apron in a normal tag match (not legal: + 998 != 0 - the game's own tag asks + 998 == 0
// and + 2302 == 0). Only when: the option is on (wwe12_tag_switch, on by default since 2026-12-07, the user's decision),
// a match is running (its frame's tick within 250 ms: not in the pause menu, not in a loading; phase word 1: not in the
// entrances), and the match isn't over (its end for a superstar outside elimination matches, or the victory scene).
//
// In a strike or a hold (both superstars share a motion of 1000 or more: test of 2026-12-07), the press waits up to
// 1.5 s and the switch is made at its end. The superstar taken gets his AI info's camera angle kept fresh (the stick's
// directions). A marker "P1".."P4" over each pad's superstar (ImGui: the game has none).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_tag_switch, true, "WWE12",
                    "BACK (keyboard Tab) in a match: control the next superstar in the ring (opponents too), the computer "
                    "takes the one you leave.");

#include <atomic>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>
#include <string>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include <rex/ppc/func.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_8225C4D8);  // an actor's pad word delivered (pad object, word)
REX_EXTERN(__imp__sub_82257EB0);  // the match clock (frames)
REX_EXTERN(__imp__sub_82520B90);  // a world point to the screen (float[4] in and out), the game's own

rex::ui::ImGuiDrawer *Wwe12OverlayDrawer();      // wwe12_iquit.cpp
void Wwe12OverlayPost(std::function<void()> f);  // wwe12_iquit.cpp: on the UI thread

namespace {
constexpr u32 kActors = 0x8317B770;  // the 6 superstars (+ the referee at 6)
constexpr u32 kPhase = 0x8317B7BC;   // 1 menus / loadings / the match, 5 the entrances
constexpr u32 kMatchInfo = 0x8317C850, kRulesPtr = 0x8324E238, kRuleSize = 108;
constexpr u16 kPadBack = 0x0020;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::atomic<int64_t> g_tick_ms{0};     // the last match frame
std::atomic<int64_t> g_asked_ms[4];    // BACK pressed (per pad), 0: none
std::atomic<u16> g_buttons[4];
std::atomic<bool> g_out[6];         // eliminated (sub_82261320)
std::atomic<bool> g_over{false};    // the match is over (its end, the victory scene)
std::atomic<bool> g_taken[6];       // a pad took him by our switch (his AI's camera angle kept fresh, below)
// The marker over each pad's superstar (user's test of 2026-12-07: no marker of his own superstar in the game, he must
// know at all times whom he plays): its place on screen (0-1 across and down; < 0 none), written by the match frame,
// drawn by the overlay.
std::atomic<float> g_mark[4][2];
std::atomic<bool> g_marks_on{false};  // a match frame where markers may show (not paused, not the entrances, not over)
std::atomic<bool> g_shown{false};      // the overlay exists
int64_t g_switched_ms = 0;
// The pads that gave their superstar to the computer by the cycle's "nobody" step (A -> B -> ... -> nobody -> A; the
// user's wish of 2026-12-07: let the computer play everyone, to watch). The game itself plays matches with no human
// (CPU against CPU exhibitions); the pause menu is the pads' own, not a superstar's.
std::atomic<bool> g_nobody[4];             // the last switch made (a 1 on 1 shows the markers 2 s after it)

bool InMatch() { return NowMs() - g_tick_ms.load() <= 250; }

u32 Actor(int i) { return bd::mem::try_load<u32>(kActors + u32(i) * 4); }

u16 Anim(u32 actor) {
  const u32 st = bd::mem::try_load<u32>(actor + 680);
  return st ? bd::mem::try_load<u16>(st) : 0xFFFF;
}

// Free as the game's own tag asks it (sub_8232BBC0: the man legal, + 998 == 0 - checked by the caller as "as legal as
// me" - and byte + 2302 == 0). No list of motions any more: they change too often (test of 2026-12-07: 51311, 10280,
// 52251 at calm moments, refused). A swap in the middle of a move is accepted for now (to see the swap itself work).
bool Free(u32 actor) { return bd::mem::try_load<u8>(actor + 2302) == 0; }

// In a move with someone (test of 2026-12-07, 1 on 1: at each press both superstars had the same motion number - 56057,
// 103, 52102 - the two halves of a strike or a hold): a motion of 1000 or more shared with another superstar.
bool InMove(int place) {
  const u32 a = Actor(place);
  const u16 m = a ? Anim(a) : 0xFFFF;
  if (m < 1000 || m == 0xFFFF)
    return false;
  for (int k = 0; k < 6; ++k)
    if (k != place && Actor(k) && Anim(Actor(k)) == m)
      return true;
  return false;
}

float LoadF(u32 at) {
  const u32 v = bd::mem::try_load<u32>(at);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
// An angle as the AI stores it (sub_82978F38: (radians + [0x82000A98]) * [0x82002E4C], 12 bits).
u16 Angle12(float radians) { return u16(int64_t((radians + LoadF(0x82000A98)) * LoadF(0x82002E4C)) & 0xFFF); }
// A superstar's AI info ([[actor + 3384] + 76]), 0 if none: + 160 his facing, + 162 the camera's angle, written by his
// AI's update (sub_82978F38) - which runs for the computer's superstars only (probable cause of the wrong directions
// after a switch, user's test of 2026-12-07: the superstar taken keeps a frozen camera angle).
u32 AiInfo(u32 actor) {
  const u32 ai = actor ? bd::mem::try_load<u32>(actor + 3384) : 0, w = ai ? bd::mem::try_load<u32>(ai + 76) : 0;
  return w ? bd::mem::try_load<u32>(w) : 0;
}
// A bone's place (a pointer to a 4 x 4 matrix, its place at + 48), as wwe12_iquit.cpp reads them.
bool Bone(u32 actor, u32 offset, float out[3]) {
  const u32 m = actor ? bd::mem::try_load<u32>(actor + offset) : 0;
  if (!m)
    return false;
  for (u32 i = 0; i < 3; ++i)
    out[i] = LoadF(m + 48 + i * 4);
  return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}
// A world point on screen (0-1), the game's own projection (sub_82520B90, as wwe12_iquit.cpp's OnScreen).
bool OnScreen(const PPCContext &in, u8 *base, const float world[3], float &sx, float &sy) {
  const u32 g = bd::mem::try_load<u32>(0x83248D08);
  const u32 w = g ? bd::mem::try_load<u32>(g + 300) : 0, h = g ? bd::mem::try_load<u32>(g + 304) : 0;
  if (!w || !h || w > 16384 || h > 16384)
    return false;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  const u32 v = c.r1.u32 + 256;
  for (u32 i = 0; i < 3; ++i) {
    u32 bits;
    std::memcpy(&bits, &world[i], 4);
    bd::mem::store<u32>(v + i * 4, bits);
  }
  bd::mem::store<u32>(v + 12, 0x3F800000u);
  c.r3.u64 = v;
  __imp__sub_82520B90(c, base);
  const float x = LoadF(v), y = LoadF(v + 4), cw = LoadF(v + 12);
  if (!(cw > 0.f) || !std::isfinite(x) || !std::isfinite(y))
    return false;
  sx = x / float(w), sy = y / float(h);
  return sx > -0.2f && sx < 1.2f && sy > -0.2f && sy < 1.2f;
}

// The overlay: a small coloured triangle and "P1".."P4" over each pad's superstar (the game's player colours: red,
// blue, green, yellow), only during the match itself.
class MarkOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit MarkOverlay(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnClose() override { g_shown = false; }
  void OnDraw(ImGuiIO &io) override {
    const int64_t idle = NowMs() - g_tick_ms.load();
    if (!REXCVAR_GET(wwe12_tag_switch) || idle > 5000) {
      Close();
      return;
    }
    if (idle > 250 || !g_marks_on.load())
      return;  // (the pause menu, a loading, the entrances, the victory scene)
    static const ImU32 kColour[4] = {IM_COL32(230, 40, 40, 235), IM_COL32(40, 110, 240, 235), IM_COL32(40, 190, 70, 235),
                                     IM_COL32(240, 200, 30, 235)};
    const float k = std::max(0.6f, io.DisplaySize.y / 1080.0f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    for (int p = 0; p < 4; ++p) {
      const float fx = g_mark[p][0].load(), fy = g_mark[p][1].load();
      if (fx < 0.f || fy < 0.f)
        continue;
      const float x = fx * io.DisplaySize.x, y = fy * io.DisplaySize.y, t = 11.f * k;
      // (the triangle points down at the head; the text above it)
      dl->AddTriangleFilled(ImVec2(x - t, y - t * 1.4f), ImVec2(x + t, y - t * 1.4f), ImVec2(x, y), kColour[p]);
      dl->AddTriangle(ImVec2(x - t, y - t * 1.4f), ImVec2(x + t, y - t * 1.4f), ImVec2(x, y), IM_COL32(0, 0, 0, 200),
                      1.5f * k);
      char text[4] = {'P', char('1' + p), 0, 0};
      const float size = 20.f * k;
      const ImVec2 sz = font->CalcTextSizeA(size, FLT_MAX, 0.f, text);
      const ImVec2 at(x - sz.x * 0.5f, y - t * 1.4f - sz.y - 2.f * k);
      dl->AddText(font, size, ImVec2(at.x + 1.5f * k, at.y + 1.5f * k), IM_COL32(0, 0, 0, 200), text);
      dl->AddText(font, size, at, kColour[p], text);
    }
  }
};

// The camera's angle as sub_82978F38 makes it ([0x8317B8C0] + 1424), 0xFFFF if no camera.
u16 CameraAngle() {
  const u32 cam = bd::mem::try_load<u32>(0x8317B8C0);
  return cam ? Angle12(LoadF(cam + 1424)) : 0xFFFF;
}

// The match's rule ends with eliminations (one superstar's end isn't the match's): as wwe12_match_timer.cpp.
bool Eliminations() {
  const u32 rule = bd::mem::try_load<u8>(kMatchInfo);
  if ((rule >= 20 && rule <= 24) || (rule >= 34 && rule <= 37) || rule == 39)
    return true;
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr);
  return rules && rule < 119 && (bd::mem::try_load<u8>(rules + 12852 + rule * 64 + 37) & 1);
}

// The actor's method at vtable + off, with r4 (the computer's flag, + 88) or none (+ 92): its r3.
u32 Method(const PPCContext &in, u8 *base, u32 actor, u32 off, u32 r4 = 0) {
  const u32 vt = bd::mem::try_load<u32>(actor), fn = vt ? bd::mem::try_load<u32>(vt + off) : 0;
  PPCFunc *f = fn ? rex::runtime::ResolveIndirectFunction(fn) : nullptr;
  if (!f)
    return 0xFFFFFFFF;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = actor;
  c.r4.u64 = r4;
  f(c, base);
  return c.r3.u32;
}

void EmptyWord(const PPCContext &in, u8 *base, u32 actor) {
  const u32 pad = bd::mem::try_load<u32>(actor + 3376);
  if (!pad)
    return;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = pad;
  c.r4.u64 = 0;
  __imp__sub_8225C4D8(c, base);
}

// A place's team in the match's rule (its places, 3 bytes each from + 2: number, team, kind), 0xFF if none.
u8 PlaceTeam(int i) {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr), rule = bd::mem::try_load<u8>(kMatchInfo);
  if (!rules || rule >= 119 || u32(i) >= bd::mem::try_load<u16>(rules + rule * kRuleSize))
    return 0xFF;
  return bd::mem::try_load<u8>(rules + rule * kRuleSize + 3 + 3 * u32(i));
}

// Returns true when the press should wait (a strike or a hold going on: tried again next frame, for 1.5 s); logs only
// at the first try (first) of a press.
bool Switch(const PPCContext &ctx, u8 *base, u32 user, bool first) {
  if (g_over.load()) {
    BD_INFO("[relais] manette {} : match fini, rien", user);
    return false;
  }
  // (each press: the six places as they stand)
  for (int i = 0; i < 6 && first; ++i)
    if (const u32 a = Actor(i))
      BD_INFO("[relais] place {} : equipe {}, legal {}, motion {} (+2302 {}), manette {}, ordinateur {}, elimine {}", i,
              PlaceTeam(i), bd::mem::try_load<u8>(a + 998), Anim(a), bd::mem::try_load<u8>(a + 2302),
              bd::mem::try_load<u32>(a + 1760), Method(ctx, base, a, 92), g_out[i].load());
  int me = -1;
  for (int i = 0; i < 6 && me < 0; ++i) {
    const u32 a = Actor(i);
    if (a && bd::mem::try_load<u32>(a + 1760) == user && Method(ctx, base, a, 92) == 0)
      me = i;
  }
  // (a pad that plays no one: after "nobody", or in a match where it never had anyone - 2026-12-26 -; another pad than
  // the first only when no pad plays, not to give a second pad left plugged in someone in a match played alone)
  bool pads = false;
  for (int i = 0; i < 6; ++i)
    pads = pads || (Actor(i) && bd::mem::try_load<u32>(Actor(i) + 1760) < 4);
  if (me < 0 && !g_nobody[user].load() && user != 0 && pads) {
    BD_INFO("[relais] manette {} : aucun catcheur a elle, rien", user);
    return false;
  }
  if (me < 0) {  // ("nobody": back to the first superstar the computer plays, from place 0)
    for (int i = 0; i < 6; ++i) {
      const u32 a = Actor(i);
      if (!a || bd::mem::try_load<u8>(a + 998) != 0 || g_out[i].load())
        continue;
      const u32 cpu = Method(ctx, base, a, 92);
      if (cpu == 0 || cpu == 0xFFFFFFFF)
        continue;  // (another pad's)
      if (InMove(i) || !Free(a)) {
        if (first)
          BD_INFO("[relais] manette {} : catcheur {} occupe (motion {}), on attend", user, i, Anim(a));
        return true;
      }
      bd::mem::store<u32>(a + 1760, user);
      Method(ctx, base, a, 88, 0);
      g_taken[i] = true;
      g_nobody[user] = false;
      g_switched_ms = NowMs();
      BD_INFO("[relais] manette {} : personne -> catcheur {} fait (manette {}, ordinateur {})", user, i,
              bd::mem::try_load<u32>(a + 1760), Method(ctx, base, a, 92));
      return false;
    }
    BD_INFO("[relais] manette {} : personne, aucun catcheur a prendre", user);
    return false;
  }
  const u32 mine = Actor(me);
  if (!Free(mine)) {
    if (first)
      BD_INFO("[relais] manette {} : catcheur {} pas libre (+2302), on attend", user, me);
    return true;
  }
  if (InMove(me)) {
    if (first)
      BD_INFO("[relais] manette {} : catcheur {} dans un coup ou une prise (motion {}), on attend", user, me, Anim(mine));
    return true;
  }
  bool wait = false;  // a superstar to take is busy for now
  for (int i = me + 1; i < 6; ++i) {  // (the places after mine; past the last: "nobody")
    const u32 a = Actor(i);
    if (!a)
      continue;
    if (InMove(i)) {
      if (first)
        BD_INFO("[relais] manette {} : catcheur {} occupe (dans un coup ou une prise, motion {}), on attend", user, i,
                Anim(a));
      wait = true;
      break;  // (the next one in turn: wait for him rather than skip to another)
    }
    const u8 legal = bd::mem::try_load<u8>(a + 998);
    const u32 cpu = Method(ctx, base, a, 92);
    if (legal == 0 && cpu != 0 && cpu != 0xFFFFFFFF && !g_out[i].load() && !Free(a)) {
      wait = true;
      break;
    }
    if (legal != 0 || cpu == 0 || cpu == 0xFFFFFFFF || !Free(a) || g_out[i].load()) {
      if (first)
        BD_INFO("[relais] manette {} : catcheur {} saute (legal {}, ordinateur {}, libre {}, elimine {})", user, i, legal, cpu,
              Free(a), g_out[i].load());
      continue;
    }
    // (the tag's swap, sub_8232BF20: out = mine, in = a)
    const u32 pad_a = bd::mem::try_load<u32>(a + 1760);
    bd::mem::store<u32>(mine + 1760, pad_a);
    bd::mem::store<u32>(a + 1760, user);
    Method(ctx, base, mine, 88, cpu);
    Method(ctx, base, a, 88, 0);
    const u32 x = bd::mem::try_load<u32>(mine + 2548);
    bd::mem::store<u32>(mine + 2548, bd::mem::try_load<u32>(a + 2548));
    bd::mem::store<u32>(a + 2548, x);
    EmptyWord(ctx, base, mine);
    g_taken[i] = true;
    g_taken[me] = false;
    g_switched_ms = NowMs();
    BD_INFO("[relais] manette {} : catcheur {} -> {} fait (equipe {} -> {} ; manettes {} / {} avant, {} / {} apres ; "
            "ordinateur {} / {})",
            user, me, i, PlaceTeam(me), PlaceTeam(i), user, pad_a, bd::mem::try_load<u32>(mine + 1760),
            bd::mem::try_load<u32>(a + 1760), Method(ctx, base, mine, 92), Method(ctx, base, a, 92));
    return false;
  }
  if (wait)
    return true;
  // "Nobody": the computer takes my superstar (his pad number 6 and the computer's flag, as the computer's own
  // superstars have them - logs of 2026-12-07), and my pad plays no one until its next press.
  bd::mem::store<u32>(mine + 1760, 6);
  Method(ctx, base, mine, 88, 1);
  EmptyWord(ctx, base, mine);
  g_taken[me] = false;
  g_nobody[user] = true;
  g_switched_ms = NowMs();
  BD_INFO("[relais] manette {} : catcheur {} -> personne fait (manette {}, ordinateur {})", user, me,
          bd::mem::try_load<u32>(mine + 1760), Method(ctx, base, mine, 92));
  return false;
}
}  // namespace

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): BACK in a match is ours (hidden from the game).
u16 Wwe12TagSwitchPad(u32 user, u16 buttons) {
  if (user >= 4 || !REXCVAR_GET(wwe12_tag_switch))
    return 0;
  const u16 newly = u16(buttons & ~g_buttons[user].exchange(buttons));
  if (!InMatch())
    return 0;  // (BACK stays the game's in the menus)
  if (newly & kPadBack)
    g_asked_ms[user] = NowMs();
  return kPadBack;
}

// Once per match frame (wwe12_match_modes.cpp, the first superstar's gauge read; game thread).
void Wwe12TagSwitchTick(const PPCContext &ctx, u8 *base) {
  if (!REXCVAR_GET(wwe12_tag_switch))
    return;
  // (called from every superstar's update - star 0 is not updated any more once he is out of the match, a gauntlet's
  // eliminated player, 2026-12-08 - so once a frame: the game's match clock, sub_82257EB0)
  {
    static u32 s_last = 0xFFFFFFFF;
    PPCContext c = ctx;
    c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
    __imp__sub_82257EB0(c, base);
    if (c.r3.u32 == s_last)
      return;
    s_last = c.r3.u32;
  }
  g_tick_ms = NowMs();
  const bool match = bd::mem::try_load<u32>(kPhase) == 1;
  // The superstars a pad took by our switch: their AI info's angles kept fresh as the AI's update would (+ 160 his
  // facing, actor + 3108; + 162 the camera's).
  const u16 cam = CameraAngle();
  for (int i = 0; i < 6; ++i) {
    const u32 a = Actor(i), info = AiInfo(a);
    if (g_taken[i].load() && info && cam != 0xFFFF) {
      bd::mem::store<u16>(info + 160, Angle12(LoadF(a + 3108)));
      bd::mem::store<u16>(info + 162, cam);
    }
  }
  // The markers: each pad's superstar (actor + 1760 = 0-3), a point above his body's bone (+ 120; the world's y points
  // down: 65 higher - just over the head, user's test of 2026-12-07: 95 floated well above it), on screen. Shown all
  // the time with 3 superstars or more in the match, in a 1 on 1 only 2 s after a switch (the user's rule, same day).
  int people = 0;
  for (int i = 0; i < 6; ++i)
    people += Actor(i) && !g_out[i].load() ? 1 : 0;
  const bool marks = match && !g_over.load() && (people >= 3 || NowMs() - g_switched_ms <= 2000);
  g_marks_on = marks;
  for (int p = 0; p < 4; ++p) {
    float sx = -1.f, sy = -1.f, world[3];
    bool ok = false;
    for (int i = 0; i < 6 && marks && !ok; ++i) {
      const u32 a = Actor(i);
      if (a && bd::mem::try_load<u32>(a + 1760) == u32(p) && Bone(a, 120, world)) {
        world[1] -= 65.f;
        ok = OnScreen(ctx, base, world, sx, sy);
      }
    }
    g_mark[p][0] = ok ? sx : -1.f, g_mark[p][1] = ok ? sy : -1.f;
  }
  if (marks && !g_shown.load() && Wwe12OverlayDrawer() && !g_shown.exchange(true))
    Wwe12OverlayPost([] {
      if (rex::ui::ImGuiDrawer *d = Wwe12OverlayDrawer())
        new MarkOverlay(d);  // deletes itself 5 s after the last match frame
      else
        g_shown = false;
    });
  for (u32 p = 0; p < 4; ++p) {
    // (a press is kept 1.5 s: the switch is made at the first frame it is allowed - user's test of 2026-12-07, "tab almost
    // when I want": refused during strikes and holds, it now waits for their end)
    static int64_t s_pending[4] = {};
    const int64_t at = g_asked_ms[p].exchange(0);
    const bool first = at != 0;
    if (first)
      s_pending[p] = at;
    if (!s_pending[p])
      continue;
    if (!match || NowMs() - s_pending[p] > 1500) {
      if (match)
        BD_INFO("[relais] manette {} : 1,5 s sans moment permis, appui oublie", p);
      s_pending[p] = 0;
      continue;
    }
    if (!Switch(ctx, base, p, first))
      s_pending[p] = 0;
  }
}

// A match starts (wwe12_match_timer.cpp, from the hook of sub_822B51A0): nobody out, not over.
void Wwe12TagSwitchStart() {
  for (auto &o : g_out)
    o = false;
  g_over = false;
  for (auto &t : g_taken)
    t = false;
  for (auto &n : g_nobody)
    n = false;
}

// A superstar's end of the match (wwe12_iquit.cpp, sub_82261320: r3 the victim) or the victory scene
// (wwe12_match_timer.cpp): out, and the match over unless it is only an elimination.
void Wwe12TagSwitchEnd(u32 victim, bool victory_scene) {
  if (victory_scene) {
    g_over = true;
    return;
  }
  for (int i = 0; i < 6; ++i)
    if (victim && (victim == Actor(i) || victim == u32(i)))
      g_out[i] = true;
  if (!Eliminations())
    g_over = true;
  if (REXCVAR_GET(wwe12_tag_switch))
    BD_INFO("[relais] fin pour {:08X}{}", victim, g_over.load() ? " : match fini" : " (elimination)");
}
