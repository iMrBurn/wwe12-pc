// MEDIA page: a media pack (type=media), after the Media page of Kaiko's SvR 2011 Mod Maker (media_page.cpp; credit in
// docs/mod_maker.md): the game's own superstars' portraits (media/portraits/NNN/SSFx_HD.dds, SSFx_SD.dds: put by the game
// into its DLC pack under their numbers, found before the disc's: superstar_pack.h) and songs for their entrances
// (media/music/NNN.<mp3...>: copied by the game into the music folder, src/native/wwe12_superstar_mods.cpp, where Create
// an Entrance's USER PLAYLIST finds them, their loudness levelled to the game's own music). One pack can hold many.
// The announced name (media/names/NNN.wav, or <mod folder>.wav for an added superstar; 2.1): the player's recording,
// said by the ring announcer in place of his own (src/native/wwe12_announcer_names.cpp). After voice= of Kaiko's superstar
// mods (SvR 2011 PC port, MIT, Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors).
#pragma once

#include "../launcher/path_utf8.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "arena_page.h"
#include "audio_out.h"
#include "game_disc.h"
#include "dlc_stars.h"
#include "imgui.h"
#include "mod_version.h"
#include "media.h"
#include "mods.h"
#include "svrfmt/texture.h"
#include "theme_convert.h"
#include "wic_image.h"

namespace media_page {

namespace fs = std::filesystem;
using svrfmt::Bytes;

// A picture as the game's portraits: fitted whole into the square (transparent around it, standing on the bottom
// edge), DXT5, no mips: HD SSFA / SSFB 512 x 512, SSFC 256 x 256; SD SSFA / SSFB the square squeezed to 512 x 256,
// SSFC 256 x 256 (as new_star_page.h's own portrait).
inline void MakePortraits(const svrfmt::Image &img, Bytes out[2][3]) {
  const double k = (std::min)(512.0 / img.w, 512.0 / img.h);
  const int w = (std::max)(1, int(img.w * k + 0.5)), h = (std::max)(1, int(img.h * k + 0.5));
  const svrfmt::Image fitted = svrfmt::Resize(img, w, h);
  svrfmt::Image sq;
  sq.w = sq.h = 512;
  sq.rgba.assign(size_t(512) * 512 * 4, 0);
  const int x0 = (512 - w) / 2, y0 = 512 - h;
  for (int y = 0; y < h; ++y)
    std::copy_n(&fitted.rgba[size_t(y) * w * 4], size_t(w) * 4, &sq.rgba[(size_t(y0 + y) * 512 + x0) * 4]);
  const int size[2][3][2] = {{{512, 256}, {512, 256}, {256, 256}}, {{512, 512}, {512, 512}, {256, 256}}};
  for (int hd = 0; hd < 2; ++hd)
    for (int i = 0; i < 3; ++i)
      out[hd][i] = svrfmt::DdsEncode(svrfmt::Resize(sq, size[hd][i][0], size[hd][i][1]), svrfmt::DxtFormat::kDxt5, false);
}

// A recording of a name made ready for the game: 16-bit WAV, the silence before and after cut, 30 s at most, its peak
// at the level of the game's own calls (their mixer plays them 7 dB down, as SvR 2011's), then `db` more or less.
struct NameCall {
  fs::path file;
  std::vector<int16_t> samples;  // (as recorded, silence cut)
  int channels = 0, rate = 0;
  float db = 0;

  double Seconds() const { return channels && rate ? double(samples.size()) / channels / rate : 0; }

