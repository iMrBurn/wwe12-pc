// Installed mods (.svrmod) for the iPhone launcher: the same folders and rules as the PC launcher's
// port/src/launcher/mods.h and Android's Mods.java.
//   mods/.svrmods/<Kind>/<id>/          an installed mod, unpacked; a "disabled" file in it switches it off
//   mods/<disc path>, textures/<id>/    copies of the files of the mods that are on (files/ and textures/)
//   mods/.svrmods/deployed.txt          which of those files the launcher put there (path, mod, size)
// A file the player put in mods/ by hand is never replaced; of two mods with the same file the first one
// wins. The other kinds (arenas, superstars...) are read by the game from their own folder. The .svrmod
// format is from KaikoClanworth1's SvR 2011 port (docs/mod_maker.md). Call with the game closed.
// Plain C++17 (no Apple headers), so it can be tried on the PC.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../launcher/inflate.h"

namespace wwe12ios {

namespace fs = std::filesystem;

inline std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
inline bool Ends(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// ---- reading a zip, one entry at a time (a mod can be several hundred MB: never all in memory) ----

struct ZipEntry {
  std::string name;  // '/'-separated, relative
  uint32_t crc = 0, packed = 0, size = 0, local = 0;
  uint16_t method = 0, flags = 0;
};

class Zip {
 public:
  std::vector<ZipEntry> entries;  // files only, every name checked

  bool Open(const fs::path& file, std::string& err) {
    in_.open(file, std::ios::binary);
    std::error_code ec;
    length_ = fs::file_size(file, ec);
    if (ec || !in_ || length_ < 22) return Fail(err, "Not a .zip file.");
    const size_t tail = static_cast<size_t>(std::min<uint64_t>(length_, 22 + 65535));
    std::vector<uint8_t> t(tail);
    if (!At(length_ - tail, t.data(), tail)) return Fail(err, "The file can't be read.");
    size_t eocd = tail - 22;
    while (eocd > 0 && U32(&t[eocd]) != 0x06054b50) --eocd;
    if (U32(&t[eocd]) != 0x06054b50) return Fail(err, "Not a .zip file.");
    const uint16_t count = U16(&t[eocd + 10]);
    const uint32_t dirSize = U32(&t[eocd + 12]), dirAt = U32(&t[eocd + 16]);
    if (dirSize > (64u << 20) || uint64_t(dirAt) + dirSize > length_) return Fail(err, "Damaged .zip.");
    std::vector<uint8_t> d(dirSize);
    if (!At(dirAt, d.data(), dirSize)) return Fail(err, "Damaged .zip.");
    size_t p = 0;
    for (uint16_t i = 0; i < count; ++i) {
      if (p + 46 > d.size() || U32(&d[p]) != 0x02014b50) return Fail(err, "Damaged .zip.");
      ZipEntry e;
      e.flags = U16(&d[p + 8]);
      e.method = U16(&d[p + 10]);
      e.crc = U32(&d[p + 16]);
      e.packed = U32(&d[p + 20]);
      e.size = U32(&d[p + 24]);
      const uint16_t n = U16(&d[p + 28]), x = U16(&d[p + 30]), c = U16(&d[p + 32]);
      e.local = U32(&d[p + 42]);
      if (p + 46 + n > d.size()) return Fail(err, "Damaged .zip.");
      e.name.assign(reinterpret_cast<const char*>(&d[p + 46]), n);
      p += 46 + size_t(n) + x + c;
      std::replace(e.name.begin(), e.name.end(), '\\', '/');
      if (e.name.empty() || e.name.back() == '/') continue;  // a folder
      if (!SafeRelative(e.name)) return Fail(err, "Refused: unsafe path (" + e.name + ").");
      if ((e.flags & 1) || e.packed == 0xFFFFFFFFu || e.size == 0xFFFFFFFFu || (e.method != 0 && e.method != 8))
        return Fail(err, "This .zip is of a kind that can't be read (" + e.name + ").");
      if (e.size > (600u << 20)) return Fail(err, "Too big for a phone: " + e.name);
      entries.push_back(e);
    }
    return true;
  }

  bool Read(const ZipEntry& e, std::vector<uint8_t>& out, std::string& err) {
    uint8_t h[30];
    if (!At(e.local, h, 30) || U32(h) != 0x04034b50) return Fail(err, "Damaged .zip: " + e.name);
    const uint64_t at = uint64_t(e.local) + 30 + U16(h + 26) + U16(h + 28);
    if (at + e.packed > length_) return Fail(err, "Truncated .zip: " + e.name);
    std::vector<uint8_t> packed(e.packed);
    if (e.packed && !At(at, packed.data(), e.packed)) return Fail(err, "The file can't be read.");
    out.clear();
    if (e.method == 0) {
      out = std::move(packed);
    } else {
      out.reserve(e.size);
      if (!Inflater::Inflate(packed.data(), packed.size(), out)) return Fail(err, "Can't unpack " + e.name);
    }
    if (out.size() != e.size || Crc(out) != e.crc) return Fail(err, "Damaged (checksum): " + e.name);
    return true;
  }

  static bool SafeRelative(const std::string& name) {
    if (name.empty() || name[0] == '/' || name.find(':') != std::string::npos) return false;
    for (size_t p = 0; p <= name.size();) {
      const size_t q = std::min(name.find('/', p), name.size());
      if (name.compare(p, q - p, "..") == 0) return false;
      p = q + 1;
    }
    return true;
  }

 private:
  static bool Fail(std::string& err, const std::string& why) {
    err = why;
    return false;
  }
  static uint16_t U16(const uint8_t* b) { return uint16_t(b[0] | b[1] << 8); }
  static uint32_t U32(const uint8_t* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; }
  static uint32_t Crc(const std::vector<uint8_t>& data) {
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
      for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        table[i] = c;
      }
      made = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (uint8_t b : data) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
  }
  bool At(uint64_t at, void* buf, size_t n) {
    in_.clear();
    in_.seekg(static_cast<std::streamoff>(at));
    in_.read(static_cast<char*>(buf), static_cast<std::streamsize>(n));
    return in_.gcount() == static_cast<std::streamsize>(n);
  }
  std::ifstream in_;
  uint64_t length_ = 0;
};

inline bool WriteFile(const fs::path& to, const std::vector<uint8_t>& data) {
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  std::ofstream out(to, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  out.close();
  if (!out) {
    fs::remove(to, ec);
    return false;
  }
  return true;
}

// ---- the mods ----

struct Mod {
  fs::path dir;
  std::string folder, name, author, version, type;
  bool on = true;
};

class Mods {
 public:
  std::vector<std::string> conflicts;  // files left out by the last deploy, in words

  // `data` is the app's Documents folder; `userData` the game's (saves), where it leaves its warning.
  Mods(const fs::path& data, const fs::path& userData)
      : data_(data), mods_(data / "mods"), root_(data / "mods" / ".svrmods"), textures_(data / "textures"),
        warning_(userData / "mods_warning.txt") {}

  static std::string Value(const std::string& manifest, const std::string& key) {
    std::string found;
    for (size_t p = 0; p < manifest.size();) {
      size_t q = manifest.find('\n', p);
      if (q == std::string::npos) q = manifest.size();
      std::string line = manifest.substr(p, q - p);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.compare(0, key.size() + 1, key + "=") == 0) found = line.substr(key.size() + 1);
      p = q + 1;
    }
    return found;
  }

  static std::string FolderId(std::string text) {
    for (char& c : text)
      if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '.' && c != '-') c = '_';
    return text.empty() || text == "." || text == ".." ? "mod" : text;
  }

