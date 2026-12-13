// WWE '12 PC: the game's heap block out of the 512 MB (wwe12_mem_unbound, ON by default on PC).
//
// After Jarrodfeng's WWE 2K14 recomp (github.com/Jarrodfeng/wwe2k14-recomp, BSD-3-Clause, v0.5.0 "the 512 MB memory limit is
// gone": src/mem_unbound.h, src/mem_unbound_core.h, src/gpu_window_overflow.h / _core.h / .hooks.cpp). Its method, carried
// over to WWE '12's own functions (same Yuke's engine; docs/etude_limite_memoire_512mo_2_0.md sections 8 bis and 9):
//
//   Copyright (c) 2026, Jarrod (github.com/Jarrodfeng). Redistribution and use in source and binary forms, with or without modification, are permitted
//   provided that the conditions of the BSD 3-Clause License are met (see THIRD_PARTY.md for the full notice).
//
// - sub_821ABC28 (r3 = the memory config, r4 = out {+0 the heap block's address, +4 its size}; called once by sub_8269F140) puts
//   the GPU span [0x1FC00000 - [cfg + 20], 0x1FC00000) and asks the heap block of [cfg + 24] bytes right under it (0x10A20000
//   = 266 MB and 0x0B800000 = 184 MB: WWE 2K14's 260 / 189 MB). The block holds the game's heaps 0-54 (CPU data only: every GPU
//   resource is allocated with the physical bit, attrs bit 31, which sub_821AC5E8 -> sub_821AE240 sends to the GPU windows).
//   Here: the block asked is 64 KB (a stub the game reserves and never uses), the span takes the block's room (266 -> ~450 MB,
//   no page below the block's old bottom touched), and the real block comes from the SDK's 64 KB-page virtual heap
//   (0x40000000+), written into the out block before sub_8269F140 cuts the heaps from it. It may be larger than the game's
//   (wwe12_mem_unbound_extra_mb): the heap made last, 54 (menus, the Universe, transitions), takes the rest.
// - sub_821AC190 (r3 size, r4 attrs -> r3 block or 0) serves a GPU allocation from its window ([0x83111858 + 60 id] +4 / +8; the
//   id: the per-allocator word at 0x8310F060 + 40 x attrs byte 1, or the thread's current heap, sub_827D1F18). A full window
//   gave 0 (a big superstar's model: "BaseHeap::Alloc failed to find contiguous range"). Here: that request is asked once more
//   over the overflow room (the old block's room under the windows, which stay cut as without the option), with the original's alignment (sub_821AB5B8),
//   protect word (0x8302B0F8 + attrs bits 28-29 x 4), address check (29-bit address >= the range's start) and zeroing (attrs
//   bit 30: sub_821AE4C8, or sub_82A76590 when attrs bits 28-29 are 1). Everything later goes by the block's address (free,
//   size), as in WWE 2K14.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

// (ON by default on PC since 2026-12-13: user tests on Vulkan, D3D12 and D3D11, a Universe save and reload, 46 added
// superstars, the model and hair heaps at +8 MB each and the forced window overflow all normal. Android / Apple: OFF until
// their own test.)
#if defined(__ANDROID__) || defined(__APPLE__)
#define WWE12_MEM_UNBOUND_DEFAULT false
#else
#define WWE12_MEM_UNBOUND_DEFAULT true
#endif
REXCVAR_DEFINE_BOOL(wwe12_mem_unbound, WWE12_MEM_UNBOUND_DEFAULT, "WWE12",
                    "The game's heaps (184 MB) in virtual memory, out of the 512 MB: the GPU's room grows from 266 to ~450 MB "
                    "and a full GPU window takes room from the old heap block's room (after Jarrodfeng's WWE 2K14 recomp).");
REXCVAR_DEFINE_INT32(wwe12_mem_unbound_extra_mb, 64, "WWE12",
                     "With wwe12_mem_unbound: MB added to the game's heap block (heap 54, the last one, takes them).");

REXCVAR_DEFINE_INT32(wwe12_mem_unbound_test_window_kb, 0, "WWE12",
                     "Test (with wwe12_mem_unbound): GPU allocations of this many KB or more skip their window and are "
                     "served by the window overflow, as a model too big for its window would be (0: off).");

