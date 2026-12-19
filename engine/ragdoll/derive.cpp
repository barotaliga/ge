// The rig derived from a model's frames: the welded vertices merged into rigid parts by the rise in
// their rigid fit's mismatch (each part's sums kept, so a merge's fit is a sum and a 4x4 eigen
// problem a frame), the joints solved by least squares, the cheapest tree, its bones and ranges;
// the rig laid over a death's pose; the skin bound by part.
//
// ge:summary Deriving a ragdoll rig from animation frames: parts by rigid fit, joints, the tree
// ge:keywords ragdoll derive derive_rig fit_rig bind_rig rigid-parts merge joints kruskal horn
// ge:keywords eigen power-iteration repeated-squaring kabsch best_motion
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#include "ragdoll/derive.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>
#include <utility>

#include "core/libm/libm.hpp"
#include "detail/vec.hpp"

namespace ge::ragdoll {

namespace {

using detail::add;
using detail::dot;
using detail::length;
using detail::mad;
using detail::mul;
using detail::normalized;
using detail::sub;

constexpr double kPi = 3.14159265358979323846;
// A joint is a hinge when it folds this far in some frame, and every frame that folds it more than
// `kFoldDeg` folds it to one side.
constexpr double kHingeReachDeg = 30;
constexpr double kFoldDeg = 5;
// A bone shorter than this share of the model's size is not made: its child hangs off the anchor.
constexpr double kShortBone = 0.04;
// A tip bone reaches this share of the way to the part's farthest vertex along it.
constexpr double kTipReach = 0.85;
// Joints between parts the mesh does not join cost this many times more in the tree.
constexpr double kApartCost = 3;
// A part's volume is at least this share of the biggest's, so a flat part keeps some mass.
constexpr double kLeastVolume = 0.05;
// The same caps on a bone's girth and a free end's reach as `fit_shape` uses.
constexpr double kReachOverGirth = 1.15;
// A tie's range, this share wider each way than the frames make the edge.
constexpr double kTieSlack = 0.1;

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

// The tree over the parts and the rig's shape from it; false when the shape outgrows the arrays.
struct Part {
  std::vector<int32_t> verts;  // original vertices
  Sums sums;
  std::vector<Motion> motion;  // each frame read
  Vec3 centre{0, 0, 0};
  double steady = 0, volume = 0;
};

const char* const kJointName = "joint";
const char* const kTipName = "tip";
const char* const kMiddleName = "middle";

}  // namespace

Vec3 apply(const Motion& m, const Vec3& p) {
  return add(m.to_centre, core::rotate(m.turn, sub(p, m.from_centre)));
}

Motion best_motion(std::span<const Vec3> from, std::span<const Vec3> to) {
  Motion m;
  const size_t n = from.size() < to.size() ? from.size() : to.size();
  if (n == 0) return m;
  Vec3 cf{0, 0, 0}, ct{0, 0, 0};
  for (size_t i = 0; i < n; ++i) cf = add(cf, from[i]), ct = add(ct, to[i]);
  cf = mul(cf, 1.0 / static_cast<double>(n));
  ct = mul(ct, 1.0 / static_cast<double>(n));
  double s[9] = {};
  for (size_t i = 0; i < n; ++i) {
    const Vec3 p = sub(from[i], cf), q = sub(to[i], ct);
    const double pi[3] = {p.x, p.y, p.z}, qj[3] = {q.x, q.y, q.z};
    for (int a = 0; a < 3; ++a)
      for (int b = 0; b < 3; ++b) s[3 * a + b] += pi[a] * qj[b];
  }
  horn(s, &m.turn);
  m.from_centre = cf;
  m.to_centre = ct;
  return m;
}

Rig derive_rig(const Animation& anim, const Derive& d) {
  Rig rig;
  const int32_t nv = anim.verts;
  if (nv <= 0 || anim.frames.size() % static_cast<size_t>(nv) != 0) {
    rig.why = "the frames are not a whole number of the vertex count";
    return rig;
  }
  const int32_t nf = static_cast<int32_t>(anim.frames.size() / nv);
  if (nf < 2) {
    rig.why = "one frame: nothing moves";
    return rig;
  }
  if (anim.triangles.empty()) {
    rig.why = "no triangles: no neighbours to grow parts along";
    return rig;
  }
  // The frames read, spread evenly; the first is the rest.
  const int32_t kf = nf < d.max_frames ? nf : (d.max_frames > 2 ? d.max_frames : 2);
  std::vector<int32_t> fidx(kf);
  for (int32_t k = 0; k < kf; ++k)
    fidx[k] = static_cast<int32_t>(static_cast<int64_t>(k) * (nf - 1) / (kf - 1));
  rig.frames_read = kf;
  auto at = [&](int32_t k, int32_t v) {
    return anim.frames[static_cast<size_t>(fidx[k]) * nv + v];
  };
  rig.rest.assign(anim.frames.begin(), anim.frames.begin() + nv);
  Vec3 lo = rig.rest[0], hi = rig.rest[0];
  for (const Vec3& p : rig.rest) {
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  rig.size = length(sub(hi, lo));
  if (!(rig.size > 0)) {
    rig.why = "the model has no extent";
    return rig;
  }
  // Weld: vertices at one place in every frame read are one node.
  std::vector<int32_t> order(nv);
  for (int32_t v = 0; v < nv; ++v) order[v] = v;
  auto track_less = [&](int32_t i, int32_t j) {
    for (int32_t k = 0; k < kf; ++k) {
      const Vec3 a = at(k, i), b = at(k, j);
      if (a.x != b.x) return a.x < b.x;
      if (a.y != b.y) return a.y < b.y;
      if (a.z != b.z) return a.z < b.z;
    }
    return false;
  };
  std::stable_sort(order.begin(), order.end(), track_less);
  std::vector<int32_t> node(nv);
  std::vector<int32_t> rep;  // a vertex of each node
  for (int32_t i = 0; i < nv; ++i) {
    if (i == 0 || track_less(order[i - 1], order[i])) rep.push_back(order[i]);
    node[order[i]] = static_cast<int32_t>(rep.size()) - 1;
  }
  const int32_t nn = static_cast<int32_t>(rep.size());
  Clusters c;
  c.frames = kf;
  c.sums.resize(nn);
  c.res.assign(nn, 0);
  c.verts.assign(nn, 0);
  c.nb.resize(nn);
  c.members.resize(nn);
  c.version.assign(nn, 0);
  c.alive.assign(nn, true);
  for (int32_t m = 0; m < nn; ++m) {
    Sums& s = c.sums[m];
    s.init(kf);
    const Vec3 p = at(0, rep[m]);
    s.add_rest(p);
    for (int32_t k = 0; k < kf; ++k) s.add_point(p, k, at(k, rep[m]));
    c.members[m].push_back(m);
  }
  for (int32_t v = 0; v < nv; ++v) ++c.verts[node[v]];
  for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
      if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv)) continue;
      const int32_t a = node[i], b = node[j];
      if (a == b) continue;
      c.nb[a].push_back(b);
      c.nb[b].push_back(a);
    }
  for (auto& l : c.nb) {
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
  }
  // Merge the cheapest neighbours while their mismatch stays under the bar.
  const double bar = d.rigid_share * rig.size * d.rigid_share * rig.size;
  std::vector<HeapEntry> heap;
  for (int32_t a = 0; a < nn; ++a)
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
    const int32_t m = e.a < e.b ? e.a : e.b;
    for (const int32_t x : c.nb[m]) {
      const int32_t lo_i = m < x ? m : x, hi_i = m < x ? x : m;
      heap.push_back({c.cost(lo_i, hi_i), lo_i, hi_i, c.version[lo_i], c.version[hi_i]});
      std::push_heap(heap.begin(), heap.end(), later);
    }
  }
  // Small parts join their cheapest neighbour, the smallest first.
  const double least = d.least_part * nv;
  while (c.count() > 1) {
    int32_t small = -1;
    for (int32_t i = 0; i < nn; ++i)
      if (c.alive[i] && c.verts[i] < least && (small < 0 || c.verts[i] < c.verts[small])) small = i;
    if (small < 0) break;
    int32_t a = 0, b = 0;
    if (!c.cheapest(&a, &b, small)) break;
    c.merge(a, b);
  }
  // Then the parts and the shape, merging the cheapest two while the shape outgrows the arrays.
  for (;;) {
    while (c.count() > kMaxParts) {
      int32_t a = 0, b = 0;
      if (!c.cheapest(&a, &b)) break;
      c.merge(a, b);
    }
    if (c.count() < 2) {
      rig.why = "the animations move it as one piece";
      rig.parts = 1;
      rig.part.assign(nv, 0);
      return rig;
    }
    // The parts in order of their first vertex.
    std::vector<int32_t> cl;
    for (int32_t i = 0; i < nn; ++i)
      if (c.alive[i]) cl.push_back(i);
    std::vector<int32_t> first_v(nn, nv);
    for (int32_t v = 0; v < nv; ++v) first_v[node[v]] = std::min(first_v[node[v]], v);
    std::vector<int32_t> cl_first(nn, nv);
    for (const int32_t i : cl)
      for (const int32_t m : c.members[i]) cl_first[i] = std::min(cl_first[i], first_v[m]);
    std::sort(cl.begin(), cl.end(),
              [&](int32_t x, int32_t y) { return cl_first[x] < cl_first[y]; });
    const int32_t np = static_cast<int32_t>(cl.size());
    std::vector<int32_t> part_of_node(nn, 0);
    for (int32_t p = 0; p < np; ++p)
      for (const int32_t m : c.members[cl[p]]) part_of_node[m] = p;
    std::vector<Part> parts(np);
    rig.part.assign(nv, 0);
    for (int32_t v = 0; v < nv; ++v) {
      const int32_t p = part_of_node[node[v]];
      rig.part[v] = static_cast<uint8_t>(p);
      parts[p].verts.push_back(v);
    }
    rig.mismatch = 0;
    double biggest = 0;
    for (int32_t p = 0; p < np; ++p) {
      Part& pt = parts[p];
      pt.sums = c.sums[cl[p]];
      const double n = pt.sums.n();
      pt.motion.resize(kf);
      for (int32_t k = 0; k < kf; ++k) pt.motion[k] = motion_of(pt.sums, k);
      pt.centre = mul(pt.sums.rest_sum(), 1 / n);
      const double mm = std::sqrt(c.res[cl[p]] / (n * (kf - 1))) / rig.size;
      rig.mismatch = mm > rig.mismatch ? mm : rig.mismatch;
      // How far it strays from where it rests, the mean square over its vertices and frames.
      double st = 0;
      for (int32_t k = 1; k < kf; ++k) {
        const double* f = &pt.sums.d[kHead + kPerFrame * k];
        st += rest_square(pt.sums) + f[3] - 2 * (f[4] + f[8] + f[12]);
      }
      pt.steady = st / (n * (kf - 1));
      // Its volume: the root of its spread's determinant.
      double cov[3][3] = {};
      for (const int32_t v : pt.verts) {
        const Vec3 q = sub(rig.rest[v], pt.centre);
        const double r[3] = {q.x, q.y, q.z};
        for (int i = 0; i < 3; ++i)
          for (int j = 0; j < 3; ++j)
            cov[i][j] += r[i] * r[j] / static_cast<double>(pt.verts.size());
      }
      const double det = cov[0][0] * (cov[1][1] * cov[2][2] - cov[1][2] * cov[2][1]) -
                         cov[0][1] * (cov[1][0] * cov[2][2] - cov[1][2] * cov[2][0]) +
                         cov[0][2] * (cov[1][0] * cov[2][1] - cov[1][1] * cov[2][0]);
      pt.volume = det > 0 ? std::sqrt(det) : 0;
      biggest = pt.volume > biggest ? pt.volume : biggest;
    }
    for (Part& pt : parts)
      pt.volume = biggest > 0 ? std::max(pt.volume, kLeastVolume * biggest)
                              : static_cast<double>(pt.verts.size());
    // Which parts the mesh joins, and the skin between them.
    std::vector<std::vector<bool>> touch(np, std::vector<bool>(np, false));
    std::vector<std::vector<Vec3>> seam_sum(np, std::vector<Vec3>(np, Vec3{0, 0, 0}));
    std::vector<std::vector<int32_t>> seam_n(np, std::vector<int32_t>(np, 0));
    for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
      for (int e = 0; e < 3; ++e) {
        const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
        if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv)) continue;
        const int32_t a = rig.part[i], b = rig.part[j];
        if (a == b) continue;
        touch[a][b] = touch[b][a] = true;
        const Vec3 mid = mul(add(rig.rest[i], rig.rest[j]), 0.5);
        seam_sum[a][b] = add(seam_sum[a][b], mid);
        seam_sum[b][a] = add(seam_sum[b][a], mid);
        ++seam_n[a][b];
        ++seam_n[b][a];
      }
    // Every two parts' joint: the point both carry alike, least squares over the frames, drawn
    // toward the skin between them (or the nearest two vertices) where a hinge leaves it free.
    struct Pair {
      double cost;
      int32_t a, b;
      Vec3 at;
    };
    std::vector<Pair> pairs;
    for (int32_t a = 0; a < np; ++a)
      for (int32_t b = a + 1; b < np; ++b) {
        Vec3 near{0, 0, 0};
        if (seam_n[a][b] > 0) {
          near = mul(seam_sum[a][b], 1.0 / seam_n[a][b]);
        } else {
          double best = std::numeric_limits<double>::max();
          for (const int32_t i : parts[a].verts)
            for (const int32_t j : parts[b].verts) {
              const Vec3 dd = sub(rig.rest[i], rig.rest[j]);
              const double l2 = dot(dd, dd);
              if (l2 < best) best = l2, near = mul(add(rig.rest[i], rig.rest[j]), 0.5);
            }
        }
        double g[3][3] = {};
        Vec3 h{0, 0, 0};
        std::vector<std::array<double, 12>> rows(kf);
        for (int32_t k = 0; k < kf; ++k) {
          double ra[3][3], rb[3][3];
          const Motion& ma = parts[a].motion[k];
          const Motion& mb = parts[b].motion[k];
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
        const double lambda = 1e-3 * (g[0][0] + g[1][1] + g[2][2]) / 3 + 1e-9 * kf;
        for (int i = 0; i < 3; ++i) g[i][i] += lambda;
        Vec3 x = near;
        solve3(g, sub(mul(near, lambda), h), &x);
        double r = 0;
        for (int32_t k = 0; k < kf; ++k) {
          const auto& w = rows[k];
          for (size_t i = 0; i < 3; ++i) {
            const double e = w[3 * i] * x.x + w[3 * i + 1] * x.y + w[3 * i + 2] * x.z + w[9 + i];
            r += e * e;
          }
        }
        const double cost = std::sqrt(r / kf) / rig.size * (touch[a][b] ? 1 : kApartCost);
        pairs.push_back({cost, a, b, x});
      }
    std::stable_sort(pairs.begin(), pairs.end(),
                     [](const Pair& x, const Pair& y) { return x.cost < y.cost; });
    // The cheapest tree (Kruskal).
    std::vector<int32_t> uf(np);
    for (int32_t p = 0; p < np; ++p) uf[p] = p;
    auto find = [&](int32_t p) {
      while (uf[p] != p) p = uf[p] = uf[uf[p]];
      return p;
    };
    std::vector<std::vector<std::pair<int32_t, Vec3>>> adj(np);
    for (const Pair& pr : pairs) {
      const int32_t ra = find(pr.a), rb = find(pr.b);
      if (ra == rb) continue;
      uf[ra] = rb;
      adj[pr.a].push_back({pr.b, pr.at});
      adj[pr.b].push_back({pr.a, pr.at});
    }
    // The root: the steadiest of the parts at least half the biggest's vertex count.
    size_t most = 0;
    for (const Part& pt : parts) most = std::max(most, pt.verts.size());
    int32_t root = -1;
    for (int32_t p = 0; p < np; ++p)
      if (2 * parts[p].verts.size() >= most && (root < 0 || parts[p].steady < parts[root].steady))
        root = p;
    // Breadth first from the root.
    std::vector<int32_t> parent(np, -1), bfs{root};
    std::vector<Vec3> joint_at(np);
    std::vector<std::vector<int32_t>> children(np);
    std::vector<bool> seen(np, false);
    seen[root] = true;
    for (size_t i = 0; i < bfs.size(); ++i) {
      const int32_t p = bfs[i];
      auto nbrs = adj[p];
      std::sort(nbrs.begin(), nbrs.end(),
                [](const auto& x, const auto& y) { return x.first < y.first; });
      for (const auto& [q, x] : nbrs) {
        if (seen[q]) continue;
        seen[q] = true;
        parent[q] = p;
        joint_at[q] = x;
        children[p].push_back(q);
        bfs.push_back(q);
      }
    }
    // The shape: joints, then each part's bones from its anchor.
    Shape s;
    s.name = "derived";
    bool fits = true;
    std::vector<int32_t> joint_of(np, -1), anchor(np, -1);
    std::vector<std::vector<int32_t>> bones_of(np);
    auto new_joint = [&](const Vec3& p, const char* name, int32_t pa, int32_t pb) {
      if (s.joints >= kMaxJoints) {
        fits = false;
        return 0;
      }
      const int32_t j = s.joints++;
      s.joint[j] = {name, 0, 0, 0};
      rig.joint_rest[j] = p;
      rig.joint_parts[j] = static_cast<uint8_t>(pb < 0 ? 1 : 2);
      rig.joint_part[j] = {static_cast<uint8_t>(pa), static_cast<uint8_t>(pb < 0 ? pa : pb)};
      return j;
    };
    auto new_bone = [&](int32_t p, int32_t a, int32_t b) {
      if (s.bones >= kMaxBones) {
        fits = false;
        return;
      }
      const int32_t i = s.bones++;
      s.bone[i] = {static_cast<uint8_t>(a), static_cast<uint8_t>(b), 0};
      rig.part_of[i] = static_cast<uint8_t>(p);
      bones_of[p].push_back(i);
    };
    const double short_bone = kShortBone * rig.size;
    for (const int32_t p : bfs) {
      const Part& pt = parts[p];
      if (p == root) {
        if (children[p].size() == 1) {
          const int32_t ch = children[p][0];
          joint_of[ch] = new_joint(joint_at[ch], kJointName, p, ch);
          anchor[p] = joint_of[ch];
        } else {
          anchor[p] = new_joint(pt.centre, kMiddleName, p, -1);
        }
      } else {
        anchor[p] = joint_of[p];
      }
      const Vec3 at_a = rig.joint_rest[anchor[p]];
      for (const int32_t ch : children[p]) {
        if (joint_of[ch] >= 0) continue;  // the root's one child: its joint is the anchor
        if (length(sub(joint_at[ch], at_a)) < short_bone) {
          joint_of[ch] = anchor[p];
          continue;
        }
        joint_of[ch] = new_joint(joint_at[ch], kJointName, p, ch);
        new_bone(p, anchor[p], joint_of[ch]);
      }
      if (bones_of[p].empty()) {
        // A tip: toward the part's middle (or its farthest vertex), most of the way to its end.
        Vec3 u = sub(pt.centre, at_a);
        if (length(u) < 1e-6 * rig.size) {
          double far = -1;
          for (const int32_t v : pt.verts) {
            const double l = length(sub(rig.rest[v], at_a));
            if (l > far) far = l, u = sub(rig.rest[v], at_a);
          }
        }
        u = length(u) > 0 ? normalized(u) : Vec3{0, 1, 0};
        double reach = 0;
        for (const int32_t v : pt.verts) reach = std::max(reach, dot(sub(rig.rest[v], at_a), u));
        const double len = std::max(kTipReach * reach, short_bone);
        new_bone(p, anchor[p], new_joint(mad(at_a, u, len), kTipName, p, -1));
      }
      if (!fits) break;
    }
    if (!fits || 2 * s.bones + s.joints > kMaxPoints) {
      int32_t a = 0, b = 0;
      if (!c.cheapest(&a, &b)) {
        rig.why = "the parts outgrow a body's arrays";
        return rig;
      }
      c.merge(a, b);
      continue;
    }
    // Masses: each part's volume, shared over its bones by length.
    for (int32_t p = 0; p < np; ++p) {
      double total = 0;
      for (const int32_t b : bones_of[p])
        total += length(sub(rig.joint_rest[s.bone[b].b], rig.joint_rest[s.bone[b].a]));
      for (const int32_t b : bones_of[p]) {
        const double l = length(sub(rig.joint_rest[s.bone[b].b], rig.joint_rest[s.bone[b].a]));
        s.bone[b].mass = parts[p].volume *
                         (total > 0 ? l / total : 1.0 / static_cast<double>(bones_of[p].size()));
      }
    }
    // A joint's place in frame `k`: carried by its parts, the mean of the two.
    auto joint_in = [&](int32_t j, int32_t k) {
      const Vec3 r = rig.joint_rest[j];
      Vec3 w = apply(parts[rig.joint_part[j][0]].motion[k], r);
      if (rig.joint_parts[j] == 2)
        w = mul(add(w, apply(parts[rig.joint_part[j][1]].motion[k], r)), 0.5);
      return w;
    };
    // Limits: each part's first bone on its parent's bone at their joint, the ranges the frames
    // reach; a part's other bones held to its first.
    for (const int32_t p : bfs) {
      const int32_t main = bones_of[p][0];
      for (size_t i = 1; i < bones_of[p].size(); ++i)
        s.limit[s.limits++] = {-1, -1, static_cast<uint8_t>(main),
                               static_cast<uint8_t>(bones_of[p][i]), 0};
      if (p == root) continue;
      const int32_t q = parent[p];
      int32_t pb = bones_of[q][0];
      for (const int32_t b : bones_of[q])
        if (s.bone[b].b == joint_of[p]) pb = b;
      const int32_t j = s.bone[main].a;
      const int32_t pf = s.bone[pb].a == j ? s.bone[pb].b : s.bone[pb].a;
      const int32_t cf = s.bone[main].b;
      double fewest_deg = 180, most_deg = 0;
      // The fold: where the child's far end leans off the parent's line, frame by frame, in the
      // parent's own rest (each frame's motion of the parent taken off).
      const Vec3 line = normalized(sub(rig.joint_rest[j], rig.joint_rest[pf]));
      std::vector<Vec3> leans;
      double bent_most = 0;
      for (int32_t k = 0; k < kf; ++k) {
        const Vec3 jw = joint_in(j, k);
        const Vec3 u = sub(joint_in(pf, k), jw), v = sub(joint_in(cf, k), jw);
        const double lu = length(u), lv = length(v);
        if (!(lu > 0 && lv > 0)) continue;
        double cosv = dot(u, v) / (lu * lv);
        cosv = cosv < -1 ? -1 : cosv > 1 ? 1 : cosv;
        const double deg = core::libm::acos(cosv) * 180 / kPi;
        fewest_deg = deg < fewest_deg ? deg : fewest_deg;
        most_deg = deg > most_deg ? deg : most_deg;
        const Motion& mp = parts[q].motion[k];
        const Vec3 back =
            add(mp.from_centre, core::unrotate(mp.turn, sub(joint_in(cf, k), mp.to_centre)));
        const Vec3 w = sub(back, rig.joint_rest[j]);
        const Vec3 off = mad(w, line, -dot(w, line));
        const double bent = 180 - deg;
        if (bent >= kFoldDeg && dot(off, off) > 0) leans.push_back(normalized(off));
        bent_most = bent > bent_most ? bent : bent_most;
      }
      // A hinge: folded far in some frame, and every frame that folds at all folds to one side.
      // Only off a limb's line (a knee, an elbow): a limb on a root of several spokes (a torso)
      // hangs off one spoke, whose line it always leans off the same way, and swings at a ball
      // joint.
      Vec3 fold{0, 0, 0};
      for (const Vec3& l : leans) fold = add(fold, l);
      const bool one_side =
          (q != root || bones_of[q].size() == 1) && bent_most >= kHingeReachDeg &&
          dot(fold, fold) > 0 &&
          std::all_of(leans.begin(), leans.end(), [&](const Vec3& l) { return dot(l, fold) > 0; });
      if (fewest_deg > most_deg) fewest_deg = 0, most_deg = 180;
      fewest_deg = std::max(0.0, fewest_deg - d.widen_deg);
      most_deg = std::min(180.0, most_deg + d.widen_deg);
      LimitDef lim{fewest_deg, most_deg, static_cast<uint8_t>(pb), static_cast<uint8_t>(main), 0};
      if (one_side) {
        lim.hinge = 1;
        lim.fold = normalized(fold);
      }
      s.limit[s.limits++] = lim;
    }
    // Ties: for every two parts the mesh joins but the tree does not, the longest edge between
    // them and the range of lengths the frames give it.
    rig.ties.clear();
    {
      std::vector<std::vector<int64_t>> best(np, std::vector<int64_t>(np, -1));
      std::vector<std::vector<double>> best_len(np, std::vector<double>(np, 0));
      for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
        for (int e = 0; e < 3; ++e) {
          const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
          if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv)) continue;
          int32_t a = rig.part[i], b = rig.part[j];
          if (a == b || parent[a] == b || parent[b] == a) continue;
          const double l = length(sub(rig.rest[i], rig.rest[j]));
          const uint32_t lo_v = a < b ? i : j, hi_v = a < b ? j : i;
          if (a > b) std::swap(a, b);
          if (l > best_len[a][b]) best_len[a][b] = l, best[a][b] = (int64_t{lo_v} << 32) | hi_v;
        }
      for (int32_t a = 0; a < np; ++a)
        for (int32_t b = a + 1; b < np; ++b) {
          if (best[a][b] < 0 || static_cast<int32_t>(rig.ties.size()) >= kMaxTies) continue;
          Rig::Tie t;
          t.a = static_cast<uint32_t>(best[a][b] >> 32);
          t.b = static_cast<uint32_t>(best[a][b] & 0xffffffff);
          t.lo = std::numeric_limits<double>::max();
          for (int32_t k = 0; k < kf; ++k) {
            const double l =
                length(sub(at(k, static_cast<int32_t>(t.a)), at(k, static_cast<int32_t>(t.b))));
            t.lo = l < t.lo ? l : t.lo;
            t.hi = l > t.hi ? l : t.hi;
          }
          t.lo *= 1 - kTieSlack;
          t.hi *= 1 + kTieSlack;
          rig.ties.push_back(t);
        }
    }
    rig.parts = np;
    for (int32_t p = 0; p < kMaxParts; ++p)
      rig.parent[p] = static_cast<int8_t>(p < np ? parent[p] : -1);
    rig.shape = s;
    rig.derived = true;
    rig.why = "";
    return rig;
  }
}

