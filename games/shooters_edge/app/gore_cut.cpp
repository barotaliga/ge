// A creature's own mesh torn at a joint or sliced by a plane into pieces, each opening capped
// with skin, flesh, bone and marrow (gore_cut.hpp).
//
// ge:summary A creature's mesh cut into pieces: tears at joints, beam slices, components, caps
// ge:keywords r_gore gore_cut tear_bone slice_plane ragged cap pieces components union-find
// ge:skill shooter
// ge:test tests/shooters_edge_gore_cut_test.cpp
#include "shooters_edge/app/gore_cut.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "core/math.hpp"

namespace shooters_edge::effects {

namespace {

using V = GoreVec;

V sub(const V& a, const V& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V add(const V& a, const V& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V mul(const V& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(const V& a, const V& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V cross(const V& a, const V& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double len(const V& a) { return ge::core::hypot(ge::core::hypot(a.x, a.y), a.z); }
V lerp(const V& a, const V& b, double t) { return add(a, mul(sub(b, a), t)); }
V unit_or(const V& a, const V& fallback) {
  const double l = len(a);
  return l > 1e-12 ? mul(a, 1 / l) : fallback;
}

// The distance from `p` to the segment a..b.
double to_segment(const V& p, const V& a, const V& b) {
  const V ab = sub(b, a);
  const double l2 = dot(ab, ab);
  const double t = l2 > 0 ? std::clamp(dot(sub(p, a), ab) / l2, 0.0, 1.0) : 0.0;
  return len(sub(p, lerp(a, b, t)));
}

// A number in [0, 1) from the seed, a vertex and a group: the same three, the same number.
double jitter(uint32_t seed, uint32_t v, uint32_t g) {
  uint64_t h = (uint64_t{seed} << 32) ^ (uint64_t{v} * 0x9E3779B1u) ^ (uint64_t{g} << 20);
  h ^= h >> 33;
  h *= 0xFF51AFD7ED558CCDull;
  h ^= h >> 33;
  h *= 0xC4CEB9FE1A85EC53ull;
  h ^= h >> 33;
  return static_cast<double>(h >> 11) * (1.0 / 9007199254740992.0);
}

struct Find {
  std::vector<uint32_t> up;
  explicit Find(size_t n) : up(n) {
    for (size_t i = 0; i < n; ++i) up[i] = static_cast<uint32_t>(i);
  }
  uint32_t root(uint32_t i) {
    while (up[i] != i) i = up[i] = up[up[i]];
    return i;
  }
  void join(uint32_t a, uint32_t b) {
    a = root(a);
    b = root(b);
    if (a != b) up[std::max(a, b)] = std::min(a, b);
  }
};

// Each bone's group: 0 the body, and a new group from each torn bone on, every bone beyond it in
// its group.
std::vector<int> bone_groups(const ge::ragdoll::Shape& s, std::span<const uint8_t> torn, int& n) {
  const int nb = s.bones;
  std::vector<int> parent(nb, -1), group(nb, -1);
  for (int k = 0; k < nb; ++k)
    for (int j = 0; j < nb; ++j)
      if (j != k && s.bone[j].b == s.bone[k].a) {
        parent[k] = j;
        break;
      }
  n = 1;
  for (const uint8_t t : torn)
    if (t < nb && group[t] < 0) group[t] = n++;
  for (int pass = 0; pass < nb; ++pass)
    for (int k = 0; k < nb; ++k)
      if (group[k] < 0) {
        if (parent[k] < 0)
          group[k] = 0;
        else if (group[parent[k]] >= 0)
          group[k] = group[parent[k]];
      }
  for (int& g : group) g = std::max(g, 0);
  return group;
}

// A vertex's group: the one its bones' weights favour, each group's share jittered at a ragged
// edge.
int vertex_group(const ge::ragdoll::Bound& b, const std::vector<int>& bone_group, int groups,
                 uint32_t seed, uint32_t v) {
  double w[ge::ragdoll::kSkinBones] = {};
  int g_of[ge::ragdoll::kSkinBones] = {};
  int distinct = 0;
  for (int i = 0; i < b.count && i < ge::ragdoll::kSkinBones; ++i) {
    const int g = b.bone[i] < bone_group.size() ? bone_group[b.bone[i]] : 0;
    int at = 0;
    while (at < distinct && g_of[at] != g) ++at;
    if (at == distinct) g_of[distinct++] = g;
    w[at] += b.weight[i];
  }
  if (distinct == 0) return 0;
  int best = 0;
  double lean_best = -1e9;
  for (int i = 0; i < distinct; ++i) {
    const double lean =
        distinct > 1
            ? w[i] + kGoreRagged * (2 * jitter(seed, v, static_cast<uint32_t>(g_of[i])) - 1)
            : w[i];
    if (lean > lean_best) {
      lean_best = lean;
      best = i;
    }
  }
  return std::min(g_of[best], groups - 1);
}

uint64_t edge_key(uint32_t a, uint32_t b) {
  return (uint64_t{std::min(a, b)} << 32) | std::max(a, b);
}

}  // namespace

int tear_bone(const GoreBody& body, const GoreVec& at) {
  const auto& s = *body.shape;
  int best = 0;
  double best_score = 1e300;
  for (int k = 0; k < s.bones; ++k) {
    const auto& bd = s.bone[k];
    if (bd.a >= body.joint.size() || bd.b >= body.joint.size()) continue;
    const V& a = body.joint[bd.a];
    const V& b = body.joint[bd.b];
    const double score = len(sub(at, a)) + 0.5 * to_segment(at, a, b);
    if (score < best_score) {
      best_score = score;
      best = k;
    }
  }
  return best;
}

void slice_plane(const GoreBody& body, const GoreVec& at, const GoreVec& dir, GoreCuts& cuts) {
  const auto& s = *body.shape;
  const V d = unit_or(dir, V{1, 0, 0});
  int best = -1;
  double best_d = 1e300;
  for (int k = 0; k < s.bones; ++k) {
    const auto& bd = s.bone[k];
    if (bd.a >= body.joint.size() || bd.b >= body.joint.size()) continue;
    // The bone's nearest pass to the beam's line, sampled along it.
    for (int i = 0; i <= 8; ++i) {
      const V p = lerp(body.joint[bd.a], body.joint[bd.b], i / 8.0);
      const V off = sub(p, at);
      const double dl = len(sub(off, mul(d, dot(off, d))));
      if (dl < best_d) {
        best_d = dl;
        best = k;
      }
    }
  }
  V axis{0, 1, 0};
  if (best >= 0) axis = sub(body.joint[s.bone[best].b], body.joint[s.bone[best].a]);
  // Across the bone, holding the beam: the bone's axis with its share along the beam taken out.
  V n = sub(axis, mul(d, dot(axis, d)));
  if (len(n) < 1e-9 * (len(axis) + 1)) n = cross(d, std::fabs(d.y) < 0.9 ? V{0, 1, 0} : V{1, 0, 0});
  cuts.slice = true;
  cuts.at = at;
  cuts.normal = unit_or(n, V{0, 1, 0});
}

void gore_cut(const GoreBody& body, const GoreMesh& mesh, const GoreCuts& cuts, uint32_t seed,
              GoreCut& out) {
  out = GoreCut{};
  const auto& s = *body.shape;
  const uint32_t nv = static_cast<uint32_t>(mesh.verts.size());
  int groups = 1;
  const std::vector<int> bone_group = bone_groups(s, cuts.torn, groups);
  const bool bound = mesh.bound.size() == nv;

  // Each mesh vertex's part: its group, and its side of the plane.
  std::vector<int> part(nv, 0);
  std::vector<double> side_d(nv, 0);
  for (uint32_t v = 0; v < nv; ++v) {
    const int g = bound ? vertex_group(mesh.bound[v], bone_group, groups, seed, v) : 0;
    side_d[v] = cuts.slice ? dot(sub(mesh.verts[v], cuts.at), cuts.normal) : 0;
    part[v] = g * 2 + (side_d[v] > 0 ? 1 : 0);
  }
  out.verts.reserve(nv + nv / 8);
  for (uint32_t v = 0; v < nv; ++v)
    out.verts.push_back(GoreVert{v, v, 0, 0, GoreLayer::skin, mesh.verts[v]});
  std::vector<int> vpart(part);

  // Triangles kept whole, split on the plane, or torn out.
  std::vector<int> tpart;
  std::vector<std::array<uint32_t, 2>> open;  // a kept triangle's edges along the plane's cut
  std::unordered_map<uint64_t, uint32_t> cut_vert;
  std::unordered_map<uint64_t, int> torn_edges;
  auto keep = [&](uint32_t a, uint32_t b, uint32_t c, int p) {
    out.tris.insert(out.tris.end(), {a, b, c});
    tpart.push_back(p);
  };
  auto on_edge = [&](uint32_t a, uint32_t b, int side) {
    const uint64_t key = (edge_key(a, b) << 1) | static_cast<uint64_t>(side);
    if (const auto it = cut_vert.find(key); it != cut_vert.end()) return it->second;
    const double t = side_d[a] / (side_d[a] - side_d[b]);
    const uint32_t i = static_cast<uint32_t>(out.verts.size());
    out.verts.push_back(GoreVert{a, b, static_cast<float>(t), 0, GoreLayer::skin,
                                 lerp(mesh.verts[a], mesh.verts[b], t)});
    vpart.push_back((part[a] & ~1) | side);
    cut_vert.emplace(key, i);
    return i;
  };
  for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3) {
    uint32_t i[3] = {mesh.tris[f], mesh.tris[f + 1], mesh.tris[f + 2]};
    if (i[0] >= nv || i[1] >= nv || i[2] >= nv) continue;
    const int g0 = part[i[0]] >> 1, g1 = part[i[1]] >> 1, g2 = part[i[2]] >> 1;
    if (g0 != g1 || g1 != g2) {
      ++out.torn_tris;
      for (int k = 0; k < 3; ++k) ++torn_edges[edge_key(i[k], i[(k + 1) % 3])];
      continue;
    }
    const int s0 = part[i[0]] & 1, s1 = part[i[1]] & 1, s2 = part[i[2]] & 1;
    if (s0 == s1 && s1 == s2) {
      keep(i[0], i[1], i[2], part[i[0]]);
      continue;
    }
    // Turn the triangle (keeping its winding) so its first corner is the one alone on its side.
    while ((part[i[0]] & 1) == (part[i[1]] & 1)) std::rotate(i, i + 1, i + 3);
    if ((part[i[0]] & 1) == (part[i[2]] & 1)) std::rotate(i, i + 1, i + 3);
    const int lone = part[i[0]] & 1, other = lone ^ 1;
    const uint32_t l01 = on_edge(i[0], i[1], lone), l02 = on_edge(i[0], i[2], lone);
    const uint32_t o01 = on_edge(i[0], i[1], other), o02 = on_edge(i[0], i[2], other);
    keep(i[0], l01, l02, part[i[0]]);
    keep(o01, i[1], i[2], part[i[1]]);
    keep(o01, i[2], o02, part[i[1]]);
    open.push_back({l01, l02});
    open.push_back({o02, o01});
  }

  // The parts left joined: by the kept triangles, and by vertices in one place (the mesh's seams).
  const uint32_t n_all = static_cast<uint32_t>(out.verts.size());
  Find find(n_all);
  for (size_t f = 0; f < tpart.size(); ++f) {
    find.join(out.tris[f * 3], out.tris[f * 3 + 1]);
    find.join(out.tris[f * 3], out.tris[f * 3 + 2]);
  }
  {
    double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
    for (const auto& v : out.verts) {
      const double c[3] = {v.at.x, v.at.y, v.at.z};
      for (int k = 0; k < 3; ++k) lo[k] = std::min(lo[k], c[k]), hi[k] = std::max(hi[k], c[k]);
    }
    const double cell = std::max(1e-9, 1e-5 * (hi[0] - lo[0] + hi[1] - lo[1] + hi[2] - lo[2]));
    std::unordered_map<uint64_t, uint32_t> at_place;
    for (uint32_t v = 0; v < n_all; ++v) {
      const auto q = [&](double x, double l) {
        return static_cast<uint64_t>(std::llround((x - l) / cell)) & 0x1FFFFF;
      };
      const uint64_t key = (q(out.verts[v].at.x, lo[0]) << 42) |
                           (q(out.verts[v].at.y, lo[1]) << 21) | q(out.verts[v].at.z, lo[2]);
      const uint64_t k2 = key * 64 + static_cast<uint64_t>(vpart[v] & 63);
      const auto [it, fresh] = at_place.emplace(k2, v);
      if (!fresh) find.join(it->second, v);
    }
  }

  // Each part's size by its triangles' area; the biggest left on the body's side stays the body.
  std::vector<double> area(n_all, 0);
  for (size_t f = 0; f < tpart.size(); ++f) {
    const V& a = out.verts[out.tris[f * 3]].at;
    const V& b = out.verts[out.tris[f * 3 + 1]].at;
    const V& c = out.verts[out.tris[f * 3 + 2]].at;
    area[find.root(out.tris[f * 3])] += 0.5 * len(cross(sub(b, a), sub(c, a)));
  }
  std::vector<uint32_t> roots;
  double total = 0;
  for (uint32_t v = 0; v < n_all; ++v)
    if (find.root(v) == v && area[v] > 0) roots.push_back(v), total += area[v];
  // The body's side of every tear first (what was torn off flies), then by size.
  std::stable_sort(roots.begin(), roots.end(), [&](uint32_t a, uint32_t b) {
    const bool ka = (vpart[a] >> 1) == 0, kb = (vpart[b] >> 1) == 0;
    return ka != kb ? ka : area[a] > area[b];
  });
  std::unordered_map<uint32_t, int> piece_of;
  int pieces = 0;
  for (const uint32_t r : roots) {
    // A sliver left by the ragged edge, or a part past the most a body breaks into, stays on the
    // body.
    const bool small = area[r] < 0.005 * total;
    piece_of[r] = (pieces == 0 || (!small && pieces < kGoreMostPieces)) ? pieces++ : 0;
  }
  out.pieces = std::max(pieces, 1);
  for (uint32_t v = 0; v < n_all; ++v) {
    const auto it = piece_of.find(find.root(v));
    out.verts[v].piece = static_cast<uint8_t>(it == piece_of.end() ? 0 : it->second);
  }
  out.tri_piece.resize(tpart.size());
  for (size_t f = 0; f < tpart.size(); ++f) out.tri_piece[f] = out.verts[out.tris[f * 3]].piece;

  // Each bone goes with the piece holding most of the vertices it carries.
  out.bone_piece.assign(s.bones, 0);
  if (bound) {
    std::vector<int> count(static_cast<size_t>(s.bones) * out.pieces, 0);
    for (uint32_t v = 0; v < nv; ++v)
      if (mesh.bound[v].bone[0] < s.bones)
        ++count[mesh.bound[v].bone[0] * out.pieces + out.verts[v].piece];
    for (int k = 0; k < s.bones; ++k) {
      int best = 0;
      for (int p = 1; p < out.pieces; ++p)
        if (count[k * out.pieces + p] > count[k * out.pieces + best]) best = p;
      out.bone_piece[k] = static_cast<uint8_t>(best);
    }
  }

  // Every opening: a kept triangle's edge that no kept triangle of its piece shares, where a torn
  // triangle was or along the plane.
  std::unordered_map<uint64_t, int> kept_dir;
  for (size_t f = 0; f < tpart.size(); ++f)
    for (int k = 0; k < 3; ++k)
      ++kept_dir[(uint64_t{out.tris[f * 3 + k]} << 32) | out.tris[f * 3 + (k + 1) % 3]];
  for (size_t f = 0; f < tpart.size(); ++f)
    for (int k = 0; k < 3; ++k) {
      const uint32_t a = out.tris[f * 3 + k], b = out.tris[f * 3 + (k + 1) % 3];
      if (a >= nv || b >= nv || !torn_edges.count(edge_key(a, b))) continue;
      if (!kept_dir.count((uint64_t{b} << 32) | a)) open.push_back({a, b});
    }
  // Chained into loops, each closed by rings of rim, flesh and bone round its marrow.
  std::unordered_multimap<uint32_t, size_t> from;
  for (size_t e = 0; e < open.size(); ++e) from.emplace(open[e][0], e);
  std::vector<bool> used(open.size(), false);
  std::vector<uint32_t> loop;
  for (size_t e0 = 0; e0 < open.size(); ++e0) {
    if (used[e0]) continue;
    loop.clear();
    size_t e = e0;
    while (!used[e]) {
      used[e] = true;
      loop.push_back(open[e][0]);
      const auto range = from.equal_range(open[e][1]);
      size_t next = e;
      for (auto it = range.first; it != range.second; ++it)
        if (!used[it->second]) {
          next = it->second;
          break;
        }
      if (next == e) break;
      e = next;
    }
    if (loop.size() < 3 || open[e][1] != loop.front()) continue;
    const uint8_t piece = out.verts[loop.front()].piece;
    V centre{0, 0, 0};
    for (const uint32_t v : loop) centre = add(centre, out.verts[v].at);
    centre = mul(centre, 1.0 / static_cast<double>(loop.size()));
    const uint32_t first = static_cast<uint32_t>(out.verts.size());
    const size_t n = loop.size();
    for (const uint32_t v : loop) {
      const GoreVert g = out.verts[v];
      out.verts.push_back(GoreVert{g.a, g.b, g.t, piece, GoreLayer::rim, g.at});
      out.verts.push_back(
          GoreVert{g.a, g.b, g.t, piece, GoreLayer::flesh, lerp(g.at, centre, kGoreFleshRing)});
      out.verts.push_back(
          GoreVert{g.a, g.b, g.t, piece, GoreLayer::bone, lerp(g.at, centre, kGoreBoneRing)});
    }
    const uint32_t mid = static_cast<uint32_t>(out.verts.size());
    const GoreVert lead = out.verts[loop.front()];
    out.verts.push_back(GoreVert{lead.a, lead.b, lead.t, piece, GoreLayer::marrow, centre});
    // The cap runs each edge the other way from the kept triangle beside it.
    for (size_t k = 0; k < n; ++k) {
      const uint32_t i = first + static_cast<uint32_t>(k * 3);
      const uint32_t j = first + static_cast<uint32_t>(((k + 1) % n) * 3);
      for (uint32_t ring = 0; ring < 2; ++ring) {
        out.tris.insert(out.tris.end(), {j + ring, i + ring, i + ring + 1});
        out.tris.insert(out.tris.end(), {j + ring, i + ring + 1, j + ring + 1});
        out.tri_piece.insert(out.tri_piece.end(), {piece, piece});
      }
      out.tris.insert(out.tris.end(), {j + 2, i + 2, mid});
      out.tri_piece.push_back(piece);
    }
    ++out.caps;
  }
}

}  // namespace shooters_edge::effects