REX_EXTERN(__imp__sub_821ABC28);
REX_EXTERN(__imp__sub_821AC190);
REX_EXTERN(__imp__sub_821AB5B8);  // the alignment of an allocation's attributes
REX_EXTERN(__imp__sub_821AE1B0);  // MmAllocatePhysicalMemoryEx (size, min, max, align, protect)
REX_EXTERN(__imp__sub_821AE228);  // its free
REX_EXTERN(__imp__sub_821AE220);  // MmQueryAllocationSize
REX_EXTERN(__imp__sub_821AE4C8);  // vector memset (dest, 0, bytes)
REX_EXTERN(__imp__sub_82A76590);  // memset (dest, 0, bytes)
REX_EXTERN(__imp__sub_827D1F18);  // the current thread's heap id

namespace {
constexpr u32 kGameSpan = 0x10A20000u, kGameBlock = 0x0B800000u, kSpanTop = 0x1FC00000u, kStub = 0x10000u;
constexpr u32 kPoolStart = 0x8310F038u, kPoolSize = 0x8310F040u;  // written by sub_821ABC28 (+0 base, +4 end, +8 size)
constexpr u32 kIdWindow = 0x8310F060u, kIdStride = 40u, kWindows = 0x83111858u, kWindowSize = 60u;
constexpr u32 kProtectWords = 0x8302B0F8u;

bool g_unbound = false;  // the block was put in virtual memory at boot (the window overflow follows it)
// The overflow's own range: the old heap block's room, under the GPU span the game cuts its windows from. (2026-12-13:
// first version served the overflow from the whole enlarged span, so its blocks landed inside other windows' ranges,
// and the forced test deformed the added superstars. Now the windows are cut from the game's own 266 MB, as without
// the option, and no window covers this range.)
u32 g_over_lo = 0, g_over_hi = 0;
std::atomic<uint32_t> g_overflows{0};
std::atomic<uint64_t> g_overflow_bytes{0};
std::atomic<uint64_t> g_seen{0};

// (the measure asked 2026-12-13: how much physical memory - the GPU's - a match really takes. At most every 10 s, on a GPU
// allocation: the 4 KB-page physical heap's free pages and the lowest seen.)
void LogPhysicalUse() {
  static std::atomic<int64_t> last{0};
  static std::atomic<uint32_t> lowest{0xFFFFFFFFu};
  const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  int64_t was = last.load();
  if (now - was < 10 || !last.compare_exchange_strong(was, now))
    return;
  auto *h = REX_KERNEL_MEMORY()->LookupHeapByType(true, 4096);
  if (!h)
    return;
  const uint32_t free_pages = h->GetUnreservedPageCount(), total = h->GetTotalPageCount();
  uint32_t low = lowest.load();
  while (free_pages < low && !lowest.compare_exchange_weak(low, free_pages)) {
  }
  REXLOG_INFO("[memunbound] physical memory free: {} MB of {} MB (lowest {} MB); GPU windows overflowed {} times ({} KB)",
              uint64_t(free_pages) * 4096 >> 20, uint64_t(total) * 4096 >> 20, uint64_t(std::min(low, free_pages)) * 4096 >> 20,
              g_overflows.load(), g_overflow_bytes.load() >> 10);
}

// The window whose range holds a block (sub_821AC0D0's walk: [0x8310F038 + 12] windows, 29-bit address in [+4, +8)),
// or -1. (2026-12-13: models deformed with the forced overflow; where the overflow blocks land is the first question.)
int WindowOf(u32 block) {
  const u32 a = block & 0x1FFFFFFFu, count = bd::mem::load<u32>(kPoolStart + 12);
  for (u32 i = 0; i < count && i < 64; ++i) {
    const u32 rec = kWindows + i * kWindowSize;
    if (bd::mem::load<u32>(rec + 4) <= a && a < bd::mem::load<u32>(rec + 8))
      return int(i);
  }
  return -1;
}
std::atomic<uint64_t> g_landed_seen[64];

PPCContext Call(PPCContext &ctx) {
  PPCContext c = ctx;
  c.r1.u64 = (ctx.r1.u32 - 1024) & ~15u;
  return c;
}
}  // namespace

