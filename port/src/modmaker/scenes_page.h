// Mod Maker, SCENES page: scenes of WWE '13, 2K14 or 2K15 for the Story Designer (Create a Story), from the player's own
// disc (scenes12.h; the idea: Kaiko's SvR 2011 PC port). The mod (type=scenes) is private=1: made from a disc, never
// shared. One mod at a time: the three games have the same scenes, a new one takes the last one's place.
#pragma once

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../launcher/game_process.h"
#include "game_disc.h"
#include "game_discs.h"
#include "game_icons.h"
#include "imgui.h"
#include "media.h"
#include "mod_version.h"
#include "mods.h"
#include "scenes12.h"
#include "star_port.h"

namespace scenes_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

inline bool HasScenes(uint32_t title) { return title == 0x545108B4 || title == 0x545408B2 || title == 0x545408B6; }

class Page {
 public:
  const game_discs::Discs *discs_ = nullptr;  // My game discs (set by the Mod Maker)
  bool want_discs_ = false;                   // the player asked for My game discs (the Mod Maker opens it)

  void Draw(bool fr, ID3D11Device *device, const disc::GameDisc &w12, mods::Manager &mods) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Des scènes de WWE '13, 2K14 ou 2K15 en plus dans Créer une histoire, prises sur votre "
                                  "propre disque. Vous écrivez les dialogues, comme pour les scènes du jeu : il n'y a pas "
                                  "de voix. Les trois jeux ont les mêmes 135 scènes : un seul disque suffit."
                                : "More scenes for Create a Story, from WWE '13, 2K14 or 2K15, taken from your own disc. "
                                  "You write the lines, as for the game's own scenes: there are no voices. The three games "
                                  "have the same 135 scenes: one disc is enough.");
    ImGui::TextDisabled("%s", fr ? "À l'essai : le jeu ne les montre qu'avec l'option wwe12_story_scenes = true. Gardez le mod "
                                   "tant qu'une histoire se sert d'une de ces scènes."
                                 : "Being tested: the game shows them only with the option wwe12_story_scenes = true. Keep "
                                   "the mod as long as a story uses one of these scenes.");
    if (!w12.Found()) {
      ImGui::TextColored(red, "%s", fr ? "Fichiers du jeu introuvables." : "Game files not found.");
      return;
    }
    Poll(fr);
    const bool busy = reading_.valid() || making_.valid();
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::BeginDisabled(busy);
    game_icons::DrawList(
        fr, device, discs_, icons_, title_, [](const game_discs::Known &k) { return HasScenes(k.title); },
        [](uint32_t t) { return star_port::GameName(t); }, [fr](uint32_t) { return fr ? "ses scènes" : "its scenes"; },
        [&](uint32_t t) { Choose(t); }, [this]() { want_discs_ = true; });
    ImGui::EndDisabled();
    if (reading_.valid())
      ImGui::TextUnformatted(fr ? "Lecture du disque..." : "Reading the disc...");
    if (!library_.scenes.empty()) {
      ImGui::SeparatorText(fr ? "Les scènes" : "The scenes");
      int count = 0;
      ImGui::BeginDisabled(busy);
      if (ImGui::SmallButton(fr ? "Toutes" : "All"))
        off_.clear();
      ImGui::SameLine();
      if (ImGui::SmallButton(fr ? "Aucune" : "None"))
        for (const auto &f : scenes12::Families())
          off_.insert(f.scenes[0]);
      ImGui::BeginChild("scene_list", ImVec2(0, (std::max)(200.0f, ImGui::GetContentRegionAvail().y - 110)), true);
      bool universe = false;
      for (const auto &f : scenes12::Families()) {
        if (!universe && f.scenes[0] >= 5000) {
          universe = true;
          ImGui::SeparatorText(fr ? "Scènes du mode Univers" : "Universe mode scenes");
        }
        const auto s = library_.scenes.find(f.scenes[0]);
        if (s == library_.scenes.end())
          continue;
        ImGui::PushID(f.scenes[0]);
        bool on = !off_.count(f.scenes[0]);
        if (ImGui::Checkbox(s->second.name.c_str(), &on)) {
          if (on)
            off_.erase(f.scenes[0]);
          else
            off_.insert(f.scenes[0]);
        }
        if (f.question) {
          ImGui::SameLine();
          ImGui::TextDisabled("%s", fr ? "(une question, 3 suites)" : "(a question, 3 endings)");
        }
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("%s", s->second.about.c_str());
        count += on ? int(f.scenes.size()) : 0;
        ImGui::PopID();
      }
      ImGui::EndChild();
      ImGui::EndDisabled();
      ImGui::Text(fr ? "%d scène(s)" : "%d scene(s)", count);
      ImGui::BeginDisabled(!count || busy || game::IsRunning());
      if (ImGui::Button(fr ? "Créer le mod et l'installer..." : "Make the mod and install it..."))
        Start(fr, w12);
      ImGui::EndDisabled();
      if (making_.valid()) {
        ImGui::SameLine();
        ImGui::TextUnformatted(fr ? "Conversion des scènes..." : "Converting the scenes...");
      }
    }
    if (ready_) {
      ready_ = false;
      Install(fr, mods);
    }
    if (!message_.empty())
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
  }

 private:
  void Choose(uint32_t title) {
    title_ = title;
    library_ = {};
    off_.clear();
    message_.clear();
    const fs::path path = discs_ ? discs_->PathOf(title) : fs::path();
    reading_ = std::async(std::launch::async, [path]() {
      scenes12::Library l;
      disc::GameDisc g;
      if (!path.empty() && g.OpenPath(path))
        scenes12::ReadLibrary(g, l);
      return l;
    });
  }

  void Start(bool fr, const disc::GameDisc &w12) {
    message_.clear();
    save_ = media::PickSave(fr, L"story_scenes.svrmod");
    if (save_.empty())
      return;
    std::set<int> chosen;
    for (const auto &f : scenes12::Families())
      if (!off_.count(f.scenes[0]) && library_.scenes.count(f.scenes[0]))
        chosen.insert(f.scenes.begin(), f.scenes.end());
    const disc::GameDisc *w = &w12;
    making_ = std::async(std::launch::async, [w, path = discs_->PathOf(title_), lib = library_, chosen]() {
      disc::GameDisc g;
      return g.OpenPath(path) ? scenes12::Make(g, *w, lib, chosen) : scenes12::Pack{};
    });
  }

  void Poll(bool fr) {
    const auto done = [](const auto &f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; };
    if (done(reading_)) {
      library_ = reading_.get();
      message_ok_ = false;
      if (library_.scenes.empty())
        message_ = fr ? "Aucune scène lue sur ce disque." : "No scene read from that disc.";
    }
    if (done(making_)) {
      pack_ = making_.get();
      ready_ = true;
    }
  }

  void Install(bool fr, mods::Manager &mods) {
    message_ok_ = false;
    if (pack_.made.empty()) {
      message_ = fr ? "Aucune scène convertie." : "No scene converted.";
      return;
    }
    const std::string from = star_port::GameName(title_);
    const std::string manifest = "game=wwe12\ntype=scenes\nid=story_scenes\nname=Story Designer scenes (" + from +
                                 ")\nversion=" + mod_version::Of("") + "\nprivate=1\ndescription=" +
                                 std::to_string(pack_.made.size()) + " scenes of " + from +
                                 " (the player's own copy) for Create a Story, made with the WWE '12 Mod Maker.\n";
    std::vector<std::pair<std::string, Bytes>> entries = {{"manifest.txt", Bytes(manifest.begin(), manifest.end())}};
    for (auto &f : pack_.files)
      entries.push_back(std::move(f));
    const size_t made = pack_.made.size(), failed = pack_.failed.size();
    pack_ = {};
    if (!mods::Manager::WriteZip(save_, entries)) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save_.wstring());
      return;
    }
    mods.InstallFile(fr, save_);
    message_ok_ = true;
    message_ = std::to_string(made) + (fr ? " scène(s), mod créé et installé : " : " scene(s), mod made and installed: ") +
               media::Utf8(save_.wstring());
    if (failed)
      message_ += " (" + std::to_string(failed) + (fr ? " laissée(s) de côté)" : " left out)");
  }

  game_icons::Icons icons_;
  uint32_t title_ = 0;
  scenes12::Library library_;
  std::set<int> off_;  // the families not wanted (their first scene)
  std::future<scenes12::Library> reading_;
  std::future<scenes12::Pack> making_;
  scenes12::Pack pack_;
  fs::path save_;
  bool ready_ = false, message_ok_ = false;
  std::string message_;
};

}  // namespace scenes_page
