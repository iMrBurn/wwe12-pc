// A superstar's portrait drawn from its model, for a game that has none to give (the PS2 discs: SvR 2006 on have no
// select pictures; the others' are 128 lines high), after Kaiko's idea in his SvR 2011 port (tools/ps2_char.py
// bust_render, MIT); and a photo's plain background taken off.
#pragma once

#include "port_svr.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"
#include "svrfmt/pac.h"
#include "svrfmt/texture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace model_portrait {

namespace detail {

struct Vert {
  double p[3], n[3], uv[2];
};
struct Tri {
  Vert v[3];
  bool cut = false;  // (hair: cut out by the normal map's alpha, as the game does)
};

inline const svrfmt::ArcNode *Child(const svrfmt::ArcNode &a, uint32_t id) {
  for (const auto &k : a.kids)
    if (k.id == id)
      return &k;
  return nullptr;
}

// The model's triangles, its arms brought down from the T-pose.
inline void Collect(const svrfmt::Model &m, bool cut, std::vector<Tri> &out) {
  const auto world = port_svr::World(m);
  struct Turn {
    bool on = false;
    double c = 1, s = 0, o[3] = {};
  };
  std::vector<Turn> turns(m.nodes.size());
  for (size_t i = 0; i < m.nodes.size(); ++i) {
    int p = int(i);
    for (size_t n = 0; p >= 0 && n <= m.nodes.size(); ++n, p = m.nodes[size_t(p)].parent)
      if (m.nodes[size_t(p)].name == "Bip L UpperArm" || m.nodes[size_t(p)].name == "Bip R UpperArm")
        break;
    if (p < 0 || size_t(p) >= m.nodes.size())
      continue;
    const double a = m.nodes[size_t(p)].name == "Bip L UpperArm" ? 1.2 : -1.2;
    const auto &w = world[size_t(p)];
    turns[i] = {true, std::cos(a), std::sin(a), {w.m[3], w.m[7], w.m[11]}};
  }
  for (const auto &mesh : m.meshes) {
    std::vector<Vert> vs(mesh.verts.size());
    for (size_t k = 0; k < vs.size(); ++k) {
      const auto &src = mesh.verts[k];
      Vert &d = vs[k];
      double p[3] = {}, n[3] = {}, tot = 0;
      for (const auto &infl : mesh.weights) {
        if (k >= infl.size() || infl[k].weight <= 0 || infl[k].bones[0] >= mesh.palette.size())
          continue;
        const int node = mesh.palette[infl[k].bones[0]] - 1;
        const Turn t = node >= 0 && size_t(node) < turns.size() ? turns[size_t(node)] : Turn{};
        const double x = src.pos[0] - t.o[0], y = src.pos[1] - t.o[1], w = infl[k].weight;
        p[0] += w * (t.c * x - t.s * y + t.o[0]), p[1] += w * (t.s * x + t.c * y + t.o[1]), p[2] += w * src.pos[2];
        n[0] += w * (t.c * src.normal[0] - t.s * src.normal[1]), n[1] += w * (t.s * src.normal[0] + t.c * src.normal[1]);
        n[2] += w * src.normal[2];
        tot += w;
      }
      for (int r = 0; r < 3; ++r)
        d.p[r] = tot > 0 ? p[r] / tot : src.pos[r], d.n[r] = tot > 0 ? n[r] : src.normal[r];
      d.uv[0] = k < mesh.uvs.size() ? mesh.uvs[k][0] : 0, d.uv[1] = k < mesh.uvs.size() ? mesh.uvs[k][1] : 0;
    }
    for (const auto &s : mesh.strips)
      for (const auto &f : port_svr::detail::Triangles(s))
        if (f[0] < vs.size() && f[1] < vs.size() && f[2] < vs.size())
          out.push_back({{vs[f[0]], vs[f[1]], vs[f[2]]}, cut});
  }
}

}  // namespace detail

