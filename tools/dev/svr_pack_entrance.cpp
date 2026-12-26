// One SvR 2011-format entrance given as two loose files (its script "0FOP" and its tracks, a YMKs bank) -> a WWE '12
// entrance mod folder (type=entrance, private=1), as the Mod Maker's "Add an entrance" makes one from a disc
// (entrance_add::Port, SvR's way). For the player's own files only: nothing it writes goes to the repository.
//
// svr_pack_entrance <WWE '12 folder> <evp> <evt> <mods folder> <name> [prop from=to]...
//   the mod is written to <mods folder>\.svrmods\Entrances\<id>, under a number neither WWE '12 nor a mod there has
// svr_pack_entrance -raw <WWE '12 folder> <evp> <evt> <out folder> [prop from=to]...
//   the converted script and tracks only (evp12.bin, evz12.bin), to compare them with the game's own
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "entrance_add.h"

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

static Bytes ReadFile(const fs::path &p) {
  std::ifstream f(p, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(f), {});
}
static bool WriteFile12(const fs::path &p, const Bytes &b) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::ofstream f(p, std::ios::binary);
  f.write((const char *)b.data(), std::streamsize(b.size()));
  return bool(f);
}
static int Fail(const std::string &w) { return std::fprintf(stderr, "FAILED: %s\n", w.c_str()), 1; }

int main(int argc, char **argv) {
  const bool raw = argc > 1 && !strcmp(argv[1], "-raw");
  char **a = argv + (raw ? 2 : 1);
  const int n = argc - (raw ? 2 : 1), fixed = raw ? 4 : 5;
  if (n < fixed)
    return Fail("svr_pack_entrance [-raw] <WWE '12 folder> <evp> <evt> <out> [name] [from=to]...");
  svr11_entrance::detail::Held2K25() = true;  // (the briefcase entrances of WWE 2K25: see there)
  disc::GameDisc w12;
  if (!w12.OpenPath(a[0]))
    return Fail("WWE '12 folder");
  Bytes evp = ReadFile(a[1]);
  const Bytes evt = ReadFile(a[2]);
  for (int i = fixed; i < n; ++i) {
    unsigned from = 0, to = 0;
    if (sscanf(a[i], "%u=%u", &from, &to) != 2 || evp.size() < 0x50)
      return Fail("prop from=to");
    const uint32_t cnt = svrfmt::Be32(&evp[0x40]) & 0xFFFF, t = svrfmt::Be32(&evp[0x48]) + 8;
    for (uint32_t o = 0; o < cnt && t + 32 * size_t(o + 1) <= evp.size(); ++o)
      if (uint8_t *q = &evp[t + 32 * size_t(o)]; svrfmt::Be32(q + 8) == 0x100 && svrfmt::Be32(q + 4) == from)
        svrfmt::PutBe32(q + 4, to), std::printf("object %u: prop %u -> %u\n", o, from, to);
  }
  std::string why;
  std::vector<entrance13::Part> parts;
  if (raw) {
    if (!svr_scenes::detail::Convert(w12, 100, evp, evt, parts, &why))
      return Fail(why);
    for (const auto &p : parts)
      if (!WriteFile12(fs::path(a[3]) / (p.kind == "EVP" ? "evp12.bin" : "evz12.bin"), p.data))
        return Fail("writing");
    return 0;
  }
  // a free number: 499 down (entrance_add::Port's rule), the mods of that folder counted
  std::set<int> taken;
  std::error_code ec;
  const fs::path svrmods = fs::path(a[3]) / ".svrmods";
  for (const char *kind : {"Superstars", "Moves", "Entrances"})
    for (fs::directory_iterator it(svrmods / kind, ec), end; !ec && it != end; it.increment(ec)) {
      std::ifstream f(it->path() / "manifest.txt");
      for (std::string line; std::getline(f, line);)
        for (const char *key : {"entrance_own=", "entrance_champ="})
          if (!line.rfind(key, 0))
            taken.insert(atoi(line.c_str() + strlen(key)));
    }
  star_port::Music12 music;
  int to = 0;
  for (int k = 499; k >= 100 && !to; --k)
    if (!taken.count(k) && !entrance13::Group12(k).empty() && !entrance13::Exists12(w12, k) && !music.Has(w12, k))
      to = k;
  if (!to)
    return Fail("no free entrance number");
  if (!svr_scenes::detail::Convert(w12, to, evp, evt, parts, &why))
    return Fail(why);
  // (then as svr_scenes::Entrance and entrance_add::Port; its game event script: Cena's, generic, as for the 2K games)
  entrance13::FillTracks(parts);
  if (Bytes gm = svr_scenes::detail::Entry(w12, "pac/gm.pac", "GMEV", 139); !gm.empty())
    parts.push_back({to, "GMEV", std::move(gm)});
  entrance13::CameraTwins12(parts);
  const int hidden = entrance13::HideMissing(parts, w12, {});
  entrance13::Announcer12(parts, w12);
  entrance13::Waiting12(parts, w12);
  entrance13::WaitingFirst12(parts);
  entrance13::People12(parts, w12);
  const int faces = face12::AddFaces(parts, w12, 139);
  const std::string name = a[4];
  std::string id = "entrance_";
  for (char c : name)
    id += isalnum(uint8_t(c)) ? c : '_';
  const fs::path dir = svrmods / "Entrances" / id;
  if (fs::exists(dir, ec))
    return Fail("already there: " + dir.string());
  const std::string manifest = "game=wwe12\ntype=entrance\nid=" + id + "\nname=" + name +
                               "\nversion=1.0\nentrance_own=" + std::to_string(to) + "\nprivate=1\n";
  for (const auto &p : parts) {
    if (!WriteFile12(dir / fs::path(entrance13::ModPath(p)), p.data))
      return Fail("writing the mod");
    std::printf("  %s (%zu bytes)\n", entrance13::ModPath(p).c_str(), p.data.size());
  }
  if (!WriteFile12(dir / "manifest.txt", Bytes(manifest.begin(), manifest.end())))
    return Fail("writing the manifest");
  std::printf("%s: entrance %d, props hidden %d, faces %d -> %s\n", name.c_str(), to, hidden, faces, dir.string().c_str());
  return 0;
}
