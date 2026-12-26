// The Story Designer's (Create a Story) scenes WWE '13, 2K14 and 2K15 have and WWE '12 hasn't, from the player's own
// disc (2.0; the idea: Kaiko's SvR 2011 PC port, whose Story Designer takes scenes of other games; our code, from our
// own reading of the files: docs/etude_story_designer_univers.md). No voices: WWE '12's scenes have none, the player
// types the lines.
//
// The four games share the format. A scene N (4000-4999): its script /EVPx/N and its tracks /EVZx/N (WWE '12 pac\evt\
// RSC0-3.pac; WWE '13 / 2K14 WSD*.pac, 2K15 Universe*.pac), and in pac\menu\sas.pac SASE/DATA, a little-endian PACH:
// piece 0 the library (a category's {u8 number, u8 0, u16 count, u32 name, u32 description}, then its records: 24
// bytes in WWE '12, 40 later, the texts' numbers in the last 8), piece 3 the questions (44 bytes: 3 x {scene, 2 texts},
// a text, u16 scene, u16 mask), piece 6 where a scene is played (88 bytes, u16 scene first: the same in the four games).
// The scripts of WWE '13 and 2K14 are WWE '12's byte for byte but for a few flags (201 scenes compared, 2026-12-22);
// 2K15's have longer slots (Evp788To212). What WWE '12 doesn't know in the tracks' commands is taken out.
//
// The mod (type=scenes, private=1: made from a disc, never shared) holds, for the game (wwe12_story_scenes.cpp),
// scenes/list.txt:
//   scene N <record, 24 bytes in hex> <place, 88 bytes in hex>      (the texts' numbers are the source game's)
//   question N <row, 44 bytes in hex>
//   text T <UTF-8, "\n" a new line>
// and scenes/EVP_N.bin, scenes/EVZ_N.bin, scenes/SOBJ_M.bin (a prop WWE '12 hasn't).
#pragma once

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "belt12.h"
#include "entrance13.h"
#include "strings2k.h"

