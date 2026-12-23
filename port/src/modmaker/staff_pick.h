// Mod Maker, ARENAS page: who referees and who announces in an added arena, the game's own or an installed staff mod
// (made on the ARENA STAFF page). After Kaiko's StaffPicker (SvR 2011 PC port, port/modmaker/arena_page.cpp, MIT,
// Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors), written for our pages.
//
// The arena's manifest names them, as his: referee=<staff mod's folder>, ring_announcer=<...>; "-" the game's own. No
// line at all: a staff mod made for that arena (arena=, the ARENA STAFF page before 2026-12-23), else the game's own.
#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "imgui.h"
#include "mods.h"

namespace staff_pick {

namespace fs = std::filesystem;

inline constexpr const char *kRoles[2] = {"referee", "ring_announcer"};

inline std::string Utf8(const fs::path &p) {
  const auto s = p.u8string();
  return std::string(s.begin(), s.end());
}
inline fs::path FromUtf8(const std::string &s) { return fs::path(std::u8string(s.begin(), s.end())); }

inline std::vector<std::string> Lines(const fs::path &manifest) {
  std::ifstream f(manifest, std::ios::binary);
  std::vector<std::string> out;
  for (std::string l; std::getline(f, l);) {
    if (!l.empty() && l.back() == '\r')
      l.pop_back();
    out.push_back(l);
  }
  return out;
}

inline std::string Value(const std::vector<std::string> &lines, const std::string &key) {
  std::string v;
  for (const auto &l : lines)
    if (l.rfind(key + "=", 0) == 0)
      v = l.substr(key.size() + 1);
  return v;
}

struct Staff {
  std::string folder, name, role, arena;
  bool on = true;
};

// The installed staff mods, read again at most once a second.
inline const std::vector<Staff> &Installed(const mods::Manager &mods) {
  static std::vector<Staff> list;
  static double next = -1;
  if (ImGui::GetTime() < next)
    return list;
  next = ImGui::GetTime() + 1;
  list.clear();
  for (const auto &m : mods.List())
    if (m.kind == "Staff") {
      const auto t = Lines(m.dir / "manifest.txt");
      std::string name = m.name;  // (made before 2026-12-23: "<arena> - referee: <who>", too long for the list)
      if (const size_t at = name.rfind(": "); !Value(t, "arena").empty() && at != std::string::npos)
        name = name.substr(at + 2);
      list.push_back({Utf8(m.dir.filename()), name, Value(t, "role"), Value(t, "arena"), m.on});
    }
  std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.name < b.name; });
  return list;
}

// One role's list; true when another one was picked. `value`: a staff mod's folder, "-" the game's own, "" no line.
inline bool Combo(bool fr, int role, const std::string &arena, std::string &value, const mods::Manager &mods) {
  const auto &all = Installed(mods);
  const char *own = fr ? "Celui du jeu" : "The game's own";
  std::string now = value;
  if (now.empty())  // (a mod made for this arena: the game takes the last one by folder)
    for (const auto &s : all)
      if (s.on && !arena.empty() && s.arena == arena && s.role == kRoles[role] && s.folder > now)
        now = s.folder;
  std::string shown = own;
  if (!now.empty() && now != "-") {
    shown = now + (fr ? " (pas installé)" : " (not installed)");
    for (const auto &s : all)
      if (s.folder == now)
        shown = s.name + (s.on ? "" : fr ? " (désactivé)" : " (turned off)");
  }
  bool changed = false;
  ImGui::SetNextItemWidth((std::max)(200.0f, (std::min)(320.0f, ImGui::GetContentRegionAvail().x - 130)));
  if (ImGui::BeginCombo(role == 0 ? (fr ? "Arbitre" : "Referee") : (fr ? "Annonceur" : "Ring announcer"), shown.c_str())) {
    if (ImGui::Selectable(own, now.empty() || now == "-")) {
      value = "-";
      changed = true;
    }
    for (const auto &s : all)
      if (s.role == kRoles[role] && ImGui::Selectable((s.name + "##" + s.folder).c_str(), s.folder == now)) {
        value = s.folder;
        changed = true;
      }
    ImGui::EndCombo();
  }
  return changed;
}

inline void Hint(bool fr) {
  ImGui::PushTextWrapPos(0);
  ImGui::TextDisabled("%s", fr ? "Celui du jeu, ou un que vous avez fait dans ARBITRES. À l'essai : le jeu ne les montre "
                                 "qu'avec l'option wwe12_arena_staff = true."
                               : "The game's own, or one you made in ARENA STAFF. Being tested: the game shows them only "
                                 "with the option wwe12_arena_staff = true.");
  ImGui::PopTextWrapPos();
}

// An installed arena's lists: a pick is written into its manifest at once. False when it can't be.
inline bool ForInstalled(bool fr, const fs::path &arena, const mods::Manager &mods, bool locked) {
  static fs::path of;
  static std::string value[2];
  static bool written = true;
  static double next_read = 0;
  if (of != arena)
    written = true;
  if (of != arena || ImGui::GetTime() >= next_read) {  // (the arena may have been made again meanwhile)
    of = arena;
    next_read = ImGui::GetTime() + 1;
    const auto t = Lines(arena / "manifest.txt");
    for (int r = 0; r < 2; ++r)
      value[r] = Value(t, kRoles[r]);
  }
  ImGui::BeginDisabled(locked);
  for (int r = 0; r < 2; ++r)
    if (Combo(fr, r, Utf8(arena.filename()), value[r], mods)) {
      auto t = Lines(arena / "manifest.txt");
      written = !t.empty();
      if (!written)
        continue;
      t.erase(std::remove_if(t.begin(), t.end(), [&](const auto &l) { return l.rfind(std::string(kRoles[r]) + "=", 0) == 0; }),
              t.end());
      t.push_back(std::string(kRoles[r]) + "=" + value[r]);
      const fs::path next = arena / "manifest.new";
      std::error_code ec;
      {
        std::ofstream f(next, std::ios::binary | std::ios::trunc);
        for (const auto &l : t)
          f << l << "\n";
        f.close();
        written = bool(f);
      }
      if (written)
        fs::rename(next, arena / "manifest.txt", ec);
      if (ec)
        written = false;
      if (!written) {
        fs::remove(next, ec);
        of.clear();  // (shown again as it is in the file)
      }
    }
  ImGui::EndDisabled();
  Hint(fr);
  return written;
}

}  // namespace staff_pick
