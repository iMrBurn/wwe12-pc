// WWE '12: in-between frames (2026-12-22, Rendu; EXPERIMENTAL, off by default: wwe12_frame_interp).
//
// The idea is KaikoClanworth1's (SvR 2011 port, native_frame_interp, MIT); written here from its description, then set
// against his source (2.2.9): the pairing rules (nearest copy, same camera, handedness, effects, faded models), the
// step and bone rules, the 15 % cut and the table of matrices per shader follow his findings. The game stays at its 60 frames a second (logic, animation, controls); between two of them the renderer
// draws 1, 2 or 3 more, half way (a third, a quarter...) between the previous frame and the new one, for screens
// over 120 Hz. The picture is shown up to one game frame later than without it.
//
// How:
// 1. In a match at 60, the frame's plume command list is replaced by a recorder (List): nothing goes to the driver
//    until Present. The vertex shader constants of each draw and the vertex buffers the CPU rewrites are kept too.
// 2. Each draw is paired with the same draw of the previous frame (shaders, index buffer, range, target, texture; the
//    nearest one when there are several, seen by the same camera).
// 3. Present replays the recording once per in-between frame with the constants (camera c56.., world and bone
//    matrices c76..) and the CPU-skinned vertices blended with the previous frame's, then once as it was. Unlike
//    SvR 2011, WWE '12 skins its superstars on the CPU (sub_821E6C20): blending constants alone would leave them
//    at 60. A draw with no pair moves with the camera only.
// 4. The pictures go to a thread that owns the swap chain meanwhile and shows them evenly spaced.
//
// A frame goes without in-between frames when the camera cuts, when it reads a target back into the game's memory,
// or when a texture is new. What a frame adds to a texture kept from frame to frame (the skin, painted from its own
// previous state) is left out of the in-between ones and done once, by the frame itself. A "[interp]" line every 10 s counts all that.

#include "wwe12_frame_interp.h"

#if defined(WWE12_FRAME_INTERP)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include <xxhash.h>

#if defined(REBLUE_D3D12)
#include <plume_d3d12.h>
#else
#include <plume_vulkan.h>
#endif

#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "gpu/backend.h"
#include "gpu/constant_buffers.h"
#include "gpu/d3d.h"
#include "gpu/device.h"
#include "gpu/resources.h"
#include "gpu/settings.h"
#include "gpu/shaders/shader_cache.h"

REXCVAR_DEFINE_INT32(wwe12_frame_interp, 0, "WWE12",
                     "EXPERIMENTAL, matches at 60 fps (Vulkan, DirectX 12): in-between frames drawn and shown between "
                     "every two of the game's 60, which keeps its own speed. 0 = off, 1 = as many as the screen's "
                     "refresh rate allows, 2 = one (120 shown), 3 = two (180), 4 = three (240).")
    .range(0, 4);

bool Wwe12MatchSeen();        // wwe12_fps.cpp
bool Wwe12SceneMode();        // wwe12_fps.cpp
bool Wwe12LoadingScreenUp();  // wwe12_load_turbo.cpp

namespace bd::gpu {
namespace {

using Clock = std::chrono::steady_clock;
using Ms = std::chrono::duration<double, std::milli>;
double MsBetween(Clock::time_point a, Clock::time_point b) { return Ms(b - a).count(); }
Clock::duration FromMs(double ms) { return std::chrono::duration_cast<Clock::duration>(Ms(ms)); }

constexpr double kGameFrameMs = 1000.0 / 60.0;
constexpr u32 kMaxBetween = 3;
constexpr u32 kBlockBytes = 4096;
constexpr u32 kViewReg = 56;   // g_fm44ViewProj, 4 rows (313 of the game's 334 vertex shaders)
constexpr u32 kWorldReg = 76;  // g_fm43WorldMatrixArray, 3 rows a matrix, translation in w
// The rows of each vertex shader that are matrices (tools/gen_interp_shaders.py). The rows a shader doesn't declare hold
// what another draw left there; the others (colours, UV scrolls that wrap at 1, time) are taken from the new frame.
struct Rows {
  u8 first, count;
};
struct Layout {
  u8 camera, bones, blocks;
  Rows block[6];
};
struct ShaderLayout {
  u64 vs;
  u8 layout;
};
#include "wwe12_interp_shaders.inc"
constexpr u32 kNumLayouts = u32(std::size(kLayouts));
// The layout's number, -1 for a shader not in the table (nothing of it is blended).
i32 LayoutOf(u64 vs) {
  const auto *end = std::end(kShaderLayouts);
  const auto *it = std::lower_bound(std::begin(kShaderLayouts), end, vs,
                                    [](const ShaderLayout &a, u64 v) { return a.vs < v; });
  return it != end && it->vs == vs ? i32(it->layout) : -1;
}
// Units of the game's world (a superstar is ~180 high): more than this in one frame is another object, or a jump.
constexpr float kMaxMove = 100.0f;
// Kaiko's measures on SvR 2011 (same engine): two copies of a mesh are the same one within this distance and turn...
constexpr float kPairMove = 30.0f, kPairTurn = 0.25f;
// ...a bone that turned more than this is taken as it is now (half-way between two far turns it shrinks, then comes
// out mirrored: his whole crowd vanished when their cheer started over)...
constexpr float kBoneTurn = 0.5f;
// ...a camera changing by more than this share of itself is another shot, and a camera that isn't the main one must
// stay within this share, or follow the main one.
constexpr float kCut = 0.15f, kViewPair = 0.03f;

// Bytes without vector's zero fill.
struct Bytes {
  std::unique_ptr<u8[]> data;
  size_t size = 0, cap = 0;
  size_t Add(size_t n) {
    if (size + n > cap) {
      const size_t bigger = std::max(cap * 2, std::max<size_t>(size + n, 1u << 20));
      std::unique_ptr<u8[]> grown(new u8[bigger]);
      if (size)
        std::memcpy(grown.get(), data.get(), size);
      data = std::move(grown);
      cap = bigger;
    }
    const size_t at = size;
    size += n;
    return at;
  }
};

u64 BlockId(u64 gpu_address, const plume::RenderBufferReference &ref) {
#if defined(REBLUE_D3D12)
  (void)gpu_address;
  return (u64(reinterpret_cast<uintptr_t>(ref.ref)) << 24) ^ ref.offset;  // (a chunk is 16 MB)
#else
  (void)ref;
  return gpu_address;
#endif
}

// ---- one frame's data ----
struct Block {
  i32 prev = -1;    // the same draw's block in the previous frame
  i32 view = -1;    // its camera, for the draws that have no pair
  u32 layouts = 0;  // of the paired draws made with it (a bit each)
};
struct Stream {
  size_t at = 0;
  u32 size = 0, stride = 0;
  bool floats = false;  // 32-bit words as the CPU reads them
  i32 prev = -1;
  bool moved = false;   // (SettleStreams)
  u32 offsets[4] = {};  // float3 elements that move (position first)
  u32 elements = 0;
};
constexpr u32 kDrawStreams = 5;  // (the game uses streams 0-4)
struct Draw {
  i32 block = -1, layout = -1, view = -1;
  i32 streams[kDrawStreams];
  i32 next = -1;  // the next draw of the same kind
  bool effect = false;
  bool claimed = false;  // (previous frame: a draw of this frame's pair)
};
struct Group {
  i32 first = -1, last = -1;
  u32 count = 0;
};
struct View {
  float m[16];
  u32 draws = 0;      // all
  u32 scene = 0;      // full-size, depth-tested
  i32 partner = -1;   // the same camera in the previous frame
  float change = 1e9f;  // (by which share of itself it moved from the nearest one)
};
struct Frame {
  Bytes block_bytes, stream_bytes;
  std::vector<Block> blocks;
  std::vector<Stream> streams;
  std::unordered_map<u64, u32> block_ids;
  std::map<std::pair<const plume::RenderBuffer *, u64>, u32> stream_refs;
  std::vector<Draw> draws;
  std::unordered_map<u64, Group> groups;
  std::vector<View> views;
  float main_change = -1.0f;  // (the main camera's move, once met)
  bool valid = false;