// The attire (an EMD node, expanded) drawn from the front, head to hips, framed as WWE '12's own portraits (the head's
// top at the top edge, 0.8 as wide as life: the game widens them): 512 x 512, transparent around. False if it can't be.
inline bool Draw(const svrfmt::ArcNode &attire, svrfmt::Image &out) {
  using namespace detail;
  constexpr int kSize = 1024;       // (drawn twice as large, then averaged: smooth edges)
  constexpr double kShown = 95.0;   // (cm from the head's top to the bottom edge)
  const auto *body = Child(attire, 0), *hair = Child(attire, 10000), *col = Child(attire, 12), *nrm = Child(attire, 10);
  svrfmt::Model m;
  std::vector<svrfmt::BundleTexture> b;
  svrfmt::Image color, normal;
  if (!body || !col || !svrfmt::JboyRead(svrfmt::ArchiveData(*body), m, nullptr) ||
      !svrfmt::BundleRead(svrfmt::ArchiveData(*col), b) || b.empty() || !svrfmt::DdsDecode(b[0].data, color) ||
      color.w <= 0 || color.h <= 0)
    return false;
  std::vector<Tri> tris;
  Collect(m, false, tris);
  if (hair && nrm && svrfmt::BundleRead(svrfmt::ArchiveData(*nrm), b))
    for (const auto &t : b)
      if (t.name == "normal" && svrfmt::DdsDecode(t.data, normal) && normal.w > 0 && normal.h > 0) {
        svrfmt::Model h;
        if (svrfmt::JboyRead(svrfmt::ArchiveData(*hair), h, nullptr))
          Collect(h, true, tris);
        break;
      }
  if (tris.empty())
    return false;
  double top = 1e30;
  for (const auto &t : tris)
    for (const auto &v : t.v)
      top = std::min(top, v.p[1]);
  const double ky = kSize / kShown, kx = ky * 0.8, y_off = 12.0 * kSize / 512 - top * ky;
  std::vector<double> z(size_t(kSize) * kSize, 1e30);
  std::vector<uint8_t> px(size_t(kSize) * kSize * 4, 0);
  auto texel = [](const svrfmt::Image &im, double u, double v, int ch) {  // (bilinear)
    const double fx = u * im.w - 0.5, fy = v * im.h - 0.5;
    const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    const double tx = fx - x0, ty = fy - y0;
    auto at = [&](int x, int y) {
      return double(im.rgba[(size_t(std::clamp(y, 0, im.h - 1)) * im.w + size_t(std::clamp(x, 0, im.w - 1))) * 4 + size_t(ch)]);
    };
    return (at(x0, y0) * (1 - tx) + at(x0 + 1, y0) * tx) * (1 - ty) + (at(x0, y0 + 1) * (1 - tx) + at(x0 + 1, y0 + 1) * tx) * ty;
  };
  for (const auto &t : tris) {
    double x[3], y[3];
    for (int i = 0; i < 3; ++i)
      x[i] = kSize / 2.0 + t.v[i].p[0] * kx, y[i] = t.v[i].p[1] * ky + y_off;
    const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::fabs(area) < 1e-9 || (area < 0 && !t.cut))  // (seen from behind; hair cards show both sides)
      continue;
    const int x0 = std::max(0, int(std::min({x[0], x[1], x[2]}))), x1 = std::min(kSize - 1, int(std::max({x[0], x[1], x[2]})) + 1);
    const int y0 = std::max(0, int(std::min({y[0], y[1], y[2]}))), y1 = std::min(kSize - 1, int(std::max({y[0], y[1], y[2]})) + 1);
    for (int py = y0; py <= y1; ++py)
      for (int qx = x0; qx <= x1; ++qx) {
        const double cx = qx + 0.5, cy = py + 0.5;
        const double a = ((x[1] - cx) * (y[2] - cy) - (x[2] - cx) * (y[1] - cy)) / area;
        const double c = ((x[2] - cx) * (y[0] - cy) - (x[0] - cx) * (y[2] - cy)) / area, g = 1 - a - c;
        if (a < 0 || c < 0 || g < 0)
          continue;
        const double w[3] = {a, c, g};
        double depth = 0, u = 0, v = 0, n[3] = {};
        for (int i = 0; i < 3; ++i) {
          depth += w[i] * t.v[i].p[2], u += w[i] * t.v[i].uv[0], v += w[i] * t.v[i].uv[1];
          for (int r = 0; r < 3; ++r)
            n[r] -= w[i] * t.v[i].n[r];  // (the game's normals point in)
        }
        const size_t at = size_t(py) * kSize + size_t(qx);
        if (depth >= z[at] || (t.cut && texel(normal, u, v, 3) < 128))
          continue;
        z[at] = depth;
        const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-9;
        const double lit = (-0.35 * n[0] - 0.45 * n[1] - 0.82 * n[2]) / len;  // (from the front, up, one side)
        const double shade = 0.5 + 0.65 * std::max(0.0, t.cut ? std::fabs(lit) : lit);
        for (int ch = 0; ch < 3; ++ch)
          px[at * 4 + size_t(ch)] = uint8_t(std::min(255.0, texel(color, u, v, ch) * shade));
        px[at * 4 + 3] = 255;
      }
  }
  out.w = out.h = kSize / 2;
  out.rgba.assign(size_t(out.w) * out.h * 4, 0);
  for (int y = 0; y < out.h; ++y)
    for (int x = 0; x < out.w; ++x) {
      int sum[3] = {}, n = 0;
      for (int k = 0; k < 4; ++k) {
        const uint8_t *q = &px[(size_t(y * 2 + k / 2) * kSize + size_t(x * 2 + k % 2)) * 4];
        if (q[3])
          ++n, sum[0] += q[0], sum[1] += q[1], sum[2] += q[2];
      }
      uint8_t *d = &out.rgba[(size_t(y) * out.w + x) * 4];
      for (int ch = 0; ch < 3 && n; ++ch)
        d[ch] = uint8_t(sum[ch] / n);
      d[3] = uint8_t(n * 255 / 4);
    }
  return true;
}

