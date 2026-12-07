// An entrance of a PS2 SmackDown! game older than SvR 2007 (2.0, "PS2 sources", lot 3) made a SvR 2011 one (its
// script, "0FOP" with 2011's 32-byte objects, and a YMKs track bank); svr_scenes.h then makes it WWE '12's as a SvR
// 2007-2010 one. Here Comes the Pain and SvR 2004 so far.
//
// Rewritten in C++ from Kaiko's tools/hctp_entrance.py and tools/hctp_motion.py (WWE SmackDown vs. Raw 2011 PC port,
// MIT licence, KaikoClanworth1 and contributors, https://github.com/KaikoClanworth1/wwe-svr2011-pc; his notes
// docs/HCTP_ENTRANCES.md, OTHER_GAMES_ENTRANCES.md). The player's own disc, read in place: a mod made from it is for
// their own use, never shared (manifest private=1).
//
// The data (all little-endian):
//  - PAC/EVTENT.PAC, a DPAC (groups from 0x800 {tag4, u16 count, u16 start}; count | 0x8000: numbered rows {u16 id,
//    u16 size / 0x100} from sector `start`, each 0x800-aligned; else named rows {name4, u16 sector, u16 size / 0x100};
//    data at 0x4000 + sector * 0x800): group EVET, one motion bank per entrance (named by its number, HCTP 3000-3533,
//    SvR 2004 3000-3201; 512-byte ones are placeholders), group ENTR, SEVP the scripts of all entrances;
//  - SEVP ("POF0", "VE", pointers from offset 8): 0x10 count, 0x14 the table {u16 number, u16 objects, u32 0, ptr};
//    an object 28 bytes {u16 idx, u16 model, type[8] (read big-endian as 2011's), u32, u32, u16 slots, u16, ptr}; a
//    slot 40 bytes {u16 slot, u8 on, u8, u32 track id, u32 x, u32 y, f32 x, y, z, yaw, tilt, u16 parent (9999 none)};
//    HCTP 5 slots = 2011's 5 segments, SvR 2004 20-24 sub-scenes (by position 0-3 hidden intro, 4-8 stage, 9-14 ramp,
//    15-18 ringside, 19-23 in the ring);
//  - a bank: T[256] the event sizes, u32 n, n x {key = id << 16 | x << 8 | y, offset, frames, u32}, the motions; a
//    motion's frame stream: b < 0x60 skips b frames, 0x60 + u8 size (2011: u16) or b - 0x60 bytes: a record [0x80 | n]
//    [n bytes of events][pose]; a camera's track id | 0x4000;
//  - a character pose: 2011's sub-records with HCTP's differences - masked forms (0x7a, 0x50-0x5f) carry an s16 root
//    (2011: f32), the 21 bones typed 7 7 7 6 23 6 7 3 6 6 7 3 6 7 2 6 2 7 2 6 2 (axes: bit 0 x, 1 y, 2 z; s16 each);
//    an object's: 0x7e / 0x7d / 0x7a / 0x7b / one node, every node x y z; a camera key 13 bytes [c][s16 pos x3][s16
//    rot x3] (SvR 2004 19: f32 position).
// The rules (Kaiko's): roots re-encoded with 2011's bone table (f32 roots, 0x7a masks kept); HCTP's raised stage and
// sloped ramp (floor 11.8 below, ramp from z 237 down to 87) brought down to 2011's floor-level stage (roots, slot
// positions, cameras follow the entrant); cameras 29-byte keys [c][f32 pos x3][f32 rot rad x3][f32 fov]; event ops kept
// where 2011 does the same with the same bytes (character 18 / 98 / 102 / 103, camera 112 / 113 - 113's cast index -1,
// prop 182), the others dropped; HCTP's segment 0 (intro + stage) cut at the first camera cut after the entrant rises;
// the entrant model 16102 (the game puts the superstar in), the others 13902; prop 2019 (the folded WWE Title) 2014.
// Not ported (yet): the motorbike entrances (HCTP's bike rides on its rider's track: Kaiko bakes it), the hands (HCTP
// switches hand shapes by event; WWE '12's default hands), Create-An-Entrance parts.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../launcher/game_disc.h"
#include "svr11_entrance.h"
#include "svr_old_entrance.h"
#include "svrfmt/pac.h"

