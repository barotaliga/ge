// The haze over the clouds (rtcw/client/rtcw_sky_haze.hpp): which skies stand in the air's fog, and
// how thick it lies by what the view reaches of the map.
//
// ge:summary Tests of the air's fog over a Return to Castle Wolfenstein map's clouds
// ge:keywords test rtcw rtcw_sky_haze sky-fog clouds view-reach
// ge:skill testing render
#include "shooters_edge/rtcw/client/rtcw_sky_haze.hpp"

#include <cmath>

#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;
using namespace shooters_edge::client;

// Two rooms side by side along x: 0..100 and 100..700, each 100 wide and high.
br::Map rooms() {
  br::Map m;
  br::Plane wall;
  wall.n[0] = 1;
  wall.d = 100;
  m.planes.push_back(wall);
  m.nodes.push_back({0, {-2, -1}});
  m.leaves.resize(2);
  for (int i = 0; i < 2; ++i) {
    br::Leaf& leaf = m.leaves[size_t(i)];
    leaf.cluster = i;
    leaf.mins[0] = i == 0 ? 0.0f : 100.0f;
    leaf.maxs[0] = i == 0 ? 100.0f : 700.0f;
    leaf.maxs[1] = leaf.maxs[2] = 100;
  }
  m.clusters = 2;
  m.row_bytes = 1;
  m.pvs = {3, 3};
  m.models.resize(1);
  return m;
}

ba::FrameFog hazy() {
  ba::FrameFog fog;
  fog.air.form = ba::FogForm::exponential;
  fog.air.density = 0.001f;
  fog.air.colour[1] = 0.25f;
  return fog;
}

const RtcwHazeEye kLookingIn{.at = {50, 50, 50}};
const RtcwHazeEye kLookingOut{.at = {50, 50, 50}, .angles = {0, 180, 0}};

TEST(clouds_hang_as_far_off_as_the_view_reaches) {
  const auto sight = rtcw_sky_sight(rooms());
  CHECK(std::abs(rtcw_cloud_reach(*sight, kLookingIn) - std::hypot(650.f, 50.f, 50.f) / 1.75f) <
        0.01f);
  // Turned round, only the near room is before the eye.
  CHECK(std::abs(rtcw_cloud_reach(*sight, kLookingOut) - std::hypot(50.f, 50.f, 50.f) / 1.75f) <
        0.01f);
}

TEST(a_room_that_is_not_seen_adds_nothing) {
  br::Map m = rooms();
  m.pvs = {1, 2};
  CHECK(rtcw_cloud_reach(m, kLookingIn) < 60);
}

TEST(a_sky_with_no_fog_of_its_own_stands_in_the_airs) {
  ba::FrameFog fog = hazy();
  rtcw_haze_clouds(rooms(), kLookingIn, fog);
  CHECK(fog.sky.form == ba::FogForm::exponential && fog.sky.colour[1] == 0.25f);
  const float far = ba::fog_share(fog.air, rtcw_cloud_reach(rooms(), kLookingIn));
  CHECK(std::abs(ba::fog_share(fog.sky, ba::kSkyFogReach) - far) < 1e-5f);
}

TEST(a_sky_with_its_own_fog_and_a_clear_scene_are_left) {
  ba::FrameFog own = hazy();
  own.sky.form = ba::FogForm::exponential;
  own.sky.density = 0.5f;
  rtcw_haze_clouds(rooms(), kLookingIn, own);
  CHECK(own.sky.density == 0.5f);
  ba::FrameFog scene = hazy();
  scene.scene.on = true;
  rtcw_haze_clouds(rooms(), kLookingIn, scene);
  CHECK(!scene.sky.on());
  ba::FrameFog thick = hazy();
  thick.air.form = ba::FogForm::linear;
  rtcw_haze_clouds(rooms(), kLookingIn, thick);
  CHECK(!thick.sky.on());
}

TEST(a_fogged_scenes_own_point_tells_the_reach) {
  ba::FrameFog fog = hazy();
  fog.scene.on = true;
  fog.scene.fog.form = ba::FogForm::linear;
  fog.scene.eye[0] = 690, fog.scene.eye[1] = fog.scene.eye[2] = 50;
  ba::FrameFog near = hazy();
  rtcw_haze_clouds(rooms(), kLookingIn, fog);
  rtcw_haze_clouds(rooms(), kLookingIn, near);
  CHECK(fog.sky.density != near.sky.density);
}

}  // namespace
