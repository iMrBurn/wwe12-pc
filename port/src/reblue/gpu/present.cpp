/**
 * @file    gpu/present.cpp
 * @brief   End of frame: the deferred clear, the swapchain
 * acquire/blit/present, and the pre-Runtime overlay-only present the installer
 * uses.
 *
 * @copyright Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *            All rights reserved.
 * @license   BSD 3-Clause License
 *            See LICENSE file in the project root for full license text.
 */
#include "gpu/frame.h"
#include "gpu/cpu_zones.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#if defined(__ANDROID__)
#include <time.h>

#include <android/native_window.h>
#endif

#include <plume_render_interface.h>
#if !defined(REBLUE_D3D11) && !defined(REBLUE_D3D12) && !defined(__APPLE__)
#include <plume_vulkan.h>  // (adaptive V-sync: the swap chain's present mode)
#endif

#include "gpu/gpu_profiling.h"

#include <rex/cvar.h>

#include "core/logging.h"
#include "engine/engine.h"
#include "gpu/backend.h"
#include "gpu/constant_buffers.h"
#include "gpu/output.h"
#include "gpu/settings.h"
#include "platform/platform.h"
#if defined(SVR_NATIVE_RENDERER)
#include "wwe12_frame_interp.h"
#endif

bool Wwe12LoadTurboSkipPresent();  // native/wwe12_load_turbo.cpp
#if defined(WWE12_DEV_PROBES)
void Wwe12ClockProbePresented();  // native/wwe12_clockprobe.cpp (Rendu 2.0, "two clocks")
#endif

// 1.3, the WWE 2K14 recomp's "late frame" idea: with V-sync, a frame that misses its vblank waits for
// the next one (shown 33 ms after the one before: a visible hitch on PCs that sit just under 60). A late
// frame is now shown at once (a tear line, on that frame only). Vulkan: the FIFO_RELAXED present mode
// (does exactly that, when the driver offers it); DirectX 12 / 11: that one present without V-sync.
// 1.3.1: OFF by default. "Late" is judged against the screen's refresh, not the game's own pace: at 30
// fps (cutscenes, entrances, the 30 fps mode) every frame spans 2 refreshes, and on a 120/144 Hz screen
// every 60 fps frame is "late" too, so each one was shown without V-sync: steady tearing (#63, #70).
// To bring it back, the test must compare with the game's target frame time (0x8324CE28), and Vulkan
// can't use FIFO_RELAXED for that (it tears whenever its queue is empty at a vblank).
REXCVAR_DEFINE_BOOL(svr_adaptive_vsync, false, "SvR",
                    "With V-sync on, a frame that comes too late is shown at once (may tear) instead "
                    "of waiting for the next screen refresh.");

// 1.3: sharpening of an enlarged picture (present pass, see UpscaleSharpness below).
REXCVAR_DEFINE_INT32(svr_upscale_sharpness, -1, "SvR",
                     "Sharpening of the picture when it is enlarged to the screen (0 = off, 100 = most, "
                     "-1 = automatic: 50, but off on GPUs built into the processor, where it costs frame time).")
    .range(-1, 100);

#if defined(SVR_NATIVE_RENDERER)
namespace bd::gpu {
struct GuestTexture;
}
void Wwe12RemoteOnPresent(bd::gpu::GuestTexture *front_buffer);  // wwe12_remote_pad.cpp
void Wwe12BenchmarkFrame(double interval_ms, double work_ms, double gpu_wait_ms);  // wwe12_benchmark.cpp
void Wwe12ThreadCpuReport(double frames);  // wwe12_thread_cpu.cpp: CPU per frame of each thread
void Wwe12CameraProbePresent();  // wwe12_camera_probe.cpp (dev, off by default)
float Wwe12GameGammaExponent();  // wwe12_gamma.cpp
bool Wwe12ConsolePicture();      // wwe12_gamma.cpp
void Wwe12MouseMenusPicture(int x, int y, int w, int h);  // wwe12_mouse_menus.cpp: the picture in the window
#endif