namespace ps2_old_entrance {

using Bytes = std::vector<uint8_t>;

enum : uint32_t {
  kJbi = 0x50320001,
  kSym = 0x50320002,
  kHctp = 0x50320003,
  kSvr04 = 0x50320004,
  kSvr06 = 0x50320005,
};

// The PS2 games this file converts.
inline bool Handles(uint32_t title) { return title == kHctp || title == kSvr04; }

namespace detail {

namespace old = svr_old_entrance::detail;
namespace e11 = svr11_entrance::detail;

constexpr uint32_t kCamFlag = 0x4000;
constexpr int kSlots11 = 21;
constexpr double kCamFov = 0.7217285633087158;
constexpr double kFloor = 11.8, kRampTop = 237.0, kRampFoot = 87.0;
constexpr int kHTypesWide[21] = {7, 7, 7, 6, 23, 6, 7, 3, 6, 6, 7, 3, 6, 7, 2, 6, 2, 7, 2, 6, 2};

inline uint16_t U16(const Bytes &d, size_t o) { return o + 2 <= d.size() ? uint16_t(d[o] | d[o + 1] << 8) : 0; }
inline uint32_t U32(const Bytes &d, size_t o) {
  return o + 4 <= d.size() ? uint32_t(d[o] | d[o + 1] << 8 | d[o + 2] << 16 | uint32_t(d[o + 3]) << 24) : 0;
}
inline void AppF(Bytes &b, double v) {
  const float f = float(v);
  uint32_t u;
  memcpy(&u, &f, 4);
  svrfmt::AppLe32(b, u);
}
inline void App16(Bytes &b, int v) {
  b.push_back(uint8_t(v));
  b.push_back(uint8_t(unsigned(v) >> 8));
}
inline int S16(int v) { return int(int16_t(uint16_t(v))); }

// ---- the DPAC (hctp_entrance.dpac)

struct Row {
  std::string group, name;
  uint64_t off = 0;
  uint32_t size = 0;
};
inline bool Dpac(const disc::GameDisc &g, const std::string &file, std::vector<Row> &rows) {
  rows.clear();
  Bytes h;
  const uint64_t size = g.SizeOf(file);
  if (size < 0x4000 || !g.ReadPart(file, 0, 0x4000, h) || h.size() < 0x4000 || memcmp(h.data(), "DPAC", 4))
    return false;
  auto strip = [](const uint8_t *p, size_t n) {
    std::string s;
    for (size_t i = 0; i < n; ++i)
      if (p[i])
        s += char(p[i]);
    while (!s.empty() && s.back() == ' ')
      s.pop_back();
    while (!s.empty() && s.front() == ' ')
      s.erase(s.begin());
    return s;
  };
  size_t off = 0x800;
  while (off + 8 <= 0x4000 && (h[off] | h[off + 1] | h[off + 2] | h[off + 3])) {
    const std::string tag = strip(&h[off], 4);
    uint32_t n = U16(h, off + 4);
    const uint32_t start = U16(h, off + 6);
    if (n & 0x8000) {
      n &= 0x7FFF;
      uint64_t pos = 0x4000 + uint64_t(start) * 0x800;
      for (uint32_t i = 0; i < n; ++i) {
        const size_t q = off + 8 + 4 * size_t(i);
        if (q + 4 > 0x4000)
          return false;
        char nm[8];
        snprintf(nm, sizeof(nm), "%04x", U16(h, q));
        const uint32_t sz = uint32_t(U16(h, q + 2)) * 0x100;
        rows.push_back({tag, nm, pos, sz});
        pos += (sz + 0x7FF) & ~uint64_t(0x7FF);
      }
      off += 8 + 4 * size_t(n);
    } else {
      size_t cnt = 0;
      for (uint32_t i = 0; i < n; ++i) {
        const size_t p = off + 8 + 8 * size_t(i);
        if (p + 8 > 0x4000 || !(h[p] | h[p + 1] | h[p + 2] | h[p + 3]))
          break;
        ++cnt;
        rows.push_back({tag, strip(&h[p], 4), 0x4000 + uint64_t(U16(h, p + 4)) * 0x800, uint32_t(U16(h, p + 6)) * 0x100});
      }
      off += 8 + 8 * cnt;
    }
  }
  for (auto &r : rows)
    r.size = r.off >= size ? 0 : uint32_t(std::min<uint64_t>(r.size, size - r.off));
  return !rows.empty();
}
inline bool ReadRow(const disc::GameDisc &g, const std::string &file, const Row &r, Bytes &out) {
  out.clear();
  return r.size && g.ReadPart(file, r.off, r.size, out);
}
inline int Digits(const std::string &s) {
  if (s.empty() || s.size() > 6)
    return -1;
  int n = 0;
  for (char c : s) {
    if (c < '0' || c > '9')
      return -1;
    n = n * 10 + (c - '0');
  }
  return n;
}

// An inner "PAC " (u32 n, n x {u16 id, u24 offset, u24 size}), its parts BPE-unpacked.
inline std::map<uint16_t, Bytes> Pac(const Bytes &d) {
  std::map<uint16_t, Bytes> out;
  if (d.size() < 8 || memcmp(d.data(), "PAC ", 4))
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

// ---- the script (hctp_entrance.parse_sevp)

struct Slot {
  uint16_t slot = 0, parent = 0;
  uint8_t on = 0;
  uint32_t tid = 0, tx = 0, ty = 0;
  float params[5] = {};
};
struct Obj {
  uint16_t idx = 0, model = 0;
  uint32_t t0 = 0, t1 = 0;
  std::vector<Slot> slots;
};
inline bool ParseSevp(const Bytes &d, std::map<int, std::vector<Obj>> &out) {
  out.clear();
  if (d.size() < 0x18 || memcmp(d.data(), "POF0", 4) || d[8] != 'V' || d[9] != 'E')
    return false;
  const size_t b = 8;
  const uint32_t n = U32(d, 0x10);
  const size_t t = U32(d, 0x14) + b;
  for (uint32_t i = 0; i < n; ++i) {
    const size_t r = t + 12 * size_t(i);
    if (r + 12 > d.size())
      return false;
    const int num = U16(d, r);
    const uint32_t nobj = U16(d, r + 2), op = U32(d, r + 8);
    std::vector<Obj> objs;
    for (uint32_t j = 0; j < nobj; ++j) {
      const size_t q = op + b + 28 * size_t(j);
      if (q + 28 > d.size())
        return false;
      Obj o;
      o.idx = U16(d, q);
      o.model = U16(d, q + 2);
      o.t0 = svrfmt::Be32(&d[q + 4]);
      o.t1 = svrfmt::Be32(&d[q + 8]);
      const uint32_t ns = U16(d, q + 20), sp = U32(d, q + 24);
      for (uint32_t k = 0; k < ns; ++k) {
        const size_t s = sp + b + 40 * size_t(k);
        if (s + 40 > d.size())
          return false;
        Slot sl;
        sl.slot = U16(d, s);
        sl.on = d[s + 2];
        sl.tid = U32(d, s + 4);
        sl.tx = U32(d, s + 8);
        sl.ty = U32(d, s + 12);
        for (int m = 0; m < 5; ++m)
          sl.params[m] = svrfmt::LeF(&d[s + 16 + 4 * size_t(m)]);
        sl.parent = U16(d, s + 36);
        o.slots.push_back(sl);
      }
      objs.push_back(std::move(o));
    }
    out[num] = std::move(objs);
  }
  return true;
}

enum Kind { kChar, kProp, kCamera, kRope, kGlobal, kOther };
inline Kind KindOf(const Obj &o) {
  if (o.t0 == 0x01000000 && o.t1 == 0)
    return kChar;
  if (o.t0 == 0x00000100 && o.t1 == 0)
    return kProp;
  if (o.t0 == 0x00010000 && o.t1 == 0)
    return kCamera;
  if ((o.t0 == 1 && o.t1 == 0) || (o.t0 == 0 && o.t1 == 0x01000000))
    return kRope;
  if (o.t0 == 0 && o.t1 == 0x00010000)
    return kGlobal;
  return kOther;
}

// ---- the bank and its motions (hctp_motion.read_bank / records)

struct HEntry {
  uint32_t id = 0, frames = 0;
  uint8_t x = 0, y = 0;
  Bytes data;
};
inline bool ReadHBank(const Bytes &d, Bytes &T, std::vector<HEntry> &out) {
  out.clear();
  const size_t base = d.size() >= 4 && !memcmp(d.data(), "YMKs", 4) ? 0x10 : 0;
  if (d.size() < base + 0x104)
    return false;
  T.assign(d.begin() + std::ptrdiff_t(base), d.begin() + std::ptrdiff_t(base + 256));
  const uint32_t n = U32(d, base + 0x100);
  const size_t ds = base + 0x104 + 16 * size_t(n);
  if (ds > d.size())
    return false;
  const size_t dl = d.size() - ds;
  std::set<uint32_t> offs;
  for (uint32_t i = 0; i < n; ++i)
    if (const uint32_t o = U32(d, base + 0x104 + 16 * size_t(i) + 4); o < dl)
      offs.insert(o);
  for (uint32_t i = 0; i < n; ++i) {
    const size_t q = base + 0x104 + 16 * size_t(i);
    const uint32_t key = U32(d, q), off = U32(d, q + 4);
    HEntry e;
    e.id = key >> 16;
    e.x = uint8_t(key >> 8);
    e.y = uint8_t(key);
    e.frames = U32(d, q + 8);
    if (off < dl) {
      const auto it = offs.upper_bound(off);
      const size_t end = it == offs.end() ? dl : *it;
      e.data.assign(d.begin() + std::ptrdiff_t(ds + off), d.begin() + std::ptrdiff_t(ds + end));
    }
    out.push_back(std::move(e));
  }
  return true;
}

struct Rec {
  int f = 0;
  Bytes r;
};
inline bool HRecords(const Bytes &data, std::vector<Rec> &out) {
  out.clear();
  size_t p = 0;
  int f = 0;
  while (p < data.size()) {
    const uint8_t b = data[p];
    if (b < 0x60) {
      f += b, ++p;
      continue;
    }
    size_t sz;
    if (b == 0x60) {
      if (p + 1 >= data.size())
        return false;
      sz = data[p + 1], p += 2;
    } else {
      sz = b - 0x60u, p += 1;
    }
    if (p + sz > data.size())
      return false;
    out.push_back({f, Bytes(data.begin() + std::ptrdiff_t(p), data.begin() + std::ptrdiff_t(p + sz))});
    p += sz;
    ++f;
  }
  return true;
}
inline int FramesOf(const Bytes &data) {
  size_t p = 0;
  int f = 0;
  while (p < data.size()) {
    const uint8_t b = data[p];
    if (b < 0x60) {
      f += b, ++p;
      continue;
    }
    const size_t sz = b == 0x60 ? (p + 1 < data.size() ? data[p + 1] : 0) : b - 0x60u;
    p += (b == 0x60 ? 2 : 1) + sz;
    ++f;
  }
  return f;
}

// ---- poses

using Bone = std::array<int, 3>;
// one bone of type t at p (ymks._rd_bone: 10 = y 8-bit, 14 = y z 8-bit; else the axes of bits 0-2, s16 each)
inline bool RdBone(const Bytes &b, size_t p, int t, Bone &v, size_t &len) {
  v = {0, 0, 0};
  if (t == 10 || t == 14) {
    len = t == 10 ? 1 : 2;
    if (p + len > b.size())
      return false;
    v[1] = S16(b[p] << 8);
    if (t == 14)
      v[2] = S16(b[p + 1] << 8);
    return true;
  }
  len = 0;
  for (int a = 0; a < 3; ++a)
    if (t >> a & 1) {
      if (p + len + 2 > b.size())
        return false;
      v[size_t(a)] = int16_t(U16(b, p + len));
      len += 2;
    }
  return true;
}
inline void WrBone(Bytes &out, const Bone &v, int t) {
  if (t == 10 || t == 14) {
    out.push_back(uint8_t((v[1] >> 8) & 0xFF));
    if (t == 14)
      out.push_back(uint8_t((v[2] >> 8) & 0xFF));
    return;
  }
  for (int a = 0; a < 3; ++a)
    if (t >> a & 1)
      App16(out, S16(v[size_t(a)]));
}

// A sub-record of an HCTP pose (hctp_motion._sub / decode_obj).
struct Sub {
  int op = 0, count = 0, ref = 0;
  bool has_root = false;
  double root[3] = {};
  int trans[3] = {};
  uint32_t mask = 0;
  std::vector<std::pair<int, Bone>> bones;
  const Bone *BoneOf(int k) const {
    for (const auto &b : bones)
      if (b.first == k)
        return &b.second;
    return nullptr;
  }
};
inline bool RootS(const Bytes &d, size_t p, double *r) {
  if (p + 6 > d.size())
    return false;
  for (int i = 0; i < 3; ++i)
    r[i] = int16_t(U16(d, p + 2 * size_t(i)));
  return true;
}
inline bool RootF(const Bytes &d, size_t p, double *r) {
  if (p + 12 > d.size())
    return false;
  for (int i = 0; i < 3; ++i)
    r[i] = svrfmt::LeF(&d[p + 4 * size_t(i)]);
  return true;
}
// A character pose; false on an unknown op, an overrun or trailing bytes (conv_char_pose refuses those).
inline bool DecodeBody(const Bytes &pose, const int *types, std::vector<Sub> &subs) {
  subs.clear();
  size_t p = 0;
  const size_t n = pose.size();
  while (p + 1 < n) {
    Sub s;
    const int op = pose[p];
    s.op = op;
    size_t q;
    bool ok = true;
    auto all = [&](size_t at, uint32_t m) {
      for (int k = 0; k < 21 && ok; ++k)
        if (m >> k & 1) {
          Bone v;
          size_t ln;
          ok = RdBone(pose, at, types[k], v, ln);
          at += ln;
          s.bones.push_back({k, v});
        }
      return at;
    };
    if (op == 0x7e || op == 0x7f) {
      s.count = pose[p + 1], s.has_root = true;
      ok = op == 0x7e ? RootS(pose, p + 2, s.root) : RootF(pose, p + 2, s.root);
      q = p + (op == 0x7e ? 8 : 14);
    } else if (op == 0x7b) {
      if (p + 9 > n)
        return false;
      s.ref = pose[p + 1], s.count = pose[p + 2];
      for (int i = 0; i < 3; ++i)
        s.trans[i] = int16_t(U16(pose, p + 3 + 2 * size_t(i)));
      q = p + 9;
    } else if (op == 0x7d || op == 0x7c || (op >= 0x60 && op <= 0x6f)) {
      s.has_root = true;
      if (op == 0x7d)
        s.count = pose[p + 1], ok = RootF(pose, p + 2, s.root), q = p + 14;
      else if (op == 0x7c)
        s.count = pose[p + 1], ok = RootS(pose, p + 2, s.root), q = p + 8;
      else
        s.count = op - 0x60, ok = RootS(pose, p + 1, s.root), q = p + 7;
      s.mask = 0x1FFFFF;
      if (ok)
        q = all(q, 0x1FFFFF);
    } else if (op == 0x7a || (op >= 0x50 && op <= 0x5f)) {
      s.has_root = true;
      if (op == 0x7a)
        s.count = pose[p + 1], q = p + 2;
      else
        s.count = op - 0x50, q = p + 1;
      ok = RootS(pose, q, s.root);
      q += 6;
      if (ok && q + 3 <= n) {
        s.mask = pose[q] | uint32_t(pose[q + 1]) << 8 | uint32_t(pose[q + 2]) << 16;
        q = all(q + 3, s.mask);
      } else {
        ok = false;
      }
    } else if (op < 21) {
      s.count = pose[p + 1];
      Bone v;
      size_t ln;
      ok = RdBone(pose, p + 2, types[op], v, ln);
      s.bones.push_back({op, v});
      q = p + 2 + ln;
    } else {
      return false;
    }
    if (!ok || q > n)
      return false;
    subs.push_back(std::move(s));
    p = q;
  }
  return p == n;  // (no trailing byte)
}
// An object's pose (decode_obj): every node x y z.
inline bool DecodeObj(const Bytes &pose, std::vector<Sub> &subs) {
  subs.clear();
  size_t p = 0;
  const size_t n = pose.size();
  auto xyz = [&](size_t at, Bone &v) {
    if (at + 6 > n)
      return false;
    for (int i = 0; i < 3; ++i)
      v[size_t(i)] = int16_t(U16(pose, at + 2 * size_t(i)));
    return true;
  };
  while (p + 1 < n) {
    Sub s;
    const int op = pose[p];
    s.op = op;
    s.count = pose[p + 1];
    size_t q;
    if (op == 0x7e || op == 0x7d) {
      s.has_root = true;
      if (!RootS(pose, p + 2, s.root))
        return false;
      q = p + 8;
    } else if (op == 0x7a) {
      s.has_root = true;
      if (!RootS(pose, p + 2, s.root) || p + 11 > n)
        return false;
      s.mask = pose[p + 8] | uint32_t(pose[p + 9]) << 8 | uint32_t(pose[p + 10]) << 16;
      q = p + 11;
      for (int k = 0; k < 21; ++k)
        if (s.mask >> k & 1) {
          Bone v;
          if (!xyz(q, v))
            return false;
          s.bones.push_back({k, v});
          q += 6;
        }
    } else if (op == 0x7b) {
      if (p + 9 > n)
        return false;
      s.ref = pose[p + 1], s.count = pose[p + 2];
      for (int i = 0; i < 3; ++i)
        s.trans[i] = int16_t(U16(pose, p + 3 + 2 * size_t(i)));
      q = p + 9;
    } else if (op < 0x20) {
      Bone v;
      if (!xyz(p + 2, v))
        return false;
      s.bones.push_back({op, v});
      q = p + 8;
    } else {
      return false;
    }
    if (q > n)
      return false;
    subs.push_back(std::move(s));
    p = q;
  }
  return p == n;
}

// HCTP's floor under z (y down): 0 on the stage, kFloor at the foot of the ramp; the root y change that puts a root
// there on 2011's floor-level stage.
inline double Ground(double z) {
  if (z >= kRampTop)
    return 0.0;
  if (z <= kRampFoot)
    return kFloor;
  return kFloor * (kRampTop - z) / (kRampTop - kRampFoot);
}
inline double ShiftAt(double z) { return kFloor - Ground(z); }

inline int Clamp16(double v) { return int(e11::Clamp16(v)); }

// conv_char_pose (no slot origin: the vehicle entrances aren't ported)
inline bool ConvCharPose(const Bytes &pose, bool ground_fix, Bytes &out) {
  std::vector<Sub> subs;
  if (!DecodeBody(pose, kHTypesWide, subs))
    return false;
  const auto &m1 = e11::TypesM1();
  out.clear();
  for (auto &s : subs) {
    const int op = s.op;
    if (s.has_root && ground_fix)
      s.root[1] += ShiftAt(s.root[2] * 0.01) / 0.01;
    auto bone_of = [&](int k) {
      const Bone *b = s.BoneOf(k);
      return b ? *b : Bone{0, 0, 0};
    };
    if (op == 0x7d || op == 0x7c || (op >= 0x60 && op <= 0x6f)) {
      out.push_back(0x7d);
      out.push_back(uint8_t(s.count));
      for (double v : s.root)
        AppF(out, v);
      for (int k = 0; k < 21; ++k)
        WrBone(out, bone_of(k), m1[size_t(k)]);
    } else if (op == 0x7a || (op >= 0x50 && op <= 0x5f)) {
      if (s.count <= 15) {
        out.push_back(uint8_t(0x50 + s.count));
      } else {
        out.push_back(0x7a);
        out.push_back(uint8_t(s.count));
      }
      for (double v : s.root)
        AppF(out, v);
      out.push_back(uint8_t(s.mask));
      out.push_back(uint8_t(s.mask >> 8));
      out.push_back(uint8_t(s.mask >> 16));
      for (int k = 0; k < 21; ++k)
        if (s.mask >> k & 1)
          WrBone(out, bone_of(k), m1[size_t(k)]);
    } else if (op == 0x7b) {
      out.push_back(0x7b);
      out.push_back(uint8_t(s.ref));
      out.push_back(uint8_t(s.count));
      for (int v : s.trans)
        App16(out, v);
    } else if (op == 0x7e) {
      out.push_back(0x7e);
      out.push_back(uint8_t(s.count));
      for (double v : s.root)
        App16(out, Clamp16(v));
    } else if (op == 0x7f) {
      out.push_back(0x7f);
      out.push_back(uint8_t(s.count));
      for (double v : s.root)
        AppF(out, v);
    } else {
      out.push_back(uint8_t(op));
      out.push_back(uint8_t(s.count));
      WrBone(out, bone_of(op), m1[size_t(op)]);
    }
  }
  return true;
}

// conv_obj_pose
inline bool ConvObjPose(const Bytes &pose, Bytes &out) {
  std::vector<Sub> subs;
  if (!DecodeObj(pose, subs))
    return false;
  out.clear();
  for (const auto &s : subs) {
    if (s.op == 0x7a) {
      out.push_back(0x75);
      out.push_back(uint8_t(s.count));
      for (double v : s.root)
        App16(out, Clamp16(v));
      out.push_back(uint8_t(s.mask));
      out.push_back(uint8_t(s.mask >> 8));
      out.push_back(uint8_t(s.mask >> 16));
      for (const auto &[k, v] : s.bones)
        for (int a : v)
          App16(out, a);
    } else if (s.op == 0x7d || s.op == 0x7e) {
      out.push_back(0x7e);
      out.push_back(uint8_t(s.count));
      for (double v : s.root)
        App16(out, Clamp16(v));
    } else if (s.op == 0x7b) {
      out.push_back(0x7b);
      out.push_back(uint8_t(s.ref));
      out.push_back(uint8_t(s.count));
      for (int v : s.trans)
        App16(out, v);
    } else {
      out.push_back(uint8_t(s.op));
      out.push_back(uint8_t(s.count));
      for (int a : s.bones[0].second)
        App16(out, a);
    }
  }
  return true;
}

// ---- tracks

using Shifts = std::vector<std::pair<int, double>>;  // (frame, y shift) at the entrant's keys with a root

// char_keys_shift
inline bool CharKeysShift(const Bytes &data, Shifts &out) {
  out.clear();
  std::vector<Rec> recs;
  if (!HRecords(data, recs))
    return false;
  for (const auto &rc : recs) {
    Bytes ev, pose;
    old::SplitRecord(rc.r, ev, pose);
    if (pose.size() <= 1)
      continue;
    std::vector<Sub> subs;
    if (!DecodeBody(pose, kHTypesWide, subs))
      return false;
    for (const auto &s : subs)
      if (s.has_root)
        out.push_back({rc.f, ShiftAt(s.root[2] * 0.01)});
  }
  return true;
}
inline double ShiftForFrame(const Shifts &keys, int f) {
  double v = keys.empty() ? 0.0 : keys[0].second;
  for (const auto &[kf, s] : keys) {
    if (kf > f)
      break;
    v = s;
  }
  return v;
}

// filter_events: the ops of `keep` kept (op 113: its cast index - 1), the rest dropped.
inline Bytes FilterEvents(const Bytes &ev, const Bytes &T, std::initializer_list<int> keep) {
  Bytes out;
  if (ev.empty())
    return out;
  std::vector<old::Event> lst;
  old::ParseEvents(ev, T.data(), lst);
  for (auto &x : lst) {
    if (x.op < 0 || std::find(keep.begin(), keep.end(), x.op) == keep.end())
      continue;
    if (x.op == 113 && x.b.size() >= 2)
      x.b[1] = uint8_t(x.b[1] ? x.b[1] - 1 : 0);
    svrfmt::App(out, x.b);
  }
  return out;
}

// convert_records: one HCTP track -> 2011 records. kind: char / camera / prop / rope (others).
inline bool ConvertRecords(Kind kind, const Bytes &data, const Bytes &T, bool ground_fix, const Shifts *shifts,
                           std::vector<Rec> &recs, int &frames, std::map<std::string, int> &rep) {
  recs.clear();
  std::vector<Rec> in;
  if (!HRecords(data, in))
    return false;
  for (const auto &rc : in) {
    Bytes ev, pose, ev2, p2;
    old::SplitRecord(rc.r, ev, pose);
    if (kind == kChar) {
      ev2 = FilterEvents(ev, T, {18, 98, 102, 103});
      if (pose.size() > 1) {
        if (!ConvCharPose(pose, ground_fix, p2))
          return false;
      } else {
        p2 = pose;
      }
    } else if (kind == kCamera) {
      ev2 = FilterEvents(ev, T, {112, 113});
      const double dy = ground_fix && shifts && !shifts->empty() ? ShiftForFrame(*shifts, rc.f) : 0.0;
      if (pose.size() == 13 || pose.size() == 19) {
        double pos[3];
        int rot[3];
        if (pose.size() == 13) {
          RootS(pose, 1, pos);
          for (int i = 0; i < 3; ++i)
            rot[i] = int16_t(U16(pose, 7 + 2 * size_t(i)));
        } else {  // (SvR 2004: [count][f32 x3][s16 rotation x3])
          RootF(pose, 1, pos);
          for (int i = 0; i < 3; ++i)
            rot[i] = int16_t(U16(pose, 13 + 2 * size_t(i)));
        }
        pos[1] += dy / 0.01;
        p2.push_back(pose[0]);
        for (double v : pos)
          AppF(p2, v);
        for (int v : rot)
          AppF(p2, v * e11::kAng);
        AppF(p2, kCamFov);
      } else {
        p2 = pose;
        if (!pose.empty())
          ++rep["camera key of " + std::to_string(pose.size()) + " bytes copied"];
      }
    } else if (kind == kProp) {
      ev2 = FilterEvents(ev, T, {182});
      if (pose.size() > 1) {
        if (!ConvObjPose(pose, p2))
          return false;
      } else {
        p2 = pose;
      }
    } else {  // (ropes: 5-byte scalar keys, as 2011's)
      p2 = pose;
    }
    if (ev2.empty() && p2.empty() && (!ev.empty() || !pose.empty()))
      continue;
    recs.push_back({rc.f, old::JoinRecord(ev2, p2)});
  }
  frames = FramesOf(data);
  return true;
}

// ---- 2011 streams (ymks.make_stream + build_stream: skips in 0x5f chunks, an empty record a 1-frame skip)

inline bool MakeStream(const std::vector<Rec> &recs, int nframes, Bytes &out) {
  out.clear();
  int f = 0;
  auto skip = [&](int gap) {
    while (gap > 0) {
      const int n = std::min(gap, 0x5f);
      out.push_back(uint8_t(n));
      gap -= n;
    }
  };
  for (const auto &rc : recs) {
    const int gap = rc.f - f;
    if (gap < 0)
      return false;
    skip(gap);
    if (rc.r.empty()) {
      out.push_back(1);
    } else if (rc.r.size() > 0x9f) {
      if (rc.r.size() > 0xFFFF)
        return false;
      out.push_back(0x60);
      App16(out, int(rc.r.size()));
    } else {
      out.push_back(uint8_t(0x60 + rc.r.size()));
    }
    svrfmt::App(out, rc.r);
    f = rc.f + 1;
  }
  skip(nframes - f);
  return true;
}

inline const Bytes &T11Bytes() {
  static const Bytes t(old::T11(), old::T11() + 256);
  return t;
}
// the posed keys of a 2011 character stream (body_keys, has_pose)
inline bool PosedKeys(const Bytes &data, std::vector<e11::BodyKey> &out) {
  e11::Ctx ctx;
  std::vector<e11::BodyKey> all;
  if (!e11::BodyKeys(e11::SpanOf(data), e11::SpanOf(T11Bytes()), all, ctx))
    return false;
  out.clear();
  for (auto &k : all)
    if (k.has_pose)
      out.push_back(std::move(k));
  return true;
}

// full_pose: one 0x7d record (f32 root, the 21 bones)
inline Bytes FullPose(const e11::V3 &root, const std::array<std::array<int, 3>, 21> &bones) {
  Bytes out = {0x7d, 0};
  for (double v : root)
    AppF(out, v);
  const auto &m1 = e11::TypesM1();
  for (int k = 0; k < 21; ++k)
    WrBone(out, bones[size_t(k)], m1[size_t(k)]);
  return out;
}

inline size_t PoseSize(const Bytes &r) {
  Bytes ev, pose;
  old::SplitRecord(r, ev, pose);
  return pose.size();
}

// cut: records [f0, f1) re-based to frame 0; a cut inside the track starts with the state at f0 (a character: a
// full pose; a camera: its last key, count 0)
inline bool Cut(Kind kind, const std::vector<Rec> &recs, int f0, int f1, std::vector<Rec> &out) {
  out.clear();
  for (const auto &rc : recs)
    if (rc.f >= f0 && rc.f < f1)
      out.push_back({rc.f - f0, rc.r});
  if (!f0 || (kind != kChar && kind != kCamera))
    return true;
  if (!out.empty() && out[0].f == 0 && PoseSize(out[0].r) >= 2)
    return true;
  Bytes head;
  if (kind == kChar) {
    std::vector<Rec> before;
    for (const auto &rc : recs)
      if (rc.f < f0)
        before.push_back(rc);
    Bytes data;
    std::vector<e11::BodyKey> ks;
    if (!MakeStream(before, f0, data) || !PosedKeys(data, ks))
      return false;
    if (!ks.empty())
      head = FullPose(ks.back().root, ks.back().bones);
  } else {
    for (const auto &rc : recs)
      if (rc.f < f0) {
        Bytes ev, pose;
        old::SplitRecord(rc.r, ev, pose);
        if (pose.size() == 29)
          head = pose;
      }
    if (!head.empty())
      head[0] = 0;
  }
  if (head.empty())
    return true;
  if (!out.empty() && out[0].f == 0) {
    Bytes ev, pose;
    old::SplitRecord(out[0].r, ev, pose);
    out[0].r = old::JoinRecord(ev, head);
  } else {
    out.insert(out.begin(), Rec{0, head});
  }
  return true;
}

// intro_end: the frame where HCTP segment 0's hidden intro ends (the first camera cut at or after the entrant comes
// up from below the stage); 0 = no intro
inline int IntroEnd(const std::vector<Rec> &chr, const std::vector<Rec> &cam, double hidden_y = 15.0) {
  if (chr.empty())
    return 0;
  int last = 0;
  for (const auto &rc : chr)
    last = std::max(last, rc.f);
  Bytes data;
  std::vector<e11::BodyKey> ks;
  if (!MakeStream(chr, last + 1, data) || !PosedKeys(data, ks) || ks.empty() || ks[0].root[1] * 0.01 < hidden_y)
    return 0;
  int up = -1;
  for (const auto &k : ks)
    if (k.root[1] * 0.01 < hidden_y) {
      up = k.frame;
      break;
    }
  if (up < 0)
    return 0;
  for (const auto &rc : cam) {
    Bytes ev, pose;
    old::SplitRecord(rc.r, ev, pose);
    if (rc.f >= up && pose.size() == 29 && pose[0] == 0)
      return rc.f;
  }
  return up;
}

// a 2011 slot (212 bytes): slot, on, track id, x = slot, the parameters (f32 from +12), the parent
inline Bytes Slot11(int j, int on, uint32_t evt_id, const std::vector<double> &params, uint16_t parent) {
  Bytes s(old::kSlot, 0);
  svrfmt::PutBe16(&s[0], uint16_t(j));
  s[2] = uint8_t(on);
  svrfmt::PutBe32(&s[4], evt_id);
  svrfmt::PutBe32(&s[8], uint32_t(j));
  for (size_t i = 0; i < params.size() && 12 + 4 * i + 4 <= old::kSlot - 4; ++i)
    svrfmt::PutBeF(&s[12 + 4 * i], float(params[i]));
  svrfmt::PutBe16(&s[old::kSlot - 4], parent);
  return s;
}

struct Part {
  int seg;          // the source segment
  int a;            // from frame
  int b;            // to frame, -1: its end
};

// build: script `objs` and the entrance's bank -> SvR 2011's script and bank
inline bool Build(const std::vector<Obj> &objs, const Bytes &bank_raw, bool svr04, int number, const std::string &name,
                  Bytes &evp11, Bytes &evt11, std::string *why, std::vector<std::string> *notes) {
  auto fail = [why](const std::string &w) {
    if (why)
      *why = w;
    return false;
  };
  Bytes T;
  std::vector<HEntry> ents;
  if (!ReadHBank(bank_raw, T, ents))
    return fail("its motion bank can't be read");
  std::map<std::tuple<uint32_t, int, int>, const HEntry *> tracks;
  for (const auto &e : ents)
    tracks[{e.id, e.x, e.y}] = &e;
  if (objs.empty())
    return fail("its script has no object");
  std::vector<Kind> kinds;
  size_t maxs = 0;
  for (const auto &o : objs) {
    kinds.push_back(KindOf(o));
    maxs = std::max(maxs, o.slots.size());
    if (KindOf(o) == kProp && o.model == 2035)
      return fail("a motorbike entrance (not ported yet)");
  }
  const int nseg = int(std::min<size_t>(svr04 ? 24 : 5, maxs));
  const bool ground_fix = true;
  std::map<std::string, int> rep;
  struct Conv {
    Kind kind;
    std::vector<Rec> recs;
    int frames;
  };
  std::map<std::pair<int, int>, Conv> conv;
  std::map<int, Shifts> shifts;
  std::vector<int> order;
  for (int pass = 0; pass < 3; ++pass)
    for (size_t i = 0; i < objs.size(); ++i)
      if ((pass == 0 && kinds[i] == kChar) || (pass == 1 && kinds[i] == kCamera) ||
          (pass == 2 && kinds[i] != kChar && kinds[i] != kCamera))
        order.push_back(int(i));
  int ent = 0;
  for (size_t i = 0; i < kinds.size(); ++i)
    if (kinds[i] == kChar) {
      ent = int(i);
      break;
    }
  for (int i : order) {
    const Obj &o = objs[size_t(i)];
    const Kind tk = kinds[size_t(i)] == kChar || kinds[size_t(i)] == kCamera || kinds[size_t(i)] == kProp
                        ? kinds[size_t(i)]
                        : kRope;
    for (int k = 0; k < nseg && k < int(o.slots.size()); ++k) {
      const Slot &s = o.slots[size_t(k)];
      auto it = tracks.find({s.tid, int(s.tx & 0xFF), int(s.ty & 0xFF)});
      if (it == tracks.end() || s.tx > 0xFF || s.ty > 0xFF)
        it = tracks.find({s.tid | kCamFlag, int(s.tx & 0xFF), int(s.ty & 0xFF)});
      if (it == tracks.end() || s.tx > 0xFF || s.ty > 0xFF || it->second->data.empty())
        continue;
      const HEntry &e = *it->second;
      if (tk == kChar && i == 0) {
        Shifts sh;
        if (ground_fix && !CharKeysShift(e.data, sh))
          return fail("a character track can't be read");
        shifts[k] = sh;
      }
      Conv c{tk, {}, 0};
      const auto sit = shifts.find(k);
      if (!ConvertRecords(tk, e.data, T, ground_fix, tk == kCamera && sit != shifts.end() ? &sit->second : nullptr,
                          c.recs, c.frames, rep))
        return fail("a track can't be converted");
      c.frames = std::max(c.frames, int(e.frames));
      conv[{i, k}] = std::move(c);
    }
  }
  int cam = -1;
  for (size_t i = 0; i < kinds.size(); ++i)
    if (kinds[i] == kCamera) {
      cam = int(i);
      break;
    }
  // the plan: 2011 segment -> the source's parts
  std::map<int, std::vector<Part>> pl;
  int intro = 0;
  if (svr04) {
    static const int groups[5][2] = {{0, 4}, {4, 9}, {9, 15}, {15, 19}, {19, 24}};
    for (int j = 0; j < 5; ++j)
      if (groups[j][0] < nseg)
        for (int k = groups[j][0]; k < std::min(groups[j][1], nseg); ++k)
          pl[j].push_back({k, 0, -1});
  } else {
    if (conv.count({ent, 0}) && cam >= 0 && conv.count({cam, 0}))
      intro = IntroEnd(conv[{ent, 0}].recs, conv[{cam, 0}].recs);
    if (nseg == 5 && intro) {
      pl[0] = {{0, 0, intro}};
      pl[1] = {{0, intro, -1}};
      pl[2] = {{1, 0, -1}};
      pl[3] = {{2, 0, -1}, {3, 0, -1}};
      pl[4] = {{4, 0, -1}};
    } else {
      for (int k = 0; k < nseg; ++k)
        pl[k] = {{k, 0, -1}};
    }
  }
  if (notes) {
    std::string s = "segments:";
    for (const auto &[j, parts] : pl) {
      s += " 2011 " + std::to_string(j) + " <-";
      for (const auto &p : parts)
        s += " " + std::to_string(p.seg) + "[" + std::to_string(p.a) + ".." + (p.b < 0 ? "" : std::to_string(p.b)) + ")";
      s += ";";
    }
    notes->push_back(s);
  }
  auto ent_frames = [&](int hk) {
    const auto it = conv.find({ent, hk});
    return it == conv.end() ? 0 : it->second.frames;
  };
  old::Bank bank;
  bank.head = {'Y', 'M', 'K', 's', 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  svrfmt::App(bank.head, T11Bytes());
  std::map<std::pair<int, int>, const Slot *> slot_src;  // (object, 2011 segment) -> the source slot for its EVP slot
  for (size_t i = 0; i < objs.size(); ++i) {
    const Obj &o = objs[i];
    for (const auto &[j, parts] : pl) {
      std::vector<std::pair<std::vector<Rec>, int>> got;
      bool have = false;
      for (const auto &p : parts) {
        const int b2 = p.b < 0 ? ent_frames(p.seg) : p.b;
        const auto it = conv.find({int(i), p.seg});
        if (it != conv.end() && it->second.kind == kProp) {
          // (one-frame prop poses: only the first part's, held for the segment)
          got.push_back({have ? std::vector<Rec>() : it->second.recs, b2 - p.a});
          have = true;
        } else if (it != conv.end()) {
          std::vector<Rec> c;
          if (!Cut(it->second.kind, it->second.recs, p.a, b2, c))
            return fail("a track can't be cut");
          got.push_back({std::move(c), b2 - p.a});
          have = true;
        } else {
          got.push_back({{}, b2 - p.a});
        }
      }
      int total = 0;
      for (const auto &g : got)
        total += g.second;
      // (ours: a segment the entrant isn't in - SvR 2004 3155's sub-scene 19 - lasts 0 frames: no motion; an empty one
      // shared the next motion's offset in the bank, and that camera track was read as a body)
      if (have && total > 0) {
        std::vector<Rec> all;
        int base = 0;
        for (auto &[rs, n] : got) {
          for (auto &rc : rs)
            all.push_back({rc.f + base, std::move(rc.r)});
          base += n;
        }
        Bytes data;
        if (!MakeStream(all, base, data))
          return fail("a track's frames run backward");
        if (data.empty())
          data.push_back(0);  // (a motion of no record: one "skip 0", its own bytes in the bank)
        old::InsertMotion(bank, old::kIdShift + uint32_t(i), uint8_t(5 * j), 0, data, uint32_t(std::max(base, 0)),
                          old::kRt2011);
        ++rep["tracks"];
      }
      int hk0 = parts[0].seg;
      for (const auto &p : parts)
        if (conv.count({int(i), p.seg})) {
          hk0 = p.seg;
          break;
        }
      slot_src[{int(i), j}] = hk0 < int(o.slots.size()) ? &o.slots[size_t(hk0)] : nullptr;
    }
  }
  // the script
  old::Evp e;
  e.num = uint16_t(number);
  for (size_t i = 0; i < 29 && i < name.size(); ++i)
    e.name[i] = uint8_t(name[i]);
  e.f10 = 0x10000;
  e.f18 = 0x10000;
  e.f44 = 0;
  for (size_t i = 0; i < objs.size(); ++i) {
    const Obj &so = objs[i];
    const Kind kind = kinds[i];
    old::Obj o;
    o.idx = uint32_t(i);
    o.model = so.model;
    if (kind == kChar)
      o.model = int(i) == ent ? old::kPreview11 : old::kGeneric11;
    else if (kind == kProp && so.model == 2019)
      o.model = 2014;  // (HCTP's folded WWE Title, 2011's "WWE Title - Folded")
    o.t0 = so.t0;
    o.t1 = so.t1;
    o.w4 = 0xFFFFFFFF;
    o.w5 = 0;
    o.lo = 0;
    for (int jj = 0; jj < kSlots11; ++jj) {
      const Slot *s = nullptr;
      if (jj % 5 == 0)
        if (const auto it = slot_src.find({int(i), jj / 5}); it != slot_src.end())
          s = it->second;
      if (!s) {
        o.slots.push_back(Slot11(jj, 0, old::kIdShift + uint32_t(i), {}, old::kNone16));
        continue;
      }
      std::vector<double> p = {0.0};
      for (float v : s->params)
        p.push_back(v);
      if (ground_fix && s->parent == old::kNone16 && kind != kCamera && (p[1] != 0.0 || p[2] != 0.0 || p[3] != 0.0))
        p[2] += ShiftAt(p[3]);
      o.slots.push_back(Slot11(jj, s->on, old::kIdShift + uint32_t(i), p, s->parent));
    }
    e.objs.push_back(std::move(o));
  }
  e.tail = true;
  e.tail_num = uint16_t(number);
  {
    old::Rec r1;
    r1.type = 1, r1.z = 0, r1.v = 100;
    r1.items = {{2, 0, 999}, {1, 0, 0}, {1, 0, 0}};
    old::Rec r8;
    r8.type = 8, r8.z = 0, r8.v = 100;
    r8.items = {{3, 0, 999}, {3, 0, 0}, {3, 0, 0}};
    e.recs = {r1, r8};
  }
  evp11 = old::BuildEvp(e);
  if (!old::WriteBank(bank, evt11))
    return fail("its tracks can't be written");
  if (notes)
    for (const auto &[k, n] : rep)
      notes->push_back(k + ": " + std::to_string(n));
  return old::Check(evp11, evt11, why);
}

// The game's EVTENT.PAC rows.
inline bool Evtent(const disc::GameDisc &g, std::vector<Row> &rows) { return Dpac(g, "PAC/EVTENT.PAC", rows); }

}  // namespace detail

// The entrances' names (PAC/MOVES.PAC, group MOVE / MOVS, LIST sub-entry 2: u16 count, {u16 number, char name[30]}).
inline std::map<int, std::string> Names(const disc::GameDisc &g) {
  using namespace detail;
  std::map<int, std::string> out;
  std::vector<Row> rows;
  if (!Dpac(g, "PAC/MOVES.PAC", rows))
    return out;
  for (const auto &r : rows) {
    if (r.group.rfind("MOV", 0) || r.name != "LIST")
      continue;
    Bytes b;
    if (!ReadRow(g, "PAC/MOVES.PAC", r, b))
      continue;
    if (svrfmt::IsBpe(b)) {
      Bytes u;
      if (svrfmt::BpeDecode(b, u))
        b.swap(u);
    }
    const auto subs = Pac(b);
    const auto it = subs.find(2);
    if (it == subs.end())
      continue;
    const Bytes &s = it->second;
    const uint32_t cnt = U16(s, 0);
    for (uint32_t k = 0; k < cnt && 2 + 32 * size_t(k + 1) <= s.size(); ++k) {
      const size_t q = 2 + 32 * size_t(k);
      std::string nm;
      for (size_t c = 0; c < 30 && s[q + 2 + c]; ++c) {
        const uint8_t ch = s[q + 2 + c];
        if (ch < 0x80) {
          nm += char(ch);
        } else {  // (latin-1 to UTF-8)
          nm += char(0xC0 | ch >> 6);
          nm += char(0x80 | (ch & 0x3F));
        }
      }
      out[U16(s, q)] = nm;
    }
  }
  return out;
}

// Its entrances: number -> name ("" when MOVES.PAC hasn't it); the placeholders (512-byte banks) left out.
inline std::map<int, std::string> List(const disc::GameDisc &g, uint32_t title) {
  using namespace detail;
  std::map<int, std::string> out;
  if (!Handles(title))
    return out;
  std::vector<Row> rows;
  if (!Evtent(g, rows))
    return out;
  std::map<int, uint32_t> banks;
  const Row *sevp = nullptr;
  for (const auto &r : rows) {
    if (r.group == "EVET")
      if (const int n = Digits(r.name); n >= 0)
        banks[n] = r.size;
    if (r.group == "ENTR" && r.name == "SEVP")
      sevp = &r;
  }
  Bytes sd;
  std::map<int, std::vector<Obj>> script;
  if (!sevp || !ReadRow(g, "PAC/EVTENT.PAC", *sevp, sd) || !ParseSevp(sd, script))
    return out;
  const auto names = Names(g);
  for (const auto &[n, objs] : script) {
    const auto b = banks.find(n);
    if (b == banks.end() || b->second <= 0x200 || objs.empty())
      continue;
    const auto nm = names.find(n);
    out[n] = nm != names.end() ? nm->second : std::string();
  }
  return out;
}

// Entrance `scene` of the game `title` (Here Comes the Pain, SvR 2004) as SvR 2011's, numbered `number`: its script
// (evp11) and track bank (evt11). False (and why) when the game hasn't it or it isn't ported.
inline bool Convert(const disc::GameDisc &g, uint32_t title, int scene, int number, Bytes &evp11, Bytes &evt11,
                    std::string *why, std::vector<std::string> *notes = nullptr) {
  using namespace detail;
  auto fail = [why](const char *w) {
    if (why)
      *why = w;
    return false;
  };
  if (why)
    why->clear();
  if (!Handles(title))
    return fail("not a PS2 game this converter reads");
  std::vector<Row> rows;
  if (!Evtent(g, rows))
    return fail("PAC/EVTENT.PAC can't be read");
  const Row *sevp = nullptr, *bank = nullptr;
  for (const auto &r : rows) {
    if (r.group == "ENTR" && r.name == "SEVP")
      sevp = &r;
    if (r.group == "EVET" && Digits(r.name) == scene)
      bank = &r;
  }
  Bytes sd, bd;
  std::map<int, std::vector<Obj>> script;
  if (!sevp || !ReadRow(g, "PAC/EVTENT.PAC", *sevp, sd) || !ParseSevp(sd, script))
    return fail("its entrance scripts can't be read");
  const auto it = script.find(scene);
  if (it == script.end() || !bank || bank->size <= 0x200 || !ReadRow(g, "PAC/EVTENT.PAC", *bank, bd))
    return fail("no such entrance in its game");
  std::string name = Names(g)[scene];
  if (name.empty())
    name = (title == kSvr04 ? "SvR 2004 " : "HCTP ") + std::to_string(scene);
  return Build(it->second, bd, title == kSvr04, number, name, evp11, evt11, why, notes);
}

}  // namespace ps2_old_entrance
