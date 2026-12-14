// The announcers' table (2.0, session Gameplay, 2026-12-08; study:
// docs/etude_foule_armes_et_table_commentateurs_2_0.md).
//
// What we know (read, not guessed):
//   - The match's objects: 72 pointers at 0x83113630; object + 80 its kind, + 96 its holder, + 3236 parked; an object's
//     or an actor's place: + 752 (x, y, z, big-endian floats; y points down: the floor 0, the ring -120) and its copy at
//     the pointer + 768 (wwe12_sref.cpp's Place). An actor's + 2536 = the object slot he holds (-1: nothing).
//   - The kind is the weapon's model number in bgEtc.pac's weapons' settings / 10 (WWE 2K14's same engine, Jarrod's
//     notes: src/assets/arena_props_table.h, src/scene_live/desk_keys.h, BSD-3-Clause, credit in THIRD_PARTY.md): 6 the
//     announcers' table (model 60), 7 its top (70, resting on it at y -48.25), 4 a chair (40), 5 the ordinary table (50),
//     11 a ladder (110), 32 / 33 / 34 the steps; the table and its top stand at (0, 0, -760). The user's log of
//     2026-12-08 (wwe12_test/table1.log) shows exactly that: 6 and 7 at (0, 0, -760), 4 chairs, no table 5 in that match.
// So:
//   - wwe12_announcer_log (off): the objects (kind, parked, holder, place) when they change, player 1's place about once a
//     second when he moves;
//   - (the "way B+" test - an ordinary table kept on the announcers' table - was removed on the user's word, 2026-12-11:
//     the climb is to come from WWE 2K14's own, LB to take the protection off, then LB by the table to climb it);
//   - (the crowd's weapons test was removed, 2026-12-11: the game has its own fans with weapons in Extreme Rules, seen in
//     game by the user).
//   - wwe12_announcer_climb (off): WWE '13's climb onto the announcers' table (user's video of 2026-12-11; WWE '13's code
//     read: sub_826979E0 the check, sub_82698428 the climb, sub_82697D90 getting down). Its motions come from the player's
//     own WWE '13 as a motions mod (mods\.svrmods\Motions\announce_table_wwe13, made by tools/dev/w13_motions_convert.cpp,
//     into=CA07/9): WWE '13's 1400 (climb), 1401 (get down), 1403 (stand on the table), as 1578, 1582, 1581 here. One person each; WWE '12 ignores their events 25 / 26 (WWE '13's "on the
//     table" / "on the floor"), so "on the table" is our own state:
//       LB read on the pad (Wwe12AnnouncerTablePad; the game's pick-up action sub_8229ED00 was never called in the user's
//       test of 2026-12-12) while his superstar is on the floor in the box round the table, hands empty, standing or
//       walking -> LB hidden from the game, turned toward the table, 1402 (the game's own pick-up target on the table
//       or its top climbs too, from the sub_8229ED00 hook, if that path is ever taken);
//       1402 over -> 1403, kept while the game would only stand / walk him (Movable: 201xx, 50, 51);
//       LB again on the table -> 1401; anything else he does (a hit, a move) -> left to the game.
//     The numbers are added to the match's motion directory (Wwe12AnnouncerTableDirectory, from wwe12_iquit.cpp's hook)
//     and asked ahead (Wwe12MotionReady). The "LB" prompt: actor + 2861 = 1 near the table (WWE '13's + 2325).

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(wwe12_announcer_log, false, "WWE12",
                    "Log the match's objects and player 1's place (the announcers' table's study).");
// (ON by default since 2026-12-14, the user's decision: WWE '13's three motions ride in the exe, port/res/iquit13.bin, as
// the I Quit's; without them - no resource, a pack not made - LB by the table does nothing, Wwe12MotionReady.)
REXCVAR_DEFINE_BOOL(wwe12_announcer_climb, true, "WWE12",
                    "LB by the announcers' table climbs onto it, LB on it gets down (WWE '13's motions, in the exe).");
// (2.0, 2026-12-14, A3 of the table's list: WWE '13's sub_825F7A20 - a grapple from the floor on a man standing on the
// table knocks him off, 1410 / 1411 - read; WWE '12's same function sub_8228A7D8 has everything but that part)
REXCVAR_DEFINE_BOOL(wwe12_announcer_cpu_climb, false, "WWE12",
                    "Test: the computer's superstars climb onto the announcers' table now and then (one at a time, the "
                    "top off, an opponent near) and get down a few seconds later.");
REXCVAR_DEFINE_BOOL(wwe12_dive_trace, false, "WWE12",
                    "Dev: log the motions played by and on a superstar on a turnbuckle (area 4 / 5) and who asks for "
                    "them (the dive from the announcers' table's study, A4).");
REXCVAR_DEFINE_BOOL(wwe12_announcer_knockoff, true, "WWE12",
                    "A grapple from the floor, or blows to its edge, knock a superstar standing on the announcers' table off "
                    "(WWE '13's motions 1410 / 1411, in the exe).");

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>

#include <fmt/format.h>
#include <rex/runtime.h>

#include "svr_hook.h"
#include "core/logging.h"
#include "core/memory_helpers.h"

REX_EXTERN(__imp__sub_8229ED00);  // the pick-up action on an object (r3 its context, actor at + 256; r4 the object)
REX_EXTERN(__imp__sub_8247AD18);  // play a motion on an actor
REX_EXTERN(__imp__sub_821CFB58);  // an actor's heading (f1, radians)
bool Wwe12MotionReady(const PPCContext &in, u8 *base, u32 motion);  // wwe12_iquit.cpp


