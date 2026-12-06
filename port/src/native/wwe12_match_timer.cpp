// A match timer that counts up (2.0, session Gameplay; the user's choice "C" of 2026-12-06, a launcher option, off
// by default: he doesn't want it himself). WWE '12 shows a clock only when the match has a time limit, counting down,
// and its HUD element could not be found (docs/etude_types_de_match_2_0.md, "chronomètre"), so this one is ours: a
// small "m:ss" at the top of the screen, drawn as the Special Guest Referee's gauge is (an ImGui dialog over the game).
//
// - Time: the match's own frames. Wwe12MatchTimerTick runs once per match frame (from the I Quit tick, wwe12_iquit.cpp,
//   itself from the finisher gauge's per-frame read); the real time between two ticks is added, at most 100 ms (a
//   pause stops the ticks, so the timer stops too).
// - Counted only while the game's phase word 0x8317B7BC is 1 (menus, loadings, the match; 5 during the entrances,
//   wwe12_load_turbo.cpp): the entrances aren't counted.
// - Back to 0:00 at each match start (sub_822B51A0, called from its hook in wwe12_fps.cpp).
// - Hidden when no tick came for 250 ms (the pause menu, loadings) or the phase isn't 1; the dialog closes itself 5 s
//   after the last tick.

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_match_timer, false, "WWE12",
                    "Show a small match timer that counts up (m:ss, top of the screen) in every match.");

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>

#include <imgui.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>

#include "core/logging.h"
#include "core/memory_helpers.h"

rex::ui::ImGuiDrawer *Wwe12OverlayDrawer();               // wwe12_iquit.cpp
void Wwe12OverlayPost(std::function<void()> f);           // wwe12_iquit.cpp: on the UI thread

namespace {
constexpr u32 kPhase = 0x8317B7BC;  // 1 menus / loadings / the match, 5 the entrances

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::atomic<int64_t> g_tick_ms{0};    // the last match frame
std::atomic<int64_t> g_elapsed_ms{0};  // the match's time
std::atomic<bool> g_counting{false};   // the phase was 1 at the last tick
std::atomic<bool> g_shown{false};      // the dialog exists

class TimerOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit TimerOverlay(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnClose() override { g_shown = false; }
  void OnDraw(ImGuiIO &io) override {
    const int64_t idle = NowMs() - g_tick_ms.load();
    if (!REXCVAR_GET(wwe12_match_timer) || idle > 5000) {
      Close();  // (no match: the drawer stops drawing ImGui every frame)
      return;
    }
    if (idle > 250 || !g_counting.load())
      return;  // (the pause menu, a loading, the entrances: nothing over them)
    const int64_t s = g_elapsed_ms.load() / 1000;
    char text[16];
    std::snprintf(text, sizeof text, "%d:%02d", int(s / 60), int(s % 60));
    const float k = std::max(0.6f, io.DisplaySize.y / 1080.0f);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    ImFont *font = ImGui::GetFont();
    const float size = 26.f * k;
    const ImVec2 sz = font->CalcTextSizeA(size, FLT_MAX, 0.f, text);
    const float pad = 8.f * k;
    const float x = io.DisplaySize.x * 0.5f - sz.x * 0.5f, y = io.DisplaySize.y * 0.025f;
    dl->AddRectFilled(ImVec2(x - pad, y - pad * 0.5f), ImVec2(x + sz.x + pad, y + sz.y + pad * 0.5f), IM_COL32(0, 0, 0, 120),
                      6.f * k);
    dl->AddText(font, size, ImVec2(x + 1.5f * k, y + 1.5f * k), IM_COL32(0, 0, 0, 200), text);
    dl->AddText(font, size, ImVec2(x, y), IM_COL32(255, 255, 255, 235), text);
  }
};
}  // namespace

// A match starts (wwe12_fps.cpp, the hook of sub_822B51A0): back to 0:00.
void Wwe12MatchTimerStart() {
  g_elapsed_ms = 0;
  g_tick_ms = 0;
}

// Once per match frame (wwe12_iquit.cpp, Wwe12IQuitTick; game thread).
void Wwe12MatchTimerTick() {
  if (!REXCVAR_GET(wwe12_match_timer))
    return;
  const int64_t now = NowMs(), last = g_tick_ms.exchange(now);
  const bool counting = bd::mem::try_load<u32>(kPhase) == 1;
  if (counting != g_counting.exchange(counting))
    BD_INFO("[chrono] {} a {}:{:02}", counting ? "compte" : "arrete", g_elapsed_ms.load() / 60000,
            g_elapsed_ms.load() / 1000 % 60);
  if (counting && last > 0)
    g_elapsed_ms += std::clamp<int64_t>(now - last, 0, 100);
  if (!g_shown.load() && Wwe12OverlayDrawer() && !g_shown.exchange(true))
    Wwe12OverlayPost([] {
      if (rex::ui::ImGuiDrawer *d = Wwe12OverlayDrawer())
        new TimerOverlay(d);  // deletes itself 5 s after the last match frame
      else
        g_shown = false;
    });
}
