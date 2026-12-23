// Mod Maker, SHOWS page: a show of the player's own for WWE Universe (type=show). It borrows a show of the game (its
// matches, roster and titles) and has its own name, arena, logo and banner; in the game, CREATE A SHOW offers it
// (wwe12_universe.cpp) and its pictures are added to the menus at each start (wwe12_superstar_mods.cpp, MenuPictures).
// The page is made after Kaiko's show page (SvR 2011 PC port, port/modmaker/show_page.cpp, MIT, Copyright (c) 2026
// KaikoClanworth1 and the SvR 2011 PC port contributors), written for WWE '12: no calendar tile nor loading picture.
//
// mods\.svrmods\Shows\<id>: manifest.txt (type=show, name= 31 letters at most, base=raw|smackdown|superstars, arena=<the
// game's stage, 0-20>, arena_mod=<an added arena's folder>, day=monday...saturday), show/logo.dds (256 x 128) and
// show/banner.dds (512 x 128), DXT5; arena, arena_mod, day and the pictures may be missing.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "arena_page.h"
#include "imgui.h"
#include "media.h"
#include "menu_pictures.h"
#include "mod_version.h"
#include "mods.h"
#include "staff_pick.h"
#include "svrfmt/texture.h"
#include "wic_image.h"

namespace show_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

