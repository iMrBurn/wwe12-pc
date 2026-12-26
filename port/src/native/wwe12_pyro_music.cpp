// Show intro (pyro) music: study log (2026-12-19, cvar wwe12_pyro_log, off by default).
//
// The show intros (scenes 4226-4244 / 4263-4265, "Show-Intro_RAW"...) carry no music: their pyro videos have no audio,
// their EVP no music record, their GMEV only the pyros' places, the sound table (sound.pac GEMD) no entry for them.
// The music is started by the code through the music player: sub_821D6068(number, extra) -> sub_8271A828(player,
// number, extra) -> sub_8271F080(desc, number, a, b) = "@Entrance_Music-MUS_%04d_%1d_%1d". This log says which
// number is played, by whom (return address) and with which added arena chosen (wwe12_arena_pages.cpp), so the
// show -> music choice can be found. The scene asked at the same time is in the "[fps] scene script N asked" lines.
// First run (2026-12-19, Universe: Raw show + PPV): none of the three was called at all, entrances included. The match
// music is a sound engine event of the scene sound table instead ("Play_MUS_%ENTSSMUSICNO%_0_0", sound.pac GEMD,
// variables filled by sub_8274A180). So every event name the sound engine is given is logged too: sub_82E578A8(name)
// turns a Wwise name into its id (FNV-1 of the lowercase name), the step every named event goes through.
// Second run (2026-12-20, Universe: Raw + Money in the Bank): still no line at all. So each hook now says once, even
// with the log off, that it was called and whether the log is on; and the post by id (sub_82E560F0, the sound engine's
// PostEvent(event id, game object, flags...), reached through its function table) logs its ids, to be matched offline
// with the names of sound.pac's GEMD (FNV-1 of the lowercase name).
// Nothing is changed in the game.

#include <atomic>
#include <mutex>
#include <string>

#include <rex/cvar.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

REXCVAR_DEFINE_BOOL(wwe12_pyro_log, false, "WWE12",
                    "Dev: log every music number the game plays and who asks (show intro music study).");

int Wwe12ArenaChosen();  // wwe12_arena_pages.cpp: the added arena chosen last (its index), -1: one of the game's

REX_EXTERN(__imp__sub_821D6068);
REX_EXTERN(__imp__sub_8271A828);
REX_EXTERN(__imp__sub_8271F080);
REX_EXTERN(__imp__sub_82E578A8);
REX_EXTERN(__imp__sub_82E560F0);

namespace {
std::atomic<u32> g_lines{0};
bool Log() { return REXCVAR_GET(wwe12_pyro_log) && g_lines.fetch_add(1, std::memory_order_relaxed) < 600; }
std::atomic<u32> g_names{0};
std::mutex g_name_lock;
std::string g_last_name;
std::atomic<u32> g_ids{0};
std::atomic<u32> g_last_id{0};

// Once per hook, whatever the cvar: the hook was reached (and is the log on?).
void First(std::atomic<bool> &seen, const char *what) {
  if (!seen.exchange(true))
    BD_INFO("[pyro] first call of {} (log {})", what, REXCVAR_GET(wwe12_pyro_log) ? "on" : "off");
}
std::atomic<bool> g_seen[5];
}  // namespace

// Sound engine PostEvent(r3 = event id, r4 = game object, r5 = flags, ...): each id once in a row, at most 4000 lines.
extern "C" REX_FUNC(sub_82E560F0) {
  First(g_seen[4], "sub_82E560F0 (post event by id)");
  if (REXCVAR_GET(wwe12_pyro_log) && g_ids.load(std::memory_order_relaxed) < 4000 &&
      g_last_id.exchange(ctx.r3.u32) != ctx.r3.u32) {
    g_ids.fetch_add(1, std::memory_order_relaxed);
    BD_INFO("[pyro] post event id {:08X} (object {:08X}) from {:08X}", ctx.r3.u32, ctx.r4.u32, uint32_t(ctx.lr));
  }
  __imp__sub_82E560F0(ctx, base);
}

