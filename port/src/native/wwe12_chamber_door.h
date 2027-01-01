// The Elimination Chamber's entrance through the cage's door (the user's wish, 2026-12-29;
// docs/etude_scene_entree_chamber.md). Made in memory at startup from the player's own files; nothing of the game here.
//
// An entrance is separate segments (EVP script slots and EVZ blocks "SSSS000V"). Segment 15 (the way to the ring and
// through the ropes) goes round the ring as if there were no cage. Its frames before kRopes are replaced, the rest (the
// apron, the ropes, their sounds) kept at the same frame numbers, so the ropes' own tracks stay right:
//   0-270    a wide shot of the cage, him at the end of the ramp;
//   270-440  close, his face, in front of the door;
//   440-733  he goes through the open door, seen from behind, from the waist up (there are no steps to the cage's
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
#include <list>
#include <map>
#include <set>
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
  const int maxdt = d::Is8(kind) || d::IsHinge(kind) || kind == d::kPos8 ? 255 : 65535;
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
      d::Key hold = d::IsPos(kind) ? d::Key{} : out.keys.back();  // (a place's keys are steps: none)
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
// (with a scene: its own camera instead of the shots)
struct Scene;
inline int Ropes(const Scene *scene);
inline bool SceneKeys(const Scene *scene, int which, bool turn, std::vector<At> &keys);
inline bool Turns(const d::RawTrack &o, int from, std::vector<At> &keys);
inline bool Places(const d::RawTrack &o, int from, std::vector<At> &keys);
inline bool Camera(const std::vector<Shot> &shots, const Scene *scene, const d::Raw &own, int join, bool tail, d::Raw &out,
                   std::string &why) {
  out = own;
  const int ropes = Ropes(scene);
  int found = 0;
  for (size_t i = 0; i < own.tracks.size(); ++i) {
    const uint32_t h = own.tracks[i].hash;
    const int which = h == 0x5edfdf5f ? 0 : h == 0x70d146a5 ? 1 : h == 0x70d304a4 ? 2 : -1;
    if (which < 0)
      return why = "a camera track not known", false;
    ++found;
    auto &to = out.tracks[i];
    for (int k : {int(d::kRot16), int(d::kPos16)}) {
      if (k == d::kRot16 && which != 0)
        continue;
      std::vector<At> keys, after;
      const bool played = SceneKeys(scene, which, k == d::kRot16, keys);
      for (const auto &s : played ? std::vector<Shot>{} : shots) {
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
      if (!(k == d::kRot16 ? Turns(own.tracks[i], join, after) : Places(own.tracks[i], join, after)))
        return why = "an empty camera track", false;
      if (!tail && !keys.empty())
        after.assign(1, {join, keys.back().v});
      for (const auto &x : after)
        keys.push_back({x.t + ropes - join, x.v});
      d::Comp c;
      c.on = true;
      if (!Relative(k, keys, c, to.c[size_t(k)]))
        return why = "a camera track's step too long", false;
    }
    for (int k = 0; k < d::kKinds; ++k)
      if (k != d::kScale && k != d::kPos16 && !(k == d::kRot16 && which == 0))
        to.c[size_t(k)] = d::Comp{};
    to.flags = uint16_t((to.flags & d::kBits[d::kScale]) | d::kBits[d::kPos16] | (which == 0 ? d::kBits[d::kRot16] : 0));
  }
  return found >= 2 ? true : (why = "a camera track missing", false);  // (some have no target: the eye's turn is enough)
}

// The cage over a segment of `last` frames, its door open inwards all along (the user, 2026-12-29: open when he comes).
inline d::Raw Cage(int last) {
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
    const int y = door ? open : 0;
    rot.keys = {key(0, y, 0, 0), key(0, y, 0, last)};
    size.keys = {key(256, 256, 256, 0), key(256, 256, 256, last)};
    pos.scale = 0, pos.bias = {0, door ? 0.0 : 120.0, 0};
    pos.keys = {key(0, 0, 0, 0), key(0, 0, 0, last)};
    raw.tracks.push_back(t);
  }
  return raw;
}

