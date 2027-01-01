// Mod Maker: a superstar of WWE 2K19 (the player's own PC copy, a folder; MY GAME DISCS), for New superstar: its model,
// pictures and portrait read in place, made into fbx_star's Source (posed, sized and lightened on the WWE '12 base as
// an FBX's is). docs/etude_2k19_mod_maker.md. What is made from it is for the player's own use (private=1).
//
// pac\ch\chNNNAB.pac ("_p10", "_p30": its updates'): superstar NNN, attire A, B = 2 in the ring, 4 with its entrance's
// clothes. HSPC of one SHDC, both little-endian; children "OODL" (Oodle Kraken, read by ooz) or as they are:
//   0      the model: JBOY, big-endian, WWE '12's own records (svrfmt::JboyRead)
//   10005  the hair, 20002 the eyelashes: JBOY too, on the same skeleton's names
//   10, 12 the normal and colour pictures, a bundle of DDS; or none and
//   20     "OneTexBin": the pictures' places, {u32 child id, u32 0, "YCTM"... +32 file "NNNAB", +64 name}: they are
//          children of pac\ch\txNNNAB.pac
//   202    the muscles (not read: see Source::loose)
// A mesh's palette is empty: its weights' slots (u16 big-endian when the record's +0xA4 has the bit 0x80, else one
// byte) go through one table for the whole model, {u32 count, u32 pointer} at the file's +0x54 pointer.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dlc.h"
#include "fbx_star.h"
#include "svrfmt/jboy.h"
#include "svrfmt/texture.h"
#include "third_party/ooz/ooz.h"

namespace twok19 {

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kTitle = 0x50430019;  // (our id for it, game_discs.h)

namespace detail {

inline uint32_t Le(const Bytes &d, size_t o) {
  uint32_t v = 0;
  if (o + 4 <= d.size())
    memcpy(&v, &d[o], 4);
  return v;
}
inline float LeF(const Bytes &d, size_t o) {
  float v = 0;
  if (o + 4 <= d.size())
    memcpy(&v, &d[o], 4);
  return v;
}
inline uint32_t Be(const Bytes &d, size_t o) {
  return o + 4 <= d.size() ? uint32_t(d[o]) << 24 | uint32_t(d[o + 1]) << 16 | uint32_t(d[o + 2]) << 8 | d[o + 3] : 0;
}
inline std::string Str(const Bytes &d, size_t o, size_t n) {
  std::string s;
  for (size_t i = o; i < o + n && i < d.size() && d[i]; ++i)
    s += char(d[i]);
  return s;
}

inline bool ReadPart(std::ifstream &f, uint64_t at, size_t n, Bytes &out) {
  out.assign(n, 0);
  f.clear();
  f.seekg(std::streamoff(at));
  f.read(reinterpret_cast<char *>(out.data()), std::streamsize(n));
  return f.gcount() == std::streamsize(n);
}

// A child as the game reads it.
inline Bytes Unpack(const Bytes &d, size_t at, size_t n) {
  if (at > d.size() || n > d.size() - at)
    return {};
  if (n < 24 || memcmp(&d[at], "OODL", 4) != 0)
    return Bytes(d.begin() + std::ptrdiff_t(at), d.begin() + std::ptrdiff_t(at + n));
  const size_t raw = Le(d, at + 16), packed = Le(d, at + 20);
  Bytes out;
  if (!raw || raw > (256u << 20) || packed > n - 24)
    return out;
  out.resize(raw);
  if (!ooz_decompress(&d[at + 24], packed, out.data(), raw))
    out.clear();
  return out;
}

}  // namespace detail

// A .pac's children, unpacked when asked for.
class Pac {
 public:
  bool Open(const fs::path &p) {
    d_.clear();
    at_.clear();
    std::ifstream f(p, std::ios::binary);
    if (!f)
      return false;
    d_.assign(std::istreambuf_iterator<char>(f), {});
    size_t sh = 0;
    for (size_t o = 0x800; o + 0x40 <= d_.size() && !sh; o += 0x800)
      if (memcmp(&d_[o], "SHDC", 4) == 0)
        sh = o;
    if (!sh)
      return false;
    const size_t table = sh + size_t(detail::Le(d_, sh + 0x1C)) * detail::Le(d_, sh + 0x0C), n = detail::Le(d_, sh + 0x38);
    if (n > 0x10000 || table + 16 * n > d_.size())
      return false;
    for (size_t k = 0; k < n; ++k) {
      const size_t e = table + 16 * k;
      at_[detail::Le(d_, e)] = {sh + detail::Le(d_, e + 4), detail::Le(d_, e + 8)};
    }
    return true;
  }
  std::vector<uint32_t> Ids() const {
    std::vector<uint32_t> v;
    for (const auto &[id, p] : at_)
      v.push_back(id);
    return v;
  }
  bool Has(uint32_t id) const { return at_.count(id) > 0; }
  Bytes Get(uint32_t id) const {
    const auto it = at_.find(id);
    return it == at_.end() ? Bytes() : detail::Unpack(d_, it->second.first, it->second.second);
  }

