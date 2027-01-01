// Mod Maker, "New superstar" page: a superstar added to the game, next to the others (docs/mod_maker.md, "Ajouter
// des catcheurs"). The mod (.svrmod, type=superstar) holds only its name, its base superstar (whose record, moves
// and portraits it starts from) and, if it has its own look, superstar/ch.pac; the game makes a DLC pack of the
// superstar mods at startup (src/native/wwe12_superstar_mods.cpp, modmaker/superstar_pack.h). Its look: the base's,
// another superstar file (a chNNN.pac), or an attire of SvR 2011 or WWE '13 ported over the base's first attire
// (port_svr.h, port13_star.h).
// Its entrance video (titantron and minitron, superstar/titantron.bik) can be its own, made from the base's: the
// game plays it during its entrance in place of the base's.
// The base is optional: without one, an average superstar of the disc gives the moves, ratings, entrance and
// portraits (kDefaultBases), and the look must then be the mod's own.
#pragma once

#include "../launcher/path_utf8.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "arena_edit.h"
#include "arena_page.h"
#include "arena_view.h"
#include "game_disc.h"
#include "game_discs.h"
#include "dlc_stars.h"
#include "game_process.h"
#include "imgui.h"
#include "mod_version.h"
#include "entrance13.h"
#include "entrance_add.h"
#include "entrance_preview.h"
#include "svr_scenes.h"
#include "screens_ui.h"
#include "theme_convert.h"
#include "twok19.h"
#include "theme_source.h"
#include "ratings_import.h"
#include "moveset_port.h"
#include "newmoves13.h"
#include "media.h"
#include "mods.h"
#include "port13_star.h"
#include "attire_mod.h"
#include "fbx_star.h"
#include "model_fit.h"
#include "model_portrait.h"
#include "ps2_media.h"
#include "ps2_star.h"
#include "port_svr.h"
#include "hair_donor.h"
#include "faces2k.h"
#include "strings2k.h"
#include "star_port.h"

namespace new_star_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

// The superstar a new one starts from when no base is chosen: average ratings, an ordinary entrance (the first of
// these the disc has).
constexpr int kDefaultBases[] = {261 /* Ted DiBiase */, 327 /* Justin Gabriel */, 175 /* John Morrison */};

