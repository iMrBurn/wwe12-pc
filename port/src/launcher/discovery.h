// MODS > DISCOVERY: a read-only browser of community mod repositories (GitHub), in the style of Kaiko's launcher
// (search, type filter, sort, a grid of 24 thumbnails per page, a detail page, Install).
//
// Nothing is read from the network until the player has clicked "Look at the community repositories" (consent file
// shared with the Mod Maker, community_index.h); every download asks again; the file must match the index's size and
// SHA-256; the install itself is mods.h's, with the extra refusals of Manager::InstallDownloaded (private=1, programs,
// game files). Read-only: nothing is ever sent. No wwe12.toml key. The repositories are listed in community_index.h.
//
// Threads: ONE worker runs the network jobs (index, thumbnails, pictures, the download); the screen (ImGui thread)
// makes the textures and calls the install, so Direct3D and the mods folder are touched from one thread only.
#pragma once

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "imgui.h"
#include "../common/community_index.h"

namespace discovery {

namespace fs = std::filesystem;

struct Hooks {
  // bytes of a PNG / JPG -> a texture id for ImGui (false = not an image or too big)
  std::function<bool(const std::vector<uint8_t> &, intptr_t &, int &, int &)> make_texture;
  // installs the downloaded .svrmod (mods.h InstallDownloaded); message = the result in words
  std::function<bool(const fs::path &, std::string &)> install;
  std::function<bool()> game_running;
  std::function<bool(const std::string &)> installed;  // a mod with this id is installed
};

class Browser {
 public:
  ~Browser() {
    {
      std::lock_guard<std::mutex> l(q_mutex_);
      quit_ = true;
    }
    q_cv_.notify_all();
    if (worker_.joinable())
      worker_.join();
  }

  void Init(const fs::path &exe_dir, Hooks hooks) {
    exe_dir_ = exe_dir;
    cache_dir_ = exe_dir / "discovery_cache";
    hooks_ = std::move(hooks);
    consent_ = community::ConsentGiven(exe_dir_);
  }

  void Draw(bool fr) {
    fr_ = fr;
    PollDownload();
    if (!consent_) {
      DrawConsent();
      return;
    }
    if (repos_.empty())
      repos_ = community::Repos();
    if (repos_.empty()) {
      ImGui::TextWrapped("%s", L("No community repository is set up in this version yet. The first one will come with an update.",
                                 "Aucun dépôt de la communauté n'est encore prévu dans cette version. Le premier viendra avec une mise à jour."));
      ImGui::Dummy(ImVec2(0, 6));
      if (ImGui::SmallButton(L("Take back my consent", "Retirer mon accord")))
        SetConsent(false);
      return;
    }
    if (index_state_ == 0)
      StartLoad();
    if (!sel_id_.empty()) {
      DrawDetail();
      return;
    }
    DrawList();
  }

 private:
  // ---- state ----------------------------------------------------------------------------------------------------
  fs::path exe_dir_, cache_dir_;
  Hooks hooks_;
  bool fr_ = false;
  bool consent_ = false;
  std::vector<community::Repo> repos_;

  std::mutex mutex_;  // everything below up to the queue
  int index_state_ = 0;  // 0 not asked, 1 loading, 2 ready, 3 failed
  std::vector<community::Entry> entries_;
  int skipped_ = 0, for_modmaker_ = 0;
  std::string status_;       // the last problem or note, shown under the bar
  std::string cache_note_;   // "from the copy of <date>" when the network failed

  struct Thumb {
    int state = 0;  // 0 none, 1 asked, 2 bytes ready (texture to make), 3 texture, 4 failed
    std::vector<uint8_t> bytes;
    intptr_t tex = 0;
    int w = 0, h = 0;
  };
  std::map<std::string, Thumb> thumbs_;

  // the screen
  char search_[96] = {};
  int type_filter_ = 0;  // 0 = all, else index in types_ + 1
  int sort_ = 0;         // 0 newest, 1 name, 2 author
  int page_ = 0;
  std::string sel_id_;
  int sel_repo_ = 0;
  int sel_pic_ = 0;
  bool ask_install_ = false;

