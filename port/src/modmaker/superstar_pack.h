// Added superstars: the DLC pack the game makes of the superstar mods at startup (docs/mod_maker.md, "Ajouter des
// catcheurs"; src/native/wwe12_superstar_mods.cpp). The game already adds superstars through its DLC packs, each
// filling one of its 373 superstar records (pac\ch\chEtc.pac: 0-49 created, 50-99 DLC slots, 100-372 disc): a pack
// with a higher number than the installed ones brings its own copy of chEtc.pac and DLC.pac, the superstars' models
// and portraits, a list of its files (info/catalog.dlc) and directories of their entries (info/catalog_hd/sd.arc).
// Each added superstar takes a free slot (a "DLC 36" or blank "0" record) and gets:
//  - its record: its base superstar's (ratings, style...) with its own number (+0x2C, +0xF8, +0x102) and name (+0x2E,
//    +0x72, +0xB6), the slot's own four codes (+0xF0, = CHAR/DSBD), a "person" number nobody uses (+0x100: the
//    select screen shows one tile per person, alternate costumes share their superstar's: copies of Batista hid
//    each other) and the DLC flag (+0x11F: the select screen's DLC tile, whatever the base);
//  - its base's moves (CHAR/PRO);
//  - its model (a chNNN.pac, its attires "000NNNAA" renamed to the slot) and its portraits (SSFA/B/C: its own, else
//    the base's);
//  - its own entrance video if it has one (movies\titantron\NNN.bik, listed in the catalog without a directory, as
//    the game's packs do; the game plays it in place of its base's: wwe12_superstar_mods.cpp);
//  - its moves WWE '12 hasn't (a WWE '13 superstar's, the Mod Maker's newmoves13.h), added as the game's own packs 3
//    and 4 add moves: their records in a copy of misc.pac (MOVS/WAZE: 160-byte records in name order after a 0x430
//    header whose u16 at +4 counts them and at 0x08 + 2k counts those with category bit k set), their motions in
//    m_dlcNN.pac ZMOT/CA(NN + 6, at least CA11; the game loads every CA00..CA19) (CA09 and CA10 in packs 3 and 4: a top id, then pairs of children, light and full
//    records, by motion number); moves the latest misc.pac has already (an installed DLC's) are left out;
//  - a line in the pack's catalog and in its superstar list (DLC.pac IGST/VOL<pack>: codes "lettre + U" that follow
//    the installed packs', the next serial numbers).
// A superstar the game has can get another one's moves, entrance and theme (a moves mod, the Mod Maker's MOVES &
// ENTRANCES page, 2026-11-03): his CHAR / PRO record in the pack's copy of chEtc.pac, the newest one the game reads
// (Moveset below); his added moves and theme go into the pack as an added superstar's. The pack is made for such mods
// alone too (no line in the lists then).
// Nothing of the game's goes into a mod: the pack is made from the player's own files.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "m3_params.h"
#include "svrfmt/archive.h"
#include "svrfmt/pac.h"
#include "svrfmt/texture.h"
#include "wwise.h"
#include "zmvm_add.h"