// ---- a scene of its own for the frames before kRopes, in place of the clips above: every turn of his body, his way and
// the camera. Read from a file made on the player's PC from the games they own (WWE 2K19's scenes 25000 to 25452); nothing of
// it is here. Little endian: "CDS1", frames, body keys, body tracks, camera keys; the body keys' frames; per track its name's
// hash and an s16 x3 turn per key; his place, float x3 per key; per camera key: frame, eye, turn, target, fields.
struct Scene {
  struct Eye {
    int f;
    d::V3 eye, turn, target, fov;
  };
  int frames = 0;  // its length: his own entrance goes on there
  std::vector<int> at;
  std::map<uint32_t, std::vector<d::V3>> turns;
  std::vector<d::V3> root;
  std::vector<Eye> eyes;
  // A stride of a walk, to be repeated (FindStride): its keys, every other frame, then kMore of the next one.
  struct Steps {
    std::map<uint32_t, std::vector<d::V3>> turns;
    std::vector<d::V3> root;
    double speed = 0;  // (cm a frame)
    size_t Keys() const { return root.size() - kMore; }
    static constexpr size_t kMore = 5;
  } steps;
  explicit operator bool() const { return !at.empty(); }
};
inline int Ropes(const Scene *scene) { return scene && *scene ? scene->frames : kRopes; }
inline bool ReadScene(const Bytes &b, Scene &out) {
  out = {};
  size_t o = 4;
  const auto get = [&](auto v) {
    if (o + sizeof(v) <= b.size())
      std::memcpy(&v, &b[o], sizeof(v));
    else
      v = {};
    o += sizeof(v);
    return v;
  };
  const auto place = [&] {
    d::V3 v;
    for (auto &x : v)
      x = get(float{});
    return v;
  };
  if (b.size() < 20 || std::memcmp(b.data(), "CDS1", 4) != 0)
    return false;
  const uint32_t frames = get(uint32_t{}), keys = get(uint32_t{}), tracks = get(uint32_t{}), eyes = get(uint32_t{});
  if (frames < 60 || frames > 6000 || keys < 2 || keys > frames || tracks > 200 || eyes < 2 || eyes > frames ||
      b.size() != 20 + 4 * keys + tracks * (4 + 6 * size_t(keys)) + 12 * size_t(keys) + eyes * size_t(52))
    return false;
  Scene s;
  s.frames = int(frames);
  for (uint32_t i = 0; i < keys; ++i)
    s.at.push_back(get(int32_t{}));
  for (uint32_t i = 0; i < tracks; ++i) {
    auto &t = s.turns[get(uint32_t{})];
    for (uint32_t k = 0; k < keys; ++k) {
      d::V3 v;
      for (auto &x : v)
        x = get(int16_t{});
      t.push_back(v);
    }
  }
  for (uint32_t i = 0; i < keys; ++i)
    s.root.push_back(place());
  for (uint32_t i = 0; i < eyes; ++i) {
    Scene::Eye e;
    e.f = get(int32_t{}), e.eye = place(), e.turn = place(), e.target = place(), e.fov = place();
    s.eyes.push_back(e);
  }
  const auto rising = [&](const auto &v, const auto &f) {
    for (size_t i = 0; i < v.size(); ++i)
      if (f(v[i]) < (i ? f(v[i - 1]) + 1 : 0) || f(v[i]) >= int(frames))
        return false;
    return true;
  };
  if (!rising(s.at, [](int x) { return x; }) || !rising(s.eyes, [](const Scene::Eye &e) { return e.f; }))
    return false;
  out = std::move(s);
  return true;
}
// Its frames `from` to `to`, on their own.
inline Scene Part(const Scene &s, int from, int to) {
  Scene o;
  o.frames = to - from, o.steps = s.steps;
  size_t first = 0;
  while (first + 1 < s.at.size() && s.at[first + 1] <= from)
    ++first;
  for (size_t i = first; i < s.at.size() && s.at[i] < to; ++i) {
    o.at.push_back(std::max(0, s.at[i] - from)), o.root.push_back(s.root[i]);
    for (const auto &[hash, v] : s.turns)
      o.turns[hash].push_back(v[i]);
  }
  for (auto e : s.eyes)
    if (e.f >= from && e.f < to)
      e.f -= from, o.eyes.push_back(e);
  return o;
}
// The frames where its camera cuts.
inline std::vector<int> Cuts(const Scene &s) {
  std::vector<int> cuts;
  for (size_t i = 1; i < s.eyes.size(); ++i)
    if (s.eyes[i].f == s.eyes[i - 1].f + 1 && d::Norm3(Sub(s.eyes[i].eye, s.eyes[i - 1].eye)) > 25)
      cuts.push_back(s.eyes[i].f);
  return cuts;
}
inline bool SceneKeys(const Scene *scene, int which, bool turn, std::vector<At> &keys) {
  if (!scene || !*scene)
    return false;
  for (const auto &e : scene->eyes)
    keys.push_back({e.f, turn ? e.turn : which == 0 ? e.eye : which == 1 ? e.target : e.fov});
  return true;
}
// The turn kinds' units, in a circle's 65536ths (0: not a turn of three angles).
inline double Unit16(int kind) {
  return kind == d::kHinge ? 256.0 : kind == d::kHingeF ? 32768.0 / 4608 : kind == d::kHingeFf ? 32768.0 / 11520
         : kind == d::kRot8 ? 256.0 : kind == d::kRot16 ? 1.0 : kind == d::kRot8f ? 32768.0 / 4608 : kind == d::kRot8ff ? 32768.0 / 11520 : 0.0;
}
// From one turn to another, the short way round, part `s` of it done.
inline d::M3 Between(const d::M3 &a, const d::M3 &b, double s) {
  const d::M3 r = d::Mul3(d::Tr(a), b);
  const double c = std::max(-1.0, std::min(1.0, (r[0] + r[4] + r[8] - 1) / 2)), angle = std::acos(c);
  d::V3 axis{r[7] - r[5], r[2] - r[6], r[3] - r[1]};
  const double n = d::Norm3(axis);
  if (n < 1e-9)  // (the same, or half a turn: no way is the short one)
    return s < 0.5 ? a : b;
  for (auto &x : axis)
    x /= n;
  const double co = std::cos(angle * s), si = std::sin(angle * s), v = 1 - co;
  const auto [x, y, z] = axis;
  return d::Mul3(a, {co + x * x * v, x * y * v - z * si, x * z * v + y * si, y * x * v + z * si, co + y * y * v,
                     y * z * v - x * si, z * x * v - y * si, z * y * v + x * si, co + z * z * v});
}
// A track's turns from frame `from` on, its parts put together, as angles of 65536ths of a circle.
inline bool Turns(const d::RawTrack &o, int from, std::vector<At> &keys) {
  std::vector<std::pair<int, std::vector<At>>> parts;
  std::map<int, bool> frames{{from, true}};
  for (int k = 0; k < d::kKinds; ++k) {
    if (!o.c[size_t(k)].on || k == d::kScale || d::IsPos(k))
      continue;
    if (Unit16(k) == 0 || o.c[size_t(k)].keys.empty())
      return false;
    parts.push_back({k, Absolute(k, o.c[size_t(k)])});
    for (const auto &x : parts.back().second)
      if (x.t > from)
        frames[x.t] = true;
  }
  if (parts.size() > 1)  // (two turns put together don't go straight from key to key)
    for (int f = from, last = frames.rbegin()->first; f < last; f += 2)
      frames[f] = true;
  const double unit = d::kPi / 32768;
  for (const auto &[f, on] : frames) {
    d::M3 m = d::Eye3();
    for (const auto &[k, v] : parts) {
      size_t j = 0;
      while (j + 1 < v.size() && v[j + 1].t <= f)
        ++j;
      const double u = Unit16(k) * unit;
      const auto at = [&, k = k, &v = v](size_t n) {
        if (!d::IsHinge(k))
          return d::Rotm(v[n].v[0] * u, v[n].v[1] * u, v[n].v[2] * u);
        d::V3 a{0, 0, 0};
        a[std::min<size_t>(2, o.c[size_t(k)].axis)] = v[n].v[0] * u;
        return d::Rotm(a);
      };
      d::M3 turn = at(j);
      if (j + 1 < v.size() && v[j + 1].t > v[j].t && f > v[j].t)
        turn = Between(turn, at(j + 1), double(f - v[j].t) / (v[j + 1].t - v[j].t));
      m = d::Mul3(m, turn);
    }
    const auto e = d::Eul16(m);
    keys.push_back({f, {double(e[0]), double(e[1]), double(e[2])}});
  }
  return true;
}
// A track made of turns of 16 bits, its place and size kept.
inline bool Turned(const d::RawTrack &o, const std::vector<At> &keys, d::RawTrack &t) {
  t = o;
  t.flags = 0x2000;
  for (int k = 0; k < d::kKinds; ++k)
    if (o.c[size_t(k)].on && (k == d::kScale || d::IsPos(k)))
      t.flags |= d::kBits[k];
    else
      t.c[size_t(k)] = d::Comp{};
  d::Comp turn;
  turn.on = true;
  return Relative(d::kRot16, keys, turn, t.c[d::kRot16]);
}
// A track's places from frame `from` on.
inline bool Places(const d::RawTrack &o, int from, std::vector<At> &keys) {
  const int kind = o.c[d::kPos16].on ? int(d::kPos16) : int(d::kPos8);
  if (!o.c[size_t(kind)].on)
    return false;
  const auto b = Absolute(kind, o.c[size_t(kind)]);
  if (b.empty())
    return false;
  keys.push_back({from, Value(kind, b, from)});
  for (const auto &x : b)
    if (x.t > from)
      keys.push_back(x);
  return true;
}
// A segment's tracks for the way through the door: before kRopes the scene's (the superstar's body, and what is worn on
// all of it, with the same bones), or what they are at `join`, held; then the segment's own from `join` on, at `ropes`.
// `tail` false: the scene alone, its last frame held at `ropes` (his own way goes on in the next segment).
// `away`: out of sight before that (a thing carried or left on his way round the ring).
// `held`: the tracks kept during the scene as they are at the segment's first frame, scene or not (a belt on his shoulder and
// the arm that holds it); `all_held`: every one.
inline bool Join(const Scene *scene, int ropes, const d::Raw &own, int join, bool tail, bool away, d::Raw &out, std::string &why,
                 const std::set<uint32_t> &held = {}, bool all_held = false) {
  out = own;
  const int shift = ropes - join;
  for (size_t i = 0; i < own.tracks.size(); ++i) {
    const auto &o = own.tracks[i];
    auto &t = out.tracks[i];
    const auto found = scene ? scene->turns.find(o.hash) : decltype(scene->turns.find(0)){};
    const bool kept = all_held || held.count(o.hash) != 0;
    const bool played = !kept && scene && found != scene->turns.end();
    std::vector<At> after, keys;
    const bool turns = (o.flags & ~(d::kBits[d::kScale] | d::kBits[d::kPos8] | d::kBits[d::kPos16])) != 0;
    if (turns && !Turns(o, join, after))
      return why = "a turn of a kind not known", false;
    if (!turns && played)  // (a bone the entrance never turns: back straight for it)
      after.push_back({join, {0, 0, 0}});
    if (!after.empty()) {
      if (played)
        for (size_t j = 0; j < scene->at.size(); ++j)
          keys.push_back({scene->at[j], found->second[j]});
      else if (std::vector<At> first; kept && Turns(o, 0, first))
        keys.push_back({0, first[0].v}), keys.push_back({ropes - 1, first[0].v});
      else
        keys.push_back({0, after[0].v});
      if (!tail)
        after.assign(1, {join, keys.back().v});
      for (const auto &x : after)
        keys.push_back({x.t + shift, x.v});
      if (!Turned(o, keys, t))
        return why = "a track's step too long", false;
    }
    after.clear(), keys.clear();
    if (Places(o, join, after)) {
      const bool body = scene && o.hash == yanm::NameHash("Bip");
      if (body)
        for (size_t j = 0; j < scene->at.size(); ++j)
          keys.push_back({scene->at[j], scene->root[j]});
      else if (std::vector<At> first; kept && Places(o, 0, first))
        keys.push_back({0, first[0].v}), keys.push_back({ropes - 1, first[0].v});
      else
        for (int f : {0, ropes - 1})
          keys.push_back({f, {after[0].v[0], after[0].v[1] + (away ? 3000 : 0), after[0].v[2]}});
      if (!tail)
        after.assign(1, {join, keys.back().v});
      for (const auto &x : after)
        keys.push_back({x.t + shift, x.v});
      t.c[d::kPos8] = d::Comp{};
      t.flags = uint16_t((t.flags & ~d::kBits[d::kPos8]) | d::kBits[d::kPos16]);
      d::Comp place;
      place.on = true;
      if (!Relative(d::kPos16, keys, place, t.c[d::kPos16]))
        return why = "a track's step too long", false;
    } else if (scene && o.hash == yanm::NameHash("Bip")) {
      return why = "he has no place", false;
    }
    if (o.c[d::kScale].on) {  // (its keys' frames are absolute)
      auto &size = t.c[d::kScale].keys;
      std::vector<d::Key> now;
      for (const auto &k : o.c[d::kScale].keys)
        if (k.dt <= join || now.empty())
          now.assign(1, k), now[0].dt = 0;
        else
          now.push_back(k), now.back().dt += shift;
      if (now.size() == 1)
        now.push_back(now[0]), now[1].dt = ropes;
      size = now;
    }
  }
  return true;
}