namespace {
constexpr u32 kObjects = 0x83113630, kCount = 72, kActors = 0x8317B770;
constexpr u32 kKind = 80, kHolder = 96, kPlace = 752, kPlaceCopy = 768, kParked = 3236, kHolds = 2536, kAnim = 680,
              kPrompt = 2861;
// (numbers no game has and no WWE '12 code tests - 1401 is the game's own: sub_821F8B20 "in 1401" -> sub_8233C180
// plays 1410, the user's test 9: frozen, then walking on air; 1402 / 1403 are read by code too)
constexpr u32 kClimb = 1578, kStand = 1581, kDown = 1582;
// WWE '13's 1410 / 1411 (mot01.pac ZMOT/CA06, made by tools/dev/w13_motions_convert.cpp, in port/res/iquit13.bin):
// knocked off the table by a grapple from the floor. WWE '13 (sub_825F7A20) picks 1410 when sub_824EEAA0(victim,
// attacker, 1024) says so and turns him to a fixed heading for each (its constants could not be read: the WWE '13
// image we have is not the recompiled one); here: turned to face the attacker, 1410 from the ring's side, 1411 from
// the crowd's - logged, to be checked in game.
constexpr u32 kFallRing = 1583, kFallCrowd = 1584;

float LoadF(u32 a) {
  const u32 bits = bd::mem::try_load<u32>(a);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}
double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string g_last_objects;
double g_objects_t = 0, g_p1_t = 0;
float g_p1[3] = {1e9f, 1e9f, 1e9f};

// (the desk's state byte: 1 = its top off, 2 = broken - see the climb below)
constexpr u32 kDeskState = 0x8317B7C8;
u8 DeskState() { return bd::mem::try_load<u8>(kDeskState); }
void LogObjects() {
  const double t = Now();
  if (t - g_objects_t < 2.0)
    return;
  g_objects_t = t;
  std::string s;
  for (u32 i = 0; i < kCount; ++i) {
    const u32 o = bd::mem::try_load<u32>(kObjects + i * 4);
    if (!o)
      continue;
    const bool parked = bd::mem::try_load<u32>(o + kParked) != 0;
    s += fmt::format(" [{} t{}{}", i, bd::mem::try_load<u32>(o + kKind), parked ? " p" : "");
    if (!parked)
      s += fmt::format(" {:.0f},{:.0f},{:.0f}", LoadF(o + kPlace), LoadF(o + kPlace + 4), LoadF(o + kPlace + 8));
    if (const u32 h = bd::mem::try_load<u32>(o + kHolder))
      s += fmt::format(" tenu {:08X}", h);
    s += "]";
  }
  if (s != g_last_objects) {
    BD_INFO("[table com] objets (etat de la table {}) :{}", DeskState(), s.empty() ? " aucun" : s);
    g_last_objects = std::move(s);
  }
}

void LogPlayer() {
  const double t = Now();
  if (t - g_p1_t < 1.0)
    return;
  g_p1_t = t;
  const u32 a = bd::mem::try_load<u32>(kActors);
  if (!a)
    return;
  const float p[3] = {LoadF(a + kPlace), LoadF(a + kPlace + 4), LoadF(a + kPlace + 8)};
  if (std::fabs(p[0] - g_p1[0]) + std::fabs(p[1] - g_p1[1]) + std::fabs(p[2] - g_p1[2]) < 3.f)
    return;
  std::memcpy(g_p1, p, sizeof p);
  BD_INFO("[table com] catcheur 0 : x {:.1f} y {:.1f} z {:.1f}", p[0], p[1], p[2]);
}


// ---- the climb ----
enum State { kNone, kClimbing, kOnTable, kGettingDown };
State g_state[8] = {};
u32 g_down_motion[8] = {};  // (what takes him down: kDown, or a fall)
// LB read on the pad itself (the user's test of 2026-12-12: the prompt showed, LB did nothing and the pick-up hook was
// never called - the game's action does not go through sub_8229ED00 there). Per pad: LB pressed (not yet taken), and
// whether LB is ours now (his superstar by the table and free, or on it): then it is hidden from the game.
std::atomic<bool> g_lb_pressed[4] = {}, g_lb_ours[4] = {};
std::atomic<double> g_lb_ours_t[4] = {};
std::atomic<bool> g_lb_seen[4] = {};  // (LB seen on the pad, whoever has it: for the log)  // (when it was last said: after a match, LB is the game's again)
constexpr u16 kPadLb = 0x0100;  // (XINPUT_GAMEPAD_LEFT_SHOULDER)
constexpr u32 kPadNumber = 1760;  // (an actor's pad, 0-3; the computer's 6: wwe12_tag_switch.cpp)
int g_lines = 0;
u16 Anim(u32 actor) {
  const u32 st = actor ? bd::mem::try_load<u32>(actor + kAnim) : 0;
  return st ? bd::mem::try_load<u16>(st) : 0xFFFF;
}
int PlaceOf(u32 actor) {
  for (int i = 0; i < 8; ++i)
    if (actor && bd::mem::try_load<u32>(kActors + u32(i) * 4) == actor)
      return i;
  return -1;
}
u32 Desk() {
  for (u32 i = 0; i < kCount; ++i)
    if (const u32 o = bd::mem::try_load<u32>(kObjects + i * 4);
        o && bd::mem::try_load<u32>(o + kKind) == 6 && bd::mem::try_load<u32>(o + kParked) == 0)
      return o;
  return 0;
}
// The top still on the table (an object of kind 7, not parked, held by nobody). The user's rule of 2026-12-12: the
// climb only once the top is off - with it on, LB is the game's (it takes the top off).
bool TopOn() {
  for (u32 i = 0; i < kCount; ++i)
    if (const u32 o = bd::mem::try_load<u32>(kObjects + i * 4);
        o && bd::mem::try_load<u32>(o + kKind) == 7 && bd::mem::try_load<u32>(o + kParked) == 0 &&
        bd::mem::try_load<u32>(o + kHolder) == 0)
      return true;
  return false;
}
// In the box round the table, on the floor: the point of the table he faces (x, z), else false.
// (the box is only for the prompt: the climb itself takes the game's own choice - LB aimed at the table or its top, as
// for taking the top off, the user's word of 2026-12-12. With `any`, no box: only on the floor, and where to face.)
bool NearDesk(u32 actor, float *tx, float *tz, bool any = false, float scale = 1.f) {
  const u32 desk = Desk();
  if (!actor || !desk)
    return false;
  const float x = LoadF(actor + kPlace), y = LoadF(actor + kPlace + 4), z = LoadF(actor + kPlace + 8);
  const float dx = x - LoadF(desk + kPlace), dz = z - LoadF(desk + kPlace + 8);
  // (WWE '13's box is x +-165, z +-90; WWE '12's table stops a man about 110 in front of its centre and 220 at its ends -
  // the user's test of 2026-12-12: z -600..-653 in front, x -220..-250 at an end -, so the box is that plus a margin)
  if (y < -30.f || (!any && (std::fabs(dx) > 270.f * scale || std::fabs(dz) > 160.f * scale)))
    return false;
  if (std::fabs(dz) / 110.f > std::fabs(dx) / 220.f)  // (in front or behind: straight at it)
    *tx = x, *tz = LoadF(desk + kPlace + 8);
  else  // (at an end)
    *tx = LoadF(desk + kPlace), *tz = z;
  return true;
}
// How many are on the table (climbing, on it, getting down): two at most, as WWE '13 (sub_826977B0: "< 2"); the
// user's wish of 2026-12-12, A1.
int CountOn() {
  int n = 0;
  for (State st : g_state)
    n += st != kNone;
  return n;
}
bool AnyoneOn() { return CountOn() >= 2; }  // (the table is full)
void Play(const PPCContext &in, u8 *base, u32 actor, u32 motion, u32 x) {
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = actor;
  c.r4.u64 = motion;
  c.r5.u64 = x;
  c.r6.u64 = 0;
  c.r7.u64 = 0;
  c.r8.u64 = 1;
  c.r9.u64 = 0;
  c.f1.f64 = LoadF(0x82000AD8);  // (the float the game passes, lfs f1,2776 of 0x82000000)
  __imp__sub_8247AD18(c, base);
}
// Standing or walking, free (not a move, not hit): the motions of 201xx (20152 = standing, user's log of 2026-12-12)
// and 50 / 51 (walk / run). (sub_821FA0D8, first taken for "movable", is a short list of nine motions - 53, 56, 58,
// 220, 234, 932, 7030, 15051, 23121 - without 20152: the climb was always refused, user's test 5.)
bool Movable(const PPCContext &, u8 *, u32 actor) {
  const u16 m = Anim(actor);
  // (200xx too: 20050 is another superstar's standing - the user's test of 2026-12-14, player 2's LB refused nine
  // times with it; his superstar stands in 20050 where the first one stands in 20150 / 20152)
  // (53 too: walking - catcheur 1 crossed the top in 53, x -51 -> 101, the user's test of 2026-12-12)
  return (m >= 20000 && m < 20200) || m == 50 || m == 51 || m == 53;
}
// Standing on the table: WWE '12 has it already, left from the shared engine (2026-12-12 reading). The desk's state
// byte 0x8317B7C8 (sub_8246D458: 1 = its top taken off, sub_823F10F0; 2 = broken, with 31018) and an actor above
// y -5 in the box z <= -670, |x| <= 150 (sub_82202840, via sub_82205A40 / sub_82205A10 - tested in some fifteen
// functions, the actors' grapple choice sub_822936C0 among them) -> his ground is -100 (sub_823B0EF8; the feet's
// correction sub_823B1318 uses -94). So: at the end of 1402 his root goes onto the top at -100 (smoothed over 0.15 s),
// then the game carries him - walking included. We only keep him inside the top (the game's box has no back edge)
// and put him back at -100 if he sinks (each time logged: the game should not need it). (The user's tests 6-8: a
// figure of -48.25 and his place written every tick left him half in the table and fighting on his own.)
constexpr float kTopY = -100.f;    // (sub_823B0EF8's ground on the table)
constexpr float kTopHalf = 135.f;  // (along the table, from its centre: the game's box is +-150)
constexpr float kTopFront = -682.f, kTopBack = -838.f;  // (across: the game's box ends at -670; WWE '13's at -830)
constexpr float kDownOut = 125.f;  // (from the table's centre line, on the floor: where LB showed, z -600..-653)
int g_fixes = 0;
float g_from[8][3], g_to[8][3];
double g_t0[8];
float g_side[8];
// (Play only asks for the motion: the actor's motion still reads the old one in the same tick - the user's test 7 of
// 2026-12-12: "montee interrompue par la motion 20152" in the very millisecond of the climb. So an end counts only once
// the motion was seen playing; never seen within 0.5 s -> refused by the game.)
bool g_saw[8];
double g_start[8], g_trace[8];
void Started(int i) {
  g_saw[i] = false;
  g_start[i] = g_trace[i] = Now();
}  // (+1: he came from the ring's side, z above the table's; -1: from the crowd's)
void SetPlace(u32 actor, float x, float y, float z) {
  const float v[3] = {x, y, z};
  const u32 q = bd::mem::try_load<u32>(actor + kPlaceCopy);
  for (u32 k = 0; k < 3; ++k) {
    u32 bits;
    std::memcpy(&bits, &v[k], 4);
    bd::mem::store<u32>(actor + kPlace + k * 4, bits);
    if (q)
      bd::mem::store<u32>(q + k * 4, bits);
  }
}
void HoldOnTop(int i, u32 actor) {
  const float k = float(std::min(1.0, (Now() - g_t0[i]) / 0.25));
  SetPlace(actor, g_from[i][0] + (g_to[i][0] - g_from[i][0]) * k, g_from[i][1] + (g_to[i][1] - g_from[i][1]) * k,
           g_from[i][2] + (g_to[i][2] - g_from[i][2]) * k);
}
void AimTop(int i, float x, float z) {  // (where his climb from (x, z) ends: on the top, on his side of the centre)
  const u32 desk = Desk();
  const float dxk = desk ? LoadF(desk + kPlace) : 0.f, dzk = desk ? LoadF(desk + kPlace + 8) : -760.f;
  g_side[i] = z > dzk ? 1.f : -1.f;
  g_to[i][0] = dxk + std::clamp(x - dxk, -kTopHalf, kTopHalf);
  g_to[i][1] = kTopY;
  g_to[i][2] = dzk;  // (the centre line; the end of 1578 brings it nearer, below)
}
// The climb's and the getting down's height, ours: WWE '13 raises his root through the motion while its area 9 says
// "on the table" (event 25); WWE '12 keeps the root on the floor until the box of the top (z <= -670) - the user's
// test 10: nothing moved during 1578, then he jumped onto the top. The motions lift / lower his body themselves and
// the game adds their -90 / +90 to his place when they end (test 12: our own lift on top floated him at -190, our own
// lowering sank him into the floor). So during 1578 his root only goes across onto the top's edge (eased); during
// 1582 it stays on the top; the ends' -90 / +90 are made -100 / 0.
float Ease(double t, double from, double to) {
  const double k = std::clamp((t - from) / (to - from), 0.0, 1.0);
  return float(k * k * (3.0 - 2.0 * k));
}
void Line(const std::string &s) {
  if (g_lines++ < 200)
    BD_INFO("[table com] {}", s);
}

double g_push_t[8];  // (since when a blow holds him at the top's edge)

// ---- A6: the computer climbs (2026-12-14). WWE '13 has no computer climb: its check sub_826979E0 wants a human
// player. Ours, kept simple: a superstar the computer plays (his method + 92, as wwe12_tag_switch.cpp reads it),
// free, hands empty, in the box round the table, the top off, nobody on the table, an opponent on the floor within
// 450: a 1-in-8 chance a second. On the table: down again (1582) after 4 to 8 s when free; blows and grapples are the
// game's (and the falls above). ----
u32 IsComputer(const PPCContext &in, u8 *base, u32 actor) {
  const u32 vt = bd::mem::try_load<u32>(actor), fn = vt ? bd::mem::try_load<u32>(vt + 92) : 0;
  PPCFunc *f = fn ? rex::runtime::ResolveIndirectFunction(fn) : nullptr;
  if (!f)
    return 0;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = actor;
  c.r4.u64 = 0;
  f(c, base);
  return c.r3.u32 != 0 && c.r3.u32 != 0xFFFFFFFF;
}
double g_cpu_roll[8], g_cpu_stay[8], g_cpu_comp_t[8], g_cpu_ready[8], g_cpu_next[8];
bool g_cpu_comp[8];
int g_cpu_lines = 0;  // (its own count: Line's 200 go to the player's lines every 0.5 s on the table)
void CpuLine(const std::string &t) {
  if (g_cpu_lines++ < 300)
    BD_INFO("[table com] {}", t);
}
u32 g_rand = 0x2545F491;
float Rand01() {
  g_rand ^= g_rand << 13, g_rand ^= g_rand >> 17, g_rand ^= g_rand << 5;
  return float(g_rand & 0xFFFF) / 65535.f;
}
bool OpponentNear(u32 a) {
  for (int o = 0; o < 8; ++o)
    if (const u32 b = o < 6 ? bd::mem::try_load<u32>(kActors + u32(o) * 4) : 0; b && b != a && LoadF(b + kPlace + 4) > -30.f &&
                                                                       g_state[o] == kNone) {  // (on the floor, standing or down)
      const float dx = LoadF(b + kPlace) - LoadF(a + kPlace), dz = LoadF(b + kPlace + 8) - LoadF(a + kPlace + 8);
      if (dx * dx + dz * dz < 450.f * 450.f)
        return true;
    }
  return false;
}
// Off the table's edge (dx, dz: which way, from the top's edge): turned that way, the fall (1583 = WWE '13's 1410: he
// lands in front of him - the user's test of 2026-12-14, toward the attacker on the ring's side; 1584 = 1411, the
// crowd's side). False when the motions are not there.
bool FallOff(const PPCContext &in, u8 *base, int i, u32 a, float dx, float dz, u16 m, float off) {
  const bool across = std::fabs(dz) >= std::fabs(dx);
  const u32 fall = across && dz < 0.f ? kFallCrowd : kFallRing;
  if (!Wwe12MotionReady(in, base, fall))
    return false;
  // (an actor faces (-sin h, -cos h): +z h = pi, -z h = 0, +x h = -pi/2, -x h = pi/2)
  const double h = across ? (dz > 0.f ? 3.14159265358979 : 0.0) : (dx > 0.f ? -1.5707963267949 : 1.5707963267949);
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = a;
  c.f1.f64 = h;
  __imp__sub_821CFB58(c, base);
  Play(in, base, a, fall, 0);
  g_state[i] = kGettingDown;
  g_down_motion[i] = fall;
  const u32 dk = Desk();
  g_side[i] = LoadF(a + kPlace + 8) > (dk ? LoadF(dk + kPlace + 8) : -760.f) ? 1.f : -1.f;
  Started(i);
  Line(fmt::format("catcheur {} pousse au bord par la motion {} ({:.0f} {}) -> chute {}", i, m, off,
                   across ? (dz > 0.f ? "cote ring" : "cote public") : (dx > 0.f ? "bout +x" : "bout -x"), fall));
  return true;
}

void ClimbTick(const PPCContext &in, u8 *base) {
  static double s_asked = 0;
  if (Now() - s_asked > 1.0 && Desk()) {  // (the three motions kept read: the game's queue drops unasked ones)
    s_asked = Now();
    for (u32 m : {kClimb, kStand, kDown})
      Wwe12MotionReady(in, base, m);
    if (REXCVAR_GET(wwe12_announcer_knockoff))
      for (u32 m : {kFallRing, kFallCrowd})
        Wwe12MotionReady(in, base, m);
  }
  for (int i = 0; i < 8; ++i) {
    const u32 a = bd::mem::try_load<u32>(kActors + u32(i) * 4);
    if (!a) {
      g_state[i] = kNone;
      continue;
    }
    const u16 m = Anim(a);
    float tx, tz;
    u32 pad = bd::mem::try_load<u32>(a + kPadNumber);
    if (pad >= 4 && i < 2 && i == 0)  // (no pad number there: the first superstar is the first pad's, as the I Quit reads it)
      pad = 0;
    const bool top_on = TopOn() && DeskState() != 1;
    const bool can_climb = g_state[i] == kNone && !top_on && bd::mem::try_load<u32>(a + kHolds) == 0xFFFFFFFFu &&
                           NearDesk(a, &tx, &tz) && !AnyoneOn() && Movable(in, base, a);
    for (u32 u = 0; u < 4; ++u)
      if (g_lb_seen[u] && (pad == u || (u == 0 && i == 0))) {
        g_lb_seen[u] = false;
        const u32 desk = Desk();
        const float dx = desk ? LoadF(a + kPlace) - LoadF(desk + kPlace) : 0.f,
                    dz = desk ? LoadF(a + kPlace + 8) - LoadF(desk + kPlace + 8) : 0.f;
        Line(fmt::format("LB vu : catcheur {} (manette {} lue a +1760 : {}), etat {}, table {}, ecart x {:.1f} z {:.1f} "
                         "(zone : x 270, z 160), y {:.1f} (sol : plus de -30), mains vides {}, table pleine (2) {}, debout ou en marche {} "
                         "(motion {} : 200xx-201xx, 50 ou 51), dessus encore la {} (etat de la table {} : 1 = dessus retire) -> peut monter {}",
                         i, u, bd::mem::try_load<u32>(a + kPadNumber), int(g_state[i]), desk != 0, dx, dz,
                         LoadF(a + kPlace + 4), bd::mem::try_load<u32>(a + kHolds) == 0xFFFFFFFFu, AnyoneOn(),
                         Movable(in, base, a), m, top_on, DeskState(), can_climb));
      }
    if (can_climb && bd::mem::try_load<u8>(a + kPrompt) == 0)
      bd::mem::store<u8>(a + kPrompt, 1);  // (the LB prompt, as WWE '13's)
    if (pad < 4) {
      g_lb_ours[pad] = can_climb || g_state[i] == kOnTable;
      g_lb_ours_t[pad] = Now();
      if (g_lb_pressed[pad].exchange(false)) {
        Line(fmt::format("LB manette {} catcheur {} : etat {}, peut monter {}, mains vides {}, table pleine (2) {}, "
                         "bouge {}, x {:.1f} y {:.1f} z {:.1f}, motion {}",
                         pad, i, int(g_state[i]), can_climb, bd::mem::try_load<u32>(a + kHolds) == 0xFFFFFFFFu,
                         AnyoneOn(), Movable(in, base, a), LoadF(a + kPlace), LoadF(a + kPlace + 4),
                         LoadF(a + kPlace + 8), m));
        if (g_state[i] == kOnTable && Wwe12MotionReady(in, base, kDown)) {
          Play(in, base, a, kDown, 0);
          g_state[i] = kGettingDown;
          g_down_motion[i] = kDown;
          Started(i);
          Line(fmt::format("catcheur {} : LB sur la table -> {}", i, kDown));
        } else if (can_climb) {
          if (!Wwe12MotionReady(in, base, kClimb)) {
            Line(fmt::format("catcheur {} : motion {} pas encore lue (mod present ?)", i, kClimb));
          } else {
            const float x = LoadF(a + kPlace), z = LoadF(a + kPlace + 8);
            PPCContext c = in;
            c.r1.u64 = (in.r1.u32 - 512) & ~15u;
            c.r3.u64 = a;
            c.f1.f64 = std::atan2(-(tx - x), -(tz - z));  // (an actor faces (-sin h, -cos h): measured for the I Quit)
            __imp__sub_821CFB58(c, base);
            Play(in, base, a, kClimb, 0);
            g_state[i] = kClimbing;
            Started(i);
            AimTop(i, x, z);
            Line(fmt::format("catcheur {} : monte sur la table (x {:.1f} z {:.1f}) -> {}", i, x, z, kClimb));
          }
        }
      }
    }
    // (places 6 and 7 are no superstars - the user's test 2 of 2026-12-14: 6 stood in the ring, 7 behind the table in
    // motions 2003-2007: the referee and an announcer - so the superstars' places, 0-5, only)
    if (REXCVAR_GET(wwe12_announcer_cpu_climb) && i < 6 && Now() - g_cpu_roll[i] >= 0.1) {
      g_cpu_roll[i] = Now();
      // (the user's test of 2026-12-14: never climbed, no line - why, every 5 s while the top is off: each check.
      // Test 2: near the table, hands empty, an opponent near, the table empty - but never free at the once-a-second
      // check, fighting all the time; checked ten times a second now, and once free for 0.3 s near the table a
      // 1-in-2 chance, then 4 s before the next)
      if (!g_cpu_comp_t[i] || Now() - g_cpu_comp_t[i] > 1.0) {
        g_cpu_comp_t[i] = Now();
        g_cpu_comp[i] = IsComputer(in, base, a);
      }
      const bool cpu = g_cpu_comp[i], empty = bd::mem::try_load<u32>(a + kHolds) == 0xFFFFFFFFu;
      const bool near = NearDesk(a, &tx, &tz, false, 1.4f), free = Movable(in, base, a), opp = OpponentNear(a);
      static double s_why[8];
      if (cpu && !top_on && g_state[i] == kNone && Now() - s_why[i] >= 5.0) {
        s_why[i] = Now();
        const u32 dk = Desk();
        CpuLine(fmt::format("ordinateur : catcheur {} : libre {} (motion {}), mains vides {}, pres de la table {} (ecart x "
                         "{:.0f} z {:.0f}, y {:.0f}), adversaire a moins de 450 {}, table vide {}",
                         i, free, m, empty, near, dk ? LoadF(a + kPlace) - LoadF(dk + kPlace) : 0.f,
                         dk ? LoadF(a + kPlace + 8) - LoadF(dk + kPlace + 8) : 0.f, LoadF(a + kPlace + 4), opp,
                         CountOn() == 0));
      }
      const bool ready = g_state[i] == kNone && CountOn() == 0 && !top_on && empty && near && free && opp && cpu;
      if (!ready)
        g_cpu_ready[i] = 0;
      else if (!g_cpu_ready[i])
        g_cpu_ready[i] = Now();
      bool go = false;
      if (ready && Now() - g_cpu_ready[i] >= 0.3 && Now() - g_cpu_next[i] >= 0) {
        go = Rand01() < 0.5f;
        g_cpu_next[i] = Now() + 4.0;
        CpuLine(fmt::format("ordinateur : catcheur {} libre a cote de la table (motion {}) : tirage {}", i, m,
                            go ? "monte" : "pas cette fois"));
      }
      if (go && Wwe12MotionReady(in, base, kClimb)) {
        const float x = LoadF(a + kPlace), z = LoadF(a + kPlace + 8);
        PPCContext c = in;
        c.r1.u64 = (in.r1.u32 - 512) & ~15u;
        c.r3.u64 = a;
        c.f1.f64 = std::atan2(-(tx - x), -(tz - z));
        __imp__sub_821CFB58(c, base);
        Play(in, base, a, kClimb, 0);
        g_state[i] = kClimbing;
        Started(i);
        AimTop(i, x, z);
        g_cpu_stay[i] = 4.0 + 4.0 * Rand01();
        CpuLine(fmt::format("ordinateur : catcheur {} monte sur la table (x {:.1f} z {:.1f}) -> {}", i, x, z, kClimb));
      } else if (g_state[i] == kOnTable && g_cpu_stay[i] > 0 && Now() - g_t0[i] > g_cpu_stay[i] &&
                 Movable(in, base, a) && Wwe12MotionReady(in, base, kDown)) {
        Play(in, base, a, kDown, 0);
        g_state[i] = kGettingDown;
        g_down_motion[i] = kDown;
        g_cpu_stay[i] = 0;
        Started(i);
        CpuLine(fmt::format("ordinateur : catcheur {} descend de la table -> {}", i, kDown));
      }
    }
    switch (g_state[i]) {
      case kClimbing:
        if (Now() - g_trace[i] >= 0.2) {  // (what he plays during the climb, every 0.2 s)
          g_trace[i] = Now();
          Line(fmt::format("catcheur {} montee : motion {} a {:.1f} s (x {:.1f} y {:.1f} z {:.1f})", i, m,
                           Now() - g_start[i], LoadF(a + kPlace), LoadF(a + kPlace + 4), LoadF(a + kPlace + 8)));
        }
        if (m == kClimb) {
          if (!g_saw[i]) {  // (where he starts from, and where on the top he ends: inside the game's box, both ways -
                            // from an end of the table he stayed at x +-230, off the top, and dropped: the user's test 13)
            g_from[i][0] = LoadF(a + kPlace), g_from[i][2] = LoadF(a + kPlace + 8);
            const u32 dk = Desk();
            const float dxk = dk ? LoadF(dk + kPlace) : 0.f;
            g_to[i][0] = std::clamp(g_from[i][0], dxk - kTopHalf, dxk + kTopHalf);
            g_to[i][2] = std::clamp(g_from[i][2], kTopBack + 20.f, kTopFront - 20.f);
            if (g_to[i][2] == g_from[i][2] && g_to[i][0] == g_from[i][0])  // (in front of / behind it: onto the edge)
              g_to[i][2] = g_side[i] > 0 ? kTopFront - 20.f : kTopBack + 20.f;
            for (int o = 0; o < 8; ++o)  // (the other one up there: not onto him - 90 apart along the table)
              if (o != i && g_state[o] != kNone)
                if (const u32 b = bd::mem::try_load<u32>(kActors + u32(o) * 4)) {
                  const float ox = LoadF(b + kPlace);
                  if (std::fabs(g_to[i][0] - ox) < 90.f) {
                    float nx = g_to[i][0] < ox ? ox - 90.f : ox + 90.f;
                    if (nx < dxk - kTopHalf || nx > dxk + kTopHalf)
                      nx = g_to[i][0] < ox ? ox + 90.f : ox - 90.f;
                    g_to[i][0] = std::clamp(nx, dxk - kTopHalf, dxk + kTopHalf);
                  }
                }
          }
          g_saw[i] = true;
          // (across only, both x and z written every tick - the table's own push moved him from x -85 to -228 during
          // a climb in test 13 -; the motion lifts his body itself and the game adds its -90 to his place when it
          // ends - test 12: our lift on top of it floated him high above the top)
          const float k = Ease(Now() - g_start[i], 0.10, 0.70);
          SetPlace(a, g_from[i][0] + (g_to[i][0] - g_from[i][0]) * k, LoadF(a + kPlace + 4),
                   g_from[i][2] + (g_to[i][2] - g_from[i][2]) * k);
          break;
        }
        if (!g_saw[i]) {
          if (Now() - g_start[i] < 0.5)
            break;
          g_state[i] = kNone;
          Line(fmt::format("catcheur {} : {} jamais jouee (motion {} apres 0.5 s)", i, kClimb, m));
          break;
        }
        if (Movable(in, base, a)) {
          g_from[i][0] = LoadF(a + kPlace), g_from[i][1] = LoadF(a + kPlace + 4), g_from[i][2] = LoadF(a + kPlace + 8);
          g_t0[i] = Now();
          g_to[i][1] = kTopY;  // (x / z: where the climb took him - only what is left)
          // (no 1581 any more: WWE '13's pose on the table looked like a strike to the user, test 10 - he stands in
          // the game's own standing motion)
          // (no forced turn either: a sudden half turn; he turns by walking, as on the floor)
          HoldOnTop(i, a);
          g_state[i] = kOnTable;
          Line(fmt::format("catcheur {} sur la table : fin de {} a x {:.1f} y {:.1f} z {:.1f} -> dessus x {:.1f} y {:.1f} "
                           "z {:.1f} (cote {}), motion {}",
                           i, kClimb, g_from[i][0], g_from[i][1], g_from[i][2], g_to[i][0], g_to[i][1], g_to[i][2],
                           g_side[i] > 0 ? "ring" : "public", m));
        } else {
          g_state[i] = kNone;
          Line(fmt::format("catcheur {} : montee interrompue par la motion {}", i, m));
        }
        break;
      case kOnTable: {  // (his own moves allowed - a strike from up there, the user's wish of 2026-12-12 - as long as
                        // the game keeps him up; down on the floor -> over)
        if (Now() - g_t0[i] < 0.25) {  // (onto the top)
          HoldOnTop(i, a);
          break;
        }
        const float x = LoadF(a + kPlace), y = LoadF(a + kPlace + 4), z = LoadF(a + kPlace + 8);
        if (Now() - g_trace[i] >= 0.5) {  // (where the game keeps him, every 0.5 s)
          g_trace[i] = Now();
          Line(fmt::format("catcheur {} sur la table : motion {}, x {:.1f} y {:.1f} z {:.1f}, etat de la table {}, "
                           "corrections {}", i, m, x, y, z, DeskState(), g_fixes));
        }
        if (y > -20.f) {  // (knocked or jumped down: the floor's)
          g_state[i] = kNone;
          Line(fmt::format("catcheur {} quitte la table par la motion {} (x {:.1f} y {:.1f} z {:.1f})", i, m, x, y, z));
          break;
        }
        // (the table broken: its own fall, the game's - 50133 in the user's test of 2026-12-14)
        if (DeskState() == 2)
          break;
        const bool free_move = m == kStand || Movable(in, base, a) || (m >= 45000 && m < 45100);
        const u32 desk = Desk();
        const float dxk = desk ? LoadF(desk + kPlace) : 0.f;
        const float cx = std::clamp(x, dxk - kTopHalf, dxk + kTopHalf), cz = std::clamp(z, kTopBack, kTopFront);
        // A move (a grapple between the two up there, a strike, a hit) is kept on the top too, its height the game's:
        // the user's test of 2026-12-14 - 54003 between the two on the table, the game set them both down beside the
        // table (x -62 z -750 -> x -297 z -559 in 0.4 s) at the top's height, the move played in the air. Taken that
        // far (more than 80 off the top), he is put on the floor there instead: never in the air beside the table.
        // Pushed over the edge by blows (the user's wish of 2026-12-14: "an animation when he falls off the table
        // after being hit to its end" - test: 38005 took him 80 past the end, put on the floor at once): the fall of A3
        // (WWE '13's 1410 / 1411), turned toward where he goes over - more than 25 over in one go, or held at the
        // edge 0.3 s. Set down beside the table by a grapple (more than 150 at once: 54003, ~200): on the floor.
        if (!free_move) {
          const float off = std::max(std::fabs(cx - x), std::fabs(cz - z));
          if (off <= 0.f) {
            g_push_t[i] = 0;
          } else if (off > 150.f) {
            SetPlace(a, x, 0.f, z);
            g_state[i] = kNone;
            Line(fmt::format("catcheur {} emmene hors du dessus par la motion {} ({:.0f} : x {:.1f} z {:.1f}) -> au sol",
                             i, m, off, x, z));
          } else {
            if (!g_push_t[i])
              g_push_t[i] = Now();
            SetPlace(a, cx, y, cz);
            // (only strikes and their reactions - 36xxx-45xxx in the user's tests: 38004 / 38005, 42034 -, never a
            // grapple or a finisher between the two up there - 50xxx-54xxx, the RKO the user did on the table: kept
            // on the top, the game's own)
            if ((off > 25.f || Now() - g_push_t[i] >= 0.3) && m >= 30000 && m < 50000 &&
                REXCVAR_GET(wwe12_announcer_knockoff) &&
                FallOff(in, base, i, a, x - cx, z - cz, m, off))
              g_push_t[i] = 0;
          }
          break;
        }
        g_push_t[i] = 0;
        const bool sank = y > kTopY + 6.f;
        if (cx != x || cz != z || sank) {  // (kept on the top: to get down, LB)
          SetPlace(a, cx, sank ? kTopY : y, cz);
          if (sank && g_fixes++ < 10)
            Line(fmt::format("catcheur {} s'enfoncait (y {:.1f}) : remis a {:.0f}", i, y, kTopY));
        }
        break;
      }
      case kGettingDown:
        if (m == g_down_motion[i])
          g_saw[i] = true;
        if (m == g_down_motion[i] || (!g_saw[i] && Now() - g_start[i] < 0.5)) {
          // (held on the top: the motion brings his body down itself and the game adds its +90 at the end - our own
          // lowering on top of it sank him into the floor, the user's test 12)
          SetPlace(a, LoadF(a + kPlace), kTopY, LoadF(a + kPlace + 8));
          if (Now() - g_trace[i] >= 0.2) {
            g_trace[i] = Now();
            Line(fmt::format("catcheur {} descente : motion {} a {:.1f} s (x {:.1f} y {:.1f} z {:.1f})", i, m,
                             Now() - g_start[i], LoadF(a + kPlace), LoadF(a + kPlace + 4), LoadF(a + kPlace + 8)));
          }
          break;
        }
        {
          const float bx = LoadF(a + kPlace), by = LoadF(a + kPlace + 4), bz = LoadF(a + kPlace + 8);
          // (1582 brings him down itself - y 0, z -600 to -640 in the user's test 10: left where he is; only if still
          // up, onto the floor on his side)
          const bool up = by < -20.f;
          if (!up && std::fabs(by) > 1.f)  // (the motion's +90 added at its end: y -10 - onto the floor)
            SetPlace(a, bx, 0.f, bz);
          const u32 dk = Desk();
          // (already off the top - a fall takes him well past it, x -300 at an end in the user's test of 2026-12-14 -:
          // where he is; the side's line only when he is still above the top - it snapped him 100 sideways)
          const float dkx = dk ? LoadF(dk + kPlace) : 0.f;
          const bool over_top = std::fabs(bx - dkx) <= kTopHalf + 15.f && bz <= kTopFront + 15.f && bz >= kTopBack - 15.f;
          const float gz = up && over_top ? (dk ? LoadF(dk + kPlace + 8) : -760.f) + g_side[i] * kDownOut : bz;
          if (up)
            SetPlace(a, bx, 0.f, gz);
          g_state[i] = kNone;
          Line(fmt::format("catcheur {} descendu (motion {}) : avant x {:.1f} y {:.1f} z {:.1f} -> sol x {:.1f} y 0 z {:.1f}",
                           i, m, bx, by, bz, bx, gz));
        }
        break;
      default:
        break;
    }
  }
}
}  // namespace

