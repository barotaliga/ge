// The tie, once a model:
//
// 1. Every vertex starts with the nearest bone, distances counted in that part's own thickness.
// 2. Each part's rigid motion is fitted through a spread of the creature's frames, and every
//    vertex moves to the part (its own, or one a joint or two away, or a neighbour's across an
//    edge) whose motion explains it best, with a little weight on being near and on agreeing with
//    its neighbours. A few rounds settle it.
// 3. The seams are the edges between two parts. The distance along the mesh from a seam, against
//    the limb's thickness there, gives each vertex its share of the turn beyond.
//
// ge:summary The skin's tie: vertices to parts by their motion, seams, joint bands, skinning
// ge:keywords ragdoll make_hide place_parts tie_skin carry_skin rigid-fit covariance quaternion
// ge:keywords weld seam geodesic band spherical blend flatten
// ge:skill assets
// ge:test tests/ragdoll_hide_test.cpp
#include "ragdoll/hide.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>

#include "ragdoll/press.hpp"
#include "ragdoll/turn.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::cross;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::sub;

constexpr double kLeap = 1.5;    // what a skin edge that leaps a joint costs a vertex
constexpr int32_t kLooks = 20;   // frames the motion is read from
constexpr double kTucked = 2.5;  // this much bigger in another frame: put away in this one
constexpr int32_t kRounds = 4;

struct Fitted {  // x -> turn(q, x) + t
  Quat q{0, 0, 0, 1};
  Vec3 t{0, 0, 0};
};

Vec3 moved(const Fitted& f, const Vec3& x) { return add(turn_vec(f.q, x), f.t); }

// The rigid motion that best takes points to points, gathered one weighted pair at a time.
struct RigidFit {
  double w = 0;
  Vec3 a{0, 0, 0}, b{0, 0, 0};
  std::array<std::array<double, 3>, 3> ab{};

  void pair(const Vec3& from, const Vec3& to, double weight) {
    w += weight;
    a = mad(a, from, weight);
    b = mad(b, to, weight);
    const std::array<double, 3> f{from.x, from.y, from.z}, g{to.x, to.y, to.z};
    for (size_t i = 0; i < 3; ++i)
      for (size_t k = 0; k < 3; ++k) ab[i][k] += weight * f[i] * g[k];
  }

  Fitted solve() const {
    Fitted r;
    if (w <= 0) return r;
    const Vec3 ma = mul(a, 1 / w), mb = mul(b, 1 / w);
    const std::array<double, 3> pa{ma.x, ma.y, ma.z}, pb{mb.x, mb.y, mb.z};
    std::array<std::array<double, 3>, 3> s = ab;
    for (size_t i = 0; i < 3; ++i)
      for (size_t k = 0; k < 3; ++k) s[i][k] -= w * pa[i] * pb[k];
    // How well a turn fits is a quadratic form of its quaternion; its top vector is the turn.
    // Squaring the matrix over and over leaves only that one.
    std::array<std::array<double, 4>, 4> m{{
        {s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[0][2] + s[2][0], s[1][2] - s[2][1]},
        {0, s[1][1] - s[0][0] - s[2][2], s[1][2] + s[2][1], s[2][0] - s[0][2]},
        {0, 0, s[2][2] - s[0][0] - s[1][1], s[0][1] - s[1][0]},
        {0, 0, 0, s[0][0] + s[1][1] + s[2][2]},
    }};
    double size = 0;
    for (size_t i = 0; i < 4; ++i)
      for (size_t k = i; k < 4; ++k) {
        m[k][i] = m[i][k];
        size = std::max(size, std::fabs(m[i][k]));
      }
    if (size > 1e-18) {
      for (size_t i = 0; i < 4; ++i) m[i][i] += 4 * size;  // the top is then also the largest
      for (int32_t round = 0; round < 12; ++round) {
        std::array<std::array<double, 4>, 4> n{};
        double top = 0;
        for (size_t i = 0; i < 4; ++i)
          for (size_t k = 0; k < 4; ++k) {
            for (size_t l = 0; l < 4; ++l) n[i][k] += m[i][l] * m[l][k];
            top = std::max(top, std::fabs(n[i][k]));
          }
        for (size_t i = 0; i < 4; ++i)
          for (size_t k = 0; k < 4; ++k) m[i][k] = n[i][k] / top;
      }
      size_t best = 0;
      for (size_t i = 1; i < 4; ++i)
        if (m[i][i] > m[best][best]) best = i;
      r.q = {m[0][best], m[1][best], m[2][best], m[3][best]};
      core::normalize(r.q);
    }
    r.t = sub(mb, turn_vec(r.q, ma));
    return r;
  }
};

double to_bone(const Vec3& p, const Part& b) {
  const Vec3 d = sub(b.to, b.from);
  const double l2 = dot(d, d);
  const double t = l2 > 0 ? std::clamp(dot(sub(p, b.from), d) / l2, 0.0, 1.0) : 0;
  return length(sub(p, mad(b.from, d, t)));
}