  const float *BlockAt(u32 i) const { return reinterpret_cast<const float *>(block_bytes.data.get() + size_t(i) * kBlockBytes); }
  void Reset() {
    block_bytes.size = stream_bytes.size = 0;
    blocks.clear();
    streams.clear();
    block_ids.clear();
    stream_refs.clear();
    draws.clear();
    groups.clear();
    views.clear();
    main_change = -1.0f;
    valid = false;
  }
  // The match camera: the one of the most scene draws.
  i32 MainView() const {
    i32 best = -1;
    for (u32 i = 0; i < views.size(); ++i)
      if (views[i].scene && (best < 0 || views[i].scene > views[best].scene))
        best = i32(i);
    return best;
  }
};
Frame g_frames[2];
u32 g_cur = 0;
Frame &Cur() { return g_frames[g_cur]; }
Frame &Prev() { return g_frames[g_cur ^ 1]; }

std::atomic<bool> g_active{false};  // the next frame is recorded (set at the end of a Present)
bool g_split = false;  // part of this frame already went to the GPU (a read-back in the middle): not to be replayed
u32 g_between = 0;                  // in-between frames wanted per game frame while active

// ---- the recorder ----
struct Picture {
  std::unique_ptr<plume::RenderTexture> texture;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;
  bool free = true;  // g_show->mutex
};

// What a replay changes.
struct Swap {
  const std::vector<u64> *block_address = nullptr;                       // per block, 0 = as recorded
  const std::vector<plume::RenderBufferReference> *block_ref = nullptr;  // D3D12
  const std::vector<plume::RenderBufferReference> *stream_ref = nullptr;
  Picture *picture = nullptr;
  bool between = false;
};

plume::RenderTextureLayout TrackedLayout(const plume::RenderTexture *t) {
#if defined(REBLUE_D3D12)
  return static_cast<const plume::D3D12Texture *>(t)->layout;
#else
  return static_cast<const plume::VulkanTexture *>(t)->textureLayout;
#endif
}

plume::RenderBarrierStages StagesFor(plume::RenderTextureLayout layout) {
  return layout == plume::RenderTextureLayout::COPY_SOURCE || layout == plume::RenderTextureLayout::COPY_DEST
             ? plume::RenderBarrierStage::COPY
             : plume::RenderBarrierStage::GRAPHICS;
}

class List final : public plume::RenderCommandList {
public:
  plume::RenderCommandList *real = nullptr;
  bool recording = false;
  Picture *placeholder = nullptr;  // the picture RecordPresentPass was given
  i32 cur_block = -1;
  bool new_texture = false, readback = false;

  // What a frame does to a colour target, in order: is a second replay the same as the first?
  struct Use {
    bool written = false;     // cleared or drawn
    bool read_first = false;  // sampled into a target of its size before it was written
    bool kept = false;        // the frame adds to what the previous one left: written once, by the frame itself
    bool from_clean = false;  // drawn over the clear that ended the previous frame
    bool ends_clean = false;  // a clear came last
    plume::RenderColor color{};
  };
  // How the last recorded frame that wrote to a target left it: the game clears many after their use, for the next time.
  struct Left {
    bool clean = false;
    plume::RenderColor color{};
  };
  std::unordered_map<const plume::RenderTexture *, Left> left;

  // A draw of the game is about to go to `rt`. `scene`: the picture itself, never held back.
  void NoteTarget(const plume::RenderTexture *rt, bool blended, bool scene) {
    Use &u = uses_[rt];
    if (u.written || !blended || scene)
      return;
    const auto it = left.find(rt);
    if (it == left.end())
      unknown_ = true;  // (not seen yet: no in-between frame this time)
    else if (it->second.clean)
      u.from_clean = true;
    else
      Keep(u);
  }
  // It samples `t`, of the size of its target.
  void NoteFeedback(const plume::RenderTexture *t) {
    Use &u = uses_[t];
    if (!u.written)
      u.read_first = true;
  }
  // A target drawn over last frame's clear must be left as it was found.
  bool Repeatable() const {
    if (unknown_)
      return false;
    for (const auto &[texture, u] : uses_) {
      if (!u.from_clean || u.kept)
        continue;
      const auto it = left.find(texture);
      if (!u.ends_clean || it == left.end() || !SameColor(it->second.color, u.color))
        return false;
    }
    return true;
  }
  void SaveLeft() {
    for (const auto &[texture, u] : uses_)
      if (u.written)
        left[texture] = {u.ends_clean, u.color};
  }
  u32 KeptCount() const { return kept_; }

  void Reset() {
    code_.size = 0;
    touched_.clear();
    uses_.clear();
    target_ = nullptr;
    kept_ = 0;
    unknown_ = false;
    placeholder = nullptr;
    cur_block = -1;
    new_texture = readback = false;
  }

  void begin() override { real->begin(); }
  // (only Shutdown ends the alias: the frame is abandoned)
  void end() override {
    recording = false;
    Reset();
    real->end();
  }