namespace bd::gpu {
#if defined(SVR_NATIVE_RENDERER)
float SvrHostAspect(const GuestTexture *host);  // native/svr_resources.cpp
#endif

namespace {

void ApplyVsync(VideoState &s) {
  if (!s.swap_chain)
    return;
  const bool vsync = Settings::Get().Vsync();
  s.swap_chain->setVsyncEnabled(vsync);
#if !defined(REBLUE_D3D11) && !defined(REBLUE_D3D12) && !defined(__APPLE__)
  // Adaptive V-sync on Vulkan: FIFO_RELAXED where the driver has it (asked once per swap chain).
  if (vsync && REXCVAR_GET(svr_adaptive_vsync)) {
    auto *vk = static_cast<plume::VulkanSwapChain *>(s.swap_chain.get());
    static const void *s_checked = nullptr;
    static bool s_relaxed = false;
    if (s_checked != vk && vk->surface != VK_NULL_HANDLE && vk->commandQueue && vk->commandQueue->device) {
      s_checked = vk;
      u32 count = 0;
      const VkPhysicalDevice gpu = vk->commandQueue->device->physicalDevice;
      vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, vk->surface, &count, nullptr);
      std::vector<VkPresentModeKHR> modes(count);
      vkGetPhysicalDeviceSurfacePresentModesKHR(gpu, vk->surface, &count, modes.data());
      s_relaxed = std::find(modes.begin(), modes.end(), VK_PRESENT_MODE_FIFO_RELAXED_KHR) != modes.end();
      BD_INFO("[present] adaptive V-sync: {}", s_relaxed ? "FIFO_RELAXED (late frames shown at once)"
                                                         : "not offered by this driver (plain V-sync)");
    }
    if (s_relaxed)
      vk->requiredPresentMode = VK_PRESENT_MODE_FIFO_RELAXED_KHR;
  }
#endif
}

#if defined(REBLUE_D3D11) || defined(REBLUE_D3D12)
// DirectX: true = present this frame without V-sync (it is late: more than 1.25 refreshes since the
// previous present). Counted for the [present] line every 10 s.
bool LatePresentNow(VideoState &s) {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point s_last{}, s_log{};
  static u32 s_late = 0;
  const auto now = Clock::now();
  const bool on = Settings::Get().Vsync() && REXCVAR_GET(svr_adaptive_vsync);
  u32 hz = s.swap_chain ? s.swap_chain->getRefreshRate() : 0;
  if (hz < 30 || hz > 500)
    hz = 60;
  const double since_ms = std::chrono::duration<double, std::milli>(now - s_last).count();
  const bool late = on && s_last.time_since_epoch().count() != 0 && since_ms > 1250.0 / hz;
  s_last = now;
  s_late += late;
  if (now - s_log > std::chrono::seconds(10)) {
    if (s_late)
      BD_INFO("[present] adaptive V-sync: {} late frame(s) shown at once in 10 s", s_late);
    s_late = 0;
    s_log = now;
  }
  return late;
}
#endif

constexpr i32 kIdleFPS = 30;

void PaceFrame(bool idle = false) {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point next{};
  i32 fps = bd::engine::Settings::Get().FPSLimit();
  if (bd::engine::SofdecPlayer::Playing())
    fps = 30;
  if (idle && (fps <= 0 || fps > kIdleFPS))
    fps = kIdleFPS;
  if (fps <= 0) {
    next = {};
    return;
  }
  const auto period = std::chrono::duration_cast<Clock::duration>(
      std::chrono::duration<double, std::milli>(1000.0 / fps));
  const auto now = Clock::now();
  if (next.time_since_epoch().count() != 0 && now < next) {
    std::this_thread::sleep_until(next);
    next += period;
  } else {
    next = now + period;
  }
}

// Frame accounting (1.4.2, #70; Jarrod's v0.3.0 found a quarter of the drawn frames thrown away on
// weak GPUs): every Present the game asks for ends here as shown or abandoned, with the reason, so
// a player's log proves whether frames are lost. One "[perf] frames:" line every 10 s.
enum AbandonReason { kAbandonTurbo, kAbandonNoFramebuffer, kAbandonAcquire, kAbandonNoTarget,
                     kAbandonSkipped, kAbandonReasons };
std::atomic<u32> g_present_calls{0}, g_present_repeated{0}, g_frames_shown{0};
std::atomic<u32> g_abandoned[kAbandonReasons]{};

void AbandonFrame(VideoState &s, std::unique_lock<std::mutex> &lock, AbandonReason why) {
  g_abandoned[why].fetch_add(1, std::memory_order_relaxed);
  s.frame_present_committed = true;
  if (!s.command_list_open)
    return;
  SubmitOpenListLocked(s);
  AdvanceAndWaitReused(s);
#if defined(WWE12_FRAME_INTERP)
  InterpFrameEnd(s, false);
#endif
  const u32 reclaimed = s.frame.load(std::memory_order_relaxed);
  lock.unlock();
  DrainSlot(s, reclaimed);
}

#if defined(__ANDROID__) && !defined(REBLUE_D3D12)
// Android gives the activity a new window after it went to the background (and on the Retroid
// Pocket 6 at start, portrait panel turned to landscape: GitHub issue #21). The swap chain keeps
// the old one: presents still succeed into a window nobody shows, or vkCreateSwapchainKHR answers
// NATIVE_WINDOW_IN_USE / SURFACE_LOST (all seen on the emulator). Black screen with the game
// running behind. So the window the swap chain was built on is watched, and the swap chain built
// again, surface included, when SDL hands another one.
// SDL keeps handing the old pointer after Android destroyed that window (onNativeSurfaceDestroyed
// releases it without clearing the property): we hold our own reference on the swap chain's
// window, so it is never freed under us, and a new window always has another address.
plume::RenderWindow g_swap_window = nullptr;

void HoldSwapWindow(plume::RenderWindow window) {
  if (window)
    ANativeWindow_acquire(window);
  if (g_swap_window)
    ANativeWindow_release(g_swap_window);
  g_swap_window = window;
}

// The SDL window if it is not the swap chain's, checked 4 times a second; else null.
plume::RenderWindow NewAndroidWindow() {
  static std::chrono::steady_clock::time_point s_last{};
  const auto now = std::chrono::steady_clock::now();
  if (now - s_last < std::chrono::milliseconds(250))
    return nullptr;
  s_last = now;
  plume::RenderWindow window{};
  if (!bd::platform::GetNativeRenderWindow(nullptr, window) || window == g_swap_window)
    return nullptr;
  return window;
}

// The old swap chain goes first: Android lets only one swap chain hold a window.
bool RebuildOnWindow(VideoState &s, plume::RenderWindow window) {
  ANativeWindow_acquire(window);  // kept alive while we build on it
  s.framebuffers.clear();
  s.swap_chain.reset();
  plume::RenderSwapChainDesc desc(window, kSwapChainFormat, kNumFrames + 1, false, kNumFrames);
  s.swap_chain = s.queue->createSwapChain(desc);
  if (s.swap_chain)
    s.swap_chain->resize();
  const bool ok = s.swap_chain && !s.swap_chain->isEmpty() && BuildFramebuffers(s) &&
                  BuildPresentSemaphores(s);
  HoldSwapWindow(window);  // even on failure: watch for the next window, not this one again
  ANativeWindow_release(window);
  if (!ok) {
    BD_ERROR("Swap chain rebuilt on the new Android window: failed");
    s.framebuffers.clear();
    return false;
  }
  BD_INFO("Swap chain rebuilt on the new Android window ({}x{})", s.swap_chain->getWidth(),
          s.swap_chain->getHeight());
  return true;
}
#endif

// Resizes the swap chain to the window (fences already waited, framebuffers cleared).
bool ResizeSwapChain(VideoState &s) {
#if defined(__ANDROID__) && !defined(REBLUE_D3D12)
  // Android, app in the background: the window is gone and every try fails. Once a second; the
  // new window, when the app comes back, is caught by NewAndroidWindow.
  static std::chrono::steady_clock::time_point s_last_fail{};
  const auto now = std::chrono::steady_clock::now();
  if (now - s_last_fail < std::chrono::seconds(1))
    return false;
  if (s.swap_chain && s.swap_chain->resize() && BuildFramebuffers(s) && BuildPresentSemaphores(s))
    return true;
  s_last_fail = now;
  return false;
#else
  if (s.swap_chain && s.swap_chain->resize() && BuildFramebuffers(s) && BuildPresentSemaphores(s))
    return true;
  if (s.swap_chain && s.swap_chain->getWidth() && s.swap_chain->getHeight())  // else minimized
    BD_ERROR("Swap chain resize failed");
  return false;
#endif
}

// new_window (Android): build the swap chain again on that window instead of resizing it.
void RebuildSwapChain(VideoState &s, plume::RenderWindow new_window = nullptr) {
  SubmitOpenListLocked(s);
  for (u32 i = 0; i < kNumFrames; ++i) {
    if (s.command_list_submitted[i]) {
      s.queue->waitForCommandFence(s.fences[i].get());
      s.command_list_submitted[i] = false;
    }
  }
  s.framebuffers.clear();
#if defined(__ANDROID__) && !defined(REBLUE_D3D12)
  if (new_window ? !RebuildOnWindow(s, new_window) : !ResizeSwapChain(s))
    return;
#else
  (void)new_window;
  if (!ResizeSwapChain(s))
    return;
#endif
  if (static_cast<AspectMode>(Settings::Get().AspectRatio()) ==
      AspectMode::Auto)
    Output::Recompute();
}

GuestTexture *SelectPresentSource(VideoState &s, GuestTexture *frontBuffer) {
  GuestTexture *last_rt = s.last_drawn_rt;
  GuestTexture *rt = (s.back_buffer_surface && last_rt == s.back_buffer_surface)
                         ? s.back_buffer_surface
                     : (frontBuffer && frontBuffer->texture) ? frontBuffer
                     : last_rt                               ? last_rt
                     : s.last_resolved_dst ? s.last_resolved_dst
                                           : s.back_buffer_surface;
  if (rt && rt->sourceSurface && rt->sourceSurface != rt &&
      rt->sourceSurface->texture &&
      rt->sourceSurface->sampleCount == plume::RenderSampleCount::COUNT_1 &&
      rt->sourceSurface->descriptorIndex != kInvalidDescriptorIndex) {
    rt = rt->sourceSurface;
  }
  return rt;
}

// 1.3: an enlarged picture (720p AUTO on a small GPU, 540p...) is sharpened in the present pass
// (gamma_correction_ps.hlsl), as the WWE 2K14 recomp's 720p mode does. Only when the picture is drawn
// wider than the scene was rendered; 0 turns it off.
u32 UpscaleSharpness(const GuestTexture *rt, u32 drawn_width) {
  if (!rt || !rt->width || rt->width >= drawn_width)
    return 0;
  const int configured = REXCVAR_GET(svr_upscale_sharpness);
  if (configured >= 0)
    return u32(std::min(configured, 100));
  // Automatic (1.4): small integrated GPUs (#70) are the ones that cannot spare the extra pass.
  static const bool integrated = [] {
    const auto *device = Video::HostDevice();
    return device && device->getDescription().type == plume::RenderDeviceType::INTEGRATED;
  }();
  return integrated ? 0u : 50u;
}

void RecordPresentPass(VideoState &s, GuestTexture *rt,
                       plume::RenderTexture *back,
                       plume::RenderFramebuffer *back_fb) {
  BD_GPU_ZONE("RecordPresentPass");
  if (rt->layout != plume::RenderTextureLayout::SHADER_READ) {
    const bool needs_discard =
        (rt->layout == plume::RenderTextureLayout::UNKNOWN);
    if (needs_discard) {
      s.command_list->barriers(
          plume::RenderBarrierStage::GRAPHICS,
          plume::RenderTextureBarrier(rt->texture,
                                      plume::RenderTextureLayout::COLOR_WRITE));
      s.command_list->discardTexture(rt->texture);
    }
    s.command_list->barriers(
        plume::RenderBarrierStage::GRAPHICS,
        plume::RenderTextureBarrier(rt->texture,
                                    plume::RenderTextureLayout::SHADER_READ));
    rt->layout = plume::RenderTextureLayout::SHADER_READ;
  }

  const u32 swap_w = s.swap_chain->getWidth();
  const u32 swap_h = s.swap_chain->getHeight();
  const u32 gamma_src_desc = rt->descriptorIndex;

  s.command_list->barriers(plume::RenderBarrierStage::GRAPHICS,
                           plume::RenderTextureBarrier(
                               back, plume::RenderTextureLayout::COLOR_WRITE));
  s.command_list->setFramebuffer(back_fb);

  // Stretch fills the swap chain whatever the render size: SvR renders at its own 16:9 size
  // (1280x720 on Android), so its render aspect alone kept the bars (Android #32, #35, #39).
  double present_aspect =
      Output::StretchToFill()                  ? 0.0
      : bd::engine::SofdecPlayer::Playing()    ? kDesignCanvasAspect
                                               : Output::RenderAspect();
#if defined(SVR_NATIVE_RENDERER)
  // A 3D scene drawn in the screen's shape (wwe12_widescreen): shown in that shape.
  if (present_aspect > 0.0 && !bd::engine::SofdecPlayer::Playing())
    if (const float aspect = SvrHostAspect(rt); aspect > 0.0f)
      present_aspect = aspect;
#endif
  u32 fit_w = swap_w, fit_h = swap_h;
  i32 off_x = 0, off_y = 0;
  Output::ComputeFit(swap_w, swap_h, present_aspect, fit_w, fit_h, off_x,
                          off_y);
#if defined(SVR_NATIVE_RENDERER)
  Wwe12MouseMenusPicture(off_x, off_y, int(fit_w), int(fit_h));
#endif
  {
    static u64 logged = 0;
    const u64 key = (u64(swap_w) << 48) ^ (u64(swap_h) << 32) ^ (u64(fit_w) << 16) ^ fit_h;
    if (key != logged) {
      logged = key;
      BD_INFO("[present] swap chain {}x{}, picture {}x{} at {},{} (bd_aspect_ratio {})", swap_w,
              swap_h, fit_w, fit_h, off_x, off_y, Settings::Get().AspectRatio());
    }
  }
  if (fit_w != swap_w || fit_h != swap_h) {
    s.command_list->clearColor(0, plume::RenderColor(0.0f, 0.0f, 0.0f, 1.0f));
  }
  s.command_list->setViewports(plume::RenderViewport(
      static_cast<float>(off_x), static_cast<float>(off_y),
      static_cast<float>(fit_w), static_cast<float>(fit_h)));
  s.command_list->setScissors(
      plume::RenderRect(off_x, off_y, off_x + static_cast<i32>(fit_w),
                        off_y + static_cast<i32>(fit_h)));
#if defined(SVR_NATIVE_RENDERER)
  // SvR's front buffer is already display-encoded (Blue Dragon's is linear and relies on the
  // pow(x, 0.5) scanout ramp its bdBuildGammaRampLUT hook captures). WWE '12's BRIGHTNESS option
  // is its scanout ramp, fitted as a power (native/wwe12_gamma.cpp; 1.0 when neutral), and the
  // CONSOLE picture adds the Xbox's TV correction (issue #48). Default: as written, plus the ramp.
  const float kPresentGamma = Wwe12GameGammaExponent();
  const float kPresentDisplayCorrection = Wwe12ConsolePicture() ? 1.0f : 0.0f;
  s.guest_gamma = 1.0f;
#else
  constexpr float kPresentGamma = 1.0f;
  constexpr float kPresentDisplayCorrection = 1.0f;
#endif
  s.command_list->setPipeline(s.gamma_correction_pipeline.get());
#if BD_COMPACT_TEXTURES
  const u32 gamma_src_index = CompactBindHost(s.command_list, gamma_src_desc);
#else
  const u32 gamma_src_index = gamma_src_desc;
#endif
  struct PresentPushConstants {
    u32 descriptor_index;
    u32 descriptor_index_2;
    float gamma;
    float display_correction;
  } pc{gamma_src_index, UpscaleSharpness(rt, fit_w), s.guest_gamma * kPresentGamma,
       kPresentDisplayCorrection};
#if defined(REBLUE_D3D11)
  D3D11BindHostSlot(gamma_src_desc, 0);
#endif
  s.command_list->setGraphicsPushConstants(kCopyPushConstantRangeIndex, &pc,
                                           kCopyPushConstantByteOffset,
                                           sizeof(pc));
  s.command_list->drawInstanced(3, 1, 0, 0);

  s.command_list->setViewports(plume::RenderViewport(
      0.0f, 0.0f, static_cast<float>(swap_w), static_cast<float>(swap_h)));
  s.command_list->setScissors(plume::RenderRect(0, 0, static_cast<i32>(swap_w),
                                                static_cast<i32>(swap_h)));

  if (g_overlay_draw_hook) {
    g_overlay_draw_hook(s.command_list, back_fb, swap_w, swap_h);
  }

  s.command_list->setFramebuffer(nullptr);
  s.command_list->barriers(
      plume::RenderBarrierStage::GRAPHICS,
      plume::RenderTextureBarrier(back, plume::RenderTextureLayout::PRESENT));
}

} // namespace