std::vector<uint32_t> weld_up(const MeshFrames& m, double height) {
  std::vector<uint32_t> weld(static_cast<size_t>(m.verts));
  std::map<std::tuple<int64_t, int64_t, int64_t, int64_t, int64_t, int64_t>, uint32_t> seen;
  const double grain = 1 / (1e-4 * height);
  const auto cell = [&](double v) { return static_cast<int64_t>(std::floor(v * grain + 0.5)); };
  const auto base = static_cast<size_t>(m.marked) * weld.size();
  const auto other = static_cast<size_t>(m.frames / 2) * weld.size();
  for (size_t v = 0; v < weld.size(); ++v) {
    const Vec3 &p = m.at[base + v], &q = m.at[other + v];
    weld[v] = seen.try_emplace({cell(p.x), cell(p.y), cell(p.z), cell(q.x), cell(q.y), cell(q.z)},
                               static_cast<uint32_t>(v))
                  .first->second;
  }
  return weld;
}

std::vector<std::vector<uint32_t>> neighbours(const MeshFrames& m,
                                              const std::vector<uint32_t>& weld) {
  std::vector<std::vector<uint32_t>> near(weld.size());
  const auto link = [&](uint32_t a, uint32_t b) {
    if (a == b) return;
    if (std::find(near[a].begin(), near[a].end(), b) == near[a].end()) near[a].push_back(b);
    if (std::find(near[b].begin(), near[b].end(), a) == near[b].end()) near[b].push_back(a);
  };
  for (size_t t = 0; t + 2 < m.tris.size(); t += 3) {
    const uint32_t a = weld[m.tris[t]], b = weld[m.tris[t + 1]], c = weld[m.tris[t + 2]];
    link(a, b);
    link(b, c);
    link(c, a);
  }
  return near;
}

// How far from its bone a part's skin lies, as a guess before the skin is known.
double thickness(const Skeleton& s, size_t i) {
  const Part& p = s.part[i];
  if (p.thick > 0) return p.thick;
  const double bone = length(sub(p.to, p.from));
  switch (p.kind) {
    case PartKind::chest:
      return 0.10 * s.height;
    case PartKind::pelvis:
    case PartKind::belly:
    case PartKind::body:
      return 0.09 * s.height;
    case PartKind::head:
      return 0.07 * s.height;
    case PartKind::thigh:
      return 0.055 * s.height;
    case PartKind::gear:
      return 0.06 * s.height;
    default:
      return std::clamp(0.3 * bone, 0.02 * s.height, 0.05 * s.height);
  }
}

// The mesh as the pieces that hang together by their triangles.
struct Pieces {
  std::vector<int32_t> of;  // each vertex's piece
  int32_t count = 0;
};

Pieces pieces_of(const std::vector<std::vector<uint32_t>>& near,
                 const std::vector<uint32_t>& weld) {
  Pieces p;
  p.of.assign(weld.size(), -1);
  std::vector<uint32_t> stack;
  for (uint32_t v = 0; v < weld.size(); ++v) {
    if (weld[v] != v || p.of[v] >= 0) continue;
    stack.push_back(v);
    p.of[v] = p.count;
    while (!stack.empty()) {
      const uint32_t u = stack.back();
      stack.pop_back();
      for (const uint32_t w : near[u])
        if (p.of[w] < 0) p.of[w] = p.count, stack.push_back(w);
    }
    ++p.count;
  }
  for (uint32_t v = 0; v < weld.size(); ++v) p.of[v] = p.of[weld[v]];
  return p;
}

// Gear is a piece of the mesh by itself when it can be: those that lie along its marked bone.
// `apart`: the gear that was found so, which takes no other skin.
void take_gear(const Skeleton& s, std::span<const Vec3> at, const Pieces& pieces,
               const std::vector<uint32_t>& weld, std::vector<uint8_t>& owner,
               std::vector<bool>& fixed, std::array<bool, kMostParts>& apart) {
  if (pieces.count < 2) return;
  const std::vector<int32_t>& piece = pieces.of;
  // A piece belongs to what most of it is nearest to, for how thick that is.
  std::vector<std::array<int32_t, kMostParts>> votes(static_cast<size_t>(pieces.count));
  std::vector<int32_t> count(static_cast<size_t>(pieces.count), 0);
  for (uint32_t v = 0; v < weld.size(); ++v) {
    if (weld[v] != v) continue;
    double least = 1e300;
    size_t best = 0;
    for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) {
      const double d = to_bone(at[v], s.part[i]) / thickness(s, i);
      if (d < least) least = d, best = i;
    }
    ++votes[static_cast<size_t>(piece[v])][best];
    ++count[static_cast<size_t>(piece[v])];
  }
  // The marks may say it outright: the piece with its middle nearest a given point.
  // Gear named so may own more besides, where it runs into a hand or an arm.
  std::vector<int32_t> whose(static_cast<size_t>(pieces.count), -1);
  for (size_t k = 0; k < whose.size(); ++k)
    for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i)
      if (s.part[i].tissue == Tissue::gear && 2 * votes[k][i] > count[k])
        whose[k] = static_cast<int32_t>(i);
  std::vector<Vec3> middle(whose.size(), Vec3{0, 0, 0});
  for (uint32_t v = 0; v < weld.size(); ++v) {
    const auto k = static_cast<size_t>(piece[v]);
    if (weld[v] == v) middle[k] = mad(middle[k], at[v], 1.0 / count[k]);
  }
  for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) {
    for (const Vec3& p : s.part[i].pieces) {
      size_t best = 0;
      for (size_t k = 1; k < whose.size(); ++k)
        if (length(sub(middle[k], p)) < length(sub(middle[best], p))) best = k;
      whose[best] = static_cast<int32_t>(i);
    }
  }
  for (uint32_t v = 0; v < weld.size(); ++v) {
    const int32_t i = whose[static_cast<size_t>(piece[weld[v]])];
    if (i < 0) continue;
    owner[v] = static_cast<uint8_t>(i), fixed[v] = true;
    const Part& p = s.part[static_cast<size_t>(i)];
    if (p.tissue == Tissue::gear && p.pieces.empty()) apart[static_cast<size_t>(i)] = true;
  }
}