  void barriers(plume::RenderBarrierStages stages, const plume::RenderBufferBarrier *bb, uint32_t bn,
                const plume::RenderTextureBarrier *tb, uint32_t tn) override {
    for (u32 i = 0; i < tn; ++i) {
      const plume::RenderTexture *t = tb[i].texture;
      if (placeholder && t == placeholder->texture.get())
        continue;
      // Nothing of this frame reached plume yet: what it tracks is the layout the frame started with.
      if (touched_.try_emplace(tb[i].texture, TrackedLayout(t)).second &&
          TrackedLayout(t) == plume::RenderTextureLayout::UNKNOWN)
        new_texture = true;
    }
    BarrierCmd c{stages, bn, tn};
    Put(Op::kBarriers, c, bb, bn * sizeof(*bb), tb, tn * sizeof(*tb));
  }
  void drawInstanced(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override {
    Drawn();
    Put(Op::kDraw, DrawCmd{a, b, c, 0, d});
  }
  void drawIndexedInstanced(uint32_t a, uint32_t b, uint32_t c, int32_t d, uint32_t e) override {
    Drawn();
    Put(Op::kDrawIndexed, DrawCmd{a, b, c, d, e});
  }
  void setPipeline(const plume::RenderPipeline *p) override { Put(Op::kPipeline, p); }
  void setGraphicsPipelineLayout(const plume::RenderPipelineLayout *p) override { Put(Op::kLayout, p); }
  void setGraphicsPushConstants(uint32_t range, const void *data, uint32_t offset, uint32_t size) override {
    PushCmd c{range, offset, size, -1};
#if !defined(REBLUE_D3D12)
    if (range == kGuestPushConstantRangeIndex && offset == 0 && size == sizeof(u64)) {
      u64 address;
      std::memcpy(&address, data, sizeof(address));
      const auto it = Cur().block_ids.find(address);
      c.block = cur_block = it == Cur().block_ids.end() ? -1 : i32(it->second);
    }
#endif
    Put(Op::kPush, c, data, size);
  }
  void setGraphicsDescriptorSet(plume::RenderDescriptorSet *set, uint32_t index) override {
    Put(Op::kSet, SetCmd{set, index});
  }
  void setGraphicsRootDescriptor(plume::RenderBufferReference ref, uint32_t index) override {
    RootCmd c{ref, index, -1};
#if defined(REBLUE_D3D12)
    if (index == 0) {
      const auto it = Cur().block_ids.find(BlockId(0, ref));
      c.block = cur_block = it == Cur().block_ids.end() ? -1 : i32(it->second);
    }
#endif
    Put(Op::kRoot, c);
  }
  void setIndexBuffer(const plume::RenderIndexBufferView *view) override { Put(Op::kIndex, *view); }
  void setVertexBuffers(uint32_t first, const plume::RenderVertexBufferView *views, uint32_t count,
                        const plume::RenderInputSlot *slots) override {
    VertexCmd c{first, count};
    ViewEx ex[16];
    count = std::min(count, 16u);
    c.count = count;
    for (u32 i = 0; i < count; ++i) {
      ex[i].view = views[i];
      ex[i].stream = FindStream(views[i].buffer, ex[i].delta);
    }
    Put(Op::kVertex, c, ex, count * sizeof(ViewEx), slots, count * sizeof(*slots));
  }
  void setViewports(const plume::RenderViewport *v, uint32_t n) override { Put(Op::kViewports, n, v, n * sizeof(*v)); }
  void setScissors(const plume::RenderRect *r, uint32_t n) override { Put(Op::kScissors, n, r, n * sizeof(*r)); }
  void setFramebuffer(const plume::RenderFramebuffer *fb) override {
    const plume::RenderTexture *color = ColorOf(fb);
    target_ = color ? &uses_[color] : nullptr;
    Put(Op::kFramebuffer, fb);
  }
  void setDepthBias(float a, float b, float c) override { Put(Op::kDepthBias, DepthBiasCmd{a, b, c}); }
  void clearColor(uint32_t index, plume::RenderColor color, const plume::RenderRect *r, uint32_t n) override {
    if (target_) {
      Written(*target_);
      if (!n && index == 0) {
        target_->ends_clean = true;
        target_->color = color;
      }
    }
    Put(Op::kClearColor, ClearColorCmd{color, index, n}, r, n * sizeof(*r));
  }
  void clearDepthStencil(bool d, bool s, float depth, uint32_t stencil, const plume::RenderRect *r,
                         uint32_t n) override {
    Put(Op::kClearDepth, ClearDepthCmd{d, s, depth, stencil, n}, r, n * sizeof(*r));
  }
  void copyBufferRegion(plume::RenderBufferReference dst, plume::RenderBufferReference src, uint64_t size) override {
    Put(Op::kCopyBufferRegion, CopyBufferCmd{dst, src, size});
  }
  void copyTextureRegion(const plume::RenderTextureCopyLocation &dst, const plume::RenderTextureCopyLocation &src,
                         uint32_t x, uint32_t y, uint32_t z, const plume::RenderBox *box) override {
    if (dst.type == plume::RenderTextureCopyType::PLACED_FOOTPRINT)
      readback = true;
    else if (dst.texture)
      Written(uses_[dst.texture]);
    CopyRegionCmd c{dst, src, x, y, z, box != nullptr, {}};
    if (box)
      c.box = *box;
    Put(Op::kCopyRegion, c);
  }
  void copyTexture(const plume::RenderTexture *dst, const plume::RenderTexture *src) override {
    Written(uses_[dst]);
    Put(Op::kCopyTexture, TwoTextures{dst, src});
  }
  void resolveTexture(const plume::RenderTexture *dst, const plume::RenderTexture *src) override {
    Written(uses_[dst]);
    Put(Op::kResolve, TwoTextures{dst, src});
  }
  void discardTexture(const plume::RenderTexture *t) override {
    Written(uses_[t]);
    Put(Op::kDiscard, t);
  }

  // Never used by the renderer in a frame.
  void dispatch(uint32_t, uint32_t, uint32_t) override { Unexpected("dispatch"); }
  void traceRays(uint32_t, uint32_t, uint32_t, plume::RenderBufferReference,
                 const plume::RenderShaderBindingGroupsInfo &) override {
    Unexpected("traceRays");
  }
  void setComputePipelineLayout(const plume::RenderPipelineLayout *) override { Unexpected("compute"); }
  void setComputePushConstants(uint32_t, const void *, uint32_t, uint32_t) override { Unexpected("compute"); }
  void setComputeDescriptorSet(plume::RenderDescriptorSet *, uint32_t) override { Unexpected("compute"); }
  void setRaytracingPipelineLayout(const plume::RenderPipelineLayout *) override { Unexpected("raytracing"); }
  void setRaytracingPushConstants(uint32_t, const void *, uint32_t, uint32_t) override { Unexpected("raytracing"); }
  void setRaytracingDescriptorSet(plume::RenderDescriptorSet *, uint32_t) override { Unexpected("raytracing"); }
  void copyBuffer(const plume::RenderBuffer *, const plume::RenderBuffer *) override { Unexpected("copyBuffer"); }
  void resolveTextureRegion(const plume::RenderTexture *, uint32_t, uint32_t, const plume::RenderTexture *,
                            const plume::RenderRect *, plume::RenderResolveMode) override {
    Unexpected("resolveTextureRegion");
  }
  void buildBottomLevelAS(const plume::RenderAccelerationStructure *, plume::RenderBufferReference,
                          const plume::RenderBottomLevelASBuildInfo &) override {
    Unexpected("acceleration structure");
  }
  void buildTopLevelAS(const plume::RenderAccelerationStructure *, plume::RenderBufferReference,
                       plume::RenderBufferReference, const plume::RenderTopLevelASBuildInfo &) override {
    Unexpected("acceleration structure");
  }
  void resetQueryPool(const plume::RenderQueryPool *, uint32_t, uint32_t) override { Unexpected("query"); }
  void writeTimestamp(const plume::RenderQueryPool *, uint32_t) override { Unexpected("query"); }

  void Replay(plume::RenderCommandList *out, const Swap &swap) const {
    const u8 *p = code_.data.get();
    const u8 *const stop = p + code_.size;
    // An in-between frame leaves the kept textures alone.
    const bool hold = swap.between && kept_ != 0;
    bool held = false;
    const auto is_kept = [&](const plume::RenderTexture *t) {
      const auto it = uses_.find(t);
      return it != uses_.end() && it->second.kept;
    };
    while (p < stop) {
      Header h;
      std::memcpy(&h, p, sizeof(h));
      const u8 *body = p + sizeof(Header);
      p += h.bytes;
      switch (h.op) {
      case Op::kBarriers: {
        const auto &c = As<BarrierCmd>(body);
        const auto *bb = reinterpret_cast<const plume::RenderBufferBarrier *>(body + Pad(sizeof(c)));
        const auto *tb = reinterpret_cast<const plume::RenderTextureBarrier *>(
            body + Pad(sizeof(c)) + Pad(c.buffers * sizeof(plume::RenderBufferBarrier)));
        if (placeholder && c.textures == 1 && tb->texture == placeholder->texture.get()) {
          // The present pass's target: one of our pictures, left ready to be copied.
          const bool done = tb->layout == plume::RenderTextureLayout::PRESENT;
          const plume::RenderTextureBarrier b(swap.picture->texture.get(),
                                              done ? plume::RenderTextureLayout::COPY_SOURCE : tb->layout);
          out->barriers(done ? plume::RenderBarrierStages(plume::RenderBarrierStage::COPY) : c.stages, nullptr, 0, &b, 1);
          break;
        }
        out->barriers(c.stages, c.buffers ? bb : nullptr, c.buffers, c.textures ? tb : nullptr, c.textures);
        break;
      }
      case Op::kDraw: {
        if (held)
          break;
        const auto &c = As<DrawCmd>(body);
        out->drawInstanced(c.count, c.instances, c.start, c.start_instance);
        break;
      }
      case Op::kDrawIndexed: {
        if (held)
          break;
        const auto &c = As<DrawCmd>(body);
        out->drawIndexedInstanced(c.count, c.instances, c.start, c.base, c.start_instance);
        break;
      }
      case Op::kPipeline: out->setPipeline(As<const plume::RenderPipeline *>(body)); break;
      case Op::kLayout: out->setGraphicsPipelineLayout(As<const plume::RenderPipelineLayout *>(body)); break;
      case Op::kPush: {
        const auto &c = As<PushCmd>(body);
        const void *data = body + Pad(sizeof(c));
        if (c.block >= 0 && swap.block_address && (*swap.block_address)[c.block])
          data = &(*swap.block_address)[c.block];
        out->setGraphicsPushConstants(c.range, data, c.offset, c.size);
        break;
      }
      case Op::kSet: {
        const auto &c = As<SetCmd>(body);
        out->setGraphicsDescriptorSet(c.set, c.index);
        break;
      }
      case Op::kRoot: {
        const auto &c = As<RootCmd>(body);
        const bool other = c.block >= 0 && swap.block_ref && (*swap.block_ref)[c.block].ref;
        out->setGraphicsRootDescriptor(other ? (*swap.block_ref)[c.block] : c.ref, c.index);
        break;
      }
      case Op::kIndex: out->setIndexBuffer(&As<plume::RenderIndexBufferView>(body)); break;
      case Op::kVertex: {
        const auto &c = As<VertexCmd>(body);
        const auto *ex = reinterpret_cast<const ViewEx *>(body + Pad(sizeof(c)));
        const auto *slots =
            reinterpret_cast<const plume::RenderInputSlot *>(body + Pad(sizeof(c)) + Pad(c.count * sizeof(ViewEx)));
        plume::RenderVertexBufferView views[16];
        for (u32 i = 0; i < c.count; ++i) {
          views[i] = ex[i].view;
          if (ex[i].stream >= 0 && swap.stream_ref) {
            const auto &r = (*swap.stream_ref)[ex[i].stream];
            if (r.ref)
              views[i].buffer = plume::RenderBufferReference(r.ref, r.offset + ex[i].delta);
          }
        }
        out->setVertexBuffers(c.first, views, c.count, slots);
        break;
      }
      case Op::kViewports: {
        const u32 n = As<u32>(body);
        out->setViewports(reinterpret_cast<const plume::RenderViewport *>(body + Pad(sizeof(u32))), n);
        break;
      }
      case Op::kScissors: {
        const u32 n = As<u32>(body);
        out->setScissors(reinterpret_cast<const plume::RenderRect *>(body + Pad(sizeof(u32))), n);
        break;
      }
      case Op::kFramebuffer: {
        const auto *fb = As<const plume::RenderFramebuffer *>(body);
        held = hold && is_kept(ColorOf(fb));
        out->setFramebuffer(placeholder && fb == placeholder->framebuffer.get() ? swap.picture->framebuffer.get() : fb);
        break;
      }
      case Op::kDepthBias: {
        const auto &c = As<DepthBiasCmd>(body);
        out->setDepthBias(c.bias, c.clamp, c.slope);
        break;
      }
      case Op::kClearColor: {
        if (held)
          break;
        const auto &c = As<ClearColorCmd>(body);
        out->clearColor(c.index, c.color,
                        c.rects ? reinterpret_cast<const plume::RenderRect *>(body + Pad(sizeof(c))) : nullptr, c.rects);
        break;
      }
      case Op::kClearDepth: {
        const auto &c = As<ClearDepthCmd>(body);
        out->clearDepthStencil(c.d, c.s, c.depth, c.stencil,
                               c.rects ? reinterpret_cast<const plume::RenderRect *>(body + Pad(sizeof(c))) : nullptr,
                               c.rects);
        break;
      }
      case Op::kCopyBufferRegion: {
        const auto &c = As<CopyBufferCmd>(body);
        out->copyBufferRegion(c.dst, c.src, c.size);
        break;
      }
      case Op::kCopyRegion: {
        const auto &c = As<CopyRegionCmd>(body);
        if (hold && is_kept(c.dst.texture))
          break;
        out->copyTextureRegion(c.dst, c.src, c.x, c.y, c.z, c.has_box ? &c.box : nullptr);
        break;
      }
      case Op::kCopyTexture: {
        const auto &c = As<TwoTextures>(body);
        if (hold && is_kept(c.dst))
          break;
        out->copyTexture(c.dst, c.src);
        break;
      }
      case Op::kResolve: {
        const auto &c = As<TwoTextures>(body);
        if (hold && is_kept(c.dst))
          break;
        out->resolveTexture(c.dst, c.src);
        break;
      }
      case Op::kDiscard: {
        const auto *t = As<const plume::RenderTexture *>(body);
        if (!hold || !is_kept(t))
          out->discardTexture(t);
        break;
      }
      }
    }
  }

  // Every texture back in the layout the frame started with, for the next replay.
  void RestoreLayouts(plume::RenderCommandList *out) const {
    std::vector<plume::RenderTextureBarrier> copy, graphics;
    for (const auto &[texture, layout] : touched_)
      if (TrackedLayout(texture) != layout)
        (StagesFor(layout) == plume::RenderBarrierStages(plume::RenderBarrierStage::COPY) ? copy : graphics)
            .emplace_back(texture, layout);
    if (!copy.empty())
      out->barriers(plume::RenderBarrierStage::COPY, nullptr, 0, copy.data(), u32(copy.size()));
    if (!graphics.empty())
      out->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, graphics.data(), u32(graphics.size()));
  }

private:
  enum class Op : u32 {
    kBarriers, kDraw, kDrawIndexed, kPipeline, kLayout, kPush, kSet, kRoot, kIndex, kVertex, kViewports, kScissors,
    kFramebuffer, kDepthBias, kClearColor, kClearDepth, kCopyBufferRegion, kCopyRegion, kCopyTexture, kResolve, kDiscard
  };
  struct Header {
    Op op;
    u32 bytes;  // to the next command, header included
  };
  struct BarrierCmd {
    plume::RenderBarrierStages stages;
    u32 buffers, textures;
  };
  struct DrawCmd {
    u32 count, instances, start;
    i32 base;
    u32 start_instance;
  };
  struct PushCmd {
    u32 range, offset, size;
    i32 block;
  };
  struct SetCmd {
    plume::RenderDescriptorSet *set;
    u32 index;
  };
  struct RootCmd {
    plume::RenderBufferReference ref;
    u32 index;
    i32 block;
  };
  struct VertexCmd {
    u32 first, count;
  };
  struct ViewEx {
    plume::RenderVertexBufferView view;
    i32 stream = -1;
    u64 delta = 0;
  };
  struct DepthBiasCmd {
    float bias, clamp, slope;
  };
  struct ClearColorCmd {
    plume::RenderColor color;
    u32 index, rects;
  };
  struct ClearDepthCmd {
    bool d, s;
    float depth;
    u32 stencil, rects;
  };
  struct CopyBufferCmd {
    plume::RenderBufferReference dst, src;
    u64 size;
  };
  struct CopyRegionCmd {
    plume::RenderTextureCopyLocation dst, src;
    u32 x, y, z;
    bool has_box;
    plume::RenderBox box;
  };
  struct TwoTextures {
    const plume::RenderTexture *dst, *src;
  };