extern "C" REX_FUNC(sub_821ABC28) {
  const u32 cfg = ctx.r3.u32, out = ctx.r4.u32;
  if (!REXCVAR_GET(wwe12_mem_unbound) || !cfg || !out) {
    __imp__sub_821ABC28(ctx, base);
    return;
  }
  const u32 span = bd::mem::load<u32>(cfg + 20), block = bd::mem::load<u32>(cfg + 24);
  if (span != kGameSpan || block != kGameBlock) {
    REXLOG_WARN("[memunbound] the console layout kept: config words {:08X} / {:08X} are not the game's", span, block);
    __imp__sub_821ABC28(ctx, base);
    return;
  }
  int64_t extra_mb = REXCVAR_GET(wwe12_mem_unbound_extra_mb);
  if (extra_mb < 0)
    extra_mb = 0;
  if (extra_mb > 512)
    extra_mb = 512;
  // (sized on the heaps as they will be cut: wwe12_heap_grow - Jay's settings, a player's toml - has already grown the
  // size table 0x83073260 {heap, KB} x 45 (wwe12_heap_probe.cpp, BeforeHeaps, before this call); heap 54 takes what is
  // left, the game's ~31 MB at least. 2026-12-13: +136 MB of grown heaps in a 248 MB block ran the last heaps below the
  // block - a write at 0x3E7E2A08 at start-up.)
  uint64_t heaps_kb = 0;
  for (u32 i = 0; i < 45; ++i)
    heaps_kb += bd::mem::load<u32>(0x83073260u + i * 8 + 4);
  constexpr uint64_t kRestKb = 32u * 1024u;  // (heap 54's room in the game: 31 MB)
  const uint64_t need = (heaps_kb + kRestKb) * 1024u;
  const uint64_t want = std::max<uint64_t>(block, need) + uint64_t(extra_mb) * 0x100000u;
  if (want > 0x30000000u) {
    REXLOG_WARN("[memunbound] the console layout kept: the grown heaps want {} MB", want >> 20);
    __imp__sub_821ABC28(ctx, base);
    return;
  }
  const u32 bytes = u32((want + 0xFFFFu) & ~uint64_t(0xFFFF));
  REXLOG_INFO("[memunbound] heaps 0-53 {} MB as cut (game ~153 MB), heap 54 gets the rest of {} MB", heaps_kb >> 10,
              bytes >> 20);
  rex::memory::BaseHeap *heap = REX_KERNEL_MEMORY()->LookupHeapByType(false, 0x10000);
  u32 virt = 0;
  if (!heap ||
      !heap->Alloc(bytes, 0x10000, rex::memory::kMemoryAllocationReserve | rex::memory::kMemoryAllocationCommit,
                   rex::memory::kMemoryProtectRead | rex::memory::kMemoryProtectWrite, false, &virt) ||
      !virt) {
    REXLOG_WARN("[memunbound] the console layout kept: no {} MB of guest virtual memory for the heap block", bytes >> 20);
    __imp__sub_821ABC28(ctx, base);
    return;
  }
  // (the span takes the block's room minus the stub: its new base is the old block's bottom + 64 KB, the stub just under it)
  const u32 new_span = span + block - kStub;
  bd::mem::store<u32>(cfg + 24, kStub);
  bd::mem::store<u32>(cfg + 20, new_span);
  __imp__sub_821ABC28(ctx, base);
  const u32 stub = bd::mem::load<u32>(out), stub_bytes = bd::mem::load<u32>(out + 4);
  bd::mem::store<u32>(out, virt);
  bd::mem::store<u32>(out + 4, bytes);
  // (the pool words as the game would have them - start, end, size: sub_821ABC28 +0x1A0 - so the windows are cut from the
  // game's 266 MB at the top; the room under it is the overflow's)
  const u32 game_lo = kSpanTop - span, pool_lo = bd::mem::load<u32>(kPoolStart);
  if (pool_lo < game_lo) {
    bd::mem::store<u32>(kPoolStart, game_lo);
    bd::mem::store<u32>(kPoolStart + 4, game_lo + span);
    bd::mem::store<u32>(kPoolSize, span);
    g_over_lo = pool_lo;
    g_over_hi = game_lo;
  }
  bd::mem::store<u32>(cfg + 24, block);  // (the config as the game had it, for anyone reading it later)
  bd::mem::store<u32>(cfg + 20, span);
  g_unbound = true;
  REXLOG_INFO("[memunbound] heap block {} MB at guest virtual {:08X} (game {} MB + {} MB; the physical stub {:08X}+{}K unused); "
              "GPU windows {:08X} + {} MB (as the game); overflow room {:08X}-{:08X} ({} MB)",
              bytes >> 20, virt, block >> 20, extra_mb, stub, stub_bytes >> 10, bd::mem::load<u32>(kPoolStart),
              bd::mem::load<u32>(kPoolSize) >> 20, g_over_lo, g_over_hi, (g_over_hi - g_over_lo) >> 20);
}