// Joints between two parts, for "a joint or two away".
int32_t steps_apart(const Skeleton& s, int32_t a, int32_t b) {
  std::array<int32_t, kMostParts> d{};
  d.fill(-1);
  int32_t k = 0;
  for (int32_t i = a; i >= 0; i = s.part[static_cast<size_t>(i)].parent)
    d[static_cast<size_t>(i)] = k++;
  k = 0;
  for (int32_t i = b; i >= 0; i = s.part[static_cast<size_t>(i)].parent, ++k)
    if (d[static_cast<size_t>(i)] >= 0) return k + d[static_cast<size_t>(i)];
  return 99;
}

// The joint a part bends round on its way toward `to`: its own, or the child's that leads there.
int32_t joint_toward(const Skeleton& s, int32_t from, int32_t to) {
  for (int32_t i = to; i >= 0; i = s.part[static_cast<size_t>(i)].parent)
    if (s.part[static_cast<size_t>(i)].parent == from) return i;
  return from;
}

struct Tying {
  const Skeleton& s;
  const MeshFrames& m;
  Hide& h;
  std::vector<std::vector<uint32_t>> near;
  Pieces pieces;
  std::vector<bool> fixed;
  std::vector<int32_t> looks;
  std::vector<std::array<Fitted, kMostParts>> moves;  // a frame looked at, a part
  std::array<bool, kMostParts> known{};
  std::array<bool, kMostParts> apart{};

  size_t verts() const { return static_cast<size_t>(m.verts); }
  const Vec3& in(size_t look, size_t v) const {
    return m.at[static_cast<size_t>(looks[look]) * verts() + v];
  }

  // A piece folded up small in the marked pose is put away there: a second weapon a figure holds
  // in other frames, tucked inside its chest in this one. It says nothing about the part it hides
  // in. `shown`: the look it is biggest in, or -1 for a piece that is always out.
  std::vector<int32_t> shown;

  void find_tucked() {
    const auto n = static_cast<size_t>(pieces.count);
    shown.assign(n, -1);
    if (n < 2) return;
    const auto sizes = [&](const auto& at) {
      std::vector<Vec3> lo(n, Vec3{1e30, 1e30, 1e30}), hi(n, Vec3{-1e30, -1e30, -1e30});
      for (size_t v = 0; v < verts(); ++v) {
        const auto k = static_cast<size_t>(pieces.of[v]);
        const Vec3& p = at(v);
        lo[k] = {std::min(lo[k].x, p.x), std::min(lo[k].y, p.y), std::min(lo[k].z, p.z)};
        hi[k] = {std::max(hi[k].x, p.x), std::max(hi[k].y, p.y), std::max(hi[k].z, p.z)};
      }
      std::vector<double> size(n);
      for (size_t k = 0; k < n; ++k) size[k] = length(sub(hi[k], lo[k]));
      return size;
    };
    const std::vector<double> here = sizes([&](size_t v) -> const Vec3& { return h.marked[v]; });
    std::vector<double> most(n, 0);
    for (size_t l = 0; l < looks.size(); ++l) {
      const std::vector<double> there = sizes([&](size_t v) -> const Vec3& { return in(l, v); });
      for (size_t k = 0; k < n; ++k)
        if (there[k] > most[k]) {
          most[k] = there[k];
          if (there[k] > kTucked * here[k]) shown[k] = static_cast<int32_t>(l);
        }
    }
    for (size_t v = 0; v < verts(); ++v)
      if (const int32_t k = pieces.of[v]; shown[static_cast<size_t>(k)] >= 0)
        h.tucked[v] = static_cast<uint8_t>(std::min(k + 1, 255)), fixed[v] = true;
  }

