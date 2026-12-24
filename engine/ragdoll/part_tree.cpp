// The parts of a mesh off its frames: the welded vertices merged into rigid parts by the rise in
// their rigid fit's mismatch (each part's sums kept, so a merge's fit is a sum and a 4x4 eigen
// problem a frame), the joints solved by least squares, and the cheapest tree.
//
// ge:summary Rigid parts merged by fit, the point each two turn about, the cheapest tree of them
// ge:keywords ragdoll part_tree rigid-parts merge joints kruskal horn eigen repeated-squaring weld
// ge:skill assets
// ge:test tests/ragdoll_part_tree_test.cpp
#include "ragdoll/part_tree.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>
#include <utility>

#include "core/quat.hpp"
#include "detail/vec.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::dot;
using detail::length;
using detail::mul;
using detail::sub;

// Joints between parts the mesh does not join cost this many times more in the tree.
constexpr double kApartCost = 3;
// How hard a joint is drawn to the skin between its parts.
constexpr double kNearPull = 1e-3;

// A part's rigid motion from the marked frame to another: the turn, and where its centre goes.
struct Motion {
  core::Quat turn = core::identity();
  Vec3 from_centre{0, 0, 0}, to_centre{0, 0, 0};
};

// Squarings of the shifted matrix in `top_eigen`: the top eigenvector's share grows as the power
// 2^k of its eigenvalue's lead over the next.
constexpr int kSquarings = 28;

// The top eigenvector of the symmetric 4x4 `n` (into `vec`, unit) and its eigenvalue. Shifted by
// its largest absolute row sum so no eigenvalue is negative, the matrix is squared over and over
// (scaled to keep it finite): what is left is the top eigenvector's outer product, so its largest
// column is that vector; one step of the plain matrix then refines it, and the eigenvalue is its
// Rayleigh quotient. Exact arithmetic and sqrt.
double top_eigen(const double n[4][4], double vec[4]) {
  double shift = 0;
  for (int r = 0; r < 4; ++r) {
    double row = 0;
    for (int c = 0; c < 4; ++c) row += n[r][c] < 0 ? -n[r][c] : n[r][c];
    shift = row > shift ? row : shift;
  }
  double m[4][4], sq[4][4];
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) m[r][c] = n[r][c] + (r == c ? shift : 0);
  for (int k = 0; k < kSquarings; ++k) {
    double big = 0;
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 4; ++c) {
        double x = 0;
        for (int i = 0; i < 4; ++i) x += m[r][i] * m[i][c];
        sq[r][c] = x;
        big = (x < 0 ? -x : x) > big ? (x < 0 ? -x : x) : big;
      }
    if (!(big > 0)) break;
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 4; ++c) m[r][c] = sq[r][c] / big;
  }
  int col = 0;
  double best = -1;
  for (int c = 0; c < 4; ++c) {
    const double l2 = m[0][c] * m[0][c] + m[1][c] * m[1][c] + m[2][c] * m[2][c] + m[3][c] * m[3][c];
    if (l2 > best) best = l2, col = c;
  }
  double v[4] = {1, 0, 0, 0};
  if (best > 0)
    for (int r = 0; r < 4; ++r) v[r] = m[r][col];
  // One step of the shifted matrix, then unit length.
  double w[4];
  for (int r = 0; r < 4; ++r) {
    w[r] = shift * v[r];
    for (int c = 0; c < 4; ++c) w[r] += n[r][c] * v[c];
  }
  double len = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2] + w[3] * w[3]);
  if (!(len > 0)) w[0] = 1, w[1] = w[2] = w[3] = 0, len = 1;
  for (int r = 0; r < 4; ++r) vec[r] = w[r] / len;
  double quotient = 0;
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < 4; ++c) quotient += vec[r] * n[r][c] * vec[c];
  return quotient;
}

// Horn's best turn for the centred spread `s` (s[3 i + j] = sum of from_i to_j): the most the turn
// can bring the two sets into line (sum of to . turn(from)), and the turn.
double horn(const double s[9], core::Quat* turn) {
  const double xx = s[0], xy = s[1], xz = s[2], yx = s[3], yy = s[4], yz = s[5], zx = s[6],
               zy = s[7], zz = s[8];
  double n[4][4] = {{xx + yy + zz, yz - zy, zx - xz, xy - yx},
                    {yz - zy, xx - yy - zz, xy + yx, zx + xz},
                    {zx - xz, xy + yx, -xx + yy - zz, yz + zy},
                    {xy - yx, zx + xz, yz + zy, -xx - yy + zz}};
  double v[4];
  const double most = top_eigen(n, v);
  if (turn) {
    core::Quat q{v[1], v[2], v[3], v[0]};
    if (q.w < 0) q = core::Quat{-q.x, -q.y, -q.z, -q.w};
    core::normalize(q);
    *turn = q;
  }
  return most;
}

