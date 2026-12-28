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
//
// As WWE 2K22 and later (wwe12_tag_switch_2k, 2026-12-26, on by default the same day by his decision, the user's wish: "s'inspirer des nouveaux jeux, ou faire un mélange des
// 2"): there View shows the target and takes the tag partner. Here BACK pressed shortly takes the partner in the ring,
// else the next superstar (never "nobody"); BACK held shows the names over the heads, a stick or the D-pad chooses (left / right as on
// screen, down: the computer plays everyone) and letting go takes the one chosen. The sticks don't move the superstar
// meanwhile. In a strike or a hold the choice waits for its end, 10 s at most, shown over the one to come.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_tag_switch, true, "WWE12",
                    "BACK (keyboard Tab) in a match: control the next superstar in the ring (opponents too), the computer "
                    "takes the one you leave.");

REXCVAR_DEFINE_BOOL(wwe12_tag_switch_2k, true, "WWE12",
                    "The switch as in the recent WWE 2K games: BACK takes the partner (else the next superstar), BACK "
                    "held shows the names and a stick chooses.");
REXCVAR_DECLARE(uint32_t, user_language);

#include <atomic>
#include <chrono>
#include <cstring>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include <rex/ppc/func.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_8225C4D8);  // an actor's pad word delivered (pad object, word)
REX_EXTERN(__imp__sub_82257EB0);  // the match clock (frames)
REX_EXTERN(__imp__sub_8267CD30);  // a participant's record from its number (+ 16: superstar x 100 + attire)
REX_EXTERN(__imp__sub_82A32618);  // a superstar's name
REX_EXTERN(__imp__sub_82520B90);  // a world point to the screen (float[4] in and out), the game's own

rex::ui::ImGuiDrawer *Wwe12OverlayDrawer();      // wwe12_iquit.cpp
void Wwe12OverlayPost(std::function<void()> f);  // wwe12_iquit.cpp: on the UI thread

namespace {
constexpr u32 kActors = 0x8317B770;  // the 6 superstars (+ the referee at 6)
constexpr u32 kPhase = 0x8317B7BC;   // 1 menus / loadings / the match, 5 the entrances
constexpr u32 kMatchInfo = 0x8317C850, kRulesPtr = 0x8324E238, kRuleSize = 108;
constexpr u16 kPadBack = 0x0020, kPadUp = 0x0001, kPadDown = 0x0002, kPadLeft = 0x0004, kPadRight = 0x0008, kPadCross = 0x000F;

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

// The 2K way: what the pad asks (its hook), read by the match frame.
struct PadPick {
  std::atomic<int64_t> down{0};      // BACK held since
  std::atomic<bool> open{false};     // held long enough: the names are shown
  std::atomic<int> across{0}, down_up{0};  // stick / D-pad steps not read yet (right +, down +)
  std::atomic<int> asked{0};         // let go: 1 a short press, 2 the choice made
  std::atomic<int> side{0}, tilt{0};  // the stick's side now
};
PadPick g_pick[4];
constexpr int kNoOne = 6;            // (a choice: the computer plays everyone)
struct NameTag {
  float x, y;
  std::string name;
  int pad;
  bool chosen, waits;
};
std::mutex g_tags_mu;
std::vector<NameTag> g_tags;         // the names to draw
int g_tags_help = -1;                // the pad choosing, for the line at the bottom (-1: none)
bool g_tags_no_one = false;
std::atomic<bool> g_tags_on{false};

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
    if (idle > 250)
      return;  // (the pause menu, a loading)
    if (g_tags_on.load())
      DrawTags(io);
    if (!g_marks_on.load())
      return;  // (the entrances, the victory scene)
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