// From the superstars' update (wwe12_match_modes.cpp, any superstar, so several times a frame: what's done here is
// timed or idempotent).
void Wwe12AnnouncerTableTick(const PPCContext &ctx, u8 *base) {
  if (!bd::mem::ready())
    return;
  if (REXCVAR_GET(wwe12_announcer_log)) {
    LogObjects();
    LogPlayer();
  }
  if (REXCVAR_GET(wwe12_announcer_climb))
    ClimbTick(ctx, base);
}

// From the XInputGetState hook (wwe12_match_modes.cpp, Wwe12MatchPad): LB, when it is ours, hidden from the game.
u16 Wwe12AnnouncerTablePad(u32 user, u16 buttons) {
  static u16 s_buttons[4] = {};
  if (user >= 4 || !REXCVAR_GET(wwe12_announcer_climb))
    return 0;
  const u16 newly = u16(buttons & ~s_buttons[user]);
  static double s_logged = 0;
  if (buttons != s_buttons[user] && Now() - s_logged > 1.0) {  // (which buttons arrive at all: the user's test 4 logged none)
    s_logged = Now();
    BD_INFO("[table com] manette {} : boutons {:04X}", user, buttons);
  }
  s_buttons[user] = buttons;
  if (newly & kPadLb) {
    g_lb_seen[user] = true;
    BD_INFO("[table com] LB presse (manette {}) : a nous {} (dit il y a {:.2f} s)", user, g_lb_ours[user].load(),
            Now() - g_lb_ours_t[user].load());
  }
  if (!g_lb_ours[user] || Now() - g_lb_ours_t[user].load() > 0.5)
    return 0;
  if (newly & kPadLb)
    g_lb_pressed[user] = true;
  return kPadLb;
}

