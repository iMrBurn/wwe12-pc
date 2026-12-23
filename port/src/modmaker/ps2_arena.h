// The arenas of a PS2 SmackDown disc (2.0): Just Bring It, Shut Your Mouth, Here Comes the Pain, SvR 2004, 2006, and
// the PS2 SvR 2007-2011, made into the SvR 2008 kind of arena file port_svr_arena::Port takes (OldSvrArena), so that
// everything done for those games (the ring, the crowd, the barricades, the screens, the visibility) serves here too.
//
// Rewritten in C++ from Kaiko's tools/ps2_arena.py, tools/hctp/hctp2jboy.py and hctp_fake56.py (WWE SmackDown vs. Raw
// 2011 PC port, MIT licence, KaikoClanworth1 and contributors, https://github.com/KaikoClanworth1/wwe-svr2011-pc): where
// the stages are, their names, which parts are see-through, the strips' winding. His tool built on a SvR 2011 arena
// of the player's; here nothing of SvR 2011 is needed. The player's own disc, read in place: a mod made from it is for
// their own use, never shared (manifest private=1).
//
// The data (his notes, checked on ten discs, 2026-12-22): BG.PAC (PAC/BG/BG.PAC, PAC/BG.PAC or BG.PAC), a DPAC; its
// group STG a PAC per stage, numbered (JBI to SvR 2004) or named (2006 on). In a stage: YOBJ models (ps2_star.h), 200 the
// texture bank (JBI: 0), 999 the collision, 50001 the models' flags with the letters WWE '12 has (r / y: a mirrored /
// turned copy too); units and axes are SvR's (10 cm, y down). 900 on: its ring, cage and weapons (left out).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "../launcher/game_disc.h"
#include "ps2_star.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"
#include "svrfmt/pac.h"
#include "svrfmt/texture.h"