#if defined(WWE12_FRAME_INTERP)
void InterpApplyVsync(VideoState &s) { ApplyVsync(s); }
#endif

#if defined(__ANDROID__)
void NoteSwapChainWindow(plume::RenderWindow window) {
#if !defined(REBLUE_D3D12)
  HoldSwapWindow(window);
#else
  (void)window;
#endif
}
#endif

void Video::Clear(u32 flags, u32 color_argb, float depth, u32 stencil) {
  auto &s = state();
  std::lock_guard lock(s.mutex);
  s.frame_present_committed = false;
  BeginCommandList(s);
  if (!s.command_list_open)
    return;
  GuestTexture *rt = nullptr;
  GuestTexture *ds = nullptr;
  ResolveEffectiveTargets(s, rt, ds);
  const bool clear_color = (flags & kClearTarget) != 0 && rt != nullptr;
  const bool clear_depth = (flags & kClearZBuffer) != 0 && ds != nullptr;
  const bool clear_stencil = (flags & kClearStencil) != 0 && ds != nullptr;
  if (!clear_color && !clear_depth && !clear_stencil)
    return;
  if (!BindDrawFramebufferLocked(clear_color))
    return;
  if (clear_color)
    s.command_list->clearColor(0, ArgbToRenderColor(color_argb));
  if (clear_depth || clear_stencil) {
    s.command_list->clearDepthStencil(clear_depth, clear_stencil, depth,
                                      stencil);
  }
}