namespace scenes12 {

using svrfmt::Bytes;

// The scenes offered, by family (a question comes with its three answers): the Story Designer's, then the Universe's. Left out: the APA's (their office and seven
// props aren't in WWE '12) and the shows' openings (their arenas).
struct Family {
  std::vector<int> scenes;
  const char *name, *about;  // (our words: for the page, and for WWE 2K15, whose texts of these scenes are gone)
  int question = 0;          // the scene that asks
  const char *ask = "", *answers[3] = {"", "", ""};
};
inline const std::vector<Family> &Families() {
  static const std::vector<Family> kFamilies = {
      {{4071}, "Microphone Taunt", "One superstar taunts with a microphone."},
      {{4123}, "Brawl on the Ramp", "Two superstars start a fight during an entrance."},
      {{4125}, "Entrance Distraction, Ambush", "Distracted by an entrance, a superstar is attacked from behind."},
      {{4281}, "Entrance Distraction, Reversal", "A superstar on the attack is distracted by an entrance."},
      {{4168}, "Entrance Warning", "Two superstars are interrupted by an entrance."},
      {{4284}, "Entrance Warning, Attack", "Two superstars look at an entrance, a third one attacks."},
      {{4164}, "Unhappy Tag Partner", "A team wins, one of the partners leaves."},
      {{4165}, "Double Chair Shot", "Two superstars hit a third one with two chairs."},
      {{4166}, "Attack Reversed", "An attack after the match is reversed."},
      {{4167}, "Betrayed by the Group", "Two partners turn on the winner."},
      {{4282}, "Ringside Distraction", "Four superstars: a distraction, then a sneak attack."},
      {{4283}, "The Chair Trick", "An opponent is handed a chair, the superstar plays dead."},
      {{4662}, "Two Against One", "A superstar walks up to two others."},
      {{4670}, "Attack at the Door", "A superstar leaving a room is attacked, backstage."},
      {{4355, 4356, 4357, 4358}, "Handshake", "A handshake is offered: the player chooses.", 4355, "Shake hands or not?",
       {"Yes.", "Walk away.", "Attack."}},
      {{4370, 4371, 4372, 4373}, "Partners' Victory", "Two partners celebrate: the player chooses what comes next.", 4370,
       "Does the team hold?", {"Yes.", "The first one turns.", "The second one turns."}},
      {{4380, 4381, 4382, 4383}, "The Belt", "A belt is handed over: the player chooses.", 4380, "What about the belt?",
       {"Take it.", "Take it, then attack.", "Refuse it."}},
      {{4390, 4391, 4392, 4393}, "A Chair in the Ring", "A third superstar throws a chair in: the player chooses.", 4390,
       "What about the chair?", {"Attack.", "Refuse.", "Throw it back."}},
      // WWE '13's Universe mode scenes, made for any superstars (their use here: Kaiko's cutscene_port.py)
      {{5000}, "Attack from Behind 1", "One superstar jumps another from behind."},
      {{5001}, "Attack from Behind 3", "Two superstars jump two others."},
      {{5002}, "Third Man Attacked 1", "A third superstar is attacked and thrown into the ring."},
      {{5003}, "Third Man Attacked 3", "Two superstars throw two others into the ring, two more wait."},
      {{5004}, "First Strike 1", "A superstar starts the fight at once."},
      {{5005}, "Taking His Place 1", "A superstar pushes another aside and goes to the ring."},
      {{5006}, "Sent to the Ring", "A superstar is seen off by another one."},
      {{5007}, "Surprise Before the Match", "The second superstar attacks from behind."},
      {{5008}, "Unknown Partner", "A superstar calls a tag partner."},
      {{5009}, "Champion Attacked 1", "The champion is hit from behind."},
      {{5010}, "Champion Attacked 2", "The champion is beaten down from behind."},
      {{5011}, "Champion Attacked 3", "The champion is thrown into the ring, a third one waits."},
      {{5012}, "Champion Attacked 4", "A knee, then the champion is thrown into the ring."},
      {{5013}, "Taking His Place 2", "Two superstars take the place of two others."},
      {{5014}, "First Strike 2", "Two superstars start the fight against two others."},
      {{5015}, "Attack from Behind 2", "A single blow from behind."},
      {{5016}, "Third Man Attacked 2", "A third superstar meets the steel steps."},
      {{5017}, "Against the Odds", "A weak superstar walks to a ring where two wait."},
      {{5019}, "Attack from Behind 4", "A long beating from behind."},
      {{5020}, "Everybody Fights", "A dive onto two superstars."},
      {{5022}, "The Bodyguard", "A superstar calls another one to fight for them."},
      {{5200}, "Watching from Above", "A superstar makes another kneel and watches."},
      {{5201}, "Best Seat", "One superstar shows a ticket."},
      {{5202}, "Guest at the Desk", "A superstar joins the commentary."},
      {{5203}, "Late Manager", "A knee, then into the ring where a third one waits."},
      {{5204}, "Good Partners", "Two partners high-five."},
      {{5205}, "New Rules 1", "Two superstars accept a new match rule."},
      {{5206}, "New Rules 2", "Three superstars accept a new match rule."},
      {{5207}, "New Rules 3", "Four superstars accept a new match rule."},
      {{5208}, "Cashing In", "A superstar cashes in a briefcase."},
      {{5209}, "False Handshake", "A handshake, then a kick."},
      {{5210}, "Divas Fight", "Five in the ring, two Divas start a fight."},
      {{5211}, "Wrong Target", "A cheap shot hits the wrong superstar."},
      {{5212}, "Brass Knuckles", "A blow the referee doesn't see."},
      {{5213}, "Referee Driven Off", "A superstar chases the referee away."},
      {{5400}, "Match Abandoned", "A superstar refuses to fight and leaves."},
      {{5401}, "Words with a Guest", "A superstar challenges a seated one."},
      {{5402}, "Common Enemy", "Two superstars agree to attack a third."},
      {{5403}, "Managers Sent Out 2", "The referee sends two brawlers out."},
      {{5404}, "No Tag", "A partner refuses the tag and leaves."},
      {{5405}, "Friend Betrayed 1", "A superstar hits a tag partner and leaves."},
      {{5406}, "Two Driven Off", "A superstar drives two others off."},
      {{5407}, "Friend Betrayed 2", "A superstar who came to help is attacked."},
      {{5408}, "Managers Sent Out 1", "The referee sends one superstar out."},
      {{5409}, "Managers Sent Out 3", "The referee sends two arguing superstars out."},
      {{5410}, "Counterattack", "A superstar drives two others off."},
      {{5411}, "Hard Blow", "A challenge is answered by a blow."},
      {{5412}, "Plan Failed", "A superstar throws the referee."},
      {{5413}, "Slow Count", "The referee is woken up for a count that is stolen."},
      {{5414}, "Taken Away", "Two superstars take a third one away."},
      {{5600}, "Making Sure", "A beating after the match."},
      {{5601}, "Chair Attack 1", "One superstar hits another with a chair."},
      {{5602}, "Chair Attack 3", "Two superstars hit two others with chairs."},
      {{5603}, "Chair Attack 2", "Two superstars hit a third with chairs."},
      {{5604}, "Anger", "A superstar complains and leaves."},
      {{5605}, "A Fair Handshake", "Two superstars shake hands."},
      {{5606}, "Handshake Refused", "A handshake is refused."},
      {{5608}, "Double Cheap Shot", "Two superstars surprise two others."},
      {{5609}, "Steel Pipe", "A blow with a steel pipe."},
      {{5611}, "New Champion 1", "A superstar celebrates the new champion."},
      {{5612}, "New Champion 2", "A Diva celebrates the new champion."},
      {{5613}, "New Champion 3", "Two superstars celebrate the new champion."},
      {{5614}, "Buried", "A superstar is chokeslammed."},
      {{5615}, "Double Finisher", "Two superstars hit two others with finishers."},
      {{5616}, "Double Chokeslam", "Two chokeslams, then a taunt."},
      {{5618}, "Partner Turns", "A partner attacks the other."},
      {{5619}, "Manager Turns", "A manager attacks a superstar."},
      {{5620}, "No Mercy", "A superstar on a stretcher is attacked."},
      {{5621}, "Playing Hurt", "A false injury, then a low blow."},
      {{5622}, "Diva Turns", "A Diva gives a low blow."},
      {{5623}, "Arm in Arm", "A superstar leaves with a Diva."},
      {{5624}, "Saved 1", "A third superstar stops a chair attack."},
      {{5625}, "Good Loser", "The loser congratulates the winner."},
      {{5626}, "Proud Manager 1", "A manager congratulates a superstar."},
      {{5627}, "Proud Manager 2", "A manager congratulates two superstars."},
      {{5628}, "Low Blow for an Answer", "A handshake is answered by a low blow."},
      {{5629}, "Saved 2", "Two chair attackers are stopped."},
      {{5630}, "Three on One", "Three superstars beat a fourth."},
      {{5631}, "Saved 3", "Three attackers are driven off by two superstars."},
      {{5632}, "Alone Against Two", "A superstar drives two others off."},
      {{5633}, "Belt Shot 1", "A blow with a belt."},
      {{5634}, "Belt Shot 2", "Two superstars hit two others with belts."},
      {{5635}, "Staredown", "A taunt ends in a staredown."},
      {{5637}, "New Rivals 3", "Three superstars challenge one."},
      {{5638}, "New Rivals 2", "Two superstars challenge one."},
      {{5639}, "New Rival 1", "A superstar challenges another."},
      {{5640}, "War Declared 3", "Three superstars declare war on one."},
      {{5641}, "War Declared 2", "Two superstars declare war on one."},
      {{5642}, "War Declared 1", "A superstar declares war on another."},
      {{5643}, "Next Opponent", "A superstar calls out the next opponent."},
      {{5644}, "New Ally", "A superstar joins two others."},
      {{5645}, "Mine to Beat", "A superstar stops an attack to finish the job."},
      {{5646}, "Held Back", "Four superstars hold two brawlers back."},
      {{5647}, "The Return", "A superstar comes back to stop a chair attack."},
      {{5649}, "Team Again 1", "A superstar throws one out and joins a third."},
      {{5650}, "Team Again 2", "A handshake, then a taunt in the corner."},
      {{5651}, "Applause 3", "Three superstars clap for the winner."},
      {{5652}, "Applause 2", "Two superstars clap for the winner."},
      {{5653}, "Applause 1", "A superstar claps for the winner."},
      {{5655}, "Belt Against the Champion", "The champion is attacked with a belt."},
      {{5656}, "Kick in the Face", "A superstar is kicked in the face."},
      {{5657}, "Give Me That Chair", "A superstar takes the chair to strike."},
      {{5658}, "Finisher from Behind", "A finisher on a superstar who looks away."},
      {{5660}, "Happy to Leave", "A superstar leaves happy, two stay."},
      {{5661}, "Stomping", "One is driven off, another is stomped."}};
  return kFamilies;
}

// The number a scene has in WWE '12, whose stories only take 4000 to 4999: the Universe scenes (5000 on) from 4700 on, in
// the order of their numbers. Never changed: the saved stories keep it.
inline int Number12(int scene) {
  if (scene < 5000)
    return scene;
  int at = 0;
  for (const auto &f : Families())
    if (f.scenes[0] >= 5000 && f.scenes[0] < scene)
      ++at;
  return 4700 + at;
}

// Scenes the source lists before or after the match, where somebody is attacked: in ATTACK, where players look for them
// (Kaiko's list, cutscene_port.py, MIT).
inline bool IsAttack(int n) {
  static const std::set<int> kOnes = {4123, 5007, 5019, 5020, 5608, 4125, 4165, 4166, 4167, 4281, 4284, 5609, 5614, 5616,
                                      5624, 5645, 5646, 5647, 5655, 5656, 5657, 5658, 5661};
  return kOnes.count(n) || (n >= 5000 && n <= 5005) || (n >= 5009 && n <= 5016) || (n >= 5209 && n <= 5212) ||
         (n >= 5600 && n <= 5603) || (n >= 5618 && n <= 5622) || (n >= 5628 && n <= 5634);
}

namespace detail {

inline uint16_t Le16(const Bytes &b, size_t o) { return o + 2 <= b.size() ? uint16_t(b[o] | b[o + 1] << 8) : uint16_t(0); }
inline uint32_t Le32(const Bytes &b, size_t o) {
  return o + 4 <= b.size() ? uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24 : 0u;
}

// The library's pieces (sas.pac SASE/DATA), {} when there is none.
inline std::map<uint32_t, Bytes> Pieces(const disc::GameDisc &g) {
  std::map<uint32_t, Bytes> out;
  svrfmt::Archive a;
  if (!entrance13::detail::OpenPac(g, "pac/menu/sas.pac", a))
    return out;
  for (auto &k : a.root.kids) {
    if (k.group.rfind("SASE", 0) != 0)
      continue;
    const Bytes b = svrfmt::Unpack(svrfmt::ArchiveData(k));
    const uint32_t n = Le32(b, 4);
    if (b.size() < 8 || memcmp(b.data(), "PACH", 4) || n > 64)
      continue;
    const size_t base = 8 + 12 * size_t(n);
    for (uint32_t i = 0; i < n; ++i) {
      const size_t at = base + Le32(b, 8 + 12 * i + 4), size = Le32(b, 8 + 12 * i + 8);
      if (at <= b.size() && size <= b.size() - at)
        out[Le32(b, 8 + 12 * i)] = Bytes(b.begin() + long(at), b.begin() + long(at + size));
    }
  }
  return out;
}

// The commands WWE '12's scenes and entrances have (its 4 games' census, 2026-12-22).
inline bool Knows(int id) {
  static const std::set<int> kKnown = {1,   2,   3,   4,   6,   8,   13,  29,  30,  31,  51,  52,  87,  88,  114, 115,
                                       130, 131, 148, 149, 161, 164, 165, 166, 167, 168, 169, 179, 180, 192, 193, 194,
                                       195, 196, 198, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 212, 213,
                                       214, 215, 217, 218, 219, 220, 221, 225, 254, 256, 289, 290, 304, 305, 306, 307};
  return kKnown.count(id) != 0;
}

// The commands WWE '12 doesn't know taken out of a track bank; a sound number past 65535 too (4373 has one, 1320000).
// Returns how many, -1 when a block can't be read.
inline int KnownCommands(Bytes &evz) {
  std::vector<svrfmt::PachEntry> leaves;
  if (!svrfmt::PachRead(evz, leaves))
    return -1;
  int out = 0;
  for (auto &e : leaves) {
    Bytes l = svrfmt::Unpack(e.data);
    if (l.size() < 0x70)
      continue;
    face12::detail::Rec r;
    if (!face12::detail::Split(l, r))
      continue;  // (an empty record: no block)
    int here = 0;
    for (auto &[name, b] : r.blocks) {
      std::vector<belt12::detail::Ev> evs;
      size_t at = 0, end = 0;
      if (!belt12::detail::ReadYat2(b, evs, at, end))
        continue;
      int gone = 0;
      for (auto &ev : evs) {
        const size_t before = ev.cmds.size();
        ev.cmds.erase(std::remove_if(ev.cmds.begin(), ev.cmds.end(),
                                     [](const auto &c) { return !Knows(c.id) || (c.id == 4 && Le32(c.data, 0) > 65535); }),
                      ev.cmds.end());
        gone += int(before - ev.cmds.size());
      }
      if (!gone)
        continue;
      evs.erase(std::remove_if(evs.begin(), evs.end(), [](const auto &ev) { return ev.cmds.empty(); }), evs.end());
      Bytes nb(b.begin(), b.begin() + long(at));
      const Bytes y = belt12::detail::WriteYat2(evs);
      nb.insert(nb.end(), y.begin(), y.end());
      nb.insert(nb.end(), b.begin() + long(end), b.end());
      b = std::move(nb);
      here += gone;
    }
    if (here)
      e.data = face12::detail::Join(r), out += here;
  }
  if (out)
    evz = svrfmt::PachWrite(leaves);
  return out;
}

// Where a question's tail is in a script (header +0x1C: {u16, u16 1, u32 records}, one record {u16 10, u16 0, u32
// frame, u16 frames, u16 5, u32 items}): its frame and length. False when there is none.
inline bool QuestionOf(const Bytes &evp, uint32_t &frame, uint32_t &frames) {
  using entrance13::detail::Be32;
  if (evp.size() < 0x50)
    return false;
  const uint32_t own = Be32(evp, 0x1C);
  if (!own || own + 16 > evp.size())
    return false;
  const uint32_t first = Be32(evp, 8 + own + 4) + 8;
  if (first + 16 > evp.size() || (Be32(evp, first) >> 16) != 10)
    return false;
  frame = Be32(evp, first + 4), frames = Be32(evp, first + 8) >> 16;
  return true;
}

// WWE '12's question tail (its 4300: a type-10 record of 5 items of kind 2: 12, 1, 1, 2, 3) added to a script without.
inline bool AddQuestion(Bytes &evp, uint32_t number, uint32_t frame, uint32_t frames) {
  using entrance13::detail::Be32;
  using yanm::ik::detail::Put16;
  using yanm::ik::detail::Put32;
  if (evp.size() < 0x50 || memcmp(evp.data(), "0FOP", 4) || Be32(evp, 0x1C) != 0)
    return false;
  const uint32_t t = Be32(evp, 4);
  if (t % 4 || 8 + size_t(t) + 8 > evp.size() || memcmp(&evp[8 + t], "POF0", 4))
    return false;
  std::vector<uint32_t> pof = yanm::ik::detail::PofRead(evp, 8 + t + 8, Be32(evp, 8 + t + 4));
  const Bytes rest(evp.begin() + long(8 + t + 8 + Be32(evp, 8 + t + 4)), evp.end());
  evp.resize(8 + t);
  static constexpr uint32_t kValues[5] = {12, 1, 1, 2, 3};
  const uint32_t items = 0x18, values = items + 5 * 8, size = (values + 5 * 4 + 15) / 16 * 16;
  Bytes tail(size, 0);
  Put16(tail, 0, uint16_t(number)), Put16(tail, 2, 1), Put32(tail, 4, t + 8);
  Put16(tail, 8, 10), Put32(tail, 0xC, frame), Put32(tail, 0x10, frames << 16 | 5), Put32(tail, 0x14, t + items);
  for (uint32_t i = 0; i < 5; ++i)
    Put32(tail, items + 8 * i, 0x02000000), Put32(tail, items + 8 * i + 4, t + values + 4 * i),
        Put32(tail, values + 4 * i, kValues[i]), pof.push_back(t + items + 8 * i + 4);
  evp.insert(evp.end(), tail.begin(), tail.end());
  Put32(evp, 0x18, 0x10000), Put32(evp, 0x1C, t);
  pof.push_back(0x1C - 8), pof.push_back(t + 4), pof.push_back(t + 0x14);
  std::sort(pof.begin(), pof.end());
  pof.erase(std::unique(pof.begin(), pof.end()), pof.end());
  Put32(evp, 4, t + size), Put32(evp, 0xC, t + size);
  const Bytes pb = yanm::ik::detail::PofWrite(pof);
  evp.insert(evp.end(), {'P', 'O', 'F', '0'});
  for (int i = 0; i < 4; ++i)
    evp.push_back(uint8_t(uint32_t(pb.size()) >> (24 - 8 * i)));
  evp.insert(evp.end(), pb.begin(), pb.end());
  evp.insert(evp.end(), rest.begin(), rest.end());
  return true;
}

// A script as WWE '12's: 2K15's slots made shorter, the number of slots and the question kept.
inline void Script12(Bytes &evp, int number) {
  using entrance13::detail::Be32;
  uint32_t frame = 0, frames = 0;
  const bool asks = QuestionOf(evp, frame, frames);
  const Bytes was = evp;
  if (!entrance13::Evp788To212(evp))
    return;
  // (Evp788To212 pads short scripts to 6 slots for the entrances: a scene keeps its own count)
  const uint32_t n = Be32(evp, 0x40) & 0xFFFF, from = Be32(was, 0x48) + 8, to = Be32(evp, 0x48) + 8;
  for (uint32_t i = 0; i < n; ++i)
    yanm::ik::detail::Put32(evp, to + 32 * i + 24, Be32(was, from + 32 * i + 24));
  if (asks)
    AddQuestion(evp, uint32_t(number), frame, frames);
}

inline std::string Hex(const Bytes &b) {
  std::string s;
  char h[4];
  for (uint8_t c : b)
    snprintf(h, sizeof(h), "%02x", c), s += h;
  return s;
}

}  // namespace detail

struct Scene {
  int number = 0;
  Bytes record;  // 24 bytes, WWE '12's (its texts' numbers: the source game's)
  Bytes place;   // 88 bytes
  std::string name, about;
};

// What a disc has of the scenes above (its library and texts; the scenes themselves are read by Make).
struct Library {
  std::map<int, Scene> scenes;
  std::map<int, Bytes> questions;  // the scene that asks -> its row (44 bytes)
  std::map<uint32_t, std::string> texts;
};

inline bool ReadLibrary(const disc::GameDisc &g, Library &out) {
  using detail::Le16;
  using detail::Le32;
  out = {};
  auto pieces = detail::Pieces(g);
  const Bytes &lib = pieces[0], &ask = pieces[3], &places = pieces[6];
  std::set<int> want;
  for (const auto &f : Families())
    want.insert(f.scenes.begin(), f.scenes.end());
  const uint32_t cats = Le32(lib, 0);
  if (cats < 17 || cats > 18)
    return false;
  // (2K14 has a category of its own at 6: the later ones are one further than WWE '12's; told by scene 4200's,
  // GM: 7 in WWE '12, 8 in 2K14)
  size_t at = 4;
  std::map<int, Bytes> records;
  std::map<int, int> cat_of;
  for (uint32_t c = 0; c < cats && at + 12 <= lib.size(); ++c) {
    const uint32_t count = Le16(lib, at + 2);
    at += 12;
    for (uint32_t i = 0; i < count && at + 40 <= lib.size(); ++i, at += 40) {
      const int n = Le16(lib, at + 12);
      records.emplace(n, Bytes(lib.begin() + long(at), lib.begin() + long(at + 40)));
      cat_of.emplace(n, int(lib[at]));
    }
  }
  if (at != lib.size() || !cat_of.count(4200))
    return false;
  const auto strings = strings2k::Strings(g, 1);
  // (2K15's library still lists these scenes, but their texts are gone or their numbers are other texts': ours then,
  // under numbers of our own; told by the description, "CAST:2 ..." in the others)
  auto own = [&](Bytes &b, size_t at, uint32_t id, const std::string &t) {
    for (int i = 0; i < 4; ++i)
      b[at + size_t(i)] = uint8_t(id >> (8 * i));
    out.texts[id] = t;
  };
  auto text = [&](uint32_t id) {
    const auto it = strings.find(id);
    const std::string t = it == strings.end() ? std::string() : it->second;
    if (!t.empty())
      out.texts[id] = t;
    return t;
  };
  for (int n : want) {
    const auto r = records.find(n);
    if (r == records.end())
      continue;
    Scene s;
    s.number = n;
    s.record.assign(r->second.begin(), r->second.begin() + 16);
    s.record.insert(s.record.end(), r->second.begin() + 32, r->second.begin() + 40);
    if (cat_of[4200] == 8 && s.record[0] > 6)  // (2K14)
      --s.record[0];
    if (s.record[0] > 16)
      continue;
    s.record[8] &= 0x1F;
    if (IsAttack(n))
      s.record[0] = 0;
    const auto about = strings.find(Le32(s.record, 20));
    if (about != strings.end() && about->second.rfind("CAST:", 0) == 0) {
      s.name = text(Le32(s.record, 16)), s.about = text(Le32(s.record, 20));
    } else {
      for (const auto &f : Families())
        for (size_t i = 0; i < f.scenes.size(); ++i)
          if (f.scenes[i] == n)
            s.name = f.name + (i ? " (" + std::to_string(i) + ")" : std::string()), s.about = f.about;
      own(s.record, 16, 100000 + uint32_t(n), s.name), own(s.record, 20, 110000 + uint32_t(n), s.about);
    }
    for (size_t p = 0; p + 88 <= places.size(); p += 88)
      if (Le16(places, p) == n)
        s.place.assign(places.begin() + long(p), places.begin() + long(p + 88));
    if (!s.name.empty() && !s.place.empty())
      out.scenes[n] = std::move(s);
  }
  for (size_t q = 8; q + 44 <= ask.size(); q += 44) {
    Bytes row(ask.begin() + long(q), ask.begin() + long(q + 44));
    const int n = Le16(row, 40);
    if (!want.count(n))
      continue;
    row[43] &= 0x1F;  // (the mask: 14 bits there, 13 in WWE '12)
    const auto asked = out.scenes.find(n);
    if (asked != out.scenes.end() && Le32(asked->second.record, 20) >= 110000) {
      for (const auto &f : Families())
        if (f.question == n) {
          own(row, 36, 120000 + uint32_t(n), f.ask);
          for (int k = 0; k < 3; ++k)
            for (int j = 1; j < 3; ++j)
              own(row, size_t(12 * k + 4 * j), 130000 + uint32_t(n + k), f.answers[k]);
        }
    } else {
      for (int k = 0; k < 3; ++k)
        text(Le32(row, size_t(12 * k + 4))), text(Le32(row, size_t(12 * k + 8)));
      text(Le32(row, 36));
    }
    out.questions[n] = std::move(row);
  }
  // A family is whole or left out.
  for (const auto &f : Families()) {
    bool whole = !f.question || out.questions.count(f.question);
    for (int n : f.scenes)
      whole = whole && out.scenes.count(n);
    if (!whole)
      for (int n : f.scenes)
        out.scenes.erase(n), out.questions.erase(n);
  }
  return !out.scenes.empty();
}

struct Pack {
  std::vector<std::pair<std::string, Bytes>> files;  // "scenes/..."
  std::vector<int> made, failed;
  std::vector<uint32_t> props;  // brought (WWE '12 hasn't them)
  int commands = 0;             // taken out
};

// The chosen scenes for WWE '12.
inline Pack Make(const disc::GameDisc &src, const disc::GameDisc &w12, const Library &lib, const std::set<int> &chosen) {
  Pack out;
  std::map<int, std::vector<entrance13::Part>> parts;
  for (const auto &f : src.List("pac/evt")) {
    std::string low = f;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (low.rfind("wsd", 0) != 0 && low.rfind("universe", 0) != 0)
      continue;
    svrfmt::Archive a;
    if (!entrance13::detail::OpenPac(src, "pac/evt/" + f, a))
      continue;
    for (auto &k : a.root.kids) {
      const int n = atoi(k.name.c_str());
      const std::string kind = k.group.substr(0, 3);
      if (!chosen.count(n) || (kind != "EVP" && kind != "EVZ"))
        continue;
      auto &have = parts[n];
      if (std::any_of(have.begin(), have.end(), [&](const auto &p) { return p.kind == kind; }))
        continue;
      have.push_back({n, kind, svrfmt::Unpack(svrfmt::ArchiveData(k))});
    }
  }
  std::string list;
  std::set<uint32_t> texts, props;
  for (int n : chosen) {
    const int to = Number12(n);
    const auto s = lib.scenes.find(n);
    auto &p = parts[n];
    bool ok = s != lib.scenes.end() && p.size() == 2;
    if (ok) {
      for (auto &x : p)
        if (x.kind == "EVP") {
          detail::Script12(x.data, n);
          if (x.data.size() > 0x22)  // (the script's own number)
            yanm::ik::detail::Put16(x.data, 0x20, uint16_t(to));
        } else {
          entrance13::Tracks12(x.data);
          entrance13::NameTracks12(x.data);
          yanm::ik::BakeEntranceTracks(x.data);
          const int gone = detail::KnownCommands(x.data);
          ok = ok && gone >= 0;
          out.commands += (std::max)(gone, 0);
        }
      entrance13::FillTracks(p);
    }
    if (!ok) {
      out.failed.push_back(n);
      continue;
    }
    for (auto &o : entrance13::Objects(src, w12, p))
      if (props.insert(uint32_t(o.number)).second)
        out.files.push_back({"scenes/SOBJ_" + std::to_string(o.number) + ".bin", std::move(o.data)});
    for (auto &x : p)
      out.files.push_back({"scenes/" + x.kind + "_" + std::to_string(to) + ".bin", std::move(x.data)});
    Bytes record = s->second.record, place = s->second.place;
    record[12] = place[0] = uint8_t(to), record[13] = place[1] = uint8_t(to >> 8);
    list += "scene " + std::to_string(to) + " " + detail::Hex(record) + " " + detail::Hex(place) + "\n";
    texts.insert(detail::Le32(s->second.record, 16)), texts.insert(detail::Le32(s->second.record, 20));
    if (const auto q = lib.questions.find(n); q != lib.questions.end()) {
      list += "question " + std::to_string(n) + " " + detail::Hex(q->second) + "\n";
      for (int k = 0; k < 3; ++k)
        for (int j = 1; j < 3; ++j)
          texts.insert(detail::Le32(q->second, size_t(12 * k + 4 * j)));
      texts.insert(detail::Le32(q->second, 36));
    }
    out.made.push_back(n);
  }
  for (uint32_t t : texts)
    if (const auto it = lib.texts.find(t); it != lib.texts.end()) {
      std::string line;
      for (char c : it->second)
        line += c == '\n' ? std::string("\\n") : c == '\r' ? std::string() : std::string(1, c);
      list += "text " + std::to_string(t) + " " + line + "\n";
    }
  out.props.assign(props.begin(), props.end());
  out.files.insert(out.files.begin(), {"scenes/list.txt", Bytes(list.begin(), list.end())});
  return out;
}

}  // namespace scenes12