namespace ps2_arena {

using Bytes = std::vector<uint8_t>;

struct Name {
  int stage;
  const char *name;
};

// The stages that are arenas, by the discs' own names or each stage's texture prefixes (his tables); the others are
// backstage rooms, cutscene sets and copies.
inline std::vector<Name> Names(uint32_t title) {
  switch (title) {
  case 0x50320001:
    return {{0, "New SmackDown!"}, {1, "WWF New York (Heat)"}, {2, "WrestleMania X-Seven"}, {20, "SmackDown!"}};
  case 0x50320002:
    return {{0, "SmackDown!"}, {1, "RAW"}, {2, "HeAT"}, {3, "Royal Rumble"}, {4, "No Way Out"}, {5, "WrestleMania X8"},
            {6, "Backlash"}, {7, "Judgment Day"}, {8, "King of the Ring"}, {9, "Vengeance A"}, {10, "Vengeance B"},
            {11, "SummerSlam"}, {12, "Unforgiven"}, {13, "No Mercy"}, {14, "Survivor Series"}, {15, "Armageddon"},
            {16, "Rebellion"}, {17, "Insurrextion"}};
  case 0x50320003:
    return {{0, "SmackDown! A"}, {1, "SmackDown! B"}, {4, "RAW A"}, {5, "RAW B"}, {8, "Velocity"}, {9, "HEAT"},
            {10, "SummerSlam"}, {11, "Unforgiven"}, {12, "No Mercy"}, {13, "Survivor Series"}, {14, "Armageddon"},
            {15, "Royal Rumble"}, {16, "No Way Out"}, {17, "WrestleMania XIX"}, {18, "Backlash"}, {19, "Judgment Day"},
            {21, "Vengeance"}, {22, "Rebellion"}, {23, "Insurrextion"}, {24, "Bad Blood"}};
  case 0x50320004:
    return {{0, "SmackDown!"}, {1, "RAW"}, {2, "Velocity"}, {3, "RAW B"}, {4, "SummerSlam"}, {5, "Unforgiven"},
            {6, "No Mercy"}, {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"},
            {11, "WrestleMania XX"}, {12, "Backlash"}, {13, "Judgment Day"}, {14, "Vengeance"}, {15, "Bad Blood"}};
  case 0x50320005:
    return {{0, "SmackDown!"}, {1, "RAW"}, {2, "Velocity"}, {3, "RAW (second set)"}, {4, "SummerSlam"}, {5, "Unforgiven"},
            {6, "No Mercy"}, {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"},
            {11, "WrestleMania 21"}, {12, "Backlash"}, {13, "Judgment Day"}, {14, "Vengeance"},
            {15, "The Great American Bash"}, {16, "New Year's Revolution"}, {17, "ECW One Night Stand"},
            {18, "Taboo Tuesday"}, {19, "Stage 19"}, {20, "New Year's Revolution (Elimination Chamber)"},
            {21, "Stage 21"}};
  case 0x50320006:
    return {{0, "SmackDown"}, {1, "RAW"}, {2, "Velocity"}, {3, "HEAT"}, {4, "SummerSlam"}, {5, "Unforgiven"},
            {6, "No Mercy"}, {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"},
            {11, "WrestleMania 22"}, {12, "Backlash"}, {13, "Judgment Day"}, {14, "Vengeance"},
            {15, "The Great American Bash"}, {16, "New Year's Revolution"}, {17, "ECW One Night Stand"},
            {18, "Taboo Tuesday"}, {19, "Saturday Night's Main Event"}};
  case 0x50320007:
    return {{0, "SmackDown"}, {1, "RAW"}, {2, "ECW"}, {3, "Sunday Night Heat"}, {4, "SummerSlam"}, {5, "Unforgiven"},
            {6, "No Mercy"}, {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"},
            {11, "WrestleMania 23"}, {12, "Backlash"}, {13, "Judgment Day"}, {14, "Vengeance"},
            {15, "The Great American Bash"}, {16, "New Year's Revolution"}, {17, "One Night Stand"},
            {18, "December to Dismember"}, {19, "Cyber Sunday"}};
  case 0x50320008:
    return {{0, "SmackDown"}, {1, "RAW"}, {2, "ECW"}, {3, "Tribute to the Troops"}, {4, "SummerSlam"}, {5, "Unforgiven"},
            {6, "No Mercy"}, {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"},
            {11, "WrestleMania XXIV"}, {12, "Backlash"}, {13, "Judgment Day"}, {14, "Night of Champions"},
            {15, "The Great American Bash"}, {16, "Saturday Night's Main Event"}, {17, "One Night Stand"},
            {18, "Cyber Sunday"}};
  case 0x50320009:
    return {{0, "SmackDown"}, {1, "RAW"}, {2, "ECW"}, {4, "SummerSlam"}, {5, "Unforgiven"}, {6, "No Mercy"},
            {7, "Survivor Series"}, {8, "Armageddon"}, {9, "Royal Rumble"}, {10, "No Way Out"}, {11, "WrestleMania 25"},
            {12, "Backlash"}, {13, "Judgment Day"}, {14, "Night of Champions"}, {15, "The Great American Bash"},
            {18, "Cyber Sunday"}};
  case 0x5032000A:
    return {{0, "SmackDown"}, {1, "RAW"}, {2, "ECW"}, {3, "Tribute to the Troops"}, {4, "SummerSlam"},
            {5, "Breaking Point"}, {6, "Hell in a Cell"}, {7, "Survivor Series"}, {8, "TLC"}, {9, "Royal Rumble"},
            {10, "Elimination Chamber"}, {11, "WrestleMania XXVI"}, {13, "Judgment Day"}, {14, "Night of Champions"},
            {15, "The Bash"}, {16, "Extreme Rules"}, {18, "Bragging Rights"}};
  }
  return {};
}

inline const char *ShortName(uint32_t title) {
  static constexpr const char *kNames[] = {"JBI", "SYM", "HCTP", "SvR 2004", "SvR 2006", "PS2 2007", "PS2 2008",
                                           "PS2 2009", "PS2 2010", "PS2 2011"};
  return title >= 0x50320001 && title <= 0x5032000A ? kNames[title - 0x50320001] : "PS2";
}

// A disc's stages.
class Disc {
public:
  // {stage number: (offset, size)}. False: no BG.PAC, or not one of these games.
  bool Open(const disc::GameDisc &d, uint32_t title) {
    using namespace ps2_star::detail;
    stages_.clear();
    path_.clear();
    title_ = title;
    Bytes h;
    for (const char *p : {"PAC/BG/BG.PAC", "PAC/BG.PAC", "BG.PAC"})
      if (d.SizeOf(p) >= 0x4000 && d.ReadPart(p, 0, 0x4000, h)) {
        path_ = p;
        break;
      }
    const bool k8 = h.size() >= 4 && !std::memcmp(h.data(), "DPK8", 4);
    if (path_.empty() || (!k8 && std::memcmp(h.data(), "DPAC", 4)))
      return false;
    for (size_t off = 0x800; off + 8 <= 0x4000 && U32(h, off);) {
      const bool stg = CStr(h, off, 4) == "STG " || CStr(h, off, 4) == "STG";
      const uint16_t n = U16(h, off + 4), start = U16(h, off + 6);
      if (!k8 && (n & 0x8000)) {
        uint64_t pos = 0x4000 + uint64_t(start) * 0x800;
        for (size_t i = 0; i < size_t(n & 0x7FFF); ++i) {
          const uint32_t sz = uint32_t(U16(h, off + 10 + 4 * i)) * 0x100;
          // (its number written in hexadecimal digits: 0x0010 is stage 10)
          const uint16_t id = U16(h, off + 8 + 4 * i);
          if (stg && (id & 15) < 10 && (id >> 4 & 15) < 10 && id < 0x100)
            stages_[(id >> 4) * 10 + (id & 15)] = {pos, sz};
          pos += (sz + 0x7FF) & ~uint64_t(0x7FF);
        }
        off += 8 + 4 * size_t(n & 0x7FFF);
        continue;
      }
      const uint32_t words = k8 ? U32(h, off + 4) & 0x3FFF : n;
      const size_t es = k8 && (U32(h, off + 4) & 0x4000) ? 12 : 8, cnt = es == 12 ? words / 3 : words / 2;
      for (size_t i = 0; i < cnt; ++i) {
        const size_t p = off + 8 + es * i;
        std::string name = CStr(h, p, es - 4);
        while (!name.empty() && name.back() == ' ')
          name.pop_back();
        if (stg && !name.empty() && std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; }))
          stages_[atoi(name.c_str())] = {0x4000 + uint64_t(U16(h, p + es - 4)) * 0x800, uint32_t(U16(h, p + es - 2)) * 0x100};
      }
      off += 8 + es * cnt;
    }
    return !stages_.empty();
  }
  // Its arenas, by name.
  std::vector<int> Arenas() const {
    std::vector<int> l;
    for (const auto &n : Names(title_))
      if (stages_.count(n.stage))
        l.push_back(n.stage);
    return l;
  }
  std::map<uint16_t, Bytes> Stage(const disc::GameDisc &d, int n) const {
    const auto it = stages_.find(n);
    Bytes b;
    if (it == stages_.end() || !d.ReadPart(path_, it->second.first, it->second.second, b))
      return {};
    if (svrfmt::IsBpe(b)) {
      Bytes u;
      if (svrfmt::BpeDecode(b, u))
        b = std::move(u);
    }
    return ps2_star::detail::Pac(b);
  }

private:
  uint32_t title_ = 0;
  std::string path_;
  std::map<int, std::pair<uint64_t, uint32_t>> stages_;
};

namespace detail {

using ps2_star::Yobj;

// A texture whose alpha has two levels, the top one opaque, is drawn with the PS2's alpha test: the cut between them
// (0: not one).
inline int TwoLevelCut(const svrfmt::Image &m) {
  std::array<size_t, 256> n{};
  for (size_t i = 3; i < m.rgba.size(); i += 4)
    ++n[m.rgba[i]];
  size_t total = m.rgba.size() / 4, kinds = 0;
  std::vector<int> lv;
  for (int a = 0; a < 256; ++a)
    if (n[size_t(a)]) {
      ++kinds;
      if (double(n[size_t(a)]) >= 0.01 * double(total))
        lv.push_back(a);
    }
  if (!n[255] || kinds > 6 || lv.size() != 2 || lv[0] == 0)
    return 0;
  return (lv[0] + 255) / 2;
}

enum class Kind { kOpaque, kCut, kBlend };
inline Kind KindOf(const svrfmt::Image &m) {
  size_t under128 = 0, under250 = 0, mid = 0, total = m.rgba.size() / 4;
  int lowest = 255;
  for (size_t i = 3; i < m.rgba.size(); i += 4) {
    const int a = m.rgba[i];
    lowest = std::min(lowest, a);
    under128 += a < 128, under250 += a < 250, mid += a > 16 && a < 240;
  }
  if (lowest >= 200 || !total)
    return Kind::kOpaque;
  if (TwoLevelCut(m))
    return Kind::kCut;
  if (double(under128) < 0.002 * double(total) && double(under250) < 0.1 * double(total))
    return Kind::kOpaque;
  return double(mid) < 0.03 * double(total) ? Kind::kCut : Kind::kBlend;
}

// Transparent texels take their visible neighbours' colour (wrapped): the black they store stays off the edges.
inline void Bleed(svrfmt::Image &m, int steps = 8) {
  const int w = m.w, h = m.h;
  std::vector<uint8_t> known(size_t(w) * size_t(h));
  bool any = false, all = true;
  for (size_t i = 0; i < known.size(); ++i) {
    known[i] = m.rgba[i * 4 + 3] >= 128;
    any |= known[i] != 0, all &= known[i] != 0;
  }
  if (!any || all)
    return;
  for (int s = 0; s < steps; ++s) {
    auto next = known;
    auto src = m.rgba;
    bool grew = false;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const size_t at = size_t(y) * size_t(w) + size_t(x);
        if (known[at])
          continue;
        int c[3] = {}, n = 0;
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx) {
            const size_t q = size_t((y + dy + h) % h) * size_t(w) + size_t((x + dx + w) % w);
            if (known[q]) {
              ++n;
              for (size_t k = 0; k < 3; ++k)
                c[k] += src[q * 4 + k];
            }
          }
        if (n) {
          for (size_t k = 0; k < 3; ++k)
            m.rgba[at * 4 + k] = uint8_t(c[k] / n);
          next[at] = 1;
          grew = true;
        }
      }
    known = std::move(next);
    if (!grew)
      break;
  }
}

// Twice as large, its tiling wrapped round: the DXT 4 x 4 blocks of a small picture don't show.
inline svrfmt::Image Twice(const svrfmt::Image &m) {
  svrfmt::Image o;
  o.w = m.w * 2, o.h = m.h * 2;
  o.rgba.resize(size_t(o.w) * size_t(o.h) * 4);
  for (int y = 0; y < o.h; ++y)
    for (int x = 0; x < o.w; ++x) {
      const int x0 = (x + 2 * m.w - 1) / 2 % m.w, y0 = (y + 2 * m.h - 1) / 2 % m.h, x1 = (x0 + 1) % m.w,
                y1 = (y0 + 1) % m.h, fx = x & 1 ? 1 : 3, fy = y & 1 ? 1 : 3;  // (quarters of the second texel)
      for (int k = 0; k < 4; ++k) {
        const auto p = [&](int px, int py) { return int(m.rgba[(size_t(py) * size_t(m.w) + size_t(px)) * 4 + size_t(k)]); };
        o.rgba[(size_t(y) * size_t(o.w) + size_t(x)) * 4 + size_t(k)] =
            uint8_t(((p(x0, y0) * (4 - fx) + p(x1, y0) * fx) * (4 - fy) + (p(x0, y1) * (4 - fx) + p(x1, y1) * fx) * fy + 8) / 16);
      }
    }
  return o;
}

inline Bytes Dds(svrfmt::Image m, Kind kind) {
  int cut = 0;
  if (kind == Kind::kCut) {
    cut = TwoLevelCut(m);
    for (size_t i = 3; cut && i < m.rgba.size(); i += 4)
      m.rgba[i] = m.rgba[i] >= cut ? 255 : 0;
  }
  if (kind == Kind::kOpaque)
    for (size_t i = 3; i < m.rgba.size(); i += 4)
      m.rgba[i] = 255;
  else
    Bleed(m);
  while (std::max(m.w, m.h) * 2 <= (kind == Kind::kOpaque ? 512 : 256) || std::min(m.w, m.h) < 4)
    m = Twice(m);
  if (kind == Kind::kCut)
    for (size_t i = 3; i < m.rgba.size(); i += 4)
      m.rgba[i] = m.rgba[i] >= 128 ? 255 : 0;
  // (see-through pictures: one level only - smaller ones average the holes and a fence vanishes at a distance)
  return svrfmt::DdsEncode(m, kind == Kind::kOpaque ? svrfmt::DxtFormat::kDxt1 : svrfmt::DxtFormat::kDxt5,
                           kind == Kind::kOpaque);
}

// The models' flags: {model: its letters}.
inline std::map<int, std::vector<std::string>> Flags(const Bytes &d) {
  std::map<int, std::vector<std::string>> out;
  std::string line;
  for (size_t i = 0; i <= d.size(); ++i) {
    if (i < d.size() && d[i] != '\n' && d[i] != '\r' && d[i]) {
      line += char(d[i]);
      continue;
    }
    if (const size_t c = line.find("//"); c != std::string::npos)
      line.resize(c);
    std::vector<std::string> w(1);
    for (char c : line)
      if (c == ' ' || c == '\t') {
        if (!w.back().empty())
          w.emplace_back();
      } else {
        w.back() += c;
      }
    if (w.back().empty())
      w.pop_back();
    if (!w.empty() && std::all_of(w[0].begin(), w[0].end(), [](char c) { return c >= '0' && c <= '9'; }))
      out[atoi(w[0].c_str())] = {w.begin() + 1, w.end()};
    line.clear();
  }
  return out;
}

inline uint32_t MatFlags(const ps2_star::Sub &s) { return ps2_star::detail::U32(s.mat, 0x24); }

inline std::array<float, 4> Sphere(const std::vector<svrfmt::Vertex> &v) {
  float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
  for (const auto &p : v)
    for (int c = 0; c < 3; ++c)
      lo[c] = std::min(lo[c], p.pos[c]), hi[c] = std::max(hi[c], p.pos[c]);
  std::array<float, 4> s = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2, 0};
  float r = 0;
  for (const auto &p : v) {
    float d = 0;
    for (int c = 0; c < 3; ++c)
      d += (p.pos[c] - s[size_t(c)]) * (p.pos[c] - s[size_t(c)]);
    r = std::max(r, d);
  }
  s[3] = std::sqrt(r) + 0.01f;
  return s;
}

// A SvR 2011 arena mesh as its files have them: shader yDefault, vertex format 0 (one picture times the vertices' colour).
inline svrfmt::Mesh PlainMesh(bool both_sides) {
  svrfmt::Mesh m;
  m.raw.assign(0xB4, 0);
  svrfmt::PutBe32(&m.raw[0x64], 1);
  svrfmt::PutBe32(&m.raw[0x88], both_sides ? 4 : 6);  // (0x2: the back faces culled)
  m.palette = {1};
  m.shader = "yDefault";
  const auto f4 = [&](const char *n, float v) {
    Bytes b;
    for (int i = 0; i < 4; ++i)
      svrfmt::AppBeF(b, i == 3 ? 1.f : v);
    m.params.push_back({n, 0x0D, b});
  };
  const auto word = [&](const char *n, uint16_t t, uint32_t v) {
    Bytes b;
    svrfmt::AppBe32(b, v);
    m.params.push_back({n, t, b});
  };
  f4("g_f4MatAmbCol", 1);
  f4("g_f4MatDifCol", 1);
  f4("g_f4SpecularCol", 1);
  word("g_fSpecularLev", 0x0A, 0);
  word("g_iSpecularPow", 0x05, 5);
  word("g_fHDRAlpha", 0x0A, 0x3F800000);
  word("texDiffuse", 0x0F, 0);
  word("texSpecularMap", 0x0F, 0xFFFFFFFF);
  word("g_bUseGlow", 0x10, 0);
  word("texGlowMap", 0x0F, 0xFFFFFFFF);
  return m;
}

// What goes into one WWE '12-to-be model: its meshes by picture (and by side).
struct Builder {
  struct Part {
    svrfmt::Mesh mesh;
    std::string tex;
    bool both = false;
  };
  std::vector<Part> parts;

  // One submesh: its strips on welded vertices joined into one strip, each starting on an even place (its winding
  // kept). In a one-sided mesh a strip less than 3 m across gets a copy turned over: the PS2 drew both sides (his
  // flight cases wound inwards vanished), walls stay one-sided (a camera outside still sees in).
  void Add(const ps2_star::Mesh &m, const ps2_star::Sub &sub, const std::string &tex, bool both) {
    size_t corners = 0;
    for (const auto &st : sub.strips)
      corners += st.size() * 2;
    Part *p = nullptr;
    for (auto &q : parts)
      if (q.tex == tex && q.both == both && q.mesh.verts.size() + corners < 0xFFFF)
        p = &q;
    std::vector<uint16_t> idx;
    if (!p) {
      parts.push_back({PlainMesh(both), tex, both});
      p = &parts.back();
      p->mesh.strips.push_back({6, {}});
    }
    auto &V = p->mesh.verts;
    auto &UV = p->mesh.uvs;
    idx = std::move(p->mesh.strips[0].indices);
    std::map<std::tuple<uint32_t, float, float, uint32_t>, uint16_t> welded;
    const auto join = [&](uint16_t first, size_t odd) {
      if (idx.empty())
        return;
      const uint16_t last = idx.back();
      idx.push_back(last);
      idx.push_back(first);
      if (idx.size() % 2 != odd)
        idx.push_back(first);
    };
    for (const auto &st : sub.strips) {
      if (st.size() < 3 || std::any_of(st.begin(), st.end(), [&](const auto &c) { return (c.v & 0xFFFF) >= m.pos.size(); }))
        continue;
      std::vector<uint16_t> ids;
      double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
      for (const auto &c : st) {
        const uint32_t v = c.v & 0xFFFF;
        const auto key = std::make_tuple(v, c.s, c.t, c.color);
        auto it = welded.find(key);
        if (it == welded.end()) {
          svrfmt::Vertex x{};
          for (size_t k = 0; k < 3; ++k)
            x.pos[k] = float(m.pos[v][k]), x.normal[k] = float(m.nrm[v][k]);
          x.color = c.color;
          it = welded.emplace(key, uint16_t(V.size())).first;
          V.push_back(x);
          UV.push_back({c.s, c.t});
        }
        ids.push_back(it->second);
        for (size_t k = 0; k < 3; ++k)
          lo[k] = std::min(lo[k], m.pos[v][k]), hi[k] = std::max(hi[k], m.pos[v][k]);
      }
      join(ids[0], 0);
      idx.insert(idx.end(), ids.begin(), ids.end());
      if (!both && std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}) < 30) {
        std::vector<uint16_t> back;
        for (uint16_t i : ids) {
          svrfmt::Vertex x = V[i];
          for (float &n : x.normal)
            n = -n;
          back.push_back(uint16_t(V.size()));
          V.push_back(x);
          UV.push_back(std::array<float, 2>(UV[i]));
        }
        join(back[0], 1);
        idx.insert(idx.end(), back.begin(), back.end());
      }
    }
    p->mesh.strips[0].indices = std::move(idx);
  }