void Video::RequestResize() {
  state().resize_requested.store(true, std::memory_order_release);
}

// Frame cost statistics: every 10 s, one [perf] line. "work" is the render thread's time between
// two presents minus its waits (GPU fence, swap chain acquire/present, frame pacing): the CPU
// cost of recording a frame. "gpu wait" growing means the GPU is the limit; "work" near the
// frame interval means the CPU is.
struct FrameStats {
  using Clock = std::chrono::steady_clock;
  Clock::time_point window_start{}, last_present{};
  double wait_ms = 0;  // waits since the last present
  double sum_interval = 0, max_interval = 0, sum_work = 0, max_work = 0, sum_gpu = 0,
         max_gpu = 0, sum_swap = 0;
  u32 frames = 0, hitches = 0, fence_waits = 0;
  double window_cpu_ms = -1;  // render thread CPU time at window start, -1 = unknown
  double window_process_ms = -1;
};

// The render thread's own CPU time. "work" can include time spent waiting for the game's next
// frame; render CPU near "work" means recording frames is the limit, far below it means the
// game's logic is.
// The whole process's CPU time, beside it, tells how many cores the game keeps busy.
// (Windows: kernel + user time, counted in 100 ns units, updated at each scheduler tick.)
double CpuMs(bool whole_process) {
#if defined(__ANDROID__)
  timespec ts{};
  if (clock_gettime(whole_process ? CLOCK_PROCESS_CPUTIME_ID : CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#elif defined(_WIN32)
  FILETIME creation, exit, kernel, user;
  const BOOL ok = whole_process
                      ? GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)
                      : GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user);
  if (ok) {
    const auto ticks = [](const FILETIME &t) {
      return (u64(t.dwHighDateTime) << 32) | t.dwLowDateTime;
    };
    return double(ticks(kernel) + ticks(user)) / 1e4;
  }
  (void)whole_process;
#else
  (void)whole_process;
#endif
  return -1;
}
FrameStats g_frame_stats;
extern std::atomic<u64> g_geometry_hashed_bytes, g_geometry_sampled;  // svr_geometry.cpp
extern std::atomic<u64> g_geometry_hashed_small_bytes;                // svr_geometry.cpp
extern std::atomic<u64> g_texture_hashed_bytes, g_texture_sampled;    // svr_resources.cpp

