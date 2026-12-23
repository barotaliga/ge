// THE THROWN-FIRE AND SEEKING-BOLT LABS' HALL (shared by `gpu-thrown-fire` and
// `gpu-seeking-bolts`): a stone hall 14 m wide and 12 m deep with one side open to a night yard,
// two pillars and a crate, drawn by the lit labs' scene; and the same boxes for the CPU, so a
// flame or a bolt meets the wall the picture shows (`trace`). +z is into the hall.
//
// ge:summary The thrown-fire and seeking-bolt labs' stone hall, its boxes traced on the CPU
// ge:keywords lab hall boxes trace thrown-fire seeking-bolt night view toward adapted
// ge:skill render labs
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

#include "core/libm/libm.hpp"
#include "lab/labs/lit_scene.hpp"
#include "render/lights.hpp"
#include "render/surface.hpp"

namespace ge::lab::thrown_scene {

namespace gr = ge::render;
using lit_scene::kCx;
using lit_scene::kCz;

struct Box {
  double lo[3], hi[3];
  uint32_t material;
};
enum Mat : uint32_t { kStone, kWood, kIron, kCloth };

inline std::vector<gr::Surface> surfaces() {
  const float stone[3] = {0.36f, 0.33f, 0.29f}, wood[3] = {0.28f, 0.16f, 0.08f};
  const float iron[3] = {0.35f, 0.33f, 0.31f}, cloth[3] = {0.30f, 0.28f, 0.22f};
  return {gr::stone_surface(stone), gr::wood_surface(wood), gr::metal_surface(iron, 0.5f),
          gr::matte_surface(cloth)};
}

// The hall's boxes, metres from its middle (x, z) and the floor (y).
inline std::vector<Box> hall() {
  return {{{-7, 0, 12}, {7, 5, 13}, kStone},         // the back wall
          {{-8, 0, 0}, {-7, 5, 13}, kStone},         // the left wall
          {{7, 0, 0}, {8, 5, 13}, kStone},           // the right wall
          {{-8, 5, 0}, {8, 5.4, 13}, kStone},        // the ceiling
          {{-4.4, 0, 8.6}, {-3.6, 5, 9.4}, kStone},  // pillars
          {{3.6, 0, 8.6}, {4.4, 5, 9.4}, kStone},
          {{4.9, 0, 10.3}, {6.1, 1.1, 11.5}, kWood}};  // a crate
}

inline std::vector<gr::Instance> instances(std::span<const Box> boxes) {
  std::vector<gr::Instance> v;
  for (const Box& b : boxes) {
    v.push_back(
        lit_scene::at(kCx + 0.5 * (b.lo[0] + b.hi[0]), b.lo[1], kCz + 0.5 * (b.lo[2] + b.hi[2]),
                      static_cast<float>(b.hi[0] - b.lo[0]), static_cast<float>(b.hi[1] - b.lo[1]),
                      static_cast<float>(b.hi[2] - b.lo[2]), 0, b.material));
  }
  return v;
}

struct Met {
  double fraction = 1;
  double normal[3] = {0, 1, 0};
};
// The first box or the floor on the way from `a` to `b` (world metres).
inline Met trace(std::span<const Box> boxes, const double a[3], const double b[3]) {
  const double mid[3] = {kCx, 0, kCz};
  Met met;
  if (b[1] < 0 && a[1] >= 0 && a[1] > b[1]) met.fraction = a[1] / (a[1] - b[1]);
  for (const Box& box : boxes) {
    double in = -1, out = 1;
    int face = -1;
    double side = 0;
    bool past = false;
    for (int k = 0; k < 3 && !past; ++k) {
      const double from = a[k] - mid[k], way = b[k] - a[k];
      if (std::abs(way) < 1e-12) {
        past = from <= box.lo[k] || from >= box.hi[k];
        continue;
      }
      const double t0 = (box.lo[k] - from) / way, t1 = (box.hi[k] - from) / way;
      if (std::min(t0, t1) > in) {
        in = std::min(t0, t1);
        face = k;
        side = way > 0 ? -1 : 1;
      }
      out = std::min(out, std::max(t0, t1));
    }
    if (past || face < 0 || in < 0 || in >= out || in >= met.fraction) continue;
    met.fraction = in;
    for (int k = 0; k < 3; ++k) met.normal[k] = k == face ? side : 0;
  }
  return met;
}

// By night from `eye` toward `target`, both metres from the hall's middle.
inline gr::FrameView toward(const std::array<double, 3>& eye, const std::array<double, 3>& target,
                            double t) {
  const double dx = target[0] - eye[0], dy = target[1] - eye[1], dz = target[2] - eye[2];
  return lit_scene::view_at(kCx + eye[0], eye[1], kCz + eye[2], core::libm::atan2(dx, dz),
                            core::libm::atan2(dy, std::sqrt(dx * dx + dz * dz)), true, t);
}

// A dim lamp under the ceiling and one in the yard: the hall is seen without the weapon's light.
inline std::vector<gr::LocalLight> dim_lamps() {
  std::vector<gr::LocalLight> v(2);
  const double at[2][3] = {{kCx, 4.6, kCz + 6}, {kCx + 14, 6, kCz - 12}};
  for (size_t i = 0; i < v.size(); ++i) {
    std::copy_n(at[i], 3, v[i].position);
    v[i].colour[0] = 0.7f;
    v[i].colour[1] = 0.8f;
    v[i].candela = i == 0 ? 25.0f : 90.0f;
    v[i].range_m = i == 0 ? 14.0f : 30.0f;
    v[i].radius_m = 0.2f;
  }
  return v;
}

}  // namespace ge::lab::thrown_scene