  // Its meshes [from, to) as a model's bytes (at most 64 a model: a bigger one crashed a load of his).
  Bytes Write(const std::string &name, size_t from, size_t to) const {
    svrfmt::Model m;
    m.header.assign(0x40, 0);
    svrfmt::PutBe32(&m.header[0x34 - 8], 1);
    m.name = name.substr(0, 15);
    m.group.assign(16, 0);
    svrfmt::PutBe32(&m.group[0], 1);
    std::vector<svrfmt::Vertex> all;
    for (size_t i = from; i < to; ++i) {
      if (parts[i].mesh.verts.empty())
        continue;
      svrfmt::Mesh s = parts[i].mesh;
      size_t slot = size_t(std::find(m.textures.begin(), m.textures.end(), parts[i].tex) - m.textures.begin());
      if (slot == m.textures.size())
        m.textures.push_back(parts[i].tex);
      for (auto &p : s.params)
        if (p.name == "texDiffuse")
          svrfmt::PutBe32(p.value.data(), uint32_t(slot));
      s.material = uint32_t(m.meshes.size());
      s.weights.assign(1, std::vector<svrfmt::Weight>(s.verts.size(), svrfmt::Weight{{0, 0, 0, 0}, 1.f}));
      s.sphere = Sphere(s.verts);
      all.insert(all.end(), s.verts.begin(), s.verts.end());
      m.meshes.push_back(std::move(s));
    }
    if (m.meshes.empty())
      return {};
    svrfmt::Node n;
    n.name = m.name;
    const auto sp = Sphere(all);
    std::copy(sp.begin(), sp.end(), n.sphere);
    m.nodes.push_back(n);
    return svrfmt::JboyWrite(m);
  }
};

}  // namespace detail

