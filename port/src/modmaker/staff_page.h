// Mod Maker, ARENA STAFF page: the referee or the ring announcer of an added arena (type=staff, staff12.h; the idea:
// Kaiko's SvR 2011 PC port). The model comes from a superstar of the game or an added one (his first attire); the mod is
// private=1: it holds a model of the player's own copy.
#pragma once

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "../launcher/game_process.h"
#include "game_disc.h"
#include "imgui.h"
#include "media.h"
#include "mod_version.h"
#include "mods.h"
#include "staff12.h"

namespace staff_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

class Page {
 public:
  void Draw(bool fr, const disc::GameDisc &w12, mods::Manager &mods) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "L'arbitre ou l'annonceur de ring d'une arène ajoutée : il prend l'apparence d'un catcheur, "
                                  "seulement dans cette arène. Ses gestes et sa voix restent ceux du jeu."
                                : "The referee or the ring announcer of an added arena: they get a superstar's look, in that "
                                  "arena only. Their moves and voice stay the game's.");
    ImGui::TextDisabled("%s", fr ? "À l'essai : le jeu ne les montre qu'avec l'option wwe12_arena_staff = true."
                                 : "Being tested: the game shows them only with the option wwe12_arena_staff = true.");
    if (!w12.Found()) {
      ImGui::TextColored(red, "%s", fr ? "Fichiers du jeu introuvables." : "Game files not found.");
      return;
    }
    if (!listed_ || ImGui::Button(fr ? "Relire les listes" : "Read the lists again"))
      List(w12, mods);
    Poll(fr, mods);
    if (arenas_.empty()) {
      ImGui::TextWrapped("%s", fr ? "Aucune arène ajoutée installée. Créez-en une d'abord (page ARÈNES)."
                                  : "No added arena installed. Make one first (ARENAS page).");
      return;
    }
    const bool busy = making_.valid();
    ImGui::BeginDisabled(busy);
    Combo(fr ? "Arène" : "Arena", arenas_, arena_);
    int role = referee_ ? 0 : 1;
    ImGui::RadioButton(fr ? "Arbitre" : "Referee", &role, 0);
    ImGui::SameLine();
    ImGui::RadioButton(fr ? "Annonceur de ring" : "Ring announcer", &role, 1);
    referee_ = role == 0;
    Combo(fr ? "Apparence" : "Look", people_, person_);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(busy || people_.empty() || game::IsRunning());
    if (ImGui::Button(fr ? "Créer le mod et l'installer..." : "Make the mod and install it..."))
      Start(fr, w12);
    ImGui::EndDisabled();
    if (busy) {
      ImGui::SameLine();
      ImGui::TextUnformatted(fr ? "Conversion du modèle..." : "Converting the model...");
    }
    if (!message_.empty())
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
  }

 private:
  struct Choice {
    std::string name, id;  // (an arena: its folder; a superstar of the game: his pac)
    fs::path file;         // (an added superstar's model)
  };
  struct Made {
    Bytes body;
    std::string why;
    bool halved = false;
  };

  static Bytes ReadFile(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
  }

  static void Combo(const char *label, const std::vector<Choice> &list, int &at) {
    at = at < int(list.size()) ? at : 0;
    ImGui::SetNextItemWidth(420);
    if (ImGui::BeginCombo(label, list.empty() ? "" : list[size_t(at)].name.c_str(), ImGuiComboFlags_HeightLarge)) {
      for (int i = 0; i < int(list.size()); ++i) {
        ImGui::PushID(i);
        if (ImGui::Selectable(list[size_t(i)].name.c_str(), i == at))
          at = i;
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
  }

  void List(const disc::GameDisc &w12, const mods::Manager &mods) {
    listed_ = true;
    arenas_.clear();
    people_.clear();
    std::error_code ec;
    for (const auto &m : mods.List()) {
      if (m.kind == "Arenas") {
        const Bytes t = ReadFile(m.dir / "manifest.txt");
        std::string text = "\n" + std::string(t.begin(), t.end());
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
        if (text.find("\nslot=new\n") != std::string::npos)
          arenas_.push_back({m.name, media::Utf8(m.dir.filename().wstring()), {}});
      } else if (fs::exists(m.dir / "superstar" / "ch.pac", ec)) {
        people_.push_back({m.name, "", m.dir / "superstar" / "ch.pac"});
      }
    }
    const auto files = w12.List("pac/ch");
    for (const auto &[id, name] : disc::SuperstarNames(w12)) {
      const std::string file = "ch" + std::to_string(id) + ".pac";
      if (id >= 100 && id != 255 && id != 187 && id != 188 &&
          std::any_of(files.begin(), files.end(), [&](const auto &f) { return _stricmp(f.c_str(), file.c_str()) == 0; }))
        people_.push_back({name, "pac/ch/" + file, {}});
    }
    std::stable_sort(people_.begin(), people_.end(), [](const auto &a, const auto &b) { return a.name < b.name; });
  }

  void Start(bool fr, const disc::GameDisc &w12) {
    message_.clear();
    save_ = media::PickSave(fr, referee_ ? L"arena_referee.svrmod" : L"arena_ring_announcer.svrmod");
    if (save_.empty())
      return;
    made_for_ = arenas_[size_t(arena_)];
    made_from_ = people_[size_t(person_)];
    made_referee_ = referee_;
    const disc::GameDisc *w = &w12;
    making_ = std::async(std::launch::async, [w, from = made_from_, referee = referee_]() {
      Made m;
      Bytes pac;
      if (!from.file.empty())
        pac = ReadFile(from.file);
      else
        w->Read(from.id, pac);
      std::vector<std::string> halved;
      m.body = staff12::Body(pac, staff12::Room(*w, referee), halved, &m.why);
      m.halved = !halved.empty();
      return m;
    });
  }

  void Poll(bool fr, mods::Manager &mods) {
    if (!making_.valid() || making_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    const Made m = making_.get();
    message_ok_ = false;
    if (m.body.empty()) {
      message_ = (fr ? "Ce modèle ne convient pas : " : "This model can't be used: ") + m.why;
      return;
    }
    const std::string role = made_referee_ ? "referee" : "ring_announcer";
    // (one per arena and role: made again, it takes the last one's place)
    const std::string manifest = "game=wwe12\ntype=staff\nid=" + role + "_" + made_for_.id + "\nname=" + made_for_.name +
                                 (made_referee_ ? " - referee: " : " - ring announcer: ") + made_from_.name + "\nversion=" +
                                 mod_version::Of("") + "\nprivate=1\nrole=" + role + "\narena=" + made_for_.id +
                                 "\ndescription=Made with the WWE '12 Mod Maker from the player's own copy.\n";
    if (!mods::Manager::WriteZip(save_, {{"manifest.txt", Bytes(manifest.begin(), manifest.end())},
                                         {"staff/body.bin", m.body}})) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save_.wstring());
      return;
    }
    mods.InstallFile(fr, save_);
    message_ok_ = true;
    message_ = (fr ? "Mod créé et installé : " : "Mod made and installed: ") + media::Utf8(save_.wstring());
    if (m.halved)
      message_ += fr ? "\nSes images ont été réduites pour tenir dans la place de ce rôle."
                     : "\nIts pictures were made smaller to fit this role's room.";
  }

  bool listed_ = false, referee_ = true, made_referee_ = true, message_ok_ = false;
  std::vector<Choice> arenas_, people_;
  int arena_ = 0, person_ = 0;
  Choice made_for_, made_from_;
  std::future<Made> making_;
  fs::path save_;
  std::string message_;
};

}  // namespace staff_page
