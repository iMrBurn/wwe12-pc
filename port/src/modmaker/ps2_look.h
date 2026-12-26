// WWE '12 Mod Maker: what an arena ported from a PS2 disc wears besides its banner (ps2_banner.h): its ring's aprons
// and mat, its VS screen's pictures, its entrance plates. Before, all of them were its base arena's (a New Year's
// Revolution with Fatal 4-Way's apron, plates and VS screen, seen by the user 2026-12-23). Everything is made from the
// player's own discs when the arena is made; nothing of the games is in here.
#pragma once

#include "port_svr_arena.h"
#include "ps2_banner.h"

namespace ps2_look {

using svrfmt::Bytes;
using svrfmt::Image;

namespace detail {

inline Image Filled(int w, int h, uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 0) {
  Image o{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
  for (size_t i = 0; i < o.rgba.size(); i += 4)
    o.rgba[i] = r, o.rgba[i + 1] = g, o.rgba[i + 2] = b, o.rgba[i + 3] = a;
  return o;
}

// Made bigger without squares (svrfmt::Resize repeats its pixels): between its four nearest pixels.
inline Image Smooth(const Image &m, int w, int h) {
  Image o{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
  for (int y = 0; y < h; ++y) {
    const float v = std::clamp((y + 0.5f) * m.h / h - 0.5f, 0.0f, float(m.h - 1));
    const int y0 = int(v), y1 = std::min(m.h - 1, y0 + 1);
    for (int x = 0; x < w; ++x) {
      const float u = std::clamp((x + 0.5f) * m.w / w - 0.5f, 0.0f, float(m.w - 1));
      const int x0 = int(u), x1 = std::min(m.w - 1, x0 + 1);
      const float fx = u - x0, fy = v - y0;
      const auto at = [&](int X, int Y) { return &m.rgba[(size_t(Y) * m.w + X) * 4]; };
      for (int c = 0; c < 4; ++c)
        o.rgba[(size_t(y) * w + x) * 4 + c] =
            uint8_t((at(x0, y0)[c] * (1 - fx) + at(x1, y0)[c] * fx) * (1 - fy) +
                    (at(x0, y1)[c] * (1 - fx) + at(x1, y1)[c] * fx) * fy + 0.5f);
    }
  }
  return o;
}

// `l` laid over `o`, whole and centred in the box (x, y, w, h).
inline void Lay(Image &o, const Image &l, int x, int y, int w, int h, float light = 1) {
  if (l.w <= 0 || l.h <= 0)
    return;
  const float k = std::min(float(w) / l.w, float(h) / l.h);
  const int lw = std::max(1, int(l.w * k)), lh = std::max(1, int(l.h * k));
  Image p = l;  // (colours times alpha while resized: no edge from the see-through pixels)
  for (size_t i = 0; i < p.rgba.size(); i += 4)
    for (int c = 0; c < 3; ++c)
      p.rgba[i + c] = uint8_t(p.rgba[i + c] * p.rgba[i + 3] / 255);
  p = lw > p.w ? Smooth(p, lw, lh) : svrfmt::Resize(p, lw, lh);
  const int ox = x + (w - lw) / 2, oy = y + (h - lh) / 2;
  for (int j = 0; j < lh; ++j)
    for (int i = 0; i < lw; ++i) {
      if (ox + i < 0 || oy + j < 0 || ox + i >= o.w || oy + j >= o.h)
        continue;
      const uint8_t *s = &p.rgba[(size_t(j) * lw + i) * 4];
      uint8_t *d = &o.rgba[(size_t(oy + j) * o.w + ox + i) * 4];
      const int a = s[3], under = d[3] * (255 - a) / 255, all = a + under;
      if (!all)
        continue;
      for (int c = 0; c < 3; ++c)
        d[c] = uint8_t(std::min(255.0f, (s[c] * 255 * light + d[c] * under) / all));
      d[3] = uint8_t(all);
    }
}

// The show's own sign, see-through round it: its logo, or its poster, cut to its bright part, with soft edges.
inline Image Sign(const ps2_banner::Pieces &p, const Image &banner) {
  if (p.logo.w > 0)
    return ps2_banner::detail::Trimmed(p.logo);
  int x0 = banner.w, y0 = banner.h, x1 = -1, y1 = -1;
  for (int y = 0; y < banner.h; ++y)
    for (int x = 0; x < banner.w; ++x) {
      const uint8_t *q = &banner.rgba[(size_t(y) * banner.w + x) * 4];
      if (std::max({q[0], q[1], q[2]}) > 140)
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    }
  constexpr int kEdge = 8;
  x0 = std::max(0, x0 - kEdge), y0 = std::max(0, y0 - kEdge);
  x1 = std::min(banner.w - 1, x1 + kEdge), y1 = std::min(banner.h - 1, y1 + kEdge);
  Image o = x1 - x0 < 64 || y1 - y0 < 32 ? banner : ps2_banner::detail::Crop(banner, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
  for (int y = 0; y < o.h; ++y)
    for (int x = 0; x < o.w; ++x)
      o.rgba[(size_t(y) * o.w + x) * 4 + 3] =
          uint8_t(255 * std::min(1.0f, std::min({x + 1, y + 1, o.w - x, o.h - y}) / float(kEdge + 2)));
  return o;
}

inline Bytes PictureOf(const Bytes &arena, const char *name) {
  svrfmt::Archive a;
  if (arena.empty() || !svrfmt::ArchiveOpen(arena, a, nullptr) || a.root.kids.empty() ||
      !svrfmt::ArchiveExpand(a.root.kids[0]))
    return {};
  for (const auto &k : a.root.kids[0].kids) {
    std::vector<svrfmt::BundleTexture> t;
    if (k.id == 400 && svrfmt::BundleRead(svrfmt::ArchiveData(k), t))
      for (const auto &x : t)
        if (x.name == name)
          return x.data;
  }
  return {};
}

}  // namespace detail

// The ring's pictures under WWE '12's names (rin_ep00, rin_ep01: the aprons, laid out alike in both games; rin_mat00),
// for ps2_arena::Build. `tex`: the stage's pictures. JBI and SYM keep no apron with their stages: their show's logo on
// a blank apron (`blank12`: WWE '12's bg19). The mat: ECW One Night Stand's own (the only ones with a logo), else a
// plain one (`plain12`: bg00's; bases like Starrcade have a logo on theirs).
inline std::vector<svrfmt::BundleTexture> Ring(const disc::GameDisc &d, uint32_t title, int stage, const std::string &name,
                                               const std::map<std::string, Image> &tex, const Bytes &plain12,
                                               const Bytes &blank12) {
  std::vector<svrfmt::BundleTexture> out;
  const auto put = [&](const char *n, Image img, int w, int h) {
    for (size_t i = 3; i < img.rgba.size(); i += 4)
      img.rgba[i] = 255;
    out.push_back({n, "dds", svrfmt::DdsEncode(detail::Smooth(img, w, h), svrfmt::DxtFormat::kDxt1, true)});
  };
  const auto find = [&](std::initializer_list<const char *> names) -> const Image * {
    for (const char *n : names)
      if (const auto it = tex.find(n); it != tex.end() && it->second.w > 0)
        return &it->second;
    return nullptr;
  };
  if (const Image *a = find({"rin_ep00", "ar_ep00"})) {
    put("rin_ep00", *a, 1024, 256);
    if (const Image *b = find({"rin_ep01", "ar_ep01"}))  // (none: Port puts the first on both sides)
      put("rin_ep01", *b, 1024, 256);
  } else {
    Image cloth;
    const Bytes b = detail::PictureOf(blank12, "rin_ep00");
    if (b.empty() || !svrfmt::DdsDecode(b, cloth))
      cloth = detail::Filled(1024, 256, 40, 40, 42, 255);
    Image banner;
    ps2_banner::Pieces p;
    if (ps2_banner::Make(d, title, stage, name, banner, &p))
      detail::Lay(cloth, detail::Sign(p, banner), cloth.w / 5, cloth.h * 5 / 32, cloth.w * 3 / 5, cloth.h * 25 / 32, 0.8f);
    put("rin_ep00", cloth, 1024, 256);
  }
  const Image *mat = find({"ar_mat00"});
  if (mat && name.find("One Night Stand") != std::string::npos && mat->w >= 256)
    put("rin_mat00", *mat, 1024, 1024);
  else if (Bytes m = detail::PictureOf(plain12, "rin_mat00"); !m.empty())
    out.push_back({"rin_mat00", "dds", std::move(m)});
  return out;
}

// Its VS screen's pictures for port_svr_arena::CardWearing (and its transition, Svr07Transition): its banner, blurred
// and dark, behind; its sign on it.
inline std::vector<svrfmt::BundleTexture> Vs(const ps2_banner::Pieces &p, const Image &banner) {
  Image back = detail::Smooth(detail::Smooth(svrfmt::Resize(banner, 12, 6), 64, 32), 1024, 512);
  for (size_t i = 0; i < back.rgba.size(); i += 4) {
    for (int c = 0; c < 3; ++c)
      back.rgba[i + c] = uint8_t(back.rgba[i + c] * 7 / 10);
    back.rgba[i + 3] = 255;
  }
  Image logo = detail::Filled(512, 256);
  detail::Lay(logo, detail::Sign(p, banner), 8, 8, 496, 240);
  return {{"background", "dds", svrfmt::DdsEncode(back, svrfmt::DxtFormat::kDxt1, false)},
          {"logo", "dds", svrfmt::DdsEncode(logo, svrfmt::DxtFormat::kDxt5, false)}};
}

// An entrance plate for WWE '12's text centred on (tx, ty) of 1920 x 1080 (port_svr_arena::PlateTextFor): a dark glass
// `half` wide on each side of it, its sign at the left (at the right without room), coming in from its sign's side.
inline port_svr_arena::Plate2K Plate(const ps2_banner::Pieces &p, const Image &banner, float tx, float ty, int half) {
  constexpr int kSign = 230, kHigh = 128, kGlass = 78;
  const bool left = tx - half - kSign >= 16;
  const int w = kSign + 2 * half;
  port_svr_arena::Plate2K o;
  o.w = float(w);
  o.h = float(kHigh);
  o.x = std::max(16.0f, left ? tx - half - kSign : tx - half);
  o.y = ty - kHigh / 2.0f;
  o.glass_h = float(kGlass);
  const Image sign = detail::Sign(p, banner), tone = svrfmt::Resize(ps2_banner::detail::Plain(sign), 1, 1);
  const int top = (kHigh - kGlass) / 2;
  const auto draw = [&](float in) {  // (in: 0 to 1, how far it has come)
    Image m = detail::Filled(w, kHigh);
    const int reach = int(w * in);
    for (int y = top; y < top + kGlass; ++y)
      for (int x = kSign / 2; x < reach; ++x) {
        const bool line = y < top + 4 || y >= top + kGlass - 4;
        const float end = std::min(1.0f, (w - x) / 110.0f) * std::min(1.0f, (reach - x) / 60.0f + (in >= 1 ? 1 : 0));
        uint8_t *d = &m.rgba[(size_t(y) * w + (left ? x : w - 1 - x)) * 4];
        for (int c = 0; c < 3; ++c)
          d[c] = line ? uint8_t(std::min(255, 90 + tone.rgba[c] * 2)) : uint8_t(10 + tone.rgba[c] / 4);
        d[3] = uint8_t((line ? 235 : 205) * end);
      }
    if (in > 0.15f)
      detail::Lay(m, sign, left ? 0 : w - kSign, 0, kSign, kHigh);
    return m;
  };
  o.img = draw(1);
  for (int i = 0; i < 12; ++i)
    o.intro.push_back(draw(1 - (1 - i / 12.0f) * (1 - i / 12.0f)));
  return o;
}

}  // namespace ps2_look
