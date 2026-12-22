// RETURN TO CASTLE WOLFENSTEIN'S FOG HANDED TO THE PICTURE: what a map's materials name, and the
// fog a view stands in (defs/rtcw_fog.hpp) as the classic picture draws it
// (brush/app/distance_fog.hpp).
//
//   const RtcwMapFogs fogs = rtcw_map_fogs(map, book);        // once a map
//   fade.turn(rtcw_map_fog(fogs.air), {}, now_ms);            // the level starts in it
//   const SkyScene scene = rtcw_sky_scene(map);               // once a map
//   FrameFog fog = rtcw_frame_fog(fade.at(now_ms), fogs.sky, release);  // each frame
//   fog.scene = scene;
//
// - **What a map names** is the last of its faces' materials, in the faces' order, that names one:
//   each of the three (the air's, the water's, the sky's own) apart.
// - **The sky's own fog** lies over it only while the air has one.
// - **The distance** is the straight line from the eye in single player, straight ahead of it in
//   multiplayer (each release's default).
// - **The scene behind the sky** stands where the map's sky portal does (the last, of more): the
//   far land drawn from there behind the map. Any of its three fog keys fogs it, by distance.
//
// ge:summary Return to Castle Wolfenstein's view fog handed to the classic picture; a map's fogs
// ge:keywords rtcw rtcw_view_fog rtcw_map_fogs rtcw_frame_fog fogvars skyfogvars waterfogvars
// ge:keywords distance-fog frame-fog rtcw_sky_scene sky-scene sky-portal props_skyportal
// ge:skill render classic
// ge:test tests/rtcw_view_fog_test.cpp
#pragma once

#include "brush/app/distance_fog.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "shooters_edge/rtcw/defs/rtcw_fog.hpp"
#include "shooters_edge/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

struct RtcwMapFogs {
  ge::classic::RtcwNamedFog air, water;
  ge::brush::FogVars sky;
};
RtcwMapFogs rtcw_map_fogs(const ge::brush::Map& map, const ge::brush::MaterialBook& book);

ge::brush::app::FrameFog rtcw_frame_fog(const ge::classic::RtcwFog& air,
                                        const ge::brush::FogVars& sky,
                                        ge::classic::RtcwRelease release);

ge::brush::app::SkyScene rtcw_sky_scene(const ge::brush::Map& map);

}  // namespace shooters_edge::client