extern "C" REX_FUNC(sub_821AC190) {
  const u32 size = ctx.r3.u32, attrs = ctx.r4.u32;
  const int64_t test_kb = REXCVAR_GET(wwe12_mem_unbound_test_window_kb);
  if (g_unbound && test_kb > 0 && size >= uint64_t(test_kb) * 1024)
    ctx.r3.u64 = 0;  // (the test: as if the window were full)
  else
    __imp__sub_821AC190(ctx, base);
  if (g_unbound)
    LogPhysicalUse();
  if (ctx.r3.u32 || !g_unbound || !size)
    return;  // the window held it (or the console layout)
  const u32 lo = g_over_lo, hi = g_over_hi;
  if (lo >= hi || hi > 0x20000000u)
    return;
  PPCContext c = Call(ctx);
  c.r3.u64 = attrs;
  __imp__sub_821AB5B8(c, base);
  const u32 align = c.r3.u32;
  c = Call(ctx);
  c.r3.u64 = size;
  c.r4.u64 = lo;
  c.r5.u64 = hi;
  c.r6.u64 = align;
  c.r7.u64 = bd::mem::load<u32>(kProtectWords + ((attrs >> 26) & 12u));
  __imp__sub_821AE1B0(c, base);
  u32 block = c.r3.u32;
  if (block && (block & 0x1FFFFFFFu) < lo) {  // (the original's check)
    c = Call(ctx);
    c.r3.u64 = block;
    __imp__sub_821AE228(c, base);
    block = 0;
  }
  if (!block) {
    REXLOG_WARN("[memunbound] GPU allocation of {} KB (attrs {:08X}) refused by its window and by the overflow room", size >> 10, attrs);
    return;
  }
  if (attrs & 0x40000000u) {  // (the original's zeroing)
    c = Call(ctx);
    c.r3.u64 = block;
    __imp__sub_821AE220(c, base);
    const u32 bytes = c.r3.u32;
    c = Call(ctx);
    c.r3.u64 = block;
    c.r4.u64 = 0;
    c.r5.u64 = bytes;
    if (((attrs >> 28) & 3u) == 1u)
      __imp__sub_82A76590(c, base);
    else
      __imp__sub_821AE4C8(c, base);
  }
  const u32 n = g_overflows.fetch_add(1) + 1;
  const uint64_t total = g_overflow_bytes.fetch_add(size) + size;
  const u32 id = (attrs >> 16) & 0xFFu;
  u32 window = bd::mem::load<u32>(kIdWindow + kIdStride * id);
  if (window == 0xFFFFFFFFu) {
    c = Call(ctx);
    __imp__sub_827D1F18(c, base);
    window = c.r3.u32;
  }
  const int landed = WindowOf(block);
  {
    const uint64_t lbit = uint64_t(1) << (landed < 0 ? 63 : (landed < 63 ? landed : 62));
    if (!(g_landed_seen[window < 63u ? window : 63u].fetch_or(lbit) & lbit)) {
      const u32 rec = kWindows + u32(landed < 0 ? 0 : landed) * kWindowSize;
      REXLOG_INFO("[memunbound] overflow of window {} landed in window {} ({:08X}-{:08X}): {} KB at {:08X}, attrs {:08X}", window,
                  landed, landed < 0 ? 0u : bd::mem::load<u32>(rec + 4), landed < 0 ? 0u : bd::mem::load<u32>(rec + 8),
                  size >> 10, block, attrs);
    }
  }
  const uint64_t bit = uint64_t(1) << (window < 63u ? window : 63u);
  if (!(g_seen.fetch_or(bit) & bit))
    REXLOG_INFO("[memunbound] GPU window {} (allocator {}) full: {} KB served from the overflow room {:08X}-{:08X} at {:08X} (its first "
                "overflow; {} overflows, {} KB so far)",
                window, id, size >> 10, lo, hi, block, n, total >> 10);
  ctx.r3.u64 = block;
}