// A cluster's sums: its count, the sum and square sum of its first-frame places, and for each frame
// read the sum and square sum of its places there and the spread sum p_i q_j.
constexpr int kHead = 4, kPerFrame = 13;

struct Sums {
  int32_t frames = 0;
  std::vector<double> d;
  void init(int32_t k) {
    frames = k;
    d.assign(kHead + kPerFrame * k, 0);
  }
  void add_point(const Vec3& p, int32_t k, const Vec3& q) {
    double* f = &d[kHead + kPerFrame * k];
    f[0] += q.x, f[1] += q.y, f[2] += q.z;
    f[3] += dot(q, q);
    const double pi[3] = {p.x, p.y, p.z}, qj[3] = {q.x, q.y, q.z};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) f[4 + 3 * i + j] += pi[i] * qj[j];
  }
  void add_rest(const Vec3& p) {
    d[0] += 1;
    d[1] += p.x, d[2] += p.y, d[3] += p.z;
  }
  double n() const { return d[0]; }
  Vec3 rest_sum() const { return {d[1], d[2], d[3]}; }
};

// The cluster's rest square sum is kept outside `Sums::d` (frame 0's square sum is the same).
double rest_square(const Sums& s) { return s.d[kHead + 3]; }

// The centred spread of frame `k`.
void centred(const Sums& s, int32_t k, double out[9]) {
  const double* f = &s.d[kHead + kPerFrame * k];
  const double n = s.n();
  const double p[3] = {s.d[1], s.d[2], s.d[3]}, q[3] = {f[0], f[1], f[2]};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) out[3 * i + j] = f[4 + 3 * i + j] - p[i] * q[j] / n;
}

// The sum over the frames read of the squared distances left once each frame's best rigid motion
// carries the first frame's places onto that frame's.
double residual(const Sums& s) {
  const double n = s.n();
  if (n < 2) return 0;
  const Vec3 sp = s.rest_sum();
  const double rest = rest_square(s) - dot(sp, sp) / n;
  double r = 0;
  for (int32_t k = 1; k < s.frames; ++k) {
    const double* f = &s.d[kHead + kPerFrame * k];
    const Vec3 sq{f[0], f[1], f[2]};
    double c[9];
    centred(s, k, c);
    const double e = rest + f[3] - dot(sq, sq) / n - 2 * horn(c, nullptr);
    r += e > 0 ? e : 0;
  }
  return r;
}

// Frame `k`'s rigid motion of the cluster.
Motion motion_of(const Sums& s, int32_t k) {
  Motion m;
  const double n = s.n();
  const double* f = &s.d[kHead + kPerFrame * k];
  m.from_centre = mul(s.rest_sum(), 1 / n);
  m.to_centre = mul(Vec3{f[0], f[1], f[2]}, 1 / n);
  double c[9];
  centred(s, k, c);
  horn(c, &m.turn);
  return m;
}

// The clustering: welded vertices (nodes) merged into parts.
struct Clusters {
  int32_t frames = 0;
  std::vector<Sums> sums;
  std::vector<double> res;
  std::vector<int32_t> verts;  // original vertices in each
  std::vector<std::vector<int32_t>> nb, members;
  std::vector<int32_t> version;
  std::vector<bool> alive;
  Sums scratch;

  // The rise in mismatch merging `a` and `b` would bring: the mean squared mismatch a frame between
  // the two.
  double cost(int32_t a, int32_t b) {
    scratch.d = sums[a].d;
    for (size_t i = 0; i < scratch.d.size(); ++i) scratch.d[i] += sums[b].d[i];
    scratch.frames = frames;
    const double na = sums[a].n(), nb2 = sums[b].n();
    const double rise = residual(scratch) - res[a] - res[b];
    const double frames_m = frames > 1 ? frames - 1 : 1;
    return (rise > 0 ? rise : 0) * (na + nb2) / (na * nb2 * frames_m);
  }

