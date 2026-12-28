// Mod Maker: a PS2 disc's entrance movie decoded, so that the player needs no other program (Windows doesn't read
// them): CRI Sofdec .sfd (an MPEG-1 program stream, its video ISO 11172-2: Here Comes the Pain to SvR 2011, 224 x 192)
// and Sony's .ipu ("ipum": intra pictures only, coded as MPEG-2's blocks: Just Bring It, Shut Your Mouth). Our own code
// from the public formats; where Kaiko's ps2_media.py (MIT) hands them to ffmpeg. ToBink writes one as a Bink 1 movie,
// which the movie editor (video/movie_maker.c) takes.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

extern "C" {
#include "video/bink_encode.h"
}

namespace ps2_movie {

using Bytes = std::vector<uint8_t>;
using FrameFn = std::function<bool(const uint8_t *bgra, int w, int h)>;  // (false: stop)

namespace detail {

struct Bits {
  const uint8_t *d;
  size_t bits, at = 0;
  Bits(const uint8_t *p, size_t n) : d(p), bits(n * 8) {}
  uint32_t Peek(int n) const {
    uint64_t v = 0;
    const size_t b = at >> 3;
    for (size_t i = 0; i < 5; ++i)
      v = v << 8 | (b + i < bits / 8 ? d[b + i] : 0);
    return uint32_t(v >> (40 - (at & 7) - size_t(n)) & ((uint64_t(1) << n) - 1));
  }
  uint32_t Get(int n) {
    const uint32_t v = Peek(n);
    at += size_t(n);
    return v;
  }
  bool Over() const { return at > bits; }
};

struct Code {
  uint16_t code;
  uint8_t len;
};
// A code table read by looking up its longest length's bits.
struct Vlc {
  int width = 0;
  std::vector<int16_t> value;
  std::vector<uint8_t> len;
  Vlc(const Code *c, int n) {
    for (int i = 0; i < n; ++i)
      width = std::max(width, int(c[i].len));
    value.assign(size_t(1) << width, -1);
    len.assign(size_t(1) << width, 0);
    for (int i = 0; i < n; ++i)
      if (c[i].len)
        for (uint32_t k = 0; k < 1u << (width - c[i].len); ++k) {
          const size_t at = size_t(c[i].code) << (width - c[i].len) | k;
          value[at] = int16_t(i), len[at] = c[i].len;
        }
  }
  int Read(Bits &b) const {
    const uint32_t p = b.Peek(width);
    b.at += len[p] ? len[p] : 1;
    return b.Over() ? -1 : value[p];
  }
};

// The coefficients' codes (table B.14), by run then level; then the escape and the end of block.
inline const Code kCoef[] = {
    {0x3, 2},   {0x4, 4},   {0x5, 5},   {0x6, 7},   {0x26, 8},  {0x21, 8},  {0xa, 10},  {0x1d, 12}, {0x18, 12}, {0x13, 12},
    {0x10, 12}, {0x1a, 13}, {0x19, 13}, {0x18, 13}, {0x17, 13}, {0x1f, 14}, {0x1e, 14}, {0x1d, 14}, {0x1c, 14}, {0x1b, 14},
    {0x1a, 14}, {0x19, 14}, {0x18, 14}, {0x17, 14}, {0x16, 14}, {0x15, 14}, {0x14, 14}, {0x13, 14}, {0x12, 14}, {0x11, 14},
    {0x10, 14}, {0x18, 15}, {0x17, 15}, {0x16, 15}, {0x15, 15}, {0x14, 15}, {0x13, 15}, {0x12, 15}, {0x11, 15}, {0x10, 15},
    {0x3, 3},   {0x6, 6},   {0x25, 8},  {0xc, 10},  {0x1b, 12}, {0x16, 13}, {0x15, 13}, {0x1f, 15}, {0x1e, 15}, {0x1d, 15},
    {0x1c, 15}, {0x1b, 15}, {0x1a, 15}, {0x19, 15}, {0x13, 16}, {0x12, 16}, {0x11, 16}, {0x10, 16}, {0x5, 4},   {0x4, 7},
    {0xb, 10},  {0x14, 12}, {0x14, 13}, {0x7, 5},   {0x24, 8},  {0x1c, 12}, {0x13, 13}, {0x6, 5},   {0xf, 10},  {0x12, 12},
    {0x7, 6},   {0x9, 10},  {0x12, 13}, {0x5, 6},   {0x1e, 12}, {0x14, 16}, {0x4, 6},   {0x15, 12}, {0x7, 7},   {0x11, 12},
    {0x5, 7},   {0x11, 13}, {0x27, 8},  {0x10, 13}, {0x23, 8},  {0x1a, 16}, {0x22, 8},  {0x19, 16}, {0x20, 8},  {0x18, 16},
    {0xe, 10},  {0x17, 16}, {0xd, 10},  {0x16, 16}, {0x8, 10},  {0x15, 16}, {0x1f, 12}, {0x1a, 12}, {0x19, 12}, {0x17, 12},
    {0x16, 12}, {0x1f, 13}, {0x1e, 13}, {0x1d, 13}, {0x1c, 13}, {0x1b, 13}, {0x1f, 16}, {0x1e, 16}, {0x1d, 16}, {0x1c, 16},
    {0x1b, 16}, {0x1, 6},   {0x2, 2}};
inline constexpr int kEscape = 111, kEnd = 112;
inline constexpr uint8_t kLevels[32] = {40, 18, 5, 4, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2,
                                        2,  1,  1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};  // (how many levels a run has)
inline const Code kDcLum[] = {{4, 3},    {0, 2},    {1, 2},    {5, 3},    {6, 3},     {0xe, 4},
                              {0x1e, 5}, {0x3e, 6}, {0x7e, 7}, {0xfe, 8}, {0x1fe, 9}, {0x1ff, 9}};
inline const Code kDcChr[] = {{0, 2},    {1, 2},    {2, 2},    {6, 3},     {0xe, 4},    {0x1e, 5},
                              {0x3e, 6}, {0x7e, 7}, {0xfe, 8}, {0x1fe, 9}, {0x3fe, 10}, {0x3ff, 10}};
inline const Code kIncr[] = {{1, 1},     {3, 3},     {2, 3},     {3, 4},     {2, 4},     {3, 5},     {2, 5},
                             {7, 7},     {6, 7},     {0xb, 8},   {0xa, 8},   {9, 8},     {8, 8},     {7, 8},
                             {6, 8},     {0x17, 10}, {0x16, 10}, {0x15, 10}, {0x14, 10}, {0x13, 10}, {0x12, 10},
                             {0x23, 11}, {0x22, 11}, {0x21, 11}, {0x20, 11}, {0x1f, 11}, {0x1e, 11}, {0x1d, 11},
                             {0x1c, 11}, {0x1b, 11}, {0x1a, 11}, {0x19, 11}, {0x18, 11}, {8, 11} /* + 33 */,
                             {0xf, 11} /* stuffing */};
inline const Code kPattern[] = {
    {1, 9},    {0xb, 5},  {9, 5},    {0xd, 6},  {0xd, 4},  {0x17, 7}, {0x13, 7}, {0x1f, 8}, {0xc, 4},  {0x16, 7}, {0x12, 7},
    {0x1e, 8}, {0x13, 5}, {0x1b, 8}, {0x17, 8}, {0x13, 8}, {0xb, 4},  {0x15, 7}, {0x11, 7}, {0x1d, 8}, {0x11, 5}, {0x19, 8},
    {0x15, 8}, {0x11, 8}, {0xf, 6},  {0xf, 8},  {0xd, 8},  {3, 9},    {0xf, 5},  {0xb, 8},  {7, 8},    {7, 9},    {0xa, 4},
    {0x14, 7}, {0x10, 7}, {0x1c, 8}, {0xe, 6},  {0xe, 8},  {0xc, 8},  {2, 9},    {0x10, 5}, {0x18, 8}, {0x14, 8}, {0x10, 8},
    {0xe, 5},  {0xa, 8},  {6, 8},    {6, 9},    {0x12, 5}, {0x1a, 8}, {0x16, 8}, {0x12, 8}, {0xd, 5},  {9, 8},    {5, 8},
    {5, 9},    {0xc, 5},  {8, 8},    {4, 8},    {4, 9},    {7, 3},    {0xa, 5},  {8, 5},    {0xc, 6}};
inline const Code kMotion[] = {{1, 1},   {1, 2},   {1, 3},    {1, 4},     {3, 6},    {5, 7},    {4, 7},    {3, 7},   {0xb, 9},
                               {0xa, 9}, {9, 9},   {0x11, 10}, {0x10, 10}, {0xf, 10}, {0xe, 10}, {0xd, 10}, {0xc, 10}};
// Macroblock types: bit 0 intra, 1 pattern, 2 backward, 3 forward, 4 quantiser. Their index is their flags.
inline constexpr int kIntra = 1, kPat = 2, kBack = 4, kFwd = 8, kQuant = 16;
inline std::vector<Code> Types(std::initializer_list<std::pair<int, Code>> l) {
  std::vector<Code> v(32, Code{0, 0});
  for (const auto &[f, c] : l)
    v[size_t(f)] = c;
  return v;
}
inline const Vlc &TypeVlc(int picture) {
  static const auto i = Types({{kIntra, {1, 1}}, {kQuant | kIntra, {1, 2}}});
  static const auto p = Types({{kFwd | kPat, {1, 1}}, {kPat, {1, 2}}, {kFwd, {1, 3}}, {kIntra, {3, 5}},
                               {kQuant | kFwd | kPat, {2, 5}}, {kQuant | kPat, {1, 5}}, {kQuant | kIntra, {1, 6}}});
  static const auto b = Types({{kFwd | kBack, {2, 2}}, {kFwd | kBack | kPat, {3, 2}}, {kBack, {2, 3}}, {kBack | kPat, {3, 3}},
                               {kFwd, {2, 4}}, {kFwd | kPat, {3, 4}}, {kIntra, {3, 5}}, {kQuant | kFwd | kBack | kPat, {2, 5}},
                               {kQuant | kFwd | kPat, {3, 6}}, {kQuant | kBack | kPat, {2, 6}}, {kQuant | kIntra, {1, 6}}});
  static const Vlc vi(i.data(), 32), vp(p.data(), 32), vb(b.data(), 32);
  return picture == 1 ? vi : picture == 2 ? vp : vb;
}

inline constexpr uint8_t kZigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                                        41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                                        30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
inline constexpr uint8_t kIntraMatrix[64] = {
    8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34, 34, 38, 22, 22, 26, 27, 29, 34, 37, 40,
    22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32, 35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};

struct Picture {
  int w = 0, h = 0;  // (in 16s)
  Bytes y, cb, cr;
  void Size(int nw, int nh) {
    w = nw, h = nh;
    y.assign(size_t(w) * h, 16);
    cb.assign(size_t(w) * h / 4, 128);
    cr = cb;
  }
};

inline void Idct(int *b) {
  static const auto c = [] {
    std::array<float, 64> t{};
    for (int x = 0; x < 8; ++x)
      for (int u = 0; u < 8; ++u)
        t[size_t(x * 8 + u)] = float((u ? 0.5 : 0.35355339059327) * std::cos((2 * x + 1) * u * 3.14159265358979 / 16));
    return t;
  }();
  float t[64];
  for (int r = 0; r < 8; ++r) {
    const int *s = b + r * 8;
    if (!(s[1] | s[2] | s[3] | s[4] | s[5] | s[6] | s[7])) {
      for (int x = 0; x < 8; ++x)
        t[r * 8 + x] = float(s[0]) * 0.35355339f;
      continue;
    }
    for (int x = 0; x < 8; ++x) {
      float v = 0;
      for (int u = 0; u < 8; ++u)
        v += c[size_t(x * 8 + u)] * float(s[u]);
      t[r * 8 + x] = v;
    }
  }
  for (int x = 0; x < 8; ++x)
    for (int y = 0; y < 8; ++y) {
      float v = 0;
      for (int u = 0; u < 8; ++u)
        v += c[size_t(y * 8 + u)] * t[u * 8 + x];
      b[y * 8 + x] = int(std::lrint(v));
    }
}
inline uint8_t Clip(int v) { return uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); }

// A block of coefficients: `q` twice the quantiser scale. mpeg2: 12-bit escapes, MPEG-2's rounding.
inline bool Coefs(Bits &b, int *out, int at, bool intra, int q, const uint8_t *matrix, bool mpeg2) {
  static const Vlc vlc(kCoef, 113);
  static const auto run_level = [] {
    std::array<std::array<uint8_t, 2>, 111> t{};
    size_t n = 0;
    for (int r = 0; r < 32; ++r)
      for (int l = 1; l <= kLevels[r]; ++l)
        t[n++] = {uint8_t(r), uint8_t(l)};
    return t;
  }();
  bool first = !intra;
  int sum = intra ? out[0] : 0;
  for (;;) {
    int run, level;
    if (first && b.Peek(1)) {  // (a non-intra block's first: "1s")
      b.at += 1;
      run = 0, level = b.Get(1) ? -1 : 1;
    } else {
      const int v = vlc.Read(b);
      if (v < 0)
        return false;
      if (v == kEnd)
        break;
      if (v == kEscape) {
        run = int(b.Get(6));
        if (mpeg2) {
          level = int(b.Get(12));
          level = level >= 2048 ? level - 4096 : level;
        } else {
          level = int(b.Get(8));
          if (level == 128)
            level = int(b.Get(8)) - 256;
          else if (level == 0)
            level = int(b.Get(8));
          else if (level > 128)
            level -= 256;
        }
      } else {
        run = run_level[size_t(v)][0], level = run_level[size_t(v)][1];
        if (b.Get(1))
          level = -level;
      }
    }
    first = false;
    at += run;
    if (at > 63)
      return false;
    const int z = kZigzag[at++], a = std::abs(level);
    int c = intra ? a * q * matrix[z] / 16 : (2 * a + 1) * q * matrix[z] / 32;
    if (!mpeg2 && c && !(c & 1))
      --c;
    c = std::min(c, 2047);
    out[z] = level < 0 ? -c : c;
    sum += out[z];
  }
  if (mpeg2 && !(sum & 1))
    out[63] ^= 1;
  return true;
}

inline bool Dc(Bits &b, int comp, int &last) {
  static const Vlc lum(kDcLum, 12), chr(kDcChr, 12);
  const int n = (comp ? chr : lum).Read(b);
  if (n < 0)
    return false;
  if (n) {
    const int v = int(b.Get(n));
    last += v >> (n - 1) ? v : v - (1 << n) + 1;
  }
  return true;
}

// Block n (0-3 luma, 4 Cb, 5 Cr) of macroblock (mx, my): put, or added to what is there.
inline void Store(Picture &p, int mx, int my, int n, int *b, bool add) {
  Idct(b);
  uint8_t *d = n < 4 ? &p.y[size_t(my * 16 + (n >> 1) * 8) * p.w + size_t(mx * 16 + (n & 1) * 8)]
                     : &(n == 4 ? p.cb : p.cr)[size_t(my * 8) * (p.w / 2) + size_t(mx * 8)];
  const int s = n < 4 ? p.w : p.w / 2;
  for (int y = 0; y < 8; ++y, d += s, b += 8)
    for (int x = 0; x < 8; ++x)
      d[x] = Clip(add ? d[x] + b[x] : b[x]);
}

inline void Bgra(const Picture &p, int w, int h, Bytes &out) {
  out.resize(size_t(w) * h * 4);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int l = 298 * (p.y[size_t(y) * p.w + x] - 16), u = p.cb[size_t(y / 2) * (p.w / 2) + x / 2] - 128,
                v = p.cr[size_t(y / 2) * (p.w / 2) + x / 2] - 128;
      uint8_t *o = &out[(size_t(y) * w + x) * 4];
      o[0] = Clip((l + 516 * u + 128) >> 8);
      o[1] = Clip((l - 100 * u - 208 * v + 128) >> 8);
      o[2] = Clip((l + 409 * v + 128) >> 8);
      o[3] = 255;
    }
}

