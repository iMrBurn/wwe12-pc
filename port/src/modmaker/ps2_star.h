// A superstar of a PS2 SmackDown disc (2.0, "PS2 sources"): Just Bring It, Shut Your Mouth, Here Comes the Pain,
// SvR 2004, 2006, and the PS2 SvR 2007-2010, made into a WWE '12 attire through fbx_star's builder (SourceToAttire:
// posed and sized on the base's skeleton, one colour picture).
//
// Rewritten in C++ from Kaiko's tools/ps2_char.py (WWE SmackDown vs. Raw 2011 PC port, MIT licence, KaikoClanworth1
// and contributors, https://github.com/KaikoClanworth1/wwe-svr2011-pc): the archives, the YOBJ models, the RTX3 / TIM2
// pictures, which models are a superstar's attires. His tool built a SvR 2011 model; here the model goes into a
// fbx_star::detail::Source as an FBX's does. The player's own disc, read in place: a mod made from it is for their own
// use, never shared (manifest private=1).
//
// The data (ps2_char.py's notes):
//  - PAC/CH.PAC (CH2, CH3; PAC/CH/...; JBI: CH.PAC at the root): DPAC (HCTP to the PS2 2009) or DPK8 (PS2 2010 / 2011),
//    a table from 0x800, data from 0x4000 + sector * 0x800. DPAC numbered groups (count | 0x8000, start sector, then
//    {u16 id, u16 size / 0x100}, each entry 0x800-aligned), named ones {name4 (hex: the id), u16 sector, u16 size};
//    DPK8 {name8 (hex), u16 sector, u16 size}. Ids XXYZ: character, attire, part; DPK8 "000" + 3-digit superstar,
//    attire, part.
//  - each entry a PAC ("PAC ", u32 n, n x {u16 id, u24 offset, u24 size}), its parts BPE'd or not: 2 the YOBJ model,
//    6 / 7 / 26 / 27 attached parts (pads), 9 the texture bank (JBI: 1 a TIM2 strip).
//  - YOBJ: little-endian, pointers from byte 8; nodes (0x50: name, t, r radians XYZ, parent), meshes of batches
//    (vertex count, 1-4 influences, positions, normals, bones) and submeshes (a texture slot, triangle strips of
//    {s, t, q, vertex}); weights f32x4 in runs after a VIF tag (0x6C......).
//  - RTX3 (PSMT8 / PSMT4 with a CT32 CSM1 palette, or PSMCT32), alpha 0..0x80.
// Axes and units as SvR 2011 (and WWE '12): 10 cm, y down, -z front, +x left; the bind pose a T-pose (the builder
// turns the bones to the base's).
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "../launcher/game_disc.h"
#include "fbx_star.h"
#include "rig_map.h"
#include "svrfmt/pac.h"
#include "svrfmt/texture.h"

namespace ps2_star {

using Bytes = std::vector<uint8_t>;

namespace detail {

inline uint32_t U32(const Bytes &d, size_t o) { return o + 4 <= d.size() ? uint32_t(d[o] | d[o + 1] << 8 | d[o + 2] << 16 | uint32_t(d[o + 3]) << 24) : 0; }
inline uint16_t U16(const Bytes &d, size_t o) { return o + 2 <= d.size() ? uint16_t(d[o] | d[o + 1] << 8) : 0; }
inline float F32(const Bytes &d, size_t o) {
  const uint32_t u = U32(d, o);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
inline std::string CStr(const Bytes &d, size_t o, size_t n) {
  std::string s;
  for (size_t i = 0; i < n && o + i < d.size() && d[o + i]; ++i)
    s += char(d[o + i]);
  return s;
}
inline std::string Lower(std::string s) {
  for (auto &c : s)
    c = char(std::tolower(uint8_t(c)));
  return s;
}
inline bool IsHex(const std::string &s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isxdigit(uint8_t(c)) != 0; });
}

// An inner PAC -> {id: bytes} (BPE'd ones unpacked).
inline std::map<uint16_t, Bytes> Pac(const Bytes &d) {
  std::map<uint16_t, Bytes> out;
  if (d.size() < 8 || std::memcmp(d.data(), "PAC ", 4))
    return out;
  const uint32_t n = U32(d, 4);
  const size_t base = 8 + size_t(8) * n;
  for (uint32_t i = 0; i < n && 16 + 8 * size_t(i) <= d.size(); ++i) {
    const size_t e = 8 + 8 * size_t(i);
    const size_t o = d[e + 2] | d[e + 3] << 8 | size_t(d[e + 4]) << 16, s = d[e + 5] | d[e + 6] << 8 | size_t(d[e + 7]) << 16;
    if (base + o + s > d.size())
      continue;
    Bytes b(d.begin() + std::ptrdiff_t(base + o), d.begin() + std::ptrdiff_t(base + o + s));
    if (svrfmt::IsBpe(b)) {
      Bytes u;
      if (svrfmt::BpeDecode(b, u))
        b = std::move(u);
    }
    out[U16(d, e)] = std::move(b);
  }
  return out;
}

// A character archive's table (DPAC / DPK8) -> {model id: (offset, size)} (ps2_char.dpac / dpk8).
inline void ArchiveTable(const Bytes &h, std::map<uint32_t, std::pair<uint64_t, uint32_t>> &out, bool &dpk8) {
  dpk8 = h.size() >= 4 && !std::memcmp(h.data(), "DPK8", 4);
  if (h.size() < 0x4000 || (!dpk8 && std::memcmp(h.data(), "DPAC", 4)))
    return;
  size_t off = 0x800;
  while (off + 8 <= 0x4000 && (h[off] | h[off + 1] | h[off + 2] | h[off + 3])) {
    const std::string tag = CStr(h, off, 4);
    const bool emd = tag.rfind("EMD", 0) == 0;
    if (dpk8) {
      uint32_t n = U32(h, off + 4);
      const size_t es = n & 0x4000 ? 12 : 8;
      n &= 0x3FFF;
      const size_t cnt = es == 12 ? n / 3 : n / 2;  // (the count field in 4-byte words)
      for (size_t i = 0; i < cnt; ++i) {
        const size_t p = off + 8 + es * i;
        if (p + es > h.size())
          return;
        std::string name = CStr(h, p, es - 4);
        while (!name.empty() && name.back() == ' ')
          name.pop_back();
        if (emd && IsHex(name))
          out[uint32_t(std::stoul(name, nullptr, 16))] = {0x4000 + uint64_t(U16(h, p + es - 4)) * 0x800,
                                                          uint32_t(U16(h, p + es - 2)) * 0x100};
      }
      off += 8 + es * cnt;
      continue;
    }
    const uint16_t n = U16(h, off + 4), start = U16(h, off + 6);
    if (n & 0x8000) {  // numbered: {u16 id, u16 size / 0x100}, one after another from the start sector
      uint64_t pos = 0x4000 + uint64_t(start) * 0x800;
      for (size_t i = 0; i < size_t(n & 0x7FFF); ++i) {
        const uint32_t sz = uint32_t(U16(h, off + 10 + 4 * i)) * 0x100;
        if (emd)
          out[U16(h, off + 8 + 4 * i)] = {pos, sz};
        pos += (sz + 0x7FF) & ~uint64_t(0x7FF);
      }
      off += 8 + 4 * size_t(n & 0x7FFF);
    } else {  // named: {name4, u16 sector, u16 size / 0x100}; the count field in 4-byte words
      size_t cnt = 0;
      for (; cnt < size_t(n / 2) && off + 16 + 8 * cnt <= h.size(); ++cnt) {
        const size_t p = off + 8 + 8 * cnt;
        const std::string name = CStr(h, p, 4);
        if (name.empty())
          break;
        if (emd && IsHex(name))
          out[uint32_t(std::stoul(name, nullptr, 16))] = {0x4000 + uint64_t(U16(h, p + 4)) * 0x800,
                                                          uint32_t(U16(h, p + 6)) * 0x100};
      }
      off += 8 + 8 * cnt;
    }
  }
}

}  // namespace detail

// ---- YOBJ