 private:
  static constexpr ImU32 kColour[4] = {IM_COL32(230, 40, 40, 235), IM_COL32(40, 110, 240, 235), IM_COL32(40, 190, 70, 235),
                                       IM_COL32(240, 200, 30, 235)};
  // BACK held: the names over the heads, the one chosen in the pad's colour; a line at the bottom says how.
  void DrawTags(ImGuiIO &io) {
    std::vector<NameTag> tags;
    int help;
    bool no_one;
    {
      std::lock_guard lock(g_tags_mu);
      tags = g_tags, help = g_tags_help, no_one = g_tags_no_one;
    }
    const float k = std::max(0.6f, io.DisplaySize.y / 1080.0f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    const auto box = [&](float cx, float bottom, float size, const std::string &text, ImU32 fill, ImU32 edge) {
      const ImVec2 sz = font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str());
      const float w = sz.x + 20 * k, h = sz.y + 8 * k;
      const float x = std::clamp(cx - w / 2, 8 * k, std::max(8 * k, io.DisplaySize.x - w - 8 * k));
      const float y = std::clamp(bottom - h, 8 * k, io.DisplaySize.y - h - 8 * k);
      dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), fill, 5 * k);
      dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), edge, 5 * k, 0, 2 * k);
      dl->AddText(font, size, ImVec2(x + 10 * k, y + 4 * k), IM_COL32(255, 255, 255, 255), text.c_str());
    };
    // (above the "P1" markers; two heads side by side: the second name goes above the first)
    std::vector<ImVec4> used;
    for (const NameTag &t : tags) {
      const float size = (t.chosen ? 28.f : 22.f) * k;
      const std::string text = t.waits ? t.name + " ..." : t.name;
      const ImVec2 sz = font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str());
      const float cx = t.x * io.DisplaySize.x, w = sz.x + 24 * k, h = sz.y + 12 * k;
      float bottom = t.y * io.DisplaySize.y - 46 * k;
      for (size_t i = 0; i < used.size(); ++i)
        if (cx - w / 2 < used[i].z && cx + w / 2 > used[i].x && bottom - h < used[i].w && bottom > used[i].y)
          bottom = used[i].y - 2 * k, i = size_t(-1);
      used.push_back(ImVec4(cx - w / 2, bottom - h, cx + w / 2, bottom));
      const ImU32 colour = kColour[t.pad & 3];
      box(cx, bottom, size, text, t.chosen ? colour : IM_COL32(12, 12, 16, 200),
          t.chosen ? IM_COL32(255, 255, 255, 235) : IM_COL32(150, 150, 160, 200));
    }
    if (help < 0)
      return;
    struct Words {
      const char *how, *no_one;
    };
    static const Words kWords[5] = {
        {"LEFT / RIGHT: CHOOSE     LET GO: TAKE CONTROL     DOWN: THE COMPUTER PLAYS EVERYONE", "THE COMPUTER PLAYS EVERYONE"},
        {"GAUCHE / DROITE : CHOISIR     REL\xC3\x82" "CHER : PRENDRE     BAS : L'ORDINATEUR JOUE TOUT LE MONDE",
         "L'ORDINATEUR JOUE TOUT LE MONDE"},
        {"LINKS / RECHTS: W\xC3\x84HLEN     LOSLASSEN: STEUERN     UNTEN: DER COMPUTER SPIELT ALLE", "DER COMPUTER SPIELT ALLE"},
        {"IZQUIERDA / DERECHA: ELEGIR     SOLTAR: CONTROLAR     ABAJO: LA CPU JUEGA CON TODOS", "LA CPU JUEGA CON TODOS"},
        {"SINISTRA / DESTRA: SCEGLI     RILASCIA: CONTROLLA     GI\xC3\x99: LA CPU GIOCA CON TUTTI", "LA CPU GIOCA CON TUTTI"}};
    const u32 lang = REXCVAR_GET(user_language);
    const Words &w = kWords[lang == 4 ? 1 : lang == 3 ? 2 : lang == 5 ? 3 : lang == 6 ? 4 : 0];
    const float cx = io.DisplaySize.x / 2, bottom = io.DisplaySize.y * 0.94f;
    box(cx, bottom, 20 * k, w.how, IM_COL32(12, 12, 16, 210), IM_COL32(150, 150, 160, 200));
    if (no_one)
      box(cx, bottom - 44 * k, 28 * k, w.no_one, kColour[help & 3], IM_COL32(255, 255, 255, 235));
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