  // What is put away belongs to the part it is on where it is out.
  void place_tucked() {
    for (size_t k = 0; k < shown.size(); ++k) {
      if (shown[k] < 0) continue;
      const auto l = static_cast<size_t>(shown[k]);
      double least = 1e300;
      size_t best = 0;
      for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) {
        if (!known[i] || s.part[i].tissue == Tissue::gear) continue;
        Part there = s.part[i];
        there.from = moved(moves[l][i], there.from), there.to = moved(moves[l][i], there.to);
        for (size_t v = 0; v < verts(); ++v)
          if (pieces.of[v] == static_cast<int32_t>(k)) {
            const double d = to_bone(in(l, v), there) / thickness(s, i);
            if (d < least) least = d, best = i;
          }
      }
      for (size_t v = 0; v < verts(); ++v)
        if (pieces.of[v] == static_cast<int32_t>(k)) h.owner[v] = static_cast<uint8_t>(best);
    }
  }

  // A limb by the part it hangs on the trunk with; a trunk's own part, and gear, are no limb's.
  int32_t limb_of(size_t part) const {
    int32_t limb = -1;
    for (auto i = static_cast<int32_t>(part); i >= 0; i = s.part[static_cast<size_t>(i)].parent) {
      const Part& p = s.part[static_cast<size_t>(i)];
      if (p.tissue == Tissue::gear) return -1;
      if (p.kind == PartKind::pelvis || p.kind == PartKind::belly || p.kind == PartKind::chest ||
          p.kind == PartKind::body)
        return limb;
      limb = i;
    }
    return limb;
  }

  // Armour is many pieces, and a hand held close to a breastplate is the nearest bone to some of
  // it. Where the rest of a piece explains how such skin moves better than the limb's skin on the
  // other pieces does, none of that piece is the limb's: a bit for each part a piece is kept from.
  std::vector<uint32_t> barred;

  bool may(size_t v, size_t part) const {
    return !apart[part] && (barred[static_cast<size_t>(pieces.of[v])] >> part & 1) == 0;
  }

  bool bar_limbs() {
    if (pieces.count < 2) return false;
    bool any = false;
    const auto parts = static_cast<size_t>(s.parts);
    std::vector<std::vector<uint32_t>> skin(static_cast<size_t>(pieces.count));
    for (uint32_t v = 0; v < verts(); ++v)
      if (h.weld[v] == v && !fixed[v]) skin[static_cast<size_t>(pieces.of[v])].push_back(v);
    std::array<int32_t, kMostParts> limb{};
    for (size_t i = 0; i < parts; ++i) limb[i] = limb_of(i);
    // The motion of each part by its skin on this piece, and by its skin on all the others.
    std::vector<std::array<std::array<Fitted, kMostParts>, 2>> move(looks.size());
    for (size_t k = 0; k < skin.size(); ++k) {
      std::array<std::array<int32_t, kMostParts>, 2> count{};
      for (size_t o = 0; o < skin.size(); ++o)
        for (const uint32_t v : skin[o]) ++count[o == k ? 0 : 1][h.owner[v]];
      uint32_t guests = 0;  // the limbs that have the lesser part of it
      for (size_t i = 0; i < parts; ++i) {
        int32_t here = 0;
        for (size_t j = 0; j < parts; ++j) here += limb[j] == limb[i] ? count[0][j] : 0;
        if (limb[i] >= 0 && here > 0 && 2 * here < static_cast<int32_t>(skin[k].size()))
          guests |= 1u << limb[i];
      }
      if (guests == 0) continue;
      for (size_t l = 0; l < looks.size(); ++l) {
        std::array<std::array<RigidFit, kMostParts>, 2> fit;
        for (size_t o = 0; o < skin.size(); ++o)
          for (const uint32_t v : skin[o])
            fit[o == k ? 0 : 1][h.owner[v]].pair(h.marked[v], in(l, v), 1);
        for (size_t side = 0; side < 2; ++side)
          for (size_t i = 0; i < parts; ++i)
            if (count[side][i] >= 3) move[l][side][i] = fit[side][i].solve();
      }
      const auto off = [&](uint32_t v, size_t side, size_t i) {
        double e = 0;
        for (size_t l = 0; l < looks.size(); ++l) {
          const Vec3 d = sub(moved(move[l][side][i], h.marked[v]), in(l, v));
          e += dot(d, d);
        }
        return e;
      };
      std::array<double, kMostParts> own{}, host{};
      for (const uint32_t v : skin[k]) {
        const int32_t g = limb[h.owner[v]];
        if (g < 0 || (guests >> g & 1) == 0) continue;
        double by_limb = 1e30, by_host = 1e30;
        for (size_t i = 0; i < parts; ++i)
          if (limb[i] == g && count[1][i] >= 3)
            by_limb = std::min(by_limb, off(v, 1, i));
          else if (limb[i] != g && count[0][i] >= 3 && !apart[i])
            by_host = std::min(by_host, off(v, 0, i));
        own[static_cast<size_t>(g)] += by_limb;
        host[static_cast<size_t>(g)] += by_host;
      }
      for (size_t i = 0; i < parts; ++i)
        if (const int32_t g = limb[i]; g >= 0 && (guests >> g & 1) != 0)
          if (own[static_cast<size_t>(g)] < 1e30 &&
              host[static_cast<size_t>(g)] < own[static_cast<size_t>(g)])
            barred[k] |= 1u << i, any = true;
    }
    return any;
  }

  void nearest() {
    for (size_t v = 0; v < verts(); ++v) {
      if (h.weld[v] != v || fixed[v]) continue;
      double least = 1e300;
      for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) {
        if (!may(v, i)) continue;
        const double d = to_bone(h.marked[v], s.part[i]) / thickness(s, i);
        if (d < least) least = d, h.owner[v] = static_cast<uint8_t>(i);
      }
    }
  }

  void fit_moves() {
    std::array<int32_t, kMostParts> count{};
    for (size_t v = 0; v < verts(); ++v)
      if (h.weld[v] == v && !h.tucked[v]) ++count[h.owner[v]];
    for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) known[i] = count[i] >= 3;
    for (size_t l = 0; l < looks.size(); ++l) {
      std::array<RigidFit, kMostParts> fit;
      for (size_t v = 0; v < verts(); ++v)
        if (h.weld[v] == v && !h.tucked[v]) fit[h.owner[v]].pair(h.marked[v], in(l, v), 1);
      for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i)
        if (known[i]) moves[l][i] = fit[i].solve();
    }
  }

  double strays(size_t v, size_t i) const {
    double e = 0;
    for (size_t l = 0; l < looks.size(); ++l) {
      const Vec3 d = sub(moved(moves[l][i], h.marked[v]), in(l, v));
      e += dot(d, d);
    }
    return e / static_cast<double>(looks.size());
  }

  void reassign() {
    const std::vector<uint8_t> was = h.owner;
    const double unit = 1 / (0.02 * s.height * 0.02 * s.height);
    std::array<std::array<double, kMostParts>, kMostParts> leap{};  // joints between them past one
    for (size_t a = 0; a < static_cast<size_t>(s.parts); ++a)
      for (size_t b = 0; b < static_cast<size_t>(s.parts); ++b)
        leap[a][b] =
            std::max(steps_apart(s, static_cast<int32_t>(a), static_cast<int32_t>(b)) - 1, 0);
    for (size_t v = 0; v < verts(); ++v) {
      if (h.weld[v] != v || fixed[v]) continue;
      double least = 1e300;
      for (size_t i = 0; i < static_cast<size_t>(s.parts); ++i) {
        if (!known[i] || !may(v, i)) continue;
        bool beside = steps_apart(s, was[v], static_cast<int32_t>(i)) <= 2;
        // Skin that goes from one part straight to another two joints on would be drawn out like
        // rubber when those joints bend: what lies between is the part between's.
        double agree = 0, leaps = 0;
        for (const uint32_t u : near[v]) {
          leaps += leap[was[u]][i];
          beside = beside || was[u] == i;
          agree += was[u] == i ? 1 : 0;
        }
        if (!beside) continue;
        const double d = to_bone(h.marked[v], s.part[i]) / thickness(s, i);
        const double cost = strays(v, i) * unit + 1.2 * d * d + kLeap * leaps -
                            1.2 * agree / static_cast<double>(std::max<size_t>(near[v].size(), 1));
        if (cost < least) least = cost, h.owner[v] = static_cast<uint8_t>(i);
      }
    }
  }

  // Where an edge of the skin still leaps a joint, the end that minds least goes to the part
  // between.
  void bridge() {
    const double unit = 1 / (0.02 * s.height * 0.02 * s.height);
    const auto cost = [&](size_t v, int32_t i) {
      const auto k = static_cast<size_t>(i);
      if (fixed[v] || !may(v, k)) return 1e300;
      const double d = to_bone(h.marked[v], s.part[k]) / thickness(s, k);
      // A part no skin was found for moves some way between those beside it.
      return strays(v, known[k] ? k : h.owner[v]) * unit + 1.2 * d * d;
    };
    // The next part on the way from `a` to `b`.
    const auto next = [&](int32_t a, int32_t b) {
      const int32_t j = joint_toward(s, a, b);
      return j == a ? s.part[static_cast<size_t>(a)].parent : j;
    };
    // One pulled to and fro minds more each time, so it ends.
    std::vector<float> weary(verts(), 0);
    bool any = true;
    for (int32_t round = 0; round < 60 && any; ++round) {
      any = false;
      for (size_t v = 0; v < verts(); ++v) {
        if (h.weld[v] != v) continue;
        for (const uint32_t u : near[v]) {
          const int32_t a = h.owner[v], b = h.owner[u];
          if (u < v || steps_apart(s, a, b) < 2) continue;
          const int32_t to_v = next(a, b), to_u = next(b, a);
          const double cv = cost(v, to_v) - cost(v, a) + static_cast<double>(weary[v]),
                       cu = cost(u, to_u) - cost(u, b) + static_cast<double>(weary[u]);
          if (std::min(cv, cu) > 1e200) continue;
          const size_t goes = cv < cu ? v : u;
          h.owner[goes] = static_cast<uint8_t>(cv < cu ? to_v : to_u);
          weary[goes] += 4;
          any = true;
        }
      }
    }
  }

  // Finds the parts' skins round by round. The answer is how badly that explains the frames: how
  // far skin strays from its part, and how far a joint's two sides are apart.
  double settle() {
    nearest();
    for (int32_t round = 0; round < kRounds; ++round) {
      fit_moves();
      reassign();
    }
    bridge();
    fit_moves();
    double sum = 0;
    for (size_t v = 0; v < verts(); ++v)
      if (h.weld[v] == v && !fixed[v]) sum += strays(v, h.owner[v]);
    std::array<int32_t, kMostParts> count{};
    for (size_t v = 0; v < verts(); ++v) count[h.owner[v]] += h.weld[v] == v ? 1 : 0;
    for (size_t i = 1; i < static_cast<size_t>(s.parts); ++i) {
      const auto up = static_cast<size_t>(s.part[i].parent);
      if (!known[i] || !known[up]) continue;
      for (const auto& move : moves) {
        const Vec3 gap = sub(moved(move[i], s.part[i].from), moved(move[up], s.part[i].from));
        sum += std::min(count[i], count[up]) * dot(gap, gap) / static_cast<double>(looks.size());
      }
    }
    return sum;
  }

  // Every vertex to its part. Whether limbs are better kept off the pieces they seem to have
  // strayed onto is seen in how well the frames are explained both ways.
  void share_out() {
    nearest();
    const bool strayed = bar_limbs();
    if (strayed) {
      const double kept_off = settle();
      const std::vector<uint8_t> owner = h.owner;
      const std::vector<uint32_t> off = std::exchange(barred, std::vector<uint32_t>(barred.size()));
      if (settle() <= kept_off) return;
      h.owner = owner;
      barred = off;
      fit_moves();
      return;
    }
    settle();
  }

  void bands() {
    // The way along the mesh from each seam a vertex's part has, joint by joint.
    std::vector<std::array<double, kMostParts>> way(verts());
    for (auto& w : way) w.fill(1e30);
    std::vector<uint32_t> front;
    for (size_t v = 0; v < verts(); ++v) {
      if (h.weld[v] != v) continue;
      for (const uint32_t u : near[v]) {
        if (h.owner[u] == h.owner[v]) continue;
        const int32_t j = joint_toward(s, h.owner[v], h.owner[u]);
        if (s.part[static_cast<size_t>(j)].parent < 0) continue;
        if (s.part[h.owner[u]].tissue == Tissue::gear || s.part[h.owner[v]].tissue == Tissue::gear)
          continue;
        const double half = 0.5 * length(sub(h.marked[u], h.marked[v]));
        double& mine = way[v][static_cast<size_t>(j)];
        if (half < mine) mine = half, front.push_back(static_cast<uint32_t>(v));
      }
    }
    for (int32_t round = 0; round < 12 && !front.empty(); ++round) {
      std::vector<uint32_t> next;
      for (const uint32_t v : front)
        for (const uint32_t u : near[v]) {
          if (h.owner[u] != h.owner[v]) continue;
          const double step = length(sub(h.marked[u], h.marked[v]));
          bool better = false;
          for (size_t j = 0; j < static_cast<size_t>(s.parts); ++j)
            if (way[v][j] + step < way[u][j]) way[u][j] = way[v][j] + step, better = true;
          if (better) next.push_back(u);
        }
      front.swap(next);
    }
    for (size_t v = 0; v < verts(); ++v) {
      SkinTie& t = h.tie[v];
      const size_t at = h.weld[v];
      t.part = h.owner[at];
      for (size_t j = 0; j < static_cast<size_t>(s.parts); ++j) {
        if (way[at][j] > 1e29) continue;
        const Solid& below = h.physique.part[j];
        const Solid& above = h.physique.part[static_cast<size_t>(below.parent)];
        const double limb =
            std::min(std::max(below.half.x, below.half.z), std::max(above.half.x, above.half.z));
        const double band = 1.1 * limb;
        const double share = 0.5 * (1 - detail::ramp(0, band, way[at][j]));
        if (share < 0.01) continue;
        const auto f = static_cast<float>(share);
        const auto joint = static_cast<uint8_t>(j);
        if (f > t.share[0]) {
          t.joint[1] = t.joint[0], t.share[1] = t.share[0];
          t.joint[0] = joint, t.share[0] = f;
        } else if (f > t.share[1]) {
          t.joint[1] = joint, t.share[1] = f;
        }
      }
    }
  }
};