// The match's motion directory (wwe12_iquit.cpp's hook of sub_8246E3B0, slot 1, the bitmap of the numbers it reads).
void Wwe12AnnouncerTableDirectory(u32 bitmap) {
  if (!REXCVAR_GET(wwe12_announcer_climb) || !bitmap)
    return;
  for (u32 n : {kClimb, kStand, kDown, kFallRing, kFallCrowd}) {
    if ((n == kFallRing || n == kFallCrowd) && !REXCVAR_GET(wwe12_announcer_knockoff))
      continue;
    const u32 w = bitmap + (n >> 5) * 4;
    bd::mem::store<u32>(w, bd::mem::try_load<u32>(w) | (1u << (n & 31)));
  }
  std::fill(std::begin(g_state), std::end(g_state), kNone);
  BD_INFO("[table com] motions {} {} {} ajoutees au repertoire du match", kClimb, kStand, kDown);
}

// LB with the table (or its top) as the target: the climb, or getting down.
extern "C" REX_FUNC(sub_8229ED00) {
  if (REXCVAR_GET(wwe12_announcer_climb)) {
    static int s_calls = 0;
    if (s_calls++ < 30)
      Line(fmt::format("action ramasser (sub_8229ED00) : contexte {:08X} objet {:08X} genre {}", ctx.r3.u32, ctx.r4.u32,
                       ctx.r4.u32 ? bd::mem::try_load<u32>(ctx.r4.u32 + kKind) : 0));
  }
  if (REXCVAR_GET(wwe12_announcer_climb) && bd::mem::ready() && ctx.r3.u32 && ctx.r4.u32) {
    const u32 actor = bd::mem::try_load<u32>(ctx.r3.u32 + 256), kind = bd::mem::try_load<u32>(ctx.r4.u32 + kKind);
    const int i = PlaceOf(actor);
    if (i >= 0 && i < 2 && kind != 6 && kind != 7) {
      static int s_other = 0;
      if (s_other++ < 20)
        Line(fmt::format("LB catcheur {} : cible objet {} (pas la table)", i, kind));
    }
    if (i >= 0 && i < 2 && (kind == 6 || kind == 7)) {
      float tx, tz;
      {  // (why he climbs or not: the user's first test gave no line at all)
        const bool empty = bd::mem::try_load<u32>(actor + kHolds) == 0xFFFFFFFFu, near = NearDesk(actor, &tx, &tz);
        const u32 desk = Desk();
        Line(fmt::format("LB catcheur {} cible objet {} : etat {}, mains vides {}, table pleine (2) {}, pres (invite) {} (x {:.1f} y {:.1f} "
                         "z {:.1f}, table {:.0f},{:.0f}), motion {}",
                         i, kind, int(g_state[i]), empty, AnyoneOn(), near, LoadF(actor + kPlace), LoadF(actor + kPlace + 4),
                         LoadF(actor + kPlace + 8), desk ? LoadF(desk + kPlace) : 0.f, desk ? LoadF(desk + kPlace + 8) : 0.f,
                         Anim(actor)));
      }
      if (g_state[i] == kOnTable && Wwe12MotionReady(ctx, base, kDown)) {
        Play(ctx, base, actor, kDown, 0);
        g_state[i] = kGettingDown;
        g_down_motion[i] = kDown;
        Started(i);
        Line(fmt::format("catcheur {} : LB sur la table -> {}", i, kDown));
        ctx.r3.u64 = 1;
        return;
      }
      if (g_state[i] == kNone && !(TopOn() && DeskState() != 1) && !AnyoneOn() && bd::mem::try_load<u32>(actor + kHolds) == 0xFFFFFFFFu &&
          NearDesk(actor, &tx, &tz, true)) {
        if (!Wwe12MotionReady(ctx, base, kClimb)) {
          Line(fmt::format("catcheur {} : LB pres de la table, motion {} pas encore lue (mod present ?)", i, kClimb));
        } else {
          const float x = LoadF(actor + kPlace), z = LoadF(actor + kPlace + 8);
          PPCContext c = ctx;
          c.r1.u64 = (ctx.r1.u32 - 512) & ~15u;
          c.r3.u64 = actor;
          c.f1.f64 = std::atan2(-(tx - x), -(tz - z));  // (an actor faces (-sin h, -cos h): measured for the I Quit)
          __imp__sub_821CFB58(c, base);
          Play(ctx, base, actor, kClimb, 0);
          g_state[i] = kClimbing;
          Started(i);
          AimTop(i, x, z);
          Line(fmt::format("catcheur {} : LB pres de la table (x {:.1f} z {:.1f}, objet {}) -> {}", i, x, z, kind, kClimb));
          ctx.r3.u64 = 1;
          return;
        }
      }
    }
  }
  __imp__sub_8229ED00(ctx, base);
}