RigFit fit_rig(const Rig& rig, std::span<const Vec3> pose, const Frame& frame) {
  RigFit out;
  Fit& f = out.fit;
  f.up = frame.up;
  f.forward = frame.forward;
  const Shape& s = rig.shape;
  const size_t nv = std::min(pose.size(), rig.rest.size());
  // Each part's rigid placement from the rest onto the pose.
  std::vector<std::vector<Vec3>> from(rig.parts), to(rig.parts);
  for (size_t v = 0; v < nv; ++v) {
    from[rig.part[v]].push_back(rig.rest[v]);
    to[rig.part[v]].push_back(pose[v]);
  }
  std::vector<Motion> m(rig.parts);
  for (int32_t p = 0; p < rig.parts; ++p) m[p] = best_motion(from[p], to[p]);
  for (int32_t j = 0; j < s.joints; ++j) {
    Vec3 w = apply(m[rig.joint_part[j][0]], rig.joint_rest[j]);
    if (rig.joint_parts[j] == 2)
      w = mul(add(w, apply(m[rig.joint_part[j][1]], rig.joint_rest[j])), 0.5);
    f.joint[j] = w;
  }
  // A hinge's parent turns its front fin away from the side the child folds to, so the body's
  // knee rule (the far end kept behind the front fin) folds it that way only.
  for (int32_t k = 0; k < s.limits; ++k) {
    const LimitDef& l = s.limit[k];
    if (l.hinge == 0 || dot(l.fold, l.fold) == 0) continue;
    f.front[l.parent] = mul(core::rotate(m[rig.part_of[l.parent]].turn, l.fold), -1);
  }
  double lo = std::numeric_limits<double>::max(), hi = -lo;
  for (size_t v = 0; v < nv; ++v) {
    const double h = dot(pose[v], frame.up);
    lo = h < lo ? h : lo;
    hi = h > hi ? h : hi;
  }
  f.height = hi - lo > 0 ? hi - lo : 1;
  // Each vertex's bone: its part's, the nearest of them where the part has several.
  auto seg = [&](const Vec3& p, int32_t b, double* t_out) {
    const Vec3 a = f.joint[s.bone[b].a], e = f.joint[s.bone[b].b];
    const Vec3 ae = sub(e, a);
    const double l2 = dot(ae, ae);
    double t = l2 > 0 ? dot(sub(p, a), ae) / l2 : 0.5;
    if (t_out) *t_out = t;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return length(sub(p, mad(a, ae, t)));
  };
  std::array<int32_t, kMaxJoints> degree{};
  for (int32_t b = 0; b < s.bones; ++b) ++degree[s.bone[b].a], ++degree[s.bone[b].b];
  out.bone.assign(nv, 0);
  std::array<double, kMaxBones> sum{}, far{};
  std::array<int32_t, kMaxBones> n{};
  for (size_t v = 0; v < nv; ++v) {
    int32_t best = -1;
    double best_d = std::numeric_limits<double>::max();
    for (int32_t b = 0; b < s.bones; ++b) {
      if (rig.part_of[b] != rig.part[v]) continue;
      const double dd = seg(pose[v], b, nullptr);
      if (dd < best_d) best_d = dd, best = b;
    }
    if (best < 0) best = 0, best_d = seg(pose[v], 0, nullptr);
    out.bone[v] = static_cast<uint8_t>(best);
    double t = 0;
    seg(pose[v], best, &t);
    sum[best] += best_d;
    ++n[best];
    const bool past_shared =
        (t < 0 && degree[s.bone[best].a] > 1) || (t > 1 && degree[s.bone[best].b] > 1);
    if (!past_shared) far[best] = best_d > far[best] ? best_d : far[best];
  }
  const double thin = 0.02 * f.height, thick = 0.3 * f.height;
  for (int32_t b = 0; b < s.bones; ++b) {
    double t = n[b] > 0 ? sum[b] / n[b] : 0.05 * f.height;
    t = t < thin ? thin : t > thick ? thick : t;
    f.thickness[b] = t;
    f.capsule[b] = t;
    const double cap = kReachOverGirth * t;
    f.reach[b] = far[b] < cap ? far[b] : cap;
  }
  // Skin balls where the part's skin bulges past the balls at its bone's ends.
  add_probes(s, f, pose.subspan(0, nv), out.bone);
  // Ties: each end a skin point rigid with its bone.
  f.ties = 0;
  for (const Rig::Tie& t : rig.ties) {
    if (t.a >= nv || t.b >= nv || f.ties >= kMaxTies) continue;
    const uint8_t ba = out.bone[t.a], bb = out.bone[t.b];
    if (ba == bb) continue;
    f.tie[f.ties++] = {ba, bb, pose[t.a], pose[t.b], t.lo, t.hi};
  }
  return out;
}

Skin bind_rig(const Body& body, const RigFit& fit, std::span<const Vec3> verts,
              std::span<const Vec3> normals, std::span<const uint32_t> triangles, double smooth) {
  return bind_skin_bones(body, fit.bone, verts, normals, triangles, smooth);
}

}  // namespace ge::ragdoll
