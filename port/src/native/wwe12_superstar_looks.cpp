// SUPERSTAR LOOKS (2.0, Gameplay): a Create a Superstar part worn by a superstar of the game, made at startup.
// The idea and its method come from Kaiko's stock looks (WWE SmackDown vs. Raw 2011 PC port, MIT, credit given:
// stock_looks.cpp - a CAW part rigid on the head bone, fitted to the superstar's face, added to his attire model).
// Written here for WWE '12's own files. MIT notice kept: "Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port
// contributors".
//
// Lot L2 (test): a CAW's glasses (category 18 of edit.pac's MENU) on John Cena, attire 1 ("00013902"), behind the
// cvar wwe12_superstar_looks (off). The CAW is read from the save (read only): the first CAW whose attire 1 has
// glasses; none: the first glasses of the list (record 0).
//
//   edit.pac   EPAC, entry MENU -> PACH {0: PACH {category: 12-byte header (u16 total, male, female), 72-byte records
//              (+12 u16 model, u16 texture: ed18.pac's M%03X / T%03X)}}
//   ed18.pac   M%03X: PACH {2031: JBOY (no nodes, palette = CAW skeleton node + 1)}, T%03X: PACH {1010 diffuse,
//              1110 normal, 1210 mask: TGA}
//   ed24.pac   M000 PACH {2017: JBOY with the CAW skeleton (122 nodes)}; ed05.pac M000 {2008: the CAW's eyes}
//   CAW save   NNCreateSuperStar.cas/SaveData.Dat (big-endian): 3 attires x 56 slots x 84 bytes at 0x14 + a x 4704;
//              slot {u16 record, u8 category (0xFF empty), ..., +24 ARGB colour}
//   superstar  pac/ch/chNNN.pac EPK8 "000NNNAK" -> PACH {0: JBOY body (vertices in bind-pose world space), 10:
//              texture bundle (normal, MF.., Mask), 12 colour, 13/14 masks}
//
// The part's vertices are in the CAW's bind pose: its palette is mapped by node name onto the superstar's skeleton
// (Bip Head on both), and it is moved by the difference of the two faces' eyes (Cena's eyes are ~2.5 cm higher).
// Its textures (TGA) are turned into DXT5 and put in the attire's bundle (child 10) under new names.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "../modmaker/svrfmt/archive.h"
#include "../modmaker/svrfmt/jboy.h"
#include "../modmaker/svrfmt/texture.h"

#ifndef WWE12_LOOKS_OFFLINE
#include <rex/cvar.h>

#include "core/logging.h"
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
bool TgaDecode(const Bytes &t, svrfmt::Image &img) {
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

}  // namespace

struct Sources {
  Bytes ch, edit, ed_part, ed24, ed05;  // the superstar's file, edit.pac, edNN.pac of the category, the CAW skeleton, eyes
};

