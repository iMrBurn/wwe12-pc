// Mod Maker, LOGOS page: the Paint Tool's logos (no ImGui here, tested on its own). Our code; the idea of pages of
// logos and of importing pictures in comes from Kaiko's SvR 2011 PC port (MIT) and Jarrod's WWE 2K14 recomp (BSD-3),
// no code taken (docs/etude_slots_caw_logos_2_0.md, sections 7-9).
//
// Page 1 is the game's own 00000001\00PaintTool.pt\SaveData.Dat: 0x64582C bytes, not compressed, big-endian; header
// 02A78E9A 00000003, 20 places of 0x50468 bytes, then a word = 0x02A78E9A + 3 + the sum of the 20 places' sums.
// Pages 2 to 10 are ours (the game serves them with LB / RB, Gameplay's side): one file per used place,
// <save>\B13EBABEBABEBABE\54510890\paint\pNN_sMM.bin (NN 02-10, MM 01-20), a place as raw as in the .pt with its sum;
// an empty place has no file. Agreed with Gameplay 2026-12-15 ("format 0").
//
// A place (read in sub_82A57078, its sum; checked on the 20 places of a real .pt):
//  +0     72 bytes of header (used: +0 = 1, +4 = 1, +8 = 3, +56 = 1, +64 = +68 = 256; empty: +8 = 3, +56 = 1)
//  +72    the canvas, 256 x 256 ARGB words (the game's true colours)
//  +0x40048  a TGA header (18 bytes + 2), the palette (256 ARGB words), the 8-bit picture (65,536 bytes, the canvas's
//            orientation) at +0x4045C: the canvas in 256 colours
//  +0x5045C  the date (year u16, month, day, hour, minute, second, week day + 1)
//  +0x50464  the place's sum (also its id)
#pragma once

#include "../launcher/path_utf8.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

#include "svrfmt/texture.h"

namespace logos {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr size_t kPlace = 0x50468, kFile = 0x64582C, kCanvas = 72, kTga = 0x40048, kPalette = kTga + 20,
                 kIndex = 0x4045C, kDate = 0x5045C, kSum = 0x50464;
constexpr uint32_t kMagic = 0x02A78E9A, kVersion = 3;
constexpr int kPlaces = 20, kPages = 10;

inline uint32_t Be32(const uint8_t *p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
inline uint16_t Be16(const uint8_t *p) { return uint16_t(p[0] << 8 | p[1]); }
inline void Put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; ++i)
    p[i] = uint8_t(v >> (24 - 8 * i));
}

// A place's sum as the game makes it (sub_82A57078).
inline uint32_t PlaceSum(const uint8_t *b) {
  uint32_t s = 0;
  for (size_t o : {0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 64, 68})
    s += Be32(b + o);
  for (size_t i = 56; i < 64; ++i)
    s += uint32_t(int32_t(int8_t(b[i])));
  for (size_t i = 0; i < 65536; ++i)
    s += Be32(b + kCanvas + 4 * i);
  const uint8_t *t = b + kTga;
  for (size_t i : {0, 1, 2, 7, 16, 17})
    s += t[i];
  for (size_t i : {3, 5, 8, 10, 12, 14, 18})
    s += Be16(t + i);
  for (size_t i = 0; i < 256; ++i)
    s += Be32(b + kPalette + 4 * i);
  for (size_t i = 0; i < 65536; ++i)
    s += b[kIndex + i];
  s += Be16(b + kDate);
  for (size_t i = 2; i < 8; ++i)
    s += b[kDate + i];
  return s;
}
inline bool PlaceOk(const uint8_t *b) { return PlaceSum(b) == Be32(b + kSum); }
inline bool PlaceUsed(const uint8_t *b) {
  return Be32(b) != 0 || std::any_of(b + kCanvas, b + kCanvas + 4 * 65536, [](uint8_t c) { return c != 0; });
}

