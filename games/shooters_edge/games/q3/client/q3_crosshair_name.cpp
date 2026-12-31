// ge:summary Quake III Arena: the nearest player's box on the line of sight, the world asked once
// ge:keywords q3 crosshair-name q3_under_crosshair ray-box slab player-box clear-line
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_crosshair_name_test.cpp
#include "shooters_edge/games/q3/client/q3_crosshair_name.hpp"

#include <algorithm>
#include <limits>

#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace cl = ge::classic;

constexpr float kHalfWide = 15, kBelow = 24, kAbove = 32, kAboveCrouched = 16;

bool crouched(int32_t legs_anim) {
  const int32_t clip = legs_anim & ~cl::kQ3AnimToggle;
  return clip == cl::kQ3LegsWalkCrouched || clip == cl::kQ3LegsIdleCrouched ||
         clip == cl::kQ3LegsBackCrouched;
}

// How far along `way` from `eye` the line enters the box `lo`..`hi`; below 0: it never does, or
// the eye is inside.
float enters(sh::Vec3f eye, sh::Vec3f way, sh::Vec3f lo, sh::Vec3f hi) {
  const float from[3] = {eye.x, eye.y, eye.z}, dir[3] = {way.x, way.y, way.z};
  const float low[3] = {lo.x, lo.y, lo.z}, high[3] = {hi.x, hi.y, hi.z};
  float in = 0, out = kQ3SightReach;
  bool outside = false;
  for (int axis = 0; axis < 3; ++axis) {
    if (dir[axis] == 0) {
      if (from[axis] < low[axis] || from[axis] > high[axis]) return -1;
      continue;
    }
    float a = (low[axis] - from[axis]) / dir[axis], b = (high[axis] - from[axis]) / dir[axis];
    if (a > b) std::swap(a, b);
    if (a > 0) outside = true;
    in = std::max(in, a), out = std::min(out, b);
    if (in > out) return -1;
  }
  return outside ? in : -1;
}

}  // namespace

int q3_under_crosshair(const Q3Scene& scene, sh::Vec3f eye, sh::Vec3f angles,
                       const Q3ClearLine& clear) {
  const sh::Vec3f way = sh::angle_vectors(angles).forward;
  int found = -1;
  float nearest = std::numeric_limits<float>::max();
  for (const Q3SceneFigure& f : scene.figures) {
    if (f.own || f.pose.dead || (f.powers & (1 << cl::kQ3PowerInvisibility)) != 0) continue;
    const float top = crouched(f.pose.legs_anim) ? kAboveCrouched : kAbove;
    const float at =
        enters(eye, way, {f.origin.x - kHalfWide, f.origin.y - kHalfWide, f.origin.z - kBelow},
               {f.origin.x + kHalfWide, f.origin.y + kHalfWide, f.origin.z + top});
    if (at < 0 || at >= nearest) continue;
    nearest = at, found = f.client;
  }
  if (found < 0) return -1;
  const sh::Vec3f met{eye.x + way.x * nearest, eye.y + way.y * nearest, eye.z + way.z * nearest};
  return !clear || clear(eye, met) ? found : -1;
}

}  // namespace shooters_edge::client
