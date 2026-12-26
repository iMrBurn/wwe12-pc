// SUPERSTAR LOOKS (2.0, Gameplay): a Create a Superstar part worn by a superstar of the game, made at startup.
// The idea and its method come from Kaiko's stock looks (WWE SmackDown vs. Raw 2011 PC port, MIT, credit given:
// stock_looks.cpp - a CAW part rigid on the head bone, fitted to the superstar's face, added to his attire model).
// Written here for WWE '12's own files. MIT notice kept: "Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port
// contributors".
//
// Behind the cvar wwe12_superstar_looks (on since 2026-12-23). The looks are in superstar_looks.txt, in the save's folder:
//   superstar=139 attire=1 part=31:37 colour=323232,d2c8b4 side=0     (category:record of the CAW lists)
//   superstar=139 attire=1 caw=00 from=3                              (what CAW 00 wears in his attire 3)
//   superstar=139 attire=1 entrance_props=keep                        (his entrance's own hat or glasses: keep / remove,
//                                                                      removed without this line)
// The CAWs are read from the save (read only).
//
//   edit.pac   EPAC, entry MENU -> PACH {0: PACH {category: 12-byte header (u16 total, male, female), 72-byte records:
//              +0 four colour limits, +12 u16 model, +14 u16 texture (edNN.pac's M%03X / T%03X), +23 1 man / 2 woman}}
//   edNN.pac   M%03X: PACH {20xx: JBOY, bind pose, palette = node + 1 (its own nodes, or the CAW skeleton's when it has
//              none)}; T%03X: PACH {10xx diffuse, 11xx normal, 12xx mask (white when it has none): TGA}
//   ed24.pac   JBOYs with the CAW skeletons (122 nodes: men, 124: women); ed02 / ed04 / ed05: the CAW's body, face, eyes
//   CAW save   NNCreateSuperStar.cas/SaveData.Dat (big-endian): 3 attires x 56 slots x 84 bytes at 0x14 + a x 4704;
//              slot {u16 record, u8 category, +6 opacity, +8 side (0 both, 2 right), +24 four ARGB colours}
//   superstar  pac/ch/chNNN.pac EPK8 "000NNNAK" -> PACH {0: JBOY body, 10: texture bundle (normal, MF.., Mask), 12
//              colour, 13/14 masks}
//
// Colours, as the game does them (sub_82A6EBD8 -> sub_82A555C0): the diffuse's palette is cut in up to four zones by the
// record's limits (zone i: from the limit before + 1 to limit i, a limit of 0 ends the list), each entry multiplied by
// its zone's colour, its alpha by the colour's alpha and the slot's opacity.
//
// "all1" meshes use the part's own texture, "all0" ones the CAW's body sheet (1024 x 1024: 1002 the face top
// left, 1000 the torso top right, 1003 / 1004 the arms bottom left, 1001 the legs bottom right).
//
// Fit. Glasses: moved by the difference of the eyes. Things on the head: scaled from the CAW's head to the superstar's
// (eyes, crown, width, depth). Clothes: for each vertex a ray from the bone's axis gives the CAW body's surface and the
// superstar's; the vertex moves by the difference, smoothed along the cloth, and never ends up under the skin. What the clothes
// cover of the superstar's body is taken out (it came through them), except near their edges.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../modmaker/svrfmt/archive.h"
#include "../modmaker/svrfmt/jboy.h"
#include "../modmaker/svrfmt/texture.h"

#ifndef WWE12_LOOKS_OFFLINE
#include <rex/cvar.h>

#include "core/logging.h"
#include "wwe12_superstar_looks.h"
#include "../modmaker/superstar_pack.h"
#endif

namespace looks {

using svrfmt::Bytes;

namespace {

svrfmt::ArcNode *Kid(svrfmt::ArcNode &n, const std::string &name) {
  for (auto &k : n.kids)
    if (k.name == name)
      return &k;
  return nullptr;
}
svrfmt::ArcNode *KidId(svrfmt::ArcNode &n, uint32_t id) {
  for (auto &k : n.kids)
    if (k.id == id)
      return &k;
  return nullptr;
}
uint16_t Le16(const uint8_t *p) { return uint16_t(p[0] | (p[1] << 8)); }
uint16_t Be16(const uint8_t *p) { return uint16_t((p[0] << 8) | p[1]); }
uint32_t Be32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
std::string Lower(std::string s) {
  for (char &c : s)
    c = char(tolower(uint8_t(c)));
  return s;
}
bool IEq(const std::string &a, const std::string &b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return tolower(x) == tolower(y); });
}

// One JBOY child of an EPAC entry's PACH ("M000", 2031).
bool ReadModel(svrfmt::Archive &a, const std::string &entry, uint32_t id, svrfmt::Model &m, std::string &log) {
  svrfmt::ArcNode *e = Kid(a.root, entry);
  if (!e || !svrfmt::ArchiveExpand(*e)) {
    log += "no " + entry + "; ";
    return false;
  }
  svrfmt::ArcNode *k = KidId(*e, id);
  std::string err;
  if (!k || !svrfmt::JboyRead(svrfmt::ArchiveData(*k), m, &err)) {
    log += entry + "/" + std::to_string(id) + " not read " + err + "; ";
    return false;
  }
  return true;
}

// TGA (uncompressed: colour-mapped 8-bit with a 32-bit map, 24- or 32-bit true colour) -> RGBA top-down.
// How the game colours a picture (sub_82A6EBD8): each palette entry times its zone's colour (sub_82A555C0); the
// zones the record flags (stripes, prints...) are laid over the first colour x 0.85, without holes (sub_82A550E0).
struct Tint {
  std::array<std::array<uint8_t, 4>, 256> of;
  std::array<bool, 256> over{};
  uint8_t base[3] = {216, 216, 216};
  uint8_t opacity = 255;
};
bool TgaDecode(const Bytes &t, svrfmt::Image &img, const Tint *tint = nullptr) {
  if (t.size() < 18)
    return false;
  const int idlen = t[0], cmtype = t[1], type = t[2], cmlen = Le16(&t[5]), cmbits = t[7];
  const int w = Le16(&t[12]), h = Le16(&t[14]), bpp = t[16], desc = t[17];
  size_t p = 18 + idlen;
  std::vector<uint8_t> cmap;
  if (cmtype == 1) {
    const size_t bytes = size_t(cmlen) * (cmbits / 8);
    if (p + bytes > t.size() || (cmbits != 32 && cmbits != 24))
      return false;
    cmap.assign(t.begin() + p, t.begin() + p + bytes);
    p += bytes;
  }
  const int pix = bpp / 8;
  if (w <= 0 || h <= 0 || (type != 1 && type != 2) || (type == 1 && (pix != 1 || cmap.empty())) ||
      (type == 2 && pix != 3 && pix != 4) || p + size_t(w) * h * pix > t.size())
    return false;
  img.w = w;
  img.h = h;
  img.rgba.assign(size_t(w) * h * 4, 255);
  const int cmb = cmbits / 8;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const uint8_t *s = &t[p + (size_t(y) * w + x) * pix];
      const uint8_t entry = *s;
      if (type == 1) {
        const size_t i = size_t(*s) * cmb;
        if (i + cmb > cmap.size())
          return false;
        s = &cmap[i];
      }
      const int row = (desc & 0x20) ? y : h - 1 - y;
      uint8_t *d = &img.rgba[(size_t(row) * w + x) * 4];
      const int n = type == 1 ? cmb : pix;
      d[0] = s[2];
      d[1] = s[1];
      d[2] = s[0];
      d[3] = n == 4 ? s[3] : 255;
      if (tint && type == 1)
        for (int c = 0; c < 4; ++c)
          d[c] = uint8_t(d[c] * tint->of[entry][c] / 255);
      if (tint && type == 1 && tint->over[entry]) {
        for (int c = 0; c < 3; ++c)
          d[c] = uint8_t(tint->base[c] + (int(d[c]) - tint->base[c]) * d[3] / 255);
        d[3] = tint->opacity;
      }
    }
  return true;
}

// The centre of a model's first mesh drawn with shader (the eyes: yCh_Reflect); z: its front (smallest z).
bool EyeSpot(const svrfmt::Model &m, float out[3]) {
  for (const auto &x : m.meshes) {
    if (x.shader != "yCh_Reflect" || x.verts.empty())
      continue;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (const auto &v : x.verts)
      for (int k = 0; k < 3; ++k) {
        lo[k] = std::min(lo[k], v.pos[k]);
        hi[k] = std::max(hi[k], v.pos[k]);
      }
    out[0] = (lo[0] + hi[0]) / 2;
    out[1] = (lo[1] + hi[1]) / 2;
    out[2] = lo[2];
    return true;
  }
  return false;
}

struct V3 {
  float x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Pos(const svrfmt::Vertex &v) { return {v.pos[0], v.pos[1], v.pos[2]}; }
// (the files' normals point into the body: 139, 205, 101, 272, 338 measured, 2026-12-22)
V3 Outward(const svrfmt::Vertex &v) { return {-v.normal[0], -v.normal[1], -v.normal[2]}; }

// The nodes' places in the bind pose.
std::map<std::string, V3> NodePlaces(const std::vector<svrfmt::Node> &nodes) {
  std::vector<std::array<float, 12>> w(nodes.size());
  std::vector<uint8_t> done(nodes.size(), 0);
  std::map<std::string, V3> out;
  std::function<void(size_t, int)> at = [&](size_t i, int depth) {
    if (done[i])
      return;
    done[i] = 1;
    const auto &n = nodes[i];
    const float cx = std::cos(n.r[0]), sx = std::sin(n.r[0]), cy = std::cos(n.r[1]), sy = std::sin(n.r[1]),
                cz = std::cos(n.r[2]), sz = std::sin(n.r[2]);
    const std::array<float, 12> l = {cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, n.t[0],
                                     sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, n.t[1],
                                     -sy,     cy * sx,                cy * cx,                n.t[2]};
    if (n.parent < 0 || size_t(n.parent) >= nodes.size() || depth > 64) {
      w[i] = l;
      return;
    }
    at(size_t(n.parent), depth + 1);
    const auto &p = w[size_t(n.parent)];
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 4; ++c) {
        float v = c == 3 ? p[r * 4 + 3] : 0;
        for (int k = 0; k < 3; ++k)
          v += p[r * 4 + k] * l[k * 4 + c];
        w[i][r * 4 + c] = v;
      }
  };
  for (size_t i = 0; i < nodes.size(); ++i) {
    at(i, 0);
    out.emplace(nodes[i].name, V3{w[i][3], w[i][7], w[i][11]});
  }
  return out;
}

