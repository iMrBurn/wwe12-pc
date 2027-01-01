// Mod Maker, "My game discs" page (docs/plan_page_arenes.md, step 1): the player's other WWE games, set once (a disc
// image or a game folder each) and kept in modmaker_discs.txt next to the Mod Maker ("title id|path" lines). The
// ports read them from there; nothing is copied. A game is told by its default.xex's title id (execution info,
// optional header 0x40006): SvR 2011 5451085D, WWE '12 54510890, WWE '13 545108B4, 2K14 545408B2, 2K15 545408B6,
// 2K16 315A07D2, 2K17 545408BA (read from the user's own discs). Also one DLC folder for all the games ("DLC|path"
// line, dlc.h): each game's packages are read over its disc.
// PS2 games (2.0, the list of Kaiko's Mod Maker, tools/ps2_*.py of the SvR 2011 PC port, MIT, KaikoClanworth1 and
// contributors): an ISO 9660 image or a folder, told by the serial in its SYSTEM.CNF ("BOOT2 = cdrom0:\SLES_520.36;1");
// kept under an id of ours, 5032xxxx ("P2"), in the same file. What is made from a PS2 disc is for the player's own
// use: never shared (Community, archive).
// PC games: a folder, told by its exe; ids of ours too, 5043xxxx ("PC"). WWE 2K19 only, its superstars (twok19.h).
#pragma once

#include "../launcher/path_utf8.h"

#include <windows.h>
#include <shobjidl.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "dlc.h"
#include "game_disc.h"
#include "imgui.h"