  bool Read(const fs::path &p) {
    *this = {};
    std::ifstream f(p, std::ios::binary);
    const Bytes in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (!theme_convert::Decode(theme_convert::FindVgmstream(), in, p.extension().wstring(), samples, channels, rate))
      return false;
    int peak = 0;
    for (const int16_t s : samples)
      peak = (std::max)(peak, std::abs(int(s)));
    const int quiet = (std::max)(60, peak / 60);  // (about -36 dB under the loudest)
    const size_t ch = size_t(channels), n = samples.size() / ch, pad = size_t(rate) / 50;
    size_t first = n, last = 0;
    for (size_t i = 0; i < n; ++i)
      for (size_t c = 0; c < ch; ++c)
        if (std::abs(int(samples[i * ch + c])) > quiet) {
          first = (std::min)(first, i);
          last = i;
        }
    if (first >= n)
      return samples.clear(), false;  // (nothing but silence)
    first = first > pad ? first - pad : 0;
    last = (std::min)({n, last + 5 * pad, first + size_t(rate) * 30});
    samples = std::vector<int16_t>(samples.begin() + std::ptrdiff_t(first * ch), samples.begin() + std::ptrdiff_t(last * ch));
    file = p;
    return true;
  }

  std::vector<int16_t> Levelled() const {
    int peak = 1;
    for (const int16_t s : samples)
      peak = (std::max)(peak, std::abs(int(s)));
    const double gain = 32767.0 * std::pow(10.0, (db - 7.0) / 20.0) / peak;
    std::vector<int16_t> out(samples.size());
    for (size_t i = 0; i < out.size(); ++i)
      out[i] = int16_t(std::clamp(std::lround(samples[i] * gain), -32768L, 32767L));
    return out;
  }

