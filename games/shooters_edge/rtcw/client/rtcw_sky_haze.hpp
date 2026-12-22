// THE HAZE OVER THE CLOUDS: on a map whose sky names no fog of its own, the clouds stand in the
// air's fog, as far off as the far side of what the view reaches of the map. The classic picture
// draws a sky's fog on a cube `kSkyFogReach` units to a face (brush/app/distance_fog.hpp), so the
// air's density is raised by as much as that cube is smaller than the view's reach.
//
//   const auto sight = rtcw_sky_sight(map);                  // once a map
//   FrameFog fog = rtcw_frame_fog(air, sky);                 // each frame
//   fog.scene = scene;
//   rtcw_haze_clouds(*sight, eye, fog);
//
// - **None** where the sky has its own fog, where the air's is by distance (it hides the sky), and
//   where the sky is drawn in a scene behind the map that has no fog itself.
// - **The reach** is that of the view the sky is drawn in: the scene's own point where there is
// one,
//   turned as the eye is. It is the farthest corner of the box round every leaf in view.
// - Doors between areas are taken as open, so behind a shut one the haze is a little thicker.
//
// ge:summary The air's fog over the clouds of a
// ge:summary Return to Castle Wolfenstein map, by the view's reach
// ge:keywords rtcw rtcw_sky_haze rtcw_haze_clouds rtcw_sky_sight sky-fog clouds distance-fog
// ge:keywords view-reach far-plane headless
// ge:skill render classic
// ge:test tests/rtcw_sky_haze_test.cpp
#pragma once

#include <memory>

#include "brush/app/distance_fog.hpp"
#include "brush/map.hpp"

namespace shooters_edge::client {

struct RtcwHazeEye {
  float at[3] = {};      // map units
  float angles[3] = {};  // degrees: pitch down, yaw, roll
  float fov_x = 90, fov_y = 73.74f;
};

// What of `map` tells how far a view reaches: its tree, its leaves and what each sees.
std::shared_ptr<const ge::brush::Map> rtcw_sky_sight(const ge::brush::Map& map);

// How far off the clouds hang in a view from `eye`, map units.
float rtcw_cloud_reach(const ge::brush::Map& sight, const RtcwHazeEye& eye);

void rtcw_haze_clouds(const ge::brush::Map& sight, const RtcwHazeEye& eye,
                      ge::brush::app::FrameFog& fog);

}  // namespace shooters_edge::client