namespace game_discs {

namespace fs = std::filesystem;

// What the Mod Maker can bring from a game today.
enum class Can { kNo, kSoon, kYes };

struct Known {
  uint32_t title;
  const char *name;
  Can arenas, superstars;
  Can entrances = Can::kYes;
  bool ps2 = false;
  const char *serials = nullptr;  // (PS2: its discs' serials, Europe first, then USA)
  bool dlc_only = false;          // (no disc to read: its DLC only - WWE All Stars' jumbotrons)
  bool pc = false;                // (a PC game's folder)
};

inline constexpr Known kKnown[] = {
    // (SvR 2007-2010: through SvR 2011's format, after Kaiko's tools; docs/plan_svr_anciens.md)
    {0x545107E0, "WWE SmackDown vs. Raw 2007", Can::kYes, Can::kYes},
    {0x5451080B, "WWE SmackDown vs. Raw 2008", Can::kYes, Can::kYes},
    {0x54510826, "WWE SmackDown vs. Raw 2009", Can::kYes, Can::kYes},
    // (SvR 2009's engine and files; docs/etude_lowm_mod_maker.md, after Kaiko's notes. One title id for Europe and USA:
    // the Europe ISO's xex, 2026-11-28, media 59180D5B region 00FF0000)
    {0x54510838, "WWE Legends of WrestleMania", Can::kYes, Can::kYes},
    {0x54510844, "WWE SmackDown vs. Raw 2010", Can::kYes, Can::kYes},
    {0x5451085D, "WWE SmackDown vs. Raw 2011", Can::kYes, Can::kYes},
    {0x54510890, "WWE '12", Can::kNo, Can::kNo},  // (this game)
    {0x545108B4, "WWE '13", Can::kYes, Can::kYes},
    {0x545408B2, "WWE 2K14", Can::kYes, Can::kYes},
    {0x545408B6, "WWE 2K15", Can::kYes, Can::kYes},
    {0x315A07D2, "WWE 2K16", Can::kYes, Can::kYes},
    {0x545408BA, "WWE 2K17", Can::kYes, Can::kYes},
    // (Unreal Engine 3: nothing of the game converts, but its DLC's 13 jumbotrons - phase<n>/<nnn>_JumboTron.bik, Bink
    // 1, 512 x 512 - are entrance videos as they are; after Kaiko's Mod Maker, docs/OTHER_GAMES.md of the SvR 2011 PC
    // port, MIT, KaikoClanworth1 and contributors; the user 2026-12-12)
    {0x54510866, "WWE All Stars", Can::kNo, Can::kNo, Can::kNo, false, nullptr, true},
    // PlayStation 2 (serials as Kaiko's disc_list.cpp)
    {0x50320001, "WWF SmackDown! Just Bring It (PS2)", Can::kYes, Can::kYes, Can::kYes, true,
     "SLES_504.77 SLUS_203.16 SLUS_202.69 SLUS_201.22"},
    {0x50320002, "WWE SmackDown! Shut Your Mouth (PS2)", Can::kYes, Can::kYes, Can::kYes, true,
     "SLES_512.83 SLUS_204.83 SLUS_205.12"},
    {0x50320003, "WWE SmackDown! Here Comes the Pain (PS2)", Can::kYes, Can::kYes, Can::kYes, true,
     "SLES_520.36 SLUS_207.87"},
    {0x50320004, "WWE SmackDown! vs. Raw (PS2)", Can::kYes, Can::kYes, Can::kYes, true,
     "SLES_527.81 SLUS_210.60 SLUS_209.36"},
    {0x50320005, "WWE SmackDown! vs. Raw 2006 (PS2)", Can::kYes, Can::kYes, Can::kYes, true,
     "SLES_536.76 SLUS_212.86 SLUS_211.34"},
    // (SvR 2007-2010: their entrances as the 360's, svr_old_entrance.h; Create an Entrance's "Add an entrance")
    {0x50320006, "WWE SmackDown vs. Raw 2007 (PS2)", Can::kYes, Can::kYes, Can::kYes, true, "SLES_544.89 SLUS_214.27"},
    {0x50320007, "WWE SmackDown vs. Raw 2008 (PS2)", Can::kYes, Can::kYes, Can::kYes, true, "SLES_548.79 SLUS_216.45"},
    {0x50320008, "WWE SmackDown vs. Raw 2009 (PS2)", Can::kYes, Can::kYes, Can::kYes, true, "SLES_552.51 SLUS_218.10"},
    {0x50320009, "WWE SmackDown vs. Raw 2010 (PS2)", Can::kYes, Can::kYes, Can::kYes, true, "SLES_555.45 SLUS_219.01"},
    {0x5032000A, "WWE SmackDown vs. Raw 2011 (PS2)", Can::kYes, Can::kYes, Can::kNo, true, "SLES_556.35 SLUS_219.39"},
    // PC (docs/etude_2k19_mod_maker.md)
    {0x50430019, "WWE 2K19 (PC)", Can::kNo, Can::kYes, Can::kNo, false, nullptr, false, true},
};

// The PS2 game of a serial ("SLES_520.36", any case), else 0.
inline uint32_t Ps2TitleOf(std::string serial) {
  for (auto &c : serial)
    c = char(toupper(static_cast<unsigned char>(c)));
  if (serial.size() != 11)
    return 0;
  for (const auto &k : kKnown)
    if (k.ps2 && k.serials)
      for (const char *s = k.serials; *s;) {
        const char *e = strchr(s, ' ');
        const size_t n = e ? size_t(e - s) : strlen(s);
        if (n == serial.size() && memcmp(s, serial.data(), n) == 0)
          return k.title;
        s += n + (e ? 1 : 0);
      }
  return 0;
}

// The serial in a PS2 disc's SYSTEM.CNF ("BOOT2 = cdrom0:\SLES_520.36;1"), else "".
inline std::string Ps2Serial(const std::vector<uint8_t> &cnf) {
  const std::string s(cnf.begin(), cnf.end());
  size_t at = s.find("BOOT2");
  if (at == std::string::npos)
    return {};
  const size_t line_end = s.find_first_of("\r\n", at);
  const std::string line = s.substr(at, line_end == std::string::npos ? std::string::npos : line_end - at);
  size_t b = line.find_last_of("\\:/");
  if (b == std::string::npos)
    return {};
  std::string id = line.substr(b + 1);
  if (const size_t semi = id.find(';'); semi != std::string::npos)
    id.resize(semi);
  while (!id.empty() && (id.back() == ' ' || id.back() == '\t'))
    id.pop_back();
  return id;
}

inline const Known *Find(uint32_t title) {
  for (const auto &k : kKnown)
    if (k.title == title)
      return &k;
  return nullptr;
}

inline std::string U8(const fs::path &p) {
  const auto s = p.u8string();
  return std::string(s.begin(), s.end());
}

// The title id of the game in an ISO or a folder (a PS2 disc: our id for its serial); 0 when it has no readable
// default.xex / SYSTEM.CNF.
inline bool IsTwok19(const fs::path &p) {
  std::error_code ec;
  return fs::exists(p / "WWE2K19_x64.exe", ec) && fs::is_directory(p / "pac" / "ch", ec);
}
inline uint32_t TitleOf(const fs::path &p) {
  if (IsTwok19(p))
    return 0x50430019;
  disc::GameDisc d;
  std::vector<uint8_t> x;
  if (!d.OpenPath(p))
    return 0;
  if (!d.Read("default.xex", x)) {
    std::vector<uint8_t> cnf;
    return d.Read("SYSTEM.CNF", cnf) ? Ps2TitleOf(Ps2Serial(cnf)) : 0;
  }
  if (x.size() < 24 || memcmp(x.data(), "XEX2", 4) != 0)
    return 0;
  const auto be = [&](size_t o) {
    return o + 4 <= x.size() ? uint32_t(x[o]) << 24 | x[o + 1] << 16 | x[o + 2] << 8 | x[o + 3] : 0u;
  };
  const uint32_t n = be(20);
  for (uint32_t k = 0; k < n && 24 + 8 * size_t(k) + 8 <= x.size(); ++k)
    if (be(24 + 8 * size_t(k)) == 0x40006)
      return be(size_t(be(28 + 8 * size_t(k))) + 12);
  return 0;
}

struct Disc {
  uint32_t title = 0;
  fs::path path;
};

class Discs {
 public:
  void Load(const fs::path &file) {
    file_ = file;
    list_.clear();
    std::ifstream f(file);
    std::string line;
    fs::path dlc_root;
    std::vector<std::pair<uint32_t, fs::path>> own;
    while (std::getline(f, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' '))  // (a file saved with Windows line ends)
        line.pop_back();
      const size_t bar = line.find('|');
      if (bar == std::string::npos)
        continue;
      if (line.compare(0, bar, "DLC") == 0) {
        const std::string u = line.substr(bar + 1);
        dlc_root = fs::path(std::u8string(u.begin(), u.end()));
        continue;
      }
      if (line.compare(0, 4, "DLC ") == 0) {  // (a game's own: "DLC <title id>|path")
        const std::string u = line.substr(bar + 1);
        own.push_back({uint32_t(strtoul(line.substr(4, bar - 4).c_str(), nullptr, 16)),
                       fs::path(std::u8string(u.begin(), u.end()))});
        continue;
      }
      Disc d;
      d.title = uint32_t(strtoul(line.substr(0, bar).c_str(), nullptr, 16));
      const std::string u = line.substr(bar + 1);
      d.path = fs::path(std::u8string(u.begin(), u.end()));
      if (d.title)
        list_.push_back(d);
    }
    dlc_.Scan(dlc_root);
    for (const auto &[t, p] : own)
      dlc_.Add(t, p);
  }