// The video packets (0xE0) of an MPEG-1 program stream, joined.
inline Bytes Video(const Bytes &d) {
  Bytes out;
  out.reserve(d.size());
  size_t i = 0;
  while (i + 6 <= d.size()) {
    if (d[i] || d[i + 1] || d[i + 2] != 1) {
      ++i;
      continue;
    }
    const uint8_t id = d[i + 3];
    if (id == 0xBA) {
      i += 12;
      continue;
    }
    if (id < 0xBB) {
      i += 4;
      continue;
    }
    size_t p = i + 6;
    const size_t end = std::min(d.size(), p + (size_t(d[i + 4]) << 8 | d[i + 5]));
    if (id == 0xE0) {
      while (p < end && d[p] == 0xFF)
        ++p;
      if (p < end && (d[p] & 0xC0) == 0x40)
        p += 2;
      if (p < end)
        p += (d[p] & 0xF0) == 0x20 ? 5 : (d[p] & 0xF0) == 0x30 ? 10 : 1;
      if (p < end)
        out.insert(out.end(), d.begin() + std::ptrdiff_t(p), d.begin() + std::ptrdiff_t(end));
    }
    i = end;
  }
  return out;
}

// MPEG-1 video: the pictures in the order they are shown.
class Mpeg1 {
 public:
  double fps = 25;
  int width = 0, height = 0, pictures = 0;

