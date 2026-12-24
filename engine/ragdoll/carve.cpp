// A triangle whose corners lie on parts A, B and C: the tree of parts has one part M between all
// three (it may be one of them). The joints on the way from A to M each cut corner A off, one
// behind the other; so do B's and C's. What is left in the middle is M's. So every triangle is a
// middle piece and a stack of strips toward each corner, however far apart its corners' parts are.
//
// ge:summary The cut: triangles split at joints, ragged lines, loops closed into stumps
// ge:keywords ragdoll carve split median tree path strip corner loop rim stump raw triangles gib
// ge:skill assets
// ge:test tests/ragdoll_carve_test.cpp
#include "ragdoll/carve.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

#include "core/libm/libm.hpp"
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
using detail::normalized;
using detail::sub;

constexpr size_t kAcross = 4;        // points on a triangle's cut line, its two ends among them
constexpr double kRagged = 0.022;    // how far the line wanders, body heights
constexpr double kLeastRim = 0.008;  // a hole smaller than this is left, body heights
constexpr double kStrap = 0.6;       // the cosine of half a strap's way round the joint
constexpr double kTau = 6.283185307179586;

// 0..1 from two numbers, the same for both triangles at an edge.
double chance(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
  h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
  h = (h ^ (h >> 12)) * 0x297A2D39u;
  return static_cast<double>((h ^ (h >> 15)) >> 8) / 16777216.0;
}

struct Way {  // the joints from one part to another, and the part beyond each
  std::array<uint8_t, kMostParts> joint{}, beyond{};
  size_t n = 0;
};

struct Tree {
  const Skeleton& s;

  int32_t up(int32_t i) const { return s.part[static_cast<size_t>(i)].parent; }
  int32_t depth(int32_t i) const {
    int32_t d = 0;
    while ((i = up(i)) >= 0) ++d;
    return d;
  }
  int32_t meet(int32_t a, int32_t b) const {
    while (a != b) (depth(a) >= depth(b) ? a : b) = up(depth(a) >= depth(b) ? a : b);
    return a;
  }
  int32_t middle(int32_t a, int32_t b, int32_t c) const {
    int32_t m = meet(a, b);
    for (const int32_t k : {meet(b, c), meet(a, c)})
      if (depth(k) > depth(m)) m = k;
    return m;
  }
  Way way(int32_t from, int32_t to) const {
    Way w;
    const int32_t top = meet(from, to);
    for (int32_t i = from; i != top; i = up(i)) {
      w.joint[w.n] = static_cast<uint8_t>(i);
      w.beyond[w.n++] = static_cast<uint8_t>(up(i));
    }
    for (int32_t i = to; i != top; i = up(i)) ++w.n;
    size_t k = w.n;  // the way down is met from its end
    for (int32_t i = to; i != top; i = up(i)) {
      --k;
      w.joint[k] = w.beyond[k] = static_cast<uint8_t>(i);
    }
    return w;
  }
};

using Weights = std::array<double, 3>;

struct Segment {  // one triangle's cut line, on one side of it, the way the stump runs
  uint64_t from = 0, to = 0;
  std::array<uint32_t, kAcross> at{};
};

struct Carver {
  const Hide& h;
  std::span<const uint32_t> tris;
  uint32_t seed;
  Carving& out;
  Tree tree;
  std::array<Vec3, kMostParts> normal{};  // across each joint
  std::array<Vec3, kMostParts> strap{};   // and the side of it whose skin holds last
  std::map<std::tuple<uint32_t, uint32_t, uint8_t, uint8_t>, uint32_t> edges;
  std::map<std::pair<uint8_t, uint8_t>, std::vector<Segment>> lines;  // by joint and side

  const Part& part(size_t i) const { return h.skeleton.part[i]; }

