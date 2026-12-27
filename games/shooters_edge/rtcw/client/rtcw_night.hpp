// THE VIEW THROUGH THE NIGHT SCOPE (the garand's) of Return to Castle Wolfenstein: the map without
// its light and shade, the figures bright, and the air clear as far as its fog used to close.
//
//   scene.night = rtcw_sees_by_night(release, weapon, health);  // once a frame
//   if (scene.night) rtcw_night_fog(fog), rtcw_night_light(figure);
//
// - **From the moment it is chosen**, the zoom on its way or not; the campaign's dead see as
// before.
// - **Fog by distance** starts where it closed and closes 1000 units further. One by density stays.
// - **Figures** are lit all round to a hair under white, so what shines on them from one side still
//   shows a little. Things that only lie there keep the light of their place.
// - **The map** shows its pictures with the light laid on them left out, no moving lights on them
//   and no fog of its own: the shared picture's to do, asked for by `RtcwScene::night`.
//
// ge:summary The garand's night scope: which view is one, its fog and the light on its figures
// ge:keywords rtcw rtcw_night night-scope snooperscope garand unlit night-vision fog ambient
// ge:skill render classic
// ge:test tests/rtcw_night_test.cpp
#pragma once

#include <cstdint>

#include "brush/app/distance_fog.hpp"
#include "brush/app/grid_light.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

bool rtcw_sees_by_night(ge::classic::RtcwRelease release, int32_t weapon, int32_t health);

void rtcw_night_fog(ge::brush::app::FrameFog& fog);

// The level of light all round a figure seen through it.
inline constexpr uint8_t kRtcwNightLight = 245;
void rtcw_night_light(ge::brush::app::EntityLight& light);

}  // namespace shooters_edge::client