// The part of the body a bone belongs to, by its ancestors.
enum Zone { kTorso, kHead, kArmL, kArmR, kLegL, kLegR, kFootL, kFootR, kZones };
// feet: the feet apart from the legs (boots).
std::vector<int> NodeZones(const std::vector<svrfmt::Node> &nodes, bool feet = false) {
  std::vector<int> z(nodes.size(), kTorso);
  for (size_t i = 0; i < nodes.size(); ++i) {
    int j = int(i);
    for (int depth = 0; j >= 0 && size_t(j) < nodes.size() && depth < 64; j = nodes[size_t(j)].parent, ++depth) {
      const std::string &n = nodes[size_t(j)].name;
      const int k = n == "Bip Head" ? kHead : n == "Bip L UpperArm" ? kArmL : n == "Bip R UpperArm" ? kArmR :
                    feet && n == "Bip L Foot" ? kFootL : feet && n == "Bip R Foot" ? kFootR :
                    n == "Bip L Thigh" ? kLegL : n == "Bip R Thigh" ? kLegR : -1;
      if (k >= 0) {
        z[i] = k;
        break;
      }
    }
  }
  return z;
}

// The bones' line through each zone.
using Line = std::vector<V3>;
std::array<Line, kZones> ZoneLines(const std::map<std::string, V3> &at) {
  static const std::vector<const char *> names[kZones] = {
      {"Bip", "Bip Spine", "Bip Spine1", "Bip Neck"}, {"Bip Neck", "Bip Head"},
      {"Bip L UpperArm", "Bip L Forearm", "Bip L Hand"}, {"Bip R UpperArm", "Bip R Forearm", "Bip R Hand"},
      {"Bip L Thigh", "Bip L Calf", "Bip L Foot"}, {"Bip R Thigh", "Bip R Calf", "Bip R Foot"},
      {"Bip L Foot"}, {"Bip R Foot"}};
  std::array<Line, kZones> out;
  for (int z = 0; z < kZones; ++z)
    for (const char *n : names[z])
      if (auto it = at.find(n); it != at.end())
        out[z].push_back(it->second);
  return out;
}
// The nearest place of a line (its ends go on), as segment + ratio, so the same place can be found on another line.
struct Along {
  size_t seg = 0;
  float t = 0;
};
Along Nearest(const Line &l, V3 p) {
  Along best;
  float bd = 1e30f;
  for (size_t i = 0; i + 1 < l.size(); ++i) {
    const V3 d = l[i + 1] - l[i];
    const float dd = Dot(d, d);
    if (dd < 1e-6f)
      continue;
    float t = Dot(p - l[i], d) / dd;
    if (i > 0)
      t = std::max(t, 0.0f);
    if (i + 2 < l.size())
      t = std::min(t, 1.0f);
    const float dist = Len(p - (l[i] + d * t));
    if (dist < bd) {
      bd = dist;
      best = {i, t};
    }
  }
  return best;
}
V3 At(const Line &l, Along a) { return a.seg + 1 < l.size() ? l[a.seg] + (l[a.seg + 1] - l[a.seg]) * a.t : l.empty() ? V3{} : l[0]; }

// A body's surface: its skin and clothes' triangles, by zone.
struct Surface {
  struct Tri {
    V3 a, e1, e2;
    float lo[3], hi[3];
  };
  std::vector<Tri> tris[kZones];
};
int VertexZone(const svrfmt::Mesh &m, size_t v, const std::vector<int> &pal_zone) {
  float w[kZones] = {};
  for (const auto &inf : m.weights)
    if (v < inf.size() && inf[v].bones[0] < pal_zone.size())
      w[pal_zone[inf[v].bones[0]]] += inf[v].weight;
  return int(std::max_element(w, w + kZones) - w);
}
std::vector<int> PaletteZones(const svrfmt::Mesh &m, const std::vector<int> &node_zones) {
  std::vector<int> out;
  for (int p : m.palette)
    out.push_back(p > 0 && size_t(p) <= node_zones.size() ? node_zones[size_t(p) - 1] : int(kTorso));
  return out;
}
std::vector<std::array<uint16_t, 3>> Triangles(const svrfmt::Mesh &m) {
  std::vector<std::array<uint16_t, 3>> out;
  for (const auto &st : m.strips) {
    std::vector<std::array<uint16_t, 3>> t;
    if (st.IsStrip())
      t = svrfmt::StripToTriangles(st.indices);
    else
      for (size_t i = 0; i + 2 < st.indices.size(); i += 3)
        t.push_back({st.indices[i], st.indices[i + 1], st.indices[i + 2]});
    for (const auto &f : t)
      if (f[0] < m.verts.size() && f[1] < m.verts.size() && f[2] < m.verts.size())
        out.push_back(f);
  }
  return out;
}
void AddSurface(Surface &s, const std::vector<svrfmt::Mesh> &meshes, const std::vector<svrfmt::Node> &nodes) {
  const auto nz = NodeZones(nodes);
  for (const auto &x : meshes) {
    if (x.shader.rfind("yCh_skin", 0) != 0 && x.shader != "yCh_gear")
      continue;
    const auto pz = PaletteZones(x, nz);
    std::vector<int> vz(x.verts.size());
    for (size_t v = 0; v < x.verts.size(); ++v)
      vz[v] = VertexZone(x, v, pz);
    for (const auto &f : Triangles(x)) {
      const V3 a = Pos(x.verts[f[0]]), b = Pos(x.verts[f[1]]), c = Pos(x.verts[f[2]]);
      Surface::Tri tr{a, b - a, c - a, {}, {}};
      const float p[3][3] = {{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z}};
      for (int k = 0; k < 3; ++k) {
        tr.lo[k] = *std::min_element(p[k], p[k] + 3);
        tr.hi[k] = *std::max_element(p[k], p[k] + 3);
      }
      const std::set<int> zs = {vz[f[0]], vz[f[1]], vz[f[2]]};
      for (int z : zs)
        s.tris[z].push_back(tr);
    }
  }
}
// The farthest surface from o along the unit direction u (0: none within max cm).
float Reach(const std::vector<Surface::Tri> &tris, V3 o, V3 u, float max = 60) {
  float far = 0;
  const float oo[3] = {o.x, o.y, o.z}, ee[3] = {o.x + u.x * max, o.y + u.y * max, o.z + u.z * max};
  for (const auto &t : tris) {
    bool out = false;
    for (int k = 0; k < 3; ++k)
      out |= std::max(oo[k], ee[k]) < t.lo[k] || std::min(oo[k], ee[k]) > t.hi[k];
    if (out)
      continue;
    const V3 p = Cross(u, t.e2);
    const float det = Dot(t.e1, p);
    if (std::fabs(det) < 1e-9f)
      continue;
    const V3 s = o - t.a;
    const float a = Dot(s, p) / det;
    if (a < -1e-4f || a > 1.0001f)
      continue;
    const V3 q = Cross(s, t.e1);
    const float b = Dot(u, q) / det;
    if (b < -1e-4f || a + b > 1.0001f)
      continue;
    const float d = Dot(t.e2, q) / det;
    if (d > far && d < max)
      far = d;
  }
  return far;
}

// A head's measures: the eyes, and its skin above them.
struct Head {
  float eye[3] = {}, crown = 0, half = 0, front = 0, back = 0;
};
bool MeasureHead(const svrfmt::Model &m, const std::vector<svrfmt::Node> &nodes, const float eye[3], Head &h) {
  std::copy(eye, eye + 3, h.eye);
  h.crown = 1e9f;
  h.front = 1e9f;
  h.back = -1e9f;
  const auto nz = NodeZones(nodes);
  size_t n = 0;
  for (const auto &x : m.meshes) {
    if (x.shader.rfind("yCh_skin", 0) != 0)
      continue;
    const auto pz = PaletteZones(x, nz);
    for (size_t v = 0; v < x.verts.size(); ++v) {
      const float *p = x.verts[v].pos;
      if (p[1] > eye[1] || VertexZone(x, v, pz) != kHead)
        continue;
      ++n;
      h.crown = std::min(h.crown, p[1]);
      h.half = std::max(h.half, std::fabs(p[0]));
      h.front = std::min(h.front, p[2]);
      h.back = std::max(h.back, p[2]);
    }
  }
  return n > 20 && eye[1] - h.crown > 6;
}

}  // namespace

using ReadGame = std::function<bool(const std::string &, Bytes &)>;

// One part to wear: category:record, its colours (ARGB, none: as in its texture), its side.
struct PartWorn {
  int category = 0, record = 0, side = 0;  // side: 0 both, 1 left, 2 right
  int opacity = 255;
  std::vector<uint32_t> colours;
};
struct Look {
  int superstar = 0, attire = 0;  // attire: 1-4
  std::vector<PartWorn> parts;
  bool keep_props = false;  // his entrance's own hat / glasses stay (entrance_props=keep)
};

// The parts that are models of their own (the others are painted on the CAW's skin).
bool PartSupported(int category) {
  static const std::set<int> ok = {14, 16, 18, 19, 20, 21, 22, 24, 25, 26, 27, 28, 31, 32, 33, 35, 44, 45, 48};
  return ok.count(category) != 0;
}

class Builder {
 public:
  explicit Builder(ReadGame read) : read_(std::move(read)) {}

  // A model file with something of its own in it: 15 of the 21 gloves are only painted on the CAW's skin, nothing to
  // put on a superstar (every record of the page's lists tried, 2026-12-22: the gloves only. Kaiko's page leaves such
  // records out too, stock_looks.cpp PartUsable).
  bool HasModel(int category, int model) {
    char name[8];
    snprintf(name, sizeof(name), "M%03X", model);
    svrfmt::Archive *ed = Ed(category);
    svrfmt::ArcNode *me = ed ? Kid(ed->root, name) : nullptr;
    if (!me || !svrfmt::ArchiveExpand(*me))
      return false;
    for (auto &k : me->kids) {
      svrfmt::Model m;
      if (k.id < 2002 || k.id > 2037 || k.id == 2032 || (k.id > 2006 && !OwnTexture(k.id)) ||
          !svrfmt::JboyRead(svrfmt::ArchiveData(k), m, nullptr))
        continue;
      for (const auto &x : m.meshes)
        if (x.shader.rfind("yCh_skin", 0) != 0 && x.shader.rfind("yCh_", 0) == 0 && !x.verts.empty())
          return true;
    }
    return false;
  }