  // the download
  std::atomic<int> dl_state_{0};  // 0 idle, 1 downloading, 2 file ready to install, 3 failed
  std::atomic<float> dl_progress_{0};
  std::string dl_msg_;  // (under mutex_)
  fs::path dl_file_;
  std::string dl_id_;
  bool dl_ok_ = false;

  // the worker
  std::thread worker_;
  std::mutex q_mutex_;
  std::condition_variable q_cv_;
  std::deque<std::function<void()>> queue_;
  bool quit_ = false;

  const char *L(const char *en, const char *fr) const { return fr_ ? fr : en; }

  void Post(std::function<void()> job) {
    {
      std::lock_guard<std::mutex> l(q_mutex_);
      if (!worker_.joinable())
        worker_ = std::thread([this] { Work(); });
      queue_.push_back(std::move(job));
    }
    q_cv_.notify_one();
  }
  void Work() {
    for (;;) {
      std::function<void()> job;
      {
        std::unique_lock<std::mutex> l(q_mutex_);
        q_cv_.wait(l, [this] { return quit_ || !queue_.empty(); });
        if (quit_)
          return;
        job = std::move(queue_.front());
        queue_.pop_front();
      }
      job();
    }
  }

  void SetConsent(bool on) {
    community::SetConsent(exe_dir_, on);
    consent_ = on;
    if (!on) {
      std::lock_guard<std::mutex> l(mutex_);
      index_state_ = 0;
      entries_.clear();
      sel_id_.clear();
    }
  }

  // ---- the index --------------------------------------------------------------------------------------------------

  void StartLoad() {
    {
      std::lock_guard<std::mutex> l(mutex_);
      index_state_ = 1;
      status_.clear();
      cache_note_.clear();
    }
    const std::vector<community::Repo> repos = repos_;
    const fs::path cache = cache_dir_;
    Post([this, repos, cache] {
      std::vector<community::Entry> all;
      int skipped = 0, for_mm = 0;
      std::string problems, cache_note;
      std::error_code ec;
      fs::create_directories(cache, ec);
      for (size_t r = 0; r < repos.size(); ++r) {
        std::vector<uint8_t> bytes;
        std::string err;
        const fs::path cfile = cache / ("index_" + std::to_string(r) + ".json");
        bool from_cache = false;
        if (!community::Fetch(repos[r], "index.json", community::kMaxIndexBytes, bytes, err)) {
          std::ifstream in(cfile, std::ios::binary);
          std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
          if (!text.empty()) {
            bytes.assign(text.begin(), text.end());
            from_cache = true;
            cache_note = repos[r].name + ": " + err;
          } else {
            problems += repos[r].name + ": " + err + "\n";
            continue;
          }
        }
        community::Index idx;
        if (!community::ParseIndex(std::string(bytes.begin(), bytes.end()), idx, err)) {
          problems += repos[r].name + ": " + err + "\n";
          continue;
        }
        if (!from_cache) {
          std::ofstream out(cfile, std::ios::binary | std::ios::trunc);
          out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        }
        skipped += idx.skipped;
        for (community::Entry &e : idx.entries) {
          if (e.ForModMaker()) {
            ++for_mm;
            continue;
          }
          e.repo = r;
          all.push_back(std::move(e));
        }
      }
      std::lock_guard<std::mutex> l(mutex_);
      entries_ = std::move(all);
      skipped_ = skipped;
      for_modmaker_ = for_mm;
      status_ = problems;
      cache_note_ = cache_note;
      index_state_ = (problems.empty() || !entries_.empty()) ? 2 : 3;
    });
  }

  // ---- pictures ---------------------------------------------------------------------------------------------------

