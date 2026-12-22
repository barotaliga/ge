// Return to Castle Wolfenstein's fog handed to the picture (rtcw/client/gpu_rtcw_view_fog.hpp):
// what a map's materials name, and the fog a view stands in as the frame's.
//
// ge:summary Tests of Return to Castle Wolfenstein's view fog as the classic picture's
// ge:keywords test rtcw rtcw_view_fog rtcw_map_fogs rtcw_frame_fog distance-fog
// ge:skill testing render
#include "shooters_edge/rtcw/client/gpu_rtcw_view_fog.hpp"

#include "check.hpp"

namespace {

namespace gc = ge::classic;
namespace ba = ge::brush::app;
using shooters_edge::client::rtcw_frame_fog;

const ge::brush::FogVars kSky{
    .set = true, .colour = {0.2f, 0.2f, 0.3f}, .value = 0.5f, .linear = false};

gc::RtcwFog air(bool by_distance, float value) {
  return gc::rtcw_map_fog(
             {.set = true, .by_distance = by_distance, .value = value, .colour = {0.5f, 0, 0}})
      .fog;
}

TEST(a_density_is_drawn_with_the_skys_own_fog_measured_as_the_release_does) {
  const ba::FrameFog one =
      rtcw_frame_fog(air(false, 0.001f), ba::distance_fog(kSky), gc::RtcwRelease::kSingle);
  CHECK(one.air.form == ba::FogForm::exponential && one.air.density == 0.001f);
  CHECK(one.air.colour[0] == 0.5f);
  CHECK(one.sky.form == ba::FogForm::exponential && one.sky.density == 0.5f);
  CHECK(one.measure == ba::FogMeasure::from_eye);
  const ba::FrameFog many =
      rtcw_frame_fog(air(false, 0.001f), ba::distance_fog(kSky), gc::RtcwRelease::kMulti);
  CHECK(many.measure == ba::FogMeasure::ahead);
}

TEST(a_far_distance_is_drawn_from_its_start_to_its_end) {
  const ba::FrameFog f = rtcw_frame_fog(air(true, 2700), {}, gc::RtcwRelease::kSingle);
  CHECK(f.air.form == ba::FogForm::linear && f.air.start == 0 && f.air.end == 2700);
  CHECK(!f.sky.on());
}

TEST(no_fog_in_the_air_leaves_the_sky_clear_too) {
  const ba::FrameFog f = rtcw_frame_fog({}, ba::distance_fog(kSky), gc::RtcwRelease::kSingle);
  CHECK(!f.air.on() && !f.sky.on());
}

TEST(the_scene_behind_the_sky_stands_at_the_maps_sky_portal) {
  ge::brush::Map map;
  map.entities.push_back({{{"classname", "worldspawn"}}});
  CHECK(!shooters_edge::client::rtcw_sky_scene(map).on);
  map.entities.push_back({{{"classname", "props_skyportal"}, {"origin", "-1408 -640 -208"}}});
  ba::SkyScene s = shooters_edge::client::rtcw_sky_scene(map);
  CHECK(s.on && s.eye[0] == -1408 && s.eye[1] == -640 && s.eye[2] == -208);
  CHECK(!s.fog.on());
  map.entities.back().pairs.push_back({"fogcolor", ".2 .25 .3"});
  map.entities.back().pairs.push_back({"fognear", "40"});
  s = shooters_edge::client::rtcw_sky_scene(map);
  CHECK(s.fog.form == ba::FogForm::linear && s.fog.start == 40 && s.fog.end == 300);
  CHECK(s.fog.colour[0] == 0.2f && s.fog.colour[2] == 0.3f);
}

}  // namespace
