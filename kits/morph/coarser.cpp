// A morph model thinned by folding edges (coarser.hpp).
//
// ge:summary The edge folds: planes summed at each point, the queue of folds, what forbids one
// ge:keywords coarser simplify edge-collapse quadric seam points wedges level-of-detail
// ge:skill morph
// ge:test tests/morph_coarser_test.cpp
#include "morph/coarser.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <queue>
#include <tuple>
#include <utility>
#include <vector>

namespace ge::morph {

namespace {

using P3 = std::array<double, 3>;
using Tri = std::array<uint32_t, 3>;

P3 minus(const P3& a, const P3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
double dot(const P3& a, const P3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
P3 cross(const P3& a, const P3& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

// Squared distances to planes, each times its weight, summed: with a plane as (n, d) and a place as
// (p, 1), the sum of the planes' own products, a row for each of the four.
class Planes {
 public:
  void add(const P3& n, double d, double w) {
    const std::array<double, 4> plane{n[0], n[1], n[2], d};
    for (size_t i = 0; i < 16; ++i) sums_[i] += w * plane[i / 4] * plane[i % 4];
  }
  void join(const Planes& o) {
    std::ranges::transform(sums_, o.sums_, sums_.begin(), std::plus<>{});
  }
  double at(const P3& p) const {
    const std::array<double, 4> place{p[0], p[1], p[2], 1};
    double off = 0;
    for (size_t i = 0; i < 16; ++i) off += sums_[i] * place[i / 4] * place[i % 4];
    return off;
  }

 private:
  std::array<double, 16> sums_{};
};

// The mesh while it folds. A POINT is a place, whatever number of the model's vertices stand on
// it (one for each side of a cut in the skin).
class Fold {
 public:
  explicit Fold(const Model& m) {
    const Frame& f = m.frames[0];
    std::map<std::array<float, 3>, uint32_t> at;
    point_of_.resize(m.vertex_count());
    for (uint32_t v = 0; v < m.vertex_count(); ++v) {
      const float* xyz = &f.positions[size_t(v) * 3];
      const std::array<float, 3> p{xyz[0], xyz[1], xyz[2]};
      const auto [it, made] = at.try_emplace(p, uint32_t(places_.size()));
      if (made) places_.push_back({p[0], p[1], p[2]}), stood_.push_back(v);
      point_of_[v] = it->second;
    }
    planes_.resize(places_.size());
    age_.resize(places_.size());
    around_.resize(places_.size());
    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
      const Tri t{m.indices[i], m.indices[i + 1], m.indices[i + 2]};
      if (point(t, 0) == point(t, 1) || point(t, 1) == point(t, 2) || point(t, 2) == point(t, 0))
        continue;
      for (size_t c = 0; c < 3; ++c) around_[point(t, c)].push_back(uint32_t(tris_.size()));
      tris_.push_back(t);
    }
    live_.assign(tris_.size(), true);
    left_ = tris_.size();
    lay_planes();
    for (uint32_t p = 0; p < places_.size(); ++p) queue_from(p);
  }

  // Folds until `most` triangles are left or no fold is allowed.
  void run(size_t most) {
    while (left_ > most && !queue_.empty()) {
      const Try t = queue_.top();
      queue_.pop();
      if (t.age != age_[t.from] + age_[t.to]) continue;  // the mesh there has changed since
      fold(t.from, t.to);
    }
  }

  std::vector<uint32_t> indices() const {
    std::vector<uint32_t> out;
    out.reserve(left_ * 3);
    for (size_t t = 0; t < tris_.size(); ++t)
      if (live_[t]) out.insert(out.end(), tris_[t].begin(), tris_[t].end());
    return out;
  }

  // The vertex of the model where `v` stands now: its own place until it was folded onto another.
  uint32_t stands_at(uint32_t v) const { return stood_[point_of_[v]]; }

 private:
  // A fold that slides the skin over the surface costs this share of what one that moved as much
  // of the surface as far would.
  static constexpr double kSlide = 0.25;

  struct Try {
    double off;
    uint32_t from, to, age;
    // The least first; the points' numbers settle a tie, so a model always folds alike.
    bool operator<(const Try& o) const {
      return std::tie(off, from, to) > std::tie(o.off, o.from, o.to);
    }
  };

  uint32_t point(const Tri& t, size_t corner) const { return point_of_[t[corner]]; }
  P3 facing(const Tri& t) const {
    const P3& a = places_[point(t, 0)];
    return cross(minus(places_[point(t, 1)], a), minus(places_[point(t, 2)], a));
  }

  // Each triangle's plane at its corners by its area; and along every rim, a plane standing on it,
  // so it keeps its course.
  void lay_planes() {
    std::map<std::pair<uint32_t, uint32_t>, int> sides;  // an edge, one way
    for (const Tri& t : tris_)
      for (size_t c = 0; c < 3; ++c) ++sides[{point(t, c), point(t, (c + 1) % 3)}];
    for (const Tri& t : tris_) {
      P3 n = facing(t);
      const double twice = std::sqrt(dot(n, n));
      if (twice <= 0) continue;
      for (double& x : n) x /= twice;
      const double d = -dot(n, places_[point(t, 0)]);
      for (size_t c = 0; c < 3; ++c) planes_[point(t, c)].add(n, d, twice);
      for (size_t c = 0; c < 3; ++c) {
        const uint32_t a = point(t, c), b = point(t, (c + 1) % 3);
        if (sides.contains({b, a})) continue;
        const P3 along = minus(places_[b], places_[a]);
        P3 out = cross(along, n);
        const double len2 = dot(along, along), len = std::sqrt(len2);
        if (len <= 0) continue;
        for (double& x : out) x /= len;
        const double off = -dot(out, places_[a]);
        planes_[a].add(out, off, len2);
        planes_[b].add(out, off, len2);
      }
    }
  }

  void prune(uint32_t p) {
    std::erase_if(around_[p], [&](uint32_t t) { return !live_[t]; });
  }
  std::vector<uint32_t> neighbours(uint32_t p) const {
    std::vector<uint32_t> out;
    for (const uint32_t t : around_[p]) {
      if (!live_[t]) continue;
      for (size_t c = 0; c < 3; ++c)
        if (point(tris_[t], c) != p) out.push_back(point(tris_[t], c));
    }
    std::ranges::sort(out);
    out.erase(std::ranges::unique(out).begin(), out.end());
    return out;
  }

  // What becomes of each vertex at `from`: the one at `to` it shares an edge with, so it stays on
  // its own side of a cut; itself, moved to `to` with its place in the skin, where there is none
  // or the skin's cut ends here.
  std::vector<std::pair<uint32_t, uint32_t>> becomes(uint32_t from, uint32_t to) const {
    std::vector<std::pair<uint32_t, uint32_t>> out;
    std::vector<uint32_t> here;
    for (const uint32_t t : around_[from]) {
      if (!live_[t]) continue;
      uint32_t mine = 0, other = 0;
      bool meets = false;
      for (size_t c = 0; c < 3; ++c) {
        if (point(tris_[t], c) == from) mine = tris_[t][c];
        if (point(tris_[t], c) == to) other = tris_[t][c], meets = true;
      }
      here.push_back(mine);
      if (!meets) continue;
      const auto had = std::ranges::find(out, mine, &std::pair<uint32_t, uint32_t>::first);
      if (had == out.end())
        out.emplace_back(mine, other);
      else if (had->second != other)
        had->second = mine;
    }
    for (const uint32_t v : here)
      if (std::ranges::find(out, v, &std::pair<uint32_t, uint32_t>::first) == out.end())
        out.emplace_back(v, v);
    return out;
  }

  // Whether the mesh stays a surface and no triangle turns over with `from` on `to`.
  bool sound(uint32_t from, uint32_t to) const {
    const std::vector<uint32_t> a = neighbours(from), b = neighbours(to);
    std::vector<uint32_t> both;
    std::ranges::set_intersection(a, b, std::back_inserter(both));
    size_t shared = 0;
    for (const uint32_t t : around_[from]) {
      if (!live_[t]) continue;
      const Tri& tri = tris_[t];
      if (point(tri, 0) == to || point(tri, 1) == to || point(tri, 2) == to) {
        ++shared;
        continue;
      }
      std::array<P3, 3> p;
      for (size_t c = 0; c < 3; ++c) p[c] = places_[point(tri, c) == from ? to : point(tri, c)];
      const P3 was = facing(tri), is = cross(minus(p[1], p[0]), minus(p[2], p[0]));
      const double turned = dot(was, is);
      // Past about 78 degrees it counts as turned over; a sliver has no facing left to keep.
      if (turned <= 0 || turned * turned < 0.04 * dot(was, was) * dot(is, is)) return false;
    }
    return both.size() == shared;
  }

  void queue_from(uint32_t from) {
    for (const uint32_t to : neighbours(from)) {
      if (!sound(from, to)) continue;
      Planes both = planes_[from];
      both.join(planes_[to]);
      const P3 way = minus(places_[to], places_[from]);
      const bool slides =
          std::ranges::any_of(becomes(from, to), [](const auto& b) { return b.first == b.second; });
      // On a flat part every fold is free: the short ones go first.
      queue_.push({both.at(places_[to]) + (slides ? kSlide : 1e-6) * dot(way, way) * dot(way, way),
                   from, to, age_[from] + age_[to]});
    }
  }

  void fold(uint32_t from, uint32_t to) {
    if (!sound(from, to)) return;
    const auto become = becomes(from, to);
    for (const uint32_t t : around_[from]) {
      if (!live_[t]) continue;
      Tri& tri = tris_[t];
      if (point(tri, 0) == to || point(tri, 1) == to || point(tri, 2) == to) {
        live_[t] = false;
        --left_;
        continue;
      }
      for (uint32_t& v : tri)
        for (const auto& [mine, other] : become)
          if (v == mine) {
            v = other;
            break;
          }
      around_[to].push_back(t);
    }
    for (const auto& [mine, other] : become)
      if (mine == other) point_of_[mine] = to;
    around_[from].clear();
    planes_[to].join(planes_[from]);
    prune(to);
    std::vector<uint32_t> near = neighbours(to);
    near.push_back(to);
    for (const uint32_t p : near) ++age_[p];
    for (const uint32_t p : near) queue_from(p);
    // A fold onto one of `near` from outside is as good as it was, but its age is out: ask again.
    std::vector<uint32_t> beyond;
    for (const uint32_t p : near)
      for (const uint32_t q : neighbours(p))
        if (std::ranges::find(near, q) == near.end()) beyond.push_back(q);
    std::ranges::sort(beyond);
    beyond.erase(std::ranges::unique(beyond).begin(), beyond.end());
    for (const uint32_t p : beyond) queue_from(p);
  }

  std::vector<P3> places_;
  std::vector<uint32_t> stood_;  // a vertex of the model that stands at each
  std::vector<uint32_t> point_of_;
  std::vector<Planes> planes_;
  std::vector<uint32_t> age_;  // counts the changes round a point
  std::vector<std::vector<uint32_t>> around_;
  std::vector<Tri> tris_;
  std::vector<bool> live_;
  size_t left_ = 0;
  std::priority_queue<Try> queue_;
};

}  // namespace

Model coarser(const Model& m, float share) {
  if (m.surfaces.size() > 1 || m.frames.empty() || m.indices.size() < 3) return m;
  Fold fold(m);
  fold.run(size_t(std::max(0.0, double(m.indices.size()) * double(share) / 3)));

  Model out = m;
  out.indices = fold.indices();
  // The vertices still used, in the model's order.
  constexpr uint32_t kGone = 0xffffffffu;
  std::vector<uint32_t> now(m.vertex_count(), kGone);
  for (const uint32_t v : out.indices) now[v] = 0;
  std::vector<uint32_t> kept;
  for (uint32_t v = 0; v < m.vertex_count(); ++v)
    if (now[v] != kGone) now[v] = uint32_t(kept.size()), kept.push_back(v);
  for (uint32_t& v : out.indices) v = now[v];
  // Each list the vertices have, `wide` values a vertex, down to the kept ones.
  const auto keep = [&](auto& list, size_t wide) {
    if (list.size() < size_t(m.vertex_count()) * wide) return;
    for (size_t k = 0; k < kept.size(); ++k)
      for (size_t c = 0; c < wide; ++c) list[k * wide + c] = list[size_t(kept[k]) * wide + c];
    list.resize(kept.size() * wide);
  };
  for (size_t n = 0; n < out.frames.size(); ++n) {
    Frame& f = out.frames[n];
    keep(f.packed_normals, 1);
    f.positions.clear();
    for (const uint32_t v : kept) {
      const float* at = &m.frames[n].positions[size_t(fold.stands_at(v)) * 3];
      f.positions.insert(f.positions.end(), at, at + 3);
    }
  }
  keep(out.source_vertex, 1);
  keep(out.st, 2);
  for (Surface& s : out.surfaces)
    s.vertex_count = uint32_t(kept.size()), s.index_count = uint32_t(out.indices.size());
  return out;
}

}  // namespace ge::morph