  // By kind then folder name: the order in which "the first one wins".
  std::vector<Mod> List() const {
    std::vector<Mod> out;
    for (const fs::path& kind : Sorted(root_)) {
      std::error_code ec;
      if (!fs::is_directory(kind, ec) || kind.filename().string()[0] == '.') continue;
      for (const fs::path& d : Sorted(kind)) {
        if (!fs::is_directory(d, ec)) continue;
        std::string text;
        std::ifstream in(d / "manifest.txt", std::ios::binary);
        for (char c; text.size() < (1u << 20) && in.get(c);) text += c;
        Mod m;
        m.dir = d;
        m.folder = d.filename().string();
        m.name = Value(text, "name").empty() ? m.folder : Value(text, "name");
        m.author = Value(text, "author");
        m.version = Value(text, "version");
        m.type = Value(text, "type");
        m.on = !fs::exists(d / "disabled", ec);
        out.push_back(m);
      }
    }
    return out;
  }

  // Added superstars that are gone but kept by the game (a save may use them), said by it; or "".
  std::string PackWarning() const {
    std::ifstream in(warning_);
    for (std::string line; std::getline(in, line);)
      if (line.compare(0, 8, "missing=") == 0) return line.substr(8);
    return "";
  }

  // Installs a .svrmod; `name` gets its name. mine = a file the player picked (mods.h Install), else a
  // downloaded one (not trusted, with more refusals: mods.h InstallDownloaded).
  bool Install(const fs::path& file, const std::string& fallbackId, bool mine, std::string& name, std::string& err) {
    Zip zip;
    if (!zip.Open(file, err)) return false;
    std::string manifest;
    bool content = false, hasManifest = false;
    uint64_t need = 0;
    for (const ZipEntry& e : zip.entries) {
      const std::string low = Lower(e.name);
      if (!mine && Refused(low)) return Fail(err, "Refused: the mod holds a file that is not allowed (" + e.name + ").");
      if (low == "manifest.txt") {
        std::vector<uint8_t> bytes;
        if (e.size > (1u << 20) || !zip.Read(e, bytes, err)) return Fail(err, "manifest.txt can't be read.");
        manifest.assign(bytes.begin(), bytes.end());
        hasManifest = true;
      }
      for (const char* c : {"files/", "textures/", "arena/", "superstar/", "attire/", "signs/", "backgrounds/",
                            "media/", "matchtype/", "pictures/", "belt/", "scenes/", "staff/", "show/"})
        content |= low.compare(0, std::char_traits<char>::length(c), c) == 0;
      need += e.size;
    }
    if (!hasManifest) return Fail(err, "Not a mod: manifest.txt is missing.");
    if (Lower(Value(manifest, "game")) != "wwe12") return Fail(err, "This mod is not for WWE '12.");
    const std::string type = Lower(Value(manifest, "type"));
    static const char* const kKinds[][2] = {
        {"superstar", "Superstars"}, {"attire", "Attires"},       {"arena", "Arenas"},      {"moves", "Moves"},
        {"backstage", "Backstage"},  {"signs", "Signs"},          {"media", "Media"},       {"background", "Backgrounds"},
        {"matchtype", "MatchTypes"}, {"textures", "Textures"},    {"files", "Files"},       {"menupics", "MenuPictures"},
        {"entrance", "Entrances"},   {"staff", "Staff"},          {"show", "Shows"},        {"scenes", "Scenes"},
        {"belt", "Belts"}};
    std::string kind;
    for (const auto& k : kKinds)
      if (type == k[0]) kind = k[1];
    if (kind.empty()) return Fail(err, "This version can't install mods of type \"" + type + "\".");
    if (!content) return Fail(err, "This mod has no files for the game.");
    if (!mine && need > (1ull << 30)) return Fail(err, "Refused: the mod unpacks to more than 1 GB.");
    std::error_code ec;
    const auto space = fs::space(data_, ec);
    if (!ec && need * 2 > space.available) return Fail(err, "Not enough free space on the phone.");

    const std::string folder = FolderId(Value(manifest, "id").empty() ? fallbackId : Value(manifest, "id"));
    // Unpacked beside, then swapped in: a cut install never leaves half a mod.
    const fs::path incoming = root_ / ".incoming";
    fs::remove_all(incoming, ec);
    std::vector<uint8_t> bytes;
    for (const ZipEntry& e : zip.entries) {
      if (!zip.Read(e, bytes, err) || !WriteFile(incoming / e.name, bytes)) {
        fs::remove_all(incoming, ec);
        return Fail(err, err.empty() ? "Can't write (is the phone full?)." : err);
      }
    }
    const fs::path dest = root_ / kind / folder;
    const bool off = fs::exists(dest / "disabled", ec);  // the same mod again: replaced, still off if it was
    fs::remove_all(dest, ec);
    fs::create_directories(dest.parent_path(), ec);
    fs::rename(incoming, dest, ec);
    if (ec) {
      fs::remove_all(incoming, ec);
      return Fail(err, "Can't write " + folder + ".");
    }
    if (off) std::ofstream(dest / "disabled").put('\n');
    name = Value(manifest, "name").empty() ? folder : Value(manifest, "name");
    return Deploy(err);
  }

