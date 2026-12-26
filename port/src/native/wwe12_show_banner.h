// The match-up picture of an "ECW" show (Universe, 2.0): the game has ECW's logo (PPV_ECW) but no picture for SHOW EDIT >
// MATCH-UP SCREEN. It is made at start-up on the player's PC, nothing of any game is in this source:
//   - an ECW arena added with the Mod Maker: its own banner (SvR 2011's arena_ECW, 256 x 128, the user's choice), in the
//     middle at its own proportions, its two ends drawn out to the sides (Widened);
//   - else drawn from the logo in the player's own game file, on a background of ours, blades of steel and red light (Ecw).
#pragma once

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <string>

#include "../modmaker/svrfmt/texture.h"

namespace show_banner {

// How much an added arena (its mod's folder) is ECW's: 0 not at all; SvR 2011's, SvR 2010's, another, One Night Stand's.
inline int ArenaRank(std::string id) {
  std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return char(std::toupper(c)); });
  if (id.find("ECW") == std::string::npos)
    return 0;
  if (id.find("NIGHT") != std::string::npos)
    return 1;
  return id.find("2011") != std::string::npos ? 4 : id.find("2010") != std::string::npos ? 3 : 2;
}

inline float Rough(int x, int y, uint32_t seed) {  // 0..1, the same for the same point
  uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + seed * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return float((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}
inline float Noise(float x, float y, uint32_t seed) {  // the same, smooth
  const int ix = int(std::floor(x)), iy = int(std::floor(y));
  float fx = x - float(ix), fy = y - float(iy);
  fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
  const float a = Rough(ix, iy, seed), b = Rough(ix + 1, iy, seed), c = Rough(ix, iy + 1, seed),
              d = Rough(ix + 1, iy + 1, seed);
  return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

inline svrfmt::Image Ecw(const svrfmt::Image &logo) {
  constexpr int W = 512, H = 128;
  svrfmt::Image out;
  out.w = W, out.h = H;
  out.rgba.assign(size_t(W) * H * 4, 255);
  if (logo.w <= 0 || logo.h <= 0)
    return out;
  // the logo's own part (its picture is clear around it)
  int x0 = logo.w, x1 = 0, y0 = logo.h, y1 = 0;
  for (int y = 0; y < logo.h; ++y)
    for (int x = 0; x < logo.w; ++x)
      if (logo.rgba[(size_t(y) * logo.w + x) * 4 + 3] > 40)
        x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
  if (x1 <= x0 || y1 <= y0)
    x0 = y0 = 0, x1 = logo.w, y1 = logo.h;
  svrfmt::Image cut;
  cut.w = x1 - x0, cut.h = y1 - y0;
  cut.rgba.resize(size_t(cut.w) * cut.h * 4);
  for (int y = 0; y < cut.h; ++y)
    std::copy_n(&logo.rgba[(size_t(y + y0) * logo.w + x0) * 4], size_t(cut.w) * 4, &cut.rgba[size_t(y) * cut.w * 4]);
  const float scale = std::min(250.0f / float(cut.w), 96.0f / float(cut.h));
  const int lw = std::max(1, int(float(cut.w) * scale)), lh = std::max(1, int(float(cut.h) * scale));
  const svrfmt::Image mark = svrfmt::Resize(cut, lw, lh);
  const int lx = (W - lw) / 2, ly = (H - lh) / 2;
  const auto cover = [&](int x, int y) {  // the logo's opacity there
    return x < lx || y < ly || x >= lx + lw || y >= ly + lh
               ? 0.0f
               : float(mark.rgba[(size_t(y - ly) * lw + (x - lx)) * 4 + 3]) / 255.0f;
  };
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const float fx = float(x), fy = float(y);
      // blades of steel (left) and of red light (right), all from one point above the logo; dark at the top and the ends
      const float dx = fx - W * 0.5f, dy = fy + 26.0f;
      const float turn = std::atan2(dx, dy) * 9.0f;  // (0 straight down)
      const float grain = Rough(x, y, 3), dust = Noise(fx / 38, fy / 26, 1);
      const int blade = int(std::floor(turn + 0.35f * Noise(fx / 90, fy / 60, 5)));
      const float in = turn - std::floor(turn);
      const float tone = Rough(blade, 0, 11), thin = Rough(int(std::floor(turn * 6)), 0, 12);
      const float lit = 0.35f + 0.65f * tone, edge = in < 0.05f ? 0.45f : 1.0f;
      const float red = std::clamp((dx + 40.0f) / 150.0f + (tone - 0.5f) * 0.5f, 0.0f, 1.0f);
      const float steel = (34 + 78 * lit + 22 * thin) * edge;
      float r = steel * (1 - red) + (90 + 150 * lit + 15 * thin) * edge * red;
      float g = steel * (1 - red) + (8 + 78 * lit * thin * thin) * edge * red;
      float b = steel * 1.04f * (1 - red) + (8 + 14 * lit) * edge * red;
      if (thin > 0.93f && tone > 0.4f)  // (a few bright lines)
        r += 70, g += 62, b += 58;
      const float ends = 1.0f - 0.55f * std::pow(std::fabs(dx) / (W * 0.5f), 3.0f);
      const float top = std::clamp((fy + 14 * dust - 4) / 30.0f, 0.0f, 1.0f);
      const float dim = ends * (0.10f + 0.90f * top) * (0.72f + 0.34f * dust);
      r = r * dim + 8 * (grain - 0.5f), g = g * dim + 8 * (grain - 0.5f), b = b * dim + 8 * (grain - 0.5f);
      // the logo's shadow, then the logo
      const float shade = 1 - 0.75f * std::max(cover(x - 4, y - 4), 0.6f * cover(x - 7, y - 6));
      r *= shade, g *= shade, b *= shade;
      if (const float a = cover(x, y); a > 0) {
        const uint8_t *p = &mark.rgba[(size_t(y - ly) * lw + (x - lx)) * 4];
        r += (p[0] - r) * a, g += (p[1] - g) * a, b += (p[2] - b) * a;
      }
      uint8_t *o = &out.rgba[(size_t(y) * W + x) * 4];
      o[0] = uint8_t(std::clamp(r, 0.0f, 255.0f)), o[1] = uint8_t(std::clamp(g, 0.0f, 255.0f)),
      o[2] = uint8_t(std::clamp(b, 0.0f, 255.0f));
    }
  return out;
}

// A picture made 512 x 128: whole in the middle, the columns of its two ends drawn out to the sides.
inline svrfmt::Image Widened(const svrfmt::Image &from) {
  constexpr int W = 512, H = 128, kEnd = 20, kSoft = 16;
  svrfmt::Image out;
  if (from.w < 2 * kEnd || from.h <= 0)
    return out;
  const int mw = std::min(W, from.w * H / from.h);
  const svrfmt::Image mid = svrfmt::Resize(from, mw, H);
  if (mw >= W)
    return mid;
  if (mw < 2 * kEnd)
    return out;
  const int x0 = (W - mw) / 2;
  out.w = W, out.h = H;
  out.rgba.assign(size_t(W) * H * 4, 255);
  const auto column = [&](float x, int y, int c) {  // (between two columns)
    x = std::clamp(x, 0.0f, float(mw - 1));
    const int a = int(x), b = std::min(a + 1, mw - 1);
    const float f = x - float(a);
    return float(mid.rgba[(size_t(y) * mw + a) * 4 + c]) * (1 - f) + float(mid.rgba[(size_t(y) * mw + b) * 4 + c]) * f;
  };
  const float side = float(x0 + kSoft);  // (the sides go a little under the middle)
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const int in = x - x0, edge = std::min(in, mw - 1 - in);
      const float a = std::clamp(float(edge) / kSoft, 0.0f, 1.0f);
      const float s = x < W / 2 ? float(x) / side * kEnd : float(mw - 1) - float(W - 1 - x) / side * kEnd;
      for (int c = 0; c < 3; ++c) {
        const float v = column(s, y, c) * (1 - a) + (a > 0 ? column(float(in), y, c) * a : 0.0f);
        out.rgba[(size_t(y) * W + x) * 4 + c] = uint8_t(std::clamp(v + 0.5f, 0.0f, 255.0f));
      }
    }
  return out;
}

}  // namespace show_banner