  // The thumbnail / picture `rel` of repository `repo`: asked once, made into a texture here when its bytes arrive.
  const Thumb *Picture(const std::string &key, size_t repo, const std::string &rel, uint64_t cap) {
    if (rel.empty())
      return nullptr;
    Thumb *t = nullptr;
    {
      std::lock_guard<std::mutex> l(mutex_);
      t = &thumbs_[key];  // (std::map: the address stays valid)
      if (t->state == 0) {
        t->state = 1;
        const community::Repo r = repos_[repo];
        Post([this, key, r, rel, cap] {
          std::vector<uint8_t> bytes;
          std::string err;
          const bool ok = community::Fetch(r, rel, cap, bytes, err);
          std::lock_guard<std::mutex> l2(mutex_);
          Thumb &th = thumbs_[key];
          th.bytes = std::move(bytes);
          th.state = ok ? 2 : 4;
        });
      }
      if (t->state == 2) {
        intptr_t tex = 0;
        int w = 0, h = 0;
        if (hooks_.make_texture && hooks_.make_texture(t->bytes, tex, w, h)) {
          t->tex = tex;
          t->w = w;
          t->h = h;
          t->state = 3;
        } else {
          t->state = 4;
        }
        t->bytes.clear();
        t->bytes.shrink_to_fit();
      }
    }
    return t->state == 3 ? t : nullptr;
  }

  // ---- the screens --------------------------------------------------------------------------------------------------

  void DrawConsent() {
    ImGui::TextWrapped("%s", L("DISCOVERY shows mods made by players and shared on GitHub.",
                               "DISCOVERY montre des mods faits par des joueurs et partagés sur GitHub."));
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextWrapped("%s",
                       L("Nothing is read from the internet until you click the button below. Then the launcher reads the list of mods "
                         "(a small text file) and the thumbnails of the page you look at, from raw.githubusercontent.com. It sends nothing "
                         "about you. A mod is downloaded only when you click Install and confirm.",
                         "Rien n'est lu sur internet tant que vous n'avez pas cliqué sur le bouton ci-dessous. Ensuite le launcher lit la "
                         "liste des mods (un petit fichier texte) et les vignettes de la page que vous regardez, sur raw.githubusercontent.com. "
                         "Il n'envoie rien sur vous. Un mod n'est téléchargé que si vous cliquez sur Installer et confirmez."));
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s",
                       L("These mods are made by players and are not checked by us. A mod can never contain a program: the launcher "
                         "refuses those, and every file is checked against the list's SHA-256. Install only what you trust.",
                         "Ces mods sont faits par des joueurs et ne sont pas vérifiés par nous. Un mod ne peut jamais contenir de programme : "
                         "le launcher les refuse, et chaque fichier est vérifié avec le SHA-256 de la liste. N'installez que ce en quoi vous avez confiance."));
    ImGui::Dummy(ImVec2(0, 8));
    if (ImGui::Button(L("Look at the community repositories (GitHub)", "Voir les dépôts de la communauté (GitHub)")))
      SetConsent(true);
  }

  static std::string LowerStr(std::string s) { return community::Lower(std::move(s)); }

  bool Matches(const community::Entry &e, const std::string &needle, const std::string &type) const {
    if (!type.empty() && !e.HasType(type.c_str()))
      return false;
    if (needle.empty())
      return true;
    if (LowerStr(e.name).find(needle) != std::string::npos || LowerStr(e.author).find(needle) != std::string::npos)
      return true;
    for (const std::string &t : e.tags)
      if (LowerStr(t).find(needle) != std::string::npos)
        return true;
    return false;
  }

