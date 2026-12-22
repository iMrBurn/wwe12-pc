// WWE '12: in-between frames (2026-12-22, Rendu; EXPERIMENTAL, off by default: wwe12_frame_interp).
//
// The idea is KaikoClanworth1's (SvR 2011 port, native_frame_interp); written here from its description, no code
// taken. The game stays at its 60 frames a second (logic, animation, controls); between two of them the renderer
// draws 1, 2 or 3 more, half way (a third, a quarter...) between the previous frame and the new one, for screens
// over 120 Hz. The picture is shown up to one game frame later than without it.
//
// How:
// 1. In a match at 60, the frame's plume command list is replaced by a recorder (List): nothing goes to the driver
//    until Present. The vertex shader constants of each draw and the vertex buffers the CPU rewrites are kept too.
// 2. Each draw is paired with the same draw of the previous frame (shaders, index buffer, range, target, texture,
//    n-th of its kind).
// 3. Present replays the recording once per in-between frame with the constants (camera c56.., world and bone
//    matrices c76..) and the CPU-skinned vertices blended with the previous frame's, then once as it was. Unlike
//    SvR 2011, WWE '12 skins its superstars on the CPU (sub_821E6C20): blending constants alone would leave them
//    at 60. A draw with no pair moves with the camera only.
// 4. The pictures go to a thread that owns the swap chain meanwhile and shows them evenly spaced.
//
// A frame goes without in-between frames when the camera cuts, when it reads a target back into the game's memory,
// when a texture is new, or when it adds to a texture kept from frame to frame (the blood painted into the skin
// would be painted twice). A "[interp]" line every 10 s counts all that.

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
#include <unordered_set>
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
// The registers that hold positions, matrices and bones: camera of the decals / post passes, view-projection,
// light matrices and world matrices, mWVP, local world and camera. The others (colours, UV scrolls that wrap at 1,
// time) are taken from the new frame.
struct RegRange {
  u32 first, last;
};
constexpr RegRange kMoving[] = {{13, 24}, {56, 199}, {220, 223}, {228, 237}};
// Units of the game's world (a superstar is ~180 high): more than this in one frame is another object, or a jump.
constexpr float kMaxMove = 100.0f;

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
  i32 prev = -1;  // the same draw's block in the previous frame
};
struct Stream {
  size_t at = 0;
  u32 size = 0, stride = 0;
  bool floats = false;  // 32-bit words as the CPU reads them
  i32 prev = -1;
  u32 offsets[4] = {};  // float3 elements that move (position first)
  u32 elements = 0;
};
constexpr u32 kDrawStreams = 5;  // (the game uses streams 0-4)
struct Draw {
  i32 block = -1;
  i32 streams[kDrawStreams];
};
struct ViewCount {
  float m[16];
  u32 count;
};
struct Frame {
  Bytes block_bytes, stream_bytes;
  std::vector<Block> blocks;
  std::vector<Stream> streams;
  std::unordered_map<u64, u32> block_ids;
  std::map<std::pair<const plume::RenderBuffer *, u64>, u32> stream_refs;
  std::unordered_map<u64, Draw> draws;
  std::unordered_map<u64, u32> seen;
  std::vector<ViewCount> views;
  bool valid = false;
  bool accumulates = false;  // draws over a texture kept from the previous frame

