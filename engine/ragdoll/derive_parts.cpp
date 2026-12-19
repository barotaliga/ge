// The pieces of the rig derivation the anatomical skeleton shares (`derive_parts.hpp`): the point
// two parts carry alike over the frames, how far and to which side the frames bend a joint, and the
// ties across parts the tree does not join.
//
// ge:summary Shared pieces of the ragdoll rig derivation: joint points, bends, ties
// ge:keywords ragdoll derive shared_point bend_of rig_ties joint pivot fold hinge ties solve3
// ge:skill assets
// ge:test tests/ragdoll_derive_test.cpp
#include "ragdoll/derive_parts.hpp"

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
// A tie's range, this share wider each way than the frames make the edge.
constexpr double kTieSlack = 0.1;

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

}  // namespace

SharedPoint shared_point(std::span<const Motion> a, std::span<const Motion> b, const Vec3& near,
                         double pull_share) {
  const int32_t kf = static_cast<int32_t>(a.size() < b.size() ? a.size() : b.size());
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
  const double lambda = pull_share * (g[0][0] + g[1][1] + g[2][2]) / 3 + 1e-9 * kf;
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

Bend bend_of(int32_t frames, const std::function<Vec3(int32_t, int32_t)>& joint_in,
             std::span<const Motion> parent, const Vec3& rest_j, const Vec3& rest_pf, int32_t j,
             int32_t pf, int32_t cf) {
  Bend out;
  // The fold: where the child's far end leans off the parent's line, frame by frame, in the
  // parent's own rest (each frame's motion of the parent taken off).
  const Vec3 line = normalized(sub(rest_j, rest_pf));
  std::vector<Vec3> leans;
  double bent_most = 0;
  for (int32_t k = 0; k < frames; ++k) {
    const Vec3 jw = joint_in(j, k);
    const Vec3 u = sub(joint_in(pf, k), jw), v = sub(joint_in(cf, k), jw);
    const double lu = length(u), lv = length(v);
    if (!(lu > 0 && lv > 0)) continue;
    double cosv = dot(u, v) / (lu * lv);
    cosv = cosv < -1 ? -1 : cosv > 1 ? 1 : cosv;
    const double deg = core::libm::acos(cosv) * 180 / kPi;
    out.fewest_deg = deg < out.fewest_deg ? deg : out.fewest_deg;
    out.most_deg = deg > out.most_deg ? deg : out.most_deg;
    const Motion& mp = parent[k];
    const Vec3 back =
        add(mp.from_centre, core::unrotate(mp.turn, sub(joint_in(cf, k), mp.to_centre)));
    const Vec3 w = sub(back, rest_j);
    const Vec3 off = mad(w, line, -dot(w, line));
    const double bent = 180 - deg;
    if (bent >= kFoldDeg && dot(off, off) > 0) leans.push_back(normalized(off));
    bent_most = bent > bent_most ? bent : bent_most;
  }
  for (const Vec3& l : leans) out.fold = add(out.fold, l);
  out.one_side =
      bent_most >= kHingeReachDeg && dot(out.fold, out.fold) > 0 &&
      std::all_of(leans.begin(), leans.end(), [&](const Vec3& l) { return dot(l, out.fold) > 0; });
  return out;
}

std::vector<Rig::Tie> rig_ties(const Animation& anim, std::span<const int32_t> frames,
                               std::span<const uint8_t> part, std::span<const Vec3> rest,
                               std::span<const int32_t> parent) {
  std::vector<Rig::Tie> ties;
  const int32_t nv = static_cast<int32_t>(part.size());
  const int32_t np = static_cast<int32_t>(parent.size());
  auto at = [&](int32_t k, int32_t v) {
    return anim.frames[static_cast<size_t>(frames[k]) * anim.verts + v];
  };
  std::vector<std::vector<int64_t>> best(np, std::vector<int64_t>(np, -1));
  std::vector<std::vector<double>> best_len(np, std::vector<double>(np, 0));
  for (size_t t = 0; t + 2 < anim.triangles.size(); t += 3)
    for (int e = 0; e < 3; ++e) {
      const uint32_t i = anim.triangles[t + e], j = anim.triangles[t + (e + 1) % 3];
      if (i >= static_cast<uint32_t>(nv) || j >= static_cast<uint32_t>(nv)) continue;
      int32_t a = part[i], b = part[j];
      if (a == b || parent[a] == b || parent[b] == a) continue;
      const double l = length(sub(rest[i], rest[j]));
      const uint32_t lo_v = a < b ? i : j, hi_v = a < b ? j : i;
      if (a > b) std::swap(a, b);
      if (l > best_len[a][b]) best_len[a][b] = l, best[a][b] = (int64_t{lo_v} << 32) | hi_v;
    }
  // The pairs whose skin reaches farthest first (the longest triangle edges are the ones that
  // stretch), as many as a body holds.
  std::vector<std::tuple<double, int32_t, int32_t>> pairs;
  for (int32_t a = 0; a < np; ++a)
    for (int32_t b = a + 1; b < np; ++b)
      if (best[a][b] >= 0) pairs.emplace_back(-best_len[a][b], a, b);
  std::sort(pairs.begin(), pairs.end());
  if (static_cast<int32_t>(pairs.size()) > kMaxTies) pairs.resize(kMaxTies);
  for (const auto& [neg_len, a, b] : pairs) {
    Rig::Tie t;
    t.a = static_cast<uint32_t>(best[a][b] >> 32);
    t.b = static_cast<uint32_t>(best[a][b] & 0xffffffff);
    t.lo = std::numeric_limits<double>::max();
    for (size_t k = 0; k < frames.size(); ++k) {
      const double l = length(sub(at(static_cast<int32_t>(k), static_cast<int32_t>(t.a)),
                                  at(static_cast<int32_t>(k), static_cast<int32_t>(t.b))));
      t.lo = l < t.lo ? l : t.lo;
      t.hi = l > t.hi ? l : t.hi;
    }
    t.lo *= 1 - kTieSlack;
    t.hi *= 1 + kTieSlack;
    ties.push_back(t);
  }
  return ties;
}

}  // namespace ge::ragdoll