double MsSince(FrameStats::Clock::time_point t) {
  return std::chrono::duration<double, std::milli>(FrameStats::Clock::now() - t).count();
}

#if defined(__ANDROID__)
}  // namespace bd::gpu
void Wwe12PerfHintReport(double work_ms);  // android/wwe12_perf_hint.cpp
namespace bd::gpu {
#endif

void FrameStatsPresented(double gpu_wait_ms, double swap_ms) {
  auto &fs = g_frame_stats;
  const auto now = FrameStats::Clock::now();
  if (fs.last_present.time_since_epoch().count() != 0) {
    const double interval = std::chrono::duration<double, std::milli>(now - fs.last_present).count();
    const double work = std::max(0.0, interval - fs.wait_ms);
#if defined(__ANDROID__)
    Wwe12PerfHintReport(work);
#endif
    fs.sum_interval += interval;
    fs.max_interval = std::max(fs.max_interval, interval);
    fs.sum_work += work;
    fs.max_work = std::max(fs.max_work, work);
    fs.sum_gpu += gpu_wait_ms;
    fs.max_gpu = std::max(fs.max_gpu, gpu_wait_ms);
    fs.sum_swap += swap_ms;
    fs.hitches += interval > 25.0;
    // 2026-12-05: each frame over 50 ms gets its own line (at most 10 per 10 s): where the render thread's time
    // went in that frame, the rest being the game's own code or a wait for the game's next frame.
    {
      using namespace zones;
      static u64 s_prev[kCount] = {};
      u64 delta[kCount];
      for (int i = 0; i < kCount; ++i) {
        const u64 cur = g_ns[i].load(std::memory_order_relaxed);
        delta[i] = cur >= s_prev[i] ? cur - s_prev[i] : cur;  // (the [perf] lines reset the totals)
        s_prev[i] = cur;
      }
      static u32 s_logged = 0;
      if (fs.frames == 0)
        s_logged = 0;
      if (interval > 50.0 && s_logged < 10) {
        ++s_logged;
        const auto ms = [&](Id id) { return delta[id] / 1e6; };
        BD_INFO("[hitch] {:.0f} ms: work {:.0f} | gpu wait {:.1f} | swap {:.1f} | draws {:.1f} (constants {:.1f}) | "
                "textures {:.1f} | geometry {:.1f} | present {:.1f} | game D3D {:.1f}",
                interval, work, gpu_wait_ms, swap_ms, ms(kDraws), ms(kConstants), ms(kTextures), ms(kGeometry),
                ms(kPresent), ms(kGuestD3D));
      }
    }
    // kNumFrames = 2: the fence wait is for the frame before this one. Over ~0.5 ms means the CPU
    // had to wait for the GPU to finish it (GPU bound, or a stall in the GPU queue).
    if (gpu_wait_ms > 0.5)
      ++fs.fence_waits;
#if defined(SVR_NATIVE_RENDERER)
    Wwe12BenchmarkFrame(interval, work, gpu_wait_ms);
    Wwe12CameraProbePresent();
#endif
    ++fs.frames;
  } else {
    fs.window_start = now;
    fs.window_cpu_ms = CpuMs(false);
    fs.window_process_ms = CpuMs(true);
  }
  fs.last_present = now;
  fs.wait_ms = 0;
  if (std::chrono::duration<double>(now - fs.window_start).count() >= 10.0 && fs.frames) {
    const double n = fs.frames;
    // Video memory in use / what the driver allows us, to spot a leak in players' logs.
    const Video::VideoMemory vram = Video::MemoryUsage();
    BD_INFO("[perf] {} frames: interval {:.1f} ms (max {:.1f}) | work {:.1f} ms (max {:.1f}) | "
            "gpu wait {:.1f} ms (max {:.1f}) | swap/vsync {:.1f} ms | hitches >25ms {} | "
            "vram {} / {} MB",
            fs.frames, fs.sum_interval / n, fs.max_interval, fs.sum_work / n, fs.max_work,
            fs.sum_gpu / n, fs.max_gpu, fs.sum_swap / n, fs.hitches, vram.used >> 20,
            vram.budget >> 20);
    // Every Present the game asked for: shown, or abandoned and why (#70). "repeated" = a second
    // Present in a frame already shown or abandoned (ignored).
    {
      const auto take = [](std::atomic<u32> &a) { return a.exchange(0, std::memory_order_relaxed); };
      const u32 calls = take(g_present_calls), shown = take(g_frames_shown),
                repeated = take(g_present_repeated), turbo = take(g_abandoned[kAbandonTurbo]),
                no_fb = take(g_abandoned[kAbandonNoFramebuffer]),
                acquire = take(g_abandoned[kAbandonAcquire]),
                no_target = take(g_abandoned[kAbandonNoTarget]),
                skipped = take(g_abandoned[kAbandonSkipped]);
      BD_INFO("[perf] frames: game presents {} | shown {} | abandoned {} (loading turbo {}, no "
              "window {}, swap chain {}, no picture {}, skipped {}) | repeated {} | waited for the "
              "previous frame's GPU work {} of {} frames",
              calls, shown, turbo + no_fb + acquire + no_target + skipped, turbo, no_fb, acquire,
              no_target, skipped, repeated, fs.fence_waits, fs.frames);
    }
    // Change checks of the game's memory (geometry and texture copies): MB hashed in full per
    // frame, and copies checked by sample instead.
    BD_INFO("[perf] hashed per frame: geometry {:.2f} MB ({:.2f} MB in buffers under 32 KiB, "
            "{:.0f} sampled), textures {:.2f} MB ({:.0f} sampled)",
            g_geometry_hashed_bytes.exchange(0) / n / 1048576.0,
            g_geometry_hashed_small_bytes.exchange(0) / n / 1048576.0,
            g_geometry_sampled.exchange(0) / n, g_texture_hashed_bytes.exchange(0) / n / 1048576.0,
            g_texture_sampled.exchange(0) / n);
    const double cpu_now = CpuMs(false), process_now = CpuMs(true);
    u64 blocks_uploaded = 0, blocks_reused = 0;
    ConstantBlockStats(blocks_uploaded, blocks_reused);
    if (cpu_now >= 0 && fs.window_cpu_ms >= 0)
      BD_INFO("[perf] cpu per frame: render thread {:.1f} ms (work {:.1f} ms) | whole game "
              "{:.1f} ms | constant blocks {:.0f} uploaded, {:.0f} reused",
              (cpu_now - fs.window_cpu_ms) / n, fs.sum_work / n,
              (process_now - fs.window_process_ms) / n, blocks_uploaded / n, blocks_reused / n);
#if defined(SVR_NATIVE_RENDERER)
    Wwe12ThreadCpuReport(n);
#endif
    {
      using namespace zones;
      const auto ms = [&](Id id) { return g_ns[id].exchange(0, std::memory_order_relaxed) / n / 1e6; };
      const double draws = ms(kDraws), constants = ms(kConstants), geometry = ms(kGeometry),
                   textures = ms(kTextures), present = ms(kPresent), guest_d3d = ms(kGuestD3D);
      // The rest of the render thread's time is the game's own code (recompiled). "game D3D" is
      // the game's own D3D functions inside our hooked calls (draws, state, Resolve, Swap).
      BD_INFO("[perf] render thread split per frame: draws {:.1f} ms (constants {:.1f} of it) | "
              "textures {:.1f} ms | geometry {:.1f} ms | present {:.1f} ms (waits included) | "
              "game D3D in hooks {:.1f} ms",
              draws, constants, textures, geometry, present, guest_d3d);
    }
    const double report_ms = MsSince(now);
    if (report_ms > 5.0)
      BD_INFO("[perf] these lines took {:.1f} ms (render thread)", report_ms);
    fs = FrameStats{};
    fs.window_start = now;
    fs.last_present = now;
    fs.window_cpu_ms = cpu_now;
    fs.window_process_ms = process_now;
  }
}

void Video::Present(GuestTexture *frontBuffer) {
  WWE12_CPU_ZONE(kPresent);
#if defined(SVR_NATIVE_RENDERER)
  // Test scripts (wwe12_remote_pad): the game's state, and a shot of this frame (before the lock:
  // the shot's read-back takes it).
  Wwe12RemoteOnPresent(frontBuffer);
#endif
  auto &s = state();
  if (s.shutting_down.load(std::memory_order_acquire))
    return;
  std::unique_lock lock(s.mutex);
  if (!s.ready || s.shutting_down.load(std::memory_order_acquire)) {
    return;
  }
  g_present_calls.fetch_add(1, std::memory_order_relaxed);
  if (s.frame_present_committed) {
    g_present_repeated.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  // WWE '12 turbo loading screens (native/wwe12_load_turbo.cpp): most frames are not shown.
  if (Wwe12LoadTurboSkipPresent()) {
    AbandonFrame(s, lock, kAbandonTurbo);
    return;
  }

  const bool resize_requested =
      s.resize_requested.exchange(false, std::memory_order_acq_rel);
#if defined(WWE12_FRAME_INTERP)
  // In-between frames (wwe12_frame_interp): a recorded frame is drawn into pictures that another thread shows. On
  // any trouble (window resized, nothing to show), it goes on below like any frame, that thread idle.
  if (InterpRecording() && s.swap_chain && !resize_requested && !s.framebuffers.empty() &&
      !s.swap_chain->needsResize()) {
    GuestTexture *shown = SelectPresentSource(s, frontBuffer);
    if (shown && shown->texture && shown->descriptorIndex != kInvalidDescriptorIndex &&
        shown->sampleCount == plume::RenderSampleCount::COUNT_1 && InterpPresent(s, shown, RecordPresentPass)) {
      const auto fence_start = FrameStats::Clock::now();
      AdvanceAndWaitReused(s);
      const double gpu_wait_ms = MsSince(fence_start);
      g_frames_shown.fetch_add(1, std::memory_order_relaxed);
      const u32 reclaimed = s.frame.load(std::memory_order_relaxed);
      s.frame_present_committed = true;
      InterpFrameEnd(s, true);
      Video::SyncBackBufferSizeLocked();
      lock.unlock();
      DrainSlot(s, reclaimed);
      const auto pace_start = FrameStats::Clock::now();
      PaceFrame();
      const double pace_ms = MsSince(pace_start);
      g_frame_stats.wait_ms += gpu_wait_ms + pace_ms;
      FrameStatsPresented(gpu_wait_ms, pace_ms);
      return;
    }
  }
  InterpDrain();
  InterpFlushPlain(s);
#endif
#if defined(__ANDROID__) && !defined(REBLUE_D3D12)
  if (plume::RenderWindow window = NewAndroidWindow())
    RebuildSwapChain(s, window);
  else
#endif
  if (!s.swap_chain || s.swap_chain->needsResize() || resize_requested) {
    RebuildSwapChain(s);
  }

  if (s.framebuffers.empty()) {
    AbandonFrame(s, lock, kAbandonNoFramebuffer);
    if (lock.owns_lock())
      lock.unlock();
    PaceFrame(true);
    return;
  }

  u32 texture_index = 0;
  const auto acquire_start = FrameStats::Clock::now();
  {
    BD_CPU_ZONE("AcquireTexture");
    if (!s.swap_chain->acquireTexture(
            s.acquire_semaphores[s.frame.load(std::memory_order_relaxed)].get(),
            &texture_index)) {
      RebuildSwapChain(s);
      if (s.framebuffers.empty() ||
          !s.swap_chain->acquireTexture(
              s.acquire_semaphores[s.frame.load(std::memory_order_relaxed)]
                  .get(),
              &texture_index)) {
        CheckDeviceRemoved("swapchain acquire");
        AbandonFrame(s, lock, kAbandonAcquire);
        return;
      }
    }
  }

  plume::RenderTexture *back = s.swap_chain->getTexture(texture_index);
  plume::RenderFramebuffer *back_fb = s.framebuffers[texture_index].get();
  double swap_ms = MsSince(acquire_start);

  GuestTexture *rt = SelectPresentSource(s, frontBuffer);

  const bool have_rt_blit =
      rt && rt->texture && rt->descriptorIndex != kInvalidDescriptorIndex &&
      rt->sampleCount == plume::RenderSampleCount::COUNT_1;
  if (!have_rt_blit) {
    static std::atomic<u32> s_log{0};
    const u32 n = s_log.fetch_add(1, std::memory_order_relaxed);
    if (n < 5) {
      BD_ERROR("Present #{} skipped: no drawable RT", n);
    }
    AbandonFrame(s, lock, kAbandonNoTarget);
    return;
  }

  BeginCommandList(s);
#if defined(WWE12_FRAME_INTERP)
  InterpFlushPlain(s);  // (a list opened just now)
#endif
  RecordPresentPass(s, rt, back, back_fb);

  const u32 cur = s.frame.load(std::memory_order_relaxed);
  s.command_lists[cur]->end();
  s.command_list_open = false;

  const plume::RenderCommandList *lists[] = {s.command_lists[cur].get()};
  plume::RenderCommandSemaphore *waits[] = {s.acquire_semaphores[cur].get()};
  plume::RenderCommandSemaphore *signals[] = {
      s.render_semaphores[texture_index].get()};
  {
    BD_CPU_ZONE("Submit");
    s.queue->executeCommandLists(lists, 1, waits, 1, signals, 1,
                                 s.fences[cur].get());
  }
  s.command_list_submitted[cur] = true;
  ApplyVsync(s);
  {
    BD_CPU_ZONE("PresentSwap");
    const auto present_start = FrameStats::Clock::now();
#if defined(REBLUE_D3D11) || defined(REBLUE_D3D12)
    const bool late = LatePresentNow(s);
    if (late)
      s.swap_chain->setVsyncEnabled(false);  // (this one present only; ApplyVsync sets it back)
#endif
    if (!s.swap_chain->present(texture_index, signals, 1)) {
      if (!CheckDeviceRemoved("swapchain present"))
        s.resize_requested.store(true, std::memory_order_release);
    }
#if defined(REBLUE_D3D11) || defined(REBLUE_D3D12)
    if (late)
      s.swap_chain->setVsyncEnabled(Settings::Get().Vsync());
#endif
    swap_ms += MsSince(present_start);
  }
#if defined(WWE12_DEV_PROBES)
  Wwe12ClockProbePresented();
#endif
  double gpu_wait_ms = 0;
  {
    BD_CPU_ZONE("WaitFence");
    const auto fence_start = FrameStats::Clock::now();
    AdvanceAndWaitReused(s);
    gpu_wait_ms = MsSince(fence_start);
  }
  g_frames_shown.fetch_add(1, std::memory_order_relaxed);
  const u32 reclaimed = s.frame.load(std::memory_order_relaxed);
  s.frame_present_committed = true;
#if defined(WWE12_FRAME_INTERP)
  InterpFrameEnd(s, false);
#endif
  BD_FRAME_MARK();
  Video::SyncBackBufferSizeLocked();
  lock.unlock();
  {
    BD_CPU_ZONE("DrainSlot");
    DrainSlot(s, reclaimed);
  }
  {
    BD_CPU_ZONE("PaceFrame");
    const auto pace_start = FrameStats::Clock::now();
    PaceFrame();
    swap_ms += MsSince(pace_start);
  }
  g_frame_stats.wait_ms += gpu_wait_ms + swap_ms;
  FrameStatsPresented(gpu_wait_ms, swap_ms);
}

void Video::SkipPresent() {
  auto &s = state();
  if (s.shutting_down.load(std::memory_order_acquire))
    return;
  std::unique_lock lock(s.mutex);
  if (!s.ready || s.shutting_down.load(std::memory_order_acquire) ||
      s.frame_present_committed) {
    return;
  }
  AbandonFrame(s, lock, kAbandonSkipped);
}

void Video::PresentOverlayFrame() {
  auto &s = state();
  if (s.shutting_down.load(std::memory_order_acquire))
    return;
  std::unique_lock lock(s.mutex);
  if (!s.swap_chain || s.ready)
    return;

  const bool resize_requested =
      s.resize_requested.exchange(false, std::memory_order_acq_rel);
  if (s.swap_chain->needsResize() || resize_requested) {
    for (u32 i = 0; i < kNumFrames; ++i) {
      if (s.command_list_submitted[i]) {
        s.queue->waitForCommandFence(s.fences[i].get());
        s.command_list_submitted[i] = false;
      }
    }
    s.framebuffers.clear();
    ResizeSwapChain(s);
  }
  if (s.framebuffers.empty())
    return;

  const u32 cur = s.frame.load(std::memory_order_relaxed);
  u32 texture_index = 0;
  if (!s.swap_chain->acquireTexture(s.acquire_semaphores[cur].get(),
                                    &texture_index)) {
    s.resize_requested.store(true, std::memory_order_release);
    return;
  }
  plume::RenderTexture *back = s.swap_chain->getTexture(texture_index);
  plume::RenderFramebuffer *back_fb = s.framebuffers[texture_index].get();
  const u32 swap_w = s.swap_chain->getWidth();
  const u32 swap_h = s.swap_chain->getHeight();

  BeginCommandList(s);
  if (!s.command_list_open)
    return;

  s.command_list->barriers(plume::RenderBarrierStage::GRAPHICS,
                           plume::RenderTextureBarrier(
                               back, plume::RenderTextureLayout::COLOR_WRITE));
  s.command_list->setFramebuffer(back_fb);
  s.command_list->clearColor(0, plume::RenderColor(0.0f, 0.0f, 0.0f, 1.0f));
  s.command_list->setViewports(plume::RenderViewport(
      0.0f, 0.0f, static_cast<float>(swap_w), static_cast<float>(swap_h)));
  s.command_list->setScissors(plume::RenderRect(0, 0, static_cast<i32>(swap_w),
                                                static_cast<i32>(swap_h)));
  if (g_overlay_draw_hook) {
    g_overlay_draw_hook(s.command_list, back_fb, swap_w, swap_h);
  }
  s.command_list->setFramebuffer(nullptr);
  s.command_list->barriers(
      plume::RenderBarrierStage::GRAPHICS,
      plume::RenderTextureBarrier(back, plume::RenderTextureLayout::PRESENT));

  s.command_lists[cur]->end();
  s.command_list_open = false;
  const plume::RenderCommandList *lists[] = {s.command_lists[cur].get()};
  plume::RenderCommandSemaphore *waits[] = {s.acquire_semaphores[cur].get()};
  plume::RenderCommandSemaphore *signals[] = {
      s.render_semaphores[texture_index].get()};
  s.queue->executeCommandLists(lists, 1, waits, 1, signals, 1,
                               s.fences[cur].get());
  s.command_list_submitted[cur] = true;
  ApplyVsync(s);
  if (!s.swap_chain->present(texture_index, signals, 1)) {
    CheckDeviceRemoved("swapchain present (overlay)");
  }
  AdvanceAndWaitReused(s);
  const u32 reclaimed = s.frame.load(std::memory_order_relaxed);
  lock.unlock();
  DrainSlot(s, reclaimed);
}

} // namespace bd::gpu