  static constexpr size_t Pad(size_t n) { return (n + 7) & ~size_t(7); }
  template <typename T> static const T &As(const u8 *p) { return *reinterpret_cast<const T *>(p); }

  template <typename T>
  void Put(Op op, const T &cmd, const void *a = nullptr, size_t an = 0, const void *b = nullptr, size_t bn = 0) {
    static_assert(std::is_trivially_copyable_v<T>);
    const size_t bytes = sizeof(Header) + Pad(sizeof(T)) + Pad(an) + Pad(bn);
    u8 *p = nullptr;
    {
      const size_t at = code_.Add(bytes);
      p = code_.data.get() + at;
    }
    const Header h{op, u32(bytes)};
    std::memcpy(p, &h, sizeof(h));
    p += sizeof(Header);
    std::memcpy(p, &cmd, sizeof(T));
    p += Pad(sizeof(T));
    if (an)
      std::memcpy(p, a, an);
    p += Pad(an);
    if (bn)
      std::memcpy(p, b, bn);
  }

  static i32 FindStream(const plume::RenderBufferReference &ref, u64 &delta) {
    const auto &refs = Cur().stream_refs;
    auto it = refs.upper_bound({ref.ref, ref.offset});
    if (!ref.ref || it == refs.begin())
      return -1;
    --it;
    if (it->first.first != ref.ref || ref.offset >= it->first.second + Cur().streams[it->second].size)
      return -1;
    delta = ref.offset - it->first.second;
    return i32(it->second);
  }

  static void Unexpected(const char *what) {
    static std::atomic<u32> s_logged{0};
    if (s_logged.fetch_add(1) < 8)
      BD_ERROR("[interp] {} is not recorded: this command is lost", what);
  }

  static const plume::RenderTexture *ColorOf(const plume::RenderFramebuffer *fb) {
    if (!fb)
      return nullptr;
#if defined(REBLUE_D3D12)
    const auto &colors = static_cast<const plume::D3D12Framebuffer *>(fb)->colorTargets;
#else
    const auto &colors = static_cast<const plume::VulkanFramebuffer *>(fb)->colorAttachments;
#endif
    return colors.empty() ? nullptr : colors[0];
  }
  static bool SameColor(const plume::RenderColor &a, const plume::RenderColor &b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
  }
  void Keep(Use &u) {
    kept_ += !u.kept;
    u.kept = true;
  }
  void Written(Use &u) {
    if (!u.written && u.read_first)
      Keep(u);
    u.written = true;
    u.ends_clean = false;
  }
  void Drawn() {
    if (target_)
      Written(*target_);
  }

