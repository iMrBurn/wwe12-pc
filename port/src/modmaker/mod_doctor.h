// CHECK MODS page: the mod doctor, after the one in Kaiko's SvR 2011 Mod Maker (mod_check.cpp; credit in
// docs/mod_maker.md). It reads every installed mod (mods\.svrmods\<Kind>\<id>) and says in plain words what will go
// wrong in the game and what to do, with a button when the Mod Maker can do it. Each rule is something the game or
// the launcher really does (the file it comes from in brackets):
//  - added superstars (src/native/wwe12_superstar_mods.cpp, superstar_pack.h): a base the game has, a model that
//    reads, at most 20 bones a mesh (the game's palette), no broken numbers (NaN: the game crashes), not much bigger
//    than a game attire (the room it loads into), an entrance video in Bink 1 (WWE '12 doesn't play Bink 2), portraits
//    of the game's sizes; the numbers kept for mods no longer installed (Documents\wwe12\superstar_slots.txt); the
//    superstars kept in the game's pack whose mod is gone (WWE12PCMODS\wwe12pc_stars.txt: the game keeps the pack as it
//    was, a save may use them; taken out here once no save does);
//  - added arenas (src/native/wwe12_arena_pages.cpp): a base 0-22, an arena file (its STG record at 0x800) that fits
//    the room an added arena gets (12.5 MB), a 256 x 128 banner, VS screen / entrance graphics as packs, a Bink 1
//    transition; at most 35 (the banner pack's free places);
//  - attire mods (src/native/wwe12_attire_mods.cpp): a superstar the game has, an attire name of his ("000NNNAK"),
//    an attire file with that one attire; two mods on one attire (the first one wins);
//  - moves mods (wwe12_superstar_mods.cpp, superstar_pack.h Moveset): a superstar the game has (50-372), something
//    for him; two mods on one superstar (the last one wins);
//  - replacing files (mods.h): a file the disc has (else the game never reads it), an arena no bigger than the one it
//    replaces, Bink 1 videos; two mods giving the same file (the first one wins).
#pragma once

#include "../launcher/path_utf8.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dlc_stars.h"
#include "game_disc.h"
#include "imgui.h"
#include "mods.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"
#include "svrfmt/texture.h"

