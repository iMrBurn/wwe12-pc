// SHARE A MOD (CHECK MODS page): a .svrmod made ready for a community repository on GitHub (docs/SHARING_MODS.md). The
// Mod Maker reads the file, refuses what must never be shared, and writes a folder the author drops on the
// repository's upload page: the .svrmod, a thumbnail (JPEG, 256 px at most, 64 KB at most) and its index entry
// (index.json format 1, ../common/community_index.h). Nothing is read from or sent to the Internet here: the folder is
// opened in Explorer, and the repository's upload page in the browser if the player says yes (kUploadUrl).
//
// A mod made from a game disc (private=1: PS2, ports of other games) can be shared, with a warning (the user's decision
// of 2026-12-27, docs/donnees_autorisees.md).
//
// Refused:
//  - a program or script (.exe, .dll, .bat, .ps1...) or a game file that is never a creation (.xex, .xexp, .iso, Xbox
//    sound banks .xma / .xwb / .xsb / .xgs);
//  - a game file copied as it is: an entry whose bytes are the same as the player's WWE '12 file at that path (the mod's
//    "files/" folder replaces game files, so both its own path and the one under files/ are looked at);
//  - more than 50 MB (community_index.h kMaxModBytes); from 25 MB a warning (GitHub's web upload takes 25 MB at most).
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "../common/community_index.h"
#include "../launcher/inflate.h"
#include "../launcher/path_utf8.h"
#include "game_disc.h"
#include "imgui.h"
#include "svrfmt/texture.h"
#include "wic_image.h"