// The pad's change of superstar, from me to i (the tag's swap, sub_8232BF20: out = mine, in = a). me < 0: the pad had no one;
// i < 0: "nobody", the computer takes mine (his pad number 6 and the computer's flag, as the computer's own superstars
// have them - logs of 2026-12-07), and the pad plays no one until its next press.
void Take(const PPCContext &ctx, u8 *base, u32 user, int me, int i) {
  const u32 mine = me >= 0 ? Actor(me) : 0, a = i >= 0 ? Actor(i) : 0;
  const u32 pad_a = a ? bd::mem::try_load<u32>(a + 1760) : 6, cpu = a ? Method(ctx, base, a, 92) : 1;
  if (mine)
    bd::mem::store<u32>(mine + 1760, pad_a);
  if (a)
    bd::mem::store<u32>(a + 1760, user);
  if (mine)
    Method(ctx, base, mine, 88, cpu);
  if (a)
    Method(ctx, base, a, 88, 0);
  if (mine && a) {
    const u32 x = bd::mem::try_load<u32>(mine + 2548);
    bd::mem::store<u32>(mine + 2548, bd::mem::try_load<u32>(a + 2548));
    bd::mem::store<u32>(a + 2548, x);
  }
  if (mine)
    EmptyWord(ctx, base, mine), g_taken[me] = false;
  if (a)
    g_taken[i] = true;
  g_nobody[user] = !a;
  g_switched_ms = NowMs();
  BD_INFO("[relais] manette {} : {} -> {} fait (equipe {} -> {} ; manettes {} / {}, ordinateur {} / {})", user,
          me >= 0 ? "catcheur " + std::to_string(me) : "personne", i >= 0 ? "catcheur " + std::to_string(i) : "personne",
          me >= 0 ? PlaceTeam(me) : 255, i >= 0 ? PlaceTeam(i) : 255, mine ? bd::mem::try_load<u32>(mine + 1760) : 255,
          a ? bd::mem::try_load<u32>(a + 1760) : 255, mine ? Method(ctx, base, mine, 92) : 255, a ? Method(ctx, base, a, 92) : 255);
}

int MyPlace(const PPCContext &ctx, u8 *base, u32 user) {
  for (int i = 0; i < 6; ++i)
    if (const u32 a = Actor(i); a && bd::mem::try_load<u32>(a + 1760) == user && Method(ctx, base, a, 92) == 0)
      return i;
  return -1;
}

// (a pad that plays no one may take someone: after "nobody", or in a match where it never had anyone - 2026-12-26 -; another
// pad than the first only when no pad plays, not to give a second pad left plugged in someone in a match played alone)
bool MayTake(u32 user) {
  if (user == 0 || g_nobody[user].load())
    return true;
  for (int i = 0; i < 6; ++i)
    if (Actor(i) && bd::mem::try_load<u32>(Actor(i) + 1760) < 4)
      return false;
  return true;
}

// ---- the 2K way (wwe12_tag_switch_2k) --------------------------------------------------------------------------------
std::string SuperstarName(const PPCContext &in, u8 *base, u32 actor) {
  const u32 slot = bd::mem::try_load<u32>(actor + 3464);
  if (slot >= 43)
    return {};
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  c.r3.u64 = slot;
  __imp__sub_8267CD30(c, base);
  const u32 id = c.r3.u32 ? bd::mem::try_load<u32>(c.r3.u32 + 16) / 100 : 512;
  if (id >= 512)
    return {};
  c = in;
  c.r1.u64 = (in.r1.u32 - 1024) & ~15u;
  c.r3.u64 = id;
  __imp__sub_82A32618(c, base);
  const char *t = c.r3.u32 ? bd::mem::try_at<const char>(c.r3.u32) : nullptr;
  std::string name;
  for (u32 i = 0; t && i < 60 && t[i]; ++i)
    name += t[i];
  return name;
}

// The computer's superstars in the ring (not the men on the apron, not the eliminated)
bool Takable(const PPCContext &ctx, u8 *base, int i) {
  const u32 a = Actor(i);
  if (!a || bd::mem::try_load<u8>(a + 998) != 0 || g_out[i].load())
    return false;
  const u32 cpu = Method(ctx, base, a, 92);
  return cpu != 0 && cpu != 0xFFFFFFFF;
}

// A short press: the partner in the ring, else the next superstar; -1 none
int NextOf(const PPCContext &ctx, u8 *base, int me) {
  const u8 team = me >= 0 ? PlaceTeam(me) : 0xFF;
  for (const bool partner : {true, false})
    for (int k = 1; k <= 6; ++k) {
      const int i = (me + k) % 6;
      if (i != me && (!partner || (team != 0xFF && PlaceTeam(i) == team)) && Takable(ctx, base, i))
        return i;
    }
  return -1;
}

