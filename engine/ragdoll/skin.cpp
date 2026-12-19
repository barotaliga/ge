// Binding a mesh to a limp body (the bone it lies deepest in, blended with the next one at a joint
// they share, then smoothed over the skin round it) and posing it from the body's bones' frames.
//
// ge:summary The skin's bind by nearest bones, smoothed over the skin, and its pose from the bones
// ge:keywords ragdoll skin bind_skin pose_skin bone_frame blend smooth weights seam tear stretch
// ge:skill assets
// ge:test tests/ragdoll_body_test.cpp
#include "ragdoll/skin.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "detail/vec.hpp"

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

// How far round a vertex the skin's shares are smoothed, of the body's height, and the least share
// a bone keeps in a vertex.
constexpr double kSkinSmooth = 0.22;
constexpr double kSkinLeast = 0.02;

using Shares = std::array<double, kMaxBones>;

// How deep `p` lies in the bone's capsule: its distance from the axis as a share of the bone's
// capsule radius, so a chest's flank goes to the spine and not the thin arm hanging beside it.
double axis_distance(const Body& b, int32_t bone, const Vec3& p) {
  const Vec3 a = b.at[b.bone[bone].a], e = b.at[b.bone[bone].b];
  const Vec3 ab = sub(e, a);
  const double l2 = dot(ab, ab);
  double t = l2 > 0 ? dot(sub(p, a), ab) / l2 : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  const double th = b.capsule[bone];
  return length(sub(p, mad(a, ab, t))) / (th > 0 ? th : 1);
}

bool share_joint(const BonePoints& x, const BonePoints& y) {
  return x.a == y.a || x.a == y.b || x.b == y.a || x.b == y.b;
}

Vec3 to_local(const BoneFrame& f, const Vec3& d) {
  return {dot(d, f.axis), dot(d, f.front), dot(d, f.side)};
}

Vec3 to_world(const BoneFrame& f, const Vec3& l) {
  return mad(mad(mul(f.axis, l.x), f.front, l.y), f.side, l.z);
}

// A vertex's own shares: the bone it lies deepest in, blended with the next one at a joint they
// share (half at equal depths, none once the next is twice as deep).
Shares own_shares(const Body& b, const Vec3& p) {
  int32_t first = 0;
  double d1 = 1e300;
  for (int32_t i = 0; i < b.bones; ++i) {
    const double d = axis_distance(b, i, p);
    if (d < d1) d1 = d, first = i;
  }
  int32_t second = first;
  double d2 = 1e300;
  for (int32_t i = 0; i < b.bones; ++i) {
    if (i == first || !share_joint(b.bone[i], b.bone[first])) continue;
    const double d = axis_distance(b, i, p);
    if (d < d2) d2 = d, second = i;
  }
  double w2 = 0;
  if (second != first && d1 + d2 > 0) {
    double fade = d1 > 0 ? (2 * d1 - d2) / d1 : (d2 > 0 ? 0 : 1);
    fade = fade < 0 ? 0 : fade > 1 ? 1 : fade;
    w2 = d1 / (d1 + d2) * fade;
    if (d1 == 0 && d2 == 0) w2 = 0.5;
  }
  Shares s{};
  s[first] += 1 - w2;
  s[second] += w2;
  return s;
}