  // The records of a category's list with a model, for a man or a woman.
  std::vector<int> List(int category, bool woman) {
    std::vector<int> out;
    const Bytes *recs = Records(category);
    for (int i = 0; recs && recs->size() >= 12 && i < Le16(recs->data()) && 12 + 72 * size_t(i + 1) <= recs->size(); ++i) {
      const uint8_t *r = recs->data() + 12 + 72 * size_t(i);
      if (Le16(r + 12) != 0xFFFF && (r[23] == 0 || (r[23] == 2) == woman) && (category != 28 || HasModel(category, Le16(r + 12))))
        out.push_back(i);
    }
    return out;
  }

  // The superstar's file holding only this attire, its body wearing the look's parts. False (why in log): not made.
  // A part that can't be put on is left out, said in the log.
  bool Build(const Look &look, Bytes &out, std::string &entry, std::string &log) {
    char buf[200];
    snprintf(buf, sizeof(buf), "%06d%d2", look.superstar, look.attire - 1);
    entry = buf;
    Bytes file;
    svrfmt::Archive ch;
    std::string err;
    if (!read_("pac/ch/ch" + std::to_string(look.superstar) + ".pac", file) || !svrfmt::ArchiveOpen(file, ch, &err)) {
      log += "superstar file not read " + err;
      return false;
    }
    if (!Kid(ch.root, entry)) {
      log += "no " + entry;
      return false;
    }
    // His entrance outfit ("000NNNA4", some attires have one: Cena's shirt and cap): the game wears it for the
    // entrance. Clothes or a hat: the look takes its place (as the Mod Maker's ported attires do); glasses and
    // jewels only: put on that outfit too.
    std::string outfit = entry;
    outfit[7] = '4';
    const bool has_outfit = Kid(ch.root, outfit) != nullptr;
    const bool small = std::all_of(look.parts.begin(), look.parts.end(),
                                   [](const PartWorn &p) { return p.category == 18 || p.category == 44 || p.category == 45; });
    if (!Dress(look, ch, entry, has_outfit, log))
      return false;
    bool own_outfit = false;
    if (has_outfit && small) {
      log += " | entrance outfit " + outfit + ": ";
      own_outfit = Dress(look, ch, outfit, true, log);
    }
    for (size_t i = ch.root.kids.size(); i-- > 0;)
      if (ch.root.kids[i].name != entry && !(own_outfit && ch.root.kids[i].name == outfit))
        svrfmt::ArchiveRemove(ch.root, i);
    svrfmt::ArchiveTouch(ch.root);
    out = svrfmt::ArchiveSave(ch);
    if (has_outfit && !small) {
      svrfmt::Archive two;
      if (!svrfmt::ArchiveOpen(out, two, &err) || two.root.kids.empty() ||
          !svrfmt::ArchiveAdd(two.root, "EMD ", outfit, 0, svrfmt::ArchiveData(two.root.kids[0]), &err)) {
        log += " | entrance outfit " + outfit + " not made: " + err;
      } else {
        svrfmt::ArchiveTouch(two.root);
        out = svrfmt::ArchiveSave(two);
        log += " | entrance outfit " + outfit + ": the look";
      }
    }
    log += ", file " + std::to_string(out.size()) + " bytes";
    return true;
  }

private:
  // Puts the look on one of the file's attires. entrance: it is (or goes in place of) an entrance outfit, whose
  // biggest shipped one (101's) is smaller.
  bool Dress(const Look &look, svrfmt::Archive &ch, const std::string &entry, bool entrance, std::string &log) {
    char buf[200];
    std::string err;
    svrfmt::ArcNode *at = Kid(ch.root, entry);
    if (!at || !svrfmt::ArchiveExpand(*at)) {
      log += entry + " not read";
      return false;
    }
    const size_t most_drawn = entrance ? kMostOutfit : kMostDrawn;
    svrfmt::ArcNode *bodyn = KidId(*at, 0), *bundlen = KidId(*at, 10);
    svrfmt::Model body;
    std::vector<svrfmt::BundleTexture> bundle;
    if (!bodyn || !bundlen || !svrfmt::JboyRead(svrfmt::ArchiveData(*bodyn), body, &err) ||
        !svrfmt::BundleRead(svrfmt::ArchiveData(*bundlen), bundle)) {
      log += entry + ": body or textures not read " + err;
      return false;
    }
    // The body as it is, before anything is added.
    Star star;
    star.at = NodePlaces(body.nodes);
    star.lines = ZoneLines(star.at);
    AddSurface(star.surface, body.meshes, body.nodes);
    float eye[3];
    star.has_eyes = EyeSpot(body, eye);
    if (star.has_eyes)
      std::copy(eye, eye + 3, star.head.eye);
    star.has_head = star.has_eyes && MeasureHead(body, body.nodes, eye, star.head);
    const size_t own_meshes = body.meshes.size();
    size_t worn = 0;
    int seq = 0;
    bool boots = false;
    for (const auto &p : look.parts) {
      snprintf(buf, sizeof(buf), "%d:%d ", p.category, p.record);
      log += buf;
      const size_t before = body.meshes.size();
      const bool put = Wear(p, seq, star, body, bundle, log);
      if (put && p.category != 35)
        Follow(body, own_meshes, before);
      if (put)
        ++worn, ++seq, boots |= p.category == 35;
      log += "; ";
    }
    if (!worn) {
      log += "no part put on";
      return false;
    }
    const std::set<size_t> emptied = Hide(star, body, own_meshes, boots, log);
    const Bytes model = svrfmt::JboyWrite(body);
    // The textures only the body's emptied meshes draw (a covered muscle's flex map...): next to nothing.
    std::map<std::string, bool> needed;
    for (size_t i = 0; i < body.meshes.size(); ++i)
      for (const auto &pr : body.meshes[i].params)
        if (pr.type == 0x0f && pr.value.size() >= 4)
          if (const uint32_t v = Be32(pr.value.data()); v < body.textures.size())
            needed[Lower(body.textures[v])] |= !emptied.count(i);
    auto shrink = [](svrfmt::BundleTexture &t, int by) {
      svrfmt::DdsInfo info;
      svrfmt::Image img;
      if (!svrfmt::DdsInfoOf(t.data, info) || !svrfmt::DdsDecode(t.data, img) ||
          (info.format != svrfmt::DxtFormat::kDxt1 && info.format != svrfmt::DxtFormat::kDxt5))
        return false;
      t.data = svrfmt::DdsEncode(svrfmt::Resize(img, std::max(8, img.w / by), std::max(8, img.h / by)), info.format, true);
      return true;
    };
    for (auto &t : bundle)
      if (const auto it = needed.find(Lower(t.name)); it != needed.end() && !it->second && t.data.size() > 2000)
        shrink(t, 64);
    // No bigger than what the game ships (its biggest attires, unpacked: 272's textures and body, 338's whole): else
    // textures are halved: the muscles' flex maps first, then the parts' normals and masks, then their pictures.
    size_t rest = 0, textures = 0;
    for (const auto &k : at->kids)
      if (&k != bodyn && &k != bundlen)
        rest += svrfmt::ArchiveData(k).size();
    for (const auto &t : bundle)
      textures += t.data.size();
    auto fits = [&] {
      return textures <= kMostTextures && model.size() + textures <= most_drawn && model.size() + textures + rest <= kMostWhole;
    };
    int halved = 0;
    while (!fits()) {
      svrfmt::BundleTexture *big = nullptr;
      size_t score = 0;
      for (auto &t : bundle) {
        const size_t us = t.name.rfind('_');
        const std::string n = Lower(t.name);
        const bool flex = n.size() == 4 && n.rfind("mf", 0) == 0;  // MF01...: the muscles' creases when they bend
        if (t.data.size() < 6000 || (!flex && (n.rfind("lk", 0) != 0 || us == std::string::npos)))
          continue;
        const size_t sc = t.data.size() * (flex ? 6 : atoi(t.name.c_str() + us + 1) >= 1100 ? 3 : 1);
        if (sc > score)
          score = sc, big = &t;
      }
      if (!big)
        break;
      const size_t was = big->data.size();
      if (!shrink(*big, 2) || big->data.size() >= was)
        break;
      textures -= was - big->data.size();
      ++halved;
    }
    snprintf(buf, sizeof(buf), "body %zu K, textures %zu K, in all %zu K, %d halved; ", model.size() / 1024, textures / 1024,
             (model.size() + textures + rest) / 1024, halved);
    log += buf;
    if (!fits()) {
      log += "too big";
      return false;
    }
    svrfmt::ArchiveReplace(*bodyn, model);
    svrfmt::ArchiveReplace(*bundlen, svrfmt::BundleWrite(bundle));
    svrfmt::ArchiveTouch(*bodyn);
    svrfmt::ArchiveTouch(*bundlen);
    svrfmt::ArchiveTouch(*at);
    snprintf(buf, sizeof(buf), "%zu of %zu part(s), %zu meshes, %zu textures", worn, look.parts.size(),
             body.meshes.size(), body.textures.size());
    log += buf;
    return true;
  }

 private:
  struct Star {
    std::map<std::string, V3> at;
    std::array<Line, kZones> lines;
    Surface surface;
    Head head;
    bool has_eyes = false, has_head = false;
  };
  // The CAW a part was made for: a man's or a woman's.
  struct Caw {
    bool tried = false, ok = false, has_eyes = false, has_head = false;
    std::vector<svrfmt::Node> nodes;
    std::map<std::string, V3> at;
    std::array<Line, kZones> lines;
    Surface surface;
    Head head;
  };