  bool Run(const Bytes &v, const FrameFn &show) {
    std::vector<size_t> at;  // (the start codes)
    for (size_t i = 0; i + 4 <= v.size(); ++i)
      if (!v[i] && !v[i + 1] && v[i + 2] == 1)
        at.push_back(i), i += 3;
    at.push_back(v.size());
    bool open = false;
    for (size_t k = 0; k + 1 < at.size(); ++k) {
      const uint8_t id = v[at[k] + 3];
      Bits b(&v[at[k]] + 4, at[k + 1] - at[k] - 4);
      if (id >= 1 && id <= 0xAF) {
        if (open)
          Slice(b, id - 1);
        continue;
      }
      if (id == 0xB2 || id == 0xB5)  // (user data, which SvR (2004) on have between a picture's header and its slices)
        continue;
      if (open && !Finish(show))
        return pictures > 0;
      open = false;
      if (id == 0xB3) {
        Sequence(b);
      } else if (id == 0 && width) {
        b.Get(10);
        type_ = int(b.Get(3));
        b.Get(16);
        if (type_ < 1 || type_ > 3 || (type_ >= 2 && !have_[1]) || (type_ == 3 && !have_[0]))
          continue;
        if (type_ >= 2)
          full_[0] = b.Get(1) != 0, size_[0] = std::max(1, int(b.Get(3)));
        if (type_ == 3)
          full_[1] = b.Get(1) != 0, size_[1] = std::max(1, int(b.Get(3)));
        now_ = ref_[1].w == mb_w_ * 16 ? ref_[1] : Picture();  // (what a broken slice leaves: the last picture)
        if (!now_.w)
          now_.Size(mb_w_ * 16, mb_h_ * 16);
        open = true;
      }
    }
    if (open && !Finish(show))
      return pictures > 0;
    if (have_[1])
      Show(ref_[1], show);
    return pictures > 0;
  }

