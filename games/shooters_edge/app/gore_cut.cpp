// A creature's own mesh torn at a joint or sliced by a plane into pieces, each opening capped
// with skin, flesh, bone and marrow (gore_cut.hpp).
//
// ge:summary A creature's mesh cut into pieces: tears at joints, beam slices, components, caps
// ge:keywords r_gore gore_cut tear_bone slice_plane ragged cap pieces components union-find
// ge:skill shooter
// ge:test tests/shooters_edge_gore_cut_test.cpp
#include "shooters_edge/app/gore_cut.hpp"

#include <algorithm>
#include <array>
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

namespace {

// The openings of piece `p`: its skin's edges (triangles with a vertex of its own) that no other
// triangle of its skin meets the other way, chained into loops, each closed by rings of rim, flesh
// and bone round the marrow, its middle domed out.
void close_openings(const GoreMesh& mesh, const std::vector<uint32_t>& same, double wind,
                    GorePiece& piece, std::vector<int>& loop_of, std::vector<V>& behind) {
  std::unordered_map<uint64_t, int> dir;
  std::vector<std::array<uint32_t, 3>> skin;
  for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3) {
    const uint32_t i[3] = {mesh.tris[f], mesh.tris[f + 1], mesh.tris[f + 2]};
    if (i[0] >= same.size() || i[1] >= same.size() || i[2] >= same.size()) continue;
    if (piece.role[i[0]] != GoreRole::own && piece.role[i[1]] != GoreRole::own &&
        piece.role[i[2]] != GoreRole::own)
      continue;
    skin.push_back({i[0], i[1], i[2]});
    for (int k = 0; k < 3; ++k) ++dir[(uint64_t{same[i[k]]} << 32) | same[i[(k + 1) % 3]]];
  }
  std::vector<std::array<uint32_t, 2>> open;  // mesh vertices, the skin's way round
  for (const auto& t : skin)
    for (int k = 0; k < 3; ++k) {
      const uint32_t a = t[k], b = t[(k + 1) % 3];
      if (piece.role[a] == GoreRole::own && piece.role[b] == GoreRole::own) continue;
      if (same[a] == same[b] || dir.count((uint64_t{same[b]} << 32) | same[a])) continue;
      open.push_back({a, b});
    }
  std::unordered_multimap<uint32_t, size_t> from;
  for (size_t e = 0; e < open.size(); ++e) from.emplace(same[open[e][0]], e);
  std::vector<bool> used(open.size(), false);
  std::vector<uint32_t> loop;
  for (size_t e0 = 0; e0 < open.size(); ++e0) {
    if (used[e0]) continue;
    loop.clear();
    size_t e = e0;
    while (!used[e]) {
      used[e] = true;
      loop.push_back(open[e][0]);
      const auto range = from.equal_range(same[open[e][1]]);
      size_t next = e;
      for (auto it = range.first; it != range.second; ++it)
        if (!used[it->second]) {
          next = it->second;
          break;
        }
      if (next == e) break;
      e = next;
    }
    if (loop.size() < 3 || same[open[e][1]] != same[loop.front()]) continue;
    // The loop's middle, its size and the way out of the piece (its skin runs the loop one way).
    V centre{0, 0, 0}, out{0, 0, 0};
    for (const uint32_t v : loop) centre = add(centre, piece.at[v]);
    centre = mul(centre, 1.0 / static_cast<double>(loop.size()));
    double size = 0;
    for (size_t k = 0; k < loop.size(); ++k) {
      const V& a = piece.at[loop[k]];
      const V& b = piece.at[loop[(k + 1) % loop.size()]];
      out = add(out, cross(sub(a, centre), sub(b, centre)));
      size += len(sub(a, centre)) / static_cast<double>(loop.size());
    }
    // The skin runs the loop round the way out of the piece (by the mesh's winding), the cap the
    // other way.
    const V dome = mul(unit_or(out, V{0, 0, 0}), -wind * kGoreDome * size);
    // What the cap hides: the point as far behind its rim as its middle stands out.
    for (const uint32_t v : loop) loop_of[v] = static_cast<int>(behind.size());
    behind.push_back(sub(centre, dome));
    const uint32_t first = static_cast<uint32_t>(piece.cap.size());
    const size_t n = loop.size();
    for (const uint32_t v : loop) {
      const V& at = piece.at[v];
      piece.cap.push_back(GoreCapVert{at, GoreLayer::rim, v});
      piece.cap.push_back(GoreCapVert{
          add(lerp(at, centre, kGoreFleshRing), mul(dome, kGoreFleshRing)), GoreLayer::flesh, v});
      piece.cap.push_back(GoreCapVert{
          add(lerp(at, centre, kGoreBoneRing), mul(dome, kGoreBoneRing)), GoreLayer::bone, v});
    }
    const uint32_t mid = static_cast<uint32_t>(piece.cap.size());
    piece.cap.push_back(GoreCapVert{add(centre, dome), GoreLayer::marrow, loop.front()});
    // Each edge the other way from the skin's triangle beside it.
    for (size_t k = 0; k < n; ++k) {
      const uint32_t i = first + static_cast<uint32_t>(k * 3);
      const uint32_t j = first + static_cast<uint32_t>(((k + 1) % n) * 3);
      for (uint32_t ring = 0; ring < 2; ++ring) {
        piece.cap_tris.insert(piece.cap_tris.end(), {j + ring, i + ring, i + ring + 1});
        piece.cap_tris.insert(piece.cap_tris.end(), {j + ring, i + ring + 1, j + ring + 1});
      }
      piece.cap_tris.insert(piece.cap_tris.end(), {j + 2, i + 2, mid});
    }
    ++piece.caps;
  }
}

}  // namespace

