// The haze over the clouds (rtcw_sky_haze.hpp).
//
// ge:summary How far a view reaches of a map, and the air's fog laid over its clouds by that
// ge:keywords rtcw rtcw_sky_haze sky-fog clouds view-reach leaf-boxes
// ge:skill render classic
// ge:test tests/rtcw_sky_haze_test.cpp
#include "shooters_edge/rtcw/client/rtcw_sky_haze.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "shooter/vec.hpp"

namespace shooters_edge::client {

namespace br = ge::brush;
namespace ba = ge::brush::app;
namespace sh = ge::shooter;

namespace {

constexpr float kCubeInBall = 1.75f;  // a cube of this many times less a side fits in the reach
constexpr float kHalfTurn = 180;

// A view's four sides, each a direction pointing into the view, all through the eye.
using Sides = std::array<sh::Vec3f, 4>;

Sides sides_of(const RtcwHazeEye& eye) {
  const sh::ViewAxes axes = sh::angle_vectors({eye.angles[0], eye.angles[1], eye.angles[2]});
  const auto side = [&](sh::Vec3f across, float fov, float sign) {
    const float half = fov * std::numbers::pi_v<float> / kHalfTurn / 2;
    const float in = std::sin(half), over = sign * std::cos(half);
    return sh::Vec3f{axes.forward.x * in + across.x * over, axes.forward.y * in + across.y * over,
                     axes.forward.z * in + across.z * over};
  };
  return {side(axes.right, eye.fov_x, 1), side(axes.right, eye.fov_x, -1),
          side(axes.up, eye.fov_y, 1), side(axes.up, eye.fov_y, -1)};
}

// Whether any of a leaf's box lies on the inner side of each side.
bool in_view(const br::Leaf& leaf, const float at[3], const Sides& sides) {
  return std::all_of(sides.begin(), sides.end(), [&](const sh::Vec3f& in) {
    const float toward[3] = {in.x, in.y, in.z};
    float most = 0;
    for (size_t k = 0; k < 3; ++k)
      most += toward[k] * ((toward[k] > 0 ? leaf.maxs[k] : leaf.mins[k]) - at[k]);
    return most >= 0;
  });
}

}  // namespace

std::shared_ptr<const br::Map> rtcw_sky_sight(const br::Map& map) {
  auto out = std::make_shared<br::Map>();
  out->family = map.family;
  out->planes = map.planes;
  out->nodes = map.nodes;
  out->leaves = map.leaves;
  out->clusters = map.clusters;
  out->row_bytes = map.row_bytes;
  out->pvs = map.pvs;
  if (!map.models.empty()) out->models = {map.models.front()};
  return out;
}

float rtcw_cloud_reach(const br::Map& sight, const RtcwHazeEye& eye) {
  if (sight.leaves.empty() || sight.models.empty()) return ba::kSkyFogReach;
  const uint32_t here = br::leaf_at(sight, eye.at);
  const int32_t from = here < sight.leaves.size() ? sight.leaves[here].cluster : -1;
  const Sides sides = sides_of(eye);
  float far[3] = {};  // the farther of the box's two faces, along each axis
  for (const br::Leaf& leaf : sight.leaves) {
    if (from >= 0 && (leaf.cluster < 0 || !br::cluster_sees(sight, from, leaf.cluster))) continue;
    if (!in_view(leaf, eye.at, sides)) continue;
    for (size_t k = 0; k < 3; ++k)
      far[k] = std::max(
          {far[k], std::abs(leaf.mins[k] - eye.at[k]), std::abs(leaf.maxs[k] - eye.at[k])});
  }
  return std::max(std::hypot(far[0], far[1], far[2]) / kCubeInBall, ba::kSkyFogReach);
}

void rtcw_haze_clouds(const br::Map& sight, const RtcwHazeEye& eye, ba::FrameFog& fog) {
  if (fog.sky.on() || fog.air.form != ba::FogForm::exponential) return;
  if (fog.scene.on && !fog.scene.fog.on()) return;
  RtcwHazeEye from = eye;
  if (fog.scene.on) std::copy_n(fog.scene.eye, 3, from.at);
  fog.sky = fog.air;
  fog.sky.density *= rtcw_cloud_reach(sight, from) / ba::kSkyFogReach;
}

}  // namespace shooters_edge::client