 private:
  void Sequence(Bits &b) {
    const int w = int(b.Get(12)), h = int(b.Get(12));
    b.Get(4);
    static const double kRates[] = {25, 23.976, 24, 25, 29.97, 30, 50, 59.94, 60};
    const uint32_t r = b.Get(4);
    fps = kRates[r <= 8 ? r : 0];
    b.Get(30);  // (18 bit rate, 1, 10 buffer, 1)
    memcpy(intra_, kIntraMatrix, 64);
    memset(inter_, 16, 64);
    if (b.Get(1))
      for (int i = 0; i < 64; ++i)
        intra_[kZigzag[i]] = uint8_t(b.Get(8));
    if (b.Get(1))
      for (int i = 0; i < 64; ++i)
        inter_[kZigzag[i]] = uint8_t(b.Get(8));
    if (w < 16 || h < 16 || w > 1024 || h > 1024)
      return;
    if (w != width || h != height)
      have_[0] = have_[1] = false;
    width = w, height = h, mb_w_ = (w + 15) / 16, mb_h_ = (h + 15) / 16;
  }
  bool Show(const Picture &p, const FrameFn &show) {
    Bgra(p, width, height, bgra_);
    ++pictures;
    return show(bgra_.data(), width, height);
  }
  // A picture decoded: a B one is shown at once, the others when the next of them comes.
  bool Finish(const FrameFn &show) {
    if (type_ == 3)
      return Show(now_, show);
    bool go = true;
    if (have_[1])
      go = Show(ref_[1], show);
    std::swap(ref_[0], ref_[1]);
    have_[0] = have_[1];
    std::swap(ref_[1], now_);
    have_[1] = true;
    return go;
  }

