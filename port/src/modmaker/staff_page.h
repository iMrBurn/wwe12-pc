// Mod Maker, ARENA STAFF page: a staff mod (type=staff, staff12.h), the look of a referee or of a ring announcer; an
// added arena then takes it on the ARENAS page (staff_pick.h). The page is made after Kaiko's staff page (SvR 2011 PC
// port, port/modmaker/staff_page.cpp, MIT, Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors): a
// name, a role, an author, a version, a model picked from a file (a character's .pac or a superstar mod, .svrmod; WWE
// '12's format only), its attire 1. The mod is private=1: it holds a model of the player's own copy.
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
#include "share_mod.h"
#include "staff12.h"
#include "staff_pick.h"

namespace staff_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

class Page {
 public:
  bool want_arenas_ = false;  // the player asked for the ARENAS page (the Mod Maker opens it)

  void Draw(bool fr, const disc::GameDisc &w12, mods::Manager &mods) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f), yellow(1.0f, 0.8f, 0.3f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Un arbitre ou un annonceur de ring pour vos arènes ajoutées : faites-le ici, puis "
                                  "choisissez-le pour une arène dans la page ARÈNES. Seule l'apparence change : ses gestes "
                                  "et sa voix restent ceux du jeu. Les commentateurs ne peuvent pas être changés."
                                : "A referee or a ring announcer for your added arenas: make them here, then pick them for "
                                  "an arena on the ARENAS page. Only the look changes: their moves and voice stay the "
                                  "game's. Commentators can't be changed.");
    ImGui::TextDisabled("%s", fr ? "À l'essai : le jeu ne les montre qu'avec l'option wwe12_arena_staff = true."
                                 : "Being tested: the game shows them only with the option wwe12_arena_staff = true.");
    if (!w12.Found()) {
      ImGui::TextColored(red, "%s", fr ? "Fichiers du jeu introuvables." : "Game files not found.");
      return;
    }
    Test(w12);
    Poll();
    const bool busy = making_.valid();
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::SetNextItemWidth(320);
    ImGui::InputTextWithHint(fr ? "Nom" : "Name", fr ? "ex. : Arbitre Earl" : "e.g. Referee Earl", name_, sizeof(name_));
    const char *roles[] = {fr ? "Arbitre" : "Referee", fr ? "Annonceur de ring" : "Ring announcer"};
    ImGui::SetNextItemWidth(320);
    ImGui::BeginDisabled(busy);
    if (ImGui::BeginCombo(fr ? "Rôle" : "Role", roles[role_])) {
      for (int r = 0; r < 2; ++r)
        if (ImGui::Selectable(roles[r], r == role_) && r != role_) {
          role_ = r;
          Convert(w12);  // (each role has its room)
        }
      ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(320);
    ImGui::InputTextWithHint(fr ? "Auteur" : "Author", fr ? "(facultatif)" : "(optional)", author_, sizeof(author_));
    mod_version::Input("Version##staff_version", version_, sizeof(version_));
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::BeginDisabled(busy);
    if (ImGui::Button(fr ? "Choisir un modèle..." : "Pick a model...", ImVec2(220, 0)))
      if (const fs::path f = PickModel(fr); !f.empty())
        Take(fr, w12, f);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (busy)
      ImGui::TextUnformatted(fr ? "Conversion du modèle..." : "Converting the model...");
    else if (file_.pac.empty())
      ImGui::TextDisabled("%s", fr ? "aucun pour l'instant" : "none yet");
    else if (made_.body.empty())
      ImGui::TextUnformatted(file_.source.c_str());
    else
      ImGui::Text(fr ? "%s : %zu Ko sur %zu au plus" : "%s: %zu KB of %zu at most", file_.source.c_str(),
                  made_.body.size() / 1024, made_.room / 1024);
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", fr ? "Un personnage de WWE '12 (chNNN.pac) ou un mod de catcheur (.svrmod) : sa tenue 1 est prise. "
                                   "Trop lourd pour ce rôle, ses images sont réduites. Un catcheur d'un autre jeu : "
                                   "faites-en d'abord un catcheur (page NOUVEAU)."
                                 : "A WWE '12 character (chNNN.pac) or a superstar mod (.svrmod): his attire 1 is taken. Too "
                                   "big for this role, his pictures are made smaller. A superstar of another game: make him "
                                   "a superstar first (NEW SUPERSTAR page).");
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 4));

    // What is missing or wrong.
    std::string id = staff_pick::kRoles[role_];
    bool letters = false;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(name_); *p; ++p) {
      if (p == reinterpret_cast<const unsigned char *>(name_))
        id += "_";
      id += std::isalnum(*p) ? char(*p) : '_';
      letters = letters || *p > ' ';
    }
    const auto line = [](const ImVec4 &c, const std::string &s) {
      ImGui::Bullet();
      ImGui::PushStyleColor(ImGuiCol_Text, c);
      ImGui::TextWrapped("%s", s.c_str());
      ImGui::PopStyleColor();
    };
    if (!letters)
      line(red, fr ? "Il lui faut un nom." : "It has no name yet.");
    if (!why_.empty())
      line(red, why_);
    else if (file_.pac.empty())
      line(red, fr ? "Pas encore de modèle : choisissez un personnage (.pac) ou un mod de catcheur."
                   : "No model yet: pick a character (.pac) or a superstar mod.");
    else if (!busy && made_.body.empty())
      line(red, (fr ? "Ce modèle ne convient pas : " : "This model can't be used: ") + made_.why);
    else if (!busy && made_.halved)
      line(yellow, fr ? "Ses images ont été réduites pour tenir dans la place de ce rôle."
                      : "His pictures were made smaller to fit this role's room.");
    if (game::IsRunning())
      line(red, fr ? "Le jeu est lancé : fermez-le pour installer le mod." : "The game is running: close it to install the mod.");

    ImGui::Dummy(ImVec2(0, 4));
    ImGui::BeginDisabled(busy || !letters || made_.body.empty() || game::IsRunning());
    if (ImGui::Button(fr ? "Créer le mod et l'installer..." : "Make the mod and install it...", ImVec2(260, 36)))
      Make(fr, mods, id);
    ImGui::EndDisabled();
    if (!message_.empty()) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
      ImGui::PopTextWrapPos();
      if (message_ok_ && ImGui::Button(fr ? "Le choisir pour une arène (page ARÈNES)" : "Pick it for an arena (ARENAS page)"))
        want_arenas_ = true;
    }
  }

 private:
  struct File {
    Bytes pac;           // the character
    std::string name;    // a mod's name
    std::string source;  // the file's name
  };
  struct Made {
    Bytes body;
    std::string why;
    size_t room = 0;
    bool halved = false;
  };

  static Bytes ReadFile(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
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
  static bool FromFile(bool fr, const disc::GameDisc &w12, const fs::path &file, File &out, std::string &why,
                       std::string *detail = nullptr) {
    Bytes b = ReadFile(file);
    out = {};
    out.source = media::Utf8(file.filename().wstring());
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
        why = fr ? "Ce mod n'a pas de modèle à lui (il a l'apparence d'un catcheur du jeu)."
                 : "This mod has no model of its own (it looks like a game superstar).";
        return false;
      }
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
                 "(page NOUVEAU), puis choisissez son mod ici."
               : "This character isn't in WWE '12's format (it comes from another game). Make him a superstar first "
                 "(NEW SUPERSTAR page), then pick his mod here.";
      return false;
    }
    out.pac = std::move(b);
    return true;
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
      File c;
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
        const Bytes b = staff12::Body(c.pac, room, halved, &why);
        const auto s = staff12::SizeOf(b);
        out << parts[i] << ": " << c.source << " " << c.name << (referee ? ", referee: " : ", announcer: ") << s.stored << " of " << room.stored
            << ", unpacked " << s.unpacked << " of " << room.unpacked << ", " << halved.size() << " halved "
            << (b.empty() ? why : "") << "\n";
      }
    }
  }

  void Take(bool fr, const disc::GameDisc &w12, const fs::path &file) {
    message_.clear();
    why_.clear();
    made_ = {};
    if (std::string why; !FromFile(fr, w12, file, file_, why)) {
      why_ = media::Utf8(file.filename().wstring()) + (fr ? " : " : ": ") + why;
      file_ = {};
      return;
    }
    if (!name_[0])
      snprintf(name_, sizeof(name_), "%s", file_.name.c_str());
    Convert(w12);
  }

  // The model cut down to the role's room, aside.
  void Convert(const disc::GameDisc &w12) {
    message_.clear();
    made_ = {};
    if (file_.pac.empty())
      return;
    making_ = std::async(std::launch::async, [w = &w12, pac = file_.pac, referee = role_ == 0]() {
      Made m;
      std::vector<std::string> halved;
      const auto room = staff12::Room(*w, referee);
      m.room = room.stored;
      m.body = staff12::Body(pac, room, halved, &m.why);
      m.halved = !halved.empty();
      return m;
    });
  }

  void Poll() {
    if (making_.valid() && making_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
      made_ = making_.get();
  }

  void Make(bool fr, mods::Manager &mods, const std::string &id) {
    message_.clear();
    message_ok_ = false;
    const fs::path save = media::PickSave(fr, std::wstring(id.begin(), id.end()) + L".svrmod");
    if (save.empty())
      return;
    std::string manifest = "game=wwe12\ntype=staff\nid=" + id + "\nname=" + name_ + "\nversion=" + mod_version::Of(version_) + "\n";
    if (author_[0])
      manifest += std::string("author=") + author_ + "\n";
    manifest += std::string("private=1\nrole=") + staff_pick::kRoles[role_] +
                "\ndescription=Made with the WWE '12 Mod Maker from the player's own copy.\n";
    if (!mods::Manager::WriteZip(save, {{"manifest.txt", Bytes(manifest.begin(), manifest.end())},
                                        {"staff/body.bin", made_.body}})) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save.wstring());
      return;
    }
    mods.InstallFile(fr, save);
    message_ok_ = true;
    message_ = (fr ? "Mod créé et installé : " : "Mod made and installed: ") + media::Utf8(save.wstring());
  }

  bool tested_ = false, message_ok_ = false;
  int role_ = 0;
  char name_[64] = {}, author_[64] = {}, version_[16] = {};
  File file_;
  Made made_;
  std::future<Made> making_;
  std::string why_, message_;
};

}  // namespace staff_page