struct Node {
  std::string name;
  int parent = -1;
  double world[4][4] = {};  // (row vectors: p' = p * world)
};
struct StripVertex {
  uint32_t v = 0;
  float s = 0, t = 0;
  uint32_t color = 0xFFFFFFFF;  // (ARGB: an arena's baked light, ps2_arena.h)
};
struct Sub {
  uint32_t tex = 0;
  std::vector<std::vector<StripVertex>> strips;
  Bytes mat;  // (0xC0 bytes: flags at +0x24)
};
struct Mesh {
  std::vector<std::array<double, 3>> pos, nrm;
  std::vector<std::vector<std::pair<int, double>>> infl;  // (node, weight)
  std::vector<Sub> subs;
};
struct Yobj {
  std::string name;
  std::vector<std::string> textures;
  std::vector<Node> nodes;
  std::vector<Mesh> meshes;
  int Vertices() const {
    size_t n = 0;
    for (const auto &m : meshes)
      n += m.pos.size();
    return int(n);
  }
};

inline bool ReadYobj(const Bytes &d, Yobj &y, std::string *why = nullptr) {
  using namespace detail;
  y = Yobj{};
  auto fail = [&](const std::string &w) {
    if (why)
      *why = w;
    return false;
  };
  if (d.size() < 0x34 || std::memcmp(d.data(), "YOBJ", 4))
    return fail("not a YOBJ model");
  const size_t B = 8;
  const uint32_t nmesh = U32(d, 0x18), nnode = U32(d, 0x1C), ntex = U32(d, 0x20);
  if (nmesh > 4096 || nnode > 1024 || ntex > 1024)
    return fail("a YOBJ out of bounds");
  y.name = CStr(d, U32(d, 0x30) + B, 16);
  for (uint32_t i = 0; i < ntex; ++i)
    y.textures.push_back(CStr(d, U32(d, 0x2C) + B + 16 * size_t(i), 16));
  const size_t pn = U32(d, 0x28) + B;
  for (uint32_t i = 0; i < nnode; ++i) {
    const size_t e = pn + 0x50 * size_t(i);
    if (e + 0x50 > d.size())
      return fail("a YOBJ node out of bounds");
    Node nd;
    nd.name = CStr(d, e, 16);
    const double rx = F32(d, e + 32), ry = F32(d, e + 36), rz = F32(d, e + 40);
    const double cx = std::cos(rx), sx = std::sin(rx), cy = std::cos(ry), sy = std::sin(ry), cz = std::cos(rz), sz = std::sin(rz);
    const double X[3][3] = {{1, 0, 0}, {0, cx, sx}, {0, -sx, cx}}, Y[3][3] = {{cy, 0, -sy}, {0, 1, 0}, {sy, 0, cy}},
                 Z[3][3] = {{cz, sz, 0}, {-sz, cz, 0}, {0, 0, 1}};
    double XY[3][3] = {}, T[4][4] = {};
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k)
          XY[r][c] += X[r][k] * Y[k][c];
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c)
        for (int k = 0; k < 3; ++k)
          T[r][c] += XY[r][k] * Z[k][c];
    for (int c = 0; c < 3; ++c)
      T[3][c] = F32(d, e + 16 + 4 * size_t(c));
    T[3][3] = 1;
    const int parent = int(U32(d, e + 48));
    if (parent >= 0 && parent < int(i)) {
      nd.parent = parent;
      const auto &P = y.nodes[size_t(parent)].world;
      for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) {
          double s = 0;
          for (int k = 0; k < 4; ++k)
            s += T[r][k] * P[k][c];
          nd.world[r][c] = s;
        }
    } else {
      std::memcpy(nd.world, T, sizeof(T));
    }
    y.nodes.push_back(std::move(nd));
  }
  const size_t pm = U32(d, 0x24) + B;
  for (uint32_t mi = 0; mi < nmesh; ++mi) {
    const size_t e = pm + 0x40 * size_t(mi);
    if (e + 0x40 > d.size())
      return fail("a YOBJ mesh out of bounds");
    const uint32_t nbat = U32(d, e), nsub = U32(d, e + 4);
    const size_t pb = U32(d, e + 8) + B, ps = U32(d, e + 0xC) + B;
    size_t pw = U32(d, e + 0x1C) + B;
    Mesh m;
    uint32_t left = 0;
    for (uint32_t bi = 0; bi < nbat; ++bi) {
      const size_t q = pb + 0x20 * size_t(bi);
      const uint32_t cnt = U32(d, q), ninf = U32(d, q + 4);
      const size_t pp = U32(d, q + 8) + B, pnn = U32(d, q + 12) + B;
      if (ninf < 1 || ninf > 4)
        return fail("a batch with " + std::to_string(ninf) + " influences");
      if (pp + 16 * size_t(cnt) > d.size() || pnn + 16 * size_t(cnt) > d.size())
        return fail("a YOBJ batch out of bounds");
      int nodes[4];
      for (int k = 0; k < 4; ++k)
        nodes[k] = int(U32(d, q + 16 + 4 * size_t(k))) - 1;
      for (uint32_t v = 0; v < cnt; ++v) {
        m.pos.push_back({F32(d, pp + 16 * v), F32(d, pp + 16 * v + 4), F32(d, pp + 16 * v + 8)});
        m.nrm.push_back({F32(d, pnn + 16 * v), F32(d, pnn + 16 * v + 4), F32(d, pnn + 16 * v + 8)});
      }
      if (ninf == 1) {
        for (uint32_t v = 0; v < cnt; ++v)
          m.infl.push_back({{nodes[0], 1.0}});
        left = 0;
        continue;
      }
      for (uint32_t v = 0; v < cnt; ++v) {
        if (!left) {  // (a new run: its VIF tag)
          const uint32_t tag = U32(d, pw + 12);
          if (tag >> 24 != 0x6C)
            return fail("no weights tag");
          left = (tag >> 16) & 0xFF;
          pw += 16;
        }
        if (pw + 16 > d.size())
          return fail("the weights out of bounds");
        std::vector<std::pair<int, double>> l;
        for (uint32_t k = 0; k < ninf; ++k)
          if (const float w = F32(d, pw + 4 * k); w > 0)
            l.push_back({nodes[k], w});
        pw += 16;
        --left;
        m.infl.push_back(std::move(l));
      }
    }
    for (uint32_t si = 0; si < nsub; ++si) {
      const size_t s = ps + 0xD0 * size_t(si);
      if (s + 0xD0 > d.size())
        return fail("a YOBJ submesh out of bounds");
      Sub sub;
      sub.tex = U32(d, s + 0x28);
      sub.mat.assign(d.begin() + std::ptrdiff_t(s), d.begin() + std::ptrdiff_t(s + 0xC0));
      const uint32_t npk = U32(d, s + 0xC4);
      const size_t pt = U32(d, s + 0xC8) + B;
      for (uint32_t k = 0; k < npk; ++k) {
        const uint32_t nvk = U32(d, pt + 16 * size_t(k) + 8);
        const size_t pd = U32(d, pt + 16 * size_t(k) + 12) + B;
        if (pd + 32 * size_t(nvk) > d.size())
          return fail("a strip out of bounds");
        std::vector<StripVertex> strip;
        for (uint32_t j = 0; j < nvk; ++j) {
          float q = F32(d, pd + 32 * j + 8);
          if (q == 0)
            q = 1;
          auto c8 = [&](size_t k) {
            const float f = F32(d, pd + 32 * j + 16 + 4 * k) * 255.f + 0.5f;
            return uint32_t(f > 255 ? 255 : f > 0 ? int(f) : 0);
          };
          strip.push_back({U32(d, pd + 32 * j + 12), F32(d, pd + 32 * j) / q, F32(d, pd + 32 * j + 4) / q,
                           c8(3) << 24 | c8(0) << 16 | c8(1) << 8 | c8(2)});
        }
        sub.strips.push_back(std::move(strip));
      }
      m.subs.push_back(std::move(sub));
    }
    if (m.infl.size() != m.pos.size())
      return fail("weights and vertices don't match");
    y.meshes.push_back(std::move(m));
  }
  return true;
}