  static void Part(const Bytes &src, int sw, int sh, Bytes &dst, int x, int y, int n, int mx, int my, bool average) {
    const int fx = mx & 1, fy = my & 1, sx = std::clamp(x + (mx >> 1), 0, sw - n - fx), sy = std::clamp(y + (my >> 1), 0, sh - n - fy);
    for (int j = 0; j < n; ++j) {
      const uint8_t *s = &src[size_t(sy + j) * sw + size_t(sx)], *t = s + (fy ? sw : 0);
      uint8_t *d = &dst[size_t(y + j) * sw + size_t(x)];
      for (int i = 0; i < n; ++i) {
        const int v = fx && fy ? (s[i] + s[i + 1] + t[i] + t[i + 1] + 2) >> 2 : fx ? (s[i] + s[i + 1] + 1) >> 1
                      : fy     ? (s[i] + t[i] + 1) >> 1 : s[i];
        d[i] = uint8_t(average ? (d[i] + v + 1) >> 1 : v);
      }
    }
  }
  void Predict(int mx, int my, int flags) {
    bool average = false;
    for (int k = 0; k < 2; ++k) {
      if (!(flags & (k ? kBack : kFwd)))
        continue;
      const Picture &r = ref_[type_ == 3 ? k : 1];
      const int f = full_[k] ? 2 : 1, vx = mv_[k][0] * f, vy = mv_[k][1] * f;
      Part(r.y, r.w, r.h, now_.y, mx * 16, my * 16, 16, vx, vy, average);
      Part(r.cb, r.w / 2, r.h / 2, now_.cb, mx * 8, my * 8, 8, vx / 2, vy / 2, average);
      Part(r.cr, r.w / 2, r.h / 2, now_.cr, mx * 8, my * 8, 8, vx / 2, vy / 2, average);
      average = true;
    }
  }
  bool Vector(Bits &b, int k) {
    static const Vlc vlc(kMotion, 17);
    const int bits = size_[k] - 1, range = 16 << bits;
    for (int c = 0; c < 2; ++c) {
      int m = vlc.Read(b);
      if (m < 0)
        return false;
      if (m) {
        const bool minus = b.Get(1) != 0;
        m = ((m - 1) << bits) + (bits ? int(b.Get(bits)) : 0) + 1;
        int v = mv_[k][c] + (minus ? -m : m);
        v = v >= range ? v - 2 * range : v < -range ? v + 2 * range : v;
        mv_[k][c] = v;
      }
    }
    return true;
  }

