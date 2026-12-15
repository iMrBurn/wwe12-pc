// Mod Maker, LOGOS page: the Paint Tool's logos, 10 pages of 20 (logos.h). Import a picture into a place, export a
// place as a PNG, empty a place. Page 1 is the game's own .pt (copied into SaveBackups before each change); pages 2-10
// are our files, served by the game with LB / RB (Gameplay's side). The idea: Kaiko (SvR 2011 PC port, MIT) and Jarrod
// (WWE 2K14 recomp, BSD-3); our code. The game must be closed.
#pragma once

#include <array>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

#include "../launcher/game_process.h"
#include "arena_page.h"
#include "file_drop.h"
#include "imgui.h"
#include "logos.h"
#include "media.h"
#include "svrfmt/texture.h"
#include "wic_image.h"

namespace logo_page {

namespace fs = std::filesystem;

class Page {
 public:
  void Draw(bool fr, ID3D11Device *device, const fs::path &user_root) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Les logos du Paint Tool : 10 pages de 20 places. Importez n'importe quelle image "
                                  "(PNG, JPG, BMP, WebP...) dans une place, exportez un logo en PNG, videz une place. "
                                  "En jeu, LB / RB change de page dans le Paint Tool et dans le choix des logos d'un CAW. "
                                  "La page 1 est votre vraie sauvegarde (copiée dans SaveBackups avant chaque "
                                  "changement). Fermez le jeu avant."
                                : "The Paint Tool's logos: 10 pages of 20 places. Import any picture (PNG, JPG, BMP, "
                                  "WebP...) into a place, export a logo as a PNG, empty a place. In the game, LB / RB "
                                  "changes the page in the Paint Tool and in a CAW's logo choice. Page 1 is your real "
                                  "save (copied into SaveBackups before every change). Close the game first.");
    if (root_ != user_root) {
      root_ = user_root;
      Load(fr, device);
    }
    // The page.
    ImGui::SetNextItemWidth(160);
    char label[32];
    snprintf(label, sizeof(label), fr ? "Page %d / %d" : "Page %d / %d", page_, logos::kPages);
    if (ImGui::BeginCombo(fr ? "##page" : "##page", label)) {
      for (int p = 1; p <= logos::kPages; ++p) {
        snprintf(label, sizeof(label), p == 1 ? (fr ? "Page 1 (le jeu)" : "Page 1 (the game's)") : "Page %d", p);
        if (ImGui::Selectable(label, p == page_) && p != page_) {
          page_ = p;
          Load(fr, device);
        }
      }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(page_ <= 1);
    if (ImGui::ArrowButton("##prev", ImGuiDir_Left)) {
      --page_;
      Load(fr, device);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(page_ >= logos::kPages);
    if (ImGui::ArrowButton("##next", ImGuiDir_Right)) {
      ++page_;
      Load(fr, device);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(fr ? "Relire" : "Read again"))
      Load(fr, device);
    if (!message_.empty())
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
    if (!readable_)
      return;
    // The 20 places, 5 per row as in the game.
    const bool running = game::IsRunning();
    if (running)
      ImGui::TextColored(red, "%s", fr ? "Le jeu est lancé : fermez-le pour changer les logos."
                                        : "The game is running: close it to change the logos.");
    const float box = 112;
    for (int k = 0; k < logos::kPlaces; ++k) {
      ImGui::PushID(k);
      if (k % 5)
        ImGui::SameLine();
      ImGui::BeginGroup();
      const auto &pl = places_[size_t(k)];
      arena_page::DrawPicture(shown_[size_t(k)], box);
      if (pl.state == logos::Book::State::kEmpty)
        ImGui::TextDisabled(fr ? "%d. vide" : "%d. empty", k + 1);
      else if (pl.state == logos::Book::State::kDamaged)
        ImGui::TextColored(red, fr ? "%d. abîmé" : "%d. damaged", k + 1);
      else
        ImGui::Text("%d.", k + 1);
      ImGui::BeginDisabled(running);
      if (ImGui::SmallButton(fr ? "Importer" : "Import") || file_drop::OnItem(fr))
        Import(fr, device, k);
      ImGui::EndDisabled();
      if (pl.state == logos::Book::State::kUsed) {
        ImGui::SameLine();
        if (ImGui::SmallButton(fr ? "PNG" : "PNG"))
          Export(fr, k);
        if (ImGui::IsItemHovered())
          ImGui::SetTooltip("%s", fr ? "Exporter ce logo en PNG" : "Export this logo as a PNG");
      }
      if (pl.state != logos::Book::State::kEmpty) {
        ImGui::SameLine();
        ImGui::BeginDisabled(running);
        if (ImGui::SmallButton(fr ? "Vider" : "Empty"))
          Change(fr, device, k, {});
        ImGui::EndDisabled();
      }
      ImGui::EndGroup();
      ImGui::PopID();
    }
  }

 private:
  fs::path SaveDir() const { return root_ / "B13EBABEBABEBABE" / "54510890"; }

  void Load(bool fr, ID3D11Device *device) {
    logos::Book book(SaveDir());
    std::string why;
    readable_ = book.Read(page_, places_, &why);
    if (!readable_) {
      message_ok_ = false;
      message_ = fr ? (page_ == 1 ? "Logos de la page 1 illisibles : " : "Page illisible : ") + why
                    : "Can't read the logos: " + why;
    }
    for (int k = 0; k < logos::kPlaces; ++k) {
      shown_[size_t(k)] = {};
      if (places_[size_t(k)].state == logos::Book::State::kUsed)
        shown_[size_t(k)] = arena_page::MakeThumb(
            device, svrfmt::DdsEncode(logos::ImageOf(places_[size_t(k)].bytes.data()), svrfmt::DxtFormat::kArgb, false));
    }
  }

  void Import(bool fr, ID3D11Device *device, int k) {
    const fs::path p = arena_page::PickOpen(fr, false);
    if (p.empty())
      return;
    svrfmt::Image img;
    if (!wic_image::Load(p, img) || img.w <= 0 || img.h <= 0) {
      message_ok_ = false;
      message_ = fr ? "Image illisible (PNG, JPG, BMP, WebP...)." : "Can't read the picture (PNG, JPG, BMP, WebP...).";
      return;
    }
    Change(fr, device, k, logos::PlaceFrom(img));
  }

  // A place written (empty bytes: emptied); page 1 copied into SaveBackups first.
  void Change(bool fr, ID3D11Device *device, int k, const logos::Bytes &bytes) {
    message_ok_ = false;
    if (game::IsRunning()) {
      message_ = fr ? "Fermez le jeu d'abord." : "Close the game first.";
      return;
    }
    if (page_ == 1 && !Backup(bytes.empty() ? "logo emptied" : "logo imported")) {
      message_ = fr ? "Copie de la sauvegarde impossible : rien n'est changé." : "Couldn't copy the save: nothing changed.";
      return;
    }
    std::string why;
    if (!logos::Book(SaveDir()).Write(page_, k, bytes, &why)) {
      message_ = (fr ? "Rien n'est changé : " : "Nothing changed: ") + why;
      Load(fr, device);
      return;
    }
    Load(fr, device);
    message_ok_ = true;
    char b[160];
    snprintf(b, sizeof(b),
             bytes.empty() ? (fr ? "Page %d, place %d vidée." : "Page %d, place %d emptied.")
                           : (fr ? "Logo importé : page %d, place %d." : "Logo imported: page %d, place %d."),
             page_, k + 1);
    message_ = b;
  }

  void Export(bool fr, int k) {
    char name[32];
    snprintf(name, sizeof(name), "logo_p%02d_s%02d.png", page_, k + 1);
    const fs::path out = media::PickSave(fr, std::wstring(name, name + strlen(name)));
    if (out.empty())
      return;
    message_ok_ = wic_image::SavePng(out, logos::ImageOf(places_[size_t(k)].bytes.data()));
    message_ = message_ok_ ? (fr ? "Exporté : " : "Exported: ") + pathutil::Utf8(out)
                           : (fr ? "Export impossible." : "Couldn't export.");
  }

  // The save copied as the launcher's automatic backups (SaveBackups\<date>\, backup.txt "auto" + why), as the CAW page.
  bool Backup(const std::string &why) {
    const fs::path all = root_ / "SaveBackups";
    std::error_code ec;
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
    fs::copy(SaveDir(), dest / "B13EBABEBABEBABE" / "54510890", fs::copy_options::recursive, ec);
    if (ec) {
      fs::remove_all(dest, ec);
      return false;
    }
    std::ofstream(dest / "backup.txt") << "auto\n" << why << "\n";
    return true;
  }

  fs::path root_;
  int page_ = 1;
  bool readable_ = false;
  std::array<logos::Book::Place, logos::kPlaces> places_;
  std::array<arena_page::Thumb, logos::kPlaces> shown_;
  std::string message_;
  bool message_ok_ = false;
};

}  // namespace logo_page
