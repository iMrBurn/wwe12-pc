// WWE '12: added superstars (docs/mod_maker.md, "Ajouter des catcheurs"). At startup, after the DLC packs are
// installed and before the game lists them, the superstar mods (mods\.svrmods\Superstars\<id>, type=superstar,
// not disabled: manifest name=, base=NNN; optional in superstar\: ch.pac, titantron.bik, its portraits SSFA_HD.dds ...
// SSFC_SD.dds) become one more DLC pack, WWE12PCMODS, made by
// modmaker/superstar_pack.h from the player's own files: the latest installed pack's (else the disc's) chEtc.pac,
// DLC.pac and portraits, the base superstars' models when a mod has none. Each mod keeps its number from one start
// to the next (Documents\wwe12\superstar_slots.txt: "<mod>=<number>"), so a save's records never move. The pack is
// written again only when its contents change (then the game's cache, made from the packs present, is emptied as
// for a new DLC: wwe12_dlc.cpp). A save made with added superstars needs them in the pack (else the game refuses it:
// "downloadable content missing or damaged"), so the pack is never removed, and a superstar it holds whose mod is gone
// keeps it as it was (a warning in the log and Documents\wwe12\mods_warning.txt, shown by the launcher) until the
// Mod Maker's CHECK MODS takes him out of the pack's list (wwe12pc_stars.txt). Before the pack changes, the save is
// copied (Documents\wwe12\SaveBackups, as the launcher's automatic backups).
//
// Entrance videos. An added superstar plays its base's entrance, whose script names the video to show (titantron
// on top, minitron below): sub_828F2410 reads that number (command + 172, from sub_828D83B8; 999 = the superstar's own,
// for created ones), and sub_82A316A0(n) opens movies/titantron/%03d.bik (the packs first).
// A mod's superstar/titantron.bik goes into the pack under a number no other video has, and when an entrance video
// is opened for that superstar (the one entering: sub_828CEF58(sub_828C21A8()) -> {+8 set, +16 place}, its Superstar
// sub_8267CD30(sub_823F8270(place)) + 16 = number x 100 + attire), the path is made with that number instead.
//
// Moves mods (mods\.svrmods\Moves\<id>, type=moves, superstar=NNN: the Mod Maker's MOVES & ENTRANCES page,
// 2026-11-03): a superstar the game has gets another superstar's moves (moves=, superstar\moves\ for the moves WWE '12
// hasn't), entrance (entrance_own=, superstar\entrance\: served by wwe12_arena_pages.cpp) and theme (superstar\theme.wem,
// played under his entrance's number): his CHAR / PRO record in the pack's chEtc.pac (superstar_pack.h, Moveset), and
// the save's own copy of it made again at the select screen when it isn't the mod's yet (below: a moveset edited in the
// game stays). The pack is made for these mods alone too.

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/filesystem/vfs.h>
#include <rex/runtime.h>

#include "core/logging.h"
#include "core/memory_helpers.h"
#include "svr_hook.h"

#include "../modmaker/menu_pictures.h"
#include "wwe12_show_banner.h"
#include "wwe12_mod_merge.h"
#include "../modmaker/superstar_pack.h"
#include "../modmaker/svrfmt/jboy.h"

REXCVAR_DECLARE(bool, wwe12_iquit);                // wwe12_match_modes.cpp
REXCVAR_DECLARE(bool, wwe12_announcer_climb);
REXCVAR_DECLARE(bool, wwe12_iquit_wwe13_motions);  // wwe12_iquit.cpp
// WWE '13's I Quit files in the exe (wwe12_iquit.cpp): name, bytes
const std::vector<std::pair<std::string, std::vector<uint8_t>>> &Wwe12IQuit13Files();
REXCVAR_DEFINE_BOOL(wwe12_superstar_mods, true, "WWE12",
                    "Added superstars (superstar mods) as a DLC pack made at startup.");
REXCVAR_DEFINE_BOOL(wwe12_added_moves, false, "WWE12",
                    "Superstar and moves mods: their moves WWE '12 hasn't (from other games) added to the game. Off: "
                    "their slots keep the base superstar's moves (the added ones changed shared move data, 2026-11-10).");
REXCVAR_DEFINE_BOOL(wwe12_mods_keep_edits, true, "WWE12",
                    "A mod updated keeps the moves and entrance of its superstar edited in the game (only what "
                    "the player changed; the rest is the mod's new one).");
REXCVAR_DEFINE_BOOL(wwe12_belt_donor, true, "WWE12",
                    "Added superstars with their own model: the waist belt's fit of the game's superstar nearest in build.");

// (wwe12_arena_pages.cpp) a ribbon / wall movie the game can play: 180 frames or more, 1.8 MB at most
bool OwnScreenFits(const std::filesystem::path &p);
void Wwe12DisplayNotice(std::string text, double seconds);  // wwe12_display.cpp: a text on screen
// (wwe12_superstar_looks.cpp) SUPERSTAR LOOKS: a CAW part on a superstar's attire, made at startup
void Wwe12SuperstarLooksAdd(const std::function<bool(const std::string &, svrfmt::Bytes &)> &read_game,
                            const std::function<bool(const std::string &, uint32_t, svrfmt::Bytes &)> &read_head,
                            const std::filesystem::path &user_root, std::vector<superstar_pack::Attire> &attires);

namespace {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr const char *kPackName = "WWE12PCMODS";

std::map<uint32_t, uint32_t> g_movies;  // added superstar -> the number of its own entrance video
std::map<uint32_t, uint32_t> g_movie_base;  // ... -> his base's number (the video his own entrance asks for)
std::map<std::string, uint32_t> g_mod_movies;          // ... by its mod's folder name (wwe12_arena_pages.cpp)
std::set<uint32_t> g_mod_minitrons;  // video numbers whose titantron a VIDEOS mod replaced (sub_82A31538 below)
std::set<std::pair<uint32_t, uint32_t>> g_own_screens;  // (kind: 1 ribbon, 2 wall; its video number) its mod has
std::vector<std::pair<uint32_t, std::string>> g_themes;  // added superstars' own themes: music number, name
// (2.0) an entrance per attire: added superstar -> [0] the entrance, [1] the music, [2] the video number of its attires
// 1-4 (0: its own), from its mod's attire<N>_entrance= / _music= / _titantron= lines (Kaiko's idea, as the game does for
// Cody Rhodes' second attire). Filled once at the start.
using AttireNumbers = std::array<std::array<int, 4>, 3>;
std::map<uint32_t, AttireNumbers> g_attire_entrance;
fs::path g_menu_dir;                    // the dressed menu files of this start, "" = the game's
// The menu pictures mods' layouts (menu_pictures.h), appended to the served MnLayHD.pac / MnLaySD.pac: directory name
// -> {first 2 KB sector, size in 256 bytes} in that copy ([0] HD, [1] SD); answered by the file directory
// (Wwe12MenuPictureEntry, wwe12_arena_pages.cpp).
std::map<std::string, std::pair<uint32_t, uint32_t>> g_menu_entries[2];
// The added arenas' photos (1.4): arena mod folder -> {its picture's name "Uni_arena_Mnn", that name in guest memory}
std::map<std::string, std::pair<std::string, uint32_t>> g_arena_pictures;
// The show mods' pictures (2.0): show mod folder -> its logo, small logo and banner ("PPV_M00", "PPV_M002", "PPVbg_M00"),
// each with its name in guest memory.
std::map<std::string, std::array<std::pair<std::string, uint32_t>, 3>> g_show_pictures;
std::map<uint32_t, Bytes> g_records;    // added superstar -> its record as the save keeps it (286 bytes)
// The game's situation sets (m.pac ZMVM, "STAT", "RUN"...) the pack serves with the added moves, under lowercase names
// (zmvm_add.h), and those names' paths in guest memory for the lookup hook (sub_827D98D8).
std::mutex g_zmvm_mutex;
std::set<std::string> g_zmvm_ours;
std::set<std::string> g_zmot_ours;  // the game's motion banks the pack serves a copy of (motions mods, "/ZMOT/ca07")
std::map<std::string, uint32_t> g_zmot_path_at;
std::map<std::string, uint32_t> g_zmvm_path_at;
fs::path g_relations_file;  // Documents/wwe12/relations_cleared.txt: the added superstars whose Universe relations went
std::map<uint32_t, Bytes> g_moves;      // ... its moves and entrance (CHAR / PRO) as the save keeps them (1068 bytes)
Bytes g_cena_moves;                     // John Cena's (139), as the save keeps them: where they are is checked on his
std::map<uint32_t, Bytes> g_ref_moves;  // every superstar's (the same chEtc.pac's CHAR / PRO), for the check below when
                                        // Cena's alone fails (wwe12_moves_place_check)
// The superstars the moves mods are for (Documents\wwe12\moves_mods.txt, one number a line): this start's, and those
// whose mod is gone since. The save keeps its own copy of their moves and entrance: a gone one's is put back to the
// game's record once (else the save kept the mod's, its entrance a number nothing serves any more), then forgotten.
fs::path g_moves_file;
std::set<uint32_t> g_moves_mods, g_moves_restore;
// The save's copy is made again only when it isn't the mod's yet, so a moveset or entrance edited in the game stays
// (Discord, 2026-11-03: "the movesets and entrances don't save", undone at each select screen): when the mod's own
// changed since it was last made (Documents\wwe12\moves_applied.txt, "<number>=<hash>"), when the copy is another
// superstar's (its bytes past the moves and entrance blocks differ: an added superstar's slot in a save that never had
// him), or when it is still the game's own record (a moves mod's superstar in a save made before the mod).
fs::path g_applied_file;
std::map<uint32_t, uint64_t> g_applied;
// (and what the save's copy held before it was made: "<number>=<hash>:<before>". Found again unchanged, the game
// wasn't saved since (closed or frozen before): made again. Taken for an edit made in the game, Seth Rollins' stale
// copy had no entrance, and the game skipped it, 2026-11-04)
std::map<uint32_t, uint64_t> g_applied_before;
// The same for the added superstars' records (Documents\wwe12\records_applied.txt, "<number>=<hash>:<before>"): the
// save's copy made again only when the mod's record changed since, when the copy is another superstar's, or when it is
// still what it held before it was made (the game not saved since). Made again whenever it differed, the attributes
// edited in the game were undone at each select screen and Universe menu (a player, 2026-11-11: "brands now get saved
// in universe mode but attributes still dont get saved at all").
fs::path g_rec_applied_file;
std::map<uint32_t, uint64_t> g_rec_applied, g_rec_before;
std::map<uint32_t, Bytes> g_originals;  // a moves mod's superstar -> the game's record, as the save keeps it
// Added superstars whose roster copy wasn't theirs (another name at +42) when RemakeAddedRecords made it again: their
// moves copy, in the same place, is another's too (made again at the select screen, then forgotten).
std::set<uint32_t> g_slot_was_another;

// A mod updated after the player edited his moves or entrance in the game: the edits stay (wwe12_mods_keep_edits; on since the
// user's test of 2026-12-23).
// The mod's record as it was put in the save is kept in Documents\wwe12\mod_moves (NNN.bin, checked by its hash in
// moves_applied.txt); NNN_before.bin, the one before, only until the game has saved after an update: closed unsaved,
// the save still holds the copy from before the update, merged again from that one.
fs::path MovesBase(uint32_t id, bool before) {
  return g_applied_file.parent_path() / "mod_moves" / (std::to_string(id) + (before ? "_before.bin" : ".bin"));
}

void WriteAppliedFile() {
  std::string text;
  for (const auto &[id, h] : g_applied) {
    text += std::to_string(id) + "=" + std::to_string(h);
    if (const auto b = g_applied_before.find(id); b != g_applied_before.end())
      text += ":" + std::to_string(b->second);
    text += "\n";
  }
  std::error_code ec;
  if (text.empty())
    fs::remove(g_applied_file, ec);
  else
    std::ofstream(g_applied_file, std::ios::binary | std::ios::trunc) << text;
}

void WriteMovesFile() {
  std::string text;
  std::set<uint32_t> all = g_moves_mods;
  all.insert(g_moves_restore.begin(), g_moves_restore.end());
  for (uint32_t id : all)
    text += std::to_string(id) + "\n";
  std::error_code ec;
  if (text.empty())
    fs::remove(g_moves_file, ec);
  else
    std::ofstream(g_moves_file, std::ios::binary | std::ios::trunc) << text;
}

// A CHAR / PRO record (1072 bytes) as the save keeps it: without its first 4 bytes, its 16-bit numbers big-endian up
// to byte 486 (exact on 204 of 273 superstars of a save; the others were empty records or edited, 2026-10-26).
Bytes SavedMoves(const Bytes &d) {
  Bytes r(d.begin() + 4, d.end());
  for (size_t a = 0; a + 1 < 486 && a + 1 < r.size(); a += 2)
    std::swap(r[a], r[a + 1]);
  return r;
}

std::string Value(const std::string &text, const char *key) {
  const std::string k = std::string(key) + "=";
  std::string found;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t end = text.find('\n', pos);
    if (end == std::string::npos)
      end = text.size();
    std::string line = text.substr(pos, end - pos);
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.compare(0, k.size(), k) == 0)
      found = line.substr(k.size());
    pos = end + 1;
  }
  return found;
}

bool ReadHost(const fs::path &p, Bytes &out) {
  std::ifstream f(p, std::ios::binary);
  if (!f)
    return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return !out.empty();
}

bool WriteHost(const fs::path &p, const Bytes &data) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
  return bool(f);
}

// A file as the game sees it on its disc (the mods folder first: the overlay is mounted).
bool ReadGame(rex::filesystem::VirtualFileSystem *vfs, const std::string &rel, Bytes &out) {
  std::string path = "game:\\" + rel;
  for (auto &c : path)
    if (c == '/')
      c = '\\';
  rex::filesystem::Entry *entry = vfs ? vfs->ResolvePath(path) : nullptr;
  rex::filesystem::File *file = nullptr;
  if (!entry || entry->Open(rex::filesystem::FileAccess::kFileReadData, &file) != 0 || !file)
    return false;
  out.resize(entry->size());
  size_t read = 0;
  const bool ok = file->ReadSync(std::span<uint8_t>(out.data(), out.size()), 0, &read) == 0 && read == out.size();
  file->Destroy();
  return ok;
}

// A manifest's moves= ("OFF:NUMBER,...": hex offset in CHAR / PRO, move number).
std::vector<std::pair<int, int>> ParseMoves(const std::string &v) {
  std::vector<std::pair<int, int>> out;
  for (size_t at = 0; at < v.size();) {
    char *end = nullptr;
    const long off = strtol(v.c_str() + at, &end, 16);
    if (end && *end == ':') {
      const long id = strtol(end + 1, nullptr, 10);
      if (id > 0 && id < 0x10000)
        out.push_back({int(off), int(id)});
    }
    const size_t comma = v.find(',', at);
    at = comma == std::string::npos ? v.size() : comma + 1;
  }
  return out;
}

// A mod's moves WWE '12 hasn't: superstar\moves\<number>.waze, _low.yanm, _high.yanm (and .magg, optional).
std::vector<superstar_pack::NewMove> ReadNewMoves(const fs::path &dir) {
  std::vector<superstar_pack::NewMove> out;
  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    const fs::path w = it->path();
    if (w.extension() != ".waze")
      continue;
    superstar_pack::NewMove nm;
    nm.number = atoi(rex::path_to_utf8(w.stem()).c_str());
    const fs::path d = w.parent_path(), stem = w.stem();
    if (nm.number > 0 && ReadHost(w, nm.waze) && ReadHost(d / (stem.wstring() + L"_low.yanm"), nm.low) &&
        ReadHost(d / (stem.wstring() + L"_high.yanm"), nm.high)) {
      ReadHost(d / (stem.wstring() + L".magg"), nm.magg);  // (optional: its RGRP/MAGG records)
      ReadHost(d / (stem.wstring() + L".m3"), nm.m3);      // (its motion parameters, m3_params; needed to play)
      ReadHost(d / (stem.wstring() + L".mvmot"), nm.mvmot);  // (its preview script in the moveset editor)
      out.push_back(std::move(nm));
    }
  }
  return out;
}

uint64_t Fnv(const Bytes &b, uint64_t h) {
  for (uint8_t c : b)
    h = (h ^ c) * 0x100000001B3ull;
  return h;
}

// A part of a file as the game sees it on its disc (sound\Music.pck is 216 MB: its header and banks are read).
bool ReadGamePart(rex::filesystem::VirtualFileSystem *vfs, const std::string &rel, uint64_t at, uint32_t size, Bytes &out) {
  std::string path = "game:\\" + rel;
  for (auto &c : path)
    if (c == '/')
      c = '\\';
  rex::filesystem::Entry *entry = vfs ? vfs->ResolvePath(path) : nullptr;
  rex::filesystem::File *file = nullptr;
  if (!entry || at + size > entry->size() || entry->Open(rex::filesystem::FileAccess::kFileReadData, &file) != 0 || !file)
    return false;
  out.resize(size);
  size_t read = 0;
  const bool ok = file->ReadSync(std::span<uint8_t>(out.data(), out.size()), at, &read) == 0 && read == out.size();
  file->Destroy();
  return ok;
}

// The save copied as the launcher's automatic backups do (SaveBackups\<date>\: the save package and the achievements,
// backup.txt "auto" + why; the latest 10 automatic ones kept): before the pack changes.
void BackupSave(const fs::path &user_root, const std::string &why) {
  const fs::path save = user_root / "B13EBABEBABEBABE" / "54510890",
                 ach = user_root / "achievements" / "54510890.toml", all = user_root / "SaveBackups";
  std::error_code ec;
  if (!fs::exists(save, ec))
    return;
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &now);
  char stamp[32];
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &tm);
  std::string name = stamp;
  for (int n = 2; fs::exists(all / name, ec); ++n)
    name = std::string(stamp) + "_" + std::to_string(n);
  const fs::path dest = all / name;
  fs::create_directories(dest / "B13EBABEBABEBABE", ec);
  fs::copy(save, dest / "B13EBABEBABEBABE" / "54510890", fs::copy_options::recursive, ec);
  if (!ec && fs::exists(ach)) {
    fs::create_directories(dest / "achievements", ec);
    fs::copy_file(ach, dest / "achievements" / ach.filename(), fs::copy_options::overwrite_existing, ec);
  }
  if (ec) {
    REXLOG_WARN("[superstar mods] the save could not be copied before the pack changed: {}", ec.message());
    std::error_code ignore;
    fs::remove_all(dest, ignore);
    return;
  }
  std::ofstream(dest / "backup.txt") << "auto\n" << why << "\n";
  REXLOG_INFO("[superstar mods] save copied to SaveBackups\\{} ({})", name, why);
  // the latest 10 automatic copies kept (names are dates: newest last)
  std::vector<std::string> autos;
  for (fs::directory_iterator it(all, ec), end; !ec && it != end; it.increment(ec)) {
    std::ifstream info(it->path() / "backup.txt");
    std::string kind;
    if (std::getline(info, kind) && kind == "auto")
      autos.push_back(rex::path_to_utf8(it->path().filename()));
  }
  std::sort(autos.begin(), autos.end());
  for (size_t i = 0; i + 10 < autos.size(); ++i)
    fs::remove_all(all / autos[i], ec);
}

// The pack's superstars ("<mod>=<number>" lines, wwe12pc_stars.txt in the pack).
std::map<std::string, int> PackStars(const fs::path &pack) {
  std::map<std::string, int> out;
  std::ifstream f(pack / "wwe12pc_stars.txt");
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    const size_t eq = line.rfind('=');
    if (eq != std::string::npos && eq > 0)
      out[line.substr(0, eq)] = atoi(line.c_str() + eq + 1);
  }
  return out;
}

// The game's CHAR / PRO records (a chEtc.pac) of the superstars whose moves mod is gone, as the save keeps them, into
// g_moves (and John Cena's, where they are checked).
void AddRestores(const Bytes &chetc) {
  svrfmt::Archive etc;
  if (g_moves_restore.empty() || !svrfmt::ArchiveOpen(chetc, etc, nullptr))
    return;
  for (auto &k : etc.root.kids)
    if (k.group == "CHAR" && k.name == "PRO " && svrfmt::ArchiveExpand(k))
      for (auto &c : k.kids) {
        const Bytes d = svrfmt::ArchiveData(c);
        if (d.size() != 1072)
          continue;
        if (c.id == 139 && g_cena_moves.empty())
          g_cena_moves = SavedMoves(d);
        if (g_moves_restore.count(c.id)) {
          g_moves[c.id] = SavedMoves(d);
          REXLOG_INFO("[superstar mods] superstar {}: his moves mod is gone, the save's copy of his moves and entrance "
                      "goes back to the game's", c.id);
        }
      }
}