// The .pt's last word.
inline uint32_t FileSum(const Bytes &pt) {
  uint32_t s = kMagic + kVersion;
  for (int k = 0; k < kPlaces; ++k)
    s += Be32(&pt[8 + size_t(k) * kPlace + kSum]);
  return s;
}
// The whole .pt as the game expects it: size, header, every place's sum, the last word.
inline bool FileOk(const Bytes &pt) {
  if (pt.size() != kFile || Be32(&pt[0]) != kMagic || Be32(&pt[4]) != kVersion)
    return false;
  for (int k = 0; k < kPlaces; ++k)
    if (!PlaceOk(&pt[8 + size_t(k) * kPlace]))
      return false;
  return Be32(&pt[kFile - 4]) == FileSum(pt);
}

inline void StampDate(uint8_t *b) {
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &now);
  const int year = tm.tm_year + 1900;
  uint8_t *d = b + kDate;
  d[0] = uint8_t(year >> 8), d[1] = uint8_t(year);
  d[2] = uint8_t(tm.tm_mon + 1), d[3] = uint8_t(tm.tm_mday), d[4] = uint8_t(tm.tm_hour), d[5] = uint8_t(tm.tm_min);
  d[6] = uint8_t(tm.tm_sec), d[7] = uint8_t(tm.tm_wday + 1);
}

// An empty place, as the game keeps one.
inline Bytes EmptyPlace() {
  Bytes b(kPlace, 0);
  Put32(&b[8], 3);
  b[56] = 1;
  StampDate(b.data());
  Put32(&b[kSum], PlaceSum(b.data()));
  return b;
}

// Reduce to at most 256 colours (median cut over A, R, G, B, weighted by pixel count): the palette and each pixel's index.
inline void Quantize(const std::vector<uint32_t> &argb, std::array<uint32_t, 256> &pal, std::vector<uint8_t> &idx) {
  std::map<uint32_t, uint32_t> count;
  for (uint32_t c : argb)
    ++count[c];
  struct C {
    uint32_t c, n;
  };
  std::vector<C> cs;
  cs.reserve(count.size());
  for (const auto &[c, n] : count)
    cs.push_back({c, n});
  auto ch = [](uint32_t c, int k) { return int(c >> (24 - 8 * k) & 0xFF); };  // (k 0 = A .. 3 = B)
  struct Box {
    size_t from, to;
  };
  std::vector<Box> boxes{{0, cs.size()}};
  while (boxes.size() < 256) {
    // The box with the widest channel (times its pixels' count, so big flat areas get colours too).
    int best = -1, best_k = 0;
    double best_score = 0;
    for (int i = 0; i < int(boxes.size()); ++i) {
      const Box &x = boxes[size_t(i)];
      if (x.to - x.from < 2)
        continue;
      uint64_t pixels = 0;
      for (int k = 0; k < 4; ++k) {
        int lo = 255, hi = 0;
        for (size_t j = x.from; j < x.to; ++j)
          lo = std::min(lo, ch(cs[j].c, k)), hi = std::max(hi, ch(cs[j].c, k));
        if (!pixels)
          for (size_t j = x.from; j < x.to; ++j)
            pixels += cs[j].n;
        const double score = double(hi - lo) * std::sqrt(double(pixels));
        if (hi > lo && score > best_score)
          best_score = score, best = i, best_k = k;
      }
    }
    if (best < 0)
      break;
    Box x = boxes[size_t(best)];
    std::sort(cs.begin() + ptrdiff_t(x.from), cs.begin() + ptrdiff_t(x.to),
              [&](const C &a, const C &b) { return ch(a.c, best_k) < ch(b.c, best_k); });
    uint64_t total = 0, half = 0;
    for (size_t j = x.from; j < x.to; ++j)
      total += cs[j].n;
    size_t cut = x.from + 1;
    for (size_t j = x.from; j < x.to - 1; ++j) {
      half += cs[j].n;
      cut = j + 1;
      if (half * 2 >= total)
        break;
    }
    boxes[size_t(best)] = {x.from, cut};
    boxes.push_back({cut, x.to});
  }
  pal.fill(0);
  std::map<uint32_t, uint8_t> of;
  for (size_t i = 0; i < boxes.size(); ++i) {
    double sum[4] = {}, n = 0;
    for (size_t j = boxes[i].from; j < boxes[i].to; ++j) {
      for (int k = 0; k < 4; ++k)
        sum[k] += double(ch(cs[j].c, k)) * cs[j].n;
      n += cs[j].n;
    }
    uint32_t c = 0;
    for (int k = 0; k < 4; ++k)
      c = c << 8 | uint32_t(n > 0 ? sum[k] / n + 0.5 : 0);
    pal[i] = c;
    for (size_t j = boxes[i].from; j < boxes[i].to; ++j)
      of[cs[j].c] = uint8_t(i);
  }
  idx.resize(argb.size());
  for (size_t i = 0; i < argb.size(); ++i)
    idx[i] = of[argb[i]];
}