// A grapple's special cases (r3 the attacker, r4 the one he grapples; 0 = handled, 1 = go on): WWE '12's
// sub_8228A7D8 = WWE '13's sub_825F7A20 without its "on the announcers' table" part (A3, read 2026-12-14). Ours: the
// attacker on the floor, the other standing on the table (our state) -> knocked off (1410 / 1411 of WWE '13), and the
// grapple is over. Anything else, or the motions not there: the game's.
REX_EXTERN(__imp__sub_8228A7D8);
extern "C" REX_FUNC(sub_8228A7D8) {
  const u32 attacker = ctx.r3.u32, victim = ctx.r4.u32;
  const PPCContext in = ctx;
  __imp__sub_8228A7D8(ctx, base);
  if (ctx.r3.u32 != 1 || !REXCVAR_GET(wwe12_announcer_climb) || !REXCVAR_GET(wwe12_announcer_knockoff) ||
      !bd::mem::ready())
    return;
  const int vi = PlaceOf(victim), ai = PlaceOf(attacker);
  if (vi < 0 || g_state[vi] != kOnTable)
    return;
  const float ax = LoadF(attacker + kPlace), ay = LoadF(attacker + kPlace + 4), az = LoadF(attacker + kPlace + 8);
  const float vx = LoadF(victim + kPlace), vz = LoadF(victim + kPlace + 8);
  const u32 desk = Desk();
  const float dz = desk ? LoadF(desk + kPlace + 8) : -760.f;
  const bool ring_side = az > dz;
  const u32 fall = ring_side ? kFallRing : kFallCrowd;
  const bool floor = (ai < 0 || g_state[ai] == kNone) && ay > -30.f;
  const bool ready = floor && Wwe12MotionReady(in, base, fall);
  Line(fmt::format("prise depuis {} (x {:.1f} y {:.1f} z {:.1f}, cote {}) sur catcheur {} debout sur la table -> {}", ai,
                   ax, ay, az, ring_side ? "ring" : "public", vi,
                   !floor ? std::string("pas au sol : au jeu") : ready ? fmt::format("chute {}", fall)
                                                                       : fmt::format("motion {} pas prete : au jeu", fall)));
  if (!ready)
    return;
  PPCContext c = in;
  c.r1.u64 = (in.r1.u32 - 512) & ~15u;
  c.r3.u64 = victim;
  c.f1.f64 = std::atan2(-(ax - vx), -(az - vz));  // (facing the attacker)
  __imp__sub_821CFB58(c, base);
  Play(in, base, victim, fall, 0);
  g_state[vi] = kGettingDown;
  g_down_motion[vi] = fall;
  g_side[vi] = ring_side ? 1.f : -1.f;  // (if still up at its end: onto the floor on the attacker's side)
  Started(vi);
  ctx.r3.u64 = 0;
}

