// The room round a blast: its frame, the nearest body, and the ball fitted among its walls.
//
// ge:summary Blast room definitions: the square frame, the nearest body, the fitted ball
// ge:keywords render explosion blast room fit_ball room_frame feel_bodies
// ge:skill render
// ge:test tests/render_blast_room_test.cpp
#include "render/blast_room.hpp"

#include <algorithm>
#include <cstddef>

#include "core/libm/libm.hpp"

namespace ge::render {

namespace {

// A surface nearer the centre than this share of the radius flattens the ball's side to it: the
// rest of the gas there is cut by the surface itself, so the fire sits against it with no gap.
constexpr double kPress = 0.75;
// The centre is held this share of the radius off every surface.
constexpr double kKeepOff = 0.33;
constexpr double kThinnest = 0.25;  // the flattest a side gets, a share of the radius

double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

}  // namespace

void room_frame(const double up[3], const double side[3], double axis[3][3]) {
  double s[3] = {side[0], side[1], side[2]};
  double along = dot(s, up);
  for (int k = 0; k < 3; ++k) s[k] -= along * up[k];
  if (dot(s, s) < 1e-4) {
    // Along `up`: the world's axis least along it.
    int least = 0;
    for (int k = 1; k < 3; ++k) {
      if (std::abs(up[k]) < std::abs(up[least])) least = k;
    }
    for (int k = 0; k < 3; ++k) s[k] = (k == least ? 1 : 0) - up[least] * up[k];
  }
  const double l = std::sqrt(dot(s, s));
  for (int k = 0; k < 3; ++k) {
    axis[0][k] = up[k];
    axis[1][k] = s[k] / l;
  }
  for (int k = 0; k < 3; ++k) {
    const int a = (k + 1) % 3, b = (k + 2) % 3;
    axis[2][k] = axis[0][a] * axis[1][b] - axis[0][b] * axis[1][a];
  }
}

void feel_bodies(BlastRoom& room, const double at[3], double reach_m,
                 std::span<const BlastBody> bodies) {
  double nearest = reach_m;
  for (const BlastBody& b : bodies) {
    const double p[3] = {
        b.at[0], b.at[1] + std::clamp(at[1] - b.at[1], -b.half_height, b.half_height), b.at[2]};
    double d2 = 0;
    for (int k = 0; k < 3; ++k) d2 += (p[k] - at[k]) * (p[k] - at[k]);
    const double gap = std::sqrt(d2) - b.radius;
    if (gap >= nearest) continue;
    nearest = gap;
    for (int k = 0; k < 3; ++k) room.body[k] = p[k];
    room.body_r = b.radius;
  }
}

BallFit fit_ball(const BlastRoom& room, const double centre[3], double radius_m,
                 const double lean[6]) {
  double side[6], at[3];
  bool held[6] = {};
  double full = 1, got = 1;
  for (size_t i = 0; i < 3; ++i) {
    double c = 0;
    for (int k = 0; k < 3; ++k) c += (centre[k] - room.from[k]) * room.axis[i][k];
    // Off the walls; midway where there is no room for that.
    const double hi = room.wall[2 * i] - kKeepOff * radius_m;
    const double lo = -room.wall[2 * i + 1] + kKeepOff * radius_m;
    c = lo > hi ? 0.5 * (lo + hi) : std::clamp(c, lo, hi);
    at[i] = c;
    for (size_t s = 0; s < 2; ++s) {
      const size_t j = 2 * i + s;
      const double room_there = (s ? c + room.wall[j] : room.wall[j] - c) / (kPress * radius_m);
      side[j] = lean[j];
      if (room_there < lean[j]) {
        side[j] = std::max(room_there, kThinnest);
        held[j] = true;
      }
    }
    full *= lean[2 * i] + lean[2 * i + 1];
    got *= side[2 * i] + side[2 * i + 1];
  }
  // What the pressed sides lost goes to the free ones, a little at a time: one that swells into a
  // surface of its own stops there.
  for (int step = 0; step < 4 && got < 0.995 * full; ++step) {
    int free = 0;
    for (size_t i = 0; i < 3; ++i) free += !held[2 * i] || !held[2 * i + 1] ? 1 : 0;
    if (free == 0) break;
    const double more = free == 1   ? full / got
                        : free == 2 ? std::sqrt(full / got)
                                    : core::libm::pow(full / got, 1.0 / 3);
    got = 1;
    for (size_t i = 0; i < 3; ++i) {
      for (size_t s = 0; s < 2; ++s) {
        const size_t j = 2 * i + s;
        if (held[j]) continue;
        const double there =
            (s ? at[i] + room.wall[j] : room.wall[j] - at[i]) / (kPress * radius_m);
        const double most = std::min(kFitMost * lean[j], there);
        side[j] *= more;
        if (side[j] >= most) {
          side[j] = most;
          held[j] = true;
        }
      }
      got *= side[2 * i] + side[2 * i + 1];
    }
  }
  BallFit out{};
  for (int k = 0; k < 3; ++k) out.centre[k] = room.from[k];
  for (size_t i = 0; i < 3; ++i) {
    out.half[i] = 0.5 * (side[2 * i] + side[2 * i + 1]) * radius_m;
    const double mid = at[i] + 0.5 * (side[2 * i] - side[2 * i + 1]) * radius_m;
    for (int k = 0; k < 3; ++k) out.centre[k] += mid * room.axis[i][k];
  }
  return out;
}

}  // namespace ge::render
