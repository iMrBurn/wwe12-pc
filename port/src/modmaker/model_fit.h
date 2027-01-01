// WWE12-PC Mod Maker: a superstar's models made to fit the room the game unpacks them in (2027-01-01).
//
// The attire's stored size was the only one looked at (arena_edit's Fit). Stone Cold of WWE 2K19, 14,367 vertices, body
// of 1,351,848 bytes once unpacked, crashed the select screen: the game's model heaps hold 1,088 KB (18-23) and 1,152 KB
// (30-35), docs/etude_2k19_mod_maker.md. Here every imported or ported model over the room is made lighter, as little as
// needed: first its triangle strips written short (nothing lost), then vertices merged where it shows least over the
// whole body (fbx_star's quadric errors, one threshold for all its meshes), the face and the hands kept longest, the
// eyes and the seams between two meshes never touched. A model under the room keeps its bytes.
#pragma once

#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "fbx_star.h"
#include "port_svr.h"
#include "svrfmt/archive.h"
#include "svrfmt/jboy.h"

namespace model_fit {

using svrfmt::Bytes;

// The heaviest seen in game with the game's own heaps: body (Skip Sheffield, 1,053,352), hair (Darren Young, 635,996).
constexpr size_t kBodyRoom = 1053000, kHairRoom = 635000;

struct Result {
  size_t before = 0, after = 0;  // bytes unpacked
  int verts_before = 0, verts_after = 0;
  bool fits = true;
};

// Triangles -> one strip, neighbours after one another (svrfmt::TrianglesToStrip writes 6 indices for each triangle).
inline std::vector<uint16_t> ShortStrip(const std::vector<std::array<uint16_t, 3>> &tris) {
  std::map<std::pair<uint16_t, uint16_t>, std::vector<std::pair<int, uint16_t>>> by_edge;  // (directed edge: the third)
  for (int t = 0; t < int(tris.size()); ++t)
    for (int c = 0; c < 3; ++c)
      by_edge[{tris[size_t(t)][size_t(c)], tris[size_t(t)][size_t((c + 1) % 3)]}].push_back(
          {t, tris[size_t(t)][size_t((c + 2) % 3)]});
  std::vector<int> stamp(tris.size(), -1);  // (-2: written)
  int run = 0;
  auto grow = [&](int first, int turn, std::vector<uint16_t> &s, std::vector<int> &took) {
    const auto &t = tris[size_t(first)];
    s = {t[size_t(turn)], t[size_t((turn + 1) % 3)], t[size_t((turn + 2) % 3)]};
    took = {first};
    stamp[size_t(first)] = ++run;
    for (;;) {
      const size_t k = s.size() - 2;
      const auto e = k % 2 == 0 ? std::make_pair(s[k], s[k + 1]) : std::make_pair(s[k + 1], s[k]);
      const auto it = by_edge.find(e);
      if (it == by_edge.end())
        return;
      const auto next = std::find_if(it->second.begin(), it->second.end(), [&](const auto &n) {
        return stamp[size_t(n.first)] != -2 && stamp[size_t(n.first)] != run;
      });
      if (next == it->second.end())
        return;
      stamp[size_t(next->first)] = run;
      took.push_back(next->first);
      s.push_back(next->second);
    }
  };
  std::vector<uint16_t> out, s, best;
  std::vector<int> took, best_took;
  for (int t = 0; t < int(tris.size()); ++t) {
    if (stamp[size_t(t)] == -2)
      continue;
    best.clear();
    for (int turn = 0; turn < 3; ++turn) {
      grow(t, turn, s, took);
      if (s.size() > best.size())
        best = s, best_took = took;
    }
    for (int x : best_took)
      stamp[size_t(x)] = -2;
    if (!out.empty()) {
      out.push_back(out.back());
      out.push_back(best[0]);
      if (out.size() % 2 == 1)
        out.push_back(best[0]);
    }
    out.insert(out.end(), best.begin(), best.end());
  }
  return out;
}

namespace detail {

inline std::vector<std::array<uint16_t, 3>> Triangles(const svrfmt::Mesh &m) {
  std::vector<std::array<uint16_t, 3>> out;
  for (const auto &st : m.strips) {
    if (st.IsStrip()) {
      const auto t = svrfmt::StripToTriangles(st.indices);
      out.insert(out.end(), t.begin(), t.end());
    } else {
      for (size_t k = 0; k + 2 < st.indices.size(); k += 3)
        out.push_back({st.indices[k], st.indices[k + 1], st.indices[k + 2]});
    }
  }
  return out;
}

// The mesh with these triangles (of its own vertices), the vertices they use only.
inline void Keep(svrfmt::Mesh &m, const std::vector<std::array<uint16_t, 3>> &tris) {
  std::vector<int> to(m.verts.size(), -1), from;
  std::vector<std::array<uint16_t, 3>> out = tris;
  for (auto &t : out)
    for (auto &x : t) {
      if (to[x] < 0)
        to[x] = int(from.size()), from.push_back(x);
      x = uint16_t(to[x]);
    }
  auto pick = [&](auto &v) {
    if (v.empty())
      return;
    std::remove_reference_t<decltype(v)> w;
    w.reserve(from.size());
    for (int i : from)
      w.push_back(size_t(i) < v.size() ? v[size_t(i)] : v.back());
    v = std::move(w);
  };
  pick(m.verts);
  for (auto &layer : m.weights)
    pick(layer);
  pick(m.uvs);
  pick(m.tangents);
  svrfmt::Strip st;
  st.indices = ShortStrip(out);
  m.strips.assign(1, std::move(st));
}

}  // namespace detail

// A model (JBOY) brought under `room` bytes. False: not a model; r.fits tells if it got there.
inline bool Slim(Bytes &file, size_t room, Result &r) {
  r = {};
  svrfmt::Model in;
  if (!svrfmt::IsJboy(file) || !svrfmt::JboyRead(file, in, nullptr))
    return false;
  r.before = r.after = file.size();
  for (const auto &m : in.meshes)
    r.verts_before += int(m.verts.size());
  r.verts_after = r.verts_before;
  if (file.size() <= room)
    return true;
  const size_t n = in.meshes.size();
  std::vector<std::vector<std::array<uint16_t, 3>>> tris(n);
  svrfmt::Model base = in;
  for (size_t i = 0; i < n; ++i) {
    tris[i] = detail::Triangles(in.meshes[i]);
    if (!tris[i].empty())
      detail::Keep(base.meshes[i], tris[i]);
  }
  auto count = [](const svrfmt::Model &m) {
    int c = 0;
    for (const auto &x : m.meshes)
      c += int(x.verts.size());
    return c;
  };
  Bytes best = svrfmt::JboyWrite(base);
  int best_verts = count(base);
  if (best.size() > room) {
    // The face (the head's bone and those under it) and the hands.
    std::vector<bool> dear(in.nodes.size());
    for (size_t k = 0; k < in.nodes.size(); ++k)
      for (int p = int(k), deep = 0; p >= 0 && size_t(p) < in.nodes.size() && deep < 64; p = in.nodes[size_t(p)].parent, ++deep)
        for (const char *bone : {"atama", "l_te", "r_te"})
          if (in.nodes[size_t(p)].name == port_svr::MapBone(bone))
            dear[k] = true;
    using At = std::array<float, 3>;
    std::map<At, int> owner;  // a place two meshes share: a seam
    std::set<At> seams;
    for (size_t i = 0; i < n; ++i)
      for (const auto &v : base.meshes[i].verts) {
        const At at{v.pos[0], v.pos[1], v.pos[2]};
        const auto [it, fresh] = owner.emplace(at, int(i));
        if (!fresh && it->second != int(i))
          seams.insert(at);
      }
    std::vector<fbx_star::detail::OutMesh> whole(n);
    std::vector<std::vector<bool>> lock(n), pin(n);
    std::vector<double> each(n);
    for (size_t i = 0; i < n; ++i) {
      const auto &m = base.meshes[i];
      auto &o = whole[i];
      const size_t nv = m.verts.size();
      each[i] = 28.0 + 8.0 * double(std::max<size_t>(1, m.weights.size())) + 8.0 * !m.uvs.empty() + 12.0 * !m.tangents.empty() + 6.0;
      o.uv.resize(nv), o.w.resize(nv), lock[i].resize(nv), pin[i].resize(nv);
      for (size_t k = 0; k < nv; ++k) {
        const auto &v = m.verts[k];
        o.pos.push_back({v.pos[0], v.pos[1], v.pos[2]});
        o.nrm.push_back({v.normal[0], v.normal[1], v.normal[2]});
        o.w[k] = {{int(k), 1.0}};  // (which vertex it is: read back after)
        pin[i][k] = seams.count({v.pos[0], v.pos[1], v.pos[2]}) > 0;
        double hold = 0;
        for (const auto &layer : m.weights)
          if (k < layer.size() && layer[k].bones[0] < m.palette.size()) {
            const int node = m.palette[layer[k].bones[0]] - 1;
            if (node >= 0 && size_t(node) < dear.size() && dear[size_t(node)])
              hold += layer[k].weight;
          }
        lock[i][k] = hold >= 0.5;
      }
      for (const auto &t : detail::Triangles(m))
        o.tris.push_back({t[0], t[1], t[2]});
    }
    for (int loose = 0; loose < 2 && best.size() > room; ++loose) {  // (1: the seams too, when nothing else is enough)
      std::vector<std::vector<std::pair<double, int>>> curve(n);  // the error reached -> the vertices left
      std::vector<bool> leave(n);
      for (size_t i = 0; i < n; ++i) {
        leave[i] = base.meshes[i].shader == "yCh_Reflect" || whole[i].pos.size() < 60;  // (eyes; small pieces)
        if (leave[i])
          continue;
        auto copy = whole[i];
        auto l = lock[i];
        fbx_star::detail::Decimate(copy, 24, &l, loose ? nullptr : &pin[i], &curve[i]);
      }
      auto left = [&](size_t i, double error) {
        const auto it = std::upper_bound(curve[i].begin(), curve[i].end(), error, [](double e, const auto &c) { return e < c.first; });
        return it == curve[i].begin() ? int(whole[i].pos.size()) : std::prev(it)->second;
      };
      std::set<double> errors;
      for (const auto &c : curve)
        for (const auto &p : c)
          errors.insert(p.first);
      const std::vector<double> steps(errors.begin(), errors.end());
      if (steps.empty())
        continue;
      double vertex_bytes = 0;
      for (size_t i = 0; i < n; ++i)
        vertex_bytes += each[i] * double(whole[i].pos.size());
      const Bytes full = svrfmt::JboyWrite(base);
      double fixed = double(full.size()) - vertex_bytes, aim = double(room);
      for (int pass = 0; pass < 6; ++pass) {
        size_t lo = 0, hi = steps.size() - 1;  // the smallest error that gets under the aim
        while (lo < hi) {
          const size_t mid = (lo + hi) / 2;
          double bytes = fixed;
          for (size_t i = 0; i < n; ++i)
            bytes += each[i] * left(i, steps[mid]);
          if (bytes <= aim)
            hi = mid;
          else
            lo = mid + 1;
        }
        svrfmt::Model made = base;
        for (size_t i = 0; i < n; ++i) {
          const int keep = left(i, steps[lo]);
          if (leave[i] || keep >= int(whole[i].pos.size()))
            continue;
          auto copy = whole[i];
          auto l = lock[i];
          fbx_star::detail::Decimate(copy, std::max(24, keep), &l, loose ? nullptr : &pin[i]);
          std::vector<std::array<uint16_t, 3>> t;
          for (const auto &x : copy.tris)
            t.push_back({uint16_t(copy.w[size_t(x[0])][0].first), uint16_t(copy.w[size_t(x[1])][0].first),
                         uint16_t(copy.w[size_t(x[2])][0].first)});
          if (!t.empty())
            detail::Keep(made.meshes[i], t);
        }
        Bytes out = svrfmt::JboyWrite(made);
        const bool under = out.size() <= room;
        if (best.size() > room ? out.size() < best.size() : under && out.size() > best.size())
          best = out, best_verts = count(made);
        if ((under && double(out.size()) > double(room) * 0.995) || (lo + 1 == steps.size() && !under))
          break;
        aim += (double(room) * 0.998 - double(out.size()));
      }
    }
  }
  r.after = best.size(), r.verts_after = best_verts, r.fits = best.size() <= room;
  file = std::move(best);
  return true;
}

// An attire's body (0) and hair (10000) brought under the game's room. What it did, for the page; ok false: one of them
// can't get there.
inline std::string FitAttire(svrfmt::ArcNode &attire, bool fr, bool &ok) {
  ok = true;
  std::string note;
  if (!svrfmt::ArchiveExpand(attire))
    return note;
  for (auto &k : attire.kids) {
    if (k.id != 0 && k.id != 10000)
      continue;
    Bytes d = svrfmt::ArchiveData(k);
    Result r;
    if (!Slim(d, k.id == 0 ? kBodyRoom : kHairRoom, r) || r.after == r.before)
      continue;
    svrfmt::ArchiveReplace(k, d);
    const std::string what = k.id == 0 ? (fr ? "Corps" : "Body") : (fr ? "Cheveux" : "Hair");
    const std::string kb = std::to_string(r.before / 1024) + " -> " + std::to_string(r.after / 1024) + (fr ? " Ko" : " KB");
    note += (note.empty() ? "" : " ") + what;
    if (!r.fits) {
      ok = false;
      note += fr ? " trop lourds pour le jeu (" + kb + ") : il planterait. Choisissez un modèle plus simple."
                 : " too heavy for the game (" + kb + "): it would crash. Choose a simpler model.";
    } else if (r.verts_after < r.verts_before) {
      note += (fr ? " : allégé pour tenir dans la mémoire du jeu, " : ": made lighter to fit the game's memory, ") +
              std::to_string(r.verts_before) + " -> " + std::to_string(r.verts_after) + (fr ? " sommets (" : " vertices (") + kb + ").";
    } else {
      note += (fr ? " : mieux rangé pour tenir dans la mémoire du jeu, aucun détail perdu (" : ": packed better to fit the game's memory, no detail lost (") + kb + ").";
    }
  }
  return note;
}

// Every attire of a superstar's file (made elsewhere): its bytes changed only when one was over the room.
inline std::string FitFile(Bytes &pac, bool fr, bool &ok) {
  ok = true;
  svrfmt::Archive a;
  std::string note, why;
  if (!svrfmt::ArchiveOpen(pac, a, &why))
    return note;
  for (auto &k : a.root.kids) {
    if (k.group.rfind("EMD", 0) != 0)
      continue;
    bool fits = true;
    const std::string n = FitAttire(k, fr, fits);
    ok = ok && fits;
    if (!n.empty())
      note += (note.empty() ? "" : "\n") + k.name + " - " + n;
  }
  if (!note.empty()) {
    svrfmt::ArchiveTouch(a.root);
    pac = svrfmt::ArchiveSave(a);
  }
  return note;
}

}  // namespace model_fit