  Bytes code_;
  std::unordered_map<const plume::RenderTexture *, Use> uses_;
  Use *target_ = nullptr;  // the bound framebuffer's (map nodes don't move)
  u32 kept_ = 0;
  bool unknown_ = false;
  std::unordered_map<plume::RenderTexture *, plume::RenderTextureLayout> touched_;
};
List g_list;

// ---- statistics (render thread; the shown / dropped counts come from the presenting thread) ----
struct Stats {
  Clock::time_point start{};
  u32 frames = 0, with = 0, drawn = 0, first = 0, readback = 0, new_texture = 0, accumulates = 0, cuts = 0, busy = 0, still = 0;
  u64 draws = 0, matched = 0, effects = 0, other_camera = 0, jumped = 0, stepped = 0, streams = 0, blended_streams = 0;
  u64 held = 0;  // textures left alone by the in-between frames
  double blend_ms = 0, replay_ms = 0, max_cut = 0;
};
Stats g_stats;
std::atomic<u32> g_shown{0}, g_dropped{0};
// Time the GPU takes to draw a frame's pictures (they are one submission): the first one is due that long after it.
std::atomic<double> g_gpu_ms{2.0};

// ---- the presenting thread ----
struct Job {
  Picture *picture;
  Clock::time_point due;
  Clock::time_point drawn;  // when the frame went to the GPU
  bool first;
};
struct Show {
  std::mutex mutex;
  std::condition_variable wake, idle;
  std::deque<Job> jobs;
  bool busy = false;   // a job is being shown
  bool hurry = false;  // drain: no waiting
  std::vector<std::unique_ptr<Picture>> pictures;
  u32 width = 0, height = 0;
  static constexpr u32 kSlots = 3;
  std::unique_ptr<plume::RenderCommandList> lists[kSlots];
  std::unique_ptr<plume::RenderCommandFence> fences[kSlots];
  std::unique_ptr<plume::RenderCommandSemaphore> acquired[kSlots];
  bool submitted[kSlots] = {};
  u32 slot = 0;
  bool ready = false;
};
Show *g_show = nullptr;  // (never freed: its thread lives as long as the process)

void ShowPicture(Show &w, const Job &job) {
  auto &s = state();
  Picture *picture = job.picture;
  const u32 k = w.slot;
  w.slot = (k + 1) % Show::kSlots;
  if (w.submitted[k]) {
    s.queue->waitForCommandFence(w.fences[k].get());
    w.submitted[k] = false;
  }
  u32 index = 0;
  if (!s.swap_chain->acquireTexture(w.acquired[k].get(), &index)) {
    s.resize_requested.store(true, std::memory_order_release);
    return;
  }
  plume::RenderTexture *back = s.swap_chain->getTexture(index);
  plume::RenderCommandList *list = w.lists[k].get();
  list->begin();
  list->barriers(plume::RenderBarrierStage::COPY,
                 plume::RenderTextureBarrier(back, plume::RenderTextureLayout::COPY_DEST));
  list->copyTexture(back, picture->texture.get());
  // (GRAPHICS: the next use of this image starts its barrier from the stage the acquire semaphore waits at)
  list->barriers(plume::RenderBarrierStage::GRAPHICS,
                 plume::RenderTextureBarrier(back, plume::RenderTextureLayout::PRESENT));
  list->end();
  const plume::RenderCommandList *lists[] = {list};
  plume::RenderCommandSemaphore *waits[] = {w.acquired[k].get()};
  plume::RenderCommandSemaphore *signals[] = {s.render_semaphores[index].get()};
  s.queue->executeCommandLists(lists, 1, waits, 1, signals, 1, w.fences[k].get());
  w.submitted[k] = true;
  InterpApplyVsync(s);
  if (!s.swap_chain->present(index, signals, 1))
    s.resize_requested.store(true, std::memory_order_release);
  g_shown.fetch_add(1, std::memory_order_relaxed);
  if (!job.first)
    return;
  const auto wait = Clock::now();
  s.queue->waitForCommandFence(w.fences[k].get());
  w.submitted[k] = false;
  const auto done = Clock::now();
  const double gpu = g_gpu_ms.load(std::memory_order_relaxed);
  // No wait: the GPU was done before the picture was due, that time can shrink.
  g_gpu_ms.store(MsBetween(wait, done) > 0.3 ? gpu + (MsBetween(job.drawn, done) - gpu) * 0.1 : gpu - 0.02,
                 std::memory_order_relaxed);
}

void ShowThread(Show &w) {
  std::unique_lock lock(w.mutex);
  for (;;) {
    w.wake.wait(lock, [&] { return !w.jobs.empty(); });
    const Job job = w.jobs.front();
    auto now = Clock::now();
    // More than a game frame late with others behind it: not worth showing.
    const bool drop = !w.hurry && w.jobs.size() > 1 && now > job.due + FromMs(kGameFrameMs);
    if (!drop && !w.hurry && now < job.due) {
      const auto coarse = job.due - FromMs(1.5);
      if (now < coarse) {
        w.wake.wait_until(lock, coarse);
        continue;  // (woken early by a new job or a drain: look again)
      }
      lock.unlock();
      while (Clock::now() < job.due)
        std::this_thread::yield();
      lock.lock();
    }
    w.jobs.pop_front();
    w.busy = true;
    lock.unlock();
    if (drop)
      g_dropped.fetch_add(1, std::memory_order_relaxed);
    else
      ShowPicture(w, job);
    lock.lock();
    // Its copy is in the queue: whatever is drawn into it next comes after.
    job.picture->free = true;
    w.busy = false;
    w.idle.notify_all();
  }
}

bool EnsureShow(VideoState &s) {
  if (g_show)
    return g_show->ready;
  g_show = new Show;
  for (u32 i = 0; i < Show::kSlots; ++i) {
    g_show->lists[i] = s.queue->createCommandList();
    g_show->fences[i] = s.device->createCommandFence();
    g_show->acquired[i] = s.device->createCommandSemaphore();
    if (!g_show->lists[i] || !g_show->fences[i] || !g_show->acquired[i]) {
      BD_ERROR("[interp] no command list for the presenting thread: in-between frames off");
      return false;
    }
  }
  g_show->ready = true;
  std::thread([] { ShowThread(*g_show); }).detach();
  return true;
}

// The pictures, at the swap chain's size. They are only replaced when the GPU is done with every one.
bool EnsurePictures(VideoState &s) {
  Show &w = *g_show;
  const u32 width = s.swap_chain->getWidth(), height = s.swap_chain->getHeight();
  const u32 count = (g_between + 1) * 2 + 1;
  if (w.width == width && w.height == height && w.pictures.size() >= count)
    return true;
  InterpDrain();
  for (u32 i = 0; i < kNumFrames; ++i)
    if (s.command_list_submitted[i]) {
      s.queue->waitForCommandFence(s.fences[i].get());
      s.command_list_submitted[i] = false;
    }
  std::lock_guard lock(w.mutex);
  w.pictures.clear();
  w.width = w.height = 0;
  for (u32 i = 0; i < count; ++i) {
    auto p = std::make_unique<Picture>();
    p->texture = CreateHostTexture(s.device.get(),
                                   plume::RenderTextureDesc::ColorTarget(width, height, kSwapChainFormat),
                                   "in-between picture");
    if (!p->texture)
      return false;
    const plume::RenderTexture *color[1] = {p->texture.get()};
    p->framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(color, 1));
    if (!p->framebuffer)
      return false;
    w.pictures.push_back(std::move(p));
  }
  w.width = width;
  w.height = height;
  BD_INFO("[interp] {} pictures of {}x{}", count, width, height);
  return true;
}

// Up to `wanted` free pictures (at least one: waits for it, a quarter of a second at most).
std::vector<Picture *> TakePictures(u32 wanted) {
  Show &w = *g_show;
  std::unique_lock lock(w.mutex);
  std::vector<Picture *> out;
  w.idle.wait_for(lock, std::chrono::milliseconds(250), [&] {
    return std::any_of(w.pictures.begin(), w.pictures.end(), [](const auto &p) { return p->free; });
  });
  for (auto &p : w.pictures)
    if (p->free && out.size() < wanted) {
      p->free = false;
      out.push_back(p.get());
    }
  return out;
}

// ---- blending ----
void BlendFloats(float *out, const float *a, const float *b, float t, u32 n) {
  for (u32 i = 0; i < n; ++i) {
    const float v = a[i] + (b[i] - a[i]) * t;
    out[i] = std::fabs(v) < 1e30f ? v : b[i];  // (integers or infinities in a register: the new frame's)
  }
}

// How much the camera turned and moved between two view-projections: over 1 = another shot. Rows x, y and w, each
// divided by the length of its direction: a direction and a distance along it.
float ViewChange(const float *a, const float *b) {
  float worst = 0;
  for (const u32 row : {0u, 1u, 3u}) {
    const float *p = a + row * 4, *q = b + row * 4;
    const float lp = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
    const float lq = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
    if (!(lp > 1e-8f) || !(lq > 1e-8f))
      return 2.0f;
    float turn = 0;
    for (u32 i = 0; i < 3; ++i)
      turn += (p[i] / lp - q[i] / lq) * (p[i] / lp - q[i] / lq);
    worst = std::max(worst, std::sqrt(turn) / 0.2f);
    worst = std::max(worst, std::fabs(p[3] / lp - q[3] / lq) / 250.0f);
  }
  return worst;
}

float ViewShare(const float *a, const float *b) {
  float change = 0, size = 0;
  for (u32 i = 0; i < 16; ++i) {
    change += std::fabs(b[i] - a[i]);
    size += std::fabs(b[i]);
  }
  const float share = size > 0 ? change / size : 1e9f;
  return share < 1e9f ? share : 1e9f;  // (NaN)
}

// A mirrored camera (half of an arena's stands can be drawn with one) looks near by its numbers: never a partner.
bool Mirrored(const float *v) {
  const float *x = v, *y = v + 4, *w = v + 12;
  return x[0] * (y[1] * w[2] - y[2] * w[1]) - x[1] * (y[0] * w[2] - y[2] * w[0]) + x[2] * (y[0] * w[1] - y[1] * w[0]) < 0;
}

// The camera's place in this frame's list, with its partner in the previous frame.
i32 ViewOf(Frame &cur, const Frame &prev, const float *m) {
  for (u32 i = 0; i < cur.views.size(); ++i)
    if (std::memcmp(cur.views[i].m, m, 64) == 0)
      return i32(i);
  if (cur.views.size() >= 256)
    return -1;
  View v;
  std::memcpy(v.m, m, 64);
  if (prev.valid) {
    i32 best = -1;
    for (u32 q = 0; q < prev.views.size(); ++q) {
      if (Mirrored(prev.views[q].m) != Mirrored(m))
        continue;
      const float share = ViewShare(prev.views[q].m, m);
      if (share < v.change)
        v.change = share, best = i32(q);
    }
    const bool main = best >= 0 && best == prev.MainView();
    if (main && v.change <= kCut)
      cur.main_change = v.change;
    const float follow = cur.main_change >= 0 ? std::min(kCut, 1.5f * cur.main_change + 0.01f) : 0.0f;
    if (v.change <= (main ? kCut : std::max(kViewPair, follow)))
      v.partner = best;
  }
  cur.views.push_back(v);
  return i32(cur.views.size() - 1);
}

// The largest move and turn between two frames of `bones` world matrices.
void WorldChange(const float *a, const float *b, u32 bones, float &move, float &turn) {
  move = turn = 0;
  for (u32 i = kWorldReg * 4; i < (kWorldReg + bones * 3) * 4; ++i) {
    const float d = std::fabs(b[i] - a[i]);
    float &worst = (i & 3) == 3 ? move : turn;
    if (!(d <= worst))
      worst = d < 1e9f ? d : 1e9f;
  }
}

struct Blended {
  std::vector<u64> block_address;
  std::vector<plume::RenderBufferReference> block_ref, stream_ref;
};

template <typename F> void EachLayout(u32 mask, F &&f) {
  for (u32 l = 0; l < kNumLayouts; ++l)
    if (mask >> l & 1)
      f(kLayouts[l]);
}

bool SameMoving(const float *a, const float *b, u32 mask) {
  bool same = true;
  const auto differs = [&](u32 first, u32 rows) { return std::memcmp(a + first * 4, b + first * 4, rows * 16) != 0; };
  EachLayout(mask, [&](const Layout &l) {
    if ((l.camera && differs(kViewReg, 4)) || (l.bones && differs(kWorldReg, l.bones * 3u)))
      same = false;
    for (u32 i = 0; i < l.blocks && same; ++i)
      same = !differs(l.block[i].first, l.block[i].count);
  });
  return same;
}

// A matrix with a row that changed by over half its size was switched, not moved: taken as it is now, whole (rows of
// two frames in one matrix tear what is drawn with it).
bool Stepped(const float *a, const float *b, const Rows &rows) {
  for (u32 row = rows.first; row < u32(rows.first) + rows.count; ++row) {
    float change = 0, size = 0;
    for (u32 k = row * 4; k < row * 4 + 4; ++k) {
      change = std::max(change, std::fabs(b[k] - a[k]));
      size = std::max({size, std::fabs(a[k]), std::fabs(b[k])});
    }
    if (change > 0.5f * size)
      return true;
  }
  return false;
}

void BlendRows(float *out, const float *a, const float *b, u32 mask, float t) {
  EachLayout(mask, [&](const Layout &l) {
    if (l.camera)
      BlendFloats(out + kViewReg * 4, a + kViewReg * 4, b + kViewReg * 4, t, 16);
    for (u32 bone = 0; bone < l.bones; ++bone) {
      const u32 at = (kWorldReg + bone * 3) * 4;
      float turn = 0;
      for (u32 i = 0; i < 12; ++i)
        if ((i & 3) != 3)
          turn = std::max(turn, std::fabs(b[at + i] - a[at + i]));
      if (turn <= kBoneTurn)
        BlendFloats(out + at, a + at, b + at, t, 12);
    }
    for (u32 i = 0; i < l.blocks; ++i)
      if (!Stepped(a, b, l.block[i]))
        BlendFloats(out + l.block[i].first * 4, a + l.block[i].first * 4, b + l.block[i].first * 4, t, l.block[i].count * 4u);
      else
        ++g_stats.stepped;
  });
}

// Before the replays: which vertex buffers moved, and which jumped (as a whole: a mesh with some of its vertices moved
// and the others not is torn).
void SettleStreams() {
  Frame &cur = Cur();
  const Frame &prev = Prev();
  for (Stream &c : cur.streams) {
    if (c.prev < 0 || !c.elements)
      continue;
    const u8 *a = prev.stream_bytes.data.get() + prev.streams[u32(c.prev)].at;
    const u8 *b = cur.stream_bytes.data.get() + c.at;
    if (std::memcmp(a, b, c.size) == 0)
      continue;
    float move = 0;
    for (u32 v = 0, n = c.size / c.stride; v < n; ++v) {
      float pa[3], pb[3];
      std::memcpy(pa, a + size_t(v) * c.stride + c.offsets[0], 12);
      std::memcpy(pb, b + size_t(v) * c.stride + c.offsets[0], 12);
      for (u32 j = 0; j < 3; ++j)
        move = std::max(move, std::fabs(pb[j] - pa[j]));
    }
    if (move > kMaxMove)
      ++g_stats.jumped;
    else
      c.moved = true;
  }
}

// Nothing to put between the two frames (a held picture).
bool NothingMoved() {
  const Frame &cur = Cur(), &prev = Prev();
  for (const View &v : cur.views)
    if (v.partner >= 0 && std::memcmp(v.m, prev.views[u32(v.partner)].m, 64) != 0)
      return false;
  for (const Stream &c : cur.streams)
    if (c.moved)
      return false;
  for (u32 i = 0; i < cur.blocks.size(); ++i)
    if (cur.blocks[i].prev >= 0 && !SameMoving(prev.BlockAt(u32(cur.blocks[i].prev)), cur.BlockAt(i), cur.blocks[i].layouts))
      return false;
  return true;
}

void BlendFrame(float t, Blended &out) {
  const Frame &cur = Cur(), &prev = Prev();
  out.block_address.assign(cur.blocks.size(), 0);
  out.block_ref.assign(cur.blocks.size(), {});
  out.stream_ref.assign(cur.streams.size(), {});
  alignas(16) float work[kBlockBytes / 4];
  for (u32 i = 0; i < cur.blocks.size(); ++i) {
    const float *b = cur.BlockAt(i);
    const Block &block = cur.blocks[i];
    if (block.prev >= 0) {
      const float *a = prev.BlockAt(u32(block.prev));
      if (SameMoving(a, b, block.layouts))
        continue;
      std::memcpy(work, b, kBlockBytes);
      BlendRows(work, a, b, block.layouts, t);
    } else {
      const i32 partner = block.view >= 0 ? cur.views[u32(block.view)].partner : -1;
      if (partner < 0 || std::memcmp(prev.views[u32(partner)].m, b + kViewReg * 4, 64) == 0)
        continue;
      std::memcpy(work, b, kBlockBytes);
      BlendFloats(work + kViewReg * 4, prev.views[u32(partner)].m, b + kViewReg * 4, t, 16);
    }
    const ConstantAllocation mem = AllocateUploadBytes(kBlockBytes, 256);
    if (!mem.memory)
      return;
    std::memcpy(mem.memory, work, kBlockBytes);
    out.block_address[i] = mem.gpuAddress;
#if defined(REBLUE_D3D12)
    out.block_ref[i] = mem.ref;
#endif
  }
  for (u32 i = 0; i < cur.streams.size(); ++i) {
    const Stream &c = cur.streams[i];
    if (!c.moved)
      continue;
    const Stream &q = prev.streams[u32(c.prev)];
    const u8 *a = prev.stream_bytes.data.get() + q.at;
    const u8 *b = cur.stream_bytes.data.get() + c.at;
    const ConstantAllocation mem = AllocateUploadBytes(c.size, 256);
    if (!mem.memory)
      return;
    u8 *dst = mem.memory;  // (write-combined: each vertex is made aside, then written once)
    alignas(16) u8 vertex[256];
    const u32 count = c.size / c.stride;
    for (u32 v = 0; v < count; ++v, a += c.stride, b += c.stride, dst += c.stride) {
      std::memcpy(vertex, b, c.stride);
      for (u32 e = 0; e < c.elements; ++e) {
        float pa[3], pb[3];
        std::memcpy(pa, a + c.offsets[e], 12);
        std::memcpy(pb, b + c.offsets[e], 12);
        BlendFloats(pb, pa, pb, t, 3);
        std::memcpy(vertex + c.offsets[e], pb, 12);
      }
      std::memcpy(dst, vertex, c.stride);
    }
    if (const u32 rest = c.size - count * c.stride)
      std::memcpy(dst, b, rest);
    out.stream_ref[i] = mem.ref;
    ++g_stats.blended_streams;
  }
}

// ---- when ----
u32 ScreenHz(VideoState &s) {
  static Clock::time_point s_asked{};
  static u32 s_hz = 60;
  const auto now = Clock::now();
  if (now - s_asked < std::chrono::seconds(2))
    return s_hz;
  s_asked = now;
  MONITORINFOEXW info{};
  info.cbSize = sizeof(info);
  DEVMODEW mode{};
  mode.dmSize = sizeof(mode);
  const HWND window = reinterpret_cast<HWND>(s.swap_chain->getWindow());
  if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info) &&
      EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1)
    s_hz = mode.dmDisplayFrequency;
  return s_hz;
}

