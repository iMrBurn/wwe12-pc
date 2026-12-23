// Mod Maker, ARENA STAFF page: the referee or the ring announcer of an added arena (type=staff, staff12.h; the idea:
// Kaiko's SvR 2011 PC port). The model comes from a superstar of the game, an added one, or a file the player picks (a
// character's .pac or a superstar mod, .svrmod: Kaiko's staff page has it too; WWE '12's format only): the first attire.
// The mod is private=1: it holds a model of the player's own copy.
#pragma once

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../launcher/game_process.h"
#include "game_disc.h"
#include "imgui.h"
#include "media.h"
#include "mod_version.h"
#include "mods.h"
#include "share_mod.h"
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
    Test(w12);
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
    if (ImGui::Button(fr ? "Un fichier de modèle (.pac, .svrmod)..." : "A model file (.pac, .svrmod)..."))
      if (const fs::path f = PickModel(fr); !f.empty())
        AddFile(fr, w12, f);
    ImGui::SameLine();
    ImGui::TextDisabled("%s", fr ? "un catcheur de WWE '12 : son fichier chNNN.pac, ou un mod de catcheur ; sa tenue 1"
                                 : "a WWE '12 character: his chNNN.pac, or a superstar mod; his attire 1");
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
    std::shared_ptr<const Bytes> pac;  // (a file the player picked: his character file)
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

  static fs::path PickModel(bool fr) {
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
      return {};
    const COMDLG_FILTERSPEC filter[] = {{fr ? L"Modèle de personnage ou mod de catcheur" : L"Character model or superstar mod",
                                         L"*.pac;*.svrmod"}};
    dlg->SetFileTypes(1, filter);
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    fs::path picked;
    if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
      IShellItem *item = nullptr;
      if (SUCCEEDED(dlg->GetResult(&item))) {
        PWSTR p = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
          picked = p;
          CoTaskMemFree(p);
        }
        item->Release();
      }
    }
    dlg->Release();
    return picked;
  }

  // A picked file's character and name; false and why when it can't be used.
  static bool FromFile(bool fr, const disc::GameDisc &w12, const fs::path &file, Choice &out, std::string &why,
                       std::string *detail = nullptr) {
    Bytes b = ReadFile(file);
    out = {};
    out.name = media::Utf8(file.filename().wstring());
    if (b.size() > 4 && b[0] == 'P' && b[1] == 'K') {  // (a mod)
      std::vector<share_mod::ZipEntry> z;
      std::string err;
      if (!share_mod::detail::ReadZip(b, z, err)) {
        why = (fr ? "Mod illisible : " : "Unreadable mod: ") + err;
        return false;
      }
      auto m = share_mod::detail::Manifest(z);
      if (m["game"] != "wwe12") {
        why = fr ? "Ce mod est fait pour un autre jeu que WWE '12." : "This mod is made for another game than WWE '12.";
        return false;
      }
      if (m["type"] != "superstar") {
        why = fr ? "Ce n'est pas un mod de catcheur." : "Not a superstar mod.";
        return false;
      }
      b.clear();
      for (auto &e : z)
        if (share_mod::detail::Lower(e.name) == "superstar/ch.pac")
          b = std::move(e.bytes);
      if (b.empty()) {
        why = fr ? "Ce mod n'a pas de modèle à lui (il a l'apparence d'un catcheur du jeu : prenez-le dans la liste)."
                 : "This mod has no model of its own (it looks like a game superstar: pick him in the list).";
        return false;
      }
      if (!m["name"].empty())
        out.name = m["name"];
    }
    Bytes stock;
    w12.Read("pac/ch/ch255.pac", stock);
    switch (staff12::Check(b, stock, detail)) {
    case staff12::Fit::kFine: break;
    case staff12::Fit::kUnreadable: why = fr ? "Ce fichier ne se lit pas." : "This file can't be read."; return false;
    case staff12::Fit::kNoModel:
      why = fr ? "Ce fichier n'a pas de modèle de personnage." : "This file has no character model.";
      return false;
    case staff12::Fit::kOtherGame:
      why = fr ? "Ce personnage n'est pas au format de WWE '12 (il vient d'un autre jeu). Faites-en d'abord un catcheur "
                 "(page NOUVEAU), puis choisissez-le dans la liste."
               : "This character isn't in WWE '12's format (it comes from another game). Make him a superstar first "
                 "(NEW SUPERSTAR page), then pick him in the list.";
      return false;
    }
    out.id = media::Utf8(file.wstring());
    out.pac = std::make_shared<const Bytes>(std::move(b));
    return true;
  }

  void AddFile(bool fr, const disc::GameDisc &w12, const fs::path &file) {
    Choice c;
    std::string why;
    message_ok_ = FromFile(fr, w12, file, c, why);
    if (!message_ok_) {
      message_ = media::Utf8(file.filename().wstring()) + (fr ? " : " : ": ") + why;
      return;
    }
    message_ = (fr ? "Modèle choisi : " : "Model picked: ") + c.name;
    c.name += fr ? "  (fichier)" : "  (file)";
    files_.erase(std::remove_if(files_.begin(), files_.end(), [&](const auto &f) { return f.id == c.id; }), files_.end());
    people_.erase(std::remove_if(people_.begin(), people_.end(), [&](const auto &f) { return f.pac && f.id == c.id; }),
                  people_.end());
    files_.insert(files_.begin(), c);
    people_.insert(people_.begin(), c);  // (on top of the list, chosen)
    person_ = 0;
  }

  // (test aid: WWE12_MM_STAFF=<report file>|<a .pac or .svrmod>|<a game's disc>?<path in it>|...: every superstar of the
  // game, then each of these, checked and cut down for both roles; what came of it written to the report)
  void Test(const disc::GameDisc &w12) {
    const char *t = getenv("WWE12_MM_STAFF");
    if (!t || tested_)
      return;
    tested_ = true;
    std::vector<std::string> parts(1);
    for (; *t; ++t)
      if (*t == '|')
        parts.emplace_back();
      else
        parts.back() += *t;
    std::ofstream out{fs::path(parts[0])};
    Bytes stock, pac;
    w12.Read("pac/ch/ch255.pac", stock);
    std::string detail;
    int fine = 0, all = 0;
    for (const auto &f : w12.List("pac/ch")) {
      if (!w12.Read("pac/ch/" + f, pac))
        continue;
      detail.clear();
      const auto r = staff12::Check(pac, stock, &detail);
      ++all;
      if (r == staff12::Fit::kFine)
        ++fine;
      else
        out << f << ": " << int(r) << " " << detail << "\n";
    }
    out << "the game's: " << fine << " of " << all << " fine\n";
    for (size_t i = 1; i < parts.size(); ++i) {
      std::string why;
      Choice c;
      detail.clear();
      if (const size_t q = parts[i].find('?'); q != std::string::npos) {
        disc::GameDisc d;
        pac.clear();
        const bool read = d.OpenPath(fs::path(parts[i].substr(0, q))) && d.Read(parts[i].substr(q + 1), pac);
        const auto r = staff12::Check(pac, stock, &detail);
        out << parts[i] << ": read " << read << " (" << pac.size() << "), " << int(r) << " " << detail << "\n";
        continue;
      }
      if (!FromFile(false, w12, fs::path(parts[i]), c, why, &detail)) {
        out << parts[i] << ": refused, " << why << " " << detail << "\n";
        continue;
      }
      for (const bool referee : {true, false}) {
        std::vector<std::string> halved;
        const auto room = staff12::Room(w12, referee);
        const Bytes b = staff12::Body(*c.pac, room, halved, &why);
        const auto s = staff12::SizeOf(b);
        out << parts[i] << ": " << c.name << (referee ? ", referee: " : ", announcer: ") << s.stored << " of " << room.stored
            << ", unpacked " << s.unpacked << " of " << room.unpacked << ", " << halved.size() << " halved "
            << (b.empty() ? why : "") << "\n";
      }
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
    people_.insert(people_.begin(), files_.begin(), files_.end());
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
      if (from.pac)
        pac = *from.pac;
      else if (!from.file.empty())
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

  bool listed_ = false, tested_ = false, referee_ = true, made_referee_ = true, message_ok_ = false;
  std::vector<Choice> arenas_, people_, files_;  // files_: those the player picked, also on top of people_
  int arena_ = 0, person_ = 0;
  Choice made_for_, made_from_;
  std::future<Made> making_;
  fs::path save_;
  std::string message_;
};

}  // namespace staff_page