namespace share_mod {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

// The community repository and its upload page, at its mods/ folder (a folder dragged there keeps its name: mods/<id>/,
// the index entry's paths), opened after the folder is made when the player says yes. Empty: only the instructions.
inline constexpr const char *kRepoUrl = "https://github.com/iMrBurn/wwe12-community-mods";
inline constexpr const wchar_t *kUploadUrl = L"https://github.com/iMrBurn/wwe12-community-mods/upload/main/mods";
constexpr uint64_t kWarnBytes = 25ull << 20;  // GitHub's web upload limit per file

struct ZipEntry {
  std::string name;
  Bytes bytes;
};

namespace detail {

inline uint16_t U16(const uint8_t *p) { return uint16_t(p[0] | p[1] << 8); }
inline uint32_t U32(const uint8_t *p) { return uint32_t(p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24); }

// The whole .svrmod (a zip: stored and deflate entries, no zip64).
inline bool ReadZip(const Bytes &zip, std::vector<ZipEntry> &out, std::string &err) {
  out.clear();
  if (zip.size() < 22) {
    err = "too small";
    return false;
  }
  size_t eocd = zip.size() - 22;
  const size_t stop = zip.size() > 22 + 65535 ? zip.size() - 22 - 65535 : 0;
  while (eocd > stop && U32(&zip[eocd]) != 0x06054b50)
    --eocd;
  if (U32(&zip[eocd]) != 0x06054b50) {
    err = "not a zip";
    return false;
  }
  const uint16_t n = U16(&zip[eocd + 10]);
  size_t cd = U32(&zip[eocd + 16]);
  for (uint16_t i = 0; i < n; ++i) {
    if (cd + 46 > zip.size() || U32(&zip[cd]) != 0x02014b50) {
      err = "zip directory damaged";
      return false;
    }
    const uint16_t method = U16(&zip[cd + 10]);
    const uint32_t csize = U32(&zip[cd + 20]), usize = U32(&zip[cd + 24]);
    const uint16_t nlen = U16(&zip[cd + 28]), xlen = U16(&zip[cd + 30]), clen = U16(&zip[cd + 32]);
    const uint32_t local = U32(&zip[cd + 42]);
    if (cd + 46 + nlen > zip.size() || usize > (1u << 30)) {
      err = "zip directory damaged";
      return false;
    }
    std::string name(reinterpret_cast<const char *>(&zip[cd + 46]), nlen);
    cd += 46 + size_t(nlen) + xlen + clen;
    for (auto &c : name)
      if (c == '\\')
        c = '/';
    if (name.empty() || name.back() == '/')
      continue;
    if (size_t(local) + 30 > zip.size()) {
      err = "zip damaged";
      return false;
    }
    const size_t data = size_t(local) + 30 + U16(&zip[local + 26]) + U16(&zip[local + 28]);
    if (data + csize > zip.size()) {
      err = "zip damaged";
      return false;
    }
    ZipEntry e;
    e.name = name;
    if (method == 0) {
      e.bytes.assign(zip.begin() + std::ptrdiff_t(data), zip.begin() + std::ptrdiff_t(data + csize));
    } else if (method == 8) {
      if (!Inflater::Inflate(&zip[data], csize, e.bytes) || e.bytes.size() != usize) {
        err = "an entry can't be unpacked: " + name;
        return false;
      }
    } else {
      err = "an entry is packed in an unknown way: " + name;
      return false;
    }
    out.push_back(std::move(e));
  }
  return true;
}

inline std::string Lower(std::string s) {
  for (auto &c : s)
    c = char(std::tolower(uint8_t(c)));
  return s;
}
inline std::string Ext(const std::string &name) {
  const size_t s = name.find_last_of('/'), d = name.find_last_of('.');
  return d == std::string::npos || (s != std::string::npos && d < s) ? std::string() : Lower(name.substr(d));
}
inline std::map<std::string, std::string> Manifest(const std::vector<ZipEntry> &z) {
  std::map<std::string, std::string> m;
  for (const auto &e : z)
    if (Lower(e.name) == "manifest.txt") {
      std::string line;
      for (size_t i = 0; i <= e.bytes.size(); ++i) {
        const char c = i < e.bytes.size() ? char(e.bytes[i]) : '\n';
        if (c != '\n') {
          if (c != '\r')
            line += c;
          continue;
        }
        const size_t eq = line.find('=');
        if (eq != std::string::npos && !line.empty() && line[0] != '#' && line[0] != ';') {
          std::string k = Lower(line.substr(0, eq)), v = line.substr(eq + 1);
          while (!k.empty() && k.back() == ' ')
            k.pop_back();
          while (!v.empty() && v.front() == ' ')
            v.erase(v.begin());
          if (!m.count(k))
            m[k] = v;
        }
        line.clear();
      }
    }
  return m;
}

inline std::string JsonStr(const std::string &s) {
  std::string o = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') {
      o += '\\';
      o += char(c);
    } else if (c == '\n') {
      o += "\\n";
    } else if (c < 0x20) {
      char b[8];
      std::snprintf(b, sizeof b, "\\u%04x", c);
      o += b;
    } else {
      o += char(c);
    }
  }
  return o + "\"";
}

// A repository id: lowercase letters, digits, '-' (community::SafeId).
inline std::string MakeId(const std::string &s) {
  std::string o;
  for (unsigned char c : s) {
    if (std::isalnum(c))
      o += char(std::tolower(c));
    else if (!o.empty() && o.back() != '-')
      o += '-';
  }
  while (!o.empty() && o.back() == '-')
    o.pop_back();
  if (o.size() > 60)
    o.resize(60);
  return o.empty() ? "mod" : o;
}