// In-between frames per game frame that the setting and the screen allow (0: none).
u32 WantedBetween(VideoState &s) {
  const i32 mode = REXCVAR_GET(wwe12_frame_interp);
  if (mode <= 0 || !s.swap_chain || s.swap_chain->isEmpty())
    return 0;
  const u32 hz = ScreenHz(s);
  const bool vsync = Settings::Get().Vsync();
  const u32 fit = std::min<u32>((hz + 3) / 60, kMaxBetween + 1);  // (119.88 Hz screens say 119)
  u32 shown = mode == 1 ? fit : u32(mode);
  if (vsync)
    shown = std::min(shown, fit);  // V-sync cannot show more than the screen does
  const u32 between = shown > 1 ? shown - 1 : 0;
  static i32 s_logged = -1;
  const i32 key = i32(hz * 16 + between * 2 + vsync);
  if (key != s_logged) {
    s_logged = key;
    BD_INFO("[interp] setting {}, screen {} Hz, V-sync {}: {} frames shown a second in matches", mode, hz,
            vsync ? "on" : "off", 60 * (between + 1));
  }
  return between;
}

// The match's own clock runs (frames, read by the game's sub_82257EB0): not the entrances (their stage lights jump from
// frame to frame), the pause, the scenes, nor the menus after a first match.
bool ClockRuns() {
  static u32 s_last = 0, s_stood = 1000;
  const u32 clock = bd::mem::load<u32>(0x8317B7D4);
  s_stood = clock != s_last ? 0 : std::min(s_stood + 1, 1000u);
  s_last = clock;
  return s_stood < 30;
}

bool MatchAt60() {
  return ClockRuns() && Wwe12MatchSeen() && !Wwe12SceneMode() && !Wwe12LoadingScreenUp() && bd::mem::load<u32>(0x8324CE28 + 8) == 60;
}