void Pick2K(const PPCContext &ctx, u8 *base, u32 user, bool match, std::vector<NameTag> &tags, int &help, bool &no_one) {
  struct State {
    bool open = false, told = false;
    int chosen = -1, wanted = -1;
    int64_t since = 0;
  };
  static State s_state[4];
  State &s = s_state[user];
  PadPick &p = g_pick[user];
  const int asked = p.asked.exchange(0);
  const bool open = p.open.load();
  if (!open && !asked && s.wanted < 0) {
    s.open = false;
    return;
  }
  if (!match || g_over.load()) {
    s = {};
    return;
  }
  const int me = MyPlace(ctx, base, user);
  if (me < 0 && !MayTake(user)) {
    s = {};
    return;
  }
  struct Place {
    int i;
    float x, y;
  };
  std::vector<Place> places;  // as on screen, from the left; out of the picture: at its right
  for (int i = 0; i < 6; ++i) {
    if (i != me && !Takable(ctx, base, i))
      continue;
    float world[3], x = 0, y = 0;
    bool ok = Bone(Actor(i), 120, world);
    if (ok)
      world[1] -= 65.f, ok = OnScreen(ctx, base, world, x, y);
    places.push_back({i, ok ? x : 2.f + float(i), ok ? y : 0.25f + 0.06f * float(i)});
  }
  std::sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.x < b.x; });
  const auto at = [&](int i) {
    for (size_t k = 0; k < places.size(); ++k)
      if (places[k].i == i)
        return int(k);
    return -1;
  };
  if (open && !s.open) {  // (just held: a short press's choice first)
    s = {};
    s.open = true;
    s.chosen = NextOf(ctx, base, me);
    p.across = 0, p.down_up = 0;
  }
  if (s.open && s.chosen != kNoOne && at(s.chosen) < 0)  // (none, or he left)
    s.chosen = places.empty() ? -1 : places[0].i;
  if (s.open) {
    const int across = p.across.exchange(0), down = p.down_up.exchange(0);
    if (down > 0 && me >= 0)
      s.chosen = kNoOne;
    else if (s.chosen == kNoOne && (down < 0 || across))
      s.chosen = NextOf(ctx, base, me);
    else if (across && !places.empty())
      s.chosen = places[size_t(std::clamp(at(s.chosen) + across, 0, int(places.size()) - 1))].i;
  }
  if (asked) {
    s.wanted = asked == 2 && s.open ? s.chosen : NextOf(ctx, base, me);
    s.since = NowMs(), s.told = false, s.open = false;
    if (s.wanted == me)
      s.wanted = -1;
  }
  if (s.wanted >= 0) {
    const bool gone = s.wanted == kNoOne ? me < 0 : s.wanted == me || !Takable(ctx, base, s.wanted);
    const auto busy = [&](int i) { return i >= 0 && i < 6 && (InMove(i) || !Free(Actor(i))); };
    if (gone || NowMs() - s.since > 10000) {
      BD_INFO("[relais] manette {} : choix {} oublie ({})", user, s.wanted, gone ? "plus a prendre" : "10 s sans moment permis");
      s.wanted = -1;
    } else if (busy(me) || busy(s.wanted)) {
      if (!std::exchange(s.told, true))
        BD_INFO("[relais] manette {} : choix {} attend la fin d'un coup ou d'une prise (moi {}, motions {} / {})", user, s.wanted, me,
                me >= 0 ? Anim(Actor(me)) : 0, s.wanted < 6 ? Anim(Actor(s.wanted)) : 0);
    } else {
      Take(ctx, base, user, me, s.wanted == kNoOne ? -1 : s.wanted);
      s.wanted = -1;
      return;
    }
  }
  if (!s.open && s.wanted < 0)
    return;
  for (const Place &pl : places) {
    const bool waits = !s.open && pl.i == s.wanted;
    if (!s.open && !waits)
      continue;
    std::string name = SuperstarName(ctx, base, Actor(pl.i));
    tags.push_back({std::min(pl.x, 0.95f), pl.y, name.empty() ? "?" : name, int(user), waits || pl.i == s.chosen, waits});
  }
  if (s.open)
    help = int(user), no_one = s.chosen == kNoOne;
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
  const int me = MyPlace(ctx, base, user);
  if (me < 0 && !MayTake(user)) {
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
      Take(ctx, base, user, -1, i);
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
    Take(ctx, base, user, me, i);
    return false;
  }
  if (wait)
    return true;
  Take(ctx, base, user, me, -1);
  return false;
}
}  // namespace

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): BACK in a match is ours (hidden from the game).
u16 Wwe12TagSwitchPad(u32 user, u16 buttons) {
  if (user >= 4 || !REXCVAR_GET(wwe12_tag_switch))
    return 0;
  const u16 newly = u16(buttons & ~g_buttons[user].exchange(buttons));
  PadPick &p = g_pick[user];
  if (!InMatch()) {
    p.down = 0, p.open = false;
    return 0;  // (BACK stays the game's in the menus)
  }
  if (REXCVAR_GET(wwe12_tag_switch_2k)) {
    const int64_t now = NowMs();
    if (newly & kPadBack)
      p.down = now, p.open = false, p.across = 0, p.down_up = 0;
    const int64_t since = p.down.load();
    if (!since)
      return kPadBack;
    if (!(buttons & kPadBack)) {
      p.asked = p.open.load() ? 2 : 1;
      p.down = 0, p.open = false;
      return kPadBack;
    }
    if (now - since >= 250)
      p.open = true;
    if (!p.open.load())
      return kPadBack;
    p.across += ((newly & kPadRight) ? 1 : 0) - ((newly & kPadLeft) ? 1 : 0);
    p.down_up += ((newly & kPadDown) ? 1 : 0) - ((newly & kPadUp) ? 1 : 0);
    return kPadBack | kPadCross;  // (the D-pad: the game's taunts)
  }
  if (newly & kPadBack)
    g_asked_ms[user] = NowMs();
  return kPadBack;
}

