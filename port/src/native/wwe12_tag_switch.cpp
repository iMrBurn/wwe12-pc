// Switch to the next teammate in a match with a button (2.0, session Gameplay; a player's request, the user's go of
// 2026-12-07 for "option 1", docs/etude_changer_de_catcheur_2_0.md): BACK (keyboard Tab / Backspace) gives my pad to
// the next teammate in the ring, and the computer takes the one I leave - as the game itself does at a tag
// (sub_8232BF20, the tag's swap, read 2026-12-07):
//   - the pad number, actor + 1760, swapped;
//   - "played by the computer", read by the actor's method + 92, written by + 88: each given the other's;
//   - actor + 2548 swapped (meaning unknown; the tag swaps it too);
//   - the one the computer now plays gets an empty pad word (sub_8225C4D8(actor + 3376, 0)): no button held passes on.
// The tag's other work is left out: who is legal (+ 998), the team's tag record, sub_8223AB88. So nobody is tagged in or
// out: a teammate is taken only if he is as legal as me (+ 998 equal), that is in a Tornado match (everyone in the
// ring) - in a match with partners on the apron (normal tag, handicap with tags) the apron man isn't legal: refused.
//
// Only when: the option is on (wwe12_tag_switch, off by default: BACK's own use in a match isn't known), a match is
// running (the match frame's tick within 250 ms: not in the pause menu, not in a loading; phase word 1: not in the
// entrances), the match's rule has two teams of which mine has more than one place (no taking an opponent in a
// Triple Threat), both superstars stand free (a standing-idle motion, 20000-20598: no hold, no grapple, not down), the
// teammate is played by the computer (not a second player's).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_tag_switch, false, "WWE12",
                    "BACK (keyboard Tab) in a Tornado match: control the next teammate in the ring, the computer takes "
                    "the one you leave.");

#include <atomic>
#include <chrono>

#include <rex/ppc/func.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_8225C4D8);  // an actor's pad word delivered (pad object, word)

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

bool InMatch() { return NowMs() - g_tick_ms.load() <= 250; }

u32 Actor(int i) { return bd::mem::try_load<u32>(kActors + u32(i) * 4); }

u16 Anim(u32 actor) {
  const u32 st = bd::mem::try_load<u32>(actor + 680);
  return st ? bd::mem::try_load<u16>(st) : 0xFFFF;
}

// Standing free: the basic standing motions (100-199: 100 / 101 the standing wait of all six places at a calm moment,
// test of 2026-12-07) or walking (20000-20598: 20150 / 20152 seen), and byte + 2302 clear (the game's own grapple tag,
// sub_8232BBC0, needs it 0 for the man tagging). Moves (50204 seen), hits taken (220), down or getting up (0-30,
// 440-480): not free.
bool Free(u32 actor) {
  const u16 a = Anim(actor);
  return ((a >= 100 && a < 200) || (a >= 20000 && a <= 20598)) && bd::mem::try_load<u8>(actor + 2302) == 0;
}

// The match's rule: two teams (0 and 1), and some team with more than one place.
bool TeamMatch() {
  const u32 rules = bd::mem::try_load<u32>(kRulesPtr), rule = bd::mem::try_load<u8>(kMatchInfo);
  if (!rules || rule >= 119)
    return false;
  const u32 rec = rules + rule * kRuleSize;
  const u32 people = bd::mem::try_load<u16>(rec);
  if (people < 3 || people > 6)
    return false;
  int count[2] = {};
  for (u32 p = 0; p < people; ++p) {
    const u8 team = bd::mem::try_load<u8>(rec + 3 + 3 * p);
    if (team > 1)
      return false;
    ++count[team];
  }
  return count[0] && count[1] && (count[0] > 1 || count[1] > 1);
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

void Switch(const PPCContext &ctx, u8 *base, u32 user) {
  if (!TeamMatch()) {
    BD_INFO("[relais] manette {} : pas un match par equipes (regle {}), rien", user, bd::mem::try_load<u8>(kMatchInfo));
    return;
  }
  // (each press: the six places as they stand - test of 2026-12-07: no teammate found, "not free")
  for (int i = 0; i < 6; ++i)
    if (const u32 a = Actor(i))
      BD_INFO("[relais] place {} : equipe {} (+2711 {}), legal {}, motion {} (+2302 {}), manette {}, ordinateur {}", i, PlaceTeam(i),
              bd::mem::try_load<u8>(a + 2711), bd::mem::try_load<u8>(a + 998), Anim(a), bd::mem::try_load<u8>(a + 2302), bd::mem::try_load<u32>(a + 1760),
              Method(ctx, base, a, 92));
  int me = -1;
  for (int i = 0; i < 6 && me < 0; ++i) {
    const u32 a = Actor(i);
    if (a && bd::mem::try_load<u32>(a + 1760) == user && Method(ctx, base, a, 92) == 0)
      me = i;
  }
  if (me < 0) {
    BD_INFO("[relais] manette {} : aucun catcheur a elle, rien", user);
    return;
  }
  const u32 mine = Actor(me);
  const u8 team = PlaceTeam(me), legal = bd::mem::try_load<u8>(mine + 998);
  if (!Free(mine)) {
    BD_INFO("[relais] manette {} : catcheur {} pas libre (motion {}), rien", user, me, Anim(mine));
    return;
  }
  for (int k = 1; k < 6; ++k) {
    const int i = (me + k) % 6;
    const u32 a = Actor(i);
    if (!a || team == 0xFF || PlaceTeam(i) != team)
      continue;
    const u8 his_legal = bd::mem::try_load<u8>(a + 998);
    const u32 cpu = Method(ctx, base, a, 92);
    if (his_legal != legal || cpu == 0 || cpu == 0xFFFFFFFF || !Free(a)) {
      BD_INFO("[relais] manette {} : coequipier {} saute (legal {}/{}, ordinateur {}, libre {})", user, i, legal, his_legal,
              cpu, Free(a));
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
    BD_INFO("[relais] manette {} : catcheur {} -> {} fait (manettes {} / {} avant, {} / {} apres ; ordinateur {} / {} ; "
            "+2552 {} / {})",
            user, me, i, user, pad_a, bd::mem::try_load<u32>(mine + 1760), bd::mem::try_load<u32>(a + 1760),
            Method(ctx, base, mine, 92), Method(ctx, base, a, 92), bd::mem::try_load<u32>(mine + 2552),
            bd::mem::try_load<u32>(a + 2552));
    return;
  }
  BD_INFO("[relais] manette {} : aucun coequipier libre, rien", user);
}
}  // namespace

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): BACK in a match is ours (hidden from the game).
u16 Wwe12TagSwitchPad(u32 user, u16 buttons) {
  if (user >= 4 || !REXCVAR_GET(wwe12_tag_switch))
    return 0;
  const u16 newly = u16(buttons & ~g_buttons[user].exchange(buttons));
  if (!InMatch() || !TeamMatch())
    return 0;  // (BACK stays the game's elsewhere)
  if (newly & kPadBack)
    g_asked_ms[user] = NowMs();
  return kPadBack;
}

// Once per match frame (wwe12_match_modes.cpp, the first superstar's gauge read; game thread).
void Wwe12TagSwitchTick(const PPCContext &ctx, u8 *base) {
  if (!REXCVAR_GET(wwe12_tag_switch))
    return;
  g_tick_ms = NowMs();
  const bool match = bd::mem::try_load<u32>(kPhase) == 1;
  for (u32 p = 0; p < 4; ++p) {
    const int64_t at = g_asked_ms[p].exchange(0);
    if (at && match && NowMs() - at <= 250)
      Switch(ctx, base, p);
  }
}