// A PC that no longer holds the game's 60 with them goes without for a while (10 s, then twice as long each time).
bool HoldsSpeed() {
  static Clock::time_point s_window{}, s_off_until{}, s_last{};
  static u32 s_frames = 0;
  static double s_pause = 10.0;
  const auto now = Clock::now();
  if (now < s_off_until)
    return false;
  if (now - s_last > std::chrono::milliseconds(500)) {  // just (re)started
    s_window = now;
    s_frames = 0;
  }
  s_last = now;
  ++s_frames;
  const double ms = MsBetween(s_window, now);
  if (ms < 3000.0)
    return true;
  const double fps = s_frames * 1000.0 / ms;
  s_window = now;
  s_frames = 0;
  static u32 s_good = 0;
  if (fps >= 55.0) {
    if (++s_good >= 10)  // (half a minute without trouble)
      s_pause = 10.0;
    return true;
  }
  s_good = 0;
  s_off_until = now + FromMs(s_pause * 1000.0);
  BD_INFO("[interp] {:.1f} game frames a second: no in-between frames for {:.0f} s", fps, s_pause);
  s_pause = std::min(s_pause * 2, 160.0);
  return false;
}

void Report() {
  Stats &st = g_stats;
  const auto now = Clock::now();
  if (st.start.time_since_epoch().count() == 0)
    st.start = now;
  const double s = MsBetween(st.start, now) / 1000.0;
  if (s < 10.0 || !st.frames)
    return;
  const double n = st.frames;
  BD_INFO("[interp] {:.1f} game frames/s, {:.1f} shown/s ({} dropped) | {} of {} frames with in-between ones ({} drawn) "
          "| without: {} first, {} read-back, {} new texture, {} a target not left as found, {} cuts, {} nothing "
          "moved, {} no picture free | draws paired {:.1f} % of {:.0f} (effects {:.0f}, another camera {:.0f} a frame), "
          "jumps {}, matrices switched {}, moving vertex buffers {:.0f} ({:.0f} blended) a frame | blend {:.2f} "
          "ms, replay {:.2f} ms a frame | textures painted once {:.1f} a frame | largest camera move kept {:.1f} % (cut: 15)",
          n / s, g_shown.exchange(0) / s, g_dropped.exchange(0), st.with, st.frames, st.drawn, st.first, st.readback,
          st.new_texture, st.accumulates, st.cuts, st.still, st.busy, st.draws ? 100.0 * st.matched / st.draws : 0.0, st.draws / n,
          st.effects / n, st.other_camera / n, st.jumped, st.stepped,
          st.streams / n, st.blended_streams / n, st.blend_ms / n, st.replay_ms / n, st.held / n, st.max_cut * 100.0);
  st = Stats{};
  st.start = now;
}

// Pace of the shown frames: the game's frames come at 60 with some jitter, their pictures leave on a clock that
// follows them slowly.
Clock::time_point NextBase() {
  static Clock::time_point s_base{};
  const auto target = Clock::now() + FromMs(std::clamp(g_gpu_ms.load(std::memory_order_relaxed) + 0.5, 1.0,
                                                         kGameFrameMs / (g_between + 1)));
  const auto expected = s_base + FromMs(kGameFrameMs);
  const double off = MsBetween(expected, target);
  s_base = std::fabs(off) > 5.0 ? target : expected + FromMs(off * 0.1);
  return s_base;
}

}  // namespace

bool InterpActive() { return g_active.load(std::memory_order_relaxed); }

plume::RenderCommandList *InterpWrapList(plume::RenderCommandList *real) {
  if (!InterpActive())
    return real;
  g_list.Reset();
  g_list.real = real;
  g_list.recording = true;
  return &g_list;
}

bool InterpRecording() { return g_list.recording; }

void InterpFlushPlain(VideoState &s) {
  if (!g_list.recording)
    return;
  g_list.recording = false;
  g_split = true;
  if (s.command_list == &g_list)
    s.command_list = g_list.real;
  g_list.Replay(g_list.real, Swap{});
  g_list.Reset();
}

void InterpDrain() {
  if (!g_show || !g_show->ready)
    return;
  Show &w = *g_show;
  {
    std::unique_lock lock(w.mutex);
    w.hurry = true;
    w.wake.notify_all();
    const bool done = w.idle.wait_for(lock, std::chrono::seconds(2), [&] { return w.jobs.empty() && !w.busy; });
    w.hurry = false;
    if (!done) {
      BD_WARN("[interp] the presenting thread did not finish in 2 s");
      return;
    }
  }
  for (u32 i = 0; i < Show::kSlots; ++i)
    if (w.submitted[i]) {
      state().queue->waitForCommandFence(w.fences[i].get());
      w.submitted[i] = false;
    }
}

void InterpNoteVsBlock(u64 gpu_address, plume::RenderBufferReference ref, const u8 *cpu) {
  Frame &f = Cur();
  const size_t at = f.block_bytes.Add(kBlockBytes);
  std::memcpy(f.block_bytes.data.get() + at, cpu, kBlockBytes);
  f.block_ids[BlockId(gpu_address, ref)] = u32(f.blocks.size());
  f.blocks.push_back({});
}

void InterpNoteStream(plume::RenderBufferReference ref, const u8 *cpu, u32 size, bool floats) {
  Frame &f = Cur();
  Stream st;
  st.at = f.stream_bytes.Add(size);
  st.size = size;
  st.floats = floats;
  std::memcpy(f.stream_bytes.data.get() + st.at, cpu, size);
  f.stream_refs[{ref.ref, ref.offset}] = u32(f.streams.size());
  f.streams.push_back(st);
}