// Wwise: a name -> its id (r3: the name, a C string; 259 characters at most). Each new name logged once in a row
// (the same name asked again and again is logged once), at most 4000 lines.
extern "C" REX_FUNC(sub_82E578A8) {
  First(g_seen[3], "sub_82E578A8 (sound name -> id)");
  if (REXCVAR_GET(wwe12_pyro_log) && ctx.r3.u32 && g_names.load(std::memory_order_relaxed) < 4000) {
    std::string name;
    for (u32 i = 0; i < 259; ++i) {
      const char c = char(bd::mem::try_load<u8>(ctx.r3.u32 + i));
      if (!c)
        break;
      name += c;
    }
    bool log = false;
    {
      std::lock_guard<std::mutex> lock(g_name_lock);
      if (name != g_last_name) {
        g_last_name = name;
        log = true;
      }
    }
    if (log) {
      g_names.fetch_add(1, std::memory_order_relaxed);
      BD_INFO("[pyro] sound event \"{}\" from {:08X}", name, uint32_t(ctx.lr));
    }
  }
  __imp__sub_82E578A8(ctx, base);
}

// The music player's entry: play music number r3 (r4: extra).
extern "C" REX_FUNC(sub_821D6068) {
  First(g_seen[0], "sub_821D6068 (play music)");
  if (Log())
    BD_INFO("[pyro] play music {} (extra {:08X}) asked by {:08X}, added arena {}", int32_t(ctx.r3.u32), ctx.r4.u32,
            uint32_t(ctx.lr), Wwe12ArenaChosen());
  __imp__sub_821D6068(ctx, base);
}

// The player itself: r4 = number (10000+ / 20000+: other kinds), r5 = extra.
extern "C" REX_FUNC(sub_8271A828) {
  First(g_seen[1], "sub_8271A828 (music player)");
  if (Log())
    BD_INFO("[pyro] player: music {} (extra {:08X}) from {:08X}", int32_t(ctx.r4.u32), ctx.r5.u32, uint32_t(ctx.lr));
  __imp__sub_8271A828(ctx, base);
}

// The sound engine name "@...-MUS_%04d_%1d_%1d" (also reached without the two above).
extern "C" REX_FUNC(sub_8271F080) {
  First(g_seen[2], "sub_8271F080 (music name)");
  if (Log())
    BD_INFO("[pyro] music name MUS_{:04d}_{}_{} from {:08X}", int32_t(ctx.r4.u32), int32_t(ctx.r5.u32),
            int32_t(ctx.r6.u32), uint32_t(ctx.lr));
  __imp__sub_8271F080(ctx, base);
}

// Every sound object's name: sub_8270EEB0(object, "@%s-%s", container, name...) prints it at object+8 (the entrance
// music, the menus' "@System-Menu_Music", the crowds, the announcers...). That function is hooked by
// wwe12_universe.cpp (its probe), which calls this after the game's code. Once in a row per name, at most 3000 lines;
// the first call is said even with the log off.
void Wwe12PyroSoundName(u32 object, u32 lr) {
  static std::atomic<bool> s_seen{false};
  First(s_seen, "sub_8270EEB0 (sound object name)");
  static std::atomic<u32> s_lines{0};
  if (!REXCVAR_GET(wwe12_pyro_log) || !object || s_lines.load(std::memory_order_relaxed) >= 3000)
    return;
  std::string name;
  for (u32 i = 0; i < 128; ++i) {
    const char c = char(bd::mem::try_load<u8>(object + 8 + i));
    if (!c)
      break;
    name += c;
  }
  static std::mutex s_lock;
  static std::string s_last;
  {
    std::lock_guard<std::mutex> lock(s_lock);
    if (name == s_last)
      return;
    s_last = name;
  }
  s_lines.fetch_add(1, std::memory_order_relaxed);
  BD_INFO("[pyro] sound object \"{}\" from {:08X}", name, lr);
}