  void DrawList() {
    std::unique_lock<std::mutex> lock(mutex_);
    std::vector<std::string> types;
    for (const community::Entry &e : entries_)
      for (const std::string &t : e.types)
        if (std::find(types.begin(), types.end(), t) == types.end())
          types.push_back(t);
    std::sort(types.begin(), types.end());
    const int state = index_state_;
    const std::string status = status_, cache_note = cache_note_;
    const int skipped = skipped_, for_mm = for_modmaker_;
    lock.unlock();

    ImGui::SetNextItemWidth(220);
    if (ImGui::InputTextWithHint("##dsearch", L("Search name, author, tag", "Chercher nom, auteur, tag"), search_, sizeof search_))
      page_ = 0;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130);
    const std::string all_label = L("All types", "Tous les types");
    const std::string cur = type_filter_ > 0 && type_filter_ <= int(types.size()) ? types[size_t(type_filter_ - 1)] : all_label;
    if (ImGui::BeginCombo("##dtype", cur.c_str())) {
      if (ImGui::Selectable(all_label.c_str(), type_filter_ == 0)) {
        type_filter_ = 0;
        page_ = 0;
      }
      for (size_t i = 0; i < types.size(); ++i)
        if (ImGui::Selectable(types[i].c_str(), type_filter_ == int(i) + 1)) {
          type_filter_ = int(i) + 1;
          page_ = 0;
        }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140);
    const char *sorts_en[] = {"Newest", "Name A-Z", "Author"};
    const char *sorts_fr[] = {"Plus récents", "Nom A-Z", "Auteur"};
    if (ImGui::BeginCombo("##dsort", (fr_ ? sorts_fr : sorts_en)[sort_])) {
      for (int i = 0; i < 3; ++i)
        if (ImGui::Selectable((fr_ ? sorts_fr : sorts_en)[i], sort_ == i)) {
          sort_ = i;
          page_ = 0;
        }
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::SmallButton(L("Refresh", "Actualiser")))
      StartLoad();
    ImGui::SameLine();
    if (ImGui::SmallButton(L("Take back my consent", "Retirer mon accord")))
      SetConsent(false);

    if (state == 1 || state == 0) {
      ImGui::TextDisabled("%s", L("Reading the list...", "Lecture de la liste..."));
      return;
    }
    if (!cache_note.empty())
      ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s %s", L("Offline, showing the last list read:", "Hors ligne, dernière liste lue :"), cache_note.c_str());
    if (!status.empty())
      ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", status.c_str());
    if (state == 3)
      return;

    // the matching entries, sorted
    std::vector<size_t> shown;
    {
      std::lock_guard<std::mutex> l(mutex_);
      const std::string needle = LowerStr(search_);
      const std::string type = type_filter_ > 0 && type_filter_ <= int(types.size()) ? types[size_t(type_filter_ - 1)] : std::string();
      for (size_t i = 0; i < entries_.size(); ++i)
        if (Matches(entries_[i], needle, type))
          shown.push_back(i);
      std::stable_sort(shown.begin(), shown.end(), [&](size_t a, size_t b) {
        const community::Entry &x = entries_[a], &y = entries_[b];
        if (sort_ == 1)
          return LowerStr(x.name) < LowerStr(y.name);
        if (sort_ == 2)
          return LowerStr(x.author) < LowerStr(y.author);
        return (x.updated.empty() ? x.created : x.updated) > (y.updated.empty() ? y.created : y.updated);
      });
    }
    constexpr int kPerPage = 24;
    const int pages = std::max(1, int((shown.size() + kPerPage - 1) / kPerPage));
    page_ = std::clamp(page_, 0, pages - 1);
    {
      std::lock_guard<std::mutex> l(mutex_);
      if (entries_.empty()) {  // an empty list is not an error
        ImGui::Dummy(ImVec2(0, 4));
        ImGui::TextUnformatted(L("No community mods yet.", "Pas encore de mods de la communauté."));
        ImGui::TextDisabled("%s", L("Share yours: see docs/SHARING_MODS.md in the project's GitHub repository (iMrBurn/wwe12-pc).",
                                    "Partagez les vôtres : voir docs/SHARING_MODS.md dans le dépôt GitHub du projet (iMrBurn/wwe12-pc)."));
        if (for_mm)
          ImGui::TextDisabled("%d %s", for_mm, L("creation(s) (CAW...) install from the Mod Maker.", "création(s) (CAW...) s'installent depuis le Mod Maker."));
        return;
      }
    }
    ImGui::Text("%d %s %s", int(shown.size()), L("found.", "trouvés."), L("Click a mod for its page.", "Cliquez sur un mod pour sa page."));
    if (for_mm)
      ImGui::TextDisabled("%d %s", for_mm, L("creation(s) (CAW...) install from the Mod Maker.", "création(s) (CAW...) s'installent depuis le Mod Maker."));
    if (skipped)
      ImGui::TextDisabled("%d %s", skipped, L("entry(ies) of the list were refused (invalid or not allowed).", "fiche(s) de la liste refusée(s) (invalides ou non permises)."));
    ImGui::Dummy(ImVec2(0, 4));

