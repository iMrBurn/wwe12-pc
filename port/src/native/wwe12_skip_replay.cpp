// WWE '12: option to skip the instant replay after matches (2.0, docs/etude_replay_option_2_0.md).
//
// The game has its own switch: MATCH CREATOR > ENVIRONMENT > POST MATCH REPLAY. The Match Creator keeps
// one 28-byte record per match type (119 types) in the settings block, sub_82684BE8() (= 0x831CEEA8)
// + 0x57786 + type * 28: byte 0 ring type, 1 ENTRANCE, 2 POST MATCH REPLAY, 3 MOMENTUM BAR CHARGE
// SPEED (read so by the ENVIRONMENT panel, sub_82593F88). The match set-ups copy the first 25 bytes
// of the type's record into the match's own rules with sub_82A3DEF0(dst, src) (sub_825493B0,
// sub_828A99D0, sub_826EAAF8, ...).
//
// With wwe12_skip_replay = true, each such copy out of the per-type table gets byte 2 = 0 (OFF) in the
// copy. The settings block itself (the player's save) is never changed, so the Match Creator still
// shows the player's own choice and turning the option off brings the replay back.
//
// (First try, 2026-11-28: a hook on the end-of-match automaton sub_823F4910 never ran before the
// replay: that automaton comes after the victory scene. Removed.)
//
// 2026-12-15 (issue #104: the replay freezes the game on Mac / CrossOver, and "Universe turns it back
// on"): the copy above only catches the rules taken from the Match Creator's table; the Universe, Road
// to WrestleMania, the stories and others build theirs elsewhere (sub_82A3DC90 / sub_82A3E050 /
// sub_82A3E8A0 / sub_82A3EB40...). Every mode ends in the current match's record, sub_8267CF38() =
// 0x8317C850, whose byte 2 is that same switch: the match-end script's conditions read it there
// (sub_829BD748: condition 306 = byte 2 != 0, 307 = sub_8296D848 = byte 2 != 0 and record + 336 == 2,
// sub_8296D8A0 the same with more), as do sub_82261058, sub_8224A4A0 and sub_825339B8 - the only readers
// of that byte through the getter (read 2026-12-15). So the getter's hook below sets that byte to 0
// whenever the option is on: every reader sees OFF, in every mode, as the exhibition did with the copy
// (validated 2026-11-28, MATCH HIGHLIGHTS kept). The save is still never changed.
//
// Wine / CrossOver (Mac, Linux): ntdll.dll exports wine_get_version there only. The replay freezes the
// game there (#104), so the option is on by default under Wine; --wwe12_wine_replay=true keeps the
// replay there (the shipped wwe12.toml writes wwe12_skip_replay = false, so the player's own choice
// can't be told from the default: a separate switch, not in the toml).

#include <atomic>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_skip_replay, false, "WWE12",
                    "Skip the instant replay after matches (as MATCH CREATOR's POST MATCH REPLAY = OFF, "
                    "for every match type; the save is not changed).");

REXCVAR_DEFINE_BOOL(wwe12_wine_replay, false, "WWE12",
                    "Under Wine / CrossOver (Mac, Linux), keep the instant replay after matches (it freezes "
                    "the game there, issue #104, so it is skipped by default).");

namespace {
constexpr u32 kSettings = 0x831CEEA8u;             // sub_82684BE8()
constexpr u32 kTypeTable = kSettings + 0x57786u;    // 119 records of 28 bytes
constexpr u32 kTypeRecord = 28, kTypeCount = 119;
constexpr u32 kSettingsEnd = kSettings + 0x70000u;  // the block, to never write into the save
constexpr u32 kReplayByte = 2;
}  // namespace

bool Wwe12SkipReplay();
REX_EXTERN(__imp__sub_82A3DEF0);
extern "C" REX_FUNC(sub_82A3DEF0) {
  const u32 dst = ctx.r3.u32, src = ctx.r4.u32;
  __imp__sub_82A3DEF0(ctx, base);
  if (!Wwe12SkipReplay())
    return;
  if (src < kTypeTable || src >= kTypeTable + kTypeCount * kTypeRecord ||
      (src - kTypeTable) % kTypeRecord != 0)
    return;  // not a copy of a match type's record
  if (dst >= kSettings && dst < kSettingsEnd)
    return;  // into the settings block itself: leave the player's save alone
  const u8 before = bd::mem::load<u8>(dst + kReplayByte);
  bd::mem::store<u8>(dst + kReplayByte, 0);
  static std::atomic<int> s_logged{0};
  if (s_logged.fetch_add(1) < 32)
    BD_INFO("[replay] skip (wwe12_skip_replay): match type {} rules copied to 0x{:08X}, "
            "POST MATCH REPLAY {} -> 0",
            (src - kTypeTable) / kTypeRecord, dst, before);
}