// Fit into 256 x 256 (box filter), the aspect kept.
inline svrfmt::Image Thumb(const svrfmt::Image &in) {
  const int m = std::max(in.w, in.h);
  if (m <= 256)
    return in;
  const double k = double(m) / 256.0;
  svrfmt::Image o;
  o.w = std::max(1, int(in.w / k + 0.5));
  o.h = std::max(1, int(in.h / k + 0.5));
  o.rgba.resize(size_t(o.w) * o.h * 4);
  for (int y = 0; y < o.h; ++y)
    for (int x = 0; x < o.w; ++x) {
      const int x0 = int(x * k), x1 = std::max(x0 + 1, std::min(in.w, int((x + 1) * k)));
      const int y0 = int(y * k), y1 = std::max(y0 + 1, std::min(in.h, int((y + 1) * k)));
      double acc[4] = {};
      for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx)
          for (int c = 0; c < 4; ++c)
            acc[c] += in.rgba[(size_t(yy) * in.w + xx) * 4 + c];
      const double cnt = double(x1 - x0) * (y1 - y0);
      for (int c = 0; c < 4; ++c)
        o.rgba[(size_t(y) * o.w + x) * 4 + c] = uint8_t(acc[c] / cnt + 0.5);
    }
  return o;
}

// JPEG through WIC (transparent pixels on black), quality lowered until it fits kMaxPreviewBytes.
inline bool SaveJpeg(const fs::path &file, const svrfmt::Image &img0) {
  using Microsoft::WRL::ComPtr;
  svrfmt::Image img = img0;
  for (size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
    const unsigned a = img.rgba[i + 3];
    for (int c = 0; c < 3; ++c)
      img.rgba[i + size_t(c)] = uint8_t(img.rgba[i + size_t(c)] * a / 255);
    img.rgba[i + 3] = 255;
  }
  auto wic = wic_image::Factory();
  if (!wic)
    return false;
  for (float q : {0.9f, 0.8f, 0.7f, 0.6f, 0.5f, 0.4f, 0.3f}) {
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> props;
    ComPtr<IWICBitmap> bmp;
    std::error_code ec;
    fs::remove(file, ec);
    if (FAILED(wic->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) ||
        FAILED(wic->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc)) ||
        FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) || FAILED(enc->CreateNewFrame(&frame, &props)))
      return false;
    PROPBAG2 opt = {};
    opt.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_R4;
    v.fltVal = q;
    props->Write(1, &opt, &v);
    if (FAILED(frame->Initialize(props.Get())) || FAILED(frame->SetSize(UINT(img.w), UINT(img.h))) ||
        FAILED(wic->CreateBitmapFromMemory(UINT(img.w), UINT(img.h), GUID_WICPixelFormat32bppRGBA, UINT(img.w * 4),
                                           UINT(img.rgba.size()), img.rgba.data(), &bmp)) ||
        FAILED(frame->WriteSource(bmp.Get(), nullptr)) || FAILED(frame->Commit()) || FAILED(enc->Commit()))
      return false;
    stream.Reset();
    if (fs::file_size(file, ec) <= community::kMaxPreviewBytes && !ec)
      return true;
  }
  return false;
}

}  // namespace detail

// What the checks found in a .svrmod.
struct Report {
  bool ok = false;
  std::vector<std::string> refused, warnings;
  std::map<std::string, std::string> manifest;
  std::vector<std::pair<std::string, svrfmt::Image>> pictures;  // the mod's pictures (entry name, decoded), largest first
  uint64_t size = 0;
  std::string sha256;
};