// A picture as a place: fitted in 256 x 256 (centred, the rest transparent), the canvas in true colours, the TGA in
// 256 colours, dated and summed.
inline Bytes PlaceFrom(const svrfmt::Image &img) {
  Bytes b(kPlace, 0);
  if (img.w <= 0 || img.h <= 0)
    return {};
  // Fitted: halved first while far too big (bilinear alone would skip pixels), then to size.
  svrfmt::Image s = img;
  while (s.w >= 512 && s.h >= 512)
    s = svrfmt::Resize(s, s.w / 2, s.h / 2);
  const double k = std::min(256.0 / s.w, 256.0 / s.h);
  const int w = std::clamp(int(s.w * k + 0.5), 1, 256), h = std::clamp(int(s.h * k + 0.5), 1, 256);
  if (w != s.w || h != s.h)
    s = svrfmt::Resize(s, w, h);
  std::vector<uint32_t> argb(65536, 0);
  const int x0 = (256 - w) / 2, y0 = (256 - h) / 2;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t *p = &s.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
      argb[size_t(y + y0) * 256 + size_t(x + x0)] =
          p[3] ? uint32_t(p[3]) << 24 | uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2] : 0;
    }
  Put32(&b[0], 1);
  Put32(&b[4], 1);
  Put32(&b[8], 3);
  b[56] = 1;
  Put32(&b[64], 256);
  Put32(&b[68], 256);
  for (size_t i = 0; i < 65536; ++i)
    Put32(&b[kCanvas + 4 * i], argb[i]);
  // (the TGA header as the game wrote it, a place of the user's test save: colour-mapped, 256 x 32-bit, 256 x 256 x 8)
  static constexpr uint8_t kTgaHeader[20] = {0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x00,
                                             0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00};
  std::copy(std::begin(kTgaHeader), std::end(kTgaHeader), b.begin() + kTga);
  std::array<uint32_t, 256> pal;
  std::vector<uint8_t> idx;
  Quantize(argb, pal, idx);
  for (size_t i = 0; i < 256; ++i)
    Put32(&b[kPalette + 4 * i], pal[i]);
  std::copy(idx.begin(), idx.end(), b.begin() + kIndex);
  StampDate(b.data());
  Put32(&b[kSum], PlaceSum(b.data()));
  return b;
}

// A place's canvas as a picture (RGBA).
inline svrfmt::Image ImageOf(const uint8_t *b) {
  svrfmt::Image img;
  img.w = img.h = 256;
  img.rgba.resize(256 * 256 * 4);
  for (size_t i = 0; i < 65536; ++i) {
    const uint32_t c = Be32(b + kCanvas + 4 * i);
    img.rgba[i * 4 + 0] = uint8_t(c >> 16), img.rgba[i * 4 + 1] = uint8_t(c >> 8), img.rgba[i * 4 + 2] = uint8_t(c);
    img.rgba[i * 4 + 3] = uint8_t(c >> 24);
  }
  return img;
}

inline bool ReadFile(const fs::path &p, Bytes &out) {
  std::ifstream f(p, std::ios::binary);
  if (!f)
    return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}