// Points spread over the skin, each with the part it covers: the nearest bone of those its
// triangle's corners belong to and those between them. A coarse mesh has corners at a man's hip
// and knee and none on his thigh; the skin between is the thigh's all the same.
void cover(const Hide& h, const MeshFrames& m, std::vector<Vec3>& at, std::vector<uint8_t>& whose) {
  const Skeleton& s = h.skeleton;
  for (size_t t = 0; t + 2 < m.tris.size(); t += 3) {
    if (h.tucked[m.tris[t]]) continue;
    std::array<bool, kMostParts> may{};
    for (size_t k = 0; k < 3; ++k) {
      int32_t a = h.owner[m.tris[t + k]], b = h.owner[m.tris[t + (k + 1) % 3]];
      for (int32_t guard = 0; a != b && guard < 2 * kMostParts; ++guard) {
        may[static_cast<size_t>(a)] = may[static_cast<size_t>(b)] = true;
        (a > b ? a : b) = s.part[static_cast<size_t>(a > b ? a : b)].parent;
      }
      may[static_cast<size_t>(a)] = may[static_cast<size_t>(b)] = true;
    }
    const Vec3 &p = h.marked[m.tris[t]], &q = h.marked[m.tris[t + 1]], &r = h.marked[m.tris[t + 2]];
    const double side = std::max({length(sub(p, q)), length(sub(q, r)), length(sub(r, p))});
    const auto cuts = static_cast<int32_t>(std::clamp(side / (0.05 * s.height), 1.0, 8.0));
    for (int32_t i = 0; i <= cuts; ++i)
      for (int32_t k = 0; k + i <= cuts; ++k) {
        const double u = static_cast<double>(i) / cuts, v = static_cast<double>(k) / cuts;
        const Vec3 x = add(add(mul(p, 1 - u - v), mul(q, u)), mul(r, v));
        double least = 1e300;
        size_t best = 0;
        for (size_t j = 0; j < static_cast<size_t>(s.parts); ++j) {
          if (!may[j]) continue;
          const double d = to_bone(x, s.part[j]);
          if (d < least) least = d, best = j;
        }
        at.push_back(x);
        whose.push_back(static_cast<uint8_t>(best));
      }
  }
}

}  // namespace

