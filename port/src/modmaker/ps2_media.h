// Mod Maker: a PS2 superstar's own entrance theme and entrance movie, read in place on the player's disc. After Kaiko's
// ps2_media.py (his SvR 2011 port, port/tools, MIT), with his permission and credit: where each game's superstar record
// names its music and its movie, and where they are.
//  - Just Bring It: M.PAC's CHAR records, music +0x11B, movie +0x11E; ADS/<n/30>/BGM<n>.ADS, MOVIE/<n/23>/<n>.IPU;
//  - Shut Your Mouth: PAC/M.PAC CHAR/ALL, music +0x13F, movie +0x13E; ADS/BGM<n/30>/BGM<n>.ADS, MOVIE/TT<n/30>/<n>.IPU;
//  - Here Comes the Pain, SvR (2004) (CHAR/ALL) and 2006 (CHAR/PRO): music +0x15F / +0x17C / +0x13D, movie the byte
//    before; bgm<n>.adx in BGM/BGM*.AFS (else BGM00<n/40>.AFS' entry n%40), (pal_)nmv<n>.sfd in the movies' AFS;
//  - SvR 2007-2011: the X360 versions' records (CHAR/PRO): music and movie u16 at +0xE4 (2009), +0x178 (2010), +0x1C4
//    (2011, ours: 2026-12-28), the superstar's number in 2007 / 2008; MUSIC/ENTRANCE.AFS "<n>_0.adx" (2007),
//    SOUND/MUSIC*.YAF record n x 100 (its other cuts + 10, + 20: Johnny Nitro of 2008 has only those).
// A number four superstars or more share is the game's stand-in (placeholders, movies cut on the PAL discs): left out.
#pragma once

#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "game_disc.h"
#include "ps2_old_entrance.h"
#include "ps2_star.h"
#include "theme_source.h"