namespace superstar_pack {

using svrfmt::ArcNode;
using svrfmt::Bytes;

// A move to add (newmoves13.h): its number (as CHAR / PRO holds it), its WAZE record, its motion's two records.
struct NewMove {
  int number = 0;
  Bytes waze, low, high;
  Bytes magg;  // its two RGRP/MAGG records (children 10 and 11 of DLC.pac's, 104 bytes each), else empty
  Bytes mvmot;  // its preview script for the moveset editor (pac\menu\mvMot.pac, text; superstar\moves\<number>.mvmot)
  Bytes m3;    // its motion's m3.pac rows (m3_params row set, superstar\moves\<number>.m3), else empty
};

struct Star {
  std::string key;   // the mod's folder name
  std::string name;  // shown in the game (Latin-1 is written; UTF-8 is converted)
  int base = 0;      // the superstar it starts from (record, moves, portraits)
  int slot = 0;      // its number in the game
  Bytes model;       // a chNNN.pac (EPK8, "EMD " entries "000NNNAA"): the mod's or the base's
  Bytes movie;       // its own entrance video (Bink 320 x 320: titantron on top, minitron below), else empty
  int movie_number = 0;  // ... as movies\titantron\<number>.bik (a number no other video has)
  // Its own attributes (0-100, the record's +4..+15, again at +16..+27: STRIKE POWER, GRAPPLE POWER, SUBMISSION,
  // STRIKE DEFENSE, GRAPPLE DEFENSE, SPEED, AGILITY, ADRENALINE, RECOVERY, DURABILITY, CHARISMA, TAG TEAM, the game's
  // own names in that order), else empty (the base's).
  std::vector<uint8_t> attributes;
  // Bytes of its CHAR / DAT record set by the mod (record=OFF:HEX,...: offset in the record, hex bytes), after
  // everything else: the Mod Maker's superstar settings (size, abilities...).
  std::vector<std::pair<int, Bytes>> record;
  // Its own moves over its base's (CHAR / PRO byte offset, move number, big-endian there: the Mod Maker's
  // moveset_port.h), else empty.
  std::vector<std::pair<int, int>> moves;
  // Another superstar's entrance (CHAR / PRO +0x1D4..+0x1DE, again at +0x1E0..+0x1EA: music, video and entrance
  // numbers, two more, 16-bit little-endian), else 0: the base's.
  int entrance = 0;
  // Its own entrance (a WWE '13 one the game serves under that number: wwe12_arena_pages.cpp), else 0: CHAR / PRO
  // +0x1D8 and +0x1E4, the entrance number of both blocks (music, video, entrance).
  int own_entrance = 0;
  // Its champion's entrance (entrance_champ=, served as its own: CHAR / PRO +0x1DA / +0x1DC and +0x1E6 / +0x1E8, the
  // block's two champion numbers), else 0: its own entrance there too.
  int champ_entrance = 0;
  // Its own entrance theme (superstar/theme.wem, or superstar/entrance/MUS_<n>.bin: Wwise PCM or Vorbis made by the Mod Maker
  // from its game's theme, theme_source.h), else empty: played as its music number (MusicNumber: CHAR / PRO +0x1D4
  // and +0x1E0) from the pack's sound\DLC_NN.pck (wwise.h).
  Bytes theme;
  // Its moves WWE '12 hasn't (added to the pack: misc.pac records, m_dlcNN.pac motions), else empty.
  std::vector<NewMove> new_moves;
  // Its own portraits, else empty (the base's): [0 SD / 1 HD][SSFA, SSFB, SSFC], DDS as the game's (DXT5; HD 512 x 512,
  // 512 x 512, 256 x 256; SD 512 x 256, 512 x 256, 256 x 256: WWE '13's are the same).
  Bytes portraits[2][3];
  // Its attires 2-4's own pictures (superstar/SSFx_HD_2.dds ... _4.dds), else empty: the select screen asks
  // SSFx "ANNN" for attire A + 1.
  Bytes attire_portraits[3][2][3];
};

// An attire mod's attire (attire_mod.h): put into our pack as the game's superstar's own entry, so the pack's
// directory (newer than the disc's) gives it: an attire replaced, or one more (2026-10-26: a superstar file of the
// disc rebuilt and served whole kept the disc's directory: an added attire wasn't offered).
struct Attire {
  std::string key;    // the mod's folder name
  int superstar = 0;  // a superstar of the game (his file pac/ch/chNNN.pac)
  std::string entry;  // "000NNNAK"
  Bytes file;         // attire/attire.pac: a superstar file holding only that attire
  // One the superstar hasn't (a new attire): listed as a DLC attire too (the select screen offers a superstar's attires
  // from those lists, not from his file: an added one in the file alone wasn't offered, 2026-10-26). The lists' rows
  // (DLC.pac IGST/VOL, info/catalog.dlc) of the game's DLC attires (The Miz, Hawk, Animal): kind 2, the superstar,
  // the attire's index (0-3).
  bool added = false;
  // Its entrance outfit only (manifest outfit_only=1, the Mod Maker's "Entrance outfit of this attire"): its file's
  // attire is the one as it was made, put in only as a fallback by older games; here it's left to the other mods.
  bool outfit_only = false;
  // Its own name on the select screen (empty: the game's), under text number label_id (set by the game: a number no
  // string.pac table has, answered by its text lookup hook) and its own render (SSFA / SSFB / SSFC "ANNN": attire index
  // A, superstar NNN; [0 SD / 1 HD][SSFA, SSFB, SSFC], DXT5 as the game's; empty: none).
  std::string label;
  uint32_t label_id = 0;
  Bytes render[2][3];
};

// A media mod's portraits for a superstar the game has (type=media, media/portraits/NNN/SSFA_HD.dds ...): in our pack's
// DLC_HD / DLC_SD pacs under his own number, found before the disc's (menu\menuHD.pac, DLC_HD.pac).
struct MediaPortraits {
  std::string key;    // the mod's folder name
  int superstar = 0;  // a superstar of the game
  Bytes dds[2][3];    // [0 SD / 1 HD][SSFA, SSFB, SSFC], DDS as the game's; empty = the game's own
};

// A crowd sign (type=signs, signs/NNN_K.dds: superstar NNN, sign K 1-4): the crowd holds up a superstar's signs while
// he's in the match. The game keeps them in pac\audience.pac AUDE/BORD, a PACH of texture bundles (one 128 x 64 DXT1
// picture "no01" each) whose child ids are superstar x 10 + K (1611-1614: Randy Orton's). Our pack brings that entry
// again with the signs replaced or added (its directory comes before the disc's), and the added superstars get their
// bases' signs.
struct Sign {
  std::string key;  // the mod's folder name
  int id = 0;       // superstar x 10 + K
  Bytes dds;        // 128 x 64 DXT1, as the game's
};

// A main menu background (type=background, backgrounds/NN/menu.dds, title.dds): the main menu shows MnLayHD.pac MLYE/EM00
// (EL00 in some regions), a layout whose pictures are the superstar beside the menu (ortontex02, 1024 x 1024, cut out)
// and on the title screen (ortontex01, 512 x 1024). The menu layouts are read whole at startup, not through the packs'
// directories (EM01 in our pack: a black screen, 2026-10-26): one background is drawn at each start and EM00 / EL00's
// pictures replaced in a copy of MnLayHD.pac / MnLaySD.pac, in their own format and size, so every entry keeps its
// place (src/native/wwe12_superstar_mods.cpp serves it).
struct Background {
  std::string key;  // the mod's folder name
  Bytes menu;       // DDS for ortontex02 (the main menu)
  Bytes title;      // DDS for ortontex01 (the title screen), else empty (the game's)
};

// MnLayHD.pac / MnLaySD.pac with EM00 / EL00 wearing this background, false if the file couldn't keep its size.
inline bool DressMenu(Bytes &mnlay, const Background &bg) {
  svrfmt::Archive m;
  if (!svrfmt::ArchiveOpen(mnlay, m, nullptr))
    return false;
  bool any = false;
  for (auto &k : m.root.kids) {
    if (k.group != "MLYE" || (k.name != "EM00" && k.name != "EL00") || !svrfmt::ArchiveExpand(k))
      continue;
    for (auto &c : k.kids) {
      std::vector<svrfmt::BundleTexture> t;
      if (c.id != 7001 || !svrfmt::BundleRead(svrfmt::ArchiveData(c), t))
        continue;
      for (auto &x : t) {
        const Bytes &mine = x.name == "ortontex02" ? bg.menu : x.name == "ortontex01" ? bg.title : Bytes();
        svrfmt::Image img;
        svrfmt::DdsInfo want;
        if (mine.empty() || !svrfmt::DdsInfoOf(x.data, want) || !svrfmt::DdsDecode(mine, img))
          continue;
        if (img.w != want.w || img.h != want.h)
          img = svrfmt::Resize(img, want.w, want.h);
        x.data = svrfmt::DdsEncode(img, want.format, want.mips > 1);
      }
      svrfmt::ArchiveReplace(c, svrfmt::BundleWrite(t));
      any = true;
    }
    svrfmt::ArchiveTouch(k);
  }
  if (!any)
    return false;
  svrfmt::ArchiveTouch(m.root);
  const Bytes out = svrfmt::ArchiveSave(m);
  if (out.size() != mnlay.size())
    return false;
  mnlay = out;
  return true;
}

// A moves mod (type=moves): a superstar of the game (his number) given moves, an entrance and a theme of his own.
struct Moveset {
  std::string key;    // the mod's folder name
  std::string name;   // the mod's name (the jukebox's)
  int superstar = 0;  // a superstar of the game (50-372)
  std::vector<std::pair<int, int>> moves;  // (CHAR / PRO byte offset, move number), as Star::moves
  int own_entrance = 0;                    // his entrance served under that number (as Star::own_entrance), else 0
  int champ_entrance = 0;                  // his champion's entrance (as Star::champ_entrance), else 0
  int entrance = 0;  // another superstar of the game's entrance (his music, video and entrance numbers), else 0
  Bytes theme;                             // his own theme (Wwise PCM or Vorbis), else empty: his music number then
  std::vector<NewMove> new_moves;          // his moves WWE '12 hasn't, as Star::new_moves
};

// A motion alone (a motions mod, mods\.svrmods\Motions\<mod>\<number>.high and .m3): a motion the game hasn't, under
// a number of its own, played by our code (tried for the WWE '13 I Quit, 2026-11-14: never played and its m3 rows
// broke wake-up taunts; the I Quit uses WWE '12's own motions since. Both causes found the same evening, offline:
// the full record must be a "ZLIB" one in a game's group (4b''), and the 0/7 rows came without their lists in 0/8
// (m3_params.h). Not seen in game yet: not to be shipped without a normal match + wake-up taunt check).
struct ExtraMotion {
  int motion = 0;  // its number (a free one of its kind's hundred)
  Bytes high;      // its full record (YANM), plain or BPE
  Bytes m3;        // its m3.pac rows (m3_params row set), else empty
  // Where it goes: a motion group of the game's own banks (the mod's manifest "into=CA07/33": m.pac ZMOT/CA07, top 33,
  // the referee's 131xx), else (empty) the added moves' bank. The game plays a motion by number from a queue
  // (sub_8247AD18 -> sub_82478AE8) that finds the referee's only in his group: an exact copy of the game's 13100 in the
  // added bank (CA11, top 188) left the referee still (2026-11-14). The bank is served whole, a copy under its
  // lowercase name ("/ZMOT/ca07"), asked first by the archive lookup hook (wwe12_superstar_mods.cpp).
  std::string bank;
  int group = -1;
};

// A motion record under `motion`: its number as text at +0x4C. The game keys every block of a record by that text
// (sub_82486648 -> sub_8246FC70: {atoi(+0x4C), block name}) and looks a played motion up by it (sub_821D7150): a
// record carrying another number is read, listed and never found - the referee stayed still with three motions that
// kept their source's numbers, a copy of the game's own 13106 among them (user's tests of 2026-11-15; the Universe's
// added scenes met the same on 2026-11-13). The game writes five digits ("00203", "13106").
inline Bytes NumberedMotion(Bytes y, int motion) {
  if (y.size() > 0x58) {
    char text[16] = {};
    snprintf(text, sizeof(text), "%05d", motion);
    memcpy(&y[0x4C], text, 12);
  }
  return y;
}

struct Inputs {
  Bytes chetc, dlc;                                // the game's latest pac\ch\chEtc.pac and pac\DLC.pac
  Bytes audience;                                  // ... and pac\audience.pac (the crowd's signs)
  Bytes misc;                                      // ... and pac\misc.pac (the move records), when moves are added
  Bytes m3;  // ... and pac\m3.pac (the motions' parameters), when moves with m3 rows are added
  Bytes mvmot;  // ... and pac\menu\mvMot.pac (the moveset editor's preview scripts), when moves with one are added
  Bytes edit;  // ... the Superstar Threads table: the latest pack's pac\edit\edit_dlcNN.pac, else the disc's edit.pac
  std::vector<Bytes> portraits_hd, portraits_sd;   // pacs that may hold the bases' SSFA/SSFB/SSFC "%04d"
  std::vector<std::pair<int, Bytes>> catalogs;     // the installed packs (number, info/catalog.dlc), not ours
  // For added themes: the game's sound\Music.pck (its theme 139 copied, wwise::MusicPackage) and the latest sound pac
  // (an installed pack's pac\sound_dlc_NN.pac: its YAFH/PCKH holds the DLC packages' headers; empty: the disc's
  // sound.pac, which has none, so none is brought).
  wwise::Package music;
  Bytes sound_pac;
  // For added moves: the game's pac\m.pac, read in parts, for the situation sets (zmvm_add.h); without a reader the
  // moves go into the ZMOT bank alone, as before. zmvm_log: what was done.
  zmvm_add::Reader m_pac;
  uint64_t m_pac_size = 0;
  std::string *zmvm_log = nullptr;
  std::vector<ExtraMotion> extra_motions;  // motions mods' motions (4b'')
};

struct File {
  std::string path;  // in the pack ("pac/ch/chEtc.pac", "info/catalog.dlc"...)
  Bytes data;
};

namespace detail {

inline void Le16(Bytes &b, size_t o, uint16_t v) {
  b[o] = uint8_t(v);
  b[o + 1] = uint8_t(v >> 8);
}
inline void Le32(Bytes &b, size_t o, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    b[o + i] = uint8_t(v >> (8 * i));
}
inline uint32_t Rd32(const Bytes &b, size_t o) {
  return o + 4 <= b.size() ? uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24
                           : 0;
}
// A PCKH record as the game's: "ZLIB", 0x1230, packed size, size, then a real zlib stream (here stored deflate blocks):
// the game inflates it, and a record "stored" with packed == size (svrfmt::ZlibStore) wasn't read: the package of our
// mods pack stayed unknown, its themes silent (2026-11-01).
inline Bytes ZlibRecord(const Bytes &raw) {
  Bytes z = {0x78, 0x01};
  size_t at = 0;
  do {
    const size_t n = std::min<size_t>(raw.size() - at, 65535);
    z.push_back(at + n >= raw.size() ? 1 : 0);
    z.push_back(uint8_t(n)), z.push_back(uint8_t(n >> 8));
    z.push_back(uint8_t(~n)), z.push_back(uint8_t(~n >> 8));
    z.insert(z.end(), raw.begin() + long(at), raw.begin() + long(at + n));
    at += n;
  } while (at < raw.size());
  uint32_t a = 1, b = 0;
  for (uint8_t c : raw)
    a = (a + c) % 65521, b = (b + a) % 65521;
  const uint32_t adler = b << 16 | a;
  for (int i = 3; i >= 0; --i)
    z.push_back(uint8_t(adler >> (8 * i)));
  Bytes out = {'Z', 'L', 'I', 'B', 0x30, 0x12, 0, 0};
  for (uint32_t v : {uint32_t(z.size()), uint32_t(raw.size())})
    for (int i = 0; i < 4; ++i)
      out.push_back(uint8_t(v >> (8 * i)));
  out.insert(out.end(), z.begin(), z.end());
  return out;
}
// The music number of an added superstar's own theme: its own entrance's number (WWE '13's do so: Mankind 246), else
// 900 + its slot (no theme of the game's has one: they are 50-99 and 100-343, 272 is the user playlist).
inline int MusicNumber(const Star &st) { return st.own_entrance > 0 ? st.own_entrance : 900 + st.slot; }
// ... a moves mod's: the same, 900 + the superstar's number without an entrance (an added superstar's slot is a free
// record, never one of the game's superstars: no two the same).
inline int MusicNumber(const Moveset &mv) { return mv.own_entrance > 0 ? mv.own_entrance : 900 + mv.superstar; }
// A CHAR / PRO record (1072 bytes) given its moves, own entrance and music number (an added superstar's, a moves mod's).
// The moves are 16-bit big-endian from +0x00A to +0x1C2; the entrance block is there twice, +0x1D4 and +0x1E0 (equal
// on the disc's records), and the game plays the second (the first changed alone: the base's entrance, music and
// video, 2026-10-28): both written.
inline void PutMoves(Bytes &pro, const std::vector<std::pair<int, int>> &moves, int own_entrance, int music,
                     int champ_entrance = 0) {
  for (const auto &[at, id] : moves)
    if (at >= 0x00A && at < 0x1C2 && (at & 1) == 0 && size_t(at) + 1 < pro.size()) {  // (the moves, not the entrance)
      pro[size_t(at)] = uint8_t(id >> 8);
      pro[size_t(at) + 1] = uint8_t(id);
    }
  // (and its champion's entrances, the block's next two numbers: the base's otherwise, Cena's 602 John_Cena_Champ
  // played in place of his own from a moves mod while he held a title, and an added superstar on base John Morrison
  // would have entered as his champion, 606; 2026-11-03)
  // (and a champion's entrance of its own there, when the mod has one: entrance_champ=, 2026-11-11)
  for (const size_t at : {size_t(0x1D8), size_t(0x1DA), size_t(0x1DC), size_t(0x1E4), size_t(0x1E6), size_t(0x1E8)}) {
    const bool champ_slot = at == 0x1DA || at == 0x1DC || at == 0x1E6 || at == 0x1E8;
    const int v = champ_slot && champ_entrance > 0 ? champ_entrance : own_entrance;
    if (v > 0 && pro.size() >= at + 2) {
      pro[at] = uint8_t(v);
      pro[at + 1] = uint8_t(v >> 8);
    }
  }
  if (music > 0)  // its music number (the theme in our package)
    for (const size_t at : {size_t(0x1D4), size_t(0x1E0)})
      if (pro.size() >= at + 2) {
        pro[at] = uint8_t(music);
        pro[at + 1] = uint8_t(music >> 8);
      }
}
inline ArcNode *Find(ArcNode &r, const std::string &g, const std::string &n) {
  for (auto &k : r.kids)
    if (k.group == g && k.name == n)
      return &k;
  return nullptr;
}
inline ArcNode *Child(ArcNode &n, uint32_t id) {
  for (auto &k : n.kids)
    if (k.id == id)
      return &k;
  return nullptr;
}
// UTF-8 -> Latin-1 (the game's names), capitals, at most 31 characters.
inline std::string Latin1(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size() && out.size() < 31; ++i) {
    unsigned char c = s[i];
    if (c < 0x80) {
      out += char(std::toupper(c));
    } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
      const unsigned v = (c & 0x1F) << 6 | (s[i + 1] & 0x3F);
      ++i;
      if (v < 0x100)
        out += char(v >= 0xE0 && v <= 0xFE && v != 0xF7 ? v - 0x20 : v);
    }
  }
  return out;
}
// A record's name (+0x2E), "" if unreadable.
inline std::string NameOf(const Bytes &rec) {
  return rec.size() > 0x2E ? std::string(reinterpret_cast<const char *>(&rec[0x2E]), strnlen(reinterpret_cast<const char *>(&rec[0x2E]), 40)) : "";
}
// The superstar ids a catalog lists (its lines: +0x10).
inline std::set<int> CatalogIds(const Bytes &cat) {
  std::set<int> ids;
  if (cat.size() < 0x18 || memcmp(cat.data(), "DLCC", 4) != 0)
    return ids;
  const int rows = cat[12] | cat[13] << 8;
  for (int i = 0; i < rows && 0x18 + 0x40 * size_t(i + 1) <= cat.size(); ++i)
    ids.insert(int(Rd32(cat, 0x18 + 0x40 * size_t(i) + 0x10)));
  return ids;
}
// The EPAC group table at 0x800 (little-endian) in the directory's form (big-endian), for file `index`.
inline void ArcAppend(Bytes &arc, const Bytes &f, int index) {
  if (index == 0) {
    const uint8_t m[4] = {0xFF, 0, 0, 0};
    arc.insert(arc.end(), m, m + 4);
  } else {
    arc.push_back(0xFF);
    arc.push_back(0xFF);
    arc.push_back(uint8_t(index >> 8));
    arc.push_back(uint8_t(index));
  }
  size_t o = 0x800;
  while (o + 12 <= f.size() && f[o]) {
    const uint16_t words = uint16_t(f[o + 4] | f[o + 5] << 8), wide = uint16_t(f[o + 6] | f[o + 7] << 8);
    arc.insert(arc.end(), f.begin() + long(o), f.begin() + long(o) + 4);
    const uint16_t a = uint16_t(words << 4), b = uint16_t(wide << 12);
    arc.push_back(uint8_t(a >> 8));
    arc.push_back(uint8_t(a));
    arc.push_back(uint8_t(b >> 8));
    arc.push_back(uint8_t(b));
    for (int i = 0; i < 4; ++i)
      arc.push_back(0);
    o += 12;
    const size_t name = wide ? 8 : 4, n = words * 4 / (name + 8);
    for (size_t e = 0; e < n && o + name + 8 <= f.size(); ++e, o += name + 8) {
      arc.insert(arc.end(), f.begin() + long(o), f.begin() + long(o + name));
      for (int q : {0, 4})
        for (int i = 3; i >= 0; --i)
          arc.push_back(f[o + name + size_t(q) + size_t(i)]);
    }
  }
}

}  // namespace detail

