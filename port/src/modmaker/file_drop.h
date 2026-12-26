// A file dropped on the Mod Maker's window (WM_DROPFILES, modmaker.cpp): the first file and where it fell, in the
// window's client pixels (= ImGui's screen coordinates: one viewport). A page takes it during the next frame if it fell
// on one of its drop zones; a drop nobody took is forgotten at the end of that frame (Forget). (2026-11-28, importing
// pictures: docs/etude_import_images_mod_maker_2_0.md.)
#pragma once

#include <cwctype>
#include <filesystem>
#include <string>

#include "imgui.h"
#include "imgui_internal.h"  // (GetItemFlags: a greyed-out button takes no drop)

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

// A picture's file (what the pages' "A picture..." dialogs list: PNG, JPG, BMP, GIF, TIFF).
inline bool IsPicture(const std::filesystem::path &f) {
  std::wstring e = f.extension().wstring();
  for (auto &c : e)
    c = wchar_t(towlower(c));
  return e == L".png" || e == L".jpg" || e == L".jpeg" || e == L".bmp" || e == L".gif" || e == L".tif" ||
         e == L".tiff" || e == L".webp";
}

// The picture dropped on a "A picture... / Replace..." button, kept for the pick that follows (2026-12-07): the
// pages call their picker when the button is clicked OR a picture fell on it (`Button(...) || file_drop::OnItem(fr)`),
// and the picker (arena_page::PickOpen, screens_ui's Pick) returns this one instead of opening its dialog.
inline std::filesystem::path &Taken() {
  static std::filesystem::path t;
  return t;
}

// True if a picture fell on ImGui's last item (the button just drawn, not greyed out), inside the window's visible part. Hovering it
// says the drop works.
inline bool OnItem(bool fr) {
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", fr ? "ou déposez une image dessus" : "or drop a picture on it");
  if (!Pending() || !IsPicture(Last().file) || (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled))
    return false;
  const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  const ImVec2 ca = ImGui::GetWindowDrawList()->GetClipRectMin(), cb = ImGui::GetWindowDrawList()->GetClipRectMax();
  const ImVec2 va(a.x > ca.x ? a.x : ca.x, a.y > ca.y ? a.y : ca.y), vb(b.x < cb.x ? b.x : cb.x, b.y < cb.y ? b.y : cb.y);
  std::filesystem::path f;
  if (va.x >= vb.x || va.y >= vb.y || !TakeIn(va, vb, f))
    return false;
  Taken() = std::move(f);
  return true;
}

// The picker's side: the dropped picture, if one is waiting (then no dialog).
inline bool UseTaken(std::filesystem::path &out) {
  if (Taken().empty())
    return false;
  out = std::move(Taken());
  Taken().clear();
  return true;
}

inline void Forget() {
  Last().file.clear();
  Taken().clear();
}

}  // namespace file_drop
