// A file dropped on the Mod Maker's window (WM_DROPFILES, modmaker.cpp): the first file and where it fell, in the
// window's client pixels (= ImGui's screen coordinates: one viewport). A page takes it during the next frame if it fell
// on one of its drop zones; a drop nobody took is forgotten at the end of that frame (Forget). (2026-11-28, importing
// pictures: docs/etude_import_images_mod_maker_2_0.md.)
#pragma once

#include <filesystem>

#include "imgui.h"

namespace file_drop {

struct Drop {
  std::filesystem::path file;
  float x = 0, y = 0;
};
inline Drop &Last() {
  static Drop d;
  return d;
}

inline bool Pending() { return !Last().file.empty(); }

// The dropped file, if it fell inside [a, b] (taken: nobody else gets it).
inline bool TakeIn(const ImVec2 &a, const ImVec2 &b, std::filesystem::path &out) {
  Drop &d = Last();
  if (d.file.empty() || d.x < a.x || d.y < a.y || d.x >= b.x || d.y >= b.y)
    return false;
  out = std::move(d.file);
  d.file.clear();
  return true;
}

inline void Forget() { Last().file.clear(); }

}  // namespace file_drop