struct Info {
  int models = 0, see_through = 0, pictures = 0;
  int screen_pictures = 0;  // its screens' own pictures, kept behind the movies (shown in the match)
};

// A stage's pictures by name.
inline std::map<std::string, svrfmt::Image> Pictures(const std::map<uint16_t, Bytes> &stage) {
  auto bank = stage.find(200);
  if (bank == stage.end() || bank->second.size() < 48 || !std::memcmp(bank->second.data(), "TIM2", 4) ||
      !std::memcmp(bank->second.data(), "YOBJ", 4))
    bank = stage.find(0);  // (JBI: its 200 is a model)
  return bank == stage.end() ? std::map<std::string, svrfmt::Image>() : ps2_star::TexBank(bank->second);
}

// A stage -> an arena file of the SvR 2008 kind (EPAC STG /0000: the models, 200 the pictures, 50001 the flags) for
// port_svr_arena::Port. `taken`: picture names the WWE '12 arenas have for something else (theirs win: his are renamed).
// `ring`: the ring's pictures under WWE '12's names (ps2_look::Ring), kept instead of the base arena's.
inline bool Build(const std::map<uint16_t, Bytes> &stage, uint32_t title, const std::set<std::string> &taken, Bytes &out,
                  std::string *why, Info *info = nullptr, const std::vector<svrfmt::BundleTexture> *ring = nullptr) {
  using namespace detail;
  const auto fail = [&](const char *w) {
    if (why)
      *why = w;
    return false;
  };
  Info in;
  const bool old = title <= 0x50320003;  // (JBI, SYM, HCTP: older material flags)
  auto tex = Pictures(stage);
  if (tex.empty())
    return fail("this stage has no pictures, or they can't be read");
  std::map<std::string, Kind> kinds;
  for (const auto &[n, img] : tex)
    kinds[n] = KindOf(img);
  const auto fit = stage.find(50001);
  auto flags = fit != stage.end() ? Flags(fit->second) : std::map<int, std::vector<std::string>>();
  const auto has = [&](int id, const char *k) {
    const auto &f = flags[id];
    return std::find(f.begin(), f.end(), k) != f.end();
  };
  std::map<int, Yobj> models;
  for (const auto &[id, d] : stage)
    if (id < 900 && d.size() > 4 && !std::memcmp(d.data(), "YOBJ", 4)) {
      Yobj y;
      if (!ps2_star::ReadYobj(d, y) || y.meshes.empty())
        continue;
      // (the announce table, ar_jikkyo / ev_zikyo: a weapon of WWE '12's, put there by the game. "b": shown in Fighting
      // in the Crowd only.)
      if (y.name.rfind("ar_jikkyo", 0) == 0 || y.name.rfind("ev_zikyo", 0) == 0 || has(id, "b"))
        continue;
      double top = 1e30, low = -1e30, wide = 0;
      for (const auto &m : y.meshes)
        for (const auto &p : m.pos)
          top = std::min(top, p[1]), low = std::max(low, p[1]), wide = std::max({wide, std::fabs(p[0]), std::fabs(p[2])});
      // (a part a motion of the PS2 game moved, "m(10900)": lamps and their beams stored round the origin - the motions
      // don't come, and they would all shine in the middle of the ring)
      if ((wide < 65 || low > 5) &&
          std::any_of(flags[id].begin(), flags[id].end(), [](const std::string &k) { return k.rfind("m(", 0) == 0; }))
        continue;
      // (JBI: its ring - ropes, posts, turnbuckles, mat, apron - under scenery numbers)
      if (title == 0x50320001 && id >= 50 && wide < 65 && low - top > 0)
        continue;
      for (auto &t : y.textures)
        t = ps2_star::detail::Lower(t);
      models[id] = std::move(y);
    }
  if (models.size() < 5)
    return fail("this stage isn't an arena");
  // Which submeshes are drawn blended, by their material's flags (his notes): JBI / SYM / HCTP: without 0x02 in a model
  // that has it elsewhere; SvR 2004 on: 0x10 or 0x02.
  const auto old_mixed = [&](const Yobj &y) {
    for (const auto &m : y.meshes)
      for (const auto &s : m.subs)
        if (MatFlags(s) & 0x02)
          return true;
    return false;
  };
  const auto pic = [](const Yobj &y, const ps2_star::Sub &s) { return s.tex < y.textures.size() ? y.textures[s.tex] : std::string(); };
  const auto blended = [&](const ps2_star::Sub &s) { return !old && (MatFlags(s) & 0x12) != 0; };
  // The ramp is told by its model's name (port13::RampHeight, "..._slo..."); in SYM and JBI the names are numbers: the
  // model whose top is highest (2.5 m at most) on the aisle's middle line, from the ring-side to the stage (+z), is named so.
  if (std::none_of(models.begin(), models.end(), [](const auto &m) { return m.second.name.find("slo") != std::string::npos; })) {
    std::map<int, double> top;
    for (const auto &[id, y] : models)
      for (const auto &m : y.meshes)
        for (const auto &s : m.subs)
          for (const auto &st : s.strips)
            for (size_t i = 0; id < 800 && i + 2 < st.size(); ++i) {
              const uint32_t v[3] = {st[i].v & 0xFFFF, st[i + 1].v & 0xFFFF, st[i + 2].v & 0xFFFF};
              if (std::max({v[0], v[1], v[2]}) >= m.pos.size())
                continue;
              double lo[3] = {1e30, 1e30, 1e30}, hi[3] = {-1e30, -1e30, -1e30};
              for (uint32_t q : v)
                for (size_t k = 0; k < 3; ++k)
                  lo[k] = std::min(lo[k], m.pos[q][k]), hi[k] = std::max(hi[k], m.pos[q][k]);
              // (a flat piece a wrestler walks on: over x = 0, wide, no wall)
              if (lo[0] <= 0 && hi[0] >= 0 && hi[0] - lo[0] > 5 && lo[2] > 60 && hi[2] < 260 && lo[1] > -25 && lo[1] < -3 &&
                  hi[1] - lo[1] < 0.3 * (hi[2] - lo[2]))
                top[id] = std::min(top.count(id) ? top[id] : 0., lo[1]);
            }
    int ramp = -1;
    for (const auto &[id, h] : top)
      if (ramp < 0 || h < top[ramp])
        ramp = id;
    if (ramp >= 0)
      models[ramp].name = "p2_slope";
  }
  // The screens. 801 and 803: the movies' (their picture a stand-in the game filled: "den2", "titan_803", HCTP's ring
  // post), given OldSvrArena's movie name; one alone is the big screen (800 there). 800: the big screen's still picture, on
  // 803's quad: a stand-in too (64 x 32 at most: left out), or a real one. The real ones, and the "<show>_titan" ones of the
  // later games, are what the screens show in the match (WWE '12 draws no movie then): kept 3 cm behind the movies, under
  // names OldSvrArena doesn't take for a movie or a cover.
  const auto pictures_of = [&](const Yobj &y) {
    std::set<std::string> l;
    for (const auto &m : y.meshes)
      for (const auto &s : m.subs)
        l.insert(pic(y, s));
    return l;
  };
  const auto set_movie = [](Yobj &y) {
    y.textures.assign(std::max<size_t>(1, y.textures.size()), "titan_mov");
    // (SvR 2011's SummerSlam: a spare panel of it lies under the floor)
    for (auto &m : y.meshes)
      for (auto &s : m.subs)
        std::erase_if(s.strips, [&](const auto &st) {
          return !st.empty() && std::all_of(st.begin(), st.end(), [&](const auto &e) {
            return (e.v & 0xFFFF) < m.pos.size() && m.pos[e.v & 0xFFFF][1] > 2;
          });
        });
  };
  const auto set_cover = [&](Yobj &y) {
    for (auto &m : y.meshes)
      for (auto &q : m.pos)
        if (const double d = std::sqrt(q[0] * q[0] + q[2] * q[2]); d > 1)
          q[0] += 0.3 * q[0] / d, q[2] += 0.3 * q[2] / d;
    ++in.screen_pictures;
  };
  for (const int id : {801, 803})
    if (const auto it = models.find(id); it != models.end()) {
      if (pictures_of(it->second).size() < 3)
        set_movie(it->second);
      else {  // (SvR 2004's SummerSlam: an animated sign, not a screen)
        models[id - 200] = it->second;
        flags[id - 200] = flags[id];
        models.erase(it);
      }
    }
  if (const auto it = models.find(800); it != models.end()) {
    bool real = false;
    for (const auto &t : pictures_of(it->second))
      if (const auto p = tex.find(t); p != tex.end())
        real |= p->second.w * p->second.h > 64 * 32;
    Yobj y = it->second;
    models.erase(it);
    if (real) {
      set_cover(y);
      models[600] = std::move(y);
      flags[600] = {"n"};
    } else if (!models.count(803)) {
      set_movie(y);
      models[803] = std::move(y);
    }
  }
  if (models.count(801) + models.count(803) == 1) {
    const int id = models.count(801) ? 801 : 803;
    models[800] = models[id];
    models.erase(id);
  }
  for (auto &[id, y] : models)
    if (id < 600) {
      const auto l = pictures_of(y);
      if (!l.empty() && std::all_of(l.begin(), l.end(), [&](const std::string &t) {
            return tex.count(t) && (t.find("_titan") != std::string::npos || t.rfind("titan_logo", 0) == 0 ||
                                    t.rfind("titan_kari", 0) == 0);
          }))
        set_cover(y);
    }
  // A picture with alpha no blended part uses is opaque: the PS2's opaque path ignores it (his SvR 2004 ring mats, alpha
  // 124 everywhere, came out see-through).
  if (!old) {
    std::set<std::string> uses;
    for (const auto &[id, y] : models)
      for (const auto &m : y.meshes)
        for (const auto &s : m.subs)
          if (has(id, "s") || has(id, "a") || blended(s))
            uses.insert(pic(y, s));
    for (auto &[n, k] : kinds)
      if (k == Kind::kBlend && !uses.count(n))
        k = Kind::kOpaque;
  }
  // (the floor's shine is always blended: HCTP's, in two levels of alpha, came out as white boards)
  for (auto &[n, k] : kinds)
    if (n.rfind("tekari", 0) == 0)
      k = Kind::kBlend;
  const auto movie = [](const std::string &t) { return t.find("tit") != std::string::npos || t.find("mov") != std::string::npos; };
  std::map<int, std::pair<std::string, Builder>> built;
  std::map<int, std::string> letters;
  std::map<std::string, std::pair<int, Builder>> glass;  // {flags: the see-through parts of the plain models}
  std::set<std::string> used;
  std::map<std::string, std::string> rename;
  const auto named = [&](const std::string &t) {
    used.insert(t);
    if (!tex.count(t))
      return t;
    auto it = rename.find(t);
    if (it == rename.end()) {
      std::string n = t;
      if (const size_t at = n.find("titan"); at != std::string::npos)
        n.replace(at, 5, "tv");
      if (taken.count(n) || (n != t && tex.count(n)))
        n = ("p2_" + n).substr(0, 15);
      it = rename.emplace(t, n).first;
    }
    return it->second;
  };
  for (const auto &[id, y] : models) {
    const bool whole = has(id, "s") || has(id, "a"), mixed = old && old_mixed(y);
    std::string keep, light;
    for (const auto &k : flags[id])
      if (k.rfind("l(", 0) == 0)
        light = k;
      else if (k == "s" || k == "a" || k == "k" || k == "z" || k == "r" || k == "y" || k == "n" || k == "e" || k == "g" || k == "w")
        keep += " " + k;
    if (!light.empty())
      keep += " " + light;
    letters[id] = keep;
    std::string see = " s";
    for (const auto &k : flags[id])
      if (k == "r" || k == "y" || k == "n" || k == "e" || k == "g" || k == "w" || k == light)
        see += " " + k;
    for (const auto &m : y.meshes)
      for (const auto &s : m.subs) {
        const std::string t = pic(y, s);
        // (pictures the stage hasn't, but the screens': JBI's ring mat and apron, from its shows' own sets - left out)
        const auto k = kinds.find(t);
        if (t.empty() || (k == kinds.end() && !movie(t)))
          continue;
        const Kind kind = k == kinds.end() ? Kind::kOpaque : k->second;
        // (the floor's shine, "tekari": full white under WWE '12's lights, the old games' dimmed it - a quarter)
        ps2_star::Sub dim;
        const ps2_star::Sub *part = &s;
        if (t.rfind("tekari", 0) == 0) {
          dim = s;
          for (auto &st : dim.strips)
            for (auto &c : st)
              c.color = (c.color >> 24) / 4 << 24 | (c.color & 0xFFFFFF);
          part = &dim;
        }
        if (!whole && kind == Kind::kBlend && (part == &dim || (old ? !mixed || !(MatFlags(s) & 0x02) : blended(s))))
          glass[see].second.Add(m, *part, named(t), true);
        else
          built.try_emplace(id, y.name, Builder{}).first->second.second.Add(m, *part, named(t), whole || kind != Kind::kOpaque);
      }
  }
  // Numbers: a model's own, but those Port takes for moving lights and those past the visibility tree (the screens, 800 on,
  // keep theirs).
  std::set<int> ids;
  const auto good = [](int id) { return (id < 390 || id >= 800) && id != 200 && id != 201 && !(id >= 230 && id <= 269) && !(id >= 300 && id <= 305); };
  for (const auto &[id, b] : built)
    if (good(id))
      ids.insert(id);
  int next = 270;
  const auto free_id = [&]() {
    while (next < 390 && (ids.count(next) || !good(next)))
      ++next;
    if (next >= 390)
      for (next = 100; next < 230 && (ids.count(next) || next == 200 || next == 201);)
        ++next;
    if (next >= 230 && next < 270)
      return -1;
    ids.insert(next);
    return next;
  };
  svrfmt::EpacGroup group;
  group.type = "STG ";
  std::vector<svrfmt::PachEntry> pach;
  std::string text;
  const auto put = [&](int id, const std::string &name, const Builder &b, const std::string &fl) {
    for (size_t at = 0; at < b.parts.size(); at += 64) {
      const int n = at || id < 0 ? free_id() : id;
      if (n < 0)
        return false;
      const Bytes d = b.Write(at ? name.substr(0, 12) + "_" + std::to_string(at / 64) : name, at,
                              std::min(b.parts.size(), at + 64));
      if (d.empty())
        continue;
      pach.push_back({uint32_t(n), svrfmt::BpeEncodeStored(d)});
      text += std::to_string(n) + fl + "\r\n";
      ++in.models;
    }
    return true;
  };
  for (const auto &[id, b] : built)
    if (!put(good(id) ? id : -1, b.first, b.second, letters[id]))
      return fail("too many models");
  int g = 0;
  for (const auto &[fl, b] : glass) {
    if (!put(-1, "p2_glass" + std::to_string(g++), b.second, fl))
      return fail("too many models");
    ++in.see_through;
  }
  text += "\r\n//------\r\n";
  std::vector<svrfmt::BundleTexture> pics;
  for (const auto &t : used)
    if (const auto it = tex.find(t); it != tex.end())
      pics.push_back({rename[t], "dds", Dds(it->second, kinds[t])});
  if (ring)
    for (const auto &r : *ring)
      if (std::none_of(pics.begin(), pics.end(), [&](const svrfmt::BundleTexture &p) { return p.name == r.name; }))
        pics.push_back(r);
  in.pictures = int(pics.size());
  pach.push_back({200, svrfmt::BpeEncodeStored(svrfmt::BundleWrite(pics))});
  pach.push_back({50001, svrfmt::BpeEncodeStored(Bytes(text.begin(), text.end()))});
  std::sort(pach.begin(), pach.end(), [](const auto &a, const auto &b) { return a.id < b.id; });
  group.entries.push_back({"0000", svrfmt::PachWrite(pach)});
  svrfmt::Epac e;
  e.header.assign(0x800, 0);
  std::memcpy(e.header.data(), "EPAC", 4);
  e.groups.push_back(std::move(group));
  out = svrfmt::EpacWrite(e);
  if (info)
    *info = in;
  return true;
}

// Every picture name of a WWE '12 arena file (Build's `taken`).
inline std::set<std::string> PictureNames(const Bytes &arena12) {
  std::set<std::string> names;
  svrfmt::Archive a;
  if (!svrfmt::ArchiveOpen(arena12, a, nullptr) || a.root.kids.empty() || !svrfmt::ArchiveExpand(a.root.kids[0]))
    return names;
  for (const auto &k : a.root.kids[0].kids) {
    std::vector<svrfmt::BundleTexture> t;
    if (k.id >= 400 && k.id <= 402 && svrfmt::BundleRead(svrfmt::ArchiveData(k), t))
      for (const auto &x : t)
        names.insert(x.name);
  }
  return names;
}

}  // namespace ps2_arena