// Title belts at the waist (2026-11-03). A superstar file's attire keeps the belt's fit in two parts: 40, a text of
// attachment points whose last number is a build (Chavo Guerrero 2, Ted DiBiase 3, Mark Henry 8; the bending,
// sub_828C5878, reads it at +1888) and 80 (2816 bytes, the body's volumes: what sets how far out the belt goes, +24 and
// +272 there). A ported model kept its base's, so a belt sized for the base went through Jeff Hardy's loose top;
// Mark Henry's two parts put it outside (a bit big). An added superstar with his own model gets those of the game's
// superstar whose waist is nearest his (Discord, "grab one off a bigger guy and swap it in").

// A superstar file's first attire's waist where the belt sits: the width and depth of its pelvis, spine and thigh
// vertices between 50 % and 54 % of its height (bind pose, y up negative, feet at 0), clothes included. (Bip / Bip
// Spine sphere radii were tried first: they hold the thighs too, Rey Mysterio came out as Brock Lesnar, and Jerry
// Lawler's fit left Jeff Hardy's belt a bit big.)
bool WaistOf(const Bytes &ch, float &width, float &depth) {
  svrfmt::Archive a;
  if (!svrfmt::ArchiveOpen(ch, a, nullptr))
    return false;
  for (auto &k : a.root.kids) {
    if (k.group != "EMD " || !svrfmt::ArchiveExpand(k))
      continue;
    svrfmt::Model m;
    bool read = false;
    for (auto &x : k.kids)
      if (x.id == 0)
        read = svrfmt::JboyRead(svrfmt::ArchiveData(x), m, nullptr);
    if (!read)
      return false;
    float top = 0;
    for (const auto &me : m.meshes)
      for (const auto &v : me.verts)
        top = std::min(top, v.pos[1]);
    const float y0 = top * 0.54f, y1 = top * 0.50f;
    float lx = 1e9f, hx = -1e9f, lz = 1e9f, hz = -1e9f;
    int n = 0;
    for (const auto &me : m.meshes)
      for (size_t i = 0; i < me.verts.size() && !me.weights.empty(); ++i) {
        const auto &v = me.verts[i];
        const uint8_t s = me.weights[0][i].bones[0];
        if (v.pos[1] < y0 || v.pos[1] > y1 || s == 255 || s >= me.palette.size() || me.palette[s] < 1 ||
            size_t(me.palette[s] - 1) >= m.nodes.size())
          continue;
        const std::string &bone = m.nodes[size_t(me.palette[s] - 1)].name;
        if (bone != "Bip" && bone != "Bip Spine" && bone != "Bip Spine1" && bone.find("Thigh") == std::string::npos)
          continue;
        lx = std::min(lx, v.pos[0]), hx = std::max(hx, v.pos[0]);
        lz = std::min(lz, v.pos[2]), hz = std::max(hz, v.pos[2]);
        ++n;
      }
    if (n < 20)
      return false;
    width = hx - lx, depth = hz - lz;
    return true;
  }
  return false;
}

// A superstar file's first attire's part `id` (40, 80), empty if none.
Bytes AttirePart(const Bytes &ch, uint32_t id) {
  svrfmt::Archive a;
  if (svrfmt::ArchiveOpen(ch, a, nullptr))
    for (auto &k : a.root.kids)
      if (k.group == "EMD " && svrfmt::ArchiveExpand(k)) {
        for (auto &x : k.kids)
          if (x.id == id)
            return svrfmt::ArchiveData(x);
        break;
      }
  return {};
}

// The game's superstars' waists (Documents\wwe12\belt_waists.txt, "<number>=<width>,<depth>", 0 for none: read once from
// their files, 50-372, then kept).
std::map<int, std::pair<float, float>> GameWaists(rex::filesystem::VirtualFileSystem *vfs, const fs::path &user_root) {
  std::map<int, std::pair<float, float>> out;
  const fs::path file = user_root / "belt_waists.txt";
  std::ifstream in(file);
  for (std::string line; std::getline(in, line);)
    if (const size_t eq = line.find('='), comma = line.find(','); eq != std::string::npos && comma != std::string::npos)
      out[atoi(line.c_str())] = {strtof(line.c_str() + eq + 1, nullptr), strtof(line.c_str() + comma + 1, nullptr)};
  in.close();
  if (out.size() >= 323)
    return out;
  out.clear();
  std::string text;
  for (int n = 50; n <= 372; ++n) {
    Bytes ch;
    float bip = 0, spine = 0;
    if (ReadGame(vfs, "pac/ch/ch" + std::to_string(n) + ".pac", ch))
      WaistOf(ch, bip, spine);
    out[n] = {bip, spine};
    char line[64];
    snprintf(line, sizeof(line), "%d=%.2f,%.2f\n", n, bip, spine);
    text += line;
  }
  WriteHost(file, Bytes(text.begin(), text.end()));
  REXLOG_INFO("[belts] the game's superstars' waists measured ({})", rex::path_to_utf8(file));
  return out;
}

// The game's divas (CHAR / DAT byte 0xEE bit 0, set on all of 11 divas and none of 12 men, 2026-11-03).
std::set<int> Divas(const Bytes &chetc) {
  std::set<int> out;
  svrfmt::Archive etc;
  if (svrfmt::ArchiveOpen(chetc, etc, nullptr))
    for (auto &k : etc.root.kids)
      if (k.group == "CHAR" && k.name == "DAT " && svrfmt::ArchiveExpand(k))
        for (auto &c : k.kids)
          if (const Bytes d = svrfmt::ArchiveData(c); d.size() > 0xEE && (d[0xEE] & 1))
            out.insert(int(c.id));
  return out;
}

// An added superstar's own model given the belt parts (40, 80) of the game's superstar with the nearest waist, among
// the men or among the divas as his base (Johnny Nitro got Kelly Kelly's first).
void FitBelt(rex::filesystem::VirtualFileSystem *vfs, const fs::path &user_root, superstar_pack::Star &st,
             const std::set<int> &divas) {
  float bip = 0, spine = 0;
  if (!WaistOf(st.model, bip, spine))
    return;
  static std::map<int, std::pair<float, float>> waists;
  if (waists.empty())
    waists = GameWaists(vfs, user_root);
  int best = 0;
  float best_d = 1e9f;
  // (aimed 5 % slimmer: the game's belts sit a little loose on their own superstar, and the one with Jeff Hardy's very
  // measures, David Otunga, left his belt a bit big)
  constexpr float kSlimmer = 0.95f;
  bip *= kSlimmer, spine *= kSlimmer;
  bool diva = divas.count(st.base) != 0;
  for (const auto &[at, bytes] : st.record)  // (its gender chosen in the Mod Maker: record byte 0xEE bit 0)
    if (at <= 0xEE && size_t(0xEE - at) < bytes.size())
      diva = bytes[size_t(0xEE - at)] & 1;
  for (const auto &[n, w] : waists)
    if (w.first > 0 && w.second > 0 && (divas.count(n) != 0) == diva) {
      const float d = (w.first - bip) * (w.first - bip) + (w.second - spine) * (w.second - spine);
      if (d < best_d)
        best = n, best_d = d;
    }
  Bytes donor;
  if (!best || !ReadGame(vfs, "pac/ch/ch" + std::to_string(best) + ".pac", donor))
    return;
  const Bytes p40 = AttirePart(donor, 40), p80 = AttirePart(donor, 80);
  svrfmt::Archive a;
  if (p40.empty() || p80.empty() || !svrfmt::ArchiveOpen(st.model, a, nullptr))
    return;
  int done = 0;
  for (auto &k : a.root.kids) {
    if (k.group != "EMD " || !svrfmt::ArchiveExpand(k))
      continue;
    for (auto &x : k.kids)
      if (x.id == 40 || x.id == 80) {
        svrfmt::ArchiveReplace(x, x.id == 40 ? p40 : p80);
        ++done;
      }
    svrfmt::ArchiveTouch(k);
  }
  if (!done)
    return;
  svrfmt::ArchiveTouch(a.root);
  st.model = svrfmt::ArchiveSave(a);
  REXLOG_INFO("[belts] {}: waist {:.1f} / {:.1f}, the belt fitted as superstar {}'s ({:.1f} / {:.1f})", st.key, bip,
              spine, best, waists[best].first, waists[best].second);
}