  // A game's DLC put over its disc (GameDisc::on_open, set by the Mod Maker): the game told by its disc's path.
  void Attach(disc::GameDisc &g, const fs::path &p) const {
    std::error_code ec;
    for (const auto &d : list_)
      if (d.path == p || fs::equivalent(d.path, p, ec))
        if (auto l = dlc_.For(d.title))
          g.AddLayer(l);
  }
  const dlc::Library &Dlc() const { return dlc_; }

  size_t Count() const { return list_.size(); }  // (the discs added)
  // The disc of a game (its title id), else an empty path.
  fs::path PathOf(uint32_t title) const {
    for (const auto &d : list_)
      if (d.title == title)
        return d.path;
    return {};
  }

  // A disc image or a game folder: added (or put in place of the same game's), "" or why not.
  std::string Add(bool fr, const fs::path &p) {
    const uint32_t title = TitleOf(p);
    if (!title || !Find(title))
      return fr ? "Pas un jeu WWE reconnu : ni un jeu Xbox 360 (default.xex), ni un disque PS2 de la liste (SYSTEM.CNF), ni le dossier de WWE 2K19 (PC)."
                : "Not a known WWE game: neither an Xbox 360 game (default.xex), nor a PS2 disc of the list (SYSTEM.CNF), nor WWE 2K19's folder (PC).";
    if (title == 0x54510890)
      return fr ? "C'est WWE '12 : le Mod Maker le lit déjà à côté du jeu." : "That's WWE '12: the Mod Maker reads it "
                                                                              "next to the game already.";
    list_.erase(std::remove_if(list_.begin(), list_.end(), [&](const Disc &d) { return d.title == title; }),
                list_.end());
    list_.push_back({title, p});
    std::sort(list_.begin(), list_.end(), [](const Disc &a, const Disc &b) { return Order(a.title) < Order(b.title); });
    Save();
    return {};
  }