  svrfmt::Archive *Ed(int category) {
    auto it = eds_.find(category);
    if (it != eds_.end())
      return it->second.get();
    auto a = std::make_unique<svrfmt::Archive>();
    Bytes b;
    char name[24];
    snprintf(name, sizeof(name), "pac/edit/ed%02d.pac", category);
    if (!read_(name, b) || !svrfmt::ArchiveOpen(b, *a, nullptr))
      a.reset();
    return (eds_[category] = std::move(a)).get();
  }
  const Bytes *Records(int category) {
    auto it = records_.find(category);
    if (it != records_.end())
      return it->second.empty() ? nullptr : &it->second;
    if (!menu_read_) {
      menu_read_ = true;
      Bytes b;
      if (read_("pac/edit/edit.pac", b) && svrfmt::ArchiveOpen(b, menu_, nullptr))
        if (svrfmt::ArcNode *m = Kid(menu_.root, "MENU"); m && svrfmt::ArchiveExpand(*m))
          if (svrfmt::ArcNode *l = KidId(*m, 0); l && svrfmt::ArchiveExpand(*l))
            lists_ = l;
    }
    svrfmt::ArcNode *c = lists_ ? KidId(*lists_, uint32_t(category)) : nullptr;
    Bytes &r = records_[category];
    if (c)
      r = svrfmt::ArchiveData(*c);
    return r.empty() ? nullptr : &r;
  }

  Caw &CawOf(bool woman) {
    Caw &c = caws_[woman];
    if (c.tried)
      return c;
    c.tried = true;
    std::string log;
    svrfmt::Archive *a = Ed(24);
    if (!a)
      return c;
    for (auto &e : a->root.kids) {  // (its skeleton: 122 nodes a man, 124 a woman)
      svrfmt::Model m;
      if (e.name[0] == 'M' && ReadModel(*a, e.name, 2017, m, log) && m.nodes.size() == (woman ? 124u : 122u)) {
        c.nodes = m.nodes;
        break;
      }
    }
    if (c.nodes.empty())
      return c;
    c.at = NodePlaces(c.nodes);
    c.lines = ZoneLines(c.at);
    a = Ed(2);  // his body: the list's first of his sex
    const Bytes *bodies = Records(2);
    if (!a || !bodies || bodies->size() < 12)
      return c;
    for (size_t i = 0; i < Le16(bodies->data()) && 12 + 72 * (i + 1) <= bodies->size(); ++i) {
      const uint8_t *r = bodies->data() + 12 + 72 * i;
      char name[8];
      snprintf(name, sizeof(name), "M%03X", unsigned(Le16(r + 12)));
      svrfmt::Model m;
      if ((r[23] == 2) != woman || !ReadModel(*a, name, 2002, m, log))
        continue;
      AddSurface(c.surface, m.meshes, c.nodes);
      for (uint32_t id : {2003u, 2004u, 2005u, 2006u}) {
        svrfmt::Model o;
        if (ReadModel(*a, name, id, o, log))
          AddSurface(c.surface, o.meshes, c.nodes);
      }
      c.ok = true;
      break;
    }
    // his eyes and face (heights near his head's)
    const float headb = c.at.count("Bip Head") ? c.at["Bip Head"].y : 0;
    float eye[3] = {};
    if (svrfmt::Archive *ea = Ed(5))
      for (auto &e : ea->root.kids) {
        svrfmt::Model m;
        float s[3];
        if (e.name[0] == 'M' && ReadModel(*ea, e.name, 2008, m, log) && EyeSpot(m, s) && std::fabs(s[1] - headb + 7.4f) < 3) {
          std::copy(s, s + 3, eye);
          c.has_eyes = true;
          std::copy(s, s + 3, c.head.eye);
          break;
        }
      }
    if (svrfmt::Archive *fa = c.has_eyes ? Ed(4) : nullptr)
      for (auto &e : fa->root.kids) {
        svrfmt::Model m;
        if (e.name[0] == 'M' && ReadModel(*fa, e.name, 2001, m, log) && m.nodes.size() == c.nodes.size() &&
            MeasureHead(m, m.nodes, eye, c.head)) {
          c.has_head = true;
          break;
        }
      }
    return c;
  }

  // How a part's model number finds its own texture ("all1").
  static uint32_t OwnTexture(uint32_t model) {
    static const std::map<uint32_t, uint32_t> t = {
        {2013, 1021}, {2014, 1021}, {2015, 1009}, {2016, 1016}, {2017, 1019}, {2018, 1020}, {2019, 1023}, {2020, 1024},
        {2021, 1025}, {2022, 1026}, {2023, 1011}, {2029, 1013}, {2030, 1014}, {2031, 1010}, {2033, 1015}, {2034, 1017},
        {2035, 1018}, {2036, 1022}, {2037, 1027}};
    auto it = t.find(model);
    return it == t.end() ? 0 : it->second;
  }
  static constexpr size_t kMostTextures = 2531 * 1024, kMostDrawn = 3206 * 1024, kMostOutfit = 3067 * 1024, kMostWhole = 17697266;
  // The CAW body's sheet: where each texture is.
  struct Area {
    uint32_t id;
    float u, v, w, h;
  };
  static constexpr Area kAreas[] = {{1002, 0, 0, .5f, .5f}, {1000, .5f, 0, .5f, .5f}, {1003, 0, .5f, .25f, .5f},
                                    {1004, .25f, .5f, .25f, .5f}, {1001, .5f, .5f, .5f, .5f}};
  static bool RightModel(uint32_t id) { return id == 2004 || id == 2013 || id == 2019 || id == 2021 || id == 2029; }
  static bool LeftModel(uint32_t id) { return id == 2005 || id == 2014 || id == 2020 || id == 2022 || id == 2030; }

  // Where the part goes on the superstar: its vertices, one list per mesh.
  void Fit(int category, const Caw &caw, const Star &star, const std::vector<svrfmt::Node> &nodes,
           std::vector<svrfmt::Mesh *> &meshes, std::string &log) {
    char buf[120];
    static const std::set<int> head = {14, 16, 19, 20, 44};
    if (category == 18 || head.count(category)) {
      const auto ch = caw.at.find("Bip Head"), sh = star.at.find("Bip Head");
      if (!caw.has_eyes || ch == caw.at.end() || sh == star.at.end()) {
        log += "(head not found, not fitted) ";
        return;
      }
      float s[3] = {1, 1, 1}, from[3] = {0, caw.head.eye[1], caw.head.eye[2]}, to[3] = {0, star.head.eye[1], star.head.eye[2]};
      if (!star.has_eyes) {  // (a mask over them: by the head's bone, the superstars' eyes being ~2 cm higher)
        to[1] = from[1] + sh->second.y - ch->second.y - 2;
        to[2] = from[2] + sh->second.z - ch->second.z;
        log += "(no eyes, by the bone) ";
      }
      if (category != 18 && caw.has_head && star.has_head) {
        const Head &a = caw.head, &b = star.head;
        s[0] = b.half / a.half;
        s[1] = (b.eye[1] - b.crown) / (a.eye[1] - a.crown);
        s[2] = (b.back - b.front) / (a.back - a.front);
        for (float &k : s)
          k = std::clamp(k, 0.94f, 1.07f);  // (hair in the skin's mesh measures too high)
        from[2] = (a.front + a.back) / 2;
        to[2] = (b.front + b.back) / 2;
      }
      for (auto *m : meshes) {
        for (auto &v : m->verts)
          for (int k = 0; k < 3; ++k)
            v.pos[k] = to[k] + (v.pos[k] - from[k]) * s[k];
        for (int k = 0; k < 3; ++k)
          m->sphere[k] = to[k] + (m->sphere[k] - from[k]) * s[k];
        m->sphere[3] *= std::max({s[0], s[1], s[2]});
      }
      snprintf(buf, sizeof(buf), "head: up %.2f, scale %.3f %.3f %.3f ", from[1] - to[1], s[0], s[1], s[2]);
      log += buf;
      return;
    }
    if (!caw.ok) {
      log += "(no CAW body, not fitted) ";
      return;
    }
    // Every vertex, those at one place joined (a mesh's seams, two meshes' edges stay closed).
    struct P {
      V3 p, u, base, move;
      float r = 0, surf = 0, own = 0;
      bool known = false, fixed = false;  // fixed: a boot's foot, as made
      std::set<int> next;
    };
    std::vector<P> ps;
    std::map<std::array<int, 3>, int> by;
    const auto nz = NodeZones(nodes, category == 35);
    std::vector<std::vector<int>> index(meshes.size());
    for (size_t mi = 0; mi < meshes.size(); ++mi) {
      const auto &m = *meshes[mi];
      const auto pz = PaletteZones(m, nz);
      for (size_t v = 0; v < m.verts.size(); ++v) {
        const V3 p = Pos(m.verts[v]);
        const std::array<int, 3> key = {int(std::lround(p.x * 50)), int(std::lround(p.y * 50)), int(std::lround(p.z * 50))};
        auto [it, fresh] = by.emplace(key, int(ps.size()));
        if (fresh) {
          P q;
          q.p = p;
          const int z = VertexZone(m, v, pz);
          const Line &cl = caw.lines[z], &sl = star.lines[z];
          if (z >= kFootL && !cl.empty() && !sl.empty()) {
            q.move = sl[0] - cl[0];
            q.known = q.fixed = true;
          }
          if (cl.size() < 2 || sl.size() != cl.size()) {
            ps.push_back(q);
            index[mi].push_back(it->second);
            continue;
          }
          const Along a = Nearest(cl, p);
          const V3 ca = At(cl, a);
          q.base = At(sl, a);
          const V3 d = p - ca;
          q.r = Len(d);
          q.move = q.base - ca;
          if (q.r > 0.5f) {
            q.u = d * (1 / q.r);
            q.own = Reach(caw.surface.tris[z], ca, q.u);
            q.surf = Reach(star.surface.tris[z], q.base, q.u);
            if (q.own > 0 && q.surf > 0 && std::fabs(q.surf - q.own) < 14) {
              q.known = true;
              q.move = q.move + q.u * (q.surf - q.own);
            }
          }
          ps.push_back(q);
        }
        index[mi].push_back(it->second);
      }
      for (const auto &st : m.strips)
        for (size_t i = 0; i + 1 < st.indices.size(); ++i)
          for (size_t j = i + 1; j < std::min(i + 3, st.indices.size()); ++j)
            if (st.indices[i] < index[mi].size() && st.indices[j] < index[mi].size()) {
              const int a = index[mi][st.indices[i]], b = index[mi][st.indices[j]];
              if (a != b && Len(ps[size_t(a)].p - ps[size_t(b)].p) < 25) {
                ps[size_t(a)].next.insert(b);
                ps[size_t(b)].next.insert(a);
              }
            }
    }
    size_t known = 0;
    for (const auto &q : ps)
      known += q.known;
    // The places without a surface take their neighbours' move; then everything is smoothed.
    std::vector<uint8_t> set(ps.size());
    for (size_t i = 0; i < ps.size(); ++i)
      set[i] = ps[i].known;
    if (known)
      for (int pass = 0; pass < 200; ++pass) {
        bool more = false;
        auto was = set;
        for (size_t i = 0; i < ps.size(); ++i) {
          if (was[i])
            continue;
          V3 sum;
          int n = 0;
          for (int k : ps[i].next)
            if (was[size_t(k)])
              sum = sum + ps[size_t(k)].move, ++n;
          if (n)
            ps[i].move = sum * (1.0f / float(n)), set[i] = 1, more = true;
        }
        if (!more)
          break;
      }
    for (int pass = 0; pass < 12; ++pass) {
      std::vector<V3> m2(ps.size());
      for (size_t i = 0; i < ps.size(); ++i) {
        V3 sum = ps[i].move * 2;
        float n = 2;
        for (int k : ps[i].next)
          sum = sum + ps[size_t(k)].move, n += 1;
        m2[i] = sum * (1 / n);
      }
      for (size_t i = 0; i < ps.size(); ++i)
        ps[i].move = m2[i];
    }
    // Never under the skin: what was outside the CAW's stays outside the superstar's.
    size_t pushed = 0;
    float lo = 1e9f, hi = -1e9f;
    for (auto &q : ps) {
      if (!q.known || q.fixed)
        continue;
      const float r = Dot(q.p + q.move - q.base, q.u);
      const float clear = std::clamp(q.r - q.own, 0.0f, 0.6f);
      if (q.r > q.own - 0.3f && r < q.surf + clear) {
        q.move = q.move + q.u * (q.surf + clear - r);
        ++pushed;
      }
      lo = std::min(lo, q.surf - q.own);
      hi = std::max(hi, q.surf - q.own);
    }
    for (size_t mi = 0; mi < meshes.size(); ++mi) {
      auto &m = *meshes[mi];
      float mx = 0;
      for (size_t v = 0; v < m.verts.size(); ++v) {
        const V3 d = ps[size_t(index[mi][v])].move;
        m.verts[v].pos[0] += d.x;
        m.verts[v].pos[1] += d.y;
        m.verts[v].pos[2] += d.z;
        mx = std::max(mx, Len(d));
      }
      m.sphere[3] += mx;
    }
    if (known)
      snprintf(buf, sizeof(buf), "body: %zu of %zu points measured, %.1f..%.1f cm, %zu kept out ", known, ps.size(), lo, hi, pushed);
    else
      snprintf(buf, sizeof(buf), "body: nothing measured ");
    log += buf;
  }