// Written in a .tmp, then renamed over (never a half-written file).
inline bool WriteFile(const fs::path &p, const Bytes &b) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  fs::path tmp = p;
  tmp += ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f.write(reinterpret_cast<const char *>(b.data()), std::streamsize(b.size())))
      return false;
  }
  fs::rename(tmp, p, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return false;
  }
  Bytes back;
  return ReadFile(p, back) && back == b;
}

// One save's logos (`save` = ...\B13EBABEBABEBABE\54510890).
class Book {
 public:
  explicit Book(fs::path save) : save_(std::move(save)) {}

  fs::path PtFile() const { return save_ / "00000001" / "00PaintTool.pt" / "SaveData.Dat"; }
  fs::path PageFile(int page, int place) const {  // (page 2-10, place 0-19)
    char n[32];
    snprintf(n, sizeof(n), "p%02d_s%02d.bin", page, place + 1);
    return save_ / "paint" / n;
  }

  enum class State { kEmpty, kUsed, kDamaged };
  struct Place {
    State state = State::kEmpty;
    Bytes bytes;  // (kPlace bytes when used or damaged)
  };

  // A page's 20 places. Page 1: false if the .pt is missing or not as the game makes it (then nothing is written).
  bool Read(int page, std::array<Place, kPlaces> &out, std::string *why = nullptr) const {
    for (auto &p : out)
      p = {};
    if (page == 1) {
      Bytes pt;
      if (!ReadFile(PtFile(), pt)) {
        if (why)
          *why = "no 00PaintTool.pt (open the game's Paint Tool once and save)";
        return false;
      }
      if (!FileOk(pt)) {
        if (why)
          *why = "00PaintTool.pt doesn't look as the game makes it";
        return false;
      }
      for (int k = 0; k < kPlaces; ++k) {
        const uint8_t *b = &pt[8 + size_t(k) * kPlace];
        if (PlaceUsed(b))
          out[size_t(k)] = {State::kUsed, Bytes(b, b + kPlace)};
      }
      return true;
    }
    std::error_code ec;
    for (int k = 0; k < kPlaces; ++k) {
      const fs::path f = PageFile(page, k);
      if (!fs::exists(f, ec))
        continue;
      Place &p = out[size_t(k)];
      p.state = State::kDamaged;
      if (ReadFile(f, p.bytes) && p.bytes.size() == kPlace && PlaceOk(p.bytes.data()))
        p.state = State::kUsed;
    }
    return true;
  }

  // A place written (`place` empty: emptied). Page 1: the .pt checked before and after, its last word made again.
  bool Write(int page, int place, const Bytes &bytes, std::string *why = nullptr) const {
    auto fail = [&](const char *w) {
      if (why)
        *why = w;
      return false;
    };
    if (!bytes.empty() && (bytes.size() != kPlace || !PlaceOk(bytes.data())))
      return fail("the logo isn't right (its sum)");
    if (page == 1) {
      Bytes pt;
      if (!ReadFile(PtFile(), pt) || !FileOk(pt))
        return fail("00PaintTool.pt doesn't look as the game makes it: nothing changed");
      const Bytes put = bytes.empty() ? EmptyPlace() : bytes;
      std::copy(put.begin(), put.end(), pt.begin() + ptrdiff_t(8 + size_t(place) * kPlace));
      Put32(&pt[kFile - 4], FileSum(pt));
      if (!FileOk(pt))
        return fail("the new 00PaintTool.pt doesn't check: nothing changed");
      return WriteFile(PtFile(), pt) || fail("couldn't write 00PaintTool.pt");
    }
    const fs::path f = PageFile(page, place);
    if (bytes.empty()) {
      std::error_code ec;
      fs::remove(f, ec);
      return !fs::exists(f, ec) || fail("couldn't remove the file");
    }
    return WriteFile(f, bytes) || fail("couldn't write the file");
  }

 private:
  fs::path save_;
};

}  // namespace logos