// The superstar's file holding only `entry`, its body model wearing part `record` of `category` (colour argb, 0: as
// is). False (and why in log) when something isn't as expected: nothing is changed then.
bool BuildPartAttire(const Sources &in, const std::string &entry, int category, int record, uint32_t argb, Bytes &out,
                     std::string &log) {
  std::string err;
  // The record -> its model / texture numbers.
  svrfmt::Archive edit;
  if (!svrfmt::ArchiveOpen(in.edit, edit, &err)) {
    log += "edit.pac: " + err;
    return false;
  }
  svrfmt::ArcNode *menu = Kid(edit.root, "MENU");
  svrfmt::ArcNode *lists = menu && svrfmt::ArchiveExpand(*menu) ? KidId(*menu, 0) : nullptr;
  svrfmt::ArcNode *cat = lists && svrfmt::ArchiveExpand(*lists) ? KidId(*lists, uint32_t(category)) : nullptr;
  if (!cat) {
    log += "MENU category " + std::to_string(category) + " not found";
    return false;
  }
  const Bytes recs = svrfmt::ArchiveData(*cat);
  if (recs.size() < 12 || record < 0 || record >= Le16(&recs[0]) || 12 + 72 * size_t(record + 1) > recs.size()) {
    log += "record " + std::to_string(record) + " not in category " + std::to_string(category);
    return false;
  }
  const uint8_t *r = &recs[12 + 72 * size_t(record)];
  const int model_no = Le16(r + 12), tex_no = Le16(r + 14);
  char mname[8], tname[8];
  snprintf(mname, sizeof(mname), "M%03X", model_no);
  snprintf(tname, sizeof(tname), "T%03X", tex_no);
  log += "part " + std::to_string(category) + ":" + std::to_string(record) + " = " + mname + "/" + tname + "; ";

  // The part, the CAW skeleton, the CAW's eyes.
  svrfmt::Archive edp, ed24, ed05;
  svrfmt::Model part, caw, caweyes;
  if (!svrfmt::ArchiveOpen(in.ed_part, edp, &err) || !svrfmt::ArchiveOpen(in.ed24, ed24, &err) ||
      !svrfmt::ArchiveOpen(in.ed05, ed05, &err)) {
    log += "ed pac: " + err;
    return false;
  }
  if (!ReadModel(edp, mname, 2031, part, log) || !ReadModel(ed24, "M000", 2017, caw, log) ||
      !ReadModel(ed05, "M000", 2008, caweyes, log))
    return false;

  // The superstar's attire.
  svrfmt::Archive ch;
  if (!svrfmt::ArchiveOpen(in.ch, ch, &err)) {
    log += "superstar file: " + err;
    return false;
  }
  svrfmt::ArcNode *at = Kid(ch.root, entry);
  if (!at || !svrfmt::ArchiveExpand(*at)) {
    log += "no " + entry;
    return false;
  }
  svrfmt::ArcNode *bodyn = KidId(*at, 0), *bundlen = KidId(*at, 10);
  svrfmt::Model body;
  std::vector<svrfmt::BundleTexture> bundle;
  if (!bodyn || !bundlen || !svrfmt::JboyRead(svrfmt::ArchiveData(*bodyn), body, &err) ||
      !svrfmt::BundleRead(svrfmt::ArchiveData(*bundlen), bundle)) {
    log += entry + ": body or textures not read " + err;
    return false;
  }

  // Where it goes: the superstar's eyes minus the CAW's.
  float se[3], ce[3], off[3];
  if (!EyeSpot(body, se) || !EyeSpot(caweyes, ce)) {
    log += "eyes not found";
    return false;
  }
  for (int k = 0; k < 3; ++k)
    off[k] = se[k] - ce[k];
  off[0] = 0;  // (both faces are centred)
  char buf[160];
  snprintf(buf, sizeof(buf), "moved by %.2f %.2f %.2f cm; ", off[0], off[1], off[2]);
  log += buf;

  // Its textures (TGA) -> DXT5 in the attire's bundle, as lkNN / lkNN_n / lkNN_m.
  svrfmt::Archive *texa = &edp;
  svrfmt::ArcNode *texe = Kid(texa->root, tname);
  if (!texe || !svrfmt::ArchiveExpand(*texe)) {
    log += std::string("no ") + tname;
    return false;
  }
  char base[16];
  snprintf(base, sizeof(base), "lk%02d", category);
  const char *suffix[3] = {"", "_n", "_m"};
  for (int i = 0; i < 3; ++i) {
    svrfmt::ArcNode *tk = KidId(*texe, 1010u + 100u * i);
    svrfmt::Image img;
    if (!tk || !TgaDecode(svrfmt::ArchiveData(*tk), img)) {
      log += std::string(tname) + "/" + std::to_string(1010 + 100 * i) + " not a TGA";
      return false;
    }
    if (i == 0 && argb)  // the CAW's colour on the diffuse (its map is grey)
      for (size_t p = 0; p < img.rgba.size(); p += 4)
        for (int c = 0; c < 3; ++c)
          img.rgba[p + c] = uint8_t(img.rgba[p + c] * ((argb >> (16 - 8 * c)) & 0xFF) / 255);
    svrfmt::BundleTexture t;
    t.name = std::string(base) + suffix[i];
    t.ext = "dds";
    t.data = svrfmt::DdsEncode(img, svrfmt::DxtFormat::kDxt5, true);
    bundle.erase(std::remove_if(bundle.begin(), bundle.end(), [&](const auto &b) { return IEq(b.name, t.name); }), bundle.end());
    bundle.push_back(std::move(t));
  }

  // The part's meshes into the body: palette by node name, texture slots by name, positions moved.
  auto texIndex = [&](const std::string &name) {
    for (size_t i = 0; i < body.textures.size(); ++i)
      if (IEq(body.textures[i], name))
        return uint32_t(i);
    body.textures.push_back(name);
    return uint32_t(body.textures.size() - 1);
  };
  size_t added = 0;
  for (svrfmt::Mesh m : part.meshes) {
    for (auto &p : m.palette) {
      if (p <= 0 || size_t(p) > caw.nodes.size()) {
        log += "palette " + std::to_string(p) + " not a CAW node";
        return false;
      }
      const std::string &name = caw.nodes[p - 1].name;
      auto it = std::find_if(body.nodes.begin(), body.nodes.end(), [&](const auto &n) { return n.name == name; });
      if (it == body.nodes.end()) {
        log += "the superstar has no node " + name;
        return false;
      }
      p = int32_t(it - body.nodes.begin()) + 1;
    }
    for (auto &pr : m.params) {
      if (pr.type != 0x0f || pr.value.size() < 4)
        continue;
      const uint32_t v = Be32(pr.value.data());
      if (v >= part.textures.size())
        continue;
      std::string name = part.textures[v], want;
      if (IEq(name, "all0") || IEq(name, "all1"))
        want = base;
      else if (IEq(name, "all0_n") || IEq(name, "all1_n"))
        want = std::string(base) + "_n";
      else if (IEq(name, "all0_m") || IEq(name, "all1_m"))
        want = std::string(base) + "_m";
      else if (IEq(name, "CUBEMAP"))
        want = "cubemap_eyes";  // (the superstar's own environment map: a CAW's isn't in his model)
      else
        want = name;  // cube_light, noise, sweat_bump: the game's own
      const uint32_t idx = texIndex(want);
      pr.value[0] = uint8_t(idx >> 24);
      pr.value[1] = uint8_t(idx >> 16);
      pr.value[2] = uint8_t(idx >> 8);
      pr.value[3] = uint8_t(idx);
    }
    for (auto &v : m.verts)
      for (int k = 0; k < 3; ++k)
        v.pos[k] += off[k];
    for (int k = 0; k < 3; ++k)
      m.sphere[k] += off[k];
    body.meshes.push_back(std::move(m));
    ++added;
  }
  svrfmt::Part np;
  np.name = part.parts.empty() ? std::string("look") : part.parts[0].name;
  np.info = part.parts.empty() ? Bytes(16, 0) : part.parts[0].info;
  np.meshes = uint32_t(added);
  body.parts.push_back(np);

  // Written back; the file keeps only this attire.
  svrfmt::ArchiveReplace(*bodyn, svrfmt::JboyWrite(body));
  svrfmt::ArchiveReplace(*bundlen, svrfmt::BundleWrite(bundle));
  svrfmt::ArchiveTouch(*bodyn);
  svrfmt::ArchiveTouch(*bundlen);
  svrfmt::ArchiveTouch(*at);
  for (size_t i = ch.root.kids.size(); i-- > 0;)
    if (ch.root.kids[i].name != entry)
      svrfmt::ArchiveRemove(ch.root, i);
  svrfmt::ArchiveTouch(ch.root);
  out = svrfmt::ArchiveSave(ch);
  snprintf(buf, sizeof(buf), "%zu mesh(es) added, %zu textures, file %zu bytes", added, body.textures.size(), out.size());
  log += buf;
  return true;
}