  // The clothes (the meshes from `first`) bend as the skin under them: a CAW's cloth has other weights than a
  // superstar's skin (his belly: Bip Spine 0.29 against 0.54), and as soon as he moved the two came apart
  // (2026-12-22). A cloth's point takes the weights of the nearest place of the body's own surface, less
  // and less from 3 to 9 cm away (a loose cloth keeps its own).
  static void Follow(svrfmt::Model &body, size_t own, size_t first) {
    using Bones = std::map<int, float>;  // (node + 1 -> weight)
    const auto nz = NodeZones(body.nodes);
    auto bones = [](const svrfmt::Mesh &m, size_t v) {
      Bones b;
      for (const auto &inf : m.weights)
        if (v < inf.size() && inf[v].weight > 0 && inf[v].bones[0] < m.palette.size())
          b[m.palette[inf[v].bones[0]]] += inf[v].weight;
      return b;
    };
    struct Tri {
      V3 p[3];
      float lo[3], hi[3];
      size_t mesh;
      std::array<uint16_t, 3> v;
      int zone;
    };
    std::vector<Tri> tris;
    for (size_t mi = 0; mi < own; ++mi) {
      const auto &m = body.meshes[mi];
      if (m.shader.rfind("yCh_skin", 0) != 0 && m.shader != "yCh_gear")
        continue;
      const auto pz = PaletteZones(m, nz);
      for (const auto &f : Triangles(m)) {
        Tri t{{Pos(m.verts[f[0]]), Pos(m.verts[f[1]]), Pos(m.verts[f[2]])}, {}, {}, mi, f, VertexZone(m, f[0], pz)};
        for (int k = 0; k < 3; ++k) {
          const float c[3] = {m.verts[f[0]].pos[k], m.verts[f[1]].pos[k], m.verts[f[2]].pos[k]};
          t.lo[k] = *std::min_element(c, c + 3);
          t.hi[k] = *std::max_element(c, c + 3);
        }
        tris.push_back(t);
      }
    }
    // The nearest place of a triangle, as its corners' shares.
    auto nearest = [](const Tri &t, V3 p, float share[3]) {
      auto edge = [&](int i, int j, float out[3]) {
        const V3 d = t.p[j] - t.p[i];
        const float dd = Dot(d, d), k = dd > 1e-9f ? std::clamp(Dot(p - t.p[i], d) / dd, 0.0f, 1.0f) : 0.0f;
        out[0] = out[1] = out[2] = 0;
        out[i] = 1 - k;
        out[j] = k;
        return Len(p - (t.p[i] + d * k));
      };
      const V3 e1 = t.p[1] - t.p[0], e2 = t.p[2] - t.p[0], n = Cross(e1, e2), q = p - t.p[0];
      const float nn = Dot(n, n);
      if (nn > 1e-9f) {
        const float b = Dot(Cross(q, e2), n) / nn, c = Dot(Cross(e1, q), n) / nn;
        if (b >= 0 && c >= 0 && b + c <= 1) {
          share[0] = 1 - b - c, share[1] = b, share[2] = c;
          return std::fabs(Dot(q, n)) / std::sqrt(nn);
        }
      }
      float best = 1e9f, one[3];
      for (int i = 0; i < 3; ++i)
        if (const float d = edge(i, (i + 1) % 3, one); d < best)
          best = d, std::copy(one, one + 3, share);
      return best;
    };
    constexpr float kNear = 3, kFar = 9;
    for (size_t mi = first; mi < body.meshes.size(); ++mi) {
      auto &m = body.meshes[mi];
      if (m.weights.empty() || m.shader != "yCh_gear")
        continue;
      const auto pz = PaletteZones(m, nz);
      std::vector<Bones> want(m.verts.size());
      std::map<int, float> total;
      for (size_t v = 0; v < m.verts.size(); ++v) {
        want[v] = bones(m, v);
        const int z = VertexZone(m, v, pz);
        const V3 p = Pos(m.verts[v]);
        float best = kFar, share[3] = {};
        const Tri *from = nullptr;
        if (z != kHead)
          for (const auto &t : tris) {
            // (never the other leg's or arm's skin)
            if (t.zone != z && t.zone != kTorso && z != kTorso)
              continue;
            bool far = false;
            for (int k = 0; k < 3; ++k)
              far |= m.verts[v].pos[k] < t.lo[k] - best || m.verts[v].pos[k] > t.hi[k] + best;
            float one[3];
            if (far)
              continue;
            if (const float d = nearest(t, p, one); d < best)
              best = d, from = &t, std::copy(one, one + 3, share);
          }
        if (from) {
          const float k = std::clamp((kFar - best) / (kFar - kNear), 0.0f, 1.0f);
          Bones b;
          for (const auto &[n, w] : want[v])
            b[n] += w * (1 - k);
          for (int c = 0; c < 3; ++c)
            for (const auto &[n, w] : bones(body.meshes[from->mesh], from->v[size_t(c)]))
              b[n] += w * share[c] * k;
          want[v] = std::move(b);
        }
        for (const auto &[n, w] : want[v])
          total[n] += w;
      }
      // At most 20 bones a mesh (the game's palette): a little used one's points go to its nearest kept ancestor.
      std::vector<std::pair<float, int>> order;
      for (const auto &[n, w] : total)
        order.push_back({w, n});
      std::sort(order.rbegin(), order.rend());
      if (order.empty())
        continue;
      if (order.size() > 20)
        order.resize(20);
      std::vector<int32_t> palette;
      for (const auto &o : order)
        palette.push_back(o.second);
      auto slot = [&](int node) {
        for (int depth = 0; node > 0 && size_t(node) <= body.nodes.size() && depth < 64;
             node = body.nodes[size_t(node) - 1].parent + 1, ++depth)
          for (size_t i = 0; i < palette.size(); ++i)
            if (palette[i] == node)
              return int(i);
        return 0;
      };
      const size_t layers = std::max<size_t>(m.weights.size(), 4);
      std::vector<std::vector<svrfmt::Weight>> out(layers, std::vector<svrfmt::Weight>(m.verts.size()));
      for (size_t v = 0; v < m.verts.size(); ++v) {
        std::map<int, float> by;
        for (const auto &[n, w] : want[v])
          by[slot(n)] += w;
        std::vector<std::pair<float, int>> l;
        for (const auto &[i, w] : by)
          l.push_back({w, i});
        std::sort(l.rbegin(), l.rend());
        if (l.size() > 4)
          l.resize(4);
        float sum = 0;
        for (const auto &x : l)
          sum += x.first;
        for (size_t j = 0; j < layers; ++j)
          out[j][v] = {{uint8_t(j < l.size() ? l[j].second : l.empty() ? 0 : l[0].second), 0, 0, 0},
                       j < l.size() && sum > 0 ? l[j].first / sum : j ? 0.0f : 1.0f};
      }
      m.palette = std::move(palette);
      m.weights = std::move(out);
    }
  }