// Free slots, in the order they are given: the DLC ones (85-99, then the others), then the disc's blank records.
inline std::vector<int> FreeSlots(const Inputs &in) {
  std::vector<int> out;
  svrfmt::Archive etc;
  if (!svrfmt::ArchiveOpen(in.chetc, etc, nullptr))
    return out;
  ArcNode *dat = detail::Find(etc.root, "CHAR", "DAT ");
  if (!dat || !svrfmt::ArchiveExpand(*dat))
    return out;
  std::set<int> listed;
  for (const auto &[n, cat] : in.catalogs)
    for (int id : detail::CatalogIds(cat))
      listed.insert(id);
  auto blank = [&](int id) {
    ArcNode *c = detail::Child(*dat, uint32_t(id));
    if (!c || listed.count(id))
      return false;
    const std::string n = detail::NameOf(svrfmt::ArchiveData(*c));
    if (id >= 50 && id < 100)
      return n.rfind("DLC ", 0) == 0;
    return !n.empty() && std::all_of(n.begin(), n.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
  };
  // The disc's empty records first: the save has them ready (unlocked, set up). A DLC slot is set up by the game only
  // when a pack it hasn't seen brings it: one added to our pack later stayed locked, and set unlocked by hand it went
  // to a black screen at the match (FBX TEST at 86, 90, 91, 2026-10-26; at 104, CHRIS JERICHO played at once).
  // (not 231 and 289: blank on the disc, but the select screen names them SECURITY GUARD C and WWE DOCTOR whatever
  // the record says - 190 test copies, 2026-11-17; the game's other such names, DRUID, REFEREE, SECURITY GUARD A / B,
  // were on no free number)
  for (int id = 100; id < 373; ++id)
    if (id != 231 && id != 289 && blank(id))
      out.push_back(id);
  for (int id = 85; id < 100; ++id)
    if (blank(id))
      out.push_back(id);
  for (int id = 50; id < 85; ++id)
    if (blank(id))
      out.push_back(id);
  return out;
}

// The pack's number: after the installed packs' (the game reads IGST/VOL0..VOL9), and never one of the game's four
// packs: the disc's DLC.pac lists VOL1 and VOL2 already, and with no pack installed ours was 1, its list in place of
// VOL1, and its superstars showed nowhere (the select screen's DLC tile empty, 2026-10-28).
inline int PackNumber(const Inputs &in) {
  int n = 0;
  for (const auto &[number, cat] : in.catalogs)
    n = std::max(n, number);
  return std::max(5, n + 1);
}

// The pack's files for `stars` (slots set). False (and why) when it can't be made.
// An attire mod's entrance outfit: its attire file's entry named like the attire with kind 4 ("000NNNA2" ->
// "000NNNA4"), the Mod Maker's copy of a ported attire in place of the disc's outfit (Cena's cap, the Undertaker's
// coat and hat: a player's report, 2026-11-06). nullptr if the mod gives none (an older mod, or a retexture).
inline const ArcNode *AttireOutfit(const svrfmt::Archive &one, const std::string &entry) {
  if (entry.size() != 8 || entry[7] != '2')
    return nullptr;
  std::string outfit = entry;
  outfit[7] = '4';
  for (size_t i = 1; i < one.root.kids.size(); ++i)
    if (one.root.kids[i].name == outfit && one.root.kids[i].group == "EMD ")
      return &one.root.kids[i];
  return nullptr;
}

// Two mods' different added moves on one number (each mod's Mod Maker renumbers its moves alone - a free motion of a
// kind of move WWE '12 knows, newmoves13::Renumber - so two ported superstars can get the same one; the pack keeps the
// first, and the second superstar would play the first one's move): the later one takes another free motion of the
// same hundred (the hundred is the kind of move), its records, preview script, MAGG rows and its mod's moveset slots
// following. The same move given by two mods stays shared. `misc` / `m3`: the latest ones (the numbers and motions
// taken). How many moves were renumbered.
inline int SpreadNewMoves(std::vector<Star> &stars, std::vector<Moveset> &movesets, const Bytes &misc, const Bytes &m3) {
  auto motion_of = [](int n) { return ((n & 0xFF) << 8) | (n >> 8); };
  std::set<int> used;  // motions taken: the game's rows, its move records', and the added moves' so far
  {
    m3_params::detail::Prm p;
    if (p.Open(m3)) {
      const Bytes t = p.Get("0/3");
      for (size_t o = 0; o + 8 <= t.size(); o += 8)
        used.insert(t[o] | t[o + 1] << 8);
    }
    svrfmt::Archive a;
    if (svrfmt::ArchiveOpen(misc, a, nullptr))
      for (auto &k : a.root.kids)
        if (k.group == "MOVS" && k.name.rfind("WAZE", 0) == 0) {
          const Bytes t = svrfmt::ArchiveData(k);
          for (size_t o = 0x430; o + 160 <= t.size(); o += 160)
            if (t[o + 0x10])
              used.insert(motion_of(t[o + 0x90] << 8 | t[o + 0x91]));
        }
  }
  std::map<int, const NewMove *> owner;  // number -> the move that has it
  auto same = [](const NewMove &a, const NewMove &b) {
    return a.high == b.high && std::equal(a.waze.begin() + std::min<size_t>(0x10, a.waze.size()),
                                          a.waze.begin() + std::min<size_t>(0x50, a.waze.size()),
                                          b.waze.begin() + std::min<size_t>(0x10, b.waze.size()));
  };
  int renumbered = 0;
  auto spread = [&](std::vector<NewMove> &moves, std::vector<std::pair<int, int>> &slots) {
    for (auto &m : moves) {
      const auto o = owner.find(m.number);
      if (o == owner.end()) {
        owner[m.number] = &m;
        used.insert(motion_of(m.number));
        continue;
      }
      if (same(*o->second, m))
        continue;
      const int old = m.number, h = motion_of(old) / 100;
      int fresh = -1;
      for (int mo = h * 100 + 99; mo >= h * 100 && fresh < 0; --mo)
        if (!used.count(mo) && !owner.count(motion_of(mo)))
          fresh = mo;
      if (fresh < 0)
        continue;  // (no room left in that kind: the first one keeps the number, as before)
      const int number = motion_of(fresh);
      used.insert(fresh);
      m.number = number;
      if (m.waze.size() >= 0x92)
        m.waze[0x90] = uint8_t(number >> 8), m.waze[0x91] = uint8_t(number);
      char text[16] = {};
      snprintf(text, sizeof(text), "%d", fresh);
      for (Bytes *y : {&m.low, &m.high})
        if (y->size() > 0x58 && !svrfmt::IsBpe(*y))
          memcpy(&(*y)[0x4C], text, 12);
      std::string s(m.mvmot.begin(), m.mvmot.end());
      const std::string from = "," + std::to_string(motion_of(old)) + ",", to = "," + std::to_string(fresh) + ",";
      for (size_t p; (p = s.find(from)) != std::string::npos;)
        s.replace(p, from.size(), to);
      m.mvmot.assign(s.begin(), s.end());
      for (size_t at : {size_t(0), size_t(104)})
        if (m.magg.size() >= at + 2 && (m.magg[at] | m.magg[at + 1] << 8) == motion_of(old))
          m.magg[at] = uint8_t(fresh), m.magg[at + 1] = uint8_t(fresh >> 8);
      for (auto &[off, n] : slots)
        if (n == old)
          n = number;
      owner[number] = &m;
      ++renumbered;
    }
  };
  for (auto &st : stars)
    spread(st.new_moves, st.moves);
  for (auto &mv : movesets)
    spread(mv.new_moves, mv.moves);
  return renumbered;
}

inline bool Build(const Inputs &in, const std::vector<Star> &stars, std::vector<File> &files, std::string *why,
                  const std::vector<Attire> &attires = {}, const std::vector<MediaPortraits> &media = {},
                  const std::vector<Sign> &signs = {}, const std::vector<Moveset> &movesets = {}) {
  using namespace detail;
  auto fail = [&](const std::string &w) {
    if (why)
      *why = w;
    return false;
  };
  const int pack = PackNumber(in);
  // The moves to add: the added superstars', then the moves mods' (the first giving a number wins).
  std::vector<const NewMove *> all_new_moves;
  for (const auto &st : stars)
    for (const auto &m : st.new_moves)
      all_new_moves.push_back(&m);
  for (const auto &mv : movesets)
    for (const auto &m : mv.new_moves)
      all_new_moves.push_back(&m);
  if (pack > 9)
    return fail("no pack number left (the game reads 10)");
  char tag[8];
  snprintf(tag, sizeof(tag), "%02d", pack);
  std::string e;
  // 1. DLC.pac: the latest one and its superstar list IGST/VOL<pack>.
  svrfmt::Archive dlc;
  if (!svrfmt::ArchiveOpen(in.dlc, dlc, &e))
    return fail("DLC.pac: " + e);
  int serial = 0;
  std::set<std::string> codes;
  ArcNode *model_vol = nullptr;
  for (auto &k : dlc.root.kids) {
    if (k.group != "IGST" || k.name.rfind("VOL", 0) != 0 || !svrfmt::ArchiveExpand(k) || k.kids.empty())
      continue;
    model_vol = &k;
    const Bytes v = svrfmt::ArchiveData(k.kids[0]);
    const uint32_t count = Rd32(v, 0);
    for (uint32_t i = 0; i < count && 4 + 52 * size_t(i + 1) <= v.size(); ++i) {
      const size_t o = 4 + 52 * size_t(i);
      serial = std::max(serial, int(Rd32(v, o + 16)));
      codes.insert(std::string(reinterpret_cast<const char *>(&v[o + 20]), 2));
      codes.insert(std::string(reinterpret_cast<const char *>(&v[o + 24]), 2));
    }
  }
  if (!model_vol)
    return fail("DLC.pac has no superstar list");
  // The next free codes, "lettre + U" first (as the packs: AU, BU... VU), then V, W... Z, then A... T and the digits
  // (U-Z alone, 156 codes, two per added superstar, left no code for 101 of them and no pack was made, 2026-11-12)
  static const std::string kSeconds = "UVWXYZABCDEFGHIJKLMNOPQRST0123456789";
  const auto free_for = [&](size_t want) {
    std::vector<std::string> out;
    for (size_t s2 = 0; s2 < kSeconds.size() && out.size() < want; ++s2)
      for (char first = 'A'; first <= 'Z' && out.size() < want; ++first) {
        const std::string c{first, kSeconds[s2]};
        if (!codes.count(c))
          out.push_back(c);
      }
    return out;
  };
  std::vector<std::string> free_codes = free_for(2 * stars.size());
  // The rows of the lists: the added superstars (kind 1), then the new attires (kind 2).
  struct Row {
    int kind, id, sub;
    std::string name;
  };
  std::vector<Row> rows;
  for (const auto &st : stars)
    rows.push_back({1, st.slot, 0, st.name.empty() ? st.key : st.name});
  {
    std::set<std::string> listed;
    for (const auto &at : attires)
      if (at.added && std::none_of(stars.begin(), stars.end(), [&](const auto &st) { return st.slot == at.superstar; }) &&
          listed.insert(at.entry).second)  // (an added superstar's: in his own file, counted from it)
        rows.push_back({2, at.superstar, at.entry[6] - '0', "ATTIRE " + at.entry});
  }
  // (a pack's rows 32-63, 96-127... - bit 5 of the row's place set - never reached the select screen: 101 added
  // superstars, 64 seen, the same 37 missing with other "person" numbers and other catalog license bits, 2026-11-17.
  // The game's own packs have 8 rows at most. Those places get a filler row, an unused DLC slot's record - never shown,
  // as an unbought DLC superstar -, and the real rows the others; 32 rows or fewer: as before)
  if (rows.size() > 32) {
    int filler = 0;
    const std::vector<int> free_slots = FreeSlots(in);
    for (auto it = free_slots.rbegin(); it != free_slots.rend() && !filler; ++it)
      if (*it >= 50 && *it < 100 &&
          std::none_of(stars.begin(), stars.end(), [&](const auto &st) { return st.slot == *it; }))
        filler = *it;
    if (filler) {
      std::vector<Row> spread;
      for (size_t i = 0; i < rows.size();) {
        if (spread.size() & 32)
          spread.push_back({1, filler, 0, ""});
        else
          spread.push_back(rows[i++]);
      }
      rows.swap(spread);
    }
  }
  if (free_codes.size() < 2 * rows.size())
    free_codes = free_for(2 * rows.size());
  if (free_codes.size() < 2 * rows.size())
    return fail("no codes left");
  char vol_name[8];
  snprintf(vol_name, sizeof(vol_name), "VOL%d", pack);
  if (ArcNode *old = Find(dlc.root, "IGST", vol_name))
    old->name = "XXXX";  // (a stale one of ours: replaced below)
  ArcNode *vol = svrfmt::ArchiveAdd(dlc.root, "IGST", vol_name, 0, model_vol->stored, &e);
  if (!vol || !svrfmt::ArchiveExpand(*vol) || vol->kids.empty())
    return fail("can't add " + std::string(vol_name) + ": " + e);
  Bytes list(4 + 52 * rows.size(), 0);
  Le32(list, 0, uint32_t(rows.size()));
  for (size_t i = 0; i < rows.size(); ++i) {
    const size_t o = 4 + 52 * i;
    Le32(list, o, 1);
    Le32(list, o + 4, uint32_t(rows[i].kind));
    Le32(list, o + 8, uint32_t(rows[i].id));
    Le32(list, o + 12, uint32_t(rows[i].sub));
    Le32(list, o + 16, uint32_t(serial + 1 + int(i)));
    memcpy(&list[o + 20], free_codes[2 * i].data(), 2);
    memcpy(&list[o + 24], free_codes[2 * i + 1].data(), 2);
    Le32(list, o + 28, 1);
    Le32(list, o + 32, 2);
    char key[17];
    if (rows[i].kind == 1)
      snprintf(key, sizeof(key), "WWE12PCMOD%06d", rows[i].id);
    else
      snprintf(key, sizeof(key), "WWE12PCATT%04d%d%d", rows[i].id % 10000, rows[i].sub, 2);
    memcpy(&list[o + 36], key, 16);
  }
  svrfmt::ArchiveReplace(vol->kids[0], list);
  svrfmt::ArchiveTouch(*vol);
  // The added moves' RGRP/MAGG records (children 10 and 11: 104-byte records in motion number order, u16 motion
  // little-endian at +0, name at +8; the game's pack 4 added one per move), those it hasn't.
  for (auto &k : dlc.root.kids) {
    if (k.group != "RGRP")
      continue;
    std::vector<svrfmt::PachEntry> kids;
    if (!svrfmt::PachRead(svrfmt::Unpack(svrfmt::ArchiveData(k)), kids))
      break;
    bool changed = false;
    for (auto &kid : kids) {
      if (kid.id != 10 && kid.id != 11)
        continue;
      Bytes d = svrfmt::Unpack(kid.data);
      const size_t which = kid.id == 10 ? 0 : 104;
      for (const NewMove *mp : all_new_moves) {
        const NewMove &m = *mp;
        if (m.magg.size() != 208)
          continue;
        const int motion = m.magg[which] | m.magg[which + 1] << 8;
        size_t at = 0;
        bool have = false;
        for (; at + 104 <= d.size(); at += 104) {
          const int x = d[at] | d[at + 1] << 8;
          have = x == motion;
          if (x >= motion)
            break;
        }
        if (have)
          continue;
        d.insert(d.begin() + long(std::min(at, d.size())), m.magg.begin() + long(which), m.magg.begin() + long(which) + 104);
        changed = true;
      }
      if (changed)
        kid.data = svrfmt::IsBpe(kid.data) ? svrfmt::BpeEncode(d) : d;
    }
    if (changed) {
      svrfmt::ArchiveReplace(k, svrfmt::PachWrite(kids));
      svrfmt::ArchiveTouch(k);
    }
    break;
  }
  svrfmt::ArchiveTouch(dlc.root);
  const Bytes dlc_out = svrfmt::ArchiveSave(dlc);
  // 2. chEtc.pac: the records, moves and codes.
  svrfmt::Archive etc;
  if (!svrfmt::ArchiveOpen(in.chetc, etc, &e))
    return fail("chEtc.pac: " + e);
  ArcNode *dat = Find(etc.root, "CHAR", "DAT "), *pro = Find(etc.root, "CHAR", "PRO ");
  if (!dat || !pro || !svrfmt::ArchiveExpand(*dat) || !svrfmt::ArchiveExpand(*pro))
    return fail("chEtc.pac has no superstar records");
  std::vector<bool> person_used(0x10000, false);
  for (auto &c : dat->kids) {
    const Bytes d = svrfmt::ArchiveData(c);
    if (d.size() > 0x101)
      person_used[d[0x100] | d[0x101] << 8] = true;
  }
  int person = 0x0433;
  for (const auto &st : stars) {
    ArcNode *b = Child(*dat, uint32_t(st.base)), *s = Child(*dat, uint32_t(st.slot));
    ArcNode *bp = Child(*pro, uint32_t(st.base)), *sp = Child(*pro, uint32_t(st.slot));
    if (!b || !s || !bp || !sp)
      return fail("no record for superstar " + std::to_string(st.base) + " or slot " + std::to_string(st.slot));
    Bytes d = svrfmt::ArchiveData(*b);
    const Bytes own = svrfmt::ArchiveData(*s);
    if (d.size() < 0x122 || own.size() < 0x122)
      return fail("short superstar record");
    Le16(d, 0x2C, uint16_t(st.slot));
    Le16(d, 0xF8, uint16_t(st.slot));
    Le16(d, 0x102, uint16_t(st.slot));
    const std::string name = Latin1(st.name.empty() ? st.key : st.name);
    for (size_t at : {size_t(0x2E), size_t(0x72), size_t(0xB6)}) {
      memset(&d[at], 0, 32);
      memcpy(&d[at], name.data(), name.size());
    }
    if (st.attributes.size() == 12)
      for (size_t i = 0; i < 12; ++i)
        d[4 + i] = d[16 + i] = uint8_t(std::min<int>(st.attributes[i], 100));
    memcpy(&d[0xF0], &own[0xF0], 8);
    // (never its number, names or person: 0x2C..0x103 - but its gender, 0xEE alone, the Mod Maker's Man / Woman: it fell
    // in that range and never reached the record, a diva made on a man's base stayed a man for the whole game; the belt
    // alone read it. Found by the Universe conversation, 2026-11-09)
    for (const auto &[at, bytes] : st.record)
      if (at >= 4 && size_t(at) + bytes.size() <= d.size() &&
          (at >= 0x104 || at + bytes.size() <= 0x2E || (at == 0xEE && bytes.size() == 1)))
        memcpy(&d[size_t(at)], bytes.data(), bytes.size());
    d[0x11F] = 1;  // a DLC superstar (the select screen's DLC tile; a disc superstar's copy had 0 and showed nowhere)
    while (person > 0 && person_used[size_t(person)])
      --person;
    person_used[size_t(person)] = true;
    Le16(d, 0x100, uint16_t(person));
    svrfmt::ArchiveReplace(*s, d);
    Bytes moves = svrfmt::ArchiveData(*bp);
    // (another superstar's entrance, both blocks: music, video and entrance numbers; then its own, PutMoves)
    if (ArcNode *ep = st.entrance > 0 ? Child(*pro, uint32_t(st.entrance)) : nullptr) {
      const Bytes e = svrfmt::ArchiveData(*ep);
      for (const size_t at : {size_t(0x1D4), size_t(0x1E0)})
        if (e.size() >= at + 10 && moves.size() >= at + 10)
          std::copy(e.begin() + long(at), e.begin() + long(at) + 10, moves.begin() + long(at));
    }
    PutMoves(moves, st.moves, st.own_entrance, st.theme.empty() ? 0 : MusicNumber(st), st.champ_entrance);
    svrfmt::ArchiveReplace(*sp, moves);
  }
  // The moves mods: the game's superstar's own record. Several on one superstar: the last one in folder order wins
  // (wwe12_superstar_mods.cpp keeps only that one, and says so in the log).
  for (const auto &mv : movesets) {
    ArcNode *p = Child(*pro, uint32_t(mv.superstar));
    if (!p)
      return fail(mv.key + ": no record for superstar " + std::to_string(mv.superstar));
    Bytes moves = svrfmt::ArchiveData(*p);
    // (another superstar's entrance, both blocks, as an added superstar's Star::entrance: the Mod Maker's MOVES &
    // ENTRANCES page, Entrance tab, 2026-11-08)
    if (ArcNode *ep = mv.entrance > 0 && !mv.own_entrance ? Child(*pro, uint32_t(mv.entrance)) : nullptr) {
      const Bytes e = svrfmt::ArchiveData(*ep);
      for (const size_t at : {size_t(0x1D4), size_t(0x1E0)})
        if (e.size() >= at + 10 && moves.size() >= at + 10)
          std::copy(e.begin() + long(at), e.begin() + long(at) + 10, moves.begin() + long(at));
    }
    PutMoves(moves, mv.moves, mv.own_entrance, mv.theme.empty() ? 0 : MusicNumber(mv), mv.champ_entrance);
    svrfmt::ArchiveReplace(*p, moves);
  }
  svrfmt::ArchiveTouch(*dat);
  svrfmt::ArchiveTouch(*pro);
  svrfmt::ArchiveTouch(etc.root);
  const Bytes etc_out = svrfmt::ArchiveSave(etc);
  // 3. The models, their attires renamed to the slot.
  std::vector<Bytes> models;
  std::set<std::string> given_to_added;  // (attire mods' attires put in an added superstar's own file)
  for (const auto &st : stars) {
    svrfmt::Archive ch;
    if (!svrfmt::ArchiveOpen(st.model, ch, &e))
      return fail(st.key + ": model unreadable: " + e);
    char num[8];
    snprintf(num, sizeof(num), "%03d", st.slot);
    for (size_t i = 0; i < ch.root.kids.size(); ++i) {
      std::string n = ch.root.kids[i].name;
      if (n.size() != 8)
        return fail(st.key + ": not a superstar file");
      n.replace(3, 3, num);
      if (!svrfmt::ArchiveRename(ch.root, i, n, &e))
        return fail(st.key + ": " + e);
    }
    // (attire mods for this added superstar, superstar=<its slot>: in his own file, the pack can't hold two
    // chNNN_dlc files for one number; one of his attires replaced, or one more. Jay's report n°6, 2026-11-04)
    for (const auto &at : attires) {
      // (an entrance outfit only: his attire left as it is, or to another mod)
      if (at.superstar != st.slot || at.entry.size() != 8 || (!at.outfit_only && !given_to_added.insert(at.entry).second))
        continue;
      svrfmt::Archive one;
      if (!svrfmt::ArchiveOpen(at.file, one, &e) || one.root.kids.empty())
        return fail(at.key + ": attire unreadable: " + e);
      if (!at.outfit_only) {
        size_t i = 0;
        while (i < ch.root.kids.size() && ch.root.kids[i].name != at.entry)
          ++i;
        if (i < ch.root.kids.size())
          svrfmt::ArchiveRemove(ch.root, i);
        if (!svrfmt::ArchiveAdd(ch.root, "EMD ", at.entry, 0, svrfmt::ArchiveData(one.root.kids[0]), &e))
          return fail(at.key + ": " + e);
      }
      // (its entrance outfit too, when the mod gives one: AttireOutfit)
      if (const ArcNode *o = AttireOutfit(one, at.entry); o && given_to_added.insert(o->name).second) {
        size_t j = 0;
        while (j < ch.root.kids.size() && ch.root.kids[j].name != o->name)
          ++j;
        if (j < ch.root.kids.size())
          svrfmt::ArchiveRemove(ch.root, j);
        if (!svrfmt::ArchiveAdd(ch.root, "EMD ", o->name, 0, svrfmt::ArchiveData(*o), &e))
          return fail(at.key + ": " + e);
      }
    }
    svrfmt::ArchiveTouch(ch.root);
    models.push_back(svrfmt::ArchiveSave(ch));
  }
  // 3b. The attire mods' attires, one file per superstar (the first mod giving an attire wins).
  std::map<int, Bytes> attire_files;
  {
    std::map<int, svrfmt::Archive> by_star;
    std::set<std::string> given = given_to_added;
    for (const auto &at : attires) {
      // An entrance outfit only: that entry alone (an added superstar's was put in his own file above: its name is
      // given already), his attire left to the other mods.
      if (at.outfit_only) {
        svrfmt::Archive one;
        if (!svrfmt::ArchiveOpen(at.file, one, &e) || one.root.kids.empty())
          return fail(at.key + ": attire unreadable: " + e);
        const ArcNode *outfit = AttireOutfit(one, at.entry);
        if (!outfit || !given.insert(outfit->name).second)
          continue;
        const std::string outfit_name = outfit->name;
        const Bytes outfit_data = svrfmt::ArchiveData(*outfit);
        auto it = by_star.find(at.superstar);
        if (it == by_star.end()) {
          while (one.root.kids.size() > 1)  // (that entry kept alone)
            svrfmt::ArchiveRemove(one.root, one.root.kids[0].name == outfit_name ? one.root.kids.size() - 1 : 0);
          by_star.emplace(at.superstar, std::move(one));
        } else if (!svrfmt::ArchiveAdd(it->second.root, "EMD ", outfit_name, 0, outfit_data, &e)) {
          return fail(at.key + ": " + e);
        }
        continue;
      }
      if (!given.insert(at.entry).second)
        continue;
      svrfmt::Archive one;
      if (!svrfmt::ArchiveOpen(at.file, one, &e) || one.root.kids.empty())
        return fail(at.key + ": attire unreadable: " + e);
      // (its entrance outfit too, when the mod gives one and no other mod gave it first: AttireOutfit)
      const ArcNode *outfit = AttireOutfit(one, at.entry);
      if (outfit && !given.insert(outfit->name).second)
        outfit = nullptr;
      Bytes outfit_data;
      std::string outfit_name;
      if (outfit) {
        outfit_data = svrfmt::ArchiveData(*outfit);
        outfit_name = outfit->name;
      }
      auto it = by_star.find(at.superstar);
      if (it == by_star.end()) {
        one.root.kids.resize(1);
        if (!svrfmt::ArchiveRename(one.root, 0, at.entry, &e))
          return fail(at.key + ": " + e);
        it = by_star.emplace(at.superstar, std::move(one)).first;
      } else if (!svrfmt::ArchiveAdd(it->second.root, "EMD ", at.entry, 0, svrfmt::ArchiveData(one.root.kids[0]), &e)) {
        return fail(at.key + ": " + e);
      }
      if (!outfit_name.empty() && !svrfmt::ArchiveAdd(it->second.root, "EMD ", outfit_name, 0, outfit_data, &e))
        return fail(at.key + ": " + e);
    }
    for (auto &[superstar, a] : by_star) {
      svrfmt::ArchiveTouch(a.root);
      attire_files[superstar] = svrfmt::ArchiveSave(a);
    }
  }
  // 3c. The crowd's signs: the signs mods' and the added superstars' (their bases').
  Bytes audience_out;
  if (!in.audience.empty() && (!signs.empty() || !stars.empty())) {
    svrfmt::Archive aud;
    ArcNode *bord = nullptr;
    if (svrfmt::ArchiveOpen(in.audience, aud, nullptr))
      bord = Find(aud.root, "AUDE", "BORD");
    ArcNode *pack_node = bord && svrfmt::ArchiveExpand(*bord) && !bord->kids.empty() ? &bord->kids[0] : nullptr;
    if (pack_node && svrfmt::ArchiveExpand(*pack_node)) {
      auto child = [&](uint32_t id) -> ArcNode * {
        for (auto &k : pack_node->kids)
          if (k.id == id)
            return &k;
        return nullptr;
      };
      bool changed = false;
      // a sign's bundle: the one of that id (its picture replaced), else a copy of another one with that picture
      auto put = [&](uint32_t id, const Bytes &dds) {
        std::vector<svrfmt::BundleTexture> t;
        ArcNode *k = child(id);
        ArcNode *like = k ? k : pack_node->kids.empty() ? nullptr : &pack_node->kids[0];
        if (!like || !svrfmt::BundleRead(svrfmt::ArchiveData(*like), t) || t.empty())
          return;
        t[0].data = dds;
        const Bytes raw = svrfmt::BundleWrite(t);
        if (k)
          svrfmt::ArchiveReplace(*k, raw);
        else if (!svrfmt::ArchiveAdd(*pack_node, "", "", id, raw, nullptr))
          return;
        changed = true;
      };
      std::set<uint32_t> given;
      for (const auto &sg : signs)
        if (sg.id > 0 && given.insert(uint32_t(sg.id)).second)
          put(uint32_t(sg.id), sg.dds);
      for (const auto &st : stars)
        for (uint32_t k = 1; k <= 4; ++k) {
          const uint32_t mine = uint32_t(st.slot) * 10 + k, theirs = uint32_t(st.base) * 10 + k;
          ArcNode *b = child(theirs);
          std::vector<svrfmt::BundleTexture> t;
          if (given.count(mine) || child(mine) || !b || !svrfmt::BundleRead(svrfmt::ArchiveData(*b), t) || t.empty())
            continue;
          put(mine, t[0].data);
        }
      if (changed) {
        svrfmt::ArchiveTouch(*pack_node);
        svrfmt::ArchiveTouch(*bord);
        svrfmt::ArchiveTouch(aud.root);
        audience_out = svrfmt::ArchiveSave(aud);
      }
    }
  }
  // 4. Portraits: the bases' SSFA/SSFB/SSFC under the slots' numbers (taken from the first pac that has them).
  Bytes portraits[2];
  for (int hd = 0; hd < 2; ++hd) {
    const auto &sources = hd ? in.portraits_hd : in.portraits_sd;
    svrfmt::Archive out_pac;
    bool have_template = false;
    for (const auto &st : stars) {
      char base_name[8], slot_name[8];
      snprintf(base_name, sizeof(base_name), "%04d", st.base);
      snprintf(slot_name, sizeof(slot_name), "%04d", st.slot);
      for (const auto &src : sources) {
        svrfmt::Archive p;
        if (!svrfmt::ArchiveOpen(src, p, nullptr) || !Find(p.root, "SSFA", base_name))
          continue;
        std::vector<ArcNode> entries;
        for (auto &k : p.root.kids)
          if (k.group.rfind("SSF", 0) == 0 && k.name == base_name)
            entries.push_back(k);
        if (!have_template) {  // (a pac of the same kind, emptied)
          out_pac = p;
          for (size_t i = out_pac.root.kids.size(); i-- > 0;)
            svrfmt::ArchiveRemove(out_pac.root, i);
          have_template = true;
        }
        for (const auto &k : entries) {
          // Its own picture if it has one (a DDS, packed as the game's are), else the base's.
          const int which = k.group.size() == 4 ? k.group[3] - 'A' : -1;
          const Bytes &own = which >= 0 && which < 3 ? st.portraits[hd][which] : Bytes();
          if (!svrfmt::ArchiveAdd(out_pac.root, k.group, slot_name, 0, own.empty() ? k.stored : svrfmt::BpeEncode(own),
                                  &e))
            return fail(st.key + ": portrait: " + e);
        }
        break;
      }
    }
    // The media mods' portraits of the game's superstars (the first mod giving one wins), and the attires' own renders
    // (SSFA / SSFB / SSFC "ANNN": the select screen asks SSFB for attire A + 1; the others for the VS screen, to see).
    std::vector<MediaPortraits> all_media = media;
    for (const auto &at : attires)
      if (at.entry.size() == 8 && !at.render[hd][1].empty()) {
        MediaPortraits mp;
        mp.key = at.key;
        mp.superstar = (at.entry[6] - '0') * 1000 + at.superstar;
        for (int k = 0; k < 3; ++k)
          mp.dds[hd][k] = at.render[hd][k];
        all_media.push_back(std::move(mp));
      }
    for (const auto &st : stars)  // (an added superstar's other attires: its slot is known only now)
      for (int a = 1; a < 4; ++a) {
        MediaPortraits mp;
        mp.key = st.key;
        mp.superstar = a * 1000 + st.slot;
        for (int k = 0; k < 3; ++k)
          mp.dds[hd][k] = st.attire_portraits[a - 1][hd][k];
        if (st.slot && !(mp.dds[hd][0].empty() && mp.dds[hd][1].empty() && mp.dds[hd][2].empty()))
          all_media.push_back(std::move(mp));
      }
    std::set<std::string> media_given;
    for (const auto &mp : all_media) {
      if (!have_template) {
        svrfmt::Archive p;
        if (sources.empty() || !svrfmt::ArchiveOpen(sources.front(), p, nullptr))
          break;
        out_pac = p;
        for (size_t i = out_pac.root.kids.size(); i-- > 0;)
          svrfmt::ArchiveRemove(out_pac.root, i);
        have_template = true;
      }
      char name[8];
      snprintf(name, sizeof(name), "%04d", mp.superstar);
      for (int k = 0; k < 3; ++k) {
        const std::string group = std::string("SSF") + char('A' + k);
        if (mp.dds[hd][k].empty() || !media_given.insert(group + name).second || Find(out_pac.root, group.c_str(), name))
          continue;
        if (!svrfmt::ArchiveAdd(out_pac.root, group, name, 0, svrfmt::BpeEncode(mp.dds[hd][k]), &e))
          return fail(mp.key + ": portrait: " + e);
      }
    }
    if (have_template && !out_pac.root.kids.empty()) {
      svrfmt::ArchiveTouch(out_pac.root);
      portraits[hd] = svrfmt::ArchiveSave(out_pac);
    }
  }
  // 4b. Moves to add: the records into a copy of misc.pac, the motions into m_dlcNN.pac.
  Bytes misc_out, moves_out, m3_out, mvmot_out;
  {
    std::vector<const NewMove *> adds;
    std::set<int> taken;
    for (const NewMove *m : all_new_moves)
      if (m->waze.size() == 160 && !m->low.empty() && !m->high.empty() && taken.insert(m->number).second)
        adds.push_back(m);
    svrfmt::Archive misc;
    ArcNode *waze = nullptr;
    if (!adds.empty() && svrfmt::ArchiveOpen(in.misc, misc, nullptr))
      for (auto &k : misc.root.kids)
        if (k.group == "MOVS" && k.name.rfind("WAZE", 0) == 0)
          waze = &k;
    if (waze) {
      Bytes t = svrfmt::ArchiveData(*waze);
      // the records it has (by number) and where the named ones are
      std::set<int> have;
      for (size_t o = 0x430; o + 160 <= t.size(); o += 160)
        if (t[o + 0x10])
          have.insert(t[o + 0x90] << 8 | t[o + 0x91]);
      auto name_at = [&](size_t o) { return std::string(reinterpret_cast<const char *>(&t[o + 0x10]), strnlen(reinterpret_cast<const char *>(&t[o + 0x10]), 0x40)); };
      auto lower = [](std::string x) {
        for (auto &c : x)
          c = char(std::tolower(static_cast<unsigned char>(c)));
        return x;
      };
      std::vector<const NewMove *> added;
      for (const NewMove *m : adds) {
        if (have.count(m->number) || t.size() < 0x430)
          continue;  // (the game has it: an installed DLC's move)
        const std::string name = lower(std::string(reinterpret_cast<const char *>(&m->waze[0x10]), strnlen(reinterpret_cast<const char *>(&m->waze[0x10]), 0x40)));
        size_t at = 0x430;  // (in name order, as the game's packs insert theirs)
        while (at + 160 <= t.size() && t[at + 0x10] && lower(name_at(at)) < name)
          at += 160;
        t.insert(t.begin() + long(at), m->waze.begin(), m->waze.end());
        Le16(t, 4, uint16_t((t[4] | t[5] << 8) + 1));
        for (int bit = 0; bit < 128; ++bit)
          if ((m->waze[size_t(bit / 8)] >> (bit % 8)) & 1) {
            const size_t c = 0x08 + 2 * size_t(bit);
            Le16(t, c, uint16_t((t[c] | t[c + 1] << 8) + 1));
          }
        have.insert(m->number);
        added.push_back(m);
      }
      if (!added.empty()) {
        svrfmt::ArchiveReplace(*waze, t);
        svrfmt::ArchiveTouch(misc.root);
        misc_out = svrfmt::ArchiveSave(misc);
        // m_dlcNN.pac: ZMOT/CA(NN + 6), {top: {2i: {motion: light}, 2i + 1: {motion: full}}}, in chEtc.pac's kind of pac
        std::vector<svrfmt::PachEntry> pairs;
        for (const NewMove *m : added) {
          const uint32_t motion = uint32_t(((m->number & 0xFF) << 8) | (m->number >> 8));
          // (the light record BPE-compressed, the full one plain: so are all 5 544 pairs of the disc's ZMOT/CA01-CA08
          // and the packs'; a plain light record left the wrestlers still through the move, 2026-11-08)
          // (and the light record is the full one: the game finds an added motion's light record, not its full one -
          // a copy of Suplex 3 played coarse in a match and not at all in the moveset editor's preview; with its full
          // record in both places it played as the game's own, seen in game 2026-11-08. Why the full one isn't found:
          // not known yet)
          const Bytes high = svrfmt::IsBpe(m->high) ? svrfmt::Unpack(m->high) : m->high;
          const Bytes low = svrfmt::BpeEncode(high);
          pairs.push_back({uint32_t(pairs.size()), svrfmt::PachWrite({{motion, low}})});
          pairs.push_back({uint32_t(pairs.size()), svrfmt::PachWrite({{motion, high}})});
        }
        svrfmt::Epac like, out;
        char bank[8];
        // (the game loads every /ZMOT/CA00..CA19 that exists, wherever it is (sub_822B65xx, the loop at 0x822B665C):
        // the disc has CA01-CA08, the game's packs 3 and 4 CA09 and CA10; ours never below CA11, whatever its number)
        const int ca = std::min(19, std::max(pack, 5) + 6);
        snprintf(bank, sizeof(bank), "CA%02d", ca);
        // The top id: a motion group's own number, unique across the banks (the disc's CA01-CA08 use 0-185, pack 3's
        // CA09 186, pack 4's CA10 187: 177 + the bank). It was 180 + the pack (185 for pack 5 = a group of the disc's
        // CA03): the game took the disc's group and never found an added move's motion - even an exact copy of a game
        // move froze both wrestlers (in-game controls, 2026-11-08; Mankind's Mandible Claw, "seen in game", was pack
        // 4's own)
        const Bytes tree = svrfmt::PachWrite({{uint32_t(177 + ca), svrfmt::PachWrite(pairs)}});
        // ... and beside their WWE '12 template move in the game's situation sets that hold it (zmvm_add.h, LA Max's
        // method). The template: the game's move whose record the added one was made from (svr_moves.h,
        // model_moves.h: the model's record, its name, number and category bits its own - bytes 0x50-0x8F the
        // same), of the same hundred if one is; a move made otherwise (an older mod's WWE '13 move) has none.
        std::vector<svrfmt::EpacEntry> sets;
        if (in.m_pac) {
          std::set<int> added_numbers;
          for (const NewMove *m : added)
            added_numbers.insert(m->number);
          std::vector<Bytes> highs;
          std::vector<zmvm_add::Add> zadds;
          highs.reserve(added.size());
          for (const NewMove *m : added) {
            const int motion = ((m->number & 0xFF) << 8) | (m->number >> 8);
            int model = 0;
            for (size_t o = 0x430; o + 160 <= t.size(); o += 160) {
              const int n = t[o + 0x90] << 8 | t[o + 0x91];
              if (!t[o + 0x10] || added_numbers.count(n) || memcmp(&t[o + 0x50], &m->waze[0x50], 0x40) != 0)
                continue;
              const int mo = ((n & 0xFF) << 8) | (n >> 8);
              if (!model || (mo / 100 == motion / 100 && model / 100 != motion / 100))
                model = mo;
            }
            highs.push_back(svrfmt::IsBpe(m->high) ? svrfmt::Unpack(m->high) : m->high);
            zadds.push_back({motion, model, nullptr});
          }
          for (size_t i = 0; i < zadds.size(); ++i)
            zadds[i].high = &highs[i];
          std::string zlog;
          sets = zmvm_add::Make(in.m_pac, in.m_pac_size, zadds, &zlog);
          if (in.zmvm_log)
            *in.zmvm_log = zlog;
        }
        if (svrfmt::EpacRead(in.chetc, like) && !like.groups.empty()) {
          out.header = like.header;
          out.epk8 = like.epk8;
          out.wide = like.wide;
          out.toc_extra = like.toc_extra;
          svrfmt::EpacGroup g;
          g.type = "ZMOT";
          g.number = like.groups[0].number;
          g.extra = 0;
          g.entries.push_back({bank, tree, 0});
          out.groups.push_back(std::move(g));
          if (!sets.empty()) {
            svrfmt::EpacGroup z;
            z.type = "ZMVM";
            z.number = like.groups[0].number;
            z.extra = 0;
            z.entries = std::move(sets);
            out.groups.push_back(std::move(z));
          }
          moves_out = svrfmt::EpacWrite(out);
        }
        if (moves_out.empty())
          misc_out.clear();  // (records without their motions: neither)
        // m3.pac: the motions' parameters (m3_params.h) - without them the game doesn't play an added move: a copy of
        // the latest m3.pac with their rows (packs 3 and 4 ship theirs the same way)
        std::vector<std::pair<int, m3_params::Rows>> rows;
        for (const NewMove *m : added) {
          m3_params::Rows r;
          if (!m->m3.empty() && m3_params::Read(m->m3, r) && !r.empty())
            rows.push_back({((m->number & 0xFF) << 8) | (m->number >> 8), std::move(r)});
        }
        if (!moves_out.empty() && !rows.empty() && !in.m3.empty())
          m3_out = m3_params::Insert(in.m3, rows);
        // menu\mvMot.pac (MTDA/WAZA): the moveset editor's preview, a text script by motion number ("0,0,motn,50176,..."
        // places both people, plays the motion, quits at a frame) - without one the preview stayed empty (2026-11-08);
        // pack 4 ships its own copy with its moves' scripts. Each entry: BPE(PACH {0: BPE(script)}), ids in order.
        svrfmt::Archive mv;
        if (!moves_out.empty() && !in.mvmot.empty() && svrfmt::ArchiveOpen(in.mvmot, mv, nullptr) && !mv.root.kids.empty()) {
          std::vector<svrfmt::PachEntry> scripts;
          bool changed = false;
          if (svrfmt::PachRead(svrfmt::Unpack(svrfmt::ArchiveData(mv.root.kids[0])), scripts))
            for (const NewMove *m : added) {
              const uint32_t motion = uint32_t(((m->number & 0xFF) << 8) | (m->number >> 8));
              if (m->mvmot.empty() || std::any_of(scripts.begin(), scripts.end(), [&](const auto &e) { return e.id == motion; }))
                continue;
              const auto at = std::find_if(scripts.begin(), scripts.end(), [&](const auto &e) { return e.id > motion; });
              scripts.insert(at, {motion, svrfmt::BpeEncode(svrfmt::PachWrite({{0, svrfmt::BpeEncode(m->mvmot)}}))});
              changed = true;
            }
          if (changed) {
            svrfmt::ArchiveReplace(mv.root.kids[0], svrfmt::PachWrite(scripts));
            svrfmt::ArchiveTouch(mv.root);
            mvmot_out = svrfmt::ArchiveSave(mv);
          }
        }
      }
    }
  }
  // 4b''. Motions alone (motions mods, Inputs::extra_motions: the WWE '13 I Quit referee, 1.4): into the same bank as
  // the added moves (made here if none), their rows into the m3.pac copy; no move record, nothing in the move lists.
  if (!in.extra_motions.empty()) {
    std::vector<svrfmt::PachEntry> extra;
    std::vector<std::pair<int, m3_params::Rows>> extra_rows;
    // (into a game's group first: its bank copied, the motions added to the group's light and full lists)
    std::vector<svrfmt::EpacEntry> bank_copies;
    std::set<const ExtraMotion *> in_bank;
    std::map<std::string, std::vector<const ExtraMotion *>> by_bank;
    for (const ExtraMotion &x : in.extra_motions)
      if (!x.bank.empty() && x.group >= 0 && x.motion > 0 && x.motion <= 0xFFFF && !x.high.empty())
        by_bank[x.bank].push_back(&x);
    Bytes mhead;
    std::vector<svrfmt::EpacRow> mrows;
    if (!by_bank.empty() && in.m_pac &&
        in.m_pac(0, uint32_t(std::min<uint64_t>(in.m_pac_size, 0x8000)), mhead) &&
        svrfmt::EpacTable(mhead, in.m_pac_size, mrows))
      for (const auto &[bank, list] : by_bank) {
        const auto row = std::find_if(mrows.begin(), mrows.end(), [&](const auto &r) {
          std::string n = r.name;
          while (!n.empty() && (n.back() == ' ' || n.back() == 0))
            n.pop_back();
          return r.group.rfind("ZMOT", 0) == 0 && n == bank;
        });
        Bytes raw;
        std::vector<svrfmt::PachEntry> tops;
        if (row == mrows.end() || !in.m_pac(row->offset, row->size, raw) || !svrfmt::PachRead(svrfmt::Unpack(raw), tops))
          continue;
        bool any = false;
        for (auto &t : tops) {
          std::vector<svrfmt::PachEntry> kids;
          if (!svrfmt::PachRead(svrfmt::Unpack(t.data), kids) || kids.size() < 2)
            continue;
          bool here = false;
          for (size_t k = 0; k + 1 < kids.size(); k += 2) {  // (the first pair: light, full)
            std::vector<svrfmt::PachEntry> lo, hi;
            if (!svrfmt::PachRead(svrfmt::Unpack(kids[k].data), lo) || !svrfmt::PachRead(svrfmt::Unpack(kids[k + 1].data), hi))
              break;
            for (const ExtraMotion *x : list) {
              if (int(t.id) != x->group || in_bank.count(x) ||
                  std::any_of(lo.begin(), lo.end(), [&](const auto &e) { return int(e.id) == x->motion; }))
                continue;
              const Bytes high = NumberedMotion(svrfmt::IsBpe(x->high) ? svrfmt::Unpack(x->high) : x->high, x->motion);
              // (the group's full records are "ZLIB" ones: the motion queue's loader, sub_821D7E78 -> sub_827E1248,
              // takes nothing else - a plain record stayed "asked" for ever, the motion never played, 2026-11-14)
              const bool zlib = !hi.empty() && hi[0].data.size() >= 4 && !memcmp(hi[0].data.data(), "ZLIB", 4);
              lo.push_back({uint32_t(x->motion), svrfmt::BpeEncode(high)});
              hi.push_back({uint32_t(x->motion), zlib ? ZlibRecord(high) : high});
              in_bank.insert(x);
              here = true;
            }
            if (here) {
              auto by_id = [](const auto &a, const auto &b) { return a.id < b.id; };
              std::sort(lo.begin(), lo.end(), by_id);
              std::sort(hi.begin(), hi.end(), by_id);
              const Bytes l = svrfmt::PachWrite(lo), h = svrfmt::PachWrite(hi);
              kids[k].data = svrfmt::IsBpe(kids[k].data) ? svrfmt::BpeEncode(l) : l;
              kids[k + 1].data = svrfmt::IsBpe(kids[k + 1].data) ? svrfmt::BpeEncode(h) : h;
            }
            break;
          }
          if (here) {
            const Bytes pk = svrfmt::PachWrite(kids);
            t.data = svrfmt::IsBpe(t.data) ? svrfmt::BpeEncode(pk) : pk;
            any = true;
          }
        }
        if (!any)
          continue;
        svrfmt::EpacEntry e;
        e.name = bank;
        for (auto &c : e.name)
          c = char(std::tolower(static_cast<unsigned char>(c)));
        const Bytes pt = svrfmt::PachWrite(tops);
        e.data = svrfmt::IsBpe(raw) ? svrfmt::BpeEncode(pt) : pt;
        bank_copies.push_back(std::move(e));
      }
    for (const ExtraMotion &x : in.extra_motions) {
      if (x.motion <= 0 || x.motion > 0xFFFF || x.high.empty())
        continue;
      if (in_bank.count(&x)) {  // (its rows all the same)
        m3_params::Rows r;
        if (!x.m3.empty() && m3_params::Read(x.m3, r) && !r.empty())
          extra_rows.push_back({x.motion, std::move(r)});
        continue;
      }
      const Bytes high = NumberedMotion(svrfmt::IsBpe(x.high) ? svrfmt::Unpack(x.high) : x.high, x.motion);
      extra.push_back({0, svrfmt::PachWrite({{uint32_t(x.motion), svrfmt::BpeEncode(high)}})});  // (as the moves': 4b)
      extra.push_back({0, svrfmt::PachWrite({{uint32_t(x.motion), high}})});
      m3_params::Rows r;
      if (!x.m3.empty() && m3_params::Read(x.m3, r) && !r.empty())
        extra_rows.push_back({x.motion, std::move(r)});
    }
    svrfmt::Epac out;
    bool made = false;
    if (!extra.empty() && !moves_out.empty() && svrfmt::EpacRead(moves_out, out)) {
      for (auto &g : out.groups)  // (the added moves' bank: its top's pairs, ours after them)
        if (g.type == "ZMOT" && !g.entries.empty()) {
          std::vector<svrfmt::PachEntry> tops, pairs;
          if (!svrfmt::PachRead(svrfmt::Unpack(g.entries[0].data), tops) || tops.empty() ||
              !svrfmt::PachRead(svrfmt::Unpack(tops[0].data), pairs))
            break;
          for (auto &p : extra)
            pairs.push_back({uint32_t(pairs.size()), std::move(p.data)});
          tops[0].data = svrfmt::PachWrite(pairs);
          g.entries[0].data = svrfmt::PachWrite(tops);
          made = true;
          break;
        }
      if (made)
        moves_out = svrfmt::EpacWrite(out);
    } else if (!extra.empty() && moves_out.empty()) {
      svrfmt::Epac like;
      if (svrfmt::EpacRead(in.chetc, like) && !like.groups.empty()) {
        for (size_t i = 0; i < extra.size(); ++i)
          extra[i].id = uint32_t(i);
        const int ca = std::min(19, std::max(pack, 5) + 6);  // (as 4b: the bank's name and top id)
        char bank[8];
        snprintf(bank, sizeof(bank), "CA%02d", ca);
        out.header = like.header;
        out.epk8 = like.epk8;
        out.wide = like.wide;
        out.toc_extra = like.toc_extra;
        svrfmt::EpacGroup g;
        g.type = "ZMOT";
        g.number = like.groups[0].number;
        g.extra = 0;
        g.entries.push_back({bank, svrfmt::PachWrite({{uint32_t(177 + ca), svrfmt::PachWrite(extra)}}), 0});
        out.groups.push_back(std::move(g));
        moves_out = svrfmt::EpacWrite(out);
        made = true;
      }
    }
    if (!bank_copies.empty()) {
      svrfmt::Epac with;
      if (!moves_out.empty() && svrfmt::EpacRead(moves_out, with)) {
        for (auto &g : with.groups)
          if (g.type == "ZMOT") {
            for (auto &b : bank_copies)
              g.entries.push_back(std::move(b));
            break;
          }
        moves_out = svrfmt::EpacWrite(with);
      } else if (moves_out.empty()) {
        svrfmt::Epac like;
        if (svrfmt::EpacRead(in.chetc, like) && !like.groups.empty()) {
          with.header = like.header;
          with.epk8 = like.epk8;
          with.wide = like.wide;
          with.toc_extra = like.toc_extra;
          svrfmt::EpacGroup g;
          g.type = "ZMOT";
          g.number = like.groups[0].number;
          g.extra = 0;
          g.entries = std::move(bank_copies);
          with.groups.push_back(std::move(g));
          moves_out = svrfmt::EpacWrite(with);
        }
      }
      made = !moves_out.empty();
    }
    if (made && !extra_rows.empty()) {
      const Bytes &base_m3 = m3_out.empty() ? in.m3 : m3_out;
      if (!base_m3.empty())
        m3_out = m3_params::Insert(base_m3, extra_rows, true);  // (a motions mod: its sets may name each other)
    }
    if (why && !made)
      *why += (why->empty() ? "" : "; ") + std::string("the motions mods' motions could not be added");
  }
  // 4b'. The attires' own names: their text numbers (Attire::label_id) in their slot of the COS lines below.
  std::map<std::string, uint32_t> label_ids;  // attire entry -> its text's number (the first mod's)
  for (const auto &at : attires)
    if (at.label_id && !label_ids.count(at.entry))
      label_ids[at.entry] = at.label_id;
  // 4c. Superstars with more than one attire in their model ("000NNNA2", A = 0-3): their line in misc.pac's attire
  // table "COS" (BATS/INIT and BATH/INIT, children 5 and 201: "COS\0", u32 count, then 40-byte lines {u32 superstar,
  // u32 attires, 4 x {u32 name string, i32 unlock (-1: unlocked)}}, by superstar number; the game's own superstars
  // only: an added one had 1 attire). And the game's superstars given a new attire by an attire mod: their line's count
  // raised to it (the select screen offers that many, 2026-11-01).
  {
    std::vector<std::pair<int, int>> counts;  // (slot, attires)
    std::map<int, int> raises;                // (a game's superstar, attires at least)
    for (const auto &at : attires)
      if (at.added && at.entry.size() == 8 && at.entry[6] >= '0' && at.entry[6] <= '3' && !given_to_added.count(at.entry))
        raises[at.superstar] = std::max(raises[at.superstar], at.entry[6] - '0' + 1);
    for (size_t i = 0; i < stars.size(); ++i) {
      svrfmt::Archive ch;
      int n = 0;
      if (svrfmt::ArchiveOpen(models[i], ch, nullptr))
        for (const auto &k : ch.root.kids)
          if (k.name.size() == 8 && k.name[7] == '2' && k.name[6] >= '0' && k.name[6] <= '3')
            n = std::max(n, k.name[6] - '0' + 1);
      if (n > 1)
        counts.push_back({stars[i].slot, n});
    }
    svrfmt::Archive misc;
    if ((!counts.empty() || !raises.empty() || !label_ids.empty()) &&
        svrfmt::ArchiveOpen(misc_out.empty() ? in.misc : misc_out, misc, nullptr)) {
      bool changed = false;
      for (auto &k : misc.root.kids) {
        if ((k.group != "BATS" && k.group != "BATH") || k.name.rfind("INIT", 0) != 0 || !svrfmt::ArchiveExpand(k))
          continue;
        for (auto &c : k.kids) {
          Bytes t = svrfmt::ArchiveData(c);
          if ((c.id != 5 && c.id != 201) || t.size() < 8 || memcmp(t.data(), "COS", 4))
            continue;
          uint32_t count = svrfmt::Le32(&t[4]);
          // (the game has no "ATTIRE 2" text: ORIGINAL ATTIRE, Wrestling Gear, T-Shirt, Civilian Clothes)
          static const uint32_t names[4] = {9, 11, 13, 10};
          auto lines = counts;  // (+ the raised superstars without a line: a whole one)
          for (const auto &[superstar, n] : raises) {
            size_t at = 8;
            bool found = false;
            for (uint32_t r = 0; r < count && at + 40 <= t.size(); ++r, at += 40) {
              if (svrfmt::Le32(&t[at]) != uint32_t(superstar))
                continue;
              found = true;
              const uint32_t had = svrfmt::Le32(&t[at + 4]);
              if (uint32_t(n) > had && had >= 1) {
                svrfmt::PutLe32(&t[at + 4], uint32_t(n));
                for (uint32_t a = had; a < uint32_t(n); ++a) {  // (its new ones: a name its others don't use)
                  uint32_t name = names[a];
                  for (uint32_t u : names) {
                    bool used = false;
                    for (uint32_t b = 0; b < a; ++b)
                      used |= svrfmt::Le32(&t[at + 8 + b * 8]) == u;
                    if (!used) {
                      name = u;
                      break;
                    }
                  }
                  svrfmt::PutLe32(&t[at + 8 + a * 8], name);
                  svrfmt::PutLe32(&t[at + 12 + a * 8], 0xFFFFFFFFu);
                }
              }
              break;
            }
            if (!found)
              lines.push_back({superstar, n});
          }
          for (const auto &[slot, n] : lines) {
            Bytes line(40, 0);
            svrfmt::PutLe32(&line[0], uint32_t(slot));
            svrfmt::PutLe32(&line[4], uint32_t(n));
            for (int a = 0; a < 4; ++a) {
              svrfmt::PutLe32(&line[8 + size_t(a) * 8], a < n ? names[a] : 0);
              svrfmt::PutLe32(&line[12 + size_t(a) * 8], a < n ? 0xFFFFFFFFu : 0);
            }
            size_t at = 8;
            bool same = false;
            for (uint32_t r = 0; r < count; ++r, at += 40) {
              const uint32_t id = svrfmt::Le32(&t[at]);
              same = id == uint32_t(slot);
              if (id >= uint32_t(slot))
                break;
            }
            if (same) {
              std::copy(line.begin(), line.end(), t.begin() + long(at));
            } else {
              t.insert(t.begin() + long(at), line.begin(), line.end());
              svrfmt::PutLe32(&t[4], ++count);
            }
          }
          // (the attires with their own name: that text in their slot)
          for (const auto &[entry, id] : label_ids) {
            const uint32_t superstar = uint32_t(atoi(entry.substr(0, 6).c_str())), a = uint32_t(entry[6] - '0');
            for (uint32_t r = 0, at = 8; r < count && at + 40 <= t.size(); ++r, at += 40)
              if (svrfmt::Le32(&t[at]) == superstar && a < 4)
                svrfmt::PutLe32(&t[at + 8 + a * 8], id);
          }
          svrfmt::ArchiveReplace(c, t);
          changed = true;
        }
        svrfmt::ArchiveTouch(k);
      }
      if (changed) {
        svrfmt::ArchiveTouch(misc.root);
        misc_out = svrfmt::ArchiveSave(misc);
      }
    }
  }
  // 4d. Superstar Threads: the game lists a superstar there when the parts table EDIT/SSTL has his record. Each pack
  // brings the whole table again (edit\edit_dlcNN.pac, EDIT/SSTL alone; the disc's is in edit\edit.pac): u16 count,
  // then 484-byte records by superstar number {u32 superstar, 48 x u32 part name string (4 attires x 12, -1: none),
  // the parts' colour zones and default colours}. An added superstar gets his base's record (the zones are the
  // base's Mask1-3: right for a model made over the base, the closest guess for a ported one).
  Bytes edit_out;
  if (!in.edit.empty()) {
    svrfmt::Archive ed;
    bool added = false;
    if (svrfmt::ArchiveOpen(in.edit, ed, nullptr)) {
      std::vector<svrfmt::ArcNode> keep;
      for (auto &k : ed.root.kids) {
        if (k.group.rfind("EDIT", 0) != 0 || k.name.rfind("SSTL", 0) != 0 || !svrfmt::ArchiveExpand(k))
          continue;
        for (auto &c : k.kids) {
          Bytes t = svrfmt::ArchiveData(c);
          constexpr size_t kRec = 484;
          if (c.id != 0 || t.size() < 2 || t.size() < 2 + kRec * size_t(t[0] | t[1] << 8))
            continue;
          size_t count = size_t(t[0] | t[1] << 8);
          t.resize(2 + kRec * count);
          auto find = [&](uint32_t id) {
            for (size_t r = 0; r < count; ++r)
              if (svrfmt::Le32(&t[2 + r * kRec]) == id)
                return r;
            return count;
          };
          for (const auto &st : stars) {
            const size_t b = find(uint32_t(st.base));
            if (b == count)
              continue;
            Bytes rec(t.begin() + long(2 + b * kRec), t.begin() + long(2 + (b + 1) * kRec));
            svrfmt::PutLe32(rec.data(), uint32_t(st.slot));
            const size_t own = find(uint32_t(st.slot));
            if (own != count) {
              std::copy(rec.begin(), rec.end(), t.begin() + long(2 + own * kRec));
            } else {
              size_t at = 0;
              while (at < count && svrfmt::Le32(&t[2 + at * kRec]) < uint32_t(st.slot))
                ++at;
              t.insert(t.begin() + long(2 + at * kRec), rec.begin(), rec.end());
              ++count;
            }
            added = true;
          }
          t[0] = uint8_t(count);
          t[1] = uint8_t(count >> 8);
          svrfmt::ArchiveReplace(c, t);
        }
        svrfmt::ArchiveTouch(k);
        keep.push_back(k);
      }
      if (added && keep.size() == 1) {
        ed.root.kids = std::move(keep);  // (from the disc's edit.pac: the table alone, as a pack's)
        svrfmt::ArchiveTouch(ed.root);
        edit_out = svrfmt::ArchiveSave(ed);
      }
    }
  }
  // 4c. Themes: our package sound\DLC_NN.pck (its bank Music_DLC_NN), and the latest sound pac with its header record.
  Bytes music_pck, sound_out;
  {
    std::vector<wwise::Theme> themes;
    for (const auto &st : stars)
      if (!st.theme.empty())
        themes.push_back({MusicNumber(st), st.theme});
    for (const auto &mv : movesets)
      if (!mv.theme.empty())
        themes.push_back({MusicNumber(mv), mv.theme});
    Bytes pckh;
    std::string w;
    if (!themes.empty() && !wwise::MusicPackage(in.music, pack, themes, music_pck, pckh, &w)) {
      music_pck.clear();
      if (why)
        *why = "themes left out: " + w;  // (not a failure: the pack is made without them)
    }
    if (!music_pck.empty() && !in.sound_pac.empty()) {
      svrfmt::Archive sp;
      ArcNode *group = nullptr;
      if (svrfmt::ArchiveOpen(in.sound_pac, sp, nullptr))
        for (auto &k : sp.root.kids)
          if (k.name == "PCKH" && svrfmt::ArchiveExpand(k))
            group = &k;
      if (group) {
        const uint32_t id = uint32_t(100 + pack);
        bool done = false;
        for (auto &k : group->kids)
          if (k.id == id)
            svrfmt::ArchiveReplace(k, pckh), k.stored = ZlibRecord(pckh), done = true;
        if (!done)
          if (ArcNode *k = svrfmt::ArchiveAdd(*group, "", "", id, pckh, nullptr))
            k->stored = ZlibRecord(pckh), done = true;
        if (done) {
          svrfmt::ArchiveTouch(*group);
          svrfmt::ArchiveTouch(sp.root);
          sound_out = svrfmt::ArchiveSave(sp);
        }
      }
    }
  }
  // 5. The files, their directories and the catalog.
  struct Entry {
    std::string path;
    int hd, sd;
    const Bytes *data;
  };
  // The videos first, as in the game's packs: listed, with no directory (no index).
  std::vector<Entry> entries;
  for (const auto &st : stars)
    if (!st.movie.empty() && st.movie_number > 0 && st.movie_number < 1000) {
      char movie[40];
      snprintf(movie, sizeof(movie), "movies/titantron/%03d.bik", st.movie_number);
      entries.push_back({movie, -1, -1, &st.movie});
    }
  entries.push_back({"pac/DLC.pac", 0, 0, &dlc_out});
  int next = 1;
  if (!portraits[1].empty())
    entries.push_back({"pac/DLC_HD_dlc" + std::string(tag) + ".pac", next, -1, &portraits[1]});
  if (!portraits[0].empty())
    entries.push_back({"pac/DLC_SD_dlc" + std::string(tag) + ".pac", -1, next, &portraits[0]});
  if (!portraits[0].empty() || !portraits[1].empty())
    ++next;
  for (size_t i = 0; i < stars.size(); ++i, ++next)
    entries.push_back({"pac/ch/ch" + std::to_string(stars[i].slot) + "_dlc" + tag + ".pac", next, next, &models[i]});
  for (const auto &[superstar, file] : attire_files) {
    entries.push_back({"pac/ch/ch" + std::to_string(superstar) + "_dlc" + tag + ".pac", next, next, &file});
    ++next;
  }
  if (!audience_out.empty()) {
    entries.push_back({"pac/audience_dlc" + std::string(tag) + ".pac", next, next, &audience_out});
    ++next;
  }
  if (!moves_out.empty()) {
    entries.push_back({"pac/m_dlc" + std::string(tag) + ".pac", next, next, &moves_out});
    ++next;
  }
  if (!misc_out.empty()) {  // (moves added, or added superstars' attire lines)
    entries.push_back({"pac/misc.pac", next, next, &misc_out});
    ++next;
  }
  if (!m3_out.empty()) {  // (the added moves' motion parameters)
    entries.push_back({"pac/m3.pac", next, next, &m3_out});
    ++next;
  }
  if (!mvmot_out.empty()) {  // (their previews in the moveset editor)
    entries.push_back({"pac/menu/mvMot.pac", next, next, &mvmot_out});
    ++next;
  }
  entries.push_back({"pac/ch/chEtc.pac", next, next, &etc_out});
  ++next;
  if (!edit_out.empty()) {
    entries.push_back({"pac/edit/edit_dlc" + std::string(tag) + ".pac", next, next, &edit_out});
    ++next;
  }
  if (!sound_out.empty())
    entries.push_back({"pac/sound_dlc_" + std::string(tag) + ".pac", next, next, &sound_out});
  if (!music_pck.empty())  // (last and with no directory, as the game's packs list theirs)
    entries.push_back({"sound/DLC_" + std::string(tag) + ".pck", -1, -1, &music_pck});
  for (int hd = 0; hd < 2; ++hd) {
    Bytes arc;
    for (const auto &en : entries) {
      const int index = hd ? en.hd : en.sd;
      if (index >= 0)
        ArcAppend(arc, *en.data, index);
    }
    for (int i = 0; i < 4; ++i)
      arc.push_back(0xFF);
    files.push_back({hd ? "info/catalog_hd.arc" : "info/catalog_sd.arc", std::move(arc)});
  }
  Bytes cat(0x18 + 0x40 * rows.size(), 0);
  memcpy(cat.data(), "DLCC", 4);
  Le16(cat, 4, 2);
  Le16(cat, 6, 0x18);
  Le32(cat, 8, uint32_t(pack));
  Le16(cat, 12, uint16_t(rows.size()));
  Le16(cat, 14, uint16_t(entries.size()));
  for (size_t i = 0; i < rows.size(); ++i) {
    const size_t r = 0x18 + 0x40 * i;
    Le16(cat, r, 0x40);
    Le16(cat, r + 2, uint16_t(i + 1));
    Le16(cat, r + 4, uint16_t(rows[i].kind));
    Le16(cat, r + 6, uint16_t(pack));
    Le16(cat, r + 8, uint16_t(i));
    Le16(cat, r + 10, uint16_t(i));
    Le32(cat, r + 0x10, uint32_t(rows[i].id));
    Le32(cat, r + 0x14, uint32_t(rows[i].sub));
    const std::string name = Latin1(rows[i].name).substr(0, 31);
    memcpy(&cat[r + 0x20], name.data(), name.size());
  }
  for (const auto &en : entries) {
    std::string p = en.path;
    for (auto &c : p)
      if (c == '/')
        c = char(92);  // (the game's paths use backslashes)
    cat.push_back(uint8_t(7 + p.size()));
    cat.push_back(0);
    cat.push_back(uint8_t(en.hd));
    cat.push_back(uint8_t(en.hd >> 8));
    cat.push_back(uint8_t(en.sd));
    cat.push_back(uint8_t(en.sd >> 8));
    cat.push_back(uint8_t(p.size()));
    cat.insert(cat.end(), p.begin(), p.end());
  }
  files.push_back({"info/catalog.dlc", std::move(cat)});
  for (const auto &en : entries)
    files.push_back({en.path, *en.data});
  return true;
}

}  // namespace superstar_pack
