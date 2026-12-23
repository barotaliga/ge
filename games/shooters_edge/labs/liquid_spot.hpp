// WHERE A LAB STANDS AT A REAL MAP'S POOL: the pool found by the map's own cells, a line a body can
// wade along in it, and an eye in the clear that sees it.
//
//   float a[3], b[3];
//   if (!find_walk(map, kSlime, a, b)) ...           // the ends of the walk, at the surface
//   Eye eye;
//   if (!find_eye(map, middle, a, b, 128, 480, 80, eye)) ...
//
// ge:summary Lab helper: a pool of a real map, a walk through it and an eye over it
// ge:keywords lab liquid_spot find_walk find_eye pool lava slime contents clear
// ge:skill labs brush
#pragma once

#include <algorithm>
#include <cmath>

#include "brush/map.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace shooters_edge::labs {

namespace br = ge::brush;
namespace libm = ge::core::libm;

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr int kSolid = -2, kEmpty = -1, kSlime = -4, kLava = -5;

// A cell's contents in Quake's codes, whatever the map's family (survey.hpp's cells), so
// the lab finds a pool on either game's maps.
inline int code_of(br::Cell c) {
  switch (c) {
    case br::Cell::solid:
      return kSolid;
    case br::Cell::water:
      return -3;
    case br::Cell::slime:
      return kSlime;
    case br::Cell::lava:
      return kLava;
    case br::Cell::sky:
      return -6;
    case br::Cell::empty:
      break;
  }
  return kEmpty;
}

inline int contents(const br::Map& m, float x, float y, float z) {
  const float q[3] = {x, y, z};
  return code_of(br::cell_at(m, q));
}

// THE WALK: the longest straight line through the map's liquid `c` a body can wade along waist
// deep (the liquid `wade` units under the surface, the liquid there all along and `side` units
// either side, air 24 units over it), up to 320 units long, searched round the points of its pools
// on a 32-unit lattice in eight ways. `a` and `b` its ends (z the surface). With `near` (x, y) only
// those that start within 160 units of it. False when there is none 96 units long.
inline bool find_walk(const br::Map& m, int c, float a[3], float b[3], float wade = 22,
                      const float* near = nullptr, float side = 40) {
  float best = 0;
  // A 46 map's leaves say nothing of their liquid (cell_at reads it off the brushes).
  const bool dumb = m.family == br::Family::v46;
  for (const br::Leaf& leaf : m.leaves) {
    if (code_of(br::leaf_cell(m, leaf)) != (dumb ? kEmpty : c)) continue;
    // A 46 map's leaves are cut small: each is looked at once at least.
    const int nx = std::max(int(dumb), static_cast<int>((leaf.maxs[0] - leaf.mins[0]) / 32));
    const int ny = std::max(int(dumb), static_cast<int>((leaf.maxs[1] - leaf.mins[1]) / 32));
    for (int i = 0; i < nx; ++i)
      for (int j = 0; j < ny; ++j) {
        const float x = leaf.mins[0] + 16 + 32.f * static_cast<float>(i);
        const float y = leaf.mins[1] + 16 + 32.f * static_cast<float>(j);
        // The surface over this point of the leaf.
        float z = leaf.maxs[2] - 1;
        if (contents(m, x, y, z) != c) {
          z = leaf.mins[2] + 1;
          // In a 46 map's leaf the liquid lies anywhere: its brush cuts none.
          for (float q = leaf.maxs[2] - 1; dumb && q > leaf.mins[2]; q -= 6)
            if (contents(m, x, y, q) == c) {
              z = q;
              break;
            }
          if (contents(m, x, y, z) != c) continue;
        }
        while (contents(m, x, y, z + 2) == c) z += 2;
        if (contents(m, x, y, z + 2) != kEmpty) continue;
        if (near != nullptr && ge::core::hypot(x - near[0], y - near[1]) > 160) continue;
        for (int k = 0; k < 8; ++k) {
          const double ang = k * kPi / 4;
          const float dx = static_cast<float>(libm::cos(ang)),
                      dy = static_cast<float>(libm::sin(ang));
          float len = 0;
          for (int step = 1; step <= 40; ++step) {
            const float s = 8.f * static_cast<float>(step);
            const float px = x + dx * s, py = y + dy * s;
            // Liquid a body's width and more either side, so the furrow lies in open liquid.
            const float sx = -dy * side, sy = dx * side;
            if (contents(m, px, py, z - wade) != c || contents(m, px, py, z - 2) != c ||
                contents(m, px, py, z + 24) != kEmpty ||
                contents(m, px + sx, py + sy, z - 2) != c ||
                contents(m, px - sx, py - sy, z - 2) != c)
              break;
            len = s;
          }
          if (len > best) {
            best = len;
            a[0] = x, a[1] = y, a[2] = z;
            b[0] = x + dx * len, b[1] = y + dy * len, b[2] = z;
          }
        }
      }
  }
  return best >= 96;
}