Hide make_hide(const Skeleton& marks, const MeshFrames& mesh) {
  Hide h;
  const auto n = static_cast<size_t>(mesh.verts);
  const size_t base = static_cast<size_t>(mesh.marked) * n;
  h.marked.assign(mesh.at.begin() + static_cast<std::ptrdiff_t>(base),
                  mesh.at.begin() + static_cast<std::ptrdiff_t>(base + n));
  double lo = 1e300, hi = -1e300;
  for (const Vec3& p : h.marked) lo = std::min(lo, p.y), hi = std::max(hi, p.y);
  h.skeleton = scaled_to(marks, hi - lo);
  h.weld = weld_up(mesh, hi - lo);
  h.owner.assign(n, 0);
  h.tie.assign(n, SkinTie{});
  h.tucked.assign(n, 0);
  std::vector<std::vector<uint32_t>> near = neighbours(mesh, h.weld);
  Pieces pieces = pieces_of(near, h.weld);
  Tying t{h.skeleton,
          mesh,
          h,
          std::move(near),
          std::move(pieces),
          std::vector<bool>(n, false),
          {},
          {},
          {},
          {},
          {},
          {}};
  t.barred.assign(static_cast<size_t>(t.pieces.count), 0);
  const int32_t looks = std::min(kLooks, mesh.frames);
  for (int32_t i = 0; i < looks; ++i)
    t.looks.push_back(static_cast<int32_t>(static_cast<int64_t>(i) * mesh.frames / looks));
  t.moves.resize(t.looks.size());
  take_gear(h.skeleton, h.marked, t.pieces, h.weld, h.owner, t.fixed, t.apart);
  t.find_tucked();
  t.share_out();
  for (size_t v = 0; v < n; ++v) {
    if (h.weld[v] == v && !h.tucked[v])
      h.worst = std::max(h.worst, std::sqrt(t.strays(v, h.owner[v])));
    h.owner[v] = h.owner[h.weld[v]];
  }
  h.worst /= h.skeleton.height;
  t.place_tucked();
  // A last part no skin follows (a coarse mesh's hand) would move with nothing to show for it, and
  // leave its own skin behind on the part above: it is held stiff.
  std::array<bool, kMostParts> shows{};
  for (size_t v = 0; v < n; ++v) shows[h.owner[v]] = true;
  for (int32_t i = h.skeleton.parts - 1; i > 0; --i) {
    Part& p = h.skeleton.part[static_cast<size_t>(i)];
    if (shows[static_cast<size_t>(i)]) {
      shows[static_cast<size_t>(p.parent)] = true;
      continue;
    }
    p.flex = p.side_way = p.twist = {0, 0};
    p.as_marked = true;
    p.strength *= 10;
  }
  std::vector<Vec3> skin;
  std::vector<uint8_t> whose;
  cover(h, mesh, skin, whose);
  h.physique = make_physique(h.skeleton, skin, whose);
  t.bands();
  return h;
}

