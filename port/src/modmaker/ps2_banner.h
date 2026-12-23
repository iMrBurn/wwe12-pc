#pragma once

// The banner of a PS2 arena (ps2_arena.h) on WWE '12's arena select screen, 256 x 128, from the player's own disc: each
// of the ten games holds its shows' logos, and most a photo or a poster of each arena:
//  - SvR 2007 / 2008: ready-made posters (GM_MODE.PAC GMMD/Hnnn, 256 x 128); 2011: its arena select's banners
//    (MATCH.PAC MASI); 2010: its VS screens' backgrounds (MATCH.PAC MnnI);
//  - HCTP, 2004, 2006, 2009: the photo of the arena select or of the season, darker, under the show's logo;
//  - JBI, SYM: the logo on a plain background of its colour (no arena photo on these discs).
// No picture for a stage: its name written.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "ps2_arena.h"

namespace ps2_banner {

using Bytes = std::vector<uint8_t>;
using svrfmt::Image;

namespace detail {

using namespace ps2_star::detail;

// "FILE>TAG/NAME[/id...][:texture]"; a leading '*': a logo on black (its black seen through).
struct Row {
  int stage;
  const char *back;  // the picture behind ("" = plain), or the whole banner when logo is ""
  const char *logo;  // "" = none, "=" = the show's name written
};

inline std::vector<Row> Rows(uint32_t title) {
#define GMMD "PAC/MENU/GM_MODE.PAC>GMMD/"
#define PPVT "PAC/MENU/MENU.PAC>PPVT/"
#define CPPV "PAC/EVT.PAC>EVTD/CPPV/"
#define JPPV "EDIT.PAC>STME/PPV/"
#define E2D "PAC/ENTR2D.PAC>"
#define MNAR "PAC/MENU.PAC>MENU/MNAR/0/"
#define STGI "PAC/MENU.PAC>MENU/STGI/0/"
#define SEAS "*PAC/SEASON.PAC>CSDT/PPVL/"
#define STTX "PAC/MENU.PAC>MENU/STTX/0/"
#define SEAM "PAC/MENU.PAC>SEAM/LG"
#define PHO9 "PAC/MENU/SCRLAY.PAC>SCRL/LSSE/7001:arena_"
#define LOG9 "PAC/MENU/MENU.PAC>MENU/CRMI/7001:PPV_"
#define VS "PAC/MENU/MATCH.PAC>MENU/M"
#define LOG10 "PAC/MENU/MENU.PAC>MENU/RSCI/7001:PPV_"
#define SEL11 "PAC/MENU/MATCH.PAC>MENU/MASI/7001:arena_"
  switch (title) {
  case 0x50320001:
    return {{0, "", JPPV "1"}, {1, "", JPPV "2"}, {2, "", JPPV "14"}, {20, "", JPPV "1"}};
  case 0x50320002:
    return {{0, "", CPPV "0"},   {1, "", CPPV "1"},   {2, "", CPPV "2"},   {3, "", CPPV "9"},  {4, "", CPPV "10"},
            {5, "", CPPV "11"},  {6, "", CPPV "12"},  {7, "", CPPV "13"},  {8, "", CPPV "14"}, {9, "", CPPV "8"},
            {10, "", CPPV "8"},  {11, "", CPPV "4"},  {12, "", CPPV "5"},  {13, "", CPPV "6"}, {14, "", CPPV "7"},
            {15, "", CPPV "3"},  {16, "", CPPV "15"}, {17, "", CPPV "16"}};
  case 0x50320003:
    return {{0, MNAR "0", "="},
            {1, MNAR "1", "="},
            {4, MNAR "2", E2D "ET2D/ARAW/0/7"},
            {5, MNAR "3", E2D "ET2D/ARAW/0/7"},
            {8, MNAR "4", E2D "ET2D/AVEL/0/4"},
            {9, MNAR "5", E2D "ET2D/AHET/0/28"},
            {10, E2D "CS2D/ASUM/0/0", E2D "CS2D/ASUM/0/1"},
            {11, E2D "CS2D/AUNF/0/0", E2D "CS2D/AUNF/0/1"},
            {12, E2D "CS2D/ANOM/0/0", E2D "CS2D/ANOM/0/1"},
            {13, E2D "CS2D/ASUR/0/0", E2D "CS2D/ASUR/0/1"},
            {14, E2D "CS2D/AARM/0/0", E2D "CS2D/AARM/0/1"},
            {15, E2D "CS2D/AROY/0/0", E2D "CS2D/AROY/0/1"},
            {16, E2D "CS2D/ANOW/0/0", E2D "CS2D/ANOW/0/1"},
            {17, E2D "CS2D/AWMN/0/0", E2D "CS2D/AWMN/0/1"},
            {18, E2D "CS2D/ABAC/0/0", E2D "CS2D/ABAC/0/1"},
            {19, E2D "CS2D/AJUD/0/0", E2D "CS2D/AJUD/0/1"},
            {21, E2D "CS2D/AVEN/0/0", E2D "CS2D/AVEN/0/1"},
            {22, MNAR "18", "="},
            {23, MNAR "19", E2D "ET2D/AINS/0/1"},
            {24, E2D "CS2D/ABAD/0/0", E2D "CS2D/ABAD/0/1"}};
  case 0x50320004:
    return {{0, STGI "0", "PAC/MENU.PAC>MENU/PPVL/0/1"},
            {1, STGI "1", SEAS "0/0"},
            {2, STGI "2", "PAC/MENU.PAC>MENU/PPVL/0/3"},
            {3, STGI "3", SEAS "0/0"},
            {4, STGI "4", SEAS "11/0"},
            {5, STGI "5", SEAS "12/0"},
            {6, STGI "6", SEAS "13/0"},
            {7, STGI "7", SEAS "14/0"},
            {8, STGI "8", SEAS "15/0"},
            {9, STGI "9", SEAS "4/0"},
            {10, STGI "10", SEAS "5/0"},
            {11, STGI "11", SEAS "6/0"},
            {12, STGI "12", SEAS "7/0"},
            {13, STGI "13", SEAS "8/0"},
            {14, STGI "14", SEAS "10/0"},
            {15, STGI "15", SEAS "9/0"}};
  case 0x50320005:
    return {{0, STTX "0", SEAM "00/0/0"},   {1, STTX "1", SEAM "01/0/0"},   {2, STTX "2", SEAM "02/0/0"},
            {3, STTX "1", SEAM "01/0/0"},   {4, STTX "4", SEAM "04/0/0"},   {5, STTX "5", SEAM "05/0/0"},
            {6, STTX "6", SEAM "06/0/0"},   {7, STTX "7", SEAM "07/0/0"},   {8, STTX "8", SEAM "08/0/0"},
            {9, STTX "9", SEAM "09/0/0"},   {10, STTX "10", SEAM "10/0/0"}, {11, STTX "11", SEAM "11/0/0"},
            {12, STTX "12", SEAM "12/0/0"}, {13, STTX "13", SEAM "13/0/0"}, {14, STTX "14", SEAM "14/0/0"},
            {15, STTX "15", SEAM "15/0/0"}, {16, STTX "16", SEAM "16/0/0"}, {17, STTX "17", SEAM "17/0/0"},
            {18, STTX "18", SEAM "18/0/0"}, {20, STTX "16", SEAM "16/0/0"}};
  case 0x50320006:
    return {{0, GMMD "H037", ""},  {1, GMMD "H035", ""},  {2, PPVT "BG17/0", ""}, {3, PPVT "BG03/0", ""},
            {4, GMMD "H004", ""},  {5, GMMD "H005", ""},  {6, GMMD "H014", ""},   {7, GMMD "H003", ""},
            {8, GMMD "H006", ""},  {9, GMMD "H002", ""},  {10, GMMD "H008", ""},  {11, GMMD "H001", ""},
            {12, GMMD "H009", ""}, {13, GMMD "H010", ""}, {14, GMMD "H011", ""},  {15, GMMD "H012", ""},
            {16, GMMD "H007", ""}, {17, PPVT "BG02/0", ""}, {18, GMMD "H013", ""}, {19, PPVT "BG11/0", ""}};
  case 0x50320007:
    return {{0, GMMD "H065", ""},  {1, GMMD "H063", ""},  {2, GMMD "H067", ""},
            {3, "PAC/MENU/MENU.PAC>MENU/STTX/0/3", "PAC/MENU/MENU.PAC>MENU/GMCO/7001:logo_heat"},
            {4, GMMD "H013", ""},  {5, GMMD "H014", ""},  {6, GMMD "H012", ""},   {7, GMMD "H004", ""},
            {8, GMMD "H015", ""},  {9, GMMD "H003", ""},  {10, GMMD "H006", ""},  {11, GMMD "H002", ""},
            {12, GMMD "H007", ""}, {13, GMMD "H008", ""}, {14, GMMD "H009", ""},  {15, GMMD "H010", ""},
            {16, GMMD "H005", ""}, {17, GMMD "H016", ""}, {18, GMMD "H017", ""},  {19, GMMD "H011", ""}};
  case 0x50320008:
    return {{0, PHO9 "smack", LOG9 "smackdown"},
            {1, PHO9 "raw", LOG9 "raw"},
            {2, PHO9 "ecw", LOG9 "ECW"},
            {3, PHO9 "troop", "PAC/MENU/MENU.PAC>MENU/SCMI/7001:PPV_troop"},
            {4, PHO9 "summer", LOG9 "summerslam"},
            {5, PHO9 "unfor", LOG9 "unforgiven"},
            {6, PHO9 "nomercy", LOG9 "nomercy"},
            {7, PHO9 "survive", LOG9 "survivor"},
            {8, PHO9 "armage", LOG9 "armageddon"},
            {9, PHO9 "rumble", LOG9 "royalrumble"},
            {10, PHO9 "noway", LOG9 "nowayout"},
            {11, PHO9 "WM24", LOG9 "WM24"},
            {12, PHO9 "backlash", LOG9 "backlash"},
            {13, PHO9 "judge", LOG9 "judgmentday"},
            {14, PHO9 "ven", "="},
            {15, PHO9 "GAB", LOG9 "GAB"},
            {16, PHO9 "SNME", ""},
            {17, PHO9 "ONS", LOG9 "ONS"},
            {18, PHO9 "cybers", LOG9 "cyber"}};
  case 0x50320009:
    return {{0, VS "00I/7001:mh_sd_bg", LOG10 "sd"},      {1, VS "01I/7001:mh_raw_bg", LOG10 "raw"},
            {2, VS "02I/7001:mh_ecw_bg", LOG10 "ECW"},    {4, VS "04I/7001:mh_ss_bg", LOG10 "summer"},
            {5, VS "05I/7001:mh_unf_bg", LOG10 "unfor"},  {6, VS "06I/7001:mh_nom_bg", ""},
            {7, VS "07I/7001:mh_sur_bg", ""},             {8, VS "08I/7001:mh_aru_bg", LOG10 "armage"},
            {9, VS "09I/7001:mh_roy_bg01", ""},           {10, VS "10I/7001:mh_now_bg", ""},
            {11, VS "11I/7001:mh_wes_bg", ""},            {12, VS "12I/7001:mh_bac_bg", LOG10 "back"},
            {13, VS "13I/7001:mh_jud_bg", ""},            {14, VS "14I/7001:mh_NofC_bg", LOG10 "NoC"},
            {15, VS "15I/7001:mh_GAB_bg", LOG10 "GAB"},   {18, VS "18I/7001:mh_CS_bg", ""}};
  case 0x5032000A:
    return {{0, SEL11 "SD", ""},    {1, SEL11 "RAW", ""},   {2, SEL11 "ECW", ""},     {3, SEL11 "ttt", ""},
            {4, SEL11 "slam", ""},  {5, SEL11 "BP", ""},    {6, SEL11 "HinC", ""},    {7, SEL11 "Series", ""},
            {8, SEL11 "TLC", ""},   {9, SEL11 "RR", ""},    {10, SEL11 "EC", ""},     {11, SEL11 "WM26", ""},
            {13, SEL11 "Judg", ""}, {14, SEL11 "NoC", ""},  {15, SEL11 "BASH", ""},   {16, SEL11 "EXT", ""},
            {18, SEL11 "BR", ""}};
  }
#undef GMMD
#undef PPVT
#undef CPPV
#undef JPPV
#undef E2D
#undef MNAR
#undef STGI
#undef SEAS
#undef STTX
#undef SEAM
#undef PHO9
#undef LOG9
#undef VS
#undef LOG10
#undef SEL11
  return {};
}

inline std::string Trim(std::string s) {
  while (!s.empty() && s.back() == ' ')
    s.pop_back();
  return s;
}

// A named entry of a PS2 archive (DPAC / DPK8), unpacked.
inline Bytes Entry(const disc::GameDisc &d, const std::string &file, const std::string &tag, const std::string &name) {
  Bytes h, b;
  if (d.SizeOf(file) < 0x4000 || !d.ReadPart(file, 0, 0x4000, h) || h.size() < 0x4000)
    return {};
  const bool k8 = !std::memcmp(h.data(), "DPK8", 4);
  if (!k8 && std::memcmp(h.data(), "DPAC", 4))
    return {};
  for (size_t off = 0x800; off + 8 <= 0x4000 && U32(h, off);) {
    const uint16_t n = U16(h, off + 4);
    if (!k8 && (n & 0x8000)) {  // (numbered entries: no picture of ours there)
      off += 8 + 4 * size_t(n & 0x7FFF);
      continue;
    }
    const uint32_t words = k8 ? U32(h, off + 4) & 0x3FFF : n;
    const size_t es = k8 && (U32(h, off + 4) & 0x4000) ? 12 : 8, cnt = es == 12 ? words / 3 : words / 2;
    if (Trim(CStr(h, off, 4)) == tag)
      for (size_t i = 0; i < cnt; ++i) {
        const size_t p = off + 8 + es * i;
        if (p + es > h.size())
          return {};
        if (Trim(CStr(h, p, es - 4)) != name)
          continue;
        if (!d.ReadPart(file, 0x4000 + uint64_t(U16(h, p + es - 4)) * 0x800, uint32_t(U16(h, p + es - 2)) * 0x100, b))
          return {};
        return b;
      }
    off += 8 + es * cnt;
  }
  return {};
}

inline bool Decode(const Bytes &b, size_t size, Image &img) {
  if (b.size() < 16)
    return false;
  return std::memcmp(b.data(), "TIM2", 4) ? ps2_star::Rtx3(b, size, img) : ps2_star::Tim2(b, img);
}

inline bool Load(const disc::GameDisc &d, const std::string &path, Image &out) {
  const size_t gt = path.find('>');
  if (gt == std::string::npos)
    return false;
  std::string inner = path.substr(gt + 1), tex;
  if (const size_t c = inner.find(':'); c != std::string::npos) {
    tex = inner.substr(c + 1);
    inner.resize(c);
  }
  std::vector<std::string> parts;
  for (size_t at = 0; at <= inner.size();) {
    const size_t e = std::min(inner.find('/', at), inner.size());
    parts.push_back(inner.substr(at, e - at));
    at = e + 1;
  }
  if (parts.size() < 2)
    return false;
  Bytes b = Entry(d, path.substr(0, gt), parts[0], parts[1]);
  const auto unpack = [](Bytes &x) {
    Bytes u;
    if (svrfmt::IsBpe(x) && svrfmt::BpeDecode(x, u))
      x = std::move(u);
  };
  unpack(b);
  for (size_t i = 2; i < parts.size(); ++i) {
    auto kids = Pac(b);
    const auto it = kids.find(uint16_t(atoi(parts[i].c_str())));
    if (it == kids.end())
      return false;
    b = std::move(it->second);
    unpack(b);
  }
  if (tex.empty())
    return Decode(b, 0, out);
  const uint32_t n = std::min<uint32_t>(U32(b, 0), 1024);
  for (uint32_t i = 0; i < n; ++i) {
    const size_t e = 0x10 + 0x20 * size_t(i);
    if (e + 0x20 > b.size())
      break;
    const uint32_t size = U32(b, e + 20), off = U32(b, e + 24);
    if (CStr(b, e, 16) != tex || off >= b.size())
      continue;
    return Decode(Bytes(b.begin() + off, b.begin() + std::ptrdiff_t(std::min<size_t>(b.size(), size_t(off) + size + 0x40))),
                  size, out);
  }
  return false;
}

inline Image Crop(const Image &m, int x, int y, int w, int h) {
  Image o{w, h, std::vector<uint8_t>(size_t(w) * h * 4)};
  for (int r = 0; r < h; ++r)
    std::memcpy(&o.rgba[size_t(r) * w * 4], &m.rgba[(size_t(y + r) * m.w + x) * 4], size_t(w) * 4);
  return o;
}

// The picture as the whole banner: a square one's 2:1 band a little above its middle (its show's sign),
// inside its frame.
inline Image Cover(const Image &m, bool framed) {
  const int in = framed ? std::max(1, m.w * 6 / 128) : 0, w = m.w - 2 * in, h = m.h - 2 * in;
  int cw = w, ch = w / 2;
  if (ch > h)
    ch = h, cw = h * 2;
  return svrfmt::Resize(Crop(m, in + (w - cw) / 2, in + (h - ch) / 3, cw, ch), 256, 128);
}

// The show's name, white on see-through (GDI's text on black, its light the alpha).
inline Image Text(const std::string &name) {
  const int w = 480, h = 200;
  Image o;
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = w;
  bi.bmiHeader.biHeight = -h;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void *bits = nullptr;
  HDC dc = CreateCompatibleDC(nullptr);
  HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
  if (bmp && bits) {
    const HGDIOBJ old_bmp = SelectObject(dc, bmp);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    for (int size = 96; size >= 28; size -= 8) {
      const HFONT font = CreateFontA(-size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                     CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Impact");
      const HGDIOBJ old_font = SelectObject(dc, font);
      RECT r{0, 0, w, h};
      DrawTextA(dc, name.c_str(), -1, &r, DT_CENTER | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
      const bool fits = r.right <= w && r.bottom <= h;
      if (fits || size - 8 < 28) {
        RECT all{0, 0, w, h};
        DrawTextA(dc, name.c_str(), -1, &all, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        size = 0;
      }
      SelectObject(dc, old_font);
      DeleteObject(font);
    }
    GdiFlush();
    o = Image{w, h, std::vector<uint8_t>(size_t(w) * h * 4, 255)};
    for (size_t i = 0; i < size_t(w) * h; ++i)
      o.rgba[i * 4 + 3] = static_cast<const uint8_t *>(bits)[i * 4 + 1];
    SelectObject(dc, old_bmp);
  }
  if (bmp)
    DeleteObject(bmp);
  if (dc)
    DeleteDC(dc);
  return o;
}

// The logo without its empty edges (empty: nothing in it).
inline Image Trimmed(const Image &logo) {
  int x0 = logo.w, y0 = logo.h, x1 = -1, y1 = -1;
  for (int y = 0; y < logo.h; ++y)
    for (int x = 0; x < logo.w; ++x)
      if (logo.rgba[(size_t(y) * logo.w + x) * 4 + 3] > 24)
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
  return x1 < x0 || y1 < y0 ? Image() : Crop(logo, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

// The logo without its empty edges, as large as it fits in 212 x 100, on the banner's middle, over a soft shadow.
inline void Put(Image &b, const Image &logo) {
  Image l = Trimmed(logo);
  if (l.w <= 0)
    return;
  // (its colour times its alpha while it is resized: no dark or light edge from the see-through pixels)
  for (size_t i = 0; i < l.rgba.size(); i += 4)
    for (int c = 0; c < 3; ++c)
      l.rgba[i + c] = uint8_t(l.rgba[i + c] * l.rgba[i + 3] / 255);
  const float k = std::min(212.0f / l.w, 100.0f / l.h);
  const int w = std::max(1, int(l.w * k)), h = std::max(1, int(l.h * k));
  l = svrfmt::Resize(l, w, h);
  const int ox = (256 - w) / 2, oy = (128 - h) / 2;
  for (int pass = 0; pass < 2; ++pass)
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const int px = ox + x + (pass ? 0 : 2), py = oy + y + (pass ? 0 : 2);
        if (px < 0 || py < 0 || px >= 256 || py >= 128)
          continue;
        const uint8_t *s = &l.rgba[(size_t(y) * w + x) * 4];
        uint8_t *t = &b.rgba[(size_t(py) * 256 + px) * 4];
        const int a = pass ? s[3] : s[3] * 3 / 5;
        for (int c = 0; c < 3; ++c)
          t[c] = uint8_t(std::min(255, (pass ? s[c] : 0) + t[c] * (255 - a) / 255));
      }
}

// A plain background in the logo's own colour, lighter in the middle.
inline Image Plain(const Image &logo) {
  double c[3] = {}, n = 0;
  for (size_t i = 0; i + 3 < logo.rgba.size(); i += 4) {
    const int hi = std::max({logo.rgba[i], logo.rgba[i + 1], logo.rgba[i + 2]}),
              lo = std::min({logo.rgba[i], logo.rgba[i + 1], logo.rgba[i + 2]});
    const double q = double(hi - lo) * logo.rgba[i + 3];  // (its coloured parts, not its white and black)
    for (int k = 0; k < 3; ++k)
      c[k] += logo.rgba[i + k] * q;
    n += q;
  }
  const double top = std::max({c[0], c[1], c[2], 1.0});
  Image o{256, 128, std::vector<uint8_t>(256 * 128 * 4, 255)};
  for (int y = 0; y < 128; ++y)
    for (int x = 0; x < 256; ++x) {
      const double dx = (x - 128) / 128.0, dy = (y - 64) / 64.0, r = std::min(1.0, (dx * dx + dy * dy) / 1.6);
      for (int k = 0; k < 3; ++k)
        o.rgba[(size_t(y) * 256 + x) * 4 + k] = uint8_t(12 + (n > 0 ? c[k] / top : 0.6) * 95 * (1 - r));
    }
  return o;
}

}  // namespace detail

// What a banner was made of (ps2_look.h): its logo or its name written, see-through round it; empty for a poster.
struct Pieces {
  Image logo;
};

// The banner of the disc's arena `stage`; `name`: its show, written when the disc has no logo of it. False: no picture
// of it on the disc and no text either.
inline bool Make(const disc::GameDisc &d, uint32_t title, int stage, std::string name, Image &out,
                 Pieces *pieces = nullptr) {
  using namespace detail;
  Row row{stage, "", "="};
  for (const auto &r : Rows(title))
    if (r.stage == stage)
      row = r;
  Image back, logo;
  const bool has_back = *row.back && Load(d, row.back, back) && back.w >= 64 && back.h >= 32;
  if (has_back && !*row.logo) {
    out = Cover(back, std::strstr(row.back, "LSSE") != nullptr);
    return true;
  }
  const bool on_black = row.logo[0] == '*';
  bool has_logo = *row.logo && row.logo[0] != '=' && Load(d, row.logo + (on_black ? 1 : 0), logo);
  if (has_logo && on_black)
    for (size_t i = 0; i + 3 < logo.rgba.size(); i += 4) {
      const int hi = std::max({logo.rgba[i], logo.rgba[i + 1], logo.rgba[i + 2]});
      logo.rgba[i + 3] = uint8_t(std::min(255, std::max(0, hi - 6) * 4));
    }
  if (!has_logo) {
    if (name.size() > 2 && name[name.size() - 2] == ' ' && (name.back() == 'A' || name.back() == 'B'))
      name.resize(name.size() - 2);  // ("SmackDown! A": the game's first set of it)
    logo = Text(name);
    if (logo.rgba.empty())
      return false;
  }
  if (has_back) {
    out = Cover(back, std::strstr(row.back, "LSSE") != nullptr);
    for (size_t i = 0; i < out.rgba.size(); i += 4)
      for (int c = 0; c < 3; ++c)
        out.rgba[i + c] = uint8_t(out.rgba[i + c] * 55 / 100);
  } else {
    out = Plain(logo);
  }
  Put(out, logo);
  if (pieces)
    pieces->logo = logo;
  return true;
}

}  // namespace ps2_banner