  // Takes out the body's own triangles the clothes cover, but near what is still seen; under boots: its feet.
  std::set<size_t> Hide(const Star &star, svrfmt::Model &body, size_t own, bool boots, std::string &log) {
    Surface cloth;
    AddSurface(cloth, std::vector<svrfmt::Mesh>(body.meshes.begin() + std::ptrdiff_t(own), body.meshes.end()), body.nodes);
    const auto nz = NodeZones(body.nodes), nzf = NodeZones(body.nodes, true);
    std::vector<std::vector<uint8_t>> hid(own);
    std::vector<std::vector<float>> over(own);  // the cloth above the covered skin (under 0: the skin comes through)
    std::vector<V3> seen;
    const auto hb = star.at.find("Bip Head");
    const float base_of_head = hb == star.at.end() ? 0.0f : hb->second.y;  // (the neck, below it, goes with the torso)
    for (size_t mi = 0; mi < own; ++mi) {
      const auto &m = body.meshes[mi];
      hid[mi].assign(m.verts.size(), 0);
      over[mi].assign(m.verts.size(), 99);
      const bool skin = m.shader.rfind("yCh_skin", 0) == 0;
      if (!skin && m.shader != "yCh_gear")
        continue;
      const auto pz = PaletteZones(m, nz), pzf = PaletteZones(m, nzf);
      for (size_t v = 0; v < m.verts.size(); ++v) {
        const V3 p = Pos(m.verts[v]);
        const int z = VertexZone(m, v, pz);
        if (boots && VertexZone(m, v, pzf) >= kFootL) {
          hid[mi][v] = 2;
          continue;
        }
        if (z != kHead && star.lines[z].size() >= 2 && !cloth.tris[z].empty()) {
          const V3 base = At(star.lines[z], Nearest(star.lines[z], p)), d = p - base;
          const float r = Len(d);
          if (r > 0.5f && Reach(cloth.tris[z], base, d * (1 / r)) > r - 2)
            hid[mi][v] = 1;
        }
        // Along the skin's own direction too (the crotch, the shoulders: no straight way from the bone).
        if (z != kHead || p.y > base_of_head) {
          const V3 n = Outward(m.verts[v]);
          if (const float l = Len(n); l > 0.1f) {
            const V3 u = n * (1 / l), o = p - u * 5.0f;
            float g = 0;
            for (int c = 0; c < kZones; ++c) {
              // (a zone and the torso beside it; never the other leg's or arm's: one knee pad would hide the other knee)
              const bool near = c == z || c == kTorso || z == kTorso;
              if (near && c != kHead)
                g = std::max(g, Reach(cloth.tris[c], o, u, 13));
            }
            if (g > 0) {
              hid[mi][v] = 1;
              over[mi][v] = g - 5;
            }
          }
        }
        if (!hid[mi][v])
          seen.push_back(p);
      }
    }
    size_t out = 0;
    std::set<size_t> emptied;
    for (size_t mi = 0; mi < own; ++mi) {
      auto &m = body.meshes[mi];
      if (std::none_of(hid[mi].begin(), hid[mi].end(), [](uint8_t h) { return h != 0; }))
        continue;
      for (size_t v = 0; v < m.verts.size(); ++v)
        if (hid[mi][v] == 1) {
          const V3 p = Pos(m.verts[v]);
          if (std::any_of(seen.begin(), seen.end(), [&](V3 s) { const V3 d = s - p; return Dot(d, d) < 3.0f * 3.0f; }))
            hid[mi][v] = 0;
          // (kept near an edge, but under the cloth: pressed in a little)
          if (!hid[mi][v] && over[mi][v] < 0.7f)
            for (int k = 0; k < 3; ++k)
              m.verts[v].pos[k] += m.verts[v].normal[k] * (0.7f - over[mi][v]);
        }
      const auto all = Triangles(m);
      std::vector<std::array<uint16_t, 3>> kept;
      for (const auto &f : all)
        if (!hid[mi][f[0]] || !hid[mi][f[1]] || !hid[mi][f[2]])
          kept.push_back(f);
      if (kept.size() == all.size())
        continue;
      out += all.size() - kept.size();
      if (kept.empty())  // (never an empty mesh)
        kept.push_back({0, 0, 0}), emptied.insert(mi);
      svrfmt::Strip st = m.strips[0];
      st.prim = 6;
      st.indices = svrfmt::TrianglesToStrip(kept);
      m.strips.assign(1, std::move(st));
    }
    if (out)
      log += std::to_string(out) + " covered triangles of the body out; ";
    return emptied;
  }

  // Only the points its triangles use.
  static void Compact(svrfmt::Mesh &m) {
    std::vector<int> to(m.verts.size(), -1);
    size_t n = 0;
    for (const auto &st : m.strips)
      for (const uint16_t i : st.indices)
        if (i < to.size())
          to[i] = 0;
    for (int &t : to)
      if (t == 0)
        t = int(n++);
    if (n == m.verts.size())
      return;
    auto pack = [&](auto &v) {
      if (v.size() != to.size())
        return;
      for (size_t i = 0; i < to.size(); ++i)
        if (to[i] >= 0)
          v[size_t(to[i])] = v[i];
      v.resize(n);
    };
    pack(m.verts);
    pack(m.uvs);
    pack(m.tangents);
    for (auto &w : m.weights)
      pack(w);
    for (auto &st : m.strips)
      for (uint16_t &i : st.indices)
        if (i < to.size())
          i = uint16_t(to[i]);
  }

  bool Wear(const PartWorn &p, int seq, const Star &star, svrfmt::Model &body, std::vector<svrfmt::BundleTexture> &bundle,
            std::string &log) {
    if (!PartSupported(p.category)) {
      log += "painted on the skin, not put on";
      return false;
    }
    const Bytes *recs = Records(p.category);
    if (!recs || recs->size() < 12 || p.record < 0 || p.record >= Le16(recs->data()) ||
        12 + 72 * size_t(p.record + 1) > recs->size()) {
      log += "not in the list";
      return false;
    }
    const uint8_t *r = recs->data() + 12 + 72 * size_t(p.record);
    const int mno = Le16(r + 12), tno = Le16(r + 14);
    const bool woman = r[23] == 2;
    if (mno == 0xFFFF) {
      log += "painted on the skin, not put on";
      return false;
    }
    char mname[8], tname[8], buf[120];
    snprintf(mname, sizeof(mname), "M%03X", mno);
    snprintf(tname, sizeof(tname), "T%03X", tno);
    svrfmt::Archive *ed = Ed(p.category);
    svrfmt::ArcNode *me = ed ? Kid(ed->root, mname) : nullptr, *te = ed ? Kid(ed->root, tname) : nullptr;
    if (!me || !te || !svrfmt::ArchiveExpand(*me) || !svrfmt::ArchiveExpand(*te)) {
      log += std::string("no ") + mname + " / " + tname;
      return false;
    }
    Caw &caw = CawOf(woman);
    snprintf(buf, sizeof(buf), "(%s/%s%s) ", mname, tname, woman ? ", a woman's" : "");
    log += buf;

    // Its palette entries' colours.
    Tint tint;
    tint.opacity = uint8_t(p.opacity);
    if (!p.colours.empty())
      for (int c = 0; c < 3; ++c)
        tint.base[c] = uint8_t(float((p.colours[0] >> (16 - 8 * c)) & 255) * 0.85f);
    const uint8_t over = r[26];  // bit z: the zone z; bit 4: the entries after the zones
    int start = 0;
    for (size_t z = 0; z < 5; ++z) {
      if (z < 4 && !r[z]) {
        z = 3;  // (no more zones: what is left)
        continue;
      }
      const int end = z < 4 ? r[z] : 255;
      const bool laid = (over >> z) & 1;
      const uint32_t c = z < 4 && z < p.colours.size() ? p.colours[z] : 0xFFFFFFFF;
      for (int i = start; i <= end; ++i) {
        tint.of[size_t(i)] = {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c),
                              uint8_t((c >> 24) * uint32_t(laid ? 255 : p.opacity) / 255)};
        tint.over[size_t(i)] = laid;
      }
      start = end + 1;
    }

    // Its models (20xx).
    struct Piece {
      uint32_t id;
      svrfmt::Model m;
      std::vector<svrfmt::Mesh> meshes;
    };
    std::vector<Piece> pieces;
    std::string part_name = "look";
    Bytes part_info(16, 0);
    for (auto &k : me->kids) {
      if (k.id < 2002 || k.id > 2037 || k.id == 2032 || (k.id > 2006 && !OwnTexture(k.id)))
        continue;
      if ((p.side == 1 && RightModel(k.id)) || (p.side == 2 && LeftModel(k.id)))
        continue;
      Piece pc;
      pc.id = k.id;
      if (!svrfmt::JboyRead(svrfmt::ArchiveData(k), pc.m, nullptr))
        continue;
      for (const auto &x : pc.m.meshes)
        if (x.shader.rfind("yCh_skin", 0) != 0 && x.shader.rfind("yCh_", 0) == 0 && !x.verts.empty())
          pc.meshes.push_back(x);
      if (pc.meshes.empty())
        continue;
      if (!pc.m.parts.empty()) {
        part_name = pc.m.parts[0].name;
        part_info = pc.m.parts[0].info;
      }
      pieces.push_back(std::move(pc));
    }
    if (pieces.empty()) {
      log += "no model of its own";
      return false;
    }