    // The grid: as many columns as the width allows (2 to 8), recalculated every frame; a table gives every card the
    // same width and the same x.
    const float avail = ImGui::GetContentRegionAvail().x;
    const int cols = std::clamp(int(avail / 190.0f), 2, 8);
    const float pad = ImGui::GetStyle().CellPadding.x * 2.0f + ImGui::GetStyle().FramePadding.x * 2.0f;
    const float cell_w = std::floor(avail / float(cols));
    const float thumb_w = std::max(80.0f, cell_w - pad - 6.0f);
    const float thumb_h = std::floor(thumb_w * 9.0f / 16.0f);
    auto fit = [](const std::string &s, float width) {  // cut with "..." to one line of `width`
      if (ImGui::CalcTextSize(s.c_str()).x <= width)
        return s;
      std::string t = s;
      while (!t.empty() && ImGui::CalcTextSize((t + "...").c_str()).x > width) {
        size_t n = t.size() - 1;
        while (n > 0 && (static_cast<unsigned char>(t[n]) & 0xC0) == 0x80)
          --n;  // (not in the middle of a UTF-8 character)
        t.resize(n);
      }
      return t + "...";
    };
    if (ImGui::BeginTable("##dgrid", cols, ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_SizingStretchSame)) {
      for (int k = 0; k < kPerPage; ++k) {
        const size_t at = size_t(page_) * kPerPage + size_t(k);
        if (at >= shown.size())
          break;
        community::Entry e;
        {
          std::lock_guard<std::mutex> l(mutex_);
          e = entries_[shown[at]];
        }
        ImGui::TableNextColumn();
        ImGui::PushID(int(shown[at]));
        const Thumb *th = Picture(std::to_string(e.repo) + "/" + e.id + "#t", e.repo, e.preview, community::kMaxPreviewBytes);
        bool click = false;
        if (th) {
          const float h = std::min(thumb_h, thumb_w * float(th->h) / float(std::max(1, th->w)));
          click = ImGui::ImageButton("##card", ImTextureRef(ImTextureID(th->tex)), ImVec2(thumb_w, h));
        } else {
          click = ImGui::Button(e.types.empty() ? "?" : e.types[0].c_str(), ImVec2(thumb_w + ImGui::GetStyle().FramePadding.x * 2.0f, thumb_h));
        }
        const float text_w = thumb_w + ImGui::GetStyle().FramePadding.x * 2.0f;
        const bool inst = hooks_.installed && hooks_.installed(e.id);
        if (inst)
          ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.85f, 0.45f, 1.0f));
        ImGui::TextUnformatted(fit(e.name, text_w).c_str());
        if (inst)
          ImGui::PopStyleColor();
        ImGui::TextDisabled("%s", fit(e.author, text_w).c_str());
        ImGui::PopID();
        if (click) {
          sel_id_ = e.id;
          sel_repo_ = int(e.repo);
          sel_pic_ = 0;
        }
        ImGui::Dummy(ImVec2(0, 4));
      }
      ImGui::EndTable();
    }
    if (hooks_.installed)
      ImGui::TextDisabled("%s", L("A name in green = already installed.", "Un nom en vert = déjà installé."));
    ImGui::Dummy(ImVec2(0, 4));
    if (ImGui::SmallButton(L("Previous", "Précédente")) && page_ > 0)
      --page_;
    ImGui::SameLine();
    ImGui::Text("%s %d / %d", L("Page", "Page"), page_ + 1, pages);
    ImGui::SameLine();
    if (ImGui::SmallButton(L("Next", "Suivante")) && page_ + 1 < pages)
      ++page_;
  }

  void DrawDetail() {
    community::Entry e;
    bool found = false;
    {
      std::lock_guard<std::mutex> l(mutex_);
      for (const community::Entry &x : entries_)
        if (x.id == sel_id_ && int(x.repo) == sel_repo_) {
          e = x;
          found = true;
        }
    }
    if (!found) {
      sel_id_.clear();
      return;
    }
    if (ImGui::SmallButton(L("< Back to the list", "< Retour à la liste"))) {
      sel_id_.clear();
      return;
    }
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::TextUnformatted(e.name.c_str());
    ImGui::TextDisabled("%s %s   v%s", L("by", "par"), e.author.c_str(), e.version.c_str());
    if (!e.original_creator.empty())
      ImGui::TextDisabled("%s %s", L("Original creator:", "Créateur d'origine :"), e.original_creator.c_str());
    const std::string pic_key = std::to_string(e.repo) + "/" + e.id + "#p" + std::to_string(sel_pic_);
    if (!e.pics.empty()) {
      const std::string rel = e.pics[size_t(std::clamp(sel_pic_, 0, int(e.pics.size()) - 1))];
      if (const Thumb *p = Picture(pic_key, e.repo, rel, community::kMaxPicBytes)) {
        const float w = std::min(480.0f, ImGui::GetContentRegionAvail().x);
        ImGui::Image(ImTextureRef(ImTextureID(p->tex)), ImVec2(w, w * float(p->h) / float(std::max(1, p->w))));
      } else {
        ImGui::TextDisabled("%s", L("(picture loading or not available)", "(image en chargement ou absente)"));
      }
      for (int i = 0; i < int(e.pics.size()) && e.pics.size() > 1; ++i) {
        ImGui::SameLine();
        if (ImGui::SmallButton(std::to_string(i + 1).c_str()))
          sel_pic_ = i;
      }
    }
    ImGui::Dummy(ImVec2(0, 4));
    std::string types, tags;
    for (const std::string &t : e.types)
      types += (types.empty() ? "" : ", ") + t;
    for (const std::string &t : e.tags)
      tags += (tags.empty() ? "" : ", ") + t;
    ImGui::Text("%s %s", L("Type:", "Type :"), types.c_str());
    if (!tags.empty())
      ImGui::Text("%s %s", L("Tags:", "Tags :"), tags.c_str());
    ImGui::Text("%s %s   %s %.1f MB", L("Date:", "Date :"), (e.updated.empty() ? e.created : e.updated).c_str(), L("Size:", "Taille :"),
                double(e.size) / (1024.0 * 1024.0));
    if (!e.port_version.empty())
      ImGui::TextDisabled("%s %s", L("Made for the port version:", "Fait pour la version du port :"), e.port_version.c_str());
    if (!e.description.empty()) {
      ImGui::Dummy(ImVec2(0, 4));
      ImGui::TextWrapped("%s", e.description.c_str());
    }
    if (!e.notes.empty())
      ImGui::TextWrapped("%s %s", L("Notes:", "Notes :"), e.notes.c_str());
    ImGui::Dummy(ImVec2(0, 8));

    const bool running = hooks_.game_running && hooks_.game_running();
    const int dl = dl_state_.load();
    if (running)
      ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.2f, 1.0f), "%s", L("The game is running: close it to install a mod.", "Le jeu est lancé : fermez-le pour installer un mod."));
    ImGui::BeginDisabled(running || dl == 1 || dl == 2);
    if (ImGui::Button(L("Install", "Installer")))
      ask_install_ = true;
    ImGui::EndDisabled();
    if (hooks_.installed && hooks_.installed(e.id)) {
      ImGui::SameLine();
      ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.45f, 1.0f), "%s", L("Already installed (installing again replaces it)", "Déjà installé (réinstaller le remplace)"));
    }
    if (dl == 1)
      ImGui::ProgressBar(dl_progress_.load(), ImVec2(260, 0));
    {
      std::lock_guard<std::mutex> l(mutex_);
      if (!dl_msg_.empty() && (dl_id_ == e.id || dl == 3))
        ImGui::TextColored(dl_ok_ ? ImVec4(0.45f, 0.85f, 0.45f, 1.0f) : ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", dl_msg_.c_str());
    }

    if (ask_install_) {
      ImGui::OpenPopup("##dconfirm");
      ask_install_ = false;
    }
    if (ImGui::BeginPopupModal("##dconfirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
      ImGui::Text("%s", L("Download and install this mod?", "Télécharger et installer ce mod ?"));
      ImGui::Dummy(ImVec2(0, 4));
      ImGui::Text("%s  (%s %s)", e.name.c_str(), L("by", "par"), e.author.c_str());
      ImGui::Text("%s %.1f MB   %s", L("Size:", "Taille :"), double(e.size) / (1024.0 * 1024.0), repos_[e.repo].name.c_str());
      ImGui::Dummy(ImVec2(0, 4));
      ImGui::PushTextWrapPos(420.0f);
      ImGui::TextDisabled("%s", L("The file is checked (size and SHA-256) before it is installed. A mod made by a player is not checked by us.",
                                  "Le fichier est vérifié (taille et SHA-256) avant d'être installé. Un mod fait par un joueur n'est pas vérifié par nous."));
      ImGui::PopTextWrapPos();
      ImGui::Dummy(ImVec2(0, 6));
      if (ImGui::Button(L("Yes, install", "Oui, installer"))) {
        StartDownload(e);
        ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (ImGui::Button(L("No", "Non")))
        ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
  }

  // ---- download and install -----------------------------------------------------------------------------------------

  void StartDownload(const community::Entry &e) {
    dl_state_ = 1;
    dl_progress_ = 0;
    {
      std::lock_guard<std::mutex> l(mutex_);
      dl_msg_.clear();
      dl_id_ = e.id;
      dl_ok_ = false;
    }
    const community::Repo repo = repos_[e.repo];
    const fs::path dir = cache_dir_ / "download";
    Post([this, e, repo, dir] {
      std::vector<uint8_t> bytes;
      std::string err;
      std::error_code ec;
      fs::create_directories(dir, ec);
      const fs::path file = dir / (e.id + ".svrmod");
      if (!community::FetchChecked(repo, e, bytes, err, &dl_progress_)) {
        std::lock_guard<std::mutex> l(mutex_);
        dl_msg_ = std::string(fr_ ? "Téléchargement refusé : " : "Download refused: ") + err;
        dl_state_ = 3;
        return;
      }
      {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        if (!out) {
          std::lock_guard<std::mutex> l(mutex_);
          dl_msg_ = fr_ ? "Impossible d'écrire le fichier téléchargé." : "Cannot write the downloaded file.";
          dl_state_ = 3;
          return;
        }
      }
      std::lock_guard<std::mutex> l(mutex_);
      dl_file_ = file;
      dl_state_ = 2;
    });
  }

  // (screen thread) a downloaded file waits: install it here, then delete it.
  void PollDownload() {
    if (dl_state_.load() != 2)
      return;
    fs::path file;
    {
      std::lock_guard<std::mutex> l(mutex_);
      file = dl_file_;
    }
    std::string msg;
    const bool ok = hooks_.install && hooks_.install(file, msg);
    std::error_code ec;
    fs::remove(file, ec);
    std::lock_guard<std::mutex> l(mutex_);
    dl_msg_ = msg;
    dl_ok_ = ok;
    dl_state_ = ok ? 0 : 3;
  }
};

}  // namespace discovery