// The steps up to the cage's floor, which WWE '12's scenes don't have, made of its steel steps' upper part (its prop
// kStep), turned with its front to the ramp. The prop is two steps by itself: the low one 34.8 deep and 25.3 high, then
// the top, 49 high, whole for 25.5 before the notch that takes the ring's post. Two of them, the second one 48 higher and
// further back, make four steps of about 24, on a third one; the last fills the top's notch. The size a track asks for
// isn't used: the game drew them all 49 high (the user, 2026-12-29: "it has only 2 steps").
constexpr uint32_t kStep = 2646;
struct Stair {
  double up, edge;  // its foot's height; where its top starts (z)
};
constexpr Stair kStairs[] = {{0, 808}, {48, 747}, {-0.6, 746}, {47.4, 732}};
constexpr double kStairX = 12;
inline d::Raw StairRaw(const Stair &s, int last) {
  d::Raw raw;
  d::RawTrack t;
  t.hash = yanm::NameHash("base"), t.flags = 0x2300;
  auto &rot = t.c[d::kRot16], &size = t.c[d::kScale], &pos = t.c[d::kPos16];
  rot.on = size.on = pos.on = true;
  d::Key turn, whole, still;  // (as modelled: 98 wide, its low step towards -z, the top from z -20.2)
  turn.v[1] = -32768;
  whole.v[0] = whole.v[1] = whole.v[2] = 256;
  rot.keys = {turn, turn}, size.keys = {whole, whole}, pos.keys = {still, still};
  rot.keys[1].dt = size.keys[1].dt = pos.keys[1].dt = last;
  pos.scale = 0, pos.bias = {kStairX, 120 - s.up, s.edge - 20.2};
  raw.tracks.push_back(t);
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

// A block's tracks, those of kind 0x0004 too (turns as curves: keys of ten s16, the time step, the value, its two control
// points as three angles each; /32768 of half a turn), made turns of 16 bits, a key a frame.
inline bool Parse(const Bytes &b, d::Raw &raw, d::Ctx &ctx, std::string &why) {
  if (!d::ParseRaw(b, 0, raw, ctx))
    return why = "a block not as expected", false;
  uint16_t known = 0;
  for (uint16_t bit : d::kBits)
    known |= bit;
  size_t o = 8 + svrfmt::Be32(&b[12]);
  for (auto &t : raw.tracks) {
    const size_t at = o;
    o += svrfmt::Be16(&b[at + 2]);
    if (!(t.flags & ~known))
      continue;
    size_t c = at + 8;
    bool turns = false;
    for (int k = 0; k < d::kKinds; ++k)
      if (t.flags & d::kBits[k])
        c += size_t(d::BodySize(k)), turns |= k != d::kScale && !d::IsPos(k);
    if ((t.flags & ~known) != 4 || turns || c + 8 > b.size())
      return why = "a track of a kind not known", false;
    const size_t from = 8 + size_t(svrfmt::Be32(&b[c])), n = svrfmt::Be32(&b[c + 4]);
    if (!n || n > 20000 || from + 20 * n > b.size())
      return why = "a curve out of its block", false;
    const auto get = [&](size_t i, size_t j) { return double(int16_t(svrfmt::Be16(&b[from + 20 * i + 2 * j]))); };
    const auto wrap = [](double x) { return x - 65536 * std::floor((x + 32768) / 65536); };
    std::vector<At> keys;
    int f = 0;
    for (size_t i = 0; i < n; ++i) {
      const d::V3 v{get(i, 1), get(i, 2), get(i, 3)};
      const int dt = i ? int(get(i, 0)) : 0;
      if (dt < 0)
        return why = "a curve's step", false;
      if (i) {
        const d::V3 v0{get(i - 1, 1), get(i - 1, 2), get(i - 1, 3)};
        const d::V3 other{v[0] + 32768, 32768 - v[1], v[2] + 32768};  // (the same turn, written the other way)
        d::V3 a, e, a2, out, in;
        double na = 0, ne = 0, most = 0;
        for (size_t x = 0; x < 3; ++x) {
          a[x] = wrap(v[x] - v0[x]), a2[x] = wrap(other[x] - v0[x]);
          na += std::fabs(a[x]), ne += std::fabs(a2[x]);
          out[x] = wrap(get(i - 1, 7 + x) - v0[x]), in[x] = wrap(get(i, 4 + x) - v[x]);
        }
        const bool flip = ne < na;
        if (flip)
          a = a2, in[1] = -in[1];
        for (size_t x = 0; x < 3; ++x)
          most = std::max({most, std::fabs(a[x]), std::fabs(out[x]), std::fabs(in[x])});
        const double u = d::kPi / 32768;
        for (int g = 1; g < dt; ++g) {
          const double s = double(g) / dt, q = 1 - s;
          if (most > 3000) {
            const auto m = d::Eul16(Between(d::Rotm(v0[0] * u, v0[1] * u, v0[2] * u), d::Rotm(v[0] * u, v[1] * u, v[2] * u), s));
            keys.push_back({f + g, {double(m[0]), double(m[1]), double(m[2])}});
            continue;
          }
          d::V3 w;
          for (size_t x = 0; x < 3; ++x)
            w[x] = std::floor(wrap(v0[x] + 3 * q * q * s * out[x] + 3 * q * s * s * (a[x] + in[x]) + s * s * s * a[x]));
          keys.push_back({f + g, w});
        }
      }
      f += dt;
      keys.push_back({f, v});
    }
    t.flags = uint16_t((t.flags & ~4) | d::kBits[d::kRot16]);
    d::Comp like;
    like.on = true;
    if (!Relative(d::kRot16, keys, like, t.c[d::kRot16]))
      return why = "a track's step too long", false;
  }
  return true;
}
// The frame of segment 15 where his own entrance goes on: up on the apron, 72 frames before the ropes move (Sheamus: 733),
// or as soon as he is up when he takes hold of them on his way; at the segment's end when he isn't up in it.
inline int JoinFrame(const d::Raw &body, const std::vector<const d::Raw *> &ropes) {
  const int last = Last(body);
  std::vector<At> way;
  for (const auto &t : body.tracks)
    if (t.hash == yanm::NameHash("Bip"))
      Places(t, 0, way);
  if (way.empty())
    return -1;
  const auto y = [&](int f) { return Value(d::kPos16, way, f)[1]; };
  // (for good: some stop on the ring's steps first, 71 high, or get down again; the cage's floor is the mat's height)
  int up = last;
  while (up > 0 && y(up) < 40)
    --up;
  while (up < last && y(up) >= 12)
    ++up;
  int moved = last;
  for (const auto *r : ropes)
    for (const auto &t : r->tracks) {
      std::vector<At> keys[2];
      Turns(t, 0, keys[0]), Places(t, 0, keys[1]);
      for (int k = 0; k < 2; ++k)
        for (size_t i = 1; i < keys[k].size(); ++i)
          if (d::Norm3(Sub(keys[k][i].v, keys[k][0].v)) > (k ? 1.0 : 200.0)) {
            moved = std::min(moved, keys[k][i - 1].t);
            break;
          }
    }
  return std::max(1, std::min(last - 1, std::max(up, moved - 72)));
}

// ---- everybody gets into the ring by its front, facing the door (the user, 2027-01-01: "he comes from another place, by the
// side of the ring"). The pods fill the four corners, nobody can go round the ring: the end of an entrance made for another
// side is turned by quarters about the ring's middle, with its ropes and its cameras; a short walk leads to it.
struct Quarter {
  int k = 0;  // (1: the side x > 0 to the front, 3: x < 0, 2: the back)
  d::V3 Place(const d::V3 &v) const {
    return k == 1 ? d::V3{-v[2], v[1], v[0]} : k == 2 ? d::V3{-v[0], v[1], -v[2]} : k == 3 ? d::V3{v[2], v[1], -v[0]} : v;
  }
  d::M3 Turn(const d::M3 &m) const {
    const d::V3 x = Place({1, 0, 0}), z = Place({0, 0, 1});
    return d::Mul3({x[0], 0, z[0], 0, 1, 0, x[2], 0, z[2]}, m);
  }
};
inline d::M3 Turned16(const d::V3 &v) {
  const double u = d::kPi / 32768;
  return d::Rotm(v[0] * u, v[1] * u, v[2] * u);
}
inline d::V3 Angles16(const d::M3 &m) {
  const auto e = d::Eul16(m);
  return {double(e[0]), double(e[1]), double(e[2])};
}
// (two keys far apart as angles: a key a frame between them, the short way)
inline void Denser(std::vector<At> &keys) {
  std::vector<At> out;
  for (size_t i = 0; i < keys.size(); ++i) {
    if (i && keys[i].t > keys[i - 1].t + 1) {
      double most = 0;
      for (size_t a = 0; a < 3; ++a) {
        const double x = keys[i].v[a] - keys[i - 1].v[a];
        most = std::max(most, std::fabs(x - 65536 * std::floor((x + 32768) / 65536)));
      }
      if (most > 2500) {
        const auto a = Turned16(keys[i - 1].v), b = Turned16(keys[i].v);
        const int n = keys[i].t - keys[i - 1].t;
        for (int f = 1; f < n; ++f)
          out.push_back({keys[i - 1].t + f, Angles16(Between(a, b, double(f) / n))});
      }
    }
    out.push_back(keys[i]);
  }
  keys = std::move(out);
}
// A track's place and turn in the arena, turned from frame `from` on.
inline bool Spin(d::RawTrack &t, const Quarter &q, int from) {
  std::vector<At> turns, places;
  if ((t.flags & ~(d::kBits[d::kScale] | d::kBits[d::kPos8] | d::kBits[d::kPos16])) != 0) {
    if (!Turns(t, 0, turns))
      return false;
    for (auto &x : turns)
      if (x.t >= from)
        x.v = Angles16(q.Turn(Turned16(x.v)));
    Denser(turns);
  } else {
    turns.push_back({0, {0, 0, 0}});
    if (from > 0)
      turns.push_back({from - 1, {0, 0, 0}});
    turns.push_back({from, Angles16(q.Turn(d::Eye3()))});
    if (from == 0)
      turns.erase(turns.begin());
  }
  const bool placed = Places(t, 0, places);
  for (auto &x : places)
    if (x.t >= from)
      x.v = q.Place(x.v);
  d::RawTrack now;
  if (!Turned(t, turns, now))
    return false;
  if (placed) {
    now.c[d::kPos8] = d::Comp{};
    now.flags = uint16_t((now.flags & ~d::kBits[d::kPos8]) | d::kBits[d::kPos16]);
    d::Comp place;
    place.on = true;
    if (!Relative(d::kPos16, places, place, now.c[d::kPos16]))
      return false;
  }
  t = std::move(now);
  return true;
}
// The same of a camera's tracks. Its height goes with its own place on the ramp (Ramp); one that would be among the people,
// seated where the ramp was, comes nearer along its look, its field wider by as much. `man`: where he is, turned already.
inline bool SpinCamera(d::Raw &raw, const Quarter &q, int from, const std::vector<At> &man) {
  d::RawTrack *eye = nullptr, *target = nullptr, *field = nullptr;
  for (auto &t : raw.tracks)
    (t.hash == 0x5edfdf5f ? eye : t.hash == 0x70d146a5 ? target : t.hash == 0x70d304a4 ? field : eye) = &t;
  std::vector<At> look, at, fov;
  if (!eye || !field || !Turns(*eye, 0, look) || !Places(*eye, 0, at) || !Places(*field, 0, fov))
    return false;
  const auto put = [](d::RawTrack &t, const std::vector<At> &keys) {
    t.c[d::kPos8] = d::Comp{};
    t.flags = uint16_t((t.flags & ~d::kBits[d::kPos8]) | d::kBits[d::kPos16]);
    d::Comp c;
    c.on = true;
    return Relative(d::kPos16, keys, c, t.c[d::kPos16]);
  };
  const auto turned = [&](d::V3 v) {
    const double was = Ramp(v[2]);
    v = q.Place(v), v[1] += was - Ramp(v[2]);
    return v;
  };
  if (target) {
    std::vector<At> keys;
    if (Places(*target, 0, keys)) {
      for (auto &x : keys)
        if (x.t >= from)
          x.v = turned(x.v);
      if (!put(*target, keys))
        return false;
    }
  }
  for (auto &x : look)
    if (x.t >= from)
      x.v = Angles16(q.Turn(Turned16(x.v)));
  Denser(look);
  std::map<int, bool> frames;
  for (const auto *v : {&at, &fov})
    for (const auto &x : *v)
      frames[x.t] = true;
  std::vector<At> near_at, near_fov;
  for (const auto &[f, on] : frames) {
    d::V3 e = Value(d::kPos16, at, f), w = Value(d::kPos16, fov, f);
    if (f >= from) {
      e = turned(e);
      const auto m = Turned16(Value(d::kRot16, look, f));
      const d::V3 ahead{m[1], m[4], m[7]};
      const auto his = Value(d::kPos16, man, f);
      const double away = (his[0] - e[0]) * ahead[0] + (his[1] - 100 - e[1]) * ahead[1] + (his[2] - e[2]) * ahead[2];
      const auto clear = [&](double on_) {
        const double x = e[0] + ahead[0] * on_, y = e[1] + ahead[1] * on_ + Ramp(e[2] + ahead[2] * on_), z = e[2] + ahead[2] * on_;
        const double out = std::max(std::fabs(x), std::fabs(z));
        return out < 900 || (z > 900 && std::fabs(x) < 150) || y <= -142 - (out - 1091) * 0.29;
      };
      double on_ = 0;
      while (away > 300 && on_ < away * 0.8 && !clear(on_))
        on_ += 10;
      if (on_ > 0) {
        for (size_t a = 0; a < 3; ++a) {
          e[a] += ahead[a] * on_;
          w[a] = 2 * std::atan(std::tan(w[a] / 2) * away / (away - on_));
        }
      }
    }
    near_at.push_back({f, e}), near_fov.push_back({f, w});
  }
  d::RawTrack now;
  if (!Turned(*eye, look, now) || !put(now, near_at) || !put(*field, near_fov))
    return false;
  *eye = std::move(now);
  return true;
}
// A rope's or a turnbuckle's slot: up to eight times 24 bytes, the place where it is taken (x, height, z), a turn, the frame.
inline void SpinSlot(Bytes &slot, const Quarter &q, int join, int shift) {
  const auto get = [&](size_t o) {
    const uint32_t u = svrfmt::Be32(&slot[o]);
    float f;
    std::memcpy(&f, &u, 4);
    return double(f);
  };
  const auto set = [&](size_t o, double v) {
    const float f = float(v);
    uint32_t u;
    std::memcpy(&u, &f, 4);
    svrfmt::PutBe32(&slot[o], u);
  };
  for (size_t o = 16; o + 24 <= 208 && o + 24 <= slot.size(); o += 24) {
    const d::V3 v{get(o), get(o + 4), get(o + 8)};
    if (v[0] == 0 && v[1] == 0 && v[2] == 0)
      break;
    const auto w = q.Place(v);
    set(o, w[0]), set(o + 8, w[2]);
    if (const double f = get(o + 20); f > 0 && f >= join)
      set(o + 20, f + shift);
  }
}

// The scene, then him walking from where it leaves him to `to`, seen from the ring. `to` within reach: false, as it is.
inline bool Walk(const Scene &s, const d::V3 &to, Scene &out) {
  const auto from = s.root.back();
  const double dx = to[0] - from[0], dz = to[2] - from[2], way = std::hypot(dx, dz);
  const auto &step = s.steps;
  if (way < 110 || step.speed == 0)
    return false;
  out = s;
  const int frames = int(way / step.speed), n = int(step.Keys());
  const double heading = std::atan2(dx, dz);
  const double was = std::atan2(step.root[size_t(n)][0] - step.root[0][0], step.root[size_t(n)][2] - step.root[0][2]);
  const double a = heading - was, co = std::cos(a), si = std::sin(a);
  const d::M3 yaw{co, 0, si, 0, 1, 0, -si, 0, co};
  const uint32_t bip = yanm::NameHash("Bip");
  const double base = [&] {
    double y = 0;
    for (int k = 0; k < n; ++k)
      y += step.root[size_t(k)][1] / n;
    return y;
  }();
  for (int i = 0, f = s.frames; f < s.frames + frames; ++i, f = f == s.frames + frames - 1 ? f + 1 : std::min(f + 2, s.frames + frames - 1)) {
    const size_t k = size_t(i % n), after = k + size_t(n);
    const double in = i >= n && i % n < 5 ? (i % n) / 5.0 : 1.0;  // (out of the stride before, into this one)
    out.at.push_back(f);
    for (auto &[hash, v] : out.turns) {
      const auto has = step.turns.find(hash);
      if (has == step.turns.end()) {  // (a bone the other scene's walk has not: as it was)
        v.push_back(d::V3(v.back()));
        continue;
      }
      const auto &own = has->second;
      d::M3 m = Turned16(own[k]);
      if (in < 1)
        m = Between(Turned16(own[after]), m, in);
      v.push_back(Angles16(hash == bip ? d::Mul3(yaw, m) : m));
    }
    const double part = double(f - s.frames) / frames;
    out.root.push_back({from[0] + dx * part, from[1] + (to[1] - from[1]) * part + step.root[k][1] - base, from[2] + dz * part});
  }
  const double tall = 30 * d::kPi / 180, t = std::tan(tall / 2);
  const d::V3 eye{(from[0] + to[0]) * 0.15, -150, -30};
  for (int i = 0;; i = std::min(i + 6, frames - 1)) {
    const double part = double(i) / frames;
    const d::V3 his{from[0] + dx * part, from[1] - 112, from[2] + dz * part};
    const d::V3 look = Unit(Sub(his, eye)), side = Unit(Cross(look, {0, -1, 0})), up = Cross(side, look);
    Scene::Eye e;
    e.f = s.frames + i, e.eye = eye, e.target = his;
    e.turn = Angles16({side[0], look[0], up[0], side[1], look[1], up[1], side[2], look[2], up[2]});
    e.fov = {tall, 2 * std::atan(t * 4 / 3), 2 * std::atan(t * 0.8)};
    out.eyes.push_back(e);
    if (i == frames - 1)
      break;
  }
  out.frames = s.frames + frames;
  return true;
}

// The scenes the player has, by file name's end: his own (his number, "161"), else one of the men's or the women's (each
// superstar always the same one). The entrance's script says whose it is: its first object's model, number x 100 + attire
// (104 and 174: the created men's and women's).
using Scenes = std::map<std::string, Scene>;
// A stride of the scene's own walk: the keys between which he goes straight on, level, and is the same again after them.
inline double FindStride(Scene &s) {
  struct {
    size_t from = 0, to = 0;
    double speed = 0;
  } best;
  double least = 1e9;
  std::vector<std::vector<d::M3>> bones;
  for (const char *n : {"Bip L Thigh", "Bip R Thigh", "Bip L Calf", "Bip R Calf", "Bip L UpperArm", "Bip R UpperArm", "Bip L Forearm",
                        "Bip R Forearm", "Bip Spine", "Bip Spine1", "Bip Neck", "Bip"})
    if (const auto it = s.turns.find(yanm::NameHash(n)); it != s.turns.end()) {
      bones.emplace_back();
      for (const auto &v : it->second)
        bones.back().push_back(Turned16(v));
    }
  const auto angle = [](const d::M3 &a, const d::M3 &b) {
    const d::M3 m = d::Mul3(d::Tr(a), b);
    return std::acos(std::max(-1.0, std::min(1.0, (m[0] + m[4] + m[8] - 1) / 2)));
  };
  constexpr size_t kMore = Scene::Steps::kMore;
  if (bones.size() < 12)
    return least;
  for (size_t i = 0; i + kMore < s.at.size(); ++i)
    for (size_t j = i + 16; j <= i + 70 && j + kMore < s.at.size(); ++j) {
      const int n = s.at[j + kMore] - s.at[i];
      if (n != int(j + kMore - i) * 2)
        break;
      const double dx = s.root[j][0] - s.root[i][0], dz = s.root[j][2] - s.root[i][2], way = std::hypot(dx, dz), v = way / double((j - i) * 2);
      if (v < 0.6 || v > 6 || std::fabs(s.root[j][1] - s.root[i][1]) > 3)
        continue;
      bool level = true;
      for (size_t k = i; k <= j && level; ++k) {
        const double a = double(k - i) / double(j - i);
        level = std::fabs(s.root[k][1] - s.root[i][1]) < 7 && std::fabs(s.root[k][0] - s.root[i][0] - dx * a) < 12 &&
                std::fabs(s.root[k][2] - s.root[i][2] - dz * a) < 12;
      }
      if (!level)
        continue;
      double sum = 0, swing = 0;
      for (const auto &b : bones)
        sum += angle(b[i], b[j]) + 0.5 * angle(b[i + kMore], b[j + kMore]);
      for (size_t k = i; k < j; ++k)
        swing = std::max(swing, angle(bones[0][i], bones[0][k]));
      if (swing > 0.4 && sum < least)
        least = sum, best.from = i, best.to = j, best.speed = v;
    }
  if (best.speed == 0 || least > 2.0)  // (radians, all of them together: no walk in it)
    return least;
  s.steps = {};
  s.steps.speed = best.speed;
  for (size_t k = best.from; k < best.to + kMore; ++k) {
    s.steps.root.push_back(s.root[k]);
    for (const auto &[hash, v] : s.turns)
      s.steps.turns[hash].push_back(v[k]);
  }
  return least;
}
// Every scene's stride, another's for those without one.
inline void Strides(Scenes &scenes) {
  for (auto &[name, s] : scenes)
    FindStride(s);
  for (auto &[name, s] : scenes)
    if (!s.steps.speed)
      for (const char *other : {name[0] == 'w' ? "women_1" : "279", name[0] == 'w' ? "women_2" : "men_2", "279", "men_3"})
        if (const auto it = scenes.find(other); it != scenes.end() && it->second.steps.speed) {
          s.steps = it->second.steps;
          break;
        }
}
inline const char *const kSceneFiles[] = {"279", "men_2", "men_3", "men_4", "men_5", "men_6", "women_1", "women_2", "women_3",
                                          "women_4", "100", "101", "102", "103", "161", "324", "334", "337", "343"};
constexpr int kMen = 6, kWomen = 4;
inline const Scene *SceneOf(const Scenes &scenes, const Bytes &evp, int entrance, std::string *name = nullptr) {
  d::Evp script;
  if (scenes.empty() || !d::ParseEvp(evp, script) || script.objs.empty())
    return nullptr;
  int who = int(script.objs[0].model / 100);
  if (entrance >= 600 && who != 174) {  // (the champions': these are somebody's, the others anybody's, in Orton's or Big Show's body)
    bool his = false;
    for (int n : {600, 601, 602, 604, 606, 607, 609, 616, 617, 618})
      his |= entrance == n;
    if (!his)
      who = 104;
  }
  bool woman = false;
  for (int n : {164, 174, 182, 224, 228, 290, 291, 292})
    woman |= who == n;
  const int spread = who == 104 || who == 174 ? entrance : who;
  std::vector<std::string> ask{std::to_string(who)};
  if (woman)
    ask.push_back("women_" + std::to_string(1 + spread % kWomen));
  else if (const int i = (spread + 3) % kMen)  // (0: "279", Sheamus's, the first one seen in the game)
    ask.push_back("men_" + std::to_string(1 + i));
  ask.push_back(std::to_string(kNumber));
  for (const auto &a : ask)
    if (const auto it = scenes.find(a); it != scenes.end()) {
      if (name)
        *name = a;
      return &it->second;
    }
  return nullptr;
}

// A belt worn or held: how a segment's first frame ties it to him (161 a bone, 166 and 167 his body's; 161's 5 and 9 are the
// left and the right shoulder).
inline bool Tied(const std::vector<d::Ev> &events, int &shoulder) {
  bool tied = false, seen = true;
  shoulder = 0;
  for (const auto &e : events)
    if (e.frame == 0)
      for (const auto &c : e.cmds) {
        tied |= c.id == 161 || c.id == 166 || c.id == 167;
        if (c.id == 161 && !c.data.empty())
          shoulder = c.data[0] == 5 ? 1 : c.data[0] == 9 ? 2 : 0;
        seen = c.id == 148 ? true : c.id == 149 ? false : seen;
      }
  if (!seen)
    shoulder = 0;
  return tied;
}
// Commands that set how a thing stands until the next one: shown / hidden, and how it is tied.
inline bool Sets(int id) { return id == 148 || id == 149 || id == 161 || id == 166 || id == 167 || id == 179 || id == 180; }

// The entrance's script and tracks (unpacked) -> the same with the scene. False, `why` said, when they aren't as expected
// (a mod's own entrance under that number): it is then played as it is.
inline bool Make(const Bytes &evp, const Bytes &evz, Bytes &evp_out, Bytes &evz_out, std::string &why,
                 const Scene *scene = nullptr) {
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
  std::map<int, d::Raw> own;
  std::map<int, Block *> way;
  for (auto &b : blocks) {
    const int segment = atoi(b.Name().substr(0, 4).c_str());
    if (b.Name().substr(4) != "0000")
      return why = "a block of the superstar's not as expected", false;
    if (!Parse(b.data, own[segment], ctx, why))
      return false;
    lasts[segment] = Last(own[segment]), way[segment] = &b;
  }
  for (int s : kSegments)
    if (!lasts.count(s))
      return why = "a segment missing", false;
  const bool filmed = scene && *scene;
  if (!filmed && lasts.size() != std::size(kSegments))
    return why = "more segments than expected", false;
  // Where the scene goes: segment 15, up to his own way from `join` on. The champions' entrances (600 and up) have segments
  // more; when 15 still ends on the ground and 16 takes him up, the scene is cut in two at its first change of camera.
  struct Step {
    int segment;
    const Scene *scene;
    int start, join;
    bool tail;
    d::Raw made;
  };
  std::vector<Step> steps;
  Scene half[2];
  std::list<Scene> walks;
  Quarter quarter;  // (from the last step's scene's end on)
  const auto height = [&](int s) {
    std::vector<At> p;
    for (const auto &t : own[s].tracks)
      if (t.hash == yanm::NameHash("Bip"))
        Places(t, 0, p);
    return p.empty() ? 1000.0 : p.back().v[1];
  };
  if (filmed && height(15) >= 40 && lasts.count(16) && height(16) < 40) {
    const auto cuts = Cuts(*scene);
    if (cuts.empty())
      return why = "a scene in one shot", false;
    half[0] = Part(*scene, 0, cuts[0]), half[1] = Part(*scene, cuts[0], scene->frames);
    steps.push_back({15, &half[0], half[0].frames, lasts[15], false, {}});
    steps.push_back({16, &half[1], half[1].frames, 0, true, {}});
  } else {
    steps.push_back({15, scene, Ropes(scene), Ropes(scene), true, {}});
  }
  const auto step_of = [&](const std::string &name) -> Step * {
    for (auto &s : steps)
      if (atoi(name.substr(0, 4).c_str()) == s.segment)
        return &s;
    return nullptr;
  };
  std::vector<At> root;
  if (!filmed) {  // (his own walk, cut for Sheamus's segments)
    if (lasts[15] <= kRopes + 60 || lasts[10] < 593)
      return why = "its segments aren't Sheamus's", false;
    if (!Body(own[10], own[15], steps[0].made, root, why))
      return false;
  } else {
    // The others' tracks of that segment go with his: the ropes, the things he has, the lights. Somebody with them comes
    // into sight after the scene.
    struct Other {
      svrfmt::PachEntry *rec;
      const d::EvpObj *obj;
      Bytes head;
      std::vector<Block> blocks;
      std::vector<d::Raw> raws;
    };
    std::vector<Other> others;
    for (const auto &o : script.objs)
      for (auto &r : recs) {
        if (r.id != o.idx || &r == body || &r == camera)
          continue;
        Other x{&r, &o, {}, {}, {}};
        if (!Open(svrfmt::Unpack(r.data), x.head, x.blocks))
          continue;  // (kept as it is)
        bool in = false;
        for (auto &b : x.blocks) {
          x.raws.emplace_back();
          if (!step_of(b.Name()))
            continue;
          if (!Parse(b.data, x.raws.back(), ctx, why))
            return false;
          in = true;
        }
        if (in)
          others.push_back(std::move(x));
      }
    // The side he gets into the ring by: where he is for the last time out of the ropes, after `join` or before it.
    const auto side_of = [&](const Step &step, d::V3 &edge) {
      std::vector<d::V3> way_;
      size_t from = 0;
      for (const auto &[s, raw] : own) {
        if (s < step.segment)
          continue;
        std::vector<At> p;
        for (const auto &t : raw.tracks)
          if (t.hash == yanm::NameHash("Bip"))
            Places(t, 0, p);
        if (s == step.segment)
          from = way_.size() + size_t(step.join);
        for (int f = 0; f <= lasts[s] && !p.empty(); ++f)
          way_.push_back(Value(d::kPos16, p, f));
      }
      if (from >= way_.size())
        return 0;
      const auto in = [&](size_t i) { return std::fabs(way_[i][0]) < 285 && std::fabs(way_[i][2]) < 285; };
      size_t i = from;
      if (in(i))
        while (i > 0 && in(i))
          --i;
      else
        while (i + 1 < way_.size() && !in(i + 1))
          ++i;
      const auto v = way_[i];
      edge = in(from) ? v : way_[from];
      return std::fabs(v[0]) >= std::fabs(v[2]) ? (v[0] > 0 ? 1 : 3) : v[2] > 0 ? 0 : 2;
    };
    for (auto &step : steps) {
      // The champions': a belt on a shoulder stays there, with the arm on it, as at the segment's start (the scene's arm, with
      // the belt as it is later and his hand still pulled to it by 289, went through his chest: the user, 2027-01-01).
      // 289 pulls a hand (1 left, 2 right) to a point of the belt, 290 lets go.
      std::set<uint32_t> arms;
      const auto hold = [&](int side) {
        for (const char *b : {"Clavicle", "UpperArm", "Forearm", "Hand", "Finger0", "Finger01", "Finger02", "Finger1", "Finger11",
                              "Finger12", "Finger2", "Finger21", "Finger22", "Finger3", "Finger31", "Finger32", "Finger4",
                              "Finger41", "Finger42"})
          arms.insert(yanm::NameHash((std::string(side == 1 ? "Bip L " : "Bip R ") + b).c_str()));
      };
      for (const auto &x : others)
        for (const auto &b : x.blocks)
          if (int side = 0; x.obj->t0 == 0x100 && step_of(b.Name()) == &step && Tied(Events(b.data), side) && side)
            hold(side);
      for (const auto &e : Events(way[step.segment]->data))
        for (const auto &c : e.cmds)
          if (e.frame <= 2 && c.id == 289 && !c.data.empty() && (c.data[0] == 1 || c.data[0] == 2))
            hold(c.data[0]);
      std::vector<const d::Raw *> ropes;
      for (const auto &x : others)
        if (x.obj->t0 == 1)
          for (size_t i = 0; i < x.raws.size(); ++i)
            if (step_of(x.blocks[i].Name()) == &step)
              ropes.push_back(&x.raws[i]);
      const auto &his = own[step.segment];
      if (step.tail)
        step.join = JoinFrame(his, ropes);
      if (step.tail) {
        d::V3 edge{0, 0, 0};
        quarter.k = side_of(step, edge);
        edge = quarter.Place(edge);
        const d::V3 to{std::max(-250.0, std::min(250.0, edge[0])), step.scene->root.back()[1], std::max(335.0, std::min(360.0, edge[2]))};
        walks.emplace_back();
        if (Walk(*step.scene, to, walks.back()))
          step.scene = &walks.back(), step.start = walks.back().frames;
      }
      if (step.join < 1 || !Join(step.scene, step.start, his, step.join, step.tail, false, step.made, why, arms))
        return why = why.empty() ? "he has no way" : why, false;
    }
    for (auto &x : others) {
      bool changed = false;
      const bool person = x.obj->t0 == 0x1000000;
      for (size_t i = 0; i < x.blocks.size(); ++i) {
        const Step *step = step_of(x.blocks[i].Name());
        if (!step || x.raws[i].tracks.empty())
          continue;
        const int join = step->join, start = step->start;
        if (step->tail && !person && Last(x.raws[i]) <= join && x.obj->t0 != 1)  // (still, or over before: as it is)
          continue;
        bool same = false, away = person;
        for (const auto &t : x.raws[i].tracks) {
          std::vector<At> p;
          if (t.hash == yanm::NameHash("Bip"))
            same = !person;
          else if (x.obj->t0 == 0x100 && t.hash == yanm::NameHash("base") && Places(t, 0, p))
            away |= std::hypot(p[0].v[0], p[0].v[2]) > 100;
        }
        int shoulder = 0;
        const bool tied = x.obj->t0 == 0x100 && Tied(Events(x.blocks[i].data), shoulder);
        d::Raw now;
        if (!Join(same ? step->scene : nullptr, start, x.raws[i], join, step->tail, away, now, why, {}, tied))
          return false;
        // What he holds stays as at the segment's start, and is as at `join` after the scene: which of two belts is seen
        // (148 shown, 149 hidden) and how it is attached (the others of these). A thing not tied to him at the start is as
        // at `join` at once.
        std::vector<d::Ev> events;
        d::Ev first{tied ? start : 0, {}};
        for (auto &e : Events(x.blocks[i].data)) {
          if (tied && e.frame == 0) {
            events.push_back(e);
            continue;
          }
          if (x.obj->t0 == 0x100 && e.frame < join) {
            std::vector<d::Cmd> rest;
            for (auto &c : e.cmds) {
              const bool seen = c.id == 148 || c.id == 149;
              if (!Sets(c.id)) {
                rest.push_back(c);
                continue;
              }
              if (seen)
                first.cmds.erase(std::remove_if(first.cmds.begin(), first.cmds.end(), [](const d::Cmd &p) {
                                   return p.id == 148 || p.id == 149;
                                 }), first.cmds.end());
              first.cmds.push_back(c);
            }
            if (e.frame == 0) {
              rest.insert(rest.end(), first.cmds.begin(), first.cmds.end());
              first.cmds = rest;
              continue;
            }
            e.cmds = rest;
            if (rest.empty())
              continue;
          }
          e.frame = e.frame >= join ? e.frame + start - join : std::min(e.frame, start - 1);
          events.push_back(e);
        }
        if (!first.cmds.empty() && step->tail)
          events.insert(std::find_if(events.begin(), events.end(), [&](const d::Ev &e) { return e.frame >= first.frame; }), first);
        x.blocks[i].data = Data(now, events, ctx);
        changed = true;
      }
      if (changed)
        x.rec->data = Close(x.head, x.blocks);
    }
    for (const auto &step : steps)
      lasts[step.segment] += step.start - step.join;
  }
  for (const auto &step : steps) {
    // Its sounds and blinks (1, 4, 215) stay; its faces and hands are for the gestures replaced: only the hands' last ones
    // before the ropes, there.
    const int start = step.start, join = step.join;
    std::vector<d::Ev> keep;
    d::Ev hands{start, {}};
    std::map<int, d::Cmd> pulled;  // (a hand -> its last 289 or 290 before `join`, set there at once)
    for (auto &e : Events(way[step.segment]->data)) {
      if (e.frame > 2 && e.frame < join)
        for (const auto &c : e.cmds)
          if ((c.id == 289 && c.data.size() > 8) || (c.id == 290 && c.data.size() > 1))
            pulled[c.data[0]] = c, pulled[c.data[0]].data[c.id == 289 ? 8 : 1] = 0;
      if (e.frame >= join)
        e.frame += start - join;
      else if (e.frame >= start)  // (his way was longer: the end of it isn't seen, only its hands kept)
        e.frame = start - 1, e.cmds.erase(std::remove_if(e.cmds.begin(), e.cmds.end(), [](const d::Cmd &c) {
                                            return c.id == 1 || c.id == 4 || c.id == 215;
                                          }), e.cmds.end());
      if (e.frame > 0 && e.frame < start) {
        std::vector<d::Cmd> cmds, h;
        for (auto &c : e.cmds)
          (c.id == 1 || c.id == 4 || c.id == 215 || c.id == 212 || (c.id == 289 && e.frame <= 2) ? cmds : h).push_back(c);
        h.erase(std::remove_if(h.begin(), h.end(), [](const d::Cmd &c) { return c.id != 51 && c.id != 52; }), h.end());
        if (!h.empty())
          hands.cmds = h;
        if (cmds.empty())
          continue;
        e.cmds = cmds;
      } else if (e.frame >= start) {
        if (step.tail)
          for (const auto &[hand, c] : pulled)
            hands.cmds.push_back(c);
        pulled.clear();
        if (!hands.cmds.empty())
          keep.push_back(hands), hands.cmds.clear();
      }
      keep.push_back(e);
    }
    if (step.tail && !pulled.empty()) {  // (nothing after: still to do)
      for (const auto &[hand, c] : pulled)
        hands.cmds.push_back(c);
      keep.push_back(hands);
    }
    way[step.segment]->data = Data(step.made, keep, ctx);
  }
  body->data = Close(head, blocks);

  if (!Open(svrfmt::Unpack(camera->data), head, blocks))
    return why = "the camera's record can't be read", false;
  const auto shots = filmed ? std::vector<Shot>{} : Shots(root);
  int cameras = 0;
  for (auto &b : blocks) {
    const Step *step = step_of(b.Name());
    if (!step)
      continue;
    const int start = step->start, join = step->join;
    std::vector<int> cuts = filmed ? Cuts(*step->scene) : std::vector<int>{kClose, kDoor};
    if (step->tail)
      cuts.push_back(start);
    d::Raw raw, cam;
    if (!Parse(b.data, raw, ctx, why) || !Camera(shots, step->scene, raw, join, step->tail, cam, why))
      return false;
    std::vector<d::Ev> keep;
    const auto cut_all = [&] {  // (a cut's own commands, as the block's first ones: 200 and 194)
      for (int cut : cuts) {
        d::Ev c{cut, {}};
        for (const auto &x : keep[0].cmds)
          if (x.id == 200 || x.id == 194)
            c.cmds.push_back(x);
        if (!c.cmds.empty())
          keep.push_back(c);
      }
    };
    for (auto &e : Events(b.data)) {
      if (e.frame > 0)
        e.frame = e.frame > join ? e.frame + start - join : 1;  // (1: not kept)
      if (e.frame > 0 && keep.size() == 1)
        cut_all();
      if (e.frame == 0 || e.frame > start)
        keep.push_back(e);
    }
    if (keep.size() == 1)
      cut_all();
    b.data = Data(cam, keep, ctx);
    ++cameras;
  }
  if (!cameras)
    return why = "no camera for the way to the ring", false;
  camera->data = Close(head, blocks);

  if (!Open(svrfmt::Unpack(title->data), head, blocks) || blocks.empty())
    return why = "a prop's record can't be read", false;
  const Bytes entry = blocks[0].entry;
  const svrfmt::PachEntry like = *title;
  const d::EvpObj first = script.objs[0];
  const auto add = [&](uint32_t model, const auto &still) {
    blocks.clear();
    for (const auto &[s, last] : lasts) {
      Block b;
      b.entry = entry;
      char name[12];
      snprintf(name, sizeof(name), "%04d0000", s);
      std::memcpy(&b.entry[4], name, 8);
      b.data = Data(still(last), {}, ctx);
      blocks.push_back(std::move(b));
    }
    svrfmt::PachEntry rec = like;
    rec.id = next;
    // (its name, "250NN" for object NN: the game finds an object's animation by it. Left as the copied prop's, it was not
    // found, and the cage stayed as modelled, its door closed and 1.20 m too high: the user's video, 2026-12-29)
    char number[8] = {};
    snprintf(number, sizeof(number), "%d", 25000 + int(next));
    std::memcpy(&head[0x4c], number, sizeof(number));
    rec.data = Close(head, blocks);
    recs.push_back(std::move(rec));

    d::EvpObj o = first;
    o.idx = next, o.model = model, o.t0 = 0x100, o.t1 = 0, o.w4 = 0xffffffff, o.w5 = 0;
    for (auto &slot : o.slots)
      slot.assign(212, 0);
    for (const auto &[s, last] : lasts) {
      if (size_t(s) >= o.slots.size())
        return why = "a segment's slot missing", false;
      auto &slot = o.slots[size_t(s)];
      slot[1] = uint8_t(s), slot[2] = 1;
      svrfmt::PutBe32(&slot[4], 25000 + next);
      svrfmt::PutBe32(&slot[8], uint32_t(s));
      svrfmt::PutBe32(&slot[208], 0x270f0000);
    }
    script.objs.push_back(std::move(o));
    ++next;
    return true;
  };
  if (filmed && quarter.k) {
    // His body's way first: the cameras look at him. Then everything in the ring, in that segment and the next ones.
    const Step &end = steps.back();
    std::map<int, std::vector<At>> man;
    const auto spin = [&](svrfmt::PachEntry &rec, const d::EvpObj &o) {
      Bytes h;
      std::vector<Block> all;
      if (!Open(svrfmt::Unpack(rec.data), h, all))
        return true;
      const bool rope = o.t0 == 1 || o.t1 == 0x1000000, person = o.t0 == 0x1000000, cam = o.t0 == 0x10000;
      if (!rope && !person && !cam && o.t0 != 0x100)
        return true;
      bool changed = false;
      for (auto &b : all) {
        const int segment = atoi(b.Name().substr(0, 4).c_str());
        if (segment < end.segment)
          continue;
        const int from = segment == end.segment && (&rec == body || cam) ? end.start : 0;
        d::Raw raw;
        if (!Parse(b.data, raw, ctx, why))
          return false;
        const auto events = Events(b.data);
        if (cam) {
          if (!SpinCamera(raw, quarter, from, man[segment]))
            return why = "a camera that can't be turned", false;
        } else {
          if (!person && !rope) {  // (a thing free of him, near the ring: the others follow him, or stay by the stage)
            int shoulder = 0;
            bool free = false;
            for (const auto &e : events)
              for (const auto &c : e.cmds)
                free |= e.frame == 0 && c.id == 179;
            if (!free || Tied(events, shoulder))
              continue;
          }
          const uint32_t root_ = yanm::NameHash(person ? "Bip" : "base");
          for (auto &t : raw.tracks)
            if (t.hash == root_) {
              std::vector<At> p;
              if (!Places(t, 0, p))
                continue;
              if (&rec != body && !rope && std::hypot(p.back().v[0], p.back().v[2]) > 800)
                continue;
              if (!Spin(t, quarter, from))
                return why = "a way that can't be turned", false;
              if (&rec == body)
                p.clear(), Places(t, 0, p), man[segment] = p;
            }
        }
        b.data = Data(raw, events, ctx);
        changed = true;
      }
      if (changed)
        rec.data = Close(h, all);
      return true;
    };
    for (int pass = 0; pass < 2; ++pass)
      for (const auto &o : script.objs)
        for (auto &r : recs)
          if (r.id == o.idx && (&r == body) == (pass == 0) && !spin(r, o))
            return false;
  }
  if (filmed)
    for (auto &o : script.objs)
      if (o.t0 == 1 || o.t1 == 0x1000000)
        for (size_t s = 0; s < o.slots.size(); ++s)
          if (int(s) >= steps.back().segment && o.slots[s].size() >= 208 && o.slots[s][2]) {
            const auto &end = steps.back();
            SpinSlot(o.slots[s], quarter, int(s) == end.segment ? end.join : 0, int(s) == end.segment ? end.start - end.join : 0);
          }
  if (!add(kCage, [](int last) { return Cage(last); }))
    return false;
  if (filmed)
    for (const auto &stair : kStairs)
      if (!add(kStep, [&](int last) { return StairRaw(stair, last); }))
        return false;
  if (!ctx.ok)
    return why = "a value out of its field", false;
  evp_out = d::BuildEvp(script);
  evz_out = svrfmt::PachWrite(recs);
  return true;
}
}  // namespace chamber_door