namespace mod_doctor {

namespace fs = std::filesystem;
using svrfmt::Bytes;

struct Problem {
  int level = 1;  // 2: it will go wrong in the game, 1: maybe, 0: good to know
  std::string mod, text;
  std::string fix_label;          // "" = nothing the Mod Maker can do
  std::function<bool()> fix;      // true when done
};

class Page {
 public:
  void Draw(bool fr, const disc::GameDisc &disc, mods::Manager &mods, const fs::path &mods_dir,
            const fs::path &user_root) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), yellow(0.94f, 0.75f, 0.24f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f),
        grey(0.65f, 0.65f, 0.7f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Le docteur des mods lit chaque mod installé et dit en clair ce qui ira mal dans le jeu, "
                                  "avec un bouton quand le Mod Maker peut le réparer."
                                : "The mod doctor reads every installed mod and says in plain words what will go wrong "
                                  "in the game, with a button when the Mod Maker can fix it.");
    if (ImGui::Button(fr ? "Vérifier les mods" : "Check the mods", ImVec2(200, 0)) || !checked_) {
      Check(fr, disc, mods_dir, user_root);
      checked_ = true;
    }
    ImGui::SameLine();
    ImGui::TextDisabled(fr ? "%d mod(s) lu(s)" : "%d mod(s) read", read_);
    if (!message_.empty())
      ImGui::TextColored(green, "%s", message_.c_str());
    ImGui::Separator();
    if (problems_.empty()) {
      ImGui::TextColored(green, "%s", fr ? "Rien à signaler : vos mods sont bons." : "Nothing to report: your mods are fine.");
      return;
    }
    ImGui::BeginChild("doctor_list", ImVec2(0, 0));
    std::string last;
    for (size_t i = 0; i < problems_.size(); ++i) {
      Problem &p = problems_[i];
      if (p.mod != last) {
        ImGui::Dummy(ImVec2(0, 4));
        ImGui::TextUnformatted(p.mod.c_str());
        last = p.mod;
      }
      ImGui::PushID(int(i));
      ImGui::Bullet();
      ImGui::SameLine();
      ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x - (p.fix ? 200 : 0) + ImGui::GetCursorPosX());
      ImGui::TextColored(p.level == 2 ? red : p.level == 1 ? yellow : grey, "%s", p.text.c_str());
      ImGui::PopTextWrapPos();
      if (p.fix) {
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 190 + ImGui::GetCursorPosX());
        ImGui::BeginDisabled(game::IsRunning());
        if (ImGui::SmallButton(p.fix_label.c_str())) {
          const bool ok = p.fix();
          message_ = ok ? (fr ? "Fait : " : "Done: ") + p.fix_label : (fr ? "Échec : " : "Failed: ") + p.fix_label;
          mods.Init(mods_dir);  // (the launcher's view, files put in place again)
          Check(fr, disc, mods_dir, user_root);
          ImGui::EndDisabled();
          ImGui::PopID();
          break;
        }
        ImGui::EndDisabled();
      }
      ImGui::PopID();
    }
    ImGui::EndChild();
  }

  // Every rule, over every installed mod.
  void Check(bool fr, const disc::GameDisc &disc, const fs::path &mods_dir, const fs::path &user_root) {
    problems_.clear();
    read_ = 0;
    user_root_ = user_root;
    extra_read_ = false;
    std::error_code ec;
    const fs::path root = mods_dir / ".svrmods";
    std::map<std::string, std::string> owner;  // a file given to the game -> the first mod (by folder) giving it
    std::set<std::string> superstar_ids;
    std::map<std::string, std::string> attire_owner;  // "NNN/entry" -> the first mod giving it
    std::map<int, std::string> moves_owner;           // a superstar -> the last moves mod for him so far
    int added_arenas = 0, shows = 0;
    std::vector<fs::path> dirs;
    for (fs::directory_iterator k(root, ec), end; !ec && k != end; k.increment(ec))
      if (k->is_directory(ec) && k->path().filename() != "." )
        for (fs::directory_iterator m(k->path(), ec), e2; !ec && m != e2; m.increment(ec))
          if (m->is_directory(ec))
            dirs.push_back(m->path());
    ec.clear();
    std::sort(dirs.begin(), dirs.end());
    for (const auto &dir : dirs) {
      const std::string text = ReadText(dir / "manifest.txt");
      const std::string id = pathutil::Utf8(dir.filename());
      const std::string label = Value(text, "name").empty() ? id : Value(text, "name") + "  (" + id + ")";
      ++read_;
      auto add = [&](int level, const std::string &t, const std::string &fix_label = "", std::function<bool()> fix = {}) {
        problems_.push_back({level, label, t, fix_label, std::move(fix)});
      };
      auto disable = [&](void) -> std::function<bool()> {
        return [dir] {
          std::ofstream(dir / "disabled").put('\n');
          return true;
        };
      };
      const char *off = fr ? "Désactiver ce mod" : "Turn this mod off";
      if (text.empty()) {
        add(2, fr ? "Pas de manifest.txt : ce n'est pas un mod (le launcher ne le voit pas)."
                  : "No manifest.txt: not a mod (the launcher doesn't see it).");
        continue;
      }
      // (a mod with no game= line is an old WWE '12 one made with our own tools: only a game that says another game is wrong)
      if (const std::string game = Value(text, "game"); game.empty())
        add(0, fr ? "Ancien format (pas de ligne game=wwe12) : il est lu comme un mod WWE '12, rien à faire."
                  : "Old format (no game=wwe12 line): read as a WWE '12 mod, nothing to do.");
      else if (game != "wwe12")
        add(2, fr ? "Mod d'un autre jeu (game=" + game + ") : WWE '12 ne le lira pas comme il faut."
                  : "A mod for another game (game=" + game + "): WWE '12 won't read it right.", off, disable());
      const bool on = !fs::exists(dir / "disabled", ec);
      if (!on) {
        add(0, fr ? "Désactivé : le jeu ne le voit pas." : "Turned off: the game doesn't see it.",
            fr ? "Le réactiver" : "Turn it on", [dir] {
              std::error_code e;
              return fs::remove(dir / "disabled", e);
            });
        continue;
      }
      const std::string type = Value(text, "type");
      if (type == "superstar") {
        const std::string sid = Value(text, "id").empty() ? id : Value(text, "id");
        if (!superstar_ids.insert(sid).second)  // the same id twice: the two mods share one slot
          add(1, (fr ? "Même identifiant (" : "The same id (") + sid +
                     (fr ? ") qu'un autre catcheur ajouté : ils se disputent le même numéro. Retirez-en un."
                         : ") as another added superstar: they fight for one number. Remove one."));
        CheckSuperstar(fr, disc, dir, text, add, off, disable());
      } else if (type == "attire" && fs::exists(dir / "attire" / "attire.pac", ec)) {
        const std::string key = Value(text, "superstar") + "/" + Value(text, "attire");
        if (auto o = attire_owner.find(key); o != attire_owner.end())
          add(1, (fr ? "Même tenue que le mod " : "The same attire as the mod ") + o->second +
                     (fr ? " : le sien est utilisé." : ": that one is used."));
        else
          attire_owner.emplace(key, label);
        CheckAttire(fr, disc, dir, text, add, off, disable());
      } else if (type == "moves") {
        const int superstar = atoi(Value(text, "superstar").c_str());
        if (superstar < 50 || superstar >= 373) {
          add(2, fr ? "Son catcheur (superstar=) n'est pas un catcheur du jeu : le jeu ne prend pas ce mod."
                    : "Its superstar (superstar=) isn't one of the game's: the game doesn't take this mod.",
              off, disable());
        } else {
          if (auto o = moves_owner.find(superstar); o != moves_owner.end())
            add(1, (fr ? "Même catcheur que le mod " : "The same superstar as the mod ") + o->second +
                       (fr ? " : celui-ci est utilisé (le dernier), l'autre est laissé de côté."
                           : ": this one is used (the last one), that one is left out."));
          moves_owner[superstar] = label;
        }
        if (Value(text, "moves").empty() && atoi(Value(text, "entrance_own").c_str()) <= 0 &&
            !fs::exists(dir / "superstar" / "theme.wem", ec) && !fs::exists(dir / "superstar" / "victory" / "EVP.bin", ec))
          add(1, fr ? "Il n'apporte rien au jeu (ni prises, ni entrée, ni scène de victoire, ni musique)."
                    : "It brings nothing to the game (no moves, entrance, victory scene or theme).");
      } else if (type == "show") {
        ++shows;
        const std::string arena = Value(text, "arena_mod"), show = Value(text, "name");
        if (show.empty() || show.size() > 31)
          add(2, fr ? "Son nom manque ou dépasse 31 lettres : le jeu ne le proposera pas."
                    : "Its name is missing or longer than 31 letters: the game won't offer it.",
              off, disable());
        std::error_code e2;
        if (const fs::path a = dir.parent_path().parent_path() / "Arenas" / fs::path(std::u8string(arena.begin(), arena.end()));
            !arena.empty() && (!fs::exists(a / "manifest.txt", e2) || fs::exists(a / "disabled", e2)))
          add(1, (fr ? "Son arène ajoutée (" : "Its added arena (") + arena +
                     (fr ? ") n'est pas installée ou est désactivée : il joue dans celle du jeu."
                         : ") isn't installed or is turned off: it plays in the game's."),
              off, disable());
      } else if (type == "arena" && Value(text, "slot") == "new") {
        ++added_arenas;
        CheckAddedArena(fr, dir, text, add, off, disable());
      }
      // Files given to the game (any type).
      const fs::path files = dir / "files";
      for (fs::recursive_directory_iterator it(files, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec))
          continue;
        std::string rel = pathutil::Utf8(fs::relative(it->path(), files, ec).generic_wstring());
        std::string key = rel;
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (auto o = owner.find(key); o != owner.end()) {
          add(1, (fr ? "Donne " : "Gives ") + rel + (fr ? ", que le mod " : ", which the mod ") + o->second +
                     (fr ? " donne déjà : le sien est utilisé." : " already gives: that one is used."));
          continue;
        }
        owner.emplace(key, label);
        Bytes orig;
        const bool on_disc = disc.Found() && disc.Read(rel, orig);
        if (disc.Found() && !on_disc && rel.rfind("movies/titantron/", 0) != 0)
          add(1, (fr ? "Le jeu n'a pas de fichier " : "The game has no file ") + rel +
                     (fr ? " : il ne le lira jamais." : ": it will never read it."));
        const uintmax_t size = it->file_size(ec);
        if (rel.size() > 4 && rel.substr(rel.size() - 4) == ".bik" && !IsBink1(it->path()))
          add(2, rel + (fr ? " n'est pas une vidéo Bink 1 : WWE '12 ne la joue pas (écran noir ou plantage). Refaites-la "
                             "avec la page VIDÉOS D'ENTRÉE."
                           : " isn't a Bink 1 video: WWE '12 doesn't play it (black screen or crash). Make it again "
                             "on the ENTRANCE VIDEOS page."),
              off, disable());
        if (on_disc && rel.rfind("pac/bg/bg", 0) == 0 && size > orig.size())
          add(2, rel + (fr ? " est plus gros que l'arène qu'il remplace : le jeu manque de place et plante au chargement "
                             "(réduisez ses textures sur la page ARÈNES)."
                           : " is bigger than the arena it replaces: the game runs out of room and crashes when it "
                             "loads (shrink its textures on the ARENAS page)."),
              off, disable());
      }
      ec.clear();
    }
    // (the game takes 35 added arenas at most - its banner pack has 35 free textures, two pages - and leaves the next
    // ones out; "[arena pages] arena mods: 35 added arenas at most, N ignored" in its log. A player saw only two pages,
    // 2026-11-10)
    if (shows > 6)
      problems_.push_back({1, fr ? "Shows de l'Univers" : "Universe shows",
                           fr ? "Plus de 6 shows : le jeu n'a de la place que pour 6, et les images des suivants ne sont pas ajoutées."
                              : "Over 6 shows: the game has room for 6, and the next ones' pictures aren't added.",
                           "", {}});
    if (added_arenas > 35)
      problems_.push_back({2, fr ? "Arènes ajoutées" : "Added arenas",
                           fr ? "Plus de 35 arènes ajoutées (" + std::to_string(added_arenas) + ") : le jeu n'en prend "
                                    "que 35 (deux pages), les " + std::to_string(added_arenas - 35) +
                                    " suivantes n'apparaîtront pas. Désactivez-en quelques-unes dans le launcher."
                              : "Over 35 added arenas (" + std::to_string(added_arenas) + "): the game takes 35 (two "
                                    "pages), the next " + std::to_string(added_arenas - 35) +
                                    " won't show. Turn some off in the launcher.",
                           "", {}});
    // (the game gives the added superstars the disc's 193 empty records, 100-372; past them, it no longer gives the
    // DLC ones, which stayed locked - not in Universe nor Create a Moveset, a freeze at the select, issue #60)
    if (superstar_ids.size() > 193)
      problems_.push_back({2, fr ? "Catcheurs ajoutés" : "Added superstars",
                           fr ? "Plus de 193 catcheurs ajoutés (" + std::to_string(superstar_ids.size()) +
                                    ") : le jeu n'a pas de place pour les derniers, ils n'apparaîtront pas. "
                                    "Désactivez-en quelques-uns dans le launcher."
                              : "Over 193 added superstars (" + std::to_string(superstar_ids.size()) +
                                    "): the game has no room for the last ones, they won't show. Turn some off in "
                                    "the launcher.",
                           "", {}});
    CheckSlots(fr, user_root, superstar_ids);
    CheckPack(fr, user_root, superstar_ids);
    std::stable_sort(problems_.begin(), problems_.end(),
                     [](const Problem &a, const Problem &b) { return a.mod < b.mod; });
  }

  const std::vector<Problem> &Problems() const { return problems_; }
  int Read() const { return read_; }  // how many mods the last Check read

 private:
  fs::path user_root_;
  std::vector<dlc_stars::Star> extra_;  // the installed packs' superstars, listed once per check
  bool extra_read_ = false;
  using Add = std::function<void(int, const std::string &, const std::string &, std::function<bool()>)>;

  static std::string ReadText(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  }
  static Bytes ReadBytes(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  }
  static std::string Value(const std::string &text, const char *key) {
    const std::string k = std::string(key) + "=";
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos)
        end = text.size();
      std::string line = text.substr(pos, end - pos);
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      if (line.rfind(k, 0) == 0)
        return line.substr(k.size());
      pos = end + 1;
    }
    return "";
  }
  // Bink 1 ("BIK" + a version letter); WWE '13 and the 2K games' are Bink 2 ("KB2").
  static bool IsBink1(const fs::path &p) {
    char sig[3] = {};
    std::ifstream(p, std::ios::binary).read(sig, 3);
    return !memcmp(sig, "BIK", 3);
  }

  // An added superstar: its base, its model, its video and portraits.
  void CheckSuperstar(bool fr, const disc::GameDisc &disc, const fs::path &dir, const std::string &text, const Add &add,
                      const char *off, std::function<bool()> disable) {
    const int base = atoi(Value(text, "base").c_str());
    char base_file[32];
    snprintf(base_file, sizeof(base_file), "pac/ch/ch%d.pac", base);  // (chNN.pac below 100: ch53)
    Bytes base_pac;
    if (Value(text, "name").empty())
      add(1, fr ? "Pas de nom : il s'appellera comme son dossier." : "No name: it will be called as its folder.", "", {});
    if (disc.Found() && (base <= 0 || (!disc.Read(base_file, base_pac) && !ExtraStarFile(dir, base, base_pac))))
      add(2, (fr ? "Sa base (" : "Its base (") + std::to_string(base) +
                 (fr ? ") n'est pas un catcheur du jeu : il ne sera pas ajouté." : ") isn't one of the game's superstars: it won't be added."),
          off, disable);
    const fs::path s = dir / "superstar";
    std::error_code ec;
    if (!fs::exists(s / "ch.pac", ec) && !fs::exists(s / "look.txt", ec)) {
      add(2, fr ? "Pas de modèle (superstar\\ch.pac) : il ne sera pas ajouté." : "No model (superstar\\ch.pac): it won't be added.",
          off, disable);
      return;
    }
    if (fs::exists(s / "ch.pac", ec)) {
      const Bytes pac = ReadBytes(s / "ch.pac");
      svrfmt::Archive a;
      std::string why;
      if (!svrfmt::ArchiveOpen(pac, a, &why) || a.root.kids.empty()) {
        add(2, (fr ? "Son modèle ne se lit pas (" : "Its model can't be read (") + why +
                   (fr ? ") : écran noir ou plantage au match." : "): black screen or crash at the match."),
            off, disable);
      } else {
        svrfmt::Archive b;
        const bool have_base = !base_pac.empty() && svrfmt::ArchiveOpen(base_pac, b, nullptr) && !b.root.kids.empty();
        for (auto &att : a.root.kids) {
          if (att.group != "EMD ")
            continue;
          if (have_base && att.stored.size() > b.root.kids[0].stored.size() * 3 / 2)
            add(1, (fr ? "Tenue " : "Attire ") + att.name +
                       (fr ? " : bien plus grosse qu'une tenue du jeu, le jeu peut manquer de place en match à 4 ou 6."
                           : ": much bigger than a game attire, the game may run out of room in 4- or 6-man matches."),
                "", {});
          if (!svrfmt::ArchiveExpand(att))
            continue;
          for (auto &k : att.kids) {
            if (k.id != 0 && k.id != 10000 && k.id != 20000)
              continue;
            svrfmt::Model m;
            if (!svrfmt::JboyRead(svrfmt::ArchiveData(k), m, nullptr)) {
              add(2, (fr ? "Tenue " : "Attire ") + att.name + (fr ? " : un modèle ne se lit pas (plantage au match)."
                                                              : ": a model can't be read (crash at the match)."),
                  off, disable);
              continue;
            }
            size_t verts = 0, nan = 0, palette = 0;
            for (const auto &mesh : m.meshes) {
              verts += mesh.verts.size();
              palette = std::max(palette, mesh.palette.size());
              for (const auto &v : mesh.verts)
                for (float f : v.pos)
                  nan += !std::isfinite(f);
            }
            if (nan)
              add(2, (fr ? "Tenue " : "Attire ") + att.name + (fr ? " : des sommets abîmés (NaN), le jeu plante."
                                                              : ": broken vertices (NaN), the game crashes."),
                  off, disable);
            if (palette > 20)
              add(2, (fr ? "Tenue " : "Attire ") + att.name + (fr ? " : plus de 20 os sur un maillage, le jeu ne peut pas l'animer."
                                                              : ": over 20 bones on a mesh, the game can't animate it."),
                  off, disable);
            if (k.id == 0 && verts > 30000)
              add(1, (fr ? "Tenue " : "Attire ") + att.name + ": " + std::to_string(verts) +
                         (fr ? " sommets (un catcheur du jeu : ~9 000), lent ou trop gros en match à plusieurs."
                             : " vertices (a game superstar: ~9,000), slow or too big in multi-man matches."),
                  "", {});
          }
        }
      }
    }
    if (fs::exists(s / "titantron.bik", ec) && !IsBink1(s / "titantron.bik"))
      add(2, fr ? "Sa vidéo d'entrée n'est pas en Bink 1 : écran noir pendant l'entrée."
                : "Its entrance video isn't Bink 1: a black screen during the entrance.",
          fr ? "Retirer la vidéo" : "Remove the video", [s] {
            std::error_code e;
            return fs::remove(s / "titantron.bik", e);
          });
    // Portraits: the game's sizes (HD 512 x 512, 512 x 512, 256 x 256; SD 512 x 256, 512 x 256, 256 x 256).
    const int want[2][3][2] = {{{512, 256}, {512, 256}, {256, 256}}, {{512, 512}, {512, 512}, {256, 256}}};
    for (int hd = 0; hd < 2; ++hd)
      for (int k = 0; k < 3; ++k) {
        const fs::path p = s / (std::string("SSF") + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds"));
        if (!fs::exists(p, ec))
          continue;
        svrfmt::DdsInfo i;
        if (!svrfmt::DdsInfoOf(ReadBytes(p), i) || i.w != want[hd][k][0] || i.h != want[hd][k][1])
          add(1, pathutil::Utf8(p.filename()) + (fr ? " : pas à la taille du jeu, le portrait de la base est pris."
                                             : ": not the game's size, the base's portrait is used."),
              fr ? "Retirer ce portrait" : "Remove this portrait", [p] {
                std::error_code e;
                return fs::remove(p, e);
              });
      }
  }

  // An attire mod: its superstar, its attire's name, its file.
  void CheckAttire(bool fr, const disc::GameDisc &disc, const fs::path &dir, const std::string &text, const Add &add,
                   const char *off, std::function<bool()> disable) {
    const int superstar = atoi(Value(text, "superstar").c_str());
    const std::string entry = Value(text, "attire");
    char nnn[8];
    snprintf(nnn, sizeof(nnn), "%06d", superstar);
    Bytes pac;
    if (disc.Found() && (superstar <= 0 || (!disc.Read("pac/ch/ch" + std::to_string(superstar) + ".pac", pac) &&
                                            !ExtraStarFile(dir, superstar, pac))))
      add(2, fr ? "Son catcheur n'est pas dans le jeu (superstar=) : la tenue ne sera pas mise."
                : "Its superstar isn't in the game (superstar=): the attire won't be put in.",
          off, disable);
    if (entry.size() != 8 || entry.compare(0, 6, nnn) != 0 || entry[6] < '0' || entry[6] > '3')
      add(2, fr ? "Le nom de sa tenue (attire=) ne va pas avec son catcheur : elle ne sera pas mise."
                : "Its attire's name (attire=) doesn't go with its superstar: it won't be put in.",
          off, disable);
    svrfmt::Archive a;
    const Bytes t = ReadBytes(dir / "attire" / "attire.pac");
    if (!svrfmt::ArchiveOpen(t, a, nullptr) || a.root.kids.empty() || a.root.kids[0].group != "EMD ")
      add(2, fr ? "Son fichier de tenue ne se lit pas : elle ne sera pas mise." : "Its attire file can't be read: it won't be put in.",
          off, disable);
    else if (!pac.empty()) {
      svrfmt::Archive b;
      if (svrfmt::ArchiveOpen(pac, b, nullptr) && !b.root.kids.empty() &&
          a.root.kids[0].stored.size() > b.root.kids[0].stored.size() * 3 / 2)
        add(1, fr ? "Tenue bien plus grosse que celles du catcheur : le jeu peut manquer de place en match à 4 ou 6."
                  : "Much bigger than the superstar's attires: the game may run out of room in 4- or 6-man matches.",
            "", {});
    }
  }

  // An added arena: its base, its file, its pictures and videos.
  void CheckAddedArena(bool fr, const fs::path &dir, const std::string &text, const Add &add, const char *off,
                       std::function<bool()> disable) {
    const std::string base_s = Value(text, "base");
    const int base = atoi(base_s.c_str());
    if (base_s.empty() || base < 0 || base > 22)
      add(2, fr ? "Sa base n'est pas une arène du jeu (0 à 22) : elle ne sera pas ajoutée."
                : "Its base isn't one of the game's arenas (0 to 22): it won't be added.",
          off, disable);
    for (const char *role : {"referee", "ring_announcer"}) {  // (its staff mods: staff_pick.h)
      const std::string who = Value(text, role);
      std::error_code e2;
      if (who.empty() || who == "-")
        continue;
      const fs::path staff = dir.parent_path().parent_path() / "Staff" / fs::path(std::u8string(who.begin(), who.end()));
      if (!fs::exists(staff / "manifest.txt", e2) || fs::exists(staff / "disabled", e2))
        add(1, (role[1] == 'e' ? (fr ? "Son arbitre (" : "Its referee (") : (fr ? "Son annonceur (" : "Its ring announcer (")) + who +
                   (fr ? ") n'est pas installé ou est désactivé : le jeu garde le sien (page ARÈNES pour en choisir un autre)."
                       : ") isn't installed or is turned off: the game keeps its own (ARENAS page to pick another)."),
            off, disable);
    }
    const fs::path a = dir / "arena";
    std::error_code ec;
    const Bytes pac = ReadBytes(a / "arena.pac");
    if (pac.size() < 0x818 || memcmp(&pac[0x800], "STG ", 4) != 0) {
      add(2, fr ? "Pas de fichier d'arène lisible (arena\\arena.pac) : elle ne sera pas ajoutée."
                : "No readable arena file (arena\\arena.pac): it won't be added.",
          off, disable);
      return;
    }
    if (pac.size() > size_t(12.5 * 1024 * 1024))
      add(2, fr ? "Plus de 12,5 Mo : le jeu manque de place et plante au chargement (refaites-la sur la page ARÈNES, "
                  "elle réduit les textures)."
                : "Over 12.5 MB: the game runs out of room and crashes when it loads (make it again on the ARENAS "
                  "page, it shrinks the textures).",
          off, disable);
    const uintmax_t banner = fs::exists(a / "banner.dds", ec) ? fs::file_size(a / "banner.dds", ec) : 0;
    if (banner != 32896)
      add(1, fr ? "Pas de bannière 256 x 128 : sa case montre une image vide." : "No 256 x 128 banner: its tile shows a blank picture.",
          "", {});
    for (const char *f : {"card_mb.pac", "card_mf.pac", "etex_hd.pac", "load_hd.pac"}) {
      if (!fs::exists(a / f, ec))
        continue;
      const Bytes b = ReadBytes(a / f);
      if (b.size() < 8 || memcmp(b.data(), "PACH", 4) != 0)
        add(1, std::string(f) + (fr ? " n'est pas un pack : celui de la base est pris." : " isn't a pack: the base's is used."),
            "", {});
    }
    if (fs::exists(a / "transition.bik", ec) && !IsBink1(a / "transition.bik"))
      add(1, fr ? "Sa vidéo de transition n'est pas en Bink 1 : celle de la base est jouée."
                : "Its transition video isn't Bink 1: the base's is played.",
          "", {});
  }

  // A superstar whose file isn't on the disc: an installed official pack's (chNN_dlcMM.pac), or an added one's (his
  // slot in Documents\wwe12\superstar_slots.txt). The game takes attires for both. `mod`: any installed mod's folder.
  bool ExtraStarFile(const fs::path &mod, int id, Bytes &out) {
    if (!extra_read_) {
      extra_ = dlc_stars::List(user_root_, {});
      extra_read_ = true;
    }
    for (const auto &s : extra_)
      if (s.id == id) {
        out = ReadBytes(s.file);
        return !out.empty();
      }
    const std::string slots = ReadText(user_root_ / "superstar_slots.txt");
    for (size_t pos = 0; !user_root_.empty() && pos < slots.size();) {
      size_t end = slots.find('\n', pos);
      if (end == std::string::npos)
        end = slots.size();
      std::string line = slots.substr(pos, end - pos);
      pos = end + 1;
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      const size_t eq = line.rfind('=');
      if (eq == std::string::npos || atoi(line.c_str() + eq + 1) != id)
        continue;
      const fs::path name(std::u8string(line.begin(), line.begin() + eq));
      out = ReadBytes(mod.parent_path().parent_path() / "Superstars" / name / "superstar" / "ch.pac");
      if (!out.empty())
        return true;
    }
    return false;
  }

  // Documents\wwe12\superstar_slots.txt: numbers kept for mods no longer installed; one number given twice.
  void CheckSlots(bool fr, const fs::path &user_root, const std::set<std::string> &installed) {
    const fs::path f = user_root / "superstar_slots.txt";
    const std::string text = ReadText(f);
    if (text.empty())
      return;
    std::vector<std::pair<std::string, int>> lines;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos)
        end = text.size();
      std::string l = text.substr(pos, end - pos);
      if (!l.empty() && l.back() == '\r')
        l.pop_back();
      if (const size_t eq = l.find('='); eq != std::string::npos)
        lines.push_back({l.substr(0, eq), atoi(l.c_str() + eq + 1)});
      pos = end + 1;
    }
    std::vector<std::string> stale;
    std::map<int, int> used;
    for (const auto &[k, n] : lines) {
      ++used[n];
      if (!installed.count(k))
        stale.push_back(k);
    }
    if (stale.empty())
      return;
    std::string list;
    for (const auto &s : stale)
      list += (list.empty() ? "" : ", ") + s;
    bool twice = false;
    for (const auto &[n, c] : used)
      twice |= c > 1;
    problems_.push_back(
        {twice ? 1 : 0, fr ? "Numéros des catcheurs ajoutés" : "Added superstars' numbers",
         (fr ? "Numéros gardés pour des mods qui ne sont plus installés (" : "Numbers kept for mods no longer installed (") +
             list +
             (fr ? ")" + std::string(twice ? " ; certains servent aussi à un autre mod : s'ils reviennent, ils changeront de place." : ".")
                 : ")" + std::string(twice ? "; some are another mod's too: if they come back, they'll move." : ".")),
         fr ? "Les oublier" : "Forget them", [f, lines, installed] {
           std::string out;
           for (const auto &[k, n] : lines)
             if (installed.count(k))
               out += k + "=" + std::to_string(n) + "\n";
           std::ofstream(f, std::ios::binary).write(out.data(), std::streamsize(out.size()));
           return true;
         }});
  }

  // The game's pack of added superstars (Documents\wwe12\...\00000002\WWE12PCMODS): a superstar it holds whose mod
  // is gone keeps the pack as it was (a save made with him needs him: the game refuses a save whose superstar's pack
  // is missing). Taken out of its list here, the next start makes the pack without him.
  void CheckPack(bool fr, const fs::path &user_root, const std::set<std::string> &installed) {
    const fs::path f = user_root / "0000000000000000" / "54510890" / "00000002" / "WWE12PCMODS" / "wwe12pc_stars.txt";
    const std::string text = ReadText(f);
    std::vector<std::pair<std::string, std::string>> lines;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos)
        end = text.size();
      std::string l = text.substr(pos, end - pos);
      if (!l.empty() && l.back() == '\r')
        l.pop_back();
      if (const size_t eq = l.rfind('='); eq != std::string::npos && eq > 0)
        lines.push_back({l.substr(0, eq), l.substr(eq + 1)});
      pos = end + 1;
    }
    std::string list;
    for (const auto &[k, n] : lines)
      if (!installed.count(k))
        list += (list.empty() ? "" : ", ") + k + " (" + n + ")";
    if (list.empty())
      return;
    problems_.push_back(
        {1, fr ? "Catcheurs gardés dans le pack" : "Superstars kept in the pack",
         (fr ? "Leur mod n'est plus installé (" + list +
                   ") : le jeu garde son pack tel quel pour ne pas casser une sauvegarde qui les utilise, et les mods "
                   "ajoutés depuis n'y entrent pas. Remettez le mod ; ou, si aucune sauvegarde ne les utilise plus "
                   "(retirés de l'Univers, des matchs et des rivalités), retirez-les du pack (une copie de la "
                   "sauvegarde est faite au prochain lancement)."
             : "Their mod isn't installed any more (" + list +
                   "): the game keeps its pack as it was so a save using them still loads, and mods added since don't "
                   "get in. Put the mod back; or, once no save uses them (out of Universe, matches and rivalries), take "
                   "them out of the pack (the save is copied at the next start)."),
         fr ? "Retirer du pack" : "Take out of the pack", [f, lines, installed] {
           std::string out;
           for (const auto &[k, n] : lines)
             if (installed.count(k))
               out += k + "=" + n + "\n";
           std::ofstream(f, std::ios::binary).write(out.data(), std::streamsize(out.size()));
           return true;
         }});
  }

  std::vector<Problem> problems_;
  int read_ = 0;
  bool checked_ = false;
  std::string message_;
};

}  // namespace mod_doctor