// A YOBJ's vertex count only (its batches' counts).
inline int YobjVertices(const Bytes &d) {
  using namespace detail;
  if (d.size() < 0x34 || std::memcmp(d.data(), "YOBJ", 4))
    return 0;
  const uint32_t nmesh = std::min<uint32_t>(U32(d, 0x18), 4096);
  const size_t pm = U32(d, 0x24) + 8;
  int n = 0;
  for (uint32_t mi = 0; mi < nmesh; ++mi) {
    const size_t e = pm + 0x40 * size_t(mi);
    const uint32_t nbat = std::min<uint32_t>(U32(d, e), 4096);
    const size_t pb = U32(d, e + 8) + 8;
    for (uint32_t bi = 0; bi < nbat; ++bi)
      n += int(std::min<uint32_t>(U32(d, pb + 0x20 * size_t(bi)), 65536));
  }
  return n;
}

// ---- pictures

// RTX3 -> RGBA (alpha 0..255). size: the bank entry's size (some games' header offsets are 8 bytes short: then taken
// from the block's end).
inline bool Rtx3(const Bytes &t, size_t size, svrfmt::Image &img) {
  using namespace detail;
  if (t.size() < 0x40 || std::memcmp(t.data(), "RTX3", 4))
    return false;
  const uint64_t h23 = U32(t, 8) | uint64_t(U32(t, 12)) << 32;
  const uint32_t psm = uint32_t(h23 >> 20) & 0x3F, h8 = U32(t, 32);
  const int w = int(h8 & 0xFFFF), hh = int(h8 >> 16);
  size_t po = U32(t, 40), co = U32(t, 60);
  if (w <= 0 || hh <= 0 || w > 4096 || hh > 4096)
    return false;
  const size_t np = size_t(w) * size_t(hh);
  if (size && (psm == 0x13 || psm == 0x14)) {
    const size_t pal_bytes = psm == 0x13 ? 1024 : 64, pix_bytes = psm == 0x13 ? np : np / 2;
    const long long delta = (long long)size - (long long)pal_bytes - (long long)co;
    if ((delta == 4 || delta == 8 || delta == 16) && po + size_t(delta) + pix_bytes == co + size_t(delta))
      po += size_t(delta), co += size_t(delta);
  }
  img.w = w, img.h = hh;
  img.rgba.assign(np * 4, 0);
  auto a2 = [](uint8_t a) { return uint8_t(std::min(255, a * 2)); };
  if (psm == 0x00) {
    if (po + np * 4 > t.size())
      return false;
    for (size_t i = 0; i < np; ++i) {
      std::memcpy(&img.rgba[i * 4], &t[po + i * 4], 3);
      img.rgba[i * 4 + 3] = a2(t[po + i * 4 + 3]);
    }
    return true;
  }
  if (psm != 0x13 && psm != 0x14)
    return false;
  const size_t ncol = psm == 0x13 ? 256 : 16;
  if (co + ncol * 4 > t.size() || po + (psm == 0x13 ? np : np / 2) > t.size())
    return false;
  std::array<std::array<uint8_t, 4>, 256> pal{};
  for (size_t i = 0; i < ncol; ++i) {
    const size_t si = psm == 0x13 ? ((i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1)) : i;  // (CSM1 swizzle)
    for (int c = 0; c < 3; ++c)
      pal[i][size_t(c)] = t[co + si * 4 + size_t(c)];
    pal[i][3] = a2(t[co + si * 4 + 3]);
  }
  for (size_t i = 0; i < np; ++i) {
    const uint8_t ix = psm == 0x13 ? t[po + i] : uint8_t(i & 1 ? t[po + i / 2] >> 4 : t[po + i / 2] & 15);
    std::memcpy(&img.rgba[i * 4], pal[ix].data(), 4);
  }
  return true;
}

// A texture bank (entry 9) -> {lower-case name: picture}.
inline std::map<std::string, svrfmt::Image> TexBank(const Bytes &d) {
  using namespace detail;
  std::map<std::string, svrfmt::Image> out;
  const uint32_t n = std::min<uint32_t>(U32(d, 0), 1024);
  for (uint32_t i = 0; i < n; ++i) {
    const size_t e = 0x10 + 0x20 * size_t(i);
    if (e + 0x20 > d.size())
      break;
    const uint32_t size = U32(d, e + 20), off = U32(d, e + 24);
    if (off >= d.size())
      continue;
    const Bytes t(d.begin() + off, d.begin() + std::ptrdiff_t(std::min<size_t>(d.size(), size_t(off) + size + 0x40)));
    svrfmt::Image img;
    if (Rtx3(t, size, img))
      out[Lower(CStr(d, e, 16))] = std::move(img);
  }
  return out;
}

// TIM2 (its first picture) -> RGBA: 32 / 24-bit, or 8 / 4-bit with a CLUT (CT32, CT24, CT16; CSM1 unless CSM2).
inline bool Tim2(Bytes b, svrfmt::Image &img) {
  using namespace detail;
  if (b.size() < 0x30 || std::memcmp(b.data(), "TIM2", 4))
    return false;
  if (b[5] == 1 && b.size() > 0x80)  // (format 1: the picture header 128-byte aligned)
    b.erase(b.begin() + 16, b.begin() + 0x80);
  const uint32_t img_size = U32(b, 24);
  const uint16_t hdr = U16(b, 28), ncol = U16(b, 30);
  const uint8_t clut_type = b[34], img_type = b[35];
  const int w = U16(b, 36), h = U16(b, 38);
  const size_t data = 16 + size_t(hdr), np = size_t(w) * size_t(h);
  if (!w || !h)
    return false;
  img.w = w, img.h = h;
  img.rgba.assign(np * 4, 255);
  auto a2 = [](uint8_t a) { return uint8_t(std::min(255, a * 2)); };
  if (img_type == 3 || img_type == 2) {
    const size_t bpp = img_type == 3 ? 4 : 3;
    if (data + np * bpp > b.size())
      return false;
    for (size_t i = 0; i < np; ++i) {
      std::memcpy(&img.rgba[i * 4], &b[data + i * bpp], 3);
      img.rgba[i * 4 + 3] = bpp == 4 ? a2(b[data + i * 4 + 3]) : 255;
    }
    return true;
  }
  if (img_type != 4 && img_type != 5)
    return false;
  const size_t cp = data + img_size, ct = clut_type & 0x1F;
  std::vector<std::array<uint8_t, 4>> pal(ncol);
  for (size_t i = 0; i < ncol; ++i) {
    if (ct == 3 && cp + i * 4 + 4 <= b.size())
      pal[i] = {b[cp + i * 4], b[cp + i * 4 + 1], b[cp + i * 4 + 2], a2(b[cp + i * 4 + 3])};
    else if (ct == 2 && cp + i * 3 + 3 <= b.size())
      pal[i] = {b[cp + i * 3], b[cp + i * 3 + 1], b[cp + i * 3 + 2], 255};
    else if (cp + i * 2 + 2 <= b.size()) {
      const uint16_t v = U16(b, cp + i * 2);
      pal[i] = {uint8_t((v & 31) << 3), uint8_t(((v >> 5) & 31) << 3), uint8_t(((v >> 10) & 31) << 3),
                uint8_t(v & 0x8000 ? 255 : 0)};
    }
  }
  if (img_type == 5 && !(clut_type & 0x80)) {
    auto p2 = pal;
    for (size_t i = 0; i < pal.size(); ++i) {
      const size_t si = (i & 0xE7) | ((i & 8) << 1) | ((i & 16) >> 1);
      if (si < p2.size())
        pal[i] = p2[si];
    }
  }
  if (data + (img_type == 5 ? np : np / 2) > b.size() || pal.empty())
    return false;
  for (size_t i = 0; i < np; ++i) {
    const size_t ix = img_type == 5 ? b[data + i] : (i & 1 ? b[data + i / 2] >> 4 : b[data + i / 2] & 15);
    std::memcpy(&img.rgba[i * 4], pal[std::min(ix, pal.size() - 1)].data(), 4);
  }
  return true;
}

// ---- the games

class Game {
 public:
  enum Kind { kYukes, kSym, kJbi };