// A photo on a plain background (a press photo on white: it showed as a white rectangle on the VS screen, 2026-12-28):
// the background joined to the edges made transparent and the picture cut to what is left. False (img untouched) when
// it is see-through already or its edges aren't one colour.
inline bool TakeOffBackground(svrfmt::Image &img) {
  const int w = img.w, h = img.h;
  if (w < 8 || h < 8 || img.rgba.size() < size_t(w) * h * 4)
    return false;
  size_t clear = 0;
  for (size_t i = 3; i < img.rgba.size(); i += 4)
    clear += img.rgba[i] < 250;
  if (clear * 100 > size_t(w) * h)
    return false;
  auto at = [&](int x, int y) { return &img.rgba[(size_t(y) * w + x) * 4]; };
  // (the colour: the top edge's median; the superstar may stand on the bottom one)
  int back[3];
  for (int c = 0; c < 3; ++c) {
    std::vector<uint8_t> v;
    for (int x = 0; x < w; ++x)
      v.push_back(at(x, 0)[c]);
    std::nth_element(v.begin(), v.begin() + w / 2, v.end());
    back[c] = v[size_t(w / 2)];
  }
  auto away = [&](int x, int y) {
    const uint8_t *p = at(x, y);
    return std::max({std::abs(p[0] - back[0]), std::abs(p[1] - back[1]), std::abs(p[2] - back[2])});
  };
  constexpr int kNear = 20, kEdge = 72;
  size_t same = 0, all = 0;
  for (int x = 0; x < w; ++x)
    same += away(x, 0) <= kNear, ++all;
  for (int y = 1; y < h; ++y)
    same += (away(0, y) <= kNear) + (away(w - 1, y) <= kNear), all += 2;
  if (same * 10 < all * 7)
    return false;
  std::vector<uint8_t> off(size_t(w) * h);
  std::vector<int> todo;
  auto push = [&](int x, int y) {
    if (x < 0 || y < 0 || x >= w || y >= h || off[size_t(y) * w + x] || away(x, y) > kNear)
      return;
    off[size_t(y) * w + x] = 1;
    todo.push_back(y * w + x);
  };
  for (int x = 0; x < w; ++x)
    push(x, 0), push(x, h - 1);
  for (int y = 0; y < h; ++y)
    push(0, y), push(w - 1, y);
  while (!todo.empty()) {
    const int i = todo.back(), x = i % w, y = i / w;
    todo.pop_back();
    push(x + 1, y), push(x - 1, y), push(x, y + 1), push(x, y - 1);
  }
  size_t gone = 0;
  for (uint8_t o : off)
    gone += o;
  if (gone * 20 < off.size() || gone * 50 > off.size() * 49)  // (nearly nothing, or nearly all of it)
    return false;
  // The edge (2 pixels): as see-through as it is mixed with the background, that colour taken out of it.
  const svrfmt::Image src = img;
  int l = w, r = -1, t = h, b = -1;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      uint8_t *p = at(x, y);
      if (off[size_t(y) * w + x]) {
        std::memset(p, 0, 4);
        continue;
      }
      bool edge = false;
      for (int dy = -2; dy <= 2 && !edge; ++dy)
        for (int dx = -2; dx <= 2 && !edge; ++dx)
          edge = x + dx >= 0 && y + dy >= 0 && x + dx < w && y + dy < h && off[size_t(y + dy) * w + (x + dx)];
      if (edge) {
        const uint8_t *q = &src.rgba[(size_t(y) * w + x) * 4];
        const int d = std::max({std::abs(q[0] - back[0]), std::abs(q[1] - back[1]), std::abs(q[2] - back[2])});
        const double a = std::clamp(double(d) / kEdge, 0.05, 1.0);
        for (int c = 0; c < 3; ++c)
          p[c] = uint8_t(std::clamp((q[c] - (1 - a) * back[c]) / a, 0.0, 255.0));
        p[3] = uint8_t(a * 255);
      }
      if (p[3] >= 64)
        l = std::min(l, x), r = std::max(r, x), t = std::min(t, y), b = std::max(b, y);
    }
  if (r < l || b < t) {
    img = src;
    return false;
  }
  // (transparent texels take their neighbours' colour: no dark line once resized)
  for (int pass = 0; pass < 3; ++pass) {
    const svrfmt::Image was = img;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        uint8_t *p = at(x, y);
        if (p[3] || p[0] || p[1] || p[2])
          continue;
        int sum[3] = {}, n = 0;
        for (const auto &[dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
          if (x + dx < 0 || y + dy < 0 || x + dx >= w || y + dy >= h)
            continue;
          const uint8_t *q = &was.rgba[(size_t(y + dy) * w + (x + dx)) * 4];
          if (q[3] || q[0] || q[1] || q[2])
            ++n, sum[0] += q[0], sum[1] += q[1], sum[2] += q[2];
        }
        for (int c = 0; c < 3 && n; ++c)
          p[c] = uint8_t(sum[c] / n);
      }
  }
  svrfmt::Image cut;
  cut.w = r - l + 1, cut.h = b - t + 1;
  cut.rgba.resize(size_t(cut.w) * cut.h * 4);
  for (int y = 0; y < cut.h; ++y)
    std::memcpy(&cut.rgba[size_t(y) * cut.w * 4], at(l, t + y), size_t(cut.w) * 4);
  img = std::move(cut);
  return true;
}

}  // namespace model_portrait