    // Textures: made once each, named lk<n>_<number>.
    std::map<uint32_t, std::string> made;
    std::vector<Area> cuts;  // (numbered 1050, 1051...)
    std::map<uint32_t, svrfmt::Image> pictures;  // the diffuses, for their holes
    auto texture = [&](uint32_t id) -> std::string {  // "" : the part hasn't it
      auto it = made.find(id);
      if (it != made.end())
        return it->second;
      std::string &name = made[id];
      svrfmt::Image img;
      if (id % 100 >= 50) {  // (several zones of the body's sheet: the piece of it the mesh uses)
        const Area &cut = cuts[id % 100 - 50];
        const int size = id < 1100 ? 1024 : 512, W = int(cut.w * size), H = int(cut.h * size);
        const int left = int(cut.u * size), top = int(cut.v * size);
        bool any = false;
        img.w = W;
        img.h = H;
        for (int i = 0; i < W * H; ++i)
          img.rgba.insert(img.rgba.end(), {128, 128, 255, uint8_t(id < 1100 ? 0 : 14)});
        for (const auto &ar : kAreas) {
          svrfmt::ArcNode *k = KidId(*te, id / 100 * 100 + ar.id - 1000);
          svrfmt::Image one;
          if (!k || !TgaDecode(svrfmt::ArchiveData(*k), one, id < 1100 ? &tint : nullptr))
            continue;
          const int w = int(ar.w * size), h = int(ar.h * size), x0 = int(ar.u * size), y0 = int(ar.v * size);
          if (one.w != w || one.h != h)
            one = svrfmt::Resize(one, w, h);
          const int l = std::max(left, x0), r = std::min(left + W, x0 + w);
          for (int y = std::max(top, y0); y < std::min(top + H, y0 + h) && l < r; ++y, any = true)
            std::copy_n(&one.rgba[(size_t(y - y0) * w + (l - x0)) * 4], size_t(r - l) * 4,
                        &img.rgba[(size_t(y - top) * W + (l - left)) * 4]);
        }
        if (!any)
          return name;
      } else {
        svrfmt::ArcNode *k = KidId(*te, id);
        if (!k || !TgaDecode(svrfmt::ArchiveData(*k), img, id < 1100 ? &tint : nullptr))
          return name;
      }
      if (id < 1100)
        pictures[id] = img;
      char nm[16];
      snprintf(nm, sizeof(nm), "lk%d_%u", seq, id);
      name = nm;
      bool solid = true;
      for (size_t i = 3; i < img.rgba.size() && solid; i += 4)
        solid = img.rgba[i] >= 250;
      bundle.push_back({name, "dds", svrfmt::DdsEncode(img, solid ? svrfmt::DxtFormat::kDxt1 : svrfmt::DxtFormat::kDxt5, true)});
      return name;
    };
    auto white = [&]() -> std::string {
      if (std::none_of(bundle.begin(), bundle.end(), [](const auto &b) { return b.name == "lk_white"; })) {
        svrfmt::Image img;
        img.w = img.h = 16;
        img.rgba.assign(16 * 16 * 4, 255);
        bundle.push_back({"lk_white", "dds", svrfmt::DdsEncode(img, svrfmt::DxtFormat::kDxt5, true)});
      }
      return "lk_white";
    };
    auto flat = [&]() -> std::string {
      if (std::none_of(bundle.begin(), bundle.end(), [](const auto &b) { return b.name == "lk_flat"; })) {
        svrfmt::Image img;
        img.w = img.h = 16;
        for (int i = 0; i < 16 * 16; ++i)
          img.rgba.insert(img.rgba.end(), {128, 128, 255, 14});
        bundle.push_back({"lk_flat", "dds", svrfmt::DdsEncode(img, svrfmt::DxtFormat::kDxt5, true)});
      }
      return "lk_flat";
    };
    auto texIndex = [&](const std::string &name) {
      for (size_t i = 0; i < body.textures.size(); ++i)
        if (IEq(body.textures[i], name))
          return uint32_t(i);
      body.textures.push_back(name);
      return uint32_t(body.textures.size() - 1);
    };

    std::vector<svrfmt::Mesh> done;
    for (auto &pc : pieces) {
      const std::vector<svrfmt::Node> &nodes = pc.m.nodes.empty() ? caw.nodes : pc.m.nodes;
      std::vector<svrfmt::Mesh *> fit;
      std::vector<svrfmt::Mesh> keep;
      for (auto &m : pc.meshes) {
        // The sheet it is drawn with: its own, or a zone of the body's.
        bool sheet = false, own = false;
        for (const auto &pr : m.params)
          if (pr.type == 0x0f && pr.value.size() >= 4) {
            const uint32_t v = Be32(pr.value.data());
            if (v < pc.m.textures.size()) {
              sheet |= IEq(pc.m.textures[v], "all0");
              own |= IEq(pc.m.textures[v], "all1");
            }
          }
        uint32_t tex = own ? OwnTexture(pc.id) : 0;
        if (!own && sheet && !m.uvs.empty()) {
          float u0 = 9, u1 = -9, v0 = 9, v1 = -9;
          for (const auto &u : m.uvs) {
            u0 = std::min(u0, u[0]), u1 = std::max(u1, u[0]);
            v0 = std::min(v0, u[1]), v1 = std::max(v1, u[1]);
          }
          const float cu = (u0 + u1) / 2, cv = (v0 + v1) / 2;
          for (const auto &ar : kAreas)
            if (cu >= ar.u && cu < ar.u + ar.w && cv >= ar.v && cv < ar.v + ar.h && u0 > ar.u - .03f && u1 < ar.u + ar.w + .03f &&
                v0 > ar.v - .03f && v1 < ar.v + ar.h + .03f) {
              tex = ar.id;
              for (auto &u : m.uvs) {
                u[0] = (u[0] - ar.u) / ar.w;
                u[1] = (u[1] - ar.v) / ar.h;
              }
            }
          if (!tex) {
            auto span = [](float lo, float hi, float &at, float &size) {  // quarters of the sheet: 1, 2 or 4 of them
              const int a = std::clamp(int((lo + .005f) * 4), 0, 3), b = std::clamp(int(std::ceil((hi - .005f) * 4)), a + 1, 4);
              const int n = b - a > 2 ? 4 : b - a;
              at = n == 4 ? 0 : float(a) / 4;
              size = float(n) / 4;
            };
            Area cut{};
            span(u0, u1, cut.u, cut.w);
            span(v0, v1, cut.v, cut.h);
            size_t k = 0;
            while (k < cuts.size() && (cuts[k].u != cut.u || cuts[k].v != cut.v || cuts[k].w != cut.w || cuts[k].h != cut.h))
              ++k;
            if (k == cuts.size())
              cuts.push_back(cut);
            tex = 1050 + uint32_t(k);
            for (auto &u : m.uvs) {
              u[0] = (u[0] - cut.u) / cut.w;
              u[1] = (u[1] - cut.v) / cut.h;
            }
          }
        }
        if (!tex || texture(tex).empty()) {
          snprintf(buf, sizeof(buf), "(a mesh of %u without texture %u left out) ", pc.id, tex);
          log += buf;
          continue;
        }
        // Where a piece of the body's sheet has no cloth (the picture is clear there), a CAW shows his skin: the
        // superstar shows his own. A net or a lace (holes everywhere) stays whole: this shader has no see-through.
        if (!own)
          if (const auto it = pictures.find(tex); it != pictures.end() && it->second.w > 0) {
            const svrfmt::Image &im = it->second;
            auto clear = [&](float u, float v) {
              const int x = std::clamp(int(u * im.w), 0, im.w - 1), y = std::clamp(int(v * im.h), 0, im.h - 1);
              return im.rgba[(size_t(y) * im.w + x) * 4 + 3] < 100;
            };
            size_t flips = 0;
            for (int y = 0; y < im.h; y += 8)
              for (int x = 4; x < im.w; ++x)
                flips += (im.rgba[(size_t(y) * im.w + x) * 4 + 3] < 100) != (im.rgba[(size_t(y) * im.w + x - 1) * 4 + 3] < 100);
            const float most = flips * 8 >= size_t(im.h) * 19 ? 0.95f : 0.5f;
            const auto all = Triangles(m);
            std::vector<std::array<uint16_t, 3>> kept;
            for (const auto &f : all) {
              const auto &a = m.uvs[f[0]], &b = m.uvs[f[1]], &c = m.uvs[f[2]];
              int holes = 0, n = 0;
              for (int i = 0; i < 6; ++i)
                for (int j = 0; i + j < 6; ++j, ++n) {
                  const float s = (float(i) + .33f) / 6, t = (float(j) + .33f) / 6;
                  holes += clear(a[0] + (b[0] - a[0]) * s + (c[0] - a[0]) * t, a[1] + (b[1] - a[1]) * s + (c[1] - a[1]) * t);
                }
              if (float(holes) < most * float(n))
                kept.push_back(f);
            }
            if (kept.empty())
              continue;
            if (kept.size() != all.size()) {
              svrfmt::Strip st = m.strips[0];
              st.prim = 6;
              st.indices = svrfmt::TrianglesToStrip(kept);
              m.strips.assign(1, std::move(st));
            }
          }
        const std::string dif = texture(tex), nor = texture(tex + 100), mas = texture(tex + 200);
        for (auto &pr : m.params) {
          if (pr.type != 0x0f || pr.value.size() < 4)
            continue;
          const uint32_t v = Be32(pr.value.data());
          if (v >= pc.m.textures.size())
            continue;
          const std::string &name = pc.m.textures[v];
          std::string want = name;  // cube_light, noise, sweat_bump: the game's own
          if (IEq(name, "all0") || IEq(name, "all1"))
            want = dif;
          else if (IEq(name, "all0_n") || IEq(name, "all1_n"))
            want = nor.empty() ? flat() : nor;
          else if (IEq(name, "all0_m") || IEq(name, "all1_m"))
            want = mas.empty() ? white() : mas;
          else if (IEq(name, "CUBEMAP"))
            want = "cubemap_eyes";  // (the superstar's own environment map: a CAW's isn't in his model)
          const uint32_t idx = texIndex(want);
          for (int b = 0; b < 4; ++b)
            pr.value[size_t(b)] = uint8_t(idx >> (24 - 8 * b));
        }
        keep.push_back(std::move(m));
      }
      for (auto &m : keep) {
        Compact(m);
        fit.push_back(&m);
      }
      if (fit.empty())
        continue;
      Fit(p.category, caw, star, nodes, fit, log);
      // Its palette by node name; a loose lock the superstar hasn't (hira_...): the bone that carries it.
      for (auto &m : keep) {
        bool ok = true;
        for (auto &pal : m.palette) {
          int at = -1;
          for (int j = pal - 1, depth = 0; j >= 0 && size_t(j) < nodes.size() && at < 0 && depth < 64;
               j = nodes[size_t(j)].parent, ++depth)
            for (size_t n = 0; n < body.nodes.size() && at < 0; ++n)
              if (body.nodes[n].name == nodes[size_t(j)].name)
                at = int(n);
          ok &= at >= 0;
          pal = at + 1;
        }
        if (ok)
          done.push_back(std::move(m));
        else
          log += "(a mesh without a bone left out) ";
      }
    }
    if (done.empty()) {
      log += "nothing left to put on";
      return false;
    }
    svrfmt::Part np;
    np.name = part_name;
    np.info = part_info;
    np.meshes = uint32_t(done.size());
    body.parts.push_back(np);
    for (auto &m : done)
      body.meshes.push_back(std::move(m));
    snprintf(buf, sizeof(buf), "%u mesh(es)", np.meshes);
    log += buf;
    return true;
  }

  ReadGame read_;
  std::map<int, std::unique_ptr<svrfmt::Archive>> eds_;
  std::map<int, Bytes> records_;
  svrfmt::Archive menu_;
  svrfmt::ArcNode *lists_ = nullptr;
  bool menu_read_ = false;
  Caw caws_[2];
};