  // The disc's character archives (ps2_char.Yukes / SYM / JBI).
  bool Open(const disc::GameDisc &d, std::string *why = nullptr) {
    disc_ = &d;
    entries_.clear();
    verts_.clear();
    chars_.clear();
    const bool root_ch = d.SizeOf("CH.PAC") > 0, pac_ch = d.SizeOf("PAC/CH.PAC") > 0;
    kind_ = root_ch && !pac_ch ? kJbi : d.SizeOf("PAC/DJ.PAC") > 0 && d.SizeOf("PAC/FINKEL.PAC") > 0 ? kSym : kYukes;
    old_materials_ = kind_ != kYukes || hctp_;
    for (const char *p : {"PAC/CH.PAC", "PAC/CH2.PAC", "PAC/CH3.PAC", "PAC/CH/CH.PAC", "PAC/CH/CH2.PAC",
                          "PAC/CH/CH3.PAC", "CH.PAC", "CH2.PAC"}) {
      Bytes head;
      if (d.SizeOf(p) < 0x4000 || !d.ReadPart(p, 0, 0x4000, head))
        continue;
      std::map<uint32_t, std::pair<uint64_t, uint32_t>> t;
      bool k8 = false;
      detail::ArchiveTable(head, t, k8);
      for (const auto &[id, loc] : t)
        entries_[id] = {p, loc.first, loc.second};
      dpk8_ |= k8 && !t.empty();
    }
    if (entries_.empty()) {
      if (why)
        *why = "no character archive (CH.PAC) on this disc";
      return false;
    }
    return true;
  }
  // HCTP's materials (old flags) though its archives are SvR 2004's kind: set by the caller from the disc's title.
  void SetOldMaterials(bool v) { old_materials_ = v || kind_ != kYukes; }
  bool OldMaterials() const { return old_materials_; }
  Kind kind() const { return kind_; }
  size_t Entries() const { return entries_.size(); }

  // An entry's PAC.
  std::map<uint16_t, Bytes> Entry(uint32_t id) const {
    const auto it = entries_.find(id);
    Bytes b;
    if (it == entries_.end() || !disc_->ReadPart(it->second.path, it->second.off, it->second.size, b))
      return {};
    return detail::Pac(b);
  }
  // A model's vertex count (0: none), cached.
  int Vertices(uint32_t id) {
    if (const auto it = verts_.find(id); it != verts_.end())
      return it->second;
    const auto e = Entry(id);
    const auto m = e.find(2);
    return verts_[id] = m == e.end() ? 0 : YobjVertices(m->second);
  }

  // {character: {attire: model id}}: each attire's biggest model (gear under 600 vertices). progress(done, total).
  const std::map<int, std::map<int, uint32_t>> &Characters(const std::function<void(size_t, size_t)> &progress = {}) {
    if (!chars_.empty())
      return chars_;
    size_t done = 0;
    for (const auto &[id, loc] : entries_) {
      Vertices(id);
      if (progress)
        progress(++done, entries_.size());
    }
    if (kind_ == kJbi) {
      for (const auto &[id, n] : verts_)
        if (n >= kGearVerts)
          chars_[int(id)][0] = id;
      return chars_;
    }
    if (kind_ == kSym) {  // (ids character * 16 + n: 0/1, 2/3, 4/5 an attire's detailed and match body; 6-9 more)
      for (const auto &[id, n] : verts_) {
        const int ch = int(id >> 4), k = int(id & 15);
        if (k <= 5 && n > 0) {
          auto &ats = chars_[ch];
          if (!ats.count(k / 2) || k % 2 == 0)
            ats[k / 2] = id;
        }
      }
      for (const auto &[id, n] : verts_) {
        const int ch = int(id >> 4), k = int(id & 15);
        if (k < 6 || k > 9 || n < kGearVerts)
          continue;
        auto &ats = chars_[ch];
        ats[ats.empty() ? 0 : ats.rbegin()->first + 1] = id;
      }
      return chars_;
    }
    std::map<std::pair<int, int>, uint32_t> best;
    for (const auto &[id, n] : verts_) {
      const auto key = Group(id);
      if (n >= kGearVerts && (!best.count(key) || n > verts_[best[key]]))
        best[key] = id;
    }
    for (const auto &[key, id] : best)
      chars_[key.first][key.second] = id;
    return chars_;
  }

  // A model: its body, its attached parts, its pictures by lower-case name.
  bool Model(uint32_t id, Yobj &body, std::vector<Yobj> &parts, std::map<std::string, svrfmt::Image> &tex,
             std::string *why = nullptr) const {
    auto e = Entry(id);
    if (!e.count(2))
      return why && (*why = "no model in this entry", true), false;
    if (!ReadYobj(e[2], body, why))
      return false;
    parts.clear();
    for (uint16_t k : kind_ == kJbi ? std::vector<uint16_t>{6, 7} : std::vector<uint16_t>{6, 7, 26, 27}) {
      Yobj p;
      if (e.count(k) && ReadYobj(e[k], p))
        parts.push_back(std::move(p));
    }
    tex.clear();
    if (kind_ == kJbi) {  // (one 1024 x 128 strip for every texture name)
      svrfmt::Image strip;
      if (e.count(1) && Tim2(e[1], strip)) {
        for (const auto &n : body.textures)
          tex[detail::Lower(n)] = strip;
        for (const auto &p : parts)
          for (const auto &n : p.textures)
            tex[detail::Lower(n)] = strip;
      }
    } else if (e.count(9)) {
      tex = TexBank(e[9]);
    }
    return true;
  }

 private:
  static constexpr int kGearVerts = 600;
  std::pair<int, int> Group(uint32_t id) const {
    if (dpk8_) {  // ("00020101": superstar 201 (its digits as hex), attire 0, part 1)
      char raw[16];
      snprintf(raw, sizeof(raw), "%08x", id);
      return {int(std::stoul(std::string(raw + 3, 3), nullptr, 16)), raw[6] >= 'a' ? raw[6] - 'a' + 10 : raw[6] - '0'};
    }
    return {int(id >> 8), int((id >> 4) & 15)};
  }
  struct Loc {
    std::string path;
    uint64_t off = 0;
    uint32_t size = 0;
  };
  const disc::GameDisc *disc_ = nullptr;
  Kind kind_ = kYukes;
  bool dpk8_ = false, old_materials_ = false, hctp_ = false;
  std::map<uint32_t, Loc> entries_;
  std::map<uint32_t, int> verts_;
  std::map<int, std::map<int, uint32_t>> chars_;
};

// ---- the superstars' names (Kaiko's ps2_records.py / ps2_port.py)

// The records of a disc's CHAR group in `file` (its directory at 0x800, the data at 0x4000): the entry `entry`'s ("ALL",
// "DAT", "PRO": a PAC of records), or without one the entries named by a number; by record number. Empty if none.
inline std::map<int, Bytes> CharRecords(const disc::GameDisc &d, const char *file, const char *entry) {
  using namespace detail;
  std::map<int, Bytes> recs;
  Bytes head;
  if (d.SizeOf(file) < 0x4000 || !d.ReadPart(file, 0, 0x4000, head))
    return recs;
  size_t i = 0x800;
  while (i + 8 <= 0x4000 && (head[i] | head[i + 1] | head[i + 2] | head[i + 3])) {
    const std::string tag = CStr(head, i, 4);
    const uint16_t n = U16(head, i + 4);
    if (n & 0x8000) {
      i += 8 + 4 * size_t(n & 0x7FFF);
      continue;
    }
    for (size_t k = 0; k < size_t(n / 2); ++k) {
      const size_t q = i + 8 + 8 * k;
      std::string name = CStr(head, q, 4);
      while (!name.empty() && name.back() == ' ')
        name.pop_back();
      if (tag != "CHAR")
        continue;
      const uint64_t off = 0x4000 + uint64_t(U16(head, q + 4)) * 0x800;
      const uint32_t size = uint32_t(U16(head, q + 6)) * 0x100;
      Bytes b;
      if (!entry) {
        if (!name.empty() && std::all_of(name.begin(), name.end(), [](char c) { return c >= '0' && c <= '9'; }) &&
            d.ReadPart(file, off, size, b))
          recs[std::stoi(name)] = std::move(b);
      } else if (name == entry && d.ReadPart(file, off, size, b)) {
        for (auto &[id, r] : Pac(b))
          recs[id] = std::move(r);
      }
    }
    i += 8 + 8 * size_t(n / 2);
  }
  return recs;
}