  bool SetOn(const Mod& m, bool on, std::string& err) {
    std::error_code ec;
    if (on) fs::remove(m.dir / "disabled", ec);
    else std::ofstream(m.dir / "disabled").put('\n');
    return Deploy(err);
  }

  bool Remove(const Mod& m, std::string& err) {
    std::error_code ec;
    fs::remove_all(m.dir, ec);
    const bool gone = !ec;
    if (!Deploy(err)) return false;
    return gone ? true : Fail(err, "Could not remove every file of " + m.name + ".");
  }

  // Puts the files of the mods in place again (a mod copied by hand, a cut copy) and finds the conflicts.
  void Check() {
    std::error_code ec;
    std::string err;
    if (fs::is_directory(root_, ec)) Deploy(err);
  }

  // ---- the player's own files, without a mod: files of the disc (mods/) and textures (textures/) ----

  // The player's own files of a folder, as paths from it: not the ones the launcher put there for a mod.
  std::vector<std::string> Own(bool pictures) const {
    std::vector<std::string> out;
    const fs::path dir = pictures ? textures_ : mods_;
    const auto deployed = ReadDeployed();
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
      const std::string name = it->path().filename().string();
      if (it->is_directory(ec)) {
        if (name == ".svrmods") it.disable_recursion_pending();
        continue;
      }
      const std::string rel = it->path().lexically_relative(dir).generic_string();
      if (name[0] == '.' || name == "HOW_TO_USE_MODS.txt" || deployed.count(Lower((pictures ? "textures:" : "") + rel)))
        continue;
      out.push_back(rel);
    }
    std::sort(out.begin(), out.end());
    return out;
  }

  bool RemoveOwn(bool pictures, const std::string& rel, std::string& err) {
    const fs::path dir = pictures ? textures_ : mods_;
    std::error_code ec;
    if (!Zip::SafeRelative(rel) || !fs::remove(dir / rel, ec)) return Fail(err, "Could not remove " + rel + ".");
    for (fs::path p = (dir / rel).parent_path(); p != dir && fs::remove(p, ec); p = p.parent_path()) {
    }  // empty folders
    Check();  // a mod may give this file
    return true;
  }

  // Pictures (.png / .dds, or a .zip of them) or files of the game (a .zip with the disc's folders).
  bool AddOwn(const std::vector<fs::path>& files, bool pictures, std::string& report) {
    const auto deployed = ReadDeployed();
    int added = 0, refused = 0;
    std::string first, err;
    auto take = [&](std::string rel, const std::vector<uint8_t>& bytes) {
      const std::string asGiven = rel;
      if (pictures) rel = rel.substr(rel.find_last_of('/') + 1);
      else if (Lower(rel).compare(0, 5, "mods/") == 0) rel = rel.substr(5);
      const std::string low = Lower(rel);
      const bool ok = (pictures ? IsPictureName(low)
                                : rel.find('/') != std::string::npos && Zip::SafeRelative(rel) &&
                                      low.compare(0, 9, ".svrmods/") != 0) &&
                      !Refused(low) && !deployed.count((pictures ? "textures:" : "") + low);
      if (ok && WriteFile((pictures ? textures_ : mods_) / rel, bytes)) {
        ++added;
      } else {
        ++refused;
        if (first.empty()) first = asGiven;
      }
    };
    for (const fs::path& file : files) {
      char magic[2] = {};
      std::ifstream(file, std::ios::binary).read(magic, 2);
      if (magic[0] != 'P' || magic[1] != 'K') {
        std::ifstream in(file, std::ios::binary);
        std::error_code ec;
        const auto size = fs::file_size(file, ec);
        std::vector<uint8_t> bytes(ec || size > (600u << 20) ? 0 : static_cast<size_t>(size));
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        take(file.filename().string(), bytes);
        continue;
      }
      Zip zip;
      if (!zip.Open(file, err)) return Fail(report, err);
      for (const ZipEntry& e : zip.entries)
        if (!pictures && e.name == "manifest.txt")
          return Fail(report, file.filename().string() + " is a mod: use INSTALL A MOD FILE.");
      std::vector<uint8_t> bytes;
      for (const ZipEntry& e : zip.entries) {
        if (!zip.Read(e, bytes, err)) return Fail(report, err);
        take(e.name, bytes);
      }
    }
    if (added == 0)
      return Fail(report, std::string("Nothing added. ") +
                              (pictures ? "A picture's name must end with the texture's number, as in the dump: "
                                          "..._0123456789abcdef.png or .dds."
                                        : "The .zip must hold the disc's folders (pac/..., movies/...).") +
                              (first.empty() ? "" : " Refused: " + first));
    report = "Added " + std::to_string(added) + " file(s)" +
             (refused ? ", refused " + std::to_string(refused) + " (first: " + first + ")" : "") +
             ". In the game at its next start.";
    return true;
  }

  // wwe12_texture_packs.h: the name ends with the texture's 16-digit hash.
  static bool IsPictureName(const std::string& low) {
    if (!Ends(low, ".png") && !Ends(low, ".dds")) return false;
    const std::string stem = low.substr(0, low.size() - 4);
    if (stem.size() < 16 || (stem.size() > 16 && stem[stem.size() - 17] != '_')) return false;
    return std::all_of(stem.end() - 16, stem.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
  }

 private:
  struct Placed {
    std::string rel, mod;
    uint64_t size = 0;
    fs::path source;
  };

  static bool Fail(std::string& err, const std::string& why) {
    err = why;
    return false;
  }

  static bool Refused(const std::string& low) {
    for (const char* bad : {".exe", ".dll", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".lnk", ".scr", ".com", ".msi",
                            ".xex", ".xexp", ".iso", ".so", ".apk", ".dex", ".jar", ".sh", ".dylib", ".ipa"})
      if (Ends(low, bad)) return true;
    return false;
  }

  static std::vector<fs::path> Sorted(const fs::path& dir) {
    std::vector<fs::path> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) out.push_back(it->path());
    std::sort(out.begin(), out.end());
    return out;
  }

  fs::path Target(const std::string& rel) const {
    return rel.compare(0, 9, "textures:") == 0 ? textures_ / rel.substr(9) : mods_ / rel;
  }

  std::map<std::string, Placed> ReadDeployed() const {
    std::map<std::string, Placed> out;
    std::ifstream in(root_ / "deployed.txt");
    for (std::string line; std::getline(in, line);) {
      const size_t a = line.find('\t'), b = line.find('\t', a + 1);
      if (a == std::string::npos || b == std::string::npos) continue;
      Placed p;
      p.rel = line.substr(0, a);
      p.mod = line.substr(a + 1, b - a - 1);
      p.size = std::strtoull(line.c_str() + b + 1, nullptr, 10);
      out[Lower(p.rel)] = p;
    }
    return out;
  }

  void Walk(const fs::path& dir, const std::string& prefix, const Mod& m, std::map<std::string, Placed>& want) {
    for (const fs::path& f : Sorted(dir)) {
      const std::string rel = prefix + f.filename().string();
      std::error_code ec;
      if (fs::is_directory(f, ec)) {
        if (Lower(rel) != ".svrmods") Walk(f, rel + "/", m, want);
      } else if (!want.count(Lower(rel))) {
        Placed p;
        p.rel = rel;
        p.mod = m.folder;
        p.size = fs::file_size(f, ec);
        p.source = f;
        want[Lower(rel)] = p;
      } else {
        conflicts.push_back(rel + ": left out, the mod " + want[Lower(rel)].mod + " already gives it.");
      }
    }
  }

  bool Deploy(std::string& err) {
    conflicts.clear();
    auto deployed = ReadDeployed();
    std::map<std::string, Placed> want;
    for (const Mod& m : List())
      if (m.on) {
        Walk(m.dir / "files", "", m, want);
        Walk(m.dir / "textures", "textures:" + m.folder + "/", m, want);
      }
    std::error_code ec;
    // Out: what the launcher put there and is no longer wanted, only if it is still the same file.
    for (auto it = deployed.begin(); it != deployed.end();) {
      const auto w = want.find(it->first);
      if (w != want.end() && w->second.mod == it->second.mod) {
        ++it;
        continue;
      }
      const fs::path t = Target(it->second.rel);
      if (fs::is_regular_file(t, ec) && fs::file_size(t, ec) == it->second.size) fs::remove(t, ec);
      it = deployed.erase(it);
    }
    // In: what is missing (a hard link when the phone accepts it, else a copy).
    bool failed = false;
    for (const auto& [key, w] : want) {
      const fs::path t = Target(w.rel);
      const bool ours = deployed.count(key) != 0;
      if (!ours && fs::exists(t, ec)) {  // the player's own file: never replaced
        conflicts.push_back(w.rel + ": left out, a file you put there yourself is already there.");
        continue;
      }
      if (ours && fs::is_regular_file(t, ec) && fs::file_size(t, ec) == w.size &&
          fs::last_write_time(t, ec) >= fs::last_write_time(w.source, ec))
        continue;
      fs::create_directories(t.parent_path(), ec);
      fs::remove(t, ec);
      fs::create_hard_link(w.source, t, ec);
      if (ec) fs::copy_file(w.source, t, fs::copy_options::overwrite_existing, ec);
      if (ec) {
        fs::remove(t, ec);
        deployed.erase(key);
        failed = true;
      } else {
        deployed[key] = w;
      }
    }
    fs::create_directories(root_, ec);
    std::ofstream out(root_ / "deployed.txt", std::ios::trunc);
    for (const auto& [key, p] : deployed) out << p.rel << '\t' << p.mod << '\t' << p.size << '\n';
    return failed ? Fail(err, "Some files of the mods could not be copied (is the phone full?).") : true;
  }

  fs::path data_, mods_, root_, textures_, warning_;
};

}  // namespace wwe12ios