  void Slice(Bits &b, int row) {
    static const Vlc incr(kIncr, 35), pattern(kPattern, 64);
    int q = int(b.Get(5));
    while (b.Get(1) && !b.Over())
      b.Get(8);
    int dc[3] = {128, 128, 128};
    memset(mv_, 0, sizeof(mv_));
    int at = row * mb_w_ - 1, before = 0;
    bool first = true;
    while (!b.Over() && b.Peek(23) != 0) {
      int add = 0, v;
      while ((v = incr.Read(b)) >= 33)
        add += v == 33 ? 33 : 0;
      if (v < 0)
        return;
      add += v + 1;
      if (!first && add > 1) {  // (macroblocks left out: P the last picture's, B as the one before)
        dc[0] = dc[1] = dc[2] = 128;
        if (type_ == 2)
          memset(mv_, 0, sizeof(mv_));
        for (int i = 1; i < add && at + i < mb_w_ * mb_h_; ++i)
          Predict((at + i) % mb_w_, (at + i) / mb_w_, type_ == 2 ? kFwd : before);
      }
      first = false;
      at += add;
      if (at < 0 || at >= mb_w_ * mb_h_)
        return;
      const int flags = TypeVlc(type_).Read(b), mx = at % mb_w_, my = at / mb_w_;
      if (flags < 0)
        return;
      if (flags & kQuant)
        q = int(b.Get(5));
      if (flags & kIntra) {
        memset(mv_, 0, sizeof(mv_));
        before = 0;
      } else {
        dc[0] = dc[1] = dc[2] = 128;
        if (type_ == 2 && !(flags & kFwd))
          memset(mv_, 0, sizeof(mv_));
        if ((flags & kFwd) && !Vector(b, 0))
          return;
        if ((flags & kBack) && !Vector(b, 1))
          return;
        before = flags & (kFwd | kBack);
        Predict(mx, my, type_ == 2 ? kFwd : before);
      }
      const int coded = flags & kIntra ? 63 : flags & kPat ? pattern.Read(b) : 0;
      if (coded < 0)
        return;
      for (int n = 0; n < 6; ++n) {
        if (!(coded & 32 >> n))
          continue;
        int c[64] = {};
        if (flags & kIntra) {
          int &last = dc[n < 4 ? 0 : n - 3];
          if (!Dc(b, n < 4 ? 0 : 1, last))
            return;
          c[0] = last * 8;
          if (!Coefs(b, c, 1, true, 2 * q, intra_, false))
            return;
        } else if (!Coefs(b, c, 0, false, 2 * q, inter_, false)) {
          return;
        }
        Store(now_, mx, my, n, c, !(flags & kIntra));
      }
    }
  }

