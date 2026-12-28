// An entrance of a PS2 SmackDown! game older than SvR 2007 (2.0, "PS2 sources", lot 3) made a SvR 2011 one (its
// script, "0FOP" with 2011's 32-byte objects, and a YMKs track bank); svr_scenes.h then makes it WWE '12's as a SvR
// 2007-2010 one. Just Bring It, Shut Your Mouth, Here Comes the Pain, SvR 2004 and SvR 2006.
//
// Rewritten in C++ from Kaiko's tools/hctp_entrance.py, hctp_motion.py, sym_entrance.py, jbi_entrance.py and
// svr06_entrance.py (WWE SmackDown vs. Raw 2011 PC port, MIT licence, KaikoClanworth1 and contributors,
// https://github.com/KaikoClanworth1/wwe-svr2011-pc; his notes docs/HCTP_ENTRANCES.md, OTHER_GAMES_ENTRANCES.md). The
// player's own disc, read in place: a mod made from it is for their own use, never shared (manifest private=1).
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
// Not ported (yet): the motorbike entrances (HCTP's bike rides on its rider's track: Kaiko bakes it), Create-An-Entrance parts.
#pragma once

#include <algorithm>
#include <array>
#include <cctype>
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
inline bool Handles(uint32_t title) {
  return title == kHctp || title == kSvr04 || title == kSym || title == kJbi || title == kSvr06;
}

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
// half: Shut Your Mouth's (sym_entrance.dpac: the count field is twice the rows, no numbered groups)
inline bool Dpac(const disc::GameDisc &g, const std::string &file, std::vector<Row> &rows, bool half = false) {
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
    if (half) {
      for (uint32_t i = 0; i < n / 2; ++i) {
        const size_t p = off + 8 + 8 * size_t(i);
        if (p + 8 > 0x4000)
          return false;
        rows.push_back({tag, strip(&h[p], 4), 0x4000 + uint64_t(U16(h, p + 4)) * 0x800, uint32_t(U16(h, p + 6)) * 0x100});
      }
      off += 8 + 8 * size_t(n / 2);
    } else if (n & 0x8000) {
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
  bool has_root = false, root_f = false;  // (root_f: an f32 root, 0x7d / 0x7f)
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
// A character pose; false on an unknown op, an overrun or trailing bytes (conv_char_pose refuses those). stop: where
// the sub-records end, trailing bytes allowed (decode_body's 'trail').
inline bool DecodeBody(const Bytes &pose, const int *types, std::vector<Sub> &subs, size_t *stop = nullptr) {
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
      s.count = pose[p + 1], s.has_root = true, s.root_f = op == 0x7f;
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
        s.count = pose[p + 1], ok = RootF(pose, p + 2, s.root), q = p + 14, s.root_f = true;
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
  if (stop) {
    *stop = p;
    return true;
  }
  return p == n;  // (no trailing byte)
}
// An object's pose (decode_obj): every node x y z.
inline bool DecodeObj(const Bytes &pose, std::vector<Sub> &subs, size_t *stop = nullptr) {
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
  if (stop) {
    *stop = p;
    return true;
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
      ev2 = FilterEvents(ev, T, {182, 187, 188});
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

// ---- the hands (after Kaiko's hand_tracks.py / svr06_hands.py, 2026-12-28; the fingers were left open). JBI, SYM, HCTP
// and SvR 2004 switch hand shapes by event (op 16 `10 ss iiii`: ss 1 left / 2 right, the shape's number), 2011's
// entrances animate the fingers on the tracks y3 (left) / y2 (right): 5-byte sub-records [joint][count][s8 x y z], joint
// 0-14 left, 15-29 right, 1.40625 degrees a step. The shapes come from the player's own disc (Kaiko: SvR 2011's m.pac):
// M.PAC MOT/GAME item 6 (HCTP, 2004), MOT/PTS (SYM): 0x79 left / 0x78 right, count, u16 joint mask, 3 s8 a joint; JBI's
// MOT/PTS: 2 joints a finger, 0x3B + n left / 0x45 + n right, the even ones 3 s16, the odd ones 1 (z).

inline bool RecordsHw(const Bytes &data, std::vector<Rec> &out);
using HandShape = std::array<std::array<int8_t, 3>, 15>;
struct HandSub {
  int k = 0, count = 0;
  std::array<int8_t, 3> v{};
};
// the sub-records of a 2006-form hand pose (0x78 / 0x79 groups, single joints); false: not one (faces: 0x77)
inline bool HandPose(const Bytes &pose, std::vector<HandSub> &out) {
  out.clear();
  size_t p = 0;
  auto v3 = [&](size_t q) { return std::array<int8_t, 3>{int8_t(pose[q]), int8_t(pose[q + 1]), int8_t(pose[q + 2])}; };
  while (p < pose.size()) {
    const uint8_t op = pose[p];
    if (op == 0x78 || op == 0x79) {
      if (p + 4 > pose.size())
        return false;
      const int mask = pose[p + 2] | pose[p + 3] << 8, count = pose[p + 1];
      p += 4;
      for (int i = 0; i < 15; ++i)
        if (mask >> i & 1) {
          if (p + 3 > pose.size())
            return false;
          out.push_back({(op == 0x78 ? 15 : 0) + i, count, v3(p)});
          p += 3;
        }
      if (p + 1 == pose.size())  // (SYM: a halfword-framed record's pad)
        return true;
    } else if (op < 30 && p + 5 <= pose.size()) {
      out.push_back({op, pose[p + 1], v3(p + 2)});
      p += 5;
    } else {
      return false;
    }
  }
  return !out.empty();
}
// {the shape's number (0-199 left, 200 on right): its joints}; empty if the disc hasn't them
inline std::map<int, HandShape> HandLibrary(const disc::GameDisc &g, uint32_t title) {
  std::map<int, HandShape> out;
  const bool pts = title == kJbi || title == kSym;
  const char *file = title == kJbi ? "M.PAC" : "PAC/M.PAC";
  std::vector<Row> rows;
  Dpac(g, file, rows, true);
  Bytes d;
  for (const auto &r : rows)
    if (r.group == "MOT" && r.name == (pts ? "PTS" : "GAME") && ReadRow(g, file, r, d))
      break;
  if (!pts && !d.empty()) {
    const auto items = Pac(d);
    const auto it = items.find(6);
    d = it == items.end() ? Bytes() : it->second;
  }
  Bytes T;
  std::vector<HEntry> ents;
  if (d.empty() || !ReadHBank(d, T, ents))
    return out;
  auto s8 = [](int v) { return int8_t(std::clamp(v, -127, 127)); };
  for (const auto &e : ents) {
    std::vector<Rec> recs;
    if (e.id >= 400 || e.data.empty() || out.count(int(e.id)) ||
        !(pts ? RecordsHw(e.data, recs) : HRecords(e.data, recs)) || recs.empty())
      continue;
    Bytes ev, pose;
    old::SplitRecord(recs[0].r, ev, pose);
    HandShape sh{};
    if (title == kJbi) {
      if (pose.size() != 60)
        continue;
      size_t p = 0;
      bool ok = true;
      for (int n = 0; n < 10 && ok; ++n) {
        ok = p + (n % 2 ? 4 : 8) <= pose.size() && (pose[p] == 0x3B + n || pose[p] == 0x45 + n);
        if (!ok)
          break;
        auto a = [&](size_t q) { return int(std::lround(int16_t(U16(pose, q)) / 256.0)); };
        const size_t j = size_t(n / 2 * 3);
        if (n % 2 == 0) {
          sh[j] = {s8(a(p + 2)), s8(a(p + 4)), s8(a(p + 6))};
          p += 8;
        } else {  // (one joint there, two here: its bend shared)
          const int z = a(p + 2);
          sh[j + 1][2] = s8(z - z * 2 / 5), sh[j + 2][2] = s8(z * 2 / 5);
          p += 4;
        }
      }
      if (!ok)
        continue;
    } else {
      std::vector<HandSub> subs;
      if (!HandPose(pose, subs) || subs.size() != 15)
        continue;
      for (const auto &x : subs)
        sh[size_t(x.k % 15)] = x.v;
    }
    out[int(e.id)] = sh;
  }
  if (title == kJbi)  // (its thumb's rest isn't 2011's: turned from its own idle hand, 10 / 210)
    for (int lo : {0, 200}) {
      const auto idle = out.find(lo + 10);
      if (idle == out.end())
        continue;
      const HandShape rest = idle->second;
      for (auto &[n, sh] : out)
        if (n >= lo && n < lo + 200)
          for (size_t j = 0; j < 3; ++j)
            for (size_t a = 0; a < 3; ++a)
              sh[j][a] = s8(sh[j][a] - rest[j][a]);
    }
  return out;
}
constexpr uint8_t kHandEvents[] = {0x40, 5, 0, 0, 0, 0, 0x89, 0, 1, 0, 0};  // (frame 0 of every stock y1-y3 track)
inline Bytes HandRecord(const HandShape &sh, int hand, bool first) {
  Bytes pose;
  for (size_t j = 0; j < 15; ++j) {
    pose.push_back(uint8_t((hand == 2 ? 15 : 0) + j));
    pose.push_back(0);
    for (int8_t v : sh[j])
      pose.push_back(uint8_t(v));
  }
  return old::JoinRecord(first ? Bytes(std::begin(kHandEvents), std::end(kHandEvents)) : Bytes(), pose);
}
// One hand's track over n frames from its events {frame, shape}: each shape reached in 5 frames (Kaiko's BLEND); `cur`
// the shape it starts with, then the one it ends with.
inline std::vector<Rec> HandTrack(const std::vector<std::pair<int, int>> &events, int n, int hand,
                                  const std::map<int, HandShape> &lib, HandShape &cur) {
  std::vector<Rec> out;
  HandShape from = cur, to = cur;
  int at = -100, last = 0;
  size_t i = 0;
  for (int f = 0; f < n; ++f) {
    const HandShape before = cur;
    for (; i < events.size() && events[i].first <= f; ++i)
      if (const auto it = lib.find(events[i].second); it != lib.end())
        from = cur, to = it->second, at = f;
    if (const int t = f - at + 1; t <= 5)
      for (size_t j = 0; j < 15; ++j)
        for (size_t a = 0; a < 3; ++a)
          cur[j][a] = int8_t(std::lround(from[j][a] + (to[j][a] - from[j][a]) * t / 5.0));
    if (f && cur == before)
      continue;
    if (f > last + 1)  // (held until then)
      out.push_back({f - 1, HandRecord(before, hand, false)});
    out.push_back({f, HandRecord(cur, hand, !f)});
    last = f;
  }
  return out;
}

// How a game's script maps to 2011's (hctp_entrance.GAMES + build's arguments).
struct Cfg {
  int segments = 5;                              // the source segments read
  std::vector<std::pair<int, int>> groups;       // 2011 segment j <- source segments [a, b); none: HCTP's plan
  bool ground_fix = true;                        // HCTP's raised stage brought down (SYM / JBI: done before)
  std::map<int, int> props = {{2019, 2014}, {2044, 2049}};  // prop models -> 2011's; Triple H's bottle -> WWE '12's
  std::map<int, HandShape> hands;                // its hand shapes (HandLibrary); none: the fingers left as they are
};
inline Cfg CfgHctp() { return {}; }
inline Cfg CfgSvr04() { return {24, {{0, 4}, {4, 9}, {9, 15}, {15, 19}, {19, 24}}}; }

// build: script `objs` and the entrance's bank (its event size table and motions) -> SvR 2011's script and bank
inline bool Build(const std::vector<Obj> &objs, const Bytes &T, const std::vector<HEntry> &ents, const Cfg &cfg,
                  int number, const std::string &name, Bytes &evp11, Bytes &evt11, std::string *why,
                  std::vector<std::string> *notes) {
  auto fail = [why](const std::string &w) {
    if (why)
      *why = w;
    return false;
  };
  if (T.size() < 256)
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
  const int nseg = int(std::min<size_t>(size_t(cfg.segments), maxs));
  const bool ground_fix = cfg.ground_fix;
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
  if (!cfg.groups.empty()) {
    for (int j = 0; j < int(cfg.groups.size()); ++j)
      if (cfg.groups[size_t(j)].first < nseg)
        for (int k = cfg.groups[size_t(j)].first; k < std::min(cfg.groups[size_t(j)].second, nseg); ++k)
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
  // a source track's hand events in frames [a, b), moved to `to`
  auto hand_events = [&](size_t i, int k, int a, int b, int to, std::vector<std::pair<int, int>> (&evs)[2]) {
    if (k >= int(objs[i].slots.size()))
      return;
    const Slot &s = objs[i].slots[size_t(k)];
    const auto it = tracks.find({s.tid, int(s.tx & 0xFF), int(s.ty & 0xFF)});
    std::vector<Rec> recs;
    if (it == tracks.end() || !HRecords(it->second->data, recs))
      return;
    for (const auto &rc : recs) {
      if (rc.f < a || rc.f >= b)
        continue;
      Bytes ev, pose;
      old::SplitRecord(rc.r, ev, pose);
      std::vector<old::Event> lst;
      if (!ev.empty())
        old::ParseEvents(ev, T.data(), lst);
      for (const auto &x : lst)
        if (x.op == 16 && x.b.size() >= 4 && (x.b[1] == 1 || x.b[1] == 2))
          evs[x.b[1] - 1].push_back({to + rc.f - a, x.b[2] | x.b[3] << 8});
    }
  };
  std::map<std::pair<int, int>, const Slot *> slot_src;  // (object, 2011 segment) -> the source slot for its EVP slot
  for (size_t i = 0; i < objs.size(); ++i) {
    const Obj &o = objs[i];
    const bool hands = kinds[i] == kChar && cfg.hands.count(10) && cfg.hands.count(210);
    HandShape shape[2]{};
    if (hands)
      shape[0] = cfg.hands.at(10), shape[1] = cfg.hands.at(210);  // (the hands at rest)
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
        if (hands) {
          std::vector<std::pair<int, int>> evs[2];
          int to = 0;
          for (const auto &p : parts) {
            const int b2 = p.b < 0 ? ent_frames(p.seg) : p.b;
            hand_events(i, p.seg, p.a, b2, to, evs);
            to += b2 - p.a;
          }
          for (int h = 0; h < 2; ++h) {
            Bytes hd;
            if (!MakeStream(HandTrack(evs[h], std::max(base, 1), h + 1, cfg.hands, shape[h]), std::max(base, 1), hd))
              return fail("a hand's frames run backward");
            old::InsertMotion(bank, old::kIdShift + uint32_t(i), uint8_t(5 * j), uint8_t(h ? 2 : 3), hd,
                              uint32_t(std::max(base, 1)), old::kRt2011);
            rep["hand events"] += int(evs[h].size());
          }
        }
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
    else if (kind == kProp && cfg.props.count(so.model))
      o.model = uint32_t(cfg.props.at(so.model));  // (HCTP 2019 / SYM 172: the folded WWE Title, 2011's 2014)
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

// ---- Shut Your Mouth and Just Bring It (Kaiko's sym_entrance.py and jbi_entrance.py): a front end making a 5-slot
// HCTP-form script (one slot per 2011 segment, the takes already placed) and bank for Build.
//
// Shut Your Mouth: PAC/EVTENT.PAC (a DPAC whose counts are twice the rows), EVET/<n> the banks, ENTR/SYDT the scripts:
// u16 n; per entrance u16 number, u16 0, u16 casts; per cast u16 idx, u16 model, u8 type[4], u16 slots; per slot (37
// bytes) u16 slot, u8 on, u32 track id / x / y, f32 x y z yaw ?, u16 parent. Frame streams are halfword-framed (b <
// 0x80 skips b frames, else a record of (b & 0x7f) * 2 bytes, zero-padded); character roots and camera positions are
// relative to their slot (position + yaw), baked to the arena here, with the raised stage brought to 2011's floor.
// Just Bring It: EN3.PAC at the root (a DPAC, one group ENMT of BCD-numbered rows), a row a "PAC " (item 0 the bank,
// item 1 the script text: line 1 the characters, 2 their models, 7 the takes, then per take 6 rows "x,y,z,yaw"
// (1/100 units, degrees)); tracks (9000 + take, 0, cast) for characters, (25384 + take, 0, 50) the camera (keys with no
// event block, spans >= 0x80 split); names from the ELF's roster and tag / trio tables.

constexpr double kOutsideZ = 80.0, kRing = 30.0, kPiS = 3.14159265358979323846;
constexpr uint32_t kJbiChar = 9000, kJbiCam = 25384, kJbiCamY = 50;

struct SSlot {
  int slot = 0;
  uint8_t on = 0;
  uint32_t tid = 0, tx = 0, ty = 0;
  double params[5] = {};
  uint16_t parent = old::kNone16;
  bool has_at = false;  // (JBI: the floor fix goes by where the entrant starts, at_z)
  double at_z = 0;
};
struct SObj {
  uint16_t idx = 0, model = 0;
  uint32_t t0 = 0, t1 = 0;
  std::vector<SSlot> slots;
};
struct SEntrance {
  Bytes T;
  std::vector<HEntry> ents;
  std::vector<SObj> objs;
};

// sym_entrance._kind: character, camera, prop, the rest as ropes
inline Kind SKind(const SObj &o) {
  Obj t;
  t.t0 = o.t0;
  t.t1 = o.t1;
  const Kind k = KindOf(t);
  return k == kChar || k == kCamera || k == kProp ? k : kRope;
}

inline bool ParseSydt(const Bytes &d, std::map<int, std::vector<SObj>> &out) {
  out.clear();
  const uint32_t n = U16(d, 0);
  size_t p = 2;
  for (uint32_t e = 0; e < n; ++e) {
    if (p + 6 > d.size())
      return false;
    const int num = U16(d, p);
    const uint32_t nc = U16(d, p + 4);
    p += 6;
    std::vector<SObj> objs;
    for (uint32_t j = 0; j < nc; ++j) {
      if (p + 10 > d.size())
        return false;
      SObj o;
      o.idx = U16(d, p);
      o.model = U16(d, p + 2);
      uint8_t b[8] = {};  // (sevp_types: [1 if type is 0 else 0] + type + 3 zeros, read big-endian)
      b[0] = !(d[p + 4] | d[p + 5] | d[p + 6] | d[p + 7]);
      memcpy(b + 1, &d[p + 4], 4);
      o.t0 = svrfmt::Be32(b);
      o.t1 = svrfmt::Be32(b + 4);
      const uint32_t ns = U16(d, p + 8);
      p += 10;
      for (uint32_t k = 0; k < ns; ++k) {
        if (p + 37 > d.size())
          return false;
        SSlot s;
        s.slot = U16(d, p);
        s.on = d[p + 2];
        s.tid = U32(d, p + 3);
        s.tx = U32(d, p + 7);
        s.ty = U32(d, p + 11);
        for (int m = 0; m < 5; ++m)
          s.params[m] = svrfmt::LeF(&d[p + 15 + 4 * size_t(m)]);
        s.parent = U16(d, p + 35);
        o.slots.push_back(s);
        p += 37;
      }
      objs.push_back(std::move(o));
    }
    out[num] = std::move(objs);
  }
  return true;
}

// records_hw: a halfword-framed stream's records (pad bytes included)
inline bool RecordsHw(const Bytes &data, std::vector<Rec> &out) {
  out.clear();
  size_t p = 0;
  int f = 0;
  while (p < data.size()) {
    const uint8_t b = data[p];
    if (b < 0x80) {
      f += b, ++p;
      continue;
    }
    const size_t sz = size_t(b & 0x7F) * 2;
    ++p;
    if (!sz || p + sz > data.size())
      return false;
    out.push_back({f, Bytes(data.begin() + std::ptrdiff_t(p), data.begin() + std::ptrdiff_t(p + sz))});
    p += sz;
    ++f;
  }
  return true;
}
// _frame_hw (its inverse)
inline bool FrameHw(const std::vector<Rec> &recs, Bytes &out) {
  out.clear();
  int cur = 0;
  for (const auto &rc : recs) {
    int gap = rc.f - cur;
    if (gap < 0)
      return false;
    while (gap > 0) {
      const int k = std::min(gap, 0x7F);
      out.push_back(uint8_t(k));
      gap -= k;
    }
    Bytes r = rc.r;
    if (r.size() % 2)
      r.push_back(0);
    if (r.empty() || r.size() / 2 > 0x7F)
      return false;
    out.push_back(uint8_t(0x80 | r.size() / 2));
    svrfmt::App(out, r);
    cur = rc.f + 1;
  }
  return true;
}

// strip_pad: the halfword pad byte of a record dropped
inline bool StripPad(Kind kind, const Bytes &rec, Bytes &out) {
  Bytes ev, pose;
  old::SplitRecord(rec, ev, pose);
  if (pose.empty()) {
    out = rec;
    return true;
  }
  if (pose.size() == 1 && pose[0] == 0) {
    out = old::JoinRecord(ev, {});
    return true;
  }
  auto cut_zeros = [&](size_t stop) {
    if (stop >= pose.size())
      return;
    for (size_t i = stop; i < pose.size(); ++i)
      if (pose[i])
        return;
    pose.resize(stop);
  };
  if (kind == kChar && pose.size() > 1) {
    std::vector<Sub> subs;
    size_t stop = 0;
    if (!DecodeBody(pose, kHTypesWide, subs, &stop))
      return false;
    cut_zeros(stop);
  } else if (kind == kCamera && pose.size() == 14 && pose[13] == 0) {
    pose.resize(13);
  } else if (kind == kProp && pose.size() > 1) {
    std::vector<Sub> subs;
    size_t stop = 0;
    if (!DecodeObj(pose, subs, &stop))
      return false;
    cut_zeros(stop);
  } else if (kind == kRope && pose.size() == 6 && pose[5] == 0) {
    pose.resize(5);
  }
  out = old::JoinRecord(ev, pose);
  return true;
}

// frame_hctp: records -> an HCTP frame stream (b < 0x60 skip, 0x60 + u8 size, 0x61-0x7f short)
inline bool FrameHctp(const std::vector<Rec> &recs, Bytes &out) {
  out.clear();
  int cur = 0;
  for (const auto &rc : recs) {
    int gap = rc.f - cur;
    if (gap < 0)
      return false;
    while (gap > 0) {
      const int k = std::min(gap, 0x5F);
      out.push_back(uint8_t(k));
      gap -= k;
    }
    if (rc.r.size() > 255)
      return false;
    if (!rc.r.empty() && rc.r.size() <= 0x1F) {
      out.push_back(uint8_t(0x60 + rc.r.size()));
    } else {
      out.push_back(0x60);
      out.push_back(uint8_t(rc.r.size()));
    }
    svrfmt::App(out, rc.r);
    cur = rc.f + 1;
  }
  return true;
}

// encode_body (HCTP form)
inline Bytes EncodeH(const std::vector<Sub> &subs, const int *types) {
  Bytes out;
  auto bone_of = [](const Sub &s, int k) {
    const Bone *b = s.BoneOf(k);
    return b ? *b : Bone{0, 0, 0};
  };
  auto root = [&](const Sub &s, bool f) {
    for (double v : s.root)
      if (f)
        AppF(out, v);
      else
        App16(out, Clamp16(v));
  };
  for (const auto &s : subs) {
    const int op = s.op;
    if (op == 0x7e || op == 0x7f) {
      out.push_back(uint8_t(op));
      out.push_back(uint8_t(s.count));
      root(s, op == 0x7f);
    } else if (op == 0x7b) {
      out.push_back(0x7b);
      out.push_back(uint8_t(s.ref));
      out.push_back(uint8_t(s.count));
      for (int v : s.trans)
        App16(out, v);
    } else if (op == 0x7d || op == 0x7c || (op >= 0x60 && op <= 0x6f)) {
      out.push_back(uint8_t(op));
      if (op == 0x7d || op == 0x7c)
        out.push_back(uint8_t(s.count));
      root(s, op == 0x7d);
      for (int k = 0; k < 21; ++k)
        WrBone(out, bone_of(s, k), types[k]);
    } else if (op == 0x7a || (op >= 0x50 && op <= 0x5f)) {
      out.push_back(uint8_t(op));
      if (op == 0x7a)
        out.push_back(uint8_t(s.count));
      root(s, false);
      out.push_back(uint8_t(s.mask));
      out.push_back(uint8_t(s.mask >> 8));
      out.push_back(uint8_t(s.mask >> 16));
      for (int k = 0; k < 21; ++k)
        if (s.mask >> k & 1)
          WrBone(out, bone_of(s, k), types[k]);
    } else {
      out.push_back(uint8_t(op));
      out.push_back(uint8_t(s.count));
      WrBone(out, bone_of(s, op), types[op]);
    }
  }
  return out;
}

// ---- slot transforms

using M3 = std::array<std::array<double, 3>, 3>;
inline M3 Rot(int axis, double a) {
  const double c = std::cos(a), s = std::sin(a);
  if (axis == 0)
    return {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
  if (axis == 1)
    return {{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
  return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
}
inline M3 Mm(const M3 &a, const M3 &b) {
  M3 r{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k)
        r[size_t(i)][size_t(j)] += a[size_t(i)][size_t(k)] * b[size_t(k)][size_t(j)];
  return r;
}
inline double WrapPi(double a) {
  double r = std::fmod(a + kPiS, 2 * kPiS);
  if (r < 0)
    r += 2 * kPiS;
  return r - kPiS;
}
inline int S16Round(double v) { return int(int16_t(uint16_t(int64_t(std::nearbyint(v)) & 0xFFFF))); }

// turn_euler: s16 Euler codes (R = Rz Ry Rx) turned by Ry(yaw) in world, the solution nearest prev
inline Bone TurnEuler(const Bone &codes, double yaw, const Bone *prev) {
  const double ang = e11::kAng;
  const M3 R = Mm(Rot(1, yaw), Mm(Mm(Rot(2, codes[2] * ang), Rot(1, codes[1] * ang)), Rot(0, codes[0] * ang)));
  const double sy = std::max(-1.0, std::min(1.0, -R[2][0]));
  const double y = std::asin(sy);
  double x, z;
  if (std::fabs(sy) < 0.99999)
    x = std::atan2(R[2][1], R[2][2]), z = std::atan2(R[1][0], R[0][0]);
  else
    x = 0.0, z = std::atan2(-R[0][1], R[1][1]);
  const double sols[2][3] = {{x, y, z}, {x + kPiS, kPiS - y, z + kPiS}};
  Bone best{};
  long bd = -1;
  for (const auto &sol : sols) {
    Bone cs;
    for (int i = 0; i < 3; ++i)
      cs[size_t(i)] = S16Round(WrapPi(sol[i]) / ang);
    long d = 0;
    if (prev)
      for (int i = 0; i < 3; ++i)
        d += std::abs(S16(cs[size_t(i)] - (*prev)[size_t(i)]));
    if (bd < 0 || d < bd)
      bd = d, best = cs;
  }
  return best;
}

// to_world: slot position + Ry(yaw) p, y + dy
inline void ToWorld(const double *p, const SSlot &s, double dy, double *w) {
  double x = p[0], y = p[1], z = p[2];
  const double yaw = s.params[3];
  if (yaw != 0.0) {
    const double c = std::cos(yaw), sn = std::sin(yaw);
    const double nx = c * x + sn * z, nz = -sn * x + c * z;
    x = nx, z = nz;
  }
  w[0] = x + s.params[0];
  w[1] = y + s.params[1] + dy;
  w[2] = z + s.params[2];
}

// ground_shift: a slot out on the raised stage / ramp put on 2011's floor
inline double GroundShift(const SSlot *s) {
  if (!s)
    return 0.0;
  const double z = s->has_at ? s->at_z : s->params[2];
  return z <= kOutsideZ ? 0.0 : kFloor - s->params[1];
}

// bake_char_pose: roots slot-relative -> world (+ dy), the root bone turned by the slot yaw
inline bool BakeCharPose(const Bytes &pose, const SSlot &slot, double dy, std::map<std::string, int> &rep, bool &have_r0,
                         Bone &r0, Bytes &out) {
  std::vector<Sub> subs;
  if (!DecodeBody(pose, kHTypesWide, subs))
    return false;
  const double yaw = slot.params[3];
  for (auto &s : subs) {
    if (s.op == 0x7b)
      continue;
    if (s.has_root) {
      double p[3], w[3], v[3];
      for (int i = 0; i < 3; ++i)
        p[i] = s.root[i] * 0.01;
      ToWorld(p, slot, dy, w);
      bool fits = true;
      for (int i = 0; i < 3; ++i) {
        v[i] = w[i] / 0.01;
        fits = fits && std::fabs(v[i]) <= 32767;
      }
      if (s.root_f) {
        std::copy(v, v + 3, s.root);
      } else if (fits) {
        for (int i = 0; i < 3; ++i)
          s.root[i] = std::nearbyint(v[i]);
      } else if (s.op == 0x7c || (s.op >= 0x60 && s.op <= 0x6f)) {
        s.op = 0x7d, s.root_f = true;
        std::copy(v, v + 3, s.root);
      } else if (s.op == 0x7e) {
        s.op = 0x7f, s.root_f = true;
        std::copy(v, v + 3, s.root);
      } else {
        for (int i = 0; i < 3; ++i)
          s.root[i] = std::max(-32767.0, std::min(32767.0, std::nearbyint(v[i])));
        ++rep["masked character root clamped to s16"];
      }
    }
    if (yaw != 0.0)
      for (auto &[k, b] : s.bones)
        if (k == 0) {
          b = TurnEuler(b, yaw, have_r0 ? &r0 : nullptr);
          r0 = b, have_r0 = true;
          break;
        }
  }
  out = EncodeH(subs, kHTypesWide);
  return true;
}

// bake_cam_pose: a 13-byte camera key's position slot-relative -> world (+ dy)
inline Bytes BakeCamPose(const Bytes &pose, const SSlot &slot, double dy) {
  double pos[3], w[3];
  for (int i = 0; i < 3; ++i)
    pos[i] = int16_t(U16(pose, 1 + 2 * size_t(i))) * 0.01;
  Bone rot;
  for (int i = 0; i < 3; ++i)
    rot[size_t(i)] = int16_t(U16(pose, 7 + 2 * size_t(i)));
  ToWorld(pos, slot, dy, w);
  if (slot.params[3] != 0.0)
    rot = TurnEuler(rot, slot.params[3], nullptr);
  Bytes out = {pose[0]};
  for (double v : w)
    App16(out, int(std::max(-32767.0, std::min(32767.0, std::nearbyint(v / 0.01)))));
  for (int v : rot)
    App16(out, v);
  return out;
}

// ---- takes and the plan (analyse, layout, slot_track, intro_frames, plan_of, synth)

struct Take {
  int k = 0, frames = 0;
  double first[3] = {}, last[3] = {};
  int dup = -1, role = -1;
  int stub = 0;  // 1: a one-frame stand-in, its first frame; 2: its last
};
struct Analysis {
  std::vector<int> objs;  // the kept casts (source indices), characters first; the entrant 0
  std::vector<Kind> kinds;
  std::vector<Take> takes;
  std::map<std::pair<int, int>, std::vector<Rec>> tracks;  // (kept object, take) -> HCTP-form records
  Bytes T;
  std::map<std::string, int> rep;
};

inline bool CharRoots(const std::vector<Rec> &recs, std::vector<std::array<double, 3>> &out) {
  out.clear();
  for (const auto &rc : recs) {
    Bytes ev, pose;
    old::SplitRecord(rc.r, ev, pose);
    if (pose.size() < 2)
      continue;
    std::vector<Sub> subs;
    size_t stop;
    if (!DecodeBody(pose, kHTypesWide, subs, &stop))
      return false;
    for (const auto &s : subs)
      if (s.has_root && s.op != 0x7b)
        out.push_back({s.root[0] * 0.01, s.root[1] * 0.01, s.root[2] * 0.01});
  }
  return true;
}

inline int RoleOf(const double *f) {
  if (f[2] > kRampTop)
    return 1;
  if (f[2] > kRampFoot)
    return 2;
  if (std::max(std::fabs(f[0]), std::fabs(f[2])) > kRing)
    return 3;
  return 4;
}

inline bool Analyse(const SEntrance &se, const std::map<int, int> &props, Analysis &a, std::string &why) {
  a = Analysis();
  a.T = se.T;
  std::map<std::tuple<uint32_t, int, int>, const HEntry *> tracks;
  for (const auto &e : se.ents)
    tracks[{e.id, e.x, e.y}] = &e;
  const auto &objs = se.objs;
  std::vector<Kind> kinds;
  std::vector<int> chars, cams;
  for (size_t i = 0; i < objs.size(); ++i) {
    kinds.push_back(SKind(objs[i]));
    if (kinds.back() == kChar)
      chars.push_back(int(i));
    if (kinds.back() == kCamera)
      cams.push_back(int(i));
  }
  if (chars.empty()) {
    why = "its script has no character";
    return false;
  }
  const int ent = chars[0];
  std::vector<int> keep = chars;
  if (!cams.empty())
    keep.push_back(cams[0]);  // (Shut Your Mouth's second camera is an alternate)
  for (size_t i = 0; i < objs.size(); ++i)
    if ((kinds[i] == kProp && props.count(objs[i].model)) || kinds[i] == kRope)
      keep.push_back(int(i));
  std::stable_sort(keep.begin(), keep.end(), [&](int x, int y) {
    const int kx = kinds[size_t(x)] == kChar ? 0 : 1, ky = kinds[size_t(y)] == kChar ? 0 : 1;
    return kx != ky ? kx < ky : x < y;
  });
  std::map<int, int> newi;
  for (size_t j = 0; j < keep.size(); ++j)
    newi[keep[j]] = int(j);
  auto track_of = [&](const SSlot *s) -> const HEntry * {
    if (!s || s->tx > 0xFF || s->ty > 0xFF)
      return nullptr;
    auto it = tracks.find({s->tid, int(s->tx), int(s->ty)});
    if (it == tracks.end())
      it = tracks.find({s->tid | kCamFlag, int(s->tx), int(s->ty)});
    return it != tracks.end() && !it->second->data.empty() ? it->second : nullptr;
  };
  auto slot_of = [](const SObj &o, int k) -> const SSlot * {
    for (const auto &s : o.slots)
      if (s.slot == k)
        return &s;
    return nullptr;
  };
  for (const auto &s0 : objs[size_t(ent)].slots) {
    const int k = s0.slot;
    const HEntry *e0 = track_of(&s0);
    if (!e0) {
      ++a.rep["takes the entrant has no track in (skipped)"];
      continue;
    }
    std::vector<Rec> r0;
    if (!RecordsHw(e0->data, r0)) {
      why = "a motion can't be read";
      return false;
    }
    int n = int(e0->frames);
    for (const auto &rc : r0)
      n = std::max(n, rc.f + 1);
    const double dy0 = GroundShift(&s0);
    std::map<int, std::vector<Rec>> conv;
    for (int i : keep) {
      const SSlot *s = slot_of(objs[size_t(i)], k);
      const HEntry *e = track_of(s);
      if (!e)
        continue;
      const Kind kind = kinds[size_t(i)];
      const double dy = kind == kChar ? GroundShift(s) : dy0;
      std::vector<Rec> in, recs;
      if (!RecordsHw(e->data, in)) {
        why = "a motion can't be read";
        return false;
      }
      bool have_r0 = false;
      Bone st{};
      for (const auto &rc : in) {
        if (rc.f >= n) {
          ++a.rep["records past the entrant's take dropped"];
          continue;
        }
        Bytes r, ev, pose;
        if (!StripPad(kind, rc.r, r)) {
          why = "a pose can't be read";
          return false;
        }
        old::SplitRecord(r, ev, pose);
        if (kind == kChar && pose.size() > 1) {
          Bytes p2;
          if (!BakeCharPose(pose, *s, dy, a.rep, have_r0, st, p2)) {
            why = "a character pose can't be read";
            return false;
          }
          pose.swap(p2);
        } else if (kind == kCamera && pose.size() == 13) {
          pose = BakeCamPose(pose, *s, dy);
        } else if (kind == kCamera && !pose.empty()) {
          ++a.rep["camera key of " + std::to_string(pose.size()) + " bytes kept as is"];
        }
        recs.push_back({rc.f, old::JoinRecord(ev, pose)});
      }
      conv[newi[i]] = std::move(recs);
    }
    std::vector<std::array<double, 3>> roots;
    if (!CharRoots(conv[0], roots)) {
      why = "a character pose can't be read";
      return false;
    }
    Take t;
    t.k = k;
    t.frames = n;
    if (!roots.empty()) {
      std::copy(roots.front().begin(), roots.front().end(), t.first);
      std::copy(roots.back().begin(), roots.back().end(), t.last);
    }
    auto dist = [](const double *p, const double *q) {
      return std::sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]));
    };
    for (const auto &u : a.takes)  // (an alternate take: the same entrant motion as an earlier one)
      if (u.dup < 0 && u.frames == n && dist(u.first, t.first) < 2.0 && dist(u.last, t.last) < 2.0) {
        t.dup = u.k;
        break;
      }
    a.takes.push_back(t);
    for (auto &[j, c] : conv)
      a.tracks[{j, k}] = std::move(c);
  }
  // roles: take 0 the hidden intro (+ stage); the rest by where the entrant starts, never back
  int prev = 0;
  for (size_t i = 0; i < a.takes.size(); ++i) {
    Take &t = a.takes[i];
    if (t.dup >= 0)
      continue;
    if (i > 0 && t.frames <= 1)
      continue;
    t.role = i == 0 ? 0 : std::max(prev, RoleOf(t.first));
    prev = std::max(prev, t.role);
  }
  for (int i : keep) {
    a.objs.push_back(i);
    a.kinds.push_back(kinds[size_t(i)]);
  }
  return true;
}

// slot_track: object j's records over `takes` joined
inline void SlotTrack(const Analysis &a, int j, const std::vector<Take> &takes, std::vector<Rec> &recs, int &base,
                      bool &have) {
  const Kind kind = a.kinds[size_t(j)];
  recs.clear();
  base = 0;
  have = false;
  for (const auto &t : takes) {
    const auto it = a.tracks.find({j, t.k});
    const std::vector<Rec> *c = it != a.tracks.end() ? &it->second : nullptr;
    if (c && t.stub) {  // (a one-frame stand-in: the take's first or last pose)
      std::vector<const Rec *> rs;
      for (const auto &rc : *c)
        if (PoseSize(rc.r))
          rs.push_back(&rc);
      if (!rs.empty()) {
        const int f0 = t.stub == 1 ? rs.front()->f : rs.back()->f;
        for (const Rec *rc : rs)
          if (rc->f == f0) {
            Bytes ev, p;
            old::SplitRecord(rc->r, ev, p);
            if (kind == kCamera && p.size() == 13)
              p[0] = 0;  // (a cut, no blend)
            recs.push_back({base, p});
          }
        have = true;
      }
      base += t.frames;
      continue;
    }
    if (c) {
      if (!(kind == kProp && c->size() <= 1 && have))
        for (const auto &rc : *c)
          recs.push_back({rc.f + base, rc.r});
      have = true;
    }
    base += t.frames;
  }
}

// intro_frames: HCTP's intro cut on the joined first-slot takes (0: the entrant doesn't start hidden)
inline int IntroFrames(const Analysis &a, const std::vector<Take> &takes0) {
  int cam = -1;
  for (size_t j = 0; j < a.kinds.size(); ++j)
    if (a.kinds[j] == kCamera) {
      cam = int(j);
      break;
    }
  std::vector<Rec> ch, cm, c11, m11;
  int n, n2, f1, f2;
  bool have, chave;
  SlotTrack(a, 0, takes0, ch, n, have);
  if (!have || cam < 0)
    return 0;
  SlotTrack(a, cam, takes0, cm, n2, chave);
  if (!chave)
    return 0;
  Bytes d1, d2;
  std::map<std::string, int> rep;
  if (!FrameHctp(ch, d1) || !FrameHctp(cm, d2) || !ConvertRecords(kChar, d1, a.T, false, nullptr, c11, f1, rep) ||
      !ConvertRecords(kCamera, d2, a.T, false, nullptr, m11, f2, rep) || c11.empty())
    return 0;
  return IntroEnd(c11, m11);
}

// plan_of + synth: the 5-slot HCTP-form script and bank; flat: no hidden start (2011 segment k <- slot k)
inline bool Synth(const Analysis &a, const SEntrance &se, std::vector<Obj> &objs, std::vector<HEntry> &ents,
                  bool &flat, std::vector<std::string> *notes) {
  std::map<int, std::vector<Take>> by_role;
  static const int kRoleSlot[5] = {0, 0, 1, 2, 4};
  for (const auto &t : a.takes)
    if (t.role >= 0)
      by_role[kRoleSlot[t.role]].push_back(t);
  const int intro = by_role[0].empty() ? 0 : IntroFrames(a, by_role[0]);
  std::vector<std::vector<Take>> slots;
  std::vector<std::vector<int>> segs;
  flat = !intro;
  if (intro) {
    slots = {by_role[0], by_role[1], by_role[2], {}, by_role[4]};
    segs = {{0}, {1}, {2, 3}, {4}};
  } else {
    std::vector<Take> st;
    if (!by_role[0].empty()) {
      st.push_back(by_role[0][0]);
      st[0].frames = 1, st[0].stub = 1;
    }
    slots = {st, by_role[0], by_role[1], by_role[2], by_role[4]};
    segs = {{1}, {2}, {3}, {4}};
  }
  // an empty 2011 segment gets a one-frame stand-in (the last frame before it)
  bool have_last = false;
  Take last;
  for (const auto &sls : segs) {
    bool any = false;
    for (int s : sls)
      if (!slots[size_t(s)].empty())
        any = true, last = slots[size_t(s)].back();
    if (any) {
      have_last = true;
    } else if (have_last) {
      Take t = last;
      t.frames = 1, t.stub = 2;
      slots[size_t(sls[0])] = {t};
    }
  }
  if (notes) {
    std::string s = intro ? "hidden intro cut at frame " + std::to_string(intro) : std::string("no hidden start");
    s += "; slots <- takes:";
    for (size_t sl = 0; sl < 5; ++sl) {
      s += " [";
      for (const auto &t : slots[sl])
        s += " " + std::to_string(t.k) + (t.stub ? "*" : "") + "(" + std::to_string(t.frames) + ")";
      s += " ]";
    }
    notes->push_back(s);
  }
  objs.clear();
  ents.clear();
  for (size_t j = 0; j < a.objs.size(); ++j) {
    const SObj &o = se.objs[size_t(a.objs[j])];
    const Kind kind = a.kinds[j];
    uint16_t parent = o.slots.empty() ? old::kNone16 : o.slots[0].parent;
    if (parent != old::kNone16) {
      const auto it = std::find(a.objs.begin(), a.objs.end(), int(parent));
      parent = it != a.objs.end() ? uint16_t(it - a.objs.begin()) : old::kNone16;
    }
    const uint32_t tid = 9950 | (kind == kCamera ? kCamFlag : 0);
    Obj ob;
    ob.idx = uint16_t(j);
    ob.model = o.model;
    ob.t0 = o.t0;
    ob.t1 = o.t1;
    for (int sl = 0; sl < 5; ++sl) {
      std::vector<Rec> recs;
      int base;
      bool have;
      SlotTrack(a, int(j), slots[size_t(sl)], recs, base, have);
      if (have && !recs.empty()) {
        HEntry e;
        e.id = tid;
        e.x = uint8_t(j);
        e.y = uint8_t(sl);
        e.frames = uint32_t(base);
        if (!FrameHctp(recs, e.data))
          return false;
        ents.push_back(std::move(e));
      }
      Slot s;
      s.slot = uint16_t(sl);
      s.on = 1;
      s.tid = tid;
      s.tx = uint32_t(j);
      s.ty = uint32_t(sl);
      s.parent = parent;
      ob.slots.push_back(s);
    }
    objs.push_back(std::move(ob));
  }
  return true;
}

inline bool BuildS(const SEntrance &se, int number, const std::string &name, std::map<int, HandShape> hands,
                   Bytes &evp11, Bytes &evt11, std::string *why, std::vector<std::string> *notes) {
  const std::map<int, int> props = {{172, 2014}, {69, 2049}};  // (Shut Your Mouth's title belt; Triple H's bottle)
  Analysis a;
  std::string w;
  if (!Analyse(se, props, a, w)) {
    if (why)
      *why = w;
    return false;
  }
  std::vector<Obj> objs;
  std::vector<HEntry> ents;
  bool flat = false;
  if (!Synth(a, se, objs, ents, flat, notes)) {
    if (why)
      *why = "a motion can't be re-framed";
    return false;
  }
  if (notes)
    for (const auto &[k, n] : a.rep)
      notes->push_back(k + ": " + std::to_string(n));
  Cfg cfg;
  cfg.segments = 5;
  if (flat)
    cfg.groups = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}};
  cfg.ground_fix = false;
  cfg.props = props;
  cfg.hands = std::move(hands);
  return Build(objs, se.T, ents, cfg, number, name, evp11, evt11, why, notes);
}

inline std::string Latin1(const uint8_t *p, size_t n) {
  std::string s;
  for (size_t i = 0; i < n && p[i]; ++i) {
    if (p[i] < 0x80) {
      s += char(p[i]);
    } else {
      s += char(0xC0 | p[i] >> 6);
      s += char(0x80 | (p[i] & 0x3F));
    }
  }
  return s;
}

// ---- Shut Your Mouth's disc

inline bool SymScript(const disc::GameDisc &g, std::vector<Row> &rows, std::map<int, std::vector<SObj>> &script) {
  if (!Dpac(g, "PAC/EVTENT.PAC", rows, true))
    return false;
  for (const auto &r : rows)
    if (r.group == "ENTR" && r.name == "SYDT") {
      Bytes d;
      return ReadRow(g, "PAC/EVTENT.PAC", r, d) && ParseSydt(d, script);
    }
  return false;
}
// entrance_names: MOVES.PAC MOVE/LIST, PAC sub 1: u32 count, {u32 number, u32, char name[24]}
inline std::map<int, std::string> SymNames(const disc::GameDisc &g) {
  std::map<int, std::string> out;
  std::vector<Row> rows;
  if (!Dpac(g, "PAC/MOVES.PAC", rows, true))
    return out;
  for (const auto &r : rows) {
    if (r.group != "MOVE" || r.name != "LIST")
      continue;
    Bytes b;
    if (!ReadRow(g, "PAC/MOVES.PAC", r, b))
      continue;
    const auto subs = Pac(b);
    const auto it = subs.find(1);
    if (it == subs.end())
      continue;
    const Bytes &s = it->second;
    const uint32_t cnt = U32(s, 0);
    for (uint32_t k = 0; k < cnt && 4 + 32 * size_t(k + 1) <= s.size(); ++k) {
      const size_t q = 4 + 32 * size_t(k);
      std::string nm = Latin1(&s[q + 8], 24);
      while (!nm.empty() && nm.back() == ' ')
        nm.pop_back();
      out[int(U32(s, q))] = nm;
    }
  }
  return out;
}

// ---- Just Bring It's disc

struct JbiRow {
  int num = 0;
  uint64_t off = 0;
  uint32_t size = 0;
};
inline bool En3Rows(const disc::GameDisc &g, std::vector<JbiRow> &rows) {
  rows.clear();
  Bytes h;
  const uint64_t size = g.SizeOf("EN3.PAC");
  if (size < 0x4000 || !g.ReadPart("EN3.PAC", 0, 0x4000, h) || h.size() < 0x4000 || memcmp(h.data(), "DPAC", 4) ||
      memcmp(&h[0x800], "ENMT", 4))
    return false;
  const uint32_t n = U16(h, 0x804) & 0x7FFF;
  uint64_t o = 0x4000;
  for (uint32_t i = 0; i < n && 0x808 + 4 * size_t(i + 1) <= 0x4000; ++i) {
    const uint32_t bcd = U16(h, 0x808 + 4 * size_t(i)), sz = uint32_t(U16(h, 0x80A + 4 * size_t(i))) * 0x100;
    int num = 0;
    bool ok = true;
    for (int sh = 12; sh >= 0; sh -= 4) {
      const uint32_t dg = bcd >> sh & 0xF;
      ok = ok && dg <= 9;
      num = num * 10 + int(dg);
    }
    if (ok && o < size)
      rows.push_back({num, o, uint32_t(std::min<uint64_t>(sz, size - o))});
    o += (uint64_t(sz) + 0x7FF) & ~uint64_t(0x7FF);
  }
  return !rows.empty();
}

struct JbiScript {
  int chars = 0;
  std::vector<int> models;
  std::vector<std::vector<std::array<int, 4>>> takes;
};
inline bool ParseJbiScript(const Bytes &text, JbiScript &sc) {
  std::vector<std::string> lines;
  std::string cur(text.begin(), text.end());
  for (size_t p = 0;;) {
    const size_t q = cur.find("\r\n", p);
    lines.push_back(cur.substr(p, q == std::string::npos ? std::string::npos : q - p));
    if (q == std::string::npos)
      break;
    p = q + 2;
  }
  auto num = [](const std::string &s, int &v) {
    char *e = nullptr;
    const long x = strtol(s.c_str(), &e, 10);
    while (e && (*e == ' ' || *e == '\t'))
      ++e;
    if (!e || e == s.c_str() || *e)
      return false;
    v = int(x);
    return true;
  };
  auto split = [](const std::string &s) {
    std::vector<std::string> v;
    size_t p = 0;
    for (;;) {
      const size_t q = s.find(',', p);
      v.push_back(s.substr(p, q == std::string::npos ? std::string::npos : q - p));
      if (q == std::string::npos)
        break;
      p = q + 1;
    }
    return v;
  };
  if (lines.size() < 8)
    return false;
  int nt;
  if (!num(lines[1], sc.chars) || !num(lines[7], nt) || nt < 0 || nt > 64)
    return false;
  sc.models.clear();
  for (const auto &v : split(lines[2])) {
    if (v.find_first_not_of(" \t") == std::string::npos)
      continue;
    int m;
    if (!num(v, m))
      return false;
    sc.models.push_back(m);
  }
  std::vector<std::array<int, 4>> rows;
  for (size_t i = 8; i < lines.size(); ++i) {
    const auto &l = lines[i];
    if (l.find_first_not_of(" \t") == std::string::npos || std::count(l.begin(), l.end(), ',') != 3 ||
        l.rfind("0000,", 0) == 0)
      continue;
    const auto v = split(l);
    std::array<int, 4> r;
    for (int k = 0; k < 4; ++k)
      if (!num(v[size_t(k)], r[size_t(k)]))
        return false;
    rows.push_back(r);
  }
  sc.takes.clear();
  for (int k = 0; k < nt; ++k) {
    std::vector<std::array<int, 4>> tk;
    for (size_t i = 6 * size_t(k); i < 6 * size_t(k) + 6 && i < rows.size(); ++i)
      tk.push_back(rows[i]);
    sc.takes.push_back(tk);
  }
  return true;
}

// camera_track: JBI's camera keys get an empty event block in front, spans >= 0x80 split by an interpolated key
inline bool CameraTrack(const Bytes &data, Bytes &out) {
  std::vector<Rec> recs, o;
  if (!RecordsHw(data, recs))
    return false;
  auto lerp16 = [](int a, int b, double t) {
    const int d = ((b - a + 0x8000) % 0x10000 + 0x10000) % 0x10000 - 0x8000;
    const long v = long(std::nearbyint(a + d * t));
    return int(((v + 0x8000) % 0x10000 + 0x10000) % 0x10000 - 0x8000);
  };
  for (size_t i = 0; i < recs.size(); ++i) {
    int f = recs[i].f;
    Bytes k(recs[i].r.begin(), recs[i].r.begin() + std::ptrdiff_t(std::min<size_t>(13, recs[i].r.size())));
    if (k.size() < 13)
      return false;
    while (k[0] >= 0x80 && i + 1 < recs.size()) {
      const Rec &nx = recs[i + 1];
      if (nx.r.size() < 13 || nx.f <= f)
        return false;
      const double t = 128.0 / (nx.f - f);
      int a[6], b[6], mid[6];
      for (int j = 0; j < 6; ++j)
        a[j] = int16_t(U16(k, 1 + 2 * size_t(j))), b[j] = int16_t(U16(nx.r, 1 + 2 * size_t(j)));
      for (int j = 0; j < 3; ++j) {
        mid[j] = int(std::nearbyint(a[j] + (b[j] - a[j]) * t));
        if (mid[j] < -32768 || mid[j] > 32767)
          return false;
      }
      for (int j = 3; j < 6; ++j)
        mid[j] = lerp16(a[j], b[j], t);
      Bytes r = {0x80, 0x7F};
      r.insert(r.end(), k.begin() + 1, k.end());
      o.push_back({f, r});
      f += 0x80;
      Bytes nk = {uint8_t(k[0] - 0x80)};
      for (int v : mid)
        App16(nk, v);
      k.swap(nk);
    }
    if (k[0] >= 0x80)
      k[0] = 0x7F;
    Bytes r = {0x80};
    svrfmt::App(r, k);
    o.push_back({f, r});
  }
  return FrameHw(o, out);
}

// to_sym: a JBI script + its bank -> Shut Your Mouth's form (casts with a slot per take)
inline bool JbiEntrance(const Bytes &row, SEntrance &se, JbiScript &sc) {
  const auto items = Pac(row);
  const auto b0 = items.find(0), b1 = items.find(1);
  if (b0 == items.end() || b1 == items.end() || b0->second.size() <= 0x200 || !ParseJbiScript(b1->second, sc))
    return false;
  if (!ReadHBank(b0->second, se.T, se.ents))
    return false;
  for (auto &e : se.ents)
    if (e.id >= kJbiCam && !e.data.empty()) {
      Bytes d;
      if (!CameraTrack(e.data, d))
        return false;
      e.data.swap(d);
    }
  std::map<std::tuple<uint32_t, int, int>, const HEntry *> have;
  for (const auto &e : se.ents)
    have[{e.id, e.x, e.y}] = &e;  // (last wins, as the dict)
  auto has = [&](uint32_t id, int x, int y) {
    const auto it = have.find({id, x, y});
    return it != have.end() && !it->second->data.empty() ? it->second : nullptr;
  };
  auto slot_of = [](const std::array<int, 4> &r) {
    SSlot s;
    s.params[0] = r[0] * 0.01, s.params[1] = r[1] * 0.01, s.params[2] = r[2] * 0.01;
    s.params[3] = r[3] * kPiS / 180.0;
    return s;
  };
  std::map<int, double> at_z;
  for (size_t k = 0; k < sc.takes.size(); ++k) {
    const auto it = have.find({kJbiChar + uint32_t(k), 0, 0});
    if (it == have.end() || sc.takes[k].empty())
      continue;
    std::vector<Rec> recs;
    if (!RecordsHw(it->second->data, recs))
      return false;
    bool found = false;
    for (const auto &rc : recs) {
      Bytes r, ev, pose;
      if (!StripPad(kChar, rc.r, r))
        return false;
      old::SplitRecord(r, ev, pose);
      if (pose.size() < 2)
        continue;
      std::vector<Sub> subs;
      size_t stop;
      if (!DecodeBody(pose, kHTypesWide, subs, &stop))
        return false;
      for (const auto &s : subs)
        if (s.has_root && s.op != 0x7b) {
          const double p[3] = {s.root[0] * 0.01, s.root[1] * 0.01, s.root[2] * 0.01};
          double w[3];
          ToWorld(p, slot_of(sc.takes[k][0]), 0.0, w);
          at_z[int(k)] = w[2];
          found = true;
          break;
        }
      if (found)
        break;
    }
  }
  se.objs.clear();
  for (int i = 0; i < sc.chars; ++i) {
    if (size_t(i) >= sc.models.size())
      return false;
    SObj o;
    o.idx = uint16_t(i);
    o.model = uint16_t(sc.models[size_t(i)]);
    o.t0 = 0x01000000, o.t1 = 0;
    for (size_t k = 0; k < sc.takes.size(); ++k) {
      if (!has(kJbiChar + uint32_t(k), 0, i))
        continue;
      if (size_t(i) >= sc.takes[k].size())
        return false;
      SSlot s = slot_of(sc.takes[k][size_t(i)]);
      s.slot = int(k), s.on = 1, s.tid = kJbiChar + uint32_t(k), s.tx = 0, s.ty = uint32_t(i);
      if (const auto z = at_z.find(int(k)); z != at_z.end())
        s.has_at = true, s.at_z = z->second;
      o.slots.push_back(s);
    }
    se.objs.push_back(std::move(o));
  }
  SObj cam;
  cam.idx = uint16_t(se.objs.size());
  cam.model = 0;
  cam.t0 = 0x00010000, cam.t1 = 0;
  for (size_t k = 0; k < sc.takes.size(); ++k)
    if (has(kJbiCam + uint32_t(k), 0, int(kJbiCamY))) {
      SSlot s;
      s.slot = int(k), s.on = 1, s.tid = kJbiCam + uint32_t(k), s.tx = 0, s.ty = kJbiCamY;
      cam.slots.push_back(s);
    }
  se.objs.push_back(std::move(cam));
  return true;
}

// elf_names: the roster (84-byte records from "The Rock", "Steve Austin" next) and the tag / trio entrance tables
// (36-byte {u16 number, s16 -1, char name[32]} around "Tag Original1" / "Trio Original1")
inline void JbiElfNames(const disc::GameDisc &g, std::map<int, std::string> &roster, std::map<int, std::string> &teams) {
  roster.clear();
  teams.clear();
  Bytes elf;
  for (const char *n : {"SLES_504.77", "SLUS_203.16", "SLUS_202.69", "SLUS_201.22", "SLPM_650.84"})
    if (g.SizeOf(n) && g.Read(n, elf))
      break;
  if (elf.empty())
    return;
  auto find = [&](const char *s, size_t n, size_t from) -> long {
    const auto it = std::search(elf.begin() + std::ptrdiff_t(std::min(from, elf.size())), elf.end(), s, s + n);
    return it == elf.end() ? -1 : long(it - elf.begin());
  };
  auto cstr = [&](size_t at, size_t n) {
    std::string s;
    for (size_t i = 0; i < n && at + i < elf.size() && elf[at + i]; ++i)
      s += char(elf[at + i]);
    return s;
  };
  static const char rock[] = "The Rock", austin[] = "Steve Austin";
  long p = find(rock, sizeof(rock), 0);
  while (p >= 0 && !(size_t(p) + 84 + sizeof(austin) <= elf.size() &&
                     !memcmp(&elf[size_t(p) + 84], austin, sizeof(austin))))
    p = find(rock, sizeof(rock), size_t(p) + 1);
  if (p >= 0)
    for (int i = 0; i < 64; ++i) {
      const std::string nm = cstr(size_t(p) + 84 * size_t(i), 32);
      bool ok = nm.size() >= 2;
      for (char c : nm)
        ok = ok && c >= 32 && c < 127;
      if (!ok)
        break;
      roster[i] = nm;
    }
  // (the scripts' people are the superstars' record numbers, M.PAC's CHAR "0000".., name at +0xF2: from 18 on not the
  // program's roster order - entrance 40 was called Shane McMahon's and is Trish Stratus' -, 2026-12-28)
  std::vector<Row> rows;
  if (Dpac(g, "M.PAC", rows, true))
    for (const auto &r : rows) {
      Bytes d;
      if (r.group == "CHAR" && !r.name.empty() && r.name.find_first_not_of("0123456789 ") == std::string::npos &&
          ReadRow(g, "M.PAC", r, d) && d.size() == 512) {
        std::string nm;
        for (size_t i = 0xF2; i < 0xF2 + 30 && d[i]; ++i)
          nm += char(d[i]);
        if (!nm.empty())
          roster[std::atoi(r.name.c_str())] = nm;
      }
    }
  auto alpha = [](const std::string &s) { return !s.empty() && std::isalpha(uint8_t(s[0])); };
  auto s16at = [&](long o) { return o >= 0 && size_t(o) + 4 <= elf.size() ? int16_t(U16(elf, size_t(o) + 2)) : 0; };
  static const char tag[] = "Tag Original1", trio[] = "Trio Original1";
  for (const auto &[a, n] : {std::pair<const char *, size_t>{tag, sizeof(tag)}, {trio, sizeof(trio)}}) {
    const long q = find(a, n, 0);
    if (q < 4)
      continue;
    long o = q - 4;
    while (o >= 36 && s16at(o - 36) == -1 && alpha(cstr(size_t(o) - 32, 32)))
      o -= 36;
    while (s16at(o) == -1 && alpha(cstr(size_t(o) + 4, 32))) {
      const int num = U16(elf, size_t(o));
      if (num < 1000)
        teams[num] = Latin1(&elf[size_t(o) + 4], std::min<size_t>(32, elf.size() - size_t(o) - 4));
      o += 36;
    }
  }
}
inline std::string JbiName(int num, const JbiScript &sc, const std::map<int, std::string> &roster,
                           const std::map<int, std::string> &teams) {
  std::vector<std::string> cast;
  for (int i = 0; i < sc.chars && size_t(i) < sc.models.size(); ++i)
    if (const auto it = roster.find(sc.models[size_t(i)]); it != roster.end())
      cast.push_back(it->second);
  auto join = [](const std::vector<std::string> &v, size_t n) {
    std::string s;
    for (size_t i = 0; i < v.size() && i < n; ++i)
      s += (i ? " & " : "") + v[i];
    return s;
  };
  if (const auto t = teams.find(num); t != teams.end()) {
    std::string s = t->second;
    if (!cast.empty() && (s.find("Original") != std::string::npos || s.find("Champion") != std::string::npos))
      s += ": " + join(cast, cast.size());
    return s + " (JBI " + std::to_string(num) + ")";
  }
  if (cast.empty()) {
    char b[16];
    snprintf(b, sizeof(b), "JBI %04d", num);
    return b;
  }
  std::string who = join(cast, 3);
  if (cast.size() > 3)
    who += " +" + std::to_string(cast.size() - 3);
  return who + " (JBI " + (num >= 1000 ? "scene " : "") + std::to_string(num) + ")";
}

// ---- SvR 2006 (Kaiko's svr06_entrance.py): PAC/EVT.PAC (a DPAC whose counts are twice the rows), EVNT/<n> the
// banks, EVTS/<n> the scripts: SvR 2007's script in PS2 byte order (svr_old_entrance's ParseEvpPs2), 2007's rules; the
// bank HCTP's (wide character bodies with f32 roots, 2011's 29-byte cameras already, props as HCTP's), the stage at
// floor level (no ground fix). Events whose size differs from 2011's (ops 24, 65, 185) and op-193 face events 0x30-0x3F
// on y0 dropped; the face / hand tracks (y1-3, ops 0x77-0x79) and the global effect (pyro) dropped; no intro segment
// (4007, 4037, 4040, 4101): a one-frame one from the stage segment's first pose and camera.

constexpr int kSegs06[] = {0, 5, 10, 15, 20};

inline Bytes CamPose13(const Bytes &pose) {  // conv_cam_pose (no ground change): 13 bytes -> 29
  double pos[3];
  RootS(pose, 1, pos);
  Bytes p2 = {pose[0]};
  for (double v : pos)
    AppF(p2, v);
  for (int i = 0; i < 3; ++i)
    AppF(p2, int16_t(U16(pose, 7 + 2 * size_t(i))) * e11::kAng);
  AppF(p2, kCamFov);
  return p2;
}

inline bool Svr06Rows(const disc::GameDisc &g, std::map<int, Row> &banks, std::map<int, Row> &scripts) {
  std::vector<Row> rows;
  if (!Dpac(g, "PAC/EVT.PAC", rows, true))
    return false;
  for (const auto &r : rows) {
    const int n = Digits(r.name);
    if (n < 0 || n == 4500 || n == 9999)  // (4500 "test_belt", 9999 not an entrance)
      continue;
    if (r.group == "EVNT")
      banks[n] = r;
    else if (r.group == "EVTS")
      scripts[n] = r;
  }
  return true;
}

inline std::string Svr06Name(const old::Evp &e) {
  std::string s;
  for (size_t i = 0; i < 30 && e.name[i]; ++i)
    s += char(e.name[i]);
  while (!s.empty() && s.back() == ' ')
    s.pop_back();
  return s;
}

inline bool BuildSvr06(const Bytes &script, const Bytes &raw, int number, const std::string &name0, Bytes &evp11,
                       Bytes &evt11, std::string *why, std::vector<std::string> *notes) {
  auto fail = [why](const char *w) {
    if (why)
      *why = w;
    return false;
  };
  old::Evp e;
  if (!old::ParseEvpPs2(script, e) || e.objs.empty())
    return fail("its script can't be read");
  std::string name = name0;
  if (name.empty()) {  // (default_name: the script's, '_' as spaces, "TAG " off)
    name = Svr06Name(e);
    std::replace(name.begin(), name.end(), '_', ' ');
    while (!name.empty() && name.back() == ' ')
      name.pop_back();
    while (!name.empty() && name.front() == ' ')
      name.erase(name.begin());
    if (name.rfind("TAG ", 0) == 0)
      name.erase(0, 4);
    if (name.empty())
      name = "SvR06 " + std::to_string(e.num);
  }
  std::vector<Kind> kinds;
  for (const auto &o : e.objs) {
    Obj t;
    t.t0 = o.t0;
    t.t1 = o.t1;
    kinds.push_back(KindOf(t));
  }
  // the script: SvR 2007's rules (extras generic, belt 2021 / 2029 -> 5009, the type-9 tail record dropped)
  for (size_t i = 1; i < e.objs.size(); ++i)
    if (kinds[i] == kChar && e.objs[i].model != old::kGeneric08)
      e.objs[i].model = old::kGeneric08;
  if (!old::ConvertEvp08(e, number, notes))
    return fail("its script can't be converted");
  for (auto &o : e.objs)
    if (o.Prop() && o.model == 2021)
      o.model = 5009;
  // (ours, as svr_old_entrance's SvR 2007: 2006's heights are from the mat too - the same entrances' slots read the same
  // on both PS2 discs, floor 12, object 6 50: every used character position 12 down)
  for (auto &o : e.objs) {
    if (!o.Char())
      continue;
    for (auto &s : o.slots)
      for (int j = 0; j < 8; ++j) {
        const size_t at = 4 * size_t(4 + j * 6);
        if (at + 12 > s.size())
          break;
        const float x = svrfmt::BeF(&s[at]), y = svrfmt::BeF(&s[at + 4]), z = svrfmt::BeF(&s[at + 8]);
        if (x != 0.0f || y != 0.0f || z != 0.0f)
          svrfmt::PutBeF(&s[at + 4], y - 12.0f);
      }
  }
  {
    std::vector<old::Rec> keep;
    for (auto &r : e.recs)
      if (r.type != 9)
        keep.push_back(std::move(r));
    e.recs.swap(keep);
  }
  if (!e.tail) {
    e.tail = true;
    e.tail_num = uint16_t(number);
    old::Rec r1;
    r1.type = 1, r1.z = 0, r1.v = 100;
    r1.items = {{2, 0, 999}, {1, 0, 0}, {1, 0, 0}};
    old::Rec r8;
    r8.type = 8, r8.z = 0, r8.v = 100;
    r8.items = {{3, 0, 999}, {3, 0, 0}, {3, 0, 0}};
    e.recs = {r1, r8};
    e.f18 = 0x10000;
  }
  for (size_t i = 0; i < e.objs.size(); ++i) {  // (exactly 21 slots: 4077 has 23)
    auto &sl = e.objs[i].slots;
    if (sl.size() > size_t(kSlots11))
      sl.resize(size_t(kSlots11));
    while (sl.size() < size_t(kSlots11))
      sl.push_back(Slot11(int(sl.size()), 0, old::kIdShift + uint32_t(i), {}, old::kNone16));
  }
  auto on = [&](size_t i, int x) { return e.objs[i].slots[size_t(x)].size() > 2 && e.objs[i].slots[size_t(x)][2]; };
  bool fill0 = false;
  if (kinds[0] == kChar && !on(0, 0) && on(0, 5)) {
    fill0 = true;  // (no intro: a one-frame one, the stage segment's first pose and camera)
    for (size_t i = 0; i < e.objs.size(); ++i)
      if (i == 0 || kinds[i] == kCamera) {
        Bytes s = e.objs[i].slots[5];
        svrfmt::PutBe16(&s[0], 0);
        svrfmt::PutBe32(&s[8], 0);
        e.objs[i].slots[0] = s;
      }
    if (notes)
      notes->push_back("no intro segment: a one-frame one from the stage segment");
  }
  for (size_t i = 0; i < 29; ++i)
    e.name[i] = i < name.size() ? uint8_t(name[i]) : 0;
  e.name[29] = 0;
  std::vector<int> entrant_on;
  if (kinds[0] == kChar)
    for (int x : kSegs06)
      if (on(0, x))
        entrant_on.push_back(x);
  // the bank
  Bytes T6;
  std::vector<HEntry> ents;
  if (!ReadHBank(raw, T6, ents))
    return fail("its motion bank can't be read");
  const uint8_t *t11 = old::T11();
  std::set<int> bad;
  for (int op = 0; op < 256; ++op)
    if (T6[size_t(op)] && T6[size_t(op)] != t11[op])
      bad.insert(op);
  old::Bank bank;
  bank.head = {'Y', 'M', 'K', 's', 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  svrfmt::App(bank.head, T11Bytes());
  std::map<std::string, int> rep;
  std::set<std::tuple<int, int, int>> seen;
  std::map<int, int> seg_len;
  for (const auto &en : ents) {
    if (!en.frames || en.data.empty())
      continue;
    const int oi = int(en.id & 0x3FFF), x = en.x, y = en.y;
    if (oi >= int(kinds.size())) {
      ++rep["tracks of no object dropped"];
      continue;
    }
    const Kind kind = kinds[size_t(oi)];
    if (kind == kChar && (y == 2 || y == 3) && x < kSlots11 && !(en.id & 0x4000) && !seen.count({oi, x, y})) {
      // the hands (svr06_hands.py): 2011's own finger values, by groups of joints
      std::vector<Rec> in, recs;
      std::map<int, HandSub> first;
      bool ok = HRecords(en.data, in);
      for (const auto &rc : in) {
        Bytes ev, pose, p2;
        old::SplitRecord(rc.r, ev, pose);
        std::vector<HandSub> subs;
        if (pose.empty())
          continue;
        ok = ok && HandPose(pose, subs);
        for (const auto &sb : subs)
          if ((sb.k >= 15) == (y == 2)) {
            first.emplace(sb.k, sb);
            p2.insert(p2.end(), {uint8_t(sb.k), uint8_t(sb.count), uint8_t(sb.v[0]), uint8_t(sb.v[1]), uint8_t(sb.v[2])});
          }
        if (!p2.empty())
          recs.push_back({rc.f, p2});
      }
      if (!ok || recs.empty()) {
        ++rep["hand tracks not read"];
        continue;
      }
      // (frame 0: the events every such track starts with, and every joint)
      const Bytes at0 = recs[0].f == 0 ? recs[0].r : Bytes();
      if (recs[0].f == 0)
        recs.erase(recs.begin());
      Bytes p0;
      for (const auto &[k, sb] : first) {
        size_t q = 0;
        while (q < at0.size() && at0[q] != k)
          q += 5;
        const uint8_t count = q < at0.size() ? at0[q + 1] : 0;
        p0.insert(p0.end(), {uint8_t(k), count, uint8_t(sb.v[0]), uint8_t(sb.v[1]), uint8_t(sb.v[2])});
      }
      recs.insert(recs.begin(),
                  {0, old::JoinRecord(Bytes(std::begin(kHandEvents), std::end(kHandEvents)), p0)});
      const int n = std::max(FramesOf(en.data), int(en.frames));
      Bytes data;
      if (!MakeStream(recs, n, data)) {
        ++rep["hand tracks not read"];
        continue;
      }
      seen.insert({oi, x, y});
      old::InsertMotion(bank, old::kIdShift + uint32_t(oi), uint8_t(x), uint8_t(y), data, uint32_t(n), old::kRt2011);
      ++rep["hand tracks"];
      continue;
    }
    if (x >= kSlots11 || kind == kGlobal || (kind == kChar && y != 0) || seen.count({oi, x, y})) {
      ++rep[kind == kGlobal ? "global effect (pyro) tracks dropped"
            : kind == kChar && y != 0 ? "face / hand tracks dropped"
                                      : "tracks dropped"];
      continue;
    }
    seen.insert({oi, x, y});
    const Kind tk = kind == kChar || kind == kCamera || kind == kProp ? kind : kRope;
    std::vector<Rec> in, recs;
    if (!HRecords(en.data, in))
      return fail("a motion can't be read");
    int nf = 0;
    for (const auto &rc : in) {
      nf = rc.f + 1;
      Bytes ev, pose, ev2, p2;
      old::SplitRecord(rc.r, ev, pose);
      if (!ev.empty()) {
        std::vector<old::Event> lst;
        old::ParseEvents(ev, T6.data(), lst);
        for (const auto &x2 : lst) {
          if (x2.op < 0 || bad.count(x2.op)) {
            ++rep["events dropped (2011 sizes them otherwise)"];
          } else if (tk == kChar && y == 0 && x2.op == 193 && x2.b.size() > 1 && x2.b[1] >= 0x30 && x2.b[1] <= 0x3F) {
            ++rep["op-193 face events dropped from y0"];
          } else {
            svrfmt::App(ev2, x2.b);
          }
        }
      }
      p2 = pose;
      if (pose.size() > 1) {
        bool ok = true;
        if (tk == kChar)
          ok = ConvCharPose(pose, false, p2);
        else if (tk == kProp)
          ok = ConvObjPose(pose, p2);
        else if (tk == kCamera && pose.size() == 13)
          p2 = CamPose13(pose);
        if (!ok) {
          ++rep["undecodable poses dropped"];
          p2.clear();
        }
      }
      // (ours: a camera's first key at frame 0 blending into the next - 4023's segment 4, c 1 - reaches its value at
      // frame 0, as every other one: WWE '12's camera block wants a key there)
      if (tk == kCamera && rc.f == 0 && p2.size() == 29 && p2[0]) {
        p2[0] = 0;
        ++rep["first camera keys made cuts"];
      }
      if (ev2.empty() && p2.empty() && (!ev.empty() || !pose.empty()))
        continue;
      recs.push_back({rc.f, old::JoinRecord(ev2, p2)});
    }
    const int n = std::max({nf, FramesOf(en.data), int(en.frames)});
    Bytes data;
    if (!MakeStream(recs, n, data))
      return fail("a track's frames run backward");
    if (data.empty())
      data.push_back(0);
    old::InsertMotion(bank, old::kIdShift + uint32_t(oi), uint8_t(x), uint8_t(y), data, uint32_t(n), old::kRt2011);
    ++rep["tracks"];
    seg_len[x] = std::max(seg_len[x], n);
  }
  auto find = [&](uint32_t id, int x, int y) -> const old::Entry * {
    for (const auto &en : bank.entries)
      if (en.id == id && en.x == x && en.y == y && !en.data.empty())
        return &en;
    return nullptr;
  };
  if (fill0) {  // (_intro_from_stage)
    if (const old::Entry *st = find(old::kIdShift, 5, 0)) {
      std::vector<e11::BodyKey> ks;
      if (PosedKeys(st->data, ks) && !ks.empty()) {
        Bytes d;
        if (MakeStream({{0, FullPose(ks[0].root, ks[0].bones)}}, 1, d))
          old::InsertMotion(bank, old::kIdShift, 0, 0, d, 1, old::kRt2011);
      }
    }
    for (size_t i = 0; i < kinds.size(); ++i)
      if (kinds[i] == kCamera)
        for (int y = 0; y < 2; ++y)
          if (const old::Entry *c = find(old::kIdShift + uint32_t(i), 5, y)) {
            std::vector<old::Item2> items;
            if (!old::ParseStream(c->data, items))
              continue;
            for (const auto &it : items) {
              if (!it.rec)
                continue;
              Bytes ev, pose;
              old::SplitRecord(it.data, ev, pose);
              if (pose.size() != 29)
                continue;
              pose[0] = 0;
              Bytes d;
              if (MakeStream({{0, pose}}, 1, d))
                old::InsertMotion(bank, old::kIdShift + uint32_t(i), 0, uint8_t(y), d, 1, old::kRt2011);
              break;
            }
          }
    seen.insert({0, 0, 0});
  }
  for (int x : entrant_on)
    if (!seen.count({0, x, 0})) {
      const int n = seg_len.count(x) && seg_len[x] ? seg_len[x] : 1;
      Bytes d;
      MakeStream({}, n, d);
      old::InsertMotion(bank, old::kIdShift, uint8_t(x), 0, d, uint32_t(n), old::kRt2011);
      ++rep["segments with no entrant track: a pose-less one added"];
    }
  if (notes)
    for (const auto &[k, n] : rep)
      notes->push_back(k + ": " + std::to_string(n));
  evp11 = old::BuildEvp(e);
  if (!old::WriteBank(bank, evt11))
    return fail("its tracks can't be written");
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
  if (title == kSym) {
    std::vector<Row> rows;
    std::map<int, std::vector<SObj>> script;
    if (!SymScript(g, rows, script))
      return out;
    std::map<int, uint32_t> banks;
    for (const auto &r : rows)
      if (r.group == "EVET")
        if (const int n = Digits(r.name); n >= 0)
          banks[n] = r.size;
    const auto names = SymNames(g);
    for (const auto &[n, objs] : script) {
      const auto b = banks.find(n);
      if (b == banks.end() || b->second <= 0x200 || objs.empty())
        continue;
      const auto nm = names.find(n);
      out[n] = nm != names.end() ? nm->second : std::string();
    }
    return out;
  }
  if (title == kSvr06) {
    std::map<int, Row> banks, scripts;
    if (!Svr06Rows(g, banks, scripts))
      return out;
    for (const auto &[n, r] : scripts) {
      Bytes d;
      old::Evp e;
      if (banks.count(n) && ReadRow(g, "PAC/EVT.PAC", r, d) && old::ParseEvpPs2(d, e))
        out[n] = Svr06Name(e);
    }
    return out;
  }
  if (title == kJbi) {
    std::vector<JbiRow> rows;
    if (!En3Rows(g, rows))
      return out;
    std::map<int, std::string> roster, teams;
    JbiElfNames(g, roster, teams);
    for (const auto &r : rows) {
      Bytes d;
      JbiScript sc;
      if (!g.ReadPart("EN3.PAC", r.off, r.size, d))
        continue;
      const auto items = Pac(d);
      const auto b0 = items.find(0), b1 = items.find(1);
      if (b0 == items.end() || b1 == items.end() || b0->second.size() <= 0x200 || !ParseJbiScript(b1->second, sc))
        continue;
      out[r.num] = JbiName(r.num, sc, roster, teams);
    }
    return out;
  }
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

// Entrance `scene` of the game `title` (Just Bring It, Shut Your Mouth, Here Comes the Pain, SvR 2004, 2006) as SvR 2011's,
// numbered `number`: its script (evp11) and track bank (evt11). False (and why) when the game hasn't it or it isn't ported.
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
  if (title == kSvr06) {
    std::map<int, Row> banks, scripts;
    if (!Svr06Rows(g, banks, scripts))
      return fail("PAC/EVT.PAC can't be read");
    Bytes sd, bd;
    if (!banks.count(scene) || !scripts.count(scene) || !ReadRow(g, "PAC/EVT.PAC", scripts[scene], sd) ||
        !ReadRow(g, "PAC/EVT.PAC", banks[scene], bd))
      return fail("no such entrance in its game");
    return BuildSvr06(sd, bd, number, "", evp11, evt11, why, notes);
  }
  if (title == kSym || title == kJbi) {
    SEntrance se;
    std::string name;
    if (title == kSym) {
      std::vector<Row> rows;
      std::map<int, std::vector<SObj>> script;
      if (!SymScript(g, rows, script))
        return fail("its entrance scripts can't be read");
      const auto it = script.find(scene);
      const Row *bank = nullptr;
      for (const auto &r : rows)
        if (r.group == "EVET" && Digits(r.name) == scene)
          bank = &r;
      Bytes bd;
      if (it == script.end() || !bank || bank->size <= 0x200 || !ReadRow(g, "PAC/EVTENT.PAC", *bank, bd))
        return fail("no such entrance in its game");
      if (!ReadHBank(bd, se.T, se.ents))
        return fail("its motion bank can't be read");
      se.objs = it->second;
      name = SymNames(g)[scene];
      if (name.empty())
        name = "SYM " + std::to_string(scene);
    } else {
      std::vector<JbiRow> rows;
      if (!En3Rows(g, rows))
        return fail("EN3.PAC can't be read");
      const JbiRow *row = nullptr;
      for (const auto &r : rows)
        if (r.num == scene)
          row = &r;
      Bytes d;
      JbiScript sc;
      if (!row || !g.ReadPart("EN3.PAC", row->off, row->size, d))
        return fail("no such entrance in its game");
      if (!JbiEntrance(d, se, sc))
        return fail("its script or motion bank can't be read");
      std::map<int, std::string> roster, teams;
      JbiElfNames(g, roster, teams);
      name = JbiName(scene, sc, roster, teams);
    }
    return BuildS(se, number, name, HandLibrary(g, title), evp11, evt11, why, notes);
  }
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
  Bytes T;
  std::vector<HEntry> ents;
  if (!ReadHBank(bd, T, ents))
    return fail("its motion bank can't be read");
  Cfg cfg = title == kSvr04 ? CfgSvr04() : CfgHctp();
  cfg.hands = HandLibrary(g, title);
  return Build(it->second, T, ents, cfg, number, name, evp11, evt11, why, notes);
}

}  // namespace ps2_old_entrance