// Every vertex's shares smoothed over the skin within `r` of it, measured ALONG THE SKIN (the
// shortest way over the mesh's edges), the nearer weighing more ((1 - d^2/r^2)^2, nothing at r).
// Vertices at one place (a seam's copies) are one node, and each node weighs by the skin it stands
// for (a third of its triangles' area), not by its count: counted, a fine head beside a coarse
// chest outweighed it, and the chest's front under the Quake II gunner's sunk head followed its
// skull more than half. Along the skin, a strip joining a hand to the hip blends the two where it
// runs, while the chest's flank beside the hanging arm, near it through the air but far from it
// over the skin, keeps its own bone.
std::vector<Shares> smoothed(std::span<const Vec3> verts, const std::vector<Shares>& own,
                             std::span<const uint32_t> triangles, double r, bool by_area) {
  const size_t n = verts.size();
  std::vector<size_t> order(n);
  for (size_t v = 0; v < n; ++v) order[v] = v;
  std::sort(order.begin(), order.end(), [&](size_t i, size_t j) {
    const Vec3 &a = verts[i], &c = verts[j];
    if (a.x != c.x) return a.x < c.x;
    if (a.y != c.y) return a.y < c.y;
    if (a.z != c.z) return a.z < c.z;
    return i < j;
  });
  std::vector<size_t> node(n);
  std::vector<size_t> first;  // a vertex of each node
  for (size_t k = 0; k < n; ++k) {
    const Vec3& p = verts[order[k]];
    if (k == 0 || p.x != verts[order[k - 1]].x || p.y != verts[order[k - 1]].y ||
        p.z != verts[order[k - 1]].z)
      first.push_back(order[k]);
    node[order[k]] = first.size() - 1;
  }
  const size_t nodes = first.size();
  std::vector<Shares> w(nodes, Shares{});
  std::vector<int32_t> copies(nodes, 0);
  for (size_t v = 0; v < n; ++v) {
    for (size_t i = 0; i < w[node[v]].size(); ++i) w[node[v]][i] += own[v][i];
    ++copies[node[v]];
  }
  for (size_t m = 0; m < nodes; ++m)
    for (double& x : w[m]) x /= copies[m];
  // The edges, each once each way, as lists per node (start offsets, then neighbours and lengths).
  std::vector<std::pair<size_t, size_t>> edges;
  for (size_t t = 0; t + 2 < triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = triangles[t + e], j = triangles[t + (e + 1) % 3];
      if (i >= n || j >= n || node[i] == node[j]) continue;
      edges.emplace_back(node[i], node[j]);
      edges.emplace_back(node[j], node[i]);
    }
  std::sort(edges.begin(), edges.end());
  edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
  std::vector<size_t> start(nodes + 1, 0);
  for (const auto& e : edges) ++start[e.first + 1];
  for (size_t m = 0; m < nodes; ++m) start[m + 1] += start[m];
  std::vector<double> len(edges.size());
  for (size_t k = 0; k < edges.size(); ++k)
    len[k] = length(sub(verts[first[edges[k].second]], verts[first[edges[k].first]]));
  // Each node's skin: a third of the area of every triangle it is a corner of (a node no triangle
  // reaches keeps a speck, so it still counts for itself).
  std::vector<double> area(by_area ? nodes : 0, 0);
  for (size_t t = 0; by_area && t + 2 < triangles.size(); t += 3) {
    const uint32_t i = triangles[t], j = triangles[t + 1], k = triangles[t + 2];
    if (i >= n || j >= n || k >= n) continue;
    const Vec3 a = sub(verts[j], verts[i]), c = sub(verts[k], verts[i]);
    const Vec3 x{a.y * c.z - a.z * c.y, a.z * c.x - a.x * c.z, a.x * c.y - a.y * c.x};
    const double third = length(x) / 6;
    area[node[i]] += third;
    area[node[j]] += third;
    area[node[k]] += third;
  }
  for (double& a : area) a = a > 0 ? a : 1e-12;
  // From each node, the nodes within `r` along the skin (Dijkstra cut off at r).
  std::vector<double> best(nodes, -1);
  std::vector<size_t> reached;
  std::vector<std::pair<double, size_t>> heap;
  auto later = [](const auto& a, const auto& c) { return a > c; };
  std::vector<Shares> mix(nodes);
  const double inv_r2 = 1 / (r * r);
  for (size_t m = 0; m < nodes; ++m) {
    Shares acc{};
    double total = 0;
    heap.assign(1, {0.0, m});
    best[m] = 0;
    reached.assign(1, m);
    while (!heap.empty()) {
      std::pop_heap(heap.begin(), heap.end(), later);
      const auto [d, u] = heap.back();
      heap.pop_back();
      if (d > best[u]) continue;
      const double q = 1 - d * d * inv_r2;
      const double wt = q * q * (by_area ? area[u] : copies[u]);
      total += wt;
      for (size_t i = 0; i < acc.size(); ++i) acc[i] += wt * w[u][i];
      for (size_t k = start[u]; k < start[u + 1]; ++k) {
        const size_t x = edges[k].second;
        const double dx = d + len[k];
        if (dx >= r || (best[x] >= 0 && best[x] <= dx)) continue;
        if (best[x] < 0) reached.push_back(x);
        best[x] = dx;
        heap.emplace_back(dx, x);
        std::push_heap(heap.begin(), heap.end(), later);
      }
    }
    for (const size_t x : reached) best[x] = -1;
    for (size_t i = 0; i < acc.size(); ++i) mix[m][i] = acc[i] / total;
  }
  std::vector<Shares> out(n);
  for (size_t v = 0; v < n; ++v) out[v] = mix[node[v]];
  return out;
}

}  // namespace