inline Report Check(bool fr, const fs::path &file, const disc::GameDisc &game) {
  using namespace detail;
  Report r;
  std::error_code ec;
  r.size = fs::file_size(file, ec);
  if (ec) {
    r.refused.push_back(fr ? "Le fichier ne se lit pas." : "The file can't be read.");
    return r;
  }
  if (r.size > community::kMaxModBytes) {
    r.refused.push_back(fr ? "Plus de 50 Mo : trop gros pour un dépôt de la communauté. Demandez aux gardiens du dépôt de le mettre "
                             "dans une « release » GitHub."
                           : "Over 50 MB: too big for a community repository. Ask the repository's keepers to put it in a "
                             "GitHub release.");
    return r;
  }
  if (r.size > kWarnBytes)
    r.warnings.push_back(fr ? "Plus de 25 Mo : l'envoi par la page web de GitHub ne passe pas. Mettez-le dans une « release » du "
                              "dépôt, ou demandez-le à ses gardiens."
                            : "Over 25 MB: GitHub's web upload won't take it. Put it in a release of the repository, or ask "
                              "its keepers to.");
  Bytes zip;
  {
    std::ifstream f(file, std::ios::binary);
    zip.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  }
  r.sha256 = community::Sha256::Of(zip);
  std::vector<ZipEntry> z;
  std::string err;
  if (!ReadZip(zip, z, err)) {
    r.refused.push_back((fr ? "Ce n'est pas un mod lisible (" : "Not a readable mod (") + err + ").");
    return r;
  }
  r.manifest = Manifest(z);
  if (r.manifest.empty())
    r.refused.push_back(fr ? "Pas de manifest.txt : ce n'est pas un mod." : "No manifest.txt: not a mod.");
  if (r.manifest.count("private") && r.manifest["private"] == "1")
    r.warnings.push_back(fr ? "Ce mod est fait à partir d'un disque de jeu (PS2, portage d'un autre jeu) : il contient des "
                              "données de jeu et le dépôt qui l'héberge peut être retiré (DMCA)."
                            : "This mod is made from a game disc (PS2, a port from another game): it holds game data, and "
                              "the repository that hosts it can be taken down (DMCA).");
  static const char *programs[] = {".exe", ".dll", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".scr", ".msi", ".com", ".lnk"};
  static const char *never[] = {".xex", ".xexp", ".iso", ".xma", ".xwb", ".xsb", ".xgs"};
  for (const auto &e : z) {
    const std::string ext = Ext(e.name);
    if (std::find(std::begin(programs), std::end(programs), ext) != std::end(programs))
      r.refused.push_back((fr ? "Un programme ou un script dans le mod : " : "A program or a script in the mod: ") + e.name);
    else if (std::find(std::begin(never), std::end(never), ext) != std::end(never))
      r.refused.push_back((fr ? "Un fichier du jeu dans le mod : " : "A game file in the mod: ") + e.name);
    else if (game.Found() && !e.bytes.empty()) {  // (a game file copied as it is)
      std::vector<std::string> at = {e.name};
      if (e.name.rfind("files/", 0) == 0)
        at.push_back(e.name.substr(6));
      for (const auto &p : at)
        if (game.SizeOf(p) == e.bytes.size()) {
          Bytes g;
          if (game.Read(p, g) && g == e.bytes) {
            r.refused.push_back((fr ? "Un fichier copié du jeu tel quel : " : "A file copied from the game as it is: ") + e.name);
            break;
          }
        }
    }
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".dds") {
      svrfmt::Image img;
      const bool ok = ext == ".dds" ? svrfmt::DdsDecode(e.bytes, img) : wic_image::LoadMemory(e.bytes, img);
      if (ok && img.w >= 32 && img.h >= 32)
        r.pictures.push_back({e.name, std::move(img)});
    }
  }
  std::stable_sort(r.pictures.begin(), r.pictures.end(),
                   [](const auto &a, const auto &b) { return a.second.w * a.second.h > b.second.w * b.second.h; });
  if (r.pictures.size() > 12)
    r.pictures.resize(12);
  r.ok = r.refused.empty();
  return r;
}

struct Fields {
  std::string name, author, version, tags, description;
};