void place_parts(const Hide& h, std::span<const Vec3> verts, std::span<Placed> out) {
  const auto n = static_cast<size_t>(h.physique.parts);
  std::array<RigidFit, kMostParts> fit;
  std::array<int32_t, kMostParts> count{};
  for (size_t v = 0; v < h.marked.size(); ++v) {
    if (h.weld[v] != v || h.tucked[v]) continue;
    const SkinTie& t = h.tie[v];
    // Skin at a joint says less about its part than skin on the middle of it.
    fit[t.part].pair(h.marked[v], verts[v], 1 - 1.6 * static_cast<double>(t.share[0]) + 0.02);
    ++count[t.part];
  }
  // A part with no skin of its own (a coarse mesh's thigh is a ring at the hip and a ring at the
  // knee) lies between the parts that have.
  std::array<Fitted, kMostParts> move;
  std::array<bool, kMostParts> seen{};
  std::array<bool, kMostParts> placed{};
  for (size_t i = 0; i < n; ++i) {
    seen[i] = placed[i] = count[i] >= 3;
    if (seen[i]) move[i] = fit[i].solve();
  }
  for (size_t round = 0; round < n; ++round) {
    for (size_t i = 1; i < n; ++i) {
      const auto up = static_cast<size_t>(h.physique.part[i].parent);
      if (placed[i] == placed[up]) continue;
      // From above first: what hangs below follows; only a bare trunk takes it from below.
      if (placed[up])
        move[i] = move[up], placed[i] = true;
      else if (h.physique.part[i].tissue != Tissue::gear)
        move[up] = move[i], placed[up] = true;
    }
  }
  // Both sides say where a joint is; the parts are then turned to meet there.
  std::array<Vec3, kMostParts> joint;
  for (size_t i = 0; i < n; ++i) {
    const int32_t up = h.physique.part[i].parent;
    const Vec3& j = h.skeleton.part[i].from;
    const Vec3 mine = moved(move[i], j);
    const Vec3 theirs = up >= 0 ? moved(move[static_cast<size_t>(up)], j) : mine;
    const bool up_seen = up < 0 || seen[static_cast<size_t>(up)];
    joint[i] = seen[i] == up_seen ? mul(add(mine, theirs), 0.5) : seen[i] ? mine : theirs;
  }
  for (size_t i = 0; i < n; ++i) {
    const double weight = 0.6 * std::max(fit[i].w, 1.0);
    fit[i].pair(h.skeleton.part[i].from, joint[i], weight);
    int32_t child = -1;
    for (size_t k = i + 1; k < n; ++k) {
      if (h.physique.part[k].parent != static_cast<int32_t>(i)) continue;
      fit[i].pair(h.skeleton.part[k].from, joint[k], weight);
      if (seen[k] && h.physique.part[k].tissue != Tissue::gear) child = static_cast<int32_t>(k);
    }
    if (seen[i] || h.physique.part[i].parent < 0) {
      if (seen[i] || fit[i].w > 0) move[i] = fit[i].solve();
    } else {
      // Turned as the part above, then the least more that points it at the joint below.
      move[i] = move[static_cast<size_t>(h.physique.part[i].parent)];
      const Vec3& from = h.skeleton.part[i].from;
      if (child >= 0) {
        const auto k = static_cast<size_t>(child);
        const Vec3 was = turn_vec(move[i].q, sub(h.skeleton.part[k].from, from));
        const Vec3 now = sub(joint[k], joint[i]);
        move[i].q = core::multiply(quat_between(detail::normalized(was), detail::normalized(now)),
                                   move[i].q);
        core::normalize(move[i].q);
      }
      move[i].t = sub(joint[i], turn_vec(move[i].q, from));
    }
  }
  for (size_t i = 0; i < n; ++i) {
    const Solid& s = h.physique.part[i];
    out[i].q = core::multiply(move[i].q, s.bind_q);
    core::normalize(out[i].q);
    if (s.parent < 0) {
      out[i].p = moved(move[i], s.bind_p);
    } else {
      const Placed& up = out[static_cast<size_t>(s.parent)];
      out[i].p = sub(add(up.p, turn_vec(up.q, s.at_parent)), turn_vec(out[i].q, s.at_self));
    }
  }
}