class Page {
 public:
  bool want_reset_ = false;  // asked for a clean page (another superstar): the Mod Maker makes it again
  void Draw(bool fr, ID3D11Device *device, const disc::GameDisc &disc, mods::Manager &mods) {
    disc_ = &disc;
    disc12_ = &disc;
    device_ = device;
    watch_.Draw(fr);  // (its entrance's full preview, a window, while open)
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f), yellow(0.94f, 0.75f, 0.24f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Ajoutez un catcheur au jeu, à côté des autres (il apparaît dans la case DLC de "
                                  "l'écran de choix). Il peut partir d'un catcheur de base (ses prises, ses stats, ses "
                                  "portraits), sinon d'un catcheur moyen ; son apparence peut être celle de la base, un "
                                  "autre fichier de catcheur, ou une tenue portée de SvR (2007 à 2011), de WWE '13 ou d'un 2K."
                                : "Add a superstar to the game, next to the others (shown in the select screen's DLC "
                                  "tile). It can start from a base superstar (moves, ratings and portraits), else from an "
                                  "average one; its look can be the base's, another superstar file, or an attire ported "
                                  "from SvR (2007 to 2011), WWE '13 or a 2K game.");
    movie_.Poll();
    PollPs2Entrance(false);
    if (movie_.Finished())
      Finished(fr, mods);
    if (!disc.Found()) {
      ImGui::TextColored(red, "%s", fr ? "Fichiers du jeu introuvables." : "Game files not found.");
      return;
    }
    if (!listed_) {
      List(disc);
      if (default_ >= 0) {
        base_ = default_;
        // (its look from another game when My game discs has one: WWE '13 and 2K first, else SvR 2011)
        look_ = discs_ && !discs_->PathOf(0x545108B4).empty()   ? 3
                : discs_ && (!discs_->PathOf(0x5451085D).empty() || !discs_->PathOf(0x54510844).empty() ||
                             !discs_->PathOf(0x54510826).empty() || !discs_->PathOf(0x54510838).empty() ||
                             !discs_->PathOf(0x5451080B).empty() ||
                             !discs_->PathOf(0x545107E0).empty())
                    ? 2
                    : 1;
        // (the newest SvR game there)
        if (discs_ && discs_->PathOf(0x5451085D).empty())
          for (uint32_t t : {0x54510844u, 0x54510826u, 0x54510838u, 0x5451080Bu, 0x545107E0u})
            if (!discs_->PathOf(t).empty()) {
              svr_game_ = t;
              break;
            }
        OpenBase(fr, disc);
      }
    }

    // A project: the work so far, saved and opened again later (Kaiko's .svrproj, here a .wwe12proj of key=value lines).
    if (ImGui::SmallButton(fr ? "Enregistrer le projet..." : "Save the project..."))
      SaveProject(fr);
    ImGui::SameLine();
    if (ImGui::SmallButton(fr ? "Ouvrir un projet..." : "Open a project..."))
      OpenProject(fr, disc);
    if (!project_note_.empty()) {
      ImGui::SameLine();
      ImGui::TextDisabled("%s", project_note_.c_str());
    }
    if (!project_warning_.empty()) {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.75f, 0.35f, 1.0f));
      ImGui::TextWrapped("%s", project_warning_.c_str());
      ImGui::PopStyleColor();
    }
    // The assistant: where its look comes from, its base, its name, its entrance video, a look at it, the mod.
    const char *steps_fr[] = {"1. Apparence", "2. Catcheur de base", "3. Nom et attributs", "4. Vidéo d'entrée",
                              "5. Aperçu", "6. Terminer"};
    const char *steps_en[] = {"1. Look", "2. Base superstar", "3. Name and attributes", "4. Entrance video",
                              "5. Look at it", "6. Finish"};
    const bool look_ready = !model_.empty() && (look_ == 0 ? chosen_ : model_ != base_file_);
    const int reach = base_ < 0 ? 0 : look_ready ? 5 : 1;
    step_ = std::min(step_, reach);
    const float h = std::max(320.0f, ImGui::GetContentRegionAvail().y - 72);
    ImGui::BeginChild("ns_steps", ImVec2(190, h), ImGuiChildFlags_Borders);
    for (int i = 0; i < 6; ++i) {
      ImGui::BeginDisabled(i > reach);
      if (ImGui::Selectable(fr ? steps_fr[i] : steps_en[i], step_ == i, 0, ImVec2(0, 26)))
        step_ = i;
      ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("ns_body", ImVec2(0, h), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0);
    switch (step_) {
    case 0: StepLook(fr); break;
    case 1: StepBase(fr, disc); break;
    case 2:
      ImGui::SetNextItemWidth(320);
      ImGui::InputTextWithHint(fr ? "Nom" : "Name", fr ? "(comme en jeu)" : "(as in the game)", name_, sizeof(name_));
      ImGui::SetNextItemWidth(320);
      ImGui::InputTextWithHint(fr ? "Auteur" : "Author", fr ? "(facultatif)" : "(optional)", author_, sizeof(author_));
      mod_version::Input("Version##new_version", version_, sizeof(version_));
      StepAttributes(fr);
      break;
    case 3: StepVideo(fr); break;
    case 4: {
      ImGui::BeginChild("ns_view", ImVec2(0, 0), ImGuiChildFlags_Borders);
      Draw3D(fr);
      ImGui::EndChild();
      break;
    }
    default: StepFinish(fr, mods); break;
    }
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
    ImGui::BeginDisabled(step_ == 0);
    if (ImGui::Button(fr ? "Retour" : "Back", ImVec2(110, 0)))
      --step_;
    ImGui::EndDisabled();
    ImGui::SameLine();
    char prog[32];
    snprintf(prog, sizeof(prog), fr ? "Étape %d sur 6" : "Step %d of 6", step_ + 1);
    ImGui::ProgressBar((step_ + 1) / 6.0f, ImVec2(ImGui::GetContentRegionAvail().x - 120, 0), prog);
    ImGui::SameLine();
    ImGui::BeginDisabled(step_ >= 5 || step_ + 1 > reach);
    if (ImGui::Button(fr ? "Suivant" : "Next", ImVec2(110, 0)))
      ++step_;
    ImGui::EndDisabled();
    // What keeps it from being done.
    if (!look_ready)
      ImGui::TextColored(red, "%s", fr ? "Choisissez son apparence (étape 1)." : "Choose its look (step 1).");
    else if (!name_[0])
      ImGui::TextColored(red, "%s", fr ? "Donnez-lui un nom (étape 3)." : "Give it a name (step 3).");
    else if (own_movie_ && !movie_.Ready())
      ImGui::TextColored(yellow, "%s", fr ? "Sa vidéo d'entrée n'est pas prête (étape 4)." : "Its entrance video isn't ready (step 4).");
    else
      ImGui::TextColored(green, "%s", fr ? "Tout est prêt." : "All set.");
  }

  static constexpr const char *kEvtmovMini = "evtmov MVSB/M";  // (a 2K14 / WWE '13 minitron's name in twok_minis_)
  // A 2K game's movie (movies\titantron\<file>) made into its own titantron, and its minitron
  // (pac\mov\ss_mini\<mini>, a pac holding one Bink 2 movie, 256 x 128 in 2K17) its minitron, else the
  // titantron again (converted with the player's tool, bink2.h).
  void UseTwoKMovie(const std::string &file, const std::string &mini) {
    Bytes b;
    const fs::path tmp = media::TempDir() / fs::path(file).filename();
    const disc::GameDisc &from = twok_movie_game_ == game_title_ ? game_disc_ : twok_disc_;
    if (!from.Read("movies/titantron/" + file, b))
      return;
    std::ofstream(tmp, std::ios::binary).write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
    fs::path mini_tmp = media::TempDir() / (L"mini_" + fs::path(mini).stem().wstring() + L".bk2");
    if (mini.rfind(kEvtmovMini, 0) == 0) {  // (2K14 / WWE '13: evtmov.pac's MVSB/M<number>, a Bink 2 movie as it is)
      const auto v = entrance_screens::Versions(from, twok_movie_game_, true, atoi(mini.c_str() + strlen(kEvtmovMini)), true);
      if (v.empty())
        mini_tmp.clear();
      else
        std::ofstream(mini_tmp, std::ios::binary).write(reinterpret_cast<const char *>(v[0].movie.data()),
                                                        std::streamsize(v[0].movie.size()));
    } else if (mini.empty() || !from.Read("pac/mov/ss_mini/" + mini, b) || !bink2::PacMovie(b, mini_tmp)) {
      mini_tmp.clear();
    }
    twok_movie_file_ = file;
    twok_mini_file_ = mini_tmp.empty() ? std::string() : mini;
    twok_movie_ = own_movie_ = true;
    svr_movie_ = ps2_movie_ = false;
    movie_.UseOwnBink2(tmp, mini_tmp);
  }

  static const char *GameName(uint32_t title) { return star_port::GameName(title); }

  // Step 1: its look.
  void StepLook(bool fr) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "D'où vient son apparence : un catcheur de vos autres jeux (MES DISQUES), un fichier "
                                  "de catcheur, ou la base elle-même."
                                : "Where its look comes from: a superstar of your other games (MY GAME DISCS), a "
                                  "superstar file, or the base itself.");
    int look = look_;
    ImGui::BeginDisabled(!chosen_);  // (without a base, the base's look would be the average superstar's)
    ImGui::RadioButton(fr ? "La base" : "The base", &look, 0);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton(fr ? "Un fichier (.pac)" : "A file (.pac)", &look, 1);
    ImGui::SameLine();
    ImGui::RadioButton("SvR", &look, 2);
    ImGui::SameLine();
    ImGui::RadioButton(fr ? "WWE '13 ou 2K" : "WWE '13 or 2K", &look, 3);
    ImGui::SameLine();
    ImGui::RadioButton(fr ? "Un modèle 3D (.fbx)" : "A 3D model (.fbx)", &look, 4);
    ImGui::SameLine();
    ImGui::RadioButton("PS2", &look, 5);
    ImGui::SameLine();
    ImGui::RadioButton("2K19 (PC)", &look, 6);
    if (look != look_) {
      if ((look >= 2) != (look_ >= 2) || look >= 2) {  // (another game: its file chosen again)
        svr_file_.clear();
        svr_path_.clear();
        svr_attires_.clear();
        ported_.clear();
      }
      if (look_ == 5) {  // (what its disc gave: gone with it)
        ps2_media_of_.clear();
        SetPs2Media({});
      }
      look_ = look;
      note_.clear();
      DropDrawnPortrait();
      if (look_ == 0)
        SetModel(base_file_);
      else
        SetModel(look_ == 1 ? other_ : ported_);
      if (look_ == 5 && ps2_pick_ >= 0)
        PortPs2(fr);
      if (look_ == 6) {  // (no music, video nor entrance of an earlier choice)
        SetPs2Media({});
        if (k19_pick_ >= 0)
          PortTwok19(fr);
      }
    }
    if (look_ == 1) {
      if (ImGui::Button(fr ? "Choisir le fichier (chNNN.pac)..." : "Choose the file (chNNN.pac)...")) {
        const fs::path p = arena_page::PickOpen(fr, true);
        if (!p.empty())
          LoadOther(fr, p);
      }
      ImGui::SameLine();
      ImGui::TextDisabled("%s", other_path_.empty() ? "" : media::Utf8(other_path_.wstring()).c_str());
    } else if (look_ == 4) {
      // A model of any game or tool (Blender, Mixamo, VRChat...): its skeleton recognised by its bones' names, posed
      // and sized on the base's, its pictures in one colour picture (fbx_star.h).
      ImGui::TextDisabled("%s", fr ? "Un personnage avec son squelette (Mixamo, Unity / VRChat, Blender, 3ds Max Biped, "
                                     "Unreal...) ; ses textures à côté du fichier ou dans un dossier textures."
                                   : "A character with its skeleton (Mixamo, Unity / VRChat, Blender, 3ds Max Biped, "
                                     "Unreal...); its textures beside the file or in a textures folder.");
      if (ImGui::Button(fr ? "Choisir le modèle (.fbx)..." : "Choose the model (.fbx)...")) {
        const fs::path p = arena_page::PickOpen(fr, false, fr ? L"Modèles 3D (*.fbx)" : L"3D models (*.fbx)", L"*.fbx");
        if (!p.empty()) {
          fbx_path_ = p;
          PortFbx(fr);
          if (!name_[0])  // (its file's name, to start with)
            snprintf(name_, sizeof(name_), "%s", media::Utf8(p.stem().wstring()).c_str());
        }
      }
      ImGui::SameLine();
      ImGui::TextDisabled("%s", fbx_path_.empty() ? "" : media::Utf8(fbx_path_.wstring()).c_str());
      ImGui::SetNextItemWidth(200);
      ImGui::SliderInt(fr ? "Sommets au plus" : "Vertices at most", &fbx_budget_, 4000, 30000, "%d",
                       ImGuiSliderFlags_AlwaysClamp);
      if (ImGui::IsItemDeactivatedAfterEdit() && !fbx_path_.empty())
        PortFbx(fr);
      ImGui::SameLine();
      ImGui::TextDisabled("%s", fr ? "(le plus possible est gardé tout seul)" : "(as many as the game takes are kept)");
      for (const auto &l : fbx_lines_)
        ImGui::BulletText("%s", l.c_str());
    } else if (look_ == 5) {
      // A superstar of a PS2 disc (ps2_star.h, after Kaiko's ps2_char.py): read from the player's disc in place, made
      // as an FBX's model is (posed and sized on the base's); for the player's own use, never shared (private=1).
      ImGui::TextDisabled("%s", fr ? "Un catcheur de vos disques PS2 (MES DISQUES). Pour votre usage seulement : ce mod "
                                     "n'est jamais partagé."
                                   : "A superstar of your PS2 discs (MY GAME DISCS). For your own use only: this mod is "
                                     "never shared.");
      int shown = 0;
      for (uint32_t ti = 0x50320001; ti <= 0x5032000A; ++ti) {
        if (!discs_ || discs_->PathOf(ti).empty())
          continue;
        if (shown++ % 5)
          ImGui::SameLine();
        if (ImGui::RadioButton(GameName(ti), ps2_game_ == ti) && ps2_game_ != ti)
          OpenPs2(ti, false);
      }
      if (!shown)
        ImGui::TextColored(red, "%s", fr ? "Aucun disque PS2 : ajoutez vos ISO dans MES DISQUES."
                                         : "No PS2 disc: add your ISOs in MY GAME DISCS.");
      if (ps2_load_ && !ps2_load_->done) {
        const size_t total = std::max<size_t>(1, ps2_load_->total);
        ImGui::ProgressBar(float(ps2_load_->at) / float(total), ImVec2(320, 0),
                           fr ? "Lecture du disque..." : "Reading the disc...");
      } else if (ps2_load_ && !ps2_load_->why.empty()) {
        ImGui::TextColored(red, "%s", ps2_load_->why.c_str());
      } else if (ps2_load_) {
        const auto &roster = ps2_load_->roster;
        ImGui::SetNextItemWidth(320);
        if (ImGui::BeginCombo(fr ? "Catcheur" : "Superstar",
                              ps2_pick_ >= 0 && ps2_pick_ < int(roster.size()) ? roster[size_t(ps2_pick_)].name.c_str()
                                                                               : (fr ? "(choisir)" : "(choose)"))) {
          for (int i = 0; i < int(roster.size()); ++i)
            if (ImGui::Selectable(roster[size_t(i)].name.c_str(), i == ps2_pick_) && i != ps2_pick_) {
              ps2_pick_ = i;
              ps2_attire_ = 0;
              Ps2Base(fr, roster[size_t(i)].name);
              if (!name_[0])
                snprintf(name_, sizeof(name_), "%s", roster[size_t(i)].name.c_str());
            }
          ImGui::EndCombo();
        }
        if (ps2_pick_ >= 0 && ps2_pick_ < int(roster.size())) {
          const int n = int(roster[size_t(ps2_pick_)].models.size());
          ImGui::SameLine();
          ImGui::SetNextItemWidth(120);
          char cur[32];
          snprintf(cur, sizeof(cur), fr ? "Tenue %d" : "Attire %d", ps2_attire_ + 1);
          if (ImGui::BeginCombo(fr ? "##ps2tenue" : "##ps2attire", cur)) {
            for (int a = 0; a < n; ++a) {
              char l[32];
              snprintf(l, sizeof(l), fr ? "Tenue %d" : "Attire %d", a + 1);
              if (ImGui::Selectable(l, a == ps2_attire_) && a != ps2_attire_) {
                ps2_attire_ = a;
                PortPs2(fr);
              }
            }
            ImGui::EndCombo();
          }
          ImGui::SetNextItemWidth(200);
          ImGui::SliderInt(fr ? "Sommets au plus" : "Vertices at most", &fbx_budget_, 4000, 30000, "%d",
                           ImGuiSliderFlags_AlwaysClamp);
          if (ImGui::IsItemDeactivatedAfterEdit())
            PortPs2(fr);
          for (const auto &l : fbx_lines_)
            ImGui::BulletText("%s", l.c_str());
        }
      }
    } else if (look_ == 6) {
      // A superstar of WWE 2K19, the player's own PC copy (twok19.h), read in place; for their own use (private=1).
      ImGui::TextDisabled("%s", fr ? "Un catcheur de votre WWE 2K19 (PC, MES DISQUES) : son apparence et son portrait. "
                                     "Musique, entrée et prises : celles de la base. Pour votre usage seulement : ce mod "
                                     "n'est jamais partagé."
                                   : "A superstar of your WWE 2K19 (PC, MY GAME DISCS): its look and portrait. Music, "
                                     "entrance and moves: the base's. For your own use only: this mod is never shared.");
      const fs::path game = discs_ ? discs_->PathOf(twok19::kTitle) : fs::path();
      if (game.empty()) {
        ImGui::TextColored(red, "%s", fr ? "WWE 2K19 n'est pas réglé : ajoutez le dossier du jeu dans MES DISQUES."
                                         : "WWE 2K19 isn't set: add the game's folder in MY GAME DISCS.");
      } else {
        ReadTwok19(game);
        if (k19_roster_.empty())
          ImGui::TextColored(red, "%s", fr ? "Aucun catcheur trouvé dans ce dossier." : "No superstar found in this folder.");
      }
      if (!game.empty() && !k19_roster_.empty()) {
        const auto &roster = k19_roster_;
        const bool have = k19_pick_ >= 0 && k19_pick_ < int(roster.size());
        ImGui::SetNextItemWidth(320);
        if (ImGui::BeginCombo(fr ? "Catcheur" : "Superstar",
                              have ? roster[size_t(k19_pick_)].name.c_str() : (fr ? "(choisir)" : "(choose)"),
                              ImGuiComboFlags_HeightLarge)) {
          ImGui::SetNextItemWidth(-1);
          if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
          ImGui::InputTextWithHint("##k19_filter", fr ? "Rechercher" : "Search", k19_filter_, sizeof(k19_filter_));
          for (int i = 0; i < int(roster.size()); ++i) {
            std::string a = roster[size_t(i)].name, b = k19_filter_;
            for (auto *x : {&a, &b})
              std::transform(x->begin(), x->end(), x->begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (!b.empty() && a.find(b) == std::string::npos)
              continue;
            ImGui::PushID(i);
            if (ImGui::Selectable(roster[size_t(i)].name.c_str(), i == k19_pick_) && i != k19_pick_) {
              k19_pick_ = i;
              k19_attire_ = 0;
              const std::string plain = twok19::PlainName(roster[size_t(i)].name);
              Twok19Base(fr, plain);
              if (!name_[0] || k19_named_ == name_) {  // (the name of the one chosen before, unless the player's own)
                snprintf(name_, sizeof(name_), "%s", plain.c_str());
                k19_named_ = name_;
              }
            }
            ImGui::PopID();
          }
          ImGui::EndCombo();
        }
        if (k19_pick_ >= 0 && k19_pick_ < int(roster.size())) {
          const auto &attires = roster[size_t(k19_pick_)].attires;
          const auto label = [&](int a) {
            const auto &t = attires[size_t(a)];
            return std::string(fr ? "Tenue " : "Attire ") + std::to_string(t.index + 1) +
                   (t.entrance ? (fr ? " (entrée)" : " (entrance)") : "");
          };
          k19_attire_ = std::clamp(k19_attire_, 0, int(attires.size()) - 1);
          ImGui::SameLine();
          ImGui::SetNextItemWidth(170);
          if (ImGui::BeginCombo("##k19_attire", label(k19_attire_).c_str())) {
            for (int a = 0; a < int(attires.size()); ++a)
              if (ImGui::Selectable(label(a).c_str(), a == k19_attire_) && a != k19_attire_) {
                k19_attire_ = a;
                PortTwok19(fr);
              }
            ImGui::EndCombo();
          }
          ImGui::SetNextItemWidth(200);
          ImGui::SliderInt(fr ? "Sommets au plus" : "Vertices at most", &k19_budget_, 8000, 30000, "%d",
                           ImGuiSliderFlags_AlwaysClamp);
          if (ImGui::IsItemDeactivatedAfterEdit())
            PortTwok19(fr);
          for (const auto &l : fbx_lines_)
            ImGui::BulletText("%s", l.c_str());
        }
      }
    } else if (look_ == 2 || look_ == 3) {
      const bool w13 = look_ == 3;
      // SvR 2011 and SvR 2010 (the same superstar files: port_svr.h takes 2010's as they are, seen 2026-10-31 with
      // Jericho ch104, Cena ch139...; its names, portraits SSFA-SSFC and movies are where 2011 has them), SvR 2009 and
      // SvR 2008 (their pictures sorted as 2011's first, port_svr::OldSvrPictures; 2008's files chNN.pac, its names in
      // misc.pac, its portraits in menu\menuHD.pac), SvR 2007 (as 2008, its part pictures baked into one sheet first,
      // port_svr::Svr07Sheets; portraits MENU/SF2A-SF2B): which one.
      if (!w13) {
        static constexpr std::pair<uint32_t, const char *> kSvr[] = {
            {0x5451085D, "SvR 2011"}, {0x54510844, "SvR 2010"}, {0x54510826, "SvR 2009"},
            {0x54510838, "Legends of WM"}, {0x5451080B, "SvR 2008"}, {0x545107E0, "SvR 2007"}};
        for (int i = 0; i < int(std::size(kSvr)); ++i) {
          const bool have = discs_ && !discs_->PathOf(kSvr[i].first).empty();
          if (i)
            ImGui::SameLine();
          ImGui::BeginDisabled(!have && i);
          if (ImGui::RadioButton(kSvr[i].second, svr_game_ == kSvr[i].first) && svr_game_ != kSvr[i].first) {
            svr_game_ = kSvr[i].first;
            svr_file_.clear();
            svr_path_.clear();
            svr_attires_.clear();
            ported_.clear();
            SetModel(ported_);
          }
          ImGui::EndDisabled();
        }
      }
      // WWE '13 and the 2K games (2K14 to 2K17: the same superstar files, port13_star.h): which one.
      if (w13) {
        static constexpr std::pair<uint32_t, const char *> kGames[] = {{0x545108B4, "WWE '13"}, {0x545408B2, "WWE 2K14"},
                                                                       {0x545408B6, "WWE 2K15"}, {0x315A07D2, "WWE 2K16"},
                                                                       {0x545408BA, "WWE 2K17"}};
        for (int i = 0; i < 5; ++i) {
          const bool have = discs_ && !discs_->PathOf(kGames[i].first).empty();
          if (i)
            ImGui::SameLine();
          ImGui::BeginDisabled(!have && i);
          if (ImGui::RadioButton(kGames[i].second, star_game_ == kGames[i].first) && star_game_ != kGames[i].first) {
            star_game_ = kGames[i].first;
            svr_file_.clear();
            svr_path_.clear();
            svr_attires_.clear();
            ported_.clear();
            SetModel(ported_);
          }
          ImGui::EndDisabled();
        }
      }
      // From My game discs: the game's superstars by name.
      const uint32_t title = w13 ? star_game_ : svr_game_;
      if (discs_ && game_title_ != title)
        ListDisc(title);
      if (!disc_list_.empty()) {
        std::string current = fr ? "Choisir..." : "Choose...";
        for (const auto &[n, nm] : disc_list_)
          if (n == disc_pick_)
            current = nm;
        ImGui::SetNextItemWidth(320);
        if (ImGui::BeginCombo(w13 ? (fr ? "Catcheur##other" : "Superstar##other")
                                  : (fr ? "Catcheur de SvR" : "SvR superstar"),
                              current.c_str(), ImGuiComboFlags_HeightLarge)) {
          for (const auto &[n, nm] : disc_list_) {
            char label[96];
            const bool unnamed = (nm.size() == 5 || nm.size() == 4) && nm.compare(0, 2, "ch") == 0 && isdigit(nm[2]);
            if (unnamed)
              snprintf(label, sizeof(label), "%s", nm.c_str());
            else
              snprintf(label, sizeof(label), game_title_ == 0x5451080B || game_title_ == 0x545107E0 ? "%s  (ch%02d)" : "%s  (ch%03d)", nm.c_str(), n);
            if (ImGui::Selectable(label, n == disc_pick_)) {
              LoadFromDisc(fr, n);
              const bool guessed = nm.size() > 2 && nm.compare(nm.size() - 2, 2, " ?") == 0;
              if (!SameNameBase(fr, guessed ? nm.substr(0, nm.size() - 2) : nm) && !svr_attires_.empty())
                PortSvr(fr);  // (else ported over that base already)
              if (!name_[0] && !unnamed)  // (its name, to start with)
                snprintf(name_, sizeof(name_), "%s", (guessed ? nm.substr(0, nm.size() - 2) : nm).c_str());
            }
          }
          ImGui::EndCombo();
        }
        ImGui::TextDisabled("%s", fr ? "(depuis MES DISQUES ; ou un fichier :)" : "(from MY GAME DISCS; or one file:)");
        ImGui::SameLine();
      }
      // (the game ticked: a 2K14 file is ported as 2K14's, the button said WWE '13 - issue #102, 2026-12-15)
      const char *game = star_game_ == 0x545408B2   ? "WWE 2K14"
                         : star_game_ == 0x545408B6 ? "WWE 2K15"
                         : star_game_ == 0x315A07D2 ? "WWE 2K16"
                         : star_game_ == 0x545408BA ? "WWE 2K17"
                                                    : "WWE '13";
      char file_label[80];
      if (w13)
        snprintf(file_label, sizeof(file_label), fr ? "Fichier de %s (chNNN.pac)..." : "%s file (chNNN.pac)...", game);
      else
        snprintf(file_label, sizeof(file_label), "%s", fr ? "Fichier de SvR (chNNN.pac)..." : "SvR file (chNNN.pac)...");
      if (ImGui::Button(file_label)) {
        const fs::path p = arena_page::PickOpen(fr, true);
        if (!p.empty())
          LoadSvr(fr, p);
      }
      ImGui::SameLine();
      ImGui::TextDisabled("%s", !svr_path_.empty() ? media::Utf8(svr_path_.wstring()).c_str()
                                : w13             ? (fr ? (std::string("(vos fichiers de ") + game + ")").c_str()
                                                        : (std::string("(your ") + game + " files)").c_str())
                                                  : (fr ? "(vos fichiers de SvR 2010 / 2011)" : "(your SvR 2010 / 2011 files)"));
      if (!svr_attires_.empty()) {
        char label[64];
        snprintf(label, sizeof(label), fr ? "Tenue %d  (%s)" : "Attire %d  (%s)", svr_attire_ + 1,
                 svr_attires_[svr_attire_].c_str());
        ImGui::SetNextItemWidth(260);
        if (ImGui::BeginCombo(fr ? "Tenue à porter" : "Attire to port", label)) {
          for (int i = 0; i < int(svr_attires_.size()); ++i) {
            snprintf(label, sizeof(label), fr ? "Tenue %d  (%s)" : "Attire %d  (%s)", i + 1, svr_attires_[i].c_str());
            if (ImGui::Selectable(label, i == svr_attire_) && i != svr_attire_) {
              svr_attire_ = i;
              PortSvr(fr);
            }
          }
          ImGui::EndCombo();
        }
        if (w13 && ImGui::Checkbox(fr ? "Avec sa tenue d'entrée (veste, chapeau...), s'il en a une"
                                      : "With its entrance outfit (jacket, hat...), if it has one",
                                   &entrance_outfit_))
          PortSvr(fr);
        // (names that don't tell an attire from an entrance outfit: 2K16's "0003", 2K17's "2K17")
        if (w13 && entrance_outfit_ && svr_attires_.size() > 1 && svr_attires_[0].size() != 8) {
          if (entrance_pick_ >= int(svr_attires_.size()) || entrance_pick_ == svr_attire_)
            entrance_pick_ = -1;
          std::string none = fr ? "Aucune" : "None", cur = none;
          if (entrance_pick_ >= 0)
            cur = (fr ? "Tenue " : "Attire ") + std::to_string(entrance_pick_ + 1);
          ImGui::SetNextItemWidth(260);
          if (ImGui::BeginCombo(fr ? "Sa tenue d'entrée (de son fichier)" : "Its entrance outfit (from its file)",
                                cur.c_str())) {
            if (ImGui::Selectable(none.c_str(), entrance_pick_ < 0) && entrance_pick_ >= 0) {
              entrance_pick_ = -1;
              PortSvr(fr);
            }
            for (int i = 0; i < int(svr_attires_.size()); ++i) {
              if (i == svr_attire_)
                continue;
              const std::string l = (fr ? "Tenue " : "Attire ") + std::to_string(i + 1);
              if (ImGui::Selectable(l.c_str(), i == entrance_pick_) && i != entrance_pick_) {
                entrance_pick_ = i;
                PortSvr(fr);
              }
            }
            ImGui::EndCombo();
          }
          ImGui::TextDisabled(fr ? "(son jeu ne dit pas laquelle : regardez-les en 3D ; elle sera portée pendant l'entrée seulement)"
                                 : "(its game doesn't tell which: look at them in 3D; worn during the entrance only)");
        }
        if (w13 && svr_attires_.size() > 1 &&
            ImGui::Checkbox(fr ? "Toutes ses tenues (4 au plus, à choisir en jeu : ADVANCED à l'écran de choix)"
                               : "All its attires (4 at most, chosen in the game: ADVANCED on the select screen)",
                            &all_attires_))
          PortSvr(fr);
      }
    }
    if (!note_.empty()) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextColored(note_ok_ ? green : red, "%s", note_.c_str());
      ImGui::PopTextWrapPos();
    }
    // Its portrait (menus, select screen): from its game (2K17's found by looks: to check), or a picture of the
    // player's, else the base's.
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::SeparatorText(fr ? "Son portrait (menus, écran de choix)" : "Its portrait (menus, select screen)");
    // (the preview made again here, before it is drawn: made while the sliders moved, after drawing it, the picture
    // being drawn was freed and the Mod Maker crashed, 2026-11-02)
    if (face_dirty_ && !portraits_[1][0].empty()) {
      face_ = arena_page::MakeThumb(device_, Framed(portraits_[1][0]));
      face_dirty_ = false;
    }
    if (face_.srv) {
      arena_page::DrawPicture(face_, 140);
      ImGui::SameLine();
    }
    ImGui::BeginGroup();
    if (face_.srv) {
      ImGui::Checkbox(fr ? "Garder ce portrait (sinon celui de la base)" : "Keep this portrait (else the base's)",
                      &keep_portraits_);
      if (drawn_portrait_)
        ImGui::TextDisabled("%s", fr ? "(dessiné à partir de son modèle)" : "(drawn from its model)");
      else if (!custom_portrait_.empty())
        ImGui::TextDisabled("%s", media::Utf8(custom_portrait_.filename().wstring()).c_str());
      else if (game_title_ == 0x545408BA && look_ == 3)
        ImGui::TextDisabled("%s", fr ? "(WWE 2K17 : trouvé par ressemblance ; vérifiez que c'est le bon)"
                                     : "(WWE 2K17: found by its looks; check it is the right one)");
    } else {
      ImGui::TextDisabled("%s", fr ? "Celui de la base." : "The base's.");
    }
    // Its framing (the 2K games' renders are closer than WWE '12's: Kevin Owens, Seth Rollins larger than the others):
    // its size and height in the square, applied to SSFA / SSFB (the select and VS screens) when the mod is made.
    if (face_.srv) {
      ImGui::SetNextItemWidth(180);
      bool moved = ImGui::SliderFloat(fr ? "Taille##render" : "Size##render", &render_scale_, 0.5f, 1.3f, "%.2f");
      ImGui::SetNextItemWidth(180);
      moved |= ImGui::SliderFloat(fr ? "Hauteur##render" : "Height##render", &render_shift_, -0.3f, 0.3f, "%.2f");
      // (its width alone: SvR 2010's renders came out too thin or too wide whatever fixed value, the user, 2026-11-06)
      ImGui::SetNextItemWidth(180);
      moved |= ImGui::SliderFloat(fr ? "Largeur##render" : "Width##render", &render_width_, 0.6f, 1.6f, "%.2f");
      ImGui::SameLine();
      if (ImGui::SmallButton(fr ? "Remettre##render" : "Reset##render"))
        render_scale_ = 1, render_shift_ = 0, render_width_ = 1, moved = true;
      if (moved)
        face_dirty_ = true;
    }
    // ... or another game's render of a superstar (2K17's are renders of its 3D models: a photo from 2K15 / 2K16...)
    if (discs_) {
      static constexpr std::pair<uint32_t, const char *> kGames[] = {
          {0x5451085D, "SvR 2011"}, {0x54510844, "SvR 2010"}, {0x54510826, "SvR 2009"}, {0x54510838, "Legends of WM"},
          {0x5451080B, "SvR 2008"}, {0x545107E0, "SvR 2007"}, {0x545108B4, "WWE '13"},  {0x545408B2, "WWE 2K14"}, {0x545408B6, "WWE 2K15"},
          {0x315A07D2, "WWE 2K16"}, {0x545408BA, "WWE 2K17"}};
      ImGui::TextDisabled("%s", fr ? "Ou celui d'un jeu :" : "Or a game's:");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(130);
      const char *shown = fr ? "Jeu..." : "Game...";
      for (const auto &[t, n] : kGames)
        if (t == face_game_)
          shown = n;
      if (ImGui::BeginCombo("##face_game", shown)) {
        for (const auto &[t, n] : kGames)
          if (!discs_->PathOf(t).empty() && ImGui::Selectable(n, t == face_game_) && t != face_game_) {
            face_game_ = t;
            face_list_.clear();
            face_pick_ = -1;
            disc::GameDisc g;
            if (g.OpenPath(discs_->PathOf(t)))
              for (const auto &[num, nm] : strings2k::SuperstarNames(g))
                if (nm.size() > 1) {
                  face_list_.push_back({num, nm});
                  if (nm == name_)
                    face_pick_ = int(face_list_.size()) - 1;
                }
          }
        ImGui::EndCombo();
      }
      if (face_game_) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200);
        if (ImGui::BeginCombo("##face_star", face_pick_ >= 0 ? face_list_[size_t(face_pick_)].second.c_str() : "",
                              ImGuiComboFlags_HeightLarge)) {
          for (int i = 0; i < int(face_list_.size()); ++i)
            if (ImGui::Selectable(face_list_[size_t(i)].second.c_str(), i == face_pick_))
              face_pick_ = i;
          ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(face_pick_ < 0);
        if (ImGui::Button(fr ? "Prendre##face" : "Take##face")) {
          if (!face_helper_)
            face_helper_ = std::make_unique<Page>();
          face_helper_->discs_ = discs_;
          face_helper_->disc12_ = disc12_;
          face_helper_->device_ = device_;
          Bytes got[2][3];
          if (face_helper_->PortraitsFor(face_game_, face_list_[size_t(face_pick_)].first, got)) {
            for (int hd = 0; hd < 2; ++hd)
              for (int k = 0; k < 3; ++k)
                portraits_[hd][k] = got[hd][k];
            custom_portrait_.clear();
            drawn_portrait_ = false;
            keep_portraits_ = true;
            render_scale_ = 1, render_shift_ = 0, render_width_ = 1;
            face_dirty_ = true;
          }
        }
        ImGui::EndDisabled();
      }
    }
    if (ImGui::Button(fr ? "Une image à vous..." : "A picture of yours...") || file_drop::OnItem(fr)) {
      const fs::path pick = arena_page::PickOpen(fr, false);
      svrfmt::Image img;
      if (!pick.empty() && wic_image::Load(pick, img) && img.w > 0 && img.h > 0)
        CustomPortrait(img, pick);
    }
    if (!custom_portrait_.empty()) {
      ImGui::SameLine();
      if (ImGui::Checkbox(fr ? "Enlever le fond uni" : "Remove a plain background", &cut_background_)) {
        svrfmt::Image img;
        const fs::path from = custom_portrait_;
        if (wic_image::Load(from, img) && img.w > 0 && img.h > 0)
          CustomPortrait(img, from);
      }
    }
    ImGui::TextDisabled("%s", fr ? "(de préférence le catcheur détouré, fond transparent, en PNG)"
                                 : "(best: the superstar cut out, transparent background, as a PNG)");
    ImGui::EndGroup();
  }

  // A portrait (DDS) framed as set (render_scale_ about the top centre, render_shift_ down by that part of its height),
  // as it was when not moved.
  Bytes Framed(const Bytes &dds) const {
    svrfmt::Image img;
    if ((render_scale_ == 1.0f && render_shift_ == 0.0f && render_width_ == 1.0f) || !svrfmt::DdsDecode(dds, img) ||
        img.w <= 0 || img.h <= 0)
      return dds;
    const int w = (std::max)(1, int(img.w * render_scale_ * render_width_ + 0.5f)),
              h = (std::max)(1, int(img.h * render_scale_ + 0.5f));
    const svrfmt::Image big = svrfmt::Resize(img, w, h);
    svrfmt::Image out;
    out.w = img.w, out.h = img.h;
    out.rgba.assign(size_t(img.w) * img.h * 4, 0);
    const int dx = (img.w - w) / 2, dy = int(render_shift_ * img.h);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const int ox = x + dx, oy = y + dy;
        if (ox >= 0 && oy >= 0 && ox < out.w && oy < out.h)
          memcpy(&out.rgba[(size_t(oy) * out.w + ox) * 4], &big.rgba[(size_t(y) * w + x) * 4], 4);
      }
    return svrfmt::DdsEncode(out, svrfmt::DxtFormat::kDxt5, false);
  }

  // A picture of the player's as its portraits: fitted whole into the square (transparent around it, standing on
  // the bottom edge), as WWE '12's (DXT5, no mips): HD SSFA / SSFB 512 x 512, SSFC 256 x 256; SD SSFA / SSFB the
  // square squeezed to 512 x 256, SSFC 256 x 256.
  void CustomPortrait(svrfmt::Image img, const fs::path &from) {
    if (cut_background_)
      model_portrait::TakeOffBackground(img);
    SetPortraits(img);
    custom_portrait_ = from;
    drawn_portrait_ = false;
  }

  // A portrait drawn from the model (model_portrait.h) taken away: another look.
  void DropDrawnPortrait() {
    if (!drawn_portrait_)
      return;
    drawn_portrait_ = false;
    for (auto &hd : portraits_)
      for (auto &b : hd)
        b.clear();
    face_ = {};
  }

  void SetPortraits(const svrfmt::Image &img) {
    const double k = (std::min)(512.0 / img.w, 512.0 / img.h);
    const int w = (std::max)(1, int(img.w * k + 0.5)), h = (std::max)(1, int(img.h * k + 0.5));
    const svrfmt::Image fitted = svrfmt::Resize(img, w, h);
    svrfmt::Image sq;
    sq.w = sq.h = 512;
    sq.rgba.assign(size_t(512) * 512 * 4, 0);
    const int x0 = (512 - w) / 2, y0 = 512 - h;
    for (int y = 0; y < h; ++y)
      memcpy(&sq.rgba[(size_t(y0 + y) * 512 + x0) * 4], &fitted.rgba[size_t(y) * w * 4], size_t(w) * 4);
    const int size[2][3][2] = {{{512, 256}, {512, 256}, {256, 256}}, {{512, 512}, {512, 512}, {256, 256}}};
    for (int hd = 0; hd < 2; ++hd)
      for (int i = 0; i < 3; ++i)
        portraits_[hd][i] = svrfmt::DdsEncode(svrfmt::Resize(sq, size[hd][i][0], size[hd][i][1]),
                                              svrfmt::DxtFormat::kDxt5, false);
    keep_portraits_ = true;
    render_scale_ = 1, render_shift_ = 0, render_width_ = 1;
    face_dirty_ = true;  // (made before it is drawn next: this runs from a button drawn after it)
  }

  // Step 2: the base superstar (the look ported again over the new base).
  void StepBase(bool fr, const disc::GameDisc &disc) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Le catcheur de base donne ses prises, ses stats, son entrée et ses portraits au "
                                  "nouveau. Sans base, ce sont ceux d'un catcheur moyen."
                                : "The base superstar gives the new one its moves, ratings, entrance and portraits. "
                                  "Without one, an average superstar's.");
    ImGui::SetNextItemWidth(300);
    const char *none = fr ? "Aucune (catcheur moyen)" : "None (an average superstar)";
    if (ImGui::BeginCombo(fr ? "Base (facultatif)" : "Base (optional)",
                          base_ < 0 ? (fr ? "Choisir..." : "Choose...") : chosen_ ? stars_[base_].name.c_str() : none,
                          ImGuiComboFlags_HeightLarge)) {
      ImGui::SetNextItemWidth(-1);
      if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
      ImGui::InputTextWithHint("##ns_filter", fr ? "Rechercher" : "Search", filter_, sizeof(filter_));
      if (default_ >= 0 && !filter_[0] && ImGui::Selectable(none, !chosen_)) {
        chosen_ = false;
        base_by_player_ = true;
        base_ = default_;
        if (look_ == 0)
          look_ = 1;
        ChooseBase(fr, disc);
      }
      for (int i = 0; i < int(stars_.size()); ++i) {
        std::string a = stars_[i].name, b = filter_;
        for (auto *x : {&a, &b})
          std::transform(x->begin(), x->end(), x->begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (!b.empty() && a.find(b) == std::string::npos)
          continue;
        if (ImGui::Selectable(stars_[i].name.c_str(), chosen_ && i == base_)) {
          base_ = i;
          chosen_ = true;
          base_by_player_ = true;
          ChooseBase(fr, disc);
        }
      }
      ImGui::EndCombo();
    }
    if (!chosen_ && base_ >= 0)
      ImGui::TextDisabled("%s", (std::string(fr ? "Sans base, ses prises, ses stats, son entrée et ses portraits sont "
                                                  "ceux de "
                                                : "Without a base, its moves, ratings, entrance and portraits are ") +
                                 stars_[base_].name + (fr ? " ; son apparence est la vôtre." : "; its look is yours."))
                                    .c_str());
    if (chosen_ && base_room_)
      ImGui::TextDisabled(fr ? "Place de sa tenue : %.1f Mo. Un catcheur porté plus gros (SvR 2011 : 4 à 5 Mo) "
                               "voit ses images réduites de moitié : une base à grosse tenue les garde nettes."
                             : "Its attire's room: %.1f MB. A bigger ported superstar (SvR 2011: 4 to 5 MB) gets "
                               "its pictures halved: a base with a big attire keeps them sharp.",
                          double(base_room_) / (1024.0 * 1024.0));
    if (!error_.empty())
      ImGui::TextColored(red, "%s", error_.c_str());
    // Its entrance: the base's, else another superstar's (music, video, entrance; CHAR / PRO +0x1D4).
    if (base_ >= 0) {
      ImGui::SetNextItemWidth(300);
      const std::string same = fr ? "Celle de la base" : "The base's";
      if (ImGui::BeginCombo(fr ? "Entrée (musique, vidéo, entrée)" : "Entrance (music, video, entrance)",
                            entrance_ < 0 ? same.c_str() : stars_[size_t(entrance_)].name.c_str(),
                            ImGuiComboFlags_HeightLarge)) {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::IsWindowAppearing())
          ImGui::SetKeyboardFocusHere();
        ImGui::InputTextWithHint("##ns_entrance_filter", fr ? "Rechercher" : "Search", entrance_filter_,
                                 sizeof(entrance_filter_));
        if (!entrance_filter_[0] && ImGui::Selectable(same.c_str(), entrance_ < 0))
          entrance_ = -1;
        for (int i = 0; i < int(stars_.size()); ++i) {
          std::string a = stars_[size_t(i)].name, b = entrance_filter_;
          for (auto *x : {&a, &b})
            std::transform(x->begin(), x->end(), x->begin(), [](unsigned char c) { return char(std::tolower(c)); });
          if (!b.empty() && a.find(b) == std::string::npos)
            continue;
          if (ImGui::Selectable(stars_[size_t(i)].name.c_str(), i == entrance_))
            entrance_ = i == base_ ? -1 : i;
        }
        ImGui::EndCombo();
      }
      DrawAttireEntrances(fr);
    }
    DrawOwnMoves(fr);
    DrawOwnEntrance(fr);
    DrawOwnVictory(fr);
    DrawOwnTheme(fr);
  }

  // Each attire's own entrance, music and video (2026-12-21, the user, validated in the game with a Kurt Angle mod:
  // manifest attire<N>_entrance= / _music= / _titantron= <superstar id>, read by the game, Gameplay's side): only when
  // the mod has 2 attires or more; by default the superstar's (no line written).
  void DrawAttireEntrances(bool fr) {
    if (look_ != 3 || !all_attires_ || attires_made_ < 2)
      return;
    static const char *kWhat_en[3] = {"Entrance", "Music", "Video"}, *kWhat_fr[3] = {"Entrée", "Musique", "Vidéo"};
    const std::string same = fr ? "Comme le catcheur" : "Same as the superstar";
    for (int n = 0; n < attires_made_ && n < 4; ++n) {
      char head[48];
      snprintf(head, sizeof(head), fr ? "Tenue %d##attent%d" : "Attire %d##attent%d", n + 1, n);
      if (!ImGui::TreeNode(head))
        continue;
      for (int w = 0; w < 3; ++w) {
        int &pick = attire_pick_[n][w];
        char label[64];
        snprintf(label, sizeof(label), fr ? "%s de la tenue %d" : "%s of attire %d", fr ? kWhat_fr[w] : kWhat_en[w], n + 1);
        ImGui::SetNextItemWidth(300);
        if (ImGui::BeginCombo(label, pick < 0 ? same.c_str() : stars_[size_t(pick)].name.c_str(),
                              ImGuiComboFlags_HeightLarge)) {
          char *filter = attire_filter_[n][w];
          ImGui::SetNextItemWidth(-1);
          if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
          ImGui::InputTextWithHint("##filter", fr ? "Rechercher" : "Search", filter, sizeof(attire_filter_[n][w]));
          if (!filter[0] && ImGui::Selectable(same.c_str(), pick < 0))
            pick = -1;
          std::string b = filter;
          std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c) { return char(std::tolower(c)); });
          for (int i = 0; i < int(stars_.size()); ++i) {
            std::string a = stars_[size_t(i)].name;
            std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (!b.empty() && a.find(b) == std::string::npos)
              continue;
            if (ImGui::Selectable(stars_[size_t(i)].name.c_str(), i == pick))
              pick = i;
          }
          ImGui::EndCombo();
        }
      }
      ImGui::TreePop();
    }
  }

  // The superstar of the same name in WWE '12, if there is one and the player chose no base: the base, so the new
  // superstar has its moves, ratings and entrance (its look the other game's). Returns whether it was taken (the look
  // then ported over it).
  bool SameNameBase(bool fr, const std::string &name) {
    if (base_by_player_ || !disc12_ || name.empty())
      return false;
    const auto key = [](const std::string &t) {
      std::string k;
      for (unsigned char c : t)
        if (std::isalnum(c))
          k += char(std::toupper(c));
      return k;
    };
    const std::string want = key(name);
    for (int i = 0; i < int(stars_.size()); ++i)
      if (key(stars_[size_t(i)].name) == want) {
        if (!(chosen_ && base_ == i)) {
          base_ = i;
          chosen_ = true;
          OpenBase(fr, *disc12_);
        } else if (!svr_attires_.empty()) {
          PortSvr(fr);
        }
        note_ += (fr ? " Base : " : " Base: ") + stars_[size_t(i)].name +
                 (fr ? " de WWE '12 (ses prises, ses stats et son entrée ; à changer à l'étape 2)."
                     : " of WWE '12 (its moves, ratings and entrance; change it at step 2).");
        return true;
      }
    return false;
  }

  // A PS2 superstar's base, as Kaiko's Mod Maker does (ps2_port.py; the user, 2026-12-28): the one of the same name in
  // WWE '12, with its moves, ratings and entrance; none: the average superstar, not the one before's namesake.
  void Ps2Base(bool fr, const std::string &name) {
    if (SameNameBase(fr, name)) {
      if (ported_.empty() || ps2_ported_ != ps2_pick_)  // (its base was that one already: nothing ported yet)
        PortPs2(fr);
      return;
    }
    if (!base_by_player_ && chosen_ && default_ >= 0 && disc12_) {
      base_ = default_;
      chosen_ = false;
      OpenBase(fr, *disc12_);  // (the look ported over it)
      return;
    }
    PortPs2(fr);
  }

  // (as Ps2Base, for a WWE 2K19 superstar)
  void Twok19Base(bool fr, const std::string &name) {
    k19_ported_ = -1;
    if (SameNameBase(fr, name)) {
      if (k19_ported_ != k19_pick_)
        PortTwok19(fr);
      return;
    }
    if (!base_by_player_ && chosen_ && default_ >= 0 && disc12_) {
      base_ = default_;
      chosen_ = false;
      OpenBase(fr, *disc12_);
      return;
    }
    PortTwok19(fr);
  }

  void ChooseBase(bool fr, const disc::GameDisc &disc) {
    OpenBase(fr, disc);  // (the look ported over it again)
  }

  // Step 3: its attributes (the game's 12, 0-100): the base's, or its own.
  void StepAttributes(bool fr) {
    static const char *names_en[12] = {"Strike power", "Grapple power", "Submission", "Strike defense",
                                       "Grapple defense", "Speed", "Agility", "Adrenaline", "Recovery", "Durability",
                                       "Charisma", "Tag team"};
    static const char *names_fr[12] = {"Puissance des frappes", "Puissance des prises", "Soumission",
                                       "Défense contre les frappes", "Défense contre les prises", "Vitesse", "Agilité",
                                       "Adrénaline", "Récupération", "Résistance", "Charisme", "Équipe"};
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::SeparatorText(fr ? "Attributs" : "Attributes");
    if (base_attributes_.size() != 12) {
      ImGui::TextDisabled("%s", fr ? "(choisissez d'abord sa base, étape 2)" : "(choose its base first, step 2)");
      return;
    }
    if (ImGui::Checkbox(fr ? "Ses propres attributs (sinon ceux de la base)" : "Its own attributes (else the base's)",
                        &own_attributes_) &&
        own_attributes_ && attributes_.size() != 12)
      attributes_ = base_attributes_;
    const std::vector<int> &shown = own_attributes_ ? attributes_ : base_attributes_;
    ImGui::BeginDisabled(!own_attributes_);
    int total = 0;
    for (int i = 0; i < 12; ++i) {
      int v = shown[size_t(i)];
      total += v;
      ImGui::SetNextItemWidth(320);
      if (ImGui::SliderInt(fr ? names_fr[i] : names_en[i], &v, 0, 100) && own_attributes_)
        attributes_[size_t(i)] = v;
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled(fr ? "Moyenne : %d (le jeu calcule sa note générale lui-même)"
                           : "Average: %d (the game works out its overall rating itself)",
                        (total + 6) / 12);
    if (own_attributes_ && ImGui::SmallButton(fr ? "Reprendre ceux de la base" : "Take the base's again"))
      attributes_ = base_attributes_;
    StepSettings(fr);
  }

  // Its size and abilities (CHAR / DAT record, written by the game from the mod's record= line). Size: +0x28 and +0x2A,
  // two scales where 4096 = 1.0 (a diva's second one is bigger; seen in the game: Khali's 4764 made Mankind a head
  // taller than Cena). Abilities: +0x104, up to 5 numbers, 0 after them; number N is the N-th name of the game's
  // table at 0x8206AD30 (strings 40616 + N).
  struct Ability {
    int id;
    const char *en, *fr;
  };
  static constexpr Ability kAbilities[] = {
      {1, "Dirty Pin", "Tombé déloyal (Dirty Pin)"},       {7, "Move Thief", "Voleur de prise (Move Thief)"},
      {9, "Hammer Throw", "Projection (Hammer Throw)"},    {11, "Resiliency", "Résilience (Resiliency)"},
      {14, "Comeback", "Retour en force (Comeback)"},      {19, "Outside Dives", "Plongeons dehors (Outside Dives)"},
      {20, "Springboard Dives", "Tremplin (Springboard Dives)"}, {22, "Leverage Pin", "Tombé en levier (Leverage Pin)"},
      {23, "Fired Up", "Déchaîné (Fired Up)"},             {24, "Ring Escape", "Fuite du ring (Ring Escape)"}};
  static constexpr int kMaxAbilities = 5;

  void StepSettings(bool fr) {
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::SeparatorText(fr ? "Taille et capacités" : "Size and abilities");
    if (base_size_[0] <= 0)
      return;
    if (ratings_took_) {  // (what came from its game: experimental, to check)
      std::string what;
      const auto add = [&](int bit, const char *en, const char *f) {
        if (ratings_took_ & bit)
          what += std::string(what.empty() ? "" : ", ") + (fr ? f : en);
      };
      add(1, "ratings", "notes");
      add(2, "size", "taille");
      add(4, "gender", "genre");
      add(8, "abilities", "capacités");
      ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f),
                         fr ? "Repris de %s (expérimental) : %s. À vérifier ; vous pouvez tout changer ci-dessous."
                            : "Taken from %s (experimental): %s. Check them; you can change them all below.",
                         GameName(ratings_game_), what.c_str());
    }
    // Man or woman (2026-11-05, Discord: "Women's Mods are set as men in game"): the record's byte 0xEE bit 0 (set on
    // the game's divas), else the base's - a diva ported on a man's base was a man for the game (the select screen's
    // divas, her moves, entrance and the rest).
    if (base_ee_ >= 0) {
      const bool base_woman = base_ee_ & 1;
      ImGui::TextUnformatted(fr ? "Genre :" : "Gender:");
      ImGui::SameLine();
      char lbl[96];
      snprintf(lbl, sizeof(lbl), "%s (%s)##g", fr ? "Celui de la base" : "The base's",
               base_woman ? (fr ? "femme" : "woman") : (fr ? "homme" : "man"));
      if (ImGui::RadioButton(lbl, gender_ < 0))
        gender_ = -1;
      ImGui::SameLine();
      if (ImGui::RadioButton(fr ? "Homme##g" : "Man##g", gender_ == 0))
        gender_ = 0;
      ImGui::SameLine();
      if (ImGui::RadioButton(fr ? "Femme##g" : "Woman##g", gender_ == 1))
        gender_ = 1;
      ImGui::TextDisabled("%s", fr ? "(une catcheuse sur la base d'un homme : choisissez Femme, sinon le jeu la traite en homme)"
                                   : "(a woman on a man's base: pick Woman, else the game treats her as a man)");
      // (the gender her own game gives, when it differs from the one this mod gets: said plainly - the game's
      // divas roster, Divas titles and moves follow this byte only, 2026-11-09)
      const int got = gender_ >= 0 ? gender_ : (base_woman ? 1 : 0);
      if (game_gender_ >= 0 && game_gender_ != got)
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                           game_gender_ ? (fr ? "Attention : son jeu d'origine en fait une catcheuse, ce mod en fait un homme "
                                                "(prises, sélection et Univers des hommes). Choisissez Femme sauf pour de l'intergender voulu."
                                              : "Careful: her own game makes her a woman, this mod a man (men's moves, select "
                                                "screen and Universe). Pick Woman unless you want intergender.")
                                        : (fr ? "Attention : son jeu d'origine en fait un homme, ce mod en fait une catcheuse."
                                              : "Careful: his own game makes him a man, this mod a woman."));
    }
    // His brand (2026-11-09: every added superstar went to SmackDown, his base's): the record's +24..+27 (DAT 0x1C..0x1F,
    // the Universe reads +27), 0 RAW, 1 SmackDown, 6 none (the free agents: 280 of the disc's records). Set at his first
    // install only: one changed in the game stays (wwe12_superstar_mods.cpp).
    if (base_brand_ >= 0) {
      auto brand_name = [&](int b) {
        return b == 0 ? "RAW" : b == 1 ? "SmackDown" : b == 6 ? (fr ? "sans marque" : "no brand") : (fr ? "autre" : "other");
      };
      ImGui::TextUnformatted(fr ? "Marque :" : "Brand:");
      ImGui::SameLine();
      char lbl[96];
      snprintf(lbl, sizeof(lbl), "%s (%s)##b", fr ? "Celle de la base" : "The base's", brand_name(base_brand_));
      if (ImGui::RadioButton(lbl, brand_ < 0))
        brand_ = -1;
      for (const int b : {0, 1, 6}) {
        ImGui::SameLine();
        char l2[48];
        snprintf(l2, sizeof(l2), "%s##b%d", brand_name(b), b);
        if (ImGui::RadioButton(l2, brand_ == b))
          brand_ = b;
      }
      ImGui::TextDisabled("%s", fr ? "(sa marque à sa première installation ; changée ensuite dans le jeu, l'Univers la garde)"
                                   : "(his brand when first installed; changed later in the game, the Universe keeps it)");
    }
    ImGui::Checkbox(fr ? "Sa propre taille (sinon celle de la base)" : "Its own size (else the base's)", &own_size_);
    ImGui::BeginDisabled(!own_size_);
    int v = own_size_ ? size_ : base_size_[0];
    ImGui::SetNextItemWidth(320);
    if (ImGui::SliderInt(fr ? "Taille##size" : "Size##size", &v, 3200, 5000, "") && own_size_)
      size_ = v;
    ImGui::SameLine();
    static const std::pair<int, const char *> refs[] = {{3449, "Rey Mysterio"}, {3621, "Kelly Kelly"},
                                                        {3988, "John Cena"},    {4484, "Undertaker"},
                                                        {4591, "Big Show"},     {4764, "The Great Khali"}};
    const auto *closest = &refs[0];
    for (const auto &r : refs)
      if (std::abs(r.first - v) < std::abs(closest->first - v))
        closest = &r;
    ImGui::TextDisabled("x%.2f  (%s %s)", v / 4096.0, fr ? "comme" : "like", closest->second);
    ImGui::EndDisabled();
    ImGui::Checkbox(fr ? "Ses propres capacités (sinon celles de la base)" : "Its own abilities (else the base's)",
                    &own_abilities_);
    const std::vector<int> &shown = own_abilities_ ? abilities_ : base_abilities_;
    ImGui::BeginDisabled(!own_abilities_);
    for (size_t i = 0; i < std::size(kAbilities); ++i) {
      const auto &a = kAbilities[i];
      bool on = std::find(shown.begin(), shown.end(), a.id) != shown.end();
      if (i % 2)
        ImGui::SameLine(260);
      ImGui::BeginDisabled(!on && shown.size() >= size_t(kMaxAbilities));
      if (ImGui::Checkbox(fr ? a.fr : a.en, &on) && own_abilities_) {
        if (on)
          abilities_.push_back(a.id);
        else
          abilities_.erase(std::remove(abilities_.begin(), abilities_.end(), a.id), abilities_.end());
        std::sort(abilities_.begin(), abilities_.end());
      }
      ImGui::EndDisabled();
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled(fr ? "%d au plus." : "%d at most.", kMaxAbilities);
  }

  // The manifest's record= line for its size and abilities ("" if both are the base's).
  std::string RecordValue() const {
    std::string r;
    char buf[64];
    if (own_size_ && base_size_[0] > 0) {
      const int second = std::clamp(base_size_[1] * size_ / base_size_[0], 1000, 0xFFFF);
      snprintf(buf, sizeof(buf), "28:%02X%02X%02X%02X", size_ & 0xFF, size_ >> 8, second & 0xFF, second >> 8);
      r += buf;
    }
    if (own_abilities_) {
      r += r.empty() ? "104:" : ",104:";
      for (int i = 0; i < kMaxAbilities; ++i) {
        snprintf(buf, sizeof(buf), "%02X", i < int(abilities_.size()) ? abilities_[size_t(i)] : 0);
        r += buf;
      }
    }
    if (gender_ >= 0 && base_ee_ >= 0 && (base_ee_ & 1) != gender_) {  // (its gender: byte 0xEE bit 0, the rest the base's)
      snprintf(buf, sizeof(buf), "%sEE:%02X", r.empty() ? "" : ",", (base_ee_ & ~1) | gender_);
      r += buf;
    }
    if (brand_ >= 0 && brand_ != base_brand_) {  // (its brand: 0x1C..0x1F, the four alike as the game's records have them)
      snprintf(buf, sizeof(buf), "%s1C:%02X%02X%02X%02X", r.empty() ? "" : ",", brand_, brand_, brand_, brand_);
      r += buf;
    }
    return r;
  }

  // The base's attributes: its record (pac\ch\chEtc.pac, CHAR / DAT, the child of its number) +4..+15.
  void LoadBaseAttributes(const disc::GameDisc &disc) {
    base_attributes_.clear();
    base_brand_ = -1;
    base_size_[0] = base_size_[1] = 0;
    Bytes etc;
    svrfmt::Archive a;
    // (a DLC base: its record in its package's chEtc.pac)
    disc::GameDisc pack;
    const disc::GameDisc &from = base_ >= 0 && !stars_[size_t(base_)].pack.empty() && pack.OpenPath(stars_[size_t(base_)].pack)
                                     ? pack
                                     : disc;
    if (base_ < 0 || !from.Read("pac/ch/chEtc.pac", etc) || !svrfmt::ArchiveOpen(etc, a, nullptr))
      return;
    for (auto &k : a.root.kids)
      if (k.group == "CHAR" && k.name == "DAT " && svrfmt::ArchiveExpand(k))
        for (auto &c : k.kids)
          if (int(c.id) == stars_[size_t(base_)].id) {
            const Bytes d = svrfmt::ArchiveData(c);
            if (d.size() >= 16)
              base_attributes_.assign(d.begin() + 4, d.begin() + 16);
            base_ee_ = d.size() > 0xEE ? d[0xEE] : -1;
            base_brand_ = d.size() > 0x1F ? d[0x1F] : -1;
            if (d.size() >= 0x10C) {
              base_size_[0] = d[0x28] | d[0x29] << 8;
              base_size_[1] = d[0x2A] | d[0x2B] << 8;
              base_abilities_.clear();
              for (size_t k = 0x104; k < 0x104 + kMaxAbilities; ++k)
                if (d[k])
                  base_abilities_.push_back(d[k]);
              if (!own_size_)
                size_ = base_size_[0];
              if (!own_abilities_)
                abilities_ = base_abilities_;
            }
          }
  }

  // Step 4: its entrance video.
  void StepVideo(bool fr) {
    ImGui::TextWrapped("%s", fr ? "Le titantron et le minitron pendant son entrée : ceux de la base, ou les siens."
                                : "The titantron and minitron during its entrance: the base's, or its own.");
    ImGui::BeginDisabled(movie_.Busy());
    if (ImGui::RadioButton(fr ? "Celle de la base" : "The base's", !own_movie_ && !svr_movie_))
      own_movie_ = svr_movie_ = twok_movie_ = ps2_movie_ = false;
    // (SvR 2008-2011's entrance movies are WWE '12's kind, Bink 1 at 320 x 320: taken as they are; the 2K games' are
    // Bink 2, made into its own movie with the player's tool, bink2.h; WWE '13's and 2K14's can't be read)
    if (look_ != 2)
      svr_movie_ = false;  // (only with a look from SvR 2008-2011)
    if (look_ == 2 && !svr_movie_file_.empty()) {
      ImGui::SameLine();
      std::string file = media::Utf8(svr_movie_file_.filename().wstring());
      if (file.rfind("svr_", 0) == 0)  // (a copy out of the disc)
        file.erase(0, 4);
      char label[64];
      snprintf(label, sizeof(label), fr ? "La sienne dans %s (%s)" : "Its own in %s (%s)", GameName(svr_game_), file.c_str());
      if (ImGui::RadioButton(label, svr_movie_)) {
        svr_movie_ = true;
        own_movie_ = false;
      }
    }
    // a 2K game's (Bink 2: movies\titantron\ent_NNNN_A_B.bk2)
    if (look_ != 3)
      twok_movie_ = false;
    if (look_ == 3 && !twok_movie_file_.empty()) {
      ImGui::SameLine();
      char label[96];
      if (twok_movies_.size() > 1)
        snprintf(label, sizeof(label), fr ? "La sienne dans %s (%zu versions)" : "Its own in %s (%zu versions)",
                 GameName(twok_movie_game_), twok_movies_.size());
      else
        snprintf(label, sizeof(label), fr ? "La sienne dans %s (%s)" : "Its own in %s (%s)", GameName(twok_movie_game_),
                 twok_movie_file_.c_str());
      if (ImGui::RadioButton(label, twok_movie_) && !twok_movie_)
        UseTwoKMovie(twok_movie_file_, twok_minis_.empty() ? std::string() : twok_minis_[0]);
    }
    // a PS2 game's (ps2_media.h: read by our own ps2_movie.h)
    if (look_ == 5 && !ps2_movie_data_.empty()) {
      ImGui::SameLine();
      char label[96];
      snprintf(label, sizeof(label), fr ? "La sienne dans %s" : "Its own in %s", GameName(ps2_game_));
      if (ImGui::RadioButton(label, ps2_movie_) && !ps2_movie_)
        UsePs2Movie();
    }
    ImGui::SameLine();
    if (ImGui::RadioButton(fr ? "Une vidéo à vous" : "One of yours", own_movie_ && !twok_movie_ && !ps2_movie_)) {
      own_movie_ = true;
      svr_movie_ = twok_movie_ = ps2_movie_ = false;
    }
    // its versions (the 2K games keep several titantrons for some superstars: eras, attires): one to choose
    if (twok_movie_ && twok_movies_.size() > 1) {
      ImGui::SetNextItemWidth(260);
      if (ImGui::BeginCombo(fr ? "Titantron (version)" : "Titantron (version)", twok_movie_file_.c_str())) {
        for (const auto &f : twok_movies_)
          if (ImGui::Selectable(f.c_str(), f == twok_movie_file_) && f != twok_movie_file_)
            UseTwoKMovie(f, twok_mini_file_);
        ImGui::EndCombo();
      }
    }
    if (twok_movie_ && !twok_minis_.empty()) {  // (its own minitron, pac\mov\ss_mini)
      ImGui::SetNextItemWidth(260);
      const char *none = fr ? "comme le titantron" : "as the titantron";
      if (ImGui::BeginCombo(fr ? "Minitron (le sien)" : "Minitron (its own)",
                            twok_mini_file_.empty() ? none : twok_mini_file_.c_str())) {
        if (ImGui::Selectable(none, twok_mini_file_.empty()) && !twok_mini_file_.empty())
          UseTwoKMovie(twok_movie_file_, {});
        for (const auto &f : twok_minis_)
          if (ImGui::Selectable(f.c_str(), f == twok_mini_file_) && f != twok_mini_file_)
            UseTwoKMovie(twok_movie_file_, f);
        ImGui::EndCombo();
      }
    }
    ImGui::EndDisabled();
    if (look_ == 2 && svr_movie_file_.empty() && !svr_attires_.empty())
      ImGui::TextDisabled(fr ? "(ce catcheur n'a pas de vidéo à lui dans %s)" : "(this superstar has no movie of its own in %s)",
                          GameName(svr_game_));
    if (look_ == 5 && ps2_movie_data_.empty() && ps2_pick_ >= 0)
      ImGui::TextDisabled(fr ? "(ce catcheur n'a pas de vidéo à lui dans %s)" : "(this superstar has no movie of its own in %s)",
                          GameName(ps2_game_));
    if (svr_movie_) {
      ImGui::Dummy(ImVec2(0, 6));
      ImGui::TextDisabled(fr ? "Sa vidéo de %s, titantron et minitron, reprise telle quelle :"
                             : "Its %s movie, titantron and minitron, taken as it is:",
                          GameName(svr_game_));
      svr_view_.DrawGame(200);
    }
    if (own_movie_)
      movie_.Draw(fr, "ns_movie");
    ribbon_.Draw(fr, device_, fr ? "Celui de l'arène" : "The arena's");
    wall_.Draw(fr, device_, fr ? "Celui de l'arène" : "The arena's");
    if ((ribbon_.Changed() || wall_.Changed()) && !own_movie_ && !svr_movie_)
      ImGui::TextDisabled("%s", fr ? "(son ruban et son mur demandent aussi sa propre vidéo d'entrée, ci-dessus : sinon ceux de l'arène)"
                                   : "(its ribbon and wall need its own entrance video too, above: else the arena's)");
  }

  // Step 6: the mod.
  void StepFinish(bool fr, mods::Manager &mods) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f), yellow(0.94f, 0.75f, 0.24f, 1.0f);
    // A new superstar, or this look as an attire of the base (attire_mod.h: replaced, or added as a new one).
    const bool can_attire = chosen_ && look_ != 0 && !model_.empty();
    if (!can_attire)
      as_attire_ = false;
    ImGui::BeginDisabled(!can_attire);
    if (ImGui::RadioButton(fr ? "Un nouveau catcheur" : "A new superstar", !as_attire_))
      as_attire_ = false;
    ImGui::SameLine();
    const std::string base_name = base_ >= 0 ? stars_[size_t(base_)].name : "";
    if (ImGui::RadioButton(((fr ? "Une tenue de " : "An attire of ") + (base_name.empty() ? std::string("...") : base_name) +
                               "##as_attire").c_str(),
                           as_attire_))
      as_attire_ = true;
    ImGui::EndDisabled();
    if (!can_attire)
      ImGui::TextDisabled("%s", fr ? "(une tenue : choisissez une base à l'étape 2 et une autre apparence à l'étape 1)"
                                   : "(an attire: choose a base at step 2 and another look at step 1)");
    if (as_attire_) {
      // Its attires (kind 2) and, if it has fewer than four, a new one.
      std::vector<std::pair<std::string, std::string>> choices;  // (entry, label)
      svrfmt::Archive b;
      const int id = stars_[size_t(base_)].id;
      if (svrfmt::ArchiveOpen(base_file_, b, nullptr))
        for (int n = 1; n <= 4; ++n)
          for (const auto &k : b.root.kids)
            if (k.name == attire_mod::EntryName(id, n))
              choices.push_back({k.name, (fr ? "Remplacer la tenue " : "Replace attire ") + std::to_string(n)});
      // ... or worn only during the entrance, over one of them: its entrance outfit (kind 4, "000NNNA4": a jacket, a
      // vest... the game's own: Cena's 00013904), his own replaced, or one he hasn't (a player's request, CM Punk with a
      // vest, 2026-11-03)
      for (int n = 1; n <= 4; ++n)
        for (const auto &k : b.root.kids)
          if (k.name == attire_mod::EntryName(id, n)) {
            const std::string outfit = attire_mod::EntryName(id, n, 4);
            const bool has = std::any_of(b.root.kids.begin(), b.root.kids.end(), [&](const auto &o) { return o.name == outfit; });
            choices.push_back({outfit, (fr ? (has ? "Sa tenue d'entrée " : "Une tenue d'entrée ") : (has ? "His entrance outfit " : "An entrance outfit ")) +
                                           std::string(fr ? "(tenue " : "(attire ") + std::to_string(n) + ")"});
          }
      // (Adding one more: the game reads it from our pack but its attire select screen doesn't offer it yet, 2026-10-26:
      // the list comes from somewhere not found yet; docs/mod_maker.md "Tenues".)
      if (std::none_of(choices.begin(), choices.end(), [&](const auto &c) { return c.first == attire_entry_; }))
        attire_entry_ = choices.empty() ? "" : choices.front().first;
      for (const auto &[entry, label] : choices)  // (one per line: the entrance outfits' labels are long)
        if (ImGui::RadioButton((label + "##" + entry).c_str(), attire_entry_ == entry))
          attire_entry_ = entry;
      if (attire_entry_.size() == 8 && attire_entry_[7] == '4')
        ImGui::TextWrapped(fr ? "La tenue de « %s » sera portée par %s pendant son entrée seulement (veste, casquette...), "
                                "puis il combat dans sa tenue. Le mod ne contient que cette tenue."
                              : "\"%s\"'s look will be worn by %s during his entrance only (a jacket, a cap...), then he "
                                "wrestles in his attire. The mod holds only that outfit.",
                           name_, base_name.c_str());
      else
        ImGui::TextWrapped(fr ? "La tenue de « %s » sera une tenue de %s, à choisir à l'écran de choix des tenues. Le mod ne "
                                "contient que cette tenue : le jeu la met dans le fichier du catcheur au démarrage."
                              : "\"%s\"'s look will be an attire of %s, picked on the attire select screen. The mod holds only "
                                "that attire: the game puts it into the superstar's file at startup.",
                           name_, base_name.c_str());
    } else {
      ImGui::TextWrapped(fr ? "« %s » apparaîtra dans la case DLC de l'écran de choix. Le mod (.svrmod) est enregistré "
                              "où vous voulez, pour le partager, puis installé."
                            : "\"%s\" will show in the select screen's DLC tile. The mod (.svrmod) is saved where you "
                              "want, to share it, then installed.",
                         name_);
    }
    ImGui::Dummy(ImVec2(0, 6));
    const bool ready = name_[0] && !model_.empty() && (look_ == 0 || model_ != base_file_) &&
                       (!own_movie_ || movie_.Ready());
    ImGui::BeginDisabled(!ready || game::IsRunning() || movie_.Busy());
    if (ImGui::Button(fr ? "Créer le mod et l'installer..." : "Make the mod and install it...", ImVec2(260, 36))) {
      if (as_attire_)
        MakeAttire(fr, mods);
      else
        Make(fr, mods);
    }
    ImGui::EndDisabled();
    movie_.DrawProgress(fr);
    if (message_ok_) {
      ImGui::SameLine();
      ImGui::BeginDisabled(game::IsRunning());
      if (ImGui::Button(fr ? "Tester en jeu" : "Test in game", ImVec2(160, 36)))
        arena_page::LaunchGame();
      ImGui::EndDisabled();
    }
    if (!name_[0]) {
      ImGui::SameLine();
      ImGui::TextDisabled("%s", fr ? "(donnez-lui un nom)" : "(give it a name)");
    }
    if (game::IsRunning())
      ImGui::TextColored(red, "%s", fr ? "Le jeu est lancé : fermez-le pour installer le mod."
                                       : "The game is running: close it to install the mod.");
    if (!message_.empty())
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
    if (message_ok_) {
      ImGui::TextDisabled("%s", fr ? "Dans le jeu : écran de choix des catcheurs, case DLC."
                                   : "In the game: superstar select screen, DLC tile.");
      // (another one from a clean page: the Mod Maker makes this page again, modmaker.cpp)
      if (ImGui::Button(fr ? "Créer une autre superstar" : "Make another superstar"))
        want_reset_ = true;
    }
    if (!reduced_.empty())
      ImGui::TextColored(yellow, "%s", reduced_.c_str());
  }

 private:
  struct Star {
    int id = 0;
    std::string name, file;
    fs::path dlc, pack;  // an official DLC superstar's file and package (dlc_stars.h), else empty
  };

  void List(const disc::GameDisc &disc) {
    listed_ = true;
    const auto names = disc::SuperstarNames(disc);
    for (const auto &f : disc.List("pac/ch")) {
      if (!dlc_stars::DiscStarFile(f))
        continue;
      Star s;
      s.id = atoi(f.c_str() + 2);
      s.file = "pac/ch/" + f;
      const auto it = names.find(s.id);
      if (it == names.end())
        continue;
      s.name = dlc_stars::DiscName(s.id, it->second);
      stars_.push_back(s);
    }
    // the official DLC the player installed (Jay's report n°2: Shawn Michaels missing as a base)
    std::set<int> have;
    for (const auto &s : stars_)
      have.insert(s.id);
    for (const auto &d : dlc_stars::List(user_root_, have)) {
      Star s;
      s.id = d.id;
      s.name = d.name + " (DLC)";
      s.file = media::Utf8(d.file.wstring());
      s.dlc = d.file;
      s.pack = d.pack;
      stars_.push_back(s);
    }
    std::sort(stars_.begin(), stars_.end(), [](const Star &a, const Star &b) { return a.name < b.name; });
    for (int id : kDefaultBases)
      for (int i = 0; i < int(stars_.size()) && default_ < 0; ++i)
        if (stars_[size_t(i)].id == id)
          default_ = i;
  }

  void OpenBase(bool fr, const disc::GameDisc &disc) {
    error_.clear();
    message_.clear();
    reduced_.clear();
    base_file_.clear();
    base_room_ = 0;
    ported_.clear();
    if (!stars_[base_].dlc.empty())
      base_file_ = ReadAll(stars_[base_].dlc);
    if (stars_[base_].dlc.empty() ? !disc.Read(stars_[base_].file, base_file_) : base_file_.empty()) {
      error_ = (fr ? "Lecture impossible : " : "Could not read: ") + stars_[base_].file;
      return;
    }
    {  // (the room a ported attire must fit in: the base's first attire as shipped, PortSvr's budget)
      svrfmt::Archive a;
      if (svrfmt::ArchiveOpen(base_file_, a, nullptr) && !a.root.kids.empty())
        base_room_ = a.root.kids[0].stored.size();
    }
    char movie[16];
    snprintf(movie, sizeof(movie), "%03d.bik", stars_[base_].id);
    movie_.SetGame(device_, media::CopyGameMovie(disc, movie));  // (its entrance video starts from the base's)
    LoadBaseAttributes(disc);
    if (look_ >= 2 && !svr_attires_.empty())
      PortSvr(fr);  // (ported over the new base)
    if (look_ == 4 && !fbx_path_.empty())
      PortFbx(fr);
    if (look_ == 5 && ps2_pick_ >= 0)
      PortPs2(fr);
    if (look_ == 6 && k19_pick_ >= 0)
      PortTwok19(fr);
    SetModel(look_ == 0 ? base_file_ : look_ == 1 ? other_ : ported_);
  }

  // Its SvR 2011 entrance movie, kept only if it is a Bink 1 movie (WWE '12's kind).
  void SetSvrMovie(const fs::path &m) {
    char sig[3] = {};
    if (!m.empty())
      std::ifstream(m, std::ios::binary).read(sig, 3);
    svr_movie_file_ = memcmp(sig, "BIK", 3) == 0 ? m : fs::path();
    if (svr_movie_file_.empty())
      svr_movie_ = false;
    svr_view_.SetGame(device_, svr_movie_file_);
  }

  void SetModel(const Bytes &m) {
    model_ = m;
    view_stale_ = true;
  }

  static Bytes ReadAll(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  }

  // A superstar file: an EPK8 of "EMD " entries named 000NNNAA (another game's: any names, WWE 2K16's all "0001";
  // WWE 2K17's an HSPC of SHDCs, names hashed).
  static bool IsSuperstarFile(const Bytes &b, std::vector<std::string> *attires, std::string *why,
                              bool any_name = false) {
    svrfmt::Archive a;
    if (!svrfmt::ArchiveOpen(b, a, why))
      return false;
    if (any_name && a.root.kind == svrfmt::ArcKind::Hspc) {
      for (const auto &k : a.root.kids) {
        if (svrfmt::ArchiveKindOf(k) != "SHDC") {
          if (why)
            *why = "not a superstar file (chNNN.pac)";
          return false;
        }
        if (attires)
          attires->push_back("2K17");
      }
      return !a.root.kids.empty();
    }
    for (const auto &k : a.root.kids) {
      if (k.group != "EMD " || (k.name.size() != 8 && !any_name)) {
        if (why)
          *why = "not a superstar file (chNNN.pac)";
        return false;
      }
      if (attires)
        attires->push_back(k.name);
    }
    return !a.root.kids.empty();
  }

  void LoadOther(bool fr, const fs::path &p) {
    other_path_ = p;
    other_ = ReadAll(p);
    std::string why;
    if (!IsSuperstarFile(other_, nullptr, &why)) {
      other_.clear();
      note_ok_ = false;
      note_ = (fr ? "Fichier refusé : " : "File refused: ") + why;
    } else {
      note_ok_ = true;
      note_ = fr ? "Fichier chargé." : "File loaded.";
      bool fits = true;
      if (const std::string n = model_fit::FitFile(other_, fr, fits); !n.empty())
        note_ += "\n" + n;
      note_ok_ = fits;
      if (!fits)
        other_.clear();
    }
    SetModel(other_);
  }

  void LoadSvr(bool fr, const fs::path &p) {
    from_disc_ = false;
    const std::string stem = pathutil::Utf8(p.stem());
    const int number = stem.size() > 2 && _strnicmp(stem.c_str(), "ch", 2) == 0 && isdigit(stem[2]) ? atoi(stem.c_str() + 2)
                                                                                                    : -1;
    LoadSvrBytes(fr, p, ReadAll(p), number,
                 [&](const char *rel) { return ReadAll(p.parent_path().parent_path() / rel); });  // (pac\ch\..)
    if (look_ == 2 && number >= 0) {
      char movie[16];
      snprintf(movie, sizeof(movie), "%03d.bik", number);
      std::error_code ec;
      const fs::path m = p.parent_path().parent_path().parent_path() / "movies" / "titantron" / movie;
      SetSvrMovie(fs::exists(m, ec) ? m : fs::path());
    }
  }

  // A superstar of the game chosen (SvR 2011 or WWE '13) from My game discs.
  void LoadFromDisc(bool fr, int number) {
    theme_ = {};
    themes_.clear();
    theme_pick_ = 0;
    theme_source::Find(game_disc_, game_title_, number, theme_, &themes_);  // (its theme, if its game is one read)
    // (SvR 2008 and 2007: chNN.pac, movies NN.bik)
    const bool svr08 = look_ == 2 && (game_title_ == 0x5451080B || game_title_ == 0x545107E0);
    char rel[64];
    snprintf(rel, sizeof(rel), svr08 ? "pac/ch/ch%02d.pac" : "pac/ch/ch%03d.pac", number);
    if (const auto f = disc_files_.find(number); f != disc_files_.end())  // (its file as listed: a DLC's own name)
      snprintf(rel, sizeof(rel), "pac/ch/%s", f->second.c_str());
    Bytes file;
    if (!game_disc_.Read(rel, file)) {
      note_ok_ = false;
      note_ = (fr ? "Lecture impossible : " : "Could not read: ") + std::string(rel);
      return;
    }
    disc_pick_ = number;
    from_disc_ = true;
    LoadSvrBytes(fr, game_path_ / rel, std::move(file), number, [&](const char *in_pac) {
      Bytes b;
      game_disc_.Read(std::string("pac/") + in_pac, b);
      return b;
    });
    if (look_ == 2) {
      char movie[16];
      snprintf(movie, sizeof(movie), svr08 ? "%02d.bik" : "%03d.bik", number);
      // (its own copy: "game_NNN.bik" is the base's too, written over when the base has the same number, CM Punk:
      // the mod got WWE '12's video, 2026-10-26)
      Bytes bik;
      fs::path copy;
      if (game_disc_.Read(std::string("movies/titantron/") + movie, bik)) {
        copy = media::TempDir() / (std::string("svr_") + movie);
        std::ofstream(copy, std::ios::binary).write(reinterpret_cast<const char *>(bik.data()), std::streamsize(bik.size()));
      }
      SetSvrMovie(copy);
    }
    // its 2K movie: 2K15-2K17's ent_NNNN_<attire>_<n>.bk2 (KB2i), 2K14's NNN.bik2 (KB2f), both read by our own Bink 2
    // reader (bink2.h), and WWE '13's NNN.bik2 (KB2d, read since 2026-11-01). A WWE '13 superstar without one takes the
    // same number's movie from the player's 2K games (2K16 and 2K17 have Mankind's, ent_0246_0_0.bk2), newest first.
    twok_movie_file_.clear();
    twok_mini_file_.clear();
    twok_movies_.clear();
    twok_minis_.clear();
    twok_movie_ = false;
    twok_movie_game_ = 0;
    const auto movies_of = [&](const disc::GameDisc &g, uint32_t title) {
      std::vector<std::string> out;
      char prefix[16];
      snprintf(prefix, sizeof(prefix), title == 0x545408B2 || title == 0x545108B4 ? "%03d." : "ent_%04d_", number);
      auto files = g.List("movies/titantron");
      std::sort(files.begin(), files.end());
      for (const auto &f : files)
        if (_strnicmp(f.c_str(), prefix, strlen(prefix)) == 0 && f.size() > 5 &&
            (_stricmp(f.c_str() + f.size() - 4, ".bk2") == 0 || _stricmp(f.c_str() + f.size() - 5, ".bik2") == 0))
          out.push_back(f);
      return out;
    };
    const bool twok = game_title_ == 0x545408B2 || game_title_ == 0x545408B6 || game_title_ == 0x315A07D2 ||
                      game_title_ == 0x545408BA;
    if (look_ == 3 && (twok || game_title_ == 0x545108B4)) {
      twok_movies_ = movies_of(game_disc_, game_title_);
      // (2K15-2K17: its profile names its video, CHAR / PRO u32 at +580 (2K15) / +592 (2K16, 2K17, PRO by index) =
      // (kind x 1000 + number) x 100 + variant, kind 1 a team's: 2K15 Seth Rollins 100700 = tag_0007_0_0.bk2, The
      // Shield's; its own first)
      if (game_title_ == 0x545408B6 || game_title_ == 0x315A07D2 || game_title_ == 0x545408BA) {
        const auto pro = theme_source::detail::Records(game_disc_, "PRO");
        Bytes rec;
        if (game_title_ == 0x545408B6) {
          if (const auto it = pro.find(uint32_t(number)); it != pro.end())
            rec = it->second;
        } else {
          for (const auto &[i, d] : theme_source::detail::Records(game_disc_, "DAT"))
            if (d.size() > 5 && (d[4] | d[5] << 8) == number && pro.count(i))
              rec = pro.at(i);
        }
        const size_t at = game_title_ == 0x545408B6 ? 580 : 592;
        if (rec.size() >= at + 4) {
          const uint32_t v = rec[at] | rec[at + 1] << 8 | rec[at + 2] << 16 | uint32_t(rec[at + 3]) << 24;
          const uint32_t id = v / 100, kind = id / 1000;
          char f[40];
          snprintf(f, sizeof(f), "%s_%04u_%u_0.bk2", kind == 1 ? "tag" : "ent", id % 1000, v % 100);
          for (const auto &x : game_disc_.List("movies/titantron"))
            if (v && _stricmp(x.c_str(), f) == 0 && std::find(twok_movies_.begin(), twok_movies_.end(), x) == twok_movies_.end())
              twok_movies_.insert(twok_movies_.begin(), x);
        }
      }
      if (!twok_movies_.empty())
        twok_movie_game_ = game_title_;
      // (none in its game: the same number's in the player's other games, newest first; 2K15 Seth Rollins has none)
      for (uint32_t t : {0x545408BAu, 0x315A07D2u, 0x545408B6u, 0x545408B2u})
        if (t != game_title_ && twok_movies_.empty() && discs_ && !discs_->PathOf(t).empty() &&
            twok_disc_.OpenPath(discs_->PathOf(t))) {
          twok_movies_ = movies_of(twok_disc_, t);
          if (!twok_movies_.empty()) {
            twok_movie_game_ = t;
            break;
          }
        }
    }
    if (!twok_movies_.empty())
      twok_movie_file_ = twok_movies_[0];
    if (twok_movie_game_ && twok_movie_game_ != 0x545408B2 && twok_movie_game_ != 0x545108B4) {
      const disc::GameDisc &from = twok_movie_game_ == game_title_ ? game_disc_ : twok_disc_;
      // its minitrons: pac\mov\ss_mini\NNNNvv.pac
      char mini[8];
      snprintf(mini, sizeof(mini), "%04d", number);
      auto minis = from.List("pac/mov/ss_mini");
      std::sort(minis.begin(), minis.end());
      for (const auto &f : minis)
        if (f.size() == 10 && f.compare(0, 4, mini) == 0 && _stricmp(f.c_str() + 6, ".pac") == 0)
          twok_minis_.push_back(f);
    } else if (twok_movie_game_ == 0x545408B2) {
      // 2K14: its minitron is evtmov.pac's MVSB/M<number>, 256 x 128 (Antonio Cesaro's name and logo; his titantron's
      // own minitron strip is black: none showed, a player's report 2026-11-07). WWE '13's MVSB is a real ribbon.
      const disc::GameDisc &from = twok_movie_game_ == game_title_ ? game_disc_ : twok_disc_;
      if (!entrance_screens::Versions(from, twok_movie_game_, true, number, true).empty())
        twok_minis_.push_back(kEvtmovMini + std::to_string(number % 1000));
    }
    FindScreens(number);
  }

  // Its ribbon and wall in its game and the same number's in the player's 2K games (2K14
  // Ultimate Warrior has none, 2K15 has his), all in one list, its own game's first; picked when found.
  void FindScreens(int number) {
    ribbon_.Reset();
    wall_.Reset();
    if (look_ != 3)
      return;
    std::set<uint32_t> seen;
    for (uint32_t t : {game_title_, 0x545408BAu, 0x315A07D2u, 0x545408B6u, 0x545408B2u}) {
      if (!seen.insert(t).second)
        continue;  // (its own game, already)
      disc::GameDisc other;
      const disc::GameDisc *g = t == game_title_ ? &game_disc_ : nullptr;
      if (!g && discs_ && !discs_->PathOf(t).empty() && other.OpenPath(discs_->PathOf(t)))
        g = &other;
      if (!g)
        continue;
      ribbon_.Offer(entrance_screens::Versions(*g, t, true, number), GameName(t), true);
      wall_.Offer(entrance_screens::Versions(*g, t, false, number), GameName(t), true);
    }
  }


  // The superstars of the game chosen: its pac/ch/chNNN.pac files, named from its pac/ch/chEtc.pac (the CHAR / DAT
  // records: SvR 2011 264 bytes, id at +36 and name at +38; WWE '12 290 bytes, +44 / +46; WWE '13 324 bytes, +56 /
  // +58), else "chNNN" (star_port::ListGame).
  void ListDisc(uint32_t title) {
    disc_pick_ = -1;
    game_title_ = title;
    star_port::ListGame(discs_, disc12_, title, game_path_, game_disc_, disc_list_, disc_files_);
  }

  // A pac of the superstar's game, every copy: the disc's, then its DLC's (a newer one, its own "<name>_dlcNN.pac":
  // SvR 2011 / WWE '13 / 2K14 DLC_HD_dlc02.pac, 2K15-2K17 dlc_hd_dlc20.pac). From a file: that game folder's one.
  std::vector<Bytes> PacCopies(const char *in_pac, const std::function<Bytes(const char *)> &read_pac) const {
    if (from_disc_)
      return strings2k::WithDlc(game_disc_, std::string("pac/") + in_pac);
    std::vector<Bytes> one;
    one.push_back(read_pac(in_pac));
    return one;
  }

  void LoadSvrBytes(bool fr, const fs::path &p, Bytes file, int number,
                    const std::function<Bytes(const char *)> &read_pac) {  // (a file of its game's pac folder)
    svr_path_ = p;
    svr_file_ = std::move(file);
    SetSvrMovie({});
    svr_attires_.clear();
    svr_attire_ = 0;
    entrance_pick_ = -1;
    std::string why;
    if (!IsSuperstarFile(svr_file_, &svr_attires_, &why, true)) {
      svr_attires_.clear();
      note_ok_ = false;
      note_ = (fr ? "Fichier refusé : " : "File refused: ") + why;
    } else {
      note_.clear();
    }
    // Its portraits, SSFA/SSFB/SSFC "NNNN" as WWE '12's (DXT5, no mips; HD 512 x 512, 512 x 512, 256 x 256).
    for (auto &hd : portraits_)
      for (auto &b : hd)
        b.clear();
    face_ = {};
    keep_portraits_ = true;
    drawn_portrait_ = false;
    custom_portrait_.clear();
    if (svr_attires_.empty())
      return;  // (the refusal stays shown)
    if (look_ == 2 && number >= 0)
      SvrPortraits(fr, number, read_pac);
    // WWE '13: its game's pac\menu\menuHD.pac / menuSD.pac (the same pictures as WWE '12's).
    if (look_ == 3 && number >= 0 && Look3Portraits(number, read_pac)) {
      note_ok_ = true;
      note_ = fr ? "Ses portraits viendront avec lui." : "Its portraits come with it.";
    }
    if (!portraits_[1][0].empty())
      face_ = arena_page::MakeThumb(device_, portraits_[1][0]);
    OwnMoves(number);
    OwnRatings(number);
  }

  // Its ratings, size, gender and abilities in its game (ratings_import.h; experimental in 1.1, 2026-11-06): its own
  // when found and believable, else the base's; the page says where they come from, to check.
  void OwnRatings(int number) {
    const uint32_t game = look_ == 2 ? svr_game_ : star_game_;
    const int from = int(game % 100000) * 1000 + number;
    if (number < 0 || !discs_ || ratings_from_ == from)
      return;
    disc::GameDisc src;
    const fs::path p = discs_->PathOf(game);
    if (p.empty() || !src.OpenPath(p))
      return;
    std::vector<int> known;
    for (const auto &x : kAbilities)
      known.push_back(x.id);
    const ratings_import::Result r = ratings_import::Read(src, game, number, known);
    if (!r.found)
      return;
    ratings_from_ = from;
    ratings_game_ = game;
    ratings_took_ = 0;
    game_gender_ = -1;
    if (!r.attributes.empty()) {
      attributes_ = r.attributes;
      own_attributes_ = true;
      ratings_took_ |= 1;
    }
    if (r.size) {
      size_ = r.size;
      own_size_ = true;
      ratings_took_ |= 2;
    }
    if (r.gender >= 0) {
      gender_ = r.gender;
      game_gender_ = r.gender;
      ratings_took_ |= 4;
    }
    if (!r.abilities.empty()) {
      abilities_ = r.abilities;
      own_abilities_ = true;
      ratings_took_ |= 8;
    }
  }

  // WWE '13's / a 2K game's portraits of superstar `number` into portraits_: its game's pac\menu\menuHD.pac /
  // menuSD.pac (the same pictures as WWE '12's), else the 2K games' (Portraits2K). How many found.
  int Look3Portraits(int number, const std::function<Bytes(const char *)> &read_pac) {
    {
      char name[8];
      snprintf(name, sizeof(name), "%04d", number);
      int found = 0;
      // (a DLC superstar's: DLC_HD.pac / DLC_HD_dlcNN.pac, the same pictures)
      for (int hd = 0; hd < 2; ++hd)
        for (const char *pac : {hd ? "menu/menuHD.pac" : "menu/menuSD.pac", hd ? "DLC_HD.pac" : "DLC_SD.pac"})
          for (auto &copy : PacCopies(pac, read_pac)) {
            svrfmt::Archive m;
            if (!svrfmt::ArchiveOpen(copy, m, nullptr))
              continue;
            for (const auto &k : m.root.kids)
              if (k.name == name && k.group.size() == 4 && k.group.compare(0, 3, "SSF") == 0 && k.group[3] >= 'A' &&
                  k.group[3] <= 'C' && portraits_[hd][k.group[3] - 'A'].empty()) {
                portraits_[hd][k.group[3] - 'A'] = svrfmt::ArchiveData(k);
                ++found;
              }
          }
      if (!found)
        found = Portraits2K(number, read_pac);
      return found;
    }
  }

 public:
  // Superstar `number`'s portraits in game `title` of My game discs, as this page takes them ([SD / HD][SSFA, SSFB,
  // SSFC], WWE '12's DDS). False if none (the Superstars page's attire renders).
  bool PortraitsFor(uint32_t title, int number, Bytes out[2][3]) {
    ListDisc(title);
    if (game_path_.empty())
      return false;
    from_disc_ = true;
    look_ = star_port::Svr(title) ? 2 : 3;
    svr_path_ = game_path_ / "pac" / "ch" / "x";  // (Portraits2K's key: the game folder)
    for (auto &hd : portraits_)
      for (auto &b : hd)
        b.clear();
    const auto read_pac = [&](const char *in_pac) {
      Bytes b;
      game_disc_.Read(std::string("pac/") + in_pac, b);
      return b;
    };
    if (look_ == 2)
      SvrPortraits(false, number, read_pac);
    else
      Look3Portraits(number, read_pac);
    for (int hd = 0; hd < 2; ++hd)
      for (int k = 0; k < 3; ++k)
        out[hd][k] = portraits_[hd][k];
    return !out[1][1].empty();
  }

 private:

  // Its moves in its game (SvR 2011, WWE '13; the 2K games' aren't read yet) in WWE '12's slots (moveset_port.h), from
  // that game in My game discs; its entrance, victory scene and their objects (star_port::Collect).
  void OwnMoves(int number) {
    own_moves_ = {};
    own_moves_why_.clear();
    own_moves_game_ = look_ == 2 ? svr_game_ : star_game_;
    if ((look_ != 2 && look_ != 3) || number < 0 || !disc12_ || !discs_)
      return;
    std::string name;  // (its name in its game: the 2K16 / 2K17 entrance is found by it)
    for (const auto &[n, nm] : disc_list_)
      if (n == number)
        name = nm;
    star_port::Parts parts;
    star_port::Collect(*disc12_, *discs_, own_moves_game_, number, name, base_ >= 0 ? stars_[size_t(base_)].id : -1,
                       music12_, parts);
    own_moves_ = std::move(parts.moves);
    own_moves_why_ = std::move(parts.moves_why);
    if (!parts.opened)
      return;
    own_new_moves_ = std::move(parts.new_moves);
    own_entrance_ = std::move(parts.entrance);
    own_entrance_number_ = parts.entrance_number;
    own_entrance_one_take_ = parts.one_take;
    own_victory_ = std::move(parts.victory);
    own_objects_ = std::move(parts.objects);
    own_hidden_people_ = parts.hidden_people;
    // (its champion's entrance: star_port::ChampChoice works on a Parts)
    champ_parts_ = {};
    champ_parts_.champ = std::move(parts.champ);
    champ_parts_.champ_number = parts.champ_number;
    champ_parts_.champ_from = parts.champ_from;
    champ_parts_.champ_name = parts.champ_name;
    champ_parts_.entrance_number = parts.entrance_number;
    champ_.Reset();
  }

  // Step 2's part: its own WWE '13 / 2K14 entrance.
  void DrawOwnEntrance(bool fr) {
    if (look_ == 5 && ps2_entrance_.valid())
      ImGui::TextDisabled("%s", fr ? "Lecture de son entrée sur le disque PS2..." : "Reading its entrance on the PS2 disc...");
    else if (look_ == 5 && ps2_pick_ >= 0 && own_entrance_.empty())
      ImGui::TextDisabled(fr ? "(son entrée de %s ne peut pas être reprise : celle choisie ci-dessus)"
                             : "(its %s entrance can't be taken: the one chosen above)", GameName(ps2_game_));
    if (own_entrance_.empty())
      return;
    char label[200];
    snprintf(label, sizeof(label),
             fr ? "Sa propre entrée de %s (n° %d, %d variantes ; essai)"
                : "Its own %s entrance (no. %d, %d variants; a test)",
             GameName(own_moves_game_), look_ == 5 ? ps2_entrance_no_ : own_entrance_number_,
             int(std::count_if(own_entrance_.begin(), own_entrance_.end(), [](const auto &p) { return p.kind == "EVP"; })));
    ImGui::Checkbox(label, look_ == 5 ? &use_ps2_entrance_ : &use_own_entrance_);
    ImGui::SameLine();
    if (ImGui::SmallButton(fr ? "Regarder l'entrée" : "Watch the entrance") && disc12_) {
      // (entrance_preview.h: on the base superstar's model, another one can be picked there)
      std::vector<entrance_preview::Star> stars;
      for (const auto &st : stars_)
        if (st.dlc.empty())
          stars.push_back({st.id, st.name});
      // (its own titantron, wall and ribbon from its game; the titantron: the 2K movie picked on the page)
      entrance_preview::Sources screens =
          look_ == 5 ? entrance_preview::Sources{} : entrance_preview::FromGame(game_disc_, game_title_, disc_pick_);
      if (look_ != 5 && !twok_movie_file_.empty()) {
        const disc::GameDisc &g = twok_movie_game_ == game_title_ ? game_disc_ : twok_disc_;
        Bytes movie;
        if (g.Read("movies/titantron/" + twok_movie_file_, movie))
          screens.titan = {std::move(movie), 0, twok_movie_game_ == 0x545408B2 ? entrance_preview::kTitanPart : 256,
                           twok_movie_file_},
          screens.titan_2k = twok_movie_game_ != 0x545108B4;
      }
      watch_.Open(device_, *disc12_, own_entrance_, own_entrance_number_,
                  std::string(name_[0] ? name_ : "?") + " (" + GameName(own_moves_game_) + ")",
                  base_ >= 0 ? stars_[size_t(base_)].id : (stars.empty() ? 0 : stars[0].id), stars, theme_, Vgmstream(),
                  screens);
    }
    if (disc12_ && discs_ && look_ != 5)  // (its champion's entrance: its game's, or one picked)
      champ_.Draw(fr, *disc12_, *discs_, own_moves_game_, base_ >= 0 ? stars_[size_t(base_)].id : -1, music12_, champ_parts_);
    if (own_entrance_one_take_)
      ImGui::TextDisabled("%s", fr ? "(entrée de 2K15 d'un seul tenant : sortie de l'intro cachée de WWE '12, avec la foule et l'annonceur)"
                                   : "(a 2K15 entrance in one piece: moved out of WWE '12's hidden intro, with the crowd and the ring announcer)");
    if (own_hidden_people_ > 0)  // (star_port::Parts::hidden_people: 2K17 Goldberg's 7 security men)
      ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f),
                         fr ? "(%d personne(s) de cette entrée (sécurité, amis...) ne seront pas montrées : WWE '12 ne sait pas les placer)"
                            : "(%d person(s) of this entrance (security, friends...) won't be shown: WWE '12 can't place them)",
                         own_hidden_people_);
  }

  // Step 2's part: its own WWE '13 / 2K14 victory scene.
  void DrawOwnVictory(bool fr) {
    if (own_victory_.empty())
      return;
    char label[160];
    snprintf(label, sizeof(label), fr ? "Sa propre scène de victoire de %s (n° %d ; essai)" : "Its own %s victory scene (no. %d; a test)",
             GameName(own_moves_game_), own_victory_[0].number);
    ImGui::Checkbox(label, &use_own_victory_);
  }

  // Step 2's part: its own theme from its game (theme_source.h), made PCM with the player's vgmstream.
  void DrawOwnTheme(bool fr) {
    if (theme_.stream.empty() || (look_ != 2 && look_ != 3 && look_ != 5))
      return;
    const bool tool = !Vgmstream().empty();
    char label[200];
    snprintf(label, sizeof(label), fr ? "Sa propre musique d'entrée de %s (%s)" : "Its own entrance theme from %s (%s)",
             GameName(look_ == 5 ? ps2_game_ : look_ == 2 ? svr_game_ : game_title_), theme_.what.c_str());
    ImGui::BeginDisabled(!tool);
    bool on = use_theme_ && tool;
    if (ImGui::Checkbox(label, &on))
      use_theme_ = on;
    // (more than one: its profile's and its number's, which may differ: WWE '13 Mankind's profile plays Mick Foley's)
    if (themes_.size() > 1) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(320);
      if (ImGui::BeginCombo("##theme_pick", themes_[size_t(theme_pick_)].what.c_str())) {
        for (int i = 0; i < int(themes_.size()); ++i) {
          const std::string item = themes_[size_t(i)].what + (i == 0 ? (fr ? "  (celle de sa fiche)" : "  (its profile's)")
                                                                     : (fr ? "  (une autre trouvée pour lui)" : "  (another one found for it)"));
          if (ImGui::Selectable(item.c_str(), i == theme_pick_)) {
            theme_pick_ = i;
            theme_ = themes_[size_t(i)];
          }
        }
        ImGui::EndCombo();
      }
    }
    ImGui::EndDisabled();
    if (!tool)
      ImGui::TextDisabled("%s", fr ? "(vgmstream manque : il est livré avec le Mod Maker, dans le dossier vgmstream à côté de lui ; "
                                     "le remettre depuis le zip de la version)"
                                   : "(vgmstream is missing: it comes with the Mod Maker, in the vgmstream folder beside it; "
                                     "put it back from the release zip)");
  }
  fs::path Vgmstream() const { return star_port::Vgmstream(discs_); }

  // Step 2's part: its own moves, slot by slot.
  void DrawOwnMoves(bool fr) {
    if (own_moves_.rows.empty())
      return;
    ImGui::Dummy(ImVec2(0, 6));
    char label[200];
    snprintf(label, sizeof(label),
             fr ? "Ses propres prises de %s (les cases sans équivalent gardent celle de la base)"
                : "Its own moves from %s (the slots without a match keep the base's)",
             own_moves_game_ == 0x5451085D ? "SvR 2011" : GameName(own_moves_game_));
    ImGui::Checkbox(label, &use_own_moves_);
    if (use_own_moves_) {
      ImGui::Indent(24);
      star_port::DrawMovesTable(fr, own_moves_, own_moves_game_, "base", "base", use_added_moves_);
      star_port::DrawAddedMovesChoice(fr, use_added_moves_, own_new_moves_.size());
      ImGui::Unindent(24);
    }
  }

  // WWE 2K15 / 2K16: pac\menu\menuHD2.pac, SFAG / SFBG / SFCG "NNNN" (2K16: no SFBG, SFAG again), TGA 512 x 512,
  // 512 x 512, 256 x 256 framed as WWE '12's; made into WWE '12's DDS (DXT5, no mips; SD SSFA / SSFB 512 x 256).
  // WWE 2K17: pac\menu\SSFaceHD.pac, its portraits matched with the superstars by their icons (faces2k.h): two
  // series in the same order (SSFA-like, SSFB-like), SSFC made from the first. (2K14 has WWE '12's SSFA-C.) The pac
  // (~70 MB) is kept, and 2K17's matching.
  int Portraits2K(int number, const std::function<Bytes(const char *)> &read_pac) {
    const std::string key = media::Utf8(svr_path_.parent_path().parent_path().wstring());
    if (key != menu2_of_) {
      menu2_of_ = key;
      menu2_ = {};
      faces17_.clear();
      if (!svrfmt::ArchiveOpen(read_pac("menu/menuHD2.pac"), menu2_, nullptr) &&
          svrfmt::ArchiveOpen(read_pac("menu/SSFaceHD.pac"), menu2_, nullptr))
        faces17_ = faces2k::Match2K17(menu2_, 80, 80);  // (each icon on a portrait; the player checks it, step 1)
    }
    if (!faces17_.empty()) {
      const auto it = faces17_.find(number);
      const auto all = faces2k::Portraits2K17(menu2_);
      const size_t half = all.size() / 2;
      svrfmt::Image a, b;
      if (it != faces17_.end() && it->second + half < all.size() &&
          faces2k::Tga(svrfmt::ArchiveData(*all[it->second]), a) &&
          faces2k::Tga(svrfmt::ArchiveData(*all[it->second + half]), b)) {
      const svrfmt::Image *pic[3] = {&a, &b, &a};
      const int size[2][3][2] = {{{512, 256}, {512, 256}, {256, 256}}, {{512, 512}, {512, 512}, {256, 256}}};
      for (int hd = 0; hd < 2; ++hd)
        for (int k = 0; k < 3; ++k)
          portraits_[hd][k] = svrfmt::DdsEncode(svrfmt::Resize(*pic[k], size[hd][k][0], size[hd][k][1]),
                                                svrfmt::DxtFormat::kDxt5, false);
      return 6;
      }  // (else a DLC superstar's, below)
    }
    char name[8];
    snprintf(name, sizeof(name), "%04d", number);
    svrfmt::Image pic[3];
    const auto look = [&](const svrfmt::Archive &a) {
      for (const auto &k : a.root.kids)
        if (k.name == name && k.group.size() == 4 && k.group[0] == 'S' && k.group[1] == 'F' && k.group[3] == 'G' &&
            k.group[2] >= 'A' && k.group[2] <= 'C' && pic[k.group[2] - 'A'].w == 0)
          faces2k::Tga(svrfmt::ArchiveData(k), pic[k.group[2] - 'A']);
    };
    look(menu2_);
    if (pic[0].w == 0)  // (a DLC superstar's: dlc_hd_dlcNN.pac, the same SFAG / SFCG pictures)
      for (auto &copy : PacCopies("dlc_hd.pac", read_pac)) {
        svrfmt::Archive a;
        if (svrfmt::ArchiveOpen(copy, a, nullptr))
          look(a);
      }
    if (pic[1].w == 0)
      pic[1] = pic[0];
    if (pic[0].w == 0 || pic[2].w == 0)
      return 0;
    const int size[2][3][2] = {{{512, 256}, {512, 256}, {256, 256}}, {{512, 512}, {512, 512}, {256, 256}}};
    for (int hd = 0; hd < 2; ++hd)
      for (int k = 0; k < 3; ++k)
        portraits_[hd][k] = svrfmt::DdsEncode(svrfmt::Resize(pic[k], size[hd][k][0], size[hd][k][1]),
                                              svrfmt::DxtFormat::kDxt5, false);
    return 6;
  }


  // A SvR 2011 superstar's portraits: pac\DLC_HD.pac / DLC_SD.pac, SSFA/SSFB/SSFC "NNNN", WWE '12's pictures but for
  // SD's SSFA / SSFB (SvR 256 x 512, WWE '12 512 x 256, the HD picture squeezed): those made from the HD ones.
  // A SvR 2011 portrait framed as WWE '12's (a bust, the head's top near the top edge). SvR's show the superstar
  // smaller, down to the knees, and stored for SvR's frame: shown in WWE '12's they came out ~1.25 times too wide
  // (CM Punk next to Drew McIntyre, 2026-10-26). Scaled 1.45 high and 0.92 wide (1.16 wide: his face still ~1.25
  // times Chavo Guerrero's, same height, 2026-10-26), the head's top 12 pixels from the top
  // (at 512), centred on the shoulders (a row a fifth of the way down the figure); the legs go past the bottom edge.
  // Now the same scale both ways (2026-11-03: the 1.45 / 0.92 stretch made them thin, the user wanted better): SvR's
  // renders are the superstar's true shape shown square (SvR 2009's 256 x 512 stretched back), only framed down to the
  // knees. The scale per game makes Cena's head the size of WWE '12's own Cena's: 2011 1.30, 2010 1.40, 2009 1.15,
  // 2008 1.45, 2007 1.30.
  static double ReframeScale(uint32_t game) {
    switch (game) {
      case 0x54510844: return 1.40;  // SvR 2010
      case 0x54510826: return 1.15;  // SvR 2009
      case 0x54510838: return 1.15;  // Legends of WrestleMania (SvR 2009's renders; not measured)
      case 0x5451080B: return 1.45;  // SvR 2008
      default: return 1.30;          // SvR 2011, 2007
    }
  }
  static svrfmt::Image Reframe(const svrfmt::Image &img, double k) {
    if (img.w <= 0 || img.h <= 0)
      return img;
    auto solid = [&](int x, int y) { return img.rgba[(size_t(y) * img.w + x) * 4 + 3] > 128; };
    int top = -1;
    for (int y = 0; y < img.h && top < 0; ++y)
      for (int x = 0; x < img.w; ++x)
        if (solid(x, y)) {
          top = y;
          break;
        }
    if (top < 0)
      return img;
    const int row = std::min(img.h - 1, top + int(0.22 * (img.h - top)));
    int left = -1, right = -1;
    for (int x = 0; x < img.w; ++x)
      if (solid(x, row)) {
        if (left < 0)
          left = x;
        right = x;
      }
    const double cx = left < 0 ? img.w / 2.0 : (left + right) / 2.0;
    // (and 0.8 as wide: WWE '12 keeps its own renders narrower than life and widens them on screen, its Cena's face
    // ~0.8 the width of SvR's; at the same scale both ways they still looked "a bit stretched", 2026-11-03)
    const double ky = k, kx = k * 0.8;
    const int w = int(img.w * kx + 0.5), h = int(img.h * ky + 0.5);
    const svrfmt::Image big = svrfmt::Resize(img, w, h);
    svrfmt::Image out;
    out.w = img.w;
    out.h = img.h;
    out.rgba.assign(size_t(img.w) * img.h * 4, 0);
    const int dx = int(img.w / 2.0 - cx * kx + 0.5), dy = int(img.h * 12 / 512.0 - top * ky + 0.5);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const int ox = x + dx, oy = y + dy;
        if (ox >= 0 && oy >= 0 && ox < out.w && oy < out.h)
          memcpy(&out.rgba[(size_t(oy) * out.w + ox) * 4], &big.rgba[(size_t(y) * w + x) * 4], 4);
      }
    return out;
  }

  void SvrPortraits(bool fr, int number, const std::function<Bytes(const char *)> &read_pac) {
    char name[8];
    snprintf(name, sizeof(name), "%04d", number);
    for (int hd = 0; hd < 2; ++hd)
      for (auto &copy : PacCopies(hd ? "DLC_HD.pac" : "DLC_SD.pac", read_pac)) {  // (its DLC's: DLC_HD_dlc02.pac)
        svrfmt::Archive m;
        if (!svrfmt::ArchiveOpen(copy, m, nullptr))
          continue;
        for (const auto &k : m.root.kids)
          if (k.name == name && k.group.size() == 4 && k.group.compare(0, 3, "SSF") == 0 && k.group[3] >= 'A' &&
              k.group[3] <= 'C')
            portraits_[hd][k.group[3] - 'A'] = svrfmt::ArchiveData(k);
      }
    // SvR 2009 (DLC_HD.pac) and SvR 2008 (menu\menuHD.pac): MENU / SSFA-SSFC = PACH { 0: PACH { number: DDS } } (after
    // Kaiko's superstar_port.py), HD only, 2009's 256 x 512 / 256 x 512 / 256, 2008's 512 / 512 x 256 / 256: made to
    // WWE '12's HD sizes (SD's from them below; SD's SSFC is the HD one's size). SvR 2007 (menu\menuHD.pac): MENU /
    // SF2B (512, the body: SSFA and SSFB) and SF2A (256, the bust: SSFC), the same nesting.
    if (portraits_[1][0].empty())
      for (const char *pac : {"DLC_HD.pac", "menu/menuHD.pac"})
        for (auto &copy : portraits_[1][0].empty() ? PacCopies(pac, read_pac) : std::vector<Bytes>()) {  // (SvR 2009's DLC: a newer DLC_HD.pac)
          svrfmt::Archive m;
          if (!svrfmt::ArchiveOpen(copy, m, nullptr))
            continue;
          for (auto &k : m.root.kids) {
            if (k.group != "MENU" || k.name.size() != 4)
              continue;
            // (SSFA, SSFB, SSFC: 0, 1, 2. But their SSFB isn't WWE '12's framing: 2008's a 512 x 256 bust, 2009's a
            // tall 256 x 512 one, and made square they came out stretched, Johnny Nitro's and Charlie Haas's on the
            // select screen, 2026-11-03: their body render, SSFA, for both, as SvR 2007's SF2B)
            std::vector<int> to;
            if (k.name == "SSFA")
              to = {0, 1};
            else if (k.name == "SSFC")
              to = {2};
            else if (k.name == "SF2B")
              to = {0, 1};
            else if (k.name == "SF2A")
              to = {2};
            if (to.empty() || !svrfmt::ArchiveExpand(k))
              continue;
            for (auto &c : k.kids)
              if (c.id == 0 && svrfmt::ArchiveExpand(c))
                for (const auto &x : c.kids)
                  if (x.id == uint32_t(number)) {
                    svrfmt::Image img;
                    if (!svrfmt::DdsDecode(svrfmt::ArchiveData(x), img))
                      continue;
                    for (const int t : to) {
                      const int side = t == 2 ? 256 : 512;
                      const Bytes dds = svrfmt::DdsEncode(svrfmt::Resize(img, side, side), svrfmt::DxtFormat::kDxt5, false);
                      portraits_[1][t] = dds;
                      if (t == 2)
                        portraits_[0][2] = dds;
                    }
                  }
          }
        }
    for (int k = 0; k < 2; ++k) {
      portraits_[0][k].clear();
      svrfmt::Image img;
      if (portraits_[1][k].empty() || !svrfmt::DdsDecode(portraits_[1][k], img))
        continue;
      img = Reframe(img, ReframeScale(svr_game_));
      portraits_[1][k] = svrfmt::DdsEncode(img, svrfmt::DxtFormat::kDxt5, false);
      portraits_[0][k] = svrfmt::DdsEncode(svrfmt::Resize(img, 512, 256), svrfmt::DxtFormat::kDxt5, false);
    }
    // (all six, or none: the base's then)
    for (const auto &hd : portraits_)
      for (const auto &b : hd)
        if (b.empty()) {
          for (auto &h : portraits_)
            for (auto &x : h)
              x.clear();
          return;
        }
    note_ok_ = true;
    note_ = fr ? std::string("Ses portraits de ") + GameName(svr_game_) + " viendront avec lui."
               : std::string("Its ") + GameName(svr_game_) + " portraits come with it.";
  }

  // The SvR 2011 or WWE '13 attire over the base's first attire (port_svr.h, port13_star.h), made to fit that
  // attire's room.
  void PortSvr(bool fr) {
    note_.clear();
    ported_.clear();
    svrfmt::Archive s, w;
    std::string why;
    port_svr::Report rep;
    port13_star::Report rep13;
    const bool opened = svrfmt::ArchiveOpen(svr_file_, s, &why) && svrfmt::ArchiveOpen(base_file_, w, &why) &&
                        size_t(svr_attire_) < s.root.kids.size() && !w.root.kids.empty();
    if (!opened ||
        !(look_ == 3 ? port13_star::PortAttire(s.root.kids[size_t(svr_attire_)], w.root.kids[0], &rep13, &why)
                     : port_svr::PortAttire(s.root.kids[size_t(svr_attire_)], w.root.kids[0], &rep, &why,
                                            disc_ ? &hair_donor::Collision(*disc_) : nullptr))) {
      note_ok_ = false;
      note_ = (fr ? "Portage impossible : " : "Can't port it: ") + why;
      SetModel(ported_);
      return;
    }
    // (the base's own entrance outfit of that attire, kind 4, "000BBB12" -> "000BBB14", taken out: the game wore it
    // during the entrance, the ported superstar's only in the match, SvR 2008 Johnny Nitro on base John Morrison
    // with his coat, 2026-11-03; and a WWE '13 port's own outfit, added under that name, kept the base's. Without
    // an outfit of its own, a copy of the ported attire is put in its place below: the profile still says it has one)
    std::string base_outfit;
    if (const std::string a = w.root.kids[0].name; a.size() == 8) {
      std::string outfit = a;
      outfit[7] = '4';
      for (size_t i = w.root.kids.size(); i-- > 1;)
        if (w.root.kids[i].name == outfit) {
          svrfmt::ArchiveRemove(w.root, i);
          base_outfit = outfit;
        }
    }
    const size_t budget = w.root.kids[0].stored.size();  // (before Save: the base's attire as shipped)
    // Its WWE '13 entrance outfit too, if its attire has one (port13_star::AddEntranceOutfit).
    bool has_outfit = false;
    std::string outfit_why;
    const size_t kids_before = w.root.kids.size();
    if (look_ == 3 && entrance_outfit_ &&
        !port13_star::AddEntranceOutfit(s, size_t(svr_attire_), base_file_, 0, w, &has_outfit, &outfit_why))
      has_outfit = false;
    // (2K16 / 2K17: the one the player picked)
    if (look_ == 3 && entrance_outfit_ && !has_outfit && entrance_pick_ >= 0 && entrance_pick_ != svr_attire_ &&
        size_t(entrance_pick_) < s.root.kids.size() && w.root.kids[0].name.size() == 8) {
      std::string to = w.root.kids[0].name;
      to[7] = '4';
      has_outfit = true;
      if (!port13_star::AddPortedAttire(s.root.kids[size_t(entrance_pick_)], base_file_, 0, w, to, &outfit_why))
        outfit_why = outfit_why.empty() ? "can't be ported" : outfit_why;
    }
    // Its other WWE '13 attires (up to 4 in all), each with its entrance outfit: "000BBB12", "000BBB22"...
    int attires = 1;
    if (look_ == 3 && all_attires_) {
      const std::string base_name = w.root.kids[0].name;
      for (size_t i = 0; i < s.root.kids.size() && attires < 4; ++i) {
        const std::string &nm = s.root.kids[i].name;
        if (int(i) == svr_attire_ || nm.size() != 8 || nm[7] != '2')
          continue;
        std::string to = base_name, e;
        to[6] = char('0' + attires);
        if (!port13_star::AddPortedAttire(s.root.kids[i], base_file_, 0, w, to, &e))
          continue;
        bool found = false;
        port13_star::AddEntranceOutfit(s, i, base_file_, 0, w, &found, &e, to);
        ++attires;
      }
    }
    attires_made_ = attires;
    fit_note_.clear();
    for (auto &k : w.root.kids) {  // (the room the game unpacks a model in: model_fit.h)
      bool fits = true;
      const std::string n = model_fit::FitAttire(k, fr, fits);
      if (!n.empty())
        fit_note_ += (fit_note_.empty() ? "" : "\n") + n;
      if (!fits) {
        note_ok_ = false;
        note_ = fit_note_;
        SetModel(ported_);
        return;
      }
    }
    if (!base_outfit.empty() && std::none_of(w.root.kids.begin(), w.root.kids.end(),
                                             [&](const auto &k) { return k.name == base_outfit; })) {
      svrfmt::ArchiveTouch(w.root);
      svrfmt::Archive again;
      std::string e;
      if (svrfmt::ArchiveOpen(svrfmt::ArchiveSave(w), again, &e))
        svrfmt::ArchiveAdd(w.root, "EMD ", base_outfit, 0, svrfmt::ArchiveData(again.root.kids[0]), &e);
    }
    const bool outfit_added = w.root.kids.size() > kids_before;
    svrfmt::ArchiveTouch(w.root);
    const Bytes out = svrfmt::ArchiveSave(w);
    arena_edit::Arena fit;
    if (!fit.Load(out, &why, 0)) {
      note_ok_ = false;
      note_ = (fr ? "Portage illisible : " : "Unreadable port: ") + why;
      return;
    }
    auto halved = fit.Fit(budget, ported_, true, true);
    for (size_t sec = kids_before; outfit_added && sec < w.root.kids.size(); ++sec) {  // (each in an attire's room)
      arena_edit::Arena fit2;
      Bytes fitted;
      if (fit2.Load(ported_, &why, int(sec))) {
        for (const auto &n : fit2.Fit(budget, fitted, true, true))
          if (std::find(halved.begin(), halved.end(), n) == halved.end())
            halved.push_back(n);
        ported_ = std::move(fitted);
      }
    }
    reduced_.clear();
    if (!halved.empty()) {
      reduced_ = fr ? "Réduites de moitié pour tenir dans la place d'une tenue :" : "Halved to fit an attire's room:";
      for (const auto &n : halved)
        reduced_ += " " + n;
      reduced_ += fr ? ".\nConseil : choisissez une base dont la tenue a plus de place (affichée sous la base)."
                     : ".\nTip: choose a base whose attire has more room (shown under the base).";
    }
    note_ok_ = true;
    char b[200];
    snprintf(b, sizeof(b), fr ? "Portée : %d maillages convertis (tenue 1 du nouveau catcheur)."
                              : "Ported: %d meshes converted (the new superstar's attire 1).",
             look_ == 3 ? rep13.meshes : rep.meshes);
    note_ = b;
    if (!fit_note_.empty())
      note_ += " " + fit_note_;
    if (attires > 1)
      note_ += fr ? " " + std::to_string(attires) + " tenues." : " " + std::to_string(attires) + " attires.";
    if (outfit_added)
      note_ += fr ? " Avec ses tenues d'entrée." : " With its entrance outfits.";
    else if (has_outfit && !outfit_why.empty())
      note_ += (fr ? " Tenue d'entrée non portée : " : " Entrance outfit not ported: ") + outfit_why;
    if (!portraits_[1][0].empty())
      note_ += look_ == 2 ? (fr ? std::string(" Ses portraits de ") + GameName(svr_game_) + " viendront avec lui."
                                : std::string(" Its ") + GameName(svr_game_) + " portraits come with it.")
                          : (fr ? " Ses portraits viendront avec lui." : " Its portraits come with it.");
    SetModel(ported_);
  }

  // ---- projects
  void SaveProject(bool fr) {
    std::wstring file;
    for (unsigned char c : std::string(name_))
      file += std::isalnum(c) ? wchar_t(c) : L'_';
    const fs::path out = media::PickSave(fr, (file.empty() ? L"superstar" : file) + L".wwe12proj");
    if (out.empty())
      return;
    auto u8 = [](const fs::path &p) { return media::Utf8(p.wstring()); };
    std::string t = "kind=new_superstar\nlook=" + std::to_string(look_) + "\nstar_game=" + std::to_string(star_game_) +
                    "\nsvr_game=" + std::to_string(svr_game_) +
                    "\nbase=" + std::to_string(base_ >= 0 ? stars_[size_t(base_)].id : 0) + "\nchosen=" + (chosen_ ? "1" : "0") +
                    "\nname=" + name_ + "\nauthor=" + author_ + "\nversion=" + version_ + "\nother=" + u8(other_path_) + "\nsvr=" + u8(svr_path_) +
                    "\ndisc_pick=" + std::to_string(disc_pick_) + "\nsvr_attire=" + std::to_string(svr_attire_) +
                    "\nfbx=" + u8(fbx_path_) + "\nfbx_budget=" + std::to_string(fbx_budget_) + "\nps2_game=" +
                    std::to_string(ps2_game_) + "\nps2_star=" +
                    (ps2_load_ && ps2_load_->done && ps2_pick_ >= 0 && ps2_pick_ < int(ps2_load_->roster.size())
                         ? ps2_load_->roster[size_t(ps2_pick_)].name
                         : std::string()) +
                    "\nps2_attire=" + std::to_string(ps2_attire_) +
                    "\nk19_star=" + std::to_string(k19_pick_ >= 0 && k19_pick_ < int(k19_roster_.size()) ? k19_roster_[size_t(k19_pick_)].number : 0) +
                    "\nk19_attire=" + std::to_string(k19_attire_) + "\nk19_budget=" + std::to_string(k19_budget_) + "\nportrait=" +
                    u8(custom_portrait_) + "\ncut_background=" + (cut_background_ ? "1" : "0") + "\nkeep_portraits=" + (keep_portraits_ ? "1" : "0") + "\nas_attire=" +
                    (as_attire_ ? "1" : "0") + "\nattire_entry=" + attire_entry_ + "\nown_moves=" + (use_own_moves_ ? "1" : "0") + "\nadded_moves=" + (use_added_moves_ ? "1" : "0") + "\ngender=" + std::to_string(gender_) + "\nbrand=" + std::to_string(brand_) + "\nentrance=" + std::to_string(entrance_ >= 0 ? stars_[size_t(entrance_)].id : 0) + AttireEntranceLines() + "\nown_attributes=" +
                    (own_attributes_ ? "1" : "0") + "\nattributes=";
    for (size_t i = 0; i < attributes_.size(); ++i)
      t += std::to_string(attributes_[i]) + (i + 1 < attributes_.size() ? "," : "");
    t += "\nown_size=" + std::string(own_size_ ? "1" : "0") + "\nsize=" + std::to_string(size_) +
         "\nown_abilities=" + (own_abilities_ ? "1" : "0") + "\nabilities=";
    for (size_t i = 0; i < abilities_.size(); ++i)
      t += std::to_string(abilities_[i]) + (i + 1 < abilities_.size() ? "," : "");
    t += "\n";
    std::ofstream(out, std::ios::binary).write(t.data(), std::streamsize(t.size()));
    project_note_ = (fr ? "Projet enregistré : " : "Project saved: ") + media::Utf8(out.filename().wstring());
  }

  void OpenProject(bool fr, const disc::GameDisc &disc) {
    const fs::path in = arena_page::PickOpen(fr, false, fr ? L"Projets (*.wwe12proj)" : L"Projects (*.wwe12proj)", L"*.wwe12proj");
    if (in.empty())
      return;
    std::ifstream f(in, std::ios::binary);
    const std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto value = [&](const char *key) {
      const std::string k = std::string("\n") + key + "=";
      const size_t at = ("\n" + t).find(k);
      if (at == std::string::npos)
        return std::string();
      const size_t from = at + k.size() - 1, end = t.find('\n', from);
      return t.substr(from, end == std::string::npos ? std::string::npos : end - from);
    };
    if (value("kind") != "new_superstar") {
      project_note_ = fr ? "Ce n'est pas un projet de nouveau catcheur." : "Not a new superstar project.";
      return;
    }
    auto path = [](const std::string &u) { return u.empty() ? fs::path() : fs::u8path(u); };
    // the base first (the look is ported over it)
    look_ = atoi(value("look").c_str());
    star_game_ = uint32_t(strtoul(value("star_game").c_str(), nullptr, 10));
    svr_game_ = value("svr_game").empty() ? 0x5451085D : uint32_t(strtoul(value("svr_game").c_str(), nullptr, 10));
    const int base_id = atoi(value("base").c_str());
    // (a base that's gone - its DLC or pack removed: the average one, and said. The page's superstar before stayed.)
    const auto based = std::find_if(stars_.begin(), stars_.end(), [&](const Star &s) { return s.id == base_id; });
    const bool base_gone = based == stars_.end();
    project_warning_.clear();
    if (!base_gone)
      base_ = int(based - stars_.begin());
    else if (default_ >= 0)
      base_ = default_;
    chosen_ = value("chosen") == "1" && !base_gone;
    base_by_player_ = chosen_;
    entrance_ = -1;
    for (int i = 0, e = atoi(value("entrance").c_str()); e > 0 && i < int(stars_.size()); ++i)
      if (stars_[size_t(i)].id == e)
        entrance_ = i;
    for (int n = 0; n < 4; ++n)
      for (int w = 0; w < 3; ++w) {
        attire_pick_[n][w] = -1;
        const int e = atoi(value(("attire" + std::to_string(n + 1) + kAttireKeys[w]).c_str()).c_str());
        for (int i = 0; e > 0 && i < int(stars_.size()); ++i)
          if (stars_[size_t(i)].id == e)
            attire_pick_[n][w] = i;
      }
    svr_attires_.clear();
    svr_file_.clear();
    OpenBase(fr, disc);
    // its look
    if (look_ == 1 && !value("other").empty()) {
      LoadOther(fr, path(value("other")));
    } else if (look_ == 2 || look_ == 3) {
      const int pick = atoi(value("disc_pick").c_str());
      const uint32_t title = look_ == 3 ? star_game_ : svr_game_;
      if (pick >= 0 && discs_) {
        ListDisc(title);
        LoadFromDisc(fr, pick);
      } else if (!value("svr").empty()) {
        LoadSvr(fr, path(value("svr")));
      }
      svr_attire_ = std::max(0, std::min(atoi(value("svr_attire").c_str()), int(svr_attires_.size()) - 1));
      if (!svr_attires_.empty())
        PortSvr(fr);
    } else if (look_ == 4 && !value("fbx").empty()) {
      fbx_path_ = path(value("fbx"));
      fbx_budget_ = std::clamp(atoi(value("fbx_budget").c_str()), 4000, 30000);
      PortFbx(fr);
    } else if (look_ == 5 && atoi(value("ps2_game").c_str()) > 0) {
      fbx_budget_ = std::clamp(atoi(value("fbx_budget").c_str()), 4000, 30000);
      OpenPs2(uint32_t(std::stoul(value("ps2_game"))), true);
      for (size_t i = 0; ps2_load_ && i < ps2_load_->roster.size(); ++i)
        if (ps2_load_->roster[i].name == value("ps2_star"))
          ps2_pick_ = int(i);
      ps2_attire_ = std::max(0, atoi(value("ps2_attire").c_str()));
      PortPs2(fr);
    } else if (look_ == 6 && atoi(value("k19_star").c_str()) > 0) {
      SetPs2Media({});
      k19_budget_ = std::clamp(atoi(value("k19_budget").c_str()), 8000, 30000);
      k19_pick_ = -1;
      if (const fs::path game = discs_ ? discs_->PathOf(twok19::kTitle) : fs::path(); !game.empty())
        ReadTwok19(game);
      for (size_t i = 0; i < k19_roster_.size(); ++i)
        if (k19_roster_[i].number == atoi(value("k19_star").c_str()))
          k19_pick_ = int(i);
      k19_attire_ = std::max(0, atoi(value("k19_attire").c_str()));
      PortTwok19(fr);
    }
    snprintf(name_, sizeof(name_), "%s", value("name").c_str());
    snprintf(author_, sizeof(author_), "%s", value("author").c_str());
    snprintf(version_, sizeof(version_), "%s", value("version").c_str());
    own_attributes_ = value("own_attributes") == "1";
    use_own_moves_ = value("own_moves") != "0";
    use_added_moves_ = value("added_moves") == "1";
    attributes_.clear();
    for (const std::string a = value("attributes"); const auto &part : [&] {
           std::vector<std::string> v;
           size_t at = 0;
           while (at < a.size()) {
             const size_t c = a.find(',', at);
             v.push_back(a.substr(at, c == std::string::npos ? std::string::npos : c - at));
             at = c == std::string::npos ? a.size() : c + 1;
           }
           return v;
         }())
      attributes_.push_back(std::clamp(atoi(part.c_str()), 0, 100));
    if (attributes_.size() != 12)
      attributes_ = base_attributes_;
    own_size_ = value("own_size") == "1";
    if (own_size_)
      size_ = std::clamp(atoi(value("size").c_str()), 3200, 5000);
    own_abilities_ = value("own_abilities") == "1";
    gender_ = value("gender").empty() ? -1 : std::clamp(atoi(value("gender").c_str()), -1, 1);
    brand_ = value("brand").empty() ? -1 : atoi(value("brand").c_str());
    if (brand_ != 0 && brand_ != 1 && brand_ != 6)
      brand_ = -1;
    if (own_abilities_) {
      abilities_.clear();
      const std::string a = value("abilities");
      for (size_t at = 0; at < a.size() && abilities_.size() < size_t(kMaxAbilities);) {
        const int id = atoi(a.c_str() + at);
        if (std::any_of(std::begin(kAbilities), std::end(kAbilities), [&](const Ability &k) { return k.id == id; }))
          abilities_.push_back(id);
        const size_t c = a.find(',', at);
        at = c == std::string::npos ? a.size() : c + 1;
      }
    }
    cut_background_ = value("cut_background") != "0";
    if (const fs::path pic = path(value("portrait")); !pic.empty()) {
      svrfmt::Image img;
      if (wic_image::Load(pic, img) && img.w > 0 && img.h > 0)
        CustomPortrait(img, pic);
    }
    keep_portraits_ = value("keep_portraits") != "0";
    as_attire_ = value("as_attire") == "1";
    attire_entry_ = value("attire_entry");
    step_ = 0;
    project_note_ = (fr ? "Projet ouvert : " : "Project opened: ") + media::Utf8(in.filename().wstring());
    if (base_gone)
      project_warning_ = fr ? "Attention : son catcheur de base (n° " + std::to_string(base_id) +
                                ") n'est plus dans le jeu. Un catcheur moyen le remplace : choisissez une base avant de créer le mod."
                          : "Warning: its base superstar (no. " + std::to_string(base_id) +
                                ") isn't in the game any more. An average one stands in: pick a base before making the mod.";
  }

  // The FBX model over the base's attire 1 (fbx_star.h), fitted into its room as a port.
  void PortFbx(bool fr) {
    note_.clear();
    ported_.clear();
    fbx_lines_.clear();
    svrfmt::Archive w;
    std::string why;
    fbx_star::Options opts;
    opts.max_vertices = fbx_budget_;
    fbx_star::Report rep;
    if (!svrfmt::ArchiveOpen(base_file_, w, &why) || w.root.kids.empty() ||
        !fbx_star::FbxToAttire(fbx_path_, w.root.kids[0], opts, rep, &why)) {
      note_ok_ = false;
      note_ = (fr ? "Import impossible : " : "Can't import it: ") + why;
      SetModel(ported_);
      return;
    }
    FinishImport(fr, w, rep);
  }

  // A PS2 disc's list of superstars, read in the background (ps2_load_); wait: here and now (a project opened).
  void OpenPs2(uint32_t title, bool wait) {
    ps2_game_ = title;
    ps2_pick_ = -1;
    ps2_attire_ = 0;
    ps2_media_of_.clear();
    SetPs2Media({});
    ported_.clear();
    fbx_lines_.clear();
    note_.clear();
    SetModel(ported_);
    auto load = std::make_shared<Ps2Load>();
    ps2_load_ = load;
    const fs::path path = discs_ ? discs_->PathOf(title) : fs::path();
    auto work = [load, path, title] {
      load->disc = std::make_unique<disc::GameDisc>();
      std::string why;
      if (path.empty() || !load->disc->OpenPath(path) || !load->game.Open(*load->disc, &why)) {
        load->why = why.empty() ? "the disc can't be read" : why;
      } else {
        load->game.Characters([&](size_t at, size_t total) { load->at = at, load->total = total; });
        load->names = ps2_star::Names(*load->disc, title);
        load->roster = ps2_star::Roster(load->game, title, load->names);
        if (load->roster.empty())
          load->why = "no superstar found on this disc";
      }
      load->done = true;
    };
    if (wait)
      work();
    else
      std::thread(work).detach();  // (the load kept alive by its shared pointer)
  }

  // What its PS2 disc has for the superstar besides its look (ps2_media.h).
  void SetPs2Media(ps2_media::Media m) {
    OwnMoves(-1);  // (and no moves, entrance or victory scene left of another game's superstar)
    own_new_moves_.clear();
    own_entrance_.clear();
    own_entrance_number_ = 0;
    own_entrance_one_take_ = false;
    own_victory_.clear();
    own_objects_.clear();
    own_hidden_people_ = 0;
    champ_parts_ = {};
    champ_.Reset();
    ps2_entrance_why_.clear();
    ps2_entrance_no_ = 0;
    theme_ = std::move(m.theme);
    themes_.clear();
    if (!theme_.stream.empty())
      themes_.push_back(theme_);
    theme_pick_ = 0;
    // (its movie taken at once, unless the player chose one of theirs)
    ps2_movie_data_ = std::move(m.movie);
    if (ps2_movie_data_.empty()) {
      if (ps2_movie_)
        movie_.StopConverting(), ps2_movie_ = own_movie_ = false;
    } else if (!own_movie_ || ps2_movie_ || twok_movie_) {
      UsePs2Movie();
    }
  }
  // Its own entrance on that disc, made WWE '12's in the background (entrance_add::Port, as Add an entrance does), under
  // a free number: the mod gives it to the superstar by itself.
  void StartPs2Entrance(int cid) {
    if (ps2_entrance_.valid())
      ps2_entrance_.get();  // (the one of the superstar chosen before)
    if (!disc12_ || !discs_)
      return;
    const disc::GameDisc *w = disc12_;
    const game_discs::Discs *d = discs_;
    const uint32_t game = ps2_game_;
    star_port::Music12 *music = &ps2_music12_;
    ps2_entrance_ = std::async(std::launch::async, [w, d, game, cid, music, load = ps2_load_] {
      std::pair<int, entrance_add::Ported> r;
      disc::GameDisc own;  // (not load->disc: the window's, read at the same time)
      if (!own.OpenPath(d->PathOf(game)))
        return r;
      r.first = ps2_media::EntranceOf(own, game, cid, load->names);
      if (r.first > 0)
        r.second = entrance_add::Port(*w, *d, game, r.first, *music);
      return r;
    });
  }
  void PollPs2Entrance(bool wait) {
    if (!ps2_entrance_.valid() || (!wait && ps2_entrance_.wait_for(std::chrono::seconds(0)) != std::future_status::ready))
      return;
    auto r = ps2_entrance_.get();
    ps2_entrance_no_ = r.first;
    ps2_entrance_why_ = r.second.why;
    if (look_ != 5 || r.second.parts.empty())
      return;
    own_moves_game_ = ps2_game_;
    own_entrance_ = std::move(r.second.parts);
    own_entrance_number_ = r.second.number;
    own_objects_ = std::move(r.second.objects);
  }
  void UsePs2Movie() {
    own_movie_ = ps2_movie_ = true;
    svr_movie_ = twok_movie_ = false;
    movie_.UseOwnPs2(ps2_movie_data_, L"star");
  }

  // The chosen PS2 superstar's attire over the base's attire 1 (ps2_star::ToSource, fbx_star::SourceToAttire).
  void PortPs2(bool fr) {
    ps2_ported_ = ps2_pick_;
    note_.clear();
    ported_.clear();
    fbx_lines_.clear();
    if (!ps2_load_ || !ps2_load_->done || ps2_pick_ < 0 || ps2_pick_ >= int(ps2_load_->roster.size()))
      return;
    const auto &s = ps2_load_->roster[size_t(ps2_pick_)];
    if (s.models.empty())
      return;
    // (its own theme, once per superstar: not for each attire or detail)
    if (const std::string of = std::to_string(ps2_game_) + " " + s.name; of != ps2_media_of_) {
      ps2_media_of_ = of;
      SetPs2Media(ps2_media::Find(*ps2_load_->disc, ps2_game_, s.cid, ps2_load_->names));
      StartPs2Entrance(s.cid);
    }
    const uint32_t model = s.models[size_t(std::clamp(ps2_attire_, 0, int(s.models.size()) - 1))];
    ps2_star::Yobj body;
    std::vector<ps2_star::Yobj> parts;
    std::map<std::string, svrfmt::Image> tex;
    fbx_star::detail::Source src;
    std::vector<std::string> warnings;
    svrfmt::Archive w;
    std::string why;
    fbx_star::Options opts;
    opts.max_vertices = fbx_budget_;
    fbx_star::Report rep;
    rep.rig = "PS2";
    rep.bones = 0;
    if (!ps2_load_->game.Model(model, body, parts, tex, &why) || 
        !ps2_star::ToSource(body, parts, tex, src, warnings, &why,
                            ps2_load_->game.OldMaterials() || ps2_game_ == 0x50320003 /* HCTP */) ||
        !svrfmt::ArchiveOpen(base_file_, w, &why) || w.root.kids.empty() ||
        !fbx_star::SourceToAttire(src, w.root.kids[0], opts, rep, &why)) {
      note_ok_ = false;
      note_ = (fr ? "Import impossible : " : "Can't import it: ") + why;
      SetModel(ported_);
      return;
    }
    rep.bones = int(src.bind.size());
    rep.textures = int(src.pictures.size());
    rep.warnings.insert(rep.warnings.begin(), warnings.begin(), warnings.end());
    // (no portraits taken from the PS2 discs: one drawn from the model, unless the player chose another)
    if (portraits_[1][0].empty() || drawn_portrait_) {
      svrfmt::Image face;
      const bool keep = !drawn_portrait_ || keep_portraits_;
      if (model_portrait::Draw(w.root.kids[0], face)) {
        SetPortraits(face);
        drawn_portrait_ = true;
        keep_portraits_ = keep;
      }
    }
    FinishImport(fr, w, rep);
  }

  // WWE 2K19's superstars, read once from its folder.
  void ReadTwok19(const fs::path &game) {
    if (k19_game_ == game)
      return;
    k19_game_ = game;
    k19_pick_ = -1;
    k19_roster_ = twok19::Roster(game);
  }

  // The chosen WWE 2K19 superstar's attire over the base's attire 1 (twok19::ToSource, fbx_star::SourceToAttire).
  void PortTwok19(bool fr) {
    k19_ported_ = k19_pick_;
    note_.clear();
    ported_.clear();
    fbx_lines_.clear();
    if (k19_pick_ < 0 || k19_pick_ >= int(k19_roster_.size())) {
      SetModel(ported_);
      return;
    }
    const auto &s = k19_roster_[size_t(k19_pick_)];
    k19_attire_ = std::clamp(k19_attire_, 0, int(s.attires.size()) - 1);
    fbx_star::detail::Source src;
    std::vector<std::string> warnings;
    svrfmt::Archive w;
    std::string why;
    fbx_star::Options opts;
    opts.max_vertices = k19_budget_;
    if (disc_)
      opts.hair_model = hair_donor::Model(*disc_);
    fbx_star::Report rep;
    rep.rig = "WWE 2K19";
    if (!twok19::ToSource(k19_game_, s.attires[size_t(k19_attire_)], src, warnings, &why) ||
        !svrfmt::ArchiveOpen(base_file_, w, &why) || w.root.kids.empty() ||
        !fbx_star::SourceToAttire(src, w.root.kids[0], opts, rep, &why)) {
      note_ok_ = false;
      note_ = (fr ? "Import impossible : " : "Can't import it: ") + why;
      SetModel(ported_);
      return;
    }
    rep.bones = int(src.bind.size());
    rep.textures = int(src.pictures.size());
    rep.warnings.insert(rep.warnings.begin(), warnings.begin(), warnings.end());
    // (its own portrait, unless the player chose another; else one drawn from the model)
    if (portraits_[1][0].empty() || drawn_portrait_) {
      svrfmt::Image face;
      if (twok19::Portrait(device_, s, face) || model_portrait::Draw(w.root.kids[0], face)) {
        const bool keep = !drawn_portrait_ || keep_portraits_;
        SetPortraits(face);
        drawn_portrait_ = true;
        keep_portraits_ = keep;
      }
    }
    FinishImport(fr, w, rep);
  }

  // An imported model's attire (w: the base's file, its attire 1 replaced) fitted into its room; what it found.
  void FinishImport(bool fr, svrfmt::Archive &w, const fbx_star::Report &rep) {
    std::string why;
    const size_t budget = w.root.kids[0].stored.size();  // (the base's, until Save)
    bool fits = true;
    const std::string lighter = model_fit::FitAttire(w.root.kids[0], fr, fits);  // (the room the game unpacks it in)
    if (!fits) {
      note_ok_ = false;
      note_ = lighter;
      SetModel(ported_);
      return;
    }
    svrfmt::ArchiveTouch(w.root);
    const Bytes out = svrfmt::ArchiveSave(w);
    arena_edit::Arena fit;
    if (!fit.Load(out, &why, 0)) {
      note_ok_ = false;
      note_ = (fr ? "Import illisible : " : "Unreadable import: ") + why;
      return;
    }
    const auto halved = fit.Fit(budget, ported_, true, true);
    reduced_.clear();
    if (!halved.empty()) {
      reduced_ = fr ? "Réduites de moitié pour tenir dans la place d'une tenue :" : "Halved to fit an attire's room:";
      for (const auto &n : halved)
        reduced_ += " " + n;
      reduced_ += fr ? ".\nConseil : choisissez une base dont la tenue a plus de place (affichée sous la base)."
                     : ".\nTip: choose a base whose attire has more room (shown under the base).";
    }
    char b[256];
    snprintf(b, sizeof(b),
             fr ? "Squelette : %s, %d os reconnus sur %d. %d sommets, %d maillages, %d texture(s)."
                : "Skeleton: %s, %d bones recognised of %d. %d vertices, %d meshes, %d texture(s).",
             rep.rig.c_str(), rep.mapped, rep.bones, rep.vertices, rep.meshes, rep.textures);
    fbx_lines_.push_back(b);
    if (rep.reduced_from)
      fbx_lines_.push_back((fr ? "Détail réduit : " : "Detail reduced: ") + std::to_string(rep.reduced_from) + " -> " +
                           std::to_string(rep.vertices) + (fr ? " sommets" : " vertices"));
    if (!lighter.empty())
      fbx_lines_.push_back(lighter);
    for (const auto &warn : rep.warnings)
      fbx_lines_.push_back("! " + warn);
    note_ok_ = true;
    note_ = fr ? "Importé (tenue 1 du nouveau catcheur). Regardez-le à l'étape 5."
               : "Imported (the new superstar's attire 1). Look at it at step 5.";
    SetModel(ported_);
  }

  void Draw3D(bool fr) {
    if (model_.empty()) {
      ImGui::TextDisabled("%s", fr ? "Pas encore de modèle." : "No model yet.");
      return;
    }
    if (view_stale_) {
      view_stale_ = false;
      view_error_.clear();
      view_.Light();
      if (!view_.Load(device_, model_, &view_error_, 0))
        view_error_ = (fr ? "Vue 3D impossible : " : "No 3D view: ") + view_error_;
    }
    if (!view_error_.empty()) {
      ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", view_error_.c_str());
      return;
    }
    if (ImGui::SmallButton(fr ? "Recentrer" : "Reset view"))
      view_.ResetCamera();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", fr ? "clic gauche : tourner, clic droit : déplacer, molette : zoom"
                                 : "left drag: turn, right drag: move, wheel: zoom");
    const ImVec2 size(ImGui::GetContentRegionAvail().x, std::max(200.0f, ImGui::GetContentRegionAvail().y - 4));
    ID3D11ShaderResourceView *pic = view_.Render(int(size.x), int(size.y));
    if (!pic)
      return;
    ImGui::Image(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>(pic))), size);
    if (ImGui::IsItemHovered()) {
      const ImGuiIO &io = ImGui::GetIO();
      if (io.MouseWheel != 0)
        view_.Zoom(io.MouseWheel);
      if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0))
        view_.Orbit(io.MouseDelta.x, io.MouseDelta.y);
      if (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0))
        view_.Pan(io.MouseDelta.x, io.MouseDelta.y);
    }
  }

  // The mod's file is chosen first; with its own video, the video is made, then the mod (Finished).
  void Make(bool fr, mods::Manager &mods) {
    message_ok_ = false;
    message_.clear();
    std::wstring file;
    for (unsigned char c : std::string(name_))
      file += std::isalnum(c) ? wchar_t(c) : L'_';
    save_ = media::PickSave(fr, (file.empty() ? L"superstar" : file) + L".svrmod");
    if (save_.empty())
      return;
    if (look_ != 2)
      svr_movie_ = false;
    PollPs2Entrance(true);
    if (own_movie_) {
      made_ = media::TempDir() / L"made_new_superstar.bik";
      movie_.Start(made_);
      return;
    }
    Write(fr, mods, svr_movie_ ? ReadAll(svr_movie_file_) : Bytes{});
  }

  // This look as an attire of the base (type=attire): its attire 1 as made over the base (the port, the FBX...), put by
  // the game in place of the attire chosen, or as a new one.
  void MakeAttire(bool fr, mods::Manager &mods) {
    message_ok_ = false;
    message_.clear();
    svrfmt::Archive a;
    std::string why;
    Bytes one;
    if (attire_entry_.empty() || !svrfmt::ArchiveOpen(model_, a, &why) || a.root.kids.empty() ||
        !attire_mod::OneAttire(model_, a.root.kids[0].name, one, &why)) {
      message_ = (fr ? "Tenue impossible : " : "No attire: ") + why;
      return;
    }
    std::wstring file;
    std::string id = "attire_ch" + std::to_string(stars_[size_t(base_)].id) + "_" + attire_entry_ + "_";
    for (unsigned char c : std::string(name_)) {
      id += std::isalnum(c) ? char(std::tolower(c)) : '_';
      file += std::isalnum(c) ? wchar_t(c) : L'_';
    }
    save_ = media::PickSave(fr, (file.empty() ? L"attire" : file) + L".svrmod");
    if (save_.empty())
      return;
    const Star &b = stars_[size_t(base_)];
    std::string manifest = "game=wwe12\ntype=attire\nid=" + id + "\nname=" + std::string(name_) + "\nversion=" + mod_version::Of(version_) + "\n" +
                           "superstar=" + std::to_string(b.id) + "\nattire=" + attire_entry_ + "\n";
    if (author_[0])
      manifest += std::string("author=") + author_ + "\n";
    manifest += "description=" + std::string(name_) + ", an attire of " + b.name +
                (look_ == 6   ? std::string(" from WWE 2K19 (the player's own copy)")
                 : look_ == 5 ? " from " + std::string(GameName(ps2_game_)) + " (the player's own disc)"
                 : look_ == 4 ? " from a 3D model (FBX)" : look_ == 3 ? " ported from WWE '13 or 2K" : look_ == 2 ? " ported from " + std::string(GameName(svr_game_)) : std::string()) +
                ", made with the WWE '12 Mod Maker.\n";
    if (look_ == 5 || look_ == 6)  // (from a PS2 disc, WWE 2K19: personal use, never shared)
      manifest += "private=1\n";
    if (!mods::Manager::WriteZip(save_, {{"manifest.txt", Bytes(manifest.begin(), manifest.end())},
                                         {"attire/attire.pac", std::move(one)}})) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save_.wstring());
      return;
    }
    mods.InstallFile(fr, save_);
    message_ok_ = true;
    message_ = (fr ? "Mod de tenue créé et installé : " : "Attire mod made and installed: ") + media::Utf8(save_.wstring());
  }

  void Finished(bool fr, mods::Manager &mods) {
    if (!movie_.Ok()) {
      message_ok_ = false;
      message_ = (fr ? "La vidéo n'a pas pu être faite : " : "The movie could not be made: ") + movie_.Error();
      return;
    }
    const Bytes bik = ReadAll(made_);
    std::error_code ec;
    fs::remove(made_, ec);
    Write(fr, mods, bik);
  }

  void Write(bool fr, mods::Manager &mods, const Bytes &movie) {
    std::string id = "superstar_";
    for (unsigned char c : std::string(name_))
      id += std::isalnum(c) ? char(std::tolower(c)) : '_';
    const fs::path &save = save_;
    const Star &b = stars_[base_];
    std::string manifest = "game=wwe12\ntype=superstar\nid=" + id + "\nname=" + std::string(name_) +
                           "\nbase=" + std::to_string(b.id) + "\nversion=" + mod_version::Of(version_) + "\n";
    if (author_[0])
      manifest += std::string("author=") + author_ + "\n";
    if (own_attributes_ && attributes_.size() == 12) {  // (the game puts them in its record)
      manifest += "attributes=";
      for (size_t i = 0; i < 12; ++i)
        manifest += std::to_string(attributes_[i]) + (i < 11 ? "," : "\n");
    }
    if (const std::string r = RecordValue(); !r.empty())  // (its size and abilities: the game puts them in its record)
      manifest += "record=" + r + "\n";
    if (const auto mv = star_port::MovesToWrite(own_moves_, use_added_moves_); use_own_moves_ && !mv.empty())
      manifest += "moves=" + moveset_port::ManifestValue(mv) + "\n";  // (the game puts them over the base's)
    if (entrance_ >= 0 && entrance_ != base_)  // (another superstar's entrance)
      manifest += "entrance=" + std::to_string(stars_[size_t(entrance_)].id) + "\n";
    if (look_ == 3 && all_attires_ && attires_made_ >= 2)  // (an attire's own, only when chosen)
      if (const std::string a = AttireEntranceLines(attires_made_); !a.empty())
        manifest += a.substr(1) + "\n";
    const bool own_entrance = (look_ == 5 ? use_ps2_entrance_ : use_own_entrance_) && own_entrance_number_ > 0 && !own_entrance_.empty();
    if (own_entrance)  // (its WWE '13 entrance: superstar/entrance/, served by the game under that number)
      manifest += "entrance_own=" + std::to_string(own_entrance_number_) + "\n";
    const bool champ = (look_ == 2 || look_ == 3) && champ_.On(champ_parts_);
    if (champ)  // (its champion's entrance)
      manifest += champ_.ManifestLine(champ_parts_);
    manifest += "description=" + std::string(name_) + ", a new superstar starting from " +
                (chosen_ ? b.name : "an average superstar (" + b.name + ")") +
                (look_ == 6   ? std::string(", its look from WWE 2K19 (the player's own copy)")
                 : look_ == 5 ? ", its look from " + std::string(GameName(ps2_game_)) + " (the player's own disc)"
                 : look_ == 4 ? ", its look from a 3D model (FBX)"
                 : look_ == 3 ? ", its look ported from WWE '13 (the player's own copy)"
                 : look_ == 2 ? ", its look ported from " + std::string(GameName(svr_game_)) + " (the player's own file)"
                 : look_ == 1 ? ", with its own look"
                              : "") +
                (movie.empty()  ? ""
                 : svr_movie_ ? ", its " + std::string(GameName(svr_game_)) + " entrance video"
                 : ps2_movie_ ? ", its " + std::string(GameName(ps2_game_)) + " entrance video"
                 : twok_movie_ ? ", its entrance video from " + std::string(GameName(game_title_))
                              : ", its own entrance video (" + movie_.Parts() + ")") +
                ", made with the WWE '12 Mod Maker.\n";
    if (look_ == 5 || look_ == 6)  // (its look from a PS2 disc, WWE 2K19: personal use, never shared)
      manifest += "private=1\n";
    std::vector<std::pair<std::string, Bytes>> entries = {{"manifest.txt", Bytes(manifest.begin(), manifest.end())}};
    if (look_ != 0)
      entries.push_back({"superstar/ch.pac", model_});
    else
      entries.push_back({"superstar/look.txt", Bytes{'b', 'a', 's', 'e', '\n'}});  // (a mod needs a superstar/ file)
    if (!movie.empty())
      entries.push_back({"superstar/titantron.bik", movie});
    for (const auto &[sc, file] : {std::pair<const screens_ui::ScreenChoice *, const char *>{&ribbon_, "superstar/ribbon.bik"},
                                   {&wall_, "superstar/wall.bik"}})
      if (Bytes b = sc->Movie(); !b.empty())  // (its own ribbon / wall: served by the game)
        entries.push_back({file, std::move(b)});
    if (own_entrance)
      for (const auto &part : own_entrance_)
        entries.push_back({entrance13::ModPath(part), part.data});
    if (use_own_victory_)  // (its WWE '13 victory scene: the game serves it under 6000 + its slot)
      for (const auto &part : own_victory_)
        entries.push_back({"superstar/victory/" + part.kind + ".bin", part.data});
    if (champ) {
      champ_.Write(champ_parts_, entries);
      for (const auto &part : champ_parts_.objects)  // (the objects of one picked on the page, not its own entrance's)
        if (std::none_of(own_objects_.begin(), own_objects_.end(), [&](const auto &o) { return o.number == part.number; }))
          entries.push_back({entrance13::ModPath(part), part.data});
    }
    if (own_entrance || use_own_victory_ || champ)  // (their objects WWE '12 hasn't: the game adds them to evtobj.pac)
      for (const auto &part : own_objects_)
        entries.push_back({entrance13::ModPath(part), part.data});
    if (use_theme_ && !theme_.stream.empty() && (look_ == 2 || look_ == 3 || look_ == 5)) {  // (its theme: Wwise Vorbis as the game's, else PCM)
      // (with its 2K video's sound first when its entrance plays that video full screen: star_port::ThemeWem)
      Bytes video;
      if (own_entrance && look_ != 5 && !twok_movie_file_.empty())
        game_disc_.Read("movies/titantron/" + twok_movie_file_, video);
      Bytes pcm = star_port::ThemeWem(Vgmstream(), theme_, own_entrance ? &own_entrance_ : nullptr, own_entrance_number_,
                                      video, entries);
      if (!pcm.empty())
        entries.push_back({"superstar/theme.wem", std::move(pcm)});
    }
    if (use_own_moves_ && use_added_moves_)  // (its moves WWE '12 hasn't: the game adds them to its pack)
      for (const auto &m : own_new_moves_) {
        const std::string n = "superstar/moves/" + std::to_string(m.number);
        entries.push_back({n + ".waze", m.waze});
        entries.push_back({n + "_low.yanm", m.low});
        entries.push_back({n + "_high.yanm", m.high});
        if (!m.magg.empty())
          entries.push_back({n + ".magg", m.magg});
        if (!m.m3.empty())
          entries.push_back({n + ".m3", m.m3});
        if (!m.mvmot.empty())
          entries.push_back({n + ".mvmot", m.mvmot});
      }
    if (keep_portraits_ && !portraits_[1][0].empty())  // (its game's portraits, or the player's picture)
      for (int hd = 0; hd < 2; ++hd)
        for (int k = 0; k < 3; ++k)
          if (!portraits_[hd][k].empty())
            entries.push_back({std::string("superstar/SSF") + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds"),
                               k < 2 ? Framed(portraits_[hd][k]) : portraits_[hd][k]});
    if (!mods::Manager::WriteZip(save, entries)) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save.wstring());
      return;
    }
    mods.InstallFile(fr, save);
    message_ok_ = true;
    message_ = (fr ? "Mod créé et installé : " : "Mod made and installed: ") + media::Utf8(save.wstring()) +
               (fr ? " (au prochain lancement du jeu : case DLC de l'écran de choix)"
                   : " (next time the game starts: the select screen's DLC tile)");
  }

  ID3D11Device *device_ = nullptr;
  bool listed_ = false;
  std::vector<Star> stars_;
  int base_ = -1, look_ = 0;
  int default_ = -1;     // the average superstar used without a base (index in stars_), -1 if the disc has none
  bool chosen_ = false;  // a base was chosen (else base_ is default_)
  bool base_by_player_ = false;  // ... by the player (else maybe the one of the same name, SameNameBase)
  char name_[32] = {}, author_[64] = {}, version_[16] = {}, filter_[64] = {};
  Bytes base_file_, other_, ported_, model_, svr_file_;
  fs::path other_path_, svr_path_;

 public:
  const game_discs::Discs *discs_ = nullptr;  // My game discs (set by the Mod Maker)
  fs::path user_root_;                         // Documents\wwe12 (set by the Mod Maker): the official DLC installed

 private:
  disc::GameDisc game_disc_;  // the other game's disc (My game discs), its superstars
  disc::GameDisc twok_disc_;  // a 2K game's disc for a WWE '13 superstar's movie (twok_movie_game_ != game_title_)
  uint32_t twok_movie_game_ = 0;  // the game its 2K movie comes from, 0 if none
  fs::path game_path_;
  uint32_t game_title_ = 0;
  std::vector<std::pair<int, std::string>> disc_list_;
  std::map<int, std::string> disc_files_;
  bool from_disc_ = false;  // the superstar read from My game discs (its DLC's pacs too), not from a file  // the game's superstar files by number (pac/ch: "ch065.pac", "ch65_dlc02.pac")
  int disc_pick_ = -1;
  uint32_t star_game_ = 0x545108B4;
  uint32_t svr_game_ = 0x5451085D;  // (look 2: SvR 2011 or SvR 2010)
  int step_ = 0;  // the assistant's step
  const disc::GameDisc *disc12_ = nullptr;  // WWE '12 (its names, a guess for the 2K games)  // the WWE '13-kind game of "An attire from WWE '13 or 2K"
  std::vector<std::string> svr_attires_;
  int svr_attire_ = 0;
  arena_view::View view_;
  bool view_stale_ = true;
  std::string error_, note_, view_error_, message_, reduced_;
  size_t base_room_ = 0;  // the base's first attire, as shipped (bytes)
  bool note_ok_ = false, message_ok_ = false;
  media::MovieEditor movie_;
  bool own_movie_ = false;
  moveset_port::Result own_moves_;  // its SvR 2011 moves in WWE '12's slots (moveset_port.h)
  std::string own_moves_why_;
  star_port::Music12 music12_;  // (WWE '12's theme events)
  star_port::Parts champ_parts_;    // its champion's entrance (champ, champ_number...: star_port::ChampChoice)
  star_port::ChampChoice champ_;
  uint32_t own_moves_game_ = 0;  // the game its own moves come from
  bool use_own_moves_ = true;
  bool use_added_moves_ = false;  // its moves WWE '12 hasn't, added (experimental, off by default: 2026-11-05)
  int entrance_ = -1;
  std::vector<newmoves13::Move> own_new_moves_;  // its WWE '13 moves WWE '12 hasn't (newmoves13.h)
  std::vector<entrance13::Part> own_entrance_;  // its WWE '13 entrance (entrance13.h), else empty
  std::vector<entrance13::Part> own_victory_;  // its WWE '13 victory scene (entrance13::Victory), else empty
  std::vector<entrance13::Part> own_objects_;  // ... their objects WWE '12 hasn't (entrance13::Objects)
  bool use_own_victory_ = true;
  screens_ui::ScreenChoice ribbon_{true}, wall_{false};  // its ribbon around the arena and its stage wall
  entrance_preview::Window watch_;  // its own entrance's full preview
  theme_source::Theme theme_;  // its theme in its game (theme_source.h), stream empty if none
  std::vector<theme_source::Theme> themes_;  // every theme found for it (its profile's first), theme_ the one picked
  int theme_pick_ = 0;
  bool use_theme_ = true;      // ... made PCM and put into the mod (superstar/theme.wem)
  int own_entrance_number_ = 0;
  int own_hidden_people_ = 0;  // (its entrance's people WWE '12 can't show)
  bool own_entrance_one_take_ = false;
  float render_scale_ = 1.0f, render_shift_ = 0.0f;  // its portrait's framing (Framed)
  float render_width_ = 1.0f;                        // ... and its width alone
  bool face_dirty_ = false;  // the preview to make again before it is drawn
  uint32_t face_game_ = 0;  // its portrait from another game: that game, its superstars (number, name), the one picked
  std::vector<std::pair<int, std::string>> face_list_;
  int face_pick_ = -1;
  std::unique_ptr<Page> face_helper_;  // (finds them, PortraitsFor)  // ... a 2K15 "one-take" (entrance13::OneTake)
  bool use_own_entrance_ = true;  // its entrance: another superstar's (index in stars_), else -1: the base's
  char entrance_filter_[64] = {};
  int attires_made_ = 1;          // (attires the last port made: 2 or more = each its entrance, music, video)
  int attire_pick_[4][3] = {{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}};  // (index in stars_, -1: the superstar's)
  char attire_filter_[4][3][48] = {};
  static constexpr const char *kAttireKeys[3] = {"_entrance", "_music", "_titantron"};
  // "\nattire<N>_entrance=<id>"... for each choice made (none: "").
  std::string AttireEntranceLines(int attires = 4) const {
    std::string t;
    for (int n = 0; n < attires && n < 4; ++n)
      for (int w = 0; w < 3; ++w)
        if (const int i = attire_pick_[n][w]; i >= 0 && i < int(stars_.size()))
          t += "\nattire" + std::to_string(n + 1) + kAttireKeys[w] + "=" + std::to_string(stars_[size_t(i)].id);
    return t;
  }
  bool own_attributes_ = false;           // its own attributes (else the base's)
  int ratings_from_ = -1;                 // the superstar (game x 1000 + number) OwnRatings took them from last
  uint32_t ratings_game_ = 0;  // ... its game
  int ratings_took_ = 0;        // ... what it took: 1 ratings, 2 size, 4 gender, 8 abilities
  std::vector<int> attributes_, base_attributes_;  // the 12 (0-100), STRIKE POWER .. TAG TEAM
  bool entrance_outfit_ = true;
  // (2K16 / 2K17: its file's attires are all named alike, "0003": which one is its entrance outfit, if any, chosen by
  // the player; Jay's report 2026-11-03, Rollins / Ambrose's listed as one more attire) -1: none
  int entrance_pick_ = -1;
  bool all_attires_ = true;  // its other WWE '13 attires too (up to 4)  // its WWE '13 entrance outfit too (kind 4), when its attire has one
  bool own_size_ = false, own_abilities_ = false;  // its own size / abilities (else the base's)
  int gender_ = -1, base_ee_ = -1;  // its gender (-1 the base's, 0 man, 1 woman); the base's record byte 0xEE
  int game_gender_ = -1;            // the gender its own game gives (ratings_import), -1 unknown
  int brand_ = -1, base_brand_ = -1;  // its brand (-1 the base's, 0 RAW, 1 SmackDown, 6 none); the base's (DAT 0x1F)
  int size_ = 4096, base_size_[2] = {0, 0};          // record +0x28 (+0x2A: the base's ratio kept), 4096 = 1.0
  std::vector<int> abilities_, base_abilities_;      // record +0x104.. (kAbilities' numbers)
  bool svr_movie_ = false;     // its SvR 2011 entrance movie, as it is
  bool twok_movie_ = false;    // its 2K game's entrance movie (Bink 2), made into its own (own_movie_ too)
  std::string twok_movie_file_;  // that movie in movies\titantron, "" if none
  std::vector<std::string> twok_movies_;  // all its versions (ent_NNNN_<a>_<b>.bk2)
  std::vector<std::string> twok_minis_;   // its minitrons (pac\mov\ss_mini\NNNNvv.pac)
  std::string twok_mini_file_;            // the one used, "" = as the titantron
  fs::path svr_movie_file_;    // that movie (a copy, or in the player's SvR 2011 folder), "" if it has none
  media::MovieEditor svr_view_;  // (only its picture)
  fs::path save_, made_;
  svrfmt::Archive menu2_;  // a 2K game's menuHD2.pac or (2K17) SSFaceHD.pac (its portraits), for menu2_of_
  std::map<int, size_t> faces17_;  // 2K17: superstar number -> its portrait (faces2k::Match2K17)
  arena_page::Thumb face_;         // the portrait found, shown at step 1
  bool keep_portraits_ = true;     // ... kept (else the base's)
  fs::path custom_portrait_;       // the player's picture they were made from, "" if from its game
  bool drawn_portrait_ = false;    // ... drawn from its model (a PS2 superstar)
  bool cut_background_ = true;     // (the player's picture: its plain background taken off)
  std::string menu2_of_;
  Bytes portraits_[2][3];  // a SvR 2011 / WWE '13 superstar's portraits ([SD / HD][SSFA, SSFB, SSFC]), else empty
  fs::path fbx_path_;                   // the FBX model (look 4)
  std::string project_warning_;         // ... its base superstar isn't in the game any more
  std::string project_note_;            // the last project saved / opened
  const disc::GameDisc *disc_ = nullptr;  // (the game files, for the hair's collisions)
  bool as_attire_ = false;              // the mod: an attire of the base (else a new superstar)
  std::string attire_entry_;            // ... which ("000NNNAK"): one of its attires, or a new one
  int fbx_budget_ = 30000;              // ... its vertices at most
  std::string fit_note_;                // ... made lighter for the game's memory (model_fit.h)
  std::vector<std::string> fbx_lines_;  // ... what the import found (look 4 and 5)
  // look 6: a superstar of WWE 2K19 (twok19.h)
  fs::path k19_game_;                          // ... the folder k19_roster_ was read from
  std::vector<twok19::Superstar> k19_roster_;
  int k19_pick_ = -1, k19_attire_ = 0;         // ... the one chosen, its attire
  int k19_ported_ = -1;                        // ... the one PortTwok19 last took
  int k19_budget_ = 30000;                     // ... its vertices at most (their hair alone: 6,000)
  char k19_filter_[64] = {};
  std::string k19_named_;                      // ... the name it gave the new superstar
  // look 5: a superstar of a PS2 disc (ps2_star.h)
  struct Ps2Load {
    std::atomic<bool> done{false};
    std::atomic<size_t> at{0}, total{1};
    std::unique_ptr<disc::GameDisc> disc;
    ps2_star::Game game;
    std::map<int, std::string> names;
    std::vector<ps2_star::Superstar> roster;
    std::string why;
  };
  uint32_t ps2_game_ = 0;                // its disc's title (game_discs.h: 0x50320001-0x5032000A)
  std::shared_ptr<Ps2Load> ps2_load_;    // ... its superstars, read in the background
  Bytes ps2_movie_data_;                 // ... its entrance movie on that disc, empty if none
  bool ps2_movie_ = false;               // ... made into its own (own_movie_ too)
  star_port::Music12 ps2_music12_;       // (before the future, which uses it until it ends)
  std::future<std::pair<int, entrance_add::Ported>> ps2_entrance_;  // ... its entrance being read and made WWE '12's
  bool use_ps2_entrance_ = true;         // ... used unless the player says no: else its base's, as Kaiko's Mod Maker
  int ps2_ported_ = -1;                  // ... the superstar PortPs2 last took
  int ps2_entrance_no_ = 0;              // ... its number in its game, 0 if none
  std::string ps2_entrance_why_;         // ... why it couldn't be
  std::string ps2_media_of_;             // ... the game and superstar theme_ was read for
  int ps2_pick_ = -1, ps2_attire_ = 0;   // ... the one chosen (roster index), its attire
};

}  // namespace new_star_page