// What a CAW wears in an attire (0-2), from its save file (read only): the parts that are models of their own.
bool CawParts(const std::filesystem::path &file, int attire, std::vector<PartWorn> &out) {
  std::ifstream f(file, std::ios::binary);
  const Bytes b{std::istreambuf_iterator<char>(f), {}};
  if (attire < 0 || attire > 2 || b.size() < 0x14 + 3 * 4704)
    return false;
  for (int s = 0; s < 56; ++s) {
    const uint8_t *p = &b[0x14 + size_t(attire) * 4704 + size_t(s) * 84];
    if (Be16(p) == 0xFFFF || !PartSupported(p[2]))
      continue;
    PartWorn w;
    w.record = Be16(p);
    w.category = p[2];
    w.opacity = p[6];
    w.side = p[8] <= 2 ? p[8] : 0;
    for (int c = 0; c < 4; ++c)
      w.colours.push_back(Be32(p + 24 + 4 * c));
    out.push_back(std::move(w));
  }
  return true;
}

// superstar_looks.txt; the lines of one superstar's attire make one look.
std::vector<Look> ReadLooks(std::istream &in, const std::filesystem::path &saves, std::string &log) {
  std::vector<Look> looks;
  std::string line;
  for (int no = 1; std::getline(in, line); ++no) {
    std::istringstream words(line);
    std::string w;
    int superstar = 0, attire = 1, from = 1;
    std::string caw, props;
    PartWorn part;
    while (words >> w && w[0] != '#') {
      const size_t eq = w.find('=');
      const std::string k = w.substr(0, eq), v = eq == std::string::npos ? "" : w.substr(eq + 1);
      if (k == "superstar")
        superstar = atoi(v.c_str());
      else if (k == "attire")
        attire = atoi(v.c_str());
      else if (k == "part")
      {
        part.category = atoi(v.c_str());
        const size_t c = v.find(':');
        part.record = c == std::string::npos ? -1 : atoi(v.c_str() + c + 1);
      }
      else if (k == "entrance_props")
        props = v;
      else if (k == "side")
        part.side = atoi(v.c_str());
      else if (k == "caw")
        caw = v;
      else if (k == "from")
        from = atoi(v.c_str());
      else if (k == "colour") {
        std::istringstream cs(v);
        for (std::string c; std::getline(cs, c, ',') && part.colours.size() < 4;)
          part.colours.push_back(0xFF000000u | uint32_t(strtoul(c.c_str(), nullptr, 16)));
      }
    }
    if (!superstar)
      continue;
    std::vector<PartWorn> parts;
    if (!caw.empty()) {
      const bool number = caw.size() <= 2 && std::all_of(caw.begin(), caw.end(), [](char c) { return c >= '0' && c <= '9'; });
      if (!number || !CawParts(saves / ((caw.size() < 2 ? "0" + caw : caw) + "CreateSuperStar.cas") / "SaveData.Dat", from - 1, parts))
        log += "line " + std::to_string(no) + ": CAW " + caw + " not read; ";
    } else if (part.category) {
      parts.push_back(part);
    }
    if (!props.empty() && props != "keep" && props != "remove")
      log += "line " + std::to_string(no) + ": entrance_props is keep or remove; ";
    if (superstar < 50 || superstar >= 373 || attire < 1 || attire > 4 || (parts.empty() && props.empty())) {
      log += "line " + std::to_string(no) + ": nothing to do; ";
      continue;
    }
    auto it = std::find_if(looks.begin(), looks.end(), [&](const auto &l) { return l.superstar == superstar && l.attire == attire; });
    if (it == looks.end())
      it = looks.insert(looks.end(), Look{superstar, attire, {}});
    it->parts.insert(it->parts.end(), parts.begin(), parts.end());
    if (!props.empty())
      it->keep_props = props == "keep";
  }
  looks.erase(std::remove_if(looks.begin(), looks.end(), [](const auto &l) { return l.parts.empty(); }), looks.end());
  return looks;
}

// The Create a Superstar menus' own pictures, for the native page: casThumb.pac, entry %04X (the category) -> PACH
// {record: BPE DDS, 256 x 128 DXT1, shown square}, one for each record. The parts' categories are kept once read (12 MB, packed).
class Pictures {
 public:
  explicit Pictures(std::function<bool(const std::string &, Bytes &)> read) : read_(std::move(read)) {}
  bool Get(int category, int record, svrfmt::Image &img) {
    if (!tried_) {  // (the whole file at once: 0.3 s, better when the page opens than at each PART)
      tried_ = true;
      Bytes b;
      svrfmt::Archive a;
      if (read_("pac/edit/casThumb.pac", b) && svrfmt::ArchiveOpen(b, a, nullptr))
        for (int c = 0; c < 100; ++c) {
          char name[8];
          snprintf(name, sizeof(name), "%04X", unsigned(c));
          if (svrfmt::ArcNode *n = PartSupported(c) ? Kid(a.root, name) : nullptr)
            known_[c] = std::move(*n);
        }
    }
    const auto it = known_.find(category);
    if (it == known_.end() || !svrfmt::ArchiveExpand(it->second))
      return false;
    const svrfmt::ArcNode *n = KidId(it->second, uint32_t(record));
    return n && svrfmt::DdsDecode(svrfmt::ArchiveData(*n), img) && img.w > 0 && img.h > 0 &&
           img.rgba.size() == size_t(img.w) * img.h * 4;
  }

 private:
  std::function<bool(const std::string &, Bytes &)> read_;
  std::map<int, svrfmt::ArcNode> known_;
  bool tried_ = false;
};

}  // namespace looks

#ifndef WWE12_LOOKS_OFFLINE

REXCVAR_DEFINE_BOOL(wwe12_superstar_looks, true, "WWE12",
                    "SUPERSTAR LOOKS: Create a Superstar parts worn by the game's superstars, made at startup from "
                    "superstar_looks.txt (the save is only read)");

// The looks served: {superstar, attire 0-3, clothes or a hat, glasses}, for his entrance's own hat or glasses, props of
// its script (wwe12_arena_pages.cpp).
static std::vector<std::array<int, 4>> g_worn;
const std::vector<std::array<int, 4>> &Wwe12SuperstarLooksWorn() { return g_worn; }

// For the native page (wwe12_looks_page.cpp), kept from startup.
static std::function<bool(const std::string &, svrfmt::Bytes &)> g_read_game;
static std::function<bool(const std::string &, uint32_t, svrfmt::Bytes &)> g_read_head;  // a file's first bytes
static std::filesystem::path g_user_root;
bool Wwe12LooksReadGame(const std::string &rel, std::vector<uint8_t> &out) { return g_read_game && g_read_game(rel, out); }
const std::filesystem::path &Wwe12LooksFolder() { return g_user_root; }
std::vector<int> Wwe12LooksRecords(int category, bool woman) {
  static looks::Builder builder([](const std::string &rel, svrfmt::Bytes &out) { return Wwe12LooksReadGame(rel, out); });
  return builder.List(category, woman);
}
bool Wwe12LooksPicture(int category, int record, int &w, int &h, std::vector<uint8_t> &rgba) {
  static looks::Pictures pictures([](const std::string &rel, svrfmt::Bytes &out) { return Wwe12LooksReadGame(rel, out); });
  svrfmt::Image img;
  if (!pictures.Get(category, record, img))
    return false;
  w = img.w, h = img.h;
  rgba = std::move(img.rgba);
  return true;
}
std::vector<int> Wwe12LooksAttires(int superstar) {
  std::vector<int> out;
  svrfmt::Bytes list;  // (only the file's list of entries, before 0x4000: the files are 4 MB each)
  if (!g_read_head || !g_read_head("pac/ch/ch" + std::to_string(superstar) + ".pac", 0x4000, list))
    return out;
  for (int a = 0; a < 4; ++a) {
    char entry[16];
    snprintf(entry, sizeof(entry), "%06d%d2", superstar, a);
    if (std::search(list.begin(), list.end(), entry, entry + 8) != list.end())
      out.push_back(a);
  }
  return out;
}

// Called by the superstar mods (wwe12_superstar_mods.cpp) at startup, before the pack is built.
void Wwe12SuperstarLooksAdd(const std::function<bool(const std::string &, svrfmt::Bytes &)> &read_game,
                            const std::function<bool(const std::string &, uint32_t, svrfmt::Bytes &)> &read_head,
                            const std::filesystem::path &user_root, std::vector<superstar_pack::Attire> &attires) {
  g_worn.clear();
  if (!REXCVAR_GET(wwe12_superstar_looks) || user_root.empty())
    return;
  g_read_game = read_game;
  g_read_head = read_head;
  g_user_root = user_root;
  std::ifstream f(user_root / "superstar_looks.txt");
  if (!f) {
    REXLOG_INFO("[looks] no superstar_looks.txt: nothing to make");
    return;
  }
  std::string log;
  const auto list = looks::ReadLooks(f, user_root / "B13EBABEBABEBABE" / "54510890" / "00000001", log);
  if (!log.empty())
    REXLOG_WARN("[looks] superstar_looks.txt: {}", log);
  looks::Builder builder(read_game);
  for (const auto &l : list) {
    const auto t0 = std::chrono::steady_clock::now();
    superstar_pack::Attire at;
    log.clear();
    const bool made = builder.Build(l, at.file, at.entry, log);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    if (!made) {
      REXLOG_WARN("[looks] superstar {} attire {} not made: {}", l.superstar, l.attire, log);
      continue;
    }
    if (std::any_of(attires.begin(), attires.end(), [&](const auto &a) { return a.entry == at.entry; })) {
      REXLOG_INFO("[looks] {}: an attire mod already gives it, no look", at.entry);
      continue;
    }
    at.key = "superstar_looks";
    at.superstar = l.superstar;
    REXLOG_INFO("[looks] {} made in {} ms: {}", at.entry, ms, log);
    attires.push_back(std::move(at));
    std::array<int, 4> worn = {l.superstar, l.attire - 1, 0, 0};
    for (const auto &p : l.parts)
      if (l.keep_props)
        break;  // (nothing of his entrance hidden)
      else if (p.category == 18)
        worn[3] = 1;
      else if (p.category != 44 && p.category != 45)
        worn[2] = 1;
    g_worn.push_back(worn);
  }
}

#endif