void InterpNoteDraw(VideoState &s, u32 device_guest, u32 count, u32 start, i32 base_vertex) {
  if (!g_list.recording)
    return;
  Frame &cur = Cur();
  Frame &prev = Prev();
  const GuestTexture *rt = s.render_target;
  // The skin textures are painted from their own previous state: not to be done twice.
  if (rt && rt->texture && s.pipelineState.colorWriteEnable) {
    // (the picture and its copies; the 3D scene is 1280x736, times the render scale)
    const auto screen = [](const GuestTexture *t) {
      return t->height >= 600 && u64(t->width) * 10 >= u64(t->height) * 15 && u64(t->width) * 10 <= u64(t->height) * 19;
    };
    g_list.NoteTarget(rt->texture, s.pipelineState.alphaBlendEnable, screen(rt));
    const GuestTexture *source = s.textures[0];
    if (source && source->texture && source->texture != rt->texture && source->width == rt->width &&
        source->height == rt->height && !screen(rt))
      g_list.NoteFeedback(source->texture);
  }
  const auto *dev = bd::mem::at<const D3DDevice>(device_guest);
  if (!dev || g_list.cur_block < 0)
    return;
  const auto hash_of = [](const GuestShader *sh) { return sh && sh->shaderCacheEntry ? sh->shaderCacheEntry->hash : 0; };
  const u64 parts[] = {hash_of(s.vertex_shader),
                       hash_of(s.pixel_shader),
                       (u64(count) << 32) | start,
                       (u64(u32(base_vertex)) << 32) | u32(dev->indexBuffer),
                       u64(reinterpret_cast<uintptr_t>(rt)),
                       u64(reinterpret_cast<uintptr_t>(s.textures[0]))};
  const u64 kind = XXH3_64bits(parts, sizeof(parts));

  Draw d;
  d.block = g_list.cur_block;
  d.layout = LayoutOf(parts[0]);
  if (d.layout < 0)
    return;
  const Layout &layout = kLayouts[d.layout];
  for (u32 n = 0; n < kDrawStreams; ++n) {
    d.streams[n] = -1;
    if (cur.streams.empty() || !s.vertex_views[n].buffer.ref)
      continue;
    const auto &ref = s.vertex_views[n].buffer;
    auto it = cur.stream_refs.upper_bound({ref.ref, ref.offset});
    if (it == cur.stream_refs.begin())
      continue;
    --it;
    if (it->first.first == ref.ref && ref.offset < it->first.second + cur.streams[it->second].size)
      d.streams[n] = i32(it->second);
  }
  ++g_stats.draws;

  const float *b = cur.BlockAt(u32(d.block));
  Block &block = cur.blocks[u32(d.block)];
  if (layout.camera) {
    d.view = ViewOf(cur, prev, b + kViewReg * 4);
    if (block.view < 0)
      block.view = d.view;
    if (d.view >= 0) {
      View &v = cur.views[u32(d.view)];
      ++v.draws;
      v.scene += u32(dev->viewport.Width) >= 1152 && u32(dev->viewport.Height) >= 640 &&
                 (bd::mem::load<u32>(device_guest + 0x2934) & 2u) &&
                 std::fabs(v.m[12]) + std::fabs(v.m[13]) + std::fabs(v.m[14]) > 1e-5f;  // (perspective)
    }
  }
  Group &group = cur.groups[kind];
  // Blended without writing depth: an effect (a crowd flash is at another seat each time), only paired when really near
  // - unless the same mesh was drawn just before at the same place, a faded superstar's second pass.
  if (s.pipelineState.alphaBlendEnable && !s.pipelineState.zWriteEnable) {
    d.effect = true;
    for (i32 q = group.first; q >= 0 && d.effect; q = cur.draws[u32(q)].next) {
      const Draw &other = cur.draws[u32(q)];
      d.effect = other.effect || std::memcmp(other.streams, d.streams, sizeof(d.streams)) != 0 ||
                 std::memcmp(cur.BlockAt(u32(other.block)) + kWorldReg * 4, b + kWorldReg * 4, layout.bones * 48u) != 0;
    }
    g_stats.effects += d.effect;
  }
  const i32 self = i32(cur.draws.size());
  cur.draws.push_back(d);
  if (group.last >= 0)
    cur.draws[u32(group.last)].next = self;
  else
    group.first = self;
  group.last = self;
  ++group.count;

  if (!prev.valid)
    return;
  const auto found = prev.groups.find(kind);
  if (found == prev.groups.end())
    return;
  // The nearest of the previous frame's draws of this kind not taken yet, seen by the same camera. (By order, a copy
  // that comes into view shifts all the others: each would slide to its neighbour's place.)
  const bool alone = found->second.count == 1 && group.count == 1 && !d.effect;
  i32 best = -1;
  float best_distance = 1e9f;
  bool other_camera = false;
  for (i32 q = found->second.first; q >= 0; q = prev.draws[u32(q)].next) {
    const Draw &old = prev.draws[u32(q)];
    if (old.claimed)
      continue;
    const float *a = prev.BlockAt(u32(old.block));
    float move = 0, turn = 0;
    // (an effect: all of its bones; a copy: its place)
    WorldChange(a, b, d.effect ? layout.bones : std::min<u32>(layout.bones, 1), move, turn);
    if (!alone && (move > kPairMove || turn > kPairTurn))
      continue;
    if (layout.camera &&
        (d.view < 0 || cur.views[u32(d.view)].partner < 0 || old.view != cur.views[u32(d.view)].partner)) {
      other_camera = true;
      continue;
    }
    // Superstars skinned on the CPU all have the same world matrix: the first vertex tells two copies apart.
    float apart = 0;
    if (!alone && d.streams[0] >= 0 && old.streams[0] >= 0) {
      const Stream &now = cur.streams[u32(d.streams[0])], &then = prev.streams[u32(old.streams[0])];
      if (now.floats && then.floats && now.size >= 12 && then.size >= 12) {
        float pa[3], pb[3];
        std::memcpy(pa, prev.stream_bytes.data.get() + then.at, 12);
        std::memcpy(pb, cur.stream_bytes.data.get() + now.at, 12);
        for (u32 j = 0; j < 3; ++j)
          apart = std::max(apart, std::fabs(pb[j] - pa[j]));
        if (apart > kMaxMove)
          continue;
      }
    }
    const float distance = move + 100.0f * turn + apart;
    if (distance < best_distance)
      best_distance = distance, best = q;
    if (distance == 0)
      break;
  }
  if (best < 0) {
    g_stats.other_camera += other_camera;
    return;
  }
  Draw &old_draw = prev.draws[u32(best)];
  old_draw.claimed = true;
  float move = 0, turn = 0;
  WorldChange(prev.BlockAt(u32(old_draw.block)), b, layout.bones, move, turn);
  if (move > kMaxMove) {  // put somewhere else, not moved: with the camera only
    ++g_stats.jumped;
    return;
  }
  ++g_stats.matched;
  if (block.prev < 0)
    block.prev = old_draw.block;
  if (block.prev == old_draw.block)
    block.layouts |= 1u << d.layout;
  const auto *decl = s.pipelineState.vertexDeclaration;
  for (u32 n = 0; n < kDrawStreams && decl; ++n) {
    if (d.streams[n] < 0 || old_draw.streams[n] < 0)
      continue;
    Stream &st = cur.streams[u32(d.streams[n])];
    const Stream &old = prev.streams[u32(old_draw.streams[n])];
    const u32 stride = u32(s.input_slots[n].stride);
    if (st.prev >= 0 || !st.floats || !old.floats || old.size != st.size || stride < 12 || stride > 256)
      continue;
    // Bound inside the buffer at something else than a whole vertex: the elements would be read shifted.
    const auto &ref = s.vertex_views[n].buffer;
    auto base = cur.stream_refs.upper_bound({ref.ref, ref.offset});
    --base;
    if ((ref.offset - base->first.second) % stride != 0)
      continue;
    st.stride = stride;
    st.elements = 0;
    for (const char *semantic : {"POSITION", "NORMAL"})  // the position first (the jump test reads it)
      for (u32 e = 0; e < decl->inputElementCount && st.elements < 4; ++e) {
        const auto &el = decl->inputElements[e];
        if (el.slotIndex == n && el.semanticName && std::strcmp(el.semanticName, semantic) == 0 &&
            (el.format == plume::RenderFormat::R32G32B32_FLOAT || el.format == plume::RenderFormat::R32G32B32A32_FLOAT) &&
            el.alignedByteOffset + 12 <= stride)
          st.offsets[st.elements++] = el.alignedByteOffset;
      }
    if (st.elements)
      st.prev = old_draw.streams[n];
  }
}

bool InterpPresent(VideoState &s, GuestTexture *rt, InterpPresentPass pass) {
  if (!g_list.recording || !s.command_list_open || !EnsureShow(s) || !EnsurePictures(s))
    return false;
  const Frame &cur = Cur(), &prev = Prev();
  Stats &st = g_stats;
  ++st.frames;
  st.streams += cur.streams.size();
  u32 between = g_between;
  const i32 main = cur.MainView();
  if (!prev.valid || main < 0 || prev.MainView() < 0) {
    ++st.first;
    between = 0;
  } else if (g_list.readback || g_split) {
    ++st.readback;
    between = 0;
  } else if (g_list.new_texture) {
    ++st.new_texture;
    between = 0;
  } else if (!g_list.Repeatable()) {
    ++st.accumulates;
    between = 0;
  } else if (const View &view = cur.views[u32(main)];
             view.partner < 0 || view.change > kCut || ViewChange(prev.views[u32(view.partner)].m, view.m) > 1.0f) {
    ++st.cuts;
    between = 0;
  } else {
    st.max_cut = std::max<double>(st.max_cut, view.change);
    SettleStreams();
    if (NothingMoved()) {
      ++st.still;
      between = 0;
    }
  }

  std::vector<Picture *> pictures = TakePictures(between + 1);
  if (pictures.empty())
    return false;
  if (pictures.size() < between + 1) {
    ++st.busy;
    between = 0;
    std::lock_guard lock(g_show->mutex);
    for (size_t i = 1; i < pictures.size(); ++i)
      pictures[i]->free = true;
    pictures.resize(1);
  }

  g_list.placeholder = pictures[0];
  pass(s, rt, pictures[0]->texture.get(), pictures[0]->framebuffer.get());

  plume::RenderCommandList *real = g_list.real;
  static Blended blended;
  for (u32 k = 0; k < between; ++k) {
    const auto start = Clock::now();
    BlendFrame(float(k + 1) / float(between + 1), blended);
    const auto mid = Clock::now();
    Swap swap;
    swap.block_address = &blended.block_address;
#if defined(REBLUE_D3D12)
    swap.block_ref = &blended.block_ref;
#endif
    swap.stream_ref = &blended.stream_ref;
    swap.picture = pictures[k];
    swap.between = true;
    g_list.Replay(real, swap);
    g_list.RestoreLayouts(real);
    st.blend_ms += MsBetween(start, mid);
    st.replay_ms += MsBetween(mid, Clock::now());
  }
  st.with += between != 0;
  st.held += g_list.KeptCount();
  g_list.SaveLeft();
  st.drawn += between;
  Swap last;
  last.picture = pictures[between];
  g_list.Replay(real, last);
  real->end();
  g_list.recording = false;
  g_list.Reset();
  s.command_list = real;
  s.command_list_open = false;
  const u32 slot = s.frame.load(std::memory_order_relaxed);
  const plume::RenderCommandList *lists[] = {real};
  s.queue->executeCommandLists(lists, 1, nullptr, 0, nullptr, 0, s.fences[slot].get());
  s.command_list_submitted[slot] = true;

  // Evenly over the game frame; a frame without in-between ones keeps its own place, the last.
  const auto now = Clock::now();
  const auto base = NextBase();
  const double step = kGameFrameMs / (g_between + 1);
  {
    std::lock_guard lock(g_show->mutex);
    for (u32 k = 0; k <= between; ++k)
      g_show->jobs.push_back({pictures[k], base + FromMs(step * (g_between - between + k)), now, k == 0});
  }
  g_show->wake.notify_all();
  return true;
}

void InterpFrameEnd(VideoState &s, bool shown_by_interp) {
  const bool was = InterpActive();
  g_split = false;
  if (!shown_by_interp)
    g_list.left.clear();
  if (was) {
    Report();
    Cur().valid = shown_by_interp && Cur().MainView() >= 0;
    g_cur ^= 1;
    Cur().Reset();
  }
  // (one read when the setting is off)
  const u32 between = REXCVAR_GET(wwe12_frame_interp) > 0 && MatchAt60() && HoldsSpeed() ? WantedBetween(s) : 0;
  if (between)
    g_between = between;
  else if (was)
    Prev().valid = false;
  g_active.store(between != 0, std::memory_order_relaxed);
}

}  // namespace bd::gpu

#endif  // WWE12_FRAME_INTERP
