// The move from a fallen body into the clip it gets up by (rtcw_getting_up.hpp).
//
// ge:summary The turn that lays a posed figure on its fallen body, and the way back out of it
// ge:keywords rtcw ragdoll revive get-up ease_rise rigid-fit best-turn rtcw_getting_up
// ge:skill shooter
// ge:test tests/rtcw_looks_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_getting_up.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "detail/vec.hpp"

namespace shooters_edge::client {

namespace {

using ge::core::Quat;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::mul;
using ge::detail::sub;

Vec3 vertex(std::span<const float> of, size_t n) {
  return {double(of[n * 3]), double(of[n * 3 + 1]), double(of[n * 3 + 2])};
}

void put(const Vec3& v, std::span<float> to, size_t n) {
  to[n * 3] = float(v.x), to[n * 3 + 1] = float(v.y), to[n * 3 + 2] = float(v.z);
}

// A mesh of the pose and the same one as it lay.
struct Pair {
  std::span<const float> posed, lay;
  size_t vertices() const { return posed.size() / 3; }
};

struct Middles {
  Vec3 posed{0, 0, 0}, lay{0, 0, 0};
  double posed_low = 1e30, lay_low = 1e30;  // the lowest vertex's height
};

Middles middles_of(std::span<const Pair> pairs) {
  Middles m;
  size_t count = 0;
  for (const Pair& p : pairs) {
    for (size_t n = 0; n < p.vertices(); ++n) {
      const Vec3 a = vertex(p.posed, n), b = vertex(p.lay, n);
      m.posed = add(m.posed, a), m.lay = add(m.lay, b);
      m.posed_low = std::min(m.posed_low, a.z), m.lay_low = std::min(m.lay_low, b.z);
    }
    count += p.vertices();
  }
  if (count == 0) return m;
  m.posed = mul(m.posed, 1 / double(count)), m.lay = mul(m.lay, 1 / double(count));
  return m;
}

// The turn about the middles that lays the pose nearest the body. Each vertex a, meant for b, asks
// of a turn q that q a and b q agree; summed, that is a symmetric 4 by 4 whose greatest eigenvector
// is the turn, found by squaring the matrix until one direction is all that is left.
Quat best_turn(std::span<const Pair> pairs, const Middles& m) {
  using Row = std::array<double, 4>;
  using Square = std::array<Row, 4>;
  Square sum{};
  double size = 0;
  for (const Pair& p : pairs)
    for (size_t n = 0; n < p.vertices(); ++n) {
      const Vec3 a = sub(vertex(p.posed, n), m.posed), b = sub(vertex(p.lay, n), m.lay);
      const Vec3 across = ge::detail::cross(a, b);
      const double along = dot(a, b);
      sum[0][0] += 2 * a.x * b.x - along, sum[1][1] += 2 * a.y * b.y - along;
      sum[2][2] += 2 * a.z * b.z - along, sum[3][3] += along;
      sum[0][1] += a.x * b.y + a.y * b.x, sum[0][2] += a.x * b.z + a.z * b.x;
      sum[1][2] += a.y * b.z + a.z * b.y;
      sum[0][3] += across.x, sum[1][3] += across.y, sum[2][3] += across.z;
      size += dot(a, a) + dot(b, b);
    }
  if (size <= 0) return ge::core::identity();
  for (size_t r = 0; r < 4; ++r) {
    for (size_t c = 0; c < r; ++c) sum[r][c] = sum[c][r];
    for (double& v : sum[r]) v /= size;
    sum[r][r] += 1;  // so that the greatest is the largest too
  }
  constexpr int kSquarings = 24;
  for (int turn = 0; turn < kSquarings; ++turn) {
    Square next{};
    double most = 0;
    for (size_t r = 0; r < 4; ++r)
      for (size_t c = 0; c < 4; ++c) {
        for (size_t k = 0; k < 4; ++k) next[r][c] += sum[r][k] * sum[k][c];
        most = std::max({most, next[r][c], -next[r][c]});
      }
    for (Row& row : next)
      for (double& v : row) v /= most;
    sum = next;
  }
  size_t best = 0;
  for (size_t n = 1; n < 4; ++n)
    if (sum[n][n] > sum[best][best]) best = n;
  Quat q{sum[best][0], sum[best][1], sum[best][2], sum[best][3]};
  return ge::core::normalize(q);
}

// `share` of the turn `q`, the short way round.
Quat part_of(const Quat& q, double share) {
  const double side = q.w < 0 ? -1 : 1;
  const Vec3 axis{q.x * side, q.y * side, q.z * side};
  const double s = ge::detail::length(axis);
  if (s < 1e-9) return ge::core::identity();
  const double angle = 2 * ge::core::libm::atan2(s, q.w * side);
  return ge::core::from_axis_angle(axis.x / s, axis.y / s, axis.z / s, angle * share);
}

}  // namespace

bool rtcw_part_held(std::string_view part) {
  return part == "weapon" || part == "barrel" || part == "flash";
}

double rtcw_rise_left(const RtcwRise& rise, double t) {
  return 1 - ge::detail::ramp(rise.from_s, rise.from_s + kRtcwRiseS, t);
}

bool ease_rise(RtcwRise& rise, const float (&origin)[3], bool bare, double left,
               ge::classic::RtcwPosedFigure& posed) {
  std::vector<Pair> pairs;
  size_t next = 0;
  for (const ge::classic::RtcwMesh& mesh : posed.meshes) {
    if (rtcw_part_held(mesh.part)) continue;
    while (bare && next < rise.lay.size() && rise.lay[next].hat) ++next;
    if (next == rise.lay.size() || rise.lay[next].positions.size() != mesh.positions.size())
      return false;
    pairs.push_back({mesh.positions, rise.lay[next++].positions});
  }
  if (pairs.empty()) return false;
  const Middles m = middles_of(pairs);
  if (!rise.turn) rise.turn = best_turn(pairs, m);
  const Quat turn = part_of(*rise.turn, left);
  const Vec3 stands{double(origin[0]), double(origin[1]), double(origin[2])};
  const Vec3 middle = add(mul(m.posed, 1 - left), mul(sub(m.lay, stands), left));

  const double ground = m.posed_low * (1 - left) + (m.lay_low - stands.z) * left;
  double low = 1e30;
  size_t pair = 0;
  for (ge::classic::RtcwMesh& mesh : posed.meshes) {
    const Pair* body = rtcw_part_held(mesh.part) ? nullptr : &pairs[pair++];
    for (size_t n = 0; n < mesh.positions.size() / 3; ++n) {
      Vec3 at = sub(vertex(mesh.positions, n), m.posed);
      if (body != nullptr) {
        const Vec3 lay = ge::core::unrotate(*rise.turn, sub(vertex(body->lay, n), m.lay));
        at = add(mul(at, 1 - left), mul(lay, left));
      }
      at = add(middle, ge::core::rotate(turn, at));
      if (body != nullptr) low = std::min(low, at.z);
      put(at, mesh.positions, n);
    }
    for (size_t n = 0; n < mesh.normals.size() / 3; ++n)
      put(ge::core::rotate(turn, vertex(mesh.normals, n)), mesh.normals, n);
  }
  // Rolling over, it keeps to the floor.
  const auto up = float(ground - low);
  for (ge::classic::RtcwMesh& mesh : posed.meshes)
    for (size_t z = 2; z < mesh.positions.size(); z += 3) mesh.positions[z] += up;
  return true;
}

}  // namespace shooters_edge::client