  void planes() {
    for (size_t i = 1; i < static_cast<size_t>(h.skeleton.parts); ++i) {
      const Part& p = part(i);
      const Part& u = part(static_cast<size_t>(p.parent));
      const Vec3 down = normalized(sub(p.to, p.from)), before = normalized(sub(u.to, u.from));
      const bool root = p.kind == PartKind::upper_arm || p.kind == PartKind::thigh ||
                        p.kind == PartKind::gear || p.kind == PartKind::limb ||
                        p.kind == PartKind::tail || p.kind == PartKind::wing;
      // A limb comes off across itself; a knee or a neck half way between its two bones.
      const Vec3 both = add(down, before);
      normal[i] = root || length(both) < 0.5 ? down : normalized(both);
      const Vec3 side = normalized(
          cross(normal[i], std::fabs(normal[i].y) < 0.8 ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
      const double a = kTau * chance(static_cast<uint32_t>(i), seed, 41);
      strap[i] = mad(mul(side, core::libm::cos(a)), cross(normal[i], side), core::libm::sin(a));
    }
  }

  // Where along the edge from `a` to `b` each joint between them cuts it, 0 at `a`. Worked out
  // from the same end by both triangles at the edge.
  std::array<double, kMostParts> crossings(uint32_t a, uint32_t b) const {
    const uint32_t wa = h.weld[a], wb = h.weld[b];
    std::array<double, kMostParts> t{};
    if (wa > wb) {
      const size_t n = tree.way(h.owner[a], h.owner[b]).n;
      const auto back = crossings(b, a);
      for (size_t i = 0; i < n; ++i) t[i] = 1 - back[n - 1 - i];
      return t;
    }
    const Way w = tree.way(h.owner[a], h.owner[b]);
    const Vec3& pa = h.marked[wa];
    const Vec3& pb = h.marked[wb];
    const double len = std::max(length(sub(pb, pa)), 1e-9);
    const double gap = 0.5 / static_cast<double>(w.n + 1);
    double least = 0;
    for (size_t i = 0; i < w.n; ++i) {
      const size_t j = w.joint[i];
      const double fa = dot(sub(pa, part(j).from), normal[j]);
      const double fb = dot(sub(pb, part(j).from), normal[j]);
      const double even = static_cast<double>(i + 1) / static_cast<double>(w.n + 1);
      double at = (fa < 0) != (fb < 0) ? fa / (fa - fb) : even;
      at += (chance(wa, wb, seed + static_cast<uint32_t>(j)) - 0.5) * 2 * kRagged *
            h.skeleton.height / len;
      t[i] = least = std::clamp(at, least + gap, 1 - gap * static_cast<double>(w.n - i));
    }
    return t;
  }

  uint32_t vertex(uint32_t tri, const Weights& w, uint8_t joint, uint8_t side) {
    CutVertex v;
    for (size_t k = 0; k < 3; ++k) {
      v.of[k] = tris[size_t{tri} * 3 + k];
      v.weight[k] = static_cast<float>(w[k]);
    }
    v.part = side;
    v.joint = joint;
    out.cut.push_back(v);
    return out.verts + static_cast<uint32_t>(out.cut.size()) - 1;
  }

  // An edge's cut point, shared by the triangles that share the edge's own vertices.
  uint32_t edge_vertex(uint32_t tri, size_t from, size_t to, double t, uint8_t joint,
                       uint8_t side) {
    const uint32_t a = tris[size_t{tri} * 3 + from], b = tris[size_t{tri} * 3 + to];
    const auto key = std::make_tuple(std::min(a, b), std::max(a, b), joint, side);
    const auto it = edges.find(key);
    if (it != edges.end()) return it->second;
    Weights w{0, 0, 0};
    w[from] = 1 - t, w[to] = t;
    return edges[key] = vertex(tri, w, joint, side);
  }

  uint64_t edge_key(uint32_t a, uint32_t b) const {
    const uint64_t x = h.weld[a], y = h.weld[b];
    return x < y ? x << 32 | y : y << 32 | x;
  }

  void face(uint32_t a, uint32_t b, uint32_t c) {
    out.split_index.insert(out.split_index.end(), {a, b, c});
  }

  void split(uint32_t tri) {
    std::array<uint32_t, 3> v{};
    std::array<int32_t, 3> own{};
    for (size_t k = 0; k < 3; ++k) v[k] = tris[size_t{tri} * 3 + k], own[k] = h.owner[v[k]];
    if (own[0] == own[1] && own[1] == own[2]) return;
    const int32_t mid = tree.middle(own[0], own[1], own[2]);
    Carving::Split s;
    s.tri = tri;
    s.first = static_cast<uint32_t>(out.split_index.size());
    std::vector<uint32_t> middle;  // the middle piece's outline
    for (size_t k = 0; k < 3; ++k) {
      const size_t b = (k + 1) % 3, c = (k + 2) % 3;
      const Way mine = tree.way(own[k], mid);
      if (mine.n == 0) {
        middle.push_back(v[k]);
        continue;
      }
      const auto tb = crossings(v[k], v[b]);
      const auto tc = crossings(v[k], v[c]);
      std::array<uint32_t, kAcross> before{};  // the last line's far side; none yet: the corner
      auto side = static_cast<uint8_t>(own[k]);
      for (size_t i = 0; i < mine.n; ++i) {
        const uint8_t j = mine.joint[i], far = mine.beyond[i];
        s.joints |= 1u << j;
        std::array<uint32_t, kAcross> near_line{}, far_line{};
        near_line[0] = edge_vertex(tri, k, b, tb[i], j, side);
        far_line[0] = edge_vertex(tri, k, b, tb[i], j, far);
        near_line[kAcross - 1] = edge_vertex(tri, k, c, tc[i], j, side);
        far_line[kAcross - 1] = edge_vertex(tri, k, c, tc[i], j, far);
        for (size_t q = 1; q + 1 < kAcross; ++q) {
          const double x = static_cast<double>(q) / static_cast<double>(kAcross - 1);
          const auto toward = [&](size_t line) {  // the corner's weight on another line, here
            return 1 - (tb[line] * (1 - x) + tc[line] * x);
          };
          const double here = toward(i);
          const double room = 0.4 * std::min((i == 0 ? 1 : toward(i - 1)) - here,
                                             here - (i + 1 < mine.n ? toward(i + 1) : 0));
          const Vec3 across = sub(h.marked[v[k]], mul(add(h.marked[v[b]], h.marked[v[c]]), 0.5));
          double off = (chance(tri, static_cast<uint32_t>(q), seed + j) - 0.5) * 2 * kRagged *
                       h.skeleton.height / std::max(length(across), 1e-9);
          off = std::clamp(off, -room, room);
          Weights w{0, 0, 0};
          w[b] = tb[i] * (1 - x), w[c] = tc[i] * x;
          const double rest = w[b] + w[c], now = std::max(rest - off, 0.0);
          w[b] *= now / rest, w[c] *= now / rest;
          w[k] = 1 - now;
          near_line[q] = vertex(tri, w, j, side);
          far_line[q] = vertex(tri, w, j, far);
        }
        for (size_t q = 0; q + 1 < kAcross; ++q) {
          if (i == 0) {
            face(v[k], near_line[q], near_line[q + 1]);
          } else {
            face(before[q], near_line[q], near_line[q + 1]);
            face(before[q], near_line[q + 1], before[q + 1]);
          }
        }
        // The stump of each side runs against its skin.
        Segment a, z;
        a.from = edge_key(v[k], v[c]), a.to = edge_key(v[k], v[b]);
        z.from = a.to, z.to = a.from;
        for (size_t q = 0; q < kAcross; ++q)
          a.at[q] = near_line[kAcross - 1 - q], z.at[q] = far_line[q];
        lines[{j, side}].push_back(a);
        lines[{j, far}].push_back(z);
        before = far_line;
        side = far;
      }
      middle.insert(middle.end(), before.rbegin(), before.rend());
    }
    fill(tri, middle, static_cast<uint8_t>(mid));
    s.count = static_cast<uint32_t>(out.split_index.size()) - s.first;
    const Vec3 at = mul(add(add(h.marked[v[0]], h.marked[v[1]]), h.marked[v[2]]), 1.0 / 3);
    for (size_t j = 1; j < static_cast<size_t>(h.skeleton.parts); ++j) {
      if ((s.joints >> j & 1) == 0) continue;
      Vec3 out_from = sub(at, part(j).from);
      out_from = mad(out_from, normal[j], -dot(out_from, normal[j]));
      if (dot(out_from, strap[j]) > kStrap * length(out_from)) s.straps |= 1u << j;
    }
    out.split_of[tri] = static_cast<int32_t>(out.splits.size());
    out.splits.push_back(s);
  }

  // The middle piece, from a point inside it. Its outline comes from each corner's line walked
  // from the edge before the corner to the edge after it.
  void fill(uint32_t tri, const std::vector<uint32_t>& line, uint8_t side) {
    if (line.size() < 3) return;
    if (line.size() == 3) return face(line[0], line[1], line[2]);
    Weights w{0, 0, 0};
    for (const uint32_t p : line)
      for (size_t k = 0; k < 3; ++k) {
        const uint32_t corner = tris[size_t{tri} * 3 + k];
        if (p < out.verts) {
          w[k] += corner == p ? 1 : 0;
          continue;
        }
        // An edge's point may have been made by the triangle beside this one.
        const CutVertex& c = out.cut[p - out.verts];
        for (size_t q = 0; q < 3; ++q)
          if (c.of[q] == corner) w[k] += static_cast<double>(c.weight[q]);
      }
    const double sum = w[0] + w[1] + w[2];
    for (double& x : w) x /= sum;
    const uint32_t c = vertex(tri, w, kNoJoint, side);
    for (size_t i = 0; i < line.size(); ++i) face(c, line[i], line[(i + 1) % line.size()]);
  }

  Inside inside_of(size_t joint, size_t side) const {
    if (part(side).tissue == Tissue::machine || part(side).tissue == Tissue::gear)
      return Inside::works;
    const PartKind k = part(joint).kind;
    return k == PartKind::belly || k == PartKind::chest ? Inside::guts : Inside::flesh;
  }

  // The lines of one side of one joint, joined end to end into loops, each a stump.
  void loops(uint8_t joint, uint8_t side, const std::vector<Segment>& segs) {
    std::multimap<uint64_t, size_t> starts;
    for (size_t i = 0; i < segs.size(); ++i) starts.emplace(segs[i].from, i);
    std::vector<bool> used(segs.size(), false);
    for (size_t first = 0; first < segs.size(); ++first) {
      if (used[first]) continue;
      std::vector<uint32_t> rim;
      size_t at = first;
      for (;;) {
        used[at] = true;
        rim.insert(rim.end(), segs[at].at.begin(), segs[at].at.end() - 1);
        const auto [lo, hi] = starts.equal_range(segs[at].to);
        size_t next = segs.size();
        for (auto it = lo; it != hi; ++it)
          if (!used[it->second]) next = it->second;
        if (next == segs.size()) {
          if (segs[at].to != segs[first].from) rim.push_back(segs[at].at.back());
          break;
        }
        at = next;
      }
      Vec3 mid{0, 0, 0};
      for (const uint32_t p : rim) mid = mad(mid, marked(p), 1.0 / static_cast<double>(rim.size()));
      double r = 0;
      for (const uint32_t p : rim)
        r += length(sub(marked(p), mid)) / static_cast<double>(rim.size());
      if (r < kLeastRim * h.skeleton.height) continue;
      Stump s;
      s.loop = static_cast<uint32_t>(out.rim.size());
      s.points = static_cast<uint32_t>(rim.size());
      for (const uint32_t p : rim) out.rim.push_back(p - out.verts);
      stump(s, joint, side, s.points);
    }
  }

  Vec3 marked(uint32_t v) const {
    if (v < out.verts) return h.marked[v];
    const CutVertex& c = out.cut[v - out.verts];
    Vec3 p{0, 0, 0};
    for (size_t k = 0; k < 3; ++k) p = mad(p, h.marked[c.of[k]], static_cast<double>(c.weight[k]));
    return p;
  }

  void stump(Stump s, uint8_t joint, uint8_t side, uint32_t points);
};

// The rings of a stump from the rim in: how far out, how high (of its radius), where in the band.
struct Ring {
  double out, high, down;
  bool bone;     // round, about the bone, and not about the rim's middle
  bool snapped;  // at the bone's own height
};
constexpr std::array<Ring, 9> kRings{{{1, 0, 1, false, false},
                                      {0.94, -0.05, 0.93, false, false},
                                      {0.84, -0.01, 0.82, false, false},
                                      {0.62, 0.09, 0.62, false, false},
                                      {0.38, 0.04, 0.42, false, false},
                                      {1, 0, 0.32, true, false},
                                      {0.92, 0, 0.17, true, true},
                                      {0.5, -0.06, 0.1, true, true},
                                      {0, -0.12, 0, true, true}}};

void Carver::stump(Stump s, uint8_t joint, uint8_t side, uint32_t points) {
  s.joint = joint;
  s.part = side;
  s.inside = inside_of(joint, side);
  // The bone broke somewhere: it stands out of one side and is short in the other.
  const double long_one = 0.25 + 0.75 * chance(joint, seed, 77);
  const bool mine = (chance(joint, seed, 78) < 0.5) == (side == joint);
  s.bone = static_cast<float>(s.inside == Inside::works ? 0.12 : mine ? long_one : -0.08);
  if (part(joint).kind == PartKind::head || part(joint).kind == PartKind::jaw) s.bone *= 0.5F;
  s.first = static_cast<uint32_t>(out.stump_uv.size());
  s.index = static_cast<uint32_t>(out.stump_index.size());
  const double band = static_cast<double>(s.inside);
  for (const Ring& r : kRings)
    for (uint32_t i = 0; i <= points; ++i)
      out.stump_uv.push_back({static_cast<float>(static_cast<double>(i) / points),
                              static_cast<float>((band + 0.02 + 0.96 * r.down) / 3)});
  const uint32_t row = points + 1;
  for (uint32_t q = 0; q + 1 < kRings.size(); ++q)
    for (uint32_t i = 0; i < points; ++i) {
      const uint32_t a = s.first + q * row + i;
      out.stump_index.insert(out.stump_index.end(), {a, a + 1, a + row});
      if (q + 2 < kRings.size())
        out.stump_index.insert(out.stump_index.end(), {a + 1, a + row + 1, a + row});
    }
  s.indices = static_cast<uint32_t>(out.stump_index.size()) - s.index;
  out.stumps.push_back(s);
}

constexpr uint32_t kKnobPoints = 14;  // a stump with no rim: the limb is its own closed mesh

}  // namespace

Carving carve(const Hide& hide, std::span<const uint32_t> tris, uint32_t seed) {
  Carving out;
  out.verts = static_cast<uint32_t>(hide.owner.size());
  out.tris.assign(tris.begin(), tris.end());
  out.split_of.assign(tris.size() / 3, -1);
  Carver c{hide, tris, seed, out, Tree{hide.skeleton}, {}, {}, {}, {}};
  c.planes();
  double volume = 0;
  for (size_t t = 0; t + 2 < tris.size(); t += 3)
    volume += dot(hide.marked[tris[t]], cross(hide.marked[tris[t + 1]], hide.marked[tris[t + 2]]));
  out.outward = volume < 0 ? -1.0F : 1.0F;
  for (uint32_t t = 0; t < tris.size() / 3; ++t) c.split(t);
  std::array<bool, kMostParts> has_skin{};
  for (const uint8_t o : hide.owner) has_skin[o] = true;
  for (size_t j = 1; j < static_cast<size_t>(hide.skeleton.parts); ++j) {
    const auto joint = static_cast<uint8_t>(j);
    const auto up = static_cast<uint8_t>(hide.skeleton.part[j].parent);
    for (const uint8_t side : {joint, up}) {
      const auto it = c.lines.find({joint, side});
      if (it != c.lines.end())
        c.loops(joint, side, it->second);
      else if (hide.skeleton.part[j].tissue != Tissue::gear && has_skin[j] && has_skin[up])
        c.stump(Stump{}, joint, side, kKnobPoints);
    }
  }
  out.stump_verts = out.verts + static_cast<uint32_t>(out.cut.size());
  for (uint32_t& i : out.stump_index) i += out.stump_verts;
  return out;
}

Raw lay_bare(const Carving& g, const Hide& h, const Pelt& skin) {
  Raw raw;
  raw.own.resize(g.total() - g.verts);
  raw.part.resize(raw.own.size());
  raw.across.resize(g.cut.size());
  raw.beside.resize(g.cut.size());
  raw.corner.resize(g.cut.size());
  const auto died = [&](uint32_t v) {
    const Placed& p = skin.died[h.tie[v].part];
    return add(p.p, turn_vec(p.q, skin.own[v]));
  };
  for (size_t i = 0; i < g.cut.size(); ++i) {
    const CutVertex& c = g.cut[i];
    Vec3 p{0, 0, 0};
    for (size_t k = 0; k < 3; ++k) p = mad(p, died(c.of[k]), static_cast<double>(c.weight[k]));
    const Placed& at = skin.died[c.part];
    raw.own[i] = unturn_vec(at.q, sub(p, at.p));
    raw.part[i] = c.part;
    for (size_t k = 0; k < 3; ++k) raw.corner[i][k] = h.owner[c.of[k]];
    if (c.joint == kNoJoint) continue;
    const auto up = static_cast<uint8_t>(h.skeleton.part[c.joint].parent);
    raw.beside[i] = c.part == c.joint ? up : c.joint;
    const Placed& o = skin.died[raw.beside[i]];
    raw.across[i] = unturn_vec(o.q, sub(p, o.p));
  }
  std::vector<Vec3> rim;
  for (const Stump& s : g.stumps) {
    const Solid& below = h.physique.part[s.joint];
    const Vec3 joint = s.part == s.joint ? below.at_self : below.at_parent;
    rim.clear();
    if (s.points > 0) {
      for (uint32_t i = 0; i < s.points; ++i) rim.push_back(raw.own[g.rim[s.loop + i]]);
    } else {
      // Across the limb at its joint, as thick as most of it is.
      const Quat q = s.part == s.joint
                         ? Quat{0, 0, 0, 1}
                         : core::multiply(inverse(h.physique.part[s.part].bind_q), below.bind_q);
      const double turn = s.part == s.joint ? g.outward : -g.outward;
      for (uint32_t i = 0; i < kKnobPoints; ++i) {
        const double a = turn * kTau * i / kKnobPoints;
        const double r = 0.8 + 0.25 * chance(i, s.joint, 5);
        rim.push_back(add(joint, turn_vec(q, {below.half.x * r * core::libm::cos(a), 0,
                                              below.half.z * r * core::libm::sin(a)})));
      }
    }
    const auto n = static_cast<uint32_t>(rim.size());
    if (n == 0) continue;
    Vec3 mid{0, 0, 0}, normal{0, 0, 0};
    for (const Vec3& p : rim) mid = mad(mid, p, 1.0 / n);
    double r = 0;
    for (uint32_t i = 0; i < n; ++i) {
      const Vec3 a = sub(rim[i], mid), b = sub(rim[(i + 1) % n], mid);
      normal = add(normal, cross(a, b));
      r += length(a) / n;
    }
    normal = mul(normalized(normal), static_cast<double>(g.outward));
    // The bone comes through where the joint was, kept well inside the rim.
    Vec3 bone = sub(joint, mid);
    bone = mad(bone, normal, -dot(bone, normal));
    const double off = length(bone);
    if (off > 0.45 * r) bone = mul(bone, 0.45 * r / off);
    const double thick = r * (s.inside == Inside::guts    ? 0.17
                              : s.inside == Inside::works ? 0.3
                                                          : 0.24);
    const uint32_t base = g.stump_verts - g.verts + s.first;
    for (uint32_t q = 0; q < kRings.size(); ++q) {
      const Ring& ring = kRings[q];
      for (uint32_t i = 0; i <= n; ++i) {
        const uint32_t at = i % n;
        const Vec3 arm = sub(rim[at], mid);
        Vec3 p;
        double high = ring.high * r;
        if (!ring.bone) {
          const Vec3 middle = mul(bone, 1 - ring.out);
          p = add(middle, mul(sub(arm, middle), ring.out));
          const double lump = chance(at / 2, q, s.joint) - 0.4;
          if (q >= 2) high += lump * r * (s.inside == Inside::guts ? 0.34 : 0.12);
          if (s.inside == Inside::works && q >= 1) high -= 0.2 * r;
        } else {
          Vec3 flat = sub(arm, bone);
          flat = mad(flat, normal, -dot(flat, normal));
          p = mad(bone, normalized(flat), thick * ring.out);
          if (ring.snapped) high += r * static_cast<double>(s.bone);
          if (ring.snapped && ring.out > 0) high += (chance(at, 3, s.joint) - 0.5) * 0.7 * thick;
          if (s.inside == Inside::works) high -= 0.2 * r;
        }
        raw.own[base + q * (n + 1) + i] = add(mid, mad(p, normal, high));
        raw.part[base + q * (n + 1) + i] = s.part;
      }
    }
  }
  return raw;
}

void raw_index(const Carving& g, const Corpse& c, RawIndex& out) {
  uint32_t torn = 0, hangs = 0;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i)
    if (c.joint[i].torn)
      torn |= 1u << i;
    else if (c.joint[i].hanging)
      hangs |= 1u << i;
  out.skin.clear();
  out.source.clear();
  out.stumps.clear();
  for (uint32_t t = 0; t < g.split_of.size(); ++t) {
    const int32_t s = g.split_of[t];
    const bool whole = [&] {
      if (s < 0) return true;
      const Carving::Split& p = g.splits[static_cast<size_t>(s)];
      return (p.joints & (torn | (hangs & ~p.straps))) == 0;
    }();
    if (whole) {
      out.skin.insert(out.skin.end(), {g.tris[size_t{t} * 3], g.tris[size_t{t} * 3 + 1],
                                       g.tris[size_t{t} * 3 + 2]});
      out.source.push_back(t);
      continue;
    }
    const Carving::Split& p = g.splits[static_cast<size_t>(s)];
    const auto from = g.split_index.begin() + static_cast<std::ptrdiff_t>(p.first);
    out.skin.insert(out.skin.end(), from, from + static_cast<std::ptrdiff_t>(p.count));
    out.source.insert(out.source.end(), p.count / 3, t);
  }
  for (const Stump& s : g.stumps) {
    if (((torn | hangs) >> s.joint & 1) == 0) continue;
    const auto from = g.stump_index.begin() + static_cast<std::ptrdiff_t>(s.index);
    out.stumps.insert(out.stumps.end(), from, from + static_cast<std::ptrdiff_t>(s.indices));
  }
}