class Page {
 public:
  void Draw(bool fr, ID3D11Device *device, mods::Manager &mods) {
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f), yellow(1.0f, 0.8f, 0.3f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Un show à vous pour le mode Univers : il emprunte les matchs, les catcheurs et les titres "
                                  "d'un show du jeu, avec son nom, son arène et ses images. Dans le jeu, il est proposé par "
                                  "CREATE A SHOW (calendrier de l'Univers)."
                                : "A show of your own for WWE Universe: it borrows the matches, roster and titles of a show "
                                  "of the game, with its own name, arena and pictures. In the game, CREATE A SHOW (the "
                                  "Universe's calendar) offers it.");
    ImGui::TextDisabled("%s", fr ? "À l'essai : le jeu ne propose ces shows qu'avec l'option wwe12_universe_show_mods = true."
                                 : "Being tested: the game offers these shows only with the option wwe12_universe_show_mods = true.");
    ImGui::Dummy(ImVec2(0, 6));
    Test(device);
    const auto hint = [](const char *s) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextDisabled("%s", s);
      ImGui::PopTextWrapPos();
    };

    ImGui::SetNextItemWidth(320);
    ImGui::InputTextWithHint(fr ? "Nom du show" : "Show name", "MAIN EVENT", name_, sizeof(name_));
    hint(fr ? "31 lettres au plus, sans accent. Le jeu l'écrit en majuscules." : "31 letters at most, no accents. The game writes it in capitals.");
    ImGui::SetNextItemWidth(320);
    ImGui::Combo(fr ? "Basé sur" : "Based on", &base_, "RAW\0SmackDown\0Superstars\0");
    hint(fr ? "Le show du jeu qu'il emprunte : son nombre de matchs, ses catcheurs et ses titres."
            : "The game's show it borrows: its number of matches, its roster and its titles.");

    const char *own = fr ? "Celle du show de base" : "The base show's arena";
    ImGui::SetNextItemWidth(320);
    if (ImGui::BeginCombo(fr ? "Arène" : "Arena", arena_ < 0 ? own : arena_page::kSlots[arena_].name)) {
      if (ImGui::Selectable(own, arena_ < 0))
        arena_ = -1;
      for (int i = 0; i < int(std::size(arena_page::kSlots)); ++i)
        if (ImGui::Selectable(arena_page::kSlots[i].name, arena_ == i))
          arena_ = i;
      ImGui::EndCombo();
    }
    ReadArenas(mods);
    const char *none = fr ? "(aucune)" : "(none)";
    std::string shown = arena_mod_.empty() ? none : arena_mod_ + (fr ? " (pas installée)" : " (not installed)");
    bool there = arena_mod_.empty();
    for (const auto &[folder, name] : arenas_)
      if (folder == arena_mod_)
        shown = name, there = true;
    ImGui::SetNextItemWidth(320);
    if (ImGui::BeginCombo(fr ? "Arène ajoutée" : "Added arena", shown.c_str())) {
      if (ImGui::Selectable(none, arena_mod_.empty()))
        arena_mod_.clear();
      for (const auto &[folder, name] : arenas_)
        if (ImGui::Selectable((name + "##" + folder).c_str(), folder == arena_mod_))
          arena_mod_ = folder;
      ImGui::EndCombo();
    }
    hint(fr ? "Une de vos arènes ajoutées (page ARÈNES) : elle passe avant celle du dessus. Chez un joueur qui ne l'a pas, "
              "c'est celle du dessus."
            : "One of your added arenas (ARENAS page): it goes before the one above. A player who hasn't got it gets the one "
              "above.");
    static constexpr const char *kDaysEn[] = {"(no suggestion)", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static constexpr const char *kDaysFr[] = {"(pas de conseil)", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
    ImGui::SetNextItemWidth(320);
    ImGui::Combo(fr ? "Jour conseillé" : "Day (suggestion)", &day_, fr ? kDaysFr : kDaysEn, 7);
    ImGui::SetNextItemWidth(320);
    ImGui::InputTextWithHint(fr ? "Auteur" : "Author", fr ? "(facultatif)" : "(optional)", author_, sizeof(author_));
    mod_version::Input("Version##show_version", version_, sizeof(version_));

    ImGui::Dummy(ImVec2(0, 4));
    ImGui::Separator();
    for (int k = 0; k < 2; ++k) {
      ImGui::PushID(k);
      ImGui::Dummy(ImVec2(0, 4));
      ImGui::TextUnformatted(k == 0 ? "Logo" : fr ? "Bannière" : "Banner");
      ImGui::SameLine();
      ImGui::TextDisabled("%s", k == 0 ? (fr ? "Dans les écrans de l'Univers (256 x 128). Votre image est mise entière, centrée ; idéal : un "
                                               "PNG à fond transparent."
                                             : "On the Universe's screens (256 x 128). Your picture is put whole, centred; best: a PNG with a "
                                               "clear background.")
                                       : (fr ? "L'image du show dans les menus (512 x 128). Votre image est recadrée, le milieu est gardé. L'écran VS "
                                               "reste celui du show de base."
                                             : "The show's picture in the menus (512 x 128). Your picture is cut to fit, its middle kept. The VS screen "
                                               "stays the base show's."));
      const ImVec2 at = ImGui::GetCursorScreenPos(), size(k == 0 ? 256.0f : 512.0f, 128);
      ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), IM_COL32(40, 40, 44, 255));
      if (picture_[k].thumb.srv)
        ImGui::Image(ImTextureRef(ImTextureID(reinterpret_cast<intptr_t>(picture_[k].thumb.srv.Get()))), size);
      else
        ImGui::Dummy(size);
      ImGui::SameLine();
      ImGui::BeginGroup();
      if (ImGui::Button(fr ? "Choisir une image..." : "Pick a picture...", ImVec2(180, 0)) || file_drop::OnItem(fr))
        if (const fs::path p = arena_page::PickOpen(fr, false); !p.empty()) {
          message_.clear();
          if (!Load(device, k, p)) {
            message_ok_ = false;
            message_ = (fr ? "Cette image ne peut pas être lue : " : "This picture can't be read: ") + media::Utf8(p.filename().wstring());
          }
        }
      if (!picture_[k].dds.empty() && ImGui::Button(fr ? "Enlever" : "Remove", ImVec2(180, 0)))
        picture_[k] = {};
      ImGui::EndGroup();
      ImGui::PopID();
    }

    // What is missing or wrong.
    ImGui::Dummy(ImVec2(0, 4));
    const auto line = [](const ImVec4 &c, const char *s) {
      ImGui::Bullet();
      ImGui::PushStyleColor(ImGuiCol_Text, c);
      ImGui::TextWrapped("%s", s);
      ImGui::PopStyleColor();
    };
    bool named = false, plain = true;
    for (const char *p = name_; *p; ++p) {
      const unsigned char c = static_cast<unsigned char>(*p);
      named = named || std::isalnum(c);
      plain = plain && c >= 32 && c < 127;
    }
    if (!named)
      line(red, fr ? "Le show n'a pas encore de nom." : "The show has no name yet.");
    if (!plain)
      line(red, fr ? "Son nom a un accent ou un signe que le jeu ne sait pas écrire." : "Its name has an accent or a sign the game can't write.");
    if (picture_[0].dds.empty())
      line(yellow, fr ? "Pas de logo : le jeu montre celui du show de base." : "No logo: the game shows the base show's.");
    if (!there)
      line(yellow, fr ? "L'arène ajoutée n'est pas installée ici." : "The added arena isn't installed here.");
    if (game::IsRunning())
      line(red, fr ? "Le jeu est lancé : fermez-le pour installer le mod." : "The game is running: close it to install the mod.");
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::BeginDisabled(!named || !plain || game::IsRunning());
    if (ImGui::Button(fr ? "Créer le mod et l'installer..." : "Make the mod and install it...", ImVec2(260, 36)))
      Make(fr, mods);
    ImGui::EndDisabled();
    if (!message_.empty()) {
      ImGui::PushTextWrapPos(0);
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
      ImGui::PopTextWrapPos();
    }
  }

 private:
  struct Picture {
    Bytes dds;
    arena_page::Thumb thumb;
  };

  bool Load(ID3D11Device *device, int k, const fs::path &file) {
    svrfmt::Image img, blank;
    if (!wic_image::Load(file, img) || img.w <= 0 || img.h <= 0)
      return false;
    blank.w = k == 0 ? 256 : 512;
    blank.h = 128;
    blank.rgba.assign(size_t(blank.w) * blank.h * 4, 0);
    Picture p;
    p.dds = menu_pictures::Like(svrfmt::DdsEncode(blank, svrfmt::DxtFormat::kDxt5, false), img, k == 1);
    if (p.dds.empty())
      return false;
    p.thumb = arena_page::MakeThumb(device, p.dds);
    picture_[k] = std::move(p);
    return true;
  }

  // The added arenas installed (folder, name), read again when the list of mods changes.
  void ReadArenas(const mods::Manager &mods) {
    if (arenas_of_ == mods.List().size())
      return;
    arenas_of_ = mods.List().size();
    arenas_.clear();
    for (const auto &m : mods.List())
      if (m.kind == "Arenas" && staff_pick::Value(staff_pick::Lines(m.dir / "manifest.txt"), "slot") == "new")
        arenas_.push_back({staff_pick::Utf8(m.dir.filename()), m.name});
  }

  std::string Id() const {
    std::string id = "show_";
    for (const char *p = name_; *p; ++p)
      id += std::isalnum(static_cast<unsigned char>(*p)) ? char(std::tolower(static_cast<unsigned char>(*p))) : '_';
    return id;
  }

  std::vector<std::pair<std::string, Bytes>> Entries() const {
    static constexpr const char *kBases[] = {"raw", "smackdown", "superstars"};
    static constexpr const char *kDays[] = {"", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday"};
    std::string manifest = "game=wwe12\ntype=show\nid=" + Id() + "\nname=" + name_ + "\nversion=" + mod_version::Of(version_) + "\n";
    if (author_[0])
      manifest += std::string("author=") + author_ + "\n";
    manifest += std::string("base=") + kBases[base_] + "\n";
    if (arena_ >= 0)
      manifest += "arena=" + std::to_string(arena_page::kSlots[arena_].number) + "\n";
    if (!arena_mod_.empty())
      manifest += "arena_mod=" + arena_mod_ + "\n";
    if (day_ > 0)
      manifest += std::string("day=") + kDays[day_] + "\n";
    manifest += "description=A show for WWE Universe, made with the WWE '12 Mod Maker.\n";
    std::vector<std::pair<std::string, Bytes>> out = {{"manifest.txt", Bytes(manifest.begin(), manifest.end())}};
    out.push_back({"show/show.txt", Bytes(name_, name_ + strlen(name_))});  // (a show without pictures still has a file)
    if (!picture_[0].dds.empty())
      out.push_back({"show/logo.dds", picture_[0].dds});
    if (!picture_[1].dds.empty())
      out.push_back({"show/banner.dds", picture_[1].dds});
    return out;
  }

  void Make(bool fr, mods::Manager &mods) {
    message_ok_ = false;
    const std::string id = Id();
    const fs::path save = media::PickSave(fr, std::wstring(id.begin(), id.end()) + L".svrmod");
    if (save.empty())
      return;
    if (!mods::Manager::WriteZip(save, Entries())) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save.wstring());
      return;
    }
    mods.InstallFile(fr, save);
    message_ok_ = true;
    message_ = (fr ? "Mod créé et installé : " : "Mod made and installed: ") + media::Utf8(save.wstring()) +
               (fr ? ". Il compte au prochain lancement du jeu." : ". It counts from the game's next start.");
  }

  // (test aid: WWE12_MM_SHOW=<file to write>|<name>|<logo picture>|<banner picture>: the page filled, its mod written)
  void Test(ID3D11Device *device) {
    if (tested_)
      return;
    tested_ = true;
    const char *spec = getenv("WWE12_MM_SHOW");
    if (!spec)
      return;
    std::vector<std::string> part(1);
    for (const char *p = spec; *p; ++p)
      if (*p == '|')
        part.emplace_back();
      else
        part.back() += *p;
    part.resize(4);
    snprintf(name_, sizeof(name_), "%s", part[1].c_str());
    for (int k = 0; k < 2; ++k)
      if (!part[size_t(k + 2)].empty())
        Load(device, k, staff_pick::FromUtf8(part[size_t(k + 2)]));
    mods::Manager::WriteZip(staff_pick::FromUtf8(part[0]), Entries());
  }

  bool tested_ = false, message_ok_ = false;
  int base_ = 0, arena_ = -1, day_ = 0;
  std::string arena_mod_, message_;
  std::vector<std::pair<std::string, std::string>> arenas_;
  size_t arenas_of_ = size_t(-1);
  char name_[32] = {}, author_[64] = {}, version_[16] = {};
  Picture picture_[2];
};

}  // namespace show_page