namespace ps2_media {

using Bytes = std::vector<uint8_t>;

struct Media {
  theme_source::Theme theme;  // its theme (CRI ADX or Sony ADS: vgmstream reads both), stream empty if none
  Bytes movie;                // its entrance movie: a CRI Sofdec .sfd (MPEG-1) or an .ipu, empty if none
  std::string movie_what;     // ... its file on the disc
  bool ipu = false;
};

namespace detail {

using ps2_star::detail::Lower;
using ps2_star::detail::U16;
using ps2_star::detail::U32;

struct AfsEntry {
  std::string name;  // (lower case)
  uint32_t at = 0, size = 0;
};
inline std::vector<AfsEntry> Afs(const disc::GameDisc &d, const std::string &path) {
  std::vector<AfsEntry> out;
  Bytes h, t, names;
  if (!d.ReadPart(path, 0, 8, h) || U32(h, 0) != 0x00534641 /* "AFS" */)
    return out;
  const uint32_t n = U32(h, 4);
  if (!n || n > 20000 || !d.ReadPart(path, 8, 8 * n + 8, t))
    return out;
  const uint32_t at = U32(t, 8 * size_t(n)), size = U32(t, 8 * size_t(n) + 4);
  if (at && size && size <= 48 * n + 0x800)
    d.ReadPart(path, at, size, names);
  for (uint32_t i = 0; i < n; ++i)
    out.push_back({names.empty() ? std::string() : Lower(ps2_star::detail::CStr(names, 48 * size_t(i), 32)),
                   U32(t, 8 * size_t(i)), U32(t, 8 * size_t(i) + 4)});
  return out;
}

// The archives of folder `dir` named <prefix><digits>.AFS, by their digits.
inline std::map<int, std::string> Archives(const disc::GameDisc &d, const std::string &dir, const std::string &prefix) {
  std::map<int, std::string> out;
  for (const auto &f : d.List(dir)) {
    const std::string l = Lower(f);
    if (l.size() <= prefix.size() + 4 || l.compare(0, prefix.size(), prefix) || l.compare(l.size() - 4, 4, ".afs"))
      continue;
    const std::string mid = l.substr(prefix.size(), l.size() - prefix.size() - 4);
    if (mid.size() <= 4 && mid.find_first_not_of("0123456789") == std::string::npos)
      out[atoi(mid.c_str())] = dir + "/" + f;
  }
  return out;
}

// The file `want` (lower case) of those archives.
inline bool FromAfs(const disc::GameDisc &d, const std::map<int, std::string> &archives,
                    const std::vector<std::string> &want, Bytes &out, std::string &what) {
  for (const auto &[k, path] : archives)
    for (const auto &e : Afs(d, path))
      for (const auto &w : want)
        if (e.name == w && e.size)
          return what = e.name, d.ReadPart(path, e.at, e.size, out);
  return false;
}

}  // namespace detail

// The theme and movie of the superstar of character id `cid` (`names`: ps2_star::Names).
inline Media Find(const disc::GameDisc &d, uint32_t title, int cid, const std::map<int, std::string> &names) {
  using namespace detail;
  Media out;
  struct Spec {
    uint32_t title;
    const char *file, *entry;
    int music, movie, width, name;  // (offsets, their size; the record's name, -1 none in it)
  };
  static constexpr Spec kSpecs[] = {
      {0x50320001, "M.PAC", nullptr, 0x11B, 0x11E, 1, 0xF2},          {0x50320002, "PAC/M.PAC", "ALL", 0x13F, 0x13E, 1, -1},
      {0x50320003, "PAC/M.PAC", "ALL", 0x15F, 0x15E, 1, 0x116},       {0x50320004, "PAC/M.PAC", "ALL", 0x17C, 0x17B, 1, 0x136},
      {0x50320005, "PAC/M.PAC", "PRO", 0x13D, 0x13C, 1, -1},          {0x50320006, "PAC/MISC.PAC", "PRO", -1, -1, 0, -1},
      {0x50320007, "PAC/MISC.PAC", "PRO", -1, -1, 0, -1},             {0x50320008, "PAC/CH/CHETC.PAC", "PRO", 0xE4, 0xE6, 2, -1},
      {0x50320009, "PAC/CH/CHETC.PAC", "PRO", 0x178, 0x17A, 2, -1},   {0x5032000A, "PAC/CH/CHETC.PAC", "PRO", 0x1C4, 0x1C6, 2, -1},
  };
  const Spec *s = nullptr;
  for (const auto &k : kSpecs)
    if (k.title == title)
      s = &k;
  const int number = ps2_star::RecordNumber(title, cid);
  if (!s || number < 0)
    return out;
  int music = number, movie = number;
  bool shared_music = false, shared_movie = false;
  if (s->width) {
    const auto recs = ps2_star::CharRecords(d, s->file, s->entry);
    auto index = [&](const Bytes &r, int at) -> int {
      if (size_t(at + s->width) > r.size())
        return -1;
      return s->width == 1 ? r[size_t(at)] : U16(r, size_t(at));
    };
    const auto me = recs.find(number);
    if (me == recs.end())
      return out;
    music = index(me->second, s->music), movie = index(me->second, s->movie);
    std::set<std::string> with_music, with_movie;  // (by name where known: JBI keeps copies of The Rock's record)
    for (const auto &[n, r] : recs) {
      const auto nm = names.find(n);
      std::string key = s->name >= 0 ? Lower(ps2_star::detail::CStr(r, size_t(s->name), 30))
                                     : nm != names.end() ? Lower(nm->second) : std::string();
      if (key.empty())
        key = "#" + std::to_string(n);
      if (index(r, s->music) == music)
        with_music.insert(key);
      if (index(r, s->movie) == movie)
        with_movie.insert(key);
    }
    shared_music = with_music.size() >= 4, shared_movie = with_movie.size() >= 4;
  }
  char b[64];
  if (music >= 0 && !shared_music) {
    theme_source::Theme &t = out.theme;
    if (title <= 0x50320002) {  // (Sony ADS files)
      snprintf(b, sizeof(b), title == 0x50320001 ? "ADS/%d/BGM%03d.ADS" : "ADS/BGM%d/BGM%03d.ADS", music / 30, music);
      if (d.Read(b, t.stream))
        t.ext = ".ads", t.what = b;
    } else if (title <= 0x50320006) {
      const auto arcs = title == 0x50320006 ? std::map<int, std::string>{{0, "MUSIC/ENTRANCE.AFS"}} : Archives(d, "BGM", "bgm");
      if (title == 0x50320006)
        snprintf(b, sizeof(b), "%04d_0.adx", music);
      else
        snprintf(b, sizeof(b), "bgm%d.adx", music);
      std::vector<std::string> want{b};
      for (int digits = 2; digits <= 3 && title != 0x50320006; ++digits) {
        snprintf(b, sizeof(b), "bgm%0*d.adx", digits, music);
        want.push_back(b);
      }
      if (!FromAfs(d, arcs, want, t.stream, t.what) && title <= 0x50320004) {
        const auto a = arcs.find(music / 40);  // (an entry without a usual name: by its place)
        if (a != arcs.end()) {
          const auto list = Afs(d, a->second);
          if (size_t(music % 40) < list.size()) {
            const auto &e = list[size_t(music % 40)];
            if (e.size && d.ReadPart(a->second, e.at, e.size, t.stream))
              t.what = e.name;
          }
        }
      }
      t.ext = ".adx";
    } else if (theme_source::detail::Yaf(d, {music * 100, music * 100 + 10, music * 100 + 20}, t)) {
      t.ext = ".adx";
    }
    if (t.stream.size() < 300000 || t.what.find("silent") != std::string::npos || t.what.find("dummy") != std::string::npos ||
        (t.ext == ".adx" && t.stream[0] != 0x80))
      t = {};
  }
  if (movie >= 0 && !shared_movie) {
    if (title <= 0x50320002) {
      snprintf(b, sizeof(b), title == 0x50320001 ? "MOVIE/%02d/%02d.IPU" : "MOVIE/TT%d/%03d.IPU",
               movie / (title == 0x50320001 ? 23 : 30), movie);
      if (d.Read(b, out.movie))
        out.movie_what = b, out.ipu = true;
    } else {
      std::vector<std::string> want;
      for (int digits = 1; digits <= 3; ++digits)
        for (const char *pre : {"nmv", "pal_nmv"}) {
          snprintf(b, sizeof(b), "%s%0*d.sfd", pre, digits, movie);
          want.push_back(b);
        }
      for (const char *dir : {"MOVIE", "MOVIEP"})
        for (const char *pre : {"nmv", "nmvp", "pmv"})
          if (out.movie.empty())
            FromAfs(d, Archives(d, dir, pre), want, out.movie, out.movie_what);
    }
    if (out.movie.size() < 100000)
      out.movie.clear(), out.movie_what.clear();
  }
  return out;
}

// The number of superstar `cid`'s own entrance in its game (entrance_add::Port's), 0 if none: u16 in its record, JBI
// +0xE8, SYM +0xE4, HCTP +0xEC, SvR (2004) +0x10C, 2006 PRO +0x128 (ours, 2026-12-28: checked against the entrances'
// names and people), 2009 +0xE8 and 2010 +0x17C (after its music and movie, svr_old_entrance::EntranceOf); 4000 + its
// number in 2007 / 2008. SvR 2011's disc has none the converter reads.
inline int EntranceOf(const disc::GameDisc &d, uint32_t title, int cid, const std::map<int, std::string> &names) {
  using namespace detail;
  struct Spec {
    uint32_t title;
    const char *file, *entry;
    size_t at;
  };
  static constexpr Spec kSpecs[] = {
      {0x50320001, "M.PAC", nullptr, 0xE8},    {0x50320002, "PAC/M.PAC", "ALL", 0xE4},
      {0x50320003, "PAC/M.PAC", "ALL", 0xEC},  {0x50320004, "PAC/M.PAC", "ALL", 0x10C},
      {0x50320005, "PAC/M.PAC", "PRO", 0x128}, {0x50320008, "PAC/CH/CHETC.PAC", "PRO", 0xE8},
      {0x50320009, "PAC/CH/CHETC.PAC", "PRO", 0x17C},
  };
  const int number = ps2_star::RecordNumber(title, cid);
  if (number < 0)
    return 0;
  if (title == 0x50320006 || title == 0x50320007)
    return 4000 + number;
  for (const auto &s : kSpecs) {
    if (s.title != title)
      continue;
    const auto recs = ps2_star::CharRecords(d, s.file, s.entry);
    const auto me = recs.find(number);
    if (me == recs.end() || me->second.size() < s.at + 2)
      return 0;
    const int e = U16(me->second, s.at);
    std::set<std::string> with;  // (who has it, by name)
    for (const auto &[n, r] : recs)
      if (r.size() >= s.at + 2 && U16(r, s.at) == e)
        if (const auto nm = names.find(n); nm != names.end())
          with.insert(Lower(nm->second));
    if (with.size() < 4)
      return e;
    // (the game's stand-in, the staff's: The Rock's in SvR 2006, Chris Benoit's in JBI; only its owner's then)
    auto plain = [](const std::string &t) {
      std::string o;
      for (char c : Lower(t))
        if (std::isalnum(uint8_t(c)))
          o += c;
      return o;
    };
    const auto mine = names.find(number);
    if (!ps2_old_entrance::Handles(title) || mine == names.end())
      return 0;
    const auto list = ps2_old_entrance::List(d, title);
    const auto it = list.find(e);
    return it != list.end() && plain(it->second).find(plain(mine->second)) != std::string::npos ? e : 0;
  }
  return 0;
}

}  // namespace ps2_media