  const float *BlockAt(u32 i) const { return reinterpret_cast<const float *>(block_bytes.data.get() + size_t(i) * kBlockBytes); }
  void Reset() {
    block_bytes.size = stream_bytes.size = 0;
    blocks.clear();
    streams.clear();
    block_ids.clear();
    stream_refs.clear();
    draws.clear();
    seen.clear();
    views.clear();
    valid = accumulates = false;
  }
  const float *MainView() const {
    const ViewCount *best = nullptr;
    for (const ViewCount &v : views)
      if (!best || v.count > best->count)
        best = &v;
    return best ? best->m : nullptr;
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
  std::unordered_set<const plume::RenderTexture *> settled;  // targets cleared or drawn opaque in this frame

  void Reset() {
    code_.size = 0;
    touched_.clear();
    settled.clear();
    cleared_.clear();
    fb_ = nullptr;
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
  void drawInstanced(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override { Put(Op::kDraw, DrawCmd{a, b, c, 0, d}); }
  void drawIndexedInstanced(uint32_t a, uint32_t b, uint32_t c, int32_t d, uint32_t e) override {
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
    fb_ = fb;
    Put(Op::kFramebuffer, fb);
  }
  bool TargetCleared() const { return fb_ && cleared_.count(fb_); }
  void setDepthBias(float a, float b, float c) override { Put(Op::kDepthBias, DepthBiasCmd{a, b, c}); }
  void clearColor(uint32_t index, plume::RenderColor color, const plume::RenderRect *r, uint32_t n) override {
    if (!n)
      cleared_.insert(fb_);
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
    CopyRegionCmd c{dst, src, x, y, z, box != nullptr, {}};
    if (box)
      c.box = *box;
    Put(Op::kCopyRegion, c);
  }
  void copyTexture(const plume::RenderTexture *dst, const plume::RenderTexture *src) override {
    Put(Op::kCopyTexture, TwoTextures{dst, src});
  }
  void resolveTexture(const plume::RenderTexture *dst, const plume::RenderTexture *src) override {
    Put(Op::kResolve, TwoTextures{dst, src});
  }
  void discardTexture(const plume::RenderTexture *t) override {
    settled.insert(t);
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
        const auto &c = As<DrawCmd>(body);
        out->drawInstanced(c.count, c.instances, c.start, c.start_instance);
        break;
      }
      case Op::kDrawIndexed: {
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
        out->setFramebuffer(placeholder && fb == placeholder->framebuffer.get() ? swap.picture->framebuffer.get() : fb);
        break;
      }
      case Op::kDepthBias: {
        const auto &c = As<DepthBiasCmd>(body);
        out->setDepthBias(c.bias, c.clamp, c.slope);
        break;
      }
      case Op::kClearColor: {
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
        out->copyTextureRegion(c.dst, c.src, c.x, c.y, c.z, c.has_box ? &c.box : nullptr);
        break;
      }
      case Op::kCopyTexture: {
        const auto &c = As<TwoTextures>(body);
        out->copyTexture(c.dst, c.src);
        break;
      }
      case Op::kResolve: {
        const auto &c = As<TwoTextures>(body);
        out->resolveTexture(c.dst, c.src);
        break;
      }
      case Op::kDiscard: out->discardTexture(As<const plume::RenderTexture *>(body)); break;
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

  Bytes code_;
  const plume::RenderFramebuffer *fb_ = nullptr;
  std::unordered_set<const plume::RenderFramebuffer *> cleared_;
  std::unordered_map<plume::RenderTexture *, plume::RenderTextureLayout> touched_;
};
List g_list;

// ---- statistics (render thread; the shown / dropped counts come from the presenting thread) ----
struct Stats {
  Clock::time_point start{};
  u32 frames = 0, with = 0, drawn = 0, first = 0, readback = 0, new_texture = 0, accumulates = 0, cuts = 0, busy = 0;
  u64 draws = 0, matched = 0, streams = 0, blended_streams = 0;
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

struct Blended {
  std::vector<u64> block_address;
  std::vector<plume::RenderBufferReference> block_ref, stream_ref;
};

bool SameMoving(const float *a, const float *b) {
  for (const RegRange &r : kMoving)
    if (std::memcmp(a + r.first * 4, b + r.first * 4, (r.last - r.first + 1) * 16) != 0)
      return false;
  return true;
}

void BlendFrame(float t, const float *view_a, const float *view_b, Blended &out) {
  const Frame &cur = Cur(), &prev = Prev();
  out.block_address.assign(cur.blocks.size(), 0);
  out.block_ref.assign(cur.blocks.size(), {});
  out.stream_ref.assign(cur.streams.size(), {});
  const bool view_moved = std::memcmp(view_a, view_b, 64) != 0;
  float view[16];
  BlendFloats(view, view_a, view_b, t, 16);
  alignas(16) float work[kBlockBytes / 4];
  for (u32 i = 0; i < cur.blocks.size(); ++i) {
    const float *b = cur.BlockAt(i);
    const i32 p = cur.blocks[i].prev;
    if (p >= 0) {
      const float *a = prev.BlockAt(u32(p));
      if (SameMoving(a, b))
        continue;
      std::memcpy(work, b, kBlockBytes);
      for (const RegRange &r : kMoving)
        BlendFloats(work + r.first * 4, a + r.first * 4, b + r.first * 4, t, (r.last - r.first + 1) * 4);
    } else {
      if (!view_moved || std::memcmp(b + kViewReg * 4, view_b, 64) != 0)
        continue;
      std::memcpy(work, b, kBlockBytes);
      std::memcpy(work + kViewReg * 4, view, 64);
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
    if (c.prev < 0 || !c.elements)
      continue;
    const Stream &q = prev.streams[u32(c.prev)];
    const u8 *a = prev.stream_bytes.data.get() + q.at;
    const u8 *b = cur.stream_bytes.data.get() + c.at;
    if (std::memcmp(a, b, c.size) == 0)
      continue;
    const ConstantAllocation mem = AllocateUploadBytes(c.size, 256);
    if (!mem.memory)
      return;
    u8 *dst = mem.memory;  // (write-combined: each vertex is made aside, then written once)
    alignas(16) u8 vertex[256];
    const u32 count = c.size / c.stride;
    for (u32 v = 0; v < count; ++v, a += c.stride, b += c.stride, dst += c.stride) {
      std::memcpy(vertex, b, c.stride);
      float pa[3], pb[3];
      std::memcpy(pa, a + c.offsets[0], 12);
      std::memcpy(pb, b + c.offsets[0], 12);
      const bool jump = !(std::fabs(pa[0] - pb[0]) < kMaxMove && std::fabs(pa[1] - pb[1]) < kMaxMove &&
                          std::fabs(pa[2] - pb[2]) < kMaxMove);
      if (!jump)
        for (u32 e = 0; e < c.elements; ++e) {
          std::memcpy(pa, a + c.offsets[e], 12);
          std::memcpy(pb, b + c.offsets[e], 12);
          for (u32 j = 0; j < 3; ++j)
            pb[j] = pa[j] + (pb[j] - pa[j]) * t;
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

bool MatchAt60() {
  return Wwe12MatchSeen() && !Wwe12SceneMode() && !Wwe12LoadingScreenUp() && bd::mem::load<u32>(0x8324CE28 + 8) == 60;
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
  if (fps >= 55.0)
    return true;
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
          "| without: {} first, {} read-back, {} new texture, {} painting over a kept texture, {} cuts, {} no picture "
          "free | draws paired {:.1f} % of {:.0f}, moving vertex buffers {:.0f} ({:.0f} blended) a frame | blend {:.2f} "
          "ms, replay {:.2f} ms a frame | largest camera move kept {:.2f} (cut: 1)",
          n / s, g_shown.exchange(0) / s, g_dropped.exchange(0), st.with, st.frames, st.drawn, st.first, st.readback,
          st.new_texture, st.accumulates, st.cuts, st.busy, st.draws ? 100.0 * st.matched / st.draws : 0.0, st.draws / n,
          st.streams / n, st.blended_streams / n, st.blend_ms / n, st.replay_ms / n, st.max_cut);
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
  const Frame &prev = Prev();
  const GuestTexture *rt = s.render_target;
  // Blending over what a target kept from the previous frame (the skin textures): not to be done twice.
  if (rt && rt->texture && s.pipelineState.colorWriteEnable) {
    if (!s.pipelineState.alphaBlendEnable)
      g_list.settled.insert(rt->texture);
    else if (u64(rt->width) * 9 != u64(rt->height) * 16 && !g_list.settled.count(rt->texture) && !g_list.TargetCleared())
      cur.accumulates = true;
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
  const u64 key = kind + 0x9E3779B97F4A7C15ull * (++cur.seen[kind]);

  Draw d;
  d.block = g_list.cur_block;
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
  cur.draws[key] = d;
  ++g_stats.draws;

  const float *b = cur.BlockAt(u32(d.block));
  // The match camera: the view-projection of the most scene draws (full-size, depth-tested, perspective).
  if (u32(dev->viewport.Width) >= 1152 && u32(dev->viewport.Height) >= 640 &&
      (bd::mem::load<u32>(device_guest + 0x2934) & 2u)) {
    const float *v = b + kViewReg * 4;
    if (std::fabs(v[12]) + std::fabs(v[13]) + std::fabs(v[14]) > 1e-5f) {
      auto it = std::find_if(cur.views.begin(), cur.views.end(),
                             [&](const ViewCount &c) { return std::memcmp(c.m, v, sizeof(c.m)) == 0; });
      if (it != cur.views.end()) {
        ++it->count;
      } else if (cur.views.size() < 32) {
        ViewCount c;
        std::memcpy(c.m, v, sizeof(c.m));
        c.count = 1;
        cur.views.push_back(c);
      }
    }
  }

  if (!prev.valid)
    return;
  const auto it = prev.draws.find(key);
  if (it == prev.draws.end())
    return;
  const float *a = prev.BlockAt(u32(it->second.block));
  for (u32 row = 0; row < 3; ++row)
    if (!(std::fabs(a[(kWorldReg + row) * 4 + 3] - b[(kWorldReg + row) * 4 + 3]) < kMaxMove))
      return;  // another object of the same kind, or a jump: with the camera only
  ++g_stats.matched;
  Block &block = cur.blocks[u32(d.block)];
  if (block.prev < 0)
    block.prev = it->second.block;
  const auto *decl = s.pipelineState.vertexDeclaration;
  for (u32 n = 0; n < kDrawStreams && decl; ++n) {
    if (d.streams[n] < 0 || it->second.streams[n] < 0)
      continue;
    Stream &st = cur.streams[u32(d.streams[n])];
    const Stream &old = prev.streams[u32(it->second.streams[n])];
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
      st.prev = it->second.streams[n];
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
  const float *view_a = prev.valid ? prev.MainView() : nullptr;
  const float *view_b = cur.MainView();
  if (!prev.valid || !view_a || !view_b) {
    ++st.first;
    between = 0;
  } else if (g_list.readback || g_split) {
    ++st.readback;
    between = 0;
  } else if (g_list.new_texture) {
    ++st.new_texture;
    between = 0;
  } else if (cur.accumulates) {
    ++st.accumulates;
    between = 0;
  } else if (const float change = ViewChange(view_a, view_b); change > 1.0f) {
    ++st.cuts;
    between = 0;
  } else {
    st.max_cut = std::max<double>(st.max_cut, change);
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
    BlendFrame(float(k + 1) / float(between + 1), view_a, view_b, blended);
    const auto mid = Clock::now();
    Swap swap;
    swap.block_address = &blended.block_address;
#if defined(REBLUE_D3D12)
    swap.block_ref = &blended.block_ref;
#endif
    swap.stream_ref = &blended.stream_ref;
    swap.picture = pictures[k];
    g_list.Replay(real, swap);
    g_list.RestoreLayouts(real);
    st.blend_ms += MsBetween(start, mid);
    st.replay_ms += MsBetween(mid, Clock::now());
  }
  st.with += between != 0;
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
  if (was) {
    Report();
    Cur().valid = shown_by_interp && Cur().MainView() != nullptr;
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
