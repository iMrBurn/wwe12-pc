// The Elimination Chamber's entrance through the cage's door (the user's wish, 2026-12-29;
// docs/etude_scene_entree_chamber.md). Made in memory at startup from the player's own files; nothing of the game here.
//
// An entrance is separate segments (EVP script slots and EVZ blocks "SSSS000V"). Segment 15 (the way to the ring and
// through the ropes) goes round the ring as if there were no cage. Its frames before kRopes are replaced, the rest (the
// apron, the ropes, their sounds) kept at the same frame numbers, so the ropes' own tracks stay right:
//   0-270    a wide shot of the cage, him at the end of the ramp;
//   270-440  close, his face, in front of the door;
//   440-733  the door opens and he goes through it, seen from behind, from the waist up (there are no steps to the cage's
//            floor: his feet are never in the picture there).
// His walk is his own, segment 10's. The cage is the scenes' (object 2555, the match's has no door): added as an object of
// the script in the five segments; its part "bone01" is the door, on its hinge, turned here.
//
// Heights, as the entrances' files count them: y down, 0 = the ring's mat (and the cage's floor), 120 = the ground. In an
// arena with a raised ramp the game adds Ramp(z) to people and to the camera, each by its own z (sub_828D8EB8,
// sub_828D9BA0).
#pragma once
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "../modmaker/svr11_entrance.h"
#include "../modmaker/svrfmt/pac.h"