// The game's CHAR records -> {record number: name}, people only (edit slots, DLC, dummies, staff left out). Where:
// JBI M.PAC, SYM PAC/M.PAC (CHAR entries "0000".. = records), HCTP / SvR 2004 PAC/M.PAC "ALL ", SvR 2006 PAC/M.PAC
// "DAT ", PS2 2007 / 2008 PAC/MISC.PAC "DAT ", PS2 2009-2011 PAC/CH/CHETC.PAC "DAT " (a PAC of BPE'd records).
inline std::map<int, std::string> Names(const disc::GameDisc &d, uint32_t title) {
  using namespace detail;
  struct Spec {
    uint32_t title;
    const char *file, *entry;
    size_t at, len;
  };
  static constexpr Spec kSpecs[] = {
      {0x50320001, "M.PAC", nullptr, 0xF2, 30},           {0x50320002, "PAC/M.PAC", nullptr, 0xF8, 30},
      {0x50320003, "PAC/M.PAC", "ALL", 0x116, 30},        {0x50320004, "PAC/M.PAC", "ALL", 0x136, 30},
      {0x50320005, "PAC/M.PAC", "DAT", 0x12, 30},         {0x50320006, "PAC/MISC.PAC", "DAT", 0x1C, 30},
      {0x50320007, "PAC/MISC.PAC", "DAT", 0x20, 36},      {0x50320008, "PAC/CH/CHETC.PAC", "DAT", 38, 32},
      {0x50320009, "PAC/CH/CHETC.PAC", "DAT", 38, 32},    {0x5032000A, "PAC/CH/CHETC.PAC", "DAT", 38, 32},
  };
  std::map<int, std::string> out;
  const Spec *s = nullptr;
  for (const auto &k : kSpecs)
    if (k.title == title)
      s = &k;
  if (!s)
    return out;
  const std::map<int, Bytes> recs = CharRecords(d, s->file, s->entry);
  for (const auto &[n, r] : recs) {
    std::string nm = CStr(r, s->at, s->len);
    while (!nm.empty() && nm.back() == ' ')
      nm.pop_back();
    while (!nm.empty() && nm.front() == ' ')
      nm.erase(nm.begin());
    const std::string l = Lower(nm);
    auto starts = [&](const char *w) { return l.rfind(w, 0) == 0; };
    auto digits_after = [&](size_t k) {
      while (k < l.size() && l[k] == ' ')
        ++k;
      return k < l.size() && std::all_of(l.begin() + std::ptrdiff_t(k), l.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    static const std::set<std::string> kJunk = {"0", "dummy", "average", "speedy", "wbm", "green", "red", "ojl", "ktm",
                                                "omp", "ms"};
    if (nm.empty() || kJunk.count(l) || (starts("edit") && digits_after(4)) || (starts("dlc") && digits_after(3)) ||
        starts("motion test") || starts("move set") || starts("moves set") || starts("move man") ||
        starts("moves man") || starts("unknown ") || (l.size() > 6 && l.find(" bra ") != std::string::npos))
      continue;
    if (std::any_of(nm.begin(), nm.end(), [](char c) { return uint8_t(c) < 0x20; }))
      continue;
    out[n] = nm;
  }
  return out;
}

// A model's character id -> its CHAR record number (-1 none): its hex digits read as decimal (HCTP 0x39 -> 39), the PS2
// 2009's the id as a number, JBI's the last two digits (model XYY: attire X of record YY).
inline int RecordNumber(uint32_t title, int cid) {
  if (title == 0x50320008)
    return cid;
  char b[16];
  snprintf(b, sizeof(b), "%x", cid);
  for (const char *p = b; *p; ++p)
    if (*p < '0' || *p > '9')
      return -1;
  const int n = atoi(b);
  return title == 0x50320001 ? n % 100 : n;
}

// The disc's superstars as the Mod Maker lists them: those with a name (staff, props, copies left out), each with its
// attires' models (JBI keeps one model per id: a superstar's models are the ids under his name), by name.
struct Superstar {
  std::string name;
  int cid = 0;                   // (its character id: the first model's for JBI)
  std::vector<uint32_t> models;  // (its attires, in order)
};
inline std::vector<Superstar> Roster(Game &g, uint32_t title, const std::map<int, std::string> &names) {
  std::vector<Superstar> out;
  std::map<std::string, size_t> by_name;
  for (const auto &[cid, ats] : g.Characters()) {
    const auto n = names.find(RecordNumber(title, cid));
    if (n == names.end())
      continue;
    if (g.kind() == Game::kJbi) {
      const auto [it, fresh] = by_name.emplace(detail::Lower(n->second), out.size());
      if (fresh)
        out.push_back({n->second, cid, {}});
      for (const auto &[at, mid] : ats)
        out[it->second].models.push_back(mid);
      continue;
    }
    Superstar s{n->second, cid, {}};
    for (const auto &[at, mid] : ats)
      s.models.push_back(mid);
    out.push_back(std::move(s));
  }
  std::stable_sort(out.begin(), out.end(), [](const Superstar &a, const Superstar &b) {
    return detail::Lower(a.name) < detail::Lower(b.name);
  });
  return out;
}

// ---- into the builder

namespace detail {

// See-through texels (alpha < 128) filled from their solid neighbours (the PS2 alpha-tests them away; the game's skin
// shader draws them: a head cap's white corner).
inline void Bleed(svrfmt::Image &img, int passes = 48) {
  const int w = img.w, h = img.h;
  std::vector<uint8_t> solid(size_t(w) * h);
  size_t n_solid = 0;
  for (size_t i = 0; i < solid.size(); ++i)
    n_solid += solid[i] = img.rgba[i * 4 + 3] >= 128;
  if (!n_solid || n_solid == solid.size())
    return;
  for (int pass = 0; pass < passes; ++pass) {
    std::vector<uint8_t> grow = solid;
    std::vector<uint8_t> next = img.rgba;
    bool any = false;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const size_t i = size_t(y) * w + x;
        if (solid[i])
          continue;
        int acc[3] = {}, cnt = 0;
        for (const auto [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
          const size_t j = size_t((y + dy + h) % h) * w + size_t((x + dx + w) % w);
          if (solid[j]) {
            for (int c = 0; c < 3; ++c)
              acc[c] += img.rgba[j * 4 + size_t(c)];
            ++cnt;
          }
        }
        if (cnt) {
          for (int c = 0; c < 3; ++c)
            next[i * 4 + size_t(c)] = uint8_t(acc[c] / cnt);
          grow[i] = 1;
          any = true;
        }
      }
    img.rgba.swap(next);
    solid.swap(grow);
    if (!any)
      break;
  }
}

// Whether a submesh is a cut-out: hair cards, eyelashes, hair lines (Kaiko's ps2_char.py cutout / see_through). Its
// material's flags (+0x24): SvR 2004 on, 0x10 = blended; before (old), 0x02 clear in a model that has it elsewhere
// (mixed). Or, SvR 2004 on, a see-through-or-solid picture with over 15 % of the triangles' middles on its clear texels.
// Not one whose picture's alpha is no opacity (a gloss level: never solid, or nearly every triangle on clear texels).
inline bool CutOut(const Sub &sub, const svrfmt::Image &img, const std::vector<std::array<double, 2>> &uv,
                   const std::vector<std::array<int, 3>> &tris, bool old, bool mixed) {
  if (img.w <= 0 || img.h <= 0 || tris.empty())
    return false;
  size_t clear = 0, solid = 0;
  const size_t n = size_t(img.w) * img.h;
  for (size_t i = 0; i < n; ++i)
    clear += img.rgba[i * 4 + 3] < 16, solid += img.rgba[i * 4 + 3] > 240;
  size_t on_clear = 0, on_half = 0;
  for (const auto &t : tris) {
    double u = 0, v = 0;
    for (int k : t)
      u += uv[size_t(k)][0] / 3, v += uv[size_t(k)][1] / 3;
    const int x = std::clamp(int((u - std::floor(u)) * img.w), 0, img.w - 1), y = std::clamp(int((v - std::floor(v)) * img.h), 0, img.h - 1);
    const uint8_t a = img.rgba[(size_t(y) * img.w + x) * 4 + 3];
    on_clear += a < 16, on_half += a < 128;
  }
  const uint32_t flags = sub.mat.size() >= 0x28 ? U32(sub.mat, 0x24) : old ? 0x02 : 0;
  if (!old)
    return (flags & 0x10) || ((clear + solid) * 10 >= n * 9 && double(on_half) > 0.15 * double(tris.size()));
  if ((flags & 0x02) || !mixed || (tris.size() >= 8 && on_clear * 10 >= tris.size() * 9))
    return false;
  uint8_t most = 0;
  for (size_t i = 0; i < n; ++i)
    most = std::max(most, img.rgba[i * 4 + 3]);
  return most >= 128 && !(solid * 100 < n && (n - clear - solid) * 10 > n * 9);
}

// The nearest point of triangle abc to p: its weights w, and how far (squared). (Ericson, Real-Time Collision Detection)
inline double Nearest(const fbx_star::detail::V3 &p, const fbx_star::detail::V3 &a, const fbx_star::detail::V3 &b,
                      const fbx_star::detail::V3 &c, double w[3]) {
  using fbx_star::detail::Dot, fbx_star::detail::V3;
  auto to = [](const V3 &x, const V3 &y) { return V3{y[0] - x[0], y[1] - x[1], y[2] - x[2]}; };
  const V3 ab = to(a, b), ac = to(a, c), ap = to(a, p), bp = to(b, p), cp = to(c, p);
  const double d1 = Dot(ab, ap), d2 = Dot(ac, ap), d3 = Dot(ab, bp), d4 = Dot(ac, bp), d5 = Dot(ab, cp), d6 = Dot(ac, cp);
  const double va = d3 * d6 - d5 * d4, vb = d5 * d2 - d1 * d6, vc = d1 * d4 - d3 * d2;
  double v = 0, u = 0;  // (of b, of c)
  if (d1 <= 0 && d2 <= 0)
    ;
  else if (d3 >= 0 && d4 <= d3)
    v = 1;
  else if (vc <= 0 && d1 >= 0 && d3 <= 0)
    v = d1 / (d1 - d3);
  else if (d6 >= 0 && d5 <= d6)
    u = 1;
  else if (vb <= 0 && d2 >= 0 && d6 <= 0)
    u = d2 / (d2 - d6);
  else if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0)
    u = (d4 - d3) / ((d4 - d3) + (d5 - d6)), v = 1 - u;
  else if (va + vb + vc > 0)
    v = vb / (va + vb + vc), u = vc / (va + vb + vc);
  w[0] = 1 - v - u, w[1] = v, w[2] = u;
  double d = 0;
  for (size_t k = 0; k < 3; ++k) {
    const double q = w[0] * a[k] + w[1] * b[k] + w[2] * c[k] - p[k];
    d += q * q;
  }
  return d;
}

// The solid triangles around a mesh's: {mesh, triangle} within `near` of a box.
struct Under {
  const fbx_star::detail::Source &src;
  explicit Under(const fbx_star::detail::Source &s) : src(s) {}
  const fbx_star::detail::V3 &P(size_t m, int v) const { return src.meshes[m].infl[size_t(v)][0].p; }
  std::vector<std::pair<size_t, size_t>> Around(const fbx_star::detail::V3 (&t)[3], double near_by) const {
    std::vector<std::pair<size_t, size_t>> out;
    for (size_t m = 0; m < src.meshes.size(); ++m) {
      if (src.meshes[m].cut)
        continue;
      for (size_t i = 0; i < src.meshes[m].tris.size(); ++i) {
        const auto &q = src.meshes[m].tris[i];
        bool in = true;
        for (size_t k = 0; k < 3 && in; ++k) {
          const double a = P(m, q[0])[k], b = P(m, q[1])[k], c = P(m, q[2])[k];
          in = std::min({a, b, c}) <= std::max({t[0][k], t[1][k], t[2][k]}) + near_by &&
               std::max({a, b, c}) >= std::min({t[0][k], t[1][k], t[2][k]}) - near_by;
        }
        if (in)
          out.push_back({m, i});
      }
    }
    return out;
  }
};

// A logo or a pattern laid on the clothes (see-through around its lines, off the head: the hair's material isn't for
// it, and drawn solid it was a plain patch - Bret Hart's heart, Triple H's name, The Rock's bull): its clear texels
// take the colour of what lies under them (within 4 cm), and it is solid from then on.
inline void BakeOver(fbx_star::detail::Source &src, size_t mi) {
  using fbx_star::detail::V3;
  auto &m = src.meshes[mi];
  svrfmt::Image &img = src.pictures[m.texture_key].color;
  const Under under(src);
  std::vector<uint8_t> done(size_t(img.w) * img.h);
  const svrfmt::Image own = img;
  constexpr double kNear = 0.4;
  for (const auto &t : m.tris) {
    const V3 p[3] = {under.P(mi, t[0]), under.P(mi, t[1]), under.P(mi, t[2])};
    const auto around = under.Around(p, kNear);
    double x[3], y[3];
    for (int k = 0; k < 3; ++k)
      x[k] = m.uv[size_t(t[size_t(k)])][0] * img.w, y[k] = m.uv[size_t(t[size_t(k)])][1] * img.h;
    const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::fabs(area) < 1e-9)
      continue;
    const int x0 = std::max(0, int(std::min({x[0], x[1], x[2]})) - 1), x1 = std::min(img.w - 1, int(std::max({x[0], x[1], x[2]})) + 1);
    const int y0 = std::max(0, int(std::min({y[0], y[1], y[2]})) - 1), y1 = std::min(img.h - 1, int(std::max({y[0], y[1], y[2]})) + 1);
    for (int py = y0; py <= y1; ++py)
      for (int px = x0; px <= x1; ++px) {
        const double cx = px + 0.5, cy = py + 0.5;
        const double a = ((x[1] - cx) * (y[2] - cy) - (x[2] - cx) * (y[1] - cy)) / area;
        const double b = ((x[2] - cx) * (y[0] - cy) - (x[0] - cx) * (y[2] - cy)) / area, c = 1 - a - b;
        const size_t at = size_t(py) * img.w + size_t(px);
        if (a < -1e-6 || b < -1e-6 || c < -1e-6 || done[at])
          continue;
        const double alpha = own.rgba[at * 4 + 3] / 255.0;
        if (alpha > 0.98) {
          done[at] = 1;
          continue;
        }
        V3 q;
        for (size_t k = 0; k < 3; ++k)
          q[k] = a * p[0][k] + b * p[1][k] + c * p[2][k];
        double best = kNear * kNear, uv[2] = {};
        size_t from = src.meshes.size();
        for (const auto &[om, oi] : around) {
          const auto &ot = src.meshes[om].tris[oi];
          double w[3];
          const double d = Nearest(q, under.P(om, ot[0]), under.P(om, ot[1]), under.P(om, ot[2]), w);
          if (d >= best)
            continue;
          best = d, from = om;
          for (size_t k = 0; k < 2; ++k)
            uv[k] = w[0] * src.meshes[om].uv[size_t(ot[0])][k] + w[1] * src.meshes[om].uv[size_t(ot[1])][k] +
                    w[2] * src.meshes[om].uv[size_t(ot[2])][k];
        }
        if (from == src.meshes.size())
          continue;
        const auto pic = src.pictures.find(src.meshes[from].texture_key);
        if (pic == src.pictures.end() || pic->second.color.w <= 0)
          continue;
        const svrfmt::Image &u = pic->second.color;
        const int ux = std::clamp(int(uv[0] * u.w), 0, u.w - 1), uy = std::clamp(int(uv[1] * u.h), 0, u.h - 1);
        for (size_t k = 0; k < 3; ++k)
          img.rgba[at * 4 + k] = uint8_t(alpha * own.rgba[at * 4 + k] + (1 - alpha) * u.rgba[(size_t(uy) * u.w + size_t(ux)) * 4 + k] + 0.5);
        done[at] = 1;
      }
  }
  for (size_t i = 0; i < done.size(); ++i)  // (the rest: its neighbours' colour, or its own where it is solid)
    img.rgba[i * 4 + 3] = done[i] || own.rgba[i * 4 + 3] >= 128 ? 255 : 0;
  Bleed(img);
  m.cut = false, m.kind = "skin";
  src.pictures[m.texture_key].cut = false;
}

}  // namespace detail