// ---- A4's study (dev, wwe12_dive_trace): a dive from the turnbuckle onto a man lying down, as the game does it ----
// (the user's word of 2026-12-14: X on the turnbuckle dives; the same X on the table should. Which motions, asked by
// which function - read statically, 13 functions test area 4 / 5 and start a two-man move: one dive seen in game
// settles it.) Lines "[plongeon]": every motion asked for a superstar while he, or the one he faces, is on a
// turnbuckle (+996 = 4 / 5) and for 3 s after, with the caller; the two-man starter sub_8221F9F8 the same.
namespace {
std::atomic<double> g_dive_t{0};
std::atomic<int> g_dive_lines{0};
bool DiveWatch(u32 actor) {
  if (!REXCVAR_GET(wwe12_dive_trace) || !bd::mem::ready() || PlaceOf(actor) < 0)
    return false;
  bool high = false;
  for (int i = 0; i < 8; ++i)
    if (const u32 a = bd::mem::try_load<u32>(kActors + u32(i) * 4)) {
      const u8 area = bd::mem::try_load<u8>(a + 996);
      high |= area == 4 || area == 5;
    }
  if (high)
    g_dive_t = Now();
  return Now() - g_dive_t.load() < 3.0 && g_dive_lines.fetch_add(1) < 600;
}
std::string Who(u32 a) {
  return fmt::format("catcheur {} (place {}, motion {}, y {:.1f})", PlaceOf(a), bd::mem::try_load<u8>(a + 996), Anim(a),
                     LoadF(a + kPlace + 4));
}
}  // namespace
void Wwe12DiveTraceMotion(const PPCContext &ctx) {
  if (DiveWatch(ctx.r3.u32))
    BD_INFO("[plongeon] motion {} sur {} (r5 {} r6 {}) demandee par {:08X}", ctx.r4.u32, Who(ctx.r3.u32), ctx.r5.u32,
            ctx.r6.u32, u32(ctx.lr));
}
REX_EXTERN(__imp__sub_8221F9F8);
extern "C" REX_FUNC(sub_8221F9F8) {
  if (DiveWatch(ctx.r3.u32))
    BD_INFO("[plongeon] prise a deux {} : {} sur {} (r6 {} r8 {}) demandee par {:08X}", ctx.r5.u32, Who(ctx.r3.u32),
            Who(ctx.r4.u32), ctx.r6.u32, ctx.r8.u32, u32(ctx.lr));
  __imp__sub_8221F9F8(ctx, base);
}