namespace chamber_door {
namespace d = svr11_entrance::detail;
using svrfmt::Bytes;

constexpr int kNumber = 279;  // the first try: Sheamus (Nyujyo3.pac, /EVP4 and /EVZ4)
constexpr int kClose = 270, kDoor = 440, kRopes = 733;
constexpr uint32_t kCage = 2555;
constexpr int kSegments[] = {0, 5, 10, 15, 20};

inline double Ramp(double z) { return z <= 900 ? 0.0 : z >= 2380 ? -180.0 : (z - 900) * (-180.0 / 1480.0); }

struct Clip {
  int at, from;   // the new frame it starts at, segment 10's frame there
  double z, y;    // where he is then; how much higher than segment 10's ground
};
// (y: 119.5 up = from the ground to the cage's floor)
constexpr Clip kClips[] = {{0, 100, 1430, 0}, {kClose, 400, 1225, 0}, {kDoor, 300, 930, -119.5}};

// A component's keys with their frames; positions as whole values in cm.
struct At {
  int t;
  d::V3 v;
};
inline std::vector<At> Absolute(int kind, const d::Comp &c) {
  std::vector<At> out;
  int t = 0;
  d::V3 sum{0, 0, 0};
  for (const auto &k : c.keys) {
    t += k.dt;
    d::V3 v;
    for (size_t a = 0; a < 3; ++a) {
      sum[a] += k.v[a];
      v[a] = d::IsPos(kind) ? sum[a] * c.scale + c.bias[a] : double(k.v[a]);
    }
    out.push_back({t, v});
  }
  return out;
}
inline d::V3 Value(int kind, const std::vector<At> &k, int t) {
  size_t i = 0;
  while (i + 1 < k.size() && k[i + 1].t <= t)
    ++i;
  if (i + 1 >= k.size() || t <= k[i].t)
    return k[i].v;
  const double a = double(t - k[i].t) / (k[i + 1].t - k[i].t);
  if (!d::IsPos(kind) && a < 0.5)  // (angles: the nearest key, they may go the short way round)
    return k[i].v;
  if (!d::IsPos(kind))
    return k[i + 1].v;
  d::V3 v;
  for (size_t c = 0; c < 3; ++c)
    v[c] = k[i].v[c] + (k[i + 1].v[c] - k[i].v[c]) * a;
  return v;
}

// Whole values -> a component of that kind; false when it can't be written.
inline bool Relative(int kind, const std::vector<At> &in, const d::Comp &like, d::Comp &out) {
  out = like;
  out.keys.clear();
  const int maxdt = d::Is8(kind) ? 255 : 65535;
  if (d::IsPos(kind)) {
    double most = 1e-6;
    for (size_t i = 1; i < in.size(); ++i)
      for (size_t a = 0; a < 3; ++a)
        most = std::max(most, std::fabs(in[i].v[a] - in[i - 1].v[a]));
    out.bias = in[0].v;
    out.scale = most / (kind == d::kPos8 ? 120.0 : 32000.0);
  }
  d::V3 done = out.bias;
  int t = 0;
  for (size_t i = 0; i < in.size(); ++i) {
    d::Key k;
    for (size_t a = 0; a < 3; ++a) {
      if (d::IsPos(kind)) {
        k.v[a] = i ? int(d::Round((in[i].v[a] - done[a]) / out.scale)) : 0;
        done[a] += k.v[a] * out.scale;  // (what the game will have: the rounding doesn't add up)
      } else {
        k.v[a] = int(in[i].v[a]);
      }
    }
    int dt = in[i].t - t;
    t = in[i].t;
    if (i && dt > maxdt) {  // (steps longer than the field: the value before, held)
      if (d::IsPos(kind))
        return false;
      d::Key hold = out.keys.back();
      for (; dt > maxdt; dt -= maxdt)
        hold.dt = maxdt, out.keys.push_back(hold);
    }
    k.dt = dt;
    out.keys.push_back(k);
  }
  return true;
}

// Segment 10's clips, then segment 15's own frames from kRopes on.
inline bool Body(const d::Raw &walk, const d::Raw &own, d::Raw &out, std::vector<At> &root, std::string &why) {
  const uint32_t bip = yanm::NameHash("Bip");
  if (walk.tracks.size() != own.tracks.size())
    return why = "the walk's tracks aren't the segment's", false;
  double z0[3] = {};
  for (const auto &t : walk.tracks)
    if (t.hash == bip)
      for (size_t c = 0; c < 3; ++c)
        z0[c] = Value(d::kPos16, Absolute(d::kPos16, t.c[d::kPos16]), kClips[c].from)[2];
  out = own;
  for (size_t i = 0; i < own.tracks.size(); ++i) {
    const auto &w = walk.tracks[i], &o = own.tracks[i];
    if (w.hash != o.hash || w.flags != o.flags)
      return why = "the walk's tracks aren't the segment's", false;
    for (int k = 0; k < d::kKinds; ++k) {
      if (!o.c[size_t(k)].on || k == d::kScale)  // (the scales: 1 all along)
        continue;
      if (d::IsHinge(k))
        return why = "a hinge track", false;
      const auto a = Absolute(k, w.c[size_t(k)]), b = Absolute(k, o.c[size_t(k)]);
      if (a.empty() || b.empty())
        return why = "an empty track", false;
      std::vector<At> keys;
      for (size_t c = 0; c < 3; ++c) {
        const auto &clip = kClips[c];
        const int end = c + 1 < 3 ? kClips[c + 1].at : kRopes, len = end - clip.at;
        const auto put = [&](int t, d::V3 v) {
          if (o.hash == bip && d::IsPos(k))
            v[1] += clip.y, v[2] += clip.z - z0[c];
          keys.push_back({clip.at + t, v});
        };
        put(0, Value(k, a, clip.from));
        for (const auto &x : a)
          if (x.t > clip.from && x.t < clip.from + len - 1)
            put(x.t - clip.from, x.v);
        put(len - 1, Value(k, a, clip.from + len - 1));
      }
      keys.push_back({kRopes, Value(k, b, kRopes)});
      for (const auto &x : b)
        if (x.t > kRopes)
          keys.push_back(x);
      if (o.hash == bip && d::IsPos(k))
        root = keys;
      if (!Relative(k, keys, o.c[size_t(k)], out.tracks[i].c[size_t(k)]))
        return why = "a track's step too long", false;
    }
  }
  return true;
}

// A camera: eye, target and vertical field (radians), one key every kStep frames; cuts one frame apart.
struct Shot {
  int f;
  d::V3 eye, target;
  double fov;
};
inline std::vector<Shot> Shots(const std::vector<At> &root) {
  std::vector<Shot> out;
  // his place, smoothed over a stride so that the camera doesn't follow each step
  const auto man = [&](int f, int from, int to) {
    d::V3 s{0, 0, 0};
    int n = 0;
    for (int g = std::max(from, f - 30); g <= std::min(to - 1, f + 30); g += 3, ++n) {
      const auto v = Value(d::kPos16, root, g);
      s[0] += v[0], s[1] += v[1], s[2] += v[2] - 2.02 * (f - g);  // (his speed: the window is shorter at both ends)
    }
    return d::V3{s[0] / n, s[1] / n, s[2] / n};
  };
  const double deg = d::kPi / 180;
  const auto soft = [](double x) { return x * x * (3 - 2 * x); };
  const int bounds[] = {0, kClose, kDoor, kRopes};
  for (int i = 0; i < 3; ++i)
    for (int f = bounds[i];; f = std::min(f + 6, bounds[i + 1] - 1)) {
      if (i == 0) {  // the crane, down towards the cage
        const double a = soft(f / double(kClose - 1));
        out.push_back({f, {1150 - 300 * a, -620 + 260 * a, 1760 - 160 * a}, {0, -130 + 30 * a, 860 - 180 * a}, 52 * deg});
      } else if (i == 1) {  // from beside the door, his face
        const auto m = man(f, kClose, kDoor);
        out.push_back({f, {75, -45, 745}, {m[0], m[1] - 168 + Ramp(m[2]), m[2]}, (26 + 12 * (f - kClose) / 170.0) * deg});
      } else {  // behind him, through the door
        const auto m = man(f, kDoor, kRopes);
        const double z = m[2] + 200;
        out.push_back({f, {m[0] + 34, m[1] - 192 - Ramp(z), z}, {m[0] - 4, m[1] - 140 - Ramp(z), m[2]}, 40 * deg});
      }
      if (f == bounds[i + 1] - 1)
        break;
    }
  return out;
}

inline d::V3 Sub(const d::V3 &a, const d::V3 &b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline d::V3 Unit(d::V3 v) {
  const double n = d::Norm3(v);
  return {v[0] / n, v[1] / n, v[2] / n};
}
inline d::V3 Cross(const d::V3 &a, const d::V3 &b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// Its three tracks: our shots, then the segment's own camera from kRopes on. The eye's rotation: column 1 = where it
// looks, column 2 = up, column 0 = their product (read in the game's own blocks).
inline bool Camera(const std::vector<Shot> &shots, const d::Raw &own, d::Raw &out, std::string &why) {
  out = own;
  int found = 0;
  for (size_t i = 0; i < own.tracks.size(); ++i) {
    const uint32_t h = own.tracks[i].hash;
    const int which = h == 0x5edfdf5f ? 0 : h == 0x70d146a5 ? 1 : h == 0x70d304a4 ? 2 : -1;
    if (which < 0 || own.tracks[i].flags != (which == 2 ? 0x0100 : 0x2300))
      return why = "a camera track not known", false;
    ++found;
    for (int k : {int(d::kRot16), int(d::kPos16)}) {
      if (k == d::kRot16 && which != 0)
        continue;
      std::vector<At> keys;
      for (const auto &s : shots) {
        if (k == d::kRot16) {
          const d::V3 look = Unit(Sub(s.target, s.eye)), side = Unit(Cross(look, {0, -1, 0})), up = Cross(side, look);
          const auto e = d::Eul16({side[0], look[0], up[0], side[1], look[1], up[1], side[2], look[2], up[2]});
          keys.push_back({s.f, {double(e[0]), double(e[1]), double(e[2])}});
        } else if (which == 2) {
          const double t = std::tan(s.fov / 2);
          keys.push_back({s.f, {s.fov, 2 * std::atan(t * 4 / 3), 2 * std::atan(t * 0.8)}});
        } else {
          keys.push_back({s.f, which ? s.target : s.eye});
        }
      }
      const auto b = Absolute(k, own.tracks[i].c[size_t(k)]);
      if (b.empty())
        return why = "an empty camera track", false;
      keys.push_back({kRopes, Value(k, b, kRopes)});
      for (const auto &x : b)
        if (x.t > kRopes)
          keys.push_back(x);
      if (!Relative(k, keys, own.tracks[i].c[size_t(k)], out.tracks[i].c[size_t(k)]))
        return why = "a camera track's step too long", false;
    }
  }
  return found == 3 ? true : (why = "a camera track missing", false);
}

// The cage over a segment of `last` frames; the door opens inwards in segment 15 and is closed in the others before it.
inline d::Raw Cage(int segment, int last) {
  d::Raw raw;
  for (const char *name : {"base", "bone01"}) {
    const bool door = name[1] == 'o';
    d::RawTrack t;
    t.hash = yanm::NameHash(name), t.flags = 0x2300;
    auto &rot = t.c[d::kRot16], &size = t.c[d::kScale], &pos = t.c[d::kPos16];
    rot.on = size.on = pos.on = true;
    const auto key = [](int x, int y, int z, int dt) {
      d::Key k;
      k.v[0] = x, k.v[1] = y, k.v[2] = z, k.dt = dt;
      return k;
    };
    const int open = int(100.0 / 180 * 32768);
    if (door && segment == 15) {
      const int from = kDoor + 10, len = 72;
      rot.keys = {key(0, 0, 0, 0), key(0, 0, 0, from)};
      for (int i = 1; i <= 12; ++i) {
        const double a = i / 12.0;
        rot.keys.push_back(key(0, int(open * a * a * (3 - 2 * a)), 0, len / 12));
      }
      rot.keys.push_back(key(0, open, 0, last - from - len));
    } else {
      const int y = door && segment > 15 ? open : 0;
      rot.keys = {key(0, y, 0, 0), key(0, y, 0, last)};
    }
    size.keys = {key(256, 256, 256, 0), key(256, 256, 256, last)};
    pos.scale = 0, pos.bias = {0, door ? 0.0 : 120.0, 0};
    pos.keys = {key(0, 0, 0, 0), key(0, 0, 0, last)};
    raw.tracks.push_back(t);
  }
  return raw;
}

// ---- the files: a record's blocks kept as they are, but for those changed
struct Block {
  Bytes entry, data;  // (its 0x28 bytes of the table; YANM, POF0, YAT2, POF0)
  std::string Name() const { return std::string(reinterpret_cast<const char *>(&entry[4]), 8); }
};
inline bool Open(const Bytes &r, Bytes &head, std::vector<Block> &blocks) {
  if (r.size() < 0x70)
    return false;
  const size_t first = svrfmt::Be32(&r[0x0c]), n = svrfmt::Be32(&r[0x48]);
  if (0x70 + 0x28 * n > r.size())
    return false;
  head.assign(r.begin(), r.begin() + 0x70);
  blocks.clear();
  for (size_t i = 0; i < n; ++i) {
    Block b;
    b.entry.assign(r.begin() + long(0x70 + 0x28 * i), r.begin() + long(0x98 + 0x28 * i));
    const size_t at = first + svrfmt::Be32(&b.entry[0x24]), size = size_t(svrfmt::Be16(&b.entry[2])) * 32;
    if (at + size > r.size())
      return false;
    b.data.assign(r.begin() + long(at), r.begin() + long(at + size));
    blocks.push_back(std::move(b));
  }
  return true;
}
inline Bytes Close(Bytes head, std::vector<Block> &blocks) {
  const size_t n = blocks.size(), first = (0x70 + 0x28 * n + 0x1f) & ~size_t(0x1f);
  Bytes table, body;
  for (auto &b : blocks) {
    svrfmt::PutBe16(&b.entry[2], uint16_t(b.data.size() / 32));
    svrfmt::PutBe32(&b.entry[0x24], uint32_t(body.size()));
    svrfmt::App(table, b.entry), svrfmt::App(body, b.data);
  }
  svrfmt::PutBe32(&head[0], uint32_t(0x50 + 0x28 * n));
  svrfmt::PutBe32(&head[4], uint32_t(body.size()));
  svrfmt::PutBe32(&head[0x0c], uint32_t(first));
  svrfmt::PutBe32(&head[0x48], uint32_t(n));
  svrfmt::App(head, table);
  head.resize(first, 0);
  svrfmt::App(head, body);
  return head;
}
inline std::vector<d::Ev> Events(const Bytes &b) {
  std::vector<d::Ev> out;
  size_t q = 0;
  while (q + 8 <= b.size() && std::memcmp(&b[q], "YAT2", 4) != 0) {
    q += 8 + size_t(svrfmt::Be32(&b[q + 4]));
    if (q + 8 <= b.size() && !b[q])
      return out;
  }
  if (q + 20 > b.size())
    return out;
  q += 8;
  const size_t n = svrfmt::Be16(&b[q + 2]), e = q + svrfmt::Be32(&b[q + 4]), p = q + svrfmt::Be32(&b[q + 8]);
  for (size_t i = 0; i < n && e + 8 * (i + 1) <= b.size(); ++i) {
    d::Ev ev{svrfmt::Be16(&b[e + 8 * i]), {}};
    size_t o = p + svrfmt::Be16(&b[e + 8 * i + 2]);
    for (int c = svrfmt::Be16(&b[e + 8 * i + 4]); c > 0 && o + 4 <= b.size() && b[o + 2] >= 4 && o + b[o + 2] <= b.size(); --c) {
      ev.cmds.push_back({svrfmt::Be16(&b[o]), b[o + 3], Bytes(b.begin() + long(o + 4), b.begin() + long(o + b[o + 2]))});
      o += b[o + 2];
    }
    out.push_back(std::move(ev));
  }
  return out;
}
inline Bytes Data(const d::Raw &raw, const std::vector<d::Ev> &events, svr11_entrance::detail::Ctx &ctx) {
  Bytes out;
  d::Serialize(raw, out, ctx);
  d::Yat2(events, out, ctx);
  svrfmt::Pad(out, 0x20);
  return out;
}
inline int Last(const d::Raw &raw) {
  int last = 0;
  for (const auto &t : raw.tracks)
    for (int k = 0; k < d::kKinds; ++k)
      if (t.c[size_t(k)].on && k != d::kScale) {
        int n = 0;
        for (const auto &x : t.c[size_t(k)].keys)
          n += x.dt;
        last = std::max(last, n);
      }
  return last;
}

// The entrance's script and tracks (unpacked) -> the same with the scene. False, `why` said, when they aren't as expected
// (a mod's own entrance under that number): it is then played as it is.
inline bool Make(const Bytes &evp, const Bytes &evz, Bytes &evp_out, Bytes &evz_out, std::string &why) {
  d::Ctx ctx;
  std::vector<svrfmt::PachEntry> recs;
  d::Evp script;
  if (!d::ParseEvp(evp, script) || !svrfmt::PachRead(evz, recs) || recs.size() != script.objs.size())
    return why = "not a script and its tracks", false;
  svrfmt::PachEntry *body = nullptr, *camera = nullptr, *title = nullptr;
  uint32_t next = 0;
  for (const auto &o : script.objs) {
    next = std::max(next, o.idx + 1);
    for (auto &r : recs)
      if (r.id == o.idx) {
        if (o.idx == 0 && o.t0 == 0x1000000)
          body = &r;
        else if (o.t0 == 0x10000)
          camera = &r;
        else if (o.t0 == 0x100 && !title && svrfmt::Unpack(r.data).size() > 0x90)
          title = &r;
      }
    if (o.model == kCage)
      return why = "it has the cage already", false;
  }
  if (!body || !camera || !title)
    return why = "no superstar, camera or prop in it", false;

  Bytes head;
  std::vector<Block> blocks;
  if (!Open(svrfmt::Unpack(body->data), head, blocks))
    return why = "the superstar's record can't be read", false;
  std::map<int, int> lasts;  // (segment -> its last frame)
  d::Raw walk, own, made;
  Block *way = nullptr;
  for (auto &b : blocks) {
    const int segment = atoi(b.Name().substr(0, 4).c_str());
    d::Raw raw;
    if (b.Name().substr(4) != "0000" || !d::ParseRaw(b.data, 0, raw, ctx))
      return why = "a block of the superstar's not as expected", false;
    lasts[segment] = Last(raw);
    if (segment == 10)
      walk = raw;
    else if (segment == 15)
      own = raw, way = &b;
  }
  for (int s : kSegments)
    if (!lasts.count(s))
      return why = "a segment missing", false;
  if (lasts.size() != std::size(kSegments) || lasts[15] <= kRopes + 60 || lasts[10] < 593)
    return why = "its segments aren't Sheamus's", false;
  std::vector<At> root;
  if (!Body(walk, own, made, root, why))
    return false;
  {
    // Its sounds and blinks (1, 4, 215) stay; its faces and hands are for the gestures replaced: only the hands' last ones
    // before the ropes, there.
    std::vector<d::Ev> keep;
    d::Ev hands{kRopes, {}};
    for (auto &e : Events(way->data)) {
      if (e.frame > 0 && e.frame < kRopes) {
        std::vector<d::Cmd> cmds, h;
        for (auto &c : e.cmds)
          (c.id == 1 || c.id == 4 || c.id == 215 || c.id == 212 ? cmds : h).push_back(c);
        h.erase(std::remove_if(h.begin(), h.end(), [](const d::Cmd &c) { return c.id != 51 && c.id != 52; }), h.end());
        if (!h.empty())
          hands.cmds = h;
        if (cmds.empty())
          continue;
        e.cmds = cmds;
      } else if (e.frame >= kRopes && !hands.cmds.empty()) {
        keep.push_back(hands), hands.cmds.clear();
      }
      keep.push_back(e);
    }
    way->data = Data(made, keep, ctx);
  }
  body->data = Close(head, blocks);

  if (!Open(svrfmt::Unpack(camera->data), head, blocks))
    return why = "the camera's record can't be read", false;
  const auto shots = Shots(root);
  int cameras = 0;
  for (auto &b : blocks) {
    if (b.Name().substr(0, 4) != "0015")
      continue;
    d::Raw raw, cam;
    if (!d::ParseRaw(b.data, 0, raw, ctx) || !Camera(shots, raw, cam, why))
      return why = why.empty() ? "a camera block can't be read" : why, false;
    std::vector<d::Ev> keep;
    for (auto &e : Events(b.data)) {
      if (e.frame > 0 && keep.size() == 1)
        for (int cut : {kClose, kDoor, kRopes}) {  // (a cut's own commands, as the block's first ones: 200 and 194)
          d::Ev c{cut, {}};
          for (const auto &x : keep[0].cmds)
            if (x.id == 200 || x.id == 194)
              c.cmds.push_back(x);
          keep.push_back(c);
        }
      if (e.frame == 0 || e.frame > kRopes)
        keep.push_back(e);
    }
    b.data = Data(cam, keep, ctx);
    ++cameras;
  }
  if (!cameras)
    return why = "no camera for the way to the ring", false;
  camera->data = Close(head, blocks);

  if (!Open(svrfmt::Unpack(title->data), head, blocks) || blocks.empty())
    return why = "a prop's record can't be read", false;
  const Bytes entry = blocks[0].entry;
  blocks.clear();
  for (int s : kSegments) {
    Block b;
    b.entry = entry;
    char name[12];
    snprintf(name, sizeof(name), "%04d0000", s);
    std::memcpy(&b.entry[4], name, 8);
    b.data = Data(Cage(s, lasts[s]), {}, ctx);
    blocks.push_back(std::move(b));
  }
  svrfmt::PachEntry cage = *title;
  cage.id = next;
  cage.data = Close(head, blocks);
  recs.push_back(std::move(cage));

  d::EvpObj o = script.objs[0];
  o.idx = next, o.model = kCage, o.t0 = 0x100, o.t1 = 0, o.w4 = 0xffffffff, o.w5 = 0;
  for (auto &slot : o.slots)
    slot.assign(212, 0);
  for (int s : kSegments) {
    if (size_t(s) >= o.slots.size())
      return why = "a segment's slot missing", false;
    auto &slot = o.slots[size_t(s)];
    slot[1] = uint8_t(s), slot[2] = 1;
    svrfmt::PutBe32(&slot[4], 25000 + next);
    svrfmt::PutBe32(&slot[8], uint32_t(s));
    svrfmt::PutBe32(&slot[208], 0x270f0000);
  }
  script.objs.push_back(std::move(o));
  if (!ctx.ok)
    return why = "a value out of its field", false;
  evp_out = d::BuildEvp(script);
  evz_out = svrfmt::PachWrite(recs);
  return true;
}
}  // namespace chamber_door
