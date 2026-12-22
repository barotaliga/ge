// THE SIGNS OVER PLAYERS' HEADS, DRAWN (rtcw_signs.hpp says which): one flat picture each, hidden
// by what stands before it.
//
//   signs.read(read, release);                  // with the world
//   signs.add(list, scene, eye);                // after the bodies
//
// ge:summary The small pictures over players' heads in a match, put in the frame as flat meshes
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_signs head-icon voice-icon billboard gpu
// ge:skill render
// ge:test tests/rtcw_signs_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

class RtcwSignsDrawn {
 public:
  // With every sign the packs' lists of calls name.
  void read(const ThingsRead& r, ge::classic::RtcwRelease release);
  static ge::brush::app::MeshRoom room();
  void add(ge::gen3::MeshList& list, const RtcwScene& scene, const RtcwGlowEye& eye) const;

 private:
  ge::classic::RtcwRelease release_ = ge::classic::RtcwRelease::kSingle;
  std::map<std::string, uint32_t, std::less<>> materials_;
};

}  // namespace shooters_edge::client