// The game's chEtc.pac: the newest installed pack's (not ours), else the disc's.
Bytes GameChEtc(rex::filesystem::VirtualFileSystem *vfs, const fs::path &content) {
  std::vector<std::pair<int, fs::path>> packs;
  std::error_code ec;
  for (fs::directory_iterator it(content, ec), end; !ec && it != end; it.increment(ec)) {
    Bytes cat;
    if (it->path().filename() != kPackName && ReadHost(it->path() / "info" / "catalog.dlc", cat) && cat.size() >= 12)
      packs.push_back({cat[8] | cat[9] << 8, it->path()});
  }
  std::sort(packs.begin(), packs.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
  Bytes out;
  for (const auto &[n, dir] : packs)
    if (ReadHost(dir / "pac" / "ch" / "chEtc.pac", out))
      return out;
  ReadGame(vfs, "pac/ch/chEtc.pac", out);
  return out;
}

// No mods for the pack: it is KEPT. Every build shares Documents\wwe12 (saves and installed DLC); a save made with the
// added superstars needs their pack, else the game refuses it ("downloadable content missing or damaged"): a test
// build with an empty mods folder removed it and the player's 0.9 couldn't load his save (2026-10-26).
void RemovePack(const fs::path &content, const fs::path &headers) {
  (void)headers;
  std::error_code ec;
  if (fs::exists(content / kPackName, ec))
    REXLOG_INFO("[superstar mods] no superstar mods now: pack {} kept (a save may use its superstars)", kPackName);
}

// The menu pictures mods (type=menupics, mods\.svrmods\MenuPictures\<id>\pictures\<name>.dds, later folders over
// earlier ones): the Universe's logos, match-up screens and arena photos (modmaker/menu_pictures.h). The layouts
// showing them, dressed, are appended to the served MnLayHD.pac / MnLaySD.pac (the main menu background's copy when
// one was drawn, kept in place) and the file directory answers their names with that place (g_menu_entries). Dressing
// takes seconds: the dressed layouts are kept in Documents\wwe12\menu_pictures and made again only when the pictures
// or the game's file change.
void MenuPictures(rex::filesystem::VirtualFileSystem *vfs, const fs::path &user_root, const fs::path &mods) {
  g_menu_entries[0].clear();
  g_menu_entries[1].clear();
  std::error_code ec;
  std::vector<fs::path> dirs;
  for (fs::directory_iterator it(mods / ".svrmods" / "MenuPictures", ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec) && !fs::exists(it->path() / "disabled", ec))
      dirs.push_back(it->path());
  ec.clear();
  std::sort(dirs.begin(), dirs.end());
  // (the added arenas' photos, 1.4: each arena mod's banner, arena\banner.dds, as a new Uni_arena_Mnn of the SHOW EDIT
  // layouts - their tables are full; Univers' hook on sub_82586428 shows it, Wwe12ArenaPictureName)
  std::vector<menu_pictures::Added> adds;
  g_arena_pictures.clear();
  {
    std::vector<fs::path> arenas;
    for (fs::directory_iterator it(mods / ".svrmods" / "Arenas", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec) && !fs::exists(it->path() / "disabled", ec) && fs::exists(it->path() / "arena" / "banner.dds", ec))
        arenas.push_back(it->path());
    ec.clear();
    std::sort(arenas.begin(), arenas.end());
    for (size_t i = 0; i < arenas.size() && i < 100; ++i) {
      menu_pictures::Added a;
      char nm[20];
      snprintf(nm, sizeof(nm), "Uni_arena_M%02zu", i);
      a.name = nm;
      a.like = "Uni_arena_CAR";
      if (!ReadHost(arenas[i] / "arena" / "banner.dds", a.dds) || a.dds.empty())
        continue;
      g_arena_pictures[rex::path_to_utf8(arenas[i].filename())] = {a.name, 0};
      adds.push_back(std::move(a));
    }
  }
  // (the show mods' logo and banner, 2.0: mods\.svrmods\Shows\<id>\show\logo.dds, banner.dds, as new pictures beside
  // the game's Add_01 / origin01; the Universe shows them by name, Wwe12ShowPictureName. Six at most: the game has room
  // for six created shows, and every layout with those pictures grows)
  g_show_pictures.clear();
  {
    std::vector<fs::path> shows;
    for (fs::directory_iterator it(mods / ".svrmods" / "Shows", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec) && !fs::exists(it->path() / "disabled", ec) &&
          (fs::exists(it->path() / "show" / "logo.dds", ec) || fs::exists(it->path() / "show" / "banner.dds", ec)))
        shows.push_back(it->path());
    ec.clear();
    std::sort(shows.begin(), shows.end());
    if (shows.size() > 6) {
      REXLOG_WARN("[menu pictures] {} show mods with pictures, 6 at most: the others keep their base show's", shows.size());
      shows.resize(6);
    }
    for (size_t i = 0; i < shows.size(); ++i) {
      const std::string nn = "M0" + std::to_string(i);
      auto &names = g_show_pictures[rex::path_to_utf8(shows[i].filename())];
      const auto add = [&](int which, const char *file, const std::string &name, const char *like, bool fill) {
        menu_pictures::Added a{name, like, {}, fill};
        if (!ReadHost(shows[i] / "show" / file, a.dds) || a.dds.empty())
          return;
        names[size_t(which)] = {name, 0};
        adds.push_back(std::move(a));
      };
      add(0, "logo.dds", "PPV_" + nn, "Add_01", false);
      add(1, "logo.dds", "PPV_" + nn + "2", "Add2_01", false);
      add(2, "banner.dds", "PPVbg_" + nn, "PPVbg_origin01", true);
    }
  }
  // (an ECW show in the Universe, "*ECW" in universe_show_mods.txt: its match-up picture, from the added ECW arena's
  // banner, else drawn once from the game's logo)
  if (Bytes list; ReadHost(user_root / "universe_show_mods.txt", list) &&
                  std::string(list.begin(), list.end()).find(" *ECW") != std::string::npos) {
    const fs::path kept = user_root / "menu_pictures" / "ecw_banner.dds";
    menu_pictures::Added a{"PPVbg_ECW", "PPVbg_origin01", {}, true};
    std::string arena;
    for (fs::directory_iterator it(mods / ".svrmods" / "Arenas", ec), end; !ec && it != end; it.increment(ec)) {
      const std::string id = rex::path_to_utf8(it->path().filename());
      std::error_code e;
      if (!fs::exists(it->path() / "disabled", e) && fs::exists(it->path() / "arena" / "banner.dds", e) &&
          show_banner::ArenaRank(id) > (arena.empty() ? 0 : show_banner::ArenaRank(arena)))
        arena = id;
    }
    ec.clear();
    if (Bytes b; !arena.empty() && ReadHost(mods / ".svrmods" / "Arenas" / fs::path(arena) / "arena" / "banner.dds", b)) {
      svrfmt::Image img;
      if (svrfmt::DdsDecode(b, img))
        if (const svrfmt::Image wide = show_banner::Widened(img); wide.w > 0)
          a.dds = svrfmt::DdsEncode(wide, svrfmt::DxtFormat::kDxt5, false);
      REXLOG_INFO("[menu pictures] ECW's match-up picture: {}'s banner{}", arena, a.dds.empty() ? ", not readable" : "");
    }
    if (a.dds.empty() && (!ReadHost(kept, a.dds) || a.dds.empty())) {
      Bytes game;
      svrfmt::Image logo;
      if (ReadGame(vfs, "pac/menu/MnLayHD.pac", game) &&
          svrfmt::DdsDecode(menu_pictures::Find(game, "PPV_ECW"), logo) && logo.w > 0) {
        a.dds = svrfmt::DdsEncode(show_banner::Ecw(logo), svrfmt::DxtFormat::kDxt5, false);
        WriteHost(kept, a.dds);
      }
      REXLOG_INFO("[menu pictures] ECW's match-up picture: {}", a.dds.empty() ? "no logo found" : "drawn");
    }
    if (!a.dds.empty()) {
      g_show_pictures["*ECW"][2] = {a.name, 0};
      adds.push_back(std::move(a));
    }
  }
  std::map<std::string, Bytes> pics;
  for (const auto &d : dirs)
    for (fs::directory_iterator it(d / "pictures", ec), end; !ec && it != end; it.increment(ec)) {
      Bytes b;
      if (_stricmp(rex::path_to_utf8(it->path().extension()).c_str(), ".dds") == 0 && ReadHost(it->path(), b))
        pics[rex::path_to_utf8(it->path().stem())] = std::move(b);
    }
  if (pics.empty() && adds.empty())
    return;
  uint64_t key = 0xCBF29CE484222325ull;
  for (const auto &[name, b] : pics)
    key = Fnv(b, Fnv(Bytes(name.begin(), name.end()), key));
  for (const auto &a : adds)
    key = Fnv(a.dds, Fnv(Bytes(a.name.begin(), a.name.end()), key));
  const fs::path dir = user_root / "menu_background", cache = user_root / "menu_pictures";
  if (g_menu_dir.empty())
    fs::remove_all(dir, ec);
  int served = 0;
  for (int sd = 0; sd < 2; ++sd) {
    const std::string rel = sd ? "pac/menu/MnLaySD.pac" : "pac/menu/MnLayHD.pac";
    Bytes game;
    if (!ReadGame(vfs, rel, game) || game.size() < 0x10000)
      continue;
    char k[64];
    snprintf(k, sizeof(k), "%016llX %016llX %zu", static_cast<unsigned long long>(key),
             static_cast<unsigned long long>(Fnv(Bytes(game.begin(), game.begin() + 0x10000), 0xCBF29CE484222325ull)),
             game.size());
    const char *tag = sd ? "sd" : "hd";
    // The dressed layouts: the cache's (index lines "<name> <size>", then the bytes one after another), else made.
    std::vector<menu_pictures::Dressed> dressed;
    Bytes kept, index, blob;
    if (ReadHost(cache / (std::string(tag) + ".key"), kept) && std::string(kept.begin(), kept.end()) == k &&
        ReadHost(cache / (std::string(tag) + ".idx"), index) && ReadHost(cache / (std::string(tag) + ".bin"), blob)) {
      size_t at = 0;
      const std::string text(index.begin(), index.end());
      for (size_t p = 0; p < text.size();) {
        size_t e = text.find('\n', p);
        if (e == std::string::npos)
          e = text.size();
        const std::string line = text.substr(p, e - p);
        p = e + 1;
        const size_t sp = line.find(' ');
        const size_t size = sp == std::string::npos ? 0 : size_t(strtoull(line.c_str() + sp + 1, nullptr, 10));
        if (!size || at + size > blob.size())
          break;
        dressed.push_back({line.substr(0, sp), Bytes(blob.begin() + long(at), blob.begin() + long(at + size))});
        at += size;
      }
    }
    if (dressed.empty()) {
      int n = 0;
      const auto t0 = std::chrono::steady_clock::now();
      dressed = menu_pictures::Dress(game, pics, &n, adds);
      std::string idx;
      blob.clear();
      for (const auto &d : dressed) {
        idx += d.name + " " + std::to_string(d.data.size()) + "\n";
        blob.insert(blob.end(), d.data.begin(), d.data.end());
      }
      WriteHost(cache / (std::string(tag) + ".idx"), Bytes(idx.begin(), idx.end()));
      WriteHost(cache / (std::string(tag) + ".bin"), blob);
      WriteHost(cache / (std::string(tag) + ".key"), Bytes(k, k + strlen(k)));
      REXLOG_INFO("[menu pictures] {}: {} picture(s) in {} layout(s), {} ms", rel, n, dressed.size(),
                  std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    }
    if (dressed.empty())
      continue;
    // The served file: the background's copy (EM00 dressed in place) or the game's, the layouts appended on 2 KB.
    Bytes file;
    if (g_menu_dir.empty() || !ReadHost(dir / fs::path(rel), file))
      file = std::move(game);
    for (const auto &d : dressed) {
      file.resize((file.size() + 2047) / 2048 * 2048, 0);
      g_menu_entries[sd][d.name] = {uint32_t(file.size() / 2048), uint32_t((d.data.size() + 255) / 256)};
      file.insert(file.end(), d.data.begin(), d.data.end());
    }
    file.resize((file.size() + 2047) / 2048 * 2048, 0);
    if (!WriteHost(dir / fs::path(rel), file)) {
      g_menu_entries[sd].clear();
      continue;
    }
    ++served;
    REXLOG_INFO("[menu pictures] {}: {} layout(s) served from {}", rel, dressed.size(), rex::path_to_utf8(dir));
  }
  if (served)
    g_menu_dir = dir;
}

// A picture's name kept in guest memory for the whole game: its address, 0 if there is no room.
uint32_t GuestName(const std::string &n) {
  const uint32_t at = REX_KERNEL_MEMORY()->SystemHeapAlloc(uint32_t(n.size() + 1), 4);
  for (size_t i = 0; at && i <= n.size(); ++i)
    bd::mem::store<uint8_t>(at + uint32_t(i), uint8_t(i < n.size() ? n[i] : 0));
  return at;
}

}  // namespace

// (wwe12_universe.cpp, 1.4) the photo of added arena `id` (its mod's folder name, Wwe12ArenaId) in the Universe's
// layouts: the guest address of its name ("Uni_arena_M00", for the game's arena photo table, sub_82586428), 0 if none.
uint32_t Wwe12ArenaPictureName(const std::string &id) {
  const auto it = g_arena_pictures.find(id);
  if (it == g_arena_pictures.end() || g_menu_dir.empty())
    return 0;
  if (!it->second.second)
    it->second.second = GuestName(it->second.first);
  return it->second.second;
}

// (wwe12_universe.cpp, 2.0) a picture of show mod `id` (its folder's name): the guest address of its name, 0 if none.
// `which`: 0 its logo, 1 its small logo (the game's pairs), 2 its banner (the match-up picture).
uint32_t Wwe12ShowPictureName(const std::string &id, int which) {
  const auto it = g_show_pictures.find(id);
  if (it == g_show_pictures.end() || g_menu_dir.empty() || which < 0 || which > 2)
    return 0;
  auto &[name, at] = it->second[size_t(which)];
  if (!name.empty() && !at)
    at = GuestName(name);
  return at;
}

// (wwe12_arena_pages.cpp, the file directory) a menu pictures mod's layout of MnLayHD.pac / MnLaySD.pac ("/MLYE/USEI"):
// its place in the served copy, false if none.
bool Wwe12MenuPictureEntry(const std::string &name, bool sd, uint32_t &sector, uint32_t &units) {
  const auto it = g_menu_entries[sd ? 1 : 0].find(name);
  if (it == g_menu_entries[sd ? 1 : 0].end())
    return false;
  sector = it->second.first;
  units = it->second.second;
  return true;
}

// The attire mods' own names (attire_name=): text numbers from kAttireText, which no string.pac table has (theirs end at
// 53114), answered by the game's text lookup hooked below. (Served as new texts in a string.pac over the game's, the
// game crashed right after reading it, whatever its tables' packing: 2026-11-02.)
constexpr uint32_t kAttireText = 60000;
std::map<uint32_t, std::string> g_attire_texts;  // number -> text
std::map<uint32_t, uint32_t> g_attire_text_at;   // number -> its copy in guest memory

// Added videos (2026-11-11, the user: "add titantrons, not only replace them"): a VIDEOS mod made as a new video
// (.svrmods\Media\<mod>\manifest.txt "titantron_add=<NAME>", media\titantron_add.bik, laid out as the game's: the
// titantron on top, its minitron below) gets a video number no video of the disc or of the packs has, from 899 down
// (the added superstars take theirs from the bottom of 373-399, 428-499, 551-615, 726-899), kept from one start to the
// next (Documents\wwe12\added_videos.txt, "<mod>=<number>": a created superstar's entrance keeps pointing at it),
// served as movies\titantron\NNN.bik (Documents\wwe12\added_videos), with its minitron, and listed in CREATE AN
// ENTRANCE's MOVIE list under its name (wwe12_arena_pages.cpp, sub_829F9F90 kind 0).
std::vector<std::pair<int, std::string>> g_added_videos;  // (number, name)
std::vector<std::pair<int, std::string>> g_star_videos;   // the added superstars' own videos (number, name)
std::set<int> g_added_video_numbers;
std::map<std::string, int> g_added_video_by_mod;  // (mod folder -> its number: its ribbon_add / wall_add, wwe12_arena_pages.cpp)

void MountAddedVideos(rex::filesystem::VirtualFileSystem *vfs, const fs::path &user_root, const fs::path &mods) {
  g_added_videos.clear();
  g_added_video_numbers.clear();
  g_added_video_by_mod.clear();
  if (user_root.empty())
    return;
  std::error_code ec;
  struct One {
    std::string key, name;
    fs::path file;
  };
  std::vector<One> list;
  for (fs::directory_iterator it(mods / ".svrmods" / "Media", ec), end; !ec && it != end; it.increment(ec)) {
    Bytes m;
    if (!it->is_directory(ec) || fs::exists(it->path() / "disabled", ec) || !ReadHost(it->path() / "manifest.txt", m))
      continue;
    std::string name = Value(std::string(m.begin(), m.end()), "titantron_add");
    const fs::path file = it->path() / "media" / "titantron_add.bik";
    if (name.empty() || !fs::exists(file, ec))
      continue;
    for (char &c : name)
      c = char(toupper(uint8_t(c)));
    list.push_back({rex::path_to_utf8(it->path().filename()), name.substr(0, 40), file});
  }
  ec.clear();
  std::sort(list.begin(), list.end(), [](const One &a, const One &b) { return a.key < b.key; });
  const fs::path dir = user_root / "added_videos", mdir = dir / "movies" / "titantron", kept_file = user_root / "added_videos.txt";
  std::map<std::string, int> kept;
  {
    std::ifstream f(kept_file);
    for (std::string line; std::getline(f, line);)
      if (const size_t eq = line.find('='); eq != std::string::npos)
        kept[line.substr(0, eq)] = atoi(line.c_str() + eq + 1);
  }
  // (taken: a video of the disc or of an installed pack, other than our own pack's served ones)
  const fs::path content = user_root / "0000000000000000" / "54510890" / "00000002";
  auto taken = [&](int n) {
    if (g_added_video_numbers.count(n))
      return true;
    char rel[40];
    snprintf(rel, sizeof(rel), "movies/titantron/%03d.bik", n);
    std::string game = std::string("game:/") + rel;
    std::replace(game.begin(), game.end(), '/', char(92));
    if (vfs && vfs->ResolvePath(game) && !fs::exists(mdir / (rel + 17), ec))
      return true;
    for (fs::directory_iterator it(content, ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec) && fs::exists(it->path() / fs::path(rel), ec))
        return true;
    ec.clear();
    return false;
  };
  std::set<std::string> keep;
  std::string text;
  for (const auto &v : list) {
    Bytes movie;
    if (!ReadHost(v.file, movie) || movie.size() < 16 || memcmp(movie.data(), "BIK", 3) != 0)
      continue;
    const uint32_t largest = movie[12] | movie[13] << 8 | movie[14] << 16 | uint32_t(movie[15]) << 24;
    const uint32_t frames = movie[8] | movie[9] << 8 | movie[10] << 16 | uint32_t(movie[11]) << 24;
    if (largest > 120000 || (frames && movie.size() / frames > 32000)) {  // (as the added superstars' own)
      REXLOG_WARN("[added videos] {}: left out (frames too big for the game); make it again with the Mod Maker", v.key);
      continue;
    }
    int n = 0;
    if (const auto k = kept.find(v.key); k != kept.end() && k->second >= 373 && k->second <= 899 && !taken(k->second))
      n = k->second;
    for (const auto &[from, to] : std::vector<std::pair<int, int>>{{726, 899}, {551, 615}, {428, 499}, {373, 399}})
      for (int x = to; x >= from && !n; --x)
        if ((x < 500 || x >= 600) && !taken(x))  // (500-550 are a title match's pictures)
          n = x;
    if (!n) {
      REXLOG_WARN("[added videos] {}: no free video number", v.key);
      continue;
    }
    g_added_video_numbers.insert(n);
    g_added_video_by_mod[v.key] = n;
    g_added_videos.push_back({n, v.name});
    g_mod_minitrons.insert(uint32_t(n));
    text += v.key + "=" + std::to_string(n) + "\n";
    char name[16];
    snprintf(name, sizeof(name), "%03d.bik", n);
    keep.insert(name);
    if (!fs::exists(mdir / name, ec) || fs::file_size(mdir / name, ec) != movie.size())
      WriteHost(mdir / name, movie);
    REXLOG_INFO("[added videos] {} \"{}\": video {}", v.key, v.name, n);
  }
  for (fs::directory_iterator it(mdir, ec), end; !ec && it != end; it.increment(ec))
    if (!keep.count(rex::path_to_utf8(it->path().filename())))
      fs::remove(it->path(), ec);
  ec.clear();
  if (keep.empty()) {
    fs::remove(kept_file, ec);
    return;
  }
  WriteHost(kept_file, Bytes(text.begin(), text.end()));
  std::string game_device;
  if (vfs && vfs->FindSymbolicLink("game:", game_device)) {
    auto overlay = std::make_unique<rex::filesystem::HostPathDevice>(game_device, dir, true);
    if (overlay->Initialize() && vfs->RegisterOverlay(game_device, std::move(overlay)))
      REXLOG_INFO("[added videos] {} served from {}", keep.size(), rex::path_to_utf8(dir));
  }
}

// (wwe12_arena_pages.cpp: CREATE AN ENTRANCE's MOVIE list gets these)
const std::vector<std::pair<int, std::string>> &Wwe12AddedVideos() { return g_added_videos; }
// (a VIDEOS mod's new video: its number, 0 if it has none)
int Wwe12AddedVideoNumber(const std::string &mod) {
  const auto it = g_added_video_by_mod.find(mod);
  return it != g_added_video_by_mod.end() ? it->second : 0;
}
const std::vector<std::pair<int, std::string>> &Wwe12StarVideos() { return g_star_videos; }

void Wwe12MountSuperstarMods(rex::filesystem::VirtualFileSystem *vfs, const fs::path &user_root,
                             const fs::path &mods) {
  g_relations_file = user_root / "relations_cleared.txt";
  {  // (the added superstars' records as last made in the save, RemakeAddedRecords)
    g_rec_applied_file = user_root / "records_applied.txt";
    g_rec_applied.clear();
    g_rec_before.clear();
    std::ifstream a(g_rec_applied_file);
    for (std::string line; std::getline(a, line);)
      if (const size_t eq = line.find('='); eq != std::string::npos) {
        const uint32_t id = uint32_t(atoi(line.c_str()));
        g_rec_applied[id] = std::strtoull(line.c_str() + eq + 1, nullptr, 10);
        if (const size_t colon = line.find(':', eq); colon != std::string::npos)
          g_rec_before[id] = std::strtoull(line.c_str() + colon + 1, nullptr, 10);
      }
    a.close();
    // (the save written after: what the copies held before is past, as for the moves below)
    std::error_code e2;
    const fs::path save = user_root / "B13EBABEBABEBABE" / "54510890" / "00000001" / "SaveData.dat" / "SaveData.Dat";
    if (!g_rec_before.empty() && fs::exists(save, e2) && fs::exists(g_rec_applied_file, e2) &&
        fs::last_write_time(save, e2) > fs::last_write_time(g_rec_applied_file, e2))
      g_rec_before.clear();
  }
  // (the VIDEOS page's titantrons of the game's superstars, mods/movies/titantron/NNN.bik: each has its own minitron)
  {
    g_mod_minitrons.clear();
    std::error_code e0;
    for (fs::directory_iterator it(mods / "movies" / "titantron", e0), end; !e0 && it != end; it.increment(e0)) {
      const std::string f = rex::path_to_utf8(it->path().filename());
      if (f.size() == 7 && isdigit(static_cast<unsigned char>(f[0])) && _stricmp(f.c_str() + 3, ".bik") == 0)
        g_mod_minitrons.insert(uint32_t(atoi(f.c_str())));
    }
  }
  MountAddedVideos(vfs, user_root, mods);
  if (!REXCVAR_GET(wwe12_superstar_mods) || user_root.empty())
    return;
  const fs::path content = user_root / "0000000000000000" / "54510890" / "00000002";
  const fs::path headers = user_root / "0000000000000000" / "54510890" / "Headers" / "00000002";
  std::error_code ec;
  // The superstar mods, in folder order.
  struct Mod {
    std::string key, name;
    int base = 0;
    std::vector<uint8_t> attributes;  // attributes=12 numbers (0-100), else empty (the base's)
    std::vector<std::pair<int, std::vector<uint8_t>>> record;  // record=OFF:HEX,... (CHAR / DAT bytes)
    std::vector<std::pair<int, int>> moves;  // moves=OFF:NUMBER,... (hex offset in CHAR / PRO), else the base's
    int entrance = 0;                         // entrance=NUMBER: that superstar's entrance, else the base's
    int own_entrance = 0;                     // entrance_own=NUMBER: its own (superstar/entrance/), else 0
    int champ_entrance = 0;                   // entrance_champ=NUMBER: its champion's (the same folder), else 0
    AttireNumbers attire_entrance{};  // attire<N>_entrance= / _music= / _titantron=NUMBER: attire N's, else 0 (its own)
    std::vector<superstar_pack::NewMove> new_moves;  // superstar/moves/<number>.waze, _low.yanm, _high.yanm
    fs::path model, movie;
    fs::path theme;  // superstar/entrance/MUS_<own entrance>.bin: its own theme (a WWE '13 one), else empty
  };
  std::vector<Mod> list;
  std::vector<fs::path> dirs;
  for (fs::directory_iterator it(mods / ".svrmods" / "Superstars", ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec))
      dirs.push_back(it->path());
  std::sort(dirs.begin(), dirs.end());
  for (const auto &d : dirs) {
    Bytes m;
    if (fs::exists(d / "disabled", ec) || !ReadHost(d / "manifest.txt", m))
      continue;
    const std::string text(m.begin(), m.end());
    Mod mod;
    mod.key = rex::path_to_utf8(d.filename());
    mod.name = Value(text, "name");
    mod.base = atoi(Value(text, "base").c_str());
    {
      const std::string a = Value(text, "attributes");
      for (size_t at = 0; at < a.size() && mod.attributes.size() < 12;) {
        mod.attributes.push_back(uint8_t(std::clamp(atoi(a.c_str() + at), 0, 100)));
        const size_t comma = a.find(',', at);
        at = comma == std::string::npos ? a.size() : comma + 1;
      }
      if (mod.attributes.size() != 12)
        mod.attributes.clear();
    }
    {
      const std::string v = Value(text, "record");
      for (size_t at = 0; at < v.size();) {
        const size_t comma = std::min(v.find(',', at), v.size()), colon = v.find(':', at);
        if (colon < comma) {
          std::vector<uint8_t> bytes;
          for (size_t k = colon + 1; k + 1 < comma; k += 2)
            bytes.push_back(uint8_t(strtoul(v.substr(k, 2).c_str(), nullptr, 16)));
          if (!bytes.empty())
            mod.record.push_back({int(strtoul(v.substr(at, colon - at).c_str(), nullptr, 16)), bytes});
        }
        at = comma + 1;
      }
    }
    mod.moves = ParseMoves(Value(text, "moves"));
    mod.entrance = std::clamp(atoi(Value(text, "entrance").c_str()), 0, 372);
    mod.own_entrance = std::clamp(atoi(Value(text, "entrance_own").c_str()), 0, 999);
    mod.champ_entrance = std::clamp(atoi(Value(text, "entrance_champ").c_str()), 0, 999);
    for (int k = 0; k < 3; ++k)
      for (int n = 0; n < 4; ++n)
        mod.attire_entrance[size_t(k)][size_t(n)] = std::clamp(
            atoi(Value(text, ("attire" + std::to_string(n + 1) + (k == 0 ? "_entrance" : k == 1 ? "_music" : "_titantron"))
                                 .c_str())
                     .c_str()),
            0, 999);
    if (mod.own_entrance > 0 &&
        fs::exists(d / "superstar" / "entrance" / ("MUS_" + std::to_string(mod.own_entrance) + ".bin"), ec))
      mod.theme = d / "superstar" / "entrance" / ("MUS_" + std::to_string(mod.own_entrance) + ".bin");
    if (fs::exists(d / "superstar" / "theme.wem", ec))  // (its game's theme, made PCM by the Mod Maker)
      mod.theme = d / "superstar" / "theme.wem";
    mod.new_moves = ReadNewMoves(d / "superstar" / "moves");
    mod.model = d / "superstar" / "ch.pac";
    mod.movie = d / "superstar" / "titantron.bik";
    if (mod.base < 50 || mod.base >= 373) {
      REXLOG_WARN("[superstar mods] {}: base={} is not a superstar of the game", mod.key, Value(text, "base"));
      continue;
    }
    list.push_back(mod);
  }
  // The moves mods (type=moves, superstar=NNN), in folder order: several on one superstar, the last one wins (the
  // others are left out, said in the log).
  std::vector<superstar_pack::Moveset> movesets;
  {
    std::vector<fs::path> mdirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Moves", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        mdirs.push_back(it->path());
    ec.clear();
    std::sort(mdirs.begin(), mdirs.end());
    for (const auto &d : mdirs) {
      Bytes m;
      if (fs::exists(d / "disabled", ec) || !ReadHost(d / "manifest.txt", m))
        continue;
      const std::string text(m.begin(), m.end());
      superstar_pack::Moveset mv;
      mv.key = rex::path_to_utf8(d.filename());
      mv.name = Value(text, "name");
      mv.superstar = atoi(Value(text, "superstar").c_str());
      if (mv.superstar < 50 || mv.superstar >= 373) {
        REXLOG_WARN("[superstar mods] moves mod {}: superstar={} is not a superstar of the game", mv.key,
                    Value(text, "superstar"));
        continue;
      }
      mv.moves = ParseMoves(Value(text, "moves"));
      mv.own_entrance = std::clamp(atoi(Value(text, "entrance_own").c_str()), 0, 999);
      mv.champ_entrance = std::clamp(atoi(Value(text, "entrance_champ").c_str()), 0, 999);
      mv.entrance = std::clamp(atoi(Value(text, "entrance").c_str()), 0, 372);  // (another superstar's of the game)
      ReadHost(d / "superstar" / "theme.wem", mv.theme);
      mv.new_moves = ReadNewMoves(d / "superstar" / "moves");
      for (auto it = movesets.begin(); it != movesets.end(); ++it)
        if (it->superstar == mv.superstar) {
          REXLOG_WARN("[superstar mods] moves mods {} and {} are both for superstar {}: {} is used", it->key, mv.key,
                      mv.superstar, mv.key);
          movesets.erase(it);
          break;
        }
      REXLOG_INFO("[superstar mods] moves mod {}: superstar {}, {} move(s){}{}{}", mv.key, mv.superstar, mv.moves.size(),
                  mv.new_moves.empty() ? "" : ", " + std::to_string(mv.new_moves.size()) + " added",
                  mv.own_entrance ? ", entrance " + std::to_string(mv.own_entrance)
                  : mv.entrance   ? ", superstar " + std::to_string(mv.entrance) + "'s entrance"
                                  : std::string(),
                  mv.theme.empty() ? "" : ", its own theme");
      movesets.push_back(std::move(mv));
    }
    // (their superstars, and those of the moves mods gone since the last start: moves_mods.txt)
    g_moves_file = user_root / "moves_mods.txt";
    g_moves.clear();
    g_moves_mods.clear();
    for (const auto &mv : movesets)
      g_moves_mods.insert(uint32_t(mv.superstar));
    std::ifstream f(g_moves_file);
    for (std::string line; std::getline(f, line);)
      if (const uint32_t id = uint32_t(atoi(line.c_str())); id >= 50 && id < 373 && !g_moves_mods.count(id))
        g_moves_restore.insert(id);
    f.close();
    WriteMovesFile();
    g_applied_file = user_root / "moves_applied.txt";
    g_applied.clear();
    g_applied_before.clear();
    std::ifstream a(g_applied_file);
    for (std::string line; std::getline(a, line);)
      if (const size_t eq = line.find('='); eq != std::string::npos) {
        const uint32_t id = uint32_t(atoi(line.c_str()));
        g_applied[id] = std::strtoull(line.c_str() + eq + 1, nullptr, 10);
        if (const size_t colon = line.find(':', eq); colon != std::string::npos)
          g_applied_before[id] = std::strtoull(line.c_str() + colon + 1, nullptr, 10);
      }
    a.close();
    // (the save written after the copies were last made: the game saved them, what they held before is past. Kept, an
    // edit that happened to bring a copy back to it - the same entrance picked again, Lesnar's for Jeff Hardy - was
    // taken for a game closed unsaved and undone at every start, test of 2026-11-09)
    {
      std::error_code e2;
      const fs::path save = user_root / "B13EBABEBABEBABE" / "54510890" / "00000001" / "SaveData.dat" / "SaveData.Dat";
      if (!g_applied_before.empty() && fs::exists(save, e2) && fs::exists(g_applied_file, e2) &&
          fs::last_write_time(save, e2) > fs::last_write_time(g_applied_file, e2)) {
        for (const auto &[id, h] : g_applied_before)  // (MovesBase: an update the game has saved)
          fs::remove(MovesBase(id, true), e2);
        g_applied_before.clear();
        WriteAppliedFile();
        REXLOG_INFO("[superstar mods] the save was written after the moves copies were made: they are the save's now");
      }
    }
  }
  // The attire mods (type=attire with attire/attire.pac; older ones, a whole file, go through the mods folder).
  std::vector<superstar_pack::Attire> attires;
  {
    std::vector<fs::path> adirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Attires", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        adirs.push_back(it->path());
    ec.clear();
    std::sort(adirs.begin(), adirs.end());
    for (const auto &d : adirs) {
      Bytes m;
      superstar_pack::Attire at;
      if (fs::exists(d / "disabled", ec) || !ReadHost(d / "manifest.txt", m) || !ReadHost(d / "attire" / "attire.pac", at.file))
        continue;
      const std::string text(m.begin(), m.end());
      at.key = rex::path_to_utf8(d.filename());
      at.superstar = atoi(Value(text, "superstar").c_str());
      at.entry = Value(text, "attire");
      char nnn[8];
      snprintf(nnn, sizeof(nnn), "%06d", at.superstar);
      if (at.superstar < 50 || at.superstar >= 373 || at.entry.size() != 8 || at.entry.compare(0, 6, nnn) != 0) {
        REXLOG_WARN("[superstar mods] {}: superstar={} attire={} don't go together", at.key, at.superstar, at.entry);
        continue;
      }
      // A new attire: one his file (the game's, the latest pack's or the disc's) hasn't. An official DLC superstar's
      // file is in its package (content\<package>\pac\ch\chNN_dlcMM.pac; not ours, WWE12PCMODS).
      {
        Bytes game;
        bool read = ReadGame(vfs, "pac/ch/ch" + std::to_string(at.superstar) + ".pac", game);
        const std::string prefix = "ch" + std::to_string(at.superstar) + "_dlc";
        for (fs::directory_iterator it(content, ec), end; !read && !ec && it != end; it.increment(ec)) {
          if (it->path().filename() == "WWE12PCMODS")
            continue;
          std::error_code e2;
          for (fs::directory_iterator f(it->path() / "pac" / "ch", e2), fend; !read && !e2 && f != fend; f.increment(e2)) {
            const std::string name = rex::path_to_utf8(f->path().filename());
            if (_strnicmp(name.c_str(), prefix.c_str(), prefix.size()) == 0)
              read = ReadHost(f->path(), game);
          }
        }
        ec.clear();
        svrfmt::Archive g;
        // (an entrance outfit, kind 4 "000NNNA4", worn only during the entrance, is never a new attire to offer: put in
        // his file alone, as the game's own, Cena's 00013904)
        at.added = at.entry[7] == '2' && read && svrfmt::ArchiveOpen(game, g, nullptr) &&
                   std::none_of(g.root.kids.begin(), g.root.kids.end(), [&](const auto &k) { return k.name == at.entry; });
      }
      // Its own name and portraits (attire_name=, attire/SSFA_SD.dds ... SSFC_HD.dds), if it gives them.
      at.label = Value(text, "attire_name");
      // (outfit_only=1: only its entrance outfit counts, its attire is the one as made, left to the other mods)
      at.outfit_only = Value(text, "outfit_only") == "1" && !at.added;
      for (int hd = 0; hd < 2; ++hd)
        for (int k = 0; k < 3; ++k)
          ReadHost(d / "attire" / (std::string("SSF") + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds")), at.render[hd][k]);
      REXLOG_INFO("[superstar mods] attire mod {}: superstar {}, attire {}{}{}{}{}", at.key, at.superstar, at.entry,
                  at.added ? " (a new one)" : "", at.outfit_only ? " (its entrance outfit only)" : "",
                  at.label.empty() ? "" : ", named \"" + at.label + "\"",
                  at.render[1][1].empty() ? "" : ", its own render");
      attires.push_back(std::move(at));
    }
  }
  // SUPERSTAR LOOKS (wwe12_superstar_looks.cpp, cvar wwe12_superstar_looks): one more attire made here.
  Wwe12SuperstarLooksAdd([vfs](const std::string &rel, Bytes &out) { return ReadGame(vfs, rel, out); },
                         [vfs](const std::string &rel, uint32_t size, Bytes &out) { return ReadGamePart(vfs, rel, 0, size, out); },
                         user_root, attires);
  // The media mods' portraits of the game's superstars (media/portraits/NNN/SSFx_HD.dds, SSFx_SD.dds).
  std::vector<superstar_pack::MediaPortraits> media;
  {
    std::vector<fs::path> mdirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Media", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        mdirs.push_back(it->path());
    ec.clear();
    std::sort(mdirs.begin(), mdirs.end());
    for (const auto &d : mdirs) {
      if (fs::exists(d / "disabled", ec))
        continue;
      // Its songs: into the music folder beside the exe ("<pack> <number>.mp3"), where Create an Entrance's USER
      // PLAYLIST lists them (the SDK's music player, rexglue-sdk-xmp-music.patch).
      {
        Bytes m;
        ReadHost(d / "manifest.txt", m);
        std::string pack_name = Value(std::string(m.begin(), m.end()), "name");
        if (pack_name.empty())
          pack_name = rex::path_to_utf8(d.filename());
        for (auto &c : pack_name)
          if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            c = '_';
        for (fs::directory_iterator it(d / "media" / "music", ec), end; !ec && it != end; it.increment(ec)) {
          const fs::path to = mods.parent_path() / "music" / fs::u8path(pack_name + " " + rex::path_to_utf8(it->path().filename()));
          std::error_code e2;
          if (!fs::exists(to, e2) || fs::file_size(to, e2) != it->file_size(e2)) {
            fs::create_directories(to.parent_path(), e2);
            fs::copy_file(it->path(), to, fs::copy_options::overwrite_existing, e2);
            REXLOG_INFO("[superstar mods] media mod {}: song {} added to the music folder", rex::path_to_utf8(d.filename()),
                        rex::path_to_utf8(to.filename()));
          }
        }
        ec.clear();
      }
      for (fs::directory_iterator it(d / "media" / "portraits", ec), end; !ec && it != end; it.increment(ec)) {
        superstar_pack::MediaPortraits mp;
        mp.key = rex::path_to_utf8(d.filename());
        mp.superstar = atoi(rex::path_to_utf8(it->path().filename()).c_str());
        if (mp.superstar < 50 || mp.superstar >= 373)
          continue;
        bool any = false;
        for (int hd = 0; hd < 2; ++hd)
          for (int k = 0; k < 3; ++k)
            any |= ReadHost(it->path() / (std::string("SSF") + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds")), mp.dds[hd][k]);
        if (any) {
          REXLOG_INFO("[superstar mods] media mod {}: portraits of superstar {}", mp.key, mp.superstar);
          media.push_back(std::move(mp));
        }
      }
      ec.clear();
    }
  }
  // The signs mods (signs/NNN_K.dds).
  std::vector<superstar_pack::Sign> signs;
  {
    std::vector<fs::path> sdirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Signs", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        sdirs.push_back(it->path());
    ec.clear();
    std::sort(sdirs.begin(), sdirs.end());
    for (const auto &d : sdirs) {
      if (fs::exists(d / "disabled", ec))
        continue;
      int n = 0;
      for (fs::directory_iterator it(d / "signs", ec), end; !ec && it != end; it.increment(ec)) {
        const std::string f = rex::path_to_utf8(it->path().filename());
        const size_t us = f.find('_');
        superstar_pack::Sign sg;
        sg.key = rex::path_to_utf8(d.filename());
        if (it->path().extension() != ".dds" || !ReadHost(it->path(), sg.dds))
          continue;
        // NNN_K.dds: superstar NNN's sign K; <id>.dds: any sign by its number (the crowd's general ones: 4001-5151)
        const int superstar = atoi(f.c_str()), k = us == std::string::npos ? 0 : atoi(f.c_str() + us + 1);
        sg.id = us == std::string::npos ? superstar : superstar * 10 + k;
        if (us != std::string::npos && (superstar < 50 || superstar >= 373 || k < 1 || k > 4))
          continue;
        if (sg.id < 500 || sg.id > 9999)
          continue;
        signs.push_back(std::move(sg));
        ++n;
      }
      ec.clear();
      if (n)
        REXLOG_INFO("[superstar mods] signs mod {}: {} sign(s)", rex::path_to_utf8(d.filename()), n);
    }
  }
  // The main menu backgrounds mods (backgrounds/NN/menu.dds, title.dds).
  std::vector<superstar_pack::Background> backgrounds;
  {
    std::vector<fs::path> bdirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Backgrounds", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        bdirs.push_back(it->path());
    ec.clear();
    std::sort(bdirs.begin(), bdirs.end());
    for (const auto &d : bdirs) {
      if (fs::exists(d / "disabled", ec))
        continue;
      std::vector<fs::path> one;
      for (fs::directory_iterator it(d / "backgrounds", ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec))
          one.push_back(it->path());
      ec.clear();
      std::sort(one.begin(), one.end());
      for (const auto &b : one) {
        superstar_pack::Background bg;
        bg.key = rex::path_to_utf8(d.filename());
        if (!ReadHost(b / "menu.dds", bg.menu))
          continue;
        ReadHost(b / "title.dds", bg.title);
        backgrounds.push_back(std::move(bg));
      }
      if (!one.empty())
        REXLOG_INFO("[superstar mods] backgrounds mod {}: {} background(s)", rex::path_to_utf8(d.filename()), one.size());
    }
  }
  // One background drawn for this start (or the game's own): MnLayHD / MnLaySD.pac dressed, served from
  // Documents\wwe12\menu_background ahead of the mods folder (Wwe12MountMenuBackground).
  g_menu_dir.clear();
  if (!backgrounds.empty()) {
    const uint32_t seed = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count() / 1000);
    const size_t pick = (seed * 2654435761u >> 8) % (backgrounds.size() + 1);
    const fs::path dir = user_root / "menu_background";
    fs::remove_all(dir, ec);
    if (pick > 0) {
      int dressed = 0;
      for (const char *rel : {"pac/menu/MnLayHD.pac", "pac/menu/MnLaySD.pac"}) {
        Bytes f;
        if (ReadGame(vfs, rel, f) && superstar_pack::DressMenu(f, backgrounds[pick - 1]) && WriteHost(dir / fs::path(rel), f))
          ++dressed;
      }
      if (dressed)
        g_menu_dir = dir;
      REXLOG_INFO("[superstar mods] main menu background {} of {} ({}): {} file(s)", pick, backgrounds.size(),
                  backgrounds[pick - 1].key, dressed);
    }
  }
  MenuPictures(vfs, user_root, mods);
  // Motions mods (1.4: the WWE '13 I Quit referee, type=motions): motions alone, <number>.high (YANM full record) and
  // <number>.m3 (its rows), made by the player's own tool from his own disc; into the pack's bank (superstar_pack 4b'').
  std::vector<superstar_pack::ExtraMotion> motions;
  {
    std::vector<fs::path> xdirs;
    for (fs::directory_iterator it(mods / ".svrmods" / "Motions", ec), end; !ec && it != end; it.increment(ec))
      if (it->is_directory(ec))
        xdirs.push_back(it->path());
    ec.clear();
    std::sort(xdirs.begin(), xdirs.end());
    std::set<std::pair<std::string, int>> taken;  // (bank, motion): one bank's copy and the added bank may both have it
    for (const auto &d : xdirs) {
      if (fs::exists(d / "disabled", ec))
        continue;
      // (manifest "into=CA07/33": the game's bank and motion group they go into, superstar_pack::ExtraMotion)
      std::string into_bank;
      int into_group = -1;
      {
        Bytes mf;
        if (ReadHost(d / "manifest.txt", mf)) {
          const std::string into = Value(std::string(mf.begin(), mf.end()), "into");
          const size_t slash = into.find('/');
          if (slash != std::string::npos && slash > 0) {
            into_bank = into.substr(0, slash);
            into_group = atoi(into.c_str() + slash + 1);
          }
        }
      }
      size_t n = 0;
      for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path f = it->path();
        if (f.extension() != ".high")
          continue;
        superstar_pack::ExtraMotion x;
        x.motion = atoi(rex::path_to_utf8(f.stem()).c_str());
        if (x.motion <= 0 || x.motion > 0xFFFF || !taken.insert({into_bank, x.motion}).second || !ReadHost(f, x.high))
          continue;
        ReadHost(f.parent_path() / (f.stem().wstring() + L".m3"), x.m3);
        x.bank = into_bank;
        x.group = into_group;
        motions.push_back(std::move(x));
        ++n;
      }
      ec.clear();
      REXLOG_INFO("[superstar mods] motions mod {}: {} motion(s){}", rex::path_to_utf8(d.filename()), n,
                  into_bank.empty() ? std::string() : " into " + into_bank + " group " + std::to_string(into_group));
    }
  }
  // WWE '13's I Quit motions, in the exe (wwe12_iquit.cpp, resource 102): for every player, unless a motions mod
  // already brings a number or the option is off. Into the referee's group of the game's bank, as that mod.
  // (2.0, 2026-12-14, the user's decision: WWE '13's announcers' table climb - 1578 climb, 1581 stand, 1582 get down,
  // WWE '13's 1400 / 1403 / 1401 - rides in the same resource, for every player with wwe12_announcer_climb, into
  // CA07 group 9 as its motions mod had them; wwe12_announcer_table.cpp asks them ahead (Wwe12MotionReady) and does
  // nothing when they are not there)
  const bool iquit_motions = REXCVAR_GET(wwe12_iquit) && REXCVAR_GET(wwe12_iquit_wwe13_motions);
  const bool climb_motions = REXCVAR_GET(wwe12_announcer_climb);
  if (iquit_motions || climb_motions) {
    size_t n = 0, climb = 0;
    for (const auto &[name, data] : Wwe12IQuit13Files()) {
      if (name.size() < 6 || name.find('/') != std::string::npos || name.substr(name.size() - 5) != ".high")
        continue;
      superstar_pack::ExtraMotion x;
      x.motion = atoi(name.c_str());
      const bool is_climb = x.motion >= 1578 && x.motion <= 1584;  // (1583 / 1584: the fall, 2026-12-14)
      if (is_climb ? !climb_motions : !iquit_motions)
        continue;
      if (x.motion <= 0 || x.motion > 0xFFFF ||
          std::any_of(motions.begin(), motions.end(), [&](const auto &m) { return m.motion == x.motion; }))
        continue;
      x.high = data;
      const std::string m3 = name.substr(0, name.size() - 5) + ".m3";
      for (const auto &[other, rows] : Wwe12IQuit13Files())
        if (other == m3)
          x.m3 = rows;
      x.bank = "CA07";
      x.group = is_climb ? 9 : 33;
      motions.push_back(std::move(x));
      ++(is_climb ? climb : n);
    }
    if (n)
      REXLOG_INFO("[superstar mods] I Quit: {} motion(s) of the exe into CA07 group 33", n);
    if (climb)
      REXLOG_INFO("[superstar mods] announcers' table climb: {} motion(s) of the exe into CA07 group 9", climb);
  }
  if (list.empty() && attires.empty() && media.empty() && signs.empty() && movesets.empty() && motions.empty()) {
    AddRestores(GameChEtc(vfs, content));
    RemovePack(content, headers);
    return;
  }
  // The installed packs (not ours): their numbers, catalogs and folders, newest first.
  superstar_pack::Inputs in;
  std::vector<std::pair<int, fs::path>> packs;
  for (fs::directory_iterator it(content, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_directory(ec) || it->path().filename() == kPackName)
      continue;
    Bytes cat;
    if (!ReadHost(it->path() / "info" / "catalog.dlc", cat) || cat.size() < 12)
      continue;
    const int number = cat[8] | cat[9] << 8;
    in.catalogs.push_back({number, cat});
    packs.push_back({number, it->path()});
  }
  std::sort(packs.begin(), packs.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
  auto latest = [&](const std::string &rel, Bytes &out) {
    for (const auto &[n, dir] : packs)
      if (ReadHost(dir / fs::path(rel), out))
        return true;
    return ReadGame(vfs, rel, out);
  };
  if (!latest("pac/ch/chEtc.pac", in.chetc) || !latest("pac/DLC.pac", in.dlc)) {
    REXLOG_WARN("[superstar mods] chEtc.pac or DLC.pac unreadable: no added superstars");
    return;
  }
  // Portraits: the packs' DLC_HD/SD_dlcNN.pac, the disc's DLC_HD/SD.pac and menu\menuHD/SD.pac.
  for (const auto &[n, dir] : packs)
    for (fs::directory_iterator it(dir / "pac", ec), end; !ec && it != end; it.increment(ec)) {
      const std::string f = rex::path_to_utf8(it->path().filename());
      Bytes b;
      if (f.rfind("DLC_HD_", 0) == 0 && ReadHost(it->path(), b))
        in.portraits_hd.push_back(std::move(b));
      else if (f.rfind("DLC_SD_", 0) == 0 && ReadHost(it->path(), b))
        in.portraits_sd.push_back(std::move(b));
    }
  for (const auto &[rel, hd] : std::vector<std::pair<std::string, bool>>{
           {"pac/DLC_HD.pac", true}, {"pac/menu/menuHD.pac", true}, {"pac/DLC_SD.pac", false}, {"pac/menu/menuSD.pac", false}}) {
    Bytes b;
    if (ReadGame(vfs, rel, b))
      (hd ? in.portraits_hd : in.portraits_sd).push_back(std::move(b));
  }
  // Slots: each mod keeps its number; new ones take the first free slots.
  std::map<std::string, int> kept;
  {
    Bytes s;
    if (ReadHost(user_root / "superstar_slots.txt", s)) {
      const std::string text(s.begin(), s.end());
      size_t pos = 0;
      while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos)
          end = text.size();
        std::string line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r')
          line.pop_back();
        const size_t eq = line.rfind('=');
        if (eq != std::string::npos)
          kept[line.substr(0, eq)] = atoi(line.c_str() + eq + 1);
        pos = end + 1;
      }
    }
  }
  const std::vector<int> free_slots = superstar_pack::FreeSlots(in);
  std::vector<int> taken;
  std::vector<superstar_pack::Star> stars;
  for (const auto &mod : list) {
    superstar_pack::Star st;
    st.key = mod.key;
    st.name = mod.name;
    st.base = mod.base;
    st.attributes = mod.attributes;
    st.record = mod.record;
    st.moves = mod.moves;
    st.entrance = mod.entrance;
    st.own_entrance = mod.own_entrance;
    st.champ_entrance = mod.champ_entrance;
    st.new_moves = mod.new_moves;
    if (!mod.theme.empty())
      ReadHost(mod.theme, st.theme);
    const auto k = kept.find(mod.key);
    if (k != kept.end() && std::find(free_slots.begin(), free_slots.end(), k->second) != free_slots.end() &&
        std::find(taken.begin(), taken.end(), k->second) == taken.end())
      st.slot = k->second;
    stars.push_back(std::move(st));
    if (stars.back().slot)
      taken.push_back(stars.back().slot);
  }
  // (a new one only on the disc's empty records, 100-372: a DLC slot, under 100, given after the game has seen our
  // pack stays locked - not in Universe nor Create a Moveset, a freeze at its select, issue #60 2026-11-09 and FBX
  // TEST 2026-10-26. Those already in superstar_slots.txt keep theirs, as the saves have them.)
  for (auto &st : stars) {
    if (st.slot)
      continue;
    for (int s : free_slots)
      if (s >= 100 && std::find(taken.begin(), taken.end(), s) == taken.end()) {
        st.slot = s;
        taken.push_back(s);
        break;
      }
  }
  // Their entrances per attire (read by the entrance getters' hooks below).
  g_attire_entrance.clear();
  for (size_t i = 0; i < stars.size(); ++i)
    if (stars[i].slot && std::any_of(list[i].attire_entrance.begin(), list[i].attire_entrance.end(), [](const auto &k) {
          return std::any_of(k.begin(), k.end(), [](int v) { return v > 0; });
        })) {
      g_attire_entrance[uint32_t(stars[i].slot)] = list[i].attire_entrance;
      for (int k = 0; k < 3; ++k) {
        const auto &a = list[i].attire_entrance[size_t(k)];
        REXLOG_INFO("[superstar mods] {} (superstar {}): {} per attire {} / {} / {} / {} (0 = its own)", list[i].key,
                    stars[i].slot, k == 0 ? "entrances" : k == 1 ? "musics" : "videos", a[0], a[1], a[2], a[3]);
      }
    }
  // Models: the mod's, else the base's (the disc's chNNN.pac, or a pack's chNN_dlcXX.pac).
  for (size_t i = 0; i < stars.size(); ++i) {
    auto &st = stars[i];
    if (!st.slot) {
      REXLOG_WARN("[superstar mods] {}: no free superstar slot left (193 added superstars at most: turn some superstar "
                  "mods off in the launcher)", st.key);
      continue;
    }
    // Its own portraits, if any (superstar\SSFA_HD.dds ... SSFC_SD.dds).
    for (int hd = 0; hd < 2; ++hd)
      for (int k = 0; k < 3; ++k)
        ReadHost(list[i].model.parent_path() / (std::string("SSF") + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds")),
                 st.portraits[hd][k]);
    for (int a = 1; a < 4; ++a)  // (and its other attires': SSFA_HD_2.dds ... _4.dds)
      for (int hd = 0; hd < 2; ++hd)
        for (int k = 0; k < 3; ++k)
          ReadHost(list[i].model.parent_path() / (std::string("SSF") + char('A' + k) + (hd ? "_HD_" : "_SD_") +
                                                  std::to_string(a + 1) + ".dds"),
                   st.attire_portraits[a - 1][hd][k]);
    if (ReadHost(list[i].model, st.model)) {
      if (REXCVAR_GET(wwe12_belt_donor)) {
        static const std::set<int> divas = Divas(in.chetc);
        FitBelt(vfs, user_root, st, divas);
      }
      continue;
    }
    if (!ReadGame(vfs, "pac/ch/ch" + std::to_string(st.base) + ".pac", st.model))
      for (const auto &[n, dir] : packs)
        for (fs::directory_iterator it(dir / "pac" / "ch", ec), end; !ec && it != end && st.model.empty(); it.increment(ec))
          if (rex::path_to_utf8(it->path().filename()).rfind("ch" + std::to_string(st.base) + "_dlc", 0) == 0)
            ReadHost(it->path(), st.model);
    if (st.model.empty())
      REXLOG_WARN("[superstar mods] {}: no model (superstar\\ch.pac) and none for base {}", st.key, st.base);
  }
  // Entrance videos: a number that no video of the disc or of the installed packs has (the slot's if free; the
  // game treats 500-550 and 902-904 apart).
  {
    std::vector<int> used;
    auto taken_number = [&](int n) {
      if (std::find(used.begin(), used.end(), n) != used.end() || g_added_video_numbers.count(n))
        return true;
      char rel[40];
      snprintf(rel, sizeof(rel), "movies/titantron/%03d.bik", n);
      std::string game = std::string("game:/") + rel;
      std::replace(game.begin(), game.end(), '/', char(92));
      if (vfs && vfs->ResolvePath(game))
        return true;
      for (const auto &[p, dir] : packs)
        if (fs::exists(dir / fs::path(rel), ec))
          return true;
      return false;
    };
    for (size_t i = 0; i < stars.size(); ++i) {
      auto &st = stars[i];
      if (!st.slot || st.model.empty() || !ReadHost(list[i].movie, st.movie))
        continue;
      // (a movie whose biggest frame is over 120 KB, or whose frames average over 32 KB, froze the loading before the
      // entrance: Seth Rollins' 2K16 titantron, 2026-11-04; the game's own stay under 108 KB / 26.7 KB) left out
      if (st.movie.size() >= 16 && !memcmp(st.movie.data(), "BIK", 3)) {
        const uint32_t largest = uint32_t(st.movie[12]) | uint32_t(st.movie[13]) << 8 | uint32_t(st.movie[14]) << 16 |
                                 uint32_t(st.movie[15]) << 24;
        const uint32_t frames = uint32_t(st.movie[8]) | uint32_t(st.movie[9]) << 8 | uint32_t(st.movie[10]) << 16 |
                                uint32_t(st.movie[11]) << 24;
        const size_t average = frames ? st.movie.size() / frames : 0;
        // (the rate too: the game's own average at most ~26.7 KB a frame; Rollins' remade one, 53 KB a frame with
        // every frame under 100 KB, froze the same)
        if (largest > 120000 || average > 32000) {
          REXLOG_WARN("[superstar mods] {}: entrance video left out, frames of {} bytes at most, {} on average (the game"
                      " freezes over ~120 KB / ~32 KB); make it again with the Mod Maker",
                      st.key, largest, average);
          st.movie.clear();
          continue;
        }
      }
      std::vector<int> candidates = {st.slot};
      for (const auto &[from, to] : std::vector<std::pair<int, int>>{{373, 399}, {428, 499}, {551, 615}, {726, 899}})
        for (int n = from; n <= to; ++n)
          candidates.push_back(n);
      for (int n : candidates)
        if (!taken_number(n)) {
          st.movie_number = n;
          used.push_back(n);
          break;
        }
      if (!st.movie_number) {
        REXLOG_WARN("[superstar mods] {}: no free video number", st.key);
        st.movie.clear();
      }
    }
  }
  stars.erase(std::remove_if(stars.begin(), stars.end(), [](const auto &s) { return !s.slot || s.model.empty(); }),
              stars.end());
  g_movies.clear();
  g_movie_base.clear();
  g_mod_movies.clear();
  g_star_videos.clear();
  g_own_screens.clear();
  g_themes.clear();
  std::map<std::string, fs::path> star_dirs;  // (its superstar\ folder)
  for (const auto &m : list)
    star_dirs[m.key] = m.movie.parent_path();
  for (const auto &st : stars) {
    if (st.movie_number) {
      g_movies[uint32_t(st.slot)] = uint32_t(st.movie_number);
      g_movie_base[uint32_t(st.slot)] = uint32_t(st.base);
      g_mod_movies[st.key] = uint32_t(st.movie_number);
      {  // (in CREATE AN ENTRANCE's MOVIE list under its name: wwe12_arena_pages.cpp)
        std::string label = st.name;
        for (char &c : label)
          c = char(toupper(uint8_t(c)));
        g_star_videos.push_back({st.movie_number, label.empty() ? st.key : label});
      }
      std::error_code e1;
      for (const auto &[kind, file] : {std::pair<uint32_t, const char *>{1, "ribbon.bik"}, {2, "wall.bik"}})
        if (OwnScreenFits(star_dirs[st.key] / file))
          g_own_screens.insert({kind, uint32_t(st.movie_number)});  // (else left out, wwe12_arena_pages.cpp)
    }
    if (!st.theme.empty())
      g_themes.push_back({uint32_t(superstar_pack::detail::MusicNumber(st)), st.name});
  }
  for (const auto &mv : movesets)
    if (!mv.theme.empty())
      g_themes.push_back({uint32_t(superstar_pack::detail::MusicNumber(mv)), mv.name.empty() ? mv.key : mv.name});
  // A superstar of the pack whose mod is gone: the pack stays as it is (a save may use him), with a warning.
  {
    std::vector<std::string> gone;
    for (const auto &[key, slot] : PackStars(content / kPackName))
      if (std::none_of(stars.begin(), stars.end(), [&](const auto &st) { return st.key == key; }))
        gone.push_back(key + " (" + std::to_string(slot) + ")");
    std::error_code e2;
    if (!gone.empty()) {
      std::string list;
      for (const auto &g : gone)
        list += (list.empty() ? "" : ", ") + g;
      REXLOG_WARN("[superstar mods] superstar mod(s) gone but still in the pack: {}. Pack {} kept as it was (a save "
                  "may use them); take them out with the Mod Maker's CHECK MODS once no save uses them",
                  list, kPackName);
      const std::string text = "missing=" + list + "\n";
      WriteHost(user_root / "mods_warning.txt", Bytes(text.begin(), text.end()));
      // (on screen too: new superstar mods are not added and the added superstars' records not set while it lasts -
      // a real cause of "my mod doesn't show", found in Main's test of 2026-12-20)
      Wwe12DisplayNotice("Mods: " + list + " is gone but still in the pack - new superstar mods are not added. "
                         "Fix it in the Mod Maker (CHECK MODS).",
                         8.0);
      for (const auto &at : attires)  // (SUPERSTAR LOOKS: its attire goes in only with a new pack)
        if (at.key == "superstar_looks")
          REXLOG_WARN("[looks] {} not served: the pack is kept as it was (superstar mod gone: {})", at.entry, list);
      g_records.clear();  // (the kept pack's records are the save's already; its videos keep their numbers)
      g_moves.clear();
      // The kept pack's motion banks are still ours to serve (user's test of 2026-11-15: a superstar mod taken out by
      // another test left the pack "kept", this function returned here, and every I Quit motion of the pack - still
      // in it, checked - was "not ready" in the match: no bank was sent to our copy any more).
      {
        std::lock_guard<std::mutex> lock(g_zmvm_mutex);
        g_zmot_ours.clear();
        for (const auto &m : motions) {
          std::string up = m.bank.substr(0, 4);
          for (auto &c : up)
            c = char(std::toupper(static_cast<unsigned char>(c)));
          if (!up.empty())
            g_zmot_ours.insert(up);
        }
        for (const auto &b : g_zmot_ours)
          REXLOG_INFO("[superstar mods] the game's bank /ZMOT/{} served with the motions mods' motions (kept pack)", b);
      }
      return;
    }
    fs::remove(user_root / "mods_warning.txt", e2);
  }
  if (stars.empty() && attires.empty() && media.empty() && signs.empty() && movesets.empty() && motions.empty()) {
    g_moves.clear();
    AddRestores(in.chetc);
    RemovePack(content, headers);
    return;
  }
  std::vector<superstar_pack::File> files;
  std::string why;
  latest("pac/audience.pac", in.audience);
  // (attire lines of new attires, attires' own names: into copies of misc.pac and string.pac)
  if (std::any_of(attires.begin(), attires.end(), [](const auto &a) { return a.added || !a.label.empty(); }))
    latest("pac/misc.pac", in.misc);
  // (their names: text numbers from 60000, one per name, answered by the text lookup hook below)
  g_attire_texts.clear();
  {
    std::map<std::string, uint32_t> number;
    for (auto &at : attires)
      if (!at.label.empty()) {
        auto [it, fresh] = number.emplace(at.label, kAttireText + uint32_t(number.size()));
        at.label_id = it->second;
        g_attire_texts[it->second] = at.label;
      }
  }
  if (!stars.empty()) {
    if (in.misc.empty())
      latest("pac/misc.pac", in.misc);  // (moves to add, attire lines: they go into a copy of it)
    // Superstar Threads: the newest pack's table (pac\edit\edit_dlcNN.pac, the number is the pack's), else the disc's.
    for (const auto &[n, dir] : packs) {
      for (fs::directory_iterator it(dir / "pac" / "edit", ec), end; !ec && it != end; it.increment(ec))
        if (rex::path_to_utf8(it->path().filename()).rfind("edit_dlc", 0) == 0 && ReadHost(it->path(), in.edit))
          break;
      if (!in.edit.empty())
        break;
    }
    if (in.edit.empty())
      ReadGame(vfs, "pac/edit/edit.pac", in.edit);
  }
  // Added moves (other games' moves WWE '12 hasn't) off by default since 2026-11-10: with them the game's shared move
  // tables were changed for everyone - a running superstar went through the ropes after an Irish whip (not without
  // mods, test copy), a 2009 Maria mod broke every Gut Kick (players), 2K17 AJ Styles' moves ended 1-2 m off. Their
  // slots keep the base's move; wwe12_added_moves = true brings them back.
  if (!REXCVAR_GET(wwe12_added_moves)) {
    size_t dropped = 0;
    auto drop = [&](std::vector<superstar_pack::NewMove> &moves, std::vector<std::pair<int, int>> &slots) {
      std::set<int> numbers;
      for (const auto &m : moves)
        numbers.insert(m.number);
      slots.erase(std::remove_if(slots.begin(), slots.end(), [&](const auto &s) { return numbers.count(s.second) != 0; }),
                  slots.end());
      dropped += moves.size();
      moves.clear();
    };
    for (auto &st : stars)
      drop(st.new_moves, st.moves);
    for (auto &mv : movesets)
      drop(mv.new_moves, mv.moves);
    if (dropped)
      REXLOG_INFO("[superstar mods] {} added move(s) left out (wwe12_added_moves off): their slots keep the base's", dropped);
  }
  // (the moves mods' added moves: into a copy of misc.pac too)
  if (in.misc.empty() && std::any_of(movesets.begin(), movesets.end(), [](const auto &mv) { return !mv.new_moves.empty(); }))
    latest("pac/misc.pac", in.misc);
  // (and their motions' parameters: into a copy of m3.pac)
  {
    auto with_m3 = [](const std::vector<superstar_pack::NewMove> &v) {
      return std::any_of(v.begin(), v.end(), [](const auto &m) { return !m.m3.empty(); });
    };
    if (std::any_of(movesets.begin(), movesets.end(), [&](const auto &mv) { return with_m3(mv.new_moves); }) ||
        std::any_of(stars.begin(), stars.end(), [&](const auto &st) { return with_m3(st.new_moves); }))
      latest("pac/m3.pac", in.m3);
    if (in.m3.empty() && std::any_of(motions.begin(), motions.end(), [](const auto &x) { return !x.m3.empty(); }))
      latest("pac/m3.pac", in.m3);
    auto with_mv = [](const std::vector<superstar_pack::NewMove> &v) {
      return std::any_of(v.begin(), v.end(), [](const auto &m) { return !m.mvmot.empty(); });
    };
    if (std::any_of(movesets.begin(), movesets.end(), [&](const auto &mv) { return with_mv(mv.new_moves); }) ||
        std::any_of(stars.begin(), stars.end(), [&](const auto &st) { return with_mv(st.new_moves); }))
      latest("pac/menu/mvMot.pac", in.mvmot);
  }
  // Themes: the game's sound\Music.pck (read in parts) and the newest pack's pac\sound_dlc_NN.pac.
  if (std::any_of(stars.begin(), stars.end(), [](const auto &s) { return !s.theme.empty(); }) ||
      std::any_of(movesets.begin(), movesets.end(), [](const auto &mv) { return !mv.theme.empty(); })) {
    in.music.Open([vfs](uint64_t at, uint32_t size, Bytes &out) { return ReadGamePart(vfs, "sound/Music.pck", at, size, out); });
    for (const auto &[n, dir] : packs) {
      for (fs::directory_iterator it(dir / "pac", ec), end; !ec && it != end; it.increment(ec))
        if (rex::path_to_utf8(it->path().filename()).rfind("sound_dlc_", 0) == 0 && ReadHost(it->path(), in.sound_pac))
          break;
      if (!in.sound_pac.empty())
        break;
    }
  }
  // (the added moves beside their templates in the game's situation sets too: m.pac read in parts, zmvm_add.h)
  std::string zmvm_log;
  if (std::any_of(movesets.begin(), movesets.end(), [](const auto &mv) { return !mv.new_moves.empty(); }) ||
      std::any_of(stars.begin(), stars.end(), [](const auto &st) { return !st.new_moves.empty(); }) ||
      std::any_of(motions.begin(), motions.end(), [](const auto &x) { return !x.bank.empty(); })) {
    rex::filesystem::Entry *m_entry = vfs ? vfs->ResolvePath("game:\\pac\\m.pac") : nullptr;
    if (m_entry && m_entry->size() > 0x8000) {
      in.m_pac_size = m_entry->size();
      in.m_pac = [vfs](uint64_t at, uint32_t size, Bytes &out) { return ReadGamePart(vfs, "pac/m.pac", at, size, out); };
      in.zmvm_log = &zmvm_log;
    }
  }
  // (two mods' different added moves on one number: the later one renumbered within its kind of move)
  if (const int n = superstar_pack::SpreadNewMoves(stars, movesets, in.misc, in.m3); n > 0)
    REXLOG_INFO("[superstar mods] {} added move(s) renumbered: another mod's move had the number", n);
  in.extra_motions = std::move(motions);
  if (!superstar_pack::Build(in, stars, files, &why, attires, media, signs, movesets)) {
    REXLOG_WARN("[superstar mods] pack not made: {}", why);
    return;
  }
  if (!why.empty())
    REXLOG_WARN("[superstar mods] {}", why);
  for (const auto &at : attires)
    if (at.key == "superstar_looks")
      REXLOG_INFO("[looks] {} served: put in pack {} as superstar {}'s attire", at.entry, kPackName, at.superstar);
  if (!zmvm_log.empty())
    REXLOG_INFO("[superstar mods] added moves: {}", zmvm_log);
  // (the situation sets the pack serves, by their game names: the lookup hook below tries ours first)
  {
    std::lock_guard<std::mutex> lock(g_zmvm_mutex);
    g_zmvm_ours.clear();
    g_zmot_ours.clear();
    for (const auto &f : files) {
      svrfmt::Epac e;
      if (f.path.rfind("pac/m_dlc", 0) != 0 || !svrfmt::EpacRead(f.data, e))
        continue;
      for (const auto &g : e.groups)
        if (g.type == "ZMOT")
          for (const auto &en : g.entries)
            if (!en.name.empty() && std::islower(static_cast<unsigned char>(en.name[0]))) {
              std::string up = en.name.substr(0, 4);
              for (auto &c : up)
                c = char(std::toupper(static_cast<unsigned char>(c)));
              g_zmot_ours.insert(up);
            }
      for (const auto &g : e.groups)
        if (g.type == "ZMVM")
          for (const auto &en : g.entries) {
            std::string up = en.name.substr(0, 4);
            for (auto &c : up)
              c = char(std::toupper(static_cast<unsigned char>(c)));
            while (!up.empty() && (up.back() == ' ' || up.back() == '\0'))
              up.pop_back();
            g_zmvm_ours.insert(up);
          }
    }
    for (const auto &b : g_zmot_ours)
      REXLOG_INFO("[superstar mods] the game's bank /ZMOT/{} served with the motions mods' motions", b);
    if (!g_zmvm_ours.empty())
      REXLOG_INFO("[superstar mods] {} situation set(s) of the game served with the added moves", g_zmvm_ours.size());
  }
  {  // (what the string.pac way left, 2026-11-02)
    std::error_code e2;
    fs::remove_all(user_root / "attire_names", e2);
  }
  // The added superstars' entrance videos served over the game's files too (Documents\wwe12\pack_movies\movies\
  // titantron\NNN.bik): the game looked for Mankind's 108 in no pack, only GAME:, though the pack lists it (Warrior's 104,
  // listed after it, played; 2026-11-02, cause not found). Written when missing or another size; others removed.
  {
    const fs::path dir = user_root / "pack_movies", mdir = dir / "movies" / "titantron";
    std::error_code e2;
    std::set<std::string> keep;
    for (const auto &st : stars) {
      if (st.movie.empty() || st.movie_number <= 0 || st.movie_number >= 1000)
        continue;
      char name[16];
      snprintf(name, sizeof(name), "%03d.bik", st.movie_number);
      keep.insert(name);
      const fs::path to = mdir / name;
      if (!fs::exists(to, e2) || fs::file_size(to, e2) != st.movie.size())
        WriteHost(to, st.movie);
    }
    for (fs::directory_iterator it(mdir, e2), end; !e2 && it != end; it.increment(e2))
      if (!keep.count(rex::path_to_utf8(it->path().filename())))
        fs::remove(it->path(), e2);
    std::string game_device;
    if (!keep.empty() && vfs && vfs->FindSymbolicLink("game:", game_device)) {
      auto overlay = std::make_unique<rex::filesystem::HostPathDevice>(game_device, dir, true);
      if (overlay->Initialize() && vfs->RegisterOverlay(game_device, std::move(overlay)))
        REXLOG_INFO("[superstar mods] {} entrance video(s) served from {}", keep.size(), rex::path_to_utf8(dir));
    }
  }
  for (const auto &f : files)
    if (f.path.rfind("sound/", 0) == 0 || f.path.rfind("pac/sound_dlc_", 0) == 0)
      REXLOG_INFO("[superstar mods] themes: {} ({} bytes)", f.path, f.data.size());
  // Their records as the save keeps them (the select screen's roster, below): the pack's CHAR / DAT record without
  // its first 4 bytes, its 16-bit numbers big-endian (13 of them, found on 254 records of a save, 2026-10-26).
  g_records.clear();
  g_moves.clear();
  g_originals.clear();
  g_ref_moves.clear();
  {
    svrfmt::Archive etc;
    if (svrfmt::ArchiveOpen(in.chetc, etc, nullptr))
      for (auto &k : etc.root.kids)
        if (k.group == "CHAR" && k.name == "PRO " && svrfmt::ArchiveExpand(k))
          for (auto &c : k.kids) {
            if (svrfmt::ArchiveData(c).size() != 1072)
              continue;
            if (c.id == 139)
              g_cena_moves = SavedMoves(svrfmt::ArchiveData(c));
            g_ref_moves[c.id] = SavedMoves(svrfmt::ArchiveData(c));
            if (std::any_of(movesets.begin(), movesets.end(), [&](const auto &mv) { return uint32_t(mv.superstar) == c.id; }))
              g_originals[c.id] = SavedMoves(svrfmt::ArchiveData(c));
          }
  }
  for (const auto &f : files) {
    svrfmt::Archive etc;
    if (f.path != "pac/ch/chEtc.pac" || !svrfmt::ArchiveOpen(f.data, etc, nullptr))
      continue;
    for (auto &k : etc.root.kids)
      if (k.group == "CHAR" && k.name == "PRO " && svrfmt::ArchiveExpand(k))
        for (auto &c : k.kids) {
          const Bytes d = svrfmt::ArchiveData(c);
          if (d.size() == 1072 &&
              std::any_of(stars.begin(), stars.end(), [&](const auto &st) { return uint32_t(st.slot) == c.id; }))
            g_moves[c.id] = SavedMoves(d);
          // (a moves mod's superstar: the save's copy of his moves and entrance made again too, so a save made before
          // the mod gets them; it also undoes his moveset edited in the game while the mod is on)
          if (d.size() == 1072 &&
              std::any_of(movesets.begin(), movesets.end(), [&](const auto &mv) { return uint32_t(mv.superstar) == c.id; })) {
            g_moves[c.id] = SavedMoves(d);
            REXLOG_INFO("[superstar mods] superstar {}: his moves and entrance from a moves mod", c.id);
          }
        }
    for (auto &k : etc.root.kids)
      if (k.group == "CHAR" && k.name == "DAT " && svrfmt::ArchiveExpand(k))
        for (auto &c : k.kids) {
          const Bytes d = svrfmt::ArchiveData(c);
          if (d.size() != 290 || std::none_of(stars.begin(), stars.end(), [&](const auto &st) { return uint32_t(st.slot) == c.id; }))
            continue;
          Bytes r(d.begin() + 4, d.end());
          for (const size_t at : {36, 38, 40, 236, 238, 240, 242, 244, 252, 254, 268, 270, 272})
            std::swap(r[at], r[at + 1]);
          g_records[c.id] = std::move(r);
        }
  }
  AddRestores(in.chetc);
  // The numbers kept for next time.
  {
    std::string text;
    for (const auto &[key, slot] : kept)
      if (std::none_of(stars.begin(), stars.end(), [&](const auto &s) { return s.key == key; }))
        text += key + "=" + std::to_string(slot) + "\n";  // (a mod switched off keeps its number)
    for (const auto &st : stars)
      text += st.key + "=" + std::to_string(st.slot) + "\n";
    WriteHost(user_root / "superstar_slots.txt", Bytes(text.begin(), text.end()));
    // and their own video numbers (their ribbon and wall are served under it; wwe12_arena_pages.cpp mounts the
    // entrances before this runs, so it reads them from here, as the slots)
    std::string movies;
    for (const auto &[key, n] : g_mod_movies)
      movies += key + "=" + std::to_string(n) + "\n";
    WriteHost(user_root / "superstar_movies.txt", Bytes(movies.begin(), movies.end()));
  }
  // Written again only when it changed (the videos too: their numbers and contents are in the files).
  uint64_t h = 0xCBF29CE484222325ull;
  for (const auto &f : files) {
    h = Fnv(Bytes(f.path.begin(), f.path.end()), h);
    h = Fnv(f.data, h);
  }
  char stamp[32];
  snprintf(stamp, sizeof(stamp), "%016llx", static_cast<unsigned long long>(h));
  Bytes old;
  const fs::path stamp_file = content / kPackName / "wwe12pc_stamp.txt";
  Bytes old_header;  // (one made without the license mask, below, is made again)
  if (ReadHost(stamp_file, old) && std::string(old.begin(), old.end()) == stamp &&
      ReadHost(headers / (std::string(kPackName) + ".header"), old_header) && old_header.size() == 332 &&
      old_header[0x148] == 0xFF && old_header[0x14B] == 0xFF) {
    REXLOG_INFO("[superstar mods] {} added superstar(s), pack {} unchanged", stars.size(), kPackName);
    if (!fs::exists(content / kPackName / "wwe12pc_stars.txt", ec)) {  // (packs made before the list)
      std::string list;
      for (const auto &st : stars)
        list += st.key + "=" + std::to_string(st.slot) + "\n";
      WriteHost(content / kPackName / "wwe12pc_stars.txt", Bytes(list.begin(), list.end()));
    }
    return;
  }
  if (fs::exists(content / kPackName, ec))
    BackupSave(user_root, "before the mods pack (WWE12PCMODS) changed");
  fs::remove_all(content / kPackName, ec);
  for (const auto &f : files)
    if (!WriteHost(content / kPackName / fs::path(f.path), f.data)) {
      REXLOG_WARN("[superstar mods] could not write {}", f.path);
      return;
    }
  WriteHost(stamp_file, Bytes(stamp, stamp + 16));
  {
    std::string list;
    for (const auto &st : stars)
      list += st.key + "=" + std::to_string(st.slot) + "\n";
    WriteHost(content / kPackName / "wwe12pc_stars.txt", Bytes(list.begin(), list.end()));
  }
  // Its header, as an installed pack's (the first one found, else a blank one): device 1, type 2, display name
  // (UTF-16BE) at 8, file name at 0x108.
  Bytes header;
  for (fs::directory_iterator it(headers, ec), end; !ec && it != end && header.size() != 332; it.increment(ec))
    if (it->path().stem() != kPackName && !ReadHost(it->path(), header))
      header.clear();
  if (header.size() != 332) {
    header.assign(332, 0);
    header[3] = 1;
    header[7] = 2;
  }
  // The game's title (0x140, big-endian) and the license mask after the content data (0x148, all bits): a blank
  // header had none, the game took the pack as not owned (its content list state 1, not 2: sub_826B13D0) and its
  // superstars showed nowhere when no pack of the game's was installed (2026-10-28).
  const uint8_t title[4] = {0x54, 0x51, 0x08, 0x90};
  std::copy(title, title + 4, header.begin() + 0x140);
  std::fill(header.begin() + 0x148, header.begin() + 0x14C, uint8_t(0xFF));
  std::fill(header.begin() + 8, header.begin() + 0x108 + 42, uint8_t(0));
  const std::string display = "WWE '12 PC superstar mods";
  for (size_t i = 0; i < display.size(); ++i)
    header[9 + 2 * i] = uint8_t(display[i]);
  for (size_t i = 0; kPackName[i]; ++i)
    header[0x108 + i] = uint8_t(kPackName[i]);
  WriteHost(headers / (std::string(kPackName) + ".header"), header);
  // The game's cache is made from the packs present (wwe12_dlc.cpp): emptied for the new one.
  for (fs::directory_iterator it(user_root / "xbox_cache", ec), end; !ec && it != end; it.increment(ec))
    fs::remove_all(it->path(), ec);
  for (const auto &st : stars)
    REXLOG_INFO("[superstar mods] {} \"{}\" = superstar {} (base {}){}", st.key, st.name, st.slot, st.base,
                st.movie_number ? ", own entrance video " + std::to_string(st.movie_number) : std::string());
  REXLOG_INFO("[superstar mods] pack {} written ({} files), game cache emptied", kPackName, files.size());
}

// PLAY WITHOUT MODS (--wwe12_no_mods): the pack goes too, but a save that uses its superstars may be refused or
// rewritten without them, so this game's saving doesn't count. Before the game lists its packs, the save (and the
// achievements) is copied and the pack moved into Documents\wwe12\NoModsSession; the next start puts both back
// (before anything else reads them), whatever this game wrote. A step that fails leaves the session as it is, to be
// tried again at the next start.
namespace {

fs::path NoModsDir(const fs::path &user_root) { return user_root / "NoModsSession"; }

void EmptyGameCache(const fs::path &user_root) {
  std::error_code ec;
  for (fs::directory_iterator it(user_root / "xbox_cache", ec), end; !ec && it != end; it.increment(ec))
    fs::remove_all(it->path(), ec);
}

}  // namespace

void Wwe12NoModsRestore(const fs::path &user_root) {
  const fs::path session = NoModsDir(user_root);
  std::error_code ec;
  if (user_root.empty() || !fs::exists(session / "session.txt", ec))
    return;
  const fs::path content = user_root / "0000000000000000" / "54510890" / "00000002",
                 headers = user_root / "0000000000000000" / "54510890" / "Headers" / "00000002",
                 save = user_root / "B13EBABEBABEBABE" / "54510890",
                 ach = user_root / "achievements" / "54510890.toml";
  bool ok = true;
  // What the game without mods saved is not kept in the save, but it is not thrown away either: if it differs from
  // the copy made at the start, it goes to SaveBackups first (a manual backup, never pruned; the launcher's SAVES page
  // lists it and can restore it).
  {
    std::error_code e;
    auto same_tree = [](const fs::path &a, const fs::path &b) {
      std::error_code e1;
      size_t na = 0, nb = 0;
      for (fs::recursive_directory_iterator it(a, e1), end; !e1 && it != end; it.increment(e1)) {
        if (!it->is_regular_file(e1))
          continue;
        ++na;
        const fs::path other = b / fs::relative(it->path(), a, e1);
        if (e1 || !fs::is_regular_file(other, e1) || fs::file_size(other, e1) != it->file_size(e1))
          return false;
        std::ifstream fa(it->path(), std::ios::binary), fb(other, std::ios::binary);
        if (!std::equal(std::istreambuf_iterator<char>(fa), std::istreambuf_iterator<char>(),
                        std::istreambuf_iterator<char>(fb)))
          return false;
      }
      for (fs::recursive_directory_iterator it(b, e1), end; !e1 && it != end; it.increment(e1))
        if (it->is_regular_file(e1))
          ++nb;
      return !e1 && na == nb;
    };
    const bool has_now = fs::exists(save, e), had_before = fs::exists(session / "save", e);
    if (has_now && (!had_before || !same_tree(save, session / "save"))) {
      const std::time_t now = std::time(nullptr);
      std::tm tm{};
      localtime_s(&tm, &now);
      char stamp[32];
      std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &tm);
      std::string name = std::string(stamp) + "_nomods";
      const fs::path dest = user_root / "SaveBackups" / name;
      fs::create_directories(dest / "B13EBABEBABEBABE", e);
      if (!e)
        fs::copy(save, dest / "B13EBABEBABEBABE" / "54510890", fs::copy_options::recursive, e);
      if (!e && fs::exists(ach)) {
        fs::create_directories(dest / "achievements", e);
        if (!e)
          fs::copy_file(ach, dest / "achievements" / "54510890.toml", e);
      }
      if (!e) {
        std::ofstream(dest / "backup.txt") << "manual\nWhat a game without mods saved (put aside before the save was put back)\n";
        REXLOG_INFO("[no mods] what the game without mods saved was kept in SaveBackups\\{}", name);
      } else {
        REXLOG_WARN("[no mods] could not keep what the game without mods saved ({}): it is undone", e.message());
        std::error_code ignore;
        fs::remove_all(dest, ignore);
      }
    }
  }
  auto put_back = [&](const fs::path &from, const fs::path &to) {
    std::error_code e;
    if (!fs::exists(from, e))
      return;
    fs::remove_all(to, e);
    fs::create_directories(to.parent_path(), e);
    fs::rename(from, to, e);
    if (e) {
      REXLOG_WARN("[no mods] could not put {} back: {}", rex::path_to_utf8(to), e.message());
      ok = false;
    }
  };
  put_back(session / "pack", content / kPackName);
  put_back(session / (std::string(kPackName) + ".header"), headers / (std::string(kPackName) + ".header"));
  if (fs::exists(session / "no_save", ec))
    fs::remove_all(save, ec);  // (there was none: the one this game made goes)
  put_back(session / "save", save);
  if (fs::exists(session / "no_achievements", ec))
    fs::remove(ach, ec);
  put_back(session / "achievements.toml", ach);
  if (!ok)
    return;
  EmptyGameCache(user_root);
  fs::remove_all(session, ec);
  REXLOG_INFO("[no mods] back from a game without mods: save and pack {} as before it", kPackName);
}

void Wwe12NoModsHide(const fs::path &user_root) {
  const fs::path session = NoModsDir(user_root);
  const fs::path content = user_root / "0000000000000000" / "54510890" / "00000002",
                 headers = user_root / "0000000000000000" / "54510890" / "Headers" / "00000002",
                 save = user_root / "B13EBABEBABEBABE" / "54510890",
                 ach = user_root / "achievements" / "54510890.toml";
  std::error_code ec;
  if (user_root.empty() || fs::exists(session, ec) || !fs::exists(content / kPackName, ec))
    return;  // (no pack: nothing to hide, saving stays as usual)
  fs::create_directories(session, ec);
  if (fs::exists(save, ec))
    fs::copy(save, session / "save", fs::copy_options::recursive, ec);
  else
    std::ofstream(session / "no_save") << "1\n";
  if (!ec && fs::exists(ach))
    fs::copy_file(ach, session / "achievements.toml", ec);
  else if (!ec)
    std::ofstream(session / "no_achievements") << "1\n";
  if (ec) {
    REXLOG_WARN("[no mods] the save could not be copied ({}): pack {} left in", ec.message(), kPackName);
    std::error_code ignore;
    fs::remove_all(session, ignore);
    return;
  }
  std::ofstream(session / "session.txt") << "a game without mods: its saving is undone at the next start\n";
  fs::rename(content / kPackName, session / "pack", ec);
  if (ec) {
    REXLOG_WARN("[no mods] pack {} could not be moved ({}): left in", kPackName, ec.message());
    Wwe12NoModsRestore(user_root);
    return;
  }
  fs::rename(headers / (std::string(kPackName) + ".header"), session / (std::string(kPackName) + ".header"), ec);
  EmptyGameCache(user_root);
  REXLOG_INFO("[no mods] pack {} put aside and the save copied: this game's saving is undone at the next start",
              kPackName);
}

REX_EXTERN(__imp__sub_82A316A0);  // the entrance video's path (n): movies\titantron\%03d.bik
REX_EXTERN(__imp__sub_828C21A8);  // entrance: the current event
REX_EXTERN(__imp__sub_828CEF58);  // ... its entrant {+8 set, +16 place}
REX_EXTERN(__imp__sub_823F8270);  // place -> ...
REX_EXTERN(__imp__sub_8267CD30);  // ... -> its Superstar (+16 number x 100 + attire)

namespace {

// The Superstar entering now (its number), 0 if none (outside an entrance).
uint32_t Entering(const PPCContext &ctx, uint8_t *base) {
  auto call = [&](void (*fn)(PPCContext &, uint8_t *), uint32_t a) {
    PPCContext x = ctx;
    x.r3.u64 = a;
    fn(x, base);
    return x.r3.u32;
  };
  if (!bd::mem::load<uint32_t>(0x8324DF2C))  // (the entrance manager sub_828C21A8 reads)
    return 0;
  const uint32_t event = call(__imp__sub_828C21A8, 0);
  if (!event)
    return 0;
  const uint32_t entrant = call(__imp__sub_828CEF58, event);
  if (!entrant || !bd::mem::load<uint8_t>(entrant + 8))
    return 0;
  const uint32_t superstar = call(__imp__sub_8267CD30, call(__imp__sub_823F8270, bd::mem::load<uint32_t>(entrant + 16)));
  return superstar ? bd::mem::load<uint32_t>(superstar + 16) / 100 : 0;  // (number x 100 + attire: 8702)
}

}  // namespace

// The superstar entering now (his number), 0 if none (wwe12_arena_pages.cpp: his waist belt).
uint32_t Wwe12EnteringSuperstar(const PPCContext &ctx, uint8_t *base) { return Entering(ctx, base); }

// ---- An entrance per attire (2.0, 2026-12-20; Kaiko's attire<N>_entrance=, MIT, credit in THIRD_PARTY.md) ----
// The match's entrance block per place (read 2026-12-20): S = manager + 36 + place x 280, a copy of the superstar's
// profile block (chEtc CHAR / PRO + 0x1D4: music, video, entrance, champion's, multi-title's; the defaults at S + 0..,
// the values at S + 12..): S + 16 the entrance, S + 18 the champion's, S + 20 the multi-title's, S + 195 set = a
// created entrance (its parts' numbers at S + 38 + part x 34). Getters: sub_828C82E8(manager, place, part) the entrance
// (SvR 2011's sub_82756538), sub_828C9390 the champion's, sub_828C93E8 the multi-title's; sub_828C80C8(manager, place)
// set = a team's entrance (the team's record answers instead). The game's own entrance per attire is code: Cody
// Rhodes (205) in his second attire (attire digit 1) gets music and video 426 (sub_828CA448 / sub_828C83F0: the place's
// superstar x 100 + attire x 10 + kind, sub_8267CD30(sub_823F8270(place)) + 16). Here: a place whose superstar is an
// added one with an entrance for the attire he wears gets it from all three getters (so he walks out with it with or
// without a title), unless his place has a created entrance or a team's. Music (S + 12, sub_828CA448) and video
// (S + 14, sub_828C83F0) the same, but like Cody's only while the player left them as they were (value = default).
REX_EXTERN(__imp__sub_828C82E8);
REX_EXTERN(__imp__sub_828C9390);
REX_EXTERN(__imp__sub_828C93E8);
REX_EXTERN(__imp__sub_828C80C8);
namespace {
// what: 0 the entrance, 1 the music, 2 the video.
int AttireEntrance(const PPCContext &ctx, uint8_t *base, uint32_t manager, uint32_t place, int what = 0) {
  if (g_attire_entrance.empty() || !manager || place >= 16)
    return 0;
  const uint32_t s = manager + 36 + place * 280;
  if (bd::mem::load<uint8_t>(s + 195))  // (a created entrance: the player's, left alone)
    return 0;
  if (what && bd::mem::load<uint16_t>(s + 12 + 2 * (what - 1)) != bd::mem::load<uint16_t>(s + 2 * (what - 1)))
    return 0;  // (music / video changed by the player: his)
  PPCContext x = ctx;
  x.r3.u64 = manager;
  x.r4.u64 = place;
  __imp__sub_828C80C8(x, base);
  if (x.r3.u32)  // (a team's entrance)
    return 0;
  x = ctx;
  x.r3.u64 = place;
  __imp__sub_823F8270(x, base);
  __imp__sub_8267CD30(x, base);
  if (!x.r3.u32)
    return 0;
  const uint32_t key = bd::mem::load<uint32_t>(x.r3.u32 + 16);
  const auto it = g_attire_entrance.find(key / 100);
  const uint32_t attire = (key % 100) / 10;
  if (it == g_attire_entrance.end() || attire >= 4 || it->second[size_t(what)][attire] <= 0)
    return 0;
  const int n = it->second[size_t(what)][attire];
  static std::atomic<uint32_t> logged[3][16];
  const uint32_t mark = key * 1000 + uint32_t(n);
  if (logged[what][place].exchange(mark) != mark)
    REXLOG_INFO("[superstar mods] superstar {} attire {} (place {}): {} {}", key / 100, attire + 1, place,
                what == 0 ? "entrance" : what == 1 ? "music" : "video", n);
  return n;
}
}  // namespace
extern "C" REX_FUNC(sub_828C82E8) {
  const PPCContext in = ctx;
  __imp__sub_828C82E8(ctx, base);
  if (in.r5.u32 == 0)  // (part 0: the entrance; a created entrance's parts are left to the game)
    if (const int n = AttireEntrance(in, base, in.r3.u32, in.r4.u32))
      ctx.r3.u64 = uint32_t(n);
}
extern "C" REX_FUNC(sub_828C9390) {
  const PPCContext in = ctx;
  __imp__sub_828C9390(ctx, base);
  if (const int n = AttireEntrance(in, base, in.r3.u32, in.r4.u32))
    ctx.r3.u64 = uint32_t(n);
}
extern "C" REX_FUNC(sub_828C93E8) {
  const PPCContext in = ctx;
  __imp__sub_828C93E8(ctx, base);
  if (const int n = AttireEntrance(in, base, in.r3.u32, in.r4.u32))
    ctx.r3.u64 = uint32_t(n);
}
REX_EXTERN(__imp__sub_828CA448);
REX_EXTERN(__imp__sub_828C83F0);
extern "C" REX_FUNC(sub_828CA448) {  // (the music)
  const PPCContext in = ctx;
  __imp__sub_828CA448(ctx, base);
  if (const int n = AttireEntrance(in, base, in.r3.u32, in.r4.u32, 1))
    ctx.r3.u64 = uint32_t(n);
}
extern "C" REX_FUNC(sub_828C83F0) {  // (the video)
  const PPCContext in = ctx;
  __imp__sub_828C83F0(ctx, base);
  if (const int n = AttireEntrance(in, base, in.r3.u32, in.r4.u32, 2))
    ctx.r3.u64 = uint32_t(n);
}


// (wwe12_arena_pages.cpp: whether a media mod has a ribbon / wall for that video number)
bool Wwe12ModScreen(uint32_t kind, uint32_t n);

// The added superstars' own themes (music number, name), for the jukebox (wwe12_jukebox.cpp).
std::vector<std::pair<uint32_t, std::string>> Wwe12AddedThemes() { return g_themes; }

// How many added superstars the pack has (wwe12_heap_probe.cpp: the heaps grown only for many).
size_t Wwe12AddedSuperstarCount() { return g_records.size(); }
// (an added superstar: the Universe's brand reset leaves his brand as it is, wwe12_universe.cpp, 2026-11-09)
bool Wwe12AddedSuperstar(uint32_t id) { return g_records.count(id) != 0; }

// A lookup of "MVSB/M%03d" / "MVSW/M%03d" (an entrant's ribbon / wall) while an added superstar with its own is
// entering: the name it is served under ("MVSB/M<its video number>"), else "".
std::string Wwe12OwnScreen(const std::string &asked, const PPCContext &ctx, uint8_t *base) {
  if (g_own_screens.empty() || asked.size() < 7 || asked.compare(0, 3, "MVS") || (asked[3] != 'B' && asked[3] != 'W') ||
      asked.compare(4, 2, "/M"))
    return {};
  const auto movie = g_movies.find(Entering(ctx, base));
  if (movie == g_movies.end() || !g_own_screens.count({asked[3] == 'B' ? 1u : 2u, movie->second}))
    return {};
  char name[16];
  snprintf(name, sizeof(name), "MVS%c/M%03u", asked[3], movie->second);
  return name;
}

// (not the full-screen videos the same function opens: 500-520, 640 x 640, a title match's title graphic before the
// entrances, and 900-909 (900: 1024 x 512). The first entrant is already "entering" then: an added superstar going
// first put his titantron in the title graphic's place, Discord 2026-11-05, Jay. The entrance videos are 320 x 320.)
static bool EntranceVideoNumber(uint32_t n) { return !(n >= 500 && n < 600) && !(n >= 900 && n < 910); }

extern "C" REX_FUNC(sub_82A316A0) {
  if (!g_movies.empty() && EntranceVideoNumber(ctx.r3.u32)) {
    const uint32_t id = Entering(ctx, base);
    auto it = g_movies.find(id);
    // (only the video his own entrance asks for - his base's number, his own, or 999, a created superstar's: a team's
    // entrance asks for the team's video, which stays. Discord 2026-11-10: an added superstar's titantron came over
    // the one chosen for his team. Solo, the log shows 261 asked for Jeff Hardy, base 261.)
    const bool team = it != g_movies.end() && ctx.r3.u32 != 999 && ctx.r3.u32 != id && ctx.r3.u32 != it->second &&
                      !(g_movie_base.count(id) && g_movie_base[id] == ctx.r3.u32);
    REXLOG_INFO("[superstar mods] entrance video {} (superstar entering: {}){}", ctx.r3.u32, id,
                it == g_movies.end() ? std::string()
                : team               ? std::string(" -> kept: not his entrance's own (a team's, another's)")
                                     : " -> its own, " + std::to_string(it->second));
    if (it != g_movies.end() && !team)
      ctx.r3.u64 = it->second;
  }
  __imp__sub_82A316A0(ctx, base);
}

// Whether video number n's titantron has a minitron (sub_82A31538(n): a byte per number, 1 = yes; else the stage
// screen shows the superstar's wall, MVSW, in its place). Slater / Gabriel, Miz / Morrison have none: a VIDEOS mod's
// titantron for them (made with its own minitron below) showed its wall there, or nothing without one (Max Matus'
// "Created Trons Glitch", 2026-11-04). A number whose titantron a VIDEOS mod replaced has its minitron.
REX_EXTERN(__imp__sub_82A31538);
extern "C" REX_FUNC(sub_82A31538) {
  const uint32_t n = ctx.r3.u32;
  __imp__sub_82A31538(ctx, base);
  if (ctx.r3.u32 != 0 && ctx.r3.u32 != 1 && g_mod_minitrons.count(n)) {
    static std::set<uint32_t> told;
    if (told.insert(n).second)
      REXLOG_INFO("[superstar mods] video {}: the game has no minitron for it ({}); its VIDEOS mod's minitron shown", n,
                  ctx.r3.u32);
    ctx.r3.u64 = 1;
  }
}

// The arena's entrance screens (sub_828D7xxx, once per entrance): with the entrant's video number n, sub_82A31578(n,
// kind) says whether it has a movie of that kind in pac\evt\evtmov.pac: 2 its wall (MVSW/M%03d, 256 x 256), 1 its
// ribbon (MVSB/M%03d, 1024 x 32, its name around the arena); without them the arena's are shown (its wall, its ribbon
// MVAB, kind 3). An added superstar has its base's video number: it showed the base's ribbon and wall (Ultimate
// Warrior on Ted DiBiase's 261, 2026-11-01). It has the arena's, unless its mod has its own (superstar\ribbon.bik,
// wall.bik, made by the Mod Maker): served in evtmov.pac under its own video number (wwe12_arena_pages.cpp), the
// game's lookup of its base's name sent there (Wwe12OwnScreen).
REX_EXTERN(__imp__sub_82A31578);
extern "C" REX_FUNC(sub_82A31578) {
  const uint32_t n = ctx.r3.u32, kind = ctx.r4.u32;
  __imp__sub_82A31578(ctx, base);
  if (kind != 1 && kind != 2)
    return;
  if (!g_records.empty()) {
    const uint32_t id = Entering(ctx, base);
    if (g_records.count(id)) {
      const auto movie = g_movies.find(id);
      const bool own = movie != g_movies.end() && g_own_screens.count({kind, movie->second});
      REXLOG_INFO("[superstar mods] superstar {} entering: {} {}{}", id, own ? "its own" : "the arena's",
                  kind == 1 ? "ribbon" : "wall", own ? " (" + std::to_string(movie->second) + ")" : std::string());
      ctx.r3.u64 = own ? 1 : 0;
      return;
    }
  }
  // a game superstar's ribbon / wall from a media mod (VIDEOS page; one it hadn't: added)
  if (Wwe12ModScreen(kind, n))
    ctx.r3.u64 = 1;
}

bool Wwe12ZmotOurs(const std::string &name) {
  std::lock_guard<std::mutex> lock(g_zmvm_mutex);
  return g_zmot_ours.count(name) != 0;
}

// The game's archive lookup by path: sub_827D98D8(path r3, out r4) -> the entry or 0 (sub_827F29F0: the first mounted
// archive that has the name). A situation set the pack serves with the added moves (zmvm_add.h: "/ZMVM/stat" for the
// game's "/ZMVM/STAT") is asked for by its lowercase name first, so ours is taken whatever order the archives are in;
// the game's when the pack has none.
REX_EXTERN(__imp__sub_827D98D8);
extern "C" REX_FUNC(sub_827D98D8) {
  const uint32_t path = ctx.r3.u32;
  uint32_t ours = 0;
  if (path) {
    const char *p = bd::mem::at<char>(path);
    const bool zmot = p[0] == '/' && p[1] == 'Z' && p[2] == 'M' && p[3] == 'O' && p[4] == 'T' && p[5] == '/';
    if (zmot) {  // (a game's bank with a motions mod's motions in a group: ours, "/ZMOT/ca07")
      std::string name;
      for (int i = 6; i < 12 && p[i]; ++i)
        name += p[i];
      std::lock_guard<std::mutex> lock(g_zmvm_mutex);
      if (g_zmot_ours.count(name)) {
        uint32_t &at = g_zmot_path_at[name];
        if (!at) {
          std::string low = "/ZMOT/" + name;
          for (size_t i = 6; i < low.size(); ++i)
            low[i] = char(std::tolower(static_cast<unsigned char>(low[i])));
          at = REX_KERNEL_MEMORY()->SystemHeapAlloc(uint32_t(low.size() + 1), 4);
          if (at)
            memcpy(bd::mem::at<char>(at), low.c_str(), low.size() + 1);
        }
        ours = at;
      }
    }
    if (p[0] == '/' && p[1] == 'Z' && p[2] == 'M' && p[3] == 'V' && p[4] == 'M' && p[5] == '/') {
      std::string name;
      for (int i = 6; i < 12 && p[i]; ++i)
        name += p[i];
      std::lock_guard<std::mutex> lock(g_zmvm_mutex);
      if (g_zmvm_ours.count(name)) {
        uint32_t &at = g_zmvm_path_at[name];
        if (!at) {
          std::string low = "/ZMVM/" + name;
          for (size_t i = 6; i < low.size(); ++i)
            low[i] = char(std::tolower(static_cast<unsigned char>(low[i])));
          at = REX_KERNEL_MEMORY()->SystemHeapAlloc(uint32_t(low.size() + 1), 4);
          if (at)
            memcpy(bd::mem::at<char>(at), low.c_str(), low.size() + 1);
        }
        ours = at;
      }
    }
  }
  if (ours) {
    const uint64_t r4 = ctx.r4.u64;
    ctx.r3.u64 = ours;
    __imp__sub_827D98D8(ctx, base);
    if (ctx.r3.u32) {
      static std::set<uint32_t> told;  // (once each: which of ours the game took)
      std::lock_guard<std::mutex> lock(g_zmvm_mutex);
      if (told.insert(ours).second)
        REXLOG_INFO("[superstar mods] {} asked: ours ({})", bd::mem::str(path), bd::mem::str(ours));
      return;
    }
    REXLOG_WARN("[superstar mods] {} asked: ours ({}) not found, the game's", bd::mem::str(path), bd::mem::str(ours));
    ctx.r3.u64 = path, ctx.r4.u64 = r4;
  }
  __imp__sub_827D98D8(ctx, base);
}

// A text of ours under a number no string.pac table has (the Story Designer's added scenes, wwe12_story_scenes.cpp).
void Wwe12AddText(uint32_t number, const std::string &text) { g_attire_texts[number] = text; }

// The game's texts by number: sub_827DB6D0(texts, table, number) -> the text (guest address) or 0, by a binary search
// of each loaded string.pac table ({position, length, number, 0} rows); sub_827DB610, the same search, -> a byte of
// the table it is in (255: none). The attires' own names (kAttireText...) are answered when no table has them.
REX_EXTERN(__imp__sub_827DB6D0);
extern "C" REX_FUNC(sub_827DB6D0) {
  const uint32_t number = ctx.r5.u32;
  __imp__sub_827DB6D0(ctx, base);
  if (ctx.r3.u32 || number < kAttireText)
    return;
  const auto it = g_attire_texts.find(number);
  if (it == g_attire_texts.end())
    return;
  uint32_t &at = g_attire_text_at[number];
  if (!at) {
    at = REX_KERNEL_MEMORY()->SystemHeapAlloc(uint32_t(it->second.size() + 1), 4);
    if (at)
      memcpy(bd::mem::at<char>(at), it->second.c_str(), it->second.size() + 1);
  }
  ctx.r3.u64 = at;
}
REX_EXTERN(__imp__sub_827DB610);
extern "C" REX_FUNC(sub_827DB610) {
  const uint32_t texts = ctx.r3.u32, table = ctx.r4.u32, number = ctx.r5.u32;
  __imp__sub_827DB610(ctx, base);
  if (ctx.r3.u32 != 255 || number < kAttireText || !g_attire_texts.count(number))
    return;
  ctx.r3.u64 = texts, ctx.r4.u64 = table, ctx.r5.u64 = 9;  // (as "ORIGINAL ATTIRE"'s)
  __imp__sub_827DB610(ctx, base);
}

// The select screen's candidates (sub_828ADFB8: numbers 50..372 that the save says are unlocked). The save keeps its
// own copy of every superstar's record (the roster: [0x8317FA08] + index * 286, index = u16 table 0x8307B5E0[number];
// sub_82684BF8 / sub_82684910 read it), made when it first saw the superstar: its name, ratings and "unlocked" (byte
// 247) are shown from there. A number another mod had before kept that one's copy (FBX TEST at 86, where an old
// test's superstar was: hidden as locked, then shown as "DLC 37" with OVERALL 0 and a black screen at the match,
// 2026-10-26, wwe12_roster_probe): an added superstar's copy is made again from its record when it differs, unlocked.
void Wwe12UniverseForgetRelations(const PPCContext &in, uint8_t *base, uint32_t id);  // (wwe12_universe.cpp)
REXCVAR_DEFINE_BOOL(wwe12_added_relations_reset, true, "WWE12",
                    "Added superstars start the Universe with no allies or rivals (once per superstar and mod).");
// Its Universe allies and rivals: those of the number's former owner (Damien Sandow at 116 had Eve as ally and four
// Divas as rivals, 2026-11-05): emptied once per added superstar and mod (relations_cleared.txt: "number=hash" of
// its record, its brand and "unlocked" left out), by the Universe's Wwe12UniverseForgetRelations; the ones the
// player makes afterwards stay.
// Called by the select screen (below) and by the Universe menu (wwe12_universe.cpp, sub_82545A70): a player going
// straight to the Universe sees them empty too; the second call does nothing.
// 2026-12-20, a player's report (1.5.0: Kurt Angle's and Cody Rhodes' front grapples made both men fall): the check
// on John Cena's copy alone failed at +0x2E8 (a colour block, which the game changes: his own save, or a pack's
// chEtc.pac other than the one his save was made with), so the added superstars got no moves at all. When Cena's fails,
// the same place is checked on every superstar of the chEtc.pac, on the bytes nothing changes (0-5 and 0x1EC-0x2E7,
// not 0x292 / 0x296), and taken when most agree; then looked for from those records; and if still nowhere, said on
// screen. false = Cena's check only (before 2.0).
REXCVAR_DEFINE_BOOL(wwe12_moves_place_check, true, "WWE12",
                    "Added superstars: when the check of the save's moves place on John Cena alone fails, check it on "
                    "every superstar (a player's report, 2026-12-20).");
REXCVAR_DEFINE_BOOL(wwe12_moves_place_test, false, "WWE12",
                    "Dev: the check on John Cena alone taken as failed, to try the check on every superstar.");
REXCVAR_DEFINE_BOOL(wwe12_superstar_roster_fix, true, "WWE12",
                    "Added superstars: the save's copy of their record made again when it differs (unlocked).");
// The added superstars' copies of their records made again when they differ, unlocked (the select screen's hook below
// and the Universe menu, through Wwe12ForgetAddedRelations: a player going straight to the Universe didn't see an
// added superstar until he had been to the select screen once - AJ Styles, test of 2026-11-09).
void WriteRecAppliedFile() {
  std::string text;
  for (const auto &[id, h] : g_rec_applied) {
    text += std::to_string(id) + "=" + std::to_string(h);
    if (const auto b = g_rec_before.find(id); b != g_rec_before.end())
      text += ":" + std::to_string(b->second);
    text += "\n";
  }
  if (!g_rec_applied_file.empty())
    WriteHost(g_rec_applied_file, Bytes(text.begin(), text.end()));
}

void RemakeAddedRecords() {
  const uint32_t roster = REXCVAR_GET(wwe12_superstar_roster_fix) ? bd::mem::load<uint32_t>(0x8317FA08) : 0;
  bool wrote = false;
  for (const auto &[id, rec] : g_records) {
    const uint32_t index = id < 373 ? bd::mem::load<uint16_t>(0x8307B5E0 + id * 2) : 0xFFFF;
    if (!roster || index >= 373)
      continue;
    const uint32_t at = roster + index * 286;
    // (the mod's record and the save's copy hashed alike: its brand and "unlocked" byte left out)
    uint64_t h = 0xCBF29CE484222325ull, now = 0xCBF29CE484222325ull;
    for (uint32_t k = 0; k < 286 && k < rec.size(); ++k)
      if (k != 247 && (k < 24 || k >= 28)) {
        h = (h ^ rec[k]) * 0x100000001B3ull;
        now = (now ^ bd::mem::load<uint8_t>(at + k)) * 0x100000001B3ull;
      }
    bool his_now = true;  // (his name +42..+73)
    for (uint32_t k = 42; k < 74 && his_now; ++k)
      his_now = bd::mem::load<uint8_t>(at + k) == rec[k];
    // The player's copy: his, the mod's record the one last made (none noted yet: the copy the earlier versions made
    // at the last start, edited since), and not the copy as it was before it was last made (the game closed unsaved):
    // kept - his attributes, size, abilities edited in the game -, unlocked only.
    const auto applied = g_rec_applied.find(id);
    const auto before = g_rec_before.find(id);
    if (his_now && (applied == g_rec_applied.end() || applied->second == h) &&
        !(before != g_rec_before.end() && before->second == now)) {
      if (!bd::mem::load<uint8_t>(at + 247))
        bd::mem::store<uint8_t>(at + 247, 1);
      if (applied == g_rec_applied.end()) {
        g_rec_applied[id] = h;
        wrote = true;
      }
      continue;
    }
    if (applied == g_rec_applied.end() || applied->second != h || before == g_rec_before.end() || before->second != now)
      g_rec_applied[id] = h, g_rec_before[id] = now, wrote = true;
    // (its brand, +24..+27 - the Universe reads +27, sub_826D2B50; EDIT BRAND and the transfers write there - is the
    // player's: compared, it made the copy again with the pack's brand at the next exhibition, Discord 2026-11-05,
    // ChrisX's Goldberg always back on SmackDown; found by the Universe conversation)
    bool same = true;
    uint32_t first = 0;
    for (uint32_t k = 0; k < 286 && same; ++k)
      if (!(same = k == 247 || (k >= 24 && k < 28) || bd::mem::load<uint8_t>(at + k) == rec[k]))
        first = k;
    if (same && bd::mem::load<uint8_t>(at + 247))
      continue;
    // (made again, its brand stays the player's when the copy is already this superstar - its name +42..+73: the brand was compared no more but still written over, Goldberg back from WCW to SmackDown after a
    // restart or a match, a player's report and the Universe conversation, 2026-11-09. The pack's brand only for a
    // copy that isn't him yet: a first install.)
    // (by his name only: +40 is the slot's number, any superstar's there - a slot another added superstar had before
    // kept that one's brand, AJ Styles made RAW came on SmackDown, test of 2026-11-09)
    bool his = true;
    for (uint32_t k = 42; k < 74 && his; ++k)
      his = bd::mem::load<uint8_t>(at + k) == rec[k];
    if (!his)
      g_slot_was_another.insert(id);
    uint8_t brand[4];
    for (uint32_t k = 0; k < 4; ++k)
      brand[k] = bd::mem::load<uint8_t>(at + 24 + k);
    const uint8_t was = bd::mem::load<uint8_t>(at + first);  // (for the log, before it's written over)
    for (uint32_t k = 0; k < 286; ++k)
      if (k != 247 && !(his && k >= 24 && k < 28))
        bd::mem::store<uint8_t>(at + k, rec[k]);
    bd::mem::store<uint8_t>(at + 247, 1);
    REXLOG_INFO("[superstar mods] superstar {}: the save's copy of its record made again ({}; brand {:02X}{:02X}{:02X}{:02X} "
                "{})",
                id,
                same ? std::string("it was locked")
                     : fmt::format("first diff at +{}: save {:02X} pack {:02X}", first, was, rec[first]),
                brand[0], brand[1], brand[2], brand[3], his ? "kept, the player's" : "the pack's: a first install");
  }
  if (wrote)
    WriteRecAppliedFile();
}

void Wwe12ForgetAddedRelations(const PPCContext &ctx, uint8_t *base) {
  RemakeAddedRecords();
  if (bd::mem::load<uint32_t>(0x8317FA08) && !g_relations_file.empty() &&
      REXCVAR_GET(wwe12_added_relations_reset)) {
    static std::set<std::string> done;
    static bool read = false;
    if (!read) {
      read = true;
      Bytes f;
      if (ReadHost(g_relations_file, f)) {
        std::string s(f.begin(), f.end()), line;
        for (char c : s + "\n")
          if (c == '\n' || c == '\r') {
            if (!line.empty())
              done.insert(line);
            line.clear();
          } else {
            line += c;
          }
      }
    }
    bool wrote = false;
    for (const auto &[id, rec] : g_records) {
      uint32_t h = 2166136261u;
      for (size_t k = 0; k < rec.size(); ++k)
        if (k != 247 && (k < 24 || k >= 28))
          h = (h ^ rec[k]) * 16777619u;
      const std::string key = std::to_string(id) + "=" + std::to_string(h);
      if (done.count(key))
        continue;
      Wwe12UniverseForgetRelations(ctx, base, id);
      done.insert(key);
      wrote = true;
    }
    if (wrote) {
      std::string s;
      for (const auto &k : done)
        s += k + "\n";
      WriteHost(g_relations_file, Bytes(s.begin(), s.end()));
    }
  }
}

// The save's copies put right: called by the select screen (below) and, since 2026-12-23, at each row chosen in the menus
// (wwe12_quit.cpp, sub_8253C3F0; the save is loaded by then): CREATE MODES > CUSTOM MOVE-SET opened before any match
// showed the moves without the mod's (Randy Orton's RKO and Punt Kick, the user's test), and a mod's update wasn't there.
void Wwe12SuperstarSaveCopies(const PPCContext &ctx, uint8_t *base) {
  {  // (once: the video numbers without a minitron, sub_82A31538's table, for the log)
    static bool told = false;
    const uint32_t table = bd::mem::load<uint32_t>(0x8324E254), count = bd::mem::load<uint32_t>(0x8324E264);
    if (!told && table && count) {
      told = true;
      std::string other;
      for (uint32_t n = 0; n < count && n < 1000; ++n)
        if (const uint8_t v = bd::mem::load<uint8_t>(table + n); v > 1)
          other += " " + std::to_string(n) + ":" + std::to_string(v);
      REXLOG_INFO("[superstar mods] video numbers without a minitron (of {}):{}", count, other);
    }
  }
  const uint32_t roster = REXCVAR_GET(wwe12_superstar_roster_fix) ? bd::mem::load<uint32_t>(0x8317FA08) : 0;
  Wwe12ForgetAddedRelations(ctx, base);  // (their Universe allies and rivals, once)
  // Its moves and entrance too: the save keeps them after the records (SaveData.Dat: the records at 0x1C, the moves at
  // 324792, 1068 bytes each, same order). A disc's empty record's were empty: no entrance (FBX TEST at 108, 2026-10-26).
  // Only once that place holds John Cena's as they should be: his bytes past his moves and entrance blocks (from 486;
  // and before them, 0-5), which neither a moves mod nor a moveset edited in the game changes (2026-11-03; all 1068
  // before, and a moves mod for Cena made it fail).
  uint32_t moves = roster ? roster - 0x1C + 324792 : 0;
  const auto index_of = [](uint32_t id) { return id < 373 ? uint32_t(bd::mem::load<uint16_t>(0x8307B5E0 + id * 2)) : 0xFFFFu; };
  // (a few bytes may differ: something the save keeps about him changes as one plays - byte 658 was 01 for 00 in the
  // user's save, and every added superstar went without his moves and entrance, 2026-11-07; the right place matches
  // hundreds of bytes, so 8 at most may differ)
  const auto cena_at = [&](uint32_t base_moves) {
    if (!base_moves || g_cena_moves.size() != 1068 || index_of(139) >= 373)
      return false;
    int off = 0;
    for (uint32_t k = 0; k < 1068 && off <= 8; k = k == 5 ? 486 : k + 1)
      off += bd::mem::load<uint8_t>(base_moves + index_of(139) * 1068 + k) != g_cena_moves[k];
    return off <= 8;
  };
  bool found = cena_at(moves) && !REXCVAR_GET(wwe12_moves_place_test);
  // (not there: John Cena's record looked for in the save's memory, from the roster on - the moves' place taken from
  // where his is, if his index puts it on a whole record. SvR 2007 Lita, added, had no entrance, the game went straight
  // to her opponent's: "not found where expected", 2026-11-07; what was there is logged, to see why)
  if (moves && !found && !g_moves.empty() && g_cena_moves.size() == 1068 && index_of(139) < 373 &&
      !REXCVAR_GET(wwe12_moves_place_test)) {
    static bool told = false;
    const uint32_t expected = moves + index_of(139) * 1068;
    uint32_t first_diff = 0xFFFFFFFF;
    for (uint32_t k = 0; k < 1068 && first_diff == 0xFFFFFFFF; k = k == 5 ? 486 : k + 1)
      if (bd::mem::load<uint8_t>(expected + k) != g_cena_moves[k])
        first_diff = k;
    const uint8_t *from = bd::mem::at<uint8_t>(roster), *to = from + 8 * 1024 * 1024;
    const uint8_t *hit = std::search(from, to, g_cena_moves.begin() + 486, g_cena_moves.end());
    uint32_t moved = 0;
    if (hit != to) {
      const uint32_t rec = roster + uint32_t(hit - from) - 486;
      if (rec >= index_of(139) * 1068 && cena_at(rec - index_of(139) * 1068))
        moved = rec - index_of(139) * 1068;
    }
    if (!told)
      REXLOG_WARN("[superstar mods] the save's moves not where expected ({:08X}, Cena index {} at {:08X}, first byte off: "
                  "{}, there {:02X} wanted {:02X}); Cena's record found {}; moves place {}",
                  moves, index_of(139), expected, first_diff, first_diff < 1068 ? bd::mem::load<uint8_t>(expected + first_diff) : 0,
                  first_diff < 1068 ? g_cena_moves[first_diff] : 0,
                  hit != to ? fmt::format("at {:08X} (roster + {})", roster + uint32_t(hit - from) - 486, uint32_t(hit - from) - 486) : "nowhere",
                  moved ? fmt::format("{:08X} (expected + {})", moved, int64_t(moved) - int64_t(moves)) : "not found: added superstars' left as they are");
    told = true;
    if (moved) {
      moves = moved;
      found = true;
    }
  }
  // (Cena's alone failed: every superstar's stable bytes, at the expected place, then looked for)
  if (moves && !found && !g_moves.empty() && REXCVAR_GET(wwe12_moves_place_check)) {
    const auto stable = [](uint32_t k) { return k < 6 || (k >= 0x1EC && k < 0x2E8 && k != 0x292 && k != 0x296); };
    // (how many superstars, not a mod's, have their stable bytes at base + index * 1068: 2 bytes off at most each)
    const auto agree = [&](uint32_t base_moves, int &checked) {
      int ok = 0;
      checked = 0;
      for (const auto &[id, ref] : g_ref_moves) {
        if (ref.size() != 1068 || index_of(id) >= 373 || g_moves.count(id) || g_moves_mods.count(id))
          continue;
        const uint32_t at = base_moves + index_of(id) * 1068;
        if (!bd::mem::try_at<uint8_t>(at) || !bd::mem::try_at<uint8_t>(at + 1067))
          continue;
        ++checked;
        int off = 0;
        for (uint32_t k = 0; k < 1068 && off <= 2; ++k)
          off += stable(k) && bd::mem::load<uint8_t>(at + k) != ref[k];
        ok += off <= 2;
      }
      return ok;
    };
    const auto good = [](int ok, int checked) { return ok >= 5 && ok * 2 >= checked; };
    int checked = 0;
    int ok = agree(moves, checked);
    std::string how;
    if (good(ok, checked)) {
      found = true;
      how = "the expected place";
    } else {
      // (looked for: a few superstars' bytes 0x1EC-0x291 searched from the roster on, the place each gives scored)
      const uint8_t *from = bd::mem::at<uint8_t>(roster), *to = from + 8 * 1024 * 1024;
      int tried = 0;
      for (const auto &[id, ref] : g_ref_moves) {
        if (found || tried >= 12)
          break;
        if (ref.size() != 1068 || index_of(id) >= 373 || g_moves.count(id) || g_moves_mods.count(id))
          continue;
        ++tried;
        const uint8_t *hit = std::search(from, to, ref.begin() + 0x1EC, ref.begin() + 0x292);
        if (hit == to)
          continue;
        const uint32_t rec = roster + uint32_t(hit - from) - 0x1EC;
        if (rec < index_of(id) * 1068)
          continue;
        int c2 = 0;
        const int ok2 = agree(rec - index_of(id) * 1068, c2);
        if (good(ok2, c2)) {
          moves = rec - index_of(id) * 1068;
          found = true;
          ok = ok2;
          checked = c2;
          how = fmt::format("found from superstar {}'s ({:+} from the expected place)", id,
                            int64_t(moves) - int64_t(roster - 0x1C + 324792));
        }
      }
    }
    if (found) {
      REXLOG_INFO("[superstar mods] the save's moves place checked on every superstar: {} ({} of {} agree): added "
                  "superstars' moves written",
                  how, ok, checked);
    } else {
      static bool shown = false;
      REXLOG_WARN("[superstar mods] the save's moves place not found on any superstar ({} of {} agree at the expected "
                  "place): added superstars keep the moves the save has for their numbers (their grapples may fail)",
                  ok, checked);
      if (!shown) {
        shown = true;
        Wwe12DisplayNotice("Added superstars: their moves could not be set in this save (see the log)", 8.0);
      }
    }
  }
  std::vector<uint32_t> restored;
  for (const auto &[id, mv] : g_moves) {
    if (!found || index_of(id) >= 373)
      continue;
    if (g_moves_restore.count(id))
      restored.push_back(id);  // (put back once: then forgotten)
    const uint32_t at = moves + index_of(id) * 1068;
    bool same = true;
    for (uint32_t k = 0; k < 1068 && same; ++k)
      same = bd::mem::load<uint8_t>(at + k) == mv[k];
    if (same)
      continue;
    const uint64_t h = Fnv(mv, 0xCBF29CE484222325ull);
    Bytes now(1068);
    for (uint32_t k = 0; k < 1068; ++k)
      now[k] = bd::mem::load<uint8_t>(at + k);
    const uint64_t now_h = Fnv(now, 0xCBF29CE484222325ull);
    std::string why_made;
    Bytes put = mv;      // what the save's copy gets
    Bytes merged_from;   // (MovesBase: the mod's record the player's edits were told from)
    if (!g_moves_restore.count(id)) {
      const auto applied = g_applied.find(id);
      // (past both entrance blocks, +0x1D4 and +0x1E0, 12 bytes each: from 0x1EC. It started at 486, inside the second
      // block's champion entrances, which the game sets when an entrance is picked in it: the copy was taken for
      // another superstar's and made again at every select screen, the entrance undone; a moveset, before, stayed.
      // A player's report, 2026-11-08)
      // (and +0x292 / +0x296, which the game sets to 1 when an entrance is picked in it - +0x292 found by the log below: Lesnar's picked for Jeff Hardy, saved,
      // came back as his own at the next start - the copy taken for another's again, the save's diff, 2026-11-09)
      // (2026-11-10, a player's report: a moveset copied in the game onto Giant Bernard didn't stay. The save's copy
      // keeps per-superstar data past 0x1EC - colour blocks at 0x2E8 / 0x354 / 0x3C0 - and 0-5 differ between men,
      // divas and empty slots, so a copy made in the game could change them and be taken for another's. Now another's
      // only when the roster's copy in the same place had another name (RemakeAddedRecords, as the brand); the first
      // byte that differs there is still logged. Without the roster fix, the bytes as before.)
      bool foreign = false;
      uint32_t foreign_at = 0;
      for (uint32_t k = 0; k < 1068 && !foreign_at; k = k == 5 ? 0x1EC : k + 1)
        if (k != 0x292 && k != 0x296 && bd::mem::load<uint8_t>(at + k) != mv[k])
          foreign_at = k ? k : 0xFFFF;
      foreign = roster ? g_slot_was_another.count(id) != 0 : foreign_at != 0;
      if (foreign_at == 0xFFFF)
        foreign_at = 0;
      bool original = false;
      if (const auto o = g_originals.find(id); o != g_originals.end()) {
        original = true;
        for (uint32_t k = 0; k < 1068 && original; ++k)
          original = bd::mem::load<uint8_t>(at + k) == o->second[k];
      }
      const auto before = g_applied_before.find(id);
      const bool unsaved = before != g_applied_before.end() && before->second == now_h;
      const bool keep_edits = REXCVAR_GET(wwe12_mods_keep_edits);
      if (applied != g_applied.end() && applied->second == h && !foreign && !original && !unsaved) {
        if (keep_edits) {
          static std::set<uint32_t> noted;  // (the mod's record as it is in the save, for its next update)
          Bytes b;
          if (noted.insert(id).second && (!ReadHost(MovesBase(id, false), b) || b != mv))
            WriteHost(MovesBase(id, false), mv);
        }
        // (the mod's, edited in the game since: kept. Its first byte off the mod's past the moves, if any, said once)
        static std::set<std::pair<uint32_t, uint64_t>> told;
        if (foreign_at && told.insert({id, now_h}).second)
          REXLOG_INFO("[superstar mods] superstar {}: the save's copy of its moves kept, edited in the game (+0x{:X} is "
                      "{:02X}, the mod's {:02X})",
                      id, foreign_at, bd::mem::load<uint8_t>(at + foreign_at), mv[foreign_at]);
        // (its first 6 bytes - man / diva / created - put back all the same: the game never changes them, and a wrong
        // kind there made the added superstar's front grapples fail, both falling: Kurt Angle, a player's save,
        // 2026-12-20. Its moveset and entrances, edited in the game, stay)
        bool head = true;
        for (uint32_t k = 0; k < 6 && head; ++k)
          head = bd::mem::load<uint8_t>(at + k) == mv[k];
        if (!head) {
          std::string was;
          for (uint32_t k = 0; k < 6; ++k) {
            was += fmt::format("{:02X}", bd::mem::load<uint8_t>(at + k));
            bd::mem::store<uint8_t>(at + k, mv[k]);
          }
          REXLOG_INFO("[superstar mods] superstar {}: the save's copy kept (edited in the game), its kind bytes 0-5 "
                      "put back ({} -> the mod's)",
                      id, was);
        }
        continue;
      }
      // (why, in the log: an entrance picked in the game came back as the mod's three times, 2026-11-09)
      why_made = applied == g_applied.end() ? "never made" : applied->second != h ? "the mod changed" : "";
      if (foreign)
        why_made += fmt::format("{}another superstar's (the roster had another name there); +0x{:X} is {:02X}, the "
                                "mod's {:02X}",
                                why_made.empty() ? "" : "; ", foreign_at, bd::mem::load<uint8_t>(at + foreign_at),
                                mv[foreign_at]);
      if (foreign) {  // (every byte that differs, the entrance blocks too)
        std::string all;
        int n = 0;
        for (uint32_t k = 0; k < 1068; ++k)
          if (bd::mem::load<uint8_t>(at + k) != mv[k] && n++ < 24)
            all += fmt::format(" {:X}:{:02X}/{:02X}", k, bd::mem::load<uint8_t>(at + k), mv[k]);
        why_made += fmt::format(" - {} bytes differ:{}", n, all);
      }
      if (original)
        why_made += why_made.empty() ? "the game's own record" : "; the game's own record";
      if (unsaved)
        why_made += why_made.empty() ? "as before it was last made (not saved since)" : "; as before it was last made";
      // The mod's own updated, on a copy that is his: the player's edits stay.
      if (keep_edits && applied != g_applied.end() && !foreign && !original) {
        Bytes old;
        const bool known = ReadHost(MovesBase(id, unsaved), old) && old.size() == 1068 &&
                           (unsaved || Fnv(old, 0xCBF29CE484222325ull) == applied->second);
        if (known) {
          auto m = Wwe12MergeMoves(old, now, mv);
          put = std::move(m.record);
          merged_from = std::move(old);
          why_made += fmt::format("; the player's edits kept: {} number(s), {} from the mod", m.kept, m.updated);
        } else if (!unsaved && now_h != applied->second) {
          // (the mod's old record not kept - put in the save before this option -, but its hash says the copy isn't it
          // any more: edited, kept whole, as Kaiko's SvR 2011 port does (own=, superstar_mods.cpp, MIT). Never edited:
          // the mod's new one. The next update is told number by number)
          put = now;
          std::copy_n(mv.begin(), 6, put.begin());
          merged_from = mv;
          why_made += "; edited in the game, the mod's old record not known: kept whole";
        }
      }
    }
    if (REXCVAR_GET(wwe12_mods_keep_edits)) {
      std::error_code ec;
      if (g_moves_restore.count(id))
        fs::remove(MovesBase(id, false), ec);
      else
        WriteHost(MovesBase(id, false), mv);
      if (merged_from.empty() || put == now)
        fs::remove(MovesBase(id, true), ec);
      else
        WriteHost(MovesBase(id, true), merged_from);
    }
    if (!merged_from.empty() && put == now) {  // (nothing of the update to write: the copy is the player's as it is)
      g_applied[id] = h;
      g_applied_before.erase(id);
      WriteAppliedFile();
      continue;
    }
    for (uint32_t k = 0; k < 1068; ++k)
      bd::mem::store<uint8_t>(at + k, put[k]);
    REXLOG_INFO("[superstar mods] superstar {}: the save's copy of its moves and entrance made again ({})", id,
                why_made.empty() ? "a mod gone: put back" : why_made);
    g_slot_was_another.erase(id);
    if (g_moves_restore.count(id)) {
      g_applied.erase(id);
      g_applied_before.erase(id);
    } else {
      // (what it held before: kept from the first time while the game hasn't saved since)
      if (!(g_applied_before.count(id) && g_applied_before[id] == now_h))
        g_applied_before[id] = now_h;
      g_applied[id] = h;
    }
    WriteAppliedFile();
  }
  for (uint32_t id : restored) {
    g_moves.erase(id);
    g_moves_restore.erase(id);
  }
  if (!restored.empty())
    WriteMovesFile();
}

REX_EXTERN(__imp__sub_828ADFB8);
extern "C" REX_FUNC(sub_828ADFB8) {
  Wwe12SuperstarSaveCopies(ctx, base);
  __imp__sub_828ADFB8(ctx, base);
}


// The dressed menu files (a main menu background drawn for this start), served ahead of the mods folder.
void Wwe12MountMenuBackground(rex::filesystem::VirtualFileSystem *vfs, const std::string &game_device) {
  if (g_menu_dir.empty())
    return;
  auto overlay = std::make_unique<rex::filesystem::HostPathDevice>(game_device, g_menu_dir, true);
  if (!overlay->Initialize() || !vfs->RegisterOverlay(game_device, std::move(overlay)))
    REXLOG_WARN("[superstar mods] could not serve {}", rex::path_to_utf8(g_menu_dir));
}

// Test: the added moves' motions. sub_827D8E30(pack r3, id r4) = the index of an entry id in an opened pack, -1 if
// none (wwe12_universe.cpp): with wwe12_moves_probe, the lookups of the motion groups 186-190 and of the motions
// 57000-57199 (and Suplex 3's 50176, for a game motion's way) go to the log ([moves probe]), with what came back - do
// the game look for an added move's motion, and in which pack (2026-11-08)
REXCVAR_DEFINE_BOOL(wwe12_moves_probe, false, "WWE12",
                    "Test: the lookups of the added moves' motions (groups 186-190, motions 57000-57199) to the log.");
REX_EXTERN(__imp__sub_827D8E30);
extern "C" REX_FUNC(sub_827D8E30) {
  const uint32_t pack = ctx.r3.u32, id = ctx.r4.u32, lr = uint32_t(ctx.lr);
  __imp__sub_827D8E30(ctx, base);
  static int logged = 0;
  if (REXCVAR_GET(wwe12_moves_probe) && logged < 2000 &&
      ((id >= 186 && id <= 190) || (id >= 57000 && id < 57200) || id == 50176)) {
    ++logged;
    REXLOG_INFO("[moves probe] pack {:08X} id {} -> index {} (lr {:08X}, pack head {:08X} {:08X})", pack, id,
                int32_t(ctx.r3.u32), lr, pack ? bd::mem::load<uint32_t>(pack) : 0, pack ? bd::mem::load<uint32_t>(pack + 4) : 0);
  }
}