  void merge(int32_t a, int32_t b) {
    if (b < a) std::swap(a, b);
    for (size_t i = 0; i < sums[a].d.size(); ++i) sums[a].d[i] += sums[b].d[i];
    res[a] = residual(sums[a]);
    verts[a] += verts[b];
    members[a].insert(members[a].end(), members[b].begin(), members[b].end());
    members[b].clear();
    for (const int32_t x : nb[b]) {
      if (x == a) continue;
      auto& l = nb[x];
      std::replace(l.begin(), l.end(), b, a);
      std::sort(l.begin(), l.end());
      l.erase(std::unique(l.begin(), l.end()), l.end());
      nb[a].push_back(x);
    }
    auto& la = nb[a];
    la.erase(std::remove(la.begin(), la.end(), b), la.end());
    std::sort(la.begin(), la.end());
    la.erase(std::unique(la.begin(), la.end()), la.end());
    nb[b].clear();
    alive[b] = false;
    ++version[a];
    ++version[b];
  }

  int32_t count() const {
    int32_t c = 0;
    for (const bool x : alive) c += x ? 1 : 0;
    return c;
  }

  // The cheapest pair to merge: neighbours, or any two where `a` has none.
  bool cheapest(int32_t* a, int32_t* b, int32_t only = -1) {
    double best = std::numeric_limits<double>::max();
    bool found = false;
    for (int32_t i = 0; i < static_cast<int32_t>(alive.size()); ++i) {
      if (!alive[i] || (only >= 0 && i != only)) continue;
      std::vector<int32_t> cands = nb[i];
      if (cands.empty())
        for (int32_t j = 0; j < static_cast<int32_t>(alive.size()); ++j)
          if (alive[j] && j != i) cands.push_back(j);
      for (const int32_t j : cands) {
        if (only < 0 && j < i && !nb[i].empty()) continue;
        const double c = cost(i, j);
        if (c < best) best = c, *a = i, *b = j, found = true;
      }
    }
    return found;
  }
};

struct HeapEntry {
  double cost;
  int32_t a, b, va, vb;
};
bool later(const HeapEntry& x, const HeapEntry& y) {
  return std::tie(x.cost, x.a, x.b) > std::tie(y.cost, y.a, y.b);
}

// The 3x3 system `a x = b` by elimination, the largest pivot first; false when `a` is singular.
bool solve3(const double a[3][3], const Vec3& b, Vec3* x) {
  double row[3][4] = {{a[0][0], a[0][1], a[0][2], b.x},
                      {a[1][0], a[1][1], a[1][2], b.y},
                      {a[2][0], a[2][1], a[2][2], b.z}};
  for (int col = 0; col < 3; ++col) {
    int pivot = col;
    for (int r = col + 1; r < 3; ++r)
      if ((row[r][col] < 0 ? -row[r][col] : row[r][col]) >
          (row[pivot][col] < 0 ? -row[pivot][col] : row[pivot][col]))
        pivot = r;
    const double head = row[pivot][col];
    if (!(head > 1e-300 || head < -1e-300)) return false;
    if (pivot != col)
      for (int k = 0; k < 4; ++k) std::swap(row[pivot][k], row[col][k]);
    for (int r = 0; r < 3; ++r) {
      if (r == col) continue;
      const double f = row[r][col] / head;
      for (int k = col; k < 4; ++k) row[r][k] -= f * row[col][k];
    }
  }
  *x = {row[0][3] / row[0][0], row[1][3] / row[1][1], row[2][3] / row[2][2]};
  return true;
}

// The turn as a matrix's columns.
void matrix_of(const core::Quat& q, double m[3][3]) {
  const Vec3 c[3] = {core::rotate(q, {1, 0, 0}), core::rotate(q, {0, 1, 0}),
                     core::rotate(q, {0, 0, 1})};
  for (int j = 0; j < 3; ++j) {
    m[0][j] = c[j].x;
    m[1][j] = c[j].y;
    m[2][j] = c[j].z;
  }
}