// ---- every mode: the current match's record (2026-12-15) ----
namespace {
bool UnderWine() {
#ifdef _WIN32
  static const bool wine = [] {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const bool w = ntdll && GetProcAddress(ntdll, "wine_get_version") != nullptr;
    if (w)
      BD_INFO("[replay] Wine / CrossOver detected: the instant replay after matches is skipped "
              "(--wwe12_wine_replay=true keeps it)");
    return w;
  }();
  return wine;
#else
  return false;
#endif
}
}  // namespace

bool Wwe12SkipReplay() {
  return REXCVAR_GET(wwe12_skip_replay) || (UnderWine() && !REXCVAR_GET(wwe12_wine_replay));
}

#if defined(WWE12_DEV_PROBES) || 0  // (0: set to 1 with WWE12_KIND_PROBE_LOCAL in wwe12_kind_probe.cpp)
void Wwe12KindProbeRecord(u32 record);  // wwe12_kind_probe.cpp (DEV builds)
#define WWE12_KIND_PROBE_HOOKED 1
#endif

// 2026-12-15, user's test (Universe, Batista vs Sheamus): with the byte at 0 the victory scene lost the loser (only
// the scene's own extra, Mark Henry, was left). The byte is also read DURING the match, at its end, by the two
// functions below: sub_82261058 (from sub_822291C8: byte 2 != 0 or sub_8267CF78(), and sub_82260610(actor)) and
// sub_8224A4A0 (from sub_8224A528). When they say yes, the game sets the actors' end state (0x8317B7A4 = 2,
// 0x8317B7F8 = actor + 1764...), which sub_8233C320 then plays on the loser (stays down: motions 199...), and which the
// victory scene uses. So those two see the switch as ON (1) while the option is on; every other reader (the match-end
// conditions sub_829BD748 306 / 307, sub_825339B8) still sees OFF. Read 2026-12-15; which reader starts the
// replay's playback is not proven yet - the test says it.
namespace {
thread_local bool t_keep = false;  // inside one of the two end-of-match functions: the switch reads ON
constexpr u32 kMatchRecord = 0x8317C850u;  // sub_8267CF38()
template <void (*Orig)(PPCContext &, u8 *)>
void KeepOn(PPCContext &ctx, u8 *base) {
  if (!Wwe12SkipReplay()) {
    Orig(ctx, base);
    return;
  }
  t_keep = true;
  bd::mem::store<u8>(kMatchRecord + kReplayByte, 1);
  Orig(ctx, base);
  bd::mem::store<u8>(kMatchRecord + kReplayByte, 0);
  t_keep = false;
  static std::atomic<int> s_logged{0};
  if (ctx.r3.u32 && s_logged.fetch_add(1) < 32)
    BD_INFO("[replay] skip: end of match, the actors' end state kept (switch read as ON there, answer {})",
            ctx.r3.u32);
}
}  // namespace
REX_EXTERN(__imp__sub_82261058);
extern "C" REX_FUNC(sub_82261058) { KeepOn<__imp__sub_82261058>(ctx, base); }
REX_EXTERN(__imp__sub_8224A4A0);
extern "C" REX_FUNC(sub_8224A4A0) { KeepOn<__imp__sub_8224A4A0>(ctx, base); }

REX_EXTERN(__imp__sub_8267CF38);
extern "C" REX_FUNC(sub_8267CF38) {
  __imp__sub_8267CF38(ctx, base);
  const u32 record = ctx.r3.u32;
#ifdef WWE12_KIND_PROBE_HOOKED
  Wwe12KindProbeRecord(record);
#endif
  if (!record || t_keep || !Wwe12SkipReplay())
    return;
  const u8 before = bd::mem::load<u8>(record + kReplayByte);
  if (before == 0)
    return;
  bd::mem::store<u8>(record + kReplayByte, 0);
  static std::atomic<int> s_logged{0};
  if (s_logged.fetch_add(1) < 64)
    BD_INFO("[replay] skip: the current match's POST MATCH REPLAY {} -> 0 (mode {}{})", before,
            bd::mem::load<u32>(record + 12460), REXCVAR_GET(wwe12_skip_replay) ? "" : ", Wine");
}