  int mb_w_ = 0, mb_h_ = 0, type_ = 0, size_[2] = {1, 1}, mv_[2][2] = {};
  bool full_[2] = {}, have_[2] = {};
  uint8_t intra_[64] = {}, inter_[64] = {};
  Picture ref_[2], now_;  // (the reference before, the last one; the one being decoded)
  Bytes bgra_;
};

// An .ipu: "ipum", u32 size, u16 width, u16 height, u32 pictures; each picture a byte of flags (0-1 DC precision, 2 DCT
// type bits, 0x40 the non-linear quantiser, 0x80 MPEG-1's blocks), its macroblocks, 00 00 01 B0.
inline bool Ipu(const Bytes &d, const FrameFn &show, int &pictures) {
  if (d.size() < 32 || memcmp(d.data(), "ipum", 4))
    return false;
  const int w = d[8] | d[9] << 8, h = d[10] | d[11] << 8;
  if (w < 16 || h < 16 || w > 1024 || h > 1024)
    return false;
  static constexpr uint8_t kNonLinear[32] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20,  22,
                                             24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};
  Picture p;
  p.Size((w + 15) / 16 * 16, (h + 15) / 16 * 16);
  Bytes bgra;
  size_t at = 16;
  while (at + 8 < d.size()) {
    size_t end = at + 1;
    while (end + 4 <= d.size() && (d[end] || d[end + 1] || d[end + 2] != 1 || d[end + 3] != 0xB0))
      ++end;
    Bits b(&d[at], end - at);
    const uint32_t f = b.Get(8);
    if (f & 0x30)  // (the other coefficient table and scan: on no disc seen)
      return false;
    const int precision = int(f & 3);
    int dc[3], q = 2;
    dc[0] = dc[1] = dc[2] = 128 << precision;
    bool ok = true;
    for (int m = 0; ok && m < p.w / 16 * (p.h / 16); ++m) {
      if (m && !b.Get(1))
        break;
      const bool quant = !b.Get(1);
      if (quant && !b.Get(1))
        break;
      if (f & 4)
        b.Get(1);
      if (quant) {
        const uint32_t s = b.Get(5);
        q = f & 0x40 ? kNonLinear[s] : int(s) * 2;
      }
      for (int n = 0; ok && n < 6; ++n) {
        int c[64] = {};
        int &last = dc[n < 4 ? 0 : n - 3];
        ok = Dc(b, n < 4 ? 0 : 1, last);
        c[0] = last << (3 - precision);
        ok = ok && Coefs(b, c, 1, true, q, kIntraMatrix, !(f & 0x80));
        if (ok)
          Store(p, m % (p.w / 16), m / (p.w / 16), n, c, false);
      }
    }
    ++pictures;
    Bgra(p, w, h, bgra);
    if (!show(bgra.data(), w, h))
      break;
    at = end + 4;
  }
  return pictures > 0;
}

}  // namespace detail

// Every picture of a PS2 movie, in order; its rate in fps.
inline bool Decode(const Bytes &d, const FrameFn &show, double &fps) {
  int n = 0;
  fps = 25;  // (the PAL discs' .ipu)
  if (d.size() > 4 && !memcmp(d.data(), "ipum", 4))
    return detail::Ipu(d, show, n);
  detail::Mpeg1 m;
  const Bytes v = detail::Video(d);
  // (its rate is in the first header, read before the first picture is shown)
  return m.Run(v, [&](const uint8_t *p, int w, int h) { return fps = m.fps, show(p, w, h); });
}