  // Every ISO, and every folder holding a default.xex or a SYSTEM.CNF, under `root` (three levels down): the WWE games
  // among them. In the background (a PS2 or 360 image is gigabytes, a folder of them takes a while): Draw shows the
  // progress and adds what was found when it ends.
  void StartScan(const fs::path &root) {
    if (scan_ && !scan_->done)
      return;
    auto s = std::make_shared<ScanState>();
    scan_ = s;
    scan_applied_ = false;
    std::thread([s, root] {
      std::vector<fs::path> found;
      std::error_code ec;
      for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
           !ec && it != end; it.increment(ec)) {
        if (it.depth() > 2) {
          it.disable_recursion_pending();
          continue;
        }
        const fs::path p = it->path();
        std::string ext = pathutil::Utf8(p.extension());
        for (auto &c : ext)
          c = char(tolower(static_cast<unsigned char>(c)));
        const bool iso = it->is_regular_file(ec) && ext == ".iso";
        const bool folder =
            it->is_directory(ec) && (fs::exists(p / "default.xex", ec) || fs::exists(p / "SYSTEM.CNF", ec) || IsTwok19(p));
        if (!iso && !folder)
          continue;
        found.push_back(p);
        s->total = int(found.size());
        if (folder)
          it.disable_recursion_pending();
      }
      s->listed = true;
      for (const auto &p : found) {
        const uint32_t title = TitleOf(p);
        {
          std::lock_guard<std::mutex> l(s->m);
          if (title)
            s->games.emplace_back(title, p);
        }
        ++s->checked;
      }
      s->done = true;
    }).detach();
  }
  bool Scanning() const { return scan_ && !scan_->done; }

  void Draw(bool fr) {
    ImGui::TextWrapped("%s", fr ? "Vos autres jeux WWE, ajoutés une fois : l'image du disque (.iso) ou le dossier du "
                                  "jeu. Les pages ARÈNES et NOUVEAU s'en servent pour porter leurs arènes et leurs "
                                  "catcheurs. Rien n'est copié : le Mod Maker lit vos fichiers au moment du portage."
                                : "Your other WWE games, added once: the disc image (.iso) or the game's folder. The "
                                  "ARENAS and NEW SUPERSTAR pages port their arenas and superstars from them. Nothing "
                                  "is copied: the Mod Maker reads your files when it ports.");
    ImGui::Dummy(ImVec2(0, 6));
    if (ImGui::Button(fr ? "Ajouter un ISO..." : "Add an ISO...")) {
      const fs::path p = Pick(fr, false);
      if (!p.empty())
        note_ = Add(fr, p), note_ok_ = note_.empty(), note_ = note_ok_ ? (fr ? "Ajouté." : "Added.") : note_;
    }
    ImGui::SameLine();
    if (ImGui::Button(fr ? "Ajouter un dossier de jeu..." : "Add a game folder...")) {
      const fs::path p = Pick(fr, true);
      if (!p.empty())
        note_ = Add(fr, p), note_ok_ = note_.empty(), note_ = note_ok_ ? (fr ? "Ajouté." : "Added.") : note_;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(Scanning());
    if (ImGui::Button(fr ? "Chercher mes disques dans un dossier..." : "Find my discs in a folder...")) {
      const fs::path p = Pick(fr, true);
      if (!p.empty()) {
        note_.clear();
        StartScan(p);
      }
    }
    ImGui::EndDisabled();
    if (scan_ && !scan_applied_) {
      if (!scan_->done) {
        const int total = scan_->total, checked = scan_->checked;
        char b[96];
        if (!scan_->listed)
          snprintf(b, sizeof(b), fr ? "%d trouvé(s)..." : "%d found...", total);
        else
          snprintf(b, sizeof(b), fr ? "%d / %d lu(s)" : "%d / %d read", checked, total);
        ImGui::ProgressBar(scan_->listed && total ? float(checked) / float(total) : 0.0f, ImVec2(360, 0), b);
      } else {
        int added = 0;
        {
          std::lock_guard<std::mutex> l(scan_->m);
          for (const auto &[title, p] : scan_->games)
            if (Find(title) && title != 0x54510890 && PathOf(title).empty() && Add(fr, p).empty())
              ++added;
        }
        scan_applied_ = true;
        char b[160];
        snprintf(b, sizeof(b), fr ? "%d jeu(x) trouvé(s) et ajouté(s)." : "%d game(s) found and added.", added);
        note_ = b;
        note_ok_ = added > 0;
      }
    }
    // The DLC folder, for all the games.
    ImGui::Dummy(ImVec2(0, 4));
    if (ImGui::Button(fr ? "Dossier commun des DLC (facultatif)..." : "Common DLC folder (optional)...")) {
      const fs::path p = Pick(fr, true);
      if (!p.empty()) {
        dlc_.Scan(p);
        Save();
        int packs = 0;
        for (const auto &k : kKnown)
          if (auto g = dlc_.For(k.title))
            packs += int(g->Packs().size());
        char b[160];
        snprintf(b, sizeof(b), fr ? "%d paquet(s) de DLC trouvé(s)." : "%d DLC package(s) found.", packs);
        note_ = b;
        note_ok_ = packs > 0;
      }
    }
    ImGui::SameLine();
    if (dlc_.Root().empty())
      ImGui::TextDisabled("%s", fr ? "(aucun ; plus simple : le bouton « + DLC » de chaque jeu, là où sont ses DLC)"
                                   : "(none; easier: each game's \"+ DLC\" button, where its DLC is)");
    else
      ImGui::TextUnformatted(U8(dlc_.Root()).c_str());
    if (!note_.empty())
      ImGui::TextColored(note_ok_ ? ImVec4(0.55f, 0.85f, 0.45f, 1.0f) : ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                         note_.c_str());
    ImGui::Dummy(ImVec2(0, 8));
    int remove = -1;
    for (const int kind : {0, 1, 2}) {
      const bool ps2 = kind == 1, pc = kind == 2;
      ImGui::SeparatorText(ps2 ? "PlayStation 2" : pc ? "PC" : "Xbox 360");
      if (pc)
        ImGui::TextDisabled("%s", fr ? "Votre propre jeu installé : choisissez son dossier (celui de WWE2K19_x64.exe). Ce qu'on "
                                       "en tire reste pour vous : jamais partagé."
                                     : "Your own installed game: choose its folder (the one of WWE2K19_x64.exe). What is made "
                                       "from it stays yours: never shared.");
      if (ps2)
        ImGui::TextDisabled("%s", fr ? "Votre propre disque PS2 (.iso) ou son dossier. Ce qu'on en tire reste pour vous : "
                                       "jamais partagé (COMMUNAUTÉ)."
                                     : "Your own PS2 disc (.iso) or its folder. What is made from it stays yours: never "
                                       "shared (COMMUNITY).");
      if (!ImGui::BeginTable(ps2 ? "discs_ps2" : pc ? "discs_pc" : "discs", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
        continue;
      ImGui::TableSetupColumn(fr ? "Jeu" : "Game", ImGuiTableColumnFlags_WidthFixed, 280);
      ImGui::TableSetupColumn(fr ? "Arènes" : "Arenas", ImGuiTableColumnFlags_WidthFixed, 70);
      ImGui::TableSetupColumn(fr ? "Catcheurs" : "Superstars", ImGuiTableColumnFlags_WidthFixed, 80);
      ImGui::TableSetupColumn(fr ? "Entrées" : "Entrances", ImGuiTableColumnFlags_WidthFixed, 70);
      ImGui::TableSetupColumn("DLC", ImGuiTableColumnFlags_WidthFixed, 170);
      ImGui::TableSetupColumn(fr ? "Où" : "Where");
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 150);
      ImGui::TableHeadersRow();
      for (const auto &k : kKnown) {
        if (k.title == 0x54510890 || k.ps2 != ps2 || k.pc != pc)
          continue;
        const fs::path p = PathOf(k.title);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(k.name);
        for (Can c : {k.arenas, k.superstars, k.entrances}) {
          ImGui::TableNextColumn();
          if (c == Can::kYes)
            ImGui::TextColored(ImVec4(0.55f, 0.85f, 0.45f, 1.0f), "%s", fr ? "oui" : "yes");
          else
            ImGui::TextDisabled("%s", c == Can::kSoon ? (fr ? "bientôt" : "coming") : "-");
        }
        ImGui::TableNextColumn();
        ImGui::PushID(int(k.title) ^ 0x5A5A);
        if (const auto g = ps2 || pc ? nullptr : dlc_.For(k.title)) {
          if (k.dlc_only)
            ImGui::Text(fr ? "%d paquet(s)" : "%d package(s)", int(g->Packs().size()));
          else
            ImGui::Text(fr ? "%d catcheur(s), %d arène(s)" : "%d superstar(s), %d arena(s)", g->Superstars(), g->Arenas());
          if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            for (const auto &pk : g->Packs())
              ImGui::Text("%s : %d / %d", pk.name.c_str(), pk.superstars, pk.arenas);
            ImGui::EndTooltip();
          }
        } else {
          ImGui::TextDisabled("-");
        }
        // (its DLC where the player keeps it, no folder to make: the user 2026-12-12)
        if (!ps2 && !pc) {
          if (ImGui::SmallButton(fr ? "+ DLC" : "+ DLC"))
            ImGui::OpenPopup("dlc_add");
          if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", fr ? "Ajoutez les DLC de ce jeu, là où ils sont : les fichiers des paquets (console) "
                                         "ou leurs dossiers (déjà extraits, Xenia...)."
                                       : "Add this game's DLC where it is: the packages' files (console) or their "
                                         "folders (already extracted, Xenia...).");
          if (ImGui::BeginPopup("dlc_add")) {
            int got = -1;
            if (ImGui::Selectable(fr ? "Des fichiers de paquets..." : "Package files...")) {
              got = 0;
              for (const auto &f : PickFiles(fr))
                got += dlc_.Add(k.title, f);
            }
            if (ImGui::Selectable(fr ? "Un dossier..." : "A folder...")) {
              const fs::path d = Pick(fr, true);
              got = d.empty() ? -1 : dlc_.Add(k.title, d);
            }
            const bool any = std::any_of(dlc_.Extras().begin(), dlc_.Extras().end(),
                                         [&](const auto &e) { return e.first == k.title; });
            if (any && ImGui::Selectable(fr ? "Retirer les DLC ajoutés ici" : "Remove the DLC added here")) {
              dlc_.Clear(k.title);
              Save();
            }
            if (got >= 0) {
              Save();
              char b[160];
              snprintf(b, sizeof(b), fr ? "%s : %d paquet(s) de DLC ajouté(s)." : "%s: %d DLC package(s) added.", k.name,
                       got);
              note_ = b;
              note_ok_ = got > 0;
            }
            ImGui::EndPopup();
          }
          if (k.dlc_only && dlc_.For(k.title)) {
            ImGui::SameLine();
            if (ImGui::SmallButton(fr ? "Jumbotrons..." : "Jumbotrons...")) {
              const fs::path to = Pick(fr, true);
              if (!to.empty()) {
                const int n = SaveJumbotrons(to);
                char b[200];
                snprintf(b, sizeof(b),
                         fr ? "%d vidéo(s) enregistrée(s) : prenez-en une dans VIDÉOS D'ENTRÉE (Vidéo ou image...)."
                            : "%d movie(s) saved: pick one in ENTRANCE VIDEOS (Video or picture...).",
                         n);
                note_ = b;
                note_ok_ = n > 0;
              }
            }
          }
        }
        ImGui::PopID();
        ImGui::TableNextColumn();
        std::error_code ec;
        if (k.dlc_only) {
          ImGui::TextDisabled("%s", fr ? "pas de disque : ses DLC seulement (+ DLC)" : "no disc: its DLC only (+ DLC)");
          ImGui::TableNextColumn();
          continue;
        }
        if (p.empty())
          ImGui::TextDisabled("%s", fr ? "non réglé" : "not set");
        else if (!fs::exists(p, ec))
          ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s %s", fr ? "introuvable :" : "missing:",
                             U8(p).c_str());
        else
          ImGui::TextUnformatted(U8(p).c_str());
        ImGui::TableNextColumn();
        ImGui::PushID(int(k.title));
        if (ImGui::SmallButton(p.empty() ? (fr ? "Choisir..." : "Choose...") : (fr ? "Changer..." : "Change..."))) {
          const fs::path q = Pick(fr, pc);
          if (!q.empty()) {
            const uint32_t got = TitleOf(q);
            if (got && got != k.title && Find(got))
              note_ = std::string(fr ? "Ce disque est " : "This disc is ") + Find(got)->name +
                      (fr ? ", pas " : ", not ") + k.name + ".",
              note_ok_ = false;
            else
              note_ = Add(fr, q), note_ok_ = note_.empty(), note_ = note_ok_ ? (fr ? "Ajouté." : "Added.") : note_;
          }
        }
        if (!p.empty()) {
          ImGui::SameLine();
          if (ImGui::SmallButton(fr ? "Retirer" : "Remove"))
            remove = int(&k - kKnown);
        }
        ImGui::PopID();
      }
      ImGui::EndTable();
      ImGui::Dummy(ImVec2(0, 6));
    }
    if (remove >= 0) {
      const uint32_t t = kKnown[remove].title;
      list_.erase(std::remove_if(list_.begin(), list_.end(), [&](const Disc &d) { return d.title == t; }),
                  list_.end());
      Save();
    }
  }

 private:
  static int Order(uint32_t title) {
    for (int i = 0; i < int(std::size(kKnown)); ++i)
      if (kKnown[i].title == title)
        return i;
    return 99;
  }

  void Save() const {
    std::ofstream f(file_, std::ios::trunc);
    for (const auto &d : list_) {
      char t[16];
      snprintf(t, sizeof(t), "%08X", d.title);
      f << t << '|' << U8(d.path) << '\n';
    }
    if (!dlc_.Root().empty())
      f << "DLC|" << U8(dlc_.Root()) << '\n';
    for (const auto &[title, p] : dlc_.Extras()) {
      char t[16];
      snprintf(t, sizeof(t), "%08X", title);
      f << "DLC " << t << '|' << U8(p) << '\n';
    }
  }

  static fs::path Pick(bool fr, bool folder) {
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
      return {};
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    if (folder) {
      dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    } else {
      const COMDLG_FILTERSPEC filter[] = {{fr ? L"Image du jeu (*.iso)" : L"Game image (*.iso)", L"*.iso"},
                                          {L"*.*", L"*.*"}};
      dlg->SetFileTypes(2, filter);
      dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    }
    fs::path picked;
    if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
      IShellItem *item = nullptr;
      if (SUCCEEDED(dlg->GetResult(&item))) {
        PWSTR q = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &q))) {
          picked = q;
          CoTaskMemFree(q);
        }
        item->Release();
      }
    }
    dlg->Release();
    return picked;
  }

  // DLC packages (files, several at once).
  static std::vector<fs::path> PickFiles(bool fr) {
    std::vector<fs::path> out;
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
      return out;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT);
    dlg->SetTitle(fr ? L"Les paquets de DLC de ce jeu" : L"This game's DLC packages");
    if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
      IShellItemArray *items = nullptr;
      if (SUCCEEDED(dlg->GetResults(&items))) {
        DWORD n = 0;
        items->GetCount(&n);
        for (DWORD i = 0; i < n; ++i) {
          IShellItem *item = nullptr;
          PWSTR q = nullptr;
          if (SUCCEEDED(items->GetItemAt(i, &item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &q))) {
            out.push_back(q);
            CoTaskMemFree(q);
          }
          if (item)
            item->Release();
        }
        items->Release();
      }
    }
    dlg->Release();
    return out;
  }

  // WWE All Stars' jumbotrons (its DLC's *_JumboTron.bik) copied to a folder: how many.
  int SaveJumbotrons(const fs::path &to) const {
    const auto g = dlc_.For(0x54510866);
    if (!g)
      return 0;
    int n = 0;
    std::error_code ec;
    for (const auto &f : g->Files()) {
      const std::string low = dlc::Lower(f);
      if (low.size() < 4 || low.compare(low.size() - 4, 4, ".bik") != 0)
        continue;
      std::vector<uint8_t> b;
      const std::string name = f.substr(f.find_last_of('/') + 1);
      const fs::path out = to / fs::path(std::u8string(name.begin(), name.end()));
      if (fs::exists(out, ec) || !g->Read(f, b) || b.empty())
        continue;
      std::ofstream o(out, std::ios::binary);
      o.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size()));
      n += o.good() ? 1 : 0;
    }
    return n;
  }

  struct ScanState {
    std::atomic<int> total{0}, checked{0};
    std::atomic<bool> listed{false}, done{false};
    std::mutex m;
    std::vector<std::pair<uint32_t, fs::path>> games;
  };
  std::shared_ptr<ScanState> scan_;
  bool scan_applied_ = false;

  fs::path file_;
  std::vector<Disc> list_;
  dlc::Library dlc_;
  std::string note_;
  bool note_ok_ = false;
};

}  // namespace game_discs