// The folder for the repository: <root>\<id>\ with <id>.svrmod, preview.jpg (if a picture) and index_entry.json (the
// entry for the repository's index.json, its paths under mods/<id>/); HOW_TO_SHARE.txt in <root>. False and why.
inline bool Prepare(bool fr, const fs::path &file, const Report &rep, const Fields &f, const svrfmt::Image *picture,
                    const fs::path &root, fs::path &dir, std::string &why) {
  using namespace detail;
  if (!rep.ok) {
    why = fr ? "Ce mod ne peut pas être partagé." : "This mod can't be shared.";
    return false;
  }
  std::string type = rep.manifest.count("type") ? Lower(rep.manifest.at("type")) : std::string("mod");
  const std::string id = MakeId((f.author.empty() ? std::string() : f.author + "-") + f.name);
  if (!community::SafeId(id)) {
    why = fr ? "Le nom ne donne pas un identifiant valable." : "The name doesn't make a valid id.";
    return false;
  }
  dir = root / id;
  std::error_code ec;
  fs::create_directories(dir, ec);
  if (ec) {
    why = (fr ? "Le dossier ne se crée pas : " : "The folder can't be made: ") + pathutil::Utf8(dir);
    return false;
  }
  const std::string modname = id + ".svrmod";
  fs::copy_file(file, dir / modname, fs::copy_options::overwrite_existing, ec);
  if (ec) {
    why = fr ? "Le mod ne se copie pas." : "The mod can't be copied.";
    return false;
  }
  bool have_preview = false;
  uint64_t preview_size = 0;
  if (picture && picture->w > 0) {
    have_preview = SaveJpeg(dir / "preview.jpg", Thumb(*picture));
    if (have_preview)
      preview_size = fs::file_size(dir / "preview.jpg", ec);
    else
      fs::remove(dir / "preview.jpg", ec);
  }
  char date[16] = {};
  const std::time_t now = std::time(nullptr);
  std::tm tmv{};
  localtime_s(&tmv, &now);
  std::strftime(date, sizeof date, "%Y-%m-%d", &tmv);
  std::vector<std::string> tags;
  for (size_t p = 0; p <= f.tags.size();) {
    size_t q = f.tags.find(',', p);
    if (q == std::string::npos)
      q = f.tags.size();
    std::string t = f.tags.substr(p, q - p);
    while (!t.empty() && t.front() == ' ')
      t.erase(t.begin());
    while (!t.empty() && t.back() == ' ')
      t.pop_back();
    if (!t.empty() && tags.size() < 16)
      tags.push_back(t);
    p = q + 1;
  }
  const std::string base = "mods/" + id + "/";
  std::string j = "{\n";
  j += "  \"id\": " + JsonStr(id) + ",\n";
  j += "  \"name\": " + JsonStr(f.name) + ",\n";
  j += "  \"author\": " + JsonStr(f.author) + ",\n";
  j += "  \"version\": " + JsonStr(f.version) + ",\n";
  j += "  \"types\": [" + JsonStr(type) + "],\n";
  j += "  \"tags\": [";
  for (size_t i = 0; i < tags.size(); ++i)
    j += (i ? ", " : "") + JsonStr(tags[i]);
  j += "],\n";
  j += "  \"description\": " + JsonStr(f.description) + ",\n";
  j += "  \"size\": " + std::to_string(rep.size) + ",\n";
  j += "  \"sha256\": " + JsonStr(rep.sha256) + ",\n";
  j += "  \"url\": " + JsonStr(base + modname) + ",\n";
  if (have_preview) {
    j += "  \"preview\": " + JsonStr(base + "preview.jpg") + ",\n";
    j += "  \"preview_size\": " + std::to_string(preview_size) + ",\n";
    j += "  \"pics\": [" + JsonStr(base + "preview.jpg") + "],\n";
  } else {
    j += "  \"pics\": [],\n";
  }
  j += "  \"created\": " + JsonStr(date) + ",\n";
  j += "  \"private\": false\n}\n";
  // (our own entry must read back as the launcher reads it)
  {
    community::Index idx;
    std::string perr;
    if (!community::ParseIndex("{\"format\": 1, \"name\": \"check\", \"entries\": [" + j + "]}", idx, perr) ||
        idx.entries.size() != 1) {
      why = (fr ? "La fiche de l'index ne se relit pas : " : "The index entry doesn't read back: ") + perr;
      return false;
    }
  }
  std::ofstream(dir / "index_entry.json", std::ios::binary) << j;
  // (beside the folders, not in them: a folder is dragged to the upload page as it is)
  std::ofstream(root / "HOW_TO_SHARE.txt", std::ios::binary)
      << "Sharing a mod on the WWE '12 PC community repository: " << kRepoUrl << "\r\n"
      << "1. Sign in to GitHub (a free account is enough).\r\n"
      << "2. Open " << kRepoUrl << "/upload/main/mods\r\n"
      << "3. Drag your mod's folder (here, e.g. " << id << ") onto the page: its files go to mods/<folder name>/.\r\n"
      << "4. Choose \"Create a new branch for this commit and start a pull request\", and paste the content of the\r\n"
      << "   folder's index_entry.json in the pull request's description.\r\n"
      << "5. The repository's keepers check it and add it to index.json; then it shows in the launcher's DISCOVERY.\r\n"
      << "Share only your own creations.\r\n";
  return true;
}