// A PS2 model (its body and attached parts) as the builder's Source: the bones as they are (Yuke's names, as SvR
// 2011's: the ones 2011 lacks fold into their parent), the T-pose in the source's axes (y up), one mesh per submesh,
// its picture by texture name (see-through texels bled, wrapped UVs given a picture of their own). warnings: what was
// left out. old_materials: a game before SvR 2004 (CutOut).
inline bool ToSource(const Yobj &body, const std::vector<Yobj> &parts, const std::map<std::string, svrfmt::Image> &tex,
                     fbx_star::detail::Source &src, std::vector<std::string> &warnings, std::string *why = nullptr,
                     bool old_materials = false) {
  using fbx_star::detail::V3;
  src = {};
  if (body.nodes.empty() || body.meshes.empty())
    return why && (*why = "the model has no skeleton or meshes", true), false;
  // y down, -z front -> y up, +z front (the FBX's): x stays.
  auto flip = [](const std::array<double, 3> &p) { return V3{p[0], -p[1], -p[2]}; };
  // (the PS2's normals and faces point in, as SvR 2011's and WWE '12's: turned out, as an FBX's - the builder turns
  // them back. Left as they were, every PS2 superstar came out inside out: his back seen through his chest, his shirt
  // gone in the middle; a player's Carlito of SvR 2006, 2026-12-28)
  auto flip_n = [](const std::array<double, 3> &p) { return V3{-p[0], p[1], p[2]}; };
  bool mixed = false;
  for (const auto &m : body.meshes)
    for (const auto &sub : m.subs)
      mixed |= sub.mat.size() >= 0x28 && (detail::U32(sub.mat, 0x24) & 0x02);
  const std::vector<std::string> &known = mm::TargetBones();
  const std::set<std::string> k2011(known.begin(), known.end());
  const size_t nb = body.nodes.size();
  src.names.resize(nb), src.targets.resize(nb), src.parent.resize(nb), src.bind.resize(nb), src.skinned.resize(nb);
  bool has_root = false;
  for (size_t i = 0; i < nb; ++i) {
    const Node &nd = body.nodes[i];
    src.names[i] = nd.name;
    src.targets[i] = k2011.count(nd.name) ? nd.name : "";
    has_root |= src.targets[i] == "root";
    src.parent[i] = nd.parent;
    fbx_star::detail::M m;  // (column vectors: r = world[:3,:3] transposed, flipped)
    const double S[3] = {1, -1, -1};
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c)
        m.r[r][c] = S[r] * nd.world[c][r] * S[c];
      m.t[r] = S[r] * nd.world[3][r];
    }
    src.bind[i] = m;
  }
  // (the neck not turned onto the base's neck line: the PS2 head joint isn't where theirs is - HCTP / SYM: low and
  // back - and the head tipped back, looking up; Kaiko's ps2_char SEGMENT. The head keeps the chest's turn.)
  src.no_aim = {"kubi"};
  src.face_with_head = true;
  if (!has_root)  // (the topmost bone: the hips)
    for (size_t i = 0; i < nb; ++i)
      if (body.nodes[i].parent < 0 && (body.nodes[i].name == "root" || i == 0)) {
        src.targets[i] = "root";
        break;
      }
  std::map<std::string, int> bidx;
  for (size_t i = 0; i < nb; ++i)
    bidx.emplace(body.nodes[i].name, int(i));
  // Just Bring It's weight helpers ("l_ninoude_w00": at l_ninoude's joint, a child of l_ninoude's parent): folded into
  // their parent they left most of the arms on the collarbone, bent at the elbows. To the bone they name when their
  // vertices are past its joint, else half and half with the parent (Kaiko's ps2_char.py weight_helpers).
  std::vector<std::vector<std::pair<int, double>>> helper(nb);
  {
    std::vector<std::array<double, 4>> acc(nb);
    for (const auto &m : body.meshes)
      for (size_t v = 0; v < m.pos.size(); ++v)
        for (const auto &[n, w] : m.infl[v])
          if (n >= 0 && size_t(n) < nb) {
            acc[size_t(n)][3] += w;
            for (size_t k = 0; k < 3; ++k)
              acc[size_t(n)][k] += w * m.pos[v][k];
          }
    for (size_t i = 0; i < nb; ++i) {
      const std::string &n = body.nodes[i].name;
      const size_t cut = n.rfind("_w");
      if (cut == std::string::npos || cut + 2 >= n.size() || n.find_first_not_of("0123456789", cut + 2) != std::string::npos ||
          k2011.count(n) || !k2011.count(n.substr(0, cut)) || body.nodes[i].parent < 0)
        continue;
      const auto it = bidx.find(n.substr(0, cut));
      if (it == bidx.end())
        continue;
      const Node &to = body.nodes[size_t(it->second)];
      bool half = false;
      if (to.parent >= 0 && acc[i][3] > 0) {
        double len = 0, along = 0;
        for (size_t k = 0; k < 3; ++k) {
          const double seg = to.world[3][k] - body.nodes[size_t(to.parent)].world[3][k];
          len += seg * seg, along += (acc[i][k] / acc[i][3] - to.world[3][k]) * seg;
        }
        half = len > 1e-12 && along <= 0.05 * std::sqrt(len);
      }
      helper[i] = half ? std::vector<std::pair<int, double>>{{it->second, 0.5}, {body.nodes[i].parent, 0.5}}
                       : std::vector<std::pair<int, double>>{{it->second, 1.0}};
    }
  }
  int blood = 0;
  static constexpr const char *kCut = "#cut";  // (a picture's see-through copy: solid meshes may use it too)
  std::map<std::string, std::vector<size_t>> by_texture;  // (meshes per picture: their UV range)
  std::map<std::string, size_t> merged;  // (picture and kind -> its mesh)
  for (size_t si = 0; si <= parts.size(); ++si) {
    const Yobj &y = si ? parts[si - 1] : body;
    std::vector<int> nmap(y.nodes.size());  // (a part's node -> the body's, by name or its nearest named parent)
    for (size_t i = 0; i < y.nodes.size(); ++i) {
      int k = int(i);
      while (k >= 0 && !bidx.count(y.nodes[size_t(k)].name))
        k = y.nodes[size_t(k)].parent;
      nmap[i] = si == 0 ? int(i) : k >= 0 ? bidx[y.nodes[size_t(k)].name] : 0;
    }
    for (size_t mi = 0; mi < y.meshes.size(); ++mi) {
      const Mesh &m = y.meshes[mi];
      for (size_t ui = 0; ui < m.subs.size(); ++ui) {
        const Sub &sub = m.subs[ui];
        const std::string tname = sub.tex < y.textures.size() ? detail::Lower(y.textures[sub.tex]) : "";
        if (tname.rfind("blood", 0) == 0 || tname.rfind("bandage", 0) == 0) {
          ++blood;  // (the injury overlays: shown only when hurt)
          continue;
        }
        fbx_star::detail::SrcMesh sm;
        sm.kind = tname.find("eye") != std::string::npos ? "eye?" : "skin";
        sm.texture_key = tex.count(tname) ? tname : "";
        std::map<std::tuple<uint32_t, float, float>, int> key;
        double agree = 0;
        for (const auto &strip : sub.strips) {
          std::vector<int> ids;
          // (the picture repeats: each strip brought near its first copy. Carlito's hair runs over more copies than the
          // four kept below: smeared)
          float s0 = 1e30f, t0 = 1e30f;
          for (const auto &sv : strip)
            s0 = std::min(s0, sv.s), t0 = std::min(t0, sv.t);
          s0 = std::floor(s0 + 0.05f), t0 = std::floor(t0 + 0.05f);
          for (const auto &sv0 : strip) {
            StripVertex sv = sv0;
            sv.s -= s0, sv.t -= t0;
            if (sv.v >= m.pos.size())
              continue;
            const auto k = std::make_tuple(sv.v, sv.s, sv.t);
            auto it = key.find(k);
            if (it == key.end()) {
              it = key.emplace(k, int(sm.uv.size())).first;
              std::vector<fbx_star::detail::SrcInfl> inf;
              double tot = 0;
              for (const auto &[node, w] : m.infl[sv.v])
                tot += w;
              for (const auto &[node, w] : m.infl[sv.v]) {
                const int b = std::clamp(node >= 0 && size_t(node) < nmap.size() ? nmap[size_t(node)] : 0, 0, int(nb) - 1);
                const auto &to = helper[size_t(b)];
                for (const auto &[b2, f] : to.empty() ? std::vector<std::pair<int, double>>{{b, 1.0}} : to) {
                  src.skinned[size_t(b2)] = true;
                  inf.push_back({b2, (tot > 0 ? w / tot : 1.0) * f, flip(m.pos[sv.v]), flip_n(m.nrm[sv.v])});
                }
              }
              if (inf.empty())
                inf.push_back({-1, 1.0, flip(m.pos[sv.v]), flip_n(m.nrm[sv.v])});
              sm.infl.push_back(std::move(inf));
              sm.uv.push_back({sv.s, sv.t});
            }
            ids.push_back(it->second);
          }
          for (size_t j = 2; j < ids.size(); ++j) {
            const int a = j % 2 ? ids[j - 1] : ids[j - 2], b = j % 2 ? ids[j - 2] : ids[j - 1], c = ids[j];
            if (a == b || b == c || a == c)
              continue;
            sm.tris.push_back({a, b, c});
            // (its winding against the vertex normals)
            const V3 &pa = sm.infl[size_t(a)][0].p, &pb = sm.infl[size_t(b)][0].p, &pc = sm.infl[size_t(c)][0].p;
            const V3 fn = fbx_star::detail::Cross(fbx_star::detail::Sub(pb, pa), fbx_star::detail::Sub(pc, pa));
            V3 vn{0, 0, 0};
            for (int q : {a, b, c})
              for (int r = 0; r < 3; ++r)
                vn[size_t(r)] += sm.infl[size_t(q)][0].n[size_t(r)];
            agree += fbx_star::detail::Dot(fn, vn) >= 0 ? 1 : -1;
          }
        }
        if (sm.tris.empty())
          continue;
        if (agree < 0)  // (counter-clockwise outside, as an FBX's)
          for (auto &t : sm.tris)
            std::swap(t[1], t[2]);
        if (!sm.texture_key.empty() && detail::CutOut(sub, tex.at(tname), sm.uv, sm.tris, old_materials, mixed))
          sm.cut = true, sm.kind = "hair", sm.texture_key += kCut;
        // (one mesh per picture: fewer meshes for the game to draw)
        const auto [mt, fresh] = merged.emplace(sm.texture_key + "|" + sm.kind, src.meshes.size());
        if (fresh) {
          sm.name = (y.name.empty() ? "part" : y.name) + " (" + (tname.empty() ? "no picture" : tname) + ")";
          by_texture[sm.texture_key].push_back(src.meshes.size());
          src.meshes.push_back(std::move(sm));
          continue;
        }
        auto &dst = src.meshes[mt->second];
        const int base = int(dst.uv.size());
        dst.infl.insert(dst.infl.end(), sm.infl.begin(), sm.infl.end());
        dst.uv.insert(dst.uv.end(), sm.uv.begin(), sm.uv.end());
        for (const auto &tr : sm.tris)
          dst.tris.push_back({tr[0] + base, tr[1] + base, tr[2] + base});
      }
    }
  }
  if (src.meshes.empty())
    return why && (*why = "the model has no meshes", true), false;
  if (blood)
    warnings.push_back(std::to_string(blood) + " blood / bandage overlay mesh(es) left out (shown only when hurt)");
  // Pictures: see-through texels bled; a picture whose UVs run past 0..1 (a seam at 1.03, a strap tiled twice) gets a
  // copy covering the range used (at most 4 x), its meshes' UVs mapped into it.
  for (const auto &[name, ms] : by_texture) {
    if (name.empty())
      continue;
    const bool cut = name.ends_with(kCut);
    svrfmt::Image img = tex.at(cut ? name.substr(0, name.size() - strlen(kCut)) : name);
    detail::Bleed(img);
    double lo[2] = {0, 0}, hi[2] = {1, 1};
    for (size_t mi : ms)
      for (const auto &uv : src.meshes[mi].uv)
        for (int k = 0; k < 2; ++k)
          lo[k] = std::min(lo[k], std::floor(uv[size_t(k)] * 64) / 64), hi[k] = std::max(hi[k], std::ceil(uv[size_t(k)] * 64) / 64);
    for (int k = 0; k < 2; ++k)
      hi[k] = std::min(hi[k], lo[k] + 4.0);
    if (lo[0] < 0 || lo[1] < 0 || hi[0] > 1 || hi[1] > 1) {
      const int x0 = int(std::lround(lo[0] * img.w)), x1 = int(std::lround(hi[0] * img.w));
      const int y0 = int(std::lround(lo[1] * img.h)), y1 = int(std::lround(hi[1] * img.h));
      svrfmt::Image wr;
      wr.w = std::max(1, x1 - x0), wr.h = std::max(1, y1 - y0);
      wr.rgba.resize(size_t(wr.w) * wr.h * 4);
      for (int y = 0; y < wr.h; ++y)
        for (int x = 0; x < wr.w; ++x) {
          const int sx = ((x0 + x) % img.w + img.w) % img.w, sy = ((y0 + y) % img.h + img.h) % img.h;
          std::memcpy(&wr.rgba[(size_t(y) * wr.w + x) * 4], &img.rgba[(size_t(sy) * img.w + sx) * 4], 4);
        }
      for (size_t mi : ms)
        for (auto &uv : src.meshes[mi].uv)
          for (int k = 0; k < 2; ++k)
            uv[size_t(k)] = std::clamp((uv[size_t(k)] - lo[k]) / (hi[k] - lo[k]), 0.0, 1.0);
      img = std::move(wr);
    }
    if (cut && img.w <= 256 && img.h <= 256)  // (larger: smooth edges once cut out)
      img = svrfmt::Resize(img, img.w * 4, img.h * 4);
    src.pictures[name].color = std::move(img);
    src.pictures[name].cut = cut;
  }
  // The see-through pieces off the head: baked over what they lie on; hanging free of it (a fringe on the trunk), left
  // to the hair's material, which only knows the trunk and the head.
  for (size_t mi = 0; mi < src.meshes.size(); ++mi) {
    const auto &m = src.meshes[mi];
    if (!m.cut)
      continue;
    double head = 0, limb = 0;
    size_t on = 0;
    const detail::Under under(src);
    for (size_t v = 0; v < m.infl.size(); ++v)
      for (const auto &in : m.infl[v]) {
        bool h = false, l = false;
        for (int p = in.bone, n = 0; p >= 0 && n <= int(nb); p = src.parent[size_t(p)], ++n) {
          const std::string &t = src.names[size_t(p)];
          h |= t == "atama", l |= t.ends_with("_momo") || t.ends_with("_sakotsu");
        }
        head += h ? in.w : 0, limb += l ? in.w : 0;
      }
    if (head * 2 > double(m.infl.size()))
      continue;
    for (size_t v = 0; v < m.infl.size(); ++v) {
      const fbx_star::detail::V3 &p = m.infl[v][0].p, box[3] = {p, p, p};
      for (const auto &[om, oi] : under.Around(box, 0.3)) {
        const auto &t = src.meshes[om].tris[oi];
        double w[3];
        if (detail::Nearest(p, under.P(om, t[0]), under.P(om, t[1]), under.P(om, t[2]), w) < 0.09) {
          ++on;
          break;
        }
      }
    }
    if (on * 2 > m.infl.size() || limb > 0.02 * double(m.infl.size()))
      detail::BakeOver(src, mi);
  }
  return true;
}

}  // namespace ps2_star
