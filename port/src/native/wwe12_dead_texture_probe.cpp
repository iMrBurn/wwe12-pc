// WWE '12: dev probe (wwe12_dead_texture_probe, off): a texture deleted while the frame being drawn still uses it.
//
// The crash of 2026-12-22 (test_looks_3b.log, second match of a Create a Story show, the end of the entrances' load;
// dump wwe12.exe.15908): the render thread (sub_82826A38 > sub_82826968) runs draw command 36 (sub_82826080: "set this
// texture on this sampler", queued by sub_828223B8), calls the texture's method +24 and falls on the "pure virtual
// call" stop (sub_82A779E8, KeBugCheck): the texture's table is its base class' (0x82058250), so it was deleted after
// being queued. The game deletes a list of textures at once (sub_8281B328), nothing waits for the draw queue. The dump
// has no guest memory: which texture, and who deleted it, are not known yet. This probe says it:
//  - each texture deleted (sub_8282DEA0, sub_82A54CA8: the two deleting destructors): its name, who, when;
//  - each texture queued (sub_828223B8): who, when;
//  - a command 36 whose texture is dead: all of that in the log ("[dead texture]"), and the command is left out
//    instead of stopping the game. With the probe off nothing changes.

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>

#include <fmt/format.h>
#include <rex/cvar.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REXCVAR_DEFINE_BOOL(wwe12_dead_texture_probe, false, "WWE12",
                    "Test: name a texture deleted while a queued draw still uses it (and leave that draw out).");

REX_EXTERN(__imp__sub_8282DEA0);  // texture: deleting destructor (texture, flags)
REX_EXTERN(__imp__sub_82A54CA8);  // the other texture class' one
REX_EXTERN(__imp__sub_828223B8);  // queue: set a texture (out, {id, texture}, sampler)
REX_EXTERN(__imp__sub_82826080);  // render thread: runs one queued command (queue, command)

namespace {

constexpr uint32_t kPureCall = 0x82A779E8;
constexpr uint32_t kSetTexture = 36;

struct Seen {
  int64_t ms = 0;
  std::string name, by;
};
std::mutex g_mu;
std::unordered_map<uint32_t, Seen> g_deleted, g_queued;  // by the texture's address
int g_logged = 0;

int64_t NowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// The callers up the guest stack (checked reads, as in wwe12_universe.cpp).
std::string Chain(const PPCContext &ctx, int depth) {
  std::string out = fmt::format("{:08X}", uint32_t(ctx.lr));
  uint32_t frame = ctx.r1.u32;
  for (int i = 1; i < depth && frame; ++i) {
    const uint32_t back = bd::mem::try_load<uint32_t>(frame);
    if (!back || back <= frame || back - frame > 0x10000)
      break;
    const uint32_t lr = bd::mem::try_load<uint32_t>(back - 8);
    if (!lr)
      break;
    out += fmt::format(" <- {:08X}", lr);
    frame = back;
  }
  return out;
}

// A texture's name: 16 characters at +16 (sub_8281B0C8); the destructors leave them.
std::string Name(uint32_t texture) {
  std::string out;
  for (uint32_t i = 0; i < 16; ++i) {
    const uint32_t word = bd::mem::try_load<uint32_t>(texture + 16 + (i & ~3u));
    const char c = char(word >> (24 - 8 * (i & 3)));
    if (!c)
      break;
    out += c >= 32 && c < 127 ? c : '.';
  }
  return out;
}

void Deleted(const PPCContext &ctx) {
  Seen seen{NowMs(), Name(ctx.r3.u32), Chain(ctx, 9)};
  std::lock_guard lock(g_mu);
  g_deleted[ctx.r3.u32] = std::move(seen);
}

std::string Line(const std::unordered_map<uint32_t, Seen> &map, uint32_t texture, int64_t now) {
  const auto it = map.find(texture);
  return it == map.end() ? std::string("never seen")
                         : fmt::format("'{}' {} ms ago by {}", it->second.name, now - it->second.ms, it->second.by);
}

}  // namespace

extern "C" REX_FUNC(sub_8282DEA0) {
  if (REXCVAR_GET(wwe12_dead_texture_probe))
    Deleted(ctx);
  __imp__sub_8282DEA0(ctx, base);
}

extern "C" REX_FUNC(sub_82A54CA8) {
  if (REXCVAR_GET(wwe12_dead_texture_probe))
    Deleted(ctx);
  __imp__sub_82A54CA8(ctx, base);
}

extern "C" REX_FUNC(sub_828223B8) {
  if (REXCVAR_GET(wwe12_dead_texture_probe)) {
    const uint32_t texture = bd::mem::try_load<uint32_t>(ctx.r4.u32 + 4);
    Seen seen{NowMs(), Name(texture), Chain(ctx, 4)};
    std::lock_guard lock(g_mu);
    g_queued[texture] = std::move(seen);
  }
  __imp__sub_828223B8(ctx, base);
}

extern "C" REX_FUNC(sub_82826080) {
  if (REXCVAR_GET(wwe12_dead_texture_probe)) {
    const uint32_t command = ctx.r4.u32;
    if (bd::mem::try_load<uint32_t>(command) == kSetTexture) {
      const uint32_t texture = bd::mem::try_load<uint32_t>(command + 20);
      const uint32_t table = bd::mem::try_load<uint32_t>(texture);
      if (bd::mem::try_load<uint32_t>(table + 24) == kPureCall) {
        std::lock_guard lock(g_mu);
        if (g_logged++ < 40) {
          const int64_t now = NowMs();
          BD_WARN("[dead texture] {:08X} '{}' sampler {}: command left out | deleted {} | last queued {}", texture,
                  Name(texture), bd::mem::try_load<uint32_t>(command + 24), Line(g_deleted, texture, now),
                  Line(g_queued, texture, now));
        }
        return;
      }
    }
  }
  __imp__sub_82826080(ctx, base);
}