// From the same hook (wwe12_intros.cpp), before the buttons: the sticks choose while the names are shown, and don't move
// the superstar. X_INPUT_STATE: + 8 the left stick (x, y), + 12 the right one.
void Wwe12TagSwitchSticks(u32 user, u32 state) {
  if (user >= 4 || !REXCVAR_GET(wwe12_tag_switch) || !REXCVAR_GET(wwe12_tag_switch_2k))
    return;
  PadPick &p = g_pick[user];
  const auto axis = [&](u32 off) {
    const int l = int16_t(bd::mem::load<u16>(state + 8 + off)), r = int16_t(bd::mem::load<u16>(state + 12 + off));
    return std::abs(l) >= std::abs(r) ? l : r;
  };
  // (a step a push: over 60 % to one side, then back under 35 %; a stick already pushed as the names appear isn't one)
  const auto step = [](std::atomic<int> &was, int v) {
    const int old = was.load(), now = v > 19660 ? 1 : v < -19660 ? -1 : std::abs(v) < 11468 ? 0 : old;
    was = now;
    return now != old ? now : 0;
  };
  const int x = axis(0), y = axis(2);
  const bool flat = std::abs(x) >= std::abs(y);
  const int across = step(p.side, flat ? x : 0), up = step(p.tilt, flat ? 0 : y);
  if (!p.open.load())
    return;
  p.across += across, p.down_up -= up;
  for (u32 i = 8; i < 16; i += 4)
    bd::mem::store<u32>(state + i, 0);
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
  // One player alone: only around a switch, whatever the match (his "P1" was in his way, 2026-12-28).
  int people = 0, players = 0;
  for (int i = 0; i < 6; ++i)
    people += Actor(i) && !g_out[i].load() ? 1 : 0;
  for (u32 p = 0; p < 4; ++p) {
    bool plays = g_nobody[p].load();  // (a pad that left everyone to the computer is still a player)
    for (int i = 0; i < 6 && !plays; ++i) {
      const u32 a = Actor(i);
      plays = a && bd::mem::try_load<u32>(a + 1760) == p && Method(ctx, base, a, 92) == 0;
    }
    players += plays ? 1 : 0;
  }
  const bool way_2k = REXCVAR_GET(wwe12_tag_switch_2k);
  std::vector<NameTag> tags;
  int help = -1;
  bool no_one = false;
  if (way_2k)
    for (u32 p = 0; p < 4; ++p)
      Pick2K(ctx, base, p, match, tags, help, no_one);
  const bool names = !tags.empty() || help >= 0;
  if (names || g_tags_on.load()) {
    std::lock_guard lock(g_tags_mu);
    g_tags = std::move(tags), g_tags_help = help, g_tags_no_one = no_one;
  }
  g_tags_on = names;
  const bool marks = match && !g_over.load() &&
                     ((people >= 3 && players >= 2) || names || NowMs() - g_switched_ms <= 2000);
  g_marks_on = marks;
  for (int p = 0; p < 4; ++p) {
    float sx = -1.f, sy = -1.f, world[3];
    bool ok = false;
    for (int i = 0; i < 6 && marks && !ok; ++i) {
      const u32 a = Actor(i);
      // (not the computer's: some keep a pad number below 4 in these matches - issue #110, quinoesteban555)
      if (a && bd::mem::try_load<u32>(a + 1760) == u32(p) && Method(ctx, base, a, 92) == 0 && Bone(a, 120, world)) {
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
  if (way_2k)
    return;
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
  for (auto &p : g_pick)
    p.down = 0, p.open = false, p.asked = 0;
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