// The open dialog for a .svrmod.
inline fs::path PickMod(bool fr) {
  IFileOpenDialog *dlg = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
    return {};
  const COMDLG_FILTERSPEC filter[] = {{fr ? L"Mods (*.svrmod)" : L"Mods (*.svrmod)", L"*.svrmod"}};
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
inline fs::path PickPicture(bool fr) {
  IFileOpenDialog *dlg = nullptr;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
    return {};
  const COMDLG_FILTERSPEC filter[] = {{fr ? L"Images" : L"Pictures", L"*.png;*.jpg;*.jpeg;*.bmp"}};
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

// The SHARE A MOD part of the CHECK MODS page.
class Panel {
 public:
  void Draw(bool fr, const disc::GameDisc &game, const fs::path &user_root) {
    ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.24f, 1.0f), fr ? "PARTAGER UN MOD" : "SHARE A MOD");
    ImGui::TextWrapped(fr ? "Prépare un de vos mods (.svrmod) pour un dépôt de la communauté sur GitHub : le Mod Maker vérifie "
                            "qu'il peut être partagé, fait une vignette et la fiche du dépôt, puis ouvre le dossier. Ne partagez "
                            "que vos propres créations."
                          : "Gets one of your mods (.svrmod) ready for a community repository on GitHub: the Mod Maker checks "
                            "it can be shared, makes a thumbnail and the repository's entry, then opens the folder. Share only "
                            "your own creations.");
    if (ImGui::Button(fr ? "Partager un mod (.svrmod)..." : "Share a mod (.svrmod)...")) {
      const fs::path p = PickMod(fr);
      if (!p.empty()) {
        file_ = p;
        rep_ = Check(fr, p, game);
        done_.clear();
        error_.clear();
        pic_ = rep_.pictures.empty() ? -1 : 0;
        own_pic_ = svrfmt::Image();
        auto put = [](char *dst, size_t n, const std::string &s) { snprintf(dst, n, "%s", s.c_str()); };
        put(name_, sizeof name_, rep_.manifest.count("name") ? rep_.manifest["name"] : pathutil::Utf8(p.stem()));
        put(author_, sizeof author_, rep_.manifest.count("author") ? rep_.manifest["author"] : "");
        put(version_, sizeof version_, rep_.manifest.count("version") ? rep_.manifest["version"] : "1.0");
        put(desc_, sizeof desc_, rep_.manifest.count("description") ? rep_.manifest["description"] : "");
        tags_[0] = 0;
      }
    }
    if (file_.empty())
      return;
    ImGui::Text("%s", pathutil::Utf8(file_.filename()).c_str());
    for (const auto &w : rep_.refused)
      ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", w.c_str());
    for (const auto &w : rep_.warnings)
      ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s", w.c_str());
    if (!rep_.ok)
      return;
    ImGui::InputText(fr ? "Nom" : "Name", name_, sizeof name_);
    ImGui::InputText(fr ? "Auteur (votre pseudo)" : "Author (your name)", author_, sizeof author_);
    ImGui::InputText("Version", version_, sizeof version_);
    ImGui::InputText(fr ? "Mots-clés (séparés par des virgules)" : "Tags (comma-separated)", tags_, sizeof tags_);
    ImGui::InputTextMultiline(fr ? "Description" : "Description", desc_, sizeof desc_, ImVec2(500, 70));
    // the thumbnail: a picture of the mod, or one chosen by the author
    std::string cur = own_pic_.w ? (fr ? "votre image" : "your picture")
                      : pic_ >= 0 ? rep_.pictures[size_t(pic_)].first
                                  : (fr ? "aucune" : "none");
    if (ImGui::BeginCombo(fr ? "Vignette" : "Thumbnail", cur.c_str())) {
      if (ImGui::Selectable(fr ? "aucune" : "none", pic_ < 0 && !own_pic_.w))
        pic_ = -1, own_pic_ = svrfmt::Image();
      for (size_t i = 0; i < rep_.pictures.size(); ++i)
        if (ImGui::Selectable(rep_.pictures[i].first.c_str(), int(i) == pic_ && !own_pic_.w))
          pic_ = int(i), own_pic_ = svrfmt::Image();
      ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button(fr ? "Choisir une image..." : "Choose a picture...")) {
      const fs::path p = PickPicture(fr);
      svrfmt::Image img;
      if (!p.empty() && wic_image::Load(p, img))
        own_pic_ = std::move(img);
    }
    const bool can = name_[0] && author_[0];
    if (!can)
      ImGui::TextDisabled(fr ? "Il faut un nom et un auteur." : "A name and an author are needed.");
    ImGui::BeginDisabled(!can);
    if (ImGui::Button(fr ? "Préparer le dossier à envoyer" : "Make the folder to upload")) {
      Fields f{name_, author_, version_, tags_, desc_};
      const svrfmt::Image *pic = own_pic_.w ? &own_pic_ : pic_ >= 0 ? &rep_.pictures[size_t(pic_)].second : nullptr;
      fs::path dir;
      std::string why;
      if (Prepare(fr, file_, rep_, f, pic, user_root / "shared_mods", dir, why)) {
        done_ = pathutil::Utf8(dir);
        error_.clear();
        ShellExecuteW(nullptr, L"explore", dir.parent_path().wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (kUploadUrl[0] &&
            MessageBoxW(GetActiveWindow(),
                        fr ? L"Le dossier est prêt. Ouvrir la page d'envoi du dépôt de la communauté sur GitHub ?"
                           : L"The folder is ready. Open the community repository's upload page on GitHub?",
                        L"WWE12 Mod Maker", MB_YESNO | MB_ICONQUESTION) == IDYES)
          ShellExecuteW(nullptr, L"open", kUploadUrl, nullptr, nullptr, SW_SHOWNORMAL);
      } else {
        error_ = why;
        done_.clear();
      }
    }
    ImGui::EndDisabled();
    if (!error_.empty())
      ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", error_.c_str());
    if (!done_.empty()) {
      ImGui::TextWrapped(fr ? "Prêt : %s" : "Ready: %s", done_.c_str());
      ImGui::TextWrapped(fr ? "Ensuite : connectez-vous à GitHub, ouvrez la page d'envoi du dépôt (%s/upload/main/mods), "
                              "glissez-y le dossier du mod, proposez une demande (pull request) et collez-y le contenu de son "
                              "index_entry.json. Les gardiens du dépôt relisent puis l'ajoutent. Détails : HOW_TO_SHARE.txt."
                            : "Next: sign in to GitHub, open the repository's upload page (%s/upload/main/mods), drag the "
                              "mod's folder onto it, start a pull request and paste its index_entry.json in it. The "
                              "repository's keepers check it and add it. Details: HOW_TO_SHARE.txt.",
                         kRepoUrl);
    }
  }

 private:
  fs::path file_;
  Report rep_;
  int pic_ = -1;
  svrfmt::Image own_pic_;
  char name_[96] = {}, author_[64] = {}, version_[32] = {}, tags_[200] = {}, desc_[2000] = {};
  std::string done_, error_;
};

}  // namespace share_mod