void gore_cut(const GoreBody& body, const GoreMesh& mesh, const GoreCuts& cuts, uint32_t seed,
              GoreCut& out) {
  out = GoreCut{};
  const auto& s = *body.shape;
  const uint32_t nv = static_cast<uint32_t>(mesh.verts.size());
  int groups = 1;
  const std::vector<int> bone_group = bone_groups(s, cuts.torn, groups);
  const bool bound = mesh.bound.size() == nv;

  // Each vertex's part: its group, and its side of the plane.
  std::vector<int> part(nv, 0);
  std::vector<double> side_d(nv, 0);
  for (uint32_t v = 0; v < nv; ++v) {
    const int g = bound ? vertex_group(mesh.bound[v], bone_group, groups, seed, v) : 0;
    side_d[v] = cuts.slice ? dot(sub(mesh.verts[v], cuts.at), cuts.normal) : 0;
    part[v] = g * 2 + (side_d[v] > 0 ? 1 : 0);
  }

  // Vertices in one place (the mesh's seams) are one corner: `same` names each by the first.
  std::vector<uint32_t> same(nv);
  {
    double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
    for (const V& v : mesh.verts) {
      const double c[3] = {v.x, v.y, v.z};
      for (int k = 0; k < 3; ++k) lo[k] = std::min(lo[k], c[k]), hi[k] = std::max(hi[k], c[k]);
    }
    const double cell = std::max(1e-9, 1e-5 * (hi[0] - lo[0] + hi[1] - lo[1] + hi[2] - lo[2]));
    const auto q = [&](double x, double l) {
      return static_cast<uint64_t>(std::llround((x - l) / cell)) & 0x1FFFFF;
    };
    std::unordered_map<uint64_t, uint32_t> at_place;
    for (uint32_t v = 0; v < nv; ++v) {
      const V& p = mesh.verts[v];
      const uint64_t key = (q(p.x, lo[0]) << 42) | (q(p.y, lo[1]) << 21) | q(p.z, lo[2]);
      same[v] = at_place.emplace(key, v).first->second;
      part[v] = part[same[v]];  // a seam's copies go together
    }
  }

  // The parts left joined: the triangles whole in one part, and the seams.
  Find find(nv);
  std::vector<double> area(nv, 0);
  for (uint32_t v = 0; v < nv; ++v) find.join(v, same[v]);
  for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3) {
    const uint32_t a = mesh.tris[f], b = mesh.tris[f + 1], c = mesh.tris[f + 2];
    if (a >= nv || b >= nv || c >= nv) continue;
    if (part[a] != part[b] || part[b] != part[c]) {
      ++out.torn_tris;
      continue;
    }
    find.join(a, b);
    find.join(a, c);
  }
  for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3) {
    const uint32_t a = mesh.tris[f], b = mesh.tris[f + 1], c = mesh.tris[f + 2];
    if (a >= nv || b >= nv || c >= nv || part[a] != part[b] || part[b] != part[c]) continue;
    const V& pa = mesh.verts[a];
    area[find.root(a)] += 0.5 * len(cross(sub(mesh.verts[b], pa), sub(mesh.verts[c], pa)));
  }
  std::vector<uint32_t> roots;
  double total = 0;
  for (uint32_t v = 0; v < nv; ++v)
    if (find.root(v) == v && area[v] > 0) roots.push_back(v), total += area[v];
  // The body's side of every tear first (what was torn off flies), then by size.
  std::stable_sort(roots.begin(), roots.end(), [&](uint32_t a, uint32_t b) {
    const bool ka = (part[a] >> 1) == 0, kb = (part[b] >> 1) == 0;
    return ka != kb ? ka : area[a] > area[b];
  });
  std::unordered_map<uint32_t, int> piece_of;
  const int most = std::clamp(cuts.most, 1, kGoreMostPieces);
  int pieces = 0;
  for (const uint32_t r : roots) {
    // A sliver left by the ragged edge, or a part past the most a body breaks into, stays on the
    // body.
    const bool small = area[r] < 0.005 * total;
    piece_of[r] = (pieces == 0 || (!small && pieces < most)) ? pieces++ : 0;
  }
  out.pieces = std::max(pieces, 1);
  out.vert_piece.resize(nv);
  for (uint32_t v = 0; v < nv; ++v) {
    const auto it = piece_of.find(find.root(v));
    out.vert_piece[v] = static_cast<uint8_t>(it == piece_of.end() ? 0 : it->second);
  }

  // Each bone goes with the piece holding most of the vertices it carries.
  out.bone_piece.assign(s.bones, 0);
  if (bound) {
    std::vector<int> count(static_cast<size_t>(s.bones) * out.pieces, 0);
    for (uint32_t v = 0; v < nv; ++v)
      if (mesh.bound[v].bone[0] < s.bones)
        ++count[mesh.bound[v].bone[0] * out.pieces + out.vert_piece[v]];
    for (int k = 0; k < s.bones; ++k) {
      int best = 0;
      for (int p = 1; p < out.pieces; ++p)
        if (count[k * out.pieces + p] > count[k * out.pieces + best]) best = p;
      out.bone_piece[k] = static_cast<uint8_t>(best);
    }
  }

  // The way the mesh's triangles wind: +1 when they face out of it.
  double wind = 0;
  {
    V mid{0, 0, 0};
    for (const V& v : mesh.verts) mid = add(mid, v);
    mid = mul(mid, 1.0 / std::max<double>(nv, 1));
    for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3) {
      const uint32_t a = mesh.tris[f], b = mesh.tris[f + 1], c = mesh.tris[f + 2];
      if (a >= nv || b >= nv || c >= nv) continue;
      const V n = cross(sub(mesh.verts[b], mesh.verts[a]), sub(mesh.verts[c], mesh.verts[a]));
      wind += dot(n, sub(add(add(mesh.verts[a], mesh.verts[b]), mesh.verts[c]), mul(mid, 3)));
    }
    wind = wind < 0 ? -1 : 1;
  }
  // Each piece's pose: its own vertices where they are; another piece's next to it laid on the cut,
  // where their edges cross the plane or halfway along a torn edge; the rest folded into its
  // middle.
  std::vector<std::vector<uint32_t>> next(nv);
  for (size_t f = 0; f + 2 < mesh.tris.size(); f += 3)
    for (int k = 0; k < 3; ++k) {
      const uint32_t a = mesh.tris[f + k], b = mesh.tris[f + (k + 1) % 3];
      if (a >= nv || b >= nv) continue;
      next[a].push_back(b);
      next[b].push_back(a);
    }
  out.piece.resize(out.pieces);
  for (int p = 0; p < out.pieces; ++p) {
    GorePiece& piece = out.piece[p];
    piece.role.assign(nv, GoreRole::gone);
    piece.at.assign(mesh.verts.begin(), mesh.verts.end());
    V middle{0, 0, 0};
    int owned = 0;
    for (uint32_t v = 0; v < nv; ++v)
      if (out.vert_piece[v] == p) {
        piece.role[v] = GoreRole::own;
        middle = add(middle, mesh.verts[v]);
        ++owned;
      }
    middle = mul(middle, 1.0 / std::max(owned, 1));
    for (uint32_t v = 0; v < nv; ++v) {
      if (piece.role[v] == GoreRole::own) continue;
      V sum{0, 0, 0};
      int n = 0;
      for (const uint32_t a : next[v]) {
        if (out.vert_piece[a] != p) continue;
        const bool crosses = cuts.slice && (side_d[a] > 0) != (side_d[v] > 0);
        const double t = crosses ? side_d[a] / (side_d[a] - side_d[v]) : 0.5;
        sum = add(sum, lerp(mesh.verts[a], mesh.verts[v], t));
        ++n;
      }
      if (n > 0) {
        piece.role[v] = GoreRole::rim;
        piece.at[v] = mul(sum, 1.0 / n);
      } else {
        piece.at[v] = middle;
      }
    }
    // A seam's copies stand together: a copy with no neighbour of the piece takes its twin's place.
    for (uint32_t v = 0; v < nv; ++v)
      if (piece.role[v] == GoreRole::gone && piece.role[same[v]] == GoreRole::rim) {
        piece.role[v] = GoreRole::rim;
        piece.at[v] = piece.at[same[v]];
      }
    for (uint32_t v = 0; v < nv; ++v)
      if (piece.role[same[v]] == GoreRole::gone && piece.role[v] == GoreRole::rim) {
        piece.role[same[v]] = GoreRole::rim;
        piece.at[same[v]] = piece.at[v];
      }
    std::vector<int> loop_of(nv, -1);
    std::vector<V> behind;
    close_openings(mesh, same, wind, piece, loop_of, behind);
    // The rest of the mesh folded behind the cap of the opening it lies beyond (the nearest rim
    // along the mesh), so whatever it draws stays inside the piece, under the cap.
    std::vector<uint32_t> queue;
    for (uint32_t v = 0; v < nv; ++v)
      if (piece.role[v] == GoreRole::rim && loop_of[v] >= 0) queue.push_back(v);
    for (size_t q = 0; q < queue.size(); ++q)
      for (const uint32_t w : next[queue[q]])
        if (piece.role[w] == GoreRole::gone && loop_of[w] < 0) {
          loop_of[w] = loop_of[queue[q]];
          piece.at[w] = behind[static_cast<size_t>(loop_of[w])];
          queue.push_back(w);
        }
    for (uint32_t v = 0; v < nv; ++v)  // across the mesh's seams
      if (piece.role[v] == GoreRole::gone && loop_of[v] < 0 && loop_of[same[v]] >= 0)
        piece.at[v] = behind[static_cast<size_t>(loop_of[same[v]])];
    out.caps += piece.caps;
  }
}

}  // namespace shooters_edge::effects