Pelt tie_skin(const Hide& h, std::span<const Vec3> verts, std::span<const Placed> parts) {
  Pelt s;
  s.own.resize(h.tie.size());
  for (size_t i = 0; i < static_cast<size_t>(h.physique.parts); ++i) s.died[i] = parts[i];
  std::array<bool, 256> away{};
  for (size_t v = 0; v < s.own.size(); ++v) {
    const Placed& p = parts[h.tie[v].part];
    s.own[v] = unturn_vec(p.q, sub(verts[v], p.p));
    const double near = 2.2 * h.physique.part[h.tie[v].part].reach;
    if (h.tucked[v] != 0 && dot(s.own[v], s.own[v]) > near * near) away[h.tucked[v]] = true;
  }
  // A second weapon still put away as it died stays out of sight, the whole of it: at the middle
  // of its hand, for hidden in the chest it would swing about with the hand, far outside both.
  for (size_t v = 0; v < s.own.size(); ++v)
    if (away[h.tucked[v]]) s.own[v] = {0, 0, 0};
  return s;
}

void carry_skin(const Hide& h, const Pelt& skin, const Corpse& c, std::span<Vec3> out) {
  const auto n = static_cast<size_t>(c.parts);
  // For each joint, seen from either side: the turn of the other side since death, against this
  // one's, in this one's axes.
  struct Bend {
    Quat up, down;  // from above: the part below's; from below: the part above's
    Vec3 at_up, at_down;
    bool on = false;
  };
  std::array<Bend, kMostParts> bend;
  for (size_t i = 0; i < n; ++i) {
    const Solid& s = c.body->part[i];
    if (s.parent < 0 || c.joint[i].torn) continue;
    const auto up = static_cast<size_t>(s.parent);
    const Quat was = core::multiply(inverse(skin.died[up].q), skin.died[i].q);
    const Quat now = core::multiply(inverse(c.part[up].at.q), c.part[i].at.q);
    bend[i].up = core::multiply(now, inverse(was));
    bend[i].down = core::multiply(inverse(now), was);
    bend[i].at_up = s.at_parent;
    bend[i].at_down = s.at_self;
    bend[i].on = true;
  }
  const Press press(c);
  const auto part_way = [](const Quat& q, double share) {
    // A share of a turn, by straight line and normalised: close enough up to a half.
    const double flip = q.w < 0 ? -share : share;
    Quat r{q.x * flip, q.y * flip, q.z * flip, 1 - share + q.w * flip};
    return core::normalize(r);
  };
  for (size_t v = 0; v < h.tie.size(); ++v) {
    const SkinTie& t = h.tie[v];
    const Vec3& own = skin.own[v];
    Vec3 at = own;
    for (size_t k = 0; k < 2; ++k) {
      if (t.joint[k] == kNoJoint) break;
      const Bend& b = bend[t.joint[k]];
      if (!b.on) continue;
      const bool below = t.joint[k] == t.part;
      const Vec3& pivot = below ? b.at_down : b.at_up;
      const Vec3 arm = sub(own, pivot);
      const Quat q = part_way(below ? b.down : b.up, static_cast<double>(t.share[k]));
      at = add(at, sub(turn_vec(q, arm), arm));
    }
    const FleshPart& f = c.part[t.part];
    // Pressed on a surface, it lies on it.
    out[v] = press.out(t.part, add(f.at.p, turn_vec(f.at.q, at)));
  }
}

}  // namespace ge::ragdoll