// Whether the segment from `a` to `b` (units) passes no solid.
inline bool clear(const br::Map& m, const float a[3], const float b[3]) {
  const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
  const int steps = std::max(1, static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz) / 8));
  for (int i = 0; i <= steps; i++) {
    const float f = static_cast<float>(i) / static_cast<float>(steps);
    if (contents(m, a[0] + dx * f, a[1] + dy * f, a[2] + dz * f) == kSolid) return false;
  }
  return true;
}

// AN EYE on the walk's middle `target`: `lift` units over it, `near` to `far` units off, beside
// the walk rather than along it, with clear lines to both its ends and the middle. With `margin`
// units of room round it, the eye that sees the most of the liquid round `target` instead.
struct Eye {
  float at[3] = {0, 0, 0};
  float yaw = 0, pitch = 0;
};
inline bool find_eye(const br::Map& m, const float target[3], const float a[3], const float b[3],
                     int near, int far, float lift, Eye& out, int margin = 0) {
  const double along = libm::atan2(b[1] - a[1], b[0] - a[0]);
  int best = -1;
  // Beside the walk first, then round it; the nearer the better.
  for (const bool both_ends : {true, false})
    for (int d = near; d <= far; d += 16)
      for (int k = 0; k < 16; ++k) {
        const double off = (k % 2 == 0 ? 1 : -1) * (0.5 - 0.03125 * static_cast<double>(k - k % 2));
        const double ang = along + off * kPi;
        for (const float rise : {lift, lift * 0.6f, lift * 1.5f}) {
          const float e[3] = {target[0] + static_cast<float>(d * libm::cos(ang)),
                              target[1] + static_cast<float>(d * libm::sin(ang)), target[2] + rise};
          if (contents(m, e[0], e[1], e[2]) == kSolid) continue;
          // Room round the eye: no wall within `margin` units either way (an eye against a wall
          // sees half its picture black).
          bool room = true;
          for (int ax = 0; ax < 3 && margin > 0; ++ax)
            for (const int sg : {-1, 1}) {
              float q[3] = {e[0], e[1], e[2]};
              q[ax] += static_cast<float>(sg * margin);
              if (!clear(m, e, q)) room = false;
            }
          if (!room) continue;
          if (!clear(m, e, target)) continue;
          if (both_ends && (!clear(m, e, a) || !clear(m, e, b))) continue;
          // With a margin, every eye is weighed by how much of the liquid round the target it
          // sees (a grid of points 16 units under the level, 160 units either way), the best kept.
          int score = 0;
          if (margin > 0)
            for (int gx = -160; gx <= 160; gx += 32)
              for (int gy = -160; gy <= 160; gy += 32) {
                const float g[3] = {target[0] + static_cast<float>(gx),
                                    target[1] + static_cast<float>(gy), target[2] - 16};
                const float over[3] = {g[0], g[1], target[2] + 4};
                if (contents(m, g[0], g[1], g[2]) < kSolid && clear(m, e, over)) score++;
              }
          if (margin > 0 && score <= best) continue;
          best = score;
          for (int i = 0; i < 3; i++) out.at[i] = e[i];
          out.yaw = static_cast<float>(libm::atan2(target[1] - e[1], target[0] - e[0]) * 180 / kPi);
          const float dx = target[0] - e[0], dy = target[1] - e[1];
          out.pitch = static_cast<float>(
              libm::atan2(e[2] - target[2], std::sqrt(dx * dx + dy * dy)) * 180 / kPi);
          if (margin == 0) return true;
        }
      }
  return best >= 0;
}

}  // namespace shooters_edge::labs