// The first CAW whose attire `attire` (0-2) wears a part of `category`: its record and colour. False: none.
bool FindCawPart(const std::filesystem::path &saves, int attire, int category, int &record, uint32_t &argb,
                 std::string &who) {
  std::vector<std::filesystem::path> cas;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(saves, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string n = it->path().filename().string();
    if (n.size() > 19 && n.compare(n.size() - 19, 19, "CreateSuperStar.cas") == 0)
      cas.push_back(it->path());
  }
  std::sort(cas.begin(), cas.end());
  for (const auto &c : cas) {
    std::ifstream f(c / "SaveData.Dat", std::ios::binary);
    const Bytes b{std::istreambuf_iterator<char>(f), {}};
    if (b.size() < 0x14 + 3 * 4704)
      continue;
    for (int s = 0; s < 56; ++s) {
      const uint8_t *p = &b[0x14 + size_t(attire) * 4704 + size_t(s) * 84];
      if (p[2] == category && Be16(p) != 0xFFFF) {
        record = Be16(p);
        argb = Be32(p + 24) & 0xFFFFFF;
        who = c.filename().string();
        return true;
      }
    }
  }
  return false;
}

}  // namespace looks

#ifndef WWE12_LOOKS_OFFLINE

REXCVAR_DEFINE_BOOL(wwe12_superstar_looks, false, "WWE12",
                    "SUPERSTAR LOOKS (test L2): a Create a Superstar's glasses on John Cena's attire 1, made at startup "
                    "(the save is only read)");

// Called by the superstar mods (wwe12_superstar_mods.cpp) at startup, before the pack is built.
void Wwe12SuperstarLooksAdd(const std::function<bool(const std::string &, svrfmt::Bytes &)> &read_game,
                            const std::filesystem::path &user_root, std::vector<superstar_pack::Attire> &attires) {
  if (!REXCVAR_GET(wwe12_superstar_looks) || user_root.empty())
    return;
  const int superstar = 139, category = 18;
  const std::string entry = "00013902";
  if (std::any_of(attires.begin(), attires.end(), [&](const auto &a) { return a.entry == entry; })) {
    REXLOG_INFO("[looks] {}: an attire mod already gives it, no look", entry);
    return;
  }
  int record = 0;
  uint32_t argb = 0;
  std::string who = "none (the list's first glasses)";
  looks::FindCawPart(user_root / "B13EBABEBABEBABE" / "54510890" / "00000001", 0, category, record, argb, who);
  looks::Sources in;
  char ed[24];
  snprintf(ed, sizeof(ed), "pac/edit/ed%02d.pac", category);
  if (!read_game("pac/ch/ch" + std::to_string(superstar) + ".pac", in.ch) || !read_game("pac/edit/edit.pac", in.edit) ||
      !read_game(ed, in.ed_part) || !read_game("pac/edit/ed24.pac", in.ed24) || !read_game("pac/edit/ed05.pac", in.ed05)) {
    REXLOG_WARN("[looks] the game's files weren't read");
    return;
  }
  superstar_pack::Attire at;
  std::string log;
  if (!looks::BuildPartAttire(in, entry, category, record, argb, at.file, log)) {
    REXLOG_WARN("[looks] {} not made: {}", entry, log);
    return;
  }
  at.key = "superstar_looks";
  at.superstar = superstar;
  at.entry = entry;
  REXLOG_INFO("[looks] {}: CAW {}, colour {:06X}: {}", entry, who, argb, log);
  attires.push_back(std::move(at));
}

#endif