  Bytes Wav() const {
    const auto pcm = Levelled();
    const uint32_t size = uint32_t(pcm.size() * 2), hz = uint32_t(rate), block = uint32_t(channels) * 2;
    Bytes w;
    const auto le = [&](uint32_t v, int n) {
      for (int i = 0; i < n; ++i)
        w.push_back(uint8_t(v >> (8 * i)));
    };
    const auto tag = [&](const char *t) { w.insert(w.end(), t, t + 4); };
    tag("RIFF"), le(36 + size, 4), tag("WAVE"), tag("fmt "), le(16, 4), le(1, 2), le(uint32_t(channels), 2), le(hz, 4);
    le(hz * block, 4), le(block, 2), le(16, 2), tag("data"), le(size, 4);
    const size_t at = w.size();
    w.resize(at + size);
    std::memcpy(&w[at], pcm.data(), size);
    return w;
  }
};

class Page {
 public:
  std::filesystem::path user_root_;  // Documents\wwe12 (set by the Mod Maker): the official DLC installed
  std::filesystem::path mods_dir_;   // the game's mods folder (set by the Mod Maker): the added superstars
  void Draw(bool fr, ID3D11Device *device, const disc::GameDisc &disc, mods::Manager &mods) {
    device_ = device;
    const ImVec4 red(1.0f, 0.45f, 0.35f, 1.0f), green(0.55f, 0.85f, 0.45f, 1.0f);
    ImGui::TextWrapped("%s", fr ? "Un pack média change les portraits, les musiques d'entrée et le nom annoncé des "
                                  "catcheurs du jeu. Ajoutez autant de catcheurs que vous voulez, puis créez le pack. (Les vidéos d'entrée se font "
                                  "sur la page VIDÉOS, les autres images sur la page TEXTURES.)"
                                : "A media pack changes the game's superstars' portraits, entrance themes and announced "
                                  "names. Add as many superstars as you like, then make the pack. (Entrance videos are made on the VIDEOS "
                                  "page, other pictures on the TEXTURES page.)");
    if (!disc.Found()) {
      ImGui::TextColored(red, "%s", fr ? "Fichiers du jeu introuvables." : "Game files not found.");
      return;
    }
    if (stars_.empty()) {
      fr_ = fr;
      List(disc);
    }
    // The superstar.
    ImGui::SetNextItemWidth(320);
    if (ImGui::BeginCombo(fr ? "Catcheur" : "Superstar", star_ < 0 ? (fr ? "Choisir..." : "Choose...") : stars_[star_].second.c_str(),
                          ImGuiComboFlags_HeightLarge)) {
      ImGui::SetNextItemWidth(-1);
      if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
      ImGui::InputTextWithHint("##media_filter", fr ? "Rechercher" : "Search", filter_, sizeof(filter_));
      for (int i = 0; i < int(stars_.size()); ++i) {
        std::string a = stars_[i].second, b = filter_;
        for (auto *x : {&a, &b})
          std::transform(x->begin(), x->end(), x->begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (!b.empty() && a.find(b) == std::string::npos)
          continue;
        if (ImGui::Selectable(stars_[i].second.c_str(), i == star_)) {
          star_ = i;
          name_error_.clear();
          voice_.Unload();
        }
      }
      ImGui::EndCombo();
    }
    if (star_ >= 0) {
      Item &it = items_[stars_[star_].first];
      if (stars_[star_].first >= 0) {  // (an added superstar has his portrait and song from his own mod)
        ImGui::SeparatorText(fr ? "Son portrait" : "Its portrait");
        if (it.thumb.srv) {
          arena_page::DrawPicture(it.thumb, 120);
          ImGui::SameLine();
        }
        ImGui::BeginGroup();
        if (ImGui::Button(fr ? "Une image..." : "A picture...") || file_drop::OnItem(fr)) {
          const fs::path p = arena_page::PickOpen(fr, false);
          svrfmt::Image img;
          if (!p.empty() && wic_image::Load(p, img) && img.w > 0 && img.h > 0) {
            MakePortraits(img, it.portraits);
            it.thumb = arena_page::MakeThumb(device_, it.portraits[1][0]);
          }
        }
        if (it.thumb.srv && ImGui::SmallButton(fr ? "Retirer le portrait" : "Remove the portrait")) {
          for (auto &row : it.portraits)
            for (auto &p : row)
              p.clear();
          it.thumb = {};
        }
        ImGui::TextDisabled("%s", fr ? "(de préférence détouré, fond transparent, en PNG)" : "(best cut out, transparent background, as a PNG)");
        ImGui::EndGroup();
        ImGui::SeparatorText(fr ? "Sa musique d'entrée" : "Its entrance theme");
        if (ImGui::Button(fr ? "Une musique (mp3, m4a, wav, wma, flac)..." : "A song (mp3, m4a, wav, wma, flac)...")) {
          const fs::path p = arena_page::PickOpen(fr, false, fr ? L"Musiques" : L"Songs", L"*.mp3;*.m4a;*.aac;*.wav;*.wma;*.flac");
          if (!p.empty())
            it.music = p;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", it.music.empty() ? (fr ? "(celle du jeu)" : "(the game's)") : media::Utf8(it.music.filename().wstring()).c_str());
        if (!it.music.empty() && ImGui::SmallButton(fr ? "Retirer la musique" : "Remove the song"))
          it.music.clear();
        ImGui::TextDisabled("%s", fr ? "(ajoutée à vos musiques : dans le jeu, CRÉATIONS > Créer une entrée, choisissez ce "
                                       "catcheur puis la musique, PLAYLIST UTILISATEUR ; son volume est réglé comme celui "
                                       "des musiques du jeu)"
                                     : "(added to your songs: in the game, CREATIONS > Create an Entrance, pick this superstar, "
                                       "then the music, USER PLAYLIST; its volume is levelled like the game's own music)");
      }
      DrawName(fr, it);
    }
    // The pack.
    ImGui::SeparatorText(fr ? "Le pack" : "The pack");
    int count = 0;
    for (const auto &[id, it] : items_)
      if (it.Any()) {
        ++count;
        std::string name;
        for (const auto &s : stars_)
          if (s.first == id)
            name = s.second;
        std::string what;
        for (const auto &[on, w] : {std::pair<bool, const char *>{it.thumb.srv != nullptr, "portrait"},
                                    {!it.music.empty(), fr ? "musique" : "theme"},
                                    {!it.name.samples.empty(), fr ? "nom annoncé" : "announced name"}})
          if (on)
            what += (what.empty() ? (fr ? " : " : ": ") : ", ") + std::string(w);
        ImGui::BulletText("%s%s", name.c_str(), what.c_str());
      }
    if (!count)
      ImGui::TextDisabled("%s", fr ? "(vide)" : "(empty)");
    ImGui::SetNextItemWidth(260);
    ImGui::InputTextWithHint("##media_name", fr ? "Nom du pack" : "Pack name", name_, sizeof(name_));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(200);
    ImGui::InputTextWithHint("##media_author", fr ? "Auteur (facultatif)" : "Author (optional)", author_, sizeof(author_));
    mod_version::Input("Version##media_version", version_, sizeof(version_));
    ImGui::BeginDisabled(!count || !name_[0] || game::IsRunning());
    if (ImGui::Button(fr ? "Créer le pack et l'installer..." : "Make the pack and install it..."))
      Make(fr, mods);
    ImGui::EndDisabled();
    if (!message_.empty())
      ImGui::TextColored(message_ok_ ? green : red, "%s", message_.c_str());
  }

 private:
  struct Item {
    Bytes portraits[2][3];
    arena_page::Thumb thumb;
    fs::path music;
    NameCall name;
    bool Any() const { return thumb.srv || !music.empty() || !name.samples.empty(); }
  };

  // The name the ring announcer says.
  void DrawName(bool fr, Item &it) {
    ImGui::SeparatorText(fr ? "Son nom annoncé" : "Its announced name");
    if (ImGui::Button(fr ? "Un enregistrement (mp3, m4a, wav, wma, flac)..." : "A recording (mp3, m4a, wav, wma, flac)...")) {
      const fs::path p = arena_page::PickOpen(fr, false, fr ? L"Enregistrements" : L"Recordings", L"*.mp3;*.m4a;*.aac;*.wav;*.wma;*.flac");
      if (!p.empty()) {
        voice_.Unload();
        const float db = it.name.db;
        name_error_ = it.name.Read(p) ? "" : (fr ? "Ce fichier ne se lit pas, ou il est silencieux." : "This file can't be read, or it is silent.");
        it.name.db = db;
      }
    }
    ImGui::SameLine();
    if (it.name.samples.empty())
      ImGui::TextDisabled("%s", fr ? "(celui du jeu)" : "(the game's)");
    else
      ImGui::TextDisabled("%s, %.1f s", media::Utf8(it.name.file.filename().wstring()).c_str(), it.name.Seconds());
    if (!name_error_.empty())
      ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", name_error_.c_str());
    if (!it.name.samples.empty()) {
      ImGui::SetNextItemWidth(240);
      ImGui::SliderFloat(fr ? "Volume##name_db" : "Volume##name_db", &it.name.db, -10.0f, 6.0f, "%+.0f dB");
      if (ImGui::Button(fr ? "Écouter" : "Listen")) {
        voice_.Set(it.name.Levelled(), it.name.channels, it.name.rate);
        voice_.Play(0);
      }
      ImGui::SameLine();
      if (ImGui::Button(fr ? "Retirer le nom" : "Remove the name")) {
        voice_.Unload();
        it.name = {};
      }
    }
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s", fr ? "(l'annonceur de ring joue cet enregistrement à la place de sa présentation complète à "
                                   "l'entrée, et de son nom ailleurs, à la victoire par exemple. Les commentateurs ne "
                                   "changent pas. PC seulement.)"
                                 : "(the ring announcer plays this recording in place of his whole introduction at the "
                                   "entrance, and of his name elsewhere, such as at the win. The commentators don't change. "
                                   "PC only.)");
    ImGui::PopTextWrapPos();
  }

  void List(const disc::GameDisc &disc) {
    const auto names = disc::SuperstarNames(disc);
    for (const auto &f : disc.List("pac/ch")) {
      if (!dlc_stars::DiscStarFile(f))
        continue;
      const int id = atoi(f.c_str() + 2);
      if (auto n = names.find(id); n != names.end())
        stars_.push_back({id, dlc_stars::DiscName(id, n->second)});
    }
    // the official DLC the player installed (Jay's report n°2)
    std::set<int> have;
    for (const auto &s : stars_)
      have.insert(s.first);
    for (const auto &d : dlc_stars::List(user_root_, have))
      stars_.push_back({d.id, d.name + " (DLC)"});
    // The superstars the player added (their mods' folders; for the announced name only): numbers below 0.
    std::error_code ec;
    for (fs::directory_iterator it(mods_dir_ / ".svrmods" / "Superstars", ec), end; !ec && it != end; it.increment(ec)) {
      std::ifstream f(it->path() / "manifest.txt", std::ios::binary);
      std::string name;
      for (std::string line; std::getline(f, line);)
        if (line.rfind("name=", 0) == 0)
          name = line.substr(5, line.find_last_not_of("\r\n ") - 4);
      if (name.empty())
        continue;
      added_.push_back(pathutil::Utf8(it->path().filename()));
      stars_.push_back({-int(added_.size()), name + (fr_ ? " (ajouté)" : " (added)")});
    }
    std::sort(stars_.begin(), stars_.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
  }

  void Make(bool fr, mods::Manager &mods) {
    message_ok_ = false;
    std::wstring file;
    std::string id = "media_";
    for (unsigned char c : std::string(name_)) {
      id += std::isalnum(c) ? char(std::tolower(c)) : '_';
      file += std::isalnum(c) ? wchar_t(c) : L'_';
    }
    const fs::path save = media::PickSave(fr, (file.empty() ? L"media" : file) + L".svrmod");
    if (save.empty())
      return;
    std::string manifest = "game=wwe12\ntype=media\nid=" + id + "\nname=" + std::string(name_) + "\nversion=" + mod_version::Of(version_) + "\n";
    if (author_[0])
      manifest += std::string("author=") + author_ + "\n";
    manifest += "description=" + std::string(name_) + ", portraits, entrance themes and announced names of superstars, made with the "
                "WWE '12 Mod Maker.\n";
    std::vector<std::pair<std::string, Bytes>> entries = {{"manifest.txt", Bytes(manifest.begin(), manifest.end())}};
    for (const auto &[sid, it] : items_) {
      if (!it.name.samples.empty())
        entries.push_back({"media/names/" + (sid < 0 ? added_[size_t(-sid - 1)] : std::to_string(sid)) + ".wav", it.name.Wav()});
      const std::string dir = "media/portraits/" + std::to_string(sid) + "/";
      for (int hd = 0; hd < 2; ++hd)
        for (int k = 0; k < 3; ++k)
          if (!it.portraits[hd][k].empty())
            entries.push_back({dir + "SSF" + char('A' + k) + (hd ? "_HD.dds" : "_SD.dds"), it.portraits[hd][k]});
      if (!it.music.empty()) {
        std::ifstream f(it.music, std::ios::binary);
        Bytes song((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::string ext = pathutil::Utf8(it.music.extension());
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (!song.empty())
          entries.push_back({"media/music/" + std::to_string(sid) + ext, std::move(song)});
      }
    }
    if (!mods::Manager::WriteZip(save, entries)) {
      message_ = (fr ? "Impossible d'écrire " : "Could not write ") + media::Utf8(save.wstring());
      return;
    }
    mods.InstallFile(fr, save);
    message_ok_ = true;
    message_ = (fr ? "Pack créé et installé : " : "Pack made and installed: ") + media::Utf8(save.wstring());
  }

  ID3D11Device *device_ = nullptr;
  std::vector<std::pair<int, std::string>> stars_;
  std::map<int, Item> items_;
  std::vector<std::string> added_;  // the added superstars' mod folders: number -1 - place
  audio_out::Player voice_;
  std::string name_error_;
  bool fr_ = false;
  int star_ = -1;
  char filter_[64] = {}, name_[64] = {}, author_[64] = {}, version_[16] = {};
  std::string message_;
  bool message_ok_ = false;
};

}  // namespace media_page