BoneFrame bone_frame(const Body& b, int32_t bone) {
  const BonePoints& bp = b.bone[bone];
  BoneFrame f;
  f.origin = b.at[bp.a];
  f.axis = normalized(sub(b.at[bp.b], b.at[bp.a]));
  const Vec3 mid = mul(add(b.at[bp.a], b.at[bp.b]), 0.5);
  const Vec3 out = sub(b.at[bp.front], mid);
  f.front = normalized(mad(out, f.axis, -dot(out, f.axis)));
  f.side = cross(f.axis, f.front);
  return f;
}

namespace {

// The skin bound from every vertex's own shares, smoothed along the skin within `r` (0: not).
Skin bind_shares(const Body& b, std::span<const Vec3> verts, std::span<const Vec3> normals,
                 const std::vector<Shares>& own, std::span<const uint32_t> triangles, double r,
                 bool by_area = false) {
  Skin s;
  s.verts.resize(verts.size());
  std::array<BoneFrame, kMaxBones> frames;
  for (int32_t i = 0; i < b.bones; ++i) frames[i] = bone_frame(b, i);
  const std::vector<Shares> mix =
      triangles.empty() || r <= 0 ? own : smoothed(verts, own, triangles, r, by_area);
  for (size_t v = 0; v < verts.size(); ++v) {
    // The heaviest few bones, while they matter, their shares summing to 1.
    Bound& out = s.verts[v];
    Shares w = mix[v];
    out.count = 0;
    double sum = 0;
    for (int32_t k = 0; k < kSkinBones; ++k) {
      int32_t best = -1;
      for (int32_t i = 0; i < b.bones; ++i)
        if (w[i] > 0 && (best < 0 || w[i] > w[best])) best = i;
      if (best < 0 || (k > 0 && w[best] < kSkinLeast)) break;
      out.bone[k] = static_cast<uint8_t>(best);
      out.weight[k] = w[best];
      sum += w[best];
      w[best] = 0;
      ++out.count;
    }
    for (int32_t k = 0; k < out.count; ++k) {
      out.weight[k] /= sum;
      const BoneFrame& f = frames[out.bone[k]];
      out.local[k] = to_local(f, sub(verts[v], f.origin));
      out.normal[k] = normals.empty() ? Vec3{0, 0, 0} : to_local(f, normals[v]);
    }
  }
  return s;
}

}  // namespace

Skin bind_skin(const Body& b, std::span<const Vec3> verts, std::span<const Vec3> normals,
               std::span<const uint32_t> triangles) {
  std::vector<Shares> own(verts.size());
  for (size_t v = 0; v < verts.size(); ++v) own[v] = own_shares(b, verts[v]);
  // SMOOTHED over the skin, when the game gives its triangles. A creature's mesh joins parts the
  // body keeps apart (a gun hand on the hip, a fist on the belly, a weapon against the thigh):
  // bound one bone each, a triangle across that seam tore into a long sheet the moment the two
  // bones moved apart (Quake's soldier and ogre: edges stretched up to 7 times).
  return bind_shares(b, verts, normals, own, triangles, kSkinSmooth * b.height);
}

Skin bind_skin_bones(const Body& b, std::span<const uint8_t> bone, std::span<const Vec3> verts,
                     std::span<const Vec3> normals, std::span<const uint32_t> triangles,
                     double smooth, bool by_area) {
  std::vector<Shares> own(verts.size(), Shares{});
  for (size_t v = 0; v < verts.size(); ++v)
    own[v][v < bone.size() && bone[v] < b.bones ? bone[v] : 0] = 1;
  return bind_shares(b, verts, normals, own, triangles, smooth * b.height, by_area);
}

void pose_skin(const Body& b, const Skin& s, std::span<Vec3> verts, std::span<Vec3> normals) {
  std::array<BoneFrame, kMaxBones> frames;
  for (int32_t i = 0; i < b.bones; ++i) frames[i] = bone_frame(b, i);
  for (size_t v = 0; v < s.verts.size() && v < verts.size(); ++v) {
    const Bound& u = s.verts[v];
    Vec3 p{0, 0, 0}, n{0, 0, 0};
    for (int32_t k = 0; k < u.count; ++k) {
      const BoneFrame& f = frames[u.bone[k]];
      p = mad(p, add(f.origin, to_world(f, u.local[k])), u.weight[k]);
      n = mad(n, to_world(f, u.normal[k]), u.weight[k]);
    }
    verts[v] = p;
    if (v < normals.size()) normals[v] = normalized(n);
  }
}

}  // namespace ge::ragdoll