// The point two parts carry alike over the frames (least squares over their rigid motions, one
// motion a frame each), pulled toward `near` by `kNearPull` of the system's mean diagonal: a joint
// the frames never bend sits at `near`. `rms` is what is left a frame, in the mesh's units.
struct SharedPoint {
  Vec3 at{0, 0, 0};
  double rms = 0;
};
SharedPoint shared_point(const std::vector<Motion>& a, const std::vector<Motion>& b,
                         const Vec3& near) {
  const int32_t kf = static_cast<int32_t>(a.size());
  double g[3][3] = {};
  Vec3 h{0, 0, 0};
  std::vector<std::array<double, 12>> rows(kf);
  for (int32_t k = 0; k < kf; ++k) {
    double ra[3][3], rb[3][3];
    const Motion& ma = a[k];
    const Motion& mb = b[k];
    matrix_of(ma.turn, ra);
    matrix_of(mb.turn, rb);
    // T(x) = R x + t, t = to - R from.
    const Vec3 ta = sub(ma.to_centre, core::rotate(ma.turn, ma.from_centre));
    const Vec3 tb = sub(mb.to_centre, core::rotate(mb.turn, mb.from_centre));
    const Vec3 dt = sub(ta, tb);
    double m[3][3];
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) m[i][j] = ra[i][j] - rb[i][j];
    const double dv[3] = {dt.x, dt.y, dt.z};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        for (int r = 0; r < 3; ++r) g[i][j] += m[r][i] * m[r][j];
    double hh[3] = {h.x, h.y, h.z};
    for (int i = 0; i < 3; ++i)
      for (int r = 0; r < 3; ++r) hh[i] += m[r][i] * dv[r];
    h = {hh[0], hh[1], hh[2]};
    for (int i = 0; i < 3; ++i) {
      for (int j = 0; j < 3; ++j) rows[k][3 * i + j] = m[i][j];
      rows[k][9 + i] = dv[i];
    }
  }
  const double lambda = kNearPull * (g[0][0] + g[1][1] + g[2][2]) / 3 + 1e-9 * kf;
  for (int i = 0; i < 3; ++i) g[i][i] += lambda;
  SharedPoint out;
  out.at = near;
  solve3(g, sub(mul(near, lambda), h), &out.at);
  double r = 0;
  for (int32_t k = 0; k < kf; ++k) {
    const auto& w = rows[k];
    for (size_t i = 0; i < 3; ++i) {
      const double e =
          w[3 * i] * out.at.x + w[3 * i + 1] * out.at.y + w[3 * i + 2] * out.at.z + w[9 + i];
      r += e * e;
    }
  }
  out.rms = kf > 0 ? std::sqrt(r / kf) : 0;
  return out;
}

// The frames `part_tree` reads: the marked one, then the mesh's own, spread evenly over them.
struct Read {
  const MeshFrames& mesh;
  std::vector<int32_t> frame;
  int32_t count() const { return static_cast<int32_t>(frame.size()); }
  Vec3 at(int32_t k, int32_t v) const {
    return mesh.at[static_cast<size_t>(frame[k]) * mesh.verts + v];
  }
  Vec3 rest(int32_t v) const { return at(0, v); }
};

Read read_frames(const MeshFrames& mesh, int32_t most) {
  const int32_t kf = std::min(mesh.frames + 1, std::max(most, 2));
  Read r{mesh, {mesh.marked}};
  for (int32_t k = 1; k < kf; ++k)
    r.frame.push_back(static_cast<int32_t>(static_cast<int64_t>(k) * mesh.frames / (kf - 1)) - 1);
  return r;
}

// `use(i, j)` for every edge of the mesh, once a triangle that has it.
template <class Use>
void each_edge(const MeshFrames& mesh, Use use) {
  const auto nv = static_cast<uint32_t>(mesh.verts);
  for (size_t t = 0; t + 2 < mesh.tris.size(); t += 3)
    for (size_t e = 0; e < 3; ++e) {
      const uint32_t i = mesh.tris[t + e], j = mesh.tris[t + (e + 1) % 3];
      if (i < nv && j < nv) use(static_cast<int32_t>(i), static_cast<int32_t>(j));
    }
}

// Vertices at one place in every frame read are one node: each vertex's node into `node`; answers
// a vertex of each.
std::vector<int32_t> weld(const Read& r, std::vector<int32_t>& node) {
  const int32_t nv = r.mesh.verts;
  std::vector<int32_t> order(nv), rep;
  for (int32_t v = 0; v < nv; ++v) order[v] = v;
  auto before = [&](int32_t i, int32_t j) {
    for (int32_t k = 0; k < r.count(); ++k) {
      const Vec3 a = r.at(k, i), b = r.at(k, j);
      if (a.x != b.x) return a.x < b.x;
      if (a.y != b.y) return a.y < b.y;
      if (a.z != b.z) return a.z < b.z;
    }
    return false;
  };
  std::stable_sort(order.begin(), order.end(), before);
  node.assign(nv, 0);
  for (int32_t i = 0; i < nv; ++i) {
    if (i == 0 || before(order[i - 1], order[i])) rep.push_back(order[i]);
    node[order[i]] = static_cast<int32_t>(rep.size()) - 1;
  }
  return rep;
}