 private:
  Bytes d_;
  std::map<uint32_t, std::pair<size_t, size_t>> at_;
};

struct Attire {
  std::string number;  // "10102"
  fs::path file;
  bool entrance = false;  // with its entrance's clothes
  int index = 0;          // its attire, from 0
};
struct Superstar {
  int number = 0;
  std::string name;
  std::vector<Attire> attires;
  uint64_t face_at = 0;  // its portrait's SHDC in the file below
  fs::path face_file;
};

// The superstars with a model and a portrait (the portraits carry their names, "0101_stone_cold_steve_austin_97.dds"),
// by name.
inline std::vector<Superstar> Roster(const fs::path &game) {
  std::map<int, Superstar> by;
  std::error_code ec;
  for (fs::directory_iterator it(game / "pac" / "ch", ec), end; !ec && it != end; it.increment(ec)) {
    std::string n = it->path().filename().string();
    for (auto &c : n)
      c = char(tolower(uint8_t(c)));
    if (n.size() < 11 || n.compare(0, 2, "ch") != 0 || n.compare(n.size() - 4, 4, ".pac") != 0 ||
        !std::all_of(n.begin() + 2, n.begin() + 7, [](char c) { return c >= '0' && c <= '9'; }) ||
        (n[7] != '.' && n[7] != '_') || (n[6] != '2' && n[6] != '4'))
      continue;
    Attire a;
    a.number = n.substr(2, 5);
    a.file = it->path();
    a.entrance = n[6] == '4';
    a.index = n[5] - '0';
    by[atoi(n.substr(2, 3).c_str())].attires.push_back(a);
  }
  const fs::path faces = game / "pac" / "menu" / "win" / "Assets" / "wwe19_singleread" / "texture" / "ssface";
  for (const char *p : {"ltag_typea_win.pac", "ltag_typea_p10_win.pac", "ltag_typea_p20_win.pac", "ltag_typea_p30_win.pac"}) {
    std::ifstream f(faces / p, std::ios::binary);
    if (!f)
      continue;
    f.seekg(0, std::ios::end);
    const uint64_t size = uint64_t(f.tellg());
    Bytes h;
    for (uint64_t at = 0x800; at + 0x100 <= size; at += 0x800) {
      if (!detail::ReadPart(f, at, 0x100, h) || memcmp(h.data(), "SHDC", 4) != 0)
        continue;
      const size_t table = size_t(detail::Le(h, 0x1C)) * detail::Le(h, 0x0C);
      if (table + 16 > h.size() || detail::Le(h, table) != 0)
        continue;
      const size_t to = detail::Le(h, table + 4), n = detail::Le(h, table + 8);
      Bytes t;
      if (n < 8 || n > 128 || !detail::ReadPart(f, at + to, n, t))
        continue;
      std::string name = detail::Str(t, 0, n);
      // (its name after four digits; six: a second look, a manager's)
      if (name.size() < 6 || name[4] != '_' || !std::all_of(name.begin(), name.begin() + 4, [](char c) { return c >= '0' && c <= '9'; }))
        continue;
      const auto it = by.find(atoi(name.substr(0, 4).c_str()));
      if (it == by.end())
        continue;
      name = name.substr(5, name.find('.') - 5);
      bool start = true;
      for (auto &c : name) {
        if (c == '_')
          c = ' ';
        if (start)
          c = char(toupper(uint8_t(c)));
        start = c == ' ';
      }
      if (name.size() > 3 && isdigit(uint8_t(name.back())) && isdigit(uint8_t(name[name.size() - 2])) &&
          name[name.size() - 3] == ' ')
        name.insert(name.size() - 2, "'");  // (the year: "Batista '10")
      it->second.name = name;
      it->second.face_at = at;
      it->second.face_file = faces / p;
    }
  }
  std::vector<Superstar> out;
  for (auto &[n, s] : by) {
    if (s.name.empty() || s.attires.empty())
      continue;
    s.number = n;
    std::sort(s.attires.begin(), s.attires.end(), [](const Attire &a, const Attire &b) {
      return std::make_pair(a.entrance, a.index) < std::make_pair(b.entrance, b.index);
    });
    out.push_back(std::move(s));
  }
  std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.name < b.name; });
  return out;
}