// The movie `d` as a Bink 1 movie of W x H (in 16s) at 30 fps in `out`: its pictures resized, repeated to keep its
// speed (the PAL discs' are 25 fps), its first minute (JBI's last 90 s, an entrance less). Written nearly without loss,
// as the movie editor encodes it again. progress 0-100; cancel stops it. False and `err` if it can't be read or written.
inline bool ToBink(const Bytes &d, const std::filesystem::path &out, int W, int H, std::atomic<int> *progress,
                   std::atomic<bool> *cancel, std::wstring *err) {
  auto stopped = [cancel] { return cancel && *cancel; };
  // (its pictures counted first: the writer wants their number)
  int pictures = 0;
  double fps = 25;
  if (d.size() > 16 && !memcmp(d.data(), "ipum", 4)) {
    pictures = int(d[12] | d[13] << 8 | d[14] << 16);
  } else {
    const Bytes v = detail::Video(d);
    static const double kRates[] = {25, 23.976, 24, 25, 29.97, 30, 50, 59.94, 60};
    for (size_t i = 0; i + 8 <= v.size(); ++i)
      if (!v[i] && !v[i + 1] && v[i + 2] == 1) {
        pictures += v[i + 3] == 0;
        if (v[i + 3] == 0xB3)
          fps = kRates[(v[i + 7] & 15) <= 8 ? v[i + 7] & 15 : 0];
        i += 3;
      }
  }
  const int frames = int(std::min(pictures * 30 / fps, 30.0 * 60));
  if (frames < 1) {
    if (err)
      *err = L"not a PS2 movie this reads";
    return false;
  }
  FILE *f = _wfopen(out.c_str(), L"wb");
  BinkWriter *bw = f ? bink_writer_open_size(f, frames, W, H) : nullptr;
  if (!bw) {
    if (f)
      fclose(f);
    if (err)
      *err = L"can't write " + out.wstring();
    return false;
  }
  bink_writer_quality(bw, 0, 0, 0);
  bink_writer_limits(bw, 400000, 200000, 4000000);
  int seen = 0, done = 0;
  bool ok = true;
  Bytes pic(size_t(W) * H * 4);
  double rate = fps;
  Decode(d, [&](const uint8_t *p, int w, int h) {
    ++seen;
    const int upto = std::min(frames, int(seen * 30 / fps));
    if (done < upto) {
      for (int y = 0; y < H; ++y) {  // (bilinear)
        const float fy = std::clamp((y + 0.5f) * h / H - 0.5f, 0.0f, float(h - 1));
        const int y0 = int(fy), y1 = std::min(y0 + 1, h - 1);
        for (int x = 0; x < W; ++x) {
          const float fx = std::clamp((x + 0.5f) * w / W - 0.5f, 0.0f, float(w - 1));
          const int x0 = int(fx), x1 = std::min(x0 + 1, w - 1);
          const float a = fx - x0, b = fy - y0;
          for (int c = 0; c < 3; ++c) {
            auto at = [&](int xx, int yy) { return float(p[(size_t(yy) * w + xx) * 4 + c]); };
            pic[(size_t(y) * W + x) * 4 + c] = uint8_t((at(x0, y0) * (1 - a) + at(x1, y0) * a) * (1 - b) +
                                                       (at(x0, y1) * (1 - a) + at(x1, y1) * a) * b + 0.5f);
          }
          pic[(size_t(y) * W + x) * 4 + 3] = 255;
        }
      }
      ok = bink_writer_frame(bw, pic.data()) == 1;
      ++done;
      while (ok && done < upto)
        ok = bink_writer_repeat(bw) == 1, ++done;
    }
    if (progress)
      *progress = 100 * done / frames;
    return ok && !stopped() && done < frames;
  }, rate);
  while (ok && !stopped() && done > 0 && done < frames)
    ok = bink_writer_repeat(bw) == 1, ++done;
  ok = ok && !stopped() && done > 0;
  if (ok)
    ok = bink_writer_close(bw) && !ferror(f);
  else
    bink_writer_free(bw);
  fclose(f);
  if (!ok) {
    std::error_code ec;
    std::filesystem::remove(out, ec);
    if (err)
      *err = stopped() ? L"stopped" : L"its pictures can't be read";
  }
  return ok;
}

}  // namespace ps2_movie