// Every node a cluster of its own, with its neighbours along the mesh's edges.
Clusters nodes_of(const Read& r, const std::vector<int32_t>& node,
                  const std::vector<int32_t>& rep) {
  Clusters c;
  c.frames = r.count();
  const size_t n = rep.size();
  c.sums.resize(n);
  c.res.assign(n, 0);
  c.verts.assign(n, 0);
  c.nb.resize(n);
  c.members.resize(n);
  c.version.assign(n, 0);
  c.alive.assign(n, true);
  for (size_t m = 0; m < n; ++m) {
    Sums& s = c.sums[m];
    s.init(c.frames);
    const Vec3 p = r.rest(rep[m]);
    s.add_rest(p);
    for (int32_t k = 0; k < c.frames; ++k) s.add_point(p, k, r.at(k, rep[m]));
    c.members[m].push_back(static_cast<int32_t>(m));
  }
  for (const int32_t m : node) ++c.verts[m];
  each_edge(r.mesh, [&](int32_t i, int32_t j) {
    const int32_t a = node[i], b = node[j];
    if (a != b) c.nb[a].push_back(b), c.nb[b].push_back(a);
  });
  for (auto& l : c.nb) {
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
  }
  return c;
}

// The cheapest neighbours merged while their mismatch stays under `bar`, then parts of under
// `least` vertices into their cheapest neighbour (the smallest first), then the cheapest two until
// a tree can hold them.
void merge_all(Clusters& c, double bar, double least) {
  const int32_t n = static_cast<int32_t>(c.alive.size());
  std::vector<HeapEntry> heap;
  for (int32_t a = 0; a < n; ++a)
    for (const int32_t b : c.nb[a])
      if (a < b) heap.push_back({c.cost(a, b), a, b, 0, 0});
  std::make_heap(heap.begin(), heap.end(), later);
  while (!heap.empty()) {
    std::pop_heap(heap.begin(), heap.end(), later);
    const HeapEntry e = heap.back();
    heap.pop_back();
    if (!c.alive[e.a] || !c.alive[e.b] || c.version[e.a] != e.va || c.version[e.b] != e.vb)
      continue;
    if (e.cost > bar) break;
    c.merge(e.a, e.b);
    const int32_t m = std::min(e.a, e.b);
    for (const int32_t x : c.nb[m]) {
      const int32_t lo = std::min(m, x), hi = std::max(m, x);
      heap.push_back({c.cost(lo, hi), lo, hi, c.version[lo], c.version[hi]});
      std::push_heap(heap.begin(), heap.end(), later);
    }
  }
  int32_t a = 0, b = 0;
  while (c.count() > 1) {
    int32_t small = -1;
    for (int32_t i = 0; i < n; ++i)
      if (c.alive[i] && c.verts[i] < least && (small < 0 || c.verts[i] < c.verts[small])) small = i;
    if (small < 0 || !c.cheapest(&a, &b, small)) break;
    c.merge(a, b);
  }
  while (c.count() > kTreeParts && c.cheapest(&a, &b)) c.merge(a, b);
}

// Each vertex's part: the clusters left, numbered in the order of their first vertex; answers the
// cluster of each part.
std::vector<int32_t> number_parts(const Clusters& c, const std::vector<int32_t>& node,
                                  std::vector<uint8_t>& part) {
  std::vector<int32_t> of_node(node.size()), cluster, number(c.alive.size(), -1);
  for (size_t i = 0; i < c.alive.size(); ++i)
    for (const int32_t m : c.members[i]) of_node[m] = static_cast<int32_t>(i);
  part.clear();
  for (const int32_t m : node) {
    int32_t& p = number[of_node[m]];
    if (p < 0) p = static_cast<int32_t>(cluster.size()), cluster.push_back(of_node[m]);
    part.push_back(static_cast<uint8_t>(p));
  }
  return cluster;
}

struct Pair {
  double cost;
  int32_t a, b;
  Vec3 at;
};