// A name without its year ("Batista '10", "Kane 2012"): to find the superstar in WWE '12, and for the new one.
inline std::string PlainName(std::string n) {
  const size_t sp = n.rfind(' ');
  if (sp != std::string::npos && sp > 0) {
    const std::string y = n.substr(sp + 1);
    const bool two = y.size() == 3 && y[0] == '\'', four = y.size() == 4 && (y.compare(0, 2, "20") == 0 || y.compare(0, 2, "19") == 0);
    if ((two || four) && std::all_of(y.begin() + (two ? 1 : 0), y.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
      n.resize(sp);
  }
  return n;
}

// ---- The portrait: 1024 x 1024 BC7, head to trunks.

// A BC7 DDS (one picture) decoded by the graphics card, as the launcher's device is at hand.
inline bool Bc7(ID3D11Device *device, const Bytes &dds, svrfmt::Image &out) {
  using Microsoft::WRL::ComPtr;
  if (!device || dds.size() < 148 || memcmp(dds.data(), "DDS ", 4) != 0 || memcmp(&dds[84], "DX10", 4) != 0)
    return false;
  const uint32_t h = detail::Le(dds, 12), w = detail::Le(dds, 16), format = detail::Le(dds, 128);
  if (!w || !h || w > 4096 || h > 4096 || w % 4 || h % 4 || (format != 98 && format != 99) ||
      dds.size() < 148 + size_t(w) * h)
    return false;
  ComPtr<ID3D11DeviceContext> ctx;
  device->GetImmediateContext(&ctx);
  D3D11_TEXTURE2D_DESC td{};
  td.Width = w, td.Height = h, td.MipLevels = td.ArraySize = 1, td.SampleDesc.Count = 1;
  td.Format = DXGI_FORMAT_BC7_UNORM;
  td.Usage = D3D11_USAGE_IMMUTABLE;
  td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA init{&dds[148], w * 4, 0};
  ComPtr<ID3D11Texture2D> src, dst, back;
  ComPtr<ID3D11ShaderResourceView> srv;
  ComPtr<ID3D11UnorderedAccessView> uav;
  ComPtr<ID3DBlob> code;
  ComPtr<ID3D11ComputeShader> cs;
  static const char kShader[] = "Texture2D<float4> s : register(t0); RWTexture2D<unorm float4> d : register(u0);"
                                "[numthreads(8, 8, 1)] void main(uint3 i : SV_DispatchThreadID) { d[i.xy] = s[i.xy]; }";
  if (FAILED(device->CreateTexture2D(&td, &init, &src)) || FAILED(device->CreateShaderResourceView(src.Get(), nullptr, &srv)))
    return false;
  td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  td.Usage = D3D11_USAGE_DEFAULT;
  td.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
  if (FAILED(device->CreateTexture2D(&td, nullptr, &dst)) || FAILED(device->CreateUnorderedAccessView(dst.Get(), nullptr, &uav)))
    return false;
  td.Usage = D3D11_USAGE_STAGING;
  td.BindFlags = 0;
  td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  if (FAILED(device->CreateTexture2D(&td, nullptr, &back)) ||
      FAILED(D3DCompile(kShader, sizeof(kShader) - 1, nullptr, nullptr, nullptr, "main", "cs_5_0", 0, 0, &code, nullptr)) ||
      FAILED(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &cs)))
    return false;
  ctx->CSSetShader(cs.Get(), nullptr, 0);
  ctx->CSSetShaderResources(0, 1, srv.GetAddressOf());
  ctx->CSSetUnorderedAccessViews(0, 1, uav.GetAddressOf(), nullptr);
  ctx->Dispatch((w + 7) / 8, (h + 7) / 8, 1);
  ID3D11ShaderResourceView *no_srv = nullptr;
  ID3D11UnorderedAccessView *no_uav = nullptr;
  ctx->CSSetShaderResources(0, 1, &no_srv);
  ctx->CSSetUnorderedAccessViews(0, 1, &no_uav, nullptr);
  ctx->CSSetShader(nullptr, nullptr, 0);
  ctx->CopyResource(back.Get(), dst.Get());
  D3D11_MAPPED_SUBRESOURCE map{};
  if (FAILED(ctx->Map(back.Get(), 0, D3D11_MAP_READ, 0, &map)))
    return false;
  out.w = int(w), out.h = int(h);
  out.rgba.resize(size_t(w) * h * 4);
  for (uint32_t y = 0; y < h; ++y)
    memcpy(&out.rgba[size_t(y) * w * 4], static_cast<const uint8_t *>(map.pData) + size_t(y) * map.RowPitch, size_t(w) * 4);
  ctx->Unmap(back.Get(), 0);
  return true;
}

// The superstar's portrait framed as WWE '12's (model_portrait.h: the head at the top edge, 0.8 as wide as life).
inline bool Portrait(ID3D11Device *device, const Superstar &s, svrfmt::Image &out) {
  std::ifstream f(s.face_file, std::ios::binary);
  Bytes h, packed;
  if (!f || !detail::ReadPart(f, s.face_at, 0x100, h))
    return false;
  const size_t table = size_t(detail::Le(h, 0x1C)) * detail::Le(h, 0x0C);
  if (table + 32 > h.size())
    return false;
  const size_t at = detail::Le(h, table + 16 + 4), n = detail::Le(h, table + 16 + 8);
  svrfmt::Image pic;
  if (n > (16u << 20) || !detail::ReadPart(f, s.face_at + at, n, packed) ||
      !Bc7(device, detail::Unpack(packed, 0, packed.size()), pic))
    return false;
  int top = 0;
  for (bool found = false; top < pic.h / 2 && !found; top += !found)
    for (int x = 0; x < pic.w && !found; ++x)
      found = pic.rgba[(size_t(top) * pic.w + x) * 4 + 3] > 64;
  const int th = pic.h - top, tw = int(th / 0.8);
  svrfmt::Image fr;
  fr.w = tw, fr.h = th;
  fr.rgba.assign(size_t(tw) * th * 4, 0);
  const int shift = (tw - pic.w) / 2;
  for (int y = 0; y < th; ++y)
    for (int x = 0; x < pic.w; ++x)
      if (x + shift >= 0 && x + shift < tw)
        memcpy(&fr.rgba[(size_t(y) * tw + x + shift) * 4], &pic.rgba[(size_t(top + y) * pic.w + x) * 4], 4);
  out = svrfmt::Resize(fr, 512, 512);
  return true;
}

// ---- The model.

namespace detail {

using fbx_star::detail::M;
using fbx_star::detail::V3;

// Its bone -> SvR 2011's, "" when it folds into its parent (twist and volume helpers, metacarpals, hair strands).
inline std::string MapBone(const std::string &n) {
  static const std::map<std::string, std::string> trunk = {
      {"J_Hips", "root"}, {"J_Spine1", "koshi"}, {"J_Chest", "mune"}, {"J_Neck", "kubi"}, {"J_Head", "atama"}, {"J_Jaw", "d_kuchi"}};
  if (const auto it = trunk.find(n); it != trunk.end())
    return it->second;
  if (n.size() < 5 || n.compare(0, 2, "J_") != 0 || n[n.size() - 2] != '_' || (n.back() != 'L' && n.back() != 'R'))
    return "";
  const std::string side = n.back() == 'L' ? "l_" : "r_", b = n.substr(2, n.size() - 4);
  static const std::map<std::string, std::string> limb = {
      {"Eye", "eye"}, {"Clavicle", "sakotsu"}, {"Shoulder", "ninoude"}, {"Elbow", "kote"}, {"Wrist", "te"},
      {"Leg", "momo"}, {"Knee", "sune"}, {"Foot", "ashi"}, {"Toe", "tsumasaki"}};
  if (const auto it = limb.find(b); it != limb.end())
    return side + it->second;
  static const char *const kFingers[] = {"ThumbF", "IndexF", "MiddleF", "RingF", "PinkyF"};
  for (int f = 0; f < 5; ++f)
    if (const std::string k = kFingers[f]; b.size() == k.size() + 1 && b.compare(0, k.size(), k) == 0 && b.back() >= '1' &&
                                           b.back() <= '3')
      return side + "yubi" + char('0' + f) + char(b.back() - 1);
  return "";
}

// A model and, for each vertex, its bones (node indices).
struct Body {
  svrfmt::Model m;
  std::vector<std::string> parts;                                       // each mesh's part name
  std::vector<std::vector<std::vector<std::pair<int, double>>>> infl;  // [mesh][vertex]
};

inline bool ReadBody(const Bytes &d, Body &b, std::string *why) {
  if (!svrfmt::JboyRead(d, b.m, why) || b.m.nodes.empty())
    return false;
  const size_t t = 8 + size_t(Be(d, 0x54)), count = Be(d, t), table = 8 + size_t(Be(d, t + 4));
  if (count > 0x10000 || table + 4 * count > d.size())
    return why && (*why = "its bones' table can't be read", true), false;
  for (const auto &mesh : b.m.meshes) {  // (+0x60: its part; the parts aren't in the meshes' order)
    const size_t k = Be(mesh.raw, 0x60);
    b.parts.push_back(k < b.m.parts.size() ? b.m.parts[k].name : std::string());
  }
  for (auto &mesh : b.m.meshes) {  // (hair and beards: two UVs per vertex, the picture's first)
    const size_t uv = Be(mesh.raw, 0x70), next = Be(mesh.raw, 0x74), n = mesh.uvs.size();
    if (next > uv && next - uv >= 16 * n && 8 + uv + 16 * n <= d.size())
      for (size_t k = 0; k < n; ++k)
        for (size_t c = 0; c < 2; ++c) {
          const uint32_t v = Be(d, 8 + uv + 16 * k + 4 * c);
          memcpy(&mesh.uvs[k][c], &v, 4);
        }
  }
  for (const auto &mesh : b.m.meshes) {
    const bool wide = Be(mesh.raw, 0xA4) & 0x80;
    std::vector<std::vector<std::pair<int, double>>> v(mesh.verts.size());
    for (const auto &w : mesh.weights)
      for (size_t k = 0; k < v.size() && k < w.size(); ++k) {
        const size_t slot = wide ? size_t(w[k].bones[0]) << 8 | w[k].bones[1] : w[k].bones[0];
        if (w[k].weight <= 1e-4f || slot >= count)
          continue;
        const uint32_t node = Be(d, table + 4 * slot);
        if (node < b.m.nodes.size())
          v[k].push_back({int(node), w[k].weight});
      }
    b.infl.push_back(std::move(v));
  }
  return true;
}

// The picture a mesh draws (its colour map, or its normal map).
inline std::string PictureOf(const svrfmt::Model &m, const svrfmt::Mesh &mesh, const char *param) {
  for (const auto &p : mesh.params)
    if (p.name == param && p.value.size() >= 4)
      if (const uint32_t i = Be(p.value, 0); i < m.textures.size())
        return m.textures[i];
  return "";
}

// Body triangles just under clothes (every corner with cloth within `reach` cm out of it) left out: the game hides
// them too, they'd come through the lightened cloth, and they'd cost vertices.
inline size_t HideUnder(fbx_star::detail::Source &src, const std::vector<size_t> &skins, const std::vector<size_t> &cloths,
                        double reach) {
  using namespace fbx_star::detail;
  const double cell = reach;
  auto key = [&](const V3 &p) {
    return std::array<int, 3>{int(std::floor(p[0] / cell)), int(std::floor(p[1] / cell)), int(std::floor(p[2] / cell))};
  };
  std::map<std::array<int, 3>, std::vector<std::array<V3, 3>>> grid;
  for (size_t mi : cloths)
    for (const auto &t : src.meshes[mi].tris) {
      const auto &in = src.meshes[mi].infl;
      const std::array<V3, 3> tri{in[size_t(t[0])][0].p, in[size_t(t[1])][0].p, in[size_t(t[2])][0].p};
      std::array<int, 3> lo = key(tri[0]), hi = lo;
      for (int c = 1; c < 3; ++c)
        for (size_t r = 0; r < 3; ++r)
          lo[r] = std::min(lo[r], key(tri[size_t(c)])[r]), hi[r] = std::max(hi[r], key(tri[size_t(c)])[r]);
      if ((hi[0] - lo[0] + 1) * (hi[1] - lo[1] + 1) * (hi[2] - lo[2] + 1) > 4096)
        continue;
      for (int x = lo[0]; x <= hi[0]; ++x)
        for (int y = lo[1]; y <= hi[1]; ++y)
          for (int z = lo[2]; z <= hi[2]; ++z)
            grid[{x, y, z}].push_back(tri);
    }
  auto covered = [&](const V3 &p, const V3 &n) {
    const V3 o{p[0] - 0.03 * n[0], p[1] - 0.03 * n[1], p[2] - 0.03 * n[2]};
    const auto c = key(p);
    for (int x = -1; x <= 1; ++x)
      for (int y = -1; y <= 1; ++y)
        for (int z = -1; z <= 1; ++z) {
          const auto it = grid.find({c[0] + x, c[1] + y, c[2] + z});
          if (it == grid.end())
            continue;
          for (const auto &t : it->second) {  // (the ray from the skin out, against the triangle)
            const V3 e1 = Sub(t[1], t[0]), e2 = Sub(t[2], t[0]), h = Cross(n, e2);
            const double a = Dot(e1, h);
            if (std::fabs(a) < 1e-12)
              continue;
            const V3 s = Sub(o, t[0]);
            const double u = Dot(s, h) / a;
            const V3 q = Cross(s, e1);
            const double v = Dot(n, q) / a, far_ = Dot(e2, q) / a;
            if (u >= -0.01 && v >= -0.01 && u + v <= 1.01 && far_ >= 0 && far_ <= reach)
              return true;
          }
        }
    return false;
  };
  size_t gone = 0;
  for (size_t mi : skins) {
    auto &m = src.meshes[mi];
    std::vector<bool> under(m.infl.size());
    for (size_t k = 0; k < under.size(); ++k)
      under[k] = covered(m.infl[k][0].p, Norm(m.infl[k][0].n));
    const size_t before = m.tris.size();
    m.tris.erase(std::remove_if(m.tris.begin(), m.tris.end(),
                                [&](const auto &t) { return under[size_t(t[0])] && under[size_t(t[1])] && under[size_t(t[2])]; }),
                 m.tris.end());
    gone += before - m.tris.size();
  }
  return gone;
}

// The vertices no triangle uses taken out.
inline void Compact(fbx_star::detail::SrcMesh &m) {
  std::vector<int> to(m.infl.size(), -1);
  fbx_star::detail::SrcMesh o = m;
  o.infl.clear(), o.uv.clear();
  for (auto &t : o.tris)
    for (auto &c : t) {
      if (to[size_t(c)] < 0) {
        to[size_t(c)] = int(o.infl.size());
        o.infl.push_back(m.infl[size_t(c)]);
        o.uv.push_back(m.uv[size_t(c)]);
      }
      c = to[size_t(c)];
    }
  m = std::move(o);
}

// `img`'s part [lo, hi] (in UVs; past 0..1 it repeats).
inline svrfmt::Image Crop(const svrfmt::Image &img, const double lo[2], const double hi[2]) {
  const int x0 = int(std::floor(lo[0] * img.w)), x1 = std::max(x0 + 4, int(std::ceil(hi[0] * img.w)));
  const int y0 = int(std::floor(lo[1] * img.h)), y1 = std::max(y0 + 4, int(std::ceil(hi[1] * img.h)));
  svrfmt::Image o;
  o.w = x1 - x0, o.h = y1 - y0;
  o.rgba.resize(size_t(o.w) * o.h * 4);
  for (int y = 0; y < o.h; ++y)
    for (int x = 0; x < o.w; ++x) {
      const int sx = ((x0 + x) % img.w + img.w) % img.w, sy = ((y0 + y) % img.h + img.h) % img.h;
      memcpy(&o.rgba[(size_t(y) * o.w + x) * 4], &img.rgba[(size_t(sy) * img.w + sx) * 4], 4);
    }
  return o;
}

// Halved (averaged) until it is at most `scale` of its size: sharper once shrunk than a plain resize.
inline svrfmt::Image Shrink(svrfmt::Image img, int halves) {
  for (; halves > 0 && img.w >= 16 && img.h >= 16; --halves) {
    svrfmt::Image o;
    o.w = img.w / 2, o.h = img.h / 2;
    o.rgba.resize(size_t(o.w) * o.h * 4);
    for (int y = 0; y < o.h; ++y)
      for (int x = 0; x < o.w; ++x)
        for (int c = 0; c < 4; ++c) {
          const size_t a = (size_t(2 * y) * img.w + 2 * x) * 4 + size_t(c), r = size_t(img.w) * 4;
          o.rgba[(size_t(y) * o.w + x) * 4 + size_t(c)] =
              uint8_t((img.rgba[a] + img.rgba[a + 4] + img.rgba[a + r] + img.rgba[a + r + 4] + 2) / 4);
        }
    img = std::move(o);
  }
  return img;
}

// The meshes "M_Head" and "M_Body" made one, their pictures put side by side in one; a vertex two of them share moves
// with the same bones.
inline void OneSkin(fbx_star::detail::Source &src) {
  using namespace fbx_star::detail;
  std::vector<size_t> of;
  std::map<std::string, std::array<int, 2>> at;  // (picture -> its place)
  for (size_t i = 0; i < src.meshes.size(); ++i)
    if (const auto &m = src.meshes[i]; !m.cut && (m.name == "M_Head" || m.name == "M_Body") && src.pictures.count(m.texture_key)) {
      of.push_back(i);
      at[m.texture_key] = {};
    }
  if (of.size() < 2)
    return;
  // Rows of falling heights, as wide as makes the sheet nearly square.
  constexpr int kEdge = 4;
  std::vector<std::pair<int, std::string>> order;
  double area = 0;
  int widest = 0;
  for (const auto &[k, p] : at) {
    const auto &c = src.pictures[k].color;
    order.push_back({-c.h, k});
    area += double(c.w + 2 * kEdge) * (c.h + 2 * kEdge);
    widest = std::max(widest, c.w + 2 * kEdge);
  }
  std::sort(order.begin(), order.end());
  int W = 0, H = 0;
  double best = 1e30;
  for (int step = 0; step < 24; ++step) {  // (the width that wastes the least)
    const int w = std::max(widest, int(std::sqrt(area) * (0.9 + 0.05 * step)));
    int x = 0, y = 0, row = 0;
    for (const auto &[h, k] : order) {
      const auto &c = src.pictures[k].color;
      if (x + c.w + 2 * kEdge > w)
        x = 0, y += row, row = 0;
      x += c.w + 2 * kEdge, row = std::max(row, c.h + 2 * kEdge);
    }
    const double side = std::max(w, y + row);
    if (side * side < best)
      best = side * side, W = w, H = y + row;
  }
  SrcPicture sheet;
  sheet.color.w = sheet.normal.w = W, sheet.color.h = sheet.normal.h = H;
  sheet.color.rgba.assign(size_t(W) * H * 4, 255);
  sheet.normal.rgba.assign(size_t(W) * H * 4, 255);
  for (size_t q = 0; q < sheet.normal.rgba.size(); q += 4)
    sheet.normal.rgba[q] = sheet.normal.rgba[q + 1] = 128;
  int x = 0, y = 0, row = 0;
  for (const auto &[h, k] : order) {
    const auto &pic = src.pictures[k];
    const int w = pic.color.w, hh = pic.color.h;
    if (x + w + 2 * kEdge > W)
      x = 0, y += row, row = 0;
    at[k] = {x + kEdge, y + kEdge};
    auto put = [&](const svrfmt::Image &from, svrfmt::Image &to) {
      for (int py = -kEdge; py < hh + kEdge; ++py)
        for (int px = -kEdge; px < w + kEdge; ++px)
          memcpy(&to.rgba[(size_t(y + kEdge + py) * W + size_t(x + kEdge + px)) * 4],
                 &from.rgba[(size_t(std::clamp(py, 0, hh - 1)) * w + size_t(std::clamp(px, 0, w - 1))) * 4], 4);
    };
    put(pic.color, sheet.color);
    if (pic.has_normal && pic.normal.w > 0) {
      put(pic.normal.w == w && pic.normal.h == hh ? pic.normal : svrfmt::Resize(pic.normal, w, hh), sheet.normal);
      sheet.has_normal = true;
    }
    x += w + 2 * kEdge, row = std::max(row, hh + 2 * kEdge);
  }
  SrcMesh one;
  one.name = "M_Body", one.kind = "skin", one.texture_key = "skin#all";
  std::map<std::array<int, 3>, size_t> seen;
  for (size_t i : of) {
    const auto &m = src.meshes[i];
    const auto &c = src.pictures[m.texture_key].color;
    const auto &p = at[m.texture_key];
    const int first = int(one.uv.size());
    for (size_t k = 0; k < m.uv.size(); ++k) {
      const V3 &v = m.infl[k][0].p;
      const auto [it, fresh] =
          seen.emplace(std::array<int, 3>{int(std::lround(v[0] * 2000)), int(std::lround(v[1] * 2000)), int(std::lround(v[2] * 2000))}, one.infl.size());
      one.infl.push_back(fresh ? m.infl[k] : one.infl[it->second]);
      one.uv.push_back({(p[0] + m.uv[k][0] * c.w) / W, (p[1] + m.uv[k][1] * c.h) / H});
    }
    for (const auto &t : m.tris)
      one.tris.push_back({t[0] + first, t[1] + first, t[2] + first});
  }
  for (const auto &[k, p] : at)
    if (std::none_of(src.meshes.begin(), src.meshes.end(), [&, key = k](const auto &m) { return m.texture_key == key && m.name != "M_Head" && m.name != "M_Body"; }))
      src.pictures.erase(k);
  for (size_t j = of.size(); j-- > 0;)
    src.meshes.erase(src.meshes.begin() + std::ptrdiff_t(of[j]));
  src.meshes.insert(src.meshes.begin(), std::move(one));
  src.pictures["skin#all"] = std::move(sheet);
}

}  // namespace detail

// The pictures an attire's file holds or points at, by name ("all_color", "head", "head_n"...), still DDS.
class Pictures {
 public:
  Pictures(const fs::path &game, const Pac &pac) : dir_(game / "pac" / "ch") {
    for (uint32_t id : {12u, 10u}) {
      std::vector<svrfmt::BundleTexture> b;
      if (const Bytes d = pac.Get(id); !d.empty() && svrfmt::BundleRead(d, b))
        for (auto &t : b)
          have_.emplace(dlc::Lower(t.name), std::move(t.data));
    }
    const Bytes d = pac.Get(20);
    for (size_t o = 8; o + 88 <= d.size(); o += 4)
      if (memcmp(&d[o], "YCTM", 4) == 0) {
        far_.emplace(dlc::Lower(detail::Str(d, o + 64, 16)), std::make_pair(detail::Str(d, o + 32, 16), detail::Le(d, o - 8)));
        o += 84;
      }
  }
  bool Get(const std::string &as, svrfmt::Image &out) {
    const std::string name = dlc::Lower(as);  // ("jacket", "Jacket": both are written)
    if (name.empty())
      return false;
    if (const auto it = have_.find(name); it != have_.end())
      return svrfmt::DdsDecode(it->second, out);
    const auto it = far_.find(name);
    if (it == far_.end()) {  // (the same for everyone: the mouth)
      ReadCommon();
      const auto c = common_.find(name);
      return c != common_.end() && svrfmt::DdsDecode(c->second, out);
    }
    auto [pac, fresh] = open_.try_emplace(it->second.first);
    if (fresh)
      for (const char *up : {"", "_p10", "_p20", "_p30"})
        if (pac->second.Open(dir_ / ("tx" + it->second.first + up + ".pac")))
          break;
    const Bytes d = pac->second.Get(it->second.second);
    return !d.empty() && svrfmt::DdsDecode(d, out);
  }
  bool Has(const std::string &as) {
    const std::string name = dlc::Lower(as);
    if (have_.count(name) || far_.count(name))
      return true;
    ReadCommon();
    return common_.count(name) > 0;
  }

 private:
  void ReadCommon() {
    if (common_read_)
      return;
    common_read_ = true;
    if (Pac c; c.Open(dir_ / "chcommon.pac"))
      for (uint32_t id : c.Ids()) {
        std::vector<svrfmt::BundleTexture> b;
        if (const Bytes d = c.Get(id); !d.empty() && svrfmt::BundleRead(d, b))
          for (auto &t : b)
            common_.emplace(dlc::Lower(t.name), std::move(t.data));
      }
  }
  fs::path dir_;
  std::map<std::string, Bytes> have_, common_;
  bool common_read_ = false;
  std::map<std::string, std::pair<std::string, uint32_t>> far_;
  std::map<std::string, Pac> open_;
};

// The attire, as fbx_star's model to import.
inline bool ToSource(const fs::path &game, const Attire &attire, fbx_star::detail::Source &src,
                     std::vector<std::string> &warnings, std::string *why = nullptr) {
  using namespace detail;
  src = {};
  Pac pac;
  Body body;
  if (!pac.Open(attire.file))
    return why && (*why = "its file can't be read", true), false;
  if (!ReadBody(pac.Get(0), body, why))
    return false;
  const auto &nodes = body.m.nodes;
  const size_t nb = nodes.size();

  // The skeleton: cm, y down, its front at -z -> 10 cm, y up, its front at +z (the FBX's).
  constexpr double kUnit = 0.1;
  const double S[3] = {1, -1, -1};
  auto place = [&](const float *p) { return V3{p[0] * kUnit, -p[1] * kUnit, -p[2] * kUnit}; };
  src.names.resize(nb), src.targets.resize(nb), src.parent.resize(nb), src.bind.resize(nb), src.skinned.resize(nb), src.loose.resize(nb);
  std::map<std::string, int> by_name;
  std::vector<M> world(nb);
  for (size_t i = 0; i < nb; ++i) {
    const auto &n = nodes[i];
    const double cx = std::cos(n.r[0]), sx = std::sin(n.r[0]), cy = std::cos(n.r[1]), sy = std::sin(n.r[1]),
                 cz = std::cos(n.r[2]), sz = std::sin(n.r[2]);
    M l;  // (Rz Ry Rx)
    l.r[0][0] = cz * cy, l.r[0][1] = cz * sy * sx - sz * cx, l.r[0][2] = cz * sy * cx + sz * sx;
    l.r[1][0] = sz * cy, l.r[1][1] = sz * sy * sx + cz * cx, l.r[1][2] = sz * sy * cx - cz * sx;
    l.r[2][0] = -sy, l.r[2][1] = cy * sx, l.r[2][2] = cy * cx;
    for (int c = 0; c < 3; ++c)
      l.t[c] = n.t[c];
    const int p = n.parent >= 0 && size_t(n.parent) < i ? n.parent : -1;
    world[i] = p >= 0 ? fbx_star::detail::Mul(world[size_t(p)], l) : l;
    src.names[i] = n.name;
    src.targets[i] = MapBone(n.name);
    src.parent[i] = p;
    for (int r = 0; r < 3; ++r) {
      for (int c = 0; c < 3; ++c)
        src.bind[i].r[r][c] = S[r] * world[i].r[r][c] * S[c];
      src.bind[i].t[r] = S[r] * world[i].t[r] * kUnit;
    }
    by_name.emplace(n.name, int(i));
    // (a muscle's point, "m004_0201": free of the skeleton, moved by the game's own simulation)
    src.loose[i] = n.parent < 0 && n.name.size() == 9 && n.name[0] == 'm' && n.name[4] == '_';
  }
  src.face_with_head = src.whole_hair = src.smooth_joints = true;
  // (its collarbones start at the throat, WWE '12's at the spine: turned to the base's direction, they folded the chest)
  src.no_aim = {"l_sakotsu", "r_sakotsu"};
  // (its hips' joint is at the waist, WWE '12's between the thighs: 54 % of the head joint's height there. Left where it
  // was, the legs came out long and the trunk short)
  if (by_name.count("J_Hips") && by_name.count("J_Head"))
    src.bind[size_t(by_name["J_Hips"])].t[1] = 0.5437 * src.bind[size_t(by_name["J_Head"])].t[1];
  // The meshes.
  Body hair, lashes;
  // (the pieces apart: 24998, 26 and 27 - Rick Rude's robe, the Rock's elbow pads -, and the 22xxx the game shows or hides as it goes, a coat taken off, a hat: "M_SubDisp_22032"
  // is shown to start with, "M_SubHide_..." is not)
  std::vector<Body> pieces;
  bool piece_hair = false;
  for (uint32_t id : pac.Ids()) {
    Body b;
    if (!(id == 26 || id == 27 || (id >= 22000 && id <= 24999)) || !ReadBody(pac.Get(id), b, nullptr))
      continue;
    for (size_t k = 0; k < b.parts.size(); ++k)
      piece_hair |= b.parts[k].rfind("M_SubDisp", 0) == 0 && PictureOf(b.m, b.m.meshes[k], "g_mDiffusePrm") == "hair";
    pieces.push_back(std::move(b));
  }
  // (an entrance's file without hair - Charlotte, the Undertaker: its ring attire's)
  Pac ring;
  if (attire.entrance && (!pac.Has(10005) || !pac.Has(20002)))
    for (const char *up : {"", "_p10", "_p20", "_p30"})
      if (ring.Open(attire.file.parent_path() / ("ch" + attire.number.substr(0, 4) + "2" + up + ".pac")))
        break;
  const Pac &hair_from = pac.Has(10005) || piece_hair ? pac : ring, &lashes_from = pac.Has(20002) ? pac : ring;
  const bool has_hair = hair_from.Has(10005) && ReadBody(hair_from.Get(10005), hair, nullptr);
  const bool has_lashes = lashes_from.Has(20002) && ReadBody(lashes_from.Get(20002), lashes, nullptr);
  struct Use {
    std::string picture, normal;
    bool cut = false;
  };
  std::vector<Use> uses;  // (one per src.meshes)
  std::vector<size_t> skins, cloths;
  const int head = by_name.count("J_Head") ? by_name["J_Head"] : 0;
  double out_sign = 1;  // (the normals' side: out of the head?)
  for (size_t mi = 0; mi < body.m.meshes.size(); ++mi)
    if (body.parts[mi] == "M_Head") {
      const auto &vs = body.m.meshes[mi].verts;
      double c[3] = {}, s = 0;
      for (const auto &v : vs)
        for (int r = 0; r < 3; ++r)
          c[r] += v.pos[r] / double(vs.size());
      for (const auto &v : vs)
        for (int r = 0; r < 3; ++r)
          s += (v.pos[r] - c[r]) * v.normal[r];
      out_sign = s < 0 ? -1 : 1;
    }
  auto take = [&](const Body &b, bool all_cut) {
    std::vector<int> to(b.m.nodes.size());  // (its nodes -> the body's, by name or the nearest parent there)
    for (size_t i = 0; i < to.size(); ++i) {
      int k = int(i);
      for (size_t n = 0; k >= 0 && !by_name.count(b.m.nodes[size_t(k)].name) && n <= to.size(); ++n)
        k = b.m.nodes[size_t(k)].parent;
      to[i] = k >= 0 && by_name.count(b.m.nodes[size_t(k)].name) ? by_name[b.m.nodes[size_t(k)].name] : head;
    }
    for (size_t mi = 0; mi < b.m.meshes.size(); ++mi) {
      const auto &m = b.m.meshes[mi];
      const std::string &part = b.parts[mi];
      // (left out: the eyes' wet film and shade, the far-away head, shadow shapes)
      if (m.shader == "yCS_eyeOv" || m.shader == "yDefault" || part.rfind("M_Low", 0) == 0 || part.rfind("S_", 0) == 0 || part.rfind("M_SubHide", 0) == 0 || part == "M_transB_eyesha" ||
          part == "M_Head_Caruncle" || m.verts.empty())
        continue;
      fbx_star::detail::SrcMesh sm;
      const bool cut = all_cut || m.shader == "yCS_hair" || m.shader == "yCS_trans";
      sm.name = part;
      sm.kind = m.shader == "yCS_eye" ? "eye" : cut && (m.shader == "yCS_hair" || all_cut) ? "hair" : m.shader == "yCS_gear" && part != "M_Body" ? "gear" : "skin";
      for (size_t k = 0; k < m.verts.size(); ++k) {
        const V3 p = place(m.verts[k].pos);
        const float *n0 = m.verts[k].normal;
        const V3 n{out_sign * n0[0], -out_sign * n0[1], -out_sign * n0[2]};
        std::vector<fbx_star::detail::SrcInfl> in;
        double tot = 0;
        for (const auto &[node, w] : b.infl[mi][k])
          tot += w;
        for (const auto &[node, w] : b.infl[mi][k]) {
          const int bone = to[size_t(node)];
          src.skinned[size_t(bone)] = true;
          auto it = std::find_if(in.begin(), in.end(), [&](const auto &x) { return x.bone == bone; });
          if (it != in.end())
            it->w += w / tot;
          else
            in.push_back({bone, w / tot, p, n});
        }
        if (in.empty())
          in.push_back({head, 1.0, p, n});
        sm.infl.push_back(std::move(in));
        sm.uv.push_back({m.uvs[k][0], m.uvs[k][1]});
      }
      double agree = 0;
      for (const auto &st : m.strips) {
        std::vector<std::array<uint16_t, 3>> list;
        if (st.IsStrip())
          list = svrfmt::StripToTriangles(st.indices);
        else
          for (size_t q = 0; q + 2 < st.indices.size(); q += 3)
            list.push_back({st.indices[q], st.indices[q + 1], st.indices[q + 2]});
        for (const auto &t : list) {
          if (t[0] == t[1] || t[1] == t[2] || t[0] == t[2] || std::max({t[0], t[1], t[2]}) >= sm.infl.size())
            continue;
          sm.tris.push_back({t[0], t[1], t[2]});
          const auto &a = sm.infl[t[0]][0], &bb = sm.infl[t[1]][0], &c = sm.infl[t[2]][0];
          const V3 fn = fbx_star::detail::Cross(fbx_star::detail::Sub(bb.p, a.p), fbx_star::detail::Sub(c.p, a.p));
          agree += fbx_star::detail::Dot(fn, V3{a.n[0] + bb.n[0] + c.n[0], a.n[1] + bb.n[1] + c.n[1], a.n[2] + bb.n[2] + c.n[2]}) >= 0 ? 1 : -1;
        }
      }
      if (agree < 0)
        for (auto &t : sm.tris)
          std::swap(t[1], t[2]);
      if (sm.tris.empty())
        continue;
      if (part == "M_Body")
        skins.push_back(src.meshes.size());
      else if (sm.kind == "gear")
        cloths.push_back(src.meshes.size());
      uses.push_back({PictureOf(b.m, m, "g_mDiffusePrm"), PictureOf(b.m, m, "g_mTNmlMapPrm"), cut});
      src.meshes.push_back(std::move(sm));
    }
  };
  take(body, false);
  for (const Body &b : pieces)
    take(b, false);
  if (has_hair)
    take(hair, true);
  if (has_lashes)
    take(lashes, true);
  if (src.meshes.empty())
    return why && (*why = "the model has no meshes", true), false;
  HideUnder(src, skins, cloths, 3.0 * kUnit);
  for (size_t i = src.meshes.size(); i-- > 0;) {
    if (src.meshes[i].tris.empty())
      src.meshes.erase(src.meshes.begin() + std::ptrdiff_t(i)), uses.erase(uses.begin() + std::ptrdiff_t(i));
    else
      Compact(src.meshes[i]);
  }

  Pictures pictures(game, pac);
  // (a mesh naming a picture its file hasn't: the one of its part's name - Kane 2012's M_Mask, "h_other" -> "mask")
  for (size_t mi = 0; mi < src.meshes.size(); ++mi)
    if (const std::string part = src.meshes[mi].name; part.rfind("M_", 0) == 0 && !uses[mi].picture.empty() &&
                                                      !pictures.Has(uses[mi].picture) && pictures.Has(part.substr(2)))
      uses[mi].picture = dlc::Lower(part.substr(2)), uses[mi].normal = uses[mi].picture + "_n";

  // The pictures: only the parts of each the meshes show (the body's is 4096 x 2048, WWE '12's whole attire has one of
  // 1024 x 1024), meshes that share a place together; the head's kept twice as sharp.
  struct Group {
    std::vector<size_t> meshes;
    double lo[2], hi[2];
  };
  std::map<std::string, std::vector<Group>> groups;  // (picture, "#cut" for a see-through use)
  for (size_t i = 0; i < src.meshes.size(); ++i) {
    Group g{{i}, {1e9, 1e9}, {-1e9, -1e9}};
    for (const auto &uv : src.meshes[i].uv)
      for (size_t k = 0; k < 2; ++k)
        g.lo[k] = std::min(g.lo[k], uv[k]), g.hi[k] = std::max(g.hi[k], uv[k]);
    if (!(g.hi[0] - g.lo[0] < 4 && g.hi[1] - g.lo[1] < 4)) {  // (a pattern repeated many times: each corner wrapped)
      for (auto &uv : src.meshes[i].uv)
        for (size_t k = 0; k < 2; ++k)
          uv[k] -= std::floor(uv[k]);
      g.lo[0] = g.lo[1] = 0, g.hi[0] = g.hi[1] = 1;
    } else {
      for (size_t k = 0; k < 2; ++k) {  // (brought to the first copy)
        const double s = std::floor((g.lo[k] + g.hi[k]) / 2);
        for (auto &uv : src.meshes[i].uv)
          uv[k] -= s;
        g.lo[k] -= s, g.hi[k] -= s;
      }
    }
    auto &list = groups[uses[i].picture + (uses[i].cut ? "#cut" : "")];
    for (size_t j = 0; j < list.size();) {  // (overlapping ones joined)
      const Group &o = list[j];
      if (o.lo[0] < g.hi[0] && g.lo[0] < o.hi[0] && o.lo[1] < g.hi[1] && g.lo[1] < o.hi[1]) {
        g.meshes.insert(g.meshes.end(), o.meshes.begin(), o.meshes.end());
        for (size_t k = 0; k < 2; ++k)
          g.lo[k] = std::min(g.lo[k], o.lo[k]), g.hi[k] = std::max(g.hi[k], o.hi[k]);
        list.erase(list.begin() + std::ptrdiff_t(j));
        j = 0;
      } else {
        ++j;
      }
    }
    list.push_back(std::move(g));
  }
  std::set<std::string> missing;
  for (auto &[key, list] : groups) {
    const bool cut = key.size() >= 4 && key.compare(key.size() - 4, 4, "#cut") == 0;
    const std::string name = cut ? key.substr(0, key.size() - 4) : key;
    svrfmt::Image color, normal;
    if (!pictures.Get(name, color)) {
      // (the file holds none: not drawn in its game either)
      for (const Group &g : list)
        for (size_t mi : g.meshes)
          missing.insert(name + " (" + src.meshes[mi].name + ")"), src.meshes[mi].tris.clear();
      continue;
    }
    if (svrfmt::Image paint; name == "head" && pictures.Get("facepaint", paint) && paint.w > 0) {
      // (the face paint, over the face where its alpha says: Goldust, the Usos, Finn Balor's demon)
      if (paint.w != color.w || paint.h != color.h)
        paint = svrfmt::Resize(paint, color.w, color.h);
      for (size_t k = 0; k + 3 < color.rgba.size(); k += 4)
        for (size_t c = 0; c < 3; ++c)
          color.rgba[k + c] = uint8_t((color.rgba[k + c] * (255 - paint.rgba[k + 3]) + paint.rgba[k + c] * paint.rgba[k + 3] + 127) / 255);
    }
    const std::string nname = uses[list[0].meshes[0]].normal;
    const bool got_normal = pictures.Get(nname, normal), has_normal = !cut && got_normal;
    if (cut && got_normal && normal.w > 0) {  // (what shows of it is in the normal map's alpha, as in WWE '12)
      if (color.w < normal.w)
        color = svrfmt::Resize(color, normal.w, normal.h);
      for (int y = 0; y < color.h; ++y)
        for (int x = 0; x < color.w; ++x)
          color.rgba[(size_t(y) * color.w + x) * 4 + 3] =
              normal.rgba[(size_t(y * normal.h / color.h) * normal.w + size_t(x * normal.w / color.w)) * 4 + 3];
    }
    for (size_t gi = 0; gi < list.size(); ++gi) {
      Group &g = list[gi];
      const std::string out = key + "#" + std::to_string(gi);
      auto &pic = src.pictures[out];
      pic.color = Crop(color, g.lo, g.hi);
      // (the real range of the crop, whole pixels)
      const double x0 = std::floor(g.lo[0] * color.w) / color.w, y0 = std::floor(g.lo[1] * color.h) / color.h;
      const double w = double(pic.color.w) / color.w, h = double(pic.color.h) / color.h;
      if (name != "head")
        pic.color = Shrink(std::move(pic.color), cut ? (pic.color.w > 512 ? 1 : 0) : 1);
      if (has_normal) {
        const double lo[2] = {x0, y0}, hi[2] = {x0 + w, y0 + h};
        pic.normal = Shrink(Crop(normal, lo, hi), 1);
        pic.has_normal = true;
      }
      pic.cut = cut;
      for (size_t mi : g.meshes) {
        auto &m = src.meshes[mi];
        m.texture_key = out;
        m.cut = cut;
        for (auto &uv : m.uv)
          uv = {std::clamp((uv[0] - x0) / w, 0.0, 1.0), std::clamp((uv[1] - y0) / h, 0.0, 1.0)};
      }
    }
  }
  src.meshes.erase(std::remove_if(src.meshes.begin(), src.meshes.end(), [](const auto &m) { return m.tris.empty(); }), src.meshes.end());
  // (the head and the body's pieces made one mesh on one picture: lightened apart, their shared edges no longer met
  // and the seams opened at the shoulders and the neck)
  OneSkin(src);
  for (const auto &n : missing)
    warnings.push_back("picture not found, left out: " + n);
  return true;
}

}  // namespace twok19