void carry_raw(const Carving& g, const Raw& raw, const Corpse& c, std::span<Vec3> out) {
  const Press press(c);
  const auto open = [&](size_t joint) { return c.joint[joint].torn || c.joint[joint].hanging; };
  for (size_t i = 0; i < g.cut.size(); ++i) {
    const CutVertex& v = g.cut[i];
    const size_t part = raw.part[i];
    const bool held = v.joint != kNoJoint && !open(v.joint);
    if (held || v.joint == kNoJoint) {
      // Between corners that are still one piece it is on the skin, wherever that has bent to.
      bool whole = true;
      for (size_t k = 0; k < 3; ++k)
        if (v.weight[k] > 1e-4F) whole &= c.island[raw.corner[i][k]] == c.island[part];
      if (whole) {
        Vec3 p{0, 0, 0};
        for (size_t k = 0; k < 3; ++k) p = mad(p, out[v.of[k]], static_cast<double>(v.weight[k]));
        out[g.verts + i] = p;
        continue;
      }
    }
    const Placed& at = c.part[part].at;
    Vec3 p = add(at.p, turn_vec(at.q, raw.own[i]));
    // A seam that holds in a triangle torn elsewhere: half way between its two sides.
    if (held) {
      const Placed& o = c.part[raw.beside[i]].at;
      p = mul(add(p, add(o.p, turn_vec(o.q, raw.across[i]))), 0.5);
    }
    out[g.verts + i] = press.out(part, p);
  }
  // The stumps are most of the vertices, and a body has only a few of them laid bare: the rest wait
  // at their part's centre, out of sight inside it.
  const size_t base = g.stump_verts - g.verts;
  for (size_t s = 0; s < g.stumps.size(); ++s) {
    const Stump& stump = g.stumps[s];
    const size_t first = base + stump.first;
    const size_t last = s + 1 < g.stumps.size() ? base + g.stumps[s + 1].first : raw.own.size();
    const Placed& at = c.part[stump.part].at;
    const std::span<Vec3> to = out.subspan(g.verts + first, last - first);
    if (!open(stump.joint)) {
      std::fill(to.begin(), to.end(), at.p);
      continue;
    }
    for (size_t i = 0; i < to.size(); ++i)
      to[i] = press.out(stump.part, add(at.p, turn_vec(at.q, raw.own[first + i])));
  }
}

}  // namespace ge::ragdoll