// Every two parts' joint and what it costs the tree, the cheapest first.
std::vector<Pair> joints_of(const Read& r, const std::vector<uint8_t>& part,
                            const std::vector<std::vector<Motion>>& motion, double size) {
  const size_t np = motion.size();
  std::vector<Vec3> seam(np * np, Vec3{0, 0, 0});  // the skin between two parts, summed
  std::vector<int32_t> seams(np * np, 0);
  each_edge(r.mesh, [&](int32_t i, int32_t j) {
    const size_t a = std::min(part[i], part[j]), b = std::max(part[i], part[j]);
    if (a == b) return;
    seam[a * np + b] = add(seam[a * np + b], mul(add(r.rest(i), r.rest(j)), 0.5));
    ++seams[a * np + b];
  });
  std::vector<std::vector<int32_t>> verts(np);
  for (size_t v = 0; v < part.size(); ++v) verts[part[v]].push_back(static_cast<int32_t>(v));
  std::vector<Pair> pairs;
  for (size_t a = 0; a < np; ++a)
    for (size_t b = a + 1; b < np; ++b) {
      const int32_t n = seams[a * np + b];
      Vec3 near = n > 0 ? mul(seam[a * np + b], 1.0 / n) : Vec3{0, 0, 0};
      double best = n > 0 ? -1 : std::numeric_limits<double>::max();
      if (n == 0)
        for (const int32_t i : verts[a])
          for (const int32_t j : verts[b]) {
            const Vec3 d = sub(r.rest(i), r.rest(j));
            if (dot(d, d) < best) best = dot(d, d), near = mul(add(r.rest(i), r.rest(j)), 0.5);
          }
      const SharedPoint s = shared_point(motion[a], motion[b], near);
      pairs.push_back({s.rms / size * (n > 0 ? 1 : kApartCost), static_cast<int32_t>(a),
                       static_cast<int32_t>(b), s.at});
    }
  std::stable_sort(pairs.begin(), pairs.end(),
                   [](const Pair& x, const Pair& y) { return x.cost < y.cost; });
  return pairs;
}

// The cheapest pairs that join every part, hung from part 0.
void hang(const std::vector<Pair>& pairs, PartTree& t) {
  std::array<int32_t, kTreeParts> group{};
  for (int32_t p = 0; p < kTreeParts; ++p) group[p] = p;
  std::vector<Pair> kept;
  for (const Pair& pr : pairs) {
    const int32_t from = group[pr.a], to = group[pr.b];
    if (from == to) continue;
    for (int32_t& g : group)
      if (g == from) g = to;
    kept.push_back(pr);
  }
  t.parent.fill(-1);
  std::vector<int32_t> next{0};
  for (size_t i = 0; i < next.size(); ++i) {
    const int32_t p = next[i];
    for (const Pair& pr : kept) {
      if (pr.a != p && pr.b != p) continue;
      const int32_t q = pr.a == p ? pr.b : pr.a;
      if (q == t.parent[p]) continue;
      t.parent[q] = p, t.joint[q] = pr.at;
      next.push_back(q);
    }
  }
}

PartTree none(const char* why) {
  PartTree t;
  t.why = why;
  return t;
}

}  // namespace

PartTree part_tree(const MeshFrames& mesh, const PartSplit& split) {
  const auto nv = static_cast<size_t>(std::max(mesh.verts, 0));
  if (nv == 0 || mesh.frames < 1 || mesh.at.size() != nv * static_cast<size_t>(mesh.frames) ||
      mesh.marked < 0 || mesh.marked >= mesh.frames)
    return none("the frames are not `frames` times `verts` places");
  if (mesh.tris.empty()) return none("no triangles: no neighbours to grow parts along");
  const Read r = read_frames(mesh, split.max_frames);
  Vec3 lo = r.rest(0), hi = lo;
  for (int32_t v = 0; v < mesh.verts; ++v) {
    const Vec3 p = r.rest(v);
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  const double size = length(sub(hi, lo));
  if (!(size > 0)) return none("the model has no extent");
  std::vector<int32_t> node;
  const std::vector<int32_t> rep = weld(r, node);
  Clusters c = nodes_of(r, node, rep);
  const double stray = split.rigid_share * size;
  merge_all(c, stray * stray, split.least_part * mesh.verts);
  if (c.count() < 2) return none("the frames move it as one piece");
  PartTree t;
  std::vector<std::vector<Motion>> motion;
  for (const int32_t i : number_parts(c, node, t.part)) {
    std::vector<Motion>& m = motion.emplace_back();
    for (int32_t k = 0; k < r.count(); ++k) m.push_back(motion_of(c.sums[i], k));
  }
  t.parts = static_cast<int32_t>(motion.size());
  hang(joints_of(r, t.part, motion, size), t);
  return t;
}

}  // namespace ge::ragdoll
